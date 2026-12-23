#!/usr/bin/env python3
"""
icall.py — appels par pointeur de fonction du code recompilé, au banc (difftest2.py et snaptest.py).

Dans le jeu, un pointeur de fonction est l'adresse d'un vecteur de transition CFM (mot de code, puis TOC) ; le code
d'origine l'appelle par __ptr_glue (r12 = vecteur). Le code recompilé, lui, est du C ordinaire : `p_fn(a, b)`.
Pour le banc seulement, son assembleur est retouché (icall_asm) :
  - `bctrl` (appel indirect) devient `bl __r3_icall` : le gestionnaire Python lit la cible dans CTR ; fonction
    recompilée : saut direct ; sinon vecteur de transition : arguments recalés SysV -> CFM (d'après le nom décoré de
    la fonction visée ; inconnu : 8 mots de registres et 8 de pile recopiés tels quels), r2 = TOC du vecteur, retour
    par __r3_icall_ret qui rétablit r1, r2 et le retour ;
  - l'adresse d'une fonction (`NOM@ha` / `NOM@l`, `.long NOM`) devient `__tv_NOM`, défini par le banc comme le
    vecteur de transition de la fonction d'origine : les pointeurs que le code recompilé range en mémoire ou compare
    sont ceux du jeu.
Le code recompilé compilé normalement (hors banc) n'est pas concerné.

EN: icall.py — function pointer calls of the rewritten code, on the test bench (difftest2.py and snaptest.py).

In the game, a function pointer is the address of a CFM transition vector (code word, then TOC); the original
code calls it through __ptr_glue (r12 = vector). The rewritten code is ordinary C: `p_fn(a, b)`.
For the test bench only, its assembly is patched (icall_asm):
  - `bctrl` (indirect call) becomes `bl __r3_icall`: the Python handler reads the target in CTR; rewritten
    function: direct jump; otherwise transition vector: arguments realigned SysV -> CFM (from the decorated
    name of the target function; unknown: 8 register words and 8 stack words copied as is), r2 = TOC of the
    vector, return through __r3_icall_ret which restores r1, r2 and the return;
  - the address of a function (`NAME@ha` / `NAME@l`, `.long NAME`) becomes `__tv_NAME`, defined by the bench
    as the transition vector of the original function: the pointers that the rewritten code stores in memory
    or compares are those of the game.
The rewritten code compiled normally (outside the bench) is not affected.
"""
import re
import struct

from unicorn import UcError
from unicorn import ppc_const as P

FRAME = 256


def icall_asm(txt, funcs):
    """Assembleur retouché (voir en tête). funcs : noms de fonctions (recompilées ou d'origine).
    EN: Patched assembly (see header). funcs: names of functions (rewritten or original)."""
    txt = re.sub(r"^(\s*)bctrl\s*$", r"\1bl __r3_icall", txt, flags=re.M)

    def ref(mo):
        return ("__tv_" + mo.group(1) if mo.group(1) in funcs else mo.group(1)) + mo.group(2)
    txt = re.sub(r"(?<![\w.$])([A-Za-z_][\w.$]*)(@(?:ha|h|l)\b)", ref, txt)
    txt = re.sub(r"^(\s*\.long\s+)([A-Za-z_][\w.$]*)\b",
                 lambda mo: mo.group(1) + ("__tv_" + mo.group(2) if mo.group(2) in funcs else mo.group(2)),
                 txt, flags=re.M)
    return txt


def original_tvs(pef):
    """Décalage de code d'une fonction -> décalage, dans la section de données, de son vecteur de transition
    (mot de code suivi du TOC, données + 0x8000).

    EN: Code offset of a function -> offset, in the data section, of its transition vector
    (code word followed by the TOC, data + 0x8000)."""
    out = {}
    for a, (kind, v) in sorted(pef.relocs.items()):
        if kind == "code" and pef.relocs.get(a + 4) == ("data", 0x8000):
            out.setdefault(v, a)
    return out


