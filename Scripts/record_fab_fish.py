"""Record the Fab fish in PIE on LV_PirateBeach (after setup_fab_fish.py).

Run with the full editor and a fixed step:
  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/record_fab_fish.py" -UseFixedTimeStep -FPS=30
Segments (Saved/Review/fabfish_rec/<segment>_NNNN.png, log fab_fish_log.json):
  pond_bank   Scarlett walks to the pond's edge: the koi come to her; guppies under the surface
  pond_under  underwater in the pond: barb school, goldfish rooting on the bottom, the arapaima
  gulp        the arapaima rises and gulps air at the surface
  jump        the arapaima leaps clear of the water, splashing out and back in
  hook        a koi is hooked (Caught, Caught_Loop fighting the line), reeled out onto the bank and flops
  turn_pond   time frozen, 360 orbit of the pond fish
  reef        reef fish close to the rocks in the inner bay
  seahorses   the seahorses near the bottom by the pier
  sea         underwater in the bay: Scarlett swims out; the shark circles her at a distance; the instanced trout
              school flees from the shark
  turn_shark  time frozen, 360 orbit of a shark
"""
import unreal, json, math, os

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fabfish_rec"
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith(".png"):
        os.remove(os.path.join(OUT, f))
W, H = 1280, 720
BASIN = json.load(open(r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish/pond_basin.json"))
POND_Z = BASIN["level"] - 25.0
SEA_Z = 178.0
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
cam_ed = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
cam_ed.tags = ["ReviewCam"]
hook_ed = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, -30000))
hook_ed.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
hook_ed.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Sphere"))
hook_ed.set_actor_scale3d(unreal.Vector(0.04, 0.04, 0.04))
hook_ed.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
hook_ed.tags = ["ReviewHook"]
les.editor_request_begin_play()

log = {"errors": [], "samples": [], "events": []}
G = {"n": {}, "pending": None}


def frames(n):
    for _ in range(n):
        yield


def look(loc, tgt):
    G["cam"].set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, tgt), False, False)


def orbit(c, d, yaw, pitch):
    y, p = math.radians(yaw), math.radians(pitch)
    return unreal.Vector(c.x + d * math.cos(p) * math.cos(y), c.y + d * math.cos(p) * math.sin(y), c.z + d * math.sin(p))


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


def under(loc, surface):
    loc.z = min(loc.z, surface - 35)
    return loc


def sample(seg, grp, extra=None):
    d = {"seg": seg, "t": round(unreal.GameplayStatics.get_time_seconds(G["world"]), 2), "group": grp.get_actor_label(),
         "states": sorted(set(grp.get_fish_state_name(i) for i in range(grp.get_fish_count()))),
         "clips": sorted(set(grp.get_fish_clip_name(i) for i in range(grp.get_fish_count())))[:4],
         "center": [round(v) for v in (grp.get_group_center().x, grp.get_group_center().y, grp.get_group_center().z)],
         "radius": round(grp.get_group_radius()), "panic": round(grp.get_average_panic(), 2)}
    if extra:
        d.update(extra)
    log["samples"].append(d)


