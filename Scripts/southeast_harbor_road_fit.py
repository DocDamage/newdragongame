"""Fit the nine authored Harbor Plaza–Arena Approach visual panels to owner-5 terrain."""

import hashlib
from math import atan2, cos, floor, hypot, pi, radians, sin, tau
from pathlib import Path
import re
import struct

import unreal


MAP = "/Game/Scaleborn/World/Locations/LV_SoutheastCoast"
TERRAIN = "/Game/Scaleborn/World/ReferenceCoast/SM_MedievalKingdom.SM_MedievalKingdom"
PAVING = "/Game/CastleTown/Static_Mesh/Cobblestone_Road/SM_Cobbles_4M.SM_Cobbles_4M"
MATERIAL = "/Game/CastleTown/Materials/Instances/MI_Cobblestone_A.MI_Cobblestone_A"
MATERIAL_PARENT = "/Game/CastleTown/Materials/Masters/M_BasicTextured.M_BasicTextured"
# The exact ARENA_ROAD branch in setup_southeast_coast.py. Other paving stays in place.
POINTS = ((7750., -3850.), (6850., -2100.), (6400., -1490.))
TILE_NAMES = tuple(f"StaticMeshActor_{index}" for index in range(1665, 1674))
TILE_LABEL = re.compile(r"Southeast road paving(?:[ _]?\d+)?")
ORIGINAL_LENGTH = 395.
WIDTH = 390.
ORIGINAL_TOP = 772.
COAST_PIXEL_CM = 1271896.82 / 3072.


def xyz(vector):
    return [vector.x, vector.y, vector.z]


def xy_on_axis(center, yaw, along, across):
    return center[0] + cos(yaw) * along - sin(yaw) * across, center[1] + sin(yaw) * along + cos(yaw) * across


def recipe():
    rows = []
    for leg, (start, stop, count) in enumerate(zip(POINTS, POINTS[1:], (6, 3)), start=1):
        dx, dy = stop[0] - start[0], stop[1] - start[1]
        yaw, spacing = atan2(dy, dx), hypot(dx, dy) / count
        for index in range(count):
            rows.append((leg, index + 1, xy_on_axis(start, yaw, (index + .5) * spacing, 0.), yaw, spacing))
    return rows


def southeast_origin():
    # Match ScalebornWorldLayout's Southeast Coast pixel (2263, 2210).
    return unreal.Vector((1572 - 2210) * COAST_PIXEL_CM, (2263 - 1427) * COAST_PIXEL_CM, 0.)


def digest(path):
    with Path(path).open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest().upper()


def package_path(project, asset):
    package = asset.removeprefix("/Game/").split(".", 1)[0]
    return project / "Content" / (package + (".umap" if asset == MAP else ".uasset"))


def render_mesh(asset):
    lod = unreal.GeometryScriptMeshReadLOD(lod_type=unreal.GeometryScriptLODType.RENDER_DATA, lod_index=0)
    mesh, outcome = unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh_v2(
        asset, unreal.DynamicMesh(), unreal.GeometryScriptCopyMeshFromAssetOptions(), lod)
    assert outcome == unreal.GeometryScriptOutcomePins.SUCCESS, asset.get_path_name()
    queries, lists = unreal.GeometryScript_MeshQueries, unreal.GeometryScript_List
    _, positions, _ = queries.get_all_vertex_positions(mesh, False)
    _, indices, _ = queries.get_all_triangle_indices(mesh, False)
    vertices = lists.convert_vector_list_to_array(positions)
    faces = [(int(face.x), int(face.y), int(face.z)) for face in lists.convert_triangle_list_to_array(indices) if face.x >= 0]
    assert vertices and faces, asset.get_path_name()
    return vertices, faces


