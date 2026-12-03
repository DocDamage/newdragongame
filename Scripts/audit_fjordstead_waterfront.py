"""Audit the qualified Fjordstead fit and install it after the complete replay."""

import copy
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import traceback

import unreal


SCRIPTS = Path(__file__).resolve().parent
PROJECT = SCRIPTS.parent
LEVEL = "/Game/Scaleborn/World/Locations/LV_NortheastReach"
MAP = PROJECT / "Content/Scaleborn/World/Locations/LV_NortheastReach.umap"
PIER = "Assembly.Northeast.Pier"
LAYOUT = runpy.run_path(str(SCRIPTS / "fjordstead_layout.py"))
TIMBER = runpy.run_path(str(SCRIPTS / "fjordstead_timber.py"))["timber_infill"]
MESH = runpy.run_path(str(SCRIPTS / "southeast_harbor_road_fit.py"))
COMMON = runpy.run_path(str(SCRIPTS / "setup_fab_locations.py"))
LEVELS, ACTORS = COMMON["LEVELS"], COMMON["ACTORS"]


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def digest(path):
    with path.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest().upper()


def name(obj):
    return obj.get_path_name() if obj else None


def signature(actor):
    state = {
        "class": name(actor.get_class()), "label": actor.get_actor_label(),
        "location": list(actor.get_actor_location().to_tuple()),
        "rotation": list(actor.get_actor_rotation().to_tuple()),
        "scale": list(actor.get_actor_scale3d().to_tuple()), "parent": name(actor.get_attach_parent_actor()),
        "tags": sorted(str(tag) for tag in actor.tags), "hidden": actor.get_editor_property("hidden"),
        "collision": actor.get_actor_enable_collision(),
    }
    components = actor.get_components_by_class(unreal.PrimitiveComponent)
    state["primitives"] = {}
    for component in components:
        row = {"class": name(component.get_class()), "visible": component.is_visible(),
               "collision": component.get_collision_enabled().value}
        if isinstance(component, unreal.StaticMeshComponent):
            row["mesh"] = name(component.static_mesh)
            row["materials"] = [name(component.get_material(slot)) for slot in range(component.get_num_materials())]
        state["primitives"][component.get_name()] = row
    return state


def place_in_editor(root, original, plan):
    parts = []

    def spawn(asset, at, rotation, scale, profile, role):
        label = {"bed": "Fjordstead nearshore bed", "ramp_board": "Fjordstead ramp deck",
                 "ramp_floor": "Fjordstead ramp walk support", "infill": "Fjordstead closed timber"}[role]
        tag = {"bed": "ScalebornFjordsteadBed", "ramp_board": "ScalebornFjordsteadRampBoard",
               "ramp_floor": "ScalebornFjordsteadRampSupport", "infill": "ScalebornFjordsteadTimber"}[role]
        piece = COMMON["mesh_actor"](asset, label, at, rotation, scale.to_tuple(), tags=(tag,), collision=profile)
        assert piece.get_outer() == root.get_outer()
        piece.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        parts.append(piece)
        return piece

    bed, deck, ramp, ramp_boards, wood, piles, _ = LAYOUT["place_waterfront"](root, original, plan, spawn)
    attach = LAYOUT["attach_to_pier"]
    attach(root, bed)

    def infill(parent, asset, at, rotation, scale):
        return attach(parent, spawn(asset, at, rotation, scale, "NoCollision", "infill"))

    timber, _ = TIMBER(root, plan, infill, wood + ramp_boards, MESH["render_mesh"], MESH["HeightMesh"])
    assert len(parts) == 60 and all(part.get_attach_parent_actor() == root for part in parts)
    root.static_mesh_component.set_mobility(unreal.ComponentMobility.STATIC)
    for part in [*original.values(), *parts]:
        part.static_mesh_component.set_mobility(unreal.ComponentMobility.STATIC)
    assert ramp.static_mesh_component.is_collision_enabled() and bed.static_mesh_component.is_collision_enabled()
    return timber, parts, deck, piles


def install_moorings(root, actors, plan, mooring, water):
    boats = LAYOUT["moor_boats"](root, actors, mooring)
    for boat in boats:
        boat.static_mesh_component.set_mobility(unreal.ComponentMobility.STATIC)
    center, rotation, extent = LAYOUT["nearshore_volume"](plan)
    pool_class = unreal.load_class(None, "/Script/Scaleborn.ScalebornExpeditionPool")
    assert pool_class
    pool = COMMON["spawn"](pool_class, "Fjordstead nearshore water", center, rotation)
    assert pool.get_outer() == root.get_outer()
    state = LAYOUT["configure_nearshore_water"](pool, extent, "ScalebornFjordsteadNearshoreWater",
                                               water["properties"])
    return boats, state


def save_level_with_backup(original_hash):
    originals = PROJECT / "Saved/PlanVerification/AssemblyOriginals"
    originals.mkdir(parents=True, exist_ok=True)
    backup = originals / f"LV_NortheastReach-{original_hash}.umap"
    if not backup.exists():
        shutil.copy2(MAP, backup)
    assert digest(MAP) == digest(backup) == original_hash
    assert LEVELS.save_current_level()
    assert digest(MAP) != original_hash
    return backup


