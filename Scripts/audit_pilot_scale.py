"""Record live mesh, component, actor, and capsule dimensions across the connected world.

Run with the full editor. The observer moves between regions for streaming. The resulting
dimensions and transforms can compare scale authority but do not establish traversable routes.
"""

import ast
import json
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
SUFFIX = os.getenv("SCALEBORN_SCALE_RUN", "pilot_scale")
OUTPUT = PROJECT / "Saved/PlanVerification" / f"{SUFFIX}.json"
REGIONS = [name.strip() for name in os.getenv(
    "SCALEBORN_SCALE_REGIONS",
    "PirateBeach,MedievalKingdom,NorthwestIsland,SouthwestIsland,VolcanoLand,NortheastReach,SoutheastCoast",
).split(",") if name.strip()]
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
HELPER = PROJECT / "Scripts/test_rider_animation_catalog.py"
DEFS = [node for node in ast.parse(HELPER.read_text(encoding="utf-8-sig")).body
        if isinstance(node, ast.FunctionDef) and node.name in {"frames", "until"}]
exec(compile(ast.Module(DEFS, type_ignores=[]), str(HELPER), "exec"))
REPORT = {"engine": unreal.SystemLibrary.get_engine_version(), "map": "/Game/Maps/PirateBeach/LV_PirateBeach", "regions": {}}
ARCHITECTURE = {"SM_Medieval_Tavern_Blue", "SM_Blacksmith_Forge", "SM_Mine_Construction_Site",
                "SM_Lanternrock_Mine_Entrance", "SM_Stormwatch_Lighthouse", "SM_Blue_Stone_Citadel_Ruins",
                "SM_Lost_Stone_Lighthouse", "SM_Stone_Longhouse", "SM_Skull_Rock_Temple",
                "SM_Sea_Cliff_Fortress", "SM_Twin_Ring_Gate", "SM_Stone_Cottage_A", "SM_Stone_Cottage_B"}
VILLAGES = {"Tidemark", "KeepMarket", "Keelwick", "GaleWatch", "Whitevein"}


def xyz(value):
    return [round(entry, 3) for entry in value.to_tuple()]


def describe_mesh(component, asset):
    if not asset:
        return None
    result = {"component": component.get_path_name(), "mesh": asset.get_path_name(), "scale_to_world": xyz(component.get_world_scale()),
              "scale_relative": xyz(component.get_editor_property("relative_scale3d")),
              "position_cm": xyz(component.get_world_location()), "visible": component.is_visible()}
    center, extent, _ = unreal.SystemLibrary.get_component_bounds(component)
    result["world_bounds_center"] = xyz(center)
    result["world_aabb_cm"] = xyz(extent * 2)
    if isinstance(asset, unreal.StaticMesh):
        bounds = asset.get_bounding_box()
        size = bounds.max - bounds.min
        scale = component.get_world_scale()
        result["source_size_cm"] = xyz(size)
        result["fitted_size_cm"] = xyz(unreal.Vector(size.x * abs(scale.x), size.y * abs(scale.y), size.z * abs(scale.z)))
    parent = component.get_attach_parent()
    if parent:
        result["parent"] = parent.get_path_name()
        result["parent_world_scale"] = xyz(parent.get_world_scale())
    return result


def describe_actor(actor):
    center, extent = actor.get_actor_bounds(False)
    result = {"actor": actor.get_name(), "center": xyz(center), "actor_world_scale": xyz(actor.get_actor_scale3d()),
              "tags": sorted(str(tag) for tag in actor.tags), "outer": actor.get_outer().get_path_name(),
              "combined_bounds_cm": xyz(extent * 2), "meshes": []}
    for component in {c.get_path_name(): c for c in actor.get_components_by_class(unreal.StaticMeshComponent)}.values():
        part = describe_mesh(component, component.static_mesh)
        if part:
            result["meshes"].append(part)
    for component in actor.get_components_by_class(unreal.SkeletalMeshComponent):
        part = describe_mesh(component, component.get_skeletal_mesh_asset())
        if part:
            result["meshes"].append(part)
    capsule = actor.get_component_by_class(unreal.CapsuleComponent)
    if capsule:
        result["capsule_cm"] = {"diameter": capsule.get_scaled_capsule_radius() * 2,
                               "height": capsule.get_scaled_capsule_half_height() * 2}
        result["capsule_bottom_cm"] = xyz(capsule.get_world_location() -
                                         unreal.Vector(0, 0, capsule.get_scaled_capsule_half_height()))
    return result


def save():
    OUTPUT.write_text(json.dumps(REPORT, indent=2), encoding="utf-8")


