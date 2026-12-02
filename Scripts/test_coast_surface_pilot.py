"""Probe the classified live terrain and play a real downhill slide in PIE."""

from array import array
from collections import Counter
import json
from math import acos, atan2, degrees
import os
from pathlib import Path
import sys
from time import monotonic
import traceback
from uuid import uuid4
import wave

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "Scripts"))
from coast_surface_geometry import SURFACES, partition, volcanic_approach

STAGE = Path(os.environ.get("SCALEBORN_COAST_DIR", str(PROJECT / "Saved/ReferenceCoast")))
MODE = os.environ.get("SCALEBORN_SURFACE_SLIDE_REGION", "PirateBeach")
CAPTURE = os.environ.get("SCALEBORN_CAPTURE_SURFACE_PILOT") == "1"
CAPTURE_SPRAY_MASK = os.environ.get("SCALEBORN_CAPTURE_SLIDE_MASK") == "1"
VERIFY_CONTACT_MARKS = os.environ.get("SCALEBORN_VERIFY_CONTACT_MARKS") == "1"
CONTACT_MARKS_STAGE = os.environ.get("SCALEBORN_CONTACT_MARKS_STAGE", "all")
VERIFY_SHORE_FOOTSTEPS = (VERIFY_CONTACT_MARKS and CONTACT_MARKS_STAGE in ("all", "shore")
                          or os.environ.get("SCALEBORN_VERIFY_SHORE_FOOTSTEPS") == "1")
CAPTURE_EXPOSURE = float(os.environ.get("SCALEBORN_SURFACE_EXPOSURE_EV", "0"))
CAPTURE_SIZE = (1280, 720)
CAPTURE_FOV = 70.0
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
MAP = "/Game/Maps/PirateBeach/LV_PirateBeach"
SAND = {"PirateBeach": "DrySand", "VolcanoLand": os.environ.get("SCALEBORN_VOLCANIC_SLIDE_SURFACE", "Ash"),
        "PostApocalypticDesert": "DrySand"}
SLIDE_REGIONS = tuple(SAND) if MODE == "all" else () if MODE == "none" else (MODE,)
EXPECTED_PHYSICAL = {
    "DrySand": "PhyMat_Sand", "WetSand": "PM_SB_WetSand", "Grass": "PM_SB_Grass",
    "Ash": "PM_SB_Ash", "Stone": "PM_SB_Stone", "Gravel": "PM_SB_Gravel",
    "VolcanicSand": "PM_SB_VolcanicSand", "BurntSoil": "PM_SB_BurntSoil",
}
EXPECTED_FOOTSTEP = {
    "DrySand": "SAND", "WetSand": "MUD", "Grass": "GRASS", "Ash": "DIRT", "Stone": "STONE", "Gravel": "GRAVEL",
    "VolcanicSand": "SAND", "BurntSoil": "DIRT",
}
REPORT_SUFFIX = "_shore_footsteps" if VERIFY_SHORE_FOOTSTEPS else ""
if VERIFY_CONTACT_MARKS:
    assert CONTACT_MARKS_STAGE in ("all", "shore", "pair", "volcano", "lifecycle"), CONTACT_MARKS_STAGE
    REPORT_SUFFIX = "_contact_marks" if CONTACT_MARKS_STAGE == "all" else f"_contact_marks_{CONTACT_MARKS_STAGE}"
REPORT_PATH = PROJECT / f"Saved/PlanVerification/surface_pilot_{'render' if CAPTURE else 'play'}_{MODE}{REPORT_SUFFIX}.json"
CAPTURE_PATH = PROJECT / "Saved/PlanVerification" / ("SurfacePilotContactMarks" if VERIFY_CONTACT_MARKS else "SurfacePilotViews")
REPORT = {"map": MAP, "slides": MODE, "probes": {}, "boundaries": {}, "engine": unreal.SystemLibrary.get_engine_version()}


def until(condition, error, seconds):
    deadline = monotonic() + seconds
    while not condition():
        if monotonic() >= deadline:
            raise RuntimeError(error)
        yield


def wait(seconds):
    deadline = monotonic() + seconds
    while monotonic() < deadline:
        yield


def slope(normal):
    return degrees(acos(max(-1.0, min(1.0, normal.z))))


def sampled_faces(data, surface):
    wanted = data["surfaces"].index(surface)
    points = []
    for indices, slot in zip(data["triangles"], data["slots"]):
        if slot != wanted:
            continue
        a, b, c = (unreal.Vector(*data["vertices"][index]) for index in indices)
        center = (a + b + c) / 3.0
        normal = (b - a).cross(c - a)
        if normal.z < 0.0:
            normal = normal * -1.0
        area = normal.length()
        if area > 300.0:
            points.append((center, slope(normal / area), area))
    return points


def trace(world, point, ignored, complex_trace=True):
    return unreal.SystemLibrary.line_trace_single(
        world, point + unreal.Vector(0, 0, 145), point - unreal.Vector(0, 0, 1500),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, complex_trace, ignored, unreal.DrawDebugTrace.NONE, True)


def verify_mesh(hit, island, surface):
    if not hit:
        return None
    result = hit.to_tuple()
    physical, actor, component = result[8:11]
    if not result[0] or not actor or not actor.actor_has_tag("ScalebornReferenceTerrain"):
        return None
    if not physical or physical.get_name() != EXPECTED_PHYSICAL[surface]:
        return None
    mesh = component.static_mesh.get_path_name()
    if f"ReferenceCoast/SurfacePilot/SM_{island}" not in mesh:
        return None
    return {"surface": surface, "physical": physical.get_path_name(), "mesh": mesh,
            "point": result[4], "normal": result[7]}


def hit_details(hit):
    if not hit:
        return {"blocked": False}
    result = hit.to_tuple()
    physical, actor, component = result[8:11]
    mesh = component.static_mesh if isinstance(component, unreal.StaticMeshComponent) else None
    return {
        "blocked": result[0],
        "at": result[4].to_tuple(),
        "physical_material": physical.get_path_name() if physical else None,
        "actor": actor.get_path_name() if actor else None,
        "tags": list(map(str, actor.tags)) if actor else [],
        "mesh": mesh.get_path_name() if mesh else None,
        "face": result[15],
    }


def describe(hit):
    return {**hit, "point": hit["point"].to_tuple(), "normal": hit["normal"].to_tuple()}


