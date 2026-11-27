"""Build Scarlett's Warrax and archery clips. Mount BowAnimationPack in the staging project."""

import runpy
from pathlib import Path


combat = runpy.run_path(str(Path(__file__).with_name("build_motifect_combat.py")))
library = combat["library_tools"]
warrax = "/Game/Close_Combat_Bundle/Warrax_Pack/Animations"
archery = "/Game/BowAnimationPack/Anim"

# Inclusive cuts at 30 FPS. Locomotion uses CharacterMovement, so those cuts are in-place.
AXE = (
    ("Chop", "Triple_Combo_Attack_First", 13, 50, 0.48, True),
    ("FollowThrough", "Triple_Combo_Attack_Second", 14, 57, 0.42, True),
    ("Finisher", "Triple_Combo_Attack_Third", 6, 39, 0.35, True),
    ("Heavy", "Strong_Attack_First", 24, 62, 0.45, True),
    ("DodgeForward", "Dodge_F", 0, 20, 0.80, True),
    ("DodgeBack", "Dodge_B", 0, 20, 0.80, True),
    ("Idle", "Idle", 0, 100, 0, False),
    ("Walk", "Walk_F", 0, 33, 0, False),
    ("Run", "Run_F", 0, 24, 0, False),
)
BOW = (
    ("Ready", "idle_Ready", 0, 300),
    ("Draw", "Fire_Fast", 9, 18),
    ("Release", "Fire_Fast", 0, 10),
    ("Walk", "Walk_Fwd", 0, 65),
    ("Run", "Jog_Fwd", 0, 50),
)


def main():
    mesh = library["require_asset"](library["RIDER_MESH"])
    bake = combat["make_segment"]
    clips = {library["WARRAX_PREFIX"] + name: bake(
        name, warrax, "AS_Warrax_" + source, start, end, travel, mesh,
        output=library["WARRAX_FOLDER"], root_motion=root_motion)
        for name, source, start, end, travel, root_motion in AXE}
    clips.update({library["ARCHERY_PREFIX"] + name: bake(
        name, archery, "Anim_BOW_" + source, start, end, 0, mesh,
        output=library["ARCHERY_FOLDER"], root_motion=False)
        for name, source, start, end in BOW})
    combat["register_segments"](clips, library["WEAPON_LIBRARY"])


if __name__ == "__main__":
    main()
