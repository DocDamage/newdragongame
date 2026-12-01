"""Verify relocated regions and map markers from the live world. Run with -ExecutePythonScript."""

import json
from math import hypot
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
REGIONS = unreal.ScalebornFabRegions
MAP = unreal.ScalebornWorldMapLibrary
RESULT = {"passed": False, "regions": {}}
EXPECTED = {
    "PirateBeach": ({"Black_Orc", "Orc_Raider"}, ("Scarlett's home",), "Oath.Wreck"),
    "PostApocalypticDesert": ({"Desert_Titan", "Orc_Monster"}, (), "Oath.Desert"),
    "NortheastReach": ({"Orc_Warden", "Monkey_King"}, ("Hidden Tomb", "CryptForge", "Hearth"), None),
    "SoutheastCoast": (set(), ("Hearth",), None),
    "NorthwestIsland": (set(), (), None),
    "SouthwestIsland": (set(), (), None),
    "DragonCave": ({"The_Wailing_Horror"}, ("Dwarven Citadel",), "Oath.Cave"),
    "VolcanoLand": ({"Crimson_Eyed_Hellhound", "Cinder_Hellhound", "Fire_Demon_Hellhound"},
                    ("Roman Volcanic Temple",), "Oath.Volcano"),
    "NativeAmericanVillage": ({"Orc_Wieh", "Orc_Jil"}, (), None),
    "MedievalKingdom": ({"Orc_Brute"}, ("Elven Winter Watchtower",), "Oath.Keep"),
}
SCENIC_TERRAIN = {"NorthwestIsland": "StaticMeshActor_199", "SouthwestIsland": "StaticMeshActor_91"}
SELECTED = tuple(filter(None, os.getenv("SCALEBORN_LAYOUT_TEST_REGIONS", "").split(","))) or tuple(EXPECTED)
REPORT_NAME = os.getenv("SCALEBORN_LAYOUT_TEST_REPORT", "world_layout_playtest.json")


def save():
    (PROJECT / "Saved" / REPORT_NAME).write_text(json.dumps(RESULT, indent=2), encoding="utf-8")


def until(condition, timeout, problem):
    deadline = monotonic() + timeout
    while not condition():
        assert monotonic() < deadline, problem()
        yield


