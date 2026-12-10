#pragma once
#include <Arduino.h>
#include <LovyanGFX.hpp>
#include <math.h>
#include <time.h>
#include "config.h"
#include "state.h"
#include "assets.h"

// Subclass ST7789 to keep the display's crisp factory-calibrated VCOM/Gamma
// (matching ESP-IDF esp_lcd_new_panel_st7789 in Xiaozhi instead of JLX240 washout gamma)
struct Panel_ST7789_Native : public lgfx::Panel_ST7789 {
protected:
  const uint8_t* getInitCommands(uint8_t listno) const override {
    static constexpr uint8_t list0[] = {
      CMD_SLPOUT, 0 + CMD_INIT_DELAY, 120,
      CMD_NORON,  0,
      CMD_IDMOFF, 0,
      CMD_DISPON, 0,
      0xFF, 0xFF,
    };
    return (listno == 0) ? list0 : nullptr;
  }
};

// ============================================================================
// LovyanGFX Display Driver for GOOUUU ESP32-S3-CAM V1.5 + bread-compact-wifi-s3cam
// ST7789 240x320 IPS over SPI3_HOST @ 40MHz DMA
// ============================================================================
class LGFX_S3Cam : public lgfx::LGFX_Device {
  Panel_ST7789_Native panel_;
  lgfx::Bus_SPI       bus_;
  lgfx::Light_PWM     light_;

public:
  LGFX_S3Cam() {
    {
      auto cfg = bus_.config();
      cfg.spi_host    = SPI3_HOST;
      cfg.spi_mode    = 0;
      cfg.freq_write  = 40000000;
      cfg.freq_read   = 16000000;
      cfg.spi_3wire   = false;
      cfg.use_lock    = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk    = LCD_PIN_CLK;
      cfg.pin_mosi    = LCD_PIN_MOSI;
      cfg.pin_miso    = -1;
      cfg.pin_dc      = LCD_PIN_DC;
      bus_.config(cfg);
      panel_.setBus(&bus_);
    }
    {
      auto cfg = panel_.config();
      cfg.pin_cs           = LCD_PIN_CS;
      cfg.pin_rst          = LCD_PIN_RST;
      cfg.pin_busy         = -1;
      cfg.panel_width      = SCREEN_W;
      cfg.panel_height     = SCREEN_H;
      cfg.memory_width     = SCREEN_W;
      cfg.memory_height    = SCREEN_H;
      cfg.offset_x         = 0;
      cfg.offset_y         = 0;
      cfg.offset_rotation  = 0;
      cfg.dummy_read_pixel = 16;
      cfg.dummy_read_bits  = 1;
      cfg.readable         = false;
      cfg.invert           = true;   // IPS panel (DISPLAY_INVERT_COLOR = true)
      cfg.rgb_order        = false;  // Panel hardware BGR order (fixes warm orange vs blue swap!)
      cfg.dlen_16bit       = false;
      cfg.bus_shared       = false;
      panel_.config(cfg);
    }
    {
      auto cfg = light_.config();
      cfg.pin_bl      = LCD_PIN_BLK;
      cfg.invert      = false;
      cfg.freq        = 44100;
      cfg.pwm_channel = 7;
      light_.config(cfg);
      panel_.setLight(&light_);
    }
    setPanel(&panel_);
  }
};

struct Particle {
  bool active = false;
  uint8_t kind = 0; // 0=spark, 1=zZz, 2=confetti, 3=heart, 4=star, 5=bubble, 6=note
  float x = 0, y = 0;
  float vx = 0, vy = 0;
  float life = 0, maxLife = 1.0f;
  uint8_t r = 255, g = 255, b = 255;
  uint8_t sz = 2;
};

struct BgStar {
  uint8_t x, y;
  uint8_t phase;
  uint8_t size;
};

// Static twinkling starfield coordinates for calm idle night-sky atmosphere
static const BgStar kBgStars[16] = {
  { 26,  66,  10, 1 }, { 58,  84,  45, 2 }, { 92,  64,  88, 1 }, { 148,  68, 130, 1 },
  {190,  76, 175, 2 }, {216,  98, 210, 1 }, { 34, 118, 240, 1 }, { 206, 132,  30, 1 },
  { 22, 162,  95, 2 }, {218, 174, 155, 1 }, { 42, 198, 200, 1 }, { 198, 206,  60, 2 },
  { 76,  72, 120, 1 }, {168,  88,  15, 1 }, { 30, 140, 180, 1 }, { 212, 152, 230, 1 },
};

