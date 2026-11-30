"""PIE test of the DynamicDesertSlide sand slide.

SCALEBORN_SLIDE_LEVEL=desert (default): Scarlett on LV_PirateBeach is sent to the Ashen Wastes, put at the top of a
sand slope and run downhill. SCALEBORN_SLIDE_LEVEL=demo: the pack's own L_Overview with its demo mannequin.
Writes Saved/sand_slide_test.json and screenshots in Saved/Review/SandSlide.
"""
import json
import math
import os
from pathlib import Path
import shutil
from time import monotonic
import traceback

import unreal

MODE = os.environ.get("SCALEBORN_SLIDE_LEVEL", "desert")
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
shots = project / "Saved" / "Review" / "SandSlide"
shots.mkdir(parents=True, exist_ok=True)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
results = {"mode": MODE}
DESERT = unreal.Vector(230000, 0, 1050) if MODE == "volcano" else unreal.Vector(0, 116500, 1050)  # volcano: ash north of the Dragon Cave


def until(condition, detail, timeout=60):
    deadline = monotonic() + timeout
    while not condition():
        if monotonic() > deadline:
            raise AssertionError(detail() if callable(detail) else detail)
        yield


def wait(seconds):
    deadline = monotonic() + seconds
    while monotonic() < deadline:
        yield


def trace(world, x, y, top=60000, bottom=-60000):
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, top), unreal.Vector(x, y, bottom),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [],
                                                 unreal.DrawDebugTrace.NONE, True)
    if not hit:
        return None
    t = hit.to_tuple()
    blocking, loc, normal, phys, actor = t[0], t[4], t[7], t[8], t[9]
    if not blocking:
        return None
    return {"loc": loc, "normal": normal, "phys": phys.get_name() if phys else None, "actor": actor}


def slope_deg(normal):
    return math.degrees(math.acos(max(-1.0, min(1.0, normal.z))))


