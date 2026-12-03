"""Seat the reviewed Southeast arena in an isolated PIE world for authoring review."""

import hashlib
import json
from math import cos, radians, sin
from pathlib import Path

import unreal

import preflight_southeast_arena_assembly as preflight
import southeast_harbor_road_fit as coast
import southeast_arena_apply_guard as apply_guard


OPENING = ("opening_shield", "opening_charger", "opening_archer")
SITES = ("outer_approach", "inside_entry", "trial", "reinforcement_shield", "reinforcement_charger", "reward_post")
SECTORS = (*range(10, 18), *range(9))
CENTER = preflight.ARENA_CENTER
FIRST_ANGLE = 280.
WALL_SEAT = 1214.
STONE_TOP = WALL_SEAT + 3.
STONE_U_PER_DEGREE = .1
STONE_BASE_V = -.00489
STONE_V_PER_CM = .001616


def prepare(levels, approved, dry_path, receipt_path, report):
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
    dry = json.loads(dry_path.read_text(encoding="utf-8"))
    accepted = json.loads(receipt_path.read_text(encoding="utf-8"))
    before = coast.digest(coast.package_path(project, coast.MAP))
    assert accepted["operation"] == "ArenaPreflight" and accepted["passed"] and accepted["finished"]
    assert before == dry["map_sha256"] == approved["map_after_sha256"]
    assert before == accepted["map_before_sha256"] == accepted["map_after_sha256"]
    assert coast.digest(dry_path) == accepted["dry_fit_sha256"]
    report.update(operation="ArenaPreview", map_before_sha256=before, preflight_sha256=coast.digest(receipt_path))

    assert levels.load_level(coast.MAP), coast.MAP
    scene = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    actors, rows = preflight.scoped_actors(scene, dry)
    protected = preflight.protected(scene, actors, approved)
    for key in ("actor_count", "actor_sha256", "original_road_actor_count", "retained_road_poses"):
        assert protected[key] == accepted["protected"][key], key
    assert protected["actor_count"] == 1805 and len(protected["retained_road_poses"]) == 9
    references = preflight.trial_references(actors)
    assert references == accepted["trial_references"]
    assets, terrain = preflight.materials_and_inputs(project, actors, rows, dry)
    assert assets == accepted["asset_sha256"] and terrain == accepted["terrain_sha256"]
    assert rows == accepted["arena_actors"]
    assert preflight.no_save_candidate(project, actors, dry) == accepted["no_save_candidate"]

    report.update(preview_script_sha256={name: coast.digest(project / "Scripts" / name) for name in apply_guard.SCRIPTS},
                  editor_protection={key: protected[key] for key in ("actor_count", "actor_sha256", "retained_road_poses")},
                  trial_editor_references=references, source_asset_sha256=assets, source_terrain_sha256=terrain)
    return project, dry, accepted


def actor_fingerprint(actors):
    rows = sorted((preflight.actor_row(actor) for actor in actors), key=lambda row: row["path"])
    payload = json.dumps(rows, sort_keys=True, separators=(",", ":")).encode()
    return {"actor_count": len(rows), "actor_sha256": hashlib.sha256(payload).hexdigest().upper()}


def streamed_actors(world, level):
    return [actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
            if actor.get_outer() == level]


def streamed_roles(scene, origin, accepted):
    by_name = {actor.get_name(): actor for actor in scene}
    assert len(by_name) == len(scene)
    selected = {}
    for role, expected in accepted["arena_actors"].items():
        actor = by_name[expected["name"]]
        observed = preflight.actor_row(actor)
        assert all(observed[key] == expected[key] for key in ("label", "class")), role
        assert not observed["parent"] and not expected["parent"], role
        assert set(expected["tags"]).issubset(observed["tags"]), (role, observed["tags"])
        if "mesh" in expected:
            for key in ("mesh", "materials", "collision_profile", "collision_enabled"):
                assert observed[key] == expected[key], (role, key, observed[key], expected[key])
        if role not in OPENING:  # The native sentries can already be simulating in PIE.
            assert preflight.same_vector(coast.xyz(actor.get_actor_location() - origin), expected["pose"]["location_cm"]), role
            assert preflight.same_vector(observed["pose"]["quat_xyzw"], expected["pose"]["quat_xyzw"], .0001), role
            assert preflight.same_vector(observed["pose"]["scale"], expected["pose"]["scale"], .0001), role
        selected[role] = actor
    assert len(selected) == len(set(selected.values())) == 55
    return selected


