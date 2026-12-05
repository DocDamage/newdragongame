"""Exercise the single-katana moves via their normal inputs in Pirate Beach PIE."""

import ast
from hashlib import sha256
import json
from math import acos, degrees, hypot, sqrt
from pathlib import Path
from time import monotonic
import traceback

import unreal


project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
results = {}
helper = project / "Scripts/test_rider_animation_catalog.py"
tree = ast.parse(helper.read_text(encoding="utf-8-sig"))
nodes = [node for node in tree.body if isinstance(node, ast.FunctionDef) and node.name in {"frames", "until", "platform"}]
exec(compile(ast.Module(nodes, type_ignores=[]), str(helper), "exec"))

# The fitted left-hand frame for this exact mesh comes from
# ScalebornGreatswordGripData.inl and the sword-grip solver.
KATANA_MESH = "/Game/DualSwordKit/Mesh/Katana_export_Katana_blade.Katana_export_Katana_blade"
LEFT_HILT_CENTER = (2.0, 0.0, 42.0)
LEFT_PALM_CENTER = (9.064, -4.492, 0.200)
LEFT_HILT_IN_HAND = (0.150583, 0.023092, -0.564567, 0.811207)
LEFT_FINGERS = ("thumb", "index", "middle", "ring", "pinky")
HANDLE_RADII = (1.88, 1.38)


def grip_error(expected, actual):
    expected_quat = expected.rotation
    actual_quat = actual.rotation
    dot = sum(getattr(expected_quat, axis) * getattr(actual_quat, axis) for axis in "xyzw")
    expected_length = sqrt(sum(getattr(expected_quat, axis) ** 2 for axis in "xyzw"))
    actual_length = sqrt(sum(getattr(actual_quat, axis) ** 2 for axis in "xyzw"))
    angle = degrees(2 * acos(min(1.0, abs(dot) / (expected_length * actual_length))))
    offset = sqrt(sum((getattr(actual.translation, axis) - getattr(expected.translation, axis)) ** 2 for axis in "xyz"))
    scale = max(abs(getattr(actual.scale3d, axis) - getattr(expected.scale3d, axis)) for axis in "xyz")
    return offset, angle, scale


def grip_matches(error):
    offset, angle, scale = error
    return offset <= 0.05 and angle <= 0.05 and scale <= 0.0001


def fitted_left_grip(authored_scale):
    length = sqrt(sum(value * value for value in LEFT_HILT_IN_HAND))
    rotation = unreal.Quat(*(value / length for value in LEFT_HILT_IN_HAND))
    center = unreal.Vector(LEFT_HILT_CENTER[0] * authored_scale.x, LEFT_HILT_CENTER[1] * authored_scale.y,
                          LEFT_HILT_CENTER[2] * authored_scale.z)
    fitted = unreal.Transform()
    fitted.rotation = rotation
    fitted.translation = unreal.Vector(*LEFT_PALM_CENTER) - rotation.rotate_vector(center)
    fitted.scale3d = authored_scale
    return fitted


def finger_contact_proxy(mesh, blade_world):
    center = unreal.Vector(*LEFT_HILT_CENTER)
    rx, ry = HANDLE_RADII
    results = {}
    for digit in LEFT_FINGERS:
        bone = f"{digit}_03_l"
        assert mesh.get_bone_index(bone) >= 0, f"Missing katana contact bone {bone}"
        point = blade_world.inverse_transform_location(mesh.get_socket_location(bone)) - center
        radial = hypot(point.x, point.y)
        ellipse_radius = radial / hypot(point.x / rx, point.y / ry) if radial > 0 else min(rx, ry)
        clearance = radial - ellipse_radius
        results[digit] = {"ellipse_clearance_cm": clearance, "axial_offset_cm": point.z,
                          "passed": 0.15 <= clearance <= 0.70 and abs(point.z) <= 3.0}
    return results


