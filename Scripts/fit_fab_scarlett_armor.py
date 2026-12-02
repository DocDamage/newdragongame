"""Fit the supplied Fab clothing to Scarlett's reference rig in Blender."""

import json
from math import cos, pi, sin
import os
from pathlib import Path
import sys
import zipfile

import bmesh
import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from mathutils.geometry import barycentric_transform
from mathutils.kdtree import KDTree

sys.path.insert(0, str(Path(__file__).resolve().parent))
from poncho_fabric import fabric_spec
from wardrobe_pbr import VERIFIED_OUTFITS, material_policies, royal_dress_material


root, vendor = (Path(value).resolve() for value in sys.argv[sys.argv.index("--") + 1:])
output = root / "fitted"
output.mkdir(exist_ok=True)
reference = json.loads((root / "reference.json").read_text())
manifest = {}

BLUE_MATERIALS = {
    "M_Skirt": "Skirt", "M_Shoulder_Armour": "Shoulder_Armour",
    "M_Shirt": "Shirt", "M_Leather_Straps": "Leather_Straps",
    "M_Forearms_Armour": "Forearms_Armour", "M_Crown": "Blue_Crown",
    "M_Crown_Cloth": "Crown_chainmail_Cloth", "M_Armour": "Chest_Armour",
    "M_Boots": "Boots", "M_Biceps_armour": "Biceps_armour",
}
SOURCES = {
    "RoyalDress": "Avatall Eve Lniker Royal Dress/dress_lniker_royal_ex.fbx",
    "Poncho": "Poncho/poncho_glb.glb",
    "PlateArmor": "regular armor set/free_female_armor_2.glb",
    "VikingSet": "viking armor set/viking.glb",
    "ShogunMask": "shogun mask/shogun_mask_1_basic_form_3rd_subdiv.glb",
    "Jingasa": "japanese hat/japanese_hat_jingasa.glb",
    "FantasyHelmet": "fantasy helmut/fantasy_helmet.glb",
}
COLORS = {
    "RoyalDress": (0.30, 0.062, 0.13),
    "ShogunMask": (0.29, 0.046, 0.031),
    "Jingasa": (0.13, 0.083, 0.044),
}
BODY_MORPHS = {
    "Body_WeightPos", "Body_Athletic", "Body_ChestSizeNeg", "Body_ChestSizePos",
    "Body_WaistSizePos", "Body_HipSizeNeg", "Body_HipsBigger", "Body_ButtSizePos",
    "Body_ArmSizePos", "Body_LegSizePos",
}
FACE_MORPHS = {
    "EyeSizeNeg", "EyeSizePos", "EyeHeightNeg", "EyeHeightPos", "EyeSeperateNeg", "EyeSeperatePos",
    "CheekBulgeNeg", "CheekBulgePos", "CheekboneSizeNeg", "CheekboneSizePos", "JawWidthNeg", "JawWidthPos",
    "ChinHeightNeg", "ChinHeightPos", "NoseSizeNeg", "NoseSizePos", "NoseWidthNeg", "NoseWidthPos",
    "NoseTipHeightNeg", "NoseTipHeightPos", "LipUpperSizeNeg", "LipUpperSIzePos",
    "LipLowerSizeNeg", "LipLowerSizePos", "LipCurveDown", "LipCurveUp", "ElfEarsLong",
}


def safe_name(value):
    return "".join(c if c.isascii() and c.isalnum() else "_" for c in value).strip("_")


def unpack_blue():
    path = vendor / "Fantasy Blue Armor" / "bluearmor.zip"
    with zipfile.ZipFile(path) as archive:
        for entry in archive.namelist():
            name = Path(entry)
            if name.suffix.lower() in {".fbx", ".png"}:
                assert not name.is_absolute() and ".." not in name.parts, entry
                target = root / "blue" / name
                if not target.is_file():
                    archive.extract(entry, root / "blue")
    return root / "blue" / "BlueArmor.fbx"


def import_meshes(path):
    previous = set(bpy.context.scene.objects)
    if path.suffix.lower() == ".glb":
        bpy.ops.import_scene.gltf(filepath=str(path))
    else:
        bpy.ops.import_scene.fbx(filepath=str(path))
    nodes = [node for node in bpy.context.scene.objects if node not in previous]
    return [node for node in nodes if node.type == "MESH"], next((node for node in nodes if node.type == "ARMATURE"), None)


def bake_world(mesh, fit=lambda point: point):
    transform = mesh.matrix_world.copy()
    mesh.parent = None
    mesh.matrix_world = Matrix.Identity(4)
    for vertex in mesh.data.vertices:
        vertex.co = fit(transform @ vertex.co)
    if mesh.data.shape_keys:
        for key in mesh.data.shape_keys.key_blocks:
            for vertex in key.data:
                vertex.co = fit(transform @ vertex.co)
    mesh.data.update()


def trim_faces(mesh, keep):
    edit = bmesh.new()
    edit.from_mesh(mesh.data)
    bmesh.ops.delete(edit, geom=[face for face in edit.faces if not keep(face.calc_center_median(), face.material_index)],
                     context="FACES")
    edit.to_mesh(mesh.data)
    edit.free()


