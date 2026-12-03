"""Read-only audit of a previously saved Southeast arena map.

Called only by a guarded host with explicit absolute paths in SCALEBORN_ARENA_AUDIT_*
for MANIFEST, ROAD, PREFLIGHT, DRY and REPORT. Never creates or saves game packages.
"""
import json
import os
import sys
from pathlib import Path
import traceback

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))

import preflight_southeast_arena_assembly as preflight
import southeast_arena_authoring as arena
import southeast_arena_apply_guard as guard
import southeast_harbor_road_fit as coast


def read(path):
    return json.loads(Path(path).read_text(encoding='utf-8-sig'))


def run(result, paths):
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
    manifest, road, accepted, dry = [read(paths[key]) for key in ('MANIFEST', 'ROAD', 'PREFLIGHT', 'DRY')]
    assert coast.digest(paths['ROAD']) == guard.ROAD_SHA
    assert coast.digest(paths['PREFLIGHT']) == guard.PREFLIGHT_SHA
    assert coast.digest(paths['DRY']) == guard.DRY_SHA == accepted['dry_fit_sha256']
    assert accepted['map_before_sha256'] == accepted['map_after_sha256'] == road['map_after_sha256'] == guard.MAP_SHA
    assert road['operation'] == 'Apply' and road['passed'] and road['finished'] and road['qualified']
    assert manifest['state'] == 'saved_needs_installed_verification'
    assert manifest['preflight_sha256'] == guard.PREFLIGHT_SHA
    assert manifest['guard_evidence']['preflight_sha256'] == guard.PREFLIGHT_SHA
    assert manifest['guard_evidence']['map_sha256'] == guard.MAP_SHA
    map_path = coast.package_path(project, coast.MAP)
    before = coast.digest(map_path)
    assert before == manifest['map_after_sha256'] and before != guard.MAP_SHA
    backup = Path(manifest['backup']['map']['backup']).resolve()
    assert backup.parent == (project / 'Saved/PlanVerification/AssemblyOriginals').resolve()
    assert manifest['backup']['map']['sha256'] == guard.MAP_SHA == coast.digest(backup)
    assert set(manifest['generated']) == {'Sand', 'OuterFooting', 'InnerFooting'}
    generated = {}
    for role, details in manifest['generated'].items():
        path = Path(details['path']).resolve()
        expected_path = (project / 'Content/Scaleborn/World/Locations/SoutheastArenaFit' /
                         f'SM_ArenaFit_{role}.uasset').resolve()
        assert path == expected_path and coast.digest(path) == details['sha256']
        generated[role] = details
    for asset, sha in accepted['asset_sha256'].items():
        assert coast.digest(coast.package_path(project, asset)) == sha, asset
    terrain = accepted['terrain_sha256']
    assert coast.digest(project / preflight.TERRAIN_SOURCE) == terrain['terrain_source']
    assert coast.digest(coast.package_path(project, coast.TERRAIN)) == terrain['live_collision_mesh']
    assert coast.digest(project / 'Content/Scaleborn/World/ReferenceCoast/Shoreline.bin') == terrain['shoreline_owner_grid']

    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    assert levels.load_level(coast.MAP)
    scene = editor.get_all_level_actors()
    by_name = {actor.get_name(): actor for actor in scene}
    assert len(by_name) == len(scene)
    actors = {}
    opening = set(arena.OPENING)
    for role, expected in accepted['arena_actors'].items():
        actor = by_name[expected['name']]
        row = preflight.actor_row(actor)
        for key in ('path', 'name', 'label', 'class', 'tags', 'hidden', 'parent'):
            assert row[key] == expected[key], (role, key)
        if role == 'sand_floor':
            assert row['mesh'] == '/Game/Scaleborn/World/Locations/SoutheastArenaFit/SM_ArenaFit_Sand.SM_ArenaFit_Sand'
            assert row['collision_profile'] == 'NoCollision' and not row['collision_enabled']
            assert actor.static_mesh_component.get_material(0).get_path_name() == generated['Sand']['material']
            assert preflight.same_vector(row['pose']['location_cm'], (0., 0., 0.), .01)
            assert preflight.same_vector(row['pose']['quat_xyzw'], (0., 0., 0., 1.), .0001)
            assert preflight.same_vector(row['pose']['scale'], (1., 1., 1.), .0001)
        else:
            if 'mesh' in expected:
                for key in ('mesh', 'materials', 'collision_profile', 'collision_enabled'):
                    assert row[key] == expected[key], (role, key)
            target = expected['pose']['location_cm'] if role in opening else accepted['no_save_candidate']['roles'][role]['target_location_cm']
            assert preflight.same_vector(row['pose']['location_cm'], target, .01), role
            for key in ('quat_xyzw', 'scale'):
                assert preflight.same_vector(row['pose'][key], expected['pose'][key], .0001), (role, key)
        actors[role] = actor
    assert len(actors) == len(set(actors.values())) == 55
    assert preflight.trial_references(actors) == accepted['trial_references']

    additions = []
    asset_rows = {}
    for name in ('Sand', 'OuterFooting', 'InnerFooting'):
        package = f'/Game/Scaleborn/World/Locations/SoutheastArenaFit/SM_ArenaFit_{name}'
        asset = unreal.load_asset(package)
        assert asset and asset.get_path_name() == package + '.' + package.rsplit('/', 1)[-1]
        triangles = 21256 if name == 'Sand' else generated[name]['geometry']['triangles']
        assert asset.get_num_triangles(0) == triangles
        material = asset.get_material(0)
        assert material and material.get_path_name() == generated[name]['material']
        body = asset.get_editor_property('body_setup')
        assert body.get_editor_property('collision_trace_flag') == unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
        lod = unreal.GeometryScriptMeshReadLOD(lod_type=unreal.GeometryScriptLODType.SOURCE_MODEL, lod_index=0)
        mesh, outcome = unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh_v2(
            asset, unreal.DynamicMesh(), unreal.GeometryScriptCopyMeshFromAssetOptions(), lod)
        assert outcome == unreal.GeometryScriptOutcomePins.SUCCESS
        uv_count = unreal.GeometryScript_MeshQueries.get_num_uv_sets(mesh)
        assert uv_count > 0
        asset_rows[name] = {'sha256': generated[name]['sha256'], 'triangles': triangles,
                            'material': material.get_path_name(), 'uv_channels': uv_count}
        if name == 'Sand':
            continue
        tagged = [a for a in scene if a.actor_has_tag('ScalebornSoutheastArena' + name)]
        assert len(tagged) == 1 and isinstance(tagged[0], unreal.StaticMeshActor)
        actor = tagged[0]
        assert actor not in actors.values() and actor.actor_has_tag('ScalebornSoutheastArenaFooting')
        assert actor.static_mesh_component.static_mesh == asset
        assert str(actor.static_mesh_component.get_collision_profile_name()) == 'BlockAll'
        assert actor.static_mesh_component.is_collision_enabled()
        pose = preflight.transform_row(actor)
        assert preflight.same_vector(pose['location_cm'], (0., 0., 0.), .01)
        assert preflight.same_vector(pose['quat_xyzw'], (0., 0., 0., 1.), .0001)
        assert preflight.same_vector(pose['scale'], (1., 1., 1.), .0001)
        additions.append(actor)
    assert len(additions) == 2
    protected = arena.actor_fingerprint(a for a in scene if a not in set(actors.values()) and a not in additions)
    assert protected['actor_count'] == accepted['protected']['actor_count'] == 1805
    assert protected['actor_sha256'] == accepted['protected']['actor_sha256']
    tiles, road_actors = coast.paving_at(scene, unreal.Vector(), expect_original=False)
    assert len(road_actors) == 9
    for actor in road_actors:
        state = coast.actor_state(actor)
        expected = road['fit']['chosen']['poses'][actor.get_name()]
        assert all(preflight.same_vector(state[key], expected[key], .005) for key in ('position_cm', 'rotation_deg', 'scale'))
    assert coast.digest(map_path) == before
    result.update(operation='ArenaRoadPreservation', passed=True, qualified=True, map_before_sha256=before,
                  map_after_sha256=before, baseline_map_sha256=guard.MAP_SHA, fit=road['fit'],
                  baseline_road_path=str(paths['ROAD']), baseline_road_sha256=guard.ROAD_SHA,
                  preflight_path=str(paths['PREFLIGHT']), preflight_sha256=guard.PREFLIGHT_SHA,
                  dry_path=str(paths['DRY']), dry_sha256=guard.DRY_SHA,
                  transaction_path=str(paths['MANIFEST']), transaction_sha256=coast.digest(paths['MANIFEST']),
                  audit_script_sha256=coast.digest(Path(__file__)), source_asset_sha256=accepted['asset_sha256'],
                  source_terrain_sha256=terrain, protected=protected, scoped_actor_count=len(actors),
                  trial_references=accepted['trial_references'], generated_assets=asset_rows,
                  retained_road_poses=[coast.actor_state(a) for a in road_actors], original_road_actor_count=len(tiles))


def main():
    result = {'operation': 'ArenaRoadPreservation', 'passed': False, 'qualified': False}
    try:
        paths = {key: Path(os.environ['SCALEBORN_ARENA_AUDIT_' + key]).resolve()
                 for key in ('MANIFEST', 'ROAD', 'PREFLIGHT', 'DRY', 'REPORT')}
        assert all(paths[key].is_file() for key in ('MANIFEST', 'ROAD', 'PREFLIGHT', 'DRY'))
        project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
        assert paths['REPORT'].parent == (project / 'Saved/PlanVerification').resolve()
        assert paths['REPORT'].name.startswith('SoutheastArenaPostApplyAudit-') and not paths['REPORT'].exists()
        run(result, paths)
    except Exception:
        result['error'] = traceback.format_exc()
        unreal.log_error(result['error'])
    result['finished'] = True
    if 'paths' in locals() and 'REPORT' in paths and not paths['REPORT'].exists():
        paths['REPORT'].write_text(json.dumps(result, indent=2), encoding='utf-8')
    unreal.SystemLibrary.quit_editor()


if __name__ in ('__main__', '<run_path>'):
    main()
