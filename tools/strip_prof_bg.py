import re
p = 'source/bouncegame.cpp'
s = open(p, encoding='utf-8').read()
# Remove profiling declarations and phase timing lines
s = s.replace("            extern uint32_t profRead();\n", "")
s = s.replace("            extern uint32_t gPaintProf[8];\n", "")
s = re.sub(r"^\s*uint32_t pf[01] = profRead\(\);\s*$", "", s, flags=re.M)
s = re.sub(r"^\s*pf[01] = profRead\(\); gPaintProf\[\d\] \+= pf[01] - pf[01];\s*$", "", s, flags=re.M)
s = re.sub(r"\n\s*\n(\s*for \(int bgY)", r"\n\1", s)
# Replace drawUI profiling wrapper
s = re.sub(r"        if \(drawUI != nullptr\) \{\n\s*extern uint32_t profRead\(\);\n\s*extern uint32_t gPaintProf\[8\];\n\s*uint32_t pu0 = profRead\(\);\n\s*drawUI->draw\(\);\n\s*gPaintProf\[4\] \+= profRead\(\) - pu0;\n\s*\}",
           "        if (drawUI != nullptr) drawUI->draw();", s)
open(p, 'w', encoding='utf-8').write(s)
for pat in ['profRead', 'gPaintProf', 'pf0', 'pf1', 'pu0']:
    print(pat, s.count(pat))