def weight_source(*meshes):
    vertices = [(mesh, vertex) for mesh in meshes for vertex in mesh.data.vertices if vertex.groups]
    tree = KDTree(len(vertices))
    for index, (_, vertex) in enumerate(vertices):
        tree.insert(vertex.co, index)
    tree.balance()
    return tree, vertices


def transfer_morphs(garment, sources, wanted, *, torso_only=False):
    """Move each garment vertex with the closest point on Scarlett's reference surface."""
    rest, triangles, displacements = [], [], {}
    for source in sources:
        mesh = source.data
        offset = len(rest)
        basis = [vertex.co.copy() for vertex in mesh.vertices]
        rest.extend(basis)
        mesh.calc_loop_triangles()
        triangles.extend(tuple(offset + index for index in tri.vertices) for tri in mesh.loop_triangles
                         if not torso_only or all(abs(basis[index].x) < .178 for index in tri.vertices))
        keys = mesh.shape_keys.key_blocks if mesh.shape_keys else None
        for name in wanted:
            key = keys.get(name) if keys else None
            if name in displacements or key:
                delta = displacements.setdefault(name, [Vector()] * offset)
                delta.extend((vertex.co - point for vertex, point in zip(key.data, basis))
                             if key else [Vector()] * len(basis))

    tree = BVHTree.FromPolygons(rest, triangles, all_triangles=True)
    unit = tuple(Vector(vector) for vector in ((1, 0, 0), (0, 1, 0), (0, 0, 1)))
    bindings = []
    for vertex in garment.data.vertices:
        closest, _, index, _ = tree.find_nearest(vertex.co)
        triangle = triangles[index]
        weights = barycentric_transform(closest, *(rest[i] for i in triangle), *unit)
        bindings.append((triangle, weights))

    added = []
    for name, delta in sorted(displacements.items()):
        offsets = [delta[a] * weights.x + delta[b] * weights.y + delta[c] * weights.z
                   for (a, b, c), weights in bindings]
        if not any(offset.length_squared > 1e-10 for offset in offsets):
            continue
        if not garment.data.shape_keys:
            garment.shape_key_add(name="Basis", from_mix=False)
        key = garment.shape_key_add(name=name, from_mix=False)
        for point, vertex, offset in zip(key.data, garment.data.vertices, offsets):
            point.co = vertex.co + offset
        added.append(name)
    assert added, f"No source morphs were transferred to {garment.name}"
    return added


def skin(mesh, rig, source=None, rigid=None, influences=None, weights_by_vertex=None):
    mesh.vertex_groups.clear()
    groups = {}

    def group(name):
        if name not in groups:
            assert name in rig.data.bones, name
            groups[name] = mesh.vertex_groups.new(name=name)
        return groups[name]

    if rigid:
        group(rigid).add([vertex.index for vertex in mesh.data.vertices], 1, "REPLACE")
    else:
        for vertex in mesh.data.vertices:
            if weights_by_vertex is not None and vertex.index in weights_by_vertex:
                weights = weights_by_vertex[vertex.index]
            elif influences:
                weights = influences(vertex.co)
            else:
                tree, vertices = source
                nearby = {}
                for _, index, distance in tree.find_n(vertex.co, 4):
                    owner, nearest = vertices[index]
                    influence = 1.0 / ((distance + .005) ** 2)
                    for value in nearest.groups:
                        name = owner.vertex_groups[value.group].name
                        nearby[name] = nearby.get(name, 0) + value.weight * influence
                weights = sorted(nearby.items(), key=lambda row: row[1], reverse=True)[:4]
            total = sum(weight for _, weight in weights)
            for name, weight in weights:
                if weight > 0:
                    group(name).add([vertex.index], weight / total, "REPLACE")
    bind(mesh, rig)


def unit(value):
    return min(1., max(0., value))


def ease(value):
    t = unit(value)
    return t * t * (3 - 2 * t)


def profile(value, guides):
    for (start, low), (end, high) in zip(guides, guides[1:]):
        if value <= end:
            return low + (high - low) * unit((value - start) / (end - start))
    return guides[-1][1]


def fit_dress_clearance(garment, references, *, morphs=False):
    mesh = garment.data
    neighbors = [[] for _ in mesh.vertices]
    for edge in mesh.edges:
        first, second = edge.vertices
        neighbors[first].append(second)
        neighbors[second].append(first)

    keys = mesh.shape_keys.key_blocks if mesh.shape_keys else ()
    shapes = [(None, mesh.vertices)] if not morphs else [(key.name, key.data) for key in list(keys)[1:]]
    for name, points in shapes:
        surface, triangles = [], []
        for reference_mesh in references:
            reference_data = reference_mesh.data
            offset = len(surface)
            source = reference_data.shape_keys.key_blocks.get(name) if name and reference_data.shape_keys else None
            surface.extend(vertex.co.copy() for vertex in (source.data if source else reference_data.vertices))
            reference_data.calc_loop_triangles()
            triangles.extend(tuple(offset + index for index in face.vertices) for face in reference_data.loop_triangles
                             if "Torso" not in reference_mesh.name or
                             all(abs(reference_data.vertices[index].co.x) < .183 for index in face.vertices))
        shell = BVHTree.FromPolygons(surface, triangles, all_triangles=True)
        offsets = [Vector() for _ in points]
        for index, point in enumerate(points):
            p = point.co
            center = Vector((0, .011, p.z))
            outward = (p - center).normalized()
            if not outward.length_squared:
                continue
            # Keep the bodice side edges inside the arm line. Above the waist
            # establish front/back clearance without pushing the seams outward.
            front = Vector((0, -1 if p.y < .011 else 1, 0))
            outward = outward.lerp(front, ease((p.z - 1.215) / .112)).normalized()
            hit, _, _, _ = shell.ray_cast(p + outward * .43, -outward, .51)
            if hit is None:
                continue
            margin = .010 + .014 * (1 - ease((p.z - 1.06) / .205))
            margin *= 1 - .62 * ease((p.z - 1.397) / .081)
            clearance = (hit - p).dot(outward) + margin
            skirt = 1 - ease((p.z - 1.18) / .114)
            offsets[index] = outward * (max(0, min(clearance, .055)) * skirt)

        # Blend the clearance into the panels so one ray at a mesh seam can't
        # create a pointed bump. Leave the panel topology and hems intact.
        for _ in range(4):
            offsets = [offset.lerp(sum((offsets[j] for j in row), Vector()) / len(row), .42) if row else offset
                       for offset, row in zip(offsets, neighbors, strict=True)]
        for point, offset in zip(points, offsets, strict=True):
            point.co += offset


