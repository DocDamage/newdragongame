"""Record one continuous PIE walk from a pilot site's approach to its live landmark.

Run in the full editor with rendering enabled. Set SCALEBORN_ROUTE_PILOT to Tidemark,
TidemarkShore, KeepMarket, Whitevein, WhiteveinPlaza, Lanternrock, or Infernal.
The report records when the walk is blocked.
"""

import ast
import json
import math
import os
from pathlib import Path
import shutil
from time import monotonic
import traceback
from uuid import uuid4

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
PILOT = os.getenv("SCALEBORN_ROUTE_PILOT", "KeepMarket")
RENDER = os.getenv("SCALEBORN_WALK_ONLY") != "1"
PROFILE = os.getenv("SCALEBORN_ROUTE_PROFILE") == "1"
if PROFILE and RENDER:
    raise ValueError("Profile the route with SCALEBORN_WALK_ONLY=1 and a rendered editor")
GRADE = os.getenv("SCALEBORN_ROUTE_COLOR_GRADE")
if GRADE not in (None, "0", "1"):
    raise ValueError("SCALEBORN_ROUTE_COLOR_GRADE must be 0 or 1")
HOUR = os.getenv("SCALEBORN_ROUTE_WORLD_HOUR")
if HOUR is not None:
    HOUR = float(HOUR)
    if not 0 <= HOUR < 24:
        raise ValueError("SCALEBORN_ROUTE_WORLD_HOUR must be between 0 and 24, excluding 24")
SURFACE = os.getenv("SCALEBORN_ROUTE_SURFACE_PILOT")
if SURFACE not in (None, "0", "1"):
    raise ValueError("SCALEBORN_ROUTE_SURFACE_PILOT must be 0 or 1")
WHITEVEIN_OCCLUSION = os.getenv("SCALEBORN_WHITEVEIN_OCCLUSION") == "1"
if WHITEVEIN_OCCLUSION and (PILOT != "WhiteveinPlaza" or not RENDER):
    raise ValueError("The Whitevein occlusion comparison requires a rendered WhiteveinPlaza route")
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
HELPER = PROJECT / "Scripts/test_rider_animation_catalog.py"
DEFS = [node for node in ast.parse(HELPER.read_text(encoding="utf-8-sig")).body
        if isinstance(node, ast.FunctionDef) and node.name in {"until", "frames"}]
exec(compile(ast.Module(DEFS, type_ignores=[]), str(HELPER), "exec"))
MAP = "/Game/Maps/PirateBeach/LV_PirateBeach"
SITES = {
    "Tidemark": ("PirateBeach", "Tidemark", "SM_WoodBarrel_01a"),
    "TidemarkShore": ("PirateBeach", "Tidemark", "SM_WoodBarrel_01a"),
    "KeepMarket": ("MedievalKingdom", "KeepMarket", "SM_Blacksmith_Forge"),
    "Whitevein": ("SouthwestIsland", "Whitevein", "SM_Mine_Construction_Site"),
    "WhiteveinPlaza": ("SouthwestIsland", "Whitevein", "SM_Mine_Construction_Site"),
    "Lanternrock": ("SouthwestIsland", "Camp.SouthwestIsland", "SM_Lanternrock_Mine_Entrance"),
    "Infernal": ("VolcanoLand", "Oath.Volcano", None),
}
if PILOT not in SITES:
    raise ValueError(f"Unknown route pilot {PILOT!r}")
DIRECTORY = PROJECT / "Saved/PlanVerification/routes" / PILOT
if GRADE is not None:
    DIRECTORY /= "GradeOn" if GRADE == "1" else "GradeOff"
if SURFACE is not None:
    DIRECTORY /= "SurfaceOn" if SURFACE == "1" else "SurfaceOff"
if HOUR is not None:
    DIRECTORY /= f"Hour{HOUR:g}"
if WHITEVEIN_OCCLUSION:
    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    DIRECTORY = saved / "PlanVerification" / f"WhiteveinOcclusion-{uuid4().hex[:8]}"
