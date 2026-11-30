"""Exercise the pause menu's isolated PIE save in two Unreal Editor processes.

Set SCALEBORN_INVENTORY_PIE_PHASE to write or read and use -ExecutePythonScript.
"""

import ast
import json
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


unreal.load_module("UMG")
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
phase = os.environ["SCALEBORN_INVENTORY_PIE_PHASE"]
report = project / "Saved" / f"inventory_persistence_{phase}.json"
slot = "ScalebornInventoryPIE"
expected_path = project / "Saved/inventory_persistence_fixture.json"
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
helpers = project / "Scripts/test_rider_animation_catalog.py"
tree = ast.parse(helpers.read_text(encoding="utf-8-sig"))
defs = [node for node in tree.body if isinstance(node, ast.FunctionDef) and node.name in {"frames", "until", "platform"}]
exec(compile(ast.Module(defs, type_ignores=[]), str(helpers), "exec"))
result = {}


def run():
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not start", 120)
    world = editor.get_game_world()
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No controller")
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(pc.get_controlled_pawn, "No rider")
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    inventory = rider.get_component_by_class(unreal.InventoryComponent)
    wheel = rider.get_component_by_class(unreal.RWWheelComponent)
    assert inventory and wheel and actions
    yield from until(lambda: len(inventory.get_all_items()) == 17, "Starter inventory did not initialize")
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    floor = platform(world)
    rider.set_actor_location_and_rotation(floor, unreal.Rotator(), False, True)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    pc.set_control_rotation(unreal.Rotator())
    yield from until(movement.is_moving_on_ground, "No test floor", 60)
    yield from frames(12)

    def tap(key):
        pc.simulate_key(key, True)
        yield from frames(3)
        pc.simulate_key(key, False)
        yield from frames(3)

    def open_pause(key="Escape"):
        yield from tap(key)
        assert unreal.GameplayStatics.is_game_paused(world), f"{key} did not pause the game"
        menu_class = unreal.load_class(None, "/Script/Scaleborn.ScalebornPauseMenu")
        return next(menu for menu in unreal.ObjectIterator(menu_class) if menu.call_method("IsInViewport"))

    def widget(menu, name):
        widget_class = unreal.load_class(None, "/Script/UMG.Widget")
        return next(part for part in unreal.ObjectIterator(widget_class)
                    if part.get_name() == name and part.get_outer() and part.get_outer().get_outer() == menu)

    def click(menu, button):
        widget(menu, button).get_editor_property("OnClicked").broadcast()

    def status(menu):
        return str(widget(menu, "SaveStatus").call_method("GetText"))

    def check_story(menu, completed, ready=()):
        title = "Shattered Oath" if len(completed) == 5 else "Shattered Oath Hilt"
        assert str(widget(menu, "StorySlot").call_method("GetText")) == f"{title}\n{len(completed)} / 5 shards collected"
        assert bool(stacks("ShatteredOathHilt")) == (len(completed) < 5)
        assert bool(stacks("ShatteredOath")) == (len(completed) == 5)
        fragments = ("ribs of a ship", "eight feet", "old battlements", "dunes swallow the road", "mountain bleeds fire")
        for index, fragment in enumerate(fragments):
            assert fragment in str(widget(menu, f"OathTaskClue{index}").call_method("GetText"))
            if index in completed:
                expected = "Complete"
            elif index in ready:
                expected = "Ready to claim"
            else:
                expected = "Pending"
            assert str(widget(menu, f"OathTaskState{index}").call_method("GetText")) == expected

    def stacks(name):
        return [item for item in inventory.get_all_items() if item.get_item_data().get_name() == name]

    def add(data, count):
        before = sum(item.get_count() for item in stacks(data.get_name()))
        inventory.add_item(data, count)
        assert sum(item.get_count() for item in stacks(data.get_name())) - before == count

    def held_model():
        held = next(part for part in rider.get_components_by_class(unreal.StaticMeshComponent) if part.get_name() == "HeldWeapon")
        return held.get_editor_property("static_mesh").get_name()

    def world_cow():
        return next((actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornRiderInteractable)
                     if actor.get_editor_property("interaction") == unreal.ScalebornInteraction.COW), None)

    def collect_shard(index, gate):
        assert pc.mark_oath_boss_defeated(gate)
        count = pc.get_oath_shard_count()
        statics = unreal.get_default_object(unreal.GameplayStatics)
        scaling = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        transform = unreal.Transform()
        transform.translation = rider.get_actor_location() + unreal.Vector(115, 0, -85)
        shard = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, unreal.ScalebornOathShard.static_class(), transform,
            unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scaling))
        shard.set_editor_property("shard_index", index)
        statics.call_method("FinishSpawningActor", args=(shard, transform, scaling))
        yield from until(lambda: "Claim Shattered Oath shard" in pc.get_traversal_prompt(), f"No shard prompt at {gate}")
        yield from tap("E")
        yield from until(lambda: pc.get_oath_shard_count() == count + 1, f"Could not collect {gate}")
        shard.destroy_actor()

    if phase == "write":
        assert not unreal.GameplayStatics.does_save_game_exist(slot, 0), "The isolated PIE slot already exists"
        menu = yield from open_pause()
        check_story(menu, set())
        click(menu, "LoadButton")
        assert status(menu) == "No saved game yet."
        click(menu, "ResumeButton")
        assert not unreal.GameplayStatics.is_game_paused(world)
        yield from tap("O")
        assert actions.get_equipped_weapon() != unreal.ScalebornRiderWeapon.SHATTERED_OATH
        assert not any(part.is_visible() and part.static_mesh and part.static_mesh.get_name() == "SM_ShatteredHilt"
                       for part in rider.get_components_by_class(unreal.StaticMeshComponent))
        assert pc.mark_oath_boss_defeated("Oath.Cave")
        menu = yield from open_pause("F4")
        check_story(menu, set(), {1})
        click(menu, "ResumeButton")
        yield from collect_shard(1, "Oath.Cave")
        cow = world_cow()
        assert cow, "No beach cow is available"
        cow.set_actor_location_and_rotation(rider.get_actor_location() + unreal.Vector(143, -56, -86),
                                            unreal.Rotator(), False, True)
        yield from until(lambda: "Milk cow" in pc.get_traversal_prompt(), "Could not target the cow", 10)
        yield from tap("E")
        yield from until(lambda: actions.get_milk_collected() == 1, "Milking did not collect the item", 20)
        add(stacks("Milk")[0].get_item_data(), 8)
        stacks("Milk")[0].set_durability(73.0)
        medkit = unreal.load_asset("/AdvancedInventorySystem/AdvancedInventorySystem/UI/DA_MedKit")
        assert medkit, "The asset-backed inventory fixture did not load"
        add(medkit, 1)
        assert inventory.remove_item(stacks("Axe")[0], 1)
        yield from until(lambda: "Milk cow" not in pc.get_traversal_prompt(), "Cow interaction did not finish")
        yield from frames(100)
        yield from tap("Slash")
        yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.POLEARM, "Staff did not equip")
        first_model = held_model()
        yield from tap("Four")
        model = held_model()
        assert model != first_model, "The staff variant did not change"
        assert pc.mark_oath_boss_defeated("Oath.Desert")
        menu = yield from open_pause("Gamepad_Special_Right")
        check_story(menu, {1}, {3})
        click(menu, "SaveButton")
        assert status(menu) == "Game saved."
        click(menu, "ResumeButton")
        assert unreal.GameplayStatics.does_save_game_exist(slot, 0), "No save file was written"
        expected = {"milk": sorted([item.get_count(), round(item.get_durability())] for item in stacks("Milk")),
                    "model": model}
        expected_path.write_text(json.dumps(expected), encoding="utf-8")
        result.update(expected)
    elif phase == "read":
        expected = json.loads(expected_path.read_text(encoding="utf-8"))
        assert not stacks("Milk") and stacks("Axe"), "Second session did not start from fresh gameplay state"
        menu = yield from open_pause("F4")
        check_story(menu, set())
        click(menu, "LoadButton")
        assert status(menu) == "Game loaded." and unreal.GameplayStatics.is_game_paused(world)
        check_story(menu, {1}, {3})
        click(menu, "ResumeButton")
        assert pc.is_oath_boss_defeated("Oath.Cave"), "Existing Shattered Oath progress was discarded"
        assert actions.get_milk_collected() == 9
        assert sorted([item.get_count(), round(item.get_durability())] for item in stacks("Milk")) == expected["milk"]
        assert len(stacks("DA_MedKit")) == 1 and stacks("DA_MedKit")[0].get_count() == 1
        assert not stacks("Axe"), "Load incorrectly re-seeded a removed weapon"
        assert actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.POLEARM
        assert held_model() == expected["model"]
        wheel.open_wheel()
        assert wheel.is_wheel_open(), "Wheel did not open after load"
        entries = wheel.get_shown_entries()
        active = wheel.get_shown_active_index()
        assert active >= 0 and str(entries[active].id) == "Staff" and entries[active].equipped
        wheel.select_index(next(i for i, entry in enumerate(entries) if str(entry.id) == "NextPage"))
        wheel.open_wheel()
        assert "Axe" not in {str(entry.id) for entry in wheel.get_shown_entries()}
        assert "ShatteredOath" not in {str(entry.id) for entry in wheel.get_shown_entries()}
        entries = wheel.get_shown_entries()
        wheel.select_index(next(i for i, entry in enumerate(entries) if str(entry.id) == "NextPage"))
        wheel.open_wheel()
        assert "ShatteredOath" not in {str(entry.id) for entry in wheel.get_shown_entries()}
        assert pc.scaleborn_load(), "Repeated load failed with wheel open"
        assert not wheel.is_wheel_open()
        assert actions.get_milk_collected() == 9, "Repeated load duplicated items"
        result.update(milk=expected["milk"], asset_backed_item=True, model=held_model(),
                      wheel_active="Staff", removed_weapon_omitted=True, existing_oath_progress=True,
                      pause_save_and_load=True, story_slot=True, shard_checklist_restored=True,
                      unclaimed_guardian_victory_restored=True)

        for index, gate in ((0, "Oath.Wreck"), (2, "Oath.Keep"), (3, "Oath.Desert"), (4, "Oath.Volcano")):
            yield from collect_shard(index, gate)
            if index < 4:
                assert stacks("ShatteredOathHilt") and not stacks("ShatteredOath")
        assert stacks("ShatteredOath") and not stacks("ShatteredOathHilt")
        assert actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.POLEARM
        menu = yield from open_pause()
        check_story(menu, {0, 1, 2, 3, 4})
        click(menu, "ResumeButton")
        yield from tap("O")
        yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.SHATTERED_OATH,
                         "Restored sword did not unlock")
        assert held_model() == "SM_RestoredShatteredOath"
        result["restored_sword_unlocks_on_fifth_shard"] = True
        result["completed_checklist_retained"] = True
    else:
        raise ValueError(phase)
    result["passed"] = True


cases = run()
last_time = None


def tick(_delta):
    global last_time
    if world := editor.get_game_world():
        now = unreal.GameplayStatics.get_real_time_seconds(world)
        if now == last_time:
            return
        last_time = now
    try:
        next(cases)
        return
    except StopIteration:
        pass
    except Exception:
        result.update(passed=False, error=traceback.format_exc())
    report.write_text(json.dumps(result, indent=2), encoding="utf-8")
    unreal.log(f"SCALEBORN INVENTORY {phase} {json.dumps(result)}")
    unreal.unregister_slate_post_tick_callback(callback)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
callback = unreal.register_slate_post_tick_callback(tick)
