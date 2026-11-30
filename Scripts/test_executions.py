"""Play the execution catalogue, trigger paths, and cleanup cases in Pirate Beach PIE.

Set SCALEBORN_CAPTURE_EXECUTIONS=1 and run with a rendering RHI to export
kill-cam frame sequences and eight angles of the fatal pose in Saved/Executions.
SCALEBORN_EXECUTION_TEST_ONLY optionally limits the run to comma-separated case names.
SCALEBORN_EXECUTION_CAPTURE_ONLY limits capture while keeping the selected checks.
SCALEBORN_EXECUTION_CAPTURE_STAGE=1 uses the lightweight template map for selected sentry retakes.
"""
import ast
import json
import math
from math import cos, pi, sin
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
OUTPUT = Path(os.environ.get("SCALEBORN_EXECUTION_TEST_OUTPUT", project / "Saved/Executions"))
CAPTURE = os.environ.get("SCALEBORN_CAPTURE_EXECUTIONS") == "1"
ONLY = {name.strip() for name in os.environ.get("SCALEBORN_EXECUTION_TEST_ONLY", "").split(",") if name.strip()}
CAPTURE_ONLY = {name.strip() for name in os.environ.get("SCALEBORN_EXECUTION_CAPTURE_ONLY", "").split(",") if name.strip()}
CAPTURE_STAGE = os.environ.get("SCALEBORN_EXECUTION_CAPTURE_STAGE") == "1"
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
DATA = "/Game/Scaleborn/Rider/Executions/DA_ScarlettExecutions"
RESULTS = {}
HELPER = project / "Scripts/test_rider_animation_catalog.py"
tree = ast.parse(HELPER.read_text(encoding="utf-8-sig"))
exec(compile(ast.Module([n for n in tree.body if isinstance(n, ast.FunctionDef)
                         and n.name in {"frames", "until", "platform", "mount"}], type_ignores=[]), str(HELPER), "exec"))


