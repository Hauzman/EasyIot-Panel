#!/usr/bin/env python3
"""Convert the approved OnOfre RGBA logo to an LVGL RGB565-alpha C asset."""

import argparse
from pathlib import Path

from PIL import Image


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--width", type=int, default=121)
    parser.add_argument("--height", type=int, default=33)
    args = parser.parse_args()

    image = Image.open(args.source).convert("RGBA")
    image = image.resize((args.width, args.height), Image.Resampling.LANCZOS)
    data = bytearray()
    for red, green, blue, alpha in image.get_flattened_data():
        rgb565 = ((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3)
        data.extend((rgb565 & 0xFF, rgb565 >> 8, alpha))

    lines = [
        '#include "onofre_logo.h"',
        "",
        "const LV_ATTRIBUTE_MEM_ALIGN uint8_t onofre_logo_data[] = {",
    ]
    for offset in range(0, len(data), 18):
        chunk = ", ".join(f"0x{value:02X}" for value in data[offset:offset + 18])
        lines.append(f"    {chunk},")
    lines.extend([
        "};",
        "",
        "const lv_img_dsc_t onofre_logo = {",
        "    .header.always_zero = 0,",
        f"    .header.w = {args.width},",
        f"    .header.h = {args.height},",
        "    .data_size = sizeof(onofre_logo_data),",
        "    .header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA,",
        "    .data = onofre_logo_data,",
        "};",
        "",
    ])
    args.output.write_text("\n".join(lines), encoding="utf-8")


if __name__ == "__main__":
    main()
