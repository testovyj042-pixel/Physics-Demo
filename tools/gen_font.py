"""Генерирует renderer/font_data.h из DejaVu Sans Bold (свободная лицензия Bitstream Vera)."""
from PIL import Image, ImageDraw, ImageFont

FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
W, H, SIZE, PAD = 512, 512, 30, 2
font = ImageFont.truetype(FONT, SIZE)
codes = list(range(32, 127)) + [0x401, 0xD7, 0xAB, 0xBB] + list(range(0x410, 0x450)) + [0x451, 0x2014, 0x2022, 0x25B6, 0x25C0, 0x21BB, 0x2261]
img = Image.new("L", (W, H), 0)
draw = ImageDraw.Draw(img)
ascent, descent = font.getmetrics()
line = ascent + descent
x, y, glyphs = PAD, PAD, []
for c in codes:
    adv = int(font.getlength(chr(c)) + 0.999)
    w = max(adv, 1) + 2
    if x + w + PAD > W:
        x, y = PAD, y + line + PAD
    assert y + line < H, "атлас переполнен"
    draw.text((x + 1, y), chr(c), font=font, fill=255)
    glyphs.append((c, x, y, w, adv))
    x += w + PAD
data = img.tobytes()
with open("renderer/font_data.h", "w") as f:
    f.write("/* Сгенерировано tools/gen_font.py из DejaVu Sans Bold. */\n")
    f.write(f"#define FONT_W {W}\n#define FONT_H {H}\n#define FONT_LINE {line}\n#define FONT_GLYPHS {len(glyphs)}\n")
    f.write("typedef struct { unsigned short code, x, y, w, adv; } font_glyph;\n")
    f.write("static const font_glyph font_glyphs[FONT_GLYPHS] = {\n")
    f.writelines("{%d,%d,%d,%d,%d},\n" % g for g in glyphs)
    f.write("};\nstatic const unsigned char font_pixels[FONT_W * FONT_H] = {\n")
    for i in range(0, len(data), 32):
        f.write(",".join(map(str, data[i:i + 32])) + ",\n")
    f.write("};\n")
