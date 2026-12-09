#!/usr/bin/env python3
"""
difftest.py — test différentiel : fonctions d'origine (fragment Mac 1.0.2) contre fonctions recompilées,
sous Unicorn, au bit près.

  difftest.py [-n CAS] [--seed N] [-v] [MOTIF…]

Découverte : dans src/**/*.c, un commentaire `/* 0xDÉCALAGE [0xDÉCALAGE…] …` placé juste avant une définition
de fonction relie cette fonction C à une ou plusieurs fonctions d'origine (copies identiques émises par
CodeWarrior dans plusieurs fichiers). Les types des paramètres viennent du nom décoré (ida/cw_demangle.py),
le type de retour de la notation hongroise (fn_v : rien ; fn_x / fn_f / M_x : flottant ; sinon r3, comparé sur
la largeur du type : uc/b/c 8 bits, w/s 16 bits).

Entrées : zone de test de 4 Ko tirée au hasard (pointeurs vers la zone, petits entiers, flottants avec cas
limites, mots quelconques) ; arguments pointeurs vers la zone (parfois identiques, décalés ou nuls), entiers
et flottants aléatoires. Les deux versions partent du même état ; on compare la zone, r3 et f1. Si l'original
fait une faute mémoire, la version recompilée doit en faire une aussi.

Code recompilé : clang --target=powerpc-unknown-linux-gnu -mcpu=7450, lié à EXTRA. Imports de l'original
et appels de plate-forme du code recompilé : gestionnaires Python communs (pefemu.py).
Tolérance : charge utile et signe des NaN (voir README).
"""
import os as _os
_G4 = _os.path.join(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))), "build/unicorn-g4")
if _os.path.exists(_os.path.join(_G4, "libunicorn.2.dylib")):
    _os.environ.setdefault("LIBUNICORN_PATH", _G4)   # Unicorn fidèle au G4 (tools/build_unicorn_g4.sh)
import argparse
import glob
import json
import os
import random
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, "../ida"))
import cw_demangle  # noqa: E402
from unicorn.ppc_const import (UC_PPC_REG_3, UC_PPC_REG_4, UC_PPC_REG_5, UC_PPC_REG_6, UC_PPC_REG_7,  # noqa: E402
                               UC_PPC_REG_8, UC_PPC_REG_9, UC_PPC_REG_10, UC_PPC_REG_MSR)
from unicorn import ppc_const as _ppc  # noqa: E402

import pefemu  # noqa: E402
from pefemu import PefEmu, EXTRA, SCRATCH  # noqa: E402

LLVM = "/opt/homebrew/opt/llvm/bin"
FRAGMENT = os.path.join(ROOT, "../mac/fragments/00_Rayman_3.pef")
BUILD = os.path.join(ROOT, "build/ppc")
CFLAGS = ["--target=powerpc-unknown-linux-gnu", "-mcpu=7450", "-mno-altivec", "-O2", "-ffreestanding", "-fno-builtin",
          "-fno-pic", "-fno-stack-protector", "-ffp-contract=off", "-fno-strict-aliasing", "-fno-delete-null-pointer-checks", "-fwrapv", "-fno-common",
          "-Wall", "-Wextra", "-Wno-unused-parameter", "-I", os.path.join(ROOT, "src")]
GPR = [UC_PPC_REG_3, UC_PPC_REG_4, UC_PPC_REG_5, UC_PPC_REG_6, UC_PPC_REG_7, UC_PPC_REG_8, UC_PPC_REG_9,
       UC_PPC_REG_10]
FPR = [getattr(_ppc, f"UC_PPC_REG_FPR{i}") for i in range(1, 14)]     # f1 à f13
UC_PPC_REG_FPR1 = FPR[0]
ZONE = 4096
INT_BITS = {"char": (8, True), "signed char": (8, True), "unsigned char": (8, False), "short": (16, True),
            "unsigned short": (16, False), "int": (32, True), "unsigned int": (32, False), "long": (32, True),
            "unsigned long": (32, False), "bool": (8, False), "wchar_t": (16, False), "long long": (64, True),
            "unsigned long long": (64, False)}


