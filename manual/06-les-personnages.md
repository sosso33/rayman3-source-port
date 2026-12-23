# 6. Les personnages

*[English version](en/06-les-personnages.md)*

← [Sommaire](README.md) · précédent : [Le monde](05-le-monde.md) · suivant : [Menus 2D, cinématiques et vidéos](07-menus-cinematiques-videos.md)

---

## En bref

Dans le moteur, un « personnage » (un *perso*) est bien plus large que les créatures du jeu : Rayman, Globox, un
ennemi, mais aussi la caméra, un générateur d'objets, un déclencheur invisible ou un poing lancé sont des persos.
Chacun est un **objet moteur** fait de blocs optionnels : un bloc pour l'apparence et l'animation, un pour son
identité dans le jeu, un pour sa dynamique, un « cerveau » pour son IA, un pour la caméra, un pour la collision, un
pour le chemin, un pour la lumière, un pour le secteur, un pour le micro, un pour le son.

Un perso a des **états** ; chaque état joue une **animation** et mène à d'autres états par des transitions. Les
animations portent des **événements** à des images précises : jouer un son, lancer une particule, prévenir l'IA.

Certains objets naissent en cours de partie : les poings de Rayman, des projectiles, des éclats. Ce sont les objets
**« always »**, créés dans des emplacements réservés à partir d'un modèle, puis rendus quand ils ont fini.

Les **effets** visibles (fumée des poings, étincelles, cibles de visée, compteur de score, « +10 », jauges de vie,
eau, feu, herbe) sont produits par une famille de modules appelée AGO, avec des classes et des tables de méthodes.

C'est dans ces objets que la passe 64 bits a fait le plus de dégâts discrets : des copies de blocs écrites avec leur
taille 32 bits en dur, des tables de méthodes à moitié vides, des indices qui sortaient de leur tableau. Chacun s'est
manifesté en jeu par un symptôme précis, et a été corrigé sans changer l'assembleur PowerPC.

## En détail

### L'objet moteur et ses onze blocs

`tdstEngineObject` (`src/gam/gam_object.h`) :

| décalage | bloc | rôle |
|---|---|---|
| +0x00 | `h_3dData` | données 3D : états, familles, tables d'objets, canaux, animations |
| +0x04 | `h_StandardGame` | jeu standard : famille, modèle, type personnel, super-objet |
| +0x08 | `h_Dynam` | dynamique |
| +0x0c | `h_Brain` | cerveau (esprit et IA, chapitre 4) |
| +0x10 | `h_Cineinfo` | non nul pour une caméra |
| +0x14 | `h_CollSet` | ensemble de collision et zones |
| +0x18 | `h_MSWay` | chemin |
| +0x1c | `h_MSLight` | lumière |
| +0x20 | `h_SectInfo` | secteur |
| +0x24 | `h_Micro` | micro (auditeur du son) |
| +0x28 | `h_MSSound` | son (atténuation propre à l'objet, chapitre 9) |

Le bloc de jeu standard (`tdstStandardGame`) porte le type de famille (−1 : perso non valide, « supposé »), le type de
modèle, le type personnel (à partir de 0x10000 : objet « always », indice plus 0x10000) et le super-objet de la
hiérarchie.

Le bloc 3D (`tdst3dData`) porte l'état initial et l'état courant, le premier état de l'action en cours, les tables
d'objets initiale et courante, la famille, la matrice de l'objet, l'image courante de l'animation, un drapeau de
répétition, le prochain événement de l'animation et le compteur de chaque événement (0 : à jouer, 0xFF : jamais).

### États, transitions, animations

Le module PLA anime les persos : états, actions, canaux (`src/pla/pla.h`). Les familles, états, canaux, animations et
animations secondaires sont décrits dans `src/gam/gam_object.h`.

* **Les transitions.** `tdstTransition` faisait 13 octets dans les en-têtes, dont 12 inconnus, qui portent 231
  pointeurs dans le fixe. La vague 17 les a nommés : frère, état cible, état à atteindre (`docs/portage_natif.md`,
  vague 17).
* **Les banques d'animations.** Il n'existe aucune banque `ani%d` ni sur Mac ni sur PC : les familles sont en banque
  0 (fixe), 1 et 2 (niveau). Les emplacements de banque font 20 octets avec un pointeur à +8 ; les zones de banque
  de famille commencent par 44 octets sautés (même document, vague 18 et relevé de `PLD_fn_vLoadLevel`).
* **Le calcul des images.** L'animation 3D (`fn_vComputeGeometricJobs`, `fn_vComputeDeformation`,
  `fn_vComputeNewVerticesForNode`) a été écrite à la vague 9 et vérifiée sur cas construits ; l'interpolation des
  animations à la vague 6 (`docs/decompilation.md`). Sur PC comme sur Mac, la déformation des personnages et le
  morphing sont faits par le processeur (`docs/shaders_hd.md` §3.2). C'est une part sensible du temps sur PS Vita :
  le déplacement des points par les os y a coûté 1,67 ms par image, puis 1,04 ms une fois la fusion
  multiplication-addition calculée en ligne (`docs/portage_natif.md`, « Fil de rendu », tests 14 et 15).
