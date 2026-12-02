"""Preview or apply world layout offsets exported from the Scaleborn World Map Editor.

Usage:
  python Scripts/apply_world_map_layout.py path/to/scaleborn_layout_plan.json
  python Scripts/apply_world_map_layout.py path/to/scaleborn_layout_plan.json --apply
"""
import argparse
import json
import re
from pathlib import Path

FAB_REGIONS_CPP = Path(__file__).resolve().parents[1] / "Source" / "Scaleborn" / "ScalebornFabRegions.cpp"

# Current base transforms in AScalebornFabRegions::BeginPlay()
REGION_PATTERNS = {
    "VolcanoLand": re.compile(
        r'(\{\s*TEXT\("VolcanoLand"\),\s*[^,]+,\s*)FTransform\([^;]+?\)(,\s*\{[^}]+\})'
    ),
    "DragonCave": re.compile(
        r'(\{\s*TEXT\("DragonCave"\),\s*[^,]+,\s*)FTransform\([^;]+?\)(,\s*\{[^}]+\})'
    ),
    "PostApocalypticDesert": re.compile(
        r'(\{\s*TEXT\("PostApocalypticDesert"\),\s*[^,]+,\s*)FTransform\([^;]+?\)(,\s*\{[^}]+\})'
    ),
    "MedievalKingdom": re.compile(
        r'(\{\s*TEXT\("MedievalKingdom"\),\s*[^,]+,\s*)FTransform\([^;]+?\)(,\s*\{[^}]+\})'
    ),
    "NativeAmericanVillage": re.compile(
        r'(\{\s*TEXT\("NativeAmericanVillage"\),\s*[^,]+,\s*)FTransform\([^;]+?\)(,\s*\{[^}]+\})'
    ),
    "SoutheastCoast": re.compile(
        r'(Regions\.Add\(\{\s*TEXT\("SoutheastCoast"\),\s*[^,]+,\s*)FTransform\([^)]+\)\)(,\s*\{[^}]+\})'
    ),
    "NortheastReach": re.compile(
        r'(Regions\.Add\(\{\s*TEXT\("NortheastReach"\),\s*[^,]+,\s*)FTransform\([^)]+\)\)(,\s*\{[^}]+\})'
    ),
}

BASE_POSITIONS = {
    "VolcanoLand": (562000.0, 275000.0, 7800.0, 0.30),
    "DragonCave": (154550.0, -192.0, 7260.0, 0.55),
    "PostApocalypticDesert": (0.0, 116500.0, 1050.0, 1.0),
    "MedievalKingdom": (-118000.0, 0.0, 1300.0, 0.62),
    "NativeAmericanVillage": (0.0, -105000.0, 500.0, 1.0),
    "SoutheastCoast": (-172000.0, 192000.0, 0.0, 1.0),
    "NortheastReach": (248000.0, 233000.0, 0.0, 1.0),
}


def main():
    parser = argparse.ArgumentParser(description="Preview or apply Scaleborn world layout deltas.")
    parser.add_argument("layout_json", type=Path, help="Path to scaleborn_layout_plan.json")
    parser.add_argument("--apply", action="store_true", help="Write updated FTransform values to ScalebornFabRegions.cpp")
    args = parser.parse_args()

    plan = json.loads(args.layout_json.read_text(encoding="utf-8"))
    cpp_text = FAB_REGIONS_CPP.read_text(encoding="utf-8")

    updates = {}
    for reg in plan.get("regions_baseline", []):
        reg_id = reg["id"]
        dx, dy = reg["delta_unreal_xy_cm"]
        rot = reg.get("rotation_deg", 0.0)
        sx, sy = reg.get("scale", [1.0, 1.0])
        if dx == 0 and dy == 0 and rot == 0 and sx == 1.0 and sy == 1.0:
            continue
        if reg_id not in BASE_POSITIONS:
            print(f"[note] {reg_id}: delta=({dx:+.0f}, {dy:+.0f}) cm, rot={rot:.1f} deg (custom/non-streamed region)")
            continue
        bx, by, bz, bscale = BASE_POSITIONS[reg_id]
        nx, ny = round(bx + dx), round(by + dy)
        avg_scale = round(bscale * ((sx + sy) / 2.0), 3)
        updates[reg_id] = (nx, ny, bz, rot, avg_scale)
        print(f"{reg_id:24s} -> FVector({nx}, {ny}, {int(bz)}), Yaw={rot:.1f} deg, Scale={avg_scale}")

    for piece in plan.get("pieces", []):
        dx, dy = piece["delta_unreal_xy_cm"]
        rot = piece.get("rotation_deg", 0.0)
        sx, sy = piece.get("scale", [1.0, 1.0])
        for reg_id in piece.get("regions", []):
            if reg_id in updates:
                continue
            if reg_id not in BASE_POSITIONS:
                print(f"[note] {reg_id} ({piece['name']}): delta=({dx:+.0f}, {dy:+.0f}) cm, rot={rot:.1f} deg (not streamed via AScalebornFabRegions)")
                continue
            bx, by, bz, bscale = BASE_POSITIONS[reg_id]
            nx, ny = round(bx + dx), round(by + dy)
            avg_scale = round(bscale * ((sx + sy) / 2.0), 3)
            updates[reg_id] = (nx, ny, bz, rot, avg_scale)
            print(f"{reg_id:24s} -> FVector({nx}, {ny}, {int(bz)}), Yaw={rot:.1f} deg, Scale={avg_scale}")

    if plan.get("annotations"):
        print("\nAnnotations:")
        for note in plan["annotations"]:
            print(f"  - {note['text']} at Unreal (X={note['x']}, Y={note['y']})")

    if not args.apply:
        print("\nDry run complete. Re-run with --apply to update ScalebornFabRegions.cpp.")
        return

    updated_text = cpp_text
    for reg_id, (nx, ny, bz, rot, avg_scale) in updates.items():
        pat = REGION_PATTERNS.get(reg_id)
        if not pat:
            continue
        new_transform = f"FTransform(FRotator(0.0, {rot:.1f}, 0.0), FVector({nx}, {ny}, {int(bz)}), FVector({avg_scale}))"
        updated_text, count = pat.subn(rf"\g<1>{new_transform}\g<2>", updated_text, count=1)
        if count == 0:
            print(f"[warn] Could not match {reg_id} in {FAB_REGIONS_CPP}")

    FAB_REGIONS_CPP.write_text(updated_text, encoding="utf-8")
    print(f"\nUpdated {FAB_REGIONS_CPP}")


if __name__ == "__main__":
    main()
