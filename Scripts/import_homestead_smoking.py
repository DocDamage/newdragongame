"""Import Scarlett's smoking clip and held joint using the supplied FBX files."""

import json
from pathlib import Path
import runpy
from zipfile import ZipFile

import unreal

PROJECT = Path(__file__).resolve().parents[1]
SHARED = runpy.run_path(str(PROJECT / "Scripts/import_run_like_hell.py"))
SOURCE = PROJECT.parent / "cannabis plant"
BUILD = PROJECT / "Saved/SmokingAssetBuild"
ANIM_SOURCE = "/Game/ScalebornAnimationSources/Smoking"
MIXAMO_SOURCE = "/Game/ScalebornAnimationSources/Mixamo"
DEST = "/Game/Scaleborn/Rider/Homestead"
ASSETS = SHARED["ASSETS"]
TOOLS = SHARED["TOOLS"]
MEL = unreal.MaterialEditingLibrary
POSES = unreal.AnimPoseExtensions
SPACE = unreal.AnimPoseSpaces.WORLD
CLIPS = {
    "Mixamo": {"Equip": (12, 37), "Light": (153, 225), "HoldIdle": (281, 316),
               "Inhale": (232, 263), "Exhale": (264, 303), "Stow": (315, 361)},
    "Mannequin": {"Equip": (0, 35), "Light": (36, 82), "HoldIdle": (314, 350),
                  "Inhale": (821, 891), "Exhale": (902, 963), "Stow": (238, 300)},
}


def import_clips():
    build = SHARED["BUILD"]
    target = build["require_asset"](build["RIDER_MESH"])
    (BUILD / "SmokingMixamo.fbx").write_bytes((SOURCE / "Smoking.fbx").read_bytes())
    with ZipFile(SOURCE / "anim-ue4-smoking-01.zip") as archive:
        mannequin_fbx = archive.read("source/Anim_UE4_Smoking_01.fbx")
    for name in ("SK_SmokingUE4", "SmokingMannequin"):
        (BUILD / f"{name}.fbx").write_bytes(mannequin_fbx)
    mannequin = SHARED["import_fbx"]("SK_SmokingUE4", destination=ANIM_SOURCE, staging=BUILD.name)
    defaults = {
        "Mixamo": (build["require_asset"](f"{MIXAMO_SOURCE}/SK_MixamoReference"),
                   f"{MIXAMO_SOURCE}/RTG_MixamoScarlett"),
        "Mannequin": (mannequin, build["UE4_RETARGETER"]),
    }
    baker = runpy.run_path(str(PROJECT / "Scripts/build_motifect_combat.py"))["make_segment"]
    options = unreal.AnimPoseEvaluationOptions(optional_skeletal_mesh=target, should_retarget=False)
    results = {}
    for variant, (reference, donor) in defaults.items():
        folder = f"{ANIM_SOURCE}/Retargeted"
        take = SHARED["import_fbx"](f"Smoking{variant}", reference.get_editor_property("skeleton"),
                                    destination=ANIM_SOURCE, staging=BUILD.name)
        source_item = ASSETS.find_asset_data(take.get_path_name())
        raw = build["retarget"]("Smoking", [source_item], target, output=folder,
                                source_mesh=reference.get_path_name(), donor=donor)
        sequence = raw[str(source_item.package_name)]
        tracks = set(sequence.get_editor_property("data_model_interface").get_bone_track_names())

        for stage, (first, last) in CLIPS[variant].items():
            sample = None
            if stage == "HoldIdle":
                initial = POSES.get_anim_pose_at_time(sequence, first / 30, options)
                first_pose = {bone: POSES.get_bone_pose(initial, bone, unreal.AnimPoseSpaces.LOCAL)
                              for bone in POSES.get_bone_names(initial) if bone in tracks}
                frame = first

                def sample(pose):
                    nonlocal frame
                    alpha = max(0., (frame - (last - 8)) / 8)
                    frame += 1
                    blend = unreal.MathLibrary.t_interp_to
                    return {bone: blend(POSES.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL),
                                        start, alpha, 1.) if alpha > 0 else POSES.get_bone_pose(
                                            pose, bone, unreal.AnimPoseSpaces.LOCAL)
                            for bone, start in first_pose.items()}

            clip = baker(f"AS_Smoke_{variant}_{stage}", folder, sequence.get_name(),
                         first, last, 0, target, output=DEST, root_motion=False, should_retarget=False,
                         sample_local=sample)
            assert clip.get_editor_property("skeleton") == target.get_editor_property("skeleton")
            results[f"{variant}/{stage}"] = {"asset": clip.get_path_name(), "seconds": clip.get_play_length()}
            if stage == "Inhale":
                info = []
                for alpha in (.6, .8, 1.):
                    pose = POSES.get_anim_pose_at_time(clip, clip.get_play_length() * alpha, options)
                    points = {bone: POSES.get_bone_pose(pose, bone, SPACE).translation.to_tuple()
                              for bone in ("head", "hand_r", "index_02_r", "index_03_r", "middle_02_r", "thumb_03_r")}
                    info.append(points)
                results[f"{variant}/{stage}"]["pose"] = info
            unreal.log(f"Homestead smoking animation saved {clip.get_path_name()} ({clip.get_play_length():.2f}s)")
    (BUILD / "smoking_clips.json").write_text(json.dumps(results, indent=2))


