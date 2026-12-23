# Fonctions sans capture en jeu : pourquoi, et comment les atteindre

*[English version](en/couverture_captures.md)*

Analyse du 2026-12-08 (`tools/uncaptured.py`, `tools/ai_usage.py`). Au moment de l'analyse : **3 154 copies
d'origine recompilées, 1 906 capturées en jeu au moins une fois, 1 248 jamais capturées**. Pour chaque fonction
sans capture, on cherche par quels chemins le jeu peut l'appeler.

## Méthode

- **Graphe d'appels** du fragment Mac (appels directs `bl`), à partir des racines du programme : tous les pointeurs
  vers le code rangés dans les données (point d'entrée, tables de pilotes, rappels…), **sauf** les tables de l'IA.
- **Tables de l'IA** (procédures, fonctions, conditions, méta-actions, mots-clés : 1 893 entrées,
  `build/ai_idmap.json`) : une fonction de ces tables n'est appelée que si un arbre de comportement d'un niveau
  utilise son identifiant.
- **Usage dans les données** (`tools/ai_usage.py`) : les arbres de comportement sont repérés dans les fichiers
  `.lvl` (nœuds de 8 octets, profondeurs cohérentes, fin d'arbre `00000000 0000 00 08`) et leurs identifiants
  comptés niveau par niveau (`build/ai_usage.json`). **Fiabilité vérifiée** : sur 231 fonctions de l'IA capturées
  en jeu, 228 sont retrouvées dans les données (les 3 autres sont des méta-actions, rangées autrement).
- **Mac et PC identiques** : le même repérage sur les données PC (build de février 2003, petit-boutien) donne
  exactement les mêmes 647 identifiants, niveau par niveau.

## Bilan

| Catégorie | Fonctions | Ce que cela veut dire | Capturable ? |
|---|---|---|---|
| IA absente des données | 402 | appelées seulement par des fonctions de l'IA qu'**aucun** niveau n'utilise (ni Mac ni PC) | **non** : code mort dans ce jeu |
| Moteur | 616 | appelées par le moteur lui-même (menus, chargement, affichage, entrées, effets…) | oui, selon les actions (ci-dessous) |
| IA commune | 146 | fonctions de l'IA utilisées par `fix.lvl` (Rayman, menus, caméra : tout le jeu), mais dans des situations rares | oui, situations à provoquer |
| IA de niveau | 84 | utilisées seulement dans certains niveaux : 57 dans de nombreux niveaux (situations rares), **27 dans 1 à 3 niveaux** | oui, en jouant ces niveaux |

Les 402 fonctions « absentes des données » restent du code d'origine (procédures de la version PS2 ou GameCube,
liens réseau, caméra par l'IA, textes, carte mémoire…). Le code de référence les garde, vérifiées au banc
aléatoire et relues ; aucune capture ne pourra les vérifier sur état réel.

## Les 27 fonctions propres à 1 à 3 niveaux

| Niveau | Fonctions |
|---|---|
| `crush` | `fn_p_stCreateTextWithFormat` |
| `fact_40` | `ANI_fn_vFreeze`, `ANI_fn_vUnFreeze`, `fn_p_stFreezeAnim` |
| `knaar_70` | `fn_p_stSortArray` |
| `lept_15` | `fn_p_stSetCheapCharacterRefObj` |
| `menumap` | démo automatique : `DEMO_fn_vAskToLoadDemo`, `DEMO_fn_vPrepareForRead`, `DEMO_fn_vSetMapToLoadWhenDemoFinished`, `DEMO_fn_vSetTestInputDuringDemo`, `GAM_fn_vGetRandomMapAndDemoName`, `fn_p_stPlayAutoDemo` |
| `moor_00`, `moor_60`, `wood_10` | `fn_p_stHierarchySon` |
| `mount_4x`, `staff` | `fn_p_stBatchSynchroPersoWithPerso` |
| `sea_10` | `fn_p_st_SinusEffect_GetPosition` |
| `staff`, `tower_30` | `fn_p_stComputeXor` |
| `swamp_50` | `fn_p_stPortalActivationProcedure` |
| `swamp_81`, `wood_11` (et `fact_40`) | `ANI_fn_vFreeze`, `ANI_fn_vUnFreeze`, `fn_p_stFreezeAnim` |
| `ten_map` | `fn_p_stChangeTextDefaultColor`, `fn_p_stCreateTextWithFormat`, `fn_p_stFunctTurnToPosition` |
| `tower_40` | `fn_lAddColor`, `fn_p_stCode4VecteurPointAxe`, `fn_p_stColorFunction`, `fn_p_stComparisonOfObjectsCondition`, `fn_p_stFogProcedure`, `fn_vConvertParamToColor` |
| `wood_10`, `wood_19` | `GAM_fn_bIsCharacterActive`, `fn_p_stIsPersoActive` |

Couverture gloutonne des 84 fonctions « de niveau » : `moor_60` (56), puis `menumap` (6), `tower_40` (6),
`swamp_81` (4), `ten_map` (3), `wood_19` (2), `staff` (2), `sk8_00`, `lept_15`, `knaar_70`, `swamp_50`, `sea_10`
(1 chacun). Mais les 57 fonctions répandues ne s'exécutent que dans des situations précises : jouer le niveau ne
suffit pas forcément.

## Les 616 fonctions du moteur, par thème (d'après leur nom)

| Thème | Nb | Action en jeu qui devrait les appeler |
|---|---|---|
| initialisation, fin, libération | 100 | changer de niveau, quitter le jeu (la capture doit rester armée jusqu'à la sortie) |
| particules et effets (AGO, eau, ombres, brouillard) | 67 | niveaux avec pluie, feuilles, feu, eau, éclairs, bulles |
| affichage | 63 | variés ; beaucoup de dessin GLI passe par Direct3D |
| animation et géométrie | 55 | morphing, objets déformés, niveaux variés |
| menu 2D et options | 51 | pages d'options, redéfinition des touches, photo (capture d'écran), bonus, récapitulatif |
| sauvegarde et chargement | 40 | sauvegarder, charger, effacer une sauvegarde ; captures d'écran (BMP, JPG) |
| entrées | 31 | **souris**, **manette avec retour de force**, rebrancher une manette |
| son | 30 | micros (sons positionnés) |
| collision et mécanique | 26 | escalade, accrochage, plates-formes, obstacles particuliers |
| erreurs et débogage | 10 | chemins d'erreur (fichier absent, CD absent) : rarement atteints |
| multijoueur et écrans | 9 | écran partagé (si le jeu le propose dans un mode bonus) |
| caméra | 8 | cinématiques de caméra particulières |
| démo | 5 | laisser tourner la démo automatique |
| vidéo | 1 | perte du focus pendant une vidéo |
| autres | 120 | à examiner au cas par cas |

## Pour la prochaine capture

1. Viser seulement les 846 fonctions capturables (moteur, IA commune, IA de niveau), pas les 402 mortes.
2. Dans le jeu :
   - laisser tourner la **démo automatique** sur l'écran titre ;
   - parcourir **toutes les pages du menu** : options, volumes, redéfinition des touches, sauvegarde, chargement,
     effacement, photo, bonus ;
   - utiliser la **souris** et une **manette avec retour de force** si possible ;
   - jouer **moor_60, tower_40, swamp_81, ten_map, wood_19**, puis `staff`, `lept_15`, `knaar_70`, `swamp_50`,
     `sea_10`, `sk8_00`, `crush` ;
   - provoquer des situations rares : morts variées, escalade, accrochage, chutes, ennemis particuliers ;
   - **quitter le jeu** par le menu à la fin, capture armée (fonctions de libération).
3. Le « clavier mort » du mode fenêtre revient après ~700 instantanés : relancer en visant les fonctions restantes.

Les listes complètes, fonction par fonction : `build/uncaptured.json` (catégorie, niveaux).

## Par identifiant de l'IA (et non par fonction)

Une même fonction C traite souvent des dizaines de procédures ou de fonctions de l'IA (gros `switch` sur
l'identifiant). La capture n'en garde que 2 instantanés par fonction (`RPPC_SNAPSHOT_MAX=2`) : une fonction peut donc
être « capturée » sans que la plupart de ses cas aient été exécutés. En lisant l'identifiant du nœud en cours dans
chaque instantané d'une fonction des tables (`build/ai_ids_seen.json`) : **sur 647 identifiants utilisés par les
niveaux, 253 ont été vus exécutés, 394 jamais** (222 procédures, 110 fonctions, 46 conditions, 16 mots-clés).

Premier monde où chacun de ces 394 identifiants apparaît dans les arbres de comportement :

| Premier monde | Identifiants | Niveaux qui en utilisent le plus |
|---|---|---|
| 1 | 182 | intro_15, intro_20, intro_17, sk8_00, menu_00 |
| 2 | 60 | wood_10, wood_19, wood_11 |
| 3 | 15 | swamp_83, swamp_81, swamp_60 |
| 4 | 10 | moor_60, moor_19 |
| 5 | 13 | knaar_60, knaar_20, knaar_45 |
| 7 | 13 | mount_4x, sea_10, mount_50 |
| 8 | 1 | fact_34, fact_55, fact_50 |
| 9 | 18 | tower_40, lept_15, tower_30 |
| tout le jeu (`fix.lvl` seul) | 60 | — |
| bonus et menus seulement | 22 | ten_map, ship_map, crush, commando |

Conclusion : la principale limite vient de la capture (2 instantanés par fonction), pas de la progression : même le
monde 1, déjà joué, garde 182 identifiants jamais vus. Une capture qui prend un instantané à chaque **nouvel
identifiant** des fonctions de l'IA en verrait bien davantage dès les premiers niveaux. Ensuite seulement, des
sauvegardes générées aux mondes 3, 4, 5, 7 et 9 (niveaux ci-dessus : `swamp_83`, `moor_60`, `knaar_60`,
`mount_4x`, `tower_40`, `lept_15`) couvriraient les identifiants propres à la suite du jeu.

## Démos enregistrées : code mort dans la version livrée (2026-12-09)

Le système de démos du moteur (`src/demo/`, `fn_vDemoReadCompressedTransform`, `DEMO_fn_vGetACompleteCharacterPosition`,
`DEMO_fn_bUpdateDynamicHierarchy`…) rejoue des entrées et des positions enregistrées, lues dans `Demos\<niveau>\`
(`DEMO_fn_vLoadFromFile`). Ce dossier n'existe ni dans l'installation Mac ni dans la PC. Le seul déclencheur est la
procédure 538 de l'IA (`fn_p_stPlayAutoDemo`, utilisée par `menumap` seulement) : elle tire une démo dans la liste de
la structure du moteur (`ucNumberOfDemos`) et ne fait rien si elle est vide. Ce qui passe à l'écran titre laissé
inactif est une **vidéo**, pas une démo du moteur : la capture v8 (écran titre inactif) n'a déclenché aucune fonction
de démo. Ces fonctions (une vingtaine) ne peuvent être vérifiées qu'au banc aléatoire.
