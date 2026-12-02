"""Exercise the Paragon clips through the Pirate Beach PIE input and encounter paths."""

import ast
import json
import math
from pathlib import Path

import unreal


LEVEL = "/Game/Maps/PirateBeach/LV_PirateBeach"
PREFIX = "Fab/Paragon/"
FRAMES_PER_SECOND = 60
REPORT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "paragon_expansion_playtest.json"
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert levels.load_level(LEVEL), LEVEL

TEST_FLOOR = unreal.Vector(50000, 50000, 9000)
actor_editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
cube = unreal.load_asset("/Engine/BasicShapes/Cube")
fixtures = []


def collision_fixture(offset, scale, rotation=None):
    actor = actor_editor.spawn_actor_from_class(unreal.StaticMeshActor, TEST_FLOOR + offset,
                                               rotation or unreal.Rotator())
    actor.static_mesh_component.set_static_mesh(cube)
    actor.static_mesh_component.set_collision_profile_name("BlockAll")
    actor.set_actor_scale3d(scale)
    fixtures.append(actor)


collision_fixture(unreal.Vector(0, 0, 0), unreal.Vector(20, 30, 0.3))
collision_fixture(unreal.Vector(1700, -1130, 0), unreal.Vector(16, 6, 0.3))
collision_fixture(unreal.Vector(110, 0, 55), unreal.Vector(0.95, 2.4, 0.8))
collision_fixture(unreal.Vector(185, 650, 69), unreal.Vector(2.4, 2.4, 1.08))
collision_fixture(unreal.Vector(185, -650, 100), unreal.Vector(2.4, 2.4, 1.7))
collision_fixture(unreal.Vector(0, 2000, 0), unreal.Vector(16, 6, 0.3), unreal.Rotator(pitch=17))

levels.editor_request_begin_play()
results = {}
world = None
player = None
rider = None
animation = None


def frames(count):
    for _ in range(count):
        yield


def key(name, down=True):
    player.simulate_key(name, down)


def tap(name):
    key(name)
    yield from frames(3)
    key(name, False)


def clip(owner=None):
    return str(owner.get_active_animation() if owner else animation.get_active_rider_animation())


def expect_clips(names, timeout=3, owner=None):
    expected = [name if name.startswith("A_SuppliedHit") else PREFIX + name for name in names]
    found = []
    seen = []
    for _ in range(round(timeout * FRAMES_PER_SECOND)):
        current = clip(owner)
        if current not in seen:
            seen.append(current)
        if current == expected[len(found)]:
            found.append(current)
            if len(found) == len(expected):
                return found
        yield
    raise AssertionError(f"Expected {expected}, reached {found}, saw {seen}")


def aim(location):
    for _ in range(8):
        view = player.player_camera_manager.get_camera_location()
        player.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(view, location))
        yield


def action(key_name, names, timeout=4, release_after=None):
    key(key_name)
    try:
        if release_after is None:
            return (yield from expect_clips(names, timeout))
        found = yield from expect_clips(names[:release_after], timeout)
        key(key_name, False)
        found.extend((yield from expect_clips(names[release_after:], timeout)))
        return found
    finally:
        key(key_name, False)


def reset(location, rotation):
    for k in ("W", "A", "S", "D", "LeftAlt", "LeftControl", "LeftShift", "H", "G", "T"):
        key(k, False)
    yield from frames(115)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    movement.stop_movement_immediately()
    rider.set_actor_location_and_rotation(location, rotation, False, True)
    player.set_control_rotation(rotation)
    yield from frames(20)


def case(name, generator):
    try:
        results[name] = {"passed": True, "evidence": (yield from generator)}
    except AssertionError as error:
        results[name] = {"passed": False, "error": str(error)}
    unreal.log(f"PARAGON TEST {name} {json.dumps(results[name])}")


