"""Exercise blocked backup and primary writes in one isolated Pirate Beach PIE process."""
import ast
from contextlib import contextmanager
from ctypes import WinDLL, WinError, get_last_error, set_last_error
from ctypes.wintypes import BOOL, DWORD, HANDLE, LPCWSTR, LPVOID
import hashlib
import json
import os
from pathlib import Path
import re
from stat import FILE_ATTRIBUTE_REPARSE_POINT
from time import monotonic
from traceback import format_exc

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
SAVED = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())).resolve()
PROFILE = Path(os.environ["SCALEBORN_FORCED_SAVE_USERDIR"])
SUFFIX = os.environ["SCALEBORN_FORCED_SAVE_SUFFIX"]
OUTPUT = Path(os.environ["SCALEBORN_FORCED_SAVE_REPORT"])
SLOT = "ScalebornInventoryPIE_" + SUFFIX
RESIDENT = "PirateBeach/Tidemark"
MAP = "/Game/Maps/PirateBeach/LV_PirateBeach"
DIR = SAVED / "SaveGames"
PRIMARY = DIR / (SLOT + ".sav")
BACKUP = DIR / (SLOT + "_Previous.sav")
POTENTIAL_SUFFIXES = ("", "_Previous", "_Legacy", "_Campaign2", "_Campaign3")
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
RESULT = {"passed": False, "stage": "startup", "slot": SLOT, "resident": RESIDENT, "cases": {}}
HELPER = PROJECT / "Scripts/test_rider_animation_catalog.py"
NAMES = {"frames", "until", "platform"}
DEFS = [node for node in ast.parse(HELPER.read_text(encoding="utf-8-sig")).body
        if isinstance(node, ast.FunctionDef) and node.name in NAMES]
assert {node.name for node in DEFS} == NAMES
exec(compile(ast.Module(DEFS, type_ignores=[]), str(HELPER), "exec"))


GENERIC_READ = 0x80000000
GENERIC_WRITE = 0x40000000
FILE_SHARE_READ = 1
OPEN_EXISTING = 3
FILE_ATTRIBUTE_NORMAL = 128
ERROR_SHARING_VIOLATION = 32
INVALID_HANDLE = HANDLE(-1).value

kernel = WinDLL("kernel32", use_last_error=True)
kernel.CreateFileW.argtypes = [LPCWSTR, DWORD, DWORD, LPVOID, DWORD, DWORD, HANDLE]
kernel.CreateFileW.restype = HANDLE
kernel.CloseHandle.argtypes = [HANDLE]
kernel.CloseHandle.restype = BOOL


def verify_local_entry(path, parent):
    path = Path(path)
    parent = Path(parent)
    if path.parent != parent or path.resolve() != path or parent.resolve() != parent:
        raise ValueError("The path does not resolve directly inside the requested fixture directory")
    for item in (path, parent):
        if item.lstat().st_file_attributes & FILE_ATTRIBUTE_REPARSE_POINT:
            raise ValueError("The fixture refuses reparse points")
    if not path.is_file() or path.stat().st_nlink != 1:
        raise ValueError("Expected an existing regular file in the fixture")
    return path


def try_open(path, access):
    set_last_error(0)
    handle = kernel.CreateFileW(str(path), access, FILE_SHARE_READ, None, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL, None)
    return (None, get_last_error()) if handle == INVALID_HANDLE else (handle, 0)


def checked_close(handle):
    if not kernel.CloseHandle(handle):
        raise WinError(get_last_error())


def try_write_open_without_writing(path):
    """Request the access Unreal needs. OPEN_EXISTING cannot truncate even if it succeeds."""
    handle, code = try_open(path, GENERIC_WRITE)
    if handle is not None:
        checked_close(handle)
    return code


@contextmanager
def deny_write(path, parent):
    path = verify_local_entry(path, parent)
    before = path.read_bytes()
    handle, code = try_open(path, GENERIC_READ)
    if handle is None:
        raise WinError(code)
    try:
        assert path.read_bytes() == before, "The sharing guard also prevented the needed read"
        code = try_write_open_without_writing(path)
        assert code == ERROR_SHARING_VIOLATION, f"Expected ERROR_SHARING_VIOLATION, got {code}"
        yield code
        assert path.read_bytes() == before, "The locked fixture file changed bytes"
    finally:
        checked_close(handle)

