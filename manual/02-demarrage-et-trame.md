# 2. Démarrage et boucle de trame

*[English version](en/02-demarrage-et-trame.md)*

← [Sommaire](README.md) · précédent : [L'original](01-l-original.md) · suivant : [Les données](03-les-donnees.md)

---

## En bref

Sur Mac, le jeu ne démarre pas par son propre code. Une classe C++ du portage Mac prépare l'application, puis appelle
le point d'entrée Windows du moteur, comme si le jeu tournait sous Windows. Le portage natif fait de même : une petite
« colle » prépare la fenêtre, puis appelle ce même point d'entrée, tel que la décompilation l'a reconstitué.

Le moteur vit ensuite dans une boucle simple. Il choisit une **initialisation** selon son mode (première ouverture,
début de partie, changement de niveau, reprise après la mort de Rayman), puis enchaîne des **trames** jusqu'à la fin
de l'étape, puis **désinitialise**, et recommence jusqu'à ce que le joueur quitte.

Une trame fait, dans l'ordre : avancer le monde (personnage principal, hiérarchie des objets, caméras, textures
animées), exécuter les ordres en attente de l'intelligence artificielle, échanger les images à l'écran, avancer
l'horloge, dessiner la vue de chaque joueur puis les objets superposés, lire les entrées. Elle attend enfin, si
besoin, le reste de sa durée minimale.

Le rythme n'est pas fixé par la puissance de la machine. Dans l'original, deux limiteurs le tiennent : un plafond
d'images par seconde, et surtout une synchronisation « adaptative » qui, au moindre ralentissement, se cale pendant
plus d'une seconde sur un peu plus de la moitié de la fréquence de l'écran. Le portage a gardé le plafond et ajouté
le sien ; la synchronisation adaptative, qui faisait chuter la cadence sans nécessité, n'est plus qu'une option,
désactivée par défaut.

## En détail

### De `main` à `WinMain`

Le portage Mac appelait `WinMain` depuis sa classe C++ `CMacGame`. Dans le portage natif, c'est `main`, dans
`port/glue/r3_glue.c`, qui en tient le rôle : il fait ce que faisait `CMacGame` avant d'appeler `WinMain`
(`docs/portage_natif.md`, « Couche du portage », Fenêtre et entrées). L'en-tête de ce fichier donne l'ordre suivi :

1. fenêtre de l'hôte, sémaphore de dessin, champs de `EngMain_g_stMainInfo` ;
2. `fn_v_EngMain_GlobalInitBeforeCreateFrame` : modules, dossier courant, moteur ;
3. `fn_b_WinMain_CreateEngineView` : périphérique d'affichage et fenêtre de rendu ;
4. `fn_v_EngMain_MainLoop`, jusqu'à la sortie.

Le même en-tête note un « À FAIRE » : comparer cet ordre avec `CMacGame::Run`, non décompilé.

Avant ce démarrage, le portage lit ses propres options (`docs/portage_natif.md`, « Couche du portage ») : `--help`
résume dossiers et réglages puis sort ; `--set Clé=Valeur` remplace un réglage de `Rayman3Port.ini` pour ce
lancement seulement. Ce fichier est créé au premier lancement avec toutes ses clés commentées, et le portage n'y
touche plus ensuite. Sur PS Vita, le même code démarre au-dessus d'un autre hôte
(`port/host/vita/r3_host_vita.c`) : écran de 960 × 544, textures en 16 bits, commandes présentées comme une manette
(chapitre 10).

`WinMain` (0x17bce0, `src/main/main_v16.c`, vague 16) fait, selon son commentaire :

* les textes de la fenêtre selon la langue, **fixée à « English »** dans cette version : les autres branches sont
  mortes ;
* le sémaphore de dessin ;
* l'instance unique, par `hPrevInstance` ou par un mutex nommé « Rayman3 » déjà existant (rend −1) ;
* l'option « -cc », qui fait quitter (rend 0) ;
* les initialisations, la fenêtre, la boucle principale et les libérations ;
* l'économiseur d'écran coupé et le curseur caché pendant le jeu.

