"""Import and skin the local Fab armor for Scarlett. Run with Unreal's Python commandlet."""

import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

import unreal as u


scripts = Path(__file__).resolve().parent
sys.path.insert(0, str(scripts))
from prepare_rider_appearance import make_mutable_part
from poncho_fabric import fabric_spec
from wardrobe_pbr import VERIFIED_OUTFITS, material_policies

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
staging = project / "Saved" / "ArmorFitting"
fitted = staging / "fitted"
appearance = "/Game/Scaleborn/Rider/Appearance"
armor = appearance + "/Armor"
texture_dir = armor + "/Textures"
material_dir = armor + "/Materials"
xandra = "/Game/XANDRA/Characters/F3"
reference_meshes = {
    "torso": xandra + "/Fantasy/Warriors/Models/SK_F3_Torso_Warrior_Elaine",
    "head": xandra + "/Base/Models/SK_F3_Head_Quinn",
    "legs": xandra + "/Fantasy/Warriors/Models/SK_F3_Legs_Elaine",
    "feet": xandra + "/Fantasy/Warriors/Models/SK_F3_Feet_Warrior_Elaine",
    "body_torso": xandra + "/Base/Models/SK_F3_Torso_Base",
    "body_legs": xandra + "/Base/Models/SK_F3_Legs_Base",
    "hands": xandra + "/Base/Models/SK_F3_Hands_Base",
}
wearables = ("RoyalDress", "Poncho", "BlueArmor", "PlateArmor", "VikingSet",
             "ShogunMask", "Jingasa", "FantasyHelmet", "BlueCrown")
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
edit = u.MaterialEditingLibrary
compression = u.TextureCompressionSettings
sampler = u.MaterialSamplerType
prop = u.MaterialProperty


def fit_sources():
    staging.mkdir(parents=True, exist_ok=True)
    refs = {}
    for key, path in reference_meshes.items():
        mesh = assets.load_asset(path)
        assert mesh, path
        refs[key] = {
            "skeleton": mesh.get_editor_property("skeleton").get_path_name(),
            "slots": [[str(slot.get_editor_property("material_slot_name")),
                       slot.get_editor_property("material_interface").get_path_name()]
                      for slot in mesh.get_editor_property("materials")],
        }
        task = u.AssetExportTask()
        task.object = mesh
        task.filename = str(staging / f"{key}.fbx")
        task.automated = True
        task.prompt = False
        options = u.FbxExportOption()
        options.set_editor_property("level_of_detail", False)
        options.set_editor_property("export_morph_targets", True)
        task.options = options
        assert u.Exporter.run_asset_export_task(task), path
    (staging / "reference.json").write_text(json.dumps(refs, indent=2))
    vendor = Path(os.environ.get("SCALEBORN_ARMOR_SOURCES", str(project.parent / "new animations" / "new armor")))
    blender = os.environ.get("SCALEBORN_BLENDER") or shutil.which("blender")
    assert blender and vendor.is_dir(), f"Blender and the local Fab source files are required: {vendor}"
    subprocess.run([blender, "-b", "--factory-startup", "--python-exit-code", "1",
                    "--python", str(scripts / "fit_fab_scarlett_armor.py"), "--", str(staging), str(vendor)], check=True)


def import_asset(file, folder, name, options=None, replace=False):
    path = f"{folder}/{name}"
    if not replace and assets.does_asset_exist(path):
        return assets.load_asset(path)
    task = u.AssetImportTask()
    task.filename = str(file)
    task.destination_path = folder
    task.destination_name = name
    task.options = options
    task.automated = True
    task.replace_existing = replace
    task.replace_existing_settings = replace
    tools.import_asset_tasks([task])
    imported = assets.load_asset(path)
    assert imported and task.get_editor_property("imported_object_paths"), f"Import failed: {file}"
    return imported


