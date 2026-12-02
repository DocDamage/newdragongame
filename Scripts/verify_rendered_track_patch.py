"""Opt-in D3D12 proof comparing scene depth with the original collision floor."""

import json
import math
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


MAP = "/Game/Maps/PirateBeach/LV_PirateBeach"
TAG = "ScalebornRenderedTrackPatch"
CENTER = unreal.Vector(0, 0, 691.51)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
SAVED = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
assert SAVED.parent.name.startswith("ScalebornRenderedTrackPatch-")
OUT = SAVED / "PlanVerification" / "RenderedTrackPatch"
OUT.mkdir(parents=True, exist_ok=True)
REPORT = {"map": MAP, "passed": False, "captures": {}, "stage": "registered"}
SIZE = 128
RECEIPT_ID = os.environ.get("SCALEBORN_TRACK_RECEIPT", "")
assert not RECEIPT_ID or len(RECEIPT_ID) == 8 and all(character in "0123456789abcdef" for character in RECEIPT_ID)
PROOF_PATH = OUT / (f"render_depth_proof_{RECEIPT_ID}.json" if RECEIPT_ID else "render_depth_proof.json")


def persist(stage):
    REPORT["stage"] = stage
    pending = PROOF_PATH.with_suffix(".tmp")
    pending.write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    pending.replace(PROOF_PATH)


def wait_for(predicate, label, seconds):
    end = monotonic() + seconds
    while not predicate():
        assert monotonic() < end, label
        yield


def frames(count):
    for _ in range(count):
        yield


def floor(world, rider):
    hit = unreal.SystemLibrary.line_trace_single(world, CENTER + unreal.Vector(0, 0, 50), CENTER - unreal.Vector(0, 0, 30),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [rider], unreal.DrawDebugTrace.NONE, True)
    values = hit.to_tuple() if hit else None
    assert values and values[0] and values[8] and values[9] and values[10], "Original terrain trace failed"
    return values


def summarize_floor(values):
    return {"point": values[4].to_tuple(), "normal": values[7].to_tuple(),
            "physical_material": values[8].get_path_name(), "component": values[10].get_path_name()}


def native(count, active):
    path = OUT / f"mesh_{count:04d}_{active:02d}.json"
    if not path.is_file():
        return None
    try:
        return json.loads(path.read_text(encoding="utf-8-sig"))
    except json.JSONDecodeError:
        return None


def shoot(world, cap, terrain, patch, label):
    cap.clear_show_only_components()
    cap.show_only_actor_components(terrain)
    if patch:
        cap.show_only_actor_components(patch)
    target = unreal.RenderingLibrary.create_render_target2d(world, SIZE, SIZE, unreal.TextureRenderTargetFormat.RTF_RGBA32F)
    cap.set_editor_property("texture_target", target)
    cap.capture_scene()
    yield from frames(4)
    result = unreal.RenderingLibrary.read_render_target_raw(world, target, False)
    pixels = result[1] if isinstance(result, tuple) else result
    assert pixels and len(pixels) == SIZE * SIZE, f"Could not read {label} scene depth"
    values = [pixel.r for pixel in pixels]
    assert all(math.isfinite(pixel) and 0 < pixel < 1000 for pixel in values), label
    (OUT / f"depth_{label}.json").write_text(json.dumps(values), encoding="utf-8")
    REPORT["captures"][label] = {"range_cm": [min(values), max(values)], "pixels": len(values), "mode": "SceneDepth"}
    return values


def changed(before, after, threshold=.15):
    differences = [b - a for a, b in zip(before, after)]
    return {"deeper_pixels": sum(value > threshold for value in differences), "shallower_pixels": sum(value < -threshold for value in differences),
            "max_added_depth_cm": max(differences), "min_added_depth_cm": min(differences)}


