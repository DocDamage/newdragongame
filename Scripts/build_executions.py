"""Build Scarlett's paired execution assets in Unreal Editor 5.9.

SCALEBORN_EXECUTION_SCOPE=pilot builds the two Mixamo pilot moves on sentries.
SCALEBORN_EXECUTION_SCOPE=sentries builds all sourced moves on sentries.
The default builds those moves for sentries and compatible population rigs.
SCALEBORN_EXECUTION_FBX can point to a JSON list of additional paired takes. Each
row has name, style, trigger, source_mesh, attacker, victim, impacts, and
optional duration, distance, rear, yaw, impact_bone, track_socket, ragdoll,
and a normalized shared_scene window for pairs authored in common coordinates.
Each clip can be a local FBX path relative to the manifest or an installed
/Game AnimSequence path. source_mesh is an existing Unreal skeletal mesh path.
"""
from dataclasses import dataclass, replace
from hashlib import sha256
import json
from math import atan2, degrees, hypot
import os
from pathlib import Path
import re
import runpy
import shutil

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
DEST = "/Game/Scaleborn/Rider/Executions"
SOURCE = "/Game/ScalebornAnimationSources/Executions"
MIXAMO = "/Game/ScalebornAnimationSources/Mixamo"
MIXAMO_RIDER = "/Game/Scaleborn/Rider/Retargeted/Mixamo"
RAMSTER = "/Game/RamsterZ_FreeAnims_Volume1"
FREE = "/Game/FreeAnimationLibrary"
SENTRY_MESH = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
POPULATION = "/Game/Scaleborn/World/Population/Enemies"
SHARE = Path(os.environ.get("SCALEBORN_EXECUTION_VENDOR_ROOT", PROJECT.parent / "Rider/Quinn - failed/animations"))
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
POSES = unreal.AnimPoseExtensions
BUILD = runpy.run_path(str(PROJECT / "Scripts/build_rider_animations.py"))
GLORY_KILL = "/Game/Hyper/ResourcePack/Effects/Camera/ComboFinisher/M_GloryKill"
HIT_SOUND = "/Game/Hyper/ResourcePack/Audio/Sounds/Weapons/Hitmarker_Sound"
SHAKE = "/Game/DragonCave/Blueprints/BP_CameraShake01.BP_CameraShake01_C"


@dataclass(frozen=True)
class Pair:
    name: str
    style: str
    trigger: str
    source_mesh: str
    attacker: str
    victim: str
    impacts: tuple
    duration: float = 2.85
    distance: float = 92.0
    rear: bool = False
    yaw: float = 0.0
    impact_bone: str = "spine_03"
    track_socket: str = "hand_r"
    ragdoll: bool = False
    shared_scene: tuple = ()


def mixamo(name, style, trigger, attacker, victim, impacts, **kwargs):
    return Pair(name, style, trigger, f"{MIXAMO}/SK_MixamoReference",
                f"{MIXAMO}/MX_Paired_Actions_{attacker}", f"{MIXAMO}/MX_Paired_Actions_{victim}", impacts, **kwargs)


def ramster(name, style, trigger, stem, impacts, **kwargs):
    path = f"{RAMSTER}/AnimationSequence/Paired/Paired_{stem}"
    return Pair(name, style, trigger, f"{RAMSTER}/Demo/Mannequin/Character/Mesh/SK_Mannequin",
                path + "_Att", path + "_Vic", impacts, **kwargs)


def freeanim(name, style, trigger, stem, number, impacts, **kwargs):
    path = f"{FREE}/Animations/Counter-Finisher/anim_{stem}"
    return Pair(name, style, trigger, f"{FREE}/Demo/Characters/Mannequins/Meshes/SKM_Manny_Simple",
                f"{path}_Attack_{number}", f"{path}_Victim_{number}", impacts, **kwargs)


