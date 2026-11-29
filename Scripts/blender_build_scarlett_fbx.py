"""Merge the exported in-game Scarlett parts into one rigged FBX (one UE5-mannequin skeleton, cape bones under spine_05).
blender -b -P blender_build_scarlett_fbx.py -- <Saved/Export/Scarlett> [render]
Writes <root>/Scarlett_WarriorB.fbx (+ .blend, textures embedded) and turnaround renders in <root>/review."""
import bpy, json, os, sys, math
from mathutils import Vector, Quaternion, Matrix

ROOT = sys.argv[sys.argv.index("--") + 1]
RENDER = "render" in sys.argv
P = os.path.join(ROOT, "parts")
TX = os.path.join(ROOT, "textures")
parts = json.load(open(os.path.join(P, "parts.json")))
mats = json.load(open(os.path.join(P, "materials.json")))
tex = json.load(open(os.path.join(TX, "textures.json")))
xf = json.load(open(os.path.join(P, "cape_xf.json")))
bpy.ops.wm.read_factory_settings(use_empty=True)
rep = {}
ORDER = ["SK_F3_Head_Quinn", "SK_F3_Torso_Warrior_Elaine", "SK_F3_Legs_Elaine", "SK_F3_Hands_Fantasy_Scarlett", "SK_F3_Feet_Warrior_Elaine",
         "SK_F3_Accessory_WarriorF_Elaine_Belts", "SK_F3_Accessory_Fantasy_Shoulders01", "SK_F3_Hair_Quinn", "SK_ScarlettCapeWarriorB"]
imported = {}
for name in ORDER:
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=os.path.join(P, name + ".fbx"), use_anim=False, automatic_bone_orientation=False, ignore_leaf_bones=False)
    new = [o for o in bpy.data.objects if o not in before]
    imported[name] = {"arm": [o for o in new if o.type == "ARMATURE"], "mesh": [o for o in new if o.type == "MESH"],
                      "other": [o for o in new if o.type not in ("ARMATURE", "MESH")]}
rep["imported"] = {k: {kk: [o.name for o in vv] for kk, vv in v.items()} for k, v in imported.items()}
# bake the import transforms (FBX from UE comes in rotated/scaled) so everything is in metres, Z up
bpy.ops.object.select_all(action="SELECT")
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
master = imported["SK_F3_Head_Quinn"]["arm"][0]
master.name = "Scarlett_Skeleton"
master.data.name = "Scarlett_Skeleton"
rep["bone_head"] = list(master.matrix_world @ master.data.bones["head"].head_local)
rep["bone_clav"] = [list(master.matrix_world @ master.data.bones[b].head_local) for b in ("clavicle_l", "clavicle_r")]

# cape: put its armature + mesh at the in-game transform (driver component space, UE cm, Y mirrored),
# centred between the clavicles like the standing setup
cape = imported["SK_ScarlettCapeWarriorB"]
cl = [xf["bones"]["clavicle_l"], xf["bones"]["clavicle_r"]]
mid_x = (cl[0][0] + cl[1][0]) * 0.5
L = xf["cape"]["loc"]
L = [L[0] + (mid_x - xf["cape_anchor"][0]), L[1], L[2]]
qx, qy, qz, qw = xf["cape"]["quat"]
M = Matrix.Translation(Vector((L[0], -L[1], L[2])) * 0.01) @ Quaternion((qw, -qx, qy, -qz)).to_matrix().to_4x4()
for o in cape["arm"] + cape["other"] + cape["mesh"]:
    if o.parent is None:     # children (the FBX root empty parents the armature and mesh) follow their parent
        o.matrix_world = M @ o.matrix_world
bpy.context.view_layer.update()
bpy.ops.object.select_all(action="DESELECT")
for o in cape["arm"] + cape["mesh"] + cape["other"]:
    o.select_set(True)
