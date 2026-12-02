"""Author boss combat clips on the supplied FBX skeletons. Run from the project directory in Blender."""

import json
import math
import os
from pathlib import Path
import re

import bpy
from mathutils import Matrix, Vector


VAULT = Path.cwd().parent.parent / "VaultCache/FabLibrary"
OUT = Path.cwd() / "Saved/BossImport"
FPS = 30
EXTENDED_ONLY = os.environ.get("SCALEBORN_BOSS_NEW_CLIPS_ONLY") == "1"
BITE_ONLY = os.environ.get("SCALEBORN_SPIDER_BITE_ONLY") == "1"
BITE_DURATION = 1.16
FORWARD = Vector((0, -1, 0))
UP = Vector((0, 0, 1))
LEFT = Vector((1, 0, 0))
BOSSES = {
    # Pack prefix, facing in Blender's source scene, idle silhouette height in metres.
    "Empress": ("Abyssal_Empress", 0, 2.95),
    "Reaper": ("Abyssal_Reaper", -90, 4.1),
    "Pharaoh": ("Ammit_s_Bloodline", -90, 3.7),
    "Vaelith": ("Vaelith", -90, 2.9),
    "Revenant": ("Bloodfrost_Revenant", -90, 4.15),
    "Spider": ("Demonic_Spider", -90, 3.45),
    "Infernal": ("Infernal_Dragon_Demon", 0, 5.85),
}

EXTENDED_DURATIONS = {
    "Challenge": 2.35, "Taunt": 1.54, "PhaseThreat": 1.76,
    "ComboOpen": 1.01, "ComboCross": .89, "ComboBreak": 1.34, "ComboFinish": 1.25, "ComboRecover": 1.0,
    "PhaseStrike": 1.46, "PhaseRecover": .89,
    "SuperCharge": 1.83, "SuperFirst": 1.30, "SuperFinal": 1.85, "SuperRecover": 1.62,
}
AERIAL_DURATIONS = {"AerialRise": .91, "AerialDive": 1.20, "AerialLand": .99}
AERIAL_BOSSES = {"Reaper", "Vaelith", "Infernal"}


def export_fbx(path, rig, mesh, animated=False):
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    mesh.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.export_scene.fbx(
        filepath=str(path), use_selection=True, object_types={"ARMATURE", "MESH"},
        axis_forward="-Y", axis_up="Z", apply_scale_options="FBX_SCALE_NONE", add_leaf_bones=False,
        bake_anim=animated, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False,
        bake_anim_use_all_actions=False, bake_anim_force_startend_keying=True,
        bake_anim_step=1, bake_anim_simplify_factor=0.0,
    )


def anatomy(rig, kind):
    names = {re.sub(r"[ .-]", "", re.sub(r"\.\d+$", "", b.name)).lower(): b.name for b in rig.pose.bones}
    prefix = "Bip01" if "bip01pelvis" in names else "Bip001"

    def b(suffix):
        return names.get((prefix + suffix).lower())

    joints = {
        "root": "biped_com" if kind == "Spider" else "Root" if kind == "Revenant" else b(""),
        "hip": "biped_com" if kind == "Spider" else b("Pelvis"),
        "chest": "spine_biped1" if kind == "Spider" else b("Spine2") or b("Spine1"),
        "head": "spine_biped2" if kind == "Spider" else b("Head"),
    }
    for side in ("L", "R"):
        joints[side + "arm"] = f"arm_{side}_biped1" if kind == "Spider" else b(side + "UpperArm")
        joints[side + "elbow"] = f"arm_{side}_biped2" if kind == "Spider" else b(side + "Forearm")
        joints[side + "hand"] = f"arm_{side}_biped4" if kind == "Spider" else b(side + "Hand")
        wing = f"{side}_Wing01" if kind == "Infernal" else f"Bone_Wing_{side}_01"
        joints[side + "wing"] = wing if wing in rig.pose.bones else None
    if kind == "Spider":
        for side in ("L", "R"):
            joints[side + "fang"] = f"Big_{side}_mouth"
            joints[side + "small_fang"] = f"Small_{side}_mouth"
    legs = []
    for index, side in enumerate(("L", "R")):
        if kind == "Spider":
            for slot, row in enumerate(("front", "center", "back")):
                legs.append((tuple(f"leg_{side}_{row}_biped{joint}" for joint in (1, 2, 3)), (index + slot) % 2))
        elif b(side + "Foot"):
            legs.append(((b(side + "Thigh"), b(side + "Calf"), b(side + "Foot")), index))
    if any(not joints[joint] for joint in ("root", "hip", "chest", "head", "Larm", "Rarm", "Lhand", "Rhand")):
        raise RuntimeError(f"Incomplete joint mapping for {kind}: {joints}")
    return joints, legs


class Pose:
    def __init__(self, rig, joints, height, kind):
        self.rig = rig
        self.joints = joints
        self.height = height
        self.kind = kind
        self.base = {b.name: b.matrix_basis.copy() for b in rig.pose.bones}
        axes = rig.matrix_world.to_3x3()
        self.inverse_axes = axes.inverted()
        self.forward = (self.inverse_axes @ FORWARD).normalized()
        self.left = (self.inverse_axes @ LEFT).normalized()
        self.up = (self.inverse_axes @ UP).normalized()
        self.death_lift = {}
        self.reset()
        self.neutral = {name: self.matrix(name).copy() for name in self.base}

    def reset(self):
        self.basis = self.base.copy()
        self.cached = {}

    def matrix(self, name):
        if name not in self.cached:
            b = self.rig.data.bones[name]
            options = {"parent_matrix": self.matrix(b.parent.name), "parent_matrix_local": b.parent.matrix_local} if b.parent else {}
            self.cached[name] = b.convert_local_to_pose(self.basis[name], b.matrix_local, **options)
        return self.cached[name]

    def set_matrix(self, name, matrix):
        b = self.rig.data.bones[name]
        options = {"parent_matrix": self.matrix(b.parent.name), "parent_matrix_local": b.parent.matrix_local} if b.parent else {}
        self.basis[name] = b.convert_local_to_pose(matrix, b.matrix_local, invert=True, **options)
        self.cached.clear()

    def shift(self, joint, forward=0, lift=0, lateral=0):
        name = self.joints[joint]
        p = self.matrix(name).copy()
        p.translation += self.inverse_axes @ ((FORWARD * forward + UP * lift + LEFT * lateral) * self.height)
        self.set_matrix(name, p)

    def rotate(self, joint, pitch=0, yaw=0, roll=0):
        name = self.joints[joint]
        if not name or not (pitch or yaw or roll):
            return
        p = self.matrix(name)
        spin = Matrix.Rotation(math.radians(yaw), 4, self.up) @ Matrix.Rotation(math.radians(pitch), 4, self.left) @ Matrix.Rotation(math.radians(roll), 4, self.forward)
        rotated = spin @ p
        rotated.translation = p.translation
        self.set_matrix(name, rotated)

    def aim_bone(self, bone, child, destination):
        p = self.matrix(bone)
        current = self.matrix(child).translation - p.translation
        wanted = destination - p.translation
        if min(current.length, wanted.length) < 1e-6:
            return
        rotated = current.rotation_difference(wanted).to_matrix().to_4x4() @ p
        rotated.translation = p.translation
        self.set_matrix(bone, rotated)

    def plant(self, chain, forward, lift, lateral=0):
        upper, lower, ankle = chain
        a, b, c = [self.matrix(n).translation for n in chain]
        goal = self.neutral[ankle].translation + self.inverse_axes @ ((FORWARD * forward + UP * lift + LEFT * lateral) * self.height)
        u, v = (b - a).length, (c - b).length
        axis = (goal - a).normalized()
        distance = max(abs(u - v) + 1e-5, min((goal - a).length, (u + v) * .994))
        if distance < 1e-5 or axis.length < .9:
            return
        knee_dir = b - a
        knee_dir = (knee_dir - axis * knee_dir.dot(axis)).normalized()
        if knee_dir.length < .9:
            knee_dir = (self.forward - axis * self.forward.dot(axis)).normalized()
        along = (u*u - v*v + distance*distance) / (2 * distance)
        elbow = a + axis * along + knee_dir * math.sqrt(max(0, u*u - along*along))
        self.aim_bone(upper, lower, elbow)
        self.aim_bone(lower, ankle, a + axis * distance)
        foot = self.neutral[ankle].copy()
        foot.translation = self.matrix(ankle).translation
        self.set_matrix(ankle, foot)

    def follow(self, follower, driver):
        if follower in self.base and driver in self.base:
            self.set_matrix(follower, self.matrix(driver) @ self.neutral[driver].inverted_safe() @ self.neutral[follower])

    def bind_attachments(self):
        if self.kind == "Revenant":
            for side in ("L", "R"):
                for label in ("UpperArm", "Forearm", "Hand"):
                    self.follow(f"Bone001-{side}-{label}", f"Bip001-{side}-{label}")
            self.follow("Bone001-Sword", "Bip001-R-Hand")
            self.follow("Bone001-Shield", "Bip001-L-Hand")
        elif self.kind == "Vaelith":
            self.follow("Bip001 Prop1.36", self.joints["Rhand"])
            self.follow("Bip001 Prop2.37", self.joints["Lhand"])
        elif self.kind == "Infernal":
            self.follow("L_Sward_Dummy", self.joints["Lhand"])
            self.follow("R_Sward_Dummy", self.joints["Rhand"])

    def bake(self, frame=None, last=None):
        self.bind_attachments()
        for bone in self.rig.pose.bones:
            loc, rot, scale = self.basis[bone.name].decompose()
            if last is not None and bone.name in last:
                rot.make_compatible(last[bone.name])
            if last is not None:
                last[bone.name] = rot.copy()
            bone.rotation_mode = "QUATERNION"
            bone.location, bone.rotation_quaternion, bone.scale = loc, rot, scale
            if frame is not None:
                for path in ("location", "rotation_quaternion", "scale"):
                    bone.keyframe_insert(data_path=path, frame=frame, group=bone.name)


