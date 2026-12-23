# rayman3-source-port

*[English version](README.md)*

Un **source port** (portage à partir du code source) de *Rayman 3: Hoodlum Havoc* (Ubisoft, 2003), fondé sur une
**décompilation fonctionnelle** du moteur du jeu : du C lisible, vérifié fonction par fonction contre
l'exécutable Mac d'origine, puis porté sur des systèmes modernes. Il tourne sur macOS (Apple Silicon) et PS Vita ;
les versions Mac Intel et Windows sont expérimentales.

> **Ce n'est pas une recompilation statique.** Aucun code machine n'est traduit automatiquement et rien n'est émulé : le
> jeu est réécrit en C, avec des fonctions nommées, des structures typées et des commentaires, et compilé comme n'importe
> quel programme. Ce n'est pas non plus une décompilation *matching* : le but est un comportement identique, pas un
> binaire identique.

> **Usage de l'IA.** Ce projet a été réalisé avec un recours important à l'IA générative. Le C décompilé, le portage, les
> outils, la documentation et la traduction anglaise des commentaires ont été en grande partie écrits par Claude
> (Anthropic), sous la direction de l'auteur du projet ; tous les commits jusqu'à la première version publique sont
> cosignés par Claude. C'est pourquoi la comparaison automatique avec le programme d'origine tient une si grande place. Ce
> que ces essais ne couvrent pas (le portage lui-même, les rôles de fonctions marqués « supposé », les explications de la
> documentation) peut contenir des erreurs : à vérifier avant de s'y fier.

**Aucune donnée du jeu n'est fournie.** Il faut votre propre copie du jeu (version PC ou Mac).

## État

| | |
|---|---|
| Code du jeu | environ 3 700 des 6 800 fonctions du binaire principal d'origine sont écrites en C ; le reste est surtout fait de bibliothèques, de code mort et de couches système remplacées par le portage |
| Vérifié contre l'original | environ 2 950 fonctions donnent un résultat identique au bit près sur le banc d'essai |
| macOS (arm64) | jouable : 3D, son, musique, films, sauvegardes, 60 images/s |
| macOS (Intel) | expérimental : même comportement que la version arm64 dans deux niveaux, sous Rosetta ; films sautés par défaut, pas essayé sur un vrai Mac Intel |
| PS Vita | jouable : rendu GXM natif, films décodés par le matériel |
| Windows (x64) | expérimental : compilé depuis macOS, tourne sous Wine (CrossOver) ; films sautés, pas essayé sur un vrai PC |
| Pas encore essayé | les boss, les niveaux bonus, l'album photo et les mondes après les premiers n'ont pas été joués en entier |

Les documents distinguent ce qui est prouvé de ce qui est seulement supposé : voir [`docs/`](docs/README.md).

## Démarrage rapide (macOS)

