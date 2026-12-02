"""Capture the live rider/dragon ground rigs and replay the same inputs at three frame caps in PIE.

Run in the full editor with -ExecCmds="py <no-spaces bootstrap script>". The bootstrap
should execute this file with runpy.run_path. SCALEBORN_LOCOMOTION_RUN selects the report suffix.
"""

import ast
import json
import math
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
suffix = os.getenv("SCALEBORN_LOCOMOTION_RUN", "baseline")
correction = os.getenv("SCALEBORN_LOCOMOTION_CORRECTION") == "1"
calibrate_dragon_speed = os.getenv("SCALEBORN_LOCOMOTION_DRAGON_SPEED") == "1"
calibrate_template_blends = os.getenv("SCALEBORN_LOCOMOTION_TEMPLATE") == "1"
match_rifle_stop = os.getenv("SCALEBORN_LOCOMOTION_RIFLE_STOP") == "1"
rifle_only = os.getenv("SCALEBORN_LOCOMOTION_RIFLE_ONLY") == "1"
rifle_alternate = os.getenv("SCALEBORN_LOCOMOTION_RIFLE_ALT") == "1"
slope_degrees = float(os.getenv("SCALEBORN_LOCOMOTION_SLOPE", "0"))
adapt_terrain = os.getenv("SCALEBORN_LOCOMOTION_FOOT_TERRAIN") == "1"
stride = os.getenv("SCALEBORN_LOCOMOTION_STRIDE") == "1"
body_support = os.getenv("SCALEBORN_LOCOMOTION_BODY_SUPPORT") == "1"
compare_body_support = os.getenv("SCALEBORN_LOCOMOTION_BODY_COMPARE") == "1"
compare_foot_lock = os.getenv("SCALEBORN_LOCOMOTION_LOCK_COMPARE") == "1"
compare_stalk_entry = os.getenv("SCALEBORN_LOCOMOTION_STALK_ENTRY_COMPARE") == "1"
sweep_profiles = os.getenv("SCALEBORN_LOCOMOTION_PROFILE_SWEEP") == "1"
moving_base = os.getenv("SCALEBORN_LOCOMOTION_MOVING_BASE") == "1"
requested_routes = {case.strip() for case in os.getenv("SCALEBORN_LOCOMOTION_CASES", "").split(",") if case.strip()}
caps = tuple(int(cap) for cap in os.getenv("SCALEBORN_LOCOMOTION_FPS_CAPS", "30,60,120").split(","))
repeats = int(os.getenv("SCALEBORN_LOCOMOTION_REPEATS", "1"))
if not caps or any(cap < 15 or cap > 240 for cap in caps) or not 1 <= repeats <= 5:
    raise ValueError("Use frame caps between 15 and 240 and one to five repeats")
if compare_body_support and not (correction and adapt_terrain):
    raise ValueError("Enable locomotion correction and foot terrain to compare body support")
if sum((compare_body_support, compare_foot_lock, compare_stalk_entry)) > 1:
    raise ValueError("Select one comparison per run")
GROUND_SETTLE_SECONDS = .45
report_path = project / "Saved/PlanVerification" / f"locomotion_{suffix}.json"
report_path.parent.mkdir(parents=True, exist_ok=True)
report = {"map": "/Game/Maps/PirateBeach/LV_PirateBeach", "engine": unreal.SystemLibrary.get_engine_version(), "correction": correction,
          "dragon_calibrated_speed": calibrate_dragon_speed,
          "template_blends_calibrated": calibrate_template_blends,
          "rifle_walk_stop_matched": match_rifle_stop,
          "slope_degrees": slope_degrees, "foot_terrain": adapt_terrain, "stride": stride, "body_support": body_support,
          "moving_base": moving_base, "body_support_compare": compare_body_support, "foot_lock_compare": compare_foot_lock,
          "stalk_entry_compare": compare_stalk_entry, "ground_settle_seconds": GROUND_SETTLE_SECONDS,
          "expected_scenarios": 0, "requested_routes": sorted(requested_routes), "recorded_routes": [],
          "rigs": {}, "scenarios": {}, "rejected_attempts": {}, "vendor": {}}

