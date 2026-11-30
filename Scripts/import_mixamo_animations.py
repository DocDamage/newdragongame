"""Import the supplied Mixamo FBXs and register their Scarlett retargets."""
from collections import Counter
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import runpy
import traceback
from zipfile import ZipFile

import unreal

import import_run_like_hell as shared


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
FOLDER = PROJECT.parent / "new animations"
STAGING = "MixamoImport"
STAGED = PROJECT / "Saved" / STAGING
SOURCE = "/Game/ScalebornAnimationSources/Mixamo"
DEST = f"{shared.BUILD['OUTPUT']}/Retargeted/Mixamo"
LIBRARY = f"{DEST}/DA_ScarlettMixamoAnimations"
REFERENCE = "Lola B Styperek"
EXISTING = {"0005_SideSkip001", "0007_Cartwheel001", "0008_Skipping001", "0017_ParkourRoll001", "run_like_hell_v1"}
PILOT = {"Butterfly_Twirl", "Standing_Torch_Walk_Forward", "Freehang_Climb", "Right_Shimmy", "Swimming",
         "Standing_1H_Magic_Attack_01", "Great_Sword_Walk", "Sword_And_Shield_Slash", "Standing_Draw_Arrow",
         "Dig_And_Plant_Seeds", "Swinging", "Action_Idle_To_Fight_Idle"}


def slug(name):
    return re.sub(r"[^A-Za-z0-9]+", "_", name.title()).strip("_")


def loose_group(stem):
    name = stem.lower()
    if "stairs" in name:
        return "Stairs"
    if "torch" in name:
        return "Torch"
    if any(word in name for word in ("hang", "braced", "shimmy", "ledge")) or name == "climbing down":
        return "Climbing"
    if any(word in name for word in ("swing", "wall crash")):
        return "Swinging"
    if name in ("swimming", "floating", "paddling"):
        return "Swimming"
    if name in ("butterfly twirl", "macaco side"):
        return "Acrobatics"
    if any(word in name for word in ("cover", "sneaking", "peek")) or name == "ducking":
        return "Cover"
    if any(word in name for word in ("hostage", "assassination", "takedown", "shoulder throw", "strangl", "being carried")):
        return "Paired Actions"
    if any(word in name for word in ("pick fruit", "picking up", "lifting object", "placement", "reaching down")):
        return "Field Work"
    if name.startswith("dodging") or name.endswith("side step") or name in (
        "pivot", "front flip", "jump over", "jumping over into combat", "vault over box", "flying"
    ):
        return "Field Movement"
    if name in ("being electrocuted", "taking punch", "big body blow", "getting thrown", "sweep fall", "getting up", "stand up", "wobbling"):
        return "Hit Reactions"
    if name in ("block", "cross punch", "hook punch", "kicking", "leg sweep", "double dagger stab",
                "stable sword inward slash", "grab and slam", "fireball", "casting spell", "boxing walking",
                "grab and put back rifle", "unarmed equip over shoulder"):
        return "Field Combat"
    return "Actions"


def stage(pilot):
    STAGED.mkdir(parents=True, exist_ok=True)
    files, aliases, sources = {}, {}, {}

    def add(group, stem, data, origin):
        label = slug(stem)
        if pilot and label not in PILOT:
            return
        alias = f"Mixamo/{slug(group)}/{label}"
        if alias in aliases:
            raise RuntimeError(f"Duplicate Mixamo alias {alias}")
        digest = sha256(data).hexdigest()
        name = files.setdefault(digest, "MX_" + slug(group) + "_" + label)
        filename = STAGED / f"{name}.fbx"
        if not filename.exists():
            filename.write_bytes(data)
        aliases[alias], sources[alias] = name, origin

    loose_files = list(FOLDER.glob("*.fbx"))
    for folder in FOLDER.glob("Mixamo *"):
        if folder.is_dir():
            loose_files.extend(folder.rglob("*.fbx"))
    for file in sorted(loose_files):
        if file.stem not in EXISTING:
            add(loose_group(file.stem), file.stem, file.read_bytes(), file.relative_to(FOLDER).as_posix())
    reference = None
    for archive in sorted(FOLDER.glob("* Pack.zip")):
        group = archive.stem.removesuffix(" Pack")
        with ZipFile(archive) as pack:
            for entry in pack.infolist():
                filename = Path(entry.filename)
                if entry.is_dir() or filename.suffix.lower() != ".fbx":
                    continue
                if filename.stem == REFERENCE:
                    if reference is None:
                        reference = pack.read(entry)
                    continue
                add(group, filename.stem, pack.read(entry), f"{archive.name}/{filename.name}")
    if reference is None or not aliases:
        raise RuntimeError("The Mixamo source files or the Lola reference mesh are missing")
    (STAGED / "SK_MixamoReference.fbx").write_bytes(reference)
    return aliases, sources


