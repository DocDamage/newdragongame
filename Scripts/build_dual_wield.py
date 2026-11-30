"""Bake Scarlett's paired-handgun and paired-dagger animation sets in Unreal Editor."""
import math
import runpy
from pathlib import Path

import unreal

TOOLS = runpy.run_path(str(Path(__file__).with_name("build_rider_animations.py")))
ASSETS = unreal.EditorAssetLibrary
POSE = unreal.AnimPoseExtensions
LOCAL = unreal.AnimPoseSpaces.LOCAL
WORLD = unreal.AnimPoseSpaces.WORLD
MATH = unreal.MathLibrary
DEST = f"{TOOLS['OUTPUT']}/DualWield"
LIBRARY = f"{DEST}/DA_ScarlettDualWieldAnimations"
DIRECTIONS = ("Forward", "ForwardRight", "Right", "BackRight", "Back", "BackLeft", "Left", "ForwardLeft")
GASP = "Weapons/Pistol/"
SWORDS = "Combat/DualSword/"
STAB = "Mixamo/Field_Combat/Double_Dagger_Stab"
MIXAMO_LIBRARY = f"{TOOLS['OUTPUT']}/Retargeted/Mixamo/DA_ScarlettMixamoAnimations"

UP = unreal.Vector(0, 0, 1)
FORWARD = unreal.Vector(0, 1, 0)
RIGHT = unreal.Vector(-1, 0, 0)

# Per-hand poses are measured from each shoulder in centimeters. The last three values are
# wrist yaw, pitch, and roll in degrees. Width is positive away from the center of the body.
LOW = (21, 12, -34, 4, -35, -6)
AIM = (51, 3, -4, 0, 0, 0)
HIP = (42, 10, -17, 3, -5, -9)
GUN_RUN = (13, 14, -32, 9, -48, 10)
GUN_RELOAD = (23, 2, -18, -14, 42, 26)
GUN_CHECK = (29, -6, -20, -26, 27, 38)
HOLSTER = (6, 9, -45, 0, -65, -8)
DAGGER = (25, 8, -19, 8, -18, 12)
DAGGER_RUN = (14, 15, -31, 20, -31, 22)
CROSS_GUARD = (32, -12, 4, -36, 28, 45)
HIGH = (12, 17, 27, 31, 46, 29)
OUT = (22, 35, 2, 57, 7, 29)
CROSS = (29, -31, -16, -55, -17, -25)
THRUST = (54, -5, -10, -5, 4, 0)
LOW_CUT = (35, 18, -31, 21, -47, 10)
UP_CUT = (41, 12, 15, 18, 38, -12)
HOOK = (30, -27, 10, -44, 16, 32)


def blend(a, b, alpha):
    return tuple(x + (y - x) * alpha for x, y in zip(a, b))


def tween(keys, phase):
    for (start, first), (end, last) in zip(keys, keys[1:]):
        if phase <= end:
            alpha = max(0.0, (phase - start) / (end - start))
            return blend(first, last, alpha * alpha * (3.0 - 2.0 * alpha))
    return keys[-1][1]


def fixed(right, left=None):
    return lambda _: (right, left if left is not None else right)


def motion(right, left):
    return lambda phase: (tween(right, phase), tween(left, phase))


def swing(start, windup, hit, finish, impact=.33, end=None):
    return ((0, start), (impact - .13, windup), (impact, hit), (impact + .16, finish), (1, end or start))


def pulse(base, windup, peak, at, recover):
    return ((0, base), (max(.02, at - .10), windup), (at, peak), (recover, base), (1, base))


def gait(ready, amplitude, heading):
    def sample(phase):
        stride = math.sin(phase * 2 * math.pi)
        lateral = math.sin(heading * math.pi / 4)
        x, y, z, yaw, pitch, roll = ready
        return ((x + amplitude * stride, y + 2 * lateral, z + 2 * abs(stride), yaw + 5 * lateral, pitch, roll),
                (x - amplitude * stride, y - 2 * lateral, z + 2 * abs(stride), yaw - 5 * lateral, pitch, roll))
    return sample


