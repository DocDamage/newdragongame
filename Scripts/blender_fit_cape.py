"""Fit a Capes Vol 02 OBJ cape onto Scarlett and save a working .blend for export.

blender -b scarlett.blend --python blender_fit_cape.py -- <cape.obj> <out.blend> [unsubdivide_iterations]

Steps: import -> orient (height on Z, collar up, drape behind her) -> reduce -> scale to her shoulders
-> place at the neck -> push out of the body -> skin to upper-body bones -> material slot "M_SB_Cape".
The source scarlett.blend is never saved; the result goes to <out.blend>.
"""
import bpy, bmesh, sys, math
from mathutils import Vector, Matrix

args = sys.argv[sys.argv.index("--") + 1:]
CAPE_OBJ, OUT_BLEND = args[0], args[1]
UNSUB = int(args[2]) if len(args) > 2 else 3
rig = bpy.data.objects["root"]
scene = bpy.context.scene


def report(*a):
    print("FIT", *a)


# --- import and orient --------------------------------------------------------------------------
before = set(bpy.data.objects)
bpy.ops.wm.obj_import(filepath=CAPE_OBJ)
cape = (set(bpy.data.objects) - before).pop()
cape.name = "Scarlett cape"
bpy.context.view_layer.objects.active = cape
for o in bpy.context.selected_objects:
    o.select_set(False)
cape.select_set(True)
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
me = cape.data


def coords():
    return [v.co.copy() for v in me.vertices]


def bbox(cs):
    return [min(c[i] for c in cs) for i in range(3)], [max(c[i] for c in cs) for i in range(3)]


lo, hi = bbox(coords())
dims = [hi[i] - lo[i] for i in range(3)]
height_axis = max(range(3), key=lambda i: dims[i])
if height_axis == 1:
    me.transform(Matrix.Rotation(math.radians(90), 4, 'X'))
elif height_axis == 0:
    me.transform(Matrix.Rotation(math.radians(-90), 4, 'Y'))
cs = coords(); lo, hi = bbox(cs)
h = hi[2] - lo[2]
top = [c for c in cs if c.z > hi[2] - 0.06 * h]
bot = [c for c in cs if c.z < lo[2] + 0.06 * h]
width = lambda pts: max(p.x for p in pts) - min(p.x for p in pts)
if width(top) > width(bot):          # collar must be the narrow end
    me.transform(Matrix.Rotation(math.radians(180), 4, 'X'))
    cs = coords(); lo, hi = bbox(cs); h = hi[2] - lo[2]
# Scarlett faces -Y, so the cape body must sit at +Y; the collar wraps forward of the drape
mid = [c for c in cs if lo[2] + 0.3 * h < c.z < lo[2] + 0.7 * h]
top = [c for c in cs if c.z > hi[2] - 0.08 * h]
if sum(c.y for c in top) / len(top) > sum(c.y for c in mid) / len(mid):
    me.transform(Matrix.Rotation(math.radians(180), 4, 'Z'))
report("oriented height", round(h, 3), "verts", len(me.vertices))

# --- reduce: the retopo is a regular quad grid, so un-subdivide keeps clean quads -----------------
bm = bmesh.new(); bm.from_mesh(me)
for _ in range(UNSUB):
    bmesh.ops.unsubdivide(bm, verts=bm.verts[:], iterations=2)
bm.to_mesh(me); bm.free()
report("reduced verts", len(me.vertices), "faces", len(me.polygons))

# --- landmarks on Scarlett (rest pose, world space) ----------------------------------------------
def bone_head(name):
    return rig.matrix_world @ rig.data.bones[name].head_local


ua_l, ua_r = bone_head("upperarm_l"), bone_head("upperarm_r")
neck = bone_head("neck_01")
spine5 = bone_head("spine_05")
shoulder_w = (ua_l - ua_r).length
report("shoulder width", round(shoulder_w, 3), "neck", tuple(round(x, 3) for x in neck))

