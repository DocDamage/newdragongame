"""Measure per-pixel grade changes against the repeated grade-on views."""

import json
from pathlib import Path
import sys

import numpy as np
from PIL import Image


report_path = Path(sys.argv[1]).resolve()
raw = json.loads(report_path.read_text(encoding="utf-8-sig"))
cooked = raw.get("cooked", False)
expected_hours = {"12", "22"}
if cooked:
    data = {"passed": raw.get("passed", False), "capture_size_px": [raw.get("width"), raw.get("height")],
            "hours": {hour: raw[f"hour{hour}"] for hour in sorted(expected_hours) if f"hour{hour}" in raw}}
else:
    data = raw.get("lighting", {})
if not data.get("passed") or set(data.get("hours", {})) != expected_hours:
    captures = {hour: sorted(record.get("captures", {})) for hour, record in data.get("hours", {}).items()}
    print(json.dumps({
        "capture_report": str(report_path), "cooked": cooked, "both_hours_exceed_control": False,
        "message": raw.get("message", "No complete day and night lighting comparison"),
        "recorded_captures": captures, "missing_hours": sorted(expected_hours - captures.keys()),
    }, indent=2))
    sys.exit(1)
summary = {"capture_report": str(report_path), "cooked": cooked, "resolution": data["capture_size_px"], "hours": {}}
for hour, record in data["hours"].items():
    captures = record["captures"]
    assert len({shot["world_time_s"] for shot in captures.values()}) == 1
    assert [captures[key]["grade_enabled"] for key in ("grade_on", "grade_off", "grade_on_control")] == [True, False, True]
    frames = {}
    raw_frames = {}
    for variant, shot in captures.items():
        with Image.open(report_path.parent / shot["filename"]) as image:
            assert list(image.size) == data["capture_size_px"], shot
            frames[variant] = np.asarray(image.convert("RGB"), dtype=np.int16)
        if "single_frame_filename" in shot:
            with Image.open(report_path.parent / shot["single_frame_filename"]) as image:
                assert list(image.size) == data["capture_size_px"], shot
                raw_frames[variant] = np.asarray(image.convert("RGB"), dtype=np.int16)
    on, off, repeat = (frames[key] for key in ("grade_on", "grade_off", "grade_on_control"))
    difference = abs(on - off)
    repeat_difference = abs(repeat - off)
    drift = abs(on - repeat)
    mean_difference = min(difference.mean(), repeat_difference.mean())
    mean_drift = drift.mean()
    sample_drift = 0.0
    live_observation = {}
    if cooked:
        counts = {key: record[key] for key in ("active_directional", "active_skylights", "near_active_local_lights")}
        expected_sun = record["expected_sun_z"]
        assert abs(record["actual_sun_z"] - expected_sun) <= 0.02, record
        assert all(shot["pixels_read"] == np.prod(data["capture_size_px"]) for shot in captures.values())
        assert all(shot["clock"] == int(hour) and abs(shot["sun_z"] - record["actual_sun_z"]) <= 1e-6
                   for shot in captures.values()), record
        if "unpaused_warmup_stability" in record:
            warm = record["unpaused_warmup_stability"]
            assert record["unpaused_sky_warm_frames"] >= 72 and record["unpaused_sky_warm_seconds"] >= 4.0
            groups = [record[f"{variant}_stability"] for variant in captures]
            if record.get("grade_comparison_uses_paused_world"):
                assert len(warm["readbacks"]) >= 3 and all(shot["effective_view_matches"] for shot in warm["readbacks"])
                assert record["live_view_settled"] == warm["settled"]
                assert record["capture_views_before_first_unpaused_readback"] >= 72
                frozen_time = record["frozen_world_time_s"]
                assert all(shot["world_time_s"] == frozen_time for shot in captures.values())
                assert all(shot["world_time_s"] == frozen_time and shot["effective_view_matches"]
                           for group in groups for shot in group["readbacks"])
                live_observation = {
                    "live_view_settled": warm["settled"],
                    "largest_live_same_state_rgb_delta": round(max(shot.get("mean_rgb_delta", 0.0)
                                                                  for shot in warm["readbacks"]), 4),
                }
            else:
                groups.insert(0, warm)
            for group in groups:
                assert group["settled"] and len(group["readbacks"]) >= 3, group
                history = group["readbacks"]
                assert all(right["frame"] - left["frame"] >= group["frame_gap"]
                           for left, right in zip(history, history[1:])), group
                assert history[-1]["consecutive_stable_pairs"] >= 2, group
                assert group["accepted_max_mean_rgb_delta"] <= group["mean_limit"], group
                assert group["accepted_max_pixels_over_4"] <= np.prod(data["capture_size_px"]) * group["changed_fraction_limit"], group
                image_count = group.get("raw_images_per_readback", 1)
                if image_count > 1:
                    assert image_count == 8 and set(raw_frames) == set(captures), group
                    prior_frame = -1
                    for row in history:
                        sample_frames = row["raw_image_frames"]
                        assert len(sample_frames) == image_count and sample_frames == sorted(set(sample_frames)), row
                        assert prior_frame < sample_frames[0] <= sample_frames[-1] == row["frame"], row
                        prior_frame = row["frame"]
            sample_drift = max(shot["same_state_max_mean_rgb_delta"] for shot in captures.values())
    else:
        counts = {key: len(rows) for key, rows in record["lights"].items()}
        expected_sun = record["expected_sun_forward_z"]
    summary["hours"][hour] = {
        "mean_rgb_delta": round(float(difference.mean()), 4),
        "mean_repeat_on_vs_off_rgb_delta": round(float(repeat_difference.mean()), 4),
        "mean_same_grade_rgb_delta": round(float(mean_drift), 4),
        "largest_accepted_same_state_rgb_delta": round(float(sample_drift), 4),
        "grade_change_exceeds_same_grade_control": bool(mean_difference > max(mean_drift, sample_drift)),
        "changed_pixels_over_4": int((difference.max(axis=2) > 4).sum()),
        "control_pixels_over_4": int((drift.max(axis=2) > 4).sum()),
        "median_grade_on_rgb": np.median(on, axis=(0, 1)).tolist(),
        "median_grade_off_rgb": np.median(off, axis=(0, 1)).tolist(),
        "active_light_counts": counts,
        "expected_sun_forward_z": expected_sun,
        **live_observation,
    }
    if raw_frames:
        raw_on, raw_off, raw_repeat = (raw_frames[key] for key in ("grade_on", "grade_off", "grade_on_control"))
        summary["hours"][hour]["rendered_images_per_integrated_result"] = captures["grade_on"]["raw_images_per_readback"]
        summary["hours"][hour]["single_frame_mean_rgb_delta"] = round(float(abs(raw_on - raw_off).mean()), 4)
        summary["hours"][hour]["single_frame_same_grade_mean_rgb_delta"] = round(float(abs(raw_on - raw_repeat).mean()), 4)
summary["both_hours_exceed_control"] = all(
    row["grade_change_exceeds_same_grade_control"] for row in summary["hours"].values())
print(json.dumps(summary, indent=2))
