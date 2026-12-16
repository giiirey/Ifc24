#!/usr/bin/env bash
set -euo pipefail

APPIMAGE="${1:?usage: verify_linux_appimage.sh <path-to-AppImage> [fixture.ifc]}"
FIXTURE="${2:-tests/fixtures/minimal.ifc}"
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

APPIMAGE_ABS="$(realpath "$APPIMAGE")"
FIXTURE_ABS="$(realpath "$FIXTURE")"

WORK_DIR="$(mktemp -d)"
trap 'rm -rf "$WORK_DIR"' EXIT

(
    cd "$WORK_DIR"
    "$APPIMAGE_ABS" --appimage-extract >/dev/null
)

test -f "$WORK_DIR/squashfs-root/usr/lib/ifc24/libifc_wrapper.so"
if [[ ! -f "$WORK_DIR/squashfs-root/usr/lib/ifc24/libstdc++.so.6" ]]; then
    echo "WARNING: libstdc++.so.6 was not bundled in the AppImage" >&2
fi

# Run without host LD_LIBRARY_PATH so only libraries from the AppImage can satisfy
# the wrapper's dependencies (with FUSE-free extraction for CI runners).
env -u LD_LIBRARY_PATH PATH="/usr/bin:/bin" \
    APPIMAGE_EXTRACT_AND_RUN=1 \
    "$APPIMAGE_ABS" --ifc-self-test "$FIXTURE_ABS"

echo "AppImage self-test passed: $APPIMAGE_ABS"
