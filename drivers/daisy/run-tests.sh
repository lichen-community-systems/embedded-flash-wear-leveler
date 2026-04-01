#!/bin/bash
set -e

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
FIRMWARE="$SCRIPT_DIR/build/daisy-hardware-tests.elf"
TIMEOUT=300

cleanup() {
    kill "$OPENOCD_PID" 2>/dev/null || true
    rm -f "$LOG_FILE"
}
abort() {
    echo "Interrupted."
    cleanup
    exit 130
}
trap abort INT TERM
trap cleanup EXIT

if [[ "${1:-}" == "--build" ]]; then
    echo "Building firmware..."
    (cd "$SCRIPT_DIR" && ./compile.sh)
fi

if [[ ! -f "$FIRMWARE" ]]; then
    echo "ERROR: Firmware not found: $FIRMWARE"
    echo "Run with --build to compile first."
    exit 1
fi

LOG_FILE=$(mktemp /tmp/daisy-test-XXXX.log)

# Phase 1: Flash the firmware
echo "Flashing firmware via STLink..."
openocd \
    -f interface/stlink.cfg \
    -f target/stm32h7x.cfg \
    -c "program $FIRMWARE verify reset exit" \
    2>&1 | grep -v "^$" || true

echo "Starting semihosting capture..."

# Phase 2: Fresh OpenOCD session — attach, enable semihosting, reset-run.
# Starting fresh ensures the debug session state is clean.
openocd \
    -f interface/stlink.cfg \
    -f target/stm32h7x.cfg \
    -c "init; arm semihosting enable; reset run" \
    &> "$LOG_FILE" &
OPENOCD_PID=$!

echo "Waiting for tests to complete..."
START=$(date +%s)
LINES_PRINTED=0

while true; do
    ELAPSED=$(( $(date +%s) - START ))
    if [[ $ELAPSED -gt $TIMEOUT ]]; then
        echo ""
        echo "ERROR: Timed out after ${TIMEOUT}s"
        cat "$LOG_FILE"
        exit 1
    fi

    # Print new test output lines as they arrive
    if [[ -f "$LOG_FILE" ]]; then
        TOTAL_LINES=$(grep -cE "PASS|FAIL|Tests.*Failures|------|OK$" "$LOG_FILE" 2>/dev/null || true)
        TOTAL_LINES=${TOTAL_LINES:-0}
        if [[ $TOTAL_LINES -gt $LINES_PRINTED ]]; then
            grep -E "PASS|FAIL|Tests.*Failures|------|OK$" "$LOG_FILE" | tail -n +$((LINES_PRINTED + 1))
            LINES_PRINTED=$TOTAL_LINES
        fi
    fi

    if grep -qE "Tests [0-9]+ Failures [0-9]+ Ignored" "$LOG_FILE" 2>/dev/null; then
        sleep 0.5
        break
    fi

    # Check for HardFault — indicates debug session issue
    if [[ -f "$LOG_FILE" ]] && grep -q "HardFault" "$LOG_FILE" 2>/dev/null; then
        echo ""
        echo "ERROR: Firmware hit HardFault — semihosting debug session not working"
        echo "Full log:"
        cat "$LOG_FILE"
        exit 1
    fi

    sleep 0.5
done

echo ""

if grep -qE "0 Failures" "$LOG_FILE"; then
    echo "All tests passed."
    exit 0
else
    echo "Some tests FAILED."
    exit 1
fi
