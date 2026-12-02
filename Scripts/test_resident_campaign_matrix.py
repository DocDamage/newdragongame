"""Verify live resident replies in two real campaign slots and restore them in a new PIE process."""

import ast
from hashlib import sha256
import json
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
PREFIX = "ScalebornResidentMatrix-"
SCOPE = Path(os.environ["SCALEBORN_RESIDENT_MATRIX_ROOT"]).resolve()
PHASE = os.environ["SCALEBORN_RESIDENT_MATRIX_PHASE"]
SUFFIX = "ResidentMatrix_" + SCOPE.name.removeprefix(PREFIX)
SLOT = f"ScalebornInventoryPIE_{SUFFIX}"
SLOTS = (SLOT, f"{SLOT}_Campaign2")
REPORT_DIRECTORY = SAVED / "PlanVerification"
OUTPUT = REPORT_DIRECTORY / f"resident_campaign_matrix_{PHASE.lower()}.json"
EXPECTED = REPORT_DIRECTORY / "resident_campaign_matrix_expected.json"
TIDE_CAVE_COMPLETE = 1 << 8
REGION = "PirateBeach"
RESIDENTS = ("Tidemark", "Tidemark.Eren")
MARKERS = (("C1-Mara-frostglass-432", "C1-Eren-copperthread-563"),
           ("C2-Mara-rosequartz-784", "C2-Eren-winterwillow-927"))
RESULT = {"passed": False, "finished": False, "phase": PHASE, "stage": "startup", "campaigns": {}}

for path, functions in (
    (SCRIPTS / "test_rider_animation_catalog.py", {"frames", "until", "platform"}),
    (SCRIPTS / "test_resident_persistence.py", {"read_slot", "transcript_widget", "active_pause_menu", "menu_widget",
                                                     "click_menu", "open_campaign_menu"}),
):
    definitions = [node for node in ast.parse(path.read_text(encoding="utf-8-sig")).body
                   if isinstance(node, ast.FunctionDef) and node.name in functions]
    assert {node.name for node in definitions} == functions, path
    exec(compile(ast.Module(definitions, type_ignores=[]), str(path), "exec"))


def checkpoint(stage=None):
    if stage:
        RESULT["stage"] = stage
    REPORT_DIRECTORY.mkdir(parents=True, exist_ok=True)
    temporary = OUTPUT.with_suffix(".json.tmp")
    temporary.write_text(json.dumps(RESULT, indent=2), encoding="utf-8")
    temporary.replace(OUTPUT)


def slot_hash(slot):
    return sha256((SAVED / "SaveGames" / f"{slot}.sav").read_bytes()).hexdigest()


def exact_records(slot):
    saved = read_slot(slot)
    snapshot = saved.get_editor_property("resident_memory")
    assert saved.get_editor_property("progress_version") == 2 and snapshot.get_editor_property("data_version") == 1
    return {str(identity): {
        "story_flags": sorted(str(flag) for flag in data.get_editor_property("story_flags")),
        "records": sorted(({
            "id": str(record.get_editor_property("id")), "content": str(record.get_editor_property("content")),
            "tier": record.get_editor_property("tier"), "tags": sorted(str(tag) for tag in record.get_editor_property("tags")),
        } for record in data.get_editor_property("records")), key=lambda row: row["id"]),
    } for identity, data in snapshot.get_editor_property("npcs").items()}


def ready_player(world):
    def available():
        player = unreal.GameplayStatics.get_player_controller(world, 0)
        return (player and player.get_controlled_pawn() and player.can_load_progress()
                and unreal.GameplayStatics.get_time_seconds(world) > 1.25)
    yield from until(available, "The PIE world did not gain a usable on-foot player", 85)
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    player.get_controlled_pawn().set_editor_property("can_be_damaged", False)
    return player


def rider_state(player):
    rider = player.get_controlled_pawn()
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    position = rider.get_actor_location()
    return {"position_cm": [position.x, position.y, position.z],
            "movement_mode": str(movement.get_editor_property("movement_mode")),
            "grounded": movement.is_moving_on_ground(),
            "campaign_switch_ready": player.can_load_progress()}


def restore_campaign_ground(player, location, rotation):
    rider = player.get_controlled_pawn()
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    movement.stop_movement_immediately()
    assert rider.set_actor_location_and_rotation(location + unreal.Vector(0., 0., 12.), rotation, False, True)
    player.set_control_rotation(rotation)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)


