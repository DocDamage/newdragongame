"""Align the two Native American Village moss textures with their virtual samplers."""

from hashlib import sha256
import json
import os
from pathlib import Path
import shutil
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
VERIFICATION = PROJECT / "Saved/PlanVerification"
ASSETS = unreal.EditorAssetLibrary
MATERIALS = unreal.MaterialEditingLibrary
VILLAGE = "/Game/NativeAmericanVillage"
CASTLE = "/Game/CastleTown"
INSTANCE_SUFFIX = "/Materials/Instances/MI_RockMossy_02"
ASSIGNMENTS = {"Moss_BC": "T_Rock_01_basecolor", "Moss_ORMH": "T_Rock_01_ORMH"}
VIRTUAL_LINEAR = unreal.MaterialSamplerType.SAMPLERTYPE_VIRTUAL_LINEAR_COLOR


def backup(texture):
    package = texture.get_path_name().split(".", 1)[0]
    stem = PROJECT / "Content" / package.removeprefix("/Game/")
    originals = sorted(stem.parent.glob(stem.name + ".*"))
    assert any(path.suffix == ".uasset" for path in originals), package
    folder = VERIFICATION / "Backups/MossyRockVirtualTextures"
    folder.mkdir(parents=True, exist_ok=True)
    records = []
    for path in originals:
        digest = sha256(path.read_bytes()).hexdigest()
        destination = folder / digest / path.name
        destination.parent.mkdir(exist_ok=True)
        if not destination.exists():
            shutil.copyfile(path, destination)
        assert sha256(destination.read_bytes()).hexdigest() == digest, destination
        records.append(str(destination))
    return records


def inspect_and_repair(report):
    village = ASSETS.load_asset(VILLAGE + INSTANCE_SUFFIX)
    castle = ASSETS.load_asset(CASTLE + INSTANCE_SUFFIX)
    assert isinstance(village, unreal.MaterialInstanceConstant) and isinstance(castle, unreal.MaterialInstanceConstant)
    master = village.get_editor_property("parent")
    castle_master = castle.get_editor_property("parent")
    assert isinstance(master, unreal.Material) and isinstance(castle_master, unreal.Material)

    def sampler_types(material):
        return {
            str(node.get_editor_property("parameter_name")): node.get_editor_property("sampler_type")
            for node in MATERIALS.get_material_expressions(material)
            if isinstance(node, unreal.MaterialExpressionTextureSampleParameter)
        }

    samples = sampler_types(master)
    castle_samples = sampler_types(castle_master)
    resolved = {
        str(name): MATERIALS.get_material_instance_texture_parameter_value(village, name)
        for name in MATERIALS.get_texture_parameter_names(village)
    }
    targets = {}
    for parameter, texture_name in ASSIGNMENTS.items():
        assert samples.get(parameter) == castle_samples.get(parameter) == VIRTUAL_LINEAR, parameter
        texture = resolved[parameter]
        path = f"{VILLAGE}/Textures/Rock/{texture_name}.{texture_name}"
        assert isinstance(texture, unreal.Texture2D) and texture.get_path_name() == path
        assert {name for name, asset in resolved.items() if asset == texture} == {parameter}, path
        references = sorted(ASSETS.find_package_referencers_for_asset(path))
        assert references == [VILLAGE + INSTANCE_SUFFIX], references
        peer = MATERIALS.get_material_instance_texture_parameter_value(castle, parameter)
        default = MATERIALS.get_material_default_texture_parameter_value(master, parameter)
        assert isinstance(peer, unreal.Texture2D) and peer.get_name() == texture_name
        assert isinstance(default, unreal.Texture2D)
        assert peer.get_editor_property("virtual_texture_streaming") and default.get_editor_property("virtual_texture_streaming")
        for setting in ("srgb", "compression_settings"):
            assert peer.get_editor_property(setting) == texture.get_editor_property(setting), (parameter, setting, peer, texture)
        report["textures"][parameter] = {
            "texture": path,
            "virtual_before": texture.get_editor_property("virtual_texture_streaming"),
            "default": default.get_path_name(),
            "default_srgb": default.get_editor_property("srgb"),
            "peer": peer.get_path_name(),
            "srgb": texture.get_editor_property("srgb"),
            "references": references,
        }
        targets[parameter] = texture

    report["instance"] = village.get_path_name()
    report["meshes"] = sorted(ASSETS.find_package_referencers_for_asset(VILLAGE + INSTANCE_SUFFIX))
    if os.getenv("SCALEBORN_FIX_MOSSY_ROCK_TEXTURES") == "1":
        for parameter, texture in targets.items():
            if not report["textures"][parameter]["virtual_before"]:
                report["textures"][parameter]["backup"] = backup(texture)
        for parameter, texture in targets.items():
            row = report["textures"][parameter]
            if not row["virtual_before"]:
                texture.set_editor_property("virtual_texture_streaming", True)
                assert ASSETS.save_loaded_asset(texture, only_if_is_dirty=True), texture
            row["virtual_after"] = texture.get_editor_property("virtual_texture_streaming")
            assert row["virtual_after"], texture


report = {"passed": False, "textures": {}}
try:
    inspect_and_repair(report)
    report["passed"] = True
except Exception:
    report["error"] = traceback.format_exc()
    unreal.log_error(report["error"])
finally:
    VERIFICATION.mkdir(parents=True, exist_ok=True)
    (VERIFICATION / "mossy_rock_texture_streaming.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
