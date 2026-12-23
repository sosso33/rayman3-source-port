#!/usr/bin/env python3
"""Inventaire des dépendances ordre des octets / taille des pointeurs / ABI dans src (lecture seule).
Usage : scan.py SRC [CATEGORIE] -> comptes par module, ou lignes d'une catégorie.

EN: Inventory of the byte order / pointer size / ABI dependencies in src (read-only).
Usage: scan.py SRC [CATEGORY] -> counts per module, or lines of one category."""
import os, re, sys, collections

SRC = sys.argv[1]
ONLY = sys.argv[2] if len(sys.argv) > 2 else None

T = r'(?:const\s+)?(?:ubiU32|ubiS32|ubiU16|ubiS16|ubiU8|ubiS8|char|unsigned char|signed char|short|int|long|unsigned long|float|MTH_tdxReal|void\s*\*)'
PATS = {
    # 1. ordre des octets
    # EN: 1. byte order
    'shift_byte': r'(<<|>>)\s*(8|16|24)\b',
    'mask_byte': r'&\s*0x(?:ff|FF|ff00|FF00|ff0000|FF0000|ff000000|FF000000|ffff0000|FFFF0000|0000ffff|0000FFFF|ffff|FFFF)u?\b',
    'cast_narrow_ptr': r'\(\s*(?:const\s+)?(?:ubiU8|ubiS8|char|unsigned char|signed char|ubiU16|ubiS16|short)\s*\*\s*\)\s*&',
    'punning_deref': r'\*\s*\(\s*' + T + r'\s*\*+\s*\)',
    'union': r'\bunion\b',
    'multichar': r"'[^'\\]{2,4}'",
    'byteswap': r'R3_ByteSwap\w*|ByteSwap|SWAP|Swap\w*|bswap',
    # 2. champs de bits
    # EN: 2. bit fields
    'bitfield': r'^\s*(?:unsigned|signed|ubiU\d+|ubiS\d+|int|char|short|long)[\w\s]*\b\w+\s*:\s*\d+\s*[;,]',
    # 3. pointeurs
    # EN: 3. pointers
    'ptr_to_u32': r'\(\s*(?:ubiU32|ubiS32|unsigned int|int|long|unsigned long)\s*\)\s*(?:&|\(\s*\w+\s*\*|p_|h_?[A-Z]|d_|a_)',
    'raw_offset': r'\(\s*(?:const\s+)?(?:ubiU8|ubiS8|char|unsigned char)\s*\*\s*\)[^;]{0,80}?\+\s*(?:0x[0-9a-fA-F]+|\d+)\b',
    'sizeof_const': r'\b(?:4|8)\s*\*\s*\w*(?:Nb|Count|lIndex|i\b)|\bsizeof\s*\(\s*(?:void\s*\*|\w+\s*\*)\s*\)',
    # 4. ABI
    'long': r'\b(?:unsigned\s+)?long\b(?!\s+long)',
    'double': r'\bdouble\b',
    'plain_char_cmp': r'\bchar\s+\w+\s*[;=]',
    'fn_ptr_cast': r'\(\s*\w+\s*\(\s*\*\s*\)\s*\(',
    'aUnknown': r'\ba(?:Unknown|Pad)[0-9a-fA-F_]*\s*\[',
    'check_offset': r'R3_CHECK_OFFSET\(',
    'static_sizeof': r'_Static_assert\s*\(\s*sizeof',
}
RX = {k: re.compile(v) for k, v in PATS.items()}

def strip_comments(text):
    out, i, n = [], 0, len(text)
    while i < n:
        if text.startswith('/*', i):
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r'[^\n]', ' ', text[i:j])); i = j
        elif text.startswith('//', i):
            j = text.find('\n', i); j = n if j < 0 else j
            out.append(' ' * (j - i)); i = j
        elif text[i] == '"':
            j = i + 1
            while j < n and text[j] != '"':
                j += 2 if text[j] == '\\' else 1
            out.append('"' + ' ' * (j - i - 1) + '"'); i = j + 1
        else:
            out.append(text[i]); i += 1
    return ''.join(out)

counts = collections.defaultdict(collections.Counter)
for root, _, files in os.walk(SRC):
    for f in sorted(files):
        if not f.endswith(('.c', '.h')):
            continue
        p = os.path.join(root, f)
        mod = os.path.relpath(p, SRC).split(os.sep)[0]
        raw = open(p, encoding='utf-8', errors='replace').read()
        code = strip_comments(raw)
        rawl = raw.split('\n')
        for ln, line in enumerate(code.split('\n'), 1):
            for k, rx in RX.items():
                m = len(rx.findall(line))
                if m:
                    counts[k][mod] += m
                    if ONLY == k:
                        print(f'{os.path.relpath(p, SRC)}:{ln}: {rawl[ln-1].strip()[:200]}')
if not ONLY:
    for k in PATS:
        c = counts[k]
        top = ', '.join(f'{m} {n}' for m, n in c.most_common(8))
        print(f'{k:16s} {sum(c.values()):6d}  {top}')
