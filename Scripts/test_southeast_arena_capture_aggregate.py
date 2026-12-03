"""Negative tests for individually captured arena-view aggregation."""
import copy
import json
from pathlib import Path
import struct
import unittest
from unittest.mock import patch
import zlib
import binascii
import southeast_arena_apply_guard as guard
import southeast_arena_capture_aggregate as aggregate
from test_southeast_arena_apply_guard import GuardTest


def png(width=1280, height=720, seed=1):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', binascii.crc32(kind + data) & 0xffffffff)
    header = struct.pack('>IIBBBBB', width, height, 8, 6, 0, 0, 0)
    row = b'\x00' + bytes((seed, 10, 20, 255)) * width
    return b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', zlib.compress(row * height)) + chunk(b'IEND', b'')


class AggregateTests(GuardTest):
    def setUp(self):
        super().setUp()
        self.directory = self.root / 'Saved/PlanVerification'
        self.directory.mkdir(parents=True, exist_ok=True)
        target = self.directory / guard.PREFLIGHT_NAME
        target.write_bytes(self.pre.read_bytes())
        self.pre = target
        pp = patch.object(guard, 'PREFLIGHT_SHA', guard.digest(target)); pp.start(); self.addCleanup(pp.stop)
        common = copy.deepcopy(self.row)
        common['preflight_sha256'] = guard.digest(target)
        common['moved_actor_poses'] = {'portal': {'target': [1,2,3]}}
        common['sand'] = dict(source_vertex_count=10937, source_triangle_count=21256, uv_channels=1,
                              active_material='sand', certified_source_drape={}, collision='NoCollision')
        geometry = dict(angular_range_deg=[280,620], sector_joins=16, closed_sections=341,
                        triangles=2724, top_cm=1217, minimum_side_terrain_embed_cm=7.,
                        largest_foundation_height_cm=180., uv_source={}, collision='BlockAll', material='stone')
        for name in ('outer','inner'): common['footings'][name].update(geometry)
        common['trial_sites'] = {'trial': {'owner5_reference':True, 'marker_minus_ground_cm':0.}}
        self.headless = self.directory / 'ScalebornHarborArenaRoad-ArenaPreview-headless.json'
        self.headless.write_text(json.dumps(common))
        self.make_wrapper(self.headless, False, None)
        self.reports=[]
        for index,name in enumerate(sorted(guard.VIEWS)):
            report=self.directory / f'ScalebornHarborArenaRoad-ArenaPreview-{index:08}.json'
            frame_dir=report.with_name(report.stem + '-frames'); frame_dir.mkdir()
            image=frame_dir/(name+'.png'); image.write_bytes(png(seed=index+1))
            row=copy.deepcopy(common)
            row['requested_rendered_view']=name
            row['rendered_views']=[{'image':str(image),'reference_floor':{'expected_floor':True,'initial_overlap':False},
                                    'rider_position_cm':[0,0,0],'camera_position_cm':[0,0,0],
                                    'camera_rotation_deg':[0,0,0]}]
            report.write_text(json.dumps(row)); self.make_wrapper(report,True,name,frame_dir)
            self.reports.append(report)
        self.aggregate_path=self.directory/'SoutheastArenaPreviewAggregate-test.json'

    def make_wrapper(self,path,render,name,frame_dir=None):
        obj={'Mode':'ArenaPreview','ExitCode':0,'Termination':None,'Render':render,'SaveSlotsAbsent':True,
             'ProtectedSavesUnchanged':True,'BeforeSha256':self.sha,'AfterSha256':self.sha,
             'Report':str(path),'ReportSha256':guard.digest(path),'ArenaCaptureView':name,
             'CompactArenaPreview':False,'CaptureDirectory':str(frame_dir) if frame_dir else None,
             'BinaryInputsUnchanged':True,'EditorExecutable':str(self.editor),
             'EditorExecutableSha256':guard.digest(self.editor),'GameModule':str(self.module),
             'GameModuleSha256':guard.digest(self.module), 'ArenaSerialAssetCompilation':False,
             'RequestedLoaderSettings':None}
        path.with_name(path.stem+'-receipt.json').write_text(json.dumps(obj))

    def build(self): return aggregate.build_data(self.root,self.headless,self.reports)
    def validated(self):
        data=self.build(); self.aggregate_path.write_text(json.dumps(data))
        return aggregate.validate_aggregate(self.root,self.aggregate_path,self.headless,self.sha,guard.load(self.pre),
               guard.digest(self.pre),self.scripts,self.assets)

    def test_five_valid_views(self): self.assertEqual(len(self.validated()),5)
    def test_missing_or_duplicate_view_rejected(self):
        self.reports[-1]=self.reports[0]
        with self.assertRaises(AssertionError): self.build()
    def test_mutated_report_rejected(self):
        self.reports[0].write_text(self.reports[0].read_text()+' ')
        with self.assertRaises(AssertionError): self.build()
    def test_image_changed_after_aggregation_rejected(self):
        data=self.build(); self.aggregate_path.write_text(json.dumps(data))
        next(Path(entry['image']) for entry in data['entries'].values()).write_bytes(png(seed=9))
        with self.assertRaises(AssertionError):
            aggregate.validate_aggregate(self.root,self.aggregate_path,self.headless,self.sha,guard.load(self.pre),
                                         guard.digest(self.pre),self.scripts,self.assets)
    def test_mismatched_candidate_rejected(self):
        p=self.reports[0]; obj=json.loads(p.read_text()); obj['moved_actor_poses']={}; p.write_text(json.dumps(obj))
        name=obj['requested_rendered_view']; self.make_wrapper(p,True,name,p.with_name(p.stem+'-frames'))
        with self.assertRaises(AssertionError): self.build()
    def test_low_resolution_rejected(self):
        p=self.reports[0]; obj=json.loads(p.read_text()); Path(obj['rendered_views'][0]['image']).write_bytes(png(960,540))
        with self.assertRaises(AssertionError): self.build()
    def test_corrupt_png_rejected(self):
        p=self.reports[0]; obj=json.loads(p.read_text()); image=Path(obj['rendered_views'][0]['image'])
        corrupted=bytearray(image.read_bytes()); corrupted[-5] ^= 1; image.write_bytes(corrupted)
        with self.assertRaises(AssertionError): self.build()
    def test_changed_editor_binary_rejected(self):
        self.editor.write_bytes(b'changed editor')
        with self.assertRaises(AssertionError): self.build()
    def test_failed_wrapper_rejected(self):
        p=self.reports[0]; host=p.with_name(p.stem+'-receipt.json'); data=json.loads(host.read_text())
        data['Termination']='memory guard'; host.write_text(json.dumps(data))
        with self.assertRaises(AssertionError): self.build()
    def test_mixed_compilation_settings_rejected(self):
        p=self.reports[0]; host=p.with_name(p.stem+'-receipt.json'); data=json.loads(host.read_text())
        data['ArenaSerialAssetCompilation']=True
        data['RequestedLoaderSettings']={'StaticMeshCompilationMaxConcurrency':1,
            'TextureCompilationMaxConcurrency':1,'StaticMeshPlayInEditorMode':0}
        row=json.loads(p.read_text()); row['effective_loader_settings']=data['RequestedLoaderSettings']
        p.write_text(json.dumps(row)); data['ReportSha256']=guard.digest(p)
        host.write_text(json.dumps(data))
        with self.assertRaises(AssertionError): self.build()


if __name__=='__main__': unittest.main()
