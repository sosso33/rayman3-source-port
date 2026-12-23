# Décompilation fonctionnelle de Rayman 3 (Mac 1.0.2) : méthode, bancs et journal

*[English version](en/decompilation.md)*

(Ancien `README.md` du dépôt. Présentation, compilation et lancement : [`../README.fr.md`](../README.fr.md).)

But : un code C au comportement équivalent à celui du jeu, vérifié contre l'exécutable Mac PowerPC d'origine
tournant dans rosetta-ppc (rppc). Base de lecture : la version Mac (symboles, templates de byte-swap).
Contexte et décisions : notes de travail de l'auteur (`NOTES.md`, `FAQ.md`, `ANALYSIS.md`), hors du dépôt.

## Pourquoi la version Mac PowerPC plutôt que Windows

Rayman 3 est sorti d'abord sur PC (Windows, x86, 2003). La version Mac est un portage de Zonic (édité par Feral,
fin 2003) : le même code C du moteur Ubisoft, recompilé pour PowerPC avec CodeWarrior, posé sur des couches de
compatibilité (`IndirectX` imite DirectX 8, `Macdoze` imite Win32). La logique du jeu est donc la même ; seuls
l'affichage, le son et les entrées passent par ces couches. Le plan d'origine (`NOTES.md`, 2026-10-13) faisait
du Mac un simple dictionnaire de symboles et de Windows la référence. Le 2026-12-04, le Mac 1.0.2 est devenu la base
complète (lecture **et** référence de comportement), pour quatre raisons :

- **Les noms** : l'exécutable Mac garde ~6 700 noms de fonctions dans le fragment principal, dont ~2 500 du moteur,
  décorés à la CodeWarrior, donc **avec le type des paramètres** (`fn_p_stEvalTree__FP20HIE_tdstSuperObject_…`).
  L'exécutable Windows n'en a que ~200, sans types. Les signatures du code C et le recalage des arguments du banc
  en viennent directement.
- **Les structures** : le portage contient des « templates de byte-swap » qui décrivent, champ par champ, chaque
  structure lue sur disque (215 structures, 1 425 champs : `include/r3_templates.h`) : dispositions et noms de
  champs que Windows ne donne nulle part.
- **La vérification** : le binaire PowerPC tourne en entier dans rppc (ci-dessous), et chacune de ses fonctions peut
  être exécutée isolément sous Unicorn, avec un processeur émulé fidèle au G4 et une ABI simple (CFM), puis comparée
  au bit près à la version recompilée, sur entrées aléatoires ou sur des états capturés en pleine partie. Côté
  Windows, il aurait fallu injecter le code dans le jeu sous CrossOver, sans moyen de comparer fonction par fonction
  de façon reproductible.
- **Le code produit est portable** : c'est du C ordinaire, sans assembleur ni dépendance au PowerPC ; les règles de
  compilation (plus bas, « Règles de compilation ») le rendent exact aussi sur ARM64 et x86-64.

Limites connues :
- la référence de comportement est le couple exe Mac 1.0.2 + données Mac (build de décembre 2003, moteur compilé en
  avril 2004), pas le PC de février 2003 : des écarts de contenu entre builds restent possibles (voir plus bas) ;
- les flottants suivent le PowerPC (simple précision, fusions `fmadds`) et non le x87 du PC : un calcul physique peut
  différer de la version Windows au dernier bit ;
- le code propre au portage (couches IndirectX, Macdoze, boucle de jeu Mac) n'est pas du moteur : il n'est
  recompilé que là où le moteur en dépend.

## rppc (rosetta-ppc)

