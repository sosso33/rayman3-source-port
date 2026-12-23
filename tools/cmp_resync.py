#!/usr/bin/env python3
"""cmp_resync.py MAC.lvl PC.lvl : aligne les deux fichiers mot à mot (clé indépendante de l'ordre des octets), en se resynchronisant
après chaque insertion/suppression. Rapporte les zones insérées et la part des mots alignés.

EN: cmp_resync.py MAC.lvl PC.lvl: aligns the two files word by word (key independent of byte order),
resynchronizing after each insertion/deletion. Reports the inserted areas and the share of aligned words."""
import sys
def words(b, be):
    """Clé insensible à l'ordre des octets : les 4 octets du mot, triés (retournements 32 et 16 bits).
    EN: Key insensitive to byte order: the 4 bytes of the word, sorted (32-bit and 16-bit swaps)."""
    return [bytes(sorted(b[k:k + 4])) for k in range(0, len(b) - 3, 4)]
a = words(open(sys.argv[1], 'rb').read(), True)
b = words(open(sys.argv[2], 'rb').read(), False)
# index PC des fenêtres de 8 mots « rares » pour se resynchroniser
# EN: PC index of the "rare" 8-word windows to resynchronize
K = 8
idx = {}
for j in range(len(b) - K):
    idx.setdefault(tuple(b[j:j + K]), j)
i = j = 0; same = 0; events = []
while i < len(a) - K and j < len(b) - K:
    if a[i] == b[j]:
        same += 1; i += 1; j += 1; continue
    # mot différent : resync si les 8 mots suivants de Mac existent dans PC près d'ici
    # EN: different word: resync if the next 8 words of Mac exist in PC near here
    hit = None
    for di in range(0, 64):
        jj = idx.get(tuple(a[i + di:i + di + K]))
        if jj is not None and abs((jj - j) - di) < 50000 and jj >= j:
            hit = (di, jj); break
    if hit is None:
        i += 1; j += 1; continue
    di, jj = hit
    if (jj - j) != di:
        events.append((i * 4, j * 4, di, jj - j))
    i += di; j = jj
print(f"mots Mac {len(a):,}  PC {len(b):,}  alignés égaux {same:,} ({same / len(a):.1%})  décalages {len(events)}")
for e in events[:12]:
    print(f"  Mac +{e[0]:#x} / PC +{e[1]:#x} : {e[2]} mots Mac contre {e[3]} mots PC")