* **Les événements d'animation.** `src/pla/pla_events.c` gère les compteurs des événements quand un état ou une
  animation secondaire démarre, et joue les événements « de sortie » au changement d'état. `fn_vPlayEvent`
  (0x195320) envoie les sons : l'original envoie le type 0 au type d'objet sonore que le jeu appelle « Voice » et
  le type 2 à celui qu'il appelle « Sound », **noms croisés** (la globale « Voice » porte les bruitages). Le C les
  avait inversés : la boucle des ailes de Murfy arrivait sur le type des voix, la condition « une voix
  joue-t-elle ? » restait vraie, et la caméra restait figée sur Murfy dans Intro_15. La preuve vient des
  instantanés rppc ; le banc aléatoire ne voyait pas la différence (`docs/portage_natif.md`, « Cinématique
  d'ouverture d'Intro_15 »).
* **Le gel.** Le module ANI gèle et dégèle les animations d'un acteur ; trois niveaux seulement l'utilisent
  (`docs/couverture_captures.md`, « Les 27 fonctions propres à 1 à 3 niveaux »).
* **Le morphing.** Le module MOR, et des procédures de l'IA (`fn_p_stPrepareMorphMT`, chapitre 4). Les contrôles de
  compatibilité de `MOR_fn_xMorphing` comparaient des moitiés de pointeurs en natif tant que la vue
  `MOR_tdstGeometricObject_` n'était pas remplacée par `GEO_tdstGeometricObject` (`docs/portage_natif.md`).

### La synchronisation des lèvres

Le dernier phonème de la voix en cours est rangé dans `SND_g_cLastMarker` ; `fn_vPlayNewLipsSynchro`
(`src/ai_engine/lips_v7.c`) le lit pour synchroniser les lèvres, et la procédure de son « lèvres » le remet à 42
(aucun) avant chaque réplique (`docs/son_usnd.md`, « Marqueurs »). Le canal des lèvres porte un objet sonore, que la
colle tronquait à 32 bits : plantage à la première voix de cinématique, corrigé (`docs/portage_natif.md`). Avec le
dorsal de son silencieux, les lèvres ne bougent pas.

### Les persos « toujours actifs » et les objets « always »

Deux notions voisines, toutes deux dans `src/ai_engine/always.c` :

* les persos **toujours actifs** : une liste de la structure du moteur, qui garde certains persos actifs quel que soit
  le secteur. Dans Knaar_70, la liste chargée compte 15 persos (Rayman, caméra, Globox, générateurs…)
  (`docs/portage_natif.md`, « Risques ») ;
