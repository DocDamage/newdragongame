"""Bake additional population clips against the skeletal meshes already imported in Unreal."""

import json
from math import cos, pi, radians, sin, sqrt
import os
from pathlib import Path
import re
import runpy
import traceback

import unreal


ROOT = "/Game/Scaleborn/World/Population"
PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
POSES = unreal.AnimPoseExtensions
FPS = 30
QUICK = {"Crouching_Goblin", "Crimson_Dark_Knight", "Halloween_Butcher", "Desert_Devil_Rigged",
         "Desert_Ghoul_Rigged", "Mutated_Humanoid", "Neon_Ironfang_Tiger"}
MYSTICS = {"Azure_Deathlord", "The_Wailing_Horror", "Skull_Lich_Villain", "Shardbound_Wraith",
           "Abyss_Lord_Demon", "Shadowbane_Archon"}
GUARDS = {"Armored_Footman", "Dark_Knight", "Dragon_Shield_Knight", "Time_Guardian_Rigged", "Time_Executioner_Rigged"}
SCHOLARS = {"Hooded_Time_Keeper_Rigged", "Ice_Sorceress", "Aurelion_Winged_Saint", "Sophion_Dark_Winged_Saint",
            "Seraphiel_Dark_Saint", "Elyndra_Fairy_Saint_Rigged"}
VARIATIONS = runpy.run_path(str(Path(__file__).with_name("population_motion_variations.py")))


def resident_clips(name):
    if name == "Ox_With_Bells":
        return {
            "Observe": (2.1, [{}, {"neck": (8, 10, 0), "head": (-7, 14, 5)},
                              {"head": (7, -18, -4), "tail": (0, 26, 0)}, {}]),
            "Routine": (3.3, [{}, {"neck": (32, 5, 0), "head": (26, -4, 0)},
                              {"neck": (42, 3, 0), "head": (39, 6, 0), "tailtip": (0, 33, 0)},
                              {"neck": (33, -6, 0), "head": (30, -4, 0)}, {}]),
            "Greet": (1.4, [{}, {"neck": (-12, 0, 0), "head": (14, 17, -4)},
                            {"head": (-14, -16, 6), "tail": (0, 28, 0)}, {}]),
            "Explain": (1.85, [{}, {"head": (15, -9, 0), "leftfrontleg": (12, 0, 0), "leftfrontshin": (18, 0, 0)},
                               {"head": (-9, 8, 0), "tailtip": (0, 28, 0)}, {}]),
            "Listen": (1.45, [{}, {"head": (4, 15, 8), "neck": (-8, 4, 0)}, {"head": (-3, 7, 3)}, {}]),
        }
    guard = name in GUARDS
    scholar = name in SCHOLARS
    return {
        "Observe": (2.35, [{}, {"spine": (0, 8, 2), "head": (2, 26, 1), "leftwing": (0, 12, 0)},
                           {"head": (-5, 16, 0)}, {"spine": (1, -9, 0), "head": (4, -24, -2)}, {}]),
        "Routine": (2.85, [{}, {"spine": (9, -6, 3), "head": (14, 5, 0), "rightforearm": (-37, 10, 0),
                                "leftforearm": (-23, -11, 2), "leftwing": (0, -11, -7)},
                           {"spine": (12, 7, -6), "head": (19, -7, 2), "rightarm": (-14, 13, -7),
                            "leftarm": (-17, -10, 5), "rightforearm": (-53, 6, 2), "rightwing": (0, 16, 5)},
                           {"spine": (4, 0, 5), "head": (6, 5, 0), "leftforearm": (-13, 0, 0)}, {}]),
        "Greet": (1.35 if guard else 1.62, [
            {}, {"head": (6, -3, 4), "rightarm": (-25, -6, -15), "rightforearm": (-47, 0, -6)},
            {"head": (13 if guard else -6, 5, -3), "spine": (7 if guard else 2, 0, 1),
             "rightarm": (-30 if guard else -47, 9, -15), "rightforearm": (-52 if guard else -32, 0, 7),
             "leftarm": (-17 if scholar else -2, 4, -8)},
            {"head": (-3, 0, 0), "rightforearm": (-28, 0, 0)}, {}]),
        "Explain": (2.15, [
            {}, {"head": (4, 10, -5), "spine": (2, 7, -2), "leftforearm": (-38, 0, 6), "rightforearm": (-27, 0, 0)},
            {"head": (-8, -12, 0), "spine": (6, -14, 5), "rightarm": (-37, -12, -15), "rightforearm": (-26, 0, 11)},
            {"head": (3, 11, 2), "leftarm": (-26, 13, 9), "leftforearm": (-44, 0, 3), "rightforearm": (-19, 0, 0)}, {}]),
        "Listen": (1.65, [{}, {"head": (7, -6, -7), "spine": (4, 0, -3)},
                          {"head": (14, 5, 1)}, {"head": (-6, 1, 0), "spine": (-1, -4, 0)}, {}]),
    }


