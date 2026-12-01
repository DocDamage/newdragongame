"""Rigidly bind scanned weapon geometry on the existing Unreal skeletal meshes."""

import json
import os
from pathlib import Path
import sys

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "Scripts"))
from archive_enemy_grips import WEAPON_BONES, weapon_bone


def copy_source(mesh):
    lod = unreal.GeometryScriptMeshReadLOD(lod_type=unreal.GeometryScriptLODType.SOURCE_MODEL, lod_index=0)
    options = unreal.GeometryScriptCopyMeshFromAssetOptions(apply_build_settings=False, request_tangents=True)
    dynamic, outcome = unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(mesh, unreal.DynamicMesh(), options, lod)
    if outcome != unreal.GeometryScriptOutcomePins.SUCCESS:
        raise RuntimeError(f"Could not read {mesh.get_path_name()}")
    return dynamic


def apply_grips(name, mesh, *, audit_only=False):
    if name not in WEAPON_BONES:
        return {}
    dynamic = copy_source(mesh)
    query, weights, lists = unreal.GeometryScript_MeshQueries, unreal.GeometryScript_BoneWeights, unreal.GeometryScript_List
    _, positions, has_gaps = query.get_all_vertex_positions(dynamic, False)
    if has_gaps:
        raise RuntimeError(f"Unexpected gaps in {name}'s source vertices")
    positions = lists.convert_vector_list_to_array(positions)
    bottom = min(point.z for point in positions)
    height = max(point.z for point in positions) - bottom
    if height <= 1.e-4:
        raise RuntimeError(f"Invalid source height for {name}")

    bones = {}
    for bone in WEAPON_BONES[name]:
        for label in (bone, f"mixamorig_{bone}", f"mixamorig:{bone}"):
            _, valid, index = weights.get_bone_index(dynamic, label)
            if valid:
                bones[bone] = unreal.GeometryScriptBoneWeight(bone_index=index, weight=1.0)
                break
        else:
            raise RuntimeError(f"No {bone} bone on {name}")
    totals = {key: {"vertices": 0, "already_rigid": 0, "rebound": 0} for key in bones}
    for vertex, point in enumerate(positions):
        # UE maps the glTF axes to X, Z, Y in the imported source model.
        key = weapon_bone(name, point.x / height, (point.z - bottom) / height, point.y / height)
        if key is None:
            continue
        data, target = totals[key], bones[key]
        _, bone_weights, valid = weights.get_vertex_bone_weights(dynamic, vertex)
        if not valid:
            raise RuntimeError(f"No skin weights on {name} vertex {vertex}")
        data["vertices"] += 1
        if len(bone_weights) == 1 and bone_weights[0].bone_index == target.bone_index and bone_weights[0].weight > .9999:
            data["already_rigid"] += 1
        elif not audit_only:
            _, valid = weights.set_vertex_bone_weights(dynamic, vertex, [target])
            if not valid:
                raise RuntimeError(f"Could not rebind {name} vertex {vertex}")
            data["rebound"] += 1

    if min(item["vertices"] for item in totals.values()) < 32:
        raise RuntimeError(f"Missing weapon geometry on {name}: {totals}")
    if any(item["rebound"] for item in totals.values()):
        options = unreal.GeometryScriptCopyMeshToAssetOptions(emit_transaction=False, use_original_vertex_order=True)
        _, outcome = unreal.GeometryScript_AssetUtils.copy_mesh_to_skeletal_mesh(
            dynamic, mesh, options, unreal.GeometryScriptMeshWriteLOD(lod_index=0))
        if outcome != unreal.GeometryScriptOutcomePins.SUCCESS or not unreal.EditorAssetLibrary.save_loaded_asset(mesh):
            raise RuntimeError(f"Could not save the grip weights for {name}")
    return totals


if __name__ == "__main__":
    audit_only = os.environ.get("SCALEBORN_GRIP_AUDIT_ONLY") == "1"
    report = {}
    for name in WEAPON_BONES:
        path = f"/Game/Scaleborn/World/Population/Enemies/{name}/SK_Model"
        mesh = unreal.load_asset(path)
        if not mesh:
            raise RuntimeError(f"Import the archive mesh at {path} first")
        report[name] = apply_grips(name, mesh, audit_only=audit_only)
        unreal.log(f"ARCHIVE_WEAPON_GRIP {name}: {report[name]}")
    filename = "archive_weapon_grips_audit.json" if audit_only else "archive_weapon_grips_binding.json"
    (PROJECT / "Saved" / filename).write_text(json.dumps(report, indent=2), encoding="utf-8")
    if audit_only:
        incomplete = [f"{name}/{bone}" for name, grips in report.items() for bone, counts in grips.items()
                      if counts["already_rigid"] != counts["vertices"]]
        if incomplete:
            raise RuntimeError(f"Incomplete weapon skin weights: {', '.join(incomplete)}")
