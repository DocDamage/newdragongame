import json
import math
from pathlib import Path

BONES = json.loads(Path(__file__).with_name("live_bones.json").read_text())
INL_PATH = Path(__file__).resolve().parents[2] / "Source/Scaleborn/ScalebornGreatswordGripData.inl"


def q_mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (
        aw*bx + ax*bw + ay*bz - az*by,
        aw*by - ax*bz + ay*bw + az*bx,
        aw*bz + ax*by - ay*bx + az*bw,
        aw*bw - ax*bx - ay*by - az*bz,
    )


def q_conj(q):
    return (-q[0], -q[1], -q[2], q[3])


def q_rot(q, v):
    qv = (v[0], v[1], v[2], 0.0)
    r = q_mul(q_mul(q, qv), q_conj(q))
    return (r[0], r[1], r[2])


def q_norm(q):
    n = math.sqrt(sum(c*c for c in q))
    return tuple(c / n for c in q) if n > 1e-12 else (0.0, 0.0, 0.0, 1.0)


def q_axis_angle(axis, angle):
    n = math.sqrt(sum(c*c for c in axis))
    ax, ay, az = (c / n for c in axis)
    s = math.sin(angle * 0.5)
    return (ax * s, ay * s, az * s, math.cos(angle * 0.5))


def v_add(a, b):
    return (a[0]+b[0], a[1]+b[1], a[2]+b[2])


def v_sub(a, b):
    return (a[0]-b[0], a[1]-b[1], a[2]-b[2])


def ellipse_clearance(x, y, rx, ry):
    """Signed radial distance from point (x, y) to ellipse with semi-axes (rx, ry)."""
    r = math.hypot(x, y)
    if r < 1e-6:
        return -min(rx, ry)
    ux, uy = x / r, y / r
    r_ell = 1.0 / math.sqrt((ux / rx) ** 2 + (uy / ry) ** 2)
    return r - r_ell


BASE_RIGHT_CENTER = (-9.08, 4.52, -0.42)
BASE_RIGHT_HILT = q_norm((0.981687, -0.114786, 0.052440, -0.142705))

BASE_LEFT_CENTER = (9.28, -4.18, 0.20)
BASE_LEFT_HILT = q_norm((0.150583, 0.023092, -0.564567, 0.811207))

Q_FLIP_X = q_axis_angle((1.0, 0.0, 0.0), math.pi)


