import re, struct
h = open('source_gen/gfx_tables.h').read()
m = re.search(r'EXT_SPRITES\[214\] = \{(.*?)\n\};', h, re.S)
lines = [l.strip() for l in m.group(1).strip().split('\n')]
print('sprite lines', len(lines))
for idx in [331 - 326, 332 - 326]:
    l = lines[idx]
    print('sprite', 326 + idx, l)
    nums = re.search(r'\{([^}]*)\}\}', l)
    ps = [int(x) for x in nums.group(1).split(',')]
    head = [int(x) for x in l[1:l.index('{', 1)].strip(',').split(',')]
    # head: type,is16,count,extraCount,subOff,extraOff,frameOff
    ty, is16, cnt, ec, so, eo, fo = head
    print('  head', head)
    ms = re.search(r'EXT_SUBS\[\] = \{(.*?)\};', h, re.S)
    vals = [int(x) for x in re.findall(r'-?\d+', ms.group(1))]
    subs = [(vals[(so + i) * 3], vals[(so + i) * 3 + 1], vals[(so + i) * 3 + 2]) for i in range(cnt)]
    print('  subs', subs)
    maps = [s[2] for s in subs]
    mm = re.search(r'IMG_MAPS\[326\] = \{(.*?)\n\};', h, re.S)
    md = [tuple(int(x) for x in l.strip().strip('{},').split(',')) for l in mm.group(1).strip().split('\n')]
    for s in subs:
        if 0 <= s[2] < 326:
            print('   sub', s, 'map', md[s[2]])
        else:
            print('   sub', s, 'extmap')
d = open('nitrofs/images.bin', 'rb').read()
cnt = struct.unpack_from('<I', d, 0)[0]
base = 4 + cnt * 16
w, hh, fl, p1, p2, po, ao = struct.unpack_from('<HHBBHII', d, 4 + 17 * 16)
al = d[base + ao:base + ao + w * hh]
import collections
c = collections.Counter(al)
nz = sum(1 for a in al if a == 255)
print('image17 alpha hist: zero', c[0], '255', c[255], 'partial', len(al) - c[0] - c[255], 'total', len(al))
