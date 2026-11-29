"""Bake gameplay clips from the decoded FBX 6.1 captures in Blender."""
import json
import math
from pathlib import Path
import runpy

import bpy
from mathutils import Matrix, Quaternion, Vector


PROJECT = Path.cwd()
OUTPUT = PROJECT / "Saved" / "LegacyMocapImport"
RAW_TO_BLENDER = Quaternion((1, 0, 0), math.pi / 2)
FORWARD = Vector((0, 0, 1))
UP = Vector((0, 1, 0))
CLIPS = (
    ("SideSkipRight", "SideSkip", 16, 32, False, "side"),
    ("SideSkipLeft", "SideSkip", 136, 152, False, "side"),
    ("CartwheelLeft", "Cartwheel", 342, 406, False, "side"),
    ("CartwheelRight", "Cartwheel", 342, 406, True, "side"),
    ("Skipping", "Skipping", 390, 418, False, "loop"),
    ("ParkourRoll", "ParkourRoll", 53, 121, False, "forward"),
)


def source_pose(joints, frame):
    pose = {}
    for name, parent in joints.items():
        position, rotation = frame[name]
        p, q = Vector(position), Quaternion((rotation[3], *rotation[:3]))
        if parent:
            parent_position, parent_rotation = pose[parent]
            p, q = parent_position + parent_rotation @ p, parent_rotation @ q
        pose[name] = (p, q)
    return pose


def hip_heading(rotation):
    forward = rotation @ FORWARD
    return math.atan2(forward.x, forward.z)


def opposite(name):
    for left, right in (("Left", "Right"), ("L_", "R_")):
        if name.startswith(left):
            return right + name[len(left):]
        if name.startswith(right):
            return left + name[len(right):]
    return name


def reference_rig(joints, frame):
    armature = bpy.data.armatures.new("LegacyMocap")
    rig = bpy.data.objects.new("Armature", armature)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    rig.select_set(True)
    rig.scale = (0.01,) * 3
    bpy.ops.object.mode_set(mode="EDIT")
    bones = armature.edit_bones
    root = bones.new("root")
    root.head, root.tail = (0, 0, 0), (0, 0, 12)
    positions, facing = {}, {}
    for name, parent in joints.items():
        position = Vector(frame[name][0]) if parent else Vector((0, 86, 0))
        orientation = facing[parent].copy() if parent else Quaternion()
        for sign, side in ((1, "Left"), (-1, "Right")):
            if name == side + "Shoulder":
                orientation = Quaternion((0, 0, 1), -sign * math.pi / 2)
        positions[name] = positions[parent] + facing[parent] @ position if parent else position
        facing[name] = orientation
    for name, parent in joints.items():
        bone = bones.new(name)
        bone.parent = bones[parent or "root"]
        bone.head = RAW_TO_BLENDER @ positions[name]
        children = [child for child, joint_parent in joints.items() if joint_parent == name]
        # Use the shaft as the bone axis. On hands and feet the first child can coincide with the joint.
        direction = next((positions[child] - positions[name] for child in children
                          if (positions[child] - positions[name]).length > 1), facing[name] @ UP * 7)
        bone.tail = bone.head + RAW_TO_BLENDER @ direction
        bone.align_roll(RAW_TO_BLENDER @ (facing[name] @ FORWARD))
    bpy.ops.object.mode_set(mode="OBJECT")
    offsets = {name: (RAW_TO_BLENDER @ facing[name]).inverted() @ armature.bones[name].matrix_local.to_quaternion()
               for name in joints}
    return rig, offsets