# Each entry drives (chest turn, lead arm windup, opposite arm, wing motion).
STYLES = {
    "Empress": (36, -78, -38, 0),
    "Reaper": (55, -73, -28, 30),
    "Pharaoh": (32, -112, -53, 0),
    "Vaelith": (54, -70, -64, 0),
    "Revenant": (32, -75, -63, 0),
    "Spider": (7, -48, -56, 0),
    "Infernal": (44, -110, -65, 42),
}


# Opening gestures vary with the model's silhouette and weapons.
ENTRANCES = {
    # torso pitch, chest turn, left-arm rise, right-arm rise, hip lift
    "Empress": (-12, 24, 64, 30, .018),
    "Reaper": (-26, -22, 36, 106, .09),
    "Pharaoh": (15, -14, 91, 84, -.038),
    "Vaelith": (-11, 34, 36, 91, .015),
    "Revenant": (-10, -17, 93, 27, .043),
    "Spider": (-25, 0, 74, 71, .032),
    "Infernal": (-35, 4, 67, 78, .066),
}


def accent(t, start, peak, end):
    if t <= start or t >= end:
        return 0.0
    x = (t - start) / (peak - start) if t < peak else (end - t) / (end - peak)
    return x * x * (3.0 - 2.0 * x)


def footwork(pose, role, t, legs, wing):
    side = 1 if role == "StrafeLeft" else -1 if role == "StrafeRight" else 0
    back = side == 0
    push = accent(t, .01, .42, .86)
    settle = accent(t, .45, .74, 1.0)
    pose.shift("hip", forward=-.04 * push if back else 0, lift=-.031 * push + (.022 if legs else .059) * settle,
               lateral=side * .044 * push)
    pose.rotate("chest", -14 * push if back else 4 * push, side * 11 * push, -side * 15 * push)
    pose.rotate("head", 9 * push if back else -5 * push, -side * 10 * push)
    pose.rotate("Larm", -35 * push - 8 * settle, side * 18 * push, 20 * push)
    pose.rotate("Rarm", -29 * push - 12 * settle, side * 18 * push, -18 * push)
    pose.rotate("Lwing", -wing * .70 * push, wing * (.3 + .2 * side) * push)
    pose.rotate("Rwing", -wing * .70 * push, -wing * (.3 - .2 * side) * push)
    for chain, phase in legs:
        lead = phase == (1 if side < 0 else 0)
        step = accent(t, .02 if lead else .26, .34 if lead else .63, .77 if lead else 1.0)
        carry = accent(t, .08 if lead else .29, .52 if lead else .69, .91 if lead else 1.0)
        stride = carry * (.098 if pose.kind != "Spider" else .065)
        pose.plant(chain, -stride if back else 0, .058 * step, lateral=side * stride)


def follow_up(pose, t, legs, turn, wing):
    wind = accent(t, .0, .31, .54)
    cut = accent(t, .23, .52, .89)
    settle = accent(t, .50, .72, 1.0)
    # Wield the same scythe or scepter on the reverse swing. Paired claws and
    # blades can lead from the opposite hand for a different attack silhouette.
    mirrored = pose.kind in ("Pharaoh", "Vaelith", "Spider", "Infernal")
    lead_hand, off_hand, sign = ("L", "R", 1) if mirrored else ("R", "L", -1)
    pose.shift("hip", forward=-.021 * wind + .062 * cut, lift=-.034 * wind + (.047 if not legs else .015) * cut)
    pose.rotate("chest", 7 * wind + 25 * cut, -sign * turn * .83 * wind + sign * (turn + 21) * cut,
                sign * (17 * wind - 11 * settle))
    pose.rotate("head", -13 * cut, -sign * 19 * cut)
    pose.rotate(lead_hand + "arm", -49 * wind - 81 * cut, -sign * 59 * wind + sign * 57 * cut,
                sign * (27 * wind + 32 * cut))
    pose.rotate(lead_hand + "elbow", -40 * wind + 27 * cut, sign * 21 * cut)
    pose.rotate(off_hand + "arm", -27 * wind - 49 * cut, sign * 39 * wind - sign * 27 * cut, -sign * 28 * cut)
    pose.rotate("Lwing", -wing * .57 * wind + wing * .85 * cut, wing * .55 * cut)
    pose.rotate("Rwing", -wing * .57 * wind + wing * .85 * cut, -wing * .55 * cut)
    for chain, phase in legs:
        pose.plant(chain, .032 * cut if phase == (0 if mirrored else 1) else -.014 * cut, .018 * settle)


