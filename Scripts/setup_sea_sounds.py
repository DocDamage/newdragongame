"""Sea ambience for LV_PirateBeach from the Procedural Sea Waves pack (/Game/Procedural_Sea_Waves, MetaSounds).

Run with the full editor:  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/setup_sea_sounds.py"
The pack is five looping MetaSound sources with inputs "Randomness" and "Secs per Cycle":
MS_Waves_Low/Mid/High (mono wave wash), MS_Seaside (stereo shore bed) and MS_Sea_Pad (mono open-sea pad).

- Shore: an AmbientSound every ~26 m along the coastline that touches the open sea (points from
  probe_fish_water.py's depth grid, flood-filled from the map edge so inland hollows below sea level don't count),
  cycling Low/Mid/High with each emitter's "Secs per Cycle" varied by up to a quarter so neighbours don't pulse
  in step.
- MS_Seaside at the four main beaches (PlayerStart beach, inner bay, east bay, west cove).
- Open water: MS_Sea_Pad emitters every ~55 m over water at least 5 m deep, 18-80 m from shore (bays included),
  linear falloff over 90 m, so swimming or flying over the sea always hears it.
Attenuations: /Game/Scaleborn/Audio/ATT_SB_Shore, ATT_SB_Seaside, ATT_SB_SeaPad.
The emitters are written to /Game/Scaleborn/Audio/DA_SeaAmbience_LV_PirateBeach (UScalebornSeaAmbience); the C++
UScalebornSeaAmbienceSubsystem spawns them when that map begins play, so the map itself is never edited (it is
often open in another editor). Re-running rewrites the asset.
"""
import unreal, json, os

LEVEL = "/Game/Maps/PirateBeach/LV_PirateBeach"
PACK = "/Game/Procedural_Sea_Waves/Metasounds/"
AUDIO = "/Game/Scaleborn/Audio"
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/sea_waves"
os.makedirs(OUT, exist_ok=True)
SHORE_Z = 230.0          # just above the waterline (surface ~178)
PAD_Z = 250.0
SHORE = [[-21200, -24800], [-18400, -24400], [-24000, -23600], [-25200, -21200], [-16800, -20800], [0, -20400], [7600, -20000], [10400, -19600], [-23200, -19200], [-2800, -19200], [13200, -19200], [16400, -19200], [19200, -19200], [-19200, -18800], [4000, -18800], [21600, -18000], [-5200, -17200], [23600, -16000], [-7200, -14000], [24000, -12800], [-9200, -12000], [26400, -11200], [-10800, -9200], [27200, -8400], [-11600, -6400], [-8000, -6400], [28000, -5600], [-5200, -4400], [-10000, -4000], [-5200, -1600], [-8400, -800], [-6400, 1200], [-10000, 2400], [29600, 3200], [-7600, 4000], [-14000, 4800], [-10800, 5200], [27200, 5200], [-21600, 6400], [-18800, 6800], [-16000, 7200], [-12800, 7200], [25200, 7600], [-24000, 8400], [24000, 10000], [-22800, 10800], [21200, 11600], [-21200, 13200], [18800, 13200], [-18800, 14800], [16000, 14800], [-16400, 16400], [14000, 16800], [8000, 17200], [10800, 17200], [-14000, 18000], [-3200, 18400], [-7200, 18800], [2400, 18800], [5200, 18800], [-11600, 19200], [-400, 19200]]
PAD = [[-26000, -23600], [-26000, 8400], [-21200, -26800], [-18000, -17200], [-15600, 3600], [-13200, -5200], [-13200, 20400], [-10800, -13200], [-10000, 400], [-4400, -20400], [-400, 21200], [7600, -22000], [13200, -21200], [14000, 18800], [22800, -19600], [25200, 11600], [28400, -10000], [-23600, -17200], [-22000, 4400], [-22800, 14800], [6800, 20400], [20400, 14800], [-14800, -22000], [-7600, 21200], [1200, -22800], [30000, 6000], [26800, -15600], [-18800, 18800], [-15600, -27600], [18800, -23600], [-29200, -18800], [-10000, -18800], [-16400, -10000], [-26800, -29200], [-28400, 14000], [3600, 25200], [-27600, 2800], [-3600, -26000], [19600, 20400], [-11600, 26000], [28400, -21200], [-17200, 24400], [10800, 24400], [10800, -26800], [26000, 17200], [-27600, -13200], [-18800, -4400], [-3600, 26000], [-22000, -11600], [24400, -25200], [-23600, -1200], [-24400, 20400], [5200, -27600]]
SEASIDE_NEAR = [(-10800, -8300), (-7200, -2500), (-9200, 4200), (-12600, -9200)]   # beaches that get the stereo bed
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
rep = {"errors": []}


