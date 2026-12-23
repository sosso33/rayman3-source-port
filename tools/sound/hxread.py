#!/usr/bin/env python3
"""hxread.py — lecteur de référence des banques de sons de Rayman 3 (moteur usnd / Hxaudio d'Ubisoft).

Format : docs/son_banques.md. Tout est petit-boutiste (les fichiers sont identiques sur Mac et PC).

Usage :
  hxread.py liste BANQUE.HXC [--tout]       index et objets de la banque (événements, sons, aléatoires…)
  hxread.py evenements BANQUE.HXC           événements : type, ressource jouée, paramètres, chaîne de résolution
  hxread.py extraire BANQUE.HXC [DOSSIER] [--filtre MOTIF] [--max N]
                                            décode les sons référencés en WAV 16 bits (dossier par défaut :
                                            $R3_SON_SORTIE, sinon ./son_wav)
  hxread.py programme BANQUE.HXC [ID]       programmes (thèmes musicaux) : en-tête, chaînes, désassemblage brut
  hxread.py mesure [--decoder N|--tout]     part des objets compris et des sons décodés sur toutes les banques
  hxread.py bnh FICHIER.BNH                 manifeste texte d'une banque

Données : $R3_SON (dossier World/Sound) ; par défaut l'installation Mac de r3env.
Le décodeur ADPCM existe en Python (référence lisible) et en C (tools/sound/ubiadpcm.c, compilé à la volée dans
$TMPDIR si un compilateur est là) ; les deux sont comparés par « mesure ».

EN: hxread.py — reference reader of the Rayman 3 sound banks (Ubisoft's usnd / Hxaudio engine).

Format: docs/son_banques.md. Everything is little-endian (the files are identical on Mac and PC).

Usage:
  hxread.py liste BANK.HXC [--tout]         index and objects of the bank (events, sounds, randoms…)
  hxread.py evenements BANK.HXC             events: type, resource played, parameters, resolution chain
  hxread.py extraire BANK.HXC [DIR] [--filtre PATTERN] [--max N]
                                            decodes the referenced sounds to 16-bit WAV (default folder:
                                            $R3_SON_SORTIE, else ./son_wav)
  hxread.py programme BANK.HXC [ID]         programs (music themes): header, chains, raw disassembly
  hxread.py mesure [--decoder N|--tout]     share of objects understood and sounds decoded over all banks
  hxread.py bnh FILE.BNH                    text manifest of a bank

Data: $R3_SON (World/Sound folder); by default the Mac installation of r3env.
The ADPCM decoder exists in Python (readable reference) and in C (tools/sound/ubiadpcm.c, compiled on the fly
in $TMPDIR if a compiler is there); the two are compared by "mesure".
"""
import os, re, struct, sys, glob, collections, ctypes, subprocess, tempfile, hashlib, math

HERE = os.path.dirname(os.path.abspath(__file__))
R3ENV = os.environ.get("R3ENV") or "/Volumes/r3env"   # environnement de test (docs/decompilation.md) | EN: test environment
DEFAULT_SND = R3ENV + '/guest-root/Applications/Rayman 3/Data/GAMEDATABIN/World/Sound'
SND_DIR = os.environ.get('R3_SON', DEFAULT_SND)
THEMEPROG = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(SND_DIR))), 'drivers', 'themeprog.hxc')

# ------------------------------------------------------------------------------------------------------------
# Fichiers : noms sans casse (Mac « Data.hst », banques « DATA.HST », PC en minuscules…)
# ------------------------------------------------------------------------------------------------------------
# EN: ------------------------------------------------------------------------------------------------------------
# Files: names without case (Mac "Data.hst", banks "DATA.HST", PC in lowercase…)
# ------------------------------------------------------------------------------------------------------------
_dircache = {}
def find_nocase(directory, name):
    """Résout un nom relatif à la Windows (« ..\\DATA.HST ») sans tenir compte de la casse.
    EN: Resolves a Windows-style relative name ("..\\DATA.HST") ignoring case."""
    parts = [p for p in re.split(r'[\\/]', name) if p not in ('', '.')]
    cur = directory
    for p in parts:
        if p == '..':
            cur = os.path.dirname(cur); continue
        if cur not in _dircache:
            _dircache[cur] = {n.lower(): n for n in os.listdir(cur)} if os.path.isdir(cur) else {}
        real = _dircache[cur].get(p.lower())
        if real is None:
            return None
        cur = os.path.join(cur, real)
    return cur

def all_banks():
    out = sorted(glob.glob(os.path.join(SND_DIR, '*.[hH][xX][cC]')))
    tdir = find_nocase(SND_DIR, 'TRANS')
    if tdir:
        out += sorted(glob.glob(os.path.join(tdir, '*.[hH][xX][cC]')))
    if os.path.exists(THEMEPROG):
        out.append(THEMEPROG)
    return out

# ------------------------------------------------------------------------------------------------------------
# Conteneur .hxc
# ------------------------------------------------------------------------------------------------------------
# EN: ------------------------------------------------------------------------------------------------------------
# .hxc container
# ------------------------------------------------------------------------------------------------------------
class R:
    """Curseur petit-boutiste. | EN: Little-endian cursor."""
    def __init__(s, b, p=0): s.b, s.p = b, p
    def u8(s): v = s.b[s.p]; s.p += 1; return v
    def u16(s): v, = struct.unpack_from('<H', s.b, s.p); s.p += 2; return v
    def u32(s): v, = struct.unpack_from('<I', s.b, s.p); s.p += 4; return v
    def i32(s): v, = struct.unpack_from('<i', s.b, s.p); s.p += 4; return v
    def f32(s): v, = struct.unpack_from('<f', s.b, s.p); s.p += 4; return v
    def uuid(s): v = struct.unpack_from('<II', s.b, s.p); s.p += 8; return v
    def str(s):
        n = s.u32(); v = s.b[s.p:s.p + n].decode('latin1'); s.p += n; return v
    def fourcc(s): v = s.b[s.p:s.p + 4][::-1].decode('latin1').strip(); s.p += 4; return v
    def left(s): return len(s.b) - s.p