def floor_mesh(source, origin, ground, accepted):
    component = source.static_mesh_component
    asset = component.static_mesh
    sections = accepted["arena_actors"]["sand_floor"]["lod0_material_sections"]
    assert len(sections) == 1 and sections[0]["material"].endswith(".MI_Sand")
    sand = component.get_material(sections[0]["slot_index"])
    lod = unreal.GeometryScriptMeshReadLOD(lod_type=unreal.GeometryScriptLODType.RENDER_DATA, lod_index=0)
    mesh, result = unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh_v2(
        asset, unreal.DynamicMesh(), unreal.GeometryScriptCopyMeshFromAssetOptions(), lod)
    assert result == unreal.GeometryScriptOutcomePins.SUCCESS, asset
    query, lists = unreal.GeometryScript_MeshQueries, unreal.GeometryScript_List
    _, positions, gaps = query.get_all_vertex_positions(mesh, False)
    _, triangles, triangle_gaps = query.get_all_triangle_indices(mesh, False)
    assert not gaps and not triangle_gaps and query.get_num_uv_sets(mesh) > 0
    pose = component.get_world_transform()
    points = [pose.transform_location(vertex) - origin for vertex in lists.convert_vector_list_to_array(positions)]
    assert len(points) == 10937 and len(lists.convert_triangle_list_to_array(triangles)) == 21256
    middle = .5 * (min(point.z for point in points) + max(point.z for point in points))
    points = [unreal.Vector(point.x, point.y, ground(point.x, point.y) + 1.5 + (point.z - middle) * .25)
              for point in points]
    unreal.GeometryScript_MeshEdits.set_all_mesh_vertex_positions(mesh, lists.convert_array_to_vector_list(points))
    unreal.GeometryScript_Normals.recompute_normals(mesh, unreal.GeometryScriptCalculateNormalsOptions())
    # The only original render section uses sand. Bind its existing material to the transient component's slot zero.
    zero_ids = lists.convert_array_to_index_list([0] * 21256)
    set_ids = getattr(unreal.GeometryScript_Materials, "set_all_triangle_material_i_ds", None)
    (set_ids or unreal.GeometryScript_Materials.set_all_triangle_material_ids)(mesh, zero_ids)
    return mesh, sand, {"source_vertex_count": len(points), "source_triangle_count": 21256,
                       "uv_channels": query.get_num_uv_sets(mesh), "active_material": sand.get_path_name(),
                       "certified_source_drape": accepted["no_save_candidate"]["roles"]["sand_floor"]["drape"]}


def wall_rails(candidate, ring, ground):
    extent = [candidate["roles"][f"{ring}_wall_{sector:02}"]["foundation"] for sector in SECTORS]
    # Shared rail at each adjoining wall. Inset the trim by 2 cm at both edges of the overlap.
    starts = [extent[0]["start_radius_range_cm"]]
    for left, right in zip(extent, extent[1:]):
        a, b = left["finish_radius_range_cm"], right["start_radius_range_cm"]
        starts.append((max(a[0], b[0]), min(a[1], b[1])))
    starts.append(extent[-1]["finish_radius_range_cm"])
    assert all(outer - inner > 120. for inner, outer in starts), (ring, starts)

    rails = []
    for span, (start, finish) in enumerate(zip(starts, starts[1:])):
        for step in range(20 + int(span == len(SECTORS) - 1)):
            fraction = step / 20.
            inner = start[0] + (finish[0] - start[0]) * fraction + 2.
            outer = start[1] + (finish[1] - start[1]) * fraction - 2.
            offset = 20. * span + step
            angle = radians(FIRST_ANGLE + offset)
            direction = unreal.Vector(cos(angle), sin(angle), 0.)
            center = unreal.Vector(*CENTER, 0.)
            tops = [center + direction * radius + unreal.Vector(0., 0., STONE_TOP) for radius in (inner, outer)]
            bottoms = [unreal.Vector(point.x, point.y, min(STONE_TOP - 1., ground(point.x, point.y) - 8.)) for point in tops]
            rails.append((offset, direction, tops, bottoms))
    return rails


