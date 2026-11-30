"""PIE test of the Southeast Coast snow: snow layer, footprints, snow slide. Writes Saved/snow_test.json and
screenshots in Saved/Review/Snow."""
import json
import math
from pathlib import Path
import shutil
from time import monotonic
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
shots = project / "Saved" / "Review" / "Snow"
shots.mkdir(parents=True, exist_ok=True)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
SE = unreal.Vector(-172000, 192000, 0)
SNOW = unreal.ScalebornSnowLibrary
out = {}


def until(cond, why, timeout):
    end = monotonic() + timeout
    while not cond():
        assert monotonic() < end, why() if callable(why) else why
        yield


def wait(s):
    end = monotonic() + s
    while monotonic() < end:
        yield


def run():
    assert level_editor.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    level_editor.editor_request_begin_play()
    yield from until(editor.get_game_world, "no PIE", 120)
    world = editor.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: pc.get_controlled_pawn(), "no pawn", 60)
    hero = pc.get_controlled_pawn()
    hero.set_editor_property("can_be_damaged", False)
    move = hero.get_component_by_class(unreal.CharacterMovementComponent)
    yield from wait(3)
    move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    hero.set_actor_location(SE + unreal.Vector(0, 0, 9000), False, True)

    def snowed():
        move.velocity = unreal.Vector(0, 0, 0)
        return bool(unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornSnowed"))
    yield from until(snowed, "the Southeast Coast never got snowed", 900)
    yield from wait(5)
    layers = 0
    for actor in unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornSnowed"):
        layers += sum(1 for c in actor.get_components_by_class(unreal.StaticMeshComponent) if c.component_has_tag("ScalebornSnowLayer"))
    out["snowed"] = {"passed": layers > 0, "snow_layers": layers}

    def trace(x, y):
        hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 30000), unreal.Vector(x, y, -5000),
                                                     unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [hero], unreal.DrawDebugTrace.NONE, True)
        t = hit.to_tuple() if hit else None
        return t if t and t[0] else None

    # Coverage and candidate spots.
    flat, slopes, counts = [], [], {"snow": 0, "edge": 0, "clear": 0}
    for i in range(-40, 41):
        for j in range(-40, 41):
            x, y = SE.x + i * 400, SE.y + j * 400
            t = trace(x, y)
            if not t or t[4].z < 250:
                continue
            a = SNOW.get_snow_amount(world, t[4])
            counts["snow" if a > .9 else "edge" if a > .1 else "clear"] += 1
            phys = t[8].get_name() if t[8] else None
            ang = math.degrees(math.acos(max(-1, min(1, t[7].z))))
            if phys == "PM_SB_Snow" and a > .95 and ang < 8:
                flat.append((x, y, t[4].z))
            if phys == "PM_SB_Snow" and a > .95 and 20 <= ang <= 36:
                slopes.append((x, y, t[4], t[7], ang))
        yield
    out["coverage"] = counts
    assert flat, "no flat snow found"

    def shot(name):
        folder = project / "Saved" / "Screenshots"
        before = {p: p.stat().st_mtime for p in folder.rglob("*.png")} if folder.exists() else {}
        unreal.SystemLibrary.execute_console_command(world, "HighResShot 1600x900", None)
        end = monotonic() + 30
        while True:
            fresh = [p for p in folder.rglob("*.png") if before.get(p) != p.stat().st_mtime] if folder.exists() else []
            if fresh or monotonic() > end:
                break
            yield
        if fresh:
            shutil.copy(max(fresh, key=lambda p: p.stat().st_mtime), shots / f"{name}.png")

    # Walk through flat snow and count prints.
    x, y, z = flat[len(flat) // 2]
    move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    hero.set_actor_location(unreal.Vector(x, y, z + 150), False, True)
    yield from until(move.is_moving_on_ground, "never landed in the snow", 10)
    tracks = hero.get_component_by_class(unreal.ScalebornSnowTracksComponent)
    yield from until(lambda: hero.get_component_by_class(unreal.ScalebornSnowTracksComponent), "no tracks component", 10)
    tracks = hero.get_component_by_class(unreal.ScalebornSnowTracksComponent)
    yaw = 0
    pc.set_control_rotation(unreal.Rotator(0, -20, yaw))
    pc.simulate_key("W", True)
    t0 = monotonic()
    while monotonic() - t0 < 4:
        if int((monotonic() - t0) * 2) != int((monotonic() - t0 - .05) * 2):
            pc.simulate_key("W", True)
        yield
    pc.simulate_key("W", False)
    yield from wait(1)
    prints = tracks.get_track_count()
    out["footprints"] = {"passed": prints >= 6, "prints": prints, "snowfall": None}
    # Look back at the trail, then straight down on it.
    loc = hero.get_actor_location()
    pc.set_control_rotation(unreal.Rotator(0, -35, 180))
    yield from wait(1.5)
    yield from shot("footprints")
    pc.set_control_rotation(unreal.Rotator(0, -75, 180))
    yield from wait(1.5)
    yield from shot("footprints_down")
    pc.set_control_rotation(unreal.Rotator(0, -10, 200))
    yield from wait(1)
    yield from shot("snowfield")

    # Slide down a snowy slope.
    if slopes:
        best = None
        for sx, sy, p, n, ang in slopes:
            down = unreal.Vector(n.x, n.y, 0).normal()
            run_ok = 0
            for k in range(1, 6):
                t = trace(sx + down.x * 300 * k, sy + down.y * 300 * k)
                if not t or (t[8].get_name() if t[8] else None) != "PM_SB_Snow" or SNOW.get_snow_amount(world, t[4]) < .6:
                    break
                run_ok = k
            if run_ok >= 4 and (best is None or abs(ang - 28) < abs(best[4] - 28)):
                best = (sx, sy, p, n, ang)
        if best:
            sx, sy, p, n, ang = best
            down = unreal.Vector(n.x, n.y, 0).normal()
            yaw = math.degrees(math.atan2(down.y, down.x))
            hero.set_actor_location_and_rotation(p - down * 150 + unreal.Vector(0, 0, 140), unreal.Rotator(0, 0, yaw), False, True)
            yield from until(move.is_moving_on_ground, "never landed on the slope", 10)
            yield from wait(.5)
            slide = hero.get_component_by_class(unreal.ScalebornSandSlideComponent)
            pc.set_control_rotation(unreal.Rotator(0, -15, yaw))
            pc.simulate_key("W", True)
            t0, slid, top, grooves0 = monotonic(), 0.0, 0.0, tracks.get_track_count()
            last = monotonic()
            took = False
            while monotonic() - t0 < 7:
                now = monotonic()
                pc.set_control_rotation(unreal.Rotator(0, -15, yaw))
                if slide.is_sliding():
                    slid += now - last
                    top = max(top, hero.get_velocity().length())
                    if slid > .8 and not took:
                        took = True
                        yield from shot("snow_slide")
                last = now
                yield
            pc.simulate_key("W", False)
            out["slide"] = {"passed": slid > .5, "slope": round(ang, 1), "slide_s": round(slid, 2), "max_speed": round(top),
                            "grooves": tracks.get_track_count() - grooves0}
        else:
            out["slide"] = {"passed": False, "why": f"no long snowy slope ({len(slopes)} candidates)"}
    else:
        out["slide"] = {"passed": False, "why": "no snowy slopes"}

    # Overview of the island from the north-west, high up.
    move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    hero.set_actor_location(SE + unreal.Vector(19000, -9000, 9000), False, True)
    pc.set_control_rotation(unreal.Rotator(0, -24, -150))
    yield from wait(4)
    yield from shot("overview")


seq = run()


def step(_):
    try:
        next(seq)
        return
    except StopIteration:
        out["passed"] = all(v.get("passed", True) for v in out.values() if isinstance(v, dict))
    except Exception:
        out["passed"] = False
        out["error"] = traceback.format_exc()
    (project / "Saved" / "snow_test.json").write_text(json.dumps(out, indent=1, default=str), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(h)
    level_editor.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
h = unreal.register_slate_post_tick_callback(step)
