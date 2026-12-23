#!/usr/bin/env python3
"""hxxread.py — lecteur des banques de sons de Rayman 3 HD (Xbox 360, « Export project for XBOX » d'Hxaudio).

Format : docs/son_hd_xbox360.md. Même conteneur gros-boutiste que les .HX3 de la PS3 (docs/son_hd.md, lus par
hx3read.py, dont on reprend le conteneur et les objets communs), avec des classes Xbox pour les données :
CXBoxWavResData (= CPS3WavResData), CXBoxStaticHWWaveFileIdObj (Static.hsx, mémoire) et CXBoxStreamHWWaveFileIdObj
(Stream.h00 / Stream.h01, flux). « HW » = décodé par le matériel : chaque objet porte un WAVEFORMATEX gros-boutiste
dont le code de format vaut 5 (numérotation d'Hxaudio : 1 PCM, 2 Ubi ADPCM… 5 XMA), suivi des 34 octets d'un
XMA2WAVEFORMATEX (flux, échantillons, blocs de 0x800 octets, lecture et boucle, version du codeur 4).

Usage :
  hxxread.py liste BANQUE [--tout]              index et objets (BANQUE : nom, « fixe », ou chemin d'un .hxx)
  hxxread.py extraire BANQUE DOSSIER [--filtre MOTIF] [--max N] [--langue fr,en] [--brut]
                                                WAV 16 bits décodés par ffmpeg (xma2) à la fréquence de l'objet,
                                                retard (576 éch.) retiré, coupés à LoopLength : le son entier,
                                                même polarité que le Mac (inutile de l'inverser, ≠ PS3) ;
                                                --brut : flux XMA tel quel, emballé en RIFF WAVE 0x0166
  hxxread.py mesure [--paquets] [--mac] [--ps3] classes, formats, couverture des fichiers de données ;
                                                --paquets : contrôle des en-têtes de paquet XMA (lit 336 Mo) ;
                                                --mac / --ps3 : appariement par nom et langue avec les banques
                                                Mac (hxread.py) ou PS3 (hx3read.py), durées et repères comparés

Données : $R3_SON_XBOX (dossier WORLD/SOUND de la version Xbox 360) ; par défaut la copie extraite du XBLA.
Décodage : ffmpeg (décodeur « xma2 ») doit être dans le PATH. Les WAV vont dans le dossier donné, pas dans le dépôt.

EN: hxxread.py — reader of the Rayman 3 HD sound banks (Xbox 360, "Export project for XBOX" of Hxaudio).

Format: docs/son_hd_xbox360.md. Same big-endian container as the PS3 .HX3 (docs/son_hd.md, read by
hx3read.py, whose container and common objects are reused), with Xbox classes for the data: CXBoxWavResData
(= CPS3WavResData), CXBoxStaticHWWaveFileIdObj (Static.hsx, memory) and CXBoxStreamHWWaveFileIdObj
(Stream.h00 / Stream.h01, stream). "HW" = decoded by the hardware: each object carries a big-endian
WAVEFORMATEX whose format code is 5 (Hxaudio's numbering: 1 PCM, 2 Ubi ADPCM… 5 XMA), followed by the 34
bytes of an XMA2WAVEFORMATEX (streams, samples, 0x800-byte blocks, playback and loop, encoder version 4).

Usage:
  hxxread.py liste BANK [--tout]                index and objects (BANK: name, "fixe", or path of a .hxx)
  hxxread.py extraire BANK DIR [--filtre PATTERN] [--max N] [--langue fr,en] [--brut]
                                                16-bit WAV decoded by ffmpeg (xma2) at the object's
                                                frequency, delay (576 samples) removed, cut at LoopLength: the
                                                whole sound, same polarity as the Mac (no need to invert it,
                                                ≠ PS3);
                                                --brut: XMA stream as is, wrapped in RIFF WAVE 0x0166
  hxxread.py mesure [--paquets] [--mac] [--ps3] classes, formats, coverage of the data files;
                                                --paquets: check of the XMA packet headers (reads 336 MB);
                                                --mac / --ps3: matching by name and language with the Mac
                                                (hxread.py) or PS3 (hx3read.py) banks, durations and markers
                                                compared

Data: $R3_SON_XBOX (WORLD/SOUND folder of the Xbox 360 version); by default the copy extracted from the XBLA.
Decoding: ffmpeg ("xma2" decoder) must be in the PATH. The WAV go into the given folder, not into the repo.
"""
import os, re, struct, sys, glob, collections, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import hx3read as hx3                     # conteneur gros-boutiste et objets communs (événements, aléatoires…) | EN: big-endian container and common objects (events, randoms…)

