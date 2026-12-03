"""Read-only PIE replay of the installed Harbor Plaza–Arena Approach refit."""

import ast
from functools import cache
import json
from math import atan2, degrees, hypot
import os
from pathlib import Path
import re
from stat import FILE_ATTRIBUTE_REPARSE_POINT
import sys
from time import monotonic
import traceback

import unreal


SCRIPTS = Path(__file__).resolve().parent
sys.path.insert(0, str(SCRIPTS))
import southeast_harbor_road_fit as fit


ANIMATION_REPLAY = SCRIPTS / "test_rider_animation_catalog.py"
definitions = [node for node in ast.parse(ANIMATION_REPLAY.read_text(encoding="utf-8-sig")).body
               if isinstance(node, ast.FunctionDef) and node.name in {"frames", "until"}]
assert {node.name for node in definitions} == {"frames", "until"}
exec(compile(ast.Module(definitions, type_ignores=[]), str(ANIMATION_REPLAY), "exec"))

PROFILE = Path(os.environ["SCALEBORN_HARBOR_ROAD_PROFILE"]).resolve()
RUN = os.environ["SCALEBORN_HARBOR_ROAD_RUN"]
SLOT = f"HarborArenaRoad_{RUN}"
SAVED = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())).resolve()
ARENA_REWARD = os.getenv("SCALEBORN_HARBOR_ARENA_REWARD") == "1"
ARENA_PREFLIGHT = os.getenv("SCALEBORN_ARENA_PREFLIGHT_RECEIPT")
CAPTURE_DIR = os.getenv("SCALEBORN_HARBOR_ROAD_CAPTURE_DIR")
RELEASE_REGIONS = ARENA_REWARD or bool(ARENA_PREFLIGHT and CAPTURE_DIR)
FIXTURE_SAVE = "ScalebornInventoryPIE_" + SLOT
PRIMARY = SAVED / "SaveGames" / (FIXTURE_SAVE + ".sav")
OUTPUT = SAVED / "PlanVerification" / f"{SLOT}.json"
APPROVED = Path(os.environ["SCALEBORN_HARBOR_ROAD_APPLIED"])
RESULT = {"passed": False, "finished": False, "stage": "startup"}
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
STATIC = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1]
ARENA_BODY_OBJECTS = [*STATIC, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY3]
REGION = "SoutheastCoast"
ARENA_ENTRY_XY = (6400., -250.)
ARENA_GATE = "/Game/Gladiator_Arena/Mesh/SM_MainEntrance.SM_MainEntrance"


def checkpoint(stage=None):
    if stage is not None:
        RESULT["stage"] = stage
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    pending = OUTPUT.with_suffix(".tmp")
    pending.write_text(json.dumps(RESULT, indent=2), encoding="utf-8")
    pending.replace(OUTPUT)


def assert_no_saves():
    for suffix in ("", "_Previous"):
        assert not unreal.GameplayStatics.does_save_game_exist(FIXTURE_SAVE + suffix, 0)


def verify_arena_fixture_slot(command):
    assert command.count("-ScalebornFixtureSlot=") == 1 and f"-ScalebornFixtureSlot={SLOT}" in command.split()
    assert command.count("-UserDir=") == 1
    for folder in (PROFILE, SAVED, PRIMARY.parent):
        if folder.exists():
            assert folder.resolve() == folder and not (folder.lstat().st_file_attributes & FILE_ATTRIBUTE_REPARSE_POINT), folder
    for suffix in ("", "_Previous", "_Legacy", "_Campaign2", "_Campaign3", "_Campaign2_Previous", "_Campaign3_Previous"):
        candidate = PRIMARY.parent / (FIXTURE_SAVE + suffix + ".sav")
        assert not os.path.lexists(candidate) and not unreal.GameplayStatics.does_save_game_exist(FIXTURE_SAVE + suffix, 0), candidate


def tagged(world, tag):
    return unreal.GameplayStatics.get_all_actors_with_tag(world, tag)