class HeightMesh:
    """Topmost rendered triangle at an XY, with 40 cm bins for the small survey area."""

    def __init__(self, vertices, faces, scope=None, front_sign=0):
        self.bins = {}
        for i, j, k in faces:
            a, b, c = vertices[i], vertices[j], vertices[k]
            x0, x1 = min(a.x, b.x, c.x), max(a.x, b.x, c.x)
            y0, y1 = min(a.y, b.y, c.y), max(a.y, b.y, c.y)
            if scope and (x1 < scope[0] or x0 > scope[1] or y1 < scope[2] or y0 > scope[3]):
                continue
            bx, by, cx, cy = b.x - a.x, b.y - a.y, c.x - a.x, c.y - a.y
            area = bx * cy - by * cx
            if abs(area) <= 1.e-7 or (front_sign and area * front_sign <= 0.):
                continue
            triangle = (a.x, a.y, a.z, bx, by, b.z - a.z, cx, cy, c.z - a.z, 1. / area)
            for x in range(floor(x0 / 40.), floor(x1 / 40.) + 1):
                for y in range(floor(y0 / 40.), floor(y1 / 40.) + 1):
                    self.bins.setdefault((x, y), []).append(triangle)

    def top(self, x, y):
        height = None
        for ax, ay, az, bx, by, bz, cx, cy, cz, inv in self.bins.get((floor(x / 40.), floor(y / 40.)), ()):
            dx, dy = x - ax, y - ay
            u, v = (dx * cy - dy * cx) * inv, (bx * dy - by * dx) * inv
            if u >= -1.e-6 and v >= -1.e-6 and u + v <= 1. + 1.e-6:
                value = az + u * bz + v * cz
                height = value if height is None else max(height, value)
        return height