def inset_dress_lining(body, garment):
    # Keep the visible skin at the armholes and neckline at its original size.
    # Only inset skin close to a bodice panel so a crossed arm pose has room.
    cloth = garment.data
    cloth.calc_loop_triangles()
    triangles = [tuple(face.vertices) for face in cloth.loop_triangles]
    cloth_shapes = cloth.shape_keys.key_blocks
    body_shapes = [(None, body.data.vertices)]
    body_shapes.extend((key.name, key.data) for key in body.data.shape_keys.key_blocks)
    for name, points in body_shapes:
        shape = cloth_shapes.get(name) if name else None
        shell = BVHTree.FromPolygons([p.co for p in (shape.data if shape else cloth.vertices)],
                                     triangles, all_triangles=True)
        for point in points:
            p = point.co
            edge = (1 - ease((abs(p.x) - .127) / .035)) * (1 - ease((p.z - 1.40) / .055))
            if p.z < 1.23 or not edge:
                continue
            outward = Vector((0, -1 if p.y < .01 else 1, 0))
            hit, _, _, distance = shell.ray_cast(p + outward * .046, -outward, .067)
            if hit is not None:
                p -= outward * (.023 * edge * ease((p.z - 1.23) / .068) * ease(distance / .034))


def torso_weights(point):
    upper = ease((point.z - 1.20) / .21)
    pelvis = 1 - ease((point.z - 1.04) / .19)
    collar = .54 * ease((abs(point.x) - .113) / .068) * ease((point.z - 1.423) / .077)
    side = "l" if point.x > 0 else "r"
    trunk = 1 - pelvis - collar
    return (("pelvis", pelvis), ("spine_04", trunk * (1 - upper)), ("spine_05", trunk * upper),
            ("clavicle_" + side, collar))


def plate_weights(mesh):
    """Keep each disconnected metal plate on the same set of bones."""
    result = {}
    neighbors = {}
    coincident = {}
    points = mesh.data.vertices
    for polygon in mesh.data.polygons:
        material = mesh.data.materials[polygon.material_index].name
        if material.startswith("PlateArmor_Chest"):
            for index in polygon.vertices:
                result[index] = torso_weights(points[index].co)
        elif material.startswith("PlateArmor_Arm"):
            for a, b in polygon.edge_keys:
                neighbors.setdefault(a, set()).add(b)
                neighbors.setdefault(b, set()).add(a)
            for index in polygon.vertices:
                key = tuple(round(component, 5) for component in points[index].co)
                other = coincident.setdefault(key, index)
                neighbors[index].add(other)
                neighbors[other].add(index)

    while neighbors:
        pending = [next(iter(neighbors))]
        piece = []
        while pending:
            index = pending.pop()
            links = neighbors.pop(index, None)
            if links is not None:
                piece.append(index)
                pending.extend(links)
        coordinates = [points[index].co for index in piece]
        side = "l" if sum(point.x for point in coordinates) > 0 else "r"
        if min(abs(point.x) for point in coordinates) > .273:
            weights = (("lowerarm_" + side, 1.),)
        elif max(point.z for point in coordinates) > 1.438:
            weights = (("clavicle_" + side, .62), ("upperarm_" + side, .38))
        else:
            weights = (("upperarm_" + side, 1.),)
        for index in piece:
            result[index] = weights
    return result


def dress_weights(point):
    hip = 1 - ease((point.z - 1.09) / .165)
    thigh = .87 * (1 - ease((point.z - .966) / .16))
    left = ease((point.x + .10) / .20)
    upper = ease((point.z - 1.24) / .17)
    return (("pelvis", hip - thigh), ("thigh_l", thigh * left), ("thigh_r", thigh * (1 - left)),
            ("spine_04", (1 - hip) * (1 - upper)), ("spine_05", (1 - hip) * upper))


def poncho_weights(point):
    # The collar and shoulder line support the cloth. Lower panels follow the
    # trunk so a lowered forearm cannot gather the material around the elbow.
    side = "l" if point.x > 0 else "r"
    shoulder = ease((abs(point.x) - .11) / .12) * ease((point.z - 1.285) / .16)
    sleeve = .36 * shoulder
    collar = .15 * shoulder
    bend = .46 * (1 - ease((point.z - 1.11) / .29))
    trunk = 1 - sleeve - collar
    return (("spine_05", trunk * (1 - bend)), ("spine_04", trunk * bend),
            ("clavicle_" + side, collar), ("upperarm_" + side, sleeve))


