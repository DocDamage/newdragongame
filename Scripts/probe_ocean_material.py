"""Dump the Water plugin bodies on LV_PirateBeach: their materials and every material parameter (for clearing the water)."""
import unreal, json, os
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
rep = {"bodies": []}
try:
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    def params(m):
        d = {"path": m.get_path_name(), "class": m.get_class().get_name()}
        chain = []
        x = m
        while x and isinstance(x, unreal.MaterialInstance):
            chain.append(x.get_path_name()); x = x.parent
        if x: chain.append(x.get_path_name())
        d["chain"] = chain
        MEL = unreal.MaterialEditingLibrary
        try:
            d["scalars"] = {str(n): MEL.get_material_instance_scalar_parameter_value(m, n) for n in MEL.get_scalar_parameter_names(m)}
            d["vectors"] = {str(n): str(MEL.get_material_instance_vector_parameter_value(m, n)) for n in MEL.get_vector_parameter_names(m)}
            d["textures"] = {str(n): str(MEL.get_material_instance_texture_parameter_value(m, n)) for n in MEL.get_texture_parameter_names(m)}
        except Exception as e:
            d["perr"] = repr(e)
        return d
    for a in eas.get_all_level_actors():
        c = a.get_class().get_name()
        if c.startswith("WaterBody") or c == "WaterZone":
            e = {"label": a.get_actor_label(), "class": c}
            comp = a.get_component_by_class(unreal.WaterBodyComponent) if hasattr(unreal, "WaterBodyComponent") else None
            if comp:
                for p in ("water_material", "underwater_post_process_material", "water_info_material", "water_static_mesh_material", "water_hlod_material"):
                    try:
                        m = comp.get_editor_property(p)
                        e[p] = params(m) if m else None
                    except Exception as ex:
                        e[p] = "ERR " + repr(ex)
                for p in ("target_wave_mask_depth", "fixed_water_depth", "max_wave_height_offset"):
                    try: e[p] = str(comp.get_editor_property(p))
                    except Exception: pass
            rep["bodies"].append(e)
except Exception:
    import traceback; rep["error"] = traceback.format_exc()
finally:
    open(os.path.join(OUT, "ocean_material.json"), "w").write(json.dumps(rep, indent=1, default=str))
    unreal.SystemLibrary.quit_editor()
