"""Keep Scarlett's crown and fringe while tucking the ends toward her nape."""

import sys

import bpy


source, output = sys.argv[sys.argv.index("--") + 1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=source)
mesh = next(obj for obj in bpy.context.scene.objects if obj.type == "MESH")
rig = next(obj for obj in bpy.context.scene.objects if obj.type == "ARMATURE")

for vertex in mesh.data.vertices:
    # Unreal's FBX uses centimeters. Leave the cards above the nape unaltered.
    position = vertex.co
    if position.z < 174.0:
        length = 174.0 - position.z
        position.z = 174.0 - length * 0.32
        taper = 1.0 - min(length / 20.0, 1.0) * 0.28
        position.x *= taper
        position.y *= taper

mesh.name = "SK_ScarlettHairShort"
# Preserve Unreal's root above the pelvis and IK hierarchies.
rig.name = "root"
world_transform = rig.matrix_world.copy()
rig.parent = None
rig.matrix_world = world_transform
bpy.ops.object.select_all(action="DESELECT")
mesh.select_set(True)
rig.select_set(True)
bpy.context.view_layer.objects.active = rig
bpy.ops.export_scene.fbx(filepath=output, use_selection=True, add_leaf_bones=False,
                         bake_anim=False, mesh_smooth_type="FACE", apply_scale_options="FBX_SCALE_UNITS")