def bind(mesh, rig):
    for modifier in list(mesh.modifiers):
        if modifier.type == "ARMATURE":
            mesh.modifiers.remove(modifier)
    mesh.parent = rig
    mesh.matrix_parent_inverse = rig.matrix_world.inverted()
    deformation = mesh.modifiers.new("Scarlett", "ARMATURE")
    deformation.object = rig


SCARLETT_ARM = (
    Vector((.150, .028, 1.460)), Vector((.238, .025, 1.345)),
    Vector((.332, .006, 1.219)), Vector((.462, -.127, 1.063)),
)
PLATE_ARM = ((.19, .059, .851), (.39, .073, .736), (.61, .033, .533), (.95, -.073, .374))
BLUE_ARM = ((.195, .031, 1.599), (.362, .038, 1.599), (.520, .046, 1.606), (.86, .019, 1.613))


def fit_arm(point, source, thickness, fit_trunk):
    x, y, z = point
    sign = 1 if x >= 0 else -1
    distance = abs(x)
    start = source[0][0]
    if distance <= start:
        return fit_trunk(point)
    segment = min(sum(distance >= anchor[0] for anchor in source[1:]), len(source) - 2)
    first, last = source[segment:segment + 2]
    a, b = SCARLETT_ARM[segment:segment + 2]
    t = (distance - first[0]) / (last[0] - first[0])
    center_y = first[1] + (last[1] - first[1]) * t
    center_z = first[2] + (last[2] - first[2]) * t
    forward = (b - a).normalized()
    transverse = Vector((0, 1, 0)) - forward * forward.y
    transverse.normalize()
    up = forward.cross(transverse)
    fitted = a.lerp(b, t) + transverse * ((y - center_y) * thickness[0]) + up * ((z - center_z) * thickness[1])
    fitted.x *= sign
    return Vector(fit_trunk(point)).lerp(fitted, min(1, (distance - start) / .085))


def blue_trunk(p):
    z = 1.54 + (p.z - 1.70) * .86
    hips = min(1, max(0, (1.17 - z) / .20))
    chest = max(0, 1 - abs(z - 1.36) / .19)
    return (p.x * (.93 + .15 * hips), p.y * (1.02 + .09 * hips) - .008 - .016 * chest, z)


def plate_trunk(p):
    # The source's two domes sit at 0.62-0.70 m. Register that band to
    # Scarlett's chest while shortening the belly plates below it.
    z = profile(p.z, ((.31, 1.035), (.50, 1.174), (.61, 1.319), (.68, 1.389),
                      (.77, 1.438), (.89, 1.486), (.98, 1.513), (1.18, 1.55)))
    width = profile(p.z, ((.31, .80), (.54, .77), (.69, .80), (.82, .84), (1.18, .81)))
    front = profile(p.z, ((.31, .56), (.49, .53), (.61, .72), (.70, .76), (.86, .85), (1.18, .70)))
    y = p.y * front - .011 if p.y < 0 else p.y * .61 + .006
    return (p.x * width, y, z)


def fit_dress(p):
    z = profile(p.z, ((.68, .858), (.82, .993), (.945, 1.108), (1.055, 1.177),
                      (1.165, 1.229), (1.235, 1.311), (1.288, 1.385), (1.36, 1.481)))
    width = profile(p.z, ((.68, .84), (.82, .76), (.94, .83), (1.06, 1.01), (1.17, 1.16),
                          (1.27, 1.08), (1.36, 1.04)))
    front = profile(p.z, ((.68, 1.27), (.90, 1.25), (1.15, 1.24), (1.28, 1.45), (1.36, 1.20)))
    y = -.016 + p.y * (front if p.y < 0 else .84)
    # Pull the two flared hip tabs into the skirt so they clear the lowered arms.
    tab = ease((abs(p.x) - .164) / .071) * (1 - ease((p.z - .988) / .11))
    armhole = ease((abs(p.x) - .099) / .045) * ease((z - 1.26) / .11)
    inner_edge = .012 * armhole if p.y < .046 else -.005 * armhole
    return (p.x * width * (1 - .10 * tab - .072 * armhole),
            y + .026 * tab * (-1 if p.y < .074 else 1) + inner_edge, z)


