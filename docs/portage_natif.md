# Portage natif 64 bits : ce que le code devra adapter

*[English version](en/portage_natif.md)*

> Dans cette documentation, « portage natif » désigne le code C de la décompilation fonctionnelle (`src/`), compilé pour
> une machine actuelle avec les couches de `port/`. Ce n'est pas une recompilation statique : aucun code machine n'est
> traduit automatiquement.

Inventaire du 2026-12-08 sur src/ (95 000 lignes), par compilation clang pour x86_64, aarch64, i386 et armv7 avec les
avertissements de conversion pointeur ↔ entier. Les données de jeu sont traduites au chargement
(voir `donnees_jeu.md`) ; ce document couvre ce qui reste à adapter dans le code.

**Au 2026-12-08, src/ ne compilait pas en 64 bits** : 34 `_Static_assert(sizeof)` échouaient. Depuis la vague 15
(2026-12-09), il compile et tourne en natif arm64 ; il reste 3 problèmes 64 bits connus, tous dans `src/mnc/mnc.c`
(`tools/check64_base.txt`). Les sections ci-dessous sont l'inventaire de départ ; leur état est dans les sections
datées qui suivent.

## Établi

- **Ordre des octets : presque rien.** Le C lit des champs, pas des octets d'un mot ; aucun champ de bits (le PC
  teste les mêmes masques aux mêmes décalages). Les retournements explicites du Mac (`CByteSwap`, `ApplyTemplate`)
  convertissent tous du petit-boutiste vers l'hôte : sur hôte petit-boutiste, `R3_ByteSwap*` ne fait rien. À passer
  par des macros `R3_ReadLE16/32` : lecteurs GF hors .cnt (fil.c:755) et démos (demo.c:176-211).
- **Disposition** : les 477 `R3_CHECK_OFFSET` et 90 `sizeof` tiennent sur i386 et armv7 ; seule la taille des
  pointeurs change la disposition. En 64 bits, 372 vérifications de décalage échouent sur 131 structures.
- **Pointeurs dans des mots de 32 bits** (226 conversions, 90 % dans l'IA) :
  - `tdstNodeInterpret.lParam` et `tdstGetSetParam.uParam.lValue` (ubiS32) portent des pointeurs (refs.c,
    cam.c:1076, sons.c:73…) ; les nœuds de l'IA sont des données : nœud élargi ou table de handles de 32 bits ;
  - mémoire des variables du concepteur : `fn_ulSizeOfDsgVar` (ai_interp/dsgvar.c:262) compte 4 octets par pointeur,
    décalages `ulOffsetInDsgMem` lus du fichier : à recalculer au chargement ;
  - allocateurs MMG (mmg.c:145-157), ai_engine/memory.c, AGO2 : chaînage en ubiU32 ;
  - `SND_tduRefEvt` = ubiU32 contenant un pointeur (snd.h:15).
- **Unions dans les données** : `IPT_tduKeyWordParam` (ipt.h:32) et `lParam` : à convertir élément par élément selon
  le type, pas avec un gabarit unique.
- **Tailles et décalages en dur** (une vingtaine) : blocks.c:18-21 et 50, blocs_objet.c:89-114, gli_dx8.c:2013,
  copies de 0x70 octets (gli.c:1374, 2479, 2764), systeme.c:171-172, misc.c:505-506, anim.c:238, hie.c:1529,
  gam_viewport.c:381, cam_shooter.c:378, cam.c:3796 ; tableaux d'octets tenant lieu de structures (sect.h:69-72 lus
  dans zdx.c:441, 546, 661 ; gam_object.h:255).
- **Arithmétique modulo 2³²** imitée par fidélité (always.c:22, gli.c:840, isi.c:36, geo.c, col.c, hie.c) : boucles
  ordinaires en natif.
