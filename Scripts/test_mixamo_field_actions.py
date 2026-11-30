"""Exercise the new Mixamo actions through Scarlett's regular controls in PIE."""
import ast
import json
from pathlib import Path
from time import monotonic
import traceback

import unreal

PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
HELPERS = PROJECT / "Scripts/test_rider_animation_catalog.py"
tree = ast.parse(HELPERS.read_text(encoding="utf-8-sig"))
exec(compile(ast.Module([node for node in tree.body
                         if isinstance(node, ast.FunctionDef) and node.name in {"frames", "until", "platform"}],
                        type_ignores=[]), str(HELPERS), "exec"))
results = {}


def run():
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE did not start", 120)
    world = EDITOR.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    anim = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    origin = platform(world)
    half = rider.capsule_component.get_scaled_capsule_half_height()
    fixtures = []

    def spawn(kind, at, interaction=None):
        transform = unreal.Transform()
        transform.translation = at
        statics = unreal.get_default_object(unreal.GameplayStatics)
        scale = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        actor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, kind.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale))
        if interaction is not None:
            actor.set_editor_property("interaction", interaction)
        statics.call_method("FinishSpawningActor", args=(actor, transform, scale))
        fixtures.append(actor)
        return actor

    def tap(key):
        player.simulate_key(key, True)
        yield from frames(2)
        player.simulate_key(key, False)
        yield

    def clip():
        return str(anim.get_active_rider_animation())

    def watch(end, timeout=8):
        first = clip()
        try:
            yield from until(lambda: clip().endswith("/" + end), f"Expected {end}", timeout)
        except AssertionError as error:
            raise AssertionError(f"{error}. Started with {first}, ended with {clip()}, prompt {player.get_traversal_prompt()}") from error

    def reset():
        yield from frames(55)
        movement.stop_movement_immediately()
        yaw = unreal.Rotator()
        rider.set_actor_location_and_rotation(origin, yaw, False, True)
        player.set_control_rotation(yaw)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, "Scarlett missed the test floor", 8)
        yield from frames(22)

    def finished(name):
        yield from until(lambda: not clip().endswith("/" + name), f"{name} never finished", 8)

    def combat():
        yield from reset()
        target = spawn(unreal.ScalebornPracticeTarget, rider.get_actor_location() + unreal.Vector(118, 0, -half))
        player.simulate_key("W", True)
        yield from frames(3)
        yield from tap("LeftMouseButton")
        player.simulate_key("W", False)
        yield from watch("Cross_Punch")
        yield from until(lambda: target.hits >= 1, "The cross did not damage its target", 5)
        yield from finished("Cross_Punch")
        yield from frames(18)
        yield from tap("V")
        yield from watch("Kicking")
        yield from until(lambda: target.hits >= 2, "The kick did not damage its target", 5)
        yield from finished("Kicking")
        yield from frames(18)
        target.destroy_actor()
        player.simulate_key("RightMouseButton", True)
        try:
            yield from watch("Block")
            yield from watch("Block_Hold")
        finally:
            player.simulate_key("RightMouseButton", False)
        yield from finished("Block_Hold")
        return {"hits": 2, "unarmed_guard": True}

    def evades():
        yield from reset()
        before = rider.get_actor_location()
        player.simulate_key("A", True)
        yield from frames(3)
        yield from tap("Q")
        player.simulate_key("A", False)
        yield from watch("Dodging_Left_Right_Dodge_Mirrored")
        yield from finished("Dodging_Left_Right_Dodge_Mirrored")
        assert (rider.get_actor_location() - before).length() > 55, "Sidestep stayed in place"
        yield from reset()
        player.simulate_key("S", True)
        yield from frames(3)
        yield from tap("Q")
        player.simulate_key("S", False)
        yield from watch("Dodging_Back")
        yield from finished("Dodging_Back")
        yield from reset()
        player.simulate_key("LeftShift", True)
        yield from frames(3)
        yield from tap("Q")
        player.simulate_key("LeftShift", False)
        yield from watch("Flip_Evade")
        yield from finished("Flip_Evade")
        return {"left_step": True, "backstep": True, "flip": True}

    def cover():
        yield from reset()
        wall = spawn(unreal.StaticMeshActor, rider.get_actor_location() + unreal.Vector(137, 0, 35))
        part = wall.static_mesh_component
        part.set_mobility(unreal.ComponentMobility.MOVABLE)
        part.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
        part.set_collision_profile_name("BlockAll")
        wall.set_actor_scale3d(unreal.Vector(.40, 8, 3.6))
        yield from frames(4)
        assert "Take cover" in player.get_traversal_prompt(), f"{player.get_traversal_prompt()} at {rider.get_actor_location()}, {clip()}"
        yield from tap("E")
        yield from watch("Cover_Idle")
        start = rider.get_actor_location()
        player.simulate_key("D", True)
        try:
            yield from watch("Left_Cover_Sneak_1")
            yield from until(lambda: rider.get_actor_location().y - start.y >= 48, "Cover did not slide to screen right", 5)
        finally:
            player.simulate_key("D", False)
        player.simulate_key("W", True)
        try:
            yield from watch("Stand_Cover_To_Look")
        finally:
            player.simulate_key("W", False)
        yield from tap("E")
        yield from watch("Cover_To_Stand")
        yield from finished("Cover_To_Stand")
        wall.destroy_actor()
        return {"take_cover": True, "slide": True, "peek": True, "exit": True}

    def paired_and_rifle():
        yield from reset()
        sentry = spawn(unreal.ScalebornBeachSentry, rider.get_actor_location() + unreal.Vector(153, 0, 2))
        sentry.set_actor_tick_enabled(False)
        sentry_move = sentry.get_component_by_class(unreal.CharacterMovementComponent)
        yield from until(sentry_move.is_moving_on_ground, "Sentry missed the test floor", 5)
        sentry.set_actor_rotation(unreal.Rotator(yaw=180), True)
        yield from frames(5)
        assert "Takedown" in player.get_traversal_prompt(), player.get_traversal_prompt()
        before = sentry.get_health()
        yield from tap("E")
        yield from watch("Double_Leg_Takedown_Attacker_1")
        assert str(sentry.get_active_animation()).endswith("/Double_Leg_Takedown_Victim")
        yield from until(lambda: sentry.get_health() < before, "Takedown ended without damage", 8)
        damage = round(before - sentry.get_health())
        yield from reset()
        sentry.set_actor_rotation(unreal.Rotator(), True)
        yield from tap("Period")
        yield from watch("Rifle_Draw")
        yield from finished("Rifle_Draw")
        yield from frames(18)
        assert actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.RIFLE
        assert "Restrain" in player.get_traversal_prompt(), player.get_traversal_prompt()
        yield from tap("E")
        yield from watch("Taken_Hostage_Villain")
        assert str(sentry.get_active_animation()).endswith("/Taken_Hostage_Victim")
        yield from watch("Hostage_Situation_Idle_Villain")
        yield from tap("E")
        yield from watch("Release_Hostage_Villain")
        assert str(sentry.get_active_animation()).endswith("/Release_Hostage_Hostage")
        yield from finished("Release_Hostage_Villain")
        yield from frames(18)
        yield from tap("Period")
        yield from watch("Rifle_Stow")
        yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.NONE, "Rifle stayed equipped", 5)
        sentry.destroy_actor()
        return {"takedown_damage": damage, "synced_restrain_and_release": True, "rifle_draw_and_stow": True}

    def field_work():
        yield from reset()
        if actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.RIFLE:
            yield from tap("Period")
            yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.NONE, "Couldn't stow the rifle", 5)
        ground = rider.get_actor_location() - unreal.Vector(0, 0, half)
        crate = spawn(unreal.ScalebornRiderInteractable, ground + unreal.Vector(105, 0, 0), unreal.ScalebornInteraction.CRATE)
        yield from frames(4)
        assert "Carry crate" in player.get_traversal_prompt(), f"Crate prompt {player.get_traversal_prompt()} at {rider.get_actor_location()}"
        yield from tap("E")
        yield from watch("Crate_Lift")
        yield from until(lambda: crate.get_owner() == rider, "The lift never attached the crate", 6)
        yield from finished("Crate_Lift")
        yield from frames(18)
        yield from tap("E")
        yield from watch("Tender_Placement")
        yield from until(lambda: crate.get_owner() is None, "Placement never released the crate", 6)
        yield from finished("Tender_Placement")
        crate.destroy_actor()
        crop = spawn(unreal.ScalebornRiderInteractable, ground + unreal.Vector(120, 0, 0), unreal.ScalebornInteraction.CROP)
        yield from until(lambda: "Plant seeds" in player.get_traversal_prompt(), "Crop has no plant prompt", 6)
        for motion, prompt in (("Dig_And_Plant_Seeds", "Water seedlings"), ("Watering", "Harvest crop"), ("Pick_Fruit", "Plant seeds")):
            yield from tap("E")
            yield from watch(motion)
            yield from finished(motion)
            yield from until(lambda: prompt in player.get_traversal_prompt(), f"Crop did not advance after {motion}", 6)
        crop.destroy_actor()
        return {"crate_lift_and_placement": True, "crop_harvest": True}

    def reactions():
        yield from reset()
        source = spawn(unreal.ScalebornPracticeTarget, rider.get_actor_location() + unreal.Vector(145, 0, -half))
        unreal.GameplayStatics.apply_damage(rider, 10, None, source, None)
        yield from watch("Punch_Impact")
        yield from finished("Punch_Impact")
        unreal.GameplayStatics.apply_damage(rider, 75, None, source, None)
        yield from watch("Sweep_Fall")
        yield from watch("Getting_Up")
        yield from finished("Getting_Up")
        source.destroy_actor()
        return {"frontal_reaction": True, "knockdown_and_get_up": True}

    def new_motions():
        yield from reset()
        yield from tap("M")
        player.simulate_key("W", True)
        try:
            yield from watch("Boxing_Walking")
        finally:
            player.simulate_key("W", False)
        steps = []
        for key, side in (("A", "Left"), ("D", "Right")):
            for modifier, length in (("LeftControl", "Short"), (None, "Medium"), ("LeftShift", "Long")):
                motion = f"{length}_{side}_Side_Step"
                player.simulate_key(key, True)
                if modifier:
                    player.simulate_key(modifier, True)
                try:
                    yield from frames(4)
                    yield from tap("Q")
                    yield from watch(motion)
                finally:
                    player.simulate_key(key, False)
                    if modifier:
                        player.simulate_key(modifier, False)
                yield from finished(motion)
                yield from frames(7)
                steps.append(motion)

        yield from reset()
        yield from tap("M")
        yield from watch("Ginga_Variation_1")
        target = spawn(unreal.ScalebornPracticeTarget, rider.get_actor_location() + unreal.Vector(107, 0, -half))
        yield from tap("LeftMouseButton")
        yield from watch("Martelo_2")
        yield from until(lambda: target.hits > 0, "Capoeira kick did not damage the target")
        yield from finished("Martelo_2")
        target.destroy_actor()
        yield from tap("Nine")
        yield from watch("Capoeira")
        yield from tap("Q")
        yield from finished("Capoeira")
        yield from reset()
        sentry = spawn(unreal.ScalebornBeachSentry, rider.get_actor_location() + unreal.Vector(153, 0, 2))
        sentry.set_actor_tick_enabled(False)
        sentry_move = sentry.get_component_by_class(unreal.CharacterMovementComponent)
        yield from until(sentry_move.is_moving_on_ground, "Throw partner missed the platform")
        sentry.set_actor_rotation(unreal.Rotator(yaw=180), True)
        before = sentry.get_health()
        player.simulate_key("LeftControl", True)
        try:
            yield from until(lambda: "Flying throw" in player.get_traversal_prompt(), player.get_traversal_prompt(), 5)
            yield from tap("E")
            yield from watch("Flying_Shoulder_Throw")
            assert str(sentry.get_active_animation()).endswith("/Shoulder_Throw_Victim")
        finally:
            player.simulate_key("LeftControl", False)
        yield from until(lambda: sentry.get_health() < before, "Flying throw ended without damage")
        throw_damage = round(before - sentry.get_health())
        sentry.destroy_actor()
        yield from frames(14)
        yield from tap("M")

        yield from reset()
        player.simulate_key("LeftControl", True)
        try:
            yield from frames(4)
            yield from tap("G")
            yield from watch("Casting_Spell")
        finally:
            player.simulate_key("LeftControl", False)
        yield from tap("Q")
        yield from finished("Casting_Spell")

        yield from reset()
        at = rider.get_actor_location()
        ledge = spawn(unreal.StaticMeshActor, at + unreal.Vector(-103, 0, 86 - half))
        part = ledge.static_mesh_component
        part.set_mobility(unreal.ComponentMobility.MOVABLE)
        part.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
        part.set_collision_profile_name("BlockAll")
        ledge.set_actor_scale3d(unreal.Vector(3.6, 4, 1.72))
        rider.set_actor_location(at + unreal.Vector(0, 0, 179), False, True)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, "Scarlett missed the upper ledge")
        yield from frames(14)
        player.simulate_key("LeftControl", True)
        try:
            yield from frames(4)
            yield from tap("Z")
            yield from watch("Climbing_Down")
        finally:
            player.simulate_key("LeftControl", False)
        yield from finished("Climbing_Down")
        yield from until(movement.is_moving_on_ground, "Scarlett did not land below the ledge")
        assert (rider.get_actor_location() - at).x > 100 and abs(rider.get_actor_location().z - at.z) < 15
        ledge.destroy_actor()
        return {"boxing_steps": steps, "capoeira_attack_and_routine": True, "flying_throw_damage": throw_damage,
                "casting_spell": True, "climbed_down": True}

    available = set(map(str, anim.get_rider_animation_ids()))
    expected = json.loads((PROJECT / "Saved/mixamo_animations.json").read_text())["entries"]
    assert set(expected).issubset(available), f"Missing Mixamo entries: {set(expected) - available}"
    results["imported_catalog"] = {"passed": True, "clips": len(expected)}
    for name, test in (("combat", combat), ("evades", evades), ("cover", cover), ("paired_and_rifle", paired_and_rifle),
                       ("field_work", field_work), ("new_motions", new_motions), ("reactions", reactions)):
        try:
            results[name] = {"passed": True, **(yield from test())}
        except Exception:
            results[name] = {"passed": False, "error": traceback.format_exc()}
            for key in ("A", "D", "W", "S", "E", "Q", "V", "RightMouseButton", "LeftMouseButton", "LeftShift", "LeftControl"):
                player.simulate_key(key, False)
            left = player.get_traversal_prompt()
            if "Leave cover" in left or "Q Cancel" in left:
                yield from tap("Q")
        finally:
            for actor in fixtures:
                if unreal.SystemLibrary.is_valid(actor):
                    actor.destroy_actor()
            fixtures.clear()
        unreal.log(f"SCALEBORN MIXAMO FIELD {name} {json.dumps(results[name])}")


sequence = run()
last_time = None


def tick(_):
    global last_time
    world = EDITOR.get_game_world()
    now = unreal.GameplayStatics.get_time_seconds(world) if world else None
    if now is not None and now == last_time:
        return
    last_time = now
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        results["setup"] = {"passed": False, "error": traceback.format_exc()}
        unreal.log_error(results["setup"]["error"])
    (PROJECT / "Saved/mixamo_field_playtest.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("SCALEBORN MIXAMO FIELD " + ("PASS" if all(item["passed"] for item in results.values()) else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
