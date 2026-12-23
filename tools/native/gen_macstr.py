"""Table STR# 1004 de l'application Mac (textes du portage Mac : options d'affichage…) → port/mac_str1004.h.
Octets bruts (Mac Roman), comme les rendait CTextUtilities::GetLocalisedIndString. Le portage Mac 1.0.2 n'a que
l'anglais (STR# 1005 : « 00 English »).

EN: STR# 1004 table of the Mac application (texts of the Mac port: display options…) → port/mac_str1004.h.
Raw bytes (Mac Roman), as CTextUtilities::GetLocalisedIndString returned them. The Mac port 1.0.2 only has
English (STR# 1005: "00 English")."""
import struct, sys, os
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
RSRC = R3ENV + "/guest-root/Applications/Rayman 3/Rayman 3/..namedfork/rsrc"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "port", "mac_str1004.h")

def strlists(path):
    d = open(path, "rb").read()
    do, mo, _dl, ml = struct.unpack(">IIII", d[:16]); m = d[mo:mo + ml]
    tlo = struct.unpack(">H", m[24:26])[0]; nt = struct.unpack(">H", m[tlo:tlo + 2])[0] + 1
    for i in range(nt):
        t, n, ro = struct.unpack(">4sHH", m[tlo + 2 + 8 * i:tlo + 10 + 8 * i])
        if t != b"STR#": continue
        for j in range(n + 1):
            rid, _no, ao = struct.unpack(">hHI", m[tlo + ro + 12 * j:tlo + ro + 12 * j + 8])
            off = ao & 0xffffff; ln = struct.unpack(">I", d[do + off:do + off + 4])[0]; b = d[do + off + 4:do + off + 4 + ln]
            k = struct.unpack(">H", b[:2])[0]; p = 2; L = []
            for _ in range(k): L.append(b[p + 1:p + 1 + b[p]]); p += 1 + b[p]
            yield rid, L

def cstr(b):
    out = ""
    for c in b:
        out += chr(c) if 32 <= c < 127 and chr(c) not in '"\\?' else "\\%03o" % c
    return '"' + out + '"'

tables = dict(strlists(sys.argv[1] if len(sys.argv) > 1 else RSRC))
L = tables[1004]
with open(OUT, "w") as f:
    f.write("/* Généré par tools/native/gen_macstr.py : ressource STR# 1004 de l'application Mac 1.0.2 (rang 1 = indice 0),\n"
            " * octets Mac Roman. */\n")
    f.write("static const char *const r3_a_szMacStr1004[%d] = {\n" % len(L))
    for i, s in enumerate(L):
        f.write("    %s,   /* %d */\n" % (cstr(s), i + 1))
    f.write("};\n")
print(len(L), "chaînes →", os.path.relpath(OUT))
