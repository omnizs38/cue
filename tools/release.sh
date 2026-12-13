#!/usr/bin/env bash
# Publish a GitHub release used by Cue's updater.
# 1. Update src/core/version.h.
# 2. Place the matching libmpv-2.dll in build/Cue/.
# 3. Put the author's update key beside the Makefile as update-key.pem (never committed; the
#    principal, or the reserve: docs/SECURITY.md). Without it nothing is published.
# 4. Run bash tools/release.sh (make, MinGW-w64, Python 3 with cryptography, authenticated gh).
# Builds the installer, signs it for the updater (Cue-<v>-Setup.exe.sig: Cue 1.5 and later install
# nothing unsigned), attaches matching engine sources, and uses GitHub's generated source archives
# for Cue. The updater checks GitHub's SHA-256 and the author's signature.
set -euo pipefail
cd "$(dirname "$0")/.."
VERSION=$(sed -n 's/^#define CUE_VERSION "\(.*\)"/\1/p' src/core/version.h)
REPO=$(sed -n 's/^#define CUE_UPDATE_REPO "\(.*\)"/\1/p' src/core/version.h)
ENGINE_SRC=${ENGINE_SRC:-sources/Cue-Engine-Source.zip}
echo "Cue $VERSION -> github.com/$REPO"
[[ -f "$ENGINE_SRC" ]] || { echo "Missing engine sources: $ENGINE_SRC" >&2; exit 1; }
python3 tools/sign_update.py --check-key || { echo "update-key.pem is missing or not a key Cue carries" >&2; exit 1; }

bash tools/test.sh
make OFFICIAL=1 -j"$(nproc)"
make OFFICIAL=1 setup
mkdir -p dist
NOTES=$(awk "/^## $VERSION/{f=1;next}/^## /{f=0}f" docs/CHANGELOG.md)
ENGINE_DEST="dist/Cue-$VERSION-Engine-Source.zip"
if [[ ! "$ENGINE_SRC" -ef "$ENGINE_DEST" ]]; then cp "$ENGINE_SRC" "$ENGINE_DEST"; fi
python3 tools/verify_release.py "dist/Cue-$VERSION-Setup.exe" "$ENGINE_DEST" build/Cue
python3 tools/sign_update.py "dist/Cue-$VERSION-Setup.exe"
python3 tools/sign_update.py --verify "dist/Cue-$VERSION-Setup.exe"
ASSETS=("dist/Cue-$VERSION-Setup.exe" "dist/Cue-$VERSION-Setup.exe.sig" "dist/Cue-$VERSION-Setup.exe.sha256" "$ENGINE_DEST")
gh release create "v$VERSION" "${ASSETS[@]}" --repo "$REPO" --title "Cue $VERSION" --notes "$NOTES"
echo "published: https://github.com/$REPO/releases/tag/v$VERSION"
