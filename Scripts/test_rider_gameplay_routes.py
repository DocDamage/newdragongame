"""Verify Scarlett's regular controls drive the new animation routes and game state."""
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
output = project / "Saved/rider_gameplay_routes_playtest.json"
results = {}

helpers = project / "Scripts/test_rider_animation_catalog.py"
tree = ast.parse(helpers.read_text(encoding="utf-8-sig"))
functions = {"frames", "until", "platform", "mount"}
exec(compile(ast.Module([node for node in tree.body if isinstance(node, ast.FunctionDef)
                         and node.name in functions], type_ignores=[]), str(helpers), "exec"))


def record(name, case):
    try:
        results[name] = {"passed": True, **(yield from case)}
    except Exception:
        results[name] = {"passed": False, "error": traceback.format_exc()}
    unreal.log(f"RIDER GAMEPLAY ROUTES {name}: {json.dumps(results[name])}")


def run():
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not start", 120)
    world = editor.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: pc and pc.get_controlled_pawn(), "Scarlett did not spawn")
    rider = pc.get_controlled_pawn()
    move = rider.get_component_by_class(unreal.CharacterMovementComponent)
    anim = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    for enemy in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornBeachSentry):
        enemy.set_actor_tick_enabled(False)
    origin = platform(world)

    def tap(key):
        shifted = key == "Shift+RightBracket"
        if shifted:
            pc.simulate_key("LeftShift", True)
            key = "RightBracket"
        pc.simulate_key(key, True)
        yield from frames(2)
        pc.simulate_key(key, False)
        if shifted:
            pc.simulate_key("LeftShift", False)
        yield

    def clip():
        return str(anim.get_active_rider_animation())

    def at(point, yaw=0):
        move.stop_movement_immediately()
        rotation = unreal.Rotator(yaw=yaw)
        rider.set_actor_location_and_rotation(point, rotation, False, True)
        pc.set_control_rotation(rotation)
        move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(move.is_moving_on_ground, f"Did not land at {point}", 8)
        yield from frames(25)

    def weapon_swap(key, value):
        yield from tap(key)
        yield from until(lambda: actions.get_equipped_weapon() == value, f"Could not switch weapon with {key}", 7)
        yield from frames(85)

    def spawn_on_platform(cls, point):
        transform = unreal.Transform()
        transform.translation = point
        statics = unreal.get_default_object(unreal.GameplayStatics)
        scale = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        actor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, cls.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale))
        statics.call_method("FinishSpawningActor", args=(actor, transform, scale))
        return actor

    def gait_and_jump():
        yield from at(origin)
        chosen = "Mannequin/Unarmed/Walk/MF_Unarmed_Walk_Fwd"
        assert pc.set_rider_gameplay_animation_binding(chosen)
        before = rider.get_actor_location()
        pc.simulate_key("W", True)
        try:
            yield from until(lambda: clip() == chosen, "Walking did not use the assigned gait", 5)
            yield from frames(18)
            distance = (rider.get_actor_location() - before).length()
            assert distance > 85, distance
            yield from tap("SpaceBar")
            yield from until(move.is_falling, "Space did not jump", 3)
            yield from until(lambda: clip().endswith("/MM_Jump"), f"No jump clip: {clip()}", 3)
        finally:
            pc.simulate_key("W", False)
            pc.clear_rider_gameplay_animation_binding(chosen)
        yield from until(move.is_moving_on_ground, "Jump did not land", 4)
        return {"gait": chosen, "walk_cm": round(distance)}

    yield from record("walk_and_jump", gait_and_jump())

    def sword_loadouts():
        yield from at(origin)
        target = spawn_on_platform(unreal.ScalebornPracticeTarget, rider.get_actor_location() + unreal.Vector(130, 0, -87))
        for key, weapon, group in (
                ("Equals", unreal.ScalebornRiderWeapon.GREAT_SWORD, "Great_Sword"),
                ("Shift+RightBracket", unreal.ScalebornRiderWeapon.SWORD_SHIELD, "Sword_And_Shield")):
            yield from weapon_swap(key, weapon)
            before = target.hits
            yield from tap("LeftMouseButton")
            assert f"/{group}/" in clip(), clip()
            yield from until(lambda: target.hits == before + 1, f"{group} dealt no damage", 5)
            yield from frames(60)
            pc.simulate_key("RightMouseButton", True)
            try:
                yield from until(lambda: f"/{group}/" in clip() and "Block" in clip(), f"{group} did not guard", 4)
            finally:
                pc.simulate_key("RightMouseButton", False)
            yield from frames(25)
        shield = next(part for part in rider.get_components_by_class(unreal.StaticMeshComponent)
                      if part.get_name() == "EquippedShield")
        assert shield.is_visible(), "Shield prop was hidden"
        yield from weapon_swap("Shift+RightBracket", unreal.ScalebornRiderWeapon.NONE)
        assert not shield.is_visible(), "Stowing left the shield attached visibly"
        hits = target.hits
        target.destroy_actor()
        return {"target_hits": hits, "shield_attached_and_stowed": True}

    yield from record("greatsword_and_shield", sword_loadouts())

    def moving_bow_aim():
        yield from at(origin)
        yield from weapon_swap("Three", unreal.ScalebornRiderWeapon.BOW)
        pc.simulate_key("RightMouseButton", True)
        try:
            yield from until(lambda: clip() == "Fab/Archery/Ready", "Ground aim never settled", 7)
            before = rider.get_actor_location()
            pc.simulate_key("D", True)
            try:
                pose = "Mixamo/Pro_Longbow/Standing_Aim_Walk_Right"
                yield from until(lambda: clip() == pose, f"Missing aim walk: {clip()}", 5)
                yield from frames(15)
            finally:
                pc.simulate_key("D", False)
            travel = (rider.get_actor_location() - before).length()
            assert travel > 35, travel
        finally:
            pc.simulate_key("RightMouseButton", False)
        yield from frames(25)
        yield from weapon_swap("Three", unreal.ScalebornRiderWeapon.NONE)
        return {"aim_strafe_cm": round(travel)}

    yield from record("walk_with_bow_drawn", moving_bow_aim())

    def spear_companion():
        yield from at(origin)
        yield from weapon_swap("One", unreal.ScalebornRiderWeapon.POLEARM)
        chosen = "Weapons/Spear/1Hand/Pose02/A_1H_02_Thrust_Mid"
        assert pc.set_rider_gameplay_animation_binding(chosen)
        yield from tap("LeftMouseButton")
        assert clip() == chosen, clip()
        companion = next(part for part in rider.get_components_by_class(unreal.SkeletalMeshComponent)
                         if part.get_name() == "SpearAnimationPreview")
        assert companion.is_visible()
        yield from until(lambda: not companion.is_visible(), "Spear companion did not swap back to the held spear", 5)
        assert pc.clear_rider_gameplay_animation_binding(chosen)
        yield from frames(12)
        transfer = "Weapons/SpearProp/2Hand/Pose01/A_SpearIK_2H01_to_1H02"
        assert pc.set_rider_gameplay_animation_binding(transfer)
        yield from tap("CapsLock")
        yield from until(lambda: clip() == "Weapons/Spear/2Hand/Pose01/A_2H01_to_1H02", f"No grip transfer: {clip()}", 5)
        assert companion.is_visible(), "Grip transfer did not animate the spear prop"
        yield from until(lambda: clip() == "Weapons/Spear/1Hand/Pose02/A_1H_Idle_02", f"Grip transition did not persist: {clip()}", 6)
        yield from tap("LeftMouseButton")
        yield from until(lambda: clip() == chosen, f"New spear grip did not drive its thrust: {clip()}", 5)
        yield from frames(65)
        yield from weapon_swap("One", unreal.ScalebornRiderWeapon.NONE)
        return {"spear_companion_followed_a_real_thrust": True, "persistent_grip_transfer": True}

    yield from record("spear_companion", spear_companion())

    def torch_equipment():
        yield from at(origin)
        yield from weapon_swap("L", unreal.ScalebornRiderWeapon.TORCH)
        torch_light = next(part for part in rider.get_components_by_class(unreal.PointLightComponent)
                           if part.get_name() == "ScarlettTorchLight")
        assert torch_light.is_visible(), "Equipped torch did not light"
        pc.simulate_key("W", True)
        try:
            yield from until(lambda: clip() == "Mixamo/Torch/Standing_Torch_Walk_Forward", f"No torch walk: {clip()}", 5)
        finally:
            pc.simulate_key("W", False)
        yield from frames(20)
        pc.set_control_rotation(unreal.Rotator(pitch=38))
        yield from tap("RightMouseButton")
        assert clip() == "Mixamo/Torch/Standing_Torch_Inspect_Upward", clip()
        yield from frames(90)
        yield from weapon_swap("L", unreal.ScalebornRiderWeapon.NONE)
        assert not torch_light.is_visible(), "The stowed torch still cast light"
        return {"walked_and_inspected_with_light": True}

    yield from record("torch", torch_equipment())

    def world_objects():
        fixtures = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornRiderInteractable)
        by_type = {actor.get_editor_property("interaction"): actor for actor in fixtures}
        door = by_type[unreal.ScalebornInteraction.DOOR]
        lever = by_type[unreal.ScalebornInteraction.LEVER]
        crop = by_type[unreal.ScalebornInteraction.CROP]
        height = rider.capsule_component.get_scaled_capsule_half_height()
        def approach(actor, desired):
            target = actor.get_actor_location()
            for direction in (actor.get_actor_forward_vector(), -actor.get_actor_forward_vector(),
                              actor.get_actor_right_vector(), -actor.get_actor_right_vector()):
                point = target - direction * 112 + unreal.Vector(0, 0, height + 18)
                yield from at(point)
                delta = target - rider.get_actor_location()
                yaw = math.degrees(math.atan2(delta.y, delta.x))
                pc.set_control_rotation(unreal.Rotator(yaw=yaw))
                yield from frames(3)
                if desired in pc.get_traversal_prompt():
                    return
            raise AssertionError(f"{desired} was unavailable near {target}, last prompt {pc.get_traversal_prompt()}")

        yield from approach(lever, "Pull lever")
        assert not door.is_activated()
        yield from tap("E")
        yield from until(lambda: clip() == "Fab/Interaction/PullLever", f"Lever pull did not play: {clip()}", 6)
        yield from until(door.is_activated, "The linked door stayed closed", 6)
        yield from until(lambda: clip() == "Fab/Interaction/ReleaseLever", "Lever release did not play", 6)
        yield from frames(70)
        yield from approach(crop, "Plant seeds")
        harvest = "Pick_Fruit" if "Mixamo/Field_Work/Pick_Fruit" in map(str, anim.get_rider_animation_ids()) else "Pull_Plant"
        for name in ("Dig_And_Plant_Seeds", "Watering", harvest):
            yield from tap("E")
            yield from until(lambda: clip().endswith("/" + name), f"Crop interaction missed {name}, saw {clip()}", 6)
            yield from until(lambda: not clip().endswith("/" + name), f"{name} never finished", 14)
            yield from frames(15)
        crate = next(obj for obj in fixtures if obj.get_editor_property("interaction") == unreal.ScalebornInteraction.CRATE and obj.get_owner() is None)
        yield from approach(crate, "Carry crate")
        yield from tap("E")
        yield from until(lambda: crate.get_attach_parent_actor() == rider, "Scarlett did not pick up the crate", 5)
        pc.simulate_key("W", True)
        try:
            yield from until(lambda: clip() == "Mixamo/Farming/Holding_Walk", f"No carry gait: {clip()}", 5)
        finally:
            pc.simulate_key("W", False)
        yield from tap("LeftMouseButton")
        yield from until(lambda: clip() == "Mixamo/Actions/Throw_Object", f"No crate throw: {clip()}", 5)
        yield from until(lambda: crate.get_attach_parent_actor() is None, "Throw never released the crate", 5)
        part = next(mesh for mesh in crate.get_components_by_class(unreal.StaticMeshComponent) if mesh.get_name() == "MovingPart")
        assert part.is_simulating_physics(), "Released crate had no physics"
        assert part.get_physics_linear_velocity().length() > 100, "Throw failed to move the crate"
        yield from until(lambda: clip() != "Mixamo/Actions/Throw_Object", "Throw never finished", 8)
        return {"linked_door_open": door.is_activated(), "plant_water_harvest": True, "crate_throw_has_physics": True}

    yield from record("door_lever_crop", world_objects())

    def rope_variant():
        hold = "Mixamo/Swinging/Swinging"
        assert pc.set_rider_gameplay_animation_binding(hold)
        ground = origin + unreal.Vector(0, 750, -100)
        spawn_on_platform(unreal.ScalebornSwingRope, ground + unreal.Vector(0, 0, 633))
        yield from at(ground + unreal.Vector(-80, 0, 105))
        yield from tap("Z")
        yield from until(lambda: clip() == hold and move.is_flying(), f"Assigned rope pose did not play: {clip()}", 5)
        pc.simulate_key("W", True)
        try:
            before = rider.get_actor_location()
            yield from until(lambda: rider.get_actor_location().x - before.x > 185, "Rope did not swing", 6)
            yield from tap("SpaceBar")
            yield from until(move.is_falling, "Scarlett stayed attached to the rope", 4)
            velocity = rider.get_velocity()
            assert velocity.x > 300 and velocity.z > 225, velocity
        finally:
            pc.simulate_key("W", False)
            pc.clear_rider_gameplay_animation_binding(hold)
        return {"jump_velocity_cm_s": [round(velocity.x), round(velocity.z)]}

    yield from record("swing_and_release", rope_variant())

    def mounted_rest():
        dragon = yield from mount(world, pc, rider)
        yield from until(pc.is_controlling_dragon, "Mount did not possess the dragon", 8)
        yield from frames(35)
        yield from tap("M")
        yield from until(lambda: clip().endswith("/AS_Sleeping_on_Dragon"), f"Missing rest transition: {clip()}", 9)
        yield from until(lambda: clip().endswith("/AS_Sleeping_on_Dragon_Loop"), "Rest never reached its loop", 10)
        yield from tap("M")
        yield from until(lambda: "Sleeping_on_Dragon" not in clip(), "Scarlett stayed in the sleep pose", 8)
        return {"dragon": dragon.get_name(), "entered_and_left_rest": True}

    yield from record("mounted_rest", mounted_rest())


sequence = run()
last_time = None


def step(_):
    global last_time
    world = editor.get_game_world()
    if world and world.get_world_settings():
        now = unreal.GameplayStatics.get_time_seconds(world)
        if now == last_time:
            return
        last_time = now
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        results["setup"] = {"passed": False, "error": traceback.format_exc()}
    output.write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("RIDER GAMEPLAY ROUTES " + ("PASS" if results and all(x["passed"] for x in results.values()) else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(step)
