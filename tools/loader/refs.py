"""Mots de la mémoire hors des zones qui désignent une zone chargée (le code garde des pointeurs vers la zone).
EN: Words of memory outside the areas that point to a loaded area (the code keeps pointers to the area)."""
import sys, struct, bisect, collections
sys.path.insert(0,'.')
from snapmem import Mem, PAGE
from relog import zones
m=Mem(sys.argv[1]); B,E=zones(m)
Z=[(B[z],E[z],z) for z in range(6) if B[z]]
d=m.data
def zone_of(v):
    for b,e,z in Z:
        if b<=v<e: return z,v-b
    return None
# régions : données du fragment (taille approx 0x300000), le reste = tas/pile
# EN: regions: fragment data (approx size 0x300000), the rest = heap/stack
cnt=collections.Counter(); targets=collections.defaultdict(set); where=collections.Counter()
for a in sorted(m.pages):
    if any(b<=a<e for b,e,z in Z): continue
    pg=m.page(a)
    ws=struct.unpack('>1024I',pg)
    for i,v in enumerate(ws):
        r=zone_of(v)
        if r:
            z,o=r
            if o&3: continue
            reg='données' if d<=a<d+0x300000 else ('pile' if a>=0xb0000000 else 'tas')
            cnt[(z,reg)]+=1; targets[z].add(o)
for k,v in sorted(cnt.items()): print('zone',k[0],k[1],v)
for z in targets: print('zone',z,'cibles distinctes',len(targets[z]))
import pickle; pickle.dump(dict(targets),open('refs_targets.pkl','wb'))
