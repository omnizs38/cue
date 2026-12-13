#!/usr/bin/env bash
# (1.5) The engine's traces for tests/clock_watch_test.cpp: the engine (mpv, Linux, software
# rendering under Xvfb) playing a 30 fps clip timed by a "display" whose presents never wait (what a
# driver's "vertical sync: off" or "fast" does to a window: the cause most likely behind the 165 Hz
# report), at a refresh rate it is told, and some controls. Every 0.1 s: the wall clock, the film's
# position, the sound's position, the speed and whether it is paused.
# Needs: mpv, xvfb-run, ffmpeg. Usage: tools/clock_traces.sh [out dir] (default tests/data/clock)
set -e
out=${1:-tests/data/clock}; mkdir -p "$out"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
ffmpeg -loglevel error -y -f lavfi -i testsrc2=size=360x640:rate=30 -f lavfi -i sine=frequency=440:sample_rate=48000 \
  -t 40 -c:v libx264 -preset ultrafast -pix_fmt yuv420p -c:a aac -shortest "$tmp/clip.mp4"
cat > "$tmp/trace.lua" <<'LUA'
mp.add_periodic_timer(0.1, function()
  local p = mp.get_property_number("time-pos")
  local a = mp.get_property_number("audio-pts")
  if not p then return end
  print(string.format("T %.3f %.3f %s %.2f %s", mp.get_time(), p, a and string.format("%.3f", a) or "nan",
    mp.get_property_number("speed") or 1, mp.get_property("pause")))
end)
LUA
cat > "$tmp/poke.lua" <<'LUA'
mp.add_timeout(3, function() mp.commandv("seek", "10", "relative+exact") end)
mp.add_timeout(6, function() mp.set_property("pause", "yes") end)
mp.add_timeout(7, function() mp.set_property("pause", "no") end)
mp.add_timeout(9, function() mp.set_property("speed", "1.5") end)
mp.add_timeout(13, function() mp.commandv("seek", "-5", "relative") end)
mp.add_timeout(16, function() mp.set_property("speed", "1") end)
mp.add_timeout(18, function() mp.commandv("seek", "2", "absolute") end)
LUA
run() {  # name, seconds, mpv options...
  local name=$1 len=$2; shift 2
  timeout 90 xvfb-run -a -s "-screen 0 1280x1024x24" mpv --no-config --vo=gpu --gpu-api=opengl --gpu-sw=yes \
    --gpu-context=x11egl --opengl-swapinterval=0 --ao=null --script="$tmp/trace.lua" --length="$len" \
    --msg-level=all=warn,cplayer=warn,trace=info "$@" "$tmp/clip.mp4" 2>&1 | sed -n 's/.*trace\] T /T /p' | sed 's/[[:space:]]*$//' > "$out/$name.txt"
  echo "$name: $(wc -l < "$out/$name.txt") readings"
}
DS="--video-sync=display-resample --interpolation --tscale=oversample"
SMALL="--geometry=160x284 --autofit=160x284"
# must be left alone: the engine keeps the picture with the sound (presents ~1.3x the guess)
run quiet-holds 20 $DS --display-fps-override=165
run quiet-holds-pokes 26 $DS --display-fps-override=165 --script="$tmp/poke.lua"
run quiet-sound-pokes 26 --video-sync=audio $SMALL --script="$tmp/poke.lua"
# must be found: the picture ahead of the sound at the clock's pace, or the film running fast
run found-ahead-165 20 $DS --display-fps-override=165 $SMALL
run found-ahead-120 20 $DS --display-fps-override=120 $SMALL
run found-fast-60 20 $DS --display-fps-override=60 $SMALL
run found-fast-plain 20 --video-sync=display-resample --display-fps-override=165 --geometry=90x160 --autofit=90x160
