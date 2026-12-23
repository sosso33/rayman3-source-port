# 10. Entrées, options et fenêtre

*[English version](en/10-entrees-options-fenetre.md)*

← [Sommaire](README.md) · précédent : [Le son](09-le-son.md) · suivant : [Le portage](11-le-portage.md)

---

## En bref

Le jeu ne pense pas en touches, mais en **actions** : « sauter », « frapper », « viser ». Chaque action est décrite,
dans les données du jeu, par une petite suite de **mots-clés** qui disent quelles touches ou quels boutons la
déclenchent, et comment (appui, maintien, combinaison). Le module des entrées lit l'état des appareils à chaque trame
et calcule l'état de chaque action ; l'IA ne regarde que les actions.

Sous Windows, ces appareils sont lus par DirectInput 8 ; sur Mac, IndirectX l'imitait. Le portage natif imite à son
tour DirectInput 8 pour le jeu, et le sert par une interface d'**hôte** qui a deux dorsals : SDL3 sur ordinateur (un
clavier, une souris, une manette par manette branchée, et la vibration pour le retour de force), et un dorsal PS Vita,
qui présente les commandes de la console comme une manette.

La **fenêtre** est, pour le jeu, une fenêtre Windows : il lui envoie des messages, lit l'état des touches, cache le
curseur. Le portage émule ces fonctions de Windows au-dessus de SDL3. Il ajoute un vrai **plein écran** moderne : le
jeu continue de dessiner à sa propre résolution, et l'image est mise à l'échelle sur l'écran, proportions gardées.

Les **options** du joueur (volumes, détails, vibrations…) sont rangées dans la sauvegarde. Les réglages propres à la
machine (résolution, plein écran, limite d'images) étaient dans le registre émulé du Mac ou dans `Ubi.ini` sur PC ; le
portage les lit dans un fichier `.ini` à lui, créé au premier lancement avec toutes ses valeurs commentées. Un pack de
données peut y ajouter ses propres choix, sans jamais remplacer ceux du joueur.

## En détail

### Les actions et leurs mots-clés

`src/ipt/ipt.h` : une action (« entry element ») décrit sa condition par une suite de mots-clés de 12 octets ; le
premier est un code de mot-clé (0xF001 + n, sur 16 bits signés), les suivants ses paramètres (touche, bouton, action…).
La disposition suit les templates, avec un écart : `lState` est **signé** dans le code (comparé à 0, −1, 1), non signé
dans le template (`docs/decompilation.md`, « Structures »).

La structure des entrées du fixe, `IPT_tdstInput`, fait 0x1adc octets (6 876) dans le fichier, mais n'en faisait que
5 848 dans l'en-tête C : le fixe en recopiait 6 876 dans une globale trop petite, débordement en natif, corrigé à la
vague 17 (`docs/portage_natif.md`, « Chargeur natif : étude » et vague 17).

Les noms d'actions sont dans `fix.lvl` : par exemple, la touche de saut est C (DIK 0x2E, `Key_Sauter`), et le tutoriel
du début d'Intro_15 affiche l'aide au saut sans bloquer Rayman (`docs/portage_natif.md`, « Vol plané », corrigé le
2026-12-12). La page Options >
Keyboard de l'original donne : saut C (maintenu en l'air : vol plané), frappe Espace (maintenue : coup chargé), visée
Ctrl, observation X, roulade W, menu Échap (`docs/decompilation.md`, « Banc sur états de jeu réels »).

Quelques types de mots-clés (séquences, touche relâchée, négation, action validée) ne semblent utilisés par aucune
entrée de `fix.lvl` : « évalués à chaque trame s'ils existaient, jamais capturés » (`docs/plan_capture.md`, I-IPT,
« supposé »). Taper « reverse » au clavier en jeu déclenche une fonction (étape M08, « établi »).

Bugs de l'original (`docs/bugs_originaux.md` §1) :

* `IPT_fn_vActualizeHistoric` (0x13a400) : la boucle des boutons lit 63 masques dans une table qui n'en a que 32 ;
  la table des codes de boutons, elle, a 76 entrées et sa lecture reste dans les bornes. L'audit indépendant du
  2026-12-08 a corrigé ce compte (76, et non 44) (`docs/decompilation.md`) ;
