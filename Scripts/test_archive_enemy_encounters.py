"""Verify archive enemy placements and combat playback through normal PIE AI."""

import json
import os
from pathlib import Path
from math import atan2, cos, degrees, radians, sin, sqrt
import sys
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "Scripts"))
from bind_archive_enemy_weapons import copy_source
from archive_enemy_grips import WEAPON_BONES, weapon_bone

LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
STATIC = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1]
PLACEMENTS = {
    "PirateBeach": (None, ("Orc_Raider", "Black_Orc")),
    "NortheastReach": ((235500, 227100, 4200), ("Orc_Warden", "Monkey_King")),
    "PostApocalypticDesert": ((0, 116500, 5200), ("Desert_Titan", "Orc_Monster")),
    "NativeAmericanVillage": ((0, -105000, 7100), ("Orc_Wieh", "Orc_Jil")),
    "VolcanoLand": ((562000, 275000, 18000), ("Crimson_Eyed_Hellhound", "Cinder_Hellhound", "Fire_Demon_Hellhound")),
    "MedievalKingdom": ((-118000, 0, 4300), ("Orc_Brute",)),
}
SELECTED = set(filter(None, os.environ.get("SCALEBORN_TEST_ARCHIVE_REGIONS", "").split(",")))
REPORT = {"passed": False, "regions": {}}
filename = "archive_enemy_live_verified" + ("_" + "_".join(sorted(SELECTED)) if SELECTED else "")
GRIP_PHASES = {"Run": .09, "Walk": .09, "Strike": .66, "AltStrike": .70, "PowerStrike": .70}
REQUIRED_GRIP_PHASES = GRIP_PHASES.keys() - {"Walk"}


def save():
    (PROJECT / "Saved" / (filename + ".json")).write_text(json.dumps(REPORT, indent=2), encoding="utf-8")


def wait_for(condition, timeout):
    until = monotonic() + timeout
    while not condition() and monotonic() < until:
        yield
    return bool(condition())


def vertices(dynamic):
    _, data, _ = unreal.GeometryScript_MeshQueries.get_all_vertex_positions(dynamic, False)
    return unreal.GeometryScript_List.convert_vector_list_to_array(data)


def prepare_grip(name, mesh):
    asset = mesh.get_skeletal_mesh_asset()
    points = vertices(copy_source(asset))
    bottom = min(point.z for point in points)
    height = max(point.z for point in points) - bottom
    idle = unreal.load_asset(asset.get_path_name().rsplit('/', 1)[0] + '/A_GatherIdle')
    poses = unreal.AnimPoseExtensions
    pose = poses.get_anim_pose_at_time(idle, 0, unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=asset))
    names = {str(bone): bone for bone in poses.get_bone_names(pose)}
    targets = {}
    for key in WEAPON_BONES[name]:
        bone = next(names[label] for label in (key, f"mixamorig_{key}", f"mixamorig:{key}") if label in names)
        ref = poses.get_ref_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
        prop = [point for point in points if weapon_bone(name, point.x / height, (point.z - bottom) / height, point.y / height) == key]
        # Sample both ends and both sides along the length of the prop in source coordinates.
        axes = [lambda p: p.z, lambda p: p.x, lambda p: p.y]
        axis = max(axes, key=lambda value: max(map(value, prop)) - min(map(value, prop)))
        prop.sort(key=axis)
        samples = [ref.inverse_transform_location(prop[round(i * (len(prop) - 1) / 9)]) for i in range(10)]
        targets[key] = (bone, samples)
    support = None
    if name == 'Black_Orc':
        right = poses.get_ref_bone_pose(pose, 'RightHand', unreal.AnimPoseSpaces.WORLD)
        left = poses.get_ref_bone_pose(pose, 'LeftHand', unreal.AnimPoseSpaces.WORLD)
        support = right.inverse_transform_location(left.translation)
    return targets, height, support


