"""Render an orbit contact sheet (8 angles x 3 heights) of the open scene's character for a quick fit check.
blender -b file.blend --python blender_orbit_sheet.py -- <out_dir> [focus_z] [radius]"""
import bpy, sys, math, os
from mathutils import Vector
a = sys.argv[sys.argv.index("--") + 1:]
out = a[0]; fz = float(a[1]) if len(a) > 1 else 1.0; rad = float(a[2]) if len(a) > 2 else 3.6
os.makedirs(out, exist_ok=True)
sc = bpy.context.scene
for o in sc.objects:
    if o.name in ("F3_Legs", "F3_Torso") or o.name.startswith("X3D") or o.name.startswith("Cape fit"):
        o.hide_render = True
m = bpy.data.materials.get("M_SB_Cape")
if m:
    m.use_nodes = True
    b = [n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'][0]
    b.inputs['Base Color'].default_value = (0.35, 0.03, 0.04, 1); b.inputs['Roughness'].default_value = 0.8
cam = sc.camera
sc.render.resolution_x = 480; sc.render.resolution_y = 640
sc.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items] else 'BLENDER_EEVEE'
target = Vector((0, 0, fz))
for hi, elev in enumerate((10, 40, -10)):
    for i in range(8):
        yaw = math.radians(-90 + 45 * i)       # start in front of her (she faces -Y)
        e = math.radians(elev)
        cam.location = target + Vector((rad * math.cos(e) * math.cos(yaw), rad * math.cos(e) * math.sin(yaw), rad * math.sin(e)))
        cam.rotation_euler = (target - cam.location).to_track_quat('-Z', 'Y').to_euler()
        sc.render.filepath = os.path.join(out, f"v{hi}_{i}.png")
        bpy.ops.render.render(write_still=True)
