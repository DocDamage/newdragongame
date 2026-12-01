"""Exercise discovery, controller interaction and the required routes in the real PIE world."""

import json
import os
from math import cos, pi, sin
from pathlib import Path
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
REGIONS = unreal.ScalebornFabRegions
MAP = unreal.ScalebornWorldMapLibrary
SITES = unreal.ScalebornExpeditionSite
EXPECTED = {
    "PirateBeach": {"Tidemark", "TideCave"},
    "SouthwestIsland": {"Rimeharbor", "Shelterpine", "Whitevein", "IceCaves"},
    "NorthwestIsland": {"GaleWatch", "Keelwick", "SeaGrotto"},
    "NativeAmericanVillage": {"PlainsVillage", "Reedcross", "BuriedSanctuary"},
    "VolcanoLand": {"BasaltWatch", "Emberforge", "LastAsh", "LavaVents"},
    "PostApocalypticDesert": {"ThreeWells", "CopperWall", "SealedCistern"},
    "MedievalKingdom": {"KeepMarket", "Frostbound"},
    "SoutheastCoast": {"Saltglass"},
    "NortheastReach": {"Fjordstead", "SmugglerTunnels"},
}
SELECTED = tuple(filter(None, os.getenv("SCALEBORN_EXPEDITION_REGIONS", "").split(","))) or tuple(EXPECTED)
REPORT_NAME = os.getenv("SCALEBORN_EXPEDITION_REPORT", "expedition_playtest.json")
CAPTURE_SETTLEMENTS = os.getenv("SCALEBORN_CAPTURE_SETTLEMENTS") == "1"
REPORT = {"passed": False, "regions": {}, "routed": []}
SLOT = "ScalebornInventoryPIE"


def save():
    (PROJECT / "Saved" / REPORT_NAME).write_text(json.dumps(REPORT, indent=2), encoding="utf-8")


def until(condition, seconds, error):
    deadline = monotonic() + seconds
    while not condition():
        assert monotonic() < deadline, error()
        yield


def wait(seconds):
    end = monotonic() + seconds
    while monotonic() < end:
        yield


