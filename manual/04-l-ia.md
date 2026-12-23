# 4. L'IA

*[English version](en/04-l-ia.md)*

← [Sommaire](README.md) · précédent : [Les données](03-les-donnees.md) · suivant : [Le monde](05-le-monde.md)

---

## En bref

Presque tout ce qui se passe dans *Rayman 3* est décidé par des **scripts** : Rayman, les ennemis, Murfy, la caméra,
les menus, les déclencheurs de cinématiques. Ces scripts ne sont pas du texte. Les outils d'Ubisoft les ont
compilés en **arbres** de petits nœuds, rangés dans les fichiers de niveau. Le moteur contient un **interprète** qui
parcourt ces arbres à chaque trame et appelle, nœud par nœud, une fonction du moteur.

Chaque personnage a un **modèle** d'IA. Un modèle a des **comportements** ; un comportement est une liste de
**règles**, chacune un arbre. Il y a deux scripts par modèle : l'« intelligence », qui suit le comportement en
cours, et les « réflexes », qui réagissent. Chaque personnage a aussi ses **variables de conception** : les valeurs
que les concepteurs ont déclarées pour lui (un compteur, une cible, une liste de positions).

Les nœuds désignent des **conditions** (« ce son joue-t-il ? »), des **fonctions** qui rendent une valeur (un angle,
une distance), des **procédures** qui agissent (jouer un son, changer de comportement), des **opérateurs**
(« perso.champ », affectation) et des **champs** du moteur (la vitesse d'un personnage, sa position). Ils sont
rangés dans des tables par numéro, et chaque appel passe par un pointeur de fonction.

Cette partie du moteur a été la plus difficile à vérifier. Une condition dont le test est inversé passe très
souvent inaperçue d'un banc qui tire des valeurs au hasard, et ne se révèle qu'en jeu : un dialogue qui ne part
jamais, une caméra figée, des projectiles jamais tirés, le jeu qui se ferme à la première prise d'un rebord.
Plusieurs de ces erreurs de décompilation ont été trouvées en jouant au portage natif, puis prouvées sur des
instantanés de l'original.

## En détail

### Le nœud, l'arbre, le comportement

`src/ai/ai.h` décrit le nœud, `tdstNodeInterpret`, sur 8 octets :

| décalage | champ | rôle |
|---|---|---|
| +0x00 | `lParam` / `pParam` | identifiant, constante, ou référence selon le type |
| +0x04 | `uwNodeToSkip` | nombre de nœuds jusqu'à la fin de l'argument ou de la boucle, mémorisé au premier saut (0 : pas encore calculé) |
| +0x06 | `ucDepth` | profondeur du nœud dans l'arbre |
| +0x07 | `ucType` | type du nœud : indice dans `AI_g_a_fnEvalNode` |

Une fonction ou une procédure reçoit le nœud qui **suit** le sien : son identifiant est le paramètre du nœud
précédent (même fichier). Les types relevés dans la table `AI_g_a_fnEvalNode` :

| `ucType` | nom |
|---|---|
| 0 | mot-clé |
| 1 | condition |
| 2 | opérateur (« perso.champ », « perso.variable »…) |
| 3 | fonction |
| 4 | procédure |
| 5 | méta-action |
| 8 | fin de l'arbre |
| 9 | champ du moteur |
| 10, 11 | référence à une variable de conception (même fonction) |
| 41 | appel de sous-programme (« supposé : dernier type de la table ») |

`docs/plan_capture.md` (« Méthode ») donne la taille des tables relues dans les données du fragment : 42 types de
nœuds, 29 opérateurs, 20 champs (chacun avec une lecture et une écriture), plus les tables des types de champs, des
types de variables de conception et des méta-actions. Les procédures, fonctions, conditions, méta-actions et
mots-clés forment ensemble 1 893 entrées (`docs/couverture_captures.md`, « Méthode »).

Les structures autour du nœud (`src/ai/ai.h`) :

* `tdstComport` : les arbres des règles, un arbre d'« emploi du temps » (`p_stSchedule`, dont le premier nœud sert à
  repartir), le nombre de règles ;
