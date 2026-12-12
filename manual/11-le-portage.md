# 11. Le portage

← [Sommaire](README.md) · précédent : [Entrées, options et fenêtre](10-entrees-options-fenetre.md) · suivant : [Les preuves](12-les-preuves.md)

---

## En bref

Le portage natif fait tourner le code de référence, celui qui a été vérifié contre l'original, sur une machine
actuelle en 64 bits. Il repose sur une règle simple : **une interface abstraite par service, et un dorsal par
plate-forme**. Les fils et le temps, la fenêtre et les entrées, le rendu, le son, les vidéos ont chacun leur
interface ; seul le dorsal correspondant parle à une bibliothèque du système. Aujourd'hui, les dorsals sont POSIX,
SDL3, Vulkan et FFmpeg, plus des dorsals « vides » pour les essais.

Au-dessus de ces interfaces, le portage **imite ce que le jeu croit avoir autour de lui** : Windows (fenêtres, fils,
fichiers, réglages), DirectInput 8, Direct3D 8, le moteur de son d'Ubisoft et les classes C++ du portage Mac. Le jeu
garde ainsi son propre code de démarrage, d'affichage et d'entrées, inchangé.

Le passage en 64 bits a été la plus grosse part du travail. Le code de l'original suppose partout qu'un pointeur tient
dans 4 octets : dans les données des niveaux, dans les nœuds de l'IA, dans des tailles écrites en dur, dans des vues
partielles de structures. Le projet a corrigé ces endroits sans jamais changer le code machine PowerPC qu'en tire le
compilateur du banc, de sorte que les vérifications faites contre l'original restent valables. Puis il a joué, et
corrigé un à un les défauts qui n'apparaissaient qu'en jeu.

Le résultat, à la date de cet instantané, est un exécutable macOS pour processeur Apple qui démarre, joue les films, va
du menu aux premiers niveaux, sauvegarde et recharge, tient 60 images par seconde en 4K, et occupe environ 245 Mo de
mémoire. La suite du jeu n'a été vérifiée qu'en chargeant des niveaux, Rayman immobile.

## En détail

### La règle

Elle est écrite en tête de chaque interface :

| interface | dorsals | choix à la construction | ce que dit l'en-tête |
|---|---|---|---|
| `port/sys/r3_sys.h` | `posix` | `R3_SYS` | fils, verrous, conditions, attente, temps ; « le reste du portage n'appelle JAMAIS pthreads » ; à venir : Windows et des consoles dont la création de fils passe par une API propriétaire (PS Vita cité) |
| `port/host/r3_host.h` | `sdl3` | `R3_HOST` | fenêtre et entrées ; rien d'autre que le dorsal n'appelle SDL |
| `port/render/r3_render.h` | `null`, `vulkan` | `R3_RENDER` | aucun code hors d'un dorsal n'appelle une API graphique |
| `port/sound/r3_sound.h` | `null`, `sdl3` | `R3_SOUND` | aucun code hors d'un dorsal n'appelle une API audio |
| `port/video/r3_video.h` | `null`, `ffmpeg` | `R3_VIDEO` | aucun code hors d'un dorsal n'appelle une bibliothèque de décodage |

Les parties communes réutilisables par un autre dorsal sont en C standard seulement : `port/sound/common/`,
`port/video/common/`, `port/render/common/` (zlib seule, pour les PNG des captures) et le chargeur `port/loader/`.

La règle n'est pas qu'esthétique : le dorsal de rendu par défaut est passé de null à Vulkan sans toucher au jeu, et le
son se construit avec le dorsal null ou SDL3 au choix (le défaut de `build.sh` restait null au 2026-12-10). Le dorsal
SDL3 et la colle gardent le même contrat, et `tools/native/run.sh` met SDL en pilote audio « dummy » par défaut pour ne
rien jouer sur les haut-parleurs sans le demander (`docs/portage_natif.md`, « Son SDL3 branché »).

### Les couches

```mermaid
flowchart TD
    G[code de référence src/ compilé en 64 bits] --> C[colle port/glue/ : compilée avec les en-têtes du jeu]
    G --> W[émulation Win32 : port/win32_*.c, port/r3_path.c]
    G --> X[classes C++ du portage Mac en C : port/cpp_classes.c, port/cpp_files.c]
    C --> D3D[faux Direct3D 8 : d3d8.c] --> R[r3_render.h] --> RV[vulkan]
    C --> SND[usnd vu par le jeu : snd.c] --> S[r3_sound.h] --> SS[sdl3]
    C --> Z[zones : r3_zones.c] --> L[port/loader/]
    W --> DI[DirectInput 8 : dinput8.c] --> H[r3_host.h] --> HS[sdl3]
    W --> SY[r3_sys.h] --> SP[posix]
    X --> V[r3_video.h] --> VF[ffmpeg]
```