def redrape_poncho(mesh):
    # Recut the fabric as a shoulder mantle with separate front/back drape
    # below the arm openings. The diagonals and fringe of the vendor poncho
    # remain in the silhouette. Deep sculpted sleeve folds are removed.
    panel = mesh.data.materials[0]
    binding = bpy.data.materials.new("Poncho_Binding")
    fringe = bpy.data.materials.new("Poncho_Fringe")
    manifest[panel.name] = fabric_spec(output)
    manifest[binding.name] = {"color": (.097, .022, .011), "metallic": 0., "roughness": .94}
    manifest[fringe.name] = {"color": (.167, .042, .020), "metallic": 0., "roughness": .94}
    sectors = 144
    bands = (0., .045, .105, .155, .225, .30, .375, .45, .525, .60, .675,
             .75, .81, .86, .905, .94, .969, 1.)
    spread = ((0., .084), (.15, .169), (.32, .251), (.54, .245), (.77, .221), (1., .208))
    front = ((0., .075), (.15, .131), (.32, .201), (.47, .211), (.70, .188), (1., .195))
    back = ((0., .067), (.15, .087), (.32, .141), (.53, .155), (1., .153))
    depth = ((0., 1.536), (.15, 1.513), (.32, 1.441), (.47, 1.331), (.71, 1.175), (1., 1.003))
    points, faces, slots = [], [], []
    parameters = []

    def point(t, a):
        side, facing = sin(a), cos(a)
        opening = abs(side) ** 4 * ease((t - .24) / .76)
        fold = (.004 + .010 * t) * sin(9 * a + .82 * t) * ease((t - .18) / .70)
        x = side * (profile(t, spread) + fold)
        y = .014 - facing * (profile(t, front if facing > 0 else back) + fold) * max(abs(facing), .001) ** -.43
        shoulder = abs(side) * ease((t - .06) / .21) * (1 - ease((t - .31) / .22))
        forward = max(0., facing)
        diagonal = ease((abs(side) - .16) / .39) * forward
        front_hem = (.10 * forward + .15 * diagonal) * ease((t - .48) / .52)
        z = profile(t, depth) + .025 * shoulder + .275 * opening + front_hem + .046 * t * t * side - .016 * t * cos(2 * a)
        return (x, y, z)

    for t in bands:
        for i in range(sectors):
            angle = 2 * pi * i / sectors
            points.append(point(t, angle))
            parameters.append((t, angle))
    for row in range(len(bands) - 1):
        for col in range(sectors):
            a, b = row * sectors + col, row * sectors + (col + 1) % sectors
            faces.append((a, a + sectors, b + sectors, b))
            slots.append(1 if row < 1 or row == len(bands) - 2 else 0)

    for i in range(sectors):
        angle = 2 * pi * (i + .5) / sectors
        origin = Vector(point(1., angle))
        across = Vector((cos(angle), sin(angle), 0)) * .0013
        fall = Vector((.006 * sin(21 * angle), .006 * cos(11 * angle), -.035 - .018 * (.5 + .5 * sin(17 * angle))))
        start = len(points)
        points.extend((origin - across, origin + across, origin + fall + across * .55, origin + fall - across * .55))
        parameters.extend([(1., angle)] * 4)
        faces.append(tuple(range(start, start + 4)))
        slots.append(2)

    cloth = bpy.data.meshes.new("PonchoDrape")
    cloth.from_pydata(points, [], faces)
    cloth.update()
    for material in (panel, binding, fringe):
        cloth.materials.append(material)
    uv = cloth.uv_layers.new(name="Fabric")
    for face, material_index in zip(cloth.polygons, slots, strict=True):
        face.material_index = material_index
        face.use_smooth = material_index != 2
        if material_index == 2:
            coordinates = ((0., 0.), (1., 0.), (1., 1.), (0., 1.))
        else:
            row, col = divmod(face.index, sectors)
            coordinates = ((col / sectors, bands[row]), (col / sectors, bands[row + 1]),
                           ((col + 1) / sectors, bands[row + 1]), ((col + 1) / sectors, bands[row]))
        for loop, coord in zip(face.loop_indices, coordinates, strict=True):
            uv.data[loop].uv = coord
    mesh.data = cloth
    mesh.parent = None
    mesh.matrix_world = Matrix.Identity(4)
    mesh.shape_key_add(name="Basis", from_mix=False)
    # Fold the fabric behind each forearm independently when it crosses the
    # front of the waist. The collar and standing drape keep their base fit.
    for side, sign in (("L", 1), ("R", -1)):
        key = mesh.shape_key_add(name=f"Poncho_Forearm_{side}", from_mix=False)
        for vertex, (t, angle) in zip(key.data, parameters, strict=True):
            lateral = sin(angle)
            lower = ease((t - .335) / .46)
            front = ease((cos(angle) - .14) / .59)
            side_weight = ease((sign * lateral + .20) / .40)
            fold = lower * front * side_weight
            vertex.co.y += .081 * fold
            vertex.co.z += (.076 + .066 * ease(abs(lateral) / .48)) * fold


def blue_fit(mesh):
    name = mesh.name
    if "Boots" in name:
        def boot(p):
            sign = 1 if p.x > 0 else -1
            return (sign * (.146 + (abs(p.x) - .086) * .92), p.y * .93 - .005, p.z * .94 - .009)
        return boot
    if "Crown" in name:
        return lambda p: (p.x * .61, p.y * .85 - .033, 1.521 + (p.z - 1.587) * .88)
    if any(key in name for key in ("Shirt", "Forearms", "Biceps", "Shoulder")):
        return lambda p: fit_arm(p, BLUE_ARM, (1.12, 1.10), blue_trunk)
    return blue_trunk


