"""Set up the Pirate Island beach as a Scaleborn level, then render a review orbit of it.

Run with the full editor (needs a renderer):
  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/setup_pirate_beach.py"
Env SCALEBORN_PIRATE (json, optional): {"out": <frames dir>, "orbit_frames": 120, "render": true, "rebuild": false}

1. Copies the vendor map /Game/PIrateIsland/Levels/Pirate_Island to /Game/Maps/PirateBeach/LV_PirateBeach
   (the FAB pack stays untouched, so it can be re-copied from the download).
2. Swaps the pack's first-person demo game mode for the project's third-person game mode.
3. Makes sure there is exactly one PlayerStart, standing on the beach.
4. Writes an actor inventory, then renders an island orbit at three heights and a ground orbit at the PlayerStart.
"""
import unreal, json, math, os, time

cfg = json.loads(os.environ.get("SCALEBORN_PIRATE", "{}"))
SRC = "/Game/PIrateIsland/Levels/Pirate_Island"
DST = "/Game/Maps/PirateBeach/LV_PirateBeach"
GAME_MODE = "/Game/ThirdPerson/Blueprints/BP_ThirdPersonGameMode.BP_ThirdPersonGameMode_C"
OUT = cfg.get("out", r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/pirate_beach")
W, H = cfg.get("w", 1280), cfg.get("h", 720)
os.makedirs(OUT, exist_ok=True)

eal = unreal.EditorAssetLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if cfg.get("rebuild") and eal.does_asset_exist(DST):
    eal.delete_asset(DST)
if not eal.does_asset_exist(DST):
    # open the pack map and Save As (duplicate_asset + load_level crashes: the duplicated world stays referenced)
    if not les.load_level(SRC):
        raise RuntimeError("could not load " + SRC)
    if not unreal.EditorLoadingAndSavingUtils.save_map(unreal.EditorLevelLibrary.get_editor_world(), DST):
        raise RuntimeError("could not save as " + DST)
elif not les.load_level(DST):
    raise RuntimeError("could not load " + DST)
world = unreal.EditorLevelLibrary.get_editor_world()
if not world.get_path_name().startswith(DST):
    raise RuntimeError("editor world is " + world.get_path_name() + ", expected " + DST)
actors = eas.get_all_level_actors()

# --- inventory (what the pack's map contains), and island bounds from its static geometry
counts, geo = {}, []
for a in actors:
    c = a.get_class().get_name()
    counts[c] = counts.get(c, 0) + 1
    if c in ("StaticMeshActor", "Landscape", "LandscapeStreamingProxy") or c.startswith("BP_"):
        geo.append(a)
lo = [1e12] * 3; hi = [-1e12] * 3
for a in geo:
    o, e = a.get_actor_bounds(True)
    if max(e.x, e.y) > 200000:       # skip sky domes / ocean planes when sizing the island
        continue
    for i, (oc, ec) in enumerate(((o.x, e.x), (o.y, e.y), (o.z, e.z))):
        lo[i] = min(lo[i], oc - ec); hi[i] = max(hi[i], oc + ec)
center = unreal.Vector(*[(lo[i] + hi[i]) / 2 for i in range(3)])
ext = unreal.Vector(*[(hi[i] - lo[i]) / 2 for i in range(3)])

# --- game mode: the pack ships a first-person demo mode; use the project's third-person one
ws = world.get_world_settings()
gm = unreal.load_class(None, GAME_MODE)
old_gm = ws.get_editor_property("default_game_mode")
ws.set_editor_property("default_game_mode", gm)

# --- water: the pack's WaterZone renders its water info at 128x128 over the whole 3 km zone (~24 m/texel),
# so the narrow bays by the village come out dry. 2048 gives ~1.5 m/texel.
for z in [a for a in actors if a.get_class().get_name() == "WaterZone"]:
    z.set_editor_property("render_target_resolution", unreal.IntPoint(cfg.get("water_res", 2048), cfg.get("water_res", 2048)))

# --- player start: one, on the sand between the main jetty and the village shacks, facing the bay
BEACH = cfg.get("beach", [-3800, 400])
starts = [a for a in actors if isinstance(a, unreal.PlayerStart)]
for extra in starts[1:]:
    eas.destroy_actor(extra)
ps = starts[0] if starts else eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(BEACH[0], BEACH[1], 1000))
hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(BEACH[0], BEACH[1], 20000), unreal.Vector(BEACH[0], BEACH[1], -20000),
                                             unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [ps], unreal.DrawDebugTrace.NONE, True)
