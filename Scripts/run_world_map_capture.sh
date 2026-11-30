#!/usr/bin/env bash
# Render the overhead world map: PIE capture -> stitch -> import into DA_WorldMap.
#   run_world_map_capture.sh            full run (survey + 64 tiles + stitch + import)
#   SCALEBORN_MAP_ONLY="3,3;4,4" ...    only those tiles (no stitch/import)
set -u
P='F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal'
UE='/c/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
COMMON=(-RenderOffscreen -Windowed -ResX=1280 -ResY=720 -D3D12 -Unattended -NoSound -NoSplash "-DDC=(EnginePak,ProjectPak,ScbFs=(Type=FileSystem,Path=F:/ScalebornDDC))")
# Resumes after a crash (e.g. out of memory): finished tiles are skipped and the survey is reused.
for attempt in 1 2 3 4 5; do
  timeout 10800 "$UE" "$P/Scaleborn.uproject" "-ExecutePythonScript=$P/Scripts/capture_world_map.py" "-AbsLog=$P/Saved/Logs/world_map_capture.log" "${COMMON[@]}" > /dev/null 2>&1
  grep -E "WORLD_MAP (bounds|done)" "$P/Saved/Logs/world_map_capture.log" | cut -c1-300
  grep -q 'WORLD_MAP done {"passed": true' "$P/Saved/Logs/world_map_capture.log" && break
  [ -n "${SCALEBORN_MAP_ONLY:-}" ] && break
  cp "$P/Saved/WorldMap/capture.json" "$P/Saved/WorldMap/survey.json"
  export SCALEBORN_MAP_SURVEY="$P/Saved/WorldMap/survey.json"
done
[ -n "${SCALEBORN_MAP_ONLY:-}" ] && exit 0
python "$P/Scripts/stitch_world_map.py" || exit 1
timeout 1800 "$UE" "$P/Scaleborn.uproject" "-ExecutePythonScript=$P/Scripts/import_world_map.py" "-AbsLog=$P/Saved/Logs/world_map_import.log" "${COMMON[@]}" > /dev/null 2>&1
grep -E "WORLD_MAP" "$P/Saved/Logs/world_map_import.log" | cut -c1-300
