# AINotchIsland ESP32-S3 桌面副屏固件

将 Mac 端 **AINotchIsland（AI 灵动岛）** 的实时状态（Antigravity / Claude Code / Codex / Cursor / OpenCode / Cline 等红黄绿灯 + 6 套桌宠皮肤 + 互动戳一戳 + 时钟）通过局域网实时联动到 ESP32-S3 桌面屏幕。

同一套代码同时支持两款主板，其中 **4.3 寸宽屏触控版（`esp32_8048s043c`）** 为默认构建目标：

| 主板环境 | 型号与屏幕 | 交互方式 |
| :--- | :--- | :--- |
| **`esp32_8048s043c`（默认）** | **Sunton `ESP32-8048S043C`**（16MB Flash + 8MB Octal PSRAM + 4.3" `800×480` 16-bit RGB IPS） | 全屏电容触控（GT911）+ 物理 `BOOT` 键 |
| `esp32s3_s3cam` | GOOUUU `ESP32-S3-CAM V1.5`（`bread-compact-wifi-s3cam`，2.0" ST7789 `240×320` 竖屏） | 物理 `BOOT` 键三手势 + 板载 `GPIO 48` RGB 灯 |

---

## 一、Sunton `ESP32-8048S043C`（4.3 寸触控宽屏版）一键刷机

买来一块全新的同款 **`ESP32-8048S043C`** 主板，直接用支持数据的 USB-C 线插到 Mac，只需**一条命令**即可完成编译、素材打包和全分区烧录：

```bash
# 自动识别串口、编译 esp32_8048s043c、打包 220px 高清 LittleFS 并全量烧录
bash esp32/scripts/flash_8048.sh

# 如需手动指定串口和波特率（macOS CH340C 推荐 230400）
bash esp32/scripts/flash_8048.sh /dev/cu.usbserial-10 230400
```

> 仅修改固件代码、素材没变时，可只增量重刷 `firmware.bin`（约 30 秒，保留已存 WiFi、设备名与配对码）：
> ```bash
> cd esp32 && pio run -e esp32_8048s043c
> uvx --from esptool esptool --chip esp32s3 --port /dev/cu.usbserial-10 --baud 230400 \
>   --before default-reset --after hard-reset write-flash -z --flash-mode dio --flash-freq 80m --flash-size 16MB \
>   0x10000 .pio/build/esp32_8048s043c/firmware.bin
> ```

### 4.3 寸专属特性与硬件适配要点
- **原生 `esp_lcd_new_rgb_panel` 驱动（14 MHz）**：使用乐鑫官方 RGB DMA + PSRAM `Cache_WriteBack_Addr`，彻底杜绝第三方驱动极性反转/自检彩屏问题。
- **GT911 电容触摸自适应校准**：通过直连 `Wire`（`SDA=19, SCL=20, RST=38, INT=18`）驱动，自动兼容 Sunton 批次出厂玻璃 `480×272 → 800×480` 映射并防止边缘 1px 抖动误触发。
- **500 Hz 升压安全 PWM 背光（`GPIO 2`）**：精准落在板上背光升压芯片（AP3019A / SGM3732 / PT4103）的 `100 Hz – 1 kHz` 调光区间，从最暗到最亮平滑无黑屏。
- **零额外内存 180° 软翻转**：底部点击「`180 翻转`」时画面像素原地 180° 翻转并与触控坐标严格同步，掉电记忆（适配 3D 打印外壳左右走线）。
- **宽屏交互控制台**：
  - 左侧 `220×220` 高清角色舞台（6 套皮肤 68 帧 + 29 个冬青黑体中文标签，28fps PSRAM 局部刷新）：轻点戳一戳星尘弹跳、左右滑切换皮肤；
  - 右侧触控面板：StandBy 大号时钟 + 3 张红/黄/绿实时任务卡片（离线可点击本地试看特效）+ `2×3` 皮肤快捷键 + 底部 `暗一点 / 亮一点 / 180 翻转 / 配网`。
  - *注意*：`GPIO 48` 在本板上为 RGB `R1` 数据线，已通过 `HAS_ONBOARD_RGB_LED=0` 隔离。

---

## 二、每台新板独立身份与 4 位配对码保护（防多台 Mac 串台）

每一块刷入本固件的新主板，首次开机都会根据芯片唯一 EFuse MAC 自动生成独立身份：
- **独立设备名 & 域名**：默认 `AINotch-XXXX` / `ainotch-xxxx.local`（配网热点也为 `AINotch-XXXX`，多块板子同桌互不冲突）；
- **默认开启 4 位配对码保护（PIN）**：初始 4 位码显示在设备实体屏幕上（公开 `/api/status` 不泄露），未绑定或配对码错误的 Mac 推送会被返回 `401 pair_code_mismatch` 直接拦截；
- **Mac 端一键绑定与改名**：
  1. 新板配好 2.4GHz WiFi 后，打开 Mac 端 `AINotchIsland.app`；
  2. 点击顶部菜单栏 **`ESP32 桌面副屏`** → 选择对应板子 → 点 **`绑定配对码`** 输入屏幕上显示的 4 位码，即可永久绑定并显示当前连接的 Mac 名称；
  3. 支持在 Mac 菜单栏或板子自带网页控制台（`http://<板子IP>/`）随时自定义设备名、一键生成新配对码（踢掉旧 Mac）或开关配对保护。

---

## 三、2.0 寸竖屏版（`esp32s3_s3cam`）构建与烧录

适用于 **GOOUUU ESP32-S3-CAM V1.5（`bread-compact-wifi-s3cam`，ST7789 240×320）**，烧录请插在 **`TTL`（CH340C）** 接口：

```bash
cd esp32
pio run -e esp32s3_s3cam
uv run --with littlefs-python python3 scripts/build_littlefs.py --profile s3cam
bash scripts/flash_all.sh /dev/cu.usbserial-10 230400 s3cam
```

- **物理 `BOOT` 键**：单击退配网/切皮肤 + 戳一戳；双击本地轮播四态特效；长按 3 秒开关配网二维码。
- **硬件引脚**：`SCLK=19, MOSI=20, DC=47, RST=21, CS=45, BLK=38, BOOT=0, WS2812=48`。
