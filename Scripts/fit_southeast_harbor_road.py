"""Audit or serialize the exact nine-panel road refit in the full Unreal Editor."""

import json
from functools import cache
import os
from pathlib import Path
import shutil
from statistics import median
import sys
import traceback

import unreal


sys.path.insert(0, str(Path(__file__).resolve().parent))
import southeast_harbor_road_fit as fit


def serialized_pose(pose):
    position, rotation, scale = pose
    return {"position_cm": fit.xyz(position), "rotation_deg": [rotation.pitch, rotation.yaw, rotation.roll],
            "scale": fit.xyz(scale)}


def present_pose(data):
    pitch, yaw, roll = data["rotation_deg"]
    return fit.pose_transform(unreal.Vector(*data["position_cm"]), unreal.Rotator(pitch=pitch, yaw=yaw, roll=roll),
                              unreal.Vector(*data["scale"]))


class LiftedSurface:
    def __init__(self, surface, offset):
        self.surface = surface
        self.offset = offset

    def top(self, x, y):
        height = self.surface.top(x, y)
        return None if height is None else height + self.offset


def protected_actor_poses(actors, chosen_paths):
    poses = {}
    for actor in actors:
        path = actor.get_path_name()
        if path in chosen_paths:
            continue
        transform = actor.get_actor_transform()
        quaternion = transform.rotation
        poses[path] = (*fit.xyz(transform.translation), quaternion.x, quaternion.y, quaternion.z, quaternion.w,
                       *fit.xyz(transform.scale3d))
    return poses


def audit_fit(project, chosen, origin):
    rows = fit.recipe()
    ground, terrain_front = fit.owner5_ground(project, origin)
    ground = cache(ground)
    asset = chosen[0].static_mesh_component.static_mesh
    material = fit.material_provenance(chosen[0].static_mesh_component.get_material(0))
    front_sign = 0 if material["two_sided"] else terrain_front
    geometry = fit.render_mesh(asset)
    bounds = asset.get_bounding_box()
    planes = [fit.terrain_plane(ground, center, yaw, spacing) for _, _, center, yaw, spacing in rows]
    stock_poses = [(actor.get_actor_location(), actor.get_actor_rotation(), actor.get_actor_scale3d()) for actor in chosen]
    stock_surfaces = [fit.panel_surface(geometry, pose, front_sign) for pose in stock_poses]
    old_panels = fit.check_panels(ground, stock_surfaces)
    old_seams = fit.check_junctions(ground, stock_surfaces)
    old_reveals = [sample["reveal_cm"] for panel in old_panels for sample in panel["samples"] if sample["reveal_cm"] is not None]
    trials = []
    best = None
    # Actual LOD0 faces in the incoming edge of the six harbor pieces need a slight
    # length change. The Arena Approach leg keeps all three original dimensions.
    for harbor_length in (fit.ORIGINAL_LENGTH, 394.5, 394., 390.):
        lengths = [harbor_length if leg == 1 else fit.ORIGINAL_LENGTH for leg, *_ in rows]
        poses = [fit.panel_pose(bounds, actor.get_actor_scale3d(), center, yaw, plane, length, 0.)
                 for actor, (_, _, center, yaw, _), plane, length in zip(chosen, rows, planes, lengths)]
        surfaces = [fit.panel_surface(geometry, pose, front_sign) for pose in poses]
        raw_panels = fit.check_panels(ground, surfaces)
        raw_heights = [[sample["reveal_cm"] for sample in panel["samples"] if sample["reveal_cm"] is not None] for panel in raw_panels]
        # Small rotations follow the ground. Center each stone envelope using actual mesh faces.
        for target in (7.75, 8., 8.5, 9., 9.5, 9.75, 10.25):
            for stagger in (0., .5, 1.5):
                shifts = [target - median(gaps) + (stagger if index % 2 else -stagger) for index, gaps in enumerate(raw_heights)]
                assert all(abs(delta) < 30. for delta in shifts)

                trial_surfaces = [LiftedSurface(surface, dz) for surface, dz in zip(surfaces, shifts)]
                panels = fit.check_panels(ground, trial_surfaces)
                seams = fit.check_junctions(ground, trial_surfaces)
                score = fit.quality(panels, seams)
                trials.append({"harbor_length_cm": harbor_length, "arena_length_cm": fit.ORIGINAL_LENGTH,
                               "median_reveal_target_cm": target, "stagger_cm": stagger, **score})
                # Preserve the stock proportions if they meet the same seam limits.
                reduction = sum(fit.ORIGINAL_LENGTH - length for length in lengths)
                rank = (not score["qualified"], reduction if score["qualified"] else 0.,
                        score["max_center_gap_cm"], score["max_interior_gap_cm"],
                        score["max_near_coplanar_run_cm"], score["max_neighboring_reveal_change_cm"],
                        reduction, score["max_panel_reveal_cm"])
                if best is None or rank < best[0]:
                    results = [serialized_pose((position + unreal.Vector(0., 0., shift), rotation, scale))
                               for (position, rotation, scale), shift in zip(poses, shifts)]
                    best = (rank, {"trial": trials[-1], "lengths_cm": lengths, "poses": dict(zip(fit.TILE_NAMES, results)),
                                   "panels": panels, "seams": seams})
    return {"terrain_planes": [list(plane) for plane in planes], "trials": trials, "chosen": best[1],
            "original_stone_sample_count": len(old_reveals), "original_stone_reveal_range_cm": [min(old_reveals), max(old_reveals)],
            "original_seam_overlap_sampled_cm": [[lane["both_meshes_present_sampled_cm"] for lane in seam["lanes"]]
                                                 for seam in old_seams],
            "material": material, "upward_render_winding_sign": terrain_front,
            "visibility_scope": "vertical views of opaque LOD0 faces above ground, excluding shaded appearance and lateral sightlines"}


