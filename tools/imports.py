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
"""
import re

ALIASES = {
    "R3_MemMove": ("memmove",),     # pas BlockMoveData : (source, destination), l'ordre inverse
    "R3_New": ("__nw__FUl",),
    "R3_NewArray": ("__nwa__FUl",),
    "R3_Delete": ("__dl__FPv",),
    "R3_DeleteArray": ("__dla__FPv",),
    # méthodes statiques de classes C++ des bibliothèques du portage (src/platform/r3_port.h)
    "R3_ByteSwapDataBlock": ("ByteSwapDataBlock__9CByteSwapFPvll",),
    "R3_ByteSwapApplyTemplate": ("ApplyTemplate__9CByteSwapFPvPClll",),
    "R3_ByteSwapFread": ("fread__9CByteSwapFPvUlUlPQ23std5_FILE",),
    "R3_Unlink": ("_unlink__7MacDozeFPCc",),
}

# nombre de paramètres fixes (tous des mots) avant la chaîne de format comprise
VARIADIC = {"printf": 1, "sprintf": 2, "fprintf": 2, "sscanf": 2, "fscanf": 2, "scanf": 1, "snprintf": 3,
            "vsprintf": None, "vprintf": None}

_CONV = re.compile(r"%([-+ #0]*)(\*|\d+)?(?:\.(\*|\d+))?(hh|h|ll|l|L)?([diouxXcspnfeEgGaA%])")


def format_kinds(fmt, scanf=False):
    """Suite des arguments variables d'une chaîne de format : « i » (mot) ou « D » (double)."""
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
    """Paramètres CFM d'un appel à `name` ; read_str(rang du mot SysV) -> chaîne. None : pas variable."""
    n = VARIADIC.get(name)
    if n is None:
        return None
    fmt = read_str(n - 1)
    return ["i"] * n + format_kinds(fmt, scanf=name.endswith("scanf"))


def import_names(sym):
    """Noms d'import possibles pour un symbole du code recompilé."""
    return ALIASES.get(sym, (sym,))


# Arguments comparés par le banc aléatoire (journal des appels) : nombre de mots entiers, ou « f » + nombre de
# flottants. Un import absent de la table n'est comparé que par son nom (ses registres d'arguments ne sont pas
# connus : un registre non utilisé contient des restes qui diffèrent entre les deux versions).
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
