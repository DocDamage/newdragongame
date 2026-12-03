"""Pure receipt and provenance gate for the Southeast arena write transaction."""
import hashlib
import json
from pathlib import Path

MAP_SHA = 'C1992ABF6536BE88624CF030DB8AEF18FAB6655802E8E3D3B0F8EB7FBFE69DF0'
PREFLIGHT_NAME = 'ScalebornHarborArenaRoad-ArenaPreflight-52b9a1c2.json'
PREFLIGHT_SHA = '6A2786278215A46A8CFDA6FCEFCA60061226FE71FEEC0533AAA43F675CAC5469'
ROAD_SHA = '60C22C5F9330425A7C249AC18BF5243E2674568BF325AB61BE035DED7CD48DC2'
DRY_SHA = '13F199FC98BDDCC623235721CA411E8C79A8E3ACE9AFB0D52C6FE75BABFBF847'
VIEWS = {'harbor_cobblestones', 'turning_junction', 'arena_approach', 'arena_portal', 'arena_sand_and_inner_trim'}
SCRIPTS = ('southeast_arena_authoring.py', 'preflight_southeast_arena_assembly.py',
           'southeast_harbor_road_fit.py', 'test_southeast_harbor_road.py',
           'southeast_arena_reward.py', 'verify_southeast_harbor_road.ps1',
           'southeast_arena_apply_guard.py', 'southeast_arena_apply.py',
           'southeast_arena_capture_aggregate.py')


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest().upper()


def load(path):
    return json.loads(Path(path).read_text(encoding='utf-8-sig'))


def package_file(project, asset):
    assert asset.startswith('/Game/')
    return Path(project) / 'Content' / (asset.split('.', 1)[0][len('/Game/'):] + '.uasset')


def verify_preview(project, path, rendered, before, preflight, preflight_sha, scripts, assets):
    row = load(path)
    path = Path(path).resolve()
    wrapper = load(path.with_name(path.stem + '-receipt.json'))
    assert wrapper['Mode'] == 'ArenaPreview' and wrapper['ExitCode'] == 0 and not wrapper['Termination']
    assert wrapper['Render'] is rendered and wrapper['SaveSlotsAbsent'] and wrapper['ProtectedSavesUnchanged']
    assert wrapper['BeforeSha256'] == wrapper['AfterSha256'] == before
    assert Path(wrapper['Report']).resolve() == path
    assert wrapper['ReportSha256'] == digest(path)
    assert wrapper['BinaryInputsUnchanged']
    assert digest(wrapper['EditorExecutable']) == wrapper['EditorExecutableSha256']
    assert Path(wrapper['GameModule']).resolve() == (Path(project).resolve() / 'Binaries/Win64/UnrealEditor-Scaleborn.dll').resolve()
    assert digest(wrapper['GameModule']) == wrapper['GameModuleSha256']
    assert isinstance(wrapper['ArenaSerialAssetCompilation'], bool)
    if wrapper['ArenaSerialAssetCompilation']:
        assert wrapper['RequestedLoaderSettings'] == {'StaticMeshCompilationMaxConcurrency': 1,
            'TextureCompilationMaxConcurrency': 1, 'StaticMeshPlayInEditorMode': 0}
        assert row['effective_loader_settings'] == wrapper['RequestedLoaderSettings']
    else:
        assert wrapper['RequestedLoaderSettings'] is None
    assert row['operation'] == 'ArenaPreview' and row['passed'] and row['finished']
    assert row['map_before_sha256'] == row['map_after_sha256'] == before
    assert row['preflight_sha256'] == preflight_sha and row['preview_script_sha256'] == scripts
    assert row['source_asset_sha256'] == assets and row['source_terrain_sha256'] == preflight['terrain_sha256']
    assert row['editor_protection']['actor_count'] == 1805
    assert row['editor_protection']['actor_sha256'] == preflight['protected']['actor_sha256']
    assert row['protected_live_before'] == row['protected_live_after']
    assert row['grounded_replay_passed'] and row['reached_arena_approach']
    assert row['arena_entry']['reached'] and row['arena_entry']['actual_capsule_crossed_gate']
    assert row['arena_entry']['gate']['body_projection']['intersecting_rays'] == 0
    for ring in ('outer', 'inner'):
        witnesses = row['footings'][ring]['live_collision_witnesses']
        assert len(witnesses) == 6
        for witness in witnesses:
            exception = ring == 'outer' and abs(witness['angle_deg'] - 363.) < .001
            if not exception:
                assert witness['traces'][0]['hit_trim'] and witness['traces'][1]['hit_trim']
        assert sum(bool(w['hit_trim']) for w in witnesses) >= (5 if ring == 'outer' else 6)
    rail = row['footings']['outer']['rail_363_diagnostic']
    assert len(rail['offset_rays']) == 2 and all(ray['hit_trim'] for ray in rail['offset_rays'])
    assert all(abs(item['angle_deg'] - expected) < .001 for item, expected in zip(rail['offset_rays'], (362.8, 363.2)))
    assert all(abs(ray['hit_radius_cm'] - ray['expected_outer_radius_cm']) <= 5. and ray['radial_normal_dot'] >= .7
               for ray in rail['offset_rays'])
    sweep = rail['pawn_capsule_sweep']
    assert sweep['hit_trim'] and not sweep['initial_overlap']
    assert abs(sweep['hit_radius_cm'] - sweep['expected_outer_radius_cm']) <= 5. and sweep['radial_normal_dot'] >= .7
    return row, wrapper