def describe_hit_targets(world, boss, rider):
    targets = [part for part in boss.get_components_by_class(unreal.CapsuleComponent) if part.get_name().startswith("Damage")]
    values = {"capsules": [part.get_name() for part in targets], "visibility_hits": [],
              "movement_capsule_visibility": str(boss.capsule_component.get_collision_response_to_channel(unreal.CollisionChannel.ECC_VISIBILITY))}
    for part in targets:
        center = part.get_world_location()
        for side in range(4):
            forward = unreal.MathLibrary.get_forward_vector(unreal.Rotator(yaw=side * 90))
            hit = unreal.SystemLibrary.line_trace_single(world, center - forward * 470, center + forward * 15,
                unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [rider], unreal.DrawDebugTrace.NONE, True)
            if hit and hit.to_tuple()[9] == boss and hit.to_tuple()[10] in targets:
                values["visibility_hits"].append(hit.to_tuple()[10].get_name())
                break
    return values


def run():
    assert LEVELS.load_level(REPORT["map"])
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "PIE did not start", 180)
    world = EDITOR.get_game_world()
    test_collisions = os.getenv("SCALEBORN_BOSS_HIT_TARGETS") == "1"
    test_projectiles = os.getenv("SCALEBORN_BOSS_PROJECTILE") == "1"
    if test_projectiles:
        assert test_collisions and "-ScalebornFixtureSlot=BossProjectile" in unreal.SystemLibrary.get_command_line()
    REPORT["skeletal_hit_targets"] = test_collisions
    if test_collisions:
        unreal.SystemLibrary.execute_console_command(world, "scaleborn.Boss.SkeletalHitTargets 1")
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No controller")
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(pc.get_controlled_pawn, "No rider")
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) > 1.5 and movement.is_moving_on_ground(),
                     "Scarlett did not settle on the coast before the scale census", 45)
    REPORT["rider"] = describe_actor(rider)
    outfit = rider.get_component_by_class(unreal.ScalebornOutfitComponent)
    if outfit and outfit.get_outfit_actor():
        REPORT["rider_outfit"] = describe_actor(outfit.get_outfit_actor())

    for region in REGIONS:
        center = unreal.ScalebornFabRegions.get_region_center(region)
        if region != "PirateBeach":
            movement.stop_movement_immediately()
            movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
            east = 45000 if region == "SoutheastCoast" else 0
            staging = unreal.Vector(center.x, center.y + east, 60000)
            assert rider.set_actor_location(staging, False, True), region
            try:
                yield from until(lambda: regions.is_region_visible(region), f"{region} did not stream", 220)
            except AssertionError:
                REPORT["regions"][region] = {"error": f"{region} did not stream", "state": regions.get_streaming_status(region),
                    "rider": xyz(rider.get_actor_location()), "requested": xyz(staging), "controlled": pc.get_controlled_pawn() == rider}
                save()
                continue
            yield from frames(70)
        entry = {"bosses": {}, "population": {}, "architecture": []}
        for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornWorldBoss):
            if (actor.get_actor_location() - center).length() < 100000:
                encounter = str(actor.get_encounter_id())
                entry["bosses"][encounter] = describe_actor(actor)
                if test_collisions and encounter in ("Oath.Volcano", "Boss.Ironhide"):
                    entry["bosses"][encounter]["damage_geometry"] = describe_hit_targets(world, actor, rider)
                    if test_projectiles:
                        health = actor.get_health()
                        started = unreal.GameplayStatics.get_time_seconds(world)
                        unreal.SystemLibrary.execute_console_command(world, f"scaleborn.TestBossProjectile {encounter}")
                        yield from until(lambda: unreal.GameplayStatics.get_time_seconds(world) - started >= 1.0,
                                         f"{encounter} projectile flight did not finish", 20)
                        entry["bosses"][encounter]["arrow_damage"] = health - actor.get_health()
        for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornPopulationCharacter):
            if str(actor.get_population_region()) == region:
                entry["population"][str(actor.get_population_id())] = describe_actor(actor)
        for actor_type in (unreal.StaticMeshActor, unreal.ScalebornExpeditionSite, unreal.ScalebornWarCamp):
            for actor in unreal.GameplayStatics.get_all_actors_of_class(world, actor_type):
                tags = {str(tag) for tag in actor.tags}
                if region not in tags and (actor.get_actor_location() - center).length() >= 100000:
                    continue
                if (("ScalebornArchiveArchitecture" in tags and region in tags)
                        or tags.intersection(VILLAGES)
                        or any(mesh.static_mesh and mesh.static_mesh.get_name() in ARCHITECTURE
                               for mesh in actor.get_components_by_class(unreal.StaticMeshComponent))):
                    entry["architecture"].append(describe_actor(actor))
        REPORT["regions"][region] = entry
        save()
    REPORT["complete"] = True


sequence = run()


def step(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
    save()
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(step)
