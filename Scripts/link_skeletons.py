"""Make every pack's UE5 mannequin skeleton copy compatible with the project's main SK_Mannequin,
so their animations play on Scarlett without retargeting. Also lists animation names for review picks.
Writes Saved/anim_names.json.
"""
import unreal, json, os

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
eal = unreal.EditorAssetLibrary
ar = unreal.AssetRegistryHelpers.get_asset_registry()
MAIN = "/Game/Characters/Mannequins/Meshes/SK_Mannequin"
UE5_COPIES = [
    "/Game/Dragon_Ride_Animation/Demo/Characters/Mannequins/Meshes/SK_Mannequin",
    "/Game/Close_Combat_Bundle/Saber_Warrior_Pack/Demo/Characters/Mannequins/Meshes/SK_Mannequin",
    "/Game/Close_Combat_Bundle/SteelPunchPack/Demo/Characters/Mannequins/Meshes/SK_Mannequin",
    "/Game/Close_Combat_Bundle/Warrax_Pack/Demo/Characters/Mannequins/Meshes/SK_Mannequin",
    "/Game/FishingPack/Characters/Mannequins/Meshes/SK_Mannequin",
]

main = eal.load_asset(MAIN)
main_bones = None
result = {"linked": [], "mismatch": {}}

def bone_names(skel):
    # reference skeleton bone names via a mesh preview is not exposed; use a skeletal mesh on the skeleton instead
    return None

for path in UE5_COPIES:
    s = eal.load_asset(path)
    for a, b in ((main, s), (s, main)):
        lst = list(a.get_editor_property("compatible_skeletons"))
        if not any(x.get_path_name() == b.get_path_name() for x in lst if x):
            lst.append(b)
            a.set_editor_property("compatible_skeletons", lst)
    eal.save_loaded_asset(s)
    result["linked"].append(path)
eal.save_loaded_asset(main)

names = {}
for root in ["/Game/Dragon", "/Game/Dragon_Ride_Animation", "/Game/Close_Combat_Bundle", "/Game/DualSwordKit",
             "/Game/FishingPack", "/Game/Characters/Mannequins/Anims"]:
    names[root] = sorted(str(ad.package_name) for ad in ar.get_assets_by_path(root, recursive=True)
                         if str(ad.asset_class_path.asset_name) in ("AnimSequence", "AnimMontage"))
result["anims"] = names
json.dump(result, open(os.path.join(PROJ, "Saved", "anim_names.json"), "w"), indent=1)
unreal.log("LINK DONE")