`fn_v_EngMain_MainInit` (0x17a8c0) est vide dans cette version (même fichier).
`fn_v_EngMain_GlobalInitBeforeCreateFrame` (0x17a990, `src/main/main.c`) prend les identifiants d'erreur des modules
Erm et Mmg, fixe le dossier courant à celui de l'application (chemin jusqu'au dernier « : », séparateur des chemins
Mac), initialise le moteur, et calcule la durée minimale d'une trame à partir de `GAM_g_ulFrameRateLimit`.

Le passage de l'exécutable natif par ce démarrage a révélé plusieurs écarts propres au natif, corrigés depuis
(`git log`, commits `9d21260`, `cfeb76b`, `32056f2`) :

* `EngMain_tdstMainInfo.szCommandLine` fait 256 octets, et non 1 : le `strcpy` de `WinMain` débordait (signalé par
  AddressSanitizer) ;
* l'allocation d'une fenêtre de rendu par GLD était écrite à sa taille 32 bits (116 octets), alors que les attributs
  font 128 octets en natif : corruption du tas au démarrage ;
* à la fermeture, le jeu remet le sémaphore de dessin à NULL puis le relâche : `ReleaseSemaphore(NULL)` rend
  « échec », comme Windows, au lieu de planter (`docs/portage_natif.md`, « Premières parties jouées »).

### La boucle principale

`fn_v_EngMain_MainLoop` (0x17a6a0, `src/main/main.c`) :

```
tant que ni la sortie ni la fin du jeu ne sont demandées :
    fn_vChooseTheGoodInit()                  une initialisation selon le mode du moteur
    répéter :
        si la sortie est demandée : mode « quitter », fin de l'étape
        sinon : fin de l'étape ? (fn_bEndOfOneStep)
        périphérique d'affichage et sémaphore de dessin relus
        messages de fenêtre traités, événements testés
        si le moteur n'est pas en pause : fn_vOneTrame()
    fn_vChooseTheGoodDesInit()               la désinitialisation correspondante
```

`fn_vChooseTheGoodInit` (0x15ed60, `src/gam/gam_level.c`) choisit selon `eEngineMode` : première initialisation
(`fn_vFirstInitEngine`), début de partie, changement de niveau, reprise après la mort. Le mode « recommencer » repasse
par la première initialisation. L'initialisation d'un niveau (0x1a2d30) charge le niveau, les textures, les objets,
les caméras, les entrées et la géométrie ; sa fin (0x1a2980) traite la sauvegarde demandée, les sons, les persos
« always », les familles et la hiérarchie (commentaires de `src/gam/gam_level.c`).

À chaque initialisation, deux pointeurs de fonction sont posés : la boucle du moteur (`GAM_g_p_fnEngineLoop`) reçoit
`fn_vEngine`, et la boucle d'affichage (`GAM_g_p_fnDisplayLoop`) reçoit `fn_vDisplayAll`, ou une fonction vide si le
moteur est en pause (`src/gam/gam_level.c`).

Un changement de niveau passe par `GAM_fn_vAskToChangeLevel` (0x1973c0, `src/gam/gam_engine_loop.c`). Une demande de
la forme « niveau$sous-carte[$position] » dans le niveau courant ne déplace que le personnage principal (et les
caméras) à la position de la sous-carte.

### Une trame

`fn_vOneTrame` (0x15e950, `src/main/main.c`) :

```mermaid
flowchart TD
    A[début : heure relevée] --> B[GAM_g_p_fnEngineLoop = fn_vEngine]
    B --> C[AI_vBatchProccessOrder : ordres de l'IA]
    C --> D{joueur mort ?}
    D -- non --> E[fondu immédiat, échange des tampons avec synchro]
    D -- oui --> F
    E --> F[horloge du moteur, compteur d'ombres, effacement]
    F --> G[GAM_g_p_fnDisplayLoop pour chaque fenêtre de joueur]
    G --> H[fenêtre fixe : objets superposés, fn_vDisplayFix]
    H --> I[GAM_g_p_fnReadInputLoop : entrées]
    I --> J[attente du reste de la durée minimale]
    J --> K[trame lente d'un changement de niveau signalée au portage]
```

Quelques points de ce code méritent d'être notés :

