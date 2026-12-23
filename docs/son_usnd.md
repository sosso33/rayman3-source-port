# Son : la couche usnd vue par le jeu (catalogue, 2026-12-09)

*[English version](en/son_usnd.md)*

**Décision de l'utilisateur.** usnd, le moteur de son d'Ubisoft, est en C++ dans le portage Mac. Il n'est **pas
décompilé** : on garde son interface, et une bibliothèque audio moderne viendra derrière. Avant cela, on a recensé
deux choses :
- les appels du jeu vers usnd ;
- les comportements que le joueur voit en jeu.

Ce document en est le catalogue. Les adresses sont celles du fragment Mac 1.0.2. Le code d'origine se lit avec
`tools/disas.py NOM`.

## Architecture

```
src/ (jeu, dont src/snd/snd.c : la partie de l'interface SND déjà écrite en C)
  │  53 fonctions non écrites : SND_fn_…, méthodes C++ (noms décorés), modificateurs de volume
  ▼
port/glue/snd.c        côté jeu (en-têtes de src/, R3_NATIVE) : types d'acteurs, acteurs, canaux, poignées,
  │                    sémaphores, lignes de volume, jingles, thème, micros ; objets bien formés là où snd.c lit
  ▼
port/sound/r3_sound.h  couche de son abstraite : banques, événements, bus en dB, voix, 3D, auditeurs, marqueurs
  ▼
port/sound/<R3_SOUND>/ dorsal : sdl3 (mixeur, 3D, thèmes ; depuis le 2026-12-10) ou null (silence, état tenu)
```

- La construction choisit le dorsal avec `R3_SOUND` : `sdl3` par défaut dans tous les scripts de construction,
  `R3_SOUND=null` pour le silence.
- Hors d'un dorsal, aucun code n'appelle une API audio.

## Le modèle d'usnd tel que le jeu le voit

| Objet d'usnd | Rôle | Ce que le jeu en lit lui-même (src/snd/snd.c) |
|---|---|---|
| `CLinkTypeActorCont` | Singleton. Arbre `usnd::stree`, de l'identifiant vers le type d'acteur. | En-tête de l'arbre (`pHeader`), parcours dans l'ordre avec la sentinelle `SND_g_stTreeNilNode`, type en +0x14 du nœud. |
| `CLinkTypeActor` | Type d'objet sonore : bruitages, voix, musique, ambiance, menu. Porte une ligne de volume et 15 rappels. | `pFirstActor` (+0x74) |
| `CLinkActor` | Un acteur par objet sonore (le superobjet, ou -1 pour « sans objet »). | `pFirstExtraEvent` (+0x0c), `pNext` (+0x74) |
| `CExtraEventActor` | Canal d'un acteur, clé (objet du canal, type d'événement). Porte des sons en cours, chacun avec sa poignée. | `pNext` (+0), et le mot en +0x24 (`lPaused` dans snd.h, voir plus bas) |
| `CEventResData` | Événement. Le jeu le désigne par `SND_tduRefEvt`, en réalité un pointeur rendu par `SND_fn_pstGetBlockEventFromId`. | `xSemaphore` (+0x1c), `lType` (+0x28), `stResData` (+0x2c) → objet → ressource (+0x0c) |
| `CSoundSemaphore` | Au plus N sons simultanés. | Rien : il est opaque pour le jeu. |
| Modificateurs de volume | Nommés « volume line modifier = N », un par ligne. Volume 0 à 127, converti en dB par `SND_g_a_xIntToDecibel`. | Rien |
| `Jingle` | Pendant qu'un jingle joue, sa ligne est réduite de moitié. | Rien |
| Micros (`CLinkMicroCont`) | Auditeurs, avec 17 rappels du jeu. | Rien |

**Correction de `src/snd/snd.h`.** Le mot en +0x24 de `CExtraEventActor`, nommé `lPaused` et marqué « supposé », est
en fait le **type de l'événement** du canal.
- `CLinkActor::mfn_poGetExtraEventActorInstance` (0x1e7770) le compare au `lType` (+0x28) de l'événement.
- `SND_fn_s32GetSoundHandleState` ne regarde donc que les canaux d'événements de type 0.
- La colle range le type à cette place, ce qui préserve ce comportement.

**Poignées.**
- Elles viennent d'un compteur global qui commence à 2 (TOC 0x45dc).
- Une requête rend :
  - la poignée (≥ 2) d'un son lancé ;
  - 1 pour un événement d'arrêt exécuté ;
  - -2 si rien n'a été fait.
