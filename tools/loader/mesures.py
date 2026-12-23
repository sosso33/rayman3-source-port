"""Mesures sans types : part des pointeurs, cibles, zones sans pointeurs (données brutes), somme de contrôle.
EN: Measurements without types: share of pointers, targets, areas without pointers (raw data), checksum."""
import sys, struct, os
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
M=R3ENV + "/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
def go(rel):
    lv=open(os.path.join(M,rel+'.lvl'),'rb').read(); pt=open(os.path.join(M,rel+'.ptr'),'rb').read()
    a=lv[4:]; n=struct.unpack('>I',pt[:4])[0]
    ents=[struct.unpack_from('>II',pt,4+8*i) for i in range(n)]
    offs=sorted(o for _,o in ents)
    tg=sorted(set(struct.unpack_from('>I',a,o)[0] for t,o in ents if t==(0 if rel=='fix' else 1)))
    mis=sum(1 for x in tg if x&3)
    # régions sans pointeur ni cible (≥ 256 octets)
    # EN: regions with neither pointer nor target (≥ 256 bytes)
    marks=sorted(set(offs)|set(tg))
    big=0; prev=0
    for m in marks+[len(a)]:
        if m-prev>=256: big+=m-prev
        prev=m
    words=len(a)//4
    s=sum(struct.unpack('>%dI'%words,a[:4*words]))&0xffffffff
    for b in a[4*words:]: s=(s+b)&0xffffffff
    zeros=sum(1 for i in range(0,4*words,4) if a[i:i+4]==b'\0\0\0\0')
    print(f'{rel}: {len(a)} o, {n} pointeurs ({100*4*n/len(a):.1f} % des octets), cibles distinctes dans la zone {len(tg)} (non alignées sur 4 : {mis}),'
          f' octets en plages ≥256 o sans pointeur ni cible {big} ({100*big/len(a):.0f} %), mots nuls {100*zeros/words:.0f} %, somme gros-boutiste {s:#010x}')
    return a
for r in sys.argv[1:]: a=go(r)