def rush(pose, t, legs, wing):
    gather = accent(t, .0, .22, .47)
    surge = accent(t, .18, .63, 1.0)
    pose.shift("hip", forward=-.04 * gather + .075 * surge, lift=-.047 * gather + (.035 if legs else .12) * surge)
    pose.rotate("chest", -12 * gather + 32 * surge, 12 * surge)
    pose.rotate("head", 9 * gather - 14 * surge)
    pose.rotate("Larm", -32 * gather - 82 * surge, 27 * surge, 21 * surge)
    pose.rotate("Rarm", 13 * gather - 69 * surge, -31 * surge, -17 * surge)
    pose.rotate("Lelbow", -28 * surge)
    pose.rotate("Relbow", -36 * surge)
    pose.rotate("Lwing", -wing * .87 * surge, wing * .67 * gather, wing * .43 * surge)
    pose.rotate("Rwing", -wing * .87 * surge, -wing * .67 * gather, -wing * .43 * surge)
    for chain, phase in legs:
        step = accent(t, .08 if phase == 0 else .31, .35 if phase == 0 else .55, .76 if phase == 0 else .94)
        pose.plant(chain, (.115 if phase == 0 else -.061) * step + .04 * surge, .10 * step)


def defend(pose, role, t, legs, wing):
    # The Revenant intercepts with its shield. Other rigs cross blades, claws, or forearms.
    guard = role != "GuardImpact"
    brace = accent(t, .0, .27 if guard else .18, 1.0)
    absorb = 0.0 if guard else accent(t, .0, .41, .92)
    shield = pose.kind == "Revenant"
    pose.shift("hip", forward=-.033 * brace - .038 * absorb, lift=-.055 * brace - .022 * absorb)
    pose.rotate("chest", (4 if shield else 16) * brace - 23 * absorb, (24 if shield else 8) * brace - 14 * absorb)
    pose.rotate("head", -8 * brace + 15 * absorb)
    pose.rotate("Larm", -(71 if shield else 56) * brace + 14 * absorb, -34 * brace, 17 * brace)
    pose.rotate("Rarm", -(25 if shield else 59) * brace + 18 * absorb, 26 * brace, -19 * brace)
    pose.rotate("Lelbow", -51 * brace + 19 * absorb)
    pose.rotate("Relbow", -47 * brace + 11 * absorb)
    pose.rotate("Lwing", 14 * brace if wing else 0, -wing * .70 * brace)
    pose.rotate("Rwing", 14 * brace if wing else 0, wing * .70 * brace)
    for chain, phase in legs:
        stance = (.029 if phase == 0 else -.022) * brace
        pose.plant(chain, stance, 0, lateral=stance * .3)


def alternate_strike(pose, role, t, legs, turn, wing):
    deception = role == "Feint"
    counter = role == "Counter"
    impact = .49 if counter else .58
    open_pose = accent(t, .01, .30 if deception else impact - .14, .72 if deception else impact)
    release = 0.0 if deception else accent(t, impact - .16, impact, .94)
    recoil = accent(t, .48, .78, 1.0)
    side = -1 if deception or pose.kind in ("Empress", "Reaper", "Revenant") else 1
    hand, off = ("R", "L") if side < 0 else ("L", "R")
    pose.shift("hip", -.041 * open_pose + .064 * release, -.044 * open_pose - .012 * recoil, side * .034 * release)
    pose.rotate("chest", -17 * open_pose + 27 * release, side * turn * open_pose - side * (turn + 27) * release,
                side * (14 * recoil + 9 * release))
    pose.rotate("head", 13 * open_pose - 9 * release, -side * 12 * open_pose)
    pose.rotate(hand + "arm", -(74 if counter else 57) * open_pose - 81 * release,
                side * (42 * open_pose - 79 * release), side * (18 * open_pose + 36 * release))
    pose.rotate(hand + "elbow", -49 * open_pose + 19 * release, -side * 31 * release)
    pose.rotate(off + "arm", -49 * open_pose - 22 * release, -side * 29 * open_pose, -side * 31 * recoil)
    pose.rotate("Lwing", wing * (.51 * release - .53 * open_pose), wing * .58 * open_pose)
    pose.rotate("Rwing", wing * (.51 * release - .53 * open_pose), -wing * .58 * open_pose)
    for chain, phase in legs:
        pose.plant(chain, .039 * release if phase == (0 if side > 0 else 1) else -.018 * open_pose, .015 * recoil)


def desperation(pose, t, legs, wing):
    wind = accent(t, .0, .49, .71)
    slam = accent(t, .40, .69, .91)
    strain = accent(t, .63, .85, 1.0)
    pose.shift("hip", -.063 * wind + .055 * slam, .079 * wind - .078 * slam - .038 * strain)
    pose.rotate("chest", -38 * wind + 54 * slam, 17 * wind - 19 * slam)
    pose.rotate("head", -23 * wind + 26 * slam)
    pose.rotate("Larm", -124 * wind - 73 * slam, -32 * wind + 39 * slam, 45 * wind + 19 * slam)
    pose.rotate("Rarm", -118 * wind - 71 * slam, 25 * wind - 37 * slam, -40 * wind - 18 * slam)
    pose.rotate("Lelbow", -37 * wind + 17 * slam)
    pose.rotate("Relbow", -31 * wind + 20 * slam)
    pose.rotate("Lwing", -wing * .86 * wind + wing * 1.22 * slam, wing * .84 * wind)
    pose.rotate("Rwing", -wing * .86 * wind + wing * 1.22 * slam, -wing * .84 * wind)
    for chain, phase in legs:
        pose.plant(chain, .047 * slam if phase == 0 else -.024 * wind, .024 * wind, lateral=(.023 if phase == 0 else -.023) * slam)


# Each signature has its own silhouette: a casting sweep, scythe arc, claw
# slam, crossed blades, shield brace, pincer sweep, or paired wingbeats.
SIGNATURE_POSES = {
    # pitch, chest turn, left arm, right arm, wind-up lift
    "Empress": (-21, 49, 100, 44, .046),
    "Reaper": (-29, 65, 48, 116, .096),
    "Pharaoh": (17, 22, 104, 102, -.022),
    "Vaelith": (-15, 58, 74, 92, .036),
    "Revenant": (12, 35, 112, 39, .021),
    "Spider": (-31, 16, 94, 87, .050),
    "Infernal": (-43, 25, 93, 97, .097),
}


def signature(pose, role, t, legs, wing):
    pitch, turn, left_rise, right_rise, lift = SIGNATURE_POSES[pose.kind]
    if role == "SignatureWindup":
        build = accent(t, .0, .71, 1.22)
        pose.shift("hip", -.036 * build, lift * build)
        pose.rotate("chest", pitch * build, -turn * .72 * build)
        pose.rotate("head", -21 * build, turn * .20 * build)
        pose.rotate("Larm", -left_rise * build, 34 * build, 26 * build)
        pose.rotate("Rarm", -right_rise * build, -31 * build, -31 * build)
        pose.rotate("Lelbow", -44 * build)
        pose.rotate("Relbow", -39 * build)
        pose.rotate("Lwing", -wing * build, wing * .94 * build)
        pose.rotate("Rwing", -wing * build, -wing * .94 * build)
        for chain, phase in legs:
            pose.plant(chain, -.027 * build if phase == 1 else 0, .011 * build)
        return
    if role == "SignatureRelease":
        # Both animated impacts line up with the two separately telegraphed zones.
        first = accent(t, .0, .25, .51)
        transfer = accent(t, .28, .52, .70)
        second = accent(t, .46, .77, .98)
        carry = accent(t, -.34, .0, .26)
        pose.shift("hip", -.018 * carry + .059 * first + .067 * second,
                   lift * .41 * carry - .032 * first + .025 * transfer - .058 * second,
                   .028 * first - .032 * second)
        pose.rotate("chest", pitch * .43 * carry + 28 * first - 19 * transfer + 42 * second,
                    -turn * .38 * carry + turn * first - turn * .37 * transfer - turn * second)
        pose.rotate("head", -17 * carry - 12 * first - 17 * second, turn * .24 * (second - first))
        pose.rotate("Larm", -left_rise * (.44 * carry + .95 * second) - 17 * first,
                    25 * carry + 57 * first - 62 * second, 33 * second)
        pose.rotate("Rarm", -right_rise * (.44 * carry + .96 * first) - 23 * second,
                    -24 * carry - 52 * first + 56 * second, -38 * first)
        pose.rotate("Lelbow", -43 * transfer + 22 * second)
        pose.rotate("Relbow", -39 * transfer + 26 * first)
        pose.rotate("Lwing", wing * (.85 * first - .68 * transfer + 1.01 * second), wing * .63 * first)
        pose.rotate("Rwing", wing * (1.01 * first - .78 * transfer + .85 * second), -wing * .69 * second)
        for chain, phase in legs:
            pose.plant(chain, (.053 * first if phase == 0 else .053 * second), .019 * transfer)
        return

    fatigue = accent(t, .0, .33, .96)
    rise = accent(t, .38, .67, 1.0)
    pose.shift("hip", .031 * fatigue - .020 * rise, -.068 * fatigue + .022 * rise)
    pose.rotate("chest", 34 * fatigue - 9 * rise, -turn * .26 * fatigue)
    pose.rotate("head", -22 * rise + 8 * fatigue)
    pose.rotate("Larm", -31 * fatigue - 22 * rise, 26 * fatigue)
    pose.rotate("Rarm", -37 * fatigue - 27 * rise, -22 * fatigue)
    pose.rotate("Lwing", wing * .55 * fatigue, -wing * .69 * fatigue)
    pose.rotate("Rwing", wing * .55 * fatigue, wing * .65 * fatigue)
    for chain, _ in legs:
        pose.plant(chain, 0, 0)


