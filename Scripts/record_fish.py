"""Record review frames of the fish schools in PIE on LV_PirateBeach.

Run with the full editor and a fixed step:
  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/record_fish.py" -UseFixedTimeStep -FPS=30

Segments (frames in Saved/Review/fish_rec/<segment>_NNNN.png, log in fish_log.json):
  above       a school seen from above the water, the camera drifting round it
  above_cove  the shallow cove school from above (fish shadows on the sand)
  above_high  the bay from flying height
  under       underwater, close: following a school as it swims and turns
  turn        time frozen, a 360-degree orbit of that school at three heights
  scarlett    Scarlett swims into the cove school: it scatters, then regroups once she has swum off
  dragon      the dragon drops into the bay (splash) and wades through a school; it scatters and regroups
Also logged: per-school tick cost, highest fish top vs the surface, lowest clearance over the sea floor,
school radius / panic over time.
"""
import unreal, json, math, os

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish_rec"
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith(".png"):
        os.remove(os.path.join(OUT, f))
W, H = 1280, 720
WATER_Z = 178.0
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
cam_ed = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
cam_ed.tags = ["ReviewCam"]
les.editor_request_begin_play()

log = {"segments": {}, "errors": [], "samples": []}
G = {"n": {}, "pending": None}

def frames(n):
    for _ in range(n):
        yield

def school(name):
    for s in G["schools"]:
        if s.get_actor_label() == name if hasattr(s, "get_actor_label") else False:
            return s
    for s in G["schools"]:
        if name in s.get_name():
            return s
    return None

def look(loc, target):
    G["cam"].set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, target), False, False)

def orbit_pos(c, dist, yaw, pitch):
    y, p = math.radians(yaw), math.radians(pitch)
    return unreal.Vector(c.x + dist * math.cos(p) * math.cos(y), c.y + dist * math.cos(p) * math.sin(y), c.z + dist * math.sin(p))

def shoot(seg):
    if G["pending"]:
        unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, G["pending"])
    G["cap"].capture_scene()
    n = G["n"].get(seg, 0)
    G["pending"] = f"{seg}_{n:04d}.png"
    G["n"][seg] = n + 1

def flush():
    if G["pending"]:
        unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, G["pending"])
        G["pending"] = None

def sample(seg, s, extra=None):
    c = s.get_school_center()
    h = s.get_average_heading()
    d = {"seg": seg, "t": round(unreal.GameplayStatics.get_time_seconds(G["world"]), 2), "school": s.get_name(),
         "center": [round(c.x), round(c.y), round(c.z)], "radius": round(s.get_school_radius()),
         "panic": round(s.get_average_panic(), 3), "heading_yaw": round(math.degrees(math.atan2(h.y, h.x)))}
    if extra:
        d.update(extra)
    log["samples"].append(d)

def camera_z_clamp(loc, under):
    """Keep the camera clearly above or below the surface (a camera in the surface band shows neither)."""
    if under:
        loc.z = min(loc.z, WATER_Z - 60)
    else:
        loc.z = max(loc.z, WATER_Z + 150)
    return loc

def behind_school(c, threat, back, side, toward=0.35):
    """Camera underwater on the far side of the school from the threat, so the fish fill the foreground and
    the swimmer/dragon comes at them (and the camera) from behind."""
    v = unreal.Vector(c.x - threat.x, c.y - threat.y, 0)
    n = max(math.hypot(v.x, v.y), 1.0)
    fx, fy = v.x / n, v.y / n
    loc = unreal.Vector(c.x + fx * back - fy * side, c.y + fy * back + fx * side, min(c.z + 40, WATER_Z - 70))
    tgt = unreal.Vector(c.x + (threat.x - c.x) * toward, c.y + (threat.y - c.y) * toward, min(c.z + 30, WATER_Z - 100))
    return loc, tgt

