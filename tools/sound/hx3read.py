#!/usr/bin/env python3
"""hx3read.py — lecteur des banques de sons de Rayman 3 HD (PS3, « Export project for PS3 » d'Hxaudio).

Format : docs/son_hd.md. Même conteneur que les .hxc du Mac/PC (docs/son_banques.md), mais **gros-boutiste**, et des
classes PS3 pour les données : CPS3WavResData (= CPCWavResData), CPS3StaticAC3WaveFileIdObj (STATIC.HSX, mémoire)
et CPS3StreamAC3WaveFileIdObj (STREAM.H00 / STREAM.H01, flux). « AC3 » = **ATRAC3** de Sony (pas Dolby AC-3) : chaque
objet porte un en-tête MSF (« MSFC ») de 0x40 octets, codec 5 = ATRAC3 « 105 kbit/s » (152 octets par canal et par
trame de 1 024 échantillons), 48 000 Hz.

Usage :
  hx3read.py liste BANQUE [--tout]              index et objets (BANQUE : nom, « FIXE », ou chemin d'un .HX3)
  hx3read.py extraire BANQUE DOSSIER [--filtre MOTIF] [--max N] [--brut] [--langue fr,en] [--comme-mac]
                                                WAV 16 bits 48 kHz décodés par ffmpeg, retard du codeur (1 162 éch.)
                                                retiré ; --comme-mac : polarité remise dans le sens du Mac ;
                                                --brut : flux ATRAC3 tel quel, emballé en RIFF WAVE 0x0270
  hx3read.py mesure [--trames] [--mac]          classes, formats, couverture des fichiers de données ;
                                                --trames : contrôle de l'en-tête de chaque unité ATRAC3 (lit 325 Mo) ;
                                                --mac : appariement par nom avec les banques Mac (durées comparées)

Données : $R3_SON_HD (dossier WORLD/SOUND de la version HD) ; par défaut la copie déchiffrée du trial.
Décodage : ffmpeg (décodeur « atrac3 ») doit être dans le PATH. Les WAV vont dans le dossier donné, pas dans le dépôt.

Défauts des fichiers : les fichiers déchiffrés de la copie de travail ont leurs derniers octets abîmés (fin de l'index
des .HX3, fin de SoundBin.log) ; le lecteur tolère une dernière entrée d'index tronquée.

EN: hx3read.py — reader of the Rayman 3 HD sound banks (PS3, "Export project for PS3" of Hxaudio).

Format: docs/son_hd.md. Same container as the Mac/PC .hxc (docs/son_banques.md), but **big-endian**, and PS3
classes for the data: CPS3WavResData (= CPCWavResData), CPS3StaticAC3WaveFileIdObj (STATIC.HSX, memory) and
CPS3StreamAC3WaveFileIdObj (STREAM.H00 / STREAM.H01, stream). "AC3" = Sony's **ATRAC3** (not Dolby AC-3): each
object carries a 0x40-byte MSF ("MSFC") header, codec 5 = ATRAC3 "105 kbit/s" (152 bytes per channel and per
frame of 1,024 samples), 48,000 Hz.

Usage:
  hx3read.py liste BANK [--tout]                index and objects (BANK: name, "FIXE", or path of a .HX3)
  hx3read.py extraire BANK DIR [--filtre PATTERN] [--max N] [--brut] [--langue fr,en] [--comme-mac]
                                                16-bit 48 kHz WAV decoded by ffmpeg, encoder delay (1,162
                                                samples) removed; --comme-mac: polarity put back the Mac way;
                                                --brut: ATRAC3 stream as is, wrapped in RIFF WAVE 0x0270
  hx3read.py mesure [--trames] [--mac]          classes, formats, coverage of the data files;
                                                --trames: check of the header of each ATRAC3 unit (reads
                                                325 MB); --mac: matching by name with the Mac banks (durations
                                                compared)

Data: $R3_SON_HD (WORLD/SOUND folder of the HD version); by default the decrypted copy of the trial.
Decoding: ffmpeg ("atrac3" decoder) must be in the PATH. The WAV go into the given folder, not into the repo.

File defects: the decrypted files of the working copy have their last bytes damaged (end of the index of the
.HX3, end of SoundBin.log); the reader tolerates a truncated last index entry.
"""
import os, re, struct, sys, glob, collections, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_HD = (os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../Rayman 3 HD (Trial)/NPUB30714_dec/USRDIR/GamedataBIN/WORLD/SOUND')))
HD_DIR = os.environ.get('R3_SON_HD', DEFAULT_HD)

ATRAC3_FRAME = 1024                          # échantillons par trame et par canal | EN: samples per frame and per channel
MSF_BLOCK = {4: 0x60, 5: 0x98, 6: 0xC0}      # octets par canal et par trame (66 / 105 / 132 kbit/s à 44,1 kHz) | EN: bytes per channel and per frame (66 / 105 / 132 kbit/s at 44.1 kHz)
# Retard du codeur ATRAC3 (échantillons en tête de flux décodé, absents de l'original). Valeur de vgmstream
# (1024 + 69 × 2) ; vérifiée ici par corrélation avec les sons Mac (voir docs/son_hd.md).
# EN: ATRAC3 encoder delay (samples at the head of the decoded stream, absent from the original). vgmstream's value
# (1024 + 69 × 2); verified here by correlation with the Mac sounds (see docs/son_hd.md).
ATRAC3_DELAY = 1024 + 69 * 2

_dircache = {}
def find_nocase(directory, name):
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
    out = sorted(glob.glob(os.path.join(HD_DIR, '*.[hH][xX]3')))
    tdir = find_nocase(HD_DIR, 'TRANS')
    if tdir:
        out += sorted(glob.glob(os.path.join(tdir, '*.[hH][xX]3')))
    return out

# ------------------------------------------------------------------------------------------------------------
# Conteneur (gros-boutiste)
# ------------------------------------------------------------------------------------------------------------
# EN: ------------------------------------------------------------------------------------------------------------
# Container (big-endian)
# ------------------------------------------------------------------------------------------------------------
class R:
    def __init__(s, b, p=0): s.b, s.p = b, p
    def u8(s): v = s.b[s.p]; s.p += 1; return v
    def u32(s): v, = struct.unpack_from('>I', s.b, s.p); s.p += 4; return v
    def f32(s): v, = struct.unpack_from('>f', s.b, s.p); s.p += 4; return v
    def uuid(s): v = struct.unpack_from('>II', s.b, s.p); s.p += 8; return v
    def str(s):
        n = s.u32(); v = s.b[s.p:s.p + n].decode('latin1'); s.p += n; return v
    def fourcc(s): v = s.b[s.p:s.p + 4].decode('latin1').strip(); s.p += 4; return v   # pas retourné ici | EN: not swapped here
    def left(s): return len(s.b) - s.p

def fmt_id(u):
    return '%x:%08x' % u

class Entry:
    __slots__ = ('cls', 'id', 'off', 'size', 'reserved', 'links', 'langs', 'obj', 'bank', 'truncated')

def read_index(data):
    """Index : u32 (début) → « XDNI » (INDX écrit comme un u32 gros-boutiste), version 2, nombre, entrées.
    EN: Index: u32 (start) → "XDNI" (INDX written as a big-endian u32), version 2, count, entries."""
    io, = struct.unpack_from('>I', data, 0)
    if data[io:io + 4] != b'XDNI':
        raise ValueError('pas de signature XDNI à %#x' % io)
    r = R(data, io + 4)
    ver, n = r.u32(), r.u32()
    if ver != 2:
        raise ValueError('version d\'index %d' % ver)
    out = []
    for i in range(n):
        e = Entry(); e.truncated = False
        e.cls = r.str(); e.id = r.uuid(); e.off = r.u32(); e.size = r.u32(); e.reserved = r.u32()
        e.links, e.langs = [], {}
        try:
            nl = r.u32()
            if nl > 1000:
                raise ValueError
            e.links = [r.uuid() for _ in range(nl)]
            for _ in range(r.u32()):
                tag = r.fourcc(); e.langs[tag] = [r.uuid() for _ in range(r.u32())]
        except (ValueError, struct.error):
            if i != n - 1:
                raise
            e.links, e.langs, e.truncated = [], {}, True     # fin de fichier abîmée (copie déchiffrée) | EN: damaged end of file (decrypted copy)
        if e.truncated or e.off + e.size > io:
            e.size = io - e.off                              # dernier objet : il s'arrête à l'index | EN: last object: it stops at the index
        out.append(e)
    return io, out

def parse_event(r):
    o = {'version': r.u32()}
    o['name'] = r.str() if o['version'] > 1 else ''
    o['type'] = r.u32(); o['res'] = r.uuid()
    o['random'] = r.f32(); o['f1c'] = r.f32(); o['f20'] = r.f32(); o['f24'] = r.f32()
    return o

def parse_wavres(r):
    o = {'version': r.u32()}             # 1 ici (3 sur Mac), et pourtant le nom est toujours présent | EN: 1 here (3 on Mac), and yet the name is always present
    o['name'] = r.str()
    o['vol_db'] = r.f32(); o['f38'] = r.f32(); o['f1c'] = r.f32()
    o['flags'] = r.u8(); o['langs'] = {}
    if o['flags'] & 2:                   # multilingue : la table seule, sans son par défaut (≠ Mac) | EN: multilingual: the table alone, without a default sound (≠ Mac)
        for _ in range(r.u32()):
            tag = r.fourcc(); o['langs'][tag] = r.uuid()
        o['wave'] = o['langs'].get('en') or next(iter(o['langs'].values()))
    else:
        o['wave'] = r.uuid()
    return o

def parse_random(r):
    o = {'version': r.u32(), 'u04': r.u32(), 'p_none': r.f32()}
    o['items'] = [(r.f32(), r.uuid()) for _ in range(r.u32())]
    return o

def parse_switch(r):
    o = {'version': r.u32(), 'u04': r.u32(), 'switch': r.u32(), 'default': r.u32()}
    o['items'] = [(r.u32(), r.uuid()) for _ in range(r.u32())]
    return o

def parse_program(r):
    b = r.b[r.p:]; r.p = len(r.b)
    return {'version': struct.unpack_from('>I', b)[0], 'raw': b,
            'strings': [s.decode('latin1') for s in re.findall(rb'([A-Za-z_][A-Za-z0-9_]{2,})\x00', b)]}

def parse_msf(b):
    """En-tête MSF de Sony (0x40 octets, gros-boutiste) : « MSF » + version, codec, canaux, taille, fréquence…
    EN: Sony MSF header (0x40 bytes, big-endian): "MSF" + version, codec, channels, size, frequency…"""
    if b[:3] != b'MSF':
        raise ValueError('MSF attendu')
    codec, ch, size, rate, flags, loop_start, loop_len = struct.unpack_from('>IIIIIii', b, 4)
    return {'msf_ver': chr(b[3]), 'codec': codec, 'channels': ch, 'msf_size': size, 'rate': rate,
            'msf_flags': flags, 'loop_start': loop_start, 'loop_len': loop_len}

def parse_wavefile(r):
    """CPS3{Static,Stream}AC3WaveFileIdObj : u32 décalage, u32 taille dans le fichier externe ; u32 version (1) ;
    f32 atténuation en dB (positive ; ≈ 0 écrit 0x80ffffff) ; u8 drapeaux (1 externe, 2 flux, 4 ?) ;
    MSF 0x40 ; u32 repères présents, [u32 n, {u32 position, str étiquette} × n] ; str fichier.

    EN: CPS3{Static,Stream}AC3WaveFileIdObj: u32 offset, u32 size in the external file; u32 version (1); f32
    attenuation in dB (positive; ≈ 0 written 0x80ffffff); u8 flags (1 external, 2 stream, 4?); MSF 0x40; u32
    markers present, [u32 n, {u32 position, str label} × n]; str file."""
    o = {'ext_off': r.u32(), 'ext_size': r.u32(), 'version': r.u32(), 'vol_db': r.f32(), 'flags': r.u8()}
    o.update(parse_msf(r.b[r.p:r.p + 0x40])); r.p += 0x40
    o['markers'] = []
    if r.u32():
        for _ in range(r.u32()):
            pos = r.u32(); o['markers'].append({'sample': pos, 'label': r.str()})
    o['file'] = r.str() if o['flags'] & 1 else None
    return o

PARSERS = {
    'CEventResData': parse_event, 'CPS3WavResData': parse_wavres, 'CRandomResData': parse_random,
    'CSwitchResData': parse_switch, 'CProgramResData': parse_program,
    'CPS3StaticAC3WaveFileIdObj': parse_wavefile, 'CPS3StreamAC3WaveFileIdObj': parse_wavefile,
}
WAVE_CLASSES = ('CPS3StaticAC3WaveFileIdObj', 'CPS3StreamAC3WaveFileIdObj')

class Bank:
    def __init__(s, path):
        s.path = path; s.name = os.path.basename(path)
        s.data = open(path, 'rb').read()
        s.index_off, s.entries = read_index(s.data)
        s.by_id = {}; s.bad = []
        for e in s.entries:
            e.bank = s
            try:
                r = R(s.data[e.off:e.off + e.size])
                cls = r.str(); uid = r.uuid()
                if cls != e.cls or uid != e.id:
                    raise ValueError('en-tête d\'objet ≠ index')
                p = PARSERS.get(cls)
                e.obj = p(r) if p else {'raw': r.b[r.p:]}
                if r.left():
                    raise ValueError('%d octets non lus' % r.left())
            except (ValueError, struct.error, IndexError) as ex:
                # seul cas connu : objet qui chevauche la fin abîmée du fichier
                # EN: only known case: object that overlaps the damaged end of the file
                e.obj = None; s.bad.append((e, str(ex))); continue
            s.by_id[e.id] = e

    def get(s, uid):
        return s.by_id.get(uid)

    def wavres_by_name(s):
        return {e.obj['name']: e for e in s.entries if e.cls == 'CPS3WavResData' and e.obj}

def bank_arg(a):
    if os.path.exists(a):
        return a
    p = find_nocase(HD_DIR, a if a.lower().endswith('.hx3') else a + '.hx3')
    if p is None:
        sys.exit('banque introuvable : %s' % a)
    return p

# ------------------------------------------------------------------------------------------------------------
# Données ATRAC3
# ------------------------------------------------------------------------------------------------------------
# EN: ------------------------------------------------------------------------------------------------------------
# ATRAC3 data
# ------------------------------------------------------------------------------------------------------------
_ext = {}
def ext_file(bank_dir, name):
    path = find_nocase(bank_dir, name) or find_nocase(HD_DIR, name.split('\\')[-1])
    if path is None:
        raise FileNotFoundError(name)
    if path not in _ext:
        _ext[path] = open(path, 'rb')
    return _ext[path]

def wave_bytes(e):
    o = e.obj
    f = ext_file(os.path.dirname(e.bank.path), o['file'])
    f.seek(o['ext_off']); b = f.read(o['ext_size'])
    if len(b) != o['ext_size']:
        raise ValueError('lecture tronquée')
    return b

def block_align(o):
    return MSF_BLOCK[o['codec']] * o['channels']

def frames(o):
    return o['ext_size'] // block_align(o)

def duration(o):
    """Durée utile en secondes (trames × 1 024 − retard du codeur).
    EN: Useful duration in seconds (frames × 1,024 − encoder delay)."""
    return max(0, frames(o) * ATRAC3_FRAME - ATRAC3_DELAY) / o['rate']

def riff_atrac3(o, data):
    """Emballe le flux dans un RIFF WAVE « ATRAC3 » (0x0270, extradata de 14 octets) que ffmpeg sait lire.
    EN: Wraps the stream in an "ATRAC3" RIFF WAVE (0x0270, 14-byte extradata) that ffmpeg can read."""
    ch, rate, ba = o['channels'], o['rate'], block_align(o)
    joint = 1 if o['codec'] == 4 else 0
    ext = struct.pack('<HIHHHH', 1, 0x1000, joint, joint, 1, 0)
    fmt = struct.pack('<HHIIHHH', 0x270, ch, rate, ba * rate // ATRAC3_FRAME, ba, 0, len(ext)) + ext
    body = b'WAVE' + b'fmt ' + struct.pack('<I', len(fmt)) + fmt + b'data' + struct.pack('<I', len(data)) + data
    return b'RIFF' + struct.pack('<I', len(body)) + body

def decode_wave(e, trim=True, invert=False):
    """Rend (octets PCM s16le entrelacés, canaux, fréquence), décodés par ffmpeg ; retard du codeur retiré.
    EN: Returns (interleaved s16le PCM bytes, channels, frequency), decoded by ffmpeg; encoder delay removed."""
    o = e.obj
    riff = riff_atrac3(o, wave_bytes(e))
    p = subprocess.run(['ffmpeg', '-v', 'error', '-f', 'wav', '-i', 'pipe:0', '-f', 's16le', '-acodec', 'pcm_s16le',
                        'pipe:1'], input=riff, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True)
    pcm = p.stdout
    if trim:
        pcm = pcm[ATRAC3_DELAY * 2 * o['channels']:]
    if invert:
        # polarité : le signal HD est l'opposé de celui du Mac (151 sons sur 151 mesurés)
        # EN: polarity: the HD signal is the opposite of the Mac one (151 sounds out of 151 measured)
        import array
        a = array.array('h'); a.frombytes(pcm)
        if sys.byteorder != 'little':
            a.byteswap()
        a = array.array('h', (max(-32768, min(32767, -x)) for x in a))
        if sys.byteorder != 'little':
            a.byteswap()
        pcm = a.tobytes()
    return pcm, o['channels'], o['rate']

def write_wav_bytes(path, pcm, ch, rate):
    with open(path, 'wb') as f:
        f.write(b'RIFF' + struct.pack('<I', 36 + len(pcm)) + b'WAVEfmt ' +
                struct.pack('<IHHIIHH', 16, 1, ch, rate, rate * 2 * ch, 2 * ch, 16) +
                b'data' + struct.pack('<I', len(pcm)) + pcm)

# ------------------------------------------------------------------------------------------------------------
# Commandes
# ------------------------------------------------------------------------------------------------------------
# EN: ------------------------------------------------------------------------------------------------------------
# Commands
# ------------------------------------------------------------------------------------------------------------
def wave_desc(o):
    return '%s %s %d Hz %d can. @%#x+%#x %d trames %.2f s att. %.2f dB drap. %#x%s%s' % (
        o['file'], {4: 'ATRAC3-66', 5: 'ATRAC3-105', 6: 'ATRAC3-132'}.get(o['codec'], 'MSF codec %d' % o['codec']),
        o['rate'], o['channels'], o['ext_off'], o['ext_size'], frames(o), duration(o), o['vol_db'], o['flags'],
        ' boucle %d+%d' % (o['loop_start'], o['loop_len']) if o['msf_flags'] & 1 else '',
        ' repères %d' % len(o['markers']) if o['markers'] else '')

def cmd_liste(argv):
    b = Bank(bank_arg(argv[0])); tout = '--tout' in argv
    c = collections.Counter(e.cls for e in b.entries)
    print('%s : %d octets, index à %#x, %d objets : %s' % (b.name, len(b.data), b.index_off, len(b.entries),
                                                          ', '.join('%s %d' % kv for kv in c.most_common())))
    for e, why in b.bad:
        print('  illisible : %s %s (%s)' % (e.cls, fmt_id(e.id), why))
    for e in b.entries:
        if e.obj is None or (not tout and e.cls in WAVE_CLASSES):
            continue
        o = e.obj
        extra = wave_desc(o) if e.cls in WAVE_CLASSES else ('« %s »' % o['name'] if 'name' in o else '')
        print('  %-27s %-18s @%#7x %5d  liens %d%s  %s' % (e.cls, fmt_id(e.id), e.off, e.size, len(e.links),
                                                         ' langues %d' % len(e.langs) if e.langs else '', extra))

def cmd_extraire(argv):
    b = Bank(bank_arg(argv[0]))
    rest = [a for i, a in enumerate(argv[1:], 1) if not a.startswith('--') and not argv[i - 1].startswith('--')]
    if not rest:
        sys.exit('dossier de sortie attendu')
    outdir = rest[0]
    filt = argv[argv.index('--filtre') + 1] if '--filtre' in argv else None
    mx = int(argv[argv.index('--max') + 1]) if '--max' in argv else None
    langs = argv[argv.index('--langue') + 1].split(',') if '--langue' in argv else None
    brut = '--brut' in argv; comme_mac = '--comme-mac' in argv
    os.makedirs(outdir, exist_ok=True)
    n = 0
    for e in b.entries:
        if e.cls != 'CPS3WavResData' or e.obj is None:
            continue
        o = e.obj
        if filt and not re.search(filt, o['name'], re.I):
            continue
        waves = [('', o['wave'])] if not o['langs'] else sorted(('_' + k, v) for k, v in o['langs'].items()
                                                                if not langs or k in langs)
        for suf, w in waves:
            we = b.get(w)
            if we is None:
                print('absent :', o['name'], fmt_id(w)); continue
            base = os.path.join(outdir, '%s%s' % (re.sub(r'[^A-Za-z0-9_.-]', '_', o['name']), suf))
            if brut:
                path = base + '.at3.wav'
                open(path, 'wb').write(riff_atrac3(we.obj, wave_bytes(we)))
            else:
                pcm, ch, rate = decode_wave(we, invert=comme_mac)
                path = base + '.wav'
                write_wav_bytes(path, pcm, ch, rate)
            print('%s  %s%s' % (path, wave_desc(we.obj), ' repères : ' + ', '.join(
                '%s@%d' % (m['label'], m['sample']) for m in we.obj['markers']) if we.obj['markers'] else ''))
            n += 1
            if mx and n >= mx:
                return

def cmd_mesure(argv):
    banks = all_banks()
    cls_tot = collections.Counter(); bad = []; trunc = 0
    waves = {}
    loaded = []
    for path in banks:
        b = Bank(path); loaded.append(b)
        bad += [(b.name, e.cls, w) for e, w in b.bad]
        trunc += sum(e.truncated for e in b.entries)
        for e in b.entries:
            cls_tot[e.cls] += 1
            if e.cls in WAVE_CLASSES and e.obj:
                k = (e.obj['file'].split('\\')[-1].upper(), e.obj['ext_off'])
                waves.setdefault(k, e)
    print('Banques : %d ; dernière entrée d\'index tronquée : %d ; objets illisibles (fin abîmée) : %d' % (
        len(loaded), trunc, len(bad)))
    for c, n in cls_tot.most_common():
        print('  %-28s %6d' % (c, n))
    fmts = collections.Counter((e.cls[4:10], e.obj['codec'], e.obj['channels'], e.obj['rate'], e.obj['msf_flags'])
                               for e in waves.values())
    print('Sons distincts : %d' % len(waves))
    for k, n in sorted(fmts.items()):
        print('  %s codec %d, %d can., %d Hz, drapeaux MSF %#x : %d' % (k + (n,)))
    # couverture des fichiers externes
    # EN: coverage of the external files
    for fname in sorted({k[0] for k in waves}):
        items = sorted((e.obj['ext_off'], e.obj['ext_size'], e) for k, e in waves.items() if k[0] == fname)
        path = find_nocase(HD_DIR, fname); size = os.path.getsize(path)
        gaps = 0; gap_bytes = 0; pos = 0; over = 0
        for off, sz, e in items:
            if off > pos:
                gaps += 1; gap_bytes += off - pos
            elif off < pos:
                over += 1
            pos = max(pos, off + sz)
        dur = sum(duration(e.obj) for _, _, e in items)
        nbytes = sum(sz for _, sz, _ in items)
        print('  %-10s %4d sons, %.1f min, %.1f Mo utiles / %.1f Mo ; trous %d (%d octets) ; recouvrements %d ; '
              'fin %#x / taille %#x ; débit moyen %.1f kbit/s' % (
                  fname, len(items), dur / 60, nbytes / 1e6, size / 1e6, gaps, gap_bytes, over, pos, size,
                  nbytes * 8 / dur / 1000 if dur else 0))
        if '--trames' in argv:
            f = open(path, 'rb'); okf = badf = 0
            for off, sz, e in items:
                f.seek(off); d = f.read(sz); bs = MSF_BLOCK[e.obj['codec']]
                for p in range(0, sz - bs + 1, bs):
                    if d[p] >> 2 == 0x28:      # unité ATRAC3 : 6 bits d'en-tête 0x28 | EN: ATRAC3 unit: 6 header bits 0x28
                        okf += 1
                    else:
                        badf += 1
            print('      unités ATRAC3 dont l\'en-tête vaut 0x28 : %d / %d' % (okf, okf + badf))
    if '--mac' in argv:
        sys.path.insert(0, HERE)
        import hxread
        pairs = {}; miss = []; rates = collections.Counter()
        for b in loaded:
            sub = 'TRANS/' if os.sep + 'trans' + os.sep in b.path.lower() else ''
            mp = hxread.find_nocase(hxread.SND_DIR, sub + os.path.splitext(b.name)[0] + '.hxc')
            if not mp:
                continue
            mb = hxread.Bank(mp)
            mac = {e.obj['name']: e for e in mb.entries if e.cls == 'CPCWavResData'}
            for name, e in b.wavres_by_name().items():
                m = mac.get(name)
                if m is None:
                    miss.append((b.name, name)); continue
                for lg, wu in (sorted(e.obj['langs'].items()) or [('', e.obj['wave'])]):
                    we = b.get(wu); me = mb.get(m.obj['langs'][lg] if lg else m.obj['wave'])
                    if we and me:
                        pairs.setdefault((we.obj['file'].split('\\')[-1], we.obj['ext_off']), (name, lg, we, me))
        dd = collections.Counter(); bad = collections.defaultdict(list); mk = [0, 0]; mkdiff = collections.Counter()
        for name, lg, we, me in pairs.values():
            mo = me.obj
            if mo['codec'] == 2:
                n = hxread.adpcm_header(hxread.wave_bytes(me))['samples'] // mo['channels']
            else:
                n = mo['ext_size'] // (2 * mo['channels'])
            rates[(mo['rate'], mo['channels'], we.obj['channels'])] += 1
            # flux ATRAC3 = retard du codeur + son + bourrage jusqu'à la trame (mesuré : 886 à 2 012 échantillons
            # à 48 kHz au-delà du retard, soit +18 à +42 ms) ; au-delà de [0, 50 ms], le son n'a pas la même longueur
            # EN: ATRAC3 stream = encoder delay + sound + padding up to the frame (measured: 886 to 2,012 samples at 48
            # kHz
            # beyond the delay, i.e. +18 to +42 ms); beyond [0, 50 ms], the sound does not have the same length
            d = frames(we.obj) * ATRAC3_FRAME / we.obj['rate'] - ATRAC3_DELAY / we.obj['rate'] - n / mo['rate']
            ok = 0.0 <= d < 0.05
            dd[(lg or '-', ok)] += 1
            if not ok:
                bad[lg or '-'].append((round(d, 2), name))
            a = sorted((x['sample'], x['label']) for x in mo['markers'])
            c = sorted((x['sample'], x['label']) for x in we.obj['markers'])
            if a or c:
                mk[1] += 1; mk[0] += a == c
                if a != c:
                    mkdiff['longueur différente' if not ok else 'même longueur'] += 1
        print('Appariement Mac (nom du son, puis langue) : %d données appariées ; noms HD absents du Mac : %s' % (
            len(pairs), miss))
        print('  (fréquence Mac, canaux Mac, canaux HD) : %s' % dict(rates.most_common()))
        for lg in sorted({k[0] for k in dd}):
            print('  langue %-2s : même durée (à la trame près) %5d, durée différente %4d%s' % (
                lg, dd[(lg, True)], dd[(lg, False)], ('  ex. ' + ', '.join('%s %+.2f s' % (n, d) for d, n in
                                                                          sorted(bad[lg])[:3])) if bad[lg] else ''))
            if bad[lg]:
                ds = sorted(d for d, _ in bad[lg])
                print('            écarts : min %+.2f s, médiane %+.2f s, max %+.2f s ; plus courts en HD : %d' % (
                    ds[0], ds[len(ds) // 2], ds[-1], sum(d < 0 for d in ds)))
        print('  repères identiques au Mac (position à la fréquence Mac, étiquette) : %d / %d ; écarts : %s' % (
            mk[0], mk[1], dict(mkdiff)))

def main():
    import signal
    signal.signal(signal.SIGPIPE, signal.SIG_DFL)
    if len(sys.argv) < 2:
        print(__doc__); return
    cmd, argv = sys.argv[1], sys.argv[2:]
    {'liste': cmd_liste, 'extraire': cmd_extraire, 'mesure': cmd_mesure}.get(cmd, lambda a: print(__doc__))(argv)

if __name__ == '__main__':
    main()
