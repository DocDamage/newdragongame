"""Guarded Southeast arena installation helpers.

The entry point requires all six absolute input paths and a fresh output manifest.
The pure guard runs before any package or map can be created or saved.
"""
import json
import os
import shutil
from pathlib import Path

import unreal
import southeast_arena_authoring as preview
import preflight_southeast_arena_assembly as preflight
import southeast_harbor_road_fit as coast
import southeast_arena_apply_guard as guard

FOLDER = '/Game/Scaleborn/World/Locations/SoutheastArenaFit'
PACKAGES = {name: f'{FOLDER}/SM_ArenaFit_{name}' for name in ('Sand', 'OuterFooting', 'InnerFooting')}


def journal_file(path):
    """Read the current package fingerprint without changing any recovered file."""
    file = Path(path)
    record = {'path': str(file), 'sha256': None}
    try:
        file.lstat()
    except FileNotFoundError:
        return dict(record, present=False)
    except OSError as error:
        return dict(record, present=None, error=str(error))
    try:
        if file.is_symlink() or not file.is_file():
            return dict(record, present=True, error='Expected a regular package file')
        return dict(record, present=True, sha256=coast.digest(file))
    except OSError as error:
        return dict(record, present=True, error=str(error))


def journal_snapshot(backup):
    reserved = {name: journal_file(backup['generated_assets'][name]['file']) for name in PACKAGES}
    return {'reserved': reserved, 'source_map': journal_file(backup['map']['source']),
            'backup_map': journal_file(backup['map']['backup'])}


def write_journal(path, transaction):
    temporary = path.with_suffix(path.suffix + '.tmp')
    with temporary.open('x', encoding='utf-8') as stream:
        json.dump(transaction, stream, indent=2)
        stream.flush()
        os.fsync(stream.fileno())
    temporary.replace(path)


def validate_preview(path, preflight_path, accepted, map_sha):
    """Bind a completed rendered PIE receipt to the exact editor preflight."""
    receipt = json.loads(Path(path).read_text(encoding='utf-8'))
    assert receipt['operation'] == 'ArenaPreview' and receipt['finished'] and receipt['passed']
    assert receipt['preflight_sha256'] == coast.digest(Path(preflight_path))
    assert receipt['map_before_sha256'] == receipt['map_after_sha256'] == map_sha
    assert receipt['editor_protection']['actor_count'] == accepted['protected']['actor_count'] == 1805
    assert receipt['editor_protection']['actor_sha256'] == accepted['protected']['actor_sha256']
    assert receipt['protected_live_before'] == receipt['protected_live_after']
    assert receipt['grounded_replay_passed'] and receipt['reached_arena_approach']
    entry = receipt['arena_entry']
    assert entry['reached'] and entry['actual_capsule_crossed_gate']
    assert entry['gate']['body_projection']['intersecting_rays'] == 0
    assert all(any(row['hit_trim'] for row in receipt['footings'][ring]['live_collision_witnesses'])
               for ring in ('outer', 'inner'))
    views = receipt['rendered_views']
    expected = {'harbor_cobblestones', 'turning_junction', 'arena_approach',
                'arena_portal', 'arena_sand_and_inner_trim'}
    assert len(views) == 5 and {Path(row['image']).stem for row in views} == expected
    assert all(Path(row['image']).is_file() and Path(row['image']).stat().st_size > 0 for row in views)
    return receipt


def backup_original(project, map_sha, manifest_dir):
    """Back up the exact source map and reject all pre-existing destination assets."""
    source = coast.package_path(project, coast.MAP)
    assert coast.digest(source) == map_sha
    assets = unreal.EditorAssetLibrary
    missing = {}
    for name, package in PACKAGES.items():
        disk = project / 'Content' / (package.removeprefix('/Game/') + '.uasset')
        assert not assets.does_asset_exist(package) and not disk.exists(), package
        missing[name] = {'package': package, 'prior_state': 'absent', 'file': str(disk)}
    manifest_dir = Path(manifest_dir)
    manifest_dir.mkdir(parents=True, exist_ok=True)
    backup = manifest_dir / f'{source.stem}-{map_sha}.umap'
    if not backup.exists():
        shutil.copy2(source, backup)
    assert coast.digest(backup) == map_sha
    return {'map': {'source': str(source), 'backup': str(backup), 'sha256': map_sha}, 'generated_assets': missing}


