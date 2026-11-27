"""Render review frames of an imported skeletal mesh inside the Unreal editor.

Run with the full editor (needs a renderer):
  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/render_review.py"  (config in env SCALEBORN_REVIEW)
SCALEBORN_REVIEW (json) selects the mesh, the animations to play and the output folder.
Pass 1: a 360-degree orbit at three camera heights, in the rest/idle pose.
Pass 2: each animation from a fixed three-quarter camera.
Frames are written as PNGs, then the editor quits.
"""
import unreal, sys, json, math, os

cfg = json.loads(os.environ.get("SCALEBORN_REVIEW", "{}"))
MESH = cfg.get("mesh", "/Game/Characters/Scarlett/Scarlett")
ANIMS = cfg.get("anims", [])
OUT = cfg.get("out", r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/scarlett")
ORBIT_FRAMES = cfg.get("orbit_frames", 120)
ANIM_FPS = 30
W, H = cfg.get("w", 1280), cfg.get("h", 720)

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
import time
_lvl = f"/Game/Maps/Review/Review_{os.path.basename(OUT)}_{int(time.time())}"   # unique: re-creating a same-named level fails
les.new_level(_lvl)
if not unreal.EditorLevelLibrary.get_editor_world().get_name().startswith("Review_"):
    raise RuntimeError("could not create review level " + _lvl)
world = unreal.EditorLevelLibrary.get_editor_world()

def spawn(cls, loc=(0, 0, 0), rot=(0, 0, 0)):
    return eas.spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(*rot))

# full-resolution textures for review captures (streaming would otherwise show blurry low mips)
for cmd in ("r.TextureStreaming 0", "r.Streaming.FullyLoadUsedTextures 1"):
    unreal.SystemLibrary.execute_console_command(world, cmd)

# --- studio: floor, sun, sky, fog
floor = spawn(unreal.StaticMeshActor)
floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
floor.set_actor_scale3d(unreal.Vector(60, 60, 1))
floor.static_mesh_component.set_material(0, unreal.load_asset(cfg.get("floor_material", "/Engine/EngineMaterials/DefaultMaterial")))
sun = spawn(unreal.DirectionalLight, rot=(0, -40, -35))
sun.light_component.set_intensity(cfg.get("sun", 8.0))
sun.light_component.set_editor_property("atmosphere_sun_light", True)
spawn(unreal.SkyAtmosphere)
sky = spawn(unreal.SkyLight)
sky.light_component.set_editor_property("real_time_capture", True)
sky.light_component.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
spawn(unreal.ExponentialHeightFog)
pp = spawn(unreal.PostProcessVolume)
pp.set_editor_property("unbound", True)
s = pp.get_editor_property("settings")
s.set_editor_property("override_auto_exposure_method", True)
s.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL)
s.set_editor_property("override_auto_exposure_bias", True)
s.set_editor_property("auto_exposure_bias", cfg.get("exposure", 0.5))
s.set_editor_property("override_auto_exposure_apply_physical_camera_exposure", True)
s.set_editor_property("auto_exposure_apply_physical_camera_exposure", False)
pp.set_editor_property("settings", s)

# --- character
mesh = unreal.load_asset(MESH)
actor = spawn(unreal.SkeletalMeshActor)
comp = actor.skeletal_mesh_component
REALTIME = cfg.get("realtime", False)   # play animations continuously (needed for cloth) instead of sampling poses
if REALTIME:
    # Assigning the mesh creates cloth simulation actors only when this flag is already set.
    comp.set_update_cloth_in_editor(True)
comp.set_skeletal_mesh_asset(mesh) if hasattr(comp, "set_skeletal_mesh_asset") else comp.set_skeletal_mesh(mesh)
comp.set_update_animation_in_editor(True)
if REALTIME:
    unreal.SystemLibrary.execute_console_command(world, "t.MaxFPS 30")
b = mesh.get_bounds()
center = b.origin
radius = max(b.box_extent.x, b.box_extent.y, b.box_extent.z)
anims = [unreal.load_asset(a) for a in ANIMS]

