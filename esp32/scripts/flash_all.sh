#!/usr/bin/env bash
set -euo pipefail

# Usage:
#   bash scripts/flash_all.sh [PORT] [BAUD] [s3cam|8048]
PORT="${1:-/dev/cu.usbserial-10}"
BAUD="${2:-230400}"
PROFILE="${3:-s3cam}"

if [[ "$PROFILE" == "8048" ]]; then
  ENV_NAME="esp32_8048s043c"
else
  ENV_NAME="esp32s3_s3cam"
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ESP32_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$ESP32_DIR/.pio/build/$ENV_NAME"
BOOT_APP0="$HOME/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin"

for f in "$BUILD_DIR/bootloader.bin" "$BUILD_DIR/partitions.bin" "$BOOT_APP0" "$BUILD_DIR/firmware.bin" "$BUILD_DIR/littlefs.bin"; do
  if [[ ! -f "$f" ]]; then
    echo "Missing binary: $f"
    echo "Run 'pio run -e $ENV_NAME' and 'uv run --with littlefs-python python3 scripts/build_littlefs.py --profile $PROFILE' first."
    exit 1
  fi
done

export PATH="$HOME/.local/bin:$PATH"
if command -v esptool >/dev/null 2>&1; then
  ESPTOOL=(esptool)
elif command -v esptool.py >/dev/null 2>&1; then
  ESPTOOL=(esptool.py)
elif command -v uvx >/dev/null 2>&1; then
  ESPTOOL=(uvx --from esptool esptool)
else
  echo "esptool not found. Install via: pip install esptool (or uv tool install esptool)"
  exit 1
fi

echo "Flashing [$ENV_NAME] firmware + LittleFS assets to $PORT @ ${BAUD} baud..."
"${ESPTOOL[@]}" \
  --chip esp32s3 \
  --port "$PORT" \
  --baud "$BAUD" \
  --before default-reset \
  --after hard-reset \
  write-flash -z \
  --flash-mode dio \
  --flash-freq 80m \
  --flash-size 16MB \
  0x0      "$BUILD_DIR/bootloader.bin" \
  0x8000   "$BUILD_DIR/partitions.bin" \
  0xe000   "$BOOT_APP0" \
  0x10000  "$BUILD_DIR/firmware.bin" \
  0x810000 "$BUILD_DIR/littlefs.bin"

echo "Flash complete!"
