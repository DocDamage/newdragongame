# Scaleborn

This is the source checkout for the Unreal Engine 5.9 project. Open `Scaleborn.uproject` after restoring the project's `Content/` directory and installing the external plugins listed in the project file. Unreal assets, source art, installed vendor plugins, and build outputs are local dependencies.

The locally installed CMC Plus version needs integer casts for one Unreal 5.9 log-format check. After installing that version in the project's `Plugins/` directory, run `python Scripts/patch_cmc_plus.py` before building.

`Scripts/` contains the project's import, build, map setup, and playtest tools. The Mixamo and mocap import scripts read the `new animations` folder next to the project directory. Run the Unreal asset scripts from the editor's Python environment.
