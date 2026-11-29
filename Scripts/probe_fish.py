"""Load every asset under /Game/Fish and report what it is (meshes, skeletons, anims, materials)."""
import unreal, json, os, traceback
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
os.makedirs(OUT, exist_ok=True)
rep = {}
MEL = unreal.MaterialEditingLibrary

def bounds(a):
    b = a.get_bounds()
    return {"extent": [round(b.box_extent.x, 1), round(b.box_extent.y, 1), round(b.box_extent.z, 1)],
            "origin": [round(b.origin.x, 1), round(b.origin.y, 1), round(b.origin.z, 1)]}

def describe(a, e):
    if isinstance(a, unreal.SkeletalMesh):
        e.update(bounds(a))
        e["skeleton"] = a.skeleton.get_path_name() if a.skeleton else None
        e["materials"] = [m.material_interface.get_path_name() if m.material_interface else None for m in a.materials]
    elif isinstance(a, unreal.StaticMesh):
        e.update(bounds(a))
        e["verts"] = a.get_num_vertices(0) if hasattr(a, "get_num_vertices") else None
        e["lods"] = a.get_num_lods()
        e["materials"] = [m.material_interface.get_path_name() if m.material_interface else None for m in a.static_materials]
    elif isinstance(a, unreal.AnimSequence):
        e["skeleton"] = a.get_editor_property("skeleton").get_path_name()
        e["length"] = a.get_play_length()
    elif isinstance(a, unreal.Skeleton):
        e["bones"] = [str(b) for b in unreal.AnimationLibrary.get_animation_track_names(unreal.load_asset("/Game/Fish/Animation/Anim_FishSwim"))] if hasattr(unreal.AnimationLibrary, "get_animation_track_names") else None
    elif isinstance(a, unreal.MaterialInstance):
        e["parent"] = a.parent.get_path_name() if a.parent else None
        e["textures"] = [str(t.parameter_info.name) + "=" + (t.parameter_value.get_path_name() if t.parameter_value else "None") for t in a.texture_parameter_values]
        e["scalars"] = [str(t.parameter_info.name) + "=" + str(t.parameter_value) for t in a.scalar_parameter_values]
        e["vectors"] = [str(t.parameter_info.name) + "=" + str(t.parameter_value) for t in a.vector_parameter_values]
    elif isinstance(a, unreal.Material):
        e["blend"] = str(a.get_editor_property("blend_mode"))
        e["two_sided"] = a.get_editor_property("two_sided")
        e["textures_used"] = [t.get_path_name() for t in MEL.get_used_textures(a)]
        for prop in ("MP_WORLD_POSITION_OFFSET", "MP_OPACITY_MASK", "MP_OPACITY", "MP_BASE_COLOR", "MP_NORMAL"):
            n = MEL.get_material_property_input_node(a, getattr(unreal.MaterialProperty, prop))
            e[prop] = n.get_class().get_name() if n else None
        e["num_expr"] = MEL.get_num_material_expressions(a)
        e["usage_ism"] = a.get_editor_property("used_with_instanced_static_meshes")
    elif isinstance(a, unreal.Texture2D):
        e["size"] = [a.blueprint_get_size_x(), a.blueprint_get_size_y()]

try:
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    reg.scan_paths_synchronous(["/Game/Fish"], True)
    for ad in reg.get_assets_by_path("/Game/Fish", True):
        p = str(ad.package_name)
        a = unreal.load_asset(p)
        e = {"class": a.get_class().get_name() if a else None}
        rep[p] = e
        try:
            describe(a, e)
        except Exception:
            e["error"] = traceback.format_exc()[-300:]
        deps = reg.get_dependencies(ad.package_name, unreal.AssetRegistryDependencyOptions()) or []
        e["deps_outside"] = [str(d) for d in deps if not str(d).startswith(("/Game/Fish", "/Script", "/Engine"))]
finally:
    open(os.path.join(OUT, "probe.json"), "w").write(json.dumps(rep, indent=1, default=str))
    unreal.log("FISH PROBE DONE")
    unreal.SystemLibrary.quit_editor()
