#!/usr/bin/env python3
"""
imports.py — appels du code recompilé vers les bibliothèques du système (imports CFM du fragment), pour les bancs.

Le code de référence appelle la bibliothèque C par ses noms standard (memset, strcpy, sqrt, sprintf…) et les
services propres au portage par des noms R3_… (src/platform/r3_port.h) quand le nom d'origine n'est pas un
identifiant C lisible (opérateurs C++ new/delete). BlockMoveData (Mac : source, destination, taille) est écrit
R3_MemMove (destination, source, taille), servi par le banc comme memmove. ALIASES donne, pour un nom du code recompilé, les noms d'import qui le servent, dans
l'ordre de préférence. Les fonctions Win32 imitées par le portage (EnterCriticalSection, Sleep, OutputDebugStringA…)
gardent leur nom.

Fonctions à nombre variable d'arguments (printf et apparentées) : sous CFM, un double passé en argument variable
occupe aussi deux mots entiers (va_arg les lit dans la zone de paramètres) ; sous SysV il n'est que dans f1….
cfm_kinds() lit la chaîne de format pour recaler les arguments (icall.IndirectCalls.enter).

EN: imports.py — calls from the rewritten code to the system libraries (CFM imports of the fragment), for the
test benches.

The reference code calls the C library by its standard names (memset, strcpy, sqrt, sprintf…) and the
port-specific services by R3_… names (src/platform/r3_port.h) when the original name is not a readable C
identifier (C++ new/delete operators). BlockMoveData (Mac: source, destination, size) is written R3_MemMove
(destination, source, size), served by the bench like memmove. ALIASES gives, for a name of the rewritten
code, the import names that serve it, in order of preference. The Win32 functions imitated by the port
(EnterCriticalSection, Sleep, OutputDebugStringA…) keep their names.

Functions with a variable number of arguments (printf and relatives): under CFM, a double passed as a variable
argument also occupies two integer words (va_arg reads them in the parameter area); under SysV it is only in
f1…. cfm_kinds() reads the format string to realign the arguments (icall.IndirectCalls.enter).
"""
import re

ALIASES = {
    "R3_MemMove": ("memmove",),     # pas BlockMoveData : (source, destination), l'ordre inverse | EN: not BlockMoveData: (source, destination), the reverse order
    "R3_New": ("__nw__FUl",),
    "R3_NewArray": ("__nwa__FUl",),
    "R3_Delete": ("__dl__FPv",),
    "R3_DeleteArray": ("__dla__FPv",),
    # méthodes statiques de classes C++ des bibliothèques du portage (src/platform/r3_port.h)
    # EN: static methods of C++ classes of the port libraries (src/platform/r3_port.h)
    "R3_ByteSwapDataBlock": ("ByteSwapDataBlock__9CByteSwapFPvll",),
    "R3_ByteSwapApplyTemplate": ("ApplyTemplate__9CByteSwapFPvPClll",),
    "R3_ByteSwapFread": ("fread__9CByteSwapFPvUlUlPQ23std5_FILE",),
    "R3_Unlink": ("_unlink__7MacDozeFPCc",),
}

# nombre de paramètres fixes (tous des mots) avant la chaîne de format comprise
# EN: number of fixed parameters (all words) before and including the format string
VARIADIC = {"printf": 1, "sprintf": 2, "fprintf": 2, "sscanf": 2, "fscanf": 2, "scanf": 1, "snprintf": 3,
            "vsprintf": None, "vprintf": None}

_CONV = re.compile(r"%([-+ #0]*)(\*|\d+)?(?:\.(\*|\d+))?(hh|h|ll|l|L)?([diouxXcspnfeEgGaA%])")


def format_kinds(fmt, scanf=False):
    """Suite des arguments variables d'une chaîne de format : « i » (mot) ou « D » (double).
    EN: Sequence of the variable arguments of a format string: "i" (word) or "D" (double)."""
    out = []
    for m in _CONV.finditer(fmt):
        flags, width, prec, length, conv = m.groups()
        if conv == "%":
            continue
        if width == "*" and not scanf:
            out.append("i")
        if prec == "*" and not scanf:
            out.append("i")
        if scanf or conv in "diouxXcspn":
            out.append("i")
            if length == "ll" and not scanf:
                out.append("i")
        else:
            out.append("D")
    return out


def cfm_kinds(name, read_str):
    """Paramètres CFM d'un appel à `name` ; read_str(rang du mot SysV) -> chaîne. None : pas variable.
    EN: CFM parameters of a call to `name`; read_str(rank of the SysV word) -> string. None: not variadic."""
    n = VARIADIC.get(name)
    if n is None:
        return None
    fmt = read_str(n - 1)
    return ["i"] * n + format_kinds(fmt, scanf=name.endswith("scanf"))


def import_names(sym):
    """Noms d'import possibles pour un symbole du code recompilé.
    EN: Possible import names for a symbol of the rewritten code."""
    return ALIASES.get(sym, (sym,))


# Arguments comparés par le banc aléatoire (journal des appels) : nombre de mots entiers, ou « f » + nombre de
# flottants. Un import absent de la table n'est comparé que par son nom (ses registres d'arguments ne sont pas
# connus : un registre non utilisé contient des restes qui diffèrent entre les deux versions).
# EN: Arguments compared by the random test bench (call log): number of integer words, or "f" + number of floats.
# An import absent from the table is compared only by its name (its argument registers are unknown: an unused
# register holds leftovers that differ between the two versions).
ARGS = {
    "memmove": 3, "memcpy": 3, "BlockMoveData": 3, "memset": 3, "memcmp": 3, "strlen": 1, "strcpy": 2,
    "strncpy": 3, "strcat": 2, "strncat": 3, "strcmp": 2, "stricmp": 2, "strchr": 2, "strrchr": 2, "strstr": 2,
    "atoi": 1, "atol": 1, "rand": 0, "srand": 1, "sprintf": 2, "printf": 1, "sscanf": 2, "__nw__FUl": 1,
    "__dl__FPv": 1, "__nwa__FUl": 1, "__dla__FPv": 1, "free": 1, "malloc": 1, "Sleep": 1, "OutputDebugStringA": 1,
    "EnterCriticalSection": 1, "LeaveCriticalSection": 1, "qsort": 3, "fopen": 2, "fclose": 1,
    "fread": 4, "fwrite": 4, "realloc": 2, "fileno": 1, "fstat": 2, "GetLocalTime": 1,
    "ByteSwapDataBlock__9CByteSwapFPvll": 3, "ApplyTemplate__9CByteSwapFPvPClll": 4,
    "fread__9CByteSwapFPvUlUlPQ23std5_FILE": 4, "_unlink__7MacDozeFPCc": 1,
    "sqrt": "f1", "sin": "f1", "cos": "f1", "tan": "f1", "acos": "f1", "asin": "f1", "atan": "f1", "exp": "f1",
    "log": "f1", "floor": "f1", "ceil": "f1", "fabs": "f1", "pow": "f2", "atan2": "f2", "fmod": "f2",
}
