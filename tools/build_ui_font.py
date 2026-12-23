"""Generate anti-aliased UI bitmap fonts (Arial 9px italic/bold/plain).

Advances and line heights match the original 1-bit UI fonts exactly so layout
and centering remain unchanged. Coverage is stored as tightly cropped 4-bit
alpha masks packed two pixels per byte.
"""
import re
from PIL import Image, ImageDraw, ImageFont

FONTS = [
    (r'C:\Windows\Fonts\ariali.ttf', 9),
    (r'C:\Windows\Fonts\arialbd.ttf', 9),
    (r'C:\Windows\Fonts\arial.ttf', 9),
]
CANVAS_W = 16
CANVAS_H = 11

# Read exact advances from the original generated font header so layout is identical.
old = open('source_gen/font.h', encoding='ascii').read()
blocks = re.findall(r'static const FontSet FONT_(\d) = \{ (\d+), \{\n(.*?)\n\} \};', old, re.S)
old_advances = []
for _, _, body in blocks:
    old_advances.append([int(v) for v in re.findall(r'^    \{(\d+), \{', body, re.M)])

data = []
glyph_sets = []
for fi, (path, size) in enumerate(FONTS):
    font = ImageFont.truetype(path, size)
    ascent, descent = font.getmetrics()
    assert ascent + descent <= CANVAS_H, (ascent, descent)
    glyphs = []
    for code in range(32, 127):
        ch = chr(code)
        advance = old_advances[fi][code - 32]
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
    glyph_sets.append(glyphs)

out = []
out.append('// Auto-generated anti-aliased UI fonts (Arial 9px, 4-bit coverage)')
out.append('#pragma once')
out.append('#include <stdint.h>')
out.append('struct UiGlyph { uint16_t offset; uint8_t advance; int8_t xoff; int8_t yoff; uint8_t w; uint8_t h; };')
out.append('static const int UI_FONT_HEIGHTS[3] = { 11, 11, 11 };')
out.append('static const uint8_t UI_FONT_DATA[%d] = {' % len(data))
for i in range(0, len(data), 24):
    out.append('    ' + ','.join(str(v) for v in data[i:i + 24]) + ',')
out.append('};')
out.append('static const UiGlyph UI_FONT_GLYPHS[3][95] = {')
for glyphs in glyph_sets:
    out.append('    {')
    for advance, x0, y0, w, h, off in glyphs:
        out.append(f'        {{{off},{advance},{x0},{y0},{w},{h}}},')
    out.append('    },')
out.append('};')
open('source_gen/ui_font.h', 'w', encoding='ascii').write('\n'.join(out) + '\n')
print('wrote source_gen/ui_font.h data bytes', len(data))
