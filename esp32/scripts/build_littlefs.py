#!/usr/bin/env python3
"""
Apple-Silicon-native LittleFS image builder for ESP32-S3 (Arduino-ESP32 2.x / LittleFS v2.0).
Matches partitions_16MB.csv spiffs/littlefs partition: offset=0x810000, size=0x7E0000 (2016 blocks x 4096).
"""
import argparse
import os
from littlefs import LittleFS

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
ESP32_DIR = os.path.dirname(SCRIPT_DIR)

BLOCK_SIZE = 4096
PARTITION_SIZE = 0x7E0000
BLOCK_COUNT = PARTITION_SIZE // BLOCK_SIZE  # 2016 blocks


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--profile", choices=["s3cam", "8048"], default="s3cam")
    args = parser.parse_args()

    if args.profile == "8048":
        data_dir = os.path.join(ESP32_DIR, "data_8048")
        out_bin = os.path.join(ESP32_DIR, ".pio", "build", "esp32_8048s043c", "littlefs.bin")
    else:
        data_dir = os.path.join(ESP32_DIR, "data")
        out_bin = os.path.join(ESP32_DIR, ".pio", "build", "esp32s3_s3cam", "littlefs.bin")

    os.makedirs(os.path.dirname(out_bin), exist_ok=True)
    fs = LittleFS(
        block_size=BLOCK_SIZE,
        block_count=BLOCK_COUNT,
        read_size=128,
        prog_size=128,
        cache_size=512,
        lookahead_size=128,
        block_cycles=512,
        name_max=64,
        disk_version=0x00020000,
    )

    file_count = 0
    total_bytes = 0
    for root, dirs, files in os.walk(data_dir):
        rel_dir = os.path.relpath(root, data_dir)
        if rel_dir != ".":
            lfs_dir = "/" + rel_dir.replace(os.sep, "/")
            try:
                fs.mkdir(lfs_dir)
            except FileExistsError:
                pass
        for fname in sorted(files):
            if fname.startswith("."):
                continue
            src = os.path.join(root, fname)
            rel = os.path.relpath(src, data_dir).replace(os.sep, "/")
            lfs_path = "/" + rel
            data = open(src, "rb").read()
            with fs.open(lfs_path, "wb") as f:
                f.write(data)
            file_count += 1
            total_bytes += len(data)

    img = fs.context.buffer
    with open(out_bin, "wb") as out:
        out.write(img)

    print(
        f"[{args.profile}] Built LittleFS v2.0 image: {out_bin}\n"
        f"  Files: {file_count}, Payload: {total_bytes / 1024:.1f} KB, "
        f"Image size: {len(img)} bytes ({len(img) // 1024} KB)"
    )


if __name__ == "__main__":
    main()
