"""Preview the fitted Fjordstead waterfront in an isolated Pirate Beach PIE session."""

import hashlib
import json
from math import atan2, cos, degrees, dist, hypot, radians, sin
import os
from pathlib import Path
import runpy
from struct import unpack
from time import monotonic
import traceback

import unreal


PROFILE = Path(os.environ["SCALEBORN_FJORDSTEAD_PREVIEW_PROFILE"]).resolve()
RUN = os.environ["SCALEBORN_FJORDSTEAD_PREVIEW_RUN"]
PLAN = Path(os.environ["SCALEBORN_FJORDSTEAD_PREVIEW_PLAN"])
SAVED = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())).resolve()
SLOT = f"FjordsteadPreview{RUN}"
OUT = SAVED / "PlanVerification" / "fjordstead_waterfront_preview.json"
RENDER = os.environ.get("SCALEBORN_FJORDSTEAD_PREVIEW_RENDER") == "1"
NIGHT = os.environ.get("SCALEBORN_FJORDSTEAD_NIGHT") == "1"
COMPARE_SEABED = os.environ.get("SCALEBORN_FJORDSTEAD_COMPARE_SEABED") == "1"
SEABED_SHOULDERS = os.environ.get("SCALEBORN_FJORDSTEAD_SEABED_SHOULDERS")
INFILL = os.environ.get("SCALEBORN_FJORDSTEAD_PREVIEW_INFILL") == "1"
MOORING = os.environ.get("SCALEBORN_FJORDSTEAD_PREVIEW_MOORING")
INSTALLED_RECEIPT = os.environ.get("SCALEBORN_FJORDSTEAD_INSTALLED_RECEIPT")
INSTALLED = bool(INSTALLED_RECEIPT)
INSTALLED_SHOULDERS = INSTALLED and "seabed_shoulders" in json.loads(
    Path(INSTALLED_RECEIPT).read_text(encoding="utf-8-sig"))
DIAGNOSE_BEACH_SWIM = os.environ.get("SCALEBORN_FJORDSTEAD_DIAGNOSE_BEACH_SWIM") == "1"
REGION = "NortheastReach"
PIER = "Assembly.Northeast.Pier"
PIER_LIGHTS = "ScalebornFjordsteadPierLights"
BED_TAG = "ScalebornFjordsteadPreviewBed"
RAMP_TAG = "ScalebornFjordsteadPreviewRampFloor"
BOARD_TAG = "ScalebornFjordsteadPreviewRampBoard"
INFILL_TAG = "ScalebornFjordsteadPreviewTimber"
POOL_TAG = "ScalebornFjordsteadPreviewNearshoreWater"
INSTALLED_TAGS = ("ScalebornFjordsteadBed", "ScalebornFjordsteadRampSupport",
                  "ScalebornFjordsteadRampBoard", "ScalebornFjordsteadTimber", "ScalebornFjordsteadNearshoreWater")
STATIC = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1]
BEACH_PENETRATION_COMPONENTS_CM = ((-31107.350, -19632.820, 10847.226), (78167.592, -64759.946, 16698.814))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
RESULT = {"passed": False, "stage": "startup"}

SCRIPTS = Path(__file__).resolve().parent
WATERFRONT = runpy.run_path(str(SCRIPTS / "fjordstead_layout.py"))
if INFILL:
    TIMBER = runpy.run_path(str(SCRIPTS / "fjordstead_timber.py"))["timber_infill"]
    MESH_QUERIES = runpy.run_path(str(SCRIPTS / "southeast_harbor_road_fit.py"))


def checkpoint(stage):
    RESULT["stage"] = stage
    OUT.parent.mkdir(parents=True, exist_ok=True)
    partial = OUT.with_suffix(".tmp")
    partial.write_text(json.dumps(RESULT, indent=2) + "\n", encoding="utf-8")
    partial.replace(OUT)


def until(condition, message, timeout):
    deadline = monotonic() + timeout
    while not condition():
        assert monotonic() < deadline, message
        yield


def native_time(world):
    return unreal.GameplayStatics.get_time_seconds(world)


def spawn_actor(world, owner, actor_class, at, rotator):
    pose = unreal.Transform(at, rotator, unreal.Vector(1, 1, 1))
    statics = unreal.get_default_object(unreal.GameplayStatics)
    mode = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
    actor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
        world, actor_class, pose, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,
        owner, mode))
    statics.call_method("FinishSpawningActor", args=(actor, pose, mode))
    assert actor.get_outer() == owner.get_outer(), (actor, owner)
    return actor


def spawn_mesh(world, owner, asset, at, rotator, scale, profile, tag):
    actor = spawn_actor(world, owner, unreal.StaticMeshActor.static_class(), at, rotator)
    actor.tags = [tag]
    component = actor.static_mesh_component
    component.set_mobility(unreal.ComponentMobility.MOVABLE)
    assert component.set_static_mesh(asset), asset
    actor.set_actor_scale3d(scale)
    component.set_collision_profile_name(profile)
    return actor


def floor_hit(world, at, rider, radius=300.0):
    return unreal.SystemLibrary.line_trace_single_for_objects(
        world, at + unreal.Vector(0.0, 0.0, radius), at - unreal.Vector(0.0, 0.0, radius),
        STATIC, True, [rider], unreal.DrawDebugTrace.NONE, False).to_tuple()


