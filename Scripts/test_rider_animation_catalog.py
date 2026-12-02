"""Play every deployed Scarlett animation through the in-game catalog's playback path."""

import ast
from collections import Counter
import json
import math
from pathlib import Path
from time import monotonic
import traceback

import unreal


project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
output = project / "Saved/rider_animation_catalog_playtest.json"
report = {"checks": {}, "played": [], "failures": {}}


def until(condition, failure, timeout=40):
    limit = monotonic() + timeout
    while not condition():
        if monotonic() >= limit:
            raise AssertionError(failure)
        yield


def frames(count):
    for _ in range(count):
        yield


def save():
    output.write_text(json.dumps(report, indent=2), encoding="utf-8")


def platform(world, pitch=0.0, static_floor=False):
    statics = unreal.get_default_object(unreal.GameplayStatics)
    transform = unreal.Transform()
    transform.translation = unreal.Vector(4500, 0, 6000)
    transform.rotation = unreal.Rotator(pitch=pitch).quaternion()
    scaling = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
    floor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
        world, unreal.StaticMeshActor.static_class(), transform,
        unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scaling))
    statics.call_method("FinishSpawningActor", args=(floor, transform, scaling))
    mesh = floor.static_mesh_component
    mesh.set_mobility(unreal.ComponentMobility.MOVABLE)
    mesh.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    mesh.set_collision_profile_name("BlockAll")
    floor.set_actor_scale3d(unreal.Vector(48, 48, 1))
    if static_floor:
        mesh.set_mobility(unreal.ComponentMobility.STATIC)
    return unreal.Vector(4500, 0, 6150)


def mount(world, player, rider):
    # Reuse the same real mounting setup as the dragon swim recorder.
    recorder = project / "Scripts/record_dragon_swim.py"
    tree = ast.parse(recorder.read_text(encoding="utf-8-sig"))
    helper = next(node for node in tree.body if isinstance(node, ast.FunctionDef) and node.name == "mount")
    dragon = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")[0]
    mount_log = {}
    scope = {
        "G": {"pc": player, "rider": rider, "dragon": dragon},
        "frames": frames, "log": mount_log, "unreal": unreal, "math": math,
    }
    exec(compile(ast.Module(body=[helper], type_ignores=[]), str(recorder), "exec"), scope)
    yield from scope["mount"]()
    return dragon


