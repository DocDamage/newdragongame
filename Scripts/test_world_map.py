"""PIE check of the minimap and fullscreen world map. Writes Saved/world_map_playtest.json and screenshots
(Saved/Review/WorldMap/*.png, UI included)."""
import json
import os
from pathlib import Path
import shutil
from time import monotonic
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
review = os.environ.get("SCALEBORN_MAP_REVIEW")
shots = Path(review) if review else project / "Saved" / "Review" / "WorldMap"
report = shots / "world_map_playtest.json" if review else project / "Saved" / "world_map_playtest.json"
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
    unreal.SystemLibrary.execute_console_command(world, "DisableAllScreenMessages", pc)

    if review:
        interactions = {actor.get_editor_property("interaction").name for actor in
                        unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornRiderInteractable)}
        fixtures = {"DOOR", "LEVER", "CROP", "CRATE", "COW", "WHEELBARROW"}
        rope = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornPracticeRope")
        target = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornPracticeTarget)
        results["beach_fixtures"] = {"passed": fixtures <= interactions and bool(rope) and bool(target),
                                     "missing_interactions": sorted(fixtures - interactions),
                                     "practice_rope": bool(rope), "practice_target": bool(target)}

    def shot(name):
        folder = project / "Saved" / "Screenshots"
        before = {p: p.stat().st_mtime for p in folder.rglob("*.png")} if folder.exists() else {}
        # The screenshot system skips paused frames: unpause just for the shot (the map stays open).
        paused = unreal.GameplayStatics.is_game_paused(world)
        unreal.GameplayStatics.set_game_paused(world, False)
        unreal.SystemLibrary.execute_console_command(world, "Shot showui", pc)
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
    yield from shot("minimap_on_foot")

    # Use the dry beach to check the dragon's takeoff and the minimap's flight zoom.
    dragons = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")
    if dragons:
        dragon = dragons[0]
        move = dragon.get_component_by_class(unreal.CharacterMovementComponent)
        capsule = dragon.get_component_by_class(unreal.CapsuleComponent)
        dragon.set_actor_location(loc + unreal.Vector(0, 1650, capsule.get_scaled_capsule_half_height()), False, True)
        pc.possess(dragon)
        move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(move.is_moving_on_ground, "The dragon did not land on the reshaped beach", 12)
        assert pc.take_off(), "The dragon did not start takeoff"
        yield from until(move.is_flying, "The dragon did not enter flight", 12)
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
    report.write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("WORLD_MAP_TEST " + json.dumps(results))
    unreal.unregister_slate_post_tick_callback(handle)
    level_editor.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