DEFAULT_XB = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../../RaymanXBLA_Extracted/GAMEDATAbin/WORLD/SOUND'))
XB_DIR = os.environ.get('R3_SON_XBOX', DEFAULT_XB)

XMA_PACKET = 0x800                        # paquet XMA : 2 048 octets, 4 octets d'en-tête | EN: XMA packet: 2,048 bytes, 4-byte header
XMA_FRAME = 512                           # échantillons par trame XMA et par canal | EN: samples per XMA frame and per channel
# Retard : dans la sortie du décodeur xma2 de ffmpeg, le son commence à l'échantillon 576 (= 512 + 64), pour toutes
# les fréquences ; mesuré par corrélation avec le Mac (149 sons sur 154 ; les 5 autres sont les OI_Diamond*, d'une
# autre source, docs/son_hd_xbox360.md §3). PlayBegin vaut 0 partout : le décalage n'est pas écrit dans l'en-tête.
# EN: Delay: in the output of ffmpeg's xma2 decoder, the sound starts at sample 576 (= 512 + 64), for all
# frequencies; measured by correlation with the Mac (149 sounds out of 154; the other 5 are the OI_Diamond*,
# from another source, docs/son_hd_xbox360.md §3). PlayBegin is 0 everywhere: the offset is not written in the
# header.
XMA_DELAY = 576
find_nocase = hx3.find_nocase
R = hx3.R
fmt_id = hx3.fmt_id

def all_banks():
    out = sorted(glob.glob(os.path.join(XB_DIR, '*.[hH][xX][xX]')))
    tdir = find_nocase(XB_DIR, 'trans')
    if tdir:
        out += sorted(glob.glob(os.path.join(tdir, '*.[hH][xX][xX]')))
    return out

# ------------------------------------------------------------------------------------------------------------
# Objets propres à la Xbox
# ------------------------------------------------------------------------------------------------------------
# EN: ------------------------------------------------------------------------------------------------------------
# Xbox-specific objects
# ------------------------------------------------------------------------------------------------------------
WAVEFORMAT_FIELDS = ('format', 'channels', 'rate', 'byterate', 'align', 'bits', 'cbsize')
XMA2_FIELDS = ('num_streams', 'channel_mask', 'samples_encoded', 'bytes_per_block', 'play_begin', 'play_length',
               'loop_begin', 'loop_length', 'loop_count', 'encoder_version', 'block_count')

def parse_wavefile(r):
    """CXBox{Static,Stream}HWWaveFileIdObj : u32 décalage, u32 taille dans le fichier externe ; u32 version (1) ;
    f32 atténuation en dB ; u8 drapeaux (1 externe, 2 flux, 4 ?) ; WAVEFORMATEX gros-boutiste (18 octets,
    format 5) ; extension XMA2WAVEFORMATEX (cbSize = 34 octets) ; u32 repères présents,
    [u32 n, {u32 position, str étiquette} × n] ; str fichier (si externe).

    EN: CXBox{Static,Stream}HWWaveFileIdObj: u32 offset, u32 size in the external file; u32 version (1); f32
    attenuation in dB; u8 flags (1 external, 2 stream, 4?); big-endian WAVEFORMATEX (18 bytes, format 5);
    XMA2WAVEFORMATEX extension (cbSize = 34 bytes); u32 markers present,
    [u32 n, {u32 position, str label} × n]; str file (if external)."""
    o = {'ext_off': r.u32(), 'ext_size': r.u32(), 'version': r.u32(), 'vol_db': r.f32(), 'flags': r.u8()}
    o.update(zip(WAVEFORMAT_FIELDS, struct.unpack_from('>HHIIHHH', r.b, r.p))); r.p += 18
    ext = r.b[r.p:r.p + o['cbsize']]; r.p += o['cbsize']
    o['ext_raw'] = ext
    if o['format'] != 5 or o['cbsize'] != 34:
        raise ValueError('format %d, cbSize %d' % (o['format'], o['cbsize']))
    o.update(zip(XMA2_FIELDS, struct.unpack('>HIIIIIIIBBH', ext)))
    o['markers'] = []
    if r.u32():
        for _ in range(r.u32()):
            pos = r.u32(); o['markers'].append({'sample': pos, 'label': r.str()})
    o['file'] = r.str() if o['flags'] & 1 else None
    return o