def run():
    run_id = os.environ["SCALEBORN_FJORDSTEAD_PREVIEW_RUN"]
    profile = Path(os.environ["SCALEBORN_FJORDSTEAD_PREVIEW_PROFILE"]).resolve()
    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())).resolve()
    assert re.fullmatch(r"[a-f0-9]{8}", run_id) and saved == profile / f"Saved_FjordsteadPreview{run_id}"
    output = saved / "PlanVerification/fjordstead_waterfront_preview.json"
    assert not output.exists()
    input_path = Path(os.environ["SCALEBORN_FJORDSTEAD_PREVIEW_PLAN"])
    evidence = Path(os.environ["SCALEBORN_FJORDSTEAD_AUTHOR_PROOF"])
    save = os.environ.get("SCALEBORN_FJORDSTEAD_SAVE_FITTED") == "1"
    report = {"passed": False, "stage": "installed authoring project", "mode": "author_audit"}
    try:
        host = read(evidence / "host.json")
        preview = read(evidence / "fjordstead_waterfront_preview.json")
        assert host["exit"] == 0 and host["preserved"] and host["rendered"] and host["fit_sha256"] == digest(input_path)
        assert preview["passed"] and preview["rendered_preview"] and preview["timber_preview"]
        moorings = None
        if save:
            mooring_path = Path(os.environ["SCALEBORN_FJORDSTEAD_PREVIEW_MOORING"])
            assert host["mooring_plan_sha256"] == digest(mooring_path)
            for key in ("first_epoch", "second_epoch"):
                assert len(preview[key]["native_nearshore_swim"]) == 4
                assert all(row["sample_count"] == 45 and row["minimum_clearance_cm"] >= 75
                           for row in preview[key]["layout"]["moorings"])
            assert all(frame in preview["screenshots"] and (evidence / f"{frame}.png").is_file()
                       for frame in ("first_port_mooring", "first_starboard_mooring"))
            assert preview["beach_before"][0]["volume"] == preview["beach_after_unload"][0]["volume"]
            moorings = read(mooring_path)
        expected_timber = preview["second_epoch"]["layout"]["timber"]
        assert expected_timber["infilled_covered"] == expected_timber["samples"] > expected_timber["original_covered"]
        map_key = "Content/Scaleborn/World/Locations/LV_NortheastReach.umap"
        before_hash = digest(MAP)
        assert host["hash_after"][map_key] == before_hash
        report.update(approved_preview=evidence.name, before_sha256=before_hash, fit_sha256=digest(input_path))
        assert LEVELS.load_level(LEVEL)
        actors = {actor.get_name(): actor for actor in ACTORS.get_all_level_actors()}
        root, = [actor for actor in actors.values() if actor.actor_has_tag(PIER)]
        assert (root.get_actor_location() - unreal.Vector(-17500., -9000., 600.)).length() < .01
        assert root.actor_has_tag("ScalebornWaterfrontAssembly")
        original = {key: actor for key, actor in actors.items() if actor.get_attach_parent_actor() == root}
        boats = [actor for actor in actors.values() if actor.get_actor_label().startswith("Moored Viking boat")]
        assert len(boats) == 2 and all(actor.get_attach_parent_actor() is None for actor in boats)
        report["boats"] = []
        for boat in boats:
            component = boat.static_mesh_component
            assert component.static_mesh.get_name() == "SM_VikingBoat_01a"
            bounds = component.static_mesh.get_bounding_box()
            report["boats"].append({**signature(boat), "name": boat.get_name(), "mesh_box_min": bounds.min.to_tuple(),
                                    "mesh_box_max": bounds.max.to_tuple()})
        excluded = {*original, root.get_name()}
        if save:
            assert {row["actor"] for row in moorings["boats"]} == {actor.get_name() for actor in boats}
            excluded.update(actor.get_name() for actor in boats)
        preserved = {key: signature(actor) for key, actor in actors.items() if key not in excluded}

        # PIE translates the level to the atlas Northeast Reach anchor.
        pixel = 1271896.82 / 3072
        anchor = unreal.Vector((1572 - 657) * pixel, (2585 - 1427) * pixel, 0)
        plan = copy.deepcopy(read(input_path))

        def local(point):
            return (unreal.Vector(*point) - anchor).to_tuple()

        plan["deck_root_cm"] = local(plan["deck_root_cm"])
        plan["bed_origin_cm"] = local(plan["bed_origin_cm"])
        for join in ("deck_join_cm", "land_join_cm"):
            plan["ramp"][join] = local(plan["ramp"][join])
        for pile in plan["piles"]:
            pile["center_xy_cm"] = local([*pile["center_xy_cm"], 0])[:2]
        timber, parts, deck, piles = place_in_editor(root, original, plan)
        assert timber == expected_timber, timber
        if save:
            for row in moorings["boats"]:
                row["world_cm"] = local(row["world_cm"])
            boats, water = install_moorings(root, actors, plan, moorings,
                                            preview["second_epoch"]["layout"]["scoped_swim_volume"])
            report["installed_boats"] = [signature(boat) for boat in boats]
            report["water"] = water
        assert {key: signature(actor) for key, actor in actors.items() if key not in excluded} == preserved
        assert set(original) <= {actor.get_name() for actor in ACTORS.get_all_level_actors()}
        assert digest(MAP) == before_hash
        if save:
            report["backup"] = str(save_level_with_backup(before_hash))
        report.update(untouched_actors=len(preserved), root=signature(root), timber=timber,
                      parts=[signature(part) for part in parts], deck=[name(actor) for actor in deck],
                      piles=piles, after_sha256=digest(MAP), map_saved=save,
                      stage="saved fitted map" if save else "audited in memory", passed=True)
    except Exception:
        report["error"] = traceback.format_exc()
        unreal.log_error(report["error"])
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    unreal.SystemLibrary.quit_editor()


run()
