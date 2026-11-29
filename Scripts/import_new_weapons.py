"""Import the prepared rider weapons and retarget selected Fab combat clips."""
import importlib.util
import json
from pathlib import Path
import runpy
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
SAVED = PROJECT / "Saved"
OUTPUT = "/Game/Scaleborn/Rider/Weapons/New"
WEAPONS = ("SharkhookSpear", "OrnamentalSpear", "WoodenStaff", "NecromancerStaff", "MoltenFaceHammer", "ButcherKnife")
SPEAR = {
    "SpearIdle": "A_2H_Idle_01",
    "SpearWalk": "A_2H_walk_01",
    "SpearRun": "A_2H_run_01",
    "SpearThrust": "A_2H_01_Thrust_Mid",
    "SpearSweep": "A_2H_01_Swing_HorizontalMid",
    "SpearRising": "A_2H_01_Swing_VerticalUp",
    "SpearOverhead": "A_2H_01_Swing_VerticalDown",
}
HAMMER = {
    "HammerIdle": "AS_1-IDLE-LOOP-VUE5",
    "HammerWalk": "AS_2-Walk_straight_ahead-LOOP-VUE5",
    "HammerRun": "AS_2-Run_straight_ahead-LOOP-VUE5",
    "HammerStrike1": "AS_3-Move1-Take1-VUE5",
    "HammerStrike2": "AS_3-Move2-VUE5",
    "HammerStrike3": "AS_3-Move3-VUE5",
    "HammerHeavy": "AS_3-Move4-VUE5",
}
# Each hammer source take contains several swings. Use one strike per combo input.
HAMMER_SEGMENTS = {
    "HammerStrike1": (17, 44),
    "HammerStrike2": (60, 94),
    "HammerStrike3": (46, 71),
    "HammerHeavy": (55, 83),
}
assets = unreal.EditorAssetLibrary
registry = unreal.AssetRegistryHelpers.get_asset_registry()


def import_weapon(name):
    destination = f"{OUTPUT}/{name}"
    path = f"{destination}/SM_{name}"
    if not assets.does_asset_exist(path):
        manager = unreal.InterchangeManager.get_interchange_manager_scripted()
        source = unreal.InterchangeManager.create_source_data(str(SAVED / "NewWeaponImport" / f"SM_{name}.glb"))
        params = unreal.ImportAssetParameters()
        params.is_automated = True
        if not manager.import_asset(destination, source, params):
            raise RuntimeError(f"Could not import {name}")
        meshes = [item.get_asset() for item in registry.get_assets_by_path(destination, recursive=True)
                  if item.asset_class_path.asset_name == "StaticMesh"]
        if len(meshes) != 1:
            raise RuntimeError(f"Expected one static mesh for {name}, found {len(meshes)}")
        mesh = meshes[0]
        if mesh.get_path_name().split(".")[0] != path:
            if not assets.rename_asset(mesh.get_path_name(), path):
                raise RuntimeError(f"Could not name the mesh for {name}")
            mesh = unreal.load_asset(path)
        assets.save_directory(destination, only_if_is_dirty=False)
    else:
        mesh = unreal.load_asset(path)
    bounds = mesh.get_bounding_box()
    span = bounds.max - bounds.min
    materials = mesh.get_editor_property("static_materials")
    if span.z <= max(span.x, span.y) or not materials or not all(item.material_interface for item in materials):
        raise RuntimeError(f"Unexpected bounds or materials: {path} {span} ({len(materials)} slots)")
    return {"path": path, "height_cm": round(span.z, 1), "materials": len(materials)}


def retarget(build, folder, prefix, selected, source_mesh, donor):
    names = set(selected.values())
    found = {str(item.asset_name): item for item in registry.get_assets_by_path(folder, recursive=True)
             if item.asset_class_path.asset_name == "AnimSequence" and str(item.asset_name) in names}
    if set(found) != names:
        raise RuntimeError(f"Missing source clips: {sorted(names - set(found))}")
    result = build.retarget(prefix, list(found.values()), build.require_asset(build.RIDER_MESH),
                            output=f"{OUTPUT}/Animations/{prefix}", source_mesh=source_mesh, donor=donor)
    gameplay = {}
    bake = runpy.run_path(str(PROJECT / "Scripts/build_motifect_combat.py"))["make_segment"] if prefix == "Hammer" else None
    for name, source in selected.items():
        clip = result[str(found[source].package_name)]
        if bake and name in HAMMER_SEGMENTS:
            start, end = HAMMER_SEGMENTS[name]
            clip = bake(name, f"{OUTPUT}/Animations/{prefix}", clip.get_name(), start, end, 0,
                        build.require_asset(build.RIDER_MESH), output=f"{OUTPUT}/Animations/Gameplay",
                        root_motion=False)
        unreal.AnimationLibrary.set_root_motion_enabled(clip, False)
        unreal.AnimationLibrary.set_is_root_motion_lock_forced(clip, True)
        if not assets.save_loaded_asset(clip, False):
            raise RuntimeError(f"Could not save {name}")
        gameplay[f"Weapons/New/{name}"] = clip
    return gameplay


