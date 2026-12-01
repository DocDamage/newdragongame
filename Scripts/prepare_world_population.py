"""Prepare local character meshes and animations for the Unreal Interchange import."""

import json
from math import cos, pi, radians, sin, sqrt
import os
from pathlib import Path, PurePosixPath
import re
import struct
import zipfile

from rig_population_enemies import bind_character, enemy_clips, walk_quadruped


PROJECT = Path(__file__).resolve().parents[1]
SOURCE = Path(os.environ.get("SCALEBORN_CHARACTER_ARCHIVES", PROJECT.parent))
STAGING = PROJECT / "Saved" / "WorldPopulationImport"
ARCHIVES = {"Villagers": ("Fantasy_Villagers_And_NPCs_20_GLB.zip", 20),
            "Enemies": ("RPG_Enemies_Vol2_29_GLB.zip", 29)}


def multiply(a, b):
    x, y, z, w = a
    i, j, k, s = b
    return (w*i + x*s + y*k - z*j, w*j - x*k + y*s + z*i,
            w*k + x*j - y*i + z*s, w*s - x*i - y*j - z*k)


def inverse(q):
    return (-q[0], -q[1], -q[2], q[3])


def turn(axis, angle):
    half = radians(angle) / 2
    return (*(v * sin(half) for v in axis), cos(half))


def add_animations(document, binary, faction, style=None, bones=(), neutral_arms=0):
    """Key local rotations for humanoid rigs while preserving the imported bind poses."""
    nodes = document["nodes"]
    joints = {nodes[i].get("name", "").split(":")[-1].lower(): i
              for skin in document.get("skins", []) for i in skin["joints"]}
    if style is None and not {"hips", "head", "leftarm", "rightarm", "leftupleg", "rightupleg"} <= joints.keys():
        return []
    parents = {child: i for i, node in enumerate(nodes) for child in node.get("children", [])}
    identity = (0, 0, 0, 1)

    def orientation(index):
        rest = nodes[index].get("rotation", identity)
        return multiply(orientation(parents[index]), rest) if index in parents else rest

    def accessor(rows, kind):
        values = [v for row in rows for v in row]
        view = len(document["bufferViews"])
        document["bufferViews"].append(dict(buffer=0, byteOffset=len(binary), byteLength=len(values)*4))
        binary.extend(struct.pack(f"<{len(values)}f", *values))
        index = len(document["accessors"])
        document["accessors"].append(dict(bufferView=view, componentType=5126, count=len(rows), type=kind,
                                          min=[min(c) for c in zip(*rows)], max=[max(c) for c in zip(*rows)]))
        return index

    def animate(name, duration, poses):
        if any(clip.get("name") == name for clip in document.get("animations", [])):
            return name
        inputs = accessor([(duration * i / (len(poses) - 1),) for i in range(len(poses))], "SCALAR")
        animation = dict(name=name, channels=[], samplers=[])
        for joint in sorted(set().union(*poses) & joints.keys()):
            index = joints[joint]
            rest = nodes[index].get("rotation", identity)
            basis = orientation(index)
            keys = []
            for pose in poses:
                pitch, yaw, roll = pose.get(joint, (0, 0, 0))
                if joint == "leftarm":
                    roll -= neutral_arms
                if joint == "rightarm":
                    roll += neutral_arms
                delta = multiply(turn((0, 1, 0), yaw), multiply(turn((1, 0, 0), pitch), turn((0, 0, 1), roll)))
                rotation = multiply(rest, multiply(inverse(basis), multiply(delta, basis)))
                length = sqrt(sum(v*v for v in rotation))
                keys.append(tuple(v / length for v in rotation))
            slot = len(animation["samplers"])
            animation["samplers"].append(dict(input=inputs, output=accessor(keys, "VEC4"), interpolation="LINEAR"))
            animation["channels"].append(dict(sampler=slot, target=dict(node=index, path="rotation")))
        document.setdefault("animations", []).append(animation)
        return name

    if style and faction == "Enemies":
        return [animate(name, duration, keys) for name, duration, keys in enemy_clips(style, bones)]
    phases = [2*pi*i/16 for i in range(17)]
    if style == "ox":
        return [
            animate("GatherIdle", 3.2, [{"head": (3*sin(t), 4*sin(t), 0), "tail": (0, 12*sin(t), 0)} for t in phases]),
            animate("GatherWalk", 1.19, [walk_quadruped(t, False) for t in phases]),
            animate("GatherTalk", 1.55, [{}, {"neck": (-13, 0, 0), "head": (17, 11, 5)},
                                         {"neck": (-7, 0, 0), "head": (-9, -13, -4)}, {}]),
        ]
    names = [animate("GatherIdle", 3.0, [
        {"spine": (1.4*sin(t), 0, 0.9*sin(t)), "head": (1.2*sin(t), 4*sin(t), 0),
         "leftarm": (0, 0, 1.6*sin(t)), "rightarm": (0, 0, -1.6*sin(t))}
        for t in phases])]
    existing = {clip.get("name") for clip in document.get("animations", [])}
    if "Walking" not in existing:
        names.append(animate("GatherWalk", 1.04, [
            {"leftupleg": (-21*sin(t), 0, 0), "rightupleg": (21*sin(t), 0, 0),
             "leftleg": (24*max(0, sin(t-0.6)), 0, 0), "rightleg": (24*max(0, -sin(t-0.6)), 0, 0),
             "leftfoot": (-8*sin(t), 0, 0), "rightfoot": (8*sin(t), 0, 0),
             "leftarm": (13*sin(t), 0, 0), "rightarm": (-13*sin(t), 0, 0),
             "spine": (4, -3*sin(t), 0)}
            for t in phases]))
    if faction == "Villagers":
        names.append(animate("GatherTalk", 1.8, [
            {}, {"head": (8, 4, 0), "rightarm": (-18, 0, -3), "rightforearm": (-29, 0, 0)},
            {"head": (-3, -4, 0), "rightarm": (-30, 2, -8), "rightforearm": (-41, 0, 0)},
            {"head": (6, 1, 0), "rightarm": (-15, 0, 0), "rightforearm": (-21, 0, 0)}, {}]))
    else:
        names.append(animate("GatherStrike", .96, [
            {}, {"spine": (-7, -19, 0), "rightarm": (-62, -10, -24), "rightforearm": (-28, 0, 0)},
            {"spine": (-8, -23, 0), "rightarm": (-77, -12, -33), "rightforearm": (-36, 0, 0)},
            {"spine": (13, 25, -4), "rightarm": (-26, 22, 13), "rightforearm": (-8, 0, 0)}, {}]))
    return names


