"""Export the in-game Scarlett (FAB Warrior B parts + crimson cape) as FBX parts to Saved/Export/Scarlett/parts.
Writes parts.json with each part's mesh, skeleton, relative transform and materials. Merged in Blender afterwards."""
import unreal, json, os
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Export/Scarlett/parts"
os.makedirs(OUT, exist_ok=True)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
log = {"parts": [], "errors": []}
try:
    cls = unreal.load_class(None, "/Game/XANDRA/Characters/F3/Fantasy/Warriors/BP_Scarlett_Warrior_B.BP_Scarlett_Warrior_B_C")
    a = eas.spawn_actor_from_class(cls, unreal.Vector(0, 0, -50000))
    meshes = {}
    for c in a.get_components_by_class(unreal.SkeletalMeshComponent):
        sk = c.get_skinned_asset() if hasattr(c, "get_skinned_asset") else c.skeletal_mesh
        if not sk or not c.is_visible():
            log["parts"].append({"comp": c.get_name(), "skipped": "hidden or empty"}); continue
        rel = c.get_relative_transform()
        meshes.setdefault(sk.get_path_name(), []).append(c.get_name())
        log["parts"].append({"comp": c.get_name(), "mesh": sk.get_path_name(), "skeleton": sk.skeleton.get_path_name() if sk.skeleton else None,
                             "parent": c.get_attach_parent().get_name() if c.get_attach_parent() else None,
                             "loc": rel.translation.to_tuple(), "rot": [rel.rotation.rotator().roll, rel.rotation.rotator().pitch, rel.rotation.rotator().yaw],
                             "mats": [m.get_path_name() if m else None for m in c.get_materials()]})
    cape = unreal.load_asset("/Game/ScalebornPhysicsReview/SK_ScarlettCapeWarriorB")
    meshes.setdefault(cape.get_path_name(), []).append("Cape")
    log["cape"] = {"mesh": cape.get_path_name(), "socket": "spine_05", "loc": [-52.17, 20.27, -0.14], "rot_rpy": [55.6, -88.9, -110.5]}
    for path in meshes:
        sk = unreal.load_asset(path)
        t = unreal.AssetExportTask()
        t.object = sk; t.filename = os.path.join(OUT, sk.get_name() + ".fbx"); t.automated = True; t.replace_identical = True; t.prompt = False
        t.exporter = unreal.SkeletalMeshExporterFBX()
        o = unreal.FbxExportOption(); o.set_editor_property("ascii", False); o.set_editor_property("export_morph_targets", True)
        o.set_editor_property("collision", False); o.set_editor_property("level_of_detail", False)
        t.options = o
        ok = unreal.Exporter.run_asset_export_task(t)
        log.setdefault("exported", []).append([sk.get_name(), ok])
    a.destroy_actor()
except Exception:
    import traceback; log["errors"].append(traceback.format_exc())
open(os.path.join(OUT, "parts.json"), "w").write(json.dumps(log, indent=1, default=str))
unreal.SystemLibrary.quit_editor()
