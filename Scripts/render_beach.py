"""Render the review of Scarlett and the dragon on the pirate beach, in a freshly loaded LV_PirateBeach.

Kept apart from place_on_beach.py on purpose: once the cape's cloth simulates in the editor (place_on_beach.py
enables it), scene captures stop rendering the ocean. A fresh load without editor cloth renders it correctly.
Run with the full editor:  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/render_beach.py"
"""
import unreal, json, math, os

cfg = json.loads(os.environ.get("SCALEBORN_BEACH", "{}"))
LEVEL = "/Game/Maps/PirateBeach/LV_PirateBeach"
OUT = cfg.get("out", r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/beach_scarlett_dragon")
os.makedirs(OUT, exist_ok=True)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not les.load_level(LEVEL):
    raise RuntimeError("could not load " + LEVEL)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
by_label = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
dragon, scarlett, outfit = by_label["Dragon"], by_label["Scarlett"], by_label["ScarlettWarriorB"]
for c in (dragon.skeletal_mesh_component, scarlett.skeletal_mesh_component):
    c.set_update_animation_in_editor(True)
if "ScarlettCape" in by_label:
    # Don't recreate the cape's cloth actors here: with editor cloth simulation live, scene captures drop the ocean.
    pass
ps = [a for a in by_label.values() if isinstance(a, unreal.PlayerStart)][0]
ps_loc = ps.get_actor_location()
do, de = dragon.get_actor_bounds(False)
so, se = scarlett.get_actor_bounds(False)

# --- review: orbit the pair at three heights, a close orbit on Scarlett, and the view from the PlayerStart
unreal.SystemLibrary.execute_console_command(world, "r.Streaming.FullyLoadUsedTextures 1")
cap_actor = eas.spawn_actor_from_class(unreal.SceneCapture2D, ps_loc)
cap = cap_actor.capture_component2d
rt = unreal.RenderingLibrary.create_render_target2d(world, 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
cap.set_editor_property("texture_target", rt)
cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
cap.set_editor_property("capture_every_frame", False)
cap.set_editor_property("fov_angle", 45.0)

def aim(t, yaw, pitch, dist):
    y, p = math.radians(yaw), math.radians(pitch)
    loc = unreal.Vector(t.x + dist * math.cos(p) * math.cos(y), t.y + dist * math.cos(p) * math.sin(y), t.z + dist * math.sin(p))
    cap_actor.set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, t), False, False)

pair = unreal.Vector((do.x + so.x) / 2, (do.y + so.y) / 2, do.z)
span = math.hypot(do.x - so.x, do.y - so.y) + max(de.x, de.y)
scar_c = unreal.Vector(so.x, so.y, so.z)
N = 30
jobs = []
for hi, pitch in enumerate((12, 35, 3)):
    for i in range(N):
        jobs.append((pair, 360.0 * i / N, pitch, span * 2.2, f"orbit_{hi}_{i:03d}"))
for i in range(N):
    jobs.append((scar_c, 360.0 * i / N, 8, se.z * 5.5, f"scarlett_{i:03d}"))
# what the player sees on spawn: from the PlayerStart at eye height toward Scarlett
eye = unreal.Vector(ps_loc.x, ps_loc.y, ps_loc.z + 60)
jobs.append(("spawn_view", eye))
state = {"i": 0, "warm": 300, "pending": None}

def tick(dt):
    if state["warm"] > 0:
        state["warm"] -= 1
        aim(*jobs[0][:4]); cap.capture_scene(); return
    if state["pending"]:
        unreal.RenderingLibrary.export_render_target(world, rt, OUT, state["pending"] + ".png"); state["pending"] = None
    if state["i"] >= len(jobs):
        unreal.unregister_slate_post_tick_callback(h); unreal.log("REVIEW RENDER DONE " + OUT)
        unreal.SystemLibrary.quit_editor(); return
    job = jobs[state["i"]]; state["i"] += 1
    if job[0] == "spawn_view":
        cap_actor.set_actor_location_and_rotation(job[1], unreal.Rotator(0, 0, ps.get_actor_rotation().yaw), False, False)   # the PlayerStart's own facing
        name = "spawn_view"
    else:
        t, yaw, pitch, dist, name = job
        aim(t, yaw, pitch, dist)
    unreal.SystemLibrary.execute_console_command(world, "r.Water.WaterInfo.ForceUpdateWaterInfoNextFrames 2")
    cap.capture_scene(); state["pending"] = name

h = unreal.register_slate_post_tick_callback(tick)