def run(report):
    project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
    receipt = Path(os.environ["SCALEBORN_HARBOR_ROAD_REPORT"]).resolve()
    apply_from = os.getenv("SCALEBORN_HARBOR_ROAD_AUDIT")
    report.update(operation="Apply" if apply_from else "Audit", passed=False)
    map_file = fit.package_path(project, fit.MAP)
    before = fit.digest(map_file)
    report["map_before_sha256"] = before
    assert before == os.environ["SCALEBORN_HARBOR_ROAD_MAP_SHA256"]
    sources = {asset: fit.digest(fit.package_path(project, asset)) for asset in (fit.PAVING, fit.MATERIAL, fit.MATERIAL_PARENT, fit.TERRAIN)}
    sources["Shoreline.bin"] = fit.digest(project / "Content/Scaleborn/World/ReferenceCoast/Shoreline.bin")
    report["source_sha256"] = sources
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    assert levels.load_level(fit.MAP), fit.MAP
    scene_actors = actors.get_all_level_actors()
    _, chosen = fit.paving_at(scene_actors, unreal.Vector(), expect_original=True)
    report["original_panels"] = [fit.actor_state(actor) for actor in chosen]
    report["fit"] = audit_fit(project, chosen, fit.southeast_origin())
    design = report["fit"]["chosen"]
    report["qualified"] = design["trial"]["qualified"]
    if apply_from:
        previous = json.loads(Path(apply_from).read_text(encoding="utf-8"))
        assert previous["operation"] == "Audit" and previous["passed"] and previous["qualified"] and report["qualified"]
        assert previous["map_before_sha256"] == before == previous["map_after_sha256"]
        assert previous["source_sha256"] == sources and previous["fit"]["chosen"] == design
        assert previous["fit"]["material"] == report["fit"]["material"]
        originals = {actor: actor.get_actor_transform() for actor in chosen}
        chosen_paths = {actor.get_path_name() for actor in chosen}
        protected = protected_actor_poses(scene_actors, chosen_paths)
        report["protected_actor_count"] = len(protected)
        backup = receipt.parent / "AssemblyOriginals" / f"{map_file.stem}-{before}.umap"
        backup.parent.mkdir(exist_ok=True)
        if not backup.exists():
            shutil.copy2(map_file, backup)
        assert fit.digest(backup) == before
        report["backup"] = str(backup)
        try:
            for actor in chosen:
                assert actors.set_actor_transform(actor, present_pose(design["poses"][actor.get_name()])), actor.get_name()
            current_actors = actors.get_all_level_actors()
            fit.paving_at(current_actors, unreal.Vector(), expect_original=False)
            current = protected_actor_poses(current_actors, chosen_paths)
            if protected != current:
                report["unexpected_protected_actor_changes"] = [
                    {"path": path, "before": protected.get(path), "after": current.get(path)}
                    for path in sorted(protected.keys() | current.keys()) if protected.get(path) != current.get(path)]
                raise RuntimeError("An actor outside the road fit changed before save")
            report["installed_panels"] = [fit.actor_state(actor) for actor in chosen]
            for old, new in zip(report["original_panels"], report["installed_panels"]):
                assert all(old[key] == new[key] for key in ("name", "label", "mesh", "materials", "collision", "tags"))
                expected = design["poses"][new["name"]]
                assert all(abs(a - b) < .005 for key in ("position_cm", "rotation_deg", "scale")
                           for a, b in zip(new[key], expected[key])), new["name"]
            assert fit.digest(map_file) == before and levels.save_current_level(), fit.MAP
        except Exception:
            for actor, original in originals.items():
                actors.set_actor_transform(actor, original)
            raise
    report["map_after_sha256"] = fit.digest(map_file)
    assert (report["map_after_sha256"] != before) == bool(apply_from)
    report["passed"] = True


def main():
    result = {}
    report_path = Path(os.environ["SCALEBORN_HARBOR_ROAD_REPORT"])
    assert not report_path.exists(), report_path
    try:
        run(result)
    except Exception:
        result["error"] = traceback.format_exc()
        unreal.log_error(result["error"])
    result["finished"] = True
    report_path.write_text(json.dumps(result, indent=2), encoding="utf-8")
    unreal.SystemLibrary.quit_editor()


main()