def read_installed_world(world, root, actors, plan):
    by_tag = lambda tag: unreal.GameplayStatics.get_all_actors_with_tag(world, tag)
    bed, = by_tag(INSTALLED_TAGS[0])
    ramp, = by_tag(INSTALLED_TAGS[1])
    deck = [actor for actor in actors.values() if actor.actor_has_tag(WATERFRONT["DECK_COLLISION_TAG"])]
    shoulders = by_tag("ScalebornFjordsteadSeabedShoulders")
    assert len(actors) == 90 + len(shoulders) and len(deck) == 7 and len(by_tag(INSTALLED_TAGS[2])) == 2
    assert bool(shoulders) == INSTALLED_SHOULDERS
    if shoulders:
        shoulder, = shoulders
        component = shoulder.static_mesh_component
        assert shoulder.get_attach_parent_actor() == root and not component.is_collision_enabled()
        assert component.static_mesh.get_name() == "SM_FjordsteadSeabedShoulders"
        assert component.get_material(0) == bed.static_mesh_component.get_material(0)
        assert (shoulder.get_actor_location() - bed.get_actor_location()).length() < .02
        RESULT.setdefault("installed_seabed_shoulders", []).append(shoulder.get_path_name())
    assert len(by_tag(INSTALLED_TAGS[3])) == 56
    assert (root.get_actor_location() - unreal.Vector(*plan["deck_root_cm"])).length() < .06
    assert abs(root.get_actor_rotation().yaw - plan["yaw_deg"]) < .01
    assert bed.get_attach_parent_actor() == root and ramp.get_attach_parent_actor() == root
    assert bed.static_mesh_component.static_mesh.get_path_name().startswith(WATERFRONT["BED_ASSET"] + ".")
    resized = []
    for row in plan["piles"]:
        part = actors[row["actor"].rsplit(".", 1)[-1]]
        assert part.static_mesh_component.static_mesh.get_path_name() == row["mesh"]
        center, extent = part.get_actor_bounds(False)
        assert abs(center.z + extent.z - row["top_cm"]) < .15 and abs(center.z - extent.z - row["bottom_cm"]) < .15
        resized.append({"actor": part.get_path_name(), "top_cm": center.z + extent.z, "bottom_cm": center.z - extent.z})
    return bed, deck, ramp, resized, WATERFRONT["ramp_axes"](plan)


def preview(world, rider, plan, mooring, beach_water):
    root, = unreal.GameplayStatics.get_all_actors_with_tag(world, PIER)
    original = {actor.get_name(): actor for actor in unreal.GameplayStatics.get_all_actors_of_class(
        world, unreal.StaticMeshActor) if actor.get_attach_parent_actor() == root}
    tags = {"bed": BED_TAG, "ramp_board": BOARD_TAG, "ramp_floor": RAMP_TAG}

    def spawn(asset, at, rotation, scale, profile, role):
        return spawn_mesh(world, root, asset, at, rotation, scale, profile, tags[role])

    if INSTALLED:
        bed, deck, ramp_floor, resized, axes = read_installed_world(world, root, original, plan)
    else:
        bed, deck, ramp_floor, ramp_boards, visible_deck, resized, axes = WATERFRONT["place_waterfront"](
            root, original, plan, spawn)
    start, end, across = axes
    checkpoint("candidate_parts_placed")
    supports = []
    for t in (.05, .25, .5, .75, .95):
        for lateral in (-130, 0, 130):
            at = start + (end - start) * t + across * lateral
            hit = floor_hit(world, at, rider, 70.0)
            assert hit[0] and hit[9] == ramp_floor and abs(hit[5].z - at.z) < .25, hit
            supports.append([*hit[5].to_tuple()])
    RESULT["layout"] = {"root": root.get_path_name(), "deck_colliders": [actor.get_path_name() for actor in deck],
                        "ramp": ramp_floor.get_path_name(), "ramp_floor_samples": supports,
                        "candidate_bed": bed.get_path_name(), "resized_piles": resized}
    if INFILL and not INSTALLED:
        def add_board(parent, asset, at, rotation, scale):
            actor = spawn_mesh(world, parent, asset, at, rotation, scale, "NoCollision", INFILL_TAG)
            WATERFRONT["attach_to_pier"](parent, actor)
            assert not actor.static_mesh_component.is_collision_enabled()
            return actor

        verified, _ = TIMBER(root, plan, add_board, visible_deck + ramp_boards,
                             MESH_QUERIES["render_mesh"], MESH_QUERIES["HeightMesh"])
        RESULT["layout"]["timber"] = verified
    pool = None
    if mooring:
        scene = {actor.get_name(): actor for actor in unreal.GameplayStatics.get_all_actors_of_class(
            world, unreal.StaticMeshActor) if actor.get_outer() == root.get_outer()}
        if INSTALLED:
            boats = [scene[row["actor"]] for row in mooring["boats"]]
            for boat, row in zip(boats, mooring["boats"], strict=True):
                assert boat.get_attach_parent_actor() == root
                assert (boat.get_actor_location() - unreal.Vector(*row["world_cm"])).length() < .06
                assert boat.static_mesh_component.static_mesh.get_path_name() == row["mesh"]
                component = boat.static_mesh_component
                assert [component.get_material(i).get_path_name()
                        for i in range(component.get_num_materials())] == row["materials"]
        else:
            boats = WATERFRONT["moor_boats"](root, scene, mooring)
        result = []
        for boat, row in zip(boats, mooring["boats"], strict=True):
            floors = []
            for point in row["bed_samples"]:
                at = unreal.Vector(*point["xy_cm"], point["bed_cm"])
                hit = floor_hit(world, at, rider, radius=20)
                assert hit[0] and hit[9] == bed and abs(hit[5].z - at.z) < .08, hit
                floors.append(hit[5].z)
            assert row["keel_cm"] - max(floors) > 75, boat
            result.append({"boat": boat.get_path_name(), "sample_count": len(floors),
                           "minimum_clearance_cm": row["keel_cm"] - max(floors)})
        properties = {key: beach_water.get_editor_property(key) for key in ("physics_on_contact", "fluid_friction")}
        properties["priority"] = beach_water.get_editor_property("priority") - 1
        center, rotation, extent = WATERFRONT["nearshore_volume"](plan)
        if INSTALLED:
            pool, = unreal.GameplayStatics.get_all_actors_with_tag(world, INSTALLED_TAGS[4])
            assert (pool.get_actor_location() - center).length() < .05
            assert pool.get_outer() == root.get_outer() and pool.get_editor_property("water_volume")
            assert (pool.root_component.get_unscaled_box_extent() - extent).length() < .01
            assert {key: pool.get_editor_property(key) for key in properties} == properties
            water = {"actor": pool.get_path_name(), "center_cm": list(center.to_tuple()),
                     "extent_cm": list(extent.to_tuple()), "properties": properties, "surface_cm": 178}
        else:
            pool_class = unreal.load_class(None, "/Script/Scaleborn.ScalebornExpeditionPool")
            assert pool_class
            pool = spawn_actor(world, root, pool_class, center, rotation)
            water = WATERFRONT["configure_nearshore_water"](pool, extent, POOL_TAG, properties)
        RESULT["layout"]["moorings"] = result
        RESULT["layout"]["scoped_swim_volume"] = water
    return root, deck, ramp_floor, pool


