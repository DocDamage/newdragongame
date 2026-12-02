"""Walk up to both same-named coastal residents across genuine region streaming."""

import ast
import json
from math import atan2, cos, degrees, radians, sin
import os
from pathlib import Path
import re
from time import monotonic
import traceback

import unreal


SCRIPTS = Path(__file__).resolve().parent
SAVED = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())).resolve()
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
RUN_ID = os.environ["SCALEBORN_COASTAL_RESIDENT_RUN"]
PROFILE = Path(os.environ["SCALEBORN_COASTAL_RESIDENT_PROFILE"]).resolve()
SLOT = f"ScalebornInventoryPIE_CoastalResidents_{RUN_ID}"
OUTPUT = SAVED / "PlanVerification" / f"coastal_residents_{RUN_ID}.json"
QUICK_DIRECTIONS = "Where do travelers usually go from here?"
RESIDENT_NAME = "Anwen Keel"
PLACES = {
    "NorthwestIsland": {
        "id": "Keelwick", "stage_offset_cm": (-9300., -8100., 21000.),
        "lead": "The sea grotto has two mouths. The dry one is above the rack where we season the keel timbers.",
    },
    "NortheastReach": {
        "id": "Fjordstead", "stage_offset_cm": (-14800., -5100., 4500.),
        "lead": "The smugglers cut their door into the slope above the fjord. Find the lantern that faces inland.",
    },
}
STATIC = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1]
DEBUG = unreal.DrawDebugTrace.NONE
RESULT = {"passed": False, "finished": False, "stage": "startup", "visits": []}

for sibling, names in {
    "test_rider_animation_catalog.py": {"frames", "until"},
    "test_resident_persistence.py": {"transcript_widget"},
}.items():
    path = SCRIPTS / sibling
    definitions = [node for node in ast.parse(path.read_text(encoding="utf-8-sig")).body
                   if isinstance(node, ast.FunctionDef) and node.name in names]
    assert {node.name for node in definitions} == names
    exec(compile(ast.Module(definitions, type_ignores=[]), str(path), "exec"))


def checkpoint(stage=None):
    if stage:
        RESULT["stage"] = stage
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    temporary = OUTPUT.with_suffix(".json.tmp")
    temporary.write_text(json.dumps(RESULT, indent=2), encoding="utf-8")
    temporary.replace(OUTPUT)


def vector_row(vector):
    return [vector.x, vector.y, vector.z]


def distance_xy(point, other):
    return ((point.x - other.x) ** 2 + (point.y - other.y) ** 2) ** .5


def resident_key(resident):
    return f"{resident.get_population_region()}/{resident.get_population_id()}"


def active_residents(world, region_name):
    key = f"{region_name}/{PLACES[region_name]['id']}"
    return [actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornPopulationCharacter)
            if resident_key(actor) == key]


def trace(world, start, end, ignored):
    return unreal.SystemLibrary.line_trace_single_for_objects(world, start, end, STATIC, True, ignored, DEBUG, False)


def floor_row(hit):
    fields = hit.to_tuple() if hit else None
    if not fields or not fields[0] or not fields[9] or not fields[10]:
        return None
    actor, component = fields[9], fields[10]
    return {"actor": actor.get_path_name(), "component": component.get_path_name(),
            "point_cm": vector_row(fields[5]), "normal_z": fields[7].z,
            "initial_overlap": bool(fields[1]),
            "tags": [str(tag) for tag in actor.get_editor_property("tags")]}


def settle(player, rider, movement, point, facing):
    movement.stop_movement_immediately()
    assert rider.set_actor_location_and_rotation(point, facing, False, True)
    player.set_control_rotation(facing)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)


def approach_options(world, rider, resident, movement):
    at = resident.get_actor_location()
    feet = at - unreal.Vector(0., 0., resident.capsule_component.get_scaled_capsule_half_height())
    rider_half = rider.capsule_component.get_scaled_capsule_half_height()
    max_step = movement.get_editor_property("max_step_height")
    tested_distances = (385., 335., 285., 235., 185., 135.)
    base_yaw = resident.get_actor_rotation().yaw
    for turn in (0., 45., -45., 90., -90., 135., -135., 180.):
        angle = radians(base_yaw + turn)
        outward = unreal.Vector(cos(angle), sin(angle), 0.)
        route = []
        previous_z = None
        for distance in tested_distances:
            point = feet + outward * distance
            hit = trace(world, point + unreal.Vector(0., 0., 160.), point - unreal.Vector(0., 0., 160.), [rider, resident])
            support = floor_row(hit)
            if not support or support["normal_z"] < .7 or support["initial_overlap"]:
                break
            ground_z = support["point_cm"][2]
            if previous_z is not None and abs(ground_z - previous_z) > max_step:
                break
            previous_z = ground_z
            point.z = ground_z
            route.append((point, support))
        if len(route) != len(tested_distances):
            continue
        entry = route[0][0] + unreal.Vector(0., 0., rider_half + 12.)
        center = route[4][0] + unreal.Vector(0., 0., rider_half)
        if trace(world, entry, center, [rider, resident]):
            continue
        yaw = degrees(atan2(at.y - entry.y, at.x - entry.x))
        yield entry, unreal.Rotator(yaw=yaw), [support for _, support in route]


