"""Separate reference-coast collision faces without changing the surveyed landform."""

from collections import Counter
from math import sin


SURFACES = {
    "PirateBeach": ("WetSand", "DrySand", "Grass"),
    "VolcanoLand": ("Ash", "Stone"),
    "PostApocalypticDesert": ("DrySand", "Stone"),
}
# The reference coastline is generated against Z=178 cm. Saltwater darkens the
# first 115 cm of elevation, reaching the firm-sand boundary halfway through.
COAST_DATUM = 178.0
WET_FADE_HEIGHT = 115.0
FIRM_SAND_HEIGHT = COAST_DATUM + WET_FADE_HEIGHT * 0.5
BLEND_UV_SCALE = 16000.0
ASH_HEIGHT = 3000.0
FOREST_HALF_WIDTH = 1080.0
FOREST_MARGIN = 350.0


def volcanic_approach(capture):
    """Fit a 2.8 m gravel approach along the surveyed temple plateau."""
    temple = next(marker for marker in capture["markers"] if marker["label"] == "Roman Volcanic Temple")
    return {"start_x": temple["x"] + 2800.0, "end_x": temple["x"] + 5050.0,
            "center_y": temple["y"], "half_width": 140.0, "survey_z": temple["z"]}


def partition(data, island, blend_low, blend_high, gravel=None, source_surfaces=False):
    """Return buffers with stable shared edges and one surface ID per triangle.

    Evaluate the live material's height-breakup expression at each source vertex.
    On each face the resulting mask is linear, so both adjacent faces use the
    same interpolation on their common edge.
    """
    positions = [tuple(vertex) for vertex in data["vertices"]]
    normals = [tuple(normal) for normal in data["normals"]]
    uvs = [tuple(uv) for uv in data["uv"]]
    midpoint = (blend_low + blend_high) * 0.5
    fields = {
        "detail": [z + sin(x / 167.0) * sin(y / 213.0) * 55.0 - midpoint
                   for x, y, z in positions],
    }
    shore = island == "PirateBeach"
    if shore:
        fields["wetness"] = [z - FIRM_SAND_HEIGHT for _, _, z in positions]
    surfaces = SURFACES[island]
    area_fields = []
    if gravel:
        start, end, center, width = (gravel[name] for name in ("start_x", "end_x", "center_y", "half_width"))

        def area(surface, first, last, half_width):
            mask = 1 << len(area_fields)
            boundaries = {"start": [x - first for x, _, _ in positions],
                          "end": [last - x for x, _, _ in positions],
                          "left": [y - center + half_width for _, y, _ in positions],
                          "right": [center + half_width - y for _, y, _ in positions]}
            for side, values in boundaries.items():
                key = f"{surface}_{side}"
                fields[key] = values
                area_fields.append((key, mask, surface))

        area("Gravel", start, end, width)
        surfaces = (*surfaces, "Gravel")
        if source_surfaces:
            area("BurntSoil", start - FOREST_MARGIN, end + FOREST_MARGIN, FOREST_HALF_WIDTH)
            fields["ash"] = [value + midpoint - ASH_HEIGHT for value in fields["detail"]]
            surfaces = (*surfaces, "VolcanicSand", "BurntSoil")
    all_areas = sum({mask for _, mask, _ in area_fields})
    priorities = list(dict.fromkeys((mask, surfaces.index(surface)) for _, mask, surface in area_fields))
    intersections = {}

    def cross(a, b, name):
        distances = fields[name]
        a, b = sorted((a, b))
        if distances[a] == 0:
            return a
        if distances[b] == 0:
            return b
        key = (a, b, name)
        if key not in intersections:
            fraction = distances[a] / (distances[a] - distances[b])
            intersections[key] = len(positions)
            for values in (positions, normals, uvs):
                values.append(tuple(start + (end - start) * fraction
                                    for start, end in zip(values[a], values[b])))
            for field, values in fields.items():
                values.append(0.0 if field == name else values[a] + (values[b] - values[a]) * fraction)
        return intersections[key]

    def clip(polygon, field, positive):
        if not polygon:
            return []
        distances = fields[field]
        result = []
        previous = polygon[-1]
        for index in polygon:
            previous_inside = distances[previous] >= 0 if positive else distances[previous] <= 0
            inside = distances[index] >= 0 if positive else distances[index] <= 0
            if inside != previous_inside:
                cut = cross(previous, index, field)
                if not result or result[-1] != cut:
                    result.append(cut)
            if inside and (not result or result[-1] != index):
                result.append(index)
            previous = index
        if len(result) > 1 and result[0] == result[-1]:
            result.pop()
        return result

    faces, slots = [], []

    def triangulate(polygon, slot):
        for index in range(1, len(polygon) - 1):
            a, b, c = polygon[0], polygon[index], polygon[index + 1]
            p, q, r = positions[a], positions[b], positions[c]
            area = (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
            if abs(area) > 1e-6:
                faces.append((a, b, c))
                slots.append(slot)

    def triangulate_ground(polygon, slot):
        if not area_fields:
            triangulate(polygon, slot)
            return
        # Carry each cut across neighboring source faces, including the parts outside
        # the route. Shared edges keep exactly the same vertices across a junction.
        pieces = [(polygon, all_areas)]
        for field, mask, _ in area_fields:
            revised = []
            distances = fields[field]
            for part, inside in pieces:
                if not part:
                    continue
                minimum = min(distances[index] for index in part)
                maximum = max(distances[index] for index in part)
                if minimum >= 0:
                    revised.append((part, inside))
                elif maximum <= 0:
                    revised.append((part, inside & ~mask))
                else:
                    revised.append((clip(part, field, True), inside))
                    revised.append((clip(part, field, False), inside & ~mask))
            pieces = revised
        for part, inside in pieces:
            area_slot = next((value for mask, value in priorities if inside & mask), slot)
            triangulate(part, area_slot)

    for triangle in data["triangles"]:
        low = clip(triangle, "detail", False)
        high = clip(triangle, "detail", True)
        if shore:
            triangulate(clip(low, "wetness", False), 0)
            triangulate(clip(low, "wetness", True), 1)
        elif "ash" in fields:
            triangulate_ground(clip(low, "ash", False), 0)
            triangulate_ground(clip(low, "ash", True), surfaces.index("VolcanicSand"))
        else:
            triangulate_ground(low, 0)
        triangulate_ground(high, len(SURFACES[island]) - 1)

    return {"vertices": positions, "normals": normals, "uv": uvs,
            "surface_uv": [((value + midpoint) / BLEND_UV_SCALE, 0.0) for value in fields["detail"]],
            "route_uv": [((x - start) / (end - start), (y - center) / width) for x, y, _ in positions] if gravel else None,
            "triangles": faces, "slots": slots, "surfaces": surfaces,
            "counts": dict(Counter(surfaces[slot] for slot in slots))}
