"""Fit the Fjordstead deck, ramp, piles, and land approach to verified terrain."""

import argparse
from collections import Counter, defaultdict
import json
import math
from pathlib import Path

from build_fjordstead_seabed import CANDIDATE, PILE_EMBED_CM, digest, lerp, read, triangle_height


DECK_LANDWARD_EDGE_CM = 151
DECK_WATER_CLEARANCE_CM = 110
RAMP_RUN_CM = 600
RAMP_HALF_WIDTH_CM = 194
APPROACH_SPACING_CM = 200
APPROACH_OFFSETS_CM = (-130, -65, 0, 65, 130)
CELL_CM = 1600


def index_terrain(vertices, faces):
    cells = defaultdict(list)
    for face in faces:
        xs, ys = ([vertices[i][axis] for i in face] for axis in range(2))
        for x in range(math.floor(min(xs) / CELL_CM), math.floor(max(xs) / CELL_CM) + 1):
            for y in range(math.floor(min(ys) / CELL_CM), math.floor(max(ys) / CELL_CM) + 1):
                cells[x, y].append(face)

    def floor(x, y):
        height = triangle_height(vertices, cells.get((math.floor(x / CELL_CM), math.floor(y / CELL_CM)), ()), x, y)
        if height is None:
            raise ValueError(f"Approach leaves the installed terrain at {x:.2f}, {y:.2f}")
        return height

    return floor


def measure_land_approach(floor, waypoints):
    profiles = []
    for start, finish in zip(waypoints, waypoints[1:]):
        dx, dy = finish[0] - start[0], finish[1] - start[1]
        length = math.hypot(dx, dy)
        nx, ny = -dy / length, dx / length
        segments = math.ceil(length / APPROACH_SPACING_CM)
        sections = []
        for station in range(segments + 1):
            x, y = (lerp(a, b, station / segments) for a, b in zip(start, finish))
            sections.append([floor(x + nx * offset, y + ny * offset) for offset in APPROACH_OFFSETS_CM])
        rise = max(abs(y - x) for a, b in zip(sections, sections[1:]) for x, y in zip(a, b))
        grade = rise * segments / length
        cross = max(abs(s[-1] - s[0]) for s in sections)
        if grade > math.tan(math.radians(25)) or cross > 90:
            raise ValueError("The proposed route needs a local grade or cross-slope change")
        profiles.append({
            "from_cm": [*start, sections[0][2]], "to_cm": [*finish, sections[-1][2]],
            "length_cm": length, "sections": len(sections), "samples": len(sections) * len(APPROACH_OFFSETS_CM),
            "max_longitudinal_grade": grade, "maximum_full_width_floor_difference_cm": cross,
        })
    return profiles