def guard_receipt():
    expected = Path(os.environ["TEMP"]).resolve() / "ScalebornForcedSaveReceipts" / SUFFIX
    assert re.fullmatch(r"SaveFailure_[a-f0-9]{8}", SUFFIX)
    assert OUTPUT == expected / f"{SUFFIX}.json"
    assert expected.resolve() == expected, "Expected an ordinary per-run receipt directory"
    for path in (expected.parent, expected):
        assert not (path.lstat().st_file_attributes & FILE_ATTRIBUTE_REPARSE_POINT)
    assert not OUTPUT.exists(), "Refusing to overwrite old evidence"


def guard_paths():
    command = unreal.SystemLibrary.get_command_line()
    assert re.fullmatch(r"SaveFailure_[a-f0-9]{8}", SUFFIX), "The fixture requires a fresh isolated suffix"
    assert command.count("-ScalebornFixtureSlot=") == 1 and f"-ScalebornFixtureSlot={SUFFIX}" in command.split()
    assert command.count("-UserDir=") == 1, "The fixture requires one isolated UserDir"
    assert PROFILE.resolve() == PROFILE and PROFILE.parent == Path(os.environ["TEMP"]).resolve()
    assert re.fullmatch(r"Scaleborn(?:ResidentMatrix|ForcedSaveFailure)-[a-f0-9]{8}", PROFILE.name)
    assert SAVED == PROFILE / "Saved" and SAVED.resolve() == SAVED, "Engine did not use the isolated Saved directory"
    for path in (PROFILE, SAVED, DIR):
        if path.exists():
            assert not (path.lstat().st_file_attributes & FILE_ATTRIBUTE_REPARSE_POINT), f"Refusing linked directory {path}"
    for extension in POTENTIAL_SUFFIXES:
        path = DIR / f"{SLOT}{extension}.sav"
        assert not os.path.lexists(path), f"Refusing an existing fixture file: {path}"


def mark(stage):
    RESULT["stage"] = stage
    unreal.log(f"SCALEBORN FORCED SAVE {stage}")


def record_data(stamp):
    data = unreal.CometNpcMemoryData()
    record = unreal.CometMemoryRecordData()
    record.set_editor_property("id", f"{SUFFIX}-{stamp}")
    record.set_editor_property("content", f"Scarlett: isolated save failure marker {stamp}")
    record.set_editor_property("tags", ["role:player", "fixture:save-failure"])
    record.set_editor_property("tier", 1)
    data.set_editor_property("records", [record])
    data.set_editor_property("story_flags", [f"ForcedSave_{stamp}"])
    return data


def memory_view(snapshot, key):
    assert snapshot.get_editor_property("data_version") == 1
    entries = {str(name): value for name, value in snapshot.get_editor_property("npcs").items()}
    assert key in entries, f"The expected scoped resident key is absent: {key}"
    entry = entries[key]
    records = [
        {"id": str(record.get_editor_property("id")), "content": str(record.get_editor_property("content")),
         "tags": sorted(str(tag) for tag in record.get_editor_property("tags")),
         "tier": int(record.get_editor_property("tier"))}
        for record in entry.get_editor_property("records")
    ]
    return {"records": records, "flags": sorted(str(flag) for flag in entry.get_editor_property("story_flags"))}


def describe_file(path):
    data = path.read_bytes()
    return {"length": len(data), "sha256": hashlib.sha256(data).hexdigest()}


def read_memory(slot):
    save = unreal.GameplayStatics.load_game_from_slot(slot, 0)
    save_class = unreal.load_class(None, "/Script/Scaleborn.ScalebornOathProgress")
    assert save and save.get_class() == save_class, f"No valid save in fixture slot {slot}"
    assert save.get_editor_property("progress_version") == 2
    return memory_view(save.get_editor_property("resident_memory"), RESIDENT)


