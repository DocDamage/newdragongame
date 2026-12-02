"""Keep the route alive and record its effective settings before the CSV window."""

from pathlib import Path
import runpy

import unreal


project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
module = runpy.run_path(str(project / "Scripts/record_pilot_route.py"))
scope = module["step"].__globals__
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
keys = (
    "r.ScreenPercentage", "r.SecondaryScreenPercentage.GameViewport", "r.DynamicRes.OperationMode",
    "r.VSync", "t.MaxFPS", "r.TextureStreaming", "r.Streaming.PoolSize",
    "sg.ViewDistanceQuality", "sg.ShadowQuality", "sg.TextureQuality",
    "sg.GlobalIlluminationQuality", "sg.EffectsQuality", "sg.ResolutionQuality",
    "scaleborn.World.RegionColorGrading", "scaleborn.ReferenceCoast.SurfacePilot",
)


def record_setup(_):
    if scope["REPORT"].get("stage") != "waiting_for_region":
        return
    world = editor.get_game_world()
    player = unreal.GameplayStatics.get_player_controller(world, 0) if world else None
    if not player:
        return
    capture = {
        "engine": unreal.SystemLibrary.get_engine_version(),
        "viewport_size_px": player.get_viewport_size(),
        "cvars": {key: unreal.SystemLibrary.get_console_variable_string_value(key) for key in keys},
    }
    scope["REPORT"]["profile_setup"] = capture
    unreal.unregister_slate_post_tick_callback(handle)


handle = unreal.register_slate_post_tick_callback(record_setup)
