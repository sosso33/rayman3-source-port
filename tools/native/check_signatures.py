#!/usr/bin/env python3
"""check_signatures.py : compare chaque déclaration de fonction de src/ et port/ à sa définition, telles que le
compilateur les voit (LLVM IR, cible Windows x64). Signale :
  - un entier renvoyé plus étroit que déclaré (ubiU8 vu comme ubiU32) : ARM et PowerPC étendent la valeur, x86-64 laisse
    les bits hauts quelconques. « Fin d'animation ? » répondait ainsi au hasard sous Windows ;
  - un argument passé plus étroit qu'attendu (pointeur tronqué), ou flottants et entiers dans un autre ordre.
Les fonctions « void » vues avec un résultat ne sont que comptées. Code de sortie : 1 s'il y a un écart.
  python3 tools/native/check_signatures.py        (clang de Homebrew, mingw-w64, tools/native/windows_deps.sh ; ~10 s)

EN: check_signatures.py: compares each function declaration of src/ and port/ with its definition, as the compiler sees
them (LLVM IR, Windows x64 target). Reports:
  - an integer returned narrower than declared (ubiU8 seen as ubiU32): ARM and PowerPC extend the value, x86-64 leaves
    the upper bits undefined. "End of animation?" thus answered at random on Windows;
  - an argument passed narrower than expected (truncated pointer), or floats and integers in another order.
"void" functions seen with a result are only counted. Exit code: 1 if there is a mismatch.
  python3 tools/native/check_signatures.py        (Homebrew's clang, mingw-w64, tools/native/windows_deps.sh; ~10 s)"""
import collections, glob, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
BREW = os.environ.get('HOMEBREW_PREFIX', '/opt/homebrew')
CLANG = os.environ.get('CC', BREW + '/opt/llvm/bin/clang')
DEPS = os.environ.get('R3_WIN_DEPS', 'build/windows-deps/inst')
MINGW = os.environ.get('R3_MINGW_INCLUDE', BREW + '/opt/mingw-w64/toolchain-x86_64/x86_64-w64-mingw32/include')
BASE = [CLANG, '--target=x86_64-w64-windows-gnu', '-isystem', MINGW, '-S', '-emit-llvm', '-O0', '-w', '-o', '-',
        '-I' + DEPS + '/include']
GAME = ['-DR3_NATIVE', '-funsigned-char', '-fno-builtin', '-Isrc', '-D_Static_assert(a,b)=']
TYPE = re.compile(r'\b(void|i\d+|float|double|ptr)\b')


def ir(f):
    game = f.startswith(('src/', 'port/glue/'))
    r = subprocess.run(BASE + (GAME if game else ['-std=gnu17', '-Iport']) + [f], capture_output=True, text=True)
    return f, r.stdout, r.stderr if r.returncode else ''


def split(args):
    """arguments de premier niveau, jusqu'à la parenthèse fermante | EN: top-level arguments, up to the closing one"""
    out, depth, cur = [], 0, ''
    for c in args:
        if c == ')' and depth == 0:
            break
        depth += (c in '([{<') - (c in ')]}>')
        if c == ',' and depth == 0:
            out.append(cur); cur = ''
        else:
            cur += c
    return out + [cur] if cur.strip() else out


def signature(ret, args):
    t = TYPE.findall(re.sub(r'\([^)]*\)', '', ret))
    return t[-1] if t else '?', tuple(a.split()[0] for a in split(args))


def width(t):
    return int(t[1:]) if re.fullmatch(r'i\d+', t) else 64 if t == 'ptr' else 0


files = sorted(glob.glob('src/*/*.c') + glob.glob('port/glue/*.c') + glob.glob('port/*.c') + glob.glob('port/host/sdl3/*.c')
               + glob.glob('port/sound/common/*.c') + glob.glob('port/sound/sdl3/*.c') + glob.glob('port/video/common/*.c'))
defs, seen, errors = {}, collections.defaultdict(lambda: collections.defaultdict(set)), 0
with ThreadPoolExecutor(os.cpu_count() or 4) as ex:
    for f, text, err in ex.map(ir, files):
        if err:
            errors += 1
            print('compilation :', f, err.strip().splitlines()[0])
        for l in text.splitlines():
            m = re.match(r'define\s(.*?)@"?([\w$.]+)"?\((.*)$', l)
            if m:
                if 'internal' not in m.group(1):
                    defs[m.group(2)] = signature(m.group(1), m.group(3)), f
                continue
            m = re.search(r'(?:^declare|\bcall)\s(.*?)@"?([\w$.]+)"?\((.*)$', l)
            if m and not m.group(2).startswith('llvm.'):
                seen[m.group(2)][signature(m.group(1), m.group(3))].add(f)

bad = void = 0
for name, ((ret, args), where) in sorted(defs.items()):
    for (uret, uargs), users in seen.get(name, {}).items():
        why = []
        if ret == 'void' and uret != 'void':
            void += 1
        elif width(uret) > width(ret) > 0 or (uret != 'void' and (ret in ('float', 'double')) != (uret in ('float', 'double'))):
            why.append(f'renvoie {ret}, vu {uret}')
        for i, (u, d) in enumerate(zip(uargs, args)):
            if 0 < width(u) < width(d) or '...' not in (u, d) and (u in ('float', 'double')) != (d in ('float', 'double')):
                why.append(f'argument {i} : attend {d}, reçoit {u}')
        if why:
            bad += 1
            print(f'{name} ({where}) : {" ; ".join(why)} — {" ".join(sorted(users))}')
print(f'{len(defs)} fonctions, {bad} écart(s), {void} « void » vue(s) avec un résultat, {errors} fichier(s) non compilé(s)')
sys.exit(bool(bad or errors))
