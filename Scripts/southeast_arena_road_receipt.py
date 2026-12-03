"""Offline provenance checks for a read-only post-arena road audit receipt."""
import json
from pathlib import Path
import southeast_arena_apply_guard as guard


def validate(project, receipt_path):
    project, receipt_path = Path(project).resolve(), Path(receipt_path).resolve()
    directory = (project / 'Saved/PlanVerification').resolve()
    assert receipt_path.parent == directory and receipt_path.name.startswith('SoutheastArenaPostApplyAudit-')
    assert receipt_path.suffix == '.json' and not receipt_path.stem.endswith('-receipt')
    receipt = guard.load(receipt_path)
    wrapper = guard.load(receipt_path.with_name(receipt_path.stem + '-receipt.json'))
    assert wrapper['Mode'] == 'ArenaPostApplyAudit' and wrapper['Passed'] and wrapper['ExitCode'] == 0
    assert not wrapper['Termination'] and wrapper['SavesUnchanged'] and wrapper['InputsUnchanged']
    assert Path(wrapper['Report']).resolve() == receipt_path and wrapper['ReportSha256'] == guard.digest(receipt_path)
    assert receipt['operation'] == 'ArenaRoadPreservation' and receipt['passed'] and receipt['finished'] and receipt['qualified']
    map_sha = guard.digest(project / 'Content/Scaleborn/World/Locations/LV_SoutheastCoast.umap')
    assert map_sha != guard.MAP_SHA
    assert receipt['map_before_sha256'] == receipt['map_after_sha256'] == map_sha
    assert wrapper['MapBeforeSha256'] == wrapper['MapAfterSha256'] == map_sha
    assert receipt['baseline_map_sha256'] == guard.MAP_SHA
    baseline = directory / 'ScalebornHarborArenaRoad-Apply-8a80a968.json'
    preflight = directory / guard.PREFLIGHT_NAME
    dry = directory / 'SoutheastArenaAssemblyDryFit.json'
    for key, path, sha in (('baseline_road', baseline, guard.ROAD_SHA),
                           ('preflight', preflight, guard.PREFLIGHT_SHA), ('dry', dry, guard.DRY_SHA)):
        assert Path(receipt[key + '_path']).resolve() == path
        assert receipt[key + '_sha256'] == guard.digest(path) == sha
    original, accepted = guard.load(baseline), guard.load(preflight)
    assert receipt['fit'] == original['fit']
    assert receipt['protected']['actor_count'] == accepted['protected']['actor_count'] == 1805
    assert receipt['protected']['actor_sha256'] == accepted['protected']['actor_sha256']
    assert receipt['scoped_actor_count'] == 55 and receipt['trial_references'] == accepted['trial_references']
    assert receipt['source_asset_sha256'] == accepted['asset_sha256']
    assert receipt['source_terrain_sha256'] == accepted['terrain_sha256']
    assert len(receipt['retained_road_poses']) == 9
    transaction_path = Path(receipt['transaction_path']).resolve()
    assert transaction_path.parent == directory and transaction_path.name.startswith('SoutheastArenaApply-')
    assert transaction_path.suffix == '.json' and guard.digest(transaction_path) == receipt['transaction_sha256']
    transaction = guard.load(transaction_path)
    assert transaction['state'] == 'saved_needs_installed_verification' and transaction['map_after_sha256'] == map_sha
    assert transaction['guard_evidence']['map_sha256'] == guard.MAP_SHA
    assert transaction['guard_evidence']['preflight_sha256'] == guard.PREFLIGHT_SHA
    backup = Path(transaction['backup']['map']['backup']).resolve()
    assert backup.parent == (directory / 'AssemblyOriginals').resolve()
    assert transaction['backup']['map']['sha256'] == guard.digest(backup) == guard.MAP_SHA
    audit_script = project / 'Scripts/audit_southeast_arena_post_apply.py'
    assert guard.digest(audit_script) == receipt['audit_script_sha256']
    for name in ('Sand', 'OuterFooting', 'InnerFooting'):
        detail = transaction['generated'][name]
        path = (project / f'Content/Scaleborn/World/Locations/SoutheastArenaFit/SM_ArenaFit_{name}.uasset').resolve()
        assert Path(detail['path']).resolve() == path
        assert guard.digest(path) == detail['sha256'] == receipt['generated_assets'][name]['sha256']
    for asset, sha in accepted['asset_sha256'].items():
        assert guard.digest(guard.package_file(project, asset)) == sha
    terrain = accepted['terrain_sha256']
    assert guard.digest(project / 'Saved/ReferenceCoast/MedievalKingdom.json') == terrain['terrain_source']
    assert guard.digest(project / 'Content/Scaleborn/World/ReferenceCoast/SM_MedievalKingdom.uasset') == terrain['live_collision_mesh']
    assert guard.digest(project / 'Content/Scaleborn/World/ReferenceCoast/Shoreline.bin') == terrain['shoreline_owner_grid']
    return receipt
