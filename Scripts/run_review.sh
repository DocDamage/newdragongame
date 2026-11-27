#!/usr/bin/env bash
# Render review frames for one character and build its videos + contact sheets.
#   run_review.sh <name> '<json config for render_review.py>'
# Needs the editor closed for this project. Frames: Saved/Review/<name>, videos: Saved/Review/<name>_*.mp4
set -u
NAME="$1"; CFG="$2"
P='F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal'
# -ExecCmds splits on spaces, so the script must run from a path without any
SP="${REVIEW_SCRIPT_COPY:-C:/Users/dferr/AppData/Local/Temp/claude/43810d2055dcad27/ccb94f60-162a-4bc3-942b-f4b4dd5fdb3b/scratchpad/ue/render_review.py}"
cp "$P/Scripts/render_review.py" "$SP"
OUT="$P/Saved/Review/$NAME"
rm -rf "${OUT:?}"
START=$(date +%s)
env "SCALEBORN_REVIEW=$CFG" "UE-LocalDataCachePath=$P/DerivedDataCache" \
  "/c/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "$P/Scaleborn.uproject" \
  -ExecCmds="py $SP" -nosplash -NoSound -windowed -ResX=1280 -ResY=800 -log > /dev/null 2>&1 &
PID=$!
wait $PID
L=$(ls -t "$P/Saved/Logs/"Scaleborn*.log | head -1)
grep -E "REVIEW RENDER DONE|LogPython: Error|missing bones" "$L" | cut -c1-220
cd "$OUT" || exit 1
for h in 0 1 2; do ffmpeg -y -loglevel fatal -i "orbit_${h}_%03d.png" -vf "select='not(mod(n\,6))',scale=320:-1,tile=4x2" -frames:v 1 "../sheet_${NAME}_orbit$h.png"; done
for a in $(ls anim_*_000.png 2>/dev/null | sed 's/^anim_//; s/_000\.png$//'); do
  ffmpeg -y -loglevel fatal -i "anim_${a}_%03d.png" -vf "select='not(mod(n\,9))',scale=320:-1,tile=4x2" -frames:v 1 "../sheet_${NAME}_$a.png"
done
# turnaround video: three orbit heights back to back; animation video: each clip in turn
ls orbit_*.png | sort | awk '{print "file \x27" $0 "\x27\nduration 0.0333333"}' > orbit.txt
ffmpeg -y -loglevel fatal -f concat -safe 0 -i orbit.txt -vf "fps=30,format=yuv420p" -c:v libx264 -crf 18 "../${NAME}_turnaround.mp4"
ls anim_*.png 2>/dev/null | sort | awk '{print "file \x27" $0 "\x27\nduration 0.0333333"}' > anim.txt
[ -s anim.txt ] && ffmpeg -y -loglevel fatal -f concat -safe 0 -i anim.txt -vf "fps=30,format=yuv420p" -c:v libx264 -crf 18 "../${NAME}_animations.mp4"
echo "rendered in $(( $(date +%s) - START ))s"; ls -la ../"${NAME}"_*.mp4