* l'**ordre** : le monde avance, puis l'image précédente est présentée, puis la nouvelle est dessinée, puis les
  entrées sont lues. Les entrées lues à la fin d'une trame servent donc à la suivante ;
* les fenêtres de joueur peuvent être dessinées dans un ordre donné par une table (`GAM_g_a_ucViewportDisplayOrder`),
  sinon dans l'ordre des joueurs ; l'écran partagé existe dans le code (chapitre 12 : il fait partie des étapes de
  capture jamais jouées) ;
* une trame qui dépasse sa durée maximale **en jeu** (mode 9) est signalée au portage Mac (`R3_IdxSetMode`, mode
  « trame lente ») ; ce signal disparaît à la première trame normale. Le rôle exact de ce mode côté IndirectX n'est
  pas décrit dans les sources lues ;
* en natif, `fn_vDisplayFix` est encadrée par `R3_FIX2D_BEGIN/END` : la 2D et les objets superposés, dessinés
  presque tous dans cette passe, gardent leur composition 4:3 au centre d'un écran large (chapitre 7) ;
* des points de mesure du profileur (`R3_PROF_BEGIN/END`, `src/platform/r3_port.h`) découpent la trame en zones ;
  ils sont vides hors du natif, et l'assembleur PowerPC est inchangé (`docs/portage_natif.md`, « Profileur
  intégré »).

`fn_vEngine` (0x1ad110, `src/gam/gam_engine_loop.c`) avance le personnage principal, la hiérarchie dynamique, les
caméras et les textures animées ; en pause, seule la caméra imposée par une cinématique est replacée. Le son est
synchronisé au début de `fn_vEngine` par `SND_fn_vSynchroSound` (`docs/son_usnd.md`, « Dorsal null : choix »), ce qui
fixe la durée de vie d'une voix dans le dorsal silencieux (chapitre 9).

### Les limiteurs de cadence

Deux mécanismes du jeu fixent la cadence de l'original, d'après `docs/portage_natif.md` (« Optimisation de la
construction native », « Performances » et « Synchronisation adaptative ») :

* **`FrameRateLimit`** de la boucle principale : la durée minimale d'une trame, attendue par `Sleep` à la fin de
  `fn_vOneTrame` ; en natif, une clé de `Rayman3Port.ini` (60 par défaut, 0 pour aucune limite) ;
* surtout la **synchronisation adaptative** de `GLI_DRV_vFlipDeviceWithSyncro`. Elle attend en tournant à vide et
  se cale sur la moitié de la fréquence d'affichage plus 20 %, soit 36 images par seconde à 60 Hz, dès qu'une des
  59 dernières images a été lente (la fonction garde leurs cadences).

**La synchronisation adaptative est désactivée par défaut depuis le 2026-12-13.** En jouant Intro_17, des chutes
régulières de cadence ont été signalées : une seule image plus longue qu'environ 20 ms bride le jeu à 36 images par
seconde pendant les 59 suivantes, soit environ 1,6 s. À `AdaptiveSync=0`, l'attente est sautée (sous `R3_NATIVE`,
assembleur PowerPC inchangé) et la cadence est tenue par `MaxFPS` et la synchronisation verticale ;
`AdaptiveSync=1` rend le comportement d'origine. Mesuré dans le même niveau, 45 s, en alternance : 542 images d'au
moins 25 ms avec elle, 3 sans (`docs/portage_natif.md`, « Synchronisation adaptative »).

Le faux Direct3D du portage annonce toujours 60 Hz ; `R3_REFRESH_HZ` change cette valeur, pour mesurer seulement : la
logique du jeu n'est pas faite pour des cadences très hautes (même document, « Performances »).

