"""Build the pond's water surface mesh from the natural basin outline (Saved/Review/fish/pond_basin.json, made from
probe_fish_water.py's depth grid by filling the island's hollows to their spill height).

  blender --background --factory-startup --python blender_pond_surface.py
Writes SourceArt/Fish/pond_surface.fbx: a flat, finely subdivided polygon (outline pushed 15 % outwards so the
terrain, which rises above the water line all round the basin, hides the edge), pivot at the basin centre, UVs in
metres for the water normals.
"""
import bpy, bmesh, json, math
B = json.load(open(r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish/pond_basin.json"))
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/SourceArt/Fish/pond_surface.fbx"
cx, cy = B["centre"]
bpy.ops.wm.read_factory_settings(use_empty=True)
me = bpy.data.meshes.new("SM_SB_PondSurface")
bm = bmesh.new()
# Unreal cm -> Blender m, and Unreal's Y is Blender's -Y (left-handed)
ring = []
for x, y in B["outline"]:
    px = (x - cx) * 1.15 / 100.0
    py = -(y - cy) * 1.15 / 100.0
    ring.append(bm.verts.new((px, py, 0.0)))
centre = bm.verts.new((0.0, 0.0, 0.0))
for i in range(len(ring)):
    bm.faces.new((centre, ring[i], ring[(i + 1) % len(ring)]))
bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=6, use_grid_fill=True)
bmesh.ops.triangulate(bm, faces=bm.faces[:])
for f in bm.faces:
    if f.normal.z < 0:
        f.normal_flip()
uv = bm.loops.layers.uv.new("UVMap")
for f in bm.faces:
    for l in f.loops:
        l[uv].uv = (l.vert.co.x / 4.0, l.vert.co.y / 4.0)     # one tile per 4 m
bm.to_mesh(me)
ob = bpy.data.objects.new("SM_SB_PondSurface", me)
bpy.context.scene.collection.objects.link(ob)
bpy.ops.export_scene.fbx(filepath=OUT, use_selection=False, object_types={"MESH"}, apply_scale_options="FBX_SCALE_ALL",
                         axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE")
print("POND SURFACE", len(me.vertices), "verts")