* les objets **« always »**, créés en cours de jeu dans les emplacements de `GAM_g_stAlways` (`tdstAlways` : nombre
  d'emplacements, modèles, super-objets des emplacements, objets moteur initiaux, générateur de chaque emplacement ;
  un emplacement est libre quand son objet lié est nul).

Deux constantes d'initialisation ont été nommées d'après l'usage à la vague 10 : 4 = mort du joueur, 5 = objet
« always » créé (`docs/decompilation.md`).

**La copie des blocs.** À la création d'un « always », le moteur recopie les blocs du modèle.
`fn_vCollSetCopyClone` (0x181fc0) recopie l'ensemble de collision sur 68 octets, soit la position du premier
pointeur en 32 bits ; en natif, ces 68 octets s'arrêtaient au milieu des pointeurs. Le poing de Rayman marque au
retour sa zone ZDM « privilégiée désactivée » ; l'original l'efface au lancer suivant en recopiant le modèle, le
natif la gardait. Effet : **seul le premier poing lancé après le chargement touchait le décor**. La copie utilise
`offsetof` ; même défaut corrigé dans les copies du son, du jeu standard et des données 3D (16, 100 et 436 octets
en dur → `sizeof`). Mesuré dans la galerie d'Intro_17 : les poings rebondissent sur les vitraux au lieu d'aller
jusqu'à 18 m au-delà (`docs/portage_natif.md`, « Poings de Rayman qui traversent les murs »).

**Les persos du fixe au changement de niveau.** Un perso du fixe est seulement désinitialisé quand le niveau
change ; les autres sont détruits. La liste qui dit lesquels appartiennent au fixe était déclarée avec un seul
élément dans `src/ai_engine/engine_object.c`. Le compilateur de la PS Vita (GCC) en a déduit qu'il suffisait de
regarder le premier : la caméra, au rang suivant, était détruite, puis réinitialisée sans dynamique. Clang, sur
Mac, ne fait pas cette déduction. Corrigé par la taille réelle (20) en natif, et par une option de compilation pour
les autres tableaux du même genre (`docs/portage_natif.md`, « Le jeu sur Vita », 2026-12-13).

