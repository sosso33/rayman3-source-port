#!/usr/bin/env python3
"""
snaptest.py — banc différentiel sur des états de jeu réels, capturés dans rosetta-ppc (rppc).

  snaptest.py [--snap DIR] [--src mod,…] [--build DIR] [--json FICHIER] [MOTIF…]

Capture (rppc, option locale RPPC_SNAPSHOT_PC, voir docs/decompilation.md) : à l'entrée d'une fonction du jeu, registres du thread
et toute la mémoire lisible du processus (pages partagées entre instantanés). DIR/<adresse>_<n>/regs.txt,
pages.txt ; DIR/pages/<empreinte>.

Rejeu, pour chaque instantané d'une fonction recompilée :
  - la mémoire est rechargée dans Unicorn (Unicorn fidèle au G4) aux mêmes adresses et avec les mêmes droits ;
  - l'original est exécuté avec les registres capturés (ABI CFM), jusqu'au retour ;
  - la mémoire est restaurée, puis la version recompilée est exécutée (ABI SysV : arguments recalés d'après le
    nom décoré) ; ses globales sont liées aux adresses réelles des données, ses appels vers des fonctions non
    recompilées vont au code d'origine (raccord SysV -> CFM), ses appels de bibliothèque (memmove, strlen…) au
    vrai code de la bibliothèque présent dans l'instantané, par son vecteur de transition ;
  - comparaison : toutes les écritures en mémoire hors de la pile (au-dessous de r1 et zone de liaison et de
    paramètres de l'appelant exclues), puis r3 / f1 selon le type de retour (règles de difftest.py).
Appel système (sc) ou instruction inconnue : faute. Une fonction est identique si tous ses instantanés le sont et
qu'au moins un s'exécute sans faute dans l'original.

EN: snaptest.py — differential test bench on real game states, captured in rosetta-ppc (rppc).

  snaptest.py [--snap DIR] [--src mod,…] [--build DIR] [--json FILE] [PATTERN…]

Capture (rppc, local option RPPC_SNAPSHOT_PC, see docs/decompilation.md): on entry to a game function, thread registers and
all readable memory of the process (pages shared between snapshots). DIR/<adresse>_<n>/regs.txt, pages.txt;
DIR/pages/<empreinte>.

Replay, for each snapshot of a rewritten function:
  - memory is reloaded into Unicorn (Unicorn faithful to the G4) at the same addresses and with the same
    permissions;
  - the original is run with the captured registers (CFM ABI), up to the return;
  - memory is restored, then the rewritten version is run (SysV ABI: arguments realigned from the decorated
    name); its globals are linked to the real addresses of the data, its calls to functions not rewritten go
    to the original code (SysV -> CFM glue), its library calls (memmove, strlen…) to the real library code
    present in the snapshot, through its transition vector;
  - comparison: all memory writes outside the stack (below r1 and the caller's linkage and parameter area
    excluded), then r3 / f1 according to the return type (rules of difftest.py).
System call (sc) or unknown instruction: fault. A function is identical if all its snapshots are and at least
one runs without fault in the original.
"""
import argparse
# mise au point : R3_TRACE_ADDR=adresse ou début:fin (hexadécimal) : écritures qui touchent cette zone
# EN: debugging: R3_TRACE_ADDR=address or start:end (hexadecimal): writes that touch this area
_TR = __import__("os").environ.get("R3_TRACE_ADDR", "")
_TRACE = (int(_TR.split(":")[0], 16), int(_TR.split(":")[-1], 16) + 1) if _TR else None
import glob
import json
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import difftest as dt  # noqa: E402  (charge l'Unicorn fidèle au G4)
import difftest2 as d2  # noqa: E402
import platform_handlers  # noqa: E402
import icall  # noqa: E402
import imports  # noqa: E402
from pefreloc import Pef  # noqa: E402
from unicorn import (Uc, UC_ARCH_PPC, UC_MODE_PPC32, UC_MODE_BIG_ENDIAN, UC_PROT_ALL, UC_PROT_READ,  # noqa: E402
                     UC_PROT_EXEC, UC_HOOK_MEM_WRITE, UC_HOOK_INTR, UC_HOOK_MEM_INVALID, UC_HOOK_CODE, UcError,
                     UC_MEM_READ_UNMAPPED, UC_MEM_WRITE_UNMAPPED, UC_MEM_FETCH_UNMAPPED)
from unicorn import ppc_const as P  # noqa: E402

CODE_BASE = 0x0100E4C0          # adresse de la section de code du fragment principal dans rppc (conteneur chargé | EN: address of the code section of the main fragment in rppc (container loaded
                                # à 0x0100e000, section de code 0x4c0 plus loin ; retrouvée dans un instantané)
                                # EN: at 0x0100e000, code section 0x4c0 further; found in a snapshot)
PAGE = 4096
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
COMMPAGE = R3ENV + "/guest-root/commpage-10.4.11.bin"
GL_DISPATCH = R3ENV + "/rosetta-ppc/thunks/gl_dispatch.inc"
GL_NATIVE_DISPATCH, GL_NATIVE_END = 0x10000, 0x21000


