"""Build Scarlett's gameplay clip library in the Unreal Editor Python commandlet.

Run with UnrealEditor-Cmd.exe and -run=pythonscript -script=<this file>.
The four swimming source clips come from the project's FreeAnimationLibrary pack.
Mount that pack under /Game/FreeAnimationLibrary when regenerating the swim copies.
The finished library uses only assets in the Scaleborn project.

Pass --fab to build the supplemental Fab clip library. Run that pass
with the four source pack folders mounted in a staging project's Content folder.
"""

import json
import sys
from collections import Counter
from pathlib import Path

import unreal


OUTPUT = "/Game/Scaleborn/Rider"
BASE_LIBRARY = f"{OUTPUT}/DA_ScarlettAnimations"
FAB_LIBRARY = f"{OUTPUT}/Fab/DA_ScarlettFabAnimations"
WEAPON_LIBRARY = f"{OUTPUT}/Weapons/DA_ScarlettWeaponAnimations"
MOTIFECT_FOLDER = f"{OUTPUT}/Fab/MotifectMartialArts"
MOTIFECT_PREFIX = "Fab/MotifectMartialArts/"
MARTIAL_COMBAT_FOLDER = f"{OUTPUT}/Fab/MotifectCombat"
MARTIAL_COMBAT_PREFIX = "Fab/MotifectCombat/"
BUNDLE_COMBAT_FOLDER = f"{OUTPUT}/Fab/CloseCombat"
BUNDLE_COMBAT_PREFIX = "Fab/CloseCombat/"
WARRAX_FOLDER = f"{OUTPUT}/Fab/Warrax"
WARRAX_PREFIX = "Fab/Warrax/"
ARCHERY_FOLDER = f"{OUTPUT}/Fab/Archery"
ARCHERY_PREFIX = "Fab/Archery/"
RIDER_MESH = "/Game/Characters/Scarlett/Scarlett"
MANNEQUIN = "/Game/Characters/Mannequins/Meshes/SK_Mannequin"
UE4_RETARGETER = (
    "/Game/Close_Combat_Bundle/Saber_Warrior_Pack/Demo/Characters/"
    "Mannequin_UE4/Rigs/RTG_UE4Manny_UE5Manny"
)
UE5_RETARGETER = "/Game/FishingPack/Characters/Mannequins/Rigs/RTG_Mannequin"
SWIM_ROOT = "/Game/FreeAnimationLibrary/Animations/Swim"
SWIM_NAMES = ("anim_SwimIdle", "anim_Swim_Surface_Fwd", "anim_Swim_Surface_Left", "anim_Swim_Surface_Right")
MOUNT_REVIEW = "/Game/Maps/Review/ScarlettWarriorBJourney"
AIR_DISMOUNT = "Riding/Mount_Dismount_Animations/AS_Jump_Off_Dragon_Mid-Air"
LANDING_FORWARD_ROLL = "Fab/Recovery/LandingForwardRoll"
SOURCES = (
    ("Riding", "/Game/Dragon_Ride_Animation/Animations"),
    ("Combat/Saber", "/Game/Close_Combat_Bundle/Saber_Warrior_Pack/Animations"),
    ("Combat/Unarmed", "/Game/Close_Combat_Bundle/SteelPunchPack/Anims"),
    ("Combat/Warrax", "/Game/Close_Combat_Bundle/Warrax_Pack/Animations"),
    ("Combat/Sword", "/Game/Close_Combat_Bundle/SwordAnimationPack/Animations"),
    ("Combat/DualSword", "/Game/DualSwordKit/Animations"),
    ("Fishing", "/Game/FishingPack/Animations"),
    ("Mannequin", "/Game/Characters/Mannequins/Anims"),
)
SOURCE_MESHES = {
    "Combat/Sword": "/Game/Close_Combat_Bundle/SwordAnimationPack/Demo/Mannequin/Character/Mesh/SK_Mannequin",
    "Combat/DualSword": "/Game/DualSwordKit/Mesh/SK_Mannequin",
    "Swimming": "/Game/FreeAnimationLibrary/Demo/Characters/Mannequins/Meshes/SKM_Manny_Simple",
}
FREE_LIBRARY = "/Game/FreeAnimationLibrary"
CAMPING = "/Game/CampingAnimations"
INTERACTION = "/Game/Free_Interaction_Animation"
MAGE_SAMPLES = "/Game/MageBundleSamples"
# Each group has one source mesh and a small selection of animation package paths
# relative to that pack's Animations folder.
FAB_GROUPS = (
    ("Traversal", FREE_LIBRARY, SOURCE_MESHES["Swimming"], (
        ("CrouchIdle", "Crouch/anim_Crouch_Idle"),
        ("CrouchForward", "Crouch/anim_Crouch_Fwd_Loop"),
        ("Vault", "Vault/anim_Vault"),
        ("MantleLow", "Mantle/anim_Mantle_1M_R"),
        ("LedgeHang", "LedgeClimb/anim_LedgeClimb_Idle"),
        ("LedgePullUp", "LedgeClimb/anim_LedgeClimb_ClimbUp"),
    )),
    ("Recovery", FREE_LIBRARY, SOURCE_MESHES["Swimming"], (
        ("FallLoop", "FallLoop/anim_FallLoop_01_L"),
        ("LandingRoll", "LandingRoll/anim_LandRoll_R"),
    )),
    ("Interaction", INTERACTION, f"{INTERACTION}/Demo/Characters/Mannequins/Meshes/SKM_Manny_Simple", (
        ("OpenDoor", "Door/anim_OpenDoor_R"),
        ("ReachLever", "Lever/anim_ReachLever"),
        ("PullLever", "Lever/anim_PullLever"),
        ("ReleaseLever", "Lever/anim_ExitLever"),
    )),
    ("Camp", CAMPING, f"{CAMPING}/Demo/Mannequins/Meshes/SKM_Manny_Simple", (
        ("RestByFire", "AS_ByTheFire"),
        ("WarmHands", "AS_WarmingUpByTheFire"),
    )),
    ("Magic", MAGE_SAMPLES, f"{MAGE_SAMPLES}/Demo/Quinn/Meshes/SKM_Quinn", (
        ("AirCast", "04_Feminine/QUIN/AS_Feminine_Mage_Air_02"),
        ("CloudCover", "04_Feminine/QUIN/AS_Feminine_Mage_CloudCover_01"),
    )),
)

