"""Check the streamed southeast level, connected terrain, and authored encounters in PIE."""
import json
import math
from pathlib import Path
import runpy
from time import monotonic
import traceback

import unreal


project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
region_name = "SoutheastCoast"
results = {}
route = runpy.run_path(str(project / "Scripts/setup_southeast_coast.py"))["ROAD_LEGS"]


def until(condition, description, seconds=40):
    deadline = monotonic() + seconds
    while not condition():
        if monotonic() > deadline:
            raise AssertionError(description() if callable(description) else description)
        yield


def run():
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "Pirate Beach PIE did not open", 120)
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    regions = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    assert len(regions) == 1, regions
    region = regions[0]
    assert not region.is_region_visible(region_name), "The southeast region loaded at Pirate Beach"
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    start = rider.get_actor_transform()

    def tagged(suffix):
        return unreal.GameplayStatics.get_all_actors_with_tag(world, f"ScalebornSoutheast{suffix}")

    def teleport(point):
        movement.stop_movement_immediately()
        assert rider.set_actor_location(point, False, True)

    # Exercise the real region loader from the seaward approach before touching any land actors.
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    teleport(unreal.Vector(-109000, 123000, 8200))
    yield from until(lambda: region.is_region_visible(region_name),
                     lambda: region.get_streaming_status(region_name), 150)
    terrain, = tagged("Terrain")
    terrain_at = terrain.get_actor_location()
    assert terrain_at.x < -150000 and terrain_at.y > 150000, terrain_at
    keys = ("Landing", "Harbor", "Arena", "Fortress", "Shrine", "Village", "Cemetery")
    points = {key: tagged(key + "Marker")[0].get_actor_location() for key in keys}

    def trace(point, road=False):
        hit = unreal.SystemLibrary.line_trace_single(
            world, point + unreal.Vector(0, 0, 195), point - unreal.Vector(0, 0, 700),
            unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [rider], unreal.DrawDebugTrace.NONE, True)
        assert hit is not None, point
        blocked, _, _, _, impact, _, _, normal, _, subject, *_ = hit.to_tuple()
        label = subject.get_name() if subject else None
        assert blocked and normal.z >= .72, (point, impact, normal, label)
        if road:
            assert abs(impact.z - point.z) < 65, (point, impact, label)
        return impact

    for name, point in points.items():
        assert trace(point).z > 275, name
    assert points["Shrine"].z > points["Harbor"].z + 1200
    road_samples = 0
    blocked_samples = []
    for ((ax, ay), az), ((bx, by), bz) in route:
        divisions = math.ceil(math.hypot(bx - ax, by - ay) / 275)
        for i in range(divisions):
            t = (i + .5) / divisions
            expected = terrain_at + unreal.Vector(ax + (bx - ax) * t, ay + (by - ay) * t, az + (bz - az) * t)
            try:
                trace(expected, road=True)
            except AssertionError as blocked:
                blocked_samples.append(str(blocked))
            road_samples += 1
    assert not blocked_samples, "\n".join(blocked_samples)
    results["streaming"] = {"origin": terrain_at.to_tuple(), "walkable_landmarks": list(points),
                            "road_samples": road_samples}
    unreal.log(f"SOUTHEAST_COAST_TEST streamed and checked {road_samples} road samples")

    def walk(start_point, end_point, label):
        teleport(start_point + unreal.Vector(0, 0, 105))
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, f"Scarlett did not land at {label}")
        aim = unreal.Vector(end_point.x, end_point.y, start_point.z)
        player.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(start_point, aim))
        player.simulate_key("W", True)
        try:
            yield from until(lambda: (rider.get_actor_location() - end_point).length() < 240,
                             lambda: f"Walk to {label} stopped at {rider.get_actor_location()}", 30)
        finally:
            player.simulate_key("W", False)

    # Cross the harbor and the arena threshold using normal keyboard movement.
    yield from walk(points["Landing"], points["Harbor"], "the harbor")
    results["harbor"] = {"walked_from_landing": True, "resupply_hearth": len(tagged("Hearth")) == 1}
    assert results["harbor"]["resupply_hearth"]

    for site, expected in (("Fortress", [90, 145]), ("Village", [145, 160]), ("Arena", [90, 145, 160])):
        guards = tagged(site)
        yield from until(lambda: sorted(guard.get_health() for guard in guards) == expected,
                         lambda: f"{site} did not initialize its guard roles")
        results[site.lower()] = {"guard_health": sorted(guard.get_health() for guard in guards)}

    arena_arch, = tagged("ArenaArchitecture")
    assert arena_arch.static_mesh_component.static_mesh.get_path_name().startswith("/Game/Gladiator_Arena/")
    approach = tagged("ArenaApproachMarker")[0].get_actor_location()
    entrance = tagged("ArenaEntryMarker")[0].get_actor_location()
    yield from walk(approach, entrance, "the arena interior")
    yield from walk(entrance, approach, "the road outside the arena")
    results["arena"]["walked_in_and_out"] = True

    teleport(start.translation)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield from until(lambda: not tagged("Terrain") and not region.is_region_visible(region_name),
                     lambda: f"The island did not unload on return. {region.get_streaming_status(region_name)}", 65)
    results["return"] = {"island_unloaded": True}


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
        results["passed"] = True
    except Exception:
        results["passed"] = False
        results["error"] = traceback.format_exc()
    (project / "Saved/southeast_coast_playtest.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("SOUTHEAST_COAST_TEST " + json.dumps(results))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
