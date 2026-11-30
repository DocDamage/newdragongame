"""Probe Comp_Slide defaults, Scarlett's player BP and the desert region's landscape physical materials."""
import json
from pathlib import Path
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out = {}


def props(obj, names):
    res = {}
    for n in names:
        try:
            res[n] = str(obj.get_editor_property(n))
        except Exception as e:
            res[n] = f"<{e}>"
    return res


try:
    slide_cls = unreal.load_class(None, "/Game/DynamicDesertSlide/BP/Slide/Comp_Slide.Comp_Slide_C")
    cdo = unreal.get_default_object(slide_cls)
    out["comp_slide"] = {p: str(getattr(cdo, p, None)) for p in dir(cdo) if not p.startswith("_") and not callable(getattr(cdo, p, None))}
    tpc = unreal.load_class(None, "/Game/DynamicDesertSlide/BP/ThirdPersonCharacter.ThirdPersonCharacter_C")
    tcdo = unreal.get_default_object(tpc)
    out["demo_char"] = props(tcdo.character_movement, ["max_walk_speed", "rotation_rate", "walkable_floor_angle", "ground_friction", "braking_deceleration_walking"])
    out["demo_capsule"] = props(tcdo.capsule_component, ["capsule_half_height", "capsule_radius"])
    out["demo_mesh"] = props(tcdo.mesh, ["anim_class"])

    player = unreal.load_class(None, "/Game/Characters/Scarlett/BP_ScarlettPlayer.BP_ScarlettPlayer_C")
    pcdo = unreal.get_default_object(player)
    parents = []
    c = player
    while c:
        parents.append(c.get_name())
        try:
            c = unreal.SystemLibrary.get_super_class(c) if hasattr(unreal.SystemLibrary, "get_super_class") else None
        except Exception:
            c = None
    out["scarlett"] = {"class": player.get_name(), "parents": parents, "cdo_class": pcdo.get_class().get_name()}
    out["scarlett"].update(props(pcdo.mesh, ["anim_class", "skeletal_mesh_asset"]))
    out["scarlett"].update(props(pcdo.character_movement, ["max_walk_speed", "rotation_rate", "walkable_floor_angle", "ground_friction"]))
    out["scarlett"].update(props(pcdo.capsule_component, ["capsule_half_height", "capsule_radius"]))

    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    maps = [str(a.package_name) for a in reg.get_assets_by_path("/Game/JustBStudios", True) if str(a.asset_class_path.asset_name) == "World"]
    out["desert_maps"] = maps
    pms = [str(a.package_name) for a in reg.get_assets_by_path("/Game", True) if str(a.asset_class_path.asset_name) == "PhysicalMaterial"]
    out["phys_mats"] = pms[:80]
except Exception:
    out["error"] = traceback.format_exc()
(project / "Saved" / "desert_slide_probe.json").write_text(json.dumps(out, indent=1), encoding="utf-8")
unreal.log("DESERT_SLIDE_PROBE done")