assets = unreal.EditorAssetLibrary
registry = unreal.AssetRegistryHelpers.get_asset_registry()
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def require_asset(path):
    asset = unreal.load_asset(path)
    if not asset:
        raise RuntimeError(f"Missing animation dependency {path}")
    return asset


def sequences(root):
    return sorted(
        (item for item in registry.get_assets_by_path(root, recursive=True)
         if str(item.asset_class_path.asset_name) == "AnimSequence"),
        key=lambda item: str(item.package_name),
    )


def retarget(group, source_assets, target_mesh, *, output=None, source_mesh=None, donor=None):
    """Keep retargeted files separate from the original packs."""
    output = output or f"{OUTPUT}/Retargeted/{group.rsplit('/', 1)[-1]}"
    clips = {}
    pending = []
    for item in source_assets:
        path = f"{output}/{item.asset_name}"
        if assets.does_asset_exist(path):
            clips[str(item.package_name)] = require_asset(path)
        else:
            pending.append(item)
    if not pending:
        return clips

    donor = donor or (UE5_RETARGETER if group == "Swimming" else UE4_RETARGETER)
    inputs = unreal.IKRetargetBatchOperationInputs(
        assets_to_retarget=pending,
        source_mesh=require_asset(source_mesh or SOURCE_MESHES[group]),
        target_mesh=target_mesh,
        ik_retarget_asset=require_asset(donor),
        target_path=output,
        include_referenced_assets=False,
    )
    results = unreal.IKRetargetBatchOperation.run_batch_retarget_with_results(inputs)
    for result in results:
        path = str(result.source_asset.package_name)
        if result.status != unreal.IKRetargetBatchAssetStatus.RETARGETED:
            raise RuntimeError(f"Could not retarget {path}: {result.reason}")
        clip = result.retargeted_asset.get_asset()
        if not clip or clip.get_play_length() <= 0:
            raise RuntimeError(f"Retargeting produced an empty clip for {path}")
        if group == "Swimming":
            unreal.AnimationLibrary.set_root_motion_enabled(clip, False)
            unreal.AnimationLibrary.set_is_root_motion_lock_forced(clip, True)
        if not assets.save_loaded_asset(clip, False):
            raise RuntimeError(f"Could not save {clip.get_path_name()}")
        clips[path] = clip
    return clips


