"""Fit the supplied Mixamo motions around the gameplay ledge and rope grips."""
import json
from pathlib import Path
import runpy
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
BUILD = runpy.run_path(str(PROJECT / "Scripts/build_rider_animations.py"))
BAKE = runpy.run_path(str(PROJECT / "Scripts/build_motifect_combat.py"))
DEST = f"{BUILD['OUTPUT']}/Retargeted/Traversal"
LIBRARY = f"{DEST}/DA_ScarlettTraversalAnimations"
CLIPS = (
    ("LedgeReach", "Climbing/Stand_To_Freehang", 7, 42, "reach"),
    ("LedgeHold", "Climbing/Hanging_Idle", 0, None, "ledge"),
    ("ShimmyLeft", "Climbing/Left_Shimmy", 0, None, "ledge"),
    ("ShimmyRight", "Climbing/Right_Shimmy", 0, None, "ledge"),
    ("LedgeClimb", "Climbing/Freehang_Climb", 0, None, "climb"),
    ("LedgeDrop", "Climbing/Freehang_Drop", 3, 28, "drop"),
    ("RopeReach", "Swinging/Start_Swinging", 8, 30, "rope_reach"),
    ("RopeHang", "Swinging/Start_Swinging", 23, 42, "rope"),
    ("RopeJump", "Swinging/Swing_To_Land_2", 11, 34, "rope_drop"),
)
OPTIONAL_CLIPS = (
    ("LedgeReachBraced", "Climbing/Jumping_To_Hanging_Ledge_Hit_To_Hanging_Braced", 3, 44, "reach"),
    ("LedgeClimbBraced", "Climbing/Climbing_Pulling_Up_To_A_Ledge", 0, None, "climb"),
)


def smooth(x):
    x = min(max(x, 0), 1)
    return x * x * (3 - 2 * x)


def sample_for(clip, mesh, start, end, kind):
    bones = set(map(str, clip.get_editor_property("data_model_interface").get_bone_track_names()))
    poses = unreal.AnimPoseExtensions
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh, should_retarget=False)
    space = unreal.AnimPoseSpaces.WORLD
    math = unreal.MathLibrary

    def world(pose, bone):
        return poses.get_bone_pose(pose, bone, space)

    def pelvis_at(frame):
        return world(poses.get_anim_pose_at_time(clip, frame / 30, options), "pelvis").translation.z

    z0, z1 = pelvis_at(start), pelvis_at(end)
    frame = start

    def sample(pose):
        nonlocal frame
        phase = (frame - start) / (end - start)
        frame += 1
        if kind in ("reach", "rope_reach"):
            hold = smooth((phase - 0.15) / 0.70)
        elif kind == "climb":
            hold = 1 - smooth(phase / 0.48)
        elif kind in ("drop", "rope_drop"):
            hold = 1 - smooth(phase / 0.80)
        else:
            hold = 1
        rope = kind.startswith("rope")
        output = {bone: poses.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL)
                  for bone in poses.get_bone_names(pose) if str(bone) in bones}
        keys = {str(bone): bone for bone in output}
        pelvis = world(pose, "pelvis")
        grip = (world(pose, "hand_l").translation + world(pose, "hand_r").translation) * 0.5
        lean = unreal.Transform()
        lean.rotation = unreal.Rotator(roll=0 if rope else hold * 26).quaternion()
        contact = math.transform_direction(lean, grip - pelvis.translation)
        adjusted = math.compose_transforms(pelvis, lean)
        # The capsule supplies the climb and swing path. Keep authored joint rotations
        # and place the grip in component space independently of the original root travel.
        neutral_z = 92 + (pelvis.translation.z - (z0 + (z1 - z0) * phase)) * (0.35 if kind == "climb" else 0.12)
        if kind == "rope_drop":
            neutral_z += 6
        grip_y, grip_z = (28, 193) if rope else (44, 201)
        adjusted.translation = unreal.Vector(-hold * contact.x, hold * (grip_y - contact.y),
                                             neutral_z * (1 - hold) + hold * (grip_z - contact.z))
        output[keys["root"]] = unreal.Transform()
        output[keys["pelvis"]] = adjusted
        return output

    return sample


def run():
    source = json.loads((PROJECT / "Saved/mixamo_animations.json").read_text(encoding="utf-8"))["entries"]
    mesh = BUILD["require_asset"](BUILD["RIDER_MESH"])
    entries = {}
    available = [clip for clip in OPTIONAL_CLIPS if f"Mixamo/{clip[1]}" in source]
    for name, alias, first, last, kind in (*CLIPS, *available):
        clip = BUILD["require_asset"](source[f"Mixamo/{alias}"]["asset"])
        last = round(clip.get_play_length() * 30) if last is None else last
        folder = clip.get_path_name().rsplit("/", 1)[0]
        entries[f"Traversal/{name}"] = BAKE["make_segment"](
            name, folder, clip.get_name(), first, last, 0, mesh, output=DEST, root_motion=False,
            animated_feet=True, should_retarget=False, sample_local=sample_for(clip, mesh, first, last, kind))
    BAKE["register_segments"](entries, LIBRARY)
    return {alias: {"asset": clip.get_path_name(), "seconds": clip.get_play_length()} for alias, clip in entries.items()}


if __name__ == "__main__":
    try:
        result = run()
        unreal.log("SCALEBORN TRAVERSAL ASSETS PASS")
    except Exception:
        result = {"error": traceback.format_exc()}
        unreal.log_error(result["error"])
    finally:
        (PROJECT / "Saved/mixamo_traversal_assets.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
        unreal.SystemLibrary.quit_editor()
