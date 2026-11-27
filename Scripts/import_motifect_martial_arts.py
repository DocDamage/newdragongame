"""Retarget the full Motifect Martial Arts pack in a staging Unreal project.

Run as an Unreal Editor Python commandlet. Set SCALEBORN_MOTIFECT_FBX_DIR to
the output from prepare_motifect_martial_arts.py and launch with
-ExecCmds="Interchange.FeatureFlags.Import.FBX 0" to use the legacy FBX importer.
Publish Fab/MotifectMartialArts and the updated Fab catalog after verification.
"""

import json
import os
import runpy
from collections import Counter
from pathlib import Path

import unreal


base = runpy.run_path(str(Path(__file__).with_name("build_rider_animations.py")))
assets = unreal.EditorAssetLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
source_folder = "/Game/MotifectMartialArtsSource"


def import_fbx(file, skeleton=None):
    folder = source_folder + ("/Clips" if skeleton else "")
    task = unreal.AssetImportTask()
    task.set_editor_properties(dict(filename=str(file), destination_path=folder, destination_name=file.stem,
                                    automated=True, replace_existing=False, save=True))
    options = unreal.FbxImportUI()
    options.set_editor_properties(dict(
        automated_import_should_detect_type=False,
        mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION if skeleton else unreal.FBXImportType.FBXIT_SKELETAL_MESH,
        import_as_skeletal=True, import_mesh=not skeleton, import_animations=bool(skeleton),
        import_materials=False, import_textures=False, skeleton=skeleton,
    ))
    if not skeleton:
        # The legacy importer retains Blender's unitless scene scale on the skinned bind pose.
        # Animation-only imports already read the centimeter translations at their authored size.
        options.skeletal_mesh_import_data.set_editor_property("import_uniform_scale", 0.01)
    task.set_editor_property("options", options)
    asset_tools.import_asset_tasks([task])
    cls = unreal.AnimSequence if skeleton else unreal.SkeletalMesh
    result = next((item for item in task.get_objects() if isinstance(item, cls)), None)
    if not result:
        raise RuntimeError(f"Could not import {file.name} as {cls.__name__}")
    return result


def get_or_create(name, cls, factory):
    path = f"{source_folder}/{name}"
    return base["require_asset"](path) if assets.does_asset_exist(path) else asset_tools.create_asset(name, source_folder, cls, factory)


def chain_definitions():
    yield "Spine", ("Spine1", "Chest"), ("spine_01", "spine_05")
    yield "Neck", ("Neck1", "Neck2"), ("neck_01", "neck_02")
    yield "Head", ("Head", "Head"), ("head", "head")
    for side, suffix in (("Left", "l"), ("Right", "r")):
        yield side + "Clavicle", (side + "Shoulder", side + "Shoulder"), (f"clavicle_{suffix}", f"clavicle_{suffix}")
        yield side + "Arm", (side + "Arm", side + "Hand"), (f"upperarm_{suffix}", f"hand_{suffix}")
        yield side + "Leg", (side + "Leg", side + "Foot"), (f"thigh_{suffix}", f"foot_{suffix}")
        yield side + "Toe", (side + "ToeBase", side + "ToeBase"), (f"ball_{suffix}", f"ball_{suffix}")
        for digit in ("Thumb", "Index", "Middle", "Ring", "Pinky"):
            name = digit.lower()
            end = 3 if digit == "Thumb" else 4
            start = 1 if digit == "Thumb" else 2
            yield side + digit, (f"{side}Hand{digit}{start}", f"{side}Hand{digit}{end}"), (f"{name}_01_{suffix}", f"{name}_03_{suffix}")


