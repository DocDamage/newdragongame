"""Experiment (nothing is saved): does a Water-plugin Lake on LV_PirateBeach carve the landscape into a pond basin
when spawned from Python? Spawns a WaterBodyLake at the pond site east of the PlayerStart, lets the water brush
manager update, then traces the ground across the site and renders a view.
Writes Saved/Review/fish/pond_test.json and pond_test_*.png."""
import unreal, json, math, os
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
BASIN = json.load(open(r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish/pond_basin.json"))
CX, CY = BASIN["centre"]
RX, RY = 2200.0, 2600.0        # sampling half-size (cm)
SURF = BASIN["level"] - 25.0   # water level a little under the basin's spill height
rep = {"errors": [], "before": {}, "after": {}}
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
world = unreal.EditorLevelLibrary.get_editor_world()
ign = [a for a in eas.get_all_level_actors() if "Water" in a.get_class().get_name() or a.get_actor_label() == "OceanWaterVolume"]


def ground(x, y):
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 5000), unreal.Vector(x, y, -5000),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ign, unreal.DrawDebugTrace.NONE, True)
    return round(hit.to_tuple()[4].z) if hit else None


def sample(key):
    for dx in (-1.6, -1.0, -0.5, 0.0, 0.5, 1.0, 1.6):
        rep[key][f"{dx}"] = [ground(CX + dx * RX, CY + dy * RY) for dy in (-1.6, -1.0, -0.5, 0.0, 0.5, 1.0, 1.6)]


sample("before")
lake = None
try:
    lake = eas.spawn_actor_from_class(unreal.WaterBodyLake, unreal.Vector(CX, CY, SURF))
    lake.set_actor_label("PondTest")
    comp = lake.get_component_by_class(unreal.WaterBodyComponent)
    spline = lake.get_component_by_class(unreal.WaterSplineComponent) or lake.get_component_by_class(unreal.SplineComponent)
    spline.clear_spline_points(False)
    for x, y in BASIN["outline"]:     # the natural basin's outline (slightly outside the waterline: the terrain clips it)
        spline.add_spline_point(unreal.Vector(x + (x - CX) * 0.15, y + (y - CY) * 0.15, SURF), unreal.SplineCoordinateSpace.WORLD, False)
    spline.set_closed_loop(True, True)
    rep["props"] = {}
    for p in ("affects_landscape", "water_heightmap_settings", "channel_depth", "fixed_water_depth", "water_material"):
        try:
            v = comp.get_editor_property(p)
            rep["props"][p] = str(v)[:300]
        except Exception as e:
            rep["props"][p] = "n/a"
    try:
        comp.set_editor_property("affects_landscape", False)
    except Exception as e:
        rep["errors"].append("affects_landscape: " + repr(e))
    try:
        hs = comp.get_editor_property("water_heightmap_settings")
        rep["heightmap_fields"] = [f for f in dir(hs) if not f.startswith("_")][:60]
    except Exception as e:
        rep["errors"].append("heightmap settings: " + repr(e))
    lake.post_edit_change() if hasattr(lake, "post_edit_change") else None
except Exception:
    import traceback
    rep["errors"].append(traceback.format_exc())

cap_actor = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(CX + 5200, CY - 4200, SURF + 2600))
cap = cap_actor.capture_component2d
rt = unreal.RenderingLibrary.create_render_target2d(world, 960, 540, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
cap.set_editor_property("texture_target", rt)
cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
cap.set_editor_property("capture_every_frame", False)
cap_actor.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(cap_actor.get_actor_location(), unreal.Vector(CX, CY, SURF)), False)
st = {"n": 0}


def tick(dt):
    st["n"] += 1
    if st["n"] in (5, 30, 60):
        try:
            for a in eas.get_all_level_actors():
                if a.get_class().get_name() == "WaterBrushManager" and hasattr(a, "force_update"):
                    a.force_update()
        except Exception as e:
            rep["errors"].append("brush update: " + repr(e))
    cap.capture_scene()
    if st["n"] == 150:
        unreal.RenderingLibrary.export_render_target(world, rt, OUT, "pond_test_view.png")
    if st["n"] == 200:
        sample("after")
    if st["n"] == 151:
        top = unreal.Vector(CX, CY, SURF + 6000)
        cap_actor.set_actor_location_and_rotation(top, unreal.Rotator(0, -90, 0), False, False)
    if st["n"] == 200:
        unreal.RenderingLibrary.export_render_target(world, rt, OUT, "pond_test_top.png")
        pass
        rep["brush_manager_methods"] = [m for a in eas.get_all_level_actors() if a.get_class().get_name() == "WaterBrushManager"
                                        for m in dir(a) if "update" in m.lower() or "brush" in m.lower()][:30]
        open(os.path.join(OUT, "pond_test.json"), "w").write(json.dumps(rep, indent=1, default=str))
        unreal.unregister_slate_post_tick_callback(h)
        unreal.SystemLibrary.quit_editor()


h = unreal.register_slate_post_tick_callback(tick)
