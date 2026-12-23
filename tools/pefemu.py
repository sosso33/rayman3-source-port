#!/usr/bin/env python3
"""
pefemu.py — charge un conteneur PEF dans Unicorn (PowerPC 32 bits big-endian), relocations appliquées,
et exécute des fonctions isolées.

Chaque import a son propre petit code (`li r3,0 ; blr`) et son vecteur de transition ; un gestionnaire
Python peut être attaché à un import (`on_import(nom, fonction(emu))`) ou à une adresse de code quelconque
(`on_code(adresse, fonction(emu))`) : il est appelé à l'entrée, avant le `blr`.

Carte mémoire :
  CODE 0x10000000  section de code du fragment     DATA  0x20000000  section de données (relogée)
  STUB 0x30000000  codes et vecteurs des imports   EXTRA 0x30100000  code recompilé (difftest.py)
  STACK 0x5C000000 (hors des valeurs des flottants tirés)   SCRATCH 0x48000000  zone de test
  STOP 0x50000000  adresse de retour finale

EN: pefemu.py — loads a PEF container into Unicorn (32-bit big-endian PowerPC), relocations applied, and runs
isolated functions.

Each import has its own small code (`li r3,0 ; blr`) and its transition vector; a Python handler can be
attached to an import (`on_import(nom, fonction(emu))`) or to any code address
(`on_code(adresse, fonction(emu))`): it is called on entry, before the `blr`.

Memory map:
  CODE 0x10000000  code section of the fragment     DATA  0x20000000  data section (relocated)
  STUB 0x30000000  import codes and vectors         EXTRA 0x30100000  rewritten code (difftest.py)
  STACK 0x5C000000 (outside the values of the random floats)   SCRATCH 0x48000000  test area
  STOP 0x50000000  final return address
"""
import os as _os
_G4 = _os.path.join(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))), "build/unicorn-g4")
if _os.path.exists(_os.path.join(_G4, "libunicorn.2.dylib")):
    _os.environ.setdefault("LIBUNICORN_PATH", _G4)   # Unicorn fidèle au G4 (tools/build_unicorn_g4.sh) | EN: Unicorn faithful to the G4 (tools/build_unicorn_g4.sh)
import struct

from unicorn import (Uc, UC_ARCH_PPC, UC_MODE_PPC32, UC_MODE_BIG_ENDIAN, UC_HOOK_CODE, UC_HOOK_MEM_INVALID, UcError,
                     UC_PROT_READ, UC_PROT_EXEC)
from unicorn.ppc_const import (UC_PPC_REG_PC, UC_PPC_REG_LR, UC_PPC_REG_1, UC_PPC_REG_2, UC_PPC_REG_3,
                               UC_PPC_REG_4, UC_PPC_REG_5)

from pefreloc import Pef

CODE, DATA, STUB, EXTRA, STACK, SCRATCH, STOP = (0x10000000, 0x20000000, 0x30000000, 0x30100000, 0x5C000000,
                                                0x48000000, 0x50000000)
EXTRA_SIZE = 0x400000   # code recompilé (dépassait 1 Mo après la vague 22) | EN: rewritten code (exceeded 1 MB after wave 22)
SCRATCH_SIZE = 0x10000


def _page(n):
    return (n + 0xFFFF) & ~0xFFFF


