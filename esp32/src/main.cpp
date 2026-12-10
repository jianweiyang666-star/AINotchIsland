#include <Arduino.h>
#include "config.h"
#include "state.h"
#include "assets.h"
#include "wifi_portal.h"
#ifdef BOARD_ESP32_8048S043C
  #include "renderer_8048.h"
#else
  #include "renderer.h"
#endif

SharedState       gState;
AssetStore        gAssets;
WifiPortalManager gWifiPortal;
IslandRenderer    gRenderer;

// Core 0 task: handles WiFi, Captive Portal, HTTP server, mDNS, NTP, and USB Serial
// so Core 1's screen rendering & touch polling NEVER stutter!
static void networkTask(void* /*param*/) {
  gWifiPortal.begin();
  for (;;) {
    gWifiPortal.loop();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

#if HAS_ONBOARD_RGB_LED
// Smooth breathing RGB LED on GPIO 48 (only on boards with WS2812 on GPIO 48!)
static void updateMoodRgbLed(const IslandState& st, uint32_t nowMs) {
  float t = nowMs / 1000.0f;
  bool macLinked = (st.linkSource != LINK_NONE) && ((nowMs - st.lastSyncMs) < MAC_LINK_TIMEOUT_MS);
  bool isDemo = !macLinked && st.localPreviewActive;
  MoodId mood = macLinked ? st.mood : (isDemo ? st.localPreviewMood : MOOD_IDLE);
  uint8_t r = 0, g = 0, b = 0;

  if (st.netMode == NET_PORTAL_AP && !st.hidePortalOverlay) {
    float p = 0.25f + 0.75f * (0.5f + 0.5f * sinf(t * 3.0f));
    r = (uint8_t)(8 * p); g = (uint8_t)(24 * p); b = (uint8_t)(52 * p);
  } else if (!macLinked && !isDemo) {
    float p = 0.2f + 0.5f * (0.5f + 0.5f * sinf(t * 1.2f));
    r = (uint8_t)(10 * p); g = (uint8_t)(12 * p); b = (uint8_t)(18 * p);
  } else {
    switch (mood) {
      case MOOD_ATTENTION: {
        float p = 0.2f + 0.8f * (0.5f + 0.5f * sinf(t * 6.5f));
        r = (uint8_t)(64 * p); g = (uint8_t)(6 * p); b = (uint8_t)(8 * p);
        break;
      }
      case MOOD_WORKING: {
        float p = 0.35f + 0.65f * (0.5f + 0.5f * sinf(t * 2.8f));
        r = (uint8_t)(42 * p); g = (uint8_t)(28 * p); b = (uint8_t)(4 * p);
        break;
      }
      case MOOD_DONE: {
        float p = 0.4f + 0.6f * (0.5f + 0.5f * sinf(t * 2.2f));
        r = (uint8_t)(6 * p); g = (uint8_t)(48 * p); b = (uint8_t)(24 * p);
        break;
      }
      case MOOD_IDLE:
      default: {
        float p = 0.25f + 0.5f * (0.5f + 0.5f * sinf(t * 1.4f));
        r = (uint8_t)(14 * p); g = (uint8_t)(16 * p); b = (uint8_t)(24 * p);
        break;
      }
    }
  }
  neopixelWrite(PIN_RGB_LED, r, g, b);
}
#endif

// BOOT button (GPIO 0) 3-gesture controller (also works as physical fallback on touch board!)
static void pollBootButton(uint32_t nowMs) {
  static bool wasPressed = false;
  static uint32_t pressStartMs = 0;
  static bool longTriggered = false;
  static uint8_t clickCount = 0;
  static uint32_t lastReleaseMs = 0;

  bool pressed = (digitalRead(PIN_BOOT_BTN) == LOW);
  if (pressed && !wasPressed) {
    wasPressed = true;
    pressStartMs = nowMs;
    longTriggered = false;
  } else if (pressed && wasPressed) {
    if (!longTriggered && (nowMs - pressStartMs) >= 3000UL) {
      longTriggered = true;
      clickCount = 0;
      Serial.println("[Button] Long press -> toggling WiFi Setup Portal");
      gState.update([](IslandState& s) {
        if (s.netMode == NET_PORTAL_AP && !s.hidePortalOverlay) {
          s.hidePortalOverlay = true;
        } else {
          s.forcePortalRequested = true;
          s.hidePortalOverlay = false;
        }
      });
    }
  } else if (!pressed && wasPressed) {
    wasPressed = false;
    if (!longTriggered && (nowMs - pressStartMs) >= 35UL) {
      clickCount++;
      lastReleaseMs = nowMs;
    }
  }

  if (clickCount > 0 && !pressed && (nowMs - lastReleaseMs >= 280UL || clickCount >= 2)) {
    uint8_t clicks = clickCount;
    clickCount = 0;
    if (clicks >= 2) {
      gState.update([](IslandState& s) {
        s.hidePortalOverlay = true;
        if (!s.localPreviewActive) {
          s.localPreviewActive = true;
          s.localPreviewMood = MOOD_WORKING;
        } else {
          s.localPreviewMood = (MoodId)((s.localPreviewMood + 1) % MOOD_COUNT);
        }
      });
      Serial.println("[Button] Double click -> cycled mood effect preview");
    } else {
      gState.update([](IslandState& s) {
        if (s.netMode == NET_PORTAL_AP && !s.hidePortalOverlay) {
          s.hidePortalOverlay = true;
        } else {
          s.skin = (SkinId)((s.skin + 1) % SKIN_COUNT);
          s.pokeNonce++;
          s.configDirty = true;
        }
      });
      Serial.println("[Button] Single click -> switched skin + poke");
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(150);
#ifdef BOARD_ESP32_8048S043C
  Serial.println("\n=== AINotchIsland ESP32-8048S043C 4.3\" Touch Console Boot ===");
#else
  Serial.println("\n=== AINotchIsland ESP32-S3 Portrait Stage v2 Boot ===");
#endif
  Serial.printf("Flash: %u MB, PSRAM: %u KB free\n",
                (unsigned)(ESP.getFlashChipSize() / (1024 * 1024)),
                (unsigned)(ESP.getFreePsram() / 1024));

  pinMode(PIN_BOOT_BTN, INPUT_PULLUP);
#if HAS_ONBOARD_RGB_LED
  neopixelWrite(PIN_RGB_LED, 8, 12, 20);
#endif

  gState.begin();
  gAssets.begin();
  gRenderer.begin();

  // Preload initial skin into PSRAM so first frame is instant
  IslandState initSnap = gState.snapshot();
  gAssets.getSkin(initSnap.skin);

  // Launch WiFi / Portal / HTTP / Serial bridge pinned to Core 0
  xTaskCreatePinnedToCore(networkTask, "net_task", 8192, nullptr, 1, nullptr, 0);
}

void loop() {
  uint32_t frameStart = millis();
  pollBootButton(frameStart);
#ifdef BOARD_ESP32_8048S043C
  gRenderer.pollTouch(frameStart);
#endif

  IslandState snap = gState.snapshot();
  gRenderer.renderFrame(snap, frameStart);
#if HAS_ONBOARD_RGB_LED
  updateMoodRgbLed(snap, frameStart);
#endif

  uint32_t elapsed = millis() - frameStart;
  if (elapsed < FRAME_PERIOD_MS) {
    delay(FRAME_PERIOD_MS - elapsed);
  }
}