def direction_reactions(causer):
    expected = (("HitFront", True, 1), ("HitBack", True, -1), ("HitLeft", False, -1), ("HitRight", False, 1))
    observed = []
    for wait_clip, is_forward, sign in expected:
        axis = rider.get_actor_forward_vector() if is_forward else rider.get_actor_right_vector()
        source = rider.get_actor_location() + axis * (245.0 * sign)
        causer.set_actor_location(source, False, True)
        assert (causer.get_actor_location() - source).length() < 2, f"Could not place hit source at {source}"
        unreal.GameplayStatics.apply_damage(rider, 10, None, causer, None)
        observed.extend((yield from expect_clips((wait_clip,), 1)))
        yield from frames(75)
    return observed


def stagger(causer):
    unreal.GameplayStatics.apply_damage(rider, 38, None, causer, None)
    return (yield from expect_clips(("StaggerStart", "StaggerLoop", "StaggerEnd"), 4))


def dual_combat():
    yield from tap("R")
    yield from frames(160)
    observed = yield from action("Six", ("DaggerFlourish",))
    yield from frames(250)
    observed.extend((yield from action("LeftAlt", ("GuardBreak", "HeavyRecover"))))
    yield from frames(78)
    rider.launch_character(unreal.Vector(0, 0, 610), True, True)
    yield from frames(8)
    observed.extend((yield from action("LeftAlt", ("GuardBreakFinisher",))))
    yield from frames(90)
    key("S")
    yield from frames(3)
    key("Q")
    yield from frames(3)
    key("S", False)
    key("Q", False)
    observed.extend((yield from expect_clips(("BackEvadeStart", "BackEvadeMid", "BackEvadeEnd"), 3)))
    return observed


def dive():
    rider.launch_character(unreal.Vector(0, 0, 670), True, True)
    yield from frames(14)
    key("C")
    yield from frames(2)
    key("C", False)
    return (yield from expect_clips(("Dive", "DiveLand"), 4))


def wait_for(condition, timeout, failure):
    for _ in range(round(timeout * FRAMES_PER_SECOND)):
        if condition():
            return
        yield
    raise AssertionError(failure)


def dive_from_dragon(dragon):
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    mesh = rider.get_component_by_class(unreal.SkeletalMeshComponent)
    dragon_mesh = dragon.get_component_by_class(unreal.SkeletalMeshComponent)
    saddle = unreal.load_asset("/Game/Scaleborn/Rider/DA_ScarlettAnimations").get_editor_property("saddle_transform")
    saddle = unreal.MathLibrary.compose_transforms(saddle, dragon_mesh.get_socket_transform("DEF-chest"))
    relative = unreal.MathLibrary.compose_transforms(mesh.get_relative_transform(), saddle)
    clip_source = unreal.load_asset("/Game/Dragon_Ride_Animation/Animations/Mount_Dismount_Animations/AS_Mount_Dragon_from_Right")
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh.skeletal_mesh_asset)
    pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(clip_source, 0, options)
    root = unreal.AnimPoseExtensions.get_bone_pose(pose, "root", unreal.AnimPoseSpaces.WORLD)
    spot = unreal.MathLibrary.transform_location(relative, root.translation)
    spot -= dragon.get_actor_forward_vector() * 110
    spot += dragon.get_actor_right_vector() * 190
    spot.z = max(spot.z + 140, dragon.get_actor_location().z)
    movement.stop_movement_immediately()
    rider.set_actor_location(spot, False, True)
    movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield from wait_for(movement.is_moving_on_ground, 3, "Could not stand beside the saddle")
    yield from frames(8)
    yield from tap("E")
    yield from wait_for(lambda: player.get_controlled_pawn() == dragon, 10, "Could not mount the New Dragon pawn")
    assert player.take_off(), "The New Dragon pawn did not take off"
    movement = dragon.get_component_by_class(unreal.CharacterMovementComponent)
    yield from wait_for(movement.is_flying, 5, "New Dragon never entered the flying movement state")
    yield from frames(110)
    movement.stop_movement_immediately()
    dragon.set_actor_location(dragon.get_actor_location() + unreal.Vector(0, 0, 2350), False, True)
    yield from frames(30)
    yield from tap("E")
    yield from wait_for(lambda: clip().endswith("AS_Jump_Off_Dragon_Mid-Air"), 2, "Air dismount did not start")
    yield from wait_for(lambda: player.get_controlled_pawn() == rider, 6, "Air dismount did not return control to Scarlett")
    return (yield from action("C", ("Dive", "DiveLand"), 5))


