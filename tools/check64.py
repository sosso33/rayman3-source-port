#!/usr/bin/env python3
"""check64.py — vérification du portage natif 64 bits (voir docs/portage_natif.md).

Compile tout src/ (sans édition de liens, -fsyntax-only) pour deux familles de cibles :

* 64 bits (x86_64 et arm64 macOS) : relève les conversions pointeur ↔ entier, les troncatures 64 → 32 bits et les
  `_Static_assert` en échec. Le code n'est pas encore portable : les problèmes connus sont gardés dans une liste de
  référence (tools/check64_base.txt) et seuls les NOUVEAUX sont des échecs ; ceux qui disparaissent sont signalés
  pour mettre la liste à jour (--update).
* 32 bits petit-boutiste (i386) : les R3_CHECK_OFFSET y sont actifs ; aucun échec admis. Garantit que seule la taille
  des pointeurs change la disposition des structures (pas l'ordre des octets ni l'alignement).

Un problème est identifié par (cible, fichier, message, texte de la ligne) et non par le numéro de ligne, pour que la
liste de référence survive aux modifications du reste du fichier.

  python3 tools/check64.py            # vérifie ; code de sortie 1 s'il y a du nouveau
  python3 tools/check64.py --update   # récrit la liste de référence (après avoir corrigé ou accepté)

EN: check64.py — verification of the 64-bit native port (see docs/portage_natif.md).

Compiles all of src/ (without linking, -fsyntax-only) for two families of targets:

* 64-bit (x86_64 and arm64 macOS): reports pointer ↔ integer conversions, 64 → 32-bit truncations and
  failed `_Static_assert`s. The code is not yet portable: known problems are kept in a reference list
  (tools/check64_base.txt) and only NEW ones are failures; those that disappear are reported so that the
  list can be updated (--update).
* 32-bit little-endian (i386): the R3_CHECK_OFFSET are active there; no failure allowed. Guarantees that
  only the pointer size changes the layout of structures (not the byte order or the alignment).

A problem is identified by (target, file, message, line text) and not by line number, so that the
reference list survives changes to the rest of the file.

  python3 tools/check64.py            # checks; exit code 1 if there is anything new
  python3 tools/check64.py --update   # rewrites the reference list (after fixing or accepting)
"""
import argparse, concurrent.futures as cf, glob, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LLVM = "/opt/homebrew/opt/llvm/bin"
BASE = os.path.join(ROOT, "tools", "check64_base.txt")
WARN = ["-Wpointer-to-int-cast", "-Wint-to-pointer-cast", "-Wint-conversion", "-Wshorten-64-to-32"]
COMMON = ["-fsyntax-only", "-ffreestanding", "-fno-builtin", "-funsigned-char", "-Wno-everything", *WARN,
          "-Wno-error", "-ferror-limit=0", "-I", os.path.join(ROOT, "src")]
TARGETS = {"x86_64": "x86_64-apple-macos11", "arm64": "arm64-apple-macos11", "i386": "i386-unknown-linux-gnu"}
DIAG = re.compile(r"^(.*?):(\d+):\d+: (warning|error): (.*?)(?: \[-W[^\]]*\])?$")


def check(args):
    tgt, src = args
    r = subprocess.run([f"{LLVM}/clang", f"--target={TARGETS[tgt]}", *COMMON, src],
                       capture_output=True, text=True)
    out, cache = set(), {}
    for l in r.stderr.splitlines():
        m = DIAG.match(l)
        if not m:
            continue
        f, ln, kind, msg = m.groups()
        if kind == "warning" and tgt == "i386":
            continue
        if f not in cache:
            try:
                cache[f] = open(f, errors="replace").read().splitlines()
            except OSError:
                cache[f] = []
        lines = cache[f]
        text = lines[int(ln) - 1].strip() if 0 < int(ln) <= len(lines) else ""
        rel = os.path.relpath(f, ROOT)
        fam = "64" if tgt != "i386" else "i386"
        out.add((f"{fam}\t{rel}\t{kind}: {msg}\t{text}", f"{rel}:{ln}"))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--update", action="store_true", help="récrire la liste de référence")
    ap.add_argument("-j", type=int, default=os.cpu_count() or 4)
    o = ap.parse_args()
    srcs = sorted(glob.glob(os.path.join(ROOT, "src", "**", "*.c"), recursive=True))
    found = {}
    with cf.ProcessPoolExecutor(o.j) as ex:
        for res in ex.map(check, [(t, s) for t in TARGETS for s in srcs]):
            for key, where in res:
                found.setdefault(key, where)
    i386 = sorted(k for k in found if k.startswith("i386\t"))
    keys = {k for k in found if k.startswith("64\t")}
    if o.update:
        open(BASE, "w").write("".join(k + "\n" for k in sorted(keys)))
        print(f"liste de référence récrite : {len(keys)} problèmes 64 bits connus")
        return 1 if i386 else 0
    base = set(open(BASE).read().splitlines()) if os.path.exists(BASE) else set()
    new, gone = sorted(keys - base), sorted(base - keys)
    for k in i386:
        print(f"ÉCHEC i386 {found[k]} : {k.split(chr(9))[2]}")
    for k in new:
        print(f"NOUVEAU 64 bits {found[k]} : {k.split(chr(9))[2]}  |  {k.split(chr(9))[3][:100]}")
    if gone:
        print(f"{len(gone)} problème(s) connu(s) disparu(s) : lancer --update pour les retirer de la liste")
    print(f"64 bits : {len(keys)} problèmes ({len(keys & base)} connus, {len(new)} nouveaux) ; "
          f"i386 : {len(i386)} échec(s)")
    return 1 if new or i386 else 0


if __name__ == "__main__":
    sys.exit(main())
