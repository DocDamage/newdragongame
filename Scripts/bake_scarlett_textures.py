"""Bake in-game Scarlett's material looks into plain PBR textures for the FBX export.
Reads Saved/Export/Scarlett/parts/{materials.json,textures/*.tga}; writes Saved/Export/Scarlett/textures/<material>_{BaseColor,Normal,ORM}.png
and textures.json (material -> files, alpha mode). XANDRA cloth = grayscale DIFF tinted by RGBA mask channels (ClothColour A-D);
UE normal maps are DirectX (green flipped for Blender/OpenGL); UDIM pairs (1001/1002) become a 2:1 atlas (u halved in Blender)."""
import json, os, sys
import numpy as np
from PIL import Image
ROOT = sys.argv[1]
SRC = os.path.join(ROOT, "parts", "textures"); DST = os.path.join(ROOT, "textures"); os.makedirs(DST, exist_ok=True)
M = json.load(open(os.path.join(ROOT, "parts", "materials.json")))


def load(name, mode="RGBA"):
    p = os.path.join(SRC, name + ".tga")
    if os.path.exists(p):
        return np.asarray(Image.open(p).convert(mode)).astype(np.float32) / 255.0, False
    a, b = os.path.join(SRC, name + ".1001.tga"), os.path.join(SRC, name + ".1002.tga")
    if os.path.exists(a):
        ia = Image.open(a).convert(mode); ib = Image.open(b).convert(mode).resize(ia.size) if os.path.exists(b) else Image.new(mode, ia.size)
        s = Image.new(mode, (ia.size[0] * 2, ia.size[1])); s.paste(ia, (0, 0)); s.paste(ib, (ia.size[0], 0))
        return np.asarray(s).astype(np.float32) / 255.0, True
    return None, False


to_lin = lambda c: np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
to_srgb = lambda c: np.where(c <= 0.0031308, c * 12.92, 1.055 * np.power(np.clip(c, 0, 1), 1 / 2.4) - 0.055)


def save(arr, name):
    Image.fromarray((np.clip(arr, 0, 1) * 255 + 0.5).astype(np.uint8)).save(os.path.join(DST, name))
    return name


def normal(name, out):
    n, udim = load(name, "RGB")
    if n is None:
        return None, False
    n = n.copy(); n[..., 1] = 1.0 - n[..., 1]
    return save(n, out), udim


