import sys; sys.path.insert(0,'.')
from snapmem import Mem
m=Mem(sys.argv[1])
d=m.data
for z in range(6):
    b=m.u32(d+0x1f0550+4*z); e=m.u32(d+0x1ef998+4*z)
    print(z,hex(b),hex(e),hex(e-b) if b else '')