# scale: collar band (top 10 cm of the cape) spans the shoulders plus a little drape
cs = coords(); lo, hi = bbox(cs); h = hi[2] - lo[2]
band = [c for c in cs if c.z > hi[2] - 0.10]
band_w = width(band)
s = (shoulder_w * 1.25) / band_w
me.transform(Matrix.Scale(s, 4))
cs = coords(); lo, hi = bbox(cs)
top_pts = [c for c in cs if c.z > hi[2] - 0.03]
top_c = sum(top_pts, Vector()) / len(top_pts)
# collar top sits at the base of the neck, slightly behind the neck bone
target = Vector((neck.x, neck.y + 0.02, neck.z + 0.02))
me.transform(Matrix.Translation(target - top_c))
report("scale", round(s, 3), "cape height now", round((hi[2] - lo[2]) * 1, 3))

# --- collision proxy: torso garment + censored torso + head/hair, pushed out a little -------------
deps = bpy.context.evaluated_depsgraph_get()
proxy_me = bpy.data.meshes.new("cape_fit_proxy")
pbm = bmesh.new()
for name in ("SK_F2_Torso_WarriorF02", "SK_F3_Torso_Censored", "F3_Head_Quinn", "Quinn_Hair",
             "SK_F2_Belt_WarriorF02_B", "SK_F2_Legs_WarriorF02"):
    o = bpy.data.objects.get(name)
    if not o:
        continue
    em = o.evaluated_get(deps).to_mesh()
    em.transform(o.matrix_world)
    pbm.from_mesh(em)
    o.evaluated_get(deps).to_mesh_clear()
pbm.to_mesh(proxy_me); pbm.free()
proxy = bpy.data.objects.new("Cape fit | body proxy", proxy_me)
scene.collection.objects.link(proxy)
proxy.hide_render = True


# --- hang it like a curtain: a cape falls from the shoulder blades and stays out past every bulge below
# them (buttocks), instead of being pressed onto the body. Per height band, shift the whole row back so its
# back-centre clears the body's back profile above that height; flare the hem a little in X.
pv = [v.co for v in proxy_me.vertices]
shoulder_z = spine5.z
cs = coords(); lo, hi = bbox(cs)
STEP = 0.02
def band_index(z): return int((shoulder_z - z) / STEP)
nb = band_index(lo[2]) + 2
prof = [-1e9] * nb                     # back-most body y per band (central 30 cm only)
for p in pv:
    if abs(p.x) < 0.15 and lo[2] - 0.05 < p.z <= shoulder_z:
        b = band_index(p.z)
        if 0 <= b < nb: prof[b] = max(prof[b], p.y)
env = []; run = -1e9
for b in range(nb):                    # envelope: max of the profile at or above this band
    run = max(run, prof[b]); env.append(run)
rows = {}
for v in me.vertices:
    if v.co.z < shoulder_z:
        rows.setdefault(band_index(v.co.z), []).append(v)
shift = [0.0] * nb
for b, vs in rows.items():
    centre = [v for v in vs if abs(v.co.x) < 0.06] or vs
    yc = max(v.co.y for v in centre)
    shift[b] = max(0.0, env[min(b, nb - 1)] + 0.025 - yc)
for _ in range(4):                     # smooth the shift so rows don't step
    shift = [shift[0]] + [(shift[i - 1] + 2 * shift[i] + shift[i + 1]) / 4 for i in range(1, nb - 1)] + [shift[-1]]
run = 0.0
for b in range(nb):                    # never let the curtain swing back in below a bulge
    run = max(run, shift[b]); shift[b] = run
total_h = shoulder_z - lo[2]
for v in me.vertices:
    if v.co.z < shoulder_z:
        b = min(band_index(v.co.z), nb - 1)
        t = (shoulder_z - v.co.z) / total_h            # 0 at shoulders, 1 at hem
        v.co.y += shift[b]
        v.co.x *= 1.0 + 0.22 * t                       # flare towards the hem