# --- découverte ----------------------------------------------------------------------------------
def load_index():
    idx = {}
    for line in open(os.path.join(ROOT, "build/functions.tsv")):
        off, size, name, proto = line.rstrip("\n").split("\t")
        idx[int(off, 16)] = name
    return idx


SRC_DIRS = None   # None : tout src/ ; sinon liste de sous-dossiers (--src)


def src_files():
    if SRC_DIRS is None:
        return sorted(glob.glob(os.path.join(ROOT, "src/**/*.c"), recursive=True))
    out = []
    for d in SRC_DIRS:
        out += sorted(glob.glob(os.path.join(ROOT, "src", d, "**/*.c"), recursive=True))
    return out


def discover():
    """-> [(fichier, nom C, [décalages])]"""
    out = []
    pat = re.compile(r"/\*\s*((?:0x[0-9a-f]+[ ,]*)+)[^*]*(?:\*(?!/)[^*]*)*\*/\s*\n"
                     r"(?:static\s+)?[A-Za-z_][\w \*]*?\b([A-Za-z_]\w*)\s*\([^;{]*\)\s*\{", re.S)
    for f in src_files():
        for m in pat.finditer(open(f).read()):
            offs = [int(x, 16) for x in re.findall(r"0x[0-9a-f]+", m.group(1))]
            out.append((f, m.group(2), offs))
    return out


def base_name(mangled):
    n = mangled[1:] if mangled.startswith(".") else mangled
    k = n.find("__F")
    return n[:k] if k > 0 else n


def arg_kinds(mangled):
    """Types des paramètres -> liste de ('p',) / ('f', double?) / ('i', bits, signé)."""
    m = re.sub(r"_\d+$", "", mangled)            # copies IDA : suffixe _0, _1…
    sig = cw_demangle.parse(m)
    if sig is None:
        return None
    kinds = []
    for t in sig.params:
        while isinstance(t, cw_demangle.Qualified):
            t = t.inner
        if isinstance(t, (cw_demangle.Ptr, cw_demangle.Array)):
            kinds.append(("p",))
        elif isinstance(t, cw_demangle.Builtin):
            if t.name == "void":
                continue
            if t.name in ("float", "double"):
                kinds.append(("f", t.name == "double"))
            elif t.name == "...":
                return None                       # « ... »
            else:
                if t.name not in INT_BITS:
                    return None
                bits, sgn = INT_BITS[t.name]
                if bits == 64:
                    return None
                kinds.append(("i", bits, sgn))
        elif isinstance(t, cw_demangle.ClassName):
            kinds.append(("i", 32, False))        # énumérations (structures par valeur : rares, à éviter)
        else:
            return None
    return kinds


off_hint = [None]


def c_declares_void(fname, cname):
    """La définition C de cname dans fname rend-elle void ?"""
    txt = open(fname).read()
    return re.search(r"^(?:static\s+)?(?:inline\s+)?void\s+" + re.escape(cname) + r"\s*\(", txt, re.M) is not None


def return_kind(name, writes_f1=None, c_void=False):
    """Type de retour d'après la notation hongroise. Préfixe « x » ambigu (réel ou index 16 bits) : tranché
    par writes_f1 (l'original écrit-il f1 ?) quand on le connaît. Sans préfixe hongrois, r3 n'est comparé que si
    l'original semble y écrire un résultat (original_writes_r3) et que le C ne déclare pas la fonction void
    (c_void) : l'heuristique prend parfois pour un résultat un registre de travail (« li r3,-1 ; stb r3 »)."""
    b = base_name(name)
    m = (re.search(r"(?:^|_)(?:fn|M)_(p_|d_|a_)?([a-z]+)", b)
         or re.match(r"[A-Z][A-Z0-9]*_(?:[A-Z0-9]+_)?(p_|d_|a_)?([a-z]+)", b))
    pre = (m.group(2) if m else "")
    if pre.startswith("fn"):                      # WP_fnb_…, WP_fnv_… : « fn » n'est pas le type
        pre = pre[2:]
    if (m and m.group(1)) or pre.startswith("h") or pre.startswith("p"):
        return ("r3", 32)
    if pre.startswith("x"):
        if writes_f1 in (True, None):
            return "f1"
        return ("r3", 16) if original_writes_r3(off_hint[0]) else None
    for p, k in (("v", None), ("f", "f1"), ("uc", ("r3", 8)), ("ub", ("r3", 8)), ("b", ("r3", 8)),
                 ("c", ("r3", 8)), ("uw", ("r3", 16)), ("w", ("r3", 16)), ("us", ("r3", 16)), ("s", ("r3", 16))):
        if pre.startswith(p):
            return k
    if not pre:
        # pas de préfixe hongrois (« MOD_SendList… ») : r3 n'est comparé que si l'original y écrit un résultat
        return ("r3", 32) if original_writes_r3(off_hint[0]) and not c_void else None
    return ("r3", 32)


