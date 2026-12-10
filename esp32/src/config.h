#pragma once
#include <Arduino.h>

#ifdef BOARD_ESP32_8048S043C
// ============================================================================
// Hardware Pinout: Sunton ESP32-8048S043C (4.3" 800x480 16-bit RGB + GT911)
// Note: GPIO 48 is RGB R1 on this board — DO NOT use as WS2812 LED!
// ============================================================================
#define SCREEN_W         800
#define SCREEN_H         480
#define LCD_PIN_BLK      2    // Backlight PWM (active HIGH)
#define TOUCH_PIN_SDA    19
#define TOUCH_PIN_SCL    20
#define TOUCH_PIN_RST    38
#define PIN_BOOT_BTN     0
#define HAS_ONBOARD_RGB_LED 0
#define TARGET_FPS       28
#define FRAME_PERIOD_MS  (1000 / TARGET_FPS)
#else
// ============================================================================
// Hardware Pinout: GOOUUU ESP32-S3-CAM V1.5 + bread-compact-wifi-s3cam
// Verified from official 78/xiaozhi-esp32 main/boards/bread-compact-wifi-s3cam
// ============================================================================
#define LCD_PIN_CLK      19   // SPI SCLK (shares ESP32-S3 native USB D-)
#define LCD_PIN_MOSI     20   // SPI MOSI (shares ESP32-S3 native USB D+)
#define LCD_PIN_DC       47   // Data / Command
#define LCD_PIN_RST      21   // Hardware Reset
#define LCD_PIN_CS       45   // Chip Select
#define LCD_PIN_BLK      38   // Backlight PWM (active HIGH)

#define SCREEN_W         240
#define SCREEN_H         320

#define PIN_BOOT_BTN     0    // Built-in BOOT button (active LOW)
#define PIN_RGB_LED      48   // Built-in WS2812 RGB LED
#define HAS_ONBOARD_RGB_LED 1
#define TARGET_FPS       30
#define FRAME_PERIOD_MS  (1000 / TARGET_FPS)
#endif

// Network & Discovery
#define MDNS_HOSTNAME    "ainotch"
#define AP_SSID          "AINotch-Setup"
#define MAX_SAVED_WIFIS  5

// Timing
#define MAC_LINK_TIMEOUT_MS   45000UL  // Fall back to standalone clock mode after 45s without heartbeat

enum SkinId : uint8_t {
  SKIN_MINIMAL_CAT = 0,    // 多多
  SKIN_PIXEL_PET,          // 银龙娘
  SKIN_MOCHI_GHOST,        // 星狐娘
  SKIN_APPLE_AURA,         // 焦糖妹
  SKIN_DEEPSEEK_WHALE,     // 鲸鱼娘
  SKIN_SILVER_COFFEE,      // 银咖君
  SKIN_COUNT
};

enum MoodId : uint8_t {
  MOOD_IDLE = 0,
  MOOD_WORKING,
  MOOD_DONE,
  MOOD_ATTENTION,
  MOOD_COUNT
};

struct SkinMeta {
  const char* id;          // Matches AINotchIsland IslandTheme.rawValue
  const char* prefix;      // Sprite filename prefix in /sprites/
  const char* labelKey;    // Label filename in /labels/
  const char* displayName; // UTF-8 Chinese name for Web UI
  uint8_t r, g, b;         // Theme accent color (IslandTheme.chipAccent)
  bool isDuoduo;           // Duoduo uses special run/jump/lick/cute action set
};

static const SkinMeta kSkins[SKIN_COUNT] = {
  { "minimalCat",    "duoduo", "skin_minimalCat",    "多多",   235, 199, 163, true  },
  { "pixelPet",      "gpt",    "skin_pixelPet",      "银龙娘", 230, 235, 245, false },
  { "mochiGhost",    "gemini", "skin_mochiGhost",    "星狐娘", 143, 122, 255, false },
  { "appleAura",     "claude", "skin_appleAura",     "焦糖妹", 232, 128,  71, false },
  { "deepseekWhale", "whale",  "skin_deepseekWhale", "鲸鱼娘",  77, 112, 255, false },
  { "silverCoffee",  "sc",     "skin_silverCoffee",  "银咖君", 214, 156, 107, false },
};

inline SkinId parseSkinId(const char* name, SkinId fallback = SKIN_SILVER_COFFEE) {
  if (!name) return fallback;
  for (uint8_t i = 0; i < SKIN_COUNT; i++) {
    if (strcasecmp(name, kSkins[i].id) == 0 || strcasecmp(name, kSkins[i].prefix) == 0) {
      return (SkinId)i;
    }
  }
  return fallback;
}

inline MoodId parseMoodId(const char* name, MoodId fallback = MOOD_IDLE) {
  if (!name) return fallback;
  if (strcasecmp(name, "idle") == 0) return MOOD_IDLE;
  if (strcasecmp(name, "working") == 0) return MOOD_WORKING;
  if (strcasecmp(name, "done") == 0) return MOOD_DONE;
  if (strcasecmp(name, "attention") == 0) return MOOD_ATTENTION;
  return fallback;
}

inline const char* moodToString(MoodId m) {
  switch (m) {
    case MOOD_IDLE:      return "idle";
    case MOOD_WORKING:   return "working";
    case MOOD_DONE:      return "done";
    case MOOD_ATTENTION: return "attention";
    default:             return "idle";
  }
}
