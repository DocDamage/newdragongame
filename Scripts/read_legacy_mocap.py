"""Decode the four FBX 6.1 captures using ufbx and store sampled skeletal transforms."""
import gc
import json
from pathlib import Path

import ufbx


FILES = {
    "SideSkip": "0005_SideSkip001.fbx",
    "Cartwheel": "0007_Cartwheel001.fbx",
    "Skipping": "0008_Skipping001.fbx",
    "ParkourRoll": "0017_ParkourRoll001.fbx",
}
JOINTS = (
    "Hips", "Spine", "Spine1", "Neck", "Head", "Head_End",
    "LeftUpLeg", "LeftLeg", "LeftFoot", "LeftToeBase", "L_Toe_End",
    "RightUpLeg", "RightLeg", "RightFoot", "RightToeBase", "R_Toe_End",
    "LeftShoulder", "LeftArm", "LeftForeArm", "LeftHand", "LeftHandThumb", "L_Thumb_End", "L_Wrist_End",
    "RightShoulder", "RightArm", "RightForeArm", "RightHand", "RightHandThumb", "R_Thumb_End", "R_Wrist_End",
)
project = Path.cwd()
source = project.parent / "new animations"
out = project / "Saved" / "LegacyMocapImport"
out.mkdir(parents=True, exist_ok=True)
captures = {}
raw_scenes = []
# Keep native scene handles alive while the FBX 6 captures are being sampled.
gc.disable()
for label, filename in FILES.items():
    scene = ufbx.load_file(str(source / filename))
    raw_scenes.append(scene)
    # The x2d_2fg roll take contains optical markers but no solved skeleton motion.
    stack = (next(take for take in scene.anim_stacks if take.name == "ParkourRoll_x2d")
             if label == "ParkourRoll" else scene.anim_stacks[0])
    animation = stack.anim
    nodes = [scene.find_node(name) for name in JOINTS]
    joints = {}
    for node in nodes:
        parent = node.parent
        joints[node.name] = parent.name if parent and parent.name in JOINTS else None
    start = stack.time_begin
    frames = []
    for i in range(round((stack.time_end - start) * 30) + 1):
        time = min(stack.time_end, start + i / 30)
        frame = {}
        for node in nodes:
            pose = node.evaluate_transform(animation, time)
            frame[node.name] = [list(pose.translation), list(pose.rotation)]
        frames.append(frame)
    raw_scenes.append((nodes, stack, animation))
    captures[label] = {"source_file": filename, "rate": 30, "joints": joints, "frames": frames}
    print(f"SCALEBORN LEGACY MOCAP {label} {len(frames)} frames, {len(joints)} joints", flush=True)
(out / "capture.json").write_text(json.dumps(captures, separators=(",", ":")), encoding="utf-8")
