#!/usr/bin/env python3
"""
tailles_hd.py [--json SORTIE] : types eST_* des .dbg de Rayman 3 HD (Xbox 360) appariés aux structures C du Mac par
leurs nombres d'éléments dans chaque zone, puis tailles comparées.

- HD : pour chaque zone et chaque type eST_*, somme des éléments des entrées du .dbg (une entrée par allocation).
- Mac : pour chaque zone, cibles typées de walk.py (build/loader_claims_<zone>.json) : « struct X » compte 1,
  « struct X[] » compte le nombre d'éléments du tableau (arrays) ; tailles des structures dans
  build/loader_layouts.json (32 bits).
- Appariement : par le nom (eST_Foo ↔ tdstFoo, X_tdstFoo_), contrôlé par les nombres (« nom+nombres » : écart
  ≤ 5 % sur toutes les zones) ; sans nom, vecteur des nombres identique et unique (« nombres », peu fiable : des
  ancres de même nombre que les secteurs s'y apparient à tort).
Limite : une même taille ne prouve pas une même disposition ; deux types de mêmes nombres peuvent être confondus.

EN: tailles_hd.py [--json OUTPUT]: eST_* types of the Rayman 3 HD (Xbox 360) .dbg matched to the Mac C structures
by their element counts in each area, then sizes compared.

- HD: for each area and each eST_* type, sum of the elements of the .dbg entries (one entry per allocation).
- Mac: for each area, typed targets of walk.py (build/loader_claims_<zone>.json): "struct X" counts 1,
  "struct X[]" counts the number of array elements (arrays); structure sizes in build/loader_layouts.json
  (32 bits).
- Matching: by name (eST_Foo ↔ tdstFoo, X_tdstFoo_), checked by the counts ("nom+nombres": deviation ≤ 5%
  over all areas); without a name, identical and unique vector of counts ("nombres", unreliable: anchors with
  the same count as the sectors get wrongly matched to them).
Limit: a same size does not prove a same layout; two types with the same counts may be confused.
"""
import argparse, collections, json, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dbg  # noqa: E402
import ia_hd  # noqa: E402

ROOT = ia_hd.ROOT


def norm(n):
    n = re.sub(r"^(struct |union )", "", n)
    n = re.sub(r"^eST_", "", n)
    n = re.sub(r"^[A-Z0-9]+_", "", n) if "_tdst" in n or n.count("_") > 1 else n
    n = re.sub(r"^tdst|^tdx|^tde", "", n)
    return n.strip("_").lower()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--json")
    a = ap.parse_args()
    layouts = json.load(open(os.path.join(ROOT, "build/loader_layouts.json")))
    zones = list(ia_hd.zones_hd())
    hd = collections.defaultdict(lambda: [0] * len(zones))
    hd_size = {}
    mac = collections.defaultdict(lambda: [0] * len(zones))
    for zi, (zone, base) in enumerate(zones):
        d = dbg.Dbg(base + ".dbg")
        for i, (n, t, _) in enumerate(d.types):
            hd_size[n] = t
            hd[n][zi] += sum(max(c, 1) for o, c in d.par_type[i] if o > 0)
        c = json.load(open(os.path.join(ROOT, "build", f"loader_claims_{zone}.json")))
        arr = c["arrays"]
        for off, v in c["claim"].items():
            ty = v[2]
            if not ty.startswith("struct ") or "*" in ty:
                continue
            if ty.endswith("[]"):
                base_t = ty[:-2]
                n = max((cnt for t2, cnt, _ in arr.get(off, []) if t2 == base_t), default=1)
                mac[base_t][zi] += n
            else:
                mac[ty][zi] += 1
    idx = collections.defaultdict(list)
    for k, v in layouts.items():
        if "(" in k or not k.startswith("struct "):
            continue
        n = re.sub(r"^struct\s+", "", k)
        b = re.sub(r"^(tdst|tdx|tde)", "", re.sub(r"^[A-Z0-9]+_", "", n)).rstrip("_").lower()
        idx[b].append(k)
    mac_by_vec = collections.defaultdict(list)
    for t, v in mac.items():
        mac_by_vec[tuple(v)].append(t)

    def ecart(v, mv):
        return sum(abs(x - y) for x, y in zip(v, mv)) / max(1, sum(v))

    res = {"apparies": [], "non_apparies": []}
    for e, v in sorted(hd.items()):
        tot = sum(v)
        if tot == 0:
            continue
        nom = idx.get(e[4:].lower(), [])
        cands, how = [], ""
        if nom:
            # par le nom ; nombres Mac comme contrôle (0 si le type n'est jamais une cible typée de walk.py)
            # EN: by name; Mac counts as a check (0 if the type is never a typed target of walk.py)
            cands = nom
            how = "nom" + ("+nombres" if any(c in mac and ecart(v, mac[c]) <= 0.05 for c in nom) else "")
        else:
            cands = mac_by_vec.get(tuple(v), [])
            how = "nombres"
            if len(cands) != 1:
                cands = []
        if not cands:
            res["non_apparies"].append([e, hd_size[e], tot])
            continue
        for c in cands[:3]:
            ms = layouts.get(c, [None])[0]
            res["apparies"].append([e, hd_size[e], c, ms, how, tot, len(cands)])
    egal = [r for r in res["apparies"] if r[1] == r[3] and r[6] == 1]
    diff = [r for r in res["apparies"] if r[1] != r[3] and r[6] == 1]
    ambig = [r for r in res["apparies"] if r[6] > 1]
    egal = egal + [r for r in ambig if r[1] == r[3]]
    res["resume"] = {"egaux": len(egal), "differents": len(diff), "ambigus": len({r[0] for r in ambig}),
                     "non_apparies": len(res["non_apparies"])}
    if a.json:
        json.dump(res, open(a.json, "w"), indent=1, ensure_ascii=False)
    print(res["resume"])
    print("\ntailles différentes (eST, taille HD, struct C, taille Mac, appariement, éléments) :")
    for r in sorted(diff, key=lambda r: -r[5]):
        print(f"  {r[0]:32s} {r[1]:6} {r[2]:40s} {r[3]!s:>6} {r[4]:6s} {r[5]}")
    print("\nambigus :")
    for r in ambig:
        print(f"  {r[0]:32s} {r[1]:6} {r[2]:40s} {r[3]!s:>6} {r[4]:6s} {r[5]}")
    print("\nnon appariés (eST, taille, éléments) :")
    for r in sorted(res["non_apparies"], key=lambda r: -r[2]):
        print(f"  {r[0]:32s} {r[1]:6} {r[2]}")


if __name__ == "__main__":
    main()
