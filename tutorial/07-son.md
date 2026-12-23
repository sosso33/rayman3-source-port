# Leçon 7 — Le son : un événement, une banque, `sndtest`

*[English version](en/07-son.md)*

## Objectif

Suivre une requête de son du jeu jusqu'à son nom dans la banque, savoir où vit chaque étage (jeu, colle,
interface, dorsal), et éprouver le dorsal SDL3 sans le jeu et sans haut-parleur avec `sndtest`, en cassant le
décodeur ADPCM.

## Lire

* `docs/son_usnd.md`, « Architecture » (le schéma en quatre étages) et « Le modèle d'usnd tel que le jeu le
  voit ». La décision du projet : la bibliothèque son d'Ubisoft, usnd, **n'est pas décompilée** ; seule son
  interface est réécrite.
* `docs/son_banques.md`, « 1. Inventaire » jusqu'à la table « Ce qui est chargé, et quand », et « 4.1 Chaîne de
  résolution ».
* `port/sound/r3_sound.h` : les fonctions `R3SND_…` (une page).
* `port/glue/snd.c` : `SND_fn_s32SendRequestSound` (`0x1e3000`) et `r3snd_bTrace`.
* `tools/sound/sndtest.c` : le commentaire d'en-tête seul (ce qu'il vérifie).

## Les quatre étages

| étage | où | rôle |
|---|---|---|
| jeu | `src/snd/snd.c` | la partie de l'interface SND du moteur écrite en C : objets sonores, micros, volumes |
| colle | `port/glue/snd.c` | les 53 fonctions d'usnd que le jeu appelle, réécrites : requêtes, poignées, sémaphores, jingles, thème |
| interface | `port/sound/r3_sound.h` | banques, événements, bus en dB, voix, 3D, auditeurs, marqueurs |
| dorsal | `port/sound/sdl3/` ou `null/` | le mixage ; `port/sound/common/` : lecture des banques, décodeurs PCM et Ubi ADPCM, programmes des thèmes |

Le jeu ne connaît pas de fichiers son : il envoie des **identifiants d'événements** sur 32 bits. Un événement
(« jouer tel son », « arrêter », « tirer au hasard parmi… ») se résout dans les banques chargées (`FIXE.HXC`
toujours, plus celle du niveau) jusqu'à des données PCM ou ADPCM.

## Lancer

### 1. Les requêtes du jeu

Le jeu compilé avec le dorsal de son `sdl3` (celui par défaut), deux relevés :

```
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/l07.log \
    R3_NO_VIDEO=1 R3_SOUND_TRACE=1 R3_SOUND_STATS=1
grep -c '^\[sound\] request' $T/l07.log
grep -m3 '^\[sound' $T/l07.log
```

```
628
[sound sdl3] 3D evt 0016000e flags 0x1d audible 1 mics 1 distance 138.5 rolloff 1.0..16.0 floor 0.00 -> gains 0.00 0.00 (object -1.6 68.5 -10.4, mic 26.5 191.6 46.3)
[sound] request evt 0016000e (kind 0) type 0 object 50cefdd0 channel ffffffff -> 2
[sound] request evt ffffffff (kind -9) type 0 object 50cefdd0 channel ffffffff -> -2
```

628 requêtes en 40 s d'écran-titre. Les deux premières :

* la ligne `[sound sdl3] 3D` vient du **dorsal** : l'événement `0016000e` est un son positionné (drapeaux
  `0x1d`), à 138,5 m du micro, alors que son atténuation finit à 16 m : gains 0, inaudible. Le son 3D est actif
  par défaut (`R3_SOUND_3D=0` pour des sons plats) ;
* la ligne `[sound] request` vient de la **colle** (`r3snd_lSendRequest`) : événement, objet sonore (un pointeur
  de super-objet du jeu), résultat. `-> 2` est la poignée du son ; `-> -2`, un refus, ici pour l'identifiant
  `ffffffff`, l'événement « aucun ».

Et le thème musical :

```
grep '^\[sound sdl3\] .*theme' $T/l07.log | head -3
```

```
[sound sdl3] theme 005b0000: parts chained by the program
[sound sdl3] 1.95 s: theme 005b0000, part 3 prepared
[sound sdl3] 9.18 s: theme 005b0000, part 4 prepared
```

Un thème n'est pas un fichier : c'est un **programme** (dans `drivers/themeprog.hxc`) qui choisit la partie
suivante ; le dorsal l'exécute (`port/sound/common/r3snd_theme.c`).

### 2. De l'identifiant au nom

`tools/sound/hxread.py` lit les banques sans le jeu. L'écran-titre est le niveau `menumap` :

```
python3 tools/sound/hxread.py evenements MENUMAP | grep -E '^1:(005b0000|00310001|0016000e) ' | cut -c1-80
```