def capture_single_katana(world, rider, hilt):
    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    output = saved / "KatanaSingleGrip"
    output.mkdir(exist_ok=True)
    statics = unreal.get_default_object(unreal.GameplayStatics)
    scale_mode = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
    pose = unreal.Transform()
    camera = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
        world, unreal.SceneCapture2D.static_class(), pose,
        unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale_mode))
    assert camera, "Could not create the katana grip capture"
    artifacts = {}
    try:
        statics.call_method("FinishSpawningActor", args=(camera, pose, scale_mode))
        capture = camera.capture_component2d
        target = unreal.RenderingLibrary.create_render_target2d(world, 640, 640, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
        assert target, "Could not create the katana grip render target"
        capture.set_editor_property("texture_target", target)
        capture.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        capture.set_editor_property("capture_every_frame", False)
        capture.set_editor_property("capture_on_movement", False)
        capture.set_editor_property("fov_angle", 35.0)
        forward = rider.get_actor_forward_vector()
        right = rider.get_actor_right_vector()
        up = unreal.Vector(0, 0, 1)
        views = {"forward_oblique": forward * 24 - right * 20 - up * 4,
                 "rear_oblique": -forward * 18 - right * 22 + up * 6}
        for name, offset in views.items():
            location = hilt + offset
            rotation = unreal.MathLibrary.find_look_at_rotation(location, hilt)
            camera.set_actor_location_and_rotation(location, rotation, False, True)
            capture.capture_scene()
            path = output / f"{name}.png"
            unreal.RenderingLibrary.export_render_target(world, target, str(output), path.name)
            pixels = path.read_bytes()
            assert pixels.startswith(b"\x89PNG\r\n\x1a\n"), f"Invalid grip capture {path}"
            artifacts[name] = {"path": str(path), "sha256": sha256(pixels).hexdigest()}
        assert len({view["sha256"] for view in artifacts.values()}) == 2, "Grip captures are identical"
        return artifacts
    finally:
        camera.destroy_actor()


def record(name, case):
    try:
        results[name] = {"passed": True, **(yield from case)}
    except Exception:
        results[name] = {"passed": False, "error": traceback.format_exc()}
    unreal.log(f"KATANA_MOVESET {name}: {json.dumps(results[name])}")


def run():
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not start", 120)
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) > 1.5, "The start sequence did not settle", 35)
    unreal.SystemLibrary.execute_console_command(world, "t.MaxFPS 30")
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    action = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    floor = platform(world)
    prefix = "Combat/Sword/"

    def tap(key):
        player.simulate_key(key, True)
        yield from frames(2)
        player.simulate_key(key, False)
        yield from frames(2)

    def active():
        return str(animation.get_active_rider_animation())

    def watch(name, timeout=4):
        yield from until(lambda: active() == name, f"Expected {name}, saw {active()}", timeout)

    def place():
        movement.stop_movement_immediately()
        rider.set_actor_location_and_rotation(floor, unreal.Rotator(), False, True)
        player.set_control_rotation(unreal.Rotator())
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, "No walkable test floor")
        yield from frames(20)

    def sentry(x, y=0, fight=False):
        transform = unreal.Transform()
        transform.translation = rider.get_actor_location() + unreal.Vector(x, y, 0)
        transform.rotation = unreal.Rotator(yaw=180).quaternion()
        statics = unreal.get_default_object(unreal.GameplayStatics)
        scale = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        actor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, unreal.ScalebornBeachSentry.static_class(), transform,
            unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale))
        statics.call_method("FinishSpawningActor", args=(actor, transform, scale))
        actor.set_actor_tick_enabled(fight)
        return actor

    def draw_single():
        yield from place()
        yield from tap("LeftMouseButton")
        yield from tap("R")
        yield from watch("Fab/MotifectCombat/SingleDraw")
        yield from until(lambda: action.get_blade_style() == unreal.ScalebornBladeStyle.SINGLE,
                         "Single katana did not draw")
        yield from until(player.can_load_progress, "Katana draw follow-up did not settle")

    yield from draw_single()
    props = {part.get_name(): part for part in rider.get_components_by_class(unreal.StaticMeshComponent)}
    left, right = props["LeftKatana"], props["RightKatana"]

    def draw_socket_stow():
        skeleton = unreal.load_asset("/Game/DualSwordKit/Mesh/UE4_Mannequin_Skeleton")
        mannequin = unreal.load_asset("/Game/DualSwordKit/Mesh/SK_Mannequin")
        assert skeleton and mannequin and mannequin.get_editor_property("skeleton") == skeleton, "Authored katana rig is missing"
        statics = unreal.get_default_object(unreal.GameplayStatics)
        pose = unreal.Transform()
        pose.translation = unreal.Vector(0, 0, -60000)
        scale_mode = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        reference = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, unreal.SkeletalMeshActor.static_class(), pose,
            unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale_mode))
        assert reference, "Could not create the isolated grip reference"
        try:
            reference.set_actor_enable_collision(False)
            reference.set_actor_hidden_in_game(True)
            statics.call_method("FinishSpawningActor", args=(reference, pose, scale_mode))
            component = reference.skeletal_mesh_component
            component.set_skeletal_mesh_asset(mannequin)
            socket = "LeftKatanaHandSocket"
            assert component.does_socket_exist(socket), f"Missing authored socket {socket}"
            bone = str(component.get_socket_bone_name(socket))
            assert bone == "hand_l", f"Single katana socket belongs to {bone}"
            grip = component.get_socket_transform(socket, unreal.RelativeTransformSpace.RTS_PARENT_BONE_SPACE)
        finally:
            reference.destroy_actor()

        blade_mesh = left.static_mesh
        assert blade_mesh and blade_mesh.get_path_name() == KATANA_MESH, "Single grip needs the fitted katana mesh"
        fitted = fitted_left_grip(grip.scale3d)
        samples = []
        for frame_index in range(12):
            assert movement.is_moving_on_ground() and left.is_visible() and not right.is_visible()
            assert left.static_mesh == blade_mesh, "The fitted katana mesh changed during the grip sample"
            parent = left.get_attach_parent()
            assert parent == rider.mesh and str(left.get_attach_socket_name()) == bone
            world_hand = parent.get_socket_transform(bone, unreal.RelativeTransformSpace.RTS_WORLD)
            expected = unreal.MathLibrary.compose_transforms(grip, world_hand)
            actual = left.get_world_transform()
            relative = left.get_relative_transform()
            recomposed = unreal.MathLibrary.compose_transforms(relative, world_hand)
            offset, angle, scale = grip_error(expected, actual)
            relative_offset, relative_angle, relative_scale = grip_error(grip, relative)
            recomposed_offset, recomposed_angle, recomposed_scale = grip_error(recomposed, actual)
            fitted_relative_error = grip_error(fitted, relative)
            fitted_world_error = grip_error(unreal.MathLibrary.compose_transforms(fitted, world_hand), actual)
            fingers = finger_contact_proxy(parent, actual)
            samples.append({"world_seconds": unreal.GameplayStatics.get_time_seconds(world),
                            "position_error_cm": offset, "rotation_error_degrees": angle, "scale_error": scale,
                            "relative_grip_error": [relative_offset, relative_angle, relative_scale],
                            "recomposed_world_error": [recomposed_offset, recomposed_angle, recomposed_scale],
                            "fitted_relative_grip_error": fitted_relative_error, "fitted_world_grip_error": fitted_world_error,
                            "finger_joint_contact_proxy": fingers})
            if frame_index < 11:
                yield from frames(1)

        fit_passed = all(grip_matches(sample[field]) for sample in samples for field in (
            "fitted_relative_grip_error", "fitted_world_grip_error", "recomposed_world_error"))
        contact_passed = all(finger["passed"] for sample in samples for finger in sample["finger_joint_contact_proxy"].values())
        render = {"passed": False, "skipped": "Fitted grip or joint contact did not qualify"}
        if fit_passed and contact_passed:
            try:
                paths = capture_single_katana(world, rider, actual.transform_location(unreal.Vector(*LEFT_HILT_CENTER)))
                render = {"passed": True, "world_seconds": samples[-1]["world_seconds"], "views": paths,
                          "visual_review_required": True}
            except Exception:
                render = {"passed": False, "error": traceback.format_exc()}
        yield from frames(1)

        yield from tap("R")
        yield from watch("Fab/MotifectCombat/SingleStow")
        yield from until(lambda: action.get_blade_style() == unreal.ScalebornBladeStyle.NONE
                        and not left.is_visible() and not right.is_visible() and player.can_load_progress(),
                        "Single katana did not stow or restore control")
        yield from draw_single()
        assert left.is_visible() and not right.is_visible()
        return {"passed": fit_passed and contact_passed and render.get("passed", False), "socket": socket,
                "parent_bone": bone, "blade_mesh": KATANA_MESH, "samples": samples, "fitted_grip_passed": fit_passed,
                "contact_proxy_passed": contact_passed, "render": render, "stowed": True, "redrawn": True}

    yield from record("single_draw_socket_stow", draw_socket_stow())

    def right_grip():
        assert right.is_visible() and not left.is_visible() and str(right.get_attach_socket_name()) == "hand_r"

    def left_grip():
        return left.is_visible() and not right.is_visible()

    def jump(height=38):
        base_z = rider.get_actor_location().z
        player.simulate_key("SpaceBar", True)
        try:
            yield from until(lambda: movement.is_falling() and rider.get_actor_location().z > base_z + height,
                             "Scarlett did not reach the airborne attack height")
        finally:
            player.simulate_key("SpaceBar", False)

    def aerial():
        yield from place()
        enemy = sentry(146)
        try:
            before = enemy.get_health()
            yield from jump()
            yield from tap("LeftMouseButton")
            yield from watch(prefix + "Air/AerialCombo")
            right_grip()
            hits = []
            previous_health = before
            while active() == prefix + "Air/AerialCombo":
                health = enemy.get_health()
                if health < previous_health:
                    hits.append(previous_health - health)
                    previous_health = health
                yield
            assert hits == [16, 16], hits
            yield from until(left_grip, "Single-katana grip did not restore")
            return {"hit_damage": hits}
        finally:
            enemy.destroy_actor()

    yield from record("aerial_combo", aerial())

    def pound(button):
        yield from until(player.can_load_progress, "Previous combat action was still active")
        yield from place()
        enemies = []
        try:
            yield from tap(button)
            assert active() != prefix + "Air/GroundPound"
            yield from until(player.can_load_progress, "The grounded heavy attack did not finish")
            enemies = [sentry(121, -90), sentry(121, 90), sentry(360)]
            before = [enemy.get_health() for enemy in enemies]
            yield from jump(height=95)
            player.simulate_key(button, True)
            try:
                yield from watch(prefix + "Air/GroundPound")
            finally:
                player.simulate_key(button, False)
            right_grip()
            assert movement.is_falling() and [enemy.get_health() for enemy in enemies] == before
            yield from watch(prefix + "Air/GroundPoundLanding")
            assert movement.is_moving_on_ground()
            right_grip()
            yield from until(lambda: left_grip() and not player.is_move_input_ignored(), "Ground pound did not release movement")
            damage = [health - enemy.get_health() for health, enemy in zip(before, enemies)]
            assert damage == [36, 36, 0], damage
            return {"input": button, "landing_damage": damage, "movement_restored": True}
        finally:
            for enemy in enemies:
                enemy.destroy_actor()

    yield from record("ground_pound", pound("LeftAlt"))
    yield from record("ground_pound_dive", pound("C"))
    yield from record("ground_pound_controller", pound("Gamepad_RightShoulder"))

    def parry(modifier=None):
        yield from place()
        enemy = sentry(148, fight=True)
        attack_rates = {"Fab/Paragon/SentryAttack": 1.25, "Fab/Paragon/SentryAttackAlternate": 1.25,
                        "Fab/Paragon/SentryAttackHeavy": 1.0}
        library = unreal.load_asset("/Game/Scaleborn/Rider/Fab/DA_ScarlettParagonAnimations")
        attack_clips = {str(key): asset for key, asset in library.get_editor_property("clips").items()
                        if str(key) in attack_rates}
        gameplay = player.get_fab_gameplay()
        health = gameplay.get_health()
        observed = set()

        def observe_swing():
            clip = str(enemy.get_active_animation())
            observed.add(clip)
            return clip if clip in attack_clips else None

        try:
            try:
                yield from until(observe_swing, "Sentry never entered a supported attack clip", 12)
            except AssertionError as error:
                distance = (enemy.get_actor_location() - rider.get_actor_location()).length()
                raise AssertionError(f"{error}. Range {distance:.1f} cm. Observed {sorted(observed)}") from error
            enemy_clip = observe_swing()
            enemy_attack = attack_clips[enemy_clip]
            started = unreal.GameplayStatics.get_time_seconds(world)
            guard_at = max(0, enemy_attack.get_play_length() * .42 / attack_rates[enemy_clip] - .12)
            yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) - started >= guard_at,
                             "The sentry swing did not reach the parry window", 4)
            if modifier:
                player.simulate_key(modifier, True)
            player.simulate_key("RightMouseButton", True)
            yield from watch(prefix + ("Parries/LowParry" if modifier else "Parries/InwardParry"))
            right_grip()
            assert gameplay.get_health() == health
            assert str(enemy.get_active_animation()) == "Fab/Paragon/SentryHitFront"
            return {"damage_prevented": True, "sentry_attack": enemy_clip}
        finally:
            player.simulate_key("RightMouseButton", False)
            if modifier:
                player.simulate_key(modifier, False)
            enemy.destroy_actor()
            yield from until(left_grip, "Parry grip did not restore")

    yield from record("inward_parry", parry())
    yield from record("low_parry", parry("LeftControl"))
    yield from record("low_parry_back", parry("S"))

    def rest():
        yield from place()
        seat = prefix + "Poses/SeatedSwordRest"
        yield from tap("F6")
        yield from watch(seat)
        right_grip()
        yield from frames(190)
        assert active() == seat
        yield from tap("F6")
        yield from until(left_grip, "F6 did not stand Scarlett back up")
        assert active() != seat
        yield from tap("F6")
        yield from watch(seat)
        yield from tap("W")
        yield from until(left_grip, "Movement did not break the seated pose")
        return {"looped": True, "f6_cancel": True, "movement_cancel": True}

    yield from record("seated_rest", rest())


cases = run()
last_time = None


def tick(_delta):
    global last_time
    if world := editor.get_game_world():
        now = unreal.GameplayStatics.get_real_time_seconds(world)
        if now == last_time:
            return
        last_time = now
    try:
        next(cases)
        return
    except StopIteration:
        pass
    except Exception:
        results["setup"] = {"passed": False, "error": traceback.format_exc()}
    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    (saved / "katana_moveset_playtest.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("KATANA_MOVESET " + ("PASS" if results and all(case["passed"] for case in results.values()) else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