def load_gl_signatures():
    """Entrée i de la table de dispatch OpenGL de rppc -> (nom, suite des arguments : i / f / d / p).
    EN: Entry i of rppc's OpenGL dispatch table -> (name, sequence of the arguments: i / f / d / p)."""
    sigs, cur = {}, None
    if not os.path.exists(GL_DISPATCH):
        return sigs
    for line in open(GL_DISPATCH):
        m = re.match(r"/\* (\d+) \w+ -> (\w+) \*/", line)
        if m:
            cur = int(m.group(1))
            sigs[cur] = (m.group(2), [])
            continue
        if cur is not None:
            sigs[cur][1].extend(re.findall(r"glb_arg_([ifdp])\(c\)", line))
    return sigs


GL_SIGS = load_gl_signatures()

# nombre d'éléments lus par OpenGL dans un tableau passé par pointeur (le reste du tampon est sans objet)
# EN: number of elements read by OpenGL in an array passed by pointer (the rest of the buffer is irrelevant)
_PNAME4 = {0x1200, 0x1201, 0x1202, 0x1203, 0x1600, 0x0B66, 0x2201, 0x0B53, 0x2100}   # couleurs, position… | EN: colors, position…
_PNAME3 = {0x1204}                                                                    # direction du spot | EN: spot direction


def gl_array_bytes(name, args_so_far):
    """Taille utile, en octets, du tableau passé à la fonction OpenGL `name` (None : 64 octets par défaut).
    EN: Useful size, in bytes, of the array passed to the OpenGL function `name` (None: 64 bytes by default)."""
    m = re.match(r"gl\w*?(\d)?(f|d|i|s|ub|b|us|ui)v$", name)
    el = {"f": 4, "d": 8, "i": 4, "s": 2, "ub": 1, "b": 1, "us": 2, "ui": 4}
    if re.match(r"gl(Load|Mult)(Transpose)?Matrix", name):
        return 16 * (8 if name.endswith("d") else 4)
    if m and m.group(1):
        return int(m.group(1)) * el[m.group(2)]
    if m:
        pname = args_so_far[-1] if args_so_far and isinstance(args_so_far[-1], int) else None
        n = 4 if pname in _PNAME4 else 3 if pname in _PNAME3 else 1
        return n * el[m.group(2)]
    return None


class Snapshot:
    def __init__(self, d, store):
        self.dir = d
        self.regs = {}
        for line in open(os.path.join(d, "regs.txt")):
            k, v = line.split()
            self.regs[k] = int(v, 16) if k != "thread" else int(v)
        self.pages = []
        txt, binf = os.path.join(d, "pages.txt"), os.path.join(d, "pages.bin")
        if os.path.exists(binf):            # format binaire : adresse (4), empreinte (8), droits (1) | EN: binary format: address (4), fingerprint (8), permissions (1)
            raw = open(binf, "rb").read()
            for i in range(0, len(raw) - 12, 13):
                a, h, prot = struct.unpack(">IQB", raw[i:i + 13])
                self.pages.append((a, f"{h:016x}", prot))
        else:
            for line in open(txt):
                a, h, prot = line.split()
                self.pages.append((int(a, 16), h, int(prot)))
        self.store = store

    def page(self, h):
        return open(os.path.join(self.store, h), "rb").read()


def free_range(pages, size, start=0x60000000):
    used = sorted(a for a, _, _ in pages)
    import bisect
    a = start
    while a < 0xF0000000:
        i = bisect.bisect_left(used, a)
        if i >= len(used) or used[i] >= a + size:
            return a
        a = (used[i] + size + 0xFFFFF) & ~0xFFFFF
    raise RuntimeError("pas de plage libre")


