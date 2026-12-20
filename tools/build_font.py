from PIL import Image, ImageDraw, ImageFont

fonts = [
    (r'C:\Windows\Fonts\ariali.ttf', 9),  # -1 italic proportional
    (r'C:\Windows\Fonts\arialbd.ttf', 9), # -2 bold proportional
    (r'C:\Windows\Fonts\arial.ttf', 9),   # -3 plain proportional
]

out = []
out.append('// Auto-generated bitmap font (Arial 10px, ASCII 32..126)')
out.append('#pragma once')
out.append('#include <stdint.h>')
out.append('struct FontGlyph { uint8_t advance; uint16_t rows[12]; };')
out.append('struct FontSet { int height; FontGlyph glyphs[95]; };')

for fi, (path, size) in enumerate(fonts):
    font = ImageFont.truetype(path, size)
    ascent, descent = font.getmetrics()
    height = ascent + descent
    # cap height to 12 rows
    assert height <= 12, (path, height)
    out.append(f'static const FontSet FONT_{fi} = {{ {height}, {{')
    for code in range(32, 127):
        ch = chr(code)
        adv = int(round(font.getlength(ch)))
        if ch == ' ':
            out.append(f'    {{{max(adv, 1)}, {{0}}}},')
            continue
        img = Image.new('L', (16, height), 0)
        d = ImageDraw.Draw(img)
        d.text((0, 0), ch, font=font, fill=255)
        # get bbox to find actual pixels but keep pen origin relative positioning
        rows = []
        for y in range(height):
            mask = 0
            for x in range(16):
                if img.getpixel((x, y)) >= 96:
                    mask |= (1 << x)
            rows.append(mask)
        # Trim leading zero glyph width? keep pen origin; width for ink not needed for drawing
        # Use advance as cell width for layout and drawing from pen x=0
        adv_use = max(adv, 1)
        # if glyph extends beyond advance, drawing may clip at clip rect; allow up to 15 bits
        out.append(f'    {{{adv_use}, {{{",".join(str(r) for r in rows)}}}}},')
    out.append('} };')

out.append('static const FontSet* const FONT_SETS[3] = { &FONT_0, &FONT_1, &FONT_2 };')
out.append('static const int FONT_HEIGHTS[3] = { FONT_0.height, FONT_1.height, FONT_2.height };')

open('source_gen/font.h', 'w', encoding='ascii').write('\n'.join(out) + '\n')
print('done', len(out))
