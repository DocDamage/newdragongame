"""Visit the two authored Fab locations through Scarlett's normal input."""

import json
from math import atan2, degrees
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
REPORT = {"passed": False, "checks": [], "entrances": {}}
SELECTION = os.environ.get("SCALEBORN_FAB_TEST", "both")
assert SELECTION in {"both", "home", "temple"}, SELECTION
REPORT_NAME = "fab_locations" if SELECTION == "both" else f"fab_{SELECTION}"


def checked(message):
    REPORT["checks"].append(message)
    unreal.log(f"SCALEBORN FAB LOCATIONS: {message}")


def until(condition, message, timeout=50):
    deadline = monotonic() + timeout
    while not condition():
        assert monotonic() < deadline, message
        yield


def frames(count):
    for _ in range(count):
        yield


def run():
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE did not start", 180)
    world = EDITOR.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    half = rider.capsule_component.get_scaled_capsule_half_height()

    def actors(tag):
        return unreal.GameplayStatics.get_all_actors_with_tag(world, tag)

    def place(point, yaw=0):
        rider.set_actor_location(point, sweep=False, teleport=True)
        rotation = unreal.Rotator(yaw=yaw)
        rider.set_actor_rotation(rotation, True)
        player.set_control_rotation(rotation)
        movement.stop_movement_immediately()
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)

    def settle(point, yaw=0):
        place(point + unreal.Vector(0, 0, half + 9), yaw)
        yield from until(movement.is_moving_on_ground, f"No walkable floor at {point}")
        assert abs(rider.get_actor_location().z - point.z - half) < 55, rider.get_actor_location()

    def tap(key):
        player.simulate_key(key, True)
        yield from frames(3)
        player.simulate_key(key, False)
        yield from frames(3)

    def chord(modifier, key):
        player.simulate_key(modifier, True)
        try:
            yield from frames(3)
            yield from tap(key)
        finally:
            player.simulate_key(modifier, False)

    def walk_until(condition, message):
        player.simulate_key("W", True)
        try:
            yield from until(condition, message, 25)
        except AssertionError as error:
            raise AssertionError(f"{message} at {rider.get_actor_location()}") from error
        finally:
            player.simulate_key("W", False)
        movement.stop_movement_immediately()

    def enter(exterior_tag, floor_tag, title):
        yield from until(lambda: actors(exterior_tag), f"No entrance for {title}", 360)
        door, = actors(exterior_tag)
        outward = door.get_actor_forward_vector()
        at = door.get_actor_location()
        REPORT["entrances"][title] = at.to_tuple()
        yield from settle(at + outward * 145, degrees(atan2(-outward.y, -outward.x)))
        yield from until(lambda: title in player.get_traversal_prompt(), f"No entrance prompt for {title}")
        yield from tap("E")
        yield from until(lambda: actors(floor_tag) and abs(rider.get_actor_location().z - at.z) > 4000,
                         f"Entrance did not transport Scarlett to {title}", 180)
        yield from until(movement.is_moving_on_ground, f"Arrival floor is missing in {title}")
        checked(f"{title} opens via E and lands on a walkable floor")
        return door

    def leave(door, destination):
        exits = actors("ScalebornLocationExit")
        exit_marker = min(exits, key=lambda actor: (actor.get_actor_location() - rider.get_actor_location()).length())
        yield from settle(exit_marker.get_actor_location())
        yield from until(lambda: destination in player.get_traversal_prompt(), f"No exit prompt for {destination}")
        yield from tap("E")
        yield from until(lambda: (rider.get_actor_location() - door.get_actor_location()).length() < 320,
                         f"Exit did not return Scarlett to {destination}")
        yield from until(movement.is_moving_on_ground, f"Scarlett did not land at {destination}")
        checked(f"Exit returns to {destination}")

    if SELECTION in {"both", "home"}:
        home = yield from enter("ScalebornHomeEntrance", "ScalebornHomeFloor", "Scarlett's home")
        front_x = rider.get_actor_location().x
        yield from walk_until(lambda: rider.get_actor_location().x < front_x - 125,
                              "Scarlett could not walk from the porch into the house")
        checked("Scarlett walks through the front door into the house")
        crops = actors("ScalebornHomeHyperFarmSite")
        assert len(crops) == 2
        crop = max(crops, key=lambda actor: actor.get_actor_location().x)
        yield from settle(crop.get_actor_location() + unreal.Vector(0, 82, 0), -90)
        yield from until(lambda: "Plant blackberry" in player.get_traversal_prompt(), "Missing Hyper planting prompt")
        yield from tap("E")
        yield from until(crop.get_vendor_actor, "The Hyper Farming actor did not spawn")
        assert crop.get_vendor_actor().get_class().get_name() == "BP_Farming_Bush_C"
        yield from until(lambda: "Water crop" in player.get_traversal_prompt(), "The Hyper crop cannot be watered")
        yield from tap("E")
        yield from until(lambda: "Crop is growing" in player.get_traversal_prompt(), "The Hyper crop did not take water")
        yield from until(lambda: "Harvest crop" in player.get_traversal_prompt(), "The Hyper crop did not mature", 120)
        yield from tap("E")
        yield from until(lambda: "Harvest crop" not in player.get_traversal_prompt(), "Harvest did not advance the Hyper crop")
        checked("Hyper Farming grows, waters and harvests the porch berry crop")

        bay = min(actors("ScalebornHomeHyperBuildSite"), key=lambda actor: actor.get_actor_location().y)
        yield from settle(bay.get_actor_location() - unreal.Vector(0, 100, 0), 90)
        yield from until(lambda: "Build growing plot" in player.get_traversal_prompt(), "No Hyper construction prompt")
        yield from chord("LeftShift", "E")
        yield from until(lambda: "Build timber foundation" in player.get_traversal_prompt(), "Building piece did not change")
        yield from tap("E")
        yield from until(bay.get_vendor_actor, "The Hyper Building component did not place its foundation")
        piece = bay.get_vendor_actor()
        assert piece.get_class().get_name() == "BP_Buildable_Foundation_C"
        assert any(component.get_editor_property("static_mesh") for component in piece.get_components_by_class(unreal.StaticMeshComponent))
        yield from settle(bay.get_actor_location() - unreal.Vector(0, 100, 0), 90)
        yield from until(lambda: "Rotate" in player.get_traversal_prompt(), "The placed Hyper piece cannot be selected")
        old_yaw = piece.get_actor_rotation().yaw
        yield from tap("E")
        new_yaw = piece.get_actor_rotation().yaw
        assert abs(unreal.MathLibrary.normalized_delta_rotator(piece.get_actor_rotation(), unreal.Rotator(yaw=old_yaw)).yaw) > 89, (old_yaw, new_yaw)
        yield from chord("LeftControl", "E")
        yield from until(lambda: not bay.get_vendor_actor(), "The Hyper foundation could not be dismantled")
        checked("Hyper Building selects, places, rotates and dismantles a timber foundation")
        for label, class_name in (("timber railing", "BP_Buildable_Railing_C"),
                                  ("growing plot", "BP_Buildable_Growing_Plot_Small_C")):
            yield from chord("LeftShift", "E")
            yield from until(lambda: f"Build {label}" in player.get_traversal_prompt(), f"Cannot select the {label}")
            yield from tap("E")
            yield from until(bay.get_vendor_actor, f"Hyper Building did not place the {label}")
            assert bay.get_vendor_actor().get_class().get_name() == class_name
            yield from chord("LeftControl", "E")
            yield from until(lambda: not bay.get_vendor_actor(), f"Hyper Building did not dismantle the {label}")
        checked("The Hyper timber railing and growing plot can also be placed and dismantled")

        hearth, = actors("ScalebornHomeHearth")
        yield from settle(hearth.get_actor_location() - unreal.Vector(55, 17, 0), 17)
        stats = player.get_fab_gameplay()
        unreal.GameplayStatics.apply_damage(rider, 12, None, None, None)
        assert stats.get_health() < stats.get_max_health(), "Rider health did not decrease"
        yield from until(lambda: "Rest by the hearth" in player.get_traversal_prompt(), "The hearth is out of reach")
        yield from tap("E")
        yield from until(lambda: stats.get_health() == stats.get_max_health(), "Resting at the hearth did not heal Scarlett")
        checked("E at the hearth restores health")
        yield from leave(home, "Pirate Beach")

    if SELECTION == "home":
        REPORT["passed"] = True
        return

    unreal.SystemLibrary.execute_console_command(world, "s.LevelStreamingActorsUpdateTimeLimit 50")
    unreal.SystemLibrary.execute_console_command(world, "s.LevelStreamingComponentsRegistrationGranularity 100")
    unreal.SystemLibrary.execute_console_command(world, "s.AsyncLoadingTimeLimit 40")
    place(unreal.Vector(562000, 275000, 17300))
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    yield from until(lambda: regions.is_region_visible("VolcanoLand"), "VolcanoLand did not finish streaming", 360)
    temple = yield from enter("ScalebornTempleEntrance", "ScalebornTempleFloor", "Roman Volcanic Temple")
    vestibule = rider.get_actor_location()
    yield from walk_until(lambda: rider.get_actor_location().x > vestibule.x + 615,
                          "Scarlett could not walk through the entrance vault into the gallery")
    checked("Scarlett can walk from the vestibule through the inner arch into the gallery")
    guard, = actors("ScalebornTempleShield")
    archer, = actors("ScalebornTempleArcher")
    seal, = actors("ScalebornTempleSeal")
    assert guard.get_beach_role() == unreal.ScalebornBeachRole.SHIELD
    assert archer.get_beach_role() == unreal.ScalebornBeachRole.ARCHER
    assert seal.get_actor_enable_collision(), "The sanctum started unlocked"
    for enemy in (guard, archer):
        before = enemy.get_health()
        assert before > 0
        unreal.GameplayStatics.apply_damage(enemy, before + 100, player, rider, unreal.ScalebornGuardBreakDamage)
        yield from until(lambda: enemy.get_health() <= 0, f"{enemy.get_name()} did not take lethal damage")
        if enemy == guard:
            yield from frames(12)
            assert seal.get_actor_enable_collision(), "The seal opened with one guard alive"
    seal_site, = actors("ScalebornTempleHyperSite")
    yield from settle(seal_site.get_actor_location() - unreal.Vector(110, 0, 0))
    yield from until(lambda: "Pick the sanctum lock" in player.get_traversal_prompt(),
                     "Defeating both guards did not make the Hyper lock available")
    assert seal.get_actor_enable_collision(), "Beating the guards bypassed the lock"
    yield from tap("E")
    yield from until(seal_site.get_vendor_actor, "The Hyper Lockpicking minigame did not start")
    lock = seal_site.get_vendor_actor()
    assert lock.get_class().get_name() == "BP_LockPick_Medieval_01_C"
    assert lock.get_editor_property("Mini Game Widget"), "The Hyper lock did not create its puzzle overlay"
    yield from tap("Escape")
    yield from until(lambda: not seal_site.get_vendor_actor(), "Cancel left the minigame active")
    assert seal.get_actor_enable_collision(), "Cancel unlocked the sanctum"
    checked("Esc closes the Hyper overlay and keeps the seal locked")
    yield from tap("E")
    yield from until(seal_site.get_vendor_actor, "The canceled lock could not be retried")
    lock = seal_site.get_vendor_actor()
    solution = lock.get_editor_property("Pick Range Solution")
    lower = solution.get_editor_property("PositionA_2_98C25D904DF6617C5C0D24B733C0CF94")
    upper = solution.get_editor_property("PositionB_4_B965448245FBD33121E3DBB08B2D3EE6")
    assert upper > lower, "Hyper Lockpicking did not generate a solution"
    aim = (lower + upper) * 0.5
    starting_position = lock.get_editor_property("Prong Position")
    for nudge in (unreal.Vector2D(0.5, 0), unreal.Vector2D(0, 0.5)):
        player.simulate_mouse_motion(nudge)
        yield from frames(2)
        change = lock.get_editor_property("Prong Position") - starting_position
        if abs(change) > 0.000001:
            break
    else:
        raise AssertionError("The Hyper pick never responded to its rotation input action")
    for _ in range(160):
        position = lock.get_editor_property("Prong Position")
        difference = aim - position
        if abs(difference) < 0.009:
            break
        gain = max(-4.0, min(4.0, difference / change))
        player.simulate_mouse_motion(nudge * gain)
        yield from frames(2)
    else:
        raise AssertionError(f"Hyper pick did not rotate into range. Position {position:.3f}, target {aim:.3f}")
    player.simulate_key("LeftMouseButton", True)
    try:
        yield from until(lambda: not seal.get_actor_enable_collision(), "Solving the Hyper lock did not open the sanctum", 35)
    finally:
        player.simulate_key("LeftMouseButton", False)
    checked("The real Hyper Lockpicking minigame cancels, retries, and releases the sanctum on success")
    yield from walk_until(lambda: rider.get_actor_location().x > vestibule.x + 1860,
                          "The opened seal did not give Scarlett a walkable passage into the sanctum")
    checked("Scarlett can walk through the opened seal into the sanctum")
    yield from leave(temple, "VolcanoLand")
    REPORT["passed"] = True


test = run()


def tick(_dt):
    try:
        next(test)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
        unreal.log_error(REPORT["error"])
    (PROJECT / "Saved" / f"{REPORT_NAME}_playtest.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    if EDITOR.get_game_world():
        LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
