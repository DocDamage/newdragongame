"""Build the dragon's extra action clips from the FAB pack's clips.

Run in the editor (path without spaces, see run_review.sh):
  UnrealEditor-Cmd.exe Scaleborn.uproject -ExecCmds="py <path>/make_dragon_action_clips.py" -unattended -nullrhi

Every clip starts from a pack clip (or one of the tucked copies from make_tucked_flight_clips.py) and re-poses it frame
by frame in component space, the same way the tuck script does:
  - turns bones about the body's own axes (yaw / pitch / roll), children following
  - aims a bone so the segment to its child points a given way (forward, up, outward weights)
  - takes some bones from another clip (splicing), or blends the whole pose toward another clip
  - exaggerates or damps a clip's motion about its average pose
  - moves the pelvis / chest and keeps the feet planted with a two-bone IK
  - remaps time (holds, speed-ups, new lengths)
The body frame (forward, up, right) is measured per frame from the source pose (pelvis to the neck, world up), so the
same rule works whatever way the mesh is authored. Before building, the rotation signs are checked on a real pose
(pitching the chest up must lift the head, and so on) so a sign slip fails loudly instead of mirroring every clip.

Output goes to /Game/Scaleborn/Dragon/Actions/AS_SB_Dragon_<Name>; the pack's clips are never modified.
A report (per-clip keys, how far the head moved from the source pose, any errors) goes to
Saved/Review/actions/action_build.json.
"""
import unreal, math, json, os

PACK = "/Game/Dragon/Animations/"
TUCK = "/Game/Scaleborn/Dragon/"
REVIEW = "/Game/Maps/Review/ScarlettMount/"
DST = "/Game/Scaleborn/Dragon/Actions/"
FPS = 30.0
LOG = globals().get("LOG") or r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/actions/action_build.json"
# Set ONLY (e.g. from a wrapper script) to a list of clip names (without the AS_SB_Dragon_ prefix) to build just those.
ONLY = globals().get("ONLY")
QUIT = globals().get("QUIT", True)

eal = unreal.EditorAssetLibrary
lib = unreal.AnimationLibrary
report = {}

# ---------------------------------------------------------------- math (x, y, z, w) quaternions, UE convention
def qmul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)
def qinv(q): return (-q[0], -q[1], -q[2], q[3])
def qnorm(q):
    l = math.sqrt(sum(c * c for c in q)) or 1.0
    return tuple(c / l for c in q)
def qrot(q, v):
    r = qmul(qmul(q, (v[0], v[1], v[2], 0.0)), qinv(q)); return (r[0], r[1], r[2])
def qaxis(axis, deg):
    a = math.radians(deg) * 0.5; s = math.sin(a); ax = vn(axis)
    return (ax[0] * s, ax[1] * s, ax[2] * s, math.cos(a))
def qdot(a, b): return sum(x * y for x, y in zip(a, b))
def qslerp(a, b, t):
    d = qdot(a, b)
    if d < 0: b = tuple(-c for c in b); d = -d
    if d > 0.9995:
        return qnorm(tuple(x + (y - x) * t for x, y in zip(a, b)))
    th = math.acos(max(-1.0, min(1.0, d))); s = math.sin(th)
    wa = math.sin((1 - t) * th) / s; wb = math.sin(t * th) / s
    return qnorm(tuple(wa * x + wb * y for x, y in zip(a, b)))
def qpow(q, k):
    """q^k: the same axis, k times the angle (k > 1 exaggerates)."""
    q = q if q[3] >= 0 else tuple(-c for c in q)
    w = max(-1.0, min(1.0, q[3])); th = math.acos(w)
    s = math.sin(th)
    if s < 1e-6: return (0.0, 0.0, 0.0, 1.0)
    ax = (q[0] / s, q[1] / s, q[2] / s); nt = th * k
    return qnorm((ax[0] * math.sin(nt), ax[1] * math.sin(nt), ax[2] * math.sin(nt), math.cos(nt)))
