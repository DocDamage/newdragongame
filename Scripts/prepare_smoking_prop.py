"""Prepare the supplied joint mesh and textures for the smoking animation."""

from math import pi
from pathlib import Path
from zipfile import ZipFile

import bpy
from mathutils import Matrix, Vector


PROJECT = Path(__file__).resolve().parents[1]
SOURCE = PROJECT.parent / "cannabis plant"
BUILD = PROJECT / "Saved/SmokingAssetBuild"
BUILD.mkdir(parents=True, exist_ok=True)

with ZipFile(SOURCE / "cannabis-joint-pre-rolled.zip") as archive:
    files = {
        "source/cannabis joint 3d model.fbx": "JointSource.fbx",
        "textures/Paper004_2K_Color.jpeg": "JointPaperColor.jpeg",
        "textures/Paper004_2K_Normal.jpeg": "JointPaperNormal.jpeg",
        "textures/Paper004_2K_Roughness.jpeg": "JointPaperRoughness.jpeg",
        "textures/groundkush.jpg.png": "JointFillColor.png",
    }
    for member, name in files.items():
        (BUILD / name).write_bytes(archive.read(member))

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(BUILD / "JointSource.fbx"), use_image_search=False)
parts = {obj.name: obj for obj in bpy.context.scene.objects if obj.type == "MESH"}
filter_part = parts["Paper Filter"]
paper = parts["Rolling Paper"]
filter_tip = max((filter_part.matrix_world @ Vector(point)).x for point in filter_part.bound_box)

# The filter end is the grip pivot and +X runs toward the tip of the joint.
placement = Matrix.Translation(Vector((filter_tip, 0, 0))) @ Matrix.Rotation(pi, 4, "Z")
world_transforms = {obj.name: obj.matrix_world.copy() for obj in parts.values()}
for obj in parts.values():
    obj.parent = None
    obj.data.transform(placement @ world_transforms[obj.name])
    obj.matrix_world = Matrix.Identity(4)
    obj.select_set(True)

for original, slot in (("Filter Paper", "FilterPaper"), ("Rolling Paper", "RollingPaper"), ("Flower", "Flower")):
    bpy.data.materials[original].name = slot

bpy.context.view_layer.objects.active = paper
bpy.ops.object.join()
paper.name = paper.data.name = "SM_CannabisJoint"
bpy.ops.export_scene.fbx(filepath=str(BUILD / "SM_CannabisJoint.fbx"), use_selection=True,
                         mesh_smooth_type="FACE", axis_forward="-Y", axis_up="Z", add_leaf_bones=False)
