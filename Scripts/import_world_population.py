"""Import the prepared local character models in a UE 5.9 Python commandlet."""

import json
from pathlib import Path
import sys
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "Scripts"))
from repair_population_animation_units import normalize_imported_folder


STAGING = PROJECT / "Saved" / "WorldPopulationImport"
ROOT = "/Game/Scaleborn/World/Population"
ASSETS = unreal.EditorAssetLibrary
REGISTRY = unreal.AssetRegistryHelpers.get_asset_registry()


def vec(value):
    return [round(value.x, 3), round(value.y, 3), round(value.z, 3)]


def import_character(source, folder, specification):
    rigged = specification['rigged']
    mesh_class = unreal.SkeletalMesh if rigged else unreal.StaticMesh
    model_name = 'SK_Model' if rigged else 'SM_Model'
    clip_names = specification['clips']
    manager = unreal.InterchangeManager.get_interchange_manager_scripted()
    params = unreal.ImportAssetParameters()
    params.is_automated = True
    if not ASSETS.does_asset_exist(f"{folder}/{model_name}"):
        if not manager.import_asset(folder, unreal.InterchangeManager.create_source_data(str(source)), params):
            raise RuntimeError(f"Interchange failed for {source.name}")
    REGISTRY.scan_paths_synchronous([folder])
    assets = [entry.get_asset() for entry in REGISTRY.get_assets_by_path(folder, recursive=True)]
    meshes = [asset for asset in assets if isinstance(asset, mesh_class)]
    if len(meshes) != 1:
        raise RuntimeError(f"Expected one mesh in {folder}, got {len(meshes)}")
    mesh, = meshes

    def rename(asset, name):
        destination = f"{folder}/{name}"
        if asset.get_path_name().split(".")[0] != destination:
            if not ASSETS.rename_asset(asset.get_path_name(), destination):
                raise RuntimeError(f"Failed to rename {asset.get_name()} to {destination}")
        return unreal.load_asset(destination)

    mesh = rename(mesh, model_name)
    animations = [asset for asset in assets if isinstance(asset, unreal.AnimSequence)]
    clips = {}
    for name in clip_names:
        desired = f"A_{name}"
        candidates = (animations if len(clip_names) == len(animations) == 1 else
                      [a for a in animations if a.get_name().lower().endswith(name.lower())])
        clip = next((a for a in candidates if a.get_play_length() > .25), None)
        if clip:
            clips[name] = round(rename(clip, desired).get_play_length(), 3)
    if rigged:
        bounds = mesh.get_bounds()
        minimum, maximum = bounds.origin - bounds.box_extent, bounds.origin + bounds.box_extent
        slots = mesh.get_editor_property("materials")
    else:
        bounds = mesh.get_bounding_box()
        minimum, maximum = bounds.min, bounds.max
        slots = mesh.get_editor_property("static_materials")
    if maximum.z - minimum.z <= 1 or not any(slot.material_interface for slot in slots):
        raise RuntimeError(f"{source.name} has invalid bounds or no materials")
    missing = sorted(set(clip_names) - clips.keys())
    if missing:
        raise RuntimeError(f"Missing animations on {source.stem}: {missing}")
    if rigged and any(clip.get_editor_property("skeleton") != mesh.get_editor_property("skeleton")
                      for clip in (unreal.load_asset(f"{folder}/A_{name}") for name in clips)):
        raise RuntimeError(f"Animation skeleton differs from the imported mesh in {folder}")
    ASSETS.save_directory(folder)
    normalized_roots = normalize_imported_folder(folder) if rigged else 0
    legacy_model = f"{folder}/SM_Model"
    if specification.get("new_bones") and ASSETS.does_asset_exist(legacy_model):
        if not ASSETS.delete_asset(legacy_model):
            raise RuntimeError(f"Could not remove superseded generated static mesh {legacy_model}")
    return dict(mesh=mesh.get_path_name(), rigged=rigged, minimum=vec(minimum), maximum=vec(maximum),
                clips=clips, normalized_roots=normalized_roots, new_bones=specification.get("new_bones", []))


def main():
    report = {"characters": {}, "errors": {}}
    manifest = json.loads((STAGING / "manifest.json").read_text(encoding="utf-8"))
    for name, specification in manifest.items():
        faction = specification["faction"]
        source = STAGING / faction / f"{name}.glb"
        try:
            report["characters"][name] = import_character(source, f"{ROOT}/{faction}/{name}", specification)
            unreal.log(f"Scaleborn population imported {name}")
        except Exception:
            report["errors"][name] = traceback.format_exc()
            unreal.log_error(report["errors"][name])
    report["passed"] = len(report["characters"]) == len(manifest) == 49 and not report["errors"]
    (PROJECT / "Saved" / "world_population_import.json").write_text(json.dumps(report, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