def charged_bow():
    yield from tap("Three")
    yield from frames(110)
    seen = yield from action("Seven", ("BowBalance",))
    yield from frames(300)
    seen.extend((yield from action("LeftMouseButton", ("BowQuick",))))
    seen.extend((yield from action("LeftMouseButton", ("BowVolley",))))
    yield from frames(115)
    before = len(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornArrow))
    observed = yield from action("LeftAlt", ("PowerDraw", "PowerHold", "PowerFire"), 3, release_after=2)
    for _ in range(95):
        if len(unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornArrow)) > before:
            return seen + observed
        yield
    raise AssertionError(f"The charged release did not spawn an arrow. Clips: {observed}")


def sneak():
    observed = []
    key("LeftControl")
    try:
        for direction, name in (("W", "SneakForward"), ("S", "SneakBack"), ("A", "SneakLeft"), ("D", "SneakRight")):
            key(direction)
            try:
                observed.extend((yield from expect_clips((name,), 2)))
            finally:
                key(direction, False)
            yield from frames(18)
    finally:
        key("LeftControl", False)
    return observed


def sprint_and_turn():
    key("LeftShift")
    key("W")
    try:
        observed = yield from expect_clips(("SprintStart", "SprintLoop"), 2)
    finally:
        key("W", False)
        key("LeftShift", False)
    observed.extend((yield from expect_clips(("SprintStop",), 2)))
    yield from frames(65)
    rotation = player.get_control_rotation()
    player.set_control_rotation(unreal.Rotator(yaw=rotation.yaw + 88))
    observed.extend((yield from expect_clips(("TurnRight",), 2)))
    yield from frames(55)
    player.set_control_rotation(rotation)
    observed.extend((yield from expect_clips(("TurnLeft",), 2)))
    return observed


def backward_jog(prefix="JogBack"):
    flat = TEST_FLOOR + unreal.Vector(400, -1130, 115)
    facing = unreal.Rotator()
    yield from reset(flat, facing)
    key("S")
    try:
        observed = yield from expect_clips((prefix + "Start", prefix), 2)
        assert rider.get_velocity().x < -125 and rider.get_actor_forward_vector().x > 0.85, (
            f"Scarlett did not travel backward while facing forward, velocity {rider.get_velocity()}, rotation {rider.get_actor_rotation()}")
        for button, suffix in (("A", "CircleLeft"), ("D", "CircleRight")):
            key(button)
            try:
                observed.extend((yield from expect_clips((prefix + suffix,), 1)))
                yield from frames(5)
            finally:
                key(button, False)
            yield from expect_clips((prefix,), 1)
        key("S", False)
        key("W")
        observed.extend((yield from expect_clips((prefix + "Pivot",), 1)))
    finally:
        key("S", False)
        key("W", False)
    yield from reset(flat, facing)
    key("S")
    yield from expect_clips((prefix,), 2)
    key("S", False)
    observed.extend((yield from expect_clips((prefix + "Stop",), 1)))
    for yaw, suffix in ((180, "Uphill"), (0, "Downhill")):
        yield from reset(TEST_FLOOR + unreal.Vector(0, 2000, 117), unreal.Rotator(yaw=yaw))
        observed.extend((yield from action("S", (prefix + "Start", prefix + suffix), 2)))
    return observed


