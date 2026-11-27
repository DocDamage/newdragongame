"""Keep the Dragon Ride saddle pose while reusing its bow release in each aim direction."""

import runpy
from pathlib import Path

import unreal


combat = runpy.run_path(str(Path(__file__).with_name("build_motifect_combat.py")))
library = combat["library_tools"]
source = "/Game/Dragon_Ride_Animation/Animations/Bow_Arrow"
output = library["OUTPUT"] + "/Weapons/MountedBow"
prefix = "Fab/MountedBow/"
directions = ("Forward", "Left", "Right", "Down_Left", "Down_Right", "Down_Full_Left", "Down_Full_Right")


def main():
    require = library["require_asset"]
    mesh = require(library["RIDER_MESH"])
    pose = unreal.AnimPoseExtensions
    math = unreal.MathLibrary
    local = unreal.AnimPoseSpaces.LOCAL
    # The runtime retargets pelvis and limb translations when it evaluates the baked clip.
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh, evaluation_type=unreal.AnimDataEvalType.COMPRESSED,
                                               should_retarget=False)
    shoot = require(source + "/Shoot/AS_Shoot")
    equip = require(source + "/Enquip__UnEquip/AS_Equip")
    component = unreal.new_object(unreal.SkeletalMeshComponent)
    component.set_skeletal_mesh_asset(mesh)

    def get_pose(clip, time):
        frame = pose.get_anim_pose_at_time(clip, time, options)
        return {bone: pose.get_bone_pose(frame, bone, local) for bone in pose.get_bone_names(frame)}

    start = get_pose(shoot, 0)
    upper_body = {unreal.Name("spine_01")}
    # Bone names are in parent order. Leave the hips and legs exactly on the saddle.
    for bone in start:
        if component.get_parent_bone(bone) in upper_body:
            upper_body.add(bone)
    inverses = {bone: math.quat_inversed(start[bone].rotation) for bone in upper_body}
    held = get_pose(equip, equip.get_play_length())
    bake = combat["make_segment"]
    seated = dict(output=output, root_motion=False, preserve_root=True, should_retarget=False)
    clips = {prefix + "Held": bake("Held", source + "/Enquip__UnEquip", "AS_Equip", 13, 25, 0, mesh,
                                  sample_local=lambda _: held, **seated)}

    def release_sampler(aim):
        def sample(frame):
            result = aim.copy()
            for bone in upper_body:
                moving = pose.get_bone_pose(frame, bone, local)
                base = aim[bone]
                value = unreal.Transform()
                value.translation = base.translation + (moving.translation - start[bone].translation)
                value.rotation = base.rotation * (inverses[bone] * moving.rotation)
                value.scale3d = base.scale3d
                result[bone] = value
            return result

        return sample

    for direction in directions:
        name = "Release" + direction.replace("_", "")
        aim = get_pose(require(source + "/Offset/AS_Aim_" + direction), 0)
        clips[prefix + name] = bake(name, source + "/Shoot", "AS_Shoot", 0, 32, 0, mesh,
                                    sample_local=release_sampler(aim), **seated)
    combat["register_segments"](clips, library["WEAPON_LIBRARY"])


if __name__ == "__main__":
    main()