DIRECTORY.mkdir(parents=True, exist_ok=True)
REPORT = {"map": MAP, "pilot": PILOT, "engine": unreal.SystemLibrary.get_engine_version(), "samples": [],
          "walk_passed": False, "capture_hz": 12, "rendered": RENDER, "region_grade": GRADE, "surface_pilot": SURFACE}


def position(vector):
    return [round(x, 2) for x in vector.to_tuple()]


def save_report(stage):
    REPORT["stage"] = stage
    (DIRECTORY / ("walk.json" if RENDER else "walk_headless.json")).write_text(json.dumps(REPORT, indent=2), encoding="utf-8")


def run():
    region, identifier, mesh_name = SITES[PILOT]
    assert LEVELS.load_level(MAP)
    if GRADE is not None:
        unreal.SystemLibrary.execute_console_command(EDITOR.get_editor_world(), f"scaleborn.World.RegionColorGrading {GRADE}")
    if SURFACE is not None:
        unreal.SystemLibrary.execute_console_command(EDITOR.get_editor_world(), f"scaleborn.ReferenceCoast.SurfacePilot {SURFACE}")
    if RENDER:
        review_camera = ACTORS.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
        review_camera.tags = ["ScalebornPilotCamera"]
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE did not start", 180)
    world = EDITOR.get_game_world()
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No controller")
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(pc.get_controlled_pawn, "No Scarlett")
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    move = rider.get_component_by_class(unreal.CharacterMovementComponent)
    regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    yield from until(move.is_moving_on_ground, "Scarlett did not reach the beach start", 45)
    yield from frames(45)
    if HOUR is not None:
        # The runtime registers WorldHour on its first clock update.
        unreal.SystemLibrary.execute_console_command(world, f"scaleborn.WorldHour {HOUR}", pc)
        REPORT["world_hour"] = unreal.SystemLibrary.get_console_variable_float_value("scaleborn.WorldHour")
        assert math.isclose(REPORT["world_hour"], HOUR, abs_tol=.0001), "The clock override did not take effect"
        REPORT["eye_adaptation_quality"] = unreal.SystemLibrary.get_console_variable_int_value("r.EyeAdaptationQuality")
    center = unreal.ScalebornFabRegions.get_region_center(region)
    altitude = max(center.z + 13000, 28000) if region == "MedievalKingdom" else 60000
    staging = unreal.Vector(center.x, center.y, altitude)
    REPORT["staging_placements"] = 0

    def area_ready():
        if (rider.get_actor_location() - staging).length() > 250.0:
            move.stop_movement_immediately()
            move.set_movement_mode(unreal.MovementMode.MOVE_NONE)
            assert rider.set_actor_location(staging, False, True), region
            REPORT["staging_placements"] += 1
        return regions.is_region_visible(region)

    save_report("waiting_for_region")
    try:
        yield from until(area_ready, f"{region} did not stream", 600 if RENDER else 220)
    except AssertionError:
        REPORT["streaming"] = {"state": regions.get_streaming_status(region), "rider": position(rider.get_actor_location()),
                               "expected": position(center), "controls_rider": pc.get_controlled_pawn() == rider}
        raise

    def target():
        if not mesh_name:
            return next((a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornWorldBoss)
                         if str(a.get_encounter_id()) == identifier), None)
        for actor in unreal.GameplayStatics.get_all_actors_with_tag(world, identifier):
            if any(c.static_mesh and c.static_mesh.get_name() == mesh_name
                   for c in actor.get_components_by_class(unreal.StaticMeshComponent)):
                return actor

    yield from until(target, f"No live landmark matched {identifier} / {mesh_name}", 55)
    site = target()
    at = site.get_actor_location()
    REPORT["landmark_actor"] = site.get_name()
    parts = {part.get_path_name(): part for part in site.get_components_by_class(unreal.StaticMeshComponent) if part.static_mesh}
    REPORT["landmark_meshes"] = {part.static_mesh.get_path_name(): [material.get_path_name() for material in part.get_materials() if material]
        for part in parts.values()}
    if identifier == "Tidemark":
        REPORT["village_houses"] = [{"mesh": part.static_mesh.get_path_name(), "position": position(part.get_world_location())}
                                   for part in parts.values() if part.component_has_tag("ScalebornVillageHouse")]
    steps = [part for part in parts.values() if part.component_has_tag("ScalebornArchitectureApproach")]
    REPORT["built_approach_steps"] = len(steps)
    REPORT["built_approach_ramps"] = sum(part.component_has_tag("ScalebornArchitectureRamp") for part in parts.values())
    view_at = at
    forward = site.get_actor_forward_vector()
    walk_limit = 240 if mesh_name else 620
    walk_start_distance = 900
    walk_time_limit = 18
    if mesh_name:
        mesh = next(part for part in parts.values() if part.static_mesh.get_name() == mesh_name)
        center, extent, _ = unreal.SystemLibrary.get_component_bounds(mesh)
        view_at = unreal.Vector(center.x, center.y, center.z - extent.z)
        if identifier == "Tidemark":
            view_at = at
            forward = unreal.Vector(-1, 0, 0)
            walk_limit = 170
            walk_start_distance = 1600
            REPORT["target_feature"] = "shoreward access to the village hearth"
            if PILOT == "TidemarkShore":
                walk_start_distance = 8000
                walk_time_limit = 75
                REPORT["capture_hz"] = 4
        elif PILOT == "Lanternrock":
            transform = mesh.get_world_transform()
            forward = unreal.MathLibrary.transform_direction(transform, unreal.Vector(0, 1, 0))
            at = unreal.MathLibrary.transform_location(transform, unreal.Vector(170, 400, 0))
            walk_limit = 45
            REPORT["target_feature"] = "mine doorway"
            REPORT["entrance_outward"] = position(forward)
        elif PILOT in ("Whitevein", "WhiteveinPlaza"):
            transform = mesh.get_world_transform()
            forward = unreal.MathLibrary.transform_direction(transform, unreal.Vector(-1, 0, 0))
            at = unreal.MathLibrary.transform_location(transform, unreal.Vector(-285, 78, 0))
            walk_limit = 46
            walk_start_distance = 530
            REPORT["target_feature"] = "mine construction yard opening"
            REPORT["entrance_outward"] = position(forward)
    if isinstance(site, unreal.ScalebornWorldBoss):
        site.set_actor_tick_enabled(False)
        at.z -= site.capsule_component.get_scaled_capsule_half_height()
    if RENDER:
        capture_actor, = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornPilotCamera")
        capture = capture_actor.capture_component2d
        texture = unreal.RenderingLibrary.create_render_target2d(world, 960, 540, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
        capture.set_editor_property("texture_target", texture)
        capture.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        capture.set_editor_property("capture_every_frame", False)
        capture.set_editor_property("capture_on_movement", False)
        capture.set_editor_property("always_persist_rendering_state", True)

    def camera(eye, look):
        capture_actor.set_actor_location_and_rotation(eye, unreal.MathLibrary.find_look_at_rotation(eye, look), False, True)
        capture.capture_scene()

    def survey_eye(point):
        hit = unreal.SystemLibrary.line_trace_single_for_objects(world, point + unreal.Vector(0, 0, 2200),
            point - unreal.Vector(0, 0, 900), [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [rider],
            unreal.DrawDebugTrace.NONE, True)
        if hit:
            point.z = max(point.z, hit.to_tuple()[5].z + 195)
        return point

    def view(name, eye):
        camera(survey_eye(eye), view_at + unreal.Vector(0, 0, 170))
        yield from frames(2)
        unreal.RenderingLibrary.export_render_target(world, texture, str(DIRECTORY), name + ".png")

    if RENDER:
        save_report("capturing_landmark")
        yield from frames(35)
        yield from view("overhead", view_at + unreal.Vector(0, 0, 2500))
        yield from view("approach", view_at + forward * 1100 + unreal.Vector(0, 0, 240))

    def ground(point, ignore_site=True):
        ignored = [rider, site] if ignore_site else [rider]
        hit = unreal.SystemLibrary.line_trace_single_for_objects(
            world, point + unreal.Vector(0, 0, 800), point - unreal.Vector(0, 0, 950),
            [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, ignored,
            unreal.DrawDebugTrace.NONE, True)
        if hit and hit.to_tuple()[7].z >= .72:
            return hit.to_tuple()[5]

    waypoints = [at]
    if PILOT == "WhiteveinPlaza":
        REPORT["start_feature"] = "resident plaza"
        route_start = ground(site.get_actor_location())
        assert route_start is not None, "The Whitevein plaza has no walkable start"
        # The mine opens on the far side of the building from the plaza. Survey both sides
        # with the live Pawn profile before following a continuous walk around the building.
        local_min, local_max = mesh.get_local_bounds()
        REPORT["mine_local_bounds"] = [position(local_min), position(local_max)]
        side_axis = unreal.MathLibrary.transform_direction(transform, unreal.Vector(0, 1, 0))
        radius = rider.capsule_component.get_scaled_capsule_radius()
        half_height = rider.capsule_component.get_scaled_capsule_half_height()
        profile = str(rider.capsule_component.get_collision_profile_name())
        # The rider's Custom response set is not a named profile. Use the named Pawn
        # preset for the survey, then verify the path with the actual rider movement.
        trace_profile = "Pawn" if profile == "Custom" else profile
        REPORT["approach_capsule_profile"] = {"rider": profile, "survey": trace_profile}
        step_height = move.get_editor_property("max_step_height")
        center_height = unreal.Vector(0, 0, half_height + 6)
        sweep_height = max(radius, half_height - step_height * .55)
        entrance_apron = at + forward * walk_start_distance
        plaza_to_mine = unreal.Vector(at.x - route_start.x, at.y - route_start.y, 0)
        # Follow the established approach past the village plots before taking the side of the mine.
        before_mine = ground(at - plaza_to_mine * (1600 / plaza_to_mine.length()), ignore_site=False)
        assert before_mine is not None, "The approach has no floor before the mine"
        surveys = []
        for margin in (210, 420):
            for side in (-1, 1):
                local_y = local_min.y if side < 0 else local_max.y
                side_margin = side_axis * (side * margin)
                rear = unreal.MathLibrary.transform_location(transform, unreal.Vector(local_max.x, local_y, 0))
                front = unreal.MathLibrary.transform_location(transform, unreal.Vector(local_min.x, local_y, 0))
                corners = [rear - forward * margin + side_margin,
                           front + forward * margin + side_margin,
                           entrance_apron]
                failure = None
                previous = before_mine
                length = 0.0
                for origin, target in zip([before_mine, *corners], corners):
                    delta = unreal.Vector(target.x - origin.x, target.y - origin.y, 0)
                    length += delta.length()
                    steps = max(1, math.ceil(delta.length() / 75))
                    for index in range(1, steps + 1):
                        probe = origin + delta * (index / steps)
                        probe.z = previous.z
                        floor = ground(probe, ignore_site=False)
                        if floor is None or abs(floor.z - previous.z) > step_height * 1.5:
                            failure = {"floor": position(probe)}
                            break
                        hit = unreal.SystemLibrary.capsule_trace_single_by_profile(
                            world, previous + center_height, floor + center_height, radius, sweep_height,
                            trace_profile, False, [rider], unreal.DrawDebugTrace.NONE, True)
                        if hit:
                            component = hit.to_tuple()[10]
                            failure = {"block_at": position(probe), "component": component.get_path_name() if component else None}
                            break
                        previous = floor
                    if failure:
                        break
                surveys.append({"side": side, "margin_cm": margin, "length_cm": round(length, 1),
                                "points": [position(point) for point in corners], "failure": failure})
                if failure is None:
                    waypoints = [before_mine, *corners, at]
                    break
            if len(waypoints) > 1:
                break
        REPORT["plaza_approaches"] = surveys
        assert len(waypoints) > 1, "No surveyed route connects Whitevein's plaza to the mine apron"
        REPORT["waypoints"] = [position(point) for point in waypoints]
        walk_time_limit = 32
    else:
        route_start = None
        offsets = (0, 12, -12, 24, -24) if REPORT.get("target_feature") else (0, 30, -30, 60, -60, 90, -90, 180)
        for yaw in offsets:
            bearing = math.atan2(forward.y, forward.x) + math.radians(yaw)
            ray = unreal.Vector(math.cos(bearing), math.sin(bearing), 0)
            route_start = ground(at + ray * walk_start_distance)
            if route_start is not None:
                break
    assert route_start is not None, "No walkable location was found near the approach"
    rider.set_actor_location(route_start + unreal.Vector(0, 0, rider.capsule_component.get_scaled_capsule_half_height() + 5),
                             False, True)
    move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield from until(move.is_moving_on_ground, "Scarlett could not stand at the route start")
    REPORT["start"] = position(rider.get_actor_location())
    REPORT["destination"] = position(at)
    save_report("walking")
    if PROFILE:
        profile_name = f"Scaleborn-{PILOT}-{uuid4().hex[:8]}"
        for command in ("r.GPUCsvStatsEnabled 1", f"CsvProfile STARTFILE={profile_name}", "CsvProfile START"):
            unreal.SystemLibrary.execute_console_command(world, command, pc)
    started = unreal.GameplayStatics.get_time_seconds(world)
    next_frame = started
    grounded = True
    previous_ground = True
    airborne_at = None
    frame = 0
    leg = 0
    REPORT["airborne_segments"] = []
    for _ in range(walk_time_limit * 160):
        now = unreal.GameplayStatics.get_time_seconds(world)
        here = rider.get_actor_location()
        on_ground = move.is_moving_on_ground()
        if on_ground != previous_ground:
            if on_ground:
                began, location = airborne_at
                REPORT["airborne_segments"].append({"start_time": round(began - started, 3),
                    "elapsed_seconds": round(now - began, 3), "drop_cm": round(location.z - here.z, 1)})
            else:
                airborne_at = (now, here)
            previous_ground = on_ground
        target = waypoints[leg]
        difference = unreal.Vector(target.x - here.x, target.y - here.y, 0)
        if leg + 1 < len(waypoints) and difference.length() <= 80:
            leg += 1
            target = waypoints[leg]
            difference = unreal.Vector(target.x - here.x, target.y - here.y, 0)
        remaining = unreal.Vector(at.x - here.x, at.y - here.y, 0).length()
        direction = difference * (1.0 / max(difference.length(), 0.001))
        target_yaw = math.degrees(math.atan2(difference.y, difference.x))
        pc.set_control_rotation(unreal.Rotator(pitch=-8, yaw=target_yaw))
        if now >= next_frame:
            if RENDER:
                camera_manager = pc.player_camera_manager
                capture_actor.set_actor_location_and_rotation(camera_manager.get_camera_location(), camera_manager.get_camera_rotation(), False, True)
                capture.set_editor_property("fov_angle", camera_manager.get_fov_angle())
                capture.capture_scene()
                yield
                unreal.RenderingLibrary.export_render_target(world, texture, str(DIRECTORY), f"walk_{frame:04d}.png")
                frame += 1
            next_frame += 1 / REPORT["capture_hz"]
            floor_name = None
            if on_ground:
                collision = move.get_editor_property("current_floor").get_editor_property("hit_result").to_tuple()[10]
                if collision:
                    if collision.component_has_tag("ScalebornArchitectureApproach"):
                        floor_name = "approach tread"
                    elif collision.component_has_tag("ScalebornArchitectureRamp"):
                        floor_name = "approach ramp"
                    elif collision.component_has_tag("ScalebornArchitectureFooting"):
                        floor_name = "landmark footing"
                    else:
                        floor_name = collision.get_path_name()
            REPORT["samples"].append({"time": round(now - started, 3), "position": position(here),
                                      "grounded": on_ground, "remaining_cm": round(remaining, 1), "floor": floor_name})
        grounded &= on_ground
        target_reached = leg + 1 == len(waypoints) and remaining <= walk_limit
        if target_reached or now - started > walk_time_limit:
            REPORT["walk_passed"] = grounded and target_reached
            REPORT["target_reached"] = target_reached
            REPORT["final_distance_cm"] = round(remaining, 1)
            if len(waypoints) > 1:
                REPORT["final_waypoint_index"] = leg
            break
        rider.add_movement_input(direction, .6, False)
        yield
    if PROFILE:
        unreal.SystemLibrary.execute_console_command(world, "CsvProfile STOP", pc)
        profiling = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.profiling_dir())) / "CSV"

        def profile_file():
            return next((file for file in profiling.glob(profile_name + ".csv*") if file.stat().st_size > 0), None)

        yield from until(profile_file, "Unreal did not write the route performance profile", 30)
        profile = profile_file()
        flush = monotonic() + 2
        while monotonic() < flush:
            yield
        shutil.copy2(profile, DIRECTORY / profile.name)
        REPORT["performance_csv"] = profile.name
    REPORT["capture_frames"] = frame
    REPORT["overhead_collision"] = []
    origin = rider.get_actor_location() + unreal.Vector(0, 0, 120)
    for offset in (unreal.Vector(), unreal.Vector(130, 0, 0), unreal.Vector(-130, 0, 0),
                   unreal.Vector(0, 130, 0), unreal.Vector(0, -130, 0)):
        hit = unreal.SystemLibrary.line_trace_single_for_objects(world, origin + offset,
            origin + offset + unreal.Vector(0, 0, 3500), [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1],
            False, [rider], unreal.DrawDebugTrace.NONE, True)
        if hit:
            info = hit.to_tuple()
            REPORT["overhead_collision"].append({"actor": info[9].get_path_name(), "component": info[10].get_path_name(),
                "height_above_eye_cm": round(info[5].z - origin.z, 1)})
    if PILOT == "Lanternrock":
        candidates = []
        for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor):
            part = actor.static_mesh_component
            if not part or not part.static_mesh or not part.is_visible():
                continue
            center, extent, _ = unreal.SystemLibrary.get_component_bounds(part)
            underside = center.z - extent.z - origin.z
            if (abs(center.x - origin.x) < extent.x + 500 and abs(center.y - origin.y) < extent.y + 500
                    and 0 < underside < 6500):
                candidates.append({"actor": actor.get_path_name(), "mesh": part.static_mesh.get_path_name(),
                                   "lower_bound_above_eye_cm": round(underside, 1),
                                   "world_bounds_center": position(center), "extent": position(extent)})
        REPORT["overhead_mesh_bounds"] = sorted(candidates, key=lambda item: item["lower_bound_above_eye_cm"])[:20]
    if WHITEVEIN_OCCLUSION and REPORT["walk_passed"]:
        move.stop_movement_immediately()
        camera_manager = pc.player_camera_manager
        eye = camera_manager.get_camera_location()
        rotation = camera_manager.get_camera_rotation()
        fov = camera_manager.get_fov_angle()
        capture_actor.set_actor_location_and_rotation(eye, rotation, False, True)
        capture.set_editor_property("fov_angle", fov)
        snow = [
            component
            for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
            for component in actor.get_components_by_class(unreal.StaticMeshComponent)
            if component.component_has_tag("ScalebornSnowLayer") and component.is_visible()
        ]
        assert snow, "No visible snow-layer components to compare"
        REPORT["occlusion"] = {
            "eye_cm": position(eye), "camera_rotation_degrees": [rotation.pitch, rotation.yaw, rotation.roll],
            "fov_degrees": fov, "captures": [],
        }
        for name, hidden in (("baseline", []), ("snow_hidden", snow), ("mine_hidden", [mesh])):
            try:
                for component in hidden:
                    capture.hide_component(component)
                capture.capture_scene()
                yield from frames(2)
                filename = f"occlusion_{name}.png"
                unreal.RenderingLibrary.export_render_target(world, texture, str(DIRECTORY), filename)
                assert (DIRECTORY / filename).stat().st_size, f"Empty capture {filename}"
                REPORT["occlusion"]["captures"].append({
                    "file": filename, "hidden_components": [component.get_path_name() for component in hidden],
                })
            finally:
                capture.clear_hidden_components()
    if RENDER:
        yield from view("ground", at + forward * 300 + unreal.Vector(0, 0, 145))


sequence = run()


def step(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
    save_report("finished" if "error" not in REPORT else REPORT.get("stage", "startup_failed"))
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(step)
