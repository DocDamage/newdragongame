"""Compare two Unreal CSV captures from the same surface-pilot walk."""

import argparse
import csv
import gzip
import json
import math
from pathlib import Path
import statistics
import sys


TIMINGS = ("FrameTime", "GameThreadTime", "RenderThreadTime", "RHIThreadTime", "GPUTime")
MEMORY = (
    "GPUMem/LocalUsedMB", "GPUMem/LocalBudgetMB", "GPUMem/SystemUsedMB",
    "TextureStreaming/StreamingPool", "TextureStreaming/WantedMips", "TextureStreaming/CachedMips",
    "TextureStreaming/NonStreamingMips", "TextureStreaming/PendingStreamInData",
    "TextureStreaming/ResidentMeshMem", "TextureStreaming/StreamedMeshMem",
)
COUNTS = (
    "RHI/DrawCalls", "RHI/PrimitivesDrawn", "GPUSceneInstanceCount", "SceneCulling/NumStaticInstances",
    "SceneCulling/NumDynamicInstances", "DrawCall/Translucency", "DrawCall/FXSystemPreRender",
    "LevelStreaming/NumLevelsMakingVisible", "LevelStreaming/NumLevelsMakingInvisible",
)
STREAMING = ("TextureStreaming/DesiredDataLoadedPercent",)
METRIC_GROUPS = {"timings_ms": TIMINGS, "memory_mib": MEMORY,
                 "engine_counts": COUNTS, "texture_streaming_percent": STREAMING}
PLATFORM = ("ShaderPlatform", "RHIName", "RHIFeatureLevel", "GPU", "GPUDriver",
            "SystemResolution.ResX", "SystemResolution.ResY")
METADATA = (*PLATFORM, "StreamingPoolSizeMB")
METADATA_BY_COLUMN = {name.casefold(): name for name in METADATA}
ROUTE = ("map", "pilot", "engine", "region_grade", "start", "destination")
SURFACE_SWITCH = "scaleborn.ReferenceCoast.SurfacePilot"


def read_profile(path):
    opener = gzip.open if path.suffix == ".gz" else open
    with opener(path, "rt", encoding="utf-8-sig", newline="") as capture:
        rows = list(csv.reader(capture))
    headers = [index for index, row in enumerate(rows) if row and row[0] == "EVENTS" and "FrameTime" in row]
    if not headers:
        raise ValueError(f"{path} has no Unreal CSV frame header")
    header = rows[headers[-1]]
    metadata = {}
    frames = []
    for index, row in enumerate(rows[headers[0] + 1:], headers[0] + 1):
        if not row or (row[0] == "EVENTS" and "FrameTime" in row):
            continue
        if index > headers[-1] and row[0].startswith("["):
            for cell, value in zip(row[::2], row[1::2]):
                key = METADATA_BY_COLUMN.get(cell[1:-1].casefold()) if cell.startswith("[") and cell.endswith("]") else None
                if key:
                    metadata[key] = value
        elif any(row):
            frames.append(row)
    return header, frames, metadata


def numeric_column(frames, index, timing):
    values = []
    for row in frames:
        if index >= len(row):
            continue
        try:
            value = float(row[index])
        except ValueError:
            continue
        if math.isfinite(value) and (value > 0 if timing else value >= 0):
            values.append(value)
    return sorted(values)


def metric(values, timing):
    def percentile(fraction):
        return values[math.ceil(len(values) * fraction) - 1]

    result = {"samples": len(values), "median": statistics.median(values),
              "p95": percentile(.95), "p99": percentile(.99), "max": values[-1]}
    if timing:
        result.update({"over_33_3_ms": sum(value > 33.3 for value in values),
                       "over_50_ms": sum(value > 50 for value in values)})
    return result