def begin_swim_probe(rider, movement, point):
    movement.stop_movement_immediately()
    movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
    assert rider.teleport(point, unreal.Rotator())
    for _ in range(2):
        rider.consume_movement_input_vector()
        movement.stop_movement_immediately()
        yield
    assert (rider.get_actor_location() - point).length() < 15, (rider.get_actor_location(), point)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)


def swim_sample(rider, movement, animation, active):
    return {"point_cm": list(rider.get_actor_location().to_tuple()),
            "velocity_cm_s": list(rider.get_velocity().to_tuple()),
            "pending_input": list(rider.get_pending_movement_input_vector().to_tuple()),
            "last_input": list(rider.get_last_movement_input_vector().to_tuple()),
            "mode": str(movement.get_editor_property("movement_mode").name),
            "active_clip": str(animation.get_active_rider_animation()),
            "swimming": movement.is_swimming(),
            "volume": active.get_path_name() if active else None}


def swim(rider, movement, volume, points):
    checks = []
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    for point in points:
        yield from begin_swim_probe(rider, movement, point)
        ticks = []
        last = []
        entry_frames = []
        deadline = monotonic() + 10
        while len(ticks) < 5:
            active = movement.get_physics_volume()
            frame = swim_sample(rider, movement, animation, active)
            last.append(frame)
            if len(entry_frames) < 16:
                entry_frames.append(last[-1])
            del last[:-12]
            if frame["swimming"] and active == volume:
                ticks.append(frame["point_cm"])
            else:
                ticks.clear()
            assert monotonic() < deadline, (f"Swimming did not stabilize in {volume.get_name()} at {point}", entry_frames, last)
            yield
        checks.append({"requested_cm": list(point.to_tuple()), "samples_cm": ticks, "entry": entry_frames,
                       "volume": volume.get_path_name()})
    return checks


def beach_penetration_meshes(world):
    matches = {}
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor):
        component = actor.static_mesh_component
        position = component.get_world_location().to_tuple()
        for i, expected in enumerate(BEACH_PENETRATION_COMPONENTS_CM):
            if dist(position, expected) > .2:
                continue
            assert i not in matches, (expected, matches[i], actor.get_path_name())
            mesh = component.static_mesh
            assert mesh, component.get_path_name()
            body = mesh.get_editor_property("body_setup")
            rotation = component.get_world_rotation()
            matches[i] = {
                "actor": actor.get_path_name(), "level": actor.get_outer().get_path_name(),
                "actor_location_cm": list(actor.get_actor_location().to_tuple()),
                "component": component.get_path_name(), "component_location_cm": list(position),
                "rotation_deg": [rotation.pitch, rotation.yaw, rotation.roll],
                "scale": list(component.get_world_scale().to_tuple()),
                "bounds_cm": [list(value.to_tuple()) for value in actor.get_actor_bounds(False)],
                "mesh": mesh.get_path_name(), "lod0_triangles": mesh.get_num_triangles(0),
                "profile": str(component.get_collision_profile_name()),
                "object_type": str(component.get_collision_object_type().name),
                "collision_enabled": str(component.get_collision_enabled().name),
                "pawn_response": str(component.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN).name),
                "trace_flag": str(body.get_editor_property("collision_trace_flag").name) if body else None,
            }
    return matches


def diagnose_beach_swim(world, player, rider, movement, volume, point, phase):
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    instance = rider.mesh.get_anim_instance()
    stock = instance.get_editor_property("root_motion_mode")
    ignored = unreal.RootMotionMode.IGNORE_ROOT_MOTION
    assert stock != ignored, stock
    bounds = [list(value.to_tuple()) for value in volume.get_actor_bounds(False)]
    floor = floor_hit(world, point, rider, radius=1100)
    witness = {"volume": volume.get_path_name(), "bounds_cm": bounds,
               "priority": volume.get_editor_property("priority"),
               "floor": floor[9].get_path_name() if floor[0] and floor[9] else None,
               "floor_cm": list(floor[5].to_tuple()) if floor[0] else None,
               "trials": {}}
    player.set_ignore_move_input(True)
    try:
        assert player.is_move_input_ignored()
        for name, mode in (("stock", stock), ("discard_animation_root_motion", ignored)):
            instance.set_root_motion_mode(mode)
            assert instance.get_editor_property("root_motion_mode") == mode
            unreal.log(f"ScalebornBeachSwimProbe {phase} {name} begin")
            yield from begin_swim_probe(rider, movement, point)
            frames = []
            entered = False
            start = native_time(world)
            deadline = monotonic() + 18
            while (elapsed := native_time(world) - start) < 1.4:
                assert monotonic() < deadline, "No completed fixed-cadence swim sample"
                if frames and elapsed <= frames[-1]["elapsed_native_s"]:
                    yield
                    continue
                assert rider.mesh.get_anim_instance() == instance
                active = movement.get_physics_volume()
                frame = swim_sample(rider, movement, animation, active)
                frame["elapsed_native_s"] = elapsed
                frame["playing_animation_root_motion"] = rider.is_playing_root_motion()
                assert not any(frame["last_input"] + frame["pending_input"]), frame
                entered |= active == volume and frame["swimming"]
                if frames and dist(frame["point_cm"], frames[-1]["point_cm"]) > 150:
                    unreal.log(f"ScalebornBeachSwimProbe {phase} {name} discontinuity "
                               f"{elapsed:.3f} s at {frame['point_cm']}")
                    if "penetration_meshes" not in witness:
                        witness["penetration_meshes"] = beach_penetration_meshes(world)
                frames.append(frame)
                yield
            assert len(frames) >= 25, "The fixed-cadence probe missed too many native frames"
            witness["trials"][name] = {"root_motion_mode": str(mode.name), "entered_expected_water": entered,
                                       "maximum_lateral_drift_cm": max(dist(row["point_cm"][:2], point.to_tuple()[:2])
                                                                        for row in frames), "frames": frames}
    finally:
        instance.set_root_motion_mode(stock)
        player.set_ignore_move_input(False)
    witness["loaded_penetration_meshes"] = beach_penetration_meshes(world)
    return witness


