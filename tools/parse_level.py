import struct, sys
path = sys.argv[1] if len(sys.argv) > 1 else 'nitrofs/levels/level_01.rlef'
b = open(path, 'rb').read()
def s16(pos): return struct.unpack_from('>h', b, pos)[0]
def s32(pos): return struct.unpack_from('>i', b, pos)[0]
def u8(pos): return b[pos]
def base_pos(pos):
    parent = s16(pos); prev = s16(pos+2); pos += 4
    tf = u8(pos); pos += 1
    if (tf & 7) == 7:
        pos += 24
    else:
        if tf & 1: pos += 4
        if tf & 2: pos += 4
        if tf & 4: pos += 8
    flags = s32(pos); pos += 4
    return pos
def dec_shorts(pos, count, base, bits):
    bitbuf = 0; bufidx = 0; index = 0; out = []
    bit = 1 << (bits - 1); mask = (1 << bits) - 1
    while index < count:
        bitbuf |= b[pos] << bufidx; pos += 1; bufidx += 8
        bitbuf &= (1 << bufidx) - 1
        while bits <= bufidx:
            res = bitbuf & mask
            if res & bit: res |= ~mask
            if res & 0x8000: res -= 0x10000
            out.append(res + base); index += 1
            bufidx -= bits; bitbuf >>= bits
    return pos, out
objCount = s16(8); evCount = s16(12)
print('objects', objCount, 'events', evCount, 'header14', u8(14))
pos = 15; key = b[14]; objID = 0; objs = {}
while key != 127:
    dataLen = s16(pos); after = pos + 2
    p = base_pos(after)
    info = {'key': key, 'id': objID}
    if key == 9:
        cnt = u8(p); p += 1
        bitSize = u8(p); p += 1; bx = s16(p); by = s16(p+2); p += 4
        if bitSize > 0:
            p, xs = dec_shorts(p, cnt, bx, bitSize)
            p, ys = dec_shorts(p, cnt, by, bitSize)
        else:
            xs = [bx]*cnt; ys = [by]*cnt
        p, imgs = dec_shorts(p, cnt, 0, 16)
        info.update({'type': 'sprite', 'cnt': cnt, 'images': imgs, 'pos': (bx, by)})
    elif key == 6:
        epos = p + 8
        state = u8(epos); leave = u8(epos+1); rep = u8(epos+2); trig = s16(epos+3); ec = u8(epos+5); p = epos + 6
        cmds = []
        for i in range(ec):
            cc = u8(p); p += 1
            cmds.append(list(b[p:p+cc])); p += cc
        info.update({'type': 'event', 'state': state, 'leave': leave, 'trig': trig, 'ec': ec, 'cmds': cmds})
    else:
        info['type'] = {4:'geom',8:'bounce',10:'water',11:'cannon',12:'tramp',15:'enemy'}.get(key, 'other%d' % key)
    objs[objID] = info
    objID += 1
    nxt = after + dataLen
    key = b[nxt]; pos = nxt + 1
for oid, o in objs.items():
    if oid in (72, 73, 122, 125):
        print('OBJINFO', oid, o)
    if o['type'] == 'sprite':
        if len(o['images']) >= 2:
            print('MULTI', oid, 'count', len(o['images']), 'images', o['images'])
        hit = [im for im in o['images'] if im in (118,334,342)]
        if hit:
            print('SPRITE', oid, 'images', o['images'], 'HIT', hit)
    if o['type'] == 'event':
        print('EVALL', oid, 'state', o['state'], 'leave', o['leave'], 'trig', o['trig'])
        for ci, cmd in enumerate(o['cmds']):
            print('  cmd', ci, 'len', len(cmd), 'hex', bytes(cmd).hex())
            if cmd[0] == 1:  # OBJ_ANIMATE
                tid = struct.unpack_from('>h', bytes(cmd), 1)[0]
                print('EVENT', oid, 'state', o['state'], 'trig', o['trig'], 'cmd', ci, 'ANIMATE target', tid, 'target info', objs.get(tid))
print('all types counts:')
from collections import Counter
print(Counter(o['type'] for o in objs.values()))
if len(sys.argv) > 2 and sys.argv[2] == '--all':
    for oid in sorted(objs):
        o = objs[oid]
        if o['type'] == 'sprite':
            print('ALL', oid, 'sprite count', o['cnt'], 'images', o['images'], 'pos', o['pos'])
        else:
            print('ALL', oid, o['type'])
