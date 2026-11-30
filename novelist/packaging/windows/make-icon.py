#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 FrostclawPlays
"""Draws novelist.ico (Windows icon with 16 to 256 pixel sizes). Needs Pillow and the DejaVu Serif font.

    python3 make-icon.py [output.ico]
"""
import sys
from PIL import Image, ImageDraw, ImageFont

FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf"
SIZE = 1024
SIZES = [16, 24, 32, 48, 64, 128, 256]


def render():
    top, bottom = (36, 59, 90), (17, 29, 52)
    gradient = Image.new("RGB", (SIZE, SIZE))
    pixels = gradient.load()
    for y in range(SIZE):
        t = y / (SIZE - 1)
        row = tuple(round(top[i] + (bottom[i] - top[i]) * t) for i in range(3))
        for x in range(SIZE):
            pixels[x, y] = row

    mask = Image.new("L", (SIZE, SIZE), 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, SIZE - 1, SIZE - 1), radius=int(SIZE * 0.22), fill=255)
    icon = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    icon.paste(gradient, (0, 0), mask)

    draw = ImageDraw.Draw(icon)
    font = ImageFont.truetype(FONT, int(SIZE * 0.66))
    box = draw.textbbox((0, 0), "N", font=font)
    width, height = box[2] - box[0], box[3] - box[1]
    x = (SIZE - width) // 2 - box[0]
    y = int(SIZE * 0.14) - box[1]
    draw.text((x, y), "N", font=font, fill=(243, 233, 210))

    rule_y = y + box[1] + height + int(SIZE * 0.07)
    draw.rounded_rectangle(
        (int(SIZE * 0.30), rule_y, int(SIZE * 0.70), rule_y + int(SIZE * 0.035)),
        radius=int(SIZE * 0.0175),
        fill=(232, 168, 56),
    )
    return icon


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "novelist.ico"
    icon = render()
    frames = [icon.resize((s, s), Image.LANCZOS) for s in SIZES]
    frames[-1].save(out, format="ICO", sizes=[(s, s) for s in SIZES], append_images=frames[:-1])
    print(f"wrote {out}")


if __name__ == "__main__":
    main()
