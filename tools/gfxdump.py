import re, struct
h = open('source_gen/gfx_tables.h').read()
m = re.search(r'IMG_MAPS\[326\] = \{(.*?)\n\};', h, re.S)
maps = [tuple(int(x) for x in l.strip().strip('{},').split(',')) for l in m.group(1).strip().split('\n')]
print('map sample', maps[0])
for i in [4, 74, 75, 3, 102, 103, 17, 28, 331, 332]:
    if i < len(maps):
        print('map', i, maps[i])
d = open('nitrofs/images.bin', 'rb').read()
cnt = struct.unpack_from('<I', d, 0)[0]
for i in range(cnt):
    w, hh, fl, p1, p2, po, ao = struct.unpack_from('<HHBBHII', d, 4 + i * 16)
    print('img', i, w, hh, 'alpha' if fl & 1 else 'opaque')
for name in ['EXT_SPRITES', 'EXT_ANIMS', 'EXT_ANIM_FRAMES']:
    m3 = re.search(r'%s\[\d+\] = \{(.*?)\n\};' % name, h, re.S)
    if m3:
        sp = [l.strip() for l in m3.group(1).strip().split('\n')]
        if name == 'EXT_SPRITES':
            print(name, len(sp), '332:', sp[332], '331:', sp[331])
        else:
            print(name, len(sp), sp[:3])
