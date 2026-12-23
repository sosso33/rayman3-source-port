# 5. Le monde

*[English version](en/05-le-monde.md)*

← [Sommaire](README.md) · précédent : [L'IA](04-l-ia.md) · suivant : [Les personnages](06-les-personnages.md)

---

## En bref

Le monde de *Rayman 3* est un **arbre d'objets**. Chaque nœud de cet arbre, un « super-objet », a un père, des fils
et des frères, une position relative à son père et une position absolue. Le décor, les personnages, la caméra, les
lumières sont tous des nœuds de cet arbre.

Le niveau est découpé en **secteurs** : des volumes qui savent lesquels de leurs voisins sont visibles depuis eux,
lesquels sont audibles, quelles lumières les éclairent, à quelle distance s'arrête la vue. Quand Rayman passe d'un
secteur à l'autre, le moteur réveille ou endort les personnages selon ces listes. Un secteur peut contenir des
**miroirs** (l'eau qui reflète le ciel) et des **portails**.

Les **collisions** se calculent contre des triangles, des sphères et des boîtes, rangés dans un arbre de partition de
l'espace (un « octree »). Chaque surface porte un matériau, qui dit par exemple si la caméra doit l'ignorer ou quel
bruit de pas elle fait.

La **caméra** est elle-même un personnage piloté par l'IA. Plusieurs scripts se la disputent : la caméra standard
qui suit Rayman, un « directeur » qui l'impose pendant les cinématiques et les effets, les modes de visée. Le moindre
test inversé dans ce partage se voit tout de suite : caméra figée, caméra sous le sol.

La **dynamique** fait avancer chaque personnage : vitesse, gravité, frottements, obstacles au sol, aux murs, au
plafond, escalade, nage. Elle est décrite par une structure assez grande, dont plusieurs variantes de taille
existent.

Ce chapitre est celui où la passe 64 bits a le plus mordu : les vues partielles des secteurs, écrites aux décalages
32 bits, ont fait disparaître des pans entiers du décor en natif, jusqu'à ce qu'elles soient remplacées par les vraies
structures.

## En détail

### La hiérarchie

`HIE_tdstSuperObject` (`src/hie/hie.h`, disposition du template confirmée par les accès du code) porte : le type et
l'objet lié (`ulTypeOfLinkedObject`, `hLinkedObject`), les fils (`hFirstElement`, `hLastElement`,
`lNumberOfElements`), les frères et le père, les matrices locale et globale, la trame du dernier calcul, le **masque
de dessin** (`lDrawModeMask`), des drapeaux, les volumes englobants visuel et de collision, la transparence, la
priorité d'affichage, l'éclairage individuel (couleurs ambiante et parallèle), le numéro de fenêtre de superposition
et un drapeau `bIsSPO`.

Les matrices sont des `MAT_tdstTransformation`, de 0x54 octets : un type sur 4 octets, une matrice 4 × 4 et une
échelle. Le template les donnait sur 0x50 ; toutes les structures qui en contenaient une étaient décalées de 4
jusqu'au 2026-12-04 (`docs/decompilation.md`, « Structures » ; `src/gli/gli.h`).

**Le masque de dessin.** `HIE_fn_bModuleIsDrawn` décide si un module est envoyé à l'affichage. L'original dessine un
module en mode A (0x00800000) si le bit 0x02000000 est posé, et en mode B (0x01000000) s'il ne l'est pas ; le C
exigeait le bit 0x02000000 **et** l'un des deux modes. Effet : le reflet d'un miroir, envoyé avec ce bit retiré, ne
contenait plus que les particules, sans décor ni ciel ; et les modules du mode B étaient dessinés par-dessus leur
double du mode A, d'où des surfaces qui clignotaient sur la porte d'Intro_15. Corrigé ; banc identique à l'original
sur les cinq fonctions qui font ce test (`docs/portage_natif.md`, « Reflet de l'eau incomplet », 0x1cf930,
0x1cdf70, 0x1cf790, 0x1cf630, 0x1ce8f0).

Les deux premières erreurs de traduction trouvées sur état réel, le 2026-12-04, étaient aussi dans HIE : deux
conditions inversées dans `HIE_fn_vSendCharacterToViewport` (ombre dynamique) et
`HIE_fn_SendListOfFakeInstanceToViewport` (`docs/decompilation.md`, « État »).

### Les secteurs

`SECT_tdstSector` (`src/sect/sect.h`) est un cas d'école des écarts entre le template du portage Mac et le code. Le
template compte chaque **liste ancrée** (lumières statiques, secteurs en interaction, événements sonores) pour un
seul pointeur ; or une ancre (premier, dernier, nombre) fait 12 octets, et tout ce qui suit la liste des personnages
y est décalé. Le code place la liste des lumières dynamiques à +0x18 (template : +0x10), les bornes à +0x60 et +0x6c
(template : +0x30), et lit l'activité courante et voulue **signées**, là où le template les dit non signées.

Le secteur porte, selon les sources lues : la liste de ses personnages, ses lumières statiques et dynamiques, ses
voisins **graphiques** (visibles) et ses voisins en interaction **sonore** ou d'**activité**, ses bornes, son plan
lointain (`xZFar`), son type de caméra, et des événements sonores de transition (valeur et musique, en union
identifiant/adresse ; `docs/portage_natif.md`, lot evsons).

**Ce que les vues partielles ont coûté en natif** (`docs/portage_natif.md`, « Premières parties jouées ») :

* la vue `AI_tdstSector` décrivait par des octets inconnus des ancres qui contiennent des pointeurs. En natif, elle
  lisait le nombre de voisins graphiques dans l'ancre des lumières statiques : 0 voisin dans Intro_10 au lieu de 2
  à 6. La recherche du perso le plus proche ne regardait plus que le secteur courant, et Murfy ne pouvait pas
  attraper la plupart des lums rouges, rangés dans un secteur voisin ;
* `fn_xGetSectorZFar` et `fn_cGetSectorCameraType` lisaient le plan lointain dans la moitié basse d'un pointeur :
  environ −0,03 au lieu de 0. Le découpage éliminait alors toute boîte entièrement devant la caméra : **0 secteur
  voisin visible sur 4 522, contre 3 657 sur 4 533 après correction**. Le décor et les lumières des secteurs voisins
  n'apparaissaient qu'au dernier moment.

Les deux vues suivent maintenant les décalages natifs de `SECT_tdstSector`, avec assertion statique ; les autres vues
partielles du secteur ont été vérifiées (col, gam_viewport, sct, think, ai_fn1). L'assembleur PowerPC est inchangé.

**Le changement de secteur.** `fn_vInitObjectsWhenPlayerChangeSector` réinitialise les secteurs qui ne sont **pas**
dans la liste d'activité du nouveau secteur ; une condition inversée faisait l'inverse, trouvée par une trace des
écritures sur état réel (`docs/decompilation.md`, 2026-12-08).

### L'affichage des secteurs, les miroirs et les portails

`src/sct/sct_mirror.c` envoie le secteur courant à la fenêtre d'affichage avec ses **miroirs** (reflet par une
caméra symétrique) et ses **portails à caméra** (vue d'une autre caméra, éventuellement rendue dans une texture).
`SCT_fn_vSendSectorWhereIAmToViewportWithMirror` a été vérifiée sur cas construits à la vague 9
(`docs/decompilation.md`).

L'eau d'Intro_15 est un miroir. Une aide de `GLI_vAdjustCameraToMirror` (0x173e90) testait si la boîte projetée du
miroir est visible par une expression toujours fausse ; l'original rend vrai quand la boîte n'est pas vide. Le
reflet et la surface de l'eau étaient coupés : eau noire. Corrigé (`GLI_fn_bProjectedBoxIsVisible`) : l'eau reflète
le ciel (`docs/portage_natif.md`, « Eau noire autour des plateaux d'Intro_15 »). L'état de cette eau a été
documenté avec une réserve : reflet limité aux objets marqués, « à confirmer sur l'original » (`git log`, commit
`f6cff74`).

La version Xbox de 2003 suit le même principe (caméra symétrique, secteur redessiné, profondeur effacée, puis scène
normale), mais dessine le reflet à part et le recopie légèrement flou (`docs/xbox_rendu.md` §5). Le portage le
propose en option (`XboxMirrorBlur`, 0 par défaut), par des accroches natives dans `src/sct/sct_mirror.c`
(chapitre 8).

### Les collisions

`src/col/col.h` décrit les éléments d'après les accès du code : triangles indexés (type 1 : matériau, normales des
faces, index de boîte), sphères (type 7) et boîtes alignées (type 8). L'objet de collision suit le template, confirmé
par le code.