def main():
    guard_paths()
    mark("verified_isolated_paths")
    assert LEVELS.load_level(MAP)
    LEVELS.editor_request_begin_play()
    yield from until(EDITOR.get_game_world, "Pirate Beach PIE did not start", 100)
    world = EDITOR.get_game_world()
    yield from until(lambda: unreal.GameplayStatics.get_player_controller(world, 0), "No PIE controller")
    player = unreal.GameplayStatics.get_player_controller(world, 0)
    yield from until(player.get_controlled_pawn, "No rider pawn")
    rider = player.get_controlled_pawn()
    move = rider.get_component_by_class(unreal.CharacterMovementComponent)
    gameplay = player.get_component_by_class(unreal.ScalebornFabGameplay)
    inventory = rider.get_component_by_class(unreal.ScalebornInventoryComponent)
    assert gameplay and inventory
    yield from until(lambda: len(inventory.get_all_items()) >= 17 and gameplay.get_attribute_count() > 0,
                     "Starter state did not initialize", 35)
    yield from until(player.can_load_progress, "PIE player could not use the native slot", 35)
    start = platform(world)
    assert rider.set_actor_location_and_rotation(start, unreal.Rotator(), False, True)
    move.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
    yield from until(move.is_moving_on_ground, "The isolated rider platform could not be reached", 25)
    yield from frames(5)

    settings = unreal.get_default_object(unreal.load_class(None, "/Script/CometforgeNPC.CometforgeSettings"))
    mode = settings.get_editor_property("BrainMode")
    persistence = settings.get_editor_property("MemoryPersistence")
    assert "ON_DEVICE" in str(mode).upper() and "SAVE_GAME" in str(persistence).upper()
    assert not settings.get_editor_property("bAutoStart")
    game_instance = unreal.GameplayStatics.get_game_instance(world)
    brain_class = unreal.load_class(None, "/Script/CometforgeNPC.CometforgeSubsystem")
    brain, = (part for part in unreal.ObjectIterator(brain_class) if part.get_outer() == game_instance)
    assert not brain.call_method("IsModelLoaded"), "This fixture does not run model inference"
    RESULT["model_inference"] = False
    for extension in POTENTIAL_SUFFIXES:
        assert not unreal.GameplayStatics.does_save_game_exist(SLOT + extension, 0)

    assert gameplay.get_health() > 100., "Starter health is too low to measure controlled live damage"
    assert player.scaleborn_save() is True
    assert PRIMARY.is_file() and not BACKUP.exists()
    seeded = unreal.GameplayStatics.load_game_from_slot(SLOT, 0)
    seed = unreal.CometforgeMemorySnapshot()
    seed.set_editor_property("npcs", {RESIDENT: record_data("A")})
    seeded.set_editor_property("resident_memory", seed)
    assert unreal.GameplayStatics.save_game_to_slot(seeded, SLOT, 0)
    assert player.scaleborn_load() is True, "Initial synthetic memory did not go through the real native restore"
    scoped = brain.call_method("GetMemorySnapshot")
    pattern = re.compile(r"^Scaleborn_[a-f0-9]{32}_" + RESIDENT.encode().hex() + r"$", re.I)
    key, = (str(name) for name in scoped.get_editor_property("npcs") if pattern.fullmatch(str(name)))

    def state():
        return {"health": gameplay.get_health(), "max_health": gameplay.get_max_health(),
                "rations": inventory.count_home_supply("TrailRation"), "inventory_items": len(inventory.get_all_items()),
                "shards": player.get_oath_shard_count(), "quest_steps": player.get_expedition_steps("TideCave"),
                "resident_memory": memory_view(brain.call_method("GetMemorySnapshot"), key)}

    def advance(stamp, damage, ration_count):
        before = state()
        assert inventory.add_home_supply("TrailRation", ration_count) == ration_count
        assert rider.get_editor_property("can_be_damaged")
        unreal.GameplayStatics.apply_damage(rider, damage, None, None, None)
        scoped = brain.call_method("GetMemorySnapshot")
        entries = dict(scoped.get_editor_property("npcs").items())
        entries[key] = record_data(stamp)
        scoped.set_editor_property("npcs", entries)
        brain.call_method("RestoreMemorySnapshot", (scoped,))
        after = state()
        assert abs(after["health"] - (before["health"] - damage)) < .1
        assert after["rations"] == before["rations"] + ration_count
        assert after["resident_memory"] != before["resident_memory"]
        return after

    a = state()
    assert a["resident_memory"] == read_memory(SLOT)
    first_bytes = PRIMARY.read_bytes()
    b = advance("B", 13., 2)
    assert player.scaleborn_save() is True
    assert read_memory(SLOT) == b["resident_memory"] and read_memory(SLOT + "_Previous") == a["resident_memory"]
    assert BACKUP.read_bytes() == first_bytes and BACKUP.read_bytes() != PRIMARY.read_bytes()
    RESULT["distinct_known_generations"] = [a, b]

    def fail_and_retry(name, lock_path, current, candidate):
        mark(name + "_blocked")
        previous_primary, previous_backup = PRIMARY.read_bytes(), BACKUP.read_bytes()
        assert previous_primary != previous_backup, "The two prior generations must be distinguishable"
        case = {"before_primary": describe_file(PRIMARY), "before_backup": describe_file(BACKUP),
                "live_candidate": candidate, "locked_path": str(lock_path)}
        RESULT["cases"][name] = case
        with deny_write(lock_path, DIR) as error:
            assert read_memory(SLOT) == current["resident_memory"], "Previous primary must remain readable under the guard"
            result = player.scaleborn_save()
            case.update(blocked_save_return=result, windows_error=error, live_after_failure=state(),
                        failed_primary=describe_file(PRIMARY), failed_backup=describe_file(BACKUP))
            assert result is False, "The real controller save reported success while its writer was denied"
            assert state() == candidate, "The failed save changed the player's live resources or resident memory"
            assert PRIMARY.read_bytes() == previous_primary, "A failed save corrupted the last good primary"
            expected = previous_backup if lock_path == BACKUP else previous_primary
            assert BACKUP.read_bytes() == expected, "The backup bytes do not match the native attempted stage"
            case["backup_rotated_to_prior_primary_before_primary_failure"] = lock_path == PRIMARY
        assert try_write_open_without_writing(lock_path) == 0, "Fixture write-sharing guard did not release"
        mark(name + "_retry")
        result = player.scaleborn_save()
        assert result is True, "Retry failed after the only write blocker was released"
        assert PRIMARY.read_bytes() != previous_primary and BACKUP.read_bytes() == previous_primary
        assert read_memory(SLOT) == candidate["resident_memory"]
        assert read_memory(SLOT + "_Previous") == current["resident_memory"]
        assert state() == candidate
        case.update(retry_save_return=result, retry_primary=describe_file(PRIMARY), retry_backup=describe_file(BACKUP))

    c = advance("C", 17., 3)
    fail_and_retry("backup", BACKUP, b, c)
    d = advance("D", 19., 4)
    fail_and_retry("primary", PRIMARY, c, d)
    mark("native_load_round_trip")
    durable_primary = PRIMARY.read_bytes()
    durable_backup = BACKUP.read_bytes()
    e = advance("unsaved", 11., 5)
    yield from until(player.can_load_progress, "Rider never recovered after controlled damage", 25)
    assert player.scaleborn_load() is True
    loaded = state()
    assert loaded == d and loaded != e, "Real load did not restore player and resident state together"
    assert PRIMARY.read_bytes() == durable_primary and BACKUP.read_bytes() == durable_backup
    assert not any((DIR / f"{SLOT}{suffix}.sav").exists() for suffix in ("_Legacy", "_Campaign2", "_Campaign3"))
    RESULT.update(round_trip={"unsaved": e, "loaded": loaded, "expected": d}, passed=True)
    mark("complete")


def report(_):
    try:
        next(SEQUENCE)
        return
    except StopIteration:
        pass
    except Exception:
        RESULT["error"] = format_exc()
        unreal.log_error(RESULT["error"])
    try:
        guard_receipt()
        with OUTPUT.open("x", encoding="utf-8") as out:
            json.dump(RESULT, out, indent=2)
        unreal.log("SCALEBORN FORCED SAVE " + ("PASS" if RESULT["passed"] else "FAIL"))
    finally:
        unreal.unregister_slate_post_tick_callback(HANDLE)
        LEVELS.editor_request_end_play()
        unreal.SystemLibrary.quit_editor()


guard_receipt()
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
SEQUENCE = main()
HANDLE = unreal.register_slate_post_tick_callback(report)