def fmt_id(u):
    return '%x:%08x' % u

class Entry:
    __slots__ = ('cls', 'id', 'off', 'size', 'reserved', 'links', 'langs', 'obj', 'bank')

def read_index(data):
    """Index en fin de fichier : u32 (début) → « INDX », version 2, nombre d'entrées, entrées.
    EN: Index at end of file: u32 (start) → "INDX", version 2, number of entries, entries."""
    io, = struct.unpack_from('<I', data, 0)
    if data[io:io + 4] != b'INDX':
        raise ValueError('pas de signature INDX à %#x' % io)
    r = R(data, io + 4)
    ver, n = r.u32(), r.u32()
    if ver != 2:
        raise ValueError('version d\'index %d' % ver)
    out = []
    for _ in range(n):
        e = Entry()
        e.cls = r.str(); e.id = r.uuid(); e.off = r.u32(); e.size = r.u32(); e.reserved = r.u32()
        e.links = [r.uuid() for _ in range(r.u32())]
        e.langs = {}
        for _ in range(r.u32()):
            tag = r.fourcc(); e.langs[tag] = [r.uuid() for _ in range(r.u32())]
        out.append(e)
    if r.p != len(data):
        raise ValueError('%d octets après l\'index' % (len(data) - r.p))
    return io, out

# --- objets ---------------------------------------------------------------------------------------------------
# EN: --- objects --------------------------------------------------------------------------------------------------
LANG_NAMES = {'de': 'allemand', 'en': 'anglais', 'es': 'espagnol', 'fr': 'français', 'it': 'italien'}

def parse_event(r):
    o = {'version': r.u32()}
    o['name'] = r.str() if o['version'] > 1 else ''
    o['type'] = r.u32()                 # +0x28 lType : 0,2,3,4,6 jouer ; 1 arrêter ; 5 tout arrêter | EN: +0x28 lType: 0,2,3,4,6 play; 1 stop; 5 stop everything
    o['res'] = r.uuid()                 # +0x2c ressource (CIdObjPtr<CResData>) | EN: +0x2c resource (CIdObjPtr<CResData>)
    o['random'] = r.f32()               # +0x18 amplitude d'une variation aléatoire (rand) à la lecture | EN: +0x18 amplitude of a random variation (rand) at playback
    o['f1c'] = r.f32()                  # +0x1c « xSemaphore » de snd.h | EN: +0x1c "xSemaphore" of snd.h
    o['f20'] = r.f32()                  # +0x20
    o['f24'] = r.f32()                  # +0x24
    return o

def parse_wavres(r):
    o = {'version': r.u32()}
    o['name'] = r.str() if o['version'] > 1 else ''
    o['vol_db'] = r.f32()               # +0x18
    o['f38'] = r.f32()                  # +0x38
    o['f1c'] = r.f32()                  # +0x1c
    o['flags'] = r.u8()                 # +0x3c : 1 boucle, 2 multilingue, 4, 8 volume, 0x10, 0x20 hauteur | EN: +0x3c: 1 loop, 2 multilingual, 4, 8 volume, 0x10, 0x20 pitch
    o['wave'] = r.uuid()                # +0x20 CIdObjPtr<CWaveFileIdObj> (son par défaut) | EN: +0x20 CIdObjPtr<CWaveFileIdObj> (default sound)
    o['langs'] = {}
    if o['flags'] & 2:
        for _ in range(r.u32()):
            tag = r.fourcc(); o['langs'][tag] = r.uuid()
    return o

def parse_random(r):
    o = {'version': r.u32(), 'u04': r.u32(), 'p_none': r.f32()}
    n = r.u32()
    o['items'] = [(r.f32(), r.uuid()) for _ in range(n)]
    return o

def parse_switch(r):
    o = {'version': r.u32(), 'u04': r.u32(), 'switch': r.u32(), 'default': r.u32()}
    n = r.u32()
    o['items'] = [(r.u32(), r.uuid()) for _ in range(n)]
    return o

def parse_wavefile(r):
    o = {'version': r.u32(), 'vol_db': r.f32(), 'flags': r.u8(), 'file': None}
    if o['flags'] & 1:
        o['file'] = r.str()
    riff = r.b[r.p:]
    r.p = len(r.b)
    o.update(parse_riff(riff))
    return o

def parse_riff(b):
    o = {'chunks': {}, 'order': []}
    if b[:4] != b'RIFF' or b[8:12] != b'WAVE':
        raise ValueError('RIFF attendu')
    n, = struct.unpack_from('<I', b, 4)
    p = 12
    while p + 8 <= min(len(b), 8 + n):
        cid = b[p:p + 4].decode('latin1'); cl, = struct.unpack_from('<I', b, p + 4)
        o['chunks'][cid] = b[p + 8:p + 8 + cl]; o['order'].append(cid)
        p += 8 + cl + (cl & 1)
    f = o['chunks']['fmt ']
    o['codec'], o['channels'], o['rate'], o['byterate'], o['align'], o['bits'] = struct.unpack_from('<HHIIHH', f)
    if 'datx' in o['chunks']:
        o['ext_size'], o['ext_off'] = struct.unpack_from('<II', o['chunks']['datx'])
    if 'ump3' in o['chunks']:
        o['ump3'] = struct.unpack_from('<II', o['chunks']['ump3'])
    o['markers'] = parse_markers(o['chunks'])
    return o

