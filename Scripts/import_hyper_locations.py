"""Install the shared Hyper assets used by Scaleborn's home and temple."""

import argparse
import json
import os
import re
import shutil
import subprocess
from pathlib import Path


PROJECT = Path(__file__).resolve().parents[1]
PACKS = (
    ("HyperFar1913831baea8V4", "FarmingSystem"),
    ("HyperBui1731c0595630V4", "BuildingSystem"),
    ("HyperLoc61641298c8d1V2", "LockSystem"),
)
DEFAULT_EDITOR = Path("C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe")


def export_vendor_rows(pack, editor, package, export_name):
    output = PROJECT / "Saved" / f"{export_name}.csv"
    source_table = pack / "Content" / f"{package}.uasset"
    if output.exists() and output.stat().st_mtime >= source_table.stat().st_mtime:
        return
    if not editor.is_file():
        raise FileNotFoundError(f"UE 5.9 command-line editor was not found at {editor}")
    workspace = PROJECT / "Saved" / export_name
    for asset in (pack / "Content").rglob("*.uasset"):
        target = workspace / "Content" / asset.relative_to(pack / "Content")
        if not target.exists():
            target.parent.mkdir(parents=True, exist_ok=True)
            try:
                os.link(asset, target)
            except OSError:
                shutil.copy2(asset, target)
    project = workspace / f"{export_name}.uproject"
    project.write_text(json.dumps({
        "FileVersion": 3, "EngineAssociation": "5.9",
        "Plugins": [{"Name": name, "Enabled": enabled}
                    for name, enabled in (("PythonScriptPlugin", True), ("CommonUI", True), ("Fab", False))],
    }), encoding="utf-8")
    config = workspace / "Config"
    config.mkdir(exist_ok=True)
    shutil.copy2(PROJECT / "Config/DefaultGameplayTags.ini", config)
    runner = workspace / "export_rows.py"
    runner.write_text(
        'from pathlib import Path\nimport unreal\n'
        f'table = unreal.load_asset("/Game/{package}")\n'
        'assert table\n'
        f'Path({str(output)!r}).write_text(unreal.DataTableFunctionLibrary.export_data_table_to_csv_string(table), encoding="utf-8")\n',
        encoding="utf-8",
    )
    subprocess.run([str(editor), str(project), "-run=pythonscript", f"-script={runner.as_posix()}",
                    "-Unattended", "-NullRHI", "-NoSound", "-NoLiveCoding"], check=True)
    assert output.is_file(), f"UE did not export {package}"


def install(vault, editor):
    packs = [vault / directory / "data" for directory, _ in PACKS]
    for pack, (_, name) in zip(packs, PACKS):
        if not (pack / f"{name}.uproject").is_file():
            raise FileNotFoundError(f"{name} was not found in {pack}")

    destination = PROJECT / "Content/Hyper"
    installed = 0
    for pack in packs:
        assets = pack / "Content/Hyper"
        for path in assets.rglob("*"):
            if not path.is_file():
                continue
            target = destination / path.relative_to(assets)
            if target.exists():
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, target)
            installed += 1

    # All three packs share a tag dictionary. Keep both package literals and
    # the project's own settings, using explicit config array additions.
    tags = set()
    for pack in packs:
        configs = [pack / "Config/DefaultGameplayTags.ini", *sorted((pack / "Config/Tags").glob("*.ini"))]
        for config in configs:
            tags.update(re.findall(r'^\s*\+?GameplayTagList=\(Tag="([^"]+)"', config.read_text(encoding="utf-8-sig"),
                                   re.MULTILINE))
    assert "Items.Equipment.Melee.Fists.Unarmed" in tags, "Missing Hyper gameplay tag dictionary"
    output = PROJECT / "Config/DefaultGameplayTags.ini"
    previous = output.read_text(encoding="utf-8-sig") if output.exists() else ""
    start, end = "; Begin Scaleborn Hyper tags", "; End Scaleborn Hyper tags"
    block = (start + "\n[/Script/GameplayTags.GameplayTagsSettings]\nImportTagsFromConfig=True\n"
             + '+GameplayTagRedirects=(OldTagName="False",NewTagName="Rarity.Common")\n'
             + "".join(f'+GameplayTagList=(Tag="{tag}",DevComment="")\n' for tag in sorted(tags))
             + end + "\n")
    if start in previous:
        previous = re.sub(re.escape(start) + ".*?" + re.escape(end) + r"\r?\n?", "", previous, flags=re.DOTALL)
    output.write_text(previous + ("\n" if previous and not previous.endswith("\n") else "") + block, encoding="utf-8")
    export_vendor_rows(packs[1], editor, "Hyper/Core/BuildingSystem/Datamodel/Datatables/DT_Buildables",
                       "HyperVendorBuildables")
    export_vendor_rows(packs[2], editor, "Hyper/Core/Inventory/Datamodel/Datatables/DT_Items",
                       "HyperVendorLockItems")
    print(f"Installed {installed} Hyper files and registered {len(tags)} gameplay tags.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vault", type=Path, default=PROJECT.parents[1] / "VaultCache")
    parser.add_argument("--editor", type=Path, default=DEFAULT_EDITOR)
    args = parser.parse_args()
    install(args.vault, args.editor)
