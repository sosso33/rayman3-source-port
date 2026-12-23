#!/usr/bin/env python3
"""
suite.py [-n CAS] [-j MODULES] [--jt PROCESSUS] [--no-cache] : passe toute la recompilation au banc différentiel
(difftest2.py), module par module (dossier de src/) : -j modules à la fois, chacun réparti sur --jt processus de
test. Seules les fonctions dont l'empreinte a changé sont rejouées (benchcache.py), sauf --no-cache. Les appels vers un autre module passent par un raccord vers
l'original : chaque fonction est vérifiée contre les fonctions d'origine qu'elle appelle.
Écrit build/suite/<module>.log et build/suite/<module>.json, puis le bilan build/suite/bilan.txt et la fusion
build/difftest.json.

EN: suite.py [-n CASES] [-j MODULES] [--jt PROCESSES] [--no-cache]: runs the whole rewrite through the
differential test bench (difftest2.py), module by module (folder of src/): -j modules at a time, each spread
over --jt test processes. Only the functions whose fingerprint has changed are replayed (benchcache.py),
except with --no-cache. Calls to another module go through glue to the original: each function is verified
against the original functions it calls.
Writes build/suite/<module>.log and build/suite/<module>.json, then the report build/suite/bilan.txt and the
merge build/difftest.json.
"""
import argparse, concurrent.futures as cf, glob, json, os, re, subprocess, sys, time
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "build/suite")


def run(mod, n, jt, no_cache, cov=False):
    log = os.path.join(OUT, f"{mod}.log")
    t = time.time()
    with open(log, "w") as f:
        subprocess.run([sys.executable, "-u", os.path.join(ROOT, "tools/difftest2.py"), "--src", mod,
                        "--build", os.path.join(OUT, f"ppc_{mod}"), "--json", os.path.join(OUT, f"{mod}.json"),
                        "-n", str(n), "-j", str(jt), *(["--no-cache"] if no_cache else []), *(["--cov"] if cov else [])],
                       stdout=f, stderr=subprocess.STDOUT)
    last = [l for l in open(log) if "fonction(s) d'origine" in l]
    return mod, (last[-1].split(" ; raccords")[0].strip() if last else "ÉCHEC DE COMPILATION OU D'EXÉCUTION"), time.time() - t


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-n", type=int, default=200)
    ap.add_argument("-j", type=int, default=3, help="modules en parallèle")
    ap.add_argument("--jt", type=int, default=max(1, (os.cpu_count() or 3) // 3 + 1),
                    help="processus de test par module")
    ap.add_argument("--no-cache", action="store_true")
    ap.add_argument("--cov", action="store_true", help="mesure aussi la couverture de l'original (difftest2 --cov)")
    o = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    import shutil   # repères « en cours » laissés par un passage interrompu | EN: "in progress" markers left by an interrupted run
    for d in glob.glob(os.path.join(OUT, "ppc_*", "en_cours")):
        shutil.rmtree(d, ignore_errors=True)
    mods = sorted(d for d in os.listdir(os.path.join(ROOT, "src"))
                  if d != "platform" and glob.glob(os.path.join(ROOT, "src", d, "*.c")))
    # les gros modules d'abord
    # EN: the big modules first
    mods.sort(key=lambda d: -sum(os.path.getsize(f) for f in glob.glob(os.path.join(ROOT, "src", d, "*.c"))))
    lines = []
    with cf.ThreadPoolExecutor(o.j) as ex:
        futs = [ex.submit(run, m, o.n, o.jt, o.no_cache, o.cov) for m in mods]
        for fut in cf.as_completed(futs):          # affiché dès qu'un module finit | EN: printed as soon as a module finishes
            mod, res, dt = fut.result()
            line = f"{mod:6s} {res}  ({dt:.0f} s)"
            print(line, flush=True)
            lines.append(line)
    merged = {}
    for f in glob.glob(os.path.join(OUT, "*.json")):
        merged.update(json.load(open(f)))
    json.dump(merged, open(os.path.join(ROOT, "build/difftest.json"), "w"), indent=1, ensure_ascii=False)
    ok = sum(v.get("ok", False) for v in merged.values())
    fail = sum(1 for v in merged.values() if v.get("fails") or v.get("error"))
    unv = sum(1 for v in merged.values() if v.get("unverified"))
    tot = f"TOTAL : {ok} fonctions d'origine identiques, {fail} en échec, {unv} non vérifiées"
    print(tot)
    sys.path.insert(0, os.path.join(ROOT, "tools"))
    import benchcache
    benchcache.compact()
    # portage natif : pas de nouveau pointeur rangé en 32 bits, disposition i386 identique (tools/check64.py)
    # EN: native port: no new pointer stored in 32 bits, identical i386 layout (tools/check64.py)
    r64 = subprocess.run([sys.executable, os.path.join(ROOT, "tools", "check64.py")], capture_output=True, text=True)
    out64 = r64.stdout.strip()
    print(out64)
    open(os.path.join(OUT, "bilan.txt"), "w").write("\n".join(sorted(lines)) + "\n" + tot + "\n" + out64 + "\n")


if __name__ == "__main__":
    main()