bpy.context.view_layer.objects.active = cape["arm"][0]
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
carm = cape["arm"][0]
rep["cape_bones"] = [b.name for b in carm.data.bones]
rep["cape_anchor_blender"] = list(carm.matrix_world @ carm.data.bones["cape_anchor"].head_local) if "cape_anchor" in carm.data.bones else None
cape_roots = [b.name for b in carm.data.bones if b.parent is None]

# every mesh onto the master skeleton; the cape's bones join it under spine_05
for name, d in imported.items():
    for m in d["mesh"]:
        for mod in m.modifiers:
            if mod.type == "ARMATURE":
                mod.object = master
        mw = m.matrix_world.copy()
        m.parent = master
        m.matrix_world = mw
# rename cape bones that clash with mannequin names before joining
clash = [b.name for b in carm.data.bones if b.name in master.data.bones]
rep["cape_bone_clash"] = clash
cape_mesh = cape["mesh"][0]
for bn in clash:
    nn = "cape_" + bn
    carm.data.bones[bn].name = nn
    vg = cape_mesh.vertex_groups.get(bn)
    if vg:
        vg.name = nn
cape_roots = [b.name for b in carm.data.bones if b.parent is None]
bpy.ops.object.select_all(action="DESELECT")
carm.select_set(True)
master.select_set(True)
bpy.context.view_layer.objects.active = master
bpy.ops.object.join()
bpy.ops.object.mode_set(mode="EDIT")
eb = master.data.edit_bones
for r in cape_roots:
    if r in eb:
        eb[r].parent = eb["spine_05"]
bpy.ops.object.mode_set(mode="OBJECT")
rep["cape_roots"] = cape_roots
for name, d in imported.items():
    for a in d["arm"] + d["other"]:
        try:
            if a != master and a.name in bpy.data.objects:
                bpy.data.objects.remove(a, do_unlink=True)
        except ReferenceError:
            pass

# materials
img_cache = {}


def img(fn, non_color=False):
    if fn not in img_cache:
        im = bpy.data.images.load(os.path.join(TX, fn))
        im.colorspace_settings.name = "Non-Color" if non_color else "sRGB"
        img_cache[fn] = im
    return img_cache[fn]


slot_to_mat = {}
for mesh, ms in mats["meshes"].items():
    for m in ms:
        if m:
            slot_to_mat.setdefault(mesh, {})[m["slot"]] = m["material"]
rep["slots"] = {}
built = {}
for name, d in imported.items():
    for m in d["mesh"]:
        m.name = name.replace("SK_F3_", "").replace("SK_", "")
        rep["slots"][m.name] = [s.material.name if s.material else None for s in m.material_slots]
        for si, s in enumerate(m.material_slots):
            if not s.material:
                continue
            sn = s.material.name.split(".")[0]
            table = slot_to_mat.get(name, {})
            key = table.get(sn)
            if key is None:
                cand = [k for k in table if sn.startswith(k) or k.startswith(sn)]
                key = table[cand[0]] if cand else None
            if key is None and len(table) == 1:
                key = list(table.values())[0]
            if key is None or key not in tex:
                rep.setdefault("unmatched", []).append([name, sn])
                continue
            t = tex[key]
            if key not in built:
                nice = key.replace("MID_MI_", "M_").replace("MID_", "")
                while nice and (nice[-1].isdigit() or nice[-1] == "_"):
                    nice = nice[:-1]
                mat = bpy.data.materials.new(nice or key)
                mat.use_nodes = True
                nt = mat.node_tree
                bsdf = nt.nodes["Principled BSDF"]
                if t.get("BaseColor"):
                    n = nt.nodes.new("ShaderNodeTexImage")
                    n.image = img(t["BaseColor"])
                    nt.links.new(n.outputs["Color"], bsdf.inputs["Base Color"])
                    if t["alpha"] in ("CLIP", "BLEND"):
                        nt.links.new(n.outputs["Alpha"], bsdf.inputs["Alpha"])
                elif t.get("color"):
                    bsdf.inputs["Base Color"].default_value = list(t["color"]) + [1.0]
                if t.get("Normal"):
                    n = nt.nodes.new("ShaderNodeTexImage")
                    n.image = img(t["Normal"], True)
                    nm = nt.nodes.new("ShaderNodeNormalMap")
                    nt.links.new(n.outputs["Color"], nm.inputs["Color"])
                    nt.links.new(nm.outputs["Normal"], bsdf.inputs["Normal"])
                if t.get("ORM") and not t.get("udim"):
                    n = nt.nodes.new("ShaderNodeTexImage")
                    n.image = img(t["ORM"], True)
                    sp = nt.nodes.new("ShaderNodeSeparateColor")
                    nt.links.new(n.outputs["Color"], sp.inputs["Color"])
                    nt.links.new(sp.outputs[1], bsdf.inputs["Roughness"])
                    nt.links.new(sp.outputs[2], bsdf.inputs["Metallic"])
                else:
                    bsdf.inputs["Roughness"].default_value = 0.55
                if t["alpha"] == "HIDE":
                    bsdf.inputs["Alpha"].default_value = 0.0
                if t["alpha"] != "OPAQUE":
                    mat.surface_render_method = "BLENDED" if t["alpha"] in ("BLEND", "HIDE") else "DITHERED"
                built[key] = mat
            s.material = built[key]
            if t.get("udim"):
                # the 1001/1002 tiles were packed side by side: squeeze u on the faces using this material
                uv = m.data.uv_layers.active
                for poly in m.data.polygons:
                    if poly.material_index == si:
                        for li in poly.loop_indices:
                            u, v = uv.data[li].uv
                            uv.data[li].uv = (u * 0.5, v)

