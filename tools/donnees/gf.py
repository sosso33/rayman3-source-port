import struct
def decode(b):
    fmt,w,h,bpp,lv,mk=struct.unpack('<IIIBBB',b[:15]); p=15
    size=0; ww,hh=w,h
    for i in range(max(lv,1)):
        size+=ww*hh; ww=max(ww>>1,1); hh=max(hh>>1,1)
    pal=b''
    if bpp==1: pal=b[p:p+1024]; p+=1024
    out=bytearray(size*bpp)
    for c in range(bpp):
        px=0
        while px<size:
            v=b[p]; p+=1
            if v==mk:
                val,n=b[p],b[p+1]; p+=2
                for k in range(n): out[c+bpp*(px+k)]=val
                px+=n
            else:
                out[c+bpp*px]=v; px+=1
    return dict(fmt=fmt,w=w,h=h,bpp=bpp,lv=lv,mk=mk,pal=pal,data=bytes(out),consumed=p,total=len(b))
