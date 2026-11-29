"""Review renders of the Fab fish on the shared Arapaima skeleton: a turnaround and four clips per species.

Run with the full editor:  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/render_fab_fish_review.py"
Frames: Saved/Review/fabfish/<species>_<view>_NNN.png. Each fish is framed by its own size (5 cm guppy to 2.8 m
Arapaima). The clips are sampled pose by pose (set_position), so root-motion clips play in place here.
"""
import unreal, json, math, os, time

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fabfish"
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.endswith(".png"):
        os.remove(os.path.join(OUT, f))
ROOT = "/Game/Fish/Fab"
FISH = [("arapaima", "Arapaima/arapaima", "Arapaima"), ("shark", "Shark/shark", "Shark"), ("koi", "Koi/koi", "Koi"),
        ("colorful", "ColorfulFish/colorful", "ColorfulFish"), ("javabarb", "JavaBarb/javabarb", "JavaBarb"),
        ("goldfish", "Goldfish/goldfish", "Goldfish"), ("guppy", "Guppy/guppy", "Guppy")]
CLIPS = ["Swim", "Caught_Loop", "Jump", "Landed_Flop"]
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.new_level(f"/Game/Maps/Review/Review_fabfish_{int(time.time())}")
world = unreal.EditorLevelLibrary.get_editor_world()
unreal.SystemLibrary.execute_console_command(world, "r.TextureStreaming 0")


def spawn(cls, loc=(0, 0, 0), rot=(0, 0, 0)):
    return eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(*rot))


floor = spawn(unreal.StaticMeshActor, (0, 0, -400))
floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
floor.set_actor_scale3d(unreal.Vector(80, 80, 1))
sun = spawn(unreal.DirectionalLight, rot=(0, -40, -35))
sun.light_component.set_intensity(6.0)
sun.light_component.set_editor_property("atmosphere_sun_light", True)
spawn(unreal.SkyAtmosphere)
sky = spawn(unreal.SkyLight)
sky.light_component.set_editor_property("real_time_capture", True)
sky.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
pp = spawn(unreal.PostProcessVolume)
pp.set_editor_property("unbound", True)
s = pp.get_editor_property("settings")
for k, v in (("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL), ("auto_exposure_bias", 0.5),
             ("auto_exposure_apply_physical_camera_exposure", False)):
    s.set_editor_property("override_" + k, True); s.set_editor_property(k, v)
pp.set_editor_property("settings", s)
actor = spawn(unreal.SkeletalMeshActor)
comp = actor.skeletal_mesh_component
comp.set_update_animation_in_editor(True)
cap_actor = spawn(unreal.SceneCapture2D)
cap = cap_actor.capture_component2d
rt = unreal.RenderingLibrary.create_render_target2d(world, 960, 540, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
cap.set_editor_property("texture_target", rt)
cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
cap.set_editor_property("capture_every_frame", False)
cap.set_editor_property("fov_angle", 35.0)
clips = {}      # per species: its own fitted copy of the Arapaima clips
for name, path, nice in FISH:
    for c in CLIPS:
        clips[(name, c)] = unreal.load_asset(f"{ROOT}/{nice}/A_{nice}_{c}")

jobs = []
for name, path, nice in FISH:
    jobs.append(("mesh", name, path))
    for i in range(36):
        jobs.append(("shot", name, f"{name}_turn_{i:03d}", None, 0.0, 360.0 * i / 36, 15))
    for c in CLIPS:
        L = clips[(name, c)].get_play_length()
        for i in range(int(L * 15)):
            jobs.append(("shot", name, f"{name}_{c}_{i:03d}", c, i / 15.0, 55.0, 18))
st = {"i": 0, "warm": 90, "pending": None, "posed": False, "dist": 300, "center": unreal.Vector(0, 0, 0)}
log = {}


def aim(yaw, pitch):
    y, p = math.radians(yaw), math.radians(pitch)
    c, d = st["center"], st["dist"]
    loc = unreal.Vector(c.x + d * math.cos(p) * math.cos(y), c.y + d * math.cos(p) * math.sin(y), c.z + d * math.sin(p))
    rot = unreal.MathLibrary.find_look_at_rotation(loc, c)
    cap_actor.set_actor_location_and_rotation(loc, rot, False, False)
    sun.set_actor_rotation(unreal.Rotator(0, -40, rot.yaw + 35), False)


def tick(dt):
    if st["warm"] > 0:
        st["warm"] -= 1; cap.capture_scene(); return
    if st["pending"]:
        unreal.RenderingLibrary.export_render_target(world, rt, OUT, st["pending"]); st["pending"] = None
    if st["i"] >= len(jobs):
        open(os.path.join(OUT, "review_log.json"), "w").write(json.dumps(log, indent=1))
        unreal.unregister_slate_post_tick_callback(h); unreal.SystemLibrary.quit_editor(); return
    job = jobs[st["i"]]
    if job[0] == "mesh":
        mesh = unreal.load_asset(f"{ROOT}/{job[2]}")
        comp.set_skeletal_mesh_asset(mesh)
        b = mesh.get_bounds()
        st["center"] = unreal.Vector(b.origin.x, b.origin.y, b.origin.z)
        r = max(b.box_extent.x, b.box_extent.y, b.box_extent.z)
        st["dist"] = r / math.tan(math.radians(35 / 2)) * 1.25
        floor.set_actor_location(unreal.Vector(0, 0, b.origin.z - b.box_extent.z * 2.5), False, False)
        log[job[1]] = {"extent": [b.box_extent.x, b.box_extent.y, b.box_extent.z]}
        st["i"] += 1; st["warm"] = 20
        return
    _, name, out, clip, t, yaw, pitch = job
    if not st["posed"]:
        if clip:
            comp.play_animation(clips[(name, clip)], False); comp.set_position(t, False)
        else:
            comp.stop(); comp.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_SINGLE_NODE)
            comp.play_animation(clips[(name, "Swim")], False); comp.set_position(0.0, False)
        comp.set_play_rate(0.0)
        comp.tick_animation(0.0, False) if hasattr(comp, "tick_animation") else None
        comp.refresh_bone_transforms() if hasattr(comp, "refresh_bone_transforms") else None
        st["posed"] = True
        return
    st["posed"] = False; st["i"] += 1
    aim(yaw, pitch)
    cap.capture_scene()
    st["pending"] = out + ".png"


h = unreal.register_slate_post_tick_callback(tick)
