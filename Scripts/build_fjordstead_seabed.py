"""Build a candidate seabed from the exact clipped Northeast Reach shoreline.

Inputs are the reference coast mesh, the source survey and the live Fjordstead
water and footing report. The exported buffers use the reference coast format,
relative to the candidate pier root in translation only.
"""

import argparse
from collections import Counter
import hashlib
import json
import math
from pathlib import Path


CANDIDATE = "least_horizontal_move"
HALF_WIDTH_CM = 1900
# Cross-shore distance and drop, in cm, from the installed dry contour.
DEPTH_PROFILE = ((0, 0), (100, 34), (220, 116), (450, 217), (900, 386),
                 (1500, 560), (2400, 780), (4200, 1250), (7000, 2230))
PILE_EMBED_CM = 25
MINIMUM_SWIM_DEPTH_CM = 110


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def lerp(a, b, t):
    return a + (b - a) * t


def det(ax, ay, bx, by):
    return ax * by - ay * bx


def boundary_edges(triangles):
    counts = Counter(tuple(sorted((tri[i - 1], tri[i]))) for tri in triangles for i in range(3))
    return (edge for edge, count in counts.items() if count == 1)


def triangle_height(vertices, triangles, x, y):
    heights = []
    for i, j, k in triangles:
        ax, ay, az = vertices[i]
        bx, by, bz = vertices[j]
        cx, cy, cz = vertices[k]
        area = det(bx - ax, by - ay, cx - ax, cy - ay)
        if abs(area) < 1e-9:
            continue
        s = det(x - ax, y - ay, cx - ax, cy - ay) / area
        t = det(bx - ax, by - ay, x - ax, y - ay) / area
        if s >= -1e-8 and t >= -1e-8 and s + t <= 1 + 1e-8:
            heights.append(az + s * (bz - az) + t * (cz - az))
    if not heights:
        return None
    if max(heights) - min(heights) > 0.01:
        raise ValueError(f"Multiple surface heights at {x:.2f}, {y:.2f}")
    return heights[0]


def clipped_contour(vertices, triangles, surface, half_width=HALF_WIDTH_CM, split_y=()):
    edges = []
    for i, j in boundary_edges(triangles):
        a, b = sorted((vertices[i], vertices[j]), key=lambda point: point[1])
        if b[1] < -half_width or a[1] > half_width:
            continue
        # Only the near shoreline ahead of the original root qualifies.
        if min(a[0], b[0]) < -3000 or max(a[0], b[0]) > 0:
            continue
        if abs(a[2] - surface) > 25 or abs(b[2] - surface) > 25:
            continue
        if b[1] - a[1] < 1e-6:
            raise ValueError("The candidate shoreline doubles back across a cross-section")
        edges.append((a, b))
    knots = {-half_width, half_width, *split_y}
    knots.update(y for edge in edges for _, y, _ in edge if -half_width < y < half_width)

    def section(y):
        hits = []
        for a, b in edges:
            if a[1] <= y <= b[1]:
                alpha = (y - a[1]) / (b[1] - a[1])
                hits.append((lerp(a[0], b[0], alpha), lerp(a[2], b[2], alpha)))
        if not hits or any(math.dist(hits[0], hit) > 0.01 for hit in hits[1:]):
            raise ValueError(f"The candidate needs one continuous shoreline crossing at Y {y:.2f}")
        return hits[0]

    sorted_knots = sorted(knots)
    for a, b in zip(sorted_knots, sorted_knots[1:]):
        section((a + b) * 0.5)
    return [(x, y, z) for y in sorted_knots for x, z in [section(y)]]


def mesh_rows(contour):
    local = [(x - distance, y, z - drop)
             for x, y, z in contour for distance, drop in DEPTH_PROFILE]
    width = len(DEPTH_PROFILE)
    faces = []
    for row in range(len(contour) - 1):
        for column in range(width - 1):
            first = row * width + column
            faces.extend(((first, first + 1, first + width),
                          (first + 1, first + 1 + width, first + width)))
    return local, faces


def atlas_mapper(land, land_uv):
    # The two atlas axes have fixed world-space scale; infer from the installed inputs.
    origin = land[0]
    minimum_x = min(range(len(land)), key=lambda index: land[index][0])
    maximum_y = max(range(len(land)), key=lambda index: land[index][1])
    u_scale = (land_uv[maximum_y][0] - land_uv[0][0]) / (land[maximum_y][1] - origin[1])
    v_scale = (land_uv[minimum_x][1] - land_uv[0][1]) / (land[minimum_x][0] - origin[0])
    def uv(world_x, world_y):
        return [land_uv[0][0] + (world_y - origin[1]) * u_scale,
                land_uv[0][1] + (world_x - origin[0]) * v_scale]
    return uv