def vadd(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def vsub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def vscale(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def vdot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def vcross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def vlen(a): return math.sqrt(vdot(a, a))
def vn(a):
    l = vlen(a) or 1.0; return (a[0] / l, a[1] / l, a[2] / l)
def vlerp(a, b, t): return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t)
def between(a, b):
    c = vcross(a, b); d = vdot(a, b)
    if d < -0.9999:
        axis = vn(vcross(a, (1, 0, 0)) if abs(a[0]) < 0.9 else vcross(a, (0, 1, 0)))
        return (axis[0], axis[1], axis[2], 0.0)
    return qnorm((c[0], c[1], c[2], 1.0 + d))

# ---------------------------------------------------------------- timing curves
def clamp01(x): return max(0.0, min(1.0, x))
def smooth(x):
    x = clamp01(x); return x * x * (3 - 2 * x)
def ramp(t, a, b):
    """0 before a, eases to 1 at b (b < a ramps down instead)."""
    if b == a: return 1.0 if t >= a else 0.0
    return smooth((t - a) / (b - a))
def env(t, a, b, c, d):
    """Trapezoid: eases in a..b, holds, eases out c..d."""
    return ramp(t, a, b) * (1.0 - ramp(t, c, d))
def pulse(t, a, peak, b):
    """Eases up from a to a peak, then back down by b."""
    if t <= a or t >= b: return 0.0
    return smooth((t - a) / (peak - a)) if t < peak else 1.0 - smooth((t - peak) / (b - peak))
def wave(t, hz, phase=0.0): return math.sin(2 * math.pi * (hz * t + phase))
def kick(t, t0, decay=6.0, hz=0.0):
    """A sharp jolt at t0 that dies away (a recoil)."""
    if t < t0: return 0.0
    x = t - t0
    rise = clamp01(x / 0.05)
    return rise * math.exp(-decay * x) * (math.cos(2 * math.pi * hz * x) if hz else 1.0)

# ---------------------------------------------------------------- skeleton / sampling
SRC_CACHE = {}
def load(path):
    if path not in SRC_CACHE:
        a = unreal.load_asset(path)
        if not a: raise RuntimeError("missing clip " + path)
        SRC_CACHE[path] = a
    return SRC_CACHE[path]

REF = load(PACK + "AS_Dragon_Hover")
TRACKS = [str(b) for b in lib.get_animation_track_names(REF)]
NAME = {b.lower(): b for b in TRACKS}           # lower-case -> track name as the asset spells it
PARENT = {}
for b in TRACKS:
    path = [str(x) for x in lib.find_bone_path_to_root(REF, b)]
    PARENT[b.lower()] = path[1].lower() if len(path) > 1 else None
ORDER = []                                       # parents before children
def _visit(b, seen):
    if b in seen: return
    p = PARENT[b]
    if p: _visit(p, seen)
    seen.add(b); ORDER.append(b)
_seen = set()
for _b in NAME: _visit(_b, _seen)
CHILDREN = {b: [c for c in ORDER if PARENT[c] == b] for b in ORDER}

def B(n): return n.lower()
SIDES = ("l", "r")
SPINE = ["def-spine_01", "def-spine_02", "def-chest"]
NECK = ["def-neck_01", "def-neck_02", "def-neck_03", "def-neck_04"]
NECK_HEAD = NECK + ["def-head"]
TAIL = ["def-tail_%02d" % i for i in range(1, 11)]
def WING(s):
    w = ["def-wing_shoulder_" + s, "def-wing_upper_" + s, "def-wing_fore_" + s, "def-wing_hand_" + s,
         "def-wing_spur_01_" + s, "def-wing_spur_02_" + s]
    for f in range(1, 6):
        for g in range(1, 5):
            w.append("def-wing_f%d_%02d_%s" % (f, g, s))
    return w
WINGS = WING("l") + WING("r")
def HIND(s): return ["def-thigh_" + s, "def-shin_" + s, "def-foot_" + s, "def-toe_" + s]
def FRONT(s): return ["def-shoulder_" + s, "def-upper_arm_" + s, "def-forearm_" + s, "def-hand_" + s, "def-fingers_" + s]
LEGS = HIND("l") + HIND("r") + FRONT("l") + FRONT("r")
HIND_LEGS = HIND("l") + HIND("r")
FRONT_LEGS = FRONT("l") + FRONT("r")
TONGUE = ["def-tongue_01", "def-tongue_02", "def-tongue_03", "def-tongue_04"]

def num_keys(anim): return lib.get_num_keys(anim)
def length(anim): return anim.get_play_length()

POSE_CACHE = {}
def pose(anim, t, loop=True):
    """Local pose {bone: (q, v, s)} at time t (wrapped for loops, clamped otherwise), sampled on the 30 fps grid."""
    L = length(anim)
    n = num_keys(anim)
    if loop and L > 0:
        t = t % L
    t = max(0.0, min(L, t))
    f = int(round(t * FPS))
    f = max(0, min(n - 1, f))
    key = (anim.get_path_name(), f)
    if key not in POSE_CACHE:
        out = {}
        try:
            xs = lib.get_bone_poses_for_frame(anim, [unreal.Name(NAME[b]) for b in ORDER], f, False)
            for b, x in zip(ORDER, xs):
                r = x.rotation; p = x.translation; s = x.scale3d
                out[b] = ((r.x, r.y, r.z, r.w), (p.x, p.y, p.z), (s.x, s.y, s.z))
        except Exception:
            for b in ORDER:
                x = lib.get_bone_pose_for_frame(anim, NAME[b], f, False)
                r = x.rotation; p = x.translation; s = x.scale3d
                out[b] = ((r.x, r.y, r.z, r.w), (p.x, p.y, p.z), (s.x, s.y, s.z))
        POSE_CACHE[key] = out
    return POSE_CACHE[key]

def fk(local):
    cs = {}
    for b in ORDER:
        q, v, s = local[b]
        p = PARENT[b]
        if p:
            pq, pv = cs[p]
            cs[b] = (qnorm(qmul(pq, q)), vadd(pv, qrot(pq, v)))
        else:
            cs[b] = (q, v)
    return cs

# ---------------------------------------------------------------- the per-frame posing context
SIGN = {"yaw": 1.0, "pitch": 1.0, "roll": 1.0}

class Pose:
    def __init__(self, local, t, u, side=None):
        self.local = {b: list(x) for b, x in local.items()}
        self.t = t; self.u = u; self.side = side
        self._cs = None
        cs = self.cs()
        self.base_cs = dict(cs)
        pel = cs["def-pelvis"][1]
        f = vsub(cs["def-neck_04"][1], pel)
        self.fwd = vn((f[0], f[1], 0.0))
        self.up = (0.0, 0.0, 1.0)
        self.right = vn(vcross(self.up, self.fwd))
        # which way is "right" in the bones: the right wing must lie on the +right side
        if vdot(vsub(cs["def-wing_shoulder_r"][1], pel), self.right) < 0:
            self.right = vscale(self.right, -1.0)

    def cs(self):
        if self._cs is None:
            self._cs = fk(self.local)
        return self._cs
    def dirty(self): self._cs = None

    def axis(self, a):
        return {"up": self.up, "right": self.right, "fwd": self.fwd}[a] if isinstance(a, str) else a
    def body(self, f, u, r): return vadd(vadd(vscale(self.fwd, f), vscale(self.up, u)), vscale(self.right, r))

    def turn(self, bone, axis, deg):
        """Turn a bone about a component-space axis through its own pivot (children follow)."""
        if abs(deg) < 1e-4 or bone not in self.local: return
        cs = self.cs()
        Q = qaxis(self.axis(axis), deg)
        nq = qnorm(qmul(Q, cs[bone][0]))
        p = PARENT[bone]
        pq = cs[p][0] if p else (0.0, 0.0, 0.0, 1.0)
        self.local[bone][0] = qnorm(qmul(qinv(pq), nq))
        self.dirty()
    # signed so that: yaw + turns right, pitch + lifts the nose, roll + drops the right side
    def yaw(self, bone, deg): self.turn(bone, "up", deg * SIGN["yaw"])
    def pitch(self, bone, deg): self.turn(bone, "right", deg * SIGN["pitch"])
    def roll(self, bone, deg): self.turn(bone, "fwd", deg * SIGN["roll"])
    def chain(self, bones, fn, total, weights=None):
        weights = weights or [1.0] * len(bones)
        tw = sum(weights)
        for b, w in zip(bones, weights):
            getattr(self, fn)(b, total * w / tw)

    def aim(self, bone, child, want, w=1.0):
        """Point bone->child along want = (forward, up, outward) weights; outward is away from the body's midline."""
        if w <= 1e-4: return
        cs = self.cs()
        bq, bv = cs[bone]
        cur = vn(vsub(cs[child][1], bv))
        pel = cs["def-pelvis"][1]
        out = 1.0 if vdot(vsub(bv, pel), self.right) >= 0 else -1.0
        target = vn(self.body(want[0], want[1], want[2] * out))
        Q = qpow(between(cur, target), clamp01(w)) if w < 1 else between(cur, target)
        nq = qnorm(qmul(Q, bq))
        p = PARENT[bone]
        self.local[bone][0] = qnorm(qmul(qinv(cs[p][0]), nq))
        self.dirty()

    def take(self, src, bones, w=1.0):
        """Blend these bones' local transforms toward another pose."""
        if w <= 1e-4: return
        for b in bones:
            if b in src and b in self.local:
                q, v, s = src[b]
                self.local[b][0] = qslerp(tuple(self.local[b][0]), q, clamp01(w))
                self.local[b][1] = vlerp(tuple(self.local[b][1]), v, clamp01(w))
        self.dirty()

    def amplify(self, bones, mean, k):
        """Exaggerate (k > 1) or damp (k < 1) each bone's motion about the clip's mean pose."""
        for b in bones:
            if b not in mean: continue
            m = mean[b]
            q = tuple(self.local[b][0])
            d = qmul(q, qinv(m))
            self.local[b][0] = qnorm(qmul(qpow(d, k), m))
        self.dirty()

    def move(self, bone, f, u, r):
        """Shift a bone (and everything below it) by a body-frame offset in cm."""
        cs = self.cs()
        p = PARENT[bone]
        d = self.body(f, u, r)
        pq = cs[p][0] if p else (0.0, 0.0, 0.0, 1.0)
        self.local[bone][1] = vadd(tuple(self.local[bone][1]), qrot(qinv(pq), d))
        self.dirty()

    def ik(self, a, b, c, target, end_rot=None):
        """Two-bone IK: bend a (hip / shoulder) and b (knee / elbow) so c (foot / hand) reaches target, keeping the
        knee in the plane it already bends in. end_rot: component rotation for c afterwards (keeps the foot flat)."""
        cs = self.cs()
        pa, pb, pc = cs[a][1], cs[b][1], cs[c][1]
        la, lb = vlen(vsub(pb, pa)), vlen(vsub(pc, pb))
        d = vsub(target, pa); dl = min(vlen(d), (la + lb) * 0.999); dl = max(dl, abs(la - lb) * 1.001 + 0.01)
        dn = vn(d)
        pole = vsub(pb, vadd(pa, vscale(dn, vdot(vsub(pb, pa), dn))))
        if vlen(pole) < 1e-3:
            pole = self.fwd
        pole = vn(pole)
        cosA = max(-1.0, min(1.0, (la * la + dl * dl - lb * lb) / (2 * la * dl)))
        knee = vadd(pa, vadd(vscale(dn, la * cosA), vscale(pole, la * math.sqrt(max(0.0, 1 - cosA * cosA)))))
        # hip: turn so a->b points at the new knee
        Q1 = between(vn(vsub(pb, pa)), vn(vsub(knee, pa)))
        self.local[a][0] = qnorm(qmul(qinv(cs[PARENT[a]][0]), qmul(Q1, cs[a][0])))
        self.dirty(); cs = self.cs()
        pb2, pc2 = cs[b][1], cs[c][1]
        Q2 = between(vn(vsub(pc2, pb2)), vn(vsub(vadd(pa, vscale(dn, dl)), pb2)))
        self.local[b][0] = qnorm(qmul(qinv(cs[PARENT[b]][0]), qmul(Q2, cs[b][0])))
        self.dirty()
        if end_rot is not None:
            cs = self.cs()
            self.local[c][0] = qnorm(qmul(qinv(cs[PARENT[c]][0]), end_rot))
            self.dirty()

    def plant(self, which=("hl", "hr", "fl", "fr"), w=1.0, offset=None):
        """Keep feet / hands where the source pose had them (w blends), optionally nudged by a body-frame offset."""
        for k in which:
            s = k[1]
            if k[0] == "h":
                a, b, c = "def-thigh_" + s, "def-shin_" + s, "def-foot_" + s
            else:
                a, b, c = "def-upper_arm_" + s, "def-forearm_" + s, "def-hand_" + s
            cs = self.cs()
            goal = vlerp(cs[c][1], self.base_cs[c][1], clamp01(w))
            if offset and k in offset:
                goal = vadd(goal, self.body(*offset[k]))
            rot = qslerp(cs[c][0], self.base_cs[c][0], clamp01(w))
            self.ik(a, b, c, goal, rot)

    def jaw(self, deg):
        """Open the mouth (positive = open)."""
        self.pitch("def-jaw", -deg)

def sidesign(s): return -1.0 if s == "l" else 1.0          # turning "toward" side s: yaw sign
def other(s): return "r" if s == "l" else "l"
def wing_fwd(p, s, deg, bone=None):
    """Sweep a wing forward (negative: back) about the up axis."""
    p.yaw(bone or "def-wing_shoulder_" + s, deg * (-sidesign(s)))
def wing_up(p, s, deg, bone=None):
    """Raise a wing (negative: lower) about the forward axis."""
    p.roll(bone or "def-wing_shoulder_" + s, deg * (-sidesign(s)))
def tail_wave(p, t, hz, amp, axis="yaw", delay=0.06, start=0, grow=0.6):
    """A travelling wave down the tail: each segment a little later and a little larger."""
    for i, b in enumerate(TAIL[start:]):
        a = amp * (1.0 + grow * i / len(TAIL))
        getattr(p, axis)(b, a / len(TAIL) * 2.2 * wave(t - delay * i, hz))

def mean_pose(anim):
    """Average local rotation over a clip (normalized sum, sign-aligned): the centre to exaggerate about."""
    n = num_keys(anim)
    acc = {}
    first = pose(anim, 0.0)
    for f in range(n):
        P = pose(anim, f / FPS, loop=False)
        for b, (q, v, s) in P.items():
            r = first[b][0]
            q2 = q if qdot(q, r) >= 0 else tuple(-c for c in q)
            a = acc.setdefault(b, [0.0, 0.0, 0.0, 0.0])
            for i in range(4): a[i] += q2[i]
    return {b: qnorm(tuple(a)) for b, a in acc.items()}

# ---------------------------------------------------------------- sign check
def calibrate():
    base = pose(load(PACK + "AS_Dragon_Idle_Breathe"), 0.0)
    def head_after(op, *args):
        p = Pose(base, 0, 0)
        before = p.cs()["def-head"][1]
        getattr(p, op)(*args)
        return p, vsub(p.cs()["def-head"][1], before)
    p, d = head_after("pitch", "def-chest", 20.0)
    if vdot(d, p.up) < 0: SIGN["pitch"] = -1.0
    p, d = head_after("yaw", "def-chest", 20.0)
    if vdot(d, p.right) < 0: SIGN["yaw"] = -1.0
    p = Pose(base, 0, 0)
    before = p.cs()["def-wing_f1_04_r"][1]
    p.roll("def-pelvis", 20.0)
    if vdot(vsub(p.cs()["def-wing_f1_04_r"][1], before), p.up) > 0: SIGN["roll"] = -1.0
    # jaw: opening must drop the tongue tip
    p = Pose(base, 0, 0)
    tb = p.cs()["def-tongue_04"][1]
    p.jaw(20.0)
    jaw_ok = vdot(vsub(p.cs()["def-tongue_04"][1], tb), p.up) < 0
    # re-check everything after flipping
    checks = {}
    p, d = head_after("pitch", "def-chest", 20.0); checks["pitch_up_lifts_head"] = vdot(d, p.up) > 0
    p, d = head_after("yaw", "def-chest", 20.0); checks["yaw_right_moves_head_right"] = vdot(d, p.right) > 0
    p = Pose(base, 0, 0); before = p.cs()["def-wing_f1_04_r"][1]; p.roll("def-pelvis", 20.0)
    checks["roll_right_drops_right_wing"] = vdot(vsub(p.cs()["def-wing_f1_04_r"][1], before), p.up) < 0
    checks["jaw_opens_down"] = jaw_ok
    p = Pose(base, 0, 0); before = p.cs()["def-wing_f1_04_l"][1]; wing_fwd(p, "l", 20)
    checks["wing_fwd_moves_left_tip_forward"] = vdot(vsub(p.cs()["def-wing_f1_04_l"][1], before), p.fwd) > 0
    p = Pose(base, 0, 0); before = p.cs()["def-wing_f1_04_r"][1]; wing_up(p, "r", 20)
    checks["wing_up_lifts_right_tip"] = vdot(vsub(p.cs()["def-wing_f1_04_r"][1], before), p.up) > 0
    report["_calibration"] = {"signs": dict(SIGN), "checks": checks}
    bad = [k for k, v in checks.items() if not v]
    if bad:
        raise RuntimeError("rotation sign check failed: " + ", ".join(bad))
    if not jaw_ok:
        raise RuntimeError("jaw opens the wrong way")

# ---------------------------------------------------------------- building a clip
def build(name, base, ops, length_s=None, loop=None, timemap=None, side=None, additive=False, src_loop=None):
    """base: source clip path. ops(p, t, u, ctx): poses frame p. timemap(t) -> source time."""
    out_name = "AS_SB_Dragon_" + name
    if ONLY and name not in ONLY:
        return
    src = load(base)
    L = length_s or length(src)
    nframes = int(round(L * FPS))
    sl = src_loop if src_loop is not None else (loop if loop is not None else False)
    dst = DST + out_name
    if eal.does_asset_exist(dst):
        eal.delete_asset(dst)
    if not eal.duplicate_asset(base, dst):
        raise RuntimeError("could not duplicate " + base)
    anim = unreal.load_asset(dst)
    ctrl = anim.controller
    ctx = {"name": name, "side": side, "L": L}
    keys = {b: ([], [], []) for b in ORDER}
    stats = []
    for f in range(nframes + 1):
        t = f / FPS
        u = t / L if L else 0.0
        ts = timemap(t) if timemap else t
        p = Pose(pose(src, ts, loop=sl), t, u, side)
        ops(p, t, u, ctx)
        for b in ORDER:
            q, v, s = p.local[b]
            if any(c != c for c in q) or any(c != c for c in v):
                raise RuntimeError("NaN in %s at frame %d" % (b, f))
            keys[b][0].append(unreal.Vector(*v))
            keys[b][1].append(unreal.Quat(*q))
            keys[b][2].append(unreal.Vector(*s))
        if f in (0, nframes // 4, nframes // 2, 3 * nframes // 4, nframes):
            cs = p.cs()
            d = vsub(cs["def-head"][1], p.base_cs["def-head"][1])
            stats.append({"t": round(t, 2), "head_moved": [round(vdot(d, p.fwd)), round(vdot(d, p.up)), round(vdot(d, p.right))],
                          "lowest_toe": round(min(cs["def-toe_l"][1][2], cs["def-toe_r"][1][2]) - min(p.base_cs["def-toe_l"][1][2], p.base_cs["def-toe_r"][1][2]))})
    ctrl.open_bracket("Build " + out_name, False)
    if nframes != num_keys(src) - 1:
        ctrl.set_number_of_frames(unreal.FrameNumber(nframes), False)
    for b in ORDER:
        ctrl.set_bone_track_keys(NAME[b], keys[b][0], keys[b][1], keys[b][2], False)
    ctrl.close_bracket(False)
    if timemap is not None or nframes != num_keys(src) - 1:
        lib.remove_all_animation_notify_tracks(anim)     # the pack's notifies were timed for the source clip
    if additive:
        lib.set_additive_animation_type(anim, unreal.AdditiveAnimationType.AAT_LOCAL_SPACE_BASE)
        lib.set_additive_base_pose_type(anim, unreal.AdditiveBasePoseType.ABPT_LOCAL_ANIM_FRAME)
        anim.set_editor_property("ref_frame_index", 0)
    eal.save_loaded_asset(anim, False)
    report[out_name] = {"asset": dst, "base": base.split("/")[-1], "length": round(length(anim), 3),
                        "keys": num_keys(anim), "check": stats}

def safe(name, fn):
    try:
        fn()
    except Exception as e:
        report["AS_SB_Dragon_" + name] = {"error": repr(e)}
        unreal.log_error("ACTION CLIP %s failed: %r" % (name, e))

# ================================================================ the clips
def P_(n): return PACK + n
def T_(n): return TUCK + n

def flight_clips():
    folded = pose(load(T_("AS_Dragon_Fly_WingsFolded")), 0.0)
    dive = load(T_("AS_Dragon_Fly_Dive_Tucked"))
    tucked = load(T_("AS_Dragon_Fly_Tucked"))
    hover_t = load(T_("AS_Dragon_Hover_Tucked"))
    for s in SIDES:
        S = s.upper()
        sg = sidesign(s)
        # High-speed turn: the body bends into the turn, the head leads, the tail counters, the inside wing half
        # folds while the outside wing keeps driving (loops with the bank clip).
        def hard(p, t, u, c, s=s, sg=sg):
            p.chain(SPINE, "yaw", 12 * sg)
            p.chain(NECK_HEAD, "yaw", 28 * sg, [1, 1, 1.2, 1.4, 1.2])
            p.chain(TAIL, "yaw", -22 * sg)
            p.take(folded, WING(s), 0.35)
            p.roll("def-chest", 6 * sg)
        safe("Fly_HardTurn_" + S, lambda: build("Fly_HardTurn_" + S, T_("AS_Dragon_Fly_Bank_%s_Tucked" % S), hard, loop=True, side=s))

        # Snap turn: a whip of the head and neck, the body following, the tail cracking round after; one shot.
        def snap(p, t, u, c, s=s, sg=sg):
            p.chain(NECK_HEAD, "yaw", 48 * sg * pulse(t, 0.0, 0.22, 0.85), [1, 1, 1.2, 1.4, 1.4])
            p.chain(SPINE, "yaw", 16 * sg * pulse(t, 0.05, 0.35, 0.9))
            p.chain(TAIL, "yaw", -36 * sg * pulse(t, 0.12, 0.42, 0.8) + 12 * sg * pulse(t, 0.55, 0.75, 1.0))
            p.take(folded, WING(s), 0.6 * pulse(t, 0.05, 0.25, 0.6))
            p.roll("def-chest", 10 * sg * pulse(t, 0.05, 0.3, 0.8))
        safe("Fly_SnapTurn_" + S, lambda: build("Fly_SnapTurn_" + S, T_("AS_Dragon_Fly_Bank_%s_Tucked" % S), snap, side=s, src_loop=True))

        # Evade: wings snap shut, a fast roll to the side and back, wings flick open again.
        def evade(p, t, u, c, s=s, sg=sg):
            p.take(pose(tucked, t), WINGS, ramp(t, 0.5, 0.85))
            p.roll("def-pelvis", 75 * sg * pulse(t, 0.0, 0.35, 0.8))
            p.chain(NECK_HEAD, "roll", -40 * sg * pulse(t, 0.05, 0.38, 0.85))
            p.chain(TAIL, "yaw", -18 * sg * pulse(t, 0.1, 0.4, 0.9))
        safe("Fly_Evade_" + S, lambda: build("Fly_Evade_" + S, T_("AS_Dragon_Fly_WingsFolded"), evade, length_s=0.9, side=s, src_loop=True))

    # Air brake: rears up, wings swept forward and cupped, legs forward, tail down as a brake.
    def brake(p, t, u, c):
        p.chain(SPINE, "pitch", 16)
        p.chain(NECK_HEAD, "pitch", -14)
        for s in SIDES:
            wing_fwd(p, s, 22); wing_up(p, s, 6)
            p.pitch("def-wing_fore_" + s, -10)
        p.chain(TAIL, "pitch", -14)
        for s in SIDES:
            p.aim("def-thigh_" + s, "def-shin_" + s, (0.55, -0.82, 0.12), 0.45)
            p.aim("def-upper_arm_" + s, "def-forearm_" + s, (0.45, -0.88, 0.1), 0.35)
    safe("Fly_AirBrake", lambda: build("Fly_AirBrake", T_("AS_Dragon_Hover_Tucked"), brake, loop=True))

    # Boost: harder, deeper wing beats, streamlined head and tail.
    fast = load(T_("AS_Dragon_Fly_Fast_Tucked")); fast_mean = mean_pose(fast)
    def boost(p, t, u, c):
        p.amplify(WINGS, fast_mean, 1.3)
        p.chain(NECK_HEAD, "pitch", -8, [1, 1, 1, 1, 0.5])
        p.amplify(TAIL, fast_mean, 0.6)
    safe("Fly_Boost", lambda: build("Fly_Boost", T_("AS_Dragon_Fly_Fast_Tucked"), boost, loop=True))

    # Fast-flight start: two big climbing beats, then head down and stretched out for speed.
    asc = load(T_("AS_Dragon_Fly_Ascend_Tucked")); asc_mean = mean_pose(asc)
    def faststart(p, t, u, c):
        p.amplify(WINGS, asc_mean, 1.25)
        p.chain(SPINE, "pitch", 10 * (1 - ramp(t, 0.6, 1.5)) - 6 * ramp(t, 0.6, 1.5))
        p.chain(NECK_HEAD, "pitch", -12 * ramp(t, 0.4, 1.4))
        p.take(pose(fast, t), WINGS, ramp(t, 1.1, 1.6))
    safe("Fly_Fast_Start", lambda: build("Fly_Fast_Start", T_("AS_Dragon_Fly_Ascend_Tucked"), faststart, length_s=1.733, src_loop=True))

    # Hover strafing: lean the way it drifts, head held level, tail countering.
    hov_mean = mean_pose(hover_t)
    def strafe(dirn):
        def f(p, t, u, c):
            if dirn == "F":
                p.chain(SPINE, "pitch", -12); p.chain(NECK_HEAD, "pitch", 10); p.chain(TAIL, "pitch", 10)
                for s in SIDES: wing_fwd(p, s, -6)
            elif dirn == "B":
                p.chain(SPINE, "pitch", 14); p.chain(NECK_HEAD, "pitch", -10); p.chain(TAIL, "pitch", -12)
                for s in SIDES:
                    wing_fwd(p, s, 10)
                    p.aim("def-thigh_" + s, "def-shin_" + s, (0.5, -0.85, 0.1), 0.3)
            else:
                sg = sidesign(dirn.lower())
                p.roll("def-pelvis", 14 * sg); p.chain(NECK_HEAD, "roll", -10 * sg)
                p.chain(TAIL, "yaw", -14 * sg)
                p.amplify(WING(dirn.lower()), hov_mean, 0.8)
                p.amplify(WING(other(dirn.lower())), hov_mean, 1.15)
        return f
    for d in "FBLR":
        safe("Hover_Strafe_" + d, lambda d=d: build("Hover_Strafe_" + d, T_("AS_Dragon_Hover_Tucked"), strafe(d), loop=True))

    # Hits in flight: the pack's ground hit reactions on the spine, neck and tail, over the flight wing beats,
    # with a jolt through the wings.
    for d, srcname in (("Front", "AS_Dragon_Hit_Front"), ("L", "AS_Dragon_Hit_Left"), ("R", "AS_Dragon_Hit_Right")):
        hit = load(P_(srcname))
        def flyhit(p, t, u, c, hit=hit):
            p.take(pose(hit, t, loop=False), SPINE + NECK_HEAD + ["def-jaw"] + TAIL, 0.85)
            p.take(folded, WINGS, 0.45 * pulse(t, 0.0, 0.12, 0.5))
        safe("Fly_Hit_" + d, lambda d=d, flyhit=flyhit: build("Fly_Hit_" + d, T_("AS_Dragon_Fly_Tucked"), flyhit, length_s=length(hit), src_loop=True))

    # Tumble: knocked out of the air, a full roll with wings shut and limbs flailing, then the wings open to recover.
    def tumble(p, t, u, c):
        r = 360.0 * smooth(t / 1.25)
        p.roll("def-pelvis", -r)
        p.pitch("def-pelvis", 22 * wave(t, 0.8) * (1 - ramp(t, 1.0, 1.4)))
        flail = 1 - ramp(t, 1.1, 1.5)
        p.chain(NECK_HEAD, "yaw", 25 * wave(t, 1.7) * flail)
        tail_wave(p, t, 1.9, 40 * flail)
        for s in SIDES:
            p.aim("def-thigh_" + s, "def-shin_" + s, (0.3 * wave(t, 2.1, 0.3 if s == "l" else 0.0), -0.9, 0.4), 0.5 * flail)
        p.take(pose(hover_t, t), WINGS, ramp(t, 1.2, 1.7))
    safe("Fly_Tumble", lambda: build("Fly_Tumble", T_("AS_Dragon_Glide_WingsFolded"), tumble, length_s=2.0))

def landing_clips():
    dive = pose(load(T_("AS_Dragon_Fly_Dive_Tucked")), 0.3)
    # The landing clip is played from its touchdown (about 0.97 s); these deepen what happens after.
    def hard(depth, swept):
        def f(p, t, u, c):
            k = pulse(t, 0.95, 1.12, 1.75)
            p.move("def-pelvis", 0, -depth * k, 0)
            p.chain(SPINE, "pitch", -6 * k)
            p.chain(NECK_HEAD, "pitch", -18 * pulse(t, 0.97, 1.2, 1.9))
            p.chain(TAIL, "pitch", -20 * pulse(t, 1.0, 1.2, 1.8))
            if swept:
                p.take(dive, WINGS, 0.75 * (1 - ramp(t, 0.97, 1.45)))
            for s in SIDES:
                wing_up(p, s, 12 * pulse(t, 1.0, 1.25, 1.9))
            if t >= 0.95:
                p.plant(("hl", "hr", "fl", "fr"), 1.0)
        return f
    safe("Land_Hard", lambda: build("Land_Hard", P_("AS_Dragon_Land"), hard(32, False)))
    safe("Land_Dive", lambda: build("Land_Dive", P_("AS_Dragon_Land"), hard(48, True)))

def combat_clips():
    tucked = pose(load(T_("AS_Dragon_Fly_Tucked")), 0.0)
    for s in SIDES:
        S = s.upper(); sg = sidesign(s)
        # Dodge: crouch, spring sideways (the code moves the body), legs tuck in the hop, land and recover.
        def dodge(p, t, u, c, sg=sg):
            crouch = 24 * pulse(t, 0.0, 0.14, 0.3) + 18 * pulse(t, 0.48, 0.58, 0.8)
            p.move("def-pelvis", 0, -crouch, 0)
            p.roll("def-pelvis", 14 * sg * pulse(t, 0.08, 0.3, 0.6))
            p.chain(NECK_HEAD, "roll", -10 * sg * pulse(t, 0.08, 0.3, 0.6))
            p.chain(TAIL, "yaw", -24 * sg * pulse(t, 0.12, 0.38, 0.75))
            air = env(t, 0.16, 0.24, 0.42, 0.5)
            p.take(tucked, LEGS, 0.35 * air)
            for s2 in SIDES: wing_up(p, s2, 10 * air)
            p.plant(("hl", "hr", "fl", "fr"), 1.0 - air)
        safe("Dodge_" + S, lambda S=S, dodge=dodge: build("Dodge_" + S, P_("AS_Dragon_Idle_Aggressive"), dodge, length_s=0.8, src_loop=True))

    # Wing shield: both wings wrapped forward round the chest and head, head tucked down behind them.
    def shield(p, t, u, c):
        p.move("def-pelvis", 0, -14, 0)
        p.chain(SPINE, "pitch", -5)
        p.chain(NECK_HEAD, "pitch", -22, [1, 1, 1.2, 1.2, 0.8])
        for s in SIDES:
            p.aim("def-wing_shoulder_" + s, "def-wing_upper_" + s, (0.30, 0.45, 0.84))
            p.aim("def-wing_upper_" + s, "def-wing_fore_" + s, (0.78, 0.05, 0.62))
            p.aim("def-wing_fore_" + s, "def-wing_hand_" + s, (0.62, -0.28, -0.73))
            p.aim("def-wing_hand_" + s, "def-wing_f2_01_" + s, (0.25, -0.95, -0.15))
            for f in range(1, 6):
                for g in range(1, 4):
                    p.aim("def-wing_f%d_%02d_%s" % (f, g, s), "def-wing_f%d_%02d_%s" % (f, g + 1, s), (0.1 + 0.05 * f, -0.97, -0.12), 0.8)
            wing_up(p, s, 2 * wave(t, 0.5))
        p.plant(("hl", "hr", "fl", "fr"), 1.0)
    safe("Wing_Shield", lambda: build("Wing_Shield", P_("AS_Dragon_Idle_Aggressive"), shield, loop=True))

    # Knockdown: the pack's death fall, faster, then lying winded (the code plays Get_Up after).
    death = load(P_("AS_Dragon_Death"))
    def knock(p, t, u, c):
        if t > 1.8:
            p.chain(SPINE, "pitch", 2.5 * wave(t - 1.8, 1.4))
            p.pitch("def-head", 3 * wave(t - 1.8, 1.4, 0.2))
    safe("Knockdown", lambda: build("Knockdown", P_("AS_Dragon_Death"), knock, length_s=2.6,
                                    timemap=lambda t: min(t * 1.15, 2.07) if t < 1.8 else 2.07))

    # Pounce and pin: the heavy bite's lunge with both front feet slamming down on the prey and holding it.
    bh = P_("AS_Dragon_Bite_Heavy")
    def pin_time(t):
        if t < 0.6: return t
        if t < 1.8: return 0.75
        return 0.75 + (t - 1.8) / 0.6 * (1.867 - 0.75)
    def pin(p, t, u, c):
        k = env(t, 0.35, 0.6, 1.8, 2.25)
        for s in SIDES:
            p.aim("def-upper_arm_" + s, "def-forearm_" + s, (0.72, -0.68, 0.12), k)
            p.aim("def-forearm_" + s, "def-hand_" + s, (0.45, -0.89, 0.0), k)
        p.move("def-chest", 0, -16 * k, 0)
        p.chain(NECK_HEAD, "pitch", -12 * k + 4 * k * wave(t, 2.2))
        p.chain(TAIL, "yaw", 10 * k * wave(t, 1.1))
        p.plant(("hl", "hr"), 1.0)
    safe("Pounce_Pin", lambda: build("Pounce_Pin", bh, pin, length_s=2.4, timemap=pin_time))

    # Releasing what the talons carry: hind legs swing open and fold up into the flight tuck.
    hover_t = load(T_("AS_Dragon_Hover_Tucked"))
    def drop(p, t, u, c):
        k = ramp(t, 0.3, 0.75)
        for s in SIDES:
            p.pitch("def-toe_" + s, 35 * pulse(t, 0.15, 0.35, 0.7))
        p.take(pose(hover_t, t), HIND_LEGS, k)
        p.chain(SPINE, "pitch", 6 * pulse(t, 0.25, 0.4, 0.9))
    safe("Hover_Carry_Drop", lambda: build("Hover_Carry_Drop", T_("AS_Dragon_Hover_Carry"), drop, length_s=1.2, src_loop=True))

    fly_t = load(T_("AS_Dragon_Fly_Tucked"))
    def throw(p, t, u, c):
        fwd = pulse(t, 0.05, 0.32, 0.45); back = pulse(t, 0.32, 0.48, 0.7)
        for s in SIDES:
            p.aim("def-thigh_" + s, "def-shin_" + s, (0.72, -0.68, 0.1), fwd)
            p.aim("def-thigh_" + s, "def-shin_" + s, (-0.55, -0.83, 0.05), back)
            p.pitch("def-toe_" + s, 40 * back)
        p.take(pose(fly_t, t), HIND_LEGS, ramp(t, 0.55, 0.95))
        p.chain(SPINE, "pitch", 10 * fwd - 6 * back)
        p.chain(NECK_HEAD, "pitch", -6 * fwd)
    safe("Fly_Carry_Throw", lambda: build("Fly_Carry_Throw", T_("AS_Dragon_Fly_Carry"), throw, src_loop=True))

WING_LIFT_UP = 55.0      # degrees the rider-side wing is raised at the shoulder while she climbs past it
WING_LIFT_BACK = 14.0    # and swept back, so the membrane is above and behind her path down the flank

def lift_wing(p, s, k):
    """Lift wing s up and back out of the rider's way (k: 0..1). Most of the lift is at the wing's upper arm: rolling
    the shoulder bone that far tears the body skin open where the wing joins the back."""
    wing_up(p, s, WING_LIFT_UP * 0.2 * k)
    wing_up(p, s, WING_LIFT_UP * 0.8 * k, bone="def-wing_upper_" + s)
    wing_fwd(p, s, -WING_LIFT_BACK * k, bone="def-wing_upper_" + s)

def rider_clips():
    for s in SIDES:
        S = s.upper(); sg = sidesign(s)
        # Dismount: the mount crouch, leaning down on the rider's side, head turned back to watch her climb off. The
        # wing on her side snaps up out of the way as she swings her leg over (she starts at once and is down by
        # 1.5 s) and folds back down once she is clear.
        def dis(p, t, u, c, sg=sg, s=s):
            k = env(u, 0.1, 0.35, 0.75, 1.0)
            p.roll("def-chest", 9 * sg * k)
            p.chain(NECK_HEAD, "yaw", 38 * sg * k, [0.6, 0.8, 1, 1.2, 1])
            p.chain(NECK_HEAD, "pitch", -8 * k)
            lift_wing(p, s, env(t, 0.0, 0.28, 1.7, 2.5))
        safe("DismountCrouch_" + S, lambda S=S, dis=dis: build("DismountCrouch_" + S, REVIEW + "AS_Dragon_MountCrouch", dis))
        # Mount: the same crouch with the wing on her side held up until she has climbed over onto the saddle.
        def mnt(p, t, u, c, s=s):
            lift_wing(p, s, env(t, 0.0, 0.35, 2.3, 2.8))
        safe("MountCrouch_" + S, lambda S=S, mnt=mnt: build("MountCrouch_" + S, REVIEW + "AS_Dragon_MountCrouch", mnt))

    # The rider leaps off mid-air: the dragon bobs up as the weight goes, and twists to watch her fall.
    def jumpoff(p, t, u, c):
        p.move("def-pelvis", 0, 28 * pulse(t, 0.05, 0.22, 0.6), 0)
        k = env(t, 0.15, 0.45, 1.15, 1.55)
        p.chain(NECK_HEAD, "yaw", -55 * k, [0.5, 0.8, 1, 1.3, 1.2])
        p.chain(NECK_HEAD, "pitch", -22 * k)
        # She leaps out back-left over the tail root and flips beside it (0.4-0.9 s): whip the whole tail out to the
        # right first, weighted to the root so it swings clear as one piece, and bring it back once she is below.
        # (The tail points backward, so a negative yaw - the neck's "look left" - swings its tip to the right.)
        tk = env(t, 0.0, 0.3, 1.15, 1.6)
        p.chain(TAIL, "yaw", -62 * tk, [2.2, 1.8, 1.5, 1.2, 1.0, 0.8, 0.7, 0.6, 0.5, 0.5])
    safe("RiderJumpOff_React", lambda: build("RiderJumpOff_React", T_("AS_Dragon_Hover_Tucked"), jumpoff, length_s=1.6, src_loop=True))

    # Resting with the rider asleep in the saddle: the pack's sleep, but head up and watchful, back kept level.
    def rest(p, t, u, c):
        p.chain(NECK_HEAD, "pitch", 20, [1.2, 1.1, 1, 0.9, 0.6])
        p.chain(NECK_HEAD, "yaw", 6 * wave(t, 0.25))
        tail_wave(p, t, 0.25, 6)
    safe("Rest_WithRider", lambda: build("Rest_WithRider", P_("AS_Dragon_Sleep"), rest, loop=True))

    # Nuzzle: the neck curls back toward the rider and the head rubs against her.
    def nuzzle(p, t, u, c):
        k = env(t, 0.4, 1.2, 3.0, 3.8)
        p.chain(NECK_HEAD, "yaw", -72 * k, [0.8, 1, 1.1, 1.2, 1])
        p.chain(NECK_HEAD, "pitch", 22 * k, [1.2, 1, 1, 0.8, 0.4])
        p.roll("def-head", 11 * k * wave(t, 1.9))
        p.pitch("def-head", 5 * k * wave(t, 1.9, 0.25))
        tail_wave(p, t, 1.0, 10 * k)
    safe("Nuzzle", lambda: build("Nuzzle", P_("AS_Dragon_Idle_Breathe"), nuzzle))

    # Bow: drops the chest between bent front legs and lowers its head to the ground.
    def bow(p, t, u, c):
        k = env(t, 0.3, 1.1, 2.7, 3.6)
        p.move("def-chest", 0, -48 * k, 0)
        p.chain(SPINE, "pitch", -8 * k)
        p.chain(NECK_HEAD, "pitch", -36 * k, [0.8, 1, 1.1, 1.2, 1])
        for s in SIDES: wing_up(p, s, -6 * k)
        p.plant(("hl", "hr", "fl", "fr"), 1.0)
    safe("Bow", lambda: build("Bow", P_("AS_Dragon_Idle_Breathe"), bow))

def ground_clips():
    # Strafing: the walk, played with the body turned toward the side it steps (the code turns the mesh), while
    # the neck turns back so the head keeps facing forward.
    for s in SIDES:
        S = s.upper(); sg = sidesign(s)
        def strafe(p, t, u, c, sg=sg):
            p.chain(NECK_HEAD, "yaw", -36 * sg, [0.6, 0.8, 1, 1.2, 1])
            p.chain(SPINE, "yaw", -8 * sg)
            p.chain(TAIL, "yaw", 10 * sg)
        safe("Strafe_" + S, lambda S=S, strafe=strafe: build("Strafe_" + S, P_("AS_Dragon_Walk"), strafe, loop=True))

    # Leap: the take-off's crouch and push, then (instead of flying) the landing's reach and touchdown.
    to = load(P_("AS_Dragon_TakeOff")); land = load(P_("AS_Dragon_Land"))
    def leap(p, t, u, c):
        w = ramp(t, 0.6, 0.95)
        p.take(pose(land, 0.5 + max(0.0, t - 0.6) * 1.1, loop=False), ORDER, w)
        for s in SIDES: wing_up(p, s, -10 * env(t, 0.7, 0.9, 1.3, 1.7))
    safe("Leap", lambda: build("Leap", P_("AS_Dragon_TakeOff"), leap, length_s=2.0))

    # Perched at an edge: nose down looking over, front feet forward at the lip, tail up for balance.
    def perch(p, t, u, c):
        p.pitch("def-pelvis", -14)
        p.chain(NECK_HEAD, "pitch", -18, [0.6, 0.8, 1, 1.2, 1.2])
        p.chain(NECK_HEAD, "yaw", 14 * wave(t, 0.5))
        p.chain(TAIL, "pitch", 12)
        p.plant(("hl", "hr"), 1.0)
        p.plant(("fl", "fr"), 1.0, {"fl": (28, 0, 0), "fr": (28, 0, 0)})
    safe("Perch", lambda: build("Perch", P_("AS_Dragon_Idle_Aggressive"), perch, loop=True))

    # Climbing up a ledge: rears up and reaches over the lip with the front legs, hauls up while the hind legs push,
    # settles at the top (the code lifts the body along with it).
    idle_a = pose(load(P_("AS_Dragon_Idle_Aggressive")), 0.0)
    def climb(p, t, u, c):
        rear = pulse(t, 0.0, 0.55, 1.25)
        p.pitch("def-pelvis", 34 * rear)
        reach = env(t, 0.15, 0.5, 0.6, 0.75); pull = env(t, 0.6, 0.8, 1.1, 1.35)
        for s in SIDES:
            p.aim("def-upper_arm_" + s, "def-forearm_" + s, (0.62, 0.76, 0.12), reach)
            p.aim("def-forearm_" + s, "def-hand_" + s, (0.82, 0.55, 0.0), reach)
            p.aim("def-upper_arm_" + s, "def-forearm_" + s, (-0.25, -0.95, 0.12), pull)
            p.aim("def-forearm_" + s, "def-hand_" + s, (-0.15, -0.98, 0.0), pull)
        p.chain(NECK_HEAD, "pitch", -20 * rear)
        p.take(idle_a, WINGS, 0.8)
        p.take(idle_a, ORDER, ramp(t, 1.25, 1.8))
    safe("Climb_Up", lambda: build("Climb_Up", P_("AS_Dragon_TakeOff"), climb, length_s=1.8, timemap=lambda t: 0.3 + t * 0.4))

    breathe = P_("AS_Dragon_Idle_Breathe")
    # Shaking off water like a dog: a fast roll travelling from the shoulders to the tail, wings fluttering.
    def shake(p, t, u, c):
        e = math.sin(math.pi * clamp01(t / 2.0)) ** 0.6
        p.roll("def-chest", 16 * e * wave(t, 4.2))
        p.roll("def-spine_01", 10 * e * wave(t - 0.05, 4.2))
        p.chain(NECK_HEAD, "roll", -22 * e * wave(t - 0.04, 4.2))
        tail_wave(p, t, 4.2, 30 * e, axis="roll", delay=0.03)
        for s in SIDES:
            wing_up(p, s, (10 + 10 * wave(t, 6.5, 0.0 if s == "l" else 0.5)) * e)
        p.plant(("hl", "hr", "fl", "fr"), 1.0)
    safe("Shake_Off", lambda: build("Shake_Off", breathe, shake, length_s=2.2, src_loop=True))

    # Scratching: the left hind foot comes up to scratch behind the jaw, the head leaning into it.
    def scratch(p, t, u, c):
        k = env(t, 0.3, 0.8, 2.3, 2.8)
        p.aim("def-thigh_l", "def-shin_l", (0.72, 0.28, 0.63), k)
        p.aim("def-shin_l", "def-foot_l", (0.35, 0.88, 0.32), k)
        p.aim("def-foot_l", "def-toe_l", (0.65, 0.2, -0.73), k)
        sc = env(t, 0.8, 0.9, 2.1, 2.3)
        p.turn("def-thigh_l", "right", 9 * sc * wave(t, 5.0))
        p.chain(NECK_HEAD, "yaw", -30 * k, [0.6, 0.8, 1, 1.2, 1.2])
        p.roll("def-head", -20 * k); p.pitch("def-head", -8 * k)
        p.roll("def-pelvis", 7 * k)
        p.plant(("hr", "fl", "fr"), 1.0)
    safe("Scratch", lambda: build("Scratch", breathe, scratch, length_s=3.0, src_loop=True))

    # Yawn: head up, jaws wide, a little shudder, then settles.
    def yawn(p, t, u, c):
        k = env(t, 0.4, 1.0, 1.7, 2.3)
        p.chain(NECK_HEAD, "pitch", 30 * k, [0.8, 0.9, 1, 1.1, 1.3])
        p.jaw(36 * env(t, 0.6, 1.1, 1.75, 2.1))
        p.roll("def-head", 4 * env(t, 1.6, 1.7, 1.95, 2.1) * wave(t, 9))
        p.chain(SPINE, "pitch", 5 * k)
        for s in SIDES: wing_up(p, s, 8 * k)
    safe("Yawn", lambda: build("Yawn", breathe, yawn, length_s=3.0, src_loop=True))

    sniff = P_("AS_Dragon_Idle_Sniff")
    # Eating off the ground: head down, three snapping bites, a toss of the head, swallow.
    def eat(p, t, u, c):
        k = env(t, 0.3, 0.9, 2.9, 3.6)
        p.chain(NECK_HEAD, "pitch", -48 * k, [0.8, 1, 1.1, 1.2, 1.2])
        bites = sum(pulse(t, a, a + 0.15, a + 0.4) for a in (1.0, 1.55, 2.1))
        p.jaw(26 * bites)
        p.pitch("def-head", 18 * pulse(t, 2.45, 2.65, 2.95))
        p.move("def-chest", 0, -10 * k, 0)
        p.plant(("hl", "hr", "fl", "fr"), 1.0)
    safe("Eat", lambda: build("Eat", sniff, eat, length_s=4.0, src_loop=True))

    # Drinking: head right down to the water, jaw slightly open, tongue lapping.
    def drink(p, t, u, c):
        k = env(t, 0.3, 1.0, 3.2, 3.9)
        p.chain(NECK_HEAD, "pitch", -56 * k, [0.8, 1, 1.1, 1.2, 1.3])
        p.jaw(9 * k)
        lap = env(t, 1.0, 1.2, 3.0, 3.2)
        p.chain(TONGUE, "pitch", (-18 - 14 * wave(t, 3.0)) * lap)
        p.pitch("def-head", 4 * lap * wave(t, 3.0, 0.25))
        p.move("def-chest", 0, -18 * k, 0)
        p.plant(("hl", "hr", "fl", "fr"), 1.0)
    safe("Drink", lambda: build("Drink", sniff, drink, length_s=4.2, src_loop=True))

    # Happy: tail wagging, a bouncing step, wings half spread and fluttering, head up and tilting.
    def happy(p, t, u, c):
        k = env(t, 0.0, 0.4, 2.5, 3.0)
        tail_wave(p, t, 2.5, 34 * k, delay=0.04)
        p.move("def-pelvis", 0, 6 * k * abs(wave(t, 1.25)), 0)
        for s in SIDES:
            wing_up(p, s, (14 + 6 * wave(t, 5.0)) * k)
        p.chain(NECK_HEAD, "pitch", 10 * k)
        p.roll("def-head", 9 * k * wave(t, 1.25))
        p.jaw(8 * k)
        p.plant(("hl", "hr", "fl", "fr"), 1.0)
    safe("Happy", lambda: build("Happy", breathe, happy, length_s=3.0, src_loop=True))

def swim_clips():
    folded = pose(load(T_("AS_Dragon_Fly_WingsFolded")), 0.0)
    fly = load(T_("AS_Dragon_Fly_Tucked")); fly_mean = mean_pose(fly)
    def trail(p, w=1.0):
        for s in SIDES:
            p.aim("def-thigh_" + s, "def-shin_" + s, (-0.92, -0.25, 0.12), w)
            p.aim("def-shin_" + s, "def-foot_" + s, (-0.96, 0.12, 0.0), w)
            p.aim("def-foot_" + s, "def-toe_" + s, (-0.98, 0.0, 0.0), w)
    # Underwater stroke: half-swept wings pulling like flippers, legs trailing, tail undulating.
    def stroke(p, t, u, c):
        p.take(folded, WINGS, 0.4)
        p.amplify(WINGS, fly_mean, 0.85)
        trail(p)
        tail_wave(p, t, 1.0, 16)
        p.chain(NECK_HEAD, "pitch", 8)
    safe("Swim_Stroke", lambda: build("Swim_Stroke", T_("AS_Dragon_Fly_Tucked"), stroke, loop=True))
    # Underwater glide: wings shut, the whole body sculling with its tail.
    def glide(p, t, u, c):
        trail(p)
        tail_wave(p, t, 2.0 / 3.0, 24, delay=0.09)
        p.chain(SPINE, "yaw", 4 * wave(t, 2.0 / 3.0, 0.25))
        p.chain(NECK_HEAD, "yaw", -3 * wave(t, 2.0 / 3.0, 0.3))
    safe("Swim_Glide", lambda: build("Swim_Glide", T_("AS_Dragon_Glide_WingsFolded"), glide, loop=True))
    # Paddling at the surface: the walk's legs paddling, wings folded on the back, head held up out of the water.
    walk = load(P_("AS_Dragon_Walk")); walk_mean = mean_pose(walk)
    def surface(p, t, u, c):
        p.take(folded, WINGS, 1.0)
        p.amplify(LEGS, walk_mean, 1.2)
        p.chain(NECK_HEAD, "pitch", 16, [1.2, 1.1, 1, 0.8, 0.4])
        tail_wave(p, t, 0.75, 12)
    safe("Swim_Surface", lambda: build("Swim_Surface", P_("AS_Dragon_Walk"), surface, loop=True))

def swim_and_perch_transitions():
    glide = T_("AS_Dragon_Glide_WingsFolded")
    swim = DST + "AS_SB_Dragon_Swim_Surface"
    walk = P_("AS_Dragon_Walk")
    idle = P_("AS_Dragon_Idle_Breathe")
    folded = pose(load(glide), 0.0)
    walking = load(walk)
    flight = load(T_("AS_Dragon_Fly_Tucked"))

    def resurface(p, t, u, c):
        lift = pulse(u, 0.0, 0.30, 0.92)
        pull = pulse(u, 0.16, 0.48, 0.89)
        p.take(pose(load(swim), t), ORDER, ramp(u, 0.05, 0.85))
        p.pitch("def-pelvis", 16 * lift)
        p.chain(NECK_HEAD, "pitch", 20 * lift)
        for side in SIDES:
            wing_fwd(p, side, -12 * pull)
            p.aim("def-upper_arm_" + side, "def-forearm_" + side, (0.48, -0.88, 0.1), pull)
            p.aim("def-forearm_" + side, "def-hand_" + side, (-0.78, -0.62, 0.1), pull)
        p.chain(TAIL, "pitch", -14 * pull)
    safe("Swim_Resurface", lambda: build("Swim_Resurface", glide, resurface, length_s=1.15))

    def wade(p, t, u, c):
        step = ramp(u, 0.19, 0.93)
        p.take(pose(walking, t), ORDER, step)
        p.chain(NECK_HEAD, "pitch", -13 * pulse(u, 0.0, 0.19, 0.60))
        for side, delay in (("l", 0.0), ("r", 0.12)):
            reach = pulse(u, delay, 0.29 + delay, 0.68 + delay)
            p.aim("def-upper_arm_" + side, "def-forearm_" + side, (0.57, -0.82, 0.1), reach)
            p.aim("def-forearm_" + side, "def-hand_" + side, (0.16, -0.98, 0.03), reach)
        p.pitch("def-pelvis", 12 * pulse(u, 0.15, 0.51, 0.93))
        p.plant(("fl", "fr"), 0.7 * env(u, 0.31, 0.47, 0.64, 0.88))
    safe("Swim_ToWade", lambda: build("Swim_ToWade", swim, wade, length_s=1.05))

    def push_off(p, t, u, c):
        spring = pulse(u, 0.09, 0.32, 0.73)
        p.take(pose(load(swim), t), ORDER, ramp(u, 0.21, 0.89))
        p.pitch("def-pelvis", -12 * spring)
        p.chain(NECK_HEAD, "pitch", 9 * spring)
        for side in SIDES:
            p.aim("def-thigh_" + side, "def-shin_" + side, (-0.64, -0.76, 0.12), spring)
            p.aim("def-shin_" + side, "def-foot_" + side, (-0.91, -0.42, 0.03), spring)
        p.chain(TAIL, "pitch", 17 * spring)
    safe("Wade_ToSwim", lambda: build("Wade_ToSwim", walk, push_off, length_s=0.95))

    def brake(p, t, u, c):
        flare = env(u, 0.0, 0.23, 0.66, 1.0)
        p.pitch("def-pelvis", 12 * flare)
        p.chain(NECK_HEAD, "pitch", -9 * flare)
        for side in SIDES:
            wing_fwd(p, side, 30 * flare)
            wing_up(p, side, -18 * flare)
            wing_fwd(p, side, 22 * flare, "def-wing_hand_" + side)
        p.chain(TAIL, "pitch", -21 * flare)
    safe("Swim_Brake", lambda: build("Swim_Brake", glide, brake, length_s=0.70))

    for side in SIDES:
        sign = sidesign(side)
        suffix = side.upper()

        def pivot(p, t, u, c, side=side, sign=sign):
            stroke = pulse(u, 0.0, 0.43, 1.0)
            lead = pulse(u, 0.0, 0.26, 0.83)
            p.chain(NECK_HEAD, "yaw", 34 * sign * lead)
            p.chain(SPINE, "yaw", 17 * sign * stroke)
            p.chain(TAIL, "yaw", -53 * sign * stroke)
            wing_fwd(p, other(side), 29 * stroke)
            wing_up(p, other(side), -21 * stroke)
            wing_fwd(p, side, -11 * stroke)
        safe("Swim_Pivot_" + suffix, lambda: build("Swim_Pivot_" + suffix, glide, pivot, length_s=0.92))

        def catch_fish(p, t, u, c, sign=sign):
            stalk = pulse(u, 0.0, 0.22, 0.43)
            snap = pulse(u, 0.23, 0.43, 0.59)
            swallow = pulse(u, 0.54, 0.73, 0.99)
            p.chain(NECK_HEAD, "yaw", sign * (-13 * stalk + 30 * snap))
            p.chain(NECK_HEAD, "pitch", -10 * stalk - 8 * snap + 23 * swallow)
            p.move("def-neck_01", -8 * stalk + 20 * snap, 0, 0)
            p.jaw(39 * pulse(u, 0.22, 0.36, 0.45) + 7 * swallow)
            p.chain(TAIL, "yaw", -18 * sign * snap)
            p.chain(SPINE, "pitch", 6 * swallow)
        safe("Swim_CatchFish_" + suffix,
             lambda: build("Swim_CatchFish_" + suffix, glide, catch_fish, length_s=1.42))

    def cliff_launch(p, t, u, c):
        release = ramp(u, 0.20, 0.55)
        spread = ramp(u, 0.60, 0.94)
        p.take(folded, WINGS + LEGS, release * (1.0 - spread))
        p.take(pose(flight, t - 0.68, loop=False), ORDER, spread)
        p.pitch("def-pelvis", -26 * pulse(u, 0.16, 0.56, 0.96))
        p.chain(NECK_HEAD, "pitch", -16 * pulse(u, 0.0, 0.43, 0.83))
        p.chain(TAIL, "pitch", 15 * pulse(u, 0.04, 0.50, 0.93))
        creep = pulse(u, 0.0, 0.24, 0.46)
        p.plant(("fl", "fr"), creep, {"fl": (36, 0, 0), "fr": (27, 0, 0)})
    safe("Cliff_Launch", lambda: build("Cliff_Launch", idle, cliff_launch, length_s=1.25))

    def check_rider(p, t, u, c):
        look = env(u, 0.0, 0.32, 0.57, 0.96)
        p.chain(NECK_HEAD, "yaw", -108 * look, [0.8, 1.0, 1.25, 1.3, 0.9])
        p.chain(NECK_HEAD, "pitch", 17 * look - 10 * pulse(u, 0.48, 0.67, 0.87))
        p.roll("def-head", -13 * look)
    safe("Check_Rider", lambda: build("Check_Rider", idle, check_rider, length_s=0.95))


def layer_clips():
    base = P_("AS_Dragon_Idle_Breathe")
    # Additive layers (local space, relative to frame 0): applied on top of whatever plays, by the anim instance.
    def breathe(p, t, u, c):
        b = 0.5 - 0.5 * math.cos(2 * math.pi * t / 4.0)
        p.chain(SPINE, "pitch", 3.0 * b, [0.4, 0.8, 1.2])
        p.pitch("def-neck_01", -1.2 * b)
        for s in SIDES:
            wing_up(p, s, 1.6 * b)
            p.roll("def-shoulder_" + s, 0.8 * b * -sidesign(s))
    safe("Add_Breathe", lambda: build("Add_Breathe", base, breathe, length_s=4.0, timemap=lambda t: 0.0, additive=True))

    def flinch(p, t, u, c):
        k = kick(t, 0.02, decay=7.0, hz=2.2)
        p.chain(SPINE, "pitch", -7 * k)
        p.chain(NECK_HEAD, "pitch", -9 * k, [0.6, 0.8, 1, 1.2, 1.4])
        p.yaw("def-head", 6 * k)
        p.jaw(10 * kick(t, 0.02, decay=9.0))
        for s in SIDES: wing_up(p, s, 9 * k)
        tail_wave(p, t, 3.0, 14 * k)
    safe("Add_Flinch", lambda: build("Add_Flinch", base, flinch, length_s=0.7, timemap=lambda t: 0.0, additive=True))

# ---------------------------------------------------------------- run
if not eal.does_directory_exist(DST):
    eal.make_directory(DST)
try:
    calibrate()
    for group in (flight_clips, landing_clips, combat_clips, rider_clips, ground_clips, swim_clips, swim_and_perch_transitions, layer_clips):
        try:
            group()
        except Exception as e:
            report["_group_" + group.__name__] = {"error": repr(e)}
            unreal.log_error("ACTION GROUP %s failed: %r" % (group.__name__, e))
except Exception as e:
    report["_fatal"] = repr(e)
    unreal.log_error("ACTION BUILD failed: %r" % (e,))

os.makedirs(os.path.dirname(LOG), exist_ok=True)
open(LOG, "w").write(json.dumps(report, indent=1))
built = len([k for k, v in report.items() if not k.startswith("_") and "error" not in v])
failed = len([k for k, v in report.items() if "error" in v or k == "_fatal"])
unreal.log("ACTIONS DONE built=%d failed=%d" % (built, failed))
if QUIT:
    unreal.SystemLibrary.quit_editor()
