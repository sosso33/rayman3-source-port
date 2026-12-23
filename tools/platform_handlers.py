#!/usr/bin/env python3
"""
platform_handlers.py — fonctions de bibliothèque servies à l'identique au code d'origine (imports CFM) et au code
recompilé (symboles de même nom), sous Unicorn. Arguments entiers dans r3…, flottants dans f1… (les deux ABI
coïncident pour ces fonctions : pas de mélange entier/flottant avant un flottant).

HANDLERS : nom -> fonction(emu). L'état (graine de rand) est remis à zéro par reset() avant chaque exécution.
Les fonctions à nombre variable d'arguments (sprintf, printf…) ne sont pas servies : conventions différentes.

Mathématiques : calculées par la libm de l'hôte, en double. Les deux versions reçoivent le même résultat (le
banc compare la logique, pas la bibliothèque). La bibliothèque mathématique du code de référence est une
décision à part (README).

EN: platform_handlers.py — library functions served identically to the original code (CFM imports) and to the
rewritten code (symbols of the same name), under Unicorn. Integer arguments in r3…, floats in f1… (the two
ABIs coincide for these functions: no integer/float mix before a float).

HANDLERS: name -> function(emu). The state (rand seed) is reset to zero by reset() before each run.
Functions with a variable number of arguments (sprintf, printf…) are not served: different conventions.

Mathematics: computed by the host libm, in double. Both versions receive the same result (the bench compares
the logic, not the library). The math library of the reference code is a separate decision (README).
"""
import math
import struct

import pefemu

from unicorn.ppc_const import (UC_PPC_REG_3, UC_PPC_REG_4, UC_PPC_REG_5, UC_PPC_REG_FPR1, UC_PPC_REG_FPR2)

_state = {}


def reset():
    _state.clear()
    _state["rand"] = 1          # MSL : graine initiale 1 | EN: MSL: initial seed 1


def _r(e, k):
    return e.reg((UC_PPC_REG_3, UC_PPC_REG_4, UC_PPC_REG_5)[k])


def _ret(e, v):
    e.set_reg(UC_PPC_REG_3, v & 0xFFFFFFFF)


def _fget(e, k):
    return struct.unpack("<d", struct.pack("<Q", e.mu.reg_read((UC_PPC_REG_FPR1, UC_PPC_REG_FPR2)[k])))[0]


def _fret(e, v):
    e.mu.reg_write(UC_PPC_REG_FPR1, struct.unpack("<Q", struct.pack("<d", v))[0])


def _cstr(e, a, limit=4096):
    out = bytearray()
    while len(out) < limit:
        b = e.read(a + len(out), 1)
        if b == b"\0":
            break
        out += b
    return bytes(out)


def _s32(v):
    v &= 0xFFFFFFFF
    return v - (1 << 32) if v & 0x80000000 else v


# --- mémoire et chaînes --------------------------------------------------------------------------
# EN: --- memory and strings --------------------------------------------------------------------------
def memmove(e):
    d, s, n = _r(e, 0), _r(e, 1), _r(e, 2)
    pefemu.copy_mem(e, d, s, n)
    _ret(e, d)


def memset(e):
    d, c, n = _r(e, 0), _r(e, 1), _r(e, 2)
    pefemu.fill_mem(e, d, c, n)
    _ret(e, d)


def memcmp(e):
    a, b, n = _r(e, 0), _r(e, 1), _r(e, 2)
    r = 0
    for k in range(0, n, pefemu.CHUNK):           # par blocs : n aléatoire jusqu'à 4 Go | EN: by blocks: random n up to 4 GB
        c = min(pefemu.CHUNK, n - k)
        x, y = e.read(a + k, c), e.read(b + k, c)
        if x != y:
            i = next(i for i in range(c) if x[i] != y[i])
            r = x[i] - y[i]
            break
    _ret(e, r)


def strlen(e):
    _ret(e, len(_cstr(e, _r(e, 0))))


def strcpy(e):
    d, s = _r(e, 0), _r(e, 1)
    e.write(d, _cstr(e, s) + b"\0")
    _ret(e, d)


def strncpy(e):
    d, s, n = _r(e, 0), _r(e, 1), _r(e, 2)
    src = _cstr(e, s)[:n]
    e.write(d, src[:n])
    if n > len(src):
        pefemu.fill_mem(e, d + len(src), 0, n - len(src))   # complété par des zéros, par blocs | EN: padded with zeros, by blocks
    _ret(e, d)


