"""Install and audit the full-residency cobblestone copy on the fitted Southeast map."""

import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import traceback

import unreal

SOURCE = "/Game/CastleTown/Static_Mesh/Cobblestone_Road/SM_Cobbles_4M"
RESIDENT = "/Game/Scaleborn/World/Locations/SoutheastArenaFit/SM_ArenaCobblestones"
MAP = "/Game/Scaleborn/World/Locations/LV_SoutheastCoast"
SOURCE_HASH = "687734F2D7A2CCC7DD66DC57035B80C2F1C3DBE69E787C3870F9EC4DB38DBF59"
MAP_HASH = "CC081DBB1DEFBA5513CAF24F8DC020771B8EB3282EAADBB786DB92E5790ED12E"
MATERIAL = "/Game/CastleTown/Materials/Instances/MI_Cobblestone_A.MI_Cobblestone_A"
FULL_RESIDENCY = 0xFFFFFFFF

PROJECT = Path(unreal.Paths.project_dir()).resolve()
OUTPUT = Path(os.environ["SCALEBORN_COBBLE_INSTALL_OUTPUT"]).resolve()
VERIFY = os.environ.get("SCALEBORN_COBBLE_INSTALL_PHASE") == "Verify"
SCRIPTS = PROJECT / "Scripts"
sys.path.insert(0, str(SCRIPTS))
from preflight_southeast_arena_assembly import actor_row

LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)


def source_file(package, extension):
    return PROJECT / "Content" / (package.removeprefix("/Game/") + extension)


def object_path(package):
    return f"{package}.{package.rsplit('/', 1)[-1]}"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest().upper()


def snapshot(actors):
    return {actor.get_name(): actor_row(actor) for actor in actors}


def canonical_hash(rows):
    return hashlib.sha256(json.dumps(rows, sort_keys=True, separators=(",", ":")).encode()).hexdigest().upper()


def qualify_mesh(mesh, residency):
    assert isinstance(mesh, unreal.StaticMesh)
    settings = mesh.get_editor_property("nanite_settings")
    assert settings.get_editor_property("enabled")
    assert settings.get_editor_property("target_minimum_residency_in_kb") == residency
    assert mesh.get_num_triangles(0) == 20535
    materials = [slot.material_interface.get_path_name() for slot in mesh.get_editor_property("static_materials")]
    assert materials == [MATERIAL], materials


def install(actors, before, map_file, resident_file, report):
    assert digest(map_file) == MAP_HASH, "Installed Arena map differs from the qualified input"
    assert not resident_file.exists() and not ASSETS.does_asset_exist(RESIDENT)
    sources = [actor for actor in actors if before[actor.get_name()].get("mesh") == object_path(SOURCE)]
    assert len(sources) == 80, f"Expected 80 scoped cobblestone actors, found {len(sources)}"
    assert all(not before[actor.get_name()]["collision_enabled"] for actor in sources)
    roads = PROJECT / "Saved/PlanVerification/SoutheastArenaPostApplyAudit-149bc675.json"
    audited = json.loads(roads.read_text(encoding="utf-8-sig"))
    assessed_roads = {row["name"] for row in audited["retained_road_poses"]}
    selected_names = {actor.get_name() for actor in sources}
    assert len(assessed_roads) == 9 and assessed_roads <= selected_names
    assert audited["qualified"] and audited["map_after_sha256"] == MAP_HASH
    backup = OUTPUT / "LV_SoutheastCoast-before-cobble-residency.umap"
    assert not backup.exists()
    shutil.copy2(map_file, backup)
    assert digest(backup) == MAP_HASH

    original = ASSETS.load_asset(SOURCE)
    qualify_mesh(original, 0)
    mesh = ASSETS.duplicate_asset(SOURCE, RESIDENT)
    assert isinstance(mesh, unreal.StaticMesh)
    nanite = mesh.get_editor_property("nanite_settings")
    nanite.set_editor_property("target_minimum_residency_in_kb", FULL_RESIDENCY)
    mesh.set_editor_property("nanite_settings", nanite)
    qualify_mesh(mesh, FULL_RESIDENCY)
    assert ASSETS.save_loaded_asset(mesh, only_if_is_dirty=False)

    expected = before.copy()
    for actor in sources:
        name = actor.get_name()
        expected[name] = dict(before[name], mesh=object_path(RESIDENT))
        assert actor.static_mesh_component.set_static_mesh(mesh), name
    after = snapshot(actors)
    drift = [name for name, row in after.items() if expected.get(name) != row]
    assert after == expected, f"Unexpected actor changes: {drift[:15]}"
    assert LEVELS.save_current_level()
    assert digest(map_file) != MAP_HASH
    report.update(map_before_sha256=MAP_HASH, backup=str(backup), mesh_path=RESIDENT, scoped_actor_count=80,
                  matched_road_tiles=sorted(assessed_roads), source_actor_count=len(actors),
                  actor_inventory_sha256=canonical_hash(after), changed_actors=sorted(selected_names))


def main(report):
    assert OUTPUT.parent == Path("F:/ScalebornWork/Temp").resolve()
    assert OUTPUT.name.startswith("ScalebornArenaResidencyInstall-")
    assert OUTPUT.is_dir()
    source = source_file(SOURCE, ".uasset")
    map_file = source_file(MAP, ".umap")
    resident_file = source_file(RESIDENT, ".uasset")
    assert digest(source) == SOURCE_HASH
    assert LEVELS.load_level(MAP)
    actors = ACTORS.get_all_level_actors()
    before = snapshot(actors)
    assert len(before) == len(actors)
    if VERIFY:
        applied = json.loads((OUTPUT / "Apply.json").read_text(encoding="utf-8"))
        assert applied["passed"] and applied["map_after_sha256"] == digest(map_file)
        assert applied["mesh_sha256"] == digest(resident_file)
        assert applied["actor_inventory_sha256"] == canonical_hash(before)
        qualify_mesh(ASSETS.load_asset(RESIDENT), FULL_RESIDENCY)
        report.update(scoped_actor_count=applied["scoped_actor_count"], matched_road_tiles=applied["matched_road_tiles"],
                      actor_inventory_sha256=canonical_hash(before))
    else:
        install(actors, before, map_file, resident_file, report)
    assert digest(source) == SOURCE_HASH
    report.update(passed=True, phase="verify" if VERIFY else "apply", source_sha256=SOURCE_HASH,
                  map_after_sha256=digest(map_file), mesh_sha256=digest(resident_file))


report = {}
try:
    main(report)
except Exception:
    report.update(passed=False, error=traceback.format_exc())
finally:
    with (OUTPUT / ("Verify.json" if VERIFY else "Apply.json")).open("x", encoding="utf-8") as file:
        json.dump(report, file, indent=2)
    unreal.SystemLibrary.quit_editor()