helper = project / "Scripts/test_rider_animation_catalog.py"
tree = ast.parse(helper.read_text(encoding="utf-8-sig"))
defs = [node for node in tree.body if isinstance(node, ast.FunctionDef) and node.name in {"until", "frames", "mount"}]
exec(compile(ast.Module(defs, type_ignores=[]), str(helper), "exec"))


def describe(obj):
    return obj.get_path_name() if obj else None


def vector(value):
    return [round(value.x, 4), round(value.y, 4), round(value.z, 4)]


def fixture(world):
    # Keep the collision floor above the coast's streaming geometry and away from ground encounters.
    transform = unreal.Transform()
    transform.translation = unreal.Vector(4500, 0, 16200)
    transform.rotation = unreal.Rotator(pitch=slope_degrees).quaternion()
    statics = unreal.get_default_object(unreal.GameplayStatics)
    scale = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
    floor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
        world, unreal.StaticMeshActor.static_class(), transform, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale))
    statics.call_method("FinishSpawningActor", args=(floor, transform, scale))
    mesh = floor.static_mesh_component
    mesh.set_mobility(unreal.ComponentMobility.MOVABLE)
    mesh.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
    mesh.set_collision_profile_name("BlockAll")
    floor.set_actor_scale3d(unreal.Vector(48, 48, 1))
    if not moving_base:
        mesh.set_mobility(unreal.ComponentMobility.STATIC)
    return transform.translation + unreal.Vector(0, 0, 150), mesh


def mesh_parts(actor):
    return [
        (mesh, [str(mesh.get_bone_name(i)) for i in range(mesh.get_num_bones())])
        for mesh in actor.get_components_by_class(unreal.SkeletalMeshComponent)
        if mesh.get_skeletal_mesh_asset()
    ]


def inspect_rig(actor):
    entries = []
    for mesh, bones in mesh_parts(actor):
        anim = mesh.get_anim_instance()
        post = mesh.get_post_process_instance()
        entries.append({
            "name": mesh.get_name(), "mesh": describe(mesh.get_skeletal_mesh_asset()),
            "animation": describe(anim.get_class()) if anim else None,
            "post_process": describe(post.get_class()) if post else None,
            "hidden_in_game": mesh.get_editor_property("hidden_in_game"),
            "world_scale": vector(mesh.get_world_scale()),
            "tick": str(mesh.get_editor_property("visibility_based_anim_tick_option")),
            "bones": bones,
            "parents": {bone: str(mesh.get_parent_bone(bone)) for bone in bones},
        })
    return entries


def inspect_vendor(rider):
    for comp in rider.get_components_by_class(unreal.ActorComponent):
        class_name = comp.get_class().get_name().lower()
        if not ("leveling" in class_name or "bpc_stats" in class_name):
            continue
        values = {}
        for field in ("level", "upgradecurrency", "neededupgradecurrnecy", "baseattributes", "totalderived"):
            try:
                value = comp.get_editor_property(field)
                values[field] = str(value)
            except Exception:
                pass
        report["vendor"][comp.get_class().get_path_name()] = values
    for name in ("E_attributeType", "E_derivedStats"):
        asset = unreal.load_asset(f"/Game/SoulslikeStatsSystem/SoulslikeSystems/Enums/Stats/{name}")
        if asset:
            report["vendor"][name] = str(unreal.EditorAssetLibrary.get_metadata_tag_values(asset))


