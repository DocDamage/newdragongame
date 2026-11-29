"""Prepare the added weapons, the six original Shattered Oath pieces, and the ballista."""
from collections import defaultdict
import math
from pathlib import Path
import runpy

import bmesh
import bpy
from mathutils import Matrix, Vector

helpers = runpy.run_path(str(Path.cwd() / "Scripts/prepare_rider_loadout.py"))
vault = helpers["VAULT"]
output = helpers["OUTPUT"]
export = helpers["export"]
fit_blade = helpers["fit_blade"]
set_textures = helpers["set_textures"]
transform_meshes = helpers["transform_meshes"]

WEAPONS = {
    "CurvedDagger": ("Dark_Fantasy_Curved_Dagger", "sword.glb", .44),
    "Arcanexus": ("GIFT_Fantasy_Magic_Staff", "SM_MS_Arcanexus.glb", 1.84),
    "RuinbreakerHammer": ("Ruinbreaker_Hammer", "Hammer1_LOD0.fbx", 1.4),
    "ForgedDiscMaul": ("Forged_Disc_Maul", "Factory_New.glb", 1.43),
}


def pack(prefix):
    return next(vault.glob(prefix + "*"))


def open_mesh(source):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    if source.suffix.lower() == ".glb":
        bpy.ops.import_scene.gltf(filepath=str(source))
    else:
        bpy.ops.import_scene.fbx(filepath=str(source), use_anim=False)
    meshes = [ob for ob in bpy.context.scene.objects if ob.type == "MESH" and ob.visible_get()]
    if not meshes:
        raise RuntimeError(f"No mesh in {source}")
    return meshes


def islands(obj):
    """Treat duplicated UV edge vertices as connected while preserving the source UVs."""
    mesh = obj.data
    group = list(range(len(mesh.vertices)))

    def root(index):
        while group[index] != index:
            group[index] = group[group[index]]
            index = group[index]
        return index

    coordinates = {}
    for vert in mesh.vertices:
        key = tuple(round(value, 5) for value in vert.co)
        group[root(vert.index)] = root(coordinates.setdefault(key, vert.index))
    for edge in mesh.edges:
        a, b = edge.vertices
        group[root(a)] = root(b)
    connected = defaultdict(list)
    for vert in mesh.vertices:
        connected[root(vert.index)].append(vert.index)
    return list(connected.values())


def duplicate_piece(obj, keep):
    part = obj.copy()
    part.data = obj.data.copy()
    bpy.context.collection.objects.link(part)
    mesh = bmesh.new()
    mesh.from_mesh(part.data)
    mesh.verts.ensure_lookup_table()
    remove = [v for v in mesh.verts if v.index not in keep]
    bmesh.ops.delete(mesh, geom=remove, context="VERTS")
    mesh.to_mesh(part.data)
    mesh.free()
    return part


def export_piece(name, obj, groups, transform):
    part = duplicate_piece(obj, {index for group in groups for index in group})
    export(name, transform_meshes([part], transform))
    bpy.data.objects.remove(part, do_unlink=True)


def shattered_oath():
    folder = pack("Shattered_Oath")
    obj, = open_mesh(next(folder.rglob("SM_ShatteredOath.fbx")))
    set_textures([obj], folder / "fbx", "ShatteredOath")
    pieces = sorted(islands(obj), key=lambda g: min((obj.matrix_world @ obj.data.vertices[i].co).z for i in g))
    hilt, shards = [], []
    for group in pieces:
        lowest = min((obj.matrix_world @ obj.data.vertices[i].co).z for i in group)
        (hilt if lowest < .17 else shards).append(group)
    if len(shards) != 5 or not hilt:
        raise RuntimeError(f"Expected the hilt and five blade shards, found {len(hilt)} hilt islands and {len(shards)} shards")
    scale = Matrix.Scale(.98 / 1.15, 4)
    hilt_origin = scale @ Matrix.Translation(Vector((0, 0, .08)))
    export_piece("ShatteredHilt", obj, hilt, hilt_origin)
    export_piece("RestoredShatteredOath", obj, pieces, hilt_origin)
    for index, shard in enumerate(shards, 1):
        center = sum((obj.matrix_world @ obj.data.vertices[i].co for i in shard), Vector()) / len(shard)
        export_piece(f"ShatteredShard{index}", obj, [shard], scale @ Matrix.Translation(-center))


def siege_ballista():
    folder = pack("Ballista_Mounted")
    obj, = open_mesh(next(folder.rglob("SM_Ballista_Mounted_Crossbow.fbx.fbx")))
    # This pack uses "Base_color" rather than the common "BaseColor" texture suffix.
    baked = next(folder.rglob("Material_Base_color.png"))
    bpy_img = bpy.data.images.load(str(baked))
    material = bpy.data.materials.new("BallistaWoodAndIron")
    material.use_nodes = True
    surface = material.node_tree.nodes.get("Principled BSDF")
    for file, socket in ((baked, "Base Color"), (baked.with_name("Material_Roughness.png"), "Roughness"),
                         (baked.with_name("Material_Metallic.png"), "Metallic")):
        node = material.node_tree.nodes.new("ShaderNodeTexImage")
        node.image = bpy_img if file == baked else bpy.data.images.load(str(file))
        if file != baked:
            node.image.colorspace_settings.name = "Non-Color"
        material.node_tree.links.new(node.outputs["Color"], surface.inputs[socket])
    obj.data.materials.clear()
    obj.data.materials.append(material)
    base, launcher = [], []
    for group in islands(obj):
        lowest = min((obj.matrix_world @ obj.data.vertices[i].co).z for i in group)
        (launcher if lowest >= .85 else base).append(group)
    yaw = Matrix.Rotation(math.pi * .5, 4, "Z")
    scale = Matrix.Scale(.72, 4)
    export_piece("BallistaBase", obj, base, scale @ yaw)
    pivot = Matrix.Translation(Vector((0, 0, -1.1)))
    level_barrel = Matrix.Rotation(math.radians(16), 4, "Y")
    export_piece("BallistaLauncher", obj, launcher, scale @ level_barrel @ yaw @ pivot)


def weapon(name, source, size, textures):
    if (output / f"SM_{name}.glb").is_file():
        return
    meshes = open_mesh(source)
    if source.suffix.lower() == ".fbx":
        set_textures(meshes, textures, name)
    export(name, fit_blade(meshes, size))


for name, (prefix, filename, size) in WEAPONS.items():
    folder = pack(prefix)
    weapon(name, next(folder.rglob(filename)), size, folder)

staff_root = pack("Rpg_Magic_Staff")
for file in sorted(staff_root.rglob("SM_Staff_*.FBX")):
    name = file.stem.removeprefix("SM_Staff_")
    texture_dir = file.parent.parent / "Textures" / name
    if not texture_dir.is_dir():
        texture_dir = file.parent.parent / "Textures"
    if not (output / f"SM_Staff_{name}.glb").is_file():
        # The pack shares one textures folder. Filter materials by the model's own name.
        meshes = open_mesh(file)
        own = output / "StaffTextures" / name
        own.mkdir(parents=True, exist_ok=True)
        for texture in texture_dir.rglob(f"T_Staff_{name}_*"):
            target = own / texture.name
            if not target.exists():
                target.write_bytes(texture.read_bytes())
        set_textures(meshes, own, name)
        export(f"Staff_{name}", fit_blade(meshes, 1.85))
shattered_oath()
siege_ballista()
