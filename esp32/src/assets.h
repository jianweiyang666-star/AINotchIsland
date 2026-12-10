#pragma once
#include <Arduino.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>
#include <rom/miniz.h>
#include "config.h"

struct DecodedSprite {
  uint16_t w = 0;
  uint16_t h = 0;
  // Packed RGB565_LE (2 bytes) + Alpha8 (1 byte) = 3 bytes per pixel, stored in PSRAM
  uint8_t* data = nullptr;

  bool valid() const { return data != nullptr && w > 0 && h > 0; }
};

struct DecodedLabel {
  uint16_t w = 0;
  uint16_t h = 0;
  uint8_t* alpha = nullptr; // w * h 8-bit anti-aliased glyph mask

  bool valid() const { return alpha != nullptr && w > 0 && h > 0; }
};

struct SkinSprites {
  bool loaded = false;
  DecodedSprite idle;
  DecodedSprite working;
  DecodedSprite attention;
  DecodedSprite done;
  // For regular 4 action skins: run[0..3], dance[0..3]
  // For Duoduo: run[0]=run, run[1]=jump, run[2]=lick, run[3]=cute
  // For SilverCoffee (智屿): dance[0..3] (coffeeSip) + think/pour/code/nap/music/stretch[0..3]
  DecodedSprite run[4];
  DecodedSprite dance[4];
  DecodedSprite think[4];
  DecodedSprite pour[4];
  DecodedSprite code[4];
  DecodedSprite nap[4];
  DecodedSprite music[4];
  DecodedSprite stretch[4];
};

enum LabelId : uint8_t {
  LBL_SKIN_0 = 0,
  LBL_SKIN_1,
  LBL_SKIN_2,
  LBL_SKIN_3,
  LBL_SKIN_4,
  LBL_SKIN_5,
  LBL_MOOD_IDLE,
  LBL_MOOD_WORKING,
  LBL_MOOD_DONE,
  LBL_MOOD_ATTENTION,
  LBL_MOOD_OFFLINE,
  LBL_SC_MOOD_IDLE,
  LBL_SC_MOOD_WORKING,
  LBL_SC_MOOD_DONE,
  LBL_SC_MOOD_ATTENTION,
  LBL_PORTAL_TITLE,
  LBL_PORTAL_HINT,
  LBL_WIFI_CONNECTING,
  LBL_BRAND_TITLE,
  LBL_COUNT
};

static const char* kLabelFiles[LBL_COUNT] = {
  "/labels/skin_minimalCat.a8",
  "/labels/skin_pixelPet.a8",
  "/labels/skin_mochiGhost.a8",
  "/labels/skin_appleAura.a8",
  "/labels/skin_deepseekWhale.a8",
  "/labels/skin_silverCoffee.a8",
  "/labels/mood_idle.a8",
  "/labels/mood_working.a8",
  "/labels/mood_done.a8",
  "/labels/mood_attention.a8",
  "/labels/mood_offline.a8",
  "/labels/sc_mood_idle.a8",
  "/labels/sc_mood_working.a8",
  "/labels/sc_mood_done.a8",
  "/labels/sc_mood_attention.a8",
  "/labels/portal_title.a8",
  "/labels/portal_hint.a8",
  "/labels/wifi_connecting.a8",
  "/labels/brand_title.a8",
};

class AssetStore {
public:
  bool begin() {
    if (!LittleFS.begin(false)) {
      Serial.println("[Assets] LittleFS mount failed!");
      return false;
    }
    Serial.printf("[Assets] LittleFS mounted. Total=%u KB, Used=%u KB\n",
                  (unsigned)(LittleFS.totalBytes() / 1024),
                  (unsigned)(LittleFS.usedBytes() / 1024));
    loadAllLabels();
    return true;
  }

  // Lazy-loads a skin into 8MB PSRAM and keeps it cached (all 6 skins = ~4.7MB < 8MB PSRAM)
  const SkinSprites& getSkin(SkinId id) {
    uint8_t idx = (id < SKIN_COUNT) ? (uint8_t)id : (uint8_t)SKIN_SILVER_COFFEE;
    if (!skins_[idx].loaded) {
      loadSkin((SkinId)idx);
    }
    return skins_[idx];
  }

