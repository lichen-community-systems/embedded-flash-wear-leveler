#!/bin/bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"

if [ ! -f "$BUILD_DIR/test_embedded-flash-wear-leveler" ]; then
    echo "Test binary not found. Run ./compile.sh first."
    exit 1
fi

cd "$BUILD_DIR"
ctest --output-on-failure -V "$@"