# These trajectories give the attack chains distinct windups, contact angles and recoveries.
# The second blade contacts at 58% on two-hit moves, after the lead blade at 34%.
CUTS = {
    "Slash": (OUT, HOOK, CROSS),
    "Backhand": (CROSS, OUT, LOW_CUT),
    "Hook": (HIGH, HOOK, LOW_CUT),
    "Thrust": (DAGGER_RUN, THRUST, DAGGER),
    "Uppercut": (LOW_CUT, UP_CUT, HIGH),
    "Low": (OUT, LOW_CUT, CROSS),
    "Overhead": (HIGH, THRUST, LOW_CUT),
    "Rake": (CROSS, LOW_CUT, OUT),
    "Cross": (OUT, CROSS, LOW_CUT),
    "Down": (HIGH, LOW_CUT, DAGGER_RUN),
}


def dagger_attack(lead, first, follow=None, stance=DAGGER):
    primary = swing(stance, *CUTS[first], impact=.34)
    support = swing(DAGGER, *CUTS[follow], impact=.58) if follow else (
        (0, DAGGER), (.35, CROSS_GUARD), (.65, DAGGER_RUN), (1, DAGGER))
    return motion(primary, support) if lead == "R" else motion(support, primary)


def dot(a, b):
    return MATH.dot_vector_vector(a, b)


def between(a, b):
    a, b = a.normal(), b.normal()
    cosine = dot(a, b)
    cross = MATH.cross_vector_vector(a, b)
    if cosine < -.999:
        cross = MATH.cross_vector_vector(a, UP).normal()
        if cross.length() < .01:
            cross = RIGHT
        return unreal.Quat(cross.x, cross.y, cross.z, 0)
    length = math.sqrt(dot(cross, cross) + (1 + cosine)**2)
    return unreal.Quat(cross.x / length, cross.y / length, cross.z / length, (1 + cosine) / length)


def axis_quat(axis, degrees):
    radians = math.radians(degrees) * .5
    v = axis * math.sin(radians)
    return unreal.Quat(v.x, v.y, v.z, math.cos(radians))


def reflected_rotation(rotation):
    return unreal.Quat(rotation.x, -rotation.y, -rotation.z, rotation.w)


