@echo off
rem Build with MSVC. Run from "x64 Native Tools Command Prompt for VS".
rem   build.bat            community build
rem   build.bat official   GitHub edition (.tinypeep release)
rem   build.bat store      Microsoft Store edition (then: python tools\make_msix.py ...)
setlocal
set CUEDEFS=
if /i "%~1"=="official" set CUEDEFS=/DCUE_OFFICIAL_BUILD=1
if /i "%~1"=="store" set CUEDEFS=/DCUE_OFFICIAL_BUILD=1 /DCUE_STORE_BUILD=1
rem objects from another edition must not be reused
if exist build\obj\*.obj del /q /s build\obj\*.obj
if not exist build\obj mkdir build\obj
if not exist build\obj\fvad mkdir build\obj\fvad
if not exist build\Cue\fonts mkdir build\Cue\fonts
rem the subtitle sync's speech detector (libfvad, C; pull request #29, omnizs38)
for /r third_party\libfvad\src %%f in (*.c) do cl /nologo /O2 /c "%%f" /Ithird_party\libfvad\include /Fobuild\obj\fvad\ || exit /b 1
rc /nologo %CUEDEFS% /I res /fo build\obj\cue.res res\cue.rc || exit /b 1
rem (1.5, 12/12) each folder into its own objects: src\core\sub_sync.cpp and src\win\sub_sync.cpp
rem would both be build\obj\sub_sync.obj, the second over the first
for %%d in (core ui win) do (
  if not exist build\obj\%%d mkdir build\obj\%%d
  cl /nologo %CUEDEFS% /std:c++20 /O2 /GL /Gy /Gw /EHsc /utf-8 /W4 /wd4100 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /D_WIN32_WINNT=0x0A00 /DNOMINMAX ^
    /c /Fobuild\obj\%%d\ src\%%d\*.cpp || exit /b 1
)
rem (1.5, security, as the Makefile: docs/SECURITY.md) the Windows DLLs that are not KnownDLLs are
rem delay-loaded, so none is ever looked for beside Cue.exe
link /nologo /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /MANIFEST:NO /OUT:build\Cue\Cue.exe ^
  build\obj\core\*.obj build\obj\ui\*.obj build\obj\win\*.obj build\obj\fvad\*.obj build\obj\cue.res ^
  dwmapi.lib ole32.lib shell32.lib uuid.lib shcore.lib user32.lib gdi32.lib advapi32.lib winmm.lib windowscodecs.lib winhttp.lib bcrypt.lib ws2_32.lib iphlpapi.lib crypt32.lib comdlg32.lib ^
  delayimp.lib /DELAYLOAD:dwmapi.dll /DELAYLOAD:shcore.dll /DELAYLOAD:winmm.dll /DELAYLOAD:winhttp.dll /DELAYLOAD:bcrypt.dll /DELAYLOAD:iphlpapi.dll /DELAYLOAD:crypt32.dll || exit /b 1
copy /y assets\fonts\*.ttf build\Cue\fonts\ >nul
if not exist build\Cue\licenses mkdir build\Cue\licenses
copy /y assets\fonts\*.txt build\Cue\licenses\ >nul
copy /y third_party\fusion-pixel-font\OFL.txt build\Cue\licenses\FusionPixel-OFL.txt >nul
copy /y third_party\libfvad\LICENSE build\Cue\licenses\libfvad-LICENSE.txt >nul
copy /y third_party\libfvad\PATENTS build\Cue\licenses\libfvad-PATENTS.txt >nul
copy /y docs\LICENSES.md build\Cue\ >nul
copy /y docs\ASSETS.md build\Cue\ >nul
copy /y docs\SECURITY.md build\Cue\ >nul
if not exist build\Cue\sources mkdir build\Cue\sources
copy /y res\sources-README.txt build\Cue\sources\README.txt >nul
copy /y LICENSE build\Cue\ >nul
copy /y COPYRIGHT.md build\Cue\ >nul
copy /y NOTICE.md build\Cue\ >nul
copy /y docs\BRANDING.md build\Cue\ >nul
copy /y docs\VALIDATION.md build\Cue\ >nul
xcopy /y /i docs\*.md build\Cue\docs\ >nul
xcopy /y /e /i third_party\libmpv build\Cue\third_party\libmpv >nul
if not exist build\Cue\libmpv-2.dll echo Missing libmpv-2.dll in build\Cue. Run tools\fetch-libmpv.ps1
echo ok: build\Cue\Cue.exe