* `tdstIntelligence` : l'emploi du temps et le comportement en cours, le précédent, la **table d'actions**, le
  comportement initial ;
* `tdstScriptAI` : les comportements d'un script et le comportement initial par défaut ;
* `AI_tdstAIModel` : script d'intelligence, script de réflexes, variables de conception, macros (sous-programmes) ;
* `AI_tdstMind` : l'esprit d'un personnage, qui pointe vers son modèle ; `tdstBrain` : le bloc de l'objet moteur qui
  porte l'esprit.

Une entrée de la table d'actions fait 104 octets : huit paramètres (entier, réel ou vecteur), le nœud de l'action, et
le numéro de la règle qui l'a lancée.

### L'interprète

`fn_p_stEvalTree` (`src/ai/ai.c`) répartit l'évaluation d'un nœud vers la table des types ; `fn_p_stEvalCondition`,
`…Operator`, `…Function` et `…Procedure` vont ensuite chercher le pointeur dans leur table par identifiant.
`fn_p_stIntelligenceEvalTreeEngine` (0x74ca0, `src/ai_interp/interp.c`) évalue les nœuds d'un arbre les uns après les
autres jusqu'à une fin : fin d'arbre, arrêt, changement de comportement ou fin d'action. Il gère aussi les
sous-programmes, le parcours des arguments, la table d'actions et les comportements.

Les **ordres** de l'IA qui portent sur d'autres personnages sont mis en file et exécutés une fois par trame par
`AI_vBatchProccessOrder`, juste après la boucle du moteur (chapitre 2).

Les **valeurs** circulent dans `tdstGetSetParam` : une union de valeur et un type (`AI_C_eGetSetType…`). Les types
nommés dans `src/ai/ai.h` vont de l'entier (6) et du réel (8) au vecteur (21), au perso (11), au comportement (34), à
l'événement sonore (33), au graphe (45, « supposé ») ; plusieurs portent la mention « supposé ».

### Où le code de l'IA a été rangé

Le premier module de l'IA (`src/ai`) a été écrit le 2026-12-04 : tables de conditions, fonctions, procédures,
opérateurs, et répartition de l'interprète. La vague 3 (2026-12-07, quatre agents) en a ajouté environ 980 fonctions,
un dossier chacun (`docs/decompilation.md`, « État ») :

| dossier | contenu |
|---|---|
| `src/ai_fn1` | conditions, fonctions, procédures |
| `src/ai_fn2` | procédures, opérateurs, champs |
| `src/ai_interp` | moteur de l'interprète, listes, variables de conception, caméra shooter |
| `src/ai_engine` | côté moteur : ensembles de collision, zones, objets, états, pause, scores, menu 2D, téléportations |

Les vagues suivantes ont fini les gros morceaux (`fn_p_stAffectOperator`, `fn_p_st3DProc`, crédits, sauvegarde,
textes, visée), puis, en natif, les fonctions rencontrées non écrites (chapitre 2 et plus bas).

### Ce que les données utilisent