def swim_near_pier(rider, movement, plan, pool):
    forward, across = WATERFRONT["pier_axes"](plan)
    center = unreal.Vector(*plan["deck_root_cm"])
    center.z = 338
    points = [center + forward * along + across * cross
              for along, cross in ((-1460, -670), (-1460, 670), (-2250, 0), (-2700, 0))]
    return (yield from swim(rider, movement, pool, points))


def capture(world, player, movement, name, yaw, pitch):
    player.set_control_rotation(unreal.Rotator(yaw=yaw, pitch=pitch))
    ready = native_time(world)
    yield from until(lambda: native_time(world) > ready + 1.3, "The normal gameplay camera did not settle", 18)
    assert movement.is_moving_on_ground()
    path = OUT.parent / f"{name}.png"
    assert not path.exists()
    unreal.SystemLibrary.execute_console_command(world, f'HighResShot 960x540 filename="{path.as_posix()}"', player)
    yield from until(lambda: path.exists() and path.stat().st_size > 4096, f"Missing normal gameplay capture {name}", 25)
    for _ in range(3):
        yield
    png = path.read_bytes()
    assert png.startswith(b"\x89PNG\r\n\x1a\n") and unpack(">II", png[16:24]) == (960, 540)
    RESULT.setdefault("screenshots", {})[name] = {
        "filename": path.name, "sha256": hashlib.sha256(png).hexdigest(), "dimensions": [960, 540],
        "camera_cm": list(unreal.GameplayStatics.get_player_camera_manager(world, 0).get_camera_location().to_tuple()),
        "rider_cm": list(player.get_controlled_pawn().get_actor_location().to_tuple()),
        "view_yaw_deg": yaw, "view_pitch_deg": pitch, "time_game_s": native_time(world),
    }


def inspect_pier_lanterns(world, root, epoch):
    def sites():
        return unreal.GameplayStatics.get_all_actors_with_tag(world, PIER_LIGHTS)

    yield from until(sites, "The installed waterfront did not get its native pier lanterns", 25)
    site, = sites()
    assert site.get_outer() == root.get_outer()
    meshes = site.get_components_by_class(unreal.StaticMeshComponent)
    lanterns = [mesh for mesh in meshes if mesh.static_mesh.get_name() == "SM_Lantern"]
    cores = [mesh for mesh in meshes if mesh.component_has_tag("ScalebornFjordsteadLanternCore")]
    lights = site.get_components_by_class(unreal.PointLightComponent)
    assert len(lanterns) == len(cores) == len(lights) == 3
    assert not any(mesh.is_collision_enabled() for mesh in meshes)
    assert all(light.is_visible() and light.get_editor_property("intensity") > 0 for light in lights)
    RESULT.setdefault("pier_lanterns", {})[epoch] = {"site": site.get_path_name(), "light_count": len(lights),
                                                   "lamp_cm": [light.get_world_location().to_tuple() for light in lights]}
    return [*lights, *cores]


def preview_seabed_shoulders(world, bed):
    payload = Path(SEABED_SHOULDERS).read_bytes()
    data = json.loads(payload)
    origin = unreal.Vector(*data["origin_cm"])
    assert (bed.get_actor_location() - origin).length() < .06
    assert bed.get_actor_scale3d().to_tuple() == (1., 1., 1.)
    buffers = unreal.GeometryScriptSimpleMeshBuffers(
        vertices=[unreal.Vector(*v) for v in data["vertices"]],
        normals=[unreal.Vector(*n) for n in data["normals"]],
        uv0=[unreal.Vector2D(*uv) for uv in data["uv"]],
        triangles=[unreal.IntVector(*t) for t in data["triangles"]])
    mesh = unreal.DynamicMesh()
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers)
    actor = spawn_actor(world, bed, unreal.DynamicMeshActor.static_class(), origin, bed.get_actor_rotation())
    component = actor.get_dynamic_mesh_component()
    component.set_dynamic_mesh(mesh)
    component.set_tangents_type(unreal.DynamicMeshComponentTangentsMode.AUTO_CALCULATED)
    component.set_material(0, bed.static_mesh_component.get_material(0))
    component.set_collision_profile_name("NoCollision")
    assert not component.is_collision_enabled()
    RESULT["seabed_shoulders"] = {"payload_sha256": hashlib.sha256(payload).hexdigest(),
                                 "triangles": len(data["triangles"]), "collision": "NoCollision"}
    return actor


