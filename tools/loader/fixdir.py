"""Simule le curseur de PLD_fn_vLoadFix sur fix.lvl (zone relogée de l'instantané) : taille du répertoire lu au curseur.
EN: Simulates the cursor of PLD_fn_vLoadFix on fix.lvl (relocated area of the snapshot): size of the directory
read at the cursor."""
import sys, struct
sys.path.insert(0,'.')
from snapmem import Mem
from relog import zones
m=Mem(sys.argv[1]); B,E=zones(m); d=m.data
BI=d+0x10fa0
def bi(off): return struct.unpack('>H',m.read(BI+off,2))[0]
z=m.read(B[0],E[0]-B[0])
def L(c): return struct.unpack_from('>I',z,c)[0]
c=0x48; log=[]
def step(name,n):
    global c; log.append((name,c,n)); c+=n
step('FON_tdstGeneral',bi(0x640))
nlev=L(c); step('nb niveaux',4); ndemo=L(c); step('nb démos',4)
cs=bi(0x378)
step('noms démos',2*ndemo*cs*12); step('noms niveaux',nlev*cs*30); step('3 noms',3*cs*30)
c+=4-(c&3)
step('nb langues',4); step('langues*',4); nt=L(c); step('nb textures',4); step('textures*',4*nt); step('canaux',4*nt)
step('IPT_tdstInput',bi(0x358)); step('noms touches*',4); step('entrées debug',bi(0x350))
nobj=L(c); step('nb objets',4); step('objets*',4*nobj)
step('RND',bi(0x6b8)); nse=L(c); step('nb sons',4); step('sons*',4)
nf=z[c+1]; fs=z[c]; step('polices',2+bi(0x728)*nf)
if c&3: c+=4-(c&3)
step('textures polices*',4*fs); step('vidéos',bi(0x730)); nm=L(c); step('nb marqueurs',4); step('marqueurs',40*nm)
step('textes menu',bi(0x788)*131); step('matériaux*',16); step('icônes*',35*4); step('banques anim*',4)
for x in log: print(f'{x[0]:20s} {x[1]:#8x} {x[2]}')
print('fin du répertoire',hex(c),'sur',hex(len(z)),f'{100*c/len(z):.2f} %')
print('nb objets',nobj,'nb textures',nt,'sons',nse,'tailles: fon',bi(0x640),'input',bi(0x358),'rnd',bi(0x6b8))
