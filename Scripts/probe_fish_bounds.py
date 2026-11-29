import unreal, json
out = {}
for a in unreal.EditorAssetLibrary.list_assets("/Game/Fish/Fab", True, False):
    o = unreal.load_asset(a.split(".")[0])
    if isinstance(o, unreal.SkeletalMesh):
        b = o.get_bounds(); ib = o.get_imported_bounds()
        out[o.get_name()] = {"ext": [round(v, 1) for v in b.box_extent.to_tuple()], "imp": [round(v, 1) for v in ib.box_extent.to_tuple()],
                             "pos_ext": [round(v, 1) for v in o.get_editor_property("positive_bounds_extension").to_tuple()]}
open(r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/koiprobe/bounds.json", "w").write(json.dumps(out, indent=1))
unreal.SystemLibrary.quit_editor()
