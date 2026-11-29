"""Import prepared player equipment and the farm prop into the Unreal project."""
import json
from pathlib import Path
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
saved = project / "Saved"
assets = unreal.EditorAssetLibrary
registry = unreal.AssetRegistryHelpers.get_asset_registry()

def import_mesh(source):
    name = source.stem
    folder = "/Game/Scaleborn/World/Farm" if name == "SM_DairyCow" else f"/Game/Scaleborn/Rider/Weapons/Loadouts/{name[3:]}"
    path = f"{folder}/{name}"
    mesh = unreal.load_asset(path) if assets.does_asset_exist(path) else None
    if not mesh:
        manager = unreal.InterchangeManager.get_interchange_manager_scripted()
        content = unreal.InterchangeManager.create_source_data(str(source))
        params = unreal.ImportAssetParameters()
        params.is_automated = True
        if not manager.import_asset(folder, content, params):
            raise RuntimeError(f"Could not import {source}")
        meshes = [entry.get_asset() for entry in registry.get_assets_by_path(folder, recursive=True)
                  if str(entry.asset_class_path.asset_name) == "StaticMesh"]
        if len(meshes) != 1:
            raise RuntimeError(f"Expected one mesh in {folder}, found {len(meshes)}")
        mesh = meshes[0]
        if mesh.get_path_name().split(".")[0] != path:
            if not assets.rename_asset(mesh.get_path_name(), path):
                raise RuntimeError(f"Could not save the mesh as {path}")
            mesh = unreal.load_asset(path)
        assets.save_directory(folder, only_if_is_dirty=False)
    box = mesh.get_bounding_box()
    slots = mesh.get_editor_property("static_materials")
    return {"path": path, "dimensions_cm": (box.max - box.min).to_tuple(),
            "bounds_min": box.min.to_tuple(), "bounds_max": box.max.to_tuple(),
            "materials": [str(slot.material_interface.get_name()) for slot in slots if slot.material_interface]}


report = {"meshes": {}, "errors": {}}
prepared = sorted((saved / "RiderLoadoutImport").glob("SM_*.glb"))
for file in prepared:
    try:
        report["meshes"][file.stem] = import_mesh(file)
    except Exception:
        report["errors"][file.stem] = traceback.format_exc()
        unreal.log_error(report["errors"][file.stem])
report["passed"] = bool(prepared) and len(report["meshes"]) == len(prepared) and not report["errors"]
(saved / "rider_loadout_import.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