def select_campaign(world, player, number, expected_label):
    menu = yield from open_campaign_menu(player)
    button = f"Campaign{number}"
    label = str(menu_widget(menu, button, unreal.Button).get_child_at(0).get_text())
    assert expected_label in label, label
    click_menu(menu, button)
    yield from until(lambda: EDITOR.get_game_world() and EDITOR.get_game_world() != world,
                     f"{button} did not travel using the native Campaigns menu", 110)
    current = EDITOR.get_game_world()
    return current, (yield from ready_player(current))


def get_resident(world, resident_id):
    return next((actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornPopulationCharacter)
                 if str(actor.get_population_id()) == resident_id and str(actor.get_population_region()) == REGION), None)


def seed_tide_cave(world, player, slot):
    """Restore a known quest fixture to unlock the real Eren actor. Resident data stays empty."""
    assert player.get_oath_shard_count() == 0 and player.get_expedition_steps("TideCave") == 0
    assert player.scaleborn_save() and not exact_records(slot), "New campaign arrived with resident records"
    saved = read_slot(slot)
    stages = dict(saved.get_editor_property("expedition_steps").items())
    stages[unreal.Name("TideCave")] = TIDE_CAVE_COMPLETE
    saved.set_editor_property("expedition_steps", stages)
    assert unreal.GameplayStatics.save_game_to_slot(saved, slot, 0) and player.scaleborn_load()
    assert not exact_records(slot)
    yield from until(lambda: all(get_resident(world, identity) for identity in RESIDENTS),
                     "The two native residents did not spawn after loading the seeded progression", 80)


def generate(world, player, start, resident_id, line):
    rider = player.get_controlled_pawn()
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    forward = unreal.Rotator()
    movement.stop_movement_immediately()
    assert rider.set_actor_location_and_rotation(start, forward, False, True)
    player.set_control_rotation(forward)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield from until(movement.is_moving_on_ground, "Scarlett did not land on the interaction platform", 18)
    resident = get_resident(world, resident_id)
    assert resident
    resident_name = resident.get_population_name()
    expected_identity = f"{REGION}/{resident_id}"
    old_location = resident.get_actor_location()
    old_rotation = resident.get_actor_rotation()
    npc_move = resident.get_component_by_class(unreal.CharacterMovementComponent)
    old_mode = npc_move.get_editor_property("movement_mode")
    old_tick = resident.is_actor_tick_enabled()
    pane = unreal.load_class(None, "/Script/Scaleborn.ScalebornResidentDialogue")
    assert pane

    def live_dialogue():
        return next((widget for widget in unreal.ObjectIterator(pane) if widget.is_in_viewport()), None)

    widget = None
    try:
        resident.set_actor_tick_enabled(False)
        npc_move.set_movement_mode(unreal.MovementMode.MOVE_NONE)
        at = rider.get_actor_location()
        floor = at.z - rider.capsule_component.get_scaled_capsule_half_height()
        height = floor + resident.capsule_component.get_scaled_capsule_half_height()
        assert resident.set_actor_location(unreal.Vector(at.x + 150., at.y, height), False, True)
        yield from until(lambda: resident_name in player.get_traversal_prompt(), f"No live E prompt for {resident_name}", 12)
        player.simulate_key("E", True)
        try:
            yield from frames(2)
        finally:
            player.simulate_key("E", False)
        yield from until(live_dialogue, f"Native interaction did not open {resident_name}", 12)
        widget = live_dialogue()
        assert widget.get_editor_property("npc_id") == expected_identity
        transcript = transcript_widget(widget)
        greeting = str(transcript.get_text())
        assert greeting.startswith(f"{resident_name}: "), greeting
        started = monotonic()
        widget.submit_resident_line(line)
        pending = str(transcript.get_text())
        assert f"{resident_name} is thinking" in pending, pending
        yield from until(lambda: "is thinking" not in str(transcript.get_text()), "The local reply never completed", 140)
        end = str(transcript.get_text())
        _, submitted, reply = end.partition(f"{line}\n{resident_name}: ")
        assert submitted and reply.strip() and "could not answer" not in end, end
        return {"resident": expected_identity, "resident_name": resident_name, "player_line": line,
                "reply": reply, "seconds": round(monotonic() - started, 3), "transcript": end}
    finally:
        if widget and widget.is_in_viewport():
            unreal.CometforgeFunctions.close_dialogue(widget)
        resident.set_actor_location_and_rotation(old_location, old_rotation, False, True)
        npc_move.set_movement_mode(old_mode)
        resident.set_actor_tick_enabled(old_tick)


