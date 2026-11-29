# Scaleborn

This is the source checkout for the Unreal Engine 5.9 project. Open `Scaleborn.uproject` after restoring the project's `Content/` directory and installing the external plugins listed in the project file. Vendor Unreal assets, source art, installed vendor plugins, and build outputs are local dependencies.

The locally installed CMC Plus version needs integer casts for one Unreal 5.9 log-format check. After installing that version in the project's `Plugins/` directory, run `python Scripts/patch_cmc_plus.py` before building.

`Scripts/` contains the project's import, build, map setup, and playtest tools. The Mixamo and mocap import scripts read the `new animations` folder next to the project directory. Run the Unreal asset scripts from the editor's Python environment.

## Scarlett loadout dependencies

Restore the base project content before importing the new loadouts. Run Blender from the Unreal project directory with Scripts/prepare_rider_loadout.py, then run Scripts/import_rider_loadout.py and Scripts/import_firearm_locomotion.py in Unreal's editor Python environment. The scripts use the downloaded Fab packs under VaultCache/FabLibrary two directories above the project.

The checked-in weapon animation catalog stores references to the locally retargeted clips. The original dairy cow mesh and its materials ship with this checkout.