DOUBLE_LEG = mixamo("DoubleLegSlam", "UNARMED_DEFAULT", "AUTO", "Double_Leg_Takedown_Attacker_1",
                    "Double_Leg_Takedown_Victim", (.11, .24), distance=124, yaw=15, impact_bone="pelvis", track_socket="hand_l")
SHOULDER_THROW = mixamo("ShoulderThrow", "CAPOEIRA", "AUTO", "Shoulder_Throw_Aggressor",
                        "Shoulder_Throw_Victim", (.13, .45), yaw=180, impact_bone="pelvis", shared_scene=(.235, .88))
PILOT = (DOUBLE_LEG, replace(SHOULDER_THROW, name="PilotShoulderThrow", style="UNARMED_DEFAULT", trigger="PROMPTED"))
PAIRS = (
    ramster("PalmStrikeCounter", "UNARMED_DEFAULT", "AUTO", "CounterPunch_PalmStrike", (.36,), distance=50, ragdoll=True),
    DOUBLE_LEG,
    ramster("NeckSnap", "UNARMED_DEFAULT", "PROMPTED", "SneakNeckBreak", (.37,), distance=100, rear=True, impact_bone="head", track_socket="hand_l"),
    freeanim("BoxingCounter", "BOXING", "AUTO", "Counter", "08", (.28, .57), distance=74, impact_bone="pelvis", ragdoll=True),
    ramster("GroinKick", "BOXING", "AUTO", "GroinKick", (.19, .31), distance=64, impact_bone="pelvis", track_socket="foot_r"),
    freeanim("BoxingFinisher05", "BOXING", "PROMPTED", "Finisher", "05", (.23, .37), distance=49, impact_bone="head", track_socket="hand_l"),
    SHOULDER_THROW,
    freeanim("CapoeiraCounter", "CAPOEIRA", "AUTO", "Counter", "01", (.77,), distance=48, ragdoll=True),
    ramster("PressUpThrow", "CAPOEIRA", "PROMPTED", "PressUpThrow", (.17, .77), distance=78, impact_bone="pelvis"),
)


def required(path, asset_type=None):
    result = ASSETS.load_asset(path)
    if not result or (asset_type and not isinstance(result, asset_type)):
        raise RuntimeError(f"Missing or incompatible Unreal asset {path}")
    return result


def optional(path):
    return ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else None


def create(name, folder, asset_type, factory, **properties):
    result = optional(f"{folder}/{name}")
    if result:
        return result
    factory.set_editor_properties(properties)
    result = TOOLS.create_asset(name, folder, asset_type, factory)
    if not result:
        raise RuntimeError(f"Could not create {folder}/{name}")
    return result


