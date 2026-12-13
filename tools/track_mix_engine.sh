#!/usr/bin/env bash
# (1.5) Recordings made the way OBS writes them (AAC tracks of one file), and the comparison of
# their tracks through the real engine (tools/track_mix_engine.cpp). Needs ffmpeg and libmpv-dev.
set -euo pipefail
cd "$(dirname "$0")/.."
dir=${1:-/tmp/track-mix}
mkdir -p "$dir"
f() { ffmpeg -loglevel error -y "$@"; }
v="testsrc2=size=320x180:rate=30"
# a "game": noise and tones; a "mic": a voice-like buzz in syllables; a "call": another one
game="anoisesrc=color=pink:amplitude=0.25:sample_rate=48000,volume=0.6[n];sine=220:sample_rate=48000[t];[n][t]amix=inputs=2:normalize=0"
mic="sine=150:sample_rate=48000,volume='0.6*gt(mod(t,0.55),0.2)':eval=frame,highpass=f=100,aformat=channel_layouts=stereo"
call="sine=310:sample_rate=48000,volume='0.5*gt(mod(t+0.3,0.7),0.35)':eval=frame,aformat=channel_layouts=stereo"
enc=(-c:v libx264 -preset ultrafast -c:a aac -b:a 160k -t 60)
[ -f "$dir/obs-master.mkv" ] || f -f lavfi -i "$v" -filter_complex \
  "$game,aformat=channel_layouts=stereo,asplit=2[g1][g2];$mic,asplit=2[m1][m2];$call,asplit=2[c1][c2];[g1][m1][c1]amix=inputs=3:normalize=0[all]" \
  -map 0:v -map "[all]" -map "[m2]" -map "[g2]" -map "[c2]" "${enc[@]}" "$dir/obs-master.mkv"
[ -f "$dir/obs-same.mkv" ] || f -f lavfi -i "$v" -filter_complex \
  "$game,aformat=channel_layouts=stereo[g];$mic[m];[g][m]amix=inputs=2:normalize=0,asplit=3[a][b][c]" \
  -map 0:v -map "[a]" -map "[b]" -map "[c]" "${enc[@]}" "$dir/obs-same.mkv"
[ -f "$dir/obs-parts.mkv" ] || f -f lavfi -i "$v" -filter_complex "$game,aformat=channel_layouts=stereo[g];$mic[m]" \
  -map 0:v -map "[g]" -map "[m]" "${enc[@]}" "$dir/obs-parts.mkv"
[ -f "$dir/obs-partial.mkv" ] || f -f lavfi -i "$v" -filter_complex \
  "$game,aformat=channel_layouts=stereo[g];$mic,asplit=2[m1][m2];$call[c];[g][m1]amix=inputs=2:normalize=0[gm]" \
  -map 0:v -map "[gm]" -map "[m2]" -map "[c]" "${enc[@]}" "$dir/obs-partial.mkv"
[ -f "$dir/obs-mono-mic.mkv" ] || f -f lavfi -i "$v" -filter_complex \
  "$game,aformat=channel_layouts=stereo[g];sine=150:sample_rate=48000,volume='0.6*gt(mod(t,0.55),0.2)':eval=frame,asplit=2[mm1][mm2];[mm1]aformat=channel_layouts=stereo[ms];[g][ms]amix=inputs=2:normalize=0[all];[mm2]aformat=channel_layouts=mono[mono]" \
  -map 0:v -map "[all]" -map "[mono]" "${enc[@]}" "$dir/obs-mono-mic.mkv"
g++ -std=c++20 -O2 tools/track_mix_engine.cpp -lmpv -o "$dir/track_mix_engine"
"$dir/track_mix_engine" "$dir"
