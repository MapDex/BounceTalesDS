import struct

class Reader:
    def __init__(self, data, pos):
        self.d = data; self.p = pos
    def u8(self):
        v = self.d[self.p]; self.p += 1; return v
    def s8(self):
        v = struct.unpack_from('>b', self.d, self.p)[0]; self.p += 1; return v
    def s16(self):
        v = struct.unpack_from('>h', self.d, self.p)[0]; self.p += 2; return v
    def u16(self):
        v = struct.unpack_from('>H', self.d, self.p)[0]; self.p += 2; return v

JAR = 'analysis/jar'
d = open(f'{JAR}/a', 'rb').read()
pos = 0
def ru16():
    global pos
    v = struct.unpack_from('>H', d, pos)[0]; pos += 2; return v
def ri32():
    global pos
    v = struct.unpack_from('>i', d, pos)[0]; pos += 4; return v
def rutf():
    global pos
    n = ru16(); s = d[pos:pos+n].decode('utf-8', 'replace'); pos += n; return s
n = ru16(); infos = []
for i in range(n): infos.append((rutf(), ri32(), ri32()))
nb = ru16(); batches = []
for i in range(nb):
    t = d[pos]; pos += 1
    sc = d[pos]; pos += 1
    m = ru16(); s = [ru16() for _ in range(sc)]
    batches.append((t, m, s))

gfx = open(f'{JAR}/b', 'rb').read()
maps = [None] * 326
ext = [None] * 214
types = {}
for bi, (t, m, subs) in enumerate(batches):
    if t != 2: continue
    name, off, ln = infos[m]
    p = off
    imgcount = gfx[p]; p += 1
    base = struct.unpack_from('>h', gfx, p)[0]; p += 2
    scount = struct.unpack_from('>h', gfx, p)[0]; p += 2
    sbytes = struct.unpack_from('>h', gfx, p)[0]; p += 2
    mcount = struct.unpack_from('>h', gfx, p)[0]; p += 2
    entries = []
    for i in range(scount):
        sid = struct.unpack_from('>h', gfx, p)[0]
        rel = struct.unpack_from('>h', gfx, p+2)[0]
        p += 4
        entries.append((sid, rel))
    basep = off + 9 + 4 * scount
    rel_sorted = sorted(r for _, r in entries)
    for idx, (sid, rel) in enumerate(entries):
        if not (326 <= sid < 540):
            raise Exception(f'bad sprite id {sid} lib {bi}')
        nxt = sbytes
        for r in rel_sorted:
            if r > rel:
                nxt = r; break
        q = basep + rel
        flags = gfx[q]
        ty = flags & 3; is16 = (flags & 4) != 0
        types[ty] = types.get(ty, 0) + 1
        r = Reader(gfx, q + 1)
        info = {'type': ty, 'is16': is16}
        if ty == 0:
            if is16:
                vals = [r.u16(), r.u16(), r.s16(), r.s16(), r.u16(), r.u16(), r.s16()]
            else:
                vals = [r.u8(), r.u8(), r.s8(), r.s8(), r.u8(), r.u8(), r.s8()]
            info['params'] = vals
        elif ty == 1:
            if is16:
                u1, u2, u3, u4 = r.s16(), r.s16(), r.s16(), r.s16()
                cnt = r.u16()
                subs_list = [(r.s16(), r.s16(), r.s16()) for _ in range(cnt)]
            else:
                u1, u2, u3, u4 = r.s8(), r.s8(), r.s8(), r.s8()
                cnt = r.u16()
                subs_list = [(r.s8(), r.s8(), r.s8()) for _ in range(cnt)]
            extras = []
            while r.p + (4 if is16 else 2) <= basep + nxt:
                if is16:
                    a, b = r.s16(), r.s16()
                else:
                    a, b = r.s8(), r.s8()
                extras.append((a, b))
            info['params'] = [u1, u2, u3, u4, cnt]
            info['subs'] = subs_list
            info['extras'] = extras
        elif ty == 2:
            cnt = r.u16()
            info['params'] = [cnt]
            info['frames'] = [r.u16() for _ in range(cnt)]
        else:
            raise Exception(f'unknown sprite type {ty} sid {sid} lib {bi}')
        ext[sid - 326] = info
    mp = off + 9 + 4 * scount + sbytes
    for i in range(mcount):
        mid = struct.unpack_from('>H', gfx, mp)[0]
        w, h, ox, oy, ax, ay, iid = struct.unpack_from('>bbbbbbb', gfx, mp + 2)
        mp += 9
        if maps[mid] is not None: raise Exception(f'dup map {mid}')
        maps[mid] = (w & 255, h & 255, ox, oy, ax & 255, ay & 255, iid & 255)

