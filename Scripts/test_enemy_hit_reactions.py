"""Exercise weapon contact and the supplied enemy reactions in Pirate Beach PIE."""

import ast
import json
from pathlib import Path
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
STATICS = unreal.GameplayStatics
REPORT = {"passed": False, "checks": {}}
helper = PROJECT / "Scripts/test_rider_animation_catalog.py"
tree = ast.parse(helper.read_text(encoding="utf-8-sig"))
exec(compile(ast.Module([item for item in tree.body if isinstance(item, ast.FunctionDef)
                         and item.name in {"frames", "until"}], type_ignores=[]), str(helper), "exec"))


def spawn(world, cls, point):
    transform = unreal.Transform()
    transform.translation = point
    statics = unreal.get_default_object(STATICS)
    scale = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
    actor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
        world, cls.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale))
    statics.call_method("FinishSpawningActor", args=(actor, transform, scale))
    return actor


def run():
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE did not start", 180)
    world = EDITOR.get_game_world()
    pc = STATICS.get_player_controller(world, 0)
    yield from until(lambda: pc and pc.get_controlled_pawn(), "Scarlett did not spawn")
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    now = lambda: STATICS.get_time_seconds(world)
    yield from until(lambda: now() >= 2.0, "Beach startup did not finish")
    start = rider.get_actor_location()

    def population():
        return next((a for a in STATICS.get_all_actors_of_class(world, unreal.ScalebornPopulationCharacter)
                     if str(a.get_population_id()) == "Black_Orc"), None)

    yield from until(population, "The Black Orc did not spawn")
    enemy = population()
    enemy.set_actor_tick_enabled(False)
    enemy.mesh.set_editor_property("visibility_based_anim_tick_option",
                                    unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
    def ground(point):
        return unreal.SystemLibrary.line_trace_single_for_objects(world, point + unreal.Vector(0, 0, 650),
            point - unreal.Vector(0, 0, 650), [unreal.ObjectTypeQuery.ECC_WORLD_STATIC], False,
            [rider, enemy], unreal.DrawDebugTrace.NONE, True)

    for candidate in (start + unreal.Vector(0, -630, 0), start + unreal.Vector(-760, -280, 0), start):
        front, back = ground(candidate), ground(candidate + unreal.Vector(162, 0, 0))
        if front and back and all(probe.to_tuple()[7].z > .82 for probe in (front, back)):
            attacker_foot, enemy_foot = front.to_tuple()[5], back.to_tuple()[5]
            if abs(attacker_foot.z - enemy_foot.z) < 75:
                break
    else:
        raise AssertionError("No walkable melee test patch")

    def place_enemy(yaw):
        at = enemy_foot + unreal.Vector(0, 0, enemy.capsule_component.get_scaled_capsule_half_height() + 4)
        enemy.set_actor_location_and_rotation(at, unreal.Rotator(yaw=yaw), False, True)

    def place_rider():
        movement.stop_movement_immediately()
        center = attacker_foot + unreal.Vector(0, 0, rider.capsule_component.get_scaled_capsule_half_height() + 4)
        rider.set_actor_location_and_rotation(center, unreal.Rotator(), False, True)
        pc.set_control_rotation(unreal.Rotator())
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, "The test floor did not catch Scarlett")
        settled = now() + .35
        yield from until(lambda: now() >= settled and str(animation.get_active_rider_animation()) in
                         {"None", "Combat/DualSword/Anim_Idle_01"}, "Scarlett remained in landing recovery")

    def tap(key):
        pc.simulate_key(key, True)
        yield from frames(2)
        pc.simulate_key(key, False)
        yield from frames(2)

    yield from place_rider()
    yield from tap("R")
    yield from until(lambda: actions.get_blade_style() != unreal.ScalebornBladeStyle.NONE, "Katana did not draw")
    ready = now() + 1.2
    yield from until(lambda: now() >= ready, "Katana draw did not settle")

    def swing():
        before = enemy.get_population_health()
        start_distance = (enemy.get_actor_location() - rider.get_actor_location()).length()
        played = set()
        for _ in range(3):
            pc.simulate_key("LeftMouseButton", True)
            try:
                for _ in range(2):
                    yield
                    played.add(str(animation.get_active_rider_animation()))
            finally:
                pc.simulate_key("LeftMouseButton", False)
            end = now() + 1.65
            while now() < end:
                played.add(str(animation.get_active_rider_animation()))
                yield
            if any("Slash" in clip or "Attack" in clip for clip in played):
                break
        assert any("Slash" in clip or "Attack" in clip for clip in played), sorted(played)
        return {"damage": before - enemy.get_population_health(), "clips": sorted(played),
                "start_distance_cm": start_distance,
                "end_distance_cm": (enemy.get_actor_location() - rider.get_actor_location()).length()}

    place_enemy(180)
    yield from place_rider()
    katana = yield from swing()
    katana["reaction"] = str(enemy.get_population_clip())
    REPORT["checks"]["katana"] = katana
    assert katana["damage"] == 28 and katana["reaction"] == "A_SuppliedHitFront", katana

    wall = spawn(world, unreal.StaticMeshActor, (attacker_foot + enemy_foot) * .5 + unreal.Vector(0, 0, 115))
    mesh = wall.static_mesh_component
    mesh.set_mobility(unreal.ComponentMobility.MOVABLE)
    mesh.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    mesh.set_collision_profile_name("BlockAll")
    wall.set_actor_scale3d(unreal.Vector(.12, 1.4, 2.3))
    place_enemy(180)
    yield from place_rider()
    blocked = yield from swing()
    assert blocked["damage"] == 0, blocked
    REPORT["checks"]["wall_prevents_damage"] = blocked
    wall.destroy_actor()

    target_direction = unreal.Vector(1, 0, 0)
    for yaw, title, amount, damage_type in (
        (-90, "Left", 5, unreal.DamageType),
        (90, "Right", 5, unreal.DamageType),
        (180, "Heavy", 33, unreal.DamageType),
        (180, "Bite", 8, unreal.ScalebornBiteDamage),
    ):
        place_enemy(yaw)
        source = enemy.get_actor_location() - target_direction * 90
        impact = unreal.SystemLibrary.line_trace_single_for_objects(world, source, enemy.get_actor_location(),
            [unreal.ObjectTypeQuery.ECC_PAWN], False, [rider], unreal.DrawDebugTrace.NONE, True)
        assert impact and impact.to_tuple()[9] == enemy, (title, impact)
        taken = STATICS.apply_point_damage(enemy, amount, target_direction, impact, pc, rider, damage_type)
        clip = str(enemy.get_population_clip())
        assert taken == amount and clip == f"A_SuppliedHit{title}", (title, taken, clip)
        yield from frames(4)
        assert enemy.mesh.get_position() > 0, (title, enemy.mesh.get_position())
        REPORT["checks"][title.lower()] = {"damage": taken, "clip": clip}

    sentry = spawn(world, unreal.ScalebornBeachSentry, attacker_foot + unreal.Vector(225, 200, 105))
    sentry.set_actor_tick_enabled(False)
    taken = STATICS.apply_damage(sentry, 35, pc, rider, unreal.DamageType)
    clip = str(sentry.get_active_animation())
    assert taken == 35 and clip == "A_SuppliedHitHeavy", (taken, clip)
    REPORT["checks"]["sentry"] = {"damage": taken, "clip": clip}
    away = unreal.MathLibrary.find_look_at_rotation(rider.get_actor_location(), sentry.get_actor_location())
    sentry.set_actor_rotation(unreal.Rotator(yaw=away.yaw), True)
    taken = STATICS.apply_damage(sentry, 5, pc, rider, unreal.DamageType)
    clip = str(sentry.get_active_animation())
    assert taken == 5 and clip == "Fab/Paragon/SentryHitBack", (taken, clip)
    REPORT["checks"]["sentry_rear"] = {"damage": taken, "clip": clip}
    REPORT["passed"] = True


def exit_when_ready(_):
    if not EDITOR.get_game_world():
        unreal.SystemLibrary.quit_editor()


def tick(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
        unreal.log_error(REPORT["error"])
    (PROJECT / "Saved/enemy_hit_reaction_playtest.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.register_slate_post_tick_callback(exit_when_ready)


sequence = run()
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