def parse_markers(ch):
    """Repères (« cue ») et régions nommées (LIST/adtl : labl, ltxt) d'un RIFF.
    EN: Markers ("cue") and named regions (LIST/adtl: labl, ltxt) of a RIFF."""
    out = []
    if 'cue ' in ch:
        c = ch['cue ']; n, = struct.unpack_from('<I', c, 0)
        cues = {}
        for i in range(n):
            cid, pos, fcc, chs, blk, off = struct.unpack_from('<II4sIII', c, 4 + 24 * i)
            cues[cid] = {'id': cid, 'pos': pos, 'sample': off}
        labels, lens = {}, {}
        if 'LIST' in ch and ch['LIST'][:4] == b'adtl':
            L = ch['LIST']; p = 4
            while p + 8 <= len(L):
                sid = L[p:p + 4]; sl, = struct.unpack_from('<I', L, p + 4); body = L[p + 8:p + 8 + sl]
                if sid == b'labl':
                    labels[struct.unpack_from('<I', body)[0]] = body[4:].split(b'\0')[0].decode('latin1')
                elif sid == b'ltxt':
                    lens[struct.unpack_from('<I', body)[0]] = struct.unpack_from('<I', body, 4)[0]
                p += 8 + sl + (sl & 1)
        for cid, c in sorted(cues.items()):
            c['label'] = labels.get(cid, ''); c['length'] = lens.get(cid, 0); out.append(c)
    return out

def parse_program(r):
    b = r.b[r.p:]; r.p = len(r.b)
    o = {'version': struct.unpack_from('<I', b)[0], 'raw': b}
    o['strings'] = [s.decode('latin1') for s in re.findall(rb'([A-Za-z_][A-Za-z0-9_]{2,})\x00', b)]
    return o

def parse_actor(r):
    o = {'version': r.u32()}
    o['name'] = r.str()
    o['programs'] = [r.uuid() for _ in range(r.u32())]
    o['rest'] = r.b[r.p:]; r.p = len(r.b)
    return o

PARSERS = {
    'CEventResData': parse_event, 'CPCWavResData': parse_wavres, 'CRandomResData': parse_random,
    'CSwitchResData': parse_switch, 'CPCWaveFileIdObj': parse_wavefile, 'CProgramResData': parse_program,
    'CActorResData': parse_actor,
}
FULLY_UNDERSTOOD = {'CEventResData', 'CPCWavResData', 'CRandomResData', 'CSwitchResData', 'CPCWaveFileIdObj'}

class Bank:
    def __init__(s, path):
        s.path = path; s.name = os.path.basename(path)
        s.data = open(path, 'rb').read()
        s.index_off, s.entries = read_index(s.data)
        s.by_id = {}
        for e in s.entries:
            e.bank = s
            r = R(s.data[e.off:e.off + e.size])
            cls = r.str(); uid = r.uuid()
            if cls != e.cls or uid != e.id:
                raise ValueError('%s : en-tête d\'objet %s %s ≠ index %s %s' % (s.name, cls, uid, e.cls, e.id))
            p = PARSERS.get(cls)
            e.obj = p(r) if p else {'raw': r.b[r.p:]}
            if r.left():
                raise ValueError('%s %s %s : %d octets non lus' % (s.name, cls, fmt_id(e.id), r.left()))
            s.by_id[e.id] = e
        # contrôle : les objets se suivent de l'octet 4 jusqu'à l'index
        # EN: check: the objects follow one another from byte 4 up to the index
        pos = 4
        for e in sorted(s.entries, key=lambda e: e.off):
            if e.off != pos:
                raise ValueError('%s : trou ou recouvrement à %#x' % (s.name, pos))
            pos += e.size
        if pos != s.index_off:
            raise ValueError('%s : fin des objets %#x ≠ index %#x' % (s.name, pos, s.index_off))

    def get(s, uid):
        return s.by_id.get(uid)

# ------------------------------------------------------------------------------------------------------------
# Données des sons : Data.hos (PCM) et Data.hst (Ubi ADPCM 4 bits), RIFF concaténés
# ------------------------------------------------------------------------------------------------------------
# EN: ------------------------------------------------------------------------------------------------------------
# Sound data: Data.hos (PCM) and Data.hst (4-bit Ubi ADPCM), concatenated RIFFs
# ------------------------------------------------------------------------------------------------------------
_ext = {}
def ext_file(bank_dir, name):
    path = find_nocase(bank_dir, name) or find_nocase(SND_DIR, name.split('\\')[-1])
    if path is None:
        raise FileNotFoundError(name)
    if path not in _ext:
        f = open(path, 'rb'); _ext[path] = f
    return _ext[path]

def wave_bytes(e):
    """Octets du bloc « data » d'un CPCWaveFileIdObj (externe : décalage et taille du bloc datx).
    EN: Bytes of the "data" block of a CPCWaveFileIdObj (external: offset and size of the datx block)."""
    o = e.obj
    if o['file']:
        f = ext_file(os.path.dirname(e.bank.path), o['file'])
        f.seek(o['ext_off']); b = f.read(o['ext_size'])
        if len(b) != o['ext_size']:
            raise ValueError('lecture tronquée')
        return b
    return o['chunks']['data']

