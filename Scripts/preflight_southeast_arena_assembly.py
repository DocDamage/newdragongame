"""Resolve the installed Southeast arena plan and fingerprint the protected map actors."""

from collections import Counter
import hashlib
import json
from math import atan2, degrees, floor, hypot
import os
from pathlib import Path
import sys
import traceback

import unreal


sys.path.insert(0, str(Path(__file__).resolve().parent))
import southeast_harbor_road_fit as coast


ARENA_MESH_FOLDER = "/Game/Gladiator_Arena/Mesh/"
BRAZIER_MESH = "/Game/CastleTown/Static_Mesh/Props/SM_FirePit_01.SM_FirePit_01"
STONE_MATERIAL = "MI_Trim02_a"
SAND_MATERIAL = "MI_Sand"
TERRAIN_SOURCE = "Saved/ReferenceCoast/MedievalKingdom.json"
ARENA_CENTER = (6400., 850.)


def transform_row(actor):
    pose = actor.get_actor_transform()
    q = pose.rotation
    return {"location_cm": coast.xyz(pose.translation), "quat_xyzw": [q.x, q.y, q.z, q.w],
            "scale": coast.xyz(pose.scale3d)}


def actor_row(actor):
    parent = actor.get_attach_parent_actor()
    row = {"path": actor.get_path_name(), "name": actor.get_name(), "label": actor.get_actor_label(),
           "class": actor.get_class().get_name(), "pose": transform_row(actor),
           "tags": sorted(str(tag) for tag in actor.tags), "hidden": actor.get_editor_property("hidden"),
           "parent": parent.get_path_name() if parent else None}
    if isinstance(actor, unreal.StaticMeshActor):
        component = actor.static_mesh_component
        mesh = component.static_mesh
        row.update(mesh=mesh.get_path_name() if mesh else None,
                   materials=[material.get_path_name() if material else None for material in component.get_materials()],
                   collision_profile=str(component.get_collision_profile_name()), collision_enabled=component.is_collision_enabled())
    return row


def same_vector(a, b, tolerance=.05):
    return len(a) == len(b) and all(abs(x - y) <= tolerance for x, y in zip(a, b))


def candidate_for_role(actor, planned):
    component = actor.static_mesh_component if isinstance(actor, unreal.StaticMeshActor) else None
    mesh = component.static_mesh if component else None
    name = planned.get("mesh") or planned.get("mesh_or_actor_type")
    if mesh:
        expected_path = BRAZIER_MESH if planned["role"] == "brazier_visual" else f"{ARENA_MESH_FOLDER}{name}.{name}"
        if mesh.get_path_name() != expected_path:
            return False
    elif actor.get_class().get_name() != name:
        return False

    authored = planned.get("authored_pose")
    if authored:
        yaw = (actor.get_actor_rotation().yaw - authored["yaw_deg"] + 180.) % 360. - 180.
        return (same_vector(coast.xyz(actor.get_actor_location()), authored["local_cm"])
                and same_vector(coast.xyz(actor.get_actor_scale3d()), authored["scale"], .001)
                and abs(yaw) < .05)
    if planned["role"] == "portal":
        yaw = (actor.get_actor_rotation().yaw - planned["yaw_deg"] + 180.) % 360. - 180.
        return (same_vector(coast.xyz(actor.get_actor_location()), planned["authored_local_cm"])
                and same_vector(coast.xyz(actor.get_actor_scale3d()), planned["scale"], .001)
                and abs(yaw) < .05)

    expected = planned.get("authored_semantic_anchor_xy_cm", (6400., 850.))
    at = actor.get_actor_location()
    if mesh:
        b = mesh.get_bounding_box()
        at = component.get_world_transform().transform_location((b.min + b.max) * .5)
    return hypot(at.x - expected[0], at.y - expected[1]) < .5


def scoped_actors(scene, dry_plan):
    plans = dry_plan["actors"]
    expected = Counter(row["label"] for row in plans)
    candidates = [actor for actor in scene if actor.get_actor_label() in expected and actor.actor_has_tag("ScalebornGeneratedLocation")]
    assert Counter(actor.get_actor_label() for actor in candidates) == expected
    selected, rows = {}, {}
    for planned in plans:
        possible = [actor for actor in candidates if actor.get_actor_label() == planned["label"] and candidate_for_role(actor, planned)]
        assert len(possible) == 1, (planned["role"], [actor.get_path_name() for actor in possible])
        actor = possible[0]
        row = actor_row(actor)
        expected_collision = planned.get("authored_collision_profile")
        if expected_collision:
            assert row.get("collision_profile") == expected_collision, (planned["role"], row)
            assert row["collision_enabled"] == (expected_collision != "NoCollision"), (planned["role"], row)
        selected[planned["role"]] = actor
        rows[planned["role"]] = row
    assert len(selected) == len(set(selected.values())) == dry_plan["expected_actor_count"] == 55
    return selected, rows