class Bake:
    def __init__(self):
        self.mesh = TOOLS["require_asset"](TOOLS["RIDER_MESH"])
        self.skeleton = self.mesh.get_editor_property("skeleton")
        self.options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=self.mesh,
                                                         evaluation_type=unreal.AnimDataEvalType.COMPRESSED,
                                                         should_retarget=False)
        component = unreal.new_object(unreal.SkeletalMeshComponent)
        component.set_skeletal_mesh_asset(self.mesh)
        with unreal.ScopedSlowTask(5, "Opening Scarlett's animation catalogs") as task:
            self.sources = {}
            for catalog in (TOOLS["BASE_LIBRARY"], TOOLS["FAB_LIBRARY"], TOOLS["WEAPON_LIBRARY"], MIXAMO_LIBRARY):
                task.enter_progress_frame()
                self.sources.update({str(k): v for k, v in TOOLS["require_asset"](catalog).get_editor_property("clips").items() if v})
            task.enter_progress_frame()
        ready = self.sample_pose(GASP + "Idle", .2)
        stab = self.sample_pose(STAB, .34)
        self.bones = tuple(POSE.get_bone_names(ready))
        self.parents = {bone: component.get_parent_bone(bone) for bone in self.bones}
        self.reference = {}
        self.fingers = {}
        for pack, pose in (("Pistols", ready), ("Daggers", stab)):
            right = POSE.get_bone_pose(pose, "hand_r", WORLD).rotation
            rest_r = POSE.get_ref_bone_pose(ready, "hand_r", WORLD).rotation
            rest_l = POSE.get_ref_bone_pose(ready, "hand_l", WORLD).rotation
            for side in ("r", "l"):
                self.reference[pack, side] = right if side == "r" else reflected_rotation(
                    right * MATH.quat_inversed(rest_r)) * rest_l
                # Both fists need a grip even when the lower-body donor keeps an open support hand.
                for bone in self.bones:
                    prefix, _, tail = str(bone).rpartition("_")
                    if tail == side and any(finger in prefix for finger in ("thumb", "index", "middle", "ring", "pinky")):
                        local_bone = POSE.get_bone_pose(pose, bone, LOCAL)
                        if pack == "Pistols" and not (side == "r" and prefix.startswith("index")) and "_0" in prefix:
                            local_bone = POSE.get_bone_pose(stab, bone, LOCAL)
                        self.fingers[pack, bone] = local_bone
        self.samples = {}
        self.clips = {}

    def sample_pose(self, source, time):
        animation = self.sources[source]
        return POSE.get_anim_pose_at_time(animation, min(time, animation.get_play_length()), self.options)

    def source_samples(self, source, frames, clip_range):
        key = source, frames, clip_range
        if key not in self.samples:
            needed = set()
            for side in ("r", "l"):
                for name in (f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}"):
                    needed.update((name, str(self.parents[unreal.Name(name)])))
            for number in range(frames + 1):
                factor = clip_range[0] + (clip_range[1] - clip_range[0]) * number / frames
                pose = self.sample_pose(source, self.sources[source].get_play_length() * factor)
                local = {bone: POSE.get_bone_pose(pose, bone, LOCAL) for bone in self.bones}
                world = {bone: POSE.get_bone_pose(pose, bone, WORLD) for bone in needed}
                self.samples.setdefault(key, []).append((local, world))
        return self.samples[key]

    def arm(self, world, side, pose, pack):
        shoulder, elbow, wrist = (world[f"{name}_{side}"] for name in ("upperarm", "lowerarm", "hand"))
        direction = 1 if side == "r" else -1
        forward, width, height, yaw, pitch, roll = pose
        anchor = shoulder.translation
        target = FORWARD * (forward + (4 if side == "r" and pack == "Daggers" else 0)) + RIGHT * (width * direction) + UP * height
        upper = (elbow.translation - anchor).length()
        lower = (wrist.translation - elbow.translation).length()
        if min(upper, lower, target.length()) < 1:
            raise RuntimeError(f"Invalid {side} arm lengths")
        distance = max(abs(upper - lower) + .5, min(upper + lower - 1.5, target.length()))
        line = target.normal()
        pole = RIGHT * (.64 * direction) - UP - FORWARD * .12
        plane = (pole - line * dot(pole, line)).normal()
        along = (upper * upper + distance * distance - lower * lower) / (2 * distance)
        joint = anchor + line * along + plane * math.sqrt(max(0.0, upper * upper - along * along))
        end = anchor + line * distance
        new_upper = unreal.Transform()
        new_upper.translation = anchor
        turn = between(elbow.translation - anchor, joint - anchor)
        new_upper.rotation = turn * shoulder.rotation
        new_lower = unreal.Transform()
        new_lower.translation = joint
        # Solve forearm twist from its own donor direction. This keeps the wrist from inheriting elbow roll.
        new_lower.rotation = between(wrist.translation - elbow.translation, end - joint) * elbow.rotation
        new_wrist = unreal.Transform()
        new_wrist.translation = end
        new_wrist.rotation = (axis_quat(UP, yaw * direction) * axis_quat(RIGHT * -1, pitch)
                              * axis_quat(FORWARD, roll * direction) * self.reference[pack, side])
        return new_upper, new_lower, new_wrist

    def add(self, pack, name, source, choreography, duration=None, *, clip_range=(0., 1.), preserve_arms=False):
        donor = self.sources[source]
        frames = max(2, round((duration or donor.get_play_length()) * 30))
        path = f"{DEST}/{pack}"
        clip = ASSETS.load_asset(f"{path}/{name}") if ASSETS.does_asset_exist(f"{path}/{name}") else None
        if not clip:
            factory = unreal.AnimSequenceFactory()
            factory.set_editor_property("target_skeleton", self.skeleton)
            factory.set_editor_property("preview_skeletal_mesh", self.mesh)
            clip = TOOLS["asset_tools"].create_asset(name, path, unreal.AnimSequence, factory)
        if not clip:
            raise RuntimeError(f"Could not create {pack}/{name}")

        # Use a common root so character movement remains authoritative. The donor supplies hips and footwork.
        grip_pack = "Daggers" if pack == "ChainKnives" else pack
        samples = []
        for index, (local, world) in enumerate(self.source_samples(source, frames, clip_range)):
            sample = dict(local)
            sample[unreal.Name("root")] = unreal.Transform()
            if not preserve_arms:
                for side, hand_pose in zip(("r", "l"), choreography(index / frames)):
                    names = [unreal.Name(f"{name}_{side}") for name in ("upperarm", "lowerarm", "hand")]
                    solved = self.arm(world, side, hand_pose, grip_pack)
                    parent = world[str(self.parents[names[0]])]
                    for bone, transform in zip(names, solved):
                        sample[bone] = MATH.make_relative_transform(transform, parent)
                        parent = transform
                sample.update({bone: value for (weapons, bone), value in self.fingers.items() if weapons == grip_pack})
            samples.append(sample)

        controller = clip.get_editor_property("controller")
        existing = set(clip.get_editor_property("data_model_interface").get_bone_track_names())
        controller.open_bracket(f"Bake Scarlett {pack} {name}", False)
        try:
            controller.set_frame_rate(unreal.FrameRate(30, 1), False)
            controller.set_number_of_frames(unreal.FrameNumber(frames), False)
            for bone in self.bones:
                if bone not in existing and not controller.add_bone_curve(bone, False):
                    raise RuntimeError(f"Could not add {pack}/{name}/{bone}")
                transforms = [sample[bone] for sample in samples]
                if not controller.set_bone_track_keys(bone, [t.translation for t in transforms],
                                                       [t.rotation for t in transforms], [t.scale3d for t in transforms], False):
                    raise RuntimeError(f"Could not write {pack}/{name}/{bone}")
        finally:
            controller.close_bracket(False)
        unreal.AnimationLibrary.set_root_motion_enabled(clip, False)
        unreal.AnimationLibrary.set_is_root_motion_lock_forced(clip, True)
        if not ASSETS.save_loaded_asset(clip, False):
            raise RuntimeError(f"Could not save {pack}/{name}")
        self.clips[f"DualWield/{pack}/{name}"] = clip
        unreal.log(f"DUAL_WIELD baked {pack}/{name}")

    def register(self, merge=False):
        catalog = TOOLS["get_or_create_library"](LIBRARY)
        entries = {str(key): value for key, value in catalog.get_editor_property("clips").items()} if merge else {}
        entries.update(self.clips)
        catalog.set_editor_property("clips", entries)
        if not ASSETS.save_loaded_asset(catalog, False):
            raise RuntimeError("Could not save Scarlett's dual-wield animation catalog")
        for pack in ("Daggers", "Pistols", "ChainKnives"):
            count = sum(key.startswith(f"DualWield/{pack}/") for key in self.clips)
            if count:
                unreal.log(f"DUAL_WIELD {pack}: {count} clips registered")