def save(asset):
    if not ASSETS.save_loaded_asset(asset, False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")


def stage_vendor(pairs):
    # Vault assets retain internal /Game paths. Copy selected animation packages
    # and their mannequin dependencies without replacing installed content.
    for package, glob in ((RAMSTER, "RamsterZ*"), (FREE, "FreeAnimd*")):
        takes = {path for pair in pairs for path in (pair.attacker, pair.victim) if path.startswith(package + "/")}
        if all(ASSETS.does_asset_exist(path) for path in takes):
            continue
        vault = next((root / "data/Content" for root in sorted(SHARE.glob(glob))
                      if (root / "data/Content" / package.removeprefix("/Game/")).is_dir()), None)
        if not vault:
            raise RuntimeError(f"Install {package} or restore its local vault packages under {SHARE}")
        demo = vault / package.removeprefix("/Game/") / "Demo"
        files = [*demo.rglob("*"), *(vault / (path.removeprefix("/Game/") + ".uasset") for path in takes)]
        for source in files:
            if not source.is_file():
                continue
            target = PROJECT / "Content" / source.relative_to(vault)
            if not target.exists():
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(source, target)
        unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([package], True)


def additional_pairs():
    manifest = os.environ.get("SCALEBORN_EXECUTION_FBX")
    if not manifest:
        return []
    path = Path(manifest).resolve()
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    pairs = []
    for row in json.loads(path.read_text(encoding="utf-8")):
        row = dict(row)
        skeleton = required(row["source_mesh"], unreal.SkeletalMesh).get_editor_property("skeleton")
        for part in ("attacker", "victim"):
            if row[part].startswith("/Game/"):
                clip = required(row[part], unreal.AnimSequence)
                if clip.get_editor_property("skeleton") != skeleton:
                    raise RuntimeError(f"{row['name']} {part} uses a different skeleton from {row['source_mesh']}")
                row[part] = clip.get_path_name()
                continue
            source = path.parent / row[part]
            name = f"{row['name']}_{part.title()}"
            destination = f"{SOURCE}/FBX"
            asset_path = f"{destination}/{name}"
            if not ASSETS.does_asset_exist(asset_path):
                options = unreal.FbxImportUI()
                options.set_editor_properties(dict(automated_import_should_detect_type=False,
                    mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION, import_as_skeletal=True,
                    import_mesh=False, import_animations=True, import_materials=False, import_textures=False, skeleton=skeleton))
                task = unreal.AssetImportTask()
                task.set_editor_properties(dict(filename=str(source), destination_path=destination, destination_name=name,
                                                 automated=True, save=True, options=options))
                TOOLS.import_asset_tasks([task])
                required(asset_path, unreal.AnimSequence)
            row[part] = asset_path
        if row["style"] in ("BLADE_SINGLE", "BLADE_DUAL"):
            row.setdefault("track_socket", "katana_tip")
        pairs.append(Pair(**row))
    return pairs


def bone_map(mesh, clip):
    pose = POSES.get_anim_pose_at_time(clip, 0, unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh))
    names = list(POSES.get_bone_names(pose))
    def canonical(bone):
        key = re.sub("[^a-z0-9]", "", str(bone).lower())
        return key.removeprefix("mixamorig").removeprefix("smartrig")
    return names[0], {canonical(bone): bone for bone in names}


def chain_bones(bones):
    def find(*keys):
        return next((bones[key] for key in keys if key in bones), None)

    yield "Spine", find("spine01", "spine1", "spine"), find("spine05", "spine03", "spine2", "chest", "spine")
    yield "Neck", find("neck01", "neck"), find("neck02", "neck1", "neck01", "neck")
    yield "Head", find("head"), find("head")
    for side, short in (("left", "l"), ("right", "r")):
        def side_bone(mannequin, other):
            return find(mannequin + short, side + other)

        clavicle = side_bone("clavicle", "shoulder")
        yield side + "Clavicle", clavicle, clavicle
        yield side + "Arm", side_bone("upperarm", "arm"), side_bone("hand", "hand")
        yield side + "Leg", side_bone("thigh", "upleg"), side_bone("foot", "foot")
        toes = side_bone("ball", "toebase")
        yield side + "Toes", toes, toes
        for digit in ("thumb", "index", "middle", "ring", "pinky"):
            first = find(f"{digit}01{short}", f"{side}hand{digit}1")
            last = find(f"{digit}03{short}", f"{side}hand{digit}3")
            yield side + digit, first, last


