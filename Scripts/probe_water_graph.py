"""Trace what feeds the Water_Material's SingleLayerWater output (absorption / scattering) and its opacity."""
import unreal, json, os
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
MEL = unreal.MaterialEditingLibrary
rep = {}
try:
    m = unreal.load_asset("/Water/Materials/WaterSurface/Water_Material")
    nodes = MEL.get_material_expressions(m)
    slw = [n for n in nodes if "SingleLayerWater" in n.get_class().get_name()]
    seen = {}
    def desc(n, depth):
        key = n.get_name()
        if key in seen or depth > 9:
            return key
        e = {"class": n.get_class().get_name()}
        seen[key] = e
        for p in ("parameter_name", "const_a", "const_b", "r", "input_name", "default_value"):
            try:
                v = n.get_editor_property(p); e[p] = str(v)
            except Exception:
                pass
        if e["class"] == "MaterialExpressionMaterialFunctionCall":
            try: e["function"] = n.get_editor_property("material_function").get_path_name()
            except Exception: pass
        try:
            names = MEL.get_material_expression_input_names(n)
        except Exception:
            names = []
        ins = MEL.get_inputs_for_material_expression(m, n)
        e["inputs"] = {}
        for i, x in enumerate(ins):
            if x:
                e["inputs"][str(names[i]) if i < len(names) else str(i)] = desc(x, depth + 1)
        return key
    rep["slw"] = [desc(n, 0) for n in slw]
    for prop in ("MP_OPACITY", "MP_BASE_COLOR", "MP_REFRACTION"):
        n = MEL.get_material_property_input_node(m, getattr(unreal.MaterialProperty, prop))
        rep[prop] = desc(n, 0) if n else None
    rep["nodes"] = seen
    rep["blend"] = str(m.get_editor_property("blend_mode")); rep["shading"] = str(m.get_editor_property("shading_model"))
except Exception:
    import traceback; rep["error"] = traceback.format_exc()
finally:
    open(os.path.join(OUT, "water_graph.json"), "w").write(json.dumps(rep, indent=1, default=str))
    unreal.SystemLibrary.quit_editor()
