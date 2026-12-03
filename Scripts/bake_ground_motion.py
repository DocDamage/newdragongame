"""Measure an allowlist of grounded loops with the editor's animation pose evaluator.

Run in Unreal Python. Default mode emits a report only. Set SCALEBORN_GROUND_MOTION_WRITE=1
to write the separate runtime Data Asset. Existing animation sequences are read-only.
"""

import hashlib
import json
import math
import os
from pathlib import Path
from statistics import median

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LIBRARY = "/Game/Scaleborn/Rider/Locomotion/DA_GroundMotion"
ASSETS = unreal.EditorAssetLibrary
POSES = unreal.AnimPoseExtensions
SPACE = unreal.AnimPoseSpaces.WORLD
SAMPLE_HZ = 60
RIDER_MESH = "/Game/Characters/Scarlett/Scarlett"
DRAGON_MESH = "/Game/Dragon/Meshes/SK_Dragon"
BIPED = (("foot_l", "contact_l", "LeftPlant"), ("foot_r", "contact_r", "RightPlant"))
QUADRUPED = (
    ("DEF-hand_L", "contact_fl", "FrontLeftPlant"),
    ("DEF-hand_R", "contact_fr", "FrontRightPlant"),
    ("DEF-foot_L", "contact_rl", "RearLeftPlant"),
    ("DEF-foot_R", "contact_rr", "RearRightPlant"),
)
TEMPLATE_BLEND_SPACES = (
    ("/Game/Characters/Mannequins/Anims/Unarmed/BS_Idle_Walk_Run", "BS_CalibratedUnarmed", False),
    ("/Game/Dragon/Animations/BS_Dragon_Locomotion", "BS_CalibratedDragonGround", True),
)


def source_asset(value):
    if isinstance(value, unreal.AnimSequence):
        return value
    path = str(value)
    if "'" in path:
        path = path.split("'")[1]
    return unreal.load_asset(path)


def entries():
    catalog_paths = [
        "/Game/Scaleborn/Rider/DA_ScarlettAnimations",
        "/Game/Scaleborn/Rider/Fab/DA_ScarlettParagonAnimations",
        "/Game/Scaleborn/Rider/Weapons/DA_ScarlettWeaponAnimations",
        "/Game/Scaleborn/Rider/DualWield/DA_ScarlettDualWieldAnimations",
        "/Game/Scaleborn/Rider/Retargeted/Mixamo/DA_ScarlettMixamoAnimations",
    ]
    allowed = {
        "Fab/Paragon/SprintLoop": ("RiderSprint", 0),
        "Fab/Paragon/JogBack": ("RiderReverse", 4),
        "Fab/Paragon/SneakForward": ("ParagonSneak", 0),
        "Fab/Paragon/SneakBack": ("ParagonSneak", 4),
        "Fab/Paragon/SneakLeft": ("ParagonSneak", 6),
        "Fab/Paragon/SneakRight": ("ParagonSneak", 2),
        "Locomotion/RunLikeHell": ("RiderFastSprint", 0),
    }
    directions = ("Forward", "ForwardRight", "Right", "BackRight", "Back", "BackLeft", "Left", "ForwardLeft")
    for weapon in ("Rifle", "Pistol"):
        for gait in ("Walk", "Run", "Crouch", "Sprint"):
            for direction, name in enumerate(directions):
                if gait != "Sprint" or direction in (0, 1, 7):
                    allowed[f"Weapons/{weapon}/{gait}{name}"] = (weapon + gait, direction)
    for weapon in ("Pistols", "Daggers", "ChainKnives"):
        for gait in (("Walk", "Run", "Crouch", "Aim", "CrouchAim") if weapon == "Pistols" else ("Walk", "Run", "Crouch")):
            for direction, name in enumerate(directions):
                allowed[f"DualWield/{weapon}/{gait}{name}"] = (weapon + gait, direction)

    for weapon in ("Great_Sword", "Sword_And_Shield"):
        for label, direction in (("Walk", 0), ("Run", 0), ("Strafe", 2), ("Strafe_2", 6), ("Walk_2", 4)):
            allowed[f"Mixamo/{weapon}/{weapon}_{label}"] = (weapon + label, direction)
    for label in ("Walk", "Run"):
        for direction, suffix in enumerate(("F", "RF", None, "RB", "B", "LB", None, "LF")):
            if suffix:
                allowed[f"Combat/Sword/Locomotion/{label}{suffix}"] = ("Sword" + label, direction)
        for direction, suffix in enumerate(("F", "RF", "R", None, "B", None, "L", None)):
            if suffix:
                allowed[f"Combat/Warrax/AS_Warrax_{label}_{suffix}"] = ("Axe" + label, direction)
        for direction in (0, 2, 4, 6):
            allowed[f"Mixamo/Pro_Longbow/Standing_{label}_{directions[direction]}"] = ("Bow" + label, direction)
    found = {}
    for path in catalog_paths:
        library = unreal.load_asset(path)
        if library:
            for clip_id, clip in library.get_editor_property("clips").items():
                if str(clip_id) in allowed:
                    found.setdefault(str(clip_id), clip)
    for clip_id, (profile, direction) in sorted(allowed.items()):
        yield clip_id, source_asset(found[clip_id]) if clip_id in found else None, profile, direction, False
    for name, direction in (("Stalk", 0), ("Walk_Back", 4), ("Walk", 0), ("Run", 0)):
        yield f"Dragon/{name}", unreal.load_asset(f"/Game/Dragon/Animations/AS_Dragon_{name}"), name, direction, True
    for name, direction in (("Strafe_L", 6), ("Strafe_R", 2)):
        path = f"/Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_{name}"
        yield f"Dragon/{name}", unreal.load_asset(path), name, direction, True

    unarmed = unreal.load_asset(TEMPLATE_BLEND_SPACES[0][0])
    names = set()
    if unarmed:
        for item in unarmed.get_editor_property("sample_data"):
            clip = item.get_editor_property("animation")
            point = item.get_editor_property("sample_value")
            if not clip or point.y < 100 or clip.get_name() in names:
                continue
            name = clip.get_name()
            names.add(name)
            yield f"Native/Unarmed/{name}", clip, "UnarmedBlendSpace", round(point.x / 45) % 8, False


