"""Probe LV_VolcanoDragonCave: biggest static meshes and their materials / phys mats."""
import json
from pathlib import Path
import traceback
import unreal
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out = {}
try:
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    assert les.load_level("/Game/DragonCave/Maps/LV_VolcanoDragonCave")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    rows = {}
    for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            m = c.static_mesh
            if not m:
                continue
            bb = m.get_bounding_box()
            sc = c.get_world_scale()
            ext = unreal.Vector((bb.max.x - bb.min.x) * abs(sc.x) / 2, (bb.max.y - bb.min.y) * abs(sc.y) / 2, 0)
            key = m.get_name()
            r = rows.setdefault(key, {"n": 0, "max_xy": 0, "mats": [], "path": m.get_path_name()})
            r["n"] += 1
            r["max_xy"] = max(r["max_xy"], round(max(ext.x, ext.y)))
            if not r["mats"]:
                for i in range(c.get_num_materials()):
                    mat = c.get_material(i)
                    if mat:
                        pm = None
                        try:
                            pm = mat.get_physical_material()
                        except Exception:
                            pass
                        r["mats"].append([mat.get_name(), pm.get_name() if pm else None])
    big = sorted(rows.items(), key=lambda kv: -kv[1]["max_xy"])[:40]
    out["big"] = big
except Exception:
    out["error"] = traceback.format_exc()
(project / "Saved" / "cave_ground_probe.json").write_text(json.dumps(out, indent=1, default=str), encoding="utf-8")
unreal.SystemLibrary.quit_editor()
