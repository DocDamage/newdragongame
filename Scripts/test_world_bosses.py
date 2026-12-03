"""Exercise the seven world bosses and collect their actual defeat-gated shards in PIE."""

import ast
import json
import os
from pathlib import Path
import re
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
SELECTED = [name for name in os.environ.get("SCALEBORN_BOSS_TEST", "").split(",") if name]
VARIETY = os.environ.get("SCALEBORN_BOSS_TEST_VARIETY") == "1"
SIGNATURES = os.environ.get("SCALEBORN_BOSS_TEST_SIGNATURES") == "1"
EXTENDED = os.environ.get("SCALEBORN_BOSS_TEST_EXTENDED") == "1"
AIR_DEFEAT = os.environ.get("SCALEBORN_BOSS_TEST_AIR_DEFEAT") == "1"
PHASE_RUN = os.environ.get("SCALEBORN_INFERNAL_PHASE_RUN")
RECORD_ENVELOPE = bool(PHASE_RUN) or os.environ.get("SCALEBORN_BOSS_TEST_ENVELOPE") == "1"
RECORD_SKINNED = bool(PHASE_RUN) or (RECORD_ENVELOPE and os.environ.get("SCALEBORN_BOSS_TEST_SKINNED") == "1")
PHASE_SAMPLE_FRAMES = (4, 12, 18, 27, 39)
SKINNED_SAMPLE_FRAMES = {
    "IDLE": (4, 12), "MOVE": (4, 8), "ATTACK": (4, 12), "RUSH": (4, 12),
    "AERIAL_RISE": (4, 12), "AERIAL_DIVE": (4, 12), "AERIAL_LAND": (4, 12),
    "PHASE": PHASE_SAMPLE_FRAMES,
}
AERIAL_HEIGHT = {"Reaper": 330, "Vaelith": 242, "Infernal": 360}
ENVELOPE_BONES = {
    "Infernal": {"head": "Bip01-HeadNub", "left_foot": "Bip01-L-Foot", "right_foot": "Bip01-R-Foot",
                 "left_wing": "L_Wing06", "right_wing": "R_Wing06"},
}
BOSSES = {
    "Empress": ("Boss.Empress", None, None),
    "Reaper": ("Oath.Wreck", None, None),
    "Pharaoh": ("Oath.Desert", "PostApocalypticDesert", (0, 116500, 5200)),
    "Vaelith": ("Boss.Vaelith", "NativeAmericanVillage", (0, -105000, 4100)),
    "Revenant": ("Oath.Keep", "MedievalKingdom", (-118000, 0, 3100)),
    "Spider": ("Oath.Cave", "DragonCave", (154550, -192, 9300)),
    "Infernal": ("Oath.Volcano", "VolcanoLand", (562000, 275000, 10400)),
}
HELPERS = PROJECT / "Scripts/test_rider_animation_catalog.py"
tree = ast.parse(HELPERS.read_text(encoding="utf8"))
exec(compile(ast.Module([n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name in {"frames", "until"}], type_ignores=[]),
             str(HELPERS), "exec"))
results = {}
envelopes = {}
active_measurement = None


def isolated_phase_output():
    assert SELECTED == ["Infernal"] and not (EXTENDED or SIGNATURES or VARIETY or AIR_DEFEAT)
    assert re.fullmatch(r"[a-f0-9]{8}", PHASE_RUN)
    slot = f"InfernalPhase{PHASE_RUN}"
    profile = Path(os.environ["SCALEBORN_INFERNAL_PHASE_PROFILE"]).resolve()
    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())).resolve()
    assert saved == profile / f"Saved_{slot}"
    assert f"-ScalebornFixtureSlot={slot}" in unreal.SystemLibrary.get_command_line()
    assert not unreal.GameplayStatics.does_save_game_exist(f"ScalebornInventoryPIE_{slot}", 0)
    return saved / "PlanVerification"


PHASE_OUTPUT = isolated_phase_output() if PHASE_RUN else None


def sample_active_boss():
    name, boss, mesh = active_measurement
    action = boss.get_boss_action().name
    center, half_size, _ = unreal.SystemLibrary.get_component_bounds(mesh)
    origin = boss.capsule_component.get_world_location()
    local_center = center - origin
    minimum = (local_center - half_size).to_tuple()
    maximum = (local_center + half_size).to_tuple()
    rows = envelopes[name]["actions"]
    if action not in rows:
        unreal.log(f"SCALEBORN BOSS ENVELOPE {name} {action} {boss.get_active_boss_clip()}")
    row = rows.setdefault(action, {
        "clips": [],
        "frames": 0,
        "min_relative_to_capsule_cm": list(minimum),
        "max_relative_to_capsule_cm": list(maximum),
        "largest_world_box_cm": [0, 0, 0],
    })
    clip = str(boss.get_active_boss_clip())
    if clip not in row["clips"]:
        row["clips"].append(clip)
    row["frames"] += 1
    if RECORD_SKINNED and name == "Infernal" and clip != "None":
        # Avoid sampling a new action before its single-node pose receives an update.
        same_clip_calls = row.setdefault("skinned_clip_update_counts", {})
        clip_calls = same_clip_calls.get(clip, 0) + 1
        same_clip_calls[clip] = clip_calls
        if clip_calls in SKINNED_SAMPLE_FRAMES.get(action, ()):
            label = f"{action.lower()}_{clip_calls:02d}"
            row.setdefault("skinned_sample_requests", []).append(label)
            command = f"scaleborn.TestInfernalSkinnedBounds {action.replace('_', '')} {label}"
            unreal.SystemLibrary.execute_console_command(EDITOR.get_game_world(), command)
    for axis in range(3):
        row["min_relative_to_capsule_cm"][axis] = min(row["min_relative_to_capsule_cm"][axis], minimum[axis])
        row["max_relative_to_capsule_cm"][axis] = max(row["max_relative_to_capsule_cm"][axis], maximum[axis])
        row["largest_world_box_cm"][axis] = max(row["largest_world_box_cm"][axis], maximum[axis] - minimum[axis])
    if joints := envelopes[name].get("bone_witnesses"):
        points = {label: mesh.get_socket_location(bone) for label, bone in joints.items()}
        lowest_foot = min(points["left_foot"].z, points["right_foot"].z)
        observations = {
            "vertical_head_to_foot_joint_cm": points["head"].z - lowest_foot,
            "lowest_foot_joint_relative_to_capsule_cm": lowest_foot - origin.z,
            "outer_wing_joint_span_cm": (points["right_wing"] - points["left_wing"]).length(),
        }
        for metric, value in observations.items():
            ends = row.setdefault(metric, {"min": value, "max": value})
            ends["min"] = min(ends["min"], value)
            ends["max"] = max(ends["max"], value)


