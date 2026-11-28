"""Import selected Paragon Manny FBXs and bake Scarlett's combat clips."""

import os
import runpy
from pathlib import Path
from zipfile import ZipFile

import unreal


combat = runpy.run_path(str(Path(__file__).with_name("build_motifect_combat.py")))
library = combat["library_tools"]
source_folder = f"{library['OUTPUT']}/Fab/ParagonSource"
output_folder = f"{library['OUTPUT']}/Fab/Paragon"
prefix = "Fab/Paragon/"

# Archive member, inclusive 30 FPS frames, and whether to use ground root motion.
CLIPS = (
    ("CountessQuick", "CountessManny/Attack/Primary_Attack_A_Fast_V1.FBX", 0, 18, True),
    ("CountessBackhand", "CountessManny/Attack/Primary_Attack_B_Normal.FBX", 0, 23, True),
    ("CountessAir", "CountessManny/Attack/Attack_Melee_Air.FBX", 0, 20, False),
    ("CrunchCross", "CrunchManny/Ability/Ability_DashingCross.FBX", 2, 21, True),
    ("CrunchUppercut", "CrunchManny/Ability/Ability_Uppercut.FBX", 2, 20, True),
)


def import_clip(file, skeleton):
    task = unreal.AssetImportTask()
    task.set_editor_properties(dict(filename=str(file), destination_path=source_folder,
                                    destination_name=file.stem, automated=True, replace_existing=False, save=True))
    options = unreal.FbxImportUI()
    options.set_editor_properties(dict(
        automated_import_should_detect_type=False, mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION,
        import_as_skeletal=True, import_mesh=False, import_animations=True,
        import_materials=False, import_textures=False, skeleton=skeleton,
    ))
    options.anim_sequence_import_data.set_editor_property("use_default_sample_rate", True)
    task.set_editor_property("options", options)
    library["asset_tools"].import_asset_tasks([task])
    clip = next((item for item in task.get_objects() if isinstance(item, unreal.AnimSequence)), None)
    if not clip or clip.get_editor_property("skeleton") != skeleton:
        raise RuntimeError(f"Could not import {file.name} on Scarlett's skeleton")


def main():
    mesh = library["require_asset"](library["RIDER_MESH"])
    skeleton = mesh.get_editor_property("skeleton")
    assets = library["assets"]
    missing = [(name, member) for name, member, _, _, _ in CLIPS if not assets.does_asset_exist(f"{source_folder}/{name}")]
    if missing:
        project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
        default_archive = project.parent / "paragonanimationsretargetedtomanny.zip"
        archive = Path(os.environ.get("SCALEBORN_PARAGON_ARCHIVE", str(default_archive)))
        folder = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "ParagonFBX"
        folder.mkdir(parents=True, exist_ok=True)
        unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
        with ZipFile(archive) as bundle:
            for name, member in missing:
                file = folder / f"{name}.fbx"
                file.write_bytes(bundle.read(f"ParagonAnimationsRetargetedToManny/{member}"))
                import_clip(file, skeleton)

    clips = {}
    for name, _, start, end, root_motion in CLIPS:
        clips[prefix + name] = combat["make_segment"](
            name, source_folder, name, start, end, 0.0, mesh,
            output=output_folder, root_motion=root_motion, should_retarget=False, animated_feet=True,
        )
    combat["register_segments"](clips)
    for name, clip in clips.items():
        unreal.log(f"PARAGON COMBAT CLIP {name} {clip.get_play_length():.3f}s")


if __name__ == "__main__":
    main()
