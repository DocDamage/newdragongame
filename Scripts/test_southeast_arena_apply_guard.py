"""Offline negative tests for the arena installation receipt gate."""
import copy
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import southeast_arena_apply_guard as guard


class GuardTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.map = self.write('Content/Scaleborn/World/Locations/LV_SoutheastCoast.umap', b'map')
        self.editor = self.write('Editor/UnrealEditor.exe', b'editor')
        self.module = self.write('Binaries/Win64/UnrealEditor-Scaleborn.dll', b'module')
        self.sha = guard.digest(self.map)
        self.assets = {}
        for i in range(25):
            name = f'/Game/Test/A{i}.A{i}'
            self.assets[name] = guard.digest(self.write(f'Content/Test/A{i}.uasset', str(i).encode()))
        for name in guard.SCRIPTS:
            self.write('Scripts/' + name, name.encode())
        self.scripts = {name: guard.digest(self.root / 'Scripts' / name) for name in guard.SCRIPTS}
        self.road = self.json('road.json', dict(operation='Apply', qualified=True, passed=True, finished=True, map_after_sha256=self.sha))
        self.dry = self.json('dry.json', dict(map_sha256=self.sha))
        self.pre = self.json(guard.PREFLIGHT_NAME, dict(operation='ArenaPreflight', finished=True, passed=True,
            map_before_sha256=self.sha, map_after_sha256=self.sha, dry_fit_sha256=guard.digest(self.dry),
            protected=dict(actor_count=1805, actor_sha256='protected'), no_save_candidate={'roles': {}},
            asset_sha256=self.assets, terrain_sha256={'terrain':'hash'}))
        self.row = dict(operation='ArenaPreview', passed=True, finished=True, map_before_sha256=self.sha,
            map_after_sha256=self.sha, preflight_sha256=guard.digest(self.pre), preview_script_sha256=self.scripts,
            source_asset_sha256=self.assets, source_terrain_sha256={'terrain':'hash'},
            editor_protection=dict(actor_count=1805, actor_sha256='protected'), protected_live_before={}, protected_live_after={},
            grounded_replay_passed=True, reached_arena_approach=True,
            arena_entry=dict(reached=True, actual_capsule_crossed_gate=True, gate=dict(body_projection=dict(intersecting_rays=0))),
            footings={r:dict(live_collision_witnesses=[dict(angle_deg=a, hit_trim=True,
                traces=[dict(hit_trim=True), dict(hit_trim=True)]) for a in (363., 371., 379., 387., 395., 403.)])
                for r in ('inner','outer')})
        self.row['footings']['outer']['rail_363_diagnostic'] = dict(
            offset_rays=[dict(hit_trim=True, angle_deg=a, hit_radius_cm=1900., expected_outer_radius_cm=1900.,
                              radial_normal_dot=1.) for a in (362.8, 363.2)],
            pawn_capsule_sweep=dict(hit_trim=True, initial_overlap=False, hit_radius_cm=1900.,
                                    expected_outer_radius_cm=1900., radial_normal_dot=1.))
        self.headless = self.json('headless.json', self.row)
        rendered = copy.deepcopy(self.row)
        rendered['rendered_views'] = [dict(image=str(self.write(f'views/{name}.png', name.encode()))) for name in sorted(guard.VIEWS)]
        self.rendered = self.json('rendered.json', rendered)
        for path, rendered_flag in ((self.headless, False), (self.rendered, True)):
            self.json(path.stem + '-receipt.json', dict(Mode='ArenaPreview', ExitCode=0, Termination=None,
                Render=rendered_flag, SaveSlotsAbsent=True, ProtectedSavesUnchanged=True,
                BeforeSha256=self.sha, AfterSha256=self.sha, Report=str(path), ReportSha256=guard.digest(path),
                BinaryInputsUnchanged=True, EditorExecutable=str(self.editor), EditorExecutableSha256=guard.digest(self.editor),
                GameModule=str(self.module), GameModuleSha256=guard.digest(self.module),
                ArenaSerialAssetCompilation=False, RequestedLoaderSettings=None))
        self.review_data = dict(reviewed=True, reviewed_by='reviewer', rendered_receipt_sha256=guard.digest(self.rendered),
            image_sha256={Path(v['image']).stem:guard.digest(v['image']) for v in rendered['rendered_views']})
        self.review = self.json('review.json', self.review_data)
        self.patch = patch.object(guard, 'MAP_SHA', self.sha)
        self.patch.start()
        self.addCleanup(self.patch.stop)
        for key, value in (('PREFLIGHT_SHA', guard.digest(self.pre)), ('ROAD_SHA', guard.digest(self.road)),
                           ('DRY_SHA', guard.digest(self.dry))):
            p = patch.object(guard, key, value)
            p.start()
            self.addCleanup(p.stop)

    def write(self, name, data):
        p = self.root / name
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(data)
        return p

    def json(self, name, data):
        return self.write(name, json.dumps(data).encode())

    def run_gate(self):
        return guard.validate(self.root, self.road, self.dry, self.pre, self.headless, self.rendered, self.review)

    def test_good_and_wrong_receipt(self):
        self.run_gate()
        broken = dict(self.row, passed=False)
        self.headless.write_text(json.dumps(broken))
        with self.assertRaises(AssertionError): self.run_gate()

    def test_wrong_preflight(self):
        altered = dict(self.row, preflight_sha256='WRONG')
        self.headless.write_text(json.dumps(altered))
        with self.assertRaises(AssertionError): self.run_gate()

    def test_changed_asset(self):
        (self.root / 'Content/Test/A3.uasset').write_bytes(b'altered')
        with self.assertRaises(AssertionError): self.run_gate()

    def test_unreviewed_and_altered_screenshot(self):
        bad = dict(self.review_data, reviewed=False)
        self.review.write_text(json.dumps(bad))
        with self.assertRaises(AssertionError): self.run_gate()
        self.review.write_text(json.dumps(self.review_data))
        (self.root / 'views/arena_portal.png').write_bytes(b'changed')
        with self.assertRaises(AssertionError): self.run_gate()

    def test_changed_preview_code(self):
        (self.root / 'Scripts/southeast_arena_authoring.py').write_bytes(b'changed')
        with self.assertRaises(AssertionError): self.run_gate()

    def test_matching_serial_settings_accepted_and_effective_mismatch_rejected(self):
        settings = {'StaticMeshCompilationMaxConcurrency': 1, 'TextureCompilationMaxConcurrency': 1,
                    'StaticMeshPlayInEditorMode': 0}
        for path in (self.headless, self.rendered):
            row = json.loads(path.read_text()); row['effective_loader_settings'] = settings
            path.write_text(json.dumps(row))
            wrapper_path = path.with_name(path.stem + '-receipt.json')
            wrapper = json.loads(wrapper_path.read_text())
            wrapper.update(ArenaSerialAssetCompilation=True, RequestedLoaderSettings=settings,
                           ReportSha256=guard.digest(path))
            wrapper_path.write_text(json.dumps(wrapper))
        self.review_data['rendered_receipt_sha256'] = guard.digest(self.rendered)
        self.review.write_text(json.dumps(self.review_data))
        self.run_gate()
        row = json.loads(self.headless.read_text()); row['effective_loader_settings']['StaticMeshPlayInEditorMode'] = 1
        self.headless.write_text(json.dumps(row))
        wrapper_path = self.headless.with_name(self.headless.stem + '-receipt.json')
        wrapper = json.loads(wrapper_path.read_text()); wrapper['ReportSha256'] = guard.digest(self.headless)
        wrapper_path.write_text(json.dumps(wrapper))
        with self.assertRaises(AssertionError): self.run_gate()


if __name__ == '__main__': unittest.main()