def walk_to_prompt(world, player, rider, movement, resident, visit):
    attempts = visit["approaches"] = []
    for point, facing, surveyed_floor in approach_options(world, rider, resident, movement):
        attempt = {"entry_cm": vector_row(point), "yaw_deg": facing.yaw,
                   "surveyed_floor": surveyed_floor, "movement_samples": []}
        attempts.append(attempt)
        settle(player, rider, movement, point, facing)
        start_timeout = monotonic() + 3.
        while not movement.is_moving_on_ground() and monotonic() < start_timeout:
            yield from frames(1)
        if not movement.is_moving_on_ground() or RESIDENT_NAME in str(player.get_traversal_prompt()):
            attempt["outcome"] = "start_not_grounded_or_already_in_range"
            continue

        start = rider.get_actor_location()
        deadline = monotonic() + 4.
        prompt = ""
        player.simulate_key("W", True)
        try:
            while monotonic() < deadline:
                position = rider.get_actor_location()
                grounded = movement.is_moving_on_ground()
                prompt = str(player.get_traversal_prompt())
                net = distance_xy(position, start)
                sample = {"position_cm": vector_row(position), "grounded": grounded, "prompt": prompt,
                          "actual_floor": floor_row(movement.get_editor_property("current_floor").get_editor_property("hit_result"))}
                attempt["movement_samples"].append(sample)
                if not grounded or not sample["actual_floor"]:
                    attempt["outcome"] = "lost_floor"
                    break
                if net >= 55. and RESIDENT_NAME in prompt:
                    attempt.update(outcome="reached_grounded_prompt", grounded_distance_cm=net, prompt=prompt)
                    return
                if distance_xy(position, resident.get_actor_location()) < 105. or net > 320.:
                    attempt["outcome"] = "no_resident_prompt"
                    break
                yield from frames(1)
            else:
                attempt["outcome"] = "movement_timeout"
        finally:
            player.simulate_key("W", False)
            movement.stop_movement_immediately()
    raise AssertionError(f"No grounded input approach reached {resident_key(resident)}")


def visit_resident(world, regions, player, rider, movement, region_name, previous=None):
    place = PLACES[region_name]
    visit = {"region": region_name, "expected_id": f"{region_name}/{place['id']}"}
    RESULT["visits"].append(visit)
    target = regions.get_region_center(region_name) + unreal.Vector(*place["stage_offset_cm"])
    movement.stop_movement_immediately()
    movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
    assert rider.set_actor_location(target, False, True)
    visit["staging_cm"] = vector_row(target)
    checkpoint(f"requested_{region_name}")
    if previous:
        def departed():
            status = str(regions.get_streaming_status(previous))
            return status == "out of range" and not regions.is_region_visible(previous) and not active_residents(world, previous)

        yield from until(departed, f"{previous} still has an active stream or resident", 105)
        visit["departure"] = {"region": previous, "status": str(regions.get_streaming_status(previous)),
                              "resident_count": len(active_residents(world, previous))}
        checkpoint(f"unloaded_{previous}")

    yield from until(lambda: regions.is_region_visible(region_name) and bool(active_residents(world, region_name)),
                     f"{region_name} did not expose its native resident", 125)
    actors = active_residents(world, region_name)
    assert len(actors) == 1, f"Duplicate stable resident id in {region_name}: {[actor.get_path_name() for actor in actors]}"
    resident, = actors
    expected = visit["expected_id"]
    assert resident.get_population_name() == RESIDENT_NAME and resident.get_resident_greeting() == place["lead"]
    visit["resident"] = {"stable_id": resident_key(resident), "name": resident.get_population_name(),
                         "actor": resident.get_path_name(), "level": resident.get_outer().get_path_name(),
                         "location_cm": vector_row(resident.get_actor_location())}
    visit["stream_status"] = str(regions.get_streaming_status(region_name))
    checkpoint(f"identified_{region_name}")

    yield from walk_to_prompt(world, player, rider, movement, resident, visit)
    checkpoint(f"approached_{region_name}")
    assert movement.is_moving_on_ground() and RESIDENT_NAME in str(player.get_traversal_prompt())
    pane = unreal.load_class(None, "/Script/Scaleborn.ScalebornResidentDialogue")
    assert pane

    def live_dialogue():
        return next((panel for panel in unreal.ObjectIterator(pane) if panel.is_in_viewport()), None)

    player.simulate_key("E", True)
    try:
        yield from frames(2)
    finally:
        player.simulate_key("E", False)
    yield from until(live_dialogue, f"E did not open the native dialogue at {expected}", 8)
    widget = live_dialogue()
    try:
        assert widget.get_editor_property("npc_id") == expected
        transcript = transcript_widget(widget)
        opening = str(transcript.get_text())
        spoken = f"{RESIDENT_NAME}: {place['lead']}"
        assert opening == spoken, opening
        widget.submit_resident_line(QUICK_DIRECTIONS)
        response = str(transcript.get_text())
        assert response.endswith(f"Scarlett: {QUICK_DIRECTIONS}\n{spoken}") and "is thinking" not in response, response
        visit["dialogue"] = {"stable_id": expected, "opening": opening, "directions": response}
    finally:
        unreal.CometforgeFunctions.close_dialogue(widget)
    assert not widget.is_in_viewport() and not player.get_editor_property("show_mouse_cursor")
    checkpoint(f"dialogue_verified_{region_name}")