def validate(project, road_path, dry_path, preflight_path, headless_path, rendered_path, review_path):
    project = Path(project).resolve()
    preflight_path = Path(preflight_path).resolve()
    assert preflight_path.name == PREFLIGHT_NAME
    assert digest(preflight_path) == PREFLIGHT_SHA and digest(road_path) == ROAD_SHA and digest(dry_path) == DRY_SHA
    road, dry, preflight = map(load, (road_path, dry_path, preflight_path))
    before = digest(project / 'Content/Scaleborn/World/Locations/LV_SoutheastCoast.umap')
    assert before == MAP_SHA == road['map_after_sha256'] == dry['map_sha256']
    assert road['operation'] == 'Apply' and road['qualified'] and road['passed'] and road['finished']
    assert preflight['operation'] == 'ArenaPreflight' and preflight['finished'] and preflight['passed']
    assert preflight['map_before_sha256'] == preflight['map_after_sha256'] == before
    assert preflight['dry_fit_sha256'] == digest(dry_path)
    assert preflight['protected']['actor_count'] == 1805 and preflight['no_save_candidate']
    assets = preflight['asset_sha256']
    assert len(assets) == 25
    for name, sha in assets.items():
        assert digest(package_file(project, name)) == sha, name
    scripts = {name: digest(project / 'Scripts' / name) for name in SCRIPTS}
    preflight_sha = digest(preflight_path)
    headless, head_wrapper = verify_preview(project, headless_path, False, before, preflight, preflight_sha, scripts, assets)
    assert not headless.get('rendered_views'), 'headless receipt must have no rendered views'
    rendered = load(rendered_path)
    if rendered.get('operation') == 'ArenaPreviewAggregate':
        from southeast_arena_capture_aggregate import validate_aggregate
        views = validate_aggregate(project, rendered_path, headless_path, before, preflight, preflight_sha, scripts, assets)
    else:
        rendered, rendered_wrapper = verify_preview(project, rendered_path, True, before, preflight, preflight_sha, scripts, assets)
        assert rendered_wrapper['ArenaSerialAssetCompilation'] == head_wrapper['ArenaSerialAssetCompilation']
        assert rendered_wrapper['RequestedLoaderSettings'] == head_wrapper['RequestedLoaderSettings']
        views = rendered['rendered_views']
    assert len(views) == 5 and {Path(v['image']).stem for v in views} == VIEWS
    images = {Path(v['image']).stem: digest(v['image']) for v in views}
    review = load(review_path)
    assert review['reviewed'] is True and isinstance(review['reviewed_by'], str) and review['reviewed_by'].strip()
    assert review['rendered_receipt_sha256'] == digest(rendered_path)
    assert review['image_sha256'] == images
    return {'map_sha256': before, 'preflight_sha256': preflight_sha,
            'headless_sha256': digest(headless_path), 'rendered_sha256': digest(rendered_path),
            'review_sha256': digest(review_path), 'preview_script_sha256': scripts}
