#!/usr/bin/env bash
set -euo pipefail

TARBALL="${1:?usage: verify_linux_targz.sh <tar.gz> [fixture.ifc]}"
FIXTURE="${2:-tests/fixtures/minimal.ifc}"

TARBALL_ABS="$(realpath "$TARBALL")"
FIXTURE_ABS="$(realpath "$FIXTURE")"

WORK_DIR="$(mktemp -d)"
trap 'rm -rf "$WORK_DIR"' EXIT

tar -xzf "$TARBALL_ABS" -C "$WORK_DIR"
BUNDLE_DIR="$(find "$WORK_DIR" -mindepth 1 -maxdepth 1 -type d | head -n 1)"
if [[ -z "$BUNDLE_DIR" ]]; then
    echo "ERROR: archive does not contain a bundle directory" >&2
    exit 1
fi

test -f "$BUNDLE_DIR/bin/ifctauri"
test -f "$BUNDLE_DIR/lib/ifc24/libifc_wrapper.so"

env -u LD_LIBRARY_PATH PATH="/usr/bin:/bin" \
    "$BUNDLE_DIR/bin/ifctauri" --ifc-self-test "$FIXTURE_ABS"

echo "Linux tar.gz self-test passed: $TARBALL_ABS"
