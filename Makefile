# MinGW-w64 build (also works as a cross-compile from Linux).
# On Windows (MSYS2/MinGW) run: make CROSS=
CROSS ?= x86_64-w64-mingw32-
CXX := $(CROSS)g++
CC := $(CROSS)gcc
WINDRES := $(CROSS)windres
NM := $(CROSS)nm
DLLTOOL := $(CROSS)dlltool
OFFICIAL ?= 0
# STORE=1: the Microsoft Store edition (no GitHub updater; file types come from the MSIX manifest)
STORE ?= 0
CXXFLAGS = -DCUE_OFFICIAL_BUILD=$(OFFICIAL) -DCUE_STORE_BUILD=$(STORE) -MMD -MP -std=c++20 -O2 -flto -ffunction-sections -fdata-sections -Wall -Wextra -Wno-missing-field-initializers -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -D_WIN32_WINNT=0x0A00 -DNOMINMAX
LDFLAGS = -flto=2 -Wl,--gc-sections -municode -mwindows -static -static-libgcc -static-libstdc++ -s
# (1.5, 12/12) the delay-load descriptors' end (src/win/delay_end.S), kept by --gc-sections
DELAY_END = -Wl,--undefined=__cue_delay_import_end
# (1.5, security) Windows DLLs that are not KnownDLLs are delay-loaded: the loader would look for
# them beside Cue.exe first, before anything of Cue runs; delay-loaded, each is loaded at its first
# call, after main() has made the process prefer System32's copy (docs/SECURITY.md). Every other
# import must be a KnownDLL: the link checks it (tools/check_imports.py)
DELAY_DLLS = dwmapi shcore winmm winhttp bcrypt iphlpapi crypt32
DELAY_LIBS = $(patsubst %,build/delay/lib%_delay.a,$(DELAY_DLLS))
LIBS = $(DELAY_LIBS) -ldelayimp -lole32 -lshell32 -luuid -lcomdlg32 -lwindowscodecs -lws2_32
SRC = $(wildcard src/core/*.cpp) $(wildcard src/ui/*.cpp) $(wildcard src/win/*.cpp)
# the speech detector of the subtitle sync (libfvad: WebRTC's, BSD-3-Clause, C)
FVAD_SRC = $(wildcard third_party/libfvad/src/*.c) $(wildcard third_party/libfvad/src/*/*.c)
OBJ = $(patsubst src/%.cpp,build/obj/%.o,$(SRC)) $(patsubst third_party/libfvad/src/%.c,build/obj/fvad/%.o,$(FVAD_SRC)) build/obj/res.o build/obj/win/delay_end.o

VERSION := $(shell sed -n 's/^\#define CUE_VERSION "\(.*\)"/\1/p' src/core/version.h)
# The Store wants four parts, the last 0, even when the version has two (1.4 -> 1.4.0.0).
VERSION_PARTS = $(shell sed -n 's/^\#define CUE_VERSION_\(MAJOR\|MINOR\|PATCH\) \([0-9]*\)/\2/p' src/core/version.h)
MSIX_VERSION := $(subst $(eval) ,.,$(strip $(VERSION_PARTS))).0

all: build/Cue/Cue.exe

# Optional console diagnostic, kept outside the installed application.
preview-benchmark: build/cue-preview-bench.exe

build/cue-preview-bench.exe: tools/preview_benchmark.cpp src/core/preview_protocol.h src/core/preview_timeline.h
	@mkdir -p build
	$(CXX) -std=c++20 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNOMINMAX -municode -static -s $< -o $@

# Optional console diagnostic: do a film's keyframes fall on its cuts? (the room's light, 27/11)
keyframe-cuts: build/cue-cortes.exe

build/cue-cortes.exe: tools/keyframe_cuts.cpp src/core/keyframe_index.h
	@mkdir -p build
	$(CXX) -std=c++20 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNOMINMAX -municode -static -s $< -o $@

# Optional measuring tool: the volume normalizer candidates on real films, through the engine (1.5)
sound-level: build/cue-som.exe