def pursuit(pose, role, t, legs, wing):
    if role == "PursuitRun":
        push = math.sin(t * math.tau)
        dip = (1.0 - math.cos(t * math.tau * 2)) * .5
        pose.shift("hip", .043, (.034 if legs else .069) * dip)
        pose.rotate("chest", 21, 16 * push, 6 * push)
        pose.rotate("head", -15, -8 * push)
        pose.rotate("Larm", -21 - 36 * push, 8, 8)
        pose.rotate("Rarm", -19 + 35 * push, -8, -8)
        pose.rotate("Lwing", -wing * (.5 + .44 * push), -wing * .33)
        pose.rotate("Rwing", -wing * (.5 + .44 * push), wing * .33)
        for chain, phase in legs:
            angle = (t + phase * .5) * math.tau
            pose.plant(chain, (.12 if pose.kind == "Spider" else .16) * math.cos(angle), .105 * max(0, math.sin(angle)))
        return

    accelerating = role == "PursuitStart"
    press = accent(t, .0, .43 if accelerating else .31, 1.0)
    step = accent(t, .11, .55, .91)
    pose.shift("hip", (.067 if accelerating else -.040) * press, -.057 * press + .029 * step)
    pose.rotate("chest", (26 if accelerating else -26) * press, 15 * press)
    pose.rotate("head", (-19 if accelerating else 18) * press)
    pose.rotate("Larm", -59 * press if accelerating else -28 * press, 22 * step, 20 * press)
    pose.rotate("Rarm", 23 * press if accelerating else -52 * press, -28 * press, -17 * press)
    pose.rotate("Lwing", (-wing if accelerating else wing) * .81 * press, wing * .65 * step)
    pose.rotate("Rwing", (-wing if accelerating else wing) * .81 * press, -wing * .65 * step)
    for chain, phase in legs:
        pose.plant(chain, (.10 if phase == 0 else -.041) * step, (.076 if phase == 0 else .032) * step)


def pivot(pose, role, t, legs, wing):
    side = 1 if role == "PivotLeft" else -1
    lead = accent(t, .0, .36, .82)
    check = accent(t, .34, .66, 1.0)
    pose.shift("hip", -.022 * check, -.028 * check, .037 * side * lead)
    pose.rotate("chest", 7 * check, side * (31 * lead - 24 * check), -side * 15 * lead)
    pose.rotate("head", -8 * lead, side * (52 * lead - 35 * check))
    pose.rotate("Larm", -27 * lead, -side * 29 * check, 19 * lead)
    pose.rotate("Rarm", -24 * check, -side * 27 * lead, -21 * check)
    pose.rotate("Lwing", -side * wing * .65 * lead, wing * .58 * lead)
    pose.rotate("Rwing", side * wing * .65 * lead, -wing * .58 * lead)
    for chain, phase in legs:
        step = lead if phase == (0 if side == 1 else 1) else check
        pose.plant(chain, .041 * step - .026 * check, .055 * step, lateral=side * .056 * step)


# Handedness, torso twist, reaching arm, supporting arm, and how low the boss braces.
MOTION_STYLE = {
    "Empress": (1, 38, 79, 61, .028),
    "Reaper": (-1, 65, 104, 36, .060),
    "Pharaoh": (1, 31, 101, 94, .071),
    "Vaelith": (-1, 57, 75, 73, .046),
    "Revenant": (-1, 28, 94, 107, .051),
    "Spider": (1, 18, 82, 81, .095),
    "Infernal": (-1, 48, 108, 86, .064),
}

# Impact fractions shared with the encounter's warning and damage timings.
EXTENDED_IMPACTS = {
    "ComboOpen": .52, "ComboCross": .48, "ComboBreak": .63, "ComboFinish": .56,
    "PhaseStrike": .64, "SuperFirst": .57, "SuperFinal": .66, "AerialDive": .70,
}


def boss_gesture(pose, role, t, legs, wing):
    side, turn, reach, support, brace = MOTION_STYLE[pose.kind]
    hand, off = ("L", "R") if side > 0 else ("R", "L")
    challenge = role == "Challenge"
    taunt = role == "Taunt"
    emphasis = accent(t, .12, .38 if challenge else .51, .79)
    answer = accent(t, .42, .68 if challenge else .77, 1.0)
    if challenge:
        motion, attention = emphasis + .38 * answer, answer
    elif taunt:
        motion, attention = emphasis, -.73 * answer
    else:
        motion, attention = emphasis + .7 * answer, .46 * emphasis + answer
    crouch = brace * (.33 if challenge else .51 if taunt else .86)
    pose.shift("hip", (.016 if challenge else -.027) * motion, -crouch * motion, .017 * side * answer)
    pose.rotate("chest", (8 if challenge else -19 if taunt else 19) * motion,
                side * turn * (.55 * motion - .36 * attention), side * (12 * attention - 9 * motion))
    pose.rotate("head", (17 if challenge else -28 if taunt else -14) * emphasis + 19 * answer,
                -side * (20 * motion + 12 * attention), side * 12 * attention)
    pose.rotate(hand + "arm", -reach * (.61 if taunt else .83) * motion + 16 * attention,
                side * (42 * motion - 28 * answer), side * (24 * emphasis + 32 * attention))
    pose.rotate(hand + "elbow", -28 * emphasis - 46 * answer, -side * 18 * motion)
    pose.rotate(hand + "hand", -12 * emphasis + 30 * attention, side * 26 * attention)
    pose.rotate(off + "arm", -support * (.68 if role == "PhaseThreat" else .36) * (emphasis + answer),
                -side * (35 * emphasis + 20 * answer), -side * 34 * answer)
    pose.rotate(off + "elbow", -25 * emphasis - 23 * answer)
    pose.rotate("Lwing", -wing * (.78 * motion - .22 * attention), wing * (.36 * motion + .44 * attention))
    pose.rotate("Rwing", -wing * (.65 * motion + .33 * attention), -wing * (.55 * motion + .22 * attention))
    for chain, phase in legs:
        pose.plant(chain, .024 * (emphasis if phase == 0 else -answer), 0, lateral=(.027 if phase == 0 else -.027) * motion)


