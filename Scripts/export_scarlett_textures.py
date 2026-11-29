"""Collect the texture/colour parameters of in-game Scarlett's materials (after the blueprint's construction script),
export the textures as TGA. Writes Saved/Export/Scarlett/parts/materials.json."""
import unreal, json, os
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Export/Scarlett/parts"
TEX = os.path.join(OUT, "textures"); os.makedirs(TEX, exist_ok=True)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
mel = unreal.MaterialEditingLibrary
log = {"errors": [], "meshes": {}}
done = set()


def export_tex(t):
    p = os.path.join(TEX, t.get_name() + ".tga")
    if t.get_path_name() in done:
        return os.path.basename(p)
    done.add(t.get_path_name())
    task = unreal.AssetExportTask(); task.object = t; task.filename = p; task.automated = True; task.prompt = False; task.replace_identical = True
    task.exporter = unreal.TextureExporterTGA()
    ok = unreal.Exporter.run_asset_export_task(task)
    return os.path.basename(p) if ok else None


def base_chain(m):
    chain = []
    while isinstance(m, unreal.MaterialInstance):
        chain.append(m); m = m.get_editor_property("parent")
    return chain, m


try:
    cls = unreal.load_class(None, "/Game/XANDRA/Characters/F3/Fantasy/Warriors/BP_Scarlett_Warrior_B.BP_Scarlett_Warrior_B_C")
    a = eas.spawn_actor_from_class(cls, unreal.Vector(0, 0, -50000))
    comps = list(a.get_components_by_class(unreal.SkeletalMeshComponent))
    cape = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, -60000)).skeletal_mesh_component
    cape.set_skeletal_mesh_asset(unreal.load_asset("/Game/ScalebornPhysicsReview/SK_ScarlettCapeWarriorB"))
    comps.append(cape)
    for c in comps:
        sk = c.get_skinned_asset()
        if not sk or not c.is_visible():
            continue
        slots = [s.material_slot_name for s in sk.get_editor_property("materials")]
        mats = []
        for i, m in enumerate(c.get_materials()):
            if not m:
                mats.append(None); continue
            chain, base = base_chain(m)
            info = {"slot": str(slots[i]) if i < len(slots) else str(i), "material": m.get_name(), "base": base.get_name() if base else None,
                    "blend": str(base.get_editor_property("blend_mode")) if base else None, "tex": {}, "vec": {}, "scal": {}}
            names_t = set(mel.get_texture_parameter_names(base)) if base else set()
            names_v = set(mel.get_vector_parameter_names(base)) if base else set()
            names_s = set(mel.get_scalar_parameter_names(base)) if base else set()
            for n in names_t:
                t = m.get_texture_parameter_value(n) if hasattr(m, "get_texture_parameter_value") else None
                if t is None and chain:
                    t = mel.get_material_instance_texture_parameter_value(chain[0], n)
                if t:
                    info["tex"][str(n)] = [t.get_name(), export_tex(t)]
            for n in names_v:
                v = m.get_vector_parameter_value(n) if hasattr(m, "get_vector_parameter_value") else None
                if v is None and chain:
                    v = mel.get_material_instance_vector_parameter_value(chain[0], n)
                if v is not None:
                    info["vec"][str(n)] = [round(v.r, 4), round(v.g, 4), round(v.b, 4), round(v.a, 4)]
            for n in names_s:
                v = m.get_scalar_parameter_value(n) if hasattr(m, "get_scalar_parameter_value") else None
                if v is None and chain:
                    v = mel.get_material_instance_scalar_parameter_value(chain[0], n)
                if v is not None:
                    info["scal"][str(n)] = round(v, 4)
            mats.append(info)
        log["meshes"][sk.get_name()] = mats
except Exception:
    import traceback; log["errors"].append(traceback.format_exc())
open(os.path.join(OUT, "materials.json"), "w").write(json.dumps(log, indent=1, default=str))
unreal.SystemLibrary.quit_editor()