def backward_jog_spins(prefix="JogBack", fast=False):
    observed = []
    start = TEST_FLOOR + unreal.Vector(-380, -1130, 115)
    for angle, side in ((-165, "Left"), (165, "Right")):
        yield from reset(start, unreal.Rotator())
        key("W")
        if fast:
            key("LeftShift")
        try:
            yield from wait_for(lambda: rider.get_velocity().x > (450 if fast else 180), 2, "The forward jog did not gain speed")
            player.set_control_rotation(unreal.Rotator(yaw=angle))
            key("W", False)
            key("LeftShift", False)
            key("S")
            alternate = "Alt" if fast else ""
            observed.extend((yield from expect_clips((f"{prefix}FromForward{side}{alternate}", prefix), 2)))
            assert rider.get_velocity().x > 100 and rider.get_actor_forward_vector().x < -0.85
            player.set_control_rotation(unreal.Rotator())
            key("S", False)
            key("W")
            reverse_side = "Right" if side == "Left" else "Left"
            observed.extend((yield from expect_clips((f"{prefix}ToForward{reverse_side}",), 1)))
        finally:
            key("S", False)
            key("W", False)
            key("LeftShift", False)
    return observed


def moving_blade_combos(target):
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    if not actions.has_drawn_blades():
        yield from tap("R")
        yield from frames(160)
    assert actions.has_drawn_blades()
    flat = TEST_FLOOR + unreal.Vector(-715, -1130, 115)
    yield from reset(flat, unreal.Rotator())
    key("S")
    try:
        observed = yield from expect_clips(("JogBackArmedStart", "JogBackArmed"), 2)
        yield from tap("LeftMouseButton")
        observed.extend((yield from expect_clips(("MovingBladeA",), 1)))
        yield from frames(8)
        assert rider.get_velocity().x < -100 and rider.get_actor_forward_vector().x > 0.85
    finally:
        key("S", False)

    original = target.get_actor_location()
    yield from reset(flat, unreal.Rotator())
    target.set_actor_location(flat + unreal.Vector(330, 0, -44), False, True)
    start_hits = target.get_editor_property("hits")
    key("W")
    try:
        yield from wait_for(lambda: rider.get_velocity().x > 220, 2, "Rider did not start jogging")
        yield from tap("LeftMouseButton")
        observed.extend((yield from expect_clips(("MovingBladeA",), 1)))
        yield from tap("LeftMouseButton")
        yield from wait_for(lambda: target.get_editor_property("hits") > start_hits, 1, "Moving strike missed the practice target")
        target.set_actor_location(original, False, True)
        observed.extend((yield from expect_clips(("MovingBladeB",), 2)))
        assert rider.get_velocity().x > 150, "Attacking stopped the jog"
        key("W", False)
        key("D")
        yield from tap("LeftMouseButton")
        observed.extend((yield from expect_clips(("MovingBladeC",), 2)))
        assert rider.get_velocity().y > 125, "The rider could not steer during moving attacks"
    finally:
        key("W", False)
        key("D", False)
        target.set_actor_location(original, False, True)

    yield from reset(flat, unreal.Rotator())
    key("S")
    key("LeftShift")
    try:
        yield from expect_clips(("JogBackArmed",), 2)
        assert rider.get_velocity().x < -125
    finally:
        key("S", False)
        key("LeftShift", False)
    observed.extend((yield from expect_clips(("JogBackArmedStop",), 1)))

    yield from reset(flat, unreal.Rotator())
    key("LeftShift")
    key("W")
    try:
        yield from wait_for(lambda: rider.get_velocity().x > 350, 2, "Rider did not start sprinting")
        for suffix in "ABCD":
            yield from tap("LeftMouseButton")
            observed.extend((yield from expect_clips((f"MovingBladeFast{suffix}",), 2)))
    finally:
        key("W", False)
        key("LeftShift", False)

    yield from reset(flat, unreal.Rotator())
    key("W")
    try:
        yield from wait_for(lambda: rider.get_velocity().x > 220, 2, "Rider did not start the heavy combo in motion")
        for expected in (("MovingBladeHeavyA", "MovingBladeRecoverA"), ("MovingBladeHeavyB", "MovingBladeRecoverB"),
                         ("MovingBladeHeavyC",), ("MovingBladeHeavyD",)):
            yield from tap("LeftAlt")
            observed.extend((yield from expect_clips(expected, 2)))
        assert rider.get_velocity().x > 120, "Heavy recovery stopped the rider"
    finally:
        key("W", False)
    return observed


