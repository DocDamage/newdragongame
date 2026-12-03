"""Record one continuous PIE walk from a pilot site's approach to its live landmark.

Run in the full editor with rendering enabled. Set SCALEBORN_ROUTE_PILOT to Tidemark,
TidemarkShore, KeepMarket, Whitevein, WhiteveinPlaza, Lanternrock, or Infernal.
The report records when the walk is blocked.
For a Whitevein occlusion comparison, set SCALEBORN_WHITEVEIN_TERRAIN_ISOLATION=1
alongside SCALEBORN_WHITEVEIN_OCCLUSION=1 to include terrain comparisons.
Set SCALEBORN_WHITEVEIN_SKELETAL_ISOLATION=1 for paused skeletal comparisons.
Set SCALEBORN_WHITEVEIN_APPROACH_MATERIAL=1 for same-frame Whitevein floor material probes.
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
GRADE = os.getenv("SCALEBORN_ROUTE_COLOR_GRADE") or None
if GRADE not in (None, "0", "1"):
    raise ValueError("SCALEBORN_ROUTE_COLOR_GRADE must be 0 or 1")
HOUR = os.getenv("SCALEBORN_ROUTE_WORLD_HOUR") or None
if HOUR is not None:
    HOUR = float(HOUR)
    if not 0 <= HOUR < 24:
        raise ValueError("SCALEBORN_ROUTE_WORLD_HOUR must be between 0 and 24, excluding 24")
SURFACE = os.getenv("SCALEBORN_ROUTE_SURFACE_PILOT") or None
if SURFACE not in (None, "0", "1"):
    raise ValueError("SCALEBORN_ROUTE_SURFACE_PILOT must be 0 or 1")
WHITEVEIN_OCCLUSION = os.getenv("SCALEBORN_WHITEVEIN_OCCLUSION") == "1"
if WHITEVEIN_OCCLUSION and (PILOT != "WhiteveinPlaza" or not RENDER):
    raise ValueError("The Whitevein occlusion comparison requires a rendered WhiteveinPlaza route")
WHITEVEIN_TERRAIN_ISOLATION = os.getenv("SCALEBORN_WHITEVEIN_TERRAIN_ISOLATION") == "1"
if WHITEVEIN_TERRAIN_ISOLATION and not WHITEVEIN_OCCLUSION:
    raise ValueError("Whitevein terrain isolation requires the Whitevein occlusion comparison")
WHITEVEIN_SKELETAL_ISOLATION = os.getenv("SCALEBORN_WHITEVEIN_SKELETAL_ISOLATION") == "1"
if WHITEVEIN_SKELETAL_ISOLATION and not WHITEVEIN_OCCLUSION:
    raise ValueError("Whitevein skeletal isolation requires the Whitevein occlusion comparison")
WHITEVEIN_APPROACH_MATERIAL = os.getenv("SCALEBORN_WHITEVEIN_APPROACH_MATERIAL") == "1"
if WHITEVEIN_APPROACH_MATERIAL and PILOT != "WhiteveinPlaza":
    raise ValueError("Whitevein approach material probing requires the WhiteveinPlaza route")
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
if WHITEVEIN_OCCLUSION or WHITEVEIN_APPROACH_MATERIAL:
    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    evidence = "WhiteveinOcclusion" if WHITEVEIN_OCCLUSION else "WhiteveinApproachMaterial"
    DIRECTORY = saved / "PlanVerification" / f"{evidence}-{uuid4().hex[:8]}"
DIRECTORY.mkdir(parents=True, exist_ok=True)
REPORT = {"map": MAP, "pilot": PILOT, "engine": unreal.SystemLibrary.get_engine_version(), "samples": [],
          "walk_passed": False, "capture_hz": 12, "rendered": RENDER, "region_grade": GRADE, "surface_pilot": SURFACE}


def position(vector):
    return [round(x, 2) for x in vector.to_tuple()]


WHITEVEIN_MATERIAL_TOLERANCE_CM = 5.0


def whitevein_approach_material(world, rider, move, mine):
    floor = move.get_editor_property("current_floor")
    current = floor.get_editor_property("hit_result").to_tuple()
    component = current[10]
    if component == mine:
        surface = "mine_mesh"
    elif component and component.get_owner() == mine.get_owner():
        if component.component_has_tag("ScalebornArchitectureApproach"):
            surface = "approach_tread"
        elif component.component_has_tag("ScalebornArchitectureRamp"):
            surface = "approach_ramp"
        else:
            return None
    else:
        return None

    capsule = rider.capsule_component
    center = capsule.get_world_location()
    radius = capsule.get_scaled_capsule_radius()
    half_height = capsule.get_scaled_capsule_half_height()
    flat_base = move.get_editor_property("use_flat_base_for_floor_checks")
    geometry = {
        "frame": unreal.SystemLibrary.get_frame_count(),
        "world_seconds": unreal.GameplayStatics.get_time_seconds(world),
        "surface": surface,
        "movement_profile": str(capsule.get_collision_profile_name()),
        "movement_object_type": str(capsule.get_collision_object_type()),
        "movement_response_to_floor_type": str(capsule.get_collision_response_to_channel(
            component.get_collision_object_type())),
        "floor_response_to_pawn": str(component.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)),
        "trace_complex_on_move": capsule.get_editor_property("trace_complex_on_move"),
        "return_material_on_move": capsule.get_editor_property("return_material_on_move"),
        "flat_base_for_floor_checks": flat_base,
        "perch_radius_threshold_cm": move.get_editor_property("perch_radius_threshold"),
        "capsule_center_cm": list(center.to_tuple()),
        "capsule_radius_cm": radius,
        "capsule_half_height_cm": half_height,
        "floor_match": {"status": "unqualified"},
        "probes": {},
    }

    def contact(hit):
        material = hit[8]
        part = hit[10]
        distance = (hit[5] - current[5]).length()
        return {
            "component": part.get_path_name() if part else None,
            "impact_cm": list(hit[5].to_tuple()),
            "physical_material": material.get_path_name() if material else None,
            "blocking": hit[0],
            "initial_overlap": hit[1],
            "distance_cm": distance,
            "same_component": part == component,
            "geometry_passed": hit[0] and not hit[1] and part == component
            and distance <= WHITEVEIN_MATERIAL_TOLERANCE_CM,
        }

    geometry["movement_floor"] = contact(current)
    # UE preserves the sweep's impact point in a merged line-floor result, which
    # cannot witness the line hit's material at that point.
    if (floor.get_editor_property("line_trace") or not floor.get_editor_property("walkable_floor")
            or not geometry["movement_floor"]["geometry_passed"]):
        geometry["floor_match"]["status"] = "movement_floor_not_walkable_sweep"
        return geometry
    gravity = move.get_gravity_direction()
    if (move.get_editor_property("updated_component") != capsule
            or (gravity - unreal.Vector(0, 0, -1)).length() > 0.001
            or capsule.get_collision_object_type() != unreal.CollisionChannel.ECC_PAWN):
        geometry["floor_match"]["status"] = "unsupported_movement_geometry"
        return geometry

    fresh = move.find_floor(center)
    native = fresh.get_editor_property("hit_result").to_tuple()
    geometry["floor_match"] = contact(native)
    if (fresh.get_editor_property("line_trace") or not fresh.get_editor_property("walkable_floor")
            or not geometry["floor_match"]["geometry_passed"]):
        geometry["floor_match"]["status"] = "fresh_floor_mismatch"
        return geometry
    geometry["floor_match"]["status"] = "matched"
    start, end = native[16:18]
    delta = end - start
    if delta.z >= 0 or math.hypot(delta.x, delta.y) > 0.01 or (start - center).length() > 0.01:
        geometry["floor_match"]["status"] = "unsupported_trace_segment"
        return geometry
    # UE 5.9 walks with MaxStepHeight + MAX_FLOOR_DIST + UE_KINDA_SMALL_NUMBER.
    floor_distance = max(2.4, move.get_editor_property("max_step_height") + 2.4001)
    shrink_height = -delta.z - floor_distance
    if math.isclose(shrink_height, 0.1 * (half_height - radius), abs_tol=0.05):
        shape = "primary"
    elif math.isclose(shrink_height, 0.9 * (half_height - radius), abs_tol=0.05):
        shape = "edge_retry"
        radius = max(0.0, radius - 0.1501)
    else:
        geometry["floor_match"]["status"] = "unsupported_sweep_dimensions"
        return geometry
    half_height = max(radius, half_height - shrink_height)
    geometry["probe_sweep"] = {
        "shape": shape, "start_cm": list(start.to_tuple()), "end_cm": list(end.to_tuple()),
        "geometry": "flat_box" if flat_base else "capsule",
        "radius_cm": radius, "half_height_cm": half_height, "profile": "Pawn",
    }
    for name, complex_trace in (("simple", False), ("complex", True)):
        args = ("Pawn", complex_trace, [rider], unreal.DrawDebugTrace.NONE, True)
        if flat_base:
            box = unreal.Vector(radius * 0.707, radius * 0.707, half_height)
            hit = unreal.SystemLibrary.box_trace_single_by_profile(
                world, start, end, box, unreal.Rotator(yaw=-45), *args)
            if not hit:
                hit = unreal.SystemLibrary.box_trace_single_by_profile(
                    world, start, end, box, unreal.Rotator(), *args)
        else:
            hit = unreal.SystemLibrary.capsule_trace_single_by_profile(
                world, start, end, radius, half_height, *args)
        probe = contact(hit.to_tuple()) if hit else {"status": "no_hit"}
        if hit:
            if not probe["geometry_passed"]:
                probe["status"] = "mismatch"
            else:
                probe["status"] = "matched" if probe["physical_material"] else "material_unavailable"
        geometry["probes"][name] = probe
    return geometry


def whitevein_terrain_isolation(world, snow):
    southwest = unreal.ScalebornFabRegions.get_region_center("SouthwestIsland")
    terrain = []
    mountains = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor):
        component = actor.static_mesh_component
        asset = component.static_mesh if component else None
        if not asset:
            continue
        if actor.actor_has_tag("ScalebornReferenceTerrain") and actor.actor_has_tag("SouthwestIsland"):
            terrain.append(component)
        if (actor.get_name() == "StaticMeshActor_91"
                and actor.get_path_name().startswith("/Game/NativeAmericanVillage/Levels/")):
            center, _ = actor.get_actor_bounds(False)
            if math.hypot(center.x - southwest.x, center.y - southwest.y) < 1000.0:
                mountains.append(component)

    def describe(component):
        owner = component.get_owner()
        center, extent, _ = unreal.SystemLibrary.get_component_bounds(component)
        return {
            "actor": owner.get_path_name(),
            "component": component.get_path_name(),
            "mesh": component.static_mesh.get_path_name(),
            "bounds_center_cm": position(center),
            "bounds_extent_cm": position(extent),
            "visible": not owner.get_editor_property("hidden") and component.is_visible(),
        }

    targets = {}
    variants = []
    for label, components in (("southwest_reference_hidden", terrain), ("southwest_vendor_mountain_hidden", mountains)):
        evidence = [describe(component) for component in components]
        targets[label] = {"candidates": evidence}
        if len(components) != 1:
            targets[label]["status"] = "ambiguous" if components else "not_found"
        elif not evidence[0]["visible"]:
            targets[label]["status"] = "hidden_in_baseline"
        else:
            base = components[0]
            hidden = [base] + [layer for layer in snow if layer.get_attach_parent() == base]
            targets[label].update(status="isolated", hidden_components=[describe(component) for component in hidden])
            variants.append((label, hidden))
    return targets, variants


def capture_occlusion(world, capture, texture, variants, *, camera_cut=False):
    for name, hidden, records in variants:
        try:
            for component in hidden:
                capture.hide_component(component)
            if camera_cut:
                capture.set_editor_property("camera_cut_this_frame", True)
            capture.capture_scene()
            yield from frames(2)
            filename = f"occlusion_{name}.png"
            unreal.RenderingLibrary.export_render_target(world, texture, str(DIRECTORY), filename)
            assert (DIRECTORY / filename).stat().st_size, f"Empty capture {filename}"
            records.append({
                "file": filename, "hidden_components": [component.get_path_name() for component in hidden],
            })
        finally:
            capture.clear_hidden_components()


def whitevein_skeletal_isolation(world, capture, texture, isolation):
    threshold_cm = 2000.0
    individual_limit = 6
    paused = unreal.GameplayStatics.is_game_paused(world)
    assert paused or unreal.GameplayStatics.set_game_paused(world, True), "Could not hold the Whitevein skeletal pose"
    try:
        candidates = []
        for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
            if actor.get_editor_property("hidden"):
                continue
            for part in actor.get_components_by_class(unreal.SkinnedMeshComponent):
                asset = part.get_skinned_asset()
                if not asset or not part.is_visible():
                    continue
                center, extent, _ = unreal.SystemLibrary.get_component_bounds(part)
                if max(extent.to_tuple()) < threshold_cm:
                    continue
                rotation = part.get_world_rotation()
                row = {
                    "actor": actor.get_path_name(), "actor_class": actor.get_class().get_path_name(),
                    "component": part.get_path_name(), "mesh": asset.get_path_name(),
                    "bounds_center_cm": position(center), "bounds_extent_cm": position(extent),
                    "world_location_cm": position(part.get_world_location()),
                    "world_rotation_degrees": [rotation.pitch, rotation.yaw, rotation.roll],
                    "world_scale": list(part.get_world_scale().to_tuple()),
                }
                if isinstance(part, unreal.SkeletalMeshComponent):
                    mode = part.get_animation_mode()
                    instance = part.get_anim_instance()
                    row["animation_mode"] = str(mode)
                    row["anim_instance_class"] = instance.get_class().get_path_name() if instance else None
                    if mode == unreal.AnimationMode.ANIMATION_SINGLE_NODE:
                        row["clip_position_seconds"] = part.get_position()
                        row["clip_play_rate"] = part.get_play_rate()
                if hasattr(actor, "get_population_clip"):
                    row["population_id"] = str(actor.get_population_id())
                    row["population_region"] = str(actor.get_population_region())
                    row["population_clip"] = str(actor.get_population_clip())
                candidates.append((part, row))
        candidates.sort(key=lambda item: item[1]["component"])
        individual = 0 < len(candidates) <= individual_limit
        isolation.update(
            pose_world_seconds=unreal.GameplayStatics.get_time_seconds(world),
            minimum_half_extent_cm=threshold_cm,
            individual_capture_limit=individual_limit,
            candidates=[row for _, row in candidates],
            status="no_oversized_candidates" if not candidates else "individual" if individual else "group_only",
        )
        records = isolation["captures"]
        variants = [
            ("skeletal_baseline", [], records),
            ("skeletal_oversized_hidden", [part for part, _ in candidates], records),
        ]
        if individual:
            variants.extend((f"skeletal_{index:02d}_hidden", [part], records)
                            for index, (part, _) in enumerate(candidates, 1))
        yield from capture_occlusion(world, capture, texture, variants, camera_cut=True)
    finally:
        if not paused:
            unreal.GameplayStatics.set_game_paused(world, False)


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
    if WHITEVEIN_APPROACH_MATERIAL:
        REPORT["approach_material_witness"] = {
            "tolerance_cm": WHITEVEIN_MATERIAL_TOLERANCE_CM,
            "profile_scope": "Pawn preset probes corroborate the live floor by point and component. "
                             "They do not reproduce Custom responses or movement-only ignored components.",
            "samples": [],
        }
    for _ in range(walk_time_limit * 160):
        now = unreal.GameplayStatics.get_time_seconds(world)
        here = rider.get_actor_location()
        on_ground = move.is_moving_on_ground()
        if WHITEVEIN_APPROACH_MATERIAL and on_ground:
            evidence = whitevein_approach_material(world, rider, move, mesh)
            if evidence is not None:
                REPORT["approach_material_witness"]["samples"].append(evidence)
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
        occlusion = REPORT["occlusion"]
        captures = [
            ("baseline", [], occlusion["captures"]),
            ("snow_hidden", snow, occlusion["captures"]),
            ("mine_hidden", [mesh], occlusion["captures"]),
        ]
        if WHITEVEIN_TERRAIN_ISOLATION:
            targets, variants = whitevein_terrain_isolation(world, snow)
            isolation = occlusion["terrain_isolation"] = {"targets": targets, "captures": []}
            captures.extend((name, hidden, isolation["captures"]) for name, hidden in variants)
        yield from capture_occlusion(world, capture, texture, captures)
        if WHITEVEIN_SKELETAL_ISOLATION:
            isolation = occlusion["skeletal_isolation"] = {"captures": []}
            yield from whitevein_skeletal_isolation(world, capture, texture, isolation)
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