def run():
    data = unreal.load_asset(DATA)
    assert data and data.executions, f"Missing {DATA}"
    if CAPTURE_STAGE:
        assert CAPTURE and ONLY <= {str(entry.name) for entry in data.executions} and ONLY
        assert LEVELS.load_level("/Game/ThirdPerson/Lvl_ThirdPerson")
        game_mode = unreal.load_class(None, "/Game/Scaleborn/BP_ScalebornGameMode.BP_ScalebornGameMode_C")
        EDITOR.get_editor_world().get_world_settings().set_editor_property("default_game_mode", game_mode)
    else:
        assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE did not start", 180)
    world = EDITOR.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    spawn_location = rider.get_actor_location()
    action = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    camera = rider.get_component_by_class(unreal.ScalebornKillCamComponent)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    assert action and camera
    baseline_setting = player.is_kill_cam_enabled()
    if not baseline_setting:
        player.scaleborn_kill_cam(True)
    player_camera = unreal.GameplayStatics.get_player_camera_manager(world, 0)
    gameplay = rider.get_controller().get_fab_gameplay()
    leveling_class = unreal.load_class(None, "/Game/SoulslikeStatsSystem/SoulslikeSystems/Components/BPC_Leveling.BPC_Leveling_C")
    yield from until(lambda: rider.get_component_by_class(leveling_class), "Leveling component did not attach")
    leveling = rider.get_component_by_class(leveling_class)

    def currency():
        for item in ("upgradecurrency", "upgrade_currency", "UpgradeCurrency"):
            try:
                return float(leveling.get_editor_property(item))
            except Exception:
                continue
        raise AssertionError(f"Cannot read upgrade currency from {leveling.get_class().get_name()}")

    def actors(cls):
        return unreal.GameplayStatics.get_all_actors_of_class(world, cls)

    def spawn(cls, point, yaw=0, pitch=0):
        transform = unreal.Transform()
        transform.translation = point
        transform.rotation = unreal.Rotator(yaw=yaw, pitch=pitch).quaternion()
        statics = unreal.get_default_object(unreal.GameplayStatics)
        scale = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        instance = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, cls.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale))
        return statics.call_method("FinishSpawningActor", args=(instance, transform, scale))

    floor = platform(world)
    ground = floor - unreal.Vector(0, 0, 100)
    for sentry in actors(unreal.ScalebornBeachSentry):
        sentry.set_actor_tick_enabled(False)

    capture = None
    render_target = None
    if CAPTURE:
        rig = spawn(unreal.SceneCapture2D, floor)
        capture = rig.capture_component2d
        render_target = unreal.RenderingLibrary.create_render_target2d(world, 960, 540, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
        capture.set_editor_properties(dict(texture_target=render_target, capture_source=unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR,
                                           capture_every_frame=False, capture_on_movement=False))

    def shot(folder, name, location, rotation, fov=66.0, lens=None):
        if not capture:
            return
        folder.mkdir(parents=True, exist_ok=True)
        rig.set_actor_location_and_rotation(location, rotation, False, True)
        capture.set_editor_property("fov_angle", fov)
        if lens:
            capture.set_editor_property("post_process_settings", lens.get_editor_property("post_process_settings"))
        capture.set_editor_property("post_process_blend_weight", lens.get_editor_property("post_process_blend_weight") if lens else 0.0)
        capture.capture_scene()
        unreal.RenderingLibrary.export_render_target(world, render_target, str(folder), f"{name}.png")

    def box(point, dimensions, pitch=0):
        actor = spawn(unreal.StaticMeshActor, point, pitch=pitch)
        part = actor.static_mesh_component
        part.set_mobility(unreal.ComponentMobility.MOVABLE)
        part.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
        part.set_collision_profile_name("BlockAll")
        actor.set_actor_scale3d(dimensions / 100)
        return actor

    def place():
        movement.stop_movement_immediately()
        rot = unreal.Rotator(yaw=0)
        rider.set_actor_location_and_rotation(floor, rot, False, True)
        player.set_control_rotation(rot)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, "No walkable execution test floor")
        yield from frames(8)

    def tap(key):
        player.simulate_key(key, True)
        yield from frames(2)
        player.simulate_key(key, False)
        yield from frames(2)

    def settle_enemy(target, distance, rear, height=0):
        capsule = target.get_component_by_class(unreal.CapsuleComponent)
        move = target.get_component_by_class(unreal.CharacterMovementComponent)
        at = ground + unreal.Vector(distance, 0, capsule.get_scaled_capsule_half_height() + height + 8)
        target.set_actor_location_and_rotation(at, unreal.Rotator(yaw=0 if rear else 180), False, True)
        target.set_actor_tick_enabled(False)
        move.stop_movement_immediately()
        move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(move.is_moving_on_ground, "Victim did not land on the test floor")
        target.set_actor_rotation(unreal.Rotator(yaw=0 if rear else 180), False)

    def damage(target, amount, from_player=True):
        instigator = player if from_player else None
        causer = rider if from_player else None
        return unreal.GameplayStatics.apply_damage(target, amount, instigator, causer, unreal.DamageType)

    def low(target, health):
        assert damage(target, health() - 5) > 0
        assert 0 < health() <= 5

    def assert_reset():
        yield from until(lambda: not action.is_playing_execution() and not camera.is_shot_active(),
                         "Execution or camera did not finish", 45)
        assert player.get_view_target() == rider, player.get_view_target()
        assert abs(unreal.GameplayStatics.get_global_time_dilation(world) - 1.0) < .001
        assert not player.is_move_input_ignored()
        assert rider.get_editor_property("can_be_damaged")

    def wait_for_playback(target, health, name, expect_view=True, export=False):
        folder = OUTPUT / name
        rotations = []
        end = monotonic() + 48
        index = 0
        frame = 0
        entered = False
        saw_view = False
        saw_slow = False
        saw_hit_stop = False
        while action.is_playing_execution() or not entered:
            assert monotonic() < end, f"{name} never completed playback"
            entered |= action.is_playing_execution()
            target_view = camera.is_using_execution_view()
            saw_view |= target_view
            dilation = unreal.GameplayStatics.get_global_time_dilation(world)
            saw_slow |= .03 < dilation < .8
            saw_hit_stop |= dilation <= .022
            if export and target_view and frame % 3 == 0:
                lens = player.get_view_target().get_component_by_class(unreal.CameraComponent)
                shot(folder, f"killcam_{index:03d}", player_camera.get_camera_location(),
                     player_camera.get_camera_rotation(), player_camera.get_fov_angle(), lens)
                index += 1
            if export and not rotations and health() <= 0:
                rider_hip = rider.get_component_by_class(unreal.SkeletalMeshComponent).get_socket_location("pelvis")
                victim_mesh = target.get_component_by_class(unreal.SkeletalMeshComponent)
                victim_hip = victim_mesh.get_socket_location("pelvis" if victim_mesh.does_socket_exist("pelvis") else "Hips")
                focus = (rider_hip + victim_hip) * .5 + unreal.Vector(0, 0, 12)
                distance = max(295, (rider_hip - victim_hip).length() * .9 + 150)
                for angle in range(0, 360, 45):
                    radians = angle * pi / 180
                    eye = focus + unreal.Vector(cos(radians) * distance, sin(radians) * distance, 110)
                    shot(folder, f"impact_{angle:03d}", eye, unreal.MathLibrary.find_look_at_rotation(eye, focus))
                    rotations.append(angle)
            frame += 1
            yield
        assert health() == 0, f"{name} left the victim at {health()} HP"
        assert saw_view == expect_view, f"{name} camera view was {saw_view}"
        if player.is_kill_cam_enabled():
            assert saw_slow and saw_hit_stop, f"{name} failed to slow down and hit-stop"
        else:
            assert not saw_slow and not saw_hit_stop, f"{name} changed time with the kill-cam disabled"
        return {"camera": saw_view, "slow_motion": saw_slow, "hit_stop": saw_hit_stop,
                "captured_frames": index, "impact_angles": rotations}

    def finish_case(name, case):
        if ONLY and name not in ONLY:
            case.close()
            return
        try:
            RESULTS[name] = {"passed": True, **(yield from case)}
        except Exception:
            RESULTS[name] = {"passed": False, "error": traceback.format_exc()}
        unreal.log(f"EXECUTION_TEST {name}: {json.dumps(RESULTS[name])}")
        OUTPUT.mkdir(parents=True, exist_ok=True)
        (OUTPUT / "execution_playtest.json").write_text(json.dumps(RESULTS, indent=2), encoding="utf-8")

    def new_sentry():
        return spawn(unreal.ScalebornBeachSentry, floor + unreal.Vector(118, 0, 0), 180)

    by_name = {str(entry.name): entry for entry in data.executions}
    default_auto = next(entry for entry in data.executions if entry.style == unreal.ScalebornExecutionStyle.UNARMED_DEFAULT
                        and entry.trigger == unreal.ScalebornExecutionTrigger.AUTO and entry.front)

    def automatic(style, case):
        yield from place()
        if style != default_auto.style:
            started = unreal.GameplayStatics.get_real_time_seconds(world)
            yield from until(lambda: unreal.GameplayStatics.get_real_time_seconds(world) - started >= 20.1,
                             "Auto cooldown did not expire", 60)
        target = new_sentry()
        try:
            yield from settle_enemy(target, 110, False)
            low(target, target.get_health)
            before = currency()
            yield from tap("LeftMouseButton")
            yield from until(lambda: action.is_playing_execution() or target.get_health() <= 0,
                             "Lethal attack did not resolve", 8)
            assert action.is_playing_execution(), "A lethal normal attack failed to start an auto execution"
            name = str(action.get_active_execution())
            assert by_name[name].trigger == unreal.ScalebornExecutionTrigger.AUTO
            assert by_name[name].style == style
            played = yield from wait_for_playback(target, target.get_health, case)
            yield from assert_reset()
            assert currency() == before + 50
            return {"selected": name, **played}
        finally:
            target.destroy_actor()

    yield from finish_case("auto_input", automatic(default_auto.style, "auto_input"))

    def named(entry, prompt=False, capture_case=False, victim=None):
        yield from place()
        target = victim or new_sentry()
        health = target.get_population_health if victim else target.get_health
        try:
            yield from settle_enemy(target, max(entry.align_distance + 25, 114), entry.from_behind)
            low(target, health)
            before = currency()
            if prompt:
                assert "Execute" in player.get_traversal_prompt(), player.get_traversal_prompt()
                yield from tap("E")
                yield from until(action.is_playing_execution, "E failed to start the prompted execution", 4)
            else:
                assert action.play_execution_for_test(target, entry.name), "Named execution failed its eligibility checks"
            assert str(action.get_active_execution()) == str(entry.name)
            player_health = gameplay.get_health()
            damage(rider, 200, from_player=False)
            assert gameplay.get_health() == player_health
            played = yield from wait_for_playback(target, health, str(entry.name), export=capture_case)
            yield from assert_reset()
            assert currency() == before + 50, f"Expected one defeat reward, got {currency() - before}"
            return {"victim": target.get_name(), "reward": 50, **played}
        finally:
            target.destroy_actor()

    def edge(case):
        yield from place()
        target = new_sentry()
        props = []
        try:
            if case == "ledge":
                props.append(box(ground + unreal.Vector(144, 0, 24), unreal.Vector(90, 90, 48)))
                yield from settle_enemy(target, 144, False, height=48)
                low(target, target.get_health)
                assert not action.play_execution_for_test(target, default_auto.name)
                assert not camera.is_shot_active()
            else:
                yield from settle_enemy(target, 114, False)
                low(target, target.get_health)
                if case == "wall":
                    for side in (-1, 1):
                        props.append(box(ground + unreal.Vector(56, side * 73, 110), unreal.Vector(800, 16, 220)))
                if case == "camera_off":
                    player.scaleborn_kill_cam(False)
                assert action.play_execution_for_test(target, default_auto.name)
                if case == "external_kill":
                    before = currency()
                    yield from frames(5)
                    damage(target, 10000, from_player=False)
                    yield from assert_reset()
                    assert target.get_health() == 0 and currency() == before
                else:
                    yield from wait_for_playback(target, target.get_health, case, expect_view=False)
                    yield from assert_reset()
            return {}
        finally:
            if case == "camera_off":
                player.scaleborn_kill_cam(True)
            target.destroy_actor()
            for prop in props:
                prop.destroy_actor()

    for case in ("ledge", "wall", "external_kill", "camera_off"):
        yield from finish_case(case, edge(case))

    def crowd():
        yield from place()
        # The global cooldown also expires while real time advances normally.
        started = unreal.GameplayStatics.get_real_time_seconds(world)
        yield from until(lambda: unreal.GameplayStatics.get_real_time_seconds(world) - started >= 20.1,
                         "Auto cooldown did not expire", 60)
        target = new_sentry()
        bystander = new_sentry()
        try:
            yield from settle_enemy(target, 108, False)
            yield from settle_enemy(bystander, 405, False)
            low(target, target.get_health)
            before = currency()
            other_health = bystander.get_health()
            yield from tap("LeftMouseButton")
            yield from until(lambda: action.is_playing_execution() or target.get_health() <= 0,
                             "Lethal attack did not resolve near a second enemy", 6)
            executed = action.is_playing_execution()
            if executed:
                yield from wait_for_playback(target, target.get_health, "crowd")
            yield from assert_reset()
            assert bystander.get_health() == other_health and currency() == before + 50
            return {"executed": executed, "bystander_health": other_health}
        finally:
            target.destroy_actor()
            bystander.destroy_actor()

    yield from finish_case("two_enemies", crowd())

    styles = unreal.ScalebornExecutionStyle
    for style in (styles.UNARMED_DEFAULT, styles.BOXING, styles.CAPOEIRA, styles.BLADE_DUAL, styles.BLADE_SINGLE):
        entries = [entry for entry in data.executions if entry.style == style]
        if style in (styles.BOXING, styles.CAPOEIRA):
            yield from place()
            yield from tap("M")
        if not entries:
            continue
        if style == styles.BLADE_DUAL:
            yield from tap("R")
            yield from until(lambda: action.get_blade_style() == unreal.ScalebornBladeStyle.DUAL, "Dual katana did not draw")
            yield from frames(45)
        if style == styles.BLADE_SINGLE:
            if action.has_drawn_blades():
                yield from tap("R")
                yield from until(lambda: not action.has_drawn_blades(), "Dual katana did not stow")
                yield from frames(45)
            yield from tap("M")  # Capoeira to Default for a punch combo.
            yield from tap("LeftMouseButton")
            yield from tap("R")
            yield from until(lambda: action.get_blade_style() == unreal.ScalebornBladeStyle.SINGLE, "Single katana did not draw")
            yield from frames(45)
        if style in (styles.BLADE_DUAL, styles.BLADE_SINGLE) and any(
                entry.trigger == unreal.ScalebornExecutionTrigger.AUTO and entry.front for entry in entries):
            case = "auto_input_dual_katana" if style == styles.BLADE_DUAL else "auto_input_single_katana"
            yield from finish_case(case, automatic(style, case))
        for entry in entries:
            name = str(entry.name)
            record = CAPTURE and (not CAPTURE_ONLY or name in CAPTURE_ONLY)
            yield from finish_case(name, named(entry, entry.trigger == unreal.ScalebornExecutionTrigger.PROMPTED, record))

    if action.has_drawn_blades():
        yield from tap("R")
        yield from frames(45)
    if not any(entry.style == styles.BLADE_SINGLE for entry in data.executions):
        yield from tap("M")  # Restore Default after the Capoeira checks.

    def population(population_id):
        target = next((actor for actor in actors(unreal.ScalebornPopulationCharacter)
                       if str(actor.get_population_id()) == population_id), None)
        assert target, f"Pirate Beach did not supply {population_id}"
        return (yield from named(default_auto, victim=target))

    if len(default_auto.victim_clip) > 1:
        yield from finish_case("population_heavy", population("Skeleton_Knight"))
        yield from finish_case("population_quick", population("Crouching_Goblin"))

    def legacy_takedown():
        yield from place()
        target = new_sentry()
        try:
            yield from settle_enemy(target, 118, False)
            prompt = player.get_traversal_prompt()
            assert "Execute" not in prompt and ("Takedown" in prompt or "Throw" in prompt), prompt
            before = currency()
            yield from tap("E")
            yield from until(lambda: str(target.get_active_animation()).startswith("Mixamo/"), "Legacy paired clip did not play")
            assert not action.is_playing_execution() and not camera.is_shot_active()
            yield from until(lambda: target.get_health() < 115, "Legacy nonlethal takedown did not apply damage")
            assert target.get_health() > 0 and currency() == before
            yield from assert_reset()
            return {"legacy_victim_health": target.get_health()}
        finally:
            target.destroy_actor()

    yield from finish_case("legacy_takedown", legacy_takedown())

    def boss_finish():
        yield from place()
        boss = next((actor for actor in actors(unreal.ScalebornWorldBoss)
                     if str(actor.get_encounter_id()) == "Boss.Empress"), None)
        assert boss and boss.get_health() > 0
        boss.set_actor_tick_enabled(False)
        boss.set_actor_location(rider.get_actor_location() + unreal.Vector(390, 0, 50), False, True)
        assert damage(boss, 20000) > 0
        assert boss.get_health() == 0 and not action.is_playing_execution()
        assert camera.is_shot_active()
        yield from assert_reset()
        return {"camera_only": True}

    yield from finish_case("boss_final_hit", boss_finish())

    def population_mystic():
        nonlocal floor, ground
        # Keep the fight inside the cave's streaming range while using the same
        # level surface and approach as the other regional tests.
        beach_floor, beach_ground = floor, ground
        floor = unreal.Vector(154550, -192, 26000)
        ground = floor - unreal.Vector(0, 0, 100)
        stage = box(ground - unreal.Vector(0, 0, 50), unreal.Vector(4800, 4800, 100))
        # Supply a walkable surface at the encounter's spawn probe for NullRHI.
        # The normal regional spawner still configures the Mystic and its rig.
        spawn_stage = box(unreal.Vector(157475, 1615.5, 8680), unreal.Vector(1000, 1000, 100))
        try:
            yield from place()
            target_id = "The_Wailing_Horror"
            yield from until(lambda: any(str(actor.get_population_id()) == target_id
                                         for actor in actors(unreal.ScalebornPopulationCharacter)),
                             "Dragon Cave did not stream its Mystic enemy", 180)
            return (yield from population(target_id))
        finally:
            rider.set_actor_location(beach_floor, False, True)
            stage.destroy_actor()
            spawn_stage.destroy_actor()
            floor, ground = beach_floor, beach_ground

    if len(default_auto.victim_clip) > 1:
        yield from finish_case("population_mystic", population_mystic())

    def blocked_by_movement(mounted):
        yield from place()
        entry = next(row for row in data.executions if row.style == default_auto.style
                     and row.trigger == unreal.ScalebornExecutionTrigger.PROMPTED)
        target = new_sentry()
        try:
            yield from settle_enemy(target, 118, entry.from_behind)
            low(target, target.get_health)
            assert "Execute" in player.get_traversal_prompt(), "Sentry was ineligible on dry land"
            if mounted:
                rider.set_actor_location(spawn_location, False, True)
                yield from until(movement.is_moving_on_ground, "Scarlett did not return to the beach")
                yield from mount(world, player, rider)
                assert player.is_controlling_dragon()
                assert rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent).is_seated()
            else:
                rider.set_actor_location(unreal.Vector(-14500, -1800, 120), False, True)
                yield from until(movement.is_swimming, "Scarlett did not enter Pirate Bay")
            approach = rider.get_actor_forward_vector()
            facing = unreal.Rotator(yaw=rider.get_actor_rotation().yaw + (0 if entry.from_behind else 180))
            target.get_component_by_class(unreal.CharacterMovementComponent).disable_movement()
            target.set_actor_location_and_rotation(rider.get_actor_location() + approach * 118,
                                                   facing, False, True)
            assert "Execute" not in player.get_traversal_prompt()
            assert not action.play_execution_for_test(target, entry.name)
            assert not action.is_playing_execution() and not camera.is_shot_active()
            assert target.get_health() == 5 and unreal.GameplayStatics.get_global_time_dilation(world) == 1.0
            return {"eligible_on_land": True, "execution_blocked": True}
        finally:
            target.destroy_actor()

    yield from finish_case("swimming", blocked_by_movement(False))
    yield from finish_case("mounted", blocked_by_movement(True))
    if not baseline_setting:
        player.scaleborn_kill_cam(False)


sequence = run()
last_world_time = None


def step(_delta):
    global last_world_time
    world = EDITOR.get_game_world()
    if world and world.get_world_settings():
        now = unreal.GameplayStatics.get_real_time_seconds(world)
        if now == last_world_time:
            return
        last_world_time = now
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        RESULTS["setup"] = {"passed": False, "error": traceback.format_exc()}
        unreal.log_error(RESULTS["setup"]["error"])
    OUTPUT.mkdir(parents=True, exist_ok=True)
    (OUTPUT / "execution_playtest.json").write_text(json.dumps(RESULTS, indent=2), encoding="utf-8")
    unreal.log("EXECUTION_TEST " + ("PASS" if RESULTS and all(r["passed"] for r in RESULTS.values()) else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
