"""Drive the Southeast trial with normal rifle, movement and hearth input."""

from math import atan2, degrees, hypot
from time import monotonic

import unreal

from southeast_harbor_road_fit import digest, xyz


REINFORCEMENT = "ScalebornSoutheastArenaReinforcement"
REWARD = "ScalebornSoutheastArenaReward"
RIFLE = unreal.ScalebornRiderWeapon.RIFLE


def tagged(world, name):
    return unreal.GameplayStatics.get_all_actors_with_tag(world, name)


def wait(predicate, message, timeout):
    deadline = monotonic() + timeout
    while not predicate():
        assert monotonic() < deadline, message() if callable(message) else message
        yield


def simulation(world, seconds, sample=None):
    ends = unreal.GameplayStatics.get_time_seconds(world) + seconds
    deadline = monotonic() + 20.
    while unreal.GameplayStatics.get_time_seconds(world) < ends:
        assert monotonic() < deadline, "Arena simulation did not advance"
        if sample:
            sample()
        yield


def tap(player, key):
    player.simulate_key(key, True)
    try:
        yield
        yield
    finally:
        player.simulate_key(key, False)
    yield


def leveling_for(rider):
    return next((c for c in rider.get_components_by_class(unreal.ActorComponent)
                 if c.get_class().get_name() == "BPC_Leveling_C"), None)


def currency(leveling):
    return float(leveling.get_editor_property("upgradecurrency"))


def seed_slot(player, rider, slot, primary, epoch, checkpoint):
    stats = player.get_fab_gameplay()
    yield from wait(lambda: stats.get_attribute_count() > 0 and leveling_for(rider) and player.can_load_progress(),
                    "Player stats or the native fixture slot did not initialize", 35.)
    assert not primary.exists() and not unreal.GameplayStatics.does_save_game_exist(slot, 0)
    health = stats.get_health()
    assert health > 100. and health == stats.get_max_health()
    rider.set_editor_property("can_be_damaged", True)
    damage = unreal.GameplayStatics.apply_damage(rider, 45., None, None, None)
    expected_health = stats.get_health()
    assert damage > 0. and expected_health < health
    yield from wait(player.can_load_progress, "Native setup damage did not settle", 12.)
    assert player.scaleborn_save() and primary.is_file()
    loaded = unreal.GameplayStatics.load_game_from_slot(slot, 0)
    assert loaded and loaded.get_editor_property("progress_version") == 2
    seeded_sha = digest(primary)
    assert player.scaleborn_load() and abs(stats.get_health() - expected_health) < .05
    epoch["seed"] = {"slot": slot, "sha256": seeded_sha, "starting_health": health, "loaded_health": expected_health,
                     "native_fixture_damage": damage, "starting_currency": currency(leveling_for(rider))}
    checkpoint("arena_slot_seeded_and_loaded")


def guard_state(guard):
    return {"path": guard.get_path_name(), "role": str(guard.get_beach_role()),
            "health": guard.get_health(), "position_cm": xyz(guard.get_actor_location())}


def site_floor(world, rider, terrain, marker):
    at = marker.get_actor_location()
    hit = unreal.SystemLibrary.line_trace_single_for_objects(
        world, at + unreal.Vector(0., 0., 1000.), at - unreal.Vector(0., 0., 700.),
        [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], True, [rider], unreal.DrawDebugTrace.NONE, False)
    values = hit.to_tuple() if hit else None
    expected = bool(values and values[0] and values[10] == terrain)
    z = values[5].z if expected else None
    return {"marker": marker.get_path_name(), "position_cm": xyz(at), "owner5_reference": expected,
            "ground_cm": z, "marker_minus_ground_cm": at.z - z if expected else None}


def face(player, rider, at):
    delta = at - rider.get_actor_location()
    player.set_control_rotation(unreal.Rotator(yaw=degrees(atan2(delta.y, delta.x))))


def walk_to(world, rider, player, move, at, radius):
    deadline = monotonic() + 28.
    player.simulate_key("W", True)
    try:
        while hypot(rider.get_actor_location().x - at.x, rider.get_actor_location().y - at.y) > radius:
            assert monotonic() < deadline and move.is_moving_on_ground(), (xyz(rider.get_actor_location()), xyz(at))
            face(player, rider, at)
            yield
    finally:
        player.simulate_key("W", False)
        move.stop_movement_immediately()


