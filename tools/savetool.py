#!/usr/bin/env python3
"""
savetool.py — lit et écrit les sauvegardes de Rayman 3 (fichiers .sav ; format : docs/format_sauvegarde.md).

  savetool.py dump FICHIER.sav [--json] [--pc]      contenu en clair (texte, ou JSON réutilisable par write)
  savetool.py write ENTREE.json SORTIE.sav          réencode un JSON produit par « dump --json » (éventuellement modifié)
  savetool.py check FICHIER.sav…                    décode puis réencode : doit redonner exactement les mêmes octets
  savetool.py origin FICHIER.sav…                   origine : commun (mêmes octets Mac et PC), mac, pc ou ambigu
  savetool.py convert ENTREE.sav SORTIE.sav --to mac|pc   réécrit pour l'autre version (origine détectée)
  savetool.py dump FICHIER.sav --auto [--json]      contenu, interprété selon l'origine détectée

Code de référence : src/sav2/sav2.c (SAV2_fn_bSaveAllOnDisk, fn_vMyFinishWrite, SAV2_fn_bReadAllFromDisk).
Fichier = 4 octets de clé (petit-boutiste, ^ 0xA55AA55A), puis paquets compressés et chiffrés (octet faible de la
clé, tournée de 29 bits à gauche avant chaque octet) ; contenu décodé = en-tête SAV2_tdstHeader (232 octets),
options tdstGameOptions (36 octets), champs (taille du nom, nom, drapeaux, nombre, valeurs), octet nul final.
Entiers et réels en petit-boutiste (le portage Mac retourne les octets pour garder le format du PC), SAUF :
  - les vecteurs, copiés tels quels (gros-boutistes dans un fichier écrit sur Mac) ;
  - sur Mac, les noms et chaînes de 2 ou 4 octets (zéro final compris) sont écrits à l'envers (macro de
    retournement des scalaires appliquée aux chaînes).
--pc : fichier écrit par la version PC (vecteurs petit-boutistes, noms jamais retournés ; non vérifié).
La clé (tirée par rand() à l'écriture) est conservée dans le JSON : un fichier réécrit sans modification est
identique à l'original.

EN: savetool.py — reads and writes Rayman 3 saves (.sav files; format: docs/format_sauvegarde.md).

  savetool.py dump FILE.sav [--json] [--pc]         content in clear (text, or JSON reusable by write)
  savetool.py write INPUT.json OUTPUT.sav           re-encodes a JSON produced by "dump --json" (possibly edited)
  savetool.py check FILE.sav…                       decodes then re-encodes: must give back exactly the same bytes
  savetool.py origin FILE.sav…                      origin: commun (same bytes Mac and PC), mac, pc or ambigu
  savetool.py convert INPUT.sav OUTPUT.sav --to mac|pc   rewrites for the other version (origin detected)
  savetool.py dump FILE.sav --auto [--json]         content, interpreted according to the detected origin

Reference code: src/sav2/sav2.c (SAV2_fn_bSaveAllOnDisk, fn_vMyFinishWrite, SAV2_fn_bReadAllFromDisk).
File = 4 key bytes (little-endian, ^ 0xA55AA55A), then compressed and encrypted packets (low byte of the key,
rotated 29 bits left before each byte); decoded content = SAV2_tdstHeader header (232 bytes),
tdstGameOptions options (36 bytes), fields (name size, name, flags, count, values), final null byte.
Integers and floats in little-endian (the Mac port swaps the bytes to keep the PC format), EXCEPT:
  - vectors, copied as is (big-endian in a file written on Mac);
  - on Mac, names and strings of 2 or 4 bytes (final zero included) are written backwards (scalar swapping
    macro applied to strings).
--pc: file written by the PC version (little-endian vectors, names never reversed; unverified).
The key (drawn by rand() at writing) is kept in the JSON: a file rewritten without modification is identical
to the original.
"""
import json
import random
import struct
import sys

KEY_MASK = 0xA55AA55A
KEY_FORCED = 0x80018001
PACKET_LITERAL = 0x80
PACKET_MAX = 127
HEADER_SIZE = 232
OPTIONS_SIZE = 36