def extended_strike(pose, role, t, legs, wing):
    side, turn, reach, support, brace = MOTION_STYLE[pose.kind]
    reverse = role in ("ComboCross", "ComboFinish", "SuperFirst")
    side *= -1 if reverse else 1
    hand, off = ("L", "R") if side > 0 else ("R", "L")
    impact = EXTENDED_IMPACTS[role]
    winding = accent(t, -.22 if role == "SuperFirst" else -.08, impact - .15, impact)
    contact = accent(t, impact - .18, impact, .96)
    recoil = accent(t, impact, .82, 1.0)
    overhead = role == "ComboBreak"
    broad = role in ("ComboFinish", "SuperFirst")
    phase = role == "PhaseStrike"
    height = 1.28 if overhead else .90 if broad else 1.0
    pose.shift("hip", -.025 * winding + (.082 if phase or broad else .054) * contact,
               -brace * winding - (.086 if overhead else .046) * contact,
               side * (.036 * winding - (.071 if broad else .043) * contact))
    pose.rotate("hip", 9 * contact, side * (12 * winding - 21 * contact))
    pose.rotate("chest", (-32 if overhead else 14 if phase else -14) * winding + (59 if overhead else 37 if phase else 20) * contact,
                side * (turn * winding - turn * (1.48 if broad else 1.02) * contact), side * (13 * recoil - 18 * contact))
    pose.rotate("head", 12 * winding - (31 if overhead else 18) * contact, side * 24 * (contact - winding))
    pose.rotate(hand + "arm", -reach * (height * winding + .72 * contact),
                side * (44 * winding - (89 if broad else 55) * contact), side * (33 * winding + 41 * contact))
    pose.rotate(hand + "elbow", -54 * winding + (27 if overhead else 17) * contact)
    pose.rotate(off + "arm", -support * (.57 * winding + (1.0 if phase or overhead else .58) * contact),
                -side * (30 * winding - 63 * contact), -side * 35 * (winding + recoil))
    pose.rotate(off + "elbow", -39 * winding + 20 * contact)
    pose.rotate("Lwing", wing * (1.19 * contact - .92 * winding), wing * (.72 * winding - .21 * recoil))
    pose.rotate("Rwing", wing * (1.03 * contact - .78 * winding), -wing * (.63 * winding - .23 * recoil))
    for chain, leg in legs:
        step = .062 * contact if leg == (0 if side > 0 else 1) else -.031 * winding
        pose.plant(chain, step, .025 * recoil,
                   lateral=(.049 if leg == 0 else -.049) * (winding + contact))


# Hip lift, chest pitch and yaw, and left/right arm angles at the final impact.
SUPER_FINISHES = {
    "Empress": (.078, -17, 30, -120, -82),
    "Reaper": (.043, 25, -48, -68, -143),
    "Pharaoh": (-.073, 45, 13, -128, -116),
    "Vaelith": (.039, -10, 58, -107, -132),
    "Revenant": (-.084, 39, -22, -109, -58),
    "Spider": (-.101, 34, 14, -133, -125),
    "Infernal": (.048, 21, -28, -125, -130),
}


def super_finish(pose, t, legs, wing):
    lift, pitch, twist, left, right = SUPER_FINISHES[pose.kind]
    impact = EXTENDED_IMPACTS["SuperFinal"]
    gather = accent(t, -.24, .29, .59)
    coil = accent(t, .20, .51, impact)
    release = accent(t, .47, impact, .96)
    settle = accent(t, .69, .86, 1.0)
    pose.shift("hip", -.057 * coil + .079 * release, -.048 * coil + lift * release - .029 * settle)
    pose.rotate("chest", -24 * gather - 28 * coil + pitch * release,
                twist * (.48 * gather - .69 * coil + release), 21 * settle)
    pose.rotate("head", -26 * gather + 19 * coil - pitch * .47 * release, -twist * .42 * release)
    pose.rotate("Larm", -.70 * abs(left) * gather - 49 * coil + left * release,
                43 * gather + 24 * coil - 78 * release, 36 * gather + 68 * release)
    pose.rotate("Rarm", -.78 * abs(right) * gather - 32 * coil + right * release,
                -38 * gather - 31 * coil + 72 * release, -42 * gather - 65 * release)
    pose.rotate("Lelbow", -50 * gather - 33 * coil + 23 * release)
    pose.rotate("Relbow", -45 * gather - 24 * coil + 27 * release)
    pose.rotate("Lwing", -wing * (gather + .63 * coil) + wing * 1.49 * release, wing * 1.18 * release)
    pose.rotate("Rwing", -wing * (.87 * gather + .74 * coil) + wing * 1.26 * release, -wing * 1.13 * release)
    for chain, phase in legs:
        pose.plant(chain, (.081 if phase == 0 else -.047) * release, .018 * settle,
                   lateral=(.078 if phase == 0 else -.078) * (coil + release))


def extended_transition(pose, role, t, legs, wing):
    side, turn, reach, support, brace = MOTION_STYLE[pose.kind]
    charge = role == "SuperCharge"
    fatigue = 1.0 if role == "SuperRecover" else .76 if role == "ComboRecover" else .58
    press = accent(t, 0.0 if charge else -.23, .68 if charge else .36, 1.23 if charge else .94)
    breath = accent(t, .18 if charge else .35, .49 if charge else .70, .99)
    pose.shift("hip", (-.031 if charge else .034) * press, (brace if charge else -.118 * fatigue) * press)
    pose.rotate("chest", (-36 if charge else 57 * fatigue) * press - 17 * breath, side * turn * (.37 * breath - .33 * press))
    pose.rotate("head", (-29 if charge else 17) * press - 23 * breath, side * 14 * breath)
    pose.rotate("Larm", -(reach if charge else 58 * fatigue) * press - 25 * breath, 41 * press, 29 * (press + breath))
    pose.rotate("Rarm", -(support if charge else 48 * fatigue) * press - 28 * breath, -36 * press, -29 * (press + breath))
    pose.rotate("Lelbow", -37 * press - 12 * breath)
    pose.rotate("Relbow", -34 * press - 15 * breath)
    pose.rotate("Lwing", wing * (-1.20 if charge else .88) * press, wing * .89 * breath)
    pose.rotate("Rwing", wing * (-1.14 if charge else .82) * press, -wing * .85 * breath)
    for chain, phase in legs:
        pose.plant(chain, (.021 if phase == 0 else -.031) * breath, 0, lateral=(.039 if phase == 0 else -.039) * press)