def clip_frames(capture, start, end, mirror, mode):
    joints = capture["joints"]
    poses = [source_pose(joints, frame) for frame in capture["frames"][start:end + 1]]
    origin = poses[0]["Hips"][0].copy()
    origin.y = 0
    heading = hip_heading(poses[0]["Hips"][1])
    if mode == "forward":
        travel = poses[-1]["Hips"][0] - origin
        heading = math.atan2(travel.x, travel.z)
    out = []
    for pose in poses:
        hip_pos, hip_rot = pose["Hips"]
        yaw = Quaternion(UP, -heading if mode != "loop" else -hip_heading(hip_rot))
        center = Vector((hip_pos.x, 0, hip_pos.z))
        travel = yaw @ (center - origin)
        root = Vector((travel.x if mode == "side" else 0, 0, travel.z if mode == "forward" else 0))
        transforms = {}
        for name in joints:
            position, rotation = pose[opposite(name) if mirror else name]
            position, rotation = yaw @ (position - center) + travel - root, yaw @ rotation
            if mode == "loop":
                position -= travel
            if mirror:
                position.x *= -1
                rotation = Quaternion((rotation.w, rotation.x, -rotation.y, -rotation.z))
            transforms[name] = (RAW_TO_BLENDER @ position, RAW_TO_BLENDER @ rotation)
        if mirror:
            root.x *= -1
        out.append((RAW_TO_BLENDER @ root, transforms))
    if mode == "loop":
        # Ease the final four samples to the starting phase without blending away the stride.
        for i in range(len(out) - 4, len(out)):
            fraction = (i - len(out) + 5) / 4
            for name, (position, rotation) in out[i][1].items():
                first_position, first_rotation = out[0][1][name]
                out[i][1][name] = (position.lerp(first_position, fraction), rotation.slerp(first_rotation, fraction))
    return out


def bake(rig, offsets, frames, name):
    rig.animation_data_clear()
    rig.animation_data_create().action = bpy.data.actions.new(name)
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1, len(frames)
    scene.render.fps = 30
    rest = {bone.name: bone.matrix_local.copy() for bone in rig.data.bones}
    rest_local_inverse = {bone.name: (rest[bone.parent.name].inverted() @ rest[bone.name]).inverted()
                          if bone.parent else rest[bone.name].inverted() for bone in rig.data.bones}
    previous = {}
    for i, (root, pose) in enumerate(frames, 1):
        matrices = {name: Matrix.LocRotScale(position, rotation @ offsets[name], None)
                    for name, (position, rotation) in pose.items()}
        matrices["root"] = Matrix.Translation(root) @ rest["root"]
        for bone in rig.pose.bones:
            local = matrices[bone.name]
            if bone.parent:
                local = matrices[bone.parent.name].inverted() @ local
            location, rotation, _ = (rest_local_inverse[bone.name] @ local).decompose()
            if bone.name in previous:
                rotation.make_compatible(previous[bone.name])
            previous[bone.name] = rotation
            bone.rotation_mode = "QUATERNION"
            bone.location, bone.rotation_quaternion = location, rotation
            bone.keyframe_insert(data_path="location", frame=i, group=bone.name)
            bone.keyframe_insert(data_path="rotation_quaternion", frame=i, group=bone.name)


def main():
    captures = json.loads((OUTPUT / "capture.json").read_text())
    bpy.ops.wm.read_factory_settings(use_empty=True)
    reference = captures["SideSkip"]
    rig, offsets = reference_rig(reference["joints"], reference["frames"][0])
    settings = dict(use_selection=True, add_leaf_bones=False, axis_forward="-Y", axis_up="Z",
                    bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0)
    add_preview_mesh = runpy.run_path(str(PROJECT / "Scripts/prepare_motifect_martial_arts.py"))["add_preview_mesh"]
    add_preview_mesh(rig)
    bpy.ops.export_scene.fbx(filepath=str(OUTPUT / "SK_LegacyMocap.fbx"), bake_anim=False, **settings)
    for obj in bpy.context.selected_objects:
        obj.select_set(obj == rig)
    for name, source, first, last, mirror, mode in CLIPS:
        frames = clip_frames(captures[source], first, last, mirror, mode)
        bake(rig, offsets, frames, name)
        bpy.ops.export_scene.fbx(filepath=str(OUTPUT / f"{name}.fbx"), bake_anim=True, **settings)
        print(f"SCALEBORN LEGACY MOCAP {name}: {len(frames)} frames, root {tuple(frames[-1][0])}", flush=True)


if __name__ == "__main__":
    main()
