"""Generate the smooth anti-aliased title-menu font (Arial Bold 20px, ASCII 32..126).

Glyph bitmaps are tightly cropped and stored as 4-bit coverage values packed two
pixels per byte. The header is committed so building the ROM does not require
Pillow or system fonts.
"""
from PIL import Image, ImageDraw, ImageFont

FONT_PATH = r'C:\Windows\Fonts\arialbd.ttf'
SIZE = 20
CANVAS_W = 24
CANVAS_H = 24

font = ImageFont.truetype(FONT_PATH, SIZE)
ascent, descent = font.getmetrics()
assert ascent + descent <= CANVAS_H

glyphs = []
data = []

for code in range(32, 127):
    ch = chr(code)
    advance = max(int(round(font.getlength(ch))), 1)
    img = Image.new('L', (CANVAS_W, CANVAS_H), 0)
    draw = ImageDraw.Draw(img)
    draw.text((0, 0), ch, font=font, fill=255)
    xs = []
    ys = []
    for y in range(CANVAS_H):
        for x in range(CANVAS_W):
            n = min(15, (img.getpixel((x, y)) * 15 + 127) // 255)
            if n:
                xs.append(x)
                ys.append(y)
    if not xs:
        glyphs.append((advance, 0, 0, 0, 0, len(data)))
        continue
    x0, x1 = min(xs), max(xs) + 1
    y0, y1 = min(ys), max(ys) + 1
    w, h = x1 - x0, y1 - y0
    off = len(data)
    stride = (w + 1) // 2
    for y in range(y0, y1):
        for bx in range(stride):
            n0 = min(15, (img.getpixel((x0 + bx * 2, y)) * 15 + 127) // 255)
            xr = x0 + bx * 2 + 1
            n1 = min(15, (img.getpixel((xr, y)) * 15 + 127) // 255) if xr < x1 else 0
            data.append(n0 | (n1 << 4))
    glyphs.append((advance, x0, y0, w, h, off))

out = []
out.append('// Auto-generated anti-aliased title menu font (Arial Bold 20px, 4-bit alpha)')
out.append('#pragma once')
out.append('#include <stdint.h>')
out.append(f'#define TITLE_FONT_HEIGHT {CANVAS_H}')
out.append('struct TitleGlyph { uint16_t offset; uint8_t advance; int8_t xoff; int8_t yoff; uint8_t w; uint8_t h; };')
out.append('static const uint8_t TITLE_FONT_DATA[%d] = {' % len(data))
for i in range(0, len(data), 24):
    out.append('    ' + ','.join(str(v) for v in data[i:i + 24]) + ',')
out.append('};')
out.append('static const TitleGlyph TITLE_FONT_GLYPHS[95] = {')
for advance, x0, y0, w, h, off in glyphs:
    out.append(f'    {{{off},{advance},{x0},{y0},{w},{h}}},')
out.append('};')
open('source_gen/title_font.h', 'w', encoding='ascii').write('\n'.join(out) + '\n')
print('wrote source_gen/title_font.h data bytes', len(data))
