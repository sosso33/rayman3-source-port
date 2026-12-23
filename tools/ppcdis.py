#!/usr/bin/env python3
"""ppcdis.py — désassemblage PowerPC 32 bits big-endian par llvm-mc (capstone ignore fcmpo et d'autres).
disasm(octets, adresse) -> [(adresse, mnémonique, opérandes, octets)] ; les branches sont rendues en
adresses absolues.

EN: ppcdis.py — 32-bit big-endian PowerPC disassembly via llvm-mc (capstone ignores fcmpo and others).
disasm(bytes, address) -> [(address, mnemonic, operands, bytes)]; branches are given as absolute addresses."""
import re, subprocess
LLVM_MC = "/opt/homebrew/opt/llvm/bin/llvm-mc"
def disasm(code, addr):
    words = [code[i:i + 4] for i in range(0, len(code) - 3, 4)]
    src = "\n".join(" ".join(f"0x{b:02x}" for b in w) for w in words)
    r = subprocess.run([LLVM_MC, "--disassemble", "-triple=powerpc-unknown-linux-gnu", "-mcpu=7450",
                        "--ppc-asm-full-reg-names", "--print-imm-hex"],
                       input=src, capture_output=True, text=True)
    bad = {int(m.group(1)) - 1 for m in re.finditer(r"<stdin>:(\d+):\d+: warning: invalid instruction", r.stderr)}
    valid = [k for k in range(len(words)) if k not in bad]
    lines = [l.strip() for l in r.stdout.splitlines() if l.strip() and not l.strip().startswith(".text")]
    if len(lines) != len(valid):
        raise RuntimeError(f"llvm-mc : {len(lines)} lignes pour {len(valid)} mots valides")
    res = []
    for k, l in zip(valid, lines):
        a = addr + 4 * k
        parts = l.split(None, 1)
        mn, ops = parts[0], (parts[1] if len(parts) > 1 else "")
        # branches relatives : llvm-mc affiche un déplacement ; on le rend absolu
        # EN: relative branches: llvm-mc prints a displacement; it is made absolute
        if re.match(r"^b[a-z]*$", mn) and not mn.endswith(("lr", "ctr", "lrl", "ctrl")) and not mn.endswith("a"):
            m = re.search(r"\.([+-])(0x[0-9a-f]+|\d+)$", ops)
            if m:
                d = int(m.group(2), 0) * (1 if m.group(1) == "+" else -1)
                ops = ops[:m.start()] + hex(a + d)
        res.append((a, mn, ops, words[k]))
    return res


_CACHE = {}


def code_listing(pef, cache_path):
    """Désassemblage complet de la section de code (mis en cache) -> {adresse : (mnémonique, opérandes)}.
    EN: Full disassembly of the code section (cached) -> {address: (mnemonic, operands)}."""
    import os, pickle
    if cache_path in _CACHE:
        return _CACHE[cache_path]
    if os.path.exists(cache_path):
        d = pickle.load(open(cache_path, "rb"))
    else:
        d = {}
        step = 0x40000
        for base in range(0, len(pef.code), step):
            for a, mn, ops, _ in disasm(pef.code[base:base + step], base):
                d[a] = (mn, ops)
        pickle.dump(d, open(cache_path, "wb"))
    _CACHE[cache_path] = d
    return d


def func_body(listing, code, off, size):
    """Instructions d'une fonction [(adresse, mnémonique, opérandes)], jusqu'à la table de traceback
    (mot nul après un saut inconditionnel ou un retour).

    EN: Instructions of a function [(address, mnemonic, operands)], up to the traceback table
    (null word after an unconditional jump or a return)."""
    out = []
    for a in range(off, off + size, 4):
        if code[a:a + 4] == b"\0\0\0\0" and out and out[-1][1] in ("blr", "b", "bctr"):
            break
        if a in listing:
            out.append((a, *listing[a]))
    return out


class Insn:
    __slots__ = ("address", "mnemonic", "op_str", "bytes")

    def __init__(self, address, mnemonic, op_str, b):
        self.address, self.mnemonic, self.op_str, self.bytes = address, mnemonic, op_str, b


def insns(pef, listing, off, size):
    """Comme capstone.disasm : instructions de [off, off+size) (mots invalides omis).
    EN: Like capstone.disasm: instructions of [off, off+size) (invalid words omitted)."""
    for a in range(off, off + size, 4):
        if a in listing:
            mn, ops = listing[a]
            yield Insn(a, mn, ops, pef.code[a:a + 4])
