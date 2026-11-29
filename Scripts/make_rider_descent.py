"""Build Scarlett's air-dismount descent loop: Serath's poised hover, loosened.

Run in the editor (path without spaces):
  UnrealEditor-Cmd.exe Scaleborn.uproject -ExecCmds="py <path>/make_rider_descent.py" -unattended -nullrhi

The pack hover (Fab/Paragon/HoverLoop) holds one rigid pose. Each frame here takes that pose and slerps every bone part
of the way toward the matching frame of the fall loop (Fab/Recovery/FallLoop), so arms and legs drift and trail in
the air while spine and head stay poised. The blend weights breathe slowly, a little out of step between left and
right, and the torso gets a gentle roll and arch. Both sources are sampled at normalized time over one loop length,
so the result loops without a seam.
Output: /Game/Scaleborn/Rider/Riding/Mount_Dismount_Animations/AS_SB_DismountDescent
(UScalebornRiderAnimationComponent registers it as "Riding/Mount_Dismount_Animations/AS_SB_DismountDescent").
"""
import unreal, math, json, os

HOVER = "/Game/Scaleborn/Rider/Fab/Paragon/HoverLoop"
FALL = "/Game/Scaleborn/Rider/Fab/Recovery/anim_FallLoop_01_L"   # catalog id Fab/Recovery/FallLoop
DST = "/Game/Scaleborn/Rider/Riding/Mount_Dismount_Animations/AS_SB_DismountDescent"
LOG = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/descent_build.json"
FPS = 30.0
LOOP = 2.4           # seconds per loop
eal = unreal.EditorAssetLibrary
lib = unreal.AnimationLibrary

def qnorm(q):
    l = math.sqrt(sum(c * c for c in q)) or 1.0
    return tuple(c / l for c in q)
def qmul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)
def qaxis(axis, deg):
    a = math.radians(deg) * 0.5; s = math.sin(a)
    return (axis[0] * s, axis[1] * s, axis[2] * s, math.cos(a))
def qslerp(a, b, t):
    d = sum(x * y for x, y in zip(a, b))
    if d < 0: b = tuple(-c for c in b); d = -d
    if d > 0.9995: return qnorm(tuple(x + (y - x) * t for x, y in zip(a, b)))
    th = math.acos(min(1.0, d)); s = math.sin(th)
    wa = math.sin((1 - t) * th) / s; wb = math.sin(t * th) / s
    return qnorm(tuple(wa * x + wb * y for x, y in zip(a, b)))
def wave(t, phase=0.0, cycles=1): return math.sin(2 * math.pi * (cycles * t / LOOP + phase))

# How far each body part loosens toward the fall loop (base, breathing amplitude, phase).
def part(bone):
    b = bone.lower()
    if b.endswith("_l") and any(k in b for k in ("clavicle", "upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky")):
        return 0.38, 0.12, 0.0
    if b.endswith("_r") and any(k in b for k in ("clavicle", "upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky")):
        return 0.38, 0.12, 0.31
    if any(k in b for k in ("thigh", "calf", "foot", "ball")):
        return 0.42, 0.10, 0.17 if b.endswith("_l") else 0.52
    if "spine" in b or "pelvis" in b:
        return 0.16, 0.05, 0.1
    if "neck" in b or "head" in b:
        return 0.12, 0.05, 0.4
    return 0.0, 0.0, 0.0

try:
    hover, fall = unreal.load_asset(HOVER), unreal.load_asset(FALL)
    if not hover or not fall:
        raise RuntimeError("missing source clip")
    tracks = [str(b) for b in lib.get_animation_track_names(hover)]
    fall_tracks = set(str(b) for b in lib.get_animation_track_names(fall))
    nh, nf = lib.get_num_keys(hover), lib.get_num_keys(fall)

    def sample(anim, n, u):
        f = int(round(u * (n - 1))) % max(1, n - 1)
        xs = lib.get_bone_poses_for_frame(anim, [unreal.Name(b) for b in tracks], f, False)
        return {b: x for b, x in zip(tracks, xs)}

    if eal.does_asset_exist(DST):
        eal.delete_asset(DST)
    if not eal.duplicate_asset(HOVER, DST):
        raise RuntimeError("could not duplicate hover")
    anim = unreal.load_asset(DST)
    frames = int(round(LOOP * FPS))
    keys = {b: ([], [], []) for b in tracks}
    for f in range(frames + 1):
        t = f / FPS; u = (f % frames) / frames
        H, F = sample(hover, nh, u), sample(fall, nf, u)
        for b in tracks:
            h = H[b]; hq = (h.rotation.x, h.rotation.y, h.rotation.z, h.rotation.w)
            q = hq
            base, amp, ph = part(b)
            if base > 0 and b in fall_tracks:
                x = F[b]; fq = (x.rotation.x, x.rotation.y, x.rotation.z, x.rotation.w)
                q = qslerp(hq, fq, max(0.0, base + amp * wave(t, ph)))
            bl = b.lower()
            # a slow roll and arch through the torso, and the head drifting with it
            if bl in ("spine_02", "spine_03"):
                q = qnorm(qmul(q, qaxis((1, 0, 0), 2.5 * wave(t, 0.0))))
                q = qnorm(qmul(q, qaxis((0, 0, 1), 2.0 * wave(t, 0.25, 2))))
            if bl == "head":
                q = qnorm(qmul(q, qaxis((1, 0, 0), -3.0 * wave(t, 0.15))))
            keys[b][0].append(unreal.Vector(h.translation.x, h.translation.y, h.translation.z))
            keys[b][1].append(unreal.Quat(*q))
            keys[b][2].append(unreal.Vector(h.scale3d.x, h.scale3d.y, h.scale3d.z))
    ctrl = anim.controller
    ctrl.open_bracket("Build descent", False)
    ctrl.set_number_of_frames(unreal.FrameNumber(frames), False)
    for b in tracks:
        ctrl.set_bone_track_keys(unreal.Name(b), keys[b][0], keys[b][1], keys[b][2], False)
    ctrl.close_bracket(False)
    lib.remove_all_animation_notify_tracks(anim)
    eal.save_loaded_asset(anim, False)
    result = {"asset": DST, "length": anim.get_play_length(), "keys": lib.get_num_keys(anim), "tracks": len(tracks),
              "blended": len([b for b in tracks if part(b)[0] > 0 and b in fall_tracks])}
except Exception as e:
    import traceback
    result = {"error": traceback.format_exc()}
os.makedirs(os.path.dirname(LOG), exist_ok=True)
open(LOG, "w").write(json.dumps(result, indent=1))
unreal.log("DESCENT DONE " + json.dumps(result)[:400])
unreal.SystemLibrary.quit_editor()