def rig_pairs(prefix):
    yield "Spine", (prefix + "Spine", prefix + "Spine2"), ("spine_01", "spine_05")
    yield "Neck", (prefix + "Neck",) * 2, ("neck_01", "neck_02")
    for name, mixamo, scarlett in list(shared.chain_pairs())[2:]:
        yield name, tuple(prefix + bone for bone in mixamo), scarlett
    for side, suffix in (("Left", "l"), ("Right", "r")):
        for source, target in (("Thumb", "thumb"), ("Index", "index"), ("Middle", "middle"),
                               ("Ring", "ring"), ("Pinky", "pinky")):
            hand = f"{prefix}{side}Hand{source}"
            yield side + source, (hand + "1", hand + "3"), (f"{target}_01_{suffix}", f"{target}_03_{suffix}")


def create_retargeter(source, target, probe):
    names = {str(bone) for bone in probe.get_editor_property("data_model_interface").get_bone_track_names()}
    hips = next((bone for bone in sorted(names) if bone.lower().endswith("hips")), None)
    if not hips:
        raise RuntimeError(f"Mixamo hips were not imported. Tracks {sorted(names)[:12]}")
    prefix = hips[:-4]
    donor = shared.create_or_load("RTG_MixamoScarlett", unreal.IKRetargeter, unreal.IKRetargetFactory(), destination=SOURCE)
    ctl = unreal.IKRetargeterController.get_controller(donor)
    source_rig = shared.create_rig("IK_Mixamo", source, hips, destination=SOURCE, pairs=lambda: rig_pairs(prefix), root=hips)
    target_rig = shared.create_rig("IK_MixamoScarlett", target, "pelvis", True, destination=SOURCE, pairs=lambda: rig_pairs(prefix))
    ctl.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
    ctl.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, target_rig)
    ctl.add_default_ops()
    ctl.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
    ctl.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
    root = ctl.get_op_controller(ctl.get_index_of_op_by_name("Root Motion"))
    if not root:
        raise RuntimeError("The Mixamo retargeter has no root motion operation")
    settings = root.get_settings()
    settings.root_motion_source = unreal.RootMotionSource.GENERATE_FROM_TARGET_PELVIS
    settings.root_height_source = unreal.RootMotionHeightSource.SNAP_TO_GROUND
    settings.rotate_with_pelvis = False
    settings.maintain_offset_from_pelvis = False
    root.set_settings(settings)
    shared.ASSETS.save_loaded_asset(donor, False)
    return donor


def import_set(names, skeleton):
    originals, tasks = {}, []
    for name in names:
        path = f"{SOURCE}/{name}"
        if shared.ASSETS.does_asset_exist(path):
            originals[name] = shared.BUILD["require_asset"](path)
            continue
        options = unreal.FbxImportUI()
        options.set_editor_properties(dict(automated_import_should_detect_type=False,
            mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION, import_as_skeletal=True,
            import_mesh=False, import_animations=True, import_materials=False, import_textures=False, skeleton=skeleton))
        options.anim_sequence_import_data.set_editor_property("use_default_sample_rate", True)
        task = unreal.AssetImportTask()
        task.set_editor_properties(dict(filename=str(STAGED / f"{name}.fbx"), destination_path=SOURCE,
                                        destination_name=name, automated=True, save=True, options=options))
        tasks.append((name, task))
    if tasks:
        shared.TOOLS.import_asset_tasks([task for _, task in tasks])
    for name, task in tasks:
        clip = next((item for item in task.get_objects() if isinstance(item, unreal.AnimSequence)), None)
        if not clip:
            raise RuntimeError(f"Could not import {name}")
        originals[name] = clip
    return originals


def measure(clip, mesh):
    poses = unreal.AnimPoseExtensions
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh, should_retarget=False)
    length = clip.get_play_length()
    local = []
    for i in range(5):
        pose = poses.get_anim_pose_at_time(clip, length * i / 4, options)
        local.append({bone: tuple(round(value, 1) for value in (p.x, p.y, p.z))
                      for bone in ("root", "pelvis", "head", "hand_r", "hand_l", "foot_r", "foot_l")
                      for p in [poses.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation]})
    return local


def field_segments(entries, mesh):
    """Extract practical gameplay timing from the longer vendor takes."""
    definitions = (
        ("Field_Combat/Block", "Block_Hold", 47, 57, False, 0, True),
        ("Hit_Reactions/Taking_Punch", "Punch_Impact", 25, 59, False, 0, False),
        ("Field_Combat/Grab_And_Put_Back_Rifle", "Rifle_Draw", 12, 96, False, 0, False),
        ("Field_Combat/Grab_And_Put_Back_Rifle", "Rifle_Stow", 120, 219, False, 0, False),
        ("Field_Work/Lifting_Object", "Crate_Lift", 2, 150, False, 0, False),
        ("Field_Work/Picking_Up", "Ground_Pickup", 23, 110, False, 0, False),
        ("Field_Movement/Front_Flip", "Flip_Evade", 0, 50, True, .32, False),
        ("Field_Movement/Pivot", "Sprint_Pivot", 14, 43, False, 0, False),
        ("Cover/Ducking", "Duck_Hold", 37, 45, False, 0, True),
    )
    if not any(f"Mixamo/{source}" in entries for source, *_ in definitions):
        return {}
    bake = runpy.run_path(str(PROJECT / "Scripts/build_motifect_combat.py"))["make_segment"]
    result = {}
    for source, name, start, end, root_motion, travel, freeze in definitions:
        original = entries.get(f"Mixamo/{source}")
        if not original:
            continue
        output = f"{DEST}/Gameplay"
        asset_name = "MX_Gameplay_" + name
        path = f"{output}/{asset_name}"
        sample = None
        if freeze:
            model = original.get_editor_property("data_model_interface")
            names = set(model.get_bone_track_names())
            pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(
                original, start / 30, unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh, should_retarget=False))
            frozen = {bone: unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL)
                      for bone in unreal.AnimPoseExtensions.get_bone_names(pose) if bone in names}
            sample = lambda _pose: frozen
        if shared.ASSETS.does_asset_exist(path):
            clip = shared.BUILD["require_asset"](path)
        else:
            clip = bake(asset_name, DEST, original.get_name(), start, end, travel, mesh, output=output,
                        root_motion=root_motion, animated_feet=True, should_retarget=False, sample_local=sample)
        result[f"Mixamo/{source.split('/')[0]}/{name}"] = (clip, source)
    return result