  const DecodedLabel& getLabel(LabelId id) const {
    return labels_[(id < LBL_COUNT) ? id : 0];
  }

private:
  SkinSprites skins_[SKIN_COUNT];
  DecodedLabel labels_[LBL_COUNT];

  void loadAllLabels() {
    for (uint8_t i = 0; i < LBL_COUNT; i++) {
      File f = LittleFS.open(kLabelFiles[i], "r");
      if (!f || f.size() < 4) {
        if (f) f.close();
        continue;
      }
      uint16_t hdr[2];
      if (f.read((uint8_t*)hdr, 4) != 4) {
        f.close();
        continue;
      }
      size_t sz = (size_t)hdr[0] * (size_t)hdr[1];
      uint8_t* buf = (uint8_t*)heap_caps_malloc(sz, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      if (!buf) buf = (uint8_t*)malloc(sz);
      if (buf && f.read(buf, sz) == sz) {
        labels_[i].w = hdr[0];
        labels_[i].h = hdr[1];
        labels_[i].alpha = buf;
      } else if (buf) {
        free(buf);
      }
      f.close();
    }
    Serial.println("[Assets] Chinese UI labels cached in PSRAM.");
  }

  bool loadZsp(const char* path, DecodedSprite& out) {
    File f = LittleFS.open(path, "r");
    if (!f) return false;
    size_t fileSize = f.size();
    if (fileSize <= 8) {
      f.close();
      return false;
    }

    uint8_t hdr[8];
    if (f.read(hdr, 8) != 8 || memcmp(hdr, "ZSP1", 4) != 0) {
      f.close();
      return false;
    }
    uint16_t w = hdr[4] | ((uint16_t)hdr[5] << 8);
    uint16_t h = hdr[6] | ((uint16_t)hdr[7] << 8);
    size_t compLen = fileSize - 8;
    size_t rawLen = (size_t)w * (size_t)h * 3;

    uint8_t* compBuf = (uint8_t*)heap_caps_malloc(compLen, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!compBuf) {
      f.close();
      return false;
    }
    size_t got = f.read(compBuf, compLen);
    f.close();
    if (got != compLen) {
      free(compBuf);
      return false;
    }

    uint8_t* rawBuf = (uint8_t*)heap_caps_malloc(rawLen, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!rawBuf) {
      free(compBuf);
      return false;
    }

    tinfl_decompressor* decomp = (tinfl_decompressor*)heap_caps_malloc(
        sizeof(tinfl_decompressor), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!decomp) decomp = (tinfl_decompressor*)malloc(sizeof(tinfl_decompressor));
    if (!decomp) {
      free(compBuf);
      free(rawBuf);
      return false;
    }

    tinfl_init(decomp);
    size_t inBytes = compLen;
    size_t outBytes = rawLen;
    tinfl_status status = tinfl_decompress(
        decomp,
        compBuf, &inBytes,
        rawBuf, rawBuf, &outBytes,
        TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    free(decomp);
    free(compBuf);

    if (status != TINFL_STATUS_DONE || outBytes != rawLen) {
      Serial.printf("[Assets] Decompress failed: %s (status=%d out=%u expected=%u)\n",
                    path, (int)status, (unsigned)outBytes, (unsigned)rawLen);
      free(rawBuf);
      return false;
    }

    out.w = w;
    out.h = h;
    out.data = rawBuf;
    return true;
  }

  void unloadSkin(uint8_t idx) {
    SkinSprites& s = skins_[idx];
    if (!s.loaded) return;
    auto drop = [](DecodedSprite& sp) {
      if (sp.data) { free(sp.data); sp.data = nullptr; }
      sp.w = sp.h = 0;
    };
    drop(s.idle);
    drop(s.working);
    drop(s.attention);
    drop(s.done);
    if (kSkins[idx].isDuoduo) {
      for (int i = 0; i < 4; i++) drop(s.run[i]);
      for (int i = 0; i < 4; i++) { s.dance[i].data = nullptr; s.dance[i].w = s.dance[i].h = 0; }
    } else {
      for (int i = 0; i < 4; i++) {
        drop(s.run[i]);
        drop(s.dance[i]);
        drop(s.think[i]);
        drop(s.pour[i]);
        drop(s.code[i]);
        drop(s.nap[i]);
        drop(s.music[i]);
        drop(s.stretch[i]);
      }
    }
    s.loaded = false;
  }

  void loadSkin(SkinId id) {
    // Keep plenty of PSRAM headroom (SilverCoffee 32 frames uses ~2.7MB; regular skins use ~1MB)
    uint32_t needKB = (id == SKIN_SILVER_COFFEE) ? 3200U : 1600U;
    if (ESP.getFreePsram() < needKB * 1024U) {
      for (uint8_t i = 0; i < SKIN_COUNT; i++) {
        if (i != (uint8_t)id && skins_[i].loaded) {
          unloadSkin(i);
          if (ESP.getFreePsram() >= needKB * 1024U) break;
        }
      }
    }
    const SkinMeta& meta = kSkins[id];
    SkinSprites& s = skins_[id];
    uint32_t t0 = millis();
    char path[64];

    snprintf(path, sizeof(path), "/sprites/%s_idle.zsp", meta.prefix);
    loadZsp(path, s.idle);
    snprintf(path, sizeof(path), "/sprites/%s_working.zsp", meta.prefix);
    loadZsp(path, s.working);
    snprintf(path, sizeof(path), "/sprites/%s_attention.zsp", meta.prefix);
    loadZsp(path, s.attention);
    snprintf(path, sizeof(path), "/sprites/%s_done.zsp", meta.prefix);
    loadZsp(path, s.done);

    if (meta.isDuoduo) {
      loadZsp("/sprites/duoduo_run.zsp",  s.run[0]);
      loadZsp("/sprites/duoduo_jump.zsp", s.run[1]);
      loadZsp("/sprites/duoduo_lick.zsp", s.run[2]);
      loadZsp("/sprites/duoduo_cute.zsp", s.run[3]);
      // Reuse playful frames for dance celebration
      s.dance[0] = s.done;
      s.dance[1] = s.run[1];
      s.dance[2] = s.run[3];
      s.dance[3] = s.done;
    } else if (id == SKIN_SILVER_COFFEE) {
      for (int i = 0; i < 4; i++) {
        snprintf(path, sizeof(path), "/sprites/sc_dance_%d.zsp", i + 1);
        loadZsp(path, s.dance[i]);
        snprintf(path, sizeof(path), "/sprites/sc_think_%d.zsp", i + 1);
        loadZsp(path, s.think[i]);
        snprintf(path, sizeof(path), "/sprites/sc_pour_%d.zsp", i + 1);
        loadZsp(path, s.pour[i]);
        snprintf(path, sizeof(path), "/sprites/sc_code_%d.zsp", i + 1);
        loadZsp(path, s.code[i]);
        snprintf(path, sizeof(path), "/sprites/sc_nap_%d.zsp", i + 1);
        loadZsp(path, s.nap[i]);
        snprintf(path, sizeof(path), "/sprites/sc_music_%d.zsp", i + 1);
        loadZsp(path, s.music[i]);
        snprintf(path, sizeof(path), "/sprites/sc_stretch_%d.zsp", i + 1);
        loadZsp(path, s.stretch[i]);
      }
    } else {
      for (int i = 0; i < 4; i++) {
        snprintf(path, sizeof(path), "/sprites/%s_run_%d.zsp", meta.prefix, i + 1);
        loadZsp(path, s.run[i]);
        snprintf(path, sizeof(path), "/sprites/%s_dance_%d.zsp", meta.prefix, i + 1);
        loadZsp(path, s.dance[i]);
      }
    }

    s.loaded = true;
    Serial.printf("[Assets] Skin '%s' loaded to PSRAM in %lu ms (free PSRAM: %u KB)\n",
                  meta.id, (unsigned long)(millis() - t0),
                  (unsigned)(ESP.getFreePsram() / 1024));
  }
};

extern AssetStore gAssets;