def traversal_and_pivot():
    moves = rider.get_component_by_class(unreal.CharacterMovementComponent)
    expected = ("Vault", "MantleLow", "LedgeHang")
    for lane, name in zip((0, 650, -650), expected):
        base = TEST_FLOOR + unreal.Vector(0, lane, rider.capsule_component.get_scaled_capsule_half_height() + 30)
        moves.stop_movement_immediately()
        rider.set_actor_location_and_rotation(base, unreal.Rotator(), False, True)
        player.set_control_rotation(unreal.Rotator())
        yield from frames(15)
        yield from tap("Z")
        assert clip() == f"Fab/Traversal/{name}", f"Expected {name}, got {clip()}"
        if name == "LedgeHang":
            yield from frames(24)
            assert moves.is_flying(), "The rider did not hold onto the edge"
            yield from tap("Z")
            assert clip() == "Fab/Traversal/LedgePullUp", f"Pull-up did not start: {clip()}"
        yield from wait_for(moves.is_moving_on_ground, 4, f"{name} did not finish")
        assert rider.get_actor_location().x > base.x + 66, f"{name} stopped before crossing the edge"
    rider.set_actor_location_and_rotation(TEST_FLOOR + unreal.Vector(0, 1150, 115), unreal.Rotator(), False, True)
    yield from frames(16)
    key("LeftShift")
    key("W")
    try:
        yield from expect_clips(("SprintStart", "SprintLoop"), 2)
        yield from frames(20)
        key("W", False)
        key("S", True)
        yield from expect_clips(("SprintPivot",), 1)
    finally:
        for name in ("W", "S", "LeftShift"):
            key(name, False)
    slope_clips = []
    for yaw, name in ((0, "SprintUphill"), (180, "SprintDownhill")):
        slope = unreal.Rotator(yaw=yaw)
        moves.stop_movement_immediately()
        rider.set_actor_location_and_rotation(TEST_FLOOR + unreal.Vector(0, 2000, 117), slope, False, True)
        player.set_control_rotation(slope)
        yield from frames(48)
        key("LeftShift")
        key("W")
        try:
            slope_clips.extend((yield from expect_clips((name,), 2)))
        finally:
            key("W", False)
            key("LeftShift", False)
    return list(expected) + ["LedgePullUp", "SprintPivot"] + slope_clips


def cast():
    destination = rider.get_actor_location() + rider.get_actor_forward_vector() * 400 - unreal.Vector(0, 0, 80)
    yield from aim(destination)
    return (yield from action("G", ("GroundCastStart", "GroundCastHold", "GroundCastFire"), 4, release_after=2))


def grapple(anchor):
    assert anchor, "No visible grapple anchor spawned"
    origin = rider.get_actor_location()
    center, extent = anchor.get_actor_bounds(True)
    yield from aim(center + unreal.Vector(0, 0, 0.58 * extent.z))
    key("LeftShift")
    try:
        result = yield from action("X", ("GrappleStart", "GrappleCast", "GrapplePull"), 4)
    finally:
        key("LeftShift", False)
    yield from frames(54)
    assert (rider.get_actor_location() - origin).length() > 150, "Grapple did not move Scarlett"
    return result


def recall(dragon):
    rider.set_actor_location(rider.get_actor_location() + rider.get_actor_right_vector() * 330, False, True)
    yield from frames(10)
    origin = rider.get_actor_location()
    observed = yield from action("B", ("RecallStart", "RecallLoop", "RecallEnd"), 5)
    moved = (rider.get_actor_location() - origin).length()
    assert moved > 150, f"Roost recall moved {moved:.1f} cm"
    dragon_distance = (dragon.get_actor_location() - rider.get_actor_location()).length()
    assert dragon_distance < 820, f"Recall arrived {dragon_distance:.1f} cm from the dragon's roost"
    return {"clips": observed, "traveled_cm": round(moved), "dragon_distance_cm": round(dragon_distance)}


