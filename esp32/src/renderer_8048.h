#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <esp_lcd_panel_rgb.h>
#include <esp_lcd_panel_ops.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include <math.h>
#include <time.h>
#include "config.h"
#include "state.h"
#include "assets.h"

struct Particle8048 {
  bool active = false;
  uint8_t kind = 0; // 0=spark, 1=zZz, 2=confetti, 3=heart, 4=star, 5=bubble, 6=note
  float x = 0, y = 0;
  float vx = 0, vy = 0;
  float life = 0, maxLife = 1.0f;
  uint8_t r = 255, g = 255, b = 255;
  uint8_t sz = 2;
};

struct BgStar8048 {
  uint16_t x, y;
  uint8_t phase;
  uint8_t size;
};

static const BgStar8048 kStars8048[20] = {
  { 28,  26,  10, 1 }, { 74,  48,  45, 2 }, {124,  24,  88, 1 }, {194,  30, 130, 1 },
  {254,  42, 175, 2 }, {302,  66, 210, 1 }, { 38,  92, 240, 1 }, {286, 114,  30, 1 },
  { 24, 152,  95, 2 }, {308, 168, 155, 1 }, { 48, 212, 200, 1 }, {284, 224,  60, 2 },
  { 96,  38, 120, 1 }, {228,  52,  15, 1 }, { 30, 124, 180, 1 }, {298, 142, 230, 1 },
  { 64, 256,  72, 1 }, {270, 266, 144, 1 }, {156,  40, 196, 2 }, {170, 274,  25, 1 },
};

// ============================================================================
// 800x480 Widescreen Interactive Capacitive Touch Dynamic Island Console
// Powered by official ESP-IDF esp_lcd_new_rgb_panel (proper ST7262 HSYNC/VSYNC
// idle-high polarity, GDMA, and PSRAM Cache_WriteBack_Addr) + LovyanGFX
// off-screen rgb565_nonswapped sprites + standalone GT911 capacitive touch.
// ============================================================================
class IslandRenderer {
public:
  // Layout geometry constants
  static constexpr int kStageX = 30;
  static constexpr int kStageY = 28;
  static constexpr int kStageW = 332;
  static constexpr int kStageH = 364;
  static constexpr int kBlPwmCh = 0;

