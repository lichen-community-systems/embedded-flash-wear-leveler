#!/bin/bash
set -e

SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
FIRMWARE="$SCRIPT_DIR/build/pico-hardware-tests.elf"
SERIAL_BAUD=115200
TIMEOUT=120

cleanup() {
    kill "$READER_PID" 2>/dev/null || true
    exec 3>&- 2>/dev/null || true
    rm -f "$LOG_FILE"
}
abort() {
    echo "Interrupted."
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

# Record which USB serial devices exist before flashing.
# After the SWD reset, only the Pico 2W's CDC port will cycle (disconnect/reconnect)
# — the debug probe stays connected throughout.
BEFORE_DEVICES=$(ls /dev/cu.usbmodem* 2>/dev/null | sort)

# Flash via OpenOCD
echo "Flashing firmware via debug probe..."
"${PICO_OPENOCD_PATH:?Set PICO_OPENOCD_PATH to your OpenOCD directory}/openocd" \
    -s "$PICO_OPENOCD_PATH/scripts" \
    -f interface/cmsis-dap.cfg -f target/rp2350.cfg \
    -c "adapter speed 5000" \
    -c "program $FIRMWARE verify reset exit"

# Identify the Pico's serial port: watch for a device to disappear (SWD reset),
# then wait for it to re-enumerate.
PORT=""
PICO_CANDIDATE=""
echo "Detecting Pico serial port..."
for i in $(seq 1 15); do
    CURRENT=$(ls /dev/cu.usbmodem* 2>/dev/null | sort)
    DISAPPEARED=$(comm -23 <(echo "$BEFORE_DEVICES") <(echo "$CURRENT"))
    if [[ -n "$DISAPPEARED" ]]; then
        PICO_CANDIDATE=$(echo "$DISAPPEARED" | head -1)
        break
    fi
    sleep 0.2
done

if [[ -n "$PICO_CANDIDATE" ]]; then
    echo "Pico disconnected, waiting for it to reconnect on $PICO_CANDIDATE..."
    for i in $(seq 1 30); do
        if [[ -c "$PICO_CANDIDATE" ]]; then
            PORT="$PICO_CANDIDATE"
            break
        fi
        sleep 1
    done
fi

# Fallback: couldn't detect cycling, just pick the first device
if [[ -z "$PORT" ]]; then
    PORT=$(ls /dev/cu.usbmodem* 2>/dev/null | head -1)
    echo "WARNING: Could not detect Pico port by cycling, using $PORT"
fi

if [[ -z "$PORT" ]]; then
    echo "ERROR: No USB serial port found"
    exit 1
fi

echo "Connected to $PORT"

# Configure and open the serial port for bidirectional I/O
stty -f "$PORT" "$SERIAL_BAUD" cs8 -cstopb -parenb raw -echo
exec 3<> "$PORT"

# Background reader captures all output to a log file
LOG_FILE=$(mktemp /tmp/pico-test-XXXX.log)
cat <&3 > "$LOG_FILE" &
READER_PID=$!

echo "Waiting for tests to complete..."
START=$(date +%s)

while true; do
    ELAPSED=$(( $(date +%s) - START ))
    if [[ $ELAPSED -gt $TIMEOUT ]]; then
        echo ""
        echo "ERROR: Timed out after ${TIMEOUT}s"
        [[ -f "$LOG_FILE" ]] && cat "$LOG_FILE"
        exit 1
    fi

    if [[ -f "$LOG_FILE" ]] && grep -qE "(=== Results:|^[0-9]+ Tests [0-9]+ Failures [0-9]+ Ignored)" "$LOG_FILE" 2>/dev/null; then
        # Let trailing output flush
        sleep 0.5
        break
    fi

    sleep 0.5
done

# Show full test output
echo ""
cat "$LOG_FILE"
echo ""

if grep -qE "(, 0 failed|0 Failures)" "$LOG_FILE"; then
    echo "All tests passed."
    exit 0
else
    echo "Some tests FAILED."
    exit 1
fi