def run():
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not start", 120)
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    initial_rider_location = rider.get_actor_location()
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    start = platform(world)

    def reset():
        actions.stop_catalog_animation()
        movement.stop_movement_immediately()
        rider.set_actor_location(start, False, True)
        rider.set_actor_rotation(unreal.Rotator(), True)
        player.set_control_rotation(unreal.Rotator())
        yield from until(movement.is_moving_on_ground, "Scarlett did not settle on the platform")
        yield from frames(4)

    def tap(key):
        player.simulate_key(key, True)
        yield
        player.simulate_key(key, False)
        yield

    def active():
        return str(actions.get_active_catalog_animation())

    def equipment(name, component_type=unreal.StaticMeshComponent):
        return next((child for child in rider.get_components_by_class(component_type) if child.get_name() == name), None)

    yield from reset()
    ids = player.get_rider_animation_catalog()
    assert ids and set(ids) == set(animation.get_rider_animation_ids()), "The browser did not expose the full rider catalog"
    assert len(ids) == len(set(ids)), "The browser included duplicate IDs"
    report["total"] = len(ids)

    yield from tap("F2")
    assert player.is_rider_animation_browser_open(), "F2 did not open the browser"
    test_clip = "Fab/Paragon/Salute"
    assert player.play_rider_catalog_animation(test_clip), test_clip
    assert not player.is_rider_animation_browser_open() and active() == test_clip
    yield from tap("Q")
    assert active() != test_clip, "Cancel did not release Scarlett"
    yield from tap("F3")
    assert active() == test_clip, "F3 did not replay the last selection"
    yield from tap("F3")
    assert active() != test_clip, "F3 did not stop the current library animation"
    assert not player.play_rider_catalog_animation("Missing/RiderTestAsset")
    assert player.play_rider_catalog_animation(test_clip)
    yield from until(lambda: active() != test_clip, "Playback did not release Scarlett when the clip finished")
    report["checks"]["open_play_replay_cancel"] = True
    save()

    for index, clip in enumerate(ids):
        name = str(clip)
        if index % 35 == 0:
            yield from reset()
        if not player.play_rider_catalog_animation(clip):
            report["failures"][name] = "Could not start"
            continue
        if active() != name:
            report["failures"][name] = f"Started but reported {active()}"
        else:
            yield
            if active() == name:
                report["played"].append(name)
            else:
                report["failures"][name] = f"Interrupted on first tick by {animation.get_active_rider_animation()}"
        actions.stop_catalog_animation()
        if index % 100 == 99:
            save()
            unreal.log(f"RIDER CATALOG PLAYTEST {index + 1}/{len(ids)} checked")
    report["by_group"] = dict(Counter(name.split("/")[0] if "/" in name else "Locomotion" for name in report["played"]))
    save()

    yield from reset()
    assert player.play_rider_catalog_animation("Fishing/A_Cast1Var1")
    rod = equipment("MixamoRightProp")
    assert rod and rod.is_visible() and rod.get_editor_property("static_mesh"), "The fishing cast did not show the rod"
    yield from tap("Q")
    assert not rod.is_visible(), "The temporary fishing rod remained after cancelling"
    assert player.play_rider_catalog_animation("Mixamo/Sword_And_Shield/Sword_And_Shield_Slash")
    assert rod.is_visible() and equipment("MixamoLeftProp").is_visible(), "The sword-and-shield animation lost its props"
    actions.stop_catalog_animation()
    spear_id = next(clip for clip in ids if str(clip).startswith("Weapons/SpearProp/"))
    assert player.play_rider_catalog_animation(spear_id)
    spear = equipment("SpearAnimationPreview", unreal.SkeletalMeshComponent)
    assert spear and spear.is_visible(), "The spear-only sequence did not animate its skeletal prop"
    actions.stop_catalog_animation()
    assert not spear.is_visible(), "The spear prop remained after stopping"
    report["checks"]["fishing_mixamo_and_spear_props"] = True

    rider.set_actor_location(unreal.Vector(-14500, -1800, 120), False, True)
    yield from until(movement.is_swimming, "Scarlett did not enter Pirate Bay")
    swim = "Mixamo/Swimming/Swimming"
    if swim not in {str(clip) for clip in ids}:
        swim = next(str(clip) for clip in ids if str(clip).startswith("Mixamo/Swimming/"))
    assert player.play_rider_catalog_animation(swim), swim
    yield from frames(4)
    assert movement.is_swimming() and active() == swim, "Swimming interrupted catalog playback"
    actions.stop_catalog_animation()
    report["checks"]["play_while_swimming"] = swim

    rider.set_actor_location(initial_rider_location, False, True)
    yield from until(movement.is_moving_on_ground, "Scarlett could not return to land")
    yield from frames(8)
    dragon = yield from mount(world, player, rider)
    mounted = "Riding/Rider_Idle_Animations/AS_Looking_Around"
    assert player.is_controlling_dragon() and animation.is_seated()
    assert player.play_rider_catalog_animation(mounted)
    yield from frames(4)
    assert active() == mounted and rider.get_attach_parent_actor() == dragon
    actions.stop_catalog_animation()
    assert animation.is_seated(), "Stopping playback dismounted Scarlett"
    report["checks"]["play_while_mounted"] = mounted

    assert not report["failures"], f"{len(report['failures'])} catalog clips failed playback"
    assert len(report["played"]) == report["total"]


run_test = run()
world_time = None
running_step = False


def step(_):
    global world_time, running_step
    if running_step:
        return
    world = editor.get_game_world()
    if world:
        current_time = unreal.GameplayStatics.get_time_seconds(world)
        if current_time == world_time:
            return
        world_time = current_time
    running_step = True
    try:
        next(run_test)
        return
    except StopIteration:
        report["passed"] = True
    except Exception:
        report["passed"] = False
        report["error"] = traceback.format_exc()
        unreal.log_error(report["error"])
    finally:
        running_step = False
    save()
    unreal.log("RIDER CATALOG PLAYTEST " + ("PASS" if report["passed"] else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(step)
