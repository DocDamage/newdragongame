"""Verify the Fab systems and cardinal streaming from the normal Pirate Beach game mode."""

import json
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


LEVEL = "/Game/Maps/PirateBeach/LV_PirateBeach"
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert levels.load_level(LEVEL)
levels.editor_request_begin_play()
report = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
results = {}
selected_regions = os.environ.get("SCALEBORN_TEST_REGIONS", "all")


def ticks(count):
    for _ in range(count):
        yield


def wait_for(predicate, seconds, message):
    ends = monotonic() + seconds
    while monotonic() < ends:
        value = predicate()
        if value:
            return value
        yield
    raise AssertionError(message)


def log_case(name, test):
    try:
        results[name] = {"passed": True, "evidence": (yield from test)}
    except Exception:
        results[name] = {"passed": False, "error": traceback.format_exc()}
    unreal.log("FAB EXPANSION " + name + " " + json.dumps(results[name]))


def run():
    world = yield from wait_for(editor.get_game_world, 150, "PIE did not start")
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    rider = yield from wait_for(lambda: player and player.get_controlled_pawn(), 45, "Scarlett did not spawn")
    systems = player.get_component_by_class(unreal.ScalebornFabGameplay)
    regions = unreal.GameplayStatics.get_actor_of_class(world, unreal.ScalebornFabRegions)
    assert systems and regions, "The Pirate Beach game mode did not initialize the expansion"
    moves = rider.get_component_by_class(unreal.CharacterMovementComponent)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    yield from wait_for(lambda: unreal.GameplayStatics.get_time_seconds(world) > 1 and moves.is_moving_on_ground(),
                        35, "The Pirate Beach spawn did not settle")
    origin = rider.get_actor_location()
    orientation = rider.get_actor_rotation()
    hostiles = [s for s in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornBeachSentry)
                if s.actor_has_tag("ScalebornDamageable")]
    for hostile in hostiles:
        hostile.set_actor_tick_enabled(False)

    def tap(key, shifted=False):
        if shifted:
            player.simulate_key("LeftShift", True)
            yield
        player.simulate_key(key, True)
        try:
            yield from ticks(3)
        finally:
            player.simulate_key(key, False)
            if shifted:
                player.simulate_key("LeftShift", False)
        yield

    def aim(point):
        for _ in range(12):
            eye = player.player_camera_manager.get_camera_location()
            player.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(eye, point))
            yield

    def stats_lock_and_damage():
        yield from wait_for(lambda: systems.get_attribute_count() >= 3, 30, "Stats component did not provide attributes")
        components = {part.get_class().get_name(): part for part in rider.get_components_by_class(unreal.ActorComponent)}
        for expected in ("BPC_stats_C", "BPC_Leveling_C", "AC_TargetSystem_C", "BP_Telekinesis_Component_C"):
            assert expected in components, components
        assert len(hostiles) >= 2
        first, second = hostiles[:2]
        spot = origin + unreal.Vector(0, 0, 830)
        moves.stop_movement_immediately()
        moves.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        rider.set_actor_location(spot, False, True)
        forward = rider.get_actor_forward_vector()
        right = rider.get_actor_right_vector()
        originals = [actor.get_actor_location() for actor in (first, second)]
        try:
            for sentry in (first, second):
                sentry.get_component_by_class(unreal.CharacterMovementComponent).disable_movement()
            first.set_actor_location(spot + forward * 560, False, True)
            second.set_actor_location(spot + forward * 570 + right * 390, False, True)
            yield from aim(first.get_actor_location() + unreal.Vector(0, 0, 44))
            yield from tap("MiddleMouseButton")
            assert systems.get_locked_target() == first, f"Lock-on selected {systems.get_locked_target()} instead of {first}"
            yield from tap("RightBracket")
            assert systems.get_locked_target() == second, "Right target switch missed the second sentry"
            assert actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.NONE, "Target switch equipped a shield"
            yield from tap("LeftBracket")
            assert systems.get_locked_target() == first, "Left target switch missed the first sentry"
            yield from tap("MiddleMouseButton")
            assert systems.get_locked_target() is None
            health = systems.get_health()
            unreal.GameplayStatics.apply_damage(rider, 12, None, second, None)
            assert abs(health - systems.get_health() - 12) < 0.1
            assert systems.has_damage_indicator(), "Incoming hit did not trigger the Fab damage widget"
            stats = components["BPC_stats_C"]
            leveling = components["BPC_Leveling_C"]
            prior_base = dict(stats.get_editor_property("base_attributes"))
            prior_level = leveling.get_editor_property("level")
            leveling.increase_upgrade_currency(1000)
            yield from tap("Tab")
            yield from tap("Enter")
            yield from tap("Tab")
            assert dict(stats.get_editor_property("base_attributes")) != prior_base, "Stat allocation did not change the pack's attributes"
            assert leveling.get_editor_property("level") > prior_level, "Stat allocation did not increase the pack's level"
            sky = unreal.load_class(None, "/Game/GoodSkyV3/Blueprints/BP_GoodSkyV3.BP_GoodSkyV3_C")
            assert unreal.GameplayStatics.get_actor_of_class(world, sky)
            return {"attributes": systems.get_attribute_count(), "leveled_up": True, "lock_and_cycle": True, "damage_widget": True, "good_sky": True}
        finally:
            if systems.get_locked_target():
                yield from tap("MiddleMouseButton")
            for sentry, location in zip((first, second), originals):
                sentry.set_actor_location(location, False, True)
            rider.set_actor_location_and_rotation(origin, orientation, False, True)
            player.set_control_rotation(orientation)
            moves.set_movement_mode(unreal.MovementMode.MOVE_FALLING)

    def force():
        prop = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornForceProp")
        assert prop, "Beach physics prop was not placed"
        mesh = prop[0].get_component_by_class(unreal.StaticMeshComponent)
        spot = origin + unreal.Vector(0, 0, 760)
        moves.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        rider.set_actor_location(spot, False, True)
        prep = spot + rider.get_actor_forward_vector() * 560 + rider.get_actor_right_vector() * 90
        mesh.set_enable_gravity(False)
        prop[0].set_actor_location(prep, False, True)
        mesh.set_physics_linear_velocity(unreal.Vector())
        yield from aim(prop[0].get_actor_bounds(False)[0])
        player.simulate_key("M", True)
        try:
            yield from wait_for(systems.has_force_prop, 15, "Psychokinesis failed to grab the physics prop")
            yield from ticks(12)
        finally:
            player.simulate_key("M", False)
            mesh.set_enable_gravity(True)
        yield from ticks(3)
        assert not systems.has_force_prop() and mesh.get_physics_linear_velocity().length() > 250, "Release did not launch the prop"
        mesh.set_enable_gravity(False)
        prop[0].set_actor_location(prep, False, True)
        mesh.set_physics_linear_velocity(unreal.Vector())
        yield from aim(prop[0].get_actor_bounds(False)[0])
        player.simulate_key("M", True)
        try:
            yield from wait_for(systems.has_force_prop, 12, "Could not grab the prop a second time")
            player.toggle_pause_menu()
            yield from wait_for(lambda: unreal.GameplayStatics.is_game_paused(world), 10, "Pause menu did not open")
            assert not systems.has_force_prop(), "Pause left force engaged"
        finally:
            player.simulate_key("M", False)
            mesh.set_enable_gravity(True)
            if unreal.GameplayStatics.is_game_paused(world):
                player.toggle_pause_menu()
        yield from wait_for(lambda: not unreal.GameplayStatics.is_game_paused(world), 10, "Pause menu did not close")
        assert not systems.has_force_prop(), "Resume reengaged force without a fresh press"
        rider.set_actor_location_and_rotation(origin, orientation, False, True)
        player.set_control_rotation(orientation)
        moves.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        return {"grab_and_release": True, "pause_cancelled_force": True}

    def crawl_and_style():
        yield from wait_for(moves.is_moving_on_ground, 15, "No ground for the input fixture")
        animation_name = lambda: str(animation.get_active_rider_animation())
        yield from tap("X")
        yield from wait_for(lambda: animation_name() == "anim_Prone_Idle", 10, "X did not enter crawl")
        yield from tap("X")
        yield from wait_for(lambda: "Prone" not in animation_name(), 10, "X did not exit crawl")

        def walk():
            player.simulate_key("W", True)
            try:
                yield from ticks(22)
                return animation_name()
            finally:
                player.simulate_key("W", False)
                yield

        yield from tap("M")
        ordinary = yield from walk()
        assert "Boxing" not in ordinary and "Capoeira" not in ordinary, ordinary
        yield from tap("M", shifted=True)
        boxing = yield from walk()
        assert "Boxing_Walking" in boxing, boxing
        yield from tap("M")
        assert "Boxing_Walking" in (yield from walk()), "Force key changed the chosen unarmed style"
        return {"crawl_key": True, "unmodified_key_preserved_style": True, "shift_style_clip": boxing}

    def reflect():
        pad = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornReflectPad")
        assert pad, "Beach reflect plate was not placed"
        wall = pad[0].get_component_by_class(unreal.BoxComponent)
        assert wall, "Velocity reflect Blueprint has no overlap volume"
        point = wall.get_world_location()
        heading = pad[0].get_actor_forward_vector()
        offset = wall.get_scaled_box_extent().x + rider.capsule_component.get_scaled_capsule_radius() + 90
        moves.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        rider.set_actor_location(point - heading * offset + unreal.Vector(0, 0, 105), False, True)
        rider.launch_character(heading * 1250 + unreal.Vector(0, 0, 80), True, True)
        yield from wait_for(lambda: unreal.MathLibrary.dot_vector_vector(rider.get_velocity(), heading) < -100,
                            10, "The Fab reflect volume did not reverse the incoming velocity")
        return {"reflected_speed": round(rider.get_velocity().length())}

    def terrain(name, x, y, axis, sign):
        moves.stop_movement_immediately()
        rider.set_actor_enable_collision(False)
        moves.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        destination = unreal.Vector(x, y, 6500)
        rider.set_actor_location(destination, False, True)
        yield from ticks(25)
        assert (rider.get_actor_location() - destination).length() < 150, f"Rider moved from {destination} to {rider.get_actor_location()}"
        try:
            yield from wait_for(lambda: regions.is_region_visible(name), 220, f"{name} did not become visible")
        except AssertionError as error:
            raise AssertionError(f"{error}. {regions.get_streaming_status(name)} at {rider.get_actor_location()}") from error
        def landscape():
            for land in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Landscape):
                center, extent = land.get_actor_bounds(False)
                coordinate = center.x if axis == "x" else center.y
                if sign * coordinate > 53500 and extent.x > 1000 and extent.y > 1000:
                    return land
            return None
        land = yield from wait_for(landscape, 80, f"{name} did not provide terrain on its assigned border")
        terrain_type = land.get_class().get_name()
        center, extent = land.get_actor_bounds(False)
        rider.set_actor_location(origin + unreal.Vector(0, 0, 170), False, True)
        yield from wait_for(lambda: regions.get_streaming_status(name) == "out of range", 150,
                            f"{name} stayed resident after returning to the beach")
        unreal.SystemLibrary.collect_garbage()
        return {"terrain_actor": terrain_type, "center_cm": [round(center.x), round(center.y), round(center.z)],
                "span_cm": [round(extent.x * 2), round(extent.y * 2)]}

    if selected_regions in ("all", "systems"):
        yield from log_case("stats_lock_damage_and_sky", stats_lock_and_damage())
        yield from log_case("force", force())
        yield from log_case("velocity_reflect", reflect())
    if selected_regions == "controls":
        yield from log_case("lock_target_dispatch", stats_lock_and_damage())
        yield from log_case("force_release_and_pause", force())
        yield from log_case("crawl_and_style_dispatch", crawl_and_style())
    for name, x, y, axis, sign in (("VolcanoLand", 220000, 0, "x", 1),
                                  ("PostApocalypticDesert", 9000, 121000, "y", 1),
                                  ("MedievalKingdom", -119000, 5100, "x", -1),
                                  ("NativeAmericanVillage", -22000, -83500, "y", -1)):
        if selected_regions in ("all", name):
            yield from log_case(name, terrain(name, x, y, axis, sign))
    rider.set_actor_enable_collision(True)
    rider.set_actor_location_and_rotation(origin, orientation, False, True)


sequence = run()


def tick(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        results["setup"] = {"passed": False, "error": traceback.format_exc()}
    (report / f"fab_expansion_{selected_regions}_playtest.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.log("FAB EXPANSION " + ("PASS" if results and all(case["passed"] for case in results.values()) else "FAIL"))
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