def run():
    assert set(SELECTED) <= EXPECTED.keys(), "Unknown region selection"
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, 180, lambda: "PIE did not start")
    world = EDITOR.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: pc and pc.get_controlled_pawn(), 100, lambda: "The rider did not spawn")
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    move = rider.get_component_by_class(unreal.CharacterMovementComponent)
    streamer, = unreal.GameplayStatics.get_all_actors_of_class(world, REGIONS)
    for command in ("s.LevelStreamingActorsUpdateTimeLimit 100", "s.UnregisterComponentsTimeLimit 100"):
        unreal.SystemLibrary.execute_console_command(world, command, pc)
    data = unreal.load_asset("/Game/Scaleborn/UI/WorldMap/DA_WorldMap")
    lo, hi = REGIONS.get_layout_map_bounds()
    assert (data.world_min - lo).length() < 1 and (data.world_max - hi).length() < 1, "Atlas bounds differ from the world layout"
    assert data.texture and data.texture.blueprint_get_size_x() >= 3072
    baked = list(data.markers)
    region_markers = [marker for marker in baked if marker.kind == unreal.ScalebornMapMarkerKind.REGION]
    assert len(region_markers) == len(EXPECTED), "The atlas does not label every island and region"
    markers_checked = set()

    yield from until(lambda: MAP.get_minimap_view_width(world) > 0, 25, lambda: "Minimap tracking stopped")
    def open_map():
        MAP.set_world_map_open(world, True)
        return MAP.is_world_map_open(world)

    yield from until(open_map, 25, lambda: "World map did not open")
    _, width = MAP.get_world_map_view(world)
    assert width >= (hi.y - lo.y) * .9, "The fullscreen default view crops the new world"
    destination = REGIONS.get_region_center("NortheastReach")
    assert MAP.set_map_waypoint(world, unreal.Vector2D(destination.x, destination.y)), "Could not pin a relocated island"
    MAP.clear_map_waypoint(world)
    MAP.set_world_map_open(world, False)
    RESULT["maps"] = {"world_width_cm": hi.y - lo.y, "waypoint": destination.to_tuple()}
    save()

    def read_population(name):
        return {str(a.get_population_id()): a for a in unreal.GameplayStatics.get_all_actors_of_class(
            world, unreal.ScalebornPopulationCharacter) if str(a.get_population_region()) == name}

    def floor(at, ignored):
        return unreal.SystemLibrary.line_trace_single_for_objects(world, at + unreal.Vector(0, 0, 250),
            at - unreal.Vector(0, 0, 250), [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, ignored,
            unreal.DrawDebugTrace.NONE, True)

    for name in SELECTED:
        enemies, labels, shard = EXPECTED[name]
        new = REGIONS.get_region_center(name)
        assert any((marker.location - new).length() < 1 for marker in region_markers), f"Wrong map position for {name}"
        if name != "PirateBeach":
            move.stop_movement_immediately()
            move.set_movement_mode(unreal.MovementMode.MOVE_NONE)
            east = new.y + (45000 if name == "SoutheastCoast" else 0)
            target = unreal.Vector(new.x, east, 60000)
            assert rider.set_actor_location(target, False, True), f"Could not move to {name}"
        unreal.log(f"WORLD_LAYOUT_TEST approaching {name} at {rider.get_actor_location()}")
        loading = (name, "VolcanoLand") if name == "DragonCave" else (name,)
        yield from until(lambda: all(streamer.is_region_visible(region) for region in loading), 240,
                         lambda: f"{name}: {streamer.get_streaming_status(name)}, player at {rider.get_actor_location()}")
        yield from until(lambda: enemies <= read_population(name).keys(), 70,
                         lambda: f"{name} is missing {enemies - read_population(name).keys()}")
        yield from until(lambda: set(labels) <= {m.label for m in MAP.collect_live_markers(world)}, 25,
                         lambda: f"{name} is missing a live map marker")
        live = list(MAP.collect_live_markers(world))
        for marker in live:
            if marker.label not in labels or (marker.location - new).length() > 55000:
                continue
            assert any(m.kind == marker.kind and m.label == marker.label and (m.location - marker.location).length() < 10
                       for m in baked), f"{marker.label} marker does not match the live world"
            markers_checked.add((marker.label, *marker.location.to_tuple()))
        actors = read_population(name)
        for enemy in enemies:
            actor = actors[enemy]
            foot = actor.get_actor_location() - unreal.Vector(0, 0, actor.capsule_component.get_scaled_capsule_half_height())
            assert floor(foot, [actor, rider]), f"{enemy} is off the terrain near {name}"
        if shard:
            yield from until(lambda: any(str(a.get_gate_id()) == shard for a in unreal.GameplayStatics.get_all_actors_of_class(
                world, unreal.ScalebornOathShard)), 30, lambda: f"Missing quest shard {shard}")
        if name in SCENIC_TERRAIN:
            meshes = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor)
            origins = [a.get_actor_bounds(False)[0] for a in meshes if a.get_name() == SCENIC_TERRAIN[name]]
            assert any(hypot(at.x - new.x, at.y - new.y) < 1000 for at in origins), f"{name} terrain did not move"
        RESULT["regions"][name] = {"center": new.to_tuple(), "population": len(actors), "enemies": sorted(enemies),
                                   "expected_markers": labels, "shard": shard}
        save()
        unreal.log(f"WORLD_LAYOUT_TEST {name} visible, population={len(actors)}")

    expected_markers = sum(2 if name == "SoutheastCoast" else len(EXPECTED[name][1]) for name in SELECTED)
    assert len(markers_checked) >= expected_markers, f"Only {len(markers_checked)} live points matched the atlas"
    RESULT.update(passed=True, marker_count=len(markers_checked))


sequence = run()


def tick(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        RESULT["error"] = traceback.format_exc()
        unreal.log_error(RESULT["error"])
    save()
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
