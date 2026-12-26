#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
MERGED_BIN="$SCRIPT_DIR/bin/sbahn_gernlinden_esp32c6_merged.bin"
SUMS_FILE="$SCRIPT_DIR/bin/SHA256SUMS.txt"

if [[ ! -f "$MERGED_BIN" ]]; then
  echo "Error: Merged binary not found at $MERGED_BIN" >&2
  exit 1
fi

# Verify SHA-256 checksum if present
if [[ -f "$SUMS_FILE" ]]; then
  echo "Verifying binary checksum..."
  (cd "$SCRIPT_DIR/bin" && shasum -a 256 -c "$(basename "$SUMS_FILE")")
fi

# Find esptool
ESPTOOL_BIN=""
if command -v esptool >/dev/null 2>&1; then
  ESPTOOL_BIN="$(command -v esptool)"
elif command -v esptool.py >/dev/null 2>&1; then
  ESPTOOL_BIN="$(command -v esptool.py)"
else
  FOUND="$(find "$HOME/Library/Arduino15/packages/esp32/tools/esptool_py" -maxdepth 2 -name esptool 2>/dev/null | sort -V | tail -n 1 || true)"
  if [[ -n "$FOUND" ]]; then
    ESPTOOL_BIN="$FOUND"
  fi
fi

if [[ -z "$ESPTOOL_BIN" ]]; then
  echo "Error: esptool not found. Install Arduino ESP32 core or 'pip install esptool'." >&2
  exit 1
fi

# Resolve serial port
PORT="${1:-}"
if [[ -z "$PORT" ]]; then
  PORT="$(ls /dev/cu.usbmodem* 2>/dev/null | head -n 1 || true)"
fi

if [[ -z "$PORT" || ! -e "$PORT" ]]; then
  echo "Error: No ESP32-C6 USB serial device found (/dev/cu.usbmodem*)." >&2
  echo "Connect the Waveshare ESP32-C6-Touch-LCD-1.47 via USB-C and re-run:" >&2
  echo "  $0 [PORT]" >&2
  exit 2
fi

echo "Flashing $MERGED_BIN to $PORT at 0x0..."
"$ESPTOOL_BIN" --chip esp32c6 --port "$PORT" --baud 921600 \
  write-flash 0x0 "$MERGED_BIN"
echo "Done! First boot opens Wi-Fi setup AP 'S3-Gernlinden-Setup' at http://192.168.4.1"
