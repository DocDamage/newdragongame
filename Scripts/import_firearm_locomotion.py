"""Retarget the directional loops needed by Scarlett's firearm locomotion."""
import json
from pathlib import Path
import runpy
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
vault = project.parent.parent / "VaultCache/FabLibrary"
source = next(vault.glob("Pistol_and_Rifle_Locomotion_Animations_1700-*")) / "fbx/gaspfix_extracted/GaspFix"
source_path = "/Game/ScalebornAnimationSources/Firearms"
target_path = "/Game/Scaleborn/Rider/Retargeted/Firearms"
base = runpy.run_path(str(project / "Scripts/build_rider_animations.py"))
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
registry = unreal.AssetRegistryHelpers.get_asset_registry()

directions = {"F": "Forward", "FR": "ForwardRight", "RR": "Right", "BR": "BackRight",
              "B": "Back", "BL": "BackLeft", "LL": "Left", "FL": "ForwardLeft"}


def import_fbx(path, folder, skeleton=None):
    key = f"{folder}/{path.stem}"
    if assets.does_asset_exist(key):
        return unreal.load_asset(key)

    ui = unreal.FbxImportUI()
    ui.set_editor_properties(dict(
        automated_import_should_detect_type=False,
        mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION if skeleton else unreal.FBXImportType.FBXIT_SKELETAL_MESH,
        import_as_skeletal=True, import_mesh=not skeleton, import_animations=bool(skeleton),
        import_materials=False, import_textures=False, skeleton=skeleton,
    ))
    task = unreal.AssetImportTask()
    task.set_editor_properties(dict(filename=str(path), destination_path=folder, destination_name=path.stem,
                                    automated=True, replace_existing=False, save=True, options=ui,
                                    factory=unreal.FbxFactory()))
    tools.import_asset_tasks([task])
    kind = unreal.AnimSequence if skeleton else unreal.SkeletalMesh
    item = next((obj for obj in task.get_objects() if isinstance(obj, kind)), None)
    if item is None:
        raise RuntimeError(f"Could not import {path} as {kind.__name__}")
    return item


def selected_sources(kind):
    root = source / f"_Fixed{kind}"
    result = {"Idle": root / "Idle" / f"M_Neutral_Stand_Idle_Loop_{kind}.FBX",
              "CrouchIdle": root / "Idle" / f"M_Neutral_Crouch_Idle_Loop_{kind}.FBX"}
    for gait in ("Walk", "Run", "Crouch"):
        for short, long in directions.items():
            result[f"{gait}{long}"] = root / gait / f"M_Neutral_{gait}_Loop_{short}_{kind}.FBX"
    return result


def main():
    source_mesh = import_fbx(source / "Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin.FBX", source_path)
    skeleton = source_mesh.get_editor_property("skeleton")
    target = base["require_asset"](base["RIDER_MESH"])
    target_skeleton = target.get_editor_property("skeleton")
    catalog = base["require_asset"]("/Game/Scaleborn/Rider/Weapons/DA_ScarlettWeaponAnimations")
    clips = dict(catalog.get_editor_property("clips"))
    report = {}
    for kind in ("Pistol", "Rifle"):
        imported = {role: import_fbx(path, f"{source_path}/{kind}", skeleton) for role, path in selected_sources(kind).items()}
        items = {role: registry.get_asset_by_object_path(obj.get_path_name()) for role, obj in imported.items()}
        retargeted = base["retarget"](
            kind, list(items.values()), target, output=f"{target_path}/{kind}", source_mesh=source_mesh.get_path_name(),
            donor=base["UE5_RETARGETER"])
        for role, item in items.items():
            target_clip = retargeted[str(item.package_name)]
            if target_clip.get_editor_property("skeleton") != target_skeleton:
                raise RuntimeError(f"Incorrect skeleton for {role}")
            unreal.AnimationLibrary.set_root_motion_enabled(target_clip, False)
            unreal.AnimationLibrary.set_is_root_motion_lock_forced(target_clip, True)
            unreal.AnimationLibrary.set_root_motion_lock_type(target_clip, unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
            assets.save_loaded_asset(target_clip, False)
            clip_id = f"Weapons/{kind}/{role}"
            clips[clip_id] = target_clip
            report[clip_id] = round(target_clip.get_play_length(), 3)
    catalog.set_editor_property("clips", clips)
    if not assets.save_loaded_asset(catalog, False):
        raise RuntimeError("Could not save firearm routes")
    return report


output = project / "Saved/firearm_retarget_import.json"
try:
    report = main()
    output.write_text(json.dumps({"passed": True, "clips": report}, indent=2), encoding="utf-8")
except Exception:
    result = traceback.format_exc()
    output.write_text(json.dumps({"passed": False, "error": result}, indent=2), encoding="utf-8")
    unreal.log_error(result)
