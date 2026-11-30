"""Record review frames of the Southeast Coast snow (PIE on LV_PirateBeach, fixed step, scene capture, no HUD).

  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/record_snow.py" -UseFixedTimeStep -FPS=30
SCALEBORN_SNOW_SEGMENTS = comma list of: island, prints, walk, slide (default all).
Frames: Saved/Review/Snow/frames/<segment>_NNNN.png, log: Saved/Review/Snow/snow_log.json
"""
import json
import math
import os

import unreal

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/Snow/frames"
SEGMENTS = os.environ.get("SCALEBORN_SNOW_SEGMENTS", "island,prints,walk,slide").split(",")
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith(".png") and f.split("_")[0] in SEGMENTS:
        os.remove(os.path.join(OUT, f))
W, H = 1280, 720
SE = unreal.Vector(-172000, 192000, 0)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
cam_ed = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
cam_ed.tags = ["ReviewCam"]
les.editor_request_begin_play()
log = {"errors": [], "segments": {}}
G = {}


def frames(n):
    for _ in range(n):
        yield


def trace(x, y):
    hit = unreal.SystemLibrary.line_trace_single(G["world"], unreal.Vector(x, y, 30000), unreal.Vector(x, y, -5000),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [G["hero"]],
                                                 unreal.DrawDebugTrace.NONE, True)
    t = hit.to_tuple() if hit else None
    return t if t and t[0] else None


class Recorder:
    def __init__(self, seg):
        self.seg, self.n, self.pending = seg, 0, None

    def shoot_at(self, loc, target):
        if self.pending:
            unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, self.pending)
        G["cam"].set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, target), False, False)
        G["cap"].capture_scene()
        self.pending = f"{self.seg}_{self.n:04d}.png"
        self.n += 1

    def orbit(self, c, yaw, pitch, dist):
        y, p = math.radians(yaw), math.radians(pitch)
        self.shoot_at(unreal.Vector(c.x + dist * math.cos(p) * math.cos(y), c.y + dist * math.cos(p) * math.sin(y),
                                    c.z + dist * math.sin(p)), c)

    def flush(self):
        if self.pending:
            unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, self.pending)
            self.pending = None
        log["segments"][self.seg] = {"frames": self.n}


def walk_keys(on):
    G["pc"].simulate_key("W", on)


