# AINotchIsland ESP32-S3 竖屏桌面副屏固件

专为 **GOOUUU ESP32-S3-CAM V1.5（`bread-compact-wifi-s3cam`，16MB Flash + 8MB Octal PSRAM + ST7789 240×320 彩屏）** 打造的 240×320 竖屏桌面小电视固件，与 Mac 端 `AINotchIsland` 实时联动。

## 特性亮点
- **240×320 竖屏全屏舞台（30fps PSRAM 双缓冲）**：
  - 预存全部 **6 套皮肤（68 帧 `168×168` 带 8-bit 抗锯齿透明通道）** 与 15 个冬青黑体抗锯齿中文标签；
  - 脚底锚定实时挤压拉伸（Squash & Stretch）、四周圆角氛围灯框、透视舞台地板与接触阴影；
  - 四态专属演出：打盹星空夜空、干活全宽左右巡游 + 皮肤专属拖尾粒子、完成双束聚光灯 + 4 帧热舞 + 礼花音符、待处理珊瑚红心跳边灯 + 双层声波环；
  - 板载 `GPIO 48` WS2812 彩灯同步状态呼吸。
- **多 WiFi 无感切换 + 扫码配网 + Bonjour 自动发现**：
  - NVS 最多记忆 **5 个 2.4GHz WiFi**（家里 / 公司 / 手机热点自动扫描择优连接）；
  - 首次开机或长按 `BOOT` 3 秒进入 **`AINotch-Setup`** 热点 Captive Portal 中文配网页（附屏幕二维码）；
  - 连网后自动广播 **`ainotch.local`**（`_ainotch._tcp`），Mac 端 `AINotchIsland` 零配置自动发现，同时支持 USB 串口 JSON 兜底；
  - 内置网页控制台（`http://ainotch.local/`）支持多 WiFi 管理、屏幕亮度调节、**180° 竖屏翻转**（适配 3D 打印外壳走线方向）与皮肤/特效预览。

## 硬件引脚（`bread-compact-wifi-s3cam`）
> 注意：该扩展底板将 ESP32-S3 原生 USB 引脚 `GPIO 19 / 20` 复用于屏幕 SPI，烧录与串口通信请固定插在 **`TTL`（CH340C）** 接口。

| 功能 | GPIO |
| :--- | :--- |
| LCD SCLK | `19` |
| LCD MOSI | `20` |
| LCD DC | `47` |
| LCD RST | `21` |
| LCD CS | `45` |
| LCD 背光 (PWM) | `38` |
| BOOT 按键 | `0` |
| 板载 RGB LED | `48` |

## 物理按键（`BOOT`）
- **单击**：退出配网画面 / 切换 6 套皮肤并触发星跳烟花
- **双击**：本地轮播 4 种特效（干活 → 完成 → 提醒 → 打盹）
- **长按 3 秒**：打开 / 关闭 WiFi 配网二维码界面

## 构建与烧录（macOS / Linux）
```bash
cd esp32

# 1.（可选）若修改了 Mac 端 Resources/ PNG 素材，重新生成 168x168 精灵与中文标签
python3 scripts/convert_assets.py

# 2. 编译固件 & 打包 LittleFS v2.0 素材分区
pio run
uv run --with littlefs-python python3 scripts/build_littlefs.py

# 3. 刷入 ESP32-S3（macOS CH340C 建议 230400 波特率）
bash scripts/flash_all.sh /dev/cu.usbserial-10 230400
```
