"""Dump LV_PirateBeach's height fog, volumetric fog and post-process settings (what washes out the water from above)."""
import unreal, json, os
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
rep = {"fog": [], "pp": []}
try:
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.ExponentialHeightFog):
            c = a.component
            e = {"label": a.get_actor_label(), "z": a.get_actor_location().z}
            for p in ("fog_density", "fog_height_falloff", "fog_inscattering_luminance", "fog_max_opacity", "start_distance",
                      "fog_cutoff_distance", "volumetric_fog", "volumetric_fog_extinction_scale", "volumetric_fog_albedo",
                      "volumetric_fog_distance", "directional_inscattering_luminance", "second_fog_data", "inscattering_color_cubemap"):
                try: e[p] = str(c.get_editor_property(p))
                except Exception as ex: e[p] = "?"
            rep["fog"].append(e)
        if isinstance(a, unreal.PostProcessVolume):
            s = a.get_editor_property("settings")
            e = {"label": a.get_actor_label(), "unbound": a.get_editor_property("unbound")}
            for p in dir(s):
                if p.startswith("override_") and s.get_editor_property(p):
                    k = p[len("override_"):]
                    try: e[k] = str(s.get_editor_property(k))[:120]
                    except Exception: e[k] = "?"
            rep["pp"].append(e)
        if a.get_class().get_name() in ("SkyAtmosphere", "VolumetricCloud", "SkyLight", "DirectionalLight"):
            rep.setdefault("other", []).append([a.get_actor_label(), a.get_class().get_name()])
except Exception:
    import traceback; rep["error"] = traceback.format_exc()
finally:
    open(os.path.join(OUT, "beach_fog.json"), "w").write(json.dumps(rep, indent=1, default=str))
    unreal.SystemLibrary.quit_editor()
