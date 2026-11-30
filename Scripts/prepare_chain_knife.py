"""Fit a blade from the supplied chain-knife FBX and pack its UDIM textures for Unreal."""
import math
from pathlib import Path
import runpy
from zipfile import ZipFile

import bpy
from mathutils import Matrix, Vector
import numpy as np


PROJECT = Path.cwd()
PACK = "Espadas_del_caos__God_Of_War-7bd0562b"
TOOLS = runpy.run_path(str(PROJECT / "Scripts/prepare_rider_loadout.py"))
STAGING = PROJECT / "Saved" / "ChainKnifeSource"
ATLAS_SIZE = 2048
STRIDE = 512
PADDING = 8
TILE_SIZE = STRIDE - 2 * PADDING
COLUMNS = ATLAS_SIZE // STRIDE

PARTS = {
    "dientes": "Textura dientes",
    "parte_baja_": "Texturas parte baja empuñadura",
    "hoja": "Textura hoja",
    "empu": "Textura empuñadura",
    "soporte": "Soporte hoja",
}


def read_source():
    locations = (PROJECT.parent / PACK, TOOLS["VAULT"] / PACK)
    archive = next((path for location in locations for path in location.rglob("obj_fbx.zip")), None)
    texture_root = next((path for location in locations for path in location.rglob("texturas_extracted")
                         if path.is_dir()), None)
    if not archive or not texture_root:
        raise FileNotFoundError("The chain-knife download needs obj_fbx.zip and its texturas_extracted folder")
    STAGING.mkdir(parents=True, exist_ok=True)
    fbx = STAGING / "ChainKnifeAssembly.fbx"
    with ZipFile(archive) as files:
        member = next(name for name in files.namelist() if Path(name).name == "espadas del caos.fbx")
        fbx.write_bytes(files.read(member))
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(fbx), use_anim=False, use_image_search=False)
    # The assembly keeps the original material assignments. Both displayed blades use the same geometry and UVs.
    blade = max((obj for obj in bpy.context.scene.objects if obj.type == "MESH"
                 and any(mat and mat.name.casefold() == "hoja" for mat in obj.data.materials)),
                key=lambda obj: len(obj.data.polygons))
    return blade, texture_root


def material_tiles(mesh):
    loops = mesh.uv_layers.active.data
    labels = {}
    polygons = []
    handle_verts = set()
    for polygon in mesh.polygons:
        material = mesh.materials[polygon.material_index].name.casefold()
        if material not in labels:
            labels[material] = next(folder for prefix, folder in PARTS.items() if material.startswith(prefix))
        region = labels[material]
        if region == PARTS["empu"]:
            handle_verts.update(polygon.vertices)
        coords = np.array([tuple(loops[index].uv) for index in polygon.loop_indices])
        u, v = np.floor(coords.mean(axis=0)).astype(int)
        part = region, int(1001 + u + v * 10)
        polygons.append((polygon, part, coords - (u, v)))
    keys = sorted({part for _, part, _ in polygons})
    if len(keys) > COLUMNS**2:
        raise ValueError(f"The chain-knife material uses {len(keys)} tiles")
    return polygons, {key: index for index, key in enumerate(keys)}, handle_verts


def tile_pixels(root, key, channel):
    part, number = key
    path, = (root / part).glob(f"*_{channel}.{number}.png")
    image = bpy.data.images.load(str(path), check_existing=False)
    try:
        # Work with encoded texels and restore the correct color interpretation on the final atlas.
        image.colorspace_settings.name = "Non-Color"
        image.scale(TILE_SIZE, TILE_SIZE)
        rgba = np.empty(TILE_SIZE * TILE_SIZE * 4, dtype=np.float32)
        image.pixels.foreach_get(rgba)
        return rgba.reshape((TILE_SIZE, TILE_SIZE, 4))
    finally:
        bpy.data.images.remove(image)


