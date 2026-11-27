# Export a rig + its render-visible skinned meshes to FBX for Unreal.
# Runs in background Blender; never saves the .blend.
import bpy, sys, json
argv = sys.argv[sys.argv.index("--")+1:]
cfg = json.loads(argv[0])
rig = bpy.data.objects[cfg["rig"]]
if cfg.get("scene"): bpy.context.window.scene = bpy.data.scenes[cfg["scene"]]
scene = bpy.context.scene
vl = bpy.context.view_layer
rig.name = cfg["rig_rename"]            # becomes the root node / root bone name in Unreal
meshes = []
for o in scene.objects:
    if o.type != 'MESH' or o.hide_render or o.name in cfg.get("skip", []) or (cfg.get("skip_hidden") and o.hide_get()): continue
    if not o.visible_get(view_layer=vl) and o.hide_get(): o.hide_set(False)
    mods = [m for m in o.modifiers if m.type == 'ARMATURE']
    if not mods:
        if o.parent is None: continue
        # rigid child (e.g. buttons): skin it 100% to the bone its parent chain is weighted to most
        groups = [g.name for g in o.vertex_groups if g.name in rig.data.bones]
        if not groups:
            print("SKIP unrigged", o.name); continue
        m = o.modifiers.new("Export armature", 'ARMATURE'); m.object = rig
        print("ADDED armature modifier to", o.name, groups)
    else:
        for m in mods: m.object = rig
    meshes.append(o)
for o in list(scene.objects): o.select_set(False)
for o in meshes + [rig]:
    o.hide_set(False); o.hide_viewport = False; o.select_set(True)
vl.objects.active = rig
# keep only the actions requested (or all) — FBX writes one take per action
rig.animation_data_create()
if cfg.get("actions"):
    for a in list(bpy.data.actions):
        if a.name not in cfg["actions"]: a.use_fake_user = False
start_action = rig.animation_data.action
tris = sum(sum(len(p.vertices)-2 for p in o.evaluated_get(bpy.context.evaluated_depsgraph_get()).data.polygons) for o in meshes)
print("EXPORT", cfg["out"], "meshes", len(meshes), "tris(eval)", tris, "bones", len(rig.data.bones))
bpy.ops.export_scene.fbx(
    filepath=cfg["out"], use_selection=True, object_types={'ARMATURE','MESH'},
    global_scale=cfg.get("scale", 1.0), apply_unit_scale=True, apply_scale_options=cfg.get("scale_opt", 'FBX_SCALE_ALL'),
    axis_forward='-Z', axis_up='Y', bake_space_transform=False,
    use_mesh_modifiers=True, mesh_smooth_type='FACE', use_tspace=True, use_triangles=False,
    add_leaf_bones=False, primary_bone_axis='Y', secondary_bone_axis='X', use_armature_deform_only=False,
    armature_nodetype='NULL',
    bake_anim=cfg.get("anim", True), bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False, bake_anim_use_all_actions=True,
    bake_anim_force_startend_keying=True, bake_anim_step=1.0, bake_anim_simplify_factor=0.0,
    path_mode='COPY', embed_textures=True)
print("DONE")
