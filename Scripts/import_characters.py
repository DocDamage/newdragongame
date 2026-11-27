"""Import the Blender FBX exports into the project and report what arrived."""
import unreal, json, os
EXP = r"F:/dev/Scaleborn - Dragon Rider Game/Unreal exports"
REPORT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUE/Saved/import_report.json"
at = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary

def _set(obj, prop, val):
    try: obj.set_editor_property(prop, val)
    except Exception as e: unreal.log_warning(f"pipeline: cannot set {prop}: {e}")

def pipeline(skeleton=None):
    p = unreal.InterchangeGenericAssetsPipeline()
    c = p.get_editor_property("common_skeletal_meshes_and_animations_properties")
    _set(c, "import_only_animations", False)
    if skeleton: _set(c, "skeleton", skeleton)
    m = p.get_editor_property("common_meshes_properties")
    _set(m, "force_all_mesh_as_type", unreal.InterchangeForceMeshType.IFMT_SKELETAL_MESH)
    sk = p.get_editor_property("mesh_pipeline")
    _set(sk, "import_morph_targets", True)
    _set(sk, "create_physics_asset", True)
    a = p.get_editor_property("animation_pipeline")
    _set(a, "import_animations", True)
    return p

def pipeline_asset(name, skeleton=None):
    """Interchange ignores AssetImportTask.options, so configure a pipeline asset and pass it as an override."""
    path = f"/Game/Pipelines/{name}"
    if eal.does_asset_exist(path): eal.delete_asset(path)
    src_pipe = unreal.load_asset("/Interchange/Pipelines/DefaultAssetsPipeline.DefaultAssetsPipeline")
    asset = at.duplicate_asset(name, "/Game/Pipelines", src_pipe)
    c = asset.get_editor_property("common_skeletal_meshes_and_animations_properties")
    if skeleton: _set(c, "skeleton", skeleton)
    _set(c, "import_only_animations", False)
    _set(asset.get_editor_property("common_meshes_properties"), "force_all_mesh_as_type", unreal.InterchangeForceMeshType.IFMT_SKELETAL_MESH)
    mp = asset.get_editor_property("mesh_pipeline")
    _set(mp, "import_morph_targets", True); _set(mp, "create_physics_asset", True)
    _set(asset.get_editor_property("animation_pipeline"), "import_animations", True)
    eal.save_loaded_asset(asset)
    return path

def do_import(fbx, dest, skeleton=None):
    if eal.does_directory_exist(dest): eal.delete_directory(dest)
    src = unreal.InterchangeManager.create_source_data(os.path.join(EXP, fbx))
    params = unreal.ImportAssetParameters()
    params.is_automated = True
    params.override_pipelines.append(unreal.SoftObjectPath(pipeline_asset(os.path.splitext(fbx)[0].replace(" ", "_") + "_Pipeline", skeleton)))
    mgr = unreal.InterchangeManager.get_interchange_manager_scripted()
    res = mgr.import_asset(dest, src, params)
    eal.save_directory(dest)
    return str(res)

def describe(dest):
    out = {"assets": {}, "meshes": [], "anims": []}
    for path in eal.list_assets(dest, recursive=True):
        a = eal.load_asset(path); cls = a.get_class().get_name()
        out["assets"].setdefault(cls, []).append(a.get_name())
        if isinstance(a, unreal.SkeletalMesh):
            sk = a.get_editor_property("skeleton")
            b = a.get_bounds()
            refs = unreal.SkeletalMeshEditorSubsystem if hasattr(unreal, "SkeletalMeshEditorSubsystem") else None
            info = {"name": a.get_name(), "skeleton": sk.get_path_name() if sk else None,
                    "bounds_extent_cm": [round(v, 1) for v in (b.box_extent.x, b.box_extent.y, b.box_extent.z)],
                    "bounds_origin_cm": [round(v, 1) for v in (b.origin.x, b.origin.y, b.origin.z)],
                    "materials": [m.get_editor_property("material_slot_name").__str__() for m in a.get_editor_property("materials")],
                    "morph_targets": [str(n) for n in a.get_all_morph_target_names()] if hasattr(a, "get_all_morph_target_names") else None,
                    "lods": a.get_lod_num() if hasattr(a, "get_lod_num") else None}
            try:
                ss = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
                info["lod0_verts"] = ss.get_num_verts(a, 0)
            except Exception as e: info["lod0_verts"] = str(e)
            try:
                bones = [str(unreal.SkeletalMeshEditorSubsystem) ]
            except Exception: pass
            out["meshes"].append(info)
        if isinstance(a, unreal.AnimSequence):
            out["anims"].append({"name": a.get_name(), "len_s": round(a.get_editor_property("sequence_length") if hasattr(a,'sequence_length') else unreal.AnimationLibrary.get_sequence_length(a), 3),
                                 "skeleton": a.get_editor_property("skeleton").get_name()})
        if isinstance(a, unreal.Skeleton):
            try:
                names = [str(n) for n in unreal.AnimationLibrary.get_animation_track_names] 
            except Exception: pass
    return out

import sys
WHICH = os.environ.get("SCALEBORN_IMPORT", "both")
rep = {}
if WHICH in ("onyx","both"):
  rep["onyx_imported"] = do_import("Onyx 8 ft.fbx", "/Game/Characters/Onyx")
  rep["onyx"] = describe("/Game/Characters/Onyx")
if WHICH in ("quinn","both"):
  mannequin_skel = eal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
  rep["quinn_imported"] = do_import("Quinn on foot.fbx", "/Game/Characters/Quinn", skeleton=mannequin_skel)
  rep["quinn"] = describe("/Game/Characters/Quinn")
os.makedirs(os.path.dirname(REPORT), exist_ok=True)
json.dump(rep, open(REPORT, "w"), indent=1)
unreal.log("IMPORT REPORT WRITTEN")
