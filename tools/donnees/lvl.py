import os,struct
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
M=R3ENV + "/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"; P=R3ENV + "/pc/Gamedatabin"
def path(base,rel):
    p=os.path.join(base,rel)
    if os.path.exists(p): return p
    d,f=os.path.split(rel)
    for x in os.listdir(base):
        if x.lower()==d.lower(): return os.path.join(base,x,f)
    return p
def load(rel,mac):
    """rel sans extension ; rend (area bytes, nbExt, internal list[(area,off)], external list, endian char)
    EN: rel without extension; returns (area bytes, nbExt, internal list[(area,off)], external list, endian char)"""
    e='>' if mac else '<'
    base=M if mac else P
    lv=open(path(base,rel+'.lvl'),'rb').read()
    pt=open(path(base,rel+'.ptr'),'rb').read()
    nbext=struct.unpack(e+'I',lv[:4])[0]
    area=lv[4:]
    n=struct.unpack(e+'I',pt[:4])[0]
    ints=[struct.unpack(e+'II',pt[4+8*i:12+8*i]) for i in range(n)]
    o=4+8*n
    exts=[struct.unpack(e+'IIII',pt[o+16*i:o+16*i+16]) for i in range(nbext)]
    return area,nbext,ints,exts,e
def w(area,e,off): return struct.unpack(e+'I',area[off:off+4])[0]
