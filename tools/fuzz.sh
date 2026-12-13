#!/usr/bin/env bash
# Random-input runs under AddressSanitizer + UBSan (Linux, g++): the player and the home with
# odd values (NaN, infinite or huge times, broken UTF-8, tiny windows, the mini player, every
# interface size), the scenes and the welcome at any size, and everything the network can send
# the phone remote (HTTP, WebSocket frames, JSON, the signed header, file names), and (1.5) the
# readers of a person's files inside Cue (a song's cover, a film's header and index, the sync's
# subtitles, state.json), from small files of each kind and, with ffmpeg here, real ones.
# Each seed is reproducible: tools/fuzz.sh [seeds] [first-seed]. A seed that does not finish in
# its time is reported as a hang (that is how the frozen "up next" in a short window was found).
set -u
cd "$(dirname "$0")/.."
seeds=${1:-6}; first=${2:-1}
out=build/fuzz; mkdir -p $out/obj
F="-std=c++20 -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=undefined"
objs=()
# (a header or a generated table newer than an object rebuilds it too: the translations live in
# i18n_catalog.inc, which i18n.cpp includes)
newest=$(ls -t src/*/*.h src/*/*.inc | head -1)
for src in src/core/*.cpp src/ui/*.cpp; do
  o=$out/obj/$(basename "${src%.cpp}").o
  [[ $o -nt $src && $o -nt $newest ]] || g++ $F -c "$src" -o "$o" || { echo "FAILED compile $src"; exit 1; }
  objs+=("$o")
done
# the subtitle sync's speech detector (libfvad, C), as tools/test.sh links it
for c in third_party/libfvad/src/*.c third_party/libfvad/src/*/*.c; do
  o=$out/obj/fvad_$(basename "${c%.c}").o
  [[ $o -nt $c ]] || gcc -O1 -g -fsanitize=address,undefined -Ithird_party/libfvad/include -c "$c" -o "$o" || { echo "FAILED compile $c"; exit 1; }
  objs+=("$o")
done
export ASAN_OPTIONS=${ASAN_OPTIONS:-detect_leaks=1} UBSAN_OPTIONS=${UBSAN_OPTIONS:-print_stacktrace=1}
bad=0
# (1.5) real files for fuzz_files to break: a film with text and ASS subtitles (Matroska, MP4),
# songs with covers (MP3, FLAC, M4A), an Opus, a Theora and a WebM. Made once; none without ffmpeg
seeds_dir=$out/seeds
if command -v ffmpeg >/dev/null && [[ ! -f $seeds_dir/done ]]; then
  mkdir -p $seeds_dir
  ( cd $seeds_dir && q="-y -loglevel error" && A="-f lavfi -t 1 -i sine=f=330:sample_rate=22050"
    printf '1\n00:00:00,500 --> 00:00:01,500\n<i>Ol\xc3\xa1</i> mundo\n\n2\n00:00:02,000 --> 00:00:02,800\n{\\an8}segunda\n\n' > s.srt
    ffmpeg $q -f lavfi -t 3 -i testsrc=size=160x90:rate=10 -f lavfi -t 3 -i sine=sample_rate=8000 -c:v libx264 -g 10 -c:a aac v.mp4 &&
    ffmpeg $q -i v.mp4 -i s.srt -map 0 -map 1 -c copy -c:s srt -metadata:s:s:0 language=por s.mkv &&
    ffmpeg $q -i v.mp4 -i s.srt -map 0 -map 1 -c copy -c:s ass a.mkv &&
    ffmpeg $q -i v.mp4 -i s.srt -map 0 -map 1 -c copy -c:s mov_text t.mp4 &&
    ffmpeg $q -f lavfi -i color=red:size=64x64 -frames:v 1 c.png &&
    ffmpeg $q $A -i c.png -map 0 -map 1 -c:a libmp3lame -c:v copy -id3v2_version 3 m.mp3 &&
    ffmpeg $q $A -i c.png -map 0 -map 1 -c:a flac -c:v copy -disposition:v attached_pic f.flac &&
    ffmpeg $q $A -i c.png -map 0 -map 1 -c:a aac -c:v copy -disposition:v attached_pic k.m4a
    ffmpeg $q -f lavfi -t 1 -i sine=sample_rate=48000 -c:a libopus o.opus
    ffmpeg $q -f lavfi -t 1 -i testsrc=size=64x48:rate=5 -c:v libtheora th.ogv
    ffmpeg $q -f lavfi -t 2 -i testsrc=size=160x90:rate=10 -c:v libvpx -g 5 w.webm
    touch done ) > /dev/null 2>&1
fi
run() {  # name, rounds/iterations, time limit[, more arguments]
  g++ $F tools/fuzz_$1.cpp "${objs[@]}" -o $out/fuzz_$1 || { echo "FAILED compile fuzz_$1"; bad=1; return; }
  for ((s = first; s < first + seeds; ++s)); do
    timeout $3 $out/fuzz_$1 $s $2 "${@:4}" > $out/$1-$s.log 2>&1; st=$?
    if [[ $st == 124 ]]; then echo "HANG fuzz_$1 seed $s"; bad=1
    elif [[ $st != 0 ]] || grep -q "Sanitizer\|runtime error" $out/$1-$s.log; then
      echo "FAILED fuzz_$1 seed $s: $(grep -m2 -E 'ERROR|runtime error' $out/$1-$s.log | tr '\n' ' ')"; bad=1
    fi
  done
}
run play 25 300
run views 10 300
run proto 100000 600
run files 40000 600 $seeds_dir
[[ $bad == 0 ]] && echo "fuzz: $seeds seeds of each, clean" || exit 1