def validate_isolation():
    assert PROFILE.drive.upper() == "C:" and PROFILE.parent == Path(os.environ["TEMP"]).resolve()
    assert re.fullmatch(r"ScalebornNortheastPierBaseline-[a-f0-9]{8}", PROFILE.name)
    assert re.fullmatch(r"[a-f0-9]{8}", RUN_ID) and SAVED == PROFILE / "Saved" and not OUTPUT.exists()
    command_line = unreal.SystemLibrary.get_command_line()
    assert f"-ScalebornFixtureSlot=CoastalResidents_{RUN_ID}" in command_line and "]:bAutoStart=False" in command_line
    for slot in (SLOT, SLOT + "_Previous"):
        assert not unreal.GameplayStatics.does_save_game_exist(slot, 0)


def run():
    RESULT.update(profile=str(PROFILE), fixture_save_slot=SLOT, model_autostart_disabled=True)
    checkpoint("isolated_profile_verified")
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "Pirate Beach PIE did not start", 110)
    world = EDITOR.get_game_world()
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No local player controller", 45)
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player.get_controlled_pawn() and player.can_load_progress(),
                     "The starting rider did not reach usable ground", 60)
    rider = player.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)

    initial = {quest: player.get_expedition_steps(quest) for quest in ("SmugglerTunnels", "SeaGrotto", "SmugglersLedger")}
    assert all(value == 0 for value in initial.values())
    for region, previous in (("NorthwestIsland", None), ("NortheastReach", "NorthwestIsland"),
                             ("NorthwestIsland", "NortheastReach")):
        yield from visit_resident(world, regions, player, rider, movement, region, previous)

    first, other, returning = RESULT["visits"]
    assert first["resident"]["stable_id"] == returning["resident"]["stable_id"] != other["resident"]["stable_id"]
    assert first["resident"]["level"] != returning["resident"]["level"], "The return reused the original loaded level instance"
    assert first["dialogue"] == returning["dialogue"] and first["dialogue"]["opening"] != other["dialogue"]["opening"]
    assert all(player.get_expedition_steps(quest) == before for quest, before in initial.items())
    assert all(not unreal.GameplayStatics.does_save_game_exist(slot, 0) for slot in (SLOT, SLOT + "_Previous"))
    RESULT.update(passed=True, stable_distinct_identities=True, verified_new_level_instance=True, no_checkpoint_written=True)
    checkpoint("complete")


def step(_delta):
    try:
        next(SEQUENCE)
        return
    except StopIteration:
        pass
    except Exception:
        RESULT["error"] = traceback.format_exc()
    RESULT["finished"] = True
    checkpoint()
    unreal.log("SCALEBORN COASTAL RESIDENT STREAMING " + ("PASS" if RESULT["passed"] else "FAIL"))
    unreal.unregister_slate_post_tick_callback(HANDLE)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


validate_isolation()
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
SEQUENCE = run()
HANDLE = unreal.register_slate_post_tick_callback(step)