assert all(m is not None for m in maps)
assert all(e is not None for e in ext), [i + 326 for i, e in enumerate(ext) if e is None]
print('ext types', types, 'subs', sum(len(e.get('subs', [])) for e in ext),
      'frames', sum(len(e.get('frames', [])) for e in ext),
      'extras', sum(len(e.get('extras', [])) for e in ext))

lines = []
lines.append('// Auto-generated graphics metadata from 2.0.25 JAR')
lines.append('#pragma once')
lines.append('#include <stdint.h>')
lines.append('struct ImgMapDef { uint8_t w, h; int8_t ox, oy; uint8_t ax, ay, img; };')
lines.append('struct ExtSpriteDef { uint8_t type; uint8_t is16; uint16_t count; uint16_t extraCount; uint16_t subOff; uint16_t extraOff; uint16_t frameOff; int16_t params[7]; };')
lines.append('static const ImgMapDef IMG_MAPS[326] = {')
for w, h, ox, oy, ax, ay, iid in maps:
    lines.append(f'    {{{w},{h},{ox},{oy},{ax},{ay},{iid}}},')
lines.append('};')

subs_flat = []; extras_flat = []; frames_flat = []; ext_defs = []
for e in ext:
    ty = e['type']; is16 = 1 if e['is16'] else 0
    params = [0] * 7
    subOff = extraOff = frameOff = 0; count = 0; extraCount = 0
    if ty == 0:
        params = e['params']
    elif ty == 1:
        params = e['params'] + [0, 0]
        subOff = len(subs_flat); extraOff = len(extras_flat); count = params[4]; extraCount = len(e['extras'])
        for dx, dy, sp in e['subs']:
            subs_flat.append((dx, dy, sp))
        for a, b in e['extras']:
            extras_flat.append(((a & 0xFFFF) << 16) | (b & 0xFFFF))
    elif ty == 2:
        params = [e['params'][0], 0, 0, 0, 0, 0, 0]
        count = e['params'][0]
        frameOff = len(frames_flat)
        frames_flat.extend(e['frames'])
    ext_defs.append((ty, is16, count, extraCount, subOff, extraOff, frameOff, params))

lines.append(f'#define EXT_SUB_COUNT {len(subs_flat)}')
lines.append(f'#define EXT_EXTRA_COUNT {len(extras_flat)}')
lines.append(f'#define EXT_FRAME_COUNT {len(frames_flat)}')
lines.append('static const ExtSpriteDef EXT_SPRITES[214] = {')
for ty, is16, count, ec, so, eo, fo, params in ext_defs:
    ps = ','.join(str(p) for p in params)
    lines.append(f'    {{{ty},{is16},{count},{ec},{so},{eo},{fo},{{{ps}}}}},')
lines.append('};')
lines.append('static const int16_t EXT_SUBS[] = {')
for (dx, dy, sp) in subs_flat:
    lines.append(f'    {dx},{dy},{sp},')
lines.append('};')
lines.append('static const uint32_t EXT_EXTRAS[] = {')
for v in extras_flat: lines.append(f'    0x{v:08X}u,')
if not extras_flat: lines.append('    0u,')
lines.append('};')
lines.append('static const uint16_t EXT_FRAMES[] = {')
for v in frames_flat: lines.append(f'    {v},')
if not frames_flat: lines.append('    0,')
lines.append('};')
open('source_gen/gfx_tables.h', 'w', encoding='ascii').write('\n'.join(lines) + '\n')
print('wrote gfx_tables.h')
