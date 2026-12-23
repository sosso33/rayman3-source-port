#!/usr/bin/env python3
"""
asmdiff.py snap NOM | diff A B [CHEMIN…] : garde-fou des passes de portage (64 bits…). Le code de référence doit rester
identique pour le banc : on compile tout src/ pour la cible du banc (PowerPC 32 bits, options de difftest.CFLAGS) et on
garde, par fonction, son assembleur normalisé (sans commentaires, numéros de lignes de débogage ni étiquettes locales
numérotées). « snap » enregistre build/asmsnap/NOM.json ; « diff » liste les fonctions dont l'assembleur a changé,
apparu ou disparu.

EN: asmdiff.py snap NAME | diff A B [PATH…]: safeguard of the porting passes (64 bits…). The reference code must
stay identical for the test bench: all of src/ is compiled for the bench target (32-bit PowerPC, options of
difftest.CFLAGS) and, per function, its normalized assembly is kept (without comments, debug line numbers or
numbered local labels). "snap" saves build/asmsnap/NAME.json; "diff" lists the functions whose assembly has
changed, appeared or disappeared.
"""
import concurrent.futures as cf, glob, json, os, re, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, os.path.dirname(HERE))
import difftest as dt  # noqa: E402

OUT = os.path.join(ROOT, "build/asmsnap")


def functions_of(asm):
    funcs, cur, body = {}, None, []
    for line in asm.splitlines():
        s = line.split("#")[0].rstrip()
        if not s.strip() or s.strip().startswith((".loc", ".file", ".cfi", ".ident", ".addrsig", ".section .note")):
            continue
        m = re.match(r"^([A-Za-z_]\w*):$", s)
        if m:
            if cur:
                funcs[cur] = "\n".join(body)
            cur, body = m.group(1), []
            continue
        if cur:
            body.append(re.sub(r"\.L\w+", ".L", s.strip()))
    if cur:
        funcs[cur] = "\n".join(body)
    return funcs


def compile_one(f):
    r = subprocess.run([f"{dt.LLVM}/clang", *dt.CFLAGS, "-w", "-S", "-o", "-", f], capture_output=True, text=True)
    if r.returncode:
        return f, None, r.stderr[-400:]
    return f, functions_of(r.stdout), None


def snap(name):
    files = sorted(glob.glob(os.path.join(ROOT, "src", "*", "*.c")))
    allf, errors = {}, []
    with cf.ThreadPoolExecutor(8) as ex:
        for f, funcs, err in ex.map(compile_one, files):
            rel = os.path.relpath(f, ROOT)
            if funcs is None:
                errors.append((rel, err))
                continue
            for k, v in funcs.items():
                allf[f"{rel}:{k}"] = v
    os.makedirs(OUT, exist_ok=True)
    json.dump(allf, open(os.path.join(OUT, name + ".json"), "w"))
    print(f"{len(allf)} fonctions, {len(errors)} fichier(s) en erreur")
    for rel, err in errors:
        print("  ERREUR", rel, err.strip().splitlines()[-1] if err.strip() else "")


def diff(a, b, prefixes=()):
    A = json.load(open(os.path.join(OUT, a + ".json")))
    B = json.load(open(os.path.join(OUT, b + ".json")))
    if prefixes:                          # seulement les fichiers sous ces chemins (ex. src/mmg src/hmu) | EN: only the files under these paths (e.g. src/mmg src/hmu)
        keep = lambda d: {k: v for k, v in d.items() if k.startswith(tuple(prefixes))}
        A, B = keep(A), keep(B)
    # une fonction déplacée d'un fichier à l'autre garde son nom : comparaison par nom de fonction
    # EN: a function moved from one file to another keeps its name: comparison by function name
    byname = lambda d: {k.split(":", 1)[1]: v for k, v in d.items()}
    An, Bn = byname(A), byname(B)
    changed = sorted(k for k in An if k in Bn and An[k] != Bn[k])
    gone = sorted(set(An) - set(Bn))
    new = sorted(set(Bn) - set(An))
    print(f"{len(changed)} modifiée(s), {len(gone)} disparue(s), {len(new)} nouvelle(s)")
    for k in changed:
        print("  MODIFIÉE", k)
    for k in gone:
        print("  DISPARUE", k)
    for k in new:
        print("  NOUVELLE", k)
    return 1 if changed or gone else 0


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "snap":
        snap(sys.argv[2])
    elif len(sys.argv) >= 4 and sys.argv[1] == "diff":
        sys.exit(diff(sys.argv[2], sys.argv[3], sys.argv[4:]))
    else:
        sys.exit(__doc__)
