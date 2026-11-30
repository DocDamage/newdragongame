"""Import selected standalone sword moves from the local FBXs in Unreal Editor."""

import os
from pathlib import Path
import runpy

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
FBX = Path(os.environ.get("SCALEBORN_KATANA_FBX", PROJECT.parent / "new animations/katana animations"))
SOURCE = "/Game/ScalebornAnimationSources/LocalKatana"
DEST = "/Game/Scaleborn/Rider/Fab/Katana"
RIGS = f"{SOURCE}/Rigs"
TOOLS = runpy.run_path(str(PROJECT / "Scripts/build_executions.py"))
LIBRARY = TOOLS["BUILD"]
ASSETS = unreal.EditorAssetLibrary
BAKE = runpy.run_path(str(PROJECT / "Scripts/build_motifect_combat.py"))["make_segment"]
TAKES = (
    ("UE5", "Attacks", "RisingSlash", "Sword_-_uppercut_slash_ue5.fbx"),
    ("UE5", "Air", "AerialCombo", "Sword_-_aerial_combo_ue5.fbx"),
    ("UE5", "Air", "GroundPound", "Sword_-_ground_pound_ue5.fbx"),
    ("MotionSmith", "Parries", "InwardParry", "MotionSmith_sword_parry_inward_take3.fbx"),
    ("MotionSmith", "Parries", "LowParry", "MotionSmith_sword_parry_low_take3.fbx"),
    ("MotionSmith", "Poses", "SeatedSwordRest", "MotionSmith_seated_sword_idle_take4.fbx"),
)


def import_fbx(filename, folder, name, skeleton=None):
    path = f"{folder}/{name}"
    asset_class = unreal.AnimSequence if skeleton else unreal.SkeletalMesh
    existing = TOOLS["optional"](path)
    if isinstance(existing, asset_class) and existing.get_editor_property("skeleton"):
        return existing
    source = FBX / filename
    if not source.is_file():
        raise FileNotFoundError(source)
    options = unreal.FbxImportUI()
    options.set_editor_properties(dict(automated_import_should_detect_type=False, import_as_skeletal=True,
        mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION if skeleton else unreal.FBXImportType.FBXIT_SKELETAL_MESH,
        import_mesh=not skeleton, import_animations=bool(skeleton), import_materials=False,
        import_textures=False, create_physics_asset=False, skeleton=skeleton))
    options.anim_sequence_import_data.set_editor_property("use_default_sample_rate", True)
    task = unreal.AssetImportTask()
    task.set_editor_properties(dict(filename=str(source), destination_path=folder, destination_name=name,
                                     automated=True, save=True, replace_existing=bool(existing), options=options))
    LIBRARY["asset_tools"].import_asset_tasks([task])
    asset = TOOLS["required"](path, asset_class)
    if not skeleton:
        imported_skeleton = asset.get_editor_property("skeleton")
        if not imported_skeleton:
            raise RuntimeError(f"{filename} did not produce a source skeleton")
        TOOLS["save"](imported_skeleton)
        TOOLS["save"](asset)
    return asset


def bake_ue5(clip, rider, folder, name, start=0):
    poses = unreal.AnimPoseExtensions
    local, world = unreal.AnimPoseSpaces.LOCAL, unreal.AnimPoseSpaces.WORLD
    source_name = clip.get_name()
    end = round(clip.get_play_length() * 30)
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=rider)
    root, pelvis = unreal.Name("root"), unreal.Name("pelvis")
    first = poses.get_anim_pose_at_time(clip, 0, options)
    origin = poses.get_bone_pose(first, pelvis, local).translation
    frames = iter(range(start, end + 1))

    def sample(pose):
        frame = next(frames)
        values = {bone: poses.get_bone_pose(pose, bone, local) for bone in poses.get_bone_names(pose)}
        # The FBX's root is rolled 90 degrees and leaves the jump and drop travel on
        # the hips. The character movement component supplies that travel in play.
        values[root].rotation = unreal.Quat(0, 0, 0, 1)
        hips = values[pelvis]
        offset = hips.translation - origin
        if source_name == "GroundPound":
            foot_z = -max(poses.get_bone_pose(pose, foot, world).translation.y for foot in ("foot_l", "foot_r"))
            ground = hips.translation.z - foot_z + 11
            blend = min(frame / 10, 1)
            height = (133 + offset.z * .045) * (1 - blend) + ground * blend
        elif source_name == "AerialCombo":
            height = 127 + offset.z * .55
        else:
            height = origin.z + offset.z * .055
        hips.translation = unreal.Vector(hips.translation.x, offset.y, height)
        return values

    source_folder = clip.get_path_name().rsplit("/", 1)[0]
    return BAKE(name, source_folder, source_name, start, end, 1, rider, output=folder,
                sample_local=sample, root_motion=False, preserve_root=True)


def build():
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    rider = TOOLS["required"](LIBRARY["RIDER_MESH"], unreal.SkeletalMesh)
    probe = TOOLS["required"](f"{TOOLS['MIXAMO_RIDER']}/MX_Paired_Actions_Double_Leg_Takedown_Attacker_1",
                              unreal.AnimSequence)
    rider_rig = TOOLS["rig_for"](rider, probe, "Scarlett", rig_folder=RIGS)
    source_meshes = {
        "UE5": import_fbx(TAKES[0][3], f"{SOURCE}/UE5", "SK_KatanaSource"),
        "MotionSmith": TOOLS["required"](TOOLS["SENTRY_MESH"], unreal.SkeletalMesh),
    }
    source_rigs = {}
    for family, category, name, filename in TAKES:
        mesh = source_meshes[family]
        animation = import_fbx(filename, f"{SOURCE}/{family}", name, mesh.get_editor_property("skeleton"))
        if family not in source_rigs:
            source_rigs[family] = TOOLS["rig_for"](mesh, animation, family, rig_folder=RIGS)
        if not rider_rig or not source_rigs[family]:
            raise RuntimeError(f"Incomplete retarget rig for {family}")
        playable = f"{DEST}/{category}"
        intermediate = f"{SOURCE}/Scarlett" if family == "UE5" or category == "Parries" else playable
        copies = TOOLS["retarget"]([animation], mesh, source_rigs[family], rider, rider_rig,
                                   intermediate, rig_folder=RIGS)
        clip = copies[animation.get_path_name()]
        if family == "UE5":
            clip = bake_ue5(clip, rider, playable, name)
            if name == "GroundPound":
                bake_ue5(copies[animation.get_path_name()], rider, playable, "GroundPoundLanding", start=10)
        elif category == "Parries":
            start, end = (8, 37) if name == "InwardParry" else (9, 39)
            clip = BAKE(name, intermediate, name, start, end, 1, rider, output=playable)
        unreal.log(f"KATANA_IMPORT {category}/{name} {clip.get_play_length():.3f}s")

    library = LIBRARY["require_asset"](LIBRARY["FAB_LIBRARY"])
    clips = dict(library.get_editor_property("clips"))
    clips.update(LIBRARY["katana_clips"](rider.get_editor_property("skeleton")))
    library.set_editor_property("clips", clips)
    TOOLS["save"](library)


if __name__ == "__main__":
    build()
