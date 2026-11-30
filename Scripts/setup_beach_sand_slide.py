"""Make Pirate Beach's sand dunes slideable: give the landscape's Sand layer the DynamicDesertSlide PhyMat_Sand.

Only ground where Sand is the dominant painted layer slides; grass and rock hills don't. Saves the layer info and
LV_PirateBeach, then samples the beach and writes the slideable dunes to Saved/beach_sand_slide.json.
"""
import json
import math
from pathlib import Path
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
assets = unreal.EditorAssetLibrary
out = {}
try:
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    assert les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    sand = unreal.load_asset("/Game/DynamicDesertSlide/BP/Slide/PhyMat_Sand")
    layer = unreal.load_asset("/Game/PIrateIsland/Materials/Landscape/Sand_LayerInfo")
    layer.set_editor_property("phys_material", sand)  # PostEditChange refreshes the loaded landscape's collision
    assert assets.save_loaded_asset(layer, False)
    # Physical materials are cooked into the landscape collision: rebuild its layer data and collision.
    lib = unreal.ScalebornSandSlideLibrary
    for land in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.LandscapeProxy):
        out["collision_before"] = lib.describe_landscape_collision(land, 8)
        lib.refresh_landscape_phys_materials(land)
        out["collision_after"] = lib.describe_landscape_collision(land, 8)
    assert les.save_current_level()

    def trace(x, y):
        hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 50000), unreal.Vector(x, y, -20000),
                                                     unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
        t = hit.to_tuple() if hit else None
        if not t or not t[0]:
            return None
        return t[4], t[7], t[8].get_name() if t[8] else None

    mats = {}
    sandy = []
    dunes = []
    for i in range(-62, 63):
        for j in range(-62, 63):
            x, y = i * 800, j * 800
            h = trace(x, y)
            if not h or h[0].z < 180:
                continue
            band = f"{h[2]}@{int(h[0].z // 500) * 5}m"
            mats[band] = mats.get(band, 0) + 1
            ang = math.degrees(math.acos(max(-1, min(1, h[1].z))))
            if h[2] == "PhyMat_Sand":
                sandy.append([x, y, round(h[0].z), round(ang, 1)])
            if h[2] != "PhyMat_Sand" or not 18 <= ang <= 40:
                continue
            down = unreal.Vector(h[1].x, h[1].y, 0).normal()
            run, last = 0, h[0].z
            for k in range(1, 9):
                p = trace(x + down.x * 300 * k, y + down.y * 300 * k)
                if not p or p[2] != "PhyMat_Sand" or p[0].z > last - 30:
                    break
                run, last = k, p[0].z
            if run >= 4:
                dunes.append([x, y, round(h[0].z), round(ang, 1), run * 3])
    out["ground_above_sea"] = mats
    out["sandy_count"] = len(sandy)
    out["sandy_sample"] = sandy[::max(1, len(sandy) // 40)]
    out["dune_count"] = len(dunes)
    out["dunes"] = sorted(dunes, key=lambda d: -d[4])[:60]
    out["passed"] = len(dunes) > 0
except Exception:
    out["passed"] = False
    out["error"] = traceback.format_exc()
(project / "Saved" / "beach_sand_slide.json").write_text(json.dumps(out, indent=1), encoding="utf-8")
unreal.SystemLibrary.quit_editor()
