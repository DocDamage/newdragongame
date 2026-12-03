"""Exercise Scarlett-to-dragon input changes through simulated gamepad events."""

import ast
import json
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
MAP = unreal.ScalebornWorldMapLibrary
REPORT = {"passed": False, "checks": []}
REPORT_PATH = Path(os.environ.get("SCALEBORN_GAMEPAD_REPORT", PROJECT / "Saved/gamepad_dragon.json"))


def save():
    REPORT_PATH.write_text(json.dumps(REPORT, indent=2), encoding="utf-8")


def until(condition, seconds, error):
    deadline = monotonic() + seconds
    while not condition():
        assert monotonic() < deadline, error
        yield


def wait(seconds):
    end = monotonic() + seconds
    while monotonic() < end:
        yield


def check(name):
    REPORT["checks"].append(name)
    save()
    unreal.log("GAMEPAD_DRAGON_TEST " + name)


def verify_mounted_magic(world, player, rider, animation, tap):
    REPORT["mounted_magic"] = []
    yield from tap("Gamepad_DPad_Right")
    for strength, intelligence, expected in ((20, 10, 32.0), (20, 30, 44.8), (30, 30, 44.8)):
        unreal.SystemLibrary.execute_console_command(
            world, f"scaleborn.TestMountedMagicStats {strength} {intelligence}", player)
        targets = unreal.GameplayStatics.get_all_actors_with_tag(world, "QA.MountedMagicTarget")
        assert len(targets) == 1, "The fixture did not spawn one mounted spell target"
        target = targets[0]
        hits = []

        def record_damage(victim, amount, damage_type, instigator, causer):
            hits.append({"damage": amount, "player_instigator": instigator == player, "rider_causer": causer == rider})

        delegate = target.on_take_any_damage
        delegate.add_callable_unique(record_damage)
        try:
            yield from tap("Gamepad_RightTrigger")
            clip = str(animation.get_active_rider_animation())
            assert clip.startswith("Riding/Magic/AS_Attack_"), f"RT played {clip} instead of mounted magic"
            yield from until(lambda: bool(hits), 6, "The mounted spell did not hit the target")
            yield from until(lambda: not str(animation.get_active_rider_animation()).startswith("Riding/Magic/"),
                             8, "The mounted spell animation did not finish")
            REPORT["mounted_magic"].append(dict(strength=strength, intelligence=intelligence, clip=clip,
                                                expected=expected, hits=hits, target_hits=target.hits))
            save()
        finally:
            delegate.remove_callable(record_damage)
            target.destroy_actor()
        yield from wait(.45)
    for case in REPORT["mounted_magic"]:
        hits = case["hits"]
        assert len(hits) == case["target_hits"] == 1, case
        assert hits[0]["player_instigator"] and hits[0]["rider_causer"], case
        assert abs(hits[0]["damage"] - case["expected"]) < .05, case
    check("Mounted magic used only its Casting multiplier and dealt one attributed hit per cast")
    REPORT["passed"] = True


