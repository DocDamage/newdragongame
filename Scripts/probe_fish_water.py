"""Map the sea floor around LV_PirateBeach for placing fish schools.

Traces a grid down through the level (ignoring the Water plugin bodies and the swim PhysicsVolume) and writes
Saved/Review/fish/water_grid.json (floor z per cell) plus a top-down orthographic capture top.png
covering the same area, so bays deep enough for fish can be picked.
"""
import unreal, json, os, math
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
os.makedirs(OUT, exist_ok=True)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
world = unreal.EditorLevelLibrary.get_editor_world()
rep = {"water": [], "errors": []}
X0, X1, Y0, Y1, STEP = -30000, 30000, -30000, 30000, 400
state = {"warm": 90}
cap_actor = None
try:
    actors = eas.get_all_level_actors()
    ignore = []
    for a in actors:
        c = a.get_class().get_name()
        if "Water" in c or a.get_actor_label() == "OceanWaterVolume" or isinstance(a, unreal.Volume):
            ignore.append(a)
            o, e = a.get_actor_bounds(False)
            rep["water"].append([a.get_actor_label(), c, [o.x, o.y, o.z], [e.x, e.y, e.z]])
        if isinstance(a, unreal.PlayerStart):
            rep["player_start"] = [a.get_actor_location().x, a.get_actor_location().y, a.get_actor_location().z]
        if "ScalebornDragon" in [str(t) for t in a.tags]:
            rep["dragon"] = [a.get_actor_location().x, a.get_actor_location().y, a.get_actor_location().z]
    grid = []
    for y in range(Y0, Y1 + 1, STEP):
        row = []
        for x in range(X0, X1 + 1, STEP):
            hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 20000), unreal.Vector(x, y, -20000),
                unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ignore, unreal.DrawDebugTrace.NONE, True)
            row.append(round(hit.to_tuple()[4].z) if hit else None)
        grid.append(row)
    rep.update(x0=X0, y0=Y0, step=STEP, grid=grid)
except Exception:
    import traceback; rep["errors"].append(traceback.format_exc())
open(os.path.join(OUT, "water_grid.json"), "w").write(json.dumps(rep))

cap_actor = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector((X0 + X1) / 2, (Y0 + Y1) / 2, 40000), unreal.Rotator(0, -90, 0))
cap = cap_actor.capture_component2d
rt = unreal.RenderingLibrary.create_render_target2d(world, 2048, 2048, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
cap.set_editor_property("texture_target", rt)
cap.set_editor_property("projection_type", unreal.CameraProjectionMode.ORTHOGRAPHIC)
cap.set_editor_property("ortho_width", float(X1 - X0))
cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
cap.set_editor_property("capture_every_frame", False)
# Rotator(0,-90,0) looks straight down with yaw 0: image up = +X, image right = +Y
def tick(dt):
    state["warm"] -= 1
    cap.capture_scene()
    if state["warm"] == 0:
        unreal.RenderingLibrary.export_render_target(world, rt, OUT, "top.png")
        unreal.unregister_slate_post_tick_callback(h)
        unreal.log("FISH WATER PROBE DONE")
        unreal.SystemLibrary.quit_editor()
h = unreal.register_slate_post_tick_callback(tick)
