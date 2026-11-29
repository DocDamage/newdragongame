"""Prepare the Fab fish for Unreal on one shared skeleton (the Arapaima's), so every species can play its 25 clips.

Run:  blender --background --factory-startup --python blender_prepare_fab_fish.py -- <out_dir> [species ...]
Sources: F:/dev/FabFishDownloads (downloaded from the user's Fab library; see Saved notes).

- arapaima: the pack FBX (Unity package, Models/ArapaimaGigas.fbx) re-exported mesh + skeleton + all 25 actions,
  so every species goes through the same exporter and the bone axes match exactly.
- every other species: its mesh only (any rig it shipped with is dropped, pose applied), decimated if heavy,
  turned so the head points +Y and the back +Z like the Arapaima, scaled to the species' real length, centred.
  The Arapaima armature is copied and fitted to the fish: bone heads/tails are mapped from the Arapaima's
  bounding box to the fish's (length along Y, height along Z, width along X), then the mesh is skinned with
  distance-based weights (spine bones reach wide, fin bones only grab nearby vertices; max 4 influences).
- The armature object is named "Armature" so Unreal drops it and root.x is the root bone (root motion).
Writes <out_dir>/<species>.fbx and <out_dir>/<species>.json (sizes, triangle count, head detection).
"""
import bpy, bmesh, json, math, os, sys
from mathutils import Vector, Matrix

SRC = "F:/dev/FabFishDownloads"
ARAPAIMA = SRC + "/arapaima/unpacked/Assets/ArapaimaGigas/Models/ArapaimaGigas.fbx"
# file, real length in metres, extra yaw in degrees if the automatic head detection gets it wrong, target tris
SPECIES = {
    "goldfish": ("goldfish/x_gold-fish/source/gold fish LP.fbx", 0.20, 0, 0),
    "koi": ("koi/x_koi/source/Pez.fbx", 0.65, 0, 12000),
    "guppy": ("guppy/x_guppy/source/guppy_F/guppy_F.FBX", 0.055, 0, 0),
    "javabarb": ("javabarb/x_java_barb/source/Ikann.fbx", 0.25, 0, 0),
    "colorful": ("colorful/colorful_fish.fbx", 0.30, 0, 14000),
    "shark": ("shark/shark.glb", 2.0, 0, 0),
}
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = argv[0] if argv else "F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/SourceArt/Fish"
ONLY = set(argv[1:])
os.makedirs(OUT, exist_ok=True)


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = 24


def import_any(path):
    if path.lower().endswith((".glb", ".gltf")):
        bpy.ops.import_scene.gltf(filepath=path)
    else:
        bpy.ops.import_scene.fbx(filepath=path)


def export_fbx(path, with_anim):
    bpy.ops.export_scene.fbx(filepath=path, use_selection=False, object_types={"ARMATURE", "MESH"},
                             add_leaf_bones=False, bake_anim=with_anim, bake_anim_use_all_actions=with_anim,
                             bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True,
                             bake_anim_simplify_factor=0.0, mesh_smooth_type="FACE", use_armature_deform_only=False,
                             armature_nodetype="NULL", apply_scale_options="FBX_SCALE_ALL", axis_forward="-Z", axis_up="Y")


def bounds(objs):
    lo = Vector((1e9,) * 3); hi = Vector((-1e9,) * 3)
    for o in objs:
        for v in o.data.vertices:
            w = o.matrix_world @ v.co
            lo = Vector(map(min, lo, w)); hi = Vector(map(max, hi, w))
    return lo, hi


# ---------------------------------------------------------------- Arapaima: reference skeleton + animations
def load_arapaima():
    reset()
    import_any(ARAPAIMA)
    arm = [o for o in bpy.data.objects if o.type == "ARMATURE"][0]
    mesh = [o for o in bpy.data.objects if o.type == "MESH"][0]
    arm.name = "Armature"
    for a in bpy.data.actions:          # "root|root|Swim" -> "Swim"
        a.name = a.name.split("|")[-1]
    return arm, mesh


