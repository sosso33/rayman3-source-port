# Leçon 0 — Installation et premier lancement

## Objectif

Vérifier que l'environnement est complet, compiler le jeu natif dans ton propre dossier, et le lancer 40
secondes sans fenêtre ni son, en sachant lire les trois lignes qu'il écrit.

## Lire

* `README.md` du dépôt (dans `recomp/`), sections « Environnement » et « Outils » seulement. Le reste te
  servira aux leçons 2 et 3.
* `tools/native/build.sh` : les vingt premières lignes (ce que le script compile, et avec quelles options) et
  les cinq dernières (la « seconde passe »).
* `tools/native/run.sh` en entier : quinze lignes.

Rien d'autre pour l'instant. `docs/portage_natif.md` fait plus de 100 Ko : on n'y entre jamais en entier, on y
cherche une section par `grep -n '^## ' docs/portage_natif.md` puis on lit la tranche avec `sed -n`.

## Lancer

### 1. Ce qu'il faut

Le dépôt de travail est `recomp/`. Toutes les commandes du cours partent de là :

```
cd /Volumes/Crucial_X8/decomp/rayman3/recomp
T=/tmp/r3tuto
mkdir -p $T
```

Trois entrées ne sont pas dans le dépôt :

| entrée | ce que c'est | sert à |
|---|---|---|
| `/Volumes/r3env` | image APFS : racine Mac OS X 10.4 PowerPC, jeu installé, données PC | les données du jeu natif (leçons 0 à 11), les sons (leçon 7) |
| `../mac/fragments/00_Rayman_3.pef` | le fragment de code de l'exécutable Mac 1.0.2 | le banc (leçons 3 et 5), la lecture de l'original (leçon 2) |
| `build/functions.tsv`, `build/unicorn-g4/` | l'index des fonctions et l'Unicorn corrigé du banc | les mêmes |

L'image se monte **en lecture seule** :

```
hdiutil attach r3env.sparsebundle -readonly -nobrowse -mountpoint /Volumes/r3env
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
R3_SOUND=sdl3 R3_BUILD_PASS=2 tools/native/build.sh $T/build
```

```
compilation : 0 échec(s) ; tailles 32 bits figées : 0
39 alias
édition de liens réussie
0 symboles non définis : {}
```

Compter une quarantaine de secondes. Ce que fait le script, dans l'ordre :

1. il **vide** `$T/build` (`rm -rf`) : n'y range rien à garder, tes captures et ton dossier utilisateur vont à
   côté, dans `$T` ;
2. il compile tout `src/` (le code du jeu, 279 fichiers) pour arm64 avec `-DR3_NATIVE`, puis `port/glue/`
   (la colle, compilée comme le jeu), puis les couches du portage (`port/`, avec les avertissements) ;
3. il choisit un **dorsal** par couche : système `posix`, hôte `sdl3`, rendu `vulkan`, son `null` sauf si tu
   donnes `R3_SOUND=sdl3`, vidéo `ffmpeg` si ses en-têtes sont là ;
4. il lie, deux fois : la première liste les symboles manquants, d'où il tire des **alias** (fonctions de même
   code), la seconde produit `$T/build/r3`.

Les deux variables comptent :

* `R3_SOUND=sdl3` : le vrai son. Sans elle, le dorsal `null` tient l'état des voix sans rien mixer ;
* `R3_BUILD_PASS=2` : **toujours**. Sans elle, si l'édition de liens trouve une globale manquante, le script
  lance `tools/native/gen_globals.py --apply` **sur l'arbre partagé** et récrit les blocs de globales de dizaines
  de fichiers de `src/`. Avec plusieurs personnes ou agents dans le même dépôt, c'est l'arbre des autres que tu
  modifies (leçon 10).

La première ligne de sortie est celle à regarder : `0 échec(s)`. S'il y en a, le détail est dans
`$T/build/compile.log` ; l'édition de liens échoue ensuite avec des « symboles non définis », qui ne sont qu'une
conséquence.

### 3. Lancer, 40 secondes

```
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 40 $T/run.log
cat $T/run.log
```

```
arrêté après 40 s
[vulkan] Apple M3 (API 1.1.357), hors écran
[chargeur] données gros-boutistes (Mac) (ordre des octets détecté sur fix)
level checksum doesn't match with fix checksum !!!
```

`run.sh` règle tout ce qu'un lancement sans surveillance demande :

* `SDL_VIDEO_DRIVER=dummy` : pas de fenêtre. Vulkan rend alors **hors écran** (« hors écran » dans la
  première ligne) : les images existent, on peut les capturer (leçon 8), personne ne les voit ;
* `SDL_AUDIO_DRIVER=dummy` : aucun son sur les haut-parleurs, même avec le dorsal SDL3 ;
* `R3_DATA_DIR` : les données Mac de `/Volumes/r3env` ;
* `R3_USER_DIR` : où le jeu range sauvegardes et options. Donne toujours le tien : par défaut ce serait
  `$R3_NATIVE_OUT/user`, que la prochaine compilation effacerait ;
* le journal est coupé à 20 Mo, et le processus est **toujours tué** à la fin du délai (`kill -9`) : « arrêté
  après 40 s ». Si le jeu s'arrête de lui-même, la ligne devient « terminé ».

Les trois lignes du jeu :

* `[vulkan] … hors écran` : le dorsal de rendu a trouvé un périphérique Vulkan (ici par MoltenVK) ;
* `[chargeur] données gros-boutistes (Mac)` : le **chargeur natif** (`port/loader/`) a reconnu l'ordre des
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
grep -m1 '^\[vulkan\] image' $T/run2.log
```

Les variables passées **après** le nom du journal vont au jeu seul (`env "$@"` dans `run.sh`) : c'est la façon
de les donner sans les laisser traîner dans ton shell.

## Vérifier

Le premier relevé du dorsal ressemble à ceci :

```
[vulkan] image 600 : 780.6 images/s, dorsal 0.03 ms/image (dessins 0.00, présentation 0.03), GPU 0.13 ms/image, 1.0 passes/image (1.0 effacées au chargement), 598 dessins, 1 pipelines (9 ms, au plus 9.3), 20 envois de texture
```

Un dessin par image, une seule pipeline, des centaines d'images par seconde : ce n'est pas le jeu, c'est le
**film** qui passe par la couche de rendu (une texture envoyée, un quad dessiné). Le jeu, lui, dessine des
milliers de primitives par image et plafonne à 60 images par seconde. Plus bas dans le même journal :

```
[d3d] ==== relevé à l'image 60 ====
```

Deux compteurs d'images différents : `[vulkan] image N` compte **tout** ce que le dorsal présente, films
compris ; `[d3d] image N` ne compte que les images du **jeu** (les `Present` de Direct3D). Les captures de la
leçon 8 suivent le second. Garde cette distinction en tête : c'est le premier piège du cours.

À partir de la leçon 4, on ajoutera souvent `R3_NO_VIDEO=1` : les films sont tenus pour joués, comme si
chacun avait été passé d'une touche, et l'écran-titre arrive plus tôt.

## Défaire

Rien à défaire dans le dépôt :

```
git status --short
```

ne doit rien montrer d'autre que ce qui y était avant toi (au moment de la rédaction, les dossiers `book/` et
`manual/`, écrits en parallèle). Le dossier `$T/user` est resté vide : le jeu n'y écrit qu'en sauvegardant ou
en enregistrant ses options, ce que personne n'a demandé.