* **La colle** (`port/glue/`) est compilée comme `src/`, avec les en-têtes du jeu, sous `R3_NATIVE` : elle peut lire
  les structures du jeu. Elle porte le démarrage (`r3_glue.c`), le faux Direct3D (`d3d8.c`), usnd vu par le jeu
  (`snd.c`), les zones du chargeur (`r3_zones.c`), des accesseurs écrits avec leur vrai type (`r3_accessors.c`) et
  les traces de mise au point.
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

La progression, d'après `README.md` et `docs/portage_natif.md` (« Squelette natif ») :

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

Les **globales** de l'original (1 218 manquaient au squelette ; 214 seulement ont une valeur initiale non nulle) sont
définies avec leurs valeurs initiales dans des blocs `#ifdef R3_NATIVE` en fin de fichier, générés par
`tools/native/gen_globals.py`. Les fonctions de même code sont reliées par des alias (`gen_aliases.py`), mais des alias
faux sont apparus en natif (même code PowerPC, structures différentes) : `gen_aliases.py` « devra se limiter aux
fonctions sans accès mémoire » (`docs/portage_natif.md`, « Vague 20 »).

### La passe 64 bits

**L'inventaire** (2026-12-08, sur 95 000 lignes de `src/`, `docs/portage_natif.md`, « Établi ») :

* l'ordre des octets ne pose presque aucun problème au code : il lit des champs, pas des octets d'un mot ;
* la disposition : les 477 `R3_CHECK_OFFSET` tiennent sur i386 et armv7 ; seule la taille des pointeurs change la
  disposition ; en 64 bits, 372 vérifications échouent sur 131 structures ;
* 226 conversions pointeur ↔ entier, 90 % dans l'IA (chapitre 4) ;
* une vingtaine de tailles et décalages en dur ;
* l'arithmétique modulo 2³² imitée par fidélité ;
* l'ABI : `long` (correct en LP64, pas sous Windows 64 bits), `char` simple (le banc compile pour une cible où il est non
  signé, alors qu'arm64 Apple et x86 l'ont signé), `libm` (résultats différents de la MSL au dernier bit), lectures de
  l'exécutable par le code de protection, à neutraliser.

**La passe** (vague 15, 2026-12-09) : 237 → 6 problèmes 64 bits, **assembleur PowerPC identique pour les 3 612
fonctions**, vérifié par `tools/native/asmdiff.py` ; types `R3_uintptr_t` / `R3_intptr_t` (même code en 32 bits) ;
gestionnaires de mémoire à mot de la taille d'un pointeur ; unions entier/pointeur de l'IA (`README.md`). `asmdiff` est
depuis le garde-fou de chaque passe de portage.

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

### Les options de construction

`tools/native/build.sh` compile en `-O2` par défaut (`R3_OPT=-O0` pour le débogage), avec des garde-fous pour un code
décompilé : `-fno-strict-aliasing` (vues et mots relus sous d'autres types), `-fwrapv` (débordement signé comme sur
PowerPC), `-fno-delete-null-pointer-checks`, `-ffp-contract=off` (les FMA de l'original sont explicites) (en-tête de
`build.sh` ; `docs/portage_natif.md`). Ce sont les règles du code de référence, valables pour tous les compilateurs
(`README.md`, « Code recompilé »).

Avec plusieurs agents, `build.sh` peut régénérer les globales sur l'arbre partagé quand l'édition de liens échoue, et
vider des blocs générés si un fichier en cours d'écriture ne compile pas : il faut alors construire dans une copie
isolée ou avec `R3_BUILD_PASS=2` (`docs/portage_natif.md`).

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

Pistes restantes du document : le bloc binaire de 18 Mo ne sert peut-être plus avec le chargeur natif, « à mesurer
avant d'y toucher » ; le surcoût des données 64 bits n'est pas mesuré.

### Les performances, en un mot