def fab_destination(group):
    return f"{OUTPUT}/Fab/{group}"


def get_or_create_library(path):
    if assets.does_asset_exist(path):
        return require_asset(path)
    folder, name = path.rsplit("/", 1)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.ScalebornRiderAnimationLibrary)
    library = asset_tools.create_asset(name, folder, unreal.ScalebornRiderAnimationLibrary, factory)
    if not library:
        raise RuntimeError(f"Could not create {path}")
    return library


def add_group_counts(counts, clip_ids):
    for clip_id in clip_ids:
        parts = str(clip_id).split("/")
        group = "/".join(parts[:2]) if parts[0] in ("Combat", "Fab") else parts[0]
        counts[group] += 1


def validated_clips(folder, prefix, skeleton):
    clips = {}
    for item in sequences(folder):
        clip = item.get_asset()
        if not clip or clip.get_editor_property("skeleton") != skeleton or clip.get_play_length() <= 0:
            raise RuntimeError(f"Invalid rider sequence {item.package_name}")
        clips[prefix + str(item.asset_name)] = clip
    return clips


def motifect_clips(skeleton):
    return validated_clips(MOTIFECT_FOLDER, MOTIFECT_PREFIX, skeleton)


def katana_clips(skeleton):
    clips = {}
    for category in ("Attacks", "Air", "Parries", "Poses"):
        clips.update(validated_clips(f"{OUTPUT}/Fab/Katana/{category}", f"Combat/Sword/{category}/", skeleton))
    return clips


def configure_landing_roll(clip):
    animation = unreal.AnimationLibrary
    lock = unreal.RootMotionRootLock.REF_POSE
    if animation.is_root_motion_enabled(clip) and animation.get_root_motion_lock_type(clip) == lock:
        return
    animation.set_root_motion_enabled(clip, True)
    animation.set_root_motion_lock_type(clip, lock)
    if not assets.save_loaded_asset(clip, False):
        raise RuntimeError(f"Could not save landing roll root motion: {clip.get_path_name()}")


def match_animated_feet(clip, source):
    path = clip.get_path_name()
    poses = unreal.AnimPoseExtensions
    space = unreal.AnimPoseSpaces.WORLD
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=require_asset(RIDER_MESH), should_retarget=False)
    key_count = source.get_editor_property("data_model_interface").get_number_of_keys()
    samples = [poses.get_anim_pose_at_time(source, source.get_play_length() * i / (key_count - 1), options)
               for i in range(key_count)]
    model = clip.get_editor_property("data_model_interface")
    tracks = set(model.get_bone_track_names())
    controller = clip.get_editor_property("controller")
    controller.open_bracket("Match foot IK to the animated feet", False)
    try:
        for side in ("l", "r"):
            target = unreal.Name(f"ik_foot_{side}")
            if target not in tracks and not controller.add_bone_curve(target, False):
                raise RuntimeError(f"Could not add {path}/{target}")
            # The foot rig reads these targets even with ground traces disabled.
            keys = [unreal.MathLibrary.make_relative_transform(poses.get_bone_pose(pose, f"foot_{side}", space),
                                                              poses.get_bone_pose(pose, "ik_foot_root", space))
                    for pose in samples]
            if not controller.set_bone_track_keys(target, [key.translation for key in keys],
                                                  [key.rotation for key in keys], [key.scale3d for key in keys], False):
                raise RuntimeError(f"Could not write {path}/{target}")
    finally:
        controller.close_bracket(False)

    animation = unreal.AnimationLibrary
    curve = "DisableLegIK"
    curve_type = unreal.RawCurveTrackTypes.RCT_FLOAT
    if animation.does_curve_exist(clip, curve, curve_type):
        animation.remove_curve(clip, curve)
    animation.add_curve(clip, curve, curve_type)
    # These poses lift the feet away from the ground trace.
    animation.add_float_curve_keys(clip, curve, [0.0, clip.get_play_length()], [1.0, 1.0])


