"""Retarget selected Bitpart clips onto Scaleborn's humanoid residents."""

import json
from math import atan2, ceil, cos, sin, sqrt
import os
from pathlib import Path
import runpy
import shutil
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
VAULT = Path(os.environ.get("SCALEBORN_BITPART_CONTENT", PROJECT.parents[1] / "VaultCache/BitpartMabc070c72264V1/data/Content"))
DONOR = "/Game/HandyActionBase/Demo/Characters/Mannequins/Meshes/SKM_Manny"
POPULATION = "/Game/Scaleborn/World/Population/Villagers"
SOURCE_ROOT = Path("Bitpart-Medieval/Archetypes")
ASSETS = unreal.EditorAssetLibrary
POSES = unreal.AnimPoseExtensions
WORLD = unreal.AnimPoseSpaces.WORLD
LOCAL = unreal.AnimPoseSpaces.LOCAL
FPS = 30

BAKE = runpy.run_path(str(Path(__file__).with_name("build_population_animations.py")))
mul, inverse, quat = (BAKE[key] for key in ("multiply", "inverse", "quat"))
Rig = BAKE["Rig"]

MOTIONS = {
    "Shift": ("Townsperson", ("Fidget_Shift_001",)),
    "Yawn": ("Townsperson", ("Stand_Fidget_Yawn_001",)),
    "WipeBrow": ("Townsperson", ("Stand_Fidget_WipeBrow_HandR_001",)),
    "Scratch": ("Townsperson", ("Stand_Fidget_ScratchHead_HandR_001",)),
    "Stretch": ("Townsperson", ("Stand_Fidget_Long_Stretch_001",)),
    "Weed": ("Farmer", ("Stand_Trans_Weeding", "Weeding_Loop", "Weeding_Trans_Stand")),
    "Dance": ("BarPatron", ("Dance_Intro_01", "Dance_Loop_01", "Dance_Outro_01")),
}

RESIDENTS = {
    "Armored_Footman": ("Shift", "WipeBrow"),
    "Hooded_Wanderer": ("Yawn", "Stretch", "Scratch"),
    "Shadow_Rogue": ("Shift", "Scratch"),
    "Village_Elder_Rigged": ("Shift", "Yawn"),
    "Village_Girl_Rigged": ("Stretch", "Dance"),
    "Old_Woman_Rigged": ("WipeBrow", "Yawn"),
    "Peasant_Man_Rigged": ("WipeBrow", "Weed"),
    "Peasant_Woman_Rigged": ("Scratch", "Weed"),
    "Shepherd_Rigged": ("Stretch", "Weed"),
    "Dragon_Shield_Knight": ("Shift", "WipeBrow"),
    "Dark_Knight": ("Stretch", "Shift"),
    "Ice_Sorceress": ("Shift", "Stretch"),
    "Time_Guardian_Rigged": ("Shift", "WipeBrow"),
    "Hooded_Time_Keeper_Rigged": ("WipeBrow", "Stretch"),
    "Time_Executioner_Rigged": ("Shift", "Stretch"),
}

BONE_MAP = {
    "hips": "pelvis", "spine": "spine_01", "spine01": "spine_02", "spine1": "spine_02",
    "spine02": "spine_04", "spine2": "spine_04", "chest": "spine_05",
    "neck": "neck_01", "head": "head",
}
AIM_CHILDREN = {}
for side, suffix in (("left", "_l"), ("right", "_r")):
    limbs = {"arm": "upperarm", "forearm": "lowerarm", "hand": "hand",
             "upleg": "thigh", "leg": "calf", "foot": "foot", "toebase": "ball"}
    BONE_MAP.update({side + bone: source + suffix for bone, source in limbs.items()})
    AIM_CHILDREN.update({side + parent: side + child for parent, child in
                         (("arm", "forearm"), ("forearm", "hand"), ("upleg", "leg"), ("leg", "foot"))})


def require(path):
    asset = unreal.load_asset(path)
    if asset is None:
        raise RuntimeError(f"Missing {path}")
    return asset


def stage_sequences():
    for role, stems in MOTIONS.values():
        for stem in stems:
            relative = SOURCE_ROOT / f"Bitpart-{role}/Animation/AS_MM_{role}_{stem}.uasset"
            local = PROJECT / "Content" / relative
            if not local.is_file():
                vendor = VAULT / relative
                if not vendor.is_file():
                    raise FileNotFoundError(vendor)
                local.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(vendor, local)
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.scan_paths_synchronous(["/Game/Bitpart-Medieval"], force_rescan=True)