* **L'octree** : chaque feuille porte une liste compacte de faces (nombre, puis index d'un ou deux octets), et une
  table donne la base des éléments. Leurs longueurs manquaient au schéma du chargeur ; les octets étaient retournés
  par mots de 4 sur les données Mac, d'où une lecture et une écriture hors de `COL_g_d_lOctreeFaceStamp` (chapitre 3).
* **La table des obstacles statiques** sert à la caméra (`CAM_g_d_stCollisionObstacles`) et à la collision statique :
  75 éléments au plus, fin comparée à l'élément 76. Définie en natif avec un seul élément (taille inconnue du
  registre des globales), elle débordait sur le tampon des faces de l'octree (`docs/portage_natif.md`, « Plantage
  dans la collision de la caméra, suite »). `COL_fn_vAddInStaticCollisionTable` avait elle-même une condition
  inversée, d'abord prise pour un bug de l'original puis corrigée (`docs/decompilation.md`, vague 6).
* **Le matériau absent** vaut 0xFFFFFFFF dans les données. En natif, le mot non relogé est étendu par des zéros ; le
  comparer à `(pointeur)-1`, qui vaut 0xFFFFFFFFFFFFFFFF en 64 bits, faisait déréférencer 0xFFFFFFFF à la caméra.
  La comparaison passe par `GMT_C_InvalidCollideMaterial` (même document).