class PefEmu:
    def __init__(self, path):
        self.pef = p = Pef(path)
        self.mu = mu = Uc(UC_ARCH_PPC, UC_MODE_PPC32 | UC_MODE_BIG_ENDIAN)
        mu.mem_map(CODE, _page(len(p.code)))
        mu.mem_map(DATA, _page(len(p.data)))
        mu.mem_map(STUB, 0x100000)
        mu.mem_map(EXTRA, EXTRA_SIZE)
        mu.mem_map(STACK, 0x100000)
        mu.mem_map(SCRATCH, SCRATCH_SIZE)
        mu.mem_map(STOP, 0x10000)
        mu.mem_write(CODE, p.code)
        data = bytearray(p.data)
        # import i : code à STUB + 16*i (li r3,0 ; blr), vecteur de transition à STUB + 0x80000 + 8*i
        # EN: import i: code at STUB + 16*i (li r3,0 ; blr), transition vector at STUB + 0x80000 + 8*i
        self.import_code = {}
        imp_tv = {}
        for i, name in enumerate(p.imports):
            c = STUB + 16 * i
            mu.mem_write(c, struct.pack(">II", 0x38600000, 0x4E800020))
            tv = STUB + 0x80000 + 8 * i
            mu.mem_write(tv, struct.pack(">II", c, 0))
            self.import_code[name] = c
            imp_tv[name] = tv
        self._free_stub = STUB + 16 * len(p.imports)
        for off, (kind, val) in p.relocs.items():
            if kind == "code":
                v = (val + CODE) & 0xFFFFFFFF
            elif kind == "data":
                v = (val + DATA) & 0xFFFFFFFF
            elif kind == "import":
                v = imp_tv[val]
            else:
                continue
            data[off:off + 4] = struct.pack(">I", v)
        mu.mem_write(DATA, bytes(data))
        self.initial = bytes(data)
        mu.mem_write(STOP, struct.pack(">I", 0x4E800020))
        # code d'origine en lecture seule : une écriture par un pointeur aléatoire y fait une faute (des deux
        # côtés) au lieu de modifier le code pour les tests suivants
        # EN: original code read-only: a write through a random pointer faults there (on both sides) instead of
        # modifying
        # the code for the following tests
        mu.mem_protect(CODE, _page(len(p.code)), UC_PROT_READ | UC_PROT_EXEC)
        mu.mem_protect(STUB, 0x100000, UC_PROT_READ | UC_PROT_EXEC)   # codes et vecteurs des imports | EN: import codes and vectors
        tv = p.main_tv if p.main_tv is not None else p.init_tv
        self.toc = struct.unpack(">I", data[tv + 4:tv + 8])[0]
        self.handlers = {}
        mu.hook_add(UC_HOOK_CODE, self._hook, begin=STUB, end=STUB + 0x7FFFF)
        self.fault_addr = None
        mu.hook_add(UC_HOOK_MEM_INVALID, self._fault)

    def _fault(self, mu, access, addr, size, value, user):
        self.fault_addr = addr
        return False

    # --- gestionnaires -------------------------------------------------------------------------
    # EN: --- handlers ------------------------------------------------------------------------------
    def _hook(self, mu, addr, size, user):
        h = self.handlers.get(addr)
        if h:
            h(self)
            # le crochet passe AVANT l'instruction : sans ce saut, le « li r3,0 » du code d'import écraserait le
            # résultat rendu par le gestionnaire (strlen, memset, rand… rendaient 0)
            # EN: the hook runs BEFORE the instruction: without this jump, the "li r3,0" of the import code would
            # overwrite the
            # result returned by the handler (strlen, memset, rand… returned 0)
            if mu.reg_read(UC_PPC_REG_PC) == addr:
                mu.reg_write(UC_PPC_REG_PC, addr + 4)

    def on_import(self, name, fn):
        self.handlers[self.import_code[name]] = fn

    def new_stub(self, fn):
        """Adresse d'un nouveau code (blr) qui appelle fn ; pour le code recompilé (--defsym).
        EN: Address of a new code (blr) that calls fn; for the rewritten code (--defsym)."""
        a = self._free_stub
        self._free_stub += 16
        self.mu.mem_protect(STUB, 0x100000, UC_PROT_READ | UC_PROT_EXEC | 2)   # écriture permise le temps d'ajouter | EN: writing allowed for the time of adding
        self.mu.mem_write(a, struct.pack(">II", 0x38600000, 0x4E800020))
        self.mu.mem_protect(STUB, 0x100000, UC_PROT_READ | UC_PROT_EXEC)
        self.handlers[a] = fn
        return a

    # --- accès -------------------------------------------------------------------------------------
    # EN: --- access ------------------------------------------------------------------------------------
    def reg(self, r):
        return self.mu.reg_read(r)

    def set_reg(self, r, v):
        self.mu.reg_write(r, v)

    def read(self, addr, n):
        return bytes(self.mu.mem_read(addr, n))

    def write(self, addr, b):
        self.mu.mem_write(addr, bytes(b))

    def call(self, addr, toc=None, limit=50_000_000, timeout_us=0):
        """Appelle le code à l'adresse absolue addr ; registres d'arguments déjà posés par l'appelant.
        EN: Calls the code at absolute address addr; argument registers already set by the caller."""
        mu = self.mu
        mu.reg_write(UC_PPC_REG_1, STACK + 0xF0000)
        mu.reg_write(UC_PPC_REG_2, self.toc if toc is None else toc)
        mu.reg_write(UC_PPC_REG_LR, STOP)
        self.fault_addr = None
        try:
            # count : Unicorn compte les instructions par un crochet appelé à chaque instruction (environ 60 fois
            # plus lent sur une boucle serrée) ; timeout_us (microsecondes) : arrêt par minuterie, sans ce coût
            # EN: count: Unicorn counts instructions through a hook called at each instruction (about 60 times slower on
            # a tight
            # loop); timeout_us (microseconds): stop by timer, without this cost
            mu.emu_start(addr, STOP, timeout=timeout_us, count=0 if timeout_us else limit)
        except UcError as e:
            addr = self.fault_addr
            raise RuntimeError(f"{e} à pc={mu.reg_read(UC_PPC_REG_PC):#x}"
                               + (f", adresse {addr:#x}" if addr is not None else "")) from None
        if mu.reg_read(UC_PPC_REG_PC) != STOP:
            raise RuntimeError("limite d'instructions atteinte (boucle sans fin ?)")

    def call_code(self, code_off, r3=0, limit=50_000_000):
        self.mu.reg_write(UC_PPC_REG_3, r3)
        self.call(CODE + code_off, limit=limit)
        return self.mu.reg_read(UC_PPC_REG_3)

    def read_data(self, off, n):
        return bytes(self.mu.mem_read(DATA + off, n))

    def data_off(self, addr):
        return addr - DATA if DATA <= addr < DATA + len(self.pef.data) else None

    def code_off(self, addr):
        return addr - CODE if CODE <= addr < CODE + len(self.pef.code) else None