- **ABI** :
  - `long` (49 occurrences, hors structures) : correct en LP64, pas sous Windows 64 bits ;
  - `char` simple (une trentaine d'endroits, ex. `cChannel` comparé à 255) : le banc compile pour powerpc-linux,
    char NON signé ; x86 et arm64 Apple ont char signé. Le build natif doit garder la sémantique vérifiée
    (`-funsigned-char`, ou types ubiU8/ubiS8 explicites) — à confirmer contre le comportement de CodeWarrior ;
  - libm (sin, cos, atan2, pow… ~100 appels) : résultats différents de MSL au dernier bit ;
  - protection.c:34 et 97 lit des mots de l'exécutable : à neutraliser ; functions6.c:93 lit un octet d'un pointeur
    de fonction.

## Priorités proposées

1. Pointeurs dans les données de l'IA (nœuds, valeurs, dsgvar, SAI) : types dédiés et accesseurs, ~200 lignes.
2. Disposition : `R3_CHECK_OFFSET` réservé à la disposition du fichier ; disposition native vérifiée par `offsetof`
   dans le traducteur ; tailles en dur remplacées ; allocateurs en `uintptr_t`.
3. Unions dans les données, converties selon le type.
4. Petits points : lectures petit-boutistes, char, `uintptr_t`, protection, astuces modulo 2³².
5. Détection automatique dans le banc : build x86_64/aarch64 avec
   `-Werror=pointer-to-int-cast,int-to-pointer-cast,int-conversion -Wshorten-64-to-32` et `R3_CHECK_OFFSET` forcé,
   plus un build i386 pour garantir que seuls les pointeurs changent la disposition.

## À vérifier

- index compressés des octrees (col.c:914, int.c:854) : même flux sur PC, seul le compte à retourner ?
- relecture de `MNC_g_ulLastChecksum` (somme des mots du .lvl brut, dépend de l'ordre des octets) ;
- signe de `char` dans CodeWarrior pour les cas non couverts par le banc.

## Chargement d'un niveau : ce qui dépend des pointeurs et de l'ordre des octets

Relevé de la vague 9 sur `PLD_fn_vLoadLevel` (0x160bc0, `src/pld/pld_load.c`, vérifiée sur 15 scénarios construits).
C'est la liste de travail du futur chargeur natif.

1. **0x160d48 / 0x160e68** : premier mot de la zone de transition = pointeur (gestion des fenêtres).
2. **Copies brutes pilotées par `PLD_g_stBinaryInfo`** (table des tailles du fichier, à traduire champ par champ) :
   0x160d64 / 0x160e7c / 0x161924 (`uwList604Size`, ancre de 12 octets : 2 pointeurs et un nombre), 0x16165c
   (Always), 0x1616f8 (ObjectTypes : 3 ancres), 0x16180c (familles), 0x161894 (persos toujours actifs), 0x161adc
   (SAI : 2 pointeurs), 0x161c88 (matrices des persos du fixe : réels seulement) ; 0x1617f4 saute 12 octets.
3. **0x160de0 / 0x160efc** : `PLD_tdstTransitionWorlds`, 5 pointeurs et un mot rangé dans
   `GLI_BIG_GLOBALS->ulUnknown5a594` (pointeur ou valeur : à établir).
4. **0x160f70, 0x161b78** : objets de transition (un nombre et 3 pointeurs, dans deux ordres différents).
5. **0x161030** : en-tête du niveau (mots +0x00 somme de contrôle, +0x10 version des données, +0x44 drapeau ;
   l'adresse +0x14 est gardée telle quelle comme date) ; **0x161138** : chemin de la vignette, `uwCharSize` × 1024
   octets — 260 sur PC, seule différence de disposition Mac/PC.
6. **0x1612e8** : mot de 32 bits dont seul l'octet faible est gardé (`GAM_g_bFreezeEngineAtReinit`) : retourner le
   mot avant de tronquer.
7. **0x161338 / 0x1613e8 / 0x161440** : nombre n, (1024 − n) pointeurs de textures, (1024 − n) canaux sur 32 bits.
8. Pointeurs isolés : 0x1614b4 (carte d'éclairage), 0x1614d8 (BIG+0x5a594), 0x161510 / 0x161578 / 0x1615e0
   (5 mondes), 0x161638 (sous-carte), 0x161778 (4 pointeurs), 0x1617e0, 0x1619c8.
9. **0x1619dc** : bloc de 52 octets `PLD_tdstLevelMisc` (mots, pointeurs, 2 octets + 2 de bourrage, identifiants,
   nombres, pointeur de table).
10. **0x161bcc** : nombre puis pointeur de matériaux ; **0x161c28** : pour chaque perso du fixe, pointeur, matrice
    de 84 octets (21 réels), mot, octet et 3 de bourrage.
11. **0x162098 / 0x162280** : banques d'animations (`PLD_fn_vReadAnimationsBanks`) : emplacements de 20 octets avec
    un pointeur à +8, puis des mots ; les zones de banque de famille commencent par 44 octets sautés.
12. **0x1623ac / 0x1623e8** : **décalages en octets non relogés** (absents du `.ptr`) : chaque mot désigné contient
    un identifiant sur 32 bits remplacé sur place par un pointeur (`PLD_tduSoundEventSlot`). En 64 bits : traduire
    les décalages et élargir les emplacements.
13. **0x160c34** : `PLD_g_p_vFixMemory`, blocs de 24 octets (`PLD_C_ulSavedLinksSize`) = liens de hiérarchie
    (5 pointeurs et un nombre), remplis probablement au chargement du fixe : à remplacer par `sizeof` des liens natifs.
14. Décalage en dur : `VIG_g_stVignetteStructure.szVignetteName[1024]`, seconde moitié d'un champ de 0x800 octets.

## Squelette natif (2026-12-09)

`tools/native/build.sh [DOSSIER]` compile tout `src/` pour arm64 (macOS), tente l'édition de liens et classe les
symboles manquants (`tools/native/inventory.py` → `build/native_inventory.tsv`, `build/native_missing_functions.tsv`).

**Compilation : les 238 fichiers compilent**, à une réserve près : 31 structures ont une taille figée par un
`_Static_assert` à leur taille 32 bits. Ces assertions sont neutralisées pour ce squelette seulement.
- Liste : `static_sizes.txt` dans le dossier de sortie.
- Exemples : `HIE_tdstSuperObject` 128, `GEO_tdstGeometricObject` 92, `GLI_tdstZNodeBlock_` 176 132,
  `LNK_tdstLinkActor` 5 304, `AI_tdstBatchEntry_` 36.
- Ce sont des tailles d'allocation écrites en constantes, ou des tableaux de blocs. En 64 bits, il faudra `sizeof`, ou
  une disposition traduite au chargement pour les structures lues dans les fichiers.

**Édition de liens : 1 552 symboles non définis**, aucun symbole en double.

| Catégorie | Nombre | Ce qu'il faut |
|---|---|---|
| Globales de l'original | 1 218 | Générateur depuis la section de données du fragment. 214 seulement ont une valeur initiale non nulle ; 45 contiennent des pointeurs relogés (≈ 2 100 vers les données, ≈ 900 vers le code : tables de fonctions) ; 41 font 4 Ko ou plus. |
| Fonctions du jeu non écrites | 241 | Voir ci-dessous |
| Imports du système | 85 | Couche du portage : Win32 (fenêtres, GDI, registre, fichiers .ini, fils, sections critiques, horloge), D3DX (textures). Le Direct3D 8 lui-même passe par des objets COM, pas par des imports. |
| Services `R3_…` | 7 | `R3_New`/`R3_Delete`, `R3_MemMove`, `R3_ByteSwap…`, `R3_Unlink` : triviaux. |
| Autre | 1 | `GAM_g_szVignetteCntName`, globale absente des registres. |

**Les 241 fonctions non écrites, par famille :**

| Famille | Fonctions | Octets |
|---|---|---|
| Logique du jeu, à écrire | 135 | 147 168 |
| Son, couche usnd : interface seule | 53 | 14 640 |
| libpng et libjpeg : à lier, pas à décompiler | 34 | 11 152 |
| Affichage et fenêtre, couche du portage | 15 | 2 784 |
| Vidéo, couche du portage | 4 | 2 816 |

Dans la logique du jeu, les plus grosses sont :
- `AGO_vAddParticleContd`, `AGO3_vAddPart`, `AGO_vDisplayPart`, `AGO_vCreatePart` (particules) ;
- `GLI_fn_vCreateSpecialValueForElementOfObject` ;
- `DrawToby` ;
- `MEC_fn_vCollideBaseMechanic`, `MEC_fn_vSwimObstacleManagement` ;
- **`PLD_fn_vLoadFix`** (chargement du fixe) ;
- `GLI_vDisplayLifeBars`, `GLI_vDisplayBigBossLifeBars` ;
- `fn_vInitMenuPages`, `PLA_fn_bDoAnimPlayerForCharacter`, `fn_vOneTrame` (trame du moteur) ;
- `DEMO_fn_vReadAndTreatAllExtendedFlag`, code mort.

Le banc ne les voyait pas manquer : il appelle l'original pour toute fonction non recompilée.

## Couche du portage (`port/`, commencée le 2026-12-09)

`port/` n'est compilé qu'en natif (`tools/native/build.sh`). Il est lié à la vraie libpng et à la vraie libjpeg.

**Couche système** (`port/sys/r3_sys.h`, décision du 2026-12-09) :
- fils, verrous, conditions, attente et horloge passent par cette interface, avec un dorsal par plate-forme :
  `port/sys/posix/` aujourd'hui ;
- certaines plates-formes ne créent de fils que par une API propriétaire (PS Vita : `sceKernelCreateThread`…). Le
  reste du portage, l'émulation Win32 comprise, n'appelle donc jamais pthreads ni l'API d'une plate-forme ;
- le dorsal se choisit à la construction : `R3_SYS=posix tools/native/build.sh` ;
- pile minimale des fils : 8 Mo, à cause des 426 Ko locaux de `GLI_vSendEITToSpriteGenerator`.

**Fils et temps Win32** (`port/win32_sync.c`, sur la couche système) :
- `CreateThread`, y compris les fils créés suspendus ;
- sémaphores, dont celui de dessin, créé par `R3_hCreateSemaphore` ;
- sections critiques réentrantes ;
- `WaitForSingleObject`, `Sleep` ;
- `timeGetTime` et le compteur de performance. Le compteur est rangé mot fort d'abord, comme le portage Mac
  (`_stTimerCount`) ;
- `GetLocalTime`, les chaînes Win32, `GlobalAlloc`.

**Fichiers et chemins**, sur la couche système, qui porte aussi les primitives de fichiers, de dossiers et
d'emplacements :
- `port/r3_path.c` : traduction des chemins à la Windows. Elle gère le lecteur, `\` et `/` mêlés, et un dossier
  courant virtuel (`chdir`, `getcwd`, `SetCurrentDirectoryA` ne changent jamais celui de l'hôte). La casse est
  résolue composant par composant.
- Exécutable virtuel `C:\Rayman3\Rayman3.exe`. `\Rayman3\…` correspond au dossier des données (`R3_DATA_DIR`,
  sinon le dossier de l'exécutable). `\Rayman3\SaveGame` et `\Rayman3\Options`, ainsi que tout autre chemin
  absolu, correspondent au dossier de l'utilisateur (`R3_USER_DIR`, sinon `~/Library/Application Support/Rayman3`
  ou le dossier XDG).
- `port/win32_files.c` : `fopen` et apparentées, `_open`/`_read`/`_close`/`_filelength`, `FindFirstFileA`,
  `_findfirst` de MacDoze, `GetModuleFileNameA`, `GetVolumeInformationA`.
- En natif, `src/platform/r3_port.h` renomme les fonctions de fichiers du jeu en `R3_fopen`… (section `R3_NATIVE`).
  La bibliothèque C de l'hôte reste intacte pour libpng et les autres.
- Les noms décorés des classes C++ du portage (`R3_GetMacGame`…) ne servent qu'au banc : en natif, `port/` définit
  le nom lisible.

**Fenêtre et entrées** (SDL3, décision du 2026-12-09) :
- `port/host/r3_host.h` : interface de l'hôte (fenêtre, modes de l'écran principal, événements, clavier en codes
  DIK, souris, manettes, vibration). Les modes plein écran de l'écran (tailles distinctes, au moins 640 × 480) sont
  ceux que proposent `CDisplayManager` et l'énumération des modes du faux Direct3D ; sans écran (pilote « dummy »),
  une liste par défaut. Dorsal `port/host/sdl3/`, choisi par `R3_HOST` dans `tools/native/build.sh`. Rien d'autre que le
  dorsal n'appelle SDL.
- `port/win32_window.c` : messages, `GetAsyncKeyState`/`GetKeyState`, `MapVirtualKeyExA`/`ToAsciiEx` (tables
  DIK ↔ touches virtuelles, caractère selon la disposition de l'hôte), curseur, titre, rectangles. Le GDI (image de
  restauration à la reprise du focus) est sans effet.
- `port/dinput8.c` : DirectInput 8 aux places des tables de méthodes du jeu (`src/ino/ino.h`).
  - Appareils : un clavier, une souris, et une manette par manette de l'hôte, avec plage et zone morte des axes.
  - Force constante rendue par la vibration de l'hôte.
  - GUID et formats `c_dfDI*` servis comme imports `R3_IMP_…`.
- `port/glue/r3_glue.c`, colle côté jeu, compilée avec les en-têtes de `src/` : `main`, qui fait ce que faisait
  CMacGame avant d'appeler `WinMain` (vague 16, `src/main/main_v16.c`) : le vrai démarrage du jeu (fenêtre,
  sémaphore de dessin, initialisations, Direct3D, boucle principale). Le focus est reporté à chaque `PeekMessageA` ;
  la fermeture de la fenêtre devient un `WM_CLOSE` passé à la procédure du jeu.

**Rendu** (`port/render/r3_render.h`, refondu le 2026-12-10 d'après le relevé des appels du jeu) :
- interface : textures B8G8R8A8 (création, mise à jour d'un rectangle, cibles de rendu), état compact du pipeline
  fixe (`R3REN_State` : fusion, profondeur, faces, gabarit, test alpha, brouillard, éclairage, 4 étages de texture
  avec leurs échantillonneurs), transformations, fenêtre d'affichage, lumières, matériau, disposition des sommets
  (tirée d'un FVF ou d'une déclaration à deux flux), dessin (sommets et index en mémoire, identités de tampon
  facultatives), effacement par rectangles, présentation, relecture du tampon arrière. Énumérations de Direct3D
  gardées. Services communs : `port/render/common/` (PNG des captures, zlib seule).
- dorsals : `vulkan` par défaut (`R3_RENDER` de `tools/native/build.sh`, qui lit `port/render/vulkan/build.sh` :
  nuanceurs compilés par glslc dans le dossier de sortie, en-têtes et chargeur de Vulkan) ; `null` (compte les
  appels, `R3_RENDER_STATS=1`).
- `port/render/vulkan/` : Vulkan 1.1 sans dépendance à macOS (MoltenVK : extension de portabilité activée si
  annoncée) ; instance, surface et taille en points par l'hôte (`R3HOST_Vulkan…`, `R3HOST_WindowPixelSize`) ; sans
  surface, rendu hors écran. Un uber-shader (`r3_fixed.vert/.frag`) émule le pipeline fixe d'après un bloc
  d'uniformes par dessin ; cache de pipelines par clé (disposition, primitive, fusion, profondeur, gabarit, faces) ;
  tampons circulaires de sommets, index et uniformes par image en vol (2) ; textures envoyées par un tampon de
  transit avant l'image ; tampon arrière hors écran à la résolution du jeu, copié à l'échelle dans la chaîne
  d'échange. Validation : `R3_VK_VALIDATION=1` (avec `DYLD_FALLBACK_LIBRARY_PATH=/opt/homebrew/lib` sous Homebrew).
  `r3 --help` (ou `-h`, `port/glue/r3_glue.c`) résume dossiers, réglages de l'ini et variables utiles, puis sort
  sans démarrer le jeu.
  Réglages du portage (`\Preferences\Rayman3Port.ini` du dossier de l'utilisateur, section `[Rayman3]`,
  `port/win32_config.c`) : créé au premier lancement avec toutes les clés à leur valeur par défaut et commentées
  (Width, Height, BitDepth, VideoOption0, FullScreen, MaxFPS, ShowFPS, AdaptiveSync, FrameRateLimit, LanguageCode, PCVideosDir,
  FilmsDir, VideoSource, les effets Xbox, TexturesAlpha32, TexturePack) ; un fichier existant n'est jamais touché par le portage. `--set Clé=Valeur` (ou `--set=Clé=Valeur`,
  répétable) remplace une valeur pour ce lancement seulement, sans écrire le fichier ; si le jeu écrit la clé pendant
  la partie (menu des options, plein écran), son écriture l'emporte. Une clé inconnue est signalée et appliquée ;
  une option mal formée arrête le lancement (code 2) avant toute création de fichier.
  Réglages d'un pack (`reglages_pack.ini` à la racine des données, même section, écrit par `tools/pack/r3pack.py`
  sauf en profil fidèle) : une clé absente du fichier de l'utilisateur y est cherchée avant la valeur par défaut, et
  le fichier créé au premier lancement en reprend les valeurs ; un choix de l'utilisateur l'emporte toujours (une
  clé déjà écrite, même à 0, n'est pas remplacée : l'effacer, ou effacer le fichier, pour prendre celle du pack).
  `XboxGrading=1` (ou `R3_XBOX_GRADING=1`) : étalonnage « restauré » de l'éclairage précalculé de la Xbox ;
  `XboxDataDir` (ou `R3_XBOX_DATA_DIR`) : extraction de la version Xbox, dont les `.spc` donnent la teinte de chaque
  niveau ; vide, les `.spc` sont cherchés dans les données du jeu (`GAMEDATABIN/<niveau>/`, où un pack les range) ; `R3_XBOX_GRADING_TRACE=1` affiche le fichier lu et le nombre de couleurs retouchées
  (`port/glue/r3_xbox_grading.c`, `shaders_hd.md` §6).
  `ShowFPS=1` (ou `--set ShowFPS=1`) : images présentées par seconde et durée moyenne d'une image dans le titre de
  la fenêtre (« Rayman III — 60 images/s (16.7 ms) »), mis à jour deux fois par seconde (`port/glue/d3d8.c`, suffixe
  du titre tenu par l'hôte : `R3HOST_WindowSetTitleSuffix`).
  `R3_VK_NOVSYNC=1`, `R3_RENDER_STATS=1` (images par seconde, temps du dorsal et du GPU, pipelines et durée de
  leur création), `R3_VK_NOSPEC=1` (nuanceur de points non spécialisé), `R3_VK_NOLOADCLEAR=1` (effacements par
  `vkCmdClearAttachments` seulement) ; les deux dernières pour comparer.
- `port/glue/d3d8.c`, côté jeu : émulation de Direct3D 8 avec les tables de méthodes de `src/gli/gli_dx8.h`,
  traduite vers l'interface (niveaux de texture modifiés convertis et envoyés au premier dessin qui les lie, état
  construit à chaque dessin, déclarations de nuanceur, cibles de rendu texture, `GetFrontBuffer` par relecture).
  Relevé : `R3_D3D_STATS=1`. Captures : `R3_RENDER_CAPTURE=n1,n2,…` et `R3_RENDER_CAPTURE_DIR`. Textures :
  `R3_D3D_TEXDUMP=dossier`.
  - Images source de `D3DXLoadSurfaceFromMemory` en 16 et 32 bits lues en mots gros-boutistes (convention de
    l'enveloppe Direct3D du Mac, « IndirectX » ; les GF 8888 du Mac arrivent en A, R, G, B) ; 24 bits en R, G, B (mot gros-boutiste, plans GF rangés à rebours).
    `R3_TEX_NATIVE_WORDS=1` pour des données en mots de l'hôte (données PC : à vérifier).
  - Pas nul dans `DrawPrimitiveUP` : taille du FVF courant, comme IndirectX (quad de copie de `gli_2d.c`).
- Relevé du menu (menumap, 600 images) : `DrawIndexedPrimitive` seulement (plus 14 `DrawPrimitiveUP`), listes et
  bandes de triangles ; FVF 0x144 (2D : XYZRHW, diffuse, 1 jeu ; 200 dessins par image), 0x352, 0x312, 0x112, 0x002
  (volumes d'ombre), déclaration à deux flux (position, normale, 3 jeux ; couleur en flux 1) ; textures R8G8B8,
  A8R8G8B8, X8R8G8B8 (128 à 512, 5 à 10 niveaux, gérées) ; fusions ZERO/ONE, SRCALPHA/INVSRCALPHA, DESTCOLOR/SRCCOLOR,
  ONE/ONE ; profondeur LESSEQUAL/EQUAL/ALWAYS ; gabarit INCR/DECR (ombres) ; étages : MODULATE, SELECTARG1/2,
  MODULATE2X (étage 1, carte d'éclairage), coordonnées 0 à 2 et matrices de texture (COUNT2) ; brouillard linéaire
  par sommet ; une lumière directionnelle (un seul dessin éclairé, les autres en couleurs précalculées). Ni cible de
  rendu texture, ni palette, ni `CopyRects` dans le menu.
- Vérifié contre les captures rppc (`$R3ENV/run/shot4.png`, `menu0.png`, 1024 × 768) : écran-titre et menu
  principal rendus correctement (écart moyen 4,8 et 2,6 sur 255). Reste : le fond 3D de l'écran-titre plus sombre
  que la référence (couleurs précalculées des sommets, à étudier côté données ; géométrie et textures conformes) ;
  selon les lancements, le jeu ne dessine pas ce fond (déroulement non déterministe, hors rendu).
**Son** (`port/sound/r3_sound.h`, décision : usnd n'est pas décompilé, interface seule) :
- `port/glue/snd.c`, côté jeu : les 53 fonctions de la couche usnd que le jeu appelle (types d'acteurs, acteurs,
  canaux, poignées, sémaphores, lignes de volume, jingles, thème, micros), objets bien formés là où `src/snd/snd.c`
  les parcourt ;
- couche de son abstraite (banques, événements, bus en dB, voix, 3D, auditeurs, marqueurs) ; dorsal choisi par
  `R3_SOUND` : `sdl3` par défaut, ou `null` (silence ; une voix est « en cours » jusqu'à l'image suivante) ;
- catalogue, comportements à préserver et points 64 bits : [`docs/son_usnd.md`](son_usnd.md).

**Déjà écrit** (`port/r3_services.c`) :
- `R3_New`, `R3_NewArray`, `R3_Delete`, `R3_DeleteArray` ;
- `R3_MemMove` ;
- `rand` et `srand` de la MSL (générateur linéaire, graine 1). Le jeu dépend de la suite exacte : la bibliothèque C de l'hôte ne doit pas les fournir.
- `CByteSwap`. Les fichiers du PC sont petit-boutistes : rien à faire sur un hôte petit-boutiste. `ApplyTemplate` reste à écrire pour un hôte gros-boutiste.
- `R3_Unlink`, avec conversion du chemin.

**Points à régler pour les bibliothèques d'images :**
- `png_check_sig` n'existe plus dans la libpng récente : prendre `png_sig_cmp`.
- Le code de référence appelle `jpeg_CreateCompress` avec la version et la taille de structure 32 bits de l'original (356 octets). Il faut un relais qui construit la structure de la bibliothèque de l'hôte.

**Reste à fournir** (98 imports du système à l'édition de liens du 2026-12-09), par famille :

| Famille | Imports | Cible |
|---|---|---|
| Fils et synchronisation | `CreateThread`, `SuspendThread`, `ResumeThread`, `SetThreadPriority`, sections critiques, `WaitForSingleObject`, `ReleaseSemaphore`, `Sleep`, `GetCurrentThreadId` | pthreads |
| Temps | `QueryPerformanceCounter`/`Frequency`, `timeGetTime`, `GetLocalTime`, `CTimeUtilities::GetTimeInUS` | `clock_gettime` |
| Fichiers et chemins | `FindFirstFileA`/`NextFileA`/`FindClose`, `_open`, `_read`, `_close`, `_filelength`, `_access`, MacDoze `_findfirst`/`_findnext`/`_findclose`, `SetCurrentDirectoryA`, `GetModuleFileNameA`, `GetTempPathA`, `GetWindowsDirectoryA`, `GetVolumeInformationA` | POSIX, chemins Windows convertis |
| Configuration | `Get`/`WritePrivateProfile…` (fichiers .ini), `RegOpenKeyExA`, `RegQueryValueA`, `RegCloseKey` | analyseur .ini ; registre simulé |
| Fenêtre, messages, GDI | `DefWindowProcA`, `PeekMessageA`, `TranslateMessage`, `DispatchMessageA`, `PostQuitMessage`, `UpdateWindow`, `SetWindowTextA`, `SetForegroundWindow`, `GetClientRect`, `GetWindowRect`, `GetDC`/`ReleaseDC`, `BeginPaint`/`EndPaint`, `BitBlt`, `DrawTextA`, `SetTextColor`, `SelectObject`, `CreateCompatibleDC`/`DeleteDC`, `GetObjectA`, `MessageBoxA` | **SDL** (décision du 2026-12-09 ; SDL3 de préférence) ; le texte GDI ne sert qu'à l'écran de chargement |
| Entrées | `GetAsyncKeyState`, `GetKeyState`, `MapVirtualKeyExA`, `ToAsciiEx`, `LoadKeyboardLayoutA`, `GetKeyboardLayoutNameA`, `GetCursorPos`, `SetCursorPos`, `DirectInput8Create` (puis objets COM) | **SDL**, présentées au jeu comme DirectInput 8 (clavier, souris, manette, retour de force par SDL haptique) |
| Rendu | `D3DXCreateTexture`, `D3DXCreateTextureFromFileA`, `D3DXLoadSurfaceFromMemory`, `D3DXGetErrorStringA`, `glPixelStorei`, `gluScaleImage` (restes du portage Mac) ; Direct3D 8 par objets COM | abstraction de rendu (Vulkan/MoltenVK) |
| Classes C++ du portage | `CMacGame` (`GetMacGame`, `GetGameFlag`, `GetLanguageCode`), `CString`, `CDisplayManager::GetResolution`, `IndirectX::IdxSystem::SetMode`/`IsInMode` | réécrites en C |
| Chaînes | `lstrcatA`, `lstrcpyA`, `lstrlenA`, `stricmp`, `strcmpi`, `strupr`, `itoa` | triviales |
| Processus | `ShellExecuteA`, `WinExec`, `GlobalAlloc`/`GlobalFree`, `GetModuleHandleA`, `CloseHandle`, `__msl_filelength` | à étudier (lancement d'un lien ou du programme de configuration) |

S'y ajoutent :
- le son : 53 fonctions de la couche usnd, interface seule ;
- la vidéo : 4 fonctions `VIDSPE_…` ;
- l'affichage : `GLI_DRV_xInitDriver`, `GLI_fnv_SetModeByString`, `GAMITF_…` ;
- `main`.

## Chargeur natif : étude (2026-12-09)

Étude sans modification du code. Mesures faites sur les données Mac (`fix`, `intro_15`, `wood_11`, `menumap`) et sur
deux instantanés rppc : `snap/01012a90_0` (Intro_15) et `snap_v9d/01028eb0_0` (Wood_11). Scripts dans le bloc-notes
de la session (dossier temporaire : à reprendre dans `tools/`
si l'étude est suivie) :
- `snapmem.py` lit la mémoire d'un instantané ; `zones.py` donne les zones chargées (`MNC_g_a_pvAreaBegin/End`) ;
- `relog.py` reloge un .lvl comme MNC et le compare à la mémoire de l'instantané ;
- `refs.py` et `refs_globals.py` comptent les mots hors zone (globales, tas) qui désignent une zone ;
- `fixdir.py` simule le curseur de `PLD_fn_vLoadFix` ;
- `mesures.py` donne la part des pointeurs, les cibles et les plages sans pointeur ;
- `layouts.py` produit les dispositions i386 de toutes les structures de `src/` (clang, 1 175 structures) ;
- `walk.py` type les pointeurs du .ptr par parcours du graphe (options `--strict`, `--ovr`, `--diag`).

### 1. Données en place, données reconstruites

**Presque tout est utilisé en place.** La zone est un vidage de la mémoire du moteur : le chargeur ne lit au curseur
qu'un petit répertoire de racines, puis le jeu suit les pointeurs.

- **Le relogement seul reproduit la mémoire du jeu.** Après le relogement par le .ptr, la zone est identique à
  l'instantané, sauf les mots que le jeu a écrits ensuite :

  | Zone | Taille | Pointeurs (.ptr) | Mots modifiés par le jeu | Dont pointeurs relogés réécrits |
  |---|---|---|---|---|
  | fix | 3,85 Mo | 18 563 | 2 911 (0,29 %) ; 3 271 dans le 2e instantané | 16 ; 19 |
  | intro_15 | 7,48 Mo | 39 167 internes, 381 externes | 10 820 (0,55 %) | 471 |
  | wood_11 | 6,44 Mo | 41 071 internes, 321 externes | 9 315 | 508 |

  Les pointeurs réécrits sont surtout des liens de hiérarchie : les zones sont l'état vivant du jeu.
- **Répertoire lu au curseur** :
  - fix : 0x51b8 octets (20 920 octets, 0,52 % de la zone) ;
  - niveau : 0x2418 octets (0,12 %), dont 1 024 octets de chemin de vignette et la table des textures.
- **Reconstruit, c'est-à-dire copié de la zone vers des globales** (`PLD_M_vReadStruct`, `PLD_fn_vCopyBlock`), moins de
  25 Ko par zone :
  - `FON_tdstGeneral` (20 octets) ;
  - `IPT_tdstInput` : 6 876 octets dans le fichier, mais **5 848 dans l'en-tête C** (1 028 octets manquent) ;
  - entrées de mise au point (256), `RND_tdstRandomStructure` (220), polices (2 × 4 786), `VID_tdstVideoList` (24),
    identifiants de textes du menu (524) ;
  - `tdstAlways` (28), `tdstObjectType` (36), ancres de 12 octets (familles, persos toujours actifs, liste 604),
    `SAI_tdstInternalStructure` (8), matrices des persos du fixe (84) ;
  - emplacements de banques d'animations (20 × 13 par banque) et leurs mots parallèles.

  Presque tous contiennent des pointeurs vers la zone : ils se convertissent champ par champ, comme le reste.
- **Le reste est référencé en place** : 99,5 % du fixe et 99,9 % d'un niveau. Dans l'instantané d'Intro_15, 2 318 mots
  de la section de données (428 globales) désignent une zone. Exemples :
  - `AGO2_g_a_ucMemHeap` 517, `GLI_g_a_p_stTextures` 208, `A3D_g_a_stPlayanimTempGeo` 199 ;
  - `GAM_g_a_hGeometricObjects` et `GAM_g_a_hGeometricRLI`, 162 chacune ;
  - `COL_g_stGVForCollision` 117.

  S'y ajoutent environ 13 000 mots du tas.
- **Types en place** : tout le monde du jeu. Hiérarchie (`HIE_tdstSuperObject`), objets moteur et leurs 11 blocs,
  familles, états, animations, IA (modèles, comportements, nœuds, variables du concepteur), géométrie (objets,
  éléments, tableaux de sommets et d'index), matériaux, textures, lumières, secteurs, collisions, SAI, cinématiques,
  menus.
- **Volumes, mesurés sans types** :
  - les pointeurs occupent 1,8 à 2,4 % des octets ;
  - **84 à 88 % des octets sont en plages d'au moins 256 octets sans pointeur ni cible de pointeur** : données en
    vrac (sommets, index, normales, UV, clés d'animation, octrees) ;
  - la partie dense en structures fait 12 à 16 % des octets, soit 0,5 à 1 Mo par zone ;
  - cibles distinctes : 12 141 dans le fixe et 28 000 à 30 000 par niveau. Entre 19 et 69 cibles ne sont pas alignées
    sur 4 (chaînes, tableaux de 16 bits).
- **Retouches faites en place après le chargement**, à refaire sur les structures natives :
  - `fn_vInitMaterialAfterBinaryLoad` ;
  - identifiants d'événements sonores remplacés par des adresses, via des tables de décalages non relogés (fixe et
    niveau) ;
  - pointeurs externes de chaque niveau (≈ 412) : ≈ 405 écrits dans la transition, 32 mots dans le fixe (vague 18 ; l’étude disait 321 à 381 dans le fixe), restaurés au déchargement. Le déchargement teste
    aussi si une valeur tombe dans [début, fin] de la zone ;
  - liens de hiérarchie mis de côté (24 octets par objet) ;
  - données parallèles des banques d'animations.

### 2. Typer chaque pointeur relogé

**Le .ptr est un oracle de complétude parfait.** Chaque mot relogé doit appartenir à un champ pointeur d'une instance
typée. Inversement, un champ pointeur vaut 0 ou un mot relogé. Une seule exception : 0xcdcdcdcd, mémoire non
initialisée vidée telle quelle (8 mots dans le fixe, 166 dans intro_15, par exemple
`tdstBrain.hLastCollidedGoThroughMaterial`), à traduire par NULL. `walk.py` applique ce contrôle de forme à chaque
instance et rejette celles qui échouent.

**Méthode évaluée** : parcours depuis les racines du répertoire (simulées d'après `PLD_fn_vLoadFix` et
`PLD_fn_vLoadLevel`), avec les dispositions i386 des en-têtes. Part des pointeurs du .ptr atteints :

| Zone | En-têtes seuls, sans heuristique | + tableaux devinés (nom du compte voisin, `T**`) | + 25 annotations de champs `void *` |
|---|---|---|---|
| fix | 10,0 % | 16,2 % | 21,7 % |
| intro_15 | 14,9 % | 15,7 % | 45,3 % |
| wood_11 | 17,6 % | 18,4 % | 48,0 % |
| menumap | 9,4 % | 10,1 % | 33,9 % |

Avec les annotations, les instances typées couvrent un tiers des octets d'un niveau.

Ce qui bloque, par ordre d'effet :
- **Poignées `void *`** : 399 des 1 338 champs pointeurs des en-têtes. Le vrai type figure en commentaire ou dans un
  transtypage : `hLinkedObject`, `hLocalMatrix`/`hGlobalMatrix`, `tdstObjectsTableElement.h_Target`,
  `tdstState.h_LinkedMechanicsIdCard` et les transitions, `p_stScriptAI`… Vingt-cinq annotations font passer un
  niveau de 16 à 45 %.
- **Champs polymorphes, qui demandent un discriminant** :
  - `hLinkedObject` selon `ulTypeOfLinkedObject` ;
  - éléments géométriques selon `d_xListOfElementsTypes` ;
  - nœuds de l'IA selon `ucType` (union `lParam`) ;
  - paramètres de `IPT_tdstKeyWordElement` (unions) ;
  - volumes englobants (sphère ou boîte) ;
  - listes Zdx des collisions et unions de `SECT_tdstSector` ;
  - `SAI_tdstListEntry.p_vData`, qui désigne n'importe quel champ et dont la sauvegarde copie N octets bruts. En
    64 bits, la taille change quand le champ visé est un pointeur.
- **Longueurs des tableaux** : absentes des types C. Les deviner par le nom est dangereux. Une erreur de compte et
  une mauvaise annotation (`hVisualSet` pris pour un objet géométrique) ont produit 665 000 instances fausses. Le
  contrôle de forme l'a détecté. Il faut des annotations explicites, ou une règle de fin pour les suites terminées
  (arbres de nœuds de l'IA).
- **En-têtes partiels** :
  - 336 champs `aUnknown`/`aPad` ;
  - `tdstTransition` fait 13 octets, dont 12 inconnus, qui portent 231 pointeurs dans le fixe ;
  - plusieurs vues partielles d'une même structure : `GEO_tdstVisualSet_`, `MOR_tdstVisualSet_`,
    `tdstPlayanimVisualSet`, `SCT_/PLA_tdstVisualSetView_` ;
  - `IPT_tdstInput` trop court (voir le point 1).

  Le contrôle de forme désigne aussi des erreurs : un pointeur dans `MAT_tdstTransformation.eType`, ou une liste de
  lumières dynamiques mal comptée.
- **Typage par la cible** : un appoint seulement. Parmi les pointeurs non atteints, 13 à 23 % visent le début d'une
  instance déjà typée.

**Verdict** : la méthode marche, et elle se vérifie seule grâce au .ptr. Mais décrire tous les types est l'essentiel
du travail. Estimation : 150 à 250 types et 150 à 300 annotations (type réel, discriminant, longueur). Raymap, lecteur
OpenSpace externe et non consulté ici, montre qu'une lecture typée complète de Rayman 3 est possible.

### 3. Ordre des octets

- **Mac (PowerPC)** : les zones et le .ptr sont lus en place, en gros-boutiste natif. MNC et PLD ne retournent rien.
  Ne sont retournés que les formats petit-boutistes sur les deux versions : .cnt, GF, banques de sons (usnd) et
  sauvegardes (`CByteSwap`).
- **Hôte petit-boutiste avec les données Mac** : il faut retourner chaque scalaire de la zone selon sa taille, **y
  compris les 85 % de données en vrac** (réels, index de 16 bits, octets de couleurs et de chaînes). Un retournement
  à l'aveugle est impossible : environ 30 % des mots ne sont pas des mots de 32 bits. Il faut donc, en plus, le type
  des éléments de chaque tableau. Ces tableaux sont presque tous atteints par des pointeurs typés munis d'un compte,
  donc le même schéma suffit.
- **Données PC sur hôte petit-boutiste** : aucun retournement. Le .lvl et le .ptr se lisent en petit-boutiste. Seule
  reste la traduction des pointeurs. Un hôte gros-boutiste avec les données PC est le cas symétrique du Mac.
- **`MNC_g_ulLastChecksum`** : à calculer sur les mots dans l'ordre du fichier, quel que soit l'hôte. La comparaison
  avec l'en-tête du niveau ne fait qu'un `printf`.

### 4. Stratégie

| | (a) Traduction complète | (b) Hybride : vrac en place, structures traduites | (c) Poignées de 32 bits (accesseurs) |
|---|---|---|---|
| Principe | Copie native de chaque instance, vrac compris | Le tampon de la zone reste (vrac utilisé en place, retourné si besoin) ; les structures à pointeurs (12 à 16 % des octets) sont recopiées en disposition native ; une table décalage du fichier → adresse native sert à recibler tous les pointeurs, y compris intérieurs | Zones et tas du jeu dans une arène réservée de moins de 4 Go ; champs pointeurs en décalages de 32 bits (`R3_PTR32(T)`) ; MNC inchangé |
| Typage nécessaire | Complet, étendue du vrac comprise | Complet pour les structures à pointeurs ; type des éléments du vrac pour le Mac sur hôte petit-boutiste seulement | Aucun pour les pointeurs ; complet pour l'ordre des octets |
| Code du jeu | Inchangé (pointeurs natifs) | Inchangé ; lecteurs au curseur gardés, branchés sur la table | 1 338 champs à changer ; jusqu'à ~31 000 `->` à examiner ; écritures d'adresses du tas dans les zones, donc HMU dans l'arène ; contraire à la décision prise |
| Mémoire | Zone copiée en entier | +12 à 16 % | Inchangée |
| Risque | Vrac mal borné | Pointeur oublié, mais détecté par le .ptr | Diff énorme dans `src/` ; Mac sur hôte petit-boutiste toujours à typer |

**Recommandation : (b).** Elle garde la décision prise (traduction au chargement, disposition native, pas de limite
de 4 Go). Elle limite la traduction à la partie dense en pointeurs et ne touche pas au code du jeu. Son critère
d'achèvement est automatique (le .ptr). (c) n'éviterait le typage qu'avec les données PC, au prix de tout le code.

**Plan par étapes vérifiables**, environ 4 à 6 vagues :
1. **Schéma** (½ vague) : `walk.py` devient `tools/donnees/schema/`.
   - Dispositions i386 (fichier) et natives (clang x86_64/arm64, pour le traducteur) ;
   - fichier d'annotations : type réel des `void *`, discriminants, longueurs, règles de fin ;
   - critère par zone : 100 % des entrées du .ptr réclamées, 0 rejet de forme, aucun recouvrement incompatible.
2. **Fixe complet** (1 vague) : IA, entrées, polices, menus, animations, `IPT_tdstInput` complété, `tdstTransition`.
   Critère : 18 563 pointeurs sur 18 563.
3. **Niveaux** (1 à 2 vagues) : hiérarchie, géométrie, secteurs, collisions, lumières, cinématiques, SAI. Critère sur
   les 61 niveaux et 61 transitions Mac, puis sur les données PC (le même schéma, seul le chemin de 260 octets change).
4. **Vrac pour le Mac sur hôte petit-boutiste** (½ vague) : type des éléments de chaque tableau atteint. Contrôle :
   aller-retour gros → petit → gros identique, et aucun octet de la zone sans type.
5. **Chargeur C** (1 vague), généré depuis le schéma :
   - une arène par zone et la table de correspondance ;
   - pointeurs externes écrits dans le fixe et leur restauration, avec le test de plage du déchargement refait sur
     l'arène ;
   - décalages d'événements sonores et liens mis de côté traduits par la table ;
   - tailles des entrées SAI en 64 bits ;
   - `PLD_fn_pvReadPointer` et les copies de structures branchés sur le répertoire traduit.
6. **Vérification structure par structure** (½ à 1 vague) :
   - le traducteur Python de référence est d'abord comparé aux instantanés rppc. Le relogement brut est déjà
     identique à 0,3–0,6 % près, et ces mots sont ceux que le jeu écrit ;
   - puis chaque instance native est comparée champ par champ à l'instantané du même niveau. Scalaires retournés si
     besoin ; pointeurs comparés via la table (adresse native → (zone, décalage) = valeur de l'instantané − début de
     la zone) ; mots écrits par le jeu exclus ;
   - puis le chargeur C est comparé au traducteur Python (même graphe, mêmes valeurs) ;
   - enfin, démarrage du natif jusqu'au menu.

**Risque principal** : les étapes 2 et 3 (champs inconnus porteurs de pointeurs, champs polymorphes). Aucun oubli ne
passe inaperçu, puisque le .ptr désigne chaque mot à traiter. Il faut en revanche lire le code ou l'assembleur pour
chaque discriminant et chaque longueur.

### Chargeur natif, étape 1 : schéma de types (vague 17, 2026-12-09)

Schéma dans `tools/loader/schema/*.py` (base, objets, geometrie, ia, fixe), mesuré par `tools/loader/walk.py ZONE`.
Chaque annotation cite la fonction qui lit le champ ; le contrôle de forme (un mot relogé tombe dans un champ
pointeur, un champ pointeur vaut 0, 0xcdcdcdcd, une sentinelle déclarée ou un mot relogé) ne rejette plus aucune
instance.

| Zone | Avant | Après |
|---|---|---|
| fix | 21,7 % | **100 %** (18 563 pointeurs) |
| intro_15, wood_11, ballmap | 45 à 48 % | 99,9 % |
| menu_00 | 42,2 % | 99,6 % |
| 114 zones lisibles (niveaux et transitions) | — | 99,54 % de 1 803 233 pointeurs, 0 rejet |

Racines exactes (ordre des lectures au curseur) pour le fixe, les niveaux avec et sans mémoire de transition
(`transit.lvl` non vide) et la zone de transition ; aucun mot relogé du répertoire n'est hors racine (115 zones).

En-têtes précisés sans changer l'assembleur (asmdiff : 0 modifiée) : transitions (`tdstTransition` : frère, état
cible, état à atteindre), emplacements de banques d'animations (taille de pile, nombre d'éléments), `IPT_tdstInput`
(0x1adc octets : le fixe en recopiait 6 876 dans une globale de 5 848, débordement en natif), contour des objets
géométriques, lumières statiques des secteurs (nœuds de 8 octets), matériau de son (identifiant, pas un pointeur),
volume de collision des objets physiques, textes et langues de FON, liste des super-objets de démo, compte des
faces de l'octree.

Reste, pour les étapes suivantes :
- racines des zones de transition (12 à 34 % seulement) et banques d'animations des familles (zones `ani%d`) ;
- décalages d'événements sonores non relogés (209 dans le fixe, 1 176 dans intro_15) : champs à élargir et à
  recalculer après traduction ;
- cibles intérieures au répertoire (ancres des caméras et des personnages principaux) ;
- `AI_fn_vInsertDsgVarValue` copie en 4 octets des variables pointeurs (types 13, 15, 20, 22, 23) : tronqué en
  64 bits ; `GLI_BIG_GLOBALS->ulUnknown5a594` reçoit un pointeur de texture dans un `ubiU32` ;
- quelques `void *` aux cibles inconnues (nœuds 21, 26, 28, 31, 35 ; variables 14 et 23 ; copies SAI).

Libjpeg : en natif, `src/fil/fil.h` prend `<jpeglib.h>` de l'hôte ; la source et la destination sur un fichier du
jeu (`jpeg_stdio_src/dest` de l'original) sont dans `port/glue/jpeg.c`.

### Chargeur natif, vague 18 (2026-12-10) : schéma complet, troncatures 64 bits, traducteur de référence

**Schéma** : 123 zones (fixe, 61 niveaux, 53 transitions avec pointeurs, 8 sans) : 99,996 % des 1 821 796 pointeurs
relogés atteints, 99,99 % typés, aucune instance rejetée ; transitions de 48,7 % à 100 %. La zone de transition
n'est désignée que par son niveau : walk.py reprend comme racines les pointeurs typés du niveau vers elle
(`ROOTS_EXT`). Pointeurs externes (`MNC_tdstPtrExternal`, 412 par niveau) lus : environ 405 sont écrits dans la
transition (objets de transition → objets du niveau), 32 mots seulement dans le fixe. Il n'existe aucune banque
d'animations `ani%d` (ni Mac ni PC) : les familles sont en banques 0 (fixe), 1 et 2 (niveau). Nouvelles globales de
walk.py : `DSGBUFS` (tampons de variables de conception : décalage, type de chaque variable), `ARRAYS` (tableaux
scalaires), `EXTS`. Reste : `PLD_tdstLevelCharacters.p_vUnknown00`, 62 copies SAI de type pointeur (type de la
variable visée, dans une autre zone), 2 cartes mécaniques de type 0, 55 mots relogés dans des blocs orphelins.

**64 bits (src/, assembleur identique)** : variables de conception à taille native (pointeurs, `tdstList`,
tableaux au mot `AI_tdxDsgVarWord`), copies SAI et de listes, `p_stTexture5a594`, tableaux de pointeurs alloués à
4 octets par élément (liens, géométrie, points de passage, fichiers, sauvegardes), champs d'événements sonores en
union identifiant / adresse. check64 : 3 problèmes, tous le relogement en place de `mnc.c`.

Le chargeur natif devra :
- recalculer `ulOffsetInDsgMem` et `ulSize` de chaque `tdstDsgVar` (alignement 8) et réagencer les trois tampons
  (`p_cDsgMemDefaultInit`, `p_cDsgMemBufferInit`, `p_cDsgMemBuffer`) variable par variable ;
- après le chargement des banques de sons, pour chaque décalage de `PLD_g_d_ulFixSoundEventOffsets` et
  `d_ulSoundEventOffsets` (les `ulNbTransitionSoundEvents` premiers visent la transition), lire l'identifiant u32
  du fichier, trouver l'adresse native du champ (membre pointeur de l'union) et y écrire
  `SND_fn_pstGetBlockEventFromId(id)` ;
- traiter 0xffffffff (sentinelles) et 0xcdcdcdcd (NULL) dans les champs pointeurs.

**Traducteur de référence** (`tools/loader/translate.py ZONE`, dispositions natives `native_layouts.py`) : fixe et
intro_15 (avec transition et fixe) traduits vers arm64 ; auto-vérification sans erreur (champs et pointeurs
relus ; l'aller-retour vers 32 bits gros-boutiste redonne la zone, sauf les 0xcdcdcdcd). Taille native : +29,5 %
pour le fixe, +20 % pour intro_15 (vrac laissé dans le tampon ; 65 000 et 48 000 unités recopiées, surtout des
nœuds de l'IA). Manque : réagencement des tampons de variables de conception.

**Chargeur C (étape suivante)** : `gen_loader.py` génère depuis le schéma et les deux dispositions la table des
types et des champs (≈ 300 types, ≈ 3 000 champs) ; les annotations à fonction deviennent ≈ 20 fonctions C écrites à
la main ; les lecteurs au curseur sont gardés (`PLD_fn_pvReadPointer` passe par la table) ; passes spécifiques
(variables de conception, événements sonores, pointeurs externes) ; contrôle : image du chargeur C comparée
octet par octet à celle de translate.py. Estimation : ≈ 1 500 lignes générées, ≈ 600 écrites à la main.

### Chargeur natif, vague 19 (2026-12-10) : chargeur C, données PC

**Chargeur C** (`port/loader/`, bibliothèque C standard seulement) : moteur `r3_loader.c`, 21 règles écrites à la
main (`r3_loader_rules.c`) et tables générées depuis le schéma par `tools/loader/gen_loader.py` (475 types,
1 453 champs, 177 annotations ; `r3_loader_tables_<cible>.c`, arm64 et x86_64 ; une règle Python modifiée arrête la
génération et nomme la règle C à relire). Image identique octet pour octet à celle de `translate.py --dump` sur les
62 zones Mac (fixe et 61 niveaux avec transition, sous AddressSanitizer et UBSan) et les 62 zones PC
(`tools/loader/ldrtest.c`, `build_ldrtest.sh`, `ldrcompare.py`). Temps : fixe ≈ 50 ms, intro_15 (le plus gros
niveau, transition comprise) ≈ 90 ms. Les tampons de variables de conception sont réagencés (tailles natives,
alignement 8 ; `ulOffsetInDsgMem` et `ulSize` réécrits) dans le C et dans `translate.py`.

Interface (`r3_loader.h`) : `r3l_world_new(ordre, taille du chemin)`, `r3l_load_fix`, `r3l_load_level` (niveau et
transition ensemble), `r3l_apply_externals` / `r3l_restore_externals`, `r3l_unload_level`, `r3l_addr` (décalage du
fichier → adresse native), `r3l_read_pointer` (lecteurs au curseur), `r3l_zone_contains`, `r3l_sound_events`.

**Données PC** : walk.py et translate.py lisent aussi les données PC (`--pc`) ; ordre des octets détecté par zone ;
une seule différence de structure, le chemin de l'en-tête de niveau (1 024 octets Mac, 260 PC). 123 zones PC :
99,997 % des pointeurs atteints, aucune instance rejetée.

Reste : 804 événements sonores (sur 29 894) tombent dans des octets non typés (champ de 4 octets) ; 56 mots relogés
orphelins ; taille des entrées SAI pointeurs ; tailles `PLD_g_stBinaryInfo` reprises du Mac.

**Intégration dans le jeu (étape suivante, sous `R3_NATIVE`)** :
1. `MNC_fn_pcLoadAreaWithAllocator` / `PLD_fn_vLoadLevel` : `r3l_load_fix`, puis `r3l_load_level` et
   `r3l_apply_externals` ; plages de zone par `r3l_zone_contains` ; somme de contrôle sur les octets du fichier.
2. Lecteurs au curseur (`pld.h`) : le curseur reste un décalage du fichier ; `PLD_fn_pvReadPointer` →
   `r3l_read_pointer` (avance de 4) ; copies de structures depuis `r3l_addr` avec la taille native, le curseur avançant
   de la taille du fichier ; chemin de l'en-tête 1 024 ou 260.
3. Déchargement : `r3l_unload_level` (restaure les pointeurs externes).
4. Événements sonores : après les banques, boucle sur `r3l_sound_events` (`*(void **)slot =
   SND_fn_pstGetBlockEventFromId(id)`).

### Vague 20 (2026-12-10) : le chargeur C branché dans le jeu

**Le jeu natif charge le fixe et le premier niveau (menumap et sa transition) avec le chargeur C, puis tourne dans
la boucle de jeu** (moteur, IA, affichage et son null), et recharge le niveau à la demande des scripts, sans
plantage (400 s sous AddressSanitizer ; 90 s sans). Données Mac et données PC (arborescence de test). Journal :
`R3_LOADER_VERBOSE=1` (fixe ≈ 50 ms, menumap ≈ 67 ms ; 0 rejet, 0 orphelin, tous les événements sonores posés) ;
`R3_LOADER_CHECK=1` (contrôles de lecture : date du fixe, textures, langues, textes).

Intégration (sous `R3_NATIVE`, assembleur PowerPC inchangé) : `port/glue/r3_zones.c` (monde unique, ordre des
octets détecté, somme de contrôle sur le fichier, lecteurs au curseur, événements sonores, déchargement) ;
`src/mnc/mnc.c` ; `src/pld/` (`PLD_fn_pvReadPointer` avance de 4, structures copiées depuis `r3l_addr` à leur
taille native, chemin d'en-tête 1 024/260) ; `tools/native/build.sh` construit `port/loader` (`R3_LOADER_TARGET`).

Corrections trouvées en exécutant :
- chargeur : chaînes et tableaux scalaires du vrac typés (ils étaient retournés par mots de 4 sur les données Mac) ;
- alias d'édition de liens faux en natif (même code PowerPC, structures différentes) : 13 accesseurs écrits avec
  leur vrai type (`port/glue/r3_accessors.c`) ; `gen_aliases.py` devra se limiter aux fonctions sans accès mémoire ;
- globales trop petites (`M2D_g_a_stPages` : 35 pages ; `PLD_g_stLevelObjectList` : 20 objets) ; vues partielles dont
  le bourrage cachait des pointeurs (`SCT_tdstSectorInteractions`, `GEO_tdstViewportView`, `GAM_tdstSectorView`,
  `FIL_tdstConcatFile`, `IPT_tdstKeyToTest`, `IPT_tdstJoyButtonCode`) ; `fil.c` : `long *` de 8 octets en natif ;
- fonctions de table des variables de conception et des champs écrites pour le natif (`#ifdef R3_NATIVE`) ;
  garde-fous sur les entrées nulles des tables de l'IA et d'AGO3 (signalées une fois) ;
- **erreur de la décompilation** (pas de l'original) : `fn_p_stDotOperator` et `fn_p_stAffectOperator` (×2)
  levaient l'erreur « champ introuvable » quand la lecture du champ rendait 1 ; l'original (0x6a390, 0x69994,
  0x69b20 : `clrlwi.` puis `bf eq`) la lève quand elle rend 0. Corrigé pour toutes les cibles, vérifié au banc ;
  le banc aléatoire ne passait pas par ce chemin.

Problèmes ouverts :
- débordements relevés par ASan : `szCommandLine` (`main_v16.c`), copie de 128 octets dans `GLD_bCreateViewport`
  et `viewport_v7.c`, `fn_vInitSoundStruct`, `fn_vInitDeadLoop`, `INO_fn_wLinkMouseWithGLD`, `INO_fn_lMouseAxis` ;
- 25 en-têtes à vues partielles avec bourrage à revoir ; fonctions non écrites rencontrées : procédure 681,
  fonctions 173 et 175, méthodes AGO3, `fn_ulDynamSizeOf`, `fn_ulBrainSizeOf`, `fn_ulMSWaySizeOf`,
  `fn_vSectInfoCopyClone`, `fn_ucSetFieldOrientation`, `fn_ucSetFieldSystemDate/Time` ;
- une seule zone de transition à la fois ; restauration des pointeurs externes sans le test de plage ;
- données PC : `tex16.cnt` / `tex32.cnt` absents (PC : `tex*_1.cnt`, `tex*_2.cnt`, à réunir) ; `drivers`, `Mac Strings`
  absents de l'arborescence PC ; `\lightmap\lm.gf` introuvable. **Réglé le 2026-12-12**, section « Données PC » ;
- son : la 3D du dorsal SDL3 attend que les super-objets ne passent plus par des entiers de 32 bits dans les rappels
  du jeu.

Lot evsons (même vague) : les 804 événements sonores non typés étaient dans `SECT_tdstSector` (+0x9c valeur de
transition, +0xa0 musique de transition, en union identifiant/adresse) ; une vue partielle aux décalages faux en
natif est remplacée par la vraie structure. Les 55 mots relogés orphelins sont typés (transparence par sommet : 8
listes dans les données Mac, 4 lues ; description de sprite). 100 % des pointeurs atteints sur Mac et PC, 0 rejet.

**Son SDL3 branché** (2026-12-10) : `R3_SOUND=sdl3 tools/native/build.sh` ; la colle règle la langue des voix
(code du portage Mac : 01 fr, 02 de, 03 it, 06 es, sinon en) et ajoute `R3SND_StopAll` à l'arrêt général. Le jeu
natif tourne avec ce dorsal (menumap, 40 s, pilote audio `dummy`). `tools/native/run.sh` met `SDL_AUDIO_DRIVER=dummy`
par défaut (aucun son sur les haut-parleurs sans le demander). Le dorsal par défaut de `build.sh` reste null.
**Données en lecture seule** : le jeu ouvre ses niveaux en lecture et écriture (MNC, 0x8002) sans y écrire ; `_open`
se replie en lecture seule pour un fichier existant (CD, installation protégée).

### Premières parties jouées (2026-12-10)

Retours de l'utilisateur sur la version jouable (Vulkan, son SDL3), et corrections :
- **Plantage à la nouvelle partie** (après la saisie du nom) : des fonctions de l'IA qui ne trouvent aucun perso
  écrivaient un « nul » sur 4 octets (`uParam.lValue = 0`) ; le pointeur de 8 octets gardait la moitié haute d'une
  valeur précédente. Macro `AI_M_vSetNullRefParam` (pointeur nul en natif, même code en 32 bits) à 18 endroits ; la
  partie scriptée va jusqu'à Intro_10. Autres corrections en chemin : globales trop petites en natif, vues partielles
  aux décalages 32 bits, tailles d'allocation codées en dur, arêtes des faces traduites par le chargeur, zone de
  transition gardée jusqu'au déchargement suivant, `SetTexture` qui garde une référence (D3D8).
- **Entrées scriptées** (`R3_INPUT_SCRIPT=fichier`, dorsal SDL3) : `T down|up|press TOUCHE`, `T text CHAÎNE`,
  `T focus out|in`, `T quit` ; T en secondes, en images (`120f`) ou relatif (`+0.5`).
- **Logo et vignettes jaunes** : les surfaces de copie (logo Ubi Soft, vignettes, images AGO) arrivent en mots du
  PowerPC comme le reste d'IndirectX ; `gluScaleImage` les retourne.
- **Musique de l'écran-titre bloquée sur 1 s** : machine virtuelle minimale des thèmes (initialisation et
  `GetNextPart`, 803 thèmes exécutés) et enchaînement des parties sans trou. Reste : fondu entre thèmes, partie de
  sortie, marqueurs ; le thème est mis en pause au passage au menu (à confirmer sur l'original).
- **Caméra de l'écran-titre figée dans la grotte**, puis trajectoire qui s'enfonçait :
  - `fn_p_stCloserWPInGraph` (fonctions 173 à 180) et `fn_p_stMultiPlayerProcedure` (procédures 680 à 692), jamais
    écrites, sont écrites et vérifiées (`src/ai_fn2/graphes_v21.c`) ;
  - vue partielle `GAM_tdstCineListView` aux décalages 32 bits : « cinématique en cours » toujours vrai en natif, la
    gestion des caméras n'était jamais appelée (`gam_engine_loop.c`, vraies structures) ;
  - **erreur de la décompilation** : `fn_p_st3DProc` transmettait la rotation à la dynamique quand il y avait un
    canal ; l'original (0x62df4) le fait quand il n'y en a pas. Corrigé pour toutes les cibles, vérifié au banc.
  L'orientation de la caméra et les conventions Direct3D → Vulkan ont été vérifiées (aucun retournement).
- **Plantage à la fermeture** : `ReleaseSemaphore(NULL)` (le jeu remet le sémaphore de dessin à NULL à la fermeture
  puis le relâche) ; rend « échec » comme Windows.
- **Plantage dans la collision de la caméra** (`COL_fn_vCollideStaticElementSpheresWithStaticOctree`, quelques
  secondes après le chargement de l'écran-titre) : deux tableaux de l'octree n'avaient pas de longueur dans le schéma
  du chargeur, et leurs octets non typés étaient retournés par mots de 4 sur les données Mac :
  - `COL_tdstOctree.d_xElementBasesTable` (16 bits par élément) : seule la première entrée était lue juste, la
    deuxième valait par exemple 36 096 au lieu de 141, d'où une lecture et une écriture hors de
    `COL_g_d_lOctreeFaceStamp` ;
  - `COL_tdstOctreeNode.d_xFaceIndexList` (nombre de faces puis index compactés d'un ou deux octets) : index mélangés.
  Règles `_octree_bases` (plus grand index d'élément des feuilles + 1) et `_octree_faces` (longueur de la liste) dans
  `schema/geometrie.py` et `r3_loader_rules.c`. Le traducteur de référence traduit aussi `aPad1c` en pointeur, comme
  le chargeur C le faisait déjà (la comparaison passait avec un `ldrtest` plus ancien).
- **Lums rouges bleus, forêt bleutée** : les textures de 24 bits (GF 888, la plupart des décors et personnages)
  avaient le rouge et le bleu échangés. Le chargeur GF du Mac (`FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture`)
  range les plans du fichier (B, V, R[, A]) à rebours dans chaque point : A, R, V, B en 32 bits, mais R, V, B en
  24 bits, qu'IndirectX lisait comme un mot gros-boutiste. `D3DXLoadSurfaceFromMemory` retourne désormais aussi les
  points de 3 octets (`port/glue/d3d8.c`, `r3d_lLoadSurface`). Les textures 8888 des menus et les surfaces de copie
  (logo, vignettes) n'étaient pas touchées.
- **Dialogues absents et fin d'Intro_10 jamais atteinte** (Murfy s'envole hors du décor) :
  `fn_p_stMiscFuncOnTypeOfWP` (0x46650) et `fn_p_stMiscProcOnTypeOfWP` (0x591c0) lisaient leur premier argument avec
  une vue « liste de types » (`WP_tdstTypeOfWP`). C'est en fait un graphe : l'original parcourt `WP_tdstGraphNode`
  (suivant +0, point +0x0c, type +0x10). En 32 bits c'est identique ; en natif la clé était lue dans la moitié basse
  de `hFather` et le type d'un point valait toujours 0. Les événements du vol de Murfy sont portés par les types des
  nœuds (graphe de 143 nœuds) : `CheckCapabilities(MiscFuncOnTypeOfWP(graphe, point), n)` lance les répliques
  `VD_IN10_Murf_01_xx` et les textes, et le bit 15 (nœud 113) lance `cine_intro10_01` puis la fin. Les deux
  fonctions sont réécrites avec les vrais types (assembleur PowerPC inchangé, asmdiff). La fin demande de piloter
  Murfy à l'embranchement du nœud 24 : à confirmer en jouant. **Confirmé en jouant le 2026-12-13.**
- **Musiques superposées** : au début d'un niveau, le thème est demandé deux fois dans la même image (boucle
  d'initialisation, puis procédure 758). Le dorsal SDL3 tient maintenant le rôle du gestionnaire de thème (un seul
  thème audible, fondu GetFadeLength ou relève en fin de partie, OnStop).
- **Son 3D activé par défaut** dans le dorsal SDL3 (`R3_SOUND_3D=0` pour des sons plats) : les objets sonores sont
  des entiers de la taille d'un pointeur dans tout le jeu. Sans 3D, tous les sons positionnés jouaient à plein
  volume partout.
- **Outil : chargement direct d'un niveau** (`R3_LEVEL=<niveau>`, natif seulement). `-level:` reste sans effet : le
  portage Mac ne remplit pas la ligne de commande. Avec `R3_LEVEL`, une fois le premier niveau (menumap) en jeu depuis
  200 trames, la colle (`port/glue/r3_glue.c`, avant chaque trame, au pompage des messages) demande le changement de
  niveau comme un script (`GAM_fn_vAskToChangeLevel`), une seule fois ; rien ne change dans `src/`. Exemple :
  `tools/native/run.sh 150 journal R3_LEVEL=Intro_15` (journal : `[R3_LEVEL] menumap -> Intro_15`).
- **Plantage au début du niveau suivant (Intro_15)** dans `CAM_fn_bIsMaterialIgnoredByCamera` : le matériau de
  collision « absent » vaut 0xFFFFFFFF dans les données (mot non relogé, étendu par zéros en natif), mais `cam.c`,
  `functions3.c` et `conditions2.c` le comparaient à `(GMT_tdstCollideMaterial *)-1`, qui vaut 0xFFFFFFFFFFFFFFFF en
  64 bits : la caméra déréférençait 0xFFFFFFFF. Comparaison à `GMT_C_InvalidCollideMaterial` comme le reste du code
  (assembleur PowerPC inchangé). La procédure 70 signalée « non écrite » est `fn_p_stNoneProcedure` (vide).
- **Lums rouges du vol de Murfy parfois impossibles à attraper** : la vue `AI_tdstSector` (`ai_fn1.h`) décrivait par
  des octets inconnus des ancres de listes qui contiennent des pointeurs ; en natif elle gardait les décalages 32 bits
  et lisait le nombre de voisins graphiques et leur liste dans l'ancre des lumières statiques (0 voisin lu dans
  Intro_10 au lieu de 2 à 6). La recherche du perso le plus proche (`fn_p_stCode4PersoLePlusProche` →
  `fn_hGetClosestPersoInSector`), par laquelle Murfy attrape un lum (bit d'IA 0x10000000, 2 m au plus), ne regardait
  que le secteur courant, alors que la plupart des lums proches du trajet sont rangés dans un secteur voisin. La même
  vue servait au test de visée (`fn_bPerso1Point1IntersectPerso2Point2`) et à l'identifiant de transition (fonction
  0x39630). Vue réécrite avec des champs typés comme `SECT_tdstSector` (décalages contrôlés en arm64 et i386,
  assembleur PowerPC inchangé). À confirmer en jouant : un lum manqué au premier tour se reprend ensuite. **Confirmé en jouant le 2026-12-13.** La remise à
  zéro des nœuds marqués « manqué » (type 0x10 → 4) n'est faite que par une macro du comportement initial de Murfy
  (4733576).
- **Décor et lumières qui n'apparaissent qu'au dernier moment** (Intro_10 et suivants) : `fn_xGetSectorZFar` et
  `fn_cGetSectorCameraType` (`src/ai_interp/misc.c`) lisaient le secteur avec une vue partielle aux décalages 32 bits
  (`xZFar` à +0x78). En natif, ces octets sont la moitié basse du pointeur `stActivityInteractions.hFirstElement` :
  plan lointain d'environ −0,03 au lieu de 0 (aucun). `GEO_lCullingBox` éliminait alors toute boîte entièrement
  devant la caméra : les secteurs voisins graphiques (0 visible sur 4 522, contre 3 657 sur 4 533 après correction)
  et leurs personnages (objets de décor, lumières portées) n'apparaissaient qu'une fois la caméra entrée dans leur
  boîte. Le type de caméra du secteur était faux lui aussi. La vue suit les décalages natifs de `SECT_tdstSector`
  (assertion statique ; assembleur PowerPC inchangé). Autres vues partielles du secteur vérifiées (col,
  gam_viewport, sct, think, ai_fn1).
- **Plantage dans la collision de la caméra, suite** (écriture du tampon des faces de l'octree) :
  `COL_g_a_stStaticObstacles` était définie en natif avec un seul obstacle (taille inconnue du registre), alors que
  c'est la table des obstacles de la caméra (`CAM_g_d_stCollisionObstacles`) et de la collision statique (75 au plus,
  fin comparée à l'élément 76). Le 2e obstacle (0x78 octets en natif) écrasait `COL_g_d_lOctreeFaceStamp`, placée
  juste derrière, pendant `COL_fn_vAddInStaticCollisionTable`, entre la lecture et l'écriture du tampon (ASan :
  global-buffer-overflow). Table définie en natif hors du bloc généré, avec 76 obstacles. Une fois ce plantage levé,
  la fin d'Intro_10 a révélé d'autres écarts natifs, corrigés :
  - `fn_vSectInfoCopyClone` (vide dans l'original, 0x188be0) manquait dans la table des blocs des « always » ;
  - la dynamique était allouée aux tailles 32 bits (`blocks.c`, `dnm.c` : bornes prises dans la disposition native) ;
  - `fn_vSimulateMindAllocationFromAnotherMind` découpait l'esprit d'un « always » dans la mémoire qui suit l'esprit
    traduit (tampon natif à part) ;
  - la vue `AI_tdstCine` effaçait la moitié haute de `p_stNext` d'une cinématique ;
  - la vue `HIE_tdstPickInfo` lisait l'élément et la face dans le point touché ;
  - les blocs AGO3 étaient trop petits de 16 octets (base AGO3_Part de 0x30 octets en natif) ;
  - `AGO3_DigitalScoreDisplay_vDesInit` (0x288f0) était absente : écrite d'après l'assembleur, **non vérifiée au
    banc** (état global à fournir). `Process` et `Display` du compteur ne sont pas écrits : l'écran de score de fin de
    niveau ne s'affiche pas encore.
  Le signalement des méthodes nulles couvre les 2 048 emplacements AGO3 (au-delà de 1 024 il remplissait le journal
  jusqu'à couper le jeu). Le gestionnaire de signal (`R3_TRACE_EXIT=1`) affiche l'adresse fautive et pc, lr, fp ; dans
  sa pile, la ligne qui suit `_sigtramp` est le lr (la faute est dans la fonction appelée ou juste après l'appel).
- **Vol plané (hélico) beaucoup trop lent dans Intro_15** : le champ « vitesse » de l'IA (`fn_ucGetFieldSpeed`,
  0x6be80, champ 2) lisait la dynamique en flottants bruts au décalage 32 bits +0x3c (`p_xSpeed[15..17]`) ; en natif,
  le pointeur `m_pCurrentIdCard` décale la suite de 4 octets et la composante Z lue était la vitesse X. En hélico,
  Rayman impose vz = −4 + (vz + 4)·0,95ⁿ (`fix.lvl`, gravité 0), qui doit converger vers −4 m/s ; en natif il
  retombait à −0,20 m/s (60 i/s), −0,39 (37 i/s), et montait même en se déplaçant vers +X. Lecture par les champs de
  `DNM_stDynamics` ; mesuré ensuite : convergence vers −4,0 m/s. Même défaut dans `fn_p_LinkControl` (0x5e620) :
  `p_ulDynamics[2] |= 0x40000000` visait `ulFlags` mais écrivait la moitié basse de `m_pCurrentIdCard` (réinitialisation
  de la mécanique à l'image suivante). Assembleur PowerPC inchangé pour les deux. Fonction 298
  `fn_p_stComputeRebondVector` (0x42180, k·(V − 2(V·N)N), rebond d'une vitesse sur une paroi) écrite et vérifiée au
  banc. Pour les parties
  scriptées : la touche de saut est C (DIK 0x2E, `Key_Sauter` de `fix.lvl`) ; le tutoriel du début d'Intro_15 affiche
  « To jump, press the jump button. » sans bloquer Rayman (corrigé le 2026-12-12 : on l'avait d'abord cru bloquant,
  d'après une lecture erronée du code ; en jeu, Rayman se déplace pendant l'affichage).
- **Effets, cibles et score qui ne s'affichaient pas** (objets cassés, tirs des hoodlums, indicateur de visée,
  « +10 », compteur) : les 29 tables de méthodes AGO3 avaient 73 emplacements nuls (Process, Display, DesInit,
  Kill_Enabled non écrits). Sans Process, les cibles (AGO3_Target, AGO3_OrientedTarget), recréées à chaque trame par
  l'IA, ne mouraient jamais : les 2 048 places se remplissaient (2 048 lignes « méthode nulle »). Vague 22 : les 73
  méthodes, plus `GLI_vDrawWorldSpriteWithUVsOrientedOpt`, `GLI_vDrawWorldQuadWithUVsAndFade` et
  `GLI_vDrawWorldQuadWithUVsAndAlpha`, vérifiées par greffe sur état réel (100 % de couverture de l'original hors code
  inatteignable) : `src/ago/ago3_methods_v22.c`, `ago3_meth_[a-e]_v22.c`, `ago3_init_b_v13.c`, `src/gli/gli_quads_v22.c`.
  Quatre vues partielles d'objets AGO3 commençaient par des octets bruts aux décalages 32 bits au lieu de la base
  `AGO3_tdstObject` (0x30 octets en natif) : celle de `DisplayScore` lisait l'état, le matériau et la position du
  compteur au mauvais endroit ; idem transition, SphericalRadiance et LinkChainComputing (assembleur PowerPC inchangé).
  Diagnostic : `port/glue/r3_ago3.c` (une ligne par couple classe/méthode nulle, bilan à la sortie). À confirmer en
  jouant : le compteur à chiffres et l'écran de score de fin de niveau. **Confirmé en jouant le 2026-12-13.**
- **Outil** : `build.sh` lance `gen_globals.py --apply` sur l'arbre partagé quand l'édition de liens échoue ; si un
  fichier en cours d'écriture ne compile pas, les blocs de globales générées de dizaines de fichiers sont vidés ou
  régénérés autrement. Avec plusieurs agents, construire dans une copie isolée ou avec `R3_BUILD_PASS=2`.
  Depuis le 2026-12-23, cette régénération est désactivée par défaut (`R3_REGEN=1` pour la demander).
- **Cinématique d'ouverture d'Intro_15 muette, puis caméra figée sur Murfy** : la séquence enchaîne
  `cine_intro15_01a` à `01d` (lancées par `NIN_ODA_MultiCineTextLcher`) ; 01d (42 à 70 s) n'a pas de canal caméra,
  la caméra y est forcée par l'IA (ODA_Director et Murfy, SetForce 620/621). Trois écarts natifs corrigés
  (assembleur PowerPC inchangé) :
  - `fn_vPlayEvent` lisait la cible des événements de cinématique avec une vue 32 bits (0x174 octets inconnus puis un
    pointeur) : l'événement n'atteignait jamais `CINE_tdstCine_.ulLastEvent` (fonction d'IA 239), les répliques de
    Murfy et les textes ne partaient pas. Utilise maintenant `CINE_tdstCineActor_.p_stCine` ;
  - `r3snd_vObject3D` (`port/glue/snd.c`) tronquait l'objet du canal des lèvres à 32 bits (plantage dans
    `fn_bObjectTypeAnimationPosition` à la première voix de cinématique) ;
  - `fn_vStopEngineCinematics` effaçait la moitié haute de `tdstState.hNextBrother` au lieu de l'animation de l'état
    de cinématique.
  **Caméra figée sur Murfy pendant 01d, musique suivante jamais demandée** : erreur de décompilation dans
  `fn_vPlayEvent` (0x195320) : les types sonores 0 et 2 des événements d'animation étaient inversés. L'original
  envoie le type 0 à `SND_g_lObjectTypeVoice` et le type 2 à `SND_g_lObjectTypeSound` (noms croisés : la globale
  « Voice » porte les bruitages). La boucle des ailes de Murfy (0x00460006, type 0) arrivait sur le type des voix, et
  la condition d'IA 176 (« une voix joue-t-elle ? »), par laquelle Murfy attend la fin de sa réplique, restait vraie.
  Preuve dans les instantanés rppc : dans l'original, les ailes sont sur le type 1 et le type 2 ne porte que les
  répliques ; le banc aléatoire ne voit pas la différence. Corrigé (seul `fn_vPlayEvent` change d'assembleur) :
  Murf_08_01 à 08_07, puis 005b0006, le tutoriel « To jump… » et le retour de la caméra derrière Rayman.
  `mfn_bSoundPlaying` (0x1eaa00) est réécrite d'après l'original, et les acteurs sont insérés en tête comme dans
  usnd (voir son_usnd.md).
- **Sauvegardes jamais écrites, menu de chargement vide** : le jeu sauvegarde dans `GAMEDATA\SaveGame\<nom>.sav`
  (`fn_vSetDataPathsInBinaryMode`) ; le portage Mac redirige ce dossier vers `~/Library/Preferences/UbiSoft/Rayman 3/
  Saved` (`CRayman3Game::GetDirectoryMappings` : « GameData:SaveGame » → « Saved »). Ici le chemin tombait dans le
  dossier des données (lecture seule) : `\Rayman3\GameData\SaveGame` correspond désormais à `<R3_USER_DIR>/SaveGame`
  (`port/r3_path.c`). Le dossier courant étant virtuel, `FIL_fn_bValidatePath` ne créait rien : une ouverture en
  écriture qui échoue crée les dossiers parents sous le dossier de l'utilisateur (`R3_fopen`). Trois écarts natifs
  corrompaient ensuite le fichier (assembleur PowerPC inchangé) :
  - `SAV2_C_ulElementSize` codé à 24 octets (48 en natif) : nom du champ écrasé par ses drapeaux et sa valeur ;
  - vue `SAV2_tdstAIValue` qui lisait le type du paramètre d'IA au décalage 32 bits +0x0c (+0x10 en natif ; c'est
    maintenant `tdstGetSetParam`) : « save max life » et « save current life » écrits en type inconnu, sans valeur ;
  - options du jeu copiées sur 36 octets depuis `GAM_g_ulDetailsValue`, qui en natif est une globale de 4 octets
    distincte de `GAM_g_stOptions` (même adresse données+0x24c480) : volumes faux à l'écriture, 32 octets écrasés au
    chargement. Elles passent par `GAM_g_stOptions`.
  `fstat` rend la date du fichier (mot à +0x24 de la `struct stat` de la MSL : date affichée et tri de la page de
  chargement) ; `fclose` libère l'emplacement de `fileno`. Vérifié : nouvelle partie (sauvegarde écrite), rechargement
  par Continue, passage d'Intro_10 à Intro_15 (sauvegarde réécrite) ; `tools/savetool.py check` redonne le fichier à
  l'octet près. Même défaut « deux globales pour une adresse » non corrigé : `GAM_g_p_stMicroInfo` et
  `GAM_g_stMicroList` (données+0x278bb4 ; `GAM_fn_vChangeCharacterForMicro` déréférencerait un pointeur nul).
- **Niveau introuvable** : `MNC_fn_hOpenAreaFile` attend le CD en boucle sans fin (`fn_TestTheCDLabel` ne fait que
  relire Ubi.ini). En natif : message (sortie d'erreur et boîte SDL, sauf pilote dummy) puis fin
  (`R3_vFatalMissingDataFile`, `port/win32_window.c`). Cas rencontré : menu en jeu, Charger avec une liste vide, puis
  confirmation (voir bugs_originaux.md) : niveau au nom vide (`GAMEDATABIN\\transit.lvl`). Même traitement pour les
  vignettes, les textures et les démos absentes, où la demande « insérer le CD » se répétait sans fin.
- **Caméra figée de côté après la cinématique d'Intro_15, triangle noir en bas de l'écran pendant le tutoriel** :
  erreur de décompilation dans `fn_p_stCollisionWP` (condition 86, 0x34d20). L'original rend 1 quand le perso est
  **dans** le rayon du point de passage (`fcmpo d² − r², 0` puis `bf gt` vers 1) ; le C rendait l'inverse. Le banc
  aléatoire n'atteignait pas la comparaison (1 cas sans faute sur 4 001) et snaptest ne compare pas la pile, où le
  résultat est écrit. Effet : ODA_Director entrait dès la 4e trame dans `ODA_rul_Director_ExecuteEffect` et n'en
  sortait plus ; il imposait la caméra à chaque trame (SetForce 621, drapeau 0x2000 jamais retiré). StdCam restait
  dans `CHR_Mario` sans passer à `ODA_Mario`, et la caméra imposée sous la pente du sol montrait le dessous du terrain
  (le triangle noir). D'après les instantanés rppc, la caméra de l'original passe en `ODA_Mario` (drapeaux 0x4020,
  dsgvar 64 = 3) quand Rayman passe de `YAM_C_Init` à `YAM_C_Attente` ; c'est maintenant le cas en natif, même
  position de caméra. Greffe sur 5 instantanés réels (résultat hors pile) : ancien code en échec, nouveau identique ;
  seul `fn_p_stCollisionWP` change d'assembleur. `CollisionWP` sert à beaucoup d'IA : les comportements qui
  dépendaient de la valeur inversée reviennent à ceux de l'original. La touche X (`Key_Camera_Look`) passe en
  `ODA_Look`. Diagnostic : `R3_TRACE_CAM=1` (`port/glue/r3_camtrace.c`) écrit une ligne à chaque changement de
  comportement de chaque acteur (modèle en décalage Mac, à nommer avec `build/hd/noms_<zone>.json`), des drapeaux et
  de dsgvar de la caméra, et la position caméra/joueur toutes les `R3_TRACE_CAM_EVERY` trames ;
  `R3_TRACE_DSG=perso:i,j,…` suit des dsgvar quelconques.
- **Lums jaunes dans le ciel d'Intro_15** (cinématique de Murfy) : lums du gestionnaire `FRG_Pickup_Manager_A`
  (NIK_mPickup, `NIK_C_mPickup_DetectFake`), dessinés comme fausses instances
  (`HIE_fn_SendListOfFakeInstanceToViewport`) aux positions d'une variable de conception de type 26 (tableau de
  vecteurs, opérateur 27). Le chargeur natif rangeait chaque réel d'un élément dans son propre mot de 8 octets, alors
  que le jeu lit l'élément à `&a_ulData[3 i]` comme 3 réels contigus (`fn_ucGetDsgVarVector`) : chaque vecteur était
  lu (X, 0, Y). Défaut commun à tous les tableaux de vecteurs de tous les niveaux. Correction : `dsg_word_offN`
  (`port/loader/r3_loader.c`, `tools/loader/translate.py`) garde les 3 réels contigus au début des 3 mots de l'élément
  (taille native inchangée). Outils : `R3_OBJ_DUMP=1` (persos du monde à chaque image capturée : noms, positions,
  état et comportement en décalages de zone, à nommer avec `build/hd/noms_<zone>.json`), `R3_OBJ_HIDE=préfixes|*`,
  `R3_DRAW_PROBE=x,y,r` (dessins proches d'un point de l'image capturée) ; `port/glue/r3_objdiag.c`, `d3d8.c`.
- **Projectiles des cagoulards jamais tirés** : erreur de décompilation dans `fn_p_st_UserEvent_IsSet` (0x35a80,
  conditions 43 et 44) et `fn_p_stMiscCondition` (0x36290, cas 85) : l'original rend faux quand le rangement dans la
  variable de conception échoue (`clrlwi. r0,r3,24 ; bf eq`), le C quand il réussissait. Le tir (« si événement
  utilisateur 0 de l'animation → particule AGO 49 + fonction 78, always `ODA_CagProjMenuE3` ») ne partait jamais
  (reproductible sur l'écran-titre, tirs vers les images 620, 900, 1050). Corrigé ; seules ces deux fonctions changent
  d'assembleur. Banc aléatoire et instantanés aveugles ; greffe à nœuds construits (snap_r4) : original 1, ancien C 0,
  nouveau identique. La condition 43 sert dans la plupart des niveaux et dans le fixe : d'autres effets liés aux
  événements d'animation peuvent revenir.
- **Murfy qui tremble pendant le tutoriel d'Intro_15** (« To jump, press the jump button. ») : les fonctions d'IA
  268 à 270 (`fn_p_stVectorAndAngle`, 0x41be0) n'étaient pas écrites ; l'interpréteur sautait leurs arguments sans
  rien ranger. `NIN_C_Murfy_MoveInFrontOfRay` (actif tant que la réplique de Murfy joue, condition 176) retourne dsg25
  si |angle(dsg25, dsg26)| > 90 avant de placer Murfy (`FixePositionPerso`) : avec un résultat absent, le sens
  changeait d'une image à l'autre (cycle de 4 images sur ≈ 0,95 m, cap ±1,4°). Fonction écrite
  (`src/ai_fn1/maths.c`) : vecteurs normés (nuls sous 1e-5), 269 cosinus borné, 268 angle en degrés, 270 norme du
  produit vectoriel bornée ; pour 268 et 270, l'argument 3 choisit la composante de A × B qui donne le signe (0 : Z,
  1 : X, 2 : Y). Banc (2 504 cas) et greffe sur un instantané d'Intro_15 à nœuds construits (385 cas identiques,
  couverture 97 %). Murfy est immobile devant Rayman, à la position et au cap de l'original (instantanés rppc). Avec
  le dorsal son null, le comportement ne dure que 4 trames : construire avec `R3_SOUND=sdl3` pour le reproduire.
- **Fermeture du jeu à la première accroche à un rebord** (Intro_15, sortie propre sans signal) : erreur de
  décompilation dans `fn_p_stAffectOperator` (0x697a0). Après l'écriture d'un champ du moteur, l'original signale
  l'erreur 34 quand l'écriture rend 0 (champ en lecture seule : `clrlwi. r0,r3,24 ; bf eq` en 0x6a12c) ; le C avait
  le test inversé : toute écriture réussie d'un champ (manette, ombre) devenait une erreur fatale de l'IA (34 < 67 :
  `Erm_g_p_fnCallBackForExit`, puis `exit`). Dans le fixe, la première affectation de champ est `PadGlobalVector` dans
  `YAM_C_AccrocheAuBord` (règle 23 de Rayman) ; suivent les `*=` sur les champs 11 à 16 de `YAM_C_AccrocheRemonte` et
  `PadSector` dans `YAM_C_AccrocheTentativesZencours`. Corrigé (seule cette fonction change d'assembleur) ; greffe sur
  `snap_v6b` à nœuds construits (écritures réussies et champ en lecture seule) : nouveau C identique, ancien C en
  échec. Les écritures de l'orientation, de la date et de l'heure (entrées nulles en natif) rendent 0, 1 et 1 comme
  l'original. Outils : `[erm] error N module M …` dans le journal (les messages d'Erm sont vides dans cette version) ;
  `R3_TRACE_FIELD=1` (`port/glue/r3_fieldtrace.c`) affiche chaque lecture ou écriture de champ par l'affectation
  (numéro, valeur rendue, valeur, perso, cible, modèle, règle et réflexe), et la ligne est toujours écrite avant
  l'erreur de champ. À confirmer en jouant : l'accroche aux rebords. **Confirmé en jouant le 2026-12-13.**
- **Bandes noires et compteur pendant les cinématiques (Intro_15)** : les deux dépendent d'un compteur de l'IA, la
  variable de conception 190 d'`ODA_Director`. Chaque lanceur `ODA_MultiCineTextLcher` y ajoute 1 au départ d'une
  cinématique et retire 1 à la fin ; l'aide de Murfy (`Trigger_Wait` / `Trigger_Help`), `ODA_DemonStratorTxt`, les
  « super-animations » d'attente de Rayman et les effets de caméra du Director (bit 29) font de même. La macro
  0x8817c28 du Director, appelée seulement dans ses règles 2 à 4, lance la procédure 565 et met
  `YAM_GenGratificator.31` à 0 tant que le compteur est non nul (compteur à chiffres caché par
  `fn_p_stAGOProcedure 10028`, commande 2) ; au retour à 0, elle lance 566 et remontre le compteur. Signalé en partie :
  `cine_intro15_02` (porte en bois, lancée par Murfy via `NIN_ODA_MultiCineTextLcher_I3`) sans bandes et avec le
  compteur, sur une version antérieure aux corrections de `fn_p_stVectorAndAngle` et `fn_p_stAffectOperator`. Non
  reproduit sur l'arbre actuel (cinématiques 01, 02 et de l'interrupteur, son null et SDL3) : compteur équilibré et
  bandes présentes. Outils (`port/glue/r3_hudtrace.c`) : `R3_TRACE_HUD=1`, `R3_DEBUG_BIT=perso:bit@trame[;…]`,
  `R3_DEBUG_TP=perso:x,y,z@trame[;…]`, `R3_DEBUG_WHERE=perso,…`, `R3_DEBUG_NOFN=id` ; Intro_15 :
  `R3_DEBUG_BIT=NIN_ODA_MultiCineTextLcher_I3:33@N` lance la 02. Pour un état réel en jeu :
  `R3_TRACE_HUD=1 R3_TRACE_CAM=1 R3_TRACE_CAM_EVERY=0 R3_TRACE_DSG=ODA_Director:189,190`. `R3_TRACE_POS=perso1,perso2`
  (`port/glue/r3_camtrace.c`) écrit à chaque trame position, axes, état, comportement et image d'animation.
- **Eau noire autour des plateaux d'Intro_15** (sol « presque noir ») : erreur de décompilation dans
  `GLI_vAdjustCameraToMirror` (0x173e90, `src/gli/gli.c`). L'aide qui teste la boîte projetée du miroir rendait
  `minX > maxX && minY > maxY`, toujours faux ; l'original (`fcmpo … bf gt`, 0x1740c0 et 0x1742f8) rend vrai quand la
  boîte n'est pas vide. `SCT_fn_vSendSectorWhereIAmToViewportWithMirror` coupait alors le reflet et l'objet du miroir
  (la surface de l'eau, une IPO de type 0x40) : le fond restait noir. Corrigé (`GLI_fn_bProjectedBoxIsVisible`) : l'eau
  reflète le ciel. Indices : l'instantané `snap/01012a90_0` d'Intro_15 est pris dans `GLI_fn_vDrawMirror` ; avant
  correction, 0 appel à cette fonction.
- **Reflet de l'eau incomplet et surfaces en double qui clignotent** (Intro_15) : erreur de décompilation du test de
  masque avant l'envoi d'un module, `HIE_fn_bModuleIsDrawn` (`src/hie/hie.c`). L'original dessine un module en mode A
  (0x00800000) si le bit 0x02000000 est mis, et en mode B (0x01000000) s'il ne l'est pas (`rlwinm.` sur les bits 8, 6
  et 7, dans 5 fonctions : 0x1cf930, 0x1cdf70, 0x1cf790, 0x1cf630, 0x1ce8f0). Le C exigeait le bit 0x02000000 et l'un
  des deux modes. Le reflet d'un miroir, envoyé avec le masque moins 0x2100000 (bit 0x02000000 retiré, 0x16784c), ne
  contenait alors que les particules AGO : ni décor, ni ciel (eau violet très sombre). À l'inverse, les modules du
  mode B étaient dessinés en vue normale par-dessus leur double du mode A : plaques et points de lutte de profondeur
  sur les piliers de la porte et l'arche. Corrigé (`HIE_fn_bMaskSelectsModule`) ; banc identique à l'original sur les
  5 fonctions. L'émulation de l'arrondi D24 de la profondeur n'a pas été nécessaire. Sondes : `R3_PROBE_MIRROR=1|2`.
- **Passes multiples qui se battent** (piliers de la porte d'Intro_15) : le jeu redessine la même géométrie (texture,
  étage suivant, carte d'éclairage, second maillage) avec ZFUNC LESSEQUAL ou EQUAL. Sous MoltenVK, le nuanceur de
  sommets compilé par pipeline en calcul rapide ne donnait pas toujours la même profondeur : des triangles entiers
  basculaient d'une image à l'autre. `invariant gl_Position` dans `r3_fixed.vert`. De fines stries restent là où les
  données ont des faces presque coplanaires distinctes.
- **Capacités d'IndirectX** (instantanés de l'original) : MaxStreams 8, pas de D3DPTEXTURECAPS_PERSPECTIVE, ni
  D3DTEXOPCAPS_DISABLE ni ADDSIGNED/SUBTRACT ensemble (`HEA_g_bCapsOk = WAT_g_bCapsOk = 0`, options d'effets
  0xfffffffc). Le faux Direct3D les reproduit : ronds dans l'eau et reflets de lumière sont coupés comme sur Mac.
  `R3_CAPS_PC=1` rend les capacités d'un PC. Les réductions des textures Mac (points prélevés, niveau 1×1 vide) restent
  utilisées comme dans l'original.
- **Outils** : `R3_TELEPORT=image:x,y,z[;…]` et `R3_TELEPORT_WHO`, `R3_DRIVERINFO=n` (`port/glue/r3_teleport.c`) ;
  `R3_PROBE_PIXEL`, `R3_PROBE_WORLD`, `R3_PROBE_MIRROR`, `R3_PROBE_ALPHA`, `R3_D3D_TEXDUMP` sur tous les niveaux et
  formats (`port/glue/d3d8.c`). Lieux d'Intro_15 : plateaux et eau (228, 66, 0), arche de la porte (262, 50, -4), à
  partir de l'image 4100.
- **Plantage dans `fn_p_stIsSoundPlaying`** (condition d'IA « ce son joue-t-il ? », fonction 0x38460, Intro_15) : la
  référence d'événement sonore passait par `uParam.lValue` et un prototype en `ubiS32` (`ai_fn1.h`) : l'adresse était
  tronquée à 32 bits, puis déréférencée par `SND_fn_bIsSoundPlaying`. Elle passe maintenant par `pValue` et un
  `R3_uintptr_t` ; en natif, `SND_fn_bIsSoundPlaying` retrouve l'événement de la colle par `R3_SND_pstEventFromRef`
  (comme les requêtes de son). Assembleur PowerPC inchangé.
- **Plantage dans `AGO3_vBurryDiedParts`** (Intro_15, adresse fautive 0x100000010) : la table de méthodes d'un objet
  AGO3 était écrasée par la fumée des poings. Les Init d'`AGO3_FistSmoke` et d'`AGO3_TurningFistSmoke` prennent
  l'indice des sprites modulo 64 pour 50 sprites par côté (bogue de l'original, `cmplwi 64` à 0x2d6bc) : les sprites 50
  à 63 du côté 1 sortent de l'objet, et le parcours de Process, qui revient à 0 au rang 50, part au-delà. Les booléens
  `a6_bBelow` (0 puis 1) tombaient sur la table du bloc voisin (0x100000000), lue au DesInit. En natif, les indices
  tournent modulo 50 partout (`AGO3_M_FistNext`/`AGO3_M_FistPrev`). Autres écarts natifs dans le tas AGO2_MEM, relevés
  en comparant les dispositions 64 et 32 bits des vues AGO3 : `AGO3_HurricaneUpper` (0x5d0 octets pour 0x4b0 alloués)
  et `AGO3_LightExplosion` (+8) reçoivent la place de leur structure native ; les vues d'`AGO3_vAddPart` pour
  LightExplosion, SnowEffect et LinkChainComputing ignoraient un pointeur placé avant leurs champs. Code PowerPC
  inchangé. Outils (`port/glue/r3_agocheck.c`) : `R3_AGO_CHECK=1` vérifie la table des blocs AGO2_MEM avant et après
  chaque étape d'`AGO_vProcessAllParts` et signale la première incohérence (trame, étape, classe du bloc précédent) ;
  en ASan, le tas est empoisonné hors des données des blocs ; `R3_AGO_TEST=fist` reproduit le débordement. Restent,
  comme dans l'original : `AGO3_g_p_vTurningFistSmoke` (pointeur brut, périmé après `AGO2_MEM_Shrink`),
  `AGO3_SimpleSparks_vInit` (garde `this` pendant `AGO2_MEM_Alloc`), et une lecture hors de
  `AGO3_a10_stScoreDigitUV[10]` dans `AGO3_DigitalScoreDisplay_vDisplayScore`.
- **Poings de Rayman qui traversent les murs** (Intro_17, vitraux et ferronneries de la tour, épreuve du poing courbe) :
  seul le premier poing lancé après le chargement touchait le décor. À la création d'un « always »,
  `fn_vCollSetCopyClone` (0x181fc0) recopie l'ensemble de collision du modèle sur 68 octets, soit
  `offsetof(tdstCollSet, a_hColliderActors)` en 32 bits ; en natif, ces 68 octets s'arrêtaient au milieu des pointeurs :
  ni les zones privilégiées, ni les drapeaux de collision, ni la fréquence n'étaient recopiés. Au retour, le poing marque
  sa zone ZDM 0 « privilégiée désactivée » (procédure 357 de la macro de retour de `YAM_Poing`) ; l'original l'efface au
  lancer suivant en recopiant le modèle, le natif la gardait : objet ZDM vide, aucun obstacle, ni rebond (fonction 298)
  ni retour sur un mur. La copie utilise `offsetof`. Même défaut corrigé dans `fn_vMSSoundCopyClone`,
  `fn_vStdGameCopyClone` et `fn_v3dDataCopyClone` (16, 100 et 436 octets codés en dur → `sizeof`, assertions en 32 bits ;
  assembleur PowerPC inchangé). Mesuré sur la galerie d'Intro_17 : les poings rebondissent sur les vitraux au lieu
  d'aller jusqu'à 18 m au-delà. Outil : `R3_TRACE_POS_DNM=1` (avec `R3_TRACE_POS=?` pour les « always ») ; pour se
  placer dans Intro_17, `R3_DEBUG_TP=Rayman:x,y,z@trame` (là où `R3_TELEPORT` provoque souvent un « game over »).
- **Voix de cinématique muettes au loin** : le micro unique est celui de la caméra (`StdCamer`), qui suit la caméra
  de cinématique ; ce n'est pas la cause. Trois écarts du dorsal SDL3 et de la colle avec usnd : (1)
  `CWavResObj::f_vSet2DParams` (0x26cd30, même test sur PC) n'applique le volume 3D qu'aux sons à drapeau 8 et le
  panoramique qu'à ceux à drapeau 0x10 ; les répliques `VD_` en 0x16 ou 0x6 (toutes celles de Murfy dans Intro_17) ne
  sont jamais atténuées, le dorsal les coupait au-delà de 64 m ; (2) l'atténuation propre à l'objet (rappel 13,
  `fn_bObjectTypeAnimationRollOff` : saturation, fond et plancher `int2dB(ucRollOffFlag)` du MSSound) était ignorée ;
  (3) l'audibilité par secteur se teste sur tous les micros avec le rappel 12 (`mfn_bApplySectorActivation`,
  0x1e5b30). `R3_SOUND_TRACE=1` affiche les gains 3D de chaque son positionné et les refus du sémaphore d'événement
  (7 pour les voix : une voix de Rayman en cours refuse une réplique, comme dans l'original). Cas signalé non
  reproduit : à confirmer en jouant. **Confirmé en jouant le 2026-12-13.**
- **Musique arrêtée en cours de jeu (Intro_20)** : `Play_MIt_Con_01ExploInB` (programmes 005b00c0 et 005b0187)
  contient une partie de 10 échantillons (`005b0131`). Le mixeur finissait le thème quand une partie se terminait avant que
  le fil du jeu ait préparé la suivante ; il rend maintenant du silence le temps d'une image tant que le thème n'est pas
  fini (`OnEndPart` de l'original redemande toujours une partie). Sur les 799 programmes de thème relevés alors (803
  recomptés le 2026-12-12, `docs/son_banques.md` §4.3), ce sont les deux seuls à partie aussi courte. `R3_SOUND_STATS=1` signale un thème fini sans successeur.
- **Plantage dans le morphing de Globox (Wood_11, réveil des hoodlums)** (`fn_vStaFree` ← `MOR_fn_vDeleteGeometricObject`
  ← `MOR_fn_xMorphing2`) : un objet morphé libre gardait un `hVisualSet` qui désignait les données du niveau. Un point
  d'arrêt matériel sur ce champ a désigné `WPG_fn_lShortestPath` (plus court chemin des hoodlums) : `a_hClosed` et
  `a_hOpen` (pointeurs) étaient alloués à 4 octets par nœud et débordaient sur les blocs voisins du tas ; le retrait
  d'un nœud ouvert ne déplaçait que la moitié des octets. Même défaut dans la copie de chemin de
  `WPG_fn_hRecursiveBuildBestOrderedPathFromAtoB`. Tailles en `sizeof(WP_tdstGraphNode *)` (assembleur PowerPC
  inchangé). Vérifié sous ASan : plus de libération invalide, 7 000 trames avec morphing et hoodlums. Au passage, la vue
  `MOR_tdstGeometricObject_` (nombre de points à +0x24) est `GEO_tdstGeometricObject` en natif : les contrôles de
  compatibilité de `MOR_fn_xMorphing` comparaient des moitiés de pointeurs.
- **Plantage en rechargeant une partie depuis un niveau avec du feu** (Wood_10, menu en jeu F3 → Charger ; signal 10
  dans `FX_FxList_vDeleteAll` ← `fn_vDesInitLevelLoop`) : la table des méthodes de C_FireFx (`FireFx_g_a_vVtbl`,
  données+0x10108) générée pour le natif n'avait qu'un mot nul ; la destruction des feux appelait le destructeur
  (entrée 2) hors du tableau. Tables de C_FireFx et C_BaseFx et leurs destructeurs (0xfc250, 0xfb8a0) écrits en natif
  dans `src/fx/fx.c` ; assembleur PowerPC inchangé. Reproduit par entrées scriptées (chargement de K, puis rechargement).
- **Ptizêtres danseurs trop rapides (Menu_00)** : `Mic_mDancingTeen` tourne ses canaux (`fn_p_st3DProc` 240, 243 à 245)
  selon `sin(k·phase)` calculé par le DJ (`Mic_mDJ`). La phase avance de 720° par période de 8 marqueurs musicaux
  (emplacement 1 lu par la fonction 436, vidé par la procédure 812). Sans marqueurs, la période reste à la valeur
  provisoire de 450 ms au lieu d'environ 3,7 s (marqueurs `MbackNNN` toutes les 0,46 s dans `MG_Skate_01Ska*`) :
  1 634 °/s mesurés contre environ 195 °/s attendus. Corrigé le 2026-12-11 : le dorsal SDL 3 rend les repères du
  thème audible (`R3SND_MARKER_MUSIC`, étiquette), la colle les range dans les emplacements comme
  `CMusicMarkerNotifTarget::fv_vVarChanged` (voir son_usnd.md, § Marqueurs), et le chargeur copie le nom de
  l'emplacement comme une chaîne. Menu_00, 60 s : variable 3 du DJ à 3 731 ms (médiane), soit environ 193 °/s ; les
  `MbackNNN` arrivent dans l'emplacement 1 (« MBack »).
- **Diagnostic** : `R3_TRACE_EXIT=1` (pile d'appels à la fin du programme et sur signal fatal), `R3_TRACE_EVENTS=1`
  (événements de fenêtre SDL).
- **Données de transition / plein écran** : le réglage `FullScreen` du portage vaut 0 par défaut (fenêtre).
- **Plein écran et fenêtre** (2026-12-11) : `FullScreen=1` dans `\Preferences\Rayman3Port.ini` ouvre le jeu en plein
  écran ; ⌘⌃F ou ⌥↩︎ (Alt+Entrée) bascule en cours de partie (la touche du raccourci est cachée au jeu jusqu'à
  son relâchement : Entrée ne valide rien), et le choix est enregistré (`PeekMessageA`,
  port/win32_window.c). Plein écran du bureau (pas de changement de mode de l'écran) : le jeu rend toujours à sa
  résolution (`Width`×`Height`), et la copie vers l'écran (`r3v_vPresent`) met l'image à l'échelle, proportions
  gardées, bandes noires. La couche hôte tient une taille logique (la résolution du jeu) : `R3HOST_WindowGetSize`
  la rend quelle que soit la fenêtre (GetClientRect, GetPortBounds, résolution courante), la souris est convertie
  en coordonnées logiques (et `MouseWarp` à l'inverse). En fenêtre, une taille plus grande que l'écran utilisable
  (résolution en pixels d'un écran Retina, comme 3024×1964) donne une fenêtre réduite, proportions gardées, au lieu
  d'une fenêtre coupée. La chaîne d'échange Vulkan est recréée dès que la taille en pixels de la fenêtre change.
- **Optimisation de la construction native** : `tools/native/build.sh` compile en `-O2` par défaut (`R3_OPT=-O0` pour
  le débogage), avec des garde-fous pour un code décompilé : `-fno-strict-aliasing` (vues et mots relus sous d'autres
  types), `-fwrapv` (débordement signé comme sur PowerPC), `-fno-delete-null-pointer-checks`, `-ffp-contract=off`
  (aucune contraction flottante : les FMA de l'original sont explicites). Mesuré sur l'écran-titre : le travail du
  moteur et de l'affichage passe d'environ 613 à 62 échantillons sur 10 s (≈ 10 fois moins de processeur) ; partie
  scriptée jusqu'à Intro_15 sans plantage (écran de score de fin d'Intro_10 affiché). La cadence ne change pas : elle
  est fixée par les limiteurs du jeu (`FrameRateLimit` de la boucle principale, et surtout la synchronisation
  adaptative `GLI_DRV_vFlipDeviceWithSyncro`, qui attend en tournant à vide et se cale sur la moitié de la fréquence
  d'affichage + 20 % (36 i/s à 60 Hz) dès qu'une des 59 dernières images a été lente ; la fausse Direct3D annonce
  toujours 60 Hz). Le rendu Vulkan prend 0,4 à 0,7 ms par image (≈ 400 dessins).
- **Limite d'images par seconde** : réglage `MaxFPS` de `\Preferences\Rayman3Port.ini` (section `Rayman3`),
  remplacé par la variable d'environnement `R3_MAX_FPS` ; 60 par défaut, 0 : pas de limite. Appliquée à la fin de
  chaque image (`Present`, `port/glue/d3d8.c`) avec l'horloge monotone de `r3_sys` ; la synchronisation verticale du
  dorsal Vulkan reste active (`R3_VK_NOVSYNC` pour l'ôter). Mesuré : 30,0 images/s avec `R3_MAX_FPS=30`.

## Performances, haute résolution et risques pour la suite du jeu (2026-12-11)

Machine : MacBook Air M3 (GPU à 10 cœurs, MoltenVK), version `-O2`, rendu hors écran (`SDL_VIDEO_DRIVER=dummy`),
niveau chargé directement (`R3_LEVEL`), Rayman immobile au point de départ.

**Outils du banc** :
- `R3_RENDER_STATS=1` donne aussi la durée GPU d'une image, mesurée par deux horodatages Vulkan (début du tampon
  d'envois, fin du tampon de dessin) relus après la barrière de l'image, et le nombre de passes de rendu par image ;
- `R3_REFRESH_HZ=n` : fréquence d'affichage annoncée au jeu (60 par défaut). La synchronisation adaptative
  (`GLI_DRV_vFlipDeviceWithSyncro`) attend tant que l'image dépasse 60 % de cette fréquence : avec une valeur haute
  (100000), `R3_MAX_FPS=0`, `R3_VK_NOVSYNC=1` et `FrameRateLimit=0` dans `Rayman3Port.ini`, le jeu tourne aussi vite
  qu'il peut (mesure seulement : la logique n'est pas faite pour ces cadences) ;
- résolution : `Width` et `Height` de `\Preferences\Rayman3Port.ini` (section `Rayman3`).

**Mesures** (images/s sans limite ; GPU en ms par image) :

| niveau | 1024×768 | 1920×1080 | 2560×1440 | 3840×2160 |
|---|---|---|---|---|
| Wood_10 | 790 (1,2) | 352 (2,8) | 208 (4,8) | 95 (10,5) |
| Swamp_60 | 616 (1,6) | 256 (3,9) | 149 (6,7) | 109 (9,2) |
| Sea_10 | 803 (1,2) | 339 (2,9) | 203 (4,9) | 94 (10,6) |
| Knaar_70 | 652 (1,5) | 281 (3,6) | 165 (6,1) | 72 (13,8) ; 45 (22,2) en fin de série, machine chaude |

Autres niveaux en 1024×768 : Intro_15 1 299 i/s, Sk8_00 1 608, Mount_50 692, Tower_40 1 253, Fact_34 608, Lept_15 647,
Endgame 1 658. Environ 380 dessins par image, 30 à 60 pipelines, une seule passe de rendu par image.

- **La 4K tient 60 images/s** sur un M3 d'entrée de gamme, de justesse sur Knaar_70 machine chaude. Le coût est
  **entièrement au GPU** et suit le nombre de pixels ; le processeur (moteur et traduction Direct3D) reste sous
  ~1,3 ms par image sur un cœur, quelle que soit la résolution.
- **Cause principale : le `discard` du test alpha**, présent dans l'unique nuanceur de points pour toutes les
  pipelines. Sur un GPU à tuiles (Apple, et la plupart des GPU mobiles), un nuanceur qui peut rejeter un point
  empêche l'élimination des surfaces cachées : chaque couche superposée est calculée en entier. Essai (nuanceur
  sans `discard`, non gardé : il casse le test alpha) en 4K : Wood_10 10,5 → 3,6 ms, Knaar_70 13,8 → 8,9 ms,
  Swamp_60 9,2 → 6,4 ms.
- **Mémoire** : empreinte d'environ 450 Mo dans Wood_10 au départ ; ramenée à 245 Mo (voir « Mémoire » ci-dessous).

**Pistes d'optimisation**, par gain attendu :
1. **Fait (2026-12-11)** : deux variantes du nuanceur de points, compilées du même source (`-DR3_NO_DISCARD`) ;
   la clé de pipeline (`bDiscard`) prend celle avec `discard` seulement si le test alpha est actif avec une fonction
   autre que ALWAYS. Image inchangée par construction : sinon le nuanceur reçoit la fonction 8 ou 0, pour laquelle
   `alphaPass` est toujours vrai (captures de Wood_10 : écarts entre ancien et nouveau rendu du même ordre qu'entre
   deux lancements de l'ancien, dus à l'horloge ; feuillages découpés intacts). En 4K : Wood_10 10,5 → 5,3 ms
   (95 → 183 i/s), Sea_10 10,6 → 7,6 ms, Knaar_70 13,8 → 10,5 ms (72 → 95 i/s), Swamp_60 9,2 → 8,6 ms.
   **Fait (2026-12-12)** : nuanceur de points spécialisé par pipeline. `r3_fixed.frag` lit ses étages de texture
   (opérations, arguments, drapeaux de transformation, texture liée, argument résultat), le spéculaire et le
   brouillard dans des constantes de spécialisation (`SC_…`) ; `r3v_vFragSpec` (r3_render_vulkan.c) les calcule
   comme `r3v_vFillUniforms` remplit le bloc de constantes, et elles entrent dans la clé de pipeline. Le
   compilateur ne garde que le chemin utile au lieu d'interpréter les quatre étages à chaque point. Même source,
   même calcul : avec `SC_SPEC` = 0 (`R3_VK_NOSPEC=1`), lecture dans le bloc comme avant. Vérifié par un essai
   temporaire qui décodait les constantes comme le nuanceur et les comparait au bloc à chaque dessin (Wood_10,
   Swamp_60, Knaar_70, Sea_10, Mount_50, Fact_34, Endgame et le menu : aucun écart sur des centaines de milliers
   de dessins) et par captures. Essai préalable : un nuanceur réduit à texture × couleur (faux) ramenait Wood_10
   en 4K de 13,9 à 1,0 ms, l'interprétation des étages était donc l'essentiel du coût.
   Mesuré en 4K (GPU en ms par image, machine chargée par un autre programme : valeurs absolues plus hautes que le
   tableau ci-dessus, comparaison faite en alternant) : Wood_10 14 → 2,1, Swamp_60 7,2 → 2,2, Sea_10 21,8 → 3,2,
   Knaar_70 24,6 → 4,7. Pipelines : 44 → 65 (Wood_10), 66 → 102 (Sea_10), 42 → 76 (Knaar_70) ; création totale
   inchangée (Sea_10 : 127 → 134 ms, la plus longue 56 → 41 ms) : un nuanceur spécialisé se compile plus vite.
2. Pour les machines modestes (GPU mobiles, Raspberry Pi 5, consoles portables) : rendu interne à résolution
   réduite et mise à l'échelle à la présentation (le tampon arrière est déjà séparé de l'image d'échange) ; anneaux
   dimensionnés au besoin réel (fait, voir « Mémoire ») ; textures en 16 bits (R5G6B5, A4R4G4B4,
   A1R5G5B5, formats d'origine des données Mac) ou compressées (BC1-3, ASTC/ETC2 sur mobile) ; libérer la copie en
   mémoire centrale des textures qui ne sont plus verrouillées.
3. Attachements de la passe. **Fait (2026-12-12)** : un effacement de toute la cible avant tout dessin ouvre la
   passe avec `loadOp` CLEAR (huit variantes compatibles de la passe : couleur, profondeur, gabarit) au lieu de
   `vkCmdClearAttachments`, que MoltenVK traduit par un dessin plein écran ; c'est le cas une fois par image
   (1,0 passe par image, effacée au chargement). Gain non mesurable sur machine chargée (Wood_10 en 4K, en
   alternance : 13,8 ms de part et d'autre, avant la spécialisation), image inchangée.
   Non fait : `storeOp` DONT_CARE pour la profondeur. La passe ne sait pas à son ouverture si elle sera la dernière
   de l'image sur cette cible (une cible de rendu texture, un miroir peuvent la couper et la rouvrir avec
   `loadOp` LOAD) ; faux dans ce cas, pour un gain d'environ 33 Mo écrits par image en 4K.
4. Processeur : rien de pressant (≤ 1,3 ms par image sur M3). Sur une machine 5 à 10 fois plus lente, on reste
   sous 16 ms ; l'attente active de `GLI_DRV_vFlipDeviceWithSyncro` brûlait en revanche du processeur. **Fait
   (2026-12-11)** : `QueryPerformanceCounter` (port/win32_sync.c), que cette boucle relit, reconnaît une série de
   lectures rapprochées (16 d'affilée à moins de 50 µs) et dort 250 µs avant chacune des suivantes
   (`R3SYS_SleepUs`) ; le code du jeu est inchangé, l'attente dépasse son terme d'au plus ~0,3 ms, une lecture
   isolée n'est jamais retardée ; `R3_BUSY_WAIT=1` rend l'attente active. Mesuré dans Wood_10 (13 s, machine
   chargée par ailleurs) : 3,28 → 1,64 s de processeur (25 → 13 % d'un cœur).

**Risques pour la suite du jeu** (inventaire du 2026-12-11) :
- Dix niveaux de la suite du jeu chargés directement (Sk8_00, Swamp_60, Sea_10, Mount_50, Tower_40, Knaar_70,
  Fact_34, Lept_15, Endgame, Intro_15), 35 s chacun : aucun plantage ; messages connus seulement (somme de contrôle,
  procédure 70), plus un avertissement ERM 73 (« pas dans la liste des objets toujours actifs ») dans Knaar_70 :
  venu des données, pas du portage (relevé du 2026-12-11) : un script y désactive l'état « toujours actif » de
  `XAP_GlobAccessoire_Bulles`, qui n'est ni dans la liste chargée (15 persos, cohérente : Rayman, caméra, Globox,
  générateurs…) ni marqué toujours actif dans ses propres drapeaux (`ucMiscFlags` 0x0e, sans 0x40) ;
  `fn_vChangeDynamicAlwaysActiveState` signale puis efface l'erreur, sans autre effet, comme l'original.
  Rayman reste immobile : le jeu réel (ennemis, mécanismes, cinématiques) n'est pas couvert.
- Les 149 pointeurs de fonction restés nuls dans les tables natives (« pas en C ») sont tous sans effet :
  fonctions vides dans l'original (`fn_p_stDummy`, procédures 70 et 151 `DeletePersoFromGame`, `LogFile`,
  `mr r3,r4 ; blr`), fonctions qu'aucun niveau n'utilise (Bézier et interpolation Bt3WP, ProtFunction, NamesFunc,
  GetCPUCounter, GetXBoxRegion), champ `SizeOf` des blocs d'objet jamais appelé, ou fin de
  `AI_g_a_fnOperatorTable` déclarée trop grande (1 164 octets « jusqu'à la table suivante ») qui recouvre des tables
  de sauts et la table des champs, définie ailleurs (`ai_fn2/aides.c`).
- Restent à faire : ~~la lecture des vidéos~~ (faite le 2026-12-11, section « Vidéos »), ~~la partie de sortie des
  sons~~ (`GetOutroPart`, faite le 2026-12-11, docs/son_banques.md). Les opérations de texture non traduites
  (`PREMODULATE`, `BUMPENVMAP`, `BUMPENVMAPLUMINANCE`) ne sont jamais demandées : tout le code du jeu
  (`src/gli`, `src/wat`) ne pose que des constantes, `DISABLE`, `SELECTARG1/2`, `MODULATE`, `MODULATE2X`, `ADD` et
  `BLENDCURRENTALPHA`, toutes traduites (r3_fixed.frag). Relevé `R3_D3D_STATS` dans onze niveaux (Wood_10,
  Swamp_60, Sea_10, Mount_50, Tower_40, Knaar_70, Fact_34, Lept_15, Endgame, Sk8_00, Intro_15) : seules les
  opérations 1 à 5 apparaissent, aucun état `BUMPENVMAT`.

## Mémoire (2026-12-11)

Empreinte physique (`footprint`) dans Wood_10, 1024×768 : **446 Mo → 245 Mo**. Les configurations Mac conseillaient
128 Mo (minimum) à 256 Mo de mémoire centrale et 16 Mo de mémoire vidéo.

**Répartition avant** (`vmmap`, `malloc_history` avec `MallocStackLogging=1`) :
- anneaux du rendu Vulkan : 176 Mo, réservés d'avance et entièrement résidents (mémoire partagée avec le GPU) :
  sommets 32 Mo, index 8, constantes 16, transit 32, pour chacune des deux images en vol. Mesuré au plus haut sur
  onze niveaux : 3,2 Mo de sommets, 0,2 d'index, 0,8 de constantes, 7 Mo de transit (chargements) ;
- tampons d'arguments Metal de MoltenVK (jeux de descripteurs) : environ 45 Mo ;
- images du GPU : 37,5 Mo de textures (BGRA 8 bits, mipmaps) et les cibles de rendu ;
- côté jeu (malloc, ~95 Mo) : blocs du moteur aux tailles de l'original (binaire 18 Mo, temporaire du fixe 12 Mo,
  temporaire du niveau 4,5 Mo…, ~39 Mo), zones du chargeur natif (données du fixe et du niveau traduites en
  64 bits, ~28 Mo), copies des surfaces de texture de la fausse Direct3D (~30 Mo), tampons de sommets (~4 Mo) ;
  le son ne pèse presque rien (~3 Mo, lecture en continu).

**Fait** :
- anneaux à 8 Mo (sommets), 1 Mo (index), 2 Mo (constantes), 8 Mo (transit) par image en vol, **agrandis à la
  demande** (`r3v_ulAllocGrow` : tampon doublé, l'ancien libéré à la fin de l'image ; pour les constantes, nouveau
  jeu de descripteurs ; message `[vulkan] … ring grown`). Auparavant, un anneau plein faisait perdre le dessin
  en silence. Vérifié en partant de 64 Ko : 26 agrandissements dans Wood_10, image complète ;
- `MVK_CONFIG_USE_METAL_ARGUMENT_BUFFERS=0` posé au démarrage du rendu sur Apple (sans écraser une valeur de
  l'utilisateur) : −45 Mo, et rendu un peu plus rapide (Wood_10 1024×768 : 1 272 → 1 614 i/s ; 4K : 3,6 → 3,4 ms
  de GPU) ;
- statistiques de mémoire dans `R3_RENDER_STATS` : anneaux au plus haut, images du GPU (actuelles et au plus
  haut). Attention : la réserve d'horodatages des statistiques coûte elle-même ~40 Mo sous MoltenVK.

**Répartition après** (Wood_10, sans statistiques) : 89 Mo d'images et mémoire privée du GPU (textures 37,5 Mo,
cibles de rendu, pilote), 46 Mo de mémoire partagée avec le GPU (anneaux 38 Mo), 98 Mo de malloc (jeu, chargeur,
copies des textures), le reste en code et données des bibliothèques. Autres niveaux : Knaar_70 224 Mo, Intro_15
238 Mo, Sea_10 273 Mo. En 4K, le tampon arrière et la profondeur ajoutent ~70 Mo.

**Mesurer** : l'allocateur de macOS rend les pages libérées au système quand il veut (de quelques secondes à plus
d'une minute après un chargement ; `malloc_zone_pressure_relief` n'y change rien) : `footprint` donne selon l'instant
245 ou 320 Mo dans Wood_10. La part du jeu se lit dans la colonne ALLOCATED de `vmmap --summary` (mémoire vivante) ;
la part du GPU (« graphics ») est stable.

**Part du GPU** (Wood_10, 1024×768, hors écran) : 135 Mo = 89 Mo privés (images 37,5 Mo dont ~31 de textures et ~6
de cibles de rendu ; ~51 Mo internes au pilote Metal et à MoltenVK) + 46 Mo partagés (anneaux 38 Mo, pilote ~8).
Selon la résolution : 640×480 131 Mo, 800×600 133, 1024×768 135, 1920×1080 148. Avec une vraie fenêtre, la chaîne
d'échange ajoute ~3 images.

**Copies des textures libérées** (fausse Direct3D, `port/glue/d3d8.c`) : un niveau de texture que le jeu finit
d'écrire (D3DXLoadSurfaceFromMemory, déverrouillage) est envoyé tout de suite à la couche de rendu et sa copie en
mémoire centrale est libérée ; un accès ultérieur en recrée une, vide (le jeu réécrit toujours un niveau entier ;
une relecture serait signalée par `[d3d] texture … read back after its copy was freed`, jamais vu dans Wood_10, Knaar_70,
Sea_10, Intro_15 et le menu). `R3_D3D_KEEPTEX=1` garde les copies. Mémoire vivante du jeu dans Wood_10 : 120 → 95 Mo ;
pic d'empreinte 382 → 351 Mo. Les textures du jeu sont en 24 et 32 bits (formats 20 et 21) : la piste des textures
16 bits tombe.

**Pics** (importants pour une machine sans mémoire virtuelle) : à chaque chargement, la mémoire privée du GPU monte
de ~45 Mo pendant 1 à 2 s puis redescend (87 → 132 → 88 Mo). Ce ne sont ni nos images (le pic des images reste
37,5 Mo), ni l'effacement des textures à leur création, ni le regroupement des envois (essais sans effet) ; la montée
coïncide en partie avec la création des pipelines. Interne au pilote Metal : propre à macOS, à revoir sur un autre
dorsal. Côté jeu, le pic vient des blocs temporaires du chargement et des zones du chargeur.

**Pistes restantes** :
- blocs du moteur : le bloc « binaire » (18 Mo) sert au chargement de l'original ; avec le chargeur natif, une
  partie pourrait ne plus servir (à mesurer avant d'y toucher : ce sont des tailles de l'original) ;
- les données du niveau sont plus grosses en 64 bits (pointeurs de 8 octets) : inévitable (surcoût non mesuré).

## Parties jouées (2026-12-13)

Confirmé en jouant (version Mac, `build/jouer.sh`) : fin d'Intro_10 (Murfy piloté jusqu'à l'embranchement), lum
manqué repris au tour suivant, accroche aux rebords, voix de cinématique au loin et bandes noires des cinématiques,
compteur à chiffres et écran de score de fin de niveau (cages comprises) ; sauvegarde et chargement ; deux pouvoirs
de Rayman ; film d'introduction d'une nouvelle partie. Pas encore essayés en natif : la manette, les boss, les
mini-jeux et niveaux bonus, l'album photo, les films de fin de niveau dans leur enchaînement réel, les mondes
après Wood_11.

## Synchronisation adaptative (2026-12-13)

**Symptôme** (signalé en jouant Intro_17) : chutes régulières et passagères de la cadence. **Cause** : la
synchronisation du jeu d'origine, `GLI_DRV_vFlipDeviceWithSyncro` (0x1008d0, `src/gli/gli_v8.c`). Elle garde la cadence
des 59 dernières images (mesurée avant son attente) ; sa cadence plancher est la plus basse d'entre elles + 20 %, et
si ce plancher tombe entre la moitié de la fréquence d'affichage et cette fréquence (30 à 60 images/s), elle le
fixe à 60 % de la fréquence, 36 images/s : elle attend alors que chaque image dure au moins 27,8 ms. Une seule image
plus lente que ~50 images/s (20 ms) bride donc le jeu à 36 images/s pendant les 59 images suivantes (~1,6 s), puis
il repart à 60. Mesuré dans Intro_17 en 3024×1964, machine chargée par un autre programme (~3 cœurs) : 59 images
à 27,8 ms à chaque fois, déclenchées par des images de ~20 ms (moteur ou limiteur retardés par la charge), sans
création de pipeline ni envoi de texture.

**Réglage `AdaptiveSync`** (Rayman3Port.ini, 0 par défaut ; `--set AdaptiveSync=1`) : à 0, l'attente du jeu est
sautée (`#ifdef R3_NATIVE` autour de la condition de la boucle ; assembleur PowerPC inchangé, `asmdiff` : 0 fonction
modifiée) et la cadence est tenue par la limite `MaxFPS` du portage et la synchronisation verticale ; la mesure des
cadences et le reste de la fonction ne changent pas. La fréquence d'affichage annoncée n'a pas été touchée : elle
fixe aussi la durée d'une trame du jeu (`GAM_g_ulFrameLengthTicks`) et le rythme des textures animées. Mesuré (même
niveau, 45 s, en alternance) : d'origine 542 images ≥ 25 ms (phases à 36 images/s), moyenne 19,5 ms ; par défaut
3 images ≥ 25 ms, moyenne 17,9 ms.

**Reste** : des images de 15 à 21 ms (moyenne 17,9 ms au lieu de 16,7), comptées dans le temps du jeu : sans doute
le limiteur du jeu lui-même (`FrameRateLimit`, `Sleep` en millisecondes à la fin de la trame) et la charge de la
machine. Non traité.

**Outil** : `R3_FRAME_SPIKES=ms` (25 si vide ou 1 ; `port/glue/d3d8.c`) écrit chaque image plus longue que le
seuil, avec sa répartition (jeu, présentation, attente du limiteur) et ce qui s'est passé pendant l'image
(pipelines créées et leur durée, textures envoyées) : « [spike] frame 805: 23.4 ms (game 2.4, present 0.5,
attente 20.5) ; pipelines +0 (0.0 ms) ; textures +0 (0 Ko) ».

## Profileur intégré (2026-12-13)

`R3_PROF=FICHIER.csv` (`port/r3_prof.c`, `port/r3_prof.h`) : une ligne par image dans le CSV (durée, temps de chaque
zone, mémoire toutes les 30 images) et un bilan dans `FICHIER.csv.txt`, récrit toutes les 600 images et à la sortie :
moyenne, médiane, 95e et 99e centiles et maximum de chaque zone, répartition des durées d'image, 20 images les plus
lentes avec leur répartition, mémoire actuelle et au pic. Sans `R3_PROF`, un point de mesure coûte un test.

- **Zones** (fil principal seulement ; une zone imbriquée dans elle-même compte une fois) : `moteur` (fn_vEngine et
  ordres de l'IA ; dedans `ia`, `mecanique`), `echange` (GLD_bFlipDeviceWithSynchro ; dedans `sync_jeu`, l'attente de
  la synchronisation adaptative, `presentation`, R3REN_Present, et `limiteur`, MaxFPS), `affichage` (fenêtres de
  joueur et objets superposés ; dedans `dessins`, traduction Direct3D 8 et envoi), `textures` (conversion et envoi
  des niveaux modifiés), `pipelines` (création Vulkan, compilation Metal), `entrees`, `sommeil_jeu` (Sleep du jeu :
  limiteur FrameRateLimit de fn_vOneTrame), `attente_passive`, `fichiers` (fread du jeu), `profileur`. Les zones de
  premier niveau se partagent l'image ; le reste est `autre`. Les points de mesure de `src/` (main.c, gli_v8.c,
  col_characters_v8.c) passent par `R3_PROF_BEGIN`/`R3_PROF_END` de `src/platform/r3_port.h`, vides hors du natif :
  assembleur PowerPC inchangé (`asmdiff` : 0 fonction modifiée).
- **Mémoire** : empreinte physique (`R3SYS_ProcessMemory` : `phys_footprint` sous macOS, le chiffre du Moniteur
  d'activité, mémoire du GPU comprise ; mémoire résidente sous Linux), tas de la bibliothèque C, blocs du jeu
  (GlobalAlloc, suivis par le profileur), images et tampons du GPU (`R3REN_GetStats`), et le reste (code, pilotes,
  MoltenVK, pipelines Metal).

**Premier relevé** (Wood_10, 3024×1964 hors écran, AdaptiveSync=0, 3 000 images, machine peu chargée) :
- image : moyenne 18,5 ms (54 images/s), médiane 18,3, 95 % 20,3 ; travail du jeu ≈ 2,6 ms (moteur 0,6 dont IA 0,19
  et mécanique 0,10 ; échange 0,8 dont présentation 0,65 ; affichage 1,2 dont dessins 0,67) ; **sommeil du jeu 15,5 ms**
  (médiane 15,6, jusqu'à 18,8) : le limiteur FrameRateLimit dort ~1,5 à 2 ms de trop à chaque image, d'où 54 et non
  60 images/s. Le limiteur MaxFPS du portage n'attend presque jamais (médiane 0).
- images lentes : seulement au chargement (textures 51 ms et fichiers 18 ms dans une image de 300 ms).
- mémoire : empreinte 302 Mo (pic 354 au chargement, image 270) ; tas 97 Mo dont blocs du jeu 36 ; images du GPU
  37,5 ; tampons du GPU 38 ; **reste 130 Mo** (182 au pic : les +50 Mo du chargement sont hors de tout ce qui est
  compté, du côté du pilote graphique et de MoltenVK).

**Cadence corrigée (même jour)** : sous macOS, un sommeil de 14 ms dure ~2 ms de plus (mesuré : 2,3 ms en moyenne,
3,6 au plus, sur 200 essais ; la classe de qualité de service « interactive » n'y change presque rien : 2,0 ms). Le
fil du jeu prend désormais la politique « temps réel » de macOS (`THREAD_TIME_CONSTRAINT_POLICY`, période 1/60 s,
calcul attendu un tiers de période, préemptible ; `R3SYS_ThreadSetFramePacing`, appelé par `port/glue/r3_glue.c` ;
`R3_NO_FRAME_PACING=1` pour comparer) : dépassement 0,02 ms en moyenne, 0,06 au plus. Le limiteur MaxFPS dort jusqu'à
0,3 ms de l'échéance (au lieu de 1,5) puis attend activement. Wood_10 en 3024×1964 : image médiane 16,65 ms, 95 %
16,66 (60 images/s ; avant 18,3 et 20,3, 54 images/s), 2 995 images sur 3 000 sous 17,5 ms (les autres au
chargement) ; temps processeur inchangé (17,5 % d'un cœur avec, 16,9 % sans, tous fils compris).

## Mémoire, deuxième passe (2026-12-13, avec le profileur)

Wood_10 hors écran, mesures répétées (`R3_PROF`, `footprint`, `malloc_history` avec `MallocStackLogging=lite`).
Attention : un essai « en 3024×1964 » précédent tournait en 1024×768 (le jeu avait réécrit son ini) ; les chiffres
ci-dessous sont vérifiés par la taille des images du GPU.

**État avant** (3024×1964) : empreinte 354 Mo (pic 410 au chargement). Tas de la bibliothèque C 126 Mo : blocs du
moteur 37,9 (`Mmg_fn_vInitSpecificBlock`, tailles de l'original), copies en mémoire centrale de l'image et de la
profondeur de l'émulation Direct3D 34,0 (`r3d_lCreateDevice`), zones des niveaux du chargeur 30,2 (`zone_open`,
`zone_layout`, `r3l_load_fix`), le reste en petits blocs. GPU : images 84 Mo (textures 37,5 ; image et profondeur
à la taille de l'écran), tampons 38 Mo (anneaux de 19 Mo par image en vol).

**Fait** :
- anneaux du GPU au départ 4 Mo de sommets, 0,5 d'index, 1 de constantes, 4 de transit (au lieu de 8, 1, 2, 8) ;
  plus haut mesuré 2,3, 0,17, 0,8, 4 Mo (le transit se vide avant de grandir) : **tampons du GPU 38 → 19 Mo** ;
- copies de l'image et de la profondeur créées seulement au premier verrouillage (`r3d_p_ucSurfBits`) : le tas
  baisse de 34 Mo, mais pas l'empreinte, ces pages n'ayant jamais été écrites (calloc d'un grand bloc : pages nulles
  à la demande) ; l'espace d'adressage, lui, baisse.

**Après** : empreinte 331 à 335 Mo (pic 385 à 390) en 3024×1964, 284 Mo (pic 334) en 1024×768 ; image 16,65 ms.
Ces 284 Mo ne se comparent pas aux 245 Mo de la première passe : `footprint` donnait déjà 245 ou 320 Mo selon l'instant
(« Mesurer », plus haut), et rien ne montre une hausse. Les tampons du GPU et le tas, mesurés à part, ont baissé.

**Ce qui reste, et ce qui a été écarté** :
- ~52 Mo de mémoire privée du GPU hors de nos images (« Owned physical footprint (graphics) » 137 Mo pour 84 d'images
  en 3024×1964, 89 pour 37,5 en 1024×768) : coût fixe de MoltenVK et du pilote Metal, indépendant de la résolution ;
  la spécialisation des nuanceurs n'y est pour rien (même empreinte avec `R3_VK_NOSPEC=1`). Seul un dorsal Metal
  direct l'éviterait.
- le pic de chargement (+50 Mo) est surtout de la mémoire graphique récupérable (« reclaimable », 44 Mo au pic).
- rendre au système la mémoire libérée après chaque chargement (`malloc_zone_pressure_relief`) : sans effet (les
  grands blocs sont vivants, pas en cache) ; essai retiré.
- blocs du moteur (gestionnaire Mmg, module HMU ; bilan du profileur, `R3GLUE_vMmgReport`) : 36,4 Mo réservés, 15,9
  utilisés au plus haut dans Wood_10, 17,1 dans Knaar_70 (binaire 18 Mo : 7,2 et 6,2 ; fixe temporaire 12 : 6,8 ;
  niveau temporaire 4,5 : 1,5 et 3,6 ; niveau 1 : 0). Les blocs ne sont pas remplis à la création (modes 12 et 13,
  sans le bit de remplissage) : seules les pages touchées comptent dans l'empreinte ; réduire les réservations ne
  gagnerait que de l'espace d'adressage sous macOS. Utile en revanche pour une machine où toute réservation coûte
  (Vita) : tailles à régler sur ces relevés, avec une marge.
- pas de fuite : sur 2 minutes de Wood_10, le tas passe de 90,8 à 91,6 Mo par paliers puis reste stable (caches).
- reste à voir : les petits blocs (45 Mo de pages « Malloc Small »).

## Portage Vita : premiers pas (2026-12-13)

- **Compilation** (vitasdk, arm-vita-eabi-gcc 15.2, ARMv7 32 bits, newlib) : les 279 fichiers de `src/` compilent
  avec les `_Static_assert` actifs (les dispositions de l'original tiennent en 32 bits) ; la colle aussi depuis que
  `R3_size_t` est le `size_t` de la cible ; restaient la couche système POSIX (`PATH_MAX`, `d_type` : couche Vita
  écrite depuis, plus bas), deux outils de mise au point (`dlopen`) et libjpeg (installée depuis par `vdpm` avec
  zlib et libpng).
- **Chargeur en 32 bits** : tables ARMv7 (`tools/loader/README.md`, « Vita ») ; banc `ldrtest` empaqueté en `.vpk`
  et exécuté dans Vita3K (`tools/loader/vita3k_ldrtest.sh`) : **62 zones Mac et 62 zones PC identiques octet pour
  octet** à la référence `translate.py --cible=armv7` ; arm64 inchangé (62/62). Les temps de Vita3K (traduction à la
  volée) ne disent rien de la console.
- Trouvé en route : le banc enchaînait les niveaux sans libérer les fichiers lus (le chargeur les recopie) ; sur le
  tas de 192 Mo de la Vita, la 15e zone épuisait la mémoire et le chargeur lisait un pointeur nul (`calloc` non
  vérifié dans `bulk`) : banc corrigé, allocation vérifiée.
- Vita3K : `~/Applications/Vita3K.app`, firmware 3.74 (liste de mises à jour de Sony), stockage émulé
  `~/Library/Application Support/Vita3K/rayman3-fs` (chemin dans la configuration globale de Vita3K).
- **Couche système Vita** (`port/sys/vita/r3_sys_vita.c`, `R3_SYS=vita`) : fils du noyau (`sceKernelCreateThread`,
  détruits en sortant ; ce qu'ils reçoivent est copié sur leur pile, la structure peut être libérée aussitôt), verrous
  `LwMutex` (récursifs au besoin), conditions `LwCond` créées à la première attente avec le verrou reçu (elles sont
  liées à leur verrou dès la création ; contrat noté dans le fichier, respecté par `port/win32_sync.c`), temps
  `sceKernelGetProcessTimeWide` et `SceRtc`, fichiers `sceIo` avec un tampon de lecture de 64 Ko par fichier (newlib
  n'en a qu'un de 1 Ko, et chaque appel système coûte sur la console) et lectures positionnées (`sceIoPread`), ce qui
  sert aussi aux fichiers virtuels des données PC. Dossiers : `ux0:data/rayman3` (données), `…/user`, `…/tmp`. Pile
  minimale des fils 1 Mo sur Vita au lieu de 8 (`R3SYS_C_ulMinThreadStack`).
- **Banc de la couche système** (`tools/native/systest.c`, le même pour tous les dorsaux) : temps, verrous, 4 fils et
  conditions (réveil, délai), fichiers (morceaux de 1 octet à 70 Ko, déplacements, `r+b`, ajout, fin de fichier,
  date), fichiers virtuels, répertoires, mémoire : 77 vérifications, **0 échec sur macOS et sous Vita3K**
  (`tools/native/build_systest_vita.sh`, `tools/native/vita3k_systest.sh`). Trouvé par le banc : le dorsal POSIX
  disait réussir `R3SYS_PathMakeDir` sur un *fichier* du même nom (`EEXIST`) ; il vérifie maintenant que c'est un
  dossier.
- Avec ce dorsal, tout `port/` (hors rendu, hôte, son et films, à écrire pour la Vita) et la colle compilent pour la
  Vita, sauf les deux outils de mise au point qui chargent l'exécutable d'origine (`dlopen`, macOS seulement).

## Le jeu sur Vita : hôte, construction, premiers lancements (2026-12-13)

- **Hôte Vita** (`port/host/vita/r3_host_vita.c`) : écran 960 × 544 (l'affichage est fait par le rendu GXM ; la
  « fenêtre » est un jeton non nul, une poignée nulle étant un échec pour le jeu) ; commandes présentées comme une
  manette DirectInput dans l'ordre des réglages par défaut du jeu, relevés par `R3_DUMP_CONTROLS=1` : △ 0 vue libre,
  ○ 1 grimace, ✕ 2 saut, □ 3 tir, L 4 roulade, R 5 pas de côté, SELECT 8 aide, START 11 menu, sticks en axes X/Y et
  Z/Rz, croix en chapeau ; la croix donne aussi les flèches du clavier et ✕ la touche Entrée (menus). Processeur à
  444 MHz, GPU à 222 MHz, pas de mise en veille. Tas de 192 Mo, pile du fil principal 4 Mo.
- **Journal** : `ux0:data/rayman3/user/r3.log`. Avec la bibliothèque C de vitasdk, chaque fil a ses flux standard
  (`__getreent`) et ils ne mènent nulle part (stdout sur le descripteur 0, stderr fermé) ; rouvrir ou remplacer
  `stdout` ne change pas ce qu'écrit `printf`. Le fil principal reçoit le fichier comme flux standard, les écritures
  des autres fils sur les descripteurs 0 à 2 sont interceptées (`--wrap=_write_r`). **Variables d'environnement** :
  lignes `CLÉ=VALEUR` de `ux0:data/rayman3/user/env.txt` (ex. `R3_RENDER_STATS=1`, `R3_LOADER_VERBOSE=1`).
- **Réglages par défaut sur Vita** : 960 × 544, textures 16 bits, plein écran (`port/win32_config.c`).
- **Construction** : `tools/native/build_vita.sh` → `build/vita/rayman3.vpk` (titre R3PORT001, 1,6 Mo) : 314
  fichiers en 26 s, `_Static_assert` de taille actifs (les dispositions 32 bits tiennent), alias de fonctions par
  `--defsym`. Les deux diagnostics des objets AGO3 (`r3_ago3.c`, `r3_agocheck.c`) se compilent aussi (`r3_dladdr.h` :
  sans table des symboles, adresses brutes). Données : dossier `Data` du jeu Mac dans `ux0:data/rayman3`.
  `tools/native/vita3k_jeu.sh` lance le jeu dans Vita3K (données en liens symboliques, lecture seule).
- **Chemins** : un chemin déjà traduit pour l'hôte (« ux0:data/… ») était pris pour un chemin Mac (volume « ux0 »)
  et redoublé (`ux0:data/rayman3/data/rayman3/Videos`) : `R3_bHostPath` garde tel quel un chemin qui commence par le
  dossier des données ou de l'utilisateur ; `R3SYS_PathIsAbsolute` (couche système) remplace le test `[0] == '/'`.
- **Chargeur en 32 bits, deux trous comblés** (invisibles au banc des 62 zones, dont la référence avait les mêmes) :
  une structure dont la disposition native est celle du fichier n'était jamais recopiée sur ARMv7 (0 type à
  recopier), et le jeu la lit en place dans le tampon de la zone avec ses mots pointeurs du fichier : table des
  langues de `FON_g_stGeneral` à 0x520c (textes nuls, menus), liste des familles parcourue avec un type aberrant
  (8,6 millions de lectures nulles). Désormais, sur une cible 32 bits, toute structure qui contient un pointeur est
  recopiée et traduite comme en 64 bits (`translate.py`, `need` ; 173 types), et chaque mot relogé restant dans le
  tampon (hors unité, ou unité de 4 octets) y reçoit son adresse native, comme le relogement de l'original
  (`bulk`, miroir `inplace_ptrs` dans `translate.py`, liste `r3l_debug_inplace_slots` pour le banc). Vérifié :
  ARMv7 sous Vita3K 62/62 zones Mac identiques à la référence, arm64 inchangé (62/62).
- **Sous Vita3K** : le jeu démarre, charge le fixe et le menu, affiche à ~55–60 images/s émulées (~400 dessins par
  image), 27 nuanceurs compilés puis repris du cache, mémoire vidéo 17 Mo sur 64, principale 21 sur 37. Restant :
  après ~3 000 images au menu, la caméra standard (« StdCamer ») passe dans `fn_vDynamInit` avec une dynamique nulle
  (lecture et écriture à l'adresse 8 que Vita3K tolère, que la console ne tolérerait pas). **Cause** : au changement
  de niveau, un acteur du fixe est seulement désinitialisé (`fn_bIsInFix`), les autres sont détruits ; la liste des
  objets du fixe était déclarée `a_hObject[1]` dans `src/ai_engine/engine_object.c`, et GCC (Vita), sachant la taille
  de la globale, ne regardait que le premier objet (désassemblage : une seule comparaison) : la caméra (rang 1) était
  détruite puis réinitialisée sans dynamique. Clang (macOS) ne le fait pas. **Correction** : taille réelle (20) sous
  `R3_NATIVE` (asmdiff : 0 modifiée), et `-fno-aggressive-loop-optimizations` pour toute la construction Vita (le code
  décompilé a d'autres tableaux de taille 1). Vérifié : 9 600 images en 200 s sous Vita3K, aucun accès invalide.
- **Premier lancement sur la console : `sceGxmInitialize` en échec** (mémoire insuffisante). Le tas newlib de 192 Mo
  est réservé au démarrage dans la mémoire principale de l'application ; sans mode étendu, il ne restait pas de quoi
  loger le tampon de paramètres de GXM (16 Mo) ni les réserves du rendu. Vita3K ne borne pas la mémoire (166 Mo
  encore libres après le tas). **Correction** : `ATTRIBUTE2=12` dans `param.sfo` (mémoire principale étendue).
  Le journal donne désormais la mémoire libre au départ (principale, cdram, phycont), le code d'erreur de
  `sceGxmInitialize` et tout bloc refusé.
- **Son : le dorsal SDL3 du Mac, tel quel.** Le vitasdk ne fournit que la SDL2 ; `tools/native/build_sdl3_vita.sh`
  construit la SDL3 officielle (même version que le Mac, 3.4.18) pour la Vita, statique, réduite au son (pilote
  `sceAudioOut` ; 44,1 kHz passe par le port BGM, SDL convertit les flottants en 16 bits), dans
  `build/vita-deps/sdl3`, hors du vitasdk ; `build_vita.sh` la construit si elle manque (`R3_SOUND=null` : silence).
  Seul changement du dorsal : son résolveur de chemins sans casse passe par la couche système (`R3SYS_PathStat`,
  `R3SYS_DirOpen`) au lieu du système de fichiers de SDL. Vérifié : sous Vita3K, la musique du menu enchaîne ses
  parties en temps réel (le rappel audio est tiré), aucun accès invalide, ~56 images/s comme sans son ; Mac
  inchangé (thèmes de Wood_10). Coût du mixeur sur la console : à mesurer.
- **2D en morceaux (console et Vita3K)** : textes réduits à une lettre sur six qui clignotaient, menus
  méconnaissables, logo du titre absent ; barre de vie juste jusqu'au premier pouvoir (minuteur), fausse ensuite.
  La colle envoyait pourtant les mêmes dessins qu'au Mac (`R3_TRACE_2D=N` : dessins aux sommets transformés de
  l'image N, comparés Mac / Vita). **Cause** : une transformation de texture posée par le jeu reste active ; le
  nuanceur des sommets transformés lit alors `uTM0`, que `r3g_vVertexUniforms` n'écrivait pas pour eux (retour
  anticipé) : coordonnées de texture prises dans les restes d'un autre dessin. **Correction** : matrices de texture et
  brouillard écrits aussi pour la 2D (comme le dorsal Vulkan). Au passage : D3DTEXF_NONE sur une texture à niveaux
  réduits lie un descripteur à un seul niveau (`sceGxmTextureSetMipmapCount(0)` ne bornait pas au niveau 0) ; échecs
  des appels de libgxm comptés et journalisés ; `R3_GXM_SRC=1` écrit le source des nuanceurs à côté du cache ;
  `R3_GXM_TEX32=1` force les textures en 32 bits (mise au point). Vérifié par l'utilisateur sous Vita3K : affichage
  correct.
- **Films : version HD convertie, image décodée par le matériel.** La version HD (PS3/XBLA) a 11 des 20 films en
  Bink 1280×720 à 30 i/s, cinq pistes de son dans l'ordre du PC (corrélation des enveloppes : 1,000 sur la
  diagonale, kna60) ; il lui manque les petits films (balloon, brkplier, bulb, crzplier, hammer, harry, james,
  satyr, toilet), pris du PC (meilleurs que le Mac), et feral, zonic (propres au Mac). `tools/video/convert_films.sh
  SORTIE HD [PC] [MAC]` produit `<nom>.mp4` (H.264 Main 3.1 sans son, 960×544 noté 16:9 pour la HD et feral, 640×480
  pour le PC, 320×240 pour zonic ; côtés multiples de 16) et le son en Ogg Vorbis, `<nom>_<langue + 1>.ogg` ou
  `<nom>.ogg` : 213 Mo pour les 22 films. Le décodeur Bink de ffmpeg signale un bloc inconnu sur la dernière image
  de quelques films HD (écartée, sans effet). Lecteur commun (`r3_movie.c`) : dossier des films (`FilmsDir` de
  Rayman3Port.ini, `R3_VIDEO_FILMS_DIR`, ou « films » des données) cherché avant le PC, `.mp4` (+ `.ogg` de la
  langue) puis `.bik` (les .bik HD s'y lisent tels quels au Mac). Dorsal `port/video/avplayer/` (Vita) : SceAvPlayer
  pour l'image (NV12 converti en B8G8R8A8 sur le processeur, BT.601 ; `R3_AVP_VU=1` si U et V étaient inversés),
  stb_vorbis (`port/third_party/stb_vorbis.c`, domaine public ou MIT) pour le son ; la poignée de SceAvPlayer est
  une adresse (au-dessus de 0x80000000 : 0 seul est un échec). Sur la console : copier le dossier produit dans
  `ux0:data/rayman3/films`. Vérifié : Vita3K (qui charge le vrai `libsceavplayer.suprx`) joue ubi (184 images, son
  Ogg), feral, zonic ; Mac (ffmpeg) joue les mêmes fichiers et menu30 en langue 1 pendant Wood_10.
- **Films sur la console.** (1) Le décodeur ne démarrait pas (lecteur inactif, 0 ms, aucune image ; Vita3K jouait
  tout) : chaque bloc d'images doit être un bloc CDRAM aligné par le noyau (`SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT`,
  ≥ 256 Ko) et déclaré à GXM, comme dans le portage de The Nomad Soul ; les blocs non rendus par le lecteur sont
  libérés à la fermeture (le deuxième film manquait de CDRAM : ~25 Mo libres derrière le rendu, ~16 Mo par film
  en 960×544). Films réencodés en H.264 Baseline (264 Mo). La poignée de SceAvPlayer est une adresse : 0 seul est un
  échec. (2) Saccades : la conversion NV12 → B8G8R8A8 lisait la CDRAM, hors cache du processeur. Désormais l'image
  du décodeur est lue par le GPU sur place : format `R3REN_FMT_NV12` et `R3REN_TextureSetExternal` dans l'interface
  de rendu (GXM : texture `YUV420P2_CSC0` ; Vulkan, null : refusé, le lecteur garde la conversion),
  `R3VID_NextFrameNative` dans l'interface vidéo, 4 images de sortie au lecteur (lues jusqu'à trois images
  d'affichage plus tard). `R3_AVP_CPU=1` rend la conversion sur le processeur ; événements du lecteur au journal
  avec `R3_TRACE_VIDEO`.
- **Stick droit : caméra.** Les données du jeu prévoient la caméra au stick droit : l'IA lit à chaque image
  `Action_Pad0_AxeZ` et `Action_Pad0_AxeV` (axes 2 et 5 d'IPT ; `R3_DUMP_IPT=1` liste les actions d'entrée et leurs
  mots-clés, image 200), mais `INO_fn_wRealReadJoystick` (Mac) ne rangeait que X et Y. Sous `R3_NATIVE`, Z, Rx, Ry,
  Rz sont rangés aussi (asmdiff : 0 modifiée) ; l'hôte Vita met le stick droit en Z et Rz. Réglages de la caméra
  (sensibilité, inversions) : ceux du jeu. Au Mac, l'hôte SDL3 donne les axes bruts de la manette : selon le
  modèle, Rz peut être une gâchette (à reprendre avec la correspondance des manettes de SDL).
- **Gels sur la console : le journal.** Profileur (`R3_PROF`) sur 374 s de jeu : les gels de 370 à 1 250 ms sont
  tous dans la présentation, aux images multiples de 300, celles de la ligne de `R3_RENDER_STATS`. Le journal était
  écrit sans tampon sur la carte mémoire : jusqu'à une seconde par ligne. Désormais l'hôte Vita range tout ce qui va
  au journal (descripteurs 0 à 2 et celui du fichier) en mémoire (256 Ko) et un fil l'écrit toutes les 100 ms ;
  les lignes de plusieurs fils ne s'entremêlent plus (lignes coupées du fil de SceAvPlayer). Hors gels, le jeu
  tient 20 ms par image en médiane (dessins 7,7 ms, moteur 3,3 ms), 31 ms au 95e centile.
- **Arrêt en quittant par le menu, avec `R3_PROF`** (vidage `psp2core` : ELF gzip, notes THREAD_INFO,
  THREAD_REG_INFO, MODULE_INFO ; décalage de l'adresse dans le segment de code de rayman3.elf, puis addr2line) :
  accès aux données dans `__malloc_update_mallinfo`, sur le fil des pointes du profileur, qui appelait encore
  mallinfo pendant qu'exit() démontait le processus. Le fil est arrêté avant la sortie (`atexit`).

## Thème du début de niveau joué deux fois (2026-12-13)

Au début d'intro_10, l'ouverture du thème (0x005b0000, partie 0x167) s'entendait deux fois. Le jeu demande deux
fois le même thème : `fn_vInitLevelLoop` lance le thème d'ambiance du niveau, puis l'IA du niveau le redemande
(`SND_fn_s32SendRequestSemaphoreSound`), 0,04 s plus tard. Le gestionnaire de thème (source de `themeprog.hxb`,
`SetNewTheme`) n'a pas de cas « même thème » : la nouvelle instance attend la fin d'un fondu (transition 0), puis
repart du début. usnd crée une instance de programme à chaque lecture (`CExtraEventActor::mfn_bPlay`) ;
`PostponedPlay` ne fait que limiter le nombre de lectures par image. Dans l'original, rien ne garantit donc une
seule ouverture ; mais à l'oreille c'est un défaut. Portage (`port/glue/snd.c`, `r3snd_lPlay`) : un thème redemandé
sur le même canal moins de 2 s après son départ garde l'instance qui joue (sa poignée est rendue) ; plus tard (après
une mort…), il repart comme dans l'original. `R3_SOUND_TRACE=1` signale chaque cas.

## Rendu GXM pour la Vita : premier jet (2026-12-13)

- **Textures 16 bits gardées** : l'interface de rendu laisse passer les formats 16 bits de Direct3D (R5G6B5,
  X1R5G5B5, A1R5G5B5, A4R4G4B4 : `R3REN_TEX_FMT_…`, `R3REN_TextureFormatSupported`). L'émulation Direct3D
  (`port/glue/d3d8.c`) les envoie tels quels quand le dorsal les accepte, sinon les convertit en B8G8R8A8 comme avant
  (Vulkan, null : inchangés, rendu macOS vérifié). Sur Vita, les textures du mode 16 bits prennent moitié moins de
  place.
- **Dorsal** `port/render/gxm/` : `r3_render_gxm.c` (mémoire du GPU en deux bassins découpés par listes de trous,
  libérations différées de trois images ; anneaux de sommets et d'index par image en vol, attente par notifications ;
  trois tampons d'affichage et file d'affichage de libgxm ; une scène par cible, profondeur chargée et rangée à chaque
  scène ; textures linéaires avec niveaux réduits ; cibles de rendu avec leur profondeur ; effacements par
  quadrilatères ; état fixe appliqué seulement quand il change) et `r3_gxm_shaders.c` (nuanceurs Cg écrits selon
  l'état, calculs repris de `r3_fixed.vert` et `r3_fixed.frag`, mais tout ce que l'état fixe est écrit en dur ;
  compilés par `libshacccg.suprx` chargé depuis `ur0:data`, gardés dans `R3SYS_UserDir()/shaders`).
- **Banc de rendu** `tools/native/rentest.c`, le même pour tous les dorsaux : effacements, sommets transformés ou non,
  quatre formats de texture, modulation, test alpha, fusion, deuxième étage, éclairage, brouillard, profondeur, sens
  des faces. Référence macOS (Vulkan hors écran) : `tools/native/build_rentest.sh` → `build/rentest/rentest.png`.
  Vita : `tools/native/build_rentest_vita.sh`, `tools/native/vita3k_rentest.sh`.
- **État** : compile et se lie pour la Vita sans avertissement ; sous Vita3K, démarrage de libgxm, mémoire,
  affichage, relecture et PNG fonctionnent. Aucun dessin n'est encore vérifié : Vita3K n'a pas le compilateur de
  nuanceurs. Il faut copier `ur0:data/libshacccg.suprx` de la console dans le stockage de Vita3K
  (`~/Library/Application Support/Vita3K/rayman3-fs/ur0/data/`) ; ce fichier de Sony ne va jamais dans le dépôt.
- **Avec le compilateur** (copié de la console dans le stockage de Vita3K, 2026-12-13) : les 13 programmes se
  compilent (libshacccg du SDK 3.0.0, 1,07 s la première fois, 4 ms ensuite depuis le cache), 27 dessins et 6
  effacements passent sans erreur. L'image ne peut pas être relue sous Vita3K : il rend sur le GPU de l'hôte et ne
  recopie pas les surfaces dans la mémoire émulée (essayé avec `disable-surface-sync: false`, et avec
  `memory-mapping: disabled` : que des zéros). La vérification de l'image se fait sur la console, ou en regardant
  la fenêtre de Vita3K.
- **Sur la console** (PS Vita 2000, 2026-12-13) : image conforme à la référence macOS. Écart des couleurs sur
  toute l'image : 1,1 niveau en moyenne ; textures B8G8R8A8, R5G6B5, A4R4G4B4, fusion et deuxième étage à 8 niveaux
  au plus. Les points des cases à la frontière opaque/transparente de la texture A1R5G5B5 testée en alpha (2,9 % de
  la zone) passent le test sur la Vita et pas sur le Mac (alpha filtré à ~50 %, de part et d'autre du seuil 128), et
  le sol lointain est ~10 niveaux plus clair (choix des niveaux réduits en incidence rasante) : différences de
  matériel, pas d'erreur. Niveaux réduits linéaires, sens des faces, demi-point, formats 16 bits : justes du premier
  coup (les interrupteurs `R3_GXM_NOMIPS` et `R3_GXM_CULL_SWAP` ne servent pas). L'alpha du tampon arrière garde ce
  que la fusion y écrit (le Mac relit 255) : sans effet à l'écran. Compilation des 13 nuanceurs sur la console :
  3,9 s (~0,3 s chacun) ; le jeu en demandera des centaines, d'où des saccades à la première partie tant que le cache
  se remplit : à prévoir, un préchauffage au chargement ou un cache livré avec le portage (nuanceurs générés,
  compilés par le compilateur de l'utilisateur).
- Points vérifiés au premier dessin (voir ci-dessus) : disposition des niveaux réduits des textures linéaires (`R3_GXM_NOMIPS=1`
  pour l'écarter), sens des faces (`R3_GXM_CULL_SWAP=1`), demi-point de Direct3D, couleurs des formats 16 bits.

## Budget mémoire pour la Vita (2026-12-13)

Mesuré sur macOS (arm64), dans les réglages de la Vita (`--set Width=960 --set Height=544 --set BitDepth=16`),
niveau choisi par `R3_LEVEL` (la ligne de commande « -level: » ne fait rien : un premier relevé fait avec elle
mesurait sept fois le même écran), profileur `R3_PROF` :

| niveau   | tas en jeu | tas au plus haut (chargement) | textures GPU | tampons GPU | blocs du jeu (réservé / utilisé) |
|----------|-----------:|------------------------------:|-------------:|------------:|---------------------------------:|
| intro_15 | 86 Mo      | 119 Mo                        | 34 Mo        | 19 Mo       | 36,4 / 15,6 Mo                   |
| swamp_50 | 89–91      | 115                           | 34           | 19          | 36,4 / 15,8                      |
| tower_30 | 84–85      | 113                           | 34           | 19          | 36,4 / 15,4                      |
| wood_10  | 87–91      | 122                           | 36           | 19          | 36,4 / 15,0                      |
| mount_50 | 92–93      | 119                           | 34           | 19          | 36,4 / 17,5                      |
| fact_40  | 87–88      | 124                           | 34           | 19          | 36,4 / 17,3                      |
| knaar_10 | 85–88      | 121                           | 35           | 19          | 36,4 / 15,0                      |

- **Ça tient** : au pire 124 Mo de tas pendant un chargement et 55 Mo côté GPU, en 64 bits (pointeurs de 8 octets ;
  moins en 32 bits). La Vita a ~365 Mo de mémoire principale pour une application et 128 Mo de mémoire vidéo : le
  tas de 192 Mo prévu laisse ~70 Mo de marge au pic. Le reste de l'empreinte macOS (~110–170 Mo : code, MoltenVK,
  Metal, SDL) n'existe pas sur la console. Pas besoin de rogner les blocs du jeu (36 Mo réservés pour 15–17,5 utilisés,
  tailles de l'original) : gardés tels quels, ~18 Mo à reprendre si un jour il le faut.
- **Contenu du tas** (outil `heap` de macOS, Mount_50) : blocs du jeu par `GlobalAlloc` 39,7 Mo ; tampons des zones
  du chargeur 15,5 Mo (copie du fichier, dont le vrac reste lu en place par le jeu : textures, etc.) et 9 Mo de
  données traduites ; copie du fixe 4 Mo ; copies des tampons de sommets 6 Mo ; sons 2 Mo.
- **Textures** : 34 Mo même en 16 bits, car l'interface de rendu ne reçoit que du 32 bits (l'émulation Direct3D
  convertit avant `R3REN_TextureUpdate`). Le dorsal GXM pourra garder les formats 16 bits (U5U6U5, U4U4U4U4,
  U1U5U5U5) : il faudra que l'interface les laisse passer ; ~17 Mo de gagnés.
- **Temps de chargement** : sans les films d'introduction (`R3_NO_VIDEO=1`), le chargeur traduit le fixe en 49 ms
  et Wood_10 en 111 ms (`R3_LOADER_VERBOSE=1`), image de changement de niveau 130–150 ms sur le M3 ; même 20 fois
  plus lente, la Vita resterait à quelques secondes, plus la lecture de la carte mémoire.
- **Profileur** : un fil relève l'empreinte et le tas toutes les 5 ms et le bilan donne leurs maximums
  (« tas au plus haut », « empreinte au plus haut ») : un chargement tient dans une seule image et l'échantillon
  toutes les 30 images le ratait. Le maximum que macOS devrait tenir (`max_size_in_use`) y vaut toujours 0.

## Écran large : 3D élargie, 2D gardée en 4:3 (2026-12-13)

- **3D** : déjà correcte. `GLI_xAdjustCameraToViewport2` (src/gli/gli_misc.c) compare le rapport hauteur/largeur de
  la fenêtre à 4:3 (0,75) ; plus large, il garde l'angle vertical et élargit l'horizontal d'autant (« Hor+ ») ; rapports
  de pixel à 1 (gld.c). Vérifié : l'image en 960×720 est exactement le centre de l'image en 1280×720.
- **2D et objets superposés** : placés en proportion de l'écran, donc étirés de 33 % en 16:9 (compteur, logo, menus).
  Presque toute la 2D est dessinée pendant la passe des objets superposés (`fn_vDisplayFix` : objets superposés 3D,
  jauges, bitmaps, menu en jeu, bandes de cinéma, fondus) : relevé 165 000 dessins 2D dans cette passe contre 159
  ailleurs au menu, 52 000 contre 1 500 en jeu. Une première correction par chemin 2D (sprites en pourcentage, en
  pixels, rectangles) déréglait les menus, faits de 2D et d'objets 3D superposés posés dans le même espace étiré :
  écartée.
- **Correction** : pendant cette passe (`R3_FIX2D_BEGIN/END` autour de `fn_vDisplayFix`, src/main/main.c, vides hors
  du natif ; assembleur PowerPC inchangé), la traduction Direct3D (`R3_vFix2DBegin`, `r3d_fXScaleOfDraw`,
  port/glue/d3d8.c) pose `R3REN_State.fScreenXScale` = (4/3) / (largeur / hauteur), appliqué en fin de nuanceur de
  sommets (`gl_Position.x *= target.z`, r3_fixed.vert) : 2D et objets superposés gardent ensemble leur composition
  4:3, centrée ; un aplat sans texture de toute la largeur (fondu, bandes de cinéma) reste pleine largeur. Les menus
  passent en 4:3 au centre avec des bandes noires ; le décor 3D de l'écran-titre et le jeu restent pleine largeur.
  Réglage `Stretch2D` (Rayman3Port.ini, 0 par défaut) : 1 rend l'étirement d'origine.

## Données PC (2026-12-12)

Le jeu natif se lance sur une installation PC : `R3_DATA_DIR` = son dossier (celui qui contient `Gamedatabin` et
`videos`). Rien à recopier ni à convertir, aucun fichier du Mac nécessaire.

- **Archives de textures** : le jeu Mac ouvre `tex16.cnt` ou `tex32.cnt` ; le PC en a deux par profondeur, une par
  CD (`tex*_1.cnt`, 984 fichiers ; `tex*_2.cnt`, 1 045), qui se recouvrent (630 fichiers en double, identiques ;
  1 399 au total, tous présents sur Mac). Quand `X.cnt` manque pour une lecture et que `X_1.cnt` et `X_2.cnt` sont
  là, `R3_fopen` (`port/win32_files.c`) rend un fichier virtuel (`port/r3_cnt.c`) : une table fusionnée construite en
  mémoire (chemins réunis sans tenir compte de la casse et renumérotés, l'ordre des chemins différant entre les deux
  archives ; fichiers de la première, puis ceux de la seconde qui n'y sont pas ; positions décalées), suivie des deux
  archives lues en place. La couche système fournit ces fichiers faits de morceaux (`R3SYS_FileOpenParts`,
  `port/sys/r3_sys.h`). Message : « [données PC] … : 984 + 1045 fichiers fusionnés en 1399 (21 chemins) ».
- **Carte d'éclairage** (`lightmap\lm.gf`) : elle est dans ces archives (chemin `lightmap`) ; « introuvable » venait
  de l'archive manquante.
- **Couleurs** : les GF des archives PC se lisent comme ceux du Mac (mots du PowerPC dans l'émulation Direct3D) ;
  l'écran-titre a les mêmes couleurs sur les deux données. `R3_TEX_NATIVE_WORDS` n'est pas nécessaire.
- **Films** : le code Mac (`VIDSPE_fn_vPlayVideoNow`) cherche `Videos/<nom>_<langue>.smil`, `.mov`, `.mp4` et saute
  le film s'il n'en trouve aucun. Pour un film Mac absent, `R3_CFile_FileExists` (`port/cpp_files.c`) répond « présent »
  si un `.bik` de même nom existe (`R3MOV_bPcStandIn`, `port/video/common/r3_movie.c` : dossier `PCVideosDir`, à côté
  du film, ou `videos` de l'installation PC) ; le lecteur joue alors ce `.bik`, piste de la langue tirée du nom du
  `.smil` (`menu30_1.smil` → `menu30.bik`, piste 1 sur 5). Feral et Zonic n'existent que sur Mac : sautés.
- **`drivers\themeprog.hxc`** absent : sans effet, le gestionnaire de thème du dorsal SDL3 est en C et lit les
  programmes des banques de niveau (musique vérifiée dans le menu et Intro_15). **`Mac Strings`** est vide sur Mac
  aussi.
- Vérifié : écran-titre, Intro_15, Wood_10, Knaar_70, Sea_10, Swamp_60 (40 s chacun, captures correctes, aucun
  message nouveau), 16 bits (`tex16` fusionné), films Ubi et menu30 ; données Mac inchangées (films Mac et `.bik` de
  `R3_VIDEO_PC_DIR` comme avant).

## Vidéos (2026-12-11)

**Ce que demande le jeu** : `VIDSPE_fn_vPlayVideoNow` (src/vid/vid_play_v14.c, code Mac) cherche pour « Videos/<nom> »
un `<nom>_<langue + 1>.smil`, puis `<nom>.mov`, puis `<nom>.mp4`, et appelle `CQuickTimeUtilities::PlayMovie`, qui
rend la main à la fin du film ou sur un appui (souris, clavier). Au démarrage : Ubi.bik (→ UBI.mp4), feral.mov,
zonic.mov ; en fin de niveau, le film retenu par `VID_fn_vNextVideoToPlay`.

**Données** :
| Source | Films | Image | Son |
|---|---|---|---|
| Mac `.mov`/`.mp4` | intro, trailer, ubi, petits films (balloon, bulb…) | MPEG-4 part 2 320×240 (zonic : Sorenson 1), feral.mov 1024×576 | AAC ou PCM dans le fichier |
| Mac `.smil` | menu10/20/30, fact22, kna60, outro, swamp51 | `data/<nom>.mov` sans son | `data/<nom>_<langue + 1>.mp3` |
| PC `.bik` | les 20 films (feral et zonic n'existent que sur Mac) | Bink 320×400 : image 4:3 de 320×300 au centre, meilleure que le Mac | Bink audio, **une piste par langue** |

Piste k d'un .bik = langue k + 1 des .smil Mac (vérifié par corrélation des enveloppes sur kna60 : 0,997 sur la
diagonale, ≤ 0,86 ailleurs). Dans la copie Mac de r3env, les mp3 de menu10, menu20 et menu30 (toutes langues) ont
leurs 256 premiers Ko illisibles (pas d'en-tête : le décodeur resynchronise plus loin, le son serait décalé) ; les
autres mp3 et les .bik sont sains ; intro.mov a un macrobloc abîmé (sans conséquence visible). À vérifier sur le
disque d'origine.

**Portage** (couches abstraites, une implémentation par plate-forme) :
- `port/video/r3_video.h` : décodeur (`R3VID_Open` image + son séparé facultatif + piste, `R3VID_NextFrame` en
  B8G8R8A8 daté, `R3VID_ReadAudio` en 16 bits entrelacés) et lecteur (`R3MOV_Play`) ;
- dorsals : `port/video/ffmpeg/` (libavformat, libavcodec, libswscale, libswresample) et `port/video/null/` (films
  sautés) ; `tools/native/build.sh` prend ffmpeg si ses en-têtes sont là (`R3_VIDEO`, `R3_FFMPEG_PREFIX`) ;
- `port/video/common/r3_movie.c` : lecteur commun. Lit le .smil, préfère un .bik de même nom (casse ignorée) trouvé
  dans le dossier des vidéos PC (`PCVideosDir` de `[Rayman3]` dans Rayman3Port.ini, ou `R3_VIDEO_PC_DIR`) ou à côté
  du film ; `VideoSource=mac` (ou `R3_VIDEO_SOURCE=mac`) garde les films Mac. Affiche au centre, à la forme du film
  (4:3 pour les 320×400 PC, 16:9 pour feral), bandes noires ; horloge = son joué (images en retard sautées), sinon
  horloge du système ; interruption par `p_fnStop` seulement après que toutes les touches ont été relâchées ; tous les films
  s'interrompent, comme dans l'original : le booléen de `PlayMovie` (faux pour Ubi et feral, vrai pour zonic) n'a
  pas de rôle connu (ZonicLib, hors de l'exécutable) et n'est pas lu ;
- son : flux PCM ajoutés à la couche de son (`R3SND_StreamOpen/Push/Queued/SetVolume/Pause/Close` ; SDL3 : un
  `SDL_AudioStream` par film, lié à un périphérique logique propre aux vidéos, ouvert au premier flux même avant
  `R3SND_Init` (films du démarrage) et fermé avec le dernier : celui du mixage du jeu, ouvert par
  `SDL_OpenAudioDeviceStream`, refuse tout autre flux ; null : aucun, horloge du système) ;
- affichage : `R3D_vBeginExternalDisplay`/`R3D_vEndExternalDisplay` (port/glue/d3d8.c) donnent le tampon arrière
  entier puis remettent la cible et la fenêtre de dessin du jeu ;
- émulation `CFile` corrigée : un chemin déjà traduit pour l'hôte n'est plus retraduit ; `SpecifyAsParent` garde le
  séparateur final (le jeu y colle le nom du .smil, comme un chemin HFS de dossier).

Mise au point : `R3_TRACE_VIDEO=1` (fichiers, format, fin), `R3_NO_VIDEO=1` (films sautés),
`R3_VIDEO_OVERRIDE=<chemin>` (joue ce film à la place du premier demandé), `R3_VIDEO_CAPTURE=<dossier>` (une image
toutes les 125 images du film), `R3_VIDEO_NOW=VideoN` (+ `R3_VIDEO_NOW_TRAME`, 600 par défaut ; noms de la
liste du jeu, Video1 à Video22, affichés si le nom est inconnu) : en partie, retient le film comme la procédure
d'IA « VideoNextAfterLevel » et recharge le niveau, le film passe à sa sortie.

**Films en jeu** : `VID_fn_vPlayVideoNow` (procédure d'IA « VideoPlayNow ») est vide dans cette version ; un film
ne passe qu'à la sortie d'un niveau (`VID_fn_vPlayVideoIfAskedAfterLevel`, fn_vDesInitLevelLoop). Vérifié le
2026-12-11 dans Wood_10, son du jeu en marche (`R3_VIDEO_NOW=Video5`, menu30.bik) : le jeu met lui-même son thème
en pause puis l'arrête avant le film, le son du film s'ouvre à côté du mixage du jeu (périphérique logique propre),
le film s'interrompt au clavier (597 images en 24,4 s), le niveau se recharge et son thème repart.

Vérifié hors écran : les trois films du démarrage (Mac et PC), intro.bik, menu10 en SMIL (langue 2), reprise du
menu ensuite. Volume des films : réglage « bruitages » du jeu (`VIDSPE_g_stPlayer.ulSoundVolume`, rangé ×206 par
`VIDSPE_fn_vSetVideoSoundVolume`, non transmis par `PlayMovie`), lu par `R3GLUE_xVideoVolumeDb` (port/glue/snd.c)
et converti par la table du son du jeu (`SND_g_a_xIntToDecibel` : 90/127 par défaut = -3 dB, déjà réglé avant les
films du démarrage). Fenêtre en arrière-plan : film en pause, son compris (flux délié), horloges décalées de la
durée de la pause ; le clic qui rend le focus ne passe pas le film. Licence : FFmpeg de Homebrew est construit en GPL ; pour une
distribution, construire FFmpeg en LGPL avec les seuls décodeurs utiles (mpeg4, svq1, aac, mp3, pcm, bink, binkaudio).

## Fluidité sur Vita, première passe (2026-12-13)

Profil de la console (`R3_PROF`, 8 321 images de jeu) : 20,4 ms par image en médiane (≈ 49 images/s), 63 % des images
au-delà de 17,5 ms. Processeur : affichage 15,2 ms (dont dessins 7,7 ms : `r3d_vSendState` + `R3REN_Submit`, ≈ 20 µs
par dessin pour ~400 dessins ; le reste, ≈ 8 ms, est le code d'affichage du jeu), moteur 3,3 ms. Corrections du
dorsal GXM :
- **cache des tampons du jeu** : 93 % des octets de sommets d'une image viennent d'un tampon de version déjà vue
  (mesure au Mac, Wood_10) ; chaque tampon (identité et version de `R3REN_Draw`) garde une copie dans la mémoire du
  GPU, élargie, refaite à chaque nouvelle version, rendue au besoin (les moins récemment servies). Vita3K, Wood_10 :
  163 Ko recopiés par image au lieu de ≈ 2,2 Mo (2 016 Ko lus dans le cache), 4 Mo de mémoire vidéo de plus ;
- **clés des programmes** : hachage par mots de 32 bits (au lieu de FNV 64 bits octet par octet) et dernière clé de
  chaque table retenue ;
- **matrices dérivées** (monde × vue, × projection, normales) recalculées seulement quand monde, vue ou projection
  changent.
La ligne de `R3_RENDER_STATS` donne les octets recopiés et lus dans le cache par image.

**Banc d'essai (2026-12-13).** Deux parties libres ne se comparent pas à quelques pourcents près (test3 → test4 :
médiane 17,7 → 18,0 ms sans changement notable ; la lecture unique des `getenv` des outils de mise au point, gênante
au Mac, n'a rien changé sur la Vita, dont l'environnement est petit). `R3_BENCH=N` : le jeu quitte après N images, et
sans `R3_PROF` le profileur écrit `bench_<variante>.csv(.txt)` dans le dossier de l'utilisateur. Avec `R3_LEVEL` et
`R3_NO_VIDEO`, le même passage est rejoué à l'identique. `build_vita.sh` produit des variantes installables côte à
côte (mêmes données) : `R3_TITLE` (identifiant), `R3_TAG` (nom de la variante), `R3_OPT`, `R3_ARCH_EXTRA`.

**Variantes de compilation (banc Wood_10, console, 2 076 images, médiane par image)** : `-O2` Thumb 23,81 ms, `-O3`
Thumb 23,45 ms, `-O2` ARM (`-marm`) 24,63 ms. `-O3` devient le défaut de `build_vita.sh`. Sur ce banc, environ 210
dessins par image coûtent 7,4 ms, soit environ 35 µs par dessin (Vita3K : environ 5 µs). `R3_GXM_TIMING=1`
chronomètre les étapes de `R3REN_Submit` (un dessin sur quatre, avec `R3_RENDER_STATS`).

**Étapes d'un dessin sur la console** (`R3_GXM_TIMING`, banc Wood_10, environ 270 dessins par image, µs par dessin) :
programmes 4,7, sommets 4,9, index 0,8, état 1,4, uniformes de sommets 3,6, de points 1,3, textures 1,8,
`sceGxmDraw` 3,7 (environ 22 µs ; Vita3K environ 5). Corrections : écriture directe des uniformes à l'indice de
ressource du paramètre, vérifiée au premier usage contre `sceGxmSetUniformDataF` (sinon l'appel de la bibliothèque
reste) ; un étage de texture inchangé depuis le dessin précédent n'est pas relié (cache vidé à chaque scène) ; un
tampon dont la version change d'image en image n'entre plus dans le cache (copie de la seule partie dessinée) ;
étape « programmes » découpée en clés, nuanceurs et programmes.

## Fil de rendu (2026-12-13)

Au banc Wood_10, le temps d'un dessin est surtout dans libgxm (`sceGxmDraw` ≈ 3 µs, réservation des uniformes,
liaisons ; chaque relevé de `sceKernelGetProcessTimeLow` coûte lui-même ≈ 0,8 µs) : l'écriture directe des uniformes et
les liaisons évitées n'ont rien changé (23,2 ms par image contre 23,45). Le jeu n'occupe qu'un cœur sur trois :
`port/render/common/r3_render_mt.c` place un fil de rendu devant le dorsal (compilé sous les noms `R3RENB_…` par
`-include r3_render_backend.h`, sans retouche). Mode multifil (`R3_RENDER_MT=1`) : le jeu enregistre ses appels dans
un tampon de commandes, confié au fil de rendu à `R3REN_Present` (une image d'avance au plus) ; état, matrices,
disposition, rectangles, points des textures, sommets et index transitoires ou de tampons réécrits depuis moins de
2 images y sont copiés, les tampons stables sont lus sur place ; poignées de texture attribuées par la couche et
traduites à l'exécution. `R3REN_Finish` (nouveau, vide sans fil de rendu) attend l'exécution de tout ce qui est
enregistré : avant de libérer la mémoire d'un tampon de sommets (`port/glue/d3d8.c`), avant une relecture de l'image.
Mode direct par défaut pour l'instant. Banc à phases : `R3_BENCH_PHASES=direct,mt` (après `R3_BENCH_WARMUP` images,
600 par défaut), `R3_BENCH` images par phase, un bilan par phase (`bench_<variante>_<phase>.csv.txt`). Vita3K : les deux
modes tournent sans accès invalide.

**Fil de rendu sur la console** (banc Wood_10, phases direct puis mt) : 23,13 → 18,81 ms par image en médiane
(−19 %) ; dessins sur le fil du jeu 7,29 → 2,68 ms. (La zone « échange » du profileur chevauche la limite d'image :
ses valeurs ne disent rien, la durée d'image fait foi.) Désormais : fil de rendu actif par défaut sur la Vita
(`R3_RENDER_MT=0` pour les appels directs), jeu sur le cœur 0 et fil de rendu sur le cœur 1
(`R3SYS_ThreadSetCore`, `R3SYS_ThreadSetCurrentCore`, sans effet au Mac), état identique au dernier envoyé non
renvoyé par la couche D3D. Blocage trouvé sous Vita3K : à la fin d'un film, `R3VID_Close` libérait les images du
décodeur pendant que le fil de rendu exécutait encore des dessins qui les lisaient (le jeu restait figé au film
suivant) ; le lecteur appelle `R3REN_Finish` avant. Alerte au journal si le fil de rendu n'a pas fini une image en
2 s. Variante « fm » (`R3_GLI_EXTRA`) : code d'affichage du jeu (src/gli) en calcul flottant libre.

**Cœurs fixés : régression** (test9, même banc) : direct 23,1 → 32,0 ms par image (dessins 7,3 → 14,9 ms), multifil
18,8 → 21,4 ms (moteur 5,6 → 7,2 ms). Seuls changements depuis test8 : cœurs fixés et état identique non renvoyé (une
comparaison de ~150 octets par dessin, négligeable). Le fixage est donc retiré par défaut et devient réglable pendant
la partie : `R3_RENDER_PIN=1` (jeu sur le cœur 0, fil de rendu sur le 1, qui fixe lui-même son cœur au tampon suivant ;
`R3SYS_ThreadSetCurrentCore(-1)` : tous les cœurs, et le journal donne l'ancien masque), `R3_STATE_SKIP=0` (état
toujours renvoyé). Les phases du banc combinent ces réglages par « + » : `direct`/`mt`, `pin`/`nopin`,
`skip`/`noskip` (ex. `R3_BENCH_PHASES=direct+nopin,direct+pin,mt+nopin,mt+pin,mt+nopin+noskip`), un réglage absent
gardant sa valeur. Variante « fm » au même banc : −0,5 ms en direct comme en multifil (31,5 contre 32,0 ; 20,7
contre 21,4), pas retenue pour l'instant (gain faible, résultats flottants du jeu modifiés).

**Vraie cause (test10)** : le fixage n'y est pour rien (direct 30,5 ms fixé ou non, multifil 19,9 contre 20,1 ;
`noskip` sans effet). Le journal de `R3_RENDER_STATS` le montre : 1 940 Ko de sommets et index recopiés par image et
227 Ko lus dans le cache, contre 176 et 1 935 Ko au test8. Le fil de rendu, actif dès le chargement, passait au dorsal
les copies transitoires (sommets de tampons réécrits depuis moins de 2 images) avec l'identifiant du tampon
d'origine : le cache de tampons gxm gardait sous cet identifiant une plage d'adresses du tampon de commandes ; lu
ensuite sur place, le tampon tombait hors de cette plage, la copie élargie dépassait la taille permise et chaque
dessin repassait par un anneau, en direct comme sur le fil de rendu. Les copies partent désormais sans identifiant
(transitoires pour le dorsal). Vita3K, banc direct puis mt : 174 Ko copiés, 2 022 Ko du cache ; mémoire vidéo 26,9 →
20,7 Mo.

**Console après correction (test11)** : direct 22,6 ms, multifil 18,3 ms (1 628 images sur 1 800 sous 20 ms). Reste,
sur le fil du jeu en multifil : moteur 5,5 ms et parcours du monde 11,9 ms, dont 2,5 d'enregistrement des dessins et
0,9 de textures, soit ≈ 8,5 ms de code d'affichage du jeu. **Zones détaillées** pour le localiser (`R3_PROF_DETAIL=1`
ou phase `detail` du banc ; macros vides sur PowerPC, assembleur inchangé) : statique et dynamique (secteurs,
sct_v12.c), objets éclairés, lumières, éléments, triangles vers le pilote (clip), ombres (gli_v7.c). Le bilan donne
aussi le **temps propre** de chaque zone (hors zones ouvertes pendant elle). Mac, Wood_10 : dessins 0,98 ms propres
sur 1,76 de parcours, personnages (dynamique) 0,38 ms propres ; le reste est épars.

**Console, zones détaillées (test12, multifil)** : personnages (zone dynamique) 5,2 ms de temps propre sur 13,2 ms de
parcours ; éléments 1,6, clip 1,1, objets 0,9, monde statique 0,5, lumières 0,5. Les mesures coûtent ≈ 1 ms par
image (19,1 → 20,2 ms). Personnages découpés à leur tour (hie.c, sct.c) : personnage entier, ombre simple, fausses
instances, hiérarchie, travaux géométriques (déformations), modules. Sous Vita3K, les travaux géométriques dominent.
Fin du banc par `exit` : le fil audio de SDL mixait encore pendant le démontage du processus (arrêt sur accès aux
données dans `R3SD_lRead`, appelé par `r3s3_bFetch`, vidage du test12) ; le dorsal SDL3 ferme ses flux à la sortie
(`atexit`).

**test13** (fin du banc propre) : travaux géométriques des personnages 2,85 ms de temps propre, éléments 2,24,
dessins 1,84, hiérarchie 0,87, objets 0,86, personnages 0,69, modules 0,61. Travaux géométriques découpés
(anim_deform.c) : skinning (os placés et points déplacés), normales, morphing, recopie dans les tampons de sommets.
Vita3K : skinning 1,06 ms, sommets 0,45 ms, normales non appelées sur cette scène.

**test14** (mt 18,9 ms de médiane, mt+detail 20,9) : temps propres, éléments 2,35 ms, dessins 1,76, skinning 1,67,
objets 1,03, clip 1,02, hiérarchie 0,87, sommets 0,75, personnages 0,71. Cause commune : `R3_FMA` (`__builtin_fmaf`)
n'a pas d'instruction sur le Cortex-A9 (VFPv3, pas de FMA fusionné) et devenait un appel au `fmaf` de newlib
(1 978 sites : conversions en double, produit et somme en double, retour en float), avec les sauvegardes de
registres flottants qu'impose l'appel. `src/platform/r3_base.h` fait le même calcul en ligne sur ARM 32 bits
(`R3_NATIVE`, sans `__ARM_FEATURE_FMA`) : résultats identiques à l'appel, assembleur PowerPC inchangé. De même
`sqrt` (compilé avec `-fno-builtin`) passe par `__builtin_sqrt` : `vsqrt.f64` en ligne, l'appel ne restant que pour
un argument négatif (errno).

**test15** (fmaf en ligne) : mt 17,7 ms de médiane (18,9 au test14), skinning 1,04 ms (1,67), éléments 1,89 (2,35).
Le moteur garde 3,2 ms de temps propre hors IA et mécanique : zones de détail ajoutées dans la boucle moteur (son,
hiérarchie dynamique, acteurs, lecteur d'animation, caméras, ordres de l'IA). Sous Vita3K elles couvrent tout le
moteur (temps propre restant 0,01 ms), le lecteur d'animation en tête.

**test16** : moteur entièrement couvert (temps propre 0,03 ms). Son 1,57 ms en moyenne (médiane 1,09, 95 % 3,8),
acteurs 0,61 ms de temps propre, lecteur d'animation 1,24, IA 1,28, mécanique 1,20. Le dorsal SDL3 mixe sous son
verrou (blocs de 512 images, lectures de fichiers comprises) et le fil du jeu le prend à chaque réglage de voix :
zones son_acteurs, son_dorsal et son_verrou (attente du verrou par le fil du jeu, mesurée après un essai sans
attente), et réglage du banc `blocN` (ou `R3_SOUND_MIXBLOCK`) : images mixées par prise du verrou.

**test17** : son 1,59 ms, dont dorsal 1,03 de temps propre et attente du verrou 0,55 ; `bloc128` n'y change rien
(1,66). Cause : `r3s3_vReleaseVoiceData` effaçait à chaque image la partie suivante (`stNext`, 8 Ko avec le tampon
du décodeur ADPCM) de chaque voix finie, jusqu'à 1 Mo par image. Effacée seulement si elle porte encore quelque
chose (ses autres champs ne sont lus que prête) : dorsal 0,142 → 0,017 ms sur le Mac.

**test18** : mt 16,4 ms de médiane (17,8 au test17), 1 114 images sur 1 200 sous 17,5 ms ; moteur 5,7 → 4,2 ms et
affichage 12,1 → 11,2 : l'effacement de 1 Mo par image chassait aussi du cache les données du reste de l'image. Son
0,37 ms (dorsal 0,14). Temps propres en tête : dessins 1,79, éléments 1,46, mécanique 1,11, IA 1,10, animation 1,07,
clip 1,03.

## Textures remplaçantes des packs (2026-12-14)

Un pack (`tools/pack`, `docs/packs.md`) est un dossier de données (`R3_DATA_DIR`) qui peut contenir
`remplacements/tex32/<dossier>/<nom>.gf`. À l'envoi d'une texture au pilote (`GLI_DRV_vDownLoadTextures…`,
`src/gli/gli_tex.c`, code sous `R3_NATIVE`), si l'image du pack existe, est plus grande et de même proportion, elle
remplace la texture Direct3D, avec ses réductions (aucune si l'original n'en a pas). Le moteur garde les tailles
d'origine dans ses structures : coordonnées de texture, sprites et lectures du processeur ne changent pas. Réglage
`TexturePack` (défaut 1, actif si le dossier existe), `R3_TEXPACK=0` pour couper, `R3_TEXPACK_TRACE=1` pour une ligne
par texture ; bilan `[pack] N textures replaced` dans le journal.

Piège : le jeu a deux lecteurs de GF qui rangent les composantes en sens inverse (depuis le grand fichier des
textures : premier plan dans le dernier octet du point ; depuis un fichier : dans le premier). L'image du pack est lue
par le second puis remise dans l'ordre du premier (sinon rouge et bleu échangés et alpha perdu).

Mesures (Mac, 1280 × 720) : wood_10 avec le pack remaster d'essai, 235 textures remplacées, 342 Mo d'images non
compressées ; intro_10 du pack HD petit-boutiste chargé et affiché. Vita : rien ne change sans dossier de
remplacements ; un pack Vita devra plafonner la taille et rester en DXT (mémoire).

## Passes d'effets et glow de la Xbox (2026-12-14)

`port/render/common/r3_fx.c` : passes écrites sur la couche de rendu seule, donc valables pour tous les dorsals.
Brique commune : `R3FX_vFilter4`, quad plein écran dont chaque point est la moyenne de 4 lectures bilinéaires décalées,
pondérée, posée ou ajoutée ; pipeline fixe (4 étages lisant la même texture avec 4 jeux de coordonnées, facteur de
texture 0,25, « multiplier puis ajouter », poids dans l'alpha des sommets et le mélange). Capacités facultatives :
`R3REN_Supports` (`R3REN_CAP_SHAREDEPTH` : cible qui partage la profondeur du tampon arrière ; Vulkan oui, GXM et
null non pour l'instant, la cible garde alors sa profondeur). Un dorsal qui ne sait pas faire une chose facultative
répond 0 ; le code commun interroge la capacité, jamais le dorsal.

Glow (`XboxGlow=1` avec `XboxDataDir`, docs/xbox_rendu.md §3) : chaque dessin sur le tampon arrière dont la texture
est dans la liste du `.spc` du niveau (nom retenu au chargement, `R3D_vTagTexture`) est redessiné dans un tampon de
la taille de l'image qui partage sa profondeur (additif, profondeur testée sans écriture, « plus proche » élargi à
l'égalité) ; avant la présentation, passes de la Xbox à l'échelle (640 × 480 → taille de l'image) : quart de
l'image, diagonale ±2,8 puis croix ±4, ajout de son propre flou ±1,4 × g (dans un second quart : pas de lecture et
d'écriture d'une même cible), puis croix ±2 × g ajoutée à l'image ; g scintille comme sur la Xbox (tirage uniforme
dans [a − b, a + b] moyenné avec la valeur précédente, figé en pause). Rien n'est créé ni dessiné sans source dans
l'image. Mise au point : `R3_XBOX_GLOW_TRACE=1` (niveau, liste, compteurs), `R3_XBOX_GLOW_FORCE=texte` (textures dont
le nom contient ce texte), `R3_FX_DEBUG=1|2` (affiche le tampon source ou le quart flouté). Effet discret par
construction (poids 0,1 à 0,3), visible sur les lums rouges et les flammes. Reste : comparer à une capture de la Xbox.

Reflets flous (`XboxMirrorBlur=1`, docs/xbox_rendu.md §5) : accroches dans `src/sct/sct_mirror.c` (sous `R3_NATIVE`)
autour du secteur vu dans un miroir ; la colle le fait dessiner dans une image à part (profondeur du tampon arrière
partagée, ou propre et effacée), effacée à la couleur du dernier effacement de l'image, puis recopiée sur l'image par
le filtre « Mirrors » (le point et trois points à 1,5 point à 120°, à l'échelle), avant l'effacement du z et la scène.
Constantes de correction de couleur de `Mirrors` non relevées : neutres. Essai : Intro_15,
`R3_TELEPORT=4100:228,66,0`, capture vers l'image 5000 (plateaux au-dessus de l'eau) ; `R3_XBOX_MIRROR_TRACE=1`
compte les reflets. Les miroirs du jeu sont rares au départ des niveaux (Intro_15 : l'eau des plateaux).
Au passage : le PC a des effets d'eau et de chaleur (`src/wat`, `src/hea`) que le Mac coupe faute de capacités
d'IndirectX (`R3_CAPS_PC=1` les rend). Ils visent les textures `watereffect` (ondes simulées dans des textures par la
carte) et `_heatfx` ; aucun niveau Mac ne les emploie (relevé des `.lvl` : seulement `…_waterfx` et `…_reflect1/2`,
les mêmes que sur Xbox). L'eau `waterfx` de la Xbox n'est pas propre à la Xbox : le moteur Mac la fait aussi
(`src/fx`, `C_WaterFx`, branchée par `GLI_DRV_bCreateVertexBuffersForElementsInObject` et dessinée par
`WaterFx_vProcessAndDisplayElement`), avec l'herbe (`grassfx`) et le feu (`firefx`) : rien à ajouter.

Gouttes sur l'objectif (`XboxLensDrops=1`, docs/xbox_rendu.md §4.2) : 60 gouttes en coordonnées d'écran, naissance,
vieillissement et renaissance comme la Xbox (0x44640, 0x446c0), le nombre de gouttes de pluie dessinées à l'image
(`GLI_v_StopDrawingRain`, accroche sous `R3_NATIVE`) réglant combien renaissent. Dessin : l'image est recopiée
(`R3REN_CopyBackbuffer`, capacité `R3REN_CAP_COPYBACKBUFFER` : Vulkan oui ; GXM, null et le fil de rendu sans copie
possible : rien), puis chaque goutte (16 × 24 points à l'échelle 640 × 480) est une grille de 16 × 24 cases (un
sommet par texel) dont les sommets lisent la copie décalée par le relief de la Xbox (table 16 × 16 en entiers signés
comme sa texture V8U8 : 127 cos(πx/16), 127 cos(πy/16) dans un cercle de rayon 8, lue en bilinéaire comme le
matériel, ± 8 points ; avec 8 × 12 cases et un bord calculé net, le contour des gouttes était en escalier), mélangée à ½ × l'opacité : le `texbem` de la Xbox émulé au sommet, sans nuanceur. Une
seule soumission pour toutes les gouttes. Essai : Swamp_60 (pluie de 100 gouttes par image, ~55 gouttes à l'écran).
Écart connu : les gouttes sont dessinées sur l'image finie, interface comprise (sur Xbox, avant l'interface ?).
`R3_XBOX_DROPS_TRACE=1` compte la pluie et les gouttes.

Effets d'écran des scripts de la Xbox (`XboxScreenFx=1`, docs/xbox_rendu.md §4.3) : accroche dans
`AGO_vAddParticleContd` (sous `R3_NATIVE`) sur les types que le Mac ignore ; pour l'instant le type 5013 (contours
`Edge2`, à la libération des cages). Rendu : copie de l'image, puis passe plein écran dont l'étage 0 porte une
opération réservée au portage (`R3REN_TOP_XBOX_EDGE2`, et `GREY`, `BW`, `NEGATIVE` déjà écrites), capacité
`R3REN_CAP_XBOXFILTERS` (Vulkan : branche de `r3_fixed.frag` ; GXM, null : non). Filtre éteint au changement de
niveau. `R3_XBOX_SCREENFX_TRACE=1` journalise les effets lancés, `R3_XBOX_SCREENFX_FORCE=200…203` impose un filtre.
Sur PC et Mac, la libération des cages ajoute à la place un calque bleu additif plein écran en 2D (`sfx\freeze_back.tga`), absent du `fix.lvl` de la Xbox : avec `XboxScreenFx=1` il n'est pas dessiné (sinon, comportement d'origine). `R3_XBOX_SCREENFX_TRACE=1` liste aussi la 2D de la 30e image d'un filtre ([2d]).
Les effets d'écran (filtre, gouttes, glow) passent maintenant avant la 2D (`R3_vFix2DBegin`) : l'interface n'est
plus touchée, comme sur Xbox. Gouttes sur l'objectif : fonction coupée de la Xbox (§4.2), option hors fidélité.
Construction Vita : `vita-elf-create` échouait (« segment 1 overlaps ») quand la fin du code tombait à moins de ses
tables (~2,8 Ko) de la page des données ; `build_vita.sh` relie alors avec un bourrage en `.rodata`.

2D recadrée sur écran large (`Stretch2D=0`) : le dorsal Vulkan découpe les dessins recadrés (`fScreenXScale` < 1) à
la bande 4:3 centrale, comme le bord de l'écran d'origine (texte défilant du menu de pause qui débordait) ; un fond
2D opaque de toute la largeur (menus) fait passer les bandes latérales en noir (au lieu de la couleur d'effacement).
GXM : la découpe se fait dans le nuanceur des points (clé `bClipX`, uniforme `uClip`, rejet hors de la bande), la
découpe matérielle de libgxm n'allant que par carrés de 32 points.

Effets Xbox sur Vita (2026-12-16) : le dorsal GXM répond maintenant aux trois capacités. `R3REN_CAP_SHAREDEPTH` :
une cible à la taille de l'image prend la surface de profondeur du tampon arrière (chargée et rangée à chaque
scène), donc les sources du glow sont cachées par le décor, sans mémoire en plus. `R3REN_CAP_COPYBACKBUFFER` : une
scène à part dessine l'image affichée (lue comme texture A8B8G8R8, au point) dans la texture ; un transfert de libgxm
(`sceGxmTransferCopy`) donnait une image noire sous Vita3K, qui ne range pas le rendu du GPU dans la mémoire lue
par un transfert (les captures `R3_RENDER_CAPTURE` y sont vides pour la même raison). `R3REN_CAP_XBOXFILTERS` : les
opérations 200 à 203 de l'étage 0 donnent un nuanceur de points à part (même calcul que `r3_fixed.frag`). Le calque
bleu des cages n'est retiré que si le dorsal sait filtrer (copie et filtres), sinon l'effet d'origine reste.
Vita3K, Swamp_60, tous les effets : environ 56 images/s ; filtre des cages vérifié à l'écran.
Sources du glow regroupées (couche D3D, `r3d_vGlowRecord` / `r3d_vGlowFlush`) : chaque source est enregistrée
(état, matrices, fenêtre, matériau, lumières, sommets et index recopiés) puis toutes sont dessinées ensemble avant la
composition, au lieu d'un aller-retour de cible par source ; la profondeur testée est celle de toute la 3D. Wood_10
sous Vita3K : 32 → 5 scènes GXM par image, 60 images/s ; Mac : tampon du glow identique au point près.

Textures à dégradé de transparence en 16 bits (`TexturesAlpha32`, `R3_TEX_ALPHA32` ; défaut 1 sur Vita, 0 ailleurs) :
`tex16.cnt` range les textures transparentes en A4R4G4B4 (16 niveaux d'alpha). Les sprites de brume
(`sfx\brum_spritegen`, tournés vers la caméra par le moteur d'origine, `GLI_vStartDrawWorldSpriteList`) y perdent leur
lisière douce (alpha 1 à 15 sur 255 en 32 bits) : leurs bords se voient et balaient l'écran quand la caméra tourne. À
l'envoi au pilote (`GLI_fn_vAlpha32`, src/gli/gli_tex.c, sous `R3_NATIVE`), une texture A4R4G4B4 dont l'image de
`tex32.cnt` a au moins 10 % de points semi-transparents est prise dans `tex32.cnt` (même taille, mêmes réductions).
Relevé : 843 textures 4444 dans `tex16.cnt`, 370 à dégradé. Swamp_60 : 62 textures (brume, fumées, ombres, police,
fonds de menus), 7,8 Mo d'images ; Vita3K : mémoire vidéo 22 → 28,5 Mo sur 64, cadence inchangée.

## Windows x64 : construction croisée, premiers essais (2026-12-23)

`./build.sh windows` compile le jeu depuis macOS avec mingw-w64 (GCC 16) : dorsal système `port/sys/win32/`, hôte et son
SDL3, rendu Vulkan, films sautés (`R3_VIDEO=null`). `tools/native/windows_deps.sh` prépare les bibliothèques.

- **Dispositions** : les structures de `src/` ont sous Windows x64 celles des tables x86_64 du chargeur (comparaison des
  dispositions de clang) ; ces tables, identiques à celles d'arm64 hors en-tête, resservent telles quelles.
- **Noms de Win32** : `src/` et `port/` définissent eux-mêmes des fonctions nommées comme celles du système (92 :
  `Sleep`, `CreateWindowExA`, `rand`…). La construction les renomme `r3w_*` dans tous les objets sauf le dorsal système.
- **`long` de 32 bits** (LLP64) : comparaisons de pointeurs passées par `unsigned long` dans `gli_dx8.c`, `gld.c` et
  `isi.c`, remplacées par `R3_size_t` ; objets arm64 identiques à l'octet.
- **Pas bloqués, chutes sans fin** (vu en jouant) : `PLA_fn_bTestIfEndOfAnim` renvoie un `ubiU8`, mais `ai_fn1.h` la
  déclarait `ubiU32`. ARM et PowerPC étendent l'octet à tout le registre ; x86-64 laisse les bits hauts quelconques, et la
  condition 118 de l'IA (fin d'animation) répondait au hasard. Même défaut pour 54 autres fonctions : déclarations
  alignées sur les définitions. `tools/native/check_signatures.py` les recherche (0 écart).
- Au passage : `fn_s32ObjectTypeAnimationVX/VY/VZ` tronquaient l'objet sonore, un pointeur, à 32 bits (toutes cibles 64 bits).

Vérifié sous Wine (CrossOver, Apple M3) : couche système (`tools/native/systest.c`, 77 vérifications) ; Wood_10 avec les
données PC, 50 à 60 images/s sans affichage. Avec une horloge à pas fixe (copie de travail), marche, sauts, double saut,
tir et roulade dans Wood_10 donnent sur macOS et Windows des traces de Rayman et de la caméra identiques (13 433 lignes).

Non vérifié : un vrai PC sous Windows, le son et la manette, les films, les autres niveaux joués.

## Mac Intel : construction x86_64 (2026-12-23)

`./build.sh macos-intel` construit `build/macos-intel/r3` depuis un Mac Apple Silicon ou Intel, sans changement dans
`src/` ni `port/` : `tools/native/build.sh` avec `R3_ARCH=x86_64`, les tables x86_64 du chargeur (les mêmes que pour Windows)
et les bibliothèques de `tools/native/macos_intel_deps.sh`. MoltenVK est lié directement à la place du chargeur Vulkan ;
SDL3 et MoltenVK sont cherchés à côté du jeu (`@executable_path`), rien ne dépend de Homebrew. Films sautés par défaut.
MoltenVK 1.4.2 demande macOS 12. L'exécutable n'emploie pas les instructions FMA (`fmaf` de la bibliothèque du système,
même arrondi) : tous les processeurs Intel conviennent.

Vérifié sous Rosetta (Apple M3), sans affichage ni son, données PC : avec une horloge à pas fixe (copie de travail) et la
même suite de touches, les traces de Rayman et de la caméra sont identiques à celles de la version arm64 dans Wood_10
(13 433 lignes) et Intro_15 (13 262 lignes).

Non vérifié : un vrai Mac Intel (pilote graphique, vitesse), le son, la manette, les films, les autres niveaux.

## Langue des messages (2026-12-23)

- **Pour le joueur, en français et en anglais** : `--help`, commentaires de `Rayman3Port.ini`, options mal formées, fichier de
  données manquant, `tools/pack/r3pack.py`. Les deux textes sont côte à côte dans le code : `R3_TR("français", "English")`
  (`port/r3_lang.h`), `tr()` en Python (`tools/pack/langue.py`). Français si la langue du système est le français, anglais sinon
  (`R3HOST_SystemLanguage` : SDL, ou `sceAppUtil` sur Vita) ; `R3_LANG=fr` ou `R3_LANG=en` impose le choix.
- **Journaux et traces, en anglais seulement** : un même problème donne le même texte partout. Les sections plus anciennes de ce
  document citent parfois l'ancien texte français. Étiquettes changées : `[chargeur]` → `[loader]`, `[son]` → `[sound]`, `[vidéo]` →
  `[video]`, `[réglages]` → `[settings]`, `[saccade]` → `[spike]`, `[commandes]` → `[controls]`, `[fin]` → `[exit]`.
- **Inchangés** : les messages du jeu d'origine, les noms de zones du profileur (`echange`, `sommeil_jeu`…) et les colonnes de
  son CSV, qui servent d'identifiants dans la documentation.
- Un `Rayman3Port.ini` existant garde la langue dans laquelle il a été créé.