def rotation_between(a, b):
    a = a.normal()
    b = b.normal()
    dot = unreal.MathLibrary.dot_vector_vector(a, b)
    cross = unreal.MathLibrary.cross_vector_vector(a, b)
    if dot < -.999:
        axis = unreal.MathLibrary.cross_vector_vector(a, unreal.Vector(0, 0, 1)).normal()
        if axis.length() < .01:
            axis = unreal.Vector(1, 0, 0)
        return (*axis.to_tuple(), 0.)
    q = (*cross.to_tuple(), 1 + dot)
    length = sqrt(sum(x*x for x in q))
    return tuple(x / length for x in q) if length > .001 else (0., 0., 0., 1.)


def rot(q, v):
    x, y, z, _ = mul(mul(q, (*v.to_tuple(), 0)), inverse(q))
    return unreal.Vector(x, y, z)


def facing_rotation(source, target, bone_map):
    a = source[bone_map["leftupleg"]].translation - source[bone_map["rightupleg"]].translation
    b = target["leftupleg"].translation - target["rightupleg"].translation
    yaw = atan2(b.y, b.x) - atan2(a.y, a.x)
    return (0., 0., sin(yaw / 2), cos(yaw / 2))


def source_motion(mesh, reference, role, stems):
    frames = []
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh, should_retarget=False)
    source = {bone: POSES.get_bone_pose(reference, bone, WORLD) for bone in set(BONE_MAP.values())}
    for index, stem in enumerate(stems):
        path = f"/Game/{SOURCE_ROOT.as_posix()}/Bitpart-{role}/Animation/AS_MM_{role}_{stem}"
        clip = require(path)
        if clip.get_editor_property("skeleton") != mesh.get_editor_property("skeleton"):
            raise RuntimeError(f"The source mannequin skeleton did not resolve for {path}")
        length = clip.get_play_length()
        count = ceil(length * FPS)
        for frame in range(int(index > 0), count + 1):
            pose = POSES.get_anim_pose_at_time(clip, min(length, frame / FPS), options)
            frames.append({bone: POSES.get_bone_pose(pose, bone, WORLD) for bone in source})
    if len(frames) <= FPS:
        raise RuntimeError(f"{role} sequence did not contain enough samples")
    return source, frames


