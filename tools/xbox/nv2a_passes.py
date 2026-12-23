#!/usr/bin/env python3
"""nv2a_passes.py — résumé par passe d'un journal de xemu (trace-event nv2a_pgraph_method et
nv2a_pgraph_surface_target) : pour chaque changement de cible couleur, nombre de dessins, textures liées
(adresse, taille, format), mélange, profondeur, test alpha, combinateurs (nombre d'étages).

    nv2a_passes.py JOURNAL [PREMIERE_LIGNE [DERNIERE_LIGNE]]

EN: nv2a_passes.py — per-pass summary of a xemu log (trace-event nv2a_pgraph_method and
nv2a_pgraph_surface_target): for each color target change, number of draws, bound textures (address, size,
format), blending, depth, alpha test, combiners (number of stages).

    nv2a_passes.py LOG [FIRST_LINE [LAST_LINE]]
"""
import re
import sys

PRIM = {0: 'fin', 1: 'points', 2: 'lignes', 3: 'boucle', 4: 'bande', 5: 'triangles', 6: 'bande_tri', 7: 'éventail',
        8: 'quads', 9: 'bande_quads', 10: 'polygone'}
BLEND = {0: '0', 1: '1', 0x300: 'srcC', 0x301: '1-srcC', 0x302: 'srcA', 0x303: '1-srcA', 0x304: 'dstA',
         0x305: '1-dstA', 0x306: 'dstC', 0x307: '1-dstC', 0x308: 'srcAsat', 0x8001: 'cstC', 0x8002: '1-cstC',
         0x8003: 'cstA', 0x8004: '1-cstA'}


def texfmt(v):
    fmt = (v >> 8) & 0xff
    w = 1 << ((v >> 20) & 0xf)
    h = 1 << ((v >> 24) & 0xf)
    lv = (v >> 16) & 0xf
    return 'f%02x %dx%d m%d' % (fmt, w, h, lv)


def main():
    path = sys.argv[1]
    a = int(sys.argv[2]) if len(sys.argv) > 2 else 1
    b = int(sys.argv[3]) if len(sys.argv) > 3 else 1 << 40
    st = {}
    passes = []
    cur = None
    rx = re.compile(r'NV097_(\w+)\[(\d+)\] (0x[0-9a-f]+)')
    for n, line in enumerate(open(path, errors='replace'), 1):
        if n < a:
            continue
        if n > b:
            break
        if 'surface_target' in line and 'COLOR' in line:
            m = re.search(r'COLOR @ (0x[0-9a-f]+).*w=(\d+).*h=(\d+)', line)
            cur = {'ligne': n, 'cible': '%s %sx%s' % m.groups(), 'dessins': 0, 'etats': {}}
            passes.append(cur)
            continue
        m = rx.search(line)
        if not m:
            continue
        name, idx, val = m.group(1), int(m.group(2)), int(m.group(3), 16)
        key = name if idx == 0 else '%s[%d]' % (name, idx)
        st[key] = val
        if name == 'SET_BEGIN_END' and val != 0 and cur is not None:
            cur['dessins'] += 1
            sig = []
            for t in range(4):
                if st.get('SET_TEXTURE_CONTROL0' + ('' if t == 0 else '[%d]' % (t * 64)), 0) >> 30 & 1:
                    off = st.get('SET_TEXTURE_OFFSET' + ('' if t == 0 else '[%d]' % (t * 64)), 0)
                    fm = st.get('SET_TEXTURE_FORMAT' + ('' if t == 0 else '[%d]' % (t * 64)), 0)
                    sig.append('t%d=%07x(%s)' % (t, off, texfmt(fm)))
            if st.get('SET_BLEND_ENABLE', 0):
                sig.append('mélange %s,%s' % (BLEND.get(st.get('SET_BLEND_FUNC_SFACTOR', 0), '?'),
                                               BLEND.get(st.get('SET_BLEND_FUNC_DFACTOR', 0), '?')))
            if st.get('SET_DEPTH_TEST_ENABLE', 0):
                sig.append('z')
            if not st.get('SET_DEPTH_MASK', 1):
                sig.append('z-lecture-seule')
            if st.get('SET_ALPHA_TEST_ENABLE', 0):
                sig.append('alpha>%d' % st.get('SET_ALPHA_REF', 0))
            sig.append('étages %d' % (st.get('SET_COMBINER_CONTROL', 0) & 0xf))
            sig.append(PRIM.get(val, str(val)))
            s = ' '.join(sig)
            cur['etats'][s] = cur['etats'].get(s, 0) + 1
    for p in passes:
        print('ligne %d : cible %s, %d dessins' % (p['ligne'], p['cible'], p['dessins']))
        for s, c in sorted(p['etats'].items(), key=lambda x: -x[1])[:12]:
            print('   %4d × %s' % (c, s))


if __name__ == '__main__':
    main()
