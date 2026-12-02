"""Import the owned Fab scans used by the coast pilot into the project."""

import json
import os
from pathlib import Path

import unreal


VAULT = Path(os.environ.get("SCALEBORN_SURFACE_VAULT", "F:/dev/VaultCache/FabLibrary"))
DESTINATION = "/Game/Scaleborn/World/ReferenceCoast/SurfacePilot/Source"
MANIFEST = {
    "BeachSand": ("Beach_Sand-bd3d015b", "vletdha"),
    "LavaStone": ("Lava_Stone_Ripple-36e7d299", "tbhofjmr"),
    "LavaSand": ("Icelandic_Fine_Lava_Sand-a7d593ce", "smtrcjdp"),
    "CoalAsh": ("Coal_Ash-83550d6e", "rmqltsp0"),
    "BurntFirewood": ("Burnt_Firewood_Pack-06a51e44", "tkvmbanva"),
    "BurntGrass": ("Burnt_Grass-3a6ff6b4", "smkpiwn"),
    "BurntForestFloor": ("Burnt_Forest_Floor-eeac3ab1", "tijmbf3xa"),
    "GravelRoad": ("Gravel_Road-d253a4f4", "vgxidjt"),
}
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def source_files():
    sources = {}
    for category, (folder, identifier) in MANIFEST.items():
        parent = "fbx" if category == "BurntFirewood" else "texture-set"
        files = VAULT / folder / parent / "high"
        metadata = next(files.glob(f"*/{identifier}.json"), None)
        if not metadata:
            raise RuntimeError(f"Missing local Fab source metadata for {category}: {files}")
        data = json.loads(metadata.read_text(encoding="utf-8-sig"))
        tags = {entry["key"]: entry["value"] for entry in data.get("meta", ())}
        sources[category] = {
            "metadata": str(metadata), "id": identifier, "name": data["name"], "categories": data["categories"],
            "scan_area": tags.get("scanArea"), "height": tags.get("height"),
            "maps": {},
        }
        maps = ("BaseColor", "Normal", "Roughness", "Opacity") if category == "BurntGrass" else ("BaseColor", "Normal", "Roughness")
        for kind in maps:
            texture, = metadata.parent.glob(f"*_4K_{kind}.jpg")
            sources[category]["maps"][kind] = str(texture)
        if category == "BurntFirewood":
            meshes = sorted(metadata.parent.glob("*.fbx"))
            if len(meshes) != 1:
                raise RuntimeError(f"Expected a single owned firewood FBX at {metadata.parent}")
            sources[category]["geometry"] = str(meshes[0])
    return sources


def load(path):
    return unreal.load_asset(path) if ASSETS.does_asset_exist(path) else None


def import_task(source, folder, name="", options=None):
    task = unreal.AssetImportTask()
    task.filename = source
    task.destination_path = folder
    task.destination_name = name
    task.automated = True
    if options is not None:
        task.options = options
    task.save = False
    TOOLS.import_asset_tasks([task])
    return [ASSETS.load_asset(path) for path in task.imported_object_paths]


def import_maps(sources):
    assets = {}
    for category, source in sources.items():
        folder = f"{DESTINATION}/{category}"
        assets[category] = {}
        for kind, filename in source["maps"].items():
            # PirateIsland already embeds the same vletdha scan's RGB and tangent-space normal.
            if category == "BeachSand" and kind in ("BaseColor", "Normal"):
                suffix = "D" if kind == "BaseColor" else "N"
                existing = load(f"/Game/PIrateIsland/Textures/Surfaces/Beach_Sand/T_Beach_Sand_vletdha_4K_{suffix}")
                if existing:
                    assets[category][kind] = existing
                    continue
            name = f"T_SB_{category}_{kind}"
            texture = load(f"{folder}/{name}")
            if texture is None:
                imported = import_task(filename, folder, name)
                texture = next((asset for asset in imported if isinstance(asset, unreal.Texture2D)), None)
                if texture is None:
                    raise RuntimeError(f"Could not import {filename}")
                path = f"{folder}/{name}"
                if texture.get_path_name().split(".")[0] != path:
                    if not ASSETS.rename_asset(texture.get_path_name(), path):
                        raise RuntimeError(f"Could not name the imported texture: {path}")
                    texture = ASSETS.load_asset(path)
                texture.set_editor_property("srgb", kind == "BaseColor")
                if kind == "Normal":
                    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
                elif kind != "BaseColor":
                    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
                # Keep the original 4K source while limiting the pilot's runtime texture budget.
                texture.set_editor_property("max_texture_size", 2048)
                if not ASSETS.save_loaded_asset(texture, False):
                    raise RuntimeError(f"Could not save {texture.get_path_name()}")
            assets[category][kind] = texture
    return assets


def import_firewood(filename):
    folder = f"{DESTINATION}/BurntFirewood"
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    meshes = [entry.get_asset() for entry in registry.get_assets_by_path(folder)
              if str(entry.asset_class_path.asset_name) == "StaticMesh"]
    if meshes:
        return sorted(meshes, key=lambda mesh: mesh.get_name())
    options = unreal.FbxImportUI()
    options.set_editor_property("automated_import_should_detect_type", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    options.set_editor_property("import_as_skeletal", False)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    data = options.get_editor_property("static_mesh_import_data")
    data.set_editor_property("combine_meshes", False)
    data.set_editor_property("transform_vertex_to_absolute", False)
    meshes = [asset for asset in import_task(filename, folder, options=options) if isinstance(asset, unreal.StaticMesh)]
    if not meshes:
        raise RuntimeError(f"The owned firewood FBX produced no static meshes: {filename}")
    for mesh in meshes:
        if not ASSETS.save_loaded_asset(mesh, False):
            raise RuntimeError(f"Could not save {mesh.get_path_name()}")
    return sorted(meshes, key=lambda mesh: mesh.get_name())
