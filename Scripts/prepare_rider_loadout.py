"""Fit the downloaded rider loadout meshes and create the dairy cow prop in Blender."""
import runpy
from pathlib import Path
import sys

import bpy
from mathutils import Matrix, Vector
import numpy as np

PROJECT = Path.cwd()
VAULT = Path(sys.argv[-1]) if "--" in sys.argv else PROJECT.parent.parent / "VaultCache" / "FabLibrary"
OUTPUT = PROJECT / "Saved" / "RiderLoadoutImport"
OUTPUT.mkdir(parents=True, exist_ok=True)
fit_blade = runpy.run_path(str(PROJECT / "Scripts/prepare_new_weapons.py"))["align_meshes"]

MODELS = {
    "HandCannon": ("Free_Revolver", "tesseract_revolver.glb", "gun", 0.32),
    "LeverRifle": ("45-70_Lever", "SM_45-70_01.fbx", "gun", 1.04),
    "AshenOath": ("Ashen_Oath", "Ashen Oath Greatsword.fbx", "blade", 1.39),
    "Blackthorn": ("Blackthorn", "Blackthorn Greatsword.fbx", "blade", 1.44),
    "CursedGreatsword": ("Cursed_Dark", "blade.glb", "blade", 1.43),
    "VioletShadow": ("Violet_Shadow", "SM_VioletShadowSword.fbx", "blade", 1.42),
    "Excalibur": ("Dark_Medieval_Fantasy", "excalibur_sword_3d_model.glb", "blade", 1.06),
    "CosmicSword": ("Cosmic_Galaxy", "galaxy_sword_3d_model.glb", "blade", 1.04),
    "Rosethorn": ("Rosethorn_", "rosethorn_fbx.glb", "blade", 0.99),
    "SapphireKatana": ("Sapphire_Katana", "SM_SapphireKatana.fbx", "blade", 1.02),
    "ObsidianFang": ("Obsidian_Fang", "Obsidian Fang Sword.fbx", "blade", 1.05),
    "ShatteredOath": ("Shattered_Oath", "SM_ShatteredOath.fbx", "blade", 0.98),
    "KageRyu": ("KAGE_RYU", "Kage_Ryu_FINAL.blend", "blade", 1.04),
    "KrakenShield": ("Kraken_Shield", "shield_m5.glb", "shield", 0.72),
    "KnightShield": ("Medieval_Knight_Shield", "Shield.fbx", "shield", 0.70),
    "RoyalShield": ("Stylized_Royal_Fantasy_Shield", "Shield.fbx", "shield", 0.73),
    "EclipseShield": ("Blooming_Eclipse", "weapon.fbx", "shield", 0.71),
}


def set_textures(meshes, folder, title):
    images = sorted({p for p in folder.rglob("*") if p.suffix.lower() in (".png", ".tga", ".jpg")
                     and "thumbnail" not in p.name.lower()})
    if not images:
        return
    channels = {
        "Base Color": ("basecolor", "_base.", "albedo", "_c.", "_d."),
        "Roughness": ("roughness", "_rough.", "_r."),
        "Metallic": ("metallic", "_metal.", "_m."),
        "Normal": ("normal", "_nor.", "_n."),
        "Emission Color": ("emissive", "_e."),
    }
    chosen = {socket: next((p for p in images if any(k in p.name.lower() for k in keys)), None)
              for socket, keys in channels.items()}
    if chosen["Base Color"] is None:
        return
    mat = bpy.data.materials.new(title)
    mat.use_nodes = True
    graph = mat.node_tree
    surface = graph.nodes.get("Principled BSDF")
    surface.inputs["Roughness"].default_value = 0.45
    for socket, path in chosen.items():
        if path is None:
            continue
        node = graph.nodes.new("ShaderNodeTexImage")
        node.image = bpy.data.images.load(str(path), check_existing=True)
        if max(node.image.size) > 2048:
            ratio = 2048 / max(node.image.size)
            node.image.scale(*(max(1, int(s * ratio)) for s in node.image.size))
        if socket not in ("Base Color", "Emission Color"):
            node.image.colorspace_settings.name = "Non-Color"
        if socket == "Normal":
            normal = graph.nodes.new("ShaderNodeNormalMap")
            graph.links.new(node.outputs["Color"], normal.inputs["Color"])
            graph.links.new(normal.outputs["Normal"], surface.inputs[socket])
        else:
            graph.links.new(node.outputs["Color"], surface.inputs[socket])
        if socket == "Emission Color":
            surface.inputs["Emission Strength"].default_value = 0.4
    for obj in meshes:
        obj.data.materials.clear()
        obj.data.materials.append(mat)


def transform_meshes(meshes, transform):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in meshes:
        origin = obj.matrix_world.copy()
        obj.parent = None
        obj.matrix_world = transform @ origin
        obj.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return bpy.context.object