def attenuation(name, inner, falloff, model=unreal.AttenuationDistanceModel.NATURAL_SOUND):
    path = f"{AUDIO}/{name}"
    a = unreal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(name, AUDIO, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
    s = a.get_editor_property("attenuation")
    s.set_editor_property("attenuate", True)
    s.set_editor_property("spatialize", True)
    s.set_editor_property("attenuation_shape", unreal.AttenuationShape.SPHERE)
    s.set_editor_property("attenuation_shape_extents", unreal.Vector(inner, 0, 0))
    s.set_editor_property("falloff_distance", falloff)
    s.set_editor_property("distance_algorithm", model)
    a.set_editor_property("attenuation", s)
    eal.save_loaded_asset(a, False)
    return a


def emitter(sound, att, x, y, z, volume):
    e = unreal.ScalebornSeaEmitter()
    e.set_editor_property("sound", sound)
    e.set_editor_property("attenuation", att)
    e.set_editor_property("location", unreal.Vector(x, y, z))
    e.set_editor_property("volume", volume)
    return e


try:
    att_shore = attenuation("ATT_SB_Shore", 1200.0, 3500.0)
    att_side = attenuation("ATT_SB_Seaside", 1500.0, 5000.0)
    att_pad = attenuation("ATT_SB_SeaPad", 3000.0, 9000.0, unreal.AttenuationDistanceModel.LINEAR)
    waves = [unreal.load_asset(PACK + n) for n in ("MS_Waves_Low", "MS_Waves_Mid", "MS_Waves_High")]
    seaside = unreal.load_asset(PACK + "MS_Seaside")
    pad = unreal.load_asset(PACK + "MS_Sea_Pad")

    DA = AUDIO + "/DA_SeaAmbience_LV_PirateBeach"
    if eal.does_asset_exist(DA):
        eal.delete_asset(DA)
    f = unreal.DataAssetFactory()
    f.set_editor_property("data_asset_class", unreal.ScalebornSeaAmbience)
    da = tools.create_asset("DA_SeaAmbience_LV_PirateBeach", AUDIO, unreal.ScalebornSeaAmbience, f)
    ems = []
    for i, (x, y) in enumerate(SHORE):
        ems.append(emitter(waves[i % 3], att_shore, x, y, SHORE_Z, 0.8))
    for x, y in SEASIDE_NEAR:
        sx, sy = min(SHORE, key=lambda p: (p[0] - x) ** 2 + (p[1] - y) ** 2)
        ems.append(emitter(seaside, att_side, sx, sy, SHORE_Z, 0.7))
    for x, y in PAD:
        ems.append(emitter(pad, att_pad, x, y, PAD_Z, 1.0))
    da.set_editor_property("emitters", ems)
    eal.save_loaded_asset(da, False)
    rep["emitters"] = len(ems)
    rep["asset"] = DA
except Exception:
    import traceback
    rep["errors"].append(traceback.format_exc())
finally:
    open(os.path.join(OUT, "setup.json"), "w").write(json.dumps(rep, indent=1, default=str))
    unreal.SystemLibrary.quit_editor()