def fit_mesh(name, mesh):
    if name in ("BlueArmor", "BlueCrown"):
        return blue_fit(mesh)
    if name == "VikingSet":
        bound = [mesh.matrix_world @ Vector(corner) for corner in mesh.bound_box]
        if max(p.z for p in bound) < .0176:
            # The original scene uses centimeters and an off-center origin.
            center = .01683 if sum(p.x for p in bound)/8 < .0208 else .02498
            side = -1 if center < .0208 else 1
            return lambda p: (side * .146 + (p.x - center) * 31, p.y * 34 - .057, (p.z - .0033) * 33 - .013)
        return lambda p: ((p.x - .02075) * 37, p.y * 38 - .018, 1.19 + (p.z - .0343) * 23)
    if name == "PlateArmor" and mesh.name.startswith("Arm"):
        return lambda p: fit_arm(p, PLATE_ARM, (.79, .72), plate_trunk)
    if name == "RoyalDress":
        return fit_dress
    if name == "FantasyHelmet":
        def helmet(p):
            z = 1.523 + p.z * .0027
            if mesh.name.startswith("HelmetPiece1"):
                # Keep the eye line low while opening up the crown over the scalp.
                z += .037 * min(1, max(0, (z - 1.735) / .077))
            return (p.x * .00267, p.y * .00270 + .003, z)
        return helmet
    return {
        "PlateArmor": plate_trunk,
        "ShogunMask": lambda p: (p.x * .158, -.051 + (p.y + .414) * .17, 1.534 + (p.z + 1.333) * .168),
        "Jingasa": lambda p: (p.x * .93, p.y * .93 + .006, 1.738 + (p.z - 1.931) * .79),
    }[name]


def texture_image(socket):
    if not socket or not socket.is_linked:
        return None
    node = socket.links[0].from_node
    if node.type == "TEX_IMAGE":
        return node.image
    return next((result for child in node.inputs if (result := texture_image(child))), None)


def write_texture(image, stem):
    if not image or not image.packed_file:
        return None
    data = bytes(image.packed_file.data)
    if data.startswith(b"\x89PNG"):
        suffix = ".png"
    elif data.startswith(b"\xff\xd8"):
        suffix = ".jpg"
    else:
        raise ValueError(f"Unsupported texture encoding for {image.name}")
    path = output / (stem + suffix)
    path.write_bytes(data)
    return path.name


def vendor_material(name, material, policy=None):
    original = material.name
    label = safe_name(name + "_" + original)
    surface = next((node for node in material.node_tree.nodes if node.type == "BSDF_PRINCIPLED"), None) if material.use_nodes else None
    authored_color = COLORS.get(name, (.5, .5, .5))
    authored_metal = .45 if name in {"ShogunMask", "FantasyHelmet", "PlateArmor", "BlueArmor", "BlueCrown"} else .0
    entry = {"color": authored_color, "metallic": authored_metal, "roughness": .56}
    if name == "RoyalDress":
        entry.update(royal_dress_material(vendor / SOURCES[name], output, label))
    elif surface and name not in {"BlueArmor", "BlueCrown"}:
        for key, socket in (("base", "Base Color"), ("normal", "Normal"), ("orm", "Roughness")):
            if path := write_texture(texture_image(surface.inputs.get(socket)), label + "_" + key):
                entry[key] = path
        if "base" in entry:
            entry["color"] = (1, 1, 1)
            entry["flip_green"] = True
    if policy:
        if not {"base", "normal", "orm"} <= entry.keys():
            raise ValueError(f"{name} material {original} is missing verified base, normal, or packed ORM data")
        entry["source_pbr"] = policy
    if name.startswith("Blue") and original in BLUE_MATERIALS:
        for tile in (0, 1):
            spec = entry.copy()
            prefix = BLUE_MATERIALS[original]
            texture_root = root / "blue" / "BlueArmorTextures"
            for key, token in (("base", "BaseColor"), ("normal", "Normal"), ("orm", "OcclusionRoughnessMetallic")):
                file = texture_root / f"{prefix}{token}_{1001 + tile}.png"
                if file.is_file():
                    spec[key] = (Path("..") / file.relative_to(root)).as_posix()
            if "base" in spec:
                spec["color"] = (1, 1, 1)
                manifest[label + ("_Tile2" if tile else "")] = spec
    if label not in manifest:
        manifest[label] = entry
    material.name = label
    return label


def assign_blue_tiles(mesh):
    uv = mesh.data.uv_layers.active
    if not uv:
        return
    start_slots = len(mesh.data.materials)
    tiles = {}
    for slot in range(start_slots):
        original = mesh.data.materials[slot]
        label = original.name + "_Tile2"
        if label in manifest:
            material = bpy.data.materials.get(label)
            if not material:
                material = original.copy()
                material.name = label
            tiles[slot] = len(mesh.data.materials)
            mesh.data.materials.append(material)
    for face in mesh.data.polygons:
        avg = sum(uv.data[i].uv.x for i in face.loop_indices) / len(face.loop_indices)
        if avg > 1.00001:
            if face.material_index in tiles:
                face.material_index = tiles[face.material_index]
            for i in face.loop_indices:
                uv.data[i].uv.x -= 1


def join(meshes, name):
    bpy.ops.object.select_all(action="DESELECT")
    for mesh in meshes:
        mesh.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    meshes[0].name = name
    return meshes[0]


def reduce(mesh, limit):
    mesh.data.calc_loop_triangles()
    triangles = len(mesh.data.loop_triangles)
    if triangles <= limit:
        return
    bpy.context.view_layer.objects.active = mesh
    modifier = mesh.modifiers.new("Game resolution", "DECIMATE")
    modifier.ratio = limit / triangles
    bpy.ops.object.modifier_apply(modifier=modifier.name)


