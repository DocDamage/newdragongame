"""Hook the dragon's anim blueprint up to the C++ layers.

Run in the editor (path without spaces):  UnrealEditor-Cmd.exe Scaleborn.uproject -ExecCmds="py <path>/hook_dragon_abp.py"

Reparents the pack's ABP_Dragon_Locomotion from AnimInstance to UScalebornDragonAnimInstance (breathing and flinch
additives, wing fold, head aim on top of the pack's graph), compiles and saves it. The graph itself is untouched: the
action clips play through its existing DefaultSlot. A copy of the original .uasset is kept in
Saved/Backups/ABP_Dragon_Locomotion.<time>.uasset (Content is not in git). Also checks every clip the dragon's
action and flight components use exists, and that the layer clips are additive, and writes Saved/Review/actions/hook.json.
"""
import unreal, json, os, shutil, time

PROJECT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal"
ABP = "/Game/Dragon/Animations/ABP_Dragon_Locomotion"
LOG = PROJECT + "/Saved/Review/actions/hook.json"
QUIT = globals().get("QUIT", True)
B = unreal.BlueprintEditorLibrary
out = {}

src = PROJECT + "/Content/Dragon/Animations/ABP_Dragon_Locomotion.uasset"
os.makedirs(PROJECT + "/Saved/Backups", exist_ok=True)
backup = PROJECT + "/Saved/Backups/ABP_Dragon_Locomotion.%s.uasset" % time.strftime("%Y%m%d-%H%M%S")
shutil.copy2(src, backup)
out["backup"] = backup

abp = unreal.load_asset(ABP)
parent = B.get_blueprint_parent_class(abp)
out["parent_before"] = parent.get_path_name() if parent else None
target = unreal.ScalebornDragonAnimInstance.static_class()
if parent != target:
    B.reparent_blueprint(abp, target)
B.compile_blueprint(abp)
out["parent_after"] = B.get_blueprint_parent_class(abp).get_path_name()
try:
    out["status"] = str(abp.get_editor_property("status"))
except Exception as e:
    out["status"] = repr(e)
unreal.EditorAssetLibrary.save_loaded_asset(abp, False)

# every clip the components reference
cdo = unreal.get_default_object(unreal.ScalebornDragonActionComponent)
missing = []
clips = cdo.get_editor_property("clips")
for k in clips.keys():
    path = str(clips[k].get_path_name() if hasattr(clips[k], "get_path_name") else clips[k])
    p = path.split(".")[0] if path else ""
    if not p or not unreal.EditorAssetLibrary.does_asset_exist(p):
        missing.append("%s -> %s" % (k, path))
out["action_clips"] = len(clips)
out["action_missing"] = missing
fl = unreal.get_default_object(unreal.ScalebornFlightAnimComponent)
fmiss = []
for prop in ["hover_anim", "fly_anim", "fast_fly_anim", "hard_turn_left_anim", "hard_turn_right_anim", "hover_strafe_forward_anim",
             "hover_strafe_back_anim", "hover_strafe_left_anim", "hover_strafe_right_anim", "boost_anim", "air_brake_anim",
             "fly_fire_loop_anim", "swim_stroke_anim", "swim_glide_anim", "swim_surface_anim", "land_hard_anim", "land_dive_anim"]:
    v = fl.get_editor_property(prop)
    path = str(v.get_path_name() if hasattr(v, "get_path_name") else v)
    if not unreal.EditorAssetLibrary.does_asset_exist(path.split(".")[0]):
        fmiss.append("%s -> %s" % (prop, path))
out["flight_missing"] = fmiss
for n in ["AS_SB_Dragon_Add_Breathe", "AS_SB_Dragon_Add_Flinch"]:
    a = unreal.load_asset("/Game/Scaleborn/Dragon/Actions/" + n)
    out[n] = {"additive": str(unreal.AnimationLibrary.get_additive_animation_type(a)),
              "base": str(unreal.AnimationLibrary.get_additive_base_pose_type(a))}
os.makedirs(os.path.dirname(LOG), exist_ok=True)
open(LOG, "w").write(json.dumps(out, indent=1))
unreal.log("HOOK DONE " + json.dumps({"parent": out["parent_after"], "missing": len(missing) + len(fmiss)}))
if QUIT:
    unreal.SystemLibrary.quit_editor()
