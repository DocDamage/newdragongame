"""UE 5.8 test of the upgraded GmSimpleFishMovementTemplate: load DemoLevel, PIE, drive the fish with its own input
action (forward, turn left, turn right) via Enhanced Input injection, log position/yaw, capture frames + a 360."""
import unreal, json, math, os
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fishtemplate"
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith(".png"):
        os.remove(os.path.join(OUT, f))
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/GmSimpleFishMovementTemplate/Maps/DemoLevel")
log = {"errors": [], "samples": [], "editor_actors": [a.get_class().get_name() for a in eas.get_all_level_actors()][:60]}
cam_ed = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
cam_ed.tags = ["ReviewCam"]
les.editor_request_begin_play()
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
        pc = unreal.GameplayStatics.get_player_controller(w, 0) if w else None
        if pc and pc.get_controlled_pawn():
            break
        yield
    G["w"] = w
    fish = pc.get_controlled_pawn()
    log["pawn"] = fish.get_class().get_name()
    log["is_template_fish"] = isinstance(fish, unreal.GmFish_CharacterBase)
    ia = fish.get_editor_property("ia_move")
    log["ia"] = ia.get_path_name() if ia else None
    log["py_subsys"] = [n for n in dir(unreal) if "Subsystem" in n and ("Library" in n or "Input" in n)][:40]
    sub = None
    for getter in (lambda: unreal.SubsystemBlueprintLibrary.get_local_player_subsystem(pc, unreal.EnhancedInputLocalPlayerSubsystem),
                   lambda: unreal.EnhancedInputLibrary.get_local_player_subsystem(pc),
                   lambda: pc.get_local_player().get_subsystem(unreal.EnhancedInputLocalPlayerSubsystem),
                   lambda: [o for o in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem)][-1]):
        try:
            sub = getter()
            if sub:
                break
        except Exception as e:
            log.setdefault("getter_errors", []).append(str(e)[:160])
    log["sub"] = str(sub)
    if sub is None:
        raise RuntimeError("no enhanced input subsystem from python")
    G["cam"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewCam")[0]
    cap = G["cam"].capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(w, 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("fov_angle", 60.0)
    cap.set_editor_property("always_persist_rendering_state", True)     # keep eye adaptation between captures
    G.update(cap=cap, rt=rt)
    lights = []
    for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
        for c in a.get_components_by_class(unreal.LightComponentBase):
            lights.append([a.get_name(), c.get_class().get_name(), str(c.get_editor_property("mobility")), c.get_editor_property("intensity")])
        if isinstance(a, unreal.StaticMeshActor):
            b = a.get_actor_bounds(False)
            log["sm"] = [a.static_mesh_component.static_mesh.get_name() if a.static_mesh_component.static_mesh else None, b[0].to_tuple(), b[1].to_tuple()]
    log["lights"] = lights
    log["fish_loc0"] = fish.get_actor_location().to_tuple()
    log["fish_bounds"] = [v.to_tuple() for v in fish.get_actor_bounds(False)]
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_BASE_COLOR)
    f0 = fish.get_actor_location(); look(unreal.Vector(f0.x - 450, f0.y + 250, f0.z + 220), f0)
    cap.capture_scene(); unreal.RenderingLibrary.export_render_target(w, rt, OUT, "diag_basecolor.png")
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    unreal.SystemLibrary.execute_console_command(w, "HighResShot 1280x720")
    for _ in range(45):
        cap.capture_scene()        # the template records its start location after 1 s
        yield
    start = fish.get_actor_location()
    log["start"] = start.to_tuple()
    phases = [("idle", (0.0, 0.0), 60), ("forward", (0.0, 1.0), 150), ("left", (-1.0, 1.0), 120), ("right", (1.0, 1.0), 120), ("coast", (0.0, 0.0), 90)]
    for name, (x, y), n in phases:
        for i in range(n):
            if x or y:
                sub.inject_input_vector_for_action(ia, unreal.Vector(x, y, 0.0), [], [])
            f = fish.get_actor_location(); yaw = fish.get_actor_rotation().yaw
            fwd = fish.get_actor_forward_vector()
            look(unreal.Vector(f.x - fwd.x * 450 + fwd.y * 250, f.y - fwd.y * 450 - fwd.x * 250, f.z + 220), f)
            shoot("drive")
            if i % 15 == 0:
                body = fish.get_editor_property("fish_body")
                log["samples"].append({"phase": name, "t": round(unreal.GameplayStatics.get_time_seconds(w), 2),
                                       "loc": [round(v) for v in f.to_tuple()], "yaw": round(yaw, 1),
                                       "speed": round(fish.get_velocity().length()),
                                       "tail_end": [round(v) for v in body.get_end_position().to_tuple()]})
            yield
    unreal.GameplayStatics.set_global_time_dilation(w, 0.0001)
    for _ in range(2):
        yield
    c = fish.get_actor_location()
    for pitch, n in ((10, 96), (-15, 72), (45, 72)):
        for k in range(n):
            y, p = math.radians(360.0 * k / n), math.radians(pitch)
            look(unreal.Vector(c.x + 420 * math.cos(p) * math.cos(y), c.y + 420 * math.cos(p) * math.sin(y), c.z + 420 * math.sin(p)), c)
            shoot("turn")
            yield
    unreal.GameplayStatics.set_global_time_dilation(w, 1.0)


def finish():
    if G["pending"]:
        unreal.RenderingLibrary.export_render_target(G["w"], G["rt"], OUT, G["pending"])
    open(os.path.join(OUT, "fish_template_log.json"), "w").write(json.dumps(log, indent=1, default=str))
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