def make_stock_materials(mesh, key):
    for material, (slot, asset) in zip(mesh.data.materials, reference[key]["slots"], strict=True):
        label = "Stock_" + safe_name(key + "_" + slot)
        manifest[label] = {"asset": asset}
        material.name = label



def add_plate_lining(body):
    # Keep a continuous surface from the collar through each shoulder. The plate
    # shell deforms over it and no cut skin edge is exposed when the arm drops.
    label = "PlateArmor_PaddedUnderlayer"
    liner = bpy.data.materials.new(label)
    manifest[label] = {"color": (.031, .024, .021), "metallic": 0., "roughness": .83}
    slot = len(body.data.materials)
    body.data.materials.append(liner)
    for face in body.data.polygons:
        center = face.center
        if face.material_index != 1 or center.z < 1.502 or abs(center.x) > .081:
            face.material_index = slot

    for vertex in body.data.vertices:
        point = vertex.co
        collar = min(1, max(0, (1.50 - point.z) / .10))
        if collar <= 0 or abs(point.x) >= .215:
            continue
        offset = Vector((-point.x * .065, (.018 - point.y) * .12, 0)) * collar
        vertex.co += offset
        for key in body.data.shape_keys.key_blocks:
            key.data[vertex.index].co += offset



def add_poncho_liner(body):
    name = "Poncho_Undershirt"
    liner = bpy.data.materials.new(name)
    manifest[name] = {"color": (.037, .024, .016), "metallic": 0., "roughness": .92}
    slot = len(body.data.materials)
    body.data.materials.append(liner)
    for face in body.data.polygons:
        p = face.center
        if face.material_index != 1 or (abs(p.x) < .405 and (p.z < 1.505 or abs(p.x) > .081)):
            face.material_index = slot

    # This is the fabric lining under the drape, so inset it over the covered
    # torso and leave the visible arm and neck silhouettes at body size.
    for points in [body.data.vertices, *(key.data for key in body.data.shape_keys.key_blocks)]:
        for vertex in points:
            p = vertex.co
            cover = (1 - ease((abs(p.x) - .133) / .085)) * (1 - ease((p.z - 1.42) / .082))
            shoulder = ease((abs(p.x) - .090) / .058) * (1 - ease((abs(p.x) - .211) / .068))
            shoulder *= ease((p.z - 1.36) / .06)
            p.x *= 1 - .065 * cover
            p.y += (.013 - p.y) * (.30 * cover + .12 * shoulder)
            p.z -= .027 * shoulder


def fit_plate_boots(boots):
    # Preserve the original greave silhouette and add radial room for the lining.
    def fit(point):
        center_x = .143 if point.x >= 0 else -.143
        shaft = min(1, max(0, (point.z - .06) / .15))
        return (center_x + (point.x - center_x) * (1 + .14 * shaft),
                .018 + (point.y - .018) * (1 + .14 * shaft), point.z)
    for vertex in boots.data.vertices:
        vertex.co = fit(vertex.co)
    for key in boots.data.shape_keys.key_blocks:
        for vertex in key.data:
            vertex.co = fit(vertex.co)
    make_stock_materials(boots, "feet")


def fit_leggings_under_boots(leggings, cuff):
    # Leave the visible upper leg alone. Inset the boot lining smoothly below
    # the cuff, using the same offset for the basis and every body morph.
    for vertex in leggings.data.vertices:
        p = vertex.co
        inside = min(1, max(0, (cuff - p.z) / .095))
        center_x = .145 if p.x >= 0 else -.145
        offset = Vector((center_x - p.x, .015 - p.y, 0)) * (.68 * inside)
        vertex.co += offset
        for key in leggings.data.shape_keys.key_blocks:
            key.data[vertex.index].co += offset
    make_stock_materials(leggings, "legs")