class Machine:
    """Unicorn chargé avec un instantané ; restauration des pages écrites.
    EN: Unicorn loaded with a snapshot; restoration of the written pages."""

    def __init__(self, snap):
        self.snap = snap
        self.mu = mu = Uc(UC_ARCH_PPC, UC_MODE_PPC32 | UC_MODE_BIG_ENDIAN)
        # Pages chargées à la demande (premier accès, crochet des accès invalides) : un instantané compte ~73 000
        # pages (~300 Mo) dont une fonction n'en touche que quelques centaines ; tout charger coûtait l'essentiel
        # du temps du rejeu.
        # EN: Pages loaded on demand (first access, invalid access hook): a snapshot has ~73,000 pages (~300 MB) of
        # which a
        # function touches only a few hundred; loading everything cost most of the replay time.
        self.index = {a: (h, prot) for a, h, prot in snap.pages}
        self.content = {}
        self.mapped = set()
        self.commpage = open(COMMPAGE, "rb").read() if os.path.exists(COMMPAGE) else b""
        self.dirty = set()
        self.cthread = snap.regs.get("cthread", 0)
        self.native_calls = []
        mu.hook_add(UC_HOOK_MEM_WRITE, self._on_write)
        self.writes = {}
        self.fault = None
        mu.hook_add(UC_HOOK_INTR, self._on_intr)
        mu.hook_add(UC_HOOK_MEM_INVALID, self._on_invalid)
        # page de retour et de gestionnaires Python
        # EN: return page and Python handlers page
        self.aux = free_range(snap.pages, 0x10000, 0xF0000000 - 0x100000)
        mu.mem_map(self.aux, 0x10000, UC_PROT_READ | UC_PROT_EXEC)
        self.stop = self.aux
        mu.mem_protect(self.aux, 0x10000, UC_PROT_ALL)
        mu.mem_write(self.stop, struct.pack(">I", 0x4E800020))
        self.handlers = {}
        self.stub_fns = []
        self._next_stub = self.aux + 0x100
        mu.hook_add(UC_HOOK_CODE, self._on_code, begin=self.aux + 0x100, end=self.aux + 0xFFFF)
        # appels indirects du code recompilé (voir icall_asm) ; vecteurs de transition créés pour le banc
        # EN: indirect calls of the rewritten code (see icall_asm); transition vectors created for the bench
        self.kinds_of = lambda code: None       # adresse de code d'origine -> paramètres (fixé par main) | EN: original code address -> parameters (set by main)
        self.extra = None                       # (début, fin) du code recompilé | EN: (start, end) of the rewritten code
        self.icalls = icall.IndirectCalls(lambda code: self.kinds_of(code),
                                          lambda a: self.extra is not None and self.extra[0] <= a < self.extra[1])
        self.icalls.install(self)
        self._next_tv = self.aux + 0xF000
        self.synth_tvs = []

    def new_stub(self, fn):
        self.stub_fns.append(fn)
        a = self._next_stub
        self._next_stub += 16
        self.mu.mem_write(a, struct.pack(">II", 0x38600000, 0x4E800020))
        self.handlers[a] = fn
        return a

    def new_tv(self, code, toc):
        a = self._next_tv
        self._next_tv += 8
        self.synth_tvs.append((code, toc))
        self.mu.mem_write(a, struct.pack(">II", code, toc))
        return a

    # adaptateur minimal pour les gestionnaires de platform_handlers
    # EN: minimal adapter for the platform_handlers handlers
    def reg(self, r):
        return self.mu.reg_read(r)

    def set_reg(self, r, v):
        self.mu.reg_write(r, v)

    def read(self, a, n):
        self.ensure(a, n)
        return bytes(self.mu.mem_read(a, n))

    def write(self, a, b):
        self.ensure(a, len(b))
        self.mu.mem_write(a, bytes(b))

    def _on_code(self, mu, addr, size, user):
        h = self.handlers.get(addr)
        if h:
            h(self)

    def _on_write(self, mu, access, addr, size, value, user):
        if _TRACE and addr < _TRACE[1] and _TRACE[0] < addr + size:
            # mise au point (R3_TRACE_ADDR=adresse) : chaque écriture qui touche cette adresse
            # EN: debugging (R3_TRACE_ADDR=address): each write that touches this address
            print(f"    écriture {addr:#x} ({size} o) = {value & ((1 << (8 * size)) - 1):#x} à pc="
                  f"{mu.reg_read(P.UC_PPC_REG_PC):#x} lr={mu.reg_read(P.UC_PPC_REG_LR):#x}", flush=True)
        self.dirty.add(addr & ~(PAGE - 1))
        self.dirty.add((addr + size - 1) & ~(PAGE - 1))
        for i in range(size):
            self.writes[addr + i] = (value >> (8 * (size - 1 - i))) & 0xFF

    def _on_intr(self, mu, intno, user):
        pc = mu.reg_read(P.UC_PPC_REG_PC)
        r0 = mu.reg_read(P.UC_PPC_REG_0)
        if intno == 8 and r0 == 0x7FF2:                # trappe rapide : cthread_self (pthread_self) | EN: fast trap: cthread_self (pthread_self)
            mu.reg_write(P.UC_PPC_REG_3, self.cthread)
            return
        if intno == 8 and r0 == 0x7FF1:                # trappe rapide : fixe cthread_self | EN: fast trap: sets cthread_self
            self.cthread = mu.reg_read(P.UC_PPC_REG_3)
            return
        # Unicorn appelle ce crochet avec le PC déjà avancé d'une instruction : la passerelle est à pc - 4
        # EN: Unicorn calls this hook with the PC already advanced by one instruction: the gateway is at pc - 4
        insn = struct.unpack(">I", self.read(pc - 4, 4))[0] if intno == 96 else 0
        if intno == 96 and insn >> 26 == 1:
            # passerelle native de rppc (OpenGL…) : l'appel est enregistré (code, arguments) pour comparaison,
            # renvoie 0 et revient à l'appelant
            # EN: native gateway of rppc (OpenGL…): the call is recorded (code, arguments) for comparison, returns 0 and
            # goes back to the caller
            self.native_calls.append(self._native_args(insn & 0x03FFFFFF))
            mu.reg_write(P.UC_PPC_REG_3, 0)
            mu.reg_write(P.UC_PPC_REG_PC, mu.reg_read(P.UC_PPC_REG_LR))
            return
        self.fault = f"interruption {intno} (r0={r0:#x}) à pc={pc:#x}"
        mu.emu_stop()

    def page_bytes(self, pa):
        """Contenu capturé de la page pa (chargé et gardé au premier besoin), None si hors instantané.
        EN: Captured content of page pa (loaded and kept at first need), None if outside the snapshot."""
        if pa not in self.content:
            if pa not in self.index:
                return None
            b = self.snap.page(self.index[pa][0])
            if 0xFFFF8000 <= pa < 0xFFFF8000 + len(self.commpage):
                # commpage d'origine (vidage de l'iBook) : rppc y pose des passerelles natives (bzero, bcopy…)
                # EN: original commpage (iBook dump): rppc puts native gateways there (bzero, bcopy…)
                b = self.commpage[pa - 0xFFFF8000:pa - 0xFFFF8000 + PAGE]
            self.content[pa] = b
        return self.content[pa]

    def _map_page(self, pa):
        b = self.page_bytes(pa)
        if b is None:
            return False
        prot = self.index[pa][1]
        self.mu.mem_map(pa, PAGE, UC_PROT_ALL if prot & 2 else UC_PROT_READ | UC_PROT_EXEC)
        self.mu.mem_write(pa, b)
        self.mapped.add(pa)
        return True

    def ensure(self, a, n):
        """Pages [a, a + n) installées (lectures et écritures faites depuis Python).
        EN: Pages [a, a + n) installed (reads and writes made from Python)."""
        for pa in range(a & ~(PAGE - 1), a + max(n, 1), PAGE):
            if pa not in self.mapped and pa in self.index:
                self._map_page(pa)

    def _on_invalid(self, mu, access, addr, size, value, user):
        if access in (UC_MEM_READ_UNMAPPED, UC_MEM_WRITE_UNMAPPED, UC_MEM_FETCH_UNMAPPED):
            ok = True
            for pa in {addr & ~(PAGE - 1), (addr + max(size, 1) - 1) & ~(PAGE - 1)}:
                if pa not in self.mapped:
                    ok = self._map_page(pa) and ok
            if ok:
                return True
        self.fault = f"accès invalide à {addr:#x}, pc={mu.reg_read(P.UC_PPC_REG_PC):#x}"
        return False

    def _native_args(self, code):
        """Arguments réels d'un appel natif (règles CFM de rppc : contexte dans r3, puis r4… ; un flottant occupe
        aussi un mot) ; pour un pointeur, les 64 octets pointés. Code hors table : r3 à r10 bruts.

        EN: Actual arguments of a native call (rppc's CFM rules: context in r3, then r4…; a float also occupies a word);
        for a pointer, the 64 bytes pointed to. Code outside the table: raw r3 to r10."""
        mu = self.mu
        sig = GL_SIGS.get(code - GL_NATIVE_DISPATCH) if GL_NATIVE_DISPATCH <= code < GL_NATIVE_END else None
        if sig is None:
            return (code, tuple(mu.reg_read(getattr(P, f"UC_PPC_REG_{i}")) for i in range(3, 11)), ())
        sp = mu.reg_read(P.UC_PPC_REG_1)
        slot, fpr, out = 4, 1, [mu.reg_read(P.UC_PPC_REG_3)]
        # fonctions qui écrivent un résultat par pointeur : contenu d'entrée sans objet ; le tampon est rempli de
        # zéros (64 octets), identiquement pour les deux versions, puisque l'appel n'est pas réellement exécuté
        # EN: functions that write a result through a pointer: input content irrelevant; the buffer is filled with zeros
        # (64 bytes), identically for both versions, since the call is not actually executed
        output = re.match(r"gl(Get|Gen|Read|AreTexturesResident|SelectBuffer|FeedbackBuffer)", sig[0]) is not None

        def word(sl):
            return mu.reg_read(getattr(P, f"UC_PPC_REG_{sl}")) if sl <= 10 else self.r32(sp + 24 + 4 * (sl - 3))
        for k in sig[1]:
            if k in "ip":
                v = word(slot)
                slot += 1
                if k == "p" and output:
                    try:
                        self.write(v, bytes(64))
                    except UcError:
                        pass
                    out.append(("p", v, b"sortie"))
                elif k == "p":
                    n = gl_array_bytes(sig[0], out) or 64
                    try:
                        out.append(("p", v, self.read(v, n)))
                    except UcError:
                        out.append(("p", v, None))
                else:
                    out.append(v)
            else:
                out.append(("f", mu.reg_read(getattr(P, f"UC_PPC_REG_FPR{fpr}"))) if fpr <= 13 else ("f?",))
                fpr += 1
                slot += 1 if k == "f" else 2
        return (sig[0], tuple(out), ())

    def restore(self):
        # Toutes les pages installées et modifiables sont comparées à l'instantané, pas seulement celles vues par le
        # crochet d'écriture : Unicorn (QEMU) exécute stwcx. par une comparaison-échange directe en mémoire, sans
        # appeler UC_HOOK_MEM_WRITE (OSAtomicAdd32 des compteurs de références de la bibliothèque son), et les
        # écritures faites depuis Python (tampons de sortie de glGet*) n'y passent pas non plus. Sans cela, le
        # second rejeu (recompilé) partait d'un état modifié par le premier (original).
        # EN: All installed, writable pages are compared with the snapshot, not only those seen by the write hook:
        # Unicorn
        # (QEMU) executes stwcx. by a compare-and-swap directly in memory, without calling UC_HOOK_MEM_WRITE
        # (OSAtomicAdd32 of the reference counters of the sound library), and writes made from Python (output buffers
        # of glGet*) do not go through it either. Without this, the second replay (rewritten) started from a state
        # modified by the first (original).
        for pa in self.mapped:
            if pa in self.dirty or self.index[pa][1] & 2:
                if pa in self.dirty or bytes(self.mu.mem_read(pa, PAGE)) != self.content[pa]:
                    self.mu.mem_write(pa, self.content[pa])
        self.dirty.clear()

    def r32(self, a):
        return struct.unpack(">I", self.read(a, 4))[0]

    def load_regs(self):
        r = self.snap.regs
        mu = self.mu
        for i in range(32):
            mu.reg_write(getattr(P, f"UC_PPC_REG_{i}"), r[f"r{i}"])
            mu.reg_write(getattr(P, f"UC_PPC_REG_FPR{i}"), r[f"f{i}"])
        mu.reg_write(P.UC_PPC_REG_CTR, r["ctr"])
        mu.reg_write(P.UC_PPC_REG_CR, r["cr"])
        mu.reg_write(P.UC_PPC_REG_XER, r["xer"])
        mu.reg_write(P.UC_PPC_REG_MSR, mu.reg_read(P.UC_PPC_REG_MSR) | 0x2000 | 0x02000000)
        mu.reg_write(P.UC_PPC_REG_LR, self.stop)

    def run(self, addr, limit=100_000_000):
        self.writes = {}
        self.fault = None
        self.native_calls = []
        self.icalls.reset()
        self.cthread = self.snap.regs.get("cthread", 0)
        try:
            self.mu.emu_start(addr, self.stop, count=limit)
        except UcError as e:
            self.fault = self.fault or f"{e} à pc={self.mu.reg_read(P.UC_PPC_REG_PC):#x}"
        if self.fault is None and self.mu.reg_read(P.UC_PPC_REG_PC) != self.stop:
            self.fault = "limite d'instructions atteinte"
        # valeurs finales des adresses écrites (une écriture de la valeur déjà présente ne compte pas)
        # EN: final values of the written addresses (a write of the value already present does not count)
        final = {}
        for a in self.writes:
            try:
                final[a] = self.read(a, 1)[0]
            except UcError:
                pass
        # écritures que le crochet ne voit pas (stwcx., voir restore) : octets changés des pages modifiables
        # EN: writes that the hook does not see (stwcx., see restore): changed bytes of the writable pages
        for pa in self.mapped:
            if self.index[pa][1] & 2:
                now, before = bytes(self.mu.mem_read(pa, PAGE)), self.content[pa]
                if now != before:
                    for i in range(PAGE):
                        if now[i] != before[i]:
                            final.setdefault(pa + i, now[i])
        return (final, self.mu.reg_read(P.UC_PPC_REG_3), self.mu.reg_read(P.UC_PPC_REG_FPR1), self.fault,
                list(self.native_calls))


