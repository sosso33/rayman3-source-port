# 11. Le portage

*[English version](en/11-le-portage.md)*

← [Sommaire](README.md) · précédent : [Entrées, options et fenêtre](10-entrees-options-fenetre.md) · suivant : [Les preuves](12-les-preuves.md)

---

## En bref

Le portage natif fait tourner le code de référence, celui qui a été vérifié contre l'original, sur une machine
actuelle en 64 bits. Il repose sur une règle simple : **une interface abstraite par service, et un dorsal par
plate-forme**. Les fils et le temps, la fenêtre et les entrées, le rendu, le son, les vidéos ont chacun leur
interface ; seul le dorsal correspondant parle à une bibliothèque du système. Aujourd'hui, les dorsals sont POSIX,
SDL3, Vulkan et FFmpeg sur ordinateur, ceux de la PS Vita, et des dorsals « vides » pour les essais.

Au-dessus de ces interfaces, le portage **imite ce que le jeu croit avoir autour de lui** : Windows (fenêtres, fils,
fichiers, réglages), DirectInput 8, Direct3D 8, le moteur de son d'Ubisoft et les classes C++ du portage Mac. Le jeu
garde ainsi son propre code de démarrage, d'affichage et d'entrées, inchangé.

Le passage en 64 bits a été la plus grosse part du travail. Le code de l'original suppose partout qu'un pointeur tient
dans 4 octets : dans les données des niveaux, dans les nœuds de l'IA, dans des tailles écrites en dur, dans des vues
partielles de structures. Le projet a corrigé ces endroits sans jamais changer le code machine PowerPC qu'en tire le
compilateur du banc, de sorte que les vérifications faites contre l'original restent valables. Puis il a joué, et
corrigé un à un les défauts qui n'apparaissaient qu'en jeu.

Le résultat, à la date de cet instantané, est un exécutable macOS pour processeur Apple qui démarre, joue les films, va
du menu aux premiers niveaux, sauvegarde et recharge, tient 60 images par seconde en 4K, et occupe 245 à 284 Mo de
mémoire en 1024 × 768 selon les mesures. La suite du jeu n'a été vérifiée qu'en chargeant des niveaux, Rayman immobile.

La même règle a été mise à l'épreuve par une deuxième machine, la **PS Vita** : une console de poche à processeur
32 bits, sans clavier ni fenêtre, avec sa propre bibliothèque graphique. Il a fallu écrire ses dorsals, et
n'apporter au jeu que quelques corrections. Il y tourne avec le son et les films ; l'essentiel du travail a ensuite
porté sur la vitesse.

## En détail

### La règle

Elle est écrite en tête de chaque interface :

| interface | dorsals | choix à la construction | ce que dit l'en-tête |
|---|---|---|---|
| `port/sys/r3_sys.h` | `posix`, `vita`, `win32` | `R3_SYS` | fils, verrous, conditions, attente, temps, fichiers ; « le reste du portage n'appelle JAMAIS pthreads » |
| `port/host/r3_host.h` | `sdl3`, `vita` | `R3_HOST` | fenêtre et entrées ; rien d'autre que le dorsal n'appelle SDL |
| `port/render/r3_render.h` | `null`, `vulkan`, `gxm` | `R3_RENDER` | aucun code hors d'un dorsal n'appelle une API graphique |
| `port/sound/r3_sound.h` | `null`, `sdl3` | `R3_SOUND` | aucun code hors d'un dorsal n'appelle une API audio |
| `port/video/r3_video.h` | `null`, `ffmpeg`, `avplayer` | `R3_VIDEO` | aucun code hors d'un dorsal n'appelle une bibliothèque de décodage |

