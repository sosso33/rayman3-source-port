"""Dispositions i386 (= disposition 32 bits de l'original) de toutes les structures de src/, par clang
(-fdump-record-layouts-complete, canonique), compilées .c par .c ; fusion dans layouts.json (champs directs).

EN: i386 layouts (= 32-bit layout of the original) of all the structures of src/, via clang
(-fdump-record-layouts-complete, canonical), compiled .c by .c; merged into layouts.json (direct fields)."""
import subprocess, re, json, glob, sys, os
from concurrent.futures import ThreadPoolExecutor
CL="/opt/homebrew/opt/llvm/bin/clang"; S=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../src'))
def norm(t):
    """clang écrit « (anonymous at CHEMIN:l:c) » dans le type d'un champ et « (unnamed at …) » dans l'en-tête de la
    disposition : un seul nom, « (unnamed at …) », pour que walk.py visite ces structures et unions. Le chemin
    (qui dépend du .c compilé) est gardé tel quel : mêmes noms que native_layouts.py (lot traducteur).

    EN: clang writes "(anonymous at PATH:l:c)" in the type of a field and "(unnamed at …)" in the header of the
    layout: a single name, "(unnamed at …)", so that walk.py visits these structures and unions. The path (which
    depends on the compiled .c) is kept as is: same names as native_layouts.py (translator batch)."""
    return t.replace("(anonymous at ", "(unnamed at ")
def parse(text):
    recs={}
    for block in text.split("*** Dumping AST Record Layout")[1:]:
        lines=[l for l in block.splitlines() if "|" in l]
        if not lines: continue
        head=norm(lines[0].split("|",1)[1].strip())
        m=re.search(r"\[sizeof=(\d+), align=(\d+)",block)
        if not m: continue
        fields=[]
        for l in lines[1:]:
            left,right=l.split("|",1)
            if not left.strip() or right.strip().startswith("[sizeof"): continue
            depth=(len(right)-len(right.lstrip(" ")))//2
            if depth!=1: continue
            off=left.strip()
            if ":" in off: fields.append([int(off.split(":")[0]),"bitfield",right.strip()]); continue
            body=right.strip()
            mm=re.match(r"(.*?)\s*(\w+)$",body)
            fields.append([int(off),norm(mm.group(1) if mm else body),mm.group(2) if mm else ""])
        recs[head]=[int(m.group(1)),fields]
    return recs
def one(f):
    r=subprocess.run([CL,"--target=i386-unknown-linux-gnu","-fsyntax-only","-funsigned-char","-w","-D_Static_assert(a,b)=",
        "-I",S,"-Xclang","-fdump-record-layouts-complete","-Xclang","-fdump-record-layouts-canonical",f],capture_output=True,text=True)
    return f,parse(r.stdout),r.returncode
allr={}; conflicts=set(); bad=[]
with ThreadPoolExecutor(8) as ex:
    for f,recs,rc in ex.map(one,sorted(glob.glob(S+"/*/*.c"))):
        if rc: bad.append(f)
        for k,v in recs.items():
            if k in allr and allr[k]!=v: conflicts.add(k)
            allr.setdefault(k,v)
import os; json.dump(allr,open(os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","..","build","loader_layouts.json"),"w"))
print("structures",len(allr),"conflits de nom",len(conflicts),"échecs",len(bad))
print(sorted(conflicts)[:30])