def fight_round(world, rider, player, move, actions, stats, guards, center, receipts, stage, checkpoint, observe=None,
                witness_before_fire=False):
    camera = unreal.GameplayStatics.get_player_camera_manager(world, 0)
    opening = [guard_state(guard) for guard in guards]
    clips = set()
    row = receipts[stage] = {"opening": opening, "attempts": [], "shots": 0, "hits": 0}
    deadline = monotonic() + 150.

    def sample():
        clips.update(str(guard.get_active_animation()) for guard in guards)
        if observe:
            observe()

    def active_motion_seen():
        return any(clip and not any(name in clip for name in ("Idle", "Patrol", "Walk", "Death", "Hit", "None"))
                   for clip in clips)

    def reload_rifle():
        events = row.setdefault("reloads", [])
        for attempt in range(1, 4):
            yield from wait(player.can_load_progress, "Rider could not prepare another reload", 12.)
            if attempt > 1:
                at = rider.get_actor_location()
                toward_center = hypot(center.x - at.x, center.y - at.y) > 1100.
                threat = min((guard for guard in guards if guard.get_health() > 0.),
                             key=lambda guard: (guard.get_actor_location() - at).length())
                face(player, rider, center if toward_center else threat.get_actor_location())
                key = "W" if toward_center else "S"
                player.simulate_key(key, True)
                try:
                    for _ in simulation(world, .85, sample):
                        at = rider.get_actor_location()
                        assert move.is_moving_on_ground() and hypot(center.x - at.x, center.y - at.y) < 1850.
                        yield
                finally:
                    player.simulate_key(key, False)
                    move.stop_movement_immediately()
                yield from wait(player.can_load_progress, "Rider could not reload after moving", 12.)
            event = {"attempt": attempt, "position_cm": xyz(rider.get_actor_location()),
                     "health_before": stats.get_health()}
            events.append(event)
            yield from tap(player, "R")
            for _ in simulation(world, 6., sample):
                if actions.get_loaded_rounds() > 0:
                    break
                yield
            event.update(loaded_rounds=actions.get_loaded_rounds(), health_after=stats.get_health())
            checkpoint(stage)
            if event["loaded_rounds"] > 0:
                yield from wait(player.can_load_progress, "Native reload did not finish", 10.)
                return
        raise AssertionError("Three native rifle reloads transferred no reserve ammunition")

    if witness_before_fire:
        # Enter normal sentry detection range before ranged damage can reset their AI state.
        target = min(guards, key=lambda guard: (guard.get_actor_location() - rider.get_actor_location()).length())
        yield from walk_to(world, rider, player, move, target.get_actor_location(), 420.)

        def observe_approach():
            sample()
            return active_motion_seen()

        yield from wait(observe_approach, "No native reinforcement motion after grounded approach", 12.)
        row["motions_before_first_shot"] = sorted(clips)
        checkpoint("arena_round_two_reinforcements_engaged")

    while True:
        alive = [guard for guard in guards if guard.get_health() > 0.]
        if not alive:
            break
        assert monotonic() < deadline and stats.get_health() > 0. and player.get_controlled_pawn() == rider, (
            stage, [guard_state(g) for g in alive], row["shots"], stats.get_health())
        assert len(row["attempts"]) < 45, (stage, row["attempts"])
        yield from wait(player.can_load_progress, "Rifle action or damage reaction did not settle", 15.)
        if actions.get_loaded_rounds() == 0:
            yield from reload_rifle()
        target = min(alive, key=lambda g: (g.get_actor_location() - rider.get_actor_location()).length())
        delta = target.get_actor_location() - rider.get_actor_location()
        range_cm = hypot(delta.x, delta.y)
        if range_cm < 360.:
            face(player, rider, target.get_actor_location())
            player.simulate_key("S", True)
            try:
                yield from tap(player, "Q")
                yield from simulation(world, .26, sample)
            finally:
                player.simulate_key("S", False)
                move.stop_movement_immediately()
            yield from wait(player.can_load_progress, "Native defensive roll did not finish", 12.)

        def aim():
            if target.get_health() > 0.:
                at = target.get_actor_location() + unreal.Vector(0., 0., 17.)
                player.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(camera.get_camera_location(), at))
            sample()

        before_ammo = actions.get_loaded_rounds()
        before_hp = [guard.get_health() for guard in guards]
        yield from simulation(world, .25, aim)
        yield from tap(player, "LeftMouseButton")
        yield from simulation(world, .78, aim)
        yield from wait(player.can_load_progress, "Native rifle shot did not finish", 12.)
        after_hp = [guard.get_health() for guard in guards]
        fired = max(0, before_ammo - actions.get_loaded_rounds())
        hit = any(after < before for before, after in zip(before_hp, after_hp))
        row["attempts"].append({"target": target.get_path_name(), "rounds_fired": fired, "health_before": before_hp,
                                "health_after": after_hp, "rider_health": stats.get_health()})
        row["shots"] += fired
        row["hits"] += bool(fired and hit)
        checkpoint(stage)
        if not hit:
            travel = "W" if range_cm >= 730. else "D"
            player.simulate_key(travel, True)
            try:
                face(player, rider, target.get_actor_location())
                yield from simulation(world, .28, sample)
            finally:
                player.simulate_key(travel, False)
                move.stop_movement_immediately()
    row.update(defeated=[guard_state(g) for g in guards], motions=sorted(clips))
    assert row["shots"] > 0 and row["hits"] > 0
    assert active_motion_seen(), clips


