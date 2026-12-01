"""Check the modeled PNG coast against ground collision and live world content in PIE."""

from array import array
import json
from math import hypot
import os
from pathlib import Path
import random
from time import monotonic
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
STAGE = PROJECT / 'Saved/ReferenceCoast'
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
REGIONS = unreal.ScalebornFabRegions
MAP = unreal.ScalebornWorldMapLibrary
INFO = json.loads((STAGE / 'capture.json').read_text(encoding='utf-8'))
SIDE = 3072
STEP = 1271896.82 / SIDE
RESULT = {'passed': False, 'regions': {}, 'markers': []}
EXPECTED = {
    'PirateBeach': ({'Black_Orc', 'Orc_Raider'}, ('Scarlett\'s home',), 'Oath.Wreck'),
    'NativeAmericanVillage': ({'Orc_Wieh', 'Orc_Jil'}, (), None),
    'PostApocalypticDesert': ({'Desert_Titan', 'Orc_Monster'}, (), 'Oath.Desert'),
    'NortheastReach': ({'Orc_Warden', 'Monkey_King'}, ('Hidden Tomb', 'CryptForge', 'Hearth'), None),
    'SoutheastCoast': (set(), ('Hearth',), None),
    'NorthwestIsland': (set(), (), None),
    'SouthwestIsland': (set(), (), None),
    'DragonCave': ({'The_Wailing_Horror'}, ('Dwarven Citadel',), 'Oath.Cave'),
    'VolcanoLand': ({'Crimson_Eyed_Hellhound', 'Cinder_Hellhound', 'Fire_Demon_Hellhound'},
                    ('Roman Volcanic Temple',), 'Oath.Volcano'),
    'MedievalKingdom': ({'Orc_Brute'}, ('Elven Winter Watchtower',), 'Oath.Keep'),
}
LANDMARKS = {
    'PirateBeach': {'Stormwatch_Lighthouse', 'Stone_Village_Well'},
    'NativeAmericanVillage': {'Moongate_Ruins', 'Ruined_Cottage'},
    'PostApocalypticDesert': {'Sandstone_Fortress_Ruins', 'Desert_Sandstone_Portal', 'Desert_Arch_Ruins_B'},
    'NortheastReach': {'Lost_Stone_Lighthouse', 'Stone_Longhouse', 'Skull_Rock_Temple'},
    'SoutheastCoast': {'Sea_Cliff_Fortress', 'Twin_Ring_Gate', 'Stone_Cottage_A'},
    'VolcanoLand': {'Obsidian_Dragon_Gate', 'Molten_Monolith'},
    'MedievalKingdom': {'Ruined_Gothic_Tower', 'Blacksmith_Forge', 'Medieval_Tavern_Blue'},
}
SELECTED = tuple(filter(None, os.environ.get('SCALEBORN_COAST_TEST_REGIONS', '').split(','))) or tuple(EXPECTED)
REPORT = os.environ.get('SCALEBORN_COAST_TEST_REPORT', 'playtest.json')


def point(u, v, z):
    return unreal.Vector((1572 - v) * STEP, (u - 1427) * STEP, z)


def save():
    (STAGE / REPORT).write_text(json.dumps(RESULT, indent=2), encoding='utf-8')


def wait_for(condition, timeout):
    limit = monotonic() + timeout
    while not condition() and monotonic() < limit:
        yield
    return bool(condition())


