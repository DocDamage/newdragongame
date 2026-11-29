"""Studio check of M_SB_FishSwim against the pack's own fish material.

Pack material on a static mesh (bottom) and the swim material on an instanced copy (top, inside an
AScalebornFishSchool's ISM) seen from the side, then the swim material from above while its custom-data phase
runs through one tail beat. Frames: Saved/Review/fish/mat/<view>_NN.png
Env SCALEBORN_FISHMAT (json, optional): {"species": "Salmon"}
"""
import unreal, json, math, os, time
cfg = json.loads(os.environ.get("SCALEBORN_FISHMAT", "{}"))
SP = cfg.get("species", "Salmon")
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish/mat"
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    os.remove(os.path.join(OUT, f))
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.new_level(f"/Game/Maps/Review/Review_fishmat_{int(time.time())}")
world = unreal.EditorLevelLibrary.get_editor_world()
for cmd in ("r.TextureStreaming 0",):
    unreal.SystemLibrary.execute_console_command(world, cmd)

def spawn(cls, loc=(0, 0, 0), rot=(0, 0, 0)):
    return eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(*rot))

floor = spawn(unreal.StaticMeshActor, (0, 0, -60))
floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
floor.set_actor_scale3d(unreal.Vector(30, 30, 1))
sun = spawn(unreal.DirectionalLight, rot=(0, -40, 215))   # light from the camera side (+X)
sun.light_component.set_intensity(6.0)
sun.light_component.set_editor_property("atmosphere_sun_light", True)
spawn(unreal.SkyAtmosphere)
sky = spawn(unreal.SkyLight)
sky.light_component.set_editor_property("real_time_capture", True)
sky.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
pp = spawn(unreal.PostProcessVolume)
pp.set_editor_property("unbound", True)
s = pp.get_editor_property("settings")
s.set_editor_property("override_auto_exposure_method", True)
s.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
s.set_editor_property("override_auto_exposure_bias", True)
s.set_editor_property("auto_exposure_bias", 0.5)
s.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
s.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
pp.set_editor_property("settings", s)

mesh = unreal.load_asset(f"/Game/Fish/Meshes/SM_{SP}")
orig = spawn(unreal.StaticMeshActor, (0, 0, 0))
orig.static_mesh_component.set_static_mesh(mesh)
school = spawn(unreal.ScalebornFishSchool, (0, 0, 0))
school.set_editor_property("fish_mesh", mesh)
school.set_editor_property("fish_material", unreal.load_asset(f"/Game/Scaleborn/Fish/MI_SB_Fish_{SP}"))
ism = school.fish_instances
ism.set_static_mesh(mesh)
ism.set_material(0, unreal.load_asset(f"/Game/Scaleborn/Fish/MI_SB_Fish_{SP}"))
ism.set_num_custom_data_floats(2) if hasattr(ism, "set_num_custom_data_floats") else None
ism.add_instance(unreal.Transform(unreal.Vector(0, 0, 30), unreal.Rotator(0, 0, 0), unreal.Vector(1, 1, 1)), True)

cap_actor = spawn(unreal.SceneCapture2D)
cap = cap_actor.capture_component2d
rt = unreal.RenderingLibrary.create_render_target2d(world, 960, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
cap.set_editor_property("texture_target", rt)
cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
cap.set_editor_property("capture_every_frame", False)
cap.set_editor_property("fov_angle", 40.0)

def aim(loc, target):
    cap_actor.set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, target), False, False)

jobs = []
for i in range(4):
    jobs.append(("side", i * math.pi / 2, unreal.Vector(120, -9, 15), unreal.Vector(0, -9, 15)))
for i in range(8):
    jobs.append(("top", i * math.pi / 4, unreal.Vector(0, -9, 230), unreal.Vector(0, -9.01, 30)))
jobs.append(("front", 0.0, unreal.Vector(110, 60, 40), unreal.Vector(0, -9, 15)))
st = {"warm": 90, "i": 0, "pending": None}

def tick(dt):
    if st["warm"] > 0:
        st["warm"] -= 1
        aim(jobs[0][2], jobs[0][3]); cap.capture_scene(); return
    if st["pending"]:
        unreal.RenderingLibrary.export_render_target(world, rt, OUT, st["pending"]); st["pending"] = None
    if st["i"] >= len(jobs):
        unreal.unregister_slate_post_tick_callback(h); unreal.log("FISHMAT DONE"); unreal.SystemLibrary.quit_editor(); return
    view, phase, loc, tgt = jobs[st["i"]]
    ism.set_custom_data_value(0, 0, phase, True)
    ism.set_custom_data_value(0, 1, 1.0, True)
    orig.set_actor_hidden_in_game(view == "top")
    orig.static_mesh_component.set_visibility(view != "top")
    aim(loc, tgt)
    if st.get("posed"):
        cap.capture_scene()
        st["pending"] = f"{view}_{st['i']:02d}.png"; st["i"] += 1; st["posed"] = False
    else:
        st["posed"] = True
h = unreal.register_slate_post_tick_callback(tick)