def run():
    assert set(SELECTED) <= EXPECTED.keys()
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, 140, lambda: "PIE did not start")
    world = EDITOR.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: pc and pc.get_controlled_pawn(), 90, lambda: "Scarlett did not spawn")
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    pc.scaleborn_kill_cam(False)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    streamer, = unreal.GameplayStatics.get_all_actors_of_class(world, REGIONS)
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) > 1.0, 30, lambda: "Beach start never initialized")
    for command in ("s.LevelStreamingActorsUpdateTimeLimit 100", "s.UnregisterComponentsTimeLimit 100"):
        unreal.SystemLibrary.execute_console_command(world, command, pc)

    def sites(required_text=None):
        result = {}
        for actor in unreal.GameplayStatics.get_all_actors_of_class(world, SITES):
            prompt = actor.get_use_prompt()
            if required_text and required_text not in prompt:
                continue
            tags = tuple(map(str, actor.tags))
            if len(tags) >= 2:
                result.setdefault(tags[1], []).append(actor)
        return result

    def find(site_id, prompt):
        return next(iter(sites(prompt).get(site_id, ())), None)

    def markers():
        return {marker.label for marker in MAP.collect_live_markers(world)}

    def place_at(site, require_prompt=False):
        height = rider.capsule_component.get_scaled_capsule_half_height()
        origin = site.get_actor_location()
        prompt = site.get_use_prompt().split("  ", 1)[-1]
        for radius in (140.0, 205.0, 62.0, 0.0):
            for turn in range(8 if radius else 1):
                yaw = pi + turn * pi / 4
                approximate = origin + unreal.Vector(radius * cos(yaw), radius * sin(yaw), 0)
                hit = unreal.SystemLibrary.line_trace_single_for_objects(
                    world, approximate + unreal.Vector(0, 0, 220), approximate - unreal.Vector(0, 0, 195),
                    [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [rider],
                    unreal.DrawDebugTrace.NONE, True)
                if not hit:
                    continue
                _, _, _, _, impact, _, _, normal, *_ = hit.to_tuple()
                if normal.z < .72:
                    continue
                target = impact + unreal.Vector(0, 0, height + 22)
                facing = unreal.MathLibrary.find_look_at_rotation(target, origin + unreal.Vector(0, 0, height))
                movement.stop_movement_immediately()
                if not rider.set_actor_location_and_rotation(target, facing, False, True):
                    continue
                pc.set_control_rotation(facing)
                movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
                deadline = monotonic() + .85
                while monotonic() < deadline:
                    if movement.is_moving_on_ground() and (not require_prompt or prompt in pc.get_traversal_prompt()):
                        return
                    yield
        raise AssertionError(f"No walking approach to {prompt} at {origin}. Last prompt: {pc.get_traversal_prompt()}")

    def tap(key, seconds=.12):
        pc.simulate_key(key, True)
        yield from wait(seconds)
        pc.simulate_key(key, False)
        yield from wait(.15)

    def use(site):
        yield from place_at(site, True)
        yield from tap("Gamepad_FaceButton_Top")

    def restored_scene(village):
        return [actor for actor in unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornSettlementRestored")
                if actor.actor_has_tag(village)]

    def check_restoration(village, component_tags, residents):
        scene, = restored_scene(village)
        for tag in component_tags:
            parts = scene.get_components_by_tag(unreal.ActorComponent, tag)
            assert len(parts) == 1, f"{village} is missing {tag}"
            if tag == "ScalebornSpringWater":
                assert parts[0].get_material(0).get_name() == "M_SB_SettlementSpring"
        returned = [actor for actor in unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornReturningResident")
                    if actor.actor_has_tag(village)]
        names = [actor.get_population_name() for actor in returned]
        assert sorted(names) == sorted(residents), (village, names)
        ids = {str(actor.get_population_id()) for actor in returned}
        assert len(ids) == len(returned) and village not in ids, f"{village} shares a dialogue identity"

    restored_changes = {
        "Tidemark": (("ScalebornTideBeaconFlame", "ScalebornReturnedCatch"), ("Eren Tidehand",)),
        "ThreeWells": (("ScalebornSpringWater",), ("Hadi the Water Carrier", "Rana the Innkeeper")),
    }

    def capture_settlement(village, stage, plaza):
        if not CAPTURE_SETTLEMENTS:
            return
        directory = PROJECT / "Saved/SettlementChanges"
        directory.mkdir(exist_ok=True)
        base, = plaza.get_components_by_tag(unreal.SceneComponent, "ScalebornSettlementFeatureBase")
        origin = base.get_world_location() + (unreal.Vector(0, 0, 54) if village == "ThreeWells" else unreal.Vector())
        offset = plaza.get_actor_transform().transform_location(unreal.Vector(-80, -165, 392)) - plaza.get_actor_location()
        position = origin + offset
        view = unreal.Transform()
        view.translation = position
        facing = unreal.MathLibrary.find_look_at_rotation(position, origin + unreal.Vector(0, 0, 38))
        gameplay = unreal.get_default_object(unreal.GameplayStatics)
        scale_method = unreal.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT
        camera = gameplay.call_method("BeginDeferredActorSpawnFromClass", args=(world, unreal.SceneCapture2D.static_class(),
            view, unreal.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN, None, scale_method))
        gameplay.call_method("FinishSpawningActor", args=(camera, view, scale_method))
        camera.set_actor_location_and_rotation(position, facing, False, True)
        target = unreal.RenderingLibrary.create_render_target2d(world, 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
        capture = camera.capture_component2d
        capture.set_editor_property("capture_every_frame", False)
        capture.set_editor_property("capture_on_movement", False)
        capture.set_editor_property("always_persist_rendering_state", True)
        capture.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        capture.set_editor_property("texture_target", target)
        capture.set_editor_property("fov_angle", 67.0)
        for _ in range(4):
            capture.capture_scene()
            yield from wait(0.25)
        filename = f"{village}_{stage}.png"
        unreal.RenderingLibrary.export_render_target(world, target, str(directory), filename)
        camera.destroy_actor()
        assert (directory / filename).is_file(), f"Missing visual capture {filename}"
        REPORT.setdefault("settlement_captures", []).append(filename)

    assert not pc.is_oath_route_unlocked("Oath.Desert")
    assert not pc.is_oath_route_unlocked("Oath.Keep")
    for region in SELECTED:
        center = REGIONS.get_region_center(region)
        if region != "PirateBeach":
            movement.stop_movement_immediately()
            movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
            target = center + unreal.Vector(0, 0, 62500)
            assert rider.set_actor_location(target, False, True), f"Could not approach {region}"
        yield from until(lambda: streamer.is_region_visible(region), 600, lambda: streamer.get_streaming_status(region))
        yield from until(lambda: EXPECTED[region] <= sites().keys(), 45,
                         lambda: f"{region} missing {sorted(EXPECTED[region] - sites().keys())}")
        REPORT["regions"][region] = sorted(EXPECTED[region])
        save()
        unreal.log(f"EXPEDITION_TEST {region}: {REPORT['regions'][region]}")

        for village_id in sorted(EXPECTED[region]):
            contact = find(village_id, "Talk") or find(village_id, "burned notice")
            if contact:
                yield from place_at(contact)
                REPORT.setdefault("walkable_villages", []).append(village_id)

        if region == "PirateBeach":
            tide, resident = find("TideCave", "Enter"), find("Tidemark", "Talk")
            assert tide and resident
            assert not restored_scene("Tidemark")
            yield from capture_settlement("Tidemark", "Before", resident)
            assert "Tidemark Tide Cave" not in markers(), "The cave marker appeared before discovery"
            yield from use(resident)
            yield from until(lambda: pc.get_expedition_steps("Tidemark") & 1, 8, lambda: "Controller did not start the Tidemark quest")
            assert "Tidemark" in markers()
            yield from use(tide)
            yield from until(lambda: rider.get_actor_location().z > 65000, 8, lambda: "Controller did not enter the Tide Cave")
            assert "Tidemark Tide Cave" in markers()
            reward = find("TideCave", "chamber seal")
            assert reward
            yield from use(reward)
            assert pc.get_expedition_steps("TideCave") & 256, "Tide Cave did not complete"
            check_restoration("Tidemark", *restored_changes["Tidemark"])
            REPORT["routed"].append("TideCave")
            rider.set_editor_property("can_be_damaged", True)
            unreal.GameplayStatics.apply_damage(rider, 100000.0, None, tide, None)
            yield from until(lambda: rider.get_actor_location().z < 65000, 30, lambda: "Scarlett did not respawn outside the cave")
            assert pc.get_expedition_steps("TideCave") & 256, "Defeat reset the completed cave"
            assert "Tidemark Tide Cave" in markers()
            check_restoration("Tidemark", *restored_changes["Tidemark"])
            REPORT.setdefault("settlement_changes", {})["Tidemark"] = "Beacon, catch and deckhand after the quest and after defeat"
            yield from capture_settlement("Tidemark", "After", resident)
            REPORT["death_reset"] = "Respawned outside with cave completion and discovery intact"
            rider.set_editor_property("can_be_damaged", False)

        if region == "SouthwestIsland":
            harbor = find("Rimeharbor", "Talk")
            yield from place_at(harbor)
            assert unreal.ScalebornSnowLibrary.get_snow_amount(world, harbor.get_actor_location()) > .85
            yield from until(lambda: "Rimeharbor" in markers(), 7, lambda: "The snowy harbor did not appear on the map")

        optional_id = {
            "SouthwestIsland": "IceCaves", "NorthwestIsland": "SeaGrotto",
            "NativeAmericanVillage": "BuriedSanctuary", "VolcanoLand": "LavaVents",
            "NortheastReach": "SmugglerTunnels",
        }.get(region)
        if optional_id:
            try:
                yield from use(find(optional_id, "Enter"))
                yield from until(lambda: rider.get_actor_location().z > 65000, 8, lambda: f"Could not enter {optional_id}")
                if optional_id == "SeaGrotto":
                    pool, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornExpeditionPool)
                    assert rider.set_actor_location(pool.get_actor_location(), False, True)
                    yield from until(movement.is_swimming, 8, lambda: "The Sea Grotto route never entered swim mode")
                    REPORT["grotto_swimming"] = True
                yield from use(find(optional_id, "Return outside"))
                yield from until(lambda: rider.get_actor_location().z < 65000, 8, lambda: f"Could not leave {optional_id}")
                REPORT.setdefault("optional_entries", []).append(optional_id)
            except AssertionError as exc:
                REPORT.setdefault("optional_errors", {})[optional_id] = str(exc)
                unreal.log_warning(f"EXPEDITION_TEST {optional_id}: {exc}")

        required = {
            "PostApocalypticDesert": ("ThreeWells", "SealedCistern", "Oath.Desert"),
            "MedievalKingdom": ("KeepMarket", "Frostbound", "Oath.Keep"),
        }.get(region)
        if not required:
            continue
        village_id, cave_id, gate = required
        resident, entry = find(village_id, "Talk"), find(cave_id, "Enter")
        assert resident and entry
        guardian = next((boss for boss in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornWorldBoss)
                         if str(boss.get_encounter_id()) == gate), None)
        assert guardian, f"The original guardian for {gate} did not spawn"
        dragon, = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")
        if cave_id == "SealedCistern":
            assert not restored_scene("ThreeWells") and find("ThreeWells", "Rest at the inn")
            yield from capture_settlement("ThreeWells", "Before", resident)
        assert unreal.GameplayStatics.apply_damage(guardian, 60.0, pc, dragon, None) == 0, (
            f"Dragon damage bypassed {gate} before the route opened")
        yield from use(entry)
        assert rider.get_actor_location().z < 65000 and not pc.is_oath_route_unlocked(gate)
        yield from use(resident)
        assert pc.get_expedition_steps(village_id) & 1, f"{village_id} did not start its quest"
        yield from use(entry)
        yield from until(lambda: rider.get_actor_location().z > 65000, 8, lambda: f"Could not enter {cave_id}")
        if cave_id == "SealedCistern":
            for text in ("spring wheel", "lower sluice", "upper sluice"):
                mechanism = find(cave_id, text)
                assert mechanism, text
                yield from use(mechanism)
            assert pc.get_expedition_steps(cave_id) == 7
            assert not restored_scene("ThreeWells"), "The village changed before the cistern was cleared"
        reward = find(cave_id, "chamber seal")
        assert reward
        yield from use(reward)
        assert not pc.is_oath_route_unlocked(gate), f"{cave_id} opened before combat"
        opponents = [
            enemy for enemy in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornBeachSentry)
            if enemy.actor_has_tag(cave_id)
        ]
        if cave_id == "Frostbound":
            opponents += [
                boss for boss in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornWorldBoss)
                if str(boss.get_encounter_id()) == "Boss.RimeWarden"
            ]
        assert len(opponents) >= 2
        for enemy in opponents:
            unreal.GameplayStatics.apply_damage(enemy, 100000.0, pc, rider, None)
        yield from wait(2.0)
        yield from use(reward)
        assert pc.is_oath_route_unlocked(gate), f"Completing {cave_id} did not unlock {gate}"
        assert unreal.GameplayStatics.apply_damage(guardian, 1.0, pc, dragon, None) > 0, (
            f"The guardian for {gate} still rejected dragon damage after the route opened")
        REPORT.setdefault("dragon_damage_gates", []).append(gate)
        REPORT["routed"].append(cave_id)
        if cave_id == "SealedCistern":
            yield from capture_settlement("ThreeWells", "After", resident)
            check_restoration("ThreeWells", *restored_changes["ThreeWells"])
            inn = find("ThreeWells", "Rest at the spring inn")
            assert inn, "The restored inn didn't advertise its new service"
            yield from place_at(inn, True)
            dragon_capsule = dragon.capsule_component.get_scaled_capsule_half_height()
            near_inn = inn.get_actor_location()
            if (dragon.get_actor_location() - near_inn).length() > 1500:
                for angle in (0.0, pi / 2, pi, 3 * pi / 2):
                    probe = near_inn + unreal.Vector(1120 * cos(angle), 1120 * sin(angle), 0)
                    hit = unreal.SystemLibrary.line_trace_single_for_objects(
                        world, probe + unreal.Vector(0, 0, 250), probe - unreal.Vector(0, 0, 650),
                        [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [dragon, rider], unreal.DrawDebugTrace.NONE, True)
                    if hit and hit.to_tuple()[7].z > .76:
                        assert dragon.set_actor_location(hit.to_tuple()[4] + unreal.Vector(0, 0, dragon_capsule + 4), False, True)
                        break
                else:
                    raise AssertionError("No ground near the spring inn for the dragon fixture")
            dragon.get_component_by_class(unreal.CharacterMovementComponent).set_movement_mode(unreal.MovementMode.MOVE_WALKING)
            pc.dragon_hit(0.0)
            actions = dragon.get_component_by_class(unreal.ScalebornDragonActionComponent)
            healthy = actions.get_health()
            pc.dragon_hit(100.0)
            assert 0 < actions.get_health() < healthy, "Couldn't injure the dragon fixture"
            yield from tap("Gamepad_FaceButton_Top")
            assert actions.get_health() == healthy, "The new inn service did not heal the landed dragon"
            REPORT.setdefault("settlement_changes", {})["ThreeWells"] = "Water, two residents and dragon care after the quest"
        if not unreal.GameplayStatics.does_save_game_exist(SLOT, 0):
            yield from place_at(resident)
            assert pc.scaleborn_save(), f"Saving {cave_id} failed"
            try:
                assert pc.scaleborn_load(), f"Loading {cave_id} failed"
                assert pc.is_oath_route_unlocked(gate) and pc.get_expedition_steps(cave_id) & 256
                assert entry.get_use_prompt().split("Enter ", 1)[1] in markers()
                if cave_id == "SealedCistern":
                    villages = REPORT["settlement_changes"].keys()
                    for village in villages:
                        check_restoration(village, *restored_changes[village])
                    restored = unreal.GameplayStatics.load_game_from_slot(SLOT, 0)
                    earlier = unreal.GameplayStatics.create_save_game_object(unreal.ScalebornOathProgress)
                    assert unreal.GameplayStatics.save_game_to_slot(earlier, SLOT, 0) and pc.scaleborn_load()
                    for village in villages:
                        assert not restored_scene(village)
                        assert not any(actor.actor_has_tag(village) for actor in
                                       unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornReturningResident"))
                    assert find("ThreeWells", "Rest at the inn"), "The earlier save didn't restore the plain inn"
                    assert unreal.GameplayStatics.save_game_to_slot(restored, SLOT, 0) and pc.scaleborn_load()
                    for village in villages:
                        check_restoration(village, *restored_changes[village])
                    REPORT["settlement_save_states"] = "Loaded a cleared save, loaded an earlier save, then restored both settled outcomes"
            finally:
                assert unreal.GameplayStatics.delete_game_in_slot(SLOT, 0)
            REPORT.setdefault("save_round_trips", []).append(cave_id)
        save()

    if "ThreeWells" in REPORT.get("settlement_changes", {}):
        movement.stop_movement_immediately()
        movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
        assert rider.set_actor_location(REGIONS.get_region_center("PirateBeach") + unreal.Vector(0, 0, 62500), False, True)
        yield from until(lambda: not restored_scene("ThreeWells") and not streamer.is_region_visible("PostApocalypticDesert"),
                         90, lambda: "The active oasis did not stream out")
        assert rider.set_actor_location(REGIONS.get_region_center("PostApocalypticDesert") + unreal.Vector(0, 0, 62500), False, True)
        yield from until(lambda: restored_scene("ThreeWells"), 240, lambda: "The restored oasis did not stream back in")
        check_restoration("ThreeWells", *restored_changes["ThreeWells"])
        assert find("ThreeWells", "Rest at the spring inn")
        REPORT["restored_settlement_streaming"] = "Three Wells returned with springs and the inn active"

    REPORT["passed"] = not REPORT.get("optional_errors")


sequence = run()


def tick(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
        unreal.log_error(REPORT["error"])
    save()
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
save()
handle = unreal.register_slate_post_tick_callback(tick)