  bool begin() {
    // 1. Keep backlight off until RGB framebuffer is initialized and cleared
    // Use 500 Hz PWM (sweet spot for AP3019A / SGM3732 / PT4103 boost drivers on U5:
    // datasheet dimming range is 100Hz-1kHz; >=5kHz shuts the backlight off below ~85%!)
    ledcSetup(kBlPwmCh, 500, 8);
    ledcAttachPin(LCD_PIN_BLK, kBlPwmCh);
    ledcWrite(kBlPwmCh, 0);

    // 2. Initialize official ESP-IDF RGB LCD Panel for Sunton ESP32-8048S043C
    esp_lcd_rgb_panel_config_t panelCfg = {};
    panelCfg.clk_src = LCD_CLK_SRC_PLL160M;
    panelCfg.timings.pclk_hz = 14000000; // 14MHz: crisp & rock-solid alongside WiFi
    panelCfg.timings.h_res = SCREEN_W;
    panelCfg.timings.v_res = SCREEN_H;
    panelCfg.timings.hsync_pulse_width = 4;
    panelCfg.timings.hsync_back_porch  = 8;
    panelCfg.timings.hsync_front_porch = 8;
    panelCfg.timings.vsync_pulse_width = 4;
    panelCfg.timings.vsync_back_porch  = 8;
    panelCfg.timings.vsync_front_porch = 8;
    panelCfg.timings.flags.hsync_idle_low  = 0; // Active-LOW HSYNC (idles HIGH)
    panelCfg.timings.flags.vsync_idle_low  = 0; // Active-LOW VSYNC (idles HIGH)
    panelCfg.timings.flags.de_idle_high    = 0; // Active-HIGH DE (idles LOW)
    panelCfg.timings.flags.pclk_active_neg = 1; // Sample pixel data on falling PCLK edge
    panelCfg.timings.flags.pclk_idle_high  = 0;

    panelCfg.data_width = 16; // RGB565 little-endian (B0..B4, G0..G5, R0..R4)
    panelCfg.sram_trans_align  = 8;
    panelCfg.psram_trans_align = 64;
    panelCfg.hsync_gpio_num = 39;
    panelCfg.vsync_gpio_num = 41;
    panelCfg.de_gpio_num    = 40;
    panelCfg.pclk_gpio_num  = 42;
    panelCfg.disp_gpio_num  = -1;

    // Bit 0..4 = Blue, Bit 5..10 = Green, Bit 11..15 = Red
    panelCfg.data_gpio_nums[0]  = 8;  // B0
    panelCfg.data_gpio_nums[1]  = 3;  // B1
    panelCfg.data_gpio_nums[2]  = 46; // B2
    panelCfg.data_gpio_nums[3]  = 9;  // B3
    panelCfg.data_gpio_nums[4]  = 1;  // B4
    panelCfg.data_gpio_nums[5]  = 5;  // G0
    panelCfg.data_gpio_nums[6]  = 6;  // G1
    panelCfg.data_gpio_nums[7]  = 7;  // G2
    panelCfg.data_gpio_nums[8]  = 15; // G3
    panelCfg.data_gpio_nums[9]  = 16; // G4
    panelCfg.data_gpio_nums[10] = 4;  // G5
    panelCfg.data_gpio_nums[11] = 45; // R0
    panelCfg.data_gpio_nums[12] = 48; // R1
    panelCfg.data_gpio_nums[13] = 47; // R2
    panelCfg.data_gpio_nums[14] = 21; // R3
    panelCfg.data_gpio_nums[15] = 14; // R4
    panelCfg.flags.fb_in_psram  = 1;

    esp_err_t err = esp_lcd_new_rgb_panel(&panelCfg, &panel_);
    if (err != ESP_OK || !panel_) {
      Serial.printf("[Renderer8048] esp_lcd_new_rgb_panel failed: %d\n", (int)err);
      return false;
    }
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_));

    // 3. Allocate native little-endian RGB565 PSRAM off-screen sprites
    canvas_.setColorDepth(lgfx::color_depth_t::rgb565_nonswapped);
    canvas_.setPsram(true);
    if (!canvas_.createSprite(SCREEN_W, SCREEN_H)) {
      Serial.println("[Renderer8048] Failed to allocate 800x480 canvas sprite!");
      return false;
    }
    canvas_.setTextDatum(MC_DATUM);
    canvas_.fillScreen(TFT_BLACK);
    esp_lcd_panel_draw_bitmap(panel_, 0, 0, SCREEN_W, SCREEN_H, canvas_.getBuffer());

    stage_.setColorDepth(lgfx::color_depth_t::rgb565_nonswapped);
    stage_.setPsram(true);
    if (!stage_.createSprite(kStageW, kStageH)) {
      Serial.println("[Renderer8048] Failed to allocate stage sprite!");
      return false;
    }
    stage_.setTextDatum(MC_DATUM);

    // Turn backlight ON cleanly once black frame is live
    ledcWrite(kBlPwmCh, curBrightness_);

    // 4. Deterministic Goodix GT911 hardware reset + direct Wire I2C init & auto-resolution probe
    pinMode(GPIO_NUM_18, OUTPUT);
    digitalWrite(GPIO_NUM_18, LOW);
    pinMode(TOUCH_PIN_RST, OUTPUT);
    digitalWrite(TOUCH_PIN_RST, LOW);
    delay(15);
    digitalWrite(TOUCH_PIN_RST, HIGH);
    delay(10);
    pinMode(GPIO_NUM_18, INPUT);
    delay(80);

    Wire.begin(TOUCH_PIN_SDA, TOUCH_PIN_SCL, 400000);
    touchReady_ = initGT911();

    // 5. Smooth 128x128 radial glow LUT in PSRAM
    glowLut_ = (uint8_t*)heap_caps_malloc(128 * 128, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (glowLut_) {
      for (int y = 0; y < 128; y++) {
        float dy = (y - 63.5f) / 64.0f;
        for (int x = 0; x < 128; x++) {
          float dx = (x - 63.5f) / 64.0f;
          float d2 = dx * dx + dy * dy;
          if (d2 >= 1.0f) {
            glowLut_[y * 128 + x] = 0;
          } else {
            float f = 1.0f - d2;
            glowLut_[y * 128 + x] = (uint8_t)(f * f * 255.0f);
          }
        }
      }
    }

    Serial.printf("[Renderer8048] esp_lcd 800x480 RGB IPS ready (14MHz). Touch=%s (0x%02X hwMax=%ux%u), Free PSRAM=%u KB\n",
                  touchReady_ ? "GT911 OK" : "NONE",
                  (unsigned)gtAddr_, (unsigned)gtMaxX_, (unsigned)gtMaxY_,
                  (unsigned)(ESP.getFreePsram() / 1024));
    return true;
  }

  void applyHardwarePrefs(uint8_t brightness, bool rot180) {
    if (brightness != curBrightness_) {
      curBrightness_ = brightness;
      ledcWrite(kBlPwmCh, brightness);
      uiDirty_ = true;
    }
    if (rot180 != curRot180_) {
      curRot180_ = rot180;
      // Note: ESP-IDF 4.4 esp_lcd_panel_mirror returns ESP_ERR_NOT_SUPPORTED on RGB panels,
      // so 180-deg rotation is performed cleanly in pushSpriteToPanel() + matching touch flip.
      fullRedraw_ = true;
      uiDirty_ = true;
    }
  }

  // Poll GT911 capacitive touch at 50Hz via direct Wire I2C with auto-scaling
  void pollTouch(uint32_t nowMs) {
    if (!touchReady_) return;
    if (nowMs - lastTouchPollMs_ < 20UL) return;
    lastTouchPollMs_ = nowMs;

    uint8_t status = 0;
    if (!gtReadReg(0x814E, &status, 1)) return;

    bool hasUpdate = (status & 0x80) != 0;
    bool down = touchDown_;
    uint16_t tx = touchLastX_, ty = touchLastY_;

    if (hasUpdate) {
      uint8_t pts = status & 0x0F;
      if (pts > 0 && pts <= 5) {
        uint8_t buf[6] = {};
        if (gtReadReg(0x814F, buf, 6)) {
          uint16_t rawX = (uint16_t)buf[1] | ((uint16_t)buf[2] << 8);
          uint16_t rawY = (uint16_t)buf[3] | ((uint16_t)buf[4] << 8);
          // Only auto-expand if a different hardware batch genuinely outputs 800x480
          // (far beyond 480x272 edge jitter like rawX=481 or rawY=273!)
          if ((rawX > 540 && rawX <= 1024) || (rawY > 320 && rawY <= 600)) {
            gtMaxX_ = SCREEN_W;
            gtMaxY_ = SCREEN_H;
          }
          int rx = (gtMaxX_ > 0) ? ((int)rawX * SCREEN_W / (int)gtMaxX_) : (int)rawX;
          int ry = (gtMaxY_ > 0) ? ((int)rawY * SCREEN_H / (int)gtMaxY_) : (int)rawY;
          rx = constrain(rx, 0, SCREEN_W - 1);
          ry = constrain(ry, 0, SCREEN_H - 1);
          if (curRot180_) {
            rx = (SCREEN_W - 1) - rx;
            ry = (SCREEN_H - 1) - ry;
          }
          tx = (uint16_t)rx;
          ty = (uint16_t)ry;
          lastRawX_ = rawX;
          lastRawY_ = rawY;
          down = true;
          lastTouchSeenMs_ = nowMs;
        }
      } else {
        down = false;
      }
      gtWriteRegByte(0x814E, 0x00); // Acknowledge scan frame so GT911 scans next frame
    } else if (touchDown_ && (nowMs - lastTouchSeenMs_ > 160UL)) {
      down = false;
    }

    if (down && !touchDown_) {
      touchDown_ = true;
      touchStartX_ = tx;
      touchStartY_ = ty;
      touchLastX_ = tx;
      touchLastY_ = ty;
      touchStartMs_ = nowMs;
    } else if (down && touchDown_) {
      touchLastX_ = tx;
      touchLastY_ = ty;
    } else if (!down && touchDown_) {
      touchDown_ = false;
      if (nowMs - lastTouchActionMs_ < 160UL) return;
      lastTouchActionMs_ = nowMs;

      int dx = (int)touchLastX_ - (int)touchStartX_;
      int dy = (int)touchLastY_ - (int)touchStartY_;
      uint16_t x = touchLastX_;
      uint16_t y = touchLastY_;
      Serial.printf("[Touch] raw=(%u,%u) -> screen=(%u,%u) delta=(%d,%d)\n",
                    (unsigned)lastRawX_, (unsigned)lastRawY_, (unsigned)x, (unsigned)y, dx, dy);

      IslandState snap = gState.snapshot();
      bool inPortal = (snap.netMode == NET_PORTAL_AP && !snap.hidePortalOverlay);

      if (inPortal) {
        // Big "返回舞台" button on right half of portal screen (generous hitbox)
        if (x >= 380 && x <= 799 && y >= 310 && y <= 479) {
          gState.update([](IslandState& s) { s.hidePortalOverlay = true; });
          fullRedraw_ = true;
          Serial.println("[Touch] Portal -> back to stage");
        }
        return;
      }

      // 1. Left Hero Stage (x: 16..376): Swipe left/right = switch skin, Tap = poke!
      if (touchStartX_ < 380) {
        if (abs(dx) > 48 && abs(dx) > abs(dy)) {
          // Swipe right -> move right (+1) on skin grid; swipe left -> move left (-1)
          int dir = (dx > 0) ? 1 : -1;
          gState.update([dir](IslandState& s) {
            int next = ((int)s.skin + dir + SKIN_COUNT) % SKIN_COUNT;
            s.skin = (SkinId)next;
            s.pokeNonce++;
            s.configDirty = true;
          });
          Serial.printf("[Touch] Stage swipe -> skin %+d\n", dir);
        } else {
          gState.update([](IslandState& s) { s.pokeNonce++; });
          Serial.println("[Touch] Stage tap -> poke star-jump!");
        }
        return;
      }

      // 2. Right Panel: 3 Traffic-Light Mood Preview Cards (y: 148..258)
      if (x >= 392 && x <= 784 && y >= 146 && y <= 262) {
        MoodId picked = MOOD_ATTENTION;
        if (x < 522)      picked = MOOD_ATTENTION;
        else if (x < 654) picked = MOOD_WORKING;
        else              picked = MOOD_DONE;

        gState.update([picked](IslandState& s) {
          if (s.localPreviewActive && s.localPreviewMood == picked) {
            s.localPreviewActive = false;
            s.localPreviewMood = MOOD_IDLE;
          } else {
            s.localPreviewActive = true;
            s.localPreviewMood = picked;
          }
          s.linkSource = LINK_NONE;
        });
        Serial.printf("[Touch] Mood card tapped: %s\n", moodToString(picked));
        return;
      }

      // 3. Right Panel: 2x3 Skin Picker Grid (x: 392..784, y: 270..378)
      if (x >= 392 && x <= 784 && y >= 268 && y <= 382) {
        int col = constrain((int)(x - 392) / 132, 0, 2);
        int row = (y < 325) ? 0 : 1;
        uint8_t idx = (uint8_t)(row * 3 + col);
        if (idx < SKIN_COUNT) {
          gState.update([idx](IslandState& s) {
            s.skin = (SkinId)idx;
            s.pokeNonce++;
            s.configDirty = true;
          });
          Serial.printf("[Touch] Skin selected: %s\n", kSkins[idx].id);
        }
        return;
      }

      // 4. Right Panel: Bottom 4 Utility Touch Buttons (x: 392..784, y: 390..464)
      if (x >= 392 && x <= 784 && y >= 388 && y <= 470) {
        int slot = constrain((int)(x - 392) / 98, 0, 3);
        if (slot == 0) {
          gState.update([](IslandState& s) {
            s.brightness = (uint8_t)max(45, (int)s.brightness - 35);
            s.configDirty = true;
          });
          Serial.println("[Touch] Brightness -");
        } else if (slot == 1) {
          gState.update([](IslandState& s) {
            s.brightness = (uint8_t)min(255, (int)s.brightness + 35);
            s.configDirty = true;
          });
          Serial.println("[Touch] Brightness +");
        } else if (slot == 2) {
          gState.update([](IslandState& s) {
            s.rotate180 = !s.rotate180;
            s.configDirty = true;
          });
          Serial.println("[Touch] Rotate 180 toggled");
        } else {
          gState.update([](IslandState& s) {
            s.forcePortalRequested = true;
            s.hidePortalOverlay = false;
          });
          fullRedraw_ = true;
          Serial.println("[Touch] WiFi Portal requested");
        }
      }
    }
  }

  void renderFrame(const IslandState& st, uint32_t nowMs) {
    if (!panel_) return;
    applyHardwarePrefs(st.brightness, st.rotate180);

    if (st.pokeNonce != lastPokeNonce_) {
      lastPokeNonce_ = st.pokeNonce;
      pokeStartMs_ = nowMs;
      spawnPokeBurst(kStageW * 0.5f, 185.0f);
    }

    bool showPortal = (st.netMode == NET_PORTAL_AP && !st.hidePortalOverlay);
    if (showPortal != wasPortal_) {
      wasPortal_ = showPortal;
      fullRedraw_ = true;
    }

    if (showPortal) {
      if (fullRedraw_) {
        fullRedraw_ = false;
        drawPortalScreenFull(st);
        pushSpriteToPanel(canvas_, 0, 0);
      }
      return;
    }

    float dt = (lastFrameMs_ == 0) ? 0.036f : min(0.1f, (nowMs - lastFrameMs_) / 1000.0f);
    lastFrameMs_ = nowMs;
    float t = nowMs / 1000.0f;

    bool macLinked = (st.linkSource != LINK_NONE) && ((nowMs - st.lastSyncMs) < MAC_LINK_TIMEOUT_MS);
    bool isLocalDemo = !macLinked && st.localPreviewActive;
    MoodId effectiveMood = macLinked ? st.mood : (isLocalDemo ? st.localPreviewMood : MOOD_IDLE);

    uint16_t showRed    = macLinked ? st.redCount    : (isLocalDemo && effectiveMood == MOOD_ATTENTION ? 1 : 0);
    uint16_t showYellow = macLinked ? st.yellowCount : (isLocalDemo && effectiveMood == MOOD_WORKING   ? 2 : 0);
    uint16_t showGreen  = macLinked ? st.greenCount  : (isLocalDemo && effectiveMood == MOOD_DONE      ? 2 : 0);

    char timeBuf[16] = "--:--";
    getFormattedTime(st, timeBuf, sizeof(timeBuf));
    bool showIpBanner = (st.netMode == NET_WIFI_OK && st.wifiConnectedAtMs > 0 &&
                         (nowMs - st.wifiConnectedAtMs) < 15000UL);
    bool authWarn = (!macLinked && st.pairRequired && st.lastRejectedMs > 0 &&
                     (nowMs - st.lastRejectedMs) < 12000UL);

    // Always animate the left mascot stage first
    renderLeftStage(st, effectiveMood, dt, t, nowMs);

    uint32_t uiHash = computeUiHash(st, effectiveMood, macLinked, isLocalDemo,
                                    showRed, showYellow, showGreen, timeBuf, showIpBanner, authWarn);
    if (fullRedraw_ || uiDirty_ || uiHash != lastUiHash_) {
      fullRedraw_ = false;
      uiDirty_ = false;
      lastUiHash_ = uiHash;
      drawStaticConsole(st, effectiveMood, macLinked, isLocalDemo,
                        showRed, showYellow, showGreen, timeBuf, showIpBanner, authWarn);
      // Composite latest stage frame directly into canvas_ before single tear-free full push
      blitSpriteToCanvas(stage_, kStageX, kStageY);
      pushSpriteToPanel(canvas_, 0, 0);
    } else {
      // Fast 28fps partial push: ONLY the 332x364 animated hero stage!
      pushSpriteToPanel(stage_, kStageX, kStageY);
    }
  }