def grip_snapshot(mesh, targets, height):
    scene = unreal.GeometryScript_SceneUtils
    lod = unreal.GeometryScriptMeshReadLOD(lod_type=unreal.GeometryScriptLODType.MAX_AVAILABLE, lod_index=0)
    options = unreal.GeometryScriptCopyMeshFromComponentOptions(want_normals=False, want_tangents=False, requested_lod=lod)
    dynamic, local_to_world, outcome = scene.copy_mesh_from_component(mesh, unreal.DynamicMesh(), options, False)
    assert outcome == unreal.GeometryScriptOutcomePins.SUCCESS, 'Could not read the live skinned vertices'
    skinned = [point.to_tuple() for point in vertices(dynamic)]
    tolerance = height * .003
    scale = abs(local_to_world.scale3d.x)
    result = {}
    for key, (bone, samples) in targets.items():
        hand = mesh.get_socket_transform(bone)
        errors = []
        for point in samples:
            expected = local_to_world.inverse_transform_location(hand.transform_location(point))
            x, y, z = expected.to_tuple()
            nearby = ((px - x) ** 2 + (py - y) ** 2 + (pz - z) ** 2 for px, py, pz in skinned
                      if abs(px - x) <= tolerance and abs(py - y) <= tolerance and abs(pz - z) <= tolerance)
            errors.append(sqrt(min(nearby, default=float('inf'))))
        maximum = max(errors)
        result[key] = {'probes': len(samples), 'max_cm': round(maximum * scale, 4), 'tolerance_cm': round(tolerance * scale, 4)}
    return result