```
1:0016000e « Play_BAb_ObjectBlowing » jouer  aléa 0.1  f1c 0  f20 1  f24 1
1:00310001 « Play_PTr_ToaJum01 » jouer  aléa 0.1  f1c 0  f20 1  f24 1
1:005b0000 « Play_MIt_Mur_01Flight » jouer  aléa 0  f1c 0  f20 1  f24 1
```

`00310001`, le plus demandé après « aucun » (80 fois), est un
son du décor de l'écran-titre (la famille `PTr`), et le thème `005b0000` est, d'après son nom, une musique du vol de Murfy. Le fil complet d'une requête : une procédure d'IA
(`fn_p_stSoundProcedureSendRequest`, la procédure 754 de la leçon 5) → `SND_fn_s32SendRequestSound` dans la
colle → `R3SND_…` → le dorsal, qui retrouve l'événement dans les banques chargées.

### 3. Le dorsal seul : `sndtest`

```
tools/sound/sndtest.sh $T/snd > $T/snd.log 2>&1; echo "code $?"
grep -v '^\s*\[ok\]' $T/snd.log | head -8
tail -1 $T/snd.log
```

```
code 0
=== Mac : /Volumes/r3env/guest-root/Applications/Rayman 3/Data/GAMEDATABIN/World/Sound
Banques (Mac)
  4 banques, 1705 objets
Son PCM mono 11 025 Hz (RS_HelicoStart01.wav)
Son PCM stéréo 22 050 Hz (OI_WheelFistCan.wav)
Son ADPCM stéréo M/S 22 050 Hz, -3,03 dB (MJ_RmDeath01.wav)
Voix ADPCM mono, multilingue (fr) (VO_RmSpeWin02_fr.wav)
Voix ADPCM mono, multilingue (en) (VO_RmSpeWin02_en.wav)
sndtest : 0 échec(s) ; WAV dans /tmp/r3tuto/snd/mac et /tmp/r3tuto/snd/pc
```

`sndtest.sh` compile `tools/sound/sndtest.c` avec le dorsal SDL3, décode des sons de référence par le lecteur
Python (`hxread.py extraire`), puis mixe **hors ligne** (sans périphérique) et compare, échantillon par
échantillon, sur les données Mac puis PC (80 vérifications chacune), et enfin ouvre le périphérique SDL
`dummy`. Les WAV produits restent dans `$T/snd` : ce sont des sons du jeu, pas des fichiers du dépôt.

Une vérification, en entier :

```
  [ok] 131130 échantillons × 2 can. à 22050 Hz : écart maximal à la référence × -3.030 dB = 0.000975 (unités int16)
```

## Modifier

Le son `MJ_RmDeath01` est un ADPCM **stéréo M/S** : les deux canaux codés sont la somme (M) et la différence
(S), et le décodeur reconstruit gauche = M + S, droite = M − S. Dans `port/sound/common/r3snd_dec.c`, casse la
reconstruction de la droite :

```
sed -i '' 's/r = d->bMidSide ? m - sd : sd;/r = d->bMidSide ? m + sd : sd;/' port/sound/common/r3snd_dec.c
git diff --stat
```

```
 port/sound/common/r3snd_dec.c | 2 +-
 1 file changed, 1 insertion(+), 1 deletion(-)
```

## Vérifier

```
tools/sound/sndtest.sh $T/snd > $T/snd_mut.log 2>&1; echo "code $?"
grep -n 'ÉCHEC\|échec' $T/snd_mut.log
```

```
code 2
29:  [ÉCHEC] 131130 échantillons × 2 can. à 22050 Hz : écart maximal à la référence × -3.030 dB = 2790.978101 (unités int16)
101:80 vérifications, 1 échecs
130:  [ÉCHEC] 131130 échantillons × 2 can. à 22050 Hz : écart maximal à la référence × -3.030 dB = 2790.978101 (unités int16)
202:80 vérifications, 1 échecs
207:2 vérifications, 0 échecs
208:sndtest : 2 échec(s) ; WAV dans /tmp/r3tuto/snd/mac et /tmp/r3tuto/snd/pc
```

Une vérification tombe, sur Mac et sur PC (les fichiers son sont les mêmes), et une seule : celle du son
stéréo M/S. Le PCM, l'ADPCM mono, les durées, les boucles passent toujours ; le code de sortie (2) compte les
échecs. Note aussi ce qui **n'a pas** vu le défaut : le thème et le mixage final d'une liste d'événements
(« Mixage d'une liste d'événements », 14 s) vérifient l'absence de saturation et la création des voix, pas la
forme d'onde. Un test qui passe ne couvre que ce qu'il compare.

## Défaire

```
git checkout -- port/sound/common/r3snd_dec.c
git status --short
tools/sound/sndtest.sh $T/snd 2>&1 | tail -1
```

```
sndtest : 0 échec(s) ; WAV dans /tmp/r3tuto/snd/mac et /tmp/r3tuto/snd/pc
```

`sndtest` recompile à chaque passage : rien d'autre à reconstruire. L'exécutable du jeu, lui, n'a jamais
contenu la modification (tu ne l'as pas reconstruit pendant cette leçon).
