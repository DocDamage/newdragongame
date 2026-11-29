"""Record Castle Town's fish (from setup_fab_fish.py) in PIE: the lagoon shark, the seahorses, a 360 of the shark.

Run with the full editor and a fixed step:
  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/record_castle_fish.py" -UseFixedTimeStep -FPS=30
Frames: Saved/Review/castlefish_rec/<segment>_NNNN.png, log castle_fish_log.json.
"""
import unreal, json, math, os

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/castlefish_rec"
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith(".png"):
        os.remove(os.path.join(OUT, f))
SEA_Z = -236.0
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/CastleTown/Levels/Persistant/PL_CastleTown")
cam_ed = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
cam_ed.tags = ["ReviewCam"]
les.editor_request_begin_play()
log = {"errors": [], "samples": []}
G = {"n": {}, "pending": None}


def look(loc, tgt):
    G["cam"].set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, tgt), False, False)


def orbit(c, d, yaw, pitch):
    y, p = math.radians(yaw), math.radians(pitch)
    v = unreal.Vector(c.x + d * math.cos(p) * math.cos(y), c.y + d * math.cos(p) * math.sin(y), c.z + d * math.sin(p))
    v.z = min(v.z, SEA_Z - 30)
    return v


def shoot(seg):
    if G["pending"]:
        unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, G["pending"])
    G["cap"].capture_scene()
    n = G["n"].get(seg, 0)
    G["pending"] = f"{seg}_{n:04d}.png"
    G["n"][seg] = n + 1


def script():
    for _ in range(3000):
        w = ues.get_game_world()
        if w and unreal.GameplayStatics.get_all_actors_of_class(w, unreal.ScalebornFishGroup):
            break
        yield
    G["world"] = w
    G["cam"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewCam")[0]
    cap = G["cam"].capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(w, 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("fov_angle", 55.0)
    G.update(cap=cap, rt=rt)
    shark = [g for g in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.ScalebornFishGroup) if "Castle_Shark" in g.get_actor_label()][0]
    horses = [s for s in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.ScalebornFishSchool) if "Castle_Seahorses" in s.get_actor_label()][0]
    for _ in range(60):
        yield
    for seg, getc, d, n in (("shark", lambda: shark.get_fish_location(0), 600, 240), ("seahorses", lambda: horses.get_school_center(), 90, 180)):
        for i in range(n):
            c = getc()
            look(orbit(c, d, 30 + i * 0.5, 5), c)
            if i >= 20:
                shoot(seg)
            else:
                cap.capture_scene()
            if i % 30 == 0 and seg == "shark":
                log["samples"].append({"t": round(unreal.GameplayStatics.get_time_seconds(w), 2), "shark": [round(v) for v in (c.x, c.y, c.z)],
                                       "state": shark.get_fish_state_name(0), "clip": shark.get_fish_clip_name(0)})
            yield
    unreal.GameplayStatics.set_global_time_dilation(w, 0.0001)
    for _ in range(2):
        yield
    c = shark.get_fish_location(0)
    for pitch, n in ((5, 96), (-20, 72), (35, 72)):
        for k in range(n):
            look(orbit(c, 650, 360.0 * k / n, pitch), c)
            shoot("turn_shark")
            yield
    unreal.GameplayStatics.set_global_time_dilation(w, 1.0)
    log["stats"] = [round(v, 2) for v in (shark.get_stats().x, shark.get_stats().y, shark.get_stats().z)]
    log["seahorse_depth"] = [round(v, 1) for v in (horses.get_depth_stats().x, horses.get_depth_stats().y)]


def finish():
    if G["pending"]:
        unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, G["pending"])
    open(os.path.join(OUT, "castle_fish_log.json"), "w").write(json.dumps(log, indent=1, default=str))
    unreal.unregister_slate_post_tick_callback(h)
    les.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


gen = script()


def tick(dt):
    try:
        next(gen)
    except StopIteration:
        finish()
    except Exception:
        import traceback
        log["errors"].append(traceback.format_exc())
        finish()


h = unreal.register_slate_post_tick_callback(tick)
