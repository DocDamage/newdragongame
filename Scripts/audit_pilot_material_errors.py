"""Inspect the Pirate Beach foliage error and Shattered Oath Nanite warning."""

import json
import os
from pathlib import Path

import unreal as u


PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
OUTPUT = PROJECT / "Saved/PlanVerification/pilot_material_errors.json"
FOLIAGE = "/Game/PIrateIsland/Materials"
WEAPON = "/Game/Scaleborn/Rider/Weapons/Loadouts/ShatteredShard1/SM_ShatteredShard1/Materials/ShatteredOath"
EDIT = u.MaterialEditingLibrary
ASSETS = u.EditorAssetLibrary


def value(item, field):
    prop = item.get_editor_property(field)
    if isinstance(prop, u.Object):
        return prop.get_path_name()
    if prop is None or isinstance(prop, (float, bool, str)):
        return prop
    return str(prop)


def inspect():
    function = ASSETS.load_asset(f"{FOLIAGE}/MaterialFunctions/MF_Leaves_01")
    collection = ASSETS.load_asset(f"{FOLIAGE}/MaterialParameterCollections/MPC_GlobalFoliage_01")
    weapon = ASSETS.load_asset(WEAPON)
    assert function and collection and weapon, "The reported material or its dependency is missing"
    expressions = EDIT.get_material_function_expressions(function)
    nodes = []
    for expression in expressions:
        if not isinstance(expression, u.MaterialExpressionCollectionParameter):
            continue
        consumers = [item for item in expressions
                     if item != expression and expression in EDIT.get_inputs_for_material_function_expression(function, item)]
        nodes.append({"name": expression.get_name(),
                      "collection": value(expression, "collection"),
                      "parameter": value(expression, "parameter_name"),
                      "consumers": [{"class": item.get_class().get_name(), "description": value(item, "desc")}
                                    for item in consumers]})
    collection_parameters = {}
    for field in ("scalar_parameters", "vector_parameters"):
        collection_parameters[field] = [value(item, "parameter_name")
                                        for item in collection.get_editor_property(field)]
    parents = []
    master = weapon
    while isinstance(master, u.MaterialInstance):
        master = master.get_editor_property("parent")
        parents.append(master)
    assert isinstance(master, u.Material), WEAPON
    report = {"foliage_nodes": nodes, "collection": collection.get_path_name(),
              "collection_parameters": collection_parameters,
              "weapon_parents": [parent.get_path_name() for parent in parents]}
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    if os.getenv("SCALEBORN_FIX_PILOT_MATERIALS") == "1":
        expected = "Snow Bias Leaves"
        pending = [node for node in expressions if isinstance(node, u.MaterialExpressionCollectionParameter)
                   and value(node, "parameter_name") == expected]
        node, = pending
        assert expected in collection_parameters["scalar_parameters"]
        if not node.get_editor_property("collection"):
            node.set_editor_property("collection", collection)
            EDIT.update_material_function(function)
        assert node.get_editor_property("collection") == collection
        foliage_master = ASSETS.load_asset(f"{FOLIAGE}/M_Foliage_01")
        report["foliage_compile_messages"] = list(EDIT.recompile_material(foliage_master))
        assert not report["foliage_compile_messages"], report["foliage_compile_messages"]
        assert ASSETS.save_loaded_asset(function, False)
        report["foliage_collection_restored"] = True
        OUTPUT.write_text(json.dumps(report, indent=2), encoding="utf-8")

        # Preserve the imported overrides at each layer. The dependency chain
        # for this weapon gets project assets derived from the plugin masters.
        folder = WEAPON.rsplit("/", 1)[0]
        project_master = folder + "/M_ScalebornWeaponNanite"
        immediate_parent = parents[0]
        imported_chain = master.get_path_name().startswith("/InterchangeAssets/")
        if imported_chain:
            master = ASSETS.load_asset(project_master) if ASSETS.does_asset_exist(project_master) else ASSETS.duplicate_asset(
                master.get_path_name(), project_master)
        assert master and master.get_path_name().startswith(project_master)
        EDIT.set_material_usage(master, u.MaterialUsage.MATUSAGE_NANITE)
        report["weapon_compile_messages"] = list(EDIT.recompile_material(master))
        assert not report["weapon_compile_messages"], report["weapon_compile_messages"]
        assert ASSETS.save_loaded_asset(master, False)
        if imported_chain:
            immediate_parent = master
            for index, source in enumerate(reversed(parents[:-1]), 1):
                path = f"{folder}/MI_ScalebornWeaponNaniteLayer{index}"
                layer = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else ASSETS.duplicate_asset(
                    source.get_path_name(), path)
                assert isinstance(layer, u.MaterialInstanceConstant), path
                EDIT.set_material_instance_parent(layer, immediate_parent)
                EDIT.update_material_instance(layer)
                assert ASSETS.save_loaded_asset(layer, False)
                immediate_parent = layer
        EDIT.set_material_instance_parent(weapon, immediate_parent)
        EDIT.update_material_instance(weapon)
        assert ASSETS.save_loaded_asset(weapon, False)
        report["weapon_project_master"] = master.get_path_name()
        report["weapon_nanite_usage_saved"] = True
    OUTPUT.write_text(json.dumps(report, indent=2), encoding="utf-8")


inspect()