def sysv_regs_from_cfm(m, kinds, current=False):
    """Recale les arguments CFM (registres capturés, ou registres courants de la machine si current : arguments
    posés par graft.py) vers l'ABI SysV du code recompilé.

    EN: Realigns the CFM arguments (captured registers, or current registers of the machine if current: arguments set
    by graft.py) to the SysV ABI of the rewritten code."""
    if current:
        sp = m.mu.reg_read(P.UC_PPC_REG_1)
        gpr = [m.mu.reg_read(getattr(P, f"UC_PPC_REG_{3 + i}")) for i in range(8)]
    else:
        sp = m.snap.regs["r1"]
        gpr = [m.snap.regs[f"r{3 + i}"] for i in range(8)]
    gc = gs = 0
    extra = 0
    vals = []
    for k in kinds:
        if k[0] == "f":
            gc += 1
            continue
        v = gpr[gc] if gc < 8 else m.r32(sp + 24 + 4 * gc)
        vals.append(v)
        gc += 1
    for v in vals:
        if gs < 8:
            m.mu.reg_write(getattr(P, f"UC_PPC_REG_{3 + gs}"), v)
        else:
            m.write(sp + 8 + 4 * extra, struct.pack(">I", v))
            extra += 1
        gs += 1


def import_tv_slots(pef):
    """Nom d'import -> décalage, dans la section de données, du mot qui contient son vecteur de transition.
    EN: Import name -> offset, in the data section, of the word that contains its transition vector."""
    out = {}
    for off, (kind, val) in pef.relocs.items():
        if kind == "import":
            out.setdefault(val, off)
    return out


