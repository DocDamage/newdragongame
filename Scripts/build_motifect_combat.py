"""Bake Scarlett's combat segments from the installed Motifect and Dual Sword clips."""

import json
import runpy
from collections import Counter
from pathlib import Path

import unreal


library_tools = runpy.run_path(str(Path(__file__).with_name("build_rider_animations.py")))
assets = unreal.EditorAssetLibrary
motifect = library_tools["MOTIFECT_FOLDER"]
dual = library_tools["OUTPUT"] + "/Retargeted/DualSword"

# Inclusive source frames at 30 FPS and the amount of authored horizontal travel to keep.
SEGMENTS = (
    ("Jab", motifect, "muay_thai_combination", 201, 223, 0.65),
    ("Cross", motifect, "muay_thai_combination", 63, 82, 0.55),
    ("Hook", motifect, "muay_thai_combination", 89, 106, 0.65),
    ("CounterPunch", motifect, "muay_thai_combination", 230, 258, 0.7),
    ("BodyKick", motifect, "muay_thai_body_kick", 15, 46, 1.0),
    ("FrontKick", motifect, "muay_thai_teep", 10, 41, 1.0),
    ("SideKick", motifect, "tkd_side_kick", 7, 42, 1.0),
    ("BackKick", motifect, "tkd_back_kick", 17, 53, 0.62),
    ("SpinningKick", motifect, "tkd_spinning_heel_kick", 34, 80, 0.8),
    ("SingleDraw", motifect, "sword_draw_stance", 31, 59, 0.5),
    ("SingleSlash", motifect, "sword_slash_horizontal", 5, 37, 0.75),
    ("SingleOverhead", motifect, "sword_slash_diagonal_down", 20, 55, 1.0),
    ("SingleThrust", motifect, "sword_thrust_forward", 7, 42, 0.85),
    ("SingleStow", motifect, "sword_sheathe", 13, 54, 0.55),
    ("DualDraw", dual, "Anim_EquipWeapon", 14, 40, 1.0),
    ("DualDrawSlash", dual, "Anim_Attack_02", 8, 31, 0.35),
)
FOLLOW_UP_KICKS = (
    ("HighFrontKick", motifect, "tkd_front_kick_high", 6, 33, 0.65),
    ("AxeKick", motifect, "tkd_axe_kick", 22, 53, 0.55),
    ("Roundhouse", motifect, "muay_thai_roundhouse", 64, 95, 0.80),
)


def make_segment(name, folder, source_name, start, end, travel, mesh, *, output=None, sample_local=None,
                 root_motion=True, preserve_root=False, should_retarget=True, animated_feet=False, reverse=False):
    source = library_tools["require_asset"](f"{folder}/{source_name}")
    output = output or library_tools["MARTIAL_COMBAT_FOLDER"]
    path = f"{output}/{name}"
    skeleton = mesh.get_editor_property("skeleton")
    if assets.does_asset_exist(path):
        copy = library_tools["require_asset"](path)
    elif source.get_editor_property("skeleton") == skeleton:
        copy = assets.duplicate_asset(source.get_path_name(), path)
    else:
        factory = unreal.AnimSequenceFactory()
        factory.set_editor_property("target_skeleton", skeleton)
        factory.set_editor_property("preview_skeletal_mesh", mesh)
        copy = library_tools["asset_tools"].create_asset(name, output, unreal.AnimSequence, factory)
    if not copy or source.get_play_length() < end / 30 - 0.001:
        raise RuntimeError(f"Could not create {name} from {source_name} frames {start}–{end}")

    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh, evaluation_type=unreal.AnimDataEvalType.COMPRESSED,
                                               should_retarget=should_retarget)
    poses = unreal.AnimPoseExtensions
    frames = [poses.get_anim_pose_at_time(source, frame / 30, options) for frame in range(start, end + 1)]
    if reverse:
        frames.reverse()
    space = unreal.AnimPoseSpaces.LOCAL
    names = set(source.get_editor_property("data_model_interface").get_bone_track_names())
    if sample_local:
        samples = [sample_local(pose) for pose in frames]
        names = samples[0].keys()
    else:
        names &= set(poses.get_bone_names(frames[0]))
        samples = [{bone: poses.get_bone_pose(pose, bone, space) for bone in names} for pose in frames]
    existing = set(copy.get_editor_property("data_model_interface").get_bone_track_names())
    controller = copy.get_editor_property("controller")
    controller.open_bracket(f"Bake {name}", False)
    try:
        controller.set_frame_rate(unreal.FrameRate(30, 1), False)
        controller.set_number_of_frames(unreal.FrameNumber(end - start), False)
        for bone in sorted(names, key=str):
            if bone not in existing and not controller.add_bone_curve(bone, False):
                raise RuntimeError(f"Could not add {name}/{bone}")
            transforms = [sample[bone] for sample in samples]
            positions = [value.translation for value in transforms]
            if str(bone) == "root" and not preserve_root:
                origin = positions[0]
                positions = [unreal.Vector((p.x - origin.x) * travel, (p.y - origin.y) * travel, p.z - origin.z) for p in positions]
            if not controller.set_bone_track_keys(bone, positions, [value.rotation for value in transforms],
                                                   [value.scale3d for value in transforms], False):
                raise RuntimeError(f"Could not write {name}/{bone}")
    finally:
        controller.close_bracket(False)

    unreal.AnimationLibrary.remove_all_animation_notify_tracks(copy)
    unreal.AnimationLibrary.remove_all_animation_sync_markers(copy)
    unreal.AnimationLibrary.set_root_motion_enabled(copy, root_motion)
    unreal.AnimationLibrary.set_root_motion_lock_type(copy, unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
    unreal.AnimationLibrary.set_is_root_motion_lock_forced(copy, not root_motion and not preserve_root)
    if animated_feet:
        library_tools["match_animated_feet"](copy, copy)
    if not assets.save_loaded_asset(copy, False):
        raise RuntimeError(f"Could not save {name}")
    return copy


def register_segments(baked_clips, library_path=None):
    library_path = library_path or library_tools["FAB_LIBRARY"]
    catalog = library_tools["get_or_create_library"](library_path)
    clips = {str(key): value for key, value in catalog.get_editor_property("clips").items()}
    clips.update(baked_clips)
    catalog.set_editor_property("clips", clips)
    if not assets.save_loaded_asset(catalog, False):
        raise RuntimeError("Could not save Scarlett's combat clip catalog")
    all_clips = {}
    for path in dict.fromkeys((library_tools["BASE_LIBRARY"], library_tools["FAB_LIBRARY"], library_tools["WEAPON_LIBRARY"], library_path)):
        if assets.does_asset_exist(path):
            all_clips.update({str(key): value for key, value in library_tools["require_asset"](path).get_editor_property("clips").items()})
    groups = Counter()
    library_tools["add_group_counts"](groups, all_clips)
    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    (saved / "rider_animation_library.json").write_text(json.dumps({"count": len(all_clips), "groups": groups}, indent=2))
    unreal.log(f"Registered {len(baked_clips)} Scarlett combat clips")


if __name__ == "__main__":
    mesh = library_tools["require_asset"](library_tools["RIDER_MESH"])
    prefix = library_tools["MARTIAL_COMBAT_PREFIX"]
    clips = {prefix + segment[0]: make_segment(*segment, mesh) for segment in SEGMENTS}
    clips.update({prefix + segment[0]: make_segment(*segment, mesh, animated_feet=True) for segment in FOLLOW_UP_KICKS})
    register_segments(clips)