def add_movement(bake, pack, idle, run, aim=None):
    for state, donor, ready in (("Walk", "Walk", idle), ("Run", "Run", run), ("Crouch", "Crouch", idle)):
        for index, direction in enumerate(DIRECTIONS):
            bake.add(pack, state + direction, GASP + donor + direction,
                     gait(ready, 8 if state == "Run" else 4, index))
    bake.add(pack, "Idle", GASP + "Idle", gait(idle, 1.5, 0), 2.0)
    bake.add(pack, "CrouchIdle", GASP + "CrouchIdle", gait(idle, 1, 0), 1.6)
    if aim:
        for state, donor in (("Aim", "Walk"), ("CrouchAim", "Crouch")):
            for index, direction in enumerate(DIRECTIONS):
                bake.add(pack, state + direction, GASP + donor + direction, gait(aim, 1.5, index))
        bake.add(pack, "AimIdle", GASP + "Idle", gait(aim, .8, 0), 1.7)
        bake.add(pack, "CrouchAimIdle", GASP + "CrouchIdle", gait(aim, .8, 0), 1.7)
    air_ready = (22, 21, -15, 24, -35, 18) if pack == "Pistols" else OUT
    for name, donor, duration in (
        ("Jump", "JumpStartStand", .43), ("JumpRun", "JumpStartRun", .40), ("Fall", "FallLoop", .77),
        ("Land", "LandStandLight", .45), ("LandRun", "LandRunLight", .42), ("LandHard", "LandStandHeavy", .75),
    ):
        ready = motion(((0, idle), (.42, air_ready), (1, idle)), ((0, idle), (.52, air_ready), (1, idle)))
        if name == "Fall":
            ready = gait(air_ready, 2, 0)
        bake.add(pack, name, GASP + donor, ready, duration)
    tuck = (28, 1, -14, -24, -32, 22)
    for direction in ("Forward", "Back", "Left", "Right"):
        # Quick steps keep Scarlett's hands clear of the ground with both weapons drawn.
        dodge_source = GASP + "WalkStart" + direction
        ready = motion(swing(idle, tuck, air_ready if direction == "Right" else tuck, tuck),
                       swing(idle, tuck, air_ready if direction == "Left" else tuck, tuck))
        bake.add(pack, "Dodge" + direction, dodge_source, ready, .55)
    bake.add(pack, "DodgeAir", GASP + "FallLoop", motion(swing(idle, tuck, air_ready, run),
                                                        swing(idle, air_ready, tuck, run)), .56)


