"""Place the measured Fjordstead pier and its approach in the current level."""

from math import atan2, cos, degrees, hypot, radians, sin

import unreal


BED_ASSET = "/Game/Scaleborn/World/ReferenceCoast/SM_FjordsteadNearshoreBed"
WOOD_MESH_NAME = "SM_WoodPlatformFloor_01a"
DECK_COLLISION_TAG = "ScalebornNortheastPier"


def attach_to_pier(root, actor):
    keep = unreal.AttachmentRule.KEEP_WORLD
    assert actor.attach_to_actor(root, "", keep, keep, keep, False)
    return actor


def pier_axes(plan):
    yaw = radians(plan["yaw_deg"])
    return unreal.Vector(cos(yaw), sin(yaw), 0), unreal.Vector(-sin(yaw), cos(yaw), 0)


def moor_boats(root, actors, moorings):
    placed = []
    for row in moorings["boats"]:
        boat = actors[row["actor"]]
        assert boat.get_attach_parent_actor() is None
        component = boat.static_mesh_component
        assert component.static_mesh.get_path_name() == row["mesh"]
        assert [component.get_material(i).get_path_name() for i in range(component.get_num_materials())] == row["materials"]
        assert (boat.get_actor_scale3d() - unreal.Vector(*row["scale"])).length() < .001
        component.set_mobility(unreal.ComponentMobility.MOVABLE)
        assert boat.set_actor_location_and_rotation(unreal.Vector(*row["world_cm"]),
                                                    unreal.Rotator(yaw=row["yaw_deg"]), False, True)
        attach_to_pier(root, boat)
        center, extent = boat.get_actor_bounds(False)
        assert abs(center.z - extent.z - row["keel_cm"]) < .06
        placed.append(boat)
    assert len(placed) == 2
    return placed


def nearshore_volume(plan):
    """Bound water gameplay to the authored shore and the boat approaches."""
    forward, _ = pier_axes(plan)
    root = unreal.Vector(*plan["deck_root_cm"])
    center = unreal.Vector(root.x, root.y, -1200) - forward * 1225
    return center, unreal.Rotator(yaw=plan["yaw_deg"]), unreal.Vector(2075, 1400, 1400)


def ramp_axes(plan):
    start = unreal.Vector(*plan["ramp"]["deck_join_cm"])
    end = unreal.Vector(*plan["ramp"]["land_join_cm"])
    return start, end, pier_axes(plan)[1]


def configure_nearshore_water(pool, extent, tag, properties):
    pool.tags = [tag, "ScalebornWaterOffset=22"]
    for key, value in properties.items():
        pool.set_editor_property(key, value)
    component = pool.root_component
    component.set_box_extent(extent, True)
    assert pool.get_editor_property("water_volume")
    assert (component.get_unscaled_box_extent() - extent).length() < .01
    return {"actor": pool.get_path_name(), "center_cm": list(pool.get_actor_location().to_tuple()),
            "extent_cm": list(extent.to_tuple()), "properties": properties, "surface_cm": 178}


def place_waterfront(root, original, plan, spawn):
    """Move the original modules together, fit the piles and add the ramp and bed."""
    assert len(original) == 28
    deck = [actor for actor in original.values() if actor.actor_has_tag(DECK_COLLISION_TAG)]
    assert len(deck) == 7 and all(actor.static_mesh_component.is_collision_enabled() for actor in deck)
    assert all(actor.get_actor_rotation().pitch == 0 and actor.get_actor_rotation().roll == 0 for actor in deck)
    root.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    for actor in original.values():
        actor.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    assert root.set_actor_location_and_rotation(unreal.Vector(*plan["deck_root_cm"]),
                                                unreal.Rotator(yaw=plan["yaw_deg"]), False, True)
    bed_asset = unreal.load_asset(BED_ASSET)
    assert bed_asset and bed_asset.get_num_triangles(0) == 160
    bed = spawn(bed_asset, unreal.Vector(*plan["bed_origin_cm"]), unreal.Rotator(),
                unreal.Vector(1, 1, 1), "BlockAll", "bed")

    resized = []
    for pile in plan["piles"]:
        actor = original[pile["actor"].rsplit(".", 1)[-1]]
        assert actor.static_mesh_component.static_mesh.get_path_name() == pile["mesh"]
        pose = actor.get_actor_scale3d()
        actor.set_actor_scale3d(unreal.Vector(pose.x, pose.y, pose.z * pile["height_cm"] / pile["source_height_cm"]))
        center, extent = actor.get_actor_bounds(False)
        correction = pile["top_cm"] - center.z - extent.z
        assert actor.set_actor_location(actor.get_actor_location() + unreal.Vector(0, 0, correction), False, True)
        center, extent = actor.get_actor_bounds(False)
        assert hypot(center.x - pile["center_xy_cm"][0], center.y - pile["center_xy_cm"][1]) < .15
        assert abs(center.z - extent.z - pile["bottom_cm"]) < .15
        resized.append({"actor": actor.get_path_name(), "top_cm": center.z + extent.z, "bottom_cm": center.z - extent.z})

    ramp = plan["ramp"]
    end = unreal.Vector(*ramp["land_join_cm"])
    start = unreal.Vector(*ramp["deck_join_cm"])
    angle = unreal.Rotator(pitch=-degrees(atan2(start.z - end.z, ramp["span_cm"])), yaw=plan["yaw_deg"])
    basis = unreal.Transform(rotation=angle)
    along = basis.transform_location(unreal.Vector(1, 0, 0))
    across = basis.transform_location(unreal.Vector(0, 1, 0))
    normal = basis.transform_location(unreal.Vector(0, 0, 1))
    length = (end - start).length()
    assert (start + along * length - end).length() < .05
    visible_deck = [actor for actor in original.values()
                    if actor.static_mesh_component.static_mesh.get_name() == WOOD_MESH_NAME]
    assert len(visible_deck) == 7
    wood = visible_deck[0].static_mesh_component.static_mesh
    assert all(actor.static_mesh_component.static_mesh == wood for actor in visible_deck)
    box = wood.get_bounding_box()
    center, size = (box.min + box.max) * .5, box.max - box.min
    scale = unreal.Vector((length * .5 + 1) / size.x, ramp["width_cm"] / size.y, 42 / size.z)
    offset = along * (center.x * scale.x) + across * (center.y * scale.y) + normal * (box.max.z * scale.z)
    ramp_boards = [attach_to_pier(root, spawn(
        wood, start + (end - start) * fraction - offset, angle, scale, "NoCollision", "ramp_board"))
        for fraction in (.25, .75)]
    cube = unreal.load_asset("/Engine/BasicShapes/Cube")
    ramp_floor = spawn(cube, (start + end) * .5 - normal * 20, angle,
                       unreal.Vector(length / 100, ramp["width_cm"] / 100, .4), "BlockAll", "ramp_floor")
    ramp_floor.set_actor_hidden_in_game(True)
    attach_to_pier(root, ramp_floor)
    return bed, deck, ramp_floor, ramp_boards, visible_deck, resized, (start, end, across)
