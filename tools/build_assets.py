import os, struct, json, shutil, sys
from PIL import Image

JAR = 'analysis/jar'
OUT = 'nitrofs'
os.makedirs(OUT, exist_ok=True)
os.makedirs(os.path.join(OUT, 'levels'), exist_ok=True)
os.makedirs('source_gen', exist_ok=True)

# --- Parse resource table 'a' ---
d = open(f'{JAR}/a', 'rb').read()
pos = 0

def u16():
    global pos
    v = struct.unpack_from('>H', d, pos)[0]
    pos += 2
    return v

def i32():
    global pos
    v = struct.unpack_from('>i', d, pos)[0]
    pos += 4
    return v

def utf():
    global pos
    n = u16()
    s = d[pos:pos+n].decode('utf-8', 'replace')
    pos += n
    return s

n = u16()
infos = []
for i in range(n):
    infos.append((utf(), i32(), i32()))
nb = u16()
batches = []
for i in range(nb):
    t = d[pos]; pos += 1
    sc = d[pos]; pos += 1
    m = u16()
    s = [u16() for _ in range(sc)]
    batches.append((t, m, s))

# --- Raw resources to NitroFS ---
shutil.copyfile(f'{JAR}/b', f'{OUT}/gfx.bin')
shutil.copyfile(f'{JAR}/be', f'{OUT}/layouts.bin')

level_files = []
for bi, (t, m, s) in enumerate(batches):
    if t == 8:
        name, off, ln = infos[m]
        fn = f'level_{len(level_files):02d}.rlef'
        data = open(f'{JAR}/{name}', 'rb').read()[off:off+ln]
        open(f'{OUT}/levels/{fn}', 'wb').write(data)
        level_files.append((name, off, ln, fn))
print('levels:', [x[3] for x in level_files])

# --- Parse graphics master libraries to map image IDs ---
gfx = open(f'{JAR}/b', 'rb').read()

class R:
    def __init__(self, data, p=0, end=None):
        self.d = data; self.p = p; self.end = end
    def u8(self):
        v = self.d[self.p]; self.p += 1; return v
    def s8(self):
        v = struct.unpack_from('>b', self.d, self.p)[0]; self.p += 1; return v
    def u16(self):
        v = struct.unpack_from('>H', self.d, self.p)[0]; self.p += 2; return v
    def s16(self):
        v = struct.unpack_from('>h', self.d, self.p)[0]; self.p += 2; return v
    def s32(self):
        v = struct.unpack_from('>i', self.d, self.p)[0]; self.p += 4; return v

image_files = {}
libs = []
for bi, (t, m, s) in enumerate(batches):
    if t != 2:
        continue
    name, off, ln = infos[m]
    r = R(gfx, off, off + ln)
    imgcount = r.u8(); base = r.s16(); scount = r.s16(); sbytes = r.s16(); mcount = r.s16()
    sprites = []
    for i in range(scount):
        sid = r.s16(); rel = r.s16() + 4
        sprites.append((sid, rel))
    maps = []
    r.p = off + 9 + 4 * scount + sbytes
    for i in range(mcount):
        mid = r.u16()
        w, h, ox, oy, ax, ay, iid = struct.unpack_from('>bbbbbbb', gfx, r.p)
        r.p += 7
        maps.append({'id': mid, 'w': w & 255, 'h': h & 255, 'ox': ox, 'oy': oy,
                     'ax': ax & 255, 'ay': ay & 255, 'img': iid & 255})
    libs.append({'batch': bi, 'base': base, 'imgcount': imgcount, 'sprites': scount,
                 'sbytes': sbytes, 'maps': maps, 'subs': [infos[x][0] for x in s]})
    for si, subid in enumerate(s):
        image_files[base + si] = infos[subid][0]

print('images:', len(image_files), sorted(image_files.items()))

# --- Convert images to RGB555 (DS native BGR555) + optional alpha ---
img_dat = bytearray()
hdrs = []
for iid in range(46):
    fn = image_files[iid]
    im = Image.open(f'{JAR}/{fn}').convert('RGBA')
    w, h = im.size
    px = list(im.getdata())
    partial = any(p[3] not in (0, 255) for p in px)
    flags = 1 if partial else 0
    while len(img_dat) % 4 != 0:
        img_dat.append(0)
    off = len(img_dat)
    for r_, g_, b_, a_ in px:
        c = (r_ >> 3) | ((g_ >> 3) << 5) | ((b_ >> 3) << 10)
        if a_ > 0:
            c |= 0x8000
        img_dat += struct.pack('<H', c)
    alphaoff = 0
    if partial:
        while len(img_dat) % 4 != 0:
            img_dat.append(0)
        alphaoff = len(img_dat)
        img_dat += bytes(p[3] for p in px)
    hdrs.append((w, h, flags, off, alphaoff))

