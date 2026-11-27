"""Make leg-tucked copies of the dragon's flapping clips.

Run in the editor:  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/make_tucked_flight_clips.py"

The pack's hover/fly clips hang the legs down. For every frame this rewrites only the leg bones (wings, body,
neck and tail keep the pack's animation):
  hind legs  - folded up under the belly like a bird's: thigh forward, shin back along the belly, foot curled under
  front legs - upper arm folds back along the belly, forearm folds up so the hand sits under the chest
Each bone is turned (shortest rotation) so the segment to its child points the target way, in component space,
then converted back to a local rotation, so the tuck rides along with the pelvis/chest as they bob.
Copies go to /Game/Scaleborn/Dragon/<clip>_Tucked; the pack's clips are not modified.

It also makes AS_Dragon_Hover_Reach for landing like a bird: the hover's braking wing beats with all four legs
stretched down to reach for the ground (the flight code rears the body up, which swings them forward).
"""
import unreal, math, json, os

SRC = "/Game/Dragon/Animations/"
DST = "/Game/Scaleborn/Dragon/"
CLIPS = ["AS_Dragon_Hover", "AS_Dragon_Fly", "AS_Dragon_Fly_Fast", "AS_Dragon_Fly_Ascend",
         "AS_Dragon_Hover_Fire_Start", "AS_Dragon_Hover_Fire_Loop", "AS_Dragon_Hover_Fire_End", "AS_Dragon_Fly_Fire_Breath"]
LOG = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/flap/tuck_build.json"

# chains: (bone, child it should point at, target direction as (forward, up, outward) weights)
HIND = [("DEF-thigh_{s}", "DEF-shin_{s}", (0.88, -0.38, 0.14)),      # knee forward, up under the belly
        ("DEF-shin_{s}", "DEF-foot_{s}", (-0.92, 0.32, 0.05)),      # shin folded back and up against the belly
        ("DEF-foot_{s}", "DEF-toe_{s}", (-0.94, -0.30, 0.00))]     # foot and toes pointing back, tucked under the hip
FRONT = [("DEF-upper_arm_{s}", "DEF-forearm_{s}", (-0.75, -0.65, 0.08)),     # elbow back along the belly
         ("DEF-forearm_{s}", "DEF-hand_{s}", (0.30, 0.95, -0.10))]         # forearm folded up, hand under the chest

# Landing: legs straight down from the hips and shoulders, a touch forward, feet and hands angled forward to grab.
REACH_HIND = [("DEF-thigh_{s}", "DEF-shin_{s}", (0.18, -0.97, 0.12)),
              ("DEF-shin_{s}", "DEF-foot_{s}", (0.05, -0.99, 0.05)),
              ("DEF-foot_{s}", "DEF-toe_{s}", (0.70, -0.70, 0.00))]
REACH_FRONT = [("DEF-upper_arm_{s}", "DEF-forearm_{s}", (0.15, -0.98, 0.10)),
               ("DEF-forearm_{s}", "DEF-hand_{s}", (0.30, -0.95, 0.00))]
REACH_CLIPS = [("AS_Dragon_Hover", "_Reach")]

eal = unreal.EditorAssetLibrary
report = {}

# --- tiny quaternion helpers (x, y, z, w), Hamilton product, UE convention q*v*q^-1
def qmul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz)
def qinv(q): return (-q[0], -q[1], -q[2], q[3])
def qrot(q, v):
    r = qmul(qmul(q, (v[0], v[1], v[2], 0.0)), qinv(q)); return (r[0], r[1], r[2])
def qnorm(q):
    l = math.sqrt(sum(c * c for c in q)); return tuple(c / l for c in q)
