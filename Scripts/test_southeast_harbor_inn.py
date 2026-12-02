"""Play the Harbor Inn approach and rest before and after a native region reload."""

import ast
import json
from math import atan2, degrees, hypot
import os
from pathlib import Path
import re
from time import monotonic
import traceback

import unreal


SCRIPTS = Path(__file__).resolve().parent
PROFILE = Path(os.environ["SCALEBORN_INN_REPLAY_PROFILE"]).resolve()
SAVED = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())).resolve()
RUN_ID = os.environ["SCALEBORN_INN_REPLAY_ID"]
SLOT = f"HarborInnReplay_{RUN_ID}"
OUTPUT = SAVED / "PlanVerification" / f"{SLOT}.json"
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
REGION = "SoutheastCoast"
ROOT_TAG = "Assembly.Southeast.Inn"
MARKERS = {
    "door": "ScalebornSoutheastInnDoorMarker",
    "room": "ScalebornSoutheastInnMarker",
    "hearth": "ScalebornSoutheastHearth",
    "floor": "ScalebornSoutheastInnFloor",
}
TREAD_TAG = "ScalebornArchitectureApproach"
FOOTING_TAG = "ScalebornArchitectureFooting"
REST_CLIP = "Fab/Camp/RestByFire"
ALLOWED_FLOOR_ROLES = {"reference_terrain", "inn_floor", "tread", "footing"}
RESULT = {"passed": False, "finished": False, "stage": "startup", "epochs": []}

# Reuse the existing editor tick helpers without registering that script's test.
helper_path = SCRIPTS / "test_rider_animation_catalog.py"
helper_defs = [node for node in ast.parse(helper_path.read_text(encoding="utf-8-sig")).body
               if isinstance(node, ast.FunctionDef) and node.name in {"frames", "until"}]
assert {node.name for node in helper_defs} == {"frames", "until"}
exec(compile(ast.Module(helper_defs, type_ignores=[]), str(helper_path), "exec"))


def checkpoint(stage=None):
    if stage:
        RESULT["stage"] = stage
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    temp = OUTPUT.with_suffix(".tmp")
    temp.write_text(json.dumps(RESULT, indent=2), encoding="utf-8")
    temp.replace(OUTPUT)


def xyz(vector):
    return [vector.x, vector.y, vector.z]


def rotation_row(rotation):
    return [rotation.pitch, rotation.yaw, rotation.roll]


def tagged(world, tag):
    return unreal.GameplayStatics.get_all_actors_with_tag(world, tag)


def assert_empty_slots():
    for suffix in ("", "_Previous"):
        assert not unreal.GameplayStatics.does_save_game_exist(f"ScalebornInventoryPIE_{SLOT}{suffix}", 0)


def validate_isolation():
    assert PROFILE.parent == Path(os.environ["TEMP"]).resolve() and SAVED == PROFILE / "Saved"
    assert re.fullmatch(r"Scaleborn(?:HarborInnReplay|SoutheastPierReload)-[a-f0-9]{8}", PROFILE.name)
    assert re.fullmatch(r"[a-f0-9]{8}", RUN_ID) and not OUTPUT.exists()
    cmd = unreal.SystemLibrary.get_command_line()
    assert f"-ScalebornFixtureSlot={SLOT}" in cmd and "]:bAutoStart=False" in cmd
    assert_empty_slots()


def floor_hit(hit, roles):
    row = hit.to_tuple() if hit else None
    if not row or not row[0] or not row[9] or not row[10]:
        return None
    actor, component = row[9], row[10]
    return {"role": roles.get(component, "reference_terrain" if actor.actor_has_tag("ScalebornReferenceTerrain")
                              and actor.actor_has_tag("MedievalKingdom") else "other"),
            "actor": actor.get_path_name(), "component": component.get_path_name(),
            "point_cm": xyz(row[5]), "normal_z": row[7].z, "initial_overlap": bool(row[1])}


def query_floor(world, point, rider, roles):
    trace = unreal.SystemLibrary.line_trace_single_for_objects(
        world, point + unreal.Vector(0., 0., 1800.), point - unreal.Vector(0., 0., 1500.),
        [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], True, [rider], unreal.DrawDebugTrace.NONE, False)
    return floor_hit(trace, roles)