* **Les zones** d'un objet moteur sont rangées dans son ensemble de collision : listes ZDD, ZDE, ZDM, ZDR et listes
  d'activation (`src/cs/cs_types.h`). Le poing de Rayman marque sa zone ZDM « privilégiée désactivée » au retour ;
  l'original l'efface au lancer suivant en recopiant le modèle (chapitre 6).
* **Le lancer de rayon de l'IA** (`fn_vComputeCollideResult`, `src/col/col_ray_v7.c`) cherche le premier objet touché
  par un segment, dans le décor et parmi les personnages.

Un bug des **données PC** touche la collision : l'élément de `tower_30` dont la liste d'arêtes est trop courte fait
lire au jeu PC des réels comme index d'arêtes, dans `COL_fn_vCollideStaticSphereWithFaceEdge`. Le portage fait de
même : ces lectures restent dans la zone du niveau, donc sans plantage attendu, mais leur effet sur les collisions n'a pas
été essayé en jeu (`docs/bugs_originaux.md`, « Données du jeu »).

**La collision de la version HD** n'est pas « refaite partout », comme on l'avait d'abord cru : c'est l'octree, une
structure d'accélération, qui est recalculé. La géométrie de collision ne change nettement que dans quelques
niveaux (surtout fact_22, snipe_00, intro_15, intro_10 et menumap), sans différence visible nette aux endroits
essayés (`docs/hd_niveaux.md` §2 et §3).

### La caméra

Le module CAM (`src/cam/`) porte les informations de cinématique de caméra, la transparence des objets qui masquent
la vue, la mise à jour des caméras et leurs constantes ; la caméra « shooter » a sa structure dans
`src/ai_interp/cam_shooter.h`, et ses modes sont appelés à chaque trame par des procédures de l'IA : visée latérale
bloquée (`fn_StrafeLockMode`), dos (`fn_BackMode`), Mario (`fn_MarioMode`) (`src/cam/cam_shooter_modes.c`).

