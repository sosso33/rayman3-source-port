import struct, sys, hashlib, json
def parse(path):
    f=open(path,'rb')
    nd,nf=struct.unpack('<II',f.read(8)); isx,isc,key=f.read(3)
    dirs=[]; ck=0
    for i in range(nd):
        l,=struct.unpack('<I',f.read(4)); s=bytearray(f.read(l))
        for j in range(l):
            if isx: s[j]^=key
            if isc: ck=(ck+s[j])&255
        dirs.append(s.decode('latin1'))
    dck=f.read(1)[0]
    files=[]
    for i in range(nf):
        di,l=struct.unpack('<iI',f.read(8)); s=bytearray(f.read(l))
        if isx:
            for j in range(l): s[j]^=key
        xk=f.read(4); cks,pos,size=struct.unpack('<III',f.read(12))
        files.append(dict(dir=dirs[di] if di>=0 else '',name=s.decode('latin1'),xor=xk.hex(),cks=cks,pos=pos,size=size))
    return dict(ndirs=nd,nfiles=nf,isxor=isx,ischk=isc,key=key,dirck=(dck,ck),dirend=f.tell(),dirs=dirs,files=files)
def content(path,e,raw=False):
    f=open(path,'rb'); f.seek(e['pos']); b=bytearray(f.read(e['size']))
    if raw: return bytes(b)
    k=bytes.fromhex(e['xor'])
    if k!=b'\0\0\0\0':
        n=len(b)//4*4
        for j in range(n): b[j]^=k[j&3]
    return bytes(b)
if __name__=='__main__':
    r=parse(sys.argv[1])
    print({k:v for k,v in r.items() if k not in('files','dirs')}, 'dirs',len(r['dirs']), r['dirs'][:5])
    for e in r['files'][:5]: print(e)
    print('maxend',max(e['pos']+e['size'] for e in r['files']))