def master_material(source_pbr=False, masked=False):
    name = "M_ScarlettFabArmor"
    if source_pbr:
        name += "SourceMasked" if masked else "SourcePBR"
    path = f"{material_dir}/{name}"
    if assets.does_asset_exist(path):
        master = assets.load_asset(path)
        if not master.get_editor_property("used_with_morph_targets"):
            edit.set_material_usage(master, u.MaterialUsage.MATUSAGE_MORPH_TARGETS)
            edit.recompile_material(master)
            assert assets.save_loaded_asset(master, False)
        return master
    master = tools.create_asset(name, material_dir, u.Material, u.MaterialFactoryNew())
    master.set_editor_property("two_sided", True)
    if masked:
        master.set_editor_property("blend_mode", u.BlendMode.BLEND_MASKED)
        master.set_editor_property("opacity_mask_clip_value", .5)

    def node(kind, x, y, **properties):
        result = edit.create_material_expression(master, kind, x, y)
        for key, value in properties.items():
            result.set_editor_property(key, value)
        return result

    texture = u.MaterialExpressionTextureSampleParameter2D
    white = assets.load_asset("/Engine/EngineResources/WhiteSquareTexture")
    normal = assets.load_asset("/Engine/EngineMaterials/DefaultNormal")
    default_masks = assets.load_asset("/Game/Materials/Masters/T_Default_Mask")
    assert white and normal and default_masks
    base = node(texture, -850, -300, parameter_name="BaseColor", texture=white, sampler_type=sampler.SAMPLERTYPE_COLOR)
    nrm = node(texture, -850, 160, parameter_name="Normal", texture=normal, sampler_type=sampler.SAMPLERTYPE_NORMAL)
    orm = node(texture, -850, 430, parameter_name="ORM", texture=default_masks, sampler_type=sampler.SAMPLERTYPE_MASKS)
    vector = u.MaterialExpressionVectorParameter
    source_tint = node(vector, -850, -100, parameter_name="SourceColor", default_value=u.LinearColor(1, 1, 1, 1))
    dye = node(vector, -600, -80, parameter_name="ClothColourA", default_value=u.LinearColor(1, 1, 1, 1))
    tinted = node(u.MaterialExpressionMultiply, -600, -300)
    final_color = node(u.MaterialExpressionMultiply, -330, -300)
    edit.connect_material_expressions(base, "RGB", tinted, "A")
    edit.connect_material_expressions(source_tint, "RGB", tinted, "B")
    edit.connect_material_expressions(tinted, "", final_color, "A")
    edit.connect_material_expressions(dye, "RGB", final_color, "B")
    edit.connect_material_property(final_color, "", prop.MP_BASE_COLOR)
    edit.connect_material_property(nrm, "RGB", prop.MP_NORMAL)
    if masked:
        edit.connect_material_property(base, "A", prop.MP_OPACITY_MASK)
    scalar = u.MaterialExpressionScalarParameter
    use_orm = node(scalar, -580, 480, parameter_name="UseORM", default_value=0.)
    for channel, name, material_property, default, y in (
        ("G", "Roughness", prop.MP_ROUGHNESS, .56, 410),
        ("B", "Metallic", prop.MP_METALLIC, 0., 580),
    ):
        constant = node(scalar, -580, y + 155, parameter_name=name, default_value=default)
        blend = node(u.MaterialExpressionLinearInterpolate, -330, y)
        edit.connect_material_expressions(constant, "", blend, "A")
        if source_pbr:
            factor = node(scalar, -565, y + 90, parameter_name=name + "SourceFactor", default_value=1.0)
            scaled = node(u.MaterialExpressionMultiply, -455, y + 60)
            edit.connect_material_expressions(orm, channel, scaled, "A")
            edit.connect_material_expressions(factor, "", scaled, "B")
            edit.connect_material_expressions(scaled, "", blend, "B")
        else:
            edit.connect_material_expressions(orm, channel, blend, "B")
        edit.connect_material_expressions(use_orm, "", blend, "Alpha")
        edit.connect_material_property(blend, "", material_property)
    if source_pbr:
        ao = node(u.MaterialExpressionLinearInterpolate, -330, 800)
        ao.set_editor_property("const_a", 1.0)
        strength = node(scalar, -565, 845, parameter_name="OcclusionStrength", default_value=0.0)
        edit.connect_material_expressions(orm, "R", ao, "B")
        edit.connect_material_expressions(strength, "", ao, "Alpha")
        edit.connect_material_property(ao, "", prop.MP_AMBIENT_OCCLUSION)
    edit.set_material_usage(master, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    edit.set_material_usage(master, u.MaterialUsage.MATUSAGE_MORPH_TARGETS)
    edit.recompile_material(master)
    assert assets.save_loaded_asset(master, False)
    return master


def make_material(slot, spec, master):
    if "asset" in spec:
        item = assets.load_asset(spec["asset"])
        assert item, spec["asset"]
        return item
    pbr = spec.get("source_pbr")
    name = f"MI_{slot}"
    if pbr:
        name += "_SourcePBR"
        master = master_material(source_pbr=True, masked=pbr["alpha_mode"] in {"BLEND", "MASK"})
    path = f"{material_dir}/{name}"
    instance = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        name, material_dir, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    edit.set_material_instance_parent(instance, master)
    if slot == "Poncho_poncho" and "normal" not in spec:
        # Reimporting an older instance must clear its sculpted normal and packed gloss maps.
        edit.clear_all_material_instance_parameters(instance)
    edit.set_material_instance_vector_parameter_value(instance, "SourceColor", u.LinearColor(*spec["color"], 1))
    edit.set_material_instance_scalar_parameter_value(instance, "Metallic", spec["metallic"])
    edit.set_material_instance_scalar_parameter_value(instance, "Roughness", spec["roughness"])
    edit.set_material_instance_scalar_parameter_value(instance, "UseORM", float("orm" in spec))
    if pbr:
        for parameter, key in (("MetallicSourceFactor", "metallic_factor"), ("RoughnessSourceFactor", "roughness_factor"),
                               ("OcclusionStrength", "occlusion_strength")):
            assert edit.set_material_instance_scalar_parameter_value(instance, parameter, pbr[key])
    for key, parameter in (("base", "BaseColor"), ("normal", "Normal"), ("orm", "ORM")):
        if key not in spec:
            continue
        file = fitted / spec[key]
        assert file.is_file(), file
        target = import_asset(file, texture_dir, f"T_{slot}_{parameter}")
        if key != "base":
            target.set_editor_property("srgb", False)
            target.set_editor_property("compression_settings", compression.TC_NORMALMAP if key == "normal" else compression.TC_MASKS)
        if key == "normal":
            target.set_editor_property("flip_green_channel", spec.get("flip_green", False))
        target.set_editor_property("max_texture_size", 2048)
        assert assets.save_loaded_asset(target)
        assert edit.set_material_instance_texture_parameter_value(instance, parameter, target)
    edit.update_material_instance(instance)
    assert assets.save_loaded_asset(instance, False)
    return instance


def import_mesh(name, skeleton, specs, master, material_cache):
    mesh_name = "SK_" + name
    options = u.FbxImportUI()
    options.set_editor_property("automated_import_should_detect_type", False)
    options.set_editor_property("mesh_type_to_import", u.FBXImportType.FBXIT_SKELETAL_MESH)
    options.set_editor_property("import_as_skeletal", True)
    options.set_editor_property("import_animations", False)
    options.set_editor_property("create_physics_asset", False)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("skeleton", skeleton)
    mesh_options = options.get_editor_property("skeletal_mesh_import_data")
    mesh_options.set_editor_property("normal_import_method", u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    mesh_options.set_editor_property("update_skeleton_reference_pose", False)
    mesh_options.set_editor_property("import_morph_targets", True)
    existing = assets.load_asset(f"{armor}/{mesh_name}") if assets.does_asset_exist(f"{armor}/{mesh_name}") else None
    if existing and isinstance(data := existing.get_editor_property("asset_import_data"), u.FbxSkeletalMeshImportData):
        data.set_editor_property("import_morph_targets", True)
    mesh = import_asset(fitted / f"{mesh_name}.fbx", armor, mesh_name, options, replace=True)
    assert mesh.get_editor_property("skeleton") == skeleton, mesh_name
    morphs = set(mesh.get_all_morph_target_names())
    required = {"NoseTipHeightPos", "JawWidthPos"} if name == "ShogunMask" else set()
    if name in wearables[:5]:
        required = {"Body_WeightPos", "Body_HipsBigger"}
    if name == "Poncho":
        required.update({"Poncho_Forearm_L", "Poncho_Forearm_R"})
    assert morphs and required <= morphs, (name, sorted(required - morphs), sorted(morphs))
    slots = mesh.get_editor_property("materials")
    names = []
    # Legacy imports used Blender's collision suffix for stock materials.
    stock_names = {re.sub(r"_\d{3}$", "", key): key for key in specs if key.startswith("Stock_")}
    for index in range(len(slots)):
        slot = slots[index]
        imported_name = str(slot.get_editor_property("imported_material_slot_name"))
        current_name = str(slot.get_editor_property("material_slot_name"))
        key = imported_name if imported_name in specs else current_name
        if key not in specs:
            key = stock_names.get(re.sub(r"_\d{3}$", "", key), key)
        assert key in specs, (mesh_name, key, sorted(specs))
        if key not in material_cache:
            material_cache[key] = make_material(key, specs[key], master)
        slot.set_editor_property("material_interface", material_cache[key])
        slots[index] = slot
        names.append(key)
    mesh.set_editor_property("materials", slots)
    assert assets.save_loaded_asset(mesh, False)
    u.log(f"SCALEBORN ARMOR IMPORT {mesh_name} {names}")


def main():
    if os.environ.get("SCALEBORN_ARMOR_SOURCE_PBR_ONLY") == "1":
        specs = json.loads((fitted / "materials.json").read_text())
        vendor = Path(os.environ.get("SCALEBORN_ARMOR_SOURCES", str(project.parent / "new animations" / "new armor")))
        for outfit in VERIFIED_OUTFITS:
            policies = material_policies(vendor, outfit)
            mesh = assets.load_asset(f"{armor}/SK_{outfit}")
            assert mesh, outfit
            slots = mesh.get_editor_property("materials")
            updated = set()
            for index, slot in enumerate(slots):
                names = [str(slot.get_editor_property(name)) for name in ("material_slot_name", "imported_material_slot_name")]
                for source, policy in policies.items():
                    label = outfit + "_" + source
                    if label not in names:
                        continue
                    assert {"base", "normal", "orm"} <= specs[label].keys(), label
                    material = make_material(label, {**specs[label], "source_pbr": policy}, None)
                    slot.set_editor_property("material_interface", material)
                    slots[index] = slot
                    updated.add(source)
                    break
            assert updated == policies.keys(), (outfit, updated, policies.keys())
            mesh.set_editor_property("materials", slots)
            assert assets.save_loaded_asset(mesh, False)
            u.log(f"SCALEBORN ARMOR SOURCE PBR {outfit} {sorted(updated)}")
        return
    if os.environ.get("SCALEBORN_ARMOR_PONCHO_FABRIC_ONLY") == "1":
        mesh_path = f"{armor}/SK_Poncho"
        mesh = assets.load_asset(mesh_path)
        assert mesh, mesh_path
        slots = mesh.get_editor_property("materials")
        panel, = [index for index, slot in enumerate(slots)
                  if "Poncho_poncho" in (str(slot.get_editor_property("material_slot_name")),
                                        str(slot.get_editor_property("imported_material_slot_name")))]
        material = make_material("Poncho_WovenFabric", fabric_spec(fitted), master_material())
        slot = slots[panel]
        slot.set_editor_property("material_slot_name", u.Name("Poncho_poncho"))
        slot.set_editor_property("material_interface", material)
        slots[panel] = slot
        mesh.set_editor_property("materials", slots)
        assert assets.save_loaded_asset(mesh, False)
        u.log(f"SCALEBORN ARMOR FABRIC {mesh_path} slot {panel} {material.get_path_name()}")
        return
    if os.environ.get("SCALEBORN_ARMOR_IMPORT_ONLY") != "1":
        fit_sources()
    specs = json.loads((fitted / "materials.json").read_text())
    refs = json.loads((staging / "reference.json").read_text())
    skeleton = assets.load_asset(refs["torso"]["skeleton"])
    assert skeleton
    master = master_material()
    updated = set(os.environ.get("SCALEBORN_ARMOR_MESHES", "").split(",")) - {""}
    cvar = "Interchange.FeatureFlags.Import.FBX"
    previous = u.SystemLibrary.get_console_variable_int_value(cvar)
    u.SystemLibrary.execute_console_command(None, f"{cvar} 0")
    try:
        cache = {}
        for name in wearables:
            if not updated or name in updated:
                import_mesh(name, skeleton, specs, master, cache)
    finally:
        u.SystemLibrary.execute_console_command(None, f"{cvar} {previous}")
    u.load_module("CustomizableObject")
    u.load_module("CustomizableObjectEditor")
    make_mutable_part(appearance + "/CO_ScarlettCape", "Headwear", xandra + "/Base/Models/SK_F3_Head_Quinn")
    u.log("SCALEBORN ARMOR IMPORT COMPLETE")


if __name__ in {"__main__", "<run_path>"}:
    main()