- La valeur est retenue dans `SND_g_lCurrentSoundHandle`, que lit la fonction d'IA 0x387c0.

**États d'une poignée** (`SND_fn_s32GetSoundHandleState`) :
- 0 : en cours ;
- 2 : arrêté ;
- 3 : type ou acteur inconnu ;
- -1 : poignée -2.

**Types d'événement** (`lType`, lu par `SND_fn_s32SendRequestSound`) :
- 0, 2, 3, 4, 6 : jouer ;
- 1 : arrêter la ressource sur le canal de l'objet ;
- 5 : tout arrêter (`SND_fn_vKillAllObjectTypeSound(-2)`) ;
- 7 et plus : sans effet.

## Catalogue des 53 fonctions

Abréviations utilisées dans les tables :
- « Ref » : référencé dans (fichier de `src/`) ;
- « Résultat » : ce que le jeu fait de la valeur rendue.

Les déclarations sont celles des fichiers cités, ou celles de `src/snd/snd.h`.

### Requêtes et état des sons

| Fonction (adresse) | Signature | Appelants | Résultat, objets lus | À préserver |
|---|---|---|---|---|
| `SND_fn_s32SendRequestSound` (0x1e3000) | `ubiS32 (lObject, lVoice, lType, SND_tduRefEvt hEvent, lPriority, void (*)(long))` | Cinématiques (`cine.c`, 4 canaux), sons d'entrée de secteur (`gam_dynhie.c`), ambiance et musique de secteur (`gam_level.c`), menus (`menu.c`), réinitialisation (`reinit_v7.c`), thème rendu (`procedures2.c` 753) | `cine.c` rend la poignée ; les autres l'ignorent. La poignée est retenue dans `SND_g_lCurrentSoundHandle`. | Le verrou est essayé sans attente : s'il est occupé, la requête rend -2 sans rien retenir. Avec le type ambiance, le thème est retenu. Vient ensuite l'aiguillage sur le type d'événement. Le sémaphore de l'événement (`xSemaphore` ≠ 0) est créé au besoin, son maximum forcé à 1 ; s'il est plein, la requête est refusée. L'acteur et le canal sont créés au besoin. La fonction de fin est conservée (tous les appelants passent NULL). |
| `SND_fn_s32SendRequestSemaphoreSound` (0x1e3380) | `ubiS32 (lSemaphore, lObject, lVoice, lType, hEvent, lPriority, fin)` | Événements d'animation (`events.c` : son synchronisé à une image de l'animation, canal = objet du canal de l'animation), procédures de son de l'IA (`sons.c`), emplacement d'événement (`procedures.c` 811) | Ignoré | Le sémaphore `lSemaphore` (-3 : aucun) est déjà plein : la requête est refusée. Sinon, la requête est inscrite au sémaphore avec (objet, type, poignée). |
| `SND_fn_s32SendRequestJingle` (0x1e3270) | `… , ubiS32 lLine` | `sons.c` (procédure jingle, ligne musique) | Ignoré | Si le son part, `Jingle::fs_vAddJingle(objet, type, poignée, ligne)` est appelé : la ligne passe à la moitié du volume demandé jusqu'à la fin du dernier jingle de la ligne. |
| `SND_fn_vChangeVolumeSound` (0x1e2d50) | `void (lObject, lEvent, lType, lVolume)` | `sons.c` (procédures de volume 768 à 770) | — | **Vide** dans le portage Mac (`blr`) : reproduit tel quel. |
| `mfn_bSoundPlaying__14CLinkTypeActorFv` (0x1eaa00) | `ubiU8 (SND_tdstLinkTypeActor *)` | `SND_fn_bIsTypePlayingSound`, sur la condition d'IA de `conditions.c` | Valeur rendue à l'IA | Vrai si un son du type est en cours, pause comprise. snd.c peut passer NULL quand le type est inconnu. |
| `fn_bIsSoundPlaying__16CExtraEventActorFl` (0x1e5130) | `ubiU8 (extra, lHandle)` | `SND_fn_s32GetSoundHandleState` : fonction d'IA 425 à 429, jingles, sémaphores | 0 ou 2 pour l'IA | Le son de cette poignée est en cours sur le canal. L'original compte aussi les requêtes différées (`PostponedPlay`). |
| `fn_bIsSoundPlaying__16CExtraEventActorFPQ24usnd8CResData` (0x1e5260) | `ubiU8 (extra, CResData *)` | `SND_fn_bIsSoundPlaying` : fonction d'IA 0x38460, « l'événement joue-t-il ? » | Valeur pour l'IA | La ressource est en cours sur le canal. |
| `fs_vEmpty__13PostponedPlayFv` (0x1f3440) | `void (void)` | `SND_fn_vKillAllObjectSound` | — | Vide la file des lectures différées. Sans objet ici : les voix partent dès la requête. |