# --- Ubi ADPCM (TAdpcm d'usnd) : G.721 modifié, 4 bits ----------------------------------------------------------
# Tables relevées dans les données du fragment Mac (données+0x1b278…0x1b538). Les index |code-7| du 4 bits vont
# de 0 à 8 ; la table de pas (8 entrées) déborde sur la suivante, d'où les 9ᵉ valeurs.
# EN: --- Ubi ADPCM (usnd's TAdpcm): modified G.721, 4 bits ----------------------------------------------------------
# Tables read in the data of the Mac fragment (données+0x1b278…0x1b538). The |code-7| indices of the 4-bit
# codec go from 0 to 8; the step table (8 entries) overflows onto the next one, hence the 9th values.
T_STEP4 = [-100000000, 8, 269, 425, 545, 645, 745, 850, -1536]
T_ADAPT4 = [-1536, 2314, 5243, 8192, 14336, 25354, 45445, 143626, -100000000]
T_MANT = [1024, 1031, 1053, 1076, 1099, 1123, 1148, 1172, 1198, 1224, 1251, 1278, 1306, 1334, 1363, 1393, 1423,
          1454, 1485, 1518, 1551, 1584, 1619, 1654, 1690, 1726, 1764, 1802, 1841, 1881, 1922, 1964, 2007]

def _s16(x):
    x &= 0xffff
    return x - 0x10000 if x & 0x8000 else x

class AdpcmState:
    """État d'un canal : copie de l'en-tête de canal de 0x34 octets (my_g721_dec_mac_nonASM, 0x210370).
    EN: State of a channel: copy of the 0x34-byte channel header (my_g721_dec_mac_nonASM, 0x210370)."""
    __slots__ = ('step', 'sez1', 'sez2', 'a1', 'a2', 'b', 'sr1', 'sr2', 'dq')
    def load(s, h):
        s.step, s.sez1, s.sez2 = struct.unpack_from('<iii', h, 4)
        s.a1, s.a2 = struct.unpack_from('<hh', h, 16)
        s.b = list(struct.unpack_from('<4h', h, 24))
        s.sr1, s.sr2 = struct.unpack_from('<hh', h, 32)
        s.dq = list(struct.unpack_from('<5h', h, 40))
    def tup(s):
        return (s.step, s.sez1, s.sez2, s.a1, s.a2, tuple(s.b), s.sr1, s.sr2, tuple(s.dq[:4]))

def g721_decode(c, s):
    d = c - 7
    se = (s.a1 * s.sr1 + s.a2 * s.sr2) >> 10
    sez = (s.b[0] * s.dq[0] + s.b[1] * s.dq[1] + s.b[2] * s.dq[2] + s.b[3] * s.dq[3]) >> 10
    y = s.step + T_STEP4[abs(d)]
    e = y >> 8
    if e > 0:
        m = (y - (e << 8)) >> 3
        dq = ((T_MANT[m] << e) >> 10) if d >= 0 else (((2 << (e - 1)) * -T_MANT[m]) >> 10)
    else:
        dq = 0
    sr = sez + dq + se
    st = (s.step * 246 + T_ADAPT4[abs(d)]) >> 8
    s.step = 271 if st < 271 else (2560 if st > 2560 else st)
    p = _s16(dq) + sez
    s.dq = [_s16(dq)] + s.dq[:4]
    s.sr2 = s.sr1; s.sr1 = _s16(sr)
    if p != 0:
        pk0 = -1 if p < 0 else 1
        pk1 = -1 if s.dq[1] + s.sez1 < 0 else 1
        s.a1 = _s16((255 * s.a1 + 3072 * pk1 * pk0) >> 8)
        fa1 = max(-2048, min(2048, 4 * s.a1))
        r25 = -1 if s.dq[0] + sez < 0 else 1
        pk2 = -1 if s.dq[2] + s.sez2 < 0 else 1
        s.a2 = _s16((254 * s.a2 + 2 * ((pk0 << 10) * pk2 - pk1 * (fa1 * r25))) >> 8)
    else:
        s.a1 = _s16((255 * s.a1) >> 8); s.a2 = _s16((254 * s.a2) >> 8)
    if s.a2 > 768: s.a2 = 768
    elif s.a2 < -768: s.a2 = -768
    if s.a1 > 960 - s.a2: s.a1 = _s16(960 - s.a2)   # la borne basse de l'original est sans effet (a2 < a2-960) | EN: the lower bound of the original has no effect (a2 < a2-960)
    sg = (-1 if s.dq[0] < 0 else 1) << 11
    s.sez2 = s.sez1; s.sez1 = sez
    for k in range(4):
        v = 255 * s.b[k] + sg * (-1 if s.dq[k + 1] < 0 else 1)
        v = 32767 if v > 32767 else (-32768 if v < -32768 else v)
        s.b[k] = _s16(v >> 8)
    return sr

def unpack_codes(buf, bits, n):
    """Codes rangés dans des mots de 32 bits petit-boutistes, lus depuis le bit de poids fort ; un mot final
    incomplet de r octets est pris dans les r octets de poids fort du mot de 4 octets qui commence là, puis les
    octets suivants sont lus tels quels (unpack_input_mac, 0x210220, vérifié par émulation ; d'où l'octet de
    réserve en fin de sous-trame). buf : octets de la sous-trame (réserve comprise) ; au-delà, zéros.

    EN: Codes stored in little-endian 32-bit words, read from the most significant bit; an incomplete final word of r
    bytes is taken from the r most significant bytes of the 4-byte word starting there, then the following bytes
    are read as is (unpack_input_mac, 0x210220, verified by emulation; hence the spare byte at the end of a
    subframe). buf: bytes of the subframe (spare included); beyond, zeros."""
    nb = (n * bits) >> 3
    b = bytes(buf) + bytes(4)
    full = nb & ~3
    stream = bytearray()
    for i in range(0, full, 4):
        stream += b[i:i + 4][::-1]
    if nb - full:
        stream += b[full:full + 4][::-1][:nb - full]
    stream += b[nb:nb + 4]   # au-delà : octets bruts (le dernier code d'un nombre impair de codes vient de là) | EN: beyond: raw bytes (the last code of an odd number of codes comes from there)
    out = []; v = 0; have = 0; p = 0; mask = (1 << bits) - 1
    for _ in range(n):
        if have < bits:
            v = ((v << 8) | stream[p]) & 0xffffffff; p += 1; have += 8
        have -= bits
        out.append((v >> have) & mask)
    return out

