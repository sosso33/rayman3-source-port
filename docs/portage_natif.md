# Portage natif 64 bits : ce que le code devra adapter

Inventaire du 2026-12-08 sur src/ (95 000 lignes), par compilation clang pour x86_64, aarch64, i386 et armv7 avec les
avertissements de conversion pointeur ↔ entier. Les données de jeu sont traduites au chargement
(voir `donnees_jeu.md`) ; ce document couvre ce qui reste à adapter dans le code.

**Aujourd'hui, src/ ne compile pas en 64 bits** : 34 `_Static_assert(sizeof)` échouent.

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
- `port/host/r3_host.h` : interface de l'hôte (fenêtre, événements, clavier en codes DIK, souris, manettes,
  vibration). Dorsal `port/host/sdl3/`, choisi par `R3_HOST` dans `tools/native/build.sh`. Rien d'autre que le
  dorsal n'appelle SDL.
- `port/win32_window.c` : messages, `GetAsyncKeyState`/`GetKeyState`, `MapVirtualKeyExA`/`ToAsciiEx` (tables
  DIK ↔ touches virtuelles, caractère selon la disposition de l'hôte), curseur, titre, rectangles. Le GDI (image de
  restauration à la reprise du focus) est sans effet.
- `port/dinput8.c` : DirectInput 8 aux places des tables de méthodes du jeu (`src/ino/ino.h`).
  - Appareils : un clavier, une souris, et une manette par manette de l'hôte, avec plage et zone morte des axes.
  - Force constante rendue par la vibration de l'hôte.
  - GUID et formats `c_dfDI*` servis comme imports `R3_IMP_…`.
- `port/glue/r3_glue.c`, colle côté jeu, compilée avec les en-têtes de `src/` : `main`, qui fait ce que faisait
  CMacGame. Il crée la fenêtre et le sémaphore de dessin, remplit `EngMain_g_stMainInfo`, puis appelle les trois
  points d'entrée du jeu. Le focus et la fermeture sont reportés à chaque `PeekMessageA`. L'ordre exact de CMacGame
  (C++, non décompilé) reste à vérifier.

**Rendu** (`port/render/r3_render.h`) :
- couche de rendu : une interface étroite (image, effacement, dessin complet, statistiques) et un dorsal par API.
  `null` aujourd'hui, qui ne dessine rien et compte les appels (`R3_RENDER_STATS=1`). Vulkan viendra derrière la
  même interface.
- `port/glue/d3d8.c`, côté jeu : émulation de Direct3D 8 avec les tables de méthodes de `src/gli/gli_dx8.h`.
  - Ressources en mémoire (textures et niveaux, surfaces, tampons de sommets et d'index).
  - États du périphérique gardés : rendu, étages de texture, transformations, matériau, lumières, flux.
  - Dessins transmis à la couche de rendu.
  - Capacités d'une carte avec transformation et éclairage matériels.
  - `Direct3DCreate8`, D3DX (création de texture, chargement de surface avec conversion de format et mise à
    l'échelle) et les restes OpenGL du portage Mac (`gluScaleImage`).

**Son** (`port/sound/r3_sound.h`, décision : usnd n'est pas décompilé, interface seule) :
- `port/glue/snd.c`, côté jeu : les 53 fonctions de la couche usnd que le jeu appelle (types d'acteurs, acteurs,
  canaux, poignées, sémaphores, lignes de volume, jingles, thème, micros), objets bien formés là où `src/snd/snd.c`
  les parcourt ;
- couche de son abstraite (banques, événements, bus en dB, voix, 3D, auditeurs, marqueurs) ; dorsal choisi par
  `R3_SOUND` : `null` aujourd'hui (silence ; une voix est « en cours » jusqu'à l'image suivante) ;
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