def floor_row(hit, terrain):
    row = hit.to_tuple() if hit else None
    if not row or not row[0] or not row[9] or not row[10]:
        return None
    return {"actor": row[9].get_path_name(), "component": row[10].get_path_name(), "point_cm": fit.xyz(row[5]),
            "normal_z": row[7].z, "expected_floor": row[10] == terrain, "initial_overlap": bool(row[1])}


def distance_to_route(position, points):
    distances = []
    for start, end in zip(points, points[1:]):
        axis = end - start
        t = ((position.x - start.x) * axis.x + (position.y - start.y) * axis.y) / (axis.x ** 2 + axis.y ** 2)
        center = start + axis * min(1., max(0., t))
        distances.append(hypot(position.x - center.x, position.y - center.y))
    return min(distances)


def walk_branch(world, rider, player, movement, terrain, points):
    deadline = monotonic() + 60.
    end_sim = unreal.GameplayStatics.get_time_seconds(world) + 22.
    samples = []
    waypoint = 1
    allowed = fit.WIDTH * .5 - rider.capsule_component.get_scaled_capsule_radius()
    player.simulate_key("W", True)
    try:
        while monotonic() < deadline and unreal.GameplayStatics.get_time_seconds(world) < end_sim:
            position = rider.get_actor_location()
            current_floor = movement.get_editor_property("current_floor").get_editor_property("hit_result")
            sample = {"position_cm": fit.xyz(position), "grounded": movement.is_moving_on_ground(),
                      "waypoint": waypoint, "offset_cm": distance_to_route(position, points), "floor": floor_row(current_floor, terrain)}
            samples.append(sample)
            if (not sample["grounded"] or not sample["floor"] or not sample["floor"]["expected_floor"]
                    or sample["offset_cm"] > allowed):
                return samples, False
            target = points[waypoint]
            if hypot(target.x - position.x, target.y - position.y) <= 40.:
                if waypoint == len(points) - 1:
                    return samples, True
                waypoint += 1
                target = points[waypoint]
            player.set_control_rotation(unreal.Rotator(yaw=degrees(atan2(target.y - position.y, target.x - position.x))))
            yield from frames(1)
    finally:
        player.simulate_key("W", False)
        movement.stop_movement_immediately()
    return samples, False


def arena_sweep(world, rider, terrain, start, end):
    capsule = rider.capsule_component
    hit = unreal.SystemLibrary.capsule_trace_single_for_objects(
        world, start, end, capsule.get_scaled_capsule_radius(), capsule.get_scaled_capsule_half_height(),
        ARENA_BODY_OBJECTS, False, [rider], unreal.DrawDebugTrace.NONE, False)
    row = floor_row(hit, terrain)
    if row:
        values = hit.to_tuple()
        actor, component = values[9], values[10]
        response = component.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)
        mesh = component.static_mesh if isinstance(component, unreal.StaticMeshComponent) else None
        row.update(label=actor.get_actor_label(), actor_class=actor.get_class().get_name(),
                   mesh=mesh.get_path_name() if mesh else None, blocks_pawn=response == type(response).ECR_BLOCK)
    return row


def gate_body_projection(component, approach, axis, side, floor_z, radius, half_height):
    vertices, faces = fit.render_mesh(component.static_mesh)
    transform = component.get_world_transform()
    points = [transform.transform_location(vertex) - approach for vertex in vertices]
    projected = [unreal.Vector(point.dot(side), point.z + approach.z - floor_z, point.dot(axis)) for point in points]
    surface = fit.HeightMesh(projected, faces)
    rays = []
    for offset in (-radius, -.5 * radius, 0., .5 * radius, radius):
        for fraction in (.16, .33, .50, .67, .83):
            height = 3. + 2. * half_height * fraction
            rays.append({"lateral_cm": offset, "height_above_floor_cm": height,
                         "last_gate_triangle_distance_cm": surface.top(offset, height)})
    return {"vertices": len(vertices), "triangles": len(faces), "render_component_visible": component.is_visible(),
            "vertex_along_range_cm": [min(point.z for point in projected), max(point.z for point in projected)],
            "vertex_vertical_range_cm": [min(point.y for point in projected), max(point.y for point in projected)],
            "expected_capsule_envelope_rays": rays,
            "intersecting_rays": sum(row["last_gate_triangle_distance_cm"] is not None for row in rays)}


