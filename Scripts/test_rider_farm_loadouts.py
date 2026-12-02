"""Exercise Scarlett's defeat, farm, and equipment controls in Pirate Beach PIE."""
import ast
import json
import math
from pathlib import Path
from time import monotonic
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
output = project / "Saved/rider_farm_loadouts_playtest.json"
results = {}
helper = project / "Scripts/test_rider_animation_catalog.py"
tree = ast.parse(helper.read_text(encoding="utf-8-sig"))
names = {"frames", "until", "platform", "mount"}
exec(compile(ast.Module([node for node in tree.body if isinstance(node, ast.FunctionDef) and node.name in names],
                        type_ignores=[]), str(helper), "exec"))


def record(name, case):
    try:
        results[name] = {"passed": True, **(yield from case)}
    except Exception:
        results[name] = {"passed": False, "error": traceback.format_exc()}
    unreal.log(f"SCARLETT FARM LOADOUT {name}: {json.dumps(results[name])}")


def run():
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not start", 120)
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    start = rider.get_actor_location()
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    anim = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    move = rider.get_component_by_class(unreal.CharacterMovementComponent)
    stats = player.get_fab_gameplay()
    height = rider.capsule_component.get_scaled_capsule_half_height()
    enemies = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornBeachSentry)
    for enemy in enemies:
        enemy.set_actor_tick_enabled(False)
    floor = platform(world)

    def clip():
        return str(anim.get_active_rider_animation())

    def tap(key):
        shifted = key == "Shift+RightBracket"
        if shifted:
            key = "RightBracket"
            player.simulate_key("LeftShift", True)
            yield
        player.simulate_key(key, True)
        try:
            yield from frames(2)
        finally:
            player.simulate_key(key, False)
            if shifted:
                player.simulate_key("LeftShift", False)
        yield

    def at(point, yaw=0):
        move.stop_movement_immediately()
        rot = unreal.Rotator(yaw=yaw)
        rider.set_actor_location_and_rotation(point, rot, False, True)
        player.set_control_rotation(rot)
        move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(move.is_moving_on_ground, f"No walkable ground at {point}", 8)
        yield from frames(22)

    def spawn(cls, point):
        transform = unreal.Transform()
        transform.translation = point
        api = unreal.get_default_object(unreal.GameplayStatics)
        mode = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        actor = api.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, cls.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, mode))
        api.call_method("FinishSpawningActor", args=(actor, transform, mode))
        return actor

    def fixtures(kind):
        return [actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornRiderInteractable)
                if actor.get_editor_property("interaction") == kind]

    def approach(target, desired, preferred):
        for offset in preferred:
            point = target.get_actor_location() + offset + unreal.Vector(0, 0, height + 23)
            yield from at(point)
            to_target = target.get_actor_location() - rider.get_actor_location()
            player.set_control_rotation(unreal.Rotator(yaw=math.degrees(math.atan2(to_target.y, to_target.x))))
            yield from frames(5)
            if desired in player.get_traversal_prompt():
                return
        raise AssertionError(f"{desired} unavailable at {target.get_actor_location()}, rider at {rider.get_actor_location()}")

    def milking():
        cow = fixtures(unreal.ScalebornInteraction.COW)[0]
        left = cow.get_actor_right_vector()
        forward = cow.get_actor_forward_vector()
        yield from approach(cow, "Milk cow", (left * 137 - forward * 44, left * 105 - forward * 36,
                                               -left * 95 - forward * 45))
        before = actions.get_milk_collected()
        yield from tap("E")
        yield from until(lambda: clip() == "Mixamo/Farming/Cow_Milking", f"Missing milk clip {clip()}", 6)
        yield from until(lambda: actions.get_milk_collected() == before + 1, "Milking did not award a pail", 12)
        yield from until(lambda: clip() != "Mixamo/Farming/Cow_Milking", "Milking did not end", 10)
        assert "Milk cow" not in player.get_traversal_prompt(), "Cow immediately gave another pail"
        return {"pails": actions.get_milk_collected(), "cooldown": True}

    yield from record("milk_cow", milking())

    def wheelbarrow():
        barrow = fixtures(unreal.ScalebornInteraction.WHEELBARROW)[0]
        assert barrow.is_wheelbarrow_loaded(), "Barrow has no starting cargo"
        facing = barrow.get_actor_forward_vector()
        yield from approach(barrow, "Push wheelbarrow", (-facing * 130, -facing * 163))
        yield from tap("E")
        yield from until(lambda: barrow.is_activated(), f"Scarlett did not take the barrow: {clip()}", 7)
        yield from until(lambda: clip() == "Mixamo/Farming/Wheelbarrow_Idle", f"No barrow idle {clip()}", 4)
        before = barrow.get_actor_location()
        player.simulate_key("W", True)
        try:
            samples = set()
            for i in range(100):
                samples.add(clip())
                if (barrow.get_actor_location() - before).length() > 70:
                    break
                if i in (20, 50):
                    unreal.log(f"SCARLETT CART {clip()} rider {rider.get_actor_location()} "
                               f"speed {rider.get_velocity()} acceleration {move.get_current_acceleration()} "
                               f"barrow {barrow.get_actor_location()}")
                yield
            assert "Mixamo/Farming/Wheelbarrow_Walk" in samples, sorted(samples)
            assert (barrow.get_actor_location() - before).length() > 70, "Barrow did not move"
        finally:
            player.simulate_key("W", False)
        yield from frames(15)
        player.simulate_key("D", True)
        try:
            yield from until(lambda: "Wheelbarrow_Walk_Turn" in clip(), f"No turning clip {clip()}", 6)
        finally:
            player.simulate_key("D", False)
        yield from frames(20)
        yield from tap("LeftMouseButton")
        yield from until(lambda: clip() == "Mixamo/Farming/Wheelbarrow_Dump", f"Missing dump clip {clip()}", 6)
        yield from until(lambda: not barrow.is_wheelbarrow_loaded(), "Dump did not release cargo", 8)
        assert any(crate.get_owner() is None and any(p.is_simulating_physics() for p in
                   crate.get_components_by_class(unreal.StaticMeshComponent))
                   for crate in fixtures(unreal.ScalebornInteraction.CRATE)), "Dumped cargo has no physics"
        yield from until(lambda: clip() != "Mixamo/Farming/Wheelbarrow_Dump", "Dump did not finish", 8)
        yield from tap("E")
        yield from until(lambda: not barrow.is_activated(), "E did not park the barrow", 6)
        return {"pushed_cm": round((barrow.get_actor_location() - before).length()), "dumped_physical_crate": True}

    yield from record("wheelbarrow", wheelbarrow())

    def wait_weapon(key, weapon):
        yield from tap(key)
        yield from until(lambda: actions.get_equipped_weapon() == weapon, f"{key} did not equip {weapon}", 5)
        yield from frames(95)

    def firearm(kind, key, expected_mesh, capacity):
        yield from at(floor)
        weapon = getattr(unreal.ScalebornRiderWeapon, kind.upper())
        yield from wait_weapon(key, weapon)
        held = next(part for part in rider.get_components_by_class(unreal.StaticMeshComponent) if part.get_name() == "HeldWeapon")
        assert held.static_mesh.get_name() == expected_mesh, held.static_mesh.get_name()
        wanted_walk = f"Weapons/{kind}/WalkForward"
        player.simulate_key("W", True)
        try:
            yield from until(lambda: clip() == wanted_walk, f"Did not play new {kind} walk, saw {clip()}", 6)
        finally:
            player.simulate_key("W", False)
        yield from frames(12)
        player.simulate_key("RightMouseButton", True)
        try:
            yield from until(lambda: clip() == f"Mannequin/{kind}/MF_{kind}_Idle_ADS", f"No {kind} aim", 5)
            target = spawn(unreal.ScalebornPracticeTarget, rider.get_actor_location() + unreal.Vector(500, 0, 20))
            part = target.get_component_by_class(unreal.StaticMeshComponent)
            part.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
            target.set_actor_scale3d(unreal.Vector(.5, 2, 2.7))
            camera = unreal.GameplayStatics.get_player_camera_manager(world, 0)
            for _ in range(8):
                look = unreal.MathLibrary.find_look_at_rotation(camera.get_camera_location(), target.get_actor_location())
                player.set_control_rotation(look)
                yield from frames(3)

            released = f"Mannequin/{kind}/MM_{kind}_Fire"
            for shot in range(capacity):
                yield from tap("LeftMouseButton")
                yield from until(lambda: clip() == released, f"No recoil clip on shot {shot + 1}: {clip()}", 5)
                yield from until(lambda: actions.get_loaded_rounds() == capacity - shot - 1, "Shot did not spend a round", 5)
                yield from until(lambda: clip() != released, "Recoil did not finish", 7)
                yield from frames(10)
            assert target.hits == capacity, f"Expected {capacity} hits, got {target.hits}"
            yield from tap("LeftMouseButton")
            dry = f"Mannequin/{kind}/MM_{kind}_DryFire"
            yield from until(lambda: clip() == dry, f"Empty trigger did not dry-fire: {clip()}", 5)
            yield from until(lambda: clip() != dry, "Dry fire did not finish", 6)
            assert target.hits == capacity and actions.get_loaded_rounds() == 0
            yield from frames(10)
            yield from tap("R")
            yield from until(lambda: clip() == f"Mannequin/{kind}/MM_{kind}_Reload", f"Missing {kind} reload", 6)
            yield from until(lambda: actions.get_loaded_rounds() == capacity, "Reload did not refill the weapon", 9)
            hits = target.hits
            target.destroy_actor()
        finally:
            player.simulate_key("RightMouseButton", False)
        yield from frames(55)
        yield from wait_weapon(key, unreal.ScalebornRiderWeapon.NONE)
        return {"imported_mesh": expected_mesh, "hits": hits, "dry_fire_and_reload": True, "new_walk": wanted_walk}

    yield from record("pistol", firearm("Pistol", "Comma", "SM_HandCannon", 6))
    yield from record("rifle", firearm("Rifle", "Period", "SM_LeverRifle", 5))

    def melee_models():
        yield from at(floor)
        yield from wait_weapon("Shift+RightBracket", unreal.ScalebornRiderWeapon.SWORD_SHIELD)
        props = {part.get_name(): part for part in rider.get_components_by_class(unreal.StaticMeshComponent)}
        held, shield = props["HeldWeapon"], props["EquippedShield"]
        first = held.static_mesh.get_name()
        assert first == "SM_Excalibur", first
        yield from tap("Four")
        assert held.static_mesh.get_name() != first
        old_shield = shield.static_mesh.get_name()
        assert old_shield == "SM_KrakenShield", old_shield
        player.simulate_key("LeftShift", True)
        try:
            yield from tap("Four")
        finally:
            player.simulate_key("LeftShift", False)
        assert shield.static_mesh.get_name() != old_shield
        yield from wait_weapon("Equals", unreal.ScalebornRiderWeapon.GREAT_SWORD)
        assert held.static_mesh.get_name() == "SM_AshenOath"
        yield from tap("Four")
        assert held.static_mesh.get_name() == "SM_Blackthorn"
        yield from wait_weapon("Equals", unreal.ScalebornRiderWeapon.NONE)
        return {"sword": first, "shield": old_shield, "greatsword_model_cycle": True}

    yield from record("melee_models", melee_models())

    def lethal():
        yield from at(floor)
        damage_source = spawn(unreal.TargetPoint, rider.get_actor_location() + unreal.Vector(400, 0, 0))
        chosen = "Mannequin/Death/MM_Death_Front_02"
        assert player.set_rider_gameplay_animation_binding(chosen)
        unreal.GameplayStatics.apply_damage(rider, stats.get_max_health() + 200, None, damage_source, None)
        assert actions.is_defeated() and stats.get_health() == 0
        assert clip() == chosen and move.movement_mode == unreal.MovementMode.MOVE_NONE, clip()
        yield from until(lambda: not actions.is_defeated(), "Respawn did not clear defeat", 10)
        assert stats.get_health() == stats.get_max_health()
        assert (rider.get_actor_location() - start).length() < 220
        before = rider.get_actor_location()
        player.simulate_key("W", True)
        try:
            yield from until(lambda: (rider.get_actor_location() - before).length() >= 25, "Input stayed locked after respawn", 5)
        finally:
            player.simulate_key("W", False)
        return {"death_clip": chosen, "restored_health": stats.get_health(), "spawn_and_controls_restored": True}

    yield from record("death_and_respawn", lethal())

    def mounted_defeat():
        dragon = yield from mount(world, player, rider)
        yield from until(player.is_controlling_dragon, "Mount did not finish", 12)
        unreal.GameplayStatics.apply_damage(rider, stats.get_max_health() + 100, None, dragon, None)
        assert actions.is_defeated() and "Riding/Bow_Arrow/Death/" in clip(), clip()
        yield from until(lambda: not actions.is_defeated(), "Mounted rider did not respawn", 10)
        assert player.get_controlled_pawn() == rider and rider.get_attach_parent_actor() is None
        return {"mounted_death_and_repossession": True}

    yield from record("mounted_death", mounted_defeat())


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
    output.write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("SCARLETT FARM LOADOUT " + ("PASS" if results and all(r["passed"] for r in results.values()) else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(step)