def aerial(pose, role, t, legs, wing):
    side, turn, reach, support, brace = MOTION_STYLE[pose.kind]
    if role == "AerialRise":
        push = accent(t, 0, .42, .78)
        hang = accent(t, .27, .91, 1.30)
        pose.shift("hip", -.039 * push, -.083 * push + .055 * hang)
        pose.rotate("chest", -28 * push - 22 * hang, side * 21 * hang)
        pose.rotate("head", 9 * push + 19 * hang)
        pose.rotate("Larm", -reach * hang, 32 * push + 22 * hang, 29 * hang)
        pose.rotate("Rarm", -support * hang, -43 * push - 34 * hang, -36 * hang)
        pose.rotate("Lwing", wing * (1.43 * push - 1.12 * hang), wing * .73 * hang)
        pose.rotate("Rwing", wing * (1.32 * push - 1.18 * hang), -wing * .76 * hang)
        for chain, phase in legs:
            pose.plant(chain, (.075 if phase == 0 else -.048) * hang, .098 * hang)
    elif role == "AerialDive":
        impact = EXTENDED_IMPACTS[role]
        fold = accent(t, -.30, .17, .53)
        drive_down = accent(t, .17, .47, impact)
        slash = accent(t, .48, impact, 1.07)
        pose.shift("hip", .043 * drive_down + .065 * slash, .048 * fold - .044 * slash)
        pose.rotate("chest", -18 * fold + 39 * drive_down + 47 * slash, side * turn * (.31 * fold - .64 * slash))
        pose.rotate("head", 22 * fold - 24 * drive_down - 11 * slash)
        pose.rotate("Larm", -reach * (.38 * fold + .86 * slash), 44 * fold - 53 * slash, 31 * drive_down)
        pose.rotate("Rarm", -support * (.51 * fold + .93 * slash), -31 * fold + 65 * slash, -44 * slash)
        pose.rotate("Lelbow", -56 * fold - 27 * drive_down)
        pose.rotate("Relbow", -47 * fold - 34 * drive_down)
        pose.rotate("Lwing", wing * (-.85 * fold + 1.60 * slash), wing * (.85 * fold - .65 * drive_down))
        pose.rotate("Rwing", wing * (-.71 * fold + 1.52 * slash), -wing * (.78 * fold - .61 * drive_down))
        for chain, phase in legs:
            pose.plant(chain, -.101 * drive_down + (.052 if phase == 0 else -.014) * slash, .12 * (fold + .48 * drive_down))
    else:
        absorb = accent(t, -.18, .26, .68)
        rise = accent(t, .38, .64, 1.0)
        pose.shift("hip", .036 * absorb - .027 * rise, -(.075 + brace) * absorb)
        pose.rotate("chest", 47 * absorb - 18 * rise, side * 13 * rise)
        pose.rotate("head", -24 * absorb + 13 * rise)
        pose.rotate("Larm", -55 * absorb - 31 * rise, 33 * absorb, 38 * rise)
        pose.rotate("Rarm", -67 * absorb - 25 * rise, -38 * absorb, -39 * rise)
        pose.rotate("Lwing", wing * (.86 * absorb - .30 * rise), -wing * .88 * absorb)
        pose.rotate("Rwing", wing * (.92 * absorb - .28 * rise), wing * .83 * absorb)
        for chain, phase in legs:
            pose.plant(chain, (.047 if phase == 0 else -.033) * absorb, 0)


