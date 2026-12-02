"""Retarget the supplied Mixamo hits onto compatible population enemy skeletons."""

import json
from math import ceil
import os
import sys
import traceback
from pathlib import Path

import unreal

sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_bitpart_population import (ASSETS, BONE_MAP, FPS, POSES, PROJECT, WORLD, Retarget,
                                      inverse, mul, quat, require)
from build_population_animations import canonical


SOURCE = "/Game/ScalebornAnimationSources/Mixamo"
ENEMIES = "/Game/Scaleborn/World/Population/Enemies"
SENTRY = "/Game/Scaleborn/World/Population/Sentry"
PREFIX = "A_SuppliedHit"
# Trim anticipation and recovery around the impact so the enemy can resume combat.
REACTIONS = {
    "Front": ("Taking_Punch", .40, 1.11),
    "Left": ("Rib_Hit", 0.0, .83),
    "Heavy": ("Big_Body_Blow", .24, 1.13),
    "Bite": ("Getting_Bit", .40, 1.48),
}
NON_HUMANOID = {
    "Cinder_Hellhound", "Crimson_Eyed_Hellhound", "Fire_Demon_Hellhound",
    "Headless_Horseman", "Hellhound_Vendor_Rig", "Neon_Ironfang_Tiger", "Shardbound_Wraith",
}


def samples(mesh, source, bone_map):
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh, should_retarget=False)
    bones = set(bone_map.values())
    motions = {}
    for label, (name, start, end) in REACTIONS.items():
        clip = require(f"{SOURCE}/MX_Hit_Reactions_{name}")
        if clip.get_editor_property("skeleton") != mesh.get_editor_property("skeleton"):
            raise RuntimeError(f"Wrong skeleton for {name}")
        end = min(end, clip.get_play_length())
        count = ceil((end - start) * FPS)
        poses = [POSES.get_anim_pose_at_time(clip, min(start + frame / FPS, end), options)
                 for frame in range(count + 1)]
        motions[label] = [{bone: POSES.get_bone_pose(pose, bone, WORLD) for bone in bones} for pose in poses]
    motions["Right"] = mirror(motions["Left"], source, bone_map)
    return motions


def mirror(frames, reference, bone_map):
    left, right = (reference[bone_map[side + "upleg"]].translation for side in ("left", "right"))
    axis = (left - right).normal()
    dot = unreal.MathLibrary.dot_vector_vector
    opposite = {}
    for key, bone in bone_map.items():
        counterpart = "right" + key[4:] if key.startswith("left") else "left" + key[5:] if key.startswith("right") else key
        opposite[bone] = bone_map.get(counterpart, bone)
    result = []
    for frame in frames:
        sample = {}
        for bone, other in opposite.items():
            delta = mul(quat(frame[other].rotation), inverse(quat(reference[other].rotation)))
            vector = unreal.Vector(*delta[:3])
            rotation = axis * (2 * dot(vector, axis)) - vector
            position = frame[other].translation - reference[other].translation
            transform = unreal.Transform()
            transform.rotation = unreal.Quat(*mul((*rotation.to_tuple(), delta[3]), quat(reference[bone].rotation)))
            transform.translation = reference[bone].translation + position - axis * (2 * dot(position, axis))
            sample[bone] = transform
        result.append(sample)
    return result


def main():
    mesh = require(f"{SOURCE}/SK_MixamoReference")
    pose = POSES.get_reference_pose(mesh.get_editor_property("skeleton"))
    names = {canonical(bone): bone for bone in POSES.get_bone_names(pose)}
    aliases = {"spine01": "spine1", "spine02": "spine2", "chest": "spine2"}
    bone_map = {key: names[aliases.get(key, key)] for key in BONE_MAP if aliases.get(key, key) in names}
    reference = {bone: POSES.get_bone_pose(pose, bone, WORLD) for bone in set(bone_map.values())}
    motions = samples(mesh, reference, bone_map)
    folders = {path.rsplit("/", 1)[0] for path in ASSETS.list_assets(ENEMIES, recursive=True)
               if path.rsplit("/", 1)[-1] == "SK_Model.SK_Model"}
    selected = set(filter(None, os.environ.get("SCALEBORN_REACTION_ENEMIES", "").split(",")))
    report = {"enemies": {}, "skipped": {}, "errors": {}}
    for folder in sorted(folders):
        name = folder.rsplit("/", 1)[-1]
        if selected and name not in selected:
            continue
        if name in NON_HUMANOID:
            report["skipped"][name] = "Uses its creature reactions"
            continue
        try:
            rig = Retarget(require(f"{folder}/SK_Model"), require(f"{folder}/A_GatherIdle"), mesh, bone_map)
        except ValueError as problem:
            report["skipped"][name] = str(problem)
            continue
        try:
            report["enemies"][name] = {label: rig.write(folder, label, reference, frames, PREFIX)
                                      for label, frames in motions.items()}
        except Exception:
            report["errors"][name] = traceback.format_exc()
            unreal.log_error(report["errors"][name])
    if not selected or "Sentry" in selected:
        sentry_mesh = require("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple")
        idle = require("/Game/Scaleborn/Rider/Fab/Paragon/SentryIdle")
        aliases = {key: canonical(bone) for key, bone in BONE_MAP.items()}
        rig = Retarget(sentry_mesh, idle, mesh, bone_map, aliases)
        report["enemies"]["Sentry"] = {label: rig.write(SENTRY, label, reference, frames, PREFIX)
                                      for label, frames in motions.items()}
    report["passed"] = bool(report["enemies"]) and not report["errors"]
    (PROJECT / "Saved/enemy_hit_reactions.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    assert report["passed"], report["errors"]
    unreal.log(f"Retargeted supplied reactions onto {len(report['enemies'])} enemy skeletons")


if __name__ == "__main__":
    main()
