"""Load and compile every asset in /Game/DynamicDesertSlide and report what fails in 5.9 (editor commandlet).
Writes Saved/desert_slide_audit.json."""
import json
from pathlib import Path
import traceback

import unreal

ROOT = "/Game/DynamicDesertSlide"
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
registry = unreal.AssetRegistryHelpers.get_asset_registry()
report = {"assets": {}, "external_refs": {}}
try:
    registry.scan_paths_synchronous([ROOT], True)
    for data in registry.get_assets_by_path(ROOT, True):
        path = str(data.package_name)
        entry = {"class": str(data.asset_class_path.asset_name)}
        asset = unreal.load_asset(path)
        entry["loaded"] = asset is not None
        if isinstance(asset, unreal.Blueprint):
            unreal.BlueprintEditorLibrary.compile_blueprint(asset)
            entry["status"] = str(asset.get_editor_property("status")) if hasattr(asset, "status") else "?"
        deps = registry.get_dependencies(data.package_name, unreal.AssetRegistryDependencyOptions(True, True, True, True, True)) or []
        outside = sorted(str(d) for d in deps if not str(d).startswith(ROOT) and not str(d).startswith("/Script"))
        if outside:
            report["external_refs"][path] = outside
        report["assets"][path] = entry
except Exception:
    report["error"] = traceback.format_exc()
(project / "Saved" / "desert_slide_audit.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
unreal.log("DESERT_SLIDE_AUDIT done")
