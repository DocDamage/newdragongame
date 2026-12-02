"""Import the seven boss rigs, authored clips, and their materials in Unreal's Python environment."""

import json
import os
from pathlib import Path
import re
import traceback

import unreal


ROOT = "/Game/Scaleborn/Bosses"
PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
INPUT = PROJECT / "Saved/BossImport"
REPORT = PROJECT / "Saved/boss_import.json"
EXTENDED_ONLY = os.environ.get("SCALEBORN_BOSS_NEW_CLIPS_ONLY") == "1"
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty


def run_import(path, folder, name, factory, options=None, refresh=False):
    package = f"{folder}/{name}"
    if not refresh and ASSETS.does_asset_exist(package):
        return unreal.load_asset(package)
    task = unreal.AssetImportTask()
    task.set_editor_properties(dict(filename=str(path), destination_path=folder, destination_name=name,
                                    automated=True, replace_existing=refresh, save=True, factory=factory))
    if options:
        task.set_editor_property("options", options)
    TOOLS.import_asset_tasks([task])
    item = unreal.load_asset(package)
    if not item:
        raise RuntimeError(f"Could not import {path} into {package}")
    return item


def import_fbx(path, folder, name, skeleton=None):
    is_clip = skeleton is not None
    ui = unreal.FbxImportUI()
    ui.set_editor_properties(dict(automated_import_should_detect_type=False, import_as_skeletal=True,
                                  mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION if is_clip else unreal.FBXImportType.FBXIT_SKELETAL_MESH,
                                  import_mesh=not is_clip, import_animations=is_clip,
                                  import_materials=False, import_textures=False, skeleton=skeleton))
    if is_clip:
        ui.anim_sequence_import_data.set_editor_properties(dict(use_default_sample_rate=False, snap_to_closest_frame_boundary=True))
    else:
        ui.set_editor_property("create_physics_asset", False)
        ui.skeletal_mesh_import_data.set_editor_property("update_skeleton_reference_pose", True)
    return run_import(path, folder, name, unreal.FbxFactory(), ui, refresh=True)


def material(name, folder):
    path = f"{folder}/{name}"
    existing = unreal.load_asset(path) if ASSETS.does_asset_exist(path) else None
    return existing or TOOLS.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())


def node(mat, kind, x, y, **props):
    result = MEL.create_material_expression(mat, getattr(unreal, f"MaterialExpression{kind}"), x, y)
    result.set_editor_properties(props)
    return result


def connect(a, b, pin, output=""):
    if not MEL.connect_material_expressions(a, output, b, pin):
        raise RuntimeError(f"Failed to connect {a} to {b}.{pin}")


def create_skin(folder, key, lookup):
    name = "MI_Boss" if not key else f"MI_Boss{key.title()}"
    mat = material(name, folder)
    MEL.delete_all_material_expressions(mat)
    if key == "wing":
        mat.set_editor_properties(dict(blend_mode=unreal.BlendMode.BLEND_MASKED, two_sided=True, opacity_mask_clip_value=.42))
    for suffix, prop in (("basecolor", MP.MP_BASE_COLOR), ("normal", MP.MP_NORMAL)):
        source = Path(lookup[key + suffix])
        tex = run_import(source, folder, f"T_{name[3:]}_{suffix}", unreal.TextureFactory())
        sampler = unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
        if suffix == "normal":
            tex.set_editor_properties(dict(compression_settings=unreal.TextureCompressionSettings.TC_NORMALMAP, srgb=False))
            ASSETS.save_loaded_asset(tex, False)
            sampler = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
        sample = node(mat, "TextureSample", -430, 0 if suffix == "basecolor" else 225, texture=tex, sampler_type=sampler)
        MEL.connect_material_property(sample, "RGB", prop)
        if key == "wing" and suffix == "basecolor":
            MEL.connect_material_property(sample, "A", MP.MP_OPACITY_MASK)
    rough = node(mat, "Constant", -300, 405, r=.55 if key != "wep" else .42)
    MEL.connect_material_property(rough, "", MP.MP_ROUGHNESS)
    MEL.recompile_material(mat)
    ASSETS.save_loaded_asset(mat, False)
    return mat


def material_key(name):
    return re.sub(r"[^a-z0-9]", "", name.lower())


