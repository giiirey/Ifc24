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

python3 - "$RUNTIME_ABS" "$CONFIG_FILE" <<'PY'
import json
import os
import sys

runtime_dir, config_file = sys.argv[1], sys.argv[2]
files = {"/usr/lib/ifc24": runtime_dir}

# Also put the conda C++ runtime next to the other bundled libraries. AppRun
# adds usr/lib to LD_LIBRARY_PATH, so GTK/WebKit and our wrapper agree on the
# same (newer) libstdc++ on older distributions such as Ubuntu 22.04.
for name in ("libstdc++.so.6", "libgcc_s.so.1"):
    path = os.path.join(runtime_dir, name)
    if os.path.exists(path):
        files[f"/usr/lib/{name}"] = os.path.realpath(path)

with open(config_file, "w", encoding="utf-8") as handle:
    json.dump({"bundle": {"linux": {"appimage": {"files": files}}}}, handle, indent=2)
PY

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
