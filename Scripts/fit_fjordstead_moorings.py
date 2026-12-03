"""Find positions for the original Fjordstead boats beside the measured pier."""

import argparse
import json
from math import cos, radians, sin
from pathlib import Path

from build_fjordstead_seabed import digest, read, triangle_height


DECK_HALF_WIDTH_CM = 194
PIER_GAP_CM = 60
MINIMUM_KEEL_CLEARANCE_CM = 75
MINIMUM_LENGTH_ALONGSIDE = .90
VISIBLE_WATER_HEIGHT_CM = 188


def fit(plan, audit, bed):
    yaw = radians(plan["yaw_deg"])
    forward, across = cos(yaw), sin(yaw)
    root_x, root_y, _ = plan["deck_root_cm"]
    bed_x, bed_y, bed_z = plan["bed_origin_cm"]
    assert abs(root_x - bed_x) < .001 and abs(root_y - bed_y) < .001

    def world(x, y):
        return root_x + forward * x - across * y, root_y + across * x + forward * y

    def height(x, y):
        u, v = forward * x - across * y, across * x + forward * y
        local_z = triangle_height(bed["vertices"], bed["triangles"], u, v)
        return None if local_z is None else local_z + bed_z

    moorings = []
    for boat, side in zip(sorted(audit["boats"], key=lambda row: row["name"]), (-1, 1), strict=True):
        low, high = boat["mesh_box_min"], boat["mesh_box_max"]
        length, width, rise = [(end - start) * scale for start, end, scale in zip(low, high, boat["scale"])]
        assert 1000 < length < 1200 and 210 < width < 225 and 220 < rise < 240
        assert abs(low[0] + high[0]) < .001 and abs(low[1] + high[1]) < .001
        lateral = side * (DECK_HALF_WIDTH_CM + PIER_GAP_CM + width / 2)
        keel = VISIBLE_WATER_HEIGHT_CM - .31 * rise
        for along in range(-1350, -1801, -50):
            deck_adjacent = (along + length / 2 - max(-1950, along - length / 2)) / length
            if deck_adjacent < MINIMUM_LENGTH_ALONGSIDE:
                break
            samples = []
            for x in range(-4, 5):
                for y in range(-2, 3):
                    px, py = along + x * length / 8, lateral + y * width / 4
                    floor = height(px, py)
                    if floor is not None:
                        samples.append({"xy_cm": world(px, py), "bed_cm": floor})
            if len(samples) != 45 or keel - max(row["bed_cm"] for row in samples) < MINIMUM_KEEL_CLEARANCE_CM:
                continue
            component, = boat["primitives"].values()
            moorings.append({"actor": boat["name"], "mesh": component["mesh"], "materials": component["materials"],
                             "world_cm": [*world(along, lateral), keel - low[2] * boat["scale"][2]],
                             "yaw_deg": plan["yaw_deg"] + 180, "scale": boat["scale"],
                             "alongside_fraction": deck_adjacent, "hull_to_deck_gap_cm": PIER_GAP_CM,
                             "minimum_keel_clearance_cm": keel - max(row["bed_cm"] for row in samples),
                             "keel_cm": keel, "bed_samples": samples})
            break
    if len(moorings) != 2:
        raise ValueError("Both original boats must fit the measured bed and deck")
    return {"boats": moorings, "waterline_cm": VISIBLE_WATER_HEIGHT_CM}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fit", type=Path)
    parser.add_argument("author_audit", type=Path)
    parser.add_argument("bed_mesh", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    plan, audit, bed = [read(path) for path in (args.fit, args.author_audit, args.bed_mesh)]
    if (not audit["passed"] or audit["before_sha256"] != audit["after_sha256"]
            or audit["fit_sha256"] != digest(args.fit).upper() or plan["bed_buffers_sha256"] != digest(args.bed_mesh)):
        parser.error("Use the matching unsaved authoring audit and baked bed geometry")
    result = fit(plan, audit, bed)
    result.update(map_sha256=audit["before_sha256"], fit_sha256=digest(args.fit).upper(),
                  author_audit_sha256=digest(args.author_audit).upper(), bed_mesh_sha256=digest(args.bed_mesh).upper())
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    for boat in result["boats"]:
        print(f"{boat['actor']} has {boat['minimum_keel_clearance_cm']:.2f} cm clearance and "
              f"{boat['alongside_fraction']:.1%} of its hull alongside the deck")


if __name__ == "__main__":
    main()