def member_pose(actor):
    root = actor.root_component
    return {"name": actor.get_name(), "label": actor.get_actor_label(),
            "relative_location_cm": xyz(root.get_editor_property("relative_location")),
            "relative_rotation_deg": rotation_row(root.get_editor_property("relative_rotation")),
            "relative_scale": xyz(root.get_editor_property("relative_scale3d"))}


def generated_support(component, roles):
    mesh = component.static_mesh
    assert mesh and component.is_collision_enabled()
    response = component.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)
    assert response == type(response).ECR_BLOCK
    bounds = mesh.get_bounding_box()
    transform = component.get_world_transform()
    center = transform.transform_location((bounds.max + bounds.min) * .5)
    top = max(transform.transform_location(unreal.Vector(x, y, z)).z for x in (bounds.min.x, bounds.max.x)
              for y in (bounds.min.y, bounds.max.y) for z in (bounds.min.z, bounds.max.z))
    return {"role": roles[component], "mesh": mesh.get_path_name(), "center_cm": xyz(center), "top_cm": top,
            "rotation_deg": rotation_row(component.get_world_rotation()), "scale": xyz(component.get_world_scale())}


def capture_assembly(world, rider):
    house, = tagged(world, ROOT_TAG)
    assert house.actor_has_tag("ScalebornLandAssembly")
    children = house.get_attached_actors()
    assert len(children) == 23 and all(actor.get_attach_parent_actor() == house for actor in children)
    markers = {}
    for role, tag in MARKERS.items():
        actor, = tagged(world, tag)
        assert actor in children, role
        markers[role] = actor
    floor_component = markers["floor"].static_mesh_component
    roles = {floor_component: "inn_floor"}
    generated = {}
    for component in house.get_components_by_class(unreal.StaticMeshComponent):
        if component.component_has_tag(TREAD_TAG):
            generated[component] = "tread"
        if component.component_has_tag(FOOTING_TAG):
            generated[component] = "footing"
    roles.update(generated)
    supports = sorted((generated_support(component, roles) for component in generated),
                      key=lambda row: (row["role"], row["top_cm"]))
    footing = [row for row in supports if row["role"] == "footing"]
    treads = [row for row in supports if row["role"] == "tread"]
    assert len(footing) == 1 and 1 <= len(treads) <= 5

    door = markers["door"]
    inward = door.get_actor_forward_vector()
    across = door.get_actor_right_vector()
    room_floor = query_floor(world, markers["room"].get_actor_location(), rider, roles)
    stair_entry = query_floor(world, unreal.Vector(*treads[0]["center_cm"]) - inward * 29., rider, roles)
    assert room_floor and room_floor["role"] == "inn_floor"
    assert stair_entry and stair_entry["role"] == "reference_terrain" and stair_entry["normal_z"] >= .73
    heights = [stair_entry["point_cm"][2], *(row["top_cm"] for row in treads), room_floor["point_cm"][2]]
    risers = [after - before for before, after in zip(heights, heights[1:])]
    assert all(7.95 <= rise <= 22.05 for rise in risers), risers
    for tread in treads:
        center = unreal.Vector(*tread["center_cm"])
        width_hits = [query_floor(world, center + across * offset, rider, roles) for offset in (-60., 0., 60.)]
        assert all(hit and hit["role"] == "tread" and abs(hit["point_cm"][2] - tread["top_cm"]) < .05
                   for hit in width_hits), width_hits

    return markers, roles, {"root_actor": house.get_path_name(), "root_location_cm": xyz(house.get_actor_location()),
                            "members": sorted((member_pose(actor) for actor in children), key=lambda row: row["name"]),
                            "generated_supports": supports, "risers_cm": risers, "room_floor": room_floor,
                            "stair_entry": stair_entry, "tread_count": len(treads)}


def assembly_signature(assembly):
    return tuple(assembly[key] for key in ("root_location_cm", "members", "generated_supports", "risers_cm")) + (
        assembly["room_floor"]["point_cm"], assembly["stair_entry"]["point_cm"])