def bake_object_motion(arm):
    """The pack keeps its root motion (and the body's bob/turn) on the armature OBJECT, which Unreal discards on
    import. Bake that object motion into the root.x bone, frame by frame, for every action, then drop the object
    channels so the armature object itself stays at rest."""
    sc = bpy.context.scene
    pb = arm.pose.bones["root.x"]
    arm.animation_data_create()
    ad = arm.animation_data
    saved = ad.action
    ad.action = None
    sc.frame_set(1)
    m_rest = arm.matrix_world.copy()
    m_rest_inv = m_rest.inverted()
    baked = []
    for act in list(bpy.data.actions):
        ad.action = act
        if hasattr(ad, "action_slot") and getattr(act, "slots", None):
            ad.action_slot = act.slots[0]
        f0, f1 = int(act.frame_range[0]), int(act.frame_range[1])
        frames = []
        for f in range(f0, f1 + 1):
            sc.frame_set(f)
            frames.append((f, m_rest_inv @ arm.matrix_world, pb.matrix.copy()))
        # drop the object-level channels (anything not on a pose bone)
        for owner, fc in [(o, fc) for o, fc in action_fcurves(act) if not fc.data_path.startswith("pose.bones")]:
            owner.fcurves.remove(fc)
        for f, d, m_root in frames:
            pb.matrix = d @ m_root
            pb.keyframe_insert("location", frame=f)
            if pb.rotation_mode == "QUATERNION":
                pb.keyframe_insert("rotation_quaternion", frame=f)
            else:
                pb.keyframe_insert("rotation_euler", frame=f)
        baked.append(act.name)
    ad.action = saved
    arm.matrix_world = m_rest
    return baked


def export_arapaima():
    arm, mesh = load_arapaima()
    mesh.name = "SK_Arapaima"
    bake_object_motion(arm)
    export_fbx(os.path.join(OUT, "arapaima.fbx"), True)
    lo, hi = bounds([mesh])
    info = {"actions": sorted(a.name for a in bpy.data.actions), "bounds": [list(lo), list(hi)], "bones": len(arm.data.bones)}
    json.dump(info, open(os.path.join(OUT, "arapaima.json"), "w"), indent=1)


# ---------------------------------------------------------------- other species
def species_mesh(path, target_tris):
    """Import, keep only meshes (posed shape applied, rigs dropped), join into one, decimate if heavy."""
    reset()
    import_any(path)
    meshes = [o for o in bpy.data.objects if o.type == "MESH"]
    # glTF/Sketchfab helpers (icospheres, tiny planes) are not the fish: keep meshes with real vertex counts
    big = max(len(o.data.vertices) for o in meshes)
    meshes = [o for o in meshes if len(o.data.vertices) > big * 0.02]
    keep = []
    for o in meshes:
        bpy.ops.object.select_all(action="DESELECT")
        bpy.context.view_layer.objects.active = o
        o.select_set(True)
        for m in list(o.modifiers):
            if m.type == "ARMATURE":
                bpy.ops.object.modifier_apply(modifier=m.name)
        o.parent = None if o.parent is None else o.parent
        mw = o.matrix_world.copy()
        o.parent = None
        o.matrix_world = mw
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        o.vertex_groups.clear()
        keep.append(o)
    for o in list(bpy.data.objects):
        if o not in keep:
            bpy.data.objects.remove(o, do_unlink=True)
    bpy.ops.object.select_all(action="DESELECT")
    for o in keep:
        o.select_set(True)
    bpy.context.view_layer.objects.active = keep[0]
    if len(keep) > 1:
        bpy.ops.object.join()
    fish = bpy.context.view_layer.objects.active
    if fish.data.shape_keys:
        fish.shape_key_clear()
    tris = sum(len(p.vertices) - 2 for p in fish.data.polygons)
    if target_tris and tris > target_tris:
        d = fish.modifiers.new("dec", "DECIMATE")
        d.ratio = target_tris / tris
        bpy.ops.object.modifier_apply(modifier="dec")
    return fish, tris


def orient(fish, length, yaw_fix):
    """Long horizontal axis -> Y, head (the wider end seen from above) -> +Y, centred, real length."""
    me = fish.data
    pts = [fish.matrix_world @ v.co for v in me.vertices]
    cx = sum(p.x for p in pts) / len(pts); cy = sum(p.y for p in pts) / len(pts)
    # principal horizontal axis (2x2 covariance in XY)
    sxx = sum((p.x - cx) ** 2 for p in pts); syy = sum((p.y - cy) ** 2 for p in pts); sxy = sum((p.x - cx) * (p.y - cy) for p in pts)
    ang = 0.5 * math.atan2(2 * sxy, sxx - syy)                     # angle of the main axis from +X
    rot = Matrix.Rotation(math.pi / 2 - ang, 4, "Z")              # main axis -> +Y
    pts = [rot @ (p - Vector((cx, cy, 0))) for p in pts]
    ys = sorted(p.y for p in pts)
    y0, y1 = ys[int(len(ys) * 0.005)], ys[int(len(ys) * 0.995)]
    L = y1 - y0

    def width(lo, hi):
        sel = [p.x for p in pts if lo <= p.y <= hi]
        if len(sel) < 10:
            return 0.0
        sel.sort()
        return sel[int(len(sel) * 0.95)] - sel[int(len(sel) * 0.05)]
    # thickness (X width) of the first and last fifth: the head end is wide, the tail end is a thin fin
    w_pos = width(y1 - 0.25 * L, y1 - 0.05 * L)
    w_neg = width(y0 + 0.05 * L, y0 + 0.25 * L)
    flip = w_neg > w_pos
    total = rot
    if flip:
        total = Matrix.Rotation(math.pi, 4, "Z") @ total
    if yaw_fix:
        total = Matrix.Rotation(math.radians(yaw_fix), 4, "Z") @ total
    fish.matrix_world = total @ Matrix.Translation(Vector((-cx, -cy, 0))) @ fish.matrix_world
    bpy.ops.object.select_all(action="DESELECT"); fish.select_set(True); bpy.context.view_layer.objects.active = fish
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    lo, hi = bounds([fish])
    s = length / max(hi.y - lo.y, 1e-6)
    fish.matrix_world = Matrix.Scale(s, 4) @ Matrix.Translation(-(lo + hi) / 2) @ fish.matrix_world
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    return {"main_axis_deg": math.degrees(ang), "head_flip": flip, "width_head_end": w_pos, "width_other_end": w_neg, "scale": s}