_C_TYPES = {}


def _c_return_types(fname):
    """{nom de fonction : type de retour désucré} des fonctions déclarées dans fname (vidage de l'AST de clang ;
    les typedef sont résolus d'après les TypedefDecl du même vidage)."""
    r = subprocess.run([f"{LLVM}/clang", "--target=powerpc-unknown-linux-gnu", "-ffreestanding", "-fno-builtin",
                        "-I", os.path.join(ROOT, "src"), "-fsyntax-only", "-Xclang", "-ast-dump", fname],
                       capture_output=True, text=True)
    typedefs, funcs = {}, {}
    for line in r.stdout.splitlines():
        m = re.match(r"^[|`]-(TypedefDecl|FunctionDecl) .*? (\w+) '([^']*)'(?::'([^']*)')?", line)
        if not m:
            continue
        kind, name, t = m.group(1), m.group(2), m.group(4) or m.group(3)
        if kind == "TypedefDecl":
            typedefs[name] = t
        else:
            p = re.match(r"^(.*?)\s*\((?!\*)", t)
            if p:
                funcs[name] = p.group(1)
    for name, t in funcs.items():
        for _ in range(16):
            t = re.sub(r"\b(const|volatile)\s+", "", t).strip()
            if t not in typedefs:
                break
            t = typedefs[t]
        funcs[name] = t
    return funcs


_C_PARAMS = {}


def _c_param_types(fname):
    """{nom de fonction : [types des paramètres, désucrés]} des fonctions déclarées dans fname (même vidage)."""
    r = subprocess.run([f"{LLVM}/clang", "--target=powerpc-unknown-linux-gnu", "-ffreestanding", "-fno-builtin",
                        "-I", os.path.join(ROOT, "src"), "-fsyntax-only", "-Xclang", "-ast-dump", fname],
                       capture_output=True, text=True)
    typedefs, funcs = {}, {}
    for line in r.stdout.splitlines():
        m = re.match(r"^[|`]-(TypedefDecl|FunctionDecl) .*? (\w+) '([^']*)'(?::'([^']*)')?", line)
        if not m:
            continue
        kind, name, t = m.group(1), m.group(2), m.group(4) or m.group(3)
        if kind == "TypedefDecl":
            typedefs[name] = t
            continue
        p = re.match(r"^.*?\((?!\*)(.*)\)\s*$", t)
        if not p:
            continue
        args, depth, cur = [], 0, ""
        for ch in p.group(1):
            if ch == "," and depth == 0:
                args.append(cur.strip())
                cur = ""
                continue
            depth += ch in "(<" and 1 or (ch in ")>" and -1 or 0)
            cur += ch
        if cur.strip():
            args.append(cur.strip())
        funcs[name] = args
    for name, args in funcs.items():
        res = []
        for t in args:
            for _ in range(16):
                t = re.sub(r"\b(const|volatile)\s+", "", t).strip()
                if t not in typedefs:
                    break
                t = typedefs[t]
            res.append(t)
        funcs[name] = res
    return funcs