def fit_gun_or_shield(meshes, kind, length):
    points = np.array([tuple(obj.matrix_world @ v.co) for obj in meshes for v in obj.data.vertices])
    basis = np.linalg.eigh(np.cov(points.T))[1]
    main, middle, narrow = basis[:, 2], basis[:, 1], basis[:, 0]
    if kind == "gun":
        shaft = points @ main
        height = points @ middle
        t = (shaft - shaft.min()) / np.ptp(shaft)
        if np.ptp(height[t < 0.18]) < np.ptp(height[t > 0.82]):
            main = -main
            t = 1 - t
        thin_end = height[t > 0.8].mean()
        if thin_end < np.median(height):
            middle = -middle
        side = np.cross(middle, main)
        axes = (main, side, middle)
    else:
        face = np.cross(main, middle)
        # Decorative faces are on the side with the greatest bulge from the median.
        dep = points @ face
        if (dep.max() - np.median(dep)) < (np.median(dep) - dep.min()):
            middle, face = -middle, -face
        axes = (middle, face, main)
    matrix = Matrix(tuple(Vector(axis) for axis in axes)).to_4x4()
    local = points @ np.array(axes).T
    low, high = local.min(axis=0), local.max(axis=0)
    center = (low + high) * 0.5
    if kind == "gun":
        # Keep the trigger-hand pivot behind the barrel and below its bore.
        center[0] = low[0] + (high[0] - low[0]) * (0.42 if length > .7 else 0.20)
        center[2] = low[2] + (high[2] - low[2]) * (0.53 if length > .7 else 0.40)
    axis = 0 if kind == "gun" else 2
    return transform_meshes(meshes, Matrix.Scale(length / (high[axis] - low[axis]), 4)
                            @ Matrix.Translation(-Vector(center)) @ matrix)


def dairy_cow():
    def material(name, color):
        mat = bpy.data.materials.new(name)
        mat.diffuse_color = (*color, 1)
        return mat

    tan = material("Coat", (0.41, 0.21, 0.105))
    ivory = material("CreamCoat", (0.91, 0.83, 0.63))
    dark = material("Hoof", (0.075, 0.042, 0.024))
    nose = material("Muzzle", (0.5, 0.25, 0.18))
    udder = material("Udder", (0.74, 0.43, 0.33))
    parts = []

    def oval(at, scale, mat, euler=(0, 0, 0)):
        bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=10, location=at)
        obj = bpy.context.object
        obj.scale, obj.rotation_euler = scale, euler
        obj.data.materials.append(mat)
        for face in obj.data.polygons:
            face.use_smooth = True
            if mat == tan and scale[0] > 0.5:
                if obj.data.vertices[face.vertices[0]].co.z < -0.35 or (face.index * 17 % 71 < 18):
                    face.material_index = 1
        if mat == tan and scale[0] > 0.5:
            obj.data.materials.append(ivory)
        parts.append(obj)

    oval((0, 0, 1.14), (1.02, .36, .50), tan)
    oval((-.60, 0, 1.15), (.47, .39, .44), tan)
    oval((.74, 0, 1.25), (.39, .33, .55), tan, (0, .45, 0))
    oval((1.03, 0, 1.56), (.36, .23, .30), tan, (0, -.38, 0))
    oval((1.25, 0, 1.40), (.22, .26, .155), nose)
    for y in (-.24, .24):
        oval((.93, y * 1.45, 1.67), (.19, .093, .055), tan, (0, 0, -y * 4))
        oval((1.08, y * .85, 1.60), (.039, .038, .039), dark)
        oval((.89, y * .58, 1.83), (.038, .048, .12), ivory, (y * 1.6, -.22, 0))
        oval((1.38, y * .61, 1.43), (.032, .052, .031), dark)
        for x in (-.65, .58):
            oval((x, y, .62), (.12, .115, .38), tan)
            oval((x - .045, y, .26), (.071, .08, .235), ivory)
            oval((x - .009, y, .075), (.105, .102, .075), dark)
    oval((-.43, 0, .72), (.24, .21, .155), udder)
    for x in (-.55, -.36):
        for y in (-.103, .103):
            oval((x, y, .61), (.042, .045, .091), udder)
    oval((-1.03, 0, .96), (.054, .056, .43), tan, (0, -.42, 0))
    oval((-1.18, 0, .55), (.066, .07, .13), dark)
    return transform_meshes(parts, Matrix.Identity(4))


def export(name, mesh):
    mesh.name = mesh.data.name = f"SM_{name}"
    bpy.ops.export_scene.gltf(filepath=str(OUTPUT / f"SM_{name}.glb"),
                              export_format="GLB", use_selection=True)
    print(f"RIDER LOADOUT {name}: {len(mesh.data.vertices)} vertices", flush=True)


def main():
    for name, (product, filename, kind, size) in MODELS.items():
        output = OUTPUT / f"SM_{name}.glb"
        if output.is_file():
            continue
        folder = next(path for path in VAULT.iterdir() if path.name.startswith(product))
        path = next(folder.rglob(filename))
        bpy.ops.wm.read_factory_settings(use_empty=True)
        if path.suffix == ".glb":
            bpy.ops.import_scene.gltf(filepath=str(path))
        elif path.suffix == ".fbx":
            bpy.ops.import_scene.fbx(filepath=str(path), use_anim=False)
        else:
            bpy.ops.wm.open_mainfile(filepath=str(path))
        meshes = [obj for obj in bpy.context.scene.objects if obj.type == "MESH" and len(obj.data.vertices) > 10
                  and obj.visible_get() and not obj.name.lower().startswith(("plane", "ground"))]
        if not meshes:
            raise RuntimeError(f"No visible mesh in {path}")
        if path.suffix == ".fbx":
            set_textures(meshes, folder, name)
        if kind == "blade":
            model = fit_blade(meshes, size)
        else:
            model = fit_gun_or_shield(meshes, kind, size)
        export(name, model)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    export("DairyCow", dairy_cow())


if __name__ == "__main__":
    main()