def build_static_asset(mesh, material, package, expected_triangles, collision):
    """Copy the preview mesh and material into a new local static-mesh package."""
    assert not unreal.EditorAssetLibrary.does_asset_exist(package)
    options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions(
        collision_mode=unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    asset, outcome = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh, package, options)
    assert asset and outcome == unreal.GeometryScriptOutcomePins.SUCCESS, package
    asset.set_material(0, material)
    body = asset.get_editor_property('body_setup')
    body.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    assert asset.get_num_triangles(0) == expected_triangles and asset.get_material(0) == material
    lod = unreal.GeometryScriptMeshReadLOD(lod_type=unreal.GeometryScriptLODType.SOURCE_MODEL, lod_index=0)
    copy, result = unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh_v2(
        asset, unreal.DynamicMesh(), unreal.GeometryScriptCopyMeshFromAssetOptions(), lod)
    assert result == unreal.GeometryScriptOutcomePins.SUCCESS
    assert unreal.GeometryScript_MeshQueries.get_num_uv_sets(copy) > 0
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset, False), package
    return asset


def prepare_geometry(project, actors, dry, accepted):
    """Generate the identical local-coordinate sand and footings used by PIE."""
    ground = preflight.source_ground(project, dry)
    sand, sand_material, sand_report = preview.floor_mesh(actors['sand_floor'], unreal.Vector(), ground, accepted)
    gate = actors['portal']
    stone, = [m for m in gate.static_mesh_component.get_materials() if m.get_name() == preflight.STONE_MATERIAL]
    outer, _, outer_report = preview.stone_footing(accepted['no_save_candidate'], 'outer', ground)
    inner, _, inner_report = preview.stone_footing(accepted['no_save_candidate'], 'inner', ground)
    return {'Sand': (sand, sand_material, sand_report), 'OuterFooting': (outer, stone, outer_report),
            'InnerFooting': (inner, stone, inner_report)}


def stage_map(actors_api, actors, accepted, generated):
    """Stage the scoped edit in memory; save is a separate guarded operation."""
    candidate = accepted['no_save_candidate']['roles']
    moved = {}
    for role, actor in actors.items():
        if role in (*preview.OPENING, 'sand_floor'):
            continue
        before = preflight.actor_row(actor)
        target = candidate[role]['target_location_cm']
        assert actor.set_actor_location(unreal.Vector(*target), False, True), role
        after = preflight.actor_row(actor)
        assert preflight.same_vector(after['pose']['location_cm'], target, .01), role
        assert all(after[key] == before[key] for key in before if key != 'pose'), role
        assert all(after['pose'][key] == before['pose'][key] for key in ('quat_xyzw', 'scale')), role
        moved[role] = {'before': before['pose'], 'after': after['pose']}
    assert len(moved) == 51
    sand_actor = actors['sand_floor']
    sand_actor.static_mesh_component.set_static_mesh(generated['Sand'])
    assert actors_api.set_actor_transform(sand_actor, unreal.Transform()), 'sand identity transform'
    sand_actor.static_mesh_component.set_collision_profile_name('NoCollision')
    assert not sand_actor.static_mesh_component.is_collision_enabled()
    created = []
    for name in ('OuterFooting', 'InnerFooting'):
        actor = actors_api.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(), unreal.Rotator())
        assert actor, name
        actor.set_actor_label('Southeast Arena ' + name)
        actor.tags = [unreal.Name('ScalebornGeneratedLocation'), unreal.Name('ScalebornSoutheastArenaFooting'),
                      unreal.Name('ScalebornSoutheastArena' + name)]
        actor.static_mesh_component.set_static_mesh(generated[name])
        actor.static_mesh_component.set_collision_profile_name('BlockAll')
        assert actor.static_mesh_component.is_collision_enabled()
        assert str(actor.static_mesh_component.get_collision_profile_name()) == 'BlockAll'
        created.append(actor)
    return moved, created


def verify_staged(scene, actors, created, accepted, approved):
    """Compare every protected actor and road pose immediately before map save."""
    assert len(created) == 2 and len(set(created)) == 2
    original_scope = set(actors.values())
    untouched = [actor for actor in scene if actor not in original_scope and actor not in created]
    digest = preview.actor_fingerprint(untouched)
    assert digest['actor_count'] == accepted['protected']['actor_count'] == 1805
    assert digest['actor_sha256'] == accepted['protected']['actor_sha256']
    tiles, road = coast.paving_at(scene, unreal.Vector(), expect_original=False)
    assert len(road) == 9
    for actor in road:
        actual = coast.actor_state(actor)
        expected = approved['fit']['chosen']['poses'][actor.get_name()]
        assert all(preflight.same_vector(actual[key], expected[key], .005)
                   for key in ('position_cm', 'rotation_deg', 'scale')), actor.get_name()
    assert preflight.trial_references(actors) == accepted['trial_references']
    return {'protected': digest, 'original_road_actor_count': len(tiles),
            'road_poses': [coast.actor_state(actor) for actor in road]}