### Conteneur des types, acteurs et canaux (méthodes du fragment, appelées par snd.c)

| Fonction | Rôle | À préserver |
|---|---|---|
| `mfn_roGetInstance__18CLinkTypeActorContFv` (0x1eb0f0) | Singleton. | Rend un arbre bien formé que snd.c parcourt seul (`SND_fn_bIsSoundPlaying`), même s'il est vide (en-tête). |
| `mfn_s32AddActorType__18…FlPC22_tdstAllRetObjectSound` (0x1ecf90) | `GAM_fn_bInitSoundTypes` passe la **ligne** et les 15 rappels. | Le modificateur « volume line modifier = <ligne> » doit exister, sinon la fonction rend -1. L'identifiant vient d'un compteur commun qui part de 0 et avance même en cas d'échec. Le type reçoit d'emblée l'acteur -1 (« sans objet »). L'original remplace des rappels incomplets par ceux d'un objet fantôme (0x1291c). |
| `mfn_poGetActorTypeFromId__18…Fl` (0x1ed8c0) | Recherche d'un type. | Rend NULL si le type est inconnu. snd.c s'en sert pour rendre l'état 3. |
| `mfn_bExecuteActorType__18…Fll` (0x1ecb70) | Commande 1 (arrêt), 2 (pause) ou 3 (reprise), pour un type ou pour tous (-2). | Pauses comptées et imbriquées (`SND_fn_vPauseSound` / `SND_fn_vResumeSound`, dans snd.c). Arrêt général (`SND_fn_vKillAllObjectSound`) : pause, arrêt, 10 synchronisations, sémaphores détruits, revue des acteurs, thème oublié. |
| `mfn_vSetDefaultRolloff__18…FPC13_RollOffParam` (0x1ec8d0) | Atténuation par défaut. | Écrite dans `SND_g_stDefaultRollOff`, que relit `SND_fn_vGetDefaultRollOff`. Les deux distances sont des **entiers 16.16** (8 et 64 par défaut), et non des flottants comme le suppose snd.h. |
| `mfn_poGetActorFromIdInTypeActorInstance__14CLinkTypeActorFl` (0x1eadd0) | Acteur d'un objet. | Recherche linéaire. Rend NULL si l'acteur est inconnu, ce qui donne l'état 3. |
| `mfn_bExecuteActorInTypeActorInstance__14CLinkTypeActorFll` (0x1eab10) | Commande sur les sons d'un acteur. | `SND_fn_vKillObjectSound2` : arrêt des sons d'un objet (mort, désactivation). |
| `SND_fn_vScanActor` (0x1e43d0) | Revue de chaque canal de chaque acteur (commande interne 1101 d'usnd). | Appelée après l'arrêt général. Ici, elle libère les canaux vides. |

### Sémaphores

| Fonction | Rôle | À préserver |
|---|---|---|
| `mfn_roGetInstance__19CSoundSemaphoreContFv` (0x1f3080) | Singleton. | — |
| `mfn_poAddSoundSemaphore__19…Fll` (0x1f0b00) | Procédure d'IA 779 (`SND_fn_s32AddSemaphoreSound`). Rend l'identifiant, ou -3. | Les identifiants -3, -2 et -1 rendent NULL. Un sémaphore existant reçoit le nouveau maximum. |
| `mfn_bRemoveSoundSemaphore__19…Fl` (0x1f07e0) | Procédure d'IA 780. | — |
| `mfn_vDelete__19…Fv` (0x1f18d0) | Arrêt général. | Tous les sémaphores sont détruits. |

**Libération d'une place.** À chaque image, une requête est retirée de son sémaphore quand l'état de sa poignée
n'est plus « en cours ». Cela limite le nombre de bruitages simultanés d'un même genre : pas, impacts…

### Lignes de volume et jingles

| Fonction | Appelants | À préserver |
|---|---|---|
| `fn_bCreateVolumeModifier` (0x1f4110) | `SND_fn_s32AddVolumeLineSound` | Crée le modificateur à 0 dB. |
| `fn_bSetVolumeModifier` (0x1f3f60) | `SND_fn_vSetVolumeLineSound`, appelée par les options et les menus (14 appels) | Volume borné à 0..127, puis dB = `SND_g_a_xIntToDecibel[v]`. Rend faux si le modificateur n'existe pas. |
| `fn_s32GetVolumeModifier` (0x1f4020) | `SND_fn_s32GetVolumeLineSound`, appelée par la fonction d'IA 430 à 434 | Rend le premier k tel que dB < table[k+1] ; 127 au-delà. -1 si le modificateur n'existe pas. |
| `fs_uGetOldVolume__6JingleFll` (0x1e6db0) | Lecture d'une ligne | Si un jingle réduit la ligne, rend le volume **demandé** ; sinon, celui du modificateur. |
| `fs_uGetVolume__6JingleFll` (0x1e6e20) | Réglage d'une ligne | Si un jingle réduit la ligne, retient le volume demandé et applique `(u8)(v × 0,5)`. |
| `fn_vInitDefaultValuesForSoundVolumes` (0x19dd00, **fonction du jeu**) | `gam_firstinit.c` | Options et lignes : musique 90 et voix 127, ou 0 et 0 si la musique est coupée (CMacGame, méthode virtuelle 13, code « nomu ») ; bruitages, ambiance et menu à 90 ; volume des vidéos = bruitages. Ici, la coupure est le réglage « NoMusic ». |

**Fin d'un jingle.** `Jingle::fs_vSynchronise` (0x1e6ec0) tourne à chaque image. Il retire un jingle fini (état
autre que 0 ou 1), un seul par ligne et par image. Une ligne qui n'a plus de jingle retrouve son volume demandé.