ADPCM_HDR = ('signature', 'samples', 'subframes', 'last_codes', 'codes_per_subframe', 'subframes_per_frame',
             'u18', 'mid_side', 'u20', 'bits', 'mode', 'channels')

def adpcm_header(data):
    return dict(zip(ADPCM_HDR, struct.unpack_from('<12I', data, 0)))

def adpcm_layout_size(h):
    nsub, spf, ch, bits = h['subframes'], h['subframes_per_frame'], h['channels'], h['bits']
    nfr = (nsub + spf - 1) // spf
    return 48 + nfr * 52 * ch + (nsub - 1) * ((h['codes_per_subframe'] * bits >> 3) + 1) + \
        ((h['last_codes'] * bits >> 3) + 1)

def adpcm_decode_py(data, check=None):
    """Décode un bloc « data » Ubi ADPCM ; rend (échantillons entrelacés int16, canaux). check : liste où ranger
    les écarts entre l'état du décodeur et les en-têtes de trame suivants (le codeur y a écrit son état).

    EN: Decodes a Ubi ADPCM "data" block; returns (interleaved int16 samples, channels). check: list where to put
    the differences between the decoder state and the following frame headers (the encoder wrote its state there)."""
    h = adpcm_header(data)
    if h['signature'] != 8 or h['bits'] != 4 or h['mode'] != 1 or h['channels'] not in (1, 2):
        raise ValueError('ADPCM non géré : %r' % h)
    ch, spf = h['channels'], h['subframes_per_frame']
    st = [AdpcmState() for _ in range(ch)]
    p = 48; out = []; first = None
    for i in range(h['subframes']):
        if i % spf == 0:
            for c in range(ch):
                hdr = data[p + 52 * c:p + 52 * c + 52]
                if i == 0:
                    st[c].load(hdr)
                elif check is not None:
                    t = AdpcmState(); t.load(hdr)
                    if t.tup() != st[c].tup():
                        check.append((i, c))
            if i == 0:   # GetDataSample : 1er échantillon de chaque canal remplacé par le mot +8 du 1er en-tête | EN: GetDataSample: 1st sample of each channel replaced by the word +8 of the 1st header
                first = [_s16(struct.unpack_from('<i', data, p + 52 * c + 8)[0]) for c in range(ch)]
            p += 52 * ch
        n = h['codes_per_subframe'] if i < h['subframes'] - 1 else h['last_codes']
        nb = (n * 4 >> 3) + 1
        codes = unpack_codes(data[p:p + nb], 4, n); p += nb
        if ch == 1:
            out += [_s16(g721_decode(c, st[0])) for c in codes]
        else:
            M = [_s16(g721_decode(c, st[0])) for c in codes[0::2]]
            S = [_s16(g721_decode(c, st[1])) for c in codes[1::2]]
            if h['mid_side']:
                for a, b in zip(M, S):
                    out.append(max(-32768, min(32767, a + b))); out.append(max(-32768, min(32767, a - b)))
            else:
                for a, b in zip(M, S):
                    out.append(a); out.append(b)
    for c in range(ch):
        if c < len(out):
            out[c] = first[c]
    return out, ch

# --- version C (rapide) -------------------------------------------------------------------------------------
# EN: --- C version (fast) ---------------------------------------------------------------------------------------
_clib = None
def clib():
    global _clib
    if _clib is not None:
        return _clib or None
    src = os.path.join(HERE, 'ubiadpcm.c')
    try:
        tag = hashlib.sha1(open(src, 'rb').read()).hexdigest()[:12]
        so = os.path.join(tempfile.gettempdir(), 'ubiadpcm_%s.so' % tag)
        if not os.path.exists(so):
            subprocess.check_call(['cc', '-O2', '-shared', '-fPIC', '-o', so, src], stderr=subprocess.DEVNULL)
        lib = ctypes.CDLL(so)
        lib.UBIADPCM_lDecode.restype = ctypes.c_long
        lib.UBIADPCM_vStats.restype = None
        lib.UBIADPCM_lDecode.argtypes = [ctypes.c_char_p, ctypes.c_long, ctypes.POINTER(ctypes.c_short),
                                         ctypes.c_long, ctypes.POINTER(ctypes.c_long)]
        _clib = lib
    except Exception:
        _clib = False
    return _clib or None

def adpcm_decode_c(data, check=None):
    """Version C : rend (tampon ctypes int16, nombre de valeurs, canaux) ou None sans compilateur.
    EN: C version: returns (ctypes int16 buffer, number of values, channels) or None without a compiler."""
    lib = clib()
    if lib is None:
        return None
    h = adpcm_header(data)
    n = h['samples'] + 16
    buf = (ctypes.c_short * n)()
    mism = ctypes.c_long(0)
    got = lib.UBIADPCM_lDecode(data, len(data), buf, n, ctypes.byref(mism))
    if got < 0:
        raise ValueError('ADPCM : erreur %d (%r)' % (got, h))
    if check is not None and mism.value:
        check.extend([(-1, -1)] * mism.value)
    return buf, got, h['channels']

def adpcm_decode(data, check=None, force_py=False):
    r = None if force_py else adpcm_decode_c(data, check)
    if r is None:
        return adpcm_decode_py(data, check)
    buf, got, ch = r
    return list(buf[:got]), ch

