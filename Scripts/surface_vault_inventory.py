"""Inventory the owned Fab surface sources and their recorded Unreal imports."""

import argparse
import hashlib
import json
import os
import re
import struct
from pathlib import Path


VAULT = Path(os.environ.get("SCALEBORN_SURFACE_VAULT", "F:/dev/VaultCache/FabLibrary"))
PROJECT = Path(__file__).resolve().parents[1]
SOURCE_PACKAGE = "Scaleborn/World/ReferenceCoast/SurfacePilot/Source"
SURFACE_SETS = {
    "BeachSand": ("Beach_Sand-bd3d015b", "vletdha", "Fine detail and roughness for dry and wet Pirate Beach sand"),
    "LavaStone": ("Lava_Stone_Ripple-36e7d299", "tbhofjmr", "Cooled volcanic rock"),
    "LavaSand": ("Icelandic_Fine_Lava_Sand-a7d593ce", "smtrcjdp", "Loose volcanic sand"),
    "CoalAsh": ("Coal_Ash-83550d6e", "rmqltsp0", "Low volcanic ash deposits"),
    "BurntFirewood": ("Burnt_Firewood_Pack-06a51e44", "tkvmbanva", "Cold charred firewood beside the route"),
    "BurntGrass": ("Burnt_Grass-3a6ff6b4", "smkpiwn", "Ground-projected scorched grass patches"),
    "BurntForestFloor": ("Burnt_Forest_Floor-eeac3ab1", "tijmbf3xa", "Burned woodland soil and gravel shoulders"),
    "GravelRoad": ("Gravel_Road-d253a4f4", "vgxidjt", "Walkable graded gravel route"),
}
MAP_FILE = re.compile(r"_(\d+K)_([A-Za-z0-9]+)\.(jpg|jpeg|exr)$", re.IGNORECASE)
MODEL_EXTENSIONS = {".fbx", ".obj", ".gltf", ".glb", ".blend"}


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def one(paths, description):
    found = list(paths)
    if len(found) != 1:
        raise RuntimeError(f"Expected one {description}, found {len(found)}")
    return found[0]


def source_files(vault=VAULT):
    """Select the established high-quality inputs for the Unreal import."""
    sources = {}
    for category, (folder, identifier, _) in SURFACE_SETS.items():
        parent = "fbx" if category == "BurntFirewood" else "texture-set"
        high = vault / folder / parent / "high"
        metadata = one(high.glob(f"*/{identifier}.json"), f"source manifest under {high}")
        data = read_json(metadata)
        if data["id"] != identifier:
            raise RuntimeError(f"Unexpected source identifier in {metadata}")
        tags = {entry["key"]: entry["value"] for entry in data.get("meta", ())}
        roles = ("BaseColor", "Normal", "Roughness", "Opacity") if category == "BurntGrass" else (
            "BaseColor", "Normal", "Roughness")
        source = {
            "metadata": str(metadata), "id": identifier, "name": data["name"], "categories": data["categories"],
            "scan_area": tags.get("scanArea"), "height": tags.get("height"),
            "maps": {role: str(one(metadata.parent.glob(f"*_4K_{role}.jpg"), f"{role} map under {metadata.parent}"))
                     for role in roles},
        }
        if category == "BurntFirewood":
            source["geometry"] = str(one(metadata.parent.glob("*.fbx"), f"firewood FBX under {metadata.parent}"))
        sources[category] = source
    return sources


def exr_data_window_size(path):
    # Read only the header prefix. The source maps are single-part EXR images.
    with path.open("rb") as handle:
        header = handle.read(64 * 1024)
    if len(header) < 8 or header[:4] != b"\x76\x2f\x31\x01":
        raise RuntimeError(f"Invalid OpenEXR header in {path}")
    version = struct.unpack_from("<I", header, 4)[0]
    if version & 0xff != 2 or version & 0x1000:
        raise RuntimeError(f"Unsupported OpenEXR version or multipart source in {path}")
    cursor = 8
    while cursor < len(header) and header[cursor]:
        name_end = header.find(b"\x00", cursor)
        type_end = header.find(b"\x00", name_end + 1) if name_end >= 0 else -1
        if type_end < 0 or type_end + 5 > len(header):
            break
        length = struct.unpack_from("<I", header, type_end + 1)[0]
        value = type_end + 5
        if value + length > len(header):
            break
        if header[cursor:name_end] == b"dataWindow":
            if header[name_end + 1:type_end] != b"box2i" or length != 16:
                break
            xmin, ymin, xmax, ymax = struct.unpack_from("<iiii", header, value)
            if xmax >= xmin and ymax >= ymin:
                return [xmax - xmin + 1, ymax - ymin + 1]
            break
        cursor = value + length
    raise RuntimeError(f"Missing or invalid OpenEXR data window in {path}")


