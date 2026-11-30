"""Bake the 24 unarmed interactions from the publisher's GaspAnimationHolding58.zip.

Run in Unreal Editor after building ScalebornEditor. The archive defaults to
SourceArt/GaspAnimationHolding58.zip. SCALEBORN_GASP_ARCHIVE can override it.
The original UE packages are staged at their saved paths, retaining the vendor
curves. The generated mannequin retargets and the playable library are local content.
"""

import os
from pathlib import Path
import re
import runpy
from zipfile import ZipFile

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
ANIMS = "Characters/UEFN_Mannequin/Animations/Interactions"
MANNY = "/Game/GASP/Characters/UE5_Mannequins/Meshes/SKM_Manny"
DEST = "/Game/Scaleborn/Rider/PairedActions"
RIGS = "/Game/ScalebornAnimationSources/PairedActions/Rigs"
RETARGETS = "/Game/ScalebornAnimationSources/PairedActions/Retargeted"
SIDES = "FBLR"
FPS = 30

ASSETS = unreal.EditorAssetLibrary
POSES = unreal.AnimPoseExtensions
MATH = unreal.MathLibrary
WORLD = unreal.AnimPoseSpaces.WORLD
LOCAL = unreal.AnimPoseSpaces.LOCAL
combat = runpy.run_path(str(PROJECT / "Scripts/build_motifect_combat.py"))
executions = runpy.run_path(str(PROJECT / "Scripts/build_executions.py"))


def source_pairs():
    for gait in ("Stand", "Walk", "Run"):
        for side in SIDES:
            stem = f"M_relaxed_takedown_{gait.lower()}_{side}"
            if gait == "Run" and side == "F":
                stem = "M_relaxed_takedown_Run_F"
            yield f"Takedown_{gait}_{side}", "Takedowns", stem, "_", {"Stand": 128, "Walk": 158, "Run": 196}[gait]
    for side in SIDES:
        for foot in ("Lfoot", "Rfoot"):
            yield f"Tackle_{side}_{foot}", "Tackle", f"M_relaxed_ragdoll_tackle_run_{side}_{foot}", "", 255
    for side in SIDES:
        yield f"Shove_{side}", "Shoves", f"M_relaxed_ragdoll_shove_stand_{side}", "", 90


def stage_original_packages(paths):
    archive_path = Path(os.environ.get("SCALEBORN_GASP_ARCHIVE", PROJECT / "SourceArt/GaspAnimationHolding58.zip"))
    prefix = "GaspAnimationHolding58/Content/"
    with ZipFile(archive_path) as archive:
        packages = {name[len(prefix):]: name for name in archive.namelist() if name.startswith(prefix) and name.endswith(".uasset")}
        pending = {f"{p}.uasset" for p in paths}
        staged = set()
        while pending:
            package = pending.pop()
            data = archive.read(packages[package])
            staged.add(package)
            # These intact UE packages keep absolute dependency references, including
            # the preview mesh and its skeleton. Stage that dependency closure once.
            for reference in re.findall(rb"/Game/[\w/]{4,}", data):
                dependency = reference[6:].decode() + ".uasset"
                if dependency in packages and dependency not in staged:
                    pending.add(dependency)
            destination = PROJECT / "Content" / package
            if not destination.exists():
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.write_bytes(data)
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.scan_paths_synchronous([f"/Game/{ANIMS}", "/Game/GASP/Characters"], True)


def sample(clip, mesh):
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh, should_retarget=False, extract_root_motion=False)
    frames = round(clip.get_play_length() * FPS)
    poses = [POSES.get_anim_pose_at_time(clip, frame / FPS, options) for frame in range(frames + 1)]
    return poses


def landmarks(poses):
    return [[POSES.get_bone_pose(pose, bone, WORLD).translation
             for bone in ("root", "pelvis", "spine_03", "hand_l", "hand_r")] for pose in poses]