def check_boundaries(world, island, data, ignored):
    shared = {}
    candidates = {}
    vertices = data["vertices"]
    surfaces = data["surfaces"]
    for face, slot in zip(data["triangles"], data["slots"]):
        for a, b, k in ((face[0], face[1], face[2]), (face[1], face[2], face[0]), (face[2], face[0], face[1])):
            edge = (min(a, b), max(a, b))
            previous = shared.pop(edge, None)
            if previous is None:
                shared[edge] = (slot, k)
                continue
            previous_slot, opposite = previous
            if previous_slot != slot:
                transition = tuple(sorted((slot, previous_slot)))
                n = unreal.Vector(*vertices[a])
                m = unreal.Vector(*vertices[b])
                length = (m - n).length()
                candidates.setdefault(transition, []).append((length, n, m, slot, k, previous_slot, opposite))
    result = {}
    for transition, edges in candidates.items():
        key = "/".join(surfaces[side] for side in transition)
        result[key] = None
        for _, a, b, slot, k, other_slot, opposite in sorted(edges, key=lambda edge: -edge[0])[:30]:
            midpoint = (a + b) * .5
            pair = []
            for section, vertex in ((slot, k), (other_slot, opposite)):
                point = midpoint * .87 + unreal.Vector(*vertices[vertex]) * .13
                hit = verify_mesh(trace(world, point, ignored), island, surfaces[section])
                if not hit:
                    break
                pair.append(describe(hit))
            if len(pair) == 2:
                result[key] = pair
                break
    return result


def locate_slope(world, island, surface, candidates, ignored):
    candidates = sorted(((point, angle) for point, angle, _ in candidates if 20.0 <= angle <= 39.0),
                        key=lambda entry: abs(entry[1] - 29.0))
    for point, _ in candidates[:300]:
        top = verify_mesh(trace(world, point, ignored), island, surface)
        if not top:
            continue
        origin = top["point"]
        normal = top["normal"]
        direction = unreal.Vector(normal.x, normal.y, 0).normal()
        previous = origin.z
        for i in range(1, 9):
            here = origin + direction * (135.0 * i) - unreal.Vector(0, 0, (origin.z - previous))
            ground = verify_mesh(trace(world, here, ignored), island, surface)
            if not ground or ground["point"].z > previous - 25:
                break
            previous = ground["point"].z
        else:
            return top, direction


