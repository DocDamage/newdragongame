"""Trace a north-up PNG and bake dry terrain, collision vertices and matching map coordinates."""

import argparse
import json
from pathlib import Path
import struct

import cv2
import numpy as np
from scipy.ndimage import distance_transform_edt, gaussian_filter, map_coordinates, percentile_filter
from PIL import Image


SPAN = 1271896.82
SIZE = 3072
BEACH = (1427, 1572)
SEA = 178
STEP = 3
OCEAN = (121, 195, 194)
# Each seed identifies a connected piece in the approved design. Source layers supply the elevations.
ISLANDS = (
    ('PirateBeach', 7, (1427, 1554), ((1375, 1629),), (1427, 1572), 1.0),
    ('NativeAmericanVillage', 1, (1220, 1545), (), (1191, 1602), 1.0),
    ('VolcanoLand', 3, (1862, 1119), ((1619, 754),), (1777, 1189), 1.0),
    ('PostApocalypticDesert', 2, (2274, 1685), (), (2308, 1677), 1.55),
    ('MedievalKingdom', 0, (2004, 2301), (), (1985, 2170), 1.0),
    ('NortheastReach', 6, (2582, 647), (), (2585, 657), 2.8),
    ('NorthwestIsland', 1, (824, 872), (), (827, 866), 1.13),
    ('SouthwestIsland', 1, (487, 2038), ((298, 2543), (1067, 2415), (934, 2344), (974, 2291)), (480, 2045), 1.47),
)


def read_image(path, mode):
    image = cv2.imdecode(np.fromfile(path, dtype=np.uint8), mode)
    if image is None:
        raise ValueError(f'Could not read {path}')
    return image


def source_patch(tiles, index, u, v):
    layer, = tiles.glob(f'layer_{index}_*_00_00.png')
    color = read_image(layer, cv2.IMREAD_COLOR)[..., ::-1]
    depth = read_image(layer.with_name(layer.name.replace('layer_', 'depth_')).with_suffix('.hdr'), cv2.IMREAD_UNCHANGED)
    height = 120000 - depth[..., 2]
    valid = (height > SEA) & (height < 48000)
    sx = np.clip(u, 0, SIZE - 1).astype(np.intp)
    sy = np.clip(v, 0, SIZE - 1).astype(np.intp)
    # Use the surveyed ground and suppress isolated roofs, guards and foliage in the height capture.
    nearest_valid = distance_transform_edt(~valid, return_distances=False, return_indices=True)
    mapped = nearest_valid[:, sy, sx]
    h = height[mapped[0], mapped[1]]
    rgb = color[mapped[0], mapped[1]].copy()
    h = gaussian_filter(percentile_filter(h, 28, size=5), 1.8)
    return h, rgb, valid[sy, sx]


def smoothed(value):
    t = np.clip(value, 0, 1)
    return t * t * (3 - 2 * t)


def shape_patch(tiles, index, name, anchor, scale, dry, x0, y0):
    v, u = np.indices(dry.shape, dtype=np.float32)
    u += x0
    v += y0
    sample_u = (u - anchor[0]) / scale + anchor[0]
    sample_v = (v - anchor[1]) / scale + anchor[1]
    height, color, _ = source_patch(tiles, index, sample_u, sample_v)
    if name == 'MedievalKingdom':
        # The coast's harbor sits inside the same southern silhouette as the keep.
        coast_height, coast_color, coast_valid = source_patch(tiles, 5, u, v)
        blend = smoothed((75 - np.hypot(u - 2263, v - 2210)) / 38)
        blend[coast_valid] = 1
        height += blend * (coast_height - height)
        color = np.rint(color * (1 - blend[..., None]) + coast_color * blend[..., None]).astype(np.uint8)
    inside = distance_transform_edt(dry)
    outside = distance_transform_edt(~dry)
    signed = np.where(dry, inside - .5, .5 - outside).astype(np.float32)
    # Bring the sea-facing edge down to the waterline while keeping the existing terrain relief inland.
    height = SEA + 10 + np.maximum(height - SEA - 10, 0) * smoothed(signed / 15)
    # A narrow band of sediment gives the mesh and atlas the same readable shoreline.
    beach = .28 * (1 - smoothed(signed / 4))
    color = np.rint(color * (1 - beach[..., None]) + np.array((169, 124, 78)) * beach[..., None]).astype(np.uint8)
    return signed, height, color