def sample(world, actor, animation, movement, parts):
    clip_id = None
    if animation:
        if isinstance(animation, unreal.ScalebornRiderAnimationComponent):
            clip_id = str(animation.get_active_rider_animation())
        else:
            clip_id = str(animation.get_current_action())
    montage_data = {}
    contact_positions = {}
    body_positions = {}
    for mesh, bones, body_bones in parts:
        inst = mesh.get_anim_instance()
        montage = inst.get_current_active_montage() if inst else None
        if montage:
            montage_data[mesh.get_name()] = {
                "position": inst.montage_get_position(montage),
                "rate": inst.montage_get_play_rate(montage),
            }
            if "WalkStopForward" in (clip_id or ""):
                slots = montage.get_editor_property("slot_anim_tracks")
                segments = slots[0].anim_track.anim_segments if slots else []
                if segments:
                    montage_data[mesh.get_name()]["sequence"] = describe(segments[0].get_editor_property("anim_reference"))
        contact_positions[mesh.get_name()] = {bone: vector(mesh.get_socket_location(bone)) for bone in bones}
        body_positions[mesh.get_name()] = {bone: vector(mesh.get_socket_location(bone)) for bone in body_bones}
    grounded = movement.is_moving_on_ground()
    floor = None
    if grounded:
        hit = floor_hit(movement)
        floor = {"impact": vector(hit[5]), "normal": vector(hit[7]), "component": describe(hit[10]),
                 "translation": vector(hit[10].get_world_location()) if moving_base and hit[10] else None}
    return {
        "time": unreal.GameplayStatics.get_time_seconds(world),
        "position": vector(actor.get_actor_location()), "velocity": vector(actor.get_velocity()),
        "yaw": actor.get_actor_rotation().yaw, "grounded": grounded, "floor": floor,
        "max_walk_speed": movement.get_editor_property("max_walk_speed"),
        "clip": clip_id, "montages": montage_data, "foot_positions": contact_positions, "body_positions": body_positions,
    }


def floor_hit(movement):
    return movement.get_editor_property("current_floor").get_editor_property("hit_result").to_tuple()


def rejected_reason(samples, fixture_path):
    if len(samples) < 14 or not any(not frame["input"] for frame in samples):
        return "insufficient frames around input release"
    initial_floor = samples[0]["floor"]["component"] if samples[0]["floor"] else None
    if initial_floor != fixture_path:
        return "never acquired the fixture floor"
    for prior, current in zip(samples, samples[1:]):
        dt = current["time"] - prior["time"]
        if dt <= 0 or dt > .15:
            return f"discontinuous simulation time at {current['time']:.3f} s"
        if not current["floor"] or current["floor"]["component"] != initial_floor:
            return f"left the fixture floor at {current['time']:.3f} s"
        speed = max(math.hypot(*prior["velocity"]), math.hypot(*current["velocity"]))
        if math.dist(prior["position"], current["position"]) > 36. + 1.8 * speed * dt:
            return f"discontinuous capsule transform at {current['time']:.3f} s"
        current["dt_seconds"] = dt
    return None


def replay(world, pc, actor, animation, start, floor, cases):
    cases = [case for case in cases if not requested_routes or case[0] in requested_routes]
    if not cases:
        return
    report["recorded_routes"].extend(name for name, _ in cases)
    modes = (("", False),)
    command_names = ()
    if compare_body_support:
        modes = (("body_control", False), ("body_support", True))
        command_names = ("BodySupport",)
    elif compare_foot_lock:
        modes = (("lock_control", False), ("foot_lock", True))
        command_names = ("RiderFootLock", "DragonFootLock")
    elif compare_stalk_entry:
        modes = (("entry_control", False), ("stalk_entry", True))
        command_names = ("DragonStalkEntry",)
    report["expected_scenarios"] += len(cases) * len(caps) * repeats * len(modes)
    for label, enabled in modes:
        for name in command_names:
            unreal.SystemLibrary.execute_console_command(world, f"scaleborn.Locomotion.{name} {int(enabled)}")
        yield from replay_cases(world, pc, actor, animation, start, floor, cases, label)