def trial_references(selected):
    trial = selected["trial"]
    opening = list(trial.get_editor_property("opening_guards"))
    reinforcements = list(trial.get_editor_property("reinforcement_posts"))
    reward = trial.get_editor_property("reward_post")
    assert opening == [selected[role] for role in ("opening_shield", "opening_charger", "opening_archer")]
    assert reinforcements == [selected[role] for role in ("reinforcement_shield", "reinforcement_charger")]
    assert reward == selected["reward_post"]
    assert all(actor.get_outer() == trial.get_outer() for actor in [*opening, *reinforcements, reward])
    assert selected["portal"].actor_has_tag("ScalebornSoutheastArenaArchitecture")
    assert selected["outer_approach"].actor_has_tag("ScalebornSoutheastArenaApproachMarker")
    assert selected["inside_entry"].actor_has_tag("ScalebornSoutheastArenaEntryMarker")
    return {"trial": trial.get_path_name(), "opening": [actor.get_path_name() for actor in opening],
            "reinforcement": [actor.get_path_name() for actor in reinforcements], "reward": reward.get_path_name()}


def protected(scene, selected, approved):
    tiles, road = coast.paving_at(scene, unreal.Vector(), expect_original=False)
    for actor in road:
        row = coast.actor_state(actor)
        before = approved["fit"]["chosen"]["poses"][actor.get_name()]
        assert all(same_vector(row[key], before[key], .005) for key in ("position_cm", "rotation_deg", "scale")), row
    scoped = {actor.get_path_name() for actor in selected.values()}
    original = [actor_row(actor) for actor in scene if actor.get_path_name() not in scoped]
    original.sort(key=lambda actor: actor["path"])
    assert len(original) + len(scoped) == len(scene)
    digest = hashlib.sha256(json.dumps(original, sort_keys=True, separators=(",", ":")).encode()).hexdigest().upper()
    return {"actor_count": len(original), "actor_sha256": digest, "actors": original,
            "original_road_actor_count": len(tiles), "retained_road_poses": [coast.actor_state(actor) for actor in road]}


def materials_and_inputs(project, selected, arena_rows, dry_plan):
    for role, actor in selected.items():
        if not isinstance(actor, unreal.StaticMeshActor):
            continue
        component = actor.static_mesh_component
        mesh = component.static_mesh
        slots = mesh.get_editor_property("static_materials")
        arena_rows[role]["materials_by_slot"] = [
            {"slot": str(slot.get_editor_property("material_slot_name")), "effective_material": component.get_material(index).get_path_name()}
            for index, slot in enumerate(slots)]
        names = {mat.get_name() for mat in component.get_materials() if mat}
        if "_wall_" in role or role == "portal":
            assert STONE_MATERIAL in names, (role, names)
        if role == "sand_floor":
            mesh_editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
            active = []
            for section in range(mesh.get_num_sections(0)):
                slot = mesh_editor.get_lod_material_slot(mesh, 0, section)
                assert 0 <= slot < len(slots), (section, slot)
                active.append({"section": section, "slot_index": slot, "material": component.get_material(slot).get_path_name()})
            arena_rows[role]["lod0_material_sections"] = active
            arena_rows[role]["lod0_fallback_sections"] = [row for row in active if row["material"].startswith("/Engine/")]
            assert any(row["material"].endswith(f".{SAND_MATERIAL}") for row in active), active
    assets = {path for row in arena_rows.values() for path in [row.get("mesh"), *row.get("materials", [])]
              if path and path.startswith("/Game/")}
    fingerprints = {path: coast.digest(coast.package_path(project, path)) for path in sorted(assets)}
    for name, source in dry_plan["asset_provenance"].items():
        asset = f"{ARENA_MESH_FOLDER}{name}.{name}"
        assert fingerprints[asset] == source["editor_asset_sha256"], asset
    terrain_asset = coast.package_path(project, coast.TERRAIN)
    terrain = {"terrain_source": coast.digest(project / TERRAIN_SOURCE), "live_collision_mesh": coast.digest(terrain_asset),
               "shoreline_owner_grid": coast.digest(project / "Content/Scaleborn/World/ReferenceCoast/Shoreline.bin")}
    assert terrain["terrain_source"] == dry_plan["terrain_source_sha256"]
    assert terrain["live_collision_mesh"] == dry_plan["owner5_terrain_asset_sha256"]
    return fingerprints, terrain