**Lignes croisées.** Les couples (ligne, type) de `GAM_fn_bInitSoundTypes` sont croisés, comme le relève
`gam_sound.c`. Il faut garder cet ordre : ligne 0 → type 0, et ainsi de suite.

### Thème musical

| Fonction | À préserver |
|---|---|
| `SND_fn_vSaveLastTheme` (0x1e3810), procédure d'IA 752 | `SND_g_hSavedTheme` est remis à 0. Si le thème en cours (`SND_g_hCurrentTheme`, retenu par `SND_fn_vStoreCurrentTheme`, 0x1e3950) joue encore sur le canal (-1, type 0) de l'acteur -1 du type ambiance, il est mis de côté. Sinon, il est oublié. La procédure 753 le relance avec `SND_fn_bGetLastTheme`, par exemple au retour d'un mini-jeu. |

**Ce qu'est un thème.** C'est un événement « jouer » dont la ressource porte la propriété « OnIsTheme »
(SNDHARMONX : musique interactive). Le dorsal l'indique dans `R3SND_EventInfo.bIsTheme`.

### Micros

| Fonction | À préserver |
|---|---|
| `mfn_roGetInstance__14CLinkMicroContFv` (0x1e82d0) | — |
| `mfn_bSetMicroInterface__14…FPC21_tdstAllRetMicroSound` (0x1e9ac0) | Copie 16 des 17 fonctions : l'entrée 12 (`RetMicroSonoreFILTRE`) n'est **pas** recopiée. Rend faux si on lui passe NULL. |
| `mfn_s32AddMicroInstance__14CLinkMicroContFv` (0x1ea150) | `ms.c`, création d'un micro. L'identifiant vient d'un compteur qui part de 1 : le premier micro reçoit 2. Les rappels de micro reçoivent cet identifiant. |
| `mfn_bRemoveMicroInstance__14CLinkMicroContFl` (0x1e9bb0) | — |
| `fs_roGetInst__Q24usnd13CMicroManagerFv` (0x231c60) | — |
| `fs_vSetPanOn__Q24usnd13CMicroManagerFb` (0x1e29b0) | `SND_fn_vSetPan` (cinématiques). Panoramique actif au départ (données+0x1b804). |

### Événements, données et banques

