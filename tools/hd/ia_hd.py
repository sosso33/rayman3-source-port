#!/usr/bin/env python3
"""
ia_hd.py [--json SORTIE] : identifiants d'IA utilisés par les niveaux de Rayman 3 HD (Xbox 360) comparés au Mac.

Côté HD, les nœuds sont localisés exactement par le .dbg (une entrée eST_NodeInterpret par nœud) ; côté Mac par
les tableaux typés de walk.py (build/loader_claims_<zone>.json, struct tdstNodeInterpret). Nœuds gros-boutistes de
8 octets (paramètre, uwNodeToSkip, profondeur, type) ; décalages relatifs à la zone (.lvl sans son premier mot).

Sorties :
  - par genre (mot-clé, condition, opérateur, fonction, procédure, méta-action, champ) : identifiants HD hors des
    tables Mac (build/ai_idmap.json), identifiants des tables Mac utilisés par la HD mais par aucun niveau Mac ;
  - types de nœuds inconnus (≥ 42) ;
  - contrôle de numérotation : arbres de même forme (suite profondeur/type), uniques dans leur zone des deux côtés,
    comparés paramètre par paramètre pour les genres à identifiant.

EN: ia_hd.py [--json OUTPUT]: AI identifiers used by the Rayman 3 HD levels (Xbox 360) compared with the Mac.

On the HD side, nodes are located exactly by the .dbg (one eST_NodeInterpret entry per node); on the Mac side
by the typed arrays of walk.py (build/loader_claims_<zone>.json, struct tdstNodeInterpret). Big-endian 8-byte
nodes (parameter, uwNodeToSkip, depth, type); offsets relative to the area (.lvl without its first word).

Outputs:
  - per kind (keyword, condition, operator, function, procedure, meta-action, field): HD identifiers outside
    the Mac tables (build/ai_idmap.json), identifiers of the Mac tables used by HD but by no Mac level;
  - unknown node types (≥ 42);
  - numbering check: trees of the same shape (depth/type sequence), unique in their area on both sides,
    compared parameter by parameter for the kinds with identifiers.
"""
import argparse, collections, json, os, struct, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dbg  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HDX = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../RaymanXBLA_Extracted/GAMEDATABIN'))
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
MAC = R3ENV + "/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
GENRE = {0: "keyword", 1: "condition", 2: "operator", 3: "function", 4: "procedure", 5: "metaaction", 9: "field"}
ID_GENRES = {0, 1, 2, 3, 4, 5, 9}


def zones_hd():
    yield "fix", os.path.join(HDX, "fix")
    for d in sorted(os.listdir(HDX)):
        p = os.path.join(HDX, d)
        if os.path.isdir(p):
            for f in sorted(os.listdir(p)):
                if f.endswith(".dbg"):
                    yield f"{d}_{f[:-4]}", os.path.join(p, f[:-4])


def arbres(z, offs):
    """offs triés (décalages de nœuds) -> [[(param, depth, type)]] : suites contiguës closes par une fin d'arbre.
    EN: sorted offs (node offsets) -> [[(param, depth, type)]]: contiguous runs closed by an end of tree."""
    out, cur, prev = [], [], None
    for o in offs:
        if o + 8 > len(z):
            continue
        if prev is not None and o != prev + 8 and cur:
            out.append(cur); cur = []
        nd = struct.unpack_from(">iHBB", z, o)
        cur.append((nd[0], nd[2], nd[3]))
        prev = o
        if nd[3] == 8:
            out.append(cur); cur = []; prev = None
    if cur:
        out.append(cur)
    return out


def noeuds_hd(base):
    d = dbg.Dbg(base + ".dbg")
    k = [i for i, (n, _, _) in enumerate(d.types) if n == "eST_NodeInterpret"][0]
    z = open(base + ".lvl", "rb").read()[4:]
    offs = sorted(o for o, n in d.par_type[k] if o > 0)
    return arbres(z, offs)


def noeuds_mac(zone):
    cl = os.path.join(ROOT, "build", f"loader_claims_{zone}.json")
    if not os.path.exists(cl):
        return None
    c = json.load(open(cl))
    d, f = (zone.split("_", 1) if zone != "fix" else ("", "fix"))
    # le nom de zone est <dossier>_<fichier> ; dossier lui-même peut contenir « _ » (fact_22_transit)
    # EN: the area name is <folder>_<file>; the folder itself may contain "_" (fact_22_transit)
    for i in range(len(zone)):
        if zone[i] == "_" and os.path.exists(os.path.join(MAC, zone[:i], zone[i + 1:] + ".lvl")):
            d, f = zone[:i], zone[i + 1:]
            break
    lvl = os.path.join(MAC, d, f + ".lvl") if d else os.path.join(MAC, "fix.lvl")
    z = open(lvl, "rb").read()[4:]
    offs = set()
    for k, lst in c["arrays"].items():
        for t, n, _ in lst:
            if "tdstNodeInterpret" in t and "*" not in t:
                offs.update(int(k) + 8 * j for j in range(n))
    return arbres(z, sorted(offs))