Le portage ajoute un troisième limiteur, à lui : `MaxFPS` dans `Rayman3Port.ini` (section `Rayman3`), ou la
variable `R3_MAX_FPS`, **60 par défaut**, 0 pour aucune limite. Il est appliqué à la fin de chaque image, dans
`Present` (`port/glue/d3d8.c`), avec l'horloge monotone de la couche système. Mesuré : 30,0 images par seconde avec
`R3_MAX_FPS=30` (`docs/portage_natif.md`, « Limite d'images par seconde »). `MaxFPS=0` ne lève que cette limite :
le jeu garde `FrameRateLimit`. `ShowFPS=1` affiche la cadence dans le titre de la fenêtre.

**Des réveils précis.** Sous macOS, un sommeil de 14 ms durait environ 2 ms de trop, d'où 54 images par seconde au
lieu de 60. Le fil du jeu prend désormais la politique « temps réel » du système (`R3SYS_ThreadSetFramePacing`), et
`MaxFPS` dort jusqu'à 0,3 ms de l'échéance puis attend activement. Mesuré dans Wood_10 en 3024×1964 : durée médiane
d'une image 18,3 → 16,65 ms, 2 995 images sur 3 000 sous 17,5 ms (`docs/portage_natif.md`, « Profileur intégré »,
« Cadence corrigée », 2026-12-13).

### L'attente active rendue passive

`GLI_DRV_vFlipDeviceWithSyncro` relit en boucle le compteur de performance. Plutôt que de changer le code du jeu,
le portage a changé le compteur : `QueryPerformanceCounter` (`port/win32_sync.c`) reconnaît une série de lectures
rapprochées (16 d'affilée à moins de 50 µs) et dort 250 µs avant chacune des suivantes. Cette boucle n'est plus
parcourue qu'avec `AdaptiveSync=1`. L'attente dépasse son terme d'au plus environ 0,3 ms ; une lecture isolée n'est
jamais retardée ; `R3_BUSY_WAIT=1` rend l'attente active. Mesuré dans Wood_10 (13 s, machine chargée par
ailleurs) : 3,28 → 1,64 s de processeur, soit 25 → 13 % d'un cœur (`docs/portage_natif.md`, « Performances »,
piste 4, fait le 2026-12-11).

### Ce que la vitesse de compilation change, et ce qu'elle ne change pas

La construction native passe en `-O2` par défaut. Mesuré sur l'écran-titre : le travail du moteur et de l'affichage
passe d'environ 613 à 62 échantillons sur 10 s, soit environ dix fois moins de processeur. **La cadence ne change
pas** : elle est fixée par les limiteurs (`docs/portage_natif.md`, « Optimisation de la construction native »). Sur
un MacBook Air M3, le processeur (moteur et traduction Direct3D) reste sous environ 1,3 ms par image quelle que
soit la résolution (même document, « Performances »).

Sur PS Vita, au contraire, le processeur fixe la cadence. La construction y passe en `-O3`, et un **fil de rendu**
exécute en parallèle les dessins que le jeu enregistre, avec une image d'avance au plus. Avec ce fil et les
corrections qui ont suivi, la durée médiane d'une image du même passage de Wood_10 est descendue de 23,1 à 16,4 ms
au dernier relevé du 2026-12-14 (« test18 », 1 114 images sur 1 200 sous 17,5 ms ; `docs/portage_natif.md`, « Fil
de rendu » ; chapitre 8).

### Fils et synchronisation

Le jeu crée des fils et des sémaphores Win32. Le portage les émule dans `port/win32_sync.c`, au-dessus de la couche
système `port/sys/r3_sys.h`, qui seule appelle pthreads (`docs/portage_natif.md`, « Couche du portage ») :

* `CreateThread`, y compris les fils créés suspendus ; sémaphores, dont celui de dessin ; sections critiques
  réentrantes ; `WaitForSingleObject`, `Sleep` ; `timeGetTime` et le compteur de performance, rangé mot fort
  d'abord comme le portage Mac ;
* pile minimale des fils : **8 Mo**, à cause des 426 Ko de variables locales de `GLI_vSendEITToSpriteGenerator` ;
  1 Mo sur PS Vita (`docs/portage_natif.md`, « Portage Vita : premiers pas »).

La fermeture de la fenêtre devient un `WM_CLOSE` passé à la procédure du jeu ; le focus est reporté à chaque
`PeekMessageA` (même section).

### Aller directement à un niveau