def running_pose(t, four_legs, mounted, spectral):
    phase = sin(t)
    if four_legs:
        pose = {"spine": (8*sin(2*t), 0, 3*phase), "head": (-7*sin(2*t), 0, 0),
                "tail": (8, 20*phase, 0), "riderspine": (-5*sin(2*t), 0, -7*phase)}
        rear = sin(t+.95) if not mounted else -phase
        for prefix, stride in (("leftfront", phase), ("rightfront", -phase), ("leftrear", rear), ("rightrear", -rear)):
            pose[prefix + "leg"] = (-38*stride, 0, 0)
            pose[prefix + "shin"] = (42*max(0, stride), 0, 0)
            pose[prefix + "paw"] = (-17*stride, 0, 0)
        return pose
    if spectral:
        return {"hips": (8, 0, 3*phase, .022 * sin(2*t)), "spine": (7, 8*phase, 0),
                "lefttendril": (21*phase, 12*phase, 0), "righttendril": (-21*phase, -12*phase, 0),
                "leftarm": (-14, 4*phase, -2), "rightarm": (-16, -4*phase, 2), "head": (-9, 0, 0)}
    return {"hips": (6, -5*phase, 0, .016 * sin(2*t)), "spine": (9, 7*phase, 3*phase),
            "leftupleg": (-34*phase, 0, 0), "rightupleg": (34*phase, 0, 0),
            "leftleg": (42*max(0, sin(t-.49)), 0, 0), "rightleg": (42*max(0, -sin(t-.49)), 0, 0),
            "leftfoot": (-12*phase, 0, 0), "rightfoot": (12*phase, 0, 0),
            "leftarm": (24*phase, 0, -5), "rightarm": (-24*phase, 0, 5),
            "leftforearm": (-22, 0, 0), "rightforearm": (-22, 0, 0), "head": (-6, 0, 0)}


