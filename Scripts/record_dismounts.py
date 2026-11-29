"""Record review video frames of the dismounts in PIE on LV_PirateBeach.

Run with the full editor and a fixed step:
  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/record_dismounts.py" -UseFixedTimeStep -FPS=30

Segments (each: real-time playback while the camera swings round, then time frozen mid-dismount for a
360-degree turnaround at three heights, then the rest of the clip):
  ground_right  E on the ground: Scarlett climbs off on the right, the dragon crouches (DismountCrouch_R)
  ground_left   same, with a hidden blocker on the right exit spot so the left side is chosen (DismountCrouch_L)
  air           E in a hover: Scarlett jumps off mid-air, the dragon reacts (RiderJumpOff_React)
Frames: Saved/Review/dismount/<segment>_NNNN.png, log: Saved/Review/dismount/dismount_log.json
"""
import unreal, json, math, os

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/dismount"
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith(".png"):
        os.remove(os.path.join(OUT, f))
W, H = 1280, 720
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")

# Editor-world helpers that PIE copies: the review camera and a hidden blocker for forcing the left exit.
cam_ed = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
cam_ed.tags = ["ReviewCam"]
blk_ed = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -30000))
blk_ed.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
blk_ed.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Cube"))
blk_ed.set_actor_scale3d(unreal.Vector(1.6, 1.6, 9.0))
blk_ed.set_actor_hidden_in_game(True)
blk_ed.tags = ["ReviewBlocker"]
les.editor_request_begin_play()

log = {"segments": {}, "errors": []}
G = {}

def frames(n):
    for _ in range(n):
        yield

def wait_for(cond, n, why):
    for _ in range(n):
        if cond():
            return
        yield
    raise AssertionError(why)

def tap(k):
    G["pc"].simulate_key(k, True)
    yield from frames(3)
    G["pc"].simulate_key(k, False)

def bounds(a):
    """Capsule location and the skeletal mesh asset's own extent (actor bounds pick up world-space FX)."""
    m = a.get_component_by_class(unreal.SkeletalMeshComponent)
    asset = m.get_skeletal_mesh_asset() if hasattr(m, "get_skeletal_mesh_asset") else m.skeletal_mesh
    b = asset.get_bounds()
    sc = m.get_world_scale().x
    o = m.get_world_location() + unreal.Vector(0, 0, b.box_extent.z * sc * 0.8)
    return o, unreal.Vector(b.box_extent.x * sc, b.box_extent.y * sc, b.box_extent.z * sc)

def current_action():
    act = G["dragon"].get_component_by_class(unreal.ScalebornDragonActionComponent)
    return str(act.get_current_action()) if act else "?"

def rider_clip():
    return str(G["anim"].get_active_rider_animation())

class Recorder:
    def __init__(self, seg):
        self.seg, self.n, self.pending = seg, 0, None
        self.yaw0 = None

    def aim(self, yaw, pitch):
        d, r = G["dragon"], G["rider"]
        do, de = bounds(d)
        ro, re_ = bounds(r)
        # Scarlett-centred: she is the one dismounting; the dragon's side fills the background.
        c = unreal.Vector(ro.x * 0.75 + do.x * 0.25, ro.y * 0.75 + do.y * 0.25, ro.z * 0.6 + do.z * 0.4)
        if self.seg == "air" and math.dist((do.x, do.y, do.z), (ro.x, ro.y, ro.z)) > 700:
            c = unreal.Vector(ro.x, ro.y, ro.z)   # she has left the dragon: follow her down
            # from her side and a little behind, so the cape on her back is in view
            if not G.get("frozen"):
                # ease round to her side over ~1 s instead of cutting there
                target = G["rider"].get_actor_rotation().yaw + 125
                cur = G.get("air_yaw", yaw)
                cur += ((target - cur + 540) % 360 - 180) * 0.08
                G["air_yaw"] = cur
                yaw = cur
        sep = math.dist((do.x, do.y, do.z), (ro.x, ro.y, ro.z))
        rad = 330 if self.seg == "air" and sep > 700 else max(330, (sep - 900) * 0.6 + 330)
        dist = min(rad * 3.0, 6000)
        G.setdefault("framing", []).append([round(c.x), round(c.y), round(c.z), round(rad)])
        y, p = math.radians(yaw), math.radians(pitch)
        loc = unreal.Vector(c.x + dist * math.cos(p) * math.cos(y), c.y + dist * math.cos(p) * math.sin(y),
                            c.z + dist * math.sin(p))
        G["cam"].set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, c), False, False)

    def shoot(self, yaw, pitch):
        if self.pending:
            unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, self.pending)
        self.aim(yaw, pitch)
        G["cap"].capture_scene()
        self.pending = f"{self.seg}_{self.n:04d}.png"
        self.n += 1

    def flush(self):
        if self.pending:
            unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, self.pending)
            self.pending = None