def prepare_landing_forward_roll():
    path = f"{OUTPUT}/{LANDING_FORWARD_ROLL}"
    source = require_asset(f"{OUTPUT}/Retargeted/Sword/Roll_F")
    clip = require_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(source.get_path_name(), path)
    if not clip:
        raise RuntimeError(f"Could not create Scarlett's forward landing roll at {path}")
    match_animated_feet(clip, source)
    if not assets.save_loaded_asset(clip, False):
        raise RuntimeError(f"Could not save Scarlett's forward landing roll at {path}")
    return clip


def prepare_air_dismount(source):
    path = f"{OUTPUT}/{AIR_DISMOUNT}"
    clip = require_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(source.get_path_name(), path)
    if not clip:
        raise RuntimeError(f"Could not copy Scarlett's air dismount to {path}")
    animation = unreal.AnimationLibrary
    animation.set_root_motion_enabled(clip, False)
    animation.set_root_motion_lock_type(clip, unreal.RootMotionRootLock.ZERO)
    animation.set_is_root_motion_lock_forced(clip, True)
    if not assets.save_loaded_asset(clip, False):
        raise RuntimeError(f"Could not save Scarlett's air dismount to {path}")
    return clip


def build_fab_shortlist():
    registry.wait_for_completion()
    rider = require_asset(RIDER_MESH)
    base_clips = require_asset(BASE_LIBRARY).get_editor_property("clips")
    skeleton = rider.get_editor_property("skeleton")
    clips = motifect_clips(skeleton)
    clips.update(validated_clips(MARTIAL_COMBAT_FOLDER, MARTIAL_COMBAT_PREFIX, skeleton))
    clips.update(validated_clips(BUNDLE_COMBAT_FOLDER, BUNDLE_COMBAT_PREFIX, skeleton))
    clips.update(validated_clips(f"{OUTPUT}/Fab/Paragon", "Fab/Paragon/", skeleton))
    clips.update(katana_clips(skeleton))
    clips[LANDING_FORWARD_ROLL] = prepare_landing_forward_roll()
    report = {}
    for group, root, mesh, picks in FAB_GROUPS:
        ids = {f"{root}/Animations/{path}": f"Fab/{group}/{alias}" for alias, path in picks}
        items = []
        for path in ids:
            item = assets.find_asset_data(path)
            if str(item.asset_class_path.asset_name) != "AnimSequence":
                raise RuntimeError(f"Missing Fab animation sequence {path}")
            items.append(item)
        copies = retarget(group, items, rider, output=fab_destination(group), source_mesh=mesh, donor=UE5_RETARGETER)
        for source_path, clip_id in ids.items():
            clip = copies[source_path]
            if clip.get_editor_property("skeleton") != rider.get_editor_property("skeleton"):
                raise RuntimeError(f"Fab clip has an unexpected skeleton: {clip.get_path_name()}")
            if clip_id == "Fab/Recovery/LandingRoll":
                configure_landing_roll(clip)
            clips[clip_id] = clip
            report[clip_id] = {
                "asset": clip.get_path_name(),
                "source": source_path,
                "seconds": round(clip.get_play_length(), 3),
                "root_motion": unreal.AnimationLibrary.is_root_motion_enabled(clip),
            }
    library = get_or_create_library(FAB_LIBRARY)
    library.set_editor_property("clips", clips)
    if not assets.save_loaded_asset(library, False):
        raise RuntimeError("Could not save Scarlett's Fab animation library")

    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    total = len(base_clips) + len(clips)
    (saved / "rider_fab_shortlist.json").write_text(json.dumps({
        "previous_count": len(base_clips),
        "library_count": total,
        "catalog": library.get_path_name(),
        "clips": report,
    }, indent=2))
    groups = Counter()
    add_group_counts(groups, base_clips)
    add_group_counts(groups, clips)
    (saved / "rider_animation_library.json").write_text(json.dumps({"count": total, "groups": groups}, indent=2))
    unreal.log(f"Scarlett Fab shortlist: {len(report)} clips; {total} catalog entries")