| Fonction | Appelants | À préserver |
|---|---|---|
| `fs_roGetInst__Q24usnd12CIdObjPtrMgrFv` (0x227480), `f_poGetIdObj__…FRCQ24usnd5CUUID` (0x227040) | `SND_fn_pstGetBlockEventFromId`, appelée au chargement du fixe et du niveau (identifiants des emplacements remplacés par des adresses) et par les sons du menu | Rend NULL si l'identifiant est inconnu ; dans ce cas, `GAM_g_bAmbianceSoundActive` est faux. Un même identifiant donne toujours la même adresse, que le jeu garde d'un niveau à l'autre. |
| `SND_fn_iInitSound` (0x1db640) | `gam_firstinit.c` | Ne s'exécute qu'une fois. Sortie 44,1 kHz, stéréo, 16 bits. Atténuation par défaut 8 et 64, que l'original relit dans `dll\SND_CPA.INI` (`[Options]`, `SXD_DIST_SATUR`, `SXD_DIST_BACK`). Met `SND_g_bSoundInitialized` à 1 et rend 3. |
| `fs_vDesInit__Q24usnd12CL2PCCoreMgrFv` | `SND_fn_iDesInitSound` | Arrêt du moteur. |
| `fs_vUpdate__Q24usnd12CL2PCCoreMgrFv` | Pause et reprise | Applique tout de suite les changements. |
| `SND_fn_vSynchroSound` (0x1e2a80) | Début de `fn_vEngine` (une fois par image, pause comprise), démo, arrêt général | Verrou essayé sans attente : s'il est occupé, l'image est sautée. Ordre : lectures différées, micros, acteurs, sémaphores, jingles, puis le moteur. |
| `SND_fn_vSetSoftDirectory` (0x1e1380) | Initialisation | **Vide** dans l'original. |
| `SND_fn_bAddDataDirectory` (0x1e1760) | `fn_vInitSoundDirectories` : option de chemin ou dossier courant, puis `<données>BIN\World\Sound\` | — |
| `SND_fn_vPurgeDataDirectory` (0x1e13c0) | Changement du chemin des données par un script | Vide la liste, puis remet « . ». |
| `SND_fn_bInitDataLoadSnd` (0x1dfee0) | Chargements (« Rayman3 ») | — |
| `SND_fn_bLoadBank` (0x1de750) | Chargement de la famille, de l'acteur, de la transition, du niveau ; procédure d'IA 781 | Le résultat est ignoré partout. |
| `SND_fn_vFinishLoad` (0x1db930) | Fin des banques : « fixe », transition, « GAME » | — |
| `SND_fn_bUnloadBank` (0x1de650) | Déchargements ; procédure d'IA 782 | Vide les caches et **oublie le thème** (`SND_fn_vClearLastTheme`). |
| `fv_FlushCache…CIdObjLoader` (0x21e950), `f_vClearIndex…` (0x21c020) | `SND_fn_bDesInitDataLoadSnd` | — |

### Divers

| Fonction | À préserver |
|---|---|
| `SND_fn_vSetDopplerFactorSound`, `SND_fn_vSetStereoSound`, `SND_fn_vSetMusicFadeOut` | **Vides** dans le portage Mac. Le réglage stéréo du menu (`menu2d.c`) et les fonctions d'IA 243 à 263 sont donc sans effet sur le son, comme dans l'original. |
| `usnd_vLockSTL` / `usnd_vUnlockSTL` (0x1e2530 / 0x1e24d0) | Verrou réentrant, créé au premier appel. Le fil de transition le prend autour de la suspension du fil principal (`engine_v11.c`). |

## Sens inverse : rappels qu'usnd appelle dans le jeu

### Objets sonores

`_tdstAllRetObjectSound`, 15 pointeurs, `GAM_g_a_stObjectSoundCallbacks` : 4 jeux, fonctions de `src/ai_engine/soundobj.c`
et `game.c`. L'identifiant `lObject` est le superobjet rangé dans un `ubiS32`.

| # | Rappel (jeu 0) | Rôle |
|---|---|---|
| 0 à 2 | `fn_s32ObjectTypeAnimationX`, `Y`, `Z` | Position de l'objet, en 16.16 |
| 3 à 5 | `…VX`, `VY`, `VZ` | Vitesse, en 16.16 |
| 6 | `fn_u8RetObjectReverbNull` (pas en C) | Réverbération |
| 7 | `fn_s32ObjectTypeAnimationExtraCoef(lObject, uRefEvt, *vitesse, *b, *c)` | Vitesse du perso (16.16, >> 7) ; rend 1.0 |
| 8 | `fn_s32ObjectTypeAnimationSwitch(lObject, lSwitch)` | **Matériau sonore** du sol, du mur ou du plafond touché, pour le commutateur 1 : choix du bruit de pas selon la surface |
| 9 | `fn_bObjectTypeAnimationLink(lObject, lMicro)` | Audible depuis le micro : perso principal, même secteur, ou secteur en interaction sonore avec un volume non nul |
| 10 | `fn_bObjectTypeAnimationPosition(lObject, lAutre, *v)` | Position. Celle de l'objet du canal s'il y en a un |
| 11 | `fn_bObjectTypeAnimationVelocity` | Vitesse |
| 12 | `fn_bObjectTypeAnimationLinkBis(lObject, lAutre, lMicro)` | Appelle le rappel 9 ; c'est par lui qu'usnd teste l'audibilité (0x1e5b30) |
| 13 | `fn_bObjectTypeAnimationRollOff` | Atténuation propre à l'objet |
| 14 | `fn_bObjectType…Info(lObject, lParam, sz, taille)` | Texte de mise au point |

Remarques sur ces quatre jeux :
- les jeux 2 et 3 (musique, ambiance) n'ont pas de position : `fn_bObjectPositionNull` ;
- en natif, les entrées « pas en C » sont nulles (globales générées) ; la colle n'appelle jamais un rappel nul ;
- l'original remplace un jeu incomplet par l'objet fantôme, ce qui revient au même pour la musique et l'ambiance.

### Micros

`_tdstAllRetMicroSound`, 17 pointeurs, `fn_vInitMicrosFunction` dans `src/ai_engine/ms.c` :

| # | Rappel | Rôle |
|---|---|---|
| 0 à 11 | `fn_rGetMicroCoordinateX`… | Position, vitesse, normale et tangente, en 16.16 |
| 12 | `RetMicroSonoreFILTRE` | Filtre ; non recopié par l'original |
| 13 à 16 | `fn_bGetMicroPosition`, `Velocity`, `Normal`, `Tangent` (lMicro, *v) | Les mêmes valeurs, en vecteurs |

### `mfn_bSoundPlaying` (0x1eaa00) : sémantique établie

Chaque canal a un objet usnd (`CActorResObj`, +0x0c) dont le contexte (`CActorProgramContext`, +172) tient les objets
courants. Méthode 9 : `fv_bAreThereRunningObjs` (l'objet courant le plus récent n'est pas résident). Méthode 5 :
`fv_uiGetAllRunningObjs(NULL, 0)`. Le parcours va du premier acteur jusqu'à l'acteur −1, exclu, et rend vrai au
premier canal qui a un son en cours ; sinon, il ne regarde que le premier canal de l'acteur −1 : au moins 2 objets
courants (l'objet d'un canal sans objet est le Themeactor, avec le gestionnaire de thème résident). Les acteurs sont
insérés en tête : l'acteur −1, créé avec le type, est le dernier. Même code sur PC (méthodes 7 et 3, `setnbe`).
Écarts : l'original crée un type d'acteur 0 interne (`mfn_bInitActorResData`) et numérote les types du jeu à partir
de 1 (Voice=1, Sound=2, Amb=3), contre 0 dans la colle (sans effet tant que tout passe par les globales) ; un acteur
d'objet sans son est détruit à la synchronisation (`mfn_bSynchroniseActorInstance`), la colle le garde.

### Marqueurs (sens usnd vers le jeu)

- Emplacement de marqueur : 40 octets dans les données, soit un nom de 32 octets, un pointeur vers un tampon et une
  taille. `CMusicMarkerNotifTarget::fv_vVarChanged` (0x1e6ab0), appelé quand `sMarker` du Themeactor change : pour
  les emplacements 0 à n−2, si le nom de l'emplacement est un préfixe du marqueur (`strnicmp` de la MSL, sans
  casse, sur la longueur du nom ; nom vide : toujours), son tampon est vidé puis reçoit le marqueur (`strncpy`,
  taille − 1) ; le dernier emplacement reçoit toujours le dernier marqueur. Appelé à chaque affectation de `sMarker`,
  même valeur comprise (`CStringVar` ne compare pas).
- En natif (2026-12-11) : `AI_tdstMusicMarkerSlot` = `szName[0x20]`, `szMarker` (+0x20), `lSize` (+0x24) ; 48
  octets en natif. Le chargeur copie `szName` comme une chaîne (tables régénérées). Le dorsal SDL 3 rend chaque
  repère d'une partie du thème audible en `R3SND_MARKER_MUSIC` avec son étiquette (`szLabel`) ; hors thème, les
  lettres sont des `R3SND_MARKER_PHONEME` et le reste des `R3SND_MARKER_OTHER`. `r3snd_vPollMarkers`
  (`port/glue/snd.c`) les passe à `r3snd_vMusicMarkerChanged`, réécriture de 0x1e6ab0. Écarts voulus : aucun
  emplacement (n ≤ 0) ou tampon nul : rien n'est écrit (l'original écrirait hors du tableau). Trace :
  `R3_TRACE_MARKERS=1`. Exemple Menu_00 : emplacements « MBack », « MFore » et un dernier sans nom ; les `MbackNNN`
  remplissent le 1 et le 3.

- `SND_g_cLastMarker` : dernier phonème de la voix en cours. `fn_vPlayNewLipsSynchro` (`lips_v7.c`) le lit pour
  **synchroniser les lèvres**. La procédure de son « lèvres » le remet à 42 (aucun) avant chaque réplique.
- Emplacements de marqueurs musicaux (`SND_fn_p_stSetMusicMarkerSlots`, tampon `szMarker` en +0x20) : la fonction
  d'IA 0x38460 les lit, la procédure 812 vide un tampon.
- Le dorsal les fournit par `R3SND_PollMarker`. La colle les range à la synchronisation.

### Fin de son

- Le dernier paramètre des requêtes, `PFl_v`, reçoit la poignée quand le son finit ou qu'on l'arrête.
- Tous les appelants actuels passent NULL. La colle le gère quand même.

## Comportements à préserver (les plus visibles)

1. **Fin des sons attendue par la logique.** L'IA (fonctions 425 à 429 et 0x38460, condition « type en cours »),
   les sémaphores et les jingles attendent la fin des sons.
   - Les états suivent les valeurs d'usnd : 0 en cours, 2 arrêté, 3 inconnu.
   - Seuls comptent les canaux d'événements de type 0.
   - Une pause ne fait pas finir le son.
2. **Sons synchronisés aux animations.**
   - `events.c` passe par les sémaphores.
   - Le canal est l'objet du canal d'animation : un son par (objet du canal, type d'événement), plusieurs sons à
     la fois possibles sur un canal.
   - Le commutateur 1 choisit le matériau du sol.
3. **Lignes de volume.**
   - 0 à 127, converties en dB par la table du jeu ; relues telles que demandées.
   - Musique réduite de moitié pendant un jingle.
   - Valeurs par défaut prises dans les options.
4. **Pauses imbriquées** (menu, perte du focus) et **arrêt général** au changement de niveau. Les sons d'un
   objet s'arrêtent avec lui (`SND_fn_vKillObjectSound2`).
5. **Thème musical** mis de côté puis relancé (procédures 752 et 753). Il est oublié au déchargement d'une banque.
6. **3D.**
   - Position et vitesse des objets et des micros par les rappels.
   - Objet inaudible hors des secteurs en interaction sonore.
   - Atténuation 8 → 64 par défaut.
   - Panoramique coupé et rétabli par les cinématiques.
7. **Lèvres** par les phonèmes. **Menus** : sons sans objet sur le type menu.
8. **Comportements vides du portage Mac**, gardés vides : Doppler, stéréo, fondu de la musique, volume d'un
   événement.

## Dorsal null : choix

**Règle.** Une voix est « en cours » jusqu'à la mise à jour suivante du dorsal, `R3SND_Update`. Elle est donc finie
au début de l'image suivante, puisque `SND_fn_vSynchroSound` l'appelle au début de `fn_vEngine`.

**Pourquoi « en cours jusqu'à l'arrêt » ne convient pas.** L'IA, les cinématiques et les jingles attendent la fin
d'un son. Avec cette règle, ils resteraient bloqués : réplique jamais terminée, musique réduite pour toujours,
sémaphore plein qui refuse tout bruitage suivant.

**Pourquoi pas non plus « durée nulle »** (fini dès la requête). Un test fait dans la même image que la requête
(poignée courante, puis état) verrait le son déjà fini. Avec usnd, au contraire, la lecture est différée à la
synchronisation suivante et elle est « en cours » dès la requête.

**Conséquences de la règle retenue :**
- un test fait juste après la requête réussit ;
- l'image suivante, le son est fini ;
- une boucle relancée par l'IA « si le son ne joue plus » est relancée une fois par image, ce qui est sans
  effet audible ;
- une voix en pause n'avance pas.

**Variables d'environnement du dorsal :**
- `R3_SOUND_NULL_MS=n` donne à chaque voix n ms de temps joué, pour éprouver les attentes ;
- `R3_SOUND_STATS=1` affiche les comptes à l'arrêt.

**Ce que le dorsal null déclare :**
- tous les événements sont « jouer », sans sémaphore, et leur ressource est leur identifiant. Le jeu reçoit des
  événements bien formés et toute la mécanique de la colle sert ;
- aucun besoin de 3D ni de marqueurs. La colle n'appelle donc pas les rappels des objets, ce qui compte en 64 bits
  (voir ci-dessous). Les lèvres ne bougent pas.

## Portage 64 bits : points ouverts (hors de port/)

- **`SND_tduRefEvt` tient sur 32 bits** (`ubiU32`), mais c'est un pointeur. Les données le rangent dans des
  emplacements de 4 octets :
  - union `ulId` / `p_stBlockEvent` de `PLD_tduSoundEventSlot`, écrite par `pld_load.c` et `pld_fix.c` : un
    pointeur de 8 octets y déborde ;
  - valeurs de l'IA (`lValue`) et `SND_g_hCurrentTheme`.

  La colle accepte une référence réduite à ses 32 bits bas (`r3snd_p_stEventFromRef`). En revanche,
  `SND_fn_bIsSoundPlaying` (`src/snd/snd.c`) convertissait la référence en pointeur et la déréférençait : plantage en
  natif. **Corrigé le 2026-12-11** (commit c1bf221) : sous `R3_NATIVE`, snd.c retrouve l'événement par
  `R3_SND_pstEventFromRef(uintptr_t)` de la colle, et la condition « ce son joue-t-il ? » reçoit la référence en
  pointeur ; assembleur PowerPC inchangé.
- **Signatures discordantes entre fichiers.** `uEvent` est déclaré `ubiS32` dans `cine.h` et `gam_dynhie.c`, mais
  `void *` ailleurs ; `lObject` est `HIE_tdstSuperObject *` dans `events.c`. Sous l'ABI arm64, les 32 bits hauts
  d'un `int` passé à la place d'un pointeur sont indéfinis : la colle ne se fie qu'aux 32 bits bas des deux.
- **Objets sonores** : ils passent désormais sur des entiers de la taille d'un pointeur (`R3_intptr_t`) dans tous
  les appelants et rappels du jeu. La 3D du dorsal SDL3 est active par défaut et a été vérifiée dans Intro_10.

## Écarts et incertitudes

- **Usage de la colle :**
  - lecture immédiate et non différée (`PostponedPlay`) ;
  - un canal peut porter plusieurs sons. L'original le permet aussi : liste des poignées en +80 du canal. Mais on
    ne sait pas si un nouveau son coupe le précédent sur le même canal (`mfn_bPlay`, 0x1e4aa0, non lu en entier).
- **Événement d'arrêt (type 1)** : la colle rend 1 si le canal existe. L'original rend le résultat de
  `CExtraEventActor::mfn_bExecute`.
- **Priorité des requêtes** : transmise au dorsal, toujours 0 dans le jeu. La gestion des voix (vol de voix) reste
  à reprendre d'usnd si un dorsal réel en a besoin.
- **Sémaphores** : la condition exacte de libération dans `CSoundSemaphore::f_vSynchro` (0x1ee180) n'a pas été
  lue. On a pris « état de la poignée ≠ en cours ».
- **Fonction de fin** : la colle l'appelle aussi à l'arrêt. On ne sait pas si l'original le fait, et aucun appelant
  ne s'en sert.
- **`fn_vInitDefaultValuesForSoundVolumes`** : la question « nomu » de CMacGame est remplacée par le réglage
  « NoMusic ».
- **`SND_fn_vScanActor`** : la colle garde les acteurs et libère les canaux vides. Une poignée arrêtée reste donc à
  l'état 2 après un arrêt général.
- **Choix du micro le plus proche** (`SND_g_iNearestMicro`) : la colle prend le premier micro comme auditeur du
  lien d'audibilité. Le dorsal reçoit tous les micros.

### Micros (portage natif, 2026-12-11)

Un seul micro en pratique, celui de la caméra. Audibilité : rappel 12 (`LinkBis`) vrai depuis l'un des micros, ou aucun
micro (0x1e5b30). Atténuation : rappel 13, celle du MSSound du perso, sinon 8, 64 et `int2dB(0)` ; usnd en fait un
`CRolloffParam(saturation, fond, int2dB(drapeau))`, et `f_fGetVolumeFromDistance` (0x235160) interpole dans l'échelle
0..127 de `SND_g_a_xIntToDecibel`. Plusieurs micros : volume maximal, panoramique pondéré (0x231a30).
