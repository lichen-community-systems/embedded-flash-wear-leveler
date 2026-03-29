#!/bin/bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"

cmake -B "$BUILD_DIR" -S "$SCRIPT_DIR" "$@"
cmake --build "$BUILD_DIR"