def validate_earned(records, earned, campaign_index):
    expected_ids = {f"{REGION}/{identity}" for identity in RESIDENTS}
    assert set(records) == expected_ids, records
    for index, turn in enumerate(earned):
        own = records[turn["resident"]]["records"]
        player_content = [entry["content"] for entry in own if "role:player" in entry["tags"]]
        npc_content = [entry["content"] for entry in own if "role:npc" in entry["tags"]]
        assert len(own) == 2 and player_content == [f"Scarlett: {turn['player_line']}"]
        assert npc_content == [f"{turn['resident']}: {turn['reply']}"]
        for row_index, marker_row in enumerate(MARKERS):
            for col_index, marker in enumerate(marker_row):
                if (row_index, col_index) != (campaign_index, index):
                    assert all(marker not in entry["content"] for entry in own), (turn["resident"], marker, own)


def local_brain_loaded(world):
    settings_class = unreal.load_class(None, "/Script/CometforgeNPC.CometforgeSettings")
    brain_class = unreal.load_class(None, "/Script/CometforgeNPC.CometforgeSubsystem")
    assert settings_class and brain_class, "The installed Cometforge native classes are unavailable"
    settings = unreal.get_default_object(settings_class)
    mode = settings.get_editor_property("BrainMode")
    assert mode == getattr(type(mode), "ON_DEVICE", 0), f"Expected the bundled on-device model, got {mode}"
    model_autostart = settings.get_editor_property("bAutoStart")
    assert model_autostart == (PHASE == "Write"), "The isolated model startup config was not applied"
    game_instance = unreal.GameplayStatics.get_game_instance(world)
    brain, = (subsystem for subsystem in unreal.ObjectIterator(brain_class) if subsystem.get_outer() == game_instance)
    RESULT.update(brain_mode="OnDevice", model_autostart=model_autostart)
    return lambda: brain.call_method("IsModelLoaded")


def write(world, player):
    is_model_loaded = local_brain_loaded(world)
    yield from until(is_model_loaded, "The bundled local Cometforge model never loaded", 100)
    checkpoint("isolated_local_brain_verified")
    expected = {}
    for campaign, slot in enumerate(SLOTS, 1):
        if campaign == 2:
            world, player = yield from select_campaign(world, player, campaign, "New Game")
        assert not unreal.GameplayStatics.does_save_game_exist(slot, 0), (campaign, slot)
        case = {"slot": slot, "turns": []}
        RESULT["campaigns"][str(campaign)] = case
        yield from seed_tide_cave(world, player, slot)
        case["started_empty_before_progress_seed"] = True
        yield from until(player.can_load_progress, "The campaign spawn did not settle on usable ground", 25)
        home = player.get_controlled_pawn()
        ground = home.get_actor_location()
        facing = home.get_actor_rotation()
        start = platform(world)
        for index, identity in enumerate(RESIDENTS):
            text = f"My keepsake is {MARKERS[campaign - 1][index]}. Please remember it and answer in one short sentence."
            turn = yield from generate(world, player, start, identity, text)
            case["turns"].append(turn)
            turn["rider_after_dialogue"] = rider_state(player)
            # A visible successful reply has already cleared the native memory guard.
            # Saving is legal independently of the load/switch requirement to be on foot.
            assert player.scaleborn_save(), slot
            checkpoint(f"campaign_{campaign}_resident_{index + 1}_saved")
        records = exact_records(slot)
        validate_earned(records, case["turns"], campaign - 1)
        assert player.get_expedition_steps("TideCave") == TIDE_CAVE_COMPLETE
        expected[str(campaign)] = {"slot": slot, "records": records, "sha256": slot_hash(slot)}
        case.update(exact_records_verified=True, written_sha256=expected[str(campaign)]["sha256"])
        if campaign == 2:
            inactive_hash = slot_hash(SLOT)
            assert inactive_hash == expected["1"]["sha256"], "Using Campaign 2 changed Campaign 1 on disk"
            case.update(inactive_campaign_unchanged=True, inactive_campaign_sha256=inactive_hash)
        checkpoint(f"campaign_{campaign}_completed")

        # Leave the artificial dialogue platform and let CMC regain its original floor
        # before submitting a genuine campaign switch, which requires grounded footing.
        restore_campaign_ground(player, ground, facing)
        try:
            yield from until(player.can_load_progress, "Scarlett did not become eligible for campaign travel", 20)
        finally:
            case["campaign_handoff"] = rider_state(player)
            checkpoint(f"campaign_{campaign}_handoff_measured")
    world, player = yield from select_campaign(world, player, 1, "Continue")
    assert player.scaleborn_save() and exact_records(SLOT) == expected["1"]["records"]
    inactive_hash = slot_hash(SLOTS[1])
    assert inactive_hash == expected["2"]["sha256"]
    expected["1"]["sha256"] = slot_hash(SLOT)
    RESULT.update(warm_campaign1_reopened_with_exact_records=True,
                  warm_campaign2_inactive_sha256=inactive_hash,
                  cold_input_slot_hashes={row["slot"]: row["sha256"] for row in expected.values()})
    pending_expectations = EXPECTED.with_suffix(".tmp")
    pending_expectations.write_text(json.dumps(expected, indent=2), encoding="utf-8")
    pending_expectations.replace(EXPECTED)