def rig_for(mesh, probe, identifier, *, rig_folder=None):
    root, bones = bone_map(mesh, probe)
    pelvis = bones.get("pelvis") or bones.get("hips")
    chains = [(name, start, end) for name, start, end in chain_bones(bones) if start and end]
    available = {chain[0] for chain in chains}
    if not pelvis or not {"Spine", "leftArm", "rightArm", "leftLeg", "rightLeg"} <= available:
        return None
    rig = create(f"IK_{identifier}", rig_folder or f"{SOURCE}/Rigs", unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    ctl = unreal.IKRigController.get_controller(rig)
    if not ctl.set_skeletal_mesh(mesh) or not ctl.set_retarget_root(pelvis) or not ctl.set_root_motion_bone(root):
        raise RuntimeError(f"Could not configure retarget rig for {mesh.get_path_name()}")
    existing = {str(chain.get_editor_property("chain_name")) for chain in ctl.get_retarget_chains()}
    for name, start, end in chains:
        if name not in existing:
            ctl.add_retarget_chain(name, start, end, "None")
    save(rig)
    return rig


def retarget(clips, source_mesh, source_rig, target_mesh, target_rig, folder, *, rig_folder=None):
    result, pending, existing_paths = {}, [], set()
    skeleton = target_mesh.get_editor_property("skeleton")
    for clip in clips:
        asset_path = f"{folder}/{clip.get_name()}"
        existing = optional(asset_path)
        if existing:
            result[clip.get_path_name()] = existing
            existing_paths.add(existing.get_path_name())
        elif clip.get_editor_property("skeleton") == skeleton:
            result[clip.get_path_name()] = ASSETS.duplicate_asset(clip.get_path_name(), asset_path)
        else:
            pending.append(ASSETS.find_asset_data(clip.get_path_name()))
    if pending:
        name = f"RTG_{source_rig.get_name()[3:]}_{target_rig.get_name()[3:]}"
        donor = create(name, rig_folder or f"{SOURCE}/Rigs", unreal.IKRetargeter, unreal.IKRetargetFactory())
        ctl = unreal.IKRetargeterController.get_controller(donor)
        ctl.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
        ctl.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, target_rig)
        ctl.add_default_ops()
        ctl.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
        ctl.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
        root = ctl.get_op_controller(ctl.get_index_of_op_by_name("Root Motion"))
        if root:
            settings = root.get_settings()
            settings.root_motion_source = unreal.RootMotionSource.COPY_FROM_SOURCE_ROOT
            root.set_settings(settings)
        save(donor)
        inputs = unreal.IKRetargetBatchOperationInputs(assets_to_retarget=pending, source_mesh=source_mesh,
            target_mesh=target_mesh, ik_retarget_asset=donor, target_path=folder, include_referenced_assets=False)
        for item in unreal.IKRetargetBatchOperation.run_batch_retarget_with_results(inputs):
            if item.status != unreal.IKRetargetBatchAssetStatus.RETARGETED:
                raise RuntimeError(f"Could not retarget {item.source_asset.package_name}: {item.reason}")
            result[item.source_asset.get_asset().get_path_name()] = item.retargeted_asset.get_asset()
    for clip in result.values():
        if not clip or clip.get_play_length() <= 0 or clip.get_editor_property("skeleton") != skeleton:
            raise RuntimeError(f"Invalid retarget in {folder}")
        # Keep authored motion in the mesh while the execution owns actor alignment.
        can_move = unreal.AnimationLibrary.is_root_motion_enabled(clip) or unreal.AnimationLibrary.is_root_motion_lock_forced(clip)
        if can_move or clip.get_path_name() not in existing_paths:
            unreal.AnimationLibrary.set_root_motion_enabled(clip, False)
            unreal.AnimationLibrary.set_is_root_motion_lock_forced(clip, False)
            save(clip)
    return result


