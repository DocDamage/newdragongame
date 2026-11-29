"""Exercise each Mixamo clip using the rider's actual browsing and playback keys."""
import json
from pathlib import Path
from time import monotonic
import traceback

import unreal


levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
manifest = json.loads((project / "Saved/mixamo_animations.json").read_text(encoding="utf-8"))
report = {"groups": {}, "checks": {}}
output = project / "Saved/mixamo_playtest.json"


def save():
    output.write_text(json.dumps(report, indent=2), encoding="utf-8")


def ticks(count):
    for _ in range(count):
        yield


def until(predicate, failure, timeout=20):
    limit = monotonic() + timeout
    while monotonic() < limit:
        if predicate():
            return
        yield
    raise AssertionError(failure)


def run():
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not start", 120)
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(player.get_controlled_pawn, "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    statics = unreal.get_default_object(unreal.GameplayStatics)
    transform = unreal.Transform()
    transform.translation = unreal.Vector(4500, 0, 6000)
    scale = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
    floor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
        world, unreal.StaticMeshActor.static_class(), transform,
        unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale))
    statics.call_method("FinishSpawningActor", args=(floor, transform, scale))
    floor.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    floor.static_mesh_component.set_collision_profile_name("BlockAll")
    floor.set_actor_scale3d(unreal.Vector(48, 48, 1))
    start = unreal.Vector(4500, 0, 6150)

    def reset():
        movement.stop_movement_immediately()
        rider.set_actor_location(start, False, True)
        player.set_control_rotation(unreal.Rotator())
        rider.set_actor_rotation(unreal.Rotator(), True)
        yield from until(movement.is_moving_on_ground, "Scarlett did not settle on the platform")
        yield from ticks(12)

    def tap(key, *modifiers):
        for modifier in modifiers:
            player.simulate_key(modifier, True)
        player.simulate_key(key, True)
        yield
        player.simulate_key(key, False)
        for modifier in reversed(modifiers):
            player.simulate_key(modifier, False)
        yield

    def selected():
        return str(actions.get_selected_mixamo_animation())

    def playing():
        return str(animation.get_active_rider_animation())

    def prop(name):
        return next((item for item in rider.get_components_by_class(unreal.StaticMeshComponent)
                     if item.get_name() == name), None)

    expected = set(manifest["entries"])
    registered = {str(clip) for clip in animation.get_rider_animation_ids() if str(clip).startswith("Mixamo/")}
    assert registered == expected, (sorted(expected - registered), sorted(registered - expected))
    report["checks"]["catalog_matches_sources"] = len(registered)
    visited = set()
    for _ in manifest["groups"]:
        yield from reset()
        yield from tap("F8", "LeftControl")
        group = selected().split("/")[1]
        assert group not in report["groups"], f"Group navigation repeated {group}"
        played = []
        for _ in range(manifest["groups"][group]):
            clip = selected()
            assert clip in expected and clip.split("/")[1] == group and clip not in visited, clip
            yield from tap("F10")
            assert playing() == clip, ("F10 did not start", clip, playing())
            yield from tap("Q")
            assert playing() != clip, ("Q did not cancel", clip)
            played.append(clip)
            visited.add(clip)
            yield from tap("F9", "LeftControl")
        report["groups"][group] = {"played": len(played), "clips": played}
        save()
        unreal.log(f"SCALEBORN MIXAMO PLAYTEST {group} {len(played)} clips")
    assert visited == expected, sorted(expected - visited)
    report["total_played"] = len(visited)

    def select(wanted):
        group = wanted.split("/")[1]
        for _ in manifest["groups"]:
            if selected().split("/")[1] == group:
                break
            yield from tap("F8", "LeftControl")
        for _ in range(manifest["groups"][group]):
            if selected() == wanted:
                return
            yield from tap("F9", "LeftControl")
        raise AssertionError(f"Could not select {wanted}")

    yield from reset()
    torch = "Mixamo/Torch/Standing_Torch_Walk_Forward"
    yield from select(torch)
    yield from tap("F9", "LeftControl")
    yield from tap("F9", "LeftControl", "RightShift")
    assert selected() == torch, ("Reverse browse", selected())
    before = rider.get_actor_location()
    yield from tap("F10")
    torch_prop = prop("MixamoLeftProp")
    assert torch_prop and torch_prop.is_visible(), "Scarlett did not draw the torch prop"
    yield from until(lambda: playing() != torch, "Torch walk did not finish")
    yield from ticks(4)
    delta = rider.get_actor_location() - before
    assert delta.x > 100 and abs(delta.y) < 25 and abs(delta.z) < 6, delta
    assert not torch_prop.is_visible(), "Torch prop stayed visible after the clip"
    report["checks"]["torch_walk_cm"] = round(delta.x, 1)
    report["checks"]["reverse_browse"] = True

    yield from reset()
    sword = "Mixamo/Sword_And_Shield/Sword_And_Shield_Slash"
    yield from select(sword)
    yield from tap("F10")
    right, left = prop("MixamoRightProp"), prop("MixamoLeftProp")
    assert right and right.is_visible() and left and left.is_visible(), "Sword or shield was missing"
    yield from tap("F10")
    assert playing() != sword and not right.is_visible() and not left.is_visible(), "F10 did not cleanly stop the preview"
    report["checks"]["sword_shield_and_toggle_stop"] = True

    yield from reset()
    yield from tap("One")
    yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.POLEARM, "Spear did not equip")
    yield from tap("F8")
    weapon = str(actions.get_selected_weapon_pack_animation())
    assert weapon.startswith("Weapons/Spear/"), ("Existing weapon browser", weapon)
    assert selected() == sword
    report["checks"]["weapon_browser_preserved"] = weapon
    yield from tap("One")

    movement.stop_movement_immediately()
    rider.set_actor_location(unreal.Vector(-14500, -1800, 125), False, True)
    yield from until(movement.is_swimming, "Scarlett did not enter the bay's swimming volume")
    yield from tap("F10")
    swim = selected()
    assert swim.startswith("Mixamo/Swimming/") and playing() == swim, (swim, playing())
    yield from ticks(16)
    assert movement.is_swimming() and playing() == swim, "Swimming mode interrupted the Mixamo animation"
    yield from tap("Q")
    assert playing() != swim, "Q did not cancel the swimming animation"
    report["checks"]["swimming_in_bay"] = swim


sequence = run()


def step(_):
    try:
        next(sequence)
        return
    except StopIteration:
        report["passed"] = True
    except Exception:
        report["passed"] = False
        report["error"] = traceback.format_exc()
        unreal.log_error(report["error"])
    save()
    unreal.log("SCALEBORN MIXAMO PLAYTEST " + ("PASS" if report["passed"] else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(step)