def decode_wave(e):
    """Rend (échantillons int16 entrelacés, canaux, fréquence) d'un CPCWaveFileIdObj.
    EN: Returns (interleaved int16 samples, channels, frequency) of a CPCWaveFileIdObj."""
    o = e.obj; b = wave_bytes(e)
    if o['codec'] == 1:
        n = len(b) // 2
        return list(struct.unpack('<%dh' % n, b[:2 * n])), o['channels'], o['rate']
    if o['codec'] == 2:
        s, ch = adpcm_decode(b)
        return s, ch, o['rate']
    raise ValueError('codec %d' % o['codec'])

def write_wav(path, samples, ch, rate):
    import array
    a = array.array('h', samples)
    if sys.byteorder != 'little':
        a.byteswap()
    data = a.tobytes()
    with open(path, 'wb') as f:
        f.write(b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVEfmt ' +
                struct.pack('<IHHIIHH', 16, 1, ch, rate, rate * 2 * ch, 2 * ch, 16) +
                b'data' + struct.pack('<I', len(data)) + data)

# ------------------------------------------------------------------------------------------------------------
# Résolution d'un événement : événement → ressource (son, aléatoire, commutateur, programme) → fichiers
# ------------------------------------------------------------------------------------------------------------
# EN: ------------------------------------------------------------------------------------------------------------
# Resolution of an event: event → resource (sound, random, switch, program) → files
# ------------------------------------------------------------------------------------------------------------
EVT_TYPES = {0: 'jouer', 1: 'arrêter', 2: 'jouer(2)', 3: 'jouer(3)', 4: 'jouer(4)', 5: 'tout arrêter', 6: 'jouer(6)'}

def describe(bank, uid, depth=0, lang='fr'):
    e = bank.get(uid)
    pad = '    ' * depth
    if e is None:
        return [pad + '%s (absent de la banque)' % fmt_id(uid)]
    o = e.obj; out = []
    if e.cls == 'CPCWavResData':
        w = o['langs'].get(lang, o['wave']) if o['langs'] else o['wave']
        we = bank.get(w)
        out.append(pad + 'son %s « %s » vol %.2f dB, f38 %.2f, f1c %.2f, drapeaux %#x%s' % (
            fmt_id(uid), o['name'], o['vol_db'], o['f38'], o['f1c'], o['flags'],
            ' [multilingue %s]' % ','.join(sorted(o['langs'])) if o['langs'] else ''))
        if we:
            wo = we.obj
            out.append(pad + '    données %s : %s %d Hz %d can., %s @%#x+%#x%s' % (
                fmt_id(w), {1: 'PCM', 2: 'Ubi ADPCM'}.get(wo['codec'], wo['codec']), wo['rate'], wo['channels'],
                wo['file'], wo.get('ext_off', 0), wo.get('ext_size', 0),
                ' repères %d' % len(wo['markers']) if wo['markers'] else ''))
    elif e.cls == 'CRandomResData':
        out.append(pad + 'aléatoire %s : rien %.0f %%' % (fmt_id(uid), 100 * o['p_none']))
        for wgt, u in o['items']:
            out.append(pad + '  %.0f %% :' % (100 * wgt)); out += describe(bank, u, depth + 1, lang)
    elif e.cls == 'CSwitchResData':
        out.append(pad + 'commutateur %s : n° %d, défaut %d' % (fmt_id(uid), o['switch'], o['default']))
        for v, u in o['items']:
            out.append(pad + '  = %d :' % v); out += describe(bank, u, depth + 1, lang)
    elif e.cls == 'CProgramResData':
        out.append(pad + 'programme %s (%d octets) %s' % (fmt_id(uid), len(o['raw']),
                                                          'thème' if 'OnIsTheme' in o['strings'] else ''))
        for u in e.links:
            out += describe(bank, u, depth + 1, lang)
    else:
        out.append(pad + '%s %s' % (e.cls, fmt_id(uid)))
    return out

# ------------------------------------------------------------------------------------------------------------
# Commandes
# ------------------------------------------------------------------------------------------------------------
# EN: ------------------------------------------------------------------------------------------------------------
# Commands
# ------------------------------------------------------------------------------------------------------------
def bank_arg(a):
    if os.path.exists(a):
        return a
    p = find_nocase(SND_DIR, a if a.lower().endswith('.hxc') else a + '.hxc')
    if p is None:
        sys.exit('banque introuvable : %s' % a)
    return p

def cmd_liste(argv):
    b = Bank(bank_arg(argv[0])); tout = '--tout' in argv
    c = collections.Counter(e.cls for e in b.entries)
    print('%s : %d octets, index à %#x, %d objets : %s' % (b.name, len(b.data), b.index_off, len(b.entries),
                                                          ', '.join('%s %d' % kv for kv in c.most_common())))
    for e in b.entries:
        if not tout and e.cls == 'CPCWaveFileIdObj':
            continue
        o = e.obj; extra = ''
        if e.cls == 'CPCWaveFileIdObj':
            extra = '%s codec %d %d Hz %d can. %s @%#x+%#x' % (o['file'], o['codec'], o['rate'], o['channels'],
                                                                 o['order'], o.get('ext_off', 0), o.get('ext_size', 0))
        elif 'name' in o:
            extra = '« %s »' % o['name']
        print('  %-17s %-18s @%#7x %5d  liens %d%s  %s' % (e.cls, fmt_id(e.id), e.off, e.size, len(e.links),
                                                         ' langues %d' % len(e.langs) if e.langs else '', extra))

