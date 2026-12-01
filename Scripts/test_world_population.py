"""Verify the two character packs spawn and work in the playable Pirate Beach world."""

import json
from math import atan2, cos, degrees, radians, sin
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
REGIONS = {
    "PirateBeach": (7, None),
    "NativeAmericanVillage": (13, (0, -105000, 7100)),
    "MedievalKingdom": (9, (-118000, 0, 4300)),
    "PostApocalypticDesert": (6, (0, 116500, 5200)),
    "VolcanoLand": (7, (562000, 275000, 18000)),
    "DragonCave": (7, (154550, -192, 11000)),
}
SELECTED = os.environ.get("SCALEBORN_POPULATION_TEST", "").split(",")
REPORT_NAME = "world_population_playtest" + ("_" + "_".join(SELECTED) if SELECTED != [""] else "")
PLACEMENTS_ONLY = os.environ.get("SCALEBORN_POPULATION_PLACEMENTS_ONLY") == "1"
REPORT = {"passed": False, "regions": {}, "checks": [], "placement_errors": [], "gameplay_errors": {}}
STATIC_OBJECT = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1]
MANIFEST = json.loads((PROJECT / "Saved" / "WorldPopulationImport" / "manifest.json").read_text(encoding="utf-8"))
BITPART_REPORT = PROJECT / "Saved" / "bitpart_population_retarget.json"
BITPART = json.loads(BITPART_REPORT.read_text(encoding="utf-8"))["characters"] if BITPART_REPORT.is_file() else {}


def until(condition, message, timeout=40):
    deadline = monotonic() + timeout
    while not condition():
        assert monotonic() < deadline, message() if callable(message) else message
        yield


def frames(count):
    for _ in range(count):
        yield


def checked(message):
    REPORT["checks"].append(message)
    unreal.log(f"Scaleborn population playtest: {message}")