def drive(pose, role, t, legs):
    kind = pose.kind
    turn, lead, offhand, wing = STYLES[kind]
    if role in ("Challenge", "Taunt", "PhaseThreat"):
        boss_gesture(pose, role, t, legs, wing)
        return

    if role in AERIAL_DURATIONS:
        aerial(pose, role, t, legs, wing)
        return

    if role == "SuperFinal":
        super_finish(pose, t, legs, wing)
        return

    if role in EXTENDED_IMPACTS:
        extended_strike(pose, role, t, legs, wing)
        return

    if role in EXTENDED_DURATIONS:
        extended_transition(pose, role, t, legs, wing)
        return
    if role in ("PursuitStart", "PursuitRun", "PursuitStop"):
        pursuit(pose, role, t, legs, wing)
        return

    if role in ("PivotLeft", "PivotRight"):
        pivot(pose, role, t, legs, wing)
        return

    if role in ("SignatureWindup", "SignatureRelease", "SignatureRecover"):
        signature(pose, role, t, legs, wing)
        return

    if role == "Move":
        for chain, phase in legs:
            at = (t + phase * .5) % 1.0
            swing = at > .57
            frac = (at - .57) / .43 if swing else at / .57
            amount = .061 if kind == "Spider" else .115
            stride = amount * (2 * frac - 1 if swing else 1 - 2 * frac)
            lift = (.062 if kind == "Spider" else .072) * math.sin(math.pi * frac) if swing else 0
            pose.plant(chain, stride, lift)
        arc = math.sin(t * math.tau)
        pose.rotate("chest", 4 if legs else 13, 12 * arc if legs else 5 * arc)
        pose.rotate("Rarm", 19 * arc, 0, -7)
        pose.rotate("Larm", -19 * arc, 0, 7)
        pose.rotate("Rwing", -wing * arc * .38, -wing * .15)
        pose.rotate("Lwing", -wing * arc * .38, wing * .15)
        if not legs:
            pose.shift("hip", lift=.032 * (1 - math.cos(t * math.tau)))
        return

    if role in ("Backstep", "StrafeLeft", "StrafeRight"):
        footwork(pose, role, t, legs, wing)
        return

    if role == "FollowUp":
        follow_up(pose, t, legs, turn, wing)
        return

    if role == "Rush":
        rush(pose, t, legs, wing)
        return

    if role in ("Guard", "GuardImpact"):
        defend(pose, role, t, legs, wing)
        return

    if role in ("Feint", "FeintStrike", "Counter"):
        alternate_strike(pose, role, t, legs, turn, wing)
        return

    if role == "Desperation":
        desperation(pose, t, legs, wing)
        return

    if role == "Bite":
        open_fangs = accent(t, .05, .38, .52)
        snap = accent(t, .34, .57, .95)
        pose.shift("hip", forward=-.027 * open_fangs + .12 * snap, lift=-.028 * snap)
        pose.rotate("chest", -13 * open_fangs + 22 * snap)
        pose.rotate("head", -14 * open_fangs + 25 * snap)
        for side, sign in (("L", 1), ("R", -1)):
            pose.rotate(side + "fang", 9 * open_fangs, sign * (30 * open_fangs - 12 * snap))
            pose.rotate(side + "small_fang", 6 * open_fangs, sign * (16 * open_fangs - 6 * snap))
            pose.rotate(side + "arm", -16 * open_fangs + 8 * snap, sign * 17 * open_fangs)
        for chain, _ in legs:
            pose.plant(chain, 0, 0)
        return

    if role in ("Attack", "Special"):
        special = role == "Special"
        impact = .60 if special else .48
        crest = impact - .13
        wind = accent(t, 0, crest, impact)
        strike = accent(t, crest, impact, .91)
        follow = accent(t, impact, impact + .15, .98)
        mirrored = special and kind in ("Revenant", "Vaelith")
        side, other, sign = ("L", "R", 1) if mirrored else ("R", "L", -1)
        airborne = special and kind in ("Spider", "Infernal", "Reaper")
        pose.shift("hip", forward=-.037 * wind + (.10 if airborne else .049) * strike,
                   lift=.115 * strike if airborne else -.038 * wind)
        pose.rotate("chest", -18 * wind + (32 if special else 21) * strike,
                    sign * turn * wind - sign * (turn + 12) * strike, -sign * 8 * follow)
        pose.rotate("head", 7 * wind - 11 * strike)
        pose.rotate(side + "arm", lead * wind - (47 if special else 28) * strike,
                    sign * 23 * wind - sign * 54 * strike, sign * (28 * wind - 12 * strike))
        pose.rotate(side + "elbow", -29 * wind + 21 * strike, sign * -18 * wind)
        pose.rotate(other + "arm", offhand * wind - (56 if special else 19) * strike,
                    -sign * (20 * wind + 27 * strike), -sign * 24 * wind)
        pose.rotate(other + "elbow", -37 * wind + 22 * strike)
        pose.rotate("Lwing", -wing * wind + wing * strike, wing * .65 * wind, wing * strike * .44)
        pose.rotate("Rwing", -wing * wind + wing * strike, -wing * .65 * wind, -wing * strike * .44)
        if not airborne:
            for chain, _ in legs:
                pose.plant(chain, 0, 0)
        return

    if role == "Hit":
        snap = math.sin(math.pi*t) ** 1.2
        pose.shift("hip", forward=-.049 * snap, lift=-.021 * snap)
        pose.rotate("chest", -24 * snap, 17 * snap, -12 * snap)
        pose.rotate("head", -20 * snap, -8 * snap)
        pose.rotate("Rarm", 16 * snap, -30 * snap)
        pose.rotate("Larm", 12 * snap, 27 * snap)
    elif role in ("HitLeft", "HitRight"):
        side = 1 if role == "HitLeft" else -1
        hit = accent(t, .0, .26, .92)
        reset = accent(t, .36, .65, 1.0)
        pose.shift("hip", forward=-.018 * hit, lift=-.027 * hit, lateral=-side * .051 * hit)
        pose.rotate("chest", -8 * hit, -side * 31 * hit, side * 28 * hit)
        pose.rotate("head", 11 * hit, -side * 24 * hit, side * 17 * hit)
        pose.rotate("Larm", 14 * hit - 13 * reset, -side * 17 * hit, side * 27 * hit)
        pose.rotate("Rarm", 15 * hit - 15 * reset, -side * 19 * hit, side * 25 * hit)
        pose.rotate("Lwing", wing * .31 * hit, -wing * side * .54 * hit)
        pose.rotate("Rwing", wing * .36 * hit, -wing * side * .49 * hit)
        for chain, _ in legs:
            pose.plant(chain, 0, 0)
    elif role == "Intro":
        show = accent(t, .04, .47, .91)
        ready = accent(t, .46, .74, 1.0)
        pitch, yaw, left_rise, right_rise, lift = ENTRANCES[kind]
        pose.shift("hip", forward=-.021 * show + .034 * ready, lift=lift * show)
        pose.rotate("chest", pitch * show + 12 * ready, yaw * show)
        pose.rotate("head", -20 * show + 11 * ready, -yaw * show * .42)
        pose.rotate("Larm", -left_rise * show - 21 * ready, 31 * show, 31 * show)
        pose.rotate("Rarm", -right_rise * show - 18 * ready, -24 * show, -29 * show)
        pose.rotate("Lelbow", -32 * ready)
        pose.rotate("Relbow", -40 * ready)
        pose.rotate("Lwing", 34 * show if wing else 0, wing * .90 * show)
        pose.rotate("Rwing", 29 * show if wing else 0, -wing * .90 * show)
        for chain, phase in legs:
            pose.plant(chain, .045 * ready if phase == 0 else 0, .020 * show if phase == 0 else 0)
    elif role in ("HitRear", "Stagger", "Recover"):
        heavy = role == "Stagger"
        rear = role == "HitRear"
        recoil = accent(t, .0, .21 if rear else .35, 1.0)
        steady = accent(t, .34, .67, .98)
        pitch = (-41 if heavy else 34 if rear else 29) * recoil
        shift = (-.083 if heavy else .064 if rear else .033) * recoil
        pose.shift("hip", forward=shift, lift=-(.081 if heavy else .044) * recoil)
        pose.rotate("chest", pitch, (-27 if heavy else 32 if rear else -11) * recoil, -17 * recoil)
        pose.rotate("head", (-20 if heavy else 10) * recoil - 10 * steady, -18 * recoil)
        pose.rotate("Larm", (30 if heavy else -26) * recoil - 11 * steady, 21 * recoil, 19 * recoil)
        pose.rotate("Rarm", (34 if heavy else -36) * recoil - 17 * steady, -19 * recoil, -18 * recoil)
        pose.rotate("Lelbow", -41 * steady)
        pose.rotate("Relbow", -35 * steady)
        pose.rotate("Lwing", -wing * .84 * recoil, -wing * .38 * steady)
        pose.rotate("Rwing", -wing * .84 * recoil, wing * .44 * steady)
        for chain, phase in legs:
            pose.plant(chain, shift * (1.1 if phase == 1 else -.18), .026 * steady if phase == 1 else 0)
    elif role == "GuardBreak":
        recoil = accent(t, .0, .32, .94)
        balance = accent(t, .39, .66, 1.0)
        pose.shift("hip", -.083 * recoil, -.090 * recoil, -.036 * recoil)
        pose.rotate("chest", -34 * recoil + 15 * balance, -49 * recoil, 26 * recoil)
        pose.rotate("head", -17 * recoil + 14 * balance, 24 * recoil)
        pose.rotate("Larm", -32 * recoil - 37 * balance, 53 * recoil, 46 * recoil)
        pose.rotate("Rarm", 37 * recoil - 39 * balance, -35 * recoil, -28 * recoil)
        pose.rotate("Lelbow", 29 * recoil - 35 * balance)
        pose.rotate("Relbow", 19 * recoil - 31 * balance)
        pose.rotate("Lwing", wing * .85 * recoil, -wing * .80 * recoil)
        pose.rotate("Rwing", wing * .58 * recoil, wing * .71 * recoil)
        for chain, phase in legs:
            pose.plant(chain, -.065 * recoil if phase == 1 else .017 * balance, .03 * balance)
    elif role == "EnragedIdle":
        breath = (1.0 - math.cos(t * math.tau)) * .5
        flare = math.sin(t * math.tau)
        pose.shift("hip", .022, -.024 + (.019 if legs else .045) * breath)
        pose.rotate("chest", 14 + 10 * breath, 8 * flare)
        pose.rotate("head", -11 - 7 * breath, -5 * flare)
        pose.rotate("Larm", -20 - 23 * breath, 7 * flare, 18 + 8 * breath)
        pose.rotate("Rarm", -23 - 19 * breath, 9 * flare, -19 - 7 * breath)
        pose.rotate("Lwing", 5 + wing * .44 * breath if wing else 0, wing * .56 * breath)
        pose.rotate("Rwing", 5 + wing * .36 * breath if wing else 0, -wing * .56 * breath)
        for chain, _ in legs:
            pose.plant(chain, 0, 0)
    elif role == "Phase":
        surge = math.sin(math.pi*t)
        pose.shift("hip", lift=.068 * surge)
        pose.rotate("chest", -31 * surge)
        pose.rotate("head", -24 * surge)
        pose.rotate("Rarm", -70 * surge, -35 * surge, -35 * surge)
        pose.rotate("Larm", -72 * surge, 31 * surge, 35 * surge)
        pose.rotate("Rwing", 28 * surge, -35 * surge)
        pose.rotate("Lwing", 28 * surge, 35 * surge)
    elif role in ("Death", "DeathForward"):
        forward = role == "DeathForward"
        fall = min(1, max(0, (t-.12)/.72))
        fall = fall * fall * (3 - 2 * fall)
        angle = 86 if forward else -71 if kind in ("Pharaoh", "Infernal") else 62
        pose.rotate("root", angle * fall, (-12 if forward else 19) * fall, (22 if kind == "Spider" else 15) * fall)
        drop = .14 if kind == "Spider" else .34 if legs else .29
        pose.shift("root", forward=(.23 if forward else -.16) * fall, lift=(pose.death_lift.get(role, 0.0) - drop) * fall)
        pose.rotate("head", 24 * fall, 11 * fall)
        pose.rotate("Rarm", 17 * fall, -38 * fall, -18 * fall)
        pose.rotate("Larm", 22 * fall, 26 * fall, 22 * fall)
        pose.rotate("Rwing", 37 * fall, 26 * fall)
        pose.rotate("Lwing", 42 * fall, -26 * fall)