TYPE_NAMES = {0: "inconnu", 1: "octet", 2: "mot", 3: "long", 4: "réel", 5: "vecteur", 6: "chaîne"}
TYPE_BY_NAME = {v: k for k, v in TYPE_NAMES.items()}
FLAG_SAVE = 0x10          # SAV2_C_ucFlagPersistent (ucSave ou ucPersistent) | EN: SAV2_C_ucFlagPersistent (ucSave or ucPersistent)
FLAG_ON_DISK = 0x20       # SAV2_C_ucFlagOnDisk (ucPersistent)

# environnements (SAV2_tdstHeader.aEnvValue) : premier niveau de chacun (table de la revisite, code+0x29d3a4)
# EN: environments (SAV2_tdstHeader.aEnvValue): first level of each (table of the revisit, code+0x29d3a4)
ENVIRONMENTS = ["total", "Intro_10", "Wood_11", "Swamp_60", "Moor_00", "Knaar_10", "Flash_20", "Sea_10", "Fact_40",
                "Tower_10"]


# --- chiffrement et compression -------------------------------------------------------------------------
# EN: --- encryption and compression -------------------------------------------------------------------------
def _next_key(k):
    return ((k << 29) | (k >> 3)) & 0xFFFFFFFF


def decode(data):
    """Fichier -> (clé, contenu décodé). | EN: File -> (key, decoded content)."""
    if len(data) < 4:
        raise ValueError("fichier trop court")
    key0 = struct.unpack("<I", data[:4])[0] ^ KEY_MASK
    key, i, out = key0, 4, bytearray()
    while i < len(data):
        key = _next_key(key)
        h = data[i] ^ (key & 0xFF)
        i += 1
        if h & PACKET_LITERAL:
            n = h & 0x7F
            if i + n > len(data):
                raise ValueError("paquet tronqué")
            chunk = bytearray(n)
            for j in range(n - 1, -1, -1):       # octets écrits du dernier au premier | EN: bytes written from last to first
                key = _next_key(key)
                chunk[j] = data[i] ^ (key & 0xFF)
                i += 1
            out += chunk
        else:
            out += bytes(h)
    return key0, bytes(out)


def encode(buf, key0):
    """Contenu décodé + clé -> fichier (fn_vMyFinishWrite). | EN: Decoded content + key -> file (fn_vMyFinishWrite)."""
    out = bytearray(struct.pack("<I", key0 ^ KEY_MASK))
    key = key0

    def put(bs):
        nonlocal key
        for b in reversed(bs):
            key = _next_key(key)
            out.append(b ^ (key & 0xFF))

    pos, size = 0, len(buf)

    def byte_at(k):          # l'original lit un octet après la fin (tampon plus grand) : nul au-delà | EN: the original reads one byte past the end (larger buffer): null beyond
        return buf[k] if k < size else 0

    while pos < size:
        while True:          # plage d'octets nuls | EN: run of null bytes
            n = 0
            while byte_at(pos + n) == 0 and pos + n < size and n < PACKET_MAX:
                n += 1
            put([n])
            pos += n
            if n != PACKET_MAX:
                break
        while True:          # plage d'octets non nuls | EN: run of non-null bytes
            n = 0
            while byte_at(pos + n) != 0 and pos + n < size and n < PACKET_MAX:
                n += 1
            put([n | PACKET_LITERAL])
            put(buf[pos:pos + n])
            pos += n
            if n != PACKET_MAX:
                break
    return bytes(out)