# --- camera
cap_actor = spawn(unreal.SceneCapture2D)
cap = cap_actor.capture_component2d
rt = unreal.RenderingLibrary.create_render_target2d(world, W, H, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
cap.set_editor_property("texture_target", rt)
cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
cap.set_editor_property("capture_every_frame", False)
cap.set_editor_property("fov_angle", 40.0)
floor_mat = cfg.get("floor_material", "/Engine/EngineMaterials/DefaultMaterial")
HFOV = 40.0
VFOV = math.degrees(2 * math.atan(math.tan(math.radians(HFOV / 2)) * H / W))
half_w = max(b.box_extent.x, b.box_extent.y)
dist = max(b.box_extent.z / math.tan(math.radians(VFOV / 2)),
           half_w / math.tan(math.radians(HFOV / 2))) * 1.1 + half_w
dist *= cfg.get("zoom", 1.0)

def track():
    """Follow the posed mesh (root motion, flight) by its live bounds; keep the framing distance fixed."""
    global center
    o, e = actor.get_actor_bounds(False)
    center = unreal.Vector(o.x, o.y, o.z)

def aim(yaw_deg, pitch_deg, d=dist):
    y, p = math.radians(yaw_deg), math.radians(pitch_deg)
    loc = unreal.Vector(center.x + d * math.cos(p) * math.cos(y),
                        center.y + d * math.cos(p) * math.sin(y),
                        center.z + d * math.sin(p))
    rot = unreal.MathLibrary.find_look_at_rotation(loc, center)
    cap_actor.set_actor_location_and_rotation(loc, rot, False, False)
    # key light rides with the camera (from over its shoulder) so every side of the turnaround is lit
    sun.set_actor_rotation(unreal.Rotator(0, -40, rot.yaw + cfg.get("key_offset", 35)), False)

# --- job list, run one step per editor tick so the scene renders between captures
jobs = []
heights = cfg.get("heights", [10, 35, -15])
for hi, pitch in enumerate(heights):
    n = ORBIT_FRAMES // len(heights)
    for i in range(n):
        jobs.append(("orbit", None, 360.0 * i / n, pitch, f"orbit_{hi}_{i:03d}"))
for anim in anims:
    length = unreal.AnimationLibrary.get_sequence_length(anim)
    for i in range(max(2, int(min(length, cfg.get("max_seconds", 3.0)) * ANIM_FPS))):
        jobs.append(("anim", anim, 40.0, 12.0, f"anim_{anim.get_name()}_{i:03d}", i / ANIM_FPS))

os.makedirs(OUT, exist_ok=True)
state = {"i": 0, "warm": cfg.get("warm_ticks", 120), "pending": None}

def tick(dt):
    if state["warm"] > 0:            # let shaders, sky capture and Lumen settle
        state["warm"] -= 1
        if state["warm"] == 1:
            unreal.AssetCompilingManager.get().finish_all_compilation() if hasattr(unreal, "AssetCompilingManager") else None
        aim(0, 10)
        cap.capture_scene()
        return
    if state["pending"]:            # export the frame captured on the previous tick
        unreal.RenderingLibrary.export_render_target(world, rt, OUT, state["pending"] + ".png")
        state["pending"] = None
    if state["i"] >= len(jobs):
        unreal.unregister_slate_post_tick_callback(handle)
        if cfg.get("save_skeleton"):
            # loading the mesh merged any bones the shared skeleton lacked; persist them
            unreal.EditorAssetLibrary.save_loaded_asset(mesh.get_editor_property("skeleton"), only_if_is_dirty=False)
        unreal.log("REVIEW RENDER DONE " + OUT)
        unreal.SystemLibrary.quit_editor()
        return
    job = jobs[state["i"]]
    kind, anim, yaw, pitch, name = job[:5]
    if REALTIME:
        # continuous playback: start each clip once, then capture every tick while it runs (cloth simulates)
        clip = anims[0] if kind == "orbit" else anim
        if state.get("playing") is not clip and clip:
            comp.play_animation(clip, True)
            comp.set_play_rate(1.0)
            state["playing"] = clip
        state["i"] += 1
        if kind == "anim":
            track()
        aim(yaw, pitch)
        cap.capture_scene()
        state["pending"] = name
        return
    if not state.get("posed"):
        # phase 1: pose the mesh; bounds and bones update during this engine tick
        if kind == "orbit":
            if anims:
                comp.play_animation(anims[0], False); comp.set_position(0.0, False)
        else:
            comp.play_animation(anim, False); comp.set_position(job[5], False)
        comp.set_play_rate(0.0)      # hold the sampled frame; only set_position moves time
        comp.tick_animation(0.0, False) if hasattr(comp, "tick_animation") else None
        comp.refresh_bone_transforms() if hasattr(comp, "refresh_bone_transforms") else None
        state["posed"] = True
        return
    # phase 2 (next tick): frame the posed mesh and capture
    state["posed"] = False; state["i"] += 1
    if kind == "anim":
        track()
    aim(yaw, pitch)
    cap.capture_scene()
    state["pending"] = name

handle = unreal.register_slate_post_tick_callback(tick)