def build(name, path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    meshes, _ = import_meshes(path)
    if name == "RoyalDress":
        meshes = [mesh for mesh in meshes if "Dress_Linker" in mesh.name]
    elif name == "BlueArmor":
        meshes = [mesh for mesh in meshes if not mesh.name.startswith(("Cape", "Crown"))]
    elif name == "BlueCrown":
        meshes = [mesh for mesh in meshes if mesh.name.startswith("Crown")]
    assert meshes, (name, path)
    policies = material_policies(vendor, name) if name in VERIFIED_OUTFITS else {}
    originals = {m for mesh in meshes for m in mesh.data.materials if m}
    for material in originals:
        if name == "Poncho":
            material.name = "Poncho_poncho"
        else:
            vendor_material(name, material, policies.get(material.name))
    for mesh in meshes:
        if name == "Poncho":
            redrape_poncho(mesh)
        else:
            bake_world(mesh, fit_mesh(name, mesh))
        if name in {"PlateArmor", "RoyalDress"} and mesh.data.has_custom_normals:
            bpy.context.view_layer.objects.active = mesh
            bpy.ops.mesh.customdata_custom_splitnormals_clear()
        if name == "RoyalDress":
            for polygon in mesh.data.polygons:
                polygon.use_smooth = True
        if name.startswith("Blue"):
            assign_blue_tiles(mesh)
        if name == "Jingasa" and mesh.name.startswith("jingasarope_jingasa rope_"):
            # The cord has unusually dense geometry. Preserve the sparse, UV-mapped brim.
            reduce(mesh, 2800)
    gear = join(meshes, name + "Garment")
    limit = {"ShogunMask": 24000, "Poncho": 32000, "PlateArmor": 50000}.get(name, 80000)
    reduce(gear, limit)

    stock, rig = import_meshes(root / "torso.fbx")
    base = stock[0]
    rig_transform = rig.matrix_world.copy()
    rig.parent = None
    rig.matrix_world = rig_transform
    rig.name = "root"
    bake_world(base)
    headwear = name in {"ShogunMask", "Jingasa", "FantasyHelmet", "BlueCrown"}
    pieces = [gear]
    if headwear:
        face, _ = import_meshes(root / "head.fbx")
        for mesh in face:
            bake_world(mesh)
        transfer_morphs(gear, face, FACE_MORPHS)
        if name == "ShogunMask":
            # Write geometry and joint transforms in the same units for the FBX importer.
            bpy.context.scene.unit_settings.system = "METRIC"
            bpy.context.scene.unit_settings.scale_length = .01
            gear.data.transform(Matrix.Scale(100, 4), shape_keys=True)
            rig.matrix_world = Matrix.Scale(100, 4) @ rig.matrix_world
        skin(gear, rig, rigid="head")
    else:
        body, _ = import_meshes(root / "body_torso.fbx")
        legs, _ = import_meshes(root / "legs.fbx")
        feet, _ = import_meshes(root / "feet.fbx")
        body_legs, _ = import_meshes(root / "body_legs.fbx")
        hands, _ = import_meshes(root / "hands.fbx")
        for reference_mesh in [*body, *legs, *feet, *body_legs, *hands]:
            bake_world(reference_mesh)
        if name in {"Poncho", "RoyalDress"}:
            references = [*body, *legs] if name == "RoyalDress" else [*body, *body_legs]
            if name == "RoyalDress":
                fit_dress_clearance(gear, references)
            transfer_morphs(gear, references, BODY_MORPHS, torso_only=True)
            if name == "RoyalDress":
                fit_dress_clearance(gear, references, morphs=True)
            else:
                for morph in ("Body_ChestSizePos", "Body_ChestSizeNeg"):
                    key = gear.data.shape_keys.key_blocks.get(morph)
                    if key:
                        for point, base_point in zip(key.data, gear.data.vertices):
                            point.co = base_point.co.lerp(point.co, .53)
            skin(gear, rig, influences=poncho_weights if name == "Poncho" else dress_weights)
        else:
            transfer_morphs(gear, [*body, *body_legs, *feet, *hands], BODY_MORPHS)
            skin(gear, rig, source=weight_source(*body, *legs, *feet),
                 weights_by_vertex=plate_weights(gear) if name == "PlateArmor" else None)
        if name == "VikingSet":
            make_stock_materials(base, "torso")
            pieces.append(base)
        else:
            body_base = body[0]
            make_stock_materials(body_base, "body_torso")
            if name == "RoyalDress":
                def above_neckline(p, slot):
                    edge = 1.341 + .68 * abs(p.x) if p.y < -.025 else 1.39
                    return slot == 1 and (abs(p.x) >= .142 or p.z > edge)
                trim_faces(body_base, above_neckline)
                inset_dress_lining(body_base, gear)
            elif name == "PlateArmor":
                add_plate_lining(body_base)
            elif name == "Poncho":
                add_poncho_liner(body_base)
            else:
                trim_faces(body_base, lambda p, slot: slot == 1 and p.z > 1.462 and abs(p.x) < .125)
            pieces.append(body_base)
            hands_base = hands[0]
            make_stock_materials(hands_base, "hands")
            pieces.append(hands_base)

        if name in {"PlateArmor", "BlueArmor", "VikingSet"}:
            cuff = {"PlateArmor": .49, "BlueArmor": .46, "VikingSet": .36}[name]
            fit_leggings_under_boots(legs[0], cuff)
            pieces.extend(legs)
        if name == "PlateArmor":
            fit_plate_boots(feet[0])
            pieces.extend(feet)

    for mesh in pieces:
        bind(mesh, rig)
    final = join(pieces, "SK_" + name)
    bpy.ops.object.select_all(action="DESELECT")
    final.select_set(True)
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.export_scene.fbx(filepath=str(output / (final.name + ".fbx")), use_selection=True,
                             add_leaf_bones=False, bake_anim=False, mesh_smooth_type="FACE", apply_scale_options="FBX_SCALE_UNITS")
    final.data.calc_loop_triangles()
    print(f"SCALEBORN ARMOR FIT {name}: {len(final.data.loop_triangles)} triangles, "
          f"{len(final.data.shape_keys.key_blocks) - 1} morphs")


selected = set(os.environ.get("SCALEBORN_ARMOR_MESHES", "").split(",")) - {""}
manifest_path = output / "materials.json"
if selected and manifest_path.is_file():
    manifest = {key: value for key, value in json.loads(manifest_path.read_text()).items()
                if key.split("_", 1)[0] not in selected}
blue = unpack_blue()
for name, file in {**{name: vendor / path for name, path in SOURCES.items()}, "BlueArmor": blue, "BlueCrown": blue}.items():
    if not selected or name in selected:
        build(name, file)
manifest_path.write_text(json.dumps(manifest, indent=2))
