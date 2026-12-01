"""Drive the directed loadout swaps through real gamepad key events in PIE."""

import ast
import json
from math import sin
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal

PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
REPORT = {"passed": False, "transitions": {}}
SLOT = "ScalebornInventoryPIE"
TRANSITIONS = (
    ("SingleKatana", "Katana"), ("Katana", "GreatSword"), ("GreatSword", "Polearm"),
    ("Polearm", "DualDaggers"), ("SwordShield", "Axe"), ("Axe", "Hammer"), ("Hammer", "SingleKatana"),
    ("DualDaggers", "ChainKnives"), ("ChainKnives", "Bow"), ("Bow", "Pistol"), ("Pistol", "Rifle"),
    ("Shuriken", "Knife"), ("Staff", "SwordShield"), ("Knife", "Staff"),
    ("GreatSword", "ShatteredOath"), ("ShatteredOath", "Katana"),
)
if os.getenv("SCALEBORN_COMBO_OATH_ONLY"):
    TRANSITIONS = TRANSITIONS[-2:]


def save_report():
    name = os.getenv("SCALEBORN_QUICK_SWAP_REPORT", "gamepad_quick_swap.json")
    (PROJECT / "Saved" / name).write_text(json.dumps(REPORT, indent=2), encoding="utf-8")


def until(condition, seconds, error):
    deadline = monotonic() + seconds
    while not condition():
        assert monotonic() < deadline, error()
        yield


def wait(seconds):
    end = monotonic() + seconds
    while monotonic() < end:
        yield


def load_platform():
    path = PROJECT / "Scripts/test_rider_animation_catalog.py"
    parsed = ast.parse(path.read_text(encoding="utf-8-sig"))
    function, = [node for node in parsed.body if isinstance(node, ast.FunctionDef) and node.name == "platform"]
    scope = {"unreal": unreal}
    exec(compile(ast.Module(body=[function], type_ignores=[]), str(path), "exec"), scope)
    return scope["platform"]