def run():
    assert set(SELECTED) <= EXPECTED.keys()
    assert LEVELS.load_level('/Game/Maps/PirateBeach/LV_PirateBeach')
    LEVELS.editor_request_begin_play()
    assert (yield from wait_for(EDITOR.get_game_world, 160)), 'PIE did not start'
    world = EDITOR.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    assert (yield from wait_for(lambda: pc and pc.get_controlled_pawn(), 70)), 'Scarlett did not spawn'
    rider = pc.get_controlled_pawn()
    rider.set_editor_property('can_be_damaged', False)
    move = rider.get_component_by_class(unreal.CharacterMovementComponent)
    stream, = unreal.GameplayStatics.get_all_actors_of_class(world, REGIONS)
    for command in ('s.LevelStreamingActorsUpdateTimeLimit 125', 's.UnregisterComponentsTimeLimit 100'):
        unreal.SystemLibrary.execute_console_command(world, command, pc)
    final_meshes = [a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.StaticMeshActor)
                    if a.actor_has_tag('ScalebornReferenceTerrain')]
    assert len(final_meshes) == 8, f'Expected eight physical terrain meshes, found {len(final_meshes)}'
    data = (STAGE / 'Shoreline.bin').read_bytes()
    raster = data[8 + 2 * SIDE * SIDE:]
    elevations = array('h')
    elevations.frombytes(data[8:8 + 2 * SIDE * SIDE])

    def trace(u, v):
        hit = unreal.SystemLibrary.line_trace_single_for_objects(world, point(u, v, 62000), point(u, v, 200),
            [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], False, [rider], unreal.DrawDebugTrace.NONE, True)
        return hit

    def live(region):
        return {str(a.get_population_id()): a for a in unreal.GameplayStatics.get_all_actors_of_class(
            world, unreal.ScalebornPopulationCharacter) if str(a.get_population_region()) == region}

    def landmarks(region):
        return {str(tag) for a in unreal.GameplayStatics.get_all_actors_with_tag(world, 'ScalebornArchiveArchitecture')
                if a.actor_has_tag(region) for tag in a.tags}

    def marker_snapshot(region, labels, center):
        return [m for m in MAP.collect_live_markers(world) if m.label in labels
                and hypot(m.location.x - center.x, m.location.y - center.y) < 62000]

    for region in SELECTED:
        ids, labels, gate = EXPECTED[region]
        center = REGIONS.get_region_center(region)
        unreal.log(f'REFERENCE_COAST_TEST approaching {region}')
        if region != 'PirateBeach':
            move.stop_movement_immediately()
            move.set_movement_mode(unreal.MovementMode.MOVE_NONE)
            east = center.y + (45000 if region == 'SoutheastCoast' else 0)
            assert rider.set_actor_location(unreal.Vector(center.x, east, 60000), False, True)
        else:
            landed = yield from wait_for(move.is_moving_on_ground, 12)
            RESULT['start'] = {'location': list(rider.get_actor_location().to_tuple()), 'walkable': landed,
                               'movement': str(move.movement_mode)}
        required = (region, 'VolcanoLand') if region == 'DragonCave' else (region,)
        result = {'errors': []}
        if region == 'PirateBeach' and not RESULT['start']['walkable']:
            result['errors'].append('Scarlett did not land at the beach start')
        RESULT['regions'][region] = result
        if not (yield from wait_for(lambda: all(stream.is_region_visible(name) for name in required), 220)):
            result['errors'].append(stream.get_streaming_status(region))
            save()
            continue
        yield from wait_for(lambda: ids <= live(region).keys(), 105 if region == 'MedievalKingdom' else 42)
        population = live(region)
        result['enemies'] = sorted(ids & population.keys())
        if ids - population.keys():
            result['errors'].append(f'Missing enemies {sorted(ids - population.keys())}')
        if gate and not any(str(a.get_gate_id()) == gate for a in unreal.GameplayStatics.get_all_actors_of_class(
                world, unreal.ScalebornOathShard)):
            result['errors'].append(f'Missing {gate}')
        if gate and not pc.is_oath_boss_defeated(gate):
            guardians = {str(a.get_encounter_id()) for a in unreal.GameplayStatics.get_all_actors_of_class(
                world, unreal.ScalebornWorldBoss)}
            result['guardian'] = gate in guardians
            if not result['guardian']:
                result['errors'].append(f'Missing guardian for {gate}')
        yield from wait_for(lambda: set(labels) <= {m.label for m in marker_snapshot(region, labels, center)}, 12)
        markers = marker_snapshot(region, labels, center)
        if set(labels) - {m.label for m in markers}:
            result['errors'].append(f'Missing entrances or hearths {sorted(set(labels) - {m.label for m in markers})}')
        for marker in markers:
            row = {'kind': marker.kind.name, 'label': marker.label, **dict(zip(('x', 'y', 'z'), marker.location.to_tuple()))}
            if row not in RESULT['markers']:
                RESULT['markers'].append(row)
        expected_landmarks = LANDMARKS.get(region, set())
        if expected_landmarks:
            yield from wait_for(lambda: expected_landmarks <= landmarks(region), 16)
            regional_landmarks = landmarks(region)
            result['landmarks'] = sorted(expected_landmarks & regional_landmarks)
            if expected_landmarks - regional_landmarks:
                result['errors'].append(f'Missing architecture {sorted(expected_landmarks - regional_landmarks)}')
        if region in INFO['coastline']:
            owner = INFO['coastline'][region]['owner']
            mesh, = [a for a in final_meshes if a.actor_has_tag(region)]
            area, extent = mesh.get_actor_bounds(False)
            width, height = INFO['coastline'][region]['bounds_cm']
            result['collision_size_cm'] = [round(extent.y * 2), round(extent.x * 2)]
            if abs(extent.y * 2 - width) > STEP * 4 or abs(extent.x * 2 - height) > STEP * 4:
                result['errors'].append('Physical bounds diverge from the reference')
            rng = random.Random(owner)
            counts = {'dry': 0, 'water': 0, 'mismatches': []}
            min_u = max(5, int((area.y - extent.y) / STEP + 1427) - 8)
            max_u = min(SIDE - 6, int((area.y + extent.y) / STEP + 1427) + 8)
            min_v = max(5, int(1572 - (area.x + extent.x) / STEP) - 8)
            max_v = min(SIDE - 6, int(1572 - (area.x - extent.x) / STEP) + 8)
            for _ in range(6000):
                u, v = rng.randint(min_u, max_u), rng.randint(min_v, max_v)
                around = {raster[(v + dy) * SIDE + u + dx] for dx, dy in ((0, 0), (4, 0), (-4, 0), (0, 4), (0, -4))}
                is_dry = around == {owner} and elevations[v * SIDE + u] * 4 > 330
                is_water = around == {0}
                if is_dry and counts['dry'] < 26:
                    counts['dry'] += 1
                    if not trace(u, v): counts['mismatches'].append(('dry', u, v))
                elif is_water and counts['water'] < 26:
                    counts['water'] += 1
                    hit = trace(u, v)
                    if hit:
                        counts['mismatches'].append(('water', u, v, str(hit.to_tuple()[9].get_path_name())))
                if min(counts['dry'], counts['water']) >= 26:
                    break
            result['samples'] = counts
            if counts['mismatches']:
                result['errors'].append('Collision crossed the traced shoreline')
        save()
        unreal.log(f'REFERENCE_COAST_TEST {region} {json.dumps(result)}')
    RESULT['passed'] = all(not x['errors'] for x in RESULT['regions'].values())


sequence = run()


def tick(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        RESULT['error'] = traceback.format_exc()
        unreal.log_error(RESULT['error'])
    save()
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