PARSERS = {
    'CEventResData': hx3.parse_event, 'CXBoxWavResData': hx3.parse_wavres, 'CRandomResData': hx3.parse_random,
    'CSwitchResData': hx3.parse_switch, 'CProgramResData': hx3.parse_program,
    'CXBoxStaticHWWaveFileIdObj': parse_wavefile, 'CXBoxStreamHWWaveFileIdObj': parse_wavefile,
}
WAVE_CLASSES = ('CXBoxStaticHWWaveFileIdObj', 'CXBoxStreamHWWaveFileIdObj')

class Bank(hx3.Bank):
    """Même lecture que la banque PS3, avec les analyseurs Xbox.
    EN: Same reading as the PS3 bank, with the Xbox parsers."""
    def __init__(s, path):
        saved = hx3.PARSERS
        hx3.PARSERS = PARSERS
        try:
            super().__init__(path)
        finally:
            hx3.PARSERS = saved

    def wavres_by_name(s):
        return {e.obj['name']: e for e in s.entries if e.cls == 'CXBoxWavResData' and e.obj}

def bank_arg(a):
    if os.path.exists(a):
        return a
    p = find_nocase(XB_DIR, a if a.lower().endswith('.hxx') else a + '.hxx')
    if p is None:
        sys.exit('banque introuvable : %s' % a)
    return p

# ------------------------------------------------------------------------------------------------------------
# Données XMA
# ------------------------------------------------------------------------------------------------------------
# EN: ------------------------------------------------------------------------------------------------------------
# XMA data
# ------------------------------------------------------------------------------------------------------------
_ext = {}
def ext_file(bank_dir, name):
    path = find_nocase(bank_dir, name) or find_nocase(XB_DIR, name.split('\\')[-1])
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

def duration(o):
    """Durée en secondes. Le son a été rééchantillonné à LoopLength échantillons (multiple de 128) et la fréquence
    corrigée en conséquence ; PlayLength garde le nombre d'échantillons d'origine (Mac), à l'ancienne fréquence.

    EN: Duration in seconds. The sound was resampled to LoopLength samples (multiple of 128) and the frequency
    corrected accordingly; PlayLength keeps the original number of samples (Mac), at the old frequency."""
    return o['loop_length'] / o['rate']

def riff_xma2(o, data):
    """Emballe le flux dans un RIFF WAVE « XMA2 » (0x0166, XMA2WAVEFORMATEX petit-boutiste) que ffmpeg sait lire.
    EN: Wraps the stream in an "XMA2" RIFF WAVE (0x0166, little-endian XMA2WAVEFORMATEX) that ffmpeg can read."""
    ext = struct.pack('<HIIIIIIIBBH', *(o[k] for k in XMA2_FIELDS))
    fmt = struct.pack('<HHIIHHH', 0x166, o['channels'], o['rate'], o['byterate'], o['align'], o['bits'],
                      len(ext)) + ext
    body = b'WAVE' + b'fmt ' + struct.pack('<I', len(fmt)) + fmt + b'data' + struct.pack('<I', len(data)) + data
    return b'RIFF' + struct.pack('<I', len(body)) + body

def decode_raw(e):
    """PCM s16le entrelacé tel que le rend ffmpeg (sans retouche).
    EN: Interleaved s16le PCM as ffmpeg renders it (no touch-up)."""
    riff = riff_xma2(e.obj, wave_bytes(e))
    p = subprocess.run(['ffmpeg', '-v', 'error', '-f', 'wav', '-i', 'pipe:0', '-f', 's16le', '-acodec', 'pcm_s16le',
                        'pipe:1'], input=riff, stdout=subprocess.PIPE, stderr=subprocess.PIPE, check=True)
    return p.stdout