// ============================================================================
// Purpose-Built 240x320 Portrait Desk Diorama Renderer (30fps PSRAM Double-Buffer)
// Designed specifically for a vertical rectangular 3D-printed desk display!
// ============================================================================
class IslandRenderer {
public:
  bool begin() {
    tft_.init();
    tft_.setRotation(0);
    tft_.setBrightness(245);
    tft_.fillScreen(TFT_BLACK);

    canvas_.setColorDepth(16);
    canvas_.setPsram(true);
    if (!canvas_.createSprite(SCREEN_W, SCREEN_H)) {
      Serial.println("[Renderer] Failed to allocate 240x320 PSRAM canvas!");
      return false;
    }
    canvas_.setTextDatum(MC_DATUM);

    // Precompute smooth 128x128 Gaussian-like radial glow LUT in PSRAM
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
            f = f * f;
            glowLut_[y * 128 + x] = (uint8_t)(f * 255.0f);
          }
        }
      }
    }
    Serial.println("[Renderer] 240x320 Portrait Desk Stage ready.");
    return true;
  }

  void applyHardwarePrefs(uint8_t brightness, bool rot180) {
    if (brightness != curBrightness_) {
      curBrightness_ = brightness;
      tft_.setBrightness(brightness);
    }
    if (rot180 != curRot180_) {
      curRot180_ = rot180;
      tft_.setRotation(rot180 ? 2 : 0);
    }
  }

  void renderFrame(const IslandState& st, uint32_t nowMs) {
    applyHardwarePrefs(st.brightness, st.rotate180);

    // Trigger juicy star-burst jump on Mac poke or BOOT skin switch
    if (st.pokeNonce != lastPokeNonce_) {
      lastPokeNonce_ = st.pokeNonce;
      pokeStartMs_ = nowMs;
      zhiPokeSlot_ = (zhiPokeSlot_ % 7) + 1;
      spawnPokeBurst(SCREEN_W * 0.5f, 166.0f);
    }

    // Show clean high-contrast QR Setup screen when waiting for WiFi
    if (st.netMode == NET_PORTAL_AP && !st.hidePortalOverlay) {
      renderPortalScreen(st, nowMs);
      canvas_.pushSprite(&tft_, 0, 0);
      return;
    }

    float dt = (lastFrameMs_ == 0) ? 0.033f : min(0.1f, (nowMs - lastFrameMs_) / 1000.0f);
    lastFrameMs_ = nowMs;
    float t = nowMs / 1000.0f;

    bool macLinked = (st.linkSource != LINK_NONE) && ((nowMs - st.lastSyncMs) < MAC_LINK_TIMEOUT_MS);
    bool isLocalDemo = !macLinked && st.localPreviewActive;
    MoodId effectiveMood = macLinked ? st.mood : (isLocalDemo ? st.localPreviewMood : MOOD_IDLE);

    if (effectiveMood != lastEffectiveMood_) {
      if (effectiveMood == MOOD_ATTENTION || effectiveMood == MOOD_DONE) {
        moodCameoStartMs_ = nowMs;
      }
      if (effectiveMood == MOOD_DONE) {
        doneEnteredStartMs_ = nowMs;
      }
      lastEffectiveMood_ = effectiveMood;
    }

    // Counts shown on HUD (demo counts during double-click preview so effects shine!)
    uint16_t showRed    = macLinked ? st.redCount    : (isLocalDemo && effectiveMood == MOOD_ATTENTION ? 1 : 0);
    uint16_t showYellow = macLinked ? st.yellowCount : (isLocalDemo && effectiveMood == MOOD_WORKING   ? 2 : 0);
    uint16_t showGreen  = macLinked ? st.greenCount  : (isLocalDemo && effectiveMood == MOOD_DONE      ? 2 : 0);

    const SkinMeta& skinMeta = kSkins[st.skin];
    const SkinSprites& sprites = gAssets.getSkin(st.skin);

    // Smooth RGB color transition when mood or skin switches
    float targetR, targetG, targetB;
    getMoodAuraColor(effectiveMood, skinMeta, targetR, targetG, targetB);
    float blendRate = min(1.0f, dt * 4.5f);
    curAuraR_ += (targetR - curAuraR_) * blendRate;
    curAuraG_ += (targetG - curAuraG_) * blendRate;
    curAuraB_ += (targetB - curAuraB_) * blendRate;

    // 1. Deep OLED Jet Black Canvas
    canvas_.fillScreen(0x0000);

    // 2. Full-Height Radial Ambient Mood Glow (centered on hero stage)
    float breathSpeed = (effectiveMood == MOOD_ATTENTION) ? 5.8f
                      : (effectiveMood == MOOD_WORKING)   ? 3.1f
                      : (effectiveMood == MOOD_DONE)      ? 2.8f : 1.4f;
    float breath = 0.5f + 0.5f * sinf(t * breathSpeed);
    float glowPower = (effectiveMood == MOOD_IDLE)      ? (0.16f + 0.07f * breath)
                    : (effectiveMood == MOOD_WORKING)   ? (0.28f + 0.12f * breath)
                    : (effectiveMood == MOOD_DONE)      ? (0.32f + 0.12f * breath)
                    :                                     (0.36f + 0.22f * breath);
    drawAmbientGlow(120, 166, (uint8_t)curAuraR_, (uint8_t)curAuraG_, (uint8_t)curAuraB_, glowPower);

    // 3. Mood-Specific Full-Screen Backdrop Atmosphere
    if (effectiveMood == MOOD_IDLE) {
      drawIdleStarfield(t, skinMeta);
    } else if (effectiveMood == MOOD_WORKING) {
      drawWorkingAtmosphere(t, skinMeta);
    } else if (effectiveMood == MOOD_DONE) {
      drawDoneSpotlights(t);
    } else if (effectiveMood == MOOD_ATTENTION) {
      drawAttentionSonar(t);
    }

    // 4. Grounded Perspective Spotlight Stage Floor (y = 244)
    drawStageFloor(effectiveMood, skinMeta, t, breath);

    // 5. Mascot Choreography — ZhiIsle Specialty White Coffee Cup + 7-Action Cameo for SilverCoffee!
    float pokeAge = (pokeStartMs_ > 0 && nowMs >= pokeStartMs_) ? ((nowMs - pokeStartMs_) / 1000.0f) : 99.0f;
    float moodCameoAge = (moodCameoStartMs_ > 0 && nowMs >= moodCameoStartMs_) ? ((nowMs - moodCameoStartMs_) / 1000.0f) : 99.0f;
    float doneAge = (doneEnteredStartMs_ > 0 && nowMs >= doneEnteredStartMs_) ? ((nowMs - doneEnteredStartMs_) / 1000.0f) : 99.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
    bool flipX = false;

    if (st.skin == SKIN_SILVER_COFFEE) {
      drawZhiIsleSilverCoffeeStage(sprites, effectiveMood, t, pokeAge, moodCameoAge, doneAge);
    } else {
      const DecodedSprite* curSprite = &sprites.idle;
      if (pokeAge < 0.72f && sprites.done.valid()) {
        curSprite = &sprites.done;
        float p = pokeAge / 0.72f;
        if (p < 0.15f) {
          float c = sinf((p / 0.15f) * 3.14159f);
          scaleY = 1.0f - 0.11f * c;
          scaleX = 1.0f + 0.09f * c;
        } else if (p < 0.80f) {
          float jp = (p - 0.15f) / 0.65f;
          float arc = sinf(jp * 3.14159f);
          offsetY = -arc * 28.0f;
          scaleY = 1.0f + 0.09f * arc;
          scaleX = 1.0f - 0.06f * arc;
        } else {
          float lp = (p - 0.80f) / 0.20f;
          float sq = sinf(lp * 3.14159f);
          scaleY = 1.0f - 0.10f * sq;
          scaleX = 1.0f + 0.08f * sq;
        }
      } else if (effectiveMood == MOOD_IDLE) {
        curSprite = &sprites.idle;
        float b = sinf(t * 2.0f);
        scaleY = 1.0f + 0.034f * b;
        scaleX = 1.0f - 0.026f * b;
        offsetY = -max(0.0f, b) * 2.5f;
      } else if (effectiveMood == MOOD_WORKING) {
        if (skinMeta.isDuoduo) {
          float cycle = fmodf(t, 11.0f);
          if (cycle < 4.4f) {
            curSprite = &sprites.run[0];
            float patrol = sinf(cycle * 1.45f);
            float vel = cosf(cycle * 1.45f);
            offsetX = patrol * 30.0f;
            flipX = (vel < 0);
            float step = fabsf(sinf(cycle * 8.5f));
            offsetY = -step * 9.0f;
            scaleY = 0.95f + step * 0.09f;
            scaleX = 1.04f - step * 0.07f;
          } else if (cycle < 6.2f) {
            curSprite = &sprites.run[1];
            float jp = fmodf(cycle - 4.4f, 0.9f) / 0.9f;
            float arc = sinf(jp * 3.14159f);
            offsetY = -arc * 22.0f;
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
          float vel = cosf(t * 1.15f);
          offsetX = patrol * 28.0f;
          flipX = (vel < 0);
          float step = fabsf(sinf(t * 8.5f * 1.57f));
          offsetY = -step * 8.5f;
          scaleY = 0.95f + step * 0.09f;
          scaleX = 1.04f - step * 0.07f;
        }
      } else if (effectiveMood == MOOD_DONE) {
        int frame = ((int)(t * 6.5f)) % 4;
        curSprite = sprites.dance[frame].valid() ? &sprites.dance[frame] : &sprites.done;
        float beat = fabsf(sinf(t * 6.5f));
        offsetY = -beat * 15.0f;
        offsetX = sinf(t * 3.25f) * 11.0f;
        scaleY = 0.92f + beat * 0.15f;
        scaleX = 1.07f - beat * 0.11f;
      } else { // MOOD_ATTENTION
        curSprite = sprites.attention.valid() ? &sprites.attention : &sprites.idle;
        float phase = fmodf(t, 1.35f);
        if (phase < 0.28f) {
          float arc = sinf((phase / 0.28f) * 3.14159f);
          offsetY = -arc * 18.0f;
          scaleY = 0.93f + arc * 0.15f;
          scaleX = 1.06f - arc * 0.10f;
        } else if (phase < 0.36f) {
          float sq = sinf(((phase - 0.28f) / 0.08f) * 3.14159f);
          scaleY = 1.0f - 0.11f * sq;
          scaleX = 1.0f + 0.09f * sq;
        } else if (phase < 0.60f) {
          float arc = sinf(((phase - 0.36f) / 0.24f) * 3.14159f);
          offsetY = -arc * 12.0f;
          scaleY = 0.95f + arc * 0.12f;
          scaleX = 1.04f - arc * 0.08f;
        } else if (phase < 0.85f) {
          offsetX = sinf((phase - 0.60f) * 38.0f) * 3.5f;
        }
      }

      // 6. Dynamic Ground Contact Shadow beneath Mascot
      float jumpH = max(0.0f, -offsetY);
      int shRx = max(24, (int)(48 * scaleX - jumpH * 0.65f));
      int shRy = max(4,  (int)(8 - jumpH * 0.14f));
      canvas_.fillEllipse((int)(120 + offsetX), 245, shRx, shRy, rgb565(12, 14, 22));

      // 7. Blit Hero 168x168 Mascot with Real Foot-Anchored Squash & Stretch!
      if (curSprite && curSprite->valid()) {
        blitSpriteA8Scaled(*curSprite, 120.0f + offsetX, 247.0f + offsetY, scaleX, scaleY, flipX, 255);
      }
    }

    // 8. Working Horizon Comet Energy Bar
    if (effectiveMood == MOOD_WORKING) {
      drawWorkingEnergyWave(t, skinMeta);
    }

    // 9. Attention Floating Coral "!" Alert Orb (non-ZhiIsle skins; ZhiIsle shows radar dot on cup lid)
    if (effectiveMood == MOOD_ATTENTION && st.skin != SKIN_SILVER_COFFEE) {
      int bx = 194;
      int by = (int)(84 + sinf(t * 7.5f) * 4.5f);
      canvas_.fillCircle(bx, by, 14, rgb565(255, 68, 78));
      canvas_.drawCircle(bx, by, 15, rgb565(255, 175, 180));
      canvas_.setFont(&fonts::Font2);
      canvas_.setTextColor(TFT_WHITE);
      canvas_.drawString("!", bx + 1, by + 1);
      canvas_.setFont(&fonts::Font0);
    }

    // 10. Rich Skin-Themed Particle System (trails follow mascot X during working!)
    updateAndDrawParticles(effectiveMood, skinMeta, 120.0f + offsetX, dt, t);

    // 11. Subtle Perimeter Ambilight Glow Frame (looks awesome inside 3D-printed case!)
    drawPerimeterAmbilight(effectiveMood, skinMeta, t, breath);

    // 12. Borderless Apple StandBy-Style Top HUD (Mood + Big Clock + Adaptive Dots)
    drawTopStandbyHud(st, effectiveMood, macLinked, isLocalDemo, showRed, showYellow, showGreen, t);

    // 13. Sleek Minimal Floating Glass Dock at Bottom (14px safe bottom margin)
    drawBottomMiniDock(st, effectiveMood, macLinked, isLocalDemo, nowMs);

    // 14. Single 40MHz DMA Frame Push — 0 flicker, 0 tearing!
    canvas_.pushSprite(&tft_, 0, 0);
  }

private:
  LGFX_S3Cam tft_;
  LGFX_Sprite canvas_;
  uint8_t* glowLut_ = nullptr;

  uint8_t curBrightness_ = 245;
  bool curRot180_ = false;
  uint32_t lastFrameMs_ = 0;
  uint32_t lastPokeNonce_ = 0;
  uint32_t pokeStartMs_ = 0;
  uint32_t moodCameoStartMs_ = 0;
  uint32_t doneEnteredStartMs_ = 0;
  MoodId lastEffectiveMood_ = MOOD_IDLE;
  uint8_t zhiPokeSlot_ = 0;

  float curAuraR_ = 150, curAuraG_ = 165, curAuraB_ = 200;
  static constexpr int kMaxParticles = 22;
  Particle particles_[kMaxParticles];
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

  void drawAmbientGlow(int cx, int cy, uint8_t cr, uint8_t cg, uint8_t cb, float intensity) {
    if (!glowLut_) return;
    uint16_t* fb = (uint16_t*)canvas_.getBuffer();
    if (!fb) return;
    const int rad = 126;
    int x0 = max(0, cx - rad);
    int x1 = min(SCREEN_W - 1, cx + rad - 1);
    int y0 = max(0, cy - rad);
    int y1 = min(SCREEN_H - 1, cy + rad - 1);
    int scale = (int)(intensity * 256.0f);

    for (int y = y0; y <= y1; y++) {
      int ly = ((y - (cy - rad)) * 128) / (rad * 2);
      if (ly < 0 || ly >= 128) continue;
      const uint8_t* lutRow = glowLut_ + ly * 128;
      uint16_t* fbRow = fb + y * SCREEN_W;
      for (int x = x0; x <= x1; x++) {
        int lx = ((x - (cx - rad)) * 128) / (rad * 2);
        if (lx < 0 || lx >= 128) continue;
        uint32_t v = (lutRow[lx] * scale) >> 8;
        if (v < 14) continue; // Smooth clean cutoff eliminates dark 1-LSB green quantization ring!
        uint8_t pr = (uint8_t)((cr * v) >> 8);
        uint8_t pg = (uint8_t)((cg * v) >> 8);
        uint8_t pb = (uint8_t)((cb * v) >> 8);
        // Align 6-bit green to 5-bit floor in very dark fade zone so tail never shifts greenish
        if (v < 36) pg &= 0xF8;
        if ((pr | pg | pb) < 8) continue;
        uint16_t col = rgb565(pr, pg, pb);
        fbRow[x] = __builtin_bswap16(col);
      }
    }
  }

  void drawIdleStarfield(float t, const SkinMeta& skin) {
    for (int i = 0; i < 16; i++) {
      float tw = 0.25f + 0.75f * (0.5f + 0.5f * sinf(t * 1.6f + kBgStars[i].phase * 0.045f));
      uint8_t sr = (uint8_t)((140 + skin.r * 0.35f) * tw);
      uint8_t sg = (uint8_t)((155 + skin.g * 0.35f) * tw);
      uint8_t sb = (uint8_t)((215 + skin.b * 0.15f) * tw);
      uint16_t c = rgb565(sr, sg, sb);
      int x = kBgStars[i].x, y = kBgStars[i].y;
      if (kBgStars[i].size >= 2 && tw > 0.65f) {
        canvas_.drawFastHLine(x - 2, y, 5, c);
        canvas_.drawFastVLine(x, y - 2, 5, c);
      } else {
        canvas_.fillCircle(x, y, 1, c);
      }
    }
  }

  void drawWorkingAtmosphere(float t, const SkinMeta& skin) {
    // Subtle vertical rising energy speed streaks on left & right flanks of the 240x320 stage
    for (int i = 0; i < 6; i++) {
      int lx = (i < 3) ? (18 + i * 16) : (184 + (i - 3) * 16);
      float phase = fmodf(t * (0.9f + (i % 3) * 0.25f) + i * 0.31f, 1.0f);
      int ly = 238 - (int)(phase * 175.0f);
      int len = 14 + (i % 3) * 8;
      float fade = sinf(phase * 3.14159f) * 0.45f;
      uint16_t c = rgb565((uint8_t)((70 + skin.r * 0.4f) * fade),
                          (uint8_t)((165 + skin.g * 0.3f) * fade),
                          (uint8_t)(255 * fade));
      canvas_.drawFastVLine(lx, max(58, ly - len), min(len, ly - 58), c);
    }
  }

  void drawDoneSpotlights(float t) {
    // Soft sweeping celebration spotlight beams from top-left and top-right
    int xL = 105 + (int)(sinf(t * 2.1f) * 44.0f);
    int xR = 135 - (int)(sinf(t * 1.8f + 0.8f) * 44.0f);
    uint16_t beamL = rgb565(18, 62, 46);
    uint16_t beamR = rgb565(56, 48, 18);
    // Thin glowing rays rather than heavy solid triangles so ambient glow stays soft
    for (int k = -10; k <= 10; k += 5) {
      canvas_.drawLine(24, 56, xL + k, 246, beamL);
      canvas_.drawLine(216, 56, xR + k, 246, beamR);
    }
  }

  void drawAttentionSonar(float t) {
    for (int k = 0; k < 2; k++) {
      float p = fmodf(t * 1.15f + k * 0.5f, 1.0f);
      int rad = (int)(44 + p * 74);
      float a = (1.0f - p) * 0.65f;
      uint16_t rc = rgb565((uint8_t)(255 * a), (uint8_t)(66 * a), (uint8_t)(78 * a));
      canvas_.drawCircle(120, 166, rad, rc);
      if (rad > 2) canvas_.drawCircle(120, 166, rad - 1, rc);
    }
  }

  void drawStageFloor(MoodId mood, const SkinMeta& skin, float t, float breath) {
    const int fy = 246;
    // Deep, understated translucent dark stage disk (keeps high contrast on TFT glass!)
    uint8_t fr = (uint8_t)(curAuraR_ * (0.09f + 0.03f * breath));
    uint8_t fg = (uint8_t)(curAuraG_ * (0.09f + 0.03f * breath));
    uint8_t fb = (uint8_t)(curAuraB_ * (0.09f + 0.03f * breath));
    canvas_.fillEllipse(120, fy, 88, 13, rgb565(fr, fg & 0xF8, fb));
    // Crisp thin luminous stage ring
    uint8_t rr = (uint8_t)(curAuraR_ * (0.38f + 0.16f * breath));
    uint8_t rg = (uint8_t)(curAuraG_ * (0.38f + 0.16f * breath));
    uint8_t rb = (uint8_t)(curAuraB_ * (0.38f + 0.16f * breath));
    canvas_.drawEllipse(120, fy, 88, 13, rgb565(rr, rg, rb));
    if (mood == MOOD_DONE) {
      int pulseRx = 62 + (int)(sinf(t * 6.5f) * 8.0f);
      canvas_.drawEllipse(120, fy, pulseRx, 8, rgb565(64, 225, 145));
    }
  }

  // Foot-anchored fixed-point scaled 8-bit anti-aliased sprite blitter (zero float math per pixel!)
  void blitSpriteA8Scaled(const DecodedSprite& sp, float footCenterX, float footY,
                          float scaleX, float scaleY, bool flipX, uint8_t globalAlpha = 255) {
    uint16_t* fb = (uint16_t*)canvas_.getBuffer();
    if (!fb || !sp.valid() || globalAlpha < 6) return;

    int dstW = max(1, (int)roundf(sp.w * scaleX));
    int dstH = max(1, (int)roundf(sp.h * scaleY));
    int dx0 = (int)roundf(footCenterX - dstW * 0.5f);
    int dy0 = (int)roundf(footY - dstH);

    int xStart = max(0, dx0);
    int yStart = max(0, dy0);
    int xEnd   = min(SCREEN_W, dx0 + dstW);
    int yEnd   = min(SCREEN_H, dy0 + dstH);
    if (xStart >= xEnd || yStart >= yEnd) return;

    int32_t stepX = ((int32_t)sp.w << 16) / dstW;
    int32_t stepY = ((int32_t)sp.h << 16) / dstH;

    int32_t srcYfp = (yStart - dy0) * stepY;
    for (int y = yStart; y < yEnd; y++) {
      int sy = srcYfp >> 16;
      srcYfp += stepY;
      if (sy < 0 || sy >= sp.h) continue;

      uint16_t* dstRow = fb + y * SCREEN_W;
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
        if (globalAlpha < 252) {
          a = (uint8_t)(((uint16_t)a * globalAlpha) >> 8);
          if (a < 6) continue;
        }
        uint16_t fg = (uint16_t)p[0] | ((uint16_t)p[1] << 8);
        if (a >= 250) {
          dstRow[x] = __builtin_bswap16(fg);
        } else {
          uint16_t bg = __builtin_bswap16(dstRow[x]);
          dstRow[x] = __builtin_bswap16(blend565(bg, fg, a));
        }
      }
    }
  }

  // ============================================================================
  // ZhiIsle (智屿) 240x320 Portrait Stage: White Specialty Coffee Cup + 7-Action Cameo
  // ============================================================================
  static inline float zhiSmooth(float x) {
    float c = constrain(x, 0.0f, 1.0f);
    return c * c * (3.0f - 2.0f * c);
  }

  static inline float zhiSpringScale(float p) {
    float c = constrain(p, 0.0f, 1.0f);
    if (c >= 1.0f) return 1.0f;
    return 0.74f + 0.26f * (1.0f - expf(-6.8f * c) * cosf(c * 8.4f));
  }

  void drawZhiMiniStar(int cx, int cy, int r, uint16_t col) {
    if (r < 2) return;
    canvas_.drawFastHLine(cx - r, cy, r * 2 + 1, col);
    canvas_.drawFastVLine(cx, cy - r, r * 2 + 1, col);
    int d = max(1, r / 3);
    canvas_.fillRect(cx - d, cy - d, d * 2 + 1, d * 2 + 1, col);
    canvas_.drawPixel(cx, cy, TFT_WHITE);
  }

  void drawZhiSteamCurl(float sx, float y0, float curlH, float phase, uint8_t cr, uint8_t cg, uint8_t cb, float alpha) {
    if (alpha < 0.04f) return;
    uint16_t col = rgb565((uint8_t)(cr * alpha), (uint8_t)(cg * alpha), (uint8_t)(cb * alpha));
    const int steps = 12;
    int prevX = (int)roundf(sx);
    int prevY = (int)roundf(y0);
    for (int i = 1; i <= steps; i++) {
      float f = (float)i / steps;
      float sway = sinf(phase + f * 4.4f) * (5.2f * sinf(f * 3.14159f));
      int nx = (int)roundf(sx + sway);
      int ny = (int)roundf(y0 - f * curlH);
      canvas_.drawLine(prevX, prevY, nx, ny, col);
      canvas_.drawLine(prevX + 1, prevY, nx + 1, ny, col);
      prevX = nx;
      prevY = ny;
    }
  }

  void drawZhiArtisanCoffeeCup(MoodId mood, float t, float doneAge, float cupScale, float cupAlpha) {
    if (cupAlpha < 0.04f) return;
    uint16_t* fb = (uint16_t*)canvas_.getBuffer();
    if (!fb) return;

    const float u = 4.6f * cupScale;
    float rattleX = 0.0f;
    float bobY = 0.0f;
    if (mood == MOOD_WORKING) {
      bobY = sinf(t * 2.1f) * 2.2f;
    } else if (mood == MOOD_ATTENTION) {
      float pos = fmodf(t, 2.4f);
      if (pos < 0.36f) {
        float env = sinf((pos / 0.36f) * 3.14159f);
        rattleX = sinf(pos * 42.0f) * env * 3.8f;
      }
    } else if (mood == MOOD_DONE) {
      bobY = sinf(t * 2.3f) * 2.6f;
    }

    float cx = 120.0f + rattleX;
    float baseY = 232.0f + bobY + (1.0f - cupScale) * 14.0f;
    float topW = 16.5f * u;
    float botW = 11.6f * u;
    float bodyH = 15.6f * u;
    float rimY = baseY - bodyH;
    float lidTopY = rimY - 2.6f * u;

    // Ground contact shadow + minimalist hairline
    canvas_.fillEllipse((int)cx, 245, (int)(botW * 0.68f), 7, rgb565(12, 14, 22));
    uint8_t gl = (uint8_t)((mood == MOOD_IDLE ? 48 : 88) * cupAlpha);
    canvas_.drawFastHLine((int)(cx - botW * 0.72f), (int)(baseY + 5), (int)(botW * 1.44f), rgb565(gl, gl, gl));

    float idleDim = (mood == MOOD_IDLE) ? (0.62f + 0.06f * (0.5f + 0.5f * sinf(t * 0.8f))) : 1.0f;
    float sy0 = rimY + 4.4f * u;
    float sy1 = baseY - 3.0f * u;

    // Semantic deep-espresso sleeve RGB
    uint8_t slR0 = 84, slG0 = 71, slB0 = 61;
    uint8_t slR1 = 56, slG1 = 48, slB1 = 41;
    if (mood == MOOD_IDLE) {
      slR0 = 66; slG0 = 66; slB0 = 70;
      slR1 = 44; slG1 = 44; slB1 = 48;
    } else if (mood == MOOD_ATTENTION) {
      slR0 = 96; slG0 = 54; slB0 = 60;
      slR1 = 66; slG1 = 38; slB1 = 44;
    } else if (mood == MOOD_DONE) {
      slR0 = 90; slG0 = 80; slB0 = 64;
      slR1 = 60; slG1 = 54; slB1 = 44;
    }

    // Done champagne shimmer sweep calculation
    bool hasShimmer = false;
    float shimBandX = 0.0f;
    float shimAlpha = 0.0f;
    if (mood == MOOD_DONE) {
      float per = fmodf(t, 8.5f);
      float sp = -1.0f;
      if (doneAge >= 0.0f && doneAge < 1.15f) sp = doneAge / 1.15f;
      else if (per < 1.05f) sp = per / 1.05f;
      if (sp >= 0.0f && sp <= 1.0f) {
        hasShimmer = true;
        shimBandX = (cx - topW * 0.9f) + zhiSmooth(sp) * (topW * 1.8f);
        shimAlpha = 0.42f * sinf(sp * 3.14159f) * cupAlpha;
      }
    }

    // Scanline-render tapered pure-white paper cup + wrapped espresso sleeve directly to PSRAM fb
    int yStart = max(0, (int)ceilf(rimY + 1.8f * u));
    int yEnd = min(SCREEN_H - 1, (int)floorf(baseY));
    uint8_t a8 = (uint8_t)(constrain(cupAlpha, 0.0f, 1.0f) * 255.0f);
    for (int y = yStart; y <= yEnd; y++) {
      float fy = (float)(y - yStart) / max(1.0f, (float)(yEnd - yStart));
      float halfW = (topW + (botW - topW) * fy) * 0.5f;
      int x0 = max(0, (int)floorf(cx - halfW));
      int x1 = min(SCREEN_W - 1, (int)ceilf(cx + halfW));
      bool inSleeve = (y >= (int)sy0 && y <= (int)sy1);
      bool isSleeveRim = (y == (int)sy0 || y == (int)sy0 + 1);
      uint16_t* row = fb + y * SCREEN_W;
      for (int x = x0; x <= x1; x++) {
        float fx = constrain((x - (cx - halfW)) / max(1.0f, halfW * 2.0f), 0.0f, 1.0f);
        uint8_t r, g, b;
        if (inSleeve) {
          r = (uint8_t)(slR0 + (slR1 - slR0) * fx);
          g = (uint8_t)(slG0 + (slG1 - slG0) * fx);
          b = (uint8_t)(slB0 + (slB1 - slB0) * fx);
          if (isSleeveRim) {
            r = min<int>(255, r + 26);
            g = min<int>(255, g + 26);
            b = min<int>(255, b + 26);
          }
        } else {
          // Pure white specialty paper cup with subtle cylindrical shading & left highlight
          float shade = (1.0f - 0.14f * fx) * idleDim;
          if (fx > 0.14f && fx < 0.27f && mood != MOOD_IDLE) {
            shade = min(1.0f, shade + 0.08f);
          }
          r = (uint8_t)(252 * shade);
          g = (uint8_t)(252 * shade);
          b = (uint8_t)(250 * shade);
        }
        if (hasShimmer) {
          float diagX = shimBandX - (fy - 0.5f) * 26.0f;
          float d = fabsf((float)x - diagX);
          if (d < 14.0f) {
            float k = (1.0f - d / 14.0f) * shimAlpha;
            r = (uint8_t)min<float>(255.0f, r + (255.0f - r) * k);
            g = (uint8_t)min<float>(255.0f, g + (246.0f - g) * k);
            b = (uint8_t)min<float>(255.0f, b + (212.0f - b) * k);
          }
        }
        uint16_t fg = rgb565(r, g, b);
        if (a8 >= 250) {
          row[x] = __builtin_bswap16(fg);
        } else {
          uint16_t bg = __builtin_bswap16(row[x]);
          row[x] = __builtin_bswap16(blend565(bg, fg, a8));
        }
      }
    }

    // Center live semantic status dot on the dark sleeve
    int badgeY = (int)((sy0 + sy1) * 0.5f);
    float bp = (mood == MOOD_WORKING || mood == MOOD_ATTENTION)
             ? (1.0f + 0.12f * sinf(t * (mood == MOOD_ATTENTION ? 5.2f : 3.0f))) : 1.0f;
    int br = max(3, (int)roundf(1.65f * u * bp));
    uint8_t dr = 110, dg = 115, db = 122;
    if (mood == MOOD_WORKING)        { dr = 250; dg = 199; db = 112; }
    else if (mood == MOOD_ATTENTION) { dr = 255; dg = 92;  db = 98;  }
    else if (mood == MOOD_DONE)      { dr = 72;  dg = 235; db = 158; }
    if (mood != MOOD_IDLE) {
      canvas_.fillCircle((int)cx, badgeY, (int)(br * 1.85f),
                         rgb565((uint8_t)(dr * 0.34f * cupAlpha), (uint8_t)(dg * 0.34f * cupAlpha), (uint8_t)(db * 0.34f * cupAlpha)));
    }
    canvas_.fillCircle((int)cx, badgeY, br,
                       rgb565((uint8_t)(dr * cupAlpha), (uint8_t)(dg * cupAlpha), (uint8_t)(db * cupAlpha)));

    // 2-tier pure white overhanging sip lid
    uint8_t l1 = (uint8_t)(250 * idleDim * cupAlpha);
    uint8_t l2 = (uint8_t)(234 * idleDim * cupAlpha);
    int lbW = (int)(topW + 2.8f * u);
    int lbH = max(4, (int)(2.2f * u));
    int ltW = (int)(topW - 0.6f * u);
    int ltH = max(4, (int)(2.1f * u));
    canvas_.fillRoundRect((int)(cx - lbW * 0.5f), (int)(rimY + 0.2f * u), lbW, lbH, max(2, (int)(0.9f * u)), rgb565(l2, l2, l2));
    canvas_.fillRoundRect((int)(cx - ltW * 0.5f), (int)lidTopY, ltW, ltH, max(2, (int)(0.85f * u)), rgb565(l1, l1, l1));
    canvas_.drawFastHLine((int)(cx - topW * 0.5f), (int)(rimY + 2.5f * u), (int)topW, rgb565(45, 45, 50));

    // Mood-specific steam & accents above the white lid
    if (mood == MOOD_WORKING) {
      for (int idx = 0; idx < 3; idx++) {
        float ox = (idx - 1) * 4.2f * u;
        float ph = t * 2.4f + idx * 1.15f;
        float rise = fmodf(t * 0.48f + idx * 0.333f, 1.0f);
        float y0 = lidTopY - 5.0f - rise * 10.0f;
        float ch = (26.0f + (idx == 1 ? 8.0f : 0.0f)) * cupScale;
        float bell = powf(sinf(rise * 3.14159f), 1.35f) * 0.82f * cupAlpha;
        drawZhiSteamCurl(cx + ox, y0, ch, ph, 255, 255, 255, bell);
      }
    } else if (mood == MOOD_ATTENTION) {
      drawZhiSteamCurl(cx - 5.0f, lidTopY - 5.0f, 30.0f * cupScale, t * 3.6f, 255, 192, 188, 0.68f * cupAlpha);
      int dx = (int)(cx + topW * 0.54f);
      int dy = (int)(lidTopY - 8.0f);
      float bc = fmodf(t, 1.65f) / 1.65f;
      float pb = (bc < 0.22f) ? sinf((bc / 0.22f) * 3.14159f) * 0.18f
               : (bc >= 0.28f && bc < 0.48f ? sinf(((bc - 0.28f) / 0.20f) * 3.14159f) * 0.11f : 0.0f);
      int rDot = (int)(10.5f * cupScale * (1.0f + pb));
      int rRing = (int)(rDot * (1.0f + bc * 2.0f));
      float rAlpha = powf(max(0.0f, 1.0f - bc), 1.85f) * 0.58f * cupAlpha;
      if (rAlpha > 0.05f) {
        canvas_.drawCircle(dx, dy, rRing, rgb565((uint8_t)(255 * rAlpha), (uint8_t)(86 * rAlpha), (uint8_t)(92 * rAlpha)));
      }
      canvas_.fillCircle(dx, dy, (int)(rDot * 1.55f), rgb565((uint8_t)(85 * cupAlpha), (uint8_t)(22 * cupAlpha), (uint8_t)(26 * cupAlpha)));
      canvas_.fillCircle(dx, dy, rDot, rgb565((uint8_t)(255 * cupAlpha), (uint8_t)(76 * cupAlpha), (uint8_t)(84 * cupAlpha)));
    } else if (mood == MOOD_DONE) {
      drawZhiSteamCurl(cx - 10.0f, lidTopY - 5.0f, 26.0f * cupScale, t * 2.1f, 255, 255, 255, 0.62f * cupAlpha);
      drawZhiSteamCurl(cx + 10.0f, lidTopY - 5.0f, 26.0f * cupScale, t * 2.1f + 1.3f, 255, 255, 255, 0.62f * cupAlpha);
      int r1 = (int)((7.0f + 2.5f * sinf(t * 4.0f)) * cupScale);
      int r2 = (int)((6.5f + 2.5f * sinf(t * 4.0f + 1.4f)) * cupScale);
      drawZhiMiniStar((int)(cx - 38 * cupScale), (int)(lidTopY - 12), r1, rgb565((uint8_t)(255 * cupAlpha), (uint8_t)(224 * cupAlpha), (uint8_t)(122 * cupAlpha)));
      drawZhiMiniStar((int)(cx + 40 * cupScale), (int)(lidTopY - 18), r2, rgb565((uint8_t)(82 * cupAlpha), (uint8_t)(232 * cupAlpha), (uint8_t)(164 * cupAlpha)));
    }
  }

  void drawZhiIsleSilverCoffeeStage(const SkinSprites& sprites, MoodId mood, float t,
                                    float pokeAge, float moodCameoAge, float doneAge) {
    // Evaluate in-place Easter Egg cameo (1..7 = coffeeSip, thinking, pourOver, coding, music, stretch, nap)
    float cameoAlpha = 0.0f;
    float cameoEntry = 0.0f;
    float cameoExit = 0.0f;
    float cameoProg = 0.0f;
    uint8_t cameoSlot = 1; // 1..7

    auto tryWindow = [&](float age, float dur, float fadeIn, float fadeOut, uint8_t slot) -> bool {
      if (!(age >= 0.0f && age < dur)) return false;
      float entry = min(1.0f, age / max(0.01f, fadeIn));
      float exit = (age > dur - fadeOut) ? min(1.0f, max(0.0f, (age - (dur - fadeOut)) / max(0.01f, fadeOut))) : 0.0f;
      float a = (age < fadeIn) ? zhiSmooth(entry) : (exit > 0.0f ? 1.0f - zhiSmooth(exit) : 1.0f);
      if (a <= 0.01f) return false;
      cameoAlpha = a; cameoEntry = entry; cameoExit = exit;
      cameoProg = constrain(age / dur, 0.0f, 0.999f);
      cameoSlot = slot;
      return true;
    };

    bool active = tryWindow(pokeAge, 4.2f, 0.30f, 0.46f, (zhiPokeSlot_ >= 1 && zhiPokeSlot_ <= 7) ? zhiPokeSlot_ : 1);
    if (!active) {
      uint8_t mSlot = (mood == MOOD_ATTENTION) ? 2 : (mood == MOOD_DONE ? 1 : (mood == MOOD_WORKING ? 3 : 7));
      active = tryWindow(moodCameoAge, 3.8f, 0.32f, 0.48f, mSlot);
    }
    if (!active) {
      const float cycle = 36.0f;
      const float win = 5.5f;
      float c = fmodf(t, cycle);
      if (c >= cycle - win) {
        int ci = ((int)(t / cycle)) & 0x7FFF;
        uint8_t autoSlot = 1;
        if (mood == MOOD_ATTENTION) autoSlot = 2;
        else if (mood == MOOD_WORKING) { static const uint8_t w[3] = {3, 4, 2}; autoSlot = w[ci % 3]; }
        else if (mood == MOOD_IDLE)    { static const uint8_t id[4] = {7, 5, 6, 1}; autoSlot = id[ci % 4]; }
        else                           { static const uint8_t dn[3] = {1, 6, 5}; autoSlot = dn[ci % 3]; }
        active = tryWindow(c - (cycle - win), win, 0.38f, 0.48f, autoSlot);
      }
    }

    // 1. Default Pure-White Specialty Take-Away Coffee Cup (retreats gently during cameo)
    float cupAlpha = max(0.0f, 1.0f - cameoAlpha * 1.25f);
    if (cupAlpha > 0.03f) {
      drawZhiArtisanCoffeeCup(mood, t, doneAge, 1.0f - cameoAlpha * 0.18f, cupAlpha);
    }

    // 2. In-Box 7-Action Hand-Drawn Cameo Character (strictly centered, never runs off!)
    if (cameoAlpha > 0.03f) {
      const DecodedSprite* seq = sprites.dance;
      switch (cameoSlot) {
        case 1: seq = sprites.dance;   break;
        case 2: seq = sprites.think;   break;
        case 3: seq = sprites.pour;    break;
        case 4: seq = sprites.code;    break;
        case 5: seq = sprites.music;   break;
        case 6: seq = sprites.stretch; break;
        default: seq = sprites.nap;    break;
      }
      int fIdx = (cameoProg < 0.24f) ? 0 : (cameoProg < 0.50f) ? 1 : (cameoProg < 0.76f) ? 2 : 3;
      const DecodedSprite* sp = seq[fIdx].valid() ? &seq[fIdx] : &sprites.done;

      float popScale = zhiSpringScale(cameoEntry) * (1.0f - 0.14f * zhiSmooth(cameoExit));
      float breathe = sinf(t * 3.0f) * 0.02f;
      float liftY = (fIdx == 2 ? -6.0f : -2.0f) + (1.0f - zhiSmooth(cameoEntry)) * 12.0f + zhiSmooth(cameoExit) * 10.0f;

      canvas_.fillEllipse(120, 245, (int)(44 * popScale), 7, rgb565(12, 14, 22));
      if (sp && sp->valid()) {
        blitSpriteA8Scaled(*sp, 120.0f, 247.0f + liftY,
                           popScale * (1.0f - breathe), popScale * (1.0f + breathe),
                           false, (uint8_t)(cameoAlpha * 255.0f));
      }
    }
  }

  void blitLabelA8(LabelId id, int x, int y, uint16_t fgColor, bool centerX = false) {
    const DecodedLabel& lbl = gAssets.getLabel(id);
    uint16_t* fb = (uint16_t*)canvas_.getBuffer();
    if (!fb || !lbl.valid()) return;

    int dx = centerX ? (x - lbl.w / 2) : x;
    int dy = y;
    int sx0 = max(0, -dx);
    int sy0 = max(0, -dy);
    int sx1 = min((int)lbl.w, SCREEN_W - dx);
    int sy1 = min((int)lbl.h, SCREEN_H - dy);

    for (int sy = sy0; sy < sy1; sy++) {
      uint16_t* dstRow = fb + (dy + sy) * SCREEN_W;
      const uint8_t* aRow = lbl.alpha + (size_t)sy * lbl.w;
      for (int sx = sx0; sx < sx1; sx++) {
        uint8_t a = aRow[sx];
        if (a < 8) continue;
        if (a >= 250) {
          dstRow[dx + sx] = __builtin_bswap16(fgColor);
        } else {
          uint16_t bg = __builtin_bswap16(dstRow[dx + sx]);
          dstRow[dx + sx] = __builtin_bswap16(blend565(bg, fgColor, a));
        }
      }
    }
  }

  void drawWorkingEnergyWave(float t, const SkinMeta& skin) {
    const int bx = 42, by = 259, bw = 156, bh = 3;
    canvas_.fillRoundRect(bx, by, bw, bh, 1, rgb565(22, 28, 42));
    float pos = 0.5f + 0.5f * sinf(t * 2.5f);
    int segW = 54;
    int segX = bx + (int)(pos * (bw - segW));
    canvas_.fillRoundRect(segX, by, segW, bh, 1, rgb565(skin.r, skin.g, skin.b));
    canvas_.fillRoundRect(segX + 14, by, segW - 28, bh, 1, rgb565(255, 224, 118));
  }

  void drawPerimeterAmbilight(MoodId mood, const SkinMeta& skin, float t, float breath) {
    // Subtle rounded ambient rim hugging the 240x320 screen edge (pairs beautifully with 3D-printed case!)
    if (mood == MOOD_ATTENTION) {
      float p = 0.45f + 0.55f * (0.5f + 0.5f * sinf(t * 6.2f));
      uint16_t c1 = rgb565((uint8_t)(255 * p), (uint8_t)(58 * p), (uint8_t)(68 * p));
      uint16_t c2 = rgb565((uint8_t)(160 * p), (uint8_t)(30 * p), (uint8_t)(38 * p));
      uint16_t c3 = rgb565((uint8_t)(72 * p),  (uint8_t)(14 * p), (uint8_t)(18 * p));
      canvas_.drawRoundRect(2, 2, SCREEN_W - 4, SCREEN_H - 4, 22, c1);
      canvas_.drawRoundRect(3, 3, SCREEN_W - 6, SCREEN_H - 6, 21, c1);
      canvas_.drawRoundRect(4, 4, SCREEN_W - 8, SCREEN_H - 8, 20, c2);
      canvas_.drawRoundRect(5, 5, SCREEN_W - 10, SCREEN_H - 10, 19, c3);
    } else if (mood == MOOD_WORKING) {
      float p = 0.35f + 0.25f * breath;
      uint16_t c = rgb565((uint8_t)(curAuraR_ * p), (uint8_t)(curAuraG_ * p), (uint8_t)(curAuraB_ * p));
      canvas_.drawRoundRect(2, 2, SCREEN_W - 4, SCREEN_H - 4, 22, c);
      canvas_.drawRoundRect(3, 3, SCREEN_W - 6, SCREEN_H - 6, 21, rgb565((uint8_t)(curAuraR_ * p * 0.5f), (uint8_t)(curAuraG_ * p * 0.5f), (uint8_t)(curAuraB_ * p * 0.5f)));
    } else if (mood == MOOD_DONE) {
      float p = 0.42f + 0.28f * breath;
      uint16_t c = rgb565((uint8_t)(48 * p), (uint8_t)(235 * p), (uint8_t)(152 * p));
      canvas_.drawRoundRect(2, 2, SCREEN_W - 4, SCREEN_H - 4, 22, c);
      canvas_.drawRoundRect(3, 3, SCREEN_W - 6, SCREEN_H - 6, 21, rgb565((uint8_t)(24 * p), (uint8_t)(115 * p), (uint8_t)(76 * p)));
    } else {
      float p = 0.14f + 0.08f * breath;
      uint16_t c = rgb565((uint8_t)(skin.r * p + 18), (uint8_t)(skin.g * p + 20), (uint8_t)(skin.b * p + 28));
      canvas_.drawRoundRect(2, 2, SCREEN_W - 4, SCREEN_H - 4, 22, c);
    }
  }

  void spawnPokeBurst(float cx, float cy) {
    int spawned = 0;
    for (int i = 0; i < kMaxParticles && spawned < 16; i++) {
      if (particles_[i].active) continue;
      float ang = (spawned / 16.0f) * 6.28318f + (random(0, 20) / 100.0f);
      float spd = 58.0f + random(0, 72);
      particles_[i].active = true;
      particles_[i].kind = 4; // sparkle star
      particles_[i].x = cx;
      particles_[i].y = cy;
      particles_[i].vx = cosf(ang) * spd;
      particles_[i].vy = sinf(ang) * spd - 26.0f;
      particles_[i].life = 0.0f;
      particles_[i].maxLife = 0.65f + random(0, 35) / 100.0f;
      particles_[i].r = 255;
      particles_[i].g = (spawned % 2 == 0) ? 228 : 170;
      particles_[i].b = (spawned % 3 == 0) ? 115 : 255;
      particles_[i].sz = 3;
      spawned++;
    }
  }

  void updateAndDrawParticles(MoodId mood, const SkinMeta& skin, float mascotX, float dt, float t) {
    float spawnRate = (mood == MOOD_IDLE)      ? 0.95f
                    : (mood == MOOD_WORKING)   ? 7.5f
                    : (mood == MOOD_DONE)      ? 11.0f
                    :                            3.5f;
    particleSpawnAccum_ += dt * spawnRate;
    while (particleSpawnAccum_ >= 1.0f) {
      particleSpawnAccum_ -= 1.0f;
      for (int i = 0; i < kMaxParticles; i++) {
        if (particles_[i].active) continue;
        Particle& p = particles_[i];
        p.active = true;
        p.life = 0.0f;
        if (mood == MOOD_IDLE) {
          p.kind = 1; // floating zZz
          p.x = 160.0f + random(-8, 10);
          p.y = 112.0f + random(-8, 6);
          p.vx = 12.0f + random(0, 6);
          p.vy = -19.0f - random(0, 8);
          p.maxLife = 2.0f;
          p.r = 185; p.g = 205; p.b = 248;
          p.sz = 1;
        } else if (mood == MOOD_WORKING) {
          // Skin-personalized working trail emitted near mascot's feet & aura!
          if (skin.isDuoduo) {
            p.kind = 3; // pink hearts
            p.r = 255; p.g = 148; p.b = 188;
          } else if (strcmp(skin.id, "deepseekWhale") == 0) {
            p.kind = 5; // azure water bubbles
            p.r = 105; p.g = 195; p.b = 255;
          } else if (strcmp(skin.id, "mochiGhost") == 0) {
            p.kind = 4; // starlight trail
            p.r = 186; p.g = 152; p.b = 255;
          } else if (strcmp(skin.id, "silverCoffee") == 0) {
            p.kind = 0; // warm golden coffee aroma sparks
            p.r = 255; p.g = 198; p.b = 124;
          } else {
            p.kind = 0; // luminous code sparks
            p.r = (random(0, 2) == 0) ? 255 : 102; p.g = 210; p.b = 255;
          }
          p.x = constrain(mascotX + random(-36, 37), 22.0f, 218.0f);
          p.y = 228.0f + random(-18, 10);
          p.vx = random(-18, 19);
          p.vy = -34.0f - random(0, 30);
          p.maxLife = 1.15f;
          p.sz = 2;
        } else if (mood == MOOD_DONE) {
          int pick = random(0, 5);
          p.kind = (pick == 0) ? 4 : (pick == 1 ? 6 : 2); // stars, music notes, confetti
          p.x = 24.0f + random(0, 192);
          p.y = (p.kind == 6) ? (180.0f + random(-30, 30)) : (56.0f + random(0, 36));
          p.vx = random(-20, 21);
          p.vy = (p.kind == 6) ? (-32.0f - random(0, 18)) : (30.0f + random(0, 34));
          p.maxLife = 1.65f;
          static const uint8_t pal[4][3] = {
            {56, 238, 154}, {255, 210, 74}, {112, 188, 255}, {255, 118, 174}
          };
          int c = random(0, 4);
          p.r = pal[c][0]; p.g = pal[c][1]; p.b = pal[c][2];
          p.sz = 2;
        } else {
          p.kind = 0;
          p.x = 58.0f + random(0, 124);
          p.y = 115.0f + random(0, 95);
          p.vx = random(-22, 23);
          p.vy = -26.0f - random(0, 20);
          p.maxLife = 0.85f;
          p.r = 255; p.g = 88; p.b = 96;
          p.sz = 2;
        }
        break;
      }
    }

    for (int i = 0; i < kMaxParticles; i++) {
      Particle& p = particles_[i];
      if (!p.active) continue;
      p.life += dt;
      if (p.life >= p.maxLife) {
        p.active = false;
        continue;
      }
      p.x += p.vx * dt;
      p.y += p.vy * dt;
      if (p.kind == 4) p.vy += 105.0f * dt;

      float progress = p.life / p.maxLife;
      float alpha = (progress < 0.18f) ? (progress / 0.18f) : (1.0f - (progress - 0.18f) / 0.82f);
      alpha = constrain(alpha, 0.0f, 1.0f);
      uint16_t col = rgb565((uint8_t)(p.r * alpha), (uint8_t)(p.g * alpha), (uint8_t)(p.b * alpha));
      int ix = (int)p.x, iy = (int)p.y;
      if (ix < 10 || ix > SCREEN_W - 10 || iy < 54 || iy > 258) continue;

      if (p.kind == 1) {
        canvas_.setTextColor(col);
        canvas_.setTextSize((progress > 0.45f) ? 2 : 1);
        canvas_.drawString((progress > 0.45f) ? "Z" : "z", ix, iy);
        canvas_.setTextSize(1);
      } else if (p.kind == 4) {
        canvas_.drawFastHLine(ix - 3, iy, 7, col);
        canvas_.drawFastVLine(ix, iy - 3, 7, col);
        canvas_.drawPixel(ix, iy, TFT_WHITE);
      } else if (p.kind == 2) {
        int cw = ((int)(t * 11 + i) % 2 == 0) ? 4 : 2;
        canvas_.fillRect(ix - cw / 2, iy - 2, cw, 4, col);
      } else if (p.kind == 3) {
        canvas_.fillCircle(ix - 1, iy, 1, col);
        canvas_.fillCircle(ix + 1, iy, 1, col);
        canvas_.drawPixel(ix, iy + 2, col);
      } else if (p.kind == 5) {
        canvas_.drawCircle(ix, iy, 2 + (i % 2), col);
      } else if (p.kind == 6) {
        // Tiny musical eighth note
        canvas_.fillCircle(ix, iy + 2, 2, col);
        canvas_.drawFastVLine(ix + 2, iy - 4, 6, col);
        canvas_.drawFastHLine(ix + 2, iy - 4, 3, col);
      } else {
        canvas_.fillCircle(ix, iy, p.sz, col);
      }
    }
  }

  void drawTopStandbyHud(const IslandState& st, MoodId mood, bool macLinked, bool isLocalDemo,
                         uint16_t red, uint16_t yellow, uint16_t green, float t) {
    // Row 1 (borderless): Left glowing status orb + crisp Chinese status; Right crisp StandBy clock
    uint8_t dr = 165, dg = 175, db = 195;
    LabelId moodLbl = LBL_MOOD_OFFLINE;
    if (macLinked || isLocalDemo || st.skin == SKIN_SILVER_COFFEE) {
      bool isSc = (st.skin == SKIN_SILVER_COFFEE);
      switch (mood) {
        case MOOD_IDLE:
          dr = 175; dg = 188; db = 215; moodLbl = isSc ? LBL_SC_MOOD_IDLE : LBL_MOOD_IDLE; break;
        case MOOD_WORKING:
          dr = 252; dg = 196; db = 64;  moodLbl = isSc ? LBL_SC_MOOD_WORKING : LBL_MOOD_WORKING; break;
        case MOOD_DONE:
          dr = 56;  dg = 232; db = 150; moodLbl = isSc ? LBL_SC_MOOD_DONE : LBL_MOOD_DONE; break;
        case MOOD_ATTENTION:
          dr = 255; dg = 74;  db = 82;  moodLbl = isSc ? LBL_SC_MOOD_ATTENTION : LBL_MOOD_ATTENTION; break;
        default: break;
      }
    }

    float orbPulse = (mood == MOOD_ATTENTION) ? (0.4f + 0.6f * (0.5f + 0.5f * sinf(t * 7.0f))) : 1.0f;
    canvas_.fillCircle(24, 26, 8, rgb565((uint8_t)(dr * 0.25f * orbPulse), (uint8_t)(dg * 0.25f * orbPulse), (uint8_t)(db * 0.25f * orbPulse)));
    canvas_.fillCircle(24, 26, 4, rgb565((uint8_t)(dr * orbPulse), (uint8_t)(dg * orbPulse), (uint8_t)(db * orbPulse)));
    blitLabelA8(moodLbl, 36, 17, rgb565(dr, dg, db), false);

    // Right: Crisp large digital clock (Apple StandBy aesthetic)
    char timeBuf[16] = "--:--";
    getFormattedTime(st, timeBuf, sizeof(timeBuf));
    canvas_.setFont(&fonts::Font4);
    canvas_.setTextDatum(MR_DATUM);
    canvas_.setTextColor(rgb565(238, 242, 250));
    canvas_.drawString(timeBuf, 224, 26);
    canvas_.setFont(&fonts::Font0);
    canvas_.setTextDatum(MC_DATUM);

    // Row 2 (y=44..60): Adaptive compact traffic-light pills ONLY when counts > 0!
    // Keeps screen ultra-clean during idle/standby, pops vibrantly when tasks are active!
    struct Badge { uint16_t count; uint8_t r, g, b; };
    Badge all[3] = {
      { red,    255,  84,  92 },
      { yellow, 252, 194,  62 },
      { green,   56, 224, 145 },
    };
    int activeIdx[3];
    int activeN = 0;
    for (int i = 0; i < 3; i++) {
      if (all[i].count > 0) activeIdx[activeN++] = i;
    }

    if (activeN > 0) {
      const int pillW = 46;
      const int gap = 8;
      int totalW = activeN * pillW + (activeN - 1) * gap;
      int startX = (SCREEN_W - totalW) / 2;
      const int py = 44;

      canvas_.setFont(&fonts::Font2);
      canvas_.setTextDatum(ML_DATUM);
      for (int k = 0; k < activeN; k++) {
        const Badge& b = all[activeIdx[k]];
        int px = startX + k * (pillW + gap);
        canvas_.fillRoundRect(px, py, pillW, 20, 10, rgb565(b.r / 6, b.g / 6, b.b / 6));
        canvas_.drawRoundRect(px, py, pillW, 20, 10, rgb565(b.r / 2, b.g / 2, b.b / 2));
        canvas_.fillCircle(px + 11, py + 10, 4, rgb565(b.r, b.g, b.b));
        char nb[8];
        snprintf(nb, sizeof(nb), "%u", (unsigned)min<uint16_t>(b.count, 99));
        canvas_.setTextColor(TFT_WHITE);
        canvas_.drawString(nb, px + 20, py + 10);
      }
      canvas_.setFont(&fonts::Font0);
      canvas_.setTextDatum(MC_DATUM);
    } else {
      // Ultra-minimal breathing hairline accent under top HUD when zen/idle
      canvas_.drawFastHLine(24, 46, 192, rgb565(26, 30, 42));
    }
  }

  void drawBottomMiniDock(const IslandState& st, MoodId mood, bool macLinked, bool isLocalDemo, uint32_t nowMs) {
    // Sleek compact floating glass capsule at y=272..306 (14px margin for 3D-printed case!)
    const int dx = 16, dy = 272, dw = 208, dh = 34, dr = 17;
    const SkinMeta& skin = kSkins[st.skin];

    canvas_.fillRoundRect(dx, dy, dw, dh, dr, rgb565(12, 14, 20));
    uint16_t rim = (mood == MOOD_ATTENTION) ? rgb565(185, 58, 66)
                 : (mood == MOOD_DONE)      ? rgb565(42, 155, 104)
                 : (mood == MOOD_WORKING)   ? rgb565(56, 112, 192)
                 :                            rgb565(38, 44, 60);
    canvas_.drawRoundRect(dx, dy, dw, dh, dr, rim);

    // Left: skin color dot + razor-sharp Chinese skin name
    canvas_.fillCircle(dx + 16, dy + dh / 2, 4, rgb565(skin.r, skin.g, skin.b));
    const DecodedLabel& skLbl = gAssets.getLabel((LabelId)(LBL_SKIN_0 + st.skin));
    int lblY = dy + (dh - (skLbl.valid() ? skLbl.h : 18)) / 2;
    blitLabelA8((LabelId)(LBL_SKIN_0 + st.skin), dx + 26, lblY, rgb565(242, 246, 252), false);

    // Right info text (active AI app / IP banner / PREVIEW / date) + WiFi/USB icon
    char infoBuf[28];
    bool showIpBanner = (st.netMode == NET_WIFI_OK && st.wifiConnectedAtMs > 0 &&
                         (nowMs - st.wifiConnectedAtMs) < 12000UL);
    if (showIpBanner) {
      snprintf(infoBuf, sizeof(infoBuf), "%s", st.ipStr);
    } else if (macLinked && st.activeApp[0] != '\0') {
      snprintf(infoBuf, sizeof(infoBuf), "%.11s", st.activeApp);
    } else if (isLocalDemo) {
      snprintf(infoBuf, sizeof(infoBuf), "PREVIEW");
    } else if (st.netMode == NET_WIFI_OK) {
      getFormattedDate(st, infoBuf, sizeof(infoBuf));
    } else if (st.netMode == NET_PORTAL_AP) {
      snprintf(infoBuf, sizeof(infoBuf), "AP MODE");
    } else {
      snprintf(infoBuf, sizeof(infoBuf), "WiFi...");
    }

    canvas_.setFont(&fonts::Font2);
    canvas_.setTextDatum(MR_DATUM);
    canvas_.setTextColor(showIpBanner ? rgb565(96, 198, 255) : rgb565(146, 156, 180));
    canvas_.drawString(infoBuf, dx + dw - 30, dy + dh / 2 + 1);
    canvas_.setFont(&fonts::Font0);
    canvas_.setTextDatum(MC_DATUM);

    // Far-right crisp connection icon
    int ix = dx + dw - 16;
    int iy = dy + dh / 2 + 4;
    if (st.linkSource == LINK_USB && macLinked) {
      canvas_.fillCircle(ix, dy + dh / 2, 4, rgb565(76, 224, 255));
    } else if (st.netMode == NET_WIFI_OK) {
      uint16_t wc = macLinked ? rgb565(56, 226, 146) : rgb565(104, 158, 245);
      canvas_.fillCircle(ix, iy, 2, wc);
      canvas_.drawArc(ix, iy, 6, 5, 225, 315, wc);
      canvas_.drawArc(ix, iy, 9, 8, 225, 315, wc);
    } else if (st.netMode == NET_PORTAL_AP) {
      canvas_.fillCircle(ix, dy + dh / 2, 4, rgb565(96, 175, 255));
    } else {
      canvas_.fillCircle(ix, dy + dh / 2, 3, rgb565(252, 194, 62));
    }
  }

  void renderPortalScreen(const IslandState& st, uint32_t nowMs) {
    float t = nowMs / 1000.0f;
    canvas_.fillScreen(0x0000);
    drawAmbientGlow(120, 145, 72, 155, 255, 0.24f + 0.08f * sinf(t * 2.0f));
    drawPerimeterAmbilight(MOOD_WORKING, kSkins[SKIN_MOCHI_GHOST], t, 0.5f);

    // Crisp title
    blitLabelA8(LBL_PORTAL_TITLE, 120, 22, TFT_WHITE, true);

    // Larger, high-contrast QR Code card with generous pure-white quiet zone
    const int qrCard = 166;
    const int qx = (SCREEN_W - qrCard) / 2;
    const int qy = 56;
    canvas_.fillRoundRect(qx, qy, qrCard, qrCard, 14, TFT_WHITE);
    canvas_.qrcode("WIFI:T:nopass;S:" AP_SSID ";;", qx + 12, qy + 12, qrCard - 24, 3, true);

    // Clear bottom instructions (supports both System Camera scan AND manual WiFi join)
    canvas_.fillRoundRect(16, 234, 208, 72, 14, rgb565(18, 22, 32));
    canvas_.drawRoundRect(16, 234, 208, 72, 14, rgb565(46, 56, 78));
    blitLabelA8(LBL_PORTAL_HINT, 120, 243, rgb565(132, 202, 255), true);

    canvas_.setFont(&fonts::Font2);
    canvas_.setTextDatum(MC_DATUM);
    canvas_.setTextColor(TFT_WHITE);
    canvas_.drawString("WiFi: " AP_SSID, 120, 271);
    canvas_.setTextColor(rgb565(146, 158, 180));
    canvas_.drawString("192.168.4.1  |  BOOT=Demo", 120, 291);
    canvas_.setFont(&fonts::Font0);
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
    snprintf(buf, len, "ainotch.local");
  }
};

extern IslandRenderer gRenderer;
