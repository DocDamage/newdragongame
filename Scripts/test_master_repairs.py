"""Targeted gameplay repairs in Pirate Beach PIE.

Launch with -ScalebornFixtureSlot=MasterRepairs and execute through the full editor.
Only ScalebornInventoryPIE_MasterRepairs and its test backup slots are written.
"""

import ast
import json
import math
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
FOCUS = os.getenv("SCALEBORN_REPAIR_FOCUS")
REPORT_NAMES = {"offensive_stats": "offensive_stats.json", "dragon_airborne": "dragon_airborne.json",
                "dragon_shore": "dragon_shore.json", "boss_stream_load": "boss_stream_load.json",
                "dragon_melee": "dragon_melee_static_cover.json"}
project = PROJECT  # The shared mount fixture resolves its recorder from this path.
REPORT = PROJECT / "Saved/PlanVerification" / REPORT_NAMES.get(FOCUS, "master_repairs.json")
SLOT = "ScalebornInventoryPIE_MasterRepairs"
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
RESULT = {"map": "/Game/Maps/PirateBeach/LV_PirateBeach", "engine": unreal.SystemLibrary.get_engine_version(), "cases": {}}
HELPER = PROJECT / "Scripts/test_rider_animation_catalog.py"
DEFS = [node for node in ast.parse(HELPER.read_text(encoding="utf-8-sig")).body
        if isinstance(node, ast.FunctionDef) and node.name in {"frames", "until", "platform", "mount"}]
exec(compile(ast.Module(DEFS, type_ignores=[]), str(HELPER), "exec"))


def check(name, test):
    try:
        values = yield from test
        RESULT["cases"][name] = {"passed": True, "observed": values}
    except Exception:
        RESULT["cases"][name] = {"passed": False, "error": traceback.format_exc()}
    REPORT.write_text(json.dumps(RESULT, indent=2), encoding="utf-8")


