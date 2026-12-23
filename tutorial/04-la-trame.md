# Leçon 4 — La trame du moteur et les traces R3_*

*[English version](en/04-la-trame.md)*

## Objectif

Savoir ce qui se passe dans une trame du moteur et dans quel ordre, où la colle du portage peut observer le jeu
sans le changer, et poser une trace à toi, activée par une variable d'environnement.

## Lire

* `src/main/main.c` : `fn_v_EngMain_MainLoop` (adresse `0x17a6a0`), puis `fn_vOneTrame` (`0x15e950`). Deux
  pages en tout.
* `port/win32_window.c` : `PeekMessageA`, quinze lignes : le jeu croit pomper des messages Windows.
* `port/glue/r3_glue.c` : `R3GLUE_vSyncHostState`, et la fonction qui la précède, `r3glue_vDebugLevel`
  (`R3_LEVEL`).
* `src/gam/gam_engine_struct.h` : les premiers champs de `tdstEngineStructure` (`eEngineMode`,
  `ulTrameNumber`, `szLevelName`). La structure entière est `GAM_g_stEngineStructure`.

## La boucle et la trame

`fn_v_EngMain_MainLoop` tourne jusqu'à la fin du jeu. Pour chaque **étape** (un niveau chargé), elle fait une
initialisation (`fn_vChooseTheGoodInit`), puis, tant que l'étape n'est pas finie :

1. `MAIN_fn_vTreatWindowsMessages` : le jeu pompe ses messages. En natif, cela finit dans `PeekMessageA`, qui
   pompe les événements de l'hôte (SDL) puis appelle **`R3GLUE_vSyncHostState`** ;
2. si le moteur n'est pas en pause, **`fn_vOneTrame`**.

`fn_vOneTrame`, dans l'ordre :

| étape | appel | rôle |
|---|---|---|
| moteur | `GAM_g_p_fnEngineLoop(0)` | pointeur vers `fn_vEngine` en jeu : IA, mécanique, collisions, caméras |
| ordres de l'IA | `AI_vBatchProccessOrder` | les ordres différés de l'IA |
| échange | `GLD_bFlipDeviceWithSynchro` | présente l'image **précédente** (`Present` de Direct3D) |
| horloge | `fn_vActualizeEngineClock` | `ulTrameNumber++`, durée de la trame |
| affichage | `GAM_g_p_fnDisplayLoop(viewport)` | une fois par fenêtre de joueur |
| superposés | `fn_vDisplayFix` | ce qui s'affiche par-dessus (interface) |
| entrées | `GAM_g_p_fnReadInputLoop` | lecture des entrées pour la trame suivante |
| attente | `Sleep` | le reste de la durée minimale, si `FrameRateLimit` est réglé |

Deux conséquences à retenir. Les **entrées** sont lues en fin de trame : une touche agit à la trame suivante.
Et `R3GLUE_vSyncHostState` tourne **entre deux trames**, hors du moteur : c'est l'endroit où la colle peut lire
l'état du jeu, et même demander un changement de niveau comme le ferait un script, sans toucher `src/`. C'est ce
que fait `R3_LEVEL` : après 200 trames du premier niveau en jeu, `r3glue_vDebugLevel` appelle
`GAM_fn_vAskToChangeLevel` une fois.

Le numéro de trame, `ulTrameNumber`, repart de 0 à chaque chargement de niveau (`fn_vInitDeadLoop`,
`src/gam/gam_level.c`), et s'incrémente dans `fn_vActualizeEngineClock` (`src/ai_engine/clock_v7.c`).

## Lancer

Les traces de mise au point existantes vivent dans `port/glue/` et ne s'allument que par une variable :

```
grep -rhoE 'getenv\("R3_[A-Z_0-9]*"\)' port src | sort -u | wc -l
```

```
      82
```

Quatre-vingt-deux variables. Celle de cette leçon : `R3_DEBUG_WHERE=perso,…` (`port/glue/r3_hudtrace.c`) écrit la
position des persos nommés toutes les 100 trames. Le perso du joueur s'appelle `Rayman`.

## Modifier

Ajoute ta trace à la fin de `R3GLUE_vSyncHostState` (`port/glue/r3_glue.c`) :

```c
    {   /* tutoriel, leçon 04 : une ligne toutes les 300 trames */
        static ubiU32 ulLast = 0xffffffffu;
        ubiU32 ulT = GAM_g_stEngineStructure.ulTrameNumber;
        if (getenv("R3_TUTO_TRAME") && ulT != ulLast && ulT % 300 == 0) {
            ulLast = ulT;
            printf("[tuto] trame %u niveau %s mode %u\n", (unsigned)ulT, GAM_g_stEngineStructure.szLevelName,
                   (unsigned)GAM_g_stEngineStructure.eEngineMode);
        }
    }
```

