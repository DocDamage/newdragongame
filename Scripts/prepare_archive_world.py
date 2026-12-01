"""Stage the local fantasy architecture and monsters archives for Unreal."""

import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import subprocess
import zipfile

from prepare_world_population import prepare, prepare_glb


PROJECT = Path(__file__).resolve().parents[1]
SOURCE = Path(os.environ.get("SCALEBORN_CHARACTER_ARCHIVES", PROJECT.parent))
ARCHITECTURE = Path(os.environ.get("SCALEBORN_ARCHITECTURE_ARCHIVES", PROJECT.parent / "Architecture to add to game"))
STAGING = PROJECT / "Saved/ArchiveWorldImport"
MONSTERS = {
    "Black_orc": ("Black_Orc", "Enemies", True, {}),
    "Crimson_Eyed_hell_hou": ("Crimson_Eyed_Hellhound", "Enemies", True, {}),
    "Crimson_Eyed_hell_hou_All_Animations": ("Cinder_Hellhound", "Enemies", True, {}),
    "Desert_Titan_All_Animations": ("Desert_Titan", "Enemies", True, {}),
    "Fire_demon_hell_ho": ("Fire_Demon_Hellhound", "Enemies", True, {}),
    "Orc_Orco_All_Animations": ("Orc_Brute", "Enemies", True, {}),
    "Orc_Wieh_All_Animations": ("Orc_Wieh", "Enemies", True,
                                 {"Idle": "GatherIdle", "Lunge_Spin_Kick": "GatherStrike", "Dead": "GatherFall"}),
    "Orc_jil_All_Animations": ("Orc_Jil", "Enemies", True, {}),
    "Orc_monster": ("Orc_Monster", "Enemies", True, {}),
    "PBR_Interpret_the_All_Animations": ("Wayfarer", "Villagers", True, {}),
    "monkey_king": ("Monkey_King", "Enemies", True, {}),
    "orc_All_Animations(1)": ("Orc_Warden", "Enemies", True, {}),
    "orc_All_Animations": ("Orc_Raider", "Enemies", True, {"Idle": "GatherIdle", "Attack": "GatherStrike"}),
}


def stage_architecture():
    staging = STAGING / "Architecture"
    staging.mkdir(parents=True, exist_ok=True)
    names = set()
    for part in range(1, 4):
        filename = ARCHITECTURE / f"Fantasy_Architecture_Vol2_83_GLB_Part{part}.zip"
        with zipfile.ZipFile(filename) as archive:
            for entry in archive.infolist():
                if not re.fullmatch(r"models_glb/[A-Za-z0-9_]+\.glb", entry.filename):
                    continue
                name = PurePosixPath(entry.filename).stem
                if name in names:
                    raise ValueError(f"Duplicate architecture asset {name}")
                names.add(name)
                target = staging / f"{name}.glb"
                if not target.is_file() or target.stat().st_size != entry.file_size:
                    temporary = target.with_suffix(".part")
                    with archive.open(entry) as source, temporary.open("wb") as output:
                        shutil.copyfileobj(source, output, length=1024 * 1024)
                    temporary.replace(target)
    if len(names) != 83:
        raise ValueError(f"Expected 83 architecture assets, found {len(names)}")
    return sorted(names)


def stage_characters():
    result = {}
    with zipfile.ZipFile(SOURCE / "RPG_Monsters_And_Characters_14_GLB.zip") as archive:
        for entry in archive.infolist():
            path = PurePosixPath(entry.filename)
            if path.parent.as_posix() != "models_glb" or path.suffix != ".glb":
                continue
            if path.stem.startswith("Bibliotec"):
                name, faction, generate, aliases = "Librarian", "Villagers", True, {}
            else:
                name, faction, generate, aliases = MONSTERS[path.stem]
            if name in result:
                raise ValueError(f"Duplicate character asset {name}")
            target = STAGING / faction / f"{name}.glb"
            target.parent.mkdir(parents=True, exist_ok=True)
            if name == "Cinder_Hellhound":
                source = target.with_suffix(".source.glb")
                source.write_bytes(archive.read(entry))
                neutral = target.with_suffix(".neutral.glb")
                repair_hellhound(source, neutral)
                staged = prepare_glb(neutral.read_bytes(), target, faction)
            else:
                staged = prepare(archive, entry, target, faction, clip_aliases=aliases, generate=generate)
            result[name] = {"faction": faction, "world_ready": generate, **staged}
    if len(result) != 14:
        raise ValueError(f"Expected 14 character assets, found {len(result)}")
    return result


def repair_hellhound(source, target):
    blender = os.environ.get("SCALEBORN_BLENDER") or shutil.which("blender")
    if not blender:
        install_root = Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "Blender Foundation"
        blender = next(iter(sorted(install_root.glob("Blender */blender.exe"))), None)
    if blender is None:
        raise RuntimeError("Set SCALEBORN_BLENDER to Blender to rebuild the alternate Hellhound GLB")
    temporary = target.with_suffix(".pending.glb")
    subprocess.run([str(blender), "--background", "--factory-startup", "--python-exit-code", "1", "--python",
                    str(Path(__file__).with_name("blender_prepare_archive_hellhound.py")), "--", str(source), str(temporary)],
                   check=True)
    temporary.replace(target)


if __name__ == "__main__":
    manifest = {"architecture": stage_architecture(), "characters": stage_characters()}
    (STAGING / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print(f"Staged {len(manifest['architecture'])} architecture and {len(manifest['characters'])} character GLBs")