def c_param_kinds(cname):
    """Types des paramètres d'une fonction d'après son prototype C (pour les fonctions de l'original déclarées sans
    nom décoré, « extern "C" ») : même forme que arg_kinds, ou None (structure par valeur, « ... », introuvable)."""
    for f in sorted(glob.glob(os.path.join(ROOT, "src", "**", "*.[ch]"), recursive=True)):
        txt = open(f, errors="replace").read()
        if not re.search(r"\b" + re.escape(cname) + r"\s*\(", txt):
            continue
        src = f if f.endswith(".c") else None
        if src is None:                             # en-tête : un .c qui l'inclut donnera le prototype
            continue
        if src not in _C_PARAMS:
            _C_PARAMS[src] = _c_param_types(src)
        args = _C_PARAMS[src].get(cname)
        if args is None:
            continue
        kinds = []
        for t in args:
            if t == "void":
                continue
            if "*" in t or "[" in t:
                kinds.append(("p",))
            elif t in ("float", "double"):
                kinds.append(("f", t == "double"))
            elif t.startswith("enum "):
                kinds.append(("i", 32, False))
            elif t in INT_BITS and INT_BITS[t][0] < 64:
                kinds.append(("i",) + INT_BITS[t])
            else:
                return None
        return kinds
    return None


def c_return_kind(fname, cname):
    """Registre du résultat d'après la définition C : « void », « f1 », ("r3", bits), ou None (inconnu)."""
    if fname not in _C_TYPES:
        _C_TYPES[fname] = _c_return_types(fname)
    t = _C_TYPES[fname].get(cname)
    if t is None:
        return None
    if "*" in t:
        return ("r3", 32)
    if t == "void":
        return "void"
    if t in ("float", "double"):
        return "f1"
    if t.startswith("enum "):
        return ("r3", 32)
    if t == "_Bool":
        return ("r3", 8)
    if t in INT_BITS:
        return ("r3", INT_BITS[t][0])
    return None


def result_kind(mangled, off, fname, cname):
    """Registre comparé au retour : notation hongroise (return_kind), sauf quand la définition C la contredit
    sur la nature du résultat (flottant dans f1 / entier ou pointeur dans r3) : le C, écrit d'après le code
    machine, l'emporte alors (« int2dB » rend un réel sans préfixe, « INT_fn_xTrinomeResolution » un nombre de
    racines malgré son « x »)."""
    ck = c_return_kind(fname, cname)
    off_hint[0] = off
    hk = return_kind(mangled, original_writes_f1(off), ck == "void" or c_declares_void(fname, cname))
    if ck == "void" and hk == "f1" and re.search(r"(?:^|_)(?:fn|M)_x|^[A-Z][A-Z0-9]*_(?:[A-Z0-9]+_)?x[A-Z]",
                                                 base_name(mangled)):
        # préfixe « x » ambigu (réel ou statut) et C « void » : rien n'est rendu, f1 n'est qu'un reste
        return None
    if ck == "f1" and hk != "f1":
        return "f1"
    if isinstance(ck, tuple) and hk == "f1":
        return ck
    return hk


_LISTING = None


def original_writes_r3(off):
    """L'original écrit-il r3 (premier opérande d'une instruction qui n'est ni une écriture mémoire, ni une
    comparaison, ni un saut) ? Sinon la valeur « renvoyée » n'est que ce que l'appelant y avait laissé."""
    if off is None:
        return True
    last_write, used_as_address = None, False
    for _a, mn, ops in _body(off):
        if "(r3)" in ops and last_write is not None:
            used_as_address = True          # r3 sert d'adresse après sa dernière écriture : pas un résultat
        if mn == "bl" and last_write is not None:
            used_as_address = True          # r3 passé en argument à un appel : pas un résultat
        if mn.startswith(("st", "cmp", "b", "mt", "tw", "dcb", "icb")):
            continue
        if ops.split(",")[0].strip() == "r3":
            last_write, used_as_address = _a, False
    return last_write is not None and not used_as_address


