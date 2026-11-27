"""Save every image used by a material in the open .blend to SourceArt/<name>/Textures as PNG,
and print which channel of each ORM-style texture feeds roughness/metallic. Never saves the .blend."""
import bpy, os, sys, json
out = sys.argv[sys.argv.index("--")+1]
os.makedirs(out, exist_ok=True)
written = {}
for m in bpy.data.materials:
    if not m.users or not m.use_nodes: continue
    for n in m.node_tree.nodes:
        if n.type == 'TEX_IMAGE' and n.image and n.image.name not in written and (n.image.packed_file or n.image.has_data):
            img = n.image
            base = os.path.splitext(img.name.replace('.png', '').replace('.jpg', '').replace('.TGA', ''))[0]
            base = img.name.split('.')[0]
            path = os.path.join(out, base + ".png")
            copy = img.copy(); copy.filepath_raw = path; copy.file_format = 'PNG'
            try:
                copy.save(); written[img.name] = path
            except Exception as e:
                print("FAILED", img.name, e)
    b = [n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED']
    if b:
        for k in ('Roughness', 'Metallic'):
            s = b[0].inputs[k]
            if s.links: print("CHAN", m.name, k, s.links[0].from_node.type, s.links[0].from_socket.name)
print("WROTE", json.dumps({k: os.path.basename(v) for k, v in written.items()}))
