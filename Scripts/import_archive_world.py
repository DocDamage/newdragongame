"""Import the locally staged archive assets and bake the missing population clips in UE 5.9."""

import json
import os
from pathlib import Path
import runpy
import sys
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "Scripts"))
from import_world_population import import_character, vec
from archive_enemy_motion import COMBAT_CLIPS, MYSTIC, POSE_REFINEMENTS, QUICK, refine_grip_poses, signature_clips
from bind_archive_enemy_weapons import apply_grips


STAGING = PROJECT / "Saved/ArchiveWorldImport"
REPORT = PROJECT / "Saved/archive_world_import.json"
ROOT = "/Game/Scaleborn/World"
ASSETS = unreal.EditorAssetLibrary
REGISTRY = unreal.AssetRegistryHelpers.get_asset_registry()
MANAGER = unreal.InterchangeManager.get_interchange_manager_scripted()
BAKER = runpy.run_path(str(PROJECT / "Scripts/build_population_animations.py"))


def import_architecture(name):
    folder = f"{ROOT}/ArchiveArchitecture/{name}"
    path = f"{folder}/SM_{name}"
    if not ASSETS.does_asset_exist(path):
        source = MANAGER.create_source_data(str(STAGING / "Architecture" / f"{name}.glb"))
        params = unreal.ImportAssetParameters()
        params.is_automated = True
        if not MANAGER.import_asset(folder, source, params):
            raise RuntimeError(f"Interchange failed for {name}")
        REGISTRY.scan_paths_synchronous([folder])
        meshes = [item for item in REGISTRY.get_assets_by_path(folder, recursive=True)
                  if str(item.asset_class_path.asset_name) == "StaticMesh"]
        if len(meshes) != 1:
            raise RuntimeError(f"Expected one static mesh for {name}, found {len(meshes)}")
        asset = meshes[0]
        if str(asset.package_name) != path and not ASSETS.rename_asset(str(asset.package_name), path):
            raise RuntimeError(f"Could not set the mesh path for {name}")
    mesh = unreal.load_asset(path)
    bounds = mesh.get_bounding_box()
    span = bounds.max - bounds.min
    if min(span.to_tuple()) < .01:
        raise RuntimeError(f"Suspicious bounds for {name}: {span}")
    triangles = mesh.get_num_triangles(0)
    body = mesh.get_editor_property("body_setup")
    if body and triangles <= 120000:
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    if triangles > 120000:
        settings = mesh.get_editor_property("nanite_settings")
        if not settings.enabled:
            settings.enabled = True
            mesh.set_editor_property("nanite_settings", settings)
    for item in REGISTRY.get_assets_by_path(folder, recursive=True):
        if str(item.asset_class_path.asset_name) == "Texture2D":
            texture = item.get_asset()
            if max(texture.blueprint_get_size_x(), texture.blueprint_get_size_y()) > 2048:
                texture.set_editor_property("max_texture_size", 2048)
    if not ASSETS.save_directory(folder):
        raise RuntimeError(f"Could not save {folder}")
    return {"mesh": mesh.get_path_name(), "minimum_cm": vec(bounds.min), "maximum_cm": vec(bounds.max),
            "triangles": triangles}


def import_population(name, spec):
    faction = spec["faction"]
    folder = f"{ROOT}/Population/{faction}/{name}"
    result = import_character(STAGING / faction / f"{name}.glb", folder, spec)
    if not spec["world_ready"]:
        return result
    mesh = unreal.load_asset(f"{folder}/SK_Model")
    if faction == "Enemies":
        result["weapon_grips"] = apply_grips(name, mesh)
    idle = unreal.load_asset(f"{folder}/A_GatherIdle")
    rig = BAKER["Rig"](mesh, idle, use_reference_pose=name in POSE_REFINEMENTS)
    friendly = faction == "Villagers"
    additions = BAKER["resident_clips"](name) if friendly else BAKER["enemy_clips"](name)
    signatures = {} if friendly else signature_clips(name)
    if not friendly:
        additions.update(BAKER["VARIATIONS"]["enemy_variations"](name, name in QUICK, name in MYSTIC))
        additions.update(signatures)
        if "GatherReact" not in spec["clips"]:
            additions["React"] = (.39, [{}, {"spine": (-13, 6, -5), "head": (-9, 4, 0)}, {}])
    overrides = refine_grip_poses(name, additions) if not friendly else set()
    result["baked"] = {clip: BAKER["bake"](folder, rig, clip, *recipe)["seconds"] for clip, recipe in additions.items()
                       if clip in signatures or clip in overrides or f"Gather{clip}" not in spec["clips"]}
    states = ("Idle", "Walk", "Greet") if friendly else COMBAT_CLIPS
    verified = {}
    for state in states:
        choices = ("A_Walking", "A_GatherWalk") if state == "Walk" else (f"A_Gather{state}",)
        clip_name = next((choice for choice in choices if ASSETS.does_asset_exist(f"{folder}/{choice}")), None)
        if clip_name:
            clip = unreal.load_asset(f"{folder}/{clip_name}")
            if clip.get_editor_property("skeleton") == rig.skeleton and clip.get_play_length() > .25:
                verified[state] = clip_name
    result["gameplay_clips"] = verified
    missing = sorted(set(states) - verified.keys())
    if missing:
        raise RuntimeError(f"{name} lacks encounter clips: {missing}")
    return result


def main():
    manifest = json.loads((STAGING / "manifest.json").read_text(encoding="utf-8"))
    report = json.loads(REPORT.read_text(encoding="utf-8")) if REPORT.exists() else {
        "architecture": {}, "characters": {}, "errors": {}}
    mode = os.environ.get("SCALEBORN_ARCHIVE_IMPORT", "all")
    selected = set(filter(None, os.environ.get("SCALEBORN_ARCHIVE_NAMES", "").split(",")))
    groups = {"characters": list(manifest["characters"]), "architecture": manifest["architecture"]}
    for group, names in groups.items():
        if mode not in ("all", group):
            continue
        report[group] = {name: item for name, item in report[group].items() if name in names}
        for name in names:
            if selected and name not in selected:
                continue
            try:
                result = (import_population(name, manifest["characters"][name]) if group == "characters"
                          else import_architecture(name))
                report[group][name] = result
                report["errors"].pop(name, None)
                unreal.log(f"Scaleborn archive import saved {name}")
            except Exception:
                report["errors"][name] = traceback.format_exc()
                unreal.log_error(report["errors"][name])
            report["passed"] = all(len(report[k]) == len(v) for k, v in groups.items()) and not report["errors"]
            REPORT.write_text(json.dumps(report, indent=2), encoding="utf-8")
            unreal.SystemLibrary.collect_garbage()


if __name__ == "__main__":
    main()
