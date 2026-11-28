"""Bake Scarlett's playable strikes from the installed Close Combat Bundle."""

import runpy
from pathlib import Path

import unreal


combat = runpy.run_path(str(Path(__file__).with_name("build_motifect_combat.py")))
library = combat["library_tools"]
bundle = "/Game/Close_Combat_Bundle"
punch = f"{bundle}/SteelPunchPack/Anims/Attacks"
sabre = f"{bundle}/Saber_Warrior_Pack/Animations/Attacks"
sword = f"{library['OUTPUT']}/Retargeted/Sword"

# Inclusive source frames at 30 FPS and the fraction of authored horizontal travel to keep.
STRIKES = (
    ("PunchJab", punch, "AS_Forward_Punch_1", 0, 12, 0.40),
    ("PunchCross", punch, "AS_Forward_Punch_2", 1, 18, 0.45),
    ("PunchFrontKick", punch, "AS_Front_Kick", 3, 31, 0.50),
    ("SwordSlash", sword, "SingleAttack1", 1, 26, 0.65),
    ("SwordAdvance", sword, "Attack1", 1, 28, 0.40),
    ("SwordSweep", sword, "Attack4", 1, 24, 0.36),
)
DUAL_LUNGE = ("DualLunge", combat["dual"], "Anim_Attack_05", 6, 29, 0.34)
SABRE_STRIKES = (
    ("SabreSlash", sabre, "AS_SW_Simple_Attack_1", 0, 23, 0.30),
    ("SabreAdvance", sabre, "AS_SW_Simple_Attack_2", 0, 26, 0.30),
    ("SabreSweep", sabre, "AS_SW_Simple_Attack_3", 2, 26, 0.38),
)


def reflect(point):
    return unreal.Vector(-point.x, point.y, point.z)


def opposite_side(bone):
    name = str(bone)
    # Finger, twist and IK hand bones use the same side suffix as the limbs.
    if name.endswith(("_l", "_r")):
        return unreal.Name(name[:-1] + ("r" if name.endswith("_l") else "l"))
    return bone


def left_hand_sampler(mesh):
    """Mirror the Sabre attacks to Scarlett's existing left-hand draw and sheath."""
    component = unreal.new_object(unreal.SkeletalMeshComponent)
    component.set_skeletal_mesh_asset(mesh)
    poses = unreal.AnimPoseExtensions
    math = unreal.MathLibrary
    space = unreal.AnimPoseSpaces.WORLD
    mapping = None

    def sample(pose):
        nonlocal mapping
        if mapping is None:
            names = set(poses.get_bone_names(pose))
            mapping = {}
            for bone in names:
                opposite = opposite_side(bone)
                if opposite not in names:
                    opposite = bone
                rest = poses.get_ref_bone_pose(pose, bone, space)
                opposite_rest = poses.get_ref_bone_pose(pose, opposite, space)
                mapping[bone] = (component.get_parent_bone(bone), opposite, rest.rotation,
                                 math.quat_inversed(opposite_rest.rotation),
                                 rest.translation - reflect(opposite_rest.translation))
        mirrored = {}
        for bone, (_, opposite, rest_rotation, inverse_rest, offset) in mapping.items():
            source = poses.get_bone_pose(pose, opposite, space)
            delta = source.rotation * inverse_rest
            result = unreal.Transform()
            result.translation = reflect(source.translation) + offset
            result.rotation = unreal.Quat(delta.x, -delta.y, -delta.z, delta.w) * rest_rotation
            result.scale3d = source.scale3d
            mirrored[bone] = result
        return {bone: math.make_relative_transform(mirrored[bone], mirrored[parent])
                if parent in mirrored else mirrored[bone] for bone, (parent, *_) in mapping.items()}

    return sample


def main():
    mesh = library["require_asset"](library["RIDER_MESH"])
    bake = combat["make_segment"]
    prefix = library["BUNDLE_COMBAT_PREFIX"]
    output = library["BUNDLE_COMBAT_FOLDER"]
    clips = {prefix + strike[0]: bake(*strike, mesh, output=output) for strike in STRIKES}
    clips[prefix + DUAL_LUNGE[0]] = bake(*DUAL_LUNGE, mesh, output=output, animated_feet=True)
    sample_left = left_hand_sampler(mesh)
    clips.update({prefix + strike[0]: bake(*strike, mesh, output=output, sample_local=sample_left)
                  for strike in SABRE_STRIKES})
    combat["register_segments"](clips)


if __name__ == "__main__":
    main()