def texture_atlas(root, layout, channel):
    rgba = np.zeros((ATLAS_SIZE, ATLAS_SIZE, 4), dtype=np.float32)
    rgba[:, :, 3] = 1
    for key, index in layout.items():
        if channel == "MetallicRoughness":
            tile = np.ones((TILE_SIZE, TILE_SIZE, 4), dtype=np.float32)
            tile[:, :, 1] = tile_pixels(root, key, "Roughness")[:, :, 0]
            tile[:, :, 2] = tile_pixels(root, key, "Metallic")[:, :, 0]
        else:
            tile = tile_pixels(root, key, channel)
            tile[:, :, 3] = 1
        row, column = divmod(index, COLUMNS)
        y, x = row * STRIDE, column * STRIDE
        rgba[y:y + STRIDE, x:x + STRIDE] = np.pad(
            tile, ((PADDING, PADDING), (PADDING, PADDING), (0, 0)), mode="edge")

    label = f"ChainKnife_{channel}"
    image = bpy.data.images.new(label, ATLAS_SIZE, ATLAS_SIZE, alpha=False)
    image.colorspace_settings.name = "Non-Color"
    image.pixels.foreach_set(rgba.ravel())
    image.file_format = "PNG"
    image.filepath_raw = str(STAGING / f"{label}.png")
    image.save()
    image.colorspace_settings.name = "sRGB" if channel in ("BaseColor", "Emissive") else "Non-Color"
    return image


def bind_material(mesh, root, polygons, layout):
    uv = mesh.uv_layers.active.data
    for polygon, key, coords in polygons:
        if np.min(coords) < -.002 or np.max(coords) > 1.002:
            raise ValueError(f"Face {polygon.index} crosses a texture tile boundary for {key}")
        row, column = divmod(layout[key], COLUMNS)
        origin = np.array((column, row)) * STRIDE + PADDING
        atlas_uv = (origin + np.clip(coords, 0, 1) * TILE_SIZE) / ATLAS_SIZE
        for loop_index, point in zip(polygon.loop_indices, atlas_uv):
            uv[loop_index].uv = point
        polygon.material_index = 0

    mat = bpy.data.materials.new("ChainKnife")
    mat.use_nodes = True
    graph = mat.node_tree
    shader = graph.nodes.get("Principled BSDF")
    shader.inputs["Emission Strength"].default_value = 1
    for channel in ("BaseColor", "Normal", "MetallicRoughness", "Emissive"):
        node = graph.nodes.new("ShaderNodeTexImage")
        node.image = texture_atlas(root, layout, channel)
        if channel in ("BaseColor", "Emissive"):
            socket = "Base Color" if channel == "BaseColor" else "Emission Color"
            graph.links.new(node.outputs["Color"], shader.inputs[socket])
        elif channel == "Normal":
            normal = graph.nodes.new("ShaderNodeNormalMap")
            graph.links.new(node.outputs["Color"], normal.inputs["Color"])
            graph.links.new(normal.outputs["Normal"], shader.inputs["Normal"])
        else:
            separate = graph.nodes.new("ShaderNodeSeparateColor")
            graph.links.new(node.outputs["Color"], separate.inputs["Color"])
            graph.links.new(separate.outputs["Green"], shader.inputs["Roughness"])
            graph.links.new(separate.outputs["Blue"], shader.inputs["Metallic"])
    mesh.materials.clear()
    mesh.materials.append(mat)


def main():
    blade, textures = read_source()
    polygons, layout, handle = material_tiles(blade.data)
    # Fit against the handle in mesh coordinates so the presentation scene's transforms have no effect.
    blade.parent = None
    blade.matrix_world = Matrix.Identity(4)
    blade.data.update()
    points = np.array([tuple(vertex.co) for vertex in blade.data.vertices])
    handle_center = points[sorted(handle)].mean(axis=0)
    tip, pommel = points[:, 1].min(), points[:, 1].max()
    grip_fraction = (pommel - handle_center[1]) / (pommel - tip)
    origin = Vector((handle_center[0], (tip + pommel) * .5, handle_center[2]))
    orient = Matrix.Rotation(-math.pi * .5, 4, "X")
    fit = Matrix.Scale(.52 / (pommel - tip), 4) @ orient @ Matrix.Translation(-origin)
    bind_material(blade.data, textures, polygons, layout)
    blade = TOOLS["transform_meshes"]([blade], fit)
    TOOLS["export"]("ChainKnife", blade)
    print(f"CHAIN_KNIFE_FBX tiles={len(layout)} grip_fraction={grip_fraction:.3f}", flush=True)


if __name__ == "__main__":
    main()
