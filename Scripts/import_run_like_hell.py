"""Import and retarget the prepared Run Like Hell cycle to Scarlett."""
import json
from pathlib import Path
import runpy
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
BUILD = runpy.run_path(str(PROJECT / "Scripts/build_rider_animations.py"))
SOURCE = "/Game/ScalebornAnimationSources/RunLikeHell"
DEST = f"{BUILD['OUTPUT']}/Retargeted/RunLikeHell"
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def import_fbx(name, skeleton=None, *, destination=SOURCE, staging="RunLikeHellImport", replace=False):
    path = f"{destination}/{name}"
    if not replace and ASSETS.does_asset_exist(path):
        return BUILD["require_asset"](path)
    filename = PROJECT / "Saved" / staging / f"{name}.fbx"
    options = unreal.FbxImportUI()
    options.set_editor_properties(dict(
        automated_import_should_detect_type=False,
        mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION if skeleton else unreal.FBXImportType.FBXIT_SKELETAL_MESH,
        import_as_skeletal=True, import_mesh=not skeleton, import_animations=bool(skeleton),
        import_materials=False, import_textures=False, skeleton=skeleton,
        create_physics_asset=False,
    ))
    if skeleton:
        options.anim_sequence_import_data.set_editor_property("use_default_sample_rate", True)
    task = unreal.AssetImportTask()
    task.set_editor_properties(dict(filename=str(filename), destination_path=destination, destination_name=name,
                                    automated=True, save=True, replace_existing=replace, options=options))
    TOOLS.import_asset_tasks([task])
    asset_type = unreal.AnimSequence if skeleton else unreal.SkeletalMesh
    result = next((obj for obj in task.get_objects() if isinstance(obj, asset_type)), None)
    if not result:
        raise RuntimeError(f"Could not import {filename}")
    return result


def create_or_load(name, asset_type, factory, *, destination=SOURCE):
    path = f"{destination}/{name}"
    return BUILD["require_asset"](path) if ASSETS.does_asset_exist(path) else TOOLS.create_asset(
        name, destination, asset_type, factory)


def chain_pairs():
    yield "Spine", ("Spine", "Spine3"), ("spine_01", "spine_05")
    yield "Neck", ("Neck", "Neck1"), ("neck_01", "neck_02")
    yield "Head", ("Head", "Head"), ("head", "head")
    for side, suffix in (("Left", "l"), ("Right", "r")):
        yield side + "Clavicle", (side + "Shoulder",)*2, (f"clavicle_{suffix}",)*2
        yield side + "Arm", (side + "Arm", side + "Hand"), (f"upperarm_{suffix}", f"hand_{suffix}")
        yield side + "Leg", (side + "UpLeg", side + "Foot"), (f"thigh_{suffix}", f"foot_{suffix}")
        yield side + "Toe", (side + "ToeBase",)*2, (f"ball_{suffix}",)*2


def create_rig(name, mesh, pelvis, target=False, *, destination=SOURCE, pairs=chain_pairs, root="root"):
    rig = create_or_load(name, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory(), destination=destination)
    controller = unreal.IKRigController.get_controller(rig)
    if not controller.set_skeletal_mesh(mesh) or not controller.set_retarget_root(pelvis):
        raise RuntimeError(f"Could not set up {name}")
    if not controller.set_root_motion_bone(root):
        raise RuntimeError(f"Could not find the root for {name}")
    existing = {str(chain.get_editor_property("chain_name")) for chain in controller.get_retarget_chains()}
    for chain, source, target_bones in pairs():
        if chain not in existing:
            controller.add_retarget_chain(chain, *(target_bones if target else source), "None")
    ASSETS.save_loaded_asset(rig, False)
    return rig


