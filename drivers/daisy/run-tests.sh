#!/bin/bash
# Copyright 2026, Lichen Community Systems Worker Cooperative Canada
# SPDX-License-Identifier: MIT

set -e

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
HARNESS="$SCRIPT_DIR/../../test/lib/on-device-testing/daisy/run-tests.sh"
FIRMWARE="$SCRIPT_DIR/build/daisy-hardware-tests.elf"

usage() {
    echo "Usage: $0 [--build] [harness options]"
    echo "  --build  Compile the firmware before flashing it."
    echo ""
    "$HARNESS" --help
}

BUILD=false
HARNESS_ARGS=()

for arg in "$@"; do
    case "$arg" in
        --build) BUILD=true ;;
        -h|--help) usage; exit 0 ;;
        *) HARNESS_ARGS+=("$arg") ;;
    esac
done

if [[ "$BUILD" == true ]]; then
    echo "Building firmware..."
    (cd "$SCRIPT_DIR" && ./compile.sh)
fi

exec "$HARNESS" "${HARNESS_ARGS[@]}" "$FIRMWARE"
