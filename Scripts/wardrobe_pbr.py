"""Read the material factors of the two locally verified glTF outfits."""

import json
from pathlib import Path
from shutil import copyfile
import struct


VERIFIED_OUTFITS = {
    "PlateArmor": "regular armor set/free_female_armor_2.glb",
    "VikingSet": "viking armor set/viking.glb",
}

ROYAL_DRESS_MAPS = {
    "base": "Dress_Linker_Royal_Bzone.jpg",
    "normal": "Dress_Linker_Royal_Bzone_Normal.jpg",
    "roughness": "Dress_Linker_Royal_Bzone_Roughness.jpg",
    "metallic": "Dress_Linker_Royal_Bzone_Metallic.jpg",
}


def royal_dress_material(source, output, slot):
    """Resolve the four external FBX textures within the delivered dress folder."""
    source_dir = Path(source).parent.resolve()
    candidates = {}
    for raster in source_dir.rglob("*.jpg"):
        if raster.is_file() and raster.resolve().is_relative_to(source_dir):
            candidates.setdefault(raster.name.casefold(), []).append(raster)
    found = {role: candidates.get(name.casefold(), []) for role, name in ROYAL_DRESS_MAPS.items()}
    unresolved = [f"{role} ({name}, {len(found[role])} matches)"
                  for role, name in ROYAL_DRESS_MAPS.items() if len(found[role]) != 1]
    if unresolved:
        print(f"SCALEBORN ARMOR SOURCE INCOMPLETE RoyalDress slot {slot} in {source_dir}. "
              f"Expected one source file per map. {', '.join(unresolved)}. Using existing fitted material colors.")
        return {}

    import bpy
    import numpy as np

    paths = {role: matches[0] for role, matches in found.items()}
    images = []
    try:
        for role in ("base", "normal"):
            with paths[role].open("rb") as source_map:
                if source_map.read(2) != b"\xff\xd8":
                    raise ValueError(f"{paths[role].name} is not a JPEG image")
        dimensions = None
        for role, channel in (("roughness", 1), ("metallic", 2)):
            image = bpy.data.images.load(str(paths[role]), check_existing=False)
            images.append(image)
            image.colorspace_settings.name = "Non-Color"
            width, height = image.size
            if not width or not height or image.channels != 4:
                raise ValueError(f"{paths[role].name} has no readable RGBA pixels")
            if dimensions is None:
                dimensions = (width, height)
                pixels = np.ones((width * height, 4), dtype=np.float32)
                scratch = np.empty_like(pixels)
            elif (width, height) != dimensions:
                raise ValueError("Roughness and metallic maps must have the same dimensions for packing")
            image.pixels.foreach_get(scratch.reshape(-1))
            if not np.isfinite(scratch).all() or any(
                np.max(np.abs(scratch[:, color] - scratch[:, 0])) > 2 / 255 for color in (1, 2)
            ):
                raise ValueError(f"{paths[role].name} is not a grayscale scalar map")
            pixels[:, channel] = scratch[:, 0]

        packed = bpy.data.images.new(slot + "_ORM", *dimensions, alpha=False)
        images.append(packed)
        packed.colorspace_settings.name = "Non-Color"
        packed.pixels.foreach_set(pixels.reshape(-1))
        packed.file_format = "PNG"
        packed_path = Path(output) / (slot + "_orm.png")
        packed.filepath_raw = str(packed_path)
        packed.save()
        result = {"orm": packed_path.name}
        for role in ("base", "normal"):
            target = Path(output) / (slot + "_" + role + ".jpg")
            copyfile(paths[role], target)
            result[role] = target.name
    except (ValueError, RuntimeError, OSError) as error:
        print(f"SCALEBORN ARMOR SOURCE INVALID RoyalDress slot {slot}. {error}. Using existing fitted material colors.")
        return {}
    finally:
        for image in images:
            bpy.data.images.remove(image)

    return {**result, "color": (1.0, 1.0, 1.0), "flip_green": True,
            "source_pbr": {"metallic_factor": 1.0, "roughness_factor": 1.0, "occlusion_strength": 0.0,
                           "alpha_mode": "OPAQUE", "alpha_clip": .5}}


def material_policies(asset_root, outfit):
    source = Path(asset_root) / VERIFIED_OUTFITS[outfit]
    with source.open("rb") as stream:
        magic, version, _ = struct.unpack("<4sII", stream.read(12))
        length, chunk_type = struct.unpack("<II", stream.read(8))
        if magic != b"glTF" or version != 2 or chunk_type != 0x4E4F534A:
            raise ValueError(f"{source.name} has no glTF 2 material document")
        document = json.loads(stream.read(length))
    result = {}
    for item in document["materials"]:
        name = item["name"]
        packed = item["pbrMetallicRoughness"]
        occlusion = item.get("occlusionTexture")
        shared_map = occlusion and occlusion["index"] == packed["metallicRoughnessTexture"]["index"]
        result[name] = {"metallic_factor": packed.get("metallicFactor", 1.0),
                        "roughness_factor": packed.get("roughnessFactor", 1.0),
                        "occlusion_strength": occlusion.get("strength", 1.0) if shared_map else 0.0,
                        "alpha_mode": item.get("alphaMode", "OPAQUE"), "alpha_clip": item.get("alphaCutoff", .5)}
    return result
