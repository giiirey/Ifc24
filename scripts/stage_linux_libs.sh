#!/usr/bin/env bash
set -euo pipefail

WRAPPER_LIB="${1:-target/release/libifc_wrapper.so}"
OUTPUT_DIR="${2:-runtime-libs/linux}"
CONDA_PREFIX="${CONDA_PREFIX:-${IFCOPENSHELL_ROOT:-}}"

if [[ -z "$CONDA_PREFIX" || ! -d "$CONDA_PREFIX" ]]; then
    echo "ERROR: CONDA_PREFIX (or IFCOPENSHELL_ROOT) must point to the conda environment" >&2
    exit 1
fi

if [[ ! -f "$WRAPPER_LIB" ]]; then
    echo "ERROR: wrapper library not found: $WRAPPER_LIB" >&2
    exit 1
fi

if ! command -v patchelf >/dev/null 2>&1; then
    echo "ERROR: patchelf is required (e.g. sudo apt-get install patchelf)" >&2
    exit 1
fi

prefix_real="$(realpath "$CONDA_PREFIX")"
wrapper_real="$(realpath "$WRAPPER_LIB")"

mkdir -p "$OUTPUT_DIR"
find "$OUTPUT_DIR" -maxdepth 1 -type f -name '*.so*' -delete

cp -L "$wrapper_real" "$OUTPUT_DIR/libifc_wrapper.so"

declare -A seen_source=()
declare -A seen_name=()
queue=("$wrapper_real")

while ((${#queue[@]} > 0)); do
    src="${queue[0]}"
    queue=("${queue[@]:1}")

    src_real="$(realpath "$src")"
    if [[ -n "${seen_source[$src_real]:-}" ]]; then
        continue
    fi
    seen_source["$src_real"]=1

    set +e
    ldd_output="$(LD_LIBRARY_PATH="$prefix_real/lib:${LD_LIBRARY_PATH:-}" ldd "$src_real" 2>&1)"
    ldd_status=$?
    set -e
    if ((ldd_status != 0)); then
        echo "ERROR: ldd failed for $src_real:" >&2
        echo "$ldd_output" >&2
        exit 1
    fi

    while IFS= read -r line; do
        [[ -z "$line" ]] && continue
        if [[ "$line" == *"not found"* ]]; then
            echo "ERROR: unresolved dependency: $line" >&2
            exit 1
        fi
        [[ "$line" == *"=>"* ]] || continue

        name="$(awk '{print $1}' <<<"$line")"
        path="$(sed -E 's/^.*=> ([^ ]+).*$/\1/' <<<"$line")"
        [[ "$path" == /* ]] || continue

        case "$path" in
            "$prefix_real"/*)
                real_path="$(realpath "$path")"
                if [[ -z "${seen_name[$name]:-}" ]]; then
                    cp -L "$real_path" "$OUTPUT_DIR/$name"
                    seen_name["$name"]=1
                fi
                queue+=("$real_path")
                ;;
        esac
    done <<<"$ldd_output"
done

find "$OUTPUT_DIR" -maxdepth 1 -type f -name '*.so*' -print0 |
    while IFS= read -r -d '' lib; do
        patchelf --force-rpath --set-rpath '$ORIGIN' "$lib"
    done

count="$(find "$OUTPUT_DIR" -maxdepth 1 -type f -name '*.so*' | wc -l)"
echo "Staged $count runtime libraries in $OUTPUT_DIR"
