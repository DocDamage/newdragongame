"""Run in Blender to build the young crops and optimize the supplied mature plant."""

from math import cos, pi, sin
from pathlib import Path

import bpy
from mathutils import Matrix, Vector


PROJECT = Path(__file__).resolve().parent.parent
SOURCE = PROJECT.parent / "cannabis plant"
OUTPUT = PROJECT / "Saved/HomesteadAssetBuild"
OUTPUT.mkdir(parents=True, exist_ok=True)

# Texture coordinates use the atlas bounds of whole leaf shapes.
LEAVES = ((.058, .062, .286, .313), (.318, .058, .595, .304))


def export_mesh(obj, name):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=str(OUTPUT / f"{name}.fbx"), use_selection=True,
                             axis_forward="-Y", axis_up="Z", add_leaf_bones=False)


def build_plant(name, hemp):
    vertices, uvs, faces, slots = [], [], [], []

    def point(at, uv=(0, 0)):
        vertices.append(tuple(at))
        uvs.append(uv)
        return len(vertices) - 1

    def stem(start, end, radius, taper=.5):
        direction = (end - start).normalized()
        across = direction.cross(Vector((1, 0, 0))).normalized()
        other = direction.cross(across)
        first = len(vertices)
        for centre, size in ((start, radius), (end, radius * taper)):
            for side in range(6):
                angle = side * pi / 3
                point(centre + size * (across * cos(angle) + other * sin(angle)))
        for side in range(6):
            next_side = (side + 1) % 6
            faces.append((first + side, first + next_side, first + next_side + 6, first + side + 6))
            slots.append(0)

    def card(base, forward, right, width, length, rect, slot, bend):
        first = len(vertices)
        left, top, right_uv, bottom = rect
        normal = right.cross(forward).normalized()
        for row in range(3):
            along = row / 2
            for column in range(3):
                cross = column / 2
                at = base + forward * (along * length) + right * ((cross - .5) * width)
                at += normal * (sin(along * pi) * (1 - abs(cross - .5)) * bend)
                point(at, (left + (right_uv - left) * cross, 1 - bottom + (bottom - top) * along))
        for row in range(2):
            for column in range(2):
                start = first + row * 3 + column
                faces.append((start, start + 1, start + 4, start + 3))
                slots.append(slot)

    height = 1.48 if hemp else .76
    root, tip = Vector((0, 0, 0)), Vector((.032, -.015, height))
    stem(root, tip, .013 if hemp else .017, .22)
    levels = (.24, .36, .48, .59, .71, .83, .94) if hemp else (.18, .29, .39, .49, .59, .68, .77, .86, .94)
    for tier, fraction in enumerate(levels):
        joint = tip * fraction
        for side in range(2):
            angle = tier * 1.22 + pi * side
            radial = Vector((cos(angle), sin(angle), 0))
            lateral = Vector((-sin(angle), cos(angle), 0))
            reach = (.07 if hemp else .13) * (1.12 - fraction * .55)
            end = joint + radial * reach + Vector((0, 0, reach * .45))
            stem(joint, end, .007 if hemp else .009)
            tilt = .53 - fraction * .16 if (tier + side) % 2 else -.26 + fraction * .11
            leaf_forward = (radial + Vector((0, 0, tilt))).normalized()
            length = (.32 if hemp else .33) * (1.13 - fraction * .62)
            card(end, leaf_forward, lateral, length * 1.02, length, LEAVES[(side + tier) % 2], 1, .036)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    channel = mesh.uv_layers.new(name="UVMap")
    for polygon in mesh.polygons:
        for loop in polygon.loop_indices:
            channel.data[loop].uv = uvs[mesh.loops[loop].vertex_index]
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    for label in ("StemSurface", "AtlasLeaf"):
        mesh.materials.append(bpy.data.materials.get(label) or bpy.data.materials.new(label))
    for polygon, slot in zip(mesh.polygons, slots):
        polygon.material_index = slot
    export_mesh(obj, name)


def prepare_mature_plant():
    name = "SM_CannabisMature"
    bpy.ops.object.select_all(action="DESELECT")
    bpy.ops.import_scene.gltf(filepath=str(SOURCE / "marijuana_plant.glb"))
    parts = [obj for obj in bpy.context.scene.objects if obj.select_get() and obj.type == "MESH"]
    assert parts, "No mesh in the mature cannabis model"
    for obj in parts:
        transform = obj.matrix_world.copy()
        obj.parent = None
        obj.data.transform(transform)
        obj.matrix_world = Matrix.Identity(4)
    bpy.ops.object.select_all(action="DESELECT")
    for obj in parts:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = name
    obj.data.name = name

    assert len(obj.data.materials) == 1, "Unexpected material slots in the mature cannabis model"
    source_material = obj.data.materials[0]
    source_material.name = "MatureSurface"
    images = [node.image for node in source_material.node_tree.nodes if node.type == "TEX_IMAGE" and node.image]
    image, = images
    assert image.packed_file and image.file_format == "JPEG"
    (OUTPUT / "CannabisMatureBaseColor.jpg").write_bytes(image.packed_file.data)

    obj.data.calc_loop_triangles()
    original_triangles = len(obj.data.loop_triangles)
    modifier = obj.modifiers.new("Mature plant triangle budget", "DECIMATE")
    modifier.ratio = min(1.0, 32_000 / original_triangles)
    bpy.ops.object.modifier_apply(modifier=modifier.name)
    obj.data.calc_loop_triangles()
    midpoint = sum((Vector(point) for point in obj.bound_box), Vector()) / 8
    ground = min(point[2] for point in obj.bound_box)
    obj.data.transform(Matrix.Translation((-midpoint.x, -midpoint.y, -ground)))
    print(f"Mature plant triangles: {original_triangles:,} -> {len(obj.data.loop_triangles):,}")
    export_mesh(obj, name)


bpy.ops.wm.read_factory_settings(use_empty=True)
build_plant("SM_Hemp", True)
build_plant("SM_CannabisYoung", False)
prepare_mature_plant()
