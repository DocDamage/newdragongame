"""PIE probe: fly Scarlett to the Dragon Cave, let it stream, and sample what the ground around it is made of.
Writes Saved/cave_dunes_probe.json and screenshots in Saved/Review/SandSlide/cave_*.png."""
import json
import math
from pathlib import Path
import shutil
from time import monotonic
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
shots = project / "Saved" / "Review" / "SandSlide"
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
CAVE = unreal.Vector(154550, -192, 7260)
out = {}


def until(cond, why, timeout):
    end = monotonic() + timeout
    while not cond():
        assert monotonic() < end, why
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
    hero.set_actor_location(CAVE + unreal.Vector(-30000, 0, 20000), False, True)
    regions = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)[0]

    def ready():
        move.velocity = unreal.Vector(0, 0, 0)
        return regions.is_region_visible("DragonCave")
    yield from until(ready, "cave never streamed", 900)
    yield from wait(8)

    def trace(x, y):
        hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 80000), unreal.Vector(x, y, -40000),
                                                     unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [hero], unreal.DrawDebugTrace.NONE, True)
        t = hit.to_tuple() if hit else None
        return t if t and t[0] else None

    kinds = {}
    slopes = []
    for i in range(-25, 26):
        for j in range(-25, 26):
            x, y = CAVE.x + i * 1600, CAVE.y + j * 1600
            t = trace(x, y)
            if not t:
                kinds["<nothing>"] = kinds.get("<nothing>", 0) + 1
                continue
            comp, actor = t[10], t[9]
            mesh = ""
            if isinstance(comp, unreal.StaticMeshComponent) and comp.static_mesh:
                mesh = comp.static_mesh.get_name()
                mats = [comp.get_material(k).get_name() for k in range(comp.get_num_materials()) if comp.get_material(k)]
                mesh += "[" + ",".join(mats[:2]) + "]"
            level = actor.get_outer().get_outer().get_name() if actor else "?"
            key = f"{level}|{comp.get_class().get_name() if comp else '?'}|{mesh}|{t[8].get_name() if t[8] else None}"
            kinds[key] = kinds.get(key, 0) + 1
            ang = math.degrees(math.acos(max(-1, min(1, t[7].z))))
            if 15 <= ang <= 40:
                slopes.append([x, y, round(t[4].z), round(ang, 1), key])
        yield
    out["ground"] = dict(sorted(kinds.items(), key=lambda kv: -kv[1]))
    out["slope_count"] = len(slopes)
    out["slope_kinds"] = {}
    for s in slopes:
        out["slope_kinds"][s[4]] = out["slope_kinds"].get(s[4], 0) + 1
    out["slopes"] = slopes[::max(1, len(slopes) // 50)]
    # Look at the approach from above and from the south.
    for name, loc, rot in (("cave_above", CAVE + unreal.Vector(-25000, 0, 22000), unreal.Rotator(0, -40, 0)),
                           ("cave_side", CAVE + unreal.Vector(-8000, -14000, 6000), unreal.Rotator(0, -20, 60))):
        hero.set_actor_location(loc, False, True)
        pc.set_control_rotation(rot)
        yield from wait(4)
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


seq = run()


def step(_):
    try:
        next(seq)
        return
    except StopIteration:
        pass
    except Exception:
        out["error"] = traceback.format_exc()
    (project / "Saved" / "cave_dunes_probe.json").write_text(json.dumps(out, indent=1, default=str), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(h)
    level_editor.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
h = unreal.register_slate_post_tick_callback(step)