def script():
    for _ in range(3000):
        w = ues.get_game_world()
        pc = unreal.GameplayStatics.get_player_controller(w, 0) if w else None
        if pc and pc.get_controlled_pawn():
            break
        yield
    G.update(world=w, pc=pc, rider=pc.get_controlled_pawn())
    groups = {g.get_actor_label(): g for g in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.ScalebornFishGroup)}
    schools = {s.get_actor_label(): s for s in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.ScalebornFishSchool)}
    log["groups"] = {k: g.get_fish_count() for k, g in groups.items()}
    assert "FabFish_Pond_Koi" in groups, "fish groups missing: " + str(list(groups))
    G["cam"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewCam")[0]
    G["hook"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewHook")[0]
    cap = G["cam"].capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(w, W, H, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("fov_angle", 55.0)
    G.update(cap=cap, rt=rt)
    koi, guppy, barb, gold, ara = (groups[k] for k in ("FabFish_Pond_Koi", "FabFish_Pond_Guppy", "FabFish_Pond_JavaBarb",
                                                       "FabFish_Pond_Goldfish", "FabFish_Pond_Arapaima"))
    shark = groups["FabFish_Sea_Shark"]
    cx, cy = BASIN["centre"]
    pond_c = unreal.Vector(cx, cy, POND_Z - 120)
    rider = G["rider"]

    # --- pond_bank: Scarlett stands at the edge nearest the koi; they come and beg
    xs = [p[0] for p in BASIN["outline"]]; ys = [p[1] for p in BASIN["outline"]]
    edge = min(BASIN["outline"], key=lambda p: (p[0] - koi.get_group_center().x) ** 2 + (p[1] - koi.get_group_center().y) ** 2)
    out = unreal.Vector(edge[0] - cx, edge[1] - cy, 0); n = max(out.length(), 1.0); out = unreal.Vector(out.x / n, out.y / n, 0)
    # stand on dry ground: walk out from the basin's edge until the ground is clearly above the water line
    stand = unreal.Vector(edge[0] + out.x * 250, edge[1] + out.y * 250, POND_Z + 400)
    for dd in range(150, 3000, 50):
        px, py = edge[0] + out.x * dd, edge[1] + out.y * dd
        hit = unreal.SystemLibrary.line_trace_single(w, unreal.Vector(px, py, POND_Z + 3000), unreal.Vector(px, py, POND_Z - 3000),
                                                    unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [rider], unreal.DrawDebugTrace.NONE, True)
        if hit and hit.to_tuple()[4].z > POND_Z + 40:
            stand = unreal.Vector(px, py, hit.to_tuple()[4].z + 120)
            log["bank_ground"] = [px, py, hit.to_tuple()[4].z, dd]
            break
    rider.set_actor_location(stand, False, True)
    yield from frames(60)
    log["bank"] = [stand.x, stand.y, rider.get_actor_location().z]
    # the koi take a while to cross the pond: let them swim 20 s unfilmed, then film them arriving from above
    # (a steep view: at grazing angles the pond surface only reflects the sky)
    for i in range(600):
        if i % 60 == 0:
            k = koi.get_group_center(); rl = rider.get_actor_location()
            sample("pond_bank", koi, {"koi_to_scarlett": round(math.dist((k.x, k.y), (rl.x, rl.y))), "warmup": True})
        yield
    for i in range(780):
        k = koi.get_group_center()
        rl = rider.get_actor_location()
        mid = unreal.Vector(k.x * 0.6 + rl.x * 0.4, k.y * 0.6 + rl.y * 0.4, POND_Z - 30)
        span = math.dist((k.x, k.y), (rl.x, rl.y))
        cam = unreal.Vector(mid.x + out.x * 200 - out.y * (250 + span * 0.35), mid.y + out.y * 200 + out.x * (250 + span * 0.35), POND_Z + 320 + span * 0.45)
        look(cam, mid)
        if i >= 20:
            shoot("pond_bank")
        else:
            cap.capture_scene()
        if i % 20 == 0:
            d = math.dist((k.x, k.y), (rl.x, rl.y))
            sample("pond_bank", koi, {"koi_to_scarlett": round(d), "scarlett": [round(rl.x), round(rl.y), round(rl.z)],
                                      "koi": [[round(koi.get_fish_location(j).x), round(koi.get_fish_location(j).y)] for j in range(3)],
                                      "koi_states": [koi.get_fish_state_name(j) for j in range(3)]})
        yield
    # Scarlett away from the pond for the rest
    rider.set_actor_location(unreal.Vector(-9600, -8500, 450), False, True)

    # --- pond_under: underwater orbit through the pond
    for i in range(300):
        tgt = barb.get_group_center() if i < 150 else gold.get_group_center()
        loc = under(orbit(tgt, 450 if i < 150 else 300, 30 + i * 0.6, 8), POND_Z)
        look(loc, tgt)
        if i >= 20:
            shoot("pond_under")
        else:
            cap.capture_scene()
        if i % 30 == 0:
            for g in (barb, gold, guppy):
                sample("pond_under", g)
        yield

    # --- gulp: arapaima rises for air
    ara.gulp_now(0)
    for i in range(330):
        f = ara.get_fish_location(0)
        loc = under(orbit(f, 900, 200 + i * 0.3, 4), POND_Z)
        look(loc, f)
        shoot("gulp")
        if i % 15 == 0:
            log["events"].append({"seg": "gulp", "i": i, "state": ara.get_fish_state_name(0), "clip": ara.get_fish_clip_name(0), "z": round(f.z)})
        if ara.get_fish_state_name(0) == "Swim" and i > 60:
            break
        yield

    # --- jump: arapaima leaps (filmed from the bank, above the water)
    ara.jump_now(0)
    f0 = ara.get_fish_location(0)
    for i in range(150):
        f = ara.get_fish_location(0)
        loc = orbit(unreal.Vector(f0.x, f0.y, POND_Z), 1500, 120, 18)
        loc.z = max(loc.z, POND_Z + 250)
        look(loc, unreal.Vector(f.x, f.y, max(f.z, POND_Z)))
        shoot("jump")
        if i % 5 == 0:
            log["events"].append({"seg": "jump", "i": i, "state": ara.get_fish_state_name(0), "z": round(f.z)})
        yield

    # --- hook: a koi on the line, reeled onto the bank, released to flop
    kidx = koi.find_nearest_fish(unreal.Vector(edge[0], edge[1], POND_Z))
    kf = koi.get_fish_location(kidx)
    hook = G["hook"]
    hook.set_actor_location(unreal.Vector(kf.x, kf.y, kf.z + 20), False, True)
    koi.hook_fish(kidx, hook.root_component)
    bank = unreal.Vector(edge[0] + out.x * 200, edge[1] + out.y * 200, 0)
    for i in range(330):
        kf = koi.get_fish_location(kidx)
        hl = hook.get_actor_location()
        if 60 <= i < 200:      # reel in towards the bank and up out of the water
            t = (i - 60) / 140.0
            tgt = unreal.Vector(kf.x + (bank.x - kf.x) * 0.03, kf.y + (bank.y - kf.y) * 0.03, POND_Z - 60 + t * 260)
            hook.set_actor_location(tgt, False, True)
        if i == 200:
            koi.release_fish(kidx)
        cam = unreal.Vector(bank.x - out.y * 600 + out.x * 200, bank.y + out.x * 600 + out.y * 200, POND_Z + 260)
        look(cam, kf)
        shoot("hook")
        if i % 10 == 0:
            log["events"].append({"seg": "hook", "i": i, "state": koi.get_fish_state_name(kidx), "clip": koi.get_fish_clip_name(kidx),
                                  "fish": [round(kf.x), round(kf.y), round(kf.z)]})
        yield

    # --- turn_pond: frozen, orbit the barbs/guppies/koi in the pond
    unreal.GameplayStatics.set_global_time_dilation(w, 0.0001)
    yield from frames(2)
    c = barb.get_group_center()
    for pitch, n, d in ((5, 96, 500), (-30, 72, 500), (60, 72, 900)):
        for k in range(n):
            loc = orbit(c, d, 360.0 * k / n, pitch)
            if pitch < 50:
                loc = under(loc, POND_Z)
            look(loc, c)
            shoot("turn_pond")
            yield
    unreal.GameplayStatics.set_global_time_dilation(w, 1.0)
    yield from frames(2)

    # --- sea: Scarlett swims out to the shark patrol
    sc = shark.get_group_center()
    rider.set_actor_location(unreal.Vector(sc.x + 1800, sc.y + 400, 120), False, True)
    trout = schools.get("FishSchool_BayMouth") or list(schools.values())[0]
    for i in range(420):
        rl = rider.get_actor_location()
        sf = shark.get_fish_location(0)
        if i < 220:
            v = sf - rl; dd = max(math.hypot(v.x, v.y), 1.0)
            rider.add_movement_input(unreal.Vector(v.x / dd, v.y / dd, 0), 0.6, False)
        mid = unreal.Vector((rl.x + sf.x) / 2, (rl.y + sf.y) / 2, min(sf.z, SEA_Z - 120))
        loc = under(orbit(mid, max(1400, math.dist((rl.x, rl.y), (sf.x, sf.y)) * 0.9 + 800), 250, 4), SEA_Z)
        look(loc, mid)
        if i >= 20:
            shoot("sea")
        else:
            cap.capture_scene()
        if i % 15 == 0:
            sample("sea", shark, {"shark_to_scarlett": round(math.dist((rl.x, rl.y, rl.z), (sf.x, sf.y, sf.z))),
                                  "trout_panic": round(trout.get_average_panic(), 2) if trout else None})
        yield

    # --- reef fish by the rocks, seahorses by the pier (close, underwater)
    reef = groups.get("FabFish_Sea_ReefFish")
    horses = schools.get("FabFish_Sea_Seahorses")
    rider.set_actor_location(unreal.Vector(-9600, -8500, 450), False, True)
    for seg, getc, d in (("reef", lambda: reef.get_group_center(), 450), ("seahorses", lambda: horses.get_school_center(), 90)):
        for i in range(200):
            c = getc()
            look(under(orbit(c, d, 40 + i * 0.6, 6), SEA_Z), c)
            if i >= 20:
                shoot(seg)
            else:
                cap.capture_scene()
            yield

    # --- turn_shark
    unreal.GameplayStatics.set_global_time_dilation(w, 0.0001)
    yield from frames(2)
    sf = shark.get_fish_location(0)
    for pitch, n, d in ((5, 96, 650), (-25, 72, 650), (40, 72, 900)):
        for k in range(n):
            look(under(orbit(sf, d, 360.0 * k / n, pitch), SEA_Z), sf)
            shoot("turn_shark")
            yield
    unreal.GameplayStatics.set_global_time_dilation(w, 1.0)
    flush()
    log["stats"] = {k: [round(v, 2) for v in (g.get_stats().x, g.get_stats().y, g.get_stats().z)] for k, g in groups.items()}


def finish():
    flush()
    open(os.path.join(OUT, "fab_fish_log.json"), "w").write(json.dumps(log, indent=1, default=str))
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