def fit(terrain, seabed, live):
    root_x, root_y = seabed["mesh_origin_cm"][:2]
    yaw = math.radians(seabed["design_pier_yaw_deg"])
    co, si = math.cos(yaw), math.sin(yaw)
    deck_top = live["coverage_pilot_volume"]["surface_candidate_cm"] + DECK_WATER_CLEARANCE_CM
    original = live["assembly_before"]
    original_root_z = original["root_cm"][2]
    members = {part["actor"]: part for part in original["members"]}
    deck_colliders = [part for part in members.values() if part["role"] == "deck_collider"]
    clearances = [original_root_z - part["bounds_center_cm"][2] - part["bounds_extent_cm"][2]
                  for part in deck_colliders]
    prior_edge = max(part["bounds_center_cm"][0] + part["bounds_extent_cm"][0] - original["root_cm"][0]
                     for part in deck_colliders)
    if len(deck_colliders) != 7 or any(abs(value - 2) > .02 for value in clearances) or abs(prior_edge - 151) > .02:
        raise ValueError("The original deck topology differs from the measured ramp joint")
    root_z = deck_top + 2

    def world_xy(x, y):
        return root_x + co * x - si * y, root_y + si * x + co * y

    floor = index_terrain(terrain["vertices"], terrain["triangles"])
    ramp_end = DECK_LANDWARD_EDGE_CM + RAMP_RUN_CM
    ramp_widths = (-RAMP_HALF_WIDTH_CM, *APPROACH_OFFSETS_CM, RAMP_HALF_WIDTH_CM)
    threshold_samples = [floor(*world_xy(ramp_end, y)) for y in ramp_widths]
    ramp_landing_z = max(threshold_samples) + 0.25
    grade = (deck_top - ramp_landing_z) / RAMP_RUN_CM
    if not 0 < grade < math.tan(math.radians(15)) or max(threshold_samples) - min(threshold_samples) > 2:
        raise ValueError("Ramp grade or threshold is incompatible with the observed terrain")
    for t in (0, .25, .5, .75, 1):
        x = lerp(DECK_LANDWARD_EDGE_CM, ramp_end, t)
        for y in ramp_widths:
            if floor(*world_xy(x, y)) > lerp(deck_top, ramp_landing_z, t) + .01:
                raise ValueError("Installed terrain intrudes above the fitted ramp")

    support = live["candidates"][CANDIDATE]["piles"]
    support_types = Counter()
    piles = []
    for contact in support:
        part = members[contact["source_pile"]]
        old_top = part["bounds_center_cm"][2] + part["bounds_extent_cm"][2]
        new_top = old_top - original_root_z + root_z
        heights = contact["dry_or_wet_support_z_cm"]
        if len(heights) != 5 or not contact["all_five_floor_samples_reach_modeled_pile"]:
            raise ValueError(f"Incomplete live pile support at {part['actor']}")
        surfaces = {row["land_above_surface_screen"] for row in contact["foot_samples"]}
        if len(surfaces) != 1:
            raise ValueError(f"Mixed dry and seabed footprint at {part['actor']}")
        support_kind = "reference terrain" if surfaces.pop() else "candidate seabed"
        bottom = min(heights) - PILE_EMBED_CM
        length = new_top - bottom
        if not 90 <= length <= 800 or max(heights) - min(heights) > 80:
            raise ValueError(f"Pile sizing outside the measured fit limits at {part['actor']}")
        support_types[support_kind] += 1
        thumb = contact["foot_samples"][0]["xy_cm"]
        piles.append({"actor": part["actor"], "mesh": part["asset"], "center_xy_cm": thumb,
                      "top_cm": new_top, "bed_z_cm": heights, "bottom_cm": bottom, "height_cm": length,
                      "source_height_cm": 2 * part["bounds_extent_cm"][2], "support": support_kind})
    if support_types != {"reference terrain": 4, "candidate seabed": 10}:
        raise ValueError("Expected four dry and ten seabed piles on the registered candidate")

    ox, oy = live["region_center_cm"][:2]
    plaza = (ox - 14800, oy - 5100)
    old_landing = (ox - 17500, oy - 8600)
    handoff = world_xy(ramp_end + 450, 0)
    foot = world_xy(ramp_end, 0)
    approach = measure_land_approach(floor, (plaza, old_landing, handoff, foot))
    return {
        "candidate": CANDIDATE, "deck_root_cm": [root_x, root_y, root_z], "yaw_deg": seabed["design_pier_yaw_deg"],
        "bed_origin_cm": seabed["mesh_origin_cm"],
        "deck_collision_top_cm": deck_top, "deck_top_above_water_cm": DECK_WATER_CLEARANCE_CM,
        "ramp": {
            "span_cm": RAMP_RUN_CM, "width_cm": 2 * RAMP_HALF_WIDTH_CM,
            "deck_join_cm": [*world_xy(DECK_LANDWARD_EDGE_CM, 0), deck_top],
            "land_join_cm": [*foot, ramp_landing_z], "threshold_ground_heights_cm": threshold_samples,
            "maximum_threshold_step_cm": ramp_landing_z - min(threshold_samples), "grade": grade,
        },
        "piles": piles, "approach": approach,
        "total_approach_length_cm": sum(segment["length_cm"] for segment in approach),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("terrain", type=Path)
    parser.add_argument("seabed_fit", type=Path)
    parser.add_argument("live_bed", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    seabed = read(args.seabed_fit)
    live = read(args.live_bed)
    if (not live["passed"] or not live["assembly_preserved"]
            or live["candidate_bed_buffer_sha256"] != seabed["mesh_sha256"]
            or live["candidate_bed_support"]["offshore_footing_hits"] != 50
            or digest(args.terrain) != seabed["terrain_sha256"]):
        parser.error("The terrain and candidate bed must match their successful live support replay")
    result = fit(read(args.terrain), seabed, live)
    result["terrain_sha256"] = seabed["terrain_sha256"]
    result["bed_buffers_sha256"] = seabed["mesh_sha256"]
    result["live_measurement_sha256"] = digest(args.live_bed)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(f"Approach {result['total_approach_length_cm'] / 100:.2f} m, "
          f"ramp grade {result['ramp']['grade']:.1%}, {len(result['piles'])} fitted piles")


if __name__ == "__main__":
    main()