L'original accepte une option `-level:`, mais le portage Mac ne remplit pas la ligne de commande : elle reste sans
effet (`docs/decompilation.md`, « Banc sur états de jeu réels » ; `docs/portage_natif.md`). Le portage natif ajoute
`R3_LEVEL` : une fois le premier niveau (menumap) en jeu depuis 200 trames, la colle demande le changement de
niveau comme le ferait un script, par `GAM_fn_vAskToChangeLevel`, une seule fois ; rien ne change dans `src/`
(`docs/portage_natif.md`, « Outil : chargement direct d'un niveau »). Avec `R3_BENCH=N`, qui fait quitter le jeu
après N images en écrivant le bilan du profileur, le même passage se rejoue pour comparer deux constructions (même
document, « Fluidité sur Vita »).

Si un niveau est introuvable, l'original attend le CD en boucle sans fin (`MNC_fn_hOpenAreaFile` ;
`fn_TestTheCDLabel` ne fait que relire `Ubi.ini`). Le natif affiche un message, puis s'arrête
(`R3_vFatalMissingDataFile`, `port/win32_window.c` ; même document, « Niveau introuvable »).

## Où ça vit

| | |
|---|---|
| le démarrage côté portage | `port/glue/r3_glue.c` (`main`, focus, fermeture, `R3_LEVEL`) |
| le démarrage côté jeu | `src/main/main_v16.c` (`WinMain`, création de la fenêtre), `src/main/main.c` (boucle principale, trame, messages, focus), `src/main/init.c` |
| les initialisations et modes du moteur | `src/gam/gam_level.c`, `src/gam/gam_firstinit.c`, `src/gam/gam_engine.c`, `src/gam/gam_load.c` |
| la trame du moteur | `src/gam/gam_engine_loop.c` (`fn_vEngine`, `GAM_fn_vAskToChangeLevel`) |
| la synchronisation d'affichage | `src/gld/gld.c`, `src/gli/gli_v8.c` (`GLI_DRV_vFlipDeviceWithSyncro`) |
| les fils, le temps, l'attente passive | `port/win32_sync.c`, `port/sys/r3_sys.h`, `port/sys/posix/r3_sys_posix.c`, `port/sys/vita/r3_sys_vita.c` |
| le profileur et le banc d'essai | `port/r3_prof.c`, `port/r3_prof.h` (`R3_PROF`, `R3_BENCH`) |
| la limite d'images du portage, `AdaptiveSync` | `port/glue/d3d8.c` (`Present`, `R3_bAdaptiveSync`) ; réglages de `Rayman3Port.ini` : `port/win32_config.c` |
| les constats | `docs/portage_natif.md` (« Couche du portage », « Premières parties jouées », « Performances », « Synchronisation adaptative », « Profileur intégré », « Fil de rendu ») |

## Ce qui n'est pas établi

* **L'ordre de démarrage de `CMacGame::Run`** n'a pas été comparé à celui de la colle (`port/glue/r3_glue.c`, « À
  FAIRE »).
* **Les noms de plusieurs modes du moteur** restent « supposé » : 2 (arrêt, posé quand la sortie est demandée ;
  `src/main/main.c` le nomme « quitter » et « arrêté », même valeur et même sens), 3 (début de partie), 6 (fin de
  niveau), 8 (Rayman mort), 10 (recommencer). Le mode 9 est établi : « en jeu », posé par `fn_vChooseTheGoodInit` à
  la fin de chaque initialisation ; `src/main/main.c`, qui l'appelait « changement de niveau », a été corrigé le
  2026-12-12 (nom de macro seulement). Le changement de niveau est le mode 5 (`fn_vInitLevelLoop`).
* **Le mode « trame lente » d'IndirectX** (`R3_IdxSetMode`) : son effet côté portage Mac n'est pas décrit dans les
  sources lues.
* **La logique à haute cadence.** Les mesures sans limite servent à mesurer ; le projet note que la logique du jeu
  « n'est pas faite pour ces cadences » (`docs/portage_natif.md`, « Performances ») sans avoir établi ce qui
  casserait. `docs/plan_ameliorations.md` §3 et §4.6 prévoit de le mesurer, ou de n'interpoler que le rendu : à
  l'étude.
* **L'écran partagé** existe dans la boucle (ordre des fenêtres de joueur) mais n'a jamais été atteint en capture
  (`docs/plan_capture.md`, étape M18, « supposé »).
