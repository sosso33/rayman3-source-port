# Leçon 8 — Entrées scriptées et captures

*[English version](en/08-entrees-captures.md)*

## Objectif

Piloter le jeu sans clavier par un script d'entrées (`R3_INPUT_SCRIPT`), photographier des images précises
(`R3_RENDER_CAPTURE`), et ouvrir une page donnée du menu, en comprenant pourquoi le même script ne mène pas au
même endroit selon le contenu du dossier utilisateur.

## Lire

* `docs/portage_natif.md`, l'entrée « Entrées scriptées » de « Premières parties jouées » (trois lignes : la
  syntaxe).
* `port/host/sdl3/r3_host_sdl3.c` : `r3h_vScriptLoad` (la lecture du script) et `r3h_vScriptStep` (son
  application, une fois par pompage des événements).
* `port/glue/d3d8.c` : `r3d_vCapture`.
* `docs/decompilation.md`, « Banc sur états de jeu réels », le paragraphe « Touches (page Options > Keyboard du jeu) » :
  les touches du jeu (saut C, frappe Espace, menu Échap).

## La syntaxe

Une commande par ligne, `#` pour un commentaire :

```
T down TOUCHE        appuie
T up TOUCHE          relâche
T press TOUCHE [D]   appuie puis relâche après D secondes (0,1 s par défaut)
T text CHAÎNE        tape une chaîne (majuscules par Maj)
T focus out|in       perte et retour du focus, comme Cmd-Tab
T quit               fermeture de la fenêtre : fin propre du jeu
```

`T` est un instant en secondes depuis le lancement, en images si suffixé par `f` (`120f`), ou relatif à la
ligne précédente s'il commence par `+` (`+0.5`). Les touches portent leur nom SDL (`Escape`, `Down`, `Return`,
`Space`…), un caractère (`c`), ou un code DIK en hexadécimal (`0x2E`). Le script n'existe que dans le dorsal
SDL3 : il remplace le clavier de l'hôte, le jeu voit des touches DirectInput ordinaires.

## Lancer

Écris `$T/menu.txt` :

```
# leçon 08 : écran-titre, puis menu principal
15 press Escape
+5 press Down
+3 press Up
45 quit
```

et lance, en capturant les images 600, 1200, 1800 et 2400 du jeu :

```
mkdir -p $T/cap8
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 55 $T/l08.log \
    R3_NO_VIDEO=1 R3_INPUT_SCRIPT=$T/menu.txt R3_RENDER_CAPTURE=600,1200,1800,2400 R3_RENDER_CAPTURE_DIR=$T/cap8
cat $T/l08.log
```

```
done
2026-12-12 01:06:51.359 r3[47078:3956264] [script] /tmp/r3tuto/menu.txt: 7 events
[vulkan] Apple M3 (API 1.1.357), offscreen
[loader] big-endian (Mac) data (byte order detected on fix)
[pack] replacement textures: none
level checksum doesn't match with fix checksum !!!
[d3d] frame 600 captured: /tmp/r3tuto/cap8/image_00600.png
2026-12-12 01:07:06.385 r3[47078:3956264] [script] 15.03 s, frame 655: down 0x01
2026-12-12 01:07:06.468 r3[47078:3956264] [script] 15.11 s, frame 658: up 0x01
2026-12-12 01:07:11.363 r3[47078:3956264] [script] 20.00 s, frame 947: down 0xD0
2026-12-12 01:07:11.464 r3[47078:3956264] [script] 20.11 s, frame 953: up 0xD0
2026-12-12 01:07:14.365 r3[47078:3956264] [script] 23.01 s, frame 1127: down 0xC8
2026-12-12 01:07:14.465 r3[47078:3956264] [script] 23.11 s, frame 1133: up 0xC8
[d3d] frame 1200 captured: /tmp/r3tuto/cap8/image_01200.png
[d3d] frame 1800 captured: /tmp/r3tuto/cap8/image_01800.png
2026-12-12 01:07:36.365 r3[47078:3956264] [script] 45.01 s, frame 2241: quit 0x00
```

À lire, dans l'ordre :

