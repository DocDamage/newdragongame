"""Probe LV_PirateBeach's landscape(s): layer infos, phys mats, and where the sandy slopes are."""
import json
import math
from pathlib import Path
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out = {}
try:
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    assert les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    lands = []
    for land in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.LandscapeProxy):
        info = {"name": land.get_name(), "label": land.get_actor_label(), "level": land.get_outer().get_name(),
                "default_phys": str(land.get_editor_property("default_phys_material")),
                "material": land.get_editor_property("landscape_material").get_path_name() if land.get_editor_property("landscape_material") else None}
        b = land.get_actor_bounds(False)
        info["bounds"] = [[round(b[0].x - b[1].x), round(b[0].y - b[1].y), round(b[0].z - b[1].z)],
                          [round(b[0].x + b[1].x), round(b[0].y + b[1].y), round(b[0].z + b[1].z)]]
        lands.append(info)
    out["landscapes"] = lands
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    layers = []
    for a in reg.get_assets_by_class(unreal.TopLevelAssetPath("/Script/Landscape", "LandscapeLayerInfoObject"), True):
        p = str(a.package_name)
        if "PIrateIsland" in p or "PirateBeach" in p:
            o = unreal.load_asset(p)
            layers.append({"path": p, "layer": str(o.get_editor_property("layer_name")), "phys": str(o.get_editor_property("phys_material"))})
    out["layer_infos"] = layers

    # Sample slopes on landscape within the beach.
    hist = {}
    samples = []
    for i in range(-60, 61):
        for j in range(-60, 61):
            x, y = i * 800, j * 800
            hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 50000), unreal.Vector(x, y, -20000),
                                                         unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], unreal.DrawDebugTrace.NONE, True)
            t = hit.to_tuple() if hit else None
            if not t or not t[0]:
                continue
            comp = t[10]
            if not comp or "Landscape" not in comp.get_class().get_name():
                continue
            ang = math.degrees(math.acos(max(-1, min(1, t[7].z))))
            if t[4].z < 200:
                continue
            key = f"{int(ang // 5) * 5}"
            hist[key] = hist.get(key, 0) + 1
            if 15 <= ang <= 40:
                samples.append([x, y, round(t[4].z), round(ang, 1), t[8].get_name() if t[8] else None])
    out["slope_hist_above_sea"] = dict(sorted(hist.items(), key=lambda kv: int(kv[0])))
    out["slopes"] = samples[:400]
    out["slope_count"] = len(samples)
except Exception:
    out["error"] = traceback.format_exc()
(project / "Saved" / "beach_sand_probe.json").write_text(json.dumps(out, indent=1, default=str), encoding="utf-8")
unreal.SystemLibrary.quit_editor()