def run():
    assert "-ScalebornFixtureSlot=MasterRepairs" in unreal.SystemLibrary.get_command_line(), "Refusing to use the default PIE slot"
    assert LEVELS.load_level(RESULT["map"])
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE failed to start", 120)
    world = EDITOR.get_game_world()
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No controller")
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(pc.get_controlled_pawn, "No rider pawn")
    rider = pc.get_controlled_pawn()
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    gameplay = pc.get_component_by_class(unreal.ScalebornFabGameplay)
    inventory = rider.get_component_by_class(unreal.ScalebornInventoryComponent)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    yield from until(lambda: len(inventory.get_all_items()) >= 17 and gameplay.get_attribute_count() > 0, "No starter stats or items")
    if FOCUS == "dragon_melee":
        yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) > 1.5 and movement.is_moving_on_ground(),
                         "Scarlett did not settle on the starter coast", 45)
    start = platform(world)
    rider.set_actor_location_and_rotation(start, unreal.Rotator(), False, True)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    pc.set_control_rotation(unreal.Rotator())
    yield from until(movement.is_moving_on_ground, "No floor")
    yield from frames(12)

    def tap(key, shift=False):
        if shift:
            pc.simulate_key("LeftShift", True)
        pc.simulate_key(key, True)
        yield from frames(4)
        pc.simulate_key(key, False)
        if shift:
            pc.simulate_key("LeftShift", False)
        yield from frames(4)

    def set_health(value):
        current = gameplay.get_health()
        assert current >= value
        unreal.GameplayStatics.apply_damage(rider, current - value, None, None, None)
        assert abs(gameplay.get_health() - value) < .1

    def ration_rewind():
        assert gameplay.get_max_health() >= 145
        assert inventory.count_home_supply("TrailRation") == 0
        assert inventory.add_home_supply("TrailRation", 1) == 1
        set_health(100)
        yield from until(pc.can_load_progress, "Rider never recovered after fixture damage", 20)
        assert pc.scaleborn_save()
        menu_cls = unreal.load_class(None, "/Script/Scaleborn.ScalebornPauseMenu")
        for _ in range(10):
            pc.toggle_pause_menu()
            yield from until(lambda: unreal.GameplayStatics.is_game_paused(world), "Pause failed")
            menu = next(obj for obj in unreal.ObjectIterator(menu_cls) if obj.call_method("IsInViewport"))
            try:
                menu.call_method("EatTrailRation")
                assert abs(gameplay.get_health() - 145) < .1, (gameplay.get_health(), inventory.count_home_supply("TrailRation"))
                assert inventory.count_home_supply("TrailRation") == 0
                menu.call_method("EatTrailRation")
                assert abs(gameplay.get_health() - 145) < .1, "a second consume healed without a ration"
                menu.call_method("LoadGame")
                assert abs(gameplay.get_health() - 100) < .1, "health did not rewind with inventory"
                assert inventory.count_home_supply("TrailRation") == 1
            finally:
                if unreal.GameplayStatics.is_game_paused(world):
                    menu.call_method("ResumeGame")
            yield from until(pc.can_load_progress, "Rider did not become available after load")
        return {"iterations": 10, "health": gameplay.get_health(), "rations": inventory.count_home_supply("TrailRation")}

    def boss_count(gate):
        return sum(str(boss.get_encounter_id()) == gate for boss in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornWorldBoss))

    def reconcile():
        gate = "Oath.Wreck"
        yield from until(pc.can_load_progress, "Rider unavailable before encounter load")
        assert boss_count(gate) == 1, "initial wreck guardian missing"
        assert pc.scaleborn_save()
        before = unreal.GameplayStatics.load_game_from_slot(SLOT, 0)
        assert pc.mark_oath_boss_defeated(gate)
        assert pc.scaleborn_save()
        assert pc.scaleborn_load()
        assert boss_count(gate) == 0, "defeated outdoor guardian is still present"
        assert unreal.GameplayStatics.save_game_to_slot(before, SLOT, 0)
        for _ in range(3):
            assert pc.scaleborn_load()
            assert boss_count(gate) == 1, "rewind did not restore exactly one guardian"
        yield
        return {"stable_id": gate, "before": 1, "after_defeat": 0, "after_rewind": 1}

    def reconcile_streamed_guardians():
        region = "VolcanoLand"
        gates = ("Oath.Wreck", "Oath.Volcano")
        regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
        center = unreal.ScalebornFabRegions.get_region_center(region)
        approach = center + unreal.Vector(0, 0, 60000)
        observed = []

        def record(label, expected):
            counts = [boss_count(gate) for gate in gates]
            observed.append({"stage": label, "boss_counts": dict(zip(gates, counts)),
                             "shards": pc.get_oath_shard_count()})
            RESULT["streamed_guardian_states"] = observed
            REPORT.write_text(json.dumps(RESULT, indent=2), encoding="utf-8")
            assert tuple(counts) == expected, observed[-1]

        def travel(target, visible):
            movement.stop_movement_immediately()
            movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
            assert rider.set_actor_location(target, False, True)
            yield from until(lambda: regions.is_region_visible(region) == visible,
                             f"{region} did not reach visibility {visible}", 240)
            yield from frames(25)

        def claim_volcanic_shard():
            shard, = [candidate for candidate in unreal.GameplayStatics.get_all_actors_of_class(
                world, unreal.ScalebornOathShard) if str(candidate.get_gate_id()) == gates[1]]
            at = shard.get_actor_location()
            half = rider.capsule_component.get_scaled_capsule_half_height()
            for yaw in (0, 90, 180, -90, 45, -45, 135, -135):
                rotation = unreal.Rotator(yaw=yaw)
                step = unreal.MathLibrary.get_forward_vector(rotation) * 120
                rider.set_actor_location_and_rotation(at - step + unreal.Vector(0, 0, half + 25),
                                                      rotation, False, True)
                pc.set_control_rotation(rotation)
                movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
                yield from frames(14)
                if movement.is_moving_on_ground() and "Claim Shattered Oath" in pc.get_traversal_prompt():
                    break
            else:
                raise AssertionError("No reachable opening at the live volcanic shard")
            yield from tap("E")
            yield from until(lambda: pc.get_oath_shard_count() == 1, "Could not claim the live volcanic shard")

        yield from until(pc.can_load_progress, "Rider unavailable before the earlier checkpoint")
        assert pc.get_oath_shard_count() == 0 and pc.scaleborn_save()
        before = unreal.GameplayStatics.load_game_from_slot(SLOT, 0)
        assert before
        yield from travel(approach, True)
        yield from until(lambda: all(boss_count(gate) for gate in gates), "Both outdoor guardians did not spawn", 35)
        record("before_defeat", (1, 1))
        assert all(pc.mark_oath_boss_defeated(gate) for gate in gates)
        yield from claim_volcanic_shard()
        yield from until(pc.can_load_progress, "Rider unavailable after the reward pickup")
        volcanic_ground = rider.get_actor_location()
        assert pc.scaleborn_save() and pc.scaleborn_load()
        record("loaded_completed", (0, 0))

        yield from travel(start, False)
        record("left_volcanic_region", (0, 0))
        yield from travel(approach, True)
        record("returned_after_defeat", (0, 0))
        assert pc.get_oath_shard_count() == 1
        assert rider.teleport(volcanic_ground, rider.get_actor_rotation()), "Could not return to the shard approach"
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(lambda: movement.is_moving_on_ground() and pc.can_load_progress(),
                         "Scarlett did not settle at the shard approach before rewind", 40)
        assert unreal.GameplayStatics.save_game_to_slot(before, SLOT, 0), "Could not stage the earlier snapshot"
        assert pc.scaleborn_load(), "Could not load the earlier snapshot on the volcanic ground"
        record("rewound_in_volcanic_region", (1, 1))
        assert pc.get_oath_shard_count() == 0
        yield from travel(start, False)
        record("rewound_and_left_volcanic_region", (1, 0))
        yield from travel(approach, True)
        yield from until(lambda: boss_count(gates[1]) == 1, "Rewound volcanic guardian did not return", 35)
        record("rewound_and_returned", (1, 1))
        assert pc.get_oath_shard_count() == 0
        return {"states": observed, "real_reward_interaction": True}

    def legacy():
        yield from until(pc.can_load_progress, "Rider unavailable before migration load")
        legacy = unreal.GameplayStatics.create_save_game_object(unreal.ScalebornOathProgress)
        legacy.set_editor_property("collected_mask", 4)
        assert unreal.GameplayStatics.save_game_to_slot(legacy, SLOT, 0)
        assert pc.scaleborn_load()
        assert pc.get_oath_shard_count() == 1
        assert abs(gameplay.get_health() - gameplay.get_max_health()) < .1
        assert pc.scaleborn_save()
        assert unreal.GameplayStatics.does_save_game_exist(SLOT + "_Legacy", 0)
        assert pc.scaleborn_load()
        assert pc.get_oath_shard_count() == 1
        yield
        return {"older_shards_retained": 1, "restored_health": gameplay.get_health()}

    def corrupt_slot_recovery():
        yield from until(pc.can_load_progress, "Rider unavailable before backup recovery")
        assert pc.scaleborn_save()
        assert pc.scaleborn_save(), "Could not create the previous-save fixture"
        save_dir = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "SaveGames"
        primary = save_dir / (SLOT + ".sav")
        backup = save_dir / (SLOT + "_Previous.sav")
        previous = backup.read_bytes()
        expected_health = gameplay.get_health()
        damaged = bytes(16)
        primary.write_bytes(damaged)
        assert pc.scaleborn_load(), "The healthy previous save did not load"
        assert abs(gameplay.get_health() - expected_health) < .1
        assert primary.read_bytes() == damaged, "Loading replaced the damaged save automatically"
        assert backup.read_bytes() == previous
        assert pc.scaleborn_save(), "An explicit replacement failed after backup recovery"
        assert primary.read_bytes() != damaged and backup.read_bytes() == previous
        return {"health_restored": expected_health, "previous_save_preserved": True}

    def stats_and_ammo():
        components = {c.get_class().get_name(): c for c in rider.get_components_by_class(unreal.ActorComponent)}
        leveling, stats = components["BPC_Leveling_C"], components["BPC_stats_C"]
        maximum = gameplay.get_max_health()
        leveling.increase_upgrade_currency(1000)
        yield from tap("Tab")
        level = leveling.get_editor_property("level")
        yield from tap("Enter")
        yield from tap("Tab")
        assert leveling.get_editor_property("level") > level, "Vigor upgrade did not advance the level"
        assert gameplay.get_max_health() > maximum, "The Vigor upgrade did not change max health"
        yield from tap("Comma", True)
        yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.DUAL_PISTOLS, "Twin handguns did not equip")
        yield from until(pc.can_load_progress, "Draw action did not finish")

        def snapshot():
            return dict(level=leveling.get_editor_property("level"),
                        currency=leveling.get_editor_property("upgradecurrency"),
                        attributes={str(key): value for key, value in dict(stats.get_editor_property("base_attributes")).items()},
                        health=gameplay.get_health(), max_health=gameplay.get_max_health(),
                        right=actions.get_loaded_rounds(), left=actions.get_off_hand_loaded_rounds())

        initial = snapshot()
        yield from tap("LeftMouseButton")
        yield from until(lambda: actions.get_loaded_rounds() + actions.get_off_hand_loaded_rounds() < initial["right"] + initial["left"],
                         "The first test shot did not consume ammo")
        yield from until(pc.can_load_progress, "First shot did not finish")
        expected = snapshot()
        assert expected["right"] != expected["left"]
        assert pc.scaleborn_save()
        yield from tap("LeftMouseButton")
        yield from until(lambda: actions.get_loaded_rounds() + actions.get_off_hand_loaded_rounds() < expected["right"] + expected["left"],
                         "The second test shot did not consume ammo")
        yield from until(pc.can_load_progress, "Second shot did not finish")
        leveling.increase_upgrade_currency(500)
        assert pc.scaleborn_load()
        assert snapshot() == expected, (snapshot(), expected)
        yield from tap("Comma", True)
        yield from until(pc.can_load_progress, "Twin handguns did not stow")
        return expected

    def guard():
        origin = rider.get_actor_location()
        world_actor = unreal.get_default_object(unreal.GameplayStatics)
        transform = unreal.Transform()
        transform.translation = origin + unreal.Vector(220, 0, 0)
        scale = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        source = world_actor.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, unreal.StaticMeshActor.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale))
        source = world_actor.call_method("FinishSpawningActor", args=(source, transform, scale))
        assert source
        source.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        result = {}

        def hit_guard(label, expected, front=True):
            rider.set_actor_rotation(unreal.Rotator(), False)
            pc.simulate_key("RightMouseButton", True)
            try:
                current = unreal.GameplayStatics.get_time_seconds(world)
                yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) - current >= .4, "guard settle")
                origin = rider.get_actor_location()
                direction = rider.get_actor_forward_vector()
                expected_position = origin + direction * (220 if front else -220)
                source.set_actor_location(expected_position, False, True)
                assert (source.get_actor_location() - expected_position).length() < 1
                previous = gameplay.get_health()
                unreal.GameplayStatics.apply_damage(rider, 100, None, source, None)
                observed = previous - gameplay.get_health()
                result[label] = observed
                assert abs(observed - expected) < .1, (label, observed, expected, str(animation.get_active_rider_animation()))
            finally:
                pc.simulate_key("RightMouseButton", False)
            yield from until(pc.can_load_progress, "Guard reaction did not end")

        for key, shifted, weapon, expected in (
            (None, False, unreal.ScalebornRiderWeapon.NONE, 68),
            ("RightBracket", True, unreal.ScalebornRiderWeapon.SWORD_SHIELD, 20),
            ("Equals", False, unreal.ScalebornRiderWeapon.GREAT_SWORD, 50),
            ("Zero", False, unreal.ScalebornRiderWeapon.HAMMER, 50),
            ("One", False, unreal.ScalebornRiderWeapon.POLEARM, 50),
            ("Hyphen", False, unreal.ScalebornRiderWeapon.KNIFE, 50),
            ("Hyphen", True, unreal.ScalebornRiderWeapon.DUAL_DAGGERS, 50),
        ):
            if key:
                if actions.get_equipped_weapon() != unreal.ScalebornRiderWeapon.NONE:
                    yield from tap(old_key, old_shifted)
                    yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.NONE, "Equipment did not stow")
                    yield from until(pc.can_load_progress, "Stow animation did not finish")
                yield from tap(key, shifted)
                yield from until(lambda: actions.get_equipped_weapon() == weapon, "Equipment did not draw")
                yield from until(pc.can_load_progress, "Draw animation did not finish")
            old_key, old_shifted = key, shifted
            yield from hit_guard(str(weapon), expected)
            if weapon == unreal.ScalebornRiderWeapon.SWORD_SHIELD:
                yield from hit_guard("shield_rear", 100, front=False)
        yield from tap("Hyphen", True)
        yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.NONE, "Daggers did not stow")
        yield from until(pc.can_load_progress, "Daggers were still stowing")
        yield from tap("R")
        yield from until(lambda: actions.get_blade_style() == unreal.ScalebornBladeStyle.DUAL, "Katana pair did not draw")
        yield from until(pc.can_load_progress, "Katana draw animation did not finish")
        yield from hit_guard("paired_blades", 50)
        yield from tap("R")
        yield from until(lambda: not actions.has_drawn_blades(), "Katana pair did not stow")
        yield from until(pc.can_load_progress, "Blades were still stowing")

        yield from tap("LeftMouseButton")
        yield from tap("R")
        yield from until(lambda: actions.get_blade_style() == unreal.ScalebornBladeStyle.SINGLE, "Single katana did not draw")
        yield from until(pc.can_load_progress, "Single katana draw animation did not finish")
        yield from hit_guard("single_katana", 50)
        yield from tap("R")
        yield from until(lambda: not actions.has_drawn_blades(), "Single katana did not stow")
        yield from until(pc.can_load_progress, "Single katana was still stowing")

        yield from tap("Slash")
        yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.POLEARM, "Staff did not draw")
        yield from until(pc.can_load_progress, "Staff draw animation did not finish")
        yield from hit_guard("staff", 50)
        yield from tap("Slash")
        yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.NONE, "Staff did not stow")
        yield from until(pc.can_load_progress, "Staff was still stowing")
        source.destroy_actor()
        return result

    def dragon_melee(dragon, da):
        dragon_move = dragon.get_component_by_class(unreal.CharacterMovementComponent)
        if FOCUS == "dragon_melee":
            yield from until(lambda: dragon_move.is_moving_on_ground() and str(da.get_current_action()) == "None",
                             "The mounted dragon did not settle on the test floor", 10)
        origin = dragon.get_actor_location()
        floor_z = origin.z - dragon.capsule_component.get_scaled_capsule_half_height()
        orientation = dragon.get_actor_rotation()
        forward = dragon.get_actor_forward_vector()
        right = dragon.get_actor_right_vector()
        statics = unreal.get_default_object(unreal.GameplayStatics)
        method = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT

        def spawn(cls, at, setup=None):
            transform = unreal.Transform()
            transform.translation = at
            transform.rotation = orientation.quaternion()
            actor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
                world, cls.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, method))
            if setup:
                setup(actor, transform)
            return statics.call_method("FinishSpawningActor", args=(actor, transform, method))

        ground = unreal.Vector(origin.x, origin.y, floor_z)
        if FOCUS == "dragon_melee":
            outcomes = {}
            RESULT["melee_observations"] = outcomes
            cube = unreal.load_asset("/Engine/BasicShapes/Cube")

            def static_cover(actor, transform):
                component = actor.static_mesh_component
                component.set_mobility(unreal.ComponentMobility.MOVABLE)
                component.set_static_mesh(cube)
                component.set_collision_profile_name("BlockAll")
                component.set_mobility(unreal.ComponentMobility.STATIC)
                transform.scale3d = unreal.Vector(.35, 4.5, 3.4)

            for label, button, clips, enemy_offset, wall_offset, expected in (
                ("bite", "Z", ("Bite_Fast",), 450, 315, 30),
                ("claw", "J", ("Claw_Swipe_L", "Claw_Swipe_R"), 445, 305, 40),
                ("tail", "K", ("Tail_Whip",), -620, -450, 50),
                ("stomp", "LeftBracket", ("Stomp",), 450, 315, 45),
                ("buffet", "RightBracket", ("Wing_Buffet",), 450, 315, 15),
            ):
                enemy = spawn(unreal.ScalebornBeachSentry, ground + forward * enemy_offset + unreal.Vector(0, 0, 95))
                resident = spawn(unreal.ScalebornPopulationCharacter,
                                 ground + forward * enemy_offset + right * 140 + unreal.Vector(0, 0, 95))
                wall = spawn(unreal.StaticMeshActor, ground + forward * wall_offset + unreal.Vector(0, 0, 170), static_cover)
                try:
                    ground_moves = []
                    for actor in (enemy, resident):
                        actor.set_actor_tick_enabled(False)
                        actor_move = actor.get_component_by_class(unreal.CharacterMovementComponent)
                        standing = actor.get_actor_location()
                        floor = unreal.SystemLibrary.line_trace_single_for_objects(
                            world, standing + unreal.Vector(0, 0, 300), standing - unreal.Vector(0, 0, 550),
                            [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [rider, dragon, enemy, resident, wall],
                            unreal.DrawDebugTrace.NONE, True)
                        assert floor and floor.to_tuple()[7].z > .95, (label, "missing target floor", standing.to_tuple())
                        standing.z = floor.to_tuple()[5].z + actor.capsule_component.get_scaled_capsule_half_height() + 2
                        assert actor.set_actor_location(standing, False, True)
                        actor_move.set_component_tick_enabled(True)
                        actor_move.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
                        ground_moves.append((actor, actor_move, floor.to_tuple()[10]))

                    def grounded_targets():
                        return all(m.is_moving_on_ground() and
                                   m.get_editor_property("current_floor").get_editor_property("hit_result").to_tuple()[10] == expected_floor
                                   for _, m, expected_floor in ground_moves)

                    try:
                        yield from until(grounded_targets, f"The {label} targets did not settle on their live floors", 8)
                    except AssertionError as error:
                        actual = [(actor.get_name(), str(m.movement_mode), actor.get_actor_location().to_tuple())
                                  for actor, m, _ in ground_moves]
                        raise AssertionError(f"{error}; observed {actual}") from error
                    yield from frames(6)
                    cover_component = wall.static_mesh_component
                    assert cover_component.get_editor_property("mobility") == unreal.ComponentMobility.STATIC
                    assert str(cover_component.get_collision_profile_name()) == "BlockAll"
                    assert wall.get_actor_scale3d().y > 4, "The static obstruction must cover the attack line"
                    cover_ray = unreal.SystemLibrary.line_trace_single_for_objects(
                        world, ground + unreal.Vector(0, 0, 150),
                        ground + forward * enemy_offset + unreal.Vector(0, 0, 150),
                        [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [dragon, rider, enemy, resident],
                        unreal.DrawDebugTrace.NONE, True)
                    assert cover_ray and cover_ray.to_tuple()[9] == wall, (label, "missing static obstruction")
                    wall_center, wall_extents, _ = unreal.SystemLibrary.get_component_bounds(cover_component)
                    case_observation = outcomes[label] = {
                        "wall": cover_component.get_path_name(), "wall_center_cm": wall_center.to_tuple(),
                        "wall_extents_cm": wall_extents.to_tuple(), "target": enemy.get_path_name(),
                    }
                    before = enemy.get_health()
                    enemy_start = enemy.get_actor_location()
                    resident_health = resident.get_population_health()
                    resident_start = resident.get_actor_location()
                    observed_clips = []
                    for covered in (True, False):
                        yield from until(lambda: dragon_move.is_moving_on_ground() and str(da.get_current_action()) not in clips,
                                         f"Dragon was not ready on the test floor before {label}", 8)
                        pc.simulate_key(button, True)
                        try:
                            yield from frames(2)
                        finally:
                            pc.simulate_key(button, False)
                        input_clips = set()

                        def started_hit():
                            clip = str(da.get_current_action())
                            input_clips.add(clip)
                            return clip in clips

                        try:
                            yield from until(lambda: started_hit() or not dragon_move.is_moving_on_ground(),
                                             f"Dragon never started {label}", 4)
                        except AssertionError as error:
                            raise AssertionError(f"{error}; actions observed were {sorted(input_clips)}") from error
                        assert dragon_move.is_moving_on_ground(), (label, "left the test floor", sorted(input_clips))
                        observed_clips.append(str(da.get_current_action()))
                        yield from until(lambda: str(da.get_current_action()) not in clips, f"Dragon did not finish {label}")
                        yield from frames(8)
                        assert resident.get_population_health() == resident_health, (label, "friendly damage")
                        resident_offset = (resident.get_actor_location() - resident_start).to_tuple()
                        assert math.hypot(*resident_offset) < 2, (label, "friendly movement", resident_offset)
                        if covered:
                            case_observation["covered_damage"] = before - enemy.get_health()
                            assert enemy.get_health() == before, (label, "damage through static cover")
                            assert (enemy.get_actor_location() - enemy_start).length() < 2, (label, "knockback through static cover")
                            wall.destroy_actor()
                            wall = None
                            yield from frames(10)
                    damage = before - enemy.get_health()
                    assert abs(damage - expected) < .1, (label, "uncovered damage", damage)
                    case_observation.update(input=button, clips=observed_clips, exposed_damage=damage,
                                            resident_displacement_cm=(resident.get_actor_location() - resident_start).length())
                finally:
                    for actor in (enemy, resident, wall):
                        if actor:
                            actor.destroy_actor()
            return outcomes

        enemy = spawn(unreal.ScalebornBeachSentry, ground + forward * 450 + unreal.Vector(0, 0, 95))
        resident = spawn(unreal.ScalebornPopulationCharacter, ground + forward * 430 + right * 140 + unreal.Vector(0, 0, 95))
        wall = spawn(unreal.StaticMeshActor, ground + forward * 315 + unreal.Vector(0, 0, 170))
        try:
            for actor in (enemy, resident):
                actor.set_actor_tick_enabled(False)
            wall.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
            wall.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
            wall.static_mesh_component.set_collision_profile_name("BlockAllDynamic")
            wall.set_actor_scale3d(unreal.Vector(.35, 4.5, 3.4))
            yield from frames(12)
            pre_health = enemy.get_health()
            resident_health = resident.get_population_health()
            resident_start = resident.get_actor_location()

            def bite():
                yield from tap("Z")
                yield from until(lambda: str(da.get_current_action()) == "Bite_Fast", "Dragon did not bite")
                yield from until(lambda: str(da.get_current_action()) != "Bite_Fast", "Bite did not resolve")
                yield from frames(8)

            yield from bite()
            assert enemy.get_health() == pre_health, "Wall did not block the dragon's melee"
            wall.destroy_actor()
            wall = None
            yield from frames(10)
            yield from bite()
            damage = pre_health - enemy.get_health()
            assert damage > 0, "Exposed enemy was not hit by the same bite"
            assert resident.get_population_health() == resident_health
            displacement = (resident.get_actor_location() - resident_start).length()
            assert displacement < 2.0, f"Friendly resident was moved {displacement:.2f} cm"
            return {"covered_damage": 0, "exposed_damage": damage, "resident_displacement_cm": displacement}
        finally:
            for actor in (enemy, resident, wall):
                if actor:
                    actor.destroy_actor()

    def ground_dragon_on_platform():
        dragon = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")[0]
        dragon_move = dragon.get_component_by_class(unreal.CharacterMovementComponent)
        dragon_move.set_editor_property("run_physics_with_no_controller", True)
        landing = start + unreal.Vector(0, 0, 270)
        dragon.set_actor_location_and_rotation(landing, unreal.Rotator(), False, True)
        dragon_move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(dragon_move.is_moving_on_ground, "Dragon did not land on the test platform")
        rider.set_actor_location(start + unreal.Vector(70, 430, 0), False, True)
        yield from until(movement.is_moving_on_ground, "Rider did not land near the dragon")
        return dragon, dragon_move, landing

    def dragon_recovery():
        dragon, dragon_move, landing = yield from ground_dragon_on_platform()
        pc.dragon_hit(100000, 0)
        da = dragon.get_component_by_class(unreal.ScalebornDragonActionComponent)
        assert da
        assert da.is_downed()
        started = unreal.GameplayStatics.get_time_seconds(world)
        for _ in range(3):
            yield from tap("E")
            assert not pc.is_controlling_dragon(), "Dragon accepted a mount while downed"
        yield from until(lambda: not da.is_downed(), "Dragon did not revive without a rider", 18)
        elapsed = unreal.GameplayStatics.get_time_seconds(world) - started
        assert 5.8 <= elapsed <= 6.5, elapsed
        yield from until(da.can_be_mounted, "Dragon got up but did not become mountable", 15)
        yield from mount(world, pc, rider)
        assert pc.is_controlling_dragon()
        yield from check("dragon_melee_cover_and_friendly", dragon_melee(dragon, da))
        yield from check("dragon_water_landing_early_exit", water_landing(dragon, dragon_move, landing))
        pc.dragon_hit(100000, 0)
        assert da.is_downed()
        yield from until(lambda: not pc.is_controlling_dragon(), "Mounted defeat did not return possession", 4)
        assert pc.get_controlled_pawn() == rider
        yield from until(lambda: not da.is_downed(), "Forced dismount cancelled revival", 18)
        return {"unmounted_revival_seconds": round(elapsed, 3), "mounted_possession_restored": True,
                "health_after_revival": da.get_health()}

    def water_landing(dragon, dragon_move, shore):
        flight = dragon.get_component_by_class(unreal.ScalebornFlightAnimComponent)
        assert flight
        yield from until(lambda: not flight.is_taking_off(), "Initial flight phase did not settle")
        half = dragon.capsule_component.get_scaled_capsule_half_height()
        # Open water at the mouth of the Pirate Beach bay, matching the swim recorder.
        dragon.set_actor_location_and_rotation(unreal.Vector(-14500, -1800, 176 + half),
                                                unreal.Rotator(yaw=180), False, True)
        dragon_move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        dragon_move.set_editor_property("velocity", unreal.Vector(0, 0, -160))
        yield from until(flight.is_taking_off, "The live water volume did not start a landing", 4)
        assert not dragon_move.is_moving_on_ground(), "The fixture entered a ground landing"
        started = unreal.GameplayStatics.get_time_seconds(world)
        # Force the aquatic transition's movement-mode edge at the next update.
        dragon.set_actor_location_and_rotation(shore, unreal.Rotator(), False, True)
        dragon_move.stop_movement_immediately()
        dragon_move.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        yield from until(lambda: dragon_move.is_moving_on_ground() and not flight.is_taking_off(),
                         "Water landing blocked the move onto shore", 5)
        elapsed = unreal.GameplayStatics.get_time_seconds(world) - started
        assert elapsed < 1.0, elapsed
        return {"landed_on_shore": True, "phase_cleared_after_seconds": round(elapsed, 3)}

    def prepare_mounted_dragon():
        dragon, = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")
        dragon_move = dragon.get_component_by_class(unreal.CharacterMovementComponent)
        dragon_move.set_editor_property("run_physics_with_no_controller", True)
        dragon.set_actor_location_and_rotation(start + unreal.Vector(0, 0, 270), unreal.Rotator(), False, True)
        dragon_move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(dragon_move.is_moving_on_ground, "Dragon could not land at the fixture")
        yield from mount(world, pc, rider)
        assert pc.is_controlling_dragon()
        dragon_move.set_editor_property("run_physics_with_no_controller", False)
        return dragon, dragon_move

    def airborne_downing():
        dragon, dragon_move = yield from prepare_mounted_dragon()
        dragon_action = dragon.get_component_by_class(unreal.ScalebornDragonActionComponent)
        airborne = dragon.get_actor_location() + unreal.Vector(0, 0, 1100)
        dragon.set_actor_location(airborne, False, True)
        dragon_move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        started = unreal.GameplayStatics.get_time_seconds(world)
        pc.dragon_hit(100000, 0)
        assert dragon_action.is_downed() and dragon_move.is_falling()
        assert str(dragon_action.get_current_action()) == "Fly_Death"
        yield from until(lambda: pc.get_controlled_pawn() == rider and rider.get_attach_parent_actor() != dragon,
                         "Scarlett did not detach and regain possession in flight", 5)
        yield from until(dragon_move.is_moving_on_ground, "Unpossessed dragon did not finish its fall", 10)
        fall = airborne.z - dragon.get_actor_location().z
        assert fall > 700 and dragon_action.is_downed(), fall
        yield from until(lambda: not dragon_action.is_downed(), "Dragon did not revive after landing", 18)
        assert not dragon_move.get_editor_property("run_physics_with_no_controller")
        return {"fall_cm": round(fall, 1), "airborne_death_clip": "Fly_Death",
                "health_after_revival": dragon_action.get_health(),
                "elapsed_seconds": round(unreal.GameplayStatics.get_time_seconds(world) - started, 3)}

    def swim_to_shore():
        dragon, dragon_move = yield from prepare_mounted_dragon()
        flight = dragon.get_component_by_class(unreal.ScalebornFlightAnimComponent)
        yield from until(lambda: not flight.is_taking_off(), "The mount or previous flight phase did not settle")
        half_height = dragon.capsule_component.get_scaled_capsule_half_height()
        shore_y = float(os.getenv("SCALEBORN_REPAIR_SHORE_Y", "4100"))
        water_entry = unreal.Vector(-10250, 3100, 178 + half_height)
        dragon.set_actor_location_and_rotation(water_entry, unreal.Rotator(), False, True)
        pc.set_control_rotation(unreal.Rotator())
        dragon_move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        dragon_move.set_editor_property("velocity", unreal.Vector(0, 0, -160))
        yield from until(flight.is_taking_off, "The open bay did not start the water landing")
        yield from until(lambda: dragon_move.is_swimming() and not flight.is_taking_off(), "The dragon never settled into swimming")

        # Round the edge of the pier in the bay before aiming at the dry beach.
        shore_target_x = float(os.getenv("SCALEBORN_REPAIR_SHORE_TARGET_X", "-5050"))
        destination = unreal.Vector(shore_target_x, shore_y, 0)
        target = destination if shore_y == water_entry.y else unreal.Vector(-10550, shore_y, 0)
        timeline = []
        started = unreal.GameplayStatics.get_time_seconds(world)
        last_mode = None
        next_sample = 0.0
        grounded_time = 0.0
        while True:
            elapsed = unreal.GameplayStatics.get_time_seconds(world) - started
            current = dragon.get_actor_location()
            if target is not destination and math.hypot(target.x - current.x, target.y - current.y) < 120:
                target = destination
            mode = str(dragon_move.movement_mode)
            if mode != last_mode or elapsed >= next_sample:
                timeline.append({"seconds": round(elapsed, 2), "position": current.to_tuple(), "mode": mode,
                                 "animation": str(flight.get_active_traversal_animation())})
                RESULT["dragon_shore_trace"] = timeline
                last_mode, next_sample = mode, elapsed + .25
            if dragon_move.is_moving_on_ground() and not flight.is_taking_off():
                grounded_time += unreal.GameplayStatics.get_world_delta_seconds(world)
                if math.hypot(current.x - destination.x, current.y - destination.y) < 120 and grounded_time >= .5:
                    break
            else:
                grounded_time = 0.0
            assert pc.is_controlling_dragon() and rider.get_attach_parent_actor() == dragon
            direction = unreal.Vector(target.x - current.x, target.y - current.y, 0)
            direction /= max(direction.length(), 1.0)
            if elapsed >= 50.0:
                ignored = [dragon, rider]
                for class_name in ("PhysicsVolume", "ScalebornExpeditionPool"):
                    actor_class = getattr(unreal, class_name, None)
                    if actor_class:
                        ignored += unreal.GameplayStatics.get_all_actors_of_class(world, actor_class)
                channel = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1
                debug = unreal.DrawDebugTrace.NONE

                def describe(hit):
                    if not hit:
                        return None
                    details = hit.to_tuple()
                    return {"position": details[5].to_tuple(), "normal": details[7].to_tuple(),
                            "actor": details[9].get_path_name() if details[9] else None,
                            "component": details[10].get_path_name() if details[10] else None}

                radius = dragon.capsule_component.get_scaled_capsule_radius()
                RESULT["dragon_shore_stall"] = {
                    "position": current.to_tuple(), "half_height_cm": half_height, "radius_cm": radius,
                    "forward_hit": describe(unreal.SystemLibrary.capsule_trace_single(
                        world, current, current + direction * 200, radius - 2, half_height - 2,
                        channel, False, ignored, debug, True)),
                    "ground_samples": [],
                }
                for offset in (0, radius / 2, radius, radius * 2, 500, 1200):
                    at = current + direction * offset
                    hit = unreal.SystemLibrary.line_trace_single(
                        world, at + unreal.Vector(0, 0, 500), at - unreal.Vector(0, 0, 800),
                        channel, False, ignored, debug, True)
                    RESULT["dragon_shore_stall"]["ground_samples"].append({"ahead_cm": offset, "hit": describe(hit)})
                raise AssertionError(f"The swim-to-shore route stalled at {current} in {mode}")
            dragon.add_movement_input(direction, .65, False)
            yield
        return {"grounded_after_swimming": True, "crossed_x_cm": round(current.x - water_entry.x, 1),
                "elapsed_seconds": round(elapsed, 3), "rider_stayed_mounted": True}

    def offensive_stats():
        components = {c.get_class().get_name(): c for c in rider.get_components_by_class(unreal.ActorComponent)}
        leveling, stats = components["BPC_Leveling_C"], components["BPC_stats_C"]
        statics = unreal.get_default_object(unreal.GameplayStatics)
        method = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        cube = unreal.load_asset("/Engine/BasicShapes/Cube")

        def attributes():
            return {key.name: value for key, value in dict(stats.get_editor_property("base_attributes")).items()}

        def shot(kind):
            yield from until(pc.can_load_progress, f"Scarlett was unavailable for {kind}")
            if kind == "ranged":
                yield from tap("Period")
                yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.RIFLE, "Rifle did not draw")
                yield from until(pc.can_load_progress, "Rifle draw did not finish")

            transform = unreal.Transform()
            rider.set_actor_rotation(unreal.Rotator(), False)
            transform.translation = rider.get_actor_location() + unreal.Vector(169, 0, 25)
            target = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
                world, unreal.ScalebornPracticeTarget.static_class(), transform,
                unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, method))
            statics.call_method("FinishSpawningActor", args=(target, transform, method))
            mesh = target.get_component_by_class(unreal.StaticMeshComponent)
            mesh.set_static_mesh(cube)
            mesh.set_collision_profile_name("BlockAllDynamic")
            target.set_actor_scale3d(unreal.Vector(.55, 2.4, 3.0))

            def aim():
                camera = pc.player_camera_manager.get_camera_location()
                pc.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(camera, transform.translation))

            try:
                for _ in range(12):
                    aim()
                    yield
                before = target.get_editor_property("health")
                yield from tap("G" if kind == "magic" else "LeftMouseButton")
                started = unreal.GameplayStatics.get_time_seconds(world)
                while not target.get_editor_property("hits"):
                    aim()
                    assert unreal.GameplayStatics.get_time_seconds(world) - started < 6.0, f"{kind} did not hit the practice target"
                    yield
                damage = before - target.get_editor_property("health")
                yield from until(pc.can_load_progress, f"{kind} recovery did not finish")
                if kind == "magic":
                    yield from until(lambda: not any(token in str(animation.get_active_rider_animation()).lower()
                                                   for token in ("cast", "fireball")), "Cast playback did not finish")
            finally:
                target.destroy_actor()
            if kind == "ranged":
                yield from tap("Period")
                yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.NONE, "Rifle did not stow")
                yield from until(pc.can_load_progress, "Rifle stow did not finish")
            return damage

        kinds = {"melee": "STRENGTH", "ranged": "DEXTERITY", "magic": "INTELLIGENCE"}
        baseline = {}
        for kind in kinds:
            baseline[kind] = yield from shot(kind)

        initial = attributes()
        leveling.increase_upgrade_currency(50000)
        yield from tap("Tab")
        try:
            yield from tap("PageDown")
            currency = leveling.get_editor_property("upgradecurrency")
            yield from tap("Enter")
            assert attributes() == initial and leveling.get_editor_property("upgradecurrency") == currency, "Endurance accepted a purchase"
            for stat in kinds.values():
                yield from tap("PageDown")
                for _ in range(3):
                    yield from tap("Enter")
                assert attributes()[stat] == initial[stat] + 3, (stat, attributes())
        finally:
            yield from tap("Tab")

        upgraded = attributes()
        assert pc.scaleborn_save() and pc.scaleborn_load()
        assert attributes() == upgraded
        observed = {}
        for kind, stat in kinds.items():
            damage = yield from shot(kind)
            scale = lambda value: 1 + max(0, min(.5, (value - 10) * .02))
            expected = baseline[kind] * scale(upgraded[stat]) / scale(initial[stat])
            assert abs(damage - expected) < .1, (kind, baseline[kind], damage, expected)
            observed[kind] = {"before": baseline[kind], "after_load": damage, "expected": expected, "attribute": upgraded[stat]}
        return observed

    if FOCUS == "offensive_stats":
        yield from check("offensive_stats_after_save_load", offensive_stats())
        return
    if FOCUS == "dragon_airborne":
        yield from check("dragon_airborne_downing", airborne_downing())
        return
    if FOCUS == "dragon_shore":
        yield from check("continuous_dragon_swim_to_shore", swim_to_shore())
        return
    if FOCUS == "boss_stream_load":
        yield from check("streamed_guardian_reconcile", reconcile_streamed_guardians())
        return
    if FOCUS == "dragon_melee":
        dragon, dragon_move, _ = yield from ground_dragon_on_platform()
        yield from mount(world, pc, rider)
        assert pc.is_controlling_dragon() and pc.get_controlled_pawn() == dragon
        unreal.SystemLibrary.execute_console_command(world, "t.MaxFPS 30", pc)
        unreal.SystemLibrary.execute_console_command(world, "scaleborn.Dragon.DebugMeleeTrace 1", pc)
        da = dragon.get_component_by_class(unreal.ScalebornDragonActionComponent)
        mounted_start = start + unreal.Vector(0, 0, dragon.capsule_component.get_scaled_capsule_half_height() - 90)
        dragon_move.stop_movement_immediately()
        dragon.set_actor_location_and_rotation(mounted_start, unreal.Rotator(), False, True)
        dragon_move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(lambda: dragon_move.is_moving_on_ground() and dragon.get_actor_location().z > 6000,
                         "Mounted dragon did not stand on the flat fixture platform", 12)
        assert pc.is_controlling_dragon() and pc.get_controlled_pawn() == dragon
        yield from check("dragon_melee_static_cover", dragon_melee(dragon, da))
        return
    yield from check("ration_snapshot", ration_rewind())
    yield from check("outdoor_guardian_reconcile", reconcile())
    yield from check("legacy_snapshot", legacy())
    yield from check("corrupt_slot_recovery", corrupt_slot_recovery())
    yield from check("frontal_guard_matrix", guard())
    yield from check("stats_and_ammo_snapshot", stats_and_ammo())
    yield from check("dragon_downing_and_recovery", dragon_recovery())


sequence = run()


def step(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        RESULT["error"] = traceback.format_exc()
    REPORT.write_text(json.dumps(RESULT, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(step)