def fit_armature(fish, ara_arm, ara_lo, ara_hi):
    """Copy the Arapaima armature and map its bones from the Arapaima's box to the fish's box."""
    lo, hi = bounds([fish])
    def map_pt(p):
        out = Vector()
        for i in range(3):
            t = (p[i] - ara_lo[i]) / max(ara_hi[i] - ara_lo[i], 1e-6)
            out[i] = lo[i] + t * (hi[i] - lo[i])
        return out
    arm = ara_arm.copy(); arm.data = ara_arm.data.copy(); arm.animation_data_clear()
    bpy.context.scene.collection.objects.link(arm)
    arm.name = "Armature"
    bpy.ops.object.select_all(action="DESELECT"); arm.select_set(True); bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    mw = arm.matrix_world; inv = mw.inverted()
    for eb in arm.data.edit_bones:
        h = map_pt(mw @ eb.head); t = map_pt(mw @ eb.tail)
        roll = eb.roll
        eb.head = inv @ h; eb.tail = inv @ t; eb.roll = roll
    bpy.ops.object.mode_set(mode="OBJECT")
    return arm


def skin(fish, arm):
    """Distance-to-bone weights: the spine/head chain reaches far, fin bones only near (max 4 per vertex)."""
    mw = arm.matrix_world
    lo, hi = bounds([fish])
    L = hi.y - lo.y
    segs = []
    for b in arm.data.bones:
        h = mw @ b.head_local; t = mw @ b.tail_local
        spine = b.name.startswith("c_tail_0") and b.name.endswith(".x") and "dupli" not in b.name or b.name.startswith("root") \
            or b.name.startswith("c_tail_00_dupli_003") or b.name.startswith("c_tail_00_dupli_004")
        segs.append((b.name, h, t, (0.10 if spine else 0.035) * L))
    for name, *_ in segs:
        fish.vertex_groups.new(name=name)
    groups = {g.name: g for g in fish.vertex_groups}
    for v in fish.data.vertices:
        p = fish.matrix_world @ v.co
        ws = []
        for name, h, t, sig in segs:
            ab = t - h; l2 = ab.length_squared
            u = 0.0 if l2 < 1e-12 else max(0.0, min(1.0, (p - h).dot(ab) / l2))
            d = (p - (h + ab * u)).length
            ws.append((math.exp(-(d / sig) ** 2), name))
        ws.sort(reverse=True)
        ws = ws[:4]
        tot = sum(w for w, _ in ws)
        if tot < 1e-9:      # far from everything: nearest bone takes it
            best = min(segs, key=lambda s: ((p - s[1]).length))
            groups[best[0]].add([v.index], 1.0, "REPLACE")
            continue
        for w, name in ws:
            if w / tot > 0.01:
                groups[name].add([v.index], w / tot, "REPLACE")
    mod = fish.modifiers.new("Armature", "ARMATURE"); mod.object = arm
    mw_fish = fish.matrix_world.copy()
    fish.parent = arm
    fish.matrix_parent_inverse = arm.matrix_world.inverted()   # keep the mesh where it is (armature has 0.01 scale)
    fish.matrix_world = mw_fish


def action_fcurves(act):
    """F-curves of an action, for both the layered/slotted actions (Blender 4.4+) and the legacy API."""
    out = []
    layers = getattr(act, "layers", None)
    if layers:
        for layer in layers:
            for strip in layer.strips:
                for cb in getattr(strip, "channelbags", []):
                    out += [(cb, f) for f in cb.fcurves]
    elif hasattr(act, "fcurves"):
        out = [(act, f) for f in act.fcurves]
    return out


