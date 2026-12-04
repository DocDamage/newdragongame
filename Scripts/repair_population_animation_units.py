"""Normalize oversized root tracks on the surveyed imported population meshes."""

import json
import os
from pathlib import Path
from shutil import copy2

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
REPORT = PROJECT / "Saved/PlanVerification/population_animation_units.json"
ARCHIVE = REPORT.parent / "PopulationAnimationOriginals"
ASSETS = unreal.EditorAssetLibrary
POSES = unreal.AnimPoseExtensions
ROOT = "/Game/Scaleborn/World/Population/"
SURVEYED_FOLDERS = (
    "Villagers/Shepherd_Rigged",
    "Enemies/Orc_Raider",
    "Villagers/Village_Elder_Rigged",
    "Enemies/Frost_Giant_Rigged",
    "Villagers/Peasant_Woman_Rigged",
    "Enemies/Bearded_Giant_Rigged",
    "Villagers/Hooded_Time_Keeper_Rigged",
    "Villagers/Time_Executioner_Rigged",
)


def peak_bone_span(clip, options):
    peak = 0.0
    for step in range(13):
        time = clip.get_play_length() * step / 12
        pose = POSES.get_anim_pose_at_time(clip, time, options)
        coordinates = [POSES.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation.to_tuple()
                       for bone in POSES.get_bone_names(pose)]
        assert coordinates, clip.get_path_name()
        peak = max(peak, *(max(axis) - min(axis) for axis in zip(*coordinates)))
    return peak


def inspect(folder, findings):
    mesh = ASSETS.load_asset(folder + "/SK_Model")
    assert isinstance(mesh, unreal.SkeletalMesh), folder
    height = mesh.get_bounds().box_extent.z * 2
    skeleton = mesh.get_editor_property("skeleton")
    reference = POSES.get_reference_pose(skeleton)
    root = POSES.get_bone_names(reference)[0]
    reference_scale = POSES.get_bone_pose(reference, root, unreal.AnimPoseSpaces.LOCAL).scale3d
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh)
    source_options = unreal.AnimPoseEvaluationOptions(
        optional_skeletal_mesh=mesh, evaluation_type=unreal.AnimDataEvalType.SOURCE, should_retarget=False)
    pending = []
    for package in ASSETS.list_assets(folder, recursive=False, include_folder=False):
        if not package.rsplit("/", 1)[-1].startswith("A_"):
            continue
        asset = ASSETS.load_asset(package)
        if not isinstance(asset, unreal.AnimSequence) or asset.get_editor_property("skeleton") != skeleton:
            continue
        peak = peak_bone_span(asset, options)
        row = {"clip": asset.get_path_name(), "root": str(root), "mesh_height": height,
               "reference_root_scale": reference_scale.to_tuple(), "peak_bone_span_before": peak}
        findings.append(row)
        if peak <= height * 20:
            continue

        # Limit writes to the measured small imported rigs with an approximately uniform unit error.
        assert 1 <= height < 5 and str(root) == "Hips", f"Unreviewed oversized rig: {row}"
        model = asset.get_editor_property("data_model_interface")
        assert root in model.get_bone_track_names(), f"Missing root track: {row}"
        frames = model.get_number_of_keys()
        assert frames >= 2 and min(reference_scale.to_tuple()) > 0, row
        source = [POSES.get_bone_pose(POSES.get_anim_pose_at_frame(asset, frame, source_options),
                                      root, unreal.AnimPoseSpaces.LOCAL) for frame in range(frames)]
        first_scale = source[0].scale3d.to_tuple()
        axes = [value / target for value, target in zip(first_scale, reference_scale.to_tuple())]
        assert min(axes) > 60 and max(axes) < 150 and max(axes) / min(axes) < 1.02, (row, axes)
        factor = 3 / sum(axes)
        assert .2 < peak * factor / height < 2.5, (row, factor)
        assert .2 < source[0].translation.length() * factor / height < 2.5, (row, source[0].translation)
        positions = [frame.translation * factor for frame in source]
        rotations = [frame.rotation for frame in source]
        scales = [frame.scale3d * factor for frame in source]
        row["root_scale_before"] = first_scale
        row["unit_factor"] = factor
        pending.append((asset, root, options, row, (positions, rotations, scales)))
    return pending


def apply_pending(pending):
    for asset, root, options, row, keys in pending:
        relative = Path(row["clip"].split(".", 1)[0].removeprefix("/Game/") + ".uasset")
        backup = ARCHIVE / relative
        backup.parent.mkdir(parents=True, exist_ok=True)
        if not backup.exists():
            copy2(PROJECT / "Content" / relative, backup)
        controller = asset.get_editor_property("controller")
        controller.open_bracket("Normalize the imported root units", False)
        try:
            assert controller.set_bone_track_keys(root, *keys, False), row
        finally:
            controller.close_bracket(False)
        peak = peak_bone_span(asset, options)
        assert .2 < peak / row["mesh_height"] < 2.5, (row, peak)
        assert ASSETS.save_loaded_asset(asset, False), row
        row["peak_bone_span_after"] = peak


def normalize_imported_folder(folder):
    if folder.removeprefix(ROOT) not in SURVEYED_FOLDERS:
        return 0
    pending = inspect(folder, [])
    apply_pending(pending)
    return len(pending)


def run():
    apply = os.getenv("SCALEBORN_APPLY_POPULATION_UNIT_REPAIR") == "1"
    folders = os.getenv("SCALEBORN_POPULATION_UNIT_FOLDERS", ",".join(SURVEYED_FOLDERS)).split(",")
    assert all(name.startswith(("Villagers/", "Enemies/")) and ".." not in name for name in folders), folders
    evidence = []
    pending = []
    for folder in folders:
        pending.extend(inspect(ROOT + folder, evidence))
    REPORT.parent.mkdir(parents=True, exist_ok=True)
    try:
        if apply:
            apply_pending(pending)
            unreal.log(f"Normalized {len(pending)} of {len(evidence)} clip roots and preserved the original packages.")
        else:
            unreal.log(f"Audited {len(evidence)} population clips. Matched {len(pending)} oversized root tracks.")
    finally:
        REPORT.write_text(json.dumps(evidence, indent=2), encoding="utf-8")


if __name__ in ("__main__", "<run_path>"):
    try:
        run()
    finally:
        unreal.SystemLibrary.quit_editor()
