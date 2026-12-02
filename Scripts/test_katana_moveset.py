"""Exercise the single-katana moves via their normal inputs in Pirate Beach PIE."""

import ast
import json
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

    yield from place()
    yield from tap("LeftMouseButton")
    yield from tap("R")
    yield from until(lambda: action.get_blade_style() == unreal.ScalebornBladeStyle.SINGLE, "Single katana did not draw")
    yield from frames(45)
    props = {part.get_name(): part for part in rider.get_components_by_class(unreal.StaticMeshComponent)}
    left, right = props["LeftKatana"], props["RightKatana"]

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
        enemy_clip = "Fab/Paragon/SentryAttack"
        library = unreal.load_asset("/Game/Scaleborn/Rider/Fab/DA_ScarlettParagonAnimations")
        enemy_attack = next(asset for key, asset in library.get_editor_property("clips").items() if str(key) == enemy_clip)
        gameplay = player.get_fab_gameplay()
        health = gameplay.get_health()
        try:
            yield from until(lambda: str(enemy.get_active_animation()) == enemy_clip, "Sentry never swung", 12)
            started = unreal.GameplayStatics.get_time_seconds(world)
            guard_at = max(0, enemy_attack.get_play_length() * .42 / 1.25 - .12)
            yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) - started >= guard_at,
                             "The sentry swing did not reach the parry window", 4)
            if modifier:
                player.simulate_key(modifier, True)
            player.simulate_key("RightMouseButton", True)
            yield from watch(prefix + ("Parries/LowParry" if modifier else "Parries/InwardParry"))
            right_grip()
            assert gameplay.get_health() == health
            assert str(enemy.get_active_animation()) == "Fab/Paragon/SentryHitFront"
            return {"damage_prevented": True}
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
    (project / "Saved/katana_moveset_playtest.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("KATANA_MOVESET " + ("PASS" if results and all(case["passed"] for case in results.values()) else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
