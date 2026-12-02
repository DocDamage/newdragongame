"""Visit the two authored Fab locations through Scarlett's normal input."""

import ast
import json
from math import atan2, cos, degrees, radians, sin
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
REPORT = {"passed": False, "checks": [], "entrances": {}}
SELECTION = os.environ.get("SCALEBORN_FAB_TEST", "both")
assert SELECTION in {"both", "home", "temple"}, SELECTION
HOMESTEAD = os.environ.get("SCALEBORN_TEST_HOMESTEAD") == "1"
REPORT_NAME = "homestead" if HOMESTEAD else ("fab_locations" if SELECTION == "both" else f"fab_{SELECTION}")
if HOMESTEAD:
    unreal.load_module("UMG")


def checked(message):
    REPORT["checks"].append(message)
    unreal.log(f"SCALEBORN FAB LOCATIONS: {message}")


def until(condition, message, timeout=50):
    deadline = monotonic() + timeout
    while not condition():
        assert monotonic() < deadline, message
        yield


def frames(count):
    for _ in range(count):
        yield


def run():
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE did not start", 180)
    world = EDITOR.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    half = rider.capsule_component.get_scaled_capsule_half_height()

    def actors(tag):
        return unreal.GameplayStatics.get_all_actors_with_tag(world, tag)

    def place(point, yaw=0):
        rider.set_actor_location(point, sweep=False, teleport=True)
        rotation = unreal.Rotator(yaw=yaw)
        rider.set_actor_rotation(rotation, True)
        player.set_control_rotation(rotation)
        movement.stop_movement_immediately()
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)

    def settle(point, yaw=0):
        place(point + unreal.Vector(0, 0, half + 9), yaw)
        yield from until(movement.is_moving_on_ground, f"No walkable floor at {point}")
        assert abs(rider.get_actor_location().z - point.z - half) < 55, rider.get_actor_location()

    def tap(key):
        player.simulate_key(key, True)
        yield from frames(3)
        player.simulate_key(key, False)
        yield from frames(3)

    def chord(modifier, key):
        player.simulate_key(modifier, True)
        try:
            yield from frames(3)
            yield from tap(key)
        finally:
            player.simulate_key(modifier, False)

    def walk_until(condition, message):
        player.simulate_key("W", True)
        try:
            yield from until(condition, message, 25)
        except AssertionError as error:
            raise AssertionError(f"{message} at {rider.get_actor_location()}") from error
        finally:
            player.simulate_key("W", False)
        movement.stop_movement_immediately()

    def enter(exterior_tag, floor_tag, title):
        yield from until(lambda: actors(exterior_tag), f"No entrance for {title}", 360)
        door, = actors(exterior_tag)
        outward = door.get_actor_forward_vector()
        at = door.get_actor_location()
        REPORT["entrances"][title] = at.to_tuple()
        yield from settle(at + outward * 145, degrees(atan2(-outward.y, -outward.x)))
        yield from until(lambda: title in player.get_traversal_prompt(), f"No entrance prompt for {title}")
        yield from tap("E")
        yield from until(lambda: actors(floor_tag) and abs(rider.get_actor_location().z - at.z) > 4000,
                         f"Entrance did not transport Scarlett to {title}", 180)
        yield from until(movement.is_moving_on_ground, f"Arrival floor is missing in {title}")
        checked(f"{title} opens via E and lands on a walkable floor")
        return door

    def leave(door, destination):
        exits = actors("ScalebornLocationExit")
        exit_marker = min(exits, key=lambda actor: (actor.get_actor_location() - rider.get_actor_location()).length())
        # Face away from the porch planters so their interaction doesn't take focus.
        yield from settle(exit_marker.get_actor_location(), 90 if destination == "Pirate Beach" else 0)
        yield from until(lambda: destination in player.get_traversal_prompt(),
                         f"No exit prompt for {destination} at {exit_marker.get_actor_location()}", 10)
        yield from tap("E")
        yield from until(lambda: (rider.get_actor_location() - door.get_actor_location()).length() < 320,
                         f"Exit did not return Scarlett to {destination}")
        yield from until(movement.is_moving_on_ground, f"Scarlett did not land at {destination}")
        checked(f"Exit returns to {destination}")

    def homestead(home):
        animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
        def current_clip():
            return str(animation.get_active_rider_animation())

        prompt = player.get_traversal_prompt
        count = player.get_home_supply_count
        slot = "ScalebornInventoryPIE"
        assert not unreal.GameplayStatics.does_save_game_exist(slot, 0), "Run with a fresh -saveddirsuffix"
        bays = actors("ScalebornHomesteadBay")
        assert len(bays) == 6, [site.get_actor_location().to_tuple() for site in bays]
        wood, = actors("ScalebornHomesteadWoodpile")

        def face(site, label):
            at = site.get_actor_location()
            labels = (label,) if isinstance(label, str) else label
            for angle in (0, 180, 90, 270, 45, 135, 225, 315):
                point = at + unreal.Vector(-140 * cos(radians(angle)), -140 * sin(radians(angle)), 0)
                hit = unreal.SystemLibrary.line_trace_single(
                    world, point + unreal.Vector(0, 0, 73), point - unreal.Vector(0, 0, 88),
                    unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [rider], unreal.DrawDebugTrace.NONE, True)
                if not hit:
                    continue
                ground = hit.to_tuple()
                if ground[7].z > .75 and abs(ground[4].z - at.z) < 45:
                    yield from settle(ground[4], angle)
                    yield from frames(10)
                    if any(text.lower() in prompt().lower() for text in labels):
                        return
            raise AssertionError(f"No '{label}' prompt at {site.get_actor_location()}. Last prompt: {prompt()}")

        def choose(label, limit=6, gamepad=False):
            for _ in range(limit):
                if label in prompt():
                    return
                if gamepad:
                    yield from tap("Gamepad_DPad_Right")
                else:
                    yield from chord("LeftShift", "E")
            assert label in prompt(), (label, prompt())

        def build(site, label, gamepad=False):
            yield from face(site, "Build")
            yield from choose(f"Build {label}", gamepad=gamepad)
            yield from tap("Gamepad_FaceButton_Top" if gamepad else "E")
            yield from until(site.get_vendor_actor, f"Failed to place {label}", 8)

        def pause_widgets(kind):
            menu_class = unreal.load_class(None, "/Script/Scaleborn.ScalebornPauseMenu")
            menu = next(menu for menu in unreal.ObjectIterator(menu_class) if menu.call_method("IsInViewport"))
            widget_class = unreal.load_class(None, f"/Script/UMG.{kind}")
            return (widget for widget in unreal.ObjectIterator(widget_class)
                    if widget.get_outer() and widget.get_outer().get_outer() == menu)

        def click(name):
            next(widget for widget in pause_widgets("Button") if widget.get_name() == name).get_editor_property("OnClicked").broadcast()

        def use_from_inventory(label):
            yield from tap("Escape")
            assert unreal.GameplayStatics.is_game_paused(world)
            for button in pause_widgets("Button"):
                child = button.get_child_at(0)
                if isinstance(child, unreal.TextBlock) and label in str(child.call_method("GetText")).lower():
                    button.get_editor_property("OnClicked").broadcast()
                    return
            raise AssertionError(f"Missing inventory action {label}")

        hemp, cannabis, barrel, chest, rack, spare = [actors(f"WorkshopBay{x}")[0] for x in range(1, 7)]
        yield from face(spare, "Build garden bed")
        choices = []
        for _ in range(4):
            choices.append(prompt())
            yield from chord("LeftShift", "E")
        assert "Build garden bed" in prompt() and all("irrigated" not in p and "smoker" not in p for p in choices), choices
        yield from face(wood, "Gather timber")
        yield from tap("E")
        assert count("Timber") == 6
        yield from build(hemp, "garden bed")
        yield from build(cannabis, "garden bed", gamepad=True)
        yield from face(hemp, "Plant strawberry")
        yield from choose("Plant hemp")
        yield from tap("E")
        assert current_clip() == "Mixamo/Field_Work/Plant_Tree", current_clip()
        yield from until(lambda: "Water crop" in prompt(), "The new planting animation did not finish", 8)
        yield from build(barrel, "rain barrel")
        yield from face(hemp, "Crop is growing")
        yield from face(cannabis, "Plant strawberry")
        yield from choose("Plant cannabis", gamepad=True)
        yield from tap("Gamepad_FaceButton_Top")
        yield from until(lambda: "Crop is growing" in prompt(), "Rain barrel did not water the new crop", 8)

        def cannabis_mesh():
            plants = actors("Cannabis")
            if not plants:
                return None
            plant, = plants
            mesh, = [c.get_editor_property("static_mesh") for c in plant.get_components_by_class(unreal.StaticMeshComponent)]
            return mesh.get_name()

        assert cannabis_mesh() == "SM_CannabisYoung", cannabis_mesh()
        yield from build(chest, "storage chest")
        assert count("Timber") == 0
        yield from face(chest, "Open storage chest")
        yield from tap("E")
        yield from until(lambda: unreal.GameplayStatics.is_game_paused(world), "Chest menu did not open", 8)
        pick = count("Berries")
        assert pick >= 2
        selection = next(widget for widget in pause_widgets("ComboBoxString") if widget.get_name() == "HomeStorageItem")
        selection.set_selected_option("Berries")
        click("HomeStorageDeposit")
        assert count("Berries") == pick - 1
        click("HomeStorageClose")
        yield from until(lambda: not unreal.GameplayStatics.is_game_paused(world), "Chest menu did not close", 8)
        assert player.scaleborn_save()
        assert player.transfer_home_supply("Berries", False) and count("Berries") == pick
        assert player.scaleborn_load() and count("Berries") == pick - 1
        yield from frames(8)
        assert chest.get_vendor_actor() and barrel.get_vendor_actor()
        assert player.transfer_home_supply("Berries", False) and count("Berries") == pick
        checked("Workshop builds, barrel irrigation, inventory and chest contents survive a save and load")

        yield from face(cannabis, "Crop")
        yield from until(lambda: cannabis_mesh() == "SM_CannabisMature", "Cannabis did not switch to the supplied mature mesh", 45)
        assert "Harvest crop" in prompt(), prompt()
        assert player.scaleborn_save() and player.scaleborn_load()
        yield from frames(8)
        assert cannabis_mesh() == "SM_CannabisMature", cannabis_mesh()
        yield from tap("E")
        assert count("CannabisFlower") == 2 and not cannabis_mesh()
        assert current_clip() == "Mixamo/Field_Work/Pull_Plant", current_clip()
        yield from until(lambda: current_clip() != "Mixamo/Field_Work/Pull_Plant", "Harvest did not release Scarlett", 8)
        yield from face(hemp, "Harvest crop")
        yield from tap("E")
        assert count("HempFiber") == 2
        checked("Planting and pulling crops play the new field animations through regular interaction")
        checked("Cannabis reloads with its supplied mature mesh and yields flowers while hemp yields fiber")

        yield from face(wood, ("woodpile", "timber"))
        yield from until(lambda: "Gather timber" in prompt(), "Woodpile did not replenish", 55)
        yield from tap("E")
        yield from build(rack, "drying rack")
        assert count("HempFiber") == 1 and count("Timber") == 5
        yield from face(rack, "Dry berry")
        yield from tap("E")
        yield from until(lambda: "Collect provisions" in prompt(), "Berry ration did not dry", 24)
        yield from tap("E")
        assert count("TrailRation") == 1
        stats = player.get_fab_gameplay()
        unreal.GameplayStatics.apply_damage(rider, 12, None, None, None)
        assert stats.get_health() < stats.get_max_health()
        yield from until(lambda: "Dry berry" in prompt(), "Scarlett did not recover from the hit", 8)
        yield from use_from_inventory("eat berry trail ration")
        assert count("TrailRation") == 0
        assert stats.get_health() == stats.get_max_health()
        click("ResumeButton")
        yield from choose("Cure cannabis")
        yield from tap("E")
        assert count("CannabisFlower") == 1 and "Preparing provisions" in prompt()
        assert player.scaleborn_save() and player.scaleborn_load()
        yield from until(lambda: "Collect provisions" in prompt(), "Curing batch did not resume", 27)
        yield from tap("E")
        assert count("CuredCannabis") == 1
        # The second batch can cure while Scarlett uses the first joint.
        yield from tap("E")
        assert count("CannabisFlower") == 0
        actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
        active = lambda: str(actions.get_smoking_animation())
        puffs = player.get_cannabis_puffs_remaining

        def smoking_stage(variant, stage, timeout=8):
            clip = f"AS_Smoke_{variant}_{stage}"
            yield from until(lambda: active() == clip, f"Expected {clip}, saw {active()}", timeout)

        def puff(variant, remaining, key="E"):
            yield from tap(key)
            yield from smoking_stage(variant, "Inhale")
            yield from smoking_stage(variant, "Exhale")
            assert puffs() == remaining, puffs()
            yield from smoking_stage(variant, "HoldIdle" if remaining else "Stow")

        yield from use_from_inventory("smoke cured cannabis")
        assert count("CuredCannabis") == 0 and puffs() == 10 and stats.get_health() == stats.get_max_health()
        assert not unreal.GameplayStatics.is_game_paused(world)
        yield from smoking_stage("Mixamo", "Equip")
        yield from smoking_stage("Mixamo", "Light")
        yield from smoking_stage("Mixamo", "HoldIdle")
        assert puffs() == 10 and "Take a puff" in prompt()
        prop, = rider.get_components_by_tag(unreal.StaticMeshComponent, "ScalebornCannabisJoint")
        assert prop.is_visible() and str(prop.get_attach_socket_name()) == "hand_r"

        before = rider.get_actor_location()
        player.set_control_rotation(unreal.Rotator(yaw=player.get_control_rotation().yaw + 180))
        yield from walk_until(lambda: (rider.get_actor_location() - before).length() > 36, "Scarlett could not walk with the joint")
        assert active() == "AS_Smoke_Mixamo_HoldIdle" and prop.is_visible() and puffs() == 10
        yield from puff("Mixamo", 9)
        yield from tap("Q")
        yield from smoking_stage("Mixamo", "Stow")
        yield from until(lambda: not rider.get_components_by_tag(unreal.StaticMeshComponent, "ScalebornCannabisJoint"),
                         "Joint prop survived stowing", 8)
        assert puffs() == 9 and player.scaleborn_save() and player.scaleborn_load() and puffs() == 9
        yield from use_from_inventory("resume joint")
        yield from smoking_stage("Mixamo", "HoldIdle", 10)
        assert puffs() == 9 and count("CuredCannabis") == 0
        yield from tap("LeftShift")
        assert active() == "None" and puffs() == 9
        yield from use_from_inventory("resume joint")
        yield from smoking_stage("Mixamo", "HoldIdle")
        for remaining in range(8, -1, -1):
            yield from puff("Mixamo", remaining)
        yield from until(lambda: active() == "None", "Empty joint stayed equipped", 8)
        checked("Smoking waits for input, supports walking, saves remaining puffs, and puts away the joint after ten puffs")

        yield from face(rack, "Collect provisions")
        yield from tap("E")
        assert count("CuredCannabis") == 1
        yield from use_from_inventory("smoke cured cannabis")
        yield from smoking_stage("Mannequin", "Equip")
        yield from smoking_stage("Mannequin", "Light")
        yield from smoking_stage("Mannequin", "HoldIdle")
        assert puffs() == 10
        yield from puff("Mannequin", 9, "Gamepad_FaceButton_Top")
        yield from tap("Gamepad_FaceButton_Right")
        yield from smoking_stage("Mannequin", "Stow")
        yield from until(lambda: active() == "None", "Gamepad B did not put the joint away", 8)
        yield from use_from_inventory("resume joint")
        yield from smoking_stage("Mannequin", "HoldIdle")
        yield from tap("RightMouseButton")
        assert active() == "None" and puffs() == 9
        checked("New joints alternate animation sets, and controller and combat inputs put away the Mannequin joint")

        assert player.scaleborn_save()
        completed = unreal.GameplayStatics.load_game_from_slot(slot, 0)
        completed.set_editor_property("expedition_steps", {"TideCave": 256, "SealedCistern": 256})
        assert unreal.GameplayStatics.save_game_to_slot(completed, slot, 0) and player.scaleborn_load()
        yield from build(spare, "irrigated bed")
        yield from face(spare, "Plant strawberry")
        yield from tap("E")
        assert current_clip() == "Mixamo/Field_Work/Plant_Tree", current_clip()
        yield from until(lambda: "Crop is growing" in prompt(), "Irrigated bed did not start growing after planting", 8)
        yield from face(hemp, "Plant hemp")
        yield from chord("LeftControl", "E")
        yield from build(hemp, "fish smoker")
        yield from face(hemp, "Smoke fish")
        checked("The expedition completion flags unlock irrigated beds and fish smokers")

        yield from leave(home, "Pirate Beach")
        ignored = [rider] + [actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Volume)
                             if "Water" in actor.get_name()]
        for x, y, yaw in ((1600, -2000, -90), (1200, -2000, -45), (1200, -2400, -90),
                          (2000, -3200, 90), (-9200, -10800, -135), (-7600, -6000, 90)):
            hit = unreal.SystemLibrary.line_trace_single(
                world, unreal.Vector(x, y, 1400), unreal.Vector(x, y, -500),
                unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ignored, unreal.DrawDebugTrace.NONE, True)
            if not hit:
                continue
            ground = hit.to_tuple()
            if not 190 < ground[4].z < 530 or ground[7].z < .8:
                continue
            yield from settle(ground[4], yaw)
            end = monotonic() + .65
            while monotonic() < end and "Fish" not in prompt():
                yield
            if "F / Y Fish" in prompt():
                break
        else:
            raise AssertionError("No fishable shore near Pirate Beach")
        actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
        for expected in (1, 2):
            yield from tap("F")
            yield from until(lambda: "Reel in" in prompt(), "Fishing did not reach the bite", 16)
            yield from tap("F")
            yield from until(lambda: count("FreshFish") == expected, "The catch did not reach Scarlett's pack", 16)
            yield from until(lambda: actions.get_fishing_phase() == unreal.ScalebornFishingPhase.IDLE, "Fishing did not stow the rod", 12)
        yield from enter("ScalebornHomeEntrance", "ScalebornHomeFloor", "Scarlett's home")
        yield from face(hemp, "Smoke fish")
        yield from tap("E")
        yield from face(rack, "Cure cannabis")
        yield from choose("Dry fish")
        yield from tap("E")
        assert count("FreshFish") == 0
        yield from until(lambda: "Collect provisions" in prompt(), "Dried fish batch did not finish", 27)
        yield from tap("E")
        yield from face(hemp, ("Preparing provisions", "Collect provisions"))
        yield from until(lambda: "Collect provisions" in prompt(), "Smoked fish batch did not finish", 25)
        yield from tap("E")
        assert count("DriedFish") == 1 and count("SmokedFish") == 1
        checked("Fishing supplies fresh fish for the drying rack and smoker after Scarlett returns home")
        yield from leave(home, "Pirate Beach")
        platform_source = PROJECT / "Scripts/test_rider_animation_catalog.py"
        platform_ast = ast.parse(platform_source.read_text(encoding="utf-8-sig"))
        make_platform = next(node for node in platform_ast.body if isinstance(node, ast.FunctionDef) and node.name == "platform")
        mount_fixture = {"unreal": unreal}
        exec(compile(ast.Module(body=[make_platform], type_ignores=[]), str(platform_source), "exec"), mount_fixture)
        platform = mount_fixture["platform"](world)
        dragon, = actors("ScalebornDragon")
        dragon_movement = dragon.get_component_by_class(unreal.CharacterMovementComponent)
        dragon_at = platform + unreal.Vector(0, 0, dragon.capsule_component.get_scaled_capsule_half_height() - 76)
        dragon.set_actor_location_and_rotation(dragon_at, unreal.Rotator(), False, True)
        dragon_movement.stop_movement_immediately()
        dragon_movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
        yield from settle(platform + unreal.Vector(60, 420, -100), -98)
        yield from use_from_inventory("resume joint")
        yield from smoking_stage("Mannequin", "HoldIdle")
        assert "Put away joint and mount" in prompt(), prompt()
        yield from tap("Gamepad_FaceButton_Top")
        yield from until(player.is_controlling_dragon, "Scarlett did not mount after putting the joint away", 20)
        assert active() == "None" and puffs() == 9
        checked("Mounting stows the held joint and keeps its remaining puffs")
        assert unreal.GameplayStatics.delete_game_in_slot(slot, 0)

    if SELECTION in {"both", "home"}:
        home = yield from enter("ScalebornHomeEntrance", "ScalebornHomeFloor", "Scarlett's home")
        front_x = rider.get_actor_location().x
        yield from walk_until(lambda: rider.get_actor_location().x < front_x - 125,
                              "Scarlett could not walk from the porch into the house")
        checked("Scarlett walks through the front door into the house")
        crops = actors("ScalebornHomeHyperFarmSite")
        assert len(crops) == 2
        crop = max(crops, key=lambda actor: actor.get_actor_location().x)
        yield from settle(crop.get_actor_location() + unreal.Vector(0, 82, 0), -90)
        yield from until(lambda: "Plant blackberry" in player.get_traversal_prompt(), "Missing Hyper planting prompt")
        yield from tap("E")
        yield from until(crop.get_vendor_actor, "The Hyper Farming actor did not spawn")
        assert crop.get_vendor_actor().get_class().get_name() == "BP_Farming_Bush_C"
        yield from until(lambda: "Water crop" in player.get_traversal_prompt(), "The Hyper crop cannot be watered")
        yield from tap("E")
        yield from until(lambda: "Crop is growing" in player.get_traversal_prompt(), "The Hyper crop did not take water")
        yield from until(lambda: "Harvest crop" in player.get_traversal_prompt(), "The Hyper crop did not mature", 120)
        yield from tap("E")
        yield from until(lambda: "Harvest crop" not in player.get_traversal_prompt(), "Harvest did not advance the Hyper crop")
        checked("Hyper Farming grows, waters and harvests the porch berry crop")

        bay = min(actors("ScalebornHomeHyperBuildSite"), key=lambda actor: actor.get_actor_location().y)
        yield from settle(bay.get_actor_location() - unreal.Vector(0, 100, 0), 90)
        yield from until(lambda: "Build growing plot" in player.get_traversal_prompt(), "No Hyper construction prompt")
        yield from chord("LeftShift", "E")
        yield from until(lambda: "Build timber foundation" in player.get_traversal_prompt(), "Building piece did not change")
        yield from tap("E")
        yield from until(bay.get_vendor_actor, "The Hyper Building component did not place its foundation")
        piece = bay.get_vendor_actor()
        assert piece.get_class().get_name() == "BP_Buildable_Foundation_C"
        assert any(component.get_editor_property("static_mesh") for component in piece.get_components_by_class(unreal.StaticMeshComponent))
        yield from settle(bay.get_actor_location() - unreal.Vector(0, 100, 0), 90)
        yield from until(lambda: "Rotate" in player.get_traversal_prompt(), "The placed Hyper piece cannot be selected")
        old_yaw = piece.get_actor_rotation().yaw
        yield from tap("E")
        new_yaw = piece.get_actor_rotation().yaw
        assert abs(unreal.MathLibrary.normalized_delta_rotator(piece.get_actor_rotation(), unreal.Rotator(yaw=old_yaw)).yaw) > 89, (old_yaw, new_yaw)
        yield from chord("LeftControl", "E")
        yield from until(lambda: not bay.get_vendor_actor(), "The Hyper foundation could not be dismantled")
        checked("Hyper Building selects, places, rotates and dismantles a timber foundation")
        for label, class_name in (("timber railing", "BP_Buildable_Railing_C"),
                                  ("growing plot", "BP_Buildable_Growing_Plot_Small_C")):
            yield from chord("LeftShift", "E")
            yield from until(lambda: f"Build {label}" in player.get_traversal_prompt(), f"Cannot select the {label}")
            yield from tap("E")
            yield from until(bay.get_vendor_actor, f"Hyper Building did not place the {label}")
            assert bay.get_vendor_actor().get_class().get_name() == class_name
            yield from chord("LeftControl", "E")
            yield from until(lambda: not bay.get_vendor_actor(), f"Hyper Building did not dismantle the {label}")
        checked("The Hyper timber railing and growing plot can also be placed and dismantled")

        hearth, = actors("ScalebornHomeHearth")
        yield from settle(hearth.get_actor_location() - unreal.Vector(55, 17, 0), 17)
        stats = player.get_fab_gameplay()
        unreal.GameplayStatics.apply_damage(rider, 12, None, None, None)
        assert stats.get_health() < stats.get_max_health(), "Rider health did not decrease"
        yield from until(lambda: "Rest by the hearth" in player.get_traversal_prompt(), "The hearth is out of reach")
        yield from tap("E")
        yield from until(lambda: stats.get_health() == stats.get_max_health(), "Resting at the hearth did not heal Scarlett")
        checked("E at the hearth restores health")
        if HOMESTEAD:
            yield from homestead(home)
        else:
            yield from leave(home, "Pirate Beach")

    if SELECTION == "home":
        REPORT["passed"] = True
        return

    unreal.SystemLibrary.execute_console_command(world, "s.LevelStreamingActorsUpdateTimeLimit 50")
    unreal.SystemLibrary.execute_console_command(world, "s.LevelStreamingComponentsRegistrationGranularity 100")
    unreal.SystemLibrary.execute_console_command(world, "s.AsyncLoadingTimeLimit 40")
    place(unreal.Vector(562000, 275000, 17300))
    movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
    regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    yield from until(lambda: regions.is_region_visible("VolcanoLand"), "VolcanoLand did not finish streaming", 360)
    temple = yield from enter("ScalebornTempleEntrance", "ScalebornTempleFloor", "Roman Volcanic Temple")
    vestibule = rider.get_actor_location()
    yield from walk_until(lambda: rider.get_actor_location().x > vestibule.x + 615,
                          "Scarlett could not walk through the entrance vault into the gallery")
    checked("Scarlett can walk from the vestibule through the inner arch into the gallery")
    guard, = actors("ScalebornTempleShield")
    archer, = actors("ScalebornTempleArcher")
    seal, = actors("ScalebornTempleSeal")
    assert guard.get_beach_role() == unreal.ScalebornBeachRole.SHIELD
    assert archer.get_beach_role() == unreal.ScalebornBeachRole.ARCHER
    assert seal.get_actor_enable_collision(), "The sanctum started unlocked"
    for enemy in (guard, archer):
        before = enemy.get_health()
        assert before > 0
        unreal.GameplayStatics.apply_damage(enemy, before + 100, player, rider, unreal.ScalebornGuardBreakDamage)
        yield from until(lambda: enemy.get_health() <= 0, f"{enemy.get_name()} did not take lethal damage")
        if enemy == guard:
            yield from frames(12)
            assert seal.get_actor_enable_collision(), "The seal opened with one guard alive"
    seal_site, = actors("ScalebornTempleHyperSite")
    yield from settle(seal_site.get_actor_location() - unreal.Vector(110, 0, 0))
    yield from until(lambda: "Pick the sanctum lock" in player.get_traversal_prompt(),
                     "Defeating both guards did not make the Hyper lock available")
    assert seal.get_actor_enable_collision(), "Beating the guards bypassed the lock"
    yield from tap("E")
    yield from until(seal_site.get_vendor_actor, "The Hyper Lockpicking minigame did not start")
    lock = seal_site.get_vendor_actor()
    assert lock.get_class().get_name() == "BP_LockPick_Medieval_01_C"
    assert lock.get_editor_property("Mini Game Widget"), "The Hyper lock did not create its puzzle overlay"
    yield from tap("Escape")
    yield from until(lambda: not seal_site.get_vendor_actor(), "Cancel left the minigame active")
    assert seal.get_actor_enable_collision(), "Cancel unlocked the sanctum"
    checked("Esc closes the Hyper overlay and keeps the seal locked")
    yield from tap("E")
    yield from until(seal_site.get_vendor_actor, "The canceled lock could not be retried")
    lock = seal_site.get_vendor_actor()
    solution = lock.get_editor_property("Pick Range Solution")
    lower = solution.get_editor_property("PositionA_2_98C25D904DF6617C5C0D24B733C0CF94")
    upper = solution.get_editor_property("PositionB_4_B965448245FBD33121E3DBB08B2D3EE6")
    assert upper > lower, "Hyper Lockpicking did not generate a solution"
    aim = (lower + upper) * 0.5
    starting_position = lock.get_editor_property("Prong Position")
    for nudge in (unreal.Vector2D(0.5, 0), unreal.Vector2D(0, 0.5)):
        player.simulate_mouse_motion(nudge)
        yield from frames(2)
        change = lock.get_editor_property("Prong Position") - starting_position
        if abs(change) > 0.000001:
            break
    else:
        raise AssertionError("The Hyper pick never responded to its rotation input action")
    for _ in range(160):
        position = lock.get_editor_property("Prong Position")
        difference = aim - position
        if abs(difference) < 0.009:
            break
        gain = max(-4.0, min(4.0, difference / change))
        player.simulate_mouse_motion(nudge * gain)
        yield from frames(2)
    else:
        raise AssertionError(f"Hyper pick did not rotate into range. Position {position:.3f}, target {aim:.3f}")
    player.simulate_key("LeftMouseButton", True)
    try:
        yield from until(lambda: not seal.get_actor_enable_collision(), "Solving the Hyper lock did not open the sanctum", 35)
    finally:
        player.simulate_key("LeftMouseButton", False)
    checked("The real Hyper Lockpicking minigame cancels, retries, and releases the sanctum on success")
    yield from walk_until(lambda: rider.get_actor_location().x > vestibule.x + 1860,
                          "The opened seal did not give Scarlett a walkable passage into the sanctum")
    checked("Scarlett can walk through the opened seal into the sanctum")
    yield from leave(temple, "VolcanoLand")
    REPORT["passed"] = True


test = run()


def tick(_dt):
    try:
        next(test)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
        unreal.log_error(REPORT["error"])
    (PROJECT / "Saved" / f"{REPORT_NAME}_playtest.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    if EDITOR.get_game_world():
        LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