def cmd_evenements(argv):
    b = Bank(bank_arg(argv[0]))
    for e in b.entries:
        if e.cls != 'CEventResData':
            continue
        o = e.obj
        print('%s « %s » %s  aléa %.3g  f1c %.3g  f20 %.3g  f24 %.3g' % (
            fmt_id(e.id), o['name'], EVT_TYPES.get(o['type'], o['type']), o['random'], o['f1c'], o['f20'], o['f24']))
        for l in describe(b, o['res'], 1):
            print(l)

def cmd_extraire(argv):
    b = Bank(bank_arg(argv[0]))
    rest = [a for a in argv[1:] if not a.startswith('--')]
    outdir = rest[0] if rest else os.environ.get('R3_SON_SORTIE', 'son_wav')
    filt = argv[argv.index('--filtre') + 1] if '--filtre' in argv else None
    mx = int(argv[argv.index('--max') + 1]) if '--max' in argv else None
    os.makedirs(outdir, exist_ok=True)
    n = 0
    for e in b.entries:
        if e.cls != 'CPCWavResData':
            continue
        o = e.obj
        if filt and not re.search(filt, o['name'], re.I):
            continue
        waves = [('', o['wave'])] if not o['langs'] else sorted(('_' + k, v) for k, v in o['langs'].items())
        for suf, w in waves:
            we = b.get(w)
            if we is None:
                print('absent :', o['name'], fmt_id(w)); continue
            s, ch, rate = decode_wave(we)
            path = os.path.join(outdir, '%s%s.wav' % (re.sub(r'[^A-Za-z0-9_.-]', '_', o['name']) or fmt_id(e.id), suf))
            write_wav(path, s, ch, rate)
            print('%s  %d éch. × %d can. à %d Hz (%.2f s)%s' % (path, len(s) // ch, ch, rate, len(s) / ch / rate,
                  ' repères : ' + ', '.join('%s@%d' % (m['label'], m['sample']) for m in we.obj['markers'])
                  if we.obj['markers'] else ''))
            n += 1
            if mx and n >= mx:
                return

def cmd_programme(argv):
    b = Bank(bank_arg(argv[0]) if not argv[0].endswith('themeprog.hxc') else argv[0])
    want = argv[1] if len(argv) > 1 else None
    for e in b.entries:
        if e.cls != 'CProgramResData' or (want and fmt_id(e.id) != want):
            continue
        raw = e.obj['raw']
        hdr = struct.unpack_from('<26i', raw, 0)
        print('%s : %d octets, version %d' % (fmt_id(e.id), len(raw), hdr[0]))
        print('  en-tête :', hdr[1:])
        print('  chaînes :', e.obj['strings'])
        print('  liens   :', [fmt_id(u) for u in e.links])
        if want:
            for i in range(26 * 4, len(raw), 16):
                print('  %5d  %s' % (i - 26 * 4, raw[i:i + 16].hex(' ')))

def cmd_bnh(argv):
    rx = re.compile(r'cuuid\( 0x([0-9a-f]{8}), 0x([0-9a-f]{8}) \) \* fixe (yes| no) \* level (yes| no) \* '
                    r'transition (yes| no) \* file (.*)')
    for l in open(argv[0], 'rb').read().decode('latin1').splitlines():
        m = rx.match(l)
        print(m.groups() if m else ('?', l))

def stats(s, ch):
    lib = clib()
    if lib is not None:
        arr = s if isinstance(s, ctypes.Array) else (ctypes.c_short * len(s))(*s)
        out = (ctypes.c_double * 4)()
        lib.UBIADPCM_vStats(arr, len(s), ch, out)
        return int(out[0]), int(out[1]), out[2], out[3]
    sat, peak, rms = stats_samples(s, ch)
    e = sum(x * x for x in s) or 1
    ed = sum((s[i] - s[i - ch]) ** 2 for i in range(ch, len(s)))
    return sat, peak, rms, ed / e

def stats_samples(s, ch):
    n = len(s)
    if not n:
        return 0, 0, 0.0
    sat = sum(1 for x in s if x >= 32767 or x <= -32768)
    peak = max(max(s), -min(s))
    rms = math.sqrt(sum(x * x for x in s[::7]) / max(1, len(s[::7])))
    return sat, peak, rms