def texture_files(files, metadata, selected):
    from PIL import Image

    scan_maps = metadata.get("maps", ())
    for path in files:
        match = MAP_FILE.search(path.name)
        if not match:
            continue
        resolution_label, role, extension = match.groups()
        byte_count = path.stat().st_size
        entries = [entry for entry in scan_maps if role.casefold() in (
            entry.get("name", "").casefold(), entry.get("type", "").casefold())]
        mime = "image/x-exr" if extension.casefold() == "exr" else "image/jpeg"
        matching = [entry for entry in entries if entry.get("mimeType") == mime
                    and entry.get("contentLength") == byte_count]
        if extension.casefold() == "exr":
            size, size_evidence = exr_data_window_size(path), "OpenEXR data window"
        else:
            with Image.open(path) as image:
                size, size_evidence = list(image.size), "image header"
        yield {
            "role": role, "path": str(path), "bytes": byte_count, "filename_tier": resolution_label,
            "pixels": size, "resolution_evidence": size_evidence, "used_as_import_input": str(path) in selected,
            "metadata_color_spaces": sorted({entry["colorSpace"].casefold() for entry in matching or entries
                                             if entry.get("colorSpace")}),
        }


def installed_package(project, object_path):
    package, separator, _ = object_path.partition(".")
    if not separator or not package.startswith("/Game/") or ".." in package.split("/"):
        raise RuntimeError(f"Invalid project asset path {object_path}")
    file = (project / "Content" / package.removeprefix("/Game/")).with_suffix(".uasset")
    return {"object_path": object_path, "file": str(file), "bytes": file.stat().st_size}


def inventory(project, vault, build_receipt):
    receipt_bytes = build_receipt.read_bytes()
    receipt = json.loads(receipt_bytes)
    sources = source_files(vault)
    if receipt.get("passed") is not True or receipt.get("vault_sources") != sources:
        raise RuntimeError("The passing bake receipt does not describe these exact source paths")
    assets = {}
    for category, source in sources.items():
        folder, _, use = SURFACE_SETS[category]
        cache = vault / folder
        scan_path = Path(source["metadata"])
        scan = read_json(scan_path)
        listing_path = scan_path.parent.parent / "metadata"
        listing_data = read_json(listing_path)
        listing = listing_data["listing"]
        if not listing_data.get("isQuixel") or listing["title"] != source["name"]:
            raise RuntimeError(f"Fab listing does not match {scan_path}")
        files = sorted(path for path in cache.rglob("*") if path.is_file())
        installed = receipt["imported_source_textures"][category]
        if set(installed) != set(source["maps"]):
            raise RuntimeError(f"Bake receipt has a different map set for {category}")
        own_models = [str(path) for path in files if path.suffix.casefold() in MODEL_EXTENSIONS]
        local_models = project / "Content" / SOURCE_PACKAGE / category
        imported_models = sorted(path for path in local_models.glob("*.uasset") if path.stem.startswith("Aset_"))
        props = receipt["volcanic_dressing"]["props"]
        geometry_uses = [item for item in props if item["source_mesh"].startswith(f"/Game/{SOURCE_PACKAGE}/{category}/")]
        license_files = [str(path) for path in files if re.search(r"licen[cs]e|attribution", path.name, re.IGNORECASE)]
        tags = {item["key"]: item["value"] for item in scan.get("meta", ())}
        assets[category] = {
            "intended_use": use, "scan_id": source["id"], "scan_name": source["name"],
            "scan_metadata": str(scan_path), "fab_metadata": str(listing_path),
            "fab_listing_id": listing["uid"], "publisher": listing["user"]["sellerName"],
            "license_files_supplied": license_files,
            "license_evidence": "included file" if license_files else "no license file present in downloaded cache",
            "source_dimensions": {key: tags[key] for key in ("scanArea", "length", "width", "height", "texelDensity")
                                  if key in tags},
            "chosen_inputs": source["maps"], "available_maps": list(texture_files(files, scan, source["maps"].values())),
            "chosen_input_packing": "individual Base Color, Normal, Roughness and optional Opacity files",
            "source_normal_export_inverted": listing_data.get("invertedNormal"),
            "source_normal_y_convention": None,
            "installed_texture_packages": {role: installed_package(project, path) for role, path in installed.items()},
            "source_models": own_models, "installed_source_model_files": [str(path) for path in imported_models],
            "baked_source_model_placements": geometry_uses,
        }
    return {"vault_root": str(vault), "build_receipt": str(build_receipt),
            "build_receipt_sha256": hashlib.sha256(receipt_bytes).hexdigest(), "surface_sets": assets}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vault", type=Path, default=VAULT)
    parser.add_argument("--build-receipt", type=Path, default=PROJECT / "Saved/PlanVerification/surface_pilot_build.json")
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    report = inventory(PROJECT, args.vault.resolve(strict=True), args.build_receipt.resolve(strict=True))
    with args.output.open("x", encoding="utf-8") as output:
        json.dump(report, output, indent=2)
        output.write("\n")


if __name__ == "__main__":
    main()