def prepare_capture(world, pc):
    CAPTURE_PATH.mkdir(parents=True, exist_ok=True)
    camera, = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornSurfaceReview")
    capture = camera.capture_component2d
    image = unreal.RenderingLibrary.create_render_target2d(world, *CAPTURE_SIZE, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    capture.set_editor_property("texture_target", image)
    capture.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    capture.set_editor_property("capture_every_frame", False)
    capture.set_editor_property("capture_on_movement", False)
    capture.set_editor_property("always_persist_rendering_state", True)
    capture.set_editor_property("fov_angle", CAPTURE_FOV)
    settings = capture.get_editor_property("post_process_settings")
    settings.set_editor_property("override_auto_exposure_method", True)
    settings.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", CAPTURE_EXPOSURE)
    settings.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
    settings.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
    capture.set_editor_property("post_process_settings", settings)
    capture.set_editor_property("post_process_blend_weight", 1.0)
    REPORT["render_settings"] = {
        "capture_size_px": CAPTURE_SIZE,
        "viewport_size_px": pc.get_viewport_size(),
        "exposure_ev": CAPTURE_EXPOSURE,
        "exposure_mode": "Manual",
        "physical_camera_exposure": False,
        "cvars": {key: unreal.SystemLibrary.get_console_variable_string_value(key) for key in (
            "r.ScreenPercentage", "r.DynamicRes.OperationMode", "r.TextureStreaming", "r.Streaming.PoolSize",
            "sg.ViewDistanceQuality", "sg.ShadowQuality", "sg.TextureQuality",
            "sg.GlobalIlluminationQuality", "scaleborn.World.RegionColorGrading",
        )},
    }
    REPORT["comparison_cameras"] = {}


def capture_surface_view(world, filename, eye, aim_at, **description):
    camera, = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornSurfaceReview")
    capture = camera.capture_component2d
    rotation = unreal.MathLibrary.find_look_at_rotation(eye, aim_at)
    camera.set_actor_location_and_rotation(eye, rotation, False, True)
    capture.set_editor_property("camera_cut_this_frame", True)
    capture.capture_scene()
    yield
    yield
    image = capture.get_editor_property("texture_target")
    unreal.RenderingLibrary.export_render_target(world, image, str(CAPTURE_PATH), filename)
    assert (CAPTURE_PATH / filename).is_file(), f"Missing rendered view {filename}"
    REPORT["comparison_cameras"][filename] = {
        "eye_cm": eye.to_tuple(), "look_at_cm": aim_at.to_tuple(), "fov_deg": CAPTURE_FOV,
        "world_time_s": unreal.GameplayStatics.get_time_seconds(world), **description,
    }


def capture_surface_pair(world, terrain, original, views, dressing=()):
    pilot = terrain.static_mesh
    assert pilot and original and pilot != original, "The comparison requires the installed pilot and original meshes"
    mobility = terrain.get_editor_property("mobility")

    def select_mesh(asset):
        if terrain.static_mesh == asset:
            return
        # PIE only permits mesh swaps on a registered component while it is movable.
        terrain.set_mobility(unreal.ComponentMobility.MOVABLE)
        try:
            assert terrain.set_static_mesh(asset), f"The terrain swap failed for {asset.get_path_name()}"
        finally:
            terrain.set_mobility(mobility)

    initial_visibility = [actor.get_editor_property("hidden") for actor in dressing]
    was_paused = unreal.GameplayStatics.is_game_paused(world)
    assert was_paused or unreal.GameplayStatics.set_game_paused(world, True), "Could not hold scene time for the comparison"
    try:
        for mode, asset in (("original", original), ("pilot", pilot)):
            select_mesh(asset)
            for actor, hidden in zip(dressing, initial_visibility):
                actor.set_actor_hidden_in_game(mode == "original" or hidden)
            yield from wait(.6)
            for label, eye, target in views:
                yield from capture_surface_view(world, f"{label}_{mode}.png", eye, target,
                                                terrain=terrain.static_mesh.get_path_name(), dressing_actor_count=len(dressing),
                                                pilot_dressing_hidden=bool(dressing) and mode == "original")
    finally:
        select_mesh(pilot)
        for actor, hidden in zip(dressing, initial_visibility):
            actor.set_actor_hidden_in_game(hidden)
        if not was_paused:
            unreal.GameplayStatics.set_game_paused(world, False)


def surface_boundary_view(world, island, edge, first_surface, ignored, back, above):
    a, b = REPORT["boundaries"][island][edge]
    if a["surface"] != first_surface:
        a, b = b, a
    first, second = unreal.Vector(*a["point"]), unreal.Vector(*b["point"])
    across = unreal.Vector(second.x - first.x, second.y - first.y, 0).normal()
    target = (first + second) * .5
    eye = target - across * back + unreal.Vector(0, 0, above)
    ground = trace(world, eye, ignored)
    if ground and ground.to_tuple()[0]:
        eye.z = max(eye.z, ground.to_tuple()[4].z + above)
    return eye, target


def capture_beach_comparison(world, ignored):
    island = "PirateBeach"
    shoreline = "WetSand/DrySand"
    point = unreal.Vector(*REPORT["boundaries"][island][shoreline][0]["point"])
    terrain = trace(world, point, ignored).to_tuple()[10]
    original = unreal.load_asset("/Game/Scaleborn/World/ReferenceCoast/SM_PirateBeach")
    views = [(label, *surface_boundary_view(world, island, shoreline, "DrySand", ignored, back, above))
             for label, back, above in (("boot", 155, 70), ("walk", 420, 170),
                                        ("mounted_height", 710, 410), ("flight", 1200, 2780))]
    views.append(("dune_grass_transition", *surface_boundary_view(
        world, island, "DrySand/Grass", "DrySand", ignored, 250, 150)))
    yield from capture_surface_pair(world, terrain, original, views)


def survey_volcanic_approach(world, rider, move, ignored, route):
    """Measure route clearance in the streamed level before placing gravel or dressing."""
    staging = unreal.Vector(route["end_x"], route["center_y"], route["survey_z"] + 3000)
    regions = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    assert regions, "Region streaming actor is missing"
    move.stop_movement_immediately()
    move.set_movement_mode(unreal.MovementMode.MOVE_NONE)
    rider.set_actor_location(staging, False, True)
    yield from until(lambda: regions[0].is_region_visible("VolcanoLand"), "Volcanic approach did not stream", 220)
    yield from wait(2.0)
    measurements = []
    for x in range(round(route["start_x"] + 32), round(route["end_x"] - 31), 125):
        cross_section = []
        for lateral in (-.85, 0, .85):
            point = unreal.Vector(x, route["center_y"] + lateral * route["half_width"], route["survey_z"] + 350)
            hit = trace(world, point, ignored)
            if not hit or not hit.to_tuple()[0]:
                cross_section.append(None)
                continue
            value = hit.to_tuple()
            ground, component = value[9:11]
            cross_section.append({
                "xyz_cm": value[4].to_tuple(),
                "grade_deg": round(slope(value[7]), 2),
                "physical_material": value[8].get_name() if value[8] else None,
                "floor_actor": ground.get_path_name() if ground else None,
                "floor_component": component.get_path_name() if component else None,
                "is_reference_terrain": bool(ground and ground.actor_has_tag("ScalebornReferenceTerrain")),
            })
        measurements.append(cross_section)
    REPORT["volcanic_approach"] = {
        "terrain_only": all(value and value["is_reference_terrain"] for row in measurements for value in row),
        "width_cm": route["half_width"] * 2,
        "range_x_cm": [route["start_x"], route["end_x"]],
        "measurements": measurements,
    }


def walk_volcanic_approach(world, pc, rider, move, ignored, route, footsteps, expected_decals):
    note = {"samples": [], "contacts": []}
    REPORT["volcanic_gravel_walk"] = note
    start_x = route["end_x"] - 90
    stop_x = route["start_x"] + 90
    at = unreal.Vector(start_x, route["center_y"], route["survey_z"])
    start = verify_mesh(trace(world, at, ignored), "VolcanoLand", "Gravel")
    assert start, "The surveyed approach endpoint did not return gravel collision"
    dressed = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornVolcanicDressing")
    note["dressed_actors"] = [actor.get_path_name() for actor in dressed]
    assert dressed, "No volcanic approach dressing loaded with the streamed level"
    decals = unreal.GameplayStatics.get_all_actors_with_tag(world, "BurntGrassDecal")
    note["burnt_grass_decals"] = [actor.get_path_name() for actor in decals]
    if expected_decals:
        assert decals, "No Burnt Grass atlas decals loaded with the streamed woodland"
    slide = rider.get_component_by_class(unreal.ScalebornSandSlideComponent)
    half_height = rider.capsule_component.get_scaled_capsule_half_height()
    rider.set_actor_location_and_rotation(start["point"] + unreal.Vector(0, 0, half_height + 14),
                                          unreal.Rotator(yaw=180), False, True)
    move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield from until(move.is_moving_on_ground, "The rider did not land on the gravel route", 10)
    deadline = monotonic() + 18.0
    sampled = 0.0
    contact_time = unreal.GameplayStatics.get_time_seconds(world)
    while monotonic() < deadline:
        current = rider.get_actor_location()
        if monotonic() >= sampled:
            sampled = monotonic() + 0.15
            floor = verify_mesh(trace(world, current - unreal.Vector(0, 0, half_height), ignored), "VolcanoLand", "Gravel")
            note["samples"].append({"at": current.to_tuple(), "on_gravel": bool(floor and move.is_moving_on_ground()),
                                    "sliding": bool(slide and slide.is_sliding())})
        if footsteps:
            step = footsteps.get_last_step()
            if step.get_editor_property("time") > contact_time:
                contact_time = step.get_editor_property("time")
                note["contacts"].append(str(step.get_editor_property("surface")))
        if current.x <= stop_x:
            break
        pc.set_control_rotation(unreal.Rotator(yaw=180))
        direction = unreal.Vector(-1, max(-.3, min(.3, (route["center_y"] - current.y) / 150.0)), 0)
        rider.add_movement_input(direction, .67, False)
        yield
    final = rider.get_actor_location()
    note["distance_cm"] = start_x - final.x
    note["passed"] = final.x <= stop_x and all(sample["on_gravel"] and not sample["sliding"] for sample in note["samples"])
    assert note["passed"], "The rider did not continuously traverse the gravel approach"
    if footsteps:
        assert any(".GRAVEL:" in event for event in note["contacts"]), "The walk emitted no gravel foot contact"


def start_shore_audio(world, report):
    if os.environ.get("SCALEBORN_CAPTURE_SHORE_AUDIO") != "1":
        return None
    audio = report["audio_bounce"] = {"source": "Game master mix during both shore crossings", "recorded": False}
    try:
        mixer = unreal.AudioMixerLibrary
        stop = getattr(mixer, "stop_recording_output", None) or mixer.finish_recording_output
        wave_format = unreal.AudioRecordingExportType.WAV_FILE
        name = f"ScalebornShoreFootsteps-{uuid4().hex[:8]}"
        saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
        audio["path"] = str(saved / "BouncedWavFiles" / (name + ".wav"))
        mixer.start_recording_output(world, 18.0, None)
        return stop, wave_format, name
    except Exception as error:
        audio["error"] = str(error)
        return None


def finish_shore_audio(world, report, recording):
    if not recording:
        return
    audio = report["audio_bounce"]
    try:
        yield from wait(.4)
        stop, wave_format, name = recording
        stop(world, wave_format, name, "", None)
        path = Path(audio["path"])
        yield from until(lambda: path.is_file() and path.stat().st_size > 44, "The master mix WAV did not appear", 10)
        yield from wait(.3)
        with wave.open(str(path), "rb") as output:
            assert output.getsampwidth() == 2 and output.getnframes() > 0, "Expected a nonempty 16-bit PCM WAV"
            pcm = array("h", output.readframes(output.getnframes()))
            assert len(pcm) == output.getnchannels() * output.getnframes(), "The master mix WAV is incomplete"
            peak = max(map(abs, pcm))
            nonzero = sum(sample != 0 for sample in pcm)
            audio.update(channels=output.getnchannels(), bits=16, sample_rate_hz=output.getframerate(),
                         length_s=output.getnframes() / output.getframerate(), peak_pcm=peak, nonzero_samples=nonzero)
            assert peak > 0, "The master mix was silent"
        audio["recorded"] = True
    except Exception as error:
        audio["error"] = str(error)


def describe_footstep(event):
    action = str(event.get_editor_property("action"))
    foot = str(event.get_editor_property("foot"))
    physical = event.get_editor_property("physical_material")
    sound = event.get_editor_property("sound")
    return {"time": event.get_editor_property("time"),
            "position_cm": event.get_editor_property("location").to_tuple(),
            "normal": event.get_editor_property("normal").to_tuple(), "foot": foot.split(".", 1)[-1].split(":", 1)[0],
            "surface": str(event.get_editor_property("surface")), "action": action,
            "action_name": action.split(".", 1)[-1].split(":", 1)[0],
            "physical": physical.get_path_name() if physical else None,
            "sound": sound.get_path_name() if sound else None}


def verify_paired_footsteps(world, rider, move, ignored, footsteps, marks, volcanic_marker=None):
    assert footsteps and len(rider.get_components_by_class(footsteps.get_class())) == 1
    half_height = rider.capsule_component.get_scaled_capsule_half_height()
    space_below_capsule = unreal.Vector(0, 0, half_height)
    island, surface = ("VolcanoLand", "Ash") if volcanic_marker is not None else ("PirateBeach", "DrySand")
    marker_report = marks.report["paired_marker"] = {"floor": None, "grounded": False}

    def marker_floor(at):
        trace_hit = trace(world, at, ignored)
        return verify_mesh(trace_hit, island, surface), trace_hit

    def grounded_at_marker():
        feet = rider.get_actor_location() - space_below_capsule
        floor, hit = marker_floor(feet)
        movement_floor = move.get_editor_property("current_floor").get_editor_property("hit_result").to_tuple()
        matches = bool(floor and movement_floor[10] and movement_floor[10] == hit.to_tuple()[10])
        floor_gap = feet.z - floor["point"].z if floor else None
        grounded = bool(move.is_moving_on_ground() and matches and abs(floor_gap) <= 6)
        marker_report.update(grounded=grounded, matching_floor_component=matches, floor=describe(floor) if floor else None,
                             capsule_floor_gap_cm=floor_gap, rider_cm=rider.get_actor_location().to_tuple(),
                             movement_mode=str(move.get_editor_property("movement_mode")))
        return grounded

    move.stop_movement_immediately()
    if volcanic_marker is not None or not grounded_at_marker():
        if volcanic_marker is None:
            dry, wet = (unreal.Vector(*entry["point"]) for entry in REPORT["boundaries"]["PirateBeach"]["WetSand/DrySand"])
            dry_direction = unreal.Vector(dry.x - wet.x, dry.y - wet.y, 0).normal()
            target = dry + dry_direction * 320
        else:
            target = volcanic_marker
        surveyed, _ = marker_floor(target)
        assert surveyed, f"The surveyed paired marker did not return {surface}"
        # Set the capsule within normal floor distance and allow Teleport to refresh its movement floor.
        assert rider.teleport(surveyed["point"] + space_below_capsule + unreal.Vector(0, 0, 2.2), unreal.Rotator(yaw=90))
        yield from until(grounded_at_marker, f"The native paired marker did not settle on {surface}", 12)
    if volcanic_marker is not None:
        regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
        yield from until(lambda: regions.is_region_visible(island), "VolcanoLand did not become visible at the ash marker", 220)
    yield from wait(.35)
    assert grounded_at_marker(), marker_report
    if volcanic_marker is not None:
        marker_report["regional_status"] = regions.get_streaming_status(island)
        assert regions.is_region_visible(island), marker_report
    before = marks.snapshot()
    contacts = []

    def pair_event(event):
        contacts.append(describe_footstep(event))

    delegate = footsteps.on_footstep
    delegate.add_callable_unique(pair_event)
    try:
        footsteps.trigger_action(unreal.FSLAction.WALK, unreal.FSLFoot.LEFT, 1.0)
        footsteps.trigger_action(unreal.FSLAction.WALK, unreal.FSLFoot.RIGHT, 1.0)
    finally:
        delegate.remove_callable(pair_event)
    yield
    yield
    marks.feet(before, contacts, "same_tick_pair", require_wet_control=False, material_name=EXPECTED_PHYSICAL[surface])
    match = marks.report["footprints"]["same_tick_pair"]
    roles = [event["foot"] for event in contacts]
    times = {event["time"] for event in contacts}
    match.update(native_roles=roles, native_timestamps=sorted(times),
                 passed=match["passed"] and roles == ["LEFT", "RIGHT"] and len(times) == 1)
    if CAPTURE and match["new_marks"]:
        point = unreal.Vector(*next(iter(match["new_marks"].values()))["point_cm"])
        image = "ash_foot_contacts.png" if volcanic_marker is not None else "dry_foot_contacts.png"
        yield from capture_surface_view(world, image, point + unreal.Vector(-80, -135, 105),
                                        point, mark_paths=list(match["new_marks"]))
        marks.report["footprint_render"] = image


def verify_volcanic_mark_lifecycle(world, rider, move, ignored, footsteps, marks):
    # The live safe-ground run validated this ash point with the encounter active.
    safe_ash = unreal.Vector(240785.929, 315792.903, 2980.552)
    yield from verify_paired_footsteps(world, rider, move, ignored, footsteps, marks, safe_ash)
    write_report("volcanic_pair")
    pair = marks.report["footprints"]["same_tick_pair"]
    assert pair["passed"], "The safe ash point did not produce both contact marks"
    paths = set(pair["new_marks"])
    regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    yield from marks.stream_leave(paths, regions, rider, move, until)
    stream = marks.report["stream_leave"]
    assert stream["transition_observed"] and set(stream["live_before"]) == paths and stream["elapsed_s"] < 18, stream
    stream["immediate_cleanup"] = stream["passed"]
    stream["retained_after_unload"] = set(stream["remaining"]) == paths
    stream["passed"] = stream["retained_after_unload"]
    write_report("volcanic_unloaded")
    yield from marks.age(until, started=pair["native_timestamps"][0])
    marks.report["passed"] = stream["passed"] and marks.report["expiry"]["passed"]
    assert marks.report["passed"], "The persistent coast mark lifetime differed from its time-only policy"


def verify_shore_footsteps(world, pc, rider, move, ignored, footsteps, shore_z, marks=None):
    assert footsteps and footsteps.get_sound_set(), "FootstepKit must have an active sound set"
    step_components = rider.get_components_by_class(footsteps.get_class())
    assert len(step_components) == 1 and step_components[0] == footsteps, "Expected one existing rider footstep owner"
    play_sounds = footsteps.get_editor_property("play_sounds")
    assert play_sounds, "The active footstep component must send sounds to the mixer"
    if os.environ.get("SCALEBORN_VERIFY_UNFOCUSED_AUDIO") == "1":
        unreal.SystemLibrary.execute_console_command(world, "au.DisableAppVolume 1", pc)
        assert unreal.SystemLibrary.get_console_variable_int_value("au.DisableAppVolume") == 1
    dry, wet = (unreal.Vector(*entry["point"]) for entry in REPORT["boundaries"]["PirateBeach"]["WetSand/DrySand"])
    direction = unreal.Vector(dry.x - wet.x, dry.y - wet.y, 0).normal()
    middle = (dry + wet) * 0.5
    step = unreal.Vector(-direction.y, direction.x, 0)
    surface_names = ("WetSand", "DrySand")

    def floor(at):
        hit = trace(world, at, ignored)
        for name in surface_names:
            if sample := verify_mesh(hit, "PirateBeach", name):
                return sample
        return None

    def surveyed_segment():
        for sideways in (0, 120, -120, 240, -240):
            for wet_length in (360, 320, 280):
                probes = [floor(middle + direction * offset + step * sideways)
                          for offset in range(-wet_length, 421, 40)]
                if not all(hit and hit["point"].z >= shore_z + 12 and slope(hit["normal"]) < 14 for hit in probes):
                    continue
                surfaces = [hit["surface"] for hit in probes]
                wet_count = surfaces.count("WetSand")
                if wet_count >= 6 and len(surfaces) - wet_count >= 6 and all(
                        surface == "DrySand" for surface in surfaces[wet_count:]):
                    return probes
        raise AssertionError("The verified shoreline edge has no two-sided grounded footstep crossing")

    probes = surveyed_segment()
    result = {"sound_set": footsteps.get_sound_set().get_path_name(), "footstep_owner": footsteps.get_path_name(),
              "footstep_component_count": len(step_components), "play_sounds": play_sounds,
              "disable_app_volume": unreal.SystemLibrary.get_console_variable_int_value("au.DisableAppVolume"),
              "survey": [describe(hit) for hit in probes], "walks": {}}
    REPORT["shore_footstep_crossing"] = result
    recording = start_shore_audio(world, result)
    half_height = rider.capsule_component.get_scaled_capsule_half_height()
    expected_audio = {"WetSand": "WetSand", "DrySand": "Sand"}
    expected_action_cues = {"WALK": "Walk", "RUN": "Run", "SNEAK": "Walk", "JUMP": "Run", "LAND": "Run", "SCUFF": "Walk"}
    surface_for_physical = {EXPECTED_PHYSICAL[surface]: surface for surface in surface_names}

    def observe(walk, left, right):
        heading = unreal.Vector(right.x - left.x, right.y - left.y, 0).normal()
        heading_rotation = unreal.Rotator(yaw=degrees(atan2(heading.y, heading.x)))

        def progress(at):
            return (at.x - left.x) * heading.x + (at.y - left.y) * heading.y

        required_progress = progress(right) - 35
        move.stop_movement_immediately()
        assert rider.teleport(left + unreal.Vector(0, 0, half_height + 14), heading_rotation), "Could not reach shore crossing"
        move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(move.is_moving_on_ground, "The rider did not land at the shore crossing", 8)
        deadline = monotonic() + 17
        next_sample = 0.0
        while monotonic() < deadline:
            here = rider.get_actor_location()
            progressed = progress(here)
            if monotonic() >= next_sample or progressed >= required_progress:
                hit = floor(here - unreal.Vector(0, 0, half_height))
                walk["samples"].append({"position_cm": here.to_tuple(), "grounded": move.is_moving_on_ground(),
                                        "floor": describe(hit) if hit else None})
                next_sample = monotonic() + .12
            if progressed >= required_progress:
                walk["distance_cm"] = progressed
                return
            pc.set_control_rotation(heading_rotation)
            rider.add_movement_input(heading, .63, False)
            yield
        raise AssertionError("The rider could not walk through the physical wet-dry boundary")

    for first, last in ((probes[0], probes[-1]), (probes[-1], probes[0])):
        start_surface, end_surface = first["surface"], last["surface"]
        label = f"{start_surface}_to_{end_surface}"
        walk = result["walks"][label] = {"samples": [], "contacts": []}
        before = marks.snapshot() if marks else None

        def record(event):
            walk["contacts"].append(describe_footstep(event))

        delegate = footsteps.on_footstep
        delegate.add_callable_unique(record)
        try:
            yield from observe(walk, first["point"], last["point"])
            if marks:
                move.stop_movement_immediately()
                yield
        finally:
            delegate.remove_callable(record)
        samples = walk["samples"]
        assert all(sample["grounded"] and sample["floor"] for sample in samples), "Shore walk lost its grounded floor"
        assert (samples[0]["floor"]["surface"], samples[-1]["floor"]["surface"]) == (start_surface, end_surface)
        walk_surfaces = set()
        action_counts = Counter()
        cue_counts = Counter()
        for event in walk["contacts"]:
            physical = event["physical"].rsplit(".", 1)[-1] if event["physical"] else None
            assert physical in surface_for_physical, event
            surface = surface_for_physical[physical]
            assert f".{EXPECTED_FOOTSTEP[surface]}:" in event["surface"], event
            action = event["action_name"]
            cue = f"SC_SB_Boot_{expected_audio[surface]}_{expected_action_cues[action]}"
            assert event["sound"] and event["sound"].endswith(f"/{cue}.{cue}"), event
            action_counts[action] += 1
            cue_counts[cue] += 1
            if action == "WALK" or (marks and action in ("SNEAK", "RUN")):
                walk_surfaces.add(surface)
        assert walk_surfaces == set(surface_names), walk["contacts"]
        walk.update(action_counts=dict(action_counts), cue_counts=dict(cue_counts))
        walk["passed"] = True
        if marks:
            marks.feet(before, walk["contacts"], label)
    result["passed"] = True
    yield from finish_shore_audio(world, result, recording)


def capture_volcanic_approach(world, route, ignored):
    look = unreal.Vector((route["start_x"] + route["end_x"]) * .5, route["center_y"], route["survey_z"] + 70)
    end = unreal.Vector(route["end_x"], route["center_y"], route["survey_z"])
    terrain = trace(world, look, ignored).to_tuple()[10]
    original = unreal.load_asset("/Game/Scaleborn/World/ReferenceCoast/SM_VolcanoLand")
    dressing = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornVolcanicDressing")
    views = [(label, end + offset, look) for label, offset in (
        ("volcanic_approach_boot", unreal.Vector(-300, 65, 120)),
        ("volcanic_approach_walk", unreal.Vector(160, 40, 235)),
        ("volcanic_approach_overview", unreal.Vector(480, -430, 920)),
    )]
    for label, edge, foreground in (("volcanic_ash_transition", "Ash/VolcanicSand", "Ash"),
                                    ("cooled_lava_transition", "Stone/VolcanicSand", "VolcanicSand")):
        eye, target = surface_boundary_view(world, "VolcanoLand", edge, foreground, ignored, 475, 440)
        views.append((label, eye, target))
    yield from capture_surface_pair(world, terrain, original, views, dressing)


def verify_safe_volcanic_surfaces(world, pc, rider, move, ignored, candidates):
    stats = pc.get_fab_gameplay()
    assert stats and stats.get_health() > 20, "The safe ground probe requires a healthy rider"
    cases = REPORT["safe_volcanic_surfaces"] = {}
    damage_events = []

    def record_damage(victim, amount, damage_type, instigator, causer):
        damage_events.append({
            "amount": amount, "at_cm": victim.get_actor_location().to_tuple(),
            "world_time_s": unreal.GameplayStatics.get_time_seconds(world),
            "type": damage_type.get_class().get_name() if damage_type else None,
            "causer": causer.get_path_name() if causer else None,
            "causer_position_cm": causer.get_actor_location().to_tuple() if causer else None,
            "instigator": instigator.get_path_name() if instigator else None,
        })

    damage_delegate = rider.on_take_any_damage
    damage_delegate.add_callable_unique(record_damage)
    was_damageable = rider.get_editor_property("can_be_damaged")
    rider.set_editor_property("can_be_damaged", True)
    try:
        for surface in ("Gravel", "Ash", "Stone"):
            near = rider.get_actor_location()
            walkable = sorted((point for point, angle, _ in candidates["VolcanoLand", surface]
                               if angle <= 24 and point.z > 550), key=lambda point: (point - near).length())
            ground = None
            for point in walkable[:64]:
                ground = verify_mesh(trace(world, point, ignored), "VolcanoLand", surface)
                if ground and slope(ground["normal"]) <= 24:
                    break
            assert ground and slope(ground["normal"]) <= 24, f"No walkable {surface} face was found for the heat probe"
            point = ground["point"]
            half_height = rider.capsule_component.get_scaled_capsule_half_height()
            move.stop_movement_immediately()
            before = stats.get_health()
            events_before = len(damage_events)
            assert rider.set_actor_location(point + unreal.Vector(0, 0, half_height + 8), False, True)
            move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
            yield from until(move.is_moving_on_ground, f"The rider did not land on {surface}", 5)
            started = unreal.GameplayStatics.get_time_seconds(world)
            yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) - started >= 4.3,
                             f"World time stalled while checking {surface}", 12)
            feet = rider.get_actor_location() - unreal.Vector(0, 0, half_height)
            ground = verify_mesh(trace(world, feet, ignored), "VolcanoLand", surface)
            after = stats.get_health()
            cases[surface] = {"start_floor_cm": point.to_tuple(), "end_floor": describe(ground) if ground else None,
                              "health_before": before, "health_after": after, "observation_seconds": 4.3,
                              "grounded": move.is_moving_on_ground(), "damage_events": damage_events[events_before:]}
        assert all(case["end_floor"] and case["grounded"] and case["health_before"] == case["health_after"]
                   for case in cases.values()), cases
    finally:
        rider.set_editor_property("can_be_damaged", was_damageable)
        damage_delegate.remove_callable(record_damage)