build/cue-som.exe: tools/medir_som/medir_som.cpp $(FVAD_SRC)
	@mkdir -p build/obj/som
	for f in $(FVAD_SRC); do $(CC) -O2 -Ithird_party/libfvad/include -c $$f -o build/obj/som/$$(basename $${f%.c}).o || exit 1; done
	$(CXX) -std=c++20 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNOMINMAX -Ithird_party/libfvad/include -municode -static -s $< build/obj/som/*.o -o $@

# (1.5) The author signs an update on his own PC with a double click (tools/sign_update_win.cpp):
# the same signature as tools/sign_update.py, with Windows' own cryptography, nothing to install
sign-tool: build/assinar-atualizacao.exe

build/assinar-atualizacao.exe: tools/sign_update_win.cpp src/core/update_sign.cpp src/core/update_sign.h src/win/update_verify.cpp src/win/update_verify.h
	@mkdir -p build
	$(CXX) -std=c++20 -O2 -Wall -Wextra -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNOMINMAX -municode -mwindows -static -s \
	  tools/sign_update_win.cpp src/core/update_sign.cpp src/win/update_verify.cpp -lbcrypt -lcrypt32 -lcomdlg32 -lshell32 -o $@

.PHONY: FORCE
build/identity: FORCE
	@mkdir -p build
	@echo $(OFFICIAL) $(STORE) | cmp -s - $@ || echo $(OFFICIAL) $(STORE) > $@

$(OBJ) $(SETUP_OBJ): build/identity src/core/build_identity.h

# (1.5) The subtitle service's key (OpenSubtitles): osdb.key beside this file, kept out of the
# repository (.gitignore). Only letters and digits are taken. No key, no online search: the build
# still works and the "online" row never shows. build/osdb remembers whether one was used (not
# the key), so adding or removing it rebuilds the one file that reads it.
OSDB_KEY := $(shell tr -cd 'A-Za-z0-9' < osdb.key 2>/dev/null)
build/osdb: FORCE
	@mkdir -p build
	@echo $(if $(OSDB_KEY),$(shell printf %s '$(OSDB_KEY)' | sha256sum | cut -c1-16),none) | cmp -s - $@ || \
	  echo $(if $(OSDB_KEY),$(shell printf %s '$(OSDB_KEY)' | sha256sum | cut -c1-16),none) > $@
build/obj/win/sub_online.o: build/osdb
# (1.5, security) not as plain text in Cue.exe: mixed with a pad (sub_online.cpp undoes it), so a
# look at the file's text does not show it. It does not hide it from someone who sets out to find
# it (no app's key can be): it keeps it out of casual reach
OSDB_HEX := $(if $(OSDB_KEY),$(shell python3 -c "import sys;k=sys.argv[1].encode();p=b'cue.tinypeep.1.5';print(bytes(c^p[i%len(p)]^(i*37&255) for i,c in enumerate(k)).hex())" '$(OSDB_KEY)'),)
build/obj/win/sub_online.o: CXXFLAGS += -DCUE_OSDB_KEY_HEX='"$(OSDB_HEX)"'

build/obj/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/obj/win/delay_end.o: src/win/delay_end.S
	@mkdir -p $(dir $@)
	$(CC) -c $< -o $@

build/obj/fvad/%.o: third_party/libfvad/src/%.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -flto -ffunction-sections -fdata-sections -Ithird_party/libfvad/include -c $< -o $@

build/obj/res.o: res/cue.rc res/cue.ico res/cue-audio.ico res/cue.manifest src/core/version.h build/identity
	@mkdir -p $(dir $@)
	$(WINDRES) -DCUE_OFFICIAL_BUILD=$(OFFICIAL) -DCUE_STORE_BUILD=$(STORE) -I res res/cue.rc -O coff -o $@.tmp
	mv $@.tmp $@

# A delay-load library for one Windows DLL, made from MinGW's own import library (every function
# it names), so Cue can call any of them as before
build/delay/lib%_delay.a:
	@mkdir -p build/delay
	{ echo "LIBRARY $*.dll"; echo "EXPORTS"; $(NM) -g "$$($(CXX) -print-file-name=lib$*.a)" | \
	  awk '$$2 == "I" && $$3 ~ /^__imp_/ { sub(/^__imp_/, "", $$3); print $$3 }' | sort -u; } > build/delay/$*.def
	test $$(wc -l < build/delay/$*.def) -gt 2
	$(DLLTOOL) --input-def build/delay/$*.def --dllname $*.dll --output-delaylib $@

build/Cue/Cue.exe: $(OBJ) $(DELAY_LIBS) tools/check_imports.py tools/delay_directory.py
	@mkdir -p build/Cue/fonts
	$(CXX) $(OBJ) -o $@ $(LDFLAGS) $(DELAY_END) $(LIBS)
	python3 tools/delay_directory.py $@ $(DELAY_DLLS)
	python3 tools/check_imports.py --known-only --delay="$(DELAY_DLLS)" $@
	cp assets/fonts/*.ttf build/Cue/fonts/
	mkdir -p build/Cue/licenses && cp assets/fonts/*.txt build/Cue/licenses/
	cp third_party/fusion-pixel-font/OFL.txt build/Cue/licenses/FusionPixel-OFL.txt
	cp third_party/libfvad/LICENSE build/Cue/licenses/libfvad-LICENSE.txt
	cp third_party/libfvad/PATENTS build/Cue/licenses/libfvad-PATENTS.txt
	cp docs/LICENSES.md build/Cue/LICENSES.md
	cp docs/ASSETS.md build/Cue/ASSETS.md
	cp docs/SECURITY.md build/Cue/SECURITY.md
	mkdir -p build/Cue/sources && cp res/sources-README.txt build/Cue/sources/README.txt
	cp LICENSE COPYRIGHT.md NOTICE.md docs/BRANDING.md docs/VALIDATION.md build/Cue/
	mkdir -p build/Cue/docs && cp docs/*.md build/Cue/docs/
	mkdir -p build/Cue/third_party && cp -r third_party/libmpv build/Cue/third_party/

# ── installer ──────────────────────────────────────────────────────
# make setup: build/Cue must hold libmpv-2.dll (tools/fetch-libmpv.ps1 or the 1.0 package)
SETUP_SRC = installer/setup.cpp installer/setup_ui.cpp src/ui/gfx.cpp src/ui/face.cpp src/core/release.cpp src/core/json.cpp \
            src/core/i18n.cpp src/win/ui_language.cpp
SETUP_OBJ = $(patsubst %.cpp,build/setup/obj/%.o,$(SETUP_SRC)) build/setup/obj/LzmaDec.o build/setup/obj/setup_res.o
$(SETUP_OBJ): build/identity src/core/build_identity.h
# (1.5, security: only KnownDLLs are imported; dwmapi and shcore are loaded from System32 when used, see tools/check_imports.py)
SETUP_LIBS = -lole32 -lshell32 -luuid -lgdi32 -luser32 -ladvapi32

build/setup/obj/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

build/setup/obj/LzmaDec.o: installer/lzma/LzmaDec.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -flto -c $< -o $@

build/setup/obj/setup_res.o: installer/setup.rc installer/setup.manifest res/cue.ico src/core/version.h
	@mkdir -p $(dir $@)
	$(WINDRES) -DCUE_OFFICIAL_BUILD=$(OFFICIAL) -I installer installer/setup.rc -O coff -o $@

build/setup/stub.exe: $(SETUP_OBJ) tools/check_imports.py
	$(CXX) $(SETUP_OBJ) -o $@ $(LDFLAGS) $(SETUP_LIBS)
	python3 tools/check_imports.py --known-only $@

setup: build/Cue/Cue.exe build/setup/stub.exe
	@test "$(STORE)" = 0 || { echo 'make setup builds the GitHub edition: run it without STORE=1'; exit 1; }
	@# (the documents again: they were copied only when Cue.exe was linked, so an edit to them
	@# alone reached the installer late)
	cp docs/LICENSES.md build/Cue/LICENSES.md && cp docs/ASSETS.md build/Cue/ASSETS.md && cp docs/SECURITY.md build/Cue/SECURITY.md
	cp res/sources-README.txt build/Cue/sources/README.txt
	cp LICENSE COPYRIGHT.md NOTICE.md docs/BRANDING.md docs/VALIDATION.md build/Cue/ && cp docs/*.md build/Cue/docs/
	mkdir -p build/Cue/third_party && cp -r third_party/libmpv build/Cue/third_party/
	python3 tools/make_setup.py build/Cue build/setup/stub.exe dist/Cue-$(VERSION)-Setup.exe

# ── Microsoft Store package ────────────────────────────────────────
# make msix: builds the Store edition (OFFICIAL=1 STORE=1) into build/Cue and packages it as
# dist/Cue-<version>-Store-x64.msix (unsigned: Partner Center signs it). build/Cue must hold
# libmpv-2.dll, as for make setup. Run make OFFICIAL=1 afterwards to get the GitHub edition back.
msix:
	$(MAKE) OFFICIAL=1 STORE=1 build/Cue/Cue.exe
	cp docs/LICENSES.md build/Cue/LICENSES.md && cp docs/ASSETS.md build/Cue/ASSETS.md && cp docs/SECURITY.md build/Cue/SECURITY.md
	cp res/sources-README.txt build/Cue/sources/README.txt
	cp LICENSE COPYRIGHT.md NOTICE.md docs/BRANDING.md docs/VALIDATION.md build/Cue/ && cp docs/*.md build/Cue/docs/
	mkdir -p build/Cue/third_party && cp -r third_party/libmpv build/Cue/third_party/
	python3 tools/make_msix.py --build build/Cue --version $(MSIX_VERSION) --layout build/msix-layout --out dist/Cue-$(VERSION)-Store-x64.nopri.msix
	@echo "Next, on Windows: tools\\make_msix.ps1 -Layout build\\msix-layout -Msix dist\\Cue-$(VERSION)-Store-x64.msix (MakePri + MakeAppx: the package for Partner Center)"

clean:
	rm -rf build

# ── translations ───────────────────────────────────────────────────
# i18n/*.json -> src/core/strings.h + src/core/i18n_catalog.inc (checked in, like assets.inc)
i18n:
	python3 tools/gen_i18n.py

.PHONY: all clean setup msix i18n sign-tool

-include $(OBJ:.o=.d) $(SETUP_OBJ:.o=.d)
