"""Verify ambient smoking, rig retargeting, and interruptions through NPC gameplay."""
import json
from math import atan2, degrees
from pathlib import Path
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
REPORT = {"passed": False, "checks": {}}
STAGES = {"Equip", "Light", "HoldIdle", "Inhale", "Exhale", "Stow"}


def until(condition, error, timeout=65):
    deadline = monotonic() + timeout
    while not condition():
        assert monotonic() < deadline, error
        yield


def test():
    assert LEVELS.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "Play-in-editor did not start", 180)
    world = EDITOR.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(lambda: pc and pc.get_controlled_pawn(), "Scarlett did not spawn")
    rider = pc.get_controlled_pawn()

    def actors(kind):
        return unreal.GameplayStatics.get_all_actors_of_class(world, kind)

    def quest_resident():
        return next((actor for actor in actors(unreal.ScalebornPopulationCharacter)
                     if str(actor.get_population_id()) == "Tidemark" and actor.get_resident_greeting()), None)

    def boss():
        return next((actor for actor in actors(unreal.ScalebornWorldBoss)
                     if str(actor.get_encounter_id()) == "Oath.Wreck"), None)

    def sentries():
        found = actors(unreal.ScalebornBeachSentry)
        return sorted((actor for actor in found if actor.get_editor_property("can_be_damaged")),
                      key=lambda actor: not actor.actor_has_tag("ScalebornSiegeGunner"))

    yield from until(lambda: quest_resident() and boss() and sentries(), "Beach NPCs did not stream", 180)
    resident = quest_resident()
    wreck_boss = boss()
    sentry = sentries()[0]
    smoke_class = unreal.load_class(None, "/Script/Scaleborn.ScalebornNpcSmokingComponent")
    variants = set()
    unreal.GameplayStatics.set_global_time_dilation(world, 4)

    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)

    def watch_from(subject, distance, behind=False):
        target = subject.get_actor_location()
        offset = -subject.get_actor_forward_vector() * distance if behind else unreal.Vector(distance, 0, 0)
        location = target + offset + unreal.Vector(0, 0, 330)
        view = unreal.MathLibrary.find_look_at_rotation(location, target)
        rider.set_actor_location_and_rotation(location, unreal.Rotator(yaw=view.yaw), False, True)
        pc.set_control_rotation(view)
        movement.stop_movement_immediately()
        movement.set_movement_mode(unreal.MovementMode.MOVE_FLYING)

    def watch_all_stages(subjects, need_both=False):
        components = {label: actor.get_component_by_class(smoke_class) for label, actor in subjects.items()}
        assert all(components.values()), components
        samples = {key: {"clips": set(), "positions": [], "socket": None, "reach": 0.0, "grip": 0.0}
                   for key in subjects}

        def observed():
            for key, component in components.items():
                active = str(component.get_ambient_smoking_animation())
                if active == "None":
                    continue
                _, _, variant, stage = active.split("_")
                variants.add(variant)
                profile = samples[key]
                profile["clips"].add(stage)
                props = subjects[key].get_components_by_tag(unreal.StaticMeshComponent, "ScalebornNpcCannabisJoint")
                if props and props[0].is_visible():
                    prop = props[0]
                    socket = str(prop.get_attach_socket_name())
                    location = prop.get_world_location()
                    wrist = prop.get_attach_parent().get_socket_location(socket)
                    reach = location - subjects[key].get_actor_location()
                    profile["socket"] = socket
                    profile["reach"] = max(profile["reach"], reach.length())
                    profile["grip"] = max(profile["grip"], (location - wrist).length())
                    if stage in ("Inhale", "Exhale"):
                        profile["positions"].append(reach)
            REPORT.setdefault("observed", {}).update({
                key: {"stages": sorted(profile["clips"]),
                      "position": subjects[key].get_actor_location().to_tuple(),
                      "idle_clip": str(subjects[key].get_population_clip() if key == "Resident"
                                       else subjects[key].get_active_animation() if key == "Sentry"
                                       else subjects[key].get_active_boss_clip()),
                      "velocity": subjects[key].get_velocity().to_tuple()}
                for key, profile in samples.items()})
            return all(profile["clips"] == STAGES for profile in samples.values()) and (not need_both or len(variants) == 2)

        yield from until(observed, f"Missing stages for {', '.join(subjects)}", 100)
        for label, profile in samples.items():
            positions = profile["positions"]
            distance = max(((at - positions[0]).length() for at in positions), default=0)
            REPORT["observed"][label].update({"visible_samples": len(positions), "joint_motion_cm": distance,
                                                "distance_from_body_cm": profile["reach"], "distance_from_wrist_cm": profile["grip"]})
            half_height = subjects[label].capsule_component.get_scaled_capsule_half_height()
            assert profile["socket"] and distance > 7, REPORT["observed"][label]
            assert profile["reach"] < 3 * half_height and profile["grip"] < .4 * half_height, REPORT["observed"][label]
            REPORT["checks"][label] = {"stages": sorted(profile["clips"]), "socket": profile["socket"],
                                        "joint_motion_cm": round(distance, 1)}
            unreal.log(f"NPC smoking verified {label} with {profile['socket']}")
        return components

    watch_from(wreck_boss, 2300)
    yield from watch_all_stages({"Humanoid boss": wreck_boss})

    def smoking(component):
        return str(component.get_ambient_smoking_animation()).endswith("HoldIdle")

    def props(actor):
        return actor.get_components_by_tag(unreal.StaticMeshComponent, "ScalebornNpcCannabisJoint")

    # Stay outside the ballista's firing arc while observing its gunner at rest.
    watch_from(sentry, 2700, behind=True)
    guard = (yield from watch_all_stages({"Sentry": sentry}))["Sentry"]
    yield from until(lambda: smoking(guard), "Sentry did not resume the ambient routine", 75)
    unreal.GameplayStatics.apply_damage(sentry, 12, pc, rider, None)
    yield from until(lambda: not props(sentry), "Combat did not remove the sentry's joint", 8)
    REPORT["checks"]["Combat interrupts smoking"] = True

    watch_from(resident, 810)
    townsperson = (yield from watch_all_stages({"Resident": resident}, need_both=True))["Resident"]
    half = rider.capsule_component.get_scaled_capsule_half_height()

    def can_talk():
        return movement.is_moving_on_ground() and resident.get_population_name() in pc.get_traversal_prompt()

    def approach_resident():
        for x, y in ((1, 0), (0, 1), (-1, 0), (0, -1), (1, 1), (-1, 1), (-1, -1), (1, -1)):
            at = resident.get_actor_location()
            offset = unreal.Vector(x, y, 0).normal() * 145
            point = at + offset
            hit = unreal.SystemLibrary.line_trace_single_for_objects(world, point + unreal.Vector(0, 0, 55),
                point - unreal.Vector(0, 0, 240), [unreal.ObjectTypeQuery.ECC_WORLD_STATIC],
                False, [rider, resident], unreal.DrawDebugTrace.NONE, True)
            if not hit or hit.to_tuple()[7].z < .73:
                continue
            facing = unreal.Rotator(yaw=degrees(atan2(-offset.y, -offset.x)))
            rider.set_actor_location_and_rotation(hit.to_tuple()[4] + unreal.Vector(0, 0, half + 7), facing, False, True)
            pc.set_control_rotation(facing)
            movement.stop_movement_immediately()
            movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
            settle = monotonic() + .65
            while monotonic() < settle:
                if can_talk():
                    return
                yield

    deadline = monotonic() + 95
    while not (can_talk() and smoking(townsperson) and props(resident)):
        assert monotonic() < deadline, f"No conversation prompt while {resident.get_population_name()} was smoking"
        if not can_talk():
            yield from approach_resident()
        yield
    unreal.GameplayStatics.set_global_time_dilation(world, 1)
    prompt = pc.get_traversal_prompt()
    pc.toggle_dragon()  # Invoke the E action without relying on viewport focus in headless PIE.
    action = str(resident.get_population_action())
    assert action == "Talk" and not props(resident), (
        f"{prompt}: interaction left {resident.get_population_name()} in {action} "
        f"with {len(props(resident))} joint props and prompt {pc.get_traversal_prompt()!r}")
    assert pc.get_expedition_steps("Tidemark") != 0, "Tidemark's expedition did not start"
    REPORT["checks"]["Conversation interrupts smoking"] = True
    REPORT["variants"] = sorted(variants)
    REPORT["passed"] = True


sequence = test()


def tick(_dt):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
        unreal.log_error(REPORT["error"])
    (PROJECT / "Saved/npc_smoking_playtest.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    if EDITOR.get_game_world():
        LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
