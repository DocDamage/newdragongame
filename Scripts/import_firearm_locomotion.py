"""Retarget Scarlett's directional gaits, transitions, turns, idles, and jump phases."""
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


def import_fbx(path, folder, skeleton=None, refresh=False):
    key = f"{folder}/{path.stem}"
    if not refresh and assets.does_asset_exist(key):
        return unreal.load_asset(key)

    animation = skeleton is not None
    ui = unreal.FbxImportUI()
    ui.set_editor_properties(dict(
        automated_import_should_detect_type=False,
        mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION if animation else unreal.FBXImportType.FBXIT_SKELETAL_MESH,
        import_as_skeletal=True, import_mesh=not animation, import_animations=animation,
        import_materials=False, import_textures=False, skeleton=skeleton,
    ))
    task = unreal.AssetImportTask()
    task.set_editor_properties(dict(filename=str(path), destination_path=folder, destination_name=path.stem,
                                    automated=True, replace_existing=refresh, save=True, options=ui,
                                    factory=unreal.FbxFactory()))
    tools.import_asset_tasks([task])
    kind = unreal.AnimSequence if animation else unreal.SkeletalMesh
    item = next((obj for obj in task.get_objects() if isinstance(obj, kind)), None)
    if item is None:
        raise RuntimeError(f"Could not import {path} as {kind.__name__}")
    return item


def selected_sources(kind):
    root = source / f"_Fixed{kind}"
    result = {"Idle": root / "Idle" / f"M_Neutral_Stand_Idle_Loop_{kind}.FBX",
              "CrouchIdle": root / "Idle" / f"M_Neutral_Crouch_Idle_Loop_{kind}.FBX"}
    def add(role, folder, source_id):
        path = root / folder / f"M_Neutral_{source_id}_{kind}.FBX"
        if not path.is_file() and "_FR_Rfoot" in source_id:
            path = root / folder / f"M_Neutral_{source_id.replace('_FR_Rfoot', '_FR_Rtfoot')}_{kind}.FBX"
        if not path.is_file():
            raise RuntimeError(f"Missing {kind} source for {role}: {path}")
        result[role] = path

    gaits = {name: directions for name in ("Walk", "Run", "Crouch")}
    gaits["Sprint"] = {short: directions[short] for short in ("F", "FL", "FR")}
    for gait, headings in gaits.items():
        for short, direction in headings.items():
            add(f"{gait}{direction}", gait, f"{gait}_Loop_{short}")
            for phase in ("Start", "Stop"):
                for foot, suffix in (("Lfoot", ""), ("Rfoot", "Alt")):
                    add(f"{gait}{phase}{direction}{suffix}", gait, f"{gait}_{phase}_{short}_{foot}")
        for degrees in (90, 180):
            for short, direction in (("L", "Left"), ("R", "Right")):
                add(f"{gait}Pivot{degrees}{direction}", gait, f"{gait}_Reface_Start_F_{short}_{degrees:03}")

    for stance, count in (("Stand", 6), ("Crouch", 5)):
        for index in range(1, count + 1):
            add(f"{stance}IdleBreak{index}", "Idle", f"{stance}_Idle_Break_v{index:02}")
        for degrees in (45, 90, 135, 180):
            for short, direction in (("L", "Left"), ("R", "Right")):
                folder = "Idle" if stance == "Stand" else "Crouch"
                label = "Stand_Turn" if stance == "Stand" else "Crouch_Idle_Turn"
                add(f"{stance}Turn{degrees}{direction}", folder, f"{label}_{degrees:03}_{short}")

    for gait in ("Stand", "Walk", "Run", "Sprint"):
        for foot, suffix in (("Lfoot", ""), ("Rfoot", "Alt")):
            add(f"JumpStart{gait}{suffix}", "Jump", f"Jump_F_Start_{gait}_{foot}")
            for intensity in ("Light", "Heavy"):
                add(f"Land{gait}{intensity}{suffix}", "Jump", f"Jump_F_Land_{gait}_{intensity}_{foot}")
    for short, direction in (("B", "Back"), ("LL", "Left"), ("RL", "Right")):
        for foot, suffix in (("Lfoot", ""), ("Rfoot", "Alt")):
            add(f"JumpStart{direction}{suffix}", "Jump", f"Jump_{short}_Start_{foot}")
    add("FallLoop", "Jump", "Jump_Loop_Fall")
    return result


def main():
    mesh_file = source / "Characters/UEFN_Mannequin/Meshes/SKM_UEFN_Mannequin.FBX"
    source_mesh = import_fbx(mesh_file, source_path)
    skeleton = source_mesh.get_editor_property("skeleton")
    if skeleton is None:
        source_mesh = import_fbx(mesh_file, source_path, refresh=True)
        skeleton = source_mesh.get_editor_property("skeleton")
    if skeleton is None or not assets.save_loaded_asset(skeleton, False):
        raise RuntimeError("Could not save the UEFN source skeleton")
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