def stage_shared_scene(pair, attacker, rider, partners, targets):
    # Both actors were recorded in the same space with a long run-up. Trim to
    # the approach within gameplay reach, then put each clip at its actor's origin.
    bake = runpy.run_path(str(PROJECT / "Scripts/build_motifect_combat.py"))["make_segment"]

    def root_at(clip, mesh):
        start = round(clip.get_play_length() * pair.shared_scene[0] * 30)
        end = round(clip.get_play_length() * pair.shared_scene[1] * 30)
        options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh, should_retarget=False)
        pose = POSES.get_anim_pose_at_time(clip, start / 30, options)
        root = POSES.get_bone_names(pose)[0]
        original = POSES.get_bone_pose(pose, root, unreal.AnimPoseSpaces.LOCAL).translation
        return start, end, root, original

    sentry = targets[0][1]
    sentry_key = sentry.get_editor_property("skeleton").get_name()
    a_pose = root_at(attacker, rider)
    v_pose = root_at(partners[sentry_key], sentry)
    separation = v_pose[3] - a_pose[3]
    distance = hypot(separation.x, separation.y)
    if not 55 < distance < 182:
        raise RuntimeError(f"{pair.name} stages at {distance:.1f} cm, outside execution approach range")
    # Manny and Scarlett face local +Y in the gameplay meshes.
    rotation = unreal.Transform()
    rotation.rotation = unreal.Rotator(yaw=90 - degrees(atan2(separation.y, separation.x))).quaternion()

    def adjusted(clip, mesh, setup, suffix):
        start, end, root, origin = setup
        source, name = clip.get_path_name().split(".")[0].rsplit("/", 1)
        tracks = set(clip.get_editor_property("data_model_interface").get_bone_track_names())
        space = unreal.AnimPoseSpaces.LOCAL
        if root not in tracks:
            raise RuntimeError(f"{clip.get_path_name()} has no shared-scene root track")

        def rebase(pose):
            samples = {bone: POSES.get_bone_pose(pose, bone, space) for bone in POSES.get_bone_names(pose) if bone in tracks}
            root_pose = samples[root]
            p = root_pose.translation
            root_pose.translation = unreal.Vector(p.x - origin.x, p.y - origin.y, p.z)
            samples[root] = unreal.MathLibrary.compose_transforms(root_pose, rotation)
            return samples

        output = f"{DEST}/Staged/{suffix}"
        return bake(pair.name, source, name, start, end, 0, mesh, output=output, sample_local=rebase,
                    root_motion=False, preserve_root=True, should_retarget=False)

    attacker = adjusted(attacker, rider, a_pose, "Scarlett")
    for name, mesh, _ in targets:
        key = mesh.get_editor_property("skeleton").get_name()
        clip = partners[key]
        partners[key] = adjusted(clip, mesh, v_pose if key == sentry_key else root_at(clip, mesh), name)
    return attacker, partners, distance


def population_meshes():
    skipped = []
    for path in sorted(ASSETS.list_assets(POPULATION, recursive=True)):
        if not path.endswith("/SK_Model.SK_Model"):
            continue
        folder = path.rsplit("/", 1)[0]
        name = folder.rsplit("/", 1)[-1]
        # The paired choreography is authored for upright opponents within regular melee reach.
        if "Giant" in name or name in {"Neon_Ironfang_Tiger", "Headless_Horseman", "Minotaur_Rigged", "Goraktul_Four_Armed_Warlord"}:
            skipped.append(name)
            continue
        idle = optional(f"{folder}/A_GatherIdle")
        if not idle:
            skipped.append(name)
            continue
        yield name, required(path, unreal.SkeletalMesh), idle
    if skipped:
        unreal.log(f"SCALEBORN EXECUTION RIGS outside paired staging: {', '.join(skipped)}")