def variadic_handler(name, code, toc):
    """Gestionnaire d'un appel du code recompilé à une fonction à nombre variable d'arguments de la bibliothèque.
    EN: Handler of a call from the rewritten code to a library function with a variable number of arguments."""
    def h(emu):
        def read_str(i):
            a = emu.mu.reg_read(getattr(P, f"UC_PPC_REG_{3 + i}"))
            out = b""
            while len(out) < 512:
                c = emu.read(a + len(out), 1)
                if c == b"\0":
                    break
                out += c
            return out.decode("latin1")
        emu.icalls.enter(emu, code, toc, imports.cfm_kinds(name, read_str))
    return h


def build(m, pef, idx_by_base, data_base, extra_base):
    os.makedirs(dt.BUILD, exist_ok=True)
    objs = []
    globs = d2.load_globals()
    # pointeurs de fonction : voir icall.py
    # EN: function pointers: see icall.py
    objs = icall.assemble(dt, icall.compile_sources(dt), set(idx_by_base) - set(globs))
    tvs = icall.original_tvs(pef)
    slots = import_tv_slots(pef)
    toc = data_base + 0x8000
    defsyms, thunks = {}, []
    thunks.append(icall.IndirectCalls.STUB_ASM)
    for sym in sorted(d2.undefined_symbols(objs)):
        if sym == "__r3_icall":
            continue
        if sym.startswith("__tv_"):
            # adresse d'une fonction (pointeur de fonction) : vecteur de transition de la fonction d'origine
            # EN: address of a function (function pointer): transition vector of the original function
            fn = sym[5:]
            if fn not in idx_by_base:
                raise SystemExit(f"pointeur vers une fonction sans original : {fn}")
            off = idx_by_base[fn][0]
            defsyms[sym] = data_base + tvs[off] if off in tvs else m.new_tv(CODE_BASE + off, toc)
            continue
        if sym in globs:
            off, _sz, kind = globs[sym]
            defsyms[sym] = (CODE_BASE if kind == "code" else data_base) + off
            continue
        lib = next((n for n in imports.import_names(sym) if n in slots), None)
        if lib is not None:
            try:
                tv = m.r32(data_base + slots[lib])     # la page de l'emplacement peut manquer à l'instantané | EN: the slot's page may be missing from the snapshot
                m.r32(tv), m.r32(tv + 4)
            except UcError:
                # import non résolu dans cet instantané (bibliothèque absente, import faible) : l'original ferait
                # une faute en l'appelant ; le code recompilé aussi (au lieu d'arrêter tout le rejeu)
                # EN: import unresolved in this snapshot (library absent, weak import): the original would fault when
                # calling it;
                # the rewritten code too (instead of stopping the whole replay)
                thunks.append(f".globl {sym}\n{sym}:\n  trap\n")
                continue
            if lib in imports.VARIADIC:
                # nombre variable d'arguments : recalés d'après la chaîne de format (doubles en mots entiers)
                # EN: variable number of arguments: realigned from the format string (doubles as integer words)
                defsyms[sym] = m.new_stub(variadic_handler(lib, m.r32(tv), m.r32(tv + 4)))
            else:
                thunks.append(d2.thunk_asm(sym, m.r32(tv), m.r32(tv + 4), []))   # bibliothèque : mêmes registres | EN: library: same registers
            continue
        if sym in d2.PLATFORM:
            defsyms[sym] = m.new_stub(d2.PLATFORM[sym])
            continue
        if sym not in idx_by_base:
            raise SystemExit(f"symbole inconnu : {sym}")
        off, mangled = idx_by_base[sym]
        kinds = dt.arg_kinds(mangled)
        if kinds is None and "__F" not in mangled:
            kinds = dt.c_param_kinds(sym)       # nom non décoré (« extern "C" ») : types du prototype C | EN: undecorated name ("extern "C""): types from the C prototype
        try:
            if kinds is None:
                raise ValueError("signature non gérée")
            thunks.append(d2.thunk_asm(sym, CODE_BASE + off, toc, kinds))
        except ValueError:
            thunks.append(f".globl {sym}\n{sym}:\n  trap\n")
    if thunks:
        s = os.path.join(dt.BUILD, "thunks.s")
        open(s, "w").write("  .text\n" + "".join(thunks))
        subprocess.run([f"{dt.LLVM}/clang", "--target=powerpc-unknown-linux-gnu", "-c", s, "-o", s + ".o"],
                       check=True)
        objs.append(s + ".o")
    lds = os.path.join(dt.BUILD, "link.ld")
    open(lds, "w").write(f"SECTIONS {{ . = {extra_base:#x}; .text : {{ *(.text*) }} .rodata : {{ *(.rodata*) "
                         f"*(.sdata2*) }} .data : {{ *(.data*) *(.sdata*) *(.bss*) *(.sbss*) *(COMMON) }} /DISCARD/ :"
                         f" {{ *(.comment) *(.note*) *(.eh_frame*) }} }}\n")
    elf = os.path.join(dt.BUILD, "recomp.elf")
    subprocess.run(["ld.lld", "-static", "-e", "0", "-T", lds,
                    *[f"--defsym={k}={v:#x}" for k, v in defsyms.items()], *objs, "-o", elf], check=True)
    binf = os.path.join(dt.BUILD, "recomp.bin")
    subprocess.run([f"{dt.LLVM}/llvm-objcopy", "-O", "binary", elf, binf], check=True)
    image = open(binf, "rb").read()
    nm = subprocess.run([f"{dt.LLVM}/llvm-nm", "--defined-only", elf], capture_output=True, text=True, check=True)
    return image, {l.split()[2]: int(l.split()[0], 16) for l in nm.stdout.splitlines()}