class IndirectCalls:
    """État des appels indirects d'une machine. kinds_of(adresse de code) -> paramètres (difftest.arg_kinds) ou
    None ; is_recomp(adresse) -> vrai pour le code recompilé.

    EN: State of the indirect calls of a machine. kinds_of(code address) -> parameters (difftest.arg_kinds) or
    None; is_recomp(address) -> true for rewritten code."""

    def __init__(self, kinds_of, is_recomp):
        self.kinds_of = kinds_of
        self.is_recomp = is_recomp
        self.stack = []

    def reset(self):
        self.stack = []

    def call(self, emu):
        mu = emu.mu
        t = mu.reg_read(P.UC_PPC_REG_CTR)
        if self.is_recomp(t):
            mu.reg_write(P.UC_PPC_REG_PC, t)
            return
        try:
            code, toc = struct.unpack(">II", bytes(emu.read(t, 8)))
        except (UcError, RuntimeError):
            mu.reg_write(P.UC_PPC_REG_PC, 0)     # comme __ptr_glue de l'original : faute à la lecture du vecteur | EN: like the original's __ptr_glue: fault on reading the vector
            return
        self.enter(emu, code, toc, self.kinds_of(code))

    def enter(self, emu, code, toc, kinds):
        """Appel CFM de `code` (TOC `toc`) avec les arguments SysV courants, recalés d'après `kinds` : « i » mot
        entier, « f » flottant (reste dans f1…, réserve un mot), « D » double d'une fonction à nombre variable
        d'arguments (CFM : ses deux mots aussi dans les registres entiers ou la pile, que lit va_arg). kinds None :
        8 mots de registres et 8 de pile recopiés tels quels.

        EN: CFM call of `code` (TOC `toc`) with the current SysV arguments, realigned according to `kinds`: "i" integer
        word, "f" float (stays in f1…, reserves a word), "D" double of a function with a variable number of
        arguments (CFM: its two words also in the integer registers or the stack, which va_arg reads). kinds None:
        8 register words and 8 stack words copied as is."""
        mu = emu.mu
        sp = mu.reg_read(P.UC_PPC_REG_1)
        nsp = sp - FRAME
        gpr = [mu.reg_read(getattr(P, f"UC_PPC_REG_{3 + i}")) for i in range(8)]

        def sysv(i):
            return gpr[i] if i < 8 else struct.unpack(">I", bytes(emu.read(sp + 8 + 4 * (i - 8), 4)))[0]
        if kinds is None:
            kinds = ["i"] * 16
        out, gs, gc, fs = {}, 0, 0, 0
        for k in kinds:
            if k[0] == "D":
                bits = mu.reg_read(getattr(P, f"UC_PPC_REG_FPR{1 + fs}")) if fs < 8 else 0
                out[gc], out[gc + 1] = bits >> 32, bits & 0xFFFFFFFF
                gc += 2
                fs += 1
                continue
            if k[0] == "f":                     # un flottant réserve un mot sous CFM (et reste dans f1…) | EN: a float reserves a word under CFM (and stays in f1…)
                gc += 1
                fs += 1
                continue
            out[gc] = sysv(gs)
            gs += 1
            gc += 1
        emu.write(nsp, struct.pack(">I", sp))
        for k, v in out.items():
            if k < 8:
                mu.reg_write(getattr(P, f"UC_PPC_REG_{3 + k}"), v)
            else:
                emu.write(nsp + 24 + 4 * k, struct.pack(">I", v))
        self.stack.append((mu.reg_read(P.UC_PPC_REG_LR), mu.reg_read(P.UC_PPC_REG_2), sp))
        mu.reg_write(P.UC_PPC_REG_1, nsp)
        mu.reg_write(P.UC_PPC_REG_2, toc)
        mu.reg_write(P.UC_PPC_REG_LR, self.ret_addr)
        mu.reg_write(P.UC_PPC_REG_PC, code)

    def ret(self, emu):
        lr, r2, sp = self.stack.pop()
        emu.mu.reg_write(P.UC_PPC_REG_1, sp)
        emu.mu.reg_write(P.UC_PPC_REG_2, r2)
        emu.mu.reg_write(P.UC_PPC_REG_PC, lr)

    # __r3_icall est défini dans l'image recompilée elle-même (STUB_ASM) : un `bl` vers un code lointain passerait
    # par un relais de l'éditeur de liens qui écrase CTR, donc la cible
    # EN: __r3_icall is defined in the rewritten image itself (STUB_ASM): a `bl` to distant code would go through a
    # linker veneer that clobbers CTR, hence the target
    STUB_ASM = ".globl __r3_icall\n__r3_icall:\n  trap\n"

    def install(self, emu):
        """Retour par emu.new_stub (atteint par blr : pas de limite de portée).
        EN: Return through emu.new_stub (reached by blr: no range limit)."""
        self.ret_addr = emu.new_stub(self.ret)

    def hook(self, emu, addr):
        """Gestionnaire posé sur __r3_icall, une fois l'image liée (adresse addr).
        EN: Handler set on __r3_icall, once the image is linked (address addr)."""
        from unicorn import UC_HOOK_CODE
        emu.mu.hook_add(UC_HOOK_CODE, lambda mu, a, size, user: self.call(emu), begin=addr, end=addr)


def compile_sources(dt, extra_flags=()):
    """Compile src/ pour le banc : assembleur retouché par icall_asm. Rend les objets.
    EN: Compiles src/ for the bench: assembly patched by icall_asm. Returns the objects."""
    import os
    import subprocess
    asms = []
    for s in dt.src_files():
        a = os.path.join(dt.BUILD, os.path.relpath(s, dt.ROOT).replace("/", "_") + ".s")
        subprocess.run([f"{dt.LLVM}/clang", *dt.CFLAGS, "-fno-optimize-sibling-calls", *extra_flags, "-S", s, "-o",
                        a], check=True)
        asms.append(a)
    return asms


def assemble(dt, asms, funcs):
    import re as _re
    import subprocess
    objs = []
    for a in asms:
        funcs = funcs | set(_re.findall(r"^\s*\.type\s+([\w.$]+),@function", open(a).read(), _re.M))
    for a in asms:
        txt = icall_asm(open(a).read(), funcs)
        open(a, "w").write(txt)
        o = a[:-2] + ".o"
        subprocess.run([f"{dt.LLVM}/clang", "--target=powerpc-unknown-linux-gnu", "-mcpu=7450", "-c", a, "-o", o],
                       check=True)
        objs.append(o)
    return objs