def base_yaw(seg):
    """Three-quarter front view on the side Scarlett climbs down (actor +Y is the dragon's right), in world yaw."""
    return G["dragon"].get_actor_rotation().yaw + (-55 if seg == "ground_left" else 55)

def record_dismount(seg, freeze_at, after, swing=110):
    """Press E and record. freeze_at: frames after E to stop time and orbit; after: frames to keep recording."""
    rec = Recorder(seg)
    info = {"dragon_actions": [], "rider_clips": [], "frozen_at": freeze_at}
    y0 = base_yaw(seg)
    G["pc"].simulate_key("E", True)
    info["clip_lengths"] = {}
    total = freeze_at + after
    for i in range(total):
        if i == 3:
            G["pc"].simulate_key("E", False)
        if i == 2:
            ac = G["dragon"].get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance()
            for comp, nm in ((G["dragon"], "dragon"), (G["rider"], "rider")):
                for m in comp.get_components_by_class(unreal.SkeletalMeshComponent):
                    ai = m.get_anim_instance()
                    if ai:
                        for mt in [ai.get_current_active_montage()] if hasattr(ai, "get_current_active_montage") else []:
                            if mt:
                                info["clip_lengths"][nm + ":" + m.get_name() + ":" + mt.get_name()] = round(mt.get_play_length(), 2)
        if seg == "air" and i in (0, 6, 12, 18, 22, 26, 32, 40):
            dm = G["dragon"].get_component_by_class(unreal.SkeletalMeshComponent)
            dt_ = G["dragon"].get_actor_transform()
            def loc(v):
                l = dt_.inverse_transform_location(v); return [round(l.x), round(l.y), round(l.z)]
            info.setdefault("tail_probe", []).append({"i": i, "tail_05": loc(dm.get_socket_location("DEF-tail_05")),
                "tail_10": loc(dm.get_socket_location("DEF-tail_10")), "rider": loc(G["rider"].get_actor_location()),
                "head": loc([m for m in G["rider"].get_components_by_class(unreal.SkeletalMeshComponent)][0].get_socket_location("head")),
                "dragon_action": current_action()})
        for key, val in (("dragon_actions", current_action()), ("rider_clips", rider_clip())):
            if not info[key] or info[key][-1] != val:
                info[key].append(val)
        rec.shoot(y0 + swing * i / total, 14)
        yield
        if i == freeze_at:
            unreal.GameplayStatics.set_global_time_dilation(G["world"], 0.0001)
            G["frozen"] = True
            yield
            ya = y0 + swing * i / total
            for pitch, n in ((14, 96), (58, 72), (-4, 72)):
                for k in range(n):
                    rec.shoot(ya + 360.0 * k / n, pitch)
                    yield
            unreal.GameplayStatics.set_global_time_dilation(G["world"], 1.0)
            G["frozen"] = False
    rec.flush()
    info["frames"] = rec.n
    info["rider_controlled_after"] = G["pc"].get_controlled_pawn() == G["rider"]
    v = G["dragon"].get_actor_transform().inverse_transform_location(G["rider"].get_actor_location())
    info["rider_loc_local"] = [v.x, v.y, v.z]
    log["segments"][seg] = info
    unreal.log("DISMOUNTREC " + seg + " " + json.dumps(info))
    return info