def run():
    global active_measurement
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE did not start", 180)
    world = EDITOR.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    stats = player.get_fab_gameplay()
    half = rider.capsule_component.get_scaled_capsule_half_height()
    regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    static = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1]
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) > 1.5 and movement.is_moving_on_ground(),
                     "Scarlett did not settle on the coast before the expedition", 45)

    def actors(cls):
        return unreal.GameplayStatics.get_all_actors_of_class(world, cls)

    def find_boss(encounter):
        return next((a for a in actors(unreal.ScalebornWorldBoss) if str(a.get_encounter_id()) == encounter), None)

    def teleport(to, yaw=None, ground=False):
        movement.stop_movement_immediately()
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING if ground else unreal.MovementMode.MOVE_NONE)
        rot = unreal.Rotator(yaw=rider.get_actor_rotation().yaw if yaw is None else yaw)
        rider.set_actor_location_and_rotation(to, rot, False, True)
        player.set_control_rotation(rot)

    def trace(a, b, ignored):
        return unreal.SystemLibrary.line_trace_single_for_objects(world, a, b, static, False, ignored, unreal.DrawDebugTrace.NONE, True)

    def battle_spot(boss, distance, room_for_step=False, favor_retreat=False, favor_charge=False, arena_center=None):
        origin = boss.get_actor_location()
        capsule = boss.get_component_by_class(unreal.CapsuleComponent)
        floor = origin.z - capsule.get_scaled_capsule_half_height()
        choices = []
        for yaw in (0, 45, 90, 135, 180, -45, -90, -135):
            direction = unreal.MathLibrary.get_forward_vector(unreal.Rotator(yaw=yaw))
            target = origin + direction * distance
            if trace(origin + unreal.Vector(0, 0, 30), target, [boss, rider]):
                continue
            arena_distance = (target - arena_center).length() if arena_center is not None else 0
            if not (room_for_step or favor_retreat or favor_charge):
                if arena_center is None:
                    return target
                choices.append((0, -arena_distance, target))
                continue
            right = unreal.Vector(-direction.y, direction.x, 0)
            clear = 0
            for index, step in enumerate((-direction, right, -right, direction)):
                end = origin + step * 176
                if trace(origin, end, [boss, rider]):
                    continue
                hit = trace(unreal.Vector(end.x, end.y, floor + 85), unreal.Vector(end.x, end.y, floor - 65), [boss, rider])
                if hit and hit.to_tuple()[7].z > .69:
                    favored = (favor_retreat and index == 0) or (favor_charge and index == 3)
                    clear += 4 if favored else 1
            choices.append((clear, -arena_distance, target))
        if choices:
            return max(choices, key=lambda entry: entry[:2])[2]
        raise AssertionError(f"No open line around {boss.get_encounter_id()} from {origin}")

    def boss_clip(boss):
        return str(boss.get_active_boss_clip())

    def aerial_spot(boss, height, arena_center=None):
        start = boss.get_actor_location()
        apex = start + unreal.Vector(0, 0, height)
        capsule = boss.get_component_by_class(unreal.CapsuleComponent)
        radius = capsule.get_scaled_capsule_radius()
        half_height = capsule.get_scaled_capsule_half_height()
        ignored = [boss, rider]
        if arena_center is not None:
            ascent = unreal.SystemLibrary.capsule_trace_single_for_objects(
                world, start, apex, radius, half_height, static, False, ignored, unreal.DrawDebugTrace.NONE, True)
            if ascent:
                return None
        choices = []
        for yaw in (0, 45, 90, 135, 180, -45, -90, -135):
            direction = unreal.MathLibrary.get_forward_vector(unreal.Rotator(yaw=yaw))
            target = start + direction * 750
            if trace(start + unreal.Vector(0, 0, 35), target, ignored):
                continue
            end = start + direction * 510
            floor = trace(end + unreal.Vector(0, 0, 100), end - unreal.Vector(0, 0, half_height + 155), ignored)
            if not floor or floor.to_tuple()[7].z < .72:
                continue
            landing = floor.to_tuple()[5] + unreal.Vector(0, 0, half_height + 12)
            if abs(landing.z - start.z) > 130:
                continue
            if not unreal.SystemLibrary.capsule_trace_single_for_objects(
                    world, apex, landing, radius, half_height, static, False, ignored, unreal.DrawDebugTrace.NONE, True):
                if arena_center is None:
                    return target
                choices.append(((target - arena_center).length(), target))
        if arena_center is not None:
            return min(choices, key=lambda entry: entry[0])[1] if choices else None
        raise AssertionError(f"No collision-free aerial lane around {boss.get_encounter_id()}")

    def tap(key):
        player.simulate_key(key, True)
        yield from frames(2)
        player.simulate_key(key, False)
        yield from frames(2)

    def approach_shard(shard):
        at = shard.get_actor_location()
        for yaw in (0, 90, 180, -90, 45, -45, 135, -135):
            direction = unreal.MathLibrary.get_forward_vector(unreal.Rotator(yaw=yaw))
            teleport(at - direction * 115 + unreal.Vector(0, 0, half + 25), yaw, ground=True)
            yield from frames(12)
            if movement.is_moving_on_ground() and "Shattered Oath" in player.get_traversal_prompt():
                return
        raise AssertionError(f"Shard {shard.get_gate_id()} is unreachable")

    def verify(name):
        global active_measurement
        encounter, region, travel = BOSSES[name]
        if region:
            if RECORD_ENVELOPE and name == "Infernal":
                destination = unreal.ScalebornFabRegions.get_region_center(region)
                destination.z = 60000
            else:
                destination = unreal.ScalebornFabRegions.move_legacy_region_position(region, unreal.Vector(*travel))
            teleport(destination)
            unreal.log(f"SCALEBORN BOSS streaming {region}")
            yield from frames(25)

            def region_loaded():
                if RECORD_ENVELOPE and name == "Infernal" and (rider.get_actor_location() - destination).length() > 250:
                    assert player.get_controlled_pawn() == rider, "Scarlett lost possession while staging the arena"
                    unreal.log(f"SCALEBORN BOSS restaging {region} from {rider.get_actor_location()} to {destination}")
                    teleport(destination)
                return regions.is_region_visible(region)

            try:
                yield from until(region_loaded, f"{region} did not become visible", 180)
            except AssertionError as error:
                raise AssertionError(f"{error}. {regions.get_streaming_status(region)}. Rider at {rider.get_actor_location()},"
                                     f" requested {destination}") from error
        yield from until(lambda: find_boss(encounter), f"Boss {name} did not spawn", 15)
        boss = find_boss(encounter)
        for other in actors(unreal.ScalebornWorldBoss):
            other.set_actor_tick_enabled(False)
        for sentry in actors(unreal.ScalebornBeachSentry):
            sentry.set_actor_tick_enabled(False)
        mesh = boss.get_component_by_class(unreal.SkeletalMeshComponent)
        assert mesh.get_skeletal_mesh_asset().get_name() == f"SK_{name}"
        assert boss_clip(boss) == f"A_{name}_Idle"
        if RECORD_ENVELOPE:
            capsule = boss.capsule_component
            envelopes[name] = {"mesh": mesh.get_skeletal_mesh_asset().get_path_name(),
                "world_scale": mesh.get_world_scale().to_tuple(), "capsule_radius_cm": capsule.get_scaled_capsule_radius(),
                "capsule_half_height_cm": capsule.get_scaled_capsule_half_height(), "actions": {}}
            if bones := ENVELOPE_BONES.get(name):
                missing = [bone for bone in bones.values() if not mesh.does_socket_exist(bone)]
                assert not missing, f"{name} envelope bones are absent: {missing}"
                mesh.set_editor_property("visibility_based_anim_tick_option",
                                         unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
                envelopes[name]["bone_witnesses"] = bones
            active_measurement = (name, boss, mesh)
            sample_active_boss()
        shard = next((a for a in actors(unreal.ScalebornOathShard) if str(a.get_gate_id()) == encounter), None)
        before = player.get_oath_shard_count()
        if encounter.startswith("Oath."):
            assert shard and not player.is_oath_boss_defeated(encounter)
            yield from approach_shard(shard)
            yield from tap("E")
            assert player.get_oath_shard_count() == before

        def wait_state(state, note=None):
            try:
                yield from until(lambda: boss.get_boss_action() == state, note or f"{name} missed {state}", 12)
            except AssertionError as miss:
                offset = rider.get_actor_location() - boss.get_actor_location()
                raise AssertionError(f"{miss}. Action {boss.get_boss_action()}, HP {boss.get_health()}, rider offset {offset}") from miss
            assert boss_clip(boss) == f"A_{name}_{state.name.title().replace('_', '')}", boss_clip(boss)

        def watch_sidestep():
            yield from until(lambda: boss.get_boss_action() in sides, f"{name} did not strafe between attacks", 12)
            state = boss.get_boss_action()
            yield from wait_state(state)
            before_step = boss.get_actor_location()
            yield from until(lambda: (boss.get_actor_location() - before_step).length() >= 18,
                              f"{name} played a strafe without stepping", 4)
            return state

        action = unreal.ScalebornBossAction
        sides = (action.STRAFE_LEFT, action.STRAFE_RIGHT)
        start = boss.get_actor_location()
        teleport(battle_spot(boss, 1165))
        boss.set_actor_tick_enabled(True)
        yield from wait_state(action.INTRO)
        if PHASE_RUN:
            stand = battle_spot(boss, 1040, room_for_step=True, arena_center=start)
            floor = trace(stand + unreal.Vector(0, 0, 190), stand - unreal.Vector(0, 0, 520), [boss, rider])
            assert floor and floor.to_tuple()[7].z > .69, "The staged approach lacks a walkable arena floor"
            hit = floor.to_tuple()
            teleport(hit[5] + unreal.Vector(0, 0, half + 14), ground=True)
            boss_move = boss.get_component_by_class(unreal.CharacterMovementComponent)
            yield from until(lambda: movement.is_moving_on_ground() and boss_move.is_moving_on_ground()
                             and boss.get_boss_action() != action.INTRO, "Actors did not settle in the actual arena", 12)
            max_hp = boss.get_maximum_health()
            assert boss.get_health() == max_hp
            taken = unreal.GameplayStatics.apply_damage(boss, max_hp * .58, player, rider, None)
            post_hit = boss.get_health()
            assert taken > 0 and max_hp * .24 < post_hit <= max_hp * .46, (taken, post_hit)
            yield from wait_state(action.PHASE)
            native_floors = []
            while boss.get_boss_action() == action.PHASE:
                assert len(native_floors) < 120 and boss_move.is_moving_on_ground()
                root = boss.get_actor_location()
                half_boss = boss.capsule_component.get_scaled_capsule_half_height()
                ground = trace(root + unreal.Vector(0, 0, 35), root - unreal.Vector(0, 0, half_boss + 85),
                               [boss, rider]).to_tuple()
                assert ground[0] and ground[7].z > .69 and ground[9].actor_has_tag("VolcanoLand"), ground
                native_floors.append({"component": ground[10].get_path_name(), "impact_cm": list(ground[5].to_tuple()),
                                      "capsule_base_cm": root.z - half_boss})
                yield from frames(1)
            assert boss.get_health() == post_hit and regions.is_region_visible(region)
            samples = envelopes[name]["actions"]["PHASE"]["skinned_sample_requests"]
            assert samples == [f"phase_{frame:02d}" for frame in PHASE_SAMPLE_FRAMES], samples
            return {"phase_entered": True, "phase_clip": "A_Infernal_Phase", "damage_taken": taken,
                    "maximum_hp": max_hp, "hp_at_phase": post_hit, "next_action": boss.get_boss_action().name,
                    "arena_floors": native_floors, "skinned_sample_requests": samples}
        if EXTENDED:
            yield from wait_state(action.CHALLENGE)
            assert str(boss.get_encounter_line()).strip()
        yield from wait_state(action.MOVE)
        yield from until(lambda: (boss.get_actor_location() - start).length() > 55, f"{name} played gait without moving", 6)
        teleport(battle_spot(boss, 290))
        yield from wait_state(action.ATTACK)
        marker = next(c for c in boss.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == "BossStrikeMarker")
        assert marker.is_visible(), "Strike marker did not display"
        # The same wind-up must miss when Scarlett leaves the circle.
        health = stats.get_health()
        teleport(battle_spot(boss, 1170))
        yield from until(lambda: not marker.is_visible(), "Attack marker stayed active", 8)
        assert stats.get_health() >= health - .5, f"{name} hit from outside the telegraph"
        damage = None
        if not EXTENDED:
            teleport(battle_spot(boss, 336, room_for_step=True))
            first_side = yield from watch_sidestep()
            teleport(battle_spot(boss, 286))
            yield from wait_state(action.SPECIAL)
            target = boss.get_strike_center() + unreal.Vector(0, 0, half + 12)
            if (target - boss.get_actor_location()).length() < 120:
                target = battle_spot(boss, 218)
            teleport(target)
            yield from until(lambda: stats.get_health() < health - 5, f"{name}'s special dealt no damage", 10)
            damage = round(health - stats.get_health())

        def strike_damage(message):
            previous = stats.get_health()
            at = boss.get_strike_center() + unreal.Vector(0, 0, half + 12)
            if (at - boss.get_actor_location()).length() < 145:
                at = battle_spot(boss, 205)
            teleport(at)
            yield from until(lambda: stats.get_health() < previous - 5, message, 8)
            return round(previous - stats.get_health())

        def more_moves():
            teleport(battle_spot(boss, 750, favor_charge=True))
            yield from wait_state(action.RUSH)
            rush_start = boss.get_actor_location()
            assert marker.is_visible(), "The charge lacked a warning"
            rush_damage = yield from strike_damage("The charge did not deal damage inside its warning")
            rush_delta = boss.get_actor_location() - rush_start
            assert rush_delta.x * rush_delta.x + rush_delta.y * rush_delta.y > 65**2, "The charge stayed in place"

            # Give the boss room to choose attacks, dodge the ordinary tells, and bait its feint.
            for _ in range(5):
                teleport(battle_spot(boss, 225, room_for_step=True))
                yield from until(lambda: boss.get_boss_action() in (action.ATTACK, action.SPECIAL, action.FEINT)
                                 and marker.is_visible(), "No close-range attack to bait", 13)
                if boss.get_boss_action() == action.FEINT:
                    break
                teleport(battle_spot(boss, 1165))
                yield from until(lambda: not marker.is_visible(), "The ordinary tell stayed active", 9)
            yield from wait_state(action.FEINT)
            before_feint = stats.get_health()
            yield from until(lambda: not marker.is_visible(), "The feint did not retract its warning", 7)
            assert boss.get_boss_action() == action.FEINT and stats.get_health() >= before_feint - .5
            yield from wait_state(action.FEINT_STRIKE)
            assert marker.is_visible(), "The real strike did not get its own warning"
            feint_damage = yield from strike_damage("The real strike after the feint did not deal damage")

            def wait_reaction_window():
                teleport(boss.get_actor_location() + unreal.Vector(0, 0, 2060))
                yield from until(lambda: boss.get_boss_action() in (action.IDLE, action.MOVE),
                                 "The boss did not disengage for the reaction test", 12)
                yield from frames(63)

            def face_scarlett(distance):
                at = battle_spot(boss, distance)
                heading = unreal.MathLibrary.find_look_at_rotation(boss.get_actor_location(), at)
                boss.set_actor_rotation(heading, True)
                teleport(at)

            yield from wait_reaction_window()
            face_scarlett(218)
            unreal.GameplayStatics.apply_damage(boss, 21, player, rider, None)
            yield from wait_state(action.HIT)
            unreal.GameplayStatics.apply_damage(boss, 21, player, rider, None)
            yield from wait_state(action.GUARD)
            blocked = unreal.GameplayStatics.apply_damage(boss, 30, player, rider, None)
            assert 10 < blocked < 18, f"Guard should reduce a frontal hit, took {blocked}"
            yield from wait_state(action.GUARD_IMPACT)
            yield from wait_state(action.COUNTER)
            counter_damage = yield from strike_damage("The counter did not deal damage")

            for side, state in ((-1, action.HIT_LEFT), (1, action.HIT_RIGHT)):
                yield from wait_reaction_window()
                teleport(boss.get_actor_location() + boss.get_actor_right_vector() * (side * 230))
                unreal.GameplayStatics.apply_damage(boss, 23, player, rider, None)
                yield from wait_state(state)

            yield from wait_reaction_window()
            face_scarlett(270)
            unreal.GameplayStatics.apply_damage(boss, boss.get_health() - boss.get_maximum_health() * .34, player, None, None)
            yield from wait_state(action.PHASE)
            unreal.GameplayStatics.apply_damage(boss, boss.get_health() - boss.get_maximum_health() * .19, player, None, None)
            assert 0 < boss.get_health() < boss.get_maximum_health() * .24, boss.get_health()
            yield from wait_state(action.DESPERATION)
            assert marker.is_visible(), "Last stand did not show a warning"
            before_last_stand = stats.get_health()
            teleport(battle_spot(boss, 1165))
            yield from until(lambda: not marker.is_visible(), "Last stand never resolved", 9)
            assert stats.get_health() >= before_last_stand - .5, "Last stand hit beyond its warning"
            teleport(boss.get_actor_location() - boss.get_actor_forward_vector() * 270)
            unreal.GameplayStatics.apply_damage(boss, boss.get_maximum_health() * 3, player, rider, None)
            yield from wait_state(action.DEATH_FORWARD)
            return {"rush_damage": rush_damage, "feint_damage": feint_damage, "guard_damage": blocked, "counter_damage": counter_damage,
                    "left_and_right_hits": True, "last_stand_dodged": True, "forward_collapse": True}

        def signature_moves():
            def disengage():
                teleport(boss.get_actor_location() + unreal.Vector(0, 0, 2050))
                yield from until(lambda: boss.get_boss_action() in (action.IDLE, action.MOVE), "Boss did not disengage", 12)

            for state, yaw in ((action.PIVOT_RIGHT, 134), (action.PIVOT_LEFT, -134)):
                yield from disengage()
                # Leave enough lane for the Empress to run outside her long-range mark.
                at = battle_spot(boss, 1330 if name == "Empress" else 1165)
                heading = unreal.MathLibrary.find_look_at_rotation(boss.get_actor_location(), at)
                boss.set_actor_rotation(unreal.Rotator(yaw=heading.yaw-yaw), True)
                teleport(at)
                yield from wait_state(state)
                yield from until(lambda: boss.get_actor_forward_vector().dot(at-boss.get_actor_location()) > .9*(at-boss.get_actor_location()).length(),
                                  f"{state} played without turning the boss", 5)
                yield from until(lambda: boss.get_boss_action() != state, f"{state} did not finish", 5)

            yield from wait_state(action.PURSUIT_START)
            # Keep Scarlett at the pivot's target so the chase stays inside the arena.
            yield from wait_state(action.PURSUIT_RUN)
            from_run = boss.get_actor_location()
            yield from until(lambda: (boss.get_actor_location() - from_run).length() >= 25, "The pursuit run never moved", 5)
            teleport(battle_spot(boss, 260))
            yield from wait_state(action.PURSUIT_STOP)

            yield from disengage()
            yield from frames(8)
            at = battle_spot(boss, 228)
            heading = unreal.MathLibrary.find_look_at_rotation(boss.get_actor_location(), at)
            boss.set_actor_rotation(heading, True)
            teleport(at)
            unreal.GameplayStatics.apply_damage(boss, 20, player, rider, None)
            yield from wait_state(action.HIT)
            unreal.GameplayStatics.apply_damage(boss, 20, player, rider, None)
            yield from wait_state(action.GUARD)
            break_type = unreal.ScalebornGuardBreakDamage
            assert unreal.GameplayStatics.apply_damage(boss, 50, player, rider, break_type) >= 49
            yield from wait_state(action.GUARD_BREAK)

            unreal.GameplayStatics.apply_damage(boss, boss.get_health() - boss.get_maximum_health() * .39, player, None, None)
            yield from wait_state(action.PHASE)
            yield from wait_state(action.ENRAGED_IDLE)
            yield from wait_state(action.SIGNATURE_WINDUP)
            assert marker.is_visible(), "Signature wind-up did not telegraph its first zone"
            first = boss.get_strike_center()
            yaw = marker.get_world_rotation()
            width = marker.get_world_scale().y * 50
            side = unreal.MathLibrary.get_right_vector(yaw)
            # Step just outside the narrow axis to verify the marked ellipse.
            teleport(first + side * (width + 36) + unreal.Vector(0, 0, half + 12))
            before_signature = stats.get_health()
            yield from wait_state(action.SIGNATURE_RELEASE)
            yield from until(lambda: not marker.is_visible(), "The first warning never resolved", 8)
            assert stats.get_health() >= before_signature - .5, "Damage extended beyond the first signature ellipse"
            yield from until(marker.is_visible, "The follow-up signature warning never appeared", 8)
            second = boss.get_strike_center()
            assert (second-first).length() > 15 or abs(marker.get_world_rotation().yaw-yaw.yaw) > 15
            dealt = yield from strike_damage("The second signature hit did not deal damage inside its warning")
            yield from wait_state(action.SIGNATURE_RECOVER)
            boss_before = boss.get_health()
            unreal.GameplayStatics.apply_damage(boss, 23, player, rider, None)
            assert boss.get_health() < boss_before, "The boss could not be punished during recovery"
            unreal.GameplayStatics.apply_damage(boss, boss.get_maximum_health() * 3, player, None, None)
            yield from wait_state(action.DEATH)
            return {"pursuit": True, "both_pivots": True, "guard_break": True, "enraged_idle": True,
                    "first_signature_dodged": True, "second_signature_damage": dealt, "signature_recovery": True}

        def extended_moves():
            # Keep the staged Infernal lane near its spawn so the actual arena leash remains active.
            arena_center = start if RECORD_ENVELOPE and name == "Infernal" else None

            def sequence_damage(message, prefer_forward=False):
                center = boss.get_strike_center()
                rotation = marker.get_world_rotation()
                scale = marker.get_world_scale()
                forward = unreal.MathLibrary.get_forward_vector(rotation) * (scale.x * 50)
                side = unreal.MathLibrary.get_right_vector(rotation) * (scale.y * 50)
                directions = ((.34, 0), (0, 0), (.6, 0), (0, .43), (0, -.43), (-.42, 0)) if prefer_forward else (
                    (0, 0), (-.42, 0), (0, .43), (0, -.43), (.34, 0), (.60, 0))
                eye = boss.get_actor_location() + unreal.Vector(0, 0, 35)
                for along, across in directions:
                    point = center + forward * along + side * across + unreal.Vector(0, 0, half + 12)
                    if (point - boss.get_actor_location()).length() >= 156 and not trace(eye, point, [boss, rider]):
                        teleport(point)
                        break
                else:
                    raise AssertionError(f"No visible point in {boss.get_boss_action()}'s warning at {center}")
                previous = stats.get_health()
                yield from until(lambda: stats.get_health() < previous - 5,
                                 f"{message}. Center {center}, target {point}, start {eye}", 8)
                return round(previous - stats.get_health())

            def dodge_warning(distance=None):
                assert marker.is_visible(), f"No warning for {boss.get_boss_action()}"
                previous = stats.get_health()
                if distance is None:
                    side = unreal.MathLibrary.get_right_vector(marker.get_world_rotation())
                    outside = boss.get_strike_center() + side * (marker.get_world_scale().y * 50 + 80)
                    teleport(outside + unreal.Vector(0, 0, half + 12))
                else:
                    teleport(battle_spot(boss, distance, arena_center=arena_center))
                yield from until(lambda: not marker.is_visible(), "The warning did not resolve", 8)
                assert stats.get_health() >= previous - .5, "Scarlett was hit outside the warning"

            def dodge_ordinary():
                teleport(battle_spot(boss, 282))
                yield from until(lambda: boss.get_boss_action() in (action.ATTACK, action.SPECIAL)
                                 and marker.is_visible(), "No ordinary attack to dodge", 15)
                yield from dodge_warning(1130)

            yield from dodge_ordinary()
            teleport(battle_spot(boss, 414 if name == "Empress" else 505))
            yield from wait_state(action.TAUNT)
            assert str(boss.get_encounter_line()).strip()

            yield from dodge_ordinary()
            teleport(battle_spot(boss, 282))
            combo = (action.COMBO_OPEN, action.COMBO_CROSS, action.COMBO_BREAK, action.COMBO_FINISH)
            combo_warnings = []
            combo_damage = 0
            for state in combo:
                yield from wait_state(state)
                assert marker.is_visible(), f"No warning for {state}"
                combo_warnings.append(tuple(round(v) for v in boss.get_strike_center().to_tuple()))
                if state == action.COMBO_BREAK:
                    combo_damage = yield from sequence_damage("Combo overhead missed inside its warning")
                else:
                    yield from dodge_warning()
            assert len(set(combo_warnings)) == len(combo)
            yield from wait_state(action.COMBO_RECOVER)

            aerial_damage = None
            if name in AERIAL_HEIGHT:
                teleport(battle_spot(boss, 750, favor_charge=True, arena_center=arena_center))
                yield from wait_state(action.RUSH)
                yield from dodge_warning(1120)
                yield from until(lambda: boss.get_boss_action() != action.RUSH, "Rush did not finish", 8)
                if arena_center is not None:
                    boss_move = boss.get_component_by_class(unreal.CharacterMovementComponent)
                    lane = {"staged_targets_cm": [], "frames_without_clear_static_lane": 0}
                    envelopes[name]["aerial_staging"] = lane
                    yield from until(boss_move.is_moving_on_ground, "Infernal did not ground after Rush", 6)
                    deadline = monotonic() + 12
                    while boss.get_boss_action() != action.AERIAL_RISE and monotonic() < deadline:
                        offset = rider.get_actor_location() - boss.get_actor_location()
                        distance = (offset.x ** 2 + offset.y ** 2) ** .5
                        if boss_move.is_moving_on_ground() and (not 685 <= distance <= 815 or abs(offset.z) > 150):
                            target = aerial_spot(boss, AERIAL_HEIGHT[name], arena_center)
                            if target is None:
                                lane["frames_without_clear_static_lane"] += 1
                            else:
                                teleport(target)
                                lane["staged_targets_cm"].append(tuple(round(v, 2) for v in target.to_tuple()))
                        yield from frames(1)
                    assert boss.get_boss_action() == action.AERIAL_RISE, (
                        f"Infernal missed the staged aerial rise with {len(lane['staged_targets_cm'])} target placements "
                        f"and {lane['frames_without_clear_static_lane']} blocked static preflights. "
                        f"Action {boss.get_boss_action()}, move {boss_move.movement_mode}")
                    assert boss_clip(boss) == "A_Infernal_AerialRise", boss_clip(boss)
                else:
                    teleport(aerial_spot(boss, AERIAL_HEIGHT[name]))
                    yield from wait_state(action.AERIAL_RISE)
                launch = boss.get_actor_location()
                yield from wait_state(action.AERIAL_DIVE)
                rise = boss.get_actor_location().z - launch.z
                assert rise >= AERIAL_HEIGHT[name] * .85, "Takeoff stayed on the ground"
                assert marker.is_visible(), "Dive lacked a landing warning"
                if AIR_DEFEAT:
                    unreal.GameplayStatics.apply_damage(boss, boss.get_maximum_health() * 3, player, None, None)
                    yield from wait_state(action.DEATH)
                    yield from until(lambda: boss.get_actor_location().z < launch.z + 45, "Defeated boss stayed aloft", 7)
                    assert not marker.is_visible(), "The dive warning survived the boss"
                    return {"air_defeat_landed": True}
                aerial_damage = yield from sequence_damage("The dive did not hit inside the landing warning", prefer_forward=True)
                yield from wait_state(action.AERIAL_LAND)
                landing = boss.get_actor_location() - launch
                assert landing.x * landing.x + landing.y * landing.y > 250**2, "Dive did not travel"
                movement = boss.get_component_by_class(unreal.CharacterMovementComponent)
                yield from until(movement.is_moving_on_ground, "The boss did not finish landing", 6)
                if arena_center is not None:
                    lane["completed"] = {"apex_rise_cm": rise, "landing_delta_cm": landing.to_tuple(),
                                         "damage": aerial_damage, "grounded": True}

            teleport(battle_spot(boss, 302, arena_center=arena_center))
            unreal.GameplayStatics.apply_damage(boss, boss.get_health() - boss.get_maximum_health() * .40, player, None, None)
            yield from wait_state(action.PHASE)
            yield from wait_state(action.PHASE_THREAT)
            assert str(boss.get_encounter_line()).strip()
            yield from wait_state(action.SIGNATURE_WINDUP)
            teleport(battle_spot(boss, 1130, arena_center=arena_center))
            yield from wait_state(action.SIGNATURE_RECOVER)
            teleport(battle_spot(boss, 302, arena_center=arena_center))
            yield from wait_state(action.PHASE_STRIKE)
            yield from dodge_warning()
            yield from wait_state(action.PHASE_RECOVER)
            teleport(battle_spot(boss, 302, arena_center=arena_center))
            unreal.GameplayStatics.apply_damage(boss, boss.get_health() - boss.get_maximum_health() * .31, player, None, None)
            yield from wait_state(action.SUPER_CHARGE)
            assert marker.is_visible(), "Super wind-up lacked an opening warning"
            yield from wait_state(action.SUPER_FIRST)
            first = boss.get_strike_center()
            first_yaw = marker.get_world_rotation().yaw
            yield from dodge_warning()
            yield from wait_state(action.SUPER_FINAL)
            assert marker.is_visible()
            assert (boss.get_strike_center() - first).length() > 30 or abs(marker.get_world_rotation().yaw - first_yaw) > 15
            super_damage = yield from sequence_damage("The super's last strike did not hit inside its warning")
            yield from wait_state(action.SUPER_RECOVER)
            assert unreal.GameplayStatics.apply_damage(boss, 19, player, rider, None) >= 18
            unreal.GameplayStatics.apply_damage(boss, boss.get_maximum_health() * 3, player, None, None)
            yield from wait_state(action.DEATH)
            return {"challenge": True, "taunt": True, "combo_beats": len(combo), "combo_damage": combo_damage,
                    "phase_threat": True, "phase_strike": True, "super_damage": super_damage, "aerial_damage": aerial_damage}

        extra_checks = {}
        if EXTENDED:
            extra_checks = yield from extended_moves()
        elif SIGNATURES:
            extra_checks = yield from signature_moves()
        elif VARIETY:
            extra_checks = yield from more_moves()
        else:
            teleport(battle_spot(boss, 336, room_for_step=True))
            second_side = yield from watch_sidestep()

            teleport(battle_spot(boss, 228, room_for_step=True))
            yield from wait_state(action.ATTACK)
            before_primary = stats.get_health()
            yield from until(lambda: stats.get_health() < before_primary - 5, "The standard strike missed", 8)
            yield from wait_state(action.FOLLOW_UP)
            before_followup = stats.get_health()
            assert marker.is_visible(), "The follow-up must telegraph separately"
            yield from until(lambda: stats.get_health() < before_followup - 5, "The follow-up did not land", 8)
            followup_damage = round(before_followup - stats.get_health())
            teleport(battle_spot(boss, 160, favor_retreat=True))
            yield from wait_state(action.BACKSTEP)
            retreat_from = boss.get_actor_location()
            yield from until(lambda: (boss.get_actor_location() - retreat_from).length() >= 18, "Backstep did not create space", 4)

            teleport(battle_spot(boss, 257))
            yield from until(lambda: boss.get_boss_action() in (action.ATTACK, action.SPECIAL),
                              "Combat did not resume after the backstep", 12)
            if boss.get_boss_action() == action.ATTACK:
                teleport(battle_spot(boss, 1165))
                yield from until(lambda: not marker.is_visible(), "Could not avoid the standard strike", 8)
                teleport(battle_spot(boss, 286))
            yield from wait_state(action.SPECIAL)
            before_dodge = stats.get_health()
            teleport(battle_spot(boss, 1165))
            yield from wait_state(action.RECOVER)
            assert stats.get_health() >= before_dodge - .5, "The dodged special still hit Scarlett"

            teleport(battle_spot(boss, 790))
            amount = boss.get_health()
            assert unreal.GameplayStatics.apply_damage(boss, 107, player, rider, None) > 0
            assert boss.get_health() < amount
            yield from wait_state(action.STAGGER)
            teleport(boss.get_actor_location() + unreal.Vector(0, 0, 2050))
            yield from frames(63)
            teleport(boss.get_actor_location() - boss.get_actor_forward_vector() * 240)
            unreal.GameplayStatics.apply_damage(boss, 27, player, rider, None)
            yield from wait_state(action.HIT_REAR)
            teleport(boss.get_actor_location() + unreal.Vector(0, 0, 2050))
            yield from frames(58)
            teleport(boss.get_actor_location() + boss.get_actor_forward_vector() * 280)
            assert unreal.GameplayStatics.apply_damage(boss, 33, player, rider, None) > 0
            yield from wait_state(action.HIT)
            unreal.GameplayStatics.apply_damage(boss, boss.get_maximum_health() * .39, player, rider, None)
            yield from wait_state(action.PHASE)
            unreal.GameplayStatics.apply_damage(boss, boss.get_maximum_health() * 3, player, rider, None)
            yield from wait_state(action.DEATH)
        assert boss.get_health() == 0
        if shard:
            assert player.is_oath_boss_defeated(encounter)
            yield from approach_shard(shard)
            yield from tap("E")
            yield from until(lambda: player.get_oath_shard_count() == before+1, f"Could not pick up {encounter}", 6)
        return {"location": [round(v) for v in start.to_tuple()], "intro": True, "movement": True, "dodge": True,
                "special_damage": damage, "enrage": True, "death": True, "unlocked": encounter if shard else None,
                **(extra_checks if EXTENDED or SIGNATURES or VARIETY else {"followup_damage": followup_damage, "recovery": True, "backstep": True,
                                                "strafes": [first_side.name, second_side.name], "rear_hit": True, "heavy_stagger": True})}

    for name in SELECTED or BOSSES:
        try:
            results[name] = {"passed": True, **(yield from verify(name))}
        except Exception:
            results[name] = {"passed": False, "error": traceback.format_exc()}
        finally:
            active_measurement = None
        unreal.log(f"SCALEBORN BOSS {name} {json.dumps(results[name])}")


sequence = run()
last = None
last_advance = monotonic()


def step(_):
    global last, last_advance
    world = EDITOR.get_game_world()
    try:
        if world and world.get_world_settings():
            now = unreal.GameplayStatics.get_time_seconds(world)
            if now == last:
                if RECORD_ENVELOPE and monotonic() - last_advance > 8:
                    state = active_measurement[1].get_boss_action() if active_measurement else None
                    paused = unreal.GameplayStatics.is_game_paused(world)
                    raise AssertionError(f"Simulation time stopped at {now:.3f}, paused={paused}, action={state}")
                return
            last, last_advance = now, monotonic()
        if active_measurement is not None:
            sample_active_boss()
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        results["setup"] = {"passed": False, "error": traceback.format_exc()}
    suffix = "_" + "_".join(SELECTED) if SELECTED else ""
    if EXTENDED:
        suffix += "_air_defeat" if AIR_DEFEAT else "_extended"
    elif SIGNATURES:
        suffix += "_signatures"
    elif VARIETY:
        suffix += "_variety"
    elif PHASE_RUN:
        suffix += "_phase_floor"
    output = PHASE_OUTPUT.parent if PHASE_OUTPUT else PROJECT / "Saved"
    if RECORD_ENVELOPE:
        output /= "PlanVerification"
        output.mkdir(parents=True, exist_ok=True)
        (output / f"world_boss_envelope{suffix}.json").write_text(json.dumps({
            "metric": "live world-axis skeletal component bounds",
            "results": results,
            "envelopes": envelopes,
        }, indent=2), encoding="utf-8")
    else:
        (output / f"world_boss_playtest{suffix}.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("SCALEBORN BOSS " + ("PASS" if results and all(v["passed"] for v in results.values()) else "FAIL"))
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(step)
