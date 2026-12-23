# Leçon 0 — Installation et premier lancement

*[English version](en/00-installation.md)*

## Objectif

Vérifier que l'environnement est complet, compiler le jeu natif dans ton propre dossier, et le lancer 40
secondes sans fenêtre ni son, en sachant lire les trois lignes qu'il écrit.

## Lire

* `README.fr.md` du dépôt, puis `docs/decompilation.md`, sections « Environnement » et « Outils » seulement. Le reste te
  servira aux leçons 2 et 3.
* `tools/native/build.sh` : les vingt premières lignes (ce que le script compile, et avec quelles options) et
  les dernières (l'édition de liens et les alias).
* `tools/native/run.sh` en entier : quinze lignes.

Rien d'autre pour l'instant. `docs/portage_natif.md` fait plus de 100 Ko : on n'y entre jamais en entier, on y
cherche une section par `grep -n '^## ' docs/portage_natif.md` puis on lit la tranche avec `sed -n`.

## Lancer

### 1. Ce qu'il faut

Toutes les commandes du cours partent de la racine du dépôt :

```
cd rayman3-source-port
T=/tmp/r3tuto
export R3ENV=/Volumes/r3env   # point de montage, lu par les outils (c'est leur valeur par défaut)
mkdir -p $T
```

Trois entrées ne sont pas dans le dépôt :

| entrée | ce que c'est | sert à |
|---|---|---|
| `$R3ENV` | image APFS : racine Mac OS X 10.4 PowerPC, jeu installé, données PC | les données du jeu natif (leçons 0 à 11), les sons (leçon 7) |
| `../mac/fragments/00_Rayman_3.pef` | le fragment de code de l'exécutable Mac 1.0.2 | le banc (leçons 3 et 5), la lecture de l'original (leçon 2) |
| `build/functions.tsv`, `build/unicorn-g4/` | l'index des fonctions et l'Unicorn corrigé du banc | les mêmes |

L'image se monte **en lecture seule** :

```
hdiutil attach r3env.sparsebundle -readonly -nobrowse -mountpoint $R3ENV
mount | grep r3env
```

```
/dev/disk5s1 on /Volumes/r3env (apfs, local, nodev, nosuid, read-only, journaled, noowners, nobrowse, ...)
```

Le mot à chercher est `read-only`. Le jeu natif ouvre ses niveaux en lecture et écriture sans jamais y
écrire ; le portage se replie sur la lecture seule quand l'écriture est refusée. Monter l'image en lecture
seule rend toute erreur d'écriture impossible plutôt que rare.

Côté hôte, Homebrew doit fournir : `llvm` (le clang qui compile tout, y compris pour PowerPC), `sdl3`,
`libpng`, `jpeg-turbo`, `vulkan-headers`, `vulkan-loader`, `molten-vk`, `shaderc` (pour `glslc`) et `ffmpeg`.
Côté Python : `unicorn` et `capstone` dans les paquets de l'utilisateur (on lance `python3` sans `-I`, sinon ils
ne sont pas trouvés).

```
ls -d /opt/homebrew/opt/{llvm,sdl3,jpeg-turbo,libpng,vulkan-headers,vulkan-loader,molten-vk,shaderc,ffmpeg}
python3 -c "import unicorn, capstone; print(unicorn.__version__, capstone.__version__)"
```

```
2.1.4 5.0.7
```

### 2. Compiler

```
tools/native/build.sh $T/build
```

```
compiled 319 files, 0 failure(s)
linked: /tmp/r3tuto/build/r3 (arm64; render vulkan, sound sdl3, video ffmpeg)
```

Compter une dizaine de secondes (compilation parallèle). Ce que fait le script, dans l'ordre :

1. il efface l'exécutable et les objets précédents de `$T/build` ;
2. il compile tout `src/` (le code du jeu, 279 fichiers) pour arm64 avec `-DR3_NATIVE`, puis `port/glue/`
   (la colle, compilée comme le jeu), puis les couches du portage (`port/`, avec les avertissements) ;
3. il choisit un **dorsal** par couche : système `posix`, hôte `sdl3`, rendu `vulkan`, son `sdl3`,
   vidéo `ffmpeg` si ses en-têtes sont là ;
4. il lie `$T/build/r3`, avec les **alias** de `tools/native/aliases.txt` (fonctions de même code).

Deux variables à connaître :

* `R3_SOUND=null` : silence ; le dorsal `null` tient l'état des voix sans rien mixer. Par défaut, le vrai son (`sdl3`) ;
* `R3_REGEN=1` : **à éviter pendant le cours**. Elle régénère les alias et, si une globale manque, lance
  `tools/native/gen_globals.py --apply`, qui récrit les blocs de globales de dizaines de fichiers de `src/`
  (leçon 10).

La première ligne de sortie est celle à regarder : `0 failure(s)`. S'il y en a, le détail est dans
`$T/build/compile.log`, et le script s'arrête avant l'édition de liens.

