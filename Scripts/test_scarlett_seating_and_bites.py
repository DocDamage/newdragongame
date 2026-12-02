"""Verify Scarlett's furniture, posture transitions, and enemy bite through play in editor."""

import ast
import json
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
MODE = os.environ.get("SCALEBORN_RIDER_REST_TEST", "postures")
REPORT = {"passed": False}
HELPERS = PROJECT / "Scripts/test_rider_animation_catalog.py"
tree = ast.parse(HELPERS.read_text(encoding="utf-8-sig"))
exec(compile(ast.Module([entry for entry in tree.body
                         if isinstance(entry, ast.FunctionDef) and entry.name in {"frames", "until"}],
                        type_ignores=[]), str(HELPERS), "exec"))


def run():
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE did not start", 180)
    world = EDITOR.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    anim = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    stats = player.get_fab_gameplay()
    half = rider.capsule_component.get_scaled_capsule_half_height()
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= 1.5, "Beach spawn did not settle", 35)
    REPORT["checks"] = {}

    def clip():
        return str(anim.get_active_rider_animation())

    def watch(name, timeout=8):
        try:
            yield from until(lambda: clip().endswith("/" + name), f"No {name}", timeout)
        except AssertionError as error:
            raise AssertionError(f"{error}. Active clip {clip()}, prompt {player.get_traversal_prompt()}") from error

    def finished(name):
        yield from until(lambda: not clip().endswith("/" + name), f"{name} never finished", 8)

    def place(point, yaw=0, ground=True):
        movement.stop_movement_immediately()
        facing = unreal.Rotator(yaw=yaw)
        rider.set_actor_location_and_rotation(point, facing, False, True)
        player.set_control_rotation(facing)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING if ground else unreal.MovementMode.MOVE_NONE)

    def tap(key):
        player.simulate_key(key, True)
        yield from frames(2)
        player.simulate_key(key, False)
        yield

    def spawn(kind, at, yaw=0):
        transform = unreal.Transform()
        transform.translation = at
        transform.rotation = unreal.Rotator(yaw=yaw).quaternion()
        statics = unreal.get_default_object(unreal.GameplayStatics)
        scale = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        actor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, kind.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale))
        statics.call_method("FinishSpawningActor", args=(actor, transform, scale))
        return actor

    if MODE == "spider":
        regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
        place(unreal.ScalebornFabRegions.move_legacy_region_position("DragonCave", unreal.Vector(154550, -192, 9300)), ground=False)
        yield from until(lambda: regions.is_region_visible("DragonCave"), "Dragon Cave did not become visible", 300)
        Boss = unreal.ScalebornWorldBoss

        def spider():
            return next((item for item in unreal.GameplayStatics.get_all_actors_of_class(world, Boss)
                         if str(item.get_encounter_id()) == "Oath.Cave"), None)

        yield from until(spider, "The Demonic Spider did not spawn", 35)
        boss = spider()
        for other in unreal.GameplayStatics.get_all_actors_of_class(world, Boss):
            if other != boss:
                other.set_actor_tick_enabled(False)
        at = boss.get_actor_location()
        floor_z = at.z - boss.capsule_component.get_scaled_capsule_half_height()
        ground = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1]
        for yaw in (0, 90, 180, -90, 45, 135, -135, -45):
            heading = unreal.MathLibrary.get_forward_vector(unreal.Rotator(yaw=yaw))
            near = at + heading * 224
            hit = unreal.SystemLibrary.line_trace_single_for_objects(
                world, unreal.Vector(near.x, near.y, floor_z + 115),
                unreal.Vector(near.x, near.y, floor_z - 115),
                ground, False, [rider, boss], unreal.DrawDebugTrace.NONE, True)
            clear = not unreal.SystemLibrary.line_trace_single_for_objects(
                world, at, near, ground, False, [rider, boss], unreal.DrawDebugTrace.NONE, True)
            if hit and hit.to_tuple()[7].z > .71 and clear:
                place(hit.to_tuple()[4] + unreal.Vector(0, 0, half + 10), yaw + 180)
                break
        else:
            raise AssertionError("No walkable spot inside the spider bite's contact range")
        yield from until(movement.is_moving_on_ground, "Scarlett did not land inside the cave")
        health = stats.get_health()
        yield from until(lambda: boss.get_boss_action() == unreal.ScalebornBossAction.BITE,
                         f"The Demonic Spider did not use its bite. Active {boss.get_boss_action()}", 18)
        assert str(boss.get_active_boss_clip()) == "A_Spider_Bite", boss.get_active_boss_clip()
        yield from watch("Bite_Recoil")
        assert stats.get_health() < health, stats.get_health()
        REPORT["checks"]["enemy bite"] = round(health - stats.get_health(), 1)
        REPORT["passed"] = True
        return

    chair = unreal.load_asset("/Game/Viking_Village/Meshes/Props/WoodChairKit/SM_WoodChair_01a")
    bench = unreal.load_asset("/Game/Gladiator_Arena/Mesh/SM_Bench")
    assert chair and bench
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= 5., "Initial world streaming did not settle", 45)
    base = unreal.Vector(50000, 50000, 9020)
    slab = spawn(unreal.StaticMeshActor, base - unreal.Vector(0, 0, 20))
    slab.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    slab.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    slab.static_mesh_component.set_collision_profile_name("BlockAll")
    slab.set_actor_scale3d(unreal.Vector(44, 48, .4))
    standing = base + unreal.Vector(0, 0, half + 2.4)

    def reset():
        place(standing + unreal.Vector(0, 0, 13))
        movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        yield from frames(16)
        assert (rider.get_actor_location() - standing).length() < 40 and movement.is_moving_on_ground(), (
            rider.get_actor_location(), standing, movement.movement_mode)

    for kind, asset, z, exit_key in (
        ("chair", chair, 45, "E"),
        ("bench", bench, 40, "W"),
    ):
        yield from reset()
        mesh_origin = rider.mesh.get_relative_transform().translation
        at = rider.get_actor_location()
        floor = at - unreal.Vector(0, 0, half + 2.15)
        seat_at = floor + unreal.Vector(137, 0, 0)
        furniture = spawn(unreal.StaticMeshActor, seat_at, 90)
        part = furniture.static_mesh_component
        part.set_mobility(unreal.ComponentMobility.MOVABLE)
        part.set_static_mesh(asset)
        part.set_collision_profile_name("BlockAll")
        yield from until(lambda: f"Sit on {kind}" in player.get_traversal_prompt(),
                         f"No {kind} prompt at {rider.get_actor_location()}", 5)
        yield from tap("E")
        yield from watch("Stand_To_Sit")
        yield from watch("Seat_Hold")
        assert "Stand up" in player.get_traversal_prompt() and not anim.is_seated()
        seat_surface = seat_at + unreal.Vector(0, 0, z)
        def seated_on_surface():
            hips = rider.mesh.get_socket_location("pelvis") - seat_surface
            return abs(hips.x) < 14 and abs(hips.y) < 15 and 2 < hips.z < 24
        try:
            yield from until(seated_on_surface, f"Scarlett's pelvis did not align to the {kind}", 4)
        except AssertionError as error:
            raise AssertionError(f"{error}. Pelvis delta {rider.mesh.get_socket_location('pelvis') - seat_surface}. "
                                 f"Actor delta {rider.get_actor_location() - seat_surface}. "
                                 f"Mesh offset {rider.mesh.get_relative_transform().translation}, clip {clip()}") from error
        delta = rider.mesh.get_socket_location("pelvis") - seat_surface

        player.simulate_key(exit_key, True)
        try:
            yield from watch("Seat_Stand")
            yield from finished("Seat_Stand")
        finally:
            player.simulate_key(exit_key, False)
        assert (rider.mesh.get_relative_transform().translation - mesh_origin).length() < 1, \
            rider.mesh.get_relative_transform()
        REPORT["checks"][kind] = [round(value, 1) for value in delta.to_tuple()]
        unreal.log(f"SCALEBORN FURNITURE {kind} aligned and released")
        furniture.destroy_actor()

    yield from reset()
    player.simulate_key("LeftControl", True)
    try:
        yield from watch("Settle_Into_Crouch")
        yield from watch("Deep_Crouch_Hold")
    finally:
        player.simulate_key("LeftControl", False)
    yield from watch("Crouch_Rise")
    yield from finished("Crouch_Rise")
    REPORT["checks"]["sustained crouch"] = True

    for direction, yaw in (("Left", -132), ("Right", 132)):
        yield from reset()
        player.simulate_key("LeftControl", True)
        try:
            yield from watch("Crouch_Hold")
            player.set_control_rotation(unreal.Rotator(yaw=yaw))
            yield from frames(3)
        finally:
            player.simulate_key("LeftControl", False)
        yield from watch(f"Crouch_Rise_{direction}")
        yield from finished(f"Crouch_Rise_{direction}")
        turned = rider.get_actor_rotation().yaw
        assert abs(turned - yaw) < 25, (direction, turned)
        REPORT["checks"][f"{direction.lower()} crouched turn"] = round(turned, 1)

    yield from reset()
    player.simulate_key("LeftShift", True)
    try:
        yield from frames(3)
        yield from tap("Q")
    finally:
        player.simulate_key("LeftShift", False)
    yield from watch("Backflip")
    yield from watch("Action_Idle_To_Standing_Idle")
    yield from finished("Action_Idle_To_Standing_Idle")
    REPORT["checks"]["acrobatics recovery"] = True

    yield from reset()
    attacker = spawn(unreal.ScalebornPracticeTarget, rider.get_actor_location() + unreal.Vector(-145, 0, -half))
    unreal.GameplayStatics.apply_damage(rider, 75, None, attacker, None)
    yield from watch("Prone_Hold")
    yield from watch("Recover_From_Front")
    yield from finished("Recover_From_Front")
    REPORT["checks"]["face-down recovery"] = True
    REPORT["passed"] = True


sequence = run()


def tick(_delta):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
        unreal.log_error(REPORT["error"])
    (PROJECT / f"Saved/scarlett_seating_and_bites_{MODE}.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    unreal.log(f"SCALEBORN SCARLETT SEATING AND BITES {MODE} " + ("PASS" if REPORT["passed"] else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