def compare(m, a, b, ret, sp, nwords):
    """a, b : (valeurs finales des adresses écrites, r3, f1, faute, appels natifs). Pile exclue : au-dessous de r1
    (cadres appelés) et zone de liaison et de paramètres de l'appelant. Une adresse écrite d'un seul côté garde,
    de l'autre, sa valeur de l'instantané.

    EN: a, b: (final values of the written addresses, r3, f1, fault, native calls). Stack excluded: below r1 (called
    frames) and the caller's linkage and parameter area. An address written on only one side keeps, on the other,
    its value from the snapshot."""
    lo, hi = sp - 0x100000, sp + 24 + 4 * max(8, nwords) + 32
    if a[3] or b[3]:
        if a[3] and b[3]:
            return None, "faute des deux"
        return "diff", f"faute d'un seul côté : original {a[3]} / recompilé {b[3]}"

    def initial(k):
        pg = m.page_bytes(k & ~(PAGE - 1))
        return pg[k & (PAGE - 1)] if pg else None

    def is_stack(v):
        # adresse de la pile courante : les cadres SysV et CFM n'ont pas la même taille, une adresse de pile
        # recopiée en mémoire (par une bibliothèque système, ou passée à OpenGL) diffère sans écart de logique
        # EN: current stack address: SysV and CFM frames do not have the same size, a stack address copied into memory
        # (by
        # a system library, or passed to OpenGL) differs without a logic difference
        return v is not None and sp - 0x100000 <= v < sp + 0x10000

    def word(d, w):
        bs = [d.get(w + i, initial(w + i)) for i in range(4)]
        return None if None in bs else int.from_bytes(bytes(bs), "big")
    keys = sorted(k for k in set(a[0]) | set(b[0]) if not (lo <= k < hi))
    for k in keys:
        va, vb = a[0].get(k, initial(k)), b[0].get(k, initial(k))
        if va != vb:
            w = k & ~3
            wa, wb = word(a[0], w), word(b[0], w)
            if is_stack(wa) and is_stack(wb):
                continue
            return "diff", f"mémoire à {k:#x} : original {va} / recompilé {vb} (mots {wa} / {wb})"

    def nbytes(b):
        # contenu pointé : un mot qui contient une adresse de la pile courante est remplacé (restes de pile)
        # EN: pointed content: a word that contains a current stack address is replaced (stack leftovers)
        if b is None or b == b"sortie":
            return b
        ws = [int.from_bytes(b[i:i + 4], "big") for i in range(0, len(b) - 3, 4)]
        return tuple("PILE" if is_stack(w) else w for w in ws)

    def n1(x):
        if isinstance(x, tuple) and x and x[0] == "p":
            return ("p", "PILE" if is_stack(x[1]) else x[1], nbytes(x[2]))
        return "PILE" if isinstance(x, int) and is_stack(x) else x

    def norm(calls):
        return [(c, tuple(n1(x) for x in args), f) for c, args, f in calls]
    if norm(a[4]) != norm(b[4]):
        a4, b4 = norm(a[4]), norm(b[4])
        i = next((i for i, (x, y) in enumerate(zip(a4, b4)) if x != y), min(len(a4), len(b4)))
        return "diff", f"appels natifs différents (n° {i}) : {a4[i:i + 1]} / {b4[i:i + 1]}"
    if False:
        i = next((i for i, (x, y) in enumerate(zip(a[4], b[4])) if x != y), min(len(a[4]), len(b[4])))
        return "diff", f"appels natifs différents (n° {i}) : {a[4][i:i + 1]} / {b[4][i:i + 1]}"
    if ret == "f1" and a[2] != b[2]:
        return "diff", f"f1 : original {a[2]:016x} / recompilé {b[2]:016x}"
    if isinstance(ret, tuple):
        msk = (1 << ret[1]) - 1
        if (a[1] & msk) != (b[1] & msk):
            return "diff", f"r3 : original {a[1]:#x} / recompilé {b[1]:#x}"
    return None, None


