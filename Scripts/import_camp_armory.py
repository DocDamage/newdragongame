"""Import the supplied single-mesh GLBs for the faction camp treasure racks in UE 5.9."""
from pathlib import Path
import json
import re
import shutil
import hashlib
import zipfile

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
stage = project / "Saved/CampArmoryImport"
stage.mkdir(parents=True, exist_ok=True)
root = project.parent
archives = [root / "Nightfall_Armory_3D_Swords_v1.0.zip",
            root / "new animations/new armor/Fantasy_Weapons_Armor_Vol2_91_GLB_Part2.zip",
            root / "new animations/new armor/RPG_Armor_Helms_Outfits_18_GLB.zip"]
assets = unreal.EditorAssetLibrary
registry = unreal.AssetRegistryHelpers.get_asset_registry()
manager = unreal.InterchangeManager.get_interchange_manager_scripted()
local_masters = {}
def prepare_material(interface, prefix="/Game/Scaleborn/World/CampArmory/"):
    if not interface:
        return
    master = interface.get_base_material()
    if not master:
        return
    # Give the imported gear its own shader permutations without editing engine or vendor content.
    if not master.get_path_name().startswith(prefix):
        if not isinstance(interface, unreal.MaterialInstanceConstant) or not interface.get_path_name().startswith(prefix):
            return
        original = interface.get_editor_property("parent")
        original_path = original.get_path_name()
        key = prefix + original_path
        path = prefix+"Materials/M_"+original.get_name()+"_"+hashlib.sha1(original_path.encode()).hexdigest()[:8]
        if key not in local_masters:
            local_masters[key] = unreal.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(original_path,path)
        local = local_masters[key]
        if isinstance(local, unreal.MaterialInstanceConstant):
            prepare_material(local, prefix)
        unreal.MaterialEditingLibrary.set_material_instance_parent(interface,local)
        assert assets.save_loaded_asset(interface, False), interface.get_path_name()
        master = interface.get_base_material()
    if not master.get_path_name().startswith(prefix):
        return
    for flag in (unreal.MaterialUsage.MATUSAGE_NANITE,unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH):
        unreal.MaterialEditingLibrary.set_material_usage(master,flag)
    assets.save_loaded_asset(master)

imported = []
for archive in archives:
    with zipfile.ZipFile(archive) as source:
        for entry in source.infolist():
            name = Path(entry.filename)
            if name.suffix.lower() != ".glb":
                continue
            ident = re.sub(r"^\d+_", "", name.stem)
            folder = f"/Game/Scaleborn/World/CampArmory/{ident}"
            model = f"{folder}/SM_{ident}"
            if not assets.does_asset_exist(model):
                local = stage / f"{ident}.glb"
                with source.open(entry) as src, local.open("wb") as dst:
                    shutil.copyfileobj(src, dst)
                options = unreal.ImportAssetParameters()
                options.is_automated = True
                if not manager.import_asset(folder, manager.create_source_data(str(local)), options):
                    raise RuntimeError(f"Import failed for {name}")
                registry.scan_paths_synchronous([folder])
                meshes = [str(a.package_name) for a in registry.get_assets_by_path(folder, recursive=True)
                          if str(a.asset_class_path.asset_name) == "StaticMesh"]
                if len(meshes) != 1 or (meshes[0] != model and not assets.rename_asset(meshes[0], model)):
                    raise RuntimeError(f"Could not resolve {model}: {meshes}")
                if not assets.save_directory(folder):
                    raise RuntimeError(f"Could not save {folder}")
                local.unlink()
            mesh = unreal.load_asset(model)
            for slot in mesh.get_editor_property('static_materials'):
                prepare_material(slot.material_interface)
            imported.append(ident)
            unreal.log(f"Camp armory {len(imported)}: {ident}")
            unreal.SystemLibrary.collect_garbage()
(stage / "imported.json").write_text(json.dumps(imported, indent=2))

architecture = "/Game/Scaleborn/World/ArchiveArchitecture/"
for item in registry.get_assets_by_path(architecture.rstrip("/"), recursive=True):
    if str(item.asset_class_path.asset_name) != "StaticMesh":
        continue
    mesh = item.get_asset()
    for slot in mesh.get_editor_property("static_materials"):
        prepare_material(slot.material_interface, architecture)
    unreal.log("Prepared architectural materials for "+mesh.get_name())
    unreal.SystemLibrary.collect_garbage()
