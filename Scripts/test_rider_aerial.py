"""Exercise the rider's jump-off controls in Pirate Beach Play in Editor at 60 FPS."""

import json
import math
from pathlib import Path
import traceback

import unreal


LEVEL = "/Game/Maps/PirateBeach/LV_PirateBeach"
REPORT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "rider_aerial_playtest.json"
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert levels.load_level(LEVEL), LEVEL
levels.editor_request_begin_play()
results = {}


def frames(count):
    for _ in range(count):
        yield


def wait_for(condition, limit, message):
    for _ in range(limit):
        if condition():
            return
        yield
    raise AssertionError(message)


def tap(player, name):
    player.simulate_key(name, True)
    yield from frames(2)
    player.simulate_key(name, False)


def run():
    yield from wait_for(editor.get_game_world, 1800, "PIE did not start")
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from wait_for(lambda: player and player.get_controlled_pawn(), 240, "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    dragon = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")[0]
    rider_move = rider.get_component_by_class(unreal.CharacterMovementComponent)
    dragon_move = dragon.get_component_by_class(unreal.CharacterMovementComponent)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    mesh = rider.get_component_by_class(unreal.SkeletalMeshComponent)
    roost = dragon.get_actor_location()
    roost_facing = dragon.get_actor_rotation()
    rider_start = rider.get_actor_location()
    default_air_control = rider_move.get_editor_property("air_control")
    dragon_mesh = dragon.get_component_by_class(unreal.SkeletalMeshComponent)
    library = unreal.load_asset("/Game/Scaleborn/Rider/DA_ScarlettAnimations")
    seat_transform = library.get_editor_property("saddle_transform")

    def saddle_world():
        return unreal.MathLibrary.compose_transforms(seat_transform, dragon_mesh.get_socket_transform("DEF-chest"))

    def mount_and_climb(height, running_side=None):
        dragon_move.stop_movement_immediately()
        dragon.set_actor_location_and_rotation(roost, roost_facing, False, True)
        dragon_move.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        if not player.is_controlling_dragon():
            rider_move.stop_movement_immediately()
            name = f"AS_Running_Mount_{running_side}" if running_side else "AS_Mount_Dragon_from_Right"
            mount_clip = unreal.load_asset(f"/Game/Dragon_Ride_Animation/Animations/Mount_Dismount_Animations/{name}")
            options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh.skeletal_mesh_asset)
            pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(mount_clip, 0, options)
            root = unreal.AnimPoseExtensions.get_bone_pose(pose, "root", unreal.AnimPoseSpaces.WORLD)
            anchor = unreal.MathLibrary.compose_transforms(mesh.get_relative_transform(), saddle_world())
            spot = unreal.MathLibrary.transform_location(anchor, root.translation)
            heading = dragon.get_actor_forward_vector()
            sign = -1 if running_side == "Left" else 1
            spot = spot - heading * 110 + dragon.get_actor_right_vector() * (190 * sign)
            if running_side:
                spot -= heading * 145
            spot.z = max(roost.z, rider_start.z + 140)
            rider.set_actor_location(spot, False, True)
            rider_move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
            yield from wait_for(rider_move.is_moving_on_ground, 130, "Could not stand beside the saddle")
            yield from frames(8)
            if running_side:
                for _ in range(17):
                    rider.add_movement_input(heading, 1.0, True)
                    yield
                assert rider.get_velocity().length() > 235, "The running mount approach lost its speed"
            yield from tap(player, "E")
            if running_side:
                yield from wait_for(lambda: str(animation.get_active_rider_animation()).endswith("/" + name),
                                    120, f"Did not select {name}")
            yield from wait_for(player.is_controlling_dragon, 540, "Could not mount at the roost")
        yield from frames(40)
        assert player.take_off(), "Takeoff failed"
        yield from wait_for(dragon_move.is_flying, 180, "Dragon did not enter flight")
        yield from frames(130)
        dragon.set_actor_location(roost + unreal.Vector(0, 0, height), False, True)
        dragon_move.stop_movement_immediately()
        yield from frames(5)

    def jump_off(track_motion=False):
        base = mesh.get_editor_property("relative_rotation").quaternion()
        motion = []
        forward = rider.get_actor_forward_vector()
        forward.z = 0
        forward = forward / forward.length()
        player.simulate_key("E", True)
        for frame in range(160):
            if frame == 2:
                player.simulate_key("E", False)
            if track_motion:
                hip = mesh.get_socket_location("pelvis")
                chest = mesh.get_socket_location("spine_04") - hip
                motion.append((math.degrees(math.atan2(-chest.dot(forward), chest.z)), hip))
            if player.is_rider_aerial_dismount():
                break
            yield
        else:
            raise AssertionError("Voluntary jump never handed control to Scarlett")
        assert rider_move.is_falling()
        return base, motion

    def knee_distance():
        chest = mesh.get_socket_location("spine_04")
        return sum((mesh.get_socket_location(bone) - chest).length() for bone in ("calf_l", "calf_r")) / 2

    def observe_rotation(key):
        base = mesh.get_editor_property("relative_rotation").quaternion()
        open_pose = knee_distance()
        yield from tap(player, key)
        maximum = 0.0
        tuck = open_pose
        for _ in range(40):
            current = mesh.get_editor_property("relative_rotation").quaternion()
            maximum = max(maximum, math.degrees(base.angular_distance(current)))
            tuck = min(tuck, knee_distance())
            yield
        assert maximum > 90.0, f"{key} did not rotate the rider mesh: {maximum:.1f}"
        current = mesh.get_editor_property("relative_rotation").quaternion()
        assert math.degrees(base.angular_distance(current)) < 3.0, "Rider mesh did not return upright"
        recovered = knee_distance()
        assert tuck < open_pose * 0.8 and recovered > tuck * 1.25, f"{key} did not fold and reopen the legs"
        return {"degrees": round(maximum, 1), "knee_distance_cm": [round(value, 1) for value in (open_pose, tuck, recovered)]}

    def low_hover():
        yield from mount_and_climb(70)
        yield from jump_off()
        yield from wait_for(lambda: not player.is_rider_aerial_dismount(), 150, "Low hover did not land")
        yield from wait_for(lambda: str(animation.get_active_rider_animation()).endswith(("/MM_Land", "/HoverLand")), 12, "Missing low-hover landing")
        assert not actions.is_landing_roll_active()
        assert abs(rider_move.get_editor_property("air_control") - default_air_control) < 0.01
        return str(animation.get_active_rider_animation())

    def tricks_and_fast_roll():
        yield from mount_and_climb(4600)
        base, motion = yield from jump_off(track_motion=True)
        (pitch_before, hip_before), (pitch_at_release, hip_at_release) = motion[-2:]
        handoff_pitch = (pitch_at_release - pitch_before + 180) % 360 - 180
        hip_step = (hip_at_release - hip_before).length()
        assert -3 <= handoff_pitch <= 18, f"Visible torso pitch jumped by {handoff_pitch:.1f} degrees at release"
        assert hip_step < 24, f"Hips jumped {hip_step:.1f} cm at release"
        local_up = base.unrotate_vector(unreal.Vector(0, 0, 1))

        def backflip_angle():
            mesh_rotation = mesh.get_editor_property("relative_rotation").quaternion()
            up = mesh_rotation.rotate_vector(local_up)
            return math.degrees(math.atan2(-up.x, up.z))

        release_angle = backflip_angle()
        assert 40 < release_angle < 140, f"Release did not carry a backward tuck into freefall: {release_angle:.1f} degrees"
        backward_speed = -rider.get_velocity().dot(rider.get_actor_forward_vector())
        assert backward_speed > 0, "Scarlett turned to face her exit velocity"
        direction = player.get_control_rotation()
        yaw = math.radians(direction.yaw)
        right = unreal.Vector(-math.sin(yaw), math.cos(yaw), 0)
        before = rider.get_velocity().dot(right)
        previous_angle = swept_angle = release_angle
        player.simulate_key("D", True)
        try:
            for frame in range(48):
                if frame == 16:
                    steering = rider.get_velocity().dot(right) - before
                    player.simulate_key("D", False)
                angle = backflip_angle()
                delta = (angle - previous_angle + 180) % 360 - 180
                assert delta > -2, f"The recovery reversed pitch by {delta:.1f} degrees"
                swept_angle += delta
                previous_angle = angle
                yield
        finally:
            player.simulate_key("D", False)
        assert steering > 100, f"No midair steering from player input: {steering:.1f}"
        assert 355 < swept_angle < 365, f"Backflip did not recover upright: {swept_angle:.1f} degrees"
        barrel = yield from observe_rotation("Q")
        flip = yield from observe_rotation("SpaceBar")
        yield from wait_for(lambda: player.get_aerial_prompt().startswith("Roll on landing"), 240, "No landing roll window")
        impact_speed = abs(rider.get_velocity().z)
        yield from tap(player, "Q")
        yield from wait_for(actions.is_landing_roll_active, 45, "Timed Q did not play the landing roll")
        assert impact_speed >= 850.0, f"Expected a fast landing, got {impact_speed:.1f} cm/s"
        yield from wait_for(lambda: not actions.is_landing_roll_active(), 120, "Landing roll did not return the controls")
        return {"release_backflip_degrees": round(release_angle, 1), "backflip_total_degrees": round(swept_angle, 1),
                "torso_handoff_degrees": round(handoff_pitch, 1), "hip_handoff_cm": round(hip_step, 1),
                "exit_backwards_cm_s": round(backward_speed), "steering_delta": round(steering),
                "barrel": barrel, "flip": flip, "impact_speed": round(impact_speed)}

    def dive():
        yield from mount_and_climb(2400)
        yield from jump_off()
        yield from tap(player, "C")
        yield from wait_for(lambda: str(animation.get_active_rider_animation()) == "Fab/Paragon/Dive", 30, "Missing dive attack")
        yield from wait_for(lambda: str(animation.get_active_rider_animation()) == "Fab/Paragon/DiveLand", 240, "Missing dive impact")
        yield from frames(75)
        return ["Fab/Paragon/Dive", "Fab/Paragon/DiveLand"]

    def air_flourish_and_hard_land():
        yield from mount_and_climb(3400)
        yield from jump_off()
        yield from frames(50)
        yield from tap(player, "Five")
        yield from wait_for(lambda: str(animation.get_active_rider_animation()).endswith("/AerialFlourish"),
                            12, "The 5 key did not trigger the separate aerial flourish")
        minimum_up = 1.0
        for _ in range(55):
            torso = mesh.get_socket_location("head") - mesh.get_socket_location("pelvis")
            minimum_up = min(minimum_up, torso.z / torso.length())
            yield
        assert minimum_up < -0.25, "Scarlett did not invert during the aerial flourish"
        yield from wait_for(lambda: str(animation.get_active_rider_animation()).endswith("/HardLandBrace"),
                            180, "High fall never braced before impact")
        assert rider_move.is_falling()
        yield from wait_for(lambda: str(animation.get_active_rider_animation()).endswith("/HardLand"),
                            50, "An unbuffered fast fall did not play the hard landing")
        return {"inverted_torso": round(minimum_up, 2), "brace_then_landing": True}

    def shield_dive():
        yield from mount_and_climb(2600)
        yield from jump_off()
        yield from frames(48)
        player.simulate_key("LeftShift", True)
        try:
            yield from frames(2)
            yield from tap(player, "C")
        finally:
            player.simulate_key("LeftShift", False)
        yield from wait_for(lambda: str(animation.get_active_rider_animation()).endswith("/ShieldDive"),
                            20, "Shift+C did not start the shield dive")
        shield = next(part for part in rider.get_components_by_class(unreal.StaticMeshComponent)
                      if part.get_name() == "ScarlettDiveShield")
        assert shield.get_attach_socket_name() == "lowerarm_l" and shield.is_visible()
        yield from wait_for(lambda: str(animation.get_active_rider_animation()).endswith("/ShieldDiveRecover"),
                            170, "Shield dive did not play its impact recovery")
        yield from wait_for(lambda: not shield.is_visible(), 100, "Scarlett did not stow the shield")
        return "Shield attached, struck and stowed"

    def catch():
        yield from mount_and_climb(2700)
        yield from jump_off()
        yield from tap(player, "E")
        yield from wait_for(player.is_controlling_dragon, 200, "The dragon did not intercept Scarlett")
        assert animation.is_seated() and rider.get_attach_parent_actor() == dragon
        assert not player.is_rider_aerial_dismount()
        assert animation.is_ride_transition_active(), "The rider skipped the saddle pull-up"
        center = animation.get_editor_property("saddle_grip_center")
        closest = float("inf")
        for frame in range(60):
            if 20 <= frame <= 30:
                saddle = saddle_world()
                rider_offset = unreal.MathLibrary.inverse_transform_location(saddle, rider.get_actor_location())
                side = 1 if rider_offset.y >= 0 else -1
                errors = []
                for bone, sign in (("hand_l", -1), ("hand_r", 1)):
                    target = unreal.MathLibrary.transform_location(saddle, center + unreal.Vector(0, side * 8 + sign * 14, 0))
                    errors.append((mesh.get_socket_location(bone) - target).length())
                closest = min(closest, max(errors))
            yield
        assert closest < 13.0, f"Hands missed the pommel by {closest:.1f} cm"
        assert not animation.is_ride_transition_active() and player.is_controlling_dragon()
        return {"grip_error_cm": round(closest, 1), "resumed_flight": True}

    def land_on_saddle():
        yield from mount_and_climb(2700)
        yield from jump_off()
        # Start just above the saddle to test contact without a rescue request.
        rider.set_actor_location(saddle_world().translation + unreal.Vector(0, 0, 300), False, True)
        rider.launch_character(unreal.Vector(0, 0, -370), True, True)
        yield from wait_for(player.is_controlling_dragon, 90, "Descending into the saddle did not remount")
        assert animation.is_seated() and rider.get_attach_parent_actor() == dragon
        return "Saddle contact remounted Scarlett without pressing E"

    def cast_in_fall():
        yield from mount_and_climb(1650)
        yield from jump_off()
        yield from frames(30)
        aim = player.get_control_rotation()
        aim.pitch = -82
        player.set_control_rotation(aim)
        player.simulate_key("G", True)
        try:
            yield from wait_for(lambda: str(animation.get_active_rider_animation()) == "Fab/Paragon/GroundCastHold", 70, "Missing midair cast hold")
        finally:
            player.simulate_key("G", False)
        yield from wait_for(lambda: str(animation.get_active_rider_animation()) == "Fab/Paragon/GroundCastFire", 40,
                            f"Missing midair spell release from {rider.get_actor_location()} at {player.get_control_rotation()}")
        assert player.is_rider_aerial_dismount()
        yield from wait_for(lambda: not player.is_rider_aerial_dismount(), 150, "Cast prevented a safe landing")
        return "Cast and released while falling"

    def knockoff(angle=-90, name="KnockOffUp"):
        yield from mount_and_climb(2700)
        player.dragon_hit(310, angle)
        yield from wait_for(player.is_rider_aerial_dismount, 40, "A heavy hit did not dislodge Scarlett")
        assert rider.get_velocity().length() > 300.0
        first_pose = str(animation.get_active_rider_animation())
        assert first_pose.endswith("/" + name), f"Hit from {angle} degrees used {first_pose}"
        yield from frames(34)
        assert rider_move.get_editor_property("air_control") > 0.7
        yield from observe_rotation("Q")
        yield from wait_for(lambda: not player.is_rider_aerial_dismount(), 170, "Knock-off did not recover to the ground")
        return {"initial_pose": first_pose, "air_roll_after_recovery": True}

    def downed_dragon():
        yield from mount_and_climb(2700)
        start_z = dragon.get_actor_location().z
        player.dragon_hit(2000, 90)
        yield from wait_for(player.is_rider_aerial_dismount, 40, "Scarlett was still seated on a downed dragon")
        yield from tap(player, "E")
        yield from frames(48)
        assert not player.is_controlling_dragon()
        drop = start_z - dragon.get_actor_location().z
        assert drop > 70, f"Downed dragon stalled in the air: {drop:.1f} cm"
        return {"dragon_dropped_cm": round(drop)}

    def running_mount_and_hover_idle():
        yield from mount_and_climb(2300, running_side="Right")
        for name in ("AS_Looking_Around", "AS_Hands-free_balance_Loop"):
            yield from wait_for(lambda: str(animation.get_active_rider_animation()).endswith("/" + name),
                                800, f"Hover never played {name}")
        dragon_move.stop_movement_immediately()
        dragon.set_actor_location_and_rotation(roost, roost_facing, False, True)
        dragon_move.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        yield from frames(6)
        player.simulate_key("LeftControl", True)
        try:
            yield from frames(2)
            yield from tap(player, "E")
        finally:
            player.simulate_key("LeftControl", False)
        yield from wait_for(lambda: str(animation.get_active_rider_animation()).endswith("/AS_Slide_Off_Dragon_Neck"),
                            16, "The grounded neck slide was not selected")
        yield from wait_for(lambda: not player.is_controlling_dragon(), 250, "Neck slide did not complete")
        yield from mount_and_climb(2300, running_side="Left")
        yield from jump_off()
        yield from wait_for(lambda: not player.is_rider_aerial_dismount(), 220, "Left running mount test could not land")
        return "Both running mounts, two hover idles, and grounded neck slide"

    for case in (low_hover, tricks_and_fast_roll, dive, catch, land_on_saddle, cast_in_fall, air_flourish_and_hard_land,
                 shield_dive, running_mount_and_hover_idle, knockoff, downed_dragon):
        try:
            evidence = yield from case()
            results[case.__name__] = {"passed": True, "evidence": evidence}
        except Exception:
            results[case.__name__] = {"passed": False, "error": traceback.format_exc()}
        unreal.log(f"RIDER AERIAL {case.__name__} {json.dumps(results[case.__name__])}")
        yield from frames(30)


sequence = run()


def tick(_delta_time):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        results["setup"] = {"passed": False, "error": traceback.format_exc()}
    REPORT.write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.log("RIDER AERIAL " + ("PASS" if results and all(case["passed"] for case in results.values()) else "FAIL"))
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
