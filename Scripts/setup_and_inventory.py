"""Import Scarlett onto the UE5 mannequin skeleton and inventory every content pack.

Run: UnrealEditor-Cmd.exe Scaleborn.uproject -run=pythonscript -script=Scripts/setup_and_inventory.py
Writes Saved/inventory.json.
"""
import unreal, json, os

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
REPORT = os.path.join(PROJ, "Saved", "inventory.json")
at = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
ar = unreal.AssetRegistryHelpers.get_asset_registry()


def _set(obj, prop, val):
    try:
        obj.set_editor_property(prop, val)
    except Exception as e:
        unreal.log_warning(f"pipeline: cannot set {prop}: {e}")


def pipeline_asset(name, skeleton=None):
    """Interchange ignores AssetImportTask.options, so configure a pipeline asset and pass it as an override."""
    path = f"/Game/Pipelines/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    src = unreal.load_asset("/Interchange/Pipelines/DefaultAssetsPipeline.DefaultAssetsPipeline")
    asset = at.duplicate_asset(name, "/Game/Pipelines", src)
    c = asset.get_editor_property("common_skeletal_meshes_and_animations_properties")
    if skeleton:
        _set(c, "skeleton", skeleton)
    _set(c, "import_only_animations", False)
    _set(asset.get_editor_property("common_meshes_properties"), "force_all_mesh_as_type",
         unreal.InterchangeForceMeshType.IFMT_SKELETAL_MESH)
    mp = asset.get_editor_property("mesh_pipeline")
    _set(mp, "import_morph_targets", True)
    _set(mp, "create_physics_asset", True)
    _set(asset.get_editor_property("animation_pipeline"), "import_animations", False)
    eal.save_loaded_asset(asset)
    return path


def import_fbx(fbx, dest, skeleton=None):
    if eal.does_directory_exist(dest):
        eal.delete_directory(dest)
    src = unreal.InterchangeManager.create_source_data(fbx)
    params = unreal.ImportAssetParameters()
    params.is_automated = True
    params.override_pipelines.append(unreal.SoftObjectPath(pipeline_asset("Import_" + os.path.basename(dest), skeleton)))
    unreal.InterchangeManager.get_interchange_manager_scripted().import_asset(dest, src, params)
    eal.save_directory(dest)


def skel_of(a):
    try:
        s = a.get_editor_property("skeleton")
        return s.get_path_name().split(".")[0] if s else None
    except Exception:
        return None


def inventory(root):
    out = {"counts": {}, "skeletal_meshes": [], "skeletons": [], "anims_by_skeleton": {}, "blueprints": [], "maps": []}
    for ad in ar.get_assets_by_path(root, recursive=True):
        cls = str(ad.asset_class_path.asset_name)
        path = str(ad.package_name)
        out["counts"][cls] = out["counts"].get(cls, 0) + 1
        if cls == "SkeletalMesh":
            a = unreal.load_asset(path)
            b = a.get_bounds()
            out["skeletal_meshes"].append({
                "path": path, "skeleton": skel_of(a),
                "height_cm": round(2 * b.box_extent.z, 1),
                "size_cm": [round(2 * v, 1) for v in (b.box_extent.x, b.box_extent.y, b.box_extent.z)],
                "materials": len(a.get_editor_property("materials")),
                "morphs": len(a.get_all_morph_target_names()) if hasattr(a, "get_all_morph_target_names") else None,
                "clothing": len(a.get_editor_property("mesh_clothing_assets")) if hasattr(a, "mesh_clothing_assets") else None,
            })
        elif cls == "Skeleton":
            out["skeletons"].append(path)
        elif cls in ("AnimSequence", "AnimMontage", "BlendSpace", "BlendSpace1D", "AimOffsetBlendSpace"):
            tag = ar.get_asset_by_object_path(ad.get_soft_object_path()) if False else None
            sk = str(ad.get_tag_value("Skeleton")) if ad.get_tag_value("Skeleton") else "?"
            key = sk.split("'")[-2] if "'" in sk else sk
            key = key.split(".")[0]
            d = out["anims_by_skeleton"].setdefault(key, {})
            d[cls] = d.get(cls, 0) + 1
        elif cls in ("Blueprint", "AnimBlueprint", "WidgetBlueprint", "ControlRigBlueprint"):
            out["blueprints"].append(f"{cls}: {path}")
        elif cls == "World":
            out["maps"].append(path)
    return out


mannequin = eal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")
import_fbx(os.path.join(PROJ, "SourceArt", "Scarlett.fbx"), "/Game/Characters/Scarlett", mannequin)

rep = {}
for root in ["/Game/Characters/Scarlett", "/Game/Dragon", "/Game/Dragon_Ride_Animation", "/Game/Close_Combat_Bundle",
             "/Game/DualSwordKit", "/Game/FishingPack", "/Game/Characters/Mannequins"]:
    rep[root] = inventory(root)
os.makedirs(os.path.dirname(REPORT), exist_ok=True)
json.dump(rep, open(REPORT, "w"), indent=1)
unreal.log("INVENTORY WRITTEN " + REPORT)