* `IPT_fn_vInitDevices` (0x1400a0) vide aussi l'octet d'un 20e emplacement, qui est en fait le premier compteur de
  touche ;
* `INO_fn_wRealReadJoystick` (0x134c30) ne range que les axes X et Y de la manette, alors que l'IA de la caméra lit à
  chaque image deux autres axes : sur Mac, **le stick droit ne tourne pas la caméra**. Le portage range aussi Z, Rx, Ry
  et Rz, sous `R3_NATIVE` : un des rares bugs corrigés dans le natif.

`IPT_fn_vResetInputEntry` avait une condition de rappel inversée dans le C, trouvée à la vague 4
(`docs/decompilation.md`).

### La lecture des appareils

Le module INO lit les manettes à bas niveau et tient l'historique des états (`src/ino/ino.h`, dispositions d'après les
accès du code). Il porte aussi le retour de force (`ino_ffb.c`) et un mode « monkey » de mise au point
(`ino_monkey.c`), rangé parmi les fonctions de mise au point jamais atteintes (`docs/plan_capture.md`, I-DEBUG).
`INO_fn_hConnectThisDevice` avait deux conditions inversées, trouvées par greffe à la vague 10 (`docs/decompilation.md`).

### DirectInput 8 émulé

`port/dinput8.c` sert DirectInput 8 aux places des tables de méthodes du jeu (`src/ino/ino.h`) : premier mot = table
des méthodes, avec l'en-tête de deux mots propre à CodeWarrior. Appareils : un clavier, une souris, et une manette par
manette de l'hôte, avec plage et zone morte des axes ; force constante rendue par la vibration de l'hôte. Formats de
données reconnus à leur adresse : clavier, souris et manette (états de 256, 16 et 80 octets) (en-tête du fichier ;
`docs/portage_natif.md`, « Couche du portage »).

### L'interface de l'hôte

`port/host/r3_host.h` : fenêtre, modes de l'écran principal, événements, clavier, souris, manettes, vibration. Ses
conventions :

* touches : codes de balayage DirectInput (DIK, 0 à 255), ceux que le jeu attend ; le dorsal traduit les siens ;
* souris : déplacement relatif cumulé depuis la dernière lecture ; boutons gauche, droit, milieu ;
* manettes : axes de −32 768 à 32 767, boutons 0 à 31, croix en centièmes de degré (−1 au repos), comme DirectInput ;
* `R3HOST_PumpEvents` met à jour l'état ; le portage le lit ensuite, sans rappels.

Rien d'autre que le dorsal n'appelle SDL : ni l'émulation Win32, ni DirectInput (même en-tête). Le dorsal est choisi à
la construction par `R3_HOST` : `port/host/sdl3/` sur ordinateur ; `tools/native/build_vita.sh` prend
`port/host/vita/`.

### Les commandes de la PS Vita

`port/host/vita/r3_host_vita.c` et `docs/portage_natif.md` (« Le jeu sur Vita ») : l'écran, 960 × 544, est toujours
« plein écran », et les commandes sont une manette DirectInput dans l'ordre des réglages par défaut du jeu, relevés en
affichant ses actions (`R3_DUMP_CONTROLS=1`) :

| commande | bouton ou axe | action |
|---|---|---|
| △, ○ | 0, 1 | vue libre, grimace |
| ✕, □ | 2, 3 | saut, tir |
| L, R | 4, 5 | roulade, pas de côté |
| SELECT, START | 8, 11 | aide, menu |
| stick gauche | X, Y | déplacement |
| stick droit | Z, Rz | caméra |
| croix | chapeau | aussi les flèches du clavier ; ✕ vaut aussi Entrée, pour les menus |

Il n'y a pas de ligne de commande ni de terminal : les variables d'environnement sont lues dans `user/env.txt`, et le
journal va dans `user/r3.log`, sous `ux0:data/rayman3`. Ce journal est écrit par un fil à part : écrit directement
sur la carte mémoire, il figeait le jeu jusqu'à une seconde par ligne (même section).