def owner5_ground(project, origin):
    asset = unreal.load_asset(TERRAIN)
    assert asset and asset.get_editor_property("body_setup").get_editor_property("collision_trace_flag") == (
        unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    data = (project / "Content/Scaleborn/World/ReferenceCoast/Shoreline.bin").read_bytes()
    assert data[:4] == b"SBC1"
    width, = struct.unpack_from("<i", data, 4)
    assert width == 3072 and len(data) == 8 + width * width * 3
    owners = memoryview(data)[8 + width * width * 2:]
    # The region's persistent replacement terrain is installed at identity in UScalebornReferenceCoast.
    world_x = [point[0] + origin.x for point in POINTS]
    world_y = [point[1] + origin.y for point in POINTS]
    geometry = render_mesh(asset)
    vertices, faces = geometry
    # This heightfield is a single upper surface. Its rendered winding establishes the
    # facing convention of GeometryScript's RenderData read for the cobblestone triangles.
    signed_area = 0.
    for i, j, k in faces:
        a, b, c = vertices[i], vertices[j], vertices[k]
        signed_area += (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x)
    assert abs(signed_area) > 1.e9
    front_sign = 1 if signed_area > 0. else -1
    terrain = HeightMesh(*geometry, scope=(min(world_x) - 450., max(world_x) + 450.,
                                           min(world_y) - 450., max(world_y) + 450.), front_sign=front_sign)

    def ground(x, y):
        x, y = x + origin.x, y + origin.y
        u, v = floor(y / COAST_PIXEL_CM + 1427.5), floor(1572.5 - x / COAST_PIXEL_CM)
        assert 0 <= u < width and 0 <= v < width and owners[v * width + u] == 5, (x, y, u, v)
        z = terrain.top(x, y)
        assert z is not None and 1100. < z < 1280., (x, y, z)
        return z - origin.z

    return ground, front_sign


def material_provenance(material):
    assert material.get_path_name() == MATERIAL
    assert material.get_editor_property("parent").get_path_name() == MATERIAL_PARENT
    base = material.get_base_material()
    overrides = material.get_editor_property("base_property_overrides")
    blend = (overrides.get_editor_property("blend_mode") if overrides.get_editor_property("override_blend_mode")
             else base.get_editor_property("blend_mode"))
    double_sided = (overrides.get_editor_property("two_sided") if overrides.get_editor_property("override_two_sided")
                    else base.get_editor_property("two_sided"))
    editing = unreal.MaterialEditingLibrary
    displaced = editing.get_material_property_input_node(base, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    attributes = bool(base.get_editor_property("use_material_attributes"))
    assert blend == unreal.BlendMode.BLEND_OPAQUE and not displaced and not attributes
    tile = {axis: editing.get_material_instance_scalar_parameter_value(material, f"{axis} Tile") for axis in ("X", "Y")}
    assert tile == {"X": 1., "Y": 1.}
    return {"asset": MATERIAL, "base": MATERIAL_PARENT, "blend": str(blend), "two_sided": bool(double_sided), "uv_tile": tile}


def actor_state(actor):
    component = actor.static_mesh_component
    rotation = actor.get_actor_rotation()
    mesh = component.static_mesh
    return {"name": actor.get_name(), "label": actor.get_actor_label(), "position_cm": xyz(actor.get_actor_location()),
            "rotation_deg": [rotation.pitch, rotation.yaw, rotation.roll], "scale": xyz(actor.get_actor_scale3d()),
            "mesh": mesh.get_path_name(), "materials": [material.get_path_name() if material else None
                                                        for material in component.get_materials()],
            "collision": str(component.get_collision_enabled()), "tags": sorted(str(tag) for tag in actor.tags)}


def paving_at(actors, origin, expect_original):
    all_tiles = [actor for actor in actors if isinstance(actor, unreal.StaticMeshActor)
                 and TILE_LABEL.fullmatch(actor.get_actor_label()) and actor.actor_has_tag("ScalebornGeneratedLocation")
                 and actor.static_mesh_component.static_mesh and actor.static_mesh_component.static_mesh.get_path_name() == PAVING]
    by_name = {actor.get_name(): actor for actor in all_tiles}
    assert len(by_name) == len(all_tiles) == 80 and all(name in by_name for name in TILE_NAMES)
    chosen = [by_name[name] for name in TILE_NAMES]
    for actor, (_, _, center, yaw, _) in zip(chosen, recipe()):
        component = actor.static_mesh_component
        mesh = component.static_mesh
        bounds = mesh.get_bounding_box()
        at = component.get_world_transform().transform_location((bounds.min + bounds.max) * .5) - origin
        rotation, scale = actor.get_actor_rotation(), actor.get_actor_scale3d()
        size = bounds.max - bounds.min
        assert hypot(at.x - center[0], at.y - center[1]) < .4, (actor.get_name(), xyz(at), center)
        assert abs((radians(rotation.yaw) - yaw + pi) % tau - pi) < .004
        assert not actor.get_attach_parent_actor() and not component.is_collision_enabled()
        assert str(component.get_collision_profile_name()) == "NoCollision" and not actor.get_editor_property("hidden")
        materials = mesh.get_editor_property("static_materials")
        assert len(materials) == 1 and str(materials[0].get_editor_property("material_slot_name")) == "ground"
        assert component.get_material(0).get_path_name() == MATERIAL, component.get_material(0).get_path_name()
        assert abs(size.y * scale.y - WIDTH) < .05 and abs(size.z * scale.z - 22.) < .05
        if expect_original:
            assert abs(size.x * scale.x - ORIGINAL_LENGTH) < .05 and abs(at.z + 11. - ORIGINAL_TOP) < .05
            assert abs(rotation.pitch) + abs(rotation.roll) < .05
    return all_tiles, chosen


def terrain_plane(ground, center, yaw, spacing):
    # Symmetric samples cover the full usable width and both ends of the possible tile.
    each = [(u, v, ground(*xy_on_axis(center, yaw, u, v)))
            for u in (-ORIGINAL_LENGTH * .46, -spacing * .28, 0., spacing * .28, ORIGINAL_LENGTH * .46)
            for v in (-172., -86., 0., 86., 172.)]
    z = sum(item[2] for item in each) / len(each)
    along = sum(u * height for u, _, height in each) / sum(u * u for u, _, _ in each)
    across = sum(v * height for _, v, height in each) / sum(v * v for _, v, _ in each)
    error = max(abs(height - z - along * u - across * v) for u, v, height in each)
    assert max(abs(along), abs(across)) < .13 and error <= 9., (center, along, across, error)
    return z, along, across, error


def panel_pose(bounds, scale, center, yaw, plane, length, lift):
    height, along, across, _ = plane
    forward = unreal.Vector(cos(yaw), sin(yaw), along)
    across_axis = unreal.Vector(-sin(yaw), cos(yaw), across)
    rotation = unreal.MathLibrary.make_rot_from_xz(forward, forward.cross(across_axis))
    scale = unreal.Vector(length / (bounds.max.x - bounds.min.x), scale.y, scale.z)
    midpoint = (bounds.min + bounds.max) * .5
    scaled = unreal.Vector(midpoint.x * scale.x, midpoint.y * scale.y, midpoint.z * scale.z)
    position = unreal.Vector(*center, height + lift) - unreal.Transform(rotation=rotation).transform_location(scaled)
    return position, rotation, scale


def pose_transform(position, rotation, scale):
    transform = unreal.Transform(rotation=rotation)
    transform.translation = position
    transform.scale3d = scale
    return transform


def panel_surface(geometry, pose, front_sign):
    vertices, faces = geometry
    transform = pose_transform(*pose)
    vertices = [transform.transform_location(vertex) for vertex in vertices]
    return HeightMesh(vertices, faces, front_sign=front_sign)


def check_panels(ground, surfaces):
    details = []
    for (leg, segment, center, yaw, spacing), surface in zip(recipe(), surfaces):
        samples = []
        for along in (-.37 * spacing, 0., .37 * spacing):
            for across in (-150., -75., 0., 75., 150.):
                x, y = xy_on_axis(center, yaw, along, across)
                z = surface.top(x, y)
                floor_z = ground(x, y)
                samples.append({"along_cm": along, "across_cm": across, "xy_cm": [x, y], "terrain_cm": floor_z,
                                "stone_cm": z, "reveal_cm": None if z is None else z - floor_z})
        heights = [row["reveal_cm"] for row in samples if row["reveal_cm"] is not None]
        centerline = [row["reveal_cm"] for row in samples if row["across_cm"] == 0.]
        details.append({"leg": leg, "segment": segment, "samples": samples, "visible_points": sum(z > .4 for z in heights),
                        "all_center_visible": all(z is not None and z > .4 for z in centerline),
                        "maximum_reveal_cm": max(heights, default=0.)})
    return details


def check_junctions(ground, surfaces):
    rows = []
    step = 4.
    axes = recipe()
    for i, (left, right) in enumerate(zip(axes, axes[1:])):
        a, b = left[2], right[2]
        yaw = (left[3] + right[3]) * .5
        center = POINTS[1] if left[0] != right[0] else ((a[0] + b[0]) * .5, (a[1] + b[1]) * .5)
        lanes = []
        for across in (-140., -70., 0., 70., 140.):
            samples = []
            gap = max_gap = close = max_close = 0.
            step_up = 0.
            missing = buried = 0
            previous = None
            for index in range(-20, 21):
                x, y = xy_on_axis(center, yaw, index * step, across)
                z = ground(x, y)
                av, bv = surfaces[i].top(x, y), surfaces[i + 1].top(x, y)
                top = max((value for value in (av, bv) if value is not None), default=z)
                reveal = top - z
                gap = gap + step if reveal <= .4 else 0.
                missing += av is None and bv is None
                buried += reveal <= .4 and (av is not None or bv is not None)
                close = close + step if av is not None and bv is not None and min(av, bv) > z and abs(av - bv) < .35 else 0.
                max_gap, max_close = max(max_gap, gap), max(max_close, close)
                if previous is not None:
                    step_up = max(step_up, abs(max(0., reveal) - max(0., previous)))
                previous = reveal
                samples.append([index * step, z, av, bv])
            lanes.append({"across_cm": across, "largest_visible_gap_cm": max_gap, "largest_near_coplanar_run_cm": max_close,
                          "max_neighboring_reveal_change_cm": step_up,
                          "no_face_points": missing, "covered_by_terrain_or_near_grade_points": buried,
                          "both_meshes_present_sampled_cm": step * sum(a is not None and b is not None for _, _, a, b in samples),
                          "samples_along_terrain_left_right_cm": samples})
        rows.append({"after": TILE_NAMES[i], "before": TILE_NAMES[i + 1], "turn": left[0] != right[0], "lanes": lanes})
    return rows


def quality(panels, junctions):
    lanes = [lane for junction in junctions for lane in junction["lanes"]]
    center = [lane for lane in lanes if lane["across_cm"] == 0.]
    summary = {"minimum_panel_visible_samples": min(panel["visible_points"] for panel in panels),
               "all_panel_centers_visible": all(panel["all_center_visible"] for panel in panels),
               "max_panel_reveal_cm": max(panel["maximum_reveal_cm"] for panel in panels),
               "max_seam_reveal_cm": max(max((value - z for value in (a, b) if value is not None), default=0.)
                                        for lane in lanes for _, z, a, b in lane["samples_along_terrain_left_right_cm"]),
               "max_center_gap_cm": max(lane["largest_visible_gap_cm"] for lane in center),
               "max_interior_gap_cm": max(lane["largest_visible_gap_cm"] for lane in lanes),
               "max_near_coplanar_run_cm": max(lane["largest_near_coplanar_run_cm"] for lane in lanes),
               "max_neighboring_reveal_change_cm": max(lane["max_neighboring_reveal_change_cm"] for lane in lanes)}
    summary["qualified"] = (summary["minimum_panel_visible_samples"] >= 11 and summary["all_panel_centers_visible"]
                            and max(summary["max_panel_reveal_cm"], summary["max_seam_reveal_cm"]) <= 20.
                            and summary["max_center_gap_cm"] <= 8. and summary["max_interior_gap_cm"] <= 16.
                            and summary["max_near_coplanar_run_cm"] <= 12. and summary["max_neighboring_reveal_change_cm"] <= 12.)
    return summary
