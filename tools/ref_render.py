import re, struct, sys
from PIL import Image
h = open('source_gen/gfx_tables.h').read()
# parse IMG_MAPS
m = re.search(r'IMG_MAPS\[326\] = \{(.*?)\};', h, re.S)
maps = []
for line in m.group(1).strip().split('\n'):
    line = line.strip().rstrip(',')
    if not line: continue
    vals = [int(x) for x in line.strip('{}').split(',')]
    maps.append(vals)
# parse ext sprites
m = re.search(r'EXT_SPRITES\[214\] = \{(.*?)\};', h, re.S)
exts = []
for line in m.group(1).strip().split('\n'):
    line = line.strip().rstrip(',')
    if not line: continue
    inner = line.strip()[1:-2]
    a, b = inner.split('{', 1)
    nums = [int(x) for x in a.replace(',', ' ').split()]
    ps = [int(x) for x in b.split('}')[0].split(',')]
    exts.append((nums, ps))
def parse_arr(name):
    m = re.search(name + r'\[[^\]]*\] = \{(.*?)\};', h, re.S)
    vals = []
    for line in m.group(1).strip().split('\n'):
        line = line.strip().rstrip(',')
        if not line: continue
        vals.extend(int(x) for x in line.split(','))
    return vals
subs = parse_arr('EXT_SUBS')
extras = [int(x.rstrip('u'), 16) if 'x' in x else int(x) for x in re.search(r'EXT_EXTRAS\[\] = \{(.*?)\};', h, re.S).group(1).replace('\n',' ').replace(',',' ').split()]
frames = parse_arr('EXT_FRAMES')
# load images.bin into PIL images
d = open('nitrofs/images.bin', 'rb').read()
cnt = struct.unpack_from('<I', d, 0)[0]
base = 4 + cnt * 16
images = []
for i in range(cnt):
    w, hh, fl, pad, pad2, po, ao = struct.unpack_from('<HHBBHII', d, 4 + i * 16)
    im = Image.new('RGBA', (w, hh))
    px = im.load()
    for y in range(hh):
        for x in range(w):
            c = struct.unpack_from('<H', d, base + po + (y * w + x) * 2)[0]
            if fl & 1:
                a = d[base + ao + y * w + x]
            else:
                a = 255 if (c & 0x8000) else 0
            if a == 0:
                px[x, y] = (0, 0, 0, 0)
            else:
                r5 = c & 31; g5 = (c >> 5) & 31; b5 = (c >> 10) & 31
                px[x, y] = ((r5 << 3) | (r5 >> 2), (g5 << 3) | (g5 >> 2), (b5 << 3) | (b5 >> 2), a)
    images.append(im)

canvas = Image.new('RGBA', (240, 320), (255, 255, 255, 255))

def draw_map(x, y, mid, depth=0, trace=False):
    if depth > 30: return
    if mid < 0:
        print('negative map', mid, 'at', x, y)
        return
    if mid < 326:
        w, hh, ox, oy, ax, ay, iid = maps[mid]
        ox = ox if ox < 128 else ox - 256
        oy = oy if oy < 128 else oy - 256
        im = images[iid & 63]
        crop = im.crop((ax, ay, ax + w, ay + hh))
        canvas.alpha_composite(crop, (x - ox, y - oy)) if 0 <= x - ox and 0 <= y - oy and x - ox + w <= 240 and y - oy + hh <= 320 else paste_clip(crop, x - ox, y - oy)
    else:
        nums, ps = exts[mid - 326]
        ty, is16, count, ec, so, eo, fo = nums
        if ty == 0:
            w, hh, ox, oy, ax, ay, iid = ps
            ox = ox if ox < 32768 else ox - 65536; oy = oy if oy < 32768 else oy - 65536
            im = images[iid & 63]
            crop = im.crop((ax, ay, ax + w, ay + hh))
            paste_clip(crop, x - ox, y - oy)
        elif ty == 1:
            for i in range(count):
                dx, dy, sp = subs[(so + i) * 3:(so + i) * 3 + 3]
                draw_map(x + dx, y + dy, sp, depth + 1)
        elif ty == 2:
            if trace: print('animated', mid)

def paste_clip(crop, x, y):
    # alpha composite crop clipped
    cw, ch = crop.size
    x0 = max(0, x); y0 = max(0, y); x1 = min(240, x + cw); y1 = min(320, y + ch)
    if x0 >= x1 or y0 >= y1: return
    sub = crop.crop((x0 - x, y0 - y, x1 - x, y1 - y))
    canvas.alpha_composite(sub, (x0, y0))

def coeff(c):
    return (c << 16) | (c << 8) if False else c
# title menu sim
from PIL import ImageDraw; _d=ImageDraw.Draw(canvas); _d.rectangle([0,0,119,319], fill=(0x3F,0x1A,0x01,255))
_d.rectangle([120,0,239,319], fill=(0x5E,0x26,0x01,255))
draw_map(0,0,4); draw_map(0,0,74); draw_map(0,0,75); draw_map(0,320,3)
# title branch panel
b3 = extras[exts[332-326][0][5] + 0]
b4 = extras[exts[332-326][0][5] + 1]
i22 = (b3 >> 16) if b3 < 0x80000000 else ((b3 - 0x100000000) >> 16)
s = b3 & 0xFFFF; s = s if s < 32768 else s - 65536
i23 = (b4 >> 16) if b4 < 0x80000000 else ((b4 - 0x100000000) >> 16)
b4s = b4 & 0xFFFF; b4s = b4s if b4s < 32768 else b4s - 65536
print('b3,b4', hex(b3 & 0xFFFFFFFF), hex(b4 & 0xFFFFFFFF), i22, s, i23, b4s)
draw_rect = Image.new('RGBA', (180, 298), (0x64,0x43,0x30,255))
paste_clip(draw_rect, 49, 4)
draw_map(120, 160, 332)
canvas.convert('RGB').save('analysis/ref_title.png')
# also render map332 alone on gray
canvas2 = Image.new('RGBA',(240,320),(128,128,128,255)); canvas = canvas2
draw_map(120,160,332)
canvas.convert('RGB').save('analysis/ref_332.png')
print('done')
