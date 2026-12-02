#!/bin/bash
# Copyright 2026, Lichen Community Systems Worker Cooperative Canada
# SPDX-License-Identifier: MIT

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$SCRIPT_DIR"

PASS=()
FAIL=()

run_suite() {
    local name="$1"
    shift
    echo "========================================"
    echo "  $name"
    echo "========================================"
    if "$@"; then
        PASS+=("$name")
    else
        FAIL+=("$name")
    fi
    echo ""
}

# --- Host tests (no hardware required) ---
rm -rf "$SCRIPT_DIR/build"
run_suite "Host tests" bash -c "\"$SCRIPT_DIR/compile.sh\" && \"$SCRIPT_DIR/run-tests.sh\""

# --- Pico hardware tests ---
run_suite "Pico hardware tests" "$SCRIPT_DIR/drivers/rp-pico/run-tests.sh" --build

# --- Daisy hardware tests ---
run_suite "Daisy hardware tests" "$SCRIPT_DIR/drivers/daisy/run-tests.sh" --build

# --- Summary ---
echo "========================================"
echo "  Summary"
echo "========================================"
for name in "${PASS[@]+"${PASS[@]}"}"; do echo "  PASS  $name"; done
for name in "${FAIL[@]+"${FAIL[@]}"}"; do echo "  FAIL  $name"; done
echo ""

if [[ ${#FAIL[@]} -gt 0 ]]; then
    exit 1
fi
