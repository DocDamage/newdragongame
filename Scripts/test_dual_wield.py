"""Playtest both paired loadouts through Scarlett's normal input in Pirate Beach PIE."""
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
exec(compile(ast.Module([n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name in {"frames", "until", "platform"}],
                        type_ignores=[]), str(helper), "exec"))


def record(name, case):
    try:
        results[name] = {"passed": True, **(yield from case)}
    except Exception:
        results[name] = {"passed": False, "error": traceback.format_exc()}
    unreal.log(f"DUAL_WIELD_TEST {name}: {json.dumps(results[name])}")


def run():
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not start", 120)
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    action = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    floor = platform(world)

    def clip():
        return str(animation.get_active_rider_animation())

    def watch(expected, timeout=4):
        yield from until(lambda: clip() == expected, f"Expected {expected}, saw {clip()}", timeout)

    def tap(key):
        player.simulate_key(key, True)
        yield from frames(2)
        player.simulate_key(key, False)
        yield

    def position():
        movement.stop_movement_immediately()
        rot = unreal.Rotator(yaw=0)
        rider.set_actor_location_and_rotation(floor, rot, False, True)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        player.set_control_rotation(rot)
        yield from until(movement.is_moving_on_ground, "No walkable test floor")
        yield from frames(28)

    def equip(key, pair, weapon):
        if pair:
            player.simulate_key("LeftShift", True)
            yield
        try:
            yield from tap(key)
        finally:
            if pair:
                player.simulate_key("LeftShift", False)
        assert action.get_equipped_weapon() == weapon, f"{key} equipped {action.get_equipped_weapon()} instead of {weapon}"

    def props():
        return {part.get_name(): part for part in rider.get_components_by_class(unreal.StaticMeshComponent)}

    def assert_dual_mesh(mesh_name):
        parts = props()
        for prop, socket in (("HeldWeapon", "hand_r"), ("OffHandWeapon", "hand_l")):
            assert parts[prop].is_visible() and str(parts[prop].get_attach_socket_name()) == socket, prop
            assert parts[prop].static_mesh.get_name() == mesh_name

    def spawn(actor_class, offset):
        transform = unreal.Transform()
        transform.translation = rider.get_actor_location() + offset
        statics = unreal.get_default_object(unreal.GameplayStatics)
        mode = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        actor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, actor_class.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, mode))
        return statics.call_method("FinishSpawningActor", args=(actor, transform, mode))

    def target_at(x, height, scale):
        target = spawn(unreal.ScalebornPracticeTarget, unreal.Vector(x, 0, height))
        part = target.get_component_by_class(unreal.StaticMeshComponent)
        part.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
        target.set_actor_scale3d(scale)
        return target

    def handguns():
        yield from position()
        prefix = "DualWield/Pistols/"
        yield from equip("Comma", True, unreal.ScalebornRiderWeapon.DUAL_PISTOLS)
        yield from watch(prefix + "DrawBehindBack")
        yield from watch(prefix + "Idle")
        assert_dual_mesh("SM_HandCannon")

        player.simulate_key("W", True)
        try:
            yield from watch(prefix + "WalkForward")
            player.simulate_key("RightMouseButton", True)
            yield from watch(prefix + "AimForward")
        finally:
            player.simulate_key("W", False)
        yield from watch(prefix + "AimIdle")
        player.simulate_key("LeftControl", True)
        try:
            yield from watch(prefix + "CrouchAimIdle")
        finally:
            player.simulate_key("LeftControl", False)
            player.simulate_key("RightMouseButton", False)
        yield from position()
        yield from watch(prefix + "Idle")
        target = target_at(500, 18, unreal.Vector(.48, 2.9, 2.9))

        def ammo():
            return action.get_loaded_rounds(), action.get_off_hand_loaded_rounds()

        try:
            player.simulate_key("RightMouseButton", True)
            camera = unreal.GameplayStatics.get_player_camera_manager(world, 0)
            for _ in range(7):
                player.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(camera.get_camera_location(), target.get_actor_location()))
                yield from frames(3)
            for key, recoil, expected, hits in (
                ("LeftMouseButton", "FireRightAim", (5, 6), 1),
                ("LeftMouseButton", "FireLeftAim", (5, 5), 2),
                ("LeftAlt", "FireBothAim", (4, 4), 4),
            ):
                yield from tap(key)
                yield from watch(prefix + recoil)
                yield from until(lambda: ammo() == expected, f"{recoil} left {ammo()} rounds")
                assert target.hits == hits, f"{recoil} spent ammo with only {target.hits} total hits"
                yield from watch(prefix + "AimIdle")
            # All remaining rounds can be spent in a double volley.
            for remaining in range(3, -1, -1):
                yield from tap("LeftAlt")
                yield from watch(prefix + "FireBothAim")
                yield from watch(prefix + "AimIdle")
                assert ammo() == (remaining, remaining), ammo()
            yield from tap("LeftMouseButton")
            yield from watch(prefix + "DryRightAim")
            assert target.hits == 12 and ammo() == (0, 0)
            yield from watch(prefix + "AimIdle")
            yield from tap("R")
            yield from watch(prefix + "ReloadBoth")
            yield from until(lambda: ammo() == (6, 0), "Right and left handgun did not reload at separate contacts")
            yield from until(lambda: ammo() == (6, 6), "Left handgun did not reload")
            yield from watch(prefix + "AimIdle")
        finally:
            player.simulate_key("RightMouseButton", False)
            target.destroy_actor()
        yield from watch(prefix + "Idle")
        yield from position()
        player.simulate_key("W", True)
        try:
            yield from watch(prefix + "WalkForward")
            yield from until(lambda: rider.get_velocity().x > 110, "Scarlett did not advance")
            before = rider.get_actor_location().x
            yield from tap("LeftAlt")
            yield from watch(prefix + "FireAdvance")
        finally:
            player.simulate_key("W", False)
        yield from watch(prefix + "Idle")
        assert ammo() == (5, 5) and rider.get_actor_location().x - before >= 60
        yield from position()
        yield from watch(prefix + "Idle")
        player.simulate_key("LeftShift", True)
        yield
        try:
            yield from tap("Comma")
        finally:
            player.simulate_key("LeftShift", False)
        yield from watch(prefix + "LowerGuns")
        yield from until(lambda: action.get_equipped_weapon() == unreal.ScalebornRiderWeapon.NONE, "Handguns did not stow")
        yield from equip("Comma", False, unreal.ScalebornRiderWeapon.PISTOL)
        assert not props()["OffHandWeapon"].is_visible() and action.get_loaded_rounds() == 5
        return {"target_hits": 12, "separate_chambers": True, "two_stage_reload": True, "advancing_volley": True,
                "actorcore_draw_and_lower": True, "single_pistol_restored": True}

    yield from record("handguns", handguns())

    def daggers():
        yield from position()
        prefix = "DualWield/Daggers/"
        yield from equip("Hyphen", True, unreal.ScalebornRiderWeapon.DUAL_DAGGERS)
        yield from watch(prefix + "Equip")
        yield from watch(prefix + "Idle")
        assert_dual_mesh("SM_CurvedDagger")
        target = target_at(139, 15, unreal.Vector(.50, 1.55, 1.1))
        try:
            yield from tap("LeftMouseButton")
            yield from watch(prefix + "Center1")
            for step in range(2, 7):
                yield from tap("LeftMouseButton")
                yield from watch(prefix + f"Center{step}")
            yield from watch(prefix + "Idle")
            assert target.hits == 8, f"Six-move dagger chain landed {target.hits} hits"
            yield from tap("LeftAlt")
            yield from watch(prefix + "HeavyCenter")
            yield from watch(prefix + "Idle")
            assert target.hits == 10, f"The heavy dagger attack left {target.hits} hits"
            yield from tap("V")
            yield from watch(prefix + "DoubleStab")
            yield from watch(prefix + "Idle")
            assert target.hits == 12, f"Double stab left {target.hits} hits"
        finally:
            target.destroy_actor()

        player.simulate_key("RightMouseButton", True)
        try:
            yield from watch(prefix + "GuardStart")
            yield from watch(prefix + "GuardLoop")
        finally:
            player.simulate_key("RightMouseButton", False)
        yield from watch(prefix + "Idle")
        yield from tap("Q")
        yield from watch(prefix + "DodgeForward")
        yield from watch(prefix + "Idle")
        player.simulate_key("LeftControl", True)
        try:
            yield from watch(prefix + "CrouchIdle")
        finally:
            player.simulate_key("LeftControl", False)
        yield from tap("SpaceBar")
        yield from watch(prefix + "Jump")
        yield from tap("LeftMouseButton")
        yield from watch(prefix + "AirSlash")
        yield from watch(prefix + "Land")
        yield from watch(prefix + "Idle")

        # Read the existing sentry's windup so the simulated key arrives in the real parry window.
        sentry = spawn(unreal.ScalebornBeachSentry, unreal.Vector(148, 0, 0))
        enemy_clip = "Fab/Paragon/SentryAttack"
        catalog = unreal.load_asset("/Game/Scaleborn/Rider/Fab/DA_ScarlettParagonAnimations")
        enemy_attack = next(asset for key, asset in catalog.get_editor_property("clips").items() if str(key) == enemy_clip)
        try:
            yield from until(lambda: str(sentry.get_active_animation()) == enemy_clip, "Sentry never swung", 8)
            wait = max(0, round(enemy_attack.get_play_length() * .42 / 1.25 * 30) - 3)
            yield from frames(wait)
            player.simulate_key("RightMouseButton", True)
            yield from watch(prefix + "Parry")
            player.simulate_key("RightMouseButton", False)
            yield from tap("LeftMouseButton")
            yield from watch(prefix + "Riposte")
            yield from watch(prefix + "Idle")
            assert sentry.get_health() < 100, "The riposte animation failed to damage the sentry"
        finally:
            player.simulate_key("RightMouseButton", False)
            sentry.destroy_actor()

        player.simulate_key("LeftShift", True)
        yield
        try:
            yield from tap("Hyphen")
        finally:
            player.simulate_key("LeftShift", False)
        yield from watch(prefix + "Stow")
        yield from until(lambda: action.get_equipped_weapon() == unreal.ScalebornRiderWeapon.NONE, "Daggers did not stow")
        assert not props()["OffHandWeapon"].is_visible()
        return {"chain_moves": 6, "chain_hits": 8, "heavy_and_double_stab_hits": 4,
                "guard_evade_and_jumping_attack": True, "landed_and_parried": True, "offhand_stowed": True}

    yield from record("daggers", daggers())


sequence = run()
last = None


def step(_):
    global last
    world = editor.get_game_world()
    if world and world.get_world_settings():
        now = unreal.GameplayStatics.get_time_seconds(world)
        if now == last:
            return
        last = now
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        results["setup"] = {"passed": False, "error": traceback.format_exc()}
    output = project / "Saved/dual_wield_playtest.json"
    output.write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("DUAL_WIELD_TEST " + ("PASS" if results and all(r["passed"] for r in results.values()) else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
