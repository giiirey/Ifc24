#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

RUNTIME_DIR="${1:-runtime-libs/linux}"
if [[ ! -d "$RUNTIME_DIR" || ! -f "$RUNTIME_DIR/libifc_wrapper.so" ]]; then
    echo "ERROR: staged runtime libraries not found in $RUNTIME_DIR" >&2
    echo "Run scripts/stage_linux_libs.sh first." >&2
    exit 1
fi

RUNTIME_ABS="$(realpath "$RUNTIME_DIR")"
CONFIG_FILE="$(mktemp)"
trap 'rm -f "$CONFIG_FILE"' EXIT

cat >"$CONFIG_FILE" <<EOF
{
  "bundle": {
    "linux": {
      "appimage": {
        "files": {
          "/usr/lib/ifc24": "$RUNTIME_ABS"
        }
      }
    }
  }
}
EOF

if command -v tauri >/dev/null 2>&1; then
    TAURI_CLI=(tauri)
else
    TAURI_CLI=(cargo tauri)
fi

"${TAURI_CLI[@]}" build --bundles appimage --config "$CONFIG_FILE"

VERSION="${VERSION:-$(python3 -c 'import json; print(json.load(open("tauri.conf.json"))["version"])')}"
APPIMAGE="$(find target/release/bundle/appimage -maxdepth 1 -type f -name '*.AppImage' | head -n 1)"
if [[ -z "$APPIMAGE" || ! -f "$APPIMAGE" ]]; then
    echo "ERROR: Tauri did not produce an AppImage" >&2
    exit 1
fi

mkdir -p dist
DEST="dist/IFC24-${VERSION}-linux-x86_64.AppImage"
cp -f "$APPIMAGE" "$DEST"
echo "Created $DEST"
