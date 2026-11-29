"""Inspect the Procedural Sea Waves MetaSounds and record each one's output in PIE.

Run with sound on (no -NoSound) and a fixed step. For each MS_* source: its inputs/outputs/interfaces as far as
Python exposes them, then 8 s of it playing 2D at the player, recorded from the main submix to
Saved/Review/sea_waves/<name>.wav (plus a 3D test: MS_Seaside at 1 m, 15 m, 40 m).
"""
import unreal, json, os
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/sea_waves"
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    os.remove(os.path.join(OUT, f))
NAMES = ["MS_Seaside", "MS_Sea_Pad", "MS_Waves_Low", "MS_Waves_Mid", "MS_Waves_High"]
rep = {"assets": {}, "errors": [], "recs": []}
for n in NAMES:
    a = unreal.load_asset("/Game/Procedural_Sea_Waves/Metasounds/" + n)
    e = {"class": a.get_class().get_name() if a else None}
    if a:
        for p in ("duration", "looping", "attenuation_settings", "sound_class_object", "virtualization_mode", "output_format", "volume_multiplier"):
            try:
                v = a.get_editor_property(p); e[p] = v.get_path_name() if hasattr(v, "get_path_name") else str(v)
            except Exception as ex:
                pass
        try:
            mes = unreal.get_engine_subsystem(unreal.MetaSoundBuilderSubsystem) if hasattr(unreal, "MetaSoundBuilderSubsystem") else None
            eds = unreal.get_editor_subsystem(unreal.MetaSoundEditorSubsystem) if hasattr(unreal, "MetaSoundEditorSubsystem") else None
            b = None
            if eds and hasattr(eds, "find_or_begin_building"):
                r = eds.find_or_begin_building(a)
                b = r[0] if isinstance(r, tuple) else r
            if b:
                for meth in ("get_graph_input_names", "get_graph_output_names"):
                    if hasattr(b, meth):
                        r = getattr(b, meth)(); e[meth] = [str(x) for x in (r[0] if isinstance(r, tuple) else r)]
                if hasattr(b, "get_interfaces") or True:
                    pass
                for meth in dir(b):
                    if "interface" in meth.lower() and meth.startswith("is_interface"):
                        e["has_is_interface"] = True
                for i in ("UE.Source.OneShot", "UE.Source", "UE.Attenuation", "UE.Spatialization"):
                    try:
                        r = b.is_interface_declared(i); e["iface_" + i] = bool(r[0] if isinstance(r, tuple) else r)
                    except Exception:
                        pass
            e["builder_methods"] = [m for m in dir(b) if not m.startswith("_")][:80] if b else None
        except Exception:
            import traceback; e["builder_err"] = traceback.format_exc()[-400:]
    rep["assets"][n] = e

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
les.editor_request_begin_play()
G = {}

def frames(n):
    for _ in range(n):
        yield

def record(name, sound, loc=None, seconds=8.0):
    w = G["w"]
    unreal.AudioMixerBlueprintLibrary.start_recording_output(w, seconds + 1.0)
    if loc is None:
        comp = unreal.GameplayStatics.spawn_sound_2d(w, sound, 1.0, 1.0, 0.0)
    else:
        comp = unreal.GameplayStatics.spawn_sound_at_location(w, sound, loc, unreal.Rotator(0, 0, 0), 1.0, 1.0, 0.0)
    yield from frames(int(seconds * 30))
    playing = comp.is_playing() if comp else None
    comp.stop() if comp else None
    unreal.AudioMixerBlueprintLibrary.stop_recording_output(w, unreal.AudioRecordingExportType.WAV_FILE, name, OUT)
    rep["recs"].append({"name": name, "still_playing_at_end": playing})
    yield from frames(30)

def script():
    for _ in range(3000):
        w = ues.get_game_world()
        pc = unreal.GameplayStatics.get_player_controller(w, 0) if w else None
        if pc and pc.get_controlled_pawn():
            break
        yield
    G["w"] = w
    yield from frames(60)
    rep["listener"] = str(pc.get_controlled_pawn().get_actor_location())
    yield from record("silence", None) if False else frames(1)
    unreal.AudioMixerBlueprintLibrary.start_recording_output(w, 4.0)
    yield from frames(90)
    unreal.AudioMixerBlueprintLibrary.stop_recording_output(w, unreal.AudioRecordingExportType.WAV_FILE, "baseline", OUT)
    yield from frames(20)
    for n in NAMES:
        yield from record(n, unreal.load_asset("/Game/Procedural_Sea_Waves/Metasounds/" + n))
    cam = pc.get_controlled_pawn().get_actor_location()
    s = unreal.load_asset("/Game/Procedural_Sea_Waves/Metasounds/MS_Seaside")
    for d in (100, 1500, 4000):
        yield from record(f"seaside_3d_{d}", s, cam + unreal.Vector(d, 0, 0), 5.0)

def finish():
    open(os.path.join(OUT, "probe.json"), "w").write(json.dumps(rep, indent=1, default=str))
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
        import traceback; rep["errors"].append(traceback.format_exc()); finish()
h = unreal.register_slate_post_tick_callback(tick)
