"""Test Northeast Reach streaming, on-foot travel, and both authored dungeons in PIE."""
import json
import math
import os
from pathlib import Path
import runpy
from time import monotonic
import traceback

import unreal


project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
layout = runpy.run_path(str(project / "Scripts/setup_northeast_reach.py"))
region_name = "NortheastReach"
fly_from_beach = os.getenv("SCALEBORN_TEST_NORTHEAST_FLIGHT") == "1"
capture_views = os.getenv("SCALEBORN_CAPTURE_NORTHEAST") == "1"
report_name = "northeast_reach_flight_playtest.json" if fly_from_beach else "northeast_reach_playtest.json"
results = {}


def until(condition, detail, timeout=30):
    deadline = monotonic() + timeout
    while not condition():
        if monotonic() > deadline:
            raise AssertionError(detail() if callable(detail) else detail)
        yield


def frames(count):
    for _ in range(count):
        yield


def record(name, check):
    try:
        results[name] = {"passed": True, **(yield from check)}
    except Exception:
        results[name] = {"passed": False, "error": traceback.format_exc()}
    unreal.log(f"NORTHEAST_REACH_TEST {name} {json.dumps(results[name])}")


def run():
    assert level_editor.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    level_editor.editor_request_begin_play()
    yield from until(editor.get_game_world, "Pirate Beach PIE did not open", 120)
    world = editor.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: pc and pc.get_controlled_pawn(), "Scarlett did not spawn")
    rider = pc.get_controlled_pawn()
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    rider.set_editor_property("can_be_damaged", False)
    region, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    initial = rider.get_actor_location()
    capsule = rider.capsule_component.get_scaled_capsule_half_height()

    def tagged(tag):
        return unreal.GameplayStatics.get_all_actors_with_tag(world, tag)

    def field(suffix):
        return tagged(f"ScalebornNortheast{suffix}")

    def look(direction):
        pc.set_control_rotation(unreal.Rotator(yaw=math.degrees(math.atan2(direction.y, direction.x))))

    def capture(name):
        if capture_views:
            folder = project / "Saved/Review/NortheastReach"
            folder.mkdir(parents=True, exist_ok=True)
            path = (folder / f"{name}.png").as_posix()
            unreal.SystemLibrary.execute_console_command(world, f'HighResShot 1280x720 filename="{path}"', pc)
            yield from frames(12)

    def move_to(point):
        movement.stop_movement_immediately()
        assert rider.set_actor_location(point, False, True), point

    def approach(point, facing):
        move_to(point + unreal.Vector(0, 0, capsule + 9))
        look(facing)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, lambda: f"No walkable floor at {point}")

    def walk_to(point, tolerance=110, sprint=False):
        pc.simulate_key("W", True)
        if sprint:
            pc.simulate_key("LeftShift", True)
        try:
            deadline = monotonic() + 30
            while True:
                delta = point - rider.get_actor_location()
                if math.hypot(delta.x, delta.y) <= tolerance:
                    break
                assert monotonic() < deadline, f"Blocked walking to {point} from {rider.get_actor_location()}"
                look(delta)
                yield
        finally:
            if sprint:
                pc.simulate_key("LeftShift", False)
            pc.simulate_key("W", False)
            movement.stop_movement_immediately()

    def tap(key):
        pc.simulate_key(key, True)
        try:
            yield from frames(3)
        finally:
            pc.simulate_key(key, False)
        yield from frames(3)

    def rest_at_hearth(hearth, label):
        stats = pc.get_fab_gameplay()
        rider.set_editor_property("can_be_damaged", True)
        try:
            unreal.GameplayStatics.apply_damage(rider, 12, None, None, None)
        finally:
            rider.set_editor_property("can_be_damaged", False)
        assert stats.get_health() < stats.get_max_health(), f"Could not set up {label} resupply check"
        look(hearth.get_actor_location() - rider.get_actor_location())
        yield from until(lambda: "Rest by the hearth" in pc.get_traversal_prompt(), f"{label} hearth prompt did not return")
        yield from tap("E")
        yield from until(lambda: stats.get_health() == stats.get_max_health(), f"{label} hearth did not restore health")

    def trace(start, end, ignore=()):
        hit = unreal.SystemLibrary.line_trace_single(
            world, start, end, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [rider, *ignore],
            unreal.DrawDebugTrace.NONE, True)
        return hit.to_tuple() if hit else None

    def fly_to_harbor():
        dragon, = tagged("ScalebornDragon")
        dragon_move = dragon.get_component_by_class(unreal.CharacterMovementComponent)
        yield from until(dragon_move.is_moving_on_ground, "The dragon did not settle at Pirate Beach", 60)
        # Start beside the dragon, clear of the crate interaction on the path from the spawn.
        dragon_at = dragon.get_actor_location()
        for dx, dy in ((460, -420), (440, 430), (-520, -390)):
            side = dragon_at + unreal.Vector(dx, dy, 0)
            ground = trace(side + unreal.Vector(0, 0, 350), side - unreal.Vector(0, 0, 600), (dragon,))
            if ground and ground[7].z > .76 and ground[4].z > 150:
                yield from approach(ground[4], dragon_at - ground[4])
                yield from frames(9)
                if "Carry crate" not in pc.get_traversal_prompt():
                    break
        else:
            raise AssertionError("No boarding spot clear of Pirate Beach's crate interaction")
        yield from tap("E")
        yield from until(pc.is_controlling_dragon, lambda: f"Scarlett could not mount at Pirate Beach. "
                         f"Rider {rider.get_actor_location()}, dragon {dragon.get_actor_location()}, "
                         f"dragon mode {dragon_move.movement_mode}, prompt {pc.get_traversal_prompt()}", 105)
        unreal.log("NORTHEAST_REACH_TEST mounted at Pirate Beach")
        yield from frames(75)
        x, y = layout["LANDING"]
        target = unreal.Vector(248000 + x, 233000 + y, 4750)
        look(target - dragon.get_actor_location())
        pc.simulate_key("SpaceBar", True)
        try:
            yield from until(lambda: dragon_move.is_flying() and dragon.get_actor_location().z >= target.z,
                             "Dragon failed to climb from Pirate Beach", 60)
        finally:
            pc.simulate_key("SpaceBar", False)
        unreal.log(f"NORTHEAST_REACH_TEST climbed at {dragon.get_actor_location()}")
        pc.simulate_key("W", True)
        pc.simulate_key("LeftShift", True)
        braking = False
        try:
            deadline = monotonic() + 260
            while True:
                delta = target - dragon.get_actor_location()
                distance = math.hypot(delta.x, delta.y)
                if distance < 350:
                    break
                assert dragon_move.is_flying() and monotonic() < deadline, (
                    f"Dragon did not reach the harbor from Pirate Beach. Left {delta}, mode {dragon_move.movement_mode}"
                )
                if not braking and distance < 11500:
                    pc.simulate_key("LeftShift", False)
                    pc.simulate_key("Tab", True)
                    braking = True
                look(delta)
                yield
        finally:
            pc.simulate_key("LeftShift", False)
            pc.simulate_key("Tab", False)
            pc.simulate_key("W", False)
        pc.simulate_key("Tab", True)
        try:
            yield from until(lambda: region.is_region_visible(region_name), "Northeast Reach never streamed in flight")
            yield from until(lambda: dragon.get_velocity().length() < 125, "Dragon failed to slow over the landing")
            pc.set_control_rotation(unreal.Rotator(pitch=-10, yaw=45))
            yield from capture("approach")
            pc.simulate_key("LeftControl", True)
            try:
                yield from until(dragon_move.is_moving_on_ground, lambda: f"No dragon touchdown at {dragon.get_actor_location()}")
            finally:
                pc.simulate_key("LeftControl", False)
        finally:
            pc.simulate_key("Tab", False)
        touchdown = dragon.get_actor_location()
        vx, vy = layout["VILLAGE"]
        assert math.hypot(touchdown.x - 248000 - vx, touchdown.y - 233000 - vy) < 7500, touchdown
        floor = trace(touchdown + unreal.Vector(0, 0, 80), touchdown - unreal.Vector(0, 0, 1200), (dragon,))
        assert floor and floor[9] in field("Terrain"), f"Dragon did not touch down on the fjord terrain at {touchdown}"
        yield from frames(60)
        yield from tap("E")
        yield from until(lambda: not pc.is_controlling_dragon() and movement.is_moving_on_ground(),
                         lambda: f"Scarlett could not dismount onto the harbor at {touchdown}", 80)
        return {"mounted_and_took_off": True, "streamed_in_flight": True, "landed_and_dismounted": True,
                "touchdown": touchdown.to_tuple()}

    assert not region.is_region_visible(region_name)
    if fly_from_beach:
        yield from record("dragon_approach", fly_to_harbor())
        assert results["dragon_approach"]["passed"]
    else:
        movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
        move_to(unreal.Vector(165000, 155000, 8200))
    yield from until(lambda: region.is_region_visible(region_name), lambda: region.get_streaming_status(region_name), 210)
    terrain, = field("Terrain")
    origin = terrain.get_actor_location()
    assert origin.to_tuple() == (248000.0, 233000.0, 0.0), origin

    def outdoor():
        site_names = [key for key, *_ in layout["LANDMARKS"]]
        guards = [a for a in tagged("ScalebornLocationGuard") if isinstance(a, unreal.ScalebornBeachSentry)]
        points = {key: field(key + "Marker")[0].get_actor_location() for key in site_names}
        assert points["Keep"].z - points["Landing"].z > 1800
        faults = []

        def inspect(point):
            hit = trace(point + unreal.Vector(0, 0, 190), point - unreal.Vector(0, 0, 550), guards)
            if not hit or not hit[0] or hit[7].z < .72 or abs(hit[4].z - point.z) > 72:
                actor = hit[9].get_name() if hit and hit[9] else "no hit"
                faults.append(f"{point}: {actor}, {hit[4] if hit else 'no floor'}")

        for point in points.values():
            inspect(point)
        samples = 0
        for ((ax, ay), az), ((bx, by), bz) in layout["ROAD_LEGS"]:
            count = math.ceil(math.hypot(bx - ax, by - ay) / 400)
            for i in range(count):
                t = (i + .5) / count
                inspect(origin + unreal.Vector(ax + (bx - ax) * t, ay + (by - ay) * t, az + (bz - az) * t))
                samples += 1
        assert not faults, "\n".join(faults[:15])
        for tag, expected in (("Cemetery", [145]), ("Temple", [90, 160]), ("Keep", [90, 145, 160])):
            yield from until(lambda: sorted(a.get_health() for a in field(tag + "Guard")) == expected,
                             f"{tag} enemies did not initialize their combat roles")
        first_road = layout["ROAD_ROUTES"][0][:3]
        pier_end = origin + unreal.Vector(*layout["PIER"])
        pier_hit = trace(pier_end + unreal.Vector(0, 0, 180), pier_end - unreal.Vector(0, 0, 90))
        assert pier_hit and pier_hit[9] in field("Pier"), "Pier decking has no walkable footing"
        yield from approach(pier_end, points["Landing"] - pier_end)
        yield from capture("pier")
        yield from walk_to(unreal.Vector(points["Landing"].x, pier_end.y, pier_end.z))
        yield from walk_to(points["Landing"])
        for (x, y), z in first_road[1:]:
            yield from walk_to(origin + unreal.Vector(x, y, z), sprint=True)
        hearth, = field("Hearth")
        yield from walk_to(hearth.get_actor_location(), tolerance=115)
        yield from until(lambda: "Rest by the hearth" in pc.get_traversal_prompt(), "Village hearth unreachable")
        look(origin + unreal.Vector(-12480, -4240, 800) - rider.get_actor_location())
        yield from capture("village")
        yield from rest_at_hearth(hearth, "Village")
        village = field("VikingArchitecture")
        village_meshes = {actor.static_mesh_component.static_mesh.get_path_name() for actor in village}
        assert len(village_meshes) >= 10 and all(path.startswith(layout["VIKING"] + "/") for path in village_meshes)
        return {"landmarks": site_names, "road_samples": samples, "viking_mesh_placements": len(village),
                "walked_pier_and_village": True, "village_hearth_restored_health": True, "outdoor_guards": 6}

    def dungeon(title, tag, prefix, pack):
        yield from until(lambda: any(isinstance(a, unreal.ScalebornFabLocationDoor) for a in tagged(tag)),
                         f"No runtime entrance for {title}")
        door, = [a for a in tagged(tag) if isinstance(a, unreal.ScalebornFabLocationDoor)]
        outside = door.get_actor_location()
        outward = door.get_actor_forward_vector()
        yield from approach(outside + outward * 145, -outward)
        yield from until(lambda: title in pc.get_traversal_prompt(), lambda: pc.get_traversal_prompt())
        yield from tap("E")
        yield from until(lambda: abs(rider.get_actor_location().z - outside.z) > 15000 and movement.is_moving_on_ground(),
                         lambda: f"{title} did not admit Scarlett at {rider.get_actor_location()} "
                         f"in {movement.movement_mode}. {pc.get_traversal_prompt()}. "
                         f"Published floor actors: {len(field(prefix + 'Floor'))}", 95)
        assert field(prefix + "Floor")
        guards = field(prefix + "Guard")
        assert sorted(guard.get_health() for guard in guards) == [90, 145, 160]
        gate, = field(prefix + "Gate")
        assert gate.static_mesh_component.static_mesh.get_path_name().startswith(pack + "/")
        assert gate.get_actor_enable_collision()
        gate_middle, _ = gate.get_actor_bounds(False)
        gate_height = rider.get_actor_location().z
        left_of_gate = unreal.Vector(gate_middle.x - 150, gate_middle.y, gate_height)
        right_of_gate = unreal.Vector(gate_middle.x + 150, gate_middle.y, gate_height)
        blocked = trace(left_of_gate, right_of_gate)
        assert blocked and blocked[9] == gate, f"{title} gate did not block the passage"
        for enemy in guards:
            enemy.set_actor_tick_enabled(False)
            unreal.GameplayStatics.apply_damage(enemy, 2000, pc, rider, None)
            assert enemy.get_health() <= 0
        yield from until(lambda: not gate.get_actor_enable_collision(), f"{title} gate did not open after the encounter")
        hearth, = field(prefix + "Hearth")
        yield from walk_to(hearth.get_actor_location(), tolerance=105, sprint=True)
        yield from until(lambda: "Rest by the hearth" in pc.get_traversal_prompt(), f"{title} reward hearth unreachable")
        yield from capture(prefix.lower())
        yield from rest_at_hearth(hearth, title)
        exits = [a for a in tagged("ScalebornLocationExit")
                 if abs(a.get_actor_location().z - rider.get_actor_location().z) < 400]
        exit_marker, = exits
        yield from walk_to(exit_marker.get_actor_location(), tolerance=115, sprint=True)
        yield from until(lambda: "Return to Northeast Reach" in pc.get_traversal_prompt(), f"{title} return prompt missing")
        yield from tap("E")
        yield from until(lambda: (rider.get_actor_location() - outside).length() < 330 and movement.is_moving_on_ground(),
                         f"Unsafe return from {title}")
        return {"entered_by_player_input": True, "guards": len(guards), "gate_opened": True,
                "hearth_restored_health": True, "returned_by_player_input": True}

    yield from record("outdoors", outdoor())
    yield from record("hidden_tomb", dungeon("Hidden Tomb", "ScalebornHiddenTombEntrance", "Tomb", "/Game/Cave"))
    yield from record("cryptforge", dungeon("CryptForge", "ScalebornCryptForgeEntrance", "Crypt", "/Game/AncientCrypt"))
    movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
    move_to(initial)
    yield from until(lambda: not field("Terrain") and not region.is_region_visible(region_name)
                     and not field("TombFloor") and not field("CryptFloor"),
                     lambda: f"Region or interior failed to unload. {region.get_streaming_status(region_name)}", 90)
    results["return"] = {"passed": True, "region_and_interiors_unloaded": True}


sequence = run()
last_frame = None


def step(_):
    global last_frame
    world = editor.get_game_world()
    if world:
        current = unreal.GameplayStatics.get_time_seconds(world)
        if current == last_frame:
            return
        last_frame = current
    try:
        next(sequence)
        return
    except StopIteration:
        results["passed"] = bool(results) and all(result["passed"] for result in results.values())
    except Exception:
        results["passed"] = False
        results["error"] = traceback.format_exc()
    (project / "Saved" / report_name).write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("NORTHEAST_REACH_TEST result " + json.dumps(results))
    unreal.unregister_slate_post_tick_callback(handle)
    level_editor.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
