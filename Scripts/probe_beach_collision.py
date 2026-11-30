"""Probe LV_PirateBeach landscape collision layer data."""
import json
from pathlib import Path
import traceback
import unreal
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out = {}
try:
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    assert les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    land = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.LandscapeProxy)[0]
    comps = land.get_components_by_class(unreal.LandscapeHeightfieldCollisionComponent)
    out["n"] = len(comps)
    rows = []
    for c in comps[:6]:
        r = {"name": c.get_name()}
        for p in ("component_layer_infos", "cooked_physical_materials", "phys_material_render_data"):
            try:
                v = c.get_editor_property(p)
                r[p] = [x.get_name() if x else None for x in v] if hasattr(v, "__iter__") else str(v)
            except Exception as e:
                r[p] = f"<{e}>"
        rows.append(r)
    out["comps"] = rows
    lc = land.get_components_by_class(unreal.LandscapeComponent)
    out["lc_n"] = len(lc)
    out["landscape_props"] = {}
    for p in ("b_use_landscape_for_culling_invisible_holes", "landscape_physical_material_output", "collision_mip_level", "simple_collision_mip_level"):
        try:
            out["landscape_props"][p] = str(land.get_editor_property(p))
        except Exception as e:
            out["landscape_props"][p] = f"<{e}>"
    try:
        out["target_layers"] = [str(k) for k in land.get_editor_property("target_layers")]
    except Exception as e:
        out["target_layers"] = f"<{e}>"
except Exception:
    out["error"] = traceback.format_exc()
(project / "Saved" / "beach_collision_probe.json").write_text(json.dumps(out, indent=1, default=str), encoding="utf-8")
unreal.SystemLibrary.quit_editor()
