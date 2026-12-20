import glob, subprocess
for f in sorted(glob.glob('nitrofs/levels/*.rlef')):
    out = subprocess.run(['python', 'tools/parse_level.py', f], capture_output=True, text=True).stdout
    lines = out.splitlines()
    bad = [l for l in lines if l.startswith('EVENT') and "'type': 'sprite'" not in l]
    if bad:
        print('BAD TARGETS', f, bad[:5])
    # print SPRITE lines with images list length >1 (crude parse)
    multi = []
    for l in lines:
        if l.startswith('SPRITE'):
            try:
                imgs = eval(l.split('images ')[1].split(' HIT')[0])
                if len(imgs) > 1:
                    multi.append((len(imgs), imgs))
            except Exception:
                pass
    print(f, 'multi sprites', len(multi), multi[:5])