def capture_slide(world, rider, direction, island, surface, emitter):
    side = unreal.Vector(-direction.y, direction.x, 0)
    eye = rider.get_actor_location() - direction * 380 + side * 235 + unreal.Vector(0, 0, 130)
    look_at = rider.get_actor_location() - direction * 60 - unreal.Vector(0, 0, 35)
    label = f"slide_{island}_{surface}"
    if not CAPTURE_SPRAY_MASK:
        yield from capture_surface_view(world, f"{label}.png", eye, look_at, surface=surface)
        return
    assert emitter and emitter.is_active(), "The sprite comparison requires an active spray component"
    camera, = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornSurfaceReview")
    capture = camera.capture_component2d
    description = {"surface": surface, "spray_component": emitter.get_path_name(),
                   "spray_material": emitter.get_material(0).get_path_name()}
    was_paused = unreal.GameplayStatics.is_game_paused(world)
    assert was_paused or unreal.GameplayStatics.set_game_paused(world, True), "Could not freeze the active slide"
    try:
        yield from capture_surface_view(world, f"{label}.png", eye, look_at, **description, spray_hidden=False)
        capture.hide_component(emitter)
        yield from capture_surface_view(world, f"{label}_spray_hidden.png", eye, look_at, **description, spray_hidden=True)
    finally:
        capture.clear_hidden_components()
        if not was_paused:
            unreal.GameplayStatics.set_game_paused(world, False)