def strcat(e):
    d, s = _r(e, 0), _r(e, 1)
    e.write(d + len(_cstr(e, d)), _cstr(e, s) + b"\0")
    _ret(e, d)


def _cmp(x, y):
    for i in range(min(len(x), len(y)) + 1):
        a = x[i] if i < len(x) else 0
        b = y[i] if i < len(y) else 0
        if a != b:
            return a - b
    return 0


def strcmp(e):
    _ret(e, _cmp(_cstr(e, _r(e, 0)), _cstr(e, _r(e, 1))))


def stricmp(e):
    _ret(e, _cmp(_cstr(e, _r(e, 0)).lower(), _cstr(e, _r(e, 1)).lower()))


def strchr(e):
    s, c = _r(e, 0), _r(e, 1) & 0xFF
    t = _cstr(e, s) + b"\0"
    i = t.find(bytes([c]))
    _ret(e, s + i if i >= 0 else 0)


def strrchr(e):
    s, c = _r(e, 0), _r(e, 1) & 0xFF
    t = _cstr(e, s) + b"\0"
    i = t.rfind(bytes([c]))
    _ret(e, s + i if i >= 0 else 0)


def strstr(e):
    s, n = _r(e, 0), _r(e, 1)
    i = _cstr(e, s).find(_cstr(e, n))
    _ret(e, s + i if i >= 0 else 0)


def atoi(e):
    t = _cstr(e, _r(e, 0)).lstrip(b" \t\n\r\f\v")
    sign, i = 1, 0
    if t[:1] in (b"+", b"-"):
        sign, i = (-1 if t[:1] == b"-" else 1), 1
    v = 0
    while i < len(t) and 48 <= t[i] <= 57:
        v = v * 10 + t[i] - 48
        i += 1
    _ret(e, sign * v)


def labs(e):
    v = _s32(_r(e, 0))
    _ret(e, -v if v < 0 else v)


# --- rand de MSL ---------------------------------------------------------------------------------------
# EN: --- MSL rand ------------------------------------------------------------------------------------------
def rand(e):
    _state["rand"] = (_state["rand"] * 1103515245 + 12345) & 0xFFFFFFFF
    _ret(e, (_state["rand"] >> 16) & 0x7FFF)


def srand(e):
    _state["rand"] = _r(e, 0)


# --- mathématiques (double) ----------------------------------------------------------------------------
# EN: --- mathematics (double) ------------------------------------------------------------------------------
def _m1(fn):
    def h(e):
        x = _fget(e, 0)
        try:
            _fret(e, fn(x))
        except (ValueError, OverflowError):
            _fret(e, float("nan"))
    return h


def _pow(e):
    try:
        _fret(e, math.pow(_fget(e, 0), _fget(e, 1)))
    except (ValueError, OverflowError):
        _fret(e, float("nan"))


def _atan2(e):
    _fret(e, math.atan2(_fget(e, 0), _fget(e, 1)))


def _fmod(e):
    try:
        _fret(e, math.fmod(_fget(e, 0), _fget(e, 1)))
    except ValueError:
        _fret(e, float("nan"))


# --- Win32 émulé (Macdoze) : sans effet dans le banc ----------------------------------------------------
# EN: --- emulated Win32 (Macdoze): no effect on the bench ---------------------------------------------------
def _nop(e):
    _ret(e, 0)


HANDLERS = {
    "memmove": memmove, "memcpy": memmove, "memset": memset, "memcmp": memcmp,
    "strlen": strlen, "strcpy": strcpy, "strncpy": strncpy, "strcat": strcat, "strcmp": strcmp,
    "stricmp": stricmp, "strchr": strchr, "strrchr": strrchr, "strstr": strstr, "atoi": atoi, "labs": labs,
    "abs": labs, "rand": rand, "srand": srand,
    "sqrt": _m1(math.sqrt), "sin": _m1(math.sin), "cos": _m1(math.cos), "tan": _m1(math.tan),
    "acos": _m1(math.acos), "asin": _m1(math.asin), "atan": _m1(math.atan), "exp": _m1(math.exp),
    "log": _m1(math.log), "floor": _m1(math.floor), "ceil": _m1(math.ceil), "fabs": _m1(math.fabs),
    "pow": _pow, "atan2": _atan2, "fmod": _fmod,
    "EnterCriticalSection": _nop, "LeaveCriticalSection": _nop, "OutputDebugStringA": _nop,
    "__register_global_object": _nop,
}
