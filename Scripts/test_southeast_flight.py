"""Fly the mounted Pirate Beach to Southeast Coast round trip in rendered PIE."""
import json
import math
from pathlib import Path
import runpy
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LAYOUT = runpy.run_path(str(PROJECT / "Scripts/setup_southeast_coast.py"))
VIEWS = PROJECT / "Saved/Review/SoutheastCoast"
VIEWS.mkdir(parents=True, exist_ok=True)
REGION = "SoutheastCoast"
REPORT = {}


def until(condition, failure, seconds=60):
    deadline = monotonic() + seconds
    while not condition():
        if monotonic() > deadline:
            raise AssertionError(failure() if callable(failure) else failure)
        yield


def frames(count):
    for _ in range(count):
        yield


def horizontal(vector):
    return math.hypot(vector.x, vector.y)


def run():
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "Pirate Beach PIE did not open", 180)
    world = EDITOR.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    rider_move = rider.get_component_by_class(unreal.CharacterMovementComponent)
    dragon, = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")
    dragon_move = dragon.get_component_by_class(unreal.CharacterMovementComponent)
    regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    capsule = rider.capsule_component.get_scaled_capsule_half_height()
    held = set()

    def key(name, down):
        if down == (name in held):
            return
        player.simulate_key(name, down)
        if down:
            held.add(name)
        else:
            held.remove(name)

    def tap(name):
        key(name, True)
        yield from frames(3)
        key(name, False)
        yield from frames(3)

    def look(delta, pitch=0):
        player.set_control_rotation(unreal.Rotator(pitch=pitch, yaw=math.degrees(math.atan2(delta.y, delta.x))))

    def floor(at, above, below):
        hit = unreal.SystemLibrary.line_trace_single(
            world, at + unreal.Vector(0, 0, above), at - unreal.Vector(0, 0, below),
            unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [rider, dragon], unreal.DrawDebugTrace.NONE, True)
        return hit.to_tuple() if hit else None

    def capture(name):
        path = VIEWS / f"{name}.png"
        before = path.stat().st_mtime_ns if path.is_file() else 0
        unreal.SystemLibrary.execute_console_command(world, f'HighResShot 1280x720 filename="{path.as_posix()}"', player)
        yield from until(lambda: path.is_file() and path.stat().st_mtime_ns > before,
                         f"Rendered capture was not written for {name}")
        REPORT.setdefault("screenshots", []).append(path.name)

    def mount(label):
        yield from tap("E")
        yield from until(player.is_controlling_dragon, lambda: f"Mount failed at {label}: {player.get_traversal_prompt()}", 100)
        yield from frames(45)

    def dismount(label):
        yield from frames(45)
        yield from tap("E")
        yield from until(lambda: not player.is_controlling_dragon() and rider_move.is_moving_on_ground(),
                         lambda: f"Dismount failed at {label}: {dragon.get_actor_location()}", 100)

    def status():
        return f"{dragon.get_actor_location()}, velocity {dragon.get_velocity()}, {dragon_move.movement_mode}"

    def fly(destination, label, view, arriving_at_coast=False):
        start = dragon.get_actor_location()
        start_time = unreal.GameplayStatics.get_time_seconds(world)
        look(destination - start)
        key("SpaceBar", True)
        try:
            yield from until(dragon_move.is_flying, lambda: f"No takeoff for {label}: {status()}", 90)
            key("Tab", True)
            yield from until(lambda: dragon.get_actor_location().z >= 2010, lambda: f"No climb for {label}: {status()}", 90)
        finally:
            key("SpaceBar", False)
        yield from until(lambda: abs(dragon.get_velocity().z) < 130, lambda: f"Climb did not settle for {label}: {status()}")
        key("Tab", False)
        key("W", True)
        key("LeftShift", True)
        seen_visible = regions.is_region_visible(REGION)
        coast_visible_distance = None
        position_logged = False
        deadline = monotonic() + 320
        while True:
            delta = destination - dragon.get_actor_location()
            distance = horizontal(delta)
            if distance < 410:
                break
            assert dragon_move.is_flying() and monotonic() < deadline, f"Couldn't reach {label}: {status()}, {distance:.0f} cm left"
            look(delta, -13 if distance < 11000 else -4)
            seen_visible |= regions.is_region_visible(REGION)
            if arriving_at_coast and seen_visible and coast_visible_distance is None:
                coast_visible_distance = round(distance)
                unreal.log(f"SOUTHEAST_FLIGHT_TEST coast visible {coast_visible_distance} cm before landing")
            if distance < 12500:
                key("LeftShift", False)
                key("Tab", True)
            if distance < 8100 and not position_logged:
                if arriving_at_coast:
                    assert seen_visible, f"Coast not visible on final approach: {regions.get_streaming_status(REGION)}"
                position_logged = True
                unreal.log(f"SOUTHEAST_FLIGHT_TEST approaching {label}: {status()}")
                yield from capture(view)
            yield
        key("W", False)
        key("LeftShift", False)
        key("Tab", True)
        yield from until(lambda: horizontal(dragon.get_velocity()) < 90, lambda: f"Braking failed at {label}: {status()}")
        before_descent = dragon.get_actor_location()
        ground = floor(before_descent, 0, 3500)
        assert ground and ground[4].z > 100 and ground[7].z >= .72, f"No safe ground below {label}: {status()}"
        # At cruise height the final descent stays below the dragon's stoop threshold.
        assert before_descent.z - ground[4].z < 2670, f"Too high for a normal landing at {label}: {status()}"
        key("LeftControl", True)
        try:
            yield from until(dragon_move.is_moving_on_ground, lambda: f"No touchdown at {label}: {status()}", 95)
        finally:
            key("LeftControl", False)
            key("Tab", False)
        touchdown = dragon.get_actor_location()
        error = horizontal(touchdown - destination)
        assert error < 2600, f"Missed the {label} landing area by {error:.0f} cm: {touchdown}"
        rendered_ground = floor(touchdown, 40, 850)
        assert rendered_ground and rendered_ground[9], f"No ground support at {label} touchdown"
        result = {"start": start.to_tuple(), "touchdown": touchdown.to_tuple(), "distance_cm": round(horizontal(touchdown - start)),
                  "seconds": round(unreal.GameplayStatics.get_time_seconds(world) - start_time, 2),
                  "streamed_southeast": seen_visible, "floor": rendered_ground[9].get_name()}
        if arriving_at_coast:
            result["coast_visible_distance_cm"] = coast_visible_distance
        return result

    try:
        yield from until(dragon_move.is_moving_on_ground, "The beach dragon did not settle")
        beach = dragon.get_actor_location()
        # Begin beside the dragon, clear of the crate next to the normal approach.
        for dx, dy in ((460, -420), (440, 430), (-520, -390)):
            hit = floor(beach + unreal.Vector(dx, dy, 0), 350, 600)
            if hit and hit[7].z > .76 and hit[4].z > 150:
                assert rider.set_actor_location(hit[4] + unreal.Vector(0, 0, capsule + 9), False, True)
                rider_move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
                look(beach - hit[4])
                yield from until(rider_move.is_moving_on_ground, "Boarding spot was not walkable")
                yield from frames(9)
                if "Carry crate" not in player.get_traversal_prompt():
                    break
        else:
            raise AssertionError("No clear Pirate Beach boarding position")
        yield from mount("Pirate Beach")
        unreal.log("SOUTHEAST_FLIGHT_TEST mounted at Pirate Beach")
        x, y = LAYOUT["LANDING"]
        harbor = unreal.Vector(-172000 + x, 192000 + y, 0)
        REPORT["outbound"] = yield from fly(harbor, "Southeast Coast", "flight-inbound", arriving_at_coast=True)
        assert REPORT["outbound"]["streamed_southeast"] and regions.is_region_visible(REGION)
        yield from dismount("Southeast Coast")
        REPORT["outbound"]["dismounted"] = True
        look(unreal.Vector(-172000 + LAYOUT["HARBOR"][0], 192000 + LAYOUT["HARBOR"][1], 0) - rider.get_actor_location(), -6)
        yield from frames(12)
        yield from capture("landing")
        unreal.log("SOUTHEAST_FLIGHT_TEST landed and dismounted at Southeast Coast")
        yield from mount("Southeast Coast")
        REPORT["return"] = yield from fly(beach, "Pirate Beach", "flight-return")
        yield from dismount("Pirate Beach")
        REPORT["return"]["dismounted"] = True
        yield from until(lambda: not regions.is_region_visible(REGION)
                         and not unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornSoutheastTerrain"),
                         "Southeast Coast remained loaded at Pirate Beach")
        REPORT["return"]["island_unloaded"] = True
        look(dragon.get_actor_location() - rider.get_actor_location())
        yield from capture("returned")
    finally:
        for name in tuple(held):
            key(name, False)


sequence = run()
last_frame = None


def step(_):
    global last_frame
    world = EDITOR.get_game_world()
    if world:
        current = unreal.GameplayStatics.get_time_seconds(world)
        if current == last_frame:
            return
        last_frame = current
    try:
        next(sequence)
        return
    except StopIteration:
        REPORT["passed"] = True
    except Exception:
        REPORT["passed"] = False
        REPORT["error"] = traceback.format_exc()
    (PROJECT / "Saved/southeast_flight_playtest.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    unreal.log("SOUTHEAST_FLIGHT_TEST " + json.dumps(REPORT))
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
