#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT_DIR"

BINARY="${1:-target/release/ifctauri}"
RUNTIME_DIR="${2:-runtime-libs/linux}"
OUTPUT_DIR="${3:-dist}"
VERSION="${VERSION:-$(python3 -c 'import json; print(json.load(open("tauri.conf.json"))["version"])')}"

if [[ ! -f "$BINARY" ]]; then
    echo "ERROR: executable not found: $BINARY" >&2
    exit 1
fi
if [[ ! -d "$RUNTIME_DIR" || ! -f "$RUNTIME_DIR/libifc_wrapper.so" ]]; then
    echo "ERROR: staged runtime libraries not found in $RUNTIME_DIR" >&2
    exit 1
fi
if ! command -v patchelf >/dev/null 2>&1; then
    echo "ERROR: patchelf is required" >&2
    exit 1
fi

bundle_name="IFC24-${VERSION}-linux-x86_64"
stage_dir="$OUTPUT_DIR/$bundle_name"
archive="$OUTPUT_DIR/${bundle_name}.tar.gz"

rm -rf "$stage_dir"
mkdir -p "$stage_dir/bin" "$stage_dir/lib/ifc24"

cp -L "$BINARY" "$stage_dir/bin/ifctauri"
cp -L "$RUNTIME_DIR"/*.so* "$stage_dir/lib/ifc24/"

patchelf --force-rpath --set-rpath '$ORIGIN/../lib/ifc24:$ORIGIN' "$stage_dir/bin/ifctauri"

cat >"$stage_dir/README.txt" <<EOF
IFC24 $VERSION (Linux x86_64 portable)

Run: bin/ifctauri

All IfcOpenShell/OpenCASCADE libraries are bundled in lib/ifc24. The app still
uses the system GTK3 and WebKitGTK 4.1 libraries; use the AppImage if your
distribution does not provide them.
EOF

rm -f "$archive"
tar -C "$OUTPUT_DIR" -czf "$archive" "$bundle_name"
echo "Created $archive"