with open(f'{OUT}/images.bin', 'wb') as f:
    f.write(struct.pack('<I', 46))
    for w, h, fl, off, aoff in hdrs:
        f.write(struct.pack('<HHBBHII', w, h, fl, 0, 0, off, aoff))
    f.write(img_dat)
print('images.bin size', os.path.getsize(f'{OUT}/images.bin'))
json.dump({'libs': libs, 'images': hdrs}, open('analysis/gfx_parsed.json', 'w'), indent=1)

# --- Messages ---
# 2.0.25 lang file raw index order, mapped to 2.0.3-style constants used by named source
mapping = [1,47,48,45,43,46,44,55,8,72,73,74,0,87,79,78,80,77,76,9,12,54,7,53,52,5,89,88,
           56,75,91,90,71,67,66,59,65,64,63,62,58,61,60,70,69,57,68,6,11,10,86,85,83,84,50,
           82,81,51,49,41,40,39,42,38,37,36,35,34,33,27,26,25,24,23,22,21,20,19,18,17,16,15,
           14,13,32,31,30,29,28,4,3,2]
ld = open(f'{JAR}/lang.en-US', 'rb').read()

def rawmsg(idx):
    off = struct.unpack_from('>H', ld, 2 * idx)[0]
    ln = struct.unpack_from('>H', ld, off)[0]
    return ld[off+2:off+2+ln].decode('utf-8')

msgs = []
for k in range(91):
    mi = k if k < 12 else k + 1
    msgs.append(rawmsg(mapping[mi]))

for k in [0, 3, 7, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 49, 55, 57, 88, 89, 90]:
    print('msg', k, repr(msgs[k][:60]))

def normalize_text(s):
    repl = {
        '\u2018': "'", '\u2019': "'", '\u201a': "'", '\u201b': "'",
        '\u201c': '"', '\u201d': '"', '\u201e': '"', '\u201f': '"',
        '\u2013': '-', '\u2014': '-', '\u2026': '...', '\u00a0': ' ',
        '\u200f': '', '\u200e': '', '\ufeff': '',
    }
    out = ''
    for ch in s:
        if ch in repl:
            out += repl[ch]
        elif ord(ch) < 128:
            out += ch
        elif ch == '\u00e9' or ch == '\u00e8': out += 'e'
        elif ch == '\u00e1' or ch == '\u00e0': out += 'a'
        elif ch == '\u00f6': out += 'o'
        elif ch == '\u00fc': out += 'u'
        else: out += '?'
    return out

def cesc(s):
    s = normalize_text(s)
    out = ''
    for ch in s:
        if ch == '\\': out += '\\\\'
        elif ch == '"': out += '\\"'
        elif ch == '\n': out += '\\n'
        elif ch == '\r': pass
        elif ord(ch) < 128: out += ch
        else:
            for b in ch.encode('utf-8'):
                out += '\\%03o' % b
    return '"' + out + '"'

raw_to_id = [-1] * 92
script_raw = []
for k in range(92):
    raw = mapping[k]
    script_raw.append(raw)
    if k < 12:
        msg_id = k
    elif k == 12:
        msg_id = -1  # UI_MORE_GAMES not present in HelloOO7 numeric table
    else:
        msg_id = k - 1
    if 0 <= msg_id < 91:
        raw_to_id[raw] = msg_id

with open('source_gen/messages.h', 'w', encoding='ascii') as f:
    f.write('// Auto-generated from lang.en-US (2.0.25)\n#pragma once\n')
    f.write('static const char* const MESSAGES[91] = {\n')
    for m in msgs:
        f.write('    ' + cesc(m) + ',\n')
    f.write('};\n')
    f.write('static const short SCRIPT_MSG_RAW[92] = {\n    ' + ', '.join(str(x) for x in script_raw) + '\n};\n')
    f.write('static const signed char RAW_MSG_TO_ID[92] = {\n    ' + ', '.join(str(x) for x in raw_to_id) + '\n};\n')
print('done')