def run_reward(world, rider, player, move, terrain, entry, epoch, checkpoint, primary):
    trial, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornArenaTrial)
    assert trial.get_outer() == entry.get_outer()
    stats = player.get_fab_gameplay()
    leveling = leveling_for(rider)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    assert leveling and actions
    assert trial.get_round() == 1 and not trial.is_cleared() and not tagged(world, REINFORCEMENT) and not tagged(world, REWARD)
    guards = list(trial.get_editor_property("opening_guards"))
    posts = list(trial.get_editor_property("reinforcement_posts"))
    reward_post = trial.get_editor_property("reward_post")
    assert [g.get_beach_role() for g in guards] == [unreal.ScalebornBeachRole.SHIELD, unreal.ScalebornBeachRole.CHARGER,
                                                   unreal.ScalebornBeachRole.ARCHER]
    assert sorted(g.get_health() for g in guards) == [90., 145., 160.]
    assert len(posts) == 2 and posts[0].actor_has_tag("ScalebornLocationShield") and posts[1].actor_has_tag("ScalebornLocationCharger")
    assert reward_post.actor_has_tag("ScalebornSoutheastArenaRewardPost")
    assert all(a.get_outer() == trial.get_outer() for a in [*guards, *posts, reward_post])
    epoch["sites"] = {"trial": site_floor(world, rider, terrain, trial),
                      "reinforcements": [site_floor(world, rider, terrain, post) for post in posts],
                      "reward": site_floor(world, rider, terrain, reward_post)}
    checkpoint("arena_ground_and_round_sites")
    assert all(site["owner5_reference"] and abs(site["marker_minus_ground_cm"]) <= 15.
               for site in [epoch["sites"]["trial"], *epoch["sites"]["reinforcements"], epoch["sites"]["reward"]]), epoch["sites"]

    rider.set_editor_property("can_be_damaged", True)
    initial_currency = currency(leveling)
    assert abs(initial_currency - epoch["seed"]["starting_currency"]) < .01
    if actions.get_equipped_weapon() != RIFLE:
        yield from tap(player, "Period")
    yield from wait(lambda: actions.get_equipped_weapon() == RIFLE and player.can_load_progress(), "Rifle did not draw", 15.)
    assert actions.get_loaded_rounds() == 5
    yield from walk_to(world, rider, player, move, trial.get_actor_location(), 850.)
    assert (trial.get_actor_location() - rider.get_actor_location()).length() < 1750.
    appearances = {}

    def sample_reinforcements():
        if any(guard.get_health() > 0. for guard in guards):
            assert trial.get_round() == 1 and not trial.is_cleared()
            return
        for actor in tagged(world, REINFORCEMENT):
            if actor.get_path_name() not in appearances:
                appearances[actor.get_path_name()] = guard_state(actor)

    rounds = epoch["rounds"] = {}
    center = trial.get_actor_location()
    yield from fight_round(world, rider, player, move, actions, stats, guards, center, rounds, "arena_round_one",
                           checkpoint, sample_reinforcements)
    yield from walk_to(world, rider, player, move, trial.get_actor_location(), 900.)
    yield from wait(lambda: trial.get_round() == 2 and len(tagged(world, REINFORCEMENT)) == 2,
                    "Native trial did not spawn both reinforcements after the opening group", 18.)
    sample_reinforcements()
    second = tagged(world, REINFORCEMENT)
    assert {g.get_beach_role() for g in second} == {unreal.ScalebornBeachRole.SHIELD, unreal.ScalebornBeachRole.CHARGER}
    assert sorted(g.get_health() for g in second) == [145., 160.] and not tagged(world, REWARD)
    assert all(g.get_outer() == trial.get_outer() for g in second)
    moves = [guard.get_component_by_class(unreal.CharacterMovementComponent) for guard in second]
    assert all(moves)
    yield from wait(lambda: all(move.is_moving_on_ground() for move in moves), "Reinforcement capsules did not ground", 10.)
    epoch["reinforcement_support"] = [site_floor(world, rider, terrain, guard) for guard in second]
    assert all(support["owner5_reference"] for support in epoch["reinforcement_support"]), epoch["reinforcement_support"]
    # A downward survey can see owner-5 terrain beneath a different movement
    # base; verify the capsule's actual current floor as well.
    actual_floors = [move.get_editor_property("current_floor").get_editor_property("hit_result").to_tuple()
                     for move in moves]
    epoch["reinforcement_current_floors"] = [
        {"actor": row[9].get_path_name() if row[9] else None,
         "component": row[10].get_path_name() if row[10] else None,
         "owner5_reference": bool(row[0] and not row[1] and row[10] == terrain)} for row in actual_floors]
    assert all(row["owner5_reference"] for row in epoch["reinforcement_current_floors"]), epoch["reinforcement_current_floors"]
    first_currency = currency(leveling)
    assert abs(first_currency - initial_currency - 150.) < .01
    epoch["reinforcement_first_observations"] = list(appearances.values())
    checkpoint("arena_both_reinforcements_spawned")

    def observe_second():
        if any(guard.get_health() > 0. for guard in second):
            assert trial.get_round() == 2 and not trial.is_cleared()

    yield from fight_round(world, rider, player, move, actions, stats, second, center, rounds, "arena_round_two", checkpoint,
                           observe_second, witness_before_fire=True)
    yield from walk_to(world, rider, player, move, trial.get_actor_location(), 900.)
    yield from wait(lambda: trial.is_cleared() and len(tagged(world, REWARD)) == 1, "Native trial did not award one hearth", 18.)
    reward, = tagged(world, REWARD)
    assert isinstance(reward, unreal.ScalebornRiderInteractable) and reward.get_outer() == trial.get_outer()
    assert reward.get_editor_property("interaction") == unreal.ScalebornInteraction.HEARTH
    assert (reward_post.get_actor_location() - reward.get_actor_location()).length() < .05
    final_currency = currency(leveling)
    assert abs(final_currency - initial_currency - 300.) < .01
    epoch["reward"] = {"actor": reward.get_path_name(), "currency_initial": initial_currency,
                       "currency_after_opening": first_currency, "currency_after_clear": final_currency}
    checkpoint("arena_native_clear_award")

    yield from walk_to(world, rider, player, move, reward.get_actor_location(), 101.)
    face(player, rider, reward.get_actor_location())
    yield from wait(lambda: "Rest by the hearth" in str(player.get_traversal_prompt()), "Missing native Arena hearth prompt", 10.)
    wounded, ammo = stats.get_health(), actions.get_loaded_rounds()
    assert wounded < stats.get_max_health() and ammo < 5
    yield from tap(player, "E")
    yield from wait(lambda: stats.get_health() == stats.get_max_health() and actions.get_loaded_rounds() == 5,
                    "Native Arena hearth did not restore health and rifle magazine", 15.)
    epoch["reward"].update(health_before=wounded, restored_health=stats.get_health(), loaded_before=ammo,
                           loaded_after=actions.get_loaded_rounds())
    checkpoint("arena_hearth_used_by_input")
    yield from wait(player.can_load_progress, "Native arena hearth rest animation did not settle", 95.)
    assert tagged(world, REWARD) == [reward] and currency(leveling) == final_currency
    assert player.scaleborn_save() and primary.is_file()
    final_sha = digest(primary)
    assert final_sha != epoch["seed"]["sha256"]
    epoch["final_save_sha256"] = final_sha
    epoch["passed"] = True
    checkpoint("arena_two_round_reward_complete")