def enemy_clips(name):
    mounted = name == "Headless_Horseman"
    four_legs = mounted or name in {"Neon_Ironfang_Tiger", "Crimson_Eyed_Hellhound", "Cinder_Hellhound"}
    spectral = name in {"Skull_Lich_Villain", "Shardbound_Wraith"}
    mystic = name in MYSTICS
    quick = name in QUICK
    if four_legs:
        alert = [{}, {"neck": (-16, 5, 0), "head": (-18, 9, 0), "riderspine": (-10, 0, 0)},
                 {"neck": (-14, 0, 0), "head": (14, -5, 0), "rightfrontleg": (11, 0, 0)}, {}]
        windup = {"chest": (15, 0, 0), "neck": (-17, 0, 0), "rightfrontleg": (27, 0, 0), "rightarm": (-24, 12, 0)}
        impact = {"chest": (-15, -10, 2), "head": (12, 13, 0), "rightfrontleg": (-31, 0, 0), "rightarm": (6, -21, 0)}
        follow = {"chest": (-11, 13, -3), "leftfrontleg": (-32, 0, 0), "neck": (9, -9, 0), "leftarm": (-24, 15, 0)}
        fall = {"hips": (7, 0, 84, -.42), "leftfrontleg": (-26, 0, 11), "rightfrontleg": (15, 0, 13),
                "leftrearshin": (34, 0, 0), "rightrearshin": (44, 0, 0), "riderspine": (24, -12, 13), "head": (15, 0, 10)}
    else:
        alert = [{}, {"spine": (-12, 0, 0), "head": (-14, 9, 0), "leftarm": (-21, -17, -13),
                      "rightarm": (-20, 13, 12), "leftwing": (0, 16, 0), "rightwing": (0, -16, 0)},
                 {"head": (9, -6, 0), "spine": (8, 0, 0), "leftforearm": (-38, 0, 0), "rightforearm": (-42, 0, 0)}, {}]
        windup = {"spine": (-9, -27 if mystic else 24, -7), "leftarm": (-51, -20, -25), "leftforearm": (-34, 0, 0),
                  "rightarm": (-32 if mystic else -4, 17, 15), "rightlowerarm": (-20, 9, 0), "leftlowerarm": (-37, -9, 0)}
        impact = {"spine": (18 if quick else 10, 11 if mystic else -30, 6), "head": (-6, -8, 0),
                  "leftarm": (-31, 22, 9), "leftforearm": (-7, 0, 0), "rightarm": (-29, -17, 2),
                  "leftlowerarm": (-3, 19, 0), "rightlowerarm": (-16, -14, 0), "mantlehem": (18, 0, -5)}
        follow = {"spine": (14, 34, -5), "rightarm": (-42, -8, 18), "leftarm": (-27, 17, -12),
                  "rightforearm": (-12, 0, 0), "rightlowerarm": (-33, 8, 0), "leftlowerarm": (-28, -8, 0),
                  "lefttendril": (-16, 12, 0), "righttendril": (-22, -12, 0)}
        fall = {"hips": (4, -9, 86, -.43), "spine": (13, 9, 6), "head": (14, 3, 4), "leftupleg": (-26, 0, 15),
                "rightupleg": (-15, 0, 18), "leftleg": (43, 0, 3), "rightleg": (24, 0, 2),
                "leftarm": (-34, -1, 9), "rightarm": (-18, 7, -12), "lefttendril": (22, 14, 7),
                "righttendril": (18, -6, -12), "leftwing": (0, -34, -13), "rightwing": (0, 31, 22)}
    return {
        "Alert": (.66, alert),
        "Run": (.7 if quick else .96, [running_pose(2*pi*i/16, four_legs, mounted, spectral) for i in range(17)]),
        "AltStrike": (1.12, [{}, windup, windup, impact, {}]),
        "FollowUp": (.86, [{}, impact, windup, follow, {}]),
        "Recover": (.69, [{"spine": (17, 4, 1), "head": (9, 0, 0), "leftforearm": (-24, 0, 0)},
                           {"spine": (11, -2, 0), "neck": (7, 0, 0), "head": (-8, 3, 0)}, {}]),
        "ReactSide": (.43, [{}, {"spine": (-6, -18, 16), "head": (3, -14, -12), "riderspine": (0, -12, 8),
                                 "rightarm": (-14, 0, 9), "rightwing": (0, 15, -6), "chest": (-6, -7, 5)},
                             {"spine": (3, 6, -4), "head": (-4, 4, 0)}, {}]),
        "Fall": (1.2, [{}, {"hips": (9, -5, 18, -.1), "spine": (13, 0, 7), "head": (7, 1, 10)},
                       {"hips": (11, -6, 54, -.3), "spine": (19, 4, 8), "leftleg": (33, 0, 0), "rightarm": (-24, 0, -7)},
                       fall, fall]),
    }


def multiply(a, b):
    x, y, z, w = a
    i, j, k, s = b
    return (w*i + x*s + y*k - z*j, w*j - x*k + y*s + z*i,
            w*k + x*j - y*i + z*s, w*s - x*i - y*j - z*k)


