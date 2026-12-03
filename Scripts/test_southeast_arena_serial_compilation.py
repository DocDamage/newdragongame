"""Offline checks for the arena-only serial asset compilation option."""
import ast
from pathlib import Path
import unittest


class SerialCompilationTests(unittest.TestCase):
    def test_option_is_scoped_and_preserves_resource_floors(self):
        ps = (Path(__file__).parent / 'verify_southeast_harbor_road.ps1').read_text(encoding='utf-8-sig')
        self.assertIn("$ArenaSerialAssetCompilation -and $Mode -ne 'ArenaPreview'", ps)
        self.assertIn('-asyncstaticmeshcompilationmaxconcurrency=1', ps)
        self.assertIn('-asynctexturecompilationmaxconcurrency=1', ps)
        self.assertIn('Editor.AsyncStaticMeshPlayInEditorMode 0', ps)
        self.assertIn('$ready.PhysicalGiB -lt 24 -or $ready.CommitGiB -lt 28', ps)
        self.assertIn('[double]$ArenaRenderCommitFloorGiB = 15', ps)
        self.assertIn("$PSBoundParameters.ContainsKey('ArenaRenderCommitFloorGiB') -and (!$Render -or $Mode -ne 'ArenaPreview')", ps)
        self.assertIn('$runtimePhysicalFloorGiB = 11', ps)
        self.assertIn('$headroom.PhysicalGiB -lt $runtimePhysicalFloorGiB', ps)
        self.assertIn('$headroom.CommitGiB -lt $runtimeCommitFloorGiB', ps)
        self.assertIn('RuntimeCommitFloorGiB = $runtimeCommitFloorGiB', ps)
        self.assertIn('ProcessPrivateBytes = $processPrivate', ps)
        self.assertIn('ProcessWorkingSetBytes = $processWorkingSet', ps)
        self.assertIn('ElapsedSeconds = $clock.Elapsed.TotalSeconds', ps)
        self.assertIn("@('-d3d12', '-ResX=1280', '-ResY=720')", ps)

    def test_aggregation_and_guard_compare_requested_settings(self):
        root = Path(__file__).parent
        guard = (root/'southeast_arena_apply_guard.py').read_text(encoding='utf-8-sig')
        aggregate = (root/'southeast_arena_capture_aggregate.py').read_text(encoding='utf-8-sig')
        ast.parse(guard); ast.parse(aggregate)
        self.assertIn("rendered_wrapper['RequestedLoaderSettings'] == head_wrapper['RequestedLoaderSettings']", guard)
        self.assertIn("'ArenaSerialAssetCompilation', 'RequestedLoaderSettings'", aggregate)


if __name__ == '__main__': unittest.main()