def place_rider_relative_to(encounter, distance, forward=True, toward_start=False, side=0):
    location = encounter.get_actor_location()
    if toward_start:
        start = rider.get_actor_location()
        length = math.hypot(start.x - location.x, start.y - location.y)
        dx, dy = (start.x - location.x) / length, (start.y - location.y) / length
    else:
        direction = encounter.get_actor_right_vector() if side else encounter.get_actor_forward_vector()
        sign = side or (1 if forward else -1)
        dx, dy = direction.x * sign, direction.y * sign
    x, y = location.x + dx * distance, location.y + dy * distance
    hit = unreal.SystemLibrary.line_trace_single(
        world, unreal.Vector(x, y, location.z + 200), unreal.Vector(x, y, location.z - 170),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [rider, encounter], unreal.DrawDebugTrace.NONE, True)
    z = hit.to_tuple()[4].z + rider.capsule_component.get_scaled_capsule_half_height() + 3 if hit else location.z
    spot = unreal.Vector(x, y, z)
    toward_enemy = unreal.Rotator(yaw=math.degrees(math.atan2(location.y - y, location.x - x)))
    rider.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
    rider.set_actor_location_and_rotation(spot, toward_enemy, False, True)
    player.set_control_rotation(toward_enemy)


def enemy(encounter, ally):
    assert encounter, "No sparring sentry spawned"
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    if actions.get_equipped_weapon() == unreal.ScalebornRiderWeapon.BOW:
        yield from tap("Three")
        yield from frames(65)
    if not actions.has_drawn_blades():
        yield from tap("R")
        yield from frames(110)
    place_rider_relative_to(encounter, 420, toward_start=True)
    encounter.set_actor_tick_enabled(True)
    result = yield from expect_clips(("SentryAlert", "SentryPoint"), 7, encounter)
    yield from expect_clips(("ShieldDeploy",), 2, ally)
    result.extend((yield from expect_clips(("SentryChase", "SentryAttack"), 7, encounter)))
    yield from expect_clips(("HitFront",), 3)
    result.extend((yield from expect_clips(("SentryAttackAlternate",), 7, encounter)))
    place_rider_relative_to(encounter, 145)
    yield from frames(8)
    result.extend((yield from action("RightMouseButton", ("Parry",), 1)))
    result.extend((yield from expect_clips(("SentryAttackHeavy",), 7, encounter)))
    assert encounter.get_health() > 0, "Sentry health not initialized"
    place_rider_relative_to(encounter, 115, side=1)
    unreal.GameplayStatics.apply_damage(encounter, 7, player, rider, None)
    result.extend((yield from expect_clips(("A_SuppliedHitRight",), 2, encounter)))
    place_rider_relative_to(encounter, 115, forward=False)
    unreal.GameplayStatics.apply_damage(encounter, 7, player, rider, None)
    result.extend((yield from expect_clips(("SentryHitBack",), 2, encounter)))
    unreal.GameplayStatics.apply_damage(encounter, 999, player, rider, None)
    result.extend((yield from expect_clips(("SentryDeathBack",), 2, encounter)))
    assert encounter.get_health() == 0
    return result


def sword_flight():
    blade = next((part for part in rider.get_components_by_class(unreal.StaticMeshComponent)
                  if part.get_name() == "RightKatana"), None)
    assert blade, "The equipped dual swords had no right blade"
    result = yield from action("T", ("SwordAim", "SwordThrow"), 4, release_after=1)
    yield from wait_for(lambda: blade.get_attach_parent() is None, 2, "The sword never left Scarlett's grip")
    result.extend((yield from expect_clips(("SwordCatch",), 3)))
    yield from wait_for(lambda: blade.get_attach_parent() is not None and str(blade.get_attach_socket_name()) == "hand_r",
                        2, "The sword did not return to Scarlett's hand")
    return result


