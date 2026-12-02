"""Summarize live frame rates, central-stance drift, and rifle braking in centimetres."""

import argparse
import json
import math
from pathlib import Path
from statistics import median


def contact_strength(track, phase):
    samples = track["samples"]
    scaled = phase * (len(samples) - 1)
    index = min(int(scaled), len(samples) - 2)
    return samples[index] + (samples[index + 1] - samples[index]) * (scaled - index)


def close_plant(points, distances):
    if len(points) >= 4:
        first = points[len(points) // 4]
        last = points[-1 - len(points) // 4]
        distances.append(math.dist(first[:2], last[:2]))
    points.clear()


def floor_id(frame):
    return (frame.get("floor") or {}).get("component")


def relative_to_floor(frame, position):
    translation = (frame.get("floor") or {}).get("translation")
    return [axis - origin for axis, origin in zip(position, translation)] if translation else position


def dragon_stalk_entry(frames, metadata):
    clip = metadata.get("Dragon/Stalk")
    track = next((item for item in clip["contacts"] if item["bone"] == "DEF-foot_R"), None) if clip else None
    if not track:
        return None
    montage_start = None
    toe_gaps, supported_times, ankles, toes = [], [], [], []
    for frame in frames:
        floor = frame.get("floor")
        if not frame["input"] or frame["clip"] != "Stalk" or not floor or not frame["grounded"]:
            continue
        if montage_start is None:
            montage_start = frame["time"]
        elapsed = frame["time"] - montage_start
        if elapsed >= .25:
            break
        mesh = next((name for name, feet in frame["foot_positions"].items()
                     if name in frame["montages"] and {"DEF-foot_R", "DEF-toe_R"}.issubset(feet)), None)
        if not mesh:
            continue
        phase = frame["montages"][mesh]["position"] / clip["duration"] % 1.0
        if contact_strength(track, phase) < .75 or floor["normal"][2] <= 0:
            continue
        feet = frame["foot_positions"][mesh]
        toe = feet["DEF-toe_R"]
        vertical_gap = sum((point - origin) * normal for point, origin, normal in zip(toe, floor["impact"], floor["normal"])) / floor["normal"][2]
        toe_gaps.append(vertical_gap)
        if -.45 * 26 <= vertical_gap <= 26:
            supported_times.append(elapsed)
            ankles.append(relative_to_floor(frame, feet["DEF-foot_R"]))
            toes.append(relative_to_floor(frame, toe))

    def excursion(points):
        return round(max(math.dist(points[0][:2], point[:2]) for point in points[1:]), 2) if len(points) >= 2 else None

    return {"entry_duration_s": .25, "authored_contact_frames": len(toe_gaps), "near_floor_frames": len(ankles),
            "toe_floor_gap_range_cm": measured_range(toe_gaps) if toe_gaps else None,
            "first_near_floor_s": round(supported_times[0], 3) if supported_times else None,
            "near_floor_ankle_excursion_cm": excursion(ankles), "near_floor_toe_excursion_cm": excursion(toes)}


def rifle_stop(frames):
    release = next((index for index in range(1, len(frames))
                    if frames[index - 1]["input"] and not frames[index]["input"]), None)
    if release is None:
        return None
    braking = frames[release - 1:]
    origin = braking[0]
    fixed_floor = floor_id(origin)
    for prior, current in zip(braking, braking[1:]):
        dt = current["time"] - prior["time"]
        if not current["grounded"] or floor_id(current) != fixed_floor or not 0 < dt <= .15:
            return {"valid": False, "reason": "discontinuous sample time or floor after input release"}
        speed = max(math.hypot(*prior["velocity"]), math.hypot(*current["velocity"]))
        if math.dist(prior["position"], current["position"]) > 36. + 1.8 * speed * dt:
            return {"valid": False, "reason": "capsule displacement exceeded the simulated speed"}
    stationary = next((frame for frame in braking[1:] if math.hypot(*frame["velocity"][:2]) <= 15.), None)
    stops = [frame for frame in braking[1:] if "WalkStopForward" in (frame["clip"] or "") and frame["montages"]]
    if stationary is None or not stops or math.hypot(*origin["velocity"][:2]) <= 15.:
        return {"valid": False, "reason": "missing walk-to-idle transition"}

    meshes = [name for name, feet in stops[0]["foot_positions"].items()
              if name in stops[0]["montages"] and {"foot_l", "foot_r"}.issubset(feet)]
    if len(meshes) != 1:
        return {"valid": False, "reason": "could not identify the rider montage mesh"}
    mesh, = meshes
    speed = math.hypot(*origin["velocity"][:2])
    direction = [component / speed for component in origin["velocity"][:2]]

    def relative_position(frame, point):
        return sum((point[axis] - frame["position"][axis]) * direction[axis] for axis in range(2))

    excursion = {}
    for channel, bones in (("foot_positions", ("foot_l", "foot_r")), ("body_positions", ("root", "pelvis"))):
        reference = origin.get(channel, {}).get(mesh, {})
        for bone in bones:
            if bone in reference:
                initial = relative_position(origin, reference[bone])
                motion = [relative_position(frame, frame[channel][mesh][bone]) - initial for frame in stops
                          if bone in frame.get(channel, {}).get(mesh, {})]
                if motion:
                    excursion[bone] = round(max(map(abs, motion)), 2)
    montages = [frame["montages"][mesh] for frame in stops if mesh in frame["montages"]]
    rates = [montage["rate"] for montage in montages]
    idle = next((frame for frame in braking if frame["time"] > stops[-1]["time"]), None)
    return {
        "valid": True,
        "initial_speed_cm_s": round(speed, 2),
        "time_to_stationary_s": round(stationary["time"] - origin["time"], 3),
        "capsule_stop_distance_cm": round(math.dist(origin["position"][:2], stationary["position"][:2]), 2),
        "sequence": montages[0].get("sequence"),
        "first_stop_pose_s": round(montages[0]["position"], 3),
        "stop_play_rate_range": [round(min(rates), 3), round(max(rates), 3)],
        "idle_delay_after_stationary_s": round(idle["time"] - stationary["time"], 3) if idle else None,
        "peak_fore_aft_excursion_relative_to_capsule_cm": excursion,
    }


def summarize(frames, metadata):
    if len(frames) < 2:
        return {"frames": len(frames)}
    points, distances = {}, {}
    clearances, body_heights, dragon_torso_pitch = {}, {}, []
    speeds, rates = [], []
    for frame in frames:
        if not frame["input"] or not frame["grounded"]:
            for (_, _, bone), series in points.items():
                close_plant(series, distances.setdefault(bone, []))
            continue
        speeds.append(math.hypot(*frame["velocity"][:2]))
        floor = frame.get("floor")
        for bones in frame.get("body_positions", {}).values():
            for name, position in bones.items():
                body_heights.setdefault(name, []).append(position[2] - frame["position"][2])
            if "DEF-chest" in bones and "DEF-pelvis" in bones:
                fore_aft = [a - b for a, b in zip(bones["DEF-chest"], bones["DEF-pelvis"])]
                dragon_torso_pitch.append(math.degrees(math.atan2(fore_aft[2], math.hypot(*fore_aft[:2]))))
        clip_id = frame["clip"]
        clip = metadata.get(clip_id) or metadata.get(f"Dragon/{clip_id}")
        active = set()
        for mesh, foot_positions in frame["foot_positions"].items():
            montage = frame["montages"].get(mesh)
            if not clip or not montage:
                continue
            rates.append(montage["rate"])
            phase = montage["position"] / clip["duration"] % 1.0
            for track in clip["contacts"]:
                position = foot_positions.get(track["bone"])
                if position and contact_strength(track, phase) >= .75:
                    key = (mesh, clip_id, track["bone"])
                    active.add(key)
                    points.setdefault(key, []).append(relative_to_floor(frame, position))
                    if floor:
                        height = sum((point - origin) * normal for point, origin, normal in zip(position, floor["impact"], floor["normal"]))
                        clearances.setdefault(track["bone"], []).append(height)
        for key in points.keys() - active:
            close_plant(points[key], distances.setdefault(key[2], []))
    for (_, _, bone), series in points.items():
        close_plant(series, distances.setdefault(bone, []))
    all_distances = [distance for series in distances.values() for distance in series]
    result = {
        "frames": len(frames),
        "observed_fps": round((len(frames) - 1) / (frames[-1]["time"] - frames[0]["time"]), 2),
        "peak_cm_s": round(max(speeds, default=0), 2),
        "complete_plant_windows": len(all_distances),
        "play_rates": sorted(set(round(rate, 3) for rate in rates)),
    }
    if all_distances:
        result["median_drift_cm"] = round(median(all_distances), 2)
        result["p95_drift_cm"] = p95(all_distances)
        result["contacts"] = {bone: {"windows": len(series), "p95_drift_cm": p95(series)}
                              for bone, series in sorted(distances.items()) if series}
    if clearances:
        result["stance_bone_floor_clearance_cm"] = {bone: measured_range(values) for bone, values in sorted(clearances.items())}
    if body_heights:
        result["body_height_relative_to_capsule_cm"] = {bone: measured_range(values) for bone, values in sorted(body_heights.items())}
    if dragon_torso_pitch:
        result["dragon_pelvis_to_chest_pitch_degrees"] = measured_range(dragon_torso_pitch)
    return result


def measured_range(values):
    return {"minimum": round(min(values), 2), "median": round(median(values), 2), "maximum": round(max(values), 2)}


def p95(values):
    return round(sorted(values)[math.ceil(.95 * len(values)) - 1], 2)


def estimate_blend_stance(frames, dragon):
    """Estimate flat-ground stance independently of native blendspace phase."""
    bones = (("DEF-hand_L", "DEF-hand_R", "DEF-foot_L", "DEF-foot_R") if dragon else ("foot_l", "foot_r"))
    height_limit, vertical_speed_limit = (14, 65) if dragon else (6, 30)
    peak = max((math.hypot(*frame["velocity"][:2]) for frame in frames if frame["input"] and frame["grounded"]), default=0)
    if peak < 100:
        return {"windows": 0}
    tracks = {}
    for frame in frames:
        for mesh, feet in frame["foot_positions"].items():
            if all(bone in feet for bone in bones):
                eligible = (frame["input"] and frame["grounded"] and mesh not in frame["montages"]
                            and .90 * peak <= math.hypot(*frame["velocity"][:2]))
                for bone in bones:
                    point = feet[bone]
                    tracks.setdefault((mesh, bone), []).append((frame["time"], relative_to_floor(frame, point),
                                                               point[2] - frame["position"][2], eligible))
    distances = []
    for track in tracks.values():
        support = sorted(sample[2] for sample in track if sample[3])
        if len(support) < 6:
            continue
        low = support[len(support) // 10]
        series = []
        for a, b in zip(track, track[1:]):
            dt = b[0] - a[0]
            if (a[3] and b[3] and 0 < dt <= .12 and max(a[2], b[2]) <= low + height_limit
                    and abs(b[2] - a[2]) <= vertical_speed_limit * dt):
                series.append(a[1])
            else:
                close_plant(series, distances)
        close_plant(series, distances)
    result = {"windows": len(distances)}
    if distances:
        result["median_cm"] = round(median(distances), 2)
        result["p95_cm"] = p95(distances)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("--metadata", type=Path, required=True)
    parser.add_argument("--estimate-blends", action="store_true", help="Report low-foot stance estimates for native flat-ground blendspaces")
    args = parser.parse_args()
    capture = json.loads(args.capture.read_text(encoding="utf-8"))
    metadata = json.loads(args.metadata.read_text(encoding="utf-8"))["clips"]
    result = {name: summarize(frames, metadata) for name, frames in capture["scenarios"].items()}
    for name, frames in capture["scenarios"].items():
        scenario = name.rsplit("/", 1)[-1].split("_repeat_", 1)[0]
        for mode in ("body_control", "body_support", "lock_control", "foot_lock", "entry_control", "stalk_entry"):
            scenario = scenario.removesuffix(f"_{mode}")
        if scenario.startswith("rifle_"):
            result[name]["walk_stop"] = rifle_stop(frames)
        if scenario == "dragon_stalk":
            result[name]["stalk_entry"] = dragon_stalk_entry(frames, metadata)
        if args.estimate_blends and scenario in ("unarmed_forward", "unarmed_strafe", "dragon_forward"):
            result[name]["native_stance_estimate"] = estimate_blend_stance(frames, scenario == "dragon_forward")
    if capture.get("rejected_attempts"):
        result["rejected_attempts"] = capture["rejected_attempts"]
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
