"""Attach known generated coast pieces in the two existing maps without rebuilding them.

Run in the full editor. Default mode audits the explicit actor labels. Set
SCALEBORN_ASSEMBLY_WRITE=1 to attach the groups and save only the affected map packages.
"""

import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
VERIFY = PROJECT / "Saved/PlanVerification"
VERIFY.mkdir(parents=True, exist_ok=True)
COMMON = runpy.run_path(str(PROJECT / "Scripts/setup_fab_locations.py"))
LEVELS, ACTORS = COMMON["LEVELS"], COMMON["ACTORS"]
WRITE = os.getenv("SCALEBORN_ASSEMBLY_WRITE") == "1"
RECEIPT = os.getenv("SCALEBORN_ASSEMBLY_RECEIPT", "")
assert not RECEIPT or re.fullmatch(r"[a-f0-9]{8}", RECEIPT), "Expected an eight-character assembly receipt ID"
LEVEL_PATH = "Scaleborn/World/Locations"
GENERATED = "ScalebornGeneratedLocation"
INN_ASSEMBLY = "Assembly.Southeast.Inn"
INN_ROOM = "ScalebornSoutheastInnMarker"
INN_FLOOR = "ScalebornSoutheastInnFloor"
GROUPS = {
    "LV_SoutheastCoast": [
        ("Assembly.Southeast.House.9010.-5600", "Shipwright", r"Shipwright \d+", False, (9010, -5600), 447),
        ("Assembly.Southeast.House.6820.-4680", "Harbor storehouse", r"Harbor storehouse \d+", False, (6820, -4680), 447),
        ("Assembly.Southeast.House.9770.-3090", "Harbor watch house", r"Harbor watch house \d+", False, (9770, -3090), 534),
        (INN_ASSEMBLY, "Harbor Inn", r"(?:Inn (?:plank floor|floor support|side wall|front wall|rear wall|"
         r"tiled roof|door header|door post|table|bench|provisions|entrance|common room)|Harbor Inn|"
         r"Sailors' hearth(?: firepit| firelight)?)(?:[ _]?\d+)?", False, (8280, -2530), 23),
        ("Assembly.Southeast.Pier", "Harbor pier", r"(?:Harbor pier decking|Harbor pier piling|Pier support|Pier cargo)(?:[ _]?\d+)?",
         True, (10880, -5010), 47),
    ],
    "LV_NortheastReach": [
        ("Assembly.Northeast.Pier", "Fjord pier", r"(?:Fjord pier decking|Fjord pier pile|Pier deck footing)(?:[ _]?\d+)?",
         True, (-17500, -9000), 28),
    ],
}


def bounds_bottom(actors):
    return min(box[0].z - box[1].z for box in (actor.get_actor_bounds(False) for actor in actors))


def pose(actor):
    return (actor.get_actor_location(), actor.get_actor_scale3d(), actor.get_actor_forward_vector(), actor.get_actor_up_vector())


def run():
    report = {"wrote_maps": WRITE, "maps": {}}
    try:
        for name, groups in GROUPS.items():
            package = f"/Game/{LEVEL_PATH}/{name}"
            source = PROJECT / "Content" / LEVEL_PATH / (name + ".umap")
            assert LEVELS.load_level(package), package
            report["maps"][name] = {}
            actors = [actor for actor in ACTORS.get_all_level_actors() if actor.actor_has_tag(GENERATED)]
            prepared = []
            role_updates = []
            assigned = set()
            for identifier, label, pattern, waterfront, xy, expected in groups:
                found = [actor for actor in actors if re.fullmatch(pattern, actor.get_actor_label().strip())]
                roots = [actor for actor in actors if actor.actor_has_tag(identifier)]
                assert len(roots) <= 1, f"Duplicate root {identifier}"
                root = roots[0] if roots else None
                if len(found) != expected:
                    report["maps"][name]["review_labels"] = sorted(actor.get_actor_label() for actor in actors
                        if any(fragment.lower() in actor.get_actor_label().lower() for fragment in ("pier", "harbor", "shipwright")))
                assert len(found) == expected, (identifier, len(found), expected)
                paths = {actor.get_path_name() for actor in found}
                assert not assigned.intersection(paths), f"Overlapping groups for {identifier}"
                assigned.update(paths)
                assert all(actor.get_attach_parent_actor() in (None, root) for actor in found), f"Conflicting parent for {identifier}"
                # Land roots use the generated structure datum from the bottom of its pieces.
                z = (565 if name == "LV_SoutheastCoast" else 600) if waterfront else bounds_bottom(found)
                if identifier == INN_ASSEMBLY:
                    room, = [actor for actor in found if actor.actor_has_tag(INN_ROOM)]
                    support, = [actor for actor in found if actor.get_actor_label() == "Inn floor support"]
                    z = room.get_actor_location().z
                    if not support.actor_has_tag(INN_FLOOR):
                        role_updates.append((support, INN_FLOOR))
                report["maps"][name][identifier] = {"pieces": len(found), "root_exists": bool(root), "datum": [*xy, z],
                                                   "attached": sum(root is not None and actor.get_attach_parent_actor() == root for actor in found),
                                                   "labels": sorted(actor.get_actor_label() for actor in found)}
                prepared.append((identifier, label, waterfront, xy, z, root, found))
            if WRITE and (role_updates or any(not root or any(actor.get_attach_parent_actor() != root for actor in found)
                                              for _, _, _, _, _, root, found in prepared)):
                backup = VERIFY / "AssemblyOriginals"
                backup.mkdir(exist_ok=True)
                fingerprint = hashlib.sha256(source.read_bytes()).hexdigest()
                shutil.copy2(source, backup / f"{name}-{fingerprint}.umap")
                for actor, role in role_updates:
                    actor.set_editor_property("tags", [*actor.tags, unreal.Name(role)])
                for identifier, label, waterfront, xy, z, root, found in prepared:
                    root = root or COMMON["assembly_root"](label + " assembly", unreal.Vector(*xy, z), identifier, waterfront)
                    for actor in found:
                        if actor.get_attach_parent_actor() != root:
                            before = pose(actor)
                            COMMON["attach_piece"](root, actor)
                            assert all((a - b).length() <= 0.01 for a, b in zip(before, pose(actor))), f"Assembly moved {actor.get_actor_label()}"
                    report["maps"][name][identifier]["root_exists"] = True
                    report["maps"][name][identifier]["attached"] = len(found)
                assert LEVELS.save_current_level(), package
        report["passed"] = True
    except Exception:
        report["error"] = traceback.format_exc()
        unreal.log_error(report["error"])
    label = "assembly_migration_applied" if WRITE else "assembly_migration_audit"
    if RECEIPT:
        label += "-" + RECEIPT
    (VERIFY / (label + ".json")).write_text(json.dumps(report, indent=2), encoding="utf-8")
    unreal.SystemLibrary.quit_editor()


run()