def median_point(values):
    return [median(channel) for channel in zip(*values)]


def sample(seq, mesh, bones, baseline_motion, incorporate_root_motion=True):
    duration = seq.get_play_length()
    frames = max(12, round(duration * SAMPLE_HZ))
    dt = duration / frames
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh, should_retarget=False, extract_root_motion=False,
                                               incorporate_root_motion_into_pose=incorporate_root_motion)
    times = [index * dt for index in range(frames + 1)]
    roots, feet = [], [[] for _ in bones]
    for time in times:
        pose = POSES.get_anim_pose_at_time(seq, time, options)
        if not POSES.is_valid(pose):
            raise ValueError("the animation pose evaluator returned an invalid pose")
        names = set(map(str, POSES.get_bone_names(pose)))
        if not set(bones).issubset(names):
            raise ValueError(f"missing support bones {sorted(set(bones) - names)}")
        root = "DEF-root" if baseline_motion == "dragon" else "root"
        roots.append(POSES.get_bone_pose(pose, root, SPACE).translation.to_tuple())
        for index, bone in enumerate(bones):
            feet[index].append(POSES.get_bone_pose(pose, bone, SPACE).translation.to_tuple())
    return dt, roots, feet


def fingerprint(clip):
    package = PROJECT / ("Content/" + clip.get_path_name().split(".")[0].removeprefix("/Game/") + ".uasset")
    return hashlib.sha256(package.read_bytes()).hexdigest()


def circular_dwell(values, min_count):
    # Remove brief islands (and bridge equally brief gaps) across the loop seam.
    def replace_runs(source, value):
        result = source[:]
        for start in range(len(source)):
            if source[start] != value or source[(start - 1) % len(source)] == value:
                continue
            end = start
            while end - start < len(source) and source[end % len(source)] == value:
                end += 1
            if end - start < min_count:
                for index in range(start, end):
                    result[index % len(source)] = not value
        return result

    return replace_runs(replace_runs(values, False), True)