def guard(encounter):
    assert encounter, "No shield guard spawned"
    place_rider_relative_to(encounter, 410, toward_start=True)
    encounter.set_actor_tick_enabled(True)
    result = yield from expect_clips(("ShieldDeploy", "ShieldForward"), 6, encounter)
    place_rider_relative_to(encounter, 98)
    result.extend((yield from expect_clips(("ShieldBack",), 1, encounter)))
    encounter.get_component_by_class(unreal.CharacterMovementComponent).stop_movement_immediately()
    place_rider_relative_to(encounter, 150)
    result.extend((yield from expect_clips(("ShieldIdle",), 1, encounter)))
    for sign, name in ((-1, "ShieldLeft"), (1, "ShieldRight")):
        place_rider_relative_to(encounter, 150)
        seen = set()
        for _ in range(25):
            right = encounter.get_actor_right_vector()
            rider.add_movement_input(unreal.Vector(right.x * sign, right.y * sign, 0), 1, True)
            current = clip(encounter)
            seen.add(current)
            if current == PREFIX + name:
                result.append(current)
                break
            yield
        assert PREFIX + name in result, f"The guard did not play {name}. Saw {sorted(seen)}, rider velocity {rider.get_velocity()}"
    place_rider_relative_to(encounter, 150)
    health = encounter.get_health()
    unreal.GameplayStatics.apply_damage(encounter, 30, player, rider, None)
    assert health - encounter.get_health() < 10, "Shield did not mitigate a direct hit"
    unreal.GameplayStatics.apply_damage(encounter, 30, player, rider, unreal.ScalebornGuardBreakDamage)
    assert health - encounter.get_health() > 30, "Guard-break damage was blocked"
    result.extend((yield from expect_clips(("A_SuppliedHitHeavy",), 2, encounter)))
    unreal.GameplayStatics.apply_damage(encounter, 999, player, rider, None)
    result.extend((yield from expect_clips(("SentryDeathFront",), 2, encounter)))
    assert encounter.get_health() == 0
    return result