def add_equipment(bake, pack, ready):
    drawn = (10, 18, -32, 30, 26, 35)
    for name in ("Equip", "Stow"):
        keys = (((0, HOLSTER), (.23, HOLSTER), (.63, drawn), (1, ready)),
                ((0, HOLSTER), (.33, HOLSTER), (.74, drawn), (1, ready)))
        if name == "Stow":
            keys = tuple(tuple((1 - t, p) for t, p in reversed(hand)) for hand in keys)
        bake.add(pack, name, GASP + "Idle", motion(*keys), .7)


def add_pistols(bake):
    add_movement(bake, "Pistols", LOW, GUN_RUN, AIM)
    add_equipment(bake, "Pistols", LOW)
    for context, rest, shot, donor in (
        ("", LOW, HIP, "Idle"), ("Aim", AIM, AIM, "Idle"),
        ("Crouch", LOW, HIP, "CrouchIdle"), ("CrouchAim", AIM, AIM, "CrouchIdle"),
    ):
        for hands in ("Right", "Left", "Both"):
            recoil = (shot[0] - 9, shot[1] + 2, shot[2] + 8, shot[3] + 5, shot[4] + 17, shot[5] + 5)
            loaded = pulse(rest, shot, recoil, .24, .78)
            dry = pulse(rest, shot, blend(shot, recoil, .15), .24, .72)
            hold = ((0, rest), (1, rest))
            for action, curve in (("Fire", loaded), ("Dry", dry)):
                if action == "Dry" and hands == "Both":
                    continue
                bake.add("Pistols", action + hands + context, GASP + donor,
                         motion(curve if hands != "Left" else hold, curve if hands != "Right" else hold),
                         .46 if hands != "Both" else .58)
    for suffix, donor in (("", "Idle"), ("Crouch", "CrouchIdle")):
        for hands in ("Right", "Left", "Both"):
            rest = ((0, LOW), (1, LOW))
            right = ((0, LOW), (.24, GUN_RELOAD), (.43, GUN_CHECK), (.54, GUN_RELOAD), (.76, HIP), (1, LOW))
            left = ((0, LOW), (.21, GUN_RELOAD), (.39, GUN_CHECK), (.55, GUN_RELOAD), (.8, HIP), (1, LOW))
            if hands == "Both":
                left = ((0, LOW), (.34, LOW), (.49, GUN_RELOAD), (.63, GUN_CHECK), (.78, GUN_RELOAD), (1, LOW))
            bake.add("Pistols", "Reload" + hands + suffix, GASP + donor,
                     motion(right if hands != "Left" else rest, left if hands != "Right" else rest),
                     1.52 if hands == "Both" else 1.03)