def capture_tunnel_lantern(world, region, player, rider, movement):
    entrance, = [site for site in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornExpeditionSite)
                 if site.actor_has_tag("SmugglerTunnels")
                 and "Enter Fjordstead Smuggler Tunnels" in str(site.get_use_prompt())]
    lantern, = [mesh for mesh in entrance.get_components_by_class(unreal.StaticMeshComponent)
                if mesh.component_has_tag("ScalebornFjordsteadTunnelLantern")]
    lamp, = entrance.get_components_by_class(unreal.PointLightComponent)
    intensity = lamp.get_editor_property("intensity")
    assert lantern.is_visible() and lamp.is_visible() and intensity > 0
    assert (lamp.get_world_location() - lantern.get_world_location()).length() < 100
    inward = region.get_region_center(REGION) - lantern.get_world_location()
    direction = lantern.get_forward_vector()
    alignment = (direction.x * inward.x + direction.y * inward.y) / hypot(inward.x, inward.y)
    assert alignment > .99, alignment

    center = entrance.get_actor_location()
    forward = entrance.get_actor_forward_vector()
    right = unreal.Vector(-forward.y, forward.x, 0)
    height = rider.capsule_component.get_scaled_capsule_half_height()
    attempts = RESULT["tunnel_staging"] = []
    emitter, = [mesh for mesh in entrance.get_components_by_class(unreal.StaticMeshComponent)
                if mesh.component_has_tag("ScalebornFjordsteadLanternCore")]
    assert emitter.is_visible() and not emitter.is_collision_enabled()
    light_at = emitter.get_world_location()
    camera = unreal.GameplayStatics.get_player_camera_manager(world, 0)
    stations = ((480, 0), (600, 0), (750, 0), (600, 220), (600, -220), (750, 300),
                (750, -300), (850, 500), (850, -500), (1050, 650), (1050, -650))
    for distance, offset in stations:
        staging = center + forward * distance + right * offset
        hit = floor_hit(world, staging, rider, 1000)
        support = hit[9] if hit[0] else None
        row = {"point_cm": list(staging.to_tuple()), "floor": support.get_path_name() if support else None}
        attempts.append(row)
        if not support or not support.actor_has_tag("ScalebornReferenceTerrain") or not support.actor_has_tag(REGION):
            continue
        row["floor_normal_z"] = hit[7].z
        if hit[7].z < movement.get_editor_property("walkable_floor_z"):
            continue
        delta = light_at - staging
        yaw = degrees(atan2(delta.y, delta.x))
        movement.stop_movement_immediately()
        movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
        row["teleported"] = rider.teleport(hit[5] + unreal.Vector(0, 0, height + 28), unreal.Rotator(yaw=yaw))
        if not row["teleported"]:
            continue
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        try:
            yield from until(movement.is_moving_on_ground, "The tunnel staging capsule did not settle", 5)
        except AssertionError:
            continue
        actual = movement.get_editor_property("current_floor").get_editor_property("hit_result").to_tuple()
        row["matched_ground"] = actual[10] == hit[10]
        if not row["matched_ground"]:
            continue
        player.set_control_rotation(unreal.Rotator(yaw=yaw, pitch=-5))
        ready = native_time(world)
        yield from until(lambda: native_time(world) > ready + 1.3, "The tunnel camera did not settle", 18)
        camera_at = camera.get_camera_location()
        aim = unreal.MathLibrary.find_look_at_rotation(camera_at, light_at)
        player.set_control_rotation(aim)
        ready = native_time(world)
        yield from until(lambda: native_time(world) > ready + 1.3, "The tunnel camera did not aim", 18)
        camera_at = camera.get_camera_location()
        sight = unreal.SystemLibrary.line_trace_single_for_objects(
            world, camera_at, light_at, STATIC, True, [rider], unreal.DrawDebugTrace.NONE, False)
        row["camera_cm"] = list(camera_at.to_tuple())
        if sight:
            row["camera_blocker"] = sight.to_tuple()[10].get_path_name()
            continue
        break
    else:
        checkpoint("tunnel_camera_occluded")
        raise AssertionError("No grounded gameplay camera station with a clear sightline to the tunnel lamp")
    yield from capture(world, player, movement, "fjordstead_tunnel_lantern", aim.yaw, aim.pitch)
    # Panning changes the spring arm position. Recheck visibility from the actual offset camera.
    off_center = RESULT["tunnel_offset_observations"] = []
    at = rider.get_actor_location()
    radius = rider.capsule_component.get_scaled_capsule_radius()
    for pan in (-25, 25, -38, 38, -50, 50):
        offset_yaw = aim.yaw + pan
        player.set_control_rotation(unreal.Rotator(yaw=offset_yaw, pitch=aim.pitch))
        ready = native_time(world)
        yield from until(lambda: native_time(world) > ready + 1.3, "The offset tunnel camera did not settle", 18)
        camera_at = camera.get_camera_location()
        to_rider, to_light = at - camera_at, light_at - camera_at
        rider_yaw = degrees(atan2(to_rider.y, to_rider.x))
        lamp_yaw = degrees(atan2(to_light.y, to_light.x))
        delta_yaw = lambda a, b: abs((a - b + 180) % 360 - 180)
        separation = delta_yaw(lamp_yaw, rider_yaw)
        camera_error = delta_yaw(lamp_yaw, camera.get_camera_rotation().yaw)
        sight = unreal.SystemLibrary.line_trace_single_for_objects(
            world, camera_at, light_at, STATIC, True, [rider], unreal.DrawDebugTrace.NONE, False)
        off_center.append({"pan_deg": pan, "separation_deg": separation, "lamp_from_view_yaw_deg": camera_error,
                           "camera_blocker": sight.to_tuple()[10].get_path_name() if sight else None})
        silhouette = degrees(atan2(radius, hypot(to_rider.x, to_rider.y)))
        if sight or separation < silhouette + 3 or camera_error > 36:
            continue
        yield from capture(world, player, movement, "fjordstead_tunnel_lantern_off_center", offset_yaw, aim.pitch)
        break
    else:
        raise AssertionError("No offset tunnel camera had a clear view outside the rider silhouette")
    RESULT["tunnel_lantern"] = {"entrance": entrance.get_path_name(), "lantern": lantern.get_path_name(),
                               "intensity": intensity, "inland_direction_dot": alignment,
                               "floor": actual[10].get_path_name()}
    checkpoint("night_tunnel_lantern_rendered")