def apply_transaction(levels, actors_api, road_path, dry_path, preflight_path, headless_path, preview_path,
                      review_path, manifest_path):
    """Write new assets, audit staged actors, then save the map once.

    An interrupted run leaves its manifest and generated packages for inspection.
    The original map is never overwritten by an automatic rollback.
    """
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
    evidence = guard.validate(project, road_path, dry_path, preflight_path, headless_path, preview_path, review_path)
    approved = json.loads(Path(road_path).read_text(encoding='utf-8-sig'))
    report = {}
    project, dry, accepted = preview.prepare(levels, approved, Path(dry_path), Path(preflight_path), report)
    before = report['map_before_sha256']
    # guard.validate has already revalidated every individual rendered receipt
    # when the evidence is an aggregate; the older one-run form gets its legacy check.
    if json.loads(Path(preview_path).read_text(encoding='utf-8-sig')).get('operation') != 'ArenaPreviewAggregate':
        validate_preview(preview_path, preflight_path, accepted, before)
    scene = actors_api.get_all_level_actors()
    actors, rows = preflight.scoped_actors(scene, dry)
    assert rows.keys() == accepted['arena_actors'].keys()
    geometry = prepare_geometry(project, actors, dry, accepted)
    manifest_path = Path(manifest_path)
    assert not manifest_path.exists()
    backup = backup_original(project, before, manifest_path.parent / 'AssemblyOriginals')
    transaction = {'state': 'prepared', 'backup': backup, 'guard_evidence': evidence,
                   'preflight_sha256': coast.digest(Path(preflight_path)),
                   'preview_sha256': coast.digest(Path(preview_path)), 'generated': {},
                   'package_attempts': []}

    def record():
        write_journal(manifest_path, transaction)

    record()
    try:
        generated = {}
        for name, (mesh, material, details) in geometry.items():
            expected = details['source_triangle_count'] if name == 'Sand' else details['triangles']
            path = Path(backup['generated_assets'][name]['file'])
            attempt = {'name': name, 'package': PACKAGES[name], 'path': str(path),
                       'state': 'about_to_create_or_save'}
            transaction['package_attempts'].append(attempt)
            transaction['state'] = 'attempting_asset'
            record()
            asset = build_static_asset(mesh, material, PACKAGES[name], expected, name != 'Sand')
            attempt['state'] = 'save_returned'
            generated[name] = asset
            assert path.is_file()
            transaction['generated'][name] = {'path': str(path), 'sha256': coast.digest(path),
                                               'material': material.get_path_name(), 'geometry': details}
            transaction['state'] = 'writing_assets'
            record()
        moved, created = stage_map(actors_api, actors, accepted, generated)
        transaction['staged_audit'] = verify_staged(actors_api.get_all_level_actors(), actors, created, accepted, approved)
        transaction['moved'] = moved
        transaction['state'] = 'ready_to_save_map'
        record()
        assert coast.digest(coast.package_path(project, coast.MAP)) == before
        assert levels.save_current_level(), coast.MAP
        transaction['map_after_sha256'] = coast.digest(coast.package_path(project, coast.MAP))
        assert transaction['map_after_sha256'] != before
        for path, digest in accepted['asset_sha256'].items():
            assert coast.digest(coast.package_path(project, path)) == digest, path
        transaction['state'] = 'saved_needs_installed_verification'
        record()
    except Exception as error:
        transaction['state'] = 'failed_inspect_backup_and_generated_assets'
        transaction['failure'] = repr(error)
        transaction['failure_snapshot'] = journal_snapshot(backup)
        try:
            record()
        except OSError as journal_error:
            raise error from journal_error
        raise
    return transaction


def main():
    # These are explicitly supplied by the launcher; no default or discovery may
    # silently select stale receipts. The review binds the exact five image hashes.
    keys = ('ROAD', 'DRY', 'PREFLIGHT', 'HEADLESS', 'RENDERED', 'REVIEW', 'MANIFEST')
    paths = {key: Path(os.environ['SCALEBORN_ARENA_APPLY_' + key]) for key in keys}
    assert all(path.is_absolute() for path in paths.values())
    assert all(paths[key].is_file() for key in keys if key != 'MANIFEST')
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
    manifest = paths['MANIFEST'].resolve()
    assert manifest.parent == (project / 'Saved/PlanVerification').resolve()
    assert manifest.name.startswith('SoutheastArenaApply-') and manifest.suffix == '.json' and not manifest.exists()
    evidence = guard.validate(project, paths['ROAD'], paths['DRY'], paths['PREFLIGHT'],
                              paths['HEADLESS'], paths['RENDERED'], paths['REVIEW'])
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    result = apply_transaction(levels, actors, paths['ROAD'], paths['DRY'], paths['PREFLIGHT'],
                               paths['HEADLESS'], paths['RENDERED'], paths['REVIEW'], manifest)
    result['guard_evidence'] = evidence
    write_journal(manifest, result)


if __name__ in {'__main__', '<run_path>'}:
    main()