`tools/ai_usage.py` repère les arbres de comportement dans les `.lvl` (nœuds de 8 octets, profondeurs cohérentes,
fin d'arbre reconnaissable) et compte leurs identifiants niveau par niveau. Fiabilité vérifiée : sur 231 fonctions
de l'IA capturées en jeu, 228 sont retrouvées dans les données ; les trois autres sont des méta-actions, rangées
autrement. Le même relevé sur les données PC donne **exactement les mêmes 647 identifiants**, niveau par niveau
(`docs/couverture_captures.md`, « Méthode »).

Conséquence (même document, « Bilan ») : 402 fonctions ne sont appelées que par des fonctions de l'IA qu'aucun niveau
n'utilise, ni Mac ni PC. Ce sont des restes d'autres versions (PS2 ou GameCube, liens réseau, carte mémoire…) : **du
code mort dans ce jeu**, gardé dans le code de référence, vérifié au banc aléatoire et relu, mais qu'aucune capture
ne pourra vérifier. `docs/bugs_originaux.md` §4 cite des procédures qui évaluent leurs arguments sans rien faire
dans la version Mac 1.0.2 (langue de la version PS2, triche 679, AGO 694 à 696, mode des ombres 407 à 409, carte
mémoire, affichage de segment 708).

Après la mise en route du natif, les 149 pointeurs de fonction restés nuls dans les tables natives ont été
inventoriés : **tous sans effet** — fonctions vides dans l'original, fonctions qu'aucun niveau n'utilise, champ
jamais appelé, ou fin de table déclarée trop grande (`docs/portage_natif.md`, « Risques pour la suite du jeu »).

### Les variables de conception

Chaque modèle déclare ses variables (`tdstDsgVar`, `tdstDsgVarInfo` : décalage dans la mémoire, type, type de
sauvegarde, type d'initialisation). Chaque personnage a trois tampons : valeurs par défaut, valeurs initiales,
valeurs courantes (`tdstDsgMem`, `src/ai/ai.h`). Un tableau en variable de conception est rangé en mots de la taille
d'un pointeur en natif (`AI_tdxDsgVarWord`), un vecteur occupant trois mots, mais avec **ses trois réels contigus au
début** : c'est ainsi que le jeu les lit (`fn_ucGetDsgVarVector`), et le chargeur l'avait d'abord fait autrement
(chapitre 3).

En 64 bits, les tailles changent : `fn_ulSizeOfDsgVar` comptait 4 octets par pointeur, et les décalages
`ulOffsetInDsgMem` sont lus du fichier. Le chargeur natif les recalcule (alignement 8) et réagence les trois tampons
(`docs/portage_natif.md`, vague 18). Les variables pointeurs copiées sur 4 octets par `AI_fn_vInsertDsgVarValue`
(types 13, 15, 20, 22, 23) étaient tronquées (vague 17).

### Les pointeurs dans des mots de 32 bits

L'inventaire du 2026-12-08 compte 226 conversions pointeur ↔ entier dans `src/`, **90 % dans l'IA**
(`docs/portage_natif.md`, « Établi ») : `tdstNodeInterpret.lParam` et `tdstGetSetParam.uParam.lValue` portent des
pointeurs. D'où, en natif :

* le nœud porte une union `lParam` / `pParam` dont la disposition 64 bits diffère de celle du fichier : traduite au
  chargement (`src/ai/ai.h`) ;
* des fonctions qui ne trouvent aucun perso écrivaient un « nul » sur 4 octets dans un pointeur de 8 : la moitié haute
  d'une valeur précédente restait. La macro `AI_M_vSetNullRefParam` (pointeur nul en natif, même code en 32 bits) a
  été posée à 18 endroits, et la nouvelle partie a cessé de planter (`docs/portage_natif.md`, « Premières parties
  jouées ») ;
* la référence d'événement sonore de la condition « ce son joue-t-il ? » (`fn_p_stIsSoundPlaying`, 0x38460) passait
  par un entier de 32 bits : adresse tronquée, puis déréférencée. Elle passe maintenant par un pointeur (même
  section).

### Les erreurs de décompilation révélées en jouant

Toutes ces corrections sont faites **pour toutes les cibles** et vérifiées ; elles ne sont pas des bugs de
l'original. Sauf mention, seule la fonction corrigée change d'assembleur PowerPC (`docs/portage_natif.md`, « Vague
20 » et « Premières parties jouées ») :

| fonction | adresse | ce que faisait le C | effet en jeu | preuve |
|---|---|---|---|---|
| `fn_p_stDotOperator`, `fn_p_stAffectOperator` | 0x6a390, 0x69994, 0x69b20 | erreur « champ introuvable » quand la lecture rendait 1, au lieu de 0 | — | vérifié au banc ; le banc aléatoire ne passait pas par ce chemin |
| `fn_p_st3DProc` | 0x62df4 | rotation transmise à la dynamique quand il y avait un canal, au lieu de quand il n'y en a pas | caméra de l'écran-titre figée | vérifié au banc |
| `fn_p_stCollisionWP` (condition 86) | 0x34d20 | rendait 1 hors du rayon du point de passage au lieu de dedans | caméra figée de côté, dessous du terrain visible (Intro_15) | greffe sur 5 instantanés ; le banc aléatoire n'atteignait la comparaison qu'une fois sur 4 001 |
| `fn_p_st_UserEvent_IsSet` (conditions 43, 44), `fn_p_stMiscCondition` (cas 85) | 0x35a80, 0x36290 | faux quand le rangement **réussissait** au lieu d'échouer | projectiles des cagoulards jamais tirés | greffe à nœuds construits : original 1, ancien C 0 |
| `fn_p_stAffectOperator` | 0x697a0 | toute écriture **réussie** d'un champ devenait une erreur fatale (erreur 34, puis sortie) | jeu fermé à la première prise d'un rebord | greffe sur `snap_v6b` à nœuds construits |
| `fn_p_stMiscFuncOnTypeOfWP`, `fn_p_stMiscProcOnTypeOfWP` | 0x46650, 0x591c0 | premier argument lu comme une liste de types au lieu d'un graphe | ni répliques, ni textes, ni cinématique de fin d'Intro_10 | assembleur inchangé (vue 32 bits identique) |

Le dernier cas n'est une erreur qu'en 64 bits : en 32 bits les deux lectures tombent aux mêmes décalages. Les
événements du vol de Murfy dans Intro_10 sont portés par les **types des nœuds d'un graphe** de 143 nœuds ; le bit 15
(nœud 113) lance la cinématique de fin (même document).

`docs/decompilation.md` liste d'autres conditions inversées trouvées avant le natif, par captures et greffes :
douze à la vague 10 (dont `LNK_fn_p_DoBehaviour`, `fn_p_stWorldMapProc`, `MEC_fn_vClimbObstacleManagement`), deux
dans `fn_p_st3DProc` et `fn_p_st3DFunc` par la capture de moor_60 (`docs/decompilation.md`, « Banc sur états de jeu
réels »).

### Les fonctions qui manquaient

Certaines fonctions de l'IA n'avaient jamais été écrites ; l'interprète sautait leurs arguments sans rien ranger
(`docs/portage_natif.md`, « Premières parties jouées ») :

* **fonctions 268 à 270**, `fn_p_stVectorAndAngle` (0x41be0) : Murfy tremblait pendant le tutoriel d'Intro_15, son
  sens changeant d'une image à l'autre. Écrites, vérifiées au banc (2 504 cas) et par greffe (385 cas identiques,
  couverture 97 %) ;
* **fonction 298**, `fn_p_stComputeRebondVector` (0x42180), rebond d'une vitesse sur une paroi : écrite, vérifiée au
  banc ;
* **fonctions 173 à 180** (`fn_p_stCloserWPInGraph`) et **procédures 680 à 692** (`fn_p_stMultiPlayerProcedure`) :
  écrites et vérifiées, pour la caméra de l'écran-titre ;
* **procédure 70**, signalée « non écrite », est `fn_p_stNoneProcedure` (0x661f0), qui rend le nœud tel quel
  (`git log`, commit `39a727e`).

Les **champs** lus par l'IA ont eux aussi souffert des vues 32 bits : `fn_ucGetFieldSpeed` (0x6be80, champ 2)
lisait la composante Z de la vitesse au décalage 32 bits, et prenait la vitesse X en natif ; le vol plané de Rayman
convergeait vers −0,20 m/s au lieu de −4 m/s. `fn_p_LinkControl` (0x5e620) écrivait un drapeau dans la moitié basse
d'un pointeur. Mesuré après correction : convergence vers −4,0 m/s (même section).

### Confirmé en jouant

Plusieurs de ces corrections étaient notées « à confirmer en jouant ». Le 2026-12-13, sur la version Mac, sont
confirmés : la fin d'Intro_10 avec Murfy piloté jusqu'à l'embranchement, le lum manqué repris au tour suivant,
l'accroche aux rebords, et deux pouvoirs de Rayman (`docs/portage_natif.md`, « Parties jouées »).

### Une entrée que l'IA lisait en vain : le stick droit

L'IA de la caméra lit à chaque image deux actions, `Action_Pad0_AxeZ` et `Action_Pad0_AxeV` : le stick droit d'une
manette. Mais dans la version Mac, `INO_fn_wRealReadJoystick` (0x134c30) ne range que les axes X et Y : ces deux
valeurs restent nulles, et le stick droit ne tourne pas la caméra (`docs/bugs_originaux.md` §1). Sous `R3_NATIVE`,
les axes Z, Rx, Ry et Rz sont rangés aussi, sans changer l'assembleur PowerPC (`docs/portage_natif.md`, « Le jeu
sur Vita »). Les scripts, eux, n'ont pas été touchés : la caméra au stick droit était prévue par les données
(chapitre 10).

### Les erreurs de l'IA

Le module Erm reçoit les erreurs de l'IA ; les messages sont vides dans cette version. Une erreur de numéro inférieur
à 67 appelle le rappel de sortie, puis `exit` : c'est ainsi que l'erreur 34 de `fn_p_stAffectOperator` fermait le jeu
proprement, sans signal (`docs/portage_natif.md`). Le natif écrit `[erm] error N module M …` dans le journal.
L'avertissement ERM 73 de Knaar_70 (« pas dans la liste des objets toujours actifs ») vient des données, pas du
portage : la fonction le signale puis l'efface, sans autre effet, comme l'original (même document, « Risques »).

### Bugs de l'original dans l'IA

Quelques entrées de `docs/bugs_originaux.md` §1 :

* `fn_ucSetFieldValue` (0x744d0) ne contrôle pas l'identifiant de champ : au-delà de 20, il lit d'autres tables ;
* les procédures de vitesse 227 à 231 (`fn_p_SetMechanicSpeedReal`, 0x5fa10) écrivent dans la vitesse **imposée** au
  lieu de la vitesse ajoutée, où écrit leur voisine 221 ;
* `fn_p_stPrepareMorphMT` (0x6ce30) lit les cibles avec l'esprit du **second** personnage ;
* `LNK_fn_p_FollowLinkDirection` (0x922f0) calcule un perso qu'il n'utilise jamais.

### Les noms venus de la version HD

Les données Mac ne nomment ni les comportements ni les états. Les `.lvl` de mise au point de la version HD les
nomment ; reportés sur les décalages Mac, ils couvrent 1 705 modèles d'IA sur 1 729 et 10 719 comportements
(`docs/format_dbg_hd.md`, « En bref »). Les traces natives (`R3_TRACE_CAM`, `R3_OBJ_DUMP`) écrivent des décalages
Mac que l'on nomme avec `build/hd/noms_<zone>.json`. Rien n'est nommé pour les variables de conception, les macros,
les points de passage et les sons.

### Ce que la version HD a changé dans l'IA

Mesuré le 2026-12-14 (`docs/plan_ameliorations.md` §4.5 ; `docs/hd_niveaux.md` §1) :

* **la numérotation est la même** pour les mots-clés, conditions, opérateurs, fonctions, méta-actions et champs,
  sur plus de 350 000 nœuds comparés. Seules les procédures sont décalées : une procédure insérée à l'identifiant
  97 pousse toutes les suivantes d'un rang ;
* **trois procédures et une fonction sont propres à la HD** : 877 et 878 servent les succès et trophées ; 97 et la
  fonction 451 ont un rôle « non établi ». Le convertisseur de niveaux HD les remplace par des entrées vides ;
* sur 10 871 comportements appariés, 10 015 sont identiques (92 %) et 64 le sont une fois retirés les appels de
  succès. Les 792 autres écarts servent surtout les succès, la manette et l'interface des consoles ; aucune
  correction de bogue évidente n'a été repérée.

### Outils de mise au point

D'après `docs/portage_natif.md` : `R3_TRACE_FIELD=1` (chaque lecture ou écriture de champ par l'affectation, avec la
règle et le réflexe), `R3_TRACE_DSG=perso:i,j,…` (variables de conception), `R3_DEBUG_BIT=perso:bit@trame` (poser un
bit d'IA), `R3_DEBUG_NOFN=id`, `R3_TRACE_CAM=1` (changements de comportement de chaque acteur).

## Où ça vit

| | |
|---|---|
| les types et la répartition | `src/ai/ai.h`, `src/ai/ai.c`, `src/ai/ai_batch.c` |
| l'interprète | `src/ai_interp/` (`interp.c`, `dsgvar.c`, `lists.c`, `refs.c`, `table_actions.c`, `cam_shooter.c`) |
| conditions, fonctions, procédures, opérateurs | `src/ai_fn1/`, `src/ai_fn2/` |
| côté moteur | `src/ai_engine/` |
| la comparaison avec la version HD | `tools/hd/ia_hd.py`, `tools/hd/ia_diff.py`, `docs/hd_niveaux.md` |
| les identifiants utilisés | `tools/ai_usage.py` → `build/ai_usage.json`, `build/ai_idmap.json` ; `tools/uncaptured.py` |
| les noms HD | `tools/hd/dbg.py`, `tools/hd/noms.py`, `build/hd/` |
| les traces | `port/glue/r3_fieldtrace.c`, `r3_camtrace.c`, `r3_hudtrace.c`, `r3_objdiag.c` |
| les constats | `docs/portage_natif.md` (« Premières parties jouées », « Parties jouées »), `docs/couverture_captures.md`, `docs/plan_capture.md`, `docs/bugs_originaux.md` |

## Ce qui n'est pas établi

* **Plusieurs types de valeurs et de nœuds** sont nommés « supposé » dans `src/ai/ai.h` (sous-programme 41,
  fréquence, procédure, super-objet, capacité, graphe).
* **Les cibles de quelques `void *`** restent inconnues : nœuds 21, 26, 28, 31, 35 ; variables 14 et 23 ; copies SAI
  (`docs/portage_natif.md`, vague 17).
* **Les 402 fonctions de l'IA absentes des données** ne seront jamais vérifiées sur état réel
  (`docs/couverture_captures.md`).
* **Les aiguillages** : une procédure C qui traite des dizaines d'identifiants n'est atteinte que pour certains ;
  seule la lecture du `case` dit quel identifiant mène où (`docs/plan_capture.md`, « Limites »).
* **Des effets liés aux événements d'animation peuvent revenir** après la correction de la condition 43, qui sert
  dans la plupart des niveaux (`docs/portage_natif.md`) : non relevé.
* **Pas encore essayés en natif** au 2026-12-13 : les boss, les mini-jeux et niveaux bonus, les mondes après
  Wood_11 (`docs/portage_natif.md`, « Parties jouées ») ; leurs scripts n'ont donc pas été vus à l'œuvre.
* **Le rôle de la procédure 97 et de la fonction 451** de la version HD (`docs/hd_niveaux.md` §1).
* **Le banc ne voit pas tout** : il a laissé passer chacune des erreurs du tableau ci-dessus ; d'autres conditions
  inversées sur des valeurs rares restent possibles (chapitre 12).