report("curtain shift max", round(max(shift), 3), "shoulder_z", round(shoulder_z, 3), "bands", nb, "env", [round(e, 3) for e in env[::5]], "shift", [round(s, 3) for s in shift[::5]])

for pas in range(2):
    sw = cape.modifiers.new("keep outside", 'SHRINKWRAP')
    sw.target = proxy; sw.wrap_method = 'NEAREST_SURFACEPOINT'
    sw.wrap_mode = 'OUTSIDE'; sw.offset = 0.012
    bpy.context.view_layer.objects.active = cape
    bpy.ops.object.modifier_apply(modifier=sw.name)
    sm = cape.modifiers.new("relax", 'SMOOTH'); sm.factor = 0.4; sm.iterations = 2
    bpy.ops.object.modifier_apply(modifier=sm.name)
sw = cape.modifiers.new("keep outside", 'SHRINKWRAP')
sw.target = proxy; sw.wrap_method = 'NEAREST_SURFACEPOINT'; sw.wrap_mode = 'OUTSIDE'; sw.offset = 0.012
bpy.ops.object.modifier_apply(modifier=sw.name)

# --- skin: upper-body weights from the torso garment, limited to bones a cape should follow ------
ALLOWED = {"spine_03", "spine_04", "spine_05", "neck_01", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r"}
src = bpy.data.objects["SK_F2_Torso_WarriorF02"]
for g in list(cape.vertex_groups):
    cape.vertex_groups.remove(g)
for b in rig.data.bones:
    if b.name in ALLOWED:
        cape.vertex_groups.new(name=b.name)
dt = cape.modifiers.new("weights", 'DATA_TRANSFER')
dt.object = src; dt.use_vert_data = True; dt.data_types_verts = {'VGROUP_WEIGHTS'}
dt.vert_mapping = 'POLYINTERP_NEAREST'; dt.layers_vgroup_select_src = 'ALL'; dt.layers_vgroup_select_dst = 'NAME'
bpy.ops.object.datalayers_transfer if False else None
bpy.ops.object.modifier_apply(modifier=dt.name)
# keep only allowed groups, then make sure every vertex has weight and is normalised
for g in list(cape.vertex_groups):
    if g.name not in ALLOWED:
        cape.vertex_groups.remove(g)
fallback = cape.vertex_groups.get("spine_04") or cape.vertex_groups.new(name="spine_04")
idx = {g.index: g for g in cape.vertex_groups}
unweighted = 0
for v in me.vertices:
    tot = sum(e.weight for e in v.groups if e.group in idx)
    if tot < 1e-4:
        fallback.add([v.index], 1.0, 'REPLACE'); unweighted += 1
    else:
        for e in v.groups:
            if e.group in idx:
                e.weight = e.weight / tot
arm = cape.modifiers.new("Armature", 'ARMATURE'); arm.object = rig
cape.parent = rig
cape.matrix_parent_inverse = rig.matrix_world.inverted()
report("weights: groups", [g.name for g in cape.vertex_groups], "fallback verts", unweighted)

# --- material slot --------------------------------------------------------------------------------
mat = bpy.data.materials.get("M_SB_Cape") or bpy.data.materials.new("M_SB_Cape")
me.materials.clear(); me.materials.append(mat)
for p in me.polygons:
    p.use_smooth = True

# --- quality numbers ------------------------------------------------------------------------------
from mathutils.bvhtree import BVHTree
bvh = BVHTree.FromObject(proxy, deps)
inside = 0
for v in me.vertices:
    loc, nrm, i, d = bvh.find_nearest(v.co)
    if loc is not None and (v.co - loc).dot(nrm) < 0:
        inside += 1
cs = coords(); lo, hi = bbox(cs)
report("final verts", len(me.vertices), "inside body", inside, "top z", round(hi[2], 3), "hem z", round(lo[2], 3),
       "width", round(hi[0] - lo[0], 3), "back y", round(hi[1], 3))
bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND, copy=True)
report("saved", OUT_BLEND)