def bake(clip, profile, direction, dragon, mesh):
    contacts = QUADRUPED if dragon else BIPED
    duration = clip.get_play_length()
    if duration <= 0.12:
        raise ValueError("clip is too short to classify as a repeating gait")
    dt, roots, feet = sample(clip, mesh, [item[0] for item in contacts], "dragon" if dragon else "rider")
    root_travel = [(b - a) / duration for a, b in zip(roots[0], roots[-1])]
    support = []
    for track in feet:
        low = sorted(value[2] for value in track)[round((len(track) - 1) * 0.10)]
        height = 14 if dragon else 6
        vertical_speed = 65 if dragon else 30
        velocity = [[(b - a) / dt for a, b in zip(previous, current)] for previous, current in zip(track, track[1:])]
        stance = [abs(speed[2]) <= vertical_speed and (track[i][2] + track[i + 1][2]) * 0.5 <= low + height
                  for i, speed in enumerate(velocity)]
        support.append((velocity, stance))
    if math.hypot(*root_travel[:2]) >= 25:
        travel = root_travel[:2]
        world_add = [0.0, 0.0]
    else:
        trials = [(-v[0], -v[1]) for vels, latch in support for v, ok in zip(vels, latch)
                  if ok and math.hypot(*v[:2]) > 15]
        if len(trials) < 8:
            raise ValueError("insufficient low-foot samples with stable motion")
        travel = median_point(trials)
        world_add = travel
    authored_speed = math.hypot(*travel)
    if authored_speed < 25:
        raise ValueError(f"estimated authored speed is only {authored_speed:.1f} cm/s")
    tracks = []
    for (bone, curve, marker), (velocity, stance) in zip(contacts, support):
        limit = max(30 if dragon else 20, authored_speed * 0.35)
        filtered = [ok and math.hypot(v[0] + world_add[0], v[1] + world_add[1]) <= limit
                    for v, ok in zip(velocity, stance)]
        filtered = circular_dwell(filtered, max(2, math.ceil(0.045 / dt)))
        times = [i * dt for i, active in enumerate(filtered) if active and not filtered[i - 1]]
        if times:
            tracks.append(dict(bone=bone, curve=curve, plant_marker=marker,
                               samples=[float(x) for x in (*filtered, filtered[0])], plant_times=times))
    if len(tracks) != len(contacts):
        raise ValueError(f"reconstructed motion produced reliable plant events for {len(tracks)}/{len(contacts)} feet")
    angle = direction * math.pi / 4
    return dict(sequence=clip.get_path_name(), skeleton=clip.get_editor_property("skeleton").get_path_name(),
                fingerprint=fingerprint(clip), profile=profile, direction=[round(math.cos(angle), 6), round(math.sin(angle), 6), 0.], duration=duration,
                authored_speed=authored_speed, stride=authored_speed * duration, confidence=1.0,
                source_root_motion=unreal.AnimationLibrary.is_root_motion_enabled(clip), contacts=tracks)


def struct_for(row):
    value = unreal.ScalebornGroundClip()
    for key, item in row.items():
        if key == "sequence":
            item = unreal.load_asset(item)
        elif key == "skeleton":
            item = unreal.SoftObjectPath(item)
        elif key == "direction":
            item = unreal.Vector(*item)
        elif key == "contacts":
            item = [unreal.ScalebornFootContactTrack(**track) for track in item]
        value.set_editor_property(key, item)
    return value


def build_template_blends(clips):
    library_dir = LIBRARY.rsplit("/", 1)[0]
    speeds = {row["sequence"]: row["authored_speed"] for row in clips.values()}
    report = {}
    write = os.getenv("SCALEBORN_GROUND_BLENDSPACE_WRITE") == "1"
    for source, destination, dragon in TEMPLATE_BLEND_SPACES:
        original = unreal.load_asset(source)
        if not original:
            continue
        samples = [sample.copy() for sample in original.get_editor_property("sample_data")]
        changes = []
        for sample in samples:
            sequence = sample.get_editor_property("animation")
            if not sequence:
                continue
            point = sample.get_editor_property("sample_value")
            speed = speeds.get(sequence.get_path_name())
            if not speed:
                continue
            if dragon:
                if abs(point.y) > .001 or not 100 <= point.x < 2000:
                    continue
                old_speed = point.x
                new_point = unreal.Vector(round(speed), point.y, point.z)
                sample.set_editor_property("sample_value", new_point)
                changes.append({"animation": sequence.get_name(), "old_speed_axis_cm_s": old_speed, "new_speed_axis_cm_s": new_point.x})
            elif point.y >= 100:
                previous = sample.get_editor_property("rate_scale")
                rate = max(.8 * previous, min(1.25 * previous, point.y / speed))
                sample.set_editor_property("rate_scale", rate)
                changes.append({"animation": sequence.get_name(), "sample_speed_cm_s": point.y, "authored_cm_s": speed,
                                "old_rate": previous, "new_rate": rate})
        if write and changes:
            path = f"{library_dir}/{destination}"
            asset = unreal.load_asset(path) if ASSETS.does_asset_exist(path) else ASSETS.duplicate_asset(source, path)
            assert asset, path
            asset.set_editor_property("sample_data", samples)
            assert ASSETS.save_loaded_asset(asset, only_if_is_dirty=False)
        report[destination] = changes
    return report


