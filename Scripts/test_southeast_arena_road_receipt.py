"""Offline provenance rejection tests for post-arena road audit receipts."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import southeast_arena_apply_guard as guard
import southeast_arena_road_receipt as road


class ReceiptTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.directory = self.root / 'Saved/PlanVerification'
        self.map = self.write('Content/Scaleborn/World/Locations/LV_SoutheastCoast.umap', b'new map')
        self.asset = self.write('Content/Test/Source.uasset', b'source')
        self.write('Saved/ReferenceCoast/MedievalKingdom.json', b'terrain')
        self.write('Content/Scaleborn/World/ReferenceCoast/SM_MedievalKingdom.uasset', b'mesh')
        self.write('Content/Scaleborn/World/ReferenceCoast/Shoreline.bin', b'shore')
        self.audit = self.write('Scripts/audit_southeast_arena_post_apply.py', b'audit script')
        self.baseline = self.json('Saved/PlanVerification/ScalebornHarborArenaRoad-Apply-8a80a968.json', {'fit': {'poses': 'original'}})
        terrain = {'terrain_source': guard.digest(self.root / 'Saved/ReferenceCoast/MedievalKingdom.json'),
                   'live_collision_mesh': guard.digest(self.root / 'Content/Scaleborn/World/ReferenceCoast/SM_MedievalKingdom.uasset'),
                   'shoreline_owner_grid': guard.digest(self.root / 'Content/Scaleborn/World/ReferenceCoast/Shoreline.bin')}
        accepted = {'protected': {'actor_count': 1805, 'actor_sha256': 'protected'}, 'trial_references': {'trial':'native'},
                    'asset_sha256': {'/Game/Test/Source.Source': guard.digest(self.asset)}, 'terrain_sha256': terrain}
        self.preflight = self.json('Saved/PlanVerification/' + guard.PREFLIGHT_NAME, accepted)
        self.dry = self.json('Saved/PlanVerification/SoutheastArenaAssemblyDryFit.json', {'fit': True})
        backup = self.write('Saved/PlanVerification/AssemblyOriginals/original.umap', b'original map')
        self.baseline_sha = guard.digest(backup)
        for key, value in [('MAP_SHA', self.baseline_sha), ('ROAD_SHA', guard.digest(self.baseline)),
                           ('PREFLIGHT_SHA', guard.digest(self.preflight)), ('DRY_SHA', guard.digest(self.dry))]:
            p = patch.object(guard, key, value); p.start(); self.addCleanup(p.stop)
        generated = {}
        for name in ('Sand', 'OuterFooting', 'InnerFooting'):
            file = self.write(f'Content/Scaleborn/World/Locations/SoutheastArenaFit/SM_ArenaFit_{name}.uasset', name.encode())
            generated[name] = {'path': str(file), 'sha256': guard.digest(file)}
        self.transaction = self.json('Saved/PlanVerification/SoutheastArenaApply-test.json',
             {'state':'saved_needs_installed_verification', 'map_after_sha256':guard.digest(self.map),
              'guard_evidence':{'map_sha256':self.baseline_sha, 'preflight_sha256':guard.PREFLIGHT_SHA},
              'backup':{'map':{'backup':str(backup),'sha256':self.baseline_sha}}, 'generated':generated})
        data = {'operation':'ArenaRoadPreservation','passed':True,'finished':True,'qualified':True,
                'map_before_sha256':guard.digest(self.map),'map_after_sha256':guard.digest(self.map),
                'baseline_map_sha256':self.baseline_sha,'fit':{'poses':'original'},
                'protected':accepted['protected'],'scoped_actor_count':55,'trial_references':accepted['trial_references'],
                'source_asset_sha256':accepted['asset_sha256'],'source_terrain_sha256':terrain,
                'retained_road_poses':[{}] * 9, 'generated_assets':{k:{'sha256':v['sha256']} for k,v in generated.items()},
                'transaction_path':str(self.transaction),'transaction_sha256':guard.digest(self.transaction),
                'audit_script_sha256':guard.digest(self.audit)}
        for key,path in [('baseline_road',self.baseline),('preflight',self.preflight),('dry',self.dry)]:
            data[key+'_path']=str(path); data[key+'_sha256']=guard.digest(path)
        self.receipt = self.json('Saved/PlanVerification/SoutheastArenaPostApplyAudit-test.json', data)
        self.host = self.json('Saved/PlanVerification/SoutheastArenaPostApplyAudit-test-receipt.json',
             {'Mode':'ArenaPostApplyAudit','Passed':True,'ExitCode':0,'Termination':None,'SavesUnchanged':True,
              'InputsUnchanged':True,'Report':str(self.receipt),'ReportSha256':guard.digest(self.receipt),
              'MapBeforeSha256':guard.digest(self.map),'MapAfterSha256':guard.digest(self.map)})

    def write(self, name, content):
        path=self.root/name; path.parent.mkdir(parents=True,exist_ok=True); path.write_bytes(content); return path
    def json(self, name, data): return self.write(name,json.dumps(data).encode())
    def check(self): return road.validate(self.root,self.receipt)
    def test_valid_receipt(self): self.check()
    def test_rejects_old_map(self):
        self.map.write_bytes(b'changed')
        with self.assertRaises(AssertionError): self.check()
    def test_rejects_modified_receipt(self):
        self.receipt.write_text('{}')
        with self.assertRaises(AssertionError): self.check()
    def test_rejects_changed_transaction_or_asset(self):
        self.transaction.write_text('{}')
        with self.assertRaises(AssertionError): self.check()
    def test_rejects_changed_source(self):
        self.asset.write_bytes(b'changed')
        with self.assertRaises(AssertionError): self.check()
    def test_rejects_changed_generated_asset(self):
        (self.root/'Content/Scaleborn/World/Locations/SoutheastArenaFit/SM_ArenaFit_Sand.uasset').write_bytes(b'changed')
        with self.assertRaises(AssertionError): self.check()


if __name__ == '__main__': unittest.main()