def read(world, player):
    assert not local_brain_loaded(world)(), "Cold restore phase must leave model auto-start disabled"
    expected = json.loads(EXPECTED.read_text(encoding="utf-8"))
    assert [expected[str(campaign)]["slot"] for campaign in (1, 2)] == list(SLOTS)
    for campaign, slot in enumerate(SLOTS, 1):
        before = expected[str(campaign)]
        assert slot_hash(slot) == before["sha256"] and exact_records(slot) == before["records"]
    assert player.scaleborn_load(), "Cold PIE startup did not load the explicit Campaign 1 save"
    assert player.scaleborn_save() and exact_records(SLOT) == expected["1"]["records"]
    assert player.get_expedition_steps("TideCave") == TIDE_CAVE_COMPLETE
    assert slot_hash(SLOTS[1]) == expected["2"]["sha256"]
    RESULT["campaigns"]["1"] = {"cold_live_records_verified": True, "other_slot_unchanged": True}
    checkpoint("cold_campaign1_verified")
    first = slot_hash(SLOT)
    world, player = yield from select_campaign(world, player, 2, "Continue")
    assert player.get_expedition_steps("TideCave") == TIDE_CAVE_COMPLETE
    assert player.scaleborn_save() and exact_records(SLOTS[1]) == expected["2"]["records"]
    assert slot_hash(SLOT) == first
    RESULT["campaigns"]["2"] = {"cold_live_records_verified": True, "other_slot_unchanged": True}
    RESULT["cold_multi_resident_multi_slot_restore"] = True


def run():
    assert SCOPE.drive.upper() == "C:" and SCOPE.parent == Path(os.environ["TEMP"]).resolve()
    assert re.fullmatch(r"ScalebornResidentMatrix-[a-f0-9]{8}", SCOPE.name) and SAVED == SCOPE / "Saved"
    assert PHASE in ("Write", "Read") and f"-ScalebornFixtureSlot={SUFFIX}" in unreal.SystemLibrary.get_command_line()
    assert EXPECTED.is_file() == (PHASE == "Read")
    assert all(unreal.GameplayStatics.does_save_game_exist(slot, 0) == (PHASE == "Read") for slot in SLOTS)
    RESULT.update(fixture_root=str(SCOPE), slots=list(SLOTS))
    checkpoint("isolated_slots_verified")
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "Pirate Beach PIE did not start", 120)
    world = EDITOR.get_game_world()
    player = yield from ready_player(world)
    yield from write(world, player) if PHASE == "Write" else read(world, player)
    RESULT["passed"] = True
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
    unreal.log("SCALEBORN RESIDENT CAMPAIGN MATRIX " + ("PASS" if RESULT["passed"] else "FAIL"))
    unreal.unregister_slate_post_tick_callback(HANDLE)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
SEQUENCE = run()
HANDLE = unreal.register_slate_post_tick_callback(step)