def solve_hand(side, rx, ry, upright=False):
    hilt_rot = BASE_RIGHT_HILT if side == 'r' else BASE_LEFT_HILT
    palm_c = BASE_RIGHT_CENTER if side == 'r' else BASE_LEFT_CENTER
    # Position palm snugly against the hilt based on its effective radius
    r_eff = 0.5 * (rx + ry)
    dr = r_eff - 1.15
    sx = -1.0 if side == 'r' else 1.0
    sy = 1.0 if side == 'r' else -1.0
    palm_c = (palm_c[0] - sx * dr * 0.45, palm_c[1] + sy * dr * 0.65, palm_c[2])

    def to_hilt(p):
        return q_rot(q_conj(hilt_rot), v_sub(p, palm_c))

    def eval_finger(fname, params):
        pos = (0.0, 0.0, 0.0)
        rot = (0.0, 0.0, 0.0, 1.0)
        if fname == "thumb":
            q1 = q_mul(q_axis_angle((1, 0, 0), params[0]), q_mul(q_axis_angle((0, 1, 0), params[1]), q_axis_angle((0, 0, 1), params[2])))
            q2 = q_axis_angle((0, 0, 1), params[3])
            q3 = q_axis_angle((0, 0, 1), params[4])
        else:
            q1 = q_mul(q_axis_angle((0, 1, 0), params[0]), q_axis_angle((0, 0, 1), params[1]))
            q2 = q_axis_angle((0, 0, 1), params[2])
            q3 = q_axis_angle((0, 0, 1), params[3])
        qs = [q1, q2, q3]
        pts = []
        for j in range(3):
            bname = f"{fname}_{j+1:02d}_{side}"
            lpos = tuple(BONES[bname]["local_pos"])
            pos = v_add(pos, q_rot(rot, lpos))
            rot = q_mul(rot, qs[j])
            pts.append(to_hilt(pos))
        tip_dir = (-1.5, 0.0, 0.0) if side == 'r' else (1.5, 0.0, 0.0)
        pts.append(to_hilt(v_add(pos, q_rot(rot, tip_dir))))
        return qs, pts

    finger_rad = 0.50
    thumb_rad = 0.56
    curl_sign = -1.0  # -Z curls fingers into the palm on both hand_r and hand_l

    z_targets = {
        "index": -2.0,
        "middle": -0.6,
        "ring": 0.7,
        "pinky": 2.0,
        "thumb": -2.4,
    }

    solved_quats = []
    solved_pts = {}

    for fname in ("thumb", "index", "middle", "ring", "pinky"):
        if fname == "thumb":
            # Initialize thumb wrapping across the front of the hilt (opposing fingers)
            p = [-1.1 if side == 'r' else -0.85, 0.35 if side == 'r' else 0.75, 0.95, -0.75, -0.55]
            def loss(par):
                _, pts = eval_finger(fname, par)
                e = 0.0
                for idx, w in ((1, 3.0), (2, 6.0), (3, 7.0)):
                    c = ellipse_clearance(pts[idx][0], pts[idx][1], rx, ry)
                    e += w * (c - thumb_rad) ** 2
                    if c < 0.35:
                        e += 90.0 * (0.35 - c) ** 2
                # Keep thumb near the upper/middle part of the hilt (opposing index/middle)
                e += 0.40 * (pts[2][2] - z_targets["thumb"]) ** 2
                e += 0.40 * (pts[3][2] - z_targets["thumb"]) ** 2
                # Thumb joint 2 & 3 should curl inward (-Z)
                if par[3] > -0.25 or par[3] < -1.5:
                    e += 20.0
                if par[4] > -0.15 or par[4] < -1.3:
                    e += 20.0
                # Soft regularization on thumb_01 to stay near natural pose
                e += 0.15 * ((par[0] - (-1.0))**2 + (par[1] - 0.5)**2 + (par[2] - 0.9)**2)
                return e
        else:
            p = [0.0, -0.35, -1.45, -1.05]
            zt = z_targets[fname]
            def loss(par):
                _, pts = eval_finger(fname, par)
                e = 0.0
                for idx, w in ((1, 3.5), (2, 6.0), (3, 6.0)):
                    c = ellipse_clearance(pts[idx][0], pts[idx][1], rx, ry)
                    e += w * (c - finger_rad) ** 2
                    if c < 0.30:
                        e += 90.0 * (0.30 - c) ** 2
                    e += 0.25 * (pts[idx][2] - zt) ** 2
                # Smooth natural curl: MCP (-0.15..-0.85), PIP (-0.8..-1.9), DIP (-0.5..-1.6)
                if par[1] > -0.15 or par[1] < -0.90:
                    e += 25.0
                if par[2] > -0.75 or par[2] < -1.95:
                    e += 25.0
                if par[3] > -0.45 or par[3] < -1.65:
                    e += 25.0
                if abs(par[0]) > 0.18:
                    e += 35.0 * (abs(par[0]) - 0.18) ** 2
                return e

        step = 0.25
        best_e = loss(p)
        for _ in range(8):
            for _ in range(10):
                for i in range(len(p)):
                    for d in (-step, step):
                        cand = list(p)
                        cand[i] += d
                        ce = loss(cand)
                        if ce < best_e:
                            best_e = ce
                            p = cand
            step *= 0.5

        qs, pts = eval_finger(fname, p)
        solved_quats.extend(qs)
        solved_pts[fname] = [round(ellipse_clearance(pt[0], pt[1], rx, ry), 2) for pt in pts[1:]]

    final_hilt = q_mul(hilt_rot, Q_FLIP_X) if upright else hilt_rot
    return palm_c, q_norm(final_hilt), solved_quats, solved_pts