def write_report(stage):
    REPORT["stage"] = stage
    REPORT_PATH.parent.mkdir(parents=True, exist_ok=True)
    pending = REPORT_PATH.with_suffix(".tmp")
    pending.write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    pending.replace(REPORT_PATH)


def run():
    assert LEVELS.load_level(MAP)
    if CAPTURE:
        actor_editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        camera = actor_editor.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
        camera.tags = ["ScalebornSurfaceReview"]
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE did not start", 180)
    world = EDITOR.get_game_world()
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No player controller", 60)
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(pc.get_controlled_pawn, "No player pawn", 60)
    rider = pc.get_controlled_pawn()
    move = rider.get_component_by_class(unreal.CharacterMovementComponent)
    rider.set_editor_property("can_be_damaged", False)
    yield from wait(3)
    footstep_class = unreal.load_class(None, "/Script/FootstepKitLite.FSLFootstepComponent")
    footsteps = rider.get_component_by_class(footstep_class) if footstep_class else None
    sounds = footsteps.get_sound_set() if footsteps else None
    REPORT["footstep_owner"] = footsteps.get_path_name() if footsteps else None
    marks = None
    if VERIFY_CONTACT_MARKS:
        from probe_coast_contact_marks import ContactMarks
        marks = ContactMarks(world, REPORT.setdefault("contact_marks", {}))
    terrain = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornReferenceTerrain")
    REPORT["terrain_actors"] = []
    for actor in terrain:
        component = actor.get_component_by_class(unreal.StaticMeshComponent)
        mesh = component.static_mesh
        materials = component.get_materials()
        REPORT["terrain_actors"].append({
            "tags": list(map(str, actor.tags)),
            "mesh": mesh.get_path_name(),
            "collision_enabled": str(component.get_collision_enabled()),
            "bounds": [vector.to_tuple() for vector in actor.get_actor_bounds(False)],
            "materials": {material.get_path_name(): (
                material.get_editor_property("phys_material").get_path_name()
                if material.get_editor_property("phys_material") else None
            ) for material in materials if isinstance(material, unreal.MaterialInstanceConstant)},
        })
    REPORT["missed_probes"] = {}
    ignored = [rider, *unreal.GameplayStatics.get_all_actors_of_class(world, unreal.PhysicsVolume)]
    build = json.loads((PROJECT / "Saved/PlanVerification/surface_pilot_build.json").read_text(encoding="utf-8"))
    assert build["passed"], "Pilot asset build did not pass"
    volcano = build["islands"]["VolcanoLand"]
    slide_trials = [(island, SAND[island]) for island in SLIDE_REGIONS]
    if MODE == "all" and volcano.get("source_surfaces") and ("VolcanoLand", "VolcanicSand") not in slide_trials:
        slide_trials.append(("VolcanoLand", "VolcanicSand"))
    if marks and CONTACT_MARKS_STAGE in ("all", "volcano"):
        assert slide_trials == [("VolcanoLand", "Ash")], "Run volcanic contact-mark review on the VolcanoLand Ash slide"

    safe_volcano = os.environ.get("SCALEBORN_VERIFY_SAFE_VOLCANIC_SURFACES") == "1"
    safe_cases = ("Gravel", "Ash", "Stone")
    slope_candidates = {}
    for island in SURFACES:
        source = json.loads((STAGE / f"{island}.json").read_text(encoding="utf-8"))
        params = build["islands"][island]["scalar_parameters"]
        route = build["islands"][island].get("gravel_route")
        data = partition(source, island, params["BlendLow"], params["BlendHigh"], route,
                         build["islands"][island].get("source_surfaces", False))
        REPORT["probes"][island] = {}
        REPORT["missed_probes"][island] = {}
        for surface in data["surfaces"]:
            candidates = sampled_faces(data, surface)
            by_area = sorted(candidates, key=lambda entry: -entry[2])
            if (island, surface) in slide_trials or (safe_volcano and island == "VolcanoLand" and surface in safe_cases):
                slope_candidates[island, surface] = candidates
            hits = []
            mismatches = []
            for point, _, _ in by_area[:50]:
                hit = trace(world, point, ignored)
                result = verify_mesh(hit, island, surface)
                if result:
                    sample = describe(result)
                    simple = verify_mesh(trace(world, point, ignored, False), island, surface)
                    sample["simple_collision_agrees"] = simple is not None
                    if sounds:
                        contact = sounds.resolve_surface(hit)
                        sample["footstep_surface"] = str(contact)
                        sample["footstep_mapping_agrees"] = f".{EXPECTED_FOOTSTEP[surface]}:" in str(contact)
                    hits.append(sample)
                    if len(hits) == 3:
                        break
                elif len(mismatches) < 5:
                    mismatches.append({"query_cm": point.to_tuple(), **hit_details(hit)})
            REPORT["probes"][island][surface] = hits
            if mismatches:
                REPORT["missed_probes"][island][surface] = mismatches
            yield
        REPORT["boundaries"][island] = check_boundaries(world, island, data, ignored)
        yield
    section_probes = [probes for island in REPORT["probes"].values() for probes in island.values()]
    assert all(len(probes) >= 3 for probes in section_probes), "A terrain section returned the wrong physical material in PIE"
    assert all(sample["simple_collision_agrees"] for probes in section_probes for sample in probes), \
        "Simple collision and complex trace returned different physical surfaces"
    if sounds:
        assert all(sample["footstep_mapping_agrees"] for probes in section_probes for sample in probes), \
            "FootstepKit resolved a pilot physical material to the wrong sound surface"
    expected_boundaries = {
        "PirateBeach": ["WetSand/DrySand", "DrySand/Grass"], "VolcanoLand": ["Ash/Stone"],
        "PostApocalypticDesert": ["DrySand/Stone"],
    }
    gravel = volcano.get("gravel_route")
    if volcano.get("source_surfaces"):
        expected_boundaries["VolcanoLand"] = ["Ash/VolcanicSand", "Stone/VolcanicSand", "Stone/BurntSoil", "Gravel/BurntSoil"]
    elif gravel:
        expected_boundaries["VolcanoLand"].append("Stone/Gravel")
    edges = [REPORT["boundaries"][island].get(edge) for island, cuts in expected_boundaries.items() for edge in cuts]
    assert all(edges), "PIE did not verify both sides of each surface boundary"

    if CAPTURE:
        prepare_capture(world, pc)
        yield from capture_beach_comparison(world, ignored)
    if marks and CONTACT_MARKS_STAGE == "lifecycle":
        yield from verify_volcanic_mark_lifecycle(world, rider, move, ignored, footsteps, marks)
        return
    if VERIFY_SHORE_FOOTSTEPS:
        yield from verify_shore_footsteps(world, pc, rider, move, ignored, footsteps, build["shore_z_cm"], marks)
    if marks and CONTACT_MARKS_STAGE != "volcano":
        yield from verify_paired_footsteps(world, rider, move, ignored, footsteps, marks)
        write_report("shore_contacts")
        yield from marks.age(until)
        write_report("shore_expiry")
        if CONTACT_MARKS_STAGE in ("shore", "pair"):
            marks.report["passed"] = marks.report["expiry"]["passed"] and all(
                item["passed"] for item in marks.report["footprints"].values())
            assert marks.report["passed"], "One or more shore contact mark checks failed. See contact_marks"
            return
    walk_gravel = bool(marks) or os.environ.get("SCALEBORN_WALK_VOLCANIC_APPROACH") == "1"
    if walk_gravel or safe_volcano or os.environ.get("SCALEBORN_SURVEY_VOLCANIC_APPROACH") == "1":
        capture = json.loads((STAGE / "capture.json").read_text(encoding="utf-8"))
        yield from survey_volcanic_approach(world, rider, move, ignored, gravel or volcanic_approach(capture))
    if walk_gravel:
        assert gravel, "Build the gravel approach before testing its walk"
        marks_before_gravel = marks.snapshot() if marks else None
        stats = pc.get_fab_gameplay() if safe_volcano else None
        if stats:
            health_before = stats.get_health()
            rider.set_editor_property("can_be_damaged", True)
        try:
            yield from walk_volcanic_approach(world, pc, rider, move, ignored, gravel, footsteps,
                                              volcano.get("source_surfaces", False))
        finally:
            if stats:
                rider.set_editor_property("can_be_damaged", False)
        if marks:
            marks.hard_ground(marks_before_gravel, REPORT["volcanic_gravel_walk"])
            write_report("gravel_contacts")
        if stats:
            health_after = stats.get_health()
            REPORT["volcanic_gravel_walk"].update(health_before=health_before, health_after=health_after)
            assert health_before == health_after, "The walkable gravel approach dealt damage"
        if CAPTURE:
            yield from capture_volcanic_approach(world, gravel, ignored)
    if safe_volcano:
        yield from verify_safe_volcanic_surfaces(world, pc, rider, move, ignored, slope_candidates)
    REPORT["movement"] = {}
    marks_before_slide = marks.snapshot() if marks else None
    for island, surface in slide_trials:
        label = f"{island}/{surface}"
        REPORT["movement"][label] = {}
        try:
            trial = REPORT["movement"][label]
            yield from exercise_slide(world, pc, rider, move, island, surface, slope_candidates[island, surface], ignored, trial)
            trial["passed"] = True
        except Exception:
            REPORT["movement"][label].update(passed=False, error=traceback.format_exc())
            if hasattr(pc, "simulate_key"):
                pc.simulate_key("W", False)
    assert all(result["passed"] for result in REPORT["movement"].values()), "Failed one or more slide movement checks"
    if marks:
        grooves = marks.grooves(marks_before_slide,
                               lambda point: verify_mesh(trace(world, point, ignored), "VolcanoLand", "Ash"))
        write_report("ash_grooves")
        regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
        yield from marks.stream_leave(grooves, regions, rider, move, until)
        statuses = [item["passed"] for item in marks.report.get("footprints", {}).values()]
        statuses.extend(marks.report[key]["passed"] for key in ("expiry", "hard_ground", "slide_grooves", "stream_leave")
                        if key in marks.report)
        marks.report["passed"] = all(statuses)
        assert marks.report["passed"], "One or more contact mark checks failed. See the contact_marks report"


