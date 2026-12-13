#!/usr/bin/env bash
# The 15 tests that only run on Windows (the real engine DLL, the registry, reparse points, CNG...),
# built for Windows from Linux with MinGW-w64, with the media the engine tests open:
#   bash tools/build_windows_tests.sh <folder>
# <folder> gets the 15 .exe and midia\ (tools/make_test_media.py, needs ffmpeg). On the PC,
# rodar-testes-windows.bat (beside libmpv-2.dll) runs them all and says "ok" or which failed.
# Under Wine they pass too (Wine is not Windows: on a real PC is what counts).
set -u
cd "$(dirname "$0")/.."
out=${1:?folder}
CXX=${CXX:-x86_64-w64-mingw32-g++-posix}; CC=${CC:-x86_64-w64-mingw32-gcc-posix}
F="-std=c++20 -O2 -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNOMINMAX"
APPF="$F -DWIN32_LEAN_AND_MEAN -DCUE_OFFICIAL_BUILD=0 -DCUE_STORE_BUILD=0"
obj=build/windows-tests; mkdir -p $obj/obj $obj/winobj $obj/logs "$out"
newest=$(ls -t src/*/*.h src/*/*.inc | head -1)
objs=(); winobjs=()
for src in src/core/*.cpp src/ui/*.cpp installer/setup_ui.cpp; do
  o=$obj/obj/$(basename "${src%.cpp}").o
  [[ $o -nt $src && $o -nt $newest ]] || $CXX $F -c "$src" -o "$o" || { echo "FAILED compile $src"; exit 1; }
  objs+=("$o")
done
for src in third_party/libfvad/src/*.c third_party/libfvad/src/*/*.c; do
  o=$obj/obj/fvad_$(basename "${src%.c}").o
  [[ $o -nt $src ]] || $CC -O2 -Ithird_party/libfvad/include -c "$src" -o "$o" || exit 1
  objs+=("$o")
done
$CXX $F -c tools/wintest_quiet.cpp -o $obj/obj/wintest_quiet.o && objs+=($obj/obj/wintest_quiet.o)
# the app's own Windows files but main.cpp, for the tests against the engine (mpv.cpp's hooks)
for src in src/win/*.cpp; do
  [[ $src == src/win/main.cpp ]] && continue
  o=$obj/winobj/$(basename "${src%.cpp}").o
  [[ $o -nt $src && $o -nt $newest ]] || $CXX $APPF -c "$src" -o "$o" || { echo "FAILED compile $src"; exit 1; }
  winobjs+=("$o")
done
LIBS="-lbcrypt -lcrypt32 -lole32 -loleaut32 -lshell32 -luuid -lwindowscodecs -ldwmapi -lshcore -lcomdlg32 -lwinmm -ladvapi32 -luser32 -lgdi32 -lpsapi -lwinhttp -liphlpapi -lws2_32 -lpowrprof -lsetupapi -lversion -limm32 -ldxgi -ld3d11 -ld2d1 -ldwrite -lavrt -lmfplat -lmfuuid -lpropsys -lntdll -lwtsapi32 -luxtheme -lcomctl32"
bad=0
build() {  # name, extra sources...
  local name=$1; shift
  local mu=(); grep -q "wmain" "tests/${name}_test.cpp" && mu=(-municode)
  if $CXX $F "${mu[@]}" "tests/${name}_test.cpp" "$@" "${objs[@]}" -static $LIBS -s -o "$out/${name}_test.exe" 2> "$obj/logs/$name.log"; then echo "built $name"
  else echo "FAILED $name: $(grep -m3 -E 'error|undefined' "$obj/logs/$name.log" | cut -c1-220)"; bad=1; fi
}
for e in audio_engine audio_switch_engine hdr_engine ogg_engine tracks_engine overlay_engine thumb_client_engine; do build $e "${winobjs[@]}"; done
build home_folder_win src/win/home_folder_win.cpp
build open_with_win src/win/platform.cpp
build recent_thumbs_win src/win/recent_thumbs.cpp src/win/cover_image.cpp src/win/platform.cpp
build remote_path_win src/win/platform.cpp
build sub_sync_scratch_win
build ui_language_win src/win/ui_language.cpp
build update_verify_win src/win/update_verify.cpp
# (1.5, 12/12) its Windows half (a state.json held with no sharing, pull request #29) runs only there
build state_limits
python3 tools/make_test_media.py "$out/midia" >/dev/null || { echo "FAILED media (ffmpeg)"; bad=1; }
[[ $bad == 0 ]] && echo "windows tests: 15 built in $out" || exit 1
