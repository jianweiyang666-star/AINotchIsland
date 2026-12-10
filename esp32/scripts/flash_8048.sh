#!/usr/bin/env bash
set -euo pipefail

# One-command turnkey build + asset pack + flash for any brand-new Sunton ESP32-8048S043C (4.3" 800x480 Touch)
# Usage:
#   bash esp32/scripts/flash_8048.sh [PORT] [BAUD]
# Example:
#   bash esp32/scripts/flash_8048.sh
#   bash esp32/scripts/flash_8048.sh /dev/cu.usbserial-10 230400

export PATH="$HOME/.local/bin:$PATH"

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
ESP32_DIR="$(dirname "$SCRIPT_DIR")"

PORT="${1:-}"
BAUD="${2:-230400}"

if [[ -z "$PORT" ]]; then
  for candidate in /dev/cu.usbserial-* /dev/cu.wchusbserial* /dev/ttyUSB* /dev/ttyACM*; do
    if [[ -e "$candidate" ]]; then
      PORT="$candidate"
      break
    fi
  done
fi

if [[ -z "$PORT" || ! -e "$PORT" ]]; then
  echo "未自动检测到 ESP32-8048S043C 串口，请先用支持数据的 USB-C 线直连主板，或手动传入串口路径："
  echo "  bash esp32/scripts/flash_8048.sh /dev/cu.usbserial-10"
  exit 1
fi

echo "==> 目标设备：Sunton ESP32-8048S043C (4.3\" 800x480 触控屏)"
echo "==> 烧录串口：$PORT @ ${BAUD} baud"

cd "$ESP32_DIR"

if [[ ! -d "$ESP32_DIR/data_8048/sprites" || ! -d "$ESP32_DIR/data_8048/labels" ]]; then
  echo "==> [1/4] 生成 220x220 高清角色素材与中文标签..."
  python3 scripts/convert_assets.py --profile 8048
else
  echo "==> [1/4] 检测到 data_8048 高清素材已就绪（跳过转换）"
fi

echo "==> [2/4] 编译 esp32_8048s043c 固件..."
pio run -e esp32_8048s043c

echo "==> [3/4] 打包 LittleFS v2.0 素材镜像..."
if command -v uv >/dev/null 2>&1; then
  uv run --with littlefs-python python3 scripts/build_littlefs.py --profile 8048
else
  python3 scripts/build_littlefs.py --profile 8048
fi

echo "==> [4/4] 烧录全部分区（bootloader + partitions + firmware + LittleFS）..."
bash scripts/flash_all.sh "$PORT" "$BAUD" 8048

echo ""
echo "✅ 新板烧录完成！"
echo "   - 首次开机屏幕会显示专属热点名 AINotch-XXXX 与 4 位配对码（由芯片唯一 MAC 自动生成）。"
echo "   - 手机扫码或连接该热点访问 http://192.168.4.1 配好 2.4GHz WiFi 后，打开 Mac 端 AINotchIsland 输入屏幕上的 4 位配对码即可自动联动！"