def run():
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, 150, lambda: "PIE did not start")
    world = EDITOR.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), 90, lambda: "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    inventory = rider.get_component_by_class(unreal.InventoryComponent)
    yield from until(lambda: inventory.get_all_items(), 20, lambda: "Starter armory missing")
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) > 1.0, 30, lambda: "Beach start never initialized")
    streamer, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    yield from until(lambda: streamer.is_region_visible("NativeAmericanVillage"), 220,
                     lambda: streamer.get_streaming_status("NativeAmericanVillage"))
    yield from wait(2)
    stand = load_platform()(world)
    assert rider.set_actor_location_and_rotation(stand, unreal.Rotator(), False, True)
    player.set_control_rotation(unreal.Rotator())
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield from until(movement.is_moving_on_ground, 20, lambda: f"Training floor missing, Scarlett is at {rider.get_actor_location()}")
    statics = unreal.get_default_object(unreal.GameplayStatics)
    target_transform = unreal.Transform()
    target_transform.translation = stand + unreal.Vector(165.0, 0.0, 25.0)
    scaling = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
    target = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
        world, unreal.ScalebornPracticeTarget.static_class(), target_transform,
        unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scaling))
    statics.call_method("FinishSpawningActor", args=(target, target_transform, scaling))
    target_mesh = target.get_component_by_class(unreal.StaticMeshComponent)
    target_mesh.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    target_mesh.set_collision_profile_name("BlockAllDynamic")
    target.set_actor_scale3d(unreal.Vector(.55, 2.4, 3.0))
    camera = player.player_camera_manager

    def move_target():
        here = rider.get_actor_location()
        ahead = here + unreal.Vector(169.0, 25.0 * sin(monotonic() * 6.0), 45.0)
        target.set_actor_location(ahead, False, True)
        aim = unreal.MathLibrary.find_look_at_rotation(camera.get_camera_location(), ahead)
        player.set_control_rotation(aim)

    def track(seconds):
        end = monotonic() + seconds
        while monotonic() < end:
            move_target()
            yield

    def tap(key, elapsed=.065):
        player.simulate_key(key, True)
        yield from wait(elapsed)
        player.simulate_key(key, False)
        yield

    def assign(source, destination):
        assert player.set_quick_swap_slot(1, "None")
        assert player.set_quick_swap_slot(0, source)
        if str(actions.get_current_loadout()) != source:
            yield from tap("Gamepad_LeftShoulder")
            yield from until(lambda: str(actions.get_current_loadout()) == source, 7,
                             lambda: f"Normal swap did not equip {source}, current={actions.get_current_loadout()}")
        assert player.set_quick_swap_slot(1, destination)

    for source, destination in TRANSITIONS:
        if destination == "ShatteredOath":
            if unreal.GameplayStatics.does_save_game_exist(SLOT, 0):
                REPORT["oath_fixture"] = "Skipped to preserve the existing PIE save"
                break
            legacy = unreal.GameplayStatics.create_save_game_object(unreal.ScalebornOathProgress)
            legacy.set_editor_property("collected_mask", 31)
            legacy.set_editor_property("defeated_gates", {
                unreal.Name("Oath.Wreck"), unreal.Name("Oath.Cave"), unreal.Name("Oath.Keep"),
                unreal.Name("Oath.Desert"), unreal.Name("Oath.Volcano"),
            })
            assert unreal.GameplayStatics.save_game_to_slot(legacy, SLOT, 0)
            try:
                assert player.scaleborn_load(), "The older Oath fixture would not load"
            finally:
                assert unreal.GameplayStatics.delete_game_in_slot(SLOT, 0)
            assert player.get_oath_shard_count() == 5
            assert player.is_oath_route_unlocked("Oath.Keep") and player.is_oath_route_unlocked("Oath.Desert")
            yield from tap("O")
            yield from until(lambda: str(actions.get_current_loadout()) == "ShatteredOath", 8,
                             lambda: "The restored weapon could not be equipped manually")
            REPORT["oath_fixture"] = "Five legacy shards and both unlocked routes retained"

        movement.stop_movement_immediately()
        rider.set_actor_location_and_rotation(stand, unreal.Rotator(), False, True)
        player.set_control_rotation(unreal.Rotator())
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, 8, lambda: "Scarlett did not settle on the training floor")
        move_target()
        yield from assign(source, destination)
        source_hits = target.hits
        yield from tap("Gamepad_RightTrigger")
        deadline = monotonic() + 7.0
        while not actions.can_combo_to_quick_swap(destination):
            move_target()
            assert monotonic() < deadline, f"No combo window from {source}"
            yield
        source_clip = str(animation.get_active_rider_animation())
        yield from tap("Gamepad_LeftShoulder", .035)
        yield from until(lambda: str(actions.get_current_loadout()) == destination, 7,
                         lambda: f"Combo did not equip {destination} from {source}")
        follow_up = str(animation.get_active_rider_animation())
        assert follow_up not in ("None", source_clip), f"{source} → {destination}: missing follow-up after {source_clip}"
        detail = {"source_clip": source_clip, "follow_up": follow_up}
        follow_up_hits = target.hits
        rounds = actions.get_loaded_rounds()
        yield from track(.9)
        detail["source_hits"] = follow_up_hits - source_hits
        detail["follow_up_hits"] = target.hits - follow_up_hits
        if destination in ("Pistol", "Rifle"):
            assert actions.get_loaded_rounds() < rounds, f"{destination} follow-up did not fire"
            detail["rounds_spent"] = rounds - actions.get_loaded_rounds()
        REPORT["transitions"][f"{source} → {destination}"] = detail
        save_report()
        unreal.log(f"QUICK_SWAP_TEST {source} -> {destination}: {detail}")
        yield from wait(.75)

    REPORT["passed"] = len(REPORT["transitions"]) == len(TRANSITIONS) and all(
        detail["follow_up_hits"] > 0 for detail in REPORT["transitions"].values())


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
    save_report()
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
save_report()
handle = unreal.register_slate_post_tick_callback(tick)
