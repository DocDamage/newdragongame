"""Record review frames of Scarlett's sand slide in the Ashen Wastes (PIE on LV_PirateBeach).

Run with the full editor and a fixed step:
  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/record_sand_slide.py" -UseFixedTimeStep -FPS=30
Frames: Saved/Review/SandSlide/frames/slide_NNNN.png (chase camera, then time frozen mid-slide for a 360-degree
turnaround at three heights, then the rest of the slide). Log: Saved/Review/SandSlide/slide_log.json
"""
import json
import math
import os

import unreal

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/SandSlide/frames"
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith(".png") and f.startswith({"beach": "beach_", "volcano": "volcano_"}.get(os.environ.get("SCALEBORN_SLIDE_AREA"), "") + "slide_"):
        os.remove(os.path.join(OUT, f))
W, H = 1280, 720
DESERT = unreal.Vector(0, 116500, 1050)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
cam_ed = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
cam_ed.tags = ["ReviewCam"]
les.editor_request_begin_play()
log = {"errors": []}
G = {}
AREA = os.environ.get("SCALEBORN_SLIDE_AREA", "desert")  # desert (Ashen Wastes) or beach (Pirate Beach dunes)
PREFIX = {"beach": "beach_", "volcano": "volcano_"}.get(AREA, "")
if AREA == "volcano":
    DESERT = unreal.Vector(194000, 10400, 0)  # ash slopes just north of the Dragon Cave


def frames(n):
    for _ in range(n):
        yield


def trace(x, y):
    hit = unreal.SystemLibrary.line_trace_single(G["world"], unreal.Vector(x, y, 60000), unreal.Vector(x, y, -60000),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [G["rider"]],
                                                 unreal.DrawDebugTrace.NONE, True)
    t = hit.to_tuple() if hit else None
    if not t or not t[0]:
        return None
    return {"loc": t[4], "normal": t[7], "phys": t[8].get_name() if t[8] else None}


def find_slope(center, radius, step):
    best = None
    n = int(radius // step)
    for i in range(-n, n + 1):
        for j in range(-n, n + 1):
            x, y = center.x + i * step, center.y + j * step
            h = trace(x, y)
            if not h or h["phys"] != "PhyMat_Sand":
                continue
            angle = math.degrees(math.acos(max(-1, min(1, h["normal"].z))))
            if not 22 <= angle <= 36:
                continue
            down = unreal.Vector(h["normal"].x, h["normal"].y, 0).normal()
            ok, last = True, h["loc"].z
            for k in range(1, 9):  # 24 m of falling sand ahead
                p = trace(x + down.x * 300 * k, y + down.y * 300 * k)
                if not p or p["phys"] != "PhyMat_Sand" or p["loc"].z > last - 30:
                    ok = False
                    break
                last = p["loc"].z
            if ok and (best is None or h["loc"].z - last > best[3]):
                best = (h, down, angle, h["loc"].z - last)
    return best


class Recorder:
    def __init__(self):
        self.n, self.pending = 0, None

    def shoot(self, yaw, pitch, dist=520):
        if self.pending:
            unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, self.pending)
        c = G["rider"].get_actor_location() + unreal.Vector(0, 0, 10)
        y, p = math.radians(yaw), math.radians(pitch)
        loc = unreal.Vector(c.x + dist * math.cos(p) * math.cos(y), c.y + dist * math.cos(p) * math.sin(y), c.z + dist * math.sin(p))
        G["cam"].set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, c), False, False)
        G["cap"].capture_scene()
        self.pending = f"{PREFIX}slide_{self.n:04d}.png"
        self.n += 1

    def flush(self):
        if self.pending:
            unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, self.pending)
            self.pending = None


