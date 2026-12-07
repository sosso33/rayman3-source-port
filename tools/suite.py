#!/usr/bin/env python3
"""
suite.py [-n CAS] [-j PROCESSUS] : passe toute la recompilation au banc différentiel (difftest2.py), un processus
par module (dossier de src/), en parallèle. Les appels vers un autre module passent par un raccord vers
l'original : chaque fonction est vérifiée contre les fonctions d'origine qu'elle appelle.
Écrit build/suite/<module>.log et build/suite/<module>.json, puis le bilan build/suite/bilan.txt et la fusion
build/difftest.json.
"""
import argparse, concurrent.futures as cf, glob, json, os, re, subprocess, sys, time
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "build/suite")


def run(mod, n):
    log = os.path.join(OUT, f"{mod}.log")
    t = time.time()
    with open(log, "w") as f:
        subprocess.run([sys.executable, "-u", os.path.join(ROOT, "tools/difftest2.py"), "--src", mod,
                        "--build", os.path.join(OUT, f"ppc_{mod}"), "--json", os.path.join(OUT, f"{mod}.json"),
                        "-n", str(n)], stdout=f, stderr=subprocess.STDOUT)
    last = [l for l in open(log) if "fonction(s) d'origine" in l]
    return mod, (last[-1].split(" ; raccords")[0].strip() if last else "ÉCHEC DE COMPILATION OU D'EXÉCUTION"), time.time() - t


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-n", type=int, default=200)
    ap.add_argument("-j", type=int, default=8)
    o = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    mods = sorted(d for d in os.listdir(os.path.join(ROOT, "src"))
                  if d != "platform" and glob.glob(os.path.join(ROOT, "src", d, "*.c")))
    # les gros modules d'abord
    mods.sort(key=lambda d: -sum(os.path.getsize(f) for f in glob.glob(os.path.join(ROOT, "src", d, "*.c"))))
    lines = []
    with cf.ThreadPoolExecutor(o.j) as ex:
        for mod, res, dt in ex.map(lambda m: run(m, o.n), mods):
            line = f"{mod:6s} {res}  ({dt / 60:.0f} min)"
            print(line, flush=True)
            lines.append(line)
    merged = {}
    for f in glob.glob(os.path.join(OUT, "*.json")):
        merged.update(json.load(open(f)))
    json.dump(merged, open(os.path.join(ROOT, "build/difftest.json"), "w"), indent=1, ensure_ascii=False)
    ok = sum(v.get("ok", False) for v in merged.values())
    fail = sum(1 for v in merged.values() if v.get("fails"))
    unv = sum(1 for v in merged.values() if v.get("unverified"))
    tot = f"TOTAL : {ok} fonctions d'origine identiques, {fail} en échec, {unv} non vérifiées"
    print(tot)
    open(os.path.join(OUT, "bilan.txt"), "w").write("\n".join(sorted(lines)) + "\n" + tot + "\n")


if __name__ == "__main__":
    main()