Il faut un Mac Apple Silicon, [Homebrew](https://brew.sh) et les données de votre copie du jeu.

```sh
./build.sh deps --install          # llvm, SDL3, Vulkan (MoltenVK), FFmpeg, libpng, jpeg-turbo, shaderc
./build.sh                         # une dizaine de secondes -> build/macos/r3
./run.sh "/chemin/vers/Rayman 3"   # dossier qui contient GAMEDATABIN
```

**Quel dossier ?**

- version PC : le dossier d'installation, celui qui contient `Gamedatabin` et `videos` ;
- version Mac : le dossier `Data` de l'installation, celui qui contient `GAMEDATABIN` et `Videos`.

Les fichiers sont seulement lus, jamais modifiés ni convertis. L'ordre des octets (PC ou Mac) est détecté
automatiquement.

## Mac Intel (expérimental)

Se compile depuis un Mac Apple Silicon ou Intel, avec `brew install cmake ninja` en plus des dépendances ci-dessus. Le
script télécharge SDL3 et MoltenVK et compile libpng et libjpeg-turbo la première fois.

```sh
./build.sh macos-intel             # -> build/macos-intel/r3, libSDL3.dylib et libMoltenVK.dylib
R3_EXE=build/macos-intel/r3 ./run.sh "/chemin/vers/Rayman 3"
```

Les trois fichiers peuvent être copiés ensemble sur un autre Mac : il faut macOS 12 ou plus récent, et rien de Homebrew.
Le programme n'est pas notarié : macOS peut le bloquer s'il a été téléchargé. Les films sont sautés, sauf construction
avec un FFmpeg x86_64 (en-tête de `tools/native/build_macos_intel.sh`).

## PS Vita

Il faut [vitasdk](https://vitasdk.org) avec zlib, libpng et libjpeg-turbo (`vdpm`), CMake et Ninja. SDL3 est téléchargée et
construite par le script.

```sh
./build.sh vita                    # -> build/vita/rayman3.vpk
```

1. Installer `rayman3.vpk` sur la console.
2. Copier les données du jeu dans `ux0:data/rayman3` (`ux0:data/rayman3/GAMEDATABIN` doit exister).
3. Le compilateur de nuanceurs `libshacccg.suprx`, extrait de votre console, doit être dans `ur0:data/`.
4. Les films doivent être convertis : `tools/video/convert_films.sh`. Le profil `vita` de `tools/pack/r3pack.py` prépare
   un dossier de données complet ([`docs/pack_vita.md`](docs/pack_vita.md)).

## Windows (expérimental)

Compilé depuis macOS avec `brew install mingw-w64 cmake ninja`, en plus des dépendances de macOS. Le script télécharge
SDL3 et compile zlib, libpng et libjpeg-turbo la première fois.

```sh
./build.sh windows                 # -> build/windows/r3.exe et SDL3.dll
```

Copier les deux fichiers dans le dossier d'une installation PC (ou définir `R3_DATA_DIR`), puis lancer `r3.exe`. Il faut
Windows 10 1903 ou plus récent, un pilote Vulkan et un processeur avec FMA (depuis 2013). Réglages et sauvegardes sont dans
`%APPDATA%\Rayman3`. Les films sont sautés, sauf construction avec un FFmpeg pour Windows (en-tête de
`tools/native/build_windows.sh`).

## Réglages

`./run.sh --help` donne toutes les options. L'aide et les messages pour le joueur sont en français si le système l'est, en
anglais sinon (`R3_LANG=fr` ou `R3_LANG=en` impose le choix) ; les journaux sont en anglais. Les réglages sont dans
`Rayman3Port.ini`, créé au premier lancement dans `~/Library/Application Support/Rayman3/Preferences/` ; les sauvegardes sont dans le même dossier `Rayman3`. Pour un seul
lancement :

```sh
./run.sh "/chemin/vers/Rayman 3" --set FullScreen=1 --set Width=1920 --set Height=1080
```

| Réglage | Effet |
|---|---|
| `Width`, `Height`, `FullScreen` | résolution et plein écran (aussi Option+Entrée en jeu) |
| `MaxFPS` | limite d'images par seconde (60) |
| `Stretch2D` | 0 : menus et compteurs gardés en 4:3 sur écran large ; 1 : étirés comme à l'origine |
| `LanguageCode` | langue des textes (00 anglais, 01 français…) ; voix : variable d'environnement `R3_SOUND_LANG` |
| `XboxGrading`, `XboxGlow`, `XboxScreenFx`, `XboxLensDrops`, `XboxMirrorBlur` | effets facultatifs de la version Xbox de 2003, désactivés par défaut (voir plus bas) |
| `TexturePack` | textures HD d'un pack de données (voir plus bas) |

Touches par défaut : flèches pour se déplacer, C pour sauter (maintenu en l'air : vol plané), Espace pour frapper, Ctrl
pour viser, X pour observer, W pour la roulade, Échap pour le menu. Elles se changent dans les options du jeu.

## Effets Xbox et textures HD

Les deux sont facultatifs et demandent des fichiers absents de ce dépôt : il faut utiliser ses propres copies.

**Effets Xbox.** La version Xbox de 2003 avait des couleurs plus riches et des effets absents sur PC et Mac. Le portage les
reproduit :

| Réglage | Effet | Fichiers Xbox nécessaires |
|---|---|---|
| `XboxGrading` | éclairage plus saturé et plus contrasté | en partie : sans eux, pas de teinte propre à chaque niveau |
| `XboxGlow` | halo autour des objets lumineux (lums, flammes) | **oui** : aucun effet sans eux |
| `XboxScreenFx` | contours et désaturation à la libération des cages | non |
| `XboxMirrorBlur` | reflets légèrement flous | non |
| `XboxLensDrops` | gouttes sur l'objectif sous la pluie (coupées de la version Xbox vendue) | non |

Les fichiers nécessaires sont les `.spc`, de petits fichiers de réglages, un par niveau. `XboxDataDir` indique le dossier
d'une version Xbox extraite (celui qui contient `gamedatabin`) ; il est seulement lu :

```sh
./run.sh "/chemin/vers/Rayman 3" --set XboxGrading=1 --set XboxGlow=1 --set XboxScreenFx=1 --set XboxMirrorBlur=1 \
    --set XboxLensDrops=1 --set XboxDataDir="/chemin/vers/xbox/extracted"
```

![Sans et avec les effets Xbox, dans Intro_10, Intro_15 et Wood_10](docs/images/effets_xbox.jpg)

**Textures HD.** Le portage peut remplacer les textures par de plus grandes, par exemple celles du pack d'amateurs *Better
Rayman 3 HD* ou de *Rayman 3 HD*. Il faut d'abord les convertir en pack de données (Python 3 avec Pillow). Le
dossier `Data` de la version Mac sert de base au pack. Décrire ses copies dans un fichier `sources.json` ; toutes les
entrées sauf `mac` sont facultatives :

```json
{"mac": "/chemin/vers/Rayman 3/Data",
 "br3hd": "/chemin/vers/Better Rayman 3 HD/files/added_files",
 "hd_textures": "/chemin/vers/USRDIR/Gamedata/World/Graphics/TexturesDDS",
 "xbox": "/chemin/vers/xbox/extracted"}
```

```sh
python3 tools/pack/r3pack.py --sources=sources.json --profil=remaster --sortie=/chemin/vers/pack --liens
./run.sh /chemin/vers/pack
```

Pour chaque texture, l'outil prend la première source plus grande que l'original et de même dessin (*Better Rayman 3 HD*,
puis *Rayman 3 HD*, puis Xbox). Avec toutes les sources : environ 2 200 textures, 2,1 Go, 15 minutes. `--liens` crée des
liens vers les fichiers inchangés au lieu de les copier. Le pack active aussi les effets Xbox, sauf si `Rayman3Port.ini`
les règle déjà (c'est le cas dès qu'il est créé : les changer là ou avec `--set`). `--set TexturePack=0` remet les textures
d'origine. Détails : [`docs/packs.md`](docs/packs.md).

![Textures d'origine et textures HD, détails des mêmes niveaux](docs/images/textures_hd.jpg)

## Comment ça marche

La version Mac (PowerPC, 2003) sert de référence parce que son exécutable garde des milliers de noms de fonctions avec le
type de leurs paramètres, et décrit ses structures de données champ par champ.

1. Chaque fonction est lue dans l'original et réécrite en C dans `src/`.
2. Le banc d'essai exécute la fonction d'origine et la fonction réécrite dans un processeur PowerPC émulé, sur des entrées
   aléatoires et sur des instantanés de mémoire pris en jeu, et compare les résultats au bit près.
3. Le même C, compilé pour un système moderne, est relié à `port/`, qui remplace Windows, DirectX et la bibliothèque de son
   de l'époque.

| Dossier | Contenu |
|---|---|
| `src/` | le jeu : un dossier par module du moteur (IA, caméra, collisions, affichage…) |
| `port/` | le portage : fenêtre et entrées, rendus (Vulkan, GXM), son, films, chargeur de niveaux |
| `include/` | structures relevées dans l'exécutable d'origine (généré) |
| `tools/` | scripts de compilation, banc d'essai, analyse des données, packs de données |
| [`docs/`](docs/README.md) | constats : formats de fichiers, bugs de l'original, comparaison des versions, journal du portage |
| [`manual/`](manual/README.md) | manuel de référence |
| [`book/`](book/README.md) | livre à lire dans l'ordre |
| [`tutorial/`](tutorial/README.md) | cours pratique |

La documentation existe aussi en anglais, dans le sous-dossier `en/` de chacun de ces dossiers. En cas de désaccord, la
version française fait foi. **Les commentaires du code sont dans les deux langues** : le français d'abord, puis l'anglais après `EN:`.

## Contribuer

Compiler et lancer le jeu ne demande rien d'autre que ce dépôt. Le banc d'essai demande aussi l'exécutable Mac d'origine et
un environnement particulier qui ne peut pas être distribué : voir [`docs/decompilation.md`](docs/decompilation.md).

- `src/` reste fidèle à l'original, bugs compris ([liste](docs/bugs_originaux.md)) ; ce qui est propre au portage va sous
  `#ifdef R3_NATIVE` ou dans `port/`.
- Le commentaire avant chaque fonction commence par son adresse dans l'original (`/* 0x7fa00 : …`) : les outils s'en
  servent.
- Écrire les commentaires en français et en anglais, l'anglais après `EN:`.
- Les messages pour le joueur passent par `R3_TR("français", "English")` (`port/r3_lang.h`) ; journaux et traces en anglais
  seulement.
- Ne jamais ajouter au dépôt de données du jeu, de code d'origine ni de désassemblage.

## Mentions légales

Projet de fan, non officiel, sans lien avec Ubisoft et sans son approbation. *Rayman* et *Rayman 3: Hoodlum Havoc* sont des
marques d'Ubisoft Entertainment. Le jeu, ses données et le code d'origine appartiennent à leurs ayants droit ; le code de
`src/` en est dérivé.

**Aucune licence n'est encore choisie pour ce dépôt** : d'ici là, tous les droits sont réservés sur le portage, les outils
et la documentation. `port/third_party/stb_vorbis.c` est de Sean Barrett (domaine public ou MIT).
