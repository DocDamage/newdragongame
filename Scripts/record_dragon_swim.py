"""Record the dragon swimming with Scarlett riding, in PIE on LV_PirateBeach (bay).

  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/record_dragon_swim.py" -UseFixedTimeStep -FPS=30
Set RUN_TAG in globals (or edit) to keep baseline and new runs apart: frames go to Saved/Review/dragonswim/<tag>/.

Segments:
  surf_idle   floating still at the surface
  surf_slow   slow paddle (input 0.35)
  surf_fast   full speed on the surface
  surf_turn   full speed, steering round in a circle
  dive        dive key held: going under
  under       cruising underwater, then turning
  rise        Space held: back up to the surface
  turn_surf / turn_under   frozen 360s at the surface and underwater (three heights)
Log: swim_log.json (mode, underwater, depth, speed, rider still attached and where, per 10 frames).
"""
import unreal, json, math, os

TAG = globals().get("RUN_TAG", "run")
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/dragonswim/" + TAG
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith(".png"):
        os.remove(os.path.join(OUT, f))
W, H = 1280, 720
SEA_Z = 178.0
START = unreal.Vector(-14500, -1800, 140)      # open water at the bay mouth, clear of the piers
START_YAW = 180.0
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
cam_ed = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
cam_ed.tags = ["ReviewCam"]
les.editor_request_begin_play()
log = {"errors": [], "samples": [], "segments": {}}
G = {"n": {}, "pending": None}


def frames(n):
    for _ in range(n):
        yield


def shoot(seg):
    if G["pending"]:
        unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, G["pending"])
    G["cap"].capture_scene()
    n = G["n"].get(seg, 0)
    G["pending"] = f"{seg}_{n:04d}.png"
    G["n"][seg] = n + 1


def look(loc, tgt):
    G["cam"].set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, tgt), False, False)


def centre():
    d = G["dragon"]
    m = d.get_component_by_class(unreal.SkeletalMeshComponent)
    return m.get_socket_location("DEF-spine_02")


def follow(side_yaw, dist, height, under=False):
    """Camera beside the dragon at side_yaw (relative to its heading), looking at its middle."""
    c = centre()
    yaw = math.radians(G["dragon"].get_actor_rotation().yaw + side_yaw)
    loc = unreal.Vector(c.x + dist * math.cos(yaw), c.y + dist * math.sin(yaw), c.z + height)
    if under:
        loc.z = min(loc.z, SEA_Z - 60)
    look(loc, c)


def sample(seg, i):
    d, r = G["dragon"], G["rider"]
    mv = d.get_component_by_class(unreal.CharacterMovementComponent)
    fl = d.get_component_by_class(unreal.ScalebornFlightAnimComponent)
    dl, rl = d.get_actor_location(), r.get_actor_location()
    log["samples"].append({"seg": seg, "i": i, "t": round(unreal.GameplayStatics.get_time_seconds(G["world"]), 2),
                           "mode": str(mv.movement_mode).split(".")[-1].split(":")[0], "under": bool(fl.is_underwater()) if fl else None,
                           "z": round(dl.z), "speed": round(d.get_velocity().length()),
                           "v_angle": round(math.degrees(math.atan2(d.get_velocity().z, math.hypot(d.get_velocity().x, d.get_velocity().y)))) if d.get_velocity().length() > 20 else None,
                           "mesh_pitch": round(d.get_component_by_class(unreal.SkeletalMeshComponent).get_world_rotation().pitch), "yaw": round(d.get_actor_rotation().yaw),
                           "pitch": round(d.get_actor_rotation().pitch),
                           "rider_attached": bool(r.get_attach_parent_actor() == d), "rider_dz": round(rl.z - dl.z),
                           "rider_d": round(math.dist(rl.to_tuple(), dl.to_tuple())), "controlling_dragon": bool(G["pc"].is_controlling_dragon()),
                           "max_swim": round(mv.max_swim_speed)})
    sw = d.get_component_by_class(unreal.ScalebornDragonSwimComponent) if hasattr(unreal, "ScalebornDragonSwimComponent") else None
    if sw:
        log["samples"][-1].update({"swim_a": round(sw.get_swim_alpha(), 2), "swim_s": round(sw.get_swim_speed01(), 2),
                                   "swim_turn": round(sw.get_swim_turn_rate()), "layer": bool(sw.has_swim_layer())})


def drive(seg, n, amount, steer=0.0, keys=(), cam=(70, 1500, 250), under=False):
    """Push the dragon along its heading (steer: degrees per second of turn in the input direction)."""
    for k in keys:
        G["pc"].simulate_key(k, True)
    d = G["dragon"]
    heading = d.get_actor_rotation().yaw
    for i in range(n):
        heading += steer / 30.0
        if amount > 0:
            h = math.radians(heading)
            d.add_movement_input(unreal.Vector(math.cos(h), math.sin(h), 0), amount, False)
        follow(*cam, under=under)
        shoot(seg)
        if i % 10 == 0:
            sample(seg, i)
        yield
    for k in keys:
        G["pc"].simulate_key(k, False)