def measure_rifle_transitions(mesh):
    catalog = unreal.load_asset("/Game/Scaleborn/Rider/Weapons/DA_ScarlettWeaponAnimations")
    if not mesh or not catalog:
        return {}
    authored = {str(clip_id): clip for clip_id, clip in catalog.get_editor_property("clips").items()}
    report = {}
    for gait in ("Walk", "Run", "Sprint"):
        for phase in ("Start", "Stop"):
            for alternate in ("", "Alt"):
                label = f"Weapons/Rifle/{gait}{phase}Forward{alternate}"
                source = source_asset(authored[label]) if label in authored else None
                if not source:
                    continue
                try:
                    if source.get_play_length() <= 0:
                        raise ValueError("Empty animation")
                    dt, roots, feet = sample(source, mesh, [bone for bone, _, _ in BIPED], "rider")
                except (RuntimeError, ValueError) as error:
                    report[label] = {"sequence": source.get_path_name(), "mode": "excluded", "reason": str(error)}
                    continue
                root_steps = [(b[0] - a[0], b[1] - a[1]) for a, b in zip(roots, roots[1:])]
                net = (sum(x for x, _ in root_steps), sum(y for _, y in root_steps))
                root_travel = math.hypot(*net)
                report[label] = {"sequence": source.get_path_name(), "root_travel_cm": round(root_travel, 3),
                                 "sample_interval_seconds": dt, "notify_count": len(unreal.AnimationLibrary.get_animation_notify_events(source)),
                                 "mode": "excluded"}
                if root_travel >= 20:
                    steps = root_steps
                    mode = "source_root"
                else:
                    mode = "reconstructed_support"
                    support = []
                    for leg in feet:
                        low = sorted(point[2] for point in leg)[len(leg) // 10]
                        support.append([(-(b[0] - a[0]), -(b[1] - a[1])) if max(a[2], b[2]) <= low + 6
                                        and abs(b[2] - a[2]) <= 30 * dt else None for a, b in zip(leg, leg[1:])])
                    samples = [[step for step in pair if step is not None] for pair in zip(*support)]
                    if sum(bool(pair) for pair in samples) < .75 * len(samples):
                        report[label]["reason"] = "Too few frames had a low support foot"
                        continue
                    steps = [median_point(pair) if pair else (0., 0.) for pair in samples]
                    net = (sum(x for x, _ in steps), sum(y for _, y in steps))
                travel = math.hypot(*net)
                if travel < 20:
                    report[label]["reason"] = "Too little coherent travel"
                    continue
                along = [(x * net[0] + y * net[1]) / travel for x, y in steps]
                if -sum(min(0., length) for length in along) > .15 * travel:
                    report[label]["reason"] = "Travel was too inconsistent to drive a monotonic curve"
                    continue
                distance = [0.]
                for length in along:
                    distance.append(distance[-1] + max(length, 0.))
                report[label].update(mode=mode, total_cm=round(distance[-1], 3),
                                     distance_samples_cm=[round(length, 4) for length in distance])
    return report


def rifle_stop_clips(transitions, mesh, write_assets):
    reference = POSES.get_reference_pose(mesh.get_editor_property("skeleton"))
    reference_root = POSES.get_bone_pose(reference, "root", SPACE).translation.to_tuple()
    result = []
    for label, row in transitions.items():
        if "/WalkStopForward" not in label or row["mode"] != "source_root" or row["notify_count"] != 0:
            continue
        source = unreal.load_asset(row["sequence"])
        samples = row["distance_samples_cm"]
        first_hold = samples.index(samples[-1])
        row["travelling_phase_end_seconds"] = round(first_hold * row["sample_interval_seconds"], 4)
        directory = LIBRARY.rsplit("/", 1)[0]
        destination = f"{directory}/A_Rifle_{label.rsplit('/', 1)[1]}_InPlace_{fingerprint(source)[:12]}"
        pose = source
        if write_assets:
            pose = unreal.load_asset(destination) if ASSETS.does_asset_exist(destination) else ASSETS.duplicate_asset(row["sequence"], destination)
            assert pose, f"Could not derive {label}"
            unreal.AnimationLibrary.set_root_motion_enabled(pose, False)
            unreal.AnimationLibrary.set_root_motion_lock_type(pose, unreal.RootMotionRootLock.REF_POSE)
            unreal.AnimationLibrary.set_is_root_motion_lock_forced(pose, True)
        _, roots, [pelvis] = sample(pose, mesh, ["pelvis"], "rider", incorporate_root_motion=False)
        root_travel = max(math.dist(roots[0][:2], root[:2]) for root in roots)
        root_offset = max(math.dist(reference_root, root) for root in roots)
        row["playback_root_travel_cm"] = round(root_travel, 3)
        row["playback_root_reference_offset_cm"] = round(root_offset, 3)
        row["playback_pelvis_excursion_cm"] = round(max(math.dist(pelvis[0][:2], point[:2]) for point in pelvis), 3)
        if write_assets:
            if root_travel > 1. or root_offset > 1.:
                row["pilot_exclusion"] = "the in-place copy does not stay at the reference root"
                continue
            # The Animation Library root-lock setters leave an existing package clean.
            assert ASSETS.save_loaded_asset(pose, only_if_is_dirty=False)
            row["in_place_sequence"] = pose.get_path_name()
            stop = unreal.ScalebornGroundStopCurve()
            stop.set_editor_property("sequence", source)
            stop.set_editor_property("place_sequence", pose)
            stop.set_editor_property("sample_seconds", row["sample_interval_seconds"])
            stop.set_editor_property("distance_samples", samples)
            result.append(stop)
    return result


def measure_dragon_transitions(mesh):
    result = {}
    names = ("Walk_Start", "Walk_Stop", "Run_Start", "Run_Stop", "Turn_L90", "Turn_R90", "Charge")
    bones = [bone for bone, _, _ in QUADRUPED]
    for name in names:
        path = f"/Game/Dragon/Animations/AS_Dragon_{name}"
        source = unreal.load_asset(path)
        if not source:
            result[name] = {"reason": "source unavailable"}
            continue
        try:
            dt, roots, feet = sample(source, mesh, bones, "dragon")
        except (RuntimeError, ValueError) as error:
            result[name] = {"reason": str(error)}
            continue
        windows = {}
        for bone, track in zip(bones, feet):
            low_height = sorted(value[2] for value in track)[len(track) // 10]
            support = [max(a[2], b[2]) <= low_height + 14 and abs(b[2] - a[2]) <= 65 * dt
                       for a, b in zip(track, track[1:])]
            windows[bone] = []
            start = 0
            for end, low in enumerate((*support, False)):
                if low:
                    continue
                if (end - start) * dt >= .045:
                    windows[bone].append([round(start * dt, 3), round(end * dt, 3)])
                start = end + 1
        result[name] = {"sequence": source.get_path_name(), "duration_s": round(source.get_play_length(), 3),
                        "root_travel_cm": round(math.dist(roots[0][:2], roots[-1][:2]), 2),
                        "candidate_low_foot_intervals_s": windows}
    return result


def run():
    rigs = {False: unreal.load_asset(RIDER_MESH), True: unreal.load_asset(DRAGON_MESH)}
    report = {"schema_version": 1, "sample_hz": SAMPLE_HZ, "clips": {}, "excluded": {}}
    for clip_id, clip, profile, direction, dragon in entries():
        try:
            if not clip or not rigs[dragon]:
                raise ValueError("clip or target mesh unavailable")
            report["clips"][clip_id] = bake(clip, profile, direction, dragon, rigs[dragon])
        except (RuntimeError, ValueError, OSError) as error:
            report["excluded"][clip_id] = str(error)
    grouped = {}
    for clip_id, row in report["clips"].items():
        grouped.setdefault(row["sequence"], []).append(clip_id)
    report["directional_aliases"] = {path: ids for path, ids in grouped.items()
                                      if len({tuple(report["clips"][clip_id]["direction"]) for clip_id in ids}) > 1}
    report["template_blend_spaces"] = build_template_blends(report["clips"])
    report["rifle_transitions"] = measure_rifle_transitions(rigs[False])
    report["dragon_transitions"] = measure_dragon_transitions(rigs[True])
    write_assets = os.getenv("SCALEBORN_GROUND_MOTION_WRITE") == "1"
    stops = rifle_stop_clips(report["rifle_transitions"], rigs[False], write_assets)
    output = PROJECT / "Saved/PlanVerification/ground_motion_metadata.json"
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps(report, indent=2, sort_keys=True), encoding="utf-8")
    if write_assets and report["clips"]:
        asset = unreal.load_asset(LIBRARY) if ASSETS.does_asset_exist(LIBRARY) else None
        if not asset:
            directory, name = LIBRARY.rsplit("/", 1)
            asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
                name, directory, unreal.ScalebornGroundMotionLibrary, unreal.DataAssetFactory())
        assert asset
        asset.set_editor_property("clips", [struct_for(report["clips"][grouped[path][0]]) for path in sorted(grouped)
                                             if path not in report["directional_aliases"]])
        asset.set_editor_property("ground_stops", stops)
        assert ASSETS.save_loaded_asset(asset, only_if_is_dirty=True)
    unreal.log(f"Ground motion metadata measured {len(report['clips'])} clips, excluded {len(report['excluded'])}")


run()
