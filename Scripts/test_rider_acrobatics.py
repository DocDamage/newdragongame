"""Play the actual acrobatics controls in PIE and verify the poses and capsule travel."""
import json
from pathlib import Path
from time import monotonic
import traceback

import unreal


levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
results = {}


def wait_for(predicate, failure, timeout=25):
    end = monotonic() + timeout
    while monotonic() < end:
        result = predicate()
        if result:
            return result
        yield
    raise AssertionError(failure)


def ticks(count):
    for _ in range(count):
        yield


def record(name, test):
    try:
        results[name] = {"passed": True, **(yield from test)}
    except Exception:
        results[name] = {"passed": False, "error": traceback.format_exc()}
    unreal.log(f"SCALEBORN ACROBATICS {name} {json.dumps(results[name])}")


def point(vector):
    return [round(n, 1) for n in (vector.x, vector.y, vector.z)]


def run():
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    world = yield from wait_for(editor.get_game_world, "PIE did not start", 120)
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    rider = yield from wait_for(player.get_controlled_pawn, "Scarlett did not spawn", 60)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    mesh = rider.mesh
    start = unreal.Vector(4500, 0, 6150)
    transform = unreal.Transform()
    transform.translation = unreal.Vector(4500, 0, 6000)
    statics = unreal.get_default_object(unreal.GameplayStatics)
    scale_method = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
    floor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
        world, unreal.StaticMeshActor.static_class(), transform,
        unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale_method))
    statics.call_method("FinishSpawningActor", args=(floor, transform, scale_method))
    floor.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    floor.static_mesh_component.set_collision_profile_name("BlockAll")
    floor.set_actor_scale3d(unreal.Vector(48, 48, 1))

    def reset(yaw=0):
        movement.stop_movement_immediately()
        rider.set_actor_location(start, False, True)
        facing = unreal.Rotator(yaw=yaw)
        player.set_control_rotation(facing)
        rider.set_actor_rotation(facing, True)
        yield from wait_for(movement.is_moving_on_ground, "Scarlett did not settle on the platform")
        yield from ticks(15)

    def playing():
        return str(animation.get_active_rider_animation())

    def test_evade(clip, modifier, direction, yaw, axis, sign, minimum, inverted):
        yield from reset(yaw)
        player.simulate_key(modifier, True)
        player.simulate_key(direction, True)
        player.simulate_key("Q", True)
        before = rider.get_actor_location()
        head_heights, heights_above_head = [], []
        try:
            yield from ticks(2)
            assert playing() == clip, (clip, playing())
        finally:
            for key in ("Q", direction, modifier):
                player.simulate_key(key, False)
        while playing() == clip and len(head_heights) < 160:
            head = mesh.get_socket_location("head").z
            head_heights.append(head - mesh.get_socket_location("pelvis").z)
            heights_above_head.append(max(mesh.get_socket_location("foot_l").z, mesh.get_socket_location("foot_r").z) - head)
            yield
        delta = rider.get_actor_location() - before
        distance = getattr(delta, axis) * sign
        assert playing() != clip, "Action never finished"
        assert distance > minimum, (clip, point(delta), minimum)
        assert abs(delta.z) < 6, (clip, point(delta))
        lowest = min(head_heights)
        assert (lowest < -12 if inverted else lowest > 25), lowest
        if inverted:
            assert max(heights_above_head) > 30, max(heights_above_head)
        return {"clip": clip, "capsule_travel_cm": point(delta), "lowest_head_relative_to_pelvis_cm": round(lowest, 1)}

    for name, modifier, direction, yaw, axis, sign, minimum, inverted in (
            ("CartwheelLeft", "LeftShift", "A", 0, "y", -1, 130, True),
            ("CartwheelRight", "LeftShift", "D", 0, "y", 1, 130, True),
            ("SideSkipLeft", "LeftControl", "A", 0, "y", -1, 45, False),
            ("SideSkipRight", "LeftControl", "D", 0, "y", 1, 45, False),
            ("ParkourRoll", "LeftShift", "W", 90, "y", 1, 180, True)):
        yield from record(name, test_evade(f"Locomotion/{name}", modifier, direction, yaw, axis, sign, minimum, inverted))

    def test_skipping():
        yield from reset()
        player.simulate_key("RightShift", True)
        player.simulate_key("W", True)
        try:
            yield from wait_for(lambda: playing() == "Locomotion/Skipping", "Skipping did not start")
            before = rider.get_actor_location()
            leg_motion = []
            for _ in range(125):
                assert playing() == "Locomotion/Skipping", "The skip gait stopped while held"
                leg_motion.append(mesh.get_socket_location("foot_l").z - mesh.get_socket_location("foot_r").z)
                yield
            delta = rider.get_actor_location() - before
            speed = rider.get_velocity().length()
            assert delta.x > 175 and abs(delta.y) < 15, point(delta)
            assert 95 < speed < 140, speed
            foot_range = [round(min(leg_motion), 1), round(max(leg_motion), 1)]
            assert foot_range[0] < -10 and foot_range[1] > 10, ("Both legs must participate in the loop", foot_range)
        finally:
            player.simulate_key("RightShift", False)
            player.simulate_key("W", False)
        yield from wait_for(lambda: playing() != "Locomotion/Skipping", "Skipping continued after release")
        return {"capsule_travel_cm": point(delta), "gait_speed_cm_per_s": round(speed),
                "foot_height_difference_range_cm": foot_range, "released": True}

    yield from record("Skipping", test_skipping())

    def test_normal_dodge():
        yield from reset()
        player.simulate_key("Q", True)
        yield from ticks(2)
        player.simulate_key("Q", False)
        assert playing().startswith("Combat/Unarmed/Dodge_Roll/"), playing()
        return {"clip": playing()}

    yield from record("OrdinaryDodge", test_normal_dodge())

    def test_sprints():
        yield from reset()
        yield from wait_for(lambda: not playing().startswith("Combat/Unarmed/Dodge_Roll/"), "The ordinary dodge never finished")
        yield from ticks(25)
        player.simulate_key("W", True)
        player.simulate_key("LeftShift", True)
        try:
            yield from ticks(44)
            sprint = rider.get_velocity().length()
            player.simulate_key("LeftShift", False)
            yield from ticks(3)
            player.simulate_key("LeftShift", True)
            yield from ticks(3)
            player.simulate_key("LeftShift", False)
            yield from ticks(3)
            player.simulate_key("LeftShift", True)
            yield from wait_for(lambda: playing() == "Locomotion/RunLikeHell", "Double-tap sprint did not play Run Like Hell")
            yield from ticks(30)
            hard_run = rider.get_velocity().length()
            assert 600 <= sprint <= 650 and hard_run >= sprint * 1.45, (sprint, hard_run)
        finally:
            player.simulate_key("LeftShift", False)
            player.simulate_key("W", False)
        return {"sprint_cm_per_s": round(sprint), "run_like_hell_cm_per_s": round(hard_run)}

    yield from record("SprintAndRunLikeHell", test_sprints())


sequence = run()


def step(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        results["setup"] = {"passed": False, "error": traceback.format_exc()}
        unreal.log_error(results["setup"]["error"])
    (project / "Saved/rider_acrobatics_playtest.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.log("SCALEBORN ACROBATICS " + ("PASS" if results and all(v["passed"] for v in results.values()) else "FAIL"))
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(step)
