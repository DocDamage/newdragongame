"""List the water in other maps (Water plugin bodies and static water/river/lake/pond meshes) to find freshwater
habitats for the Fab fish. Writes Saved/Review/fish/map_water.json."""
import unreal, json, os, re
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
MAPS = ["/Game/CastleTown/Levels/Persistant/PL_CastleTown", "/Game/NativeAmericanVillage/Levels/Persistant/PL_Village",
        "/Game/VolcanoLand/Levels/VolcanoLand", "/Game/JustBStudios/PostApo/Levels/PostApo"]
WATER = re.compile(r"water|river|lake|pond|stream|creek|sea|ocean|waterfall", re.I)
rep = {}
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for mp in MAPS:
    e = {"water": [], "errors": []}
    try:
        if not les.load_level(mp):
            e["errors"].append("load failed"); rep[mp] = e; continue
        # stream in all sublevels so their actors are listed
        w = unreal.EditorLevelLibrary.get_editor_world()
        for lv in unreal.EditorLevelUtils.get_levels(w):
            pass
        actors = eas.get_all_level_actors()
        e["actor_count"] = len(actors)
        lo = [1e12] * 3; hi = [-1e12] * 3
        for a in actors:
            c = a.get_class().get_name()
            names = [c, a.get_actor_label()]
            for comp in a.get_components_by_class(unreal.StaticMeshComponent):
                sm = comp.static_mesh
                if sm:
                    names.append(sm.get_name())
                for m in comp.get_materials():
                    if m:
                        names.append(m.get_name())
            if c.startswith("Landscape") and "Proxy" not in c or c == "Landscape":
                o, x = a.get_actor_bounds(False)
                e["landscape"] = [[o.x - x.x, o.y - x.y, o.z - x.z], [o.x + x.x, o.y + x.y, o.z + x.z]]
            if any(WATER.search(n or "") for n in names) and not c.startswith("Landscape"):
                o, x = a.get_actor_bounds(False)
                if max(x.x, x.y) < 50:   # tiny props (buckets, signs)
                    continue
                e["water"].append({"label": a.get_actor_label(), "class": c, "names": [n for n in names if WATER.search(n or "")][:4],
                                   "center": [round(o.x), round(o.y), round(o.z)], "extent": [round(x.x), round(x.y), round(x.z)]})
        e["water"].sort(key=lambda d: -d["extent"][0] * d["extent"][1])
        e["water"] = e["water"][:40]
    except Exception:
        import traceback; e["errors"].append(traceback.format_exc()[-500:])
    rep[mp] = e
    open(os.path.join(OUT, "map_water.json"), "w").write(json.dumps(rep, indent=1, default=str))
unreal.SystemLibrary.quit_editor()