def cmd_mesure(argv):
    full = '--tout' in argv
    ndec = int(argv[argv.index('--decoder') + 1]) if '--decoder' in argv else 300
    banks = all_banks()
    cls_tot = collections.Counter(); cls_ok = collections.Counter(); errors = []
    waves = {}   # (fichier, décalage) → (entrée, ensemble de banques) | EN: (file, offset) → (entry, set of banks)
    unresolved = 0; links = 0
    evt_types = collections.Counter(); evt_target = collections.Counter()
    loaded = []
    for path in banks:
        try:
            b = Bank(path)
        except Exception as ex:
            errors.append((path, str(ex))); continue
        loaded.append(b)
        for e in b.entries:
            cls_tot[e.cls] += 1
            if e.cls in FULLY_UNDERSTOOD:
                cls_ok[e.cls] += 1
            for u in e.links + [u for v in e.langs.values() for u in v]:
                links += 1
                if b.get(u) is None:
                    unresolved += 1
            if e.cls == 'CEventResData':
                evt_types[e.obj['type']] += 1
                t = b.get(e.obj['res']); evt_target[t.cls if t else 'absent'] += 1
            if e.cls == 'CPCWaveFileIdObj':
                k = (e.obj['file'] or b.name).split('\\')[-1].upper(), e.obj.get('ext_off', e.off)
                waves.setdefault(k, (e, set()))[1].add(b.name)
    tot = sum(cls_tot.values()); ok = sum(cls_ok.values())
    print('Banques lues : %d/%d%s' % (len(loaded), len(banks), (' ; erreurs : %r' % errors) if errors else ''))
    print('Objets : %d ; analysés champ par champ : %d (%.1f %%) ; les autres (programmes, acteur) : découpés et '
          'liens suivis' % (tot, ok, 100.0 * ok / tot))
    for c, n in cls_tot.most_common():
        print('  %-18s %6d  %s' % (c, n, 'compris' if c in FULLY_UNDERSTOOD else 'structure partielle'))
    print('Liens (index et langues) : %d, non résolus dans la banque : %d' % (links, unresolved))
    print('Événements par type :', dict(evt_types), ' cible :', dict(evt_target))
    # données
    # EN: data
    codecs = collections.Counter((e.obj['codec'], e.obj['channels'], e.obj['rate']) for e, _ in waves.values())
    print('Sons distincts (données) : %d ; (codec, canaux, Hz) : %s' % (len(waves), dict(codecs)))
    items = sorted(waves.values(), key=lambda v: (v[0].obj['codec'], v[0].obj.get('ext_off', 0)))
    adpcm = [v for v in items if v[0].obj['codec'] == 2]
    pcm = [v for v in items if v[0].obj['codec'] == 1]
    sel = adpcm if full else adpcm[::max(1, len(adpcm) // ndec)]
    nok = 0; nhdr_bad = 0; nlen_bad = 0; nsat = 0; nsamp = 0; peaks = []; ratios = []; mism_snd = 0
    mism_tot = 0; cmp_py = 0; cmp_py_ok = 0; dur = 0.0
    for i, (e, _) in enumerate(sel):
        b = wave_bytes(e); h = adpcm_header(b)
        if adpcm_layout_size(h) > len(b):
            nhdr_bad += 1; continue
        chk = []
        r = adpcm_decode_c(b, chk)
        if r is None:
            s, ch = adpcm_decode_py(b, chk)
        else:
            buf, got, ch = r; s = buf if got == len(buf) else (ctypes.c_short * got).from_buffer(buf)
        mism_tot += len(chk); mism_snd += bool(chk)
        # « samples » compte les valeurs int16 (tous canaux) ; ump3 = (0, échantillons par canal)
        # EN: "samples" counts the int16 values (all channels); ump3 = (0, samples per channel)
        if len(s) != h['samples'] or ('ump3' in e.obj and e.obj['ump3'][1] * ch != h['samples']):
            nlen_bad += 1
        sat, peak, rms, ratio = stats(s, ch)
        nsat += sat; nsamp += len(s); peaks.append(peak); ratios.append(ratio); dur += len(s) / ch / e.obj['rate']
        if not chk:
            nok += 1
        if i % (50 if full else 25) == 0 and len(s) < 200000 and r is not None:
            s2, _ = adpcm_decode_py(b); cmp_py += 1; cmp_py_ok += (s2 == list(s))
    print('ADPCM : %d sons, %d décodés (%s), %.0f min ; longueur = en-tête et ump3 : %d/%d ; taille insuffisante : %d' % (
        len(adpcm), len(sel), 'tous' if full else 'échantillon', dur / 60, len(sel) - nlen_bad - nhdr_bad, len(sel),
        nhdr_bad))
    print('  en-têtes de trame égaux bit à bit à l\'état du décodeur : %d sons sur %d ; %d sons ont %d en-têtes '
          'différents (écarts transitoires du codeur, voir doc)' % (nok, len(sel), mism_snd, mism_tot))
    if sel:
        ratios.sort(); peaks.sort()
        print('  saturés (±32767) : %d sur %d (%.5f %%) ; crête médiane %d ; énergie de la différence / énergie : '
              'médiane %.3f, 99e centile %.3f (bruit blanc : 2)' % (
                  nsat, nsamp, 100.0 * nsat / max(1, nsamp), peaks[len(peaks) // 2], ratios[len(ratios) // 2],
                  ratios[min(len(ratios) - 1, len(ratios) * 99 // 100)]))
    if cmp_py:
        print('  C et Python identiques : %d/%d' % (cmp_py_ok, cmp_py))
    psel = pcm if full else pcm[::max(1, len(pcm) // ndec)]
    nbad = 0; rat = []; rat_be = []; pdur = 0.0
    for e, _ in psel:
        b = wave_bytes(e)
        if len(b) != e.obj['ext_size'] or len(b) % (2 * e.obj['channels']):
            nbad += 1
        ch = e.obj['channels']; n = len(b) // 2
        if n > ch and clib():
            rat.append(stats((ctypes.c_short * n).from_buffer_copy(b[:2 * n]), ch)[3])
            bs = bytes(x for i in range(0, 2 * n, 2) for x in (b[i + 1], b[i])) if len(rat_be) < 60 else None
            if bs:
                rat_be.append(stats((ctypes.c_short * n).from_buffer_copy(bs), ch)[3])
        pdur += n / ch / e.obj['rate']
    print('PCM : %d sons, %d lus (%.0f min), tailles incohérentes : %d' % (len(pcm), len(psel), pdur / 60, nbad))
    if rat:
        rat.sort(); rat_be.sort()
        print('  énergie de la différence / énergie, lu petit-boutiste : médiane %.3f ; lu gros-boutiste (faux) : '
              'médiane %.3f' % (rat[len(rat) // 2], rat_be[len(rat_be) // 2] if rat_be else float('nan')))

def main():
    import signal
    signal.signal(signal.SIGPIPE, signal.SIG_DFL)
    if len(sys.argv) < 2:
        print(__doc__); return
    cmd, argv = sys.argv[1], sys.argv[2:]
    {'liste': cmd_liste, 'evenements': cmd_evenements, 'extraire': cmd_extraire, 'programme': cmd_programme,
     'mesure': cmd_mesure, 'bnh': cmd_bnh}.get(cmd, lambda a: print(__doc__))(argv)

if __name__ == '__main__':
    main()
