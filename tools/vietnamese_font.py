#!/usr/bin/env python3
"""Generate the native Vietnamese Inter atlas from the repository's OFL font."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROWS = ("aáàảãạ", "ăắằẳẵặ", "âấầẩẫậ", "eéèẻẽẹ", "êếềểễệ",
        "iíìỉĩị", "oóòỏõọ", "ôốồổỗộ", "ơớờởỡợ", "uúùủũụ",
        "ưứừửữự", "yýỳỷỹỵ", "đ")
CHARS = sorted({c for row in ROWS for c in row + row.upper() if ord(c) > 127})

def generate(font_path, target):
    fonts = [ImageFont.truetype(str(font_path), size) for size in (15, 14, 13)]
    rows = []
    for c in CHARS:
        # Keep the existing 16x21 raster geometry and reserve room for stacked marks.
        for font in fonts:
            left, top, right, bottom = font.getbbox(c, anchor="ls")
            baseline = max(16, -top)
            if right - min(0, left) <= 16 and baseline + bottom <= 21:
                break
        else:
            raise ValueError(f"glyph U+{ord(c):04X} exceeds atlas cell: {(left, top, right, bottom)}")
        image = Image.new("L", (16, 21))
        ImageDraw.Draw(image).text((max(0, -left), baseline), c, font=font, fill=255, anchor="ls")
        pixels = [(p * 15 + 127) // 255 for p in image.getdata()]
        if not any(pixels):
            raise ValueError(f"empty glyph U+{ord(c):04X}")
        packed = [(pixels[i] << 4) | pixels[i+1] for i in range(0, len(pixels), 2)]
        advance = max(1, min(16, round(font.getlength(c))))
        rows.append(" {0x%04x,%d,{%s}}," % (ord(c), advance, ",".join(map(str, packed))))
    target.write_text("/* Generated from Inter Regular (SIL OFL 1.1); see assets/fonts/OFL.txt. */\n"
                      "static const struct {unsigned short code; unsigned char advance, pixels[168];} inter_vn[] = {\n"
                      + "\n".join(rows) + "\n};\n", encoding="ascii")

if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit("usage: vietnamese_font.py FONT OUTPUT")
    generate(Path(sys.argv[1]), Path(sys.argv[2]))
