# Scaleborn

This is the source checkout for the Unreal Engine 5.9 project. Open `Scaleborn.uproject` after restoring the project's `Content/` directory and installing the external plugins listed in the project file. Vendor Unreal assets, source art, installed vendor plugins, and build outputs are local dependencies.

The locally installed CMC Plus version needs integer casts for one Unreal 5.9 log-format check. After installing that version in the project's `Plugins/` directory, run `python Scripts/patch_cmc_plus.py` before building.

`Scripts/` contains the project's import, build, map setup, and playtest tools. The Mixamo and mocap import scripts read the `new animations` folder next to the project directory. Run the Unreal asset scripts from the editor's Python environment.

## Scarlett loadout dependencies

Restore the base project content before importing the new loadouts. Run Blender from the Unreal project directory with Scripts/prepare_rider_loadout.py, then run Scripts/import_rider_loadout.py and Scripts/import_firearm_locomotion.py in Unreal's editor Python environment. The scripts use the downloaded Fab packs under VaultCache/FabLibrary two directories above the project.

The checked-in weapon animation catalog stores references to the locally retargeted clips. The original dairy cow mesh and its materials ship with this checkout.

## Siege equipment and Shattered Oath

Run Scripts/prepare_siege_equipment.py in Blender from the project directory, then rerun Scripts/import_rider_loadout.py and Scripts/import_firearm_locomotion.py in Unreal. Use the downloaded weapon, ballista, and firearm-motion packs from the local Fab cache.

Use Hyphen to equip the dagger, Slash for staffs, and Zero for hammers. Use 4 to cycle dagger or staff models. With a hammer equipped, Shift+4 cycles hammer models and 4 cycles attack animations.

Scarlett starts with the Shattered Oath hilt. Equip it with O. The fifth shard restores the sword, and the game saves quest progress in the local Shattered Oath save slot.

The gate stays sealed until its world boss is defeated. Each boss has at least 49 clips, with 52 each for the Abyssal Reaper, Vaelith, and the Infernal Dragon Demon. The bosses challenge Scarlett when she approaches, taunt after she evades their attacks, and gesture through new lines when they enrage. The Demonic Spider communicates through body language and captions.

Four-hit combos have a separate ground warning for each hit. After enrage, each boss adds a phase-only strike and can unleash a two-stage super at low health. Long recoveries give Scarlett a chance to punish the combo or super. The Abyssal Reaper, Vaelith, and the Infernal Dragon Demon can also take off, dive into a marked landing zone, and recover on the ground if the arena gives them a clear flight path.

| Boss | Encounter | Shattered Oath gate |
| --- | --- | --- |
| Abyssal Reaper | Pirate Beach wreck | Oath.Wreck |
| Demonic Spider | Dragon Cave | Oath.Cave |
| Bloodfrost Revenant | Medieval Kingdom keep | Oath.Keep |
| Ammit’s Bloodline | Desert pass | Oath.Desert |
| Infernal Dragon Demon | VolcanoLand | Oath.Volcano |
| Abyssal Empress | Pirate Beach ridge | Optional encounter |
| Vaelith, Celestial Sentinel | Village approach | Optional encounter |

Run `Scripts/prepare_boss_animations.py` in Blender from the project directory with the seven original Fab packs in the local cache. Run `Scripts/import_boss_animations.py` in Unreal’s editor Python environment to create the boss meshes, materials, and animations.

Set `SCALEBORN_BOSS_NEW_CLIPS_ONLY=1` for both scripts to update the latest animation set on already imported boss rigs. Set `SCALEBORN_BOSS_TEST_EXTENDED=1` when running `Scripts/test_world_bosses.py` to exercise the new encounter sequences in Play In Editor.
