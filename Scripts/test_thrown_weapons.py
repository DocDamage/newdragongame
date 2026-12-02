"""Playtest Scarlett's new thrown weapons and enumerate equipable weapon models in PIE."""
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
    unreal.log(f"THROWN_WEAPONS_TEST {name}: {json.dumps(results[name])}")


def run():
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not start", 120)
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    anim = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    floor = platform(world)
    cube = unreal.load_asset("/Engine/BasicShapes/Cube")
    weapon = unreal.ScalebornRiderWeapon

    def tap(key):
        player.simulate_key(key, True)
        yield from frames(2)
        player.simulate_key(key, False)
        yield

    def clip():
        return str(anim.get_active_rider_animation())

    def at_start():
        movement.stop_movement_immediately()
        facing = unreal.Rotator(yaw=0)
        rider.set_actor_location_and_rotation(floor, facing, False, True)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        player.set_control_rotation(facing)
        yield from until(movement.is_moving_on_ground, "No walkable test floor", 10)
        yield from frames(38)

    def component(name):
        return next(part for part in rider.get_components_by_class(unreal.StaticMeshComponent) if part.get_name() == name)

    def equip(key, expected, shifted=False):
        if shifted:
            player.simulate_key("LeftShift", True)
            yield
        try:
            yield from tap(key)
        finally:
            if shifted:
                player.simulate_key("LeftShift", False)
        yield from until(lambda: actions.get_equipped_weapon() == expected,
                         f"{key} did not equip {expected}, saw {actions.get_equipped_weapon()}", 8)
        yield from frames(68)

    def spawn_actor(actor_class, offset):
        transform = unreal.Transform()
        transform.translation = rider.get_actor_location() + offset
        statics = unreal.get_default_object(unreal.GameplayStatics)
        mode = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        actor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, actor_class.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, mode))
        statics.call_method("FinishSpawningActor", args=(actor, transform, mode))
        return actor

    def spawn(actor_class, offset, scale):
        actor = spawn_actor(actor_class, offset)
        part = actor.get_component_by_class(unreal.StaticMeshComponent)
        if actor_class == unreal.StaticMeshActor:
            part.set_mobility(unreal.ComponentMobility.MOVABLE)
        assert part.set_static_mesh(cube), f"Failed to set collision mesh on {actor.get_name()}"
        actor.set_actor_scale3d(scale)
        return actor

    def shuriken():
        yield from at_start()
        yield from equip("Backslash", weapon.SHURIKEN)
        held = component("HeldWeapon")
        target = spawn(unreal.ScalebornPracticeTarget, unreal.Vector(640, 0, 16), unreal.Vector(.48, 2.2, 2.9))
        camera = unreal.GameplayStatics.get_player_camera_manager(world, 0)
        try:
            for _ in range(7):
                look = unreal.MathLibrary.find_look_at_rotation(camera.get_camera_location(), target.get_actor_location())
                player.set_control_rotation(look)
                yield from frames(3)
            for expected, hits in (("SM_LeafShuriken", 1), ("SM_SerratedShuriken", 2)):
                assert held.static_mesh.get_name() == expected and held.is_visible(), (
                    expected, held.static_mesh.get_name(), held.is_visible(), clip(), target.hits)
                yield from tap("LeftMouseButton")
                yield from until(lambda: clip() == "Fab/Paragon/SwordThrow", "The shuriken throw animation did not play", 5)
                yield from until(lambda: bool(unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornShuriken")),
                                 "The throw never launched a projectile", 5)
                assert not held.is_visible(), "The star stayed in Scarlett's hand during flight"
                yield from until(lambda: target.hits == hits, f"{expected} never hit the practice target", 5)
                yield from until(lambda: clip() != "Fab/Paragon/SwordThrow" and held.is_visible(), "The next star never became ready", 5)
                if hits == 1:
                    yield from tap("Four")
                    yield from until(lambda: held.static_mesh.get_name() == "SM_SerratedShuriken",
                                     f"Model switch stayed on {held.static_mesh.get_name()}, active {clip()}", 5)
        finally:
            target.destroy_actor()
        yield from equip("Backslash", weapon.NONE)
        return {"models": 2, "animated_projectile_hits": 2}

    yield from record("shuriken", shuriken())

    def chain_knives():
        yield from at_start()
        yield from equip("Backslash", weapon.CHAIN_KNIVES, shifted=True)
        held, offhand, links = (component(name) for name in ("HeldWeapon", "OffHandWeapon", "ChainKnifeLinks"))
        asset_path = "/Game/Scaleborn/Rider/Weapons/Loadouts/ChainKnife/SM_ChainKnife"
        expected = unreal.load_asset(asset_path) if unreal.EditorAssetLibrary.does_asset_exist(asset_path) else None
        assert held.static_mesh == offhand.static_mesh, "The two chain knives use different meshes"
        if expected:
            assert held.static_mesh == expected, "The imported FBX must replace both placeholder meshes"
            assert held.get_attach_socket_name() == "hand_r" and offhand.get_attach_socket_name() == "hand_l"
        assert held.is_visible() and offhand.is_visible() and links.is_visible() and links.get_instance_count() > 4
        target = spawn(unreal.ScalebornPracticeTarget, unreal.Vector(246, 0, 25), unreal.Vector(.5, 2, 1.8))
        try:
            yield from tap("LeftMouseButton")
            yield from until(lambda: clip() == "DualWield/ChainKnives/Center1", "A chain strike did not start", 4)
            yield from until(lambda: links.get_instance_count() >= 22, "The chain never visibly extended", 4)
            yield from until(lambda: target.hits == 1, "The right chain missed the ranged target", 5)
            yield from tap("LeftMouseButton")
            yield from until(lambda: clip() == "DualWield/ChainKnives/Center2", "The left follow-up did not chain", 5)
            yield from until(lambda: target.hits == 2, "The left chain missed the ranged target", 5)
            yield from until(lambda: clip() == "DualWield/ChainKnives/Idle" and links.get_instance_count() < 22,
                             "The blades did not return to Scarlett's hands", 5)

            wall = spawn(unreal.StaticMeshActor, unreal.Vector(118, 0, 6), unreal.Vector(.2, 2, 2))
            wall.static_mesh_component.set_collision_profile_name("BlockAll")
            try:
                yield from tap("LeftMouseButton")
                yield from until(lambda: clip() == "DualWield/ChainKnives/Center1", "The blocked sweep did not start", 5)
                yield from until(lambda: clip() == "DualWield/ChainKnives/Idle", "The blocked sweep did not finish", 5)
                assert target.hits == 2, "The chain hit through solid cover"
            finally:
                wall.destroy_actor()
        finally:
            target.destroy_actor()
        for number in range(1, 9):
            yield from tap("LeftMouseButton")
            motion = f"DualWield/ChainKnives/Center{number}"
            yield from until(lambda: clip() == motion, f"Expected {motion}, got {clip()}", 5)
        yield from until(lambda: clip() == "DualWield/ChainKnives/Idle", "The eight-cut combo did not finish", 5)
        for key, motion in (("LeftAlt", "HeavyCenter"), ("V", "RisingCross"), ("Q", "DodgeForward")):
            yield from tap(key)
            yield from until(lambda: clip() == f"DualWield/ChainKnives/{motion}", f"Expected {motion}, got {clip()}", 5)
            yield from until(lambda: clip() == "DualWield/ChainKnives/Idle", f"{motion} did not return to idle", 5)
        player.simulate_key("RightMouseButton", True)
        try:
            yield from until(lambda: clip() == "DualWield/ChainKnives/GuardLoop", "Chain guard loop did not play", 5)
        finally:
            player.simulate_key("RightMouseButton", False)
        yield from until(lambda: clip() == "DualWield/ChainKnives/Idle", "Chain guard did not release", 5)
        model = held.static_mesh.get_name()
        yield from equip("Backslash", weapon.NONE, shifted=True)
        assert not offhand.is_visible() and not links.is_visible()
        return {"blade_model": model, "left_and_right_ranged_hits": 2, "blocked_by_cover": True, "chains_retracted": True,
                "center_combo_attacks": 8, "heavy_finisher_evade_and_guard": True}

    yield from record("chain_knives", chain_knives())

    def chain_grapples():
        yield from at_start()
        yield from equip("Backslash", weapon.CHAIN_KNIVES, shifted=True)
        fixtures = []
        idle = "DualWield/ChainKnives/Idle"

        def watch(stage):
            motion = f"DualWield/ChainKnives/Grapple{stage}"
            try:
                yield from until(lambda: clip() == motion, f"Expected chain {stage}", 8)
            except AssertionError as failure:
                raise AssertionError(f"{failure}. Got {clip()} and {player.get_traversal_prompt()}") from failure

        def sentry():
            target = spawn_actor(unreal.ScalebornBeachSentry, unreal.Vector(420, 0, 5))
            fixtures.append(target)
            target.set_actor_tick_enabled(False)
            move = target.get_component_by_class(unreal.CharacterMovementComponent)
            move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
            yield from until(move.is_moving_on_ground, "Sentry missed the test platform")
            return target, move

        def pull(target, target_clip):
            start = target.get_actor_location()
            yield from until(lambda: "Chain grab" in player.get_traversal_prompt(),
                             f"No chain grab prompt for {target.get_name()}", 10)
            yield from tap("E")
            yield from watch("Cast")
            yield from watch("Pull")
            assert target_clip().endswith("Pull"), target_clip()
            yield from watch("Hold")
            assert target_clip().endswith("Hold"), target_clip()
            pulled = (target.get_actor_location() - start).length()
            assert pulled > 245, f"The pull only traveled {pulled:.1f} cm"
            return round(pulled)

        try:
            target, move = yield from sentry()
            start_health = target.get_health()
            pulled = yield from pull(target, lambda: str(target.get_active_animation()))
            yield from tap("LeftMouseButton")
            yield from watch("Slam")
            assert str(target.get_active_animation()).endswith("/VictimSlam")
            yield from until(lambda: target.get_health() < start_health and move.is_moving_on_ground(),
                             "The slam did not damage and release the sentry")
            slam_damage = round(start_health - target.get_health())
            target.destroy_actor()
            yield from until(lambda: clip() == idle, "Slam did not return to idle")

            target, move = yield from sentry()
            start_health = target.get_health()
            yield from pull(target, lambda: str(target.get_active_animation()))
            start = target.get_actor_location()
            player.simulate_key("D", True)
            try:
                yield from frames(4)
                yield from tap("V")
                yield from watch("ThrowRight")
            finally:
                player.simulate_key("D", False)
            assert str(target.get_active_animation()).endswith("/VictimThrow")
            yield from until(lambda: target.get_actor_location().z - start.z > 35, "Thrown sentry never left the floor")
            yield from until(lambda: target.get_health() < start_health and move.is_moving_on_ground(),
                             "The throw did not damage and release the sentry")
            side_throw = round(target.get_actor_location().y - start.y)
            assert side_throw > 235, f"The side throw only traveled {side_throw} cm"
            target.destroy_actor()
            yield from until(lambda: clip() == idle, "Throw did not return to idle")

            target, move = yield from sentry()
            start_health = target.get_health()
            wall = spawn(unreal.StaticMeshActor, unreal.Vector(230, 0, 25), unreal.Vector(.25, 2, 3))
            fixtures.append(wall)
            wall.static_mesh_component.set_collision_profile_name("BlockAll")
            yield from frames(8)
            assert "Chain grab" not in player.get_traversal_prompt(), "Chain could target through solid cover"
            yield from tap("E")
            yield from frames(19)
            assert clip() == idle and move.is_moving_on_ground(), "Chain grab began through solid cover"
            wall.destroy_actor()

            yield from until(lambda: "Chain grab" in player.get_traversal_prompt(), "The chain did not reacquire the sentry")
            yield from tap("E")
            yield from watch("Cast")
            target.set_actor_location(target.get_actor_location() + unreal.Vector(0, 385, 0), False, True)
            yield from watch("Miss")
            assert move.is_moving_on_ground() and target.get_health() == start_health
            yield from until(lambda: clip() == idle, "A whiff left Scarlett stuck")
            target.set_actor_location(rider.get_actor_location() + unreal.Vector(420, 0, 5), False, True)
            yield from pull(target, lambda: str(target.get_active_animation()))
            yield from tap("E")
            yield from watch("Release")
            assert str(target.get_active_animation()).endswith("/VictimRelease")
            yield from until(move.is_moving_on_ground, "Release left the sentry immobilized")
            assert target.get_health() == start_health
            target.destroy_actor()
            yield from until(lambda: clip() == idle, "Release did not return to idle")

            enemy = next(actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornPopulationCharacter)
                         if str(actor.get_population_id()) == "Crouching_Goblin")
            enemy.set_actor_tick_enabled(False)
            enemy.set_actor_location(rider.get_actor_location() + unreal.Vector(415, 0, 11), False, True)
            move = enemy.get_component_by_class(unreal.CharacterMovementComponent)
            fixtures.append(enemy)
            move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
            yield from until(move.is_moving_on_ground, "Goblin missed the platform")
            start_health = enemy.get_population_health()
            yield from pull(enemy, lambda: str(enemy.get_population_clip()))
            yield from tap("Q")
            yield from until(move.is_moving_on_ground, "Cancel left the regional enemy immobilized")
            assert enemy.get_population_health() == start_health
            yield from until(lambda: clip() == idle, "Cancel did not return to idle")
            enemy.set_actor_location(rider.get_actor_location() + unreal.Vector(415, 0, 11), False, True)
            move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
            yield from until(move.is_moving_on_ground, "Goblin missed the platform after reset")
            yield from pull(enemy, lambda: str(enemy.get_population_clip()))
            yield from tap("V")
            yield from watch("Throw")
            assert str(enemy.get_population_clip()) == "A_GatherChainThrow"
            yield from until(lambda: enemy.get_population_health() < start_health and move.is_moving_on_ground(),
                             "A thrown regional enemy did not take damage and land")
            enemy.destroy_actor()
        finally:
            for fixture in fixtures:
                if unreal.SystemLibrary.is_valid(fixture):
                    fixture.destroy_actor()
        yield from equip("Backslash", weapon.NONE, shifted=True)
        return {"pull_cm": pulled, "slam_damage": slam_damage, "side_throw_cm": side_throw, "wall_blocked": True,
                "miss_recovered": True, "safe_release_and_cancel": True, "regional_enemy_reaction": "Crouching_Goblin"}

    yield from record("chain_grapples", chain_grapples())

    def models(key, expected, count, shifted=False):
        yield from equip(key, expected, shifted=shifted)
        held = component("HeldWeapon")
        names = []
        for _ in range(count):
            name = held.static_mesh.get_name()
            assert name not in names, (expected, name, names)
            names.append(name)
            yield from tap("Four")
        assert held.static_mesh.get_name() == names[0], (expected, names)
        return names

    def inventory():
        yield from at_start()
        axes = yield from models("Two", weapon.AXE, 8)
        royal_guard = "SM_RoyalGuardGoldenAxe"
        assert royal_guard in axes, axes
        for _ in range(axes.index(royal_guard)):
            yield from tap("Four")
        held = component("HeldWeapon")
        assert held.static_mesh.get_name() == royal_guard and held.is_visible()
        assert str(held.get_attach_socket_name()) == "hand_r"
        target = spawn(unreal.ScalebornPracticeTarget, unreal.Vector(155, 0, 16), unreal.Vector(.48, 1.55, 1.1))
        try:
            yield from tap("LeftMouseButton")
            chop = "Fab/Warrax/Chop"
            yield from until(lambda: clip() == chop, "Royal Guard axe did not play the first axe strike")
            yield from until(lambda: target.hits == 1, "Royal Guard axe did not damage the target")
            yield from until(lambda: clip() != chop, "Royal Guard axe did not recover from the strike")
        finally:
            target.destroy_actor()
        yield from equip("Two", weapon.NONE)
        poles = yield from models("Slash", weapon.POLEARM, 26)
        staves = [name for name in poles if "Staff" in name or "Arcanexus" in name]
        assert len(staves) == 24, staves
        yield from equip("Slash", weapon.NONE)
        swords = yield from models("RightBracket", weapon.SWORD_SHIELD, 6, shifted=True)
        shield = component("EquippedShield")
        shields = []
        player.simulate_key("LeftShift", True)
        try:
            yield
            for _ in range(4):
                shields.append(shield.static_mesh.get_name())
                yield from tap("Four")
        finally:
            player.simulate_key("LeftShift", False)
        assert len(set(shields)) == 4 and shield.static_mesh.get_name() == shields[0], shields
        yield from equip("RightBracket", weapon.NONE, shifted=True)
        greatswords = yield from models("Equals", weapon.GREAT_SWORD, 4)
        yield from equip("Equals", weapon.NONE)
        return {"axes": axes, "royal_guard_axe_hits": 1, "staves": staves, "swords": swords,
                "shields": shields, "greatswords": greatswords}

    yield from record("inventory", inventory())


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
    output = project / "Saved/thrown_weapon_playtest.json"
    output.write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("THROWN_WEAPONS_TEST " + ("PASS" if results and all(r["passed"] for r in results.values()) else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
