import re
h = open('source_gen/gfx_tables.h').read()
mm = re.search(r'IMG_MAPS\[326\] = \{(.*?)\n\};', h, re.S)
md = [tuple(int(x) for x in l.strip().strip('{},').split(',')) for l in mm.group(1).strip().split('\n')]
ms = re.search(r'EXT_SPRITES\[214\] = \{(.*?)\n\};', h, re.S)
sl = [l.strip() for l in ms.group(1).strip().split('\n')]

def show(mid):
    if mid < 326:
        m = md[mid]
        print('map', mid, 'w,h,ox,oy,ax,ay,img=', m, 'imgAlpha?' , m[6] in (2, 17, 39))
    else:
        l = sl[mid - 326]
        nums = re.search(r'\{([^{}]*)\}\}', l).group(1)
        ps = [int(x) for x in nums.split(',')]
        head = [int(x) for x in l[1:l.index('{', 1)].strip(',').split(',')]
        print('ext', mid, 'head', head[:4], 'params', ps)

for mid in [388, 251, 252, 159, 160, 161, 373, 352, 113]:
    show(mid)
# count maps by image
from collections import Counter
c = Counter(m[6] for m in md)
print('maps using alpha imgs 2,17,39:', {k: [i for i, m in enumerate(md) if m[6] == k] for k in (2, 17, 39)})
