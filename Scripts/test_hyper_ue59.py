"""Smoke-test the original Hyper example projects without resaving their assets."""
import json
import os
import re
from pathlib import Path
from time import monotonic
import traceback

import unreal


BLUEPRINTS = {
    "ActorHealth": ("AC_Actor_Health",),
    "BuildingSystem": ("AC_CH_BuildingSystem", "BP_TagMap_Generator_Building"),
    "Cave_Building_Toolkit": ("BP_Cave_Room_Medium_01", "BP_Cave_Spline_Medium"),
    "CharacterPreviewer": ("AC_CH_CharPreviewer", "WBP_CharPreviewer_Main"),
    "CombatFramework": ("GM_Combat", "AC_CH_Equipment_Manager", "AC_CH_Target_Locking"),
    "FarmingSystem": ("AC_CH_Farming", "BP_Farming_Bush"),
    "FootstepSystem": ("AC_CH_Footsteps", "BP_WetFootsteps_Trigger"),
    "LockSystem": ("BP_Door_InteractableLockpick", "BP_LockPick_Medieval_01"),
    "ObjectPooler": ("AC_GS_ObjectPool", "BP_InteractPad_SpawnPooledActor"),
}
PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
CASE = os.environ["SCALEBORN_HYPER_CASE"]
COMPILE = os.environ.get("SCALEBORN_HYPER_SKIP_RECOMPILE") != "1"
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
REPORT = {"engine": unreal.SystemLibrary.get_engine_version(), "passed": False,
          "recompiled": COMPILE, "blueprints": []}


def run():
    config = (PROJECT / "Config/DefaultEngine.ini").read_text(encoding="utf-8-sig")
    game_map = re.search(r"^GameDefaultMap=(/Game/[^\s]+)", config, re.M).group(1)
    REPORT["map"] = game_map
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    registry.scan_paths_synchronous(["/Game/Hyper"], False)
    assets = {str(asset.asset_name): asset for asset in registry.get_assets_by_path("/Game/Hyper", recursive=True)}
    for name in BLUEPRINTS[CASE]:
        entry = assets[name]
        blueprint = entry.get_asset()
        assert blueprint, f"Unable to open {name}"
        if COMPILE:
            unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
        assert unreal.EditorAssetLibrary.load_blueprint_class(str(entry.package_name)), name
        REPORT["blueprints"].append(str(entry.package_name))

    assert LEVELS.load_level(game_map.split(".")[0]), game_map
    LEVELS.editor_request_begin_play()
    begin = monotonic()
    cave_showcase = CASE == "Cave_Building_Toolkit"
    while True:
        world = EDITOR.get_game_world()
        controller = unreal.GameplayStatics.get_player_controller(world, 0) if world else None
        if world and controller and (controller.get_controlled_pawn() or cave_showcase):
            break
        assert monotonic() - begin < 480, "The sample never spawned a player in PIE"
        yield
    boot_time = unreal.GameplayStatics.get_time_seconds(world)
    started_ticking = monotonic()
    while unreal.GameplayStatics.get_time_seconds(world) < boot_time + 2.0:
        assert monotonic() - started_ticking < 480, "The sample game world did not advance"
        yield
    pawn = controller.get_controlled_pawn()
    if cave_showcase:
        rooms = [actor for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
                 if actor.get_class().get_name().startswith(("BP_Cave_Room_", "BP_Cave_Spline_"))]
        assert rooms, "The cave showcase contains no runtime room or tunnel actors"
        REPORT["cave_actors"] = len(rooms)
        pawn = pawn or controller.get_spectator_pawn()
    else:
        assert pawn, "Player disappeared during sample startup"
    REPORT["pawn"] = pawn.get_class().get_name() if pawn else None
    REPORT["game_mode"] = unreal.GameplayStatics.get_game_mode(world).get_class().get_name()
    if pawn:
        REPORT["components"] = sorted({component.get_class().get_name()
                                       for component in pawn.get_components_by_class(unreal.ActorComponent)})
    REPORT["passed"] = True


check = run()


def tick(_dt):
    try:
        next(check)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
        unreal.log_error(REPORT["error"])
    (PROJECT / "Saved" / "hyper_ue59_smoke.json").write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    unreal.log(f"SCALEBORN HYPER UE59 {CASE} {'PASS' if REPORT['passed'] else 'FAIL'}")
    unreal.unregister_slate_post_tick_callback(handle)
    if EDITOR.get_game_world():
        LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
