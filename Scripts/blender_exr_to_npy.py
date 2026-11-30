"""Blender helper for convert_snow_textures.py: load EXRs, downsample, dump raw float pixels as .npy.

blender -b --factory-startup --python Scripts/blender_exr_to_npy.py -- <size> <out_dir> <exr> [<exr> ...]
Each output is <out_dir>/<exr stem>.npy, float32 (size, size, 4), top row first, raw (no colour transform).
"""
import sys
from pathlib import Path

import bpy
import numpy as np

args = sys.argv[sys.argv.index("--") + 1:]
size, out = int(args[0]), Path(args[1])
for path in args[2:]:
    dst = out / (Path(path).stem + ".npy")
    if dst.exists():
        continue
    img = bpy.data.images.load(path)
    img.colorspace_settings.name = "Non-Color"
    img.scale(size, size)
    px = np.empty(size * size * 4, np.float32)
    img.pixels.foreach_get(px)
    np.save(dst, px.reshape(size, size, 4)[::-1])
    bpy.data.images.remove(img)
    print("NPY", dst.name, flush=True)