# --- en-tête et options ------------------------------------------------------------------------------------
# (nom, format struct petit-boutiste, nombre) ; gabarits SAV2_tdstHeader et tdstGameOptions (include/r3_templates.json)
# EN: --- header and options ------------------------------------------------------------------------------------
# (name, little-endian struct format, count); SAV2_tdstHeader and tdstGameOptions templates
# (include/r3_templates.json)
HEADER_FIELDS = [
    ("aForKeyAlgo", "I", 4, 0x50), ("EndOfGameIsDone", "I", 1, 0x60), ("MaxIndCurrentEnv", "i", 1, 0x64),
    ("fCenteringX", "f", 1, 0x68), ("fCenteringY", "f", 1, 0x6C), ("bWideScreen", "B", 1, 0x70),
    ("bVibration", "B", 1, 0x71), ("bInversionHor", "B", 1, 0x72), ("bInversionVert", "B", 1, 0x73),
    ("aswRedefinedKey", "H", 13, 0x74), ("aswRedefinedPad", "H", 13, 0x8E),
    ("ulWarnedUserAboutAutoSave", "I", 1, 0xA8), ("RevisitMode", "i", 1, 0xAC), ("RevisitEnvScore", "I", 1, 0xB0),
    ("RevisitGlobalScore", "I", 1, 0xB4), ("RevisitEnvironment", "i", 1, 0xB8),
    ("RevisitOriginEnvironment", "i", 1, 0xBC),
]
OPTIONS_FIELDS = ["ulDetails", "ulScreenSize", "ulPal60", "ulScreenSizeLoad", "s32VolumeSound", "s32VolumeVoice",
                  "s32VolumeMusic", "s32VolumeAmbiance", "s32VolumeMenu"]


def _float_out(v):
    if v != v or v in (float("inf"), float("-inf")):
        return {"bits": "0x%08x" % struct.unpack("<I", struct.pack("<f", v))[0]}
    return v


def _float_in(v, fmt="<f"):
    if isinstance(v, dict):
        return struct.pack(fmt[0] + "I", int(v["bits"], 16))
    return struct.pack(fmt, v)


def _cstr_out(b):
    """Chaîne de taille fixe : texte si tout est nul après le premier zéro, sinon octets en hexadécimal.
    EN: Fixed-size string: text if everything is null after the first zero, otherwise bytes in hexadecimal."""
    z = b.find(b"\0")
    if z >= 0 and not any(b[z:]):
        try:
            return b[:z].decode("latin-1")
        except UnicodeDecodeError:
            pass
    return {"hex": b.hex()}


def _cstr_in(v, size):
    if isinstance(v, dict):
        b = bytes.fromhex(v["hex"])
    else:
        b = v.encode("latin-1")
        if len(b) >= size:
            raise ValueError(f"chaîne trop longue ({len(b)} >= {size}) : {v!r}")
    return b.ljust(size, b"\0")


def parse_header(b):
    h = {"aEnvValue": [{"ulNbCage": c, "ulScore": s} for c, s in
                       (struct.unpack_from("<II", b, 8 * i) for i in range(10))]}
    for name, fmt, n, off in HEADER_FIELDS:
        vals = list(struct.unpack_from("<%d%s" % (n, fmt), b, off))
        if fmt == "f":
            vals = [_float_out(v) for v in vals]
        h[name] = vals if n > 1 else vals[0]
    h["szLevelName"] = _cstr_out(b[0xC0:0xD4])
    h["szLevelNameAfterRevisit"] = _cstr_out(b[0xD4:0xE8])
    return h


def build_header(h):
    b = bytearray(HEADER_SIZE)
    for i, e in enumerate(h["aEnvValue"]):
        struct.pack_into("<II", b, 8 * i, e["ulNbCage"], e["ulScore"])
    for name, fmt, n, off in HEADER_FIELDS:
        vals = h[name] if n > 1 else [h[name]]
        if len(vals) != n:
            raise ValueError(f"{name} : {n} valeurs attendues")
        for k, v in enumerate(vals):
            size = struct.calcsize(fmt)
            if fmt == "f":
                b[off + k * size:off + (k + 1) * size] = _float_in(v)
            else:
                struct.pack_into("<" + fmt, b, off + k * size, v)
    b[0xC0:0xD4] = _cstr_in(h["szLevelName"], 20)
    b[0xD4:0xE8] = _cstr_in(h["szLevelNameAfterRevisit"], 20)
    return bytes(b)