private:
  esp_lcd_panel_handle_t panel_ = nullptr;
  bool                   touchReady_ = false;
  uint8_t                gtAddr_ = 0x5D;
  // Sunton ESP32-8048S043C GT911 glass outputs 0..479 x 0..271 even when reg 0x8048 reports 1024x600
  uint16_t               gtMaxX_ = 480;
  uint16_t               gtMaxY_ = 272;
  uint16_t               lastRawX_ = 0, lastRawY_ = 0;
  uint32_t               lastTouchSeenMs_ = 0;

  bool gtReadReg(uint16_t reg, uint8_t* out, size_t len) {
    Wire.beginTransmission(gtAddr_);
    Wire.write((uint8_t)(reg >> 8));
    Wire.write((uint8_t)(reg & 0xFF));
    if (Wire.endTransmission(false) != 0) return false;
    size_t got = Wire.requestFrom((int)gtAddr_, (int)len, (int)true);
    if (got != len) return false;
    for (size_t i = 0; i < len; i++) out[i] = (uint8_t)Wire.read();
    return true;
  }

  bool gtWriteRegByte(uint16_t reg, uint8_t val) {
    Wire.beginTransmission(gtAddr_);
    Wire.write((uint8_t)(reg >> 8));
    Wire.write((uint8_t)(reg & 0xFF));
    Wire.write(val);
    return Wire.endTransmission(true) == 0;
  }

  bool initGT911() {
    const uint8_t addrs[2] = { 0x5D, 0x14 };
    for (int i = 0; i < 2; i++) {
      gtAddr_ = addrs[i];
      uint8_t pid[4] = {};
      if (gtReadReg(0x8140, pid, 4)) {
        uint8_t cfg[6] = {};
        uint16_t regX = 0, regY = 0;
        if (gtReadReg(0x8048, cfg, 6)) {
          regX = (uint16_t)cfg[0] | ((uint16_t)cfg[1] << 8);
          regY = (uint16_t)cfg[2] | ((uint16_t)cfg[3] << 8);
          // Only trust regX/regY if it explicitly matches 800x480; 1024x600 Sunton batch actually outputs 480x272!
          if (regX == SCREEN_W && regY == SCREEN_H) {
            gtMaxX_ = SCREEN_W;
            gtMaxY_ = SCREEN_H;
          } else {
            gtMaxX_ = 480;
            gtMaxY_ = 272;
          }
          Serial.printf("[Touch] GT911 found at 0x%02X PID='%c%c%c%c' reg=%ux%u -> map=%ux%u sw1=0x%02X\n",
                        (unsigned)gtAddr_,
                        (pid[0] >= 32 && pid[0] < 127) ? pid[0] : '?',
                        (pid[1] >= 32 && pid[1] < 127) ? pid[1] : '?',
                        (pid[2] >= 32 && pid[2] < 127) ? pid[2] : '?',
                        (pid[3] >= 32 && pid[3] < 127) ? pid[3] : ' ',
                        (unsigned)regX, (unsigned)regY,
                        (unsigned)gtMaxX_, (unsigned)gtMaxY_, (unsigned)cfg[5]);
        }
        gtWriteRegByte(0x814E, 0x00);
        return true;
      }
    }
    Serial.println("[Touch] GT911 not found on 0x5D or 0x14!");
    return false;
  }

  LGFX_Sprite canvas_; // 800x480 PSRAM full-frame static compositor (rgb565_nonswapped)
  LGFX_Sprite stage_;  // 332x364 PSRAM 28fps mascot stage (rgb565_nonswapped)
  uint8_t*    glowLut_ = nullptr;

  uint8_t  curBrightness_ = 225;
  bool     curRot180_ = false;
  bool     fullRedraw_ = true;
  bool     uiDirty_ = true;
  bool     wasPortal_ = false;
  uint32_t lastUiHash_ = 0;

  uint32_t lastFrameMs_ = 0;
  uint32_t lastPokeNonce_ = 0;
  uint32_t pokeStartMs_ = 0;

  // Touch state
  bool     touchDown_ = false;
  uint16_t touchStartX_ = 0, touchStartY_ = 0;
  uint16_t touchLastX_ = 0, touchLastY_ = 0;
  uint32_t touchStartMs_ = 0;
  uint32_t lastTouchActionMs_ = 0;
  uint32_t lastTouchPollMs_ = 0;

  // Stage animation state
  float curAuraR_ = 150, curAuraG_ = 165, curAuraB_ = 200;
  static constexpr int kMaxParticles = 26;
  Particle8048 particles_[kMaxParticles];
  float particleSpawnAccum_ = 0.0f;

  static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return ((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3);
  }

  static inline uint16_t blend565(uint16_t bg, uint16_t fg, uint8_t alpha) {
    if (alpha == 0) return bg;
    if (alpha >= 252) return fg;
    uint32_t inv = 255 - alpha;
    uint32_t br = (bg >> 11) & 0x1F, bgc = (bg >> 5) & 0x3F, bb = bg & 0x1F;
    uint32_t fr = (fg >> 11) & 0x1F, fgc = (fg >> 5) & 0x3F, fb = fg & 0x1F;
    uint32_t r = (fr * alpha + br * inv + 127) / 255;
    uint32_t g = (fgc * alpha + bgc * inv + 127) / 255;
    uint32_t b = (fb * alpha + bb * inv + 127) / 255;
    return (uint16_t)((r << 11) | (g << 5) | b);
  }

  void blitSpriteToCanvas(LGFX_Sprite& src, int dstX, int dstY) {
    uint16_t* dstFb = (uint16_t*)canvas_.getBuffer();
    const uint16_t* srcFb = (const uint16_t*)src.getBuffer();
    if (!dstFb || !srcFb) return;
    int sw = src.width(), sh = src.height();
    for (int y = 0; y < sh; y++) {
      memcpy(dstFb + (dstY + y) * SCREEN_W + dstX, srcFb + y * sw, sw * sizeof(uint16_t));
    }
  }

  // Push sprite to RGB panel with zero-extra-RAM in-place 180-deg rotation when curRot180_ is true.
  // Because canvas_ and stage_ are redrawn fresh before each push, reversing in-place is safe & ~1.5ms!
  void pushSpriteToPanel(LGFX_Sprite& spr, int x, int y) {
    uint16_t* fb = (uint16_t*)spr.getBuffer();
    if (!panel_ || !fb) return;
    const int w = spr.width();
    const int h = spr.height();
    if (!curRot180_) {
      esp_lcd_panel_draw_bitmap(panel_, x, y, x + w, y + h, fb);
      return;
    }
    const size_t n = (size_t)w * (size_t)h;
    uint16_t* lo = fb;
    uint16_t* hi = fb + n - 1;
    while (lo < hi) {
      uint16_t tmp = *lo;
      *lo++ = *hi;
      *hi-- = tmp;
    }
    const int dx0 = SCREEN_W - (x + w);
    const int dy0 = SCREEN_H - (y + h);
    esp_lcd_panel_draw_bitmap(panel_, dx0, dy0, dx0 + w, dy0 + h, fb);
  }

  void getMoodAuraColor(MoodId mood, const SkinMeta& skin, float& r, float& g, float& b) {
    switch (mood) {
      case MOOD_IDLE:
        r = skin.r * 0.55f + 42.0f;
        g = skin.g * 0.55f + 50.0f;
        b = skin.b * 0.65f + 78.0f;
        break;
      case MOOD_WORKING:
        r = 64.0f + skin.r * 0.34f;
        g = 168.0f + skin.g * 0.25f;
        b = 255.0f;
        break;
      case MOOD_DONE:
        r = 46.0f; g = 235.0f; b = 152.0f;
        break;
      case MOOD_ATTENTION:
      default:
        r = 255.0f; g = 66.0f; b = 78.0f;
        break;
    }
  }

  static void sanitizeAscii(const char* src, char* dst, size_t dstSize, size_t maxChars) {
    if (!dst || dstSize == 0) return;
    size_t out = 0;
    bool prevSpace = true;
    for (const char* p = src ? src : ""; *p && out + 1 < dstSize && out < maxChars; ++p) {
      unsigned char c = (unsigned char)*p;
      if (c >= 33 && c <= 126) {
        dst[out++] = (char)c;
        prevSpace = false;
      } else if (!prevSpace && out + 1 < dstSize && out < maxChars) {
        dst[out++] = ' ';
        prevSpace = true;
      }
    }
    while (out > 0 && dst[out - 1] == ' ') out--;
    dst[out] = '\0';
  }

  uint32_t computeUiHash(const IslandState& st, MoodId mood, bool macLinked, bool isDemo,
                         uint16_t red, uint16_t yellow, uint16_t green,
                         const char* timeBuf, bool showIpBanner, bool authWarn) {
    uint32_t h = 2166136261u;
    auto mix = [&h](uint32_t v) { h ^= v; h *= 16777619u; };
    mix(st.skin);
    mix(mood);
    mix(macLinked ? 1 : 0);
    mix(isDemo ? 1 : 0);
    mix(red); mix(yellow); mix(green);
    mix(st.netMode);
    mix(st.linkSource);
    mix(st.brightness);
    mix(st.rotate180 ? 1 : 0);
    mix(showIpBanner ? 1 : 0);
    mix(authWarn ? 1 : 0);
    mix(st.pairRequired ? 1 : 0);
    for (const char* p = timeBuf; *p; ++p) mix((uint8_t)*p);
    for (const char* p = st.activeApp; *p; ++p) mix((uint8_t)*p);
    for (const char* p = st.ipStr; *p; ++p) mix((uint8_t)*p);
    for (const char* p = st.deviceName; *p; ++p) mix((uint8_t)*p);
    for (const char* p = st.pairCode; *p; ++p) mix((uint8_t)*p);
    for (const char* p = st.macName; *p; ++p) mix((uint8_t)*p);
    return h;
  }

  // Blit anti-aliased A8 Chinese label onto any native RGB565 (rgb565_nonswapped) LGFX_Sprite
  void blitLabelOnSprite(LGFX_Sprite& dst, LabelId id, int x, int y, uint16_t fgColor, bool centerX = false) {
    const DecodedLabel& lbl = gAssets.getLabel(id);
    uint16_t* fb = (uint16_t*)dst.getBuffer();
    if (!fb || !lbl.valid()) return;
    int bw = dst.width(), bh = dst.height();
    int dx = centerX ? (x - lbl.w / 2) : x;
    int dy = y;
    int sx0 = max(0, -dx);
    int sy0 = max(0, -dy);
    int sx1 = min((int)lbl.w, bw - dx);
    int sy1 = min((int)lbl.h, bh - dy);
    for (int sy = sy0; sy < sy1; sy++) {
      uint16_t* dstRow = fb + (dy + sy) * bw;
      const uint8_t* aRow = lbl.alpha + (size_t)sy * lbl.w;
      for (int sx = sx0; sx < sx1; sx++) {
        uint8_t a = aRow[sx];
        if (a < 8) continue;
        if (a >= 250) {
          dstRow[dx + sx] = fgColor;
        } else {
          dstRow[dx + sx] = blend565(dstRow[dx + sx], fgColor, a);
        }
      }
    }
  }

  void drawAmbientGlowOnStage(int cx, int cy, uint8_t cr, uint8_t cg, uint8_t cb, float intensity) {
    if (!glowLut_) return;
    uint16_t* fb = (uint16_t*)stage_.getBuffer();
    if (!fb) return;
    const int rad = 154;
    int x0 = max(0, cx - rad);
    int x1 = min(kStageW - 1, cx + rad - 1);
    int y0 = max(0, cy - rad);
    int y1 = min(kStageH - 1, cy + rad - 1);
    int scale = (int)(intensity * 256.0f);

    for (int y = y0; y <= y1; y++) {
      int ly = ((y - (cy - rad)) * 128) / (rad * 2);
      if (ly < 0 || ly >= 128) continue;
      const uint8_t* lutRow = glowLut_ + ly * 128;
      uint16_t* fbRow = fb + y * kStageW;
      for (int x = x0; x <= x1; x++) {
        int lx = ((x - (cx - rad)) * 128) / (rad * 2);
        if (lx < 0 || lx >= 128) continue;
        uint32_t v = (lutRow[lx] * scale) >> 8;
        if (v < 14) continue;
        uint8_t pr = (uint8_t)((cr * v) >> 8);
        uint8_t pg = (uint8_t)((cg * v) >> 8);
        uint8_t pb = (uint8_t)((cb * v) >> 8);
        if (v < 36) pg &= 0xF8;
        if ((pr | pg | pb) < 8) continue;
        fbRow[x] = rgb565(pr, pg, pb);
      }
    }
  }

  void blitSpriteA8ScaledOnStage(const DecodedSprite& sp, float footCenterX, float footY,
                                 float scaleX, float scaleY, bool flipX) {
    uint16_t* fb = (uint16_t*)stage_.getBuffer();
    if (!fb || !sp.valid()) return;

    int dstW = max(1, (int)roundf(sp.w * scaleX));
    int dstH = max(1, (int)roundf(sp.h * scaleY));
    int dx0 = (int)roundf(footCenterX - dstW * 0.5f);
    int dy0 = (int)roundf(footY - dstH);

    int xStart = max(0, dx0);
    int yStart = max(0, dy0);
    int xEnd   = min(kStageW, dx0 + dstW);
    int yEnd   = min(kStageH, dy0 + dstH);
    if (xStart >= xEnd || yStart >= yEnd) return;

    int32_t stepX = ((int32_t)sp.w << 16) / dstW;
    int32_t stepY = ((int32_t)sp.h << 16) / dstH;

    int32_t srcYfp = (yStart - dy0) * stepY;
    for (int y = yStart; y < yEnd; y++) {
      int sy = srcYfp >> 16;
      srcYfp += stepY;
      if (sy < 0 || sy >= sp.h) continue;

      uint16_t* dstRow = fb + y * kStageW;
      const uint8_t* srcRow = sp.data + (size_t)sy * sp.w * 3;
      int32_t srcXfp = (xStart - dx0) * stepX;

      for (int x = xStart; x < xEnd; x++) {
        int sx = srcXfp >> 16;
        srcXfp += stepX;
        if (sx < 0 || sx >= sp.w) continue;
        int rx = flipX ? (sp.w - 1 - sx) : sx;
        const uint8_t* p = srcRow + rx * 3;
        uint8_t a = p[2];
        if (a < 6) continue;
        uint16_t fg = (uint16_t)p[0] | ((uint16_t)p[1] << 8);
        if (a >= 250) {
          dstRow[x] = fg;
        } else {
          dstRow[x] = blend565(dstRow[x], fg, a);
        }
      }
    }
  }

  void spawnPokeBurst(float cx, float cy) {
    int spawned = 0;
    for (int i = 0; i < kMaxParticles && spawned < 18; i++) {
      if (particles_[i].active) continue;
      float ang = (spawned / 18.0f) * 6.28318f + (random(0, 20) / 100.0f);
      float spd = 75.0f + random(0, 85);
      particles_[i].active = true;
      particles_[i].kind = 4;
      particles_[i].x = cx;
      particles_[i].y = cy;
      particles_[i].vx = cosf(ang) * spd;
      particles_[i].vy = sinf(ang) * spd - 30.0f;
      particles_[i].life = 0.0f;
      particles_[i].maxLife = 0.72f + random(0, 35) / 100.0f;
      particles_[i].r = 255;
      particles_[i].g = (spawned % 2 == 0) ? 228 : 170;
      particles_[i].b = (spawned % 3 == 0) ? 115 : 255;
      particles_[i].sz = 3;
      spawned++;
    }
  }

  void renderLeftStage(const IslandState& st, MoodId mood, float dt, float t, uint32_t nowMs) {
    const SkinMeta& skin = kSkins[st.skin];
    const SkinSprites& sprites = gAssets.getSkin(st.skin);

    float targetR, targetG, targetB;
    getMoodAuraColor(mood, skin, targetR, targetG, targetB);
    float blendRate = min(1.0f, dt * 4.5f);
    curAuraR_ += (targetR - curAuraR_) * blendRate;
    curAuraG_ += (targetG - curAuraG_) * blendRate;
    curAuraB_ += (targetB - curAuraB_) * blendRate;

    stage_.fillScreen(rgb565(8, 10, 15));

    float breathSpeed = (mood == MOOD_ATTENTION) ? 5.8f
                      : (mood == MOOD_WORKING)   ? 3.1f
                      : (mood == MOOD_DONE)      ? 2.8f : 1.4f;
    float breath = 0.5f + 0.5f * sinf(t * breathSpeed);
    float glowPower = (mood == MOOD_IDLE)      ? (0.20f + 0.08f * breath)
                    : (mood == MOOD_WORKING)   ? (0.34f + 0.12f * breath)
                    : (mood == MOOD_DONE)      ? (0.38f + 0.12f * breath)
                    :                            (0.42f + 0.22f * breath);
    drawAmbientGlowOnStage(kStageW / 2, 186, (uint8_t)curAuraR_, (uint8_t)curAuraG_, (uint8_t)curAuraB_, glowPower);

    // Mood backdrop atmosphere
    if (mood == MOOD_IDLE) {
      for (int i = 0; i < 20; i++) {
        float tw = 0.25f + 0.75f * (0.5f + 0.5f * sinf(t * 1.6f + kStars8048[i].phase * 0.045f));
        uint16_t c = rgb565((uint8_t)((145 + skin.r * 0.35f) * tw),
                            (uint8_t)((160 + skin.g * 0.35f) * tw),
                            (uint8_t)((220 + skin.b * 0.15f) * tw));
        int x = kStars8048[i].x, y = kStars8048[i].y;
        if (kStars8048[i].size >= 2 && tw > 0.65f) {
          stage_.drawFastHLine(x - 3, y, 7, c);
          stage_.drawFastVLine(x, y - 3, 7, c);
        } else {
          stage_.fillCircle(x, y, 1, c);
        }
      }
    } else if (mood == MOOD_WORKING) {
      for (int i = 0; i < 8; i++) {
        int lx = (i < 4) ? (16 + i * 18) : (262 + (i - 4) * 18);
        float phase = fmodf(t * (0.95f + (i % 3) * 0.25f) + i * 0.27f, 1.0f);
        int ly = 320 - (int)(phase * 280.0f);
        int len = 18 + (i % 3) * 10;
        float fade = sinf(phase * 3.14159f) * 0.48f;
        uint16_t c = rgb565((uint8_t)((70 + skin.r * 0.4f) * fade),
                            (uint8_t)((168 + skin.g * 0.3f) * fade),
                            (uint8_t)(255 * fade));
        stage_.drawFastVLine(lx, max(12, ly - len), min(len, ly - 12), c);
      }
    } else if (mood == MOOD_DONE) {
      int xL = 148 + (int)(sinf(t * 2.1f) * 68.0f);
      int xR = 184 - (int)(sinf(t * 1.8f + 0.8f) * 68.0f);
      uint16_t beamL = rgb565(18, 66, 48);
      uint16_t beamR = rgb565(60, 50, 18);
      for (int k = -14; k <= 14; k += 7) {
        stage_.drawLine(24, 6, xL + k, 324, beamL);
        stage_.drawLine(kStageW - 24, 6, xR + k, 324, beamR);
      }
    } else if (mood == MOOD_ATTENTION) {
      for (int k = 0; k < 2; k++) {
        float p = fmodf(t * 1.15f + k * 0.5f, 1.0f);
        int rad = (int)(56 + p * 98);
        float a = (1.0f - p) * 0.7f;
        uint16_t rc = rgb565((uint8_t)(255 * a), (uint8_t)(66 * a), (uint8_t)(78 * a));
        stage_.drawCircle(kStageW / 2, 188, rad, rc);
        if (rad > 2) stage_.drawCircle(kStageW / 2, 188, rad - 1, rc);
      }
    }

    // Perspective spotlight floor ellipse
    const int fy = 318;
    stage_.fillEllipse(kStageW / 2, fy, 118, 17,
                       rgb565((uint8_t)(curAuraR_ * (0.10f + 0.03f * breath)),
                              (uint8_t)(curAuraG_ * (0.10f + 0.03f * breath)) & 0xF8,
                              (uint8_t)(curAuraB_ * (0.10f + 0.03f * breath))));
    stage_.drawEllipse(kStageW / 2, fy, 118, 17,
                       rgb565((uint8_t)(curAuraR_ * (0.40f + 0.16f * breath)),
                              (uint8_t)(curAuraG_ * (0.40f + 0.16f * breath)),
                              (uint8_t)(curAuraB_ * (0.40f + 0.16f * breath))));

    // Hero 220x220 mascot choreography + foot-anchored Squash & Stretch
    float pokeAge = (pokeStartMs_ > 0 && nowMs >= pokeStartMs_) ? ((nowMs - pokeStartMs_) / 1000.0f) : 99.0f;
    float offsetX = 0.0f, offsetY = 0.0f;
    float scaleX = 1.0f, scaleY = 1.0f;
    bool flipX = false;
    const DecodedSprite* curSprite = &sprites.idle;

    if (pokeAge < 0.72f && sprites.done.valid()) {
      curSprite = &sprites.done;
      float p = pokeAge / 0.72f;
      if (p < 0.15f) {
        float c = sinf((p / 0.15f) * 3.14159f);
        scaleY = 1.0f - 0.11f * c;
        scaleX = 1.0f + 0.09f * c;
      } else if (p < 0.80f) {
        float arc = sinf(((p - 0.15f) / 0.65f) * 3.14159f);
        offsetY = -arc * 36.0f;
        scaleY = 1.0f + 0.09f * arc;
        scaleX = 1.0f - 0.06f * arc;
      } else {
        float sq = sinf(((p - 0.80f) / 0.20f) * 3.14159f);
        scaleY = 1.0f - 0.10f * sq;
        scaleX = 1.0f + 0.08f * sq;
      }
    } else if (mood == MOOD_IDLE) {
      curSprite = &sprites.idle;
      float b = sinf(t * 2.0f);
      scaleY = 1.0f + 0.032f * b;
      scaleX = 1.0f - 0.025f * b;
      offsetY = -max(0.0f, b) * 3.5f;
    } else if (mood == MOOD_WORKING) {
      if (skin.isDuoduo) {
        float cycle = fmodf(t, 11.0f);
        if (cycle < 4.4f) {
          curSprite = &sprites.run[0];
          float patrol = sinf(cycle * 1.45f);
          offsetX = patrol * 44.0f;
          flipX = (cosf(cycle * 1.45f) < 0);
          float step = fabsf(sinf(cycle * 8.5f));
          offsetY = -step * 11.0f;
          scaleY = 0.95f + step * 0.09f;
          scaleX = 1.04f - step * 0.07f;
        } else if (cycle < 6.2f) {
          curSprite = &sprites.run[1];
          float arc = sinf((fmodf(cycle - 4.4f, 0.9f) / 0.9f) * 3.14159f);
          offsetY = -arc * 28.0f;
          scaleY = 0.94f + arc * 0.14f;
          scaleX = 1.05f - arc * 0.10f;
        } else if (cycle < 8.6f) {
          curSprite = &sprites.run[2];
          float b = sinf(t * 4.2f);
          scaleY = 1.0f + 0.03f * b;
          scaleX = 1.0f - 0.02f * b;
        } else {
          curSprite = &sprites.run[3];
          float b = sinf(t * 4.5f);
          scaleY = 1.0f + 0.04f * b;
          scaleX = 1.0f - 0.03f * b;
        }
      } else {
        int frame = ((int)(t * 8.5f)) % 4;
        curSprite = sprites.run[frame].valid() ? &sprites.run[frame] : &sprites.working;
        float patrol = sinf(t * 1.15f);
        offsetX = patrol * 42.0f;
        flipX = (cosf(t * 1.15f) < 0);
        float step = fabsf(sinf(t * 8.5f * 1.57f));
        offsetY = -step * 11.0f;
        scaleY = 0.95f + step * 0.09f;
        scaleX = 1.04f - step * 0.07f;
      }
    } else if (mood == MOOD_DONE) {
      int frame = ((int)(t * 6.5f)) % 4;
      curSprite = sprites.dance[frame].valid() ? &sprites.dance[frame] : &sprites.done;
      float beat = fabsf(sinf(t * 6.5f));
      offsetY = -beat * 20.0f;
      offsetX = sinf(t * 3.25f) * 16.0f;
      scaleY = 0.92f + beat * 0.14f;
      scaleX = 1.07f - beat * 0.10f;
    } else { // MOOD_ATTENTION
      curSprite = sprites.attention.valid() ? &sprites.attention : &sprites.idle;
      float phase = fmodf(t, 1.35f);
      if (phase < 0.28f) {
        float arc = sinf((phase / 0.28f) * 3.14159f);
        offsetY = -arc * 24.0f;
        scaleY = 0.93f + arc * 0.14f;
        scaleX = 1.06f - arc * 0.10f;
      } else if (phase < 0.36f) {
        float sq = sinf(((phase - 0.28f) / 0.08f) * 3.14159f);
        scaleY = 1.0f - 0.11f * sq;
        scaleX = 1.0f + 0.09f * sq;
      } else if (phase < 0.60f) {
        float arc = sinf(((phase - 0.36f) / 0.24f) * 3.14159f);
        offsetY = -arc * 15.0f;
        scaleY = 0.95f + arc * 0.12f;
        scaleX = 1.04f - arc * 0.08f;
      } else if (phase < 0.85f) {
        offsetX = sinf((phase - 0.60f) * 38.0f) * 4.5f;
      }
    }

    // Dynamic contact shadow
    float jumpH = max(0.0f, -offsetY);
    int shRx = max(32, (int)(66 * scaleX - jumpH * 0.65f));
    int shRy = max(5,  (int)(10 - jumpH * 0.14f));
    stage_.fillEllipse((int)(kStageW * 0.5f + offsetX), 317, shRx, shRy, rgb565(10, 12, 18));

    // Blit crisp 220x220 Hero Mascot!
    if (curSprite && curSprite->valid()) {
      blitSpriteA8ScaledOnStage(*curSprite, kStageW * 0.5f + offsetX, 320.0f + offsetY, scaleX, scaleY, flipX);
    }

    // Working glowing comet energy wave bar along bottom of stage
    if (mood == MOOD_WORKING) {
      const int bx = 46, by = 346, bw = kStageW - 92, bh = 5;
      stage_.fillRoundRect(bx, by, bw, bh, 2, rgb565(22, 28, 42));
      float pos = 0.5f + 0.5f * sinf(t * 2.5f);
      int segW = 78;
      int segX = bx + (int)(pos * (bw - segW));
      stage_.fillRoundRect(segX, by, segW, bh, 2, rgb565(skin.r, skin.g, skin.b));
      stage_.fillRoundRect(segX + 18, by, segW - 36, bh, 2, rgb565(255, 224, 118));
    }

    // Attention coral "!" alert orb
    if (mood == MOOD_ATTENTION) {
      int bx = kStageW - 44;
      int by = (int)(54 + sinf(t * 7.5f) * 5.5f);
      stage_.fillCircle(bx, by, 20, rgb565(255, 68, 78));
      stage_.drawCircle(bx, by, 21, rgb565(255, 175, 180));
      stage_.setFont(&fonts::Font4);
      stage_.setTextColor(TFT_WHITE);
      stage_.drawString("!", bx + 1, by + 2);
      stage_.setFont(&fonts::Font0);
    }

    updateAndDrawParticles(mood, skin, kStageW * 0.5f + offsetX, dt, t);
  }

  void updateAndDrawParticles(MoodId mood, const SkinMeta& skin, float mascotX, float dt, float t) {
    float spawnRate = (mood == MOOD_IDLE)    ? 1.0f
                    : (mood == MOOD_WORKING) ? 8.0f
                    : (mood == MOOD_DONE)    ? 12.0f : 4.0f;
    particleSpawnAccum_ += dt * spawnRate;
    while (particleSpawnAccum_ >= 1.0f) {
      particleSpawnAccum_ -= 1.0f;
      for (int i = 0; i < kMaxParticles; i++) {
        if (particles_[i].active) continue;
        Particle8048& p = particles_[i];
        p.active = true;
        p.life = 0.0f;
        if (mood == MOOD_IDLE) {
          p.kind = 1;
          p.x = 224.0f + random(-12, 12);
          p.y = 112.0f + random(-10, 10);
          p.vx = 14.0f + random(0, 8);
          p.vy = -22.0f - random(0, 10);
          p.maxLife = 2.0f;
          p.r = 185; p.g = 205; p.b = 248;
          p.sz = 2;
        } else if (mood == MOOD_WORKING) {
          if (skin.isDuoduo) { p.kind = 3; p.r = 255; p.g = 148; p.b = 188; }
          else if (strcmp(skin.id, "deepseekWhale") == 0) { p.kind = 5; p.r = 105; p.g = 195; p.b = 255; }
          else if (strcmp(skin.id, "mochiGhost") == 0) { p.kind = 4; p.r = 186; p.g = 152; p.b = 255; }
          else if (strcmp(skin.id, "silverCoffee") == 0) { p.kind = 0; p.r = 255; p.g = 198; p.b = 124; }
          else { p.kind = 0; p.r = (random(0, 2) == 0) ? 255 : 102; p.g = 210; p.b = 255; }
          p.x = constrain(mascotX + random(-52, 53), 18.0f, (float)(kStageW - 18));
          p.y = 304.0f + random(-24, 10);
          p.vx = random(-24, 25);
          p.vy = -42.0f - random(0, 36);
          p.maxLife = 1.2f;
          p.sz = 3;
        } else if (mood == MOOD_DONE) {
          int pick = random(0, 5);
          p.kind = (pick == 0) ? 4 : (pick == 1 ? 6 : 2);
          p.x = 24.0f + random(0, kStageW - 48);
          p.y = (p.kind == 6) ? (220.0f + random(-40, 40)) : (18.0f + random(0, 44));
          p.vx = random(-26, 27);
          p.vy = (p.kind == 6) ? (-38.0f - random(0, 20)) : (36.0f + random(0, 40));
          p.maxLife = 1.75f;
          static const uint8_t pal[4][3] = {
            {56, 238, 154}, {255, 210, 74}, {112, 188, 255}, {255, 118, 174}
          };
          int c = random(0, 4);
          p.r = pal[c][0]; p.g = pal[c][1]; p.b = pal[c][2];
          p.sz = 3;
        } else {
          p.kind = 0;
          p.x = 64.0f + random(0, kStageW - 128);
          p.y = 120.0f + random(0, 140);
          p.vx = random(-26, 27);
          p.vy = -32.0f - random(0, 24);
          p.maxLife = 0.9f;
          p.r = 255; p.g = 88; p.b = 96;
          p.sz = 3;
        }
        break;
      }
    }

    for (int i = 0; i < kMaxParticles; i++) {
      Particle8048& p = particles_[i];
      if (!p.active) continue;
      p.life += dt;
      if (p.life >= p.maxLife) { p.active = false; continue; }
      p.x += p.vx * dt;
      p.y += p.vy * dt;
      if (p.kind == 4) p.vy += 120.0f * dt;

      float progress = p.life / p.maxLife;
      float alpha = (progress < 0.18f) ? (progress / 0.18f) : (1.0f - (progress - 0.18f) / 0.82f);
      alpha = constrain(alpha, 0.0f, 1.0f);
      uint16_t col = rgb565((uint8_t)(p.r * alpha), (uint8_t)(p.g * alpha), (uint8_t)(p.b * alpha));
      int ix = (int)p.x, iy = (int)p.y;
      if (ix < 8 || ix > kStageW - 8 || iy < 8 || iy > kStageH - 8) continue;

      if (p.kind == 1) {
        stage_.setFont(&fonts::Font2);
        stage_.setTextColor(col);
        stage_.setTextSize((progress > 0.45f) ? 2 : 1);
        stage_.drawString((progress > 0.45f) ? "Z" : "z", ix, iy);
        stage_.setTextSize(1);
        stage_.setFont(&fonts::Font0);
      } else if (p.kind == 4) {
        stage_.drawFastHLine(ix - 5, iy, 11, col);
        stage_.drawFastVLine(ix, iy - 5, 11, col);
        stage_.fillCircle(ix, iy, 1, TFT_WHITE);
      } else if (p.kind == 2) {
        int cw = ((int)(t * 11 + i) % 2 == 0) ? 6 : 3;
        stage_.fillRect(ix - cw / 2, iy - 3, cw, 6, col);
      } else if (p.kind == 3) {
        stage_.fillCircle(ix - 2, iy, 2, col);
        stage_.fillCircle(ix + 2, iy, 2, col);
        stage_.fillTriangle(ix - 4, iy + 1, ix + 4, iy + 1, ix, iy + 6, col);
      } else if (p.kind == 5) {
        stage_.drawCircle(ix, iy, 3 + (i % 3), col);
      } else if (p.kind == 6) {
        stage_.fillCircle(ix, iy + 3, 3, col);
        stage_.drawFastVLine(ix + 3, iy - 7, 10, col);
        stage_.drawFastHLine(ix + 3, iy - 7, 5, col);
      } else {
        stage_.fillCircle(ix, iy, p.sz, col);
      }
    }
  }

  void drawStaticConsole(const IslandState& st, MoodId mood, bool macLinked, bool isDemo,
                         uint16_t red, uint16_t yellow, uint16_t green,
                         const char* timeBuf, bool showIpBanner, bool authWarn) {
    const SkinMeta& skin = kSkins[st.skin];
    uint16_t moodRim = (mood == MOOD_ATTENTION) ? rgb565(225, 68, 78)
                     : (mood == MOOD_WORKING)   ? rgb565(72, 152, 245)
                     : (mood == MOOD_DONE)      ? rgb565(48, 206, 134)
                     :                            rgb565(44, 52, 70);

    canvas_.fillScreen(TFT_BLACK);

    // 1. Left Hero Stage outer card frame (x=16, y=16, w=360, h=448)
    canvas_.fillRoundRect(16, 16, 360, 448, 22, rgb565(8, 10, 15));
    canvas_.drawRoundRect(16, 16, 360, 448, 22, moodRim);
    canvas_.drawRoundRect(17, 17, 358, 446, 21, moodRim);

    // Left Hero Stage footer bar (x=28, y=398, w=336, h=52)
    canvas_.fillRoundRect(28, 398, 336, 52, 16, rgb565(18, 22, 32));
    canvas_.drawRoundRect(28, 398, 336, 52, 16, rgb565(42, 48, 66));
    canvas_.fillCircle(50, 424, 6, rgb565(skin.r, skin.g, skin.b));
    const DecodedLabel& skLg = gAssets.getLabel((LabelId)(LBL_SKIN_0 + st.skin));
    blitLabelOnSprite(canvas_, (LabelId)(LBL_SKIN_0 + st.skin), 64,
                      398 + (52 - (skLg.valid() ? skLg.h : 24)) / 2, TFT_WHITE, false);

    // Mood pill on right side of left footer
    LabelId moodLbl = LBL_MOOD_OFFLINE;
    uint16_t pillBg = rgb565(34, 38, 52), pillFg = rgb565(178, 186, 205);
    if (macLinked || isDemo) {
      switch (mood) {
        case MOOD_IDLE:      moodLbl = LBL_MOOD_IDLE;      pillBg = rgb565(34, 40, 56); pillFg = rgb565(204, 214, 232); break;
        case MOOD_WORKING:   moodLbl = LBL_MOOD_WORKING;   pillBg = rgb565(50, 40, 14); pillFg = rgb565(255, 206, 86);  break;
        case MOOD_DONE:      moodLbl = LBL_MOOD_DONE;      pillBg = rgb565(16, 54, 38); pillFg = rgb565(76, 238, 164);  break;
        case MOOD_ATTENTION: moodLbl = LBL_MOOD_ATTENTION; pillBg = rgb565(68, 18, 26); pillFg = rgb565(255, 114, 122); break;
        default: break;
      }
    }
    const DecodedLabel& ml = gAssets.getLabel(moodLbl);
    int bw = (ml.valid() ? ml.w : 74) + 22;
    int bx = 28 + 336 - bw - 10;
    canvas_.fillRoundRect(bx, 408, bw, 32, 16, pillBg);
    blitLabelOnSprite(canvas_, moodLbl, bx + 11, 408 + (32 - (ml.valid() ? ml.h : 18)) / 2, pillFg, false);

    // 2. Right Top StandBy Clock & Connection Card (x=392, y=16, w=392, h=120)
    canvas_.fillRoundRect(392, 16, 392, 120, 20, rgb565(15, 18, 26));
    canvas_.drawRoundRect(392, 16, 392, 120, 20, rgb565(40, 48, 66));

    canvas_.setFont(&fonts::Font7);
    canvas_.setTextDatum(ML_DATUM);
    canvas_.setTextColor(rgb565(244, 247, 255));
    canvas_.drawString(timeBuf, 412, 72);

    char dateBuf[24];
    getFormattedDate(st, dateBuf, sizeof(dateBuf));
    char cleanDev[20];
    sanitizeAscii(st.deviceName, cleanDev, sizeof(cleanDev), 14);
    if (!cleanDev[0]) snprintf(cleanDev, sizeof(cleanDev), "ID:%s", st.deviceId);
    char metaLine[44];
    snprintf(metaLine, sizeof(metaLine), "%s  |  %s", dateBuf, cleanDev);
    canvas_.setFont(&fonts::Font2);
    canvas_.setTextColor(rgb565(132, 144, 168));
    canvas_.drawString(metaLine, 414, 117);

    canvas_.setTextDatum(MR_DATUM);
    if (st.netMode == NET_WIFI_OK) {
      if (macLinked) {
        uint16_t wc = rgb565(56, 228, 148);
        canvas_.fillRoundRect(648, 30, 120, 28, 14, rgb565(20, 38, 32));
        canvas_.fillCircle(664, 44, 5, wc);
        canvas_.setTextColor(wc);
        canvas_.drawString("Mac Synced", 758, 44);
      } else if (authWarn) {
        uint16_t wc = rgb565(255, 188, 72);
        canvas_.fillRoundRect(648, 30, 120, 28, 14, rgb565(54, 34, 16));
        canvas_.fillCircle(664, 44, 5, wc);
        canvas_.setTextColor(wc);
        canvas_.drawString("Need PIN!", 758, 44);
      } else {
        uint16_t wc = rgb565(104, 162, 248);
        canvas_.fillRoundRect(648, 30, 120, 28, 14, rgb565(20, 30, 46));
        canvas_.fillCircle(664, 44, 5, wc);
        canvas_.setTextColor(wc);
        canvas_.drawString("WiFi Ready", 758, 44);
      }
    } else if (st.netMode == NET_PORTAL_AP) {
      canvas_.fillRoundRect(648, 30, 120, 28, 14, rgb565(22, 36, 62));
      canvas_.fillCircle(664, 44, 5, rgb565(96, 178, 255));
      canvas_.setTextColor(rgb565(132, 202, 255));
      canvas_.drawString("AP Portal", 758, 44);
    } else {
      canvas_.fillRoundRect(648, 30, 120, 28, 14, rgb565(42, 36, 18));
      canvas_.setTextColor(rgb565(252, 198, 72));
      canvas_.drawString("Connecting", 758, 44);
    }

    char cleanMac[24];
    sanitizeAscii(st.macName, cleanMac, sizeof(cleanMac), 16);
    char subRight[36];
    char subBottom[36];
    uint16_t subRightCol = rgb565(212, 222, 240);

    if (macLinked) {
      if (st.activeApp[0]) {
        snprintf(subRight, sizeof(subRight), "%.16s", st.activeApp);
      } else if (cleanMac[0]) {
        snprintf(subRight, sizeof(subRight), "%s", cleanMac);
      } else {
        snprintf(subRight, sizeof(subRight), "Standby");
      }
      if (cleanMac[0]) {
        snprintf(subBottom, sizeof(subBottom), "Mac: %s", cleanMac);
      } else {
        snprintf(subBottom, sizeof(subBottom), "%s", st.ipStr);
      }
    } else if (st.pairRequired) {
      snprintf(subRight, sizeof(subRight), "PIN: %s", st.pairCode);
      subRightCol = authWarn ? rgb565(255, 118, 96) : rgb565(255, 214, 92);
      if (st.netMode == NET_WIFI_OK && st.ipStr[0]) {
        snprintf(subBottom, sizeof(subBottom), "%s", st.ipStr);
      } else if (isDemo) {
        snprintf(subBottom, sizeof(subBottom), "Touch Demo");
      } else {
        snprintf(subBottom, sizeof(subBottom), "192.168.4.1");
      }
    } else if (showIpBanner && st.ipStr[0]) {
      snprintf(subRight, sizeof(subRight), "%s", st.ipStr);
      subRightCol = rgb565(96, 198, 255);
      snprintf(subBottom, sizeof(subBottom), "%.18s.local", st.mdnsHost);
    } else {
      snprintf(subRight, sizeof(subRight), "%s", st.netMode == NET_WIFI_OK ? st.ipStr : "192.168.4.1");
      snprintf(subBottom, sizeof(subBottom), "%s", st.netMode == NET_WIFI_OK ? "Open Mode" : "Tap [WiFi] to setup");
    }

    canvas_.setFont(&fonts::Font2);
    canvas_.setTextColor(subRightCol);
    canvas_.drawString(subRight, 766, 82);
    canvas_.setTextColor(macLinked ? rgb565(126, 205, 178) : rgb565(116, 128, 152));
    canvas_.drawString(subBottom, 766, 112);
    canvas_.setFont(&fonts::Font0);
    canvas_.setTextDatum(MC_DATUM);

    // 3. Right Middle: 3 Traffic-Light Task Cards (x=392, y=148, w=392, h=110)
    struct TCard { uint16_t count; LabelId lbl; MoodId m; uint8_t r, g, b; int x; };
    TCard cards[3] = {
      { red,    LBL_CARD_RED,    MOOD_ATTENTION, 255,  84,  92, 392 },
      { yellow, LBL_CARD_YELLOW, MOOD_WORKING,   252, 194,  62, 526 },
      { green,  LBL_CARD_GREEN,  MOOD_DONE,       56, 226, 146, 660 },
    };
    for (int i = 0; i < 3; i++) {
      const TCard& c = cards[i];
      bool active = (c.count > 0) || (isDemo && mood == c.m);
      uint16_t bg = active ? rgb565(c.r / 7, c.g / 7, c.b / 7) : rgb565(15, 18, 26);
      uint16_t bd = active ? rgb565(c.r, c.g, c.b) : rgb565(38, 44, 60);
      canvas_.fillRoundRect(c.x, 148, 124, 110, 18, bg);
      canvas_.drawRoundRect(c.x, 148, 124, 110, 18, bd);
      if (active) canvas_.drawRoundRect(c.x + 1, 149, 122, 108, 17, bd);

      canvas_.fillCircle(c.x + 22, 172, 6, rgb565(c.r, c.g, c.b));
      blitLabelOnSprite(canvas_, c.lbl, c.x + 34, 163, active ? TFT_WHITE : rgb565(155, 165, 186), false);

      char num[8];
      snprintf(num, sizeof(num), "%u", (unsigned)min<uint16_t>(c.count, 99));
      canvas_.setFont(&fonts::Font6);
      canvas_.setTextDatum(MC_DATUM);
      canvas_.setTextColor(active ? TFT_WHITE : rgb565(104, 114, 136));
      canvas_.drawString(num, c.x + 62, 222);
      canvas_.setFont(&fonts::Font0);
    }

    // 4. Right Lower: 2x3 Tactile Skin Picker Grid (x=392, y=270, w=392, h=108)
    for (int i = 0; i < SKIN_COUNT; i++) {
      int col = i % 3;
      int row = i / 3;
      int sx = 392 + col * 134;
      int sy = 270 + row * 58;
      bool sel = (st.skin == (SkinId)i);
      const SkinMeta& sm = kSkins[i];
      uint16_t bg = sel ? rgb565(sm.r / 5 + 16, sm.g / 5 + 16, sm.b / 5 + 18) : rgb565(16, 20, 30);
      uint16_t bd = sel ? rgb565(sm.r, sm.g, sm.b) : rgb565(38, 44, 62);
      canvas_.fillRoundRect(sx, sy, 124, 50, 14, bg);
      canvas_.drawRoundRect(sx, sy, 124, 50, 14, bd);
      if (sel) canvas_.drawRoundRect(sx + 1, sy + 1, 122, 48, 13, bd);

      canvas_.fillCircle(sx + 18, sy + 25, 5, rgb565(sm.r, sm.g, sm.b));
      const DecodedLabel& lb = gAssets.getLabel((LabelId)(LBL_SBTN_0 + i));
      blitLabelOnSprite(canvas_, (LabelId)(LBL_SBTN_0 + i), sx + 30,
                        sy + (50 - (lb.valid() ? lb.h : 18)) / 2,
                        sel ? TFT_WHITE : rgb565(184, 194, 212), false);
    }

    // 5. Right Bottom: 4 Utility Touch Buttons (x=392, y=390, w=392, h=74)
    struct UtilBtn { LabelId lbl; const char* icon; uint8_t r, g, b; };
    UtilBtn btns[4] = {
      { LBL_BTN_BRI_DN, "-",    148, 162, 190 },
      { LBL_BTN_BRI_UP, "+",    252, 208,  84 },
      { LBL_BTN_ROTATE, "180",  142, 178, 255 },
      { LBL_BTN_WIFI,   "WiFi",  64, 224, 152 },
    };
    for (int i = 0; i < 4; i++) {
      int ux = 392 + i * 100;
      int uw = 92;
      canvas_.fillRoundRect(ux, 390, uw, 74, 16, rgb565(18, 22, 32));
      canvas_.drawRoundRect(ux, 390, uw, 74, 16, rgb565(44, 52, 72));
      canvas_.setFont(&fonts::Font2);
      canvas_.setTextDatum(MC_DATUM);
      canvas_.setTextColor(rgb565(btns[i].r, btns[i].g, btns[i].b));
      canvas_.drawString(btns[i].icon, ux + uw / 2, 412);
      canvas_.setFont(&fonts::Font0);
      const DecodedLabel& lb = gAssets.getLabel(btns[i].lbl);
      blitLabelOnSprite(canvas_, btns[i].lbl, ux + uw / 2,
                        432 + (24 - (lb.valid() ? lb.h : 18)) / 2,
                        rgb565(225, 232, 246), true);
    }
  }

  void drawPortalScreenFull(const IslandState& st) {
    canvas_.fillScreen(TFT_BLACK);
    canvas_.drawRoundRect(16, 16, 768, 448, 24, rgb565(64, 146, 255));
    canvas_.drawRoundRect(17, 17, 766, 446, 23, rgb565(44, 102, 190));

    // Left: Huge ultra-scannable 320x320 white QR code card for this board's unique AP SSID
    const char* ssid = st.apSsid[0] ? st.apSsid : AP_SSID;
    char qrPayload[80];
    snprintf(qrPayload, sizeof(qrPayload), "WIFI:T:nopass;S:%s;;", ssid);
    const int qrCard = 320;
    const int qx = 56, qy = 80;
    canvas_.fillRoundRect(qx, qy, qrCard, qrCard, 20, TFT_WHITE);
    canvas_.qrcode(qrPayload, qx + 20, qy + 20, qrCard - 40, 3, true);

    // Right: Crisp Chinese title & connection instructions
    blitLabelOnSprite(canvas_, LBL_PORTAL_TITLE, 424, 62,  TFT_WHITE, false);
    blitLabelOnSprite(canvas_, LBL_PORTAL_HINT,  424, 106, rgb565(132, 202, 255), false);

    // Hotspot + Device Name + Pairing PIN info card
    canvas_.fillRoundRect(424, 152, 326, 176, 18, rgb565(18, 22, 34));
    canvas_.drawRoundRect(424, 152, 326, 176, 18, rgb565(48, 58, 82));
    canvas_.setTextDatum(ML_DATUM);

    char line1[40], line2[40], line3[40];
    char cleanName[24];
    sanitizeAscii(st.deviceName, cleanName, sizeof(cleanName), 18);
    snprintf(line1, sizeof(line1), "WiFi: %s", ssid);
    snprintf(line2, sizeof(line2), "Name: %s", cleanName[0] ? cleanName : st.deviceId);
    snprintf(line3, sizeof(line3), "PIN: %s", st.pairCode);

    canvas_.setFont(&fonts::Font4);
    canvas_.setTextColor(TFT_WHITE);
    canvas_.drawString(line1, 446, 184);

    canvas_.setFont(&fonts::Font2);
    canvas_.setTextColor(rgb565(112, 198, 255));
    canvas_.drawString("http://192.168.4.1", 446, 222);
    canvas_.setTextColor(rgb565(168, 178, 202));
    canvas_.drawString(line2, 446, 250);

    // Prominent warm-gold 4-digit Mac Pairing Code badge
    canvas_.fillRoundRect(444, 272, 286, 42, 12, rgb565(44, 34, 14));
    canvas_.drawRoundRect(444, 272, 286, 42, 12, rgb565(245, 194, 72));
    canvas_.setFont(&fonts::Font4);
    canvas_.setTextDatum(MC_DATUM);
    canvas_.setTextColor(rgb565(255, 222, 102));
    canvas_.drawString(line3, 444 + 143, 294);
    canvas_.setFont(&fonts::Font0);

    // Tactile "返回舞台" button
    canvas_.fillRoundRect(424, 348, 326, 72, 18, rgb565(32, 82, 168));
    canvas_.drawRoundRect(424, 348, 326, 72, 18, rgb565(96, 174, 255));
    const DecodedLabel& backLbl = gAssets.getLabel(LBL_BTN_BACK);
    blitLabelOnSprite(canvas_, LBL_BTN_BACK, 424 + 163,
                      348 + (72 - (backLbl.valid() ? backLbl.h : 18)) / 2,
                      TFT_WHITE, true);
  }

  void getFormattedTime(const IslandState& st, char* buf, size_t len) {
    struct tm tmNow;
    if (getLocalTime(&tmNow, 0) && tmNow.tm_year > (2020 - 1900)) {
      snprintf(buf, len, "%02d:%02d", tmNow.tm_hour, tmNow.tm_min);
      return;
    }
    if (st.hasMacTime) {
      time_t est = (time_t)(st.macTimeOffsetSec + (int64_t)(millis() / 1000UL) + 8 * 3600);
      struct tm* g = gmtime(&est);
      if (g) {
        snprintf(buf, len, "%02d:%02d", g->tm_hour, g->tm_min);
        return;
      }
    }
    snprintf(buf, len, "--:--");
  }

  void getFormattedDate(const IslandState& st, char* buf, size_t len) {
    struct tm tmNow;
    if (getLocalTime(&tmNow, 0) && tmNow.tm_year > (2020 - 1900)) {
      snprintf(buf, len, "%02d/%02d", tmNow.tm_mon + 1, tmNow.tm_mday);
      return;
    }
    if (st.hasMacTime) {
      time_t est = (time_t)(st.macTimeOffsetSec + (int64_t)(millis() / 1000UL) + 8 * 3600);
      struct tm* g = gmtime(&est);
      if (g) {
        snprintf(buf, len, "%02d/%02d", g->tm_mon + 1, g->tm_mday);
        return;
      }
    }
    snprintf(buf, len, "AI ISLAND");
  }
};

extern IslandRenderer gRenderer;
