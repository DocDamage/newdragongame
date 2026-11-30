"""Set up the DynamicDesertSlide pack's sand slide for Scarlett (editor, not commandlet).

1. Retargets Slide / Slide_Left / Slide_Right (UE4 mannequin) onto Scarlett's UE5 mannequin skeleton into
   /Game/Scaleborn/Animations/SandSlide as AS_SB_SandSlide[_Left|_Right].
2. Gives the Ashen Wastes landscape (/Game/JustBStudios/PostApo/Levels/PostApo) the pack's PhyMat_Sand, which is
   what Comp_Slide looks for under the character's feet.
Writes Saved/sand_slide_setup.json.
"""
import json
from pathlib import Path
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
assets = unreal.EditorAssetLibrary
PACK = "/Game/DynamicDesertSlide"
OUT = "/Game/Scaleborn/Animations/SandSlide"
RTG = "/Game/CastleTown/Demo/Characters/Mannequin_UE4/Rigs/RTG_UE4Manny_UE5Manny"
SOURCE_MESH = f"{PACK}/Mannequin/Character/Mesh/SK_Mannequin"
TARGET_MESH = "/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"
DESERT_MAP = "/Game/JustBStudios/PostApo/Levels/PostApo"
report = {}

try:
    names = {"Slide": "AS_SB_SandSlide", "Slide_Left": "AS_SB_SandSlide_Left", "Slide_Right": "AS_SB_SandSlide_Right"}
    if not all(assets.does_asset_exist(f"{OUT}/{n}") for n in names.values()):
        source = [unreal.EditorAssetLibrary.find_asset_data(f"{PACK}/Mannequin/Animations/{n}") for n in names]
        inputs = unreal.IKRetargetBatchOperationInputs(
            assets_to_retarget=source, source_mesh=unreal.load_asset(SOURCE_MESH),
            target_mesh=unreal.load_asset(TARGET_MESH), ik_retarget_asset=unreal.load_asset(RTG),
            target_path=OUT, include_referenced_assets=False)
        made = []
        for item in unreal.IKRetargetBatchOperation.run_batch_retarget_with_results(inputs):
            assert item.status == unreal.IKRetargetBatchAssetStatus.RETARGETED, f"{item.source_asset.package_name}: {item.reason}"
            clip = item.retargeted_asset.get_asset()
            base = str(item.source_asset.asset_name)
            dest = f"{OUT}/{names[base]}"
            if clip.get_path_name().split(".")[0] != dest:
                assert assets.rename_asset(clip.get_path_name().split(".")[0], dest), f"rename {base}"
            made.append(dest)
        report["retargeted"] = made
    skel = unreal.load_asset(TARGET_MESH).skeleton
    for n in names.values():
        seq = unreal.load_asset(f"{OUT}/{n}")
        assert seq and seq.get_editor_property("skeleton") == skel, f"{n} not on Scarlett's skeleton"
        seq.set_editor_property("enable_root_motion", False)
        assets.save_loaded_asset(seq, False)
    report["anims"] = list(names.values())

    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    assert les.load_level(DESERT_MAP)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    sand = unreal.load_asset(f"{PACK}/BP/Slide/PhyMat_Sand")
    lands = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.LandscapeProxy)
    for land in lands:
        land.set_editor_property("default_phys_material", sand)
    report["landscapes"] = [l.get_name() for l in lands]
    assert les.save_current_level()
    report["passed"] = True
except Exception:
    report["passed"] = False
    report["error"] = traceback.format_exc()
(project / "Saved" / "sand_slide_setup.json").write_text(json.dumps(report, indent=1), encoding="utf-8")
unreal.SystemLibrary.quit_editor()
