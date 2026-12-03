"""Fit and measure solid timber beneath the original Fjordstead decking."""

from math import ceil, radians, cos, sin

import unreal


PLANKS = "/Game/Viking_Village/Meshes/ModularBuildings/ModularSet/"


def timber_infill(root, plan, spawn, original, mesh_queries, ground_mesh):
    """Return the rendered walk coverage and the spawned collisionless boards."""
    yaw = radians(plan["yaw_deg"])
    forward = unreal.Vector(cos(yaw), sin(yaw), 0)
    across = unreal.Vector(-sin(yaw), cos(yaw), 0)
    anchor = unreal.Vector(*plan["deck_root_cm"])
    deck_end = unreal.Vector(*plan["ramp"]["deck_join_cm"])
    shore = unreal.Vector(*plan["ramp"]["land_join_cm"])
    deck_start = unreal.Vector(anchor.x, anchor.y, deck_end.z) - forward * 1950
    lane_width = plan["ramp"]["width_cm"]
    source = []
    for name in ("SM_WoodPlank_01a", "SM_WoodPlank_02a"):
        asset = unreal.load_asset(PLANKS + name)
        assert asset, name
        vertices, faces = mesh_queries(asset)
        box = asset.get_bounding_box()
        mid, span = (box.min + box.max) * .5, box.max - box.min
        assert all(length > 1 for length in span.to_tuple()), name
        tallies = ground_mesh(vertices, faces)
        near_top = 0
        for along in (-.46, -.32, -.16, 0, .16, .32, .46):
            for cross in (-.46, -.32, -.16, 0, .16, .32, .46):
                z = tallies.top(mid.x + along * span.x, mid.y + cross * span.y)
                near_top += z is not None and box.max.z - z <= span.z * .4
        source.append((near_top, asset, vertices, faces, box, mid, span))
    score, asset, vertices, faces, box, mid, span = max(source, key=lambda candidate: candidate[0])
    assert score >= 42, [(item[1].get_name(), item[0]) for item in source]

    def append_surface(actor, local_vertices, local_faces, output):
        pose = actor.get_actor_transform()
        start_index = len(output[0])
        output[0].extend(pose.transform_location(point) for point in local_vertices)
        output[1].extend(tuple(start_index + index for index in face) for face in local_faces)

    existing = ([], [])
    geometry = {}
    for actor in original:
        mesh = actor.static_mesh_component.static_mesh
        key = mesh.get_path_name()
        if key not in geometry:
            geometry[key] = mesh_queries(mesh)
        append_surface(actor, *geometry[key], existing)
    original_surface = ground_mesh(*existing)
    added = ([], [])
    actors = []
    samples = []
    for first, last in ((deck_start, deck_end), (deck_end, shore)):
        travel = last - first
        length = travel.length()
        pitch = unreal.MathLibrary.make_rot_from_x(travel)
        slab = unreal.Transform(rotation=pitch)
        normal = slab.transform_location(unreal.Vector(0, 0, 1))
        plank_rotation = (unreal.MathLibrary.compose_rotators(unreal.Rotator(yaw=90), pitch)
                          if span.x > span.y else pitch)
        basis = unreal.Transform(rotation=plank_rotation)
        count = ceil(length / 50)
        width = length / count + 1.0
        x, y = (lane_width + 2.0, width) if span.x > span.y else (width, lane_width + 2.0)
        scale = unreal.Vector(x / span.x, y / span.y, 7.0 / span.z)
        offset = basis.transform_location(unreal.Vector(mid.x * scale.x, mid.y * scale.y, box.max.z * scale.z))
        for index in range(count):
            on_surface = first + travel * ((index + .5) / count)
            depth = 1.4 + .24 * (index % 2)
            board = spawn(root, asset, on_surface - offset - normal * depth, plank_rotation, scale)
            append_surface(board, vertices, faces, added)
            actors.append(board)
        lines = ceil(length / 4)
        for line in range(lines + 1):
            midline = first + travel * (line / lines)
            for lateral in (-160, -112, -56, 0, 56, 112, 160):
                samples.append(midline + across * lateral)

    new_surface = ground_mesh(*added)
    old_count, new_count = 0, 0
    misses = []
    for point in samples:
        old_height, added_height = original_surface.top(point.x, point.y), new_surface.top(point.x, point.y)
        heights = [height for height in (old_height, added_height) if height is not None]
        old_count += old_height is not None and point.z - old_height <= 6
        closed = bool(heights) and point.z - max(heights) <= 6
        new_count += closed
        if not closed and len(misses) < 12:
            misses.append({"xyz": list(point.to_tuple()), "original_top_cm": old_height, "infill_top_cm": added_height})
    materials = [slot.material_interface.get_path_name() for slot in asset.get_editor_property("static_materials")]
    return {"asset": asset.get_path_name(), "materials": materials, "full_plank_samples": score,
            "infill_actors": len(actors), "samples": len(samples), "original_covered": old_count,
            "infilled_covered": new_count, "uncovered_examples": misses}, actors