La caméra est un perso (l'objet moteur a un bloc `h_Cineinfo` non nul pour une caméra, `src/gam/gam_object.h`).
Plusieurs comportements se la partagent ; les traces natives (`R3_TRACE_CAM`) les ont rendus visibles
(`docs/portage_natif.md`, « Caméra figée de côté ») :

* la caméra standard, `StdCam`, suit Rayman dans des comportements comme `CHR_Mario` et `ODA_Mario` ;
* `ODA_Director` impose la caméra pendant les cinématiques et les effets (`SetForce 620/621`, drapeau 0x2000) ;
* d'après les instantanés rppc, la caméra de l'original passe en `ODA_Mario` quand Rayman passe de son état
  d'initialisation à son état d'attente ; la touche d'observation la fait passer en `ODA_Look`.

Le joueur ne pouvait pas la tourner au stick droit sur Mac, alors que ses scripts lisent ces axes : le portage les
leur fournit (chapitre 4).

C'est la condition 86, inversée, qui laissait le directeur imposer la caméra sans fin (chapitre 4). D'autres
erreurs de CAM ont été trouvées sur captures (`CAM_fn_vConstraintMoveCutAngles`, `CAM_lHaveITakeSThgIntoTheMug`,
`docs/decompilation.md`, 2026-12-04) ; la caméra a été la première victime du matériau absent en 64 bits (plus haut).

La caméra de l'**écran-titre** restait figée dans la grotte, puis sa trajectoire s'enfonçait : il manquait des
fonctions de graphe, une vue partielle de la liste des cinématiques donnait « cinématique en cours » toujours vrai
en natif, et `fn_p_st3DProc` avait une condition inversée (chapitre 4). L'orientation de la caméra et les
conventions Direct3D → Vulkan ont été vérifiées à cette occasion : aucun retournement (`docs/portage_natif.md`).

Sur PS Vita, la caméra du fixe était détruite au changement de niveau, à cause d'une taille de tableau que le
compilateur prenait au mot (chapitre 6).

Bugs de l'original relevés dans la caméra (`docs/bugs_originaux.md` §1) : `CAM_memcpy` (0x8c730) avance de 4 octets
pour copier chaque octet restant ; `CAM_fn_vSendParametersToParsing` (0x8aa10) corrige l'accélération linéaire quand
c'est l'angulaire qui est nulle ; `CAM_fn_vComputeSpeed` (0x7b470) teste un bit hors d'un octet, toujours faux ;
`CAM_fnx_ComputePosPound` (0x8e1b0) plie un angle et pas l'autre.

### La dynamique et la mécanique

`DNM_stDynamics` est dans `src/dnm/dnm_types.h` ; la mécanique (vitesses, limites, tri des obstacles) dans
`src/mec/`. Le `.dbg` de la version HD donne la taille de blocs sans en-tête C : `eST_BaseDynamics` 332 octets,
`eST_AdvancedDynamics` 468, `eST_ComplexDynamics` 808, `eST_Report` 364 (`docs/format_dbg_hd.md` §6). Ces tailles
sont celles de la zone HD.

Les grandes fonctions de mécanique (`MEC_p_stDynamicsBaseMechanics`, `MEC_fn_vGroundObstacleManagement`, escalade,
plafond « Gi », nage, collision de base) ont été écrites aux vagues 7, 8 et 12, vérifiées sur cas construits puis
par greffe ; les greffes ont corrigé plusieurs conditions inversées avant livraison (`docs/decompilation.md`).
`MEC_fn_bCollision` écartait tout obstacle ordinaire avant d'être corrigée (vague 8).

**Le vol plané.** En hélicoptère, Rayman impose vz = −4 + (vz + 4) · 0,95ⁿ (`fix.lvl`, gravité 0), qui doit
converger vers −4 m/s. En natif, une lecture de la vitesse au décalage 32 bits le faisait retomber à −0,20 m/s à 60
images par seconde, et monter en se déplaçant vers +X ; corrigé, mesuré à −4,0 m/s (`docs/portage_natif.md`, « Vol
plané »).

**Les tailles en natif.** La dynamique était allouée aux tailles 32 bits ; les bornes sont prises dans la disposition
native (`blocks.c`, `dnm.c`, même document).

**Bug de l'original** : `MEC_fn_vDynamicComputeAbsoluteMatrix` lit de la mémoire non initialisée (`MAT_fn_vCompose`) ;
c'est l'un des trois échecs connus du banc (chapitre 12).

### Points de passage, graphes, liens

Les points de passage, graphes et arcs sont dans `src/wp/wp_types.h`, templates confirmés par le code. Le plus court
chemin des graphes (`WPG_fn_lShortestPath`, utilisé par les hoodlums) allouait ses tableaux de pointeurs à 4 octets
par nœud : en natif ils débordaient sur les blocs voisins du tas et corrompaient un objet morphé (plantage au réveil
des hoodlums dans Wood_11). Tailles en `sizeof` ; vérifié sous AddressSanitizer, 7 000 trames
(`docs/portage_natif.md`, « Plantage dans le morphing de Globox »).

Le module LNK porte les procédures et fonctions d'IA des **liens** entre personnages (plates-formes, acteurs liés) :
chacune retrouve l'acteur lié du perso visé par l'ultra-opérateur (`src/lnk/lnk.c`).

## Où ça vit

| | |
|---|---|
| la hiérarchie | `src/hie/` (`hie.h`, `hie.c`, `send_module_v7.c`, `hie_dyn_v7.c`, `cheap_v7.c`) |
| les secteurs | `src/sect/` (structure, transitions), `src/sct/` (affichage, miroirs, changement de secteur) |
| les collisions | `src/col/`, `src/cs/cs_types.h`, `src/gmt/` (matériaux), `src/zdx/` |
| la caméra | `src/cam/`, `src/ai_interp/cam_shooter.h`, `src/ai_interp/cam_cine.c` |
| la dynamique et la mécanique | `src/dnm/`, `src/mec/`, `src/sol/` |
| points de passage et liens | `src/wp/`, `src/lnk/` |
| les traces natives | `port/glue/r3_camtrace.c` (`R3_TRACE_CAM`, `R3_TRACE_POS`), `port/glue/r3_teleport.c` (`R3_TELEPORT`), `port/glue/d3d8.c` (`R3_PROBE_MIRROR`) |
| les constats | `docs/portage_natif.md` (« Premières parties jouées »), `docs/bugs_originaux.md`, `docs/decompilation.md` (« Structures ») |

## Ce qui n'est pas établi

* **L'eau d'Intro_15** : le reflet limité aux objets marqués est « à confirmer sur l'original ». De fines stries
  restent là où les données ont des faces presque coplanaires (chapitre 8).
* **Plusieurs noms de drapeaux du moteur et de la mécanique** sont « supposé » (`src/gam/gam_engine_loop.c` :
  drapeau de test de changement de secteur, bit de la mécanique, mode de suivi de la caméra).
* **Les vues partielles restantes** : 25 en-têtes à vues partielles avec bourrage « à revoir », et plusieurs vues
  d'une même structure de secteur coexistent encore (`SECT_tdstSector` contre `GAM_tdstSectorView`, `AI_tdstSector`,
  `RAY_tdstSector`…) (`docs/portage_natif.md`, « Vague 20 » ; `docs/decompilation.md`, « Structures »).
* **Les collisions et la mécanique rares** n'ont jamais été capturées en jeu (`docs/plan_capture.md`, étape M16,
  « supposé ») ; elles ne sont vérifiées qu'au banc et par greffe.
* **Le jeu réel au-delà des premiers niveaux** (ennemis, mécanismes) n'est pas couvert par le natif : au
  2026-12-13, les boss, les niveaux bonus et les mondes après Wood_11 n'ont pas été essayés
  (`docs/portage_natif.md`, « Risques » et « Parties jouées »).
