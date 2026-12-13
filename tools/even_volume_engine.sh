#!/usr/bin/env bash
# (1.5) "volume equilibrado" pushed through the real engine (Linux libmpv): makes the test media
# with ffmpeg, builds tools/even_volume_engine.cpp and runs it. Needs libmpv-dev and ffmpeg.
set -euo pipefail
cd "$(dirname "$0")/.."
dir=${1:-/tmp/even-media}
mkdir -p "$dir"
f() { ffmpeg -loglevel error -y "$@"; }
v="testsrc2=size=320x180:rate=24"
[ -f "$dir/stereo.mkv" ] || f -f lavfi -i "$v" -f lavfi -i "sine=440:sample_rate=48000" -ac 2 -t 30 -c:v libx264 -preset ultrafast -c:a aac "$dir/stereo.mkv"
[ -f "$dir/surround.mkv" ] || f -f lavfi -i "$v" -f lavfi -i "sine=220:sample_rate=48000" -ac 6 -t 30 -c:v libx264 -preset ultrafast -c:a ac3 "$dir/surround.mkv"
[ -f "$dir/no-sound.mkv" ] || f -f lavfi -i "$v" -t 30 -c:v libx264 -preset ultrafast "$dir/no-sound.mkv"
[ -f "$dir/three-tracks.mkv" ] || f -f lavfi -i "$v" -f lavfi -i "sine=330:sample_rate=48000" -f lavfi -i "sine=550:sample_rate=48000" \
  -f lavfi -i "sine=660:sample_rate=44100" -map 0 -map 1 -map 2 -map 3 -t 30 -c:v libx264 -preset ultrafast \
  -c:a:0 aac -ac:a:0 2 -c:a:1 ac3 -ac:a:1 6 -c:a:2 aac -ac:a:2 1 "$dir/three-tracks.mkv"
[ -f "$dir/song.flac" ] || f -f lavfi -i "sine=440:sample_rate=44100" -ac 2 -t 30 "$dir/song.flac"
g++ -std=c++20 -O2 tools/even_volume_engine.cpp -lmpv -o "$dir/even_engine"
"$dir/even_engine" "$dir"