def build(terrain, observation):
    land = terrain["vertices"]
    observed = observation["candidates"][CANDIDATE]
    root_x, root_y, root_z = observed["proposed_root_cm"]
    yaw = math.radians(observed["source_yaw_deg"])
    co, si = math.cos(yaw), math.sin(yaw)
    surface = observation["coverage_pilot_volume"]["surface_candidate_cm"]

    def to_local(x, y):
        dx, dy = x - root_x, y - root_y
        return co * dx + si * dy, co * dy - si * dx

    def to_mesh(x, y, z):
        return co * x - si * y, si * x + co * y, z - root_z

    local_land = [(*to_local(x, y), z) for x, y, z in land]
    contour = clipped_contour(local_land, terrain["triangles"], surface)
    local_bed, faces = mesh_rows(contour)
    # Geometry Script uses the same winding order as the dry coast import.
    normals = [[0.0, 0.0, 0.0] for _ in local_bed]
    for i, j, k in faces:
        a, b, c = [local_bed[index] for index in (i, j, k)]
        ux, uy, uz = (b[axis] - a[axis] for axis in range(3))
        vx, vy, vz = (c[axis] - a[axis] for axis in range(3))
        n = (det(uy, uz, vy, vz), det(uz, ux, vz, vx), det(ux, uy, vx, vy))
        if n[2] >= -1e-6:
            raise ValueError("A candidate seabed triangle has degenerate or inverted winding")
        for index in (i, j, k):
            for axis in range(3):
                normals[index][axis] -= n[axis]
        center_x, center_y = ((a[axis] + b[axis] + c[axis]) / 3 for axis in range(2))
        if triangle_height(local_land, terrain["triangles"], center_x, center_y) is not None:
            raise ValueError("Candidate seabed overlaps the installed dry terrain")

    def height(x, y):
        return triangle_height(local_bed, faces, *to_local(x, y))

    piles = []
    for pile in observed["piles"]:
        points = [sample["xy_cm"] for sample in pile["foot_samples"]]
        heights = [height(*p) for p in points]
        if heights == [None] * len(points) and pile["all_five_floor_samples_reach_modeled_pile"]:
            piles.append({"actor": pile["source_pile"], "support": "installed dry terrain"})
        elif all(z is not None for z in heights) and not pile["all_five_floor_samples_reach_modeled_pile"]:
            piles.append({"actor": pile["source_pile"], "support": "candidate seabed",
                          "surface_z_cm": heights, "pile_bottom_target_z_cm": min(heights) - PILE_EMBED_CM})
        else:
            raise ValueError(f"Pile footprint crosses inconsistent shoreline support: {pile['source_pile']}")

    swim = []
    for sample in observed["actual_water_points"]:
        floor = height(*sample["xy_cm"])
        if not sample["native_swim"] or floor is None or surface - floor < MINIMUM_SWIM_DEPTH_CM:
            raise ValueError("Candidate seabed removes verified offshore swim clearance")
        swim.append({"point_xy_cm": sample["xy_cm"], "candidate_bed_z_cm": floor, "depth_cm": surface - floor})

    # Check the welded contour against the exact source triangles across all seam spans.
    seam_error = 0.0
    for left, right in zip(contour, contour[1:]):
        for t in (0.0, 0.25, 0.5, 0.75, 1.0):
            x, y, z = [lerp(a, b, t) for a, b in zip(left, right)]
            dry_z = triangle_height(local_land, terrain["triangles"], x, y)
            wet_z = triangle_height(local_bed, faces, x, y)
            if dry_z is None or wet_z is None:
                raise ValueError("A candidate seabed seam sample is missing one surface")
            seam_error = max(seam_error, abs(dry_z - z), abs(wet_z - z))
    if seam_error > 0.01:
        raise ValueError(f"Seabed seam error is {seam_error:.3f} cm")

    positions = [to_mesh(*point) for point in local_bed]
    unit_normals = []
    for x, y, z in normals:
        nx, ny, nz = co * x - si * y, si * x + co * y, z
        length = math.sqrt(nx * nx + ny * ny + nz * nz)
        unit_normals.append([nx / length, ny / length, nz / length])
    uv = atlas_mapper(land, terrain["uv"])
    buffers = {
        "vertices": positions, "triangles": faces, "normals": unit_normals,
        "uv": [uv(root_x + x, root_y + y) for x, y, _ in positions],
    }
    report = {
        "candidate": CANDIDATE, "mesh_origin_cm": [root_x, root_y, root_z],
        "design_pier_yaw_deg": observed["source_yaw_deg"], "measured_surface_cm": surface,
        "vertices": len(positions), "triangles": len(faces), "contour_sections": len(contour),
        "maximum_seam_error_cm": seam_error, "pile_support": piles, "swim_clearance": swim,
    }
    return buffers, report


