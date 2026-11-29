"""Turn each Fab fish's textures into one standard set for M_SB_FishSkin (run with plain Python: PIL + numpy).

  python -I prepare_fab_fish_textures.py
Writes SourceArt/Fish/textures/<species>_<Channel>.png, channels BaseColor, Normal (DirectX / Unreal convention),
Rough, Metal, AO, Opacity; missing channels are left out (the material falls back to constants). Max 2048 px.
- Arapaima (Unity URP): MaskMap R = metallic, G = AO, A = smoothness (Rough = 1 - A); normal is OpenGL (flip G).
- goldfish/seahorse ship "Normal_OpenGL" (flip G); guppy ships a bump map, converted to a normal map here.
"""
import os
import numpy as np
from PIL import Image

D = "F:/dev/FabFishDownloads"
OUT = "F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/SourceArt/Fish/textures"
os.makedirs(OUT, exist_ok=True)
MAX = 2048
A = D + "/arapaima/unpacked/Assets/ArapaimaGigas/Textures/"
SETS = {
    "arapaima": {"BaseColor": A + "T_Arapaima_BaseColor.png", "NormalGL": A + "T_Arapaima_Normal.png", "UnityMask": A + "T_Arapaima_MaskMap.png"},
    "goldfish": {"BaseColor": D + "/goldfish/x_gold-fish/textures/DefaultMaterial_Base_Color.png",
                 "NormalGL": D + "/goldfish/x_gold-fish/textures/DefaultMaterial_Normal_OpenGL.png",
                 "Rough": D + "/goldfish/x_gold-fish/textures/DefaultMaterial_Roughness.png",
                 "Metal": D + "/goldfish/x_gold-fish/textures/DefaultMaterial_Metallic.png",
                 "Opacity": D + "/goldfish/x_gold-fish/textures/OPACITY_2.png"},
    "koi": {"BaseColor": D + "/koi/x_koi/textures/pez_blinn1SG_Base_Color.tga.png",
            "NormalGL": D + "/koi/x_koi/textures/pez_blinn1SG_Normal.tga.png",
            "Rough": D + "/koi/x_koi/textures/pez_blinn1SG_Roughness.tga.png",
            "Metal": D + "/koi/x_koi/textures/pez_blinn1SG_Metallic.tga.png"},
    "guppy": {"BaseColor": D + "/guppy/x_guppy/textures/guppy_F_diff.png", "Bump": D + "/guppy/x_guppy/textures/guppy_F_bump.png",
              "Spec": D + "/guppy/x_guppy/textures/guppy_F_spec.png"},
    "javabarb": {"BaseColor": D + "/javabarb/x_java_barb/textures/m_fish_BaseColor.png",
                 "NormalGL": D + "/javabarb/x_java_barb/textures/m_fish_Normal.png",
                 "Rough": D + "/javabarb/x_java_barb/textures/m_fish_Roughness.png",
                 "Metal": D + "/javabarb/x_java_barb/textures/m_fish_Metallic.png",
                 "Opacity": D + "/javabarb/x_java_barb/textures/m_fish_Alpha.png"},
    "colorful": {"BaseColor": D + "/embedded/colorful__tripo_mat_1a14fb73__Base_Color__dd396d5a-22d5-4570-8890-89e0a5e1d1cc_basecolor.png"},
    "shark": {"BaseColor": D + "/embedded/shark__Diffuse__Base_Color__Image_0.png"},
    "seahorse": {"BaseColor": D + "/seahorse/x_seahorse/textures/default_Base_Color.png",
                 "NormalGL": D + "/seahorse/x_seahorse/textures/default_Normal_OpenGL.png",
                 "Rough": D + "/seahorse/x_seahorse/textures/default_Roughness.png",
                 "Metal": D + "/seahorse/x_seahorse/textures/default_Metallic.png",
                 "AO": D + "/seahorse/x_seahorse/textures/default_Mixed_AO.png",
                 "Opacity": D + "/seahorse/x_seahorse/textures/default_Opacity.png"},
}


def load(p, mode):
    im = Image.open(p).convert(mode)
    if max(im.size) > MAX:
        s = MAX / max(im.size)
        im = im.resize((int(im.size[0] * s), int(im.size[1] * s)), Image.LANCZOS)
    return im


def save(im, sp, ch):
    im.save(os.path.join(OUT, f"{sp}_{ch}.png"))


report = {}
for sp, chans in SETS.items():
    done = []
    for ch, p in chans.items():
        if not os.path.exists(p):
            report.setdefault("missing", []).append(p)
            continue
        if ch == "NormalGL":
            a = np.asarray(load(p, "RGB")).copy()
            a[..., 1] = 255 - a[..., 1]           # OpenGL -> DirectX
            save(Image.fromarray(a), sp, "Normal"); done.append("Normal")
        elif ch == "UnityMask":
            a = np.asarray(load(p, "RGBA"))
            save(Image.fromarray(a[..., 0]), sp, "Metal")
            save(Image.fromarray(a[..., 1]), sp, "AO")
            save(Image.fromarray(255 - a[..., 3]), sp, "Rough")
            done += ["Metal", "AO", "Rough"]
        elif ch == "Bump":
            h = np.asarray(load(p, "L")).astype(np.float32) / 255.0
            gx = np.roll(h, -1, 1) - np.roll(h, 1, 1)
            gy = np.roll(h, -1, 0) - np.roll(h, 1, 0)
            k = 4.0
            n = np.dstack([-gx * k, gy * k, np.ones_like(h)])     # DirectX: green points down the image
            n /= np.linalg.norm(n, axis=2, keepdims=True)
            save(Image.fromarray(((n * 0.5 + 0.5) * 255).astype(np.uint8)), sp, "Normal"); done.append("Normal")
        elif ch == "Spec":
            s = np.asarray(load(p, "L")).astype(np.float32)
            save(Image.fromarray((255 - s * 0.7).clip(0, 255).astype(np.uint8)), sp, "Rough"); done.append("Rough")
        elif ch in ("Rough", "Metal", "AO", "Opacity"):
            save(load(p, "L"), sp, ch); done.append(ch)
        else:
            save(load(p, "RGB"), sp, ch); done.append(ch)
    report[sp] = done
print(report)
