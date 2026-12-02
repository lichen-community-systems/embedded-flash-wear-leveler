#!/bin/bash
# Copyright 2026, Lichen Community Systems Worker Cooperative Canada
# SPDX-License-Identifier: MIT

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"

if [ ! -f "$BUILD_DIR/test_tread" ]; then
    echo "Test binary not found. Run ./compile.sh first."
    exit 1
fi

cd "$BUILD_DIR"
ctest --output-on-failure -V "$@"