def view_boundary(world, scene, label):
    cap = scene.capture_component2d
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("capture_on_movement", False)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("fov_angle", 65.0)
    target = unreal.RenderingLibrary.create_render_target2d(world, 960, 540, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", target)
    cap.capture_scene()
    yield from frames(4)
    filename = f"boundary_{label}.png"
    unreal.RenderingLibrary.export_render_target(world, target, str(OUT), filename)
    yield from wait_for(lambda: (OUT / filename).is_file(), f"No boundary view for {label}", 6)
    REPORT.setdefault("boundary_views", []).append(filename)


def run():
    assert not any(OUT.glob("mesh_*.json")), "Isolated profile already contains native mesh receipts"
    assert LEVELS.load_level(MAP)
    edit = EDITOR.get_editor_world()
    unreal.SystemLibrary.execute_console_command(edit, "scaleborn.Surface.RenderedTrackPatch 1")
    assert unreal.SystemLibrary.get_console_variable_int_value("scaleborn.Surface.RenderedTrackPatch") == 1
    persist("map_loaded_cvar_enabled")
    depth_camera = ACTORS.spawn_actor_from_class(unreal.SceneCapture2D, CENTER + unreal.Vector(0, 0, 220), unreal.Rotator(pitch=-90))
    eye = CENTER + unreal.Vector(-118, -158, 48)
    seam_camera = ACTORS.spawn_actor_from_class(unreal.SceneCapture2D, eye, unreal.MathLibrary.find_look_at_rotation(eye, CENTER))
    depth_camera.tags = ["ScalebornTrackProofDepth"]
    seam_camera.tags = ["ScalebornTrackProofSeam"]
    for capture in (depth_camera.capture_component2d, seam_camera.capture_component2d):
        capture.set_editor_property("capture_every_frame", False)
        capture.set_editor_property("capture_on_movement", False)
    LEVELS.editor_request_begin_play()
    yield from wait_for(EDITOR.get_game_world, "PIE never started", 120)
    world = EDITOR.get_game_world()

    def ready_rider():
        controller = unreal.GameplayStatics.get_player_controller(world, 0)
        return controller and controller.get_controlled_pawn()

    yield from wait_for(ready_rider, "No rider", 35)
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    move = rider.get_component_by_class(unreal.CharacterMovementComponent)
    assert move
    REPORT["pie_world"] = world.get_path_name()
    REPORT["pre_settle"] = {"world_s": unreal.GameplayStatics.get_time_seconds(world),
        "position_cm": rider.get_actor_location().to_tuple(), "grounded": move.is_moving_on_ground()}
    persist("waiting_for_normal_coast_start")
    start = REPORT["pre_settle"]["world_s"]
    yield from wait_for(lambda: unreal.GameplayStatics.get_time_seconds(world) - start > 1.5
        and move.is_moving_on_ground(), "Normal coast start did not settle on a walkable floor", 45)
    REPORT["natural_start"] = {"world_s": unreal.GameplayStatics.get_time_seconds(world),
        "position_cm": rider.get_actor_location().to_tuple()}
    slides = [component for component in rider.get_components_by_class(unreal.ActorComponent)
              if "ScalebornSandSlide" in component.get_class().get_name()]
    REPORT["native_components"] = [{"name": component.get_path_name(),
        "tick_enabled": component.is_component_tick_enabled()} for component in slides]
    yaw = unreal.Rotator(yaw=90)
    half = rider.capsule_component.get_scaled_capsule_half_height()
    movement_floor = CENTER + unreal.Vector(0, 0, half + 2.2)
    move.stop_movement_immediately()
    assert rider.teleport(movement_floor, yaw)
    pc.set_control_rotation(yaw)

    def at_marker():
        point = rider.get_actor_location()
        return math.hypot(point.x - CENTER.x, point.y - CENTER.y) < 5 and move.is_moving_on_ground()

    yield from wait_for(at_marker, "Rider did not ground at the dry control coordinates", 15)
    baseline_hit = floor(world, rider)
    REPORT["floor_before"] = summarize_floor(baseline_hit)
    assert baseline_hit[8].get_name() == "PhyMat_Sand"
    REPORT["while_waiting"] = []
    last_recorded = float("-inf")
    persist("waiting_for_surveyed_patch")

    def patch_ready():
        nonlocal last_recorded
        now = unreal.GameplayStatics.get_time_seconds(world)
        patches = unreal.GameplayStatics.get_all_actors_with_tag(world, TAG)
        receipt = native(0, 0)
        marker_grounded = at_marker()
        possession_unchanged = pc.get_controlled_pawn() == rider
        if now - last_recorded >= .25 or patches and receipt:
            REPORT["while_waiting"].append({"world_s": now, "position_cm": rider.get_actor_location().to_tuple(),
                "grounded_at_marker": marker_grounded, "possession_unchanged": possession_unchanged,
                "cvar": unreal.SystemLibrary.get_console_variable_int_value("scaleborn.Surface.RenderedTrackPatch"),
                "patch_actors": [patch.get_path_name() for patch in patches], "native_evidence": bool(receipt)})
            if len(REPORT["while_waiting"]) % 4 == 1:
                persist("waiting_for_surveyed_patch")
            last_recorded = now
        assert marker_grounded and possession_unchanged, "The rider left the grounded dry marker before the patch finished"
        return bool(patches and receipt)

    yield from wait_for(patch_ready, "The native survey did not produce both a draw actor and diagnostic JSON", 40)
    resting = native(0, 0)
    patches = unreal.GameplayStatics.get_all_actors_with_tag(world, TAG)
    assert len(patches) == 1 and resting["draw_render_state_created"] and resting["draw_has_no_collision"]
    assert resting["validated_vertices"] == 6561 and resting["mesh_triangles"] == 12800
    persist("survey_and_render_state_created")
    patch = patches[0]
    terrain = baseline_hit[9]
    camera, = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornTrackProofDepth")
    seam, = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornTrackProofSeam")
    cap = camera.capture_component2d
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("capture_on_movement", False)
    cap.set_editor_property("projection_type", unreal.CameraProjectionMode.ORTHOGRAPHIC)
    cap.set_editor_property("auto_calculate_ortho_planes", False)
    cap.set_editor_property("update_ortho_planes", False)
    cap.set_editor_property("ortho_width", 200.0)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_SCENE_DEPTH)
    cap.set_editor_property("primitive_render_mode", unreal.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
    original = yield from shoot(world, cap, terrain, None, "terrain_only")
    base = yield from shoot(world, cap, terrain, patch, "resting_cap")
    duplicate = yield from shoot(world, cap, terrain, patch, "resting_cap_control")
    REPORT["separate_draw"] = changed(base, original)
    REPORT["duplicate_control"] = changed(base, duplicate, .02)
    persist("terrain_and_resting_depth_readback")
    assert REPORT["separate_draw"]["deeper_pixels"] > SIZE * SIZE * .8
    assert REPORT["separate_draw"]["min_added_depth_cm"] > .15
    assert REPORT["duplicate_control"]["deeper_pixels"] == REPORT["duplicate_control"]["shallower_pixels"] == 0
    yield from view_boundary(world, seam, "resting_cap")
    contacts, samples = [], [base]
    footstep = rider.get_component_by_class(unreal.FSLFootstepComponent)
    assert footstep and len(rider.get_components_by_class(unreal.FSLFootstepComponent)) == 1
    delegate = footstep.on_footstep

    def observe(event):
        contacts.append(str(event.get_editor_property("foot")))

    delegate.add_callable_unique(observe)
    try:
        for count, role in enumerate((unreal.FSLFoot.LEFT, unreal.FSLFoot.RIGHT), 1):
            footstep.trigger_action(unreal.FSLAction.WALK, role, 1.0)
            yield from wait_for(lambda: native(count, count), f"The real foot event did not reach geometry {count}", 5)
            current = native(count, count)
            assert current["original_floor_hit"] and current["max_measured_depth_cm"] > .5 and current["min_conservative_clearance_cm"] >= .24
            samples.append((yield from shoot(world, cap, terrain, patch, f"after_foot_{count}")))
    finally:
        delegate.remove_callable(observe)
    REPORT["actual_foot_contacts"] = contacts
    assert len(contacts) == 2 and "LEFT" in contacts[0] and "RIGHT" in contacts[1]
    REPORT["left_change"] = changed(samples[0], samples[1])
    REPORT["right_change"] = changed(samples[1], samples[2])
    REPORT["progressive_change"] = changed(samples[0], samples[2])
    persist("two_native_feet_depth_readback")
    assert REPORT["left_change"]["deeper_pixels"] > 10 and REPORT["right_change"]["deeper_pixels"] > 10
    assert REPORT["left_change"]["shallower_pixels"] == REPORT["right_change"]["shallower_pixels"] == 0
    assert REPORT["progressive_change"]["deeper_pixels"] < SIZE * SIZE * .05
    yield from view_boundary(world, seam, "both_feet")
    after = summarize_floor(floor(world, rider))
    REPORT["floor_after"] = after
    assert after == REPORT["floor_before"] and move.is_moving_on_ground()
    planted = native(2, 2)["active_contacts"]
    assert [entry["role"] for entry in planted] == ["left", "right"]
    latest_contact = max(entry["world_time_s"] for entry in planted)
    last_lifecycle_sample = float("-inf")
    REPORT["lifecycle"] = {"contacts": planted, "age_samples_s": []}

    def contact_age():
        nonlocal last_lifecycle_sample
        now = unreal.GameplayStatics.get_time_seconds(world) - latest_contact
        if now - last_lifecycle_sample >= 1.0:
            REPORT["lifecycle"]["age_samples_s"].append(now)
            last_lifecycle_sample = now
            persist(REPORT["stage"])
        return now

    persist("waiting_for_partial_fade")
    yield from wait_for(lambda: contact_age() >= 22.5, "Game clock did not reach the fade sample", 120)
    REPORT["lifecycle"]["fade_capture_age_s"] = contact_age()
    assert REPORT["lifecycle"]["fade_capture_age_s"] < 25
    faded = yield from shoot(world, cap, terrain, patch, "partial_fade")
    REPORT["lifecycle"]["remaining_depth"] = changed(base, faded)
    REPORT["lifecycle"]["depth_returned"] = changed(faded, samples[2])
    for comparison in ("remaining_depth", "depth_returned"):
        change = REPORT["lifecycle"][comparison]
        assert change["deeper_pixels"] > 10 and change["shallower_pixels"] == 0

    persist("waiting_for_contact_expiry")

    def expired():
        elapsed = contact_age()
        receipt = native(2, 0)
        assert receipt or elapsed < 30, "Geometry still held both footprints after 30 game seconds"
        return receipt

    yield from wait_for(expired, "Game clock did not reach contact expiration", 120)
    REPORT["lifecycle"]["expiry_capture_age_s"] = contact_age()
    assert REPORT["lifecycle"]["expiry_capture_age_s"] >= 28
    reset = yield from shoot(world, cap, terrain, patch, "expired_baseline")
    REPORT["expiry_residual"] = changed(base, reset, .02)
    assert REPORT["expiry_residual"]["deeper_pixels"] == REPORT["expiry_residual"]["shallower_pixels"] == 0
    REPORT["floor_after_expiry"] = summarize_floor(floor(world, rider))
    assert REPORT["floor_after_expiry"] == REPORT["floor_before"] and move.is_moving_on_ground()
    REPORT["passed"] = True


def tick(_):
    try:
        next(SEQUENCE)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
    persist("passed" if REPORT["passed"] else REPORT["stage"])
    unreal.unregister_slate_post_tick_callback(HANDLE)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


SEQUENCE = run()
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
HANDLE = unreal.register_slate_post_tick_callback(tick)
