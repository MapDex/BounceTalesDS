import re
p = 'source/gfx.cpp'
s = open(p, encoding='utf-8').read()
# remove profiler header block
s = re.sub(r"// Profiling hooks \(temporary\).*?struct ProfScope \{.*?\};\n\n", "", s, flags=re.S)
# remove profiling lines
lines = s.split('\n')
out = []
for l in lines:
    ls = l.strip()
    if re.match(r"ProfScope _ps\(\d+\);", ls):
        continue
    if re.match(r"gDbgCount\[[^\]]+\]\s*(\+=|\+\+|=[^=])", ls):
        continue
    if re.match(r"gPaintProf\[[^\]]+\]\s*(\+=|\+\+|=[^=])", ls):
        continue
    if ls.startswith('uint32_t polySetupT0 = profRead();'):
        continue
    if ls == 'gPolyFallback++;':
        continue
    out.append(l)
s = '\n'.join(out)
# clean fallback else branch: remove any leftover empty if lines are fine
open(p, 'w', encoding='utf-8').write(s)
for pat in ['ProfScope', 'profRead', 'gDbgCount', 'gPaintProf', 'gPolyFallback', 'polySetupT0']:
    print(pat, s.count(pat))