def make_rig(name, mesh, pelvis, chain_index):
    rig = get_or_create(name, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    controller = unreal.IKRigController.get_controller(rig)
    if not controller.set_skeletal_mesh(mesh) or not controller.set_retarget_root(pelvis):
        raise RuntimeError(f"Could not set up {name}")
    if not controller.set_root_motion_bone("root"):
        raise RuntimeError(f"Could not set a root motion bone for {name}")
    existing = {str(chain.get_editor_property("chain_name")) for chain in controller.get_retarget_chains()}
    for chain, source_bones, target_bones in chain_definitions():
        if chain not in existing:
            start, end = (source_bones, target_bones)[chain_index]
            controller.add_retarget_chain(chain, start, end, "None")
    assets.save_loaded_asset(rig, False)
    return rig


def main():
    folder = Path(os.environ["SCALEBORN_MOTIFECT_FBX_DIR"])
    files = sorted(file for file in folder.glob("*.fbx") if file.name != "SK_MotifectSource.fbx")
    if len(files) != 40:
        raise RuntimeError(f"Expected 40 Motifect animation files, found {len(files)}")
    registry = base["registry"]
    registry.wait_for_completion()
    load = base["require_asset"]
    target = load(base["RIDER_MESH"])
    skeleton = target.get_editor_property("skeleton")
    source_path = source_folder + "/SK_MotifectSource"
    source = load(source_path) if assets.does_asset_exist(source_path) else import_fbx(folder / "SK_MotifectSource.fbx")
    source_skeleton = source.get_editor_property("skeleton")
    if not source_skeleton or not assets.save_loaded_asset(source_skeleton, False):
        raise RuntimeError("Could not save the Motifect source skeleton")
    poses = unreal.AnimPoseExtensions
    ref_pose = poses.get_reference_pose(source_skeleton)
    hips = poses.get_bone_pose(ref_pose, "Hips", unreal.AnimPoseSpaces.WORLD).translation
    if not 95.0 <= hips.z <= 105.0:
        raise RuntimeError(f"The source bind pose has an unexpected pelvis height: {hips.z} cm")
    items = []
    for file in files:
        package = f"{source_folder}/Clips/{file.stem}"
        clip = load(package) if assets.does_asset_exist(package) else import_fbx(file, source_skeleton)
        items.append(assets.find_asset_data(clip.get_path_name()))
    source_rig = make_rig("IK_MotifectSource", source, "Hips", 0)
    target_rig = make_rig("IK_MotifectScarlett", target, "pelvis", 1)
    donor = get_or_create("RTG_MotifectScarlett", unreal.IKRetargeter, unreal.IKRetargetFactory())
    controller = unreal.IKRetargeterController.get_controller(donor)
    controller.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
    controller.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, target_rig)
    controller.add_default_ops()
    controller.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
    controller.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    assets.save_loaded_asset(donor, False)
    result = base["retarget"]("MotifectMartialArts", items, target, output=base["MOTIFECT_FOLDER"],
                              source_mesh=source.get_path_name(), donor=donor.get_path_name())
    animation = unreal.AnimationLibrary
    for clip in result.values():
        animation.set_root_motion_enabled(clip, True)
        animation.set_root_motion_lock_type(clip, unreal.RootMotionRootLock.REF_POSE)
        if not assets.save_loaded_asset(clip, False):
            raise RuntimeError(f"Could not save {clip.get_name()}")
    pack = base["motifect_clips"](skeleton)
    if set(pack) != {base["MOTIFECT_PREFIX"] + file.stem for file in files}:
        raise RuntimeError("The Motifect catalog does not match the downloaded clip set")
    library = base["get_or_create_library"](base["FAB_LIBRARY"])
    clips = {str(key): value for key, value in library.get_editor_property("clips").items()}
    clips.update(pack)
    library.set_editor_property("clips", clips)
    if not assets.save_loaded_asset(library, False):
        raise RuntimeError("Could not save the Fab animation library")

    base_clips = load(base["BASE_LIBRARY"]).get_editor_property("clips")
    counts = Counter()
    base["add_group_counts"](counts, base_clips)
    base["add_group_counts"](counts, clips)
    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    (saved / "rider_animation_library.json").write_text(json.dumps({"count": len(base_clips) + len(clips), "groups": counts}, indent=2))
    (saved / "motifect_martial_arts_import.json").write_text(json.dumps({
        "count": len(pack), "clips": {key: {"asset": value.get_path_name(), "seconds": value.get_play_length()}
                                     for key, value in pack.items()},
    }, indent=2))
    unreal.log(f"MOTIFECT imported {len(pack)} sequences onto Scarlett")


if __name__ == "__main__":
    main()