def retarget_full_hammer_pack(build):
    source = "/Game/Giant_Hammer_animations_Pack/Animations-VUE5"
    items = sorted(
        (item for item in registry.get_assets_by_path(source, recursive=True)
         if item.asset_class_path.asset_name == "AnimSequence"),
        key=lambda item: str(item.asset_name),
    )
    if len(items) != 54:
        raise RuntimeError(f"Expected 54 Giant Hammer animations, found {len(items)}")
    target = build.require_asset(build.RIDER_MESH)
    skeleton = target.get_editor_property("skeleton")
    copies = build.retarget(
        "Hammer", items, target, output=f"{OUTPUT}/Animations/Hammer",
        source_mesh="/Game/Giant_Hammer_animations_Pack/Characters/Mannequins/Meshes/SKM_Manny_Simple",
        donor=build.UE5_RETARGETER,
    )
    clips = {}
    for item in items:
        name = str(item.asset_name)
        clip = copies[str(item.package_name)]
        if not name.endswith("-VUE5") or clip.get_editor_property("skeleton") != skeleton:
            raise RuntimeError(f"Invalid Hammer retarget for {name}")
        unreal.AnimationLibrary.set_root_motion_enabled(clip, name.startswith("AS_2-Dash_"))
        unreal.AnimationLibrary.set_root_motion_lock_type(clip, unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
        unreal.AnimationLibrary.set_is_root_motion_lock_forced(clip, True)
        if not assets.save_loaded_asset(clip, False):
            raise RuntimeError(f"Could not save {name}")
        clips[f"Weapons/Hammer/{name.removesuffix('-VUE5')}"] = clip
    if len(clips) != len(items):
        raise RuntimeError("Duplicate Giant Hammer animation names")
    return clips


def main():
    spec = importlib.util.spec_from_file_location("rider_build", PROJECT / "Scripts/build_rider_animations.py")
    build = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(build)
    report = {"meshes": {}, "animations": {}, "errors": {}}
    for name in WEAPONS:
        try:
            report["meshes"][name] = import_weapon(name)
            unreal.log(f"SCALEBORN WEAPON IMPORT {name}: {report['meshes'][name]}")
        except Exception:
            report["errors"][name] = traceback.format_exc()
    packs = (
        ("Spear", "/Game/SpearAnimationsV2/Animations/Character/2Hand/Pose01", SPEAR,
         "/Game/SpearAnimationsV2/Mannequin/Character/Mesh/SK_Mannequin", build.UE4_RETARGETER),
        ("Hammer", "/Game/Giant_Hammer_animations_Pack/Animations-VUE5", HAMMER,
         "/Game/Giant_Hammer_animations_Pack/Characters/Mannequins/Meshes/SKM_Manny_Simple", build.UE5_RETARGETER),
    )
    library = build.get_or_create_library(build.WEAPON_LIBRARY)
    catalog = dict(library.get_editor_property("clips"))
    for prefix, folder, selected, source_mesh, donor in packs:
        try:
            clips = retarget(build, folder, prefix, selected, source_mesh, donor)
            catalog.update(clips)
            report["animations"].update({alias: round(clip.get_play_length(), 3) for alias, clip in clips.items()})
        except Exception:
            report["errors"][prefix] = traceback.format_exc()
    try:
        hammer_clips = retarget_full_hammer_pack(build)
        catalog.update(hammer_clips)
        report["giant_hammer"] = {
            alias: {"asset": clip.get_path_name(), "seconds": round(clip.get_play_length(), 3)}
            for alias, clip in hammer_clips.items()
        }
        unreal.log(f"SCALEBORN GIANT HAMMER RETARGETED {len(hammer_clips)} clips")
    except Exception:
        report["errors"]["GiantHammerPack"] = traceback.format_exc()
    library.set_editor_property("clips", catalog)
    if not assets.save_loaded_asset(library, False):
        raise RuntimeError("Could not save Scarlett's weapon clip library")
    (SAVED / "new_weapons_import.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    if report["errors"]:
        unreal.log_error(f"SCALEBORN WEAPON IMPORT errors: {report['errors']}")
    else:
        unreal.log("SCALEBORN WEAPON IMPORT PASS")


if __name__ == "__main__":
    try:
        main()
    finally:
        unreal.SystemLibrary.quit_editor()