def decode_wave(e, trim=True):
    """Rend (octets PCM s16le entrelacés, canaux, fréquence) ; si trim : retard retiré (576 éch.) et coupe à
    LoopLength (le son entier, bouclable tel quel ; PlayLength compte des échantillons Mac, pas Xbox).

    EN: Returns (interleaved s16le PCM bytes, channels, frequency); if trim: delay removed (576 samples) and cut at
    LoopLength (the whole sound, loopable as is; PlayLength counts Mac samples, not Xbox ones)."""
    o = e.obj; ch = o['channels']
    pcm = decode_raw(e)
    if trim:
        pcm = pcm[XMA_DELAY * 2 * ch:][:o['loop_length'] * 2 * ch]
    return pcm, ch, o['rate']

write_wav_bytes = hx3.write_wav_bytes

# ------------------------------------------------------------------------------------------------------------
# Commandes
# ------------------------------------------------------------------------------------------------------------
# EN: ------------------------------------------------------------------------------------------------------------
# Commands
# ------------------------------------------------------------------------------------------------------------
def wave_desc(o):
    return '%s XMA %d Hz %d can. @%#x+%#x %d paquets %d éch. (orig. %d) %.2f s att. %.2f dB drap. %#x%s%s' % (
        o['file'], o['rate'], o['channels'], o['ext_off'], o['ext_size'], o['block_count'], o['loop_length'],
        o['play_length'], duration(o), o['vol_db'], o['flags'],
        ' boucle %d+%d' % (o['loop_begin'], o['loop_length']) if o['loop_begin'] != 384 else '',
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
    brut = '--brut' in argv
    os.makedirs(outdir, exist_ok=True)
    n = 0
    for e in b.entries:
        if e.cls != 'CXBoxWavResData' or e.obj is None:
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
                path = base + '.xma.wav'
                open(path, 'wb').write(riff_xma2(we.obj, wave_bytes(we)))
            else:
                pcm, ch, rate = decode_wave(we)
                path = base + '.wav'
                write_wav_bytes(path, pcm, ch, rate)
            print('%s  %s%s' % (path, wave_desc(we.obj), ' repères : ' + ', '.join(
                '%s@%d' % (m['label'], m['sample']) for m in we.obj['markers']) if we.obj['markers'] else ''))
            n += 1
            if mx and n >= mx:
                return

def load_all():
    banks = [Bank(p) for p in all_banks()]
    waves = {}
    for b in banks:
        for e in b.entries:
            if e.cls in WAVE_CLASSES and e.obj:
                waves.setdefault((e.obj['file'].split('\\')[-1].upper(), e.obj['ext_off']), e)
    return banks, waves

def pairs_with(banks, other_banks, other_cls, other_get_lang):
    """Appariement par (banque, nom du son, langue) : {clé Xbox : (nom, langue, donnée Xbox, donnée autre)}.
    EN: Matching by (bank, sound name, language): {Xbox key: (name, language, Xbox data, other data)}."""
    pairs = {}; miss = []; extra = []
    for b in banks:
        ob = other_banks.get(('trans/' if os.sep + 'trans' + os.sep in b.path.lower() else '') +
                             os.path.splitext(b.name)[0].upper())
        if ob is None:
            continue
        other = {e.obj['name']: e for e in ob.entries if e.cls == other_cls and e.obj}
        mine = b.wavres_by_name()
        extra += [(b.name, n) for n in other if n not in mine]
        for name, e in mine.items():
            m = other.get(name)
            if m is None:
                miss.append((b.name, name)); continue
            for lg, wu in (sorted(e.obj['langs'].items()) or [('', e.obj['wave'])]):
                ou = other_get_lang(m.obj, lg)
                we = b.get(wu); me = ob.get(ou) if ou else None
                if we and me:
                    pairs.setdefault((we.obj['file'].split('\\')[-1].upper(), we.obj['ext_off']), (name, lg, we, me))
    return pairs, miss, extra

def mac_banks():
    import hxread
    out = {}
    for p in hxread.all_banks():
        sub = 'trans/' if os.sep + 'trans' + os.sep in p.lower() else ''
        out[sub + os.path.splitext(os.path.basename(p))[0].upper()] = hxread.Bank(p)
    return out

def ps3_banks():
    out = {}
    for p in hx3.all_banks():
        sub = 'trans/' if os.sep + 'trans' + os.sep in p.lower() else ''
        out[sub + os.path.splitext(os.path.basename(p))[0].upper()] = hx3.Bank(p)
    return out

def mac_samples(me):
    import hxread
    mo = me.obj
    if mo['codec'] == 2:
        return hxread.adpcm_header(hxread.wave_bytes(me))['samples'] // mo['channels']
    return mo['ext_size'] // (2 * mo['channels'])

def cmd_mesure(argv):
    banks, waves = load_all()
    cls_tot = collections.Counter(e.cls for b in banks for e in b.entries)
    bad = [(b.name, e.cls, w) for b in banks for e, w in b.bad]
    print('Banques : %d ; dernière entrée d\'index tronquée : %d ; objets illisibles : %d' % (
        len(banks), sum(e.truncated for b in banks for e in b.entries), len(bad)))
    for c, n in cls_tot.most_common():
        print('  %-28s %6d' % (c, n))
    print('Sons distincts : %d' % len(waves))
    fmts = collections.Counter((e.cls[5:11], e.obj['channels'], e.obj['rate'] // 1000 * 1000) for e in waves.values())
    for k, n in sorted(fmts.items()):
        print('  %s %d can., %d…%d Hz : %d' % (k[0], k[1], k[2], k[2] + 999, n))
    for k in ('num_streams', 'channel_mask', 'bytes_per_block', 'play_begin', 'loop_count', 'encoder_version',
              'align', 'bits', 'version', 'flags'):
        print('  %-16s %s' % (k, dict(collections.Counter(e.obj[k] for e in waves.values()).most_common(8))))
    W = [e.obj for e in waves.values()]
    print('  LoopBegin %s ; LoopLength multiple de 128 : %d / %d ; |LoopLength − PlayLength| ≤ 64 : %d' % (
        dict(collections.Counter(o['loop_begin'] for o in W)), sum(o['loop_length'] % 128 == 0 for o in W), len(W),
        sum(abs(o['loop_length'] - o['play_length']) <= 64 for o in W)))
    print('  SamplesEncoded − LoopBegin − LoopLength : %s ; SamplesEncoded multiple de 512 : %d' % (
        dict(collections.Counter(o['samples_encoded'] - o['loop_begin'] - o['loop_length'] for o in W)),
        sum(o['samples_encoded'] % XMA_FRAME == 0 for o in W)))
    print('  BlockCount × 0x800 = taille : %d / %d' % (
        sum(e.obj['block_count'] * XMA_PACKET == e.obj['ext_size'] for e in waves.values()), len(waves)))
    # couverture des fichiers externes
    # EN: coverage of the external files
    for fname in sorted({k[0] for k in waves}):
        items = sorted((e.obj['ext_off'], e.obj['ext_size'], e) for k, e in waves.items() if k[0] == fname)
        path = find_nocase(XB_DIR, fname); size = os.path.getsize(path)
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
        if '--paquets' in argv:
            # en-tête de paquet XMA (32 bits gros-boutistes) : 6 bits nombre de trames, 15 bits décalage en bits
            # de la première trame, 3 bits métadonnées, 8 bits paquets à sauter
            # EN: XMA packet header (32 big-endian bits): 6 bits number of frames, 15 bits offset in bits of the first
            # frame,
            # 3 bits metadata, 8 bits packets to skip
            f = open(path, 'rb'); st = collections.Counter(); nframes = 0
            for off, sz, e in items:
                f.seek(off); d = f.read(sz)
                for p in range(0, sz, XMA_PACKET):
                    h, = struct.unpack_from('>I', d, p)
                    nf, first, meta, skip = h >> 26, (h >> 11) & 0x7fff, (h >> 8) & 7, h & 0xff
                    st[('trames ok' if 0 < nf <= 63 else 'trames 0', 'méta %d' % meta,
                        'saut 0' if skip == 0 else 'saut %d' % skip if e.obj['num_streams'] > 1 else 'saut ≠ 0')] += 1
                    nframes += nf
            print('      paquets : %s ; trames annoncées %d' % (dict(st.most_common()), nframes))
    for which in ('mac', 'ps3'):
        if '--' + which not in argv:
            continue
        if which == 'mac':
            other = mac_banks()
            pairs, miss, extra = pairs_with(banks, other, 'CPCWavResData',
                                            lambda o, lg: o['langs'].get(lg) if lg else o['wave'])
        else:
            other = ps3_banks()
            pairs, miss, extra = pairs_with(banks, other, 'CPS3WavResData',
                                            lambda o, lg: o['langs'].get(lg) if lg else o['wave'])
        print('Appariement %s (nom du son, puis langue) : %d données appariées' % (which.upper(), len(pairs)))
        print('  noms Xbox absents de %s : %s' % (which.upper(), sorted(set(n for _, n in miss))))
        print('  noms %s absents de la Xbox : %s' % (which.upper(), sorted(set(n for _, n in extra))))
        dd = collections.Counter(); diff = collections.defaultdict(list); mk = [0, 0]; mkd = collections.Counter()
        chans = collections.Counter(); ratios = collections.Counter()
        for name, lg, we, me in pairs.values():
            xo, mo = we.obj, me.obj
            if which == 'mac':
                n, rate = mac_samples(me), mo['rate']
            else:
                n, rate = hx3.frames(mo) * hx3.ATRAC3_FRAME - hx3.ATRAC3_DELAY, mo['rate']
            chans[(rate if which == 'mac' else 48000, mo['channels'], xo['channels'])] += 1
            d = duration(xo) - n / rate
            if which == 'mac':
                # même son : PlayLength = nombre d'échantillons Mac, et fréquence = fréq. Mac × LoopLength / PlayLength
                # EN: same sound: PlayLength = number of Mac samples, and frequency = Mac freq. × LoopLength /
                # PlayLength
                ok = abs(d) < 0.003 + 3e-5 * n / rate     # arrondi de la fréquence à 1 Hz près : ≤ 23 ppm | EN: rounding of the frequency to within 1 Hz: ≤ 23 ppm
                ratios[(xo['play_length'] == n, abs(xo['rate'] - rate * xo['loop_length'] / max(1, n)) < 1)] += 1
            else:
                ok = -0.05 < d < 0.001                    # PS3 : bourrage ATRAC3 jusqu'à la trame (18 à 42 ms) | EN: PS3: ATRAC3 padding up to the frame (18 to 42 ms)
            dd[(lg or '-', ok)] += 1
            if not ok:
                diff[lg or '-'].append((round(d, 2), name))
            a = sorted((x['sample'], x['label']) for x in mo['markers'])
            c = sorted((x['sample'], x['label']) for x in xo['markers'])
            if a or c:
                mk[1] += 1; mk[0] += a == c
                if a != c:
                    mkd['longueur différente' if not ok else 'même longueur'] += 1
        print('  (fréquence %s, canaux %s, canaux Xbox) : %s' % (which, which, dict(chans.most_common())))
        if which == 'mac':
            print('  (PlayLength = éch. Mac, fréq. Xbox = fréq. Mac × LoopLength / éch. Mac à 1 Hz près) : %s' %
                  dict(ratios.most_common()))
        for lg in sorted({k[0] for k in dd}):
            print('  langue %-2s : même durée %5d, durée différente %4d%s' % (
                lg, dd[(lg, True)], dd[(lg, False)], ('  ex. ' + ', '.join('%s %+.2f s' % (n, d) for d, n in
                                                                         sorted(diff[lg])[:12])) if diff[lg] else ''))
        print('  repères identiques à %s : %d / %d ; écarts : %s' % (which.upper(), mk[0], mk[1], dict(mkd)))

def main():
    import signal
    signal.signal(signal.SIGPIPE, signal.SIG_DFL)
    if len(sys.argv) < 2:
        print(__doc__); return
    cmd, argv = sys.argv[1], sys.argv[2:]
    {'liste': cmd_liste, 'extraire': cmd_extraire, 'mesure': cmd_mesure}.get(cmd, lambda a: print(__doc__))(argv)

if __name__ == '__main__':
    main()