# --- champs --------------------------------------------------------------------------------------------------
# EN: --- fields --------------------------------------------------------------------------------------------------
def _swapped_text(b, mac):
    """Nom ou chaîne : retourné sur Mac si 2 ou 4 octets (SAV2_fn_vSwapValue).
    EN: Name or string: reversed on Mac if 2 or 4 bytes (SAV2_fn_vSwapValue)."""
    return b[::-1] if mac and len(b) in (2, 4) else b


def _text_out(b):
    if b.endswith(b"\0") and b"\0" not in b[:-1]:
        return b[:-1].decode("latin-1")
    return {"hex": b.hex()}


def _text_in(v):
    if isinstance(v, dict):
        return bytes.fromhex(v["hex"])
    return v.encode("latin-1") + b"\0"


def parse_fields(buf, pos, mac):
    vec = ">3f" if mac else "<3f"
    fields = []
    while True:
        n = buf[pos]
        pos += 1
        if n == 0:
            break
        name = _swapped_text(buf[pos:pos + n], mac)
        pos += n
        flags, count = buf[pos], buf[pos + 1]
        pos += 2
        t = flags & 0x0F
        f = {"name": _text_out(name), "type": TYPE_NAMES.get(t, t), "flags": "0x%02x" % flags, "count": count}
        vals = []
        if count == 1:
            items = [None]
        else:
            items = range(count)
        for _ in items:
            if t == 1:
                vals.append(buf[pos]); pos += 1
            elif t == 2:
                vals.append(struct.unpack_from("<H", buf, pos)[0]); pos += 2
            elif t == 3:
                vals.append(struct.unpack_from("<I", buf, pos)[0]); pos += 4
            elif t == 4:
                vals.append(_float_out(struct.unpack_from("<f", buf, pos)[0])); pos += 4
            elif t == 5:
                size = 12 if count == 1 else 12 * count     # tableau : count * 12 octets par vecteur (sic) | EN: array: count * 12 bytes per vector (sic)
                raw = buf[pos:pos + size]
                v = [_float_out(x) for x in struct.unpack(vec, raw[:12])]
                vals.append(v if size == 12 else {"vecteur": v, "hex": raw.hex()})
                pos += size
            elif t == 6:
                ln = buf[pos]
                pos += 1
                vals.append(_text_out(_swapped_text(buf[pos:pos + ln], mac)))
                pos += ln
            else:
                break                                      # type sans valeur (l'original ne lit rien) | EN: type without value (the original reads nothing)
        f["values"] = vals
        fields.append(f)
    return fields, pos


def build_fields(fields, mac):
    vec = ">3f" if mac else "<3f"
    out = bytearray()
    for f in fields:
        name = _text_in(f["name"])
        t = f["type"] if isinstance(f["type"], int) else TYPE_BY_NAME[f["type"]]
        flags = int(f["flags"], 16) if "flags" in f else (t | FLAG_SAVE | FLAG_ON_DISK)
        if flags & 0x0F != t:
            raise ValueError(f"{f['name']} : type et drapeaux incohérents")
        vals = f["values"]
        count = f.get("count", len(vals))
        if t in range(1, 7) and len(vals) != count:
            raise ValueError(f"{f['name']} : {count} valeurs attendues, {len(vals)} données")
        out += bytes([len(name)]) + _swapped_text(name, mac) + bytes([flags, count])
        for v in vals:
            if t == 1:
                out += bytes([v])
            elif t == 2:
                out += struct.pack("<H", v)
            elif t == 3:
                out += struct.pack("<I", v & 0xFFFFFFFF)
            elif t == 4:
                out += _float_in(v)
            elif t == 5:
                if isinstance(v, dict):
                    out += bytes.fromhex(v["hex"])
                else:
                    out += b"".join(_float_in(x, vec[0] + "f") for x in v)
            elif t == 6:
                s = _swapped_text(_text_in(v), mac)
                out += bytes([len(s)]) + s
    return bytes(out + b"\0")


