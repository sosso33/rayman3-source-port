#!/usr/bin/env python3
"""status.py : avancement par module — fonctions du fragment Mac (build/functions.tsv), fonctions écrites dans
src/ (commentaire « /* 0xDÉCALAGE » avant la définition), vérifiées par difftest (build/difftest.json).

EN: status.py: progress per module — functions of the Mac fragment (build/functions.tsv), functions written in
src/ (comment "/* 0xOFFSET" before the definition), verified by difftest (build/difftest.json)."""
import glob, json, os, re
from collections import Counter
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
funcs = [l.rstrip('\n').split('\t') for l in open(os.path.join(ROOT, 'build/functions.tsv'))]
written = set()
for f in glob.glob(os.path.join(ROOT, 'src/**/*.c'), recursive=True):
    for m in re.finditer(r'/\*\s*((?:0x[0-9a-f]+[ ,]*)+)', open(f).read()):
        written |= {int(x, 16) for x in re.findall(r'0x[0-9a-f]+', m.group(1))}
dt = json.load(open(os.path.join(ROOT, 'build/difftest.json'))) if os.path.exists(os.path.join(ROOT, 'build/difftest.json')) else {}
verified = {int(k, 16) for k, v in dt.items() if v['ok']}
def module(n):
    m = re.match(r'\.?([A-Z][A-Z0-9]+)_', n)
    return m.group(1) if m else ('C++' if '__' in n and re.search(r'__\d+[A-Z]', n) else 'autre')
tot, w, v = Counter(), Counter(), Counter()
for off, size, name, _ in funcs:
    mod = module(name); o = int(off, 16)
    tot[mod] += 1; w[mod] += o in written; v[mod] += o in verified
print(f"{'module':10s} {'total':>6s} {'écrites':>8s} {'vérifiées':>10s}")
for mod, n in tot.most_common():
    if w[mod] or n >= 40:
        print(f"{mod:10s} {n:6d} {w[mod]:8d} {v[mod]:10d}")
print(f"{'TOTAL':10s} {sum(tot.values()):6d} {sum(w.values()):8d} {sum(v.values()):10d}")