CHUNK = 0x10000


def copy_mem(e, d, s, n):
    """memmove par blocs de 64 Ko : une taille aléatoire (jusqu'à 4 Go) n'alloue pas tout d'un coup ; comme la vraie
    fonction, la copie avance jusqu'à la première adresse non projetée, où elle fait une faute.

    EN: memmove by 64 KB blocks: a random size (up to 4 GB) does not allocate everything at once; like the real
    function, the copy advances up to the first unmapped address, where it faults."""
    if n <= CHUNK:
        if n:
            e.write(d, e.read(s, n))
        return
    if s < d < s + n:                       # recouvrement, destination après la source : de la fin vers le début | EN: overlap, destination after the source: from the end to the start
        k = n
        while k > 0:
            c = min(CHUNK, k)
            k -= c
            e.write(d + k, e.read(s + k, c))
    else:
        for k in range(0, n, CHUNK):
            c = min(CHUNK, n - k)
            e.write(d + k, e.read(s + k, c))


def fill_mem(e, d, byte, n):
    """memset par blocs (voir copy_mem). | EN: memset by blocks (see copy_mem)."""
    block = bytes([byte & 0xFF]) * min(n, CHUNK)
    for k in range(0, n, CHUNK):
        e.write(d + k, block[:min(CHUNK, n - k)])


def memmove_handler(dst_reg, src_reg, n_reg):
    """Gestionnaire memmove générique (BlockMoveData : src, dst, n ; R3_MemMove : dst, src, n).
    EN: Generic memmove handler (BlockMoveData: src, dst, n; R3_MemMove: dst, src, n)."""
    def h(e):
        copy_mem(e, e.reg(dst_reg), e.reg(src_reg), e.reg(n_reg))
    return h


BLOCKMOVEDATA = memmove_handler(UC_PPC_REG_4, UC_PPC_REG_3, UC_PPC_REG_5)
R3_MEMMOVE = memmove_handler(UC_PPC_REG_3, UC_PPC_REG_4, UC_PPC_REG_5)