def stone_footing(candidate, ring, ground):
    rails = wall_rails(candidate, ring, ground)
    vertices, normals, uvs, triangles = [], [], [], []

    def quad(corners, desired_normal, chart):
        a, b, c, d = range(len(vertices), len(vertices) + 4)
        first, second, third, _ = corners
        # Unreal's render front uses the cross product in the reverse order from mathematical CCW.
        normal = (third - first).cross(second - first)
        assert normal.length() > .1, (ring, corners)
        if normal.dot(desired_normal) < 0.:
            normal = -normal
            triangles.extend((unreal.IntVector(a, c, b), unreal.IntVector(a, d, c)))
        else:
            triangles.extend((unreal.IntVector(a, b, c), unreal.IntVector(a, c, d)))
        vertices.extend(corners)
        normals.extend([normal / normal.length()] * 4)
        uvs.extend(unreal.Vector2D(u, v) for u, v in chart)

    def v(point):
        return STONE_BASE_V + (WALL_SEAT - point.z) * STONE_V_PER_CM

    midpoint_embed = []
    for (u0, radial0, top0, bed0), (u1, radial1, top1, bed1) in zip(rails, rails[1:]):
        for side, outward in enumerate((-1., 1.)):
            corners = (top0[side], top1[side], bed1[side], bed0[side])
            chart = [(u * STONE_U_PER_DEGREE, v(point)) for u, point in zip((u0, u1, u1, u0), corners)]
            quad(corners, (radial0 + radial1) * outward, chart)
            midpoint = (bed0[side] + bed1[side]) * .5
            midpoint_embed.append(ground(midpoint.x, midpoint.y) - midpoint.z)
        chart = [(u * STONE_U_PER_DEGREE, v) for u, v in ((u0, 0.), (u1, 0.), (u1, .19), (u0, .19))]
        quad((top0[0], top1[0], top1[1], top0[1]), unreal.Vector(0., 0., 1.), chart)
        quad((bed0[0], bed1[0], bed1[1], bed0[1]), unreal.Vector(0., 0., -1.), chart)
    for rail, outward in ((rails[0], -1.), (rails[-1], 1.)):
        _, radial, top, bed = rail
        end_u = (top[1] - top[0]).length() * STONE_V_PER_CM
        quad((*top, bed[1], bed[0]), unreal.Vector(-radial.y, radial.x, 0.) * outward,
             [(0., v(top[0])), (end_u, v(top[1])), (end_u, v(bed[1])), (0., v(bed[0]))])
    assert min(midpoint_embed) >= 0., (ring, min(midpoint_embed))
    buffers = unreal.GeometryScriptSimpleMeshBuffers(vertices=vertices, normals=normals, uv0=uvs, triangles=triangles)
    mesh = unreal.DynamicMesh()
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers)
    report = {"angular_range_deg": [FIRST_ANGLE, FIRST_ANGLE + rails[-1][0]], "sector_joins": len(SECTORS) - 1,
              "closed_sections": len(rails), "triangles": len(triangles), "top_cm": STONE_TOP,
              "minimum_side_terrain_embed_cm": min(midpoint_embed),
              "largest_foundation_height_cm": max(STONE_TOP - point.z for _, _, _, bed in rails for point in bed),
              "uv_source": {"u_repeats_per_20_degrees": 2., "base_v": STONE_BASE_V, "v_per_cm": STONE_V_PER_CM}}
    return mesh, rails, report


def spawn_preview_mesh(world, owner, origin, mesh, material, role, collision):
    tag = "ScalebornArenaPreview_" + role
    assert not unreal.GameplayStatics.get_all_actors_with_tag(world, tag)
    pose = unreal.Transform(origin, unreal.Rotator(), unreal.Vector(1., 1., 1.))
    statics = unreal.get_default_object(unreal.GameplayStatics)
    mode = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
    actor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
        world, unreal.DynamicMeshActor.static_class(), pose, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, owner, mode))
    assert actor
    statics.call_method("FinishSpawningActor", args=(actor, pose, mode))
    assert actor.get_outer() == owner.get_outer(), (actor, owner)
    actor.tags = [tag]
    component = actor.get_dynamic_mesh_component()
    component.set_dynamic_mesh(mesh)
    component.set_tangents_type(unreal.DynamicMeshComponentTangentsMode.AUTO_CALCULATED)
    component.set_material(0, material)
    if collision == "BlockAll":
        component.set_complex_as_simple_collision_enabled(True, True)
    component.set_collision_profile_name(collision)
    assert component.is_collision_enabled() == (collision == "BlockAll") and component.get_material(0) == material
    assert str(component.get_collision_profile_name()) == collision
    return actor