# (name, RightCenter, LeftZ, rx_scaled, ry_scaled, upright)
SWORDS = [
    # Greatswords
    ("SM_AshenOath", (0.0, 0.0, 46.9), 57.8, 1.05, 1.05, False),
    ("SM_Blackthorn", (0.0, 0.0, 46.3), 57.5, 0.95, 0.90, False),
    ("SM_CursedGreatsword", (-1.8, 0.15, 46.9), 57.4, 0.85, 0.55, False),
    ("SM_VioletShadow", (0.85, 0.0, 47.4), 57.2, 1.05, 1.00, False),
    # Longswords (96 / size.Z)
    ("SM_Excalibur", (0.05, -0.14, 37.0), 37.0, 2.25, 1.68, False),
    ("SM_CosmicSword", (0.92, -0.06, 37.0), 37.0, 1.62, 1.50, False),
    ("SM_Rosethorn", (-0.58, 0.0, -34.5), -34.5, 1.48, 1.57, True),
    ("SM_SapphireKatana", (-0.80, 0.0, 40.0), 40.0, 2.30, 1.85, False),
    ("SM_ObsidianFang", (0.75, 0.02, 41.0), 41.0, 1.50, 1.44, False),
    ("SM_KageRyu", (-1.50, 3.30, 3.0), 3.0, 1.50, 1.40, False),
    ("SM_Sword_01", (-0.04, -0.03, 108.0), 108.0, 0.85, 1.05, False),
    # Shattered Oath (scale 1.0)
    ("SM_RestoredShatteredOath", (0.02, 0.12, 7.0), 7.0, 2.00, 1.85, True),
    ("SM_ShatteredOath", (0.04, -0.13, -32.5), -32.5, 2.00, 1.85, True),
    # Katana (scale 1.0)
    ("Katana_export_Katana_blade", (2.0, 0.0, 42.0), 42.0, 1.88, 1.38, False),
]


def fmt_palm(pc, hh, qs):
    lines = []
    lines.append(f"\t{{{{{pc[0]:.6f}, {pc[1]:.6f}, {pc[2]:.6f}}}, {{{hh[0]:.6f}, {hh[1]:.6f}, {hh[2]:.6f}, {hh[3]:.6f}}}, {{")
    for row in range(5):
        items = []
        for col in range(3):
            q = qs[row * 3 + col]
            items.append(f"{{{q[0]:.6f}, {q[1]:.6f}, {q[2]:.6f}, {q[3]:.6f}}}")
        lines.append("\t\t" + ", ".join(items) + ",")
    lines.append("\t}},")
    return "\n".join(lines)


out_lines = [
    "// Grip frames and local finger rotations fitted to the in-game hand and hilt meshes.",
    "// Finger order is thumb, index, middle, ring, pinky. Each has three joints.",
]

for name, rc, lz, rx, ry, upright in SWORDS:
    pc_r, hh_r, qs_r, clr_r = solve_hand('r', rx, ry, upright=upright)
    pc_l, hh_l, qs_l, clr_l = solve_hand('l', rx, ry, upright=upright)
    print(f"{name:28s} ({rx:.2f}x{ry:.2f}) R_clr={clr_r}")
    out_lines.append(f'{{TEXT("{name}"), {{{{{rc[0]:.6f}, {rc[1]:.6f}, {rc[2]:.6f}}}, {lz:.6f},')
    out_lines.append(fmt_palm(pc_r, hh_r, qs_r))
    out_lines.append(fmt_palm(pc_l, hh_l, qs_l))
    out_lines.append("}},")

INL_PATH.write_text("\n".join(out_lines) + "\n", encoding="utf-8")
print(f"Updated {INL_PATH}")