def orbit360(seg, dist, under):
    unreal.GameplayStatics.set_global_time_dilation(G["world"], 0.0001)
    yield from frames(2)
    c = centre()
    for pitch, n in ((8, 96), (-22, 72), (40, 72)):
        for k in range(n):
            y, p = math.radians(360.0 * k / n), math.radians(pitch)
            loc = unreal.Vector(c.x + dist * math.cos(p) * math.cos(y), c.y + dist * math.cos(p) * math.sin(y), c.z + dist * math.sin(p))
            if under:
                loc.z = min(loc.z, SEA_Z - 60)
            look(loc, c)
            shoot(seg)
            yield
    unreal.GameplayStatics.set_global_time_dilation(G["world"], 1.0)


def mount():
    # stand her beside the dragon's shoulder (its right side is actor +Y), facing it, then press E
    d, r = G["dragon"], G["rider"]
    t = d.get_actor_transform()
    spot = t.transform_location(unreal.Vector(60, 420, 0))
    spot.z = r.get_actor_location().z if abs(r.get_actor_location().z - d.get_actor_location().z) < 400 else d.get_actor_location().z
    r.set_actor_location(spot, False, True)
    v = d.get_actor_location() - spot
    r.set_actor_rotation(unreal.Rotator(0, 0, math.degrees(math.atan2(v.y, v.x))), True)
    yield from frames(40)
    log["mount_from"] = [round(x) for x in r.get_actor_location().to_tuple()]
    log["mount_dist"] = round(math.dist(r.get_actor_location().to_tuple(), d.get_actor_location().to_tuple()))
    G["pc"].toggle_dragon()
    anim = r.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    log["mount_started"] = bool(anim.is_ride_transition_active()) if hasattr(anim, "is_ride_transition_active") else None
    for i in range(900):
        if G["pc"].is_controlling_dragon() and i > 10:
            break
        if i in (60, 300) and not G["pc"].is_controlling_dragon():
            G["pc"].toggle_dragon()
        yield
    else:
        log["mount_fail"] = {"rider_mode": str(r.get_component_by_class(unreal.CharacterMovementComponent).movement_mode),
                             "dist": round(math.dist(r.get_actor_location().to_tuple(), d.get_actor_location().to_tuple())),
                             "transition": bool(anim.is_ride_transition_active()) if hasattr(anim, "is_ride_transition_active") else None}
        raise AssertionError("mount did not finish")
    yield from frames(45)


def script():
    for _ in range(3000):
        w = ues.get_game_world()
        pc = unreal.GameplayStatics.get_player_controller(w, 0) if w else None
        pawn = pc.get_controlled_pawn() if pc else None
        if pawn and pawn.get_component_by_class(unreal.ScalebornRiderAnimationComponent):
            break
        yield
    G.update(world=w, pc=pc, rider=pawn)
    G["dragon"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ScalebornDragon")[0]
    G["cam"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewCam")[0]
    cap = G["cam"].capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(w, W, H, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("fov_angle", 50.0)
    cap.set_editor_property("always_persist_rendering_state", True)
    G.update(cap=cap, rt=rt)
    yield from frames(120)
    yield from mount()
    log["mounted"] = bool(G["pc"].is_controlling_dragon())
    d = G["dragon"]
    mv = d.get_component_by_class(unreal.CharacterMovementComponent)
    log["anim_class"] = d.get_component_by_class(unreal.SkeletalMeshComponent).get_anim_instance().get_class().get_name()
    # into the bay
    d.set_actor_location_and_rotation(START, unreal.Rotator(0, 0, START_YAW), False, True)
    mv.set_movement_mode(unreal.MovementMode.MOVE_SWIMMING)
    for _ in range(150):           # settle at the float line
        G["cap"].capture_scene()
        yield
    sample("settled", 0)
    yield from drive("surf_idle", 90, 0.0, cam=(80, 1500, 220))
    yield from drive("surf_slow", 150, 0.35, cam=(75, 1400, 200))
    yield from drive("surf_fast", 150, 1.0, cam=(70, 1700, 260))
    yield from drive("surf_turn", 180, 1.0, steer=45.0, cam=(60, 1800, 450))
    yield from orbit360("turn_surf", 1500, False)
    yield from drive("dive", 120, 0.7, keys=("LeftControl",), cam=(90, 1500, -120), under=True)
    yield from drive("under", 240, 1.0, steer=0.0, cam=(70, 1500, 0), under=True)
    yield from drive("under", 150, 1.0, steer=40.0, cam=(70, 1500, 0), under=True)
    yield from orbit360("turn_under", 1400, True)
    yield from drive("glide_down", 120, 0.0, keys=("LeftControl",), cam=(90, 1500, 0), under=True)
    yield from drive("rise", 150, 0.6, keys=("SpaceBar",), cam=(90, 1600, 0), under=False)
    yield from drive("rise", 60, 0.0, cam=(90, 1600, 200))


def finish():
    if G["pending"]:
        unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, G["pending"])
    open(os.path.join(OUT, "swim_log.json"), "w").write(json.dumps(log, indent=1, default=str))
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