def inspect_trim_collision(world, rider, origin, actor, rails, ground, terrain, data):
    component = actor.get_dynamic_mesh_component()
    response = component.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)
    assert response == type(response).ECR_BLOCK
    center, extent, radius = unreal.SystemLibrary.get_component_bounds(component)
    diagnostics = data["collision_diagnostics"] = {
        "bounds_center_cm": coast.xyz(center), "bounds_extent_cm": coast.xyz(extent), "bounds_radius_cm": radius,
        "profile": str(component.get_collision_profile_name()), "collision_enabled": component.is_collision_enabled(),
        "object_type": str(component.get_collision_object_type()), "pawn_response": str(response),
        "ignored_terrain_actor": terrain.get_owner().get_path_name(), "properties": {}, "methods": {}}
    for name in ("use_async_cooking", "enable_complex_collision", "collision_type", "defer_collision_updates"):
        try:
            diagnostics["properties"][name] = str(component.get_editor_property(name))
        except Exception as error:
            diagnostics["properties"][name] = "unavailable: " + str(error)
    for name in ("is_registered", "is_physics_state_created", "is_simulating_physics"):
        try:
            method = getattr(component, name, None)
            diagnostics["methods"][name] = str(method()) if method else "not reflected"
        except Exception as error:
            diagnostics["methods"][name] = "unavailable: " + str(error)
    # Query several physically accessible outer lips where original terrain is well below the trim's top.
    sites = sorted(rails[3:-3:8], key=lambda rail: ground(rail[2][1].x, rail[2][1].y))
    rows = data["live_collision_witnesses"] = []
    for angle, radial, tops, _ in sites[:6]:
        lip = tops[1]
        outside, inside = lip + radial * 30., lip - radial * 18.
        base = max(ground(outside.x, outside.y), ground(inside.x, inside.y))
        assert STONE_TOP - base > 12., (actor, angle, base)
        delta = unreal.Vector(0., 0., .5 * (base - STONE_TOP))
        start, end = origin + outside + delta, origin + inside + delta
        row = {"angle_deg": angle + FIRST_ANGLE, "ground_cm": base, "trace_z_cm": STONE_TOP + delta.z,
               "start_world_cm": coast.xyz(start), "end_world_cm": coast.xyz(end), "traces": []}
        rows.append(row)
        for complex_query, reverse in ((False, False), (True, False), (False, True), (True, True)):
            a, b = (end, start) if reverse else (start, end)
            hit = unreal.SystemLibrary.line_trace_single_for_objects(
                world, a, b, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2],
                complex_query, [rider, terrain.get_owner()], unreal.DrawDebugTrace.NONE, False)
            trace = hit.to_tuple() if hit else None
            row["traces"].append({"complex": complex_query, "reverse": reverse,
                "hit": trace[9].get_path_name() if trace and trace[0] and trace[9] else None,
                "component": trace[10].get_path_name() if trace and trace[0] and trace[10] else None,
                "point_world_cm": coast.xyz(trace[5]) if trace and trace[0] else None,
                "initial_overlap": bool(trace and trace[0] and trace[1]),
                "hit_trim": bool(trace and trace[0] and trace[10] == component and not trace[1])})
        row["hit_trim"] = row["traces"][0]["hit_trim"]
    # Historical 363° outer trace lies exactly on an unshared rail edge. All
    # other sampled rails, and all six inner rails, must block in both modes.
    for row in rows:
        exception = data["ring"] == "outer" and abs(row["angle_deg"] - 363.) < .001
        if not exception:
            assert row["traces"][0]["hit_trim"] and row["traces"][1]["hit_trim"], rows
    assert sum(row["hit_trim"] for row in rows) >= (5 if data["ring"] == "outer" else 6), rows
    return rows


