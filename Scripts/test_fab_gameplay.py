"""Smoke-test the Fab gameplay routes and imported attacks in Pirate Beach PIE."""

import ast
import json
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
resident_only = os.getenv("SCALEBORN_FAB_SCENARIO") == "resident_response"
report_path = project / "Saved/PlanVerification/resident_response.json" if resident_only else project / "Saved/fab_gameplay_playtest.json"
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
report = {}
helpers = project / "Scripts/test_rider_animation_catalog.py"
tree = ast.parse(helpers.read_text(encoding="utf-8-sig"))
defs = [node for node in tree.body if isinstance(node, ast.FunctionDef) and node.name in {"frames", "until", "platform"}]
exec(compile(ast.Module(defs, type_ignores=[]), str(helpers), "exec"))


def record(name, case):
    try:
        report[name] = {"passed": True, **(yield from case)}
    except Exception:
        report[name] = {"passed": False, "error": traceback.format_exc()}
    unreal.log(f"SCALEBORN FAB {name} {json.dumps(report[name])}")
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")


def run():
    if resident_only:
        saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())).resolve()
        root = Path(os.environ["SCALEBORN_RESIDENT_FIXTURE_ROOT"]).resolve()
        assert root.name.startswith("ScalebornResidentVerification-") and saved == root / "Saved", "An isolated -UserDir is required for generated replies"
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    yield from until(editor.get_game_world, "PIE did not start", 120)
    world = editor.get_game_world()
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No player controller")
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(pc.get_controlled_pawn, "No rider")
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    start = platform(world)

    def key(name, down):
        pc.simulate_key(name, down)

    def tap(name):
        key(name, True)
        yield from frames(3)
        key(name, False)
        yield from frames(3)

    def place():
        movement.stop_movement_immediately()
        rider.set_actor_location_and_rotation(start, unreal.Rotator(), False, True)
        pc.set_control_rotation(unreal.Rotator())
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from until(movement.is_moving_on_ground, "No test floor")
        yield from frames(10)

    def active():
        return str(animation.get_active_rider_animation())

    def wait_clip(name):
        yield from until(lambda: active() == name, f"Expected {name}", 6)

    def spawn(actor_type, location, yaw=0):
        transform = unreal.Transform()
        transform.translation = location
        transform.rotation = unreal.Rotator(yaw=yaw).quaternion()
        statics = unreal.get_default_object(unreal.GameplayStatics)
        scale = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        actor = statics.call_method("BeginDeferredActorSpawnFromClass", args=(
            world, actor_type.static_class(), transform,
            unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale))
        statics.call_method("FinishSpawningActor", args=(actor, transform, scale))
        return actor

    def sentry(x, y=0):
        actor = spawn(unreal.ScalebornBeachSentry, rider.get_actor_location() + unreal.Vector(x, y, 0),
                      180 if x > 0 else 0)
        actor.set_actor_tick_enabled(False)
        return actor

    def catalog_case():
        clips = {str(name) for name in pc.get_rider_animation_catalog()}
        pair_ids = {clip.rsplit("/", 1)[0] for clip in clips if clip.startswith("Paired/")}
        counts = {kind: sum(scene.startswith(f"Paired/{kind}_") for scene in pair_ids)
                  for kind in ("Takedown", "Tackle", "Shove")}
        assert counts == {"Takedown": 12, "Tackle": 8, "Shove": 4}, counts
        assert all(f"{scene}/{role}" in clips for scene in pair_ids for role in ("Attacker", "Victim"))
        assert all(f"Fab/Paragon/{name}" in clips for name in ("CrowdSpin", "SwordSweepHeavy", "DashSlash"))
        yield
        return {"pairs": counts}

    def weapon_wheel():
        yield from place()
        wheel = rider.get_component_by_class(unreal.RWWheelComponent)
        inventory = rider.get_component_by_class(unreal.InventoryComponent)
        assert wheel and inventory, "Wheel or inventory component missing"
        weapon_items = len(inventory.get_all_items())
        assert weapon_items >= 16, weapon_items
        key("F4", True)
        try:
            yield from until(wheel.is_wheel_open, "F4 did not open the equipped rider's weapon wheel", 10)
            entries = [str(entry.id) for entry in wheel.get_shown_entries()]
            assert "Axe" in entries, entries
            assert wheel.select_index(entries.index("Axe")), "Could not choose the axe"
            assert actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.AXE
        finally:
            key("F4", False)
        yield from tap("Two")
        return {"inventory_items": weapon_items, "selected": "Axe"}

    def crowd_attack():
        yield from place()
        yield from tap("R")
        yield from until(lambda: actions.get_blade_style() == unreal.ScalebornBladeStyle.DUAL, "Dual blades did not draw")
        yield from until(lambda: active() != "Combat/Sword/Draw", "Draw did not end")
        yield from frames(45)
        front, rear = sentry(130), sentry(-130)
        try:
            before = [enemy.get_health() for enemy in (front, rear)]
            key("V", True)
            try:
                yield from wait_clip("Fab/Paragon/CrowdSpin")
            finally:
                key("V", False)
            yield from until(lambda: front.get_health() < before[0] and rear.get_health() < before[1],
                             "Crowd spin did not hit both sides", 6)
            return {"front_damage": before[0] - front.get_health(), "rear_damage": before[1] - rear.get_health()}
        finally:
            front.destroy_actor()
            rear.destroy_actor()

    def dash_attack():
        yield from until(lambda: active() != "Fab/Paragon/CrowdSpin", "Crowd spin did not finish")
        yield from place()
        key("LeftShift", True)
        key("W", True)
        try:
            yield from until(lambda: rider.get_velocity().length() > 325, "Rider did not sprint")
            before = rider.get_actor_location()
            key("LeftMouseButton", True)
            yield from wait_clip("Fab/Paragon/DashSlash")
            key("LeftMouseButton", False)
            key("W", False)
            yield from until(lambda: (rider.get_actor_location() - before).length() > 195, "Dash did not close the gap", 5)
            return {"distance_cm": round((rider.get_actor_location() - before).length())}
        finally:
            for name in ("LeftMouseButton", "W", "LeftShift"):
                key(name, False)

    def sword_heavy():
        yield from until(lambda: active() != "Fab/Paragon/DashSlash", "Dash did not finish")
        yield from place()
        yield from tap("Equals")
        yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.GREAT_SWORD, "Greatsword did not equip")
        yield from frames(70)
        key("LeftAlt", True)
        try:
            yield from wait_clip("Fab/Paragon/SwordSweepHeavy")
        finally:
            key("LeftAlt", False)
        yield from until(lambda: active() != "Fab/Paragon/SwordSweepHeavy", "Sword heavy did not finish")
        yield from tap("Equals")
        yield from until(lambda: actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.NONE, "Greatsword did not stow")
        return {"played": "SwordSweepHeavy"}

    def paired_scene(kind):
        yield from place()
        target = sentry(95 if kind == "Shove" else 335 if kind == "Tackle" else 135)
        try:
            yield from until(target.get_component_by_class(unreal.CharacterMovementComponent).is_moving_on_ground, "Sentry did not ground")
            before = target.get_health()
            if kind == "Tackle":
                key("LeftShift", True)
                key("W", True)
                yield from until(lambda: rider.get_velocity().length() >= 245, "Rider did not reach tackle speed")
            if kind == "Shove":
                key("LeftAlt", True)
                yield from frames(2)
            attack = "V" if kind == "Shove" else "E"
            key(attack, True)
            try:
                yield from until(lambda: active().startswith(f"Paired/{kind}_"), f"{kind} did not play", 6)
                attacker_clip = active()
                victim_clip = str(target.get_active_animation())
                assert victim_clip == attacker_clip.replace("/Attacker", "/Victim"), (attacker_clip, victim_clip)
                yield from until(lambda: target.get_health() < before, f"{kind} did not complete", 8)
                return {"attacker": attacker_clip, "victim": victim_clip, "damage": before - target.get_health()}
            finally:
                key(attack, False)
        finally:
            for name in ("LeftAlt", "W", "LeftShift"):
                key(name, False)
            target.destroy_actor()

    def waypoint():
        compass = pc.get_component_by_class(unreal.SolidCompassComponent)
        assert compass and compass.get_editor_property("compass_widget_ref"), "Solid Compass did not start"
        at = rider.get_actor_location()
        map_library = unreal.ScalebornWorldMapLibrary
        assert map_library.set_map_waypoint(world, unreal.Vector2D(at.x + 500, at.y)), "Could not set map waypoint"
        indicator = pc.get_component_by_class(unreal.CompassIndicatorComponent)
        assert indicator and abs(indicator.get_world_location().x - at.x - 500) < 1, "Compass did not receive waypoint"
        map_library.clear_map_waypoint(world)
        assert not pc.get_component_by_class(unreal.CompassIndicatorComponent), "Clear left a compass marker"
        yield
        return {"compass_widget": True, "waypoint_set_and_cleared": True}

    def interaction():
        yield from place()
        door = spawn(unreal.ScalebornRiderInteractable,
                     rider.get_actor_location() + unreal.Vector(140, 0, -90))
        component = rider.get_component_by_class(unreal.InteractionComponent)
        try:
            assert component, "Advanced Interaction component missing"
            yield from until(lambda: component.get_editor_property("current_interactable_actor") == door,
                             "Advanced Interaction trace did not acquire the door", 5)
            yield from tap("E")
            yield from until(door.is_activated, "E did not open the traced door", 5)
            return {"traced_and_opened": True}
        finally:
            door.destroy_actor()

    def rope():
        yield from place()
        target = sentry(430)
        try:
            yield from tap("Insert")
            rope_component = rider.get_component_by_class(unreal.RopeComponent)
            assert rope_component, "Dynamic Rope was not attached"
            yield from until(lambda: rope_component.get_phase() == unreal.RopePhase.WRAPPED,
                             "Rope did not wrap the aimed sentry", 8)
            yield from tap("Insert")
            yield from until(lambda: rope_component.get_phase() == unreal.RopePhase.FREE,
                             "Rope did not release", 5)
            return {"wrapped_sentry_and_released": True}
        finally:
            target.destroy_actor()

    def weather():
        pc.scaleborn_storm(True)
        storm_class = unreal.VolumetricSuperStormActor
        actors = unreal.GameplayStatics.get_all_actors_of_class(world, storm_class)
        assert len(actors) == 1, len(actors)
        actor = actors[0]
        actor.set_dissolution_animation_duration(.1)
        pc.scaleborn_storm(False)
        yield from until(lambda: not unreal.GameplayStatics.get_all_actors_of_class(world, storm_class),
                         "Storm did not dissolve", 8)
        return {"formed_and_dissolved": True}

    def dialogue():
        yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) > 1.5, "The Pirate Beach spawn never settled")
        friendly = [actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornPopulationCharacter)
                    if actor.get_resident_greeting()]
        assert friendly, "No resident loaded"
        yield from place()
        resident = friendly[0]
        resident.set_actor_tick_enabled(False)
        resident_move = resident.get_component_by_class(unreal.CharacterMovementComponent)
        resident_move.disable_movement()
        target = rider.get_actor_location() + unreal.Vector(150, 0, 0)
        resident.set_actor_location(target, False, True)
        assert (resident.get_actor_location() - target).length() < 1.0, "The resident did not reach the fixture"
        yield from until(pc.can_load_progress, "Scarlett was busy before the interaction")
        yield from frames(12)
        npc_id = str(resident.get_population_id())
        def find_dialogue():
            return next((item for item in unreal.ObjectIterator(unreal.CometforgeDialogueWidget)
                         if str(item.get_editor_property("npc_id")).endswith(npc_id) and item.is_in_viewport()), None)
        yield from tap("E")
        yield from until(find_dialogue, f"Dialogue did not open for {resident.get_population_name()}. Prompt was {pc.get_traversal_prompt()!r}")
        widget = find_dialogue()
        script = widget.get_editor_property("dialogue_script")
        assert script.get_editor_property("entries")[0].lines[0] == resident.get_resident_greeting()
        evidence = {"resident": resident.get_population_name(), "resident_id": str(widget.get_editor_property("npc_id"))}
        try:
            if resident_only:
                reply_view = next((item for item in unreal.ObjectIterator(unreal.TextBlock)
                                   if item.get_name() == "NpcReply" and item.get_outer()
                                   and item.get_outer().get_outer() == widget), None)
                assert reply_view, "The transcript widget did not load"
                greeting = str(reply_view.call_method("GetText"))
                assert resident.get_resident_greeting() in greeting, greeting
                prompt = "In one sentence, how would you describe this place to Scarlett?"
                attempted_duplicate = "This input should be ignored while the resident is thinking."
                before = unreal.GameplayStatics.get_time_seconds(world)
                inventory = rider.get_component_by_class(unreal.InventoryComponent)
                item_count = len(inventory.get_all_items()) if inventory else 0
                started = monotonic()
                submit = getattr(widget, "submit_resident_line", widget.submit)
                submit(prompt)
                transcript = lambda: str(reply_view.call_method("GetText"))
                assert "is thinking" in transcript()
                submit(attempted_duplicate)
                yield from until(lambda: "is thinking" not in transcript(), "The resident did not answer", 100)
                elapsed = monotonic() - started
                _, separator, reply = transcript().partition(f"Scarlett: {prompt}\n{resident.get_population_name()}: ")
                assert separator and reply.strip() and "[Cometforge]" not in reply, transcript()
                assert attempted_duplicate not in transcript()
                assert not inventory or len(inventory.get_all_items()) == item_count
                advanced = unreal.GameplayStatics.get_time_seconds(world) - before
                assert advanced > 0.0, "World simulation did not advance during the request"
                evidence.update({"greeting": greeting, "submitted": prompt, "reply": reply, "elapsed_seconds": round(elapsed, 3),
                                 "simulation_seconds": round(advanced, 3), "duplicate_blocked": True})
        finally:
            unreal.CometforgeFunctions.close_dialogue(widget)
        assert not widget.is_in_viewport(), "Dialogue remained on screen after closing"
        return evidence

    if resident_only:
        yield from record("generated_resident_reply", dialogue())
        return

    for name, case in (("catalog", catalog_case()), ("weapon_wheel", weapon_wheel()), ("crowd_spin", crowd_attack()),
                       ("dash_slash", dash_attack()), ("sword_sweep", sword_heavy()), ("takedown", paired_scene("Takedown")),
                       ("tackle", paired_scene("Tackle")), ("shove", paired_scene("Shove")), ("waypoint", waypoint()),
                       ("interaction", interaction()), ("rope", rope()), ("dialogue", dialogue()), ("weather", weather())):
        yield from record(name, case)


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
        report["setup"] = {"passed": False, "error": traceback.format_exc()}
    report_path.write_text(json.dumps(report, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