def load_run(report_path, surface):
    if report_path.is_dir():
        report_path /= "walk_headless.json"
    route = json.loads(report_path.read_text(encoding="utf-8-sig"))
    if str(route.get("surface_pilot")) != surface or not route.get("walk_passed"):
        raise ValueError(f"{report_path} does not report a completed SurfacePilot={surface} walk")
    if route.get("rendered"):
        raise ValueError(f"{report_path} used the extra scene-capture pass during the route")
    setup = route.get("profile_setup")
    if setup and setup.get("cvars", {}).get(SURFACE_SWITCH) != surface:
        raise ValueError(f"{report_path} did not observe SurfacePilot={surface} in PIE")
    if not route.get("performance_csv"):
        raise ValueError(f"{report_path} has no performance_csv value")
    capture = report_path.with_name(route["performance_csv"])
    header, frames, metadata = read_profile(capture)
    metrics = {}
    for group, names in METRIC_GROUPS.items():
        metrics[group] = {}
        for name in names:
            if name in header:
                timing = group == "timings_ms"
                values = numeric_column(frames, header.index(name), timing)
                if values:
                    metrics[group][name] = metric(values, timing)
    if "FrameTime" not in metrics["timings_ms"]:
        raise ValueError(f"{capture} has no positive frame time samples")
    samples = route.get("samples", [])
    return {
        "route_report": str(report_path.resolve()),
        "profile_csv": str(capture.resolve()),
        "route": {key: route.get(key) for key in ROUTE},
        "final_distance_cm": route.get("final_distance_cm"),
        "last_route_sample_s": samples[-1]["time"] if samples else None,
        "csv_frame_rows": len(frames),
        "csv_metadata": metadata,
        "profile_setup": setup,
        **metrics,
        "unavailable_metrics": [name for group, names in METRIC_GROUPS.items()
                                for name in names if name not in metrics[group]],
    }


def compare(baseline, pilot):
    differences = [key for key in ROUTE[:-2] if baseline["route"][key] != pilot["route"][key]]
    for key in ("start", "destination"):
        lhs, rhs = baseline["route"][key], pilot["route"][key]
        if lhs is None or rhs is None or math.dist(lhs, rhs) > 5:
            differences.append(key)
    first, second = baseline["csv_metadata"], pilot["csv_metadata"]
    differences.extend(key for key in METADATA if key in first and key in second and first[key] != second[key])
    viewport_confirmed = False
    first_setup, second_setup = baseline["profile_setup"], pilot["profile_setup"]
    if first_setup and second_setup:
        first_size, second_size = first_setup.get("viewport_size_px"), second_setup.get("viewport_size_px")
        if first_size and second_size:
            if first_size != second_size:
                differences.append("PIE viewport size")
            viewport_confirmed = first_size == second_size and all(pixels > 0 for pixels in first_size)
        first_cvars, second_cvars = first_setup.get("cvars", {}), second_setup.get("cvars", {})
        differences.extend(key for key in sorted(first_cvars.keys() | second_cvars.keys())
                           if key != SURFACE_SWITCH and first_cvars.get(key) != second_cvars.get(key))
    if differences:
        raise ValueError("The captures differ on " + ", ".join(differences))
    delta = {}
    for group in METRIC_GROUPS:
        delta[group] = {}
        for metric_name, original in baseline[group].items():
            current = pilot[group].get(metric_name)
            if current:
                delta[group][metric_name] = {
                    statistic: round(current[statistic] - original[statistic], 4)
                    for statistic in ("median", "p95", "p99", "max")
                }
    return {"baseline": baseline, "pilot": pilot, "pilot_minus_baseline": delta,
            "percentile_method": "nearest rank",
            "matched_viewport_confirmed": viewport_confirmed,
            "unconfirmed_platform_fields": [key for key in PLATFORM if key not in first or key not in second]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original", type=Path, help="SurfaceOff directory or its walk_headless.json")
    parser.add_argument("pilot", type=Path, help="SurfaceOn directory or its walk_headless.json")
    parser.add_argument("--output", type=Path, help="Write the comparison JSON to this file")
    args = parser.parse_args()
    try:
        report = compare(load_run(args.original, "0"), load_run(args.pilot, "1"))
        formatted = json.dumps(report, indent=2) + "\n"
        if args.output:
            args.output.write_text(formatted, encoding="utf-8")
        else:
            sys.stdout.write(formatted)
    except (OSError, ValueError, csv.Error) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
