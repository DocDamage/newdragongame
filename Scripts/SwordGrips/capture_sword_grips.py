import ast
import json
from pathlib import Path
from time import monotonic
import unreal

PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
OUT_DIR = PROJECT / "Saved/Review/Sword Grips"
OUT_DIR.mkdir(parents=True, exist_ok=True)

EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
LEVEL = "/Game/Maps/PirateBeach/LV_PirateBeach"


def wait_for(condition, failure, timeout=45):
    deadline = monotonic() + timeout
    while not condition():
        assert monotonic() < deadline, failure
        yield


def frames(n=10):
    for _ in range(n):
        yield


def exercise():
    assert LEVELS.load_level(LEVEL), LEVEL
    LEVELS.editor_request_begin_play()
    yield from wait_for(EDITOR.get_game_world, "PIE did not start", 160)
    world = EDITOR.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from wait_for(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    action_cls = unreal.load_class(None, "/Script/Scaleborn.ScalebornRiderActionComponent")
    actions = rider.get_component_by_class(action_cls)
    yield from wait_for(lambda: unreal.GameplayStatics.get_time_seconds(world) > 1.0, "World init")

    # Stand on test floor
    source = PROJECT / "Scripts/test_rider_animation_catalog.py"
    function, = [node for node in ast.parse(source.read_text(encoding="utf-8-sig")).body
                 if isinstance(node, ast.FunctionDef) and node.name == "platform"]
    scope = {"unreal": unreal}
    exec(compile(ast.Module(body=[function], type_ignores=[]), str(source), "exec"), scope)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    rider.set_actor_location_and_rotation(scope["platform"](world), unreal.Rotator(), False, True)
    movement.stop_movement_immediately()
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield from wait_for(movement.is_moving_on_ground, "Scarlett did not reach test floor")
    yield from frames(10)

    # Dump live skeleton hand/finger bone data
    mesh = rider.mesh
    bone_data = {}
    bones = ["hand_r", "hand_l", "lowerarm_r", "lowerarm_l"]
    for side in ("r", "l"):
        for f in ("thumb", "index", "middle", "ring", "pinky"):
            for j in (1, 2, 3):
                bones.append(f"{f}_{j:02d}_{side}")
    for b in bones:
        idx = mesh.get_bone_index(b)
        if idx >= 0:
            comp_xf = mesh.get_socket_transform(b, unreal.RelativeTransformSpace.RTS_COMPONENT)
            parent_name = str(mesh.get_parent_bone(b))
            parent_xf = mesh.get_socket_transform(parent_name, unreal.RelativeTransformSpace.RTS_COMPONENT)
            rel_xf = comp_xf.make_relative(parent_xf)
            t = comp_xf.translation
            lt = rel_xf.translation
            lq = rel_xf.rotation
            bone_data[b] = {
                "idx": idx,
                "parent": parent_name,
                "comp_pos": [round(t.x, 4), round(t.y, 4), round(t.z, 4)],
                "local_pos": [round(lt.x, 4), round(lt.y, 4), round(lt.z, 4)],
                "local_quat": [round(lq.x, 6), round(lq.y, 6), round(lq.z, 6), round(lq.w, 6)],
            }
    (OUT_DIR / "live_bones.json").write_text(json.dumps(bone_data, indent=2), encoding="utf-8")

    # Setup SceneCapture2D
    api = unreal.get_default_object(unreal.GameplayStatics)
    mode = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
    xf = unreal.Transform()
    cap_actor = api.call_method("BeginDeferredActorSpawnFromClass", args=(
        world, unreal.SceneCapture2D.static_class(), xf, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, mode))
    api.call_method("FinishSpawningActor", args=(cap_actor, xf, mode))
    cap = cap_actor.capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(world, 640, 640, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("fov_angle", 35.0)

    def snap(tag, hand_bone="hand_r"):
        yield from frames(14)
        target_bone = "middle_01_l" if hand_bone == "hand_l" else "middle_01_r"
        hand_xf = mesh.get_socket_transform(target_bone, unreal.RelativeTransformSpace.RTS_WORLD)
        hand_pos = hand_xf.translation
        fwd = rider.get_actor_forward_vector()
        right = rider.get_actor_right_vector()
        up = unreal.Vector(0, 0, 1)
        if hand_bone == "hand_l":
            offsets = [
                fwd * 24 - right * 20 - up * 4,
                -fwd * 18 - right * 22 + up * 6,
            ]
        else:
            offsets = [
                fwd * 28 - right * 14 - up * 4,
                fwd * 20 + right * 20 - up * 18,
            ]
        for idx, offset in enumerate(offsets):
            cam_pos = hand_pos + offset
            look_rot = unreal.MathLibrary.find_look_at_rotation(cam_pos, hand_pos)
            cap_actor.set_actor_location_and_rotation(cam_pos, look_rot, False, True)
            cap.capture_scene()
            unreal.RenderingLibrary.export_render_target(world, rt, str(OUT_DIR), f"{tag}_{idx}.png")

    def tap(key, shifted=False):
        if shifted:
            player.simulate_key("LeftShift", True)
            yield
        player.simulate_key(key, True)
        try:
            yield from frames(2)
        finally:
            player.simulate_key(key, False)
            if shifted:
                player.simulate_key("LeftShift", False)
        yield from frames(6)

    # 1. Longswords (SwordShield) - cycle through all 6 from unarmed
    yield from tap("RightBracket", shifted=True)
    yield from frames(15)
    for i in range(6):
        held = next((p for p in rider.get_components_by_class(unreal.StaticMeshComponent) if p.get_name() == "HeldWeapon"), None)
        mname = held.static_mesh.get_name() if held and held.static_mesh else f"unknown_{i}"
        yield from snap(f"longsword_{mname}")
        yield from tap("Four")

    # Unequip SwordShield before Greatsword
    yield from tap("RightBracket", shifted=True)
    yield from frames(50)

    # 2. Greatsword (AshenOath)
    yield from tap("Equals")
    yield from frames(15)
    yield from snap("greatsword_AshenOath")

    # Unequip Greatsword before Katana
    yield from tap("Equals")
    yield from frames(50)

    # 3. Single Katana
    yield from tap("R")
    yield from frames(40)
    yield from snap("single_katana", "hand_l")

    # 4. Dual Katana (tap R to cycle Single -> Dual)
    yield from tap("R")
    yield from frames(40)
    yield from snap("dual_katana_r", "hand_r")
    yield from snap("dual_katana_l", "hand_l")

    LEVELS.editor_request_end_play()
    unreal.log("SCALEBORN BASELINE GRIPS CAPTURED")
    unreal.SystemLibrary.quit_editor()


_gen = None
_handle = None


def _tick(_dt):
    global _gen, _handle
    try:
        next(_gen)
    except StopIteration:
        unreal.unregister_slate_post_tick_callback(_handle)
    except Exception:
        import traceback
        (OUT_DIR / "error.txt").write_text(traceback.format_exc(), encoding="utf-8")
        unreal.unregister_slate_post_tick_callback(_handle)
        unreal.SystemLibrary.quit_editor()


_gen = exercise()
_handle = unreal.register_slate_post_tick_callback(_tick)
