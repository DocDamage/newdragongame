"""Pond_Surface must not collide (fish floor traces and characters hit it otherwise). Fixes the placed actor + its mesh, saves."""
import unreal, json
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
out = {"actors": []}
for a in eas.get_all_level_actors():
    if a.get_actor_label() == "Pond_Surface":
        c = a.static_mesh_component
        c.set_collision_profile_name("NoCollision")
        c.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        a.modify()
        sm = c.static_mesh
        out["actors"].append([a.get_name(), str(c.get_collision_enabled()), c.get_collision_profile_name(), sm.get_path_name() if sm else None])
        if sm:
            bs = sm.get_editor_property("body_setup")
            if bs:
                bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
                agg = bs.get_editor_property("agg_geom"); agg.set_editor_property("convex_elems", []); agg.set_editor_property("box_elems", [])
                bs.set_editor_property("agg_geom", agg)
                default = bs.get_editor_property("default_instance")
                default.set_editor_property("collision_profile_name", "NoCollision"); bs.set_editor_property("default_instance", default)
            unreal.EditorAssetLibrary.save_loaded_asset(sm, False)
out["saved_level"] = les.save_current_level()
out["saved_dirty"] = unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
open(r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/koiprobe/fix_surface.json", "w").write(json.dumps(out, default=str))
unreal.SystemLibrary.quit_editor()