if not hit:
    raise RuntimeError("no ground under the beach point")
t = hit.to_tuple()
ground_actor = t[9].get_class().get_name() if t[9] else None
ps.set_actor_location_and_rotation(unreal.Vector(BEACH[0], BEACH[1], t[4].z + 100),
                                   unreal.MathLibrary.find_look_at_rotation(unreal.Vector(BEACH[0], BEACH[1], 0), unreal.Vector(-9000, 0, 0)), False, False)
ps_loc = ps.get_actor_location()

les.save_current_level()
with open(os.path.join(OUT, "inventory.json"), "w") as f:
    json.dump({"level": DST, "game_mode_was": old_gm.get_path_name() if old_gm else None, "game_mode": GAME_MODE,
               "player_start": [ps_loc.x, ps_loc.y, ps_loc.z], "player_start_ground": ground_actor,
               "island_center": [center.x, center.y, center.z], "island_extent": [ext.x, ext.y, ext.z],
               "actor_counts": dict(sorted(counts.items(), key=lambda kv: -kv[1]))}, f, indent=1)
unreal.log("PIRATE BEACH SAVED " + DST)

if not cfg.get("render", True):
    unreal.SystemLibrary.quit_editor()
    raise SystemExit

# --- review camera (scene capture, one capture per editor tick)
for cmd in ("r.Streaming.FullyLoadUsedTextures 1", "r.Streaming.PoolSize 6000"):
    unreal.SystemLibrary.execute_console_command(world, cmd)
cap_actor = eas.spawn_actor_from_class(unreal.SceneCapture2D, center)
cap = cap_actor.capture_component2d
rt = unreal.RenderingLibrary.create_render_target2d(world, W, H, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
cap.set_editor_property("texture_target", rt)
cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
cap.set_editor_property("capture_every_frame", False)
cap.set_editor_property("fov_angle", 50.0)

def aim(target, yaw, pitch, d):
    y, p = math.radians(yaw), math.radians(pitch)
    loc = unreal.Vector(target.x + d * math.cos(p) * math.cos(y), target.y + d * math.cos(p) * math.sin(y),
                        target.z + d * math.sin(p))
    cap_actor.set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, target), False, False)

N = cfg.get("orbit_frames", 120)
VILLAGE = unreal.Vector(*cfg.get("village", [-5500, 1500, 300]))
island_d = cfg.get("orbit_dist", 26000)
jobs = []
for hi_i, pitch in enumerate(cfg.get("heights", (30, 20, 55))):
    for i in range(N // 3):
        jobs.append((VILLAGE, 360.0 * i / (N // 3), pitch, island_d, f"orbit_{hi_i}_{i:03d}"))
eye = unreal.Vector(ps_loc.x, ps_loc.y, ps_loc.z + 60)
for i in range(N // 3):     # ground orbit: what the player sees standing on the beach
    jobs.append((eye, 360.0 * i / (N // 3), 8, 900, f"ground_{i:03d}"))

state = {"i": 0, "warm": cfg.get("warm_ticks", 400), "pending": None}

def tick(dt):
    if state["warm"] > 0:
        state["warm"] -= 1
        if state["warm"] == 1 and hasattr(unreal, "AssetCompilingManager"):
            unreal.AssetCompilingManager.get().finish_all_compilation()
        aim(*jobs[0][:4]); cap.capture_scene()
        return
    if state["pending"]:
        unreal.RenderingLibrary.export_render_target(world, rt, OUT, state["pending"] + ".png")
        state["pending"] = None
    if state["i"] >= len(jobs):
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.log("REVIEW RENDER DONE " + OUT)
        unreal.SystemLibrary.quit_editor()
        return
    target, yaw, pitch, d, name = jobs[state["i"]]
    state["i"] += 1
    aim(target, yaw, pitch, d)
    unreal.SystemLibrary.execute_console_command(world, "r.Water.WaterInfo.ForceUpdateWaterInfoNextFrames 2")
    cap.capture_scene()
    state["pending"] = name

handle = unreal.register_slate_post_tick_callback(tick)