def run():
    assert SELECTED <= PLACEMENTS.keys(), f"Unknown regions: {SELECTED - PLACEMENTS.keys()}"
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    assert (yield from wait_for(EDITOR.get_game_world, 140)), "PIE initialization"
    world = EDITOR.get_game_world()
    controller = lambda: unreal.GameplayStatics.get_player_controller(world, 0)
    assert (yield from wait_for(lambda: controller() and controller().get_controlled_pawn(), 60)), "Scarlett did not spawn"
    pc = controller()
    rider = pc.get_controlled_pawn()
    controls = rider.get_component_by_class(unreal.CharacterMovementComponent)
    rider.set_editor_property('can_be_damaged', False)
    streaming, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    unreal.SystemLibrary.execute_console_command(world, "s.LevelStreamingActorsUpdateTimeLimit 100", pc)
    unreal.SystemLibrary.execute_console_command(world, "s.UnregisterComponentsTimeLimit 50", pc)

    def trace(a, b, ignored):
        return unreal.SystemLibrary.line_trace_single_for_objects(world, a, b, STATIC, False, ignored,
                                                                 unreal.DrawDebugTrace.NONE, True)

    def place(point):
        rider.set_actor_location(point, False, True)
        controls.stop_movement_immediately()
        controls.set_movement_mode(unreal.MovementMode.MOVE_NONE)

    def read(region, expected):
        return {str(actor.get_population_id()): actor for actor in
                unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornPopulationCharacter)
                if str(actor.get_population_region()) == region and str(actor.get_population_id()) in expected}

    def duel(enemy, state):
        for kind in (unreal.ScalebornPopulationCharacter, unreal.ScalebornBeachSentry, unreal.ScalebornWorldBoss):
            for actor in unreal.GameplayStatics.get_all_actors_of_class(world, kind):
                actor.set_actor_tick_enabled(actor == enemy)
        mesh = enemy.get_component_by_class(unreal.SkeletalMeshComponent)
        mesh.set_editor_property('visibility_based_anim_tick_option', unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)

        def approach(distance, yaws=(0, 90, 180, -90, 45, -45, 135, -135), *, chase=False):
            at = enemy.get_actor_location()
            foot = at - unreal.Vector(0, 0, enemy.capsule_component.get_scaled_capsule_half_height())
            rider_height = rider.capsule_component.get_scaled_capsule_half_height()
            step = enemy.capsule_component.get_scaled_capsule_radius() + 25
            for yaw in yaws:
                direction = unreal.Vector(cos(radians(yaw)), sin(radians(yaw)), 0)
                if chase:
                    for ahead in (step, step + 40, step + 85):
                        probe = foot + direction * ahead
                        floor = trace(probe + unreal.Vector(0, 0, 55), probe - unreal.Vector(0, 0, 75), [enemy, rider])
                        if not floor or floor.to_tuple()[7].z < .68:
                            break
                    else:
                        floor = True
                    if floor is not True:
                        continue
                point = foot + direction * distance
                ground = trace(point + unreal.Vector(0, 0, 90), point - unreal.Vector(0, 0, 120), [enemy, rider])
                if not ground:
                    continue
                destination = ground.to_tuple()[5] + unreal.Vector(0, 0, rider_height + 5)
                eye = at + unreal.Vector(0, 0, enemy.capsule_component.get_scaled_capsule_half_height() * .34)
                if not trace(eye, destination, [enemy, rider]):
                    place(destination)
                    return True
            return False

        strikes = {"Idle", "Alert", "Run", "Walk", "Strike", "AltStrike", "FollowUp", "Recover", "Guard", "PowerStrike", "Threaten", "EvadeLeft", "EvadeRight"}
        name = str(enemy.get_population_id())
        grips = {}
        targets, height, support = prepare_grip(name, mesh) if name in WEAPON_BONES else ({}, None, None)
        phase_times = {}
        if targets:
            folder = mesh.get_skeletal_mesh_asset().get_path_name().rsplit('/', 1)[0]
            for action, threshold in GRIP_PHASES.items():
                sequence = unreal.load_asset(f'{folder}/A_Gather{action}') if action not in {'Run', 'Walk'} else None
                phase_times[action] = sequence.get_play_length() * threshold if sequence else threshold
        support_max = 0
        next_walk_attempt = 0
        walk_attempt = 0
        next_run_attempt = 1.65
        run_attempt = 0
        start_distance = 740 if name == 'Monkey_King' else (680 if name == 'Fire_Demon_Hellhound' else 500 if targets and name != 'Orc_Brute' else 420)
        assert approach(start_distance, chase=True) or approach(start_distance) or approach(110), "No clear approach to the enemy"
        start = unreal.GameplayStatics.get_time_seconds(world)
        max_wall = monotonic() + 70
        while monotonic() < max_wall and unreal.GameplayStatics.get_time_seconds(world) - start < 24:
            action = str(enemy.get_population_action())
            clip = str(enemy.get_population_clip())
            if action in strikes and clip != "None":
                sample = state.setdefault(action, {'clip': clip, 'observed_seconds': []})
                position = round(mesh.get_position(), 3)
                if len(sample['observed_seconds']) < 16 and position not in sample['observed_seconds']:
                    sample['observed_seconds'].append(position)
                if action in phase_times and action not in grips and position >= phase_times[action]:
                    props = grip_snapshot(mesh, targets, height)
                    grips[action] = {'seconds': position, 'props': props}
                    unreal.log(f"ARCHIVE_GRIP_LIVE {name} {action} {json.dumps(grips[action])}")
                if support is not None and position >= .02:
                    right = mesh.get_socket_transform('RightHand')
                    observed = right.inverse_transform_location(mesh.get_socket_location('LeftHand'))
                    support_max = max(support_max, (observed - support).length())
            if action in {"Alert", "Run", "Walk", "Idle"}:
                elapsed = unreal.GameplayStatics.get_time_seconds(world) - start
                if targets and 'Run' not in grips and next_run_attempt <= elapsed < 9 and action != 'Run':
                    yaw = (run_attempt + 1) * 90
                    approach(start_distance, (yaw, yaw + 45, yaw - 45, yaw + 90, yaw + 180), chase=True)
                    next_run_attempt = elapsed + 1.2
                    run_attempt += 1
                if targets and 'Run' in grips and 'Walk' not in grips and next_walk_attempt <= elapsed < 9:
                    offset = rider.get_actor_location() - enemy.get_actor_location()
                    yaw = degrees(atan2(offset.y, offset.x)) + (0, 180, 90, -90)[walk_attempt % 4]
                    approach(620 if name == 'Monkey_King' else 280, (yaw, yaw + 90, yaw - 90, yaw + 180))
                    next_walk_attempt = elapsed + .65
                    walk_attempt += 1
                if ('Walk' in grips and elapsed > 2) or elapsed > (9 if targets else 2):
                    approach(115)
            if ((not targets or REQUIRED_GRIP_PHASES <= grips.keys())
                    and all(key in state and len(state[key]['observed_seconds']) >= 2 for key in ("Run", "PowerStrike", "FollowUp", "Strike", "AltStrike"))):
                break
            yield
        assert {"Alert", "Strike", "AltStrike", "Guard", "PowerStrike"} <= state.keys(), state
        assert all(item['clip'] == f"A_Gather{action}" or (action == 'Walk' and item['clip'] == 'A_Walking')
                   for action, item in state.items()), state
        assert all(len(state[key]['observed_seconds']) >= 2 for key in ("Run", "Strike", "AltStrike", "PowerStrike")), state
        if targets:
            state['WeaponGrips'] = grips
            assert REQUIRED_GRIP_PHASES <= grips.keys(), f"Missing grip checks: {REQUIRED_GRIP_PHASES - grips.keys()}"
            for action, data in grips.items():
                for prop, result in data['props'].items():
                    assert result['max_cm'] <= result['tolerance_cm'], (action, prop, result)
        if support is not None:
            state['SupportHandDriftCm'] = round(support_max * abs(mesh.get_world_scale().x), 4)
            assert support_max <= height * .002, f"Support hand moved {support_max:.2f} cm relative to the grip"
        unreal.GameplayStatics.apply_damage(enemy, 5, pc, rider, unreal.DamageType)
        reaction = str(enemy.get_population_clip())
        expected_reaction = "A_GatherReact" if "Hellhound" in name else "A_SuppliedHit"
        assert reaction.startswith(expected_reaction), reaction
        unreal.GameplayStatics.apply_damage(enemy, 2000, pc, rider, unreal.DamageType)
        defeated = str(enemy.get_population_clip())
        assert enemy.get_population_health() == 0 and defeated in ("A_GatherFall", "A_GatherFallBack"), defeated
        state.update(Reaction=reaction, Defeat=defeated)

    for region, (at, expected) in PLACEMENTS.items():
        if (SELECTED and region not in SELECTED):
            continue
        unreal.log(f"ARCHIVE_ENEMY_BEGIN {region}")
        result = {"enemies": {}, "combat": {}, "errors": []}
        REPORT["regions"][region] = result
        if at:
            place(unreal.ScalebornFabRegions.move_legacy_region_position(region, unreal.Vector(*at)))
        if at and not (yield from wait_for(lambda: streaming.is_region_visible(region), 400)):
            result["errors"].append(streaming.get_streaming_status(region))
            save()
            continue
        yield from wait_for(lambda: len(read(region, expected)) == len(expected), 55)
        actors = read(region, expected)
        for name, actor in actors.items():
            point = actor.get_actor_location()
            foot = point - unreal.Vector(0, 0, actor.capsule_component.get_scaled_capsule_half_height())
            ground = bool(trace(foot + unreal.Vector(0, 0, 40), foot - unreal.Vector(0, 0, 85), [actor, rider]))
            mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent).get_skeletal_mesh_asset()
            clip = str(actor.get_population_clip())
            result["enemies"][name] = {"location": point.to_tuple(), "grounded": ground, "clip": clip,
                                       "skeletal_mesh": mesh.get_path_name() if mesh else None}
            if not ground or not mesh or clip == "None" or not actor.actor_has_tag("ScalebornRegionalEnemy"):
                result["errors"].append(f"{name} failed the spawn check")
        result["errors"].extend(f"Missing {name}" for name in sorted(set(expected) - actors.keys()))
        for name, actor in actors.items():
            result["combat"][name] = {}
            try:
                yield from duel(actor, result["combat"][name])
            except Exception:
                result["errors"].append(name + "\n" + traceback.format_exc())
            save()
        unreal.log(f"ARCHIVE_ENEMY_REGION {region} {json.dumps(result)}")
        save()
    REPORT["passed"] = all(not region["errors"] for region in REPORT["regions"].values())


sequence = run()


def tick(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
        unreal.log_error(REPORT["error"])
    save()
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
