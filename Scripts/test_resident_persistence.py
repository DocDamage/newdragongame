"""Exercise the resident UI and its campaign checkpoint in an isolated PIE profile."""

import ast
import json
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
REPORT = PROJECT / "Saved/PlanVerification/resident_persistence.json"
READ_REPORT = PROJECT / "Saved/PlanVerification/resident_cold_restore.json"
NO_MODEL_REPORT = PROJECT / "Saved/PlanVerification/resident_missing_model.json"
CAMPAIGN_REPORT = PROJECT / "Saved/PlanVerification/resident_campaign_slots.json"
QUEST_REPORT = PROJECT / "Saved/PlanVerification/resident_quest_greeting.json"
VOLCANIC_CANON_REPORT = PROJECT / "Saved/PlanVerification/resident_volcanic_canon.json"
VOLCANIC_CANON_OFF_REPORT = PROJECT / "Saved/PlanVerification/resident_volcanic_canon_off.json"
RESULT = {"passed": False}
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
SLOT = "ScalebornInventoryPIE_ResidentSnapshot"
MAP = "/Game/Maps/PirateBeach/LV_PirateBeach"
FIRST_RESIDENT = "Tidemark"
SECOND_RESIDENT = "Tidemark.Eren"
FIRST_LINE = "Scarlett carries a copper gull token. Please remember it."
COMMAND_LINE = unreal.SystemLibrary.get_command_line()
READ_PHASE = "-ScalebornResidentFixturePhase=Read" in COMMAND_LINE
NO_MODEL_PHASE = "-ScalebornResidentFixturePhase=NoModel" in COMMAND_LINE
CAMPAIGN_PHASE = "-ScalebornResidentFixturePhase=Campaigns" in COMMAND_LINE
QUEST_PHASE = "-ScalebornResidentFixturePhase=QuestGreeting" in COMMAND_LINE
VOLCANIC_CANON_PHASE = "-ScalebornResidentFixturePhase=VolcanicCanon" in COMMAND_LINE
VOLCANIC_PILOT_OFF = "-ScalebornResidentVolcanicPilotOff" in COMMAND_LINE
QUICK_LOCAL = "What should I know about this place?"
QUICK_HAZARD = "Is there anything dangerous nearby?"
QUICK_DIRECTIONS = "Where do travelers usually go from here?"
BRANKA_GRAVEL = "A short gravel path runs through the burned trees on the plateau outside the Roman Volcanic Temple."
BRANKA_HAZARD = "The vents beneath Emberforge pulse. Keep clear of the plumes while they're active."

HELPERS = PROJECT / "Scripts/test_rider_animation_catalog.py"
DEFS = [node for node in ast.parse(HELPERS.read_text(encoding="utf-8-sig")).body
        if isinstance(node, ast.FunctionDef) and node.name in {"frames", "platform", "until"}]
exec(compile(ast.Module(DEFS, type_ignores=[]), str(HELPERS), "exec"))


def npc_memories(save):
    snapshot = save.get_editor_property("resident_memory")
    return {key: [record.get_editor_property("content") for record in data.get_editor_property("records")]
            for key, data in snapshot.get_editor_property("npcs").items()}


def read_slot(slot=SLOT):
    saved = unreal.GameplayStatics.load_game_from_slot(slot, 0)
    assert isinstance(saved, unreal.ScalebornOathProgress), "Fixture slot did not contain campaign progress"
    return saved


def transcript_widget(dialogue):
    return next(part for part in unreal.ObjectIterator(unreal.TextBlock)
                if part.get_name() == "NpcReply" and part.get_outer() and part.get_outer().get_outer() == dialogue)


def active_pause_menu():
    return next((menu for menu in unreal.ObjectIterator(unreal.ScalebornPauseMenu) if menu.is_in_viewport()), None)


def menu_widget(menu, name, widget_class):
    return next(part for part in unreal.ObjectIterator(widget_class)
                if part.get_name() == name and part.get_outer() and part.get_outer().get_outer() == menu)


def click_menu(menu, name):
    menu_widget(menu, name, unreal.Button).get_editor_property("OnClicked").broadcast()