def walk_leg(world, player, rider, movement, target, roles):
    samples = []
    deadline = monotonic() + 12.
    player.simulate_key("W", True)
    try:
        while monotonic() < deadline:
            at = rider.get_actor_location()
            delta = target - at
            floor = floor_hit(movement.get_editor_property("current_floor").get_editor_property("hit_result"), roles)
            grounded = movement.is_moving_on_ground()
            samples.append({"world_s": unreal.GameplayStatics.get_time_seconds(world), "position_cm": xyz(at),
                            "grounded": grounded, "floor": floor})
            if not grounded or not floor or floor["role"] not in ALLOWED_FLOOR_ROLES:
                return {"result": "grounded_route_interrupted", "samples": samples}
            if hypot(delta.x, delta.y) <= 30.:
                return {"result": "reached", "samples": samples}
            player.set_control_rotation(unreal.Rotator(yaw=degrees(atan2(delta.y, delta.x))))
            yield from frames(1)
        return {"result": "walk_timeout", "samples": samples}
    finally:
        player.simulate_key("W", False)
        movement.stop_movement_immediately()


def wait_for_rest(world, player, movement, animation, epoch, world_start):
    asset = unreal.load_asset("/Game/Scaleborn/Rider/Fab/Camp/AS_ByTheFire")
    assert asset
    expected = asset.get_play_length()
    epoch["rest_animation_length_s"] = expected
    deadline = monotonic() + 120.
    saw_rest = False
    while True:
        elapsed = unreal.GameplayStatics.get_time_seconds(world) - world_start
        clip = str(animation.get_active_rider_animation())
        locked = player.is_move_input_ignored()
        saw_rest |= locked and clip == REST_CLIP
        if saw_rest and not locked:
            assert movement.is_moving_on_ground()
            epoch["rest_unlocked_world_s"] = elapsed
            return
        assert monotonic() <= deadline and elapsed <= expected + 4., (elapsed, clip, locked)
        yield from frames(1)


def replay(world, regions, player, rider, movement, name, will_depart):
    epoch = {"name": name, "legs": {}}
    RESULT["epochs"].append(epoch)
    origin = regions.get_region_center(REGION)
    seaward = origin + unreal.Vector(0., 65000., 5500.)
    movement.stop_movement_immediately()
    movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
    assert rider.set_actor_location(seaward, False, True)
    checkpoint(f"{name}_stream_requested")
    yield from until(lambda: regions.is_region_visible(REGION),
                     lambda: f"{name}: {regions.get_streaming_status(REGION)} at {rider.get_actor_location()}", 180.)
    visible_at = unreal.GameplayStatics.get_time_seconds(world)
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) > visible_at + 1.,
                     "Southeast PrepareLevel did not settle", 25.)
    markers, roles, assembly = capture_assembly(world, rider)
    epoch.update(assembly=assembly, stream_status=regions.get_streaming_status(REGION))
    checkpoint(f"{name}_assembly_measured")

    door_actor = markers["door"]
    door = door_actor.get_actor_location()
    forward = door_actor.get_actor_forward_vector()
    room, hearth = (markers[role].get_actor_location() for role in ("room", "hearth"))
    approach = query_floor(world, door - forward * 275., rider, roles)
    assert approach and approach["role"] == "reference_terrain" and approach["normal_z"] >= .7
    half_height = rider.capsule_component.get_scaled_capsule_half_height()
    facing = unreal.Rotator(yaw=degrees(atan2(forward.y, forward.x)))
    assert rider.teleport(unreal.Vector(*approach["point_cm"]) + unreal.Vector(0., 0., half_height + 12.), facing)
    player.set_control_rotation(facing)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield from until(movement.is_moving_on_ground, "Could not ground at the actual outdoor approach", 12.)

    stats = player.get_fab_gameplay()
    before = stats.get_health()
    rider.set_editor_property("can_be_damaged", True)
    try:
        damage = unreal.GameplayStatics.apply_damage(rider, 45., None, None, None)
    finally:
        rider.set_editor_property("can_be_damaged", False)
    damaged = stats.get_health()
    assert damage > 0. and damaged < before
    yield from until(player.can_load_progress, "Scarlett did not settle after the isolated damage", 10.)

    direction = hearth - room
    rest_in_range = hearth - direction * (95. / hypot(direction.x, direction.y))
    for label, target in (("through_door", door + forward * 150.), ("common_room", room), ("hearth_range", rest_in_range)):
        leg = yield from walk_leg(world, player, rider, movement, target, roles)
        epoch["legs"][label] = leg
        checkpoint(f"{name}_{label}")
        assert leg["result"] == "reached", (label, leg["result"])
    observed = {sample["floor"]["role"] for leg in epoch["legs"].values() for sample in leg["samples"]}
    assert {"reference_terrain", "inn_floor"} <= observed
    assert epoch["legs"]["hearth_range"]["samples"][-1]["floor"]["role"] == "inn_floor"
    to_hearth = hearth - rider.get_actor_location()
    player.set_control_rotation(unreal.Rotator(yaw=degrees(atan2(to_hearth.y, to_hearth.x))))
    yield from until(lambda: "Rest by the hearth" in player.get_traversal_prompt(), "Missing native hearth prompt", 5.)
    epoch.update(prompt=str(player.get_traversal_prompt()), damaged_health=damaged, native_damage=damage)
    assert movement.is_moving_on_ground()
    world_start = unreal.GameplayStatics.get_time_seconds(world)
    player.simulate_key("E", True)
    try:
        yield from frames(2)
    finally:
        player.simulate_key("E", False)
    yield from until(lambda: stats.get_health() >= stats.get_max_health(), "E did not restore health at the hearth", 8.)
    epoch["restored_health"] = stats.get_health()
    checkpoint(f"{name}_hearth_healed")
    if will_depart:
        animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
        assert animation
        yield from wait_for_rest(world, player, movement, animation, epoch, world_start)
    return assembly