Trois choix dans ces huit lignes :

* **la variable d'environnement** : sans elle, rien ne change dans un lancement ordinaire ; c'est la règle de
  toutes les traces `R3_*` ;
* **`ulLast`** : `R3GLUE_vSyncHostState` est appelée à chaque pompage, donc éventuellement plusieurs fois par
  trame ; sans ce garde, une trame multiple de 300 s'écrirait plusieurs fois ;
* **la colle et pas `src/`** : la trace lit l'état du jeu de l'extérieur. Le banc ne compile pas `port/`, il ne
  peut pas être touché.

`getenv` et `printf` sont déjà déclarés dans ce fichier. Reconstruis et lance 60 secondes, en demandant le
deuxième niveau du jeu, `Intro_15` :

```
tools/native/build.sh $T/build
R3_NATIVE_OUT=$T/build R3_USER_DIR=$T/user tools/native/run.sh 60 $T/l04.log \
    R3_NO_VIDEO=1 R3_TUTO_TRAME=1 R3_LEVEL=Intro_15 R3_DEBUG_WHERE=Rayman
head -17 $T/l04.log
```

## Vérifier

```
stopped after 60 s
[vulkan] Apple M3 (API 1.1.357), offscreen
[tuto] trame 0 niveau  mode 1
[loader] big-endian (Mac) data (byte order detected on fix)
[pack] replacement textures: none
level checksum doesn't match with fix checksum !!!
[hud] t100 where Rayman (16.81 131.12 -2.91)
[R3_LEVEL] menumap -> Intro_15 (frame 200)
level checksum doesn't match with fix checksum !!!
[hud] t100 where Rayman (-97.59 75.09 -7.97)
[hud] t200 where Rayman (-97.59 75.09 -7.97)
[hud] t300 where Rayman (-97.59 75.09 -7.97)
[tuto] trame 300 niveau Intro_15 mode 9
[hud] t400 where Rayman (-97.59 75.09 -7.97)
[hud] t500 where Rayman (-97.59 75.09 -7.97)
[hud] t600 where Rayman (-97.59 75.09 -7.97)
[tuto] trame 600 niveau Intro_15 mode 9
[hud] t700 where Rayman (-97.59 75.09 -7.97)
```

Lis-le ligne par ligne, c'est toute la leçon :

* `[tuto] trame 0 niveau  mode 1` : ta trace tourne **avant** le premier chargement. Le nom de niveau est vide,
  le mode vaut 1. La colle voit le jeu dès le premier pompage ;
* `[hud] t100 where Rayman (16.81 …)` : dans `menumap`, l'écran-titre, il existe un perso `Rayman` ;
* `[R3_LEVEL] menumap -> Intro_15 (frame 200)` : la demande de changement de niveau, à la trame 200 ;
* le second `level checksum…` : le chargement d'`Intro_15` (le même bug de l'original que la leçon 0) ;
* `[hud] t100` **de nouveau** : le compteur de trames est reparti de 0 au chargement ;
* `[tuto] trame 300 … mode 9`, puis toutes les 300 trames : en jeu, le mode vaut 9.

Ce 9 est une bonne occasion de te méfier des noms. `src/main/main.c` l'a longtemps appelé « changement de
niveau », un rôle supposé ; il s'y appelle aujourd'hui `MAIN_C_ucEngineModePlaying`. Ta trace confirme la
correction : c'est la valeur pendant tout le jeu (le changement de niveau, c'est 5). Le code est vérifié ; les noms, eux, sont parfois des hypothèses (leçon 2).

Plus loin dans le journal, sans aucune entrée, Rayman bouge une fois (`t1700 where Rayman (-95.90 56.43 -9.09)`) :
le début d'`Intro_15` est une cinématique qui le déplace. Pour le piloter, il faut des entrées (leçon 8).

## Défaire

```
git checkout -- port/glue/r3_glue.c
git status --short
tools/native/build.sh $T/build
```

La reconstruction n'est pas facultative. Sans elle, `$T/build/r3` garde ta trace, et la prochaine leçon qui
lance le jeu tourne sur un exécutable qui ne correspond à aucun fichier du dépôt. Comme ta trace dépend de
`R3_TUTO_TRAME`, tu ne le verrais même pas.