def inspect_outer_rail(world, rider, origin, actor, rails, ground, terrain, data, actors):
    """Test both sides of the previously missed 363-degree mesh rail."""
    rail_index = next(i for i, rail in enumerate(rails) if rail[0] == 83.)
    assert 0 < rail_index < len(rails) - 1
    center = unreal.Vector(*CENTER, 0.)
    radius = (rails[rail_index][2][1] - unreal.Vector(*CENTER, STONE_TOP)).length()
    component = actor.get_dynamic_mesh_component()
    result = data["rail_363_diagnostic"] = {"rail_index": rail_index, "offset_rays": []}
    for angular_offset in (-.2, .2):
        angle = radians(363. + angular_offset)
        radial = unreal.Vector(cos(angle), sin(angle), 0.)
        lip = center + radial * radius + unreal.Vector(0., 0., STONE_TOP)
        outside, inside = lip + radial * 30., lip - radial * 18.
        base = max(ground(outside.x, outside.y), ground(inside.x, inside.y))
        assert STONE_TOP - base > 12.
        height = .5 * (base + STONE_TOP)
        start = origin + unreal.Vector(outside.x, outside.y, height)
        end = origin + unreal.Vector(inside.x, inside.y, height)
        hit = unreal.SystemLibrary.line_trace_single_for_objects(
            world, start, end, [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2],
            False, [rider, terrain.get_owner()], unreal.DrawDebugTrace.NONE, False)
        trace = hit.to_tuple() if hit else None
        hit_radius = ((trace[5].x - origin.x - CENTER[0]) ** 2 + (trace[5].y - origin.y - CENTER[1]) ** 2) ** .5 if trace and trace[0] else None
        radial_normal = trace[7].dot(radial) if trace and trace[0] else None
        result["offset_rays"].append({"angle_deg": 363. + angular_offset, "ground_cm": base,
            "start_world_cm": coast.xyz(start), "end_world_cm": coast.xyz(end),
            "hit": trace[9].get_path_name() if trace and trace[0] and trace[9] else None,
            "component": trace[10].get_path_name() if trace and trace[0] and trace[10] else None,
            "expected_outer_radius_cm": radius, "hit_radius_cm": hit_radius, "radial_normal_dot": radial_normal,
            "hit_trim": bool(trace and trace[0] and trace[10] == component and not trace[1])})
    # Isolate the generated footing for this diagnostic sweep: the original wall
    # overlaps its upper edge and would otherwise be the first blocking object.
    ignored = [rider, terrain.get_owner(), *[actors[f"outer_wall_{sector:02}"] for sector in SECTORS]]
    radial = rails[rail_index][1]
    lip = rails[rail_index][2][1]
    capsule = rider.capsule_component
    pawn_radius, half_height = capsule.get_scaled_capsule_radius(), capsule.get_scaled_capsule_half_height()
    outside, inside = lip + radial * (pawn_radius + 50.), lip - radial * (pawn_radius + 20.)
    base = max(ground(outside.x, outside.y), ground(inside.x, inside.y))
    height = base + half_height + 3.
    start = origin + unreal.Vector(outside.x, outside.y, height)
    end = origin + unreal.Vector(inside.x, inside.y, height)
    hit = unreal.SystemLibrary.capsule_trace_single_for_objects(
        world, start, end, pawn_radius, half_height,
        [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2],
        False, ignored, unreal.DrawDebugTrace.NONE, False)
    trace = hit.to_tuple() if hit else None
    hit_radius = ((trace[5].x - origin.x - CENTER[0]) ** 2 + (trace[5].y - origin.y - CENTER[1]) ** 2) ** .5 if trace and trace[0] else None
    radial_normal = trace[7].dot(radial) if trace and trace[0] else None
    result["pawn_capsule_sweep"] = {"radius_cm": pawn_radius, "half_height_cm": half_height,
        "ground_cm": base, "start_world_cm": coast.xyz(start), "end_world_cm": coast.xyz(end),
        "ignored_actors": [item.get_path_name() for item in ignored], "expected_outer_radius_cm": radius,
        "hit_radius_cm": hit_radius, "radial_normal_dot": radial_normal,
        "hit": trace[9].get_path_name() if trace and trace[0] and trace[9] else None,
        "component": trace[10].get_path_name() if trace and trace[0] and trace[10] else None,
        "hit_trim": bool(trace and trace[0] and trace[10] == component and not trace[1]),
        "initial_overlap": bool(trace and trace[0] and trace[1])}
    assert all(row["hit_trim"] for row in result["offset_rays"]), result
    assert all(abs(row["hit_radius_cm"] - radius) <= 5. and row["radial_normal_dot"] >= .7
               for row in result["offset_rays"]), result
    assert result["pawn_capsule_sweep"]["hit_trim"], result
    assert abs(hit_radius - radius) <= 5. and radial_normal >= .7, result


