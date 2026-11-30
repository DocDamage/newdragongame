"""Retarget the three ActorCore dual-handgun motions supplied with the project."""
from pathlib import Path
import runpy
from zipfile import ZipFile

import unreal

PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
COMMON = runpy.run_path(str(PROJECT / "Scripts/import_run_like_hell.py"))
BUILD = COMMON["BUILD"]
ASSETS = unreal.EditorAssetLibrary
SOURCE = "/Game/ScalebornAnimationSources/ActorCoreDualWield"
RETARGETED = f"{BUILD['OUTPUT']}/Retargeted/ActorCoreDualWield"
STAGING = "ActorCoreDualWield"
CLIPS = {
    "DrawBehindBack": "dual_gun_draw_gun_behind_back_279371",
    "LowerGuns": "dual_gun_muzdn_end_pose_279349",
    "FireAdvance": "dual_gun_muzdn_mov_cool_shoot_279383",
}


def stage():
    staged = PROJECT / "Saved" / STAGING
    staged.mkdir(parents=True, exist_ok=True)
    pending = {f"{stem}.fbx" for stem in CLIPS.values() if not (staged / f"{stem}.fbx").is_file()}
    for archive in sorted((PROJECT.parent / "new animations").rglob("Actorcore*.zip")):
        if not pending:
            break
        with ZipFile(archive) as files:
            entries = {Path(entry.filename).name: entry for entry in files.infolist()}
            for name in pending & entries.keys():
                (staged / name).write_bytes(files.read(entries[name]))
                pending.remove(name)
    return staged, pending


def chains():
    yield "Spine", ("spine_01", "spine_05"), ("spine_01", "spine_05")
    yield "Neck", ("neck_01", "neck_02"), ("neck_01", "neck_02")
    yield "Head", ("head", "head"), ("head", "head")
    for suffix in ("l", "r"):
        for label, first, last in (("Clavicle", "clavicle", "clavicle"), ("Arm", "upperarm", "hand"),
                                   ("Leg", "thigh", "foot"), ("Toe", "ball", "ball")):
            bones = (f"{first}_{suffix}", f"{last}_{suffix}")
            yield f"{label}_{suffix}", bones, bones
        for finger in ("thumb", "index", "middle", "ring", "pinky"):
            bones = (f"{finger}_01_{suffix}", f"{finger}_03_{suffix}")
            yield f"{finger}_{suffix}", bones, bones


def import_animation(staged, stem, skeleton):
    path = f"{SOURCE}/{stem}"
    if not ASSETS.does_directory_exist(path):
        options = unreal.FbxImportUI()
        options.set_editor_properties(dict(automated_import_should_detect_type=False, import_as_skeletal=True,
                                            mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION,
                                            import_mesh=False, import_animations=True, import_materials=False,
                                            import_textures=False, skeleton=skeleton))
        options.anim_sequence_import_data.set_editor_property("use_default_sample_rate", True)
        task = unreal.AssetImportTask()
        task.set_editor_properties(dict(filename=str(staged / f"{stem}.fbx"), destination_path=path,
                                        automated=True, save=True, options=options))
        BUILD["asset_tools"].import_asset_tasks([task])
    for asset_path in ASSETS.list_assets(path, recursive=False):
        clip = ASSETS.load_asset(asset_path)
        if isinstance(clip, unreal.AnimSequence) and stem in clip.get_name() and "Open" not in clip.get_name():
            return clip
    raise RuntimeError(f"The ActorCore animation take {stem} was not imported")


def import_clips(mesh):
    # Once the sequences are retargeted, the bake can run from restored project assets alone.
    restored = {}
    for label, stem in CLIPS.items():
        path = f"{RETARGETED}/{label}"
        if ASSETS.does_asset_exist(path):
            restored[label] = BUILD["require_asset"](path)
    if len(restored) == len(CLIPS):
        return restored
    staged, pending = stage()
    if pending:
        unreal.log_warning("ActorCore archives are optional. Missing dual-handgun sources " + ", ".join(sorted(pending)))
        return {}

    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    mesh_name = "SK_ActorCoreDualWield"
    mesh_path = f"{SOURCE}/{mesh_name}"
    if not ASSETS.does_asset_exist(mesh_path):
        (staged / f"{mesh_name}.fbx").write_bytes((staged / f"{CLIPS['DrawBehindBack']}.fbx").read_bytes())
    source_mesh = COMMON["import_fbx"](mesh_name, destination=SOURCE, staging=STAGING)
    skeleton = source_mesh.get_editor_property("skeleton")
    source_rig = COMMON["create_rig"]("IK_ActorCoreDualWield", source_mesh, "pelvis", destination=SOURCE, pairs=chains)
    target_rig = COMMON["create_rig"]("IK_ScarlettDualWield", mesh, "pelvis", True, destination=SOURCE, pairs=chains)
    retargeter = COMMON["create_or_load"]("RTG_ActorCoreDualWield", unreal.IKRetargeter, unreal.IKRetargetFactory(), destination=SOURCE)
    ctl = unreal.IKRetargeterController.get_controller(retargeter)
    ctl.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
    ctl.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, target_rig)
    ctl.add_default_ops()
    ctl.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
    ctl.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    ASSETS.save_loaded_asset(retargeter, False)
    original = {label: import_animation(staged, stem, skeleton) for label, stem in CLIPS.items() if label not in restored}
    inputs = unreal.IKRetargetBatchOperationInputs(
        assets_to_retarget=[ASSETS.find_asset_data(clip.get_path_name()) for clip in original.values()],
        source_mesh=source_mesh, target_mesh=mesh, ik_retarget_asset=retargeter, target_path=RETARGETED,
        include_referenced_assets=False)
    operations = unreal.IKRetargetBatchOperation.run_batch_retarget_with_results(inputs)
    labels = {clip.get_path_name(): label for label, clip in original.items()}
    for operation in operations:
        if operation.status != unreal.IKRetargetBatchAssetStatus.RETARGETED:
            raise RuntimeError(f"Could not retarget {operation.source_asset.package_name}: {operation.reason}")
        clip = operation.retargeted_asset.get_asset()
        label = labels[operation.source_asset.get_asset().get_path_name()]
        dest = f"{RETARGETED}/{label}"
        if not ASSETS.rename_asset(clip.get_path_name(), dest):
            raise RuntimeError(f"Could not name Scarlett's ActorCore animation {dest}")
        restored[label] = BUILD["require_asset"](dest)
        ASSETS.save_loaded_asset(restored[label], False)
        unreal.log(f"DUAL_ACTORCORE {label} retargeted, length {restored[label].get_play_length():.3f} s")
    return restored


if __name__ == "__main__":
    import_clips(BUILD["require_asset"](BUILD["RIDER_MESH"]))