def saddle_transform(rider_mesh):
    """Transfer the reviewed saddle contact to the playable dragon's chest bone."""
    math = unreal.MathLibrary

    def bone_at(path, mesh, bone, time):
        options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh)
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(require_asset(path), time, options)
        return unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)

    # The review uses a 0.62-scale dragon. Convert the contact point to full-size dragon mesh space.
    contact = unreal.Vector(0.0225, 113.0, 130.0 - 9.5) / 0.62
    chest = bone_at(f"{MOUNT_REVIEW}/AS_Dragon_MountToHover", require_asset("/Game/Dragon/Meshes/SK_Dragon"), "DEF-chest", 2.0)
    review_hips = bone_at(f"{MOUNT_REVIEW}/AS_Scarlett_MountToHover", rider_mesh, "pelvis", 2.0)
    seated = f"{SOURCES[0][1]}/Rider_Idle_Animations/AS_Relaxed_Sitting"
    seated_hips = bone_at(seated, rider_mesh, "pelvis", 0.0)
    driver = unreal.Transform()
    driver.translation = contact + review_hips.translation - seated_hips.translation
    player = unreal.load_class(None, "/Game/Characters/Scarlett/BP_ScarlettPlayer.BP_ScarlettPlayer_C")
    driver_relative = unreal.get_default_object(player).mesh.get_relative_transform()
    capsule = math.compose_transforms(math.invert_transform(driver_relative), driver)
    return math.make_relative_transform(capsule, chest)


def build_library():
    registry.wait_for_completion()
    rider = require_asset(RIDER_MESH)
    skeleton = require_asset(MANNEQUIN)
    compatible_paths = str(skeleton.get_editor_property("compatible_skeletons"))
    clips = {}
    counts = {}
    for group, root in SOURCES:
        items = sequences(root)
        if not items:
            raise RuntimeError(f"No animation sequences under {root}")
        copies = retarget(group, items, rider) if group in SOURCE_MESHES else {}
        for item in items:
            path = str(item.package_name)
            clip = copies[path] if copies else item.get_asset()
            clip_skeleton = clip.get_editor_property("skeleton") if clip else None
            compatible = clip_skeleton and (
                clip_skeleton == skeleton or f'"{clip_skeleton.get_path_name()}"' in compatible_paths
            )
            if not compatible or clip.get_play_length() <= 0:
                raise RuntimeError(f"Animation is empty or incompatible with Scarlett: {path}")
            clip_id = f"{group}/{path[len(root) + 1:]}"
            clips[clip_id] = prepare_air_dismount(clip) if clip_id == AIR_DISMOUNT else clip
        counts[group] = len(items)

    swim_items = {str(item.asset_name): item for item in sequences(SWIM_ROOT)}
    if all(name in swim_items for name in SWIM_NAMES):
        copied = retarget("Swimming", [swim_items[name] for name in SWIM_NAMES], rider)
        for name in SWIM_NAMES:
            clips[f"Swimming/{name}"] = copied[str(swim_items[name].package_name)]
    else:
        for name in SWIM_NAMES:
            clips[f"Swimming/{name}"] = require_asset(f"{OUTPUT}/Retargeted/Swimming/{name}")
    counts["Swimming"] = len(SWIM_NAMES)

    library = get_or_create_library(BASE_LIBRARY)
    library.set_editor_property("clips", clips)
    library.set_editor_property("saddle_transform", saddle_transform(rider))
    if not assets.save_loaded_asset(library, False):
        raise RuntimeError(f"Could not save {BASE_LIBRARY}")

    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    total = len(clips)
    if assets.does_asset_exist(FAB_LIBRARY):
        fab_clips = require_asset(FAB_LIBRARY).get_editor_property("clips")
        total += len(fab_clips)
        counts = Counter(counts)
        add_group_counts(counts, fab_clips)
    (saved / "rider_animation_library.json").write_text(json.dumps({"count": total, "groups": counts}, indent=2))
    unreal.log(f"Scarlett animation library: {total} clips in {len(counts)} groups")


if __name__ == "__main__":
    if "--fab" in sys.argv[1:]:
        build_fab_shortlist()
    else:
        build_library()