def prepare(archive, entry, target, faction, *, clip_aliases=None, generate=True):
    return prepare_glb(archive.read(entry), target, faction, clip_aliases=clip_aliases, generate=generate)


def prepare_glb(data, target, faction, *, clip_aliases=None, generate=True):
    size = struct.unpack_from("<I", data, 12)[0]
    document = json.loads(data[20:20 + size])
    if clip_aliases:
        for animation in document.get("animations", []):
            name = animation.get("name", "")
            animation["name"] = clip_aliases.get(name, name)
    embedded = [a.get("name", "") for a in document.get("animations", [])
                if any(document["accessors"][s["input"]].get("max", [0])[0] > .25 for s in a["samplers"])]
    binary = bytearray(data[28 + size:])
    style, bones = None, []
    if generate and not document.get("skins"):
        style, bones = bind_character(document, binary, target.stem)
    neutral_arms = {"Armored_Footman": 43, "Dark_Knight": 33, "Shadow_Rogue": 30}.get(target.stem, 0)
    generated = add_animations(document, binary, faction, style, bones, neutral_arms) if generate else []
    result = {"clips": list(dict.fromkeys(embedded + generated)), "rigged": bool(document.get("skins")), "new_bones": bones}
    if not generated and not clip_aliases:
        target.write_bytes(data)
        return result
    document["buffers"][0]["byteLength"] = len(binary)
    encoded = json.dumps(document, separators=(",", ":")).encode()
    encoded += b" " * (-len(encoded) % 4)
    with target.open("wb") as output:
        output.write(struct.pack("<4sIII4s", b"glTF", 2, 28 + len(encoded) + len(binary), len(encoded), b"JSON"))
        output.write(encoded)
        output.write(struct.pack("<I4s", len(binary), b"BIN\0"))
        output.write(binary)
    return result


def main():
    manifest = {}
    for faction, (filename, count) in ARCHIVES.items():
        with zipfile.ZipFile(SOURCE / filename) as archive:
            entries = [item for item in archive.namelist() if re.fullmatch(r"models_glb/[A-Za-z0-9_]+\.glb", item)]
            if len(entries) != count:
                raise RuntimeError(f"Expected {count} models in {filename}, found {len(entries)}")
            for item in entries:
                name = PurePosixPath(item).stem
                target = STAGING / faction / f"{name}.glb"
                target.parent.mkdir(parents=True, exist_ok=True)
                manifest[name] = {"faction": faction, **prepare(archive, item, target, faction)}
                print(f"Prepared {name}", flush=True)
    (STAGING / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
