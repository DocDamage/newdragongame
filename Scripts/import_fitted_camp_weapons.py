"""Import the 17 battle-ready versions of the reviewed armory models."""
from pathlib import Path
import json
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
stage=project/"Saved/CampArmoryImport/Equipped"
titles=json.loads((project/"Saved/Review/Fitted Equipment/weapon validation.json").read_text())["passed"]
for name in titles:
    ident=name.replace(" ","_")
    folder="/Game/Scaleborn/World/CampArmory/"+ident
    package=folder+"/SM_Equipped_"+ident
    if u.EditorAssetLibrary.does_asset_exist(package) and u.EditorAssetLibrary.get_metadata_tag(u.load_asset(package),'CampGrip')=='1': continue
    opts=u.FbxImportUI()
    opts.set_editor_property("automated_import_should_detect_type",False)
    opts.set_editor_property("mesh_type_to_import",u.FBXImportType.FBXIT_STATIC_MESH)
    opts.set_editor_property("import_materials",False)
    opts.set_editor_property("import_textures",False)
    opts.static_mesh_import_data.set_editor_property("combine_meshes",True)
    task=u.AssetImportTask()
    for key,value in dict(filename=str(stage/(ident+".fbx")),destination_name="SM_Equipped_"+ident,destination_path=folder,
                          automated=True,replace_existing=True,save=False,options=opts).items(): task.set_editor_property(key,value)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh=u.load_asset(package)
    assert mesh, ident
    bounds=mesh.get_bounding_box()
    assert 25 < bounds.max.z-bounds.min.z < 210, (ident,bounds.min,bounds.max)
    source=u.load_asset(folder+"/SM_"+ident)
    for i in range(mesh.get_num_sections(0)): mesh.set_material(i,source.get_material(0))
    u.EditorAssetLibrary.set_metadata_tag(mesh,'CampGrip','1')
    assert u.EditorAssetLibrary.save_loaded_asset(mesh,False)
    u.log("CAMP GRIP IMPORT "+ident)
    u.SystemLibrary.collect_garbage()
(stage/"imported.json").write_text(json.dumps(list(titles)))