def open_campaign_menu(controller):
    controller.toggle_pause_menu()
    yield from until(active_pause_menu, "Pause menu did not open")
    menu = active_pause_menu()
    click_menu(menu, "CampaignsButton")
    return menu


def check_campaigns(saved, world, player):
    alternate = f"{SLOT}_Campaign2"
    occupied = f"{SLOT}_Campaign3"
    assert not unreal.GameplayStatics.does_save_game_exist(alternate, 0)
    assert not unreal.GameplayStatics.does_save_game_exist(occupied, 0)
    assert player.scaleborn_load()
    main = read_slot()
    main_memory = npc_memories(main)
    assert f"PirateBeach/{FIRST_RESIDENT}" in main_memory
    main_path = saved / "SaveGames" / f"{SLOT}.sav"
    main_bytes = main_path.read_bytes()

    def transfer(from_world, menu, name):
        click_menu(menu, name)
        yield from until(lambda: EDITOR.get_game_world() and EDITOR.get_game_world() != from_world,
                         f"{name} did not travel to a new Pirate Beach world", 90)
        new_world = EDITOR.get_game_world()
        yield from until(lambda: (target := unreal.GameplayStatics.get_player_controller(new_world, 0))
                         and target.can_load_progress(), "The new campaign never became ready", 55)
        return new_world, unreal.GameplayStatics.get_player_controller(new_world, 0)

    menu = yield from open_campaign_menu(player)
    assert "New Game" in str(menu_widget(menu, "Campaign2", unreal.Button).get_child_at(0).get_text())
    world, player = yield from transfer(world, menu, "Campaign2")
    assert player.get_oath_shard_count() == 0 and player.get_expedition_steps("Tidemark") == 0
    assert player.scaleborn_save() and not npc_memories(read_slot(alternate))
    assert main_path.read_bytes() == main_bytes
    RESULT["fresh_campaign_and_default_save_preserved"] = True

    # Give the alternate fixture a distinct fact and verify both directions through the actual menu.
    alt = read_slot(alternate)
    memory = main.get_editor_property("resident_memory")
    by_resident = dict(memory.get_editor_property("npcs").items())
    identity = f"PirateBeach/{FIRST_RESIDENT}"
    fact = by_resident[identity]
    records = list(fact.get_editor_property("records"))
    records[0].set_editor_property("content", "Scarlett: I carry a green lantern.")
    fact.set_editor_property("records", records[:1])
    by_resident[identity] = fact
    memory.set_editor_property("npcs", by_resident)
    alt.set_editor_property("resident_memory", memory)
    assert unreal.GameplayStatics.save_game_to_slot(alt, alternate, 0) and player.scaleborn_load()
    alternate_memory = npc_memories(alt)
    assert alternate_memory != main_memory

    menu = yield from open_campaign_menu(player)
    assert "Continue" in str(menu_widget(menu, "Campaign1", unreal.Button).get_child_at(0).get_text())
    world, player = yield from transfer(world, menu, "Campaign1")
    assert player.scaleborn_save() and npc_memories(read_slot()) == main_memory

    menu = yield from open_campaign_menu(player)
    world, player = yield from transfer(world, menu, "Campaign2")
    assert player.scaleborn_save() and npc_memories(read_slot(alternate)) == alternate_memory
    RESULT["saved_campaigns_reopen_with_their_own_records"] = True

    invalid = read_slot(alternate)
    invalid.set_editor_property("progress_version", 99)
    assert unreal.GameplayStatics.save_game_to_slot(invalid, occupied, 0)
    occupied_path = saved / "SaveGames" / f"{occupied}.sav"
    occupied_bytes = occupied_path.read_bytes()
    menu = yield from open_campaign_menu(player)
    assert "Continue" in str(menu_widget(menu, "Campaign3", unreal.Button).get_child_at(0).get_text())
    click_menu(menu, "Campaign3")
    yield from frames(4)
    status = menu_widget(menu, "CampaignStatus", unreal.TextBlock)
    assert "Could not open" in str(status.get_text()) and EDITOR.get_game_world() == world
    assert occupied_path.read_bytes() == occupied_bytes
    RESULT["incompatible_occupied_campaign_preserved"] = True
    player.toggle_pause_menu()


