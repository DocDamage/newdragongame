"""Convert the user's Megascans snow/ice surfaces (8K EXR in the Fab library) to 2K game textures.

Writes SourceArt/Snow/T_SB_<Name>_BC.png (sRGB colour), _N.png (DirectX normal: Megascans ship OpenGL, so green is
flipped) and _ORD.png (R = AO, G = roughness, B = height). Run with system Python (Pillow, numpy); EXRs are decoded through Blender 4.5 (Scripts/blender_exr_to_npy.py):
    python Scripts/convert_snow_textures.py
"""
from pathlib import Path
import subprocess
import tempfile

import numpy as np
from PIL import Image

LIB = Path("F:/dev/VaultCache/FabLibrary")
OUT = Path(__file__).resolve().parents[1] / "SourceArt" / "Snow"
SIZE = 2048
SURFACES = {
    "WindsweptSnow": "Fresh_Windswept_Snow-ec86c3b5",
    "FreshSnow": "Fresh_Snow-b863b084",
    "ChunkySnow": "Chunky_Snow-12e9ad8b",
    "SnowGroundGrass": "Snow_Covered_Ground-0c8fb9d6",
    "SnowGroundPatchy": "Snow_Covered_Ground-1b647055",
    "SnowyStones": "Windswept_Snowy_Stones-3a3c3231",
    "SnowCliff": "Snow_Cliff-3e6971d7",
    "IceCliff": "Ice_Cliff-8a645df2",
    "IceWall": "Ice_Wall-3dc62a92",
    "Glacier": "Icelandic_Glacier-e2b4598e",
    "FrozenLake": "Frozen_Lake-3c70ccb9",
    "TrampledSnow": "Old_Trampled_Snow-7340b3cf",
    "DirtySnow": "Dirty_Snow-8b972763",
    "FootprintsSnow": "Footprints_on_Snow-4ec640b7",
}


def find(folder, kind):
    hits = sorted((LIB / folder).rglob(f"*_{kind}.exr"))
    return hits[0] if hits else None


BLENDER = Path("C:/Program Files/Blender Foundation/Blender 4.5/blender.exe")
CACHE = Path(tempfile.gettempdir()) / "sb_snow_npy"


def decode_all(paths):
    """EXR -> downsampled raw float .npy through Blender (ffmpeg can't read the single-channel EXRs)."""
    CACHE.mkdir(exist_ok=True)
    todo = [str(p) for p in paths if p and not (CACHE / (p.stem + ".npy")).exists()]
    for i in range(0, len(todo), 12):
        subprocess.run([str(BLENDER), "-b", "--factory-startup", "--python",
                        str(Path(__file__).with_name("blender_exr_to_npy.py")), "--", str(SIZE), str(CACHE), *todo[i:i + 12]],
                       check=True, stdout=subprocess.DEVNULL)


def srgb(x):
    x = np.clip(x, 0, 1)
    return np.where(x <= .0031308, x * 12.92, 1.055 * np.power(x, 1 / 2.4) - .055)


def load(path, srgb_out=False, gray=False):
    a = np.load(CACHE / (path.stem + ".npy"))
    a = a[..., 0] if gray else a[..., :3]
    return srgb(a) if srgb_out else np.clip(a, 0, 1)


def save(arr, path):
    Image.fromarray(np.clip(arr * 255 + .5, 0, 255).astype(np.uint8)).save(path, optimize=True)


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    decode_all([find(f, k) for f in SURFACES.values() for k in ("BaseColor", "Normal", "AO", "Roughness", "Displacement")])
    for name, folder in SURFACES.items():
        dst = OUT / f"T_SB_{name}_BC.png"
        if dst.exists() and (OUT / f"T_SB_{name}_ORD.png").exists():
            continue
        save(load(find(folder, "BaseColor"), srgb_out=True), dst)
        normal = load(find(folder, "Normal"))
        normal[..., 1] = 1.0 - normal[..., 1]
        save(normal, OUT / f"T_SB_{name}_N.png")
        ao = load(find(folder, "AO"), gray=True) if find(folder, "AO") else np.ones((SIZE, SIZE), np.float32)
        rough = load(find(folder, "Roughness"), gray=True)
        disp_path = find(folder, "Displacement")
        disp = load(disp_path, gray=True) if disp_path else np.full((SIZE, SIZE), .5, np.float32)
        lo, hi = np.percentile(disp, (1, 99))
        disp = np.clip((disp - lo) / max(hi - lo, 1e-4), 0, 1)
        save(np.dstack([ao, rough, disp]), OUT / f"T_SB_{name}_ORD.png")
        print("converted", name)


if __name__ == "__main__":
    main()