def replay_cases(world, pc, actor, animation, start, floor, cases, label):
    movement = actor.get_component_by_class(unreal.CharacterMovementComponent)
    parts = []
    for mesh, bones in mesh_parts(actor):
        feet = [bone for bone in bones if any(token in bone.lower() for token in ("foot", "ankle", "toe", "claw", "def-hand", "def-fingers"))
                and not bone.startswith(("ik_", "VB "))]
        body = [bone for bone in ("root", "pelvis", "DEF-root", "DEF-pelvis", "DEF-chest", "DEF-spine_02") if bone in bones]
        parts.append((mesh, feet, body))
    for cap in caps:
        unreal.SystemLibrary.execute_console_command(world, f"t.MaxFPS {cap}")
        for name, keys in cases:
            for repeat in range(1, repeats + 1):
                case = f"{name}_{label}" if label else name
                if repeats > 1:
                    case = f"{case}_repeat_{repeat}"
                key = f"{actor.get_name()}/{cap}/{case}"
                fixture_path = describe(floor)
                for _ in range(3):
                    consecutive = name.endswith("_alternate")
                    if consecutive:
                        setup, setup_error = yield from capture(world, pc, actor, animation, movement, start, floor, keys, parts)
                        setup_error = setup_error or rejected_reason(setup, fixture_path)
                        if setup_error:
                            report["rejected_attempts"].setdefault(key, []).append(setup_error)
                            continue
                    samples, reason = yield from capture(world, pc, actor, animation, movement, start, floor, keys, parts,
                                                         reset_actor=not consecutive)
                    reason = reason or rejected_reason(samples, fixture_path)
                    if consecutive and reason is None and not any((frame["clip"] or "").endswith("WalkStopForwardAlt") for frame in samples):
                        reason = "the consecutive walk did not use the alternate rifle stop"
                    if reason is None:
                        report["scenarios"][key] = samples
                        break
                    report["rejected_attempts"].setdefault(key, []).append(reason)
                report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")


def capture(world, pc, actor, animation, movement, start, floor, keys, parts, reset_actor=True):
    if reset_actor:
        movement.stop_movement_immediately()
        actor.set_actor_location_and_rotation(start, unreal.Rotator(), False, True)
        pc.set_control_rotation(unreal.Rotator())
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        try:
            yield from until(movement.is_moving_on_ground, "the actor never landed on the test platform", 15)
        except AssertionError as error:
            return [], str(error)
        settled_at = unreal.GameplayStatics.get_time_seconds(world) + GROUND_SETTLE_SECONDS
        yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= settled_at, "the simulation stopped after landing", 15)
        if (actor.get_actor_location() - start).length() > 165.:
            return [], "the actor was repositioned outside the fixture before input"
    if floor_hit(movement)[10] != floor:
        return [], "the actor settled on a different floor before input"
    base_actor = floor.get_owner() if moving_base else None
    base_start = base_actor.get_actor_location() if base_actor else None
    samples = []
    first = unreal.GameplayStatics.get_time_seconds(world)

    def sample_frame(input_active):
        frame = sample(world, actor, animation, movement, parts)
        frame["input"] = input_active
        samples.append(frame)
        if base_actor:
            time = frame["time"] - first
            # A steady lateral translation carries the same support under every planted foot.
            base_actor.set_actor_location(base_start + unreal.Vector(0, 65.0 * time, 0), False, False)

    for key in keys:
        pc.simulate_key(key, True)
    try:
        try:
            while unreal.GameplayStatics.get_time_seconds(world) - first < 1.35:
                sample_frame(True)
                yield
        finally:
            for key in reversed(keys):
                pc.simulate_key(key, False)
        while unreal.GameplayStatics.get_time_seconds(world) - first < 2.15:
            sample_frame(False)
            yield
    finally:
        if base_actor:
            base_actor.set_actor_location(base_start, False, True)
    return samples, None


def change_equipment(pc, actions, keys, weapon):
    for key in keys:
        pc.simulate_key(key, True)
    yield from frames(5)
    for key in reversed(keys):
        pc.simulate_key(key, False)
    yield from until(lambda: actions.get_equipped_weapon() == weapon, f"Could not equip {weapon}")
    yield from until(pc.can_load_progress, f"The transition to {weapon} did not finish")


def record_profiles(world, pc, rider, animation, actions, start, floor):
    weapons = unreal.ScalebornRiderWeapon
    profiles = (
        ("pistol", ("Comma",), weapons.PISTOL),
        ("dual_pistols", ("LeftShift", "Comma"), weapons.DUAL_PISTOLS),
        ("bow", ("Three",), weapons.BOW),
        ("greatsword", ("Equals",), weapons.GREAT_SWORD),
        ("sword_and_shield", ("LeftShift", "RightBracket"), weapons.SWORD_SHIELD),
    )
    for profile, keys, weapon in profiles:
        yield from change_equipment(pc, actions, keys, weapon)
        cases = ((f"{profile}_forward", ("W",)), (f"{profile}_reverse", ("S",)), (f"{profile}_strafe", ("A",)))
        yield from replay(world, pc, rider, animation, start, floor, cases)
        yield from change_equipment(pc, actions, keys, weapons.NONE)