def mount(seg=None):
    """Mount; with seg, film the approach and climb (camera on the side she climbs, swinging round)."""
    rec = Recorder(seg) if seg else None
    yaw0 = None
    G["pc"].simulate_key("E", True)
    for i in range(600):
        if i == 3:
            G["pc"].simulate_key("E", False)
        if rec:
            if yaw0 is None:
                rl = G["dragon"].get_actor_transform().inverse_transform_location(G["rider"].get_actor_location())
                yaw0 = G["dragon"].get_actor_rotation().yaw + (-55 if rl.y < 0 else 55)
            rec.shoot(yaw0 + 0.6 * i, 14)
        if G["pc"].is_controlling_dragon() and i > 10:
            break
        yield
    else:
        raise AssertionError("mount did not finish")
    for i in range(45):
        if rec:
            rec.shoot(yaw0 + 0.6 * (i + 200), 14)
        yield
    if rec:
        rec.flush()
        log["segments"][seg] = {"frames": rec.n}

def script():
    for _ in range(3000):
        w = ues.get_game_world()
        pc = unreal.GameplayStatics.get_player_controller(w, 0) if w else None
        pawn = pc.get_controlled_pawn() if pc else None
        if pawn and pawn.get_component_by_class(unreal.ScalebornRiderAnimationComponent):
            break
        yield
    G.update(world=w, pc=pc, rider=pawn, anim=pawn.get_component_by_class(unreal.ScalebornRiderAnimationComponent))
    G["dragon"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ScalebornDragon")[0]
    G["act"] = G["dragon"].get_component_by_class(unreal.ScalebornDragonActionComponent)
    G["cam"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewCam")[0]
    G["blocker"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewBlocker")[0]
    cap = G["cam"].capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(w, W, H, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("fov_angle", 40.0)
    G.update(cap=cap, rt=rt)
    yield from frames(150)

    # walk up to the dragon
    for _ in range(400):
        v = G["dragon"].get_actor_location() - G["rider"].get_actor_location()
        d = math.hypot(v.x, v.y)
        if d < 700:
            break
        G["rider"].add_movement_input(unreal.Vector(v.x / d, v.y / d, 0), 1.0, False)
        yield
    yield from frames(20)
    for _ in range(30):     # warm the capture before the first filmed segment
        G["cap"].capture_scene(); yield
    yield from mount("mount")
    for _ in range(30):     # let the capture warm up (Lumen, streaming)
        G["cap"].capture_scene(); yield

    info = yield from record_dismount("ground_right", 18, 95)
    yield from frames(30)
    # Block that exit spot so the next dismount goes out on the other side.
    exit_local = unreal.Vector(*info["rider_loc_local"])
    yield from mount()
    G["blocker"].set_actor_location(G["dragon"].get_actor_transform().transform_location(exit_local), False, True)
    yield from frames(5)
    yield from record_dismount("ground_left", 18, 95)
    G["blocker"].set_actor_location(unreal.Vector(0, 0, -30000), False, True)
    yield from frames(30)

    yield from mount()
    assert G["pc"].take_off(), "take off failed"
    mv = G["dragon"].get_component_by_class(unreal.CharacterMovementComponent)
    yield from wait_for(mv.is_flying, 150, "dragon never flew")
    yield from frames(70)
    mv.stop_movement_immediately()
    G["dragon"].set_actor_location(G["dragon"].get_actor_location() + unreal.Vector(0, 0, 900), False, True)
    yield from frames(45)
    yield from record_dismount("air", 22, 150, swing=60)

def finish():
    log["framing_sample"] = G.get("framing", [])[::40]
    open(os.path.join(OUT, "dismount_log.json"), "w").write(json.dumps(log, indent=1, default=str))
    unreal.unregister_slate_post_tick_callback(h)
    les.editor_request_end_play()
    unreal.log("DISMOUNT RECORD DONE")
    unreal.SystemLibrary.quit_editor()

gen = script()

def tick(dt):
    try:
        next(gen)
    except StopIteration:
        finish()
    except Exception as e:
        import traceback
        log["errors"].append(traceback.format_exc())
        unreal.log_error("DISMOUNTREC error " + repr(e))
        finish()

h = unreal.register_slate_post_tick_callback(tick)