def stage(world, rider, origin, terrain, prepared, report):
    project, dry, accepted = prepared
    gate, = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornSoutheastArenaArchitecture")
    level = gate.get_outer()
    scene = streamed_actors(world, level)
    actors = streamed_roles(scene, origin, accepted)
    originals = set(actors.values())
    protected_before = actor_fingerprint(actor for actor in scene if actor not in originals)
    references = preflight.trial_references(actors)
    candidate = accepted["no_save_candidate"]
    ground = preflight.source_ground(project, dry)
    sand_mesh, sand, floor_report = floor_mesh(actors["sand_floor"], origin, ground, accepted)
    stone, = [material for material in gate.static_mesh_component.get_materials() if material.get_name() == preflight.STONE_MATERIAL]
    footings = {ring: stone_footing(candidate, ring, ground) for ring in ("outer", "inner")}

    moved = {}
    for role, actor in actors.items():
        if role in (*OPENING, "sand_floor"):
            continue
        original = preflight.actor_row(actor)
        root = actor.root_component
        root.set_mobility(unreal.ComponentMobility.MOVABLE)
        target = candidate["roles"][role]["target_location_cm"]
        assert actor.set_actor_location(origin + unreal.Vector(*target), False, True), role
        actual = preflight.actor_row(actor)
        assert preflight.same_vector(coast.xyz(actor.get_actor_location() - origin), target, .01), role
        assert all(actual[key] == original[key] for key in original if key != "pose"), role
        assert all(actual["pose"][key] == original["pose"][key] for key in ("quat_xyzw", "scale")), role
        moved[role] = {"before_world_cm": original["pose"]["location_cm"], "seated_local_cm": target}

    assert len(moved) == 51
    sand_actor = spawn_preview_mesh(world, gate, origin, sand_mesh, sand, "Sand", "NoCollision")
    actors["sand_floor"].set_actor_hidden_in_game(True)
    floor_report.update(actor=sand_actor.get_path_name(), source_actor=actors["sand_floor"].get_path_name(), collision="NoCollision")
    spawned = [sand_actor]
    report.update(moved_actor_poses=moved, sand=floor_report, footings={}, protected_live_before=protected_before,
                  opening_sentries=[actors[role].get_path_name() for role in OPENING])
    for ring, (mesh, rails, data) in footings.items():
        actor = spawn_preview_mesh(world, gate, origin, mesh, stone, ring, "BlockAll")
        spawned.append(actor)
        report["footings"][ring] = data
        data.update(actor=actor.get_path_name(), collision="BlockAll", material=stone.get_path_name())
        data["ring"] = ring
        inspect_trim_collision(world, rider, origin, actor, rails, ground, terrain, data)
        if ring == "outer":
            inspect_outer_rail(world, rider, origin, actor, rails, ground, terrain, data, actors)

    trial = actors["trial"]
    assert trial.get_round() == 1 and not trial.is_cleared()
    assert preflight.trial_references(actors) == references
    assert not any(unreal.GameplayStatics.get_all_actors_with_tag(world, f"ScalebornSoutheastArena{tag}")
                   for tag in ("Reward", "Reinforcement"))
    from southeast_arena_reward import site_floor
    report.update(trial_pie_references=references,
                  trial_sites={role: site_floor(world, rider, terrain, actors[role]) for role in SITES})
    assert all(row["owner5_reference"] and abs(row["marker_minus_ground_cm"]) < .35 for row in report["trial_sites"].values())
    post = actor_fingerprint(actor for actor in streamed_actors(world, level) if actor not in originals and actor not in spawned)
    report["protected_live_after"] = post
    assert post == protected_before


def verify_packages(prepared, report):
    project, _, accepted = prepared
    after = coast.digest(coast.package_path(project, coast.MAP))
    assert after == accepted["map_before_sha256"], after
    for asset, before in accepted["asset_sha256"].items():
        assert coast.digest(coast.package_path(project, asset)) == before, asset
    report["map_after_sha256"] = after
