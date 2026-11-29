"""Register the complete Mega Spear and blade packs for Scarlett's weapon selector."""
from collections import defaultdict
import json
from pathlib import Path
import runpy
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
SAVED = PROJECT / "Saved"
BUILD = runpy.run_path(str(PROJECT / "Scripts/build_rider_animations.py"))
SPEAR = "/Game/SpearAnimationsV2/Animations"
SPEAR_MESH = "/Game/SpearAnimationsV2/Mannequin/Character/Mesh/SK_Mannequin"
TARGET_ROOT = f"{BUILD['OUTPUT']}/Weapons/Packs"
ASSETS = unreal.EditorAssetLibrary


def register_spear(target):
    skeleton = target.get_editor_property("skeleton")
    source = f"{SPEAR}/Character"
    items_in_pack = BUILD["sequences"](source)
    if not items_in_pack:
        raise RuntimeError("Mega Spear rider sequences are missing")
    locations = defaultdict(list)
    for item in items_in_pack:
        path = str(item.package_name).removeprefix(source + "/")
        locations[path.rsplit("/", 1)[0]].append(item)
    registered = {}
    for folder, items in sorted(locations.items()):
        retargeted = BUILD["retarget"](
            "MegaSpear", items, target, output=f"{TARGET_ROOT}/Spear/{folder}",
            source_mesh=SPEAR_MESH, donor=BUILD["UE4_RETARGETER"],
        )
        for item in items:
            path = str(item.package_name)
            clip = retargeted[path]
            if clip.get_editor_property("skeleton") != skeleton or clip.get_play_length() <= 0:
                raise RuntimeError(f"Invalid Mega Spear animation {path}")
            unreal.AnimationLibrary.set_root_motion_enabled(clip, False)
            unreal.AnimationLibrary.set_root_motion_lock_type(clip, unreal.RootMotionRootLock.ANIM_FIRST_FRAME)
            unreal.AnimationLibrary.set_is_root_motion_lock_forced(clip, True)
            if not ASSETS.save_loaded_asset(clip, False):
                raise RuntimeError(f"Could not save {path}")
            registered[f"Weapons/Spear/{path.removeprefix(source + '/')}"] = clip
        unreal.log(f"SCALEBORN WEAPON PACK {folder} {len(items)} rider clips")
    if len(registered) != len(items_in_pack):
        raise RuntimeError("Mega Spear rider clip IDs are not unique")
    return registered


def register_blades(target):
    library = BUILD["require_asset"](BUILD["BASE_LIBRARY"])
    clips = {str(key): value for key, value in library.get_editor_property("clips").items()}
    target_skeleton = target.get_editor_property("skeleton")
    compatible_paths = str(target_skeleton.get_editor_property("compatible_skeletons"))
    counts = {}
    changed = False
    for group, root in BUILD["SOURCES"]:
        if group not in ("Combat/DualSword", "Combat/Sword", "Combat/Saber"):
            continue
        items = BUILD["sequences"](root)
        counts[group] = {}
        unavailable = []
        for item in items:
            path = str(item.package_name)
            key = f"{group}/{path.removeprefix(root + '/')}"
            clip = clips.get(key)
            if clip:
                clip_skeleton = clip.get_editor_property("skeleton")
                if clip_skeleton and (clip_skeleton == target_skeleton or
                    clip_skeleton.get_path_name() in compatible_paths) and clip.get_play_length() > 0:
                    counts[group][key] = clip
                    continue
            unavailable.append(item)
        if unavailable:
            if group in BUILD["SOURCE_MESHES"]:
                copies = BUILD["retarget"](group, unavailable, target)
            else:
                copies = BUILD["retarget"](
                    group, unavailable, target, output=f"{TARGET_ROOT}/Saber",
                    source_mesh="/Game/Close_Combat_Bundle/Saber_Warrior_Pack/Demo/Characters/Mannequins/Meshes/SKM_Manny_Simple",
                    donor=BUILD["UE5_RETARGETER"],
                )
            for path, clip in copies.items():
                key = f"{group}/{path.removeprefix(root + '/')}"
                clips[key] = counts[group][key] = clip
            changed = True
        if len(counts[group]) != len(items):
            raise RuntimeError(f"Missing clips from {group}")
        unreal.log(f"SCALEBORN WEAPON PACK {group} {len(items)} clips, {len(unavailable)} added to catalog")
    if changed:
        library.set_editor_property("clips", clips)
        if not ASSETS.save_loaded_asset(library, False):
            raise RuntimeError("Could not save the blade animation library")
    return {key.split("/")[-1]: clips for key, clips in counts.items()}


def details(clip):
    return {"asset": clip.get_path_name(), "seconds": round(clip.get_play_length(), 3)}


def main():
    report = {}
    try:
        BUILD["registry"].wait_for_completion()
        target = BUILD["require_asset"](BUILD["RIDER_MESH"])
        library = BUILD["get_or_create_library"](BUILD["WEAPON_LIBRARY"])
        catalog = {str(key): value for key, value in library.get_editor_property("clips").items()}
        spear = register_spear(target)
        prop_items = [item for item in BUILD["sequences"](SPEAR)
                      if not str(item.package_name).startswith(f"{SPEAR}/Character/")]
        props = {}
        for item in prop_items:
            path = str(item.package_name).removeprefix(SPEAR + "/")
            clip = item.get_asset()
            if not clip or clip.get_play_length() <= 0:
                raise RuntimeError(f"Invalid Mega Spear prop animation {path}")
            props[f"Weapons/SpearProp/{path.removeprefix('Spear/')}"] = clip
        if not props or len(props) != len(prop_items):
            raise RuntimeError("Mega Spear prop tracks are missing or have duplicate clip IDs")
        catalog.update(spear)
        catalog.update(props)
        library.set_editor_property("clips", catalog)
        if not ASSETS.save_loaded_asset(library, False):
            raise RuntimeError("Could not save the Mega Spear animation library")
        blades = register_blades(target)
        report = {name: {key: details(clip) for key, clip in clips.items()}
                  for name, clips in {"Spear": spear, "SpearProp": props, **blades}.items()}
        unreal.log("SCALEBORN FULL WEAPON PACK IMPORT PASS")
    except Exception:
        report["error"] = traceback.format_exc()
        unreal.log_error(report["error"])
    finally:
        (SAVED / "full_weapon_packs_import.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        unreal.SystemLibrary.quit_editor()


if __name__ == "__main__":
    main()