# --- fichier complet -----------------------------------------------------------------------------------------
# EN: --- whole file ----------------------------------------------------------------------------------------------
def load(data, mac=True):
    key, buf = decode(data)
    if len(buf) < HEADER_SIZE + OPTIONS_SIZE + 1:
        raise ValueError("contenu trop court")
    opts = dict(zip(OPTIONS_FIELDS, struct.unpack_from("<4I5i", buf, HEADER_SIZE)))
    fields, end = parse_fields(buf, HEADER_SIZE + OPTIONS_SIZE, mac)
    d = {"plateforme": "mac" if mac else "pc", "key": "0x%08x" % key, "header": parse_header(buf[:HEADER_SIZE]),
         "options": opts, "fields": fields}
    if end != len(buf):
        d["trailing"] = buf[end:].hex()
    return d


def save(d):
    mac = d.get("plateforme", "mac") == "mac"
    if "key" in d:
        key = int(d["key"], 16)
    else:
        key = random.getrandbits(15) | KEY_FORCED         # comme le jeu : rand() | 0x80018001 | EN: like the game: rand() | 0x80018001
    buf = build_header(d["header"])
    o = d["options"]
    buf += struct.pack("<4I5i", *(o[k] for k in OPTIONS_FIELDS))
    buf += build_fields(d["fields"], mac)
    buf += bytes.fromhex(d.get("trailing", ""))
    return encode(buf, key)


def _oddities(d):
    """Indices d'une mauvaise interprétation : noms ou textes qui ne sont pas des chaînes C (retournés), réels de
    vecteur non finis ou démesurés (mauvais ordre des octets).

    EN: Signs of a wrong interpretation: names or texts that are not C strings (reversed), non-finite or oversized
    vector floats (wrong byte order)."""
    bad = 0
    for f in d["fields"]:
        bad += isinstance(f["name"], dict)
        for v in f["values"]:
            if isinstance(v, dict) and "hex" in v and "vecteur" not in v:
                bad += 1                                   # texte illisible | EN: unreadable text
            vec = v.get("vecteur") if isinstance(v, dict) else (v if f["type"] == "vecteur" else None)
            if vec:
                bad += sum(1 for x in vec if not isinstance(x, (int, float)) or x != x or abs(x) > 1e7
                           or (x != 0 and abs(x) < 1e-30))
    return bad


def detect(data):
    """Origine d'une sauvegarde : « commun » (mêmes octets sur Mac et sur PC : seulement des entiers, réels et noms
    de longueur autre que 1 ou 3, ce qui est le cas des sauvegardes du jeu), « mac », « pc », ou « ambigu ».
    Les fichiers ne diffèrent que par les vecteurs (gros-boutiens sur Mac) et les noms et textes de 2 ou 4 octets
    (retournés sur Mac). -> (origine, contenu interprété dans cette origine)

    EN: Origin of a save: "commun" (same bytes on Mac and PC: only integers, floats and names of length other than 1
    or 3, which is the case of the game's saves), "mac", "pc", or "ambigu". The files differ only by the vectors
    (big-endian on Mac) and by the names and texts of 2 or 4 bytes (reversed on Mac). -> (origin, content
    interpreted in this origin)"""
    dm, dp = load(data, True), load(data, False)
    strip = lambda d: json.dumps(d["fields"], sort_keys=True)
    if strip(dm) == strip(dp):
        dm["plateforme"] = "mac"
        return "commun", dm
    bm, bp = _oddities(dm), _oddities(dp)
    if bm < bp:
        return "mac", dm
    if bp < bm:
        return "pc", dp
    return "ambigu", dm


