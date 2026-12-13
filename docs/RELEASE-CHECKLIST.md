# Release process

1. Set the version in `src/core/version.h` and add its changelog entry.
2. Run `bash tools/test.sh`; regenerate and verify localization and embedded pages. Before a release, also `bash tools/sanitize.sh` (every test under AddressSanitizer, LeakSanitizer and UBSan; about an hour).
3. Build application and installer with MinGW-w64 or the documented Windows tools.
   Official .tinypeep releases use `make OFFICIAL=1` and `make OFFICIAL=1 setup`.
4. Exercise playback, audio tracks, subtitles, queue/EOF, rapid file changes,
   fullscreen, resize/DPI, remote pairing/revocation and installer/uninstaller on
   native Windows. Record results and remaining limits in `VALIDATION.md`.
5. Package the application source without build output, caches, local state,
   logs, sample media or credentials. Preserve third-party sources and notices.
6. Sign the installer for Cue's updater (1.5; `src/core/update_sign.h`, `docs/SECURITY.md`):
   `assinar-atualizacao.exe` (`make sign-tool`) on the author's PC, with the principal key, or
   `python3 tools/sign_update.py`; it writes `Cue-<version>-Setup.exe.sig` beside the installer
   and checks it (`--conferir`). A release without it is never installed by Cue: its page opens.
7. Attach `Cue-<version>-Setup.exe`, its `.sig`, its SHA-256 and the matching
   `Cue-<version>-Engine-Source.zip` to the same GitHub release, tagged `v<version>`. Tag the
   exact application source revision. Verify installed `sources/README.txt` matches it.
   `python3 tools/verify_release.py` checks the installer, its contents and the source package.
8. Keep source downloads available beside the binaries. Publish only after the
   native release checks are complete. Source/local builds identify themselves
   as unofficial by default; see [BRANDING.md](BRANDING.md).

Current build evidence and unexecuted checks: [VALIDATION.md](VALIDATION.md).
Cross-compilation and portable tests do not measure native GPU frame pacing,
codec memory, Narrator or real-phone behavior. The installers carry no Authenticode signature (Windows SmartScreen may warn on a first
download); updates are signed for Cue's own updater from 1.5 on.