### L'émulation de la fenêtre Windows

`port/win32_window.c` (`docs/portage_natif.md`, « Couche du portage ») : messages, `GetAsyncKeyState` et
`GetKeyState`, `MapVirtualKeyExA` et `ToAsciiEx` (tables DIK ↔ touches virtuelles, caractère selon la disposition du
clavier de l'hôte), curseur, titre, rectangles. Le GDI, qui ne sert qu'à l'image de restauration à la reprise du focus
et au texte de l'écran de chargement, est sans effet.

Le jeu s'assure d'être la seule instance par un mutex nommé, coupe l'économiseur d'écran et cache le curseur pendant le
jeu (`src/main/main_v16.c`, chapitre 2). La fermeture de la fenêtre devient un `WM_CLOSE` ; le focus est reporté à
chaque `PeekMessageA`.

**Les modes d'affichage.** `CDisplayManager` et l'énumération des modes du faux Direct3D proposent les vrais modes de
l'écran principal (tailles distinctes, au moins 640 × 480, mode du bureau compris) ; sans écran, une liste par défaut
(`docs/portage_natif.md` ; `git log`, commit `5017bd3`).

### Le plein écran du portage

`docs/portage_natif.md` (« Plein écran et fenêtre », 2026-12-11) :

* `FullScreen=1` dans `\Preferences\Rayman3Port.ini` ouvre le jeu en plein écran (0 par défaut, fenêtre) ;
* ⌘⌃F ou ⌥↩︎ bascule en cours de partie, et le choix est enregistré ; la touche du raccourci est **cachée au jeu**
  jusqu'à son relâchement, pour qu'Entrée ne valide rien ;
* c'est un plein écran **du bureau**, sans changement de mode de l'écran : le jeu rend toujours à sa résolution, et la
  copie vers l'écran met l'image à l'échelle, proportions gardées, avec des bandes noires ;
* la couche hôte tient une **taille logique**, la résolution du jeu : la taille de fenêtre rendue au jeu est toujours
  celle-là, la souris est convertie en coordonnées logiques ;
* une taille plus grande que l'écran (résolution en pixels d'un écran Retina) donne une fenêtre réduite, proportions
  gardées ;
* la chaîne d'échange Vulkan est recréée dès que la taille en pixels de la fenêtre change.

Sur un écran plus large que 4:3, la 3D s'élargit et l'interface reste en 4:3 au centre (réglage `Stretch2D`,
chapitre 8).

### Les options du joueur

Les options du jeu (`tdstGameOptions`, 36 octets) suivent l'en-tête dans chaque sauvegarde (`docs/format_sauvegarde.md`,
« Couche 2 »). `GAM_g_ulDetailsValue` est un alias du premier champ de `GAM_g_stOptions`, à la même adresse ; en natif,
les deux étaient des globales distinctes, et la copie des options sur 36 octets depuis la première écrasait 32 octets au
chargement et faussait les volumes à l'écriture. Elles passent par `GAM_g_stOptions` (`docs/portage_natif.md`,
« Sauvegardes jamais écrites » ; `docs/decompilation.md`, 2026-12-07).

La page d'options du menu gère la valeur de la ligne courante : inversion des axes, vibrations, stéréo
(`src/ai_engine/menu2d.c`). Les volumes vont de 0 à 127 et sont convertis en dB par la table du jeu ; leurs valeurs par
défaut sont prises dans les options (`docs/son_usnd.md`). La question « nomu » posée par `CMacGame` est remplacée par un
réglage « NoMusic » (même document, « Écarts et incertitudes »).

### Les réglages de la machine

* **PC** : `Ubi.ini` (par exemple `TexturesQuality`) ; **Mac** : registre émulé `Preferences Data` (XML)
  (`docs/donnees_jeu.md`, « Autres ressources »). `Data/UbiSoft/Ubi.ini` est absent et facultatif dans l'installation Mac
  (`docs/decompilation.md`).
* **Le portage** lit et écrit les fichiers `.ini` à la manière de Windows (`port/win32_config.c` : sections, lignes
  `clé=valeur`, noms sans casse). Un `.ini` hors du dossier du jeu va dans le dossier de l'utilisateur. Le registre n'est
  lu par le jeu que pour retrouver le navigateur quand `ShellExecuteA` échoue ; aucune clé n'existe ici.
