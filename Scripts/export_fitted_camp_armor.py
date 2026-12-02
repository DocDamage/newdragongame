"""Export the reviewed, weighted Scarlett fittings as gameplay meshes. Run in Blender."""
import json
from pathlib import Path
import bpy

project = Path(__file__).resolve().parents[1]
source = project / "Saved/Review/Fitted Equipment"
stage = project / "Saved/CampArmorFittings"
stage.mkdir(exist_ok=True)
reference = json.loads((project/"Saved/ArmorFitting/reference.json").read_text())
validated = json.loads((source/"armor validation.json").read_text())
assert not validated["errors"]
hats = {"Winged Golden Helm","Skull Gladiator Helmet","Spartan Bronze Helmet","Wolf Demon Mask"}
for title in sorted(validated["passed"]):
    ident = title.replace(" ","_")
    target = stage / (ident+".fbx")
    if target.exists() and (stage/(ident+".json")).exists():
        continue
    bpy.ops.wm.open_mainfile(filepath=str(source/"Fitted Blender Files"/(title+".blend")))
    rig, = [o for o in bpy.context.scene.objects if o.type=="ARMATURE"]
    rig.animation_data_clear()
    rig.data.pose_position = "REST"
    rig.name = "root"
    pieces = []
    slots = {}
    for mesh in list(bpy.context.scene.objects):
        if mesh.type!="MESH" or mesh.hide_render or not any(m.type=="ARMATURE" and m.object==rig for m in mesh.modifiers):
            continue
        body = mesh.name.removeprefix("Scarlett ") if mesh.name.startswith("Scarlett ") else None
        if body and (title in hats or body not in ("torso","legs","feet","hands")):
            continue
        # Keep the visible underlayers from the fitted review and the vendor UVs on the fitted garment.
        mesh.hide_set(False)
        for i, slot in enumerate(mesh.material_slots):
            key = ("Base_"+body+"_"+str(i)) if body else "Vendor"
            slots[key] = reference[body]["slots"][min(i,len(reference[body]["slots"])-1)][1] if body else "Vendor"
            slot.material = bpy.data.materials.get("CampSlot_"+key) or bpy.data.materials.new("CampSlot_"+key)
        for mod in list(mesh.modifiers):
            if mod.type=="ARMATURE":
                mesh.modifiers.remove(mod)
        if not body and len(mesh.data.polygons)>45000:
            bpy.context.view_layer.objects.active=mesh
            mod=mesh.modifiers.new("Gameplay LOD", "DECIMATE")
            mod.ratio=max(.012,45000/len(mesh.data.polygons))
            bpy.ops.object.modifier_apply(modifier=mod.name)
        world=mesh.matrix_world.copy()
        mesh.parent=rig
        mesh.matrix_world=world
        mesh.modifiers.new("Scarlett weights","ARMATURE").object=rig
        pieces.append(mesh)
    assert pieces and slots, title
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    for mesh in pieces:
        mesh.select_set(True)
    bpy.context.view_layer.objects.active=rig
    bpy.ops.export_scene.fbx(filepath=str(target),use_selection=True,object_types={"MESH","ARMATURE"},
                             add_leaf_bones=False,bake_anim=False,mesh_smooth_type="FACE",apply_scale_options="FBX_SCALE_UNITS")
    (stage/(ident+".json")).write_text(json.dumps(slots))
    print("CAMP FIT",ident,flush=True)
