"""Diagnose the shared-skeleton fish: render goldfish and guppy in their reference pose (no animation) and with
the Swim clip at t=0, and dump the bone positions the component reports in both."""
import unreal, json, math, os, time
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fabfish_ref"
os.makedirs(OUT, exist_ok=True)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.new_level(f"/Game/Maps/Review/Review_fishref_{int(time.time())}")
world = unreal.EditorLevelLibrary.get_editor_world()
sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 0), unreal.Rotator(0, -40, 30))
eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 0))
cap_actor = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, 0))
cap = cap_actor.capture_component2d
rt = unreal.RenderingLibrary.create_render_target2d(world, 640, 400, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
cap.set_editor_property("texture_target", rt); cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
cap.set_editor_property("capture_every_frame", False)
actor = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0))
comp = actor.skeletal_mesh_component
comp.set_update_animation_in_editor(True)
rep = {}
jobs = []
for name, path in (("goldfish", "/Game/Fish/Fab/Goldfish/goldfish"), ("guppy", "/Game/Fish/Fab/Guppy/guppy"), ("koi", "/Game/Fish/Fab/Koi/koi")):
    jobs += [(name, path, "ref"), (name, path, "swim")]
st = {"i": 0, "phase": 0, "warm": 60}
swim = unreal.load_asset("/Game/Fish/Fab/Arapaima/A_Arapaima_Swim")
def tick(dt):
    if st["warm"] > 0:
        st["warm"] -= 1; return
    if st["i"] >= len(jobs):
        open(os.path.join(OUT, "ref.json"), "w").write(json.dumps(rep, indent=1))
        unreal.unregister_slate_post_tick_callback(h); unreal.SystemLibrary.quit_editor(); return
    name, path, mode = jobs[st["i"]]
    if st["phase"] == 0:
        mesh = unreal.load_asset(path)
        comp.set_skeletal_mesh_asset(mesh)
        if mode == "ref":
            comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE); comp.stop()
        else:
            comp.play_animation(swim, False); comp.set_position(0.0, False); comp.set_play_rate(0.0)
        comp.tick_animation(0.0, False) if hasattr(comp, "tick_animation") else None
        comp.refresh_bone_transforms() if hasattr(comp, "refresh_bone_transforms") else None
        st["phase"] = 1; return
    if st["phase"] == 1:
        b = comp.skeletal_mesh.get_bounds() if hasattr(comp, "skeletal_mesh") and comp.skeletal_mesh else unreal.load_asset(path).get_bounds()
        r = max(b.box_extent.x, b.box_extent.y, b.box_extent.z)
        d = r * 4
        loc = unreal.Vector(d, 0, d * 0.3)
        cap_actor.set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, b.origin), False, False)
        cap.capture_scene()
        bones = {}
        for bn in ("root.x", "c_tail_00.x", "c_tail_03.x", "c_tail_07.x", "c_tail_00_dupli_003.x"):
            p = comp.get_socket_location(bn); bones[bn] = [round(p.x, 1), round(p.y, 1), round(p.z, 1)]
        rep[f"{name}_{mode}"] = {"bones": bones, "extent": [b.box_extent.x, b.box_extent.y, b.box_extent.z]}
        st["phase"] = 2; return
    unreal.RenderingLibrary.export_render_target(world, rt, OUT, f"{name}_{mode}.png")
    st["phase"] = 0; st["i"] += 1
h = unreal.register_slate_post_tick_callback(tick)