`rppc` est l'émulateur de l'utilisateur, un projet personnel (dépôt privé `sosso33/rosetta-ppc`) : il recrée
« Rosetta 1 » sur un Mac Apple Silicon, c'est-à-dire qu'il lance une application Mac OS X 10.4/10.5 PowerPC comme une
application native. Principe :
- tout le processus PowerPC est émulé (l'application, le dyld PowerPC, libSystem, Carbon, AppKit, QuickTime…),
  à partir d'une racine Mac OS X 10.4.11 copiée d'un iBook (`$R3ENV/guest-root`) ;
- le processeur est Unicorn (QEMU), corrigé pour se comporter comme le G4 (PowerPC 7447A) et vérifié par des tests
  différentiels contre un vrai iBook ;
- les appels au noyau (appels système, messages Mach) ne sont pas émulés mais convertis vers le noyau macOS de
  l'hôte (couche « darwin-user », sur le modèle du mode linux-user de QEMU) ;
- le serveur de fenêtres (CGS) et le serveur de polices (ATSServer) tournent face à une visionneuse de l'hôte ;
  OpenGL passe en natif par des passerelles (instruction réservée, opcode 1 + numéro).

Ce projet s'en sert de trois façons :
1. **faire tourner le jeu original** (`tools/rsession.py`), y jouer, et vérifier que tout fonctionne ;
2. **prendre des instantanés** (registres et toute la mémoire) à l'entrée des fonctions recompilées pendant une
   partie, pour `tools/snaptest.py`. Cette capture est un ajout **local**, jamais poussé dans le dépôt de rppc :
   clone dans `$R3ENV/rosetta-ppc` (voir « Banc sur états de jeu réels ») ;
3. **le processeur des bancs** : `tools/build_unicorn_g4.sh` construit l'Unicorn corrigé de rppc, que les deux bancs
   chargent à la place de l'Unicorn standard (`fctiw`, FPSCR, AltiVec…).

## Environnement

La racine invitée et rppc demandent des liens symboliques et des permissions Unix, absents du disque de travail (exFAT) :
ils vivent dans une image APFS, `r3env.sparsebundle` (40 Go au plus). Dans toute la documentation, `$R3ENV` désigne son
point de montage. Les outils de `tools/` lisent la variable d'environnement `R3ENV` ; sans elle,
ils prennent `/Volumes/r3env` :

```sh
export R3ENV=/Volumes/r3env
hdiutil attach r3env.sparsebundle -nobrowse -mountpoint $R3ENV
```

| Chemin | Contenu |
|---|---|
| `$R3ENV/guest-root/` | racine Mac OS X 10.4.11 PPC (copiée d'un iBook, avec `commpage-10.4.11.bin`) |
| `$R3ENV/rosetta-ppc/` | clone de `sosso33/rosetta-ppc` (commit e4c329e), construit dans `build/` |
| `$R3ENV/install/` | installeur Vise du CD 1 (forks extraits), copie partielle CD 1, son du CD 2, vidéos du CD 3 |
| `$R3ENV/pc/` | version GOG extraite par innoextract : `Rayman3.exe` (SHA-256 `64deefd3…`, celui d'`ANALYSIS.md`), `Gamedatabin/`, `videos/` |
| `$R3ENV/run/` | journaux et instantanés de la session en cours |

Construire rppc : `cmake -S . -B build -G Ninja && ninja -C build` dans `$R3ENV/rosetta-ppc`.
Outils installés par Homebrew : `hfsutils` (CD 1 et 3, HFS standard), `innoextract` (installeur GOG).
Le CD 2 est en HFS+ : `hdiutil attach -readonly` suffit.

## Outils (`tools/`)

| Script | Rôle |
|---|---|
| `rsession.py` | session rppc hors écran (serveur CGS + ATSServer) : `start`, `launch CHEMIN [VAR=val] [--trace]`, `snap`, `input`, `stop` |
| `pefreloc.py` | conteneur PEF : pidata décompressée, relocations de la section de données, imports, exports, vecteurs main/init |
| `pefemu.py` | charge un PEF relogé dans Unicorn (PPC 32 BE) et exécute une fonction isolée (imports → `li r3,0 ; blr`) |
| `templates.py` | exécute `__sinit__Rayman3ByteSwap_cpp`, décode les templates → `include/r3_templates.{h,json}` |
| `hfs_extract.py` | copie récursive d'un dossier d'un volume HFS standard, avec forks et type/créateur |
| `cmp_data.py` | compare deux dossiers de données (Mac / PC) |
| `savetool.py` | sauvegardes `.sav` : `dump F.sav [--json] [--pc]` (contenu en clair : en-tête, scores, niveau de reprise, options, champs de l'IA), `write E.json S.sav` (réencode, clé conservée : sortie identique à l'octet près si rien n'est modifié), `check F.sav…` (aller-retour) ; format : [`docs/format_sauvegarde.md`](format_sauvegarde.md) |

Lancer avec `python3` (pas `-I` : capstone et unicorn sont dans les paquets de l'utilisateur).

## Installation du jeu dans la racine (`/Applications/Rayman 3/`)

- CD 1 : installeur Vise **lancé dans rppc**. Il réclame le CD 2 au bout de 126 éléments ; l'arrêter **efface**
  tout : la copie partielle sauvegardée (`install/Rayman 3 (CD1 partiel)`) a été restaurée.
- CD 2 = `World/Sound` (son), copié tel quel dans `Data/GAMEDATABIN/World/Sound`.
- CD 3 = `Videos` (QuickTime, mp3, smil), copié dans `Data/Videos` (chemin lu par le jeu ; à défaut il cherche le
  volume `Rayman 3 CD 3/Videos`).
- `Rayman 3` = exécutable 1.0.2 NoCD (`../mac/Rayman 3.app`, SHA-1 `e37ed046…`) ; `Rayman 3 (1.0 CD)` = celui du CD.
- Absent et facultatif : `Data/UbiSoft/Ubi.ini`.

## Données Mac et PC : même format, pas les mêmes octets (mesuré le 2026-12-04)

- Les `.lvl/.ptr` Mac sont **déjà en big-endian** sur disque (en-tête `00 00 00 38` contre `38 00 00 00`).
- **Builds différents** : `fix.lvl` Mac daté « Tue Dec 9 19:09:49 2003 », PC « Thu Feb 20 15:01:58 2003 » ; les
  niveaux Mac sont un peu plus gros (souvent +700 à +1 000 octets, `tower_30.lvl` +157 Ko).
- Fichiers de même taille (`transit.lvl`) : après retournement champ par champ, ~94 % des mots coïncident ; le
  reste = pointeurs internes différents.
- 126 fichiers identiques (sons) ; textures : `tex16.cnt`/`tex32.cnt` (Mac, un fichier) contre `_1`/`_2` (PC).
- Conséquence : la référence de comportement est le couple exe Mac 1.0.2 + données Mac. Les structures
  (templates) valent pour les deux ; des écarts de contenu entre builds restent possibles.
- **Même disposition des structures** (`tools/cmp_struct.py` (chiffres approximatifs : il compare des décalages de fichier, +4, à des décalages de zone), 59 `transit.lvl` de même taille, 464 627 mots) :
  94,4 % des mots égaux à l'ordre des octets près, 0,5 % pointeurs ; le reste est du contenu au même endroit
  (flottants à 1 ULP près, quelques valeurs : menus 512 × 384 sur Mac contre 320 × 240 sur PC, compteurs).
  Les gros niveaux, de tailles différentes, n'ont pas pu être réalignés par `tools/cmp_resync.py` (à reprendre).
- **Le chargeur ne retourne rien** : `MNC_fn_pcLoadAreaWithAllocator` (Mac) lit `.lvl` et `.ptr` tels quels
  (premier mot = nombre de pointeurs à résoudre plus tard ; puis relocations `(bloc, décalage)` ; puis entrées
  « à résoudre » de 16 octets). Essai : exe Mac + `.lvl/.ptr` PC → faute à 0xff97551c pendant le chargement.
  Données PC gardées dans `install/GAMEDATABIN (essai PC)`.
- Détection de l'ordre des octets : triviale (premier mot non nul de `fix.lvl` : `0x36c` ou `0x6c030000`).
  Mais la conversion n'est pas un simple retournement de mots (champs de 8 et 16 bits, chaînes) : elle doit être
  guidée par les types (templates) — c'est ce que fait `CByteSwap::ApplyTemplate`.

## Structures (`include/r3_templates.h`)

215 structures, 1 425 champs, avec types, tableaux et compteurs (ex. `d_stListOfPoints` compté par `xNbPoints`).
Format et sémantique : en-tête de `tools/templates.py` (lu dans `CByteSwap::ApplyTemplate`, ZonicLib 0x94130).
**Indicatif seulement : le code fait foi.** Écarts constatés en recompilant :
- `GEO_tdstGeometricObject` : `d_stListOfElements` (+0x14) absent, tout ce qui suit décalé de 4 ;
- `SECT_tdstSector` : les listes ancrées (premier, dernier, nombre : 12 octets) y comptent pour un pointeur ;
- enums de type `0x23` comptés pour 0 octet jusqu'au 2026-12-04 (corrigé : 4 octets) : `MAT_tdstTransformation`
  fait 0x54 octets, et toutes les structures qui en contiennent une étaient décalées ;
- signes : `SECT` `cCurrentActivity`/`cWantedActivity` et `IPT_tdstEntryElement.lState` sont signés dans le code.
Les en-têtes des modules (`src/*/*.h`) donnent la disposition vérifiée, avec des `R3_CHECK_OFFSET`.
**Une seule définition par structure**, dans l'en-tête du module qui la possède ; les types partagés par beaucoup
de modules sont dans des en-têtes de types seuls (`*_types.h`, aucun prototype : les modules redéclarent encore
les fonctions des autres avec leurs propres types de paramètres, ce qui empêche d'inclure n'importe quel `.h`) :
- `src/gam/gam_object.h` : objet moteur `tdstEngineObject` et ses blocs (`tdstStandardGame`, `tdst3dData`,
  `tdstDynam`, `tdstMSWay`, `tdstMSLight`, `tdstMSSound`, `tdstMicro`, `tdstSectInfo`), états, familles, tables
  d'objets, canaux (`tdstAChannel`), animations et animations secondaires, objets « always », liens de
  plates-formes (`tdstSuperObjectLinks`), événements ; macros `M_hEngineObject`/`M_hStdGame` ;
- `src/gam/gam_engine_struct.h` : structure moteur `tdstEngineStructure` (`GAM_g_stEngineStructure`, seul nom de
  données+0x275558), liste des caméras (`tdstNodeCamera`), `tdstViewportManagement`, langues ;
- `src/ai/ai.h` : nœuds (`tdstNodeInterpret` avec `uwNodeToSkip`, `ucDepth`), valeurs (`tdstGetSetParam`, types
  `AI_C_eGetSetType…`, types de nœud `AI_C_ucNodeType…` vérifiés sur la table `AI_g_a_fnEvalNode`), arbres, macros,
  comportements, table d'actions, intelligence, variables de conception, `AI_tdstAIModel`, `AI_tdstMind`,
  `tdstBrain`, listes de persos ;
- `src/cs/cs_types.h` (ensemble de collision, zones, listes d'activation), `src/cam/cam_types.h`
  (`tdstCineinfo`, `tdstInternalStructurCineinfo`), `src/dnm/dnm_types.h` (`DNM_stDynamics`, compte rendu
  `DNM_tdstReport`, obstacles), `src/wp/wp_types.h` (points de passage, graphes) ;
- `GLD_tdstViewportAttributes` (`src/gld/gld.h`), `GEO_tdstColor` (`src/geo/geo.h`), `MAT_tdstTransformation`
  (`src/mat/mat.h`), `tdstCheapCharacterList` (`src/hie/hie.h`).
Restent en double (vues partielles d'une même structure sous des noms différents) : secteurs (`SECT_tdstSector`
contre `GAM_tdstSectorView`, `AI_tdstSector`, `AI_tdstSectorView`, `RAY_tdstSector`, listes de `sct.h` et `cam.c`),
caméra GLI (`GEO_tdstCullingCamera`, `GLD_tdstCamera_`, étiquettes `GLI_tdstCamera`/`GLI_tdstCamera_` et
`GLI_tdstLight`/`GLI_tdstLight_`), objets de collision (`AI_tdstCollideObject`, `AI_tdstCollideObject_` contre
`COL_tdstCollideObject`), cinématiques (`tdstCineView`, `AI_tdstCine` contre `CINE_tdstCineActor_`), blocs de
mémoire (`Mmg_tdstBlockInfo`, `tdstBlockInfoPriv`), micros (`tdstMicroList` contre `GAM_tdstMicroInfo`).

## Code recompilé (`src/`) et banc différentiel

**Bugs du code original** : le code de référence les reproduit fidèlement (commentaire `sic` ou explication dans le
source). Ils sont recensés dans [`docs/bugs_originaux.md`](bugs_originaux.md) (erreurs de logique, lectures de
mémoire non initialisée, valeurs rendues qui ne correspondent pas au nom, restes d'autres versions), à tenir à jour à
chaque vague.

- Un dossier par module (`src/mth`, `src/hie`, `src/geo`, `src/col`…). Avant chaque fonction, un commentaire qui
  commence par les décalages de toutes ses copies d'origine (`/* 0x3a3b0 0x67b20 … : rôle */`) : le banc et
  `tools/status.py` s'en servent.
- `src/platform/r3_base.h` : types de base, `R3_FMA`/`R3_FMS`, bits des flottants, `R3_CopyWord`,
  `R3_FloatToS32` (troncature saturée comme `fctiwz`), `R3_MemMove`, `R3_CHECK_OFFSET`.
- `src/platform/r3_globals.tsv` : registre des variables globales nommées (décalage dans la section de données
  ou `code:` pour une constante de la section de code).
- **Lisibilité** : à exactitude égale, du C qu'un humain lit sans l'assembleur à côté — noms explicites
  (« supposé » quand le rôle est deviné), constantes nommées, structures plutôt qu'arithmétique de pointeurs,
  une ligne qui dit ce que fait la fonction, un commentaire court quand une tournure n'est là que pour la fidélité.
- **Règles de compilation** (tous compilateurs) : `-ffp-contract=off -fno-strict-aliasing
  -fno-delete-null-pointer-checks -fwrapv` (+ `-mno-altivec` pour le banc : le calcul AltiVec n'est pas IEEE).
  `-fwrapv` : CodeWarrior calcule modulo 2³² ; sans cette option, clang a transformé `--n > 0` en `n > 1`
  (dépassement signé « indéfini »).
  - Les fusions `fmadds`/`fmsubs` de CodeWarrior sont écrites explicitement (`R3_FMA`/`R3_FMS`, opérandes dans
    l'ordre FRA, FRC, FRB) : même résultat au bit près sur PowerPC, ARM64 et x86-64 avec FMA.
  - Pas de TBAA : CodeWarrior n'en faisait pas, et clang réordonne sinon des accès qui se recouvrent.
  - Simple précision partout ; conversions flottant → entier par `R3_FloatToS32` (la conversion C hors
    intervalle est indéfinie, et diffère entre ARM64 et x86).
  - Pas d'astuce dépendante de l'ordre des octets (lire le champ, pas un octet d'un mot).
- **Écarts tolérés** par le banc :
  - charge utile et signe des NaN quand plusieurs opérandes sont NaN (le PowerPC propage le premier opérande,
    clang commute les additions ; non portable de toute façon) ;
  - lecture de la page 0 par l'original seul : CodeWarrior avance parfois la lecture d'un champ avant le test du
    pointeur nul ; le C fait le test d'abord ;
  - boucles sans fin des deux côtés (listes chaînées circulaires tirées au hasard).
- **ABI** : sous CFM (type AIX), un argument flottant réserve aussi un registre entier
  (`MulScalarMatrix(dst, s, src)` : `src` dans r5) ; sous SysV (clang), non (`src` dans r4). Les raccords du banc
  s'en chargent.

### Bancs

`tools/difftest2.py [-n CAS] [--src mod,…] [--build DIR] [--json FICHIER] [-j PROCESSUS] [--no-cache] [-v] [MOTIF…]`
(banc principal) :
- compile `src/` pour PowerPC (clang `--target=powerpc-unknown-linux-gnu -mcpu=7450`, lié à 0x30100000) et le
  charge dans le même Unicorn que le fragment d'origine ; **Unicorn de rosetta-ppc, fidèle au 7447A**
  (`tools/build_unicorn_g4.sh` → `build/unicorn-g4/`, chargé automatiquement : `fctiw`, FPSCR, AltiVec…) ;
- entrées aléatoires : zone de test de 4 Ko (pointeurs vers la zone, petits entiers, flottants avec cas limites),
  arguments d'après le nom décoré, globales lues par la fonction tirées au hasard ; tirages répétés jusqu'à
  n cas où l'original s'exécute sans faute ; pile et mémoire de test remises à zéro avant chaque exécution ;
- compare au bit près zone, globales, r3 (sur la largeur du type de retour) et f1 ; le type de retour vient de
  la notation hongroise, et pour « x » de ce que l'original écrit réellement (f1, r3 ou rien) ; quand la
  définition C le contredit sur la nature du résultat (réel dans f1 / entier ou pointeur dans r3), le type C
  l'emporte (`int2dB` rend un réel sans préfixe, `INT_fn_xTrinomeResolution` un nombre malgré son « x ») ;
- un tirage où **seul l'original fait une faute** (pointeur aléatoire lu, souvent par une lecture sans effet que
  clang supprime ou retarde) est indécidable, comme une faute des deux côtés : entrée invalide pour l'original ; le
  verdict repose sur les tirages où l'original s'exécute sans faute (compte `orig_faults` dans le JSON). Une faute
  du seul code recompilé reste un ÉCHEC ;
- **cache** (`tools/benchcache.py`, `build/bench_cache/`) : une copie d'origine n'est rejouée que si son empreinte
  a changé : assembleur normalisé de la fonction recompilée et de toutes les fonctions recompilées qu'elle appelle
  (constantes et chaînes par leur contenu, étiquettes internes renumérotées : un commentaire ou une fonction
  voisine modifiée ne compte pas), adresses des globales et fonctions d'origine utilisées, signature, registre de
  retour comparé, globales tirées, nombre de cas, graine, et version du banc (contenu de ses outils : toute
  modification du banc rejoue tout). `--no-cache` rejoue tout. Les résultats repris sont marqués `[cache]` ;
- **parallèle** : compilation une fois, puis les copies sont réparties sur `-j` processus (fork ; défaut : cœurs
  − 1), les plus longues d'abord (durée du dernier passage, champ `secs` du JSON), un processus neuf par copie ;
  `BUILD/en_cours/<pid>` nomme la fonction en cours de chaque processus ;
- **nombre de cas** : 50 par défaut pendant le travail, 200 dans `suite.py` ; un résultat en cache obtenu avec au
  moins autant de cas est repris ;
- **vitesse** (mesure du 2026-12-08 sur geo, col, cam, hie : 385 s cumulées → 94 s) : la zone de test et les
  globales sont prises dans une réserve de 4 Mo de mots aléatoires générée une fois (graine fixe), au lieu de
  1024 tirages Python par cas (88 % du temps) ; la version recompilée n'est pas exécutée quand l'original fait une
  faute ou atteint la limite (tirage indécidable). Limite d'une exécution : 2 millions d'instructions
  (`R3_BENCH_LIMIT=instructions:N`, ou `temps:MICROSECONDES` : le compte d'instructions d'Unicorn coûte un crochet
  par instruction, sans effet mesurable sur ces modules). Champs du JSON : `secs`, `limits` (exécutions arrêtées
  par la limite), `secs_limits` ;
- **garde-fous mémoire** : copies mémoire des gestionnaires (`memset`, `memmove`…) par blocs de 64 Ko (une taille
  aléatoire allait jusqu'à 4 Go et a rempli la mémoire d'échange), journal des appels plafonné à 20 000 entrées,
  copie abandonnée en ERREUR au-delà de 2 Go ;
- tout appel du code recompilé vers une fonction pas encore recompilée passe par un raccord SysV → CFM généré,
  qui appelle l'original : les deux versions exécutent le même code appelé.
`tools/difftest.py` : version sans globales ni appels (bibliothèque commune du précédent).
`tools/suite.py [-n CAS] [-j MODULES] [--jt PROCESSUS] [--no-cache]` : toute la recompilation au banc, module par
module (appels entre modules vers l'original), `-j` modules à la fois (défaut 3), chacun sur `--jt` processus ; fin :
cache fusionné → `build/suite/bilan.txt`, journaux par module, `build/difftest.json`.
`tools/tb_names.py --write` : reconstruit `build/functions.tsv` (export d'IDA, gardé en `functions.tsv.ida`) d'après
les tables de traceback de CodeWarrior (longueur sur 16 bits puis « .nom_décoré » après le code de chaque fonction) :
IDA avait fusionné 514 fonctions avec leur voisine et laissé des noms vides (« ? », `sub_…`) ou tronqués ; 6 240 →
6 754 fonctions. À relancer après tout nouvel export d'IDA. Les appels à 0x28FD70/0x28FDC0 (sauvegarde et
restauration des flottants f14-f31 par le compilateur) sont annotés par `fundump.py` : rien à écrire en C.
`tools/ai_usage.py [--data DOSSIER] [--le]` : identifiants de l'IA (procédures, fonctions, conditions…) utilisés par
les arbres de comportement de chaque niveau (`build/ai_usage.json` ; tables lues dans le fragment :
`build/ai_idmap.json`). `tools/uncaptured.py` : pour chaque fonction écrite sans capture en jeu, par quel chemin le
jeu peut l'appeler (moteur, IA commune, IA de niveau, IA absente des données) ; synthèse et conseils de capture dans
[`docs/couverture_captures.md`](couverture_captures.md).
`tools/fundump.py [--indirect] [--imports] MODULES` : fonctions à écrire (appels et globales annotés, appelées
d'abord ; appels indirects avec `--indirect`, appels de bibliothèque avec `--imports` ; module `-` : fonctions sans
préfixe, surtout l'IA).
**Appels par pointeur de fonction** (`tools/icall.py`, les deux bancs) : le code reste du C ordinaire (`p_fn(…)`) ;
au banc seulement, son assembleur est retouché : `bctrl` → `bl __r3_icall` (fonction recompilée : saut direct ;
vecteur de transition CFM du jeu : arguments recalés SysV → CFM d'après le nom décoré de la cible, r2 = TOC du
vecteur), et l'adresse d'une fonction (`@ha`/`@l`, `.long`) → `__tv_NOM`, vecteur de transition de l'original, pour
que les pointeurs rangés ou comparés soient ceux du jeu. `__r3_icall` est dans l'image recompilée (un `bl` lointain
passerait par un relais de l'éditeur de liens qui écrase CTR).
**Appels aux bibliothèques du système** (`tools/imports.py`, `src/platform/r3_port.h`) : le code appelle la
bibliothèque C par ses noms standard (prototypes dans `r3_port.h`, compilé sans en-têtes du système), les
opérateurs C++ par `R3_New`/`R3_Delete`…, les services Win32 du portage par leur nom ; `BlockMoveData(source,
destination, taille)` s'écrit `R3_MemMove(destination, source, taille)` ; méthodes statiques des classes C++ du portage
(`CByteSwap::ByteSwapDataBlock`, `ApplyTemplate`, `fread`, `MacDoze::_unlink`) par `R3_ByteSwapDataBlock`,
`R3_ByteSwapApplyTemplate`, `R3_ByteSwapFread`, `R3_Unlink` (alias dans `imports.ALIASES`). Banc sur états réels : appel de la vraie
fonction de la version Mac présente dans l'instantané ; pour `sprintf`/`printf`/`sscanf`, arguments recalés d'après la
chaîne de format (sous CFM un double variable occupe aussi deux mots entiers ; vérifié contre le vrai `sprintf`).
Banc aléatoire : même code d'import que l'original (servi en Python s'il a un gestionnaire, sinon `li r3,0`), et
**journal des appels sans effet visible comparé** (nom et arguments connus, `imports.ARGS` ; un argument qui pointe
dans une constante, section de code de l'original ou image recompilée, est comparé par son texte : une chaîne
littérale du C n'est pas à l'adresse de celle du jeu, elle s'écrit donc normalement en C). `tools/platform_handlers.py` : bibliothèque C (mémoire, chaînes, `rand` de MSL, mathématiques) servie à
l'identique aux deux versions.

Fiabilité du banc (corrigée au fil de la vague 2) : code d'origine, codes des imports et code recompilé en lecture
seule ; pile de l'émulateur à 0x5C000000 (hors des valeurs des flottants tirés au hasard) ; pages de données écrites
restaurées (y compris par les gestionnaires Python) ; mémoire de test et pile entière (1 Mo) remises à zéro ;
résultat d'un gestionnaire Python d'import conservé (avant le 2026-12-08, le `li r3,0` du code d'import l'écrasait :
`strlen`, `memset`, `rand`… rendaient 0 des deux côtés) ; arguments au-delà de
8 mots sur la pile (les deux ABI) et jusqu'à 13 flottants ; seules les globales lues par la fonction tirées au
hasard. **Une fonction pour laquelle aucun tirage ne s'exécute sans faute dans l'original est « non vérifiée »**
(rien n'a été comparé) : elle a besoin d'un état global réaliste (captures en jeu, à faire).
Résultats cumulés dans `build/difftest.json` ; `tools/status.py` : avancement par module.

### Banc sur états de jeu réels (`tools/snaptest.py`)

Capture dans rppc (ajout local au clone de rosetta-ppc, `darwin-user/process.c`, non poussé) :
`RPPC_SNAPSHOT_PC=adr,…` (adresses invitées = 0x0100e4c0 + décalage dans la section de code ; le conteneur est chargé
à 0x0100e000, sa section de code 0x4c0 plus loin), `RPPC_SNAPSHOT_DIR`, `RPPC_SNAPSHOT_MAX` (instantanés par adresse),
`RPPC_SNAPSHOT_ARM=FICHIER` (capture armée seulement quand ce fichier existe : on l'arme une fois dans le niveau voulu),
`RPPC_SNAPSHOT_EXPECT=adr:mot` (armé dès le lancement : attendre que ce mot du code du jeu soit chargé),
`RPPC_SNAPSHOT_BYNODE=adr,…` (fonctions de l'IA prises une fois par **nouvel identifiant** : type et paramètre du
nœud qui précède celui reçu dans r4, au plus `RPPC_SNAPSHOT_NODEMAX`, 64 ; une même fonction traite des dizaines de
procédures), `RPPC_POKE_AT=pc` + `RPPC_POKE=[r2+]adr:texte[;…]` (à la première entrée dans pc, écrit des textes en
mémoire ; essai de `-level:`, sans effet utile : le portage Mac ne remplit pas la ligne de commande).
À l'armement, la première instruction de chaque fonction visée est remplacée par une passerelle native (opcode 1, code
0x40000 + k) qui prend l'instantané puis exécute l'instruction d'origine dans un relais (0x60000000, retour par `ba`) :
aucun ralentissement en dehors des appels visés (les crochets d'Unicorn ralentissaient tout le jeu). Les pages
vidées portent les instructions d'origine.
**Touches par script : « Entrée » et « Échap » doivent porter leur caractère** (`keydown 36 13`, `keydown 53 27`) :
sans lui, le jeu ignore la touche (cause probable des « claviers morts » ci-dessous, à vérifier). Elles sont traitées
avec ~10 s de retard pendant une capture.
Mode fenêtre (`start --visible`) : après un long gel (vague d'instantanés), le jeu peut cesser de lire son flot
d'événements CGS (touches reçues par le serveur, plus traitées) ; cause non trouvée (relance des avis après lecture
partielle et plafond de 1080 octets par réponse ajoutés dans `cgs.c`, sans effet dans ce cas). Hors écran, les touches
par script passent : captures pilotées par script (une touche à la fois, ~4 s d'attente : le jeu les traite en retard).
Chaque instantané : registres (dont `cthread_self`) et toutes les pages lisibles, stockées par contenu
(`$R3ENV/snap/pages/`, une page identique n'est écrite qu'une fois).
Rejeu : mémoire rechargée aux mêmes adresses et droits, page par page au premier accès (une fonction touche quelques
centaines des ~73 000 pages) ; pages modifiables comparées à l'instantané après chaque exécution (les écritures de
`stwcx.` échappent au crochet d'Unicorn) ; commpage d'origine de l'iBook à la place de celle de rppc
(passerelles natives) ; trappes rapides 0x7FF1/0x7FF2 servies ; passerelles natives (OpenGL) enregistrées avec leurs vrais
arguments (signatures de `thunks/gl_dispatch.inc` de rppc, règles CFM, 64 octets pointés pour un pointeur), renvoient 0 ;
appels de bibliothèque du code recompilé vers la vraie bibliothèque de l'instantané. Comparaison : valeurs finales des
adresses écrites hors pile, appels natifs, r3/f1. Équivalences : une adresse de la pile courante recopiée en mémoire ou
passée à OpenGL (cadres SysV et CFM de tailles différentes).
Sauvegarde de partie utilisée (niveau où Rayman se contrôle entièrement) : `$R3ENV/install/sauvegardes/`.
Touches (page Options > Keyboard du jeu) : saut C (8 ; maintenu en l'air : vol plané), frappe Espace (49 ; maintenue :
coup chargé), visée Ctrl (59), observation X (7), roulade W, menu Échap.

- **Vague 9** (4 agents) : `PLD_fn_vLoadLevel` (relevé pour le chargeur natif dans `docs/portage_natif.md`),
  `SCT_fn_vSendSectorWhereIAmToViewportWithMirror`, `fn_MarioMode`, `AGO_vAddParticle`, `AGO_vProcessPart`,
  `fn_vManageMenu2D`, animation 3D (`fn_vComputeGeometricJobs`, `fn_vComputeDeformation`,
  `fn_vComputeNewVerticesForNode`), `GLI_xSendListToViewport`, `shw_fn_vInternalDrawShadow` et deux fonctions de
  tampons GLI ; toutes vérifiées sur cas construits (couverture des blocs). Le code du jeu ne laisse plus que des
  fonctions qui appellent du C++ (usnd, CMacGame, MacDoze), le code mort et `DEMO_fn_vReadAndTreatAllExtendedFlag`.
- **Vague 8** (5 agents, très grosses fonctions découpées en aides, vérifiées aussi sur cas construits à la main :
  faux périphérique Direct3D, bouchons qui journalisent, couverture des blocs ; outils dans le bloc-notes de la
  session) : `fn_BackMode`, sélections de textures et états de rendu GLI, `PLA_fn_vDoFrame`,
  `fn_vLaunchEngineCinematics`, pages des menus 2D, `MEC_p_stDynamicsBaseMechanics`,
  `MEC_fn_vGroundObstacleManagement`, particules AGO2, collisions entre personnages. Six erreurs de vagues
  précédentes corrigées (dont `MEC_fn_bCollision`, qui écartait tout obstacle ordinaire) ; raccord : flottants
  au-delà de f8. Restent : `PLD_fn_vLoadLevel`, `fn_MarioMode`, `fn_vManageMenu2D`, animation 3D
  (`fn_vComputeGeometricJobs`…), `AGO_vAddParticle`, `AGO_vProcessPart`, `GLI_xSendListToViewport`, ombres.
- **Banc, 2026-12-09** : les mots relogés vers le code (tables de sauts des switch, pointeurs de fonction) ne sont
  plus tirés au hasard dans les zones des globales (201 fonctions concernées : leurs cas de switch sautaient
  n'importe où) ; les appels vers une fonction de l'original au nom non décoré (« extern "C" », ex.
  `MAT_fn_bHasScale`) sont raccordés d'après le prototype C (`difftest.c_param_kinds`) au lieu d'un `trap`, au banc
  comme au rejeu. Reste non géré : les structures passées par valeur.
- **Vérification 64 bits** (`tools/check64.py`, lancée aussi à la fin de `suite.py`, ~5 s) : compile src/ pour
  x86_64 et arm64 (conversions pointeur ↔ entier, troncatures, `_Static_assert`) et pour i386 (les `R3_CHECK_OFFSET`
  doivent tous tenir). Les problèmes 64 bits connus sont dans `tools/check64_base.txt` (229 à la création
  de l'outil, 237 au début de la vague 15, 6 après elle, 3 depuis la vague 18, tous dans `src/mnc/mnc.c`) ; tout NOUVEAU problème est
  un échec. Après correction, `--update` récrit la liste.
- **Données Mac et PC** (`docs/donnees_jeu.md`, `docs/portage_natif.md`, outils `tools/donnees/` : lecture
  .lvl/.ptr, alignement Mac/PC, archives .cnt, images GF, recherche des dépendances 64 bits) : une seule différence de
  disposition entre les niveaux Mac et PC (chemin de l'en-tête, 1024 contre 260 octets), le reste est du contenu
  refabriqué pour le Mac ; .cnt, GF et sons petit-boutistes sur les deux. Le code compile en 64 bits depuis les
  vagues 15 à 18 (« Passe 64 bits », plus bas) ; il en reste 3 conversions connues, dans `src/mnc/mnc.c`.
- **Capture moor_60** (`snap_v7`, 546 instantanés, sauvegarde générée `build/sav_samples/M60.sav`, capture par identifiant
  de l'IA) : 138 fonctions et 101 identifiants de l'IA vus pour la première fois ; rejeu 330 identiques, 0 en échec
  après correction de trois conditions inversées : `fn_p_st3DProc` (drapeau r22 = vecteurs ABSOLUS, pas locaux ; et
  procédure 172), `fn_p_st3DFunc` (rôles des identifiants 299/300 et 302 intervertis), `PLA_fn_vCreateAndInitHeaps`
  (appel par pointeur seulement si le mot +4 est NUL ; le C se rappelait lui-même).

- **Fin des captures en jeu, 2026-12-09** (après `snap_v12`, wood_19 et son boss : 51 fonctions nouvelles, toutes
  identiques) : les étapes jouées n'appelaient plus les fonctions visées (`docs/plan_capture.md`, « Arrêt des
  captures »). Le banc mesure maintenant la **couverture** de l'original (`difftest2.py --cov`, `suite.py --cov` : part
  de ses instructions exécutées sur les tirages menés sans faute). Résultat : 355 fonctions jamais capturées et mal couvertes
  (non vérifiées ou < 50 %), listées dans `build/a_verifier.tsv`.
- **Greffe sur état réel** (`tools/graft.py`, index des instantanés par niveau `tools/snapindex.py` →
  `build/snapindex.tsv`) : appelle n'importe quelle fonction sur la mémoire d'un instantané pris en jeu, original
  puis C. Options :
  - arguments posés (`--set`), cas multiples (`--setup`) ;
  - bouchons (`--stub NOM[=VAL]`, `--auto-stub` : la fonction du jeu qui fait un appel au noyau, comme le verrou du son) ;
  - couverture cumulée (`--covout`).
- **Vague 10** (5 agents, vérification et non écriture) :
  - les 355 fonctions sont vérifiées sur des états réels, la plupart à 90–100 % de l'original. Pour les fonctions
    que les données du jeu n'utilisent jamais, l'agent construit l'état : arbres de l'IA, caméra shooter, liens LNK,
    lumières…
  - **12 conditions inversées corrigées**, que ni le banc aléatoire ni les captures n'avaient vues :
    - `fn_vSetCustombitSubAnim` ;
    - `LNK_fn_p_DoBehaviour` (2) ;
    - `fn_p_stWorldMapProc` ;
    - `SAI_fn_bInsertAnElementInList` ;
    - `INO_fn_hConnectThisDevice` (2) ;
    - `MEC_fn_EdgeAnalysisForCliff` ;
    - `MEC_fn_vClimbObstacleManagement` (3) ;
    - `MEC_fn_vGiObstacleManagement`.
  - Constantes d'initialisation des objets renommées d'après l'usage : 4 = mort du joueur, 5 = objet « always » créé.
  - Suite : 2 804 identiques, 3 en échec (connus), 536 non vérifiées au banc aléatoire, couvertes en partie par les greffes.

- **Squelette natif et vague 11, 2026-12-09** :
  - `tools/native/build.sh` compile tout `src/` pour arm64 et classe les symboles manquants
    (`docs/portage_natif.md`, « Squelette natif »).
  - Globales : définitions typées avec leurs valeurs initiales, générées dans des blocs `#ifdef R3_NATIVE` en fin
    de fichier (`tools/native/gen_globals.py --apply`). Le banc ne les voit pas.
  - Alias pour les fonctions de même code : `tools/native/gen_aliases.py`.
  - Vague 11 (5 agents) : 79 fonctions de logique jamais écrites, que `fundump.py` écartait (elles appellent la
    sauvegarde des flottants du compilateur). Toutes vérifiées par greffe.
  - Édition de liens native : 248 symboles manquants au lieu de 1 552 :
    - environ 40 fonctions de logique, dont une dizaine attendent les classes C++ du portage (CString, CMacGame,
      CDisplayManager, CMemBuffer) ;
    - le son ;
    - libpng et libjpeg ;
    - 98 imports du système.
  - Suite : 2 854 identiques, 3 en échec (connus).

- **Vague 12, 2026-12-09** (4 agents) : 36 fonctions de logique écrites et vérifiées par greffe :
  - collision de base et natation ; les greffes ont corrigé 8 conditions inversées avant la livraison ;
  - barres de vie, menus, sprites GLI, `AGO3_vAddPart`, `DrawToby` ;
  - méthodes C++ du jeu écrites en C (`C_WaterFx`, `C_FxList`) ;
  - chargeur JPEG avec `setjmp`.

  Couche du portage commencée dans `port/` : SDL pour la fenêtre et les entrées (décision). Édition de liens
  native : 229 symboles manquants, soit 108 imports du système, 53 fonctions du son, environ 50 méthodes AGO3 et
  C_WaterFx nouvellement appelées, 9 fonctions de la couche du portage et 6 globales. Suite : 2 877 identiques,
  3 en échec (connus).

- **Vague 13 et couche du portage, 2026-12-09** :
  - Vague 13 (3 agents) : 46 fonctions écrites, toutes vérifiées par greffe : méthodes `Init`, constructeurs et
    destructeurs des classes AGO3, `C_WaterFx`, `C_FireFx`, `C_GrassFx`, listes du générateur de sprites. Il ne reste
    que 7 fonctions de logique non écrites, dont la démo, morte sur Mac, et une `std::map`.
  - `port/` : couche système abstraite (`port/sys/r3_sys.h`, dorsal POSIX). Au-dessus d'elle :
    - fils et synchronisation Win32 ;
    - fichiers et chemins ;
    - fichiers `.ini` ;
    - classes C++ du portage Mac en C ;
    - imports lus par le TOC (`R3_IMP_<nom>`).
  - Édition de liens native : 117 symboles manquants. Ce sont surtout la fenêtre et les entrées (SDL), le son
    (interface usnd) et la vidéo.
  - Suite : 2 916 identiques, 3 en échec (connus).

- **Exécutable natif, 2026-12-09** : l'édition de liens native réussit (arm64, 0 symbole manquant).
  - Vague 14 : dernières fonctions du jeu, dont l'initialisation de l'affichage (création de Direct3D), le curseur et
    la lecture des vidéos ; `ColourFontDXTexture` et `fn_vEmptyFunction2`.
  - `port/` (tout derrière des interfaces abstraites) :
    - couche système POSIX ;
    - fichiers et chemins ;
    - `.ini` ;
    - fenêtre et entrées SDL3 (Win32, DirectInput 8) ;
    - émulation de Direct3D 8 sur une couche de rendu, dorsal null ;
    - son : interface usnd et dorsal null, catalogue dans `docs/son_usnd.md` ;
    - classes C++ du portage Mac en C (CString, CMacGame, CFile, CMemBuffer…).
  - Pas encore exécuté à cette date : le chargement des niveaux en 64 bits restait à écrire (fait depuis : « Chargeur
    natif », plus bas).
  - Suite : 2 926 identiques, 3 en échec (connus).
- **Passe 64 bits et démarrage, 2026-12-09** :
  - Vague 15 (5 agents) : 237 → 6 problèmes 64 bits, assembleur PowerPC identique pour toutes les fonctions
    (`tools/native/asmdiff.py`, garde-fou de chaque passe de portage).
  - Vague 16 : `WinMain`, création de la fenêtre principale, `fn_v_EngMain_MainInit` (le vrai démarrage, appelé par
    le `main` du portage). L'exécutable natif démarre, crée Direct3D (émulé) et s'arrête au chargement du fixe.
- **Chargeur natif, 2026-12-09 et 10** (`docs/portage_natif.md`, `tools/loader/`) :
  - étude : données des niveaux presque toutes utilisées en place, stratégie hybride (vrac laissé dans le tampon,
    structures à pointeurs recopiées en disposition native) ;
  - vagues 17 et 18 (7 agents) : schéma de types de 123 zones, 99,996 % des 1,8 million de pointeurs relogés
    typés, aucune instance rejetée ; troncatures 64 bits corrigées (variables de conception, événements sonores) ;
    traducteur de référence `translate.py` (fixe et intro_15 vers arm64, auto-vérification sans erreur) ;
  - portage : libjpeg de l'hôte, vrais modes d'affichage (SDL3), textes STR# 1004 de l'application.
  - Suite : 2 929 identiques, 3 en échec, tous expliqués :
    - `MEC_fn_vDynamicComputeAbsoluteMatrix` : mémoire non initialisée dans l'original (`MAT_fn_vCompose`, type
      tiré au hasard par le banc ; `docs/bugs_originaux.md`) ;
    - `GLI_xAdjustCameraToViewport2` : r3 non défini laissé par `sqrt`, transmis par l'appelant ;
    - `AGO_vCreateFootStep` : limite du banc. CodeWarrior passe le vecteur de 16 octets par valeur dans r5 à r8 ; la
      construction clang du banc passe un pointeur vers une copie, et le banc tire un entier pour ce paramètre.

Autres outils : `tools/disas.py MOTIF` (désassemblage annoté), `tools/leafdump.py MODULES` (feuilles regroupées
par code identique), `tools/survey.py` (appels et globales de chaque fonction), `tools/reach.py` (fonctions
atteignables : 6 782 sur 6 782 dans `build/functions.tsv` au 2026-12-12 ; 6 234 sur 6 240 avant la reconstruction
des bornes par `tools/tb_names.py`), `tools/funcindex.py`, `tools/ppcdis.py` (désassemblage llvm-mc mis en cache :
capstone ignore `fcmpo` et d'autres instructions).

Correspondance d'adresses : section de code IDA = décalage dans la section de code ; données IDA = décalage
+ 0x2c5350 ; TOC (r2) = données + 0x8000 (certaines variables sont rangées dans la zone du TOC elle-même).

## État

- 2026-12-04 : environnement complet. **Rayman 3 1.0.2 tourne dans rppc, avec son et vidéos** : vidéos d'intro,
  écran titre, menu (« 1.0.2 »), saisie du nom, premier niveau. Captures dans `docs/`.
  Pilotage : `rsession.py start`, `launch "/Applications/Rayman 3/Rayman 3"`, (premier lancement : clic sur « No »
  (607, 323) au dialogue de mise à jour), `keydown 53`/`keyup 53` (Échap) à l'écran titre, Entrée (`36 13`),
  flèches (125 = bas). Les touches doivent être tenues (~250 ms) : le jeu interroge l'état du clavier.
- 2026-12-04 : banc différentiel sous Unicorn en service ; **MTH : 12 fonctions identiques au bit près**
  (3 000 cas chacune). Compile aussi pour ARM64 et x86-64. Restent dans MTH : `MTH_fn_vInit`, les deux
  fonctions de rotation (appellent `sin`/`cos`/`sqrt`/`acos` : il faudra décider de la bibliothèque
  mathématique pour rester exact d'une plate-forme à l'autre), et trois copies en double (`_0`).
- 2026-12-04 : feuilles des modules du moteur (MTH, HIE, GEO, COL, SECT, WP, CAM, MAT, MEC, PLA, GMT, GLI, TEX,
  IPT, INO, INT, ISI, GAM, CS, PCS, MC), quatre agents en parallèle pour une partie ; premières fonctions avec
  globales et appels (pile de matrices HIE, plan lointain GEO, état de chargement GAM). Suite complète
  (`difftest2.py -n 500`) : **352 fonctions d'origine identiques au bit près, 0 en échec**, 3 sautées (noms non
  décorés : `MAT_fn_bHasScale`, `MAT_fn_p_stGetTranslation_Handle`, `MAT_fn_vSetTranslation`).
  Journal : `build/suite.log` ; avancement : `tools/status.py`.
- 2026-12-04, vague 2 (fonctions avec appels et globales des modules à préfixe, sans import ni appel indirect ;
  cinq agents et leurs sous-lots) : suite complète (`tools/suite.py -n 200`), voir `build/suite/bilan.txt`.
  Résultat (avec `-fwrapv` et le banc corrigé) : **979 fonctions d’origine identiques au bit près, 0 en échec,
  142 non vérifiées** (aucun tirage sans faute dans l’original : état global réaliste à fournir).
- À ranger : code regroupé dans un seul .c par les agents pour contourner un défaut du banc corrigé depuis
  (col.c, cam.c, gli.c, hie.c, mec.c, geo.c, fil_list.h).
- 2026-12-04 : banc sur états réels (captures dans le niveau de la sauvegarde) : **65 fonctions capturées, 65
  identiques sur état réel**. Deux vraies erreurs de traduction trouvées et corrigées, que le banc aléatoire laissait
  passer : deux conditions inversées (lecture de `bf eq` à l'envers) dans `HIE_fn_vSendCharacterToViewport` (ombre
  dynamique : choix selon le résultat du découpage) et `HIE_fn_SendListOfFakeInstanceToViewport` (drapeau +0x540 posé
  si la globale à 0x1f89e0 est nulle). Les autres écarts venaient du banc (Unicorn appelle le crochet d'interruption
  avec le PC déjà avancé : passerelle OpenGL lue une entrée trop loin ; tampons de sortie de glGet* ; restes de pile).
- Prochaines étapes : capturer TOUTES les fonctions recompilées en jeu (les conditions inversées passent le banc
  aléatoire) ; capturer les fonctions non encore appelées (son, cinématiques…) ; appels indirects
  (pointeurs de fonction CFM : vecteurs de transition) ; imports restants (sprintf…, Toolbox, IndirectX) ; fonctions
  sans nom (sub_…) appelées ; module son usnd (C++) ; fonctions sans préfixe (IA : `fn_p_st…`, ~2 900).
- 2026-12-04, captures en jeu de toutes les fonctions recompilées (1 124 adresses ; `$R3ENV/snap` : partie
  jouée, premier niveau et changement de niveau ; `snap_r2` : lancement ; `snap_r3` : menus, partie et sortie par
  script) : **768 fonctions capturées, 738 identiques sur état réel**, 5 écarts propres au banc (octets de pile
  jamais initialisés recopiés par l'original dans un objet : `SND_fn_lCreateMicroSound`, `SND_fn_vSetRetMicroSound`,
  `SND_fn_s32AddVolumeLineSound`, `GAM_fn_vReadUbiIniFileForGame` via `sscanf` sur chaîne vide ; f1 non défini de
  `GLI_xSetMaterialTextureScrollingOnOff`), 24 non vérifiées (original en faute : initialisations et fermetures),
  1 sautée (`MAT_fn_vSetTranslation`). Six vraies erreurs corrigées : `CINE_fn_bIsCinePlaying` (fin de fonction prise
  pour du code mort), `CAM_fn_vConstraintMoveCutAngles` et `CAM_lHaveITakeSThgIntoTheMug` (conditions inversées),
  `GLI_DRV_vComputeFogEffect` et `GLI_vFogOff` (pointeurs de paramètres de brouillard pris pour des versions),
  `GLI_vDoMaterialSelectionForSpriteGenerator` (bit chroma key inversé). Suite aléatoire inchangée : 979 identiques,
  0 en échec. Non capturées (356) : manette et retour de force, outils (calcul d'éclairage, caméra de mise au point,
  écran partagé, démo), commandes appelées par pointeur depuis les scripts, création d'objets du chargement texte
  (le jeu charge ses niveaux en binaire). Liste : `build/snap_targets_rest2.txt`.
- 2026-12-04 : appels par pointeur de fonction suivis par les deux bancs (`tools/icall.py`). Premier module de l'IA
  (`src/ai`) : tables de conditions, fonctions, procédures, opérateurs, et répartition de l'interprète
  (`fn_p_stEvalTree`, `fn_p_stEvalCondition/Operator/Function/Procedure`) ; types `tdstNodeInterpret` et
  `tdstGetSetParam` déplacés de cam.h. Suite aléatoire : **988 identiques, 0 en échec, 142 non vérifiées** ; rejeu
  des captures inchangé (les fonctions CAM qui appellent `fn_p_stEvalTree` passent maintenant par la version
  recompilée et ses appels indirects : identiques). Appel système (`sc`) toujours traité comme une faute : le
  simuler (mach_msg, write) fait boucler les bibliothèques. Restant sans préfixe (IA surtout, hors libpng/libjpeg) :
  1 434 groupes testables (`fundump.py --indirect -`).
- 2026-12-07, vague 3 (IA, quatre agents en parallèle, un dossier chacun : `src/ai_fn1` conditions/fonctions/
  procédures, `src/ai_fn2` procédures/opérateurs/champs, `src/ai_interp` moteur de l'interprète, listes,
  variables de conception, caméra shooter, `src/ai_engine` côté moteur : ensembles de collision, zones, objets,
  états, pause, scores, menu 2D, téléportations) : ~980 fonctions de plus. Suite complète : **1 879 fonctions
  d'origine identiques au bit près, 0 en échec, 265 non vérifiées** (à capturer en jeu). Banc : r3 non comparé pour
  une fonction sans préfixe hongrois déclarée void en C ; tables de sauts et de pointeurs de code jamais tirées au
  hasard ; adresse de pile recopiée des deux côtés tolérée. Restent de gros morceaux (`fn_p_stAffectOperator`,
  `fn_vEngine`, calcul des images d'animation, menu 2D, collisions de l'IA, caméras Mario/Back) et les fonctions
  qui appellent du code sans nom ou des méthodes C++.
- 2026-12-07, captures en jeu de la vague 3 (`snap_r4` : lancement, menus ; `snap_r5` : sauvegarde D, chargement,
  mort de Rayman, ~10 min de déplacements par script) : **522 fonctions de plus capturées, 495 identiques sur état
  réel**, 3 écarts propres au banc (code d'origine non recompilé qui lit une zone de pile jamais remplie :
  `SND_fn_lCreateMicroSound` via `fn_vAddMicro`/`fn_vMicroInit`, et le débit d'affichage demandé au pilote par un
  appel natif non exécuté dans `GLI_DRV_vFlipDeviceWithSyncro` via `fn_v_EngMain_GlobalInitAfterCreateFrame`),
  14 non vérifiées (le relevé de ce jour ne détaille pas les 10 autres). Capture arrêtée faute de place : le disque Crucial_X8 est plein (l'image `r3env` ne peut plus
  grossir). Restent ~890 cibles jamais atteintes (`build/snap_targets_ai2.txt` moins `snap_r5`).
- 2026-12-07 : types définis en double réunis (une définition par structure, voir « Structures » : `gam_object.h`,
  `gam_engine_struct.h`, `ai.h`, `*_types.h` de CS, CAM, DNM, WP ; `GLD_tdstViewportAttributes`, `GEO_tdstColor`,
  `tdstCheapCharacterList`) ; un seul nom pour g_stEngineStructure (`GAM_g_stEngineStructure`) et pour quelques
  autres adresses à deux noms. Aucun changement de code machine (désassemblage de tous les objets comparé avant et
  après). Suite : 1 879 identiques, 0 en échec, 265 non vérifiées ; captures inchangées (snap 645/2/18, snap_r2
  74/3/3, snap_r3 19/0/3, snap_r4 361/3/12, snap_r5 134/0/2). Alias restants : `GAM_g_ulDetailsValue` (premier
  champ de `GAM_g_stOptions`), `Mmg_`/`MMG_g_a_p_stBlockInfo…` et `GAM_g_stMicroList`/`GAM_g_p_stMicroInfo`
  (interprétations différentes, non tranchées).
- 2026-12-07/08, vague 4 (quatre lots en parallèle : `jeu` — PLD, RND, MNC, chargement de GAM, SAV2, FIL, VID, TXT,
  TFMT, IPT, INO, AGO, côté moteur des personnages ; `moteur` — MAT, CAM, GMT, DNM, MEC, MTH, WP, COL, INT, petits
  modules ; `ia1` — interprète et procédures restantes de l'IA ; `affichage` — GLI, GLD, GLIDX8, TEX, GEO, VIG, HEA,
  WAT, SHW, PIC, LUM, M2D), avec les appels aux bibliothèques du système. La session a planté en fin de vague (disque
  système à 240 Mo, mémoire d'échange pleine, cause extérieure au projet) ; reprise le 2026-12-08. Banc revu (voir
  « Bancs ») : résultats des gestionnaires d'import enfin rendus (`li r3,0` les écrasait), type de retour d'après
  le C quand il contredit le nom, faute de l'original seul = indécidable, chaînes comparées par leur texte, pile et
  **tous les registres** remis à zéro à chaque exécution (r11-r31, flottants, CR, CTR, XER, FPSCR fuyaient d'un
  tirage à l'autre), cache par empreinte, parallélisme, réserve de mots aléatoires, abandon des fonctions qui
  bouclent (50 tirages) et budget de 120 s par copie, garde-fous mémoire. Suite complète en 7 min 40 s sans cache.
  Vrais écarts corrigés : `GEO_fn_vAddObjectToSphere` (liste de points lue une fois avant la boucle),
  `IPT_fn_vResetInputEntry` (condition du rappel inversée : `bf eq`), `RND_fn_lGetLongRandomValue` (taille de la
  table relue après l'écriture de l'indice), `fn_p_stCode4LitCentreZDx`/`DimensionZDx` (`stArg` lu non initialisé
  par `fn_p_stEvalTree`). Suite : **2 248 fonctions d'origine identiques, 0 en échec, 349 non vérifiées** (dont 14
  arrêtées par le budget, 3 qui bouclent). Restent à faire d'après les rapports des agents : ~200 groupes du lot
  `jeu`, ~70 du lot `moteur` ; fonctions sautées (méthodes C++, code sans nom : `build/functions.tsv` ne nomme pas
  0x15bbc0 `Mmg_fn_v_SetModeAlloc`, 0x170470, 0x1705b0, qui bloquent une trentaine de groupes dont HMU).
- 2026-12-08, vague 5 (cinq lots en parallèle sur la table de fonctions reconstruite : `ia` — opérateurs, fonctions
  et procédures restantes de l'interprète ; `jeu` — variables de conception, objets sonores, menu 2D (sélection,
  options), allocation, démos ; `moteur` — CAM, MEC (murs, sol, falaises), COL, DNM (caméra) ; `affichage` — AGO2
  (particules), créateurs `CreateType…AGO`, AGO3, GLI, ISI, LNK, nouveau dossier `fx` (eau, feu, herbe) ;
  `systeme` — nouveaux modules `mmg` (blocs mémoire) et `erm` (erreurs), HMU (malloc/free/realloc), mots-clés
  IPT, retour de force INO, multi-écran GAM, SAV2, FIL, traitements par lot de l'IA) : ~400 groupes. Suite :
  **2 579 fonctions d'origine identiques, 1 en échec, 409 non vérifiées** (suite complète en 171 s, cache compris).
  Fusion : `AI_g_ucExecuteVariableFlag` (0x24beb8) renommée `GAM_g_szRootDirectory` (c'est le répertoire racine,
  préfixe de tous les chemins « %s\\%s ») ; doublon `EngMain_g_stMainInfo` retiré. Échec ouvert :
  `MEC_fn_vDynamicComputeAbsoluteMatrix` (2 cas sur 200 : un mot vaut 0 dans l'original et une adresse de la pile
  dans la version recompilée, copié par un gestionnaire Python depuis la pile ; la mise à zéro de la matrice locale
  n'y change rien ; cause non établie alors, établie ensuite : mémoire non initialisée dans l'original,
  `MAT_fn_vCompose` avec un type tiré au hasard par le banc, `docs/bugs_originaux.md`). Leçons des agents : le banc aléatoire laisse passer les conditions
  inversées sur des valeurs rares (types 7/8, souris disponible) — trois lots en ont trouvé et corrigé ; captures en
  jeu prioritaires pour IPT, INO, MEC, AGO. Limites du banc relevées : `GlobalAlloc` rend 0 (Mmg seulement testé
  sur son chemin d'erreur), structures passées par valeur non gérées par les raccords. Restes : caméras shooter
  (la structure `CAM_Shooter` doit passer dans un en-tête), gros morceaux de l'IA (`fn_p_st3DProc`, joystick Mario,
  textes, crédits), boucle de jeu et gros du menu 2D, animations, WAT/SHW, dessin GLI, INO/FIL/TFMT/TXT, tout SND
  (méthodes C++).
- 2026-12-08, captures en jeu (partie jouée dans la fenêtre, plusieurs niveaux ; cibles : les 1 791 copies jamais
  vérifiées sur état réel) : `snap_v6` (715 instantanés) puis, après un nouveau « clavier mort » en mode fenêtre,
  `snap_v6b` (525, cibles restantes) : **670 fonctions capturées, 560 identiques sur état réel**. Vrais écarts
  trouvés et corrigés : `GLI_xCreateMaterial` (diffuse écrite dans G, B, A au lieu de R, G, B : un champ de trop),
  quatre créations de tampons DX8 (`GLI_lpCreate…ForShadowVol`, `…ForSpriteGenQuads`, pluie : condition
  `IsTnLHardware` inversée, `bf eq`). Rejeu de `snap_r2` : `GEO_fn_vInitBoundingVolumeMaterial` réparée par la même
  correction. Écarts propres au banc : copies de pile jamais initialisée par le code d'origine (micros SND,
  `GAM_fn_vReadUbiIniFileForGame`, `GLI_fn_vSetAdapterIdentifierByName` après un `sscanf` qui échoue,
  `fn_v_EngMain_GlobalInitAfterCreateFrame`), f1 non défini de `GLI_xSetMaterialTextureScrollingOnOff`, et
  **appels par la table de méthodes vers la bibliothèque d'émulation Direct3D du portage avec un réel** (le stencil
  de `glClearStencil` mal placé : `GLI_DRV_vClearDevice`, `GLI_ClearZBufferRegion`, `GLI_fn_vClearStencilBuffer` ; le
  raccord ne connaît pas la signature hors du fragment ; disparaîtra avec la couche d'abstraction du rendu). Tranchés ensuite par
  une trace des écritures (`R3_TRACE_ADDR=adresse` ou `début:fin` pour `snaptest.py` : chaque écriture qui touche la
  zone, avec pc et lr, dans l'exécution d'origine puis la recompilée) : deux conditions inversées de plus (`bf eq`
  après `clrlwi.` ou `cmplwi 0`), que le banc aléatoire passait : `fn_vReinitAnimsStackSizes` (l'original n'écrit 0
  que dans des tailles déjà nulles : sans effet, reproduit, « sic ») et `fn_vInitObjectsWhenPlayerChangeSector`
  (réinitialise les secteurs qui ne sont PAS dans la liste d'activité du nouveau secteur). Banc : un import non résolu dans un instantané ne fait plus planter le
  rejeu ; une fonction au préfixe « x » déclarée `void` en C n'a plus son f1 comparé.
- 2026-12-08, vague 6 (cinq lots : `cameras` — initialisations des caméras shooter et leurs procédures, visibilité,
  vitesses, obstacle de caméra ; `moteur` — graphes de waypoints, COL statique, GEO, IPO, MTH, SECT/SCT, MOR ; `ia` —
  `fn_p_st3DProc`, crédits, sauvegarde, textes, visée SPO ; `jeu` — interpolation des animations, allocation statique,
  persos « always », animations du menu 2D, boucle principale ; `affsys` — périphériques INO, FIL, dessin 2D et
  brouillard GLI, TFMT, SHW, SAV2, GLD) : ~140 groupes. Avant : structure `CAM_Shooter` déplacée dans
  `src/ai_interp/cam_shooter.h`. Suite : **2 669 fonctions d'origine identiques, 2 en échec, 448 non vérifiées**
  (échecs : `MEC_fn_vDynamicComputeAbsoluteMatrix`, ouvert, expliqué depuis par `MAT_fn_vCompose` ; `GLI_xAdjustCameraToViewport2`, r3 non défini laissé
  par un `sqrt` de la bibliothèque, transmis par ses appelants : indécidable). Rejeu de toutes les captures : un écart
  nouveau sur état réel, **`COL_fn_vAddInStaticCollisionTable`** (vague 6, vu via `CAM_lHaveITakeSThgIntoTheMug` dans
  `snap`) : quatre obstacles insérés des deux côtés, mais l'original décale la table pour trois d'entre eux et la
  version recompilée les ajoute à la fin ; constantes, décalages et adresses vérifiés identiques ; tranché ensuite : condition
  inversée (`bf eq` après `cmplw` : le décalage n'est réduit de un que si les adresses sont ÉGALES, garde-fou contre
  le débordement de la table statique), prise par l'agent pour un bug de l'original. Même erreur de classement pour
  `fn_p_st3DProc` (procédure 172 : la suite n'est faite que si le super-objet du canal est NON nul ; un second test inversé,
  perso désigné ≠ perso de l'ultra-opérateur, trouvé ensuite par la capture moor_60). Les deux entrées
  sont retirées de `docs/bugs_originaux.md`. Bugs de l'original de la vague ajoutés à
  `docs/bugs_originaux.md` (24 entrées). Restes : modes des caméras shooter (`fn_MarioMode`, `fn_BackMode`,
  `fn_StrafeLockMode`), gros MEC (obstacles sol/escalade, mécanique de base), joystick Mario, `fn_vEngine` (vue
  `CINE_tdstCineList_` à trancher), dessin GLI (sélection des textures, tampons DX8, ombres, sprites du monde), WAT,
  AGO, textes, menu 2D (dessin des pages), démos. À cibler en capture : tout le dessin GLI et les fonctions de la vague
  (aucune n'a encore d'instantané).
- 2026-12-08, audit indépendant de `docs/bugs_originaux.md` (un agent, chaque entrée relue dans l'assembleur avant
  sa description) : 46 entrées, 2 fausses (`DEMO_fn_vLoadFromFile` : Annuler quitte le jeu, pas de boucle sans fin ;
  `fn_iAppendKey` : lit exactement (bits + 7) / 8 octets), 1 condition inversée du C de plus prise pour un bug
  (`TFMT_pszReadNextChar`, corrigée ; le banc ne distinguait pas les deux versions), 7 descriptions précisées, les
  autres confirmées par leur branchement. `IPT_g_a_stJoyButtonCodes` : 76 entrées (et non 44). `snaptest.py`
  accepte `--json /dev/null`.
- 2026-12-08, lot `sav` (un agent) : fonctions de disque du module SAV2 écrites (`SAV2_fn_bReadAllFromDisk`,
  `SAV2_fn_bReadHeaderFromDisk`, `SAV2_fn_bSaveAllOnDisk`, `SAV2_fn_bRemoveSaveFromDisk`, `fn_vMyFinishWrite`) :
  identiques au banc (chemins sans fichier seulement : `fopen` rend 0 au banc ; `fn_vMyFinishWrite` vérifiée sur
  tampons aléatoires), et vérifiées hors banc par une compilation native avec une couche de portage de test :
  lecture puis réécriture des cinq sauvegardes du joueur et d'un fichier synthétique (tous les types de champs,
  plages de plus de 127 octets) identiques à l'octet près. `CByteSwap` (ZonicLib) désassemblée : le portage Mac garde
  le format petit-boutiste du PC, sauf les vecteurs et les noms de 2 ou 4 octets. En-tête `SAV2_tdstHeader` nommé
  d'après le gabarit du portage. Format : [`docs/format_sauvegarde.md`](format_sauvegarde.md) ; outil
  `tools/savetool.py` (aller-retour exact sur les cinq sauvegardes).
- 2026-12-08, essai en jeu d'une sauvegarde générée par `tools/savetool.py` (copie de K avec `szLevelName` =
  « Moor_00 » et `MaxIndCurrentEnv` = 4, rangée sous un nouveau nom puis retirée) : le jeu la liste, la charge et
  démarre dans Moor_00 (4e monde). Les bits de `global save` (pouvoirs, événements) restent à identifier pour un état
  pleinement cohérent. Suite : 2 674 identiques, 2 en échec, 448 non vérifiées.
- Bilans suivants : dans « Bancs » ci-dessus, par vague. Dernière suite complète (vagues 17 et 18, 2026-12-10) :
  2 929 identiques, 3 en échec, tous expliqués. Depuis, les vagues 21 et 22 et les corrections du portage natif
  ont été vérifiées fonction par fonction (`tools/difftest2.py`), sans nouvelle suite complète. L'état du portage
  natif (rendu Vulkan, son SDL3, vidéos ; premiers mondes joués, mais boss, niveaux bonus et mondes après Wood_11 pas
  encore essayés) est dans `docs/portage_natif.md`.