def select_window(key, attacker, victim, reach):
    # Match the first substantial response with the attacker's contact posture.
    # Tackles with equal-length roles already share a clock in the archive.
    base = victim[0]
    response = next((i for i in range(4, len(victim) - 4) if
                     max(MATH.vector_distance(victim[i][j], base[j]) for j in (1, 2)) > 18), len(victim) // 2)
    if key.startswith("Tackle") and abs(len(attacker) - len(victim)) <= 1:
        contact = min(response, len(attacker) - 3)
    else:
        def contact_cost(i):
            hit, hurt = attacker[i], victim[response]
            hand_gap = min(MATH.vector_distance(hand, torso) for hand in hit[3:] for torso in hurt[1:3])
            body_gap = MATH.vector_distance(hit[1], hurt[1])
            earliest = max(0, i - response)
            available = max(MATH.vector_distance(attacker[frame][0], victim[response - i + frame][0])
                            for frame in range(earliest, i + 1, 3))
            approach_gap = max(0, reach * .67 - available)
            victim_start = response - i + earliest
            playable_frames = min(len(attacker) - earliest, len(victim) - victim_start)
            short_take = max(0, 36 - playable_frames)
            return hand_gap + .23 * body_gap + 1.4 * approach_gap + 5 * short_take + .25 * i

        contact = min(range(5, len(attacker) - 5), key=contact_cost)
    pre = min(contact, response)
    start = min(range(contact - pre, max(contact - min(6, pre), contact - pre) + 1),
                key=lambda i: abs(MATH.vector_distance(attacker[i][0], victim[response - contact + i][0]) - reach))
    other = response - contact + start
    duration = min(len(attacker) - 1 - start, len(victim) - 1 - other, 90)
    if duration < 12:
        raise RuntimeError(f"{key} has neither role available for a complete contact window")
    return start, other, duration


def stage_clip(clip, mesh, start, duration, name, folder):
    pose = sample(clip, mesh)[start]
    root_yaw = POSES.get_bone_pose(pose, "root", LOCAL).rotation.rotator().yaw
    basis = unreal.Transform(rotation=unreal.Rotator(yaw=-root_yaw))
    tracks = set(clip.get_editor_property("data_model_interface").get_bone_track_names())
    bones = [bone for bone in POSES.get_bone_names(pose) if bone in tracks]

    def in_place(frame):
        transforms = {bone: POSES.get_bone_pose(frame, bone, LOCAL) for bone in bones}
        root = transforms[unreal.Name("root")]
        root.translation = unreal.Vector(0, 0, root.translation.z)
        transforms[unreal.Name("root")] = MATH.compose_transforms(root, basis)
        return transforms

    source, source_name = clip.get_path_name().split(".")[0].rsplit("/", 1)
    return combat["make_segment"](name, source, source_name, start, start + duration, 0, mesh,
        output=folder, root_motion=False, preserve_root=True, should_retarget=False, sample_local=in_place)


def build():
    pairs = list(source_pairs())
    paths = {key: [f"{ANIMS}/{group}/{stem}_{role}{suffix}" for role in "AV"] for key, group, stem, suffix, _ in pairs}
    stage_original_packages([p for pair in paths.values() for p in pair])
    sources = {key: [executions["required"](f"/Game/{p}", unreal.AnimSequence) for p in pair] for key, pair in paths.items()}
    vendor = executions["required"](MANNY, unreal.SkeletalMesh)
    rider = executions["required"](combat["library_tools"]["RIDER_MESH"], unreal.SkeletalMesh)
    sentry = executions["required"](executions["SENTRY_MESH"], unreal.SkeletalMesh)
    probe = next(iter(sources.values()))[0]
    rig_for = executions["rig_for"]
    vendor_rig = rig_for(vendor, probe, "PairedVendorManny", rig_folder=RIGS)
    rider_rig = rig_for(rider, probe, "PairedScarlett", rig_folder=RIGS)
    sentry_rig = rig_for(sentry, probe, "PairedSentry", rig_folder=RIGS)
    retarget = executions["retarget"]
    role_a = retarget([a for a, v in sources.values()], vendor, vendor_rig, rider, rider_rig, f"{RETARGETS}/Attacker", rig_folder=RIGS)
    role_v = retarget([v for a, v in sources.values()], vendor, vendor_rig, sentry, sentry_rig, f"{RETARGETS}/Victim", rig_folder=RIGS)

    clips, scenes = {}, {}
    for key, _, _, _, reach in pairs:
        a, v = sources[key]
        a_pose, v_pose = sample(a, vendor), sample(v, vendor)
        a_points, v_points = landmarks(a_pose), landmarks(v_pose)
        a_start, v_start, length = select_window(key, a_points, v_points, reach)
        attacker = stage_clip(role_a[a.get_path_name()], rider, a_start, length, key, f"{DEST}/Attacker")
        victim = stage_clip(role_v[v.get_path_name()], sentry, v_start, length, key, f"{DEST}/Victim")

        a_root = POSES.get_bone_pose(a_pose[a_start], "root", LOCAL)
        v_root = POSES.get_bone_pose(v_pose[v_start], "root", LOCAL)
        a_yaw = a_root.rotation.rotator().yaw
        yaw = unreal.Rotator(yaw=-90 - a_yaw)
        def offset(point, origin):
            return MATH.greater_greater_vector_rotator(unreal.Vector(point.x - origin.x, point.y - origin.y, 0), yaw)

        a_id, v_id = f"Paired/{key}/Attacker", f"Paired/{key}/Victim"
        clips[a_id], clips[v_id] = attacker, victim
        scene = unreal.ScalebornPairedScene()
        scene.set_editor_properties(dict(
            attacker_clip=a_id, victim_clip=v_id,
            victim_offset=offset(v_root.translation, a_root.translation),
            victim_yaw=MATH.normalize_axis(v_root.rotation.rotator().yaw - a_yaw),
            attacker_travel=[offset(p[0], a_root.translation) for p in a_points[a_start:a_start + length + 1]],
            victim_travel=[offset(p[0], v_root.translation) for p in v_points[v_start:v_start + length + 1]],
        ))
        scenes[key] = scene
        unreal.log(f"PAIRED {key} stage={scene.victim_offset.length():.0f}cm duration={length/FPS:.2f}s")

    library = combat["library_tools"]["get_or_create_library"](f"{DEST}/DA_ScarlettPairedActions")
    library.set_editor_properties(dict(clips=clips, paired_scenes=scenes))
    if not ASSETS.save_loaded_asset(library, False):
        raise RuntimeError("Could not save paired actions library")
    unreal.log(f"BAKED {len(scenes)} complete scenes and {len(clips)} role animations")


if __name__ == "__main__":
    build()
