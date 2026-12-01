"""Stitch Saved/WorldMap/tiles into Saved/WorldMap/T_SB_WorldMap.png (system Python + Pillow).

Also writes preview.jpg (2048 px) and preview_grid.jpg (tile grid and missing-region tiles outlined).
"""
import json
from pathlib import Path
import sys

import numpy as np
from PIL import Image, ImageDraw


def read_hdr(path):
    """Radiance RGBE (what Unreal exports for float render targets) -> float32 array (H, W, 3)."""
    data = path.read_bytes()
    end = data.index(b"\n\n") + 2
    line_end = data.index(b"\n", end)
    parts = data[end:line_end].split()
    height, width = int(parts[1]), int(parts[3])
    pos = line_end + 1
    rgbe = np.zeros((height, width, 4), np.uint8)
    for y in range(height):
        if data[pos] == 2 and data[pos + 1] == 2:  # new-style run-length scanline
            pos += 4
            for channel in range(4):
                x = 0
                while x < width:
                    count = data[pos]; pos += 1
                    if count > 128:
                        count -= 128
                        rgbe[y, x:x + count, channel] = data[pos]; pos += 1
                    else:
                        rgbe[y, x:x + count, channel] = np.frombuffer(data, np.uint8, count, pos); pos += count
                    x += count
        else:
            rgbe[y] = np.frombuffer(data, np.uint8, width * 4, pos).reshape(width, 4); pos += width * 4
    exponent = rgbe[..., 3].astype(np.int32)
    scale = np.where(exponent > 0, np.ldexp(1.0, exponent - 136), 0.0)
    return rgbe[..., :3].astype(np.float32) * scale[..., None]

Image.MAX_IMAGE_PIXELS = None
root = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parents[1] / "Saved" / "WorldMap"
info = json.loads((root / "capture.json").read_text(encoding="utf-8"))
tiles, px = info["tiles_per_side"], info["tile_px"]
ocean = (121, 196, 194) if info.get("atlas") else (9, 26, 41)
canvas = Image.new("RGB", (tiles * px, tiles * px), ocean)
from PIL import ImageChops, ImageFilter
present = []
for path in sorted((root / "tiles").glob("base_*.png")):
    row, col = (int(v) for v in path.stem.split("_")[1:])
    present.append((row, col))
    canvas.paste(Image.open(path).convert("RGB"), (col * px, row * px))
# The beach's water zone renders its water paler than the open ocean; give all open water one colour
# (the far north-west corner's) so the zone's rectangle doesn't show.
base = np.asarray(canvas).astype(np.int16)
r, g, b = base[..., 0], base[..., 1], base[..., 2]
water = (g > r + 15) & (b > r + 5)
sea = np.median(base[:px // 2, :px // 2].reshape(-1, 3), axis=0).astype(np.uint8)
base = base.astype(np.uint8)
base[water] = sea
canvas = Image.fromarray(base)
print(f"open water set to {sea.tolist()} on {water.mean() * 100:.0f}% of the map")
# Region layers over the base, in capture order; each cut out to its land above sea level.
for layer in sorted(info.get("layers", []), key=lambda l: l["index"]):
    if layer["name"] == "PirateBeach":
        # Standing on the beach no other region is loaded: the player sees the island in open sea. The beach's
        # sea owns a disc around it (then the beach layer goes on top), feathered so neighbouring backdrop
        # mountains fade in beyond.
        world_min, world_max = info["world_min"], info["world_max"]
        scale = canvas.size[0] / (world_max[1] - world_min[1])
        cx, cy = (0 - world_min[1]) * scale, (world_max[0] - 0) * scale
        inner, outer = 38000 * scale, 46000 * scale
        box = (int(cx - outer), int(cy - outer), int(cx + outer), int(cy + outer))
        yy, xx = np.mgrid[box[1]:box[3], box[0]:box[2]]
        distance = np.hypot(xx - cx, yy - cy)
        disc = Image.fromarray((np.clip((outer - distance) / (outer - inner), 0, 1) * 255).astype(np.uint8))
        canvas.paste(Image.new("RGB", (box[2] - box[0], box[3] - box[1]), tuple(int(v) for v in sea)), box[:2], disc)
    frames = sorted((root / "tiles").glob(f"layer_{layer['index']}_{layer['name']}_*.png"))
    if info.get("atlas") and len(frames) != 1:
        raise RuntimeError(f"Missing atlas frame for {layer['name']}")
    for color in frames:
        row, col = (int(v) for v in color.stem.split("_")[-2:])
        # Keep ground above sea level, measured by the layer's depth pass from depth_height up.
        image = Image.open(color).convert("RGB")
        depth_path = color.with_name(color.name.replace("layer_", "depth_", 1)).with_suffix(".hdr")
        if not depth_path.exists():
            if info.get("atlas"):
                raise RuntimeError(f"Missing depth for {color.name}")
            continue
        depth = read_hdr(depth_path)[..., 0]
        land = depth < info["depth_height"] - info["sea_level"] - 15
        if info.get("atlas"):
            print(f"{layer['name']}: {int(land.sum())} land pixels")
        mask = Image.fromarray((land * 255).astype(np.uint8))
        if mask.size != image.size:
            mask = mask.resize(image.size, Image.NEAREST)
        mask = mask.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.MinFilter(3)).filter(ImageFilter.GaussianBlur(1))
        canvas.paste(image, (col * px, row * px), mask)
missing_regions = {}
canvas.save(root / "T_SB_WorldMap.png", optimize=False, compress_level=3)
preview = canvas.resize((2048, 2048), Image.LANCZOS)
preview.save(root / "preview.jpg", quality=90)
draw = ImageDraw.Draw(preview)
step = 2048 / tiles
for row, col in present:
    box = (col * step, row * step, (col + 1) * step, (row + 1) * step)
    draw.rectangle(box, outline=(255, 0, 0) if missing_regions.get((row, col)) else (255, 255, 255), width=1)
preview.save(root / "preview_grid.jpg", quality=90)
if info.get("atlas"):
    print(f"stitched {len(info['layers'])} aligned region frames")
else:
    print(f"stitched {len(present)}/{tiles * tiles} tiles, missing regions in "
          f"{[(r, c, m) for (r, c), m in missing_regions.items() if m]}")
    if len(present) < tiles * tiles:
        sys.exit(f"{tiles * tiles - len(present)} tiles not rendered")
