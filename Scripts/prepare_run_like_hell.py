"""Prepare the user supplied Run Like Hell FBX as an in-place sprint loop."""
import math
from pathlib import Path
import runpy

import bpy
from mathutils import Matrix, Vector


source = Path.cwd().parent / "new animations" / "run_like_hell_v1.fbx"
output = Path.cwd() / "Saved" / "RunLikeHellImport"
output.mkdir(parents=True, exist_ok=True)
scene = bpy.context.scene
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(source))
scene = bpy.context.scene
rig = next(obj for obj in scene.objects if obj.type == "ARMATURE")
bpy.context.view_layer.objects.active = rig
poses = rig.pose.bones
# A complete left-to-left stride just after the initial acceleration.
first, last = 35, 51
frames = []
for frame in range(first, last + 1):
    scene.frame_set(frame)
    frames.append({bone.name: bone.matrix.copy() for bone in poses})

start = frames[0]["Hips"].translation
travel = frames[-1]["Hips"].translation - start
heading = Matrix.Rotation(math.pi - math.atan2(travel.x, travel.z), 4, "Y")
rest_offset = Vector((0, 90, 0))
bpy.ops.object.select_all(action="DESELECT")
rig.select_set(True)
bpy.ops.object.mode_set(mode="EDIT")
bones = rig.data.edit_bones
for bone in bones:
    bone.head += rest_offset
    bone.tail += rest_offset
root = bones.new("root")
root.head, root.tail = (0, 0, 0), (0, 10, 0)
bones["Hips"].parent = root
bpy.ops.object.mode_set(mode="OBJECT")
rig.animation_data_clear()
rig.animation_data_create().action = bpy.data.actions.new("RunLikeHell")
scene.frame_start, scene.frame_end = 1, len(frames)
scene.render.fps = 30
rest = {bone.name: bone.matrix_local.copy() for bone in rig.data.bones}
ordered = [p for p in rig.pose.bones if p.name != "root"]
for index, frame in enumerate(frames):
    fraction = index / (len(frames) - 1)
    drift = start + travel * fraction
    offset = Matrix.Translation(Vector((-drift.x, 0, -drift.z)))
    normalized = {name: heading @ offset @ val for name, val in frame.items()}
    if index == 0:
        loop_start = normalized
    closing = max(0, (index - (len(frames) - 4)) / 3)
    normalized["root"] = rest["root"]
    for bone in ordered:
        name = bone.name
        parent = bone.parent.name
        pose_local = normalized[parent].inverted_safe() @ normalized[name]
        if closing:
            initial_parent = loop_start.get(parent, rest["root"])
            initial_local = initial_parent.inverted_safe() @ loop_start[name]
            pose_local = pose_local.lerp(initial_local, closing)
        rest_local = rest[parent].inverted_safe() @ rest[name]
        local = rest_local.inverted_safe() @ pose_local
        location, rotation, scale = local.decompose()
        bone.rotation_mode = "QUATERNION"
        bone.location, bone.rotation_quaternion, bone.scale = location, rotation, scale
        for channel in ("location", "rotation_quaternion", "scale"):
            bone.keyframe_insert(data_path=channel, frame=index + 1, group=name)

settings = dict(use_selection=True, add_leaf_bones=False, axis_forward="-Y", axis_up="Z",
                bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0)
rig.data.pose_position = "REST"
add_preview_mesh = runpy.run_path(str(Path.cwd() / "Scripts" / "prepare_motifect_martial_arts.py"))["add_preview_mesh"]
add_preview_mesh(rig)
bpy.ops.export_scene.fbx(filepath=str(output / "SK_RunLikeHellSource.fbx"), bake_anim=False, **settings)
rig.data.pose_position = "POSE"
for obj in bpy.context.selected_objects:
    obj.select_set(obj == rig)
bpy.ops.export_scene.fbx(filepath=str(output / "RunLikeHellSource.fbx"), bake_anim=True, **settings)
print("SCALEBORN RUN LIKE HELL prepared", len(frames), "frames", flush=True)