PREVIOUS_CLIP = {
    "ComboCross": "ComboOpen", "ComboBreak": "ComboCross", "ComboFinish": "ComboBreak", "ComboRecover": "ComboFinish",
    "SuperFirst": "SuperCharge", "SuperFinal": "SuperFirst", "SuperRecover": "SuperFinal",
    "AerialDive": "AerialRise", "AerialLand": "AerialDive",
}


def blend_follow_through(pose, role, t, legs):
    if t < .18 and role in PREVIOUS_CLIP:
        source = PREVIOUS_CLIP[role]
        weight = 1.0 - t / .18
    elif t > .83 and role in PREVIOUS_CLIP.values():
        source = role
        weight = (t - .83) / .17
    else:
        return
    weight = weight * weight * (3 - 2 * weight)
    current = pose.basis
    pose.reset()
    drive(pose, source, .83, legs)
    pose.basis = {name: current[name].lerp(matrix, weight) for name, matrix in pose.basis.items()}
    pose.cached.clear()


def author(kind, prefix, yaw_degrees, height):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    source = next(next(VAULT.glob(prefix + "*")).rglob("Idle.fbx"))
    bpy.ops.import_scene.fbx(filepath=str(source), use_anim=True)
    scene = bpy.context.scene
    rig, = [o for o in scene.objects if o.type == "ARMATURE"]
    mesh, = [o for o in scene.objects if o.type == "MESH"]
    idle = rig.animation_data.action
    scene.frame_set(int(idle.frame_range[0]))
    evaluated = mesh.evaluated_get(bpy.context.evaluated_depsgraph_get())
    low, high = (fn((evaluated.matrix_world @ v.co).z for v in evaluated.data.vertices) for fn in (min, max))
    rotation = Matrix.Rotation(math.radians(-90-yaw_degrees), 4, "Z")
    normalization = Matrix.Scale(height / (high-low), 4) @ rotation @ Matrix.Translation(Vector((0,0,-low)))
    # The vendor idle also keys the armature object's transform. A static parent
    # applies the size and facing correction to both the bind mesh and every take.
    source_transform = rig.matrix_world.copy()
    space = bpy.data.objects.new("BossSpace", None)
    scene.collection.objects.link(space)
    rig.parent = space
    rig.matrix_parent_inverse = Matrix.Identity(4)
    rig.matrix_basis = source_transform
    space.matrix_world = normalization
    rig.name, mesh.name = "BossRig", "BossMesh"
    scene.frame_set(int(idle.frame_range[0]))
    bpy.context.view_layer.update()
    joints, legs = anatomy(rig, kind)
    pose = Pose(rig, joints, height, kind)
    folder = OUT / kind
    folder.mkdir(parents=True, exist_ok=True)
    # Use the actual FBX material bindings to identify their texture sets.
    surfaces = {}
    for slot in mesh.material_slots:
        images = [n.image.name for n in slot.material.node_tree.nodes if n.type == "TEX_IMAGE" and n.image]
        stem = next((re.sub(r"basecolor.*", "", s, flags=re.I) for s in images if re.search("basecolor", s, re.I)), "")
        surfaces[slot.material.name] = stem
    textures = {}
    for candidate in source.parent.parent.rglob("*"):
        if candidate.suffix.lower() in (".jpeg", ".jpg", ".png") and re.search(r"(basecolor|normal)$", candidate.stem, re.I):
            textures[candidate.stem.lower()] = str(candidate.absolute())
    if not textures:
        raise RuntimeError(f"No textures found for {kind}")

    # All seven bindings must share the same hierarchy with their animation FBXs.
    scale = scene.render.fps
    scene.frame_start, scene.frame_end = (int(v) for v in idle.frame_range)
    if not EXTENDED_ONLY and not BITE_ONLY:
        export_fbx(folder / "Body.fbx", rig, mesh)
        export_fbx(folder / "Idle.fbx", rig, mesh, animated=True)
    scene.render.fps = FPS
    scene.render.fps_base = 1
    durations = {"Move": .97 if kind in ("Spider", "Vaelith") else 1.17,
                 "Attack": 1.40 if kind in ("Spider", "Vaelith", "Empress") else 1.66,
                 "Special": 1.94 if kind in ("Spider", "Vaelith") else 2.26,
                 "Hit": .63, "Phase": 1.48, "Death": 2.20,
                 "Intro": 1.31 if kind in ("Spider", "Vaelith") else 1.63,
                 "Backstep": .78, "StrafeLeft": .82, "StrafeRight": .82,
                 "FollowUp": 1.04 if kind in ("Empress", "Vaelith", "Spider") else 1.24,
                 "Stagger": 1.12, "Recover": .88, "HitRear": .68,
                 "Rush": 1.42, "Guard": 1.27, "GuardImpact": .57, "Counter": 1.06,
                 "Feint": .93, "FeintStrike": 1.25, "Desperation": 2.33,
                 "HitLeft": .63, "HitRight": .63, "DeathForward": 2.35,
                 "PursuitStart": .65, "PursuitRun": .80 if kind in ("Spider", "Vaelith") else .97,
                 "PursuitStop": .66, "PivotLeft": .57, "PivotRight": .57,
                 "SignatureWindup": 1.41, "SignatureRelease": 1.95, "SignatureRecover": 1.23,
                 "GuardBreak": 1.23, "EnragedIdle": 2.4}
    extended = EXTENDED_DURATIONS | (AERIAL_DURATIONS if kind in AERIAL_BOSSES else {})
    if kind == "Spider":
        extended["Bite"] = BITE_DURATION
    durations.update(extended)
    rig.animation_data.action = None
    rig.matrix_basis = source_transform

    # Ground the final collapse against the skinned geometry. Ignore isolated
    # points such as the tips of a sword or a wing crossing the floor.
    for defeat in (() if EXTENDED_ONLY or BITE_ONLY else ("Death", "DeathForward")):
        pose.reset()
        drive(pose, defeat, 1.0, legs)
        pose.bake()
        bpy.context.view_layer.update()
        collapsed = mesh.evaluated_get(bpy.context.evaluated_depsgraph_get())
        heights = sorted((collapsed.matrix_world @ v.co).z for v in collapsed.data.vertices)
        pose.death_lift[defeat] = (.04 - heights[len(heights)//80]) / height

    authored = {"Bite": BITE_DURATION} if BITE_ONLY else extended if EXTENDED_ONLY else durations
    for role, duration in authored.items():
        count = round(duration * FPS)
        scene.frame_start, scene.frame_end = 1, count + 1
        last = {}
        for frame in range(count + 1):
            pose.reset()
            t = frame / count
            drive(pose, role, t, legs)
            blend_follow_through(pose, role, t, legs)
            pose.bake(frame + 1, last)
        clip = rig.animation_data.action
        for curve in clip.fcurves:
            for key in curve.keyframe_points:
                key.interpolation = "LINEAR"
        export_fbx(folder / f"{role}.fbx", rig, mesh, animated=True)
        rig.animation_data.action = None
        bpy.data.actions.remove(clip)
    return {"height": height, "source_fps": scale, "surfaces": surfaces, "textures": textures,
            "roles": ["Idle", *durations], "extended_roles": list(extended),
            "head": joints["head"], "left_hand": joints["Lhand"]}


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    if BITE_ONLY:
        author("Spider", *BOSSES["Spider"])
        return
    report = {}
    for kind, args in BOSSES.items():
        report[kind] = author(kind, *args)
        print(f"Scaleborn boss motions exported for {kind}")
        (OUT / "manifest.json").write_text(json.dumps(report, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
