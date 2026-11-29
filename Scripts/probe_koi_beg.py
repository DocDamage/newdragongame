"""Record the Fab fish in PIE on LV_PirateBeach (after setup_fab_fish.py).

Run with the full editor and a fixed step:
  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/record_fab_fish.py" -UseFixedTimeStep -FPS=30
Segments (Saved/Review/koiprobe/<segment>_NNNN.png, log fab_fish_log.json):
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

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/koiprobe"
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
    G.update(world=w, pc=pc)
    rider = pc.get_controlled_pawn()
    koi = [g for g in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.ScalebornFishGroup) if g.get_actor_label() == "FabFish_Pond_Koi"][0]
    log["pawns"] = [[p.get_name(), p.get_class().get_name(), [round(v) for v in p.get_actor_location().to_tuple()]] for p in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Pawn)]
    log["rider"] = rider.get_name()
    rider.set_actor_location(unreal.Vector(5913.5, 4401.2, 921.5), False, True)
    log["pie_hits"] = []
    for (x, y) in ((6655, 6192), (6400, 5600), (6200, 5000), (6800, 6800)):
        for oq in (unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2):
            hits = unreal.SystemLibrary.line_trace_multi_for_objects(w, unreal.Vector(x, y, 3770), unreal.Vector(x, y, -5000), [oq], True, [koi], unreal.DrawDebugTrace.NONE, True)
            for h in hits[:5]:
                t = h.to_tuple(); comp = t[10]
                log["pie_hits"].append([x, y, str(oq)[-3:], round(t[4].z), t[9].get_name() if t[9] else "?", comp.get_name() if comp else "?",
                    str(comp.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN))[-10:] if comp else "?",
                    comp.get_class().get_name() if comp else "?"])
    for i in range(400):
        if i % 20 == 0:
            rl = rider.get_actor_location()
            mv = rider.get_editor_property("character_movement") if hasattr(rider, "character_movement") else None
            log["samples"].append({"i": i, "rider": [round(v) for v in rl.to_tuple()], "swim": bool(mv and mv.is_swimming()), "fall": bool(mv and mv.is_falling()),
                "koi": [[round(v) for v in koi.get_fish_location(j).to_tuple()] for j in range(3)],
                "tgt": [[round(v) for v in koi.get_fish_beg_target(j).to_tuple()] for j in range(3)],
                "state": [koi.get_fish_state_name(j) for j in range(3)], "panic": round(koi.get_average_panic(), 2)})
            log["pawns_now"] = [[p.get_name(), [round(v) for v in p.get_actor_location().to_tuple()]] for p in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Pawn)]
        yield
    log["stats"] = [round(v, 1) for v in koi.get_stats().to_tuple()]


def finish():
    open(os.path.join(OUT, "koi_probe.json"), "w").write(json.dumps(log, indent=1, default=str))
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
