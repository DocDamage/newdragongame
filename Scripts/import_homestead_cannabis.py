"""Import the Blender plant meshes and the supplied Quixel foliage maps into Unreal."""

from pathlib import Path

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
SOURCE = PROJECT.parent / "cannabis plant"
BUILD = PROJECT / "Saved/HomesteadAssetBuild"
DEST = "/Game/Scaleborn/World/Farm/Cannabis"
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary


def import_asset(path, name, options=None):
    task = unreal.AssetImportTask()
    for key, value in {"filename": str(path), "destination_path": DEST, "destination_name": name,
                       "automated": True, "replace_existing": True, "save": False}.items():
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
    TOOLS.import_asset_tasks([task])
    result = ASSETS.load_asset(f"{DEST}/{name}")
    assert result, f"Could not import {name} from {path}"
    return result


def material(name):
    path = f"{DEST}/{name}"
    result = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else TOOLS.create_asset(
        name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(result)
    return result


def foliage(name, files):
    result = material(name)
    result.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    result.set_editor_property("two_sided", True)
    result.set_editor_property("opacity_mask_clip_value", .38)
    for index, (label, channel, sampler) in enumerate((
        ("BaseColor", unreal.MaterialProperty.MP_BASE_COLOR, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
        ("Opacity", unreal.MaterialProperty.MP_OPACITY_MASK, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE),
        ("Normal", unreal.MaterialProperty.MP_NORMAL, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL),
        ("Roughness", unreal.MaterialProperty.MP_ROUGHNESS, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE),
    )):
        source, = files.glob(f"*_{label}.jpg")
        texture = import_asset(source, f"T_{name}_{label}")
        if label != "BaseColor":
            texture.set_editor_property("srgb", False)
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if label == "Normal"
                                        else unreal.TextureCompressionSettings.TC_GRAYSCALE)
        assert ASSETS.save_loaded_asset(texture)
        sample = MEL.create_material_expression(result, unreal.MaterialExpressionTextureSample, -420, 180 * index)
        sample.set_editor_property("texture", texture)
        sample.set_editor_property("sampler_type", sampler)
        assert MEL.connect_material_property(sample, "RGB" if label in ("BaseColor", "Normal") else "R", channel)
    MEL.recompile_material(result)
    assert ASSETS.save_loaded_asset(result)
    return result


def main():
    leaf, = (SOURCE / "Marijuana_Plant-8cc76f23/texture-set").glob("*_extracted")
    stem = material("M_CannabisStem")
    tint = MEL.create_material_expression(stem, unreal.MaterialExpressionConstant3Vector, -280, 0)
    tint.set_editor_property("constant", unreal.LinearColor(.095, .18, .031, 1.0))
    MEL.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.recompile_material(stem)
    assert ASSETS.save_loaded_asset(stem)

    mature = material("M_CannabisMature")
    mature.set_editor_property("two_sided", True)
    sample = MEL.create_material_expression(mature, unreal.MaterialExpressionTextureSample, -420, 0)
    texture = import_asset(BUILD / "CannabisMatureBaseColor.jpg", "T_CannabisMature_BaseColor")
    assert ASSETS.save_loaded_asset(texture)
    sample.set_editor_property("texture", texture)
    assert MEL.connect_material_property(sample, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    roughness = MEL.create_material_expression(mature, unreal.MaterialExpressionConstant, -420, 180)
    roughness.set_editor_property("r", .91)
    assert MEL.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(mature)
    assert ASSETS.save_loaded_asset(mature)

    surfaces = {"StemSurface": stem, "AtlasLeaf": foliage("M_CannabisLeaf", leaf),
                "MatureSurface": mature}
    plants = {"SM_Hemp": {"StemSurface", "AtlasLeaf"}, "SM_CannabisYoung": {"StemSurface", "AtlasLeaf"},
              "SM_CannabisMature": {"MatureSurface"}}
    for name, expected_slots in plants.items():
        options = unreal.FbxImportUI()
        options.set_editor_property("automated_import_should_detect_type", False)
        options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        options.set_editor_property("import_materials", False)
        options.set_editor_property("import_textures", False)
        static = options.get_editor_property("static_mesh_import_data")
        static.set_editor_property("auto_generate_collision", False)
        mesh = import_asset(BUILD / f"{name}.fbx", name, options)
        slots = mesh.get_editor_property("static_materials")
        assert len(slots) == len(expected_slots), (name, len(slots))
        assigned = set()
        for index, slot in enumerate(slots):
            label = str(slot.get_editor_property("material_slot_name"))
            if label not in surfaces:
                label = str(slot.get_editor_property("imported_material_slot_name"))
            assert label in expected_slots, (name, label)
            mesh.set_material(index, surfaces[label])
            assert mesh.get_material(index) == surfaces[label], (name, label)
            assigned.add(label)
        assert assigned == expected_slots and ASSETS.save_loaded_asset(mesh)
        unreal.log(f"Homestead plant saved {mesh.get_path_name()}")


try:
    main()
finally:
    unreal.SystemLibrary.quit_editor()