def create_warning():
    mat = material("M_BossWarning", ROOT)
    mat.set_editor_properties(dict(blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True))
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    MEL.delete_all_material_expressions(mat)
    uv = node(mat, "TextureCoordinate", -890, 130)
    origin = node(mat, "Constant2Vector", -890, 275, r=.5, g=.5)
    distance = node(mat, "Distance", -702, 180)
    connect(uv, distance, "A")
    connect(origin, distance, "B")
    ring = node(mat, "SmoothStep", -510, 110, const_min=.42, const_max=.46)
    connect(distance, ring, "Value")
    edge = node(mat, "SmoothStep", -510, 270, const_min=.47, const_max=.5)
    connect(distance, edge, "Value")
    fade = node(mat, "OneMinus", -330, 270)
    connect(edge, fade, "Input")
    fill = node(mat, "Add", -330, 110, const_b=.115)
    connect(ring, fill, "A")
    alpha = node(mat, "Multiply", -140, 170)
    connect(fill, alpha, "A")
    connect(fade, alpha, "B")
    tint = node(mat, "VectorParameter", -320, -80, parameter_name="Tint", default_value=unreal.LinearColor(1.8,.2,.04,1))
    MEL.connect_material_property(tint, "RGB", MP.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(alpha, "", MP.MP_OPACITY)
    MEL.recompile_material(mat)
    ASSETS.save_loaded_asset(mat, False)


def import_body(kind, spec, folder):
    mesh = import_fbx(INPUT / kind / "Body.fbx", folder, f"SK_{kind}")
    skeleton = mesh.get_editor_property("skeleton")
    if not skeleton or not ASSETS.save_loaded_asset(skeleton, False):
        raise RuntimeError(f"Missing {kind} skeleton")
    names = {material_key(name): key.lower() for name, key in spec["surfaces"].items()}
    skins = {key: create_skin(folder, key, spec["textures"]) for key in sorted(set(names.values()))}
    slots = mesh.get_editor_property("materials")
    for slot in slots:
        name = str(slot.get_editor_property("imported_material_slot_name"))
        key = names.get(material_key(name))
        if key is None and len(skins) == 1:
            key, = skins
        if key is None:
            raise RuntimeError(f"Could not match material slot {name} on {kind}. Source slots: {names}")
        slot.set_editor_property("material_interface", skins[key])
    mesh.set_editor_property("materials", slots)
    ASSETS.save_loaded_asset(mesh, False)
    return mesh


def import_boss(kind, spec):
    folder = f"{ROOT}/{kind}"
    mesh = unreal.load_asset(f"{folder}/SK_{kind}") if EXTENDED_ONLY else import_body(kind, spec, folder)
    if not mesh:
        raise RuntimeError(f"Run a full boss import before updating {kind}'s animations")
    skeleton = mesh.get_editor_property("skeleton")

    roles = {}
    refresh = spec["extended_roles"] if EXTENDED_ONLY else spec["roles"]
    for role in spec["roles"]:
        name = f"A_{kind}_{role}"
        if role in refresh:
            clip = import_fbx(INPUT / kind / f"{role}.fbx", folder, name, skeleton)
            unreal.AnimationLibrary.set_root_motion_enabled(clip, False)
            if not ASSETS.save_loaded_asset(clip, False):
                raise RuntimeError(f"Could not save {clip.get_path_name()}")
        else:
            clip = unreal.load_asset(f"{folder}/{name}")
        if not clip or clip.get_editor_property("skeleton") != skeleton:
            raise RuntimeError(f"Incorrect source skeleton on {clip}")
        length = clip.get_editor_property("sequence_length")
        if length <= .2:
            raise RuntimeError(f"Unexpected duration for {clip}: {length}")
        roles[role] = round(length, 3)
    return {"mesh": mesh.get_path_name(), "clips": roles, "material_slots": len(mesh.get_editor_property("materials"))}


def main():
    if os.environ.get("SCALEBORN_SPIDER_BITE_ONLY") == "1":
        folder = f"{ROOT}/Spider"
        mesh = unreal.load_asset(f"{folder}/SK_Spider")
        skeleton = mesh.get_editor_property("skeleton")
        clip = import_fbx(INPUT / "Spider/Bite.fbx", folder, "A_Spider_Bite", skeleton)
        unreal.AnimationLibrary.set_root_motion_enabled(clip, False)
        assert clip.get_editor_property("skeleton") == skeleton and clip.get_play_length() > .2
        assert ASSETS.save_loaded_asset(clip, False)
        unreal.log(f"SCALEBORN SPIDER BITE IMPORT PASS {clip.get_play_length():.2f}s")
        return
    manifest = json.loads((INPUT / "manifest.json").read_text(encoding="utf-8"))
    if len(manifest) != 7:
        raise RuntimeError("Prepare the full set of seven bosses in Blender first")
    errors = {}
    bosses = {}
    try:
        if not EXTENDED_ONLY:
            create_warning()
    except Exception:
        errors["warning_material"] = traceback.format_exc()
        unreal.log_error(errors["warning_material"])
    interchange_fbx = "Interchange.FeatureFlags.Import.FBX"
    for kind, spec in manifest.items():
        # Interchange can fail to remap Vaelith's duplicate mirrored tracks on reimport.
        use_legacy = kind == "Vaelith" and EXTENDED_ONLY and unreal.SystemLibrary.get_console_variable_bool_value(interchange_fbx)
        try:
            if use_legacy:
                unreal.SystemLibrary.execute_console_command(None, f"{interchange_fbx} 0")
            bosses[kind] = import_boss(kind, spec)
        except Exception:
            errors[kind] = traceback.format_exc()
            unreal.log_error(errors[kind])
        finally:
            if use_legacy:
                unreal.SystemLibrary.execute_console_command(None, f"{interchange_fbx} 1")
        REPORT.write_text(json.dumps({"passed": len(bosses) == 7 and not errors, "bosses": bosses, "errors": errors}, indent=2),
                          encoding="utf-8")


if __name__ == "__main__":
    main()