def source_ground(project, dry):
    source = json.loads((project / TERRAIN_SOURCE).read_text(encoding="utf-8"))
    x, y = dry["world_arena_center_xy_cm"]
    terrain = coast.HeightMesh([unreal.Vector(*v) for v in source["vertices"]], source["triangles"],
                               scope=(x - 2600., x + 2600., y - 2600., y + 2600.), front_sign=-1)
    shoreline = (project / "Content/Scaleborn/World/ReferenceCoast/Shoreline.bin").read_bytes()
    width = int.from_bytes(shoreline[4:8], "little")
    assert shoreline[:4] == b"SBC1" and width == 3072 and len(shoreline) == 8 + width * width * 3
    owners = memoryview(shoreline)[8 + width * width * 2:]

    def at(x_local, y_local):
        wx, wy = x + x_local - ARENA_CENTER[0], y + y_local - ARENA_CENTER[1]
        u = floor(1427.5 + wy / coast.COAST_PIXEL_CM)
        v = floor(1572.5 - wx / coast.COAST_PIXEL_CM)
        z = terrain.top(wx, wy)
        assert 0 <= u < width and 0 <= v < width and owners[v * width + u] == 5 and z is not None, (wx, wy, z)
        return z

    return at


def fitted_ring(actor, vertices, planned, ground):
    transform = actor.static_mesh_component.get_world_transform()
    positions = [transform.transform_location(p) for p in vertices]
    lowest = min(p.z for p in positions)
    base = [p for p in positions if p.z - lowest <= 25.]
    ring_center_deg = 90. + 20. * planned["sector"]
    radial = []
    support = []
    for p in base:
        dx, dy = p.x - ARENA_CENTER[0], p.y - ARENA_CENTER[1]
        angle = (degrees(atan2(dy, dx)) - ring_center_deg + 180.) % 360. - 180.
        radial.append((angle, hypot(dx, dy)))
        support.append(ground(p.x, p.y))
    support_range = [min(support), max(support)]
    assert same_vector(support_range, planned["foundation"]["support_range_cm"], .08), (planned["role"], support_range)
    low_angle = min(a for a, _ in radial)
    high_angle = max(a for a, _ in radial)
    entry = [r for a, r in radial if a <= low_angle + .15]
    exit = [r for a, r in radial if a >= high_angle - .15]
    datum = planned["candidate_actor_z_cm"]
    return {"source_base_vertices": len(base), "verified_ground_range_cm": support_range,
            "largest_underfill_cm": max(0., datum - support_range[0]), "largest_embed_cm": max(0., support_range[1] - datum),
            "arc_range_relative_deg": [low_angle, high_angle],
            "start_radius_range_cm": [min(entry), max(entry)], "finish_radius_range_cm": [min(exit), max(exit)]}


def portal_clearance(actor, vertices, faces, z, ground):
    offset = z - actor.get_actor_location().z
    pose = actor.static_mesh_component.get_world_transform()
    path_x, entry_y = 6400., -1490.
    grade = ground(path_x, -570.)
    points = [pose.transform_location(p) for p in vertices]
    projection = coast.HeightMesh([unreal.Vector(p.x - path_x, p.z + offset - grade, p.y - entry_y) for p in points], faces)
    samples = [{"lateral_cm": x, "height_cm": h, "triangle_cm_along_lane": projection.top(x, h)}
               for x in (-35., -17.5, 0., 17.5, 35.) for h in (30., 60., 90., 120., 160.)]
    return {"measured_owner5_floor_cm": grade, "candidate_rays": samples,
            "candidate_body_intersections": sum(row["triangle_cm_along_lane"] is not None for row in samples)}


def sand_drape(actor, vertices, faces, ground):
    pose = actor.static_mesh_component.get_world_transform()
    points = [pose.transform_location(p) for p in vertices]
    middle = (min(p.z for p in points) + max(p.z for p in points)) * .5
    original = coast.HeightMesh(points, faces)
    drape = coast.HeightMesh([unreal.Vector(p.x, p.y, ground(p.x, p.y) + 1.5 + (p.z - middle) * .25)
                             for p in points], faces, front_sign=-1)
    reveal, retained_holes, new_gaps = [], 0, 0
    for x in range(-1400, 1401, 25):
        for y in range(-1400, 1401, 25):
            if x * x + y * y > 1400 ** 2:
                continue
            at = ARENA_CENTER[0] + x, ARENA_CENTER[1] + y
            top = drape.top(*at)
            if top is not None:
                reveal.append(top - ground(*at))
            elif original.top(*at) is None:
                retained_holes += 1
            else:
                new_gaps += 1
    return {"samples_with_visible_terrain_fit": len(reveal), "retained_source_cutout_samples": retained_holes,
            "new_gap_samples": new_gaps, "reveal_range_cm": [min(reveal), max(reveal)], "below_terrain_samples": sum(z <= 0. for z in reveal)}