### 3. Lancer, 40 secondes

```
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/run.log
cat $T/run.log
```

```
stopped after 40 s
[settings] /tmp/r3tuto/user/Preferences/Rayman3Port.ini created with the default values
[vulkan] Apple M3 (API 1.1.357), offscreen
[loader] big-endian (Mac) data (byte order detected on fix)
[pack] replacement textures: none
level checksum doesn't match with fix checksum !!!
```

`run.sh` règle tout ce qu'un lancement sans surveillance demande :

* `SDL_VIDEO_DRIVER=dummy` : pas de fenêtre. Vulkan rend alors **hors écran** (« offscreen » dans la
  première ligne) : les images existent, on peut les capturer (leçon 8), personne ne les voit ;
* `SDL_AUDIO_DRIVER=dummy` : aucun son sur les haut-parleurs, même avec le dorsal SDL3 ;
* `R3_DATA_DIR` : les données Mac de `$R3ENV` ;
* `R3_USER_DIR` : où le jeu range sauvegardes et options. Donne toujours le tien : par défaut ce serait
  `$R3_NATIVE_OUT/user`, que la prochaine compilation effacerait ;
* le journal est coupé à 20 Mo, et le processus est **toujours tué** à la fin du délai (`kill -9`) : « arrêté
  après 40 s ». Si le jeu s'arrête de lui-même, la ligne devient « terminé ».

`[settings]` : au premier lancement, le portage crée son fichier de réglages dans `$T/user`. `[pack]` : aucun pack de
textures dans les données. Les trois autres lignes du jeu :

* `[vulkan] … offscreen` : le dorsal de rendu a trouvé un périphérique Vulkan (ici par MoltenVK) ;
* `[loader] big-endian (Mac) data` : le **chargeur natif** (`port/loader/`) a reconnu l'ordre des
  octets du fichier `fix.lvl`. Les niveaux Mac sont des images mémoire 32 bits gros-boutistes ; le chargeur
  les traduit en structures arm64 à la lecture ;
* `level checksum doesn't match with fix checksum !!!` : **ce n'est pas une erreur du portage.** C'est le jeu
  d'origine qui l'écrit, et il l'écrit aussi sur Mac : les niveaux refaits pour le Mac n'ont jamais remis à jour
  la somme de contrôle du fixe. Le jeu continue. C'est consigné dans `docs/bugs_originaux.md`, section « Données
  du jeu ».

En 40 secondes, le jeu a joué les films d'introduction, chargé le premier niveau (`menumap`) et affiché l'écran
titre ; tu ne l'as pas vu, et c'est voulu : la leçon 8 te montre comment le capturer.

## Modifier

Rien dans le code pour cette leçon. La modification porte sur le lancement : ajoute deux relevés,
`R3_RENDER_STATS=1` (le dorsal Vulkan compte ses images) et `R3_D3D_STATS=1` (la colle Direct3D compte les
appels du jeu) :

```
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 45 $T/run2.log \
    R3_RENDER_STATS=1 R3_D3D_STATS=1
grep -m1 '^\[vulkan\] frame' $T/run2.log
```

Les variables passées **après** le nom du journal vont au jeu seul (`env "$@"` dans `run.sh`) : c'est la façon
de les donner sans les laisser traîner dans ton shell.

## Vérifier

Le premier relevé du dorsal ressemble à ceci :

```
[vulkan] frame 600: 780.6 fps, backend 0.03 ms/frame (draws 0.00, present 0.03), GPU 0.13 ms/frame, 1.0 passes/frame (1.0 cleared on load), 598 draws, 1 pipelines (9 ms, at most 9.3), 20 texture uploads
```

Un dessin par image, une seule pipeline, des centaines d'images par seconde : ce n'est pas le jeu, c'est le
**film** qui passe par la couche de rendu (une texture envoyée, un quad dessiné). Le jeu, lui, dessine des
milliers de primitives par image et plafonne à 60 images par seconde. Plus bas dans le même journal :

```
[d3d] ==== dump at frame 60 ====
```

Deux compteurs d'images différents : `[vulkan] frame N` compte **tout** ce que le dorsal présente, films
compris ; `[d3d] frame N` ne compte que les images du **jeu** (les `Present` de Direct3D). Les captures de la
leçon 8 suivent le second. Garde cette distinction en tête : c'est le premier piège du cours.

À partir de la leçon 4, on ajoutera souvent `R3_NO_VIDEO=1` : les films sont tenus pour joués, comme si
chacun avait été passé d'une touche, et l'écran-titre arrive plus tôt.

## Défaire

Rien à défaire dans le dépôt :

```
git status --short
```

ne doit rien montrer d'autre que ce qui y était avant toi. Le dossier `$T/user` ne contient que
`Preferences/Rayman3Port.ini`, créé au premier lancement : le jeu n'y écrit ensuite qu'en sauvegardant ou en
enregistrant ses options, ce que personne n'a demandé.