Le processeur reste sous environ 1,3 ms par image sur un M3 ; le coût est au GPU et a été divisé par plusieurs fois par
la spécialisation des nuanceurs (chapitre 8). Pour des machines modestes (GPU mobiles, Raspberry Pi 5, consoles
portables), le document propose un rendu interne à résolution réduite et des textures compressées
(`docs/portage_natif.md`, « Pistes d'optimisation »). **Aucune de ces machines n'a été essayée.**

### Les plates-formes

Seule plate-forme construite et jouée dans les sources lues : **macOS sur processeur Apple (arm64)**. Les tables du
chargeur sont générées pour arm64 et x86_64 (`port/loader/r3_loader_tables_*.c`) ; `tools/check64.py` compile `src/`
pour x86_64, arm64 et i386 (`README.md`). Windows, Linux et les consoles sont nommés comme cibles de la couche système,
« à venir ».

### Ce que le portage ne fait pas, par décision

* **usnd n'est pas décompilé** : interface seule (chapitre 9).
* **Le code de référence n'est pas « amélioré »** : les bugs de l'original restent ; un portage qui voudrait les corriger
  le ferait en dehors, ou derrière une option (`docs/bugs_originaux.md`, « Pour un portage »).
* **Rien de propriétaire dans le dépôt** : ni nuanceurs HD, ni exécutables, ni données (`docs/shaders_hd.md`,
  `docs/hd_xbox360.md`).
* **Les améliorations visibles** (sons HD, effets HD, anticrénelage, filtrage anisotrope) sont étudiées, recommandées
  « en option », et **non faites** (`docs/son_hd.md` §6 ; `docs/shaders_hd.md` §4).

## Où ça vit

| | |
|---|---|
| les interfaces | `port/sys/r3_sys.h`, `port/host/r3_host.h`, `port/render/r3_render.h`, `port/sound/r3_sound.h`, `port/video/r3_video.h`, `port/loader/r3_loader.h` |
| les dorsals | `port/sys/posix/`, `port/host/sdl3/`, `port/render/{null,vulkan}/`, `port/sound/{null,sdl3}/`, `port/video/{null,ffmpeg}/` |
| la colle | `port/glue/` |
| l'émulation Win32, DirectInput, classes C++ | `port/win32_*.c`, `port/r3_path.c`, `port/dinput8.c`, `port/cpp_classes.c`, `port/cpp_files.c`, `port/r3_services.c` |
| la construction | `tools/native/build.sh`, `run.sh`, `gen_globals.py`, `gen_aliases.py`, `gen_macstr.py`, `inventory.py`, `asmdiff.py` |
| le contrôle 64 bits | `tools/check64.py`, `tools/check64_base.txt` |
| le côté jeu du natif | `src/platform/r3_port.h` (section `R3_NATIVE`), `src/platform/r3_base.h`, blocs `#ifdef R3_NATIVE` de `src/` |
| les constats | `docs/portage_natif.md` en entier |

## Ce qui n'est pas établi

* **Le jeu réel au-delà des premiers niveaux** n'est pas couvert : dix niveaux chargés directement, 35 s chacun, Rayman
  immobile (`docs/portage_natif.md`, « Risques »).
* **Le nombre actuel de problèmes 64 bits connus** n'est pas clair : `README.md` (« Vérification 64 bits ») parle de 229
  problèmes connus dans `tools/check64_base.txt` ; la vague 15 dit 237 → 6 ; la vague 18 dit « check64 : 3 problèmes,
  tous le relogement en place de `mnc.c` ». Les trois chiffres sont datés différemment et aucun document ne les
  réconcilie.
* **`char` signé ou non** : le build natif doit garder la sémantique vérifiée au banc (non signé), « à confirmer contre
  le comportement de CodeWarrior » (`docs/portage_natif.md`, « Établi »). Les sources lues ne disent pas si
  `-funsigned-char` est passé.
* **La bibliothèque mathématique** : environ 100 appels à `sin`, `cos`, `atan2`, `pow`… donnent des résultats différents
  de la MSL au dernier bit ; la décision d'une bibliothèque commune n'est pas prise (`README.md`, MTH ;
  `docs/portage_natif.md`).
* **Deux globales pour une adresse** restent pour les micros (`GAM_g_p_stMicroInfo` et `GAM_g_stMicroList`) : une fonction
  déréférencerait un pointeur nul (`docs/portage_natif.md`, « Sauvegardes jamais écrites »).
* **Débordements ASan listés à la vague 20** (copie de 128 octets dans `GLD_bCreateViewport`, `fn_vInitSoundStruct`,
  `fn_vInitDeadLoop`, entrées souris) : leur état actuel n'est pas repris par les sections suivantes.
* **L'en-tête de `docs/portage_natif.md`** dit encore « Aujourd'hui, src/ ne compile pas en 64 bits » : c'est
  l'inventaire du 2026-12-08, dépassé par la suite du même document.
* **Aucune autre plate-forme** que macOS arm64 n'a été construite ou essayée dans les sources lues.
