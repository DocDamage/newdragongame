"""Import reviewed armor on Scarlett's mannequin skeleton. Use the legacy FBX importer."""
from pathlib import Path
import json
import os
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
stage = project / "Saved/CampArmorFittings"
expected = json.loads((project/"Saved/Review/Fitted Equipment/armor validation.json").read_text())["passed"]
refs = json.loads((project/"Saved/ArmorFitting/reference.json").read_text())
skeleton = u.load_asset(refs["torso"]["skeleton"])
assert skeleton
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
batch = set(filter(None, os.environ.get("SCALEBORN_CAMP_FIT_BATCH","").split(",")))
for title in expected:
    if batch and title.replace(" ","_") not in batch:
        continue
    ident = title.replace(" ","_")
    folder = "/Game/Scaleborn/World/CampArmory/"+ident
    dest = folder+"/SK_Fitted"
    if assets.does_asset_exist(dest):
        continue
    options=u.FbxImportUI()
    for key,value in dict(automated_import_should_detect_type=False,mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH,
                          import_as_skeletal=True,import_animations=False,create_physics_asset=False,import_materials=False,
                          import_textures=False,skeleton=skeleton).items():
        options.set_editor_property(key,value)
    options.skeletal_mesh_import_data.set_editor_property("update_skeleton_reference_pose",False)
    task=u.AssetImportTask()
    for key,value in dict(filename=str(stage/(ident+".fbx")),destination_name="SK_Fitted",destination_path=folder,
                          automated=True,save=False,options=options).items(): task.set_editor_property(key,value)
    tools.import_asset_tasks([task])
    mesh=u.load_asset(dest)
    assert mesh and mesh.skeleton==skeleton, (ident,task.imported_object_paths)
    raw=u.load_asset(folder+"/SM_"+ident)
    material=raw.get_material(0)
    mapping=json.loads((stage/(ident+".json")).read_text())
    slots=mesh.get_editor_property("materials")
    for i,slot in enumerate(slots):
        name=str(slot.get_editor_property("material_slot_name")).removeprefix("CampSlot_")
        ref=mapping[name]
        slot.set_editor_property("material_interface",material if ref=="Vendor" else u.load_asset(ref))
        slots[i]=slot
    mesh.set_editor_property("materials",slots)
    assert assets.save_loaded_asset(mesh,False)
    u.log("CAMP FIT IMPORT "+ident)
    u.SystemLibrary.collect_garbage()
if not batch:
    (stage/"imported.json").write_text(json.dumps(list(expected)))