def finish_report():
    report["missing_routes"] = sorted(requested_routes.difference(report["recorded_routes"]))
    report["complete"] = (bool(report["expected_scenarios"]) and len(report["scenarios"]) == report["expected_scenarios"]
                          and not report["missing_routes"])


def run():
    assert levels.load_level(report["map"])
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE startup failed", 120)
    world = editor.get_game_world()
    if correction:
        for flag in ("RiderRate", "RiderFootLock", "DragonRate", "DragonFootLock"):
            unreal.SystemLibrary.execute_console_command(world, f"scaleborn.Locomotion.{flag} 1")
    if compare_stalk_entry:
        unreal.SystemLibrary.execute_console_command(world, "scaleborn.Locomotion.DragonFootLock 1")
    if calibrate_dragon_speed:
        unreal.SystemLibrary.execute_console_command(world, "scaleborn.Locomotion.DragonCalibratedSpeed 1")
    if calibrate_template_blends:
        unreal.SystemLibrary.execute_console_command(world, "scaleborn.Locomotion.TemplateBlend 1")
    if match_rifle_stop:
        unreal.SystemLibrary.execute_console_command(world, "scaleborn.Locomotion.RifleWalkStop 1")
    if adapt_terrain:
        unreal.SystemLibrary.execute_console_command(world, "scaleborn.Locomotion.FootTerrain 1")
    if stride:
        for flag in ("RiderStride", "DragonStride"):
            unreal.SystemLibrary.execute_console_command(world, f"scaleborn.Locomotion.{flag} 1")
    if body_support:
        unreal.SystemLibrary.execute_console_command(world, "scaleborn.Locomotion.BodySupport 1")
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No player controller")
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(pc.get_controlled_pawn, "No rider")
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    dragons = lambda: unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")
    yield from until(dragons, "No dragon", 35)
    dragon = dragons()[0]
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) > 6., "The start sequence did not settle", 45)
    for name, actor in (("rider", rider), ("dragon", dragon)):
        report["rigs"][name] = inspect_rig(actor)
    inspect_vendor(rider)
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    start, floor = fixture(world)
    report["fixture"] = {"floor": describe(floor), "start_cm": vector(start)}
    if not rifle_only:
        yield from replay(world, pc, rider, animation, start, floor, (
            ("unarmed_forward", ("W",)), ("unarmed_sprint", ("LeftShift", "W")),
            ("unarmed_strafe", ("A",)), ("unarmed_reverse", ("S",))))
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    yield from change_equipment(pc, actions, ("Period",), unreal.ScalebornRiderWeapon.RIFLE)
    scenario = "rifle_uphill" if slope_degrees > 0 else "rifle_downhill" if slope_degrees < 0 else "rifle_forward"
    rifle_cases = [(scenario, ("W",))]
    if rifle_alternate:
        rifle_cases.append((f"{scenario}_alternate", ("W",)))
    yield from replay(world, pc, rider, animation, start, floor, rifle_cases)
    if rifle_only:
        finish_report()
        return
    yield from change_equipment(pc, actions, ("Period",), unreal.ScalebornRiderWeapon.NONE)
    if sweep_profiles:
        yield from record_profiles(world, pc, rider, animation, actions, start, floor)
    yield from mount(world, pc, rider)
    action = dragon.get_component_by_class(unreal.ScalebornDragonActionComponent)
    yield from replay(world, pc, dragon, action, start + unreal.Vector(0, 0, 290), floor,
                      (("dragon_forward", ("W",)), ("dragon_turn", ("A",)),
                       ("dragon_stalk", ("LeftControl", "W")), ("dragon_reverse", ("LeftControl", "S")),
                       ("dragon_charge", ("W", "LeftShift"))))
    finish_report()


sequence = run()
last_time = None


def step(_):
    global last_time
    world = editor.get_game_world()
    if world:
        now = unreal.GameplayStatics.get_time_seconds(world)
        if now == last_time:
            return
        last_time = now
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        report["error"] = traceback.format_exc()
        unreal.log_error(report["error"])
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(step)