def import_object(file, name, options=None):
    task = unreal.AssetImportTask()
    task.set_editor_properties(dict(filename=str(BUILD / file), destination_path=DEST, destination_name=name,
                                    automated=True, replace_existing=True, save=False))
    if options:
        task.set_editor_property("options", options)
    TOOLS.import_asset_tasks([task])
    result = ASSETS.load_asset(f"{DEST}/{name}")
    assert result, name
    return result


def surface(name, maps):
    path = f"{DEST}/{name}"
    material = ASSETS.load_asset(path) if ASSETS.does_asset_exist(path) else TOOLS.create_asset(
        name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(material)
    for index, (texture, channel, sampler, output) in enumerate(maps):
        node = MEL.create_material_expression(material, unreal.MaterialExpressionTextureSample, -350, index * 190)
        node.set_editor_properties(dict(texture=texture, sampler_type=sampler))
        assert MEL.connect_material_property(node, output, channel)
    MEL.recompile_material(material)
    assert ASSETS.save_loaded_asset(material)
    return material


def import_prop():
    color = import_object("JointPaperColor.jpeg", "T_CannabisJointPaper")
    normal = import_object("JointPaperNormal.jpeg", "T_CannabisJointPaperNormal")
    rough = import_object("JointPaperRoughness.jpeg", "T_CannabisJointPaperRoughness")
    fill = import_object("JointFillColor.png", "T_CannabisJointFlower")
    normal.set_editor_properties(dict(srgb=False, compression_settings=unreal.TextureCompressionSettings.TC_NORMALMAP))
    rough.set_editor_properties(dict(srgb=False, compression_settings=unreal.TextureCompressionSettings.TC_GRAYSCALE))
    for texture in (color, normal, rough, fill):
        texture.set_editor_property("max_texture_size", 512)
        assert ASSETS.save_loaded_asset(texture)
    prop_color = unreal.MaterialProperty.MP_BASE_COLOR
    sampler_color = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
    paper = surface("M_CannabisJointPaper", (
        (color, prop_color, sampler_color, "RGB"),
        (normal, unreal.MaterialProperty.MP_NORMAL, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, "RGB"),
        (rough, unreal.MaterialProperty.MP_ROUGHNESS, unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, "R"),
    ))
    flower = surface("M_CannabisJointFlower", ((fill, prop_color, sampler_color, "RGB"),))
    expected = {"RollingPaper": paper, "FilterPaper": paper, "Flower": flower}
    options = unreal.FbxImportUI()
    options.set_editor_properties(dict(automated_import_should_detect_type=False,
                                       mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH,
                                       import_materials=False, import_textures=False))
    options.static_mesh_import_data.set_editor_property("auto_generate_collision", False)
    mesh = import_object("SM_CannabisJoint.fbx", "SM_CannabisJoint", options)
    assigned = set()
    for index, slot in enumerate(mesh.get_editor_property("static_materials")):
        name = str(slot.get_editor_property("imported_material_slot_name"))
        if name not in expected:
            name = str(slot.get_editor_property("material_slot_name"))
        mesh.set_material(index, expected[name])
        assigned.add(name)
    bounds = mesh.get_bounding_box()
    assert assigned == set(expected) and 8 < bounds.max.x < 12 and abs(bounds.min.x) < .6, (assigned, bounds)
    assert ASSETS.save_loaded_asset(mesh)
    unreal.log(f"Homestead smoking prop saved {mesh.get_path_name()}")


if __name__ == "__main__":
    try:
        unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
        import_clips()
        import_prop()
    finally:
        unreal.SystemLibrary.quit_editor()