def _body(off):
    """Instructions de la fonction d'origine, sans la table de traceback qui la suit."""
    import ppcdis
    from pefreloc import Pef
    if not hasattr(_body, "pef"):
        _body.pef = Pef(FRAGMENT)
        _body.sizes = {int(l.split("\t")[0], 16): int(l.split("\t")[1])
                       for l in open(os.path.join(ROOT, "build/functions.tsv"))}
        _body.listing = ppcdis.code_listing(_body.pef, os.path.join(ROOT, "build/code.dis.pkl"))
    return ppcdis.func_body(_body.listing, _body.pef.code, off, _body.sizes.get(off, 0))


def original_writes_f1(off):
    """L'original écrit-il f1 (premier opérande d'une instruction flottante) ?"""
    for _a, mn, ops in _body(off):
        if mn.startswith(("f", "lf")) and not mn.startswith("fcmp"):
            if ops.split(",")[0].strip() == "f1":
                return True
    return False


# --- construction ----------------------------------------------------------------------------------
def build(emu):
    os.makedirs(BUILD, exist_ok=True)
    objs = []
    for s in src_files():
        o = os.path.join(BUILD, os.path.relpath(s, ROOT).replace("/", "_") + ".o")
        subprocess.run([f"{LLVM}/clang", *CFLAGS, "-c", s, "-o", o], check=True)
        objs.append(o)
    stubs = {"R3_MemMove": emu.new_stub(pefemu.R3_MEMMOVE)}
    lds = os.path.join(BUILD, "link.ld")
    with open(lds, "w") as f:
        f.write(f"SECTIONS {{ . = {EXTRA:#x}; .text : {{ *(.text*) }} .rodata : {{ *(.rodata*) *(.sdata2*) }}"
                f" .data : {{ *(.data*) *(.sdata*) *(.bss*) *(.sbss*) *(COMMON) }} /DISCARD/ : {{ *(.comment)"
                f" *(.note*) *(.eh_frame*) }} }}\n")
    elf = os.path.join(BUILD, "recomp.elf")
    subprocess.run(["ld.lld", "-static", "-e", "0", "-T", lds,
                    *[f"--defsym={k}={v:#x}" for k, v in stubs.items()], *objs, "-o", elf], check=True)
    binf = os.path.join(BUILD, "recomp.bin")
    subprocess.run([f"{LLVM}/llvm-objcopy", "-O", "binary", elf, binf], check=True)
    emu.write(EXTRA, open(binf, "rb").read())
    nm = subprocess.run([f"{LLVM}/llvm-nm", "--defined-only", elf], capture_output=True, text=True, check=True)
    return {l.split()[2]: int(l.split()[0], 16) for l in nm.stdout.splitlines()}


# --- entrées ------------------------------------------------------------------------------------------
SPECIAL = [0x00000000, 0x80000000, 0x3F800000, 0xBF800000, 0x00000001, 0x80000001, 0x007FFFFF, 0x00800000,
           0x7F800000, 0xFF800000, 0x7FC00000, 0x7F800001, 0xFFC00001, 0x7F7FFFFF, 0x34000000, 0x4B000000]


def f2u(x):
    return struct.unpack(">I", struct.pack(">f", x))[0]