def exercise_slide(world, pc, rider, move, island, surface, candidates, ignored, trial):
    best = locate_slope(world, island, surface, candidates, ignored)
    assert best, f"No continuous {surface} slope in {island} supports a one-second slide probe"
    top, direction = best
    logic_class = unreal.load_class(None, "/Game/DynamicDesertSlide/BP/Slide/Comp_Slide.Comp_Slide_C")
    logic = rider.get_component_by_class(logic_class)
    driver = rider.get_component_by_class(unreal.ScalebornSandSlideComponent)
    assert logic and driver, "Slide component did not install on the rider"
    point = top["point"]
    yaw = degrees(atan2(direction.y, direction.x))
    trial["start"] = describe(top)
    trial["slope_deg"] = slope(top["normal"])
    move.stop_movement_immediately()
    yield from until(lambda: not driver.is_sliding(), "Prior slide did not finish before staging", 5)
    baseline_angle = move.get_editor_property("walkable_floor_angle")
    trial["floor_angle_before_staging"] = baseline_angle
    move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    rider.set_actor_location_and_rotation(point + unreal.Vector(0, 0, 150), unreal.Rotator(0, 0, yaw), False, True)
    pc.set_control_rotation(unreal.Rotator(0, -15, yaw))
    yield from until(move.is_moving_on_ground, "Rider did not reach the chosen slide face", 15)
    trial["floor_angle_at_landing"] = move.get_editor_property("walkable_floor_angle")
    began = None
    last = monotonic()
    peak = 0.0
    total = 0.0
    montage = False
    particles = set()
    captured = False
    deadline = last + 9
    has_keys = hasattr(pc, "simulate_key")
    last_key = 0.0
    while monotonic() < deadline:
        now = monotonic()
        pc.set_control_rotation(unreal.Rotator(0, -15, yaw))
        if has_keys and now - last_key > 0.5:
            pc.simulate_key("W", True)
            last_key = now
        elif not has_keys:
            rider.add_movement_input(direction, 1.0, False)
        if driver.is_sliding():
            began = began or now
            total += now - last
            peak = max(peak, rider.get_velocity().length())
            anim = rider.mesh.get_anim_instance()
            montage = montage or bool(anim and anim.is_any_montage_playing())
            emitter = logic.get_editor_property("particle_comp")
            if emitter and emitter.is_active():
                material = emitter.get_material(0)
                if material:
                    particles.add(material.get_path_name())
            if CAPTURE and particles and total > 0.45 and not captured:
                captured = True
                yield from capture_slide(world, rider, direction, island, surface, emitter)
        if began and not driver.is_sliding() and now - began > 0.25:
            break
        last = now
        yield
    if has_keys:
        pc.simulate_key("W", False)
    trial.update(duration_s=round(total, 3), peak_cm_s=round(peak, 1), montage=montage,
                 vendor_sliding_at_release=logic.get_editor_property("sliding"), active_spray_materials=sorted(particles))
    # Keep the capsule clear of the ground for the first airborne tick.
    rider.set_actor_location(rider.get_actor_location() + unreal.Vector(0, 0, 260), False, True)
    move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield
    yield from until(lambda: not driver.is_sliding(), "Slide did not clear when airborne", 5)
    trial["floor_angle_after_exit"] = move.get_editor_property("walkable_floor_angle")
    trial["floor_angle_restored"] = abs(trial["floor_angle_after_exit"] - baseline_angle) < 0.1
    assert began and total > .25 and montage and trial["floor_angle_restored"], "Slide entry, animation, or exit failed"
    if CAPTURE:
        expected = {"Ash": "M_SB_AshSpray", "VolcanicSand": "M_SB_VolcanicSandSpray"}.get(surface, "M_smoke_subUV")
        assert any(f".{expected}" in path for path in particles), f"{island} did not activate the expected spray"


sequence = run()


def frame(_):
    try:
        next(sequence)
        return
    except StopIteration:
        REPORT["passed"] = True
    except Exception:
        REPORT["passed"] = False
        REPORT["error"] = traceback.format_exc()
        unreal.log_error(REPORT["error"])
    write_report("finished" if REPORT["passed"] else "failed")
    unreal.log(f"SCALEBORN_SURFACE_PILOT_PLAY {REPORT['passed']}: {REPORT_PATH}")
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(frame)