def build_visual_shoulders(terrain, bed, evidence):
    """Extend the visible seabed sideways while retaining its original collision mesh."""
    origin_x, origin_y, origin_z = evidence["mesh_origin_cm"]
    yaw = math.radians(evidence["design_pier_yaw_deg"])
    co, si = math.cos(yaw), math.sin(yaw)
    width = len(DEPTH_PROFILE)
    outer = 5200
    local_land = [(co * (x - origin_x) + si * (y - origin_y),
                   co * (y - origin_y) - si * (x - origin_x), z)
                  for x, y, z in terrain["vertices"]]
    terrain_faces = terrain["triangles"]
    contour = clipped_contour(local_land, terrain_faces, evidence["measured_surface_cm"],
                              outer, (-HALF_WIDTH_CM, HALF_WIDTH_CM))
    uv = atlas_mapper(terrain["vertices"], terrain["uv"])
    buffers = {key: [] for key in ("vertices", "normals", "uv", "triangles")}

    for sign, original_start in ((-1, 0), (1, len(bed["vertices"]) - width)):
        strip = [point for point in contour if sign * point[1] >= HALF_WIDTH_CM]
        local, faces = mesh_rows(strip)
        seam_start = (len(strip) - 1) * width if sign < 0 else 0
        positions = []
        for i, (x, y, z) in enumerate(local):
            lateral = (abs(y) - HALF_WIDTH_CM) / (outer - HALF_WIDTH_CM)
            lateral = lateral * lateral * (3 - 2 * lateral)
            distance = DEPTH_PROFILE[i % width][0]
            # Hold the surveyed shoreline elevation and gradually deepen the seaward side.
            reach = min(distance / 450, 1)
            positions.append((co * x - si * y, si * x + co * y, z - origin_z - 2400 * lateral * reach))
        normals = [[0., 0., 0.] for _ in positions]
        for face in faces:
            a, b, c = (positions[i] for i in face)
            u, v = [[point[k] - a[k] for k in range(3)] for point in (b, c)]
            normal = (-det(u[1], u[2], v[1], v[2]), -det(u[2], u[0], v[2], v[0]), -det(u[0], u[1], v[0], v[1]))
            assert normal[2] > 0, face
            for i in face:
                for axis in range(3):
                    normals[i][axis] += normal[axis]
            x, y = [sum(local[i][axis] for i in face) / 3 for axis in range(2)]
            assert triangle_height(local_land, terrain_faces, x, y) is None, "A visual shoulder overlaps dry terrain"

        normals = [[axis / math.hypot(*row) for axis in row] for row in normals]
        coords = [uv(origin_x + x, origin_y + y) for x, y, _ in positions]
        for offset in range(width):
            i, old = seam_start + offset, original_start + offset
            assert math.dist(positions[i], bed["vertices"][old]) < .01, "Visual shoulder breaks the installed bed edge"
            positions[i] = bed["vertices"][old]
            normals[i] = bed["normals"][old]
            coords[i] = bed["uv"][old]
        first = len(buffers["vertices"])
        buffers["vertices"].extend(positions)
        buffers["normals"].extend(normals)
        buffers["uv"].extend(coords)
        buffers["triangles"].extend(tuple(first + i for i in face) for face in faces)
    return buffers


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("terrain", type=Path)
    parser.add_argument("source_survey", type=Path)
    parser.add_argument("observation", type=Path)
    parser.add_argument("output", type=Path, help="Directory for the candidate mesh and its report")
    parser.add_argument("--installed-bed", type=Path,
                        help="Also generate noncolliding side geometry for the installed seabed package")
    args = parser.parse_args()
    observation = read(args.observation)
    if not observation["passed"] or not observation["assembly_preserved"]:
        parser.error("A successful intact-assembly ocean coverage replay is required")
    terrain_sha = digest(args.terrain)
    survey_sha = digest(args.source_survey)
    if (survey_sha != observation["source_sha256"]
            or terrain_sha != read(args.source_survey)["reference_triangles_sha256"]):
        parser.error("The reference triangulation does not match the replay")
    terrain = read(args.terrain)
    buffers, report = build(terrain, observation)
    report["terrain_sha256"] = terrain_sha
    report["survey_sha256"] = survey_sha
    report["observation_sha256"] = digest(args.observation)
    args.output.mkdir(parents=True, exist_ok=True)
    mesh = args.output / "FjordsteadNearshoreBed.json"
    mesh.write_text(json.dumps(buffers, indent=2) + "\n", encoding="utf-8")
    report["mesh_sha256"] = digest(mesh)
    if args.installed_bed:
        shoulders = build_visual_shoulders(terrain, buffers, report)
        shoulders.update(origin_cm=report["mesh_origin_cm"], installed_bed_sha256=digest(args.installed_bed).upper())
        output = args.output / "FjordsteadSeabedShoulders.json"
        output.write_text(json.dumps(shoulders), encoding="utf-8")
        report["visual_shoulders_sha256"] = digest(output)
    (args.output / "seabed_fit.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"{report['vertices']} vertices, {report['triangles']} triangles, {report['maximum_seam_error_cm']:.5f} cm seam error")


if __name__ == "__main__":
    main()
