"""Walk the Southeast Coast and clear its encounters using input in PIE."""
import json
import math
import os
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
layout = runpy.run_path(str(project / "Scripts/setup_southeast_coast.py"))
capture_views = os.getenv("SCALEBORN_CAPTURE_SOUTHEAST") == "1"
section = os.getenv("SCALEBORN_SOUTHEAST_TEST_SECTION", "all")
suffix = "" if section == "all" else f"_{section}"
report_name = f"southeast_coast{suffix}{'_rendered' if capture_views else ''}_playtest.json"


def until(condition, description, seconds=40):
    deadline = monotonic() + seconds
    while not condition():
        if monotonic() > deadline:
            raise AssertionError(description() if callable(description) else description)
        yield


def frames(count):
    for _ in range(count):
        yield


def horizontal(delta):
    return math.hypot(delta.x, delta.y)


def run():
    assert section in {"all", "arena", "inland"}, f"Unknown Southeast Coast test section {section}"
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
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    camera = unreal.GameplayStatics.get_player_camera_manager(world, 0)
    stats = player.get_fab_gameplay()
    half_height = rider.capsule_component.get_scaled_capsule_half_height()
    player_spawn = rider.get_actor_location()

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
    keys = ("Landing", "Harbor", "InnDoor", "Inn", "Arena", "Fortress", "Shrine", "Overlook", "Village", "Cemetery")
    points = {key: tagged(key + "Marker")[0].get_actor_location() for key in keys}
    enemies = tagged("Guard")

    def trace(point, road=False):
        hit = unreal.SystemLibrary.line_trace_single(
            world, point + unreal.Vector(0, 0, 195), point - unreal.Vector(0, 0, 700),
            unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [rider, *enemies], unreal.DrawDebugTrace.NONE, True)
        assert hit is not None, point
        blocked, _, _, _, impact, _, _, normal, _, subject, *_ = hit.to_tuple()
        label = subject.get_name() if subject else None
        assert blocked and normal.z >= .72, (point, impact, normal, label)
        if road:
            assert abs(impact.z - point.z) < 65, (point, impact, label)
        return impact, subject

    for name, point in points.items():
        assert trace(point)[0].z > 275, name
    assert points["Shrine"].z > points["Harbor"].z + 1200
    road_samples = 0
    blocked_samples = []
    for ((ax, ay), az), ((bx, by), bz) in layout["ROAD_LEGS"]:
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
    clearance_samples = 0
    for ((ax, ay), az), ((bx, by), bz) in layout["ROAD_LEGS"]:
        length = math.hypot(bx - ax, by - ay)
        divisions = math.ceil(length / 150)
        lane_start = terrain_at + unreal.Vector(ax, ay, az + half_height + 9)
        delta = unreal.Vector(bx - ax, by - ay, bz - az) / divisions
        side = unreal.Vector(ay - by, bx - ax, 0) / length
        for offset in (-80, 0, 80):
            for step_index in range(divisions):
                point = lane_start + delta * step_index + side * offset
                hit = unreal.SystemLibrary.capsule_trace_single(
                    world, point, point + delta, rider.capsule_component.get_scaled_capsule_radius(), half_height - 7,
                    unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [rider, *enemies], unreal.DrawDebugTrace.NONE, True)
                details = hit.to_tuple() if hit else None
                if details and details[0]:
                    normal, actor = details[7], details[9]
                    if actor != terrain or normal.z < .72:
                        raise AssertionError(f"Road clearance blocked by {actor.get_actor_label() if actor else None} at {point}")
                clearance_samples += 1
    results["streaming"] = {"origin": terrain_at.to_tuple(), "walkable_landmarks": list(points),
                            "road_samples": road_samples, "road_clearance_sweeps": clearance_samples}
    unreal.log(f"SOUTHEAST_COAST_TEST streamed and checked {road_samples} road samples")

    def at(xy):
        return terrain_at + unreal.Vector(*xy, layout["ground"](*xy))

    def look_at(target, pitch=0):
        delta = target - rider.get_actor_location()
        if horizontal(delta) > 1:
            player.set_control_rotation(unreal.Rotator(pitch=pitch, yaw=math.degrees(math.atan2(delta.y, delta.x))))

    def settle(point):
        teleport(point + unreal.Vector(0, 0, half_height + 10))
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, f"Scarlett did not settle at {point}")

    def walk(point, label, tolerance=120, sprint=False):
        player.simulate_key("W", True)
        if sprint:
            player.simulate_key("LeftShift", True)
        try:
            deadline = monotonic() + 45
            while horizontal(rider.get_actor_location() - point) > tolerance:
                assert monotonic() < deadline, f"Walk to {label} stopped at {rider.get_actor_location()}"
                look_at(point)
                yield
        finally:
            if sprint:
                player.simulate_key("LeftShift", False)
            player.simulate_key("W", False)
            movement.stop_movement_immediately()

    def tap(key):
        player.simulate_key(key, True)
        yield from frames(3)
        player.simulate_key(key, False)
        yield from frames(3)

    def aim(target):
        point = target.get_actor_location() + unreal.Vector(0, 0, 17)
        player.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(camera.get_camera_location(), point))

    def ready_rifle():
        if actions.get_equipped_weapon() != unreal.ScalebornRiderWeapon.RIFLE:
            yield from tap("Period")
            yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.RIFLE,
                             "Scarlett could not equip the rifle")
            yield from frames(78)

    def capture(name, point=None):
        if not capture_views:
            return
        if point is not None:
            look_at(point, -5)
            yield from frames(10)
        folder = project / "Saved/Review/SoutheastCoast"
        folder.mkdir(parents=True, exist_ok=True)
        path = folder / f"{name}.png"
        before = path.stat().st_mtime_ns if path.is_file() else 0
        unreal.SystemLibrary.execute_console_command(world, f'HighResShot 1280x720 filename="{path.as_posix()}"', player)
        yield from until(lambda: path.is_file() and path.stat().st_mtime_ns > before, f"Couldn't capture {name}")

    def rest(tag, label, needs_heal=False):
        camp, = tagged(tag)
        yield from walk(camp.get_actor_location(), label, 107)
        look_at(camp.get_actor_location())
        yield from until(lambda: "Rest by the hearth" in player.get_traversal_prompt(), f"No usable hearth at {label}")
        missing = stats.get_max_health() - stats.get_health()
        if needs_heal:
            assert missing > 0, f"No combat damage to restore at {label}"
        yield from tap("E")
        yield from until(lambda: stats.get_health() == stats.get_max_health(), f"{label} did not restore health")
        yield from frames(65)
        return round(missing, 2)

    def fight(label, guards, capture_name):
        opening = {g.get_name(): g.get_health() for g in guards}
        health_before = stats.get_health()
        clips = set()

        def sample():
            for guard in guards:
                clips.add(str(guard.get_active_animation()))

        yield from capture(capture_name, min(guards, key=lambda g: horizontal(g.get_actor_location() - rider.get_actor_location())).get_actor_location())
        strike_inputs = 0
        shots = 0
        damage_events = 0
        deadline = monotonic() + 170
        while True:
            alive = [guard for guard in guards if guard.get_health() > 0]
            if not alive:
                break
            target = min(alive, key=lambda g: horizontal(g.get_actor_location() - rider.get_actor_location()))
            assert monotonic() < deadline and stats.get_health() > 0, (
                f"{label} did not clear at {rider.get_actor_location()}. "
                f"Remaining {[g.get_health() for g in alive]}, last target {target.get_actor_location()}, shots {shots}, "
                f"rider health {stats.get_health()}, clip {animation.get_active_rider_animation()}"
            )
            if actions.get_loaded_rounds() == 0:
                yield from tap("R")
                for _ in range(52):
                    sample()
                    yield
                continue

            before_range = horizontal(target.get_actor_location() - rider.get_actor_location())
            if before_range < 360:
                # Roll back out of the charge, then set up the next shot at range.
                look_at(target.get_actor_location())
                player.simulate_key("S", True)
                try:
                    yield from tap("Q")
                    for _ in range(13):
                        sample()
                        yield
                finally:
                    player.simulate_key("S", False)
                    movement.stop_movement_immediately()
            before = sum(guard.get_health() for guard in guards)
            rounds = actions.get_loaded_rounds()
            for _ in range(16):
                aim(target)
                sample()
                yield
            strike_inputs += 1
            yield from tap("LeftMouseButton")
            for _ in range(29):
                if target.get_health() > 0:
                    aim(target)
                sample()
                yield
            shots += max(0, rounds - actions.get_loaded_rounds())
            hit = sum(guard.get_health() for guard in guards) < before
            damage_events += hit
            if not hit:
                # Close the distance or change the line of sight when a prop blocks the shot.
                travel = "W" if before_range >= 730 else "D"
                player.simulate_key(travel, True)
                try:
                    for _ in range(20):
                        look_at(target.get_actor_location())
                        sample()
                        yield
                finally:
                    player.simulate_key(travel, False)
                    movement.stop_movement_immediately()
        assert damage_events and shots, f"No weapon hits in {label}"
        moves = sorted(clip for clip in clips if not any(name in clip for name in ("Idle", "Patrol", "Walk", "Death", "Hit", "None")))
        assert moves, f"{label} enemies did not respond"
        result = {"starting_health": sorted(opening.values()), "input_attacks": strike_inputs, "shots": shots, "damage_events": damage_events,
                  "defeated": len(guards), "damage_taken": round(health_before - stats.get_health(), 2), "enemy_motions": moves}
        unreal.log(f"SOUTHEAST_COAST_TEST {label} {json.dumps(result)}")
        return result

    for site, expected in (("Fortress", [90, 145]), ("Village", [90, 160]), ("Cemetery", [145]), ("Arena", [90, 145, 160])):
        yield from until(lambda: sorted(guard.get_health() for guard in tagged(site)) == expected,
                         lambda: f"{site} did not initialize its guard roles")

    if section != "inland":
        pier = terrain_at + unreal.Vector(*layout["PIER"])
        assert trace(pier)[1] in tagged("Pier"), "The pier lacks walkable support"
        yield from settle(pier)
        yield from capture("pier", points["Landing"])
        yield from walk(unreal.Vector(points["Landing"].x, pier.y, pier.z), "pier abutment")
        for stop in ("Landing", "Harbor", "InnDoor", "Inn"):
            yield from walk(points[stop], stop, 92)
        yield from capture("inn", tagged("Hearth")[0].get_actor_location())
        yield from rest("Hearth", "Harbor Inn")
        yield from walk(points["Inn"], "common room", 80)
        yield from walk(points["InnDoor"], "inn exit", 100)
        yield from walk(points["Harbor"], "harbor road")
        results["harbor"] = {"walked_from_pier": True, "entered_and_left_inn": True, "resupply_hearth": True}
        yield from ready_rifle()

        arena_arch, = tagged("ArenaArchitecture")
        assert arena_arch.static_mesh_component.static_mesh.get_path_name().startswith("/Game/Gladiator_Arena/")
        approach = tagged("ArenaApproachMarker")[0].get_actor_location()
        entrance = tagged("ArenaEntryMarker")[0].get_actor_location()
        turn = at(layout["ARENA_ROAD"][1][0])
        yield from walk(turn, "arena road turn")
        yield from walk(approach, "arena approach", 100)
        yield from walk(entrance, "arena entrance", 125)
        trial, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornArenaTrial)
        assert trial.get_round() == 1 and not trial.is_cleared() and not tagged("ArenaReward")
        first = yield from fight("arena_round_one", tagged("Arena"), "arena-round-one")
        yield from until(lambda: trial.get_round() == 2 and len(tagged("ArenaReinforcement")) == 2,
                         "Arena reinforcements did not enter after the opening group")
        assert not tagged("ArenaReward")
        x, y = layout["ARENA"]
        yield from walk(at((x - 160, y + 460)), "second-round ring", 175)
        second = yield from fight("arena_round_two", tagged("ArenaReinforcement"), "arena-round-two")
        yield from until(lambda: trial.is_cleared() and len(tagged("ArenaReward")) == 1, "No arena clear reward")
        restored = yield from rest("ArenaReward", "arena winner's brazier", needs_heal=True)
        yield from walk(points["Arena"], "ring exit line", 140)
        yield from walk(entrance, "arena threshold", 100)
        yield from walk(approach, "road outside the arena", 100)
        results["arena"] = {"rounds": [first, second], "health_restored": restored, "walked_in_and_out": True}

    if section != "arena":
        if section == "inland":
            yield from settle(at(layout["ROUTE"][2][0]))
            yield from ready_rifle()
        else:
            yield from walk(turn, "road from arena")
            yield from walk(points["Harbor"], "harbor junction")
        for xy, _ in layout["ROUTE"][2:5]:
            yield from walk(at(xy), "fortress road", 180)
        results["fortress"] = yield from fight("fortress", tagged("Fortress"), "fortress-fight")
        yield from walk(points["Fortress"], "fortress gate line")
        for xy, _ in layout["ROUTE"][5:8]:
            yield from walk(at(xy), "mountain pass", 145, sprint=True)
        yield from walk(at(layout["SHRINE_PATH"][1][0]), "shrine hearth", 130)
        recovered = yield from rest("ShrineHearth", "Messenger's rest")
        yield from walk(points["Overlook"], "shrine overlook", 110)
        yield from capture("shrine-overlook", points["Harbor"])
        for xy, _ in reversed(layout["SHRINE_PATH"][0:2]):
            yield from walk(at(xy), "trail from overlook")
        results["shrine"] = {"walked_the_pass_and_overlook": True, "health_restored": recovered}
        unreal.log(f"SOUTHEAST_COAST_TEST shrine {json.dumps(results['shrine'])}")
        for xy, _ in layout["ROUTE"][8:10]:
            yield from walk(at(xy), "cursed village road", 180, sprint=True)
        results["village"] = yield from fight("cursed_village", tagged("Village"), "village-fight")
        yield from walk(points["Village"], "village departure")
        yield from walk(points["Cemetery"], "cemetery lane", 240)
        results["cemetery"] = yield from fight("cemetery", tagged("Cemetery"), "cemetery-fight")
        yield from walk(points["Cemetery"], "cemetery end of road", 120)
        assert stats.get_health() > 0

    teleport(player_spawn)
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
    (project / "Saved" / report_name).write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("SOUTHEAST_COAST_TEST " + json.dumps(results))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