os.makedirs(os.path.join(ROOT, "review"), exist_ok=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, "Scarlett_WarriorB.blend"))
bpy.ops.object.select_all(action="SELECT")
bpy.ops.export_scene.fbx(filepath=os.path.join(ROOT, "Scarlett_WarriorB.fbx"), use_selection=True, object_types={"ARMATURE", "MESH"},
                         add_leaf_bones=False, primary_bone_axis="Y", secondary_bone_axis="X", armature_nodetype="NULL",
                         path_mode="COPY", embed_textures=True, bake_anim=False, mesh_smooth_type="FACE", use_tspace=True)
rep["meshes"] = {o.name: [len(o.data.vertices), len(o.data.polygons), [s.material.name if s.material else None for s in o.material_slots]]
                 for o in bpy.data.objects if o.type == "MESH"}
rep["bones"] = len(master.data.bones)
zs = [(o.matrix_world @ v.co).z for o in bpy.data.objects if o.type == "MESH" for v in list(o.data.vertices)[::50]]
rep["height_m"] = [min(zs), max(zs)]

if RENDER:
    sc = bpy.context.scene
    sc.render.engine = "BLENDER_EEVEE"
    sc.render.resolution_x = 720
    sc.render.resolution_y = 1080
    w = bpy.data.worlds.new("w")
    sc.world = w
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.5, 0.52, 0.55, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = 0.9
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 3.5
    sun.rotation_euler = (math.radians(50), 0, math.radians(30))
    sc.collection.objects.link(sun)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    cam.data.lens = 60
    sc.collection.objects.link(cam)
    sc.camera = cam
    views = [(a, 8, 3.6, 0.9) for a in range(0, 360, 45)] + [(0, 5, 0.9, 1.58), (180, 25, 1.6, 1.3), (60, -10, 1.0, 1.55)]
    for i, (yaw, pitch, dist, zt) in enumerate(views):
        # mannequin faces -Y in Blender (UE +Y mirrored): yaw 0 = in front of her
        y, p = math.radians(yaw - 90), math.radians(pitch)
        t = Vector((0, 0, zt))
        cam.location = t + Vector((math.cos(p) * math.cos(y), math.cos(p) * math.sin(y), math.sin(p))) * dist
        cam.rotation_euler = (t - cam.location).to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = os.path.join(ROOT, "review", f"view_{i:02d}.png")
        bpy.ops.render.render(write_still=True)
json.dump(rep, open(os.path.join(ROOT, "build_report.json"), "w"), indent=1, default=str)
