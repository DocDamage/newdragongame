"""Import the stitched world render and build /Game/Scaleborn/UI/WorldMap/DA_WorldMap (editor commandlet).

Reads Saved/WorldMap/T_SB_WorldMap.png and capture.json from capture_world_map.py + stitch_world_map.py.
Region labels and markers can be edited in DA_WorldMap afterwards; re-running this overwrites them.
"""
import json
from pathlib import Path
import traceback

import unreal

FOLDER = "/Game/Scaleborn/UI/WorldMap"
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
root = project / "Saved" / "WorldMap"
assets = unreal.EditorAssetLibrary

try:
    info = json.loads((root / "capture.json").read_text(encoding="utf-8"))
    task = unreal.AssetImportTask()
    task.filename = str(root / "T_SB_WorldMap.png")
    task.destination_path = FOLDER
    task.destination_name = "T_SB_WorldMap"
    task.replace_existing = True
    task.automated = True
    task.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = unreal.load_asset(f"{FOLDER}/T_SB_WorldMap")
    assert texture, "World map texture did not import"
    texture.set_editor_property("srgb", True)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_DEFAULT)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_FROM_TEXTURE_GROUP)
    texture.set_editor_property("never_stream", True)
    texture.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    assert assets.save_loaded_asset(texture, False)

    path = f"{FOLDER}/DA_WorldMap"
    data = unreal.load_asset(path) if assets.does_asset_exist(path) else \
        unreal.AssetToolsHelpers.get_asset_tools().create_asset("DA_WorldMap", FOLDER, unreal.ScalebornWorldMapData, unreal.DataAssetFactory())
    assert data, "Could not create DA_WorldMap"
    data.set_editor_property("texture", texture)
    data.set_editor_property("world_min", unreal.Vector2D(*info["world_min"]))
    data.set_editor_property("world_max", unreal.Vector2D(*info["world_max"]))
    markers = []
    enum = unreal.ScalebornMapMarkerKind
    # Label each region where the game streams it in (AScalebornFabRegions), when that point lies inside the
    # region; otherwise at the centre of its measured bounds. Bounds centres of the mainland packs sit
    # almost on top of the beach because their backdrop mountains reach round it.
    anchors = {"PirateBeach": (0, 0), "DragonCave": (154550, -192), "VolcanoLand": (562000, 275000),
               "PostApocalypticDesert": (0, 116500), "MedievalKingdom": (-118000, 0),
               "NativeAmericanVillage": (0, -105000), "SoutheastCoast": (-172000, 192000),
               "NortheastReach": (248000, 233000)}
    for name, region in info["regions"].items():
        x, y = anchors.get(name, region["center"])
        if not (region["min"][0] <= x <= region["max"][0] and region["min"][1] <= y <= region["max"][1]):
            x, y = region["center"]
        markers.append(unreal.ScalebornMapMarker(kind=enum.REGION, label=region["label"], location=unreal.Vector(x, y, 0)))
    for marker in info["markers"]:
        markers.append(unreal.ScalebornMapMarker(kind=getattr(enum, marker["kind"].split(".")[-1].split(":")[0].strip("<> ").upper()), label=marker["label"],
                                                 location=unreal.Vector(marker["x"], marker["y"], marker["z"])))
    data.set_editor_property("markers", markers)
    assert assets.save_loaded_asset(data, False)
    unreal.log(f"WORLD_MAP imported {texture.blueprint_get_size_x()}px, {len(markers)} markers")
except Exception:
    unreal.log_error("WORLD_MAP import failed\n" + traceback.format_exc())