def walk(world, player, rider, movement, targets, deck, ramp_floor):
    sample_count = 0
    visited = set()
    recent = []
    ground_failure = None
    RESULT["walk"] = {"legs": []}
    player.simulate_key("W", True)
    try:
        for target in targets:
            clock = monotonic()
            start_s = native_time(world)
            start = rider.get_actor_location()
            previous = start
            traveled = 0.0
            progress_clock = monotonic()
            while True:
                at = rider.get_actor_location()
                delta = target - at
                if hypot(delta.x, delta.y) < 30.0:
                    break
                player.set_control_rotation(unreal.Rotator(yaw=degrees(atan2(delta.y, delta.x))))
                floor = movement.get_editor_property("current_floor").get_editor_property("hit_result").to_tuple()
                owner = floor[9]
                recent.append({"position": list(at.to_tuple()), "support": owner.get_path_name() if owner else None})
                del recent[:-16]
                sample_count += 1
                if not movement.is_moving_on_ground() or owner is None:
                    ground_failure = recent[-1]
                    raise RuntimeError("Scarlett temporarily lost grounded support")
                if owner in deck or owner == ramp_floor:
                    visited.add(owner.get_path_name())
                elif not owner.actor_has_tag("ScalebornReferenceTerrain") or not owner.actor_has_tag(REGION):
                    ground_failure = recent[-1]
                    raise RuntimeError("Scarlett reached a floor outside the intended ramp, deck and terrain")
                moved = (at - previous).length()
                traveled += moved
                previous = at
                if moved > 1:
                    progress_clock = monotonic()
                if monotonic() - progress_clock > 3:
                    ground_failure = recent[-1]
                    raise RuntimeError("Scarlett encountered an obstruction on the approach")
                assert monotonic() - clock < 235, "A waterfront route segment timed out"
                yield
            RESULT["walk"]["legs"].append({"from_cm": list(start.to_tuple()), "to_cm": list(target.to_tuple()),
                                           "elapsed_game_seconds": native_time(world) - start_s,
                                           "distance_cm": traveled})
            checkpoint(f"walked_leg_{len(RESULT['walk']['legs'])}")
    finally:
        player.simulate_key("W", False)
        RESULT["walk"].update(samples=sample_count, visited_deck_and_ramp=sorted(visited), recent=recent,
                              unexpected_floor=ground_failure)