class Retarget:
    def __init__(self, mesh, idle, mannequin, bone_map=BONE_MAP, target_aliases=None):
        self.target = Rig(mesh, idle)
        self.bone_map = bone_map
        target_aliases = target_aliases or {}
        self.mapped = {key: self.target.bones[target_aliases.get(key, key)] for key in bone_map
                       if target_aliases.get(key, key) in self.target.bones}
        required = {"hips", "leftupleg", "rightupleg", "leftarm", "rightarm", "leftfoot", "rightfoot"}
        if not required <= self.mapped.keys() or len(self.mapped) < 14:
            raise ValueError(f"Could not map the humanoid joints of {mesh.get_path_name()}")
        self.locals = {str(b): POSES.get_bone_pose(self.target.pose, b, LOCAL) for b in POSES.get_bone_names(self.target.pose)}
        self.rest = {key: POSES.get_bone_pose(self.target.pose, bone, WORLD) for key, bone in self.mapped.items()}
        self.scale = self.target.height / (2 * mannequin.get_bounds().box_extent.z)
        component = unreal.new_object(unreal.SkeletalMeshComponent)
        component.set_skeletal_mesh_asset(mesh)
        self.parents = {bone: str(component.get_parent_bone(bone)) for bone in self.locals}

    def write(self, folder, motion, source, frames, prefix="A_Bitpart"):
        bone_map = self.bone_map
        axis = facing_rotation(source, self.rest, bone_map)
        reference = {}
        reverse = {}
        for key, bone in self.mapped.items():
            source_key = bone_map[key]
            target_rotation = quat(self.rest[key].rotation)
            child = AIM_CHILDREN.get(key)
            if child in self.rest:
                direction = self.rest[child].translation - self.rest[key].translation
                aim = rot(axis, source[bone_map[child]].translation - source[source_key].translation)
                if min(aim.length(), direction.length()) > .001:
                    target_rotation = mul(rotation_between(direction, aim), target_rotation)
            name = str(bone)
            reference[name] = target_rotation
            reverse[name] = key

        name = f"{prefix}{motion}"
        path = f"{folder}/{name}"
        asset = unreal.load_asset(path) if ASSETS.does_asset_exist(path) else None
        if asset is None:
            factory = unreal.AnimSequenceFactory()
            factory.set_editor_property("target_skeleton", self.target.skeleton)
            factory.set_editor_property("preview_skeletal_mesh", self.target.mesh)
            asset = BAKE["TOOLS"].create_asset(name, folder, unreal.AnimSequence, factory)
        if asset is None or asset.get_editor_property("skeleton") != self.target.skeleton:
            raise RuntimeError(f"Could not create {path} on the resident's skeleton")

        tracks = {bone: ([], [], []) for bone in reverse}
        pelvis = bone_map["hips"]
        root = source[pelvis].translation
        first = frames[0][pelvis].translation
        for pose in frames:
            desired = {}

            def world(bone):
                if bone in desired:
                    return desired[bone]
                if bone not in self.locals:
                    return (0., 0., 0., 1.)
                if bone in reverse:
                    key = bone_map[reverse[bone]]
                    delta = mul(quat(pose[key].rotation), inverse(quat(source[key].rotation)))
                    result = mul(mul(axis, mul(delta, inverse(axis))), reference[bone])
                else:
                    result = mul(world(self.parents[bone]), quat(self.locals[bone].rotation))
                desired[bone] = result
                return result

            for bone, (positions, rotations, scales) in tracks.items():
                parent = inverse(world(self.parents[bone]))
                local = self.locals[bone]
                position = local.translation
                if reverse[bone] == "hips":
                    moved = pose[pelvis].translation
                    offset = moved - first
                    height = moved.z - root.z
                    slide = rot(axis, unreal.Vector(offset.x, offset.y, 0)) * .3
                    limit = self.target.height * .085
                    displacement = slide * self.scale
                    if displacement.length() > limit:
                        displacement = displacement.normal() * limit
                    displacement.z = max(-.38*self.target.height, min(.09*self.target.height, height*self.scale))
                    scale = self.rest["hips"].scale3d.z / local.scale3d.z
                    position = position + rot(parent, displacement) / max(abs(scale), 1e-5)
                positions.append(position)
                rotations.append(unreal.Quat(*mul(parent, world(bone))))
                scales.append(local.scale3d)

        controller = asset.get_editor_property("controller")
        existing = set(map(str, asset.get_editor_property("data_model_interface").get_bone_track_names()))
        controller.open_bracket(f"Retarget {motion}", False)
        try:
            controller.set_frame_rate(unreal.FrameRate(FPS, 1), False)
            controller.set_number_of_frames(unreal.FrameNumber(len(frames) - 1), False)
            for bone, data in tracks.items():
                if bone not in existing and not controller.add_bone_curve(bone, False):
                    raise RuntimeError(f"Could not add {path}/{bone}")
                if not controller.set_bone_track_keys(bone, *data, False):
                    raise RuntimeError(f"Could not save keys for {path}/{bone}")
        finally:
            controller.close_bracket(False)
        if not ASSETS.save_loaded_asset(asset, False) or abs(asset.get_play_length() - (len(frames)-1)/FPS) > .04:
            raise RuntimeError(f"Could not verify {path}")
        options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=self.target.mesh)
        samples = [POSES.get_anim_pose_at_time(asset, asset.get_play_length()*time, options)
                   for time in (0, .2, .4, .6, .8, 1)]
        moving = 0
        for bone in tracks:
            poses = [POSES.get_bone_pose(sample, bone, LOCAL) for sample in samples]
            first = poses[0]
            start = quat(first.rotation)
            if any(abs(sum(a*b for a, b in zip(start, quat(pose.rotation)))) < .9998
                   or (pose.translation-first.translation).length() > 1e-4 for pose in poses[1:]):
                moving += 1
        if moving < 4:
            raise RuntimeError(f"Expected body motion on {path}, found {moving} moving tracks")
        return {"seconds": round(asset.get_play_length(), 3), "tracks": len(tracks), "moving_tracks": moving,
                "source_frames": len(frames)}


def main():
    stage_sequences()
    mannequin = require(DONOR)
    ref = POSES.get_reference_pose(mannequin.get_editor_property("skeleton"))
    motions = {label: source_motion(mannequin, ref, *sources) for label, sources in MOTIONS.items()}
    report = {"characters": {}, "errors": {}}
    for name, activities in RESIDENTS.items():
        folder = f"{POPULATION}/{name}"
        try:
            rig = Retarget(require(f"{folder}/SK_Model"), require(f"{folder}/A_GatherIdle"), mannequin)
            report["characters"][name] = {activity: rig.write(folder, activity, *motions[activity]) for activity in activities}
            unreal.log(f"Scaleborn Bitpart retargeted {name} with {len(activities)} routines")
        except Exception:
            report["errors"][name] = traceback.format_exc()
            unreal.log_error(report["errors"][name])
    report["passed"] = len(report["characters"]) == len(RESIDENTS) and not report["errors"]
    (PROJECT / "Saved/bitpart_population_retarget.json").write_text(json.dumps(report, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