def script():
    for _ in range(3000):
        w = ues.get_game_world()
        pc = unreal.GameplayStatics.get_player_controller(w, 0) if w else None
        pawn = pc.get_controlled_pawn() if pc else None
        if pawn:
            break
        yield
    G.update(world=w, pc=pc, rider=pawn)
    G["dragon"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ScalebornDragon")[0]
    G["schools"] = unreal.GameplayStatics.get_all_actors_of_class(w, unreal.ScalebornFishSchool)
    log["schools"] = [s.get_name() for s in G["schools"]]
    assert len(G["schools"]) >= 4, "schools missing: %d" % len(G["schools"])
    G["cam"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewCam")[0]
    cap = G["cam"].capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(w, W, H, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("fov_angle", 55.0)
    G.update(cap=cap, rt=rt)
    by_label = {}
    for s in G["schools"]:
        by_label[s.get_actor_label() if hasattr(s, "get_actor_label") else s.get_name()] = s
    log["labels"] = list(by_label.keys())
    main = by_label.get("FishSchool_BayCenter") or G["schools"][0]
    cove = by_label.get("FishSchool_Cove") or G["schools"][1]
    inner = by_label.get("FishSchool_BayInner") or G["schools"][2]
    # Fish shadows switch on within ShadowDistance of the *player's* camera; this review films with a scene
    # capture far from Scarlett, so keep them on everywhere for the recording.
    for s in G["schools"]:
        s.set_editor_property("shadow_distance", 1.0e6)
    # park Scarlett out of the water while the bay is filmed
    yield from frames(60)

    # --- above: looking down at the main school from ~12 m, drifting round it
    c = main.get_school_center()
    for _ in range(40):
        c = main.get_school_center(); look(camera_z_clamp(orbit_pos(c, 850, 30, 68), False), c); cap.capture_scene(); yield
    for i in range(210):
        c = main.get_school_center()
        look(camera_z_clamp(orbit_pos(c, 850, 30 + i * 0.5, 72), False), c)
        shoot("above")
        if i % 15 == 0:
            sample("above", main)
        yield

    # --- above_cove: the shallow cove school from ~7 m up, its shadows on the sand
    for i in range(180):
        c = cove.get_school_center()
        look(camera_z_clamp(orbit_pos(c, 800, 200 + i * 0.6, 70), False), c)
        if i < 20:
            cap.capture_scene(); yield; continue
        shoot("above_cove")
        yield
    # --- above_high: the bay from flying height (~25 m), the camera drifting over the main school
    for i in range(150):
        c = main.get_school_center()
        look(camera_z_clamp(orbit_pos(c, 2700, 120 + i * 0.4, 62), False), c)
        if i < 20:
            cap.capture_scene(); yield; continue
        shoot("above_high")
        yield

    # --- under: underwater, beside the school, following it
    yaw = 0.0
    for i in range(330):
        c = main.get_school_center()
        h = main.get_average_heading()
        target_yaw = math.degrees(math.atan2(h.y, h.x)) + 100     # from the school's side, a little ahead
        yaw += ((target_yaw - yaw + 540) % 360 - 180) * (1.0 if i == 0 else 0.03)
        r = main.get_school_radius()
        loc = camera_z_clamp(orbit_pos(c, max(450, r * 2.0 + 250), yaw, 8), True)
        look(loc, c)
        if i < 30:      # let auto-exposure adapt to the underwater light before filming
            cap.capture_scene(); yield; continue
        shoot("under")
        if i % 15 == 0:
            sample("under", main)
        yield
    # close-up: one fish's neighbourhood
    for i in range(120):
        f = main.get_fish_location(3)
        c = main.get_school_center()
        loc = camera_z_clamp(unreal.Vector(f.x + (c.x - f.x) * 0.1, f.y + (c.y - f.y) * 0.1, f.z) + orbit_pos(unreal.Vector(0, 0, 0), 170, yaw + i * 0.5, 4), True)
        look(loc, f)
        shoot("close")
        yield

    # --- turn: freeze time and orbit the school at three heights
    unreal.GameplayStatics.set_global_time_dilation(G["world"], 0.0001)
    yield from frames(2)
    c = main.get_school_center()
    r = main.get_school_radius()
    log["turn_center"] = [c.x, c.y, c.z]
    log["turn_radius"] = r
    for pitch, n, dist, under in ((5, 96, max(500, r * 2.2 + 250), True), (-35, 72, max(500, r * 2.2 + 250), True),
                                  (65, 72, max(900, r * 2.6 + 500), False)):
        for k in range(n):
            loc = orbit_pos(c, dist, 360.0 * k / n, pitch)
            look(camera_z_clamp(loc, under), c)
            shoot("turn")
            yield
    unreal.GameplayStatics.set_global_time_dilation(G["world"], 1.0)
    yield from frames(2)

    # --- scarlett swims into the cove school, then away
    rider = G["rider"]
    c0 = cove.get_school_center()
    start = unreal.Vector(c0.x + 1500, c0.y + 300, 120)
    rider.set_actor_location(start, False, True)
    for _ in range(45):
        c = cove.get_school_center()
        look(camera_z_clamp(orbit_pos(c, 1500, 0, 3), True), c); cap.capture_scene(); yield
    seg = "scarlett"
    yaw = None
    for i in range(420):
        c = cove.get_school_center()
        rl = rider.get_actor_location()
        if i < 170:      # swim at the school
            v = c - rl
            d = math.hypot(v.x, v.y)
            if d > 50:
                rider.add_movement_input(unreal.Vector(v.x / d, v.y / d, 0), 1.0, False)
        elif i < 300:    # swim away back towards the beach
            rider.add_movement_input(unreal.Vector(1, 0, 0), 1.0, False)
        sep = math.dist((rl.x, rl.y), (c.x, c.y))
        if yaw is None or i < 170:      # hold the framing line once she turns away, so the regroup stays in view
            yaw = behind_school(c, rl, 650, 250)
        loc, tgt = yaw
        if i >= 170:
            loc, tgt = behind_school(c, G["sc_last"], 650 + min(600, (i - 170) * 3), 250)
        else:
            G["sc_last"] = rl
        look(loc, tgt)
        shoot(seg)
        if i % 10 == 0:
            mv = rider.get_component_by_class(unreal.CharacterMovementComponent)
            sample(seg, cove, {"rider": [round(rl.x), round(rl.y), round(rl.z)], "rider_dist": round(sep),
                               "swimming": bool(mv and mv.is_swimming())})
        yield
    rider.set_actor_location(unreal.Vector(-9600, -8500, 450), False, True)

    # --- the dragon (possessed, like the player riding it) drops into the bay beside the inner school with a
    # splash, then swims through where the school is
    d = G["dragon"]
    rider.set_actor_location(unreal.Vector(-9600, -8500, 450), False, True)
    G["pc"].possess(d)
    yield from frames(10)
    log["dragon_possessed"] = G["pc"].get_controlled_pawn() == d
    c0 = inner.get_school_center()
    drop = unreal.Vector(c0.x + 900, c0.y + 1100, 1500)
    d.set_actor_location(drop, False, True)
    mv = d.get_component_by_class(unreal.CharacterMovementComponent)
    mv.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    seg = "dragon"
    yaw = math.degrees(math.atan2(c0.y - drop.y, c0.x - drop.x)) + 90
    away = None
    for i in range(720):
        c = inner.get_school_center()
        dl = d.get_actor_location()
        if 90 < i < 360:     # chase the school
            v = c - dl
            dist = math.hypot(v.x, v.y)
            if dist > 150:
                d.add_movement_input(unreal.Vector(v.x / dist, v.y / dist, 0), 1.0, False)
        elif 360 <= i < 520:     # then swim off, and let the school regroup
            if away is None:
                v = dl - c
                n = max(math.hypot(v.x, v.y), 1.0)
                away = unreal.Vector(v.x / n, v.y / n, 0)
            d.add_movement_input(away, 1.0, False)
        sep = math.dist((dl.x, dl.y), (c.x, c.y))
        if i < 30:     # the drop, seen from above the water
            mid = unreal.Vector((dl.x + c.x) / 2, (dl.y + c.y) / 2, WATER_Z)
            loc = camera_z_clamp(orbit_pos(mid, 2600, yaw, 22), False)
            look(loc, mid)
        else:
            if i < 360:
                G["dr_last"] = dl
            loc, tgt = behind_school(c, G["dr_last"], 900, 350, 0.3)
            look(loc, tgt)
        shoot(seg)
        if i % 10 == 0:
            sample(seg, inner, {"dragon": [round(dl.x), round(dl.y), round(dl.z)], "dragon_dist": round(sep),
                                "mode": str(mv.movement_mode)})
        yield
    flush()

    log["cost"] = {s.get_name(): round(s.get_average_tick_ms(), 4) for s in G["schools"]}
    log["depth"] = {s.get_name(): {"max_top_z": round(s.get_depth_stats().x, 1), "min_floor_clearance": round(s.get_depth_stats().y, 1),
                                   "steps": s.get_depth_stats().z, "count": s.get_fish_count()} for s in G["schools"]}

def finish():
    flush()
    open(os.path.join(OUT, "fish_log.json"), "w").write(json.dumps(log, indent=1, default=str))
    unreal.unregister_slate_post_tick_callback(h)
    les.editor_request_end_play()
    unreal.log("FISH RECORD DONE")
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
        unreal.log_error("FISHREC error " + repr(e))
        finish()

h = unreal.register_slate_post_tick_callback(tick)
