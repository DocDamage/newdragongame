"""Prepare the six user-supplied weapon meshes for Unreal's glTF importer.

Run Blender in background mode with this script from the Unreal project folder.
"""
import math
from pathlib import Path
from zipfile import ZipFile

import bpy
from mathutils import Matrix, Vector
import numpy as np


PROJECT = Path.cwd()
SOURCE = PROJECT.parent
OUTPUT = PROJECT / "Saved" / "NewWeaponImport"
OUTPUT.mkdir(parents=True, exist_ok=True)

WEAPONS = {
    "SharkhookSpear": ("spears/sharkhook spear/historic_medieval_weapon_spear_wood_05_xiwlbcm_mid.glb", 2.12),
    "OrnamentalSpear": ("spears/double edged ornamental spear/double_spear_w_ornaments_final.glb", 2.08),
    "WoodenStaff": ("Staves/plain wooden staff/wooden_fighting_rod_final.glb", 1.83),
    "NecromancerStaff": ("Staves/necromancer staff/arcane_relic_1204200618_texture.glb", 1.86),
    "MoltenFaceHammer": ("hammers/molten_face_hammer_fbx.glb", 1.45),
    "ButcherKnife": ("butcherknife.zip", 0.40),
}


def knife_material(obj, unpacked):
    material = bpy.data.materials.new("ButcherKnife")
    material.use_nodes = True
    graph = material.node_tree
    surface = graph.nodes.get("Principled BSDF")
    for suffix, target in (("BaseColor", "Base Color"), ("Metallic", "Metallic"),
                           ("Roughness", "Roughness"), ("Normal", "Normal")):
        texture = graph.nodes.new("ShaderNodeTexImage")
        texture.image = bpy.data.images.load(str(unpacked / f"Textures/PBR/butcherknife_{suffix}.png"))
        if suffix != "BaseColor":
            texture.image.colorspace_settings.name = "Non-Color"
        if suffix == "Normal":
            normal = graph.nodes.new("ShaderNodeNormalMap")
            graph.links.new(texture.outputs["Color"], normal.inputs["Color"])
            graph.links.new(normal.outputs["Normal"], surface.inputs[target])
        else:
            graph.links.new(texture.outputs["Color"], surface.inputs[target])
    obj.data.materials.clear()
    obj.data.materials.append(material)


def import_meshes(path):
    if path.suffix == ".glb":
        bpy.ops.import_scene.gltf(filepath=str(path))
    else:
        unpacked = OUTPUT / "ButcherKnifeSource"
        members = ("Model/butcherknife.fbx", *(
            f"Textures/PBR/butcherknife_{channel}.png" for channel in ("BaseColor", "Metallic", "Roughness", "Normal")
        ))
        with ZipFile(path) as archive:
            for member in members:
                archive.extract(member, unpacked)
        bpy.ops.import_scene.fbx(filepath=str(unpacked / members[0]))
        for obj in bpy.context.scene.objects:
            if obj.type == "MESH":
                knife_material(obj, unpacked)
    return [obj for obj in bpy.context.scene.objects if obj.type == "MESH"]


def align_meshes(meshes, length):
    positions = np.array([tuple(obj.matrix_world @ v.co) for obj in meshes for v in obj.data.vertices])
    basis = np.linalg.eigh(np.cov(positions.T))[1]
    shaft, width = basis[:, 2], basis[:, 1]
    depth = np.cross(shaft, width)
    along = positions @ shaft
    transverse = positions @ np.stack((width, depth)).T
    low, high = np.min(along), np.max(along)
    span = high - low

    def cap_width(mask):
        return np.linalg.norm(np.ptp(transverse[mask], axis=0))

    if cap_width(along < low + 0.26 * span) > cap_width(along > high - 0.26 * span):
        shaft = -shaft
        along = -along
        depth = -depth
    axes = Matrix((Vector(width), Vector(depth), Vector(shaft))).to_4x4()
    coords = positions @ np.stack((width, depth, shaft)).T
    center = Vector((np.min(coords, axis=0) + np.max(coords, axis=0)) / 2)
    normalized = Matrix.Scale(length / span, 4) @ Matrix.Translation(-center) @ axes

    bpy.ops.object.select_all(action="DESELECT")
    for obj in meshes:
        world = obj.matrix_world.copy()
        obj.parent = None
        obj.matrix_world = normalized @ world
        obj.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return bpy.context.object


def main():
    for name, (filename, length) in WEAPONS.items():
        bpy.ops.wm.read_factory_settings(use_empty=True)
        meshes = import_meshes(SOURCE / filename)
        if not meshes:
            raise RuntimeError(f"No mesh in {filename}")
        mesh = align_meshes(meshes, length)
        mesh.name = mesh.data.name = f"SM_{name}"
        bpy.ops.export_scene.gltf(filepath=str(OUTPUT / f"SM_{name}.glb"), export_format="GLB", use_selection=True)
        print(f"SCALEBORN WEAPON {name}: {len(mesh.data.vertices)} vertices at {math.ceil(length * 100)} cm", flush=True)


if __name__ == "__main__":
    main()
