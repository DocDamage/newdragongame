"""Build the Mutable mesh graphs and variant assets used by Rider Appearance."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile

import unreal


assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
destination = "/Game/Scaleborn/Rider/Appearance"
original_cape = "/Game/ScalebornPhysicsReview/SK_ScarlettCapeWarriorB"
cape_material = "MI_SB_M_SB_Cape"
warrior = "/Game/XANDRA/Characters/F3/Fantasy/Warriors/Models"
original_hair = "/Game/XANDRA/Characters/F3/Hairstyles/Models/SK_F3_Hair_Quinn"
original_torso = f"{warrior}/SK_F3_Torso_Warrior_Elaine"
preview_idle = "/Game/XANDRA/_Demo_ThirdPerson/Mannequin_UE5/Animations/Quinn/AS_MF_Idle"


def duplicate(source, target):
    result = assets.load_asset(target) if assets.does_asset_exist(target) else assets.duplicate_asset(source, target)
    assert result, target
    return result


def make_cape_style(name, tint):
    cape = duplicate(original_cape, f"{destination}/SK_Cape{name}")
    slots = cape.get_editor_property("materials")
    source = assets.load_asset(f"/Game/Characters/Scarlett/Materials/{cape_material}")
    assert source, cape_material
    dyed = duplicate(source.get_path_name(), f"{destination}/MI_Cape{name}")
    assert materials.set_material_instance_vector_parameter_value(dyed, "Tint", unreal.LinearColor(*tint, 1.0))
    assert materials.set_material_instance_scalar_parameter_value(dyed, "TintAmount", 1.0)
    materials.update_material_instance(dyed)
    for slot_index, slot in enumerate(slots):
        material = slot.get_editor_property("material_interface")
        if material and material.get_name() in (cape_material, f"MI_Cape{name}"):
            slot.set_editor_property("material_interface", dyed)
            slots[slot_index] = slot
            break
    else:
        raise RuntimeError(f"The fabric material was not present on {cape.get_name()}")
    cape.set_editor_property("materials", slots)
    assert assets.save_loaded_asset(dyed) and assets.save_loaded_asset(cape)


def mutable_template():
    cape_graph = f"{destination}/CO_ScarlettCape"
    if assets.does_asset_exist(cape_graph):
        return cape_graph
    relative = Path("Tutorials/5_8/BasicCO/CO_Basic")
    template = "/Game/" + relative.as_posix()
    if not assets.does_asset_exist(template):
        project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
        sample = Path(os.environ.get("SCALEBORN_MUTABLE_SAMPLE", str(project.parent / "MutableSample")))
        file = project / "Content" / relative.with_suffix(".uasset")
        file.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(sample / "Content" / relative.with_suffix(".uasset"), file)
        unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([str(Path(template).parent).replace("\\", "/")])
    return template


def make_mutable_part(template, part, source):
    graph = duplicate(template, f"{destination}/CO_Scarlett{part}")
    mesh = assets.load_asset(source)
    assert mesh, source

    def node(name):
        kind = unreal.load_class(None, f"/Script/CustomizableObjectEditor.{name}")
        return next(item for item in unreal.ObjectIterator(kind) if item.get_outer() and item.get_outer().get_outer() == graph)

    parameter = node("CustomizableObjectNodeSkeletalMeshParameter")
    parameter_name = f"{part} mesh"
    parameter.set_editor_property("parameter_name", parameter_name)
    parameter.set_editor_property("default_value", mesh)
    parameter.set_editor_property("reference_value", mesh)
    component = node("CONodeComponentSkeletalMesh")
    component.set_editor_property("reference_skeletal_mesh", mesh)
    result = unreal.CustomizableObjectEditorFunctionLibrary.compile_customizable_object_synchronously(graph)
    assert result == unreal.CustomizableObjectCompilationState.COMPLETED, result
    assert graph.get_skeletal_mesh_parameter_default_value(parameter_name) == mesh
    assert assets.save_loaded_asset(graph, False)


def make_ranger_torso():
    mesh = duplicate(original_torso, f"{destination}/SK_ScarlettRangerTorso")
    slots = mesh.get_editor_property("materials")
    slot = slots[0]
    material = assets.load_asset(f"{warrior}/Materials/MI_Torso_WarriorF_01")
    assert material
    slot.set_editor_property("material_interface", material)
    slots[0] = slot
    mesh.set_editor_property("materials", slots)
    assert assets.save_loaded_asset(mesh, False)


def make_short_hair():
    name = "SK_ScarlettHairShort"
    if assets.does_asset_exist(f"{destination}/{name}"):
        return
    original = assets.load_asset(original_hair)
    blender = os.environ.get("SCALEBORN_BLENDER") or shutil.which("blender")
    assert blender, "Set SCALEBORN_BLENDER to the path of Blender."
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder) / "OriginalHair.fbx"
        short = Path(folder) / f"{name}.fbx"
        export = unreal.AssetExportTask()
        export.object = original
        export.filename = str(source)
        export.automated = True
        export.prompt = False
        assert unreal.Exporter.run_asset_export_task(export)
        script = Path(__file__).with_name("make_scarlett_short_hair.py")
        subprocess.run([blender, "-b", "--factory-startup", "--python-exit-code", "1",
                        "--python", str(script), "--", str(source), str(short)], check=True)

        skeleton = original.get_editor_property("skeleton")
        options = unreal.FbxImportUI()
        options.set_editor_property("automated_import_should_detect_type", False)
        options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        options.set_editor_property("import_as_skeletal", True)
        options.set_editor_property("import_animations", False)
        options.set_editor_property("create_physics_asset", False)
        options.set_editor_property("import_materials", False)
        options.set_editor_property("import_textures", False)
        options.set_editor_property("skeleton", skeleton)
        options.get_editor_property("skeletal_mesh_import_data").set_editor_property(
            "normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
        task = unreal.AssetImportTask()
        task.filename = str(short)
        task.destination_path = destination
        task.automated = True
        task.options = options
        cvar = "Interchange.FeatureFlags.Import.FBX"
        interchange = unreal.SystemLibrary.get_console_variable_int_value(cvar)
        unreal.SystemLibrary.execute_console_command(None, f"{cvar} 0")
        try:
            unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        finally:
            unreal.SystemLibrary.execute_console_command(None, f"{cvar} {interchange}")

        mesh = assets.load_asset(f"{destination}/{name}")
        assert mesh and mesh.get_editor_property("skeleton") == skeleton
        mesh.set_editor_property("materials", original.get_editor_property("materials"))
        assert assets.save_loaded_asset(mesh, False)


def main():
    unreal.load_module("CustomizableObject")
    unreal.load_module("CustomizableObjectEditor")
    make_mutable_part(mutable_template(), "Cape", original_cape)
    cape_graph = f"{destination}/CO_ScarlettCape"
    make_mutable_part(cape_graph, "Torso", original_torso)
    make_mutable_part(cape_graph, "Hair", original_hair)
    make_cape_style("Midnight", (0.085, 0.19, 0.46))
    make_cape_style("Pine", (0.15, 0.35, 0.18))
    make_ranger_torso()
    make_short_hair()
    idle = duplicate(preview_idle, f"{destination}/A_ScarlettPreviewIdle")
    assert assets.save_loaded_asset(idle, False)
    unreal.log("SCALEBORN MUTABLE wardrobe graphs and presets saved")


if __name__ in {"__main__", "<run_path>"}:
    main()