D'autres écarts de la fin d'Intro_10 tiennent au même mécanisme (même document) : `fn_vSectInfoCopyClone` (vide dans
l'original, 0x188be0) manquait dans la table des blocs ; l'esprit d'un « always » était découpé dans la mémoire qui
suit l'esprit traduit ; les tailles de `fn_ulDynamSizeOf`, `fn_ulBrainSizeOf`, `fn_ulMSWaySizeOf` étaient à écrire.

### Les effets : AGO, AGO2, AGO3

`src/ago/ago.h` regroupe trois modules : AGO (particules, triangles, icônes, jauges, images 2D), AGO2 (l'allocateur de
blocs à poignées, `AGO2_MEM`) et AGO3 (des classes d'effets avec tables de méthodes). Il n'y a pas de template pour
ces structures : les dispositions sont déduites des accès du code.

* **Les créateurs de particules** `CreateType…AGO` et les particules AGO2 ont été écrits aux vagues 5 et 8 ;
  `AGO_vAddParticle` et `AGO_vProcessPart` à la vague 9 (`docs/decompilation.md`).
* **Les classes AGO3.** Les 29 tables de méthodes AGO3 avaient 73 emplacements nuls (Process, Display, DesInit,
  Kill_Enabled). Sans Process, les **cibles** de visée, recréées à chaque trame par l'IA, ne mouraient jamais, et les
  2 048 places se remplissaient. La vague 22 a écrit les 73 méthodes et trois fonctions de dessin GLI, vérifiées par
  greffe sur état réel (100 % de couverture de l'original hors code inatteignable). Effets, cibles et « +10 »
  s'affichent (`docs/portage_natif.md`, « Effets, cibles et score »).
* **Le compteur de score.** `AGO3_DigitalScoreDisplay_vDesInit` (0x288f0) a été écrite d'après l'assembleur et est
  **non vérifiée au banc** (état global à fournir) ; l'écran de score de fin d'Intro_10 s'est affiché ensuite (même
  document, « Optimisation de la construction native »). Le compteur à chiffres et l'écran de score de fin de
  niveau, cages comprises, sont confirmés en jouant le 2026-12-13 (même document, « Parties jouées »).
* **La fumée des poings.** Les Init d'`AGO3_FistSmoke` et `AGO3_TurningFistSmoke` prennent l'indice des sprites
  modulo 64 pour 50 sprites par côté : **bogue de l'original**. Les sprites 50 à 63 sortent de l'objet ; en natif, des
  booléens tombaient sur la table de méthodes du bloc voisin, d'où un plantage dans `AGO3_vBurryDiedParts`. En natif,
  les indices tournent modulo 50 partout. Deux classes (`AGO3_HurricaneUpper`, `AGO3_LightExplosion`) reçoivent la
  place de leur structure native (même document, « Plantage dans AGO3_vBurryDiedParts »).

Restent, **comme dans l'original** (même section) : un pointeur brut vers la fumée tournante, périmé après le
compactage du tas AGO2 ; `AGO3_SimpleSparks_vInit`, qui garde `this` pendant une allocation ; et une lecture hors du
tableau des chiffres du score.

Bugs de l'original dans AGO (`docs/bugs_originaux.md` §1) : `AGO2_MEM_Alloc` (0x22080) garde en pratique presque
toujours la première zone assez grande au lieu de la meilleure ; `CreateType60AGO` (0x13d70) prend pour première
taille d'éclat la hauteur du point de départ ; `CreateType1204AGO` (0x11d20) remplace le Z de la particule par une
valeur absolue tirée entre 0 et 0,3.

**Des types d'effets muets sur Mac.** Les scripts des niveaux lancent aussi, par `AGO_vAddParticleContd`, des types
que le Mac classe « sans effet » (5000 à 5013, 7001, 7002…). Sur la Xbox de 2003, plusieurs sont des effets
d'écran : le type 5013 passe l'image en contours désaturés à la libération d'une cage. PC et Mac ajoutent à la
place un calque bleu en 2D (`docs/xbox_rendu.md` §4.3). L'option `XboxScreenFx` du portage, à 0 par défaut,
rétablit pour l'instant le seul type 5013 (`docs/portage_natif.md`, « Passes d'effets et glow de la Xbox » ;
chapitre 8).

### Eau, feu, herbe

Le dossier `src/fx` porte des méthodes C++ du jeu écrites en C : `C_WaterFx`, `C_FireFx`, `C_GrassFx`, et la liste
`C_FxList` (`docs/decompilation.md`, vagues 12 et 13). En natif, la table de méthodes de `C_FireFx` générée n'avait
qu'un mot nul : recharger une partie depuis un niveau avec du feu (Wood_10) appelait le destructeur hors du
tableau. Les tables de `C_FireFx` et `C_BaseFx` et leurs destructeurs (0xfc250, 0xfb8a0) sont écrits en natif
(`docs/portage_natif.md`, « Plantage en rechargeant une partie »).

**L'eau** est une vraie petite simulation, faite par le processeur, pour tout élément dont une texture porte
`waterfx` dans son nom : une grille de hauteurs où une onde amortie se propage, agitée par le passage du personnage
principal et par la pluie. Les hauteurs ne déplacent pas la surface : elles décalent la lecture de sa texture, ce
qui dessine les rides. L'effet, étudié d'abord dans l'exécutable de la Xbox, est commun aux deux versions
(`docs/xbox_rendu.md` §4.1).

### Jauges, ombres, persos « bon marché »

* `GLI_vDisplayLifeBars`, `GLI_vDisplayBigBossLifeBars` et `DrawToby` ont été écrites à la vague 12
  (`docs/decompilation.md`).
* L'ombre d'un personnage passe par `shw_fn_vInternalDrawShadow` (vague 9) et, sur PC et Mac, par des **volumes
  d'ombre au gabarit** construits par le processeur (`docs/shaders_hd.md` §3.4 ; chapitre 8).
* Les « cheap characters » (`src/hie/cheap_v7.c`, `tdstCheapCharacterList`) et les fausses instances
  (`HIE_fn_SendListOfFakeInstanceToViewport`) servent à dessiner des objets nombreux sans un perso complet : les lums
  jaunes d'Intro_15 en sont (`docs/portage_natif.md`, « Lums jaunes dans le ciel »).

### Ce que la version HD nomme

Les `.lvl` de mise au point de la version HD, reportés sur les données Mac, nomment 824 familles sur 825, 13 507
états (tous de signature identique) et 8 002 animations par le chemin de leur fichier `.a3d`
(`docs/format_dbg_hd.md`, « En bref »). Le champ `aUnknown00c` de `CINE_tdstCineActor_` est en fait le nom de
l'acteur (même document §6). Les noms des persos, modèles et familles et ceux des textures sont, eux, déjà dans les
données Mac.

## Où ça vit

| | |
|---|---|
| l'objet moteur et ses blocs | `src/gam/gam_object.h`, `src/ai_engine/engine_object.c`, `src/ai_engine/blocks.c`, `src/ai_engine/collset.c` |
| états, animations, événements | `src/pla/`, `src/ani/`, `src/ai_engine/anim.c`, `anim_deform.c`, `channel_v7.c`, `events.c`, `interpol.c` |
| morphing | `src/mor/`, `src/ai_engine/morph.c`, `morph_list_v7.c` |
| « always » et toujours actifs | `src/ai_engine/always.c` |
| lèvres | `src/ai_engine/lips_v7.c` |
| effets | `src/ago/` (AGO, AGO2, AGO3 et leurs méthodes de la vague 22), `src/fx/` |
| jauges, ombres | `src/gli/lifebars_v12.c`, `src/gli/toby_v12.c`, `src/shw/`, `src/gli/gli_shadowvol_v9.c` |
| les diagnostics natifs | `port/glue/r3_ago3.c` (méthodes nulles), `port/glue/r3_agocheck.c` (`R3_AGO_CHECK`), `port/glue/r3_objdiag.c` (`R3_OBJ_DUMP`, `R3_OBJ_HIDE`) |
| les constats | `docs/portage_natif.md` (« Premières parties jouées », « Parties jouées », « Le jeu sur Vita »), `docs/bugs_originaux.md`, `docs/xbox_rendu.md` |

## Ce qui n'est pas établi

* **`AGO3_DigitalScoreDisplay_vDesInit` n'est pas vérifiée au banc.**
* **Les autres effets d'écran de la Xbox** (types 2027, 5002, 5007, 5008, 5010 et 5011) sont relevés mais pas
  reproduits par le portage ; une partie de leurs réglages reste à lire (`docs/xbox_rendu.md` §4.3 et §7).
* **Les particules de types rares** n'ont jamais été capturées (`docs/plan_capture.md`, étape M14, « supposé ») ; la
  correspondance entre types de particules et fonctions AGO2 passe par `AGO_vAddParticleContd`, qui n'était pas
  décompilée quand le plan a été écrit (même document, « Limites »).
* **Les fonctions de taille des blocs** : plusieurs fonctions de taille (`fn_ulDynamSizeOf`, `fn_ulBrainSizeOf`,
  `fn_ulMSWaySizeOf`) étaient listées comme non écrites à la vague 20 ; leur état actuel n'est pas repris par les
  sections suivantes du document.
* **Les blocs sans en-tête C** (dynamiques de base, avancée, complexe ; compte rendu ; entrée SAI) ne sont connus que
  par leur taille dans le `.dbg` HD (`docs/format_dbg_hd.md` §6).
* **Les vues partielles d'objets AGO3** : quatre ont été corrigées ; il n'est pas établi qu'il n'en reste aucune.
