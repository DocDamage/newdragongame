
"""Import staged mono WAVs, then validate authored random cues and assemble the project sound set."""

import hashlib
import json
import os
from pathlib import Path
import wave

import unreal

SOURCE = Path(__file__).resolve().parents[1] / "SourceArt/Audio/SurfaceFootsteps"
PACK = "/Game/Scaleborn/Audio/SurfaceFootsteps"
VENDOR_SET = "/FootstepKitLite/Data/DA_FSL_Sounds"
PROJECT_SET = PACK + "/DA_SB_SurfaceFootsteps"
ASSETS = unreal.EditorAssetLibrary
MANIFEST = json.loads((SOURCE / "surface_footsteps_manifest.json").read_text(encoding="utf-8"))
MODE = os.getenv("SCALEBORN_SURFACE_FOLEY_MODE", "audit")
assert MODE in {"audit", "waves", "cues", "bind", "all"}

groups = {}
seen = set()
for row in MANIFEST["sounds"]:
    origin = SOURCE / "WAV" / row["file"]
    assert origin.is_file() and hashlib.sha256(origin.read_bytes()).hexdigest() == row["sha256"], f"Bad source: {origin}"
    with wave.open(str(origin), "rb") as clip:
        assert (clip.getnchannels(), clip.getsampwidth(), clip.getframerate(), clip.getcomptype()) == (1, 2, 48_000, "NONE")
    label = origin.stem
    assert label not in seen, f"Duplicate source {label}"
    seen.add(label)
    groups.setdefault(row["surface"], {}).setdefault(row["action"], []).append(label)
assert len(groups) == 5 and len(seen) == 30
assert all(set(entries) == {"Walk", "Run"} and all(len(variants) == 3 for variants in entries.values()) for entries in groups.values())


def import_waves():
    imports = []
    for name in sorted(seen):
        path = f"{PACK}/Waves/{name}"
        if ASSETS.does_asset_exist(path):
            continue
        task = unreal.AssetImportTask()
        task.filename = str(SOURCE / "WAV" / (name + ".wav"))
        task.destination_name = name
        task.destination_path = PACK + "/Waves"
        task.automated = True
        task.replace_existing = False
        task.save = False
        imports.append(task)
    if imports:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(imports)
    checked = []
    for name in sorted(seen):
        clip = unreal.load_asset(f"{PACK}/Waves/{name}")
        assert clip and isinstance(clip, unreal.SoundWave), f"Missing imported wave {name}"
        assert clip.get_editor_property("num_channels") == 1 and not clip.get_editor_property("looping"), name
        checked.append(clip)
    for clip in checked:
        assert ASSETS.save_loaded_asset(clip, only_if_is_dirty=True), clip.get_path_name()
    unreal.log(f"Verified {len(checked)} mono non-looping surface waves")


def require_cue(surface, action, names):
    cue = unreal.load_asset(f"{PACK}/Cues/SC_SB_Boot_{surface}_{action}")
    assert cue and isinstance(cue, unreal.SoundCue), f"Author {surface} {action} SoundCue first"
    random = cue.get_editor_property("first_node")
    assert random and random.get_class().get_name() == "SoundNodeRandom", cue.get_path_name()
    children = list(random.get_editor_property("child_nodes"))
    weights = list(random.get_editor_property("weights"))
    assert len(children) == 3 and len(weights) == 3 and weights[0] > 0 and len(set(weights)) == 1, cue.get_path_name()
    assert random.get_editor_property("randomize_without_replacement") and random.get_editor_property("preselect_at_level_load") == 0
    actual = set()
    for child in children:
        assert child and child.get_class().get_name() == "SoundNodeWavePlayer" and not child.get_editor_property("looping")
        reference = child.get_editor_property("sound_wave_asset_ptr")
        assert reference, f"Empty wave player in {cue.get_path_name()}"
        actual.add(reference.get_path_name() if hasattr(reference, "get_path_name") else str(reference))
    expected = {f"{PACK}/Waves/{name}.{name}" for name in names}
    assert len(actual) == 3 and all(any(path in presentation for presentation in actual) for path in expected), (expected, actual)
    return cue


