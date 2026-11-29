"""Dump the pack's M_Master graph (fish shading) so M_SB_FishSwim can match it."""
import unreal, json, os
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
MEL = unreal.MaterialEditingLibrary
rep = {}
try:
    m = unreal.load_asset("/Game/Fish/Materials/Master/M_Master")
    nodes = MEL.get_material_expressions(m) if hasattr(MEL, "get_material_expressions") else []
    ids = {}
    def nid(n):
        return ids.setdefault(n.get_name(), n.get_name())
    out = []
    for n in nodes:
        e = {"name": n.get_name(), "class": n.get_class().get_name()}
        for p in ("parameter_name", "r", "g", "b", "a", "const_a", "const_b", "default_value", "default_value_bool", "sampler_type", "texture", "constant", "desc"):
            try:
                v = n.get_editor_property(p)
                e[p] = v.get_path_name() if hasattr(v, "get_path_name") else str(v)
            except Exception:
                pass
        ins = MEL.get_inputs_for_material_expression(m, n)
        names = MEL.get_material_expression_input_names(n) if hasattr(MEL, "get_material_expression_input_names") else []
        e["inputs"] = [[str(names[i]) if i < len(names) else i, x.get_name() if x else None] for i, x in enumerate(ins)]
        out.append(e)
    rep["nodes"] = out
    for prop in ("MP_BASE_COLOR", "MP_METALLIC", "MP_SPECULAR", "MP_ROUGHNESS", "MP_AMBIENT_OCCLUSION", "MP_NORMAL", "MP_OPACITY_MASK", "MP_EMISSIVE_COLOR", "MP_SUBSURFACE_COLOR"):
        n = MEL.get_material_property_input_node(m, getattr(unreal.MaterialProperty, prop))
        rep[prop] = [n.get_name() if n else None, str(MEL.get_material_property_input_node_output_name(m, getattr(unreal.MaterialProperty, prop))) if hasattr(MEL, "get_material_property_input_node_output_name") else None]
    mi = unreal.load_asset("/Game/Fish/Materials/Mi_Salmon_01a")
    rep["mi_static_switches"] = [str(s) for s in MEL.get_static_switch_parameter_names(mi)] if hasattr(MEL, "get_static_switch_parameter_names") else None
    rep["mi_switch_values"] = {str(s): MEL.get_material_instance_static_switch_parameter_value(mi, s) for s in MEL.get_static_switch_parameter_names(mi)}
    rep["shading_model"] = str(m.get_editor_property("shading_model"))
except Exception:
    import traceback; rep["error"] = traceback.format_exc()
finally:
    open(os.path.join(OUT, "master.json"), "w").write(json.dumps(rep, indent=1, default=str))
    unreal.SystemLibrary.quit_editor()
