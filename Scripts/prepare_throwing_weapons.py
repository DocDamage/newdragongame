"""Prepare the Royal Guard axe, two shuriken models, and Scarlett's chain links."""
from pathlib import Path
import runpy

import bpy
from mathutils import Matrix, Vector
import numpy as np

TOOLS = runpy.run_path(str(Path.cwd() / "Scripts/prepare_rider_loadout.py"))
OUTPUT = TOOLS["OUTPUT"]
VAULT = TOOLS["VAULT"]


def source(prefix, filename):
    path = next((file for pack in sorted(VAULT.glob(prefix + "*")) for file in pack.rglob(filename)), None)
    if path is None:
        print(f"Skipping {filename}. Download the {prefix} pack to {VAULT} to import it.")
    return path


def visible_meshes():
    return [obj for obj in bpy.context.scene.objects if obj.type == "MESH" and obj.visible_get()
            and len(obj.data.vertices) > 8 and not obj.name.lower().startswith(("plane", "ground"))]


def prepare_shuriken(name, prefix, filename):
    if (OUTPUT / f"SM_{name}.glb").is_file():
        return
    path = source(prefix, filename)
    if path is None:
        return
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(path))
    meshes = visible_meshes()
    points = np.array([tuple(mesh.matrix_world @ vert.co) for mesh in meshes for vert in mesh.data.vertices])
    basis = np.linalg.eigh(np.cov(points.T))[1]
    width, normal = basis[:, 2], basis[:, 0]
    depth = np.cross(normal, width)
    axes = (width, depth, normal)
    coords = points @ np.array(axes).T
    low, high = coords.min(axis=0), coords.max(axis=0)
    transform = Matrix.Scale(.23 / max((high - low)[:2]), 4) @ Matrix.Translation(-Vector((low + high) * .5))
    mesh = TOOLS["transform_meshes"](meshes, transform @ Matrix(tuple(Vector(axis) for axis in axes)).to_4x4())
    TOOLS["export"](name, mesh)


def make_material(name, color, metallic, roughness):
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    surface = material.node_tree.nodes.get("Principled BSDF")
    surface.inputs["Base Color"].default_value = (*color, 1)
    surface.inputs["Roughness"].default_value = roughness
    surface.inputs["Metallic"].default_value = metallic
    return material


def prepare_axe():
    name = "RoyalGuardGoldenAxe"
    path = source("FREE___The_Royal_Guard", "goldaxe.blend")
    if path is None:
        return
    bpy.ops.wm.open_mainfile(filepath=str(path))
    bpy.context.view_layer.update()
    meshes = visible_meshes()
    if not meshes:
        raise RuntimeError("Royal Guard axe scene contains no visible geometry")
    mesh = TOOLS["fit_blade"](meshes, 1.18)
    if not any("base_color" in image.name.lower() and image.size[0] for image in bpy.data.images):
        # Some downloads contain texture references only. Preserve the axe's gold and dark shaft finish.
        mesh.data.materials.clear()
        mesh.data.materials.append(make_material("Royal Guard gold", (.57, .28, .059), .87, .27))
        mesh.data.materials.append(make_material("Dark grip wrap", (.048, .023, .011), .03, .65))
        for face in mesh.data.polygons:
            z = face.center.z
            face.material_index = 1 if -.51 < z < .23 and not -.10 < z < -.065 else 0
    TOOLS["export"](name, mesh)


def prepare_chain_link():
    name = "ScarlettChainLink"
    if (OUTPUT / f"SM_{name}.glb").is_file():
        return
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.mesh.primitive_torus_add(major_segments=16, minor_segments=8, major_radius=.034, minor_radius=.008)
    link = bpy.context.object
    link.scale = (1.27, .69, 1)
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    link.data.materials.append(make_material("Dark forged steel", (.11, .12, .14), .82, .34))
    for poly in link.data.polygons:
        poly.use_smooth = True
    TOOLS["export"](name, link)


if __name__ == "__main__":
    prepare_shuriken("LeafShuriken", "Dark_Leaf_Blade_Shuriken", "leaf_blade_shuriken.glb")
    prepare_shuriken("SerratedShuriken", "Dark_Fantasy_Serrated_Shuriken", "pointy_tip_shuriken.glb")
    prepare_axe()
    prepare_chain_link()