out = {}
for mesh, mats in M["meshes"].items():
    for m in mats:
        if not m or m["material"] in out:
            continue
        key = m["material"]; t = {k: v[0] for k, v in m["tex"].items()}; v = m["vec"]; base = m["base"]
        r = {"alpha": "OPAQUE", "udim": False}
        if base.startswith("M_Clothing"):
            d, _ = load(t["T_Cloth_DIFF"], "RGB"); mk, _ = load(t["T_Cloth_MASK"], "RGBA")
            if mk.shape[:2] != d.shape[:2]:
                mk = np.asarray(Image.fromarray((mk * 255).astype(np.uint8)).resize(d.shape[1::-1])).astype(np.float32) / 255
            cols = [np.array(v.get(k, [1, 1, 1, 1])[:3]) for k in ("ClothColourA", "ClothColourB", "ClothColourC", "ClothColourD")]
            w = mk[..., :3]; rest = np.clip(1 - w.sum(-1, keepdims=True), 0, 1)     # alpha of the mask isn't a 4th channel in these
            tint = w[..., 0:1] * cols[0] + w[..., 1:2] * cols[1] + w[..., 2:3] * cols[2] + rest * 1.0
            r["BaseColor"] = save(to_srgb(to_lin(d) * tint), key + "_BaseColor.png")
            r["Normal"], _ = normal(t["T_Cloth_NRM"], key + "_Normal.png")
            o, _ = load(t["T_Cloth_ORM"], "RGB"); r["ORM"] = save(o, key + "_ORM.png")
        elif base in ("M_Skin", "M_Skin_Body"):
            d, udim = load(t.get("T_Skin_DIFF"), "RGB"); r["udim"] = udim
            r["BaseColor"] = save(d, key + "_BaseColor.png")
            r["Normal"], _ = normal(t["T_Skin_NRM"], key + "_Normal.png")
            o, _ = load(t["T_Skin_ORM"], "RGB")
            if o is not None:
                if udim and o.shape[1] * 2 == d.shape[1] // 1 and False:
                    pass
                r["ORM"] = save(o, key + "_ORM.png")
        elif base == "M_X3D_Hair_V2":
            d, _ = load(t["Diffuse"], "L"); a, _ = load(t["Alpha"], "L")
            c = np.array(v["HairBaseColour"][:3]); hl = np.array(v["HairHighlightColour"][:3])
            col = to_lin(d)[..., None] * c * 2.2 + (d[..., None] ** 6) * hl * 0.15
            rgba = np.dstack([to_srgb(col), a]); r["BaseColor"] = save(rgba, key + "_BaseColor.png"); r["alpha"] = "CLIP"
        elif base == "M_Hair_Simple":
            a, _ = load(t["Opacity"], "L"); rgba = np.dstack([np.full(a.shape + (3,), 0.02), a])
            r["BaseColor"] = save(rgba, key + "_BaseColor.png"); r["alpha"] = "BLEND"
        elif base == "M_Eyes":
            # UE's eye shader puts the iris in a disc of radius "Iris UV Radius" round the UV centre, tinted by EyeColour,
            # with a dark limbus ring: bake that onto the sclera
            sc_ = m["scal"]; sclera, _ = load(t["ScleraColor"], "RGB"); iris, _ = load(t["IrisColor"], "RGB")
            H, W = sclera.shape[:2]; R = sc_.get("Iris UV Radius", 0.15)
            yy, xx = np.mgrid[0:H, 0:W]; u = (xx + 0.5) / W - 0.5; v = (yy + 0.5) / H - 0.5; rr = np.sqrt(u * u + v * v) / R
            iu = np.clip(((u / R) * 0.5 + 0.5) * iris.shape[1], 0, iris.shape[1] - 1).astype(int)
            iv = np.clip(((v / R) * 0.5 + 0.5) * iris.shape[0], 0, iris.shape[0] - 1).astype(int)
            ic = to_lin(iris[iv, iu]) * np.array(v_.get("EyeColour", [0.4, 0.55, 0.65])[:3]) * 2.2 if (v_ := m["vec"]) else to_lin(iris[iv, iu])
            ic = ic * sc_.get("IrisBRightness", 1.0)
            limbus = np.clip((rr - 0.82) / 0.18, 0, 1)[..., None] ** sc_.get("LimbusPow", 3.0) * 0.0 + np.clip(1 - np.abs(rr - 0.97) / 0.08, 0, 1)[..., None]
            ic = ic * (1 - 0.65 * limbus)
            sl = to_lin(sclera) * sc_.get("ScleraBrightness", 1.0)
            a = np.clip((1.0 - rr) / 0.03, 0, 1)[..., None]
            r["BaseColor"] = save(to_srgb(sl * (1 - a) + ic * a), key + "_BaseColor.png")
            r["Normal"], _ = normal(t["NormalMap"], key + "_Normal.png")
        elif base == "M_Mouth":
            d, _ = load(t["Teeth_DIFF"], "RGB"); r["BaseColor"] = save(d, key + "_BaseColor.png")
        elif base == "M_Fluid":
            r["alpha"] = "HIDE"
        elif "Cape" in key or base == "M_SB_Character_Masked":
            c = np.array(v.get("Tint", [1, 1, 1, 1])[:3])
            r["color"] = [float(x) for x in to_srgb(c)]
        out[key] = r
json.dump(out, open(os.path.join(DST, "textures.json"), "w"), indent=1)
print(json.dumps(out, indent=1))
