"""Root motion per clip (whole-clip root travel and turn) for the Arapaima and a species, as Unreal imported them."""
import unreal, json, os
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
rep = {}
try:
    for nice in ("Arapaima", "Goldfish", "Shark"):
        for c in ("Swim_RM", "Swim", "Turn_R_RM", "Caught_Loop", "Jump_RM"):
            a = unreal.load_asset(f"/Game/Fish/Fab/{nice}/A_{nice}_{c}")
            if not a:
                rep[f"{nice}_{c}"] = "missing"; continue
            L = a.get_play_length()
            t = unreal.AnimationLibrary.extract_root_motion_from_track_range(a, 0.0, L) if hasattr(unreal.AnimationLibrary, "extract_root_motion_from_track_range") else None
            if t is None and hasattr(unreal.AnimationLibrary, "extract_root_motion"):
                t = unreal.AnimationLibrary.extract_root_motion(a, 0.0, L, True)
            rep[f"{nice}_{c}"] = {"len": round(L, 2), "rm_enabled": a.get_editor_property("enable_root_motion"),
                                  "root_motion": [round(t.translation.x, 2), round(t.translation.y, 2), round(t.translation.z, 2), round(t.rotation.rotator().yaw, 1)] if t else None,
                                  "bones": len(unreal.AnimationLibrary.get_animation_track_names(a))}
            # root bone pose at a few times
            poses = []
            for tt in (0.0, L * 0.5):
                try:
                    pz = unreal.AnimationLibrary.get_bone_pose_for_time(a, "root.x", tt, False)
                    poses.append([round(pz.translation.x, 2), round(pz.translation.y, 2), round(pz.translation.z, 2)])
                except Exception as e:
                    poses.append(repr(e)[:80])
            rep[f"{nice}_{c}"]["root.x"] = poses
    rep["methods"] = [m for m in dir(unreal.AnimationLibrary) if "root" in m.lower()]
except Exception:
    import traceback; rep["error"] = traceback.format_exc()
finally:
    open(os.path.join(OUT, "rootmotion.json"), "w").write(json.dumps(rep, indent=1, default=str))
    unreal.SystemLibrary.quit_editor()