def run():
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, 150, "PIE did not start")
    world = EDITOR.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), 90, "Scarlett did not spawn")
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) > 1.0, 30, "Beach start never initialized")
    streamer, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    yield from until(lambda: streamer.is_region_visible("NativeAmericanVillage"), 220, "The neighboring region did not stream")
    yield from wait(2)
    rider = player.get_controlled_pawn()
    dragon, = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")
    rider_movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    dragon_movement = dragon.get_component_by_class(unreal.CharacterMovementComponent)
    platform_source = PROJECT / "Scripts/test_rider_animation_catalog.py"
    helpers = ast.parse(platform_source.read_text(encoding="utf-8-sig"))
    method, = [item for item in helpers.body if isinstance(item, ast.FunctionDef) and item.name == "platform"]
    fixture = {"unreal": unreal}
    exec(compile(ast.Module(body=[method], type_ignores=[]), str(platform_source), "exec"), fixture)
    platform = fixture["platform"](world)
    dragon_height = dragon.capsule_component.get_scaled_capsule_half_height()
    dragon_at = platform + unreal.Vector(0, 0, dragon_height - 76)

    def settle_dragon():
        assert dragon.set_actor_location_and_rotation(dragon_at, unreal.Rotator(), False, True)
        dragon_movement.stop_movement_immediately()
        dragon_movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        yield
        assert dragon_movement.is_moving_on_ground(), f"Dragon left the fixture at {dragon.get_actor_location()}"

    yield from settle_dragon()

    def tap(key, seconds=.10):
        player.simulate_key(key, True)
        yield from wait(seconds)
        player.simulate_key(key, False)
        yield from wait(.09)

    def observe_press(key, condition, label, hold=.1):
        player.simulate_key(key, True)
        seen = False
        deadline = monotonic() + hold
        while monotonic() < deadline:
            seen |= condition()
            yield
        player.simulate_key(key, False)
        deadline = monotonic() + 6.0
        while not seen and monotonic() < deadline:
            seen = condition()
            yield
        if seen:
            check(label)
        else:
            REPORT.setdefault("input_errors", []).append(label)
            save()
        return seen

    def approach(spot):
        direction = unreal.MathLibrary.find_look_at_rotation(spot, dragon.get_actor_location())
        assert rider.set_actor_location_and_rotation(spot, direction, False, True)
        player.set_control_rotation(direction)
        rider_movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(rider_movement.is_moving_on_ground, 8, "Couldn't stand beside the dragon")

    start_offset = dragon.get_actor_transform().transform_location(unreal.Vector(60, 420, 0))
    hit = unreal.SystemLibrary.line_trace_single_for_objects(
        world, start_offset + unreal.Vector(0, 0, 1200), start_offset - unreal.Vector(0, 0, 1200),
        [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [rider, dragon], unreal.DrawDebugTrace.NONE, True)
    assert hit, "No ground beside the dragon"
    point = hit.to_tuple()[4] + unreal.Vector(0, 0, rider.capsule_component.get_scaled_capsule_half_height() + 12)
    yield from approach(point)
    yield from tap("Gamepad_FaceButton_Top")
    yield from until(player.is_controlling_dragon, 20, "Y didn't mount the dragon")
    check("Y mounted and switched input contexts")

    actions = dragon.get_component_by_class(unreal.ScalebornDragonActionComponent)
    flight = dragon.get_component_by_class(unreal.ScalebornFlightAnimComponent)
    scarlett = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    yield from until(dragon_movement.is_moving_on_ground, 10, "Dragon left its footing during the mount")
    assert animation.is_seated() and rider.get_attach_parent_actor() == dragon
    yield from until(lambda: not animation.is_ride_transition_active(), 12, "Mount transition remained active")
    yield from wait(.8)

    if os.environ.get("SCALEBORN_MOUNTED_MAGIC") == "1":
        yield from verify_mounted_magic(world, player, rider, animation, tap)
        return

    assert player.set_quick_swap_slot(1, "None")
    assert player.set_quick_swap_slot(0, "Pistol")
    yield from tap("Gamepad_DPad_Right")
    yield from tap("Gamepad_LeftShoulder")
    try:
        yield from until(lambda: str(scarlett.get_current_loadout()) == "Pistol", 10, "Saddle swap did not equip the pistol")
        rounds = scarlett.get_loaded_rounds()
        yield from tap("Gamepad_RightTrigger")
        yield from until(lambda: scarlett.get_loaded_rounds() == rounds - 1, 12, "RT did not fire from the saddle")
        check("Saddle combat switched weapons and spent a pistol round")
    except AssertionError as exc:
        REPORT.setdefault("input_errors", []).append(str(exc))
        REPORT["saddle_state"] = {"loadout": str(scarlett.get_current_loadout()), "seated": animation.is_seated(),
                                  "mode": str(dragon_movement.movement_mode), "attached": rider.get_attach_parent_actor() == dragon}
        save()
    yield from tap("Gamepad_DPad_Right")

    yield from observe_press("Gamepad_RightTrigger", lambda: "Bite" in str(actions.get_current_action()),
                             "RT triggered a ground bite", .40)
    actions.stop_action(.1)
    yield from wait(.6)
    yield from observe_press("Gamepad_FaceButton_Left", lambda: "Claw" in str(actions.get_current_action()),
                             "X triggered a ground claw strike")
    actions.stop_action(.1)
    yield from wait(.6)

    yield from tap("Gamepad_Special_Left")
    yield from until(lambda: MAP.is_world_map_open(world), 10, "View did not open the map")
    prior = str(actions.get_current_action())
    yield from tap("Gamepad_RightTrigger")
    assert str(actions.get_current_action()) == prior, "RT attacked underneath the open map"
    MAP.set_world_map_open(world, False)
    check("View opened the map and attack stayed suppressed")

    yield from tap("Semicolon")
    yield from until(lambda: MAP.is_world_map_open(world), 10, "Semicolon did not open the mounted map")
    prior = str(actions.get_current_action())
    yield from tap("Gamepad_RightTrigger")
    assert str(actions.get_current_action()) == prior, "RT attacked underneath the semicolon-opened map"
    yield from tap("Semicolon")
    yield from until(lambda: not MAP.is_world_map_open(world), 10, "Semicolon did not close the mounted map")
    check("Semicolon opened and closed the map and attack stayed suppressed")

    yield from wait(.45)
    assert not unreal.GameplayStatics.is_game_paused(world), "Closing View left the world paused"
    actions.stop_action(.1)
    try:
        yield from settle_dragon()
        did_take_off = yield from observe_press("Gamepad_FaceButton_Bottom", dragon_movement.is_flying, "A took off from land", .2)
        if did_take_off:
            yield from wait(2.5)
            assert dragon.set_actor_location(dragon_at + unreal.Vector(0, 0, 475), False, True)
            dragon_movement.stop_movement_immediately()
            player.simulate_key("Gamepad_LeftTrigger", True)
            try:
                yield from observe_press("Gamepad_FaceButton_Right", dragon_movement.is_moving_on_ground, "B landed the dragon", 3.0)
            finally:
                player.simulate_key("Gamepad_LeftTrigger", False)
        else:
            unreal.log_warning(f"GAMEPAD_DRAGON_TEST take-off state: {dragon_movement.movement_mode}, action {actions.get_current_action()}, location {dragon.get_actor_location()}")
    except AssertionError as exc:
        REPORT.setdefault("input_errors", []).append(str(exc))
        save()

    dragon.set_actor_location(unreal.Vector(-14500, -1800, 140), False, True)
    dragon_movement.stop_movement_immediately()
    dragon_movement.set_movement_mode(unreal.MovementMode.MOVE_SWIMMING)
    yield from until(dragon_movement.is_swimming, 10, "Couldn't get the dragon into water")
    player.simulate_key("Gamepad_FaceButton_Right", True)
    try:
        yield from until(flight.is_underwater, 12, "B did not dive")
    finally:
        player.simulate_key("Gamepad_FaceButton_Right", False)
    check("B entered the underwater context")
    player.simulate_key("Gamepad_FaceButton_Bottom", True)
    try:
        yield from until(lambda: not flight.is_underwater(), 12, "A did not return to the surface")
    finally:
        player.simulate_key("Gamepad_FaceButton_Bottom", False)
    check("A resurfaced the dragon")
    yield from wait(.5)
    yield from observe_press("Gamepad_FaceButton_Bottom", dragon_movement.is_flying, "A took off from the water", .2)
    REPORT["passed"] = not REPORT.get("input_errors")


sequence = run()


def tick(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
        unreal.log_error(REPORT["error"])
    save()
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
save()
handle = unreal.register_slate_post_tick_callback(tick)
