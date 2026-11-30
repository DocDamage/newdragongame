"""Exercise normal entry, traversal, encounter gates and exits for the two Fab outposts."""

import json
import math
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
RESULTS = {}
SELECTION = os.environ.get("SCALEBORN_FAB_OUTPOST_TEST", "both")


def until(condition, failure, timeout=20):
    deadline = monotonic() + timeout
    while not condition():
        if monotonic() >= deadline:
            detail = failure() if callable(failure) else failure
            raise AssertionError(detail)
        yield


def frames(count):
    for _ in range(count):
        yield


def record(name, run):
    try:
        RESULTS[name] = {"passed": True, **(yield from run)}
    except Exception:
        RESULTS[name] = {"passed": False, "error": traceback.format_exc()}
    unreal.log(f"FAB_OUTPOST_TEST {name} {json.dumps(RESULTS[name])}")


def run():
    assert SELECTION in ("both", "citadel", "watchtower")
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "Pirate Beach PIE did not start", 160)
    world = EDITOR.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: pc and pc.get_controlled_pawn(), "Scarlett did not spawn")
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    region = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)[0]
    capsule = rider.capsule_component.get_scaled_capsule_half_height()
    stair_clips = set()

    def tagged(tag):
        return unreal.GameplayStatics.get_all_actors_with_tag(world, tag)

    def tap(key):
        pc.simulate_key(key, True)
        try:
            yield from frames(3)
        finally:
            pc.simulate_key(key, False)
        yield from frames(3)

    def look(degrees):
        pc.set_control_rotation(unreal.Rotator(yaw=degrees))

    def approach(point, yaw=0):
        movement.stop_movement_immediately()
        rider.set_actor_location(point + unreal.Vector(0, 0, capsule + 11), False, True)
        look(yaw)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, f"No walkable approach at {point}")
        assert abs(rider.get_actor_location().z - point.z - capsule) < 65, rider.get_actor_location()

    def walk_to(point, tolerance=62, timeout=20):
        pc.simulate_key("W", True)
        try:
            end = monotonic() + timeout
            while True:
                clip = str(animation.get_active_rider_animation())
                if clip.startswith("Mixamo/Stairs/"):
                    stair_clips.add(clip.removeprefix("Mixamo/Stairs/"))
                displacement = point - rider.get_actor_location()
                planar = math.hypot(displacement.x, displacement.y)
                if planar <= tolerance:
                    break
                assert monotonic() < end, f"Blocked walking to {point} from {rider.get_actor_location()}"
                look(math.degrees(math.atan2(displacement.y, displacement.x)))
                yield
        finally:
            pc.simulate_key("W", False)
            movement.stop_movement_immediately()

    def enter(region_name, initial, tag, title, floor_tag):
        movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
        rider.set_actor_location(unreal.Vector(*initial), False, True)
        yield from until(lambda: region.is_region_visible(region_name),
                         lambda: f"Region for {title} is unavailable. {region.get_streaming_status(region_name)}", 360)
        yield from until(lambda: tagged(tag), f"No {title} entrance in the loaded region", 15)
        door, = tagged(tag)
        at = door.get_actor_location()
        outward = door.get_actor_forward_vector()
        yield from approach(at + outward * 150, math.degrees(math.atan2(-outward.y, -outward.x)))
        yield from frames(26)
        yield from until(lambda: title in pc.get_traversal_prompt(), f"No {title} entrance prompt")
        unreal.log(f"FAB_OUTPOST_ENTRY {title} arch {at}, rider {rider.get_actor_location()}")
        yield from tap("E")
        yield from frames(72)
        if title in pc.get_traversal_prompt() and not tagged(floor_tag):
            yield from tap("E")
        yield from until(lambda: tagged(floor_tag), lambda: f"{title} did not stream. Prompt "
                         f"{pc.get_traversal_prompt()}, rider at {rider.get_actor_location()}", 300)
        yield from frames(9)
        if abs(rider.get_actor_location().z - at.z) < 10000:
            yield from approach(at + outward * 150, math.degrees(math.atan2(-outward.y, -outward.x)))
            yield from tap("E")
        yield from until(lambda: abs(rider.get_actor_location().z - at.z) > 10000,
                         lambda: f"{title} entry did not teleport. Prompt {pc.get_traversal_prompt()}, "
                         f"rider at {rider.get_actor_location()}", 12)
        unreal.log(f"FAB_OUTPOST_ENTRY {title} arrived {rider.get_actor_location()} {movement.movement_mode}")
        yield from until(movement.is_moving_on_ground, lambda: f"{title} arrival is unsupported. Rider at "
                         f"{rider.get_actor_location()}, movement {movement.movement_mode}, marker "
                         f"{[a.get_actor_location().to_tuple() for a in tagged('ScalebornLocationArrival')]}")
        return door

    def neighbors(tag, radius=12000):
        at = rider.get_actor_location()
        return [actor for actor in tagged(tag) if (actor.get_actor_location() - at).length() <= radius]

    def clear_guard(guard):
        guard.set_actor_tick_enabled(False)
        unreal.GameplayStatics.apply_damage(guard, 2000, pc, rider, None)
        assert guard.get_health() <= 0

    def return_to(door, region_name, close_to_exit=False):
        exit_marker, = neighbors("ScalebornLocationExit")
        if close_to_exit:
            yield from walk_to(exit_marker.get_actor_location())
        else:
            yield from approach(exit_marker.get_actor_location())
        yield from until(lambda: region_name in pc.get_traversal_prompt(), f"Missing return prompt for {region_name}")
        yield from tap("E")
        yield from until(lambda: (rider.get_actor_location() - door.get_actor_location()).length() < 330
                         and movement.is_moving_on_ground(), f"No safe return to {region_name}")

    def citadel():
        door = yield from enter("DragonCave", (154550, -192, 9300), "ScalebornCitadelEntrance",
                                "Dwarven Citadel", "ScalebornCitadelFloor")
        at = rider.get_actor_location()
        origin = unreal.Vector(at.x - 86, at.y, at.z - capsule - 4)
        def point(x, y=0):
            return origin + unreal.Vector(x, y, 0)

        gate, = neighbors("ScalebornEncounterGate")
        at_entrance = door.get_actor_location().to_tuple()
        guards = sorted(neighbors("ScalebornLocationGuard"), key=lambda a: a.get_actor_location().x)
        assert len(guards) == 3
        assert {g.get_beach_role() for g in guards} == {unreal.ScalebornBeachRole.SHIELD,
                                                        unreal.ScalebornBeachRole.CHARGER,
                                                        unreal.ScalebornBeachRole.ARCHER}
        assert gate.get_actor_enable_collision(), "The treasury opened before the encounter"

        # Get close enough for the gatehouse guard to react before clearing him.
        yield from walk_to(point(560))
        yield from until(lambda: str(guards[0].get_active_animation()) != "Fab/Paragon/SentryIdle",
                         "Gatehouse shield guard did not react to Scarlett", 8)
        clear_guard(guards[0])
        yield from walk_to(point(1550))
        yield from walk_to(point(2350))
        assert movement.is_moving_on_ground(), "Scarlett fell through the bridge"
        for actor in guards[1:]:
            actor.set_actor_tick_enabled(False)
        clear_guard(guards[1])
        yield from walk_to(point(3540, 82))
        assert gate.get_actor_enable_collision(), "One remaining guard should keep the gate locked"
        # Walk into the sealed route to ensure it is an actual blocker.
        look(0)
        pc.simulate_key("W", True)
        try:
            yield from frames(46)
        finally:
            pc.simulate_key("W", False)
            movement.stop_movement_immediately()
        assert rider.get_actor_location().x <= gate.get_actor_location().x - 28, "Scarlett passed a closed treasury gate"
        clear_guard(guards[2])
        yield from until(lambda: not gate.get_actor_enable_collision(), "The treasury gate did not open")
        yield from walk_to(point(4310, -30), tolerance=34)
        look(0)
        yield from until(lambda: "Rest by the hearth" in pc.get_traversal_prompt(), "Treasury resupply unreachable")
        yield from return_to(door, "Dragon Cave", close_to_exit=True)
        return {"entrance": at_entrance, "guards": 3, "walked_bridge": True, "gate_and_treasury": True, "returned": True}

    if SELECTION in ("both", "citadel"):
        yield from record("citadel", citadel())

    def watchtower():
        door = yield from enter("MedievalKingdom", (-118000, 0, 3100), "ScalebornWatchtowerEntrance",
                                "Elven Winter Watchtower", "ScalebornWatchtowerFloor")
        at = rider.get_actor_location()
        origin = unreal.Vector(at.x + 1090, at.y, at.z - capsule - 3)
        def point(x, y=0, z=0):
            return origin + unreal.Vector(x, y, z)

        gate, = neighbors("ScalebornEncounterGate")
        gateside, = neighbors("ScalebornWatchtowerOutlook")
        guards = sorted(neighbors("ScalebornLocationGuard"), key=lambda a: a.get_actor_location().z)
        assert len(guards) == 3 and gate.get_actor_enable_collision()
        for actor in guards:
            actor.set_actor_tick_enabled(False)
        clear_guard(guards[0])
        yield from walk_to(point(-420), tolerance=53)
        yield from walk_to(point(-70), tolerance=38)
        yield from walk_to(point(-55, 233), tolerance=38)
        assert rider.get_actor_location().z < gateside.get_actor_location().z - 900
        def stairs(index, ascending, running):
            # The source stairs climb clockwise from the positive-Y side of the tower.
            angles = list(range(90, -91, -15))
            if not ascending:
                angles.reverse()
            if running:
                pc.simulate_key("LeftShift", True)
            try:
                for angle in angles:
                    theta = math.radians(angle + 1.09)
                    yield from walk_to(point(index * 10 + 300 * math.cos(theta), 300 * math.sin(theta)),
                                       tolerance=33, timeout=8)
            finally:
                if running:
                    pc.simulate_key("LeftShift", False)

        for index, end in enumerate((532, 1068)):
            yield from stairs(index, ascending=True, running=index == 1)
            assert rider.get_actor_location().z >= origin.z + end + capsule - 55, rider.get_actor_location()
            if index == 0:
                clear_guard(guards[1])
                assert gate.get_actor_enable_collision(), "One remaining guard should keep the shutter locked"
                yield from walk_to(point(-183, -244), tolerance=48)
                yield from walk_to(point(-183, 244), tolerance=48)
        clear_guard(guards[2])
        yield from until(lambda: not gate.get_actor_enable_collision(), "The outlook shutter did not open")
        yield from walk_to(gateside.get_actor_location(), tolerance=62)
        yield from walk_to(point(-474, -307), tolerance=38)
        yield from walk_to(point(-618, -448, 1071), tolerance=38)
        to_hearth = point(-675, -478) - rider.get_actor_location()
        look(math.degrees(math.atan2(to_hearth.y, to_hearth.x)))
        yield from until(lambda: "Rest by the hearth" in pc.get_traversal_prompt(), "Lookout resupply unreachable")
        yield from walk_to(point(-474, -307), tolerance=38)
        yield from walk_to(gateside.get_actor_location(), tolerance=62)
        yield from stairs(1, ascending=False, running=False)
        yield from walk_to(point(-183, 244), tolerance=48)
        yield from walk_to(point(-183, -244), tolerance=48)
        yield from stairs(0, ascending=False, running=True)
        yield from walk_to(point(-55, 233), tolerance=38)
        yield from walk_to(point(-70), tolerance=38)
        yield from walk_to(point(-420), tolerance=53)
        yield from return_to(door, "Medieval Kingdom", close_to_exit=True)
        expected = {"Ascending_Stairs", "Running_Up_Stairs", "Descending_Stairs", "Descending_Stairs_Fast"}
        assert expected <= stair_clips, f"Stair clips seen: {sorted(stair_clips)}"
        return {"entrance": door.get_actor_location().to_tuple(), "guards": 3, "climbed_both_flights": True,
                "balcony_hearth": True, "returned": True, "stair_clips": sorted(stair_clips)}

    if SELECTION in ("both", "watchtower"):
        yield from record("watchtower", watchtower())


sequence = run()
last = None


def step(_):
    global last
    world = EDITOR.get_game_world()
    if world and world.get_world_settings():
        now = unreal.GameplayStatics.get_time_seconds(world)
        if now == last:
            return
        last = now
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        RESULTS["setup"] = {"passed": False, "error": traceback.format_exc()}
    output = PROJECT / "Saved" / f"fab_outposts_{SELECTION}_playtest.json"
    output.write_text(json.dumps(RESULTS, indent=2), encoding="utf-8")
    unreal.log("FAB_OUTPOST_TEST " + ("PASS" if RESULTS and all(r["passed"] for r in RESULTS.values()) else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