def author_cues():
    graph_class = unreal.load_class(None, "/Script/AudioEditor.SoundCueEditorSubsystem")
    if not graph_class:
        raise RuntimeError("Run in full Unreal Editor with the AudioEditor Python APIs available")
    graph = unreal.get_editor_subsystem(graph_class)
    assert graph and hasattr(graph, "connect_nodes"), "SoundCue editor graph operations are unavailable"
    classes = {kind.get_name(): kind for kind in graph.get_sound_node_classes()}
    random_class = classes["SoundNodeRandom"]
    player_class = classes["SoundNodeWavePlayer"]

    missing = []
    for surface, entries in groups.items():
        for action, names in entries.items():
            cue_name = f"SC_SB_Boot_{surface}_{action}"
            if ASSETS.does_asset_exist(f"{PACK}/Cues/{cue_name}"):
                require_cue(surface, action, names)
                continue
            waves = [unreal.load_asset(f"{PACK}/Waves/{name}") for name in sorted(names)]
            assert all(source and isinstance(source, unreal.SoundWave) for source in waves), f"Missing waves for {cue_name}"
            missing.append((surface, action, names, cue_name, waves))

    authored = []
    for surface, action, names, cue_name, waves in missing:
        cue = graph.create_sound_cue(f"{PACK}/Cues", cue_name)
        assert cue, cue_name
        random = graph.add_node(cue, random_class)
        assert random
        graph.set_root_node(cue, random)
        for child_index, source in enumerate(waves):
            player = graph.add_node(cue, player_class)
            assert player
            player.set_editor_property("sound_wave_asset_ptr", source)
            player.set_editor_property("looping", False)
            graph.connect_nodes(cue, random, player, child_index)
        random.set_editor_property("weights", [1.0] * len(waves))
        random.set_editor_property("preselect_at_level_load", 0)
        random.set_editor_property("randomize_without_replacement", True)
        graph.layout_sound_cue(cue)
        assert len(graph.get_nodes(cue)) == 4, cue_name
        assert require_cue(surface, action, names) == cue
        authored.append(cue)
    for cue in authored:
        assert ASSETS.save_loaded_asset(cue, only_if_is_dirty=True), cue.get_path_name()
    unreal.log(f"Authored {len(authored)} new random SoundCues. Valid existing cues were kept.")


def assemble_set():
    cues = {surface: {action: require_cue(surface, action, names)
                      for action, names in entries.items()} for surface, entries in groups.items()}
    source = unreal.load_asset(VENDOR_SET)
    assert source
    target = unreal.load_asset(PROJECT_SET) if ASSETS.does_asset_exist(PROJECT_SET) else ASSETS.duplicate_asset(VENDOR_SET, PROJECT_SET)
    assert target and source.get_class() == target.get_class()
    rows = dict(target.get_editor_property("surfaces").items())
    vendor_rows = dict(source.get_editor_property("surfaces").items())
    inherited = {"Sneak": "Walk", "Jump": "Run", "Land": "Run", "Scuff": "Walk"}
    expected = {}
    for surface, actions in cues.items():
        mapping = next(row["fsl_surface"] for row in MANIFEST["sounds"] if row["surface"] == surface)
        key = getattr(unreal.FSLSurface, mapping.upper())
        entry = rows[key] if key in rows else unreal.FSLSurfaceSounds()
        original = vendor_rows.get(key)
        expected[key] = dict(actions)
        for action, alias in inherited.items():
            # Copy an actual per-material override, without embedding the vendor's Stone fallback.
            original_cue = original.get_editor_property(action.lower()) if original is not None else None
            entry.set_editor_property(action.lower(), original_cue)
            expected[key][action] = original_cue or actions[alias]
        for action, cue in actions.items():
            entry.set_editor_property(action.lower(), cue)
        rows[key] = entry
    target.set_editor_property("surfaces", rows)
    for key, actions in expected.items():
        for action, cue in actions.items():
            assert target.get_sound(key, getattr(unreal.FSLAction, action.upper())) == cue
    assert ASSETS.save_loaded_asset(target, only_if_is_dirty=True)
    unreal.log("Verified 10 random step cues in " + target.get_path_name())


if MODE == "audit":
    unreal.log("Verified all 30 source WAV headers, source hashes and cue groups. Audit did not alter assets.")
else:
    if MODE in {"waves", "all"}:
        import_waves()
    if MODE in {"cues", "all"}:
        author_cues()
    if MODE in {"bind", "all"}:
        assemble_set()