def describe(d):
    h, lines = d["header"], []
    lines.append(f"clé de chiffrement : {d['key']}   (plateforme : {d['plateforme']})")
    lines.append(f"niveau de reprise (szLevelName) : {h['szLevelName']!r}")
    lines.append(f"plus grand environnement atteint (MaxIndCurrentEnv) : {h['MaxIndCurrentEnv']}"
                 + (f" ({ENVIRONMENTS[h['MaxIndCurrentEnv']]})" if 0 <= h['MaxIndCurrentEnv'] < 10 else ""))
    lines.append(f"fin du jeu atteinte (EndOfGameIsDone) : {h['EndOfGameIsDone']}")
    lines.append("environnements (cages, score) :")
    for i, e in enumerate(h["aEnvValue"]):
        lines.append(f"  {i} {ENVIRONMENTS[i]:<9} cages {e['ulNbCage']:>4}  score {e['ulScore']:>7}")
    lines.append(f"code de fin (aForKeyAlgo) : {' '.join('%08x' % x for x in h['aForKeyAlgo'])}")
    lines.append(f"revisite : mode {h['RevisitMode']}, environnement {h['RevisitEnvironment']}, origine "
                 f"{h['RevisitOriginEnvironment']}, score env. {h['RevisitEnvScore']}, score total "
                 f"{h['RevisitGlobalScore']}, niveau après revisite {h['szLevelNameAfterRevisit']!r}")
    lines.append(f"menu : centrage {h['fCenteringX']}, {h['fCenteringY']} ; écran large {h['bWideScreen']} ; "
                 f"vibrations {h['bVibration']} ; inversion hor. {h['bInversionHor']}, vert. {h['bInversionVert']} ; "
                 f"averti de la sauvegarde automatique {h['ulWarnedUserAboutAutoSave']}")
    lines.append(f"touches : {' '.join('%02x' % k for k in h['aswRedefinedKey'])}")
    lines.append(f"manette : {' '.join('%02x' % k for k in h['aswRedefinedPad'])}")
    lines.append("options : " + ", ".join(f"{k} {v}" for k, v in d["options"].items()))
    lines.append("champs (nom, type, drapeaux, valeurs) :")
    for f in d["fields"]:
        v = f["values"]
        if f["count"] > 4:
            nz = [(i, x) for i, x in enumerate(v) if x not in (0, 0.0)]
            vs = f"{f['count']} valeurs, non nulles : " + (", ".join(f"[{i}]={x:#x}" if isinstance(x, int) else
                                                                    f"[{i}]={x}" for i, x in nz) or "aucune")
        else:
            vs = ", ".join(map(str, v))
        lines.append(f"  {f['name']!r:<22} {f['type']:<7} {f['flags']}  {vs}")
    if "trailing" in d:
        lines.append(f"octets après la fin : {d['trailing']}")
    return "\n".join(lines)


def main(argv):
    if len(argv) < 2 or argv[0] not in ("dump", "write", "check", "origin", "convert"):
        print(__doc__)
        return 2
    cmd, args = argv[0], [a for a in argv[1:] if not a.startswith("--")]
    mac = "--pc" not in argv
    if cmd == "origin":
        for p in args:
            print(f"{detect(open(p, 'rb').read())[0]:7s} {p}")
        return 0
    if cmd == "convert":
        to = argv[argv.index("--to") + 1] if "--to" in argv else None
        if to not in ("mac", "pc"):
            print("convert ENTREE.sav SORTIE.sav --to mac|pc")
            return 2
        args = [a for a in args if a not in ("mac", "pc")]
        origin, d = detect(open(args[0], "rb").read())
        if origin == "ambigu":
            print("origine ambiguë : indiquer l'interprétation avec dump --json [--pc] puis write")
            return 1
        d["plateforme"] = to
        open(args[1], "wb").write(save(d))
        print(f"{args[0]} ({origin}) -> {args[1]} ({to})")
        return 0
    if cmd == "dump" and "--auto" in argv:
        d = detect(open(args[0], "rb").read())[1]
        print(json.dumps(d, indent=1, ensure_ascii=False) if "--json" in argv else describe(d))
        return 0
    if cmd == "dump":
        d = load(open(args[0], "rb").read(), mac)
        print(json.dumps(d, indent=1, ensure_ascii=False) if "--json" in argv else describe(d))
    elif cmd == "write":
        open(args[1], "wb").write(save(json.load(open(args[0], encoding="utf-8"))))
    else:
        bad = 0
        for p in args:
            data = open(p, "rb").read()
            d = json.loads(json.dumps(load(data, mac)))      # passage par le texte JSON, comme dump puis write | EN: go through the JSON text, like dump then write
            same = save(d) == data
            bad += not same
            print(f"{'IDENTIQUE' if same else 'DIFFÉRENT'}  {p} ({len(data)} octets)")
        return 1 if bad else 0
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
