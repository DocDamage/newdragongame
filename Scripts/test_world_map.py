"""PIE check of the minimap and fullscreen world map. Writes Saved/world_map_playtest.json and screenshots
(Saved/Review/WorldMap/*.png, UI included)."""
import json
from pathlib import Path
import shutil
from time import monotonic
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
shots = project / "Saved" / "Review" / "WorldMap"
shots.mkdir(parents=True, exist_ok=True)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
MAP = unreal.ScalebornWorldMapLibrary
results = {}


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


def run():
    assert level_editor.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    level_editor.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not open", 120)
    world = editor.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: pc and pc.get_controlled_pawn(), "Scarlett did not spawn")
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    yield from wait(6)

    def shot(name):
        folder = project / "Saved" / "Screenshots"
        before = {p: p.stat().st_mtime for p in folder.rglob("*.png")} if folder.exists() else {}
        # The screenshot system skips paused frames: unpause just for the shot (the map stays open).
        paused = unreal.GameplayStatics.is_game_paused(world)
        unreal.GameplayStatics.set_game_paused(world, False)
        unreal.SystemLibrary.execute_console_command(world, "Shot showui", None)
        deadline = monotonic() + 20
        while True:
            fresh = [p for p in folder.rglob("*.png") if before.get(p) != p.stat().st_mtime] if folder.exists() else []
            if fresh:
                break
            assert monotonic() < deadline, f"screenshot {name} was not written"
            yield
        yield from wait(0.5)
        unreal.GameplayStatics.set_game_paused(world, paused)
        shutil.copy(max(fresh, key=lambda p: p.stat().st_mtime), shots / f"{name}.png")

    def tap(key):
        pc.simulate_key(key, True)
        yield from wait(0.15)
        pc.simulate_key(key, False)
        yield from wait(0.3)

    foot_width = MAP.get_minimap_view_width(world)
    yield from shot("minimap_on_foot")
    yield from wait(1.0)
    yield from shot("minimap_on_foot_again")
    results["minimap"] = {"passed": 50000 < foot_width < 90000, "foot_width_m": foot_width / 100}

    yield from tap("Semicolon")
    yield from until(lambda: MAP.is_world_map_open(world), "; did not open the map", 10)
    paused = unreal.GameplayStatics.is_game_paused(world)
    center, width = MAP.get_world_map_view(world)
    yield from wait(1.0)
    yield from shot("map_whole_world")
    loc = rider.get_actor_location()
    MAP.set_world_map_view(world, unreal.Vector2D(loc.x, loc.y), 300000)
    yield from wait(0.5)
    yield from shot("map_zoom_3km")
    MAP.set_world_map_view(world, unreal.Vector2D(loc.x, loc.y), 1)
    yield from wait(0.5)
    _, closest = MAP.get_world_map_view(world)
    yield from shot("map_zoom_closest")
    results["fullscreen"] = {"passed": paused and width > 500000 and closest >= 40000,
                             "paused": paused, "open_width_km": width / 100000, "closest_m": closest / 100}

    yield from tap("Semicolon")
    yield from until(lambda: not MAP.is_world_map_open(world), "; did not close the map", 10)
    results["close"] = {"passed": not unreal.GameplayStatics.is_game_paused(world)}

    # Flying widens the minimap: possess-free check through the dragon's own flight start.
    dragons = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")
    if dragons:
        dragon = dragons[0]
        move = dragon.get_component_by_class(unreal.CharacterMovementComponent)
        pc.possess(dragon)
        yield from wait(0.5)
        move.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        dragon.set_actor_location(dragon.get_actor_location() + unreal.Vector(0, 0, 3000), False, True)
        yield from wait(4)
        flight_width = MAP.get_minimap_view_width(world)
        yield from shot("minimap_flying")
        results["flight_zoom"] = {"passed": flight_width > foot_width * 2, "flight_width_m": flight_width / 100}


sequence = run()


def step(_):
    try:
        next(sequence)
        return
    except StopIteration:
        results["passed"] = bool(results) and all(r["passed"] for r in results.values())
    except Exception:
        results["passed"] = False
        results["error"] = traceback.format_exc()
    (project / "Saved" / "world_map_playtest.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("WORLD_MAP_TEST " + json.dumps(results))
    unreal.unregister_slate_post_tick_callback(handle)
    level_editor.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