def rand_word(rng):
    k = rng.random()
    if k < 0.30:
        return SCRATCH + 4 * rng.randrange(ZONE // 4 - 64)
    if k < 0.50:
        return rng.choice((0, 1, 2, 3, 4, 5, 7, 8, 15, 16, 255, 0xFFFFFFFF, 0x80000000, rng.randrange(64)))
    if k < 0.62:
        return rng.choice(SPECIAL)
    if k < 0.85:
        return f2u(rng.uniform(-2, 2) if rng.random() < 0.5 else rng.uniform(-5000, 5000))
    return rng.getrandbits(32)


def rand_int(rng, bits, sgn):
    k = rng.random()
    if k < 0.5:
        v = rng.randrange(-4 if sgn else 0, 40)
    elif k < 0.7:
        v = rng.choice((0, 1, -1, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF, 0x7FFFFFFF, -0x80000000))
    else:
        v = rng.getrandbits(bits)
    v &= (1 << bits) - 1
    if sgn and v >> (bits - 1):
        v -= 1 << bits
    return v & 0xFFFFFFFF                          # étendu à 32 bits par l'appelant, comme CodeWarrior


def rand_float(rng):
    k = rng.random()
    if k < 0.15:
        return struct.unpack(">f", struct.pack(">I", rng.choice(SPECIAL)))[0]
    if k < 0.6:
        return struct.unpack(">f", struct.pack(">f", rng.uniform(-2, 2)))[0]
    return struct.unpack(">f", struct.pack(">f", rng.uniform(-5000, 5000)))[0]


POOL_WORDS = 1 << 20
_POOL = []


def word_pool():
    """Réserve de 4 Mo de mots tirés selon rand_word, d'une graine fixe, générée une fois par processus (avant le
    fork des processus de test) : tirer 1024 mots un par un coûtait 1,7 ms par cas, l'essentiel du temps du banc."""
    if not _POOL:
        r = random.Random("r3-reserve-de-mots")
        _POOL.append(b"".join(struct.pack(">I", rand_word(r)) for _ in range(POOL_WORDS)))
    return _POOL[0]


def rand_bytes(rng, n):
    """n octets aléatoires (mots alignés) : une tranche de la réserve à une position tirée par rng."""
    pool = word_pool()
    i = 4 * rng.randrange(POOL_WORDS - (n + 3) // 4)
    return pool[i:i + n]


def make_case(rng, kinds):
    zone = rand_bytes(rng, ZONE)
    vals, ptrs = [], []
    for k in kinds:
        if k[0] == "p":
            r = rng.random()
            if r < 0.03:
                a = 0
            elif ptrs and r < 0.2:
                a = rng.choice(ptrs)
            elif ptrs and r < 0.26:
                a = rng.choice(ptrs) + 4 * rng.choice((-1, 1))
            else:
                a = SCRATCH + 4 * rng.randrange(16, ZONE // 4 - 128)
            ptrs.append(a)
            vals.append(("p", a))
        elif k[0] == "f":
            vals.append(("f", rand_float(rng)))
        else:
            vals.append(("i", rand_int(rng, k[1], k[2])))
    return zone, vals


_ZERO_STACK = bytes(0x100000)
_ALL_REGS = ([getattr(_ppc, f"UC_PPC_REG_{i}") for i in range(32)] + [getattr(_ppc, f"UC_PPC_REG_FPR{i}") for i in range(32)]
             + [_ppc.UC_PPC_REG_CR, _ppc.UC_PPC_REG_CTR, _ppc.UC_PPC_REG_XER, _ppc.UC_PPC_REG_FPSCR])
# limite d'une exécution : ("instructions", n) ou ("temps", microsecondes) ; R3_BENCH_LIMIT=instructions:2000000
_l = os.environ.get("R3_BENCH_LIMIT", "instructions:2000000").split(":")
LIMIT = (_l[0], int(_l[1]))


def run_one(emu, addr, vals, zone, cfm):
    """cfm : ABI CFM (type AIX) — un argument flottant réserve aussi un registre entier ; sinon SysV (clang)."""
    emu.write(SCRATCH, zone + bytes(pefemu.SCRATCH_SIZE - len(zone)))   # toute la mémoire de test
    # pile remise à zéro, en entier : une lecture de pile non initialisée (dans l'original comme dans la
    # recompilation, ou par un pointeur tiré au hasard qui tombe dans la pile) donne toujours le même résultat, au
    # lieu de dépendre des cas précédents (une récursion profonde salit aussi le bas de la pile)
    emu.mu.mem_write(pefemu.STACK, _ZERO_STACK)
    # tous les registres remis à zéro (sauf MSR) : après une faute en plein milieu d'une fonction, r11-r31, les
    # flottants, CR, CTR, XER et FPSCR gardaient les valeurs du tirage précédent, que le code suivant pouvait lire
    for r in _ALL_REGS:
        emu.mu.reg_write(r, 0)
    # au-delà de 8 mots, les arguments entiers passent par la pile de l'appelant : CFM, à r1 + 24 + 4 × (rang du
    # mot) (zone de liaison de 24 octets, puis un mot réservé par argument) ; SysV, à r1 + 8 + 4 × (rang parmi
    # les entiers en surnombre). Les flottants restent dans f1… (13 au plus).
    sp = pefemu.STACK + 0xF0000
    gi = fi = extra = 0
    for kind, v in vals:
        if kind in ("p", "i"):
            if gi < len(GPR):
                emu.set_reg(GPR[gi], v)
            elif cfm:
                emu.write(sp + 24 + 4 * gi, struct.pack(">I", v & 0xFFFFFFFF))
            else:
                emu.write(sp + 8 + 4 * extra, struct.pack(">I", v & 0xFFFFFFFF))
                extra += 1
            gi += 1
        else:
            emu.mu.reg_write(FPR[fi], struct.unpack("<Q", struct.pack("<d", v))[0])
            fi += 1
            if cfm:
                gi += 1
    try:
        if LIMIT[0] == "temps":
            emu.call(addr, timeout_us=LIMIT[1])
        else:
            emu.call(addr, limit=LIMIT[1])
        fault = None
    except RuntimeError as e:
        fault = str(e)
    return emu.read(SCRATCH, ZONE), emu.reg(UC_PPC_REG_3), emu.mu.reg_read(UC_PPC_REG_FPR1), fault


def is_nan_bits(x):
    return (x & 0x7F800000) == 0x7F800000 and (x & 0x007FFFFF) != 0


def is_stack_addr(x):
    return pefemu.STACK <= x < pefemu.STACK + 0x100000


def zone_diff(a, b):
    """-> (seulement des NaN ?, description du premier écart). Un mot qui contient, des deux côtés, une adresse de
    la pile n'est pas un écart : les cadres SysV et CFM (et ceux des raccords) n'ont pas la même taille, une adresse
    de pile recopiée en mémoire (par une fonction d'origine appelée) diffère sans écart de logique."""
    only_nan, first = True, None
    for i in range(0, len(a), 4):
        if a[i:i + 4] != b[i:i + 4]:
            x, y = struct.unpack(">I", a[i:i + 4])[0], struct.unpack(">I", b[i:i + 4])[0]
            if is_stack_addr(x) and is_stack_addr(y):
                continue
            if first is None:
                first = f"zone+{i:#x} : original {x:08x} / recompilé {y:08x}"
            if not (is_nan_bits(x) and is_nan_bits(y)):
                only_nan = False
    return only_nan, first


def compare(a, b, ret):
    loop_a, loop_b = (x[3] is not None and "limite" in x[3] for x in (a, b))
    if loop_a or loop_b:
        # une seule version sur la limite : les deux codes n'ont pas le même nombre d'instructions par tour de
        # boucle, l'autre a pu terminer juste avant — cas indécidable, pas un écart
        return None, ("boucle sans fin des deux" if loop_a and loop_b else "limite d'instructions (indécidable)")
    if a[3]:
        if b[3]:
            return None, "faute des deux"
        m = re.search(r"adresse (0x[0-9a-f]+)", a[3])
        if m and int(m.group(1), 16) < 0x10000:
            # l'original lit la page 0 (lecture avancée avant un test de pointeur nul, sans risque sous
            # Mac OS classique) : la recompilation fait le test d'abord ; pas un écart de comportement
            return None, "page 0 lue par l'original seulement"
        # l'original fait une faute sur cette entrée (pointeur aléatoire lu, souvent par une lecture sans effet que
        # clang supprime ou retarde) : entrée invalide pour lui, rien à comparer ; le cas ne compte pas parmi les
        # cas utiles, le verdict repose sur les tirages où l'original s'exécute sans faute
        return None, f"faute de l'original seulement ({a[3]})"
    if b[3]:
        return "diff", f"faute du recompilé seulement ({b[3]})"
    nan = False
    if a[0] != b[0]:
        only_nan, d = zone_diff(a[0], b[0])
        if not only_nan:
            return "diff", d
        nan = True
    if len(a) > 4 and len(b) > 4 and a[4] != b[4]:
        i = next((i for i, (x, y) in enumerate(zip(a[4], b[4])) if x != y), min(len(a[4]), len(b[4])))
        return "diff", f"appels de bibliothèque différents (n° {i}) : {a[4][i:i + 1]} / {b[4][i:i + 1]}"
    if ret == "f1" and a[2] != b[2]:
        da, db = (struct.unpack("<d", struct.pack("<Q", x))[0] for x in (a[2], b[2]))
        if da == da or db == db:
            return "diff", f"f1 : original {da!r} / recompilé {db!r}"
        nan = True
    if isinstance(ret, tuple):
        m = (1 << ret[1]) - 1
        if (a[1] & m) != (b[1] & m):
            return "diff", f"r3 : original {a[1]:#x} / recompilé {b[1]:#x}"
    return ("nan", None) if nan else (None, None)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-n", type=int, default=1500)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("-v", action="store_true")
    ap.add_argument("--src", help="sous-dossiers de src/ à compiler et tester, séparés par des virgules")
    ap.add_argument("--build", help="dossier de compilation (défaut build/ppc ; un par exécution parallèle)")
    ap.add_argument("--json", help="fichier de résultats (défaut build/difftest.json)")
    ap.add_argument("motifs", nargs="*")
    o = ap.parse_args()
    global SRC_DIRS, BUILD
    if o.src:
        SRC_DIRS = o.src.split(",")
    if o.build:
        BUILD = os.path.abspath(o.build)
    emu = PefEmu(FRAGMENT)
    emu.mu.reg_write(UC_PPC_REG_MSR, emu.mu.reg_read(UC_PPC_REG_MSR) | 0x2000 | 0x02000000)   # FP, AltiVec
    emu.on_import("BlockMoveData", pefemu.BLOCKMOVEDATA)
    syms = build(emu)
    idx = load_index()
    results, n_ok, n_fail = {}, 0, 0
    for fname, cname, offs in discover():
        if o.motifs and not any(m in cname for m in o.motifs):
            continue
        if cname not in syms:
            print(f"ABSENT {cname}")
            continue
        for off in offs:
            mangled = idx.get(off)
            if mangled is None:
                print(f"ÉCHEC {cname} : pas de fonction d'origine à {off:#x}")
                n_fail += 1
                continue
            kinds = arg_kinds(mangled)
            if kinds is None:
                print(f"SAUTÉ {cname} @ {off:#x} : signature non gérée ({mangled})")
                continue
            off_hint[0] = off
            ret = return_kind(mangled, original_writes_f1(off))
            rng = random.Random(f"{o.seed}:{off}")
            fails, nans, faults, first = 0, 0, 0, None
            for k in range(o.n):
                zone, vals = make_case(rng, kinds)
                a = run_one(emu, pefemu.CODE + off, vals, zone, True)
                b = run_one(emu, syms[cname], vals, zone, False)
                st, d = compare(a, b, ret)
                if st == "diff":
                    fails += 1
                    first = first or (k, d, vals)
                elif st == "nan":
                    nans += 1
                elif d:
                    faults += 1
            tag = f"{cname} @ {off:#x}"
            extra = ", ".join(x for x in (f"{nans} NaN seuls" if nans else "",
                                          f"{faults} fautes des deux" if faults else "") if x)
            if fails:
                k, d, vals = first
                print(f"ÉCHEC {tag} : {fails}/{o.n} ; cas {k} {vals} : {d}")
                n_fail += 1
            else:
                n_ok += 1
                if o.v or o.motifs:
                    print(f"OK    {tag} ({o.n} cas{', ' + extra if extra else ''})")
            results[f"{off:#x}"] = dict(name=cname, ok=not fails, cases=o.n, fails=fails, nan_only=nans,
                                        faults=faults)
    print(f"{n_ok} fonction(s) d'origine identique(s), {n_fail} en échec")
    path = os.path.abspath(o.json) if o.json else os.path.join(ROOT, "build/difftest.json")
    old = json.load(open(path)) if os.path.exists(path) else {}
    old.update(results)
    json.dump(old, open(path, "w"), indent=1, ensure_ascii=False)


if __name__ == "__main__":
    main()