def run():
    RESULT.update(profile=str(PROFILE), fixture_slot=SLOT)
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "Pirate Beach PIE did not start", 105.)
    world = EDITOR.get_game_world()
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No local controller", 45.)
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player.get_controlled_pawn() and unreal.GameplayStatics.get_time_seconds(world) > 1.25,
                     "Scarlett did not settle", 65.)
    rider = player.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    home = rider.get_actor_location()
    first = yield from replay(world, regions, player, rider, movement, "initial", True)

    movement.stop_movement_immediately()
    movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
    assert rider.set_actor_location(home + unreal.Vector(0., 0., 400.), False, True)
    yield from until(lambda: str(regions.get_streaming_status(REGION)) == "out of range"
                     and not regions.is_region_visible(REGION) and not tagged(world, ROOT_TAG)
                     and all(not tagged(world, tag) for tag in (*MARKERS.values(), "ScalebornSoutheastTerrain")),
                     "Native Southeast actors did not unload", 85.)
    RESULT["region_unloaded"] = True
    checkpoint("native_region_unloaded")
    removed_at = unreal.GameplayStatics.get_time_seconds(world)
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= removed_at + .75,
                     "No stream poll interval after unload", 10.)
    second = yield from replay(world, regions, player, rider, movement, "reloaded", False)
    assert first["root_actor"] != second["root_actor"]
    assert assembly_signature(first) == assembly_signature(second), "Inn relative transforms or supports changed on reload"
    assert_empty_slots()
    RESULT.update(passed=True, distinct_stream_instance=True, same_members_and_supports=True)
    checkpoint("verified_inn_after_reload")


def step(_delta):
    try:
        next(SEQUENCE)
        return
    except StopIteration:
        pass
    except Exception:
        RESULT["error"] = traceback.format_exc()
    RESULT["finished"] = True
    checkpoint()
    unreal.log("SCALEBORN HARBOR INN REPLAY " + ("PASS" if RESULT["passed"] else "FAIL"))
    unreal.unregister_slate_post_tick_callback(HANDLE)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


validate_isolation()
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
SEQUENCE = run()
HANDLE = unreal.register_slate_post_tick_callback(step)