def add_daggers(bake):
    add_movement(bake, "Daggers", DAGGER, DAGGER_RUN)
    add_equipment(bake, "Daggers", DAGGER)
    chains = {
        "Center": (("R", "Slash", None), ("L", "Backhand", None), ("R", "Hook", None),
                   ("L", "Thrust", None), ("R", "Uppercut", "Cross"), ("L", "Cross", "Overhead")),
        "Forward": (("R", "Thrust", None), ("L", "Slash", None), ("R", "Rake", "Thrust"), ("L", "Thrust", "Thrust")),
        "Back": (("L", "Rake", None), ("R", "Low", None), ("L", "Cross", "Backhand"), ("R", "Uppercut", "Thrust")),
        "Right": (("R", "Backhand", None), ("L", "Cross", None), ("R", "Slash", "Low"), ("R", "Hook", "Uppercut")),
        "Left": (("L", "Backhand", None), ("R", "Cross", None), ("L", "Slash", "Low"), ("L", "Hook", "Uppercut")),
    }
    donors = {"Center": (1, 2, 3, 5, 4, 6), "Forward": (5, 2, 3, 5),
              "Back": (2, 4, 1, 3), "Right": (3, 2, 4, 1), "Left": (2, 3, 1, 4)}
    for direction, chain in chains.items():
        for index, (hand, first, second) in enumerate(chain):
            source = SWORDS + f"Anim_Attack_{donors[direction][index]:02}"
            bake.add("Daggers", f"{direction}{index + 1}", source, dagger_attack(hand, first, second),
                     .78 if second else .54, clip_range=(.08, .82))
    special = {
        "HeavyCenter": ("R", "Overhead", "Cross", 4), "HeavyForward": ("L", "Thrust", "Thrust", 5),
        "HeavyBack": ("R", "Rake", "Hook", 3), "HeavyRight": ("R", "Cross", "Backhand", 4),
        "HeavyLeft": ("L", "Cross", "Backhand", 2), "Sprint": ("R", "Thrust", "Slash", 5),
        "Riposte": ("L", "Thrust", "Thrust", 5), "Flourish": ("R", "Uppercut", "Backhand", 6),
    }
    for name, (hand, first, second, donor) in special.items():
        bake.add("Daggers", name, SWORDS + f"Anim_Attack_{donor:02}", dagger_attack(hand, first, second),
                 .7 if name in ("Sprint", "Riposte") else .92, clip_range=(.1, .85))
    # Keep the installed double-stab shoulder, hand and timing choreography as its own finisher.
    bake.add("Daggers", "DoubleStab", STAB, None, .87, preserve_arms=True)
    for name, hand, first, second in (("AirSlash", "R", "Slash", None), ("AirSweep", "L", "Cross", "Backhand"),
                                      ("AirDive", "R", "Down", "Thrust")):
        bake.add("Daggers", name, SWORDS + "Anim_Jump_Loop", dagger_attack(hand, first, second), .65)
    for name, ready, duration in (
        ("GuardStart", motion(pulse(DAGGER, CROSS_GUARD, CROSS_GUARD, .25, 1), pulse(DAGGER, CROSS_GUARD, CROSS_GUARD, .25, 1)), .30),
        ("GuardLoop", gait(CROSS_GUARD, .8, 0), 1.02),
        ("GuardHit", motion(swing(CROSS_GUARD, HOOK, CROSS, CROSS_GUARD), swing(CROSS_GUARD, HOOK, CROSS, CROSS_GUARD)), .41),
        ("GuardHitRight", motion(swing(CROSS_GUARD, HOOK, LOW_CUT, CROSS_GUARD), swing(CROSS_GUARD, HOOK, HOOK, CROSS_GUARD)), .42),
        ("GuardHitLeft", motion(swing(CROSS_GUARD, HOOK, HOOK, CROSS_GUARD), swing(CROSS_GUARD, HOOK, LOW_CUT, CROSS_GUARD)), .42),
        ("Parry", motion(swing(CROSS_GUARD, HIGH, OUT, UP_CUT), swing(CROSS_GUARD, HOOK, CROSS, DAGGER)), .41),
    ):
        bake.add("Daggers", name, GASP + "Idle", ready, duration)



def add_actorcore(bake):
    importer = runpy.run_path(str(Path(__file__).with_name("import_actorcore_dual_wield.py")))
    for name, source in importer["import_clips"](bake.mesh).items():
        # The exported takes have a 30-second preview tail. Keep the actual draw, lower or shooting step.
        first, last, duration = {
            "DrawBehindBack": (23, 56, .92), "LowerGuns": (29, 48, .67), "FireAdvance": (100, 128, .93)
        }[name]
        frames = source.get_play_length() * 30
        source_key = "ActorCore/" + name
        bake.sources[source_key] = source
        bake.add("Pistols", name, source_key, None, duration, clip_range=(first / frames, last / frames), preserve_arms=True)


if __name__ == "__main__":
    chain_knives = runpy.run_path(str(Path(__file__).with_name("build_chain_knives.py")))
    baker = Bake()
    add_daggers(baker)
    add_pistols(baker)
    add_actorcore(baker)
    chain_knives["add_chain_knives"](baker)
    baker.register()
