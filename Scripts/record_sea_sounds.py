"""Record what the sea ambience sounds like at several spots on LV_PirateBeach (PIE, sound on).

Run with the full editor WITHOUT -NoSound:
  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/record_sea_sounds.py" -UseFixedTimeStep -FPS=30
For each spot the audio listener is moved there (PlayerController.set_audio_listener_override), 8 s of the main
mixer output is written to Saved/BouncedWavFiles/sea_waves/rec_<spot>.wav (the mixer only writes under that folder), and a frame from a scene capture at the same
spot to rec_<spot>.png. Audio renders in real time, so the waits are wall-clock, not game frames.
"""
import unreal, json, math, os, time

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/sea_waves"
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    if f.startswith("rec_"):
        os.remove(os.path.join(OUT, f))
SECONDS = 8.0
# name, listener location, look-at target
SPOTS = [
    ("1_beach", (-9800, -8400, 420), (-11500, -7000, 150)),          # PlayerStart beach, standing height
    ("2_waterline", (-7300, -2700, 300), (-9000, -1500, 150)),       # at the water's edge in the inner bay
    ("3_inland", (8800, 2400, 1640), (2000, 0, 600)),                # 143 m from the nearest shore
    ("4_offshore", (-26000, -6000, 400), (-14000, -3000, 300)),      # swimming/hovering out at sea
    ("5_flying", (-10500, 0, 3200), (-10000, -500, 0)),               # 30 m over the bay
    ("6_high", (-9000, 0, 9000), (-9000, 1, 0)),                      # 90 m up
]
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
cam_ed = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
cam_ed.tags = ["ReviewCam"]
les.editor_request_begin_play()
log = {"errors": [], "spots": []}
G = {}


def wait_real(seconds):
    t0 = time.time()
    while time.time() - t0 < seconds:
        yield


def script():
    for _ in range(3000):
        w = ues.get_game_world()
        pc = unreal.GameplayStatics.get_player_controller(w, 0) if w else None
        if pc and pc.get_controlled_pawn():
            break
        yield
    cam = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewCam")[0]
    cap = cam.capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(w, 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("fov_angle", 70.0)
    sub = unreal.ScalebornSeaAmbienceSubsystem.get_sea_ambience(w)
    sounds = list(sub.get_sea_sounds()) if sub else []
    log["sea_emitters_in_game"] = len(sounds)
    # this editor window is in the background; its app-focus volume of 0 would mute (and blank the recording)
    unreal.SystemLibrary.execute_console_command(w, "au.DisableAppVolume 1")
    yield from wait_real(3.0)
    for name, loc, tgt in SPOTS:
        L, T = unreal.Vector(*loc), unreal.Vector(*tgt)
        rot = unreal.MathLibrary.find_look_at_rotation(L, T)
        pc.set_audio_listener_override(None, L, rot)
        cam.set_actor_location_and_rotation(L, rot, False, False)
        for _ in range(20):
            cap.capture_scene()
            yield
        yield from wait_real(2.0)          # let the mix settle at the new spot
        unreal.RenderingLibrary.export_render_target(w, rt, OUT, f"rec_{name}.png")
        playing = sub.get_num_playing() if sub else 0
        near = sorted(round((c.get_world_location() - L).length()) for c in sounds)[:3]
        unreal.AudioMixerLibrary.start_recording_output(w, SECONDS + 2.0)
        yield from wait_real(SECONDS)
        unreal.AudioMixerLibrary.stop_recording_output(w, unreal.AudioRecordingExportType.WAV_FILE, f"rec_{name}", "sea_waves")
        log["spots"].append({"name": name, "loc": loc, "emitters_playing": playing, "nearest_emitters_cm": near})
        yield from wait_real(1.0)
    pc.clear_audio_listener_override()


def finish():
    open(os.path.join(OUT, "record_log.json"), "w").write(json.dumps(log, indent=1, default=str))
    unreal.unregister_slate_post_tick_callback(h)
    les.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


gen = script()


def tick(dt):
    try:
        next(gen)
    except StopIteration:
        finish()
    except Exception:
        import traceback
        log["errors"].append(traceback.format_exc())
        finish()


h = unreal.register_slate_post_tick_callback(tick)