def walk_arena_entry(world, origin, rider, player, movement, terrain, approach_actor, previous_position):
    entry, = tagged(world, "ScalebornSoutheastArenaEntryMarker")
    gate, = tagged(world, "ScalebornSoutheastArenaArchitecture")
    assert entry.get_outer() == gate.get_outer() == approach_actor.get_outer()
    component = gate.static_mesh_component
    assert gate.get_actor_label() == "Arena walk-in entrance" and component.static_mesh.get_path_name() == ARENA_GATE
    assert not component.is_collision_enabled() and str(component.get_collision_profile_name()) == "NoCollision"
    approach, finish = approach_actor.get_actor_location(), entry.get_actor_location()
    assert hypot(finish.x - origin.x - ARENA_ENTRY_XY[0], finish.y - origin.y - ARENA_ENTRY_XY[1]) < 1.
    length = hypot(finish.x - approach.x, finish.y - approach.y)
    assert abs(length - 1240.) < 1.
    axis = unreal.Vector((finish.x - approach.x) / length, (finish.y - approach.y) / length, 0.)
    side = unreal.Vector(-axis.y, axis.x, 0.)
    gate_position = gate.get_actor_location()
    gate_plane = (gate_position - approach).dot(axis)
    assert 0. < gate_plane < length and abs((gate_position - approach).dot(side)) < 1.
    bounds_center, bounds_extent = gate.get_actor_bounds(False)
    radius = rider.capsule_component.get_scaled_capsule_radius()
    half_height = rider.capsule_component.get_scaled_capsule_half_height()
    center_before = rider.get_actor_location()
    assert (center_before - unreal.Vector(*previous_position)).length() < .1
    data = RESULT["arena_entry"] = {"approach_marker": approach_actor.get_path_name(), "entry_marker": entry.get_path_name(),
                                   "start_cm": fit.xyz(center_before), "target_cm": fit.xyz(finish), "target_distance_cm": length,
                                   "gate": {"actor": gate.get_path_name(), "mesh": ARENA_GATE, "collision": "NoCollision",
                                            "position_cm": fit.xyz(gate_position), "distance_from_approach_cm": gate_plane,
                                            "bounds_center_cm": fit.xyz(bounds_center), "bounds_extent_cm": fit.xyz(bounds_extent)},
                                   "preflight": []}

    def at_floor(point):
        at = unreal.Vector(point.x, point.y, origin.z)
        trace = unreal.SystemLibrary.line_trace_single_for_objects(
            world, at + unreal.Vector(0., 0., 1800.), at + unreal.Vector(0., 0., 950.),
            STATIC, True, [rider], unreal.DrawDebugTrace.NONE, False)
        return floor_row(trace, terrain)

    for lateral in (-radius, 0., radius):
        for along in range(0, 1241, 80):
            a = approach + axis * along + side * lateral
            b = approach + axis * min(length, along + 80.) + side * lateral
            beneath, ahead = at_floor(a), at_floor(b)
            sweep = None
            if beneath and ahead:
                an = unreal.Vector(*beneath["point_cm"]) + unreal.Vector(0., 0., half_height + 3.)
                bn = unreal.Vector(*ahead["point_cm"]) + unreal.Vector(0., 0., half_height + 3.)
                sweep = arena_sweep(world, rider, terrain, an, bn)
            data["preflight"].append({"along_cm": along, "lateral_cm": lateral, "floor": beneath,
                                      "forward_floor": ahead, "sweep": sweep})
    gate_floor = at_floor(approach + axis * gate_plane)
    data["gate"]["support"] = gate_floor
    data["gate"]["bounds_top_relative_to_floor_cm"] = (bounds_center.z + bounds_extent.z - gate_floor["point_cm"][2]
                                                      if gate_floor else None)
    if gate_floor and gate_floor["expected_floor"]:
        data["gate"]["body_projection"] = gate_body_projection(
            component, approach, axis, side, gate_floor["point_cm"][2], radius, half_height)
    checkpoint("surveyed_arena_gate_and_capsule_lanes")

    samples, reached = yield from walk_branch(world, rider, player, movement, terrain, (approach, finish))
    last = rider.get_actor_location()
    across_gate = (last - approach).dot(axis) > gate_plane + radius
    data.update(samples=samples, reached=reached, actual_capsule_crossed_gate=across_gate,
                end_distance_cm=hypot(last.x - finish.x, last.y - finish.y))
    if not reached:
        data["actual_stop_forward_sweep"] = arena_sweep(world, rider, terrain, last, last + axis * 120.)
    checkpoint("walked_to_actual_arena_entry")
    assert reached and across_gate and samples, "Grounded rider could not pass the authored gate to Arena Entry"