def build(scope):
    if scope not in ("all", "pilot", "sentries"):
        raise ValueError(f"Unknown execution scope {scope}")
    pairs = (*PILOT,) if scope == "pilot" else (*PAIRS, *additional_pairs())
    stage_vendor(pairs)

    rider = required(BUILD["RIDER_MESH"], unreal.SkeletalMesh)
    sentry = required(SENTRY_MESH, unreal.SkeletalMesh)
    mesh_probe = required(f"{MIXAMO_RIDER}/MX_Paired_Actions_Double_Leg_Takedown_Attacker_1", unreal.AnimSequence)
    sentry_idle = required("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle", unreal.AnimSequence)
    attacker_rig = rig_for(rider, mesh_probe, "Scarlett")
    targets = [("Sentry", sentry, rig_for(sentry, sentry_idle, "Sentry"))]
    if scope == "all":
        for name, mesh, idle in population_meshes():
            if rig := rig_for(mesh, idle, name):
                targets.append((name, mesh, rig))
            else:
                unreal.log_warning(f"SCALEBORN EXECUTION RIG {name} is missing humanoid chains")
    if not attacker_rig or not targets[0][2]:
        raise RuntimeError("Could not build Scarlett or sentry execution rigs")
    source_groups = {}
    for pair in pairs:
        source_groups.setdefault(pair.source_mesh, []).append(pair)

    entries = []
    library_clips = {}
    for mesh_path, group in source_groups.items():
        source_mesh = required(mesh_path, unreal.SkeletalMesh)
        attackers = {pair.name: required(pair.attacker, unreal.AnimSequence) for pair in group}
        victims = {pair.name: required(pair.victim, unreal.AnimSequence) for pair in group}
        source_id = sha256(mesh_path.encode()).hexdigest()[:10]
        source_rig = rig_for(source_mesh, next(iter(attackers.values())), f"Source_{source_id}")
        if not source_rig:
            raise RuntimeError(f"Could not build source rig for {mesh_path}")
        attacker_copy = retarget(list(dict.fromkeys(attackers.values())), source_mesh, source_rig, rider,
                                 attacker_rig, f"{DEST}/Clips/Scarlett")
        victim_copies = {}
        for name, target, rig in targets:
            key = target.get_editor_property("skeleton").get_name()
            if key in victim_copies:
                continue
            victim_copies[key] = retarget(list(dict.fromkeys(victims.values())), source_mesh, source_rig, target,
                                          rig, f"{DEST}/Clips/{name}")

        for pair in group:
            clip = attacker_copy[attackers[pair.name].get_path_name()]
            partner = {key: values[victims[pair.name].get_path_name()] for key, values in victim_copies.items()}
            distance = pair.distance
            if pair.shared_scene:
                clip, partner, distance = stage_shared_scene(pair, clip, rider, partner, targets)
            duration = pair.duration
            shot = unreal.ScalebornExecutionCameraShot()
            shot.set_editor_properties(dict(orbit_left=pair.rear, shake=unreal.load_class(None, SHAKE),
                                            post_process=optional(GLORY_KILL)))
            entry = unreal.ScalebornExecution()
            entry.set_editor_properties(dict(name=pair.name, style=getattr(unreal.ScalebornExecutionStyle, pair.style),
                trigger=getattr(unreal.ScalebornExecutionTrigger, pair.trigger), attacker_clip=clip, victim_clip=partner,
                from_behind=pair.rear, front=not pair.rear, align_distance=distance, align_yaw_offset=pair.yaw,
                duration=duration, impact_times=list(pair.impacts), fatal_impact_index=len(pair.impacts) - 1,
                track_socket=pair.track_socket, victim_impact_bone=pair.impact_bone, camera_shot=shot,
                impact_sound=optional(HIT_SOUND), ragdoll_on_release=pair.ragdoll))
            entries.append(entry)
            library_clips[f"Executions/{pair.name}"] = clip
            unreal.log(f"SCALEBORN EXECUTION {pair.name}: {duration:.2f}s, {len(partner)} victim skeletons")

    data = create("DA_ScarlettExecutions", DEST, unreal.ScalebornExecutionSet, unreal.DataAssetFactory(),
                  data_asset_class=unreal.ScalebornExecutionSet)
    library = BUILD["get_or_create_library"](f"{DEST}/DA_ScarlettExecutionAnimations")
    names = {pair.name for pair in pairs} | {"PilotFlyingShoulder", "PilotShoulderThrow", "FlyingShoulderThrow"}
    current = [item for item in data.get_editor_property("executions") if str(item.name) not in names]
    current.extend(entries)
    data.set_editor_property("executions", current)
    clips = dict(library.get_editor_property("clips"))
    clips = {key: value for key, value in clips.items() if str(key).removeprefix("Executions/") not in names}
    clips.update(library_clips)
    library.set_editor_property("clips", clips)
    save(library)
    save(data)
    (PROJECT / "Saved" / "execution_build.json").write_text(json.dumps({
        "scope": scope, "executions": [str(entry.name) for entry in entries],
        "victims": [name for name, _, _ in targets]}, indent=2), encoding="utf-8")


if __name__ == "__main__":
    build(os.environ.get("SCALEBORN_EXECUTION_SCOPE", "all").lower())