def run():
    global world, player, rider, animation
    for _ in range(900):
        world = editor.get_game_world()
        player = unreal.GameplayStatics.get_player_controller(world, 0) if world else None
        rider = player.get_controlled_pawn() if player else None
        animation = rider.get_component_by_class(unreal.ScalebornRiderAnimationComponent) if rider else None
        if animation:
            break
        yield
    assert animation, "Scarlett did not spawn with her animation component"
    yield from frames(95)
    start = rider.get_actor_location()
    rotation = rider.get_actor_rotation()
    importer = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "Scripts/build_paragon_combat.py"
    manifest = next(node.value for node in ast.parse(importer.read_text()).body
                    if isinstance(node, ast.Assign)
                    and any(isinstance(target, ast.Name) and target.id == "ADDITIONAL_CLIPS" for target in node.targets))
    expected = {PREFIX + name for name, _ in ast.literal_eval(manifest)}
    catalog = {str(x) for x in animation.get_rider_animation_ids()}
    assert expected <= catalog, sorted(expected - catalog)
    assert len([name for name in catalog if name.startswith(PREFIX + "JogBack")]) == 26
    assert len([name for name in catalog if name.startswith(PREFIX + "MovingBlade")]) == 13
    results["animation_catalog"] = {"passed": True, "evidence": len(expected)}
    dragons = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")
    assert len(dragons) == 1 and dragons[0].get_class().get_path_name().startswith("/Game/Dragon/Blueprints/BP_DragonCharacter"), dragons
    results["new_dragon"] = {"passed": True, "evidence": dragons[0].get_class().get_path_name()}
    anchors = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornGrappleAnchor")
    encounter_actors = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornBeachSentry)
    enemies = [actor for actor in encounter_actors if actor.get_beach_role() in
               (unreal.ScalebornBeachRole.SENTRY, unreal.ScalebornBeachRole.SHIELD)]
    assert len(enemies) == 2, f"Expected two beach enemies, saw {len(enemies)}"
    yield from wait_for(lambda: any(clip(sentry) == PREFIX + "SentryPatrol" for sentry in enemies),
                        4, "Sentries never left their idle")
    results["beach_patrol"] = {"passed": True, "evidence": [clip(sentry) for sentry in enemies]}
    for sentry in encounter_actors:
        sentry.set_actor_tick_enabled(False)
    targets = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornPracticeTarget)
    assert targets, "The beach practice target did not spawn"
    causer = targets[0]
    target_location = causer.get_actor_location()
    yield from case("four_hit_reactions", direction_reactions(causer))
    yield from case("stagger", stagger(causer))
    causer.set_actor_location(target_location, False, True)
    yield from reset(start, rotation)
    yield from case("turns_and_sprint", sprint_and_turn())
    yield from reset(start, rotation)
    yield from case("four_way_sneak", sneak())
    yield from reset(start, rotation)
    yield from case("backward_jog", backward_jog())
    yield from case("backward_jog_spins", backward_jog_spins())
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    yield from reset(start, rotation)
    if not actions.has_drawn_blades():
        yield from tap("R")
        yield from frames(160)
    yield from case("armed_backward_jog", backward_jog("JogBackArmed"))
    yield from case("armed_backward_jog_spins", backward_jog_spins("JogBackArmed"))
    yield from case("armed_fast_backward_jog_spins", backward_jog_spins("JogBackArmed", fast=True))
    yield from case("moving_blade_combos", moving_blade_combos(causer))
    yield from reset(start, rotation)
    if actions.has_drawn_blades():
        yield from tap("R")
        yield from frames(160)
    yield from reset(start, rotation)
    for name, key_name in (("Meditate", "F5"), ("Waiting", "F6"), ("QuietSignal", "F7"),
                           ("Salute", "Eight"), ("Celebrate", "Nine")):
        yield from case(name, action(key_name, (name,)))
        yield from reset(start, rotation)
    yield from case("dive", dive())
    yield from reset(start, rotation)
    yield from case("ground_cast", cast())
    yield from reset(start, rotation)
    yield from case("hover_cast", action("H", ("HoverStart", "HoverLoop", "HoverLand"), 4, release_after=2))
    yield from reset(start, rotation)
    yield from case("grapple", grapple(anchors[0] if anchors else None))
    yield from reset(start, rotation)
    yield from case("roost_recall", recall(dragons[0]))
    yield from reset(start, rotation)
    yield from case("dual_combat", dual_combat())
    yield from reset(start, rotation)
    yield from case("sword_throw", sword_flight())
    yield from reset(start, rotation)
    yield from case("charged_bow", charged_bow())
    yield from reset(start, rotation)
    regular = next((a for a in enemies if a.get_health() == 115), None)
    shield = next((a for a in enemies if a.get_health() == 145), None)
    yield from case("beach_sentry", enemy(regular, shield))
    yield from reset(start, rotation)
    yield from case("shield_guard", guard(next((a for a in enemies if a.get_health() == 145), None)))
    yield from reset(start, rotation)
    yield from case("traversal_and_pivot", traversal_and_pivot())
    yield from reset(start, rotation)
    yield from case("dive_from_new_dragon", dive_from_dragon(dragons[0]))


sequence = run()


def tick(_delta_time):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception as error:
        import traceback
        unreal.log_error(traceback.format_exc())
        results["test_error"] = {"passed": False, "error": str(error)}
    REPORT.write_text(json.dumps(results, indent=2))
    unreal.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    unreal.log("PARAGON EXPANSION " + ("PASS" if results and all(case['passed'] for case in results.values()) else "FAIL"))
    cleanup = None

    def remove_fixtures(_):
        if editor.get_game_world():
            return
        unreal.unregister_slate_post_tick_callback(cleanup)
        actor_editor.destroy_actors(fixtures)
        unreal.SystemLibrary.quit_editor()

    cleanup = unreal.register_slate_post_tick_callback(remove_fixtures)


handle = unreal.register_slate_post_tick_callback(tick)
