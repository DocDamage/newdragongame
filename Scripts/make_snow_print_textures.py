"""Procedural boot print and slide groove for the snow track decals (system Python: numpy, Pillow).

SourceArt/Snow/T_SB_Footprint_M.png: R = opacity, G = depth (1 = deepest), B = rim (pushed-up snow).
SourceArt/Snow/T_SB_Footprint_N.png: DirectX normal of the depression. Same for T_SB_SnowGroove_*.
Toe at the top (V = 0), heel at the bottom; left boot (the right one is mirrored in the material).
"""
from pathlib import Path

import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parents[1] / "SourceArt" / "Snow"
rng = np.random.default_rng(7)


def blur(a, r):
    k = np.exp(-0.5 * (np.arange(-3 * r, 3 * r + 1) / r) ** 2)
    k /= k.sum()
    a = np.apply_along_axis(lambda m: np.convolve(m, k, "same"), 0, a)
    return np.apply_along_axis(lambda m: np.convolve(m, k, "same"), 1, a)


def ellipse(u, v, cu, cv, ru, rv):
    return ((u - cu) / ru) ** 2 + ((v - cv) / rv) ** 2


def normal_from(depth, strength):
    h = -depth * strength
    gy, gx = np.gradient(h)
    n = np.dstack([-gx, gy, np.ones_like(h)])  # DirectX: green flipped relative to image-down gradient
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * 0.5 + 0.5


def save(name, depth, rim, opacity, strength):
    m = np.dstack([opacity, depth, rim])
    Image.fromarray((np.clip(m, 0, 1) * 255).astype(np.uint8)).save(OUT / f"{name}_M.png")
    n = normal_from(depth - rim * 0.6, strength)
    Image.fromarray((np.clip(n, 0, 1) * 255).astype(np.uint8)).save(OUT / f"{name}_N.png")


def footprint():
    w, h = 256, 512
    v, u = np.mgrid[0:h, 0:w] / np.array([h, w])[:, None, None]
    # Sole outline from a half-width profile along the boot (toe v=.04 .. heel v=.96).
    keys_v = np.array([.04, .10, .24, .36, .52, .62, .74, .86, .96])
    keys_w = np.array([.00, .26, .40, .39, .27, .26, .30, .29, .00])
    keys_c = np.array([.55, .56, .55, .53, .49, .48, .48, .48, .48])  # left boot: big toe to the right
    half = np.interp(v, keys_v, keys_w)
    centre = np.interp(v, keys_v, keys_c)
    inside = (np.abs(u - centre) < half) & (v > .04) & (v < .96)
    sole = blur(inside.astype(float), 4)
    # Chevron tread lugs on forefoot and heel, smooth waist.
    chevron = np.sin((v + np.abs(u - centre) * .45) * 95)
    lug = (chevron > .2).astype(float) * ((v < .48) | (v > .68))
    depth = sole * (.72 + .28 * blur(lug, 1.5))
    depth *= 0.92 + 0.16 * blur(rng.random((h, w)), 3)
    rim = np.clip(blur(sole, 14) - sole * .9, 0, 1) * 2.4
    opacity = np.clip(blur(sole, 6) * 1.4 + rim, 0, 1)
    save("T_SB_Footprint", np.clip(depth, 0, 1), np.clip(rim, 0, 1), opacity, 12.0)


def groove():
    w, h = 256, 256
    v, u = np.mgrid[0:h, 0:w] / np.array([h, w])[:, None, None]
    across = np.abs(u - .5) / .36
    depth = np.clip(1 - across ** 2, 0, 1) ** .7
    depth *= 0.8 + 0.2 * blur(rng.random((h, w)), 3) * 2
    # Streaks along the slide direction.
    depth += .05 * np.sin(u * 55 + blur(rng.random((h, w)), 6) * 14) * (depth > .2)
    depth += .08 * (blur(rng.random((h, w)), 5) - .5) * 4 * (depth > .2)
    rim = np.clip(1 - np.abs(across - 1.08) / .16, 0, 1)
    opacity = np.clip(depth * 1.3 + rim, 0, 1)
    save("T_SB_SnowGroove", np.clip(depth, 0, 1), rim, opacity, 6.0)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    footprint()
    groove()
    print("written")
