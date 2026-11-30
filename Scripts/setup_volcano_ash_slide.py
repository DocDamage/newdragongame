"""Make Volcano Land's ash ground slideable (the dunes north of the Dragon Cave).

Every landscape's Base layer (ash) gets the DynamicDesertSlide PhyMat_Sand; Slope (rock), Lava and Crater layers stay
as they are. Rebuilds the landscape collision so the change is cooked in, saves the layer infos and the map.
Writes Saved/volcano_ash_slide.json.
"""
import json
from pathlib import Path
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
assets = unreal.EditorAssetLibrary
out = {"layers": []}
try:
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    assert les.load_level("/Game/VolcanoLand/Levels/VolcanoLand")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    sand = unreal.load_asset("/Game/DynamicDesertSlide/BP/Slide/PhyMat_Sand")
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    for data in reg.get_assets_by_class(unreal.TopLevelAssetPath("/Script/Landscape", "LandscapeLayerInfoObject"), True):
        path = str(data.package_name)
        if path.startswith("/Game/VolcanoLand/LandscapeLayers/") and path.endswith("_Base"):
            layer = unreal.load_asset(path)
            layer.set_editor_property("phys_material", sand)
            assert assets.save_loaded_asset(layer, False), path
            out["layers"].append(path)
    lib = unreal.ScalebornSandSlideLibrary
    out["collision"] = []
    for land in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.LandscapeProxy):
        lib.refresh_landscape_phys_materials(land)
        out["collision"].append(lib.describe_landscape_collision(land, 8))
    assert les.save_current_level()
    out["passed"] = len(out["layers"]) > 0
except Exception:
    out["passed"] = False
    out["error"] = traceback.format_exc()
(project / "Saved" / "volcano_ash_slide.json").write_text(json.dumps(out, indent=1), encoding="utf-8")
unreal.SystemLibrary.quit_editor()
