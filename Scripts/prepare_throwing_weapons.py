"""Prepare Scarlett's chain-link mesh for the Unreal loadout importer."""
from pathlib import Path
import runpy

import bpy

TOOLS = runpy.run_path(str(Path.cwd() / "Scripts/prepare_rider_loadout.py"))
OUTPUT = TOOLS["OUTPUT"]


def make_material(name, color, metallic, roughness):
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    surface = material.node_tree.nodes.get("Principled BSDF")
    surface.inputs["Base Color"].default_value = (*color, 1)
    surface.inputs["Roughness"].default_value = roughness
    surface.inputs["Metallic"].default_value = metallic
    return material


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
    prepare_chain_link()