def no_save_candidate(project, selected, dry):
    ground = source_ground(project, dry)
    report = {"roles": {}, "ring_seams": []}
    geometry = {}
    for planned in dry["actors"]:
        role = planned["role"]
        actor = selected[role]
        position = actor.get_actor_location()
        row = report["roles"][role] = {"actor": actor.get_path_name(), "original_location_cm": coast.xyz(position)}
        if role in {"portal", "sand_floor"} or "_wall_" in role:
            mesh = actor.static_mesh_component.static_mesh
            key = mesh.get_path_name()
            if key not in geometry:
                geometry[key] = coast.render_mesh(mesh)
            vertices, faces = geometry[key]
        if role == "sand_floor":
            row["drape"] = sand_drape(actor, vertices, faces, ground)
            assert not row["drape"]["new_gap_samples"] and not row["drape"]["below_terrain_samples"], row
            continue
        candidate = planned.get("candidate_actor_z_cm")
        if candidate is None:
            surface = ground(*planned["authored_semantic_anchor_xy_cm"])
            assert abs(surface - planned["candidate_ground_z_cm"]) < .08, (role, surface)
            candidate = planned["candidate_semantic_anchor_z_cm"]
            if isinstance(actor, unreal.StaticMeshActor):
                component = actor.static_mesh_component
                box = component.static_mesh.get_bounding_box()
                pose = component.get_world_transform()
                bottom = min(pose.transform_location(unreal.Vector(x, y, z)).z for x in (box.min.x, box.max.x)
                             for y in (box.min.y, box.max.y) for z in (box.min.z, box.max.z))
                candidate += position.z - bottom
        row["target_location_cm"] = [position.x, position.y, candidate]
        if "_wall_" in role:
            row["foundation"] = fitted_ring(actor, vertices, planned, ground)
        if role == "portal":
            row["clearance"] = portal_clearance(actor, vertices, faces, candidate, ground)
            assert row["clearance"]["candidate_body_intersections"] == 0
    for ring in ("outer", "inner"):
        sectors = (*range(10, 18), *range(0, 9))
        for a, b in zip(sectors, sectors[1:]):
            left = report["roles"][f"{ring}_wall_{a:02}"]["foundation"]["finish_radius_range_cm"]
            right = report["roles"][f"{ring}_wall_{b:02}"]["foundation"]["start_radius_range_cm"]
            report["ring_seams"].append({"ring": ring, "sectors": [a, b],
                                          "shared_radial_support_cm": min(left[1], right[1]) - max(left[0], right[0])})
    return report


def run(report):
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
    map_file = coast.package_path(project, coast.MAP)
    dry_path = Path(os.environ["SCALEBORN_ARENA_DRY_FIT"])
    approved = json.loads(Path(os.environ["SCALEBORN_HARBOR_ROAD_APPLIED"]).read_text(encoding="utf-8"))
    dry = json.loads(dry_path.read_text(encoding="utf-8"))
    before = coast.digest(map_file)
    report.update(operation="ArenaPreflight", passed=False, map_before_sha256=before, dry_fit_sha256=coast.digest(dry_path))
    assert before == os.environ["SCALEBORN_HARBOR_ROAD_MAP_SHA256"] == dry["map_sha256"] == approved["map_after_sha256"]
    assert approved["operation"] == "Apply" and approved["passed"] and approved["qualified"]
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    assert levels.load_level(coast.MAP), coast.MAP
    editor_actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    scene = editor_actors.get_all_level_actors()
    selected, arena = scoped_actors(scene, dry)
    report["arena_actors"] = arena
    report["trial_references"] = trial_references(selected)
    report["protected"] = protected(scene, selected, approved)
    report["asset_sha256"], report["terrain_sha256"] = materials_and_inputs(project, selected, arena, dry)
    if os.getenv("SCALEBORN_ARENA_PREVIEW") == "1":
        report["no_save_candidate"] = no_save_candidate(project, selected, dry)
        assert report["protected"]["actor_sha256"] == protected(editor_actors.get_all_level_actors(), selected, approved)["actor_sha256"]
        assert all(transform_row(actor) == arena[role]["pose"] for role, actor in selected.items())
    report["map_after_sha256"] = coast.digest(map_file)
    assert report["map_after_sha256"] == before
    report["passed"] = True


def main():
    report = {}
    output = Path(os.environ["SCALEBORN_HARBOR_ROAD_REPORT"])
    assert not output.exists(), output
    try:
        run(report)
    except Exception:
        report["error"] = traceback.format_exc()
        unreal.log_error(report["error"])
    report["finished"] = True
    output.write_text(json.dumps(report, indent=2), encoding="utf-8")
    unreal.SystemLibrary.quit_editor()


if __name__ in {"__main__", "<run_path>"}:
    main()
