"""Find IK retargeters and the Ashen Wastes landscape physical materials."""
import json
from pathlib import Path
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out = {}
reg = unreal.AssetRegistryHelpers.get_asset_registry()
try:
    out["retargeters"] = [str(a.package_name) for a in reg.get_assets_by_path("/Game", True)
                          if str(a.asset_class_path.asset_name) in ("IKRetargeter", "IKRigDefinition")]
    for path in ["/Game/DynamicDesertSlide/Mannequin/Animations/" + n for n in ("Slide", "Slide_Left", "Slide_Right", "SlideBS")]:
        a = unreal.load_asset(path)
        out[path] = {"len": a.get_editor_property("sequence_length") if isinstance(a, unreal.AnimSequence) else None,
                     "class": a.get_class().get_name()}
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    les.load_level("/Game/JustBStudios/PostApo/Levels/PostApo")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    lands = []
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.LandscapeProxy):
        info = {"name": actor.get_name(), "class": actor.get_class().get_name()}
        for p in ("default_phys_material", "landscape_material"):
            try:
                info[p] = str(actor.get_editor_property(p))
            except Exception as e:
                info[p] = f"<{e}>"
        try:
            layers = []
            for li in actor.get_editor_property("editor_layer_settings"):
                lio = li.get_editor_property("layer_info_obj")
                layers.append((lio.get_name(), str(lio.get_editor_property("phys_material"))))
            info["layers"] = layers
        except Exception as e:
            info["layers"] = f"<{e}>"
        lands.append(info)
    out["landscapes"] = lands
    out["mesh_count"] = len(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor))
except Exception:
    out["error"] = traceback.format_exc()
(project / "Saved" / "desert_slide_probe2.json").write_text(json.dumps(out, indent=1), encoding="utf-8")
unreal.SystemLibrary.quit_editor()
