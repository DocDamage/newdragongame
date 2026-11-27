"""Bake Scarlett's short combo, bow-melee and airborne clips from the installed Fab packs."""

import runpy
from pathlib import Path

import unreal


tools = runpy.run_path(str(Path(__file__).with_name("build_motifect_combat.py")))
library = tools["library_tools"]
close_combat = runpy.run_path(str(Path(__file__).with_name("build_close_combat.py")))
prefix = "Fab/AgileCombat/"
rider = library["OUTPUT"]
output = rider + "/Fab/AgileCombat"
steel = "/Game/Close_Combat_Bundle/SteelPunchPack/Anims"
warrax = "/Game/Close_Combat_Bundle/Warrax_Pack/Animations"
sabre = "/Game/Close_Combat_Bundle/Saber_Warrior_Pack/Animations/Attacks"
motifect = library["MOTIFECT_FOLDER"]
archery = rider + "/Fab/Archery"

# The contact fraction identifies the strike in the source take. Keep only the windup and follow-through.
STRIKES = (
    ("Elbow", motifect, "muay_thai_elbow_cut", 0.53, 10, 13, True),
    ("Knee", motifect, "muay_thai_knee_clinch", 0.44, 12, 15, True),
    ("Sweep", steel + "/Attacks", "AS_Sweep_Kick", 0.38, 10, 16, True),
    ("SwordReverse", rider + "/Retargeted/Sword", "AttackA3", 0.35, 9, 15, True),
    ("AxeChase", warrax, "AS_Warrax_Single_Attack_1", 0.43, 12, 19, True),
    ("AirPunch", steel + "/Attacks", "AS_Fast_Jump_Punch", 0.29, 9, 13, False),
    ("AirKick", motifect, "tkd_jump_front_kick", 0.48, 10, 16, False),
    ("AirSpin", motifect, "tkd_jump_spinning_kick", 0.51, 10, 17, False),
    ("AirAxe", warrax, "AS_Warrax_Jump_attack", 0.48, 13, 17, False),
    ("AirBlade", sabre, "AS_SW_Jump_Attack1", 0.44, 13, 16, False),
    ("AirEvade", steel + "/Dodge_Roll", "AS_Acrobatic_Dodge_F", 0.43, 9, 21, False),
)


def main():
    require = library["require_asset"]
    mesh = require(library["RIDER_MESH"])
    poses = unreal.AnimPoseExtensions
    local = unreal.AnimPoseSpaces.LOCAL
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh, evaluation_type=unreal.AnimDataEvalType.COMPRESSED,
                                               should_retarget=False)
    bake = tools["make_segment"]
    left_hand = close_combat["left_hand_sampler"](mesh)
    clips = {}

    def segment(name, folder, source, start, end, root_motion, sample=None):
        clips[prefix + name] = bake(name, folder, source, start, end, 0.42 if root_motion else 0, mesh,
                                    output=output, root_motion=root_motion, sample_local=sample, should_retarget=False)

    for name, folder, source, fraction, windup, follow, root_motion in STRIKES:
        last = round(require(f"{folder}/{source}").get_play_length() * 30)
        contact = round(last * fraction)
        start, end = max(0, contact - windup), min(last, contact + follow)
        segment(name, folder, source, start, end, root_motion)
        if name == "AirBlade":
            segment("AirSabre", folder, source, start, end, False, left_hand)

    def local_pose(clip, time):
        pose = poses.get_anim_pose_at_time(clip, time, options)
        return {bone: poses.get_bone_pose(pose, bone, local) for bone in poses.get_bone_names(pose)}

    component = unreal.new_object(unreal.SkeletalMeshComponent)
    component.set_skeletal_mesh_asset(mesh)
    relaxed = local_pose(require(archery + "/Ready"), 0)
    torso = {unreal.Name("spine_01")}
    for bone in relaxed:
        if component.get_parent_bone(bone) in torso:
            torso.add(bone)

    def bow_kick(pose):
        return {bone: relaxed[bone] if bone in torso else poses.get_bone_pose(pose, bone, local)
                for bone in relaxed}

    segment("BowKick", steel + "/Attacks", "AS_Front_Kick", 4, 30, True, bow_kick)
    segment("BowSweep", steel + "/Attacks", "AS_Sweep_Kick", 3, 27, True, bow_kick)

    fall_path = "/Game/BowAnimationPack/Anim/Anim_BOW_Jump_Fall_Loop"
    if not unreal.EditorAssetLibrary.does_asset_exist(fall_path):
        fall_path = rider + "/Fab/Recovery/FallLoop"
    fall = require(fall_path)
    legs = local_pose(fall, fall.get_play_length() * 0.35)

    def air_bow(pose):
        return {bone: poses.get_bone_pose(pose, bone, local) if bone in torso else legs[bone]
                for bone in legs}

    for alias, source, last in (("AirBowDraw", "Draw", 9), ("AirBowHold", "Ready", 30), ("AirBowRelease", "Release", 10)):
        segment(alias, archery, source, 0, last, False, air_bow)

    tools["register_segments"](clips, library["WEAPON_LIBRARY"])


if __name__ == "__main__":
    main()
