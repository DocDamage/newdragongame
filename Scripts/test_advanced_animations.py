"""Exercise the advanced rider and encounter animations through Pirate Beach PIE."""

import json
import math
from pathlib import Path
import traceback

import unreal


LEVEL = "/Game/Maps/PirateBeach/LV_PirateBeach"
REPORT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "advanced_animations_playtest.json"
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert levels.load_level(LEVEL)
levels.editor_request_begin_play()
results = {}


def frames(count):
    for _ in range(count):
        yield


def wait_for(predicate, limit, description):
    for _ in range(limit):
        if predicate():
            return
        yield
    raise AssertionError(description)


def run():
    yield from wait_for(editor.get_game_world, 1200, "PIE did not start")
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from wait_for(lambda: player and player.get_controlled_pawn(), 220, "Scarlett did not spawn")
    rider = player.get_controlled_pawn()
    moves = rider.get_component_by_class(unreal.CharacterMovementComponent)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent)
    dragon = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")[0]
    target = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornPracticeTarget)[0]
    actors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornBeachSentry)
    roles = {actor.get_beach_role(): actor for actor in actors}
    start = rider.get_actor_location()
    start_rotation = rider.get_actor_rotation()
    role = unreal.ScalebornBeachRole

    def clip(actor=None):
        return str(actor.get_active_animation() if actor else animation.get_active_rider_animation())

    def clip_is(name, actor=None):
        return clip(actor).endswith("/" + name)

    def expect(name, limit=180, actor=None):
        seen = set()
        for _ in range(limit):
            seen.add(clip(actor))
            if clip_is(name, actor):
                return
            yield
        raise AssertionError(f"Expected {name}, saw {sorted(seen)}")

    def key(name, down=True):
        player.simulate_key(name, down)

    def tap(name):
        key(name)
        yield from frames(3)
        key(name, False)

    def aim(point):
        for _ in range(12):
            camera = player.player_camera_manager.get_camera_location()
            player.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(camera, point))
            yield

    def place(location, rotation=None):
        moves.stop_movement_immediately()
        facing = rotation or start_rotation
        rider.set_actor_location_and_rotation(location, facing, False, True)
        player.set_control_rotation(facing)
        moves.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from wait_for(moves.is_moving_on_ground, 110, f"No walkable floor at {location}")
        yield from frames(8)

    def near(actor, distance, side=1, y_offset=0.0):
        location = actor.get_actor_location()
        forward = actor.get_actor_forward_vector()
        offset = forward * (distance * side) + actor.get_actor_right_vector() * y_offset
        offset.z = 0
        site = location + offset
        floor = unreal.SystemLibrary.line_trace_single_for_objects(
            world, site + unreal.Vector(0, 0, 175), site - unreal.Vector(0, 0, 380),
            [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [rider, actor], unreal.DrawDebugTrace.NONE, True)
        if floor:
            site.z = floor.to_tuple()[5].z + rider.capsule_component.get_scaled_capsule_half_height() + 6
        yaw = math.degrees(math.atan2(location.y - site.y, location.x - site.x))
        yield from place(site, unreal.Rotator(yaw=yaw))

    def prop(name):
        return next((part for part in rider.get_components_by_class(unreal.StaticMeshComponent)
                     if part.get_name().startswith(name)), None)

    def ward_and_portal():
        yield from tap("K")
        yield from expect("WardPrepare")
        yield from expect("WardHold")
        yield from expect("WardCast")
        dragon_actions = dragon.get_component_by_class(unreal.ScalebornDragonActionComponent)
        yield from wait_for(dragon_actions.has_rider_ward, 120, "Ward did not reach the dragon")
        health = dragon_actions.get_health()
        player.dragon_hit(80, 0)
        assert abs(health - dragon_actions.get_health() - 36) < 1.0, "The ward did not reduce the hit"
        yield from frames(145)
        yield from aim(target.get_actor_location() + unreal.Vector(0, 0, 35))
        key("J")
        try:
            yield from expect("PortalStart")
            yield from expect("PortalLoop")
            yield from wait_for(lambda: prop("PortalFocus") and prop("PortalFocus").is_visible(), 35, "Channel focus was not visible")
            first = prop("PortalFocus").get_world_location()
            yield from aim(target.get_actor_location() + unreal.Vector(85, 0, 5))
            assert (prop("PortalFocus").get_world_location() - first).length() > 25, "Channel did not move with aim"
            yield from tap("Q")
            yield from expect("PortalCancel")
        finally:
            key("J", False)
        yield from frames(65)
        yield from tap("J")
        yield from expect("PortalCastFast")
        return "Ward reduced damage to 36 from 80. Portal focus steered, cancelled, and played its release."

    def crew_and_camp():
        for kind, expected in ((role.LOOKOUT, "CrewWave"), (role.DRUMMER, "CrewDrum")):
            crew = roles[kind]
            yield from near(crew, 165)
            yield from tap("I")
            yield from expect(expected, 45, crew)
        seen = ["CrewWave", "CrewDrum"]
        for name in ("DialogueDismiss", "DialogueShrug", "CrewWave", "DialogueOfferFlower"):
            yield from tap("I")
            yield from expect(name, 30)
            seen.append(name)
        camp = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornCampfire")[0]
        yield from near(camp, 130)
        yield from tap("U")
        yield from expect("WarmHands", 30)
        key("LeftShift")
        try:
            yield from tap("U")
            yield from expect("RestByFire", 30)
        finally:
            key("LeftShift", False)
        return seen + ["WarmHands", "RestByFire"]

    def planted_sword():
        yield from tap("R")
        yield from wait_for(lambda: actions.get_blade_style() == unreal.ScalebornBladeStyle.DUAL, 125, "Draw both swords")
        yield from frames(125)
        point = start + unreal.MathLibrary.get_forward_vector(start_rotation) * 175 - unreal.Vector(0, 0, 75)
        yield from aim(point)
        yield from tap("P")
        yield from expect("SwordPlant")
        yield from expect("PlantedSwordStance")
        blade = prop("PlantedSword")
        assert blade and blade.is_visible() and actions.get_blade_style() == unreal.ScalebornBladeStyle.SINGLE
        yield from frames(85)
        yield from tap("P")
        yield from expect("PlantedSwordRecall")
        yield from expect("SwordCatch")
        assert not blade.is_visible() and actions.get_blade_style() == unreal.ScalebornBladeStyle.DUAL
        return "The planted blade left one sword in hand, returned to the hand, and restored dual stance."

    def polearm():
        yield from tap("One")
        assert actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.POLEARM
        yield from tap("LeftMouseButton")
        yield from expect("SpearThrust")
        yield from tap("LeftMouseButton")
        yield from expect("SpearSweep")
        yield from tap("LeftMouseButton")
        yield from expect("SpearRising")
        yield from frames(80)
        yield from tap("V")
        yield from expect("PolearmShove")
        yield from frames(90)
        yield from tap("LeftAlt")
        yield from expect("SpearOverhead")
        yield from frames(100)
        rider.launch_character(unreal.Vector(0, 0, 560), True, True)
        yield from frames(8)
        yield from tap("V")
        yield from expect("PolearmDown")
        yield from wait_for(moves.is_moving_on_ground, 150, "Rider did not land after the polearm strike")
        yield from frames(80)
        yield from tap("One")
        return "Spear chain, shove, overhead strike, and downward strike played."

    def ground_recovery():
        for counter, ending in ((True, "GroundCounter"), (False, "wrestling_stand_up_defense")):
            assert unreal.GameplayStatics.apply_damage(rider, 80.0, None, target, None) > 0
            yield from expect("GroundDown")
            yield from expect("GroundDownIdle")
            if counter:
                yield from tap("LeftMouseButton")
            yield from expect(ending, 150)
            yield from wait_for(lambda: not clip_is(ending), 290, f"{ending} did not finish")
            yield from frames(40)
        return "Timed ground counter and safe stand-up played."

    def shadowstrike():
        yield from near(target, 280)
        yield from aim(target.get_actor_location() + unreal.Vector(0, 0, 34))
        key("Y")
        try:
            yield from expect("ShadowMark")
            yield from expect("ShadowTarget")
            yield from tap("Q")
            yield from expect("ShadowCancel")
        finally:
            key("Y", False)
        yield from frames(58)
        yield from aim(target.get_actor_location() + unreal.Vector(0, 0, 34))
        key("Y")
        try:
            yield from expect("ShadowTarget")
            yield from frames(5)
        finally:
            key("Y", False)
        for name in ("ShadowStart", "ShadowMid", "ShadowEnd"):
            yield from expect(name)
        return "The mark cancelled, then a second cast chained the three strike clips."

    def distraction_and_charger():
        regular = roles[role.SENTRY]
        yield from near(regular, 420)
        marker = regular.get_actor_location() + regular.get_actor_right_vector() * 125 - unreal.Vector(0, 0, 85)
        yield from aim(marker)
        yield from tap("N")
        for name in ("CharmPrepare", "CharmHold", "CharmThrow"):
            yield from expect(name)
        yield from expect("SentryPatrol", 150, regular)
        original = regular.get_actor_location()
        regular.set_actor_tick_enabled(True)
        yield from wait_for(lambda: (regular.get_actor_location() - original).length() > 35, 95, "Guard did not investigate the throw")
        regular.set_actor_tick_enabled(False)
        charger = roles[role.CHARGER]
        yield from near(charger, 420)
        charger.set_actor_tick_enabled(True)
        for name in ("DeckChargerEntrance", "DeckChargerEntranceHold", "ChargeReady", "ChargeRun"):
            yield from expect(name, 170, charger)
        yield from near(charger, 275, y_offset=370)
        yield from expect("ChargeMiss", 160, charger)
        yield from wait_for(lambda: not clip_is("ChargeMiss", charger), 180, "Charger did not finish recovering")
        for _ in range(5):
            yield from near(charger, 570)
            yield from frames(43)
            if clip_is("ChargeReady", charger) or clip_is("ChargeRun", charger):
                break
        yield from expect("ChargeRun", 340, charger)
        yield from expect("ChargeHit", 170, charger)
        charger.set_actor_tick_enabled(False)
        return "The guard investigated the thrown charm, and the charger recovered from a miss and a hit."

    def air_grapple_and_brake():
        anchors = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornGrappleAnchor")
        anchor = min(anchors, key=lambda obj: (obj.get_actor_location() - start).length())
        center, extent = anchor.get_actor_bounds(True)
        position = start + unreal.Vector(0, 0, 850)
        rider.set_actor_location(position, False, True)
        moves.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        rider.launch_character(unreal.Vector(0, 0, -405), True, True)
        yield from frames(7)
        before = rider.get_velocity().z
        yield from tap("H")
        yield from expect("AirBrakeCast", 30)
        yield from wait_for(lambda: rider.get_velocity().z > before + 95, 34, "Air brake did not reduce fall speed")
        yield from wait_for(moves.is_moving_on_ground, 180, "Air brake prevented landing")
        yield from frames(85)
        rider.set_actor_location(start + unreal.Vector(0, 0, 700), False, True)
        moves.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        rider.launch_character(unreal.Vector(0, 0, 485), True, True)
        yield from aim(center + unreal.Vector(0, 0, 0.58 * extent.z))
        key("LeftShift")
        try:
            yield from tap("X")
        finally:
            key("LeftShift", False)
        for name in ("GrappleStart", "GrappleCast", "GrapplePull", "AirGrappleKick"):
            yield from expect(name, 180)
        assert moves.is_falling()
        return "Brake reduced fall speed. The aerial grapple pulled Scarlett toward the anchor and kicked her clear."

    def overhead_guard():
        guard = roles[role.SHIELD]
        mesh = rider.get_component_by_class(unreal.SkeletalMeshComponent)
        dragon_mesh = dragon.get_component_by_class(unreal.SkeletalMeshComponent)
        seat = unreal.load_asset("/Game/Scaleborn/Rider/DA_ScarlettAnimations").get_editor_property("saddle_transform")
        seat = unreal.MathLibrary.compose_transforms(seat, dragon_mesh.get_socket_transform("DEF-chest"))
        relative = unreal.MathLibrary.compose_transforms(mesh.get_relative_transform(), seat)
        mount = unreal.load_asset("/Game/Dragon_Ride_Animation/Animations/Mount_Dismount_Animations/AS_Mount_Dragon_from_Right")
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(mount, 0, unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh.skeletal_mesh_asset))
        root = unreal.AnimPoseExtensions.get_bone_pose(pose, "root", unreal.AnimPoseSpaces.WORLD)
        spot = unreal.MathLibrary.transform_location(relative, root.translation)
        spot -= dragon.get_actor_forward_vector() * 110
        spot += dragon.get_actor_right_vector() * 190
        spot.z = max(spot.z + 145, dragon.get_actor_location().z)
        yield from place(spot)
        yield from tap("E")
        yield from wait_for(player.is_controlling_dragon, 460, "Could not mount for the overhead guard test")
        assert player.take_off()
        dragon_move = dragon.get_component_by_class(unreal.CharacterMovementComponent)
        yield from wait_for(dragon_move.is_flying, 180, "Dragon did not take off")
        yield from frames(115)
        place_above = guard.get_actor_location() + guard.get_actor_forward_vector() * 250 + unreal.Vector(0, 0, 420)
        dragon.set_actor_location(place_above, False, True)
        dragon_move.stop_movement_immediately()
        guard.set_actor_tick_enabled(True)
        yield from expect("OverheadRaise", 100, guard)
        yield from expect("OverheadHold", 150, guard)
        before = guard.get_health()
        unreal.GameplayStatics.apply_damage(guard, 50, player, dragon, None)
        assert abs(before - guard.get_health() - 6) < 1.0, "Raised shield did not block damage from above"
        return "Raised shield protected against an attack from the flying dragon."

    def deck_archer():
        archer = roles[role.ARCHER]
        dragon_move = dragon.get_component_by_class(unreal.CharacterMovementComponent)
        place_above = archer.get_actor_location() + archer.get_actor_forward_vector() * 420 + unreal.Vector(0, 0, 490)
        dragon.set_actor_location(place_above, False, True)
        dragon_move.stop_movement_immediately()
        archer.set_actor_tick_enabled(True)
        for name in ("DeckArcherEntranceAlt", "PowerDraw", "PowerHold", "PowerFire"):
            yield from expect(name, 180, archer)
        yield from wait_for(lambda: any(arrow.get_owner() == archer for arrow in
                                       unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornArrow)),
                            95, "Archer did not launch an arrow")
        return "The deck archer spotted the dragon, drew, held, and launched an arrow."

    yield from frames(65)
    for actor in actors:
        actor.set_actor_tick_enabled(False)
    results["encounter_roles"] = {"passed": len(roles) == 6, "roles": [str(key) for key in roles]}
    for case in (ward_and_portal, crew_and_camp, ground_recovery, shadowstrike, planted_sword, polearm,
                 distraction_and_charger, air_grapple_and_brake, overhead_guard, deck_archer):
        if case != deck_archer:
            yield from tap("Q")
            yield from frames(70)
            yield from place(start + unreal.Vector(0, 0, 28))
        try:
            results[case.__name__] = {"passed": True, "evidence": (yield from case())}
        except Exception:
            results[case.__name__] = {"passed": False, "error": traceback.format_exc()}
        unreal.log("ADVANCED TEST " + case.__name__ + " " + json.dumps(results[case.__name__]))


sequence = run()


def tick(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        results["setup"] = {"passed": False, "error": traceback.format_exc()}
        unreal.log_error(results["setup"]["error"])
    REPORT.write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.log("ADVANCED ANIMATIONS " + ("PASS" if results and all(case["passed"] for case in results.values()) else "FAIL"))
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
