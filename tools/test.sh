#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/tests/obj build/tests/logs
# JOBS defaults to the machine's cores; JOBS=1 runs every step as before, one at a time.
jobs="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || nproc 2>/dev/null || echo 1)}"
[[ "$jobs" =~ ^[0-9]+$ ]] && ((jobs > 0)) || jobs=1
fail_marker=build/tests/.failed
rm -f "$fail_marker"
# the translation catalogs: complete, same placeholders, plural forms (also checked again in C++)
if command -v python3 >/dev/null; then python3 tools/gen_i18n.py --check; python3 tools/gen_remote_page.py --check; python3 tools/gen_latin_glyphs.py --check; fi
# Under MSYS2/MinGW the portable sources take their native Windows branches, which use the
# system's CNG and DPAPI. Elsewhere (the CI's Linux) these libraries do not exist.
libs=()
case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*) libs=(-lbcrypt -lcrypt32) ;;
esac
wait_slot() {
  while (( $(jobs -rp | wc -l) >= jobs )); do wait -n || true; done
}
objects=()
for source in src/core/*.cpp src/ui/*.cpp installer/setup_ui.cpp; do
  object="build/tests/obj/$(basename "${source%.cpp}").o"
  wait_slot
  ( g++ -std=c++20 -O2 -Wall -Wextra -c "$source" -o "$object" || { echo "FAILED compile $source" >&2; touch "$fail_marker"; } ) &
  objects+=("$object")
done
# the subtitle sync's speech detector (libfvad, C)
for source in third_party/libfvad/src/*.c third_party/libfvad/src/*/*.c; do
  object="build/tests/obj/fvad_$(basename "${source%.c}").o"
  wait_slot
  ( gcc -O2 -Ithird_party/libfvad/include -c "$source" -o "$object" || { echo "FAILED compile $source" >&2; touch "$fail_marker"; } ) &
  objects+=("$object")
done
wait
[[ -e "$fail_marker" ]] && exit 1

# One archive linked by all the tests: each pulls only the objects it uses.
rm -f build/tests/libcue.a
ar rcs build/tests/libcue.a "${objects[@]}"

tests=()
for source in tests/*_test.cpp; do
  [[ "$source" == tests/*_engine_test.cpp ]] && continue    # Windows only (real DLL)
  [[ "$source" == tests/ui_language_win_test.cpp ]] && continue  # Windows only (real language API)
  [[ "$source" == tests/recent_thumbs_win_test.cpp ]] && continue  # Windows only (WIC, the home's pictures on disk)
  [[ "$source" == tests/open_with_win_test.cpp ]] && continue  # Windows only (the registry, redirected)
  [[ "$source" == tests/remote_path_win_test.cpp ]] && continue  # Windows only (reparse points, resolved handles)
  [[ "$source" == tests/home_folder_win_test.cpp ]] && continue  # Windows only (the home's folder on a real disk)
  [[ "$source" == tests/update_verify_win_test.cpp ]] && continue  # Windows only (the update's signature, CNG)
  [[ "$source" == tests/sub_sync_scratch_win_test.cpp ]] && continue  # Windows only (the sync's scratch lock)
  tests+=("$source")
done
for source in "${tests[@]}"; do
  executable="build/tests/$(basename "${source%.cpp}")"
  wait_slot
  ( g++ -std=c++20 -O2 -D_USE_MATH_DEFINES "$source" build/tests/libcue.a ${libs[@]+"${libs[@]}"} -o "$executable" || { echo "FAILED compile $source" >&2; touch "$fail_marker"; } ) &
done
wait
[[ -e "$fail_marker" ]] && exit 1

rm -f build/tests/logs/* build/tests/logs/.* 2>/dev/null || true
for source in "${tests[@]}"; do
  executable="build/tests/$(basename "${source%.cpp}")"
  name="$(basename "${source%.cpp}")"
  log="build/tests/logs/$name.log"
  status="build/tests/logs/$name.status"
  wait_slot
  # (1.5, pull request #29) a test that hangs is named and stops the run, instead of holding it
  ( set +e; timeout -k 30 600 "$executable" >"$log" 2>&1; echo $? >"$status" ) &
done
wait
failed=0
for source in "${tests[@]}"; do
  name="$(basename "${source%.cpp}")"
  cat "build/tests/logs/$name.log"
  if [[ "$(cat "build/tests/logs/$name.status" 2>/dev/null)" != 0 ]]; then
    echo "FAILED $source (timeout or exit code)"
    failed=1
  fi
done
(( failed == 0 )) || exit 1

# Windows-native filesystem boundary: junctions and resolved handles (the portable path tests
# cover only the lexical half).
case "$(uname -s)" in
  MINGW*|MSYS*|CYGWIN*)
    g++ -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -DUNICODE -D_UNICODE \
      -D_WIN32_WINNT=0x0A00 -DNOMINMAX -c src/win/platform.cpp -o build/tests/obj/platform.o
    g++ -std=c++20 -O2 tests/remote_path_win_test.cpp build/tests/obj/platform.o "${objects[@]}" \
      ${libs[@]+"${libs[@]}"} -lole32 -lshell32 -luuid -lwindowscodecs -ldwmapi -lshcore \
      -lcomdlg32 -lwinmm -ladvapi32 -luser32 -lgdi32 -o build/tests/remote_path_win_test.exe
    build/tests/remote_path_win_test.exe
    g++ -std=c++20 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNOMINMAX tests/home_folder_win_test.cpp \
      src/win/home_folder_win.cpp "${objects[@]}" ${libs[@]+"${libs[@]}"} -o build/tests/home_folder_win_test.exe
    build/tests/home_folder_win_test.exe
    g++ -std=c++20 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNOMINMAX tests/update_verify_win_test.cpp \
      src/win/update_verify.cpp "${objects[@]}" -lbcrypt -lcrypt32 -o build/tests/update_verify_win_test.exe
    build/tests/update_verify_win_test.exe
    g++ -std=c++20 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNOMINMAX tests/sub_sync_scratch_win_test.cpp \
      "${objects[@]}" ${libs[@]+"${libs[@]}"} -o build/tests/sub_sync_scratch_win_test.exe
    build/tests/sub_sync_scratch_win_test.exe
    ;;
esac

# Headless transport methods with a fake engine/timer; no Win32 or renderer required.
if command -v python3 >/dev/null; then python3 tests/hidden_playback_test.py; python3 tests/update_sign_test.py; python3 tests/delay_directory_test.py; python3 tests/pe_identity_test.py; fi

# Deterministic production JavaScript transport regressions (no browser dependency).
if command -v node >/dev/null; then node tests/remote_lifecycle_test.cjs; node tests/remote_fetch_test.cjs; node tests/remote_auth_page_test.cjs; fi
