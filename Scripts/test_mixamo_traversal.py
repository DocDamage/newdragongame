"""Playtest ledge and rope controls against collision fixtures and the beach rope."""
import json
from pathlib import Path
from time import monotonic
import traceback

import unreal


levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
report = {}


def ticks(n):
    for _ in range(n):
        yield


def until(predicate, failure, timeout=16):
    end = monotonic() + timeout
    while monotonic() < end:
        if predicate():
            return
        yield
    raise AssertionError(failure)


def run():
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not start", 120)
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(player.get_controlled_pawn, "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    mesh = rider.mesh
    move = rider.get_component_by_class(unreal.CharacterMovementComponent)
    anim = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    half_height = rider.capsule_component.get_scaled_capsule_half_height()
    base = unreal.Vector(50000, 50000, 9020)
    statics = unreal.get_default_object(unreal.GameplayStatics)
    spawn_scale = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
    cube = unreal.load_asset("/Engine/BasicShapes/Cube")

    def spawn(kind, location):
        transform = unreal.Transform()
        transform.translation = location
        actor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(world, kind.static_class(), transform,
            unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, spawn_scale))
        statics.call_method("FinishSpawningActor", args=(actor, transform, spawn_scale))
        return actor

    def block(offset, scale):
        actor = spawn(unreal.StaticMeshActor, base + unreal.Vector(*offset))
        part = actor.static_mesh_component
        part.set_mobility(unreal.ComponentMobility.MOVABLE)
        part.set_static_mesh(cube)
        part.set_collision_profile_name("BlockAll")
        actor.set_actor_scale3d(unreal.Vector(*scale))
        return actor

    def tap(key):
        player.simulate_key(key, True)
        yield
        player.simulate_key(key, False)
        yield

    def clip():
        return str(anim.get_active_rider_animation())

    def place(location, yaw=0, airborne=False):
        if move.is_flying():
            yield from tap("Q")
        move.stop_movement_immediately()
        facing = unreal.Rotator(yaw=yaw)
        rider.set_actor_location_and_rotation(location, facing, False, True)
        player.set_control_rotation(facing)
        move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        if not airborne:
            yield from until(move.is_moving_on_ground, f"No ground at {location}")
            yield from ticks(18)

    def prep(y=0, x=0, height=0, airborne=False):
        yield from place(base + unreal.Vector(x, y, half_height + 14 + height), airborne=airborne)

    def record(name, test):
        try:
            report[name] = {"passed": True, **(yield from test)}
        except Exception:
            report[name] = {"passed": False, "error": traceback.format_exc()}
        unreal.log(f"SCALEBORN TRAVERSAL {name} {json.dumps(report[name])}")

    practice = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornPracticeRope")
    block((0, 850, -20), (44, 48, .4))
    block((210, 0, 119), (2.2, 3.2, 2.38))
    block((210, 450, 119), (2.2, 2.4, 2.38))
    block((204, 450, 366), (1.52, 2.2, .6))
    block((110, -640, 40), (.95, 2.4, .8))

    def ledge_grab(y=0, airborne=False):
        yield from prep(y=y, height=155 if airborne else 0, airborne=airborne)
        yield from tap("Z")
        yield from until(lambda: clip() == "Traversal/LedgeHold", f"No ledge hold, active clip {clip()}")
        assert move.is_flying(), "The hang did not lock the movement mode"
        yield from ticks(15)

    def grip():
        return (mesh.get_socket_location("hand_l") + mesh.get_socket_location("hand_r")) * .5

    def ledge_moves():
        yield from ledge_grab()
        mark = rider.get_actor_location()
        hand_delta = grip() - (base + unreal.Vector(100, 0, 238))
        hand_error = hand_delta.length()
        distances, moving_hand_offsets = [], []
        for key, motion, sign in (("D", "ShimmyRight", 1), ("A", "ShimmyLeft", -1)):
            before = rider.get_actor_location()
            player.simulate_key(key, True)
            try:
                yield from until(lambda: clip() == "Traversal/" + motion, f"No {motion}, active clip {clip()}")
                yield from ticks(66)
                moving_hand_offsets.append(round(grip().z - (base.z + 238), 1))
            finally:
                player.simulate_key(key, False)
            yield from until(lambda: clip() == "Traversal/LedgeHold", "Shimmy did not return to the hold")
            delta = rider.get_actor_location() - before
            assert delta.y * sign > 47 and abs(delta.x) < 4 and abs(delta.z) < 4, delta
            distances.append(round(delta.y, 1))
        yield from tap("W")
        climb = "Traversal/LedgeClimbBraced" if "Traversal/LedgeClimbBraced" in map(str, anim.get_rider_animation_ids()) else "Traversal/LedgeClimb"
        yield from until(lambda: clip() == climb, "W did not start the climb")
        yield from until(move.is_moving_on_ground, "Scarlett did not land on the deck")
        land = rider.get_actor_location()
        assert land.x > base.x + 123 and abs(land.z - (base.z + 238 + half_height)) < 10, land
        assert hand_error < 7, hand_delta
        assert max(map(abs, moving_hand_offsets)) < 28, moving_hand_offsets
        return {"hand_error_cm": round(hand_error, 1), "shimmy_cm": distances,
                "shimmy_hand_height_error_cm": moving_hand_offsets, "climb_gain_cm": round(land.z - mark.z, 1)}

    yield from record("grab_shimmy_climb", ledge_moves())

    def ledge_edge():
        yield from ledge_grab(airborne=True)
        player.simulate_key("D", True)
        try:
            yield from ticks(230)
            first = rider.get_actor_location()
            yield from ticks(36)
            assert (rider.get_actor_location() - first).length() < 3, "Shimmy continued past the wall"
            assert 148 < first.y - base.y <= 161 and move.is_flying(), first
        finally:
            player.simulate_key("D", False)
        yield from tap("S")
        yield from until(move.is_falling, "S did not let go")
        assert clip() == "Traversal/LedgeDrop", clip()
        yield from until(move.is_moving_on_ground, "Scarlett did not land after dropping")
        return {"edge_y_cm": round(first.y - base.y, 1), "air_grab_and_drop": True}

    yield from record("air_grab_edge_drop", ledge_edge())

    def ledge_descent():
        # Let the normal beach spawn finish before positioning the test pawn.
        yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= 1.5, "Beach spawn did not settle")
        block((-103, -285, 86), (3.6, 4, 1.72))
        top = base + unreal.Vector(0, -285, 179 + half_height)
        yield from place(top)
        assert (rider.get_actor_location() - top).length() < 18, rider.get_actor_location()
        player.simulate_key("LeftControl", True)
        try:
            yield from ticks(6)
            yield from tap("Z")
            yield from until(lambda: clip() == "Mixamo/Traversal_Transitions/Ledge_Descent",
                             f"Control-Z did not start the new descent. Active clip {clip()}")
        finally:
            player.simulate_key("LeftControl", False)
        yield from until(move.is_moving_on_ground, "Scarlett never reached the floor")
        landed = rider.get_actor_location()
        assert landed.x > base.x + 100 and abs(landed.z - (base.z + half_height)) < 12, landed
        return {"drop_cm": round(top.z - landed.z, 1)}

    yield from record("controlled_ledge_descent", ledge_descent())

    def blocked_ledge():
        yield from ledge_grab(450)
        at = rider.get_actor_location()
        yield from tap("SpaceBar")
        yield from ticks(30)
        assert clip() == "Traversal/LedgeHold" and (rider.get_actor_location() - at).length() < 5, clip()
        yield from tap("Q")
        yield from until(move.is_falling, "Q did not let go")
        yield from until(move.is_moving_on_ground, "Scarlett did not recover from the blocked climb")
        return {"kept_grip": True}

    yield from record("blocked_climb", blocked_ledge())

    def vault():
        yield from prep(y=-640)
        yield from tap("Z")
        vault = "Mixamo/Field_Movement/Vault_Over_Box" if "Mixamo/Field_Movement/Vault_Over_Box" in map(str, anim.get_rider_animation_ids()) else "Fab/Traversal/Vault"
        assert clip() == vault, clip()
        yield from until(move.is_moving_on_ground, "Vault did not finish")
        assert rider.get_actor_location().x - base.x > 175, rider.get_actor_location()
        return {"clip": vault}

    yield from record("existing_vault", vault())

    def rope_at(y):
        return spawn(unreal.ScalebornSwingRope, base + unreal.Vector(0, y, 633))

    def grab_rope(y):
        yield from prep(y=y, x=-80)
        yield from tap("Z")
        yield from until(lambda: clip() == "Traversal/RopeHang", f"No rope hang, active clip {clip()}")
        yield from ticks(14)
        assert move.is_flying(), "Rope grip did not lock the movement mode"

    def swing_jump():
        rope = rope_at(950)
        yield from grab_rope(950)
        before = rider.get_actor_location()
        error = abs((grip() - rope.get_actor_location()).length() - 430)
        assert error < 22, error
        player.simulate_key("W", True)
        try:
            yield from until(lambda: rider.get_actor_location().x - before.x > 185, "W did not pump the swing")
            rise = rider.get_actor_location().z - before.z
            assert rise > 18, rise
            yield from tap("SpaceBar")
        finally:
            player.simulate_key("W", False)
        yield from until(move.is_falling, "Space did not detach from the rope")
        velocity = rider.get_velocity()
        assert velocity.x > 380 and velocity.z > 235, velocity
        assert clip() == "Traversal/RopeJump", clip()
        yield from until(move.is_moving_on_ground, "Scarlett did not land after jumping off")
        return {"grip_error_cm": round(error, 1), "swing_rise_cm": round(rise, 1),
                "launch_cm_s": [round(velocity.x), round(velocity.z)]}

    yield from record("rope_swing_jump", swing_jump())

    def swing_back():
        yield from grab_rope(950)
        before = rider.get_actor_location().x
        player.simulate_key("S", True)
        try:
            yield from until(lambda: rider.get_actor_location().x - before < -180, "S did not pump backward")
        finally:
            player.simulate_key("S", False)
        yield from tap("Q")
        yield from until(move.is_falling, "Q did not release the rope")
        velocity = rider.get_velocity()
        assert velocity.x < -120 and clip() != "Traversal/RopeJump", (velocity, clip())
        yield from until(move.is_moving_on_ground, "Scarlett did not land after letting go")
        return {"release_x_cm_s": round(velocity.x)}

    yield from record("rope_back_and_let_go", swing_back())

    def swing_wall():
        rope_at(1560)
        block((223, 1560, 185), (1.06, 2.6, 3.7))
        yield from grab_rope(1560)
        player.simulate_key("W", True)
        try:
            yield from until(lambda: clip() != "Traversal/RopeHang", "Swing did not release on collision")
        finally:
            player.simulate_key("W", False)
        yield from until(move.is_falling, "Collision left the movement mode locked")
        assert rider.get_actor_location().x - base.x < 171, rider.get_actor_location()
        return {"collision_x_cm": round(rider.get_actor_location().x - base.x, 1)}

    yield from record("rope_collision", swing_wall())

    def beach_rope():
        assert len(practice) == 1, f"Expected one beach rope, got {len(practice)}"
        rope = practice[0]
        forward = rope.get_actor_forward_vector()
        facing = rope.get_actor_rotation().yaw
        takeoff = rope.get_actor_location() - forward * 80 - unreal.Vector(0, 0, 633 - half_height - 32)
        yield from place(takeoff, facing)
        yield from tap("Gamepad_LeftThumbstick")
        yield from until(lambda: clip() == "Traversal/RopeHang", f"Beach rope cannot be grabbed, active clip {clip()}")
        yield from tap("Gamepad_FaceButton_Right")
        yield from until(move.is_falling, "LB did not release the beach rope")
        return {"anchor": [round(n) for n in rope.get_actor_location().to_tuple()], "L3_and_LB": True}

    yield from record("pirate_beach_rope", beach_rope())


sequence = run()


def step(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        report["setup"] = {"passed": False, "error": traceback.format_exc()}
    (project / "Saved/mixamo_traversal_playtest.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    unreal.log("SCALEBORN TRAVERSAL PLAYTEST " + ("PASS" if report and all(case["passed"] for case in report.values()) else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