def vsub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def vadd(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def vscale(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def vdot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def vcross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def vn(a):
    l = math.sqrt(vdot(a, a)); return (a[0] / l, a[1] / l, a[2] / l)
def between(a, b):
    """Shortest rotation taking unit vector a onto unit vector b."""
    c = vcross(a, b); d = vdot(a, b)
    if d < -0.9999:
        axis = vn(vcross(a, (1, 0, 0)) if abs(a[0]) < 0.9 else vcross(a, (0, 1, 0)))
        return (axis[0], axis[1], axis[2], 0.0)
    return qnorm((c[0], c[1], c[2], 1.0 + d))
def tq(t):
    r = t.rotation; return (r.x, r.y, r.z, r.w)
def tv(t):
    p = t.translation; return (p.x, p.y, p.z)

def tucked(src_name, hind=HIND, front=FRONT, suffix="_Tucked"):
    src = SRC + src_name; dst = DST + src_name + suffix
    if eal.does_asset_exist(dst):
        eal.delete_asset(dst)
    if not eal.duplicate_asset(src, dst):
        raise RuntimeError("could not duplicate " + src)
    anim = unreal.load_asset(dst)
    nkeys = unreal.AnimationLibrary.get_num_keys(anim)
    lib = unreal.AnimationLibrary

    parents = {}
    def parent_of(b):
        if b not in parents:
            path = [str(x) for x in lib.find_bone_path_to_root(anim, b)]
            parents[b] = path[1] if len(path) > 1 else None
        return parents[b]

    # every bone on any chain path to root, for FK
    chains = {}
    for side in ("L", "R"):
        for bone, child, w in hind + front:
            chains[bone.format(s=side)] = (child.format(s=side), w, side)
    needed = set()
    for b in list(chains) + [c for c, _, _ in chains.values()] + ["DEF-pelvis", "DEF-neck_04", "DEF-chest"]:
        p = b
        while p:
            needed.add(p); p = parent_of(p)

    new_rot = {b: [] for b in chains}
    keep = {b: ([], []) for b in chains}          # original positions / scales
    stats = []
    for f in range(nkeys):
        local = {b: lib.get_bone_pose_for_frame(anim, b, f, False) for b in needed}
        cs = {}
        def fk(b):
            if b in cs: return cs[b]
            p = parent_of(b)
            q, v = tq(local[b]), tv(local[b])
            if p:
                pq, pv = fk(p)
                cs[b] = (qnorm(qmul(pq, q)), vadd(pv, qrot(pq, v)))
            else:
                cs[b] = (q, v)
            return cs[b]
        for b in needed: fk(b)
        pelvis = cs["DEF-pelvis"][1]
        fwd = vsub(cs["DEF-neck_04"][1], pelvis); fwd = vn((fwd[0], fwd[1], 0.0))
        up = (0.0, 0.0, 1.0)
        right = vn(vcross(up, fwd))      # UE is left-handed; only used for the small outward spread
        before = {s: vsub(cs[f"DEF-foot_{s}"][1], pelvis) for s in ("L", "R")}
        # process each chain from the hip/shoulder down, updating component space as we go
        for side in ("L", "R"):
            for chain in (hind, front):
                for bone_t, child_t, (wf, wu, wo) in chain:
                    bone, child = bone_t.format(s=side), child_t.format(s=side)
                    bq, bv = cs[bone]
                    cur = vn(vsub(cs[child][1], bv))
                    out_sign = 1.0 if vdot(vsub(bv, pelvis), right) >= 0 else -1.0
                    want = vn(vadd(vadd(vscale(fwd, wf), vscale(up, wu)), vscale(right, wo * out_sign)))
                    nq = qnorm(qmul(between(cur, want), bq))
                    # local = parent^-1 * new
                    pq = cs[parent_of(bone)][0]
                    lq = qnorm(qmul(qinv(pq), nq))
                    local[bone] = unreal.Transform(local[bone].translation, unreal.Quat(*lq).rotator(), local[bone].scale3d)
                    # refresh component space below this bone
                    for k in list(cs):
                        p = k; hit = False
                        while p:
                            if p == bone: hit = True; break
                            p = parent_of(p)
                        if hit: del cs[k]
                    for b in needed: fk(b)
        for b in chains:
            t = local[b]
            new_rot[b].append(t.rotation)
            keep[b][0].append(t.translation); keep[b][1].append(t.scale3d)
        if f in (0, nkeys // 2):
            after = {s: vsub(cs[f"DEF-foot_{s}"][1], pelvis) for s in ("L", "R")}
            hand = {s: vsub(cs[f"DEF-hand_{s}"][1], pelvis) for s in ("L", "R")}
            stats.append({"frame": f, "foot_before": before, "foot_after": after, "hand_after": hand,
                          "fwd": fwd})

    ctrl = anim.controller
    ctrl.open_bracket("Tuck legs", True)
    for b in chains:
        ctrl.set_bone_track_keys(b, keep[b][0], new_rot[b], keep[b][1], True)
    ctrl.close_bracket(True)
    eal.save_loaded_asset(anim, False)
    report[src_name + suffix] = {"asset": dst, "keys": nkeys, "check": stats}

for c in CLIPS:
    try:
        tucked(c)
    except Exception as e:
        report[c] = {"error": repr(e)}
for c, suffix in REACH_CLIPS:
    try:
        tucked(c, REACH_HIND, REACH_FRONT, suffix)
    except Exception as e:
        report[c + suffix] = {"error": repr(e)}
os.makedirs(os.path.dirname(LOG), exist_ok=True)
def r(o):
    if isinstance(o, dict): return {k: r(v) for k, v in o.items()}
    if isinstance(o, (list, tuple)): return [r(v) for v in o]
    if isinstance(o, float): return round(o, 1)
    return o
open(LOG, "w").write(json.dumps(r(report), indent=1))
unreal.log("TUCK DONE")
unreal.SystemLibrary.quit_editor()