def inverse(q):
    return (-q[0], -q[1], -q[2], q[3])


def turn(axis, angle):
    half = radians(angle) * .5
    return tuple(value*sin(half) for value in axis) + (cos(half),)


def quat(rotation):
    values = (rotation.x, rotation.y, rotation.z, rotation.w)
    length = sqrt(sum(value*value for value in values))
    return tuple(value / length for value in values)


def canonical(name):
    key = re.sub(r"[^a-z0-9]", "", str(name).lower())
    for prefix in ("mixamorig", "smartrig"):
        key = key.removeprefix(prefix)
    return key


class Rig:
    def __init__(self, mesh, idle, *, use_reference_pose=False):
        self.mesh = mesh
        self.skeleton = mesh.get_editor_property("skeleton")
        self.pose = POSES.get_anim_pose_at_time(idle, 0, unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=mesh))
        self.height = mesh.get_bounds().box_extent.z * 2
        self.bones = {canonical(bone): bone for bone in POSES.get_bone_names(self.pose)}
        self.get_bone_pose = POSES.get_ref_bone_pose if use_reference_pose else POSES.get_bone_pose
        for alias, choices in {"chest": ("spine02", "spine2", "spine01", "spine1")}.items():
            if alias not in self.bones:
                original = next((self.bones[key] for key in choices if key in self.bones), None)
                if original:
                    self.bones[alias] = original

    def track(self, bone, poses, count):
        local = self.get_bone_pose(self.pose, bone, unreal.AnimPoseSpaces.LOCAL)
        world = self.get_bone_pose(self.pose, bone, unreal.AnimPoseSpaces.WORLD)
        base = quat(local.rotation)
        basis = quat(world.rotation)
        relative_to_parent = multiply(base, inverse(basis))
        parent_z_scale = world.scale3d.z / local.scale3d.z if abs(local.scale3d.z) > 1e-6 else 1
        positions, rotations = [], []
        padded = [tuple(pose) + ((0,) if len(pose) == 3 else ()) for pose in poses]
        for frame in range(count + 1):
            key = (len(poses) - 1) * frame / count
            start = min(int(key), len(poses) - 2)
            t = key - start
            t = t*t*(3 - 2*t)
            pitch, yaw, roll, height = (a + (b-a)*t for a, b in zip(padded[start], padded[start+1]))
            # The imported glTF coordinates map +Z forward to +Y in the mesh. A reflected basis reverses rotation axes.
            delta = multiply(turn((0, 0, -1), yaw), multiply(turn((-1, 0, 0), pitch), turn((0, -1, 0), roll)))
            rotation = multiply(relative_to_parent, multiply(delta, basis))
            rotations.append(unreal.Quat(*rotation))
            vertical = (0, 0, height * self.height / max(abs(parent_z_scale), 1e-6), 0)
            x, y, z, _ = multiply(relative_to_parent, multiply(vertical, inverse(relative_to_parent)))
            positions.append(local.translation + unreal.Vector(x, y, z))
        return positions, rotations, [local.scale3d] * (count + 1)