def fit_actions(ratio):
    names = []
    for act in bpy.data.actions:
        act.name = act.name.split("|")[-1]
        dead = []
        for owner, fc in action_fcurves(act):
            path = fc.data_path
            if not path.endswith("location") or "pose.bones" not in path:
                continue
            if 'pose.bones["root.x"]' in path:
                for kp in fc.keyframe_points:
                    kp.co.y *= ratio; kp.handle_left.y *= ratio; kp.handle_right.y *= ratio
            else:
                dead.append((owner, fc))
        for owner, fc in dead:
            owner.fcurves.remove(fc)
        names.append(act.name)
    return sorted(names)


def do_species(name, spec):
    path, length, yaw_fix, tris_target = spec
    fish, tris0 = species_mesh(os.path.join(SRC, path), tris_target)
    info = orient(fish, length, yaw_fix)
    # bring the Arapaima in next to it (no reset) for its armature and proportions, then drop its mesh and clips
    before = set(bpy.data.objects)
    import_any(ARAPAIMA)
    new = [o for o in bpy.data.objects if o not in before]
    ara_arm = [o for o in new if o.type == "ARMATURE"][0]
    ara_mesh = [o for o in new if o.type == "MESH"][0]
    ara_lo, ara_hi = bounds([ara_mesh])
    bake_object_motion(ara_arm)
    arm = fit_armature(fish, ara_arm, ara_lo, ara_hi)
    for o in new:
        bpy.data.objects.remove(o, do_unlink=True)
    fish.name = "SK_" + name
    skin(fish, arm)
    # The species gets its own copy of every Arapaima clip, fitted to its body: bone rotations as they are, bone
    # translations dropped (they are the Arapaima's bone lengths), the root's travel scaled to this fish's length.
    ratio = length / ((ara_hi.y - ara_lo.y))
    info["clips"] = fit_actions(ratio)
    # the FBX exporter only bakes "all actions" for objects that have animation data: give the armature one
    arm.animation_data_create()
    first = bpy.data.actions.get("Swim") or bpy.data.actions[0]
    arm.animation_data.action = first
    if hasattr(arm.animation_data, "action_slot") and getattr(first, "slots", None):
        arm.animation_data.action_slot = first.slots[0]
    lo, hi = bounds([fish])
    info.update({"tris_source": tris0, "tris": sum(len(p.vertices) - 2 for p in fish.data.polygons),
                 "size_m": list(hi - lo), "materials": [m.name for m in fish.data.materials if m],
                 "clip_ratio": ratio})
    export_fbx(os.path.join(OUT, name + ".fbx"), True)
    json.dump(info, open(os.path.join(OUT, name + ".json"), "w"), indent=1)


def do_seahorse():
    """Static (no rig): seahorses barely use their body to swim. Upright (+Z), snout towards +Y, 15 cm tall."""
    fish, tris0 = species_mesh(os.path.join(SRC, "seahorse/x_seahorse/source/seahorse LP 4.fbx"), 0)
    lo, hi = bounds([fish])
    pts = [fish.matrix_world @ v.co for v in fish.data.vertices]
    cx = sum(p.x for p in pts) / len(pts); cy = sum(p.y for p in pts) / len(pts)
    top = [p for p in pts if p.z > hi.z - 0.25 * (hi.z - lo.z)]          # the head; its snout sticks out sideways
    tx = sum(p.x for p in top) / len(top); ty = sum(p.y for p in top) / len(top)
    far = max(top, key=lambda p: (p.x - tx) ** 2 + (p.y - ty) ** 2)        # snout tip: furthest from the head's centre
    ang = math.atan2(far.y - ty, far.x - tx)
    rot = Matrix.Rotation(math.pi / 2 - ang, 4, "Z")
    fish.matrix_world = rot @ Matrix.Translation(Vector((-cx, -cy, 0))) @ fish.matrix_world
    bpy.ops.object.select_all(action="DESELECT"); fish.select_set(True); bpy.context.view_layer.objects.active = fish
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    lo, hi = bounds([fish])
    s = 0.15 / (hi.z - lo.z)
    fish.matrix_world = Matrix.Scale(s, 4) @ Matrix.Translation(-(lo + hi) / 2) @ fish.matrix_world
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    fish.name = "SM_Seahorse"
    lo, hi = bounds([fish])
    export_fbx(os.path.join(OUT, "seahorse.fbx"), False)
    json.dump({"snout_deg": math.degrees(ang), "size_m": list(hi - lo), "tris": tris0}, open(os.path.join(OUT, "seahorse.json"), "w"), indent=1)


if not ONLY or "seahorse" in ONLY:
    do_seahorse()
if not ONLY or "arapaima" in ONLY:
    export_arapaima()
for n, s in SPECIES.items():
    if ONLY and n not in ONLY:
        continue
    try:
        do_species(n, s)
    except Exception:
        import traceback
        open(os.path.join(OUT, n + ".error.txt"), "w").write(traceback.format_exc())
print("FAB FISH PREPARED")