* **`Rayman3Port.ini`** (dossier `Preferences` de l'utilisateur, section `Rayman3`) porte les réglages du portage. Il est
  créé au premier lancement avec toutes les clés, leur valeur par défaut et un commentaire ; le portage ne touche jamais
  un fichier existant, mais le jeu y écrit ses propres choix (résolution, plein écran).

La table de `port/win32_config.c` :

| clés | défaut (Vita) | rôle |
|---|---|---|
| `Width`, `Height` | 1024, 768 (960, 544) | résolution |
| `BitDepth` | 32 (16) | textures `tex32` ou `tex16` |
| `VideoOption0` | 0 | option d'affichage rangée par le menu du jeu, « rôle inconnu » |
| `FullScreen` | 0 (1) | plein écran |
| `MaxFPS` ; `FrameRateLimit` | 60 ; 60 | limite du portage ; limiteur du jeu lui-même (0 : aucune) |
| `ShowFPS` | 0 | images par seconde dans le titre de la fenêtre |
| `Stretch2D` | 0 | 1 : 2D étirée sur écran large, comme à l'origine |
| `AdaptiveSync` | 0 | 1 : synchronisation adaptative d'origine (chapitre 2) |
| `LanguageCode` | 00 | langue des textes (00 anglais, 01 français…) |
| `FilmsDir` | vide | dossier de films HD ou convertis, pris en premier ; vide : `films` des données (chapitre 7) |
| `PCVideosDir`, `VideoSource` | vides | films de la version PC ; `mac` garde ceux du Mac (chapitre 7) |
| `XboxGrading`, `XboxGlow`, `XboxScreenFx`, `XboxLensDrops`, `XboxMirrorBlur` | 0 | effets de la Xbox (chapitre 8) ; `XboxGlow` ne fait rien sans les `.spc`, `XboxGrading` y perd la teinte du niveau (`docs/packs.md`) |
| `XboxDataDir` | vide | extraction de la version Xbox, lue sur place |
| `TexturesAlpha32` | 0 (1) | en 16 bits, textures à dégradé de transparence prises dans `tex32` |
| `TexturePack` | 1 | textures remplaçantes d'un pack, si présentes |

**Qui l'emporte**, du plus fort au plus faible (en-tête du même fichier) : `--set Clé=Valeur` sur la ligne de commande,
pour ce lancement seulement ; le fichier de l'utilisateur ; `reglages_pack.ini`, à la racine des données, écrit par
l'outil des packs ; la valeur par défaut. Si le jeu écrit lui-même une clé en cours de partie, son écriture l'emporte
sur `--set`. Une clé déjà écrite, même à 0, n'est donc jamais remplacée par celle d'un pack. `--help` résume dossiers,
réglages et variables utiles, puis sort sans démarrer le jeu (`port/glue/r3_glue.c`). L'aide, les commentaires du fichier de
réglages et les erreurs destinées au joueur suivent la langue du système (français ou anglais ; `R3_LANG` l'impose) ; les
journaux sont en anglais (`docs/portage_natif.md`, « Langue des messages »).

Au premier lancement, le dossier `Preferences` n'existait pas et la résolution choisie au menu était perdue sans
erreur ; `WritePrivateProfileStringA` crée maintenant le dossier (`git log`, commit `c3dbee3`).

### Les chemins

`port/r3_path.c` traduit les chemins à la Windows : lecteur, `\` et `/` mêlés, dossier courant **virtuel** (jamais celui
de l'hôte), casse résolue composant par composant. L'exécutable virtuel est `C:\Rayman3\Rayman3.exe` ; `\Rayman3\…`
correspond au dossier des données (`R3_DATA_DIR`) ; `\Rayman3\SaveGame`, `\Rayman3\Options` et tout autre chemin absolu
correspondent au dossier de l'utilisateur (`R3_USER_DIR`, sinon `~/Library/Application Support/Rayman3` ou le dossier
XDG). Le portage Mac redirigeait les sauvegardes vers `~/Library/Preferences/UbiSoft/Rayman 3/Saved` ; le natif les met
sous `<R3_USER_DIR>/SaveGame` (`docs/portage_natif.md`). Sur Vita, tout est sous `ux0:data/rayman3` : les données à la
racine, les réglages, sauvegardes et nuanceurs dans `user`.

### Les entrées scriptées

Pour les essais sans joueur, `R3_INPUT_SCRIPT=fichier` lit des lignes `T down|up|press TOUCHE`, `T text CHAÎNE`,
`T focus out|in`, `T quit`, avec T en secondes, en images ou relatif (`docs/portage_natif.md`, « Entrées scriptées »).
Dans rppc, les touches envoyées par script à l'original doivent porter leur caractère pour Entrée et Échap, et sont
traitées avec environ 10 s de retard pendant une capture ; en mode fenêtre, après un long gel, le jeu peut cesser de
lire ses événements (« claviers morts », cause non trouvée) (`docs/decompilation.md`, « Banc sur états de jeu réels »).

### Le focus

À la perte du focus, le jeu met le son en pause (pauses imbriquées, chapitre 9) ; le portage met aussi un film en pause,
son compris (chapitre 7). `MAIN_fn_bIsAppliActiveAndReady` teste l'application active et prête (`src/main/main.c`).

## Où ça vit

| | |
|---|---|
| les actions et mots-clés | `src/ipt/` (`ipt.h`, `ipt_read.c`, `ipt_keywords.c`, `ipt_keys.c`, `ipt_pad.c`) |
| les appareils | `src/ino/` (`ino.c`, `ino_dev.c`, `ino_ffb.c`, `ino_monkey.c`) |
| DirectInput émulé | `port/dinput8.c` |
| l'hôte | `port/host/r3_host.h`, `port/host/sdl3/r3_host_sdl3.c`, `port/host/vita/r3_host_vita.c` |
| la fenêtre Windows émulée | `port/win32_window.c`, `src/main/main.c`, `src/main/main_v16.c` |
| les options | `src/gam/gam_options.c`, `src/ai_engine/menu2d.c`, `src/sav2/` |
| les réglages et chemins | `port/win32_config.c`, `port/r3_path.c`, `port/win32_files.c`, `port/glue/r3_glue.c` (`--help`, `--set`) |
| les constats | `docs/portage_natif.md` (« Couche du portage », « Plein écran et fenêtre », « Le jeu sur Vita »), `docs/format_sauvegarde.md`, `docs/bugs_originaux.md` |

## Ce qui n'est pas établi

* **La manette, la souris en jeu et le retour de force** n'ont jamais été capturés dans l'original
  (`docs/plan_capture.md`, étapes M09 et M10, « supposé ») ; `docs/plan_capture.md` (« Arrêt des captures ») renvoie leur
  vérification au port jouable. Sur Vita, tout passe par les commandes de la console, présentées comme une manette ;
  **sur macOS, la manette n'est pas encore essayée** (`docs/portage_natif.md`, « Parties jouées »). L'hôte SDL3 y donne
  les axes bruts de l'appareil : selon le modèle, l'axe lu pour la caméra peut être une gâchette (même document, « Stick
  droit »).
* **Deux débordements relevés par AddressSanitizer** dans `INO_fn_wLinkMouseWithGLD` et `INO_fn_lMouseAxis` sont listés
  comme problèmes ouverts à la vague 20 (`docs/portage_natif.md`) ; les sources lues ne disent pas s'ils sont réglés.
* **Les « claviers morts »** de rppc en mode fenêtre : cause non trouvée ; l'explication par le caractère des touches est
  « à vérifier » (`docs/decompilation.md`).
* **Les types de mots-clés jamais utilisés** sont « supposés » inutilisés.
* **Le comportement de `CDisplayManager`** dans le portage Mac n'est pas décompilé ; la colle en propose une version
  à elle.
* **Les touches de mise au point** (capture d'écran du moteur, choix de carte, caméras de mise au point) n'ont jamais été
  atteintes (`docs/plan_capture.md`, I-DEBUG, « supposé »).