def prepare(m, snap, pef, by_base, idx, image_cache):
    """Charge le code recompilé dans la machine m (instantané snap) et raccorde ses appels. -> symboles.
    EN: Loads the rewritten code into machine m (snapshot snap) and connects its calls. -> symbols."""
    data_base = snap.regs["r2"] - 0x8000
    extra = free_range(snap.pages, 0x200000)
    key = (data_base, extra, m.aux)
    if key not in image_cache:
        n0, t0 = len(m.stub_fns), len(m.synth_tvs)
        image_cache[key] = build(m, pef, by_base, data_base, extra) + (m.stub_fns[n0:], m.synth_tvs[t0:])
    else:
        # codes et vecteurs créés par build pour la première machine : recréés à l'identique (mêmes
        # adresses, même ordre de création)
        # EN: codes and vectors created by build for the first machine: recreated identically (same addresses, same
        # creation order)
        for fn in image_cache[key][2]:
            m.new_stub(fn)
        for code, toc in image_cache[key][3]:
            m.new_tv(code, toc)
    image, syms = image_cache[key][:2]
    m.mu.mem_map(extra, 0x200000, UC_PROT_READ | UC_PROT_EXEC)
    m.mu.mem_protect(extra, 0x200000, UC_PROT_ALL)
    m.mu.mem_write(extra, image)
    m.mu.mem_protect(extra, 0x200000, UC_PROT_READ | UC_PROT_EXEC)
    m.extra = (extra, extra + 0x200000)
    m.icalls.hook(m, syms["__r3_icall"])
    m.kinds_of = lambda code: dt.arg_kinds(idx[code - CODE_BASE]) if code - CODE_BASE in idx else None
    return syms


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--snap", default=R3ENV + "/snap")
    ap.add_argument("--src")
    ap.add_argument("--build", default=os.path.join(dt.ROOT, "build/ppc_snap"))
    ap.add_argument("--json", default=os.path.join(dt.ROOT, "build/snaptest.json"))
    ap.add_argument("motifs", nargs="*")
    o = ap.parse_args()
    if o.src:
        dt.SRC_DIRS = o.src.split(",")
    dt.BUILD = os.path.abspath(o.build)
    pef = Pef(dt.FRAGMENT)
    idx = dt.load_index()
    by_base = {}
    for off in sorted(idx):
        by_base.setdefault(dt.base_name(idx[off]), (off, idx[off]))
    funcs = {}
    files = {}
    for fname, cname, offs in dt.discover():
        for off in offs:
            funcs[off] = cname
            files[off] = fname
    snaps = {}
    for d in sorted(glob.glob(os.path.join(o.snap, "*_*"))):
        m = re.match(r"([0-9a-f]{8})_(\d+)$", os.path.basename(d))
        if m:
            snaps.setdefault(int(m.group(1), 16) - CODE_BASE, []).append(d)
    store = os.path.join(o.snap, "pages")
    results = {}
    image_cache = {}
    for off in sorted(snaps):
        cname = funcs.get(off)
        if cname is None or (o.motifs and not any(mm in cname for mm in o.motifs)):
            continue
        mangled = idx.get(off)
        kinds = dt.arg_kinds(mangled) if mangled else None
        if kinds is None:
            print(f"SAUTÉ {cname} @ {off:#x} : signature")
            continue
        dt.off_hint[0] = off
        ret = dt.result_kind(mangled, off, files[off], cname)
        nwords = sum(1 for k in kinds)
        status, detail, ok_runs = None, None, 0
        for d in snaps[off]:
            snap = Snapshot(d, store)
            m = Machine(snap)
            if m.read(snap.regs["pc"], 32) != pef.code[off:off + 32]:
                print(f"  {os.path.basename(d)} : le code à l'adresse capturée n'est pas celui de la fonction "
                      f"(base de chargement différente ?) : instantané ignoré")
                continue
            syms = prepare(m, snap, pef, by_base, idx, image_cache)
            platform_handlers.reset()
            m.load_regs()
            if _TRACE:
                print(f"  [{os.path.basename(d)}] original :", flush=True)
            a = m.run(snap.regs["pc"])
            m.restore()
            platform_handlers.reset()
            m.load_regs()
            sysv_regs_from_cfm(m, kinds)
            if _TRACE:
                print(f"  [{os.path.basename(d)}] recompilé :", flush=True)
            b = m.run(syms[cname])
            m.restore()
            st, det = compare(m, a, b, ret, snap.regs["r1"], nwords)
            if a[3] is None and st is None:
                ok_runs += 1
            if st == "diff":
                status, detail = "diff", f"{os.path.basename(d)} : {det}"
                break
        tag = f"{cname} @ {off:#x}"
        if status == "diff":
            print(f"ÉCHEC {tag} : {detail}")
        elif ok_runs == 0:
            print(f"NON VÉRIFIÉE {tag} : {len(snaps[off])} instantané(s), faute de l'original dans tous")
        else:
            print(f"OK    {tag} ({ok_runs}/{len(snaps[off])} instantanés exécutés)")
        results[f"{off:#x}"] = dict(name=cname, ok=status is None and ok_runs > 0, snapshots=len(snaps[off]),
                                    runs=ok_runs, fail=status == "diff", detail=detail)
    if not os.path.exists(o.json) or os.path.isfile(o.json):     # --json /dev/null : rien à écrire | EN: --json /dev/null: nothing to write
        try:
            old = json.load(open(o.json)) if os.path.exists(o.json) and os.path.getsize(o.json) else {}
        except ValueError:
            old = {}
        old.update(results)
        json.dump(old, open(o.json, "w"), indent=1, ensure_ascii=False)
    print(f"{sum(v['ok'] for v in results.values())} identique(s) sur état réel, "
          f"{sum(v['fail'] for v in results.values())} en échec, "
          f"{sum(1 for v in results.values() if not v['ok'] and not v['fail'])} sans exécution utile")


if __name__ == "__main__":
    main()
