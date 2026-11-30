"""Play a real enemy ballista, firearm transitions, and the five boss-gated shard sites in PIE."""
import ast
import json
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
results = {}
only = set(os.getenv("SCALEBORN_SIEGE_TEST", "").split(",")) - {""}
helpers = project / "Scripts/test_rider_animation_catalog.py"
tree = ast.parse(helpers.read_text(encoding="utf-8-sig"))
exec(compile(ast.Module([n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name in {"frames", "until", "platform"}],
                        type_ignores=[]), str(helpers), "exec"))


def record(name, case):
    if only and name not in only:
        return
    try:
        results[name] = {"passed": True, **(yield from case)}
    except Exception:
        results[name] = {"passed": False, "error": traceback.format_exc()}
    unreal.log(f"SCALEBORN SIEGE {name} {json.dumps(results[name])}")


def run():
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not start", 140)
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    floor = platform(world)
    height = rider.capsule_component.get_scaled_capsule_half_height()
    region_system = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)[0]

    def actors(kind):
        return unreal.GameplayStatics.get_all_actors_of_class(world, kind)

    def clip():
        return str(animation.get_active_rider_animation())

    def tap(key):
        player.simulate_key(key, True)
        yield from frames(2)
        player.simulate_key(key, False)
        yield

    def teleport(point, yaw=0, mode=unreal.MovementMode.MOVE_FALLING):
        movement.stop_movement_immediately()
        rot = unreal.Rotator(yaw=yaw)
        movement.set_movement_mode(mode)
        rider.set_actor_location_and_rotation(point, rot, False, True)
        player.set_control_rotation(rot)

    def equip(key, kind):
        yield from tap(key)
        yield from until(lambda: actions.get_equipped_weapon() == kind, f"Could not equip {kind} with {key}", 6)
        yield from frames(62)

    def held_name():
        prop = next(p for p in rider.get_components_by_class(unreal.StaticMeshComponent) if p.get_name() == "HeldWeapon")
        return prop.static_mesh.get_name()

    def temp_actor(kind, location, scale=None):
        transform = unreal.Transform()
        transform.translation = location
        if scale:
            transform.scale3d = scale
        config = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        statics = unreal.get_default_object(unreal.GameplayStatics)
        a = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, kind.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, config))
        statics.call_method("FinishSpawningActor", args=(a, transform, config))
        return a

    def siege():
        engines = actors(unreal.ScalebornBallista)
        chosen = next(a for a in engines if "Ballista.WreckApproach" in [str(t) for t in a.tags])
        gunner = chosen.get_gunner()
        assert gunner and gunner.get_health() > 0
        for enemy in actors(unreal.ScalebornBeachSentry):
            enemy.set_actor_tick_enabled(enemy == gunner)
        stats = player.get_fab_gameplay()
        start_hp = stats.get_health()
        target = chosen.get_actor_location() + chosen.get_actor_forward_vector() * 1275 + unreal.Vector(0, 0, 300)
        muzzle_area = chosen.get_actor_location() + chosen.get_actor_forward_vector() * 610 + unreal.Vector(0, 0, 170)
        blocker = temp_actor(unreal.StaticMeshActor, muzzle_area, unreal.Vector(3.0, 6.0, 5.0))
        blocker.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        blocker.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
        blocker.static_mesh_component.set_collision_profile_name("BlockAll")
        teleport(target, mode=unreal.MovementMode.MOVE_NONE)
        yield from frames(105)
        assert chosen.get_shots_fired() == 0, "Sight-blocked ballista fired"
        blocker.destroy_actor()
        yield from until(lambda: chosen.get_shots_fired() > 0, "Operator did not fire on Scarlett", 9)
        yield from until(lambda: stats.get_health() < start_hp, f"Bolt fired but did not damage Scarlett at {target}", 5)
        shots = chosen.get_shots_fired()
        unreal.GameplayStatics.apply_damage(gunner, 1000, player, rider, None)
        assert chosen.get_gunner() is None
        yield from frames(175)
        assert chosen.get_shots_fired() == shots, "Defeated operator continued firing"
        unreal.GameplayStatics.apply_damage(chosen, 1000, player, rider, None)
        assert not chosen.is_operational(), "Ballista did not break"
        assert len(engines) == 2, [(a.get_name(), str(list(a.tags))) for a in engines]
        return {"cover_blocked_aim": True, "bolt_damage": round(start_hp - stats.get_health()),
                "crew_death_stopped_fire": True, "emplacements": len(engines)}

    yield from record("ballista", siege())

    def arms():
        teleport(floor)
        yield from until(movement.is_moving_on_ground, "No test ground", 7)
        yield from equip("Hyphen", unreal.ScalebornRiderWeapon.KNIFE)
        assert held_name() == "SM_CurvedDagger", held_name()
        yield from tap("LeftMouseButton")
        assert clip() != "None", "The dagger has no combat action"
        yield from frames(65)
        yield from equip("Slash", unreal.ScalebornRiderWeapon.POLEARM)
        assert held_name() == "SM_Arcanexus", held_name()
        yield from tap("Four")
        assert held_name() == "SM_Staff_Basic_Wooden_Staff", held_name()
        yield from equip("Zero", unreal.ScalebornRiderWeapon.HAMMER)
        assert held_name() == "SM_RuinbreakerHammer", held_name()
        player.simulate_key("LeftShift", True)
        try:
            yield from tap("Four")
        finally:
            player.simulate_key("LeftShift", False)
        assert held_name() == "SM_ForgedDiscMaul", held_name()
        yield from equip("Zero", unreal.ScalebornRiderWeapon.NONE)
        return {"dagger": "CurvedDagger", "staff_model_cycle": True, "hammer_model_cycle": True}

    yield from record("new_gear", arms())

    def gun_motion(equip_key, kind, label):
        teleport(floor)
        yield from until(movement.is_moving_on_ground, "No firearm test ground", 6)
        yield from equip(equip_key, kind)
        prefix = f"Weapons/{label}/"
        player.simulate_key("W", True)
        try:
            yield from until(lambda: clip().startswith(prefix + "WalkStartForward"), f"No forward start, active {clip()}", 5)
            yield from until(lambda: clip() == prefix + "WalkForward", "Walk start never reached its loop", 6)
            player.simulate_key("LeftShift", True)
            try:
                yield from until(lambda: clip().startswith(prefix + "SprintStartForward"), "Holding sprint never entered a sprint start", 6)
                yield from until(lambda: clip() == prefix + "SprintForward", "Sprint start never entered sprint loop", 6)
            finally:
                player.simulate_key("LeftShift", False)
        finally:
            player.simulate_key("W", False)
        yield from until(lambda: clip().startswith(prefix) and "StopForward" in clip(), "Movement release did not play a stop", 6)
        yield from frames(32)
        player.set_control_rotation(unreal.Rotator(yaw=94))
        yield from until(lambda: "StandTurn90Right" in clip(), "Camera yaw did not trigger the correct turn", 6)
        yield from frames(35)
        yield from tap("SpaceBar")
        yield from until(lambda: clip().startswith(prefix + "JumpStart"), f"Jump failed to select an authored start: {clip()}", 5)
        yield from until(lambda: clip() == prefix + "FallLoop", f"Jump did not blend into the falling clip: {clip()}", 6)
        yield from until(lambda: clip().startswith(prefix + "Land"), f"Landing didn't use firearm recovery: {clip()}", 6)
        yield from frames(50)
        yield from equip(equip_key, unreal.ScalebornRiderWeapon.NONE)
        return {"walk_start_and_stop": True, "sprint": True, "yaw_turn": True, "jump_and_land": True}

    def firearm_motion():
        pistol = yield from gun_motion("Comma", unreal.ScalebornRiderWeapon.PISTOL, "Pistol")
        rifle = yield from gun_motion("Period", unreal.ScalebornRiderWeapon.RIFLE, "Rifle")
        return {"pistol": pistol, "rifle": rifle}

    yield from record("firearm_motion", firearm_motion())

    def quest():
        for sentry in actors(unreal.ScalebornBeachSentry):
            sentry.set_actor_tick_enabled(False)
        teleport(floor)
        yield from until(movement.is_moving_on_ground, "No quest test ground", 6)
        assert player.get_oath_shard_count() == 0
        yield from tap("O")
        assert actions.get_equipped_weapon() != unreal.ScalebornRiderWeapon.SHATTERED_OATH
        assert not any(part.is_visible() and part.static_mesh and part.static_mesh.get_name() == "SM_ShatteredHilt"
                       for part in rider.get_components_by_class(unreal.StaticMeshComponent))

        def find_shard(index):
            return next((s for s in actors(unreal.ScalebornOathShard) if s.get_shard_index() == index), None)

        def approach(shard):
            point = shard.get_actor_location()
            for yaw in (0, 90, 180, -90, 45, -45, 135, -135):
                fwd = unreal.MathLibrary.get_forward_vector(unreal.Rotator(yaw=yaw))
                teleport(point - fwd * 115 + unreal.Vector(0, 0, height + 23), yaw)
                yield from frames(19)
                if movement.is_moving_on_ground() and "Shattered Oath" in player.get_traversal_prompt():
                    return
            raise AssertionError(f"No reachable use prompt for {shard.get_gate_id()} at {point}. Last prompt {player.get_traversal_prompt()}")

        entries = (
            (0, "Oath.Wreck", None, None),
            (3, "Oath.Desert", "PostApocalypticDesert", (0, 116500, 5200)),
            (2, "Oath.Keep", "MedievalKingdom", (-118000, 0, 3100)),
            (1, "Oath.Cave", "DragonCave", (154550, -192, 9300)),
            (4, "Oath.Volcano", "VolcanoLand", (562000, 275000, 10400)),
        )
        locations = {}
        regional_ballistas = []
        for collected, (index, gate, region, travel) in enumerate(entries):
            if region:
                teleport(unreal.Vector(*travel), mode=unreal.MovementMode.MOVE_NONE)
                unreal.log(f"SCALEBORN SIEGE traveling to {region} at {rider.get_actor_location()}")
                yield from frames(30)
                assert player.get_controlled_pawn() == rider and (rider.get_actor_location() - unreal.Vector(*travel)).length() < 100
                try:
                    yield from until(lambda: region_system.is_region_visible(region), f"Region {region} failed to stream", 360)
                except AssertionError as failure:
                    raise AssertionError(f"{failure}. {region_system.get_streaming_status(region)} at {rider.get_actor_location()}") from failure
            yield from until(lambda: find_shard(index), f"No shard {gate} placed", 10)
            shard = find_shard(index)
            expected = {"MedievalKingdom": "Ballista.KeepRoad", "PostApocalypticDesert": "Ballista.DesertPass"}.get(region)
            if expected:
                placed = any(expected in [str(tag) for tag in ballista.tags] for ballista in actors(unreal.ScalebornBallista))
                assert placed, f"No enemy ballista at {expected}"
                regional_ballistas.append(expected)
            assert str(shard.get_gate_id()) == gate
            bosses = actors(unreal.ScalebornWorldBoss)
            boss = next((enemy for enemy in bosses if str(enemy.get_encounter_id()) == gate), None)
            assert boss and boss.get_health() > 0, f"No live boss for {gate}"
            for enemy in actors(unreal.ScalebornBeachSentry) + bosses:
                enemy.set_actor_tick_enabled(False)
            yield from approach(shard)
            yield from tap("E")
            assert player.get_oath_shard_count() == collected, f"Sealed shard could be collected at {gate}"
            assert not player.mark_oath_boss_defeated("Oath.Invalid")
            unreal.GameplayStatics.apply_damage(boss, boss.get_maximum_health() * 3, player, rider, None)
            assert boss.get_health() == 0 and player.is_oath_boss_defeated(gate)
            yield from tap("E")
            yield from until(lambda: player.get_oath_shard_count() == collected + 1, f"Real interaction did not claim {gate}", 8)
            yield from frames(10)
            yield from tap("E")
            assert player.get_oath_shard_count() == collected + 1, f"{gate} was counted twice"
            locations[gate] = tuple(round(x) for x in shard.get_actor_location().to_tuple())
            unreal.log(f"SCALEBORN SIEGE collected {gate} at {locations[gate]}")
        assert actions.get_equipped_weapon() != unreal.ScalebornRiderWeapon.SHATTERED_OATH
        yield from equip("O", unreal.ScalebornRiderWeapon.SHATTERED_OATH)
        assert held_name() == "SM_RestoredShatteredOath", held_name()
        return {"hilt_locked_at_start": True, "locked_before_defeats": True, "five_sites": locations, "restored_on_fifth": True,
                "regional_ballistas": regional_ballistas}

    yield from record("shattered_oath", quest())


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
    suffix = "_" + "_".join(sorted(only)) if only else ""
    (project / "Saved" / f"rider_siege_playtest{suffix}.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("SCALEBORN SIEGE " + ("PASS" if results and all(v["passed"] for v in results.values()) else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(step)
