"""Check the Fab code plugins copied into Plugins/ (built for 5.9): enabled, modules loaded, content loads.
Also lists Python-visible audio recording APIs. Writes Saved/Review/plugins/probe.json."""
import unreal, json, os
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/plugins"
os.makedirs(OUT, exist_ok=True)
NAMES = ["CMC_PLUS", "EasyDisplayCustomNotificationWidget", "AdvancedInteractionSystem", "SolidCompassSystem", "RadialWeaponWheel", "DynamicRope"]
rep = {"errors": []}
try:
    pbl = unreal.PluginBlueprintLibrary
    en = [str(x) for x in pbl.get_enabled_plugin_names()]
    rep["enabled"] = {n: n in en for n in NAMES}
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    rep["content"] = {}
    for n in NAMES:
        reg.scan_paths_synchronous(["/" + n], True)
        ads = reg.get_assets_by_path("/" + n, True)
        bad, classes = [], {}
        for ad in ads:
            a = unreal.load_asset(str(ad.package_name))
            if not a:
                bad.append(str(ad.package_name))
            else:
                c = a.get_class().get_name(); classes[c] = classes.get(c, 0) + 1
        rep["content"][n] = {"assets": len(ads), "failed": bad, "classes": classes,
                             "maps": [str(ad.package_name) for ad in ads if str(ad.asset_class_path.asset_name) == "World"]}
    rep["native_classes"] = sorted(x for x in dir(unreal) if any(k.lower() in x.lower() for k in ("CMC", "Interaction", "Compass", "Ping", "RadialWeapon", "Wheel", "Rope", "Notification")))[:120]
    rep["audio_record_api"] = sorted(x for x in dir(unreal) if "Record" in x or "AudioMixer" in x or "Submix" in x)
except Exception:
    import traceback; rep["errors"].append(traceback.format_exc())
finally:
    open(os.path.join(OUT, "probe.json"), "w").write(json.dumps(rep, indent=1, default=str))
    unreal.SystemLibrary.quit_editor()