def usage(trees):
    u = collections.Counter()
    for t in trees:
        for p, dep, ty in t:
            if ty in ID_GENRES:
                u[(GENRE[ty], p)] += 1
            elif ty >= 42:
                u[("type_inconnu", ty)] += 1
    return u


def forme(t):
    return tuple((dep, ty) for _, dep, ty in t)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--json")
    a = ap.parse_args()
    idmap = json.load(open(os.path.join(ROOT, "build/ai_idmap.json")))
    known = {g: {int(k) for k in v} for g, v in idmap.items()}
    hd_use, mac_use = collections.Counter(), collections.Counter()
    hd_where = collections.defaultdict(set)
    numer = collections.Counter()
    ecarts = collections.Counter()
    zones_sans_mac = []
    for zone, base in zones_hd():
        th = noeuds_hd(base)
        u = usage(th)
        hd_use.update(u)
        for key in u:
            hd_where[key].add(zone)
        tm = noeuds_mac(zone)
        if tm is None:
            zones_sans_mac.append(zone)
            continue
        mac_use.update(usage(tm))
        fh = collections.Counter(forme(t) for t in th)
        fm = collections.Counter(forme(t) for t in tm)
        ih = {forme(t): t for t in th if fh[forme(t)] == 1}
        im = {forme(t): t for t in tm if fm[forme(t)] == 1}
        for f in ih.keys() & im.keys():
            for (ph, _, ty), (pm, _, _) in zip(ih[f], im[f]):
                if ty in ID_GENRES and ty != 9 or ty == 9:
                    g = GENRE[ty]
                    numer[(g, ph == pm)] += 1
                    ecarts[(g, pm, ph)] += 1

    res = {"genres": {}, "numerotation": {}, "ecarts_frequents": [], "zones_sans_mac": zones_sans_mac}
    for g in ["keyword", "condition", "operator", "function", "procedure", "metaaction", "field"]:
        ids_hd = {i for (gg, i) in hd_use if gg == g}
        ids_mac = {i for (gg, i) in mac_use if gg == g}
        kn = known.get(g)
        res["genres"][g] = {
            "ids_hd": len(ids_hd), "ids_mac": len(ids_mac),
            "hd_hors_table_mac": sorted(
                [[i, hd_use[(g, i)], sorted(hd_where[(g, i)])[:6]] for i in ids_hd if kn is not None and i not in kn]),
            "hd_seulement_dans_table": sorted(
                [[i, hd_use[(g, i)], sorted(hd_where[(g, i)])[:6]] for i in ids_hd - ids_mac
                 if kn is None or i in kn]),
            "mac_seulement": sorted(ids_mac - ids_hd),
            "table_mac": None if kn is None else [min(kn), max(kn), len(kn)],
        }
        res["numerotation"][g] = {"egaux": numer[(g, True)], "differents": numer[(g, False)]}
    res["types_inconnus"] = sorted([[k[1], v] for k, v in hd_use.items() if k[0] == "type_inconnu"])
    res["ecarts_frequents"] = [[g, m, h, n] for (g, m, h), n in ecarts.most_common() if m != h][:40]
    # correspondance Mac -> HD par genre : pour chaque identifiant Mac, l'identifiant HD le plus fréquent en face
    # EN: Mac -> HD mapping per kind: for each Mac identifier, the most frequent HD identifier opposite it
    corr = collections.defaultdict(collections.Counter)
    for (g, m, h), n in ecarts.items():
        corr[(g, m)][h] += n
    res["correspondance"] = {g: {str(m): [c.most_common(1)[0][0], c.most_common(1)[0][1], sum(c.values())]
                                 for (gg, m), c in sorted(corr.items()) if gg == g}
                             for g in GENRE.values()}
    if a.json:
        json.dump(res, open(a.json, "w"), indent=1, ensure_ascii=False)
    for g, r in res["genres"].items():
        print(f"{g:11s} HD {r['ids_hd']:4d} ids, Mac {r['ids_mac']:4d} ; hors table Mac : {len(r['hd_hors_table_mac'])} ;"
              f" dans la table mais inutilisés sur Mac : {len(r['hd_seulement_dans_table'])} ;"
              f" numérotation égaux/différents {res['numerotation'][g]['egaux']}/{res['numerotation'][g]['differents']}")
    print("types de nœuds inconnus :", res["types_inconnus"])
    print("zones sans Mac :", zones_sans_mac)


if __name__ == "__main__":
    main()