def run():
    assert len(RUN) == 8 and all(c in "0123456789abcdef" for c in RUN)
    assert SAVED.parent == PROFILE and SAVED.name == f"Saved_{SLOT}" and not OUT.exists(), SAVED
    assert f"-ScalebornFixtureSlot={SLOT}" in unreal.SystemLibrary.get_command_line()
    assert not unreal.GameplayStatics.does_save_game_exist(f"ScalebornInventoryPIE_{SLOT}", 0)
    plan = json.loads(PLAN.read_text(encoding="utf-8"))
    assert plan["candidate"] == "least_horizontal_move" and len(plan["piles"]) == 14
    mooring = json.loads(Path(MOORING).read_text(encoding="utf-8")) if MOORING else None
    if mooring:
        assert INFILL and mooring["fit_sha256"] == hashlib.sha256(PLAN.read_bytes()).hexdigest().upper()
    assert not INSTALLED or mooring
    RESULT["rendered_preview"] = RENDER
    RESULT["timber_preview"] = INFILL
    RESULT["installed_map_replay"] = INSTALLED
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "Pirate Beach did not start", 105)
    world = EDITOR.get_game_world()
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No player controller", 40)
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player.get_controlled_pawn() and native_time(world) > 1.25, "No live rider", 65)
    rider = player.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    yield from until(movement.is_moving_on_ground, "The native beach arrival did not settle", 20)
    if NIGHT or COMPARE_SEABED or (RENDER and INSTALLED_SHOULDERS):
        assert RENDER and INSTALLED
        hour = 22 if NIGHT else 12
        unreal.SystemLibrary.execute_console_command(world, f"scaleborn.WorldHour {hour}", player)
        RESULT["world_hour"] = unreal.SystemLibrary.get_console_variable_float_value("scaleborn.WorldHour")
        RESULT["eye_adaptation_quality"] = unreal.SystemLibrary.get_console_variable_int_value("r.EyeAdaptationQuality")
        assert RESULT["world_hour"] == hour and RESULT["eye_adaptation_quality"] > 0
    beach_arrival = rider.get_actor_location()
    beach_heading = rider.get_actor_rotation()
    health = player.get_fab_gameplay()
    region, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    assert len(unreal.GameplayStatics.get_all_actors_with_tag(
        world, "ScalebornOceanCoveragePilot")) == (0 if mooring else 1)
    beach_water = None
    beach_swim_point = unreal.Vector(-10250, 3100, 338)
    if mooring:
        beach_water, = [actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.PhysicsVolume)
                       if actor.get_name() == "PhysicsVolume_1" and actor.get_editor_property("water_volume")]
        if DIAGNOSE_BEACH_SWIM:
            assert not RENDER and not INSTALLED
            RESULT["beach_swim_diagnostic"] = {"before": (yield from diagnose_beach_swim(
                world, player, rider, movement, beach_water, beach_swim_point, "before"))}
            checkpoint("original_beach_ab_before")
        else:
            RESULT["beach_before"] = yield from swim(rider, movement, beach_water, [beach_swim_point])
    route = plan["approach"]
    plaza = unreal.Vector(*route[0]["from_cm"])
    handoff = unreal.Vector(*route[-1]["from_cm"])
    shoreline_only = RENDER or mooring is not None
    start = handoff if shoreline_only else plaza
    first_segment = route[-1] if shoreline_only else route[0]
    heading = unreal.Vector(*first_segment["to_cm"]) - start
    facing = unreal.Rotator(yaw=degrees(atan2(heading.y, heading.x)))
    movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
    height = rider.capsule_component.get_scaled_capsule_half_height()
    assert rider.teleport(start + unreal.Vector(0, 0, height + 20), facing)
    player.set_control_rotation(facing)
    yield from until(lambda: region.is_region_visible(REGION), "Fjordstead did not stream", 125)
    ready = native_time(world)
    yield from until(lambda: native_time(world) - ready > 1, "Fjordstead stream did not settle", 20)
    checkpoint("native_northeast_ready")
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield from until(movement.is_moving_on_ground, "Initial approach floor not found", 12)
    if RENDER and not INSTALLED:
        yield from capture(world, player, movement, "unfitted_approach", plan["yaw_deg"] + 180, -10)
        checkpoint("unfitted_approach_rendered")
    assert not mooring or not movement.get_physics_volume().get_editor_property("water_volume")
    root, deck, ramp, pool = preview(world, rider, plan, mooring, beach_water)
    checkpoint("transient_layout")
    if RENDER:
        yield from capture(world, player, movement, "fitted_approach", plan["yaw_deg"] + 180, -10)
    if RENDER and not INSTALLED:
        captures = RESULT["screenshots"]
        drift = dist(captures["unfitted_approach"]["rider_cm"], captures["fitted_approach"]["rider_cm"])
        assert drift < 1.0, drift
        RESULT["approach_camera_drift_cm"] = dist(
            captures["unfitted_approach"]["camera_cm"], captures["fitted_approach"]["camera_cm"])
    yaw = radians(plan["yaw_deg"])
    lip = root.get_actor_location() - unreal.Vector(1880 * cos(yaw), 1880 * sin(yaw), 2)
    target = [unreal.Vector(*segment["to_cm"]) for segment in (route[-1:] if shoreline_only else route)]
    yield from walk(world, player, rider, movement, [*target, lip], deck, ramp)
    checkpoint("walked_from_plaza_to_lip")
    names = set(RESULT["walk"]["visited_deck_and_ramp"])
    assert names == {actor.get_path_name() for actor in [*deck, ramp]}, names
    first = {"layout": RESULT["layout"], "walk": RESULT["walk"]}
    RESULT["first_epoch"] = first
    if NIGHT:
        lantern_parts = yield from inspect_pier_lanterns(world, root, "first")
    if RENDER:
        yield from capture(world, player, movement, "first_deck_and_water", plan["yaw_deg"] + 222, -14)
        yield from capture(world, player, movement, "first_deck_toward_land", plan["yaw_deg"], -11)
        if mooring:
            yield from capture(world, player, movement, "first_port_mooring", plan["yaw_deg"] - 49, -14)
            if NIGHT:
                for part in lantern_parts:
                    part.set_visibility(False)
                try:
                    yield from capture(world, player, movement, "first_port_lanterns_hidden", plan["yaw_deg"] - 49, -14)
                finally:
                    for part in lantern_parts:
                        part.set_visibility(True)
                yield from capture(world, player, movement, "first_port_lanterns_restored", plan["yaw_deg"] - 49, -14)
                photos = RESULT["screenshots"]
                camera = photos["first_port_mooring"]["camera_cm"]
                assert all(dist(camera, photos[key]["camera_cm"]) < 1 for key in
                           ("first_port_lanterns_hidden", "first_port_lanterns_restored"))
            if COMPARE_SEABED:
                bed, = unreal.GameplayStatics.get_all_actors_with_tag(world, INSTALLED_TAGS[0])
                mesh = bed.static_mesh_component
                collision = mesh.get_collision_enabled()
                assert mesh.is_visible()
                mesh.set_visibility(False)
                try:
                    yield from capture(world, player, movement, "first_port_seabed_hidden", plan["yaw_deg"] - 49, -14)
                    assert not mesh.is_visible() and mesh.get_collision_enabled() == collision
                finally:
                    mesh.set_visibility(True)
                yield from capture(world, player, movement, "first_port_seabed_restored", plan["yaw_deg"] - 49, -14)
                assert mesh.is_visible() and mesh.get_collision_enabled() == collision
                frames = RESULT["screenshots"]
                views = [frames[key] for key in ("first_port_mooring", "first_port_seabed_hidden", "first_port_seabed_restored")]
                assert all(dist(views[0]["camera_cm"], row["camera_cm"]) < 1 for row in views[1:])
                RESULT["seabed_visibility"] = {"actor": bed.get_path_name(), "collision": str(collision)}
                if SEABED_SHOULDERS:
                    shoulders = preview_seabed_shoulders(world, bed)
                    try:
                        yield from capture(world, player, movement, "first_port_seabed_blend", plan["yaw_deg"] - 49, -14)
                        yield from capture(world, player, movement, "first_starboard_seabed_blend", plan["yaw_deg"] + 49, -14)
                    finally:
                        shoulders.destroy_actor()
                    frame = RESULT["screenshots"]["first_port_seabed_blend"]
                    assert dist(views[0]["camera_cm"], frame["camera_cm"]) < 1
            yield from capture(world, player, movement, "first_starboard_mooring", plan["yaw_deg"] + 49, -14)
    if mooring:
        first["native_nearshore_swim"] = yield from swim_near_pier(rider, movement, plan, pool)
        checkpoint("first_epoch_nearshore_swim")

    movement.stop_movement_immediately()
    movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
    if mooring:
        assert health.get_health() > 0 and player.get_controlled_pawn() == rider
        assert rider.teleport(beach_arrival + unreal.Vector(0, 0, 22), beach_heading)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    else:
        assert rider.set_actor_location(unreal.Vector(0, 0, 3500), False, True)
    tags = (PIER, BED_TAG, RAMP_TAG, BOARD_TAG, INFILL_TAG, POOL_TAG, "ScalebornFjordsteadSeabedShoulders", PIER_LIGHTS, *INSTALLED_TAGS)
    yield from until(lambda: not region.is_region_visible(REGION) and not any(
        unreal.GameplayStatics.get_all_actors_with_tag(world, tag) for tag in tags),
        "The first streamed pier and all preview actors did not unload", 90)
    yield from until(lambda: region.get_streaming_status(REGION) == "out of range",
                     "The first Northeast level instance was still registered after hiding", 90)
    RESULT["unloaded_region_status"] = region.get_streaming_status(REGION)
    checkpoint("first_epoch_unloaded")
    if mooring:
        yield from until(movement.is_moving_on_ground, "The original beach arrival did not settle after unload", 20)
        assert (rider.get_actor_location() - beach_arrival).length() < 35, rider.get_actor_location()
        assert health.get_health() > 0 and player.get_controlled_pawn() == rider
        RESULT["beach_return_dry"] = {"position_cm": list(rider.get_actor_location().to_tuple()),
                                      "health": health.get_health()}
        checkpoint("first_epoch_original_beach_settled")
        if DIAGNOSE_BEACH_SWIM:
            diagnostic = RESULT["beach_swim_diagnostic"]
            diagnostic["after"] = yield from diagnose_beach_swim(
                world, player, rider, movement, beach_water, beach_swim_point, "after")
            diagnostic["scene_unchanged"] = all(diagnostic["before"][key] == diagnostic["after"][key]
                                                for key in ("volume", "bounds_cm", "priority", "floor", "floor_cm"))
            mesh_rows = {**diagnostic["before"]["loaded_penetration_meshes"],
                         **diagnostic["after"]["loaded_penetration_meshes"]}
            diagnostic["penetration_meshes"] = mesh_rows
            checkpoint("original_beach_mesh_identity")
            assert len(mesh_rows) == len(BEACH_PENETRATION_COMPONENTS_CM), mesh_rows
            RESULT["beach_swim_diagnostic_complete"] = True
            checkpoint("original_beach_ab_complete")
            return
        try:
            RESULT["beach_after_unload"] = yield from swim(rider, movement, beach_water, [beach_swim_point])
        except AssertionError as error:
            RESULT["beach_after_unload_error"] = str(error)
            checkpoint("original_beach_water_control_failed")
        movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
    approach = unreal.Vector(*route[-1]["to_cm"])
    assert rider.teleport(handoff + unreal.Vector(0, 0, height + 20), facing)
    yield from until(lambda: region.is_region_visible(REGION), "Fjordstead did not return", 125)
    ready = native_time(world)
    yield from until(lambda: native_time(world) - ready > 1, "The recreated region did not settle", 20)
    root, deck, ramp, pool = preview(world, rider, plan, mooring, beach_water)
    second = RESULT["layout"]
    assert second["root"] != first["layout"]["root"]
    old_ramp = first["layout"]["ramp_floor_samples"]
    new_ramp = second["ramp_floor_samples"]
    assert len(old_ramp) == len(new_ramp) == 15
    ramp_drift = max(dist(a, b) for a, b in zip(old_ramp, new_ramp))
    assert ramp_drift < .02, ramp_drift
    old_piles = [(row["top_cm"], row["bottom_cm"]) for row in first["layout"]["resized_piles"]]
    new_piles = [(row["top_cm"], row["bottom_cm"]) for row in second["resized_piles"]]
    assert len(old_piles) == len(new_piles) == 14
    pile_drift = max(abs(a - b) for old, new in zip(old_piles, new_piles) for a, b in zip(old, new))
    assert pile_drift < .02, pile_drift
    RESULT["reload"] = {"ramp_max_drift_cm": ramp_drift, "pile_max_drift_cm": pile_drift}
    checkpoint("second_epoch_recreated")
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield from until(movement.is_moving_on_ground, "The returning approach floor was missing", 12)
    assert not mooring or not movement.get_physics_volume().get_editor_property("water_volume")
    yield from walk(world, player, rider, movement, [approach, lip], deck, ramp)
    assert set(RESULT["walk"]["visited_deck_and_ramp"]) == {actor.get_path_name() for actor in [*deck, ramp]}
    if RENDER:
        yield from capture(world, player, movement, "recreated_deck_and_water", plan["yaw_deg"] + 222, -14)
    RESULT["second_epoch"] = {"layout": second, "walk": RESULT["walk"]}
    if mooring:
        RESULT["second_epoch"]["native_nearshore_swim"] = yield from swim_near_pier(rider, movement, plan, pool)
    assert region.is_region_visible(REGION) and not unreal.GameplayStatics.does_save_game_exist(
        f"ScalebornInventoryPIE_{SLOT}", 0)
    if INFILL and not INSTALLED:
        timber = second["timber"]
        assert timber == first["layout"]["timber"]
        assert timber["original_covered"] < timber["infilled_covered"] == timber["samples"], timber
    if NIGHT:
        yield from inspect_pier_lanterns(world, root, "recreated")
        assert RESULT["pier_lanterns"]["first"]["site"] != RESULT["pier_lanterns"]["recreated"]["site"]
        yield from capture_tunnel_lantern(world, region, player, rider, movement)
        checkpoint("night_tunnel_captured")
    if NIGHT or COMPARE_SEABED or (RENDER and INSTALLED_SHOULDERS):
        player.call_method("UnPossess")
        assert player.get_controlled_pawn() is None
        yield from until(lambda: region.get_streaming_status(REGION) == "out of range",
                         "The night replay did not release Northeast streaming", 90)
    if mooring:
        assert "beach_after_unload" in RESULT, "Both Fjordstead visits were recorded but the beach control failed"
    RESULT["passed"] = True


ENDING_PLAY = False


def tick(_delta):
    global ENDING_PLAY
    if ENDING_PLAY:
        if not LEVELS.is_in_play_in_editor():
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
    checkpoint("finished" if RESULT["passed"] else RESULT["stage"])
    if (NIGHT or COMPARE_SEABED or (RENDER and INSTALLED_SHOULDERS)) and LEVELS.is_in_play_in_editor():
        ENDING_PLAY = True
        LEVELS.editor_request_end_play()
        return
    unreal.unregister_slate_post_tick_callback(HANDLE)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
SEQUENCE = run()
HANDLE = unreal.register_slate_post_tick_callback(tick)
