"""Dispositions natives (arm64 macOS, -DR3_NATIVE) de toutes les structures de src/, par clang, comme layouts.py le fait
pour i386 (mêmes noms de structures, même format : nom -> [taille, [[décalage, type, nom], ...]]), plus l'alignement :
build/loader_layouts_arm64.json = {nom: [taille, champs, alignement]}.
  python3 tools/loader/native_layouts.py [--target=x86_64-apple-macos11 | --target=armv7a-none-eabi (Vita)]
Utilisé par translate.py (traducteur de référence des zones vers la disposition native).

EN: Native layouts (arm64 macOS, -DR3_NATIVE) of all the structures of src/, via clang, as layouts.py does for
i386 (same structure names, same format: name -> [size, [[offset, type, name], ...]]), plus the alignment:
build/loader_layouts_arm64.json = {name: [size, fields, alignment]}.
  python3 tools/loader/native_layouts.py [--target=x86_64-apple-macos11 | --target=armv7a-none-eabi (Vita)]
Used by translate.py (reference translator of the areas to the native layout)."""
import subprocess, re, json, glob, sys, os
from concurrent.futures import ThreadPoolExecutor
CL = "/opt/homebrew/opt/llvm/bin/clang"
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..', '..')
S = os.path.normpath(os.path.join(ROOT, 'src'))
SDK = "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk"
TARGET = next((a.split('=', 1)[1] for a in sys.argv[1:] if a.startswith('--target=')), 'arm64-apple-macos11')
ARCH = TARGET.split('-')[0]
# Vita (ARMv7, 32 bits) : --target=armv7a-none-eabi, en-têtes de vitasdk (newlib) au lieu du SDK de macOS
# EN: Vita (ARMv7, 32 bits): --target=armv7a-none-eabi, vitasdk headers (newlib) instead of the macOS SDK
if ARCH.startswith('armv7'):
    ARCH = 'armv7'
    SDK = os.path.expanduser(os.environ.get('VITASDK', '~/vitasdk')) + '/arm-vita-eabi'
INCLUDE = ["-I/opt/homebrew/include"] if 'apple' in TARGET else ["-isystem", SDK + "/include"]


def parse(text):
    recs = {}
    for block in text.split("*** Dumping AST Record Layout")[1:]:
        lines = [l for l in block.splitlines() if "|" in l]
        if not lines: continue
        head = lines[0].split("|", 1)[1].strip()
        m = re.search(r"\[sizeof=(\d+), align=(\d+)", block)
        if not m: continue
        fields = []
        for l in lines[1:]:
            left, right = l.split("|", 1)
            if not left.strip() or right.strip().startswith("[sizeof"): continue
            depth = (len(right) - len(right.lstrip(" "))) // 2
            if depth != 1: continue
            off = left.strip()
            if ":" in off: fields.append([int(off.split(":")[0]), "bitfield", right.strip()]); continue
            body = right.strip()
            mm = re.match(r"(.*?)\s*(\w+)$", body)
            fields.append([int(off), mm.group(1) if mm else body, mm.group(2) if mm else ""])
        recs[head] = [int(m.group(1)), fields, int(m.group(2))]
    return recs


def one(f):
    r = subprocess.run([CL, f"--target={TARGET}", "-DR3_NATIVE", "-isysroot", SDK, *INCLUDE,
                        "-fsyntax-only", "-funsigned-char", "-w", "-I", S,
                        "-Xclang", "-fdump-record-layouts-complete", "-Xclang", "-fdump-record-layouts-canonical", f],
                       capture_output=True, text=True)
    return f, parse(r.stdout), r.returncode, r.stderr


if __name__ == '__main__':
    allr = {}; conflicts = set(); bad = []
    with ThreadPoolExecutor(8) as ex:
        for f, recs, rc, err in ex.map(one, sorted(glob.glob(S + "/*/*.c"))):
            if rc: bad.append((f, [l for l in err.splitlines() if 'error' in l][:2]))
            for k, v in recs.items():
                if k in allr and allr[k] != v: conflicts.add(k)
                allr.setdefault(k, v)
    out = os.path.normpath(os.path.join(ROOT, 'build', f'loader_layouts_{ARCH}.json'))
    json.dump(allr, open(out, "w"))
    print(out, "structures", len(allr), "conflits de nom", len(conflicts), "échecs", len(bad))
    for f, e in bad[:10]: print('  échec', os.path.relpath(f, S), e)
    print(sorted(conflicts)[:30])
