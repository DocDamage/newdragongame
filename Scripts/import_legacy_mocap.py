"""Import the gameplay edits and register the retargeted sequences for Scarlett."""
import json
from pathlib import Path
import traceback

import unreal

import import_run_like_hell as shared
from build_motifect_combat import register_segments


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
SOURCE = "/Game/ScalebornAnimationSources/LegacyMocap"
DEST = f"{shared.BUILD['OUTPUT']}/Retargeted/LegacyMocap"
LIBRARY = f"{DEST}/DA_ScarlettAcrobatics"
ASSETS = unreal.EditorAssetLibrary
CLIPS = ("SideSkipRight", "SideSkipLeft", "CartwheelLeft", "CartwheelRight", "Skipping", "ParkourRoll")


def chain_pairs():
    yield "Spine", ("Spine", "Spine1"), ("spine_01", "spine_05")
    yield "Neck", ("Neck", "Neck"), ("neck_01", "neck_02")
    yield from list(shared.chain_pairs())[2:]


def translation(pose, bone):
    return unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation


def summarize(clip, mesh):
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh)
    length = clip.get_play_length()
    bones = ("root", "pelvis", "head", "foot_l", "foot_r", "hand_l", "hand_r")
    samples = []
    for frame in range(round(length * 30) + 1):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip, min(length, frame / 30), options)
        samples.append({bone: [round(v, 1) for v in (pos.x, pos.y, pos.z)]
                        for bone in bones for pos in (translation(pose, bone),)})
    return {"asset": clip.get_path_name(), "seconds": length, "samples": samples}


def run():
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    build = shared.BUILD
    source = shared.import_fbx("SK_LegacyMocap", destination=SOURCE, staging="LegacyMocapImport")
    skeleton = source.get_editor_property("skeleton")
    originals = {name: shared.import_fbx(name, skeleton, destination=SOURCE, staging="LegacyMocapImport") for name in CLIPS}
    target = build["require_asset"](build["RIDER_MESH"])
    donor = shared.create_or_load("RTG_LegacyMocap", unreal.IKRetargeter, unreal.IKRetargetFactory(), destination=SOURCE)
    controller = unreal.IKRetargeterController.get_controller(donor)
    for side, name, mesh, pelvis, is_target in (
            (unreal.RetargetSourceOrTarget.SOURCE, "IK_LegacyMocap", source, "Hips", False),
            (unreal.RetargetSourceOrTarget.TARGET, "IK_LegacyScarlett", target, "pelvis", True)):
        rig = shared.create_rig(name, mesh, pelvis, is_target, destination=SOURCE, pairs=chain_pairs)
        controller.set_ik_rig(side, rig)
    if not ASSETS.does_asset_exist(f"{DEST}/{CLIPS[0]}"):
        controller.add_default_ops()
        controller.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
        controller.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    ASSETS.save_loaded_asset(donor, False)
    entries = {name: ASSETS.find_asset_data(clip.get_path_name()) for name, clip in originals.items()}
    retargeted = build["retarget"]("LegacyMocap", list(entries.values()), target, output=DEST,
                                  source_mesh=source.get_path_name(), donor=donor.get_path_name())
    library, report = {}, {}
    for name, entry in entries.items():
        clip = retargeted[str(entry.package_name)]
        looping = name == "Skipping"
        unreal.AnimationLibrary.set_root_motion_enabled(clip, not looping)
        unreal.AnimationLibrary.set_root_motion_lock_type(clip, unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
        unreal.AnimationLibrary.set_is_root_motion_lock_forced(clip, looping)
        build["match_animated_feet"](clip, clip)
        if not ASSETS.save_loaded_asset(clip, False):
            raise RuntimeError(f"Could not save {name}")
        library[f"Locomotion/{name}"] = clip
        report[name] = summarize(clip, target)
    catalog = build["get_or_create_library"](LIBRARY)
    existing = {str(key): value for key, value in catalog.get_editor_property("clips").items()}
    if any(existing.get(key) != clip for key, clip in library.items()):
        register_segments(library, LIBRARY)
    return report


if __name__ == "__main__":
    try:
        report = run()
        unreal.log("SCALEBORN LEGACY MOCAP IMPORT PASS")
    except Exception:
        report = {"error": traceback.format_exc()}
        unreal.log_error(report["error"])
    finally:
        (PROJECT / "Saved" / "legacy_mocap_import.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        unreal.SystemLibrary.quit_editor()