def bake(folder, rig, name, duration, poses):
    asset_name = f"A_Gather{name}"
    path = f"{folder}/{asset_name}"
    asset = unreal.load_asset(path) if ASSETS.does_asset_exist(path) else None
    rate = asset.get_editor_property("data_model_interface").get_frame_rate() if asset else unreal.FrameRate(FPS, 1)
    if asset is None:
        factory = unreal.AnimSequenceFactory()
        factory.set_editor_property("target_skeleton", rig.skeleton)
        factory.set_editor_property("preview_skeletal_mesh", rig.mesh)
        asset = TOOLS.create_asset(asset_name, folder, unreal.AnimSequence, factory)
    if not asset or asset.get_editor_property("skeleton") != rig.skeleton:
        raise RuntimeError(f"Invalid animation asset {path}")
    expected = sorted(set().union(*poses) & rig.bones.keys())
    if not expected:
        raise RuntimeError(f"No supported joints for {path}")
    fps = rate.numerator / rate.denominator
    frames = round(duration * fps)
    controller = asset.get_editor_property("controller")
    existing = set(asset.get_editor_property("data_model_interface").get_bone_track_names())
    controller.open_bracket(f"Bake {asset_name}", False)
    authored = set()
    try:
        controller.set_frame_rate(rate, False)
        controller.set_number_of_frames(unreal.FrameNumber(frames), False)
        for key in expected:
            bone = rig.bones[key]
            if bone in authored:
                continue
            authored.add(bone)
            if bone not in existing and not controller.add_bone_curve(bone, False):
                raise RuntimeError(f"Cannot add bone {bone} to {path}")
            keys = rig.track(bone, [pose.get(key, (0, 0, 0)) for pose in poses], frames)
            if not controller.set_bone_track_keys(bone, *keys, False):
                raise RuntimeError(f"Cannot key bone {bone} in {path}")
    finally:
        controller.close_bracket(False)
    if not ASSETS.save_loaded_asset(asset, False) or abs(asset.get_play_length() - frames / fps) > .04:
        raise RuntimeError(f"Cannot save or verify {path}")
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=rig.mesh)
    samples = [POSES.get_anim_pose_at_time(asset, asset.get_play_length() * t, options) for t in (0, .25, .5, .75, 1)]
    moving = []
    for bone in authored:
        transforms = [POSES.get_bone_pose(sample, bone, unreal.AnimPoseSpaces.LOCAL) for sample in samples]
        origin = transforms[0]
        rotation = quat(origin.rotation)
        if any(abs(sum(a*b for a, b in zip(rotation, quat(key.rotation)))) < .9998
               or (key.translation - origin.translation).length() > 1e-4 for key in transforms[1:]):
            moving.append(str(bone))
    if not moving:
        raise RuntimeError(f"Saved clip has no sampled bone motion: {path}")
    return {"seconds": round(asset.get_play_length(), 3), "tracks": sorted(map(str, authored)), "moving_tracks": sorted(moving)}


def main():
    report = {"characters": {}, "errors": {}}
    manifest = json.loads((PROJECT / "Saved/WorldPopulationImport/manifest.json").read_text(encoding="utf-8"))
    for name, spec in manifest.items():
        faction = spec["faction"]
        folder = f"{ROOT}/{faction}/{name}"
        try:
            mesh = unreal.load_asset(f"{folder}/SK_Model")
            idle = unreal.load_asset(f"{folder}/A_GatherIdle")
            if not mesh or not idle:
                raise RuntimeError(f"Prepare and import {name} first")
            rig = Rig(mesh, idle)
            only_variations = os.environ.get("SCALEBORN_POPULATION_VARIATIONS_ONLY") == "1"
            clips = {} if only_variations else (resident_clips(name) if faction == "Villagers" else enemy_clips(name))
            if not only_variations and faction == "Enemies" and "GatherReact" not in spec["clips"]:
                clips["React"] = (.37, [{}, {"spine": (-16, 3, -4), "head": (-12, 5, 6),
                                             "leftarm": (-12, 17, 0), "rightarm": (-19, -13, 0)},
                                         {"spine": (7, 0, 2), "head": (8, -4, -3)}, {}])
            if faction == "Villagers":
                clips.update(VARIATIONS["resident_variations"](name, name in GUARDS, name in SCHOLARS))
            else:
                clips.update(VARIATIONS["enemy_variations"](name, name in QUICK, name in MYSTICS))
            report["characters"][name] = {clip: bake(folder, rig, clip, *specification)
                                          for clip, specification in clips.items()}
            unreal.log(f"Scaleborn population animation expansion: {name} saved {len(clips)} clips")
        except Exception:
            report["errors"][name] = traceback.format_exc()
            unreal.log_error(report["errors"][name])
    report["passed"] = len(report["characters"]) == 49 and not report["errors"]
    (PROJECT / "Saved/world_population_animation_expansion.json").write_text(json.dumps(report, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