def capture_grounded_views(world, rider, player, movement, terrain, origin, ground, folder):
    project_saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "Saved/PlanVerification"
    mode = "ArenaPreview" if ARENA_PREFLIGHT else "Replay"
    assert folder.parent == project_saved.resolve() and folder.name == f"ScalebornHarborArenaRoad-{mode}-{RUN}-frames"
    assert not folder.exists()
    folder.mkdir()
    start, turn, finish = fit.POINTS
    harbor_yaw = atan2(turn[1] - start[1], turn[0] - start[0])
    arena_yaw = atan2(finish[1] - turn[1], finish[0] - turn[0])
    views = [
        ("harbor_cobblestones", fit.xy_on_axis(start, harbor_yaw, 390., 0.), turn),
        ("turning_junction", fit.xy_on_axis(turn, harbor_yaw, -210., 65.), fit.xy_on_axis(turn, arena_yaw, 130., 0.)),
        ("arena_approach", fit.xy_on_axis(finish, arena_yaw, -430., -45.), finish),
    ]
    if ARENA_PREFLIGHT:
        views.extend((("arena_portal", (6400., -1230.), (6400., 400.)),
                      ("arena_sand_and_inner_trim", (6470., 290.), (6920., 2000.))))
    selected_view = os.getenv("SCALEBORN_ARENA_CAPTURE_VIEW")
    if selected_view:
        assert ARENA_PREFLIGHT and selected_view in {view[0] for view in views}
        views = [view for view in views if view[0] == selected_view]
        RESULT["requested_rendered_view"] = selected_view
    camera = unreal.GameplayStatics.get_player_camera_manager(world, 0)
    half_height = rider.capsule_component.get_scaled_capsule_half_height()
    RESULT["rendered_views"] = []
    for name, (x, y), target in views:
        camera_yaw = degrees(atan2(target[1] - y, target[0] - x))
        facing = unreal.Rotator(yaw=camera_yaw)
        point = origin + unreal.Vector(x, y, ground(x, y) + half_height + 12.)
        movement.stop_movement_immediately()
        assert rider.teleport(point, facing), name
        player.set_control_rotation(unreal.Rotator(pitch=-27., yaw=camera_yaw))
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, f"Scarlett did not ground for {name}", 16)
        yield from frames(24)
        current_floor = movement.get_editor_property("current_floor").get_editor_property("hit_result")
        floor = floor_row(current_floor, terrain)
        assert movement.is_moving_on_ground() and floor and floor["expected_floor"], (name, floor)
        if name == "harbor_cobblestones" and os.getenv("SCALEBORN_ARENA_RENDER_SURVEY") == "1":
            survey = Path(os.environ["TEMP"]) / f"ScalebornArenaMatchedSurvey-{RUN}" / "harbor.json"
            survey.parent.mkdir()
            unreal.SystemLibrary.execute_console_command(world, f'scaleborn.ArenaEditorRenderSurvey "{survey.as_posix()}"', player)
            assert survey.is_file(), "The harbor render survey did not produce a receipt"
            RESULT["harbor_render_survey"] = str(survey)
        out = folder / f"{name}.png"
        resolution = "960x540" if os.getenv("SCALEBORN_ARENA_COMPACT_RENDER") == "1" else "1280x720"
        unreal.SystemLibrary.execute_console_command(world, f'HighResShot {resolution} filename="{out.as_posix()}"', player)
        yield from until(lambda: out.is_file() and out.stat().st_size > 0, f"PIE did not capture {name}", 25)
        view = camera.get_camera_rotation()
        RESULT["rendered_views"].append({"image": str(out), "rider_position_cm": fit.xyz(rider.get_actor_location()),
                                         "reference_floor": floor, "camera_position_cm": fit.xyz(camera.get_camera_location()),
                                         "camera_rotation_deg": [view.pitch, view.yaw, view.roll],
                                         "camera_fov_deg": camera.get_fov_angle()})
        checkpoint("captured_grounded_road_view")


