"""Keep the affected glTF instances renderable on Nanite meshes in cooked Win64."""

import json
import os
from pathlib import Path
from shutil import copy2

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
VERIFICATION = PROJECT / "Saved/PlanVerification"
SHARED = "/Game/Scaleborn/Materials/ImportedOpaque"
WEAPONS = "/Game/Scaleborn/Rider/Weapons"
LOADOUTS = WEAPONS + "/Loadouts"
COW = "/Game/Scaleborn/World/Farm/SM_DairyCow/Materials"
MATERIALS = [
    f"{LOADOUTS}/BallistaBase/SM_BallistaBase/Materials/BallistaWoodAndIron",
    f"{LOADOUTS}/BallistaLauncher/SM_BallistaLauncher/Materials/BallistaWoodAndIron",
    f"{WEAPONS}/New/SharkhookSpear/SM_SharkhookSpear/Materials/Historic_Medieval_Weapon_Spear_Wood_05_xiwlbcm_Mid",
    f"{LOADOUTS}/CurvedDagger/SM_CurvedDagger/Materials/Blade",
    f"{LOADOUTS}/CurvedDagger/SM_CurvedDagger/Materials/Handle_001",
    f"{LOADOUTS}/HandCannon/SM_HandCannon/Materials/Material",
    *(f"{COW}/{slot}" for slot in ("Coat", "CreamCoat", "Muzzle", "Hoof", "Udder")),
]
ASSETS = unreal.EditorAssetLibrary
EDIT = unreal.MaterialEditingLibrary
SOURCE_TAG = "Scaleborn.SourceMaterial"


def parent_chain(material):
    parents = []
    while isinstance(material, unreal.MaterialInstance):
        material = material.get_editor_property("parent")
        assert material, "Missing material parent"
        parents.append(material)
    assert isinstance(material, unreal.Material)
    return parents


def working_parent(source, repaired):
    # Keep the plugin defaults and each intermediary instance's material parameters.
    path = f"{SHARED}/{source.get_name()}"
    if path in repaired:
        assert repaired[path][0] == source, path
        return repaired[path][1]
    parent = working_parent(source.get_editor_property("parent"), repaired) if isinstance(source, unreal.MaterialInstance) else None
    if ASSETS.does_asset_exist(path):
        result = ASSETS.load_asset(path)
        assert result and ASSETS.get_metadata_tag(result, SOURCE_TAG) == source.get_path_name(), path
    else:
        result = ASSETS.duplicate_asset(source.get_path_name(), path)
        assert result, path
        ASSETS.set_metadata_tag(result, SOURCE_TAG, source.get_path_name())
        if parent:
            EDIT.set_material_instance_parent(result, parent)
            EDIT.update_material_instance(result)
        else:
            EDIT.set_material_usage(result, unreal.MaterialUsage.MATUSAGE_NANITE)
            assert not list(EDIT.recompile_material(result)), path
        assert ASSETS.save_loaded_asset(result, False), path
    if parent:
        assert result.get_editor_property("parent") == parent, path
    else:
        assert result.get_editor_property("used_with_nanite"), path
    repaired[path] = (source, result)
    return result


def run():
    apply = os.getenv("SCALEBORN_FIX_PACKAGED_OPAQUE") == "1"
    pending = []
    evidence = []
    for path in MATERIALS:
        material = ASSETS.load_asset(path)
        assert isinstance(material, unreal.MaterialInstanceConstant), path
        parents = parent_chain(material)
        master = parents[-1]
        assert master.get_editor_property("material_domain") == unreal.MaterialDomain.MD_SURFACE, path
        assert master.get_editor_property("blend_mode") == unreal.BlendMode.BLEND_OPAQUE, path
        chain = [parent.get_path_name() for parent in parents]
        original = chain[0].startswith("/InterchangeAssets/gltf/")
        resolved = chain[0].startswith(SHARED + "/")
        row = {"material": path, "original_parents": chain,
               "nanite_master": master.get_editor_property("used_with_nanite")}
        evidence.append(row)
        assert original or (resolved and row["nanite_master"]), chain
        if original:
            assert all(package.startswith("/InterchangeAssets/gltf/") for package in chain), chain
            pending.append((material, parents[0], row))

    VERIFICATION.mkdir(parents=True, exist_ok=True)
    report = VERIFICATION / "packaged_opaque_materials.json"
    report.write_text(json.dumps(evidence, indent=2), encoding="utf-8")
    if not apply:
        return

    for material, _, row in pending:
        local = Path(row["material"].removeprefix("/Game/") + ".uasset")
        backup = VERIFICATION / "PackagedMaterialOriginals" / local
        backup.parent.mkdir(parents=True, exist_ok=True)
        if not backup.exists():
            copy2(PROJECT / "Content" / local, backup)

    repaired = {}
    for material, vendor_parent, row in pending:
        parent = working_parent(vendor_parent, repaired)
        EDIT.set_material_instance_parent(material, parent)
        EDIT.update_material_instance(material)
        assert ASSETS.save_loaded_asset(material, False), material.get_path_name()
        row["patched_parent"] = parent.get_path_name()
        row["nanite_master_after"] = parent_chain(material)[-1].get_editor_property("used_with_nanite")
        assert row["nanite_master_after"], material.get_path_name()
        report.write_text(json.dumps(evidence, indent=2), encoding="utf-8")


run()
unreal.SystemLibrary.quit_editor()
