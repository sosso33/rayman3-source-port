"""Globales de l'original (section de données) qui désignent une zone chargée, dans un instantané.
EN: Globals of the original (data section) that point to a loaded area, in a snapshot."""
import os, sys, struct, glob, bisect, collections
sys.path.insert(0,'.')
from snapmem import Mem
from relog import zones
m=Mem(sys.argv[1]); B,E=zones(m); d=m.data
G=[]
for f in glob.glob(os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../src/*/globals.tsv'))):
    for line in open(f):
        p=line.rstrip('\n').split('\t')
        if len(p)>=3 and p[1].startswith('0x'):
            try: G.append((int(p[1],16),int(p[2],0),p[0]))
            except ValueError: pass
G.sort(); starts=[g[0] for g in G]
hits=collections.Counter(); nz=collections.Counter()
for a in range(d,d+0x300000,4):
    if not m.mapped(a): continue
    v=m.u32(a)
    for z in (0,1,3):
        if B[z] and B[z]<=v<E[z]:
            o=a-d; i=bisect.bisect_right(starts,o)-1
            name=G[i][2] if i>=0 and o<G[i][0]+max(G[i][1],4) else f'?{o:#x}'
            hits[name]+=1; nz[z]+=1
print('mots de la section de données désignant une zone :',dict(nz),'; globales distinctes :',len(hits))
for k,v in hits.most_common(40): print(f'  {v:5d} {k}')
