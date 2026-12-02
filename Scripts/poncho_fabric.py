"""Build texture maps that follow the fitted poncho's Fabric UVs."""

import math
from pathlib import Path
import struct
import zlib


def _write_rgb_png(path, size, rows):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    header = struct.pack(">IIBBBBB", size, size, 8, 2, 0, 0, 0)
    contents = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(rows, 7)) + chunk(b"IEND", b"")
    path.write_bytes(contents)


def fabric_spec(directory):
    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)
    size = 512
    weave_color = bytearray()
    weave_normals = bytearray()
    for y in range(size):
        weave_color.append(0)
        weave_normals.append(0)
        v = 1.0 - (y + .5) / size
        weft = math.tau * 48 * v
        hem_band = math.exp(-((v - .895) / .018) ** 2) + .58 * math.exp(-((v - .838) / .010) ** 2)
        for x in range(size):
            u = (x + .5) / size
            warp = math.tau * 96 * u
            over_under = math.cos(warp) * math.cos(weft)
            value = .84 + .037 * over_under + .038 * math.sin(math.tau * (21 * u + 10 * v)) - .10 * hem_band
            gray = round(255 * value ** (1 / 2.2))
            weave_color.extend((gray, gray, gray))
            nx = .19 * math.sin(warp) * math.cos(weft)
            ny = -.16 * math.cos(warp) * math.sin(weft)
            nz = math.sqrt(1.0 - nx * nx - ny * ny)
            weave_normals.extend(round((channel * .5 + .5) * 255) for channel in (nx, ny, nz))
    base = "Poncho_WovenFabric_Base.png"
    normal = "Poncho_WovenFabric_Normal.png"
    _write_rgb_png(directory / base, size, weave_color)
    _write_rgb_png(directory / normal, size, weave_normals)
    return {"color": (.205, .055, .027), "metallic": 0.0, "roughness": .91,
            "base": base, "normal": normal, "flip_green": False}
