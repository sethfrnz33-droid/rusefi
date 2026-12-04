#!/usr/bin/env bash
# Build only: no flashing or vehicle outputs.
set -euo pipefail
B="$(cd "$(dirname "$0")" && pwd)"
cd "$B/bench"
BUILD_DIR="$PWD/build-n16r8-r8"
mkdir -p "$BUILD_DIR"
{
    if ! command -v idf.py >/dev/null 2>&1; then
        echo 'ESP-IDF 5.4 environment not active. Open its terminal or source export.sh.' >&2
        exit 2
    fi
    version="$(idf.py --version)"
    printf '%s\n' "$version"
    case "$version" in *'v5.4'*) ;; *) echo "Expected ESP-IDF 5.4.x; got $version" >&2; exit 2;; esac
    idf.py -B "$BUILD_DIR" -D SDKCONFIG="$BUILD_DIR/sdkconfig" -D IDF_TARGET=esp32s3 build
    idf.py -B "$BUILD_DIR" -D SDKCONFIG="$BUILD_DIR/sdkconfig" -D IDF_TARGET=esp32s3 size
} 2>&1 | tee "$BUILD_DIR/build.log"