def run():
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    source = import_fbx("SK_RunLikeHellSource")
    skeleton = source.get_editor_property("skeleton")
    original = import_fbx("RunLikeHellSource", skeleton)
    target = BUILD["require_asset"](BUILD["RIDER_MESH"])
    donor = create_or_load("RTG_RunLikeHell", unreal.IKRetargeter, unreal.IKRetargetFactory())
    controller = unreal.IKRetargeterController.get_controller(donor)
    controller.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, create_rig("IK_RunSource", source, "Hips"))
    controller.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, create_rig("IK_RunScarlett", target, "pelvis", True))
    controller.add_default_ops()
    controller.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
    controller.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    ASSETS.save_loaded_asset(donor, False)
    item = ASSETS.find_asset_data(original.get_path_name())
    results = BUILD["retarget"]("RunLikeHell", [item], target, output=DEST,
                                source_mesh=source.get_path_name(), donor=donor.get_path_name())
    raw = results[str(item.package_name)]
    poses = unreal.AnimPoseExtensions
    # FBX root reference and animation differ by the source rig's Y-up conversion.
    # Rotate the sampled whole pose at the root before locking it in place.
    correction = unreal.Transform()
    correction.rotation = unreal.Rotator(roll=90.0).quaternion()
    # Keep the upper body driving forward in Scarlett's reference facing.
    lean = unreal.Transform()
    lean.rotation = unreal.Rotator(roll=47.0).quaternion()
    bones = set(raw.get_editor_property("data_model_interface").get_bone_track_names())

    def align_root(pose):
        local = {bone: poses.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL)
                 for bone in poses.get_bone_names(pose) if bone in bones}
        root = next(bone for bone in local if str(bone) == "root")
        compose = unreal.MathLibrary.compose_transforms
        local[root] = compose(local[root], correction)
        spine = next(bone for bone in local if str(bone) == "spine_01")
        hips = compose(poses.get_bone_pose(pose, "pelvis", unreal.AnimPoseSpaces.WORLD), correction)
        spine_world = compose(local[spine], hips)
        spine_world.rotation = compose(spine_world, lean).rotation
        local[spine] = unreal.MathLibrary.make_relative_transform(spine_world, hips)
        return local

    bake = runpy.run_path(str(PROJECT / "Scripts/build_motifect_combat.py"))["make_segment"]
    clip = bake("RunLikeHell", DEST, raw.get_name(), 0, round(raw.get_play_length() * 30), 0, target,
                output=DEST, sample_local=align_root, root_motion=False)
    unreal.AnimationLibrary.set_root_motion_enabled(clip, False)
    unreal.AnimationLibrary.set_root_motion_lock_type(clip, unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
    unreal.AnimationLibrary.set_is_root_motion_lock_forced(clip, True)
    ASSETS.save_loaded_asset(clip, False)

    library = BUILD["get_or_create_library"](BUILD["WEAPON_LIBRARY"])
    catalog = {str(key): value for key, value in library.get_editor_property("clips").items()}
    catalog["Locomotion/RunLikeHell"] = clip
    library.set_editor_property("clips", catalog)
    if not ASSETS.save_loaded_asset(library, False):
        raise RuntimeError("Could not save the Run Like Hell entry")

    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=target)
    samples = []
    for i in range(round(clip.get_play_length() * 30) + 1):
        pose = poses.get_anim_pose_at_time(clip, min(clip.get_play_length(), i / 30), options)
        pos = lambda name: poses.get_bone_pose(pose, name, unreal.AnimPoseSpaces.WORLD).translation
        hips, head, left, right = (pos(n) for n in ("pelvis", "head", "foot_l", "foot_r"))
        samples.append([[round(a.x, 1), round(a.y, 1), round(a.z, 1)] for a in (hips, head, left, right)])
    def reference_vectors(animation):
        pose = poses.get_anim_pose_at_time(animation, 0, options)
        pos = lambda name: poses.get_bone_pose(pose, name, unreal.AnimPoseSpaces.WORLD).translation
        hips, head, foot, toe, right, left_shoulder, right_shoulder = (pos(n) for n in (
            "pelvis", "head", "foot_l", "ball_l", "foot_r", "upperarm_l", "upperarm_r"))
        return [[round(v.x, 1), round(v.y, 1), round(v.z, 1)] for v in (
            hips, head - hips, toe - foot, right - foot, right_shoulder-left_shoulder)]

    sprint = BUILD["require_asset"]("/Game/Scaleborn/Rider/Fab/Paragon/SprintLoop")
    run_reference = reference_vectors(clip)
    if run_reference[0][2] < 65 or run_reference[1][1] < 15 or run_reference[1][2] < 30:
        raise RuntimeError(f"Run Like Hell is not upright and leaning forward: {run_reference[:2]}")
    return {"asset": clip.get_path_name(), "seconds": clip.get_play_length(), "reference_run": run_reference, "reference_sprint": reference_vectors(sprint),
            "hips_head_left_right": samples}


if __name__ == "__main__":
    try:
        report = run()
        unreal.log("SCALEBORN RUN LIKE HELL IMPORT PASS")
    except Exception:
        report = {"error": traceback.format_exc()}
        unreal.log_error(report["error"])
    finally:
        (PROJECT / "Saved" / "run_like_hell_import.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        unreal.SystemLibrary.quit_editor()