def mesh_patch(signed, height, x0, y0):
    rows = np.unique(np.r_[np.arange(0, signed.shape[0] - 1, STEP), signed.shape[0] - 1])
    cols = np.unique(np.r_[np.arange(0, signed.shape[1] - 1, STEP), signed.shape[1] - 1])
    row, col = np.meshgrid(rows, cols, indexing='ij')
    grid = np.column_stack((col.ravel(), row.ravel())).astype(np.float32)
    field = signed[row, col].ravel()
    ids = np.arange(len(grid), dtype=np.int32).reshape(row.shape)
    a, b, c, d = ids[:-1, :-1].ravel(), ids[:-1, 1:].ravel(), ids[1:, :-1].ravel(), ids[1:, 1:].ravel()
    triangles = np.concatenate((np.column_stack((a, c, b)), np.column_stack((b, c, d))))
    membership = field[triangles] >= 0
    interior = triangles[membership.all(axis=1)]
    boundary = triangles[membership.any(axis=1) & ~membership.all(axis=1)]
    # Clip both triangles of each coastal cell against the zero crossing of the signed contour.
    points = grid.tolist()
    edges = {}
    coastal = []
    for tri in boundary:
        poly = []
        for index, end in enumerate(tri):
            start = tri[index - 1]
            if (field[start] >= 0) != (field[end] >= 0):
                key = min(start, end), max(start, end)
                found = edges.get(key)
                if found is None:
                    t = field[start] / (field[start] - field[end])
                    found = len(points)
                    edges[key] = found
                    points.append((grid[start] + (grid[end] - grid[start]) * t).tolist())
                poly.append(found)
            if field[end] >= 0:
                poly.append(end)
        coastal.extend((poly[0], poly[k], poly[k + 1]) for k in range(1, len(poly) - 1))
    faces = np.concatenate((interior, np.asarray(coastal, dtype=np.int32).reshape(-1, 3)))
    used, faces = np.unique(faces.ravel(), return_inverse=True)
    points = np.asarray(points, dtype=np.float32)[used]
    uv = (points + np.array([x0, y0])) / SIZE
    z = map_coordinates(height, (points[:, 1], points[:, 0]), order=1)
    dz_dv, dz_du = np.gradient(height, SPAN / SIZE)
    normals = np.stack((map_coordinates(dz_dv, (points[:, 1], points[:, 0]), order=1),
                        -map_coordinates(dz_du, (points[:, 1], points[:, 0]), order=1), np.ones(len(z))), axis=-1)
    normals /= np.linalg.norm(normals, axis=-1, keepdims=True)
    vertices = np.column_stack(((BEACH[1] - uv[:, 1] * SIZE) * SPAN / SIZE,
                                (uv[:, 0] * SIZE - BEACH[0]) * SPAN / SIZE, z))
    return vertices.round(3), normals.round(5), uv.round(7), faces.reshape(-1, 3)


def build(reference, capture, output):
    output.mkdir(parents=True, exist_ok=True)
    image = read_image(reference, cv2.IMREAD_COLOR)
    assert image.shape[:2] == (SIZE, SIZE), 'The approved reference uses a 3072 px world'
    b, g, r = image.astype(np.int16).transpose(2, 0, 1)
    water = (g - r > 23) & (b - r > 22) & (g > 135)
    land = cv2.morphologyEx((~water).astype(np.uint8), cv2.MORPH_CLOSE, np.ones((3, 3), np.uint8))
    _, labels, _, _ = cv2.connectedComponentsWithStats(land, 8)
    world = np.full((SIZE, SIZE, 3), OCEAN, np.uint8)
    elevation = np.full((SIZE, SIZE), -32768, dtype='<i2')
    owners = np.zeros((SIZE, SIZE), dtype=np.uint8)
    manifest = {}
    for owner, (name, source, seed, satellites, anchor, scale) in enumerate(ISLANDS, 1):
        ids = [labels[v, u] for u, v in (seed, *satellites)]
        assert all(ids), (name, ids)
        pixels = np.isin(labels, ids)
        assert not np.any(owners[pixels]), name
        y, x = np.where(pixels)
        x0, y0 = max(0, x.min() - 6), max(0, y.min() - 6)
        x1, y1 = min(SIZE, x.max() + 7), min(SIZE, y.max() + 7)
        sel = np.s_[y0:y1, x0:x1]
        dry = pixels[sel]
        signed, height, color = shape_patch(capture / 'tiles', source, name, anchor, scale, dry, x0, y0)
        # Keep the approved detail in edited terrain areas. Replace the baked UI fragments
        # with clean terrain color so Unreal can draw its own live labels over the atlas.
        art = image[sel][..., ::-1]
        use_art = ~water[sel]
        if name == 'NortheastReach':
            use_art[:] = False
        elif name == 'MedievalKingdom':
            use_art[max(0, 2240 - y0):max(0, 2360 - y0), max(0, 2160 - x0):] = False
        color[use_art] = art[use_art]
        world[sel][dry] = color[dry]
        elevation[sel][dry] = np.rint(height[dry] / 4).astype('<i2')
        owners[sel][dry] = owner
        vertices, normals, uv, faces = mesh_patch(signed, height, x0, y0)
        manifest[name] = {'owner': owner, 'vertices': len(vertices), 'triangles': len(faces), 'land_pixels': int(len(y)),
                          'bounds_cm': [round((x.max() - x.min() + 1) * SPAN / SIZE), round((y.max() - y.min() + 1) * SPAN / SIZE)]}
        data = {'vertices': vertices.tolist(), 'normals': normals.tolist(), 'uv': uv.tolist(), 'triangles': faces.tolist()}
        (output / f'{name}.json').write_text(json.dumps(data, separators=(',', ':')), encoding='utf-8')
        print(name, manifest[name], flush=True)
    with (output / 'Shoreline.bin').open('wb') as file:
        file.write(struct.pack('<4sI', b'SBC1', SIZE))
        file.write(elevation.tobytes())
        file.write(owners.tobytes())
    Image.fromarray(world).save(output / 'T_SB_WorldMap.png')
    info = json.loads((capture / 'capture.json').read_text(encoding='utf-8'))
    info['coastline'] = manifest
    (output / 'capture.json').write_text(json.dumps(info, indent=2), encoding='utf-8')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reference', type=Path)
    parser.add_argument('capture', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    build(args.reference, args.capture, args.output)