Les parties communes réutilisables par un autre dorsal sont en C standard seulement : `port/sound/common/`,
`port/video/common/`, `port/render/common/` (zlib pour les PNG des captures, passes d'effets, fil de rendu) et le
chargeur `port/loader/`.

La règle n'est pas qu'esthétique : le dorsal de rendu par défaut est passé de null à Vulkan sans toucher au jeu, et le
portage Vita n'a demandé que de nouveaux dorsals et quelques corrections. Le son se construit avec le dorsal SDL3, par
défaut dans `tools/native/build.sh` depuis le 2026-12-23, ou null. Les deux gardent le même contrat, et
`tools/native/run.sh` met SDL en pilote audio « dummy » par défaut pour ne
rien jouer sur les haut-parleurs sans le demander (`docs/portage_natif.md`, « Son SDL3 branché »).

### Les couches

```mermaid
flowchart TD
    G[code de référence src/ compilé en 64 bits] --> C[colle port/glue/ : compilée avec les en-têtes du jeu]
    G --> W[émulation Win32 : port/win32_*.c, port/r3_path.c]
    G --> X[classes C++ du portage Mac en C : port/cpp_classes.c, port/cpp_files.c]
    C --> D3D[faux Direct3D 8 : d3d8.c] --> R[r3_render.h] --> RV[vulkan ou gxm]
    C --> SND[usnd vu par le jeu : snd.c] --> S[r3_sound.h] --> SS[sdl3]
    C --> Z[zones : r3_zones.c] --> L[port/loader/]
    W --> DI[DirectInput 8 : dinput8.c] --> H[r3_host.h] --> HS[sdl3 ou vita]
    W --> SY[r3_sys.h] --> SP[posix ou vita]
    X --> V[r3_video.h] --> VF[ffmpeg ou avplayer]
```

* **La colle** (`port/glue/`) est compilée comme `src/`, avec les en-têtes du jeu, sous `R3_NATIVE` : elle peut lire
  les structures du jeu. Elle porte le démarrage (`r3_glue.c`), le faux Direct3D (`d3d8.c`), usnd vu par le jeu
  (`snd.c`), les zones du chargeur (`r3_zones.c`), des accesseurs écrits avec leur vrai type (`r3_accessors.c`), les
  textures remplaçantes (`r3_texpack.c`), l'étalonnage de la Xbox (`r3_xbox_grading.c`) et les traces de mise au point.
* **L'émulation Win32** (`port/win32_sync.c`, `win32_files.c`, `win32_window.c`, `win32_config.c`, `r3_path.c`) et
  DirectInput (`port/dinput8.c`) ne voient pas les structures du jeu et n'appellent que les interfaces.
* **Les classes C++ du portage Mac** réécrites en C : `CString` (représentation `std::wstring`), `CMacGame` (une table de
  méthodes dont le jeu n'appelle que deux entrées), `CFile`, `CMacFilePath`, `CQuickTimeUtilities::PlayMovie`,
  `CMemBuffer`, services MacDoze et Toolbox (`port/cpp_classes.c`, `port/cpp_files.c`).
* **Les services** `R3_…` (`port/r3_services.c`) : opérateurs `new`/`delete`, `R3_MemMove`, `CByteSwap` (rien à faire
  sur un hôte petit-boutiste avec des fichiers petit-boutistes), `R3_Unlink`, et **`rand`/`srand` de la bibliothèque
  MSL** (générateur linéaire, graine 1) : le jeu dépend de la suite exacte, la bibliothèque C de l'hôte ne doit pas les
  fournir (`docs/portage_natif.md`, « Déjà écrit »).
* **Les bibliothèques d'images** : le jeu est lié à la vraie libpng et à la vraie libjpeg. `png_check_sig` n'existe plus
  (prendre `png_sig_cmp`) ; le jeu appelle `jpeg_CreateCompress` avec la taille de structure 32 bits de l'original, d'où
  un relais ; la source et la destination sur un fichier du jeu sont dans `port/glue/jpeg.c` (même document).

En natif, `src/platform/r3_port.h` renomme les fonctions de fichiers du jeu en `R3_fopen`… : la bibliothèque C de
l'hôte reste intacte pour libpng et les autres. Les noms décorés des classes C++ ne servent qu'au banc ; en natif,
`port/` définit le nom lisible (même document).

### Du squelette à l'exécutable

La progression, d'après `docs/decompilation.md` et `docs/portage_natif.md` (« Squelette natif ») :

| date | étape | symboles manquants à l'édition de liens |
|---|---|---|
| 2026-12-09 | squelette : les 238 fichiers de `src/` compilent pour arm64 ; 31 tailles figées en 32 bits neutralisées pour le squelette seulement | 1 552 |
| 2026-12-09 | vague 11 : globales générées, 79 fonctions de logique jamais écrites | 248 |
| 2026-12-09 | vague 12 : 36 fonctions, début de `port/` | 229 |
| 2026-12-09 | vague 13 : couche système, fichiers, `.ini`, classes C++ | 117 |
| 2026-12-09 | vague 14 : dernières fonctions du jeu, fenêtre et entrées SDL3, Direct3D 8 émulé, usnd | **0** |
| 2026-12-09 | vague 16 : `WinMain` ; l'exécutable démarre, crée Direct3D et s'arrête au chargement du fixe | — |
| 2026-12-10 | vagues 17 à 20 : chargeur natif branché, boucle de jeu | — |
| 2026-12-10 et 11 | Vulkan, son SDL3, premières parties, vidéos | — |
| 2026-12-12 | le jeu se lance aussi sur une installation PC | — |
| 2026-12-13 | PS Vita : couche système, rendu GXM, hôte, son, films, premières parties sur la console | — |
| 2026-12-13 à 16 | fil de rendu, packs de données, effets de la Xbox en option (chapitre 8) | — |
| 2026-12-23 | construction depuis un clone neuf, `build.sh` et `run.sh` à la racine | — |

Les **globales** de l'original (1 218 manquaient au squelette ; 214 seulement ont une valeur initiale non nulle) sont
définies avec leurs valeurs initiales dans des blocs `#ifdef R3_NATIVE` en fin de fichier, générés par
`tools/native/gen_globals.py`. Les fonctions de même code sont reliées par des alias, dont la liste est suivie dans
`tools/native/aliases.txt` (produite par `gen_aliases.py`), mais des alias faux sont apparus en natif (même
code PowerPC, structures différentes) : `gen_aliases.py` « devra se limiter aux fonctions sans accès mémoire »
(`docs/portage_natif.md`, « Vague 20 »).

### La passe 64 bits

**L'inventaire** (2026-12-08, sur 95 000 lignes de `src/`, `docs/portage_natif.md`, « Établi ») :

* l'ordre des octets ne pose presque aucun problème au code : il lit des champs, pas des octets d'un mot ;
* la disposition : les 477 `R3_CHECK_OFFSET` tiennent sur i386 et armv7 ; seule la taille des pointeurs change la
  disposition ; en 64 bits, 372 vérifications échouent sur 131 structures ;
* 226 conversions pointeur ↔ entier, 90 % dans l'IA (chapitre 4) ;
* une vingtaine de tailles et décalages en dur ;
* l'arithmétique modulo 2³² imitée par fidélité ;
* l'ABI : `long` (correct en LP64 ; 32 bits sous Windows x64, où les derniers cas ont été corrigés le 2026-12-23), `char` simple (le banc compile pour une cible où il est non
  signé, alors qu'arm64 Apple et x86 l'ont signé), `libm` (résultats différents de la MSL au dernier bit), lectures de
  l'exécutable par le code de protection, à neutraliser.

**La passe** (vague 15, 2026-12-09) : 237 → 6 problèmes 64 bits, **assembleur PowerPC identique pour les 3 612
fonctions**, vérifié par `tools/native/asmdiff.py` ; types `R3_uintptr_t` / `R3_intptr_t` (même code en 32 bits) ;
gestionnaires de mémoire à mot de la taille d'un pointeur ; unions entier/pointeur de l'IA
(`docs/decompilation.md`). `asmdiff` est depuis le garde-fou de chaque passe de portage.

**Les défauts trouvés en jouant** se rangent en quelques familles, toutes corrigées « assembleur PowerPC inchangé »
(`docs/portage_natif.md`, « Vague 20 » et « Premières parties jouées ») :

| famille | exemples (chapitre) |
|---|---|
| vues partielles aux décalages 32 bits | secteur de l'IA, plan lointain (5) ; liste des cinématiques (2, 7) ; objets AGO3 (6) ; graphe des points de passage (4) |
| tailles en dur | copies des blocs des « always » (6) ; élément de sauvegarde (3) ; allocation d'une fenêtre de rendu (2) |
| globales trop petites | table des obstacles statiques (5) ; pages du menu (7) ; objets de niveau |
| deux globales pour une adresse | options du jeu (10) ; micros (non corrigé) |
| nuls de 4 octets dans des pointeurs | paramètres de l'IA (4) |
| comparaisons à −1 | matériau de collision absent (5) |
| tableaux de pointeurs à 4 octets | plus court chemin des graphes (5) |
| tables de méthodes incomplètes | AGO3, feu (6) |
| entiers de 32 bits porteurs de pointeurs | événements sonores, objets sonores (9) |

À cela s'ajoutent de **vraies erreurs de décompilation**, présentes aussi en 32 bits, que seul le jeu a révélées
(chapitre 4), et qui ont, elles, changé l'assembleur de la fonction corrigée.

### La construction

`./build.sh` à la racine vérifie les dépendances puis appelle `tools/native/build.sh` (macOS) ou, avec `vita`,
`tools/native/build_vita.sh` ; `./run.sh` lance le jeu sur un dossier de données. Les fichiers sont compilés en
parallèle (`JOBS`), et rien d'autre que le dépôt et les paquets n'est nécessaire (en-têtes de ces scripts).

`tools/native/build.sh` compile en `-O2` par défaut (`R3_OPT=-O0` pour le débogage), avec des garde-fous pour un code
décompilé : `-fno-strict-aliasing` (vues et mots relus sous d'autres types), `-fwrapv` (débordement signé comme sur
PowerPC), `-fno-delete-null-pointer-checks`, `-ffp-contract=off` (les FMA de l'original sont explicites) (même script ;
`docs/portage_natif.md`). Ce sont les règles du code de référence, valables pour tous les compilateurs
(`docs/decompilation.md`, « Code recompilé »).

Une construction ordinaire ne modifie jamais `src/`. Régénérer les alias et les globales manquantes demande l'exécutable
d'origine et se fait sur demande, avec `R3_REGEN=1` ; avant le 2026-12-23, un échec de l'édition de liens suffisait à
le déclencher, et pouvait vider des blocs générés (`docs/portage_natif.md`, « Outil »).

### Le portage PS Vita

`docs/portage_natif.md` (« Portage Vita : premiers pas », « Le jeu sur Vita ») ; le rendu est au chapitre 8, les
commandes au chapitre 10, le son au chapitre 9.

**Ce que le 32 bits a simplifié, et ce qu'il a caché.** Sur ARMv7, les pointeurs ont la taille de l'original : les 279
fichiers de `src/` compilent avec toutes les vérifications de taille actives. Mais « même disposition » avait été pris
pour « rien à traduire » : des structures étaient lues en place avec les pointeurs du fichier (textes de menu nuls,
liste des familles parcourue avec un type aberrant). Le banc des 62 zones ne le voyait pas, sa référence ayant le même
trou. Sur 32 bits, toute structure qui contient un pointeur est désormais recopiée et traduite, et les mots relogés
restants reçoivent leur adresse.

**Les dorsals.**

* **système** (`port/sys/vita/`) : fils et verrous du noyau de la console, fichiers avec un tampon de lecture de 64 Ko.
  Un même banc de 77 vérifications (`tools/native/systest.c`) passe sans échec sur macOS et sous l'émulateur Vita3K ;
  il a trouvé au passage un défaut du dorsal POSIX ;
* **films** (`port/video/avplayer/`) : le décodeur matériel de la console, avec des films convertis d'avance en H.264
  Baseline et un son Ogg à part (`tools/video/convert_films.sh`) ; le processeur graphique lit l'image sur place ;
* **mémoire** : tas de 192 Mo, avec le mode de mémoire étendue de la console, sans lequel la bibliothèque graphique ne
  démarrait pas.

**Un défaut du code révélé par un autre compilateur.** Une liste déclarée à un seul élément, mais plus longue en
réalité, était parcourue en entier par Clang et réduite à son premier élément par GCC : au changement de niveau, la
caméra était détruite. Taille réelle rétablie, et l'optimisation en cause coupée pour toute la construction Vita.

**L'émulateur ne remplace pas la console.** Vita3K a servi à presque tout, mais il ne borne pas la mémoire, ne relit pas
l'image, et tolère des accès et des films que la console refuse : la mémoire insuffisante au démarrage, les films qui
ne partaient pas et les gels dus au journal n'ont paru que sur la vraie machine.

**La vitesse.** Au banc Wood_10 (`R3_BENCH` rejoue le même passage), image médiane sur la console
(`docs/portage_natif.md`, « Fluidité sur Vita » et « Fil de rendu ») :

| étape | ms par image |
|---|---|
| construction `-O2` | 23,81 |
| `-O3` | 23,45 |
| fil de rendu | 18,81 |
| `fmaf` et `sqrt` en ligne (test15) | 17,7 |
| son : données des voix finies effacées une fois (test18) | 16,4 |

L'avant-dernière ligne vient des 1 978 opérations « multiplier puis ajouter » du PowerPC, que le processeur de la
console n'a pas : chacune était un appel de bibliothèque. Le même calcul est fait en ligne, à l'identique. Une
régression du cache de tampons, trouvée en route puis corrigée, est racontée au chapitre 8.

**Les données.** `tools/pack/r3pack.py --profil=vita` prépare un dossier complet : niveaux dans l'ordre d'octets de la
console, films convertis, réglages de la Xbox (`docs/pack_vita.md`).

### Les packs de données

Un pack est un dossier de données assemblé par `tools/pack/r3pack.py` à partir des copies de l'utilisateur (Mac, PC,
Xbox 2003, version HD, textures d'un mod), jamais versé au dépôt (`docs/packs.md`). Ses profils : fidèle, restauré
(réglages, films et textures plus fines de la Xbox), remaster (textures et films HD d'abord), vita. Il peut convertir
les niveaux d'un ordre d'octets à l'autre, avec trois contrôles : les 59 niveaux du pack Vita y passent sans erreur
(`docs/pack_vita.md`).

Le jeu de niveaux de la version HD se convertit aussi (59 niveaux, relus sans erreur), mais reste **expérimental** :
textes illisibles, ombre des personnages absente. `docs/hd_niveaux.md` conclut à un gain faible, 92 % des comportements
d'IA étant identiques, collision et géométrie ne changeant nettement que dans cinq
niveaux, et recommande de ne pas y investir pour l'instant.

### La mémoire

Empreinte physique dans Wood_10, 1024 × 768 : **446 → 245 Mo** (`docs/portage_natif.md`, « Mémoire », 2026-12-11). Les
configurations Mac conseillaient 128 à 256 Mo de mémoire centrale et 16 Mo de mémoire vidéo.

Répartition après : 89 Mo d'images et de mémoire privée du GPU, 46 Mo de mémoire partagée avec le GPU (dont 38 Mo
d'anneaux), 98 Mo de `malloc` (jeu, chargeur, copies des textures), le reste en code et données des bibliothèques.
Autres niveaux : Knaar_70 224 Mo, Intro_15 238 Mo, Sea_10 273 Mo. Côté jeu, les blocs du moteur gardent les tailles de
l'original (bloc binaire de 18 Mo, temporaires du fixe et du niveau…), et les zones traduites en 64 bits pèsent environ
28 Mo ; le son ne pèse presque rien (lecture en continu).

**Mesurer** : l'allocateur de macOS rend les pages libérées quand il veut ; selon l'instant, la même mesure donne 245 ou
320 Mo dans Wood_10. La part du jeu se lit dans la mémoire vivante (`vmmap --summary`, colonne ALLOCATED) ; la part du
GPU est stable.

**Deuxième passe** (2026-12-13, avec le profileur ; `docs/portage_natif.md`, « Mémoire, deuxième passe ») : 284 Mo en
1024 × 768 et 331 à 335 Mo en 3024 × 1964, après réduction de moitié des anneaux du GPU et création à la demande des
copies de l'image. Environ 52 Mo sont un coût fixe de MoltenVK et du pilote Metal. Pas de fuite sur deux minutes. Ces
284 Mo ne se comparent pas aux 245 de la première passe : la mesure varie de 245 à 320 Mo selon l'instant.

**Budget de la Vita**, mesuré sur macOS avec ses réglages, sur sept niveaux : au plus 124 Mo de tas pendant un
chargement et 55 Mo côté GPU, pour environ 365 Mo de mémoire principale et 128 Mo de mémoire vidéo (« Budget mémoire
pour la Vita »).

Pistes restantes : les blocs du moteur réservent 36,4 Mo et en utilisent 15 à 17,5 ; seules les pages touchées comptent
sous macOS, les réduire n'y gagnerait que de l'espace d'adressage. Les petits blocs (45 Mo) restent à regarder ; le
surcoût des données 64 bits n'est pas mesuré.

### Les performances, en un mot

Le processeur reste sous environ 1,3 ms par image sur un M3 ; le coût est au GPU et a été divisé par plusieurs fois par
la spécialisation des nuanceurs (chapitre 8). Sur la Vita, c'est l'inverse : le processeur limite. Pour d'autres
machines modestes (GPU mobiles, Raspberry Pi 5), le document propose un rendu interne à résolution réduite et des
textures compressées (`docs/portage_natif.md`, « Pistes d'optimisation ») ; elles n'ont pas été essayées.

**Le profileur** (`port/r3_prof.c`, `R3_PROF=FICHIER.csv`) mesure chaque image par zones (moteur, IA, affichage, son…)
et la mémoire, et écrit un bilan. Ses points de mesure dans `src/` sont vides hors du natif : assembleur PowerPC
inchangé. C'est lui qui a montré que des sommeils trop longs de macOS tenaient le jeu à 54 images par seconde au lieu de
60, corrigé depuis (même document, « Profileur intégré »).

### Les plates-formes

Construites et jouées : **macOS sur processeur Apple (arm64)** et **PS Vita (ARMv7)**. Les tables du chargeur sont
générées pour arm64, x86_64 et ARMv7 (`port/loader/r3_loader_tables_*.c`) ; la construction x86_64 pour macOS
n'a pas été essayée (en-tête de `tools/native/build.sh`) ; `tools/check64.py` compile `src/` pour x86_64, arm64 et i386
(`docs/decompilation.md`). Le dorsal POSIX vise aussi Linux et BSD (en-tête de `port/sys/r3_sys.h`).

**Mac Intel** (x86_64) est expérimental aussi : `./build.sh macos-intel`, sans changement du code. Essayé sous Rosetta
seulement ; dans Wood_10 et Intro_15, la même suite de touches donne les mêmes traces que sur Apple Silicon
(`docs/portage_natif.md`, « Mac Intel »).

**Windows x64** est expérimental : construit depuis macOS par `./build.sh windows` (mingw-w64), essayé sous Wine
seulement, films sautés. Le premier essai a montré un défaut instructif : Rayman restait bloqué après un pas ou en chute
après un saut. La fonction « l'animation est-elle finie ? » renvoie un octet, et une déclaration en attendait quatre. Le
PowerPC et l'ARM remplissent le reste de zéros ; le x86-64 y laisse n'importe quoi, et l'IA lisait une réponse au hasard.
55 fonctions étaient dans ce cas ; `tools/native/check_signatures.py` les recherche. Une fois corrigées, la même suite de
touches donne dans Wood_10 des traces identiques sur les deux systèmes (`docs/portage_natif.md`, « Windows x64 »).

### Ce que le portage ne fait pas, par décision

* **usnd n'est pas décompilé** : interface seule (chapitre 9).
* **Le code de référence n'est pas « amélioré »** : les bugs de l'original restent, à de rares exceptions propres au natif
  (stick droit, chapitre 10) ; un portage qui voudrait les corriger
  le ferait en dehors, ou derrière une option (`docs/bugs_originaux.md`, « Pour un portage »).
* **Rien de propriétaire dans le dépôt** : ni nuanceurs HD, ni exécutables, ni données (`docs/shaders_hd.md`,
  `docs/hd_xbox360.md`).
* **Rien d'ajouté sans le demander** : les effets de la Xbox sont des options éteintes par défaut, les textures plus fines
  viennent d'un pack. Les autres améliorations visibles (sons HD, ombres de la version HD, anticrénelage, filtrage
  anisotrope) sont étudiées et **non faites** (`docs/plan_ameliorations.md` §6 ; `docs/son_hd.md` §6).

## Où ça vit

| | |
|---|---|
| les interfaces | `port/sys/r3_sys.h`, `port/host/r3_host.h`, `port/render/r3_render.h`, `port/sound/r3_sound.h`, `port/video/r3_video.h`, `port/loader/r3_loader.h` |
| les dorsals | `port/sys/{posix,vita,win32}/`, `port/host/{sdl3,vita}/`, `port/render/{null,vulkan,gxm}/`, `port/sound/{null,sdl3}/`, `port/video/{null,ffmpeg,avplayer}/` |
| la colle | `port/glue/` |
| l'émulation Win32, DirectInput, classes C++ | `port/win32_*.c`, `port/r3_path.c`, `port/dinput8.c`, `port/cpp_classes.c`, `port/cpp_files.c`, `port/r3_services.c` |
| la construction | `build.sh` et `run.sh` à la racine ; dans `tools/native/` : `build.sh`, `run.sh`, `build_vita.sh`, `build_sdl3_vita.sh`, `aliases.txt`, `gen_globals.py`, `gen_aliases.py`, `gen_macstr.py`, `inventory.py`, `asmdiff.py` |
| les bancs du portage | `tools/native/systest.c`, `tools/native/rentest.c`, `tools/native/vita3k_jeu.sh` |
| les packs et films | `tools/pack/`, `tools/video/convert_films.sh` |
| le profileur | `port/r3_prof.c`, `port/r3_prof.h` |
| le contrôle 64 bits | `tools/check64.py`, `tools/check64_base.txt` |
| le côté jeu du natif | `src/platform/r3_port.h` (section `R3_NATIVE`), `src/platform/r3_base.h`, blocs `#ifdef R3_NATIVE` de `src/` |
| les constats | `docs/portage_natif.md` en entier, `docs/packs.md`, `docs/pack_vita.md`, `docs/hd_niveaux.md`, `docs/plan_ameliorations.md` |

## Ce qui n'est pas établi

* **Le jeu réel au-delà des premiers niveaux** n'est pas couvert : dix niveaux chargés directement, 35 s chacun, Rayman
  immobile (`docs/portage_natif.md`, « Risques »).
* **`char` signé ou non** : les deux constructions passent `-funsigned-char`, la sémantique vérifiée au banc ; elle reste
  « à confirmer contre le comportement de CodeWarrior » (`docs/portage_natif.md`, « Établi »).
* **La bibliothèque mathématique** : environ 100 appels à `sin`, `cos`, `atan2`, `pow`… donnent des résultats différents
  de la MSL au dernier bit ; la décision d'une bibliothèque commune n'est pas prise (`docs/decompilation.md`, MTH ;
  `docs/portage_natif.md`).
* **Deux globales pour une adresse** restent pour les micros (`GAM_g_p_stMicroInfo` et `GAM_g_stMicroList`) : une fonction
  déréférencerait un pointeur nul (`docs/portage_natif.md`, « Sauvegardes jamais écrites »).
* **Débordements ASan listés à la vague 20** (copie de 128 octets dans `GLD_bCreateViewport`, `fn_vInitSoundStruct`,
  `fn_vInitDeadLoop`, entrées souris) : leur état actuel n'est pas repris par les sections suivantes.
* **Windows** : jamais essayé sur un vrai PC ; son, manette, films et autres niveaux non vérifiés
  (`docs/portage_natif.md`, « Windows x64 »).
* **La Vita n'est mesurée qu'au banc Wood_10** depuis les dernières corrections ; les autres niveaux ne le sont que sous
  Vita3K, dont les temps « ne disent rien de la console ».
* **Aucune autre plate-forme** que macOS arm64 et la PS Vita n'a été jouée dans les sources lues.
