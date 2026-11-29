"""Reparent the dragon's ABP_Dragon_Locomotion from UScalebornDragonAnimInstance to its subclass
UScalebornDragonSwimAnimInstance (adds the swim layer; every parent layer still runs). Backs the .uasset up to
Saved/Backups first, compiles, saves, writes Saved/Review/dragonswim/hook.json. Set UNDO=True in globals to go back
to UScalebornDragonAnimInstance."""
import unreal, json, os, shutil, time

PROJECT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal"
ABP = "/Game/Dragon/Animations/ABP_Dragon_Locomotion"
LOG = PROJECT + "/Saved/Review/dragonswim/hook.json"
B = unreal.BlueprintEditorLibrary
out = {}
src = PROJECT + "/Content/Dragon/Animations/ABP_Dragon_Locomotion.uasset"
os.makedirs(PROJECT + "/Saved/Backups", exist_ok=True)
backup = PROJECT + "/Saved/Backups/ABP_Dragon_Locomotion.%s.uasset" % time.strftime("%Y%m%d-%H%M%S")
shutil.copy2(src, backup)
out["backup"] = backup
abp = unreal.load_asset(ABP)
out["parent_before"] = B.get_blueprint_parent_class(abp).get_path_name()
target = (unreal.ScalebornDragonAnimInstance if globals().get("UNDO") else unreal.ScalebornDragonSwimAnimInstance).static_class()
if B.get_blueprint_parent_class(abp) != target:
    B.reparent_blueprint(abp, target)
B.compile_blueprint(abp)
out["parent_after"] = B.get_blueprint_parent_class(abp).get_path_name()
try:
    out["status"] = str(abp.get_editor_property("status"))
except Exception as e:
    out["status"] = repr(e)
out["saved"] = unreal.EditorAssetLibrary.save_loaded_asset(abp, False)
os.makedirs(os.path.dirname(LOG), exist_ok=True)
open(LOG, "w").write(json.dumps(out, indent=1))
unreal.SystemLibrary.quit_editor()
