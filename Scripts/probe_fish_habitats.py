"""Facts needed to place the Fab fish: what the pond site on Pirate Beach is made of (Landscape can be carved by a
Water-plugin lake; static meshes can't), and Castle Town's sea (surface height, coast depths, swim volume).
Writes Saved/Review/fish/habitats.json."""
import unreal, json, os
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
rep = {"errors": []}
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def trace(world, x, y, ignore=()):
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 30000), unreal.Vector(x, y, -30000),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, list(ignore), unreal.DrawDebugTrace.NONE, True)
    if not hit:
        return None
    t = hit.to_tuple()
    comp = t[10] if len(t) > 10 else None
    act = t[9]
    return [round(t[4].z), act.get_class().get_name() if act else None, act.get_actor_label() if act else None,
            comp.get_class().get_name() if comp else None]


try:
    les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    w = unreal.EditorLevelLibrary.get_editor_world()
    water = [a for a in eas.get_all_level_actors() if "Water" in a.get_class().get_name() or a.get_actor_label() == "OceanWaterVolume"]
    site = {}
    for x in range(-9000, -6599, 400):
        for y in range(-9600, -7599, 400):
            site[f"{x},{y}"] = trace(w, x, y, water)
    rep["pirate_pond_site"] = site
    rep["pirate_landscapes"] = [[a.get_actor_label(), a.get_class().get_name()] for a in eas.get_all_level_actors() if "Landscape" in a.get_class().get_name()]

    les.load_level("/Game/CastleTown/Levels/Persistant/PL_CastleTown")
    w = unreal.EditorLevelLibrary.get_editor_world()
    acts = eas.get_all_level_actors()
    ocean = [a for a in acts if a.get_class().get_name() == "WaterBodyOcean"]
    ct = {"water_bodies": []}
    for a in acts:
        c = a.get_class().get_name()
        if c.startswith("WaterBody") or isinstance(a, unreal.PhysicsVolume) or c == "WaterZone":
            o, e = a.get_actor_bounds(False)
            ct["water_bodies"].append([a.get_actor_label(), c, [round(o.x), round(o.y), round(o.z)], [round(e.x), round(e.y), round(e.z)],
                                       round(a.get_actor_location().z)])
    for a in ocean:
        comp = a.get_component_by_class(unreal.WaterBodyComponent)
        for p in ("fixed_water_depth", "target_wave_mask_depth"):
            try:
                ct[p] = str(comp.get_editor_property(p))
            except Exception:
                pass
        sp = a.get_component_by_class(unreal.SplineComponent) if hasattr(unreal, "SplineComponent") else None
        if sp:
            n = sp.get_number_of_spline_points()
            ct["ocean_spline_z"] = [round(sp.get_location_at_spline_point(i, unreal.SplineCoordinateSpace.WORLD).z) for i in range(min(n, 6))]
        ct["ocean_actor_z"] = a.get_actor_location().z
    # a coarse floor grid over the town's surroundings (where is the sea, how deep)
    ign = [a for a in acts if "Water" in a.get_class().get_name()]
    grid = {}
    for x in range(-60000, 60001, 4000):
        for y in range(-60000, 60001, 4000):
            r = trace(w, x, y, ign)
            grid[f"{x},{y}"] = r[0] if r else None
    ct["grid4000"] = grid
    rep["castle"] = ct
except Exception:
    import traceback
    rep["errors"].append(traceback.format_exc())
finally:
    open(os.path.join(OUT, "habitats.json"), "w").write(json.dumps(rep, indent=1, default=str))
    unreal.SystemLibrary.quit_editor()