def script():
    for _ in range(3000):
        w = ues.get_game_world()
        pc = unreal.GameplayStatics.get_player_controller(w, 0) if w else None
        pawn = pc.get_controlled_pawn() if pc else None
        if pawn and pawn.get_component_by_class(unreal.ScalebornSandSlideComponent):
            break
        yield
    G.update(world=w, pc=pc, rider=pawn)
    G["slide"] = pawn.get_component_by_class(unreal.ScalebornSandSlideComponent)
    G["logic"] = G["slide"].get_slide_logic()
    G["cam"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewCam")[0]
    cap = G["cam"].capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(w, W, H, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("always_persist_rendering_state", True)
    cap.set_editor_property("fov_angle", 50.0)
    G.update(cap=cap, rt=rt)
    unreal.SystemLibrary.execute_console_command(w, "DisableAllScreenMessages", None)
    pawn.set_editor_property("can_be_damaged", False)
    move = pawn.get_component_by_class(unreal.CharacterMovementComponent)

    if AREA == "beach":
        best = find_slope(unreal.Vector(0, 0, 0), 48000, 800)
    else:
        move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        # Volcano Land only streams in once the player is past ~202 km north; fly there, then come back to the slope.
        stream_at = unreal.Vector(230000, 0, 0) if AREA == "volcano" else DESERT
        pawn.set_actor_location(stream_at + unreal.Vector(0, 0, 15000), False, True)
        regions = unreal.GameplayStatics.get_all_actors_of_class(G["world"], unreal.ScalebornFabRegions)
        # Streaming runs in wall-clock time; with a fixed step a frame count can run out first.
        from time import monotonic
        deadline = monotonic() + 1500
        while monotonic() < deadline:
            move.velocity = unreal.Vector(0, 0, 0)
            if AREA == "volcano":
                if regions and regions[0].is_region_visible("VolcanoLand"):
                    break
            else:
                h = trace(DESERT.x, DESERT.y)
                if h and h["phys"] == "PhyMat_Sand":
                    break
            yield
        else:
            raise AssertionError(f"{AREA} never streamed in")
        yield from frames(300 if AREA == "volcano" else 90)
        best = None
        # Stay well inside the desert: past ~30 km south its edge drops to the sea.
        for radius, step in ((12000, 400), (22000, 600)):
            best = find_slope(DESERT, radius, step)
            if best:
                break
    assert best, "no sand slope"
    top, down, angle, drop = best
    log["slope"] = {"angle": round(angle, 1), "drop_24m": round(drop), "at": [round(top["loc"].x), round(top["loc"].y)]}
    yaw = math.degrees(math.atan2(down.y, down.x))
    start = top["loc"] - down * 150 + unreal.Vector(0, 0, 140)
    move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    pawn.set_actor_location_and_rotation(start, unreal.Rotator(0, 0, yaw), False, True)
    for _ in range(300):
        pc.set_control_rotation(unreal.Rotator(0, -15, yaw))
        if move.is_moving_on_ground():
            break
        yield
    rec = Recorder()
    for _ in range(150):  # warm the capture (exposure, streaming)
        rec.shoot(yaw + 150, 12)
        yield
    rec.n, rec.pending = 0, None
    for f in os.listdir(OUT):
        if f.startswith(PREFIX + "slide_"):
            os.remove(os.path.join(OUT, f))

    pc.simulate_key("W", True)
    slid = 0
    after = None
    samples = []
    for i in range(600):
        pc.set_control_rotation(unreal.Rotator(0, -15, yaw))
        if i % 15 == 0:
            pc.simulate_key("W", True)
        sliding = bool(G["logic"].get_editor_property("sliding"))
        anim = pawn.mesh.get_anim_instance()
        mont = anim.get_current_active_montage() if anim else None
        if i % 6 == 0:
            samples.append({"f": i, "sliding": sliding, "speed": round(pawn.get_velocity().length()),
                            "montage": mont.get_name() if mont else None,
                            "clip": (mont.get_editor_property("slot_anim_tracks")[0].anim_track.anim_segments[0].get_editor_property("anim_reference").get_name()
                                     if mont and mont.get_editor_property("slot_anim_tracks") else None),
                            "mode": str(move.movement_mode).split(".")[-1].split(":")[0],
                            "pitch": round(pawn.get_actor_rotation().pitch, 1)})
        # Chase from behind and to the side, easing round to a three-quarter front view.
        rec.shoot(yaw + 150 - min(i, 90) * 0.5, 12)
        if sliding:
            slid += 1
        if slid == 30:
            yield
            unreal.GameplayStatics.set_global_time_dilation(G["world"], 0.0001)
            yield
            for pitch, n in ((12, 96), (55, 72), (-5, 72)):
                for k in range(n):
                    rec.shoot(yaw + 360.0 * k / n, pitch, 420)
                    yield
            unreal.GameplayStatics.set_global_time_dilation(G["world"], 1.0)
            slid += 1
        if slid > 30 and not sliding:
            after = (after or 0) + 1
            if after > 45:
                break
        yield
    pc.simulate_key("W", False)
    rec.flush()
    log["frames"] = rec.n
    log["slid_frames"] = slid
    log["samples"] = samples


def finish():
    open(os.path.join(os.path.dirname(OUT), PREFIX + "slide_log.json"), "w").write(json.dumps(log, indent=1, default=str))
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
