"""Check the swim layer's directions on dry land, where the legs are easy to see: PIE on LV_PirateBeach, the dragon
standing on the beach with UScalebornDragonSwimComponent's tick off and the anim instance's swim inputs forced.
Segments (side view + top view): paddle, tuck, turn_left, turn_right; then tuck again with the post-process anim
blueprint disabled (does it override the legs?). Frames: Saved/Review/dragonswim/pose/<seg>_NNNN.png, pose_log.json."""
import unreal, json, math, os

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/dragonswim/pose"
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith(".png"):
        os.remove(os.path.join(OUT, f))
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
cam_ed = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
cam_ed.tags = ["ReviewCam"]
les.editor_request_begin_play()
log = {"errors": []}
G = {"n": {}, "pending": None}


def shoot(seg):
    if G["pending"]:
        unreal.RenderingLibrary.export_render_target(G["w"], G["rt"], OUT, G["pending"])
    G["cap"].capture_scene()
    n = G["n"].get(seg, 0)
    G["pending"] = f"{seg}_{n:04d}.png"
    G["n"][seg] = n + 1


def look(loc, tgt):
    G["cam"].set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, tgt), False, False)


def script():
    for _ in range(3000):
        w = ues.get_game_world()
        if w and unreal.GameplayStatics.get_all_actors_with_tag(w, "ScalebornDragon"):
            break
        yield
    G["w"] = w
    d = unreal.GameplayStatics.get_all_actors_with_tag(w, "ScalebornDragon")[0]
    mesh = d.get_component_by_class(unreal.SkeletalMeshComponent)
    for _ in range(90):
        yield
    sw = d.get_component_by_class(unreal.ScalebornDragonSwimComponent)
    sw.set_component_tick_enabled(False)
    anim = mesh.get_anim_instance()
    log["anim"] = anim.get_class().get_name()
    pp = mesh.get_post_process_instance() if hasattr(mesh, "get_post_process_instance") else None
    log["post_process"] = pp.get_class().get_name() if pp else None
    G["cam"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewCam")[0]
    cap = G["cam"].capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(w, 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("fov_angle", 50.0)
    cap.set_editor_property("always_persist_rendering_state", True)
    G.update(cap=cap, rt=rt)
    c = mesh.get_socket_location("DEF-spine_02")
    yaw = math.radians(d.get_actor_rotation().yaw)
    right = unreal.Vector(-math.sin(yaw), math.cos(yaw), 0)      # actor +Y
    side = unreal.Vector(c.x + right.x * 1500, c.y + right.y * 1500, c.z + 150)
    top = unreal.Vector(c.x + 1, c.y, c.z + 1900)
    log["dragon"] = [d.get_actor_location().to_tuple(), d.get_actor_rotation().yaw]

    def run(seg, alpha, speed, turn, n, view):
        anim.set_editor_property("swim_alpha", alpha)
        anim.set_editor_property("swim_speed01", speed)
        anim.set_editor_property("swim_turn_rate", turn)
        inv = d.get_actor_transform()
        for i in range(n):
            look(side if view == "side" else top, c)
            shoot(seg + "_" + view) if i >= 10 else G["cap"].capture_scene()
            if i >= 10 and i % 3 == 0:
                pel = inv.inverse_transform_location(mesh.get_socket_location("DEF-pelvis"))
                row = {}
                for b in ("DEF-tail_10", "DEF-tail_05", "DEF-head", "DEF-foot_L", "DEF-hand_L"):
                    p = inv.inverse_transform_location(mesh.get_socket_location(b)) - pel
                    row[b[4:]] = [round(p.x), round(p.y), round(p.z)]     # actor frame: x fwd, y right, z up
                log.setdefault("bones", {}).setdefault(seg + "_" + view, []).append(row)
            yield

    for _ in range(30):
        look(side, c); cap.capture_scene(); yield
    yield from run("off", 0.0, 0.0, 0.0, 40, "side")
    yield from run("paddle", 1.0, 0.1, 0.0, 70, "side")
    yield from run("tuck", 1.0, 1.0, 0.0, 70, "side")
    yield from run("tuck", 1.0, 1.0, 0.0, 70, "top")
    yield from run("left", 1.0, 1.0, -90.0, 50, "top")
    yield from run("right", 1.0, 1.0, 90.0, 50, "top")



def finish():
    if G["pending"]:
        unreal.RenderingLibrary.export_render_target(G["w"], G["rt"], OUT, G["pending"])
    open(os.path.join(OUT, "pose_log.json"), "w").write(json.dumps(log, indent=1, default=str))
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
