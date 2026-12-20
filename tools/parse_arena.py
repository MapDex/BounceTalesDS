import struct, sys
TARGET = int(sys.argv[2], 0) if len(sys.argv) > 2 else 0x8520
path = sys.argv[1] if len(sys.argv) > 1 else 'nitrofs/levels/level_01.rlef'
used = 0
allocs = []
def alloc(sz, label):
    global used
    sz = (max(sz, 1) + 15) & ~15
    start = used
    used += sz
    allocs.append((start, used, label))
    return start

def parse_file(path):
    b = open(path, 'rb').read()
    def s16(pos): return struct.unpack_from('>h', b, pos)[0]
    def s32(pos): return struct.unpack_from('>i', b, pos)[0]
    def u8(pos): return b[pos]
    def base_pos(pos):
        pos += 4; tf = u8(pos); pos += 1
        if (tf & 7) == 7: pos += 24
        else:
            if tf & 1: pos += 4
            if tf & 2: pos += 4
            if tf & 4: pos += 8
        return pos + 4
    objCount = s16(8); evCount = s16(12)
    return b, objCount, evCount, s16, s32, u8, base_pos

# cannon level
cb, cobj, cev, cs16, cs32, cu8, cbase = parse_file('nitrofs/levels/level_15.rlef')
cannonModelMax = cobj
alloc(4 * cannonModelMax, 'cannonModels')
pos = 15; key = cb[14]
while key != 127:
    dataLen = cs16(pos); after = pos + 2
    base = cbase(after)
    if key == 4:
        alloc(236, 'cannonGeomObj')
        vc = cs16(base) + 1; fc = cs16(base + 2)
        alloc(4 * vc, 'geom.x'); alloc(4 * vc, 'geom.y'); alloc(4 * vc, 'geom.xt'); alloc(4 * vc, 'geom.yt'); alloc(2 * fc, 'geom.idx')
    nxt = after + dataLen
    key = cb[nxt]; pos = nxt + 1

b, objCount, evCount, s16, s32, u8, base_pos = parse_file(path)
alloc(4 * objCount, 'levelObjects')
alloc(4 * evCount, 'events')
objID = 0
pos = 15; key = b[14]
while key != 127:
    dataLen = s16(pos); after = pos + 2
    base = base_pos(after)
    sizes = {4: 236, 6: 244, 8: 804, 9: 220, 10: 280, 11: 232, 12: 224, 13: 200, 14: 804, 15: 252}
    objOff = alloc(sizes.get(key, 200), 'obj%d_key%d' % (objID, key))
    if key in (8, 14, 15):
        print('SPECIAL obj', objID, 'key', key, 'at', hex(objOff))
    if key == 9:
        cnt = u8(base)
        for nm in ('x', 'y', 'img', 'act'):
            off = alloc(2 * cnt, 'obj%d_sprite_%s' % (objID, nm))
            if nm == 'act':
                print('Sprite obj', objID, 'at', hex(objOff), 'count', cnt, 'actionImageIDs offset', hex(off))
    elif key == 4:
        vc = s16(base) + 1; fc = s16(base + 2)
        alloc(4 * vc, 'geom.x'); alloc(4 * vc, 'geom.y'); alloc(4 * vc, 'geom.xt'); alloc(4 * vc, 'geom.yt'); alloc(2 * fc, 'geom.idx')
    elif key == 10:
        # water parse
        d = base
        areaMinX = s16(d); areaMaxY = s16(d + 2); areaMaxX = s16(d + 4); areaMinY = s16(d + 6)
        gyt = u8(d + 8); gxr = u8(d + 9); gyb = u8(d + 10); gxl = u8(d + 11)
        p = d + 13
        cHi = u8(p); cMid = u8(p + 1); red = u8(p + 2)
        color = 0x44000000 | (cHi << 16) | (cMid << 8) | red
        region = 1 if red == 16 else 0
        if color != 0x44000000: color = 0x441111EE
        areaWidth = struct.unpack_from('>h', b, d + 4)[0] - struct.unpack_from('>h', b, d)[0]
        areaWidth = (areaWidth + 0x8000) % 0x10000 - 0x8000
        print('WATER obj', objID, 'minx', areaMinX, 'maxx', areaMaxX, 'w', areaWidth, 'red', red, 'cHi', cHi, 'cMid', cMid, 'color', hex(color), 'region', region)
        if color != 0x44000000 and region == 0:
            maxSplashVerts = max(2, (areaWidth * 50) // 100)
            alloc(maxSplashVerts, 'splashY')
            maxSplashXCount = maxSplashVerts // 20
            splashLimit = (maxSplashXCount << 1) + 2
            alloc(4 * splashLimit, 'splashInt'); alloc(4 * splashLimit, 'splashSpread')
            alloc(splashLimit, 'splashDir'); alloc(splashLimit, 'splashPerm')
            alloc(4 * splashLimit, 'splashSpeeds'); alloc(4 * splashLimit, 'splashXPos')
    elif key == 6:
        ep = base + 8
        ec = u8(ep + 5)
        n = ec if ec > 0 else 0
        alloc(4 * max(n, 1), 'ev%d.ptr' % objID)
        alloc(4 * max(n, 1), 'ev%d.len' % objID)
        q = ep + 6
        for i in range(n):
            cc = u8(q); q += 1
            alloc(cc, 'ev%d.cmd%d' % (objID, i)); q += cc
    elif key == 15:
        # enemy readData may alloc? check source: probably no
        pass
    nxt = after + dataLen
    key = b[nxt]; pos = nxt + 1
    objID += 1

print('total before post', hex(used))
alloc(200, 'deadEgg')
alloc(4 * 1000, 'tmpQuadXS')  # maxVertices unknown; placeholder not exact
print('last alloc start', hex(allocs[-1][0]))
# find allocation containing target
for a, c, label in allocs:
    if a <= TARGET < c:
        print('TARGET', hex(TARGET), 'in', label, hex(a), hex(c))
print('total approx', hex(used))
# print allocs around target
for a, c, label in allocs:
    if a > TARGET - 0x400 and a < TARGET + 0x400:
        print(hex(a), hex(c), label)
import os
if os.environ.get('ARENA_DUMP'):
    keys = os.environ['ARENA_DUMP'].split(',')
    for a, c, label in allocs:
        if any(k in label for k in keys):
            print('DUMP', hex(a), hex(c), label)
