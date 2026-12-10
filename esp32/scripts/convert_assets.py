#!/usr/bin/env python3
"""
Convert AINotchIsland macOS PNG mascot sprites & macOS Hiragino Sans GB Chinese labels
into compact, fast-loading ESP32-S3 LittleFS assets:
  - /sprites/<name>.zsp : 8-byte header ("ZSP1", u16 w, u16 h) + zlib(RGB565_LE + A8)
  - /labels/<key>.a8    : 4-byte header (u16 w, u16 h) + raw 8-bit anti-aliased alpha mask
"""
import glob
import os
import struct
import zlib
from PIL import Image, ImageDraw, ImageEnhance, ImageFont

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
ESP32_DIR = os.path.dirname(SCRIPT_DIR)
REPO_DIR = os.path.dirname(ESP32_DIR)
SRC_DIR = os.path.join(REPO_DIR, "Sources", "AITrafficLightApp", "Resources")
OUT_SPRITES = os.path.join(ESP32_DIR, "data", "sprites")
OUT_LABELS = os.path.join(ESP32_DIR, "data", "labels")

SPRITE_SIZE = 168  # Large hero 168x168 on 240x320 portrait desk stage


def convert_sprite(src_path: str, dst_path: str, size: int = SPRITE_SIZE) -> int:
    im = Image.open(src_path).convert("RGBA")
    # Boost vibrancy & contrast slightly to compensate for TFT LCD backlight washout
    rgb_im = im.convert("RGB")
    rgb_im = ImageEnhance.Color(rgb_im).enhance(1.18)
    rgb_im = ImageEnhance.Contrast(rgb_im).enhance(1.12)
    r_ch, g_ch, b_ch = rgb_im.split()
    _, _, _, a_ch = im.split()
    im = Image.merge("RGBA", (r_ch, g_ch, b_ch, a_ch))

    # Premultiply RGB by A before Lanczos resize, then unpremultiply after resize
    px_rgba = im.load()
    w0, h0 = im.size
    prem = Image.new("RGBA", (w0, h0))
    px_p = prem.load()
    for y in range(h0):
        for x in range(w0):
            rv, gv, bv, av = px_rgba[x, y]
            if av == 0:
                px_p[x, y] = (0, 0, 0, 0)
            else:
                px_p[x, y] = (
                    (rv * av + 127) // 255,
                    (gv * av + 127) // 255,
                    (bv * av + 127) // 255,
                    av,
                )

    resized = prem.resize((size, size), Image.Resampling.LANCZOS)
    px = resized.load()

    raw = bytearray(size * size * 3)
    idx = 0
    for y in range(size):
        for x in range(size):
            rp, gp, bp, av = px[x, y]
            if av < 6:
                raw[idx] = 0
                raw[idx + 1] = 0
                raw[idx + 2] = 0
            else:
                # Un-premultiply back to straight RGB for crisp alpha blending on ESP32
                rv = min(255, (rp * 255 + av // 2) // av)
                gv = min(255, (gp * 255 + av // 2) // av)
                bv = min(255, (bp * 255 + av // 2) // av)
                rgb565 = ((rv & 0xF8) << 8) | ((gv & 0xFC) << 3) | (bv >> 3)
                raw[idx] = rgb565 & 0xFF
                raw[idx + 1] = (rgb565 >> 8) & 0xFF
                raw[idx + 2] = av
            idx += 3

    compressed = zlib.compress(bytes(raw), level=9)
    header = struct.pack("<4sHH", b"ZSP1", size, size)
    with open(dst_path, "wb") as f:
        f.write(header)
        f.write(compressed)
    return len(header) + len(compressed)


def find_chinese_font(size: int, bold: bool = False) -> ImageFont.FreeTypeFont:
    candidates = [
        ("/System/Library/Fonts/Hiragino Sans GB.ttc", 1 if bold else 0),
        ("/System/Library/Fonts/STHeiti Medium.ttc", 0),
        ("/System/Library/Fonts/STHeiti Light.ttc", 0),
    ]
    for path, index in candidates:
        if os.path.exists(path):
            try:
                return ImageFont.truetype(path, size=size, index=index)
            except Exception:
                try:
                    return ImageFont.truetype(path, size=size, index=0)
                except Exception:
                    pass
    return ImageFont.load_default()


def render_label_a8(text: str, font_size: int, bold: bool, dst_path: str) -> int:
    font = find_chinese_font(font_size, bold=bold)
    tmp = Image.new("L", (400, 100), 0)
    draw = ImageDraw.Draw(tmp)
    bbox = draw.textbbox((0, 0), text, font=font)
    tw = max(1, bbox[2] - bbox[0])
    th = max(1, bbox[3] - bbox[1])
    pad = 2
    img = Image.new("L", (tw + pad * 2, th + pad * 2), 0)
    d2 = ImageDraw.Draw(img)
    d2.text((pad - bbox[0], pad - bbox[1]), text, fill=255, font=font)
    w, h = img.size
    data = struct.pack("<HH", w, h) + img.tobytes()
    with open(dst_path, "wb") as f:
        f.write(data)
    return len(data)


def main():
    os.makedirs(OUT_SPRITES, exist_ok=True)
    os.makedirs(OUT_LABELS, exist_ok=True)

    # Clear old generated files
    for d in (OUT_SPRITES, OUT_LABELS):
        for old in glob.glob(os.path.join(d, "*")):
            os.remove(old)

    pngs = sorted(glob.glob(os.path.join(SRC_DIR, "*.png")))
    total_sprite_bytes = 0
    for p in pngs:
        stem = os.path.splitext(os.path.basename(p))[0]
        dst = os.path.join(OUT_SPRITES, f"{stem}.zsp")
        sz = convert_sprite(p, dst, SPRITE_SIZE)
        total_sprite_bytes += sz
    print(f"Converted {len(pngs)} sprites -> {total_sprite_bytes / 1024:.1f} KB total ({SPRITE_SIZE}x{SPRITE_SIZE} ZSP1)")

    # Crisp Chinese UI labels rendered via macOS Hiragino Sans GB
    labels = {
        # 6 skin names
        "skin_minimalCat": ("多多", 18, True),
        "skin_pixelPet": ("银龙娘", 18, True),
        "skin_mochiGhost": ("星狐娘", 18, True),
        "skin_appleAura": ("焦糖妹", 18, True),
        "skin_deepseekWhale": ("鲸鱼娘", 18, True),
        "skin_silverCoffee": ("银咖君", 18, True),
        # Mood badges (crisp StandBy-style top HUD labels)
        "mood_idle": ("打盹中", 14, True),
        "mood_working": ("专注干活", 14, True),
        "mood_done": ("任务完成", 14, True),
        "mood_attention": ("等你拍板", 14, True),
        "mood_offline": ("桌面待机", 14, True),
        # ZhiIsle-style coffee status badges for SilverCoffee skin
        "sc_mood_idle": ("静置", 14, True),
        "sc_mood_working": ("冲泡", 14, True),
        "sc_mood_done": ("满杯", 14, True),
        "sc_mood_attention": ("停冲", 14, True),
        # Portal & status labels
        "portal_title": ("WiFi 配网模式", 18, True),
        "portal_hint": ("系统相机扫码 或 直连热点", 13, False),
        "wifi_connecting": ("正在连接 WiFi...", 14, False),
        "brand_title": ("AI 灵动岛", 14, True),
    }
    total_label_bytes = 0
    for key, (text, sz, bold) in labels.items():
        dst = os.path.join(OUT_LABELS, f"{key}.a8")
        total_label_bytes += render_label_a8(text, sz, bold, dst)
    print(f"Rendered {len(labels)} Chinese labels -> {total_label_bytes / 1024:.1f} KB total")
    print(f"Grand total LittleFS payload: {(total_sprite_bytes + total_label_bytes) / 1024:.1f} KB")


if __name__ == "__main__":
    main()
