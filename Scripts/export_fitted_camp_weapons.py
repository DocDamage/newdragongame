"""Export the hand-centered weapon geometry from Scarlett's reviewed Blender files."""
from pathlib import Path
import json
import bpy
from mathutils import Matrix

project=Path(__file__).resolve().parents[1]
source=project/"Saved/Review/Fitted Equipment"
stage=project/"Saved/CampArmoryImport/Equipped"
stage.mkdir(parents=True,exist_ok=True)
checked=json.loads((source/"weapon validation.json").read_text())
assert not checked["errors"]
for name in checked["passed"]:
    ident=name.replace(" ","_")
    target=stage/(ident+".fbx")
    if target.exists(): continue
    bpy.ops.wm.open_mainfile(filepath=str(source/"Fitted Blender Files"/(name+".blend")))
    grip,=[o for o in bpy.context.scene.objects if o.parent_type=="BONE" and o.parent_bone=="hand_r"]
    pieces=[o for o in grip.children if o.type=="MESH"]
    assert pieces, name
    # The review mesh vertices are already expressed in metres in the right palm frame.
    bpy.ops.object.select_all(action="DESELECT")
    for part in pieces:
        part.parent=None
        part.matrix_world=Matrix.Identity(4)
        part.select_set(True)
    bpy.context.view_layer.objects.active=pieces[0]
    bpy.ops.export_scene.fbx(filepath=str(target),use_selection=True,object_types={"MESH"},bake_anim=False,
                             mesh_smooth_type="FACE",apply_scale_options="FBX_SCALE_UNITS")
    print("CAMP GRIP",name,flush=True)