def run(pilot):
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    build = shared.BUILD
    aliases, sources = stage(pilot)
    names = list(dict.fromkeys(aliases.values()))
    unreal.log(f"SCALEBORN MIXAMO staged {len(aliases)} entries and {len(names)} unique clips")
    source = shared.import_fbx("SK_MixamoReference", destination=SOURCE, staging=STAGING)
    skeleton = source.get_editor_property("skeleton")
    if not skeleton:
        source = shared.import_fbx("SK_MixamoReference", destination=SOURCE, staging=STAGING, replace=True)
        skeleton = source.get_editor_property("skeleton")
    if not skeleton or not shared.ASSETS.save_loaded_asset(skeleton, True):
        raise RuntimeError("Could not save the shared Mixamo skeleton")
    target = build["require_asset"](build["RIDER_MESH"])
    target_skeleton = target.get_editor_property("skeleton")
    catalog = build["get_or_create_library"](LIBRARY)
    previous = {str(alias): clip for alias, clip in catalog.get_editor_property("clips").items()}
    clips = {name: clip for alias, name in aliases.items() if (clip := previous.get(alias))
             and clip.get_name() == name and clip.get_editor_property("skeleton") == target_skeleton
             and clip.get_play_length() > 0}
    pending = [name for name in names if name not in clips]
    donor = None
    for start in range(0, len(pending), 20):
        originals = import_set(pending[start:start + 20], skeleton)
        if donor is None:
            donor = create_retargeter(source, target, next(iter(originals.values())))
        entries = {name: shared.ASSETS.find_asset_data(clip.get_path_name()) for name, clip in originals.items()}
        retargeted = build["retarget"]("Mixamo", list(entries.values()), target, output=DEST,
                                      source_mesh=source.get_path_name(), donor=donor.get_path_name())
        for name, entry in entries.items():
            clip = retargeted[str(entry.package_name)]
            if clip.get_editor_property("skeleton") != target_skeleton or clip.get_play_length() <= 0:
                raise RuntimeError(f"Invalid Scarlett sequence {name}")
            clips[name] = clip
            unreal.AnimationLibrary.set_root_motion_enabled(clip, True)
            unreal.AnimationLibrary.set_root_motion_lock_type(clip, unreal.RootMotionRootLock.REF_POSE)
            build["match_animated_feet"](clip, clip)
            if not shared.ASSETS.save_loaded_asset(clip, False):
                raise RuntimeError(f"Could not save {name}")
        unreal.log(f"SCALEBORN MIXAMO retargeted {len(clips)}/{len(names)} clips")
    measurements = {name: measure(clip, target) for name, clip in clips.items()
                    if pilot or any(name.endswith("_" + label) for label in PILOT)}
    entries = {alias: clips[name] for alias, name in aliases.items()}
    if not pilot:
        for alias, (clip, source) in field_segments(entries, target).items():
            entries[alias] = clip
            sources[alias] = sources[f"Mixamo/{source}"]
        catalog.set_editor_property("clips", entries)
        if not shared.ASSETS.save_loaded_asset(catalog, False):
            raise RuntimeError("Could not save Scarlett's Mixamo animation library")
    groups = dict(Counter(alias.split("/")[1] for alias in entries))
    return {"count": len(entries), "unique": len({clip.get_path_name() for clip in entries.values()}),
            "groups": groups, "sample_poses": measurements,
            "entries": {alias: {"source": sources[alias], "asset": clip.get_path_name(), "seconds": clip.get_play_length()}
                        for alias, clip in entries.items()}}


if __name__ == "__main__":
    pilot = os.environ.get("SCALEBORN_NEW_PACKS_TEST") == "pilot"
    try:
        report = run(pilot)
        unreal.log(f"SCALEBORN MIXAMO IMPORT PASS [{report['count']}] clips")
    except Exception:
        report = {"error": traceback.format_exc()}
        unreal.log_error(report["error"])
    finally:
        suffix = "_pilot" if pilot else ""
        (PROJECT / f"Saved/mixamo_animations{suffix}.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        unreal.SystemLibrary.quit_editor()