def run():
    assert PROFILE.parent == Path(os.environ["TEMP"]).resolve() and SAVED == PROFILE / "Saved"
    assert re.fullmatch(r"Scaleborn(?:HarborArenaRoad|SoutheastPierReload)-[a-f0-9]{8}", PROFILE.name)
    assert re.fullmatch(r"[a-f0-9]{8}", RUN) and not OUTPUT.exists()
    cmd = unreal.SystemLibrary.get_command_line()
    assert f"-ScalebornFixtureSlot={SLOT}" in cmd and "]:bAutoStart=False" in cmd
    assert_no_saves()
    if ARENA_REWARD or ARENA_PREFLIGHT:
        verify_arena_fixture_slot(cmd)
    if ARENA_REWARD:
        import southeast_arena_reward as arena_reward
    approved = json.loads(APPROVED.read_text(encoding="utf-8"))
    assert approved["operation"] in ("Apply", "ArenaRoadPreservation") and approved["passed"] and approved["qualified"]
    if approved["operation"] == "ArenaRoadPreservation":
        from southeast_arena_road_receipt import validate as validate_arena_road_receipt
        validate_arena_road_receipt(Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())), APPROVED)
    assert approved["map_after_sha256"] == os.environ["SCALEBORN_HARBOR_ROAD_MAP_SHA256"]
    poses = approved["fit"]["chosen"]["poses"]
    RESULT.update(profile=str(PROFILE), fixture_slot=SLOT, approved_map_sha256=approved["map_after_sha256"])
    checkpoint("profile_and_approved_map")

    if ARENA_PREFLIGHT:
        import southeast_arena_authoring as arena_authoring
        prepared = arena_authoring.prepare(LEVELS, approved, Path(os.environ["SCALEBORN_ARENA_DRY_FIT"]),
                                            Path(ARENA_PREFLIGHT), RESULT)
        checkpoint("arena_preview_matched_editor_scope")
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "Pirate Beach PIE did not start", 105)
    world = EDITOR.get_game_world()
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No local player controller", 45)
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player.get_controlled_pawn() and unreal.GameplayStatics.get_time_seconds(world) > 1.25,
                     "Scarlett did not settle before streaming", 65)
    rider = player.get_controlled_pawn()
    if ARENA_REWARD:
        arena_epoch = RESULT["arena_reward"] = {"passed": False}
        yield from arena_reward.seed_slot(player, rider, FIXTURE_SAVE, PRIMARY, arena_epoch, checkpoint)
    rider.set_editor_property("can_be_damaged", False)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    origin = regions.get_region_center(REGION)
    assert (origin - fit.southeast_origin()).length() < .02, fit.xyz(origin)
    movement.stop_movement_immediately()
    movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
    assert rider.set_actor_location(origin + unreal.Vector(0., 65000., 5500.), False, True)
    checkpoint("seaward_stream_requested")
    yield from until(lambda: regions.is_region_visible(REGION), "Southeast Coast did not stream", 145)
    ready = unreal.GameplayStatics.get_time_seconds(world)
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) > ready + 1., "Southeast preparation did not settle", 22)
    dedicated, = tagged(world, "ScalebornSoutheastTerrain")
    harbor, = tagged(world, "ScalebornSoutheastHarborMarker")
    approach, = tagged(world, "ScalebornSoutheastArenaApproachMarker")
    replacement, = [actor for actor in tagged(world, "ScalebornReferenceTerrain") if actor.actor_has_tag("MedievalKingdom")]
    terrain = replacement.static_mesh_component
    assert terrain.static_mesh.get_path_name() == fit.TERRAIN and terrain.is_collision_enabled()
    assert not dedicated.static_mesh_component.is_collision_enabled()
    if ARENA_PREFLIGHT:
        arena_authoring.stage(world, rider, origin, terrain, prepared, RESULT)
        if os.getenv("SCALEBORN_ARENA_SERIAL_COMPILATION") == "1":
            cvars = {
                "StaticMeshCompilationMaxConcurrency": "Editor.AsyncStaticMeshCompilationMaxConcurrency",
                "TextureCompilationMaxConcurrency": "Editor.AsyncTextureCompilationMaxConcurrency",
                "StaticMeshPlayInEditorMode": "Editor.AsyncStaticMeshPlayInEditorMode",
            }
            RESULT["effective_loader_settings"] = {
                key: unreal.SystemLibrary.get_console_variable_int_value(name) for key, name in cvars.items()}
            assert RESULT["effective_loader_settings"] == {"StaticMeshCompilationMaxConcurrency": 1,
                "TextureCompilationMaxConcurrency": 1, "StaticMeshPlayInEditorMode": 0}, RESULT["effective_loader_settings"]
        checkpoint("arena_preview_fitted_streamed_roles")
    available = [actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor)
                 if actor.get_outer() == dedicated.get_outer()]
    all_tiles, chosen = fit.paving_at(available, origin, expect_original=False)
    geometry = fit.render_mesh(chosen[0].static_mesh_component.static_mesh)
    material = fit.material_provenance(chosen[0].static_mesh_component.get_material(0))
    assert material == approved["fit"]["material"]
    front_sign = 0 if material["two_sided"] else approved["fit"]["upward_render_winding_sign"]
    surfaces = []
    panel_states = []
    for actor in chosen:
        state = fit.actor_state(actor)
        expected = poses[actor.get_name()]
        position = actor.get_actor_location() - origin
        assert (position - unreal.Vector(*expected["position_cm"])).length() < .03
        for key in ("rotation_deg", "scale"):
            assert max(abs(a - b) for a, b in zip(state[key], expected[key])) < .015, (actor.get_name(), key)
        component = actor.static_mesh_component
        assert (component.get_world_transform().translation - actor.get_actor_location()).length() < .01
        component_pose = (position, component.get_world_rotation(), component.get_world_scale())
        surfaces.append(fit.panel_surface(geometry, component_pose, front_sign))
        panel_states.append(state)
    RESULT.update(installed_panels=panel_states, authored_tile_count=len(all_tiles), terrain=terrain.get_path_name(), material=material)
    checkpoint("nine_exact_streamed_visual_panels")

    @cache
    def ground(x, y):
        point = origin + unreal.Vector(x, y, 0.)
        hit = unreal.SystemLibrary.line_trace_single_for_objects(
            world, point + unreal.Vector(0., 0., 1900.), point + unreal.Vector(0., 0., 950.),
            STATIC, True, [rider], unreal.DrawDebugTrace.NONE, False)
        row = floor_row(hit, terrain)
        assert row and row["expected_floor"] and row["normal_z"] > .82 and not row["initial_overlap"], (x, y, row)
        return row["point_cm"][2] - origin.z

    panel_probes = fit.check_panels(ground, surfaces)
    seam_probes = fit.check_junctions(ground, surfaces)
    quality = fit.quality(panel_probes, seam_probes)
    RESULT.update(live_panel_probes=panel_probes, live_junction_probes=seam_probes, live_quality=quality,
                  distinct_live_ground_points=ground.cache_info().currsize)
    checkpoint("live_visible_paving_and_junctions")

    points = (harbor.get_actor_location(), origin + unreal.Vector(*fit.POINTS[1], 0.), approach.get_actor_location())
    for point, (x, y) in zip(points, fit.POINTS):
        assert hypot(point.x - origin.x - x, point.y - origin.y - y) < 1.
    start, turn, finish = points
    heading = turn - start
    facing = unreal.Rotator(yaw=degrees(atan2(heading.y, heading.x)))
    ground_z = ground(start.x - origin.x, start.y - origin.y) + origin.z
    start = unreal.Vector(start.x, start.y, ground_z + rider.capsule_component.get_scaled_capsule_half_height() + 12.)
    assert rider.teleport(start, facing)
    player.set_control_rotation(facing)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield from until(movement.is_moving_on_ground, "Scarlett did not settle on Harbor Plaza", 12)
    samples, reached = yield from walk_branch(world, rider, player, movement, terrain, points)
    distance = sum(hypot(a["position_cm"][0] - b["position_cm"][0], a["position_cm"][1] - b["position_cm"][1])
                   for a, b in zip(samples, samples[1:]))
    panels_crossed = [any(surface.top(row["position_cm"][0] - origin.x, row["position_cm"][1] - origin.y) is not None
                          for row in samples) for surface in surfaces]
    RESULT.update(walk_samples=samples, reached_arena_approach=reached, horizontal_walk_cm=distance,
                  end_distance_cm=hypot(finish.x - rider.get_actor_location().x, finish.y - rider.get_actor_location().y),
                  panels_crossed=panels_crossed)
    checkpoint("walked_on_native_terrain")
    assert quality["qualified"] and reached and distance > 2500. and all(panels_crossed)
    RESULT["grounded_replay_passed"] = True
    if ARENA_REWARD or ARENA_PREFLIGHT or os.getenv("SCALEBORN_HARBOR_ROAD_CONTINUE") == "1":
        yield from walk_arena_entry(world, origin, rider, player, movement, terrain, approach, samples[-1]["position_cm"])
    if ARENA_PREFLIGHT:
        entry = RESULT["arena_entry"]
        assert entry["gate"]["body_projection"]["intersecting_rays"] == 0
        assert all(row["floor"] and row["floor"]["expected_floor"] and row["forward_floor"]
                   and row["forward_floor"]["expected_floor"]
                   and (not row["sweep"] or row["sweep"]["expected_floor"] or not row["sweep"]["blocks_pawn"])
                   for row in entry["preflight"]), "Candidate obstructed the authenticated arena entrance lane"
        arena_authoring.verify_packages(prepared, RESULT)
    if ARENA_REWARD:
        entry, = tagged(world, "ScalebornSoutheastArenaEntryMarker")
        yield from arena_reward.run_reward(world, rider, player, movement, terrain, entry, arena_epoch, checkpoint, PRIMARY)
    if CAPTURE_DIR:
        yield from capture_grounded_views(world, rider, player, movement, terrain, origin, ground,
                                         Path(CAPTURE_DIR).resolve())
    if RELEASE_REGIONS:
        # Drop the streaming source before ending PIE. Otherwise teardown can
        # synchronously finish loading the still-requested CastleTown levels.
        player.call_method("UnPossess")
        assert player.get_controlled_pawn() is None
        streamed_regions = (REGION, "MedievalKingdom")
        yield from until(
            lambda: all(regions.get_streaming_status(name) == "out of range" for name in streamed_regions),
            "The Arena fixture did not unload its streamed regions", 75,
        )
        RESULT["streamed_regions_released"] = list(streamed_regions)
    if not ARENA_REWARD:
        assert_no_saves()
    if ARENA_PREFLIGHT:
        verify_arena_fixture_slot(cmd)
    RESULT["passed"] = True


def step(_delta):
    global WAITING_FOR_PIE_SHUTDOWN
    if WAITING_FOR_PIE_SHUTDOWN:
        if LEVELS.is_in_play_in_editor():
            return
        unreal.unregister_slate_post_tick_callback(HANDLE)
        unreal.SystemLibrary.quit_editor()
        return
    try:
        next(SEQUENCE)
        return
    except StopIteration:
        pass
    except Exception:
        RESULT["error"] = traceback.format_exc()
        unreal.log_error(RESULT["error"])
    RESULT["finished"] = True
    checkpoint()
    if RELEASE_REGIONS:
        # Let the editor finish destroying the streamed PIE world before requesting application exit.
        WAITING_FOR_PIE_SHUTDOWN = True
        LEVELS.editor_request_end_play()
        return
    unreal.unregister_slate_post_tick_callback(HANDLE)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
WAITING_FOR_PIE_SHUTDOWN = False
SEQUENCE = run()
HANDLE = unreal.register_slate_post_tick_callback(step)