def find_slope(world, center, radius, step):
    best = None
    n = int(radius // step)
    for i in range(-n, n + 1):
        for j in range(-n, n + 1):
            x, y = center.x + i * step, center.y + j * step
            h = trace(world, x, y)
            if not h or h["phys"] != "PhyMat_Sand":
                continue
            angle = slope_deg(h["normal"])
            if not 20 <= angle <= 38:
                continue
            down = unreal.Vector(h["normal"].x, h["normal"].y, 0)
            if down.length() < 1e-3:
                continue
            down = down.normal()
            # The run must stay on sand and keep dropping for 15 m.
            ok = True
            last_z = h["loc"].z
            for k in range(1, 6):
                p = trace(world, x + down.x * 300 * k, y + down.y * 300 * k)
                if not p or p["phys"] != "PhyMat_Sand" or p["loc"].z > last_z - 40:
                    ok = False
                    break
                last_z = p["loc"].z
            if not ok:
                continue
            score = abs(angle - 28)
            if best is None or score < best[0]:
                best = (score, h, down, angle, h["loc"].z - last_z)
    return best


def run():
    level = "/Game/DynamicDesertSlide/Level/L_Overview" if MODE == "demo" else "/Game/Maps/PirateBeach/LV_PirateBeach"
    assert level_editor.load_level(level)
    level_editor.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not open", 120)
    world = editor.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: pc and pc.get_controlled_pawn(), "no player pawn")
    hero = pc.get_controlled_pawn()
    hero.set_editor_property("can_be_damaged", False)
    move = hero.get_component_by_class(unreal.CharacterMovementComponent)
    yield from wait(3)
    slide_cls = unreal.load_class(None, "/Game/DynamicDesertSlide/BP/Slide/Comp_Slide.Comp_Slide_C")
    yield from until(lambda: hero.get_component_by_class(slide_cls), "no Comp_Slide on the player", 10)
    logic = hero.get_component_by_class(slide_cls)
    driver = hero.get_component_by_class(unreal.ScalebornSandSlideComponent)
    results["components"] = {"passed": logic is not None and (MODE == "demo" or driver is not None),
                             "hero": hero.get_class().get_name(), "driver": driver is not None}

    def shot(name):
        folder = project / "Saved" / "Screenshots"
        before = {p: p.stat().st_mtime for p in folder.rglob("*.png")} if folder.exists() else {}
        unreal.SystemLibrary.execute_console_command(world, "Shot showui", None)
        deadline = monotonic() + 20
        while True:
            fresh = [p for p in folder.rglob("*.png") if before.get(p) != p.stat().st_mtime] if folder.exists() else []
            if fresh:
                break
            if monotonic() > deadline:
                return
            yield
        shutil.copy(max(fresh, key=lambda p: p.stat().st_mtime), shots / f"{MODE}_{name}.png")

    if MODE == "demo":
        center = hero.get_actor_location()
    elif MODE == "beach":
        center = unreal.Vector(0, 0, 0)
        counts = {}
        for i in range(-30, 31):
            for j in range(-30, 31):
                h = trace(world, i * 1600, j * 1600)
                if h and h["loc"].z > 180:
                    counts[str(h["phys"])] = counts.get(str(h["phys"]), 0) + 1
            yield
        results["beach_ground"] = counts
    else:
        # Fly Scarlett over the Ashen Wastes and let the region stream in.
        move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        hero.set_actor_location(DESERT + unreal.Vector(0, 0, 15000), False, True)
        def desert_ready():
            move.velocity = unreal.Vector(0, 0, 0)
            if MODE == "volcano":
                regions = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
                results["streaming"] = regions[0].get_streaming_status("VolcanoLand") if regions else "no regions actor"
                return bool(regions) and regions[0].is_region_visible("VolcanoLand")
            h = trace(world, DESERT.x, DESERT.y)
            return h and h["phys"] == "PhyMat_Sand"
        yield from until(desert_ready, lambda: f"{MODE} never streamed in under Scarlett: {results.get('streaming')}", 900)
        if MODE == "volcano":
            yield from wait(10)
            counts = {}
            for i in range(-20, 21):
                for j in range(-20, 21):
                    h = trace(world, DESERT.x + i * 2000, DESERT.y + j * 2000)
                    key = f"{h['phys']}|{h['actor'].get_class().get_name() if h['actor'] else None}" if h else "none"
                    counts[key] = counts.get(key, 0) + 1
                yield
            results["volcano_ground"] = counts
        yield from wait(3)
        center = DESERT
    best = None
    for radius, step in (((48000, 800),) if MODE == "beach" else ((12000, 400), (40000, 800))):
        best = find_slope(world, center, radius, step)
        if best:
            break
        yield
    assert best, "no 20-38 degree sand slope found"
    _, top, down, angle, drop = best
    results["slope"] = {"angle": round(angle, 1), "drop_15m": round(drop), "at": [round(top["loc"].x), round(top["loc"].y), round(top["loc"].z)]}

    # Stand her just uphill of the slope's top, facing down it, then run.
    start = top["loc"] - down * 150 + unreal.Vector(0, 0, 140)
    yaw = math.degrees(math.atan2(down.y, down.x))
    move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    hero.set_actor_location_and_rotation(start, unreal.Rotator(0, 0, yaw), False, True)
    pc.set_control_rotation(unreal.Rotator(0, -15, yaw))
    yield from until(lambda: move.is_moving_on_ground(), "never landed on the slope", 10)
    yield from wait(0.5)
    pc.set_control_rotation(unreal.Rotator(0, -15, yaw))
    keyed = hasattr(pc, "simulate_key")  # AScalebornPlayerController; the pack's demo uses a plain controller
    if keyed:
        pc.simulate_key("W", True)

    def sliding():
        return bool(logic.get_editor_property("sliding"))

    t0 = monotonic()
    first = None
    max_speed = 0.0
    slide_time = 0.0
    last = monotonic()
    shot_taken = False
    anim_ok = None
    repress = monotonic()
    while monotonic() - t0 < 8:
        now = monotonic()
        pc.set_control_rotation(unreal.Rotator(0, -15, yaw))
        if not keyed:
            hero.add_movement_input(unreal.Vector(down.x, down.y, 0), 1.0, False)
        elif now - repress > 0.5:  # background editors sometimes drop a held simulated key
            repress = now
            pc.simulate_key("W", True)
        speed = hero.get_velocity().length()
        if sliding():
            if first is None:
                first = now - t0
            slide_time += now - last
            max_speed = max(max_speed, speed)
            if driver and anim_ok is None and slide_time > 0.4:
                anim = hero.mesh.get_anim_instance()
                anim_ok = bool(anim and anim.is_any_montage_playing())
            if not shot_taken and slide_time > 0.8:
                shot_taken = True
                yield from shot("sliding")
        elif first is not None and slide_time > 1.5:
            break
        last = now
        yield
    if keyed:
        pc.simulate_key("W", False)
    walk = move.get_editor_property("max_walk_speed")
    yield from wait(2.0)
    results["slide"] = {"passed": first is not None and slide_time > 0.5 and max_speed > 700,
                        "started_after_s": first and round(first, 2), "slide_time_s": round(slide_time, 2),
                        "max_speed": round(max_speed), "slide_anim_playing": anim_ok,
                        "max_walk_speed_after": round(move.get_editor_property("max_walk_speed")), "during_last": round(walk)}
    if driver:
        results["slide"]["passed"] = results["slide"]["passed"] and anim_ok is True
    yield from shot("after")


sequence = run()


def step(_):
    try:
        next(sequence)
        return
    except StopIteration:
        results["passed"] = all(r["passed"] for r in results.values() if isinstance(r, dict) and "passed" in r)
    except Exception:
        results["passed"] = False
        results["error"] = traceback.format_exc()
    (project / "Saved" / f"sand_slide_test_{MODE}.json").write_text(json.dumps(results, indent=2, default=str), encoding="utf-8")
    unreal.log("SAND_SLIDE_TEST " + json.dumps(results, default=str))
    unreal.unregister_slate_post_tick_callback(handle)
    level_editor.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
