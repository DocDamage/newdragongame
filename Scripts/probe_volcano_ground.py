"""Probe VolcanoLand landscape layers / collision phys mats."""
import json
from pathlib import Path
import traceback
import unreal
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out = {}
try:
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    assert les.load_level("/Game/VolcanoLand/Levels/VolcanoLand")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    lands = []
    for land in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.LandscapeProxy):
        b = land.get_actor_bounds(False)
        lands.append({"name": land.get_name(), "class": land.get_class().get_name(),
                      "material": land.get_editor_property("landscape_material").get_path_name() if land.get_editor_property("landscape_material") else None,
                      "default_phys": str(land.get_editor_property("default_phys_material")),
                      "bounds": [round(b[0].x), round(b[0].y), round(b[1].x), round(b[1].y), round(b[1].z)],
                      "collision": unreal.ScalebornSandSlideLibrary.describe_landscape_collision(land, 8)})
    out["landscapes"] = lands
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    out["layer_infos"] = [str(a.package_name) for a in reg.get_assets_by_class(unreal.TopLevelAssetPath("/Script/Landscape", "LandscapeLayerInfoObject"), True) if "VolcanoLand" in str(a.package_name)]
except Exception:
    out["error"] = traceback.format_exc()
(project / "Saved" / "volcano_ground_probe.json").write_text(json.dumps(out, indent=1, default=str), encoding="utf-8")
unreal.SystemLibrary.quit_editor()
