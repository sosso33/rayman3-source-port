"""Compare le chargeur natif C (build/ldrtest, tools/loader/build_ldrtest.sh) au traducteur de référence
(translate.py --dump) : image native (tampon, arène, unités, répertoire, événements sonores, pointeurs externes)
octet par octet, adresses rendues relatives à chaque zone.

  python3 tools/loader/ldrcompare.py [--pc] [-j 6] [fix] [intro_15 …]     (sans niveau : toutes les zones)
  python3 tools/loader/ldrcompare.py --cible=armv7 --images=DIR [--pc] …  images C déjà produites ailleurs (Vita :
      DIR/out_<niveau>.bin, tools/loader/vita3k_ldrtest.sh), comparées à translate.py --cible=armv7

Sortie : une ligne par niveau (IDENTIQUE / DIFFÉRENT + première section qui diffère), temps du chargeur C.

EN: Compares the native C loader (build/ldrtest, tools/loader/build_ldrtest.sh) with the reference translator
(translate.py --dump): native image (buffer, arena, units, directory, sound events, external pointers) byte
by byte, addresses made relative to each area.

  python3 tools/loader/ldrcompare.py [--pc] [-j 6] [fix] [intro_15 …]     (without a level: all areas)
  python3 tools/loader/ldrcompare.py --cible=armv7 --images=DIR [--pc] …  C images already produced elsewhere
      (Vita: DIR/out_<niveau>.bin, tools/loader/vita3k_ldrtest.sh), compared with translate.py --cible=armv7

Output: one line per level (IDENTIQUE / DIFFÉRENT + first differing section), time of the C loader."""
import sys, os, subprocess, struct, time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
PC = '--pc' in sys.argv
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
M = R3ENV + "/pc/Gamedatabin" if PC else R3ENV + "/guest-root/Applications/Rayman 3/Data/GAMEDATABIN"
TMP = os.environ.get('LDR_TMP', '/tmp/ldrcompare')
J = int(sys.argv[sys.argv.index('-j') + 1]) if '-j' in sys.argv else 6
LDR = os.path.join(ROOT, 'build', 'ldrtest')
CIBLE = next((a for a in sys.argv[1:] if a.startswith('--cible=')), None)
IMAGES = next((a.split('=', 1)[1] for a in sys.argv[1:] if a.startswith('--images=')), None)


def sections(b):
    """Découpe une image en sections nommées (pour situer une différence).
    EN: Splits an image into named sections (to locate a difference)."""
    out = []; o = 8; nz = struct.unpack_from('<I', b, 4)[0]
    for _ in range(nz):
        zid, n, an = struct.unpack_from('<III', b, o); o += 12
        out.append((f'zone {zid} tampon', b[o:o + n])); o += n
        out.append((f'zone {zid} arène', b[o:o + an])); o += an
        nu = struct.unpack_from('<I', b, o)[0]; s0 = o; o += 4
        for _ in range(nu): o += 14 + struct.unpack_from('<H', b, o + 12)[0]
        out.append((f'zone {zid} unités', b[s0:o]))
        nd = struct.unpack_from('<I', b, o)[0]; out.append((f'zone {zid} répertoire', b[o:o + 4 + 12 * nd])); o += 4 + 12 * nd
        ns = struct.unpack_from('<I', b, o)[0]; out.append((f'zone {zid} sons', b[o:o + 4 + 24 * ns])); o += 4 + 24 * ns
    out.append(('externes', b[o:]))
    return out


def one(lvl):
    os.makedirs(TMP, exist_ok=True)
    c = os.path.join(TMP, f'c_{"pc_" if PC else ""}{lvl}.bin'); p = os.path.join(TMP, f'py_{"pc_" if PC else ""}{lvl}.bin')
    t0 = time.time()
    if IMAGES:                                     # image produite ailleurs (Vita) | EN: image produced elsewhere (Vita)
        c = os.path.join(IMAGES, f'out_{lvl}.bin')
        if not os.path.exists(c): return lvl, f'ÉCHEC : {c} absent'
        r = subprocess.CompletedProcess([], 0, '', '')
    else:
        r = subprocess.run([LDR] + (['-pc'] if PC else []) + [M] + ([] if lvl == 'fix' else [lvl]) + ['-o', c],
                           capture_output=True, text=True)
    tc = time.time() - t0
    if r.returncode: return lvl, f'ÉCHEC C : {(r.stderr or r.stdout)[-400:]}'
    rel = 'fix' if lvl == 'fix' else f'{lvl}/{lvl}'
    r2 = subprocess.run([sys.executable, os.path.join(HERE, 'translate.py'), rel, '--dump', p] + (['--pc'] if PC else [])
                        + ([CIBLE] if CIBLE else []),
                        capture_output=True, text=True)
    if r2.returncode: return lvl, f'ÉCHEC translate.py : {r2.stderr[-400:]}'
    a = open(c, 'rb').read(); b = open(p, 'rb').read()
    ms = [l for l in r.stdout.splitlines() if 'chargé en' in l]
    if a == b: return lvl, f'IDENTIQUE ({len(a)} octets ; C : {tc:.2f} s ; ' + ' / '.join(x.split(' chargé en ')[1] for x in ms) + ')'
    for (na, xa), (nb, xb) in zip(sections(a), sections(b)):
        if xa != xb:
            k = next((i for i in range(min(len(xa), len(xb))) if xa[i] != xb[i]), min(len(xa), len(xb)))
            return lvl, f'DIFFÉRENT : {na} (tailles {len(xa)}/{len(xb)}, premier octet différent {k:#x})'
    return lvl, 'DIFFÉRENT (structure)'


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('-') and not a.isdigit()]
    if not args:
        args = ['fix'] + sorted(d for d in os.listdir(M) if os.path.isdir(os.path.join(M, d)) and
                                any(f.lower() == d.lower() + '.lvl' for f in os.listdir(os.path.join(M, d))))
    ok = 0
    with ThreadPoolExecutor(J) as ex:
        for lvl, res in ex.map(one, args):
            print(f'{lvl:12s} {res}', flush=True); ok += res.startswith('IDENTIQUE')
    print(f'identiques : {ok} / {len(args)}')


if __name__ == '__main__':
    main()