def script():
    for _ in range(3000):
        w = ues.get_game_world()
        pc = unreal.GameplayStatics.get_player_controller(w, 0) if w else None
        pawn = pc.get_controlled_pawn() if pc else None
        if pawn:
            break
        yield
    G.update(world=w, pc=pc, hero=pawn)
    G["cam"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewCam")[0]
    cap = G["cam"].capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(w, W, H, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("always_persist_rendering_state", True)
    cap.set_editor_property("fov_angle", 55.0)
    G.update(cap=cap, rt=rt)
    hero = pawn
    hero.set_editor_property("can_be_damaged", False)
    move = hero.get_component_by_class(unreal.CharacterMovementComponent)
    G["move"] = move
    yield from frames(60)
    move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    hero.set_actor_location(SE + unreal.Vector(0, 0, 9000), False, True)
    for _ in range(30000):
        move.velocity = unreal.Vector(0, 0, 0)
        if unreal.GameplayStatics.get_all_actors_with_tag(w, "ScalebornSnowed"):
            break
        yield
    yield from frames(120)

    # Spots: flat full snow, and a long snowy slope.
    flat, slopes = [], []
    for i in range(-40, 41):
        for j in range(-40, 41):
            x, y = SE.x + i * 400, SE.y + j * 400
            t = trace(x, y)
            if not t or t[4].z < 250 or not t[8] or t[8].get_name() != "PM_SB_Snow":
                continue
            a = unreal.ScalebornSnowLibrary.get_snow_amount(w, t[4])
            ang = math.degrees(math.acos(max(-1, min(1, t[7].z))))
            if a > .97 and ang < 6:
                flat.append(t[4])
            if a > .97 and 22 <= ang <= 34:
                slopes.append((t[4], t[7], ang))
    log["flat"], log["slopes"] = len(flat), len(slopes)

    if "island" in SEGMENTS:
        rec = Recorder("island")
        c = SE + unreal.Vector(-3000, 1500, 600)
        for _ in range(40):
            rec.orbit(c, 0, 35, 26000)
            yield
        rec.n, rec.pending = 0, None
        for pitch, n, dist in ((38, 150, 26000), (14, 120, 21000)):
            for k in range(n):
                rec.orbit(c, 360.0 * k / n, pitch, dist)
                yield
        rec.flush()

    # Put her down on flat snow, facing north.
    # An open spot: nothing but snow within 8 m (camera orbits around it).
    def clear(p):
        hits = unreal.SystemLibrary.sphere_overlap_actors(G["world"], p + unreal.Vector(0, 0, 350), 800,
                                                          [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2],
                                                          None, [G["hero"]]) or []
        return all(any(c.static_mesh and c.static_mesh.get_name() == "SM_SoutheastCoastTerrain"
                       for c in a.get_components_by_class(unreal.StaticMeshComponent)) for a in hits)
    open_flat = [p for p in flat if clear(p)]
    log["open_flat"] = len(open_flat)
    spot = sorted(open_flat or flat, key=lambda p: (p.x - SE.x + 6000) ** 2 + (p.y - SE.y) ** 2)[0]
    move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    hero.set_actor_location_and_rotation(spot + unreal.Vector(0, 0, 140), unreal.Rotator(0, 0, 0), False, True)
    G["pc"].set_control_rotation(unreal.Rotator(0, -15, 0))
    for _ in range(300):
        if move.is_moving_on_ground() and hero.get_component_by_class(unreal.ScalebornSnowTracksComponent):
            break
        yield
    tracks = hero.get_component_by_class(unreal.ScalebornSnowTracksComponent)
    yield from frames(30)

    if "prints" in SEGMENTS:
        rec = Recorder("prints")
        at = hero.get_actor_location() + unreal.Vector(180, 0, 0)
        fwd = unreal.Vector(1, 0, 0)
        for k, (dx, dy, kind) in enumerate(((0, -14, 0), (45, 14, 1), (90, -14, 0), (135, 14, 1))):
            tracks.stamp_at(at + unreal.Vector(dx, dy, 0), fwd, kind)
        tracks.stamp_at(at + unreal.Vector(70, 110, 0), fwd, 2)
        tracks.stamp_at(at + unreal.Vector(140, 110, 0), fwd, 2)
        ground = trace(at.x + 70, at.y + 40)
        c = ground[4] if ground else at
        for _ in range(30):
            rec.orbit(c, 180, 80, 380)
            yield
        rec.n, rec.pending = 0, None
        for pitch, n, dist in ((80, 30, 380), (35, 90, 330), (15, 90, 300)):
            for k in range(n):
                rec.orbit(c, 180 + 360.0 * k / n, pitch, dist)
                yield
        rec.flush()

    if "walk" in SEGMENTS:
        rec = Recorder("walk")
        start = hero.get_actor_location()
        walk_keys(True)
        for i in range(150):
            if i % 15 == 0:
                walk_keys(True)
            G["pc"].set_control_rotation(unreal.Rotator(0, -15, 25))
            h = hero.get_actor_location()
            rec.orbit(h + unreal.Vector(0, 0, -40), 205 - i * 0.2, 22, 520)
            yield
        walk_keys(False)
        for i in range(30):
            rec.orbit(hero.get_actor_location() + unreal.Vector(0, 0, -40), 175, 22, 520)
            yield
        # Look back along the trail from above it.
        end = hero.get_actor_location()
        mid = (start + end) * 0.5
        g = trace(mid.x, mid.y)
        mid = g[4] if g else mid
        span = max(600.0, (end - start).length())
        for k in range(150):
            rec.orbit(mid, 200 + 120.0 * k / 150, 32, span * 0.9)
            yield
        rec.flush()
        log["walk_prints"] = tracks.get_track_count()

    if "slide" in SEGMENTS and slopes:
        best = None
        for p, n, ang in slopes:
            down = unreal.Vector(n.x, n.y, 0).normal()
            ok = 0
            for k in range(1, 7):
                t = trace(p.x + down.x * 300 * k, p.y + down.y * 300 * k)
                if not t or not t[8] or t[8].get_name() != "PM_SB_Snow" or unreal.ScalebornSnowLibrary.get_snow_amount(G["world"], t[4]) < .7:
                    break
                ok = k
            if ok >= 5 and (best is None or abs(ang - 28) < abs(best[2] - 28)):
                best = (p, n, ang)
        if best:
            p, n, ang = best
            down = unreal.Vector(n.x, n.y, 0).normal()
            yaw = math.degrees(math.atan2(down.y, down.x))
            hero.set_actor_location_and_rotation(p - down * 150 + unreal.Vector(0, 0, 140), unreal.Rotator(0, 0, yaw), False, True)
            for _ in range(200):
                G["pc"].set_control_rotation(unreal.Rotator(0, -15, yaw))
                if move.is_moving_on_ground():
                    break
                yield
            yield from frames(20)
            slide = hero.get_component_by_class(unreal.ScalebornSandSlideComponent)
            rec = Recorder("slide")
            start = hero.get_actor_location()
            walk_keys(True)
            slid, after, frozen = 0, 0, False
            for i in range(400):
                G["pc"].set_control_rotation(unreal.Rotator(0, -15, yaw))
                if i % 15 == 0:
                    walk_keys(True)
                rec.orbit(hero.get_actor_location(), yaw + 150 - min(i, 90) * 0.5, 14, 520)
                if slide.is_sliding():
                    slid += 1
                if slid == 35 and not frozen:
                    frozen = True
                    yield
                    unreal.GameplayStatics.set_global_time_dilation(G["world"], 0.0001)
                    yield
                    for pitch, nn in ((14, 96), (55, 72), (-4, 72)):
                        for k in range(nn):
                            rec.orbit(hero.get_actor_location(), yaw + 360.0 * k / nn, pitch, 420)
                            yield
                    unreal.GameplayStatics.set_global_time_dilation(G["world"], 1.0)
                if frozen and not slide.is_sliding():
                    after += 1
                    if after > 40:
                        break
                yield
            walk_keys(False)
            end = hero.get_actor_location()
            mid = (start + end) * 0.5
            for k in range(120):
                rec.orbit(mid, yaw + 90 + 60.0 * k / 120, 30, max(900.0, (end - start).length() * 0.8))
                yield
            rec.flush()
            log["slide"] = {"slope": round(ang, 1), "slid_frames": slid}


def finish():
    open(os.path.join(os.path.dirname(OUT), "snow_log.json"), "w").write(json.dumps(log, indent=1, default=str))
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