* `done` et non « stopped after 55 s » : le `quit` a fermé le jeu proprement, avant le délai. C'est la seule
  façon d'obtenir les bilans écrits à la fermeture (`R3_RENDER_STATS`, `R3_SOUND_STATS`…), puisque `run.sh`
  tue le processus sinon ;
* `7 événements` : un `press` en fait deux (appui, relâche), plus le `quit` ;
* `down 0x01` : `Escape` est la touche DIK `0x01` ; `Down` est `0xD0`, `Up` `0xC8`, `Return` `0x1C` ;
* l'image 2400 n'a pas été capturée : le jeu a fermé avant.

**Deux compteurs d'images, encore.** Le `image 655` des lignes `[script]` compte les **pompages** d'événements
du dorsal SDL3 ; le `image 1200` des lignes `[d3d]` compte les `Present` du jeu, celui de `R3_RENDER_CAPTURE`.
Ils ne coïncident pas ; c'est pourquoi le script est écrit en secondes ici. Les lignes `[script]` passent par
`SDL_Log`, d'où l'horodatage.

Ouvre `$T/cap8/image_00600.png` : l'écran-titre, « Press the ESCAPE button ». Puis `image_01200.png` : le
menu principal, avec **New** en surbrillance (le `Down` puis le `Up` y ramènent) et, dessous, **Continue**,
**Options**, **Album**, **Quit the game**.

## Modifier

Écris `$T/options.txt` pour ouvrir la page des options : deux crans vers le bas depuis **New**, puis Entrée.

```
# leçon 08, exercice : ouvrir la page des options
15 press Escape
+5 press Down
+2 press Down
+2 press Return
40 quit
```

```
mkdir -p $T/cap8b
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 50 $T/l08b.log \
    R3_NO_VIDEO=1 R3_INPUT_SCRIPT=$T/options.txt R3_RENDER_CAPTURE=1200,1800 R3_RENDER_CAPTURE_DIR=$T/cap8b
```

## Vérifier

Le journal montre les touches attendues (`down 0x01`, deux fois `down 0xD0`, `down 0x1C`), et
`$T/cap8b/image_01800.png` montre… la page **Album**, pas les options.

Regarde de nouveau le menu principal de l'image 1200 du premier lancement : **Continue** est d'un bleu sombre,
les autres entrées sont claires. Continue est **désactivée** : il n'y a pas de sauvegarde, puisque ton
`R3_USER_DIR` n'en contient aucune. Le curseur la saute. Depuis New, un cran vers le bas mène donc directement à Options, et
deux crans à Album.

Corrige le script (un seul `+5 press Down`, puis `+2 press Return`) et relance :

```
[script] 15.01 s, frame 743: down 0x01
[script] 15.11 s, frame 749: up 0x01
[script] 20.01 s, frame 992: down 0xD0
[script] 20.12 s, frame 996: up 0xD0
[script] 22.01 s, frame 1082: down 0x1C
[script] 22.11 s, frame 1088: up 0x1C
[d3d] frame 1800 captured: /tmp/r3tuto/cap8c/image_01800.png
```

(horodatages ôtés). L'image 1800 montre la page **Options** : Keyboard / Gamepad, Audio, Save Options, Video.

La leçon dépasse le menu : **un script d'entrées n'est reproductible qu'avec le même dossier utilisateur.** Avec
une sauvegarde, Continue devient active, et le même script ouvre une autre page. Pour un essai que quelqu'un
d'autre doit pouvoir rejouer, donne le contenu du dossier utilisateur avec le script, et pars d'un dossier
neuf ou d'une copie : jamais du dossier où quelqu'un joue (`build/play_user`) ni d'une sauvegarde de référence
(`*.sav`).

Les instants en secondes ont aussi leur limite : si la machine est très chargée, l'écran-titre peut arriver
après 15 s, et le `Escape` tomber pendant le chargement. Vérifie toujours le résultat par une capture, pas par
le code de sortie.

## Défaire

Rien n'a changé dans le dépôt :

```
git status --short
ls -A $T/user
```

Le dossier utilisateur ne contient que `Preferences`, les réglages créés au premier lancement : naviguer dans le menu
n'écrit rien. Aucune sauvegarde n'est apparue. Les scripts et les PNG restent dans
`$T`.