def run():
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE did not start", 160)
    world = EDITOR.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    half_height = rider.capsule_component.get_scaled_capsule_half_height()
    regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)

    def population(area):
        return {str(actor.get_population_id()): actor for actor in
                unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornPopulationCharacter)
                if str(actor.get_population_region()) == area and str(actor.get_population_id()) in MANIFEST}

    def record(area, actors):
        REPORT["regions"][area] = {name: {"position": actor.get_actor_location().to_tuple(),
                                          "clip": str(actor.get_population_clip())}
                                    for name, actor in sorted(actors.items())}

    def place(point, yaw=0, move=False):
        rider.set_actor_location_and_rotation(point, unreal.Rotator(yaw=yaw), False, True)
        player.set_control_rotation(unreal.Rotator(yaw=yaw))
        movement.stop_movement_immediately()
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING if move else unreal.MovementMode.MOVE_NONE)

    def trace(start, end, ignored):
        return unreal.SystemLibrary.line_trace_single_for_objects(
            world, start, end, STATIC_OBJECT, False, ignored, unreal.DrawDebugTrace.NONE, True)

    def approach_options(actor, distance, height_tolerance=80):
        at = actor.get_actor_location()
        floor = at.z - actor.capsule_component.get_scaled_capsule_half_height()
        for angle in (0, 90, 180, -90, 45, -45, 135, -135):
            offset = unreal.Vector(cos(radians(angle)), sin(radians(angle)), 0) * distance
            point = unreal.Vector(at.x + offset.x, at.y + offset.y, floor)
            ground = trace(point + unreal.Vector(0, 0, 95), point - unreal.Vector(0, 0, 95), [actor, rider])
            if not ground:
                continue
            foot = ground.to_tuple()[5]
            if abs(foot.z - floor) > height_tolerance:
                continue
            candidate = foot + unreal.Vector(0, 0, half_height + 4)
            if not trace(candidate, at, [actor, rider]):
                yaw = degrees(atan2(at.y - candidate.y, at.x - candidate.x))
                yield candidate, yaw

    def approach(actor, distance, move=False):
        option = next(approach_options(actor, distance, height_tolerance=38), None)
        assert option is not None, f"No reachable side of {actor.get_population_id()}"
        place(*option, move)

    def tap(key):
        player.simulate_key(key, True)
        yield from frames(3)
        player.simulate_key(key, False)
        yield from frames(3)

    def action(actor, state, expected_clip, timeout=30):
        yield from until(lambda: str(actor.get_population_action()) == state,
                         lambda: f"{actor.get_population_id()} did not reach {state}. At {actor.get_population_action()}",
                         timeout)
        asset_name = expected_clip if expected_clip.startswith("A_") else f"A_Gather{expected_clip}"
        assert str(actor.get_population_clip()) == asset_name, actor.get_population_clip()

    def verify_interactions(region, actors):
        for actor_class in (unreal.ScalebornBeachSentry, unreal.ScalebornWorldBoss):
            for unrelated in unreal.GameplayStatics.get_all_actors_of_class(world, actor_class):
                unrelated.set_actor_tick_enabled(False)
        for actor in actors.values():
            if actor.actor_has_tag("ScalebornRegionalEnemy"):
                actor.set_actor_tick_enabled(False)
        if region in {"PirateBeach", "NativeAmericanVillage"}:
            npc = actors["Armored_Footman" if region == "PirateBeach" else "Village_Elder_Rigged"]
            prompts = []
            for point, yaw in approach_options(npc, 146):
                place(point, yaw, move=True)
                yield from frames(14)
                prompt = player.get_traversal_prompt()
                prompts.append(prompt)
                if movement.is_moving_on_ground() and npc.get_population_name() in prompt:
                    break
            else:
                raise AssertionError(f"Missing resident interaction prompt for {npc.get_population_name()}. Saw {prompts}")
            yield from tap("E")
            yield from action(npc, "Talk", "Greet")
            yield from action(npc, "Listen", "Listen")
            place(point, yaw, move=True)
            yield from until(lambda: movement.is_moving_on_ground() and npc.get_population_name() in player.get_traversal_prompt(),
                             lambda: f"Repeat conversation prompt at {rider.get_actor_location()}: {player.get_traversal_prompt()}", 8)
            yield from tap("E")
            yield from action(npc, "Explain", "Explain")
            yield from tap("E")
            yield from action(npc, "Signal", "Signal")
            place(point + unreal.Vector(0, 0, 540), yaw)
            yield from action(npc, "Farewell", "Farewell")
            place(point, yaw, move=True)
            ambient = set()
            expected = {"A_GatherObserve", "A_GatherRoutine", "A_GatherStretch"}
            if "Shift" in BITPART.get(str(npc.get_population_id()), {}):
                expected.add("A_BitpartShift")

            def played_ambient():
                clip = str(npc.get_population_clip())
                if clip in expected:
                    ambient.add(clip)
                return ambient == expected

            yield from until(played_ambient, lambda: f"Missing {expected - ambient} for {npc.get_population_id()}", 70)
            checked(f"{npc.get_population_name()} signals, says farewell and cycles its complete test set of ambient motions")
            if region == "NativeAmericanVillage":
                ox = actors["Ox_With_Bells"]
                yield from action(ox, "Routine", "Routine", 26)
                checked("The newly rigged ox grazes")
                for actor_name, activity in (("Peasant_Man_Rigged", "Weed"), ("Village_Girl_Rigged", "Dance")):
                    if activity in BITPART.get(actor_name, {}):
                        yield from action(actors[actor_name], f"Bitpart{activity}", f"A_Bitpart{activity}", 70)
                        checked(f"{actors[actor_name].get_population_name()} plays its Bitpart {activity.lower()} sequence")
        if region in {"PirateBeach", "PostApocalypticDesert"}:
            enemy = actors["Crouching_Goblin" if region == "PirateBeach" else "Desert_Devil_Rigged"]
            enemy.set_actor_tick_enabled(True)
            stats = player.get_fab_gameplay()
            before = stats.get_health()
            if region == "PostApocalypticDesert":
                approach(enemy, 480)
                yield from action(enemy, "Alert", "Alert")
                yield from action(enemy, "Run", "Run")
                checked("Desert Devil spots Scarlett and uses the pursuit run")
            approach(enemy, 123)
            if region == "PirateBeach":
                yield from action(enemy, "Alert", "Alert")
            yield from action(enemy, "Strike", "Strike")
            yield from until(lambda: stats.get_health() < before, "Enemy strike did not damage Scarlett")
            yield from action(enemy, "Recover", "Recover")
            yield from action(enemy, "AltStrike", "AltStrike")
            yield from action(enemy, "FollowUp", "FollowUp")
            yield from action(enemy, "Guard", "Guard")
            yield from action(enemy, "PowerStrike", "PowerStrike")
            checked(f"{enemy.get_population_name()} braces and uses its stronger strike")
            if region == "PostApocalypticDesert":
                approach(enemy, 290)
                yield from until(lambda: str(enemy.get_population_action()) in {"EvadeLeft", "EvadeRight"},
                                 "Desert Devil did not sidestep after its power strike", 12)
                side_state = str(enemy.get_population_action())
                yield from action(enemy, side_state, side_state)
                checked(f"Desert Devil uses {side_state} during recovery")
            enemy.set_actor_tick_enabled(False)
            place(rider.get_actor_location() + unreal.Vector(0, 0, 3900))
            ready = unreal.GameplayStatics.get_time_seconds(world) + 2.0
            yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) >= ready, "Player recovery was interrupted")
            approach(enemy, 108, move=True)
            yield from until(movement.is_moving_on_ground, "Scarlett did not land within striking distance")
            starting_health = enemy.get_population_health()
            yield from tap("V")
            yield from until(lambda: enemy.get_population_health() < starting_health,
                             lambda: f"Scarlett could not hit {enemy.get_population_id()} from "
                             f"{rider.get_actor_location()} toward {enemy.get_actor_location()}", 8)
            front = enemy.get_actor_forward_vector()
            place(enemy.get_actor_location() + front * 110)
            unreal.GameplayStatics.apply_damage(enemy, 1, player, rider, unreal.DamageType)
            yield from action(enemy, "Stagger", "React")
            side = enemy.get_actor_right_vector()
            place(enemy.get_actor_location() + side * 110)
            unreal.GameplayStatics.apply_damage(enemy, 1, player, rider, unreal.DamageType)
            yield from action(enemy, "StaggerSide", "ReactSide")
            place(enemy.get_actor_location() - side * 110)
            unreal.GameplayStatics.apply_damage(enemy, 1, player, rider, unreal.DamageType)
            yield from action(enemy, "StaggerLeft", "ReactLeft")
            expected_fall = "Fall"
            if region == "PostApocalypticDesert":
                place(enemy.get_actor_location() - front * 110)
                expected_fall = "FallBack"
            enemy.set_actor_tick_enabled(True)
            unreal.GameplayStatics.apply_damage(enemy, 500, player, rider, unreal.DamageType)
            assert enemy.get_population_health() == 0 and str(enemy.get_population_action()) == "Defeated"
            yield from action(enemy, "Defeated", expected_fall)
            assert not enemy.get_actor_enable_collision() or not enemy.capsule_component.is_collision_enabled()
            checked(f"{enemy.get_population_name()} uses its full strike sequence, both side hit reactions and {expected_fall}")

    for region, (count, travel) in REGIONS.items():
        prerequisite = region == "VolcanoLand" and "DragonCave" in SELECTED
        if SELECTED != [""] and region not in SELECTED and not prerequisite:
            continue
        unreal.log(f"Scaleborn population playtest: entering {region}")
        if travel:
            place(unreal.ScalebornFabRegions.move_legacy_region_position(region, unreal.Vector(*travel)))
            yield from until(lambda: regions.is_region_visible(region),
                             lambda: f"{region} failed to stream. {regions.get_streaming_status(region)}", 360)
        try:
            yield from until(lambda: len(population(region)) == count,
                             lambda: f"{region} expected {count} residents and enemies, found {list(population(region))}", 22)
        except AssertionError as error:
            REPORT["placement_errors"].append(str(error))
            continue
        finally:
            record(region, population(region))
        actors = population(region)
        assert sum(actor.actor_has_tag("ScalebornResident") + actor.actor_has_tag("ScalebornRegionalEnemy")
                   for actor in actors.values()) == count
        for name, actor in actors.items():
            at = actor.get_actor_location()
            half = actor.capsule_component.get_scaled_capsule_half_height()
            feet = at - unreal.Vector(0, 0, half)
            assert trace(feet + unreal.Vector(0, 0, 30), feet - unreal.Vector(0, 0, 45), [actor, rider]), (
                f"{name} did not have a floor at {at}")
            mesh = actor.get_component_by_class(unreal.SkeletalMeshComponent)
            assert mesh.get_skeletal_mesh_asset() is not None, f"{name} is missing a skeletal mesh"
            new_bones = MANIFEST[name]["new_bones"]
            assert all(mesh.get_bone_index(bone) >= 0 for bone in new_bones), (name, new_bones)
            if actor.actor_has_tag("ScalebornRegionalEnemy"):
                assert str(actor.get_population_clip()) == "A_GatherIdle", f"{name} did not start its idle clip"
        if PLACEMENTS_ONLY:
            continue
        try:
            yield from verify_interactions(region, actors)
        except Exception:
            error = traceback.format_exc()
            REPORT["gameplay_errors"][region] = error
            unreal.log_error(error)
    REPORT["passed"] = not REPORT["placement_errors"] and not REPORT["gameplay_errors"]


test = run()


def tick(_delta):
    try:
        next(test)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
        unreal.log_error(REPORT["error"])
    (PROJECT / "Saved" / f"{REPORT_NAME}.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(callback)
    if EDITOR.get_game_world():
        LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


callback = unreal.register_slate_post_tick_callback(tick)