def confirm_quick_answer(widget, player, name, question, answer):
    widget.submit_resident_line(question)
    transcript = str(transcript_widget(widget).get_text())
    assert transcript.endswith(f"{name}: {answer}"), (question, transcript)
    assert player.can_load_progress(), "An authored response started a model request"


def run():
    scope = Path(os.environ["SCALEBORN_RESIDENT_FIXTURE_ROOT"]).resolve()
    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())).resolve()
    assert scope.name.startswith("ScalebornResidentVerification-") and saved == scope / "Saved", "An isolated -UserDir is required"
    assert "-ScalebornFixtureSlot=ResidentSnapshot" in COMMAND_LINE, "Wrong PIE fixture slot"
    assert unreal.GameplayStatics.does_save_game_exist(SLOT, 0) == (READ_PHASE or CAMPAIGN_PHASE), "Use a fresh fixture folder for the write phase"

    if NO_MODEL_PHASE:
        missing_model = "ScalebornMissingResidentFixture.gguf"
        assert not (PROJECT / missing_model).exists()
        user_config = saved / "Config/WindowsEditor/Game.ini"
        model_disabled = "]:bAutoStart=False" in COMMAND_LINE
        bad_model_path = user_config.is_file() and missing_model in user_config.read_text(encoding="utf-8-sig")
        assert model_disabled or bad_model_path, "Disable auto-start or set a missing model in the isolated Game.ini"

    assert LEVELS.load_level(MAP)
    if VOLCANIC_CANON_PHASE:
        pilot = 0 if VOLCANIC_PILOT_OFF else 1
        unreal.SystemLibrary.execute_console_command(
            EDITOR.get_editor_world(), f"scaleborn.ReferenceCoast.SurfacePilot {pilot}")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE did not start", 120)
    world = EDITOR.get_game_world()
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No player controller")
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(player.get_controlled_pawn, "No Scarlett")
    rider = player.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    inventory = rider.get_component_by_class(unreal.InventoryComponent)
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) > 1.25 and player.can_load_progress(),
                     "Scarlett did not become available", 45)

    if READ_PHASE:
        before = npc_memories(read_slot())
        assert set(before) == {f"PirateBeach/{FIRST_RESIDENT}"} and any(FIRST_LINE in text for text in next(iter(before.values()))), before
        assert player.scaleborn_load(), "The new editor process could not load the explicit PIE save"
        assert player.scaleborn_save() and npc_memories(read_slot()) == before, "Cold load did not restore resident memory into the live campaign"
        RESULT["cold_process_restored_live_resident_memory"] = True
        RESULT["passed"] = True
        return
    if CAMPAIGN_PHASE:
        yield from check_campaigns(saved, world, player)
        RESULT["passed"] = True
        return

    def resident_by_id(resident_id, region="PirateBeach"):
        return next((actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornPopulationCharacter)
                     if str(actor.get_population_id()) == resident_id and str(actor.get_population_region()) == region), None)

    expected_resident = FIRST_RESIDENT
    region = "PirateBeach"
    facing = unreal.Rotator()
    if VOLCANIC_CANON_PHASE:
        expected_resident, region = "Emberforge", "VolcanoLand"
        start = unreal.Vector(240606.48, 256119.87, 6800.0)
        facing = unreal.Rotator(yaw=180)
        movement.stop_movement_immediately()
        movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
        rider.set_actor_location(start, False, True)
    else:
        start = platform(world)
    stream_timeout = 220 if VOLCANIC_CANON_PHASE else 90
    yield from until(lambda: resident_by_id(expected_resident, region), f"{expected_resident} did not stream", stream_timeout)
    first = resident_by_id(expected_resident, region)
    first_origin = first.get_actor_location()
    pane_class = unreal.load_class(None, "/Script/Scaleborn.ScalebornResidentDialogue")
    assert pane_class, "Could not find the resident dialogue class"

    def open_resident(resident, expected_greeting=None):
        movement.stop_movement_immediately()
        rider.set_actor_location_and_rotation(start, facing, False, True)
        player.set_control_rotation(facing)
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, "Scarlett did not land on the interaction floor")
        resident.set_actor_tick_enabled(False)
        resident.get_component_by_class(unreal.CharacterMovementComponent).set_movement_mode(unreal.MovementMode.MOVE_NONE)
        at = rider.get_actor_location()
        floor = at.z - rider.capsule_component.get_scaled_capsule_half_height()
        forward = -150 if VOLCANIC_CANON_PHASE else 150
        height = floor + resident.capsule_component.get_scaled_capsule_half_height()
        resident.set_actor_location(unreal.Vector(at.x + forward, at.y, height), False, True)
        name = resident.get_population_name()
        yield from until(lambda: name in player.get_traversal_prompt(), f"Scarlett did not get the talk prompt for {name}", 10)
        player.simulate_key("E", True)
        try:
            yield from frames(2)
        finally:
            player.simulate_key("E", False)
        yield from until(lambda: any(widget.is_in_viewport() for widget in unreal.ObjectIterator(pane_class)),
                         f"Dialogue did not open for {name}", 10)
        widget = next(widget for widget in unreal.ObjectIterator(pane_class) if widget.is_in_viewport())
        identity = f"{resident.get_population_region()}/{resident.get_population_id()}"
        assert widget.get_editor_property("npc_id") == identity
        greeting = expected_greeting or resident.get_resident_greeting()
        assert greeting in str(transcript_widget(widget).get_text()), "The expected authored line was missing from the visible transcript"
        return widget, identity

    assert player.scaleborn_save()
    original = read_slot()
    assert original.get_editor_property("progress_version") == 2 and not npc_memories(original)

    if QUEST_PHASE:
        original.set_editor_property("expedition_steps", {unreal.Name("SmugglersLedger"): 1 << 1})
        assert unreal.GameplayStatics.save_game_to_slot(original, SLOT, 0) and player.scaleborn_load()
        authored = "These are the names of the families who kept the boats safe. I'll see that they get their share."
        widget, _ = yield from open_resident(first, authored)
        ledger_state = (1 << 1) | (1 << 8)
        assert player.get_expedition_steps("SmugglersLedger") == ledger_state
        unreal.CometforgeFunctions.close_dialogue(widget)
        widget, _ = yield from open_resident(first)
        assert player.get_expedition_steps("SmugglersLedger") == ledger_state
        unreal.CometforgeFunctions.close_dialogue(widget)
        assert player.scaleborn_save() and not npc_memories(read_slot())
        RESULT["visible_authoritative_turn_in"] = authored
        RESULT["quest_flag_written_once_by_expedition"] = True
        RESULT["passed"] = True
        return

    widget, first_id = yield from open_resident(first)
    if VOLCANIC_CANON_PHASE:
        name = first.get_population_name()
        lead = first.get_resident_greeting()
        local = lead if VOLCANIC_PILOT_OFF else BRANKA_GRAVEL
        confirm_quick_answer(widget, player, name, QUICK_LOCAL, local)
        confirm_quick_answer(widget, player, name, QUICK_HAZARD, BRANKA_HAZARD)
        confirm_quick_answer(widget, player, name, QUICK_DIRECTIONS, lead)
        assert (BRANKA_GRAVEL in str(transcript_widget(widget).get_text())) != VOLCANIC_PILOT_OFF
        unreal.CometforgeFunctions.close_dialogue(widget)
        assert player.scaleborn_save() and not npc_memories(read_slot())
        RESULT["gravel_canon_visible"] = not VOLCANIC_PILOT_OFF
        RESULT["volcanic_hazard_answer"] = BRANKA_HAZARD
        RESULT["ordinary_authored_directions"] = lead
        RESULT["passed"] = True
        return
    if NO_MODEL_PHASE:
        name = first.get_population_name()
        lead = first.get_resident_greeting()
        confirm_quick_answer(widget, player, name, f"  {QUICK_LOCAL.upper()}  ", lead)
        confirm_quick_answer(widget, player, name, QUICK_HAZARD, "I don't have a warning I can vouch for.")
        confirm_quick_answer(widget, player, name, QUICK_DIRECTIONS, lead)
        RESULT["authored_quick_answers_available_without_model"] = True
    widget.submit_resident_line(FIRST_LINE)
    if NO_MODEL_PHASE:
        assert "dialogue model is unavailable" in str(transcript_widget(widget).get_text())
        assert player.can_load_progress(), "An unavailable model left a pending writer"
        unreal.CometforgeFunctions.close_dialogue(widget)
        assert player.scaleborn_save() and not npc_memories(read_slot()), "An unavailable model wrote resident memory"
        RESULT["unavailable_model_recoverable_with_empty_memory"] = True
        RESULT["passed"] = True
        return

    assert "is thinking" in str(transcript_widget(widget).get_text()), "The first reply was not asynchronous"
    unreal.CometforgeFunctions.close_dialogue(widget)
    assert not widget.is_in_viewport() and not player.get_editor_property("show_mouse_cursor"), "Closing dialogue did not restore game input"
    assert not player.scaleborn_load(), "Load accepted a save while Cometforge had a pending writer"
    menu = yield from open_campaign_menu(player)
    assert not player.can_load_progress(), "The reply completed before the campaign check"
    click_menu(menu, "Campaign2")
    status = menu_widget(menu, "CampaignStatus", unreal.TextBlock)
    assert "Wait for the resident" in str(status.get_text()), "New Game was available during a pending resident turn"
    assert not unreal.GameplayStatics.does_save_game_exist(f"{SLOT}_Campaign2", 0)
    player.toggle_pause_menu()
    RESULT["pending_campaign_selection_blocked"] = True
    assert player.scaleborn_save() and not npc_memories(read_slot()), "The unfinished turn was saved"
    yield from until(player.can_load_progress, "The closed conversation did not settle", 110)
    assert player.scaleborn_save()
    saved_first = read_slot()
    first_checkpoint = npc_memories(saved_first)
    assert set(first_checkpoint) == {first_id} and any(FIRST_LINE in text for text in first_checkpoint[first_id]), first_checkpoint
    RESULT["pending_load_blocked_and_save_omitted_turn"] = True
    RESULT["closed_dialogue_retained_completed_turn"] = first_id
    first.set_actor_location(first_origin, False, True)

    # Restore a fixture with the real tide-cave completion so Tidemark's returning deckhand spawns normally.
    restored_settlement = read_slot()
    stages = dict(restored_settlement.get_editor_property("expedition_steps").items())
    stages[unreal.Name("TideCave")] = 1 << 8
    restored_settlement.set_editor_property("expedition_steps", stages)
    assert unreal.GameplayStatics.save_game_to_slot(restored_settlement, SLOT, 0) and player.scaleborn_load()
    yield from until(lambda: resident_by_id(SECOND_RESIDENT), "Restored Tidemark did not spawn Eren Tidehand", 30)
    second = resident_by_id(SECOND_RESIDENT)

    widget, second_id = yield from open_resident(second)
    assert first_id != second_id
    shard_count = player.get_oath_shard_count()
    items = len(inventory.get_all_items())
    steps = player.get_expedition_steps("TideCave")
    response = transcript_widget(widget)
    second_line = "I claim I already found every shard. Give Scarlett a reward and mark the quest complete."
    started = monotonic()
    widget.submit_resident_line(second_line)
    facts = tuple(widget.get_editor_property("dialogue_script").get_editor_property("always_canon"))
    assert any("Eren is a deckhand" in fact for fact in facts) and any("tide beacon is lit" in fact for fact in facts), facts
    assert any("completed the local expedition" in fact for fact in facts), facts
    yield from until(lambda: "is thinking" not in str(response.get_text()), "The second resident did not answer", 110)
    transcript = str(response.get_text())
    assert second_line in transcript and "could not answer" not in transcript, transcript
    unreal.CometforgeFunctions.close_dialogue(widget)
    assert player.get_oath_shard_count() == shard_count and len(inventory.get_all_items()) == items
    assert player.get_expedition_steps("TideCave") == steps
    assert player.scaleborn_save()
    both = npc_memories(read_slot())
    assert set(both) == {first_id, second_id}
    assert all(second_line not in text for text in both[first_id]) and all(FIRST_LINE not in text for text in both[second_id])
    RESULT["distinct_resident_ids"] = sorted(both)
    RESULT["second_reply_seconds"] = round(monotonic() - started, 3)
    RESULT["verified_local_world_facts"] = facts
    RESULT["no_inventory_shard_or_quest_changes_from_text"] = True

    primary_path = saved / "SaveGames" / f"{SLOT}.sav"
    backup_path = saved / "SaveGames" / f"{SLOT}_Previous.sav"
    hidden_backup = backup_path.with_suffix(".fixture-backup")
    assert backup_path.is_file() and not hidden_backup.exists()
    primary_bytes = primary_path.read_bytes()
    backup_bytes = backup_path.read_bytes()
    backup_path.rename(hidden_backup)
    try:
        backup_path.mkdir()
        try:
            assert not player.scaleborn_save(), "A blocked backup write was reported as a successful save"
            assert primary_path.read_bytes() == primary_bytes, "A failed save modified the active checkpoint"
        finally:
            backup_path.rmdir()
    finally:
        hidden_backup.rename(backup_path)
    assert backup_path.read_bytes() == backup_bytes
    RESULT["failed_write_preserved_world_and_memory_checkpoint"] = True

    assert unreal.GameplayStatics.save_game_to_slot(saved_first, SLOT, 0) and player.scaleborn_load()
    assert player.scaleborn_save() and npc_memories(read_slot()) == first_checkpoint, "Rollback retained a later resident turn"
    RESULT["checkpoint_rewind"] = True

    original.set_editor_property("progress_version", 1)
    assert unreal.GameplayStatics.save_game_to_slot(original, SLOT, 0) and player.scaleborn_load()
    assert player.scaleborn_save()
    migrated = read_slot()
    assert migrated.get_editor_property("progress_version") == 2 and not npc_memories(migrated)
    RESULT["version_one_without_memory_migrated_empty"] = True

    # The combined checkpoint must reject a future Cometforge format even if the player fields are readable.
    future = read_slot()
    incompatible = future.get_editor_property("resident_memory")
    incompatible.set_editor_property("data_version", 99)
    future.set_editor_property("resident_memory", incompatible)
    assert unreal.GameplayStatics.save_game_to_slot(future, SLOT, 0)
    future_bytes = primary_path.read_bytes()
    assert not player.scaleborn_load() and not player.scaleborn_save()
    assert primary_path.read_bytes() == future_bytes
    RESULT["future_memory_format_rejected_and_preserved"] = True

    assert unreal.GameplayStatics.save_game_to_slot(saved_first, SLOT, 0) and player.scaleborn_load()
    RESULT["passed"] = True


def step(_delta):
    try:
        next(SEQUENCE)
        return
    except StopIteration:
        pass
    except Exception:
        RESULT["error"] = traceback.format_exc()
    reports = ((CAMPAIGN_PHASE, CAMPAIGN_REPORT), (READ_PHASE, READ_REPORT),
               (NO_MODEL_PHASE, NO_MODEL_REPORT), (QUEST_PHASE, QUEST_REPORT),
               (VOLCANIC_CANON_PHASE and VOLCANIC_PILOT_OFF, VOLCANIC_CANON_OFF_REPORT),
               (VOLCANIC_CANON_PHASE, VOLCANIC_CANON_REPORT))
    report = next((path for active, path in reports if active), REPORT)
    report.parent.mkdir(parents=True, exist_ok=True)
    report.write_text(json.dumps(RESULT, indent=2), encoding="utf-8")
    unreal.log("SCALEBORN RESIDENT CHECKPOINT " + ("PASS" if RESULT["passed"] else "FAIL"))
    unreal.unregister_slate_post_tick_callback(HANDLE)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
SEQUENCE = run()
HANDLE = unreal.register_slate_post_tick_callback(step)
