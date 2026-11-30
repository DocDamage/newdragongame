"""Probe the Southeast Coast terrain material and actors in its southern half."""
import json
from pathlib import Path
import traceback
import unreal
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out = {}
try:
    mi = unreal.load_asset("/Game/CastleTown/Materials/Instances/MI_Mountain_Grass")
    out["mi_parent"] = mi.get_editor_property("parent").get_path_name()
    out["textures"] = {str(p.parameter_info.name): p.parameter_value.get_path_name() if p.parameter_value else None for p in mi.get_editor_property("texture_parameter_values")}
    out["scalars"] = {str(p.parameter_info.name): p.parameter_value for p in mi.get_editor_property("scalar_parameter_values")}
    out["vectors"] = {str(p.parameter_info.name): str(p.parameter_value) for p in mi.get_editor_property("vector_parameter_values")}
    parent = mi.get_editor_property("parent")
    out["parent_tex"] = [str(n) for n in unreal.MaterialEditingLibrary.get_texture_parameter_names(parent)]
    out["parent_scalars"] = [str(n) for n in unreal.MaterialEditingLibrary.get_scalar_parameter_names(parent)]
    for n in out["parent_tex"]:
        t = unreal.MaterialEditingLibrary.get_material_default_texture_parameter_value(parent, n)
        out.setdefault("parent_tex_defaults", {})[n] = t.get_path_name() if t else None
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    assert les.load_level("/Game/Scaleborn/World/Locations/LV_SoutheastCoast")
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    rows = {}
    for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        loc = a.get_actor_location()
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            if not c.static_mesh:
                continue
            key = c.static_mesh.get_name()
            r = rows.setdefault(key, {"n": 0, "south": 0, "path": c.static_mesh.get_path_name(), "mats": []})
            r["n"] += 1
            if loc.x < -1000:
                r["south"] += 1
            if not r["mats"]:
                r["mats"] = [c.get_material(i).get_name() for i in range(c.get_num_materials()) if c.get_material(i)][:3]
    out["meshes"] = dict(sorted(rows.items(), key=lambda kv: -kv[1]["n"]))
    others = {}
    for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        n = a.get_class().get_name()
        others[n] = others.get(n, 0) + 1
    out["classes"] = others
except Exception:
    out["error"] = traceback.format_exc()
(project / "Saved" / "southeast_snow_probe.json").write_text(json.dumps(out, indent=1, default=str), encoding="utf-8")
unreal.SystemLibrary.quit_editor()
