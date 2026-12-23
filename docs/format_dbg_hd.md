# Fichiers .dbg de Rayman 3 HD (PS3) et noms reportés sur les données Mac

*[English version](en/format_dbg_hd.md)*

Étude du 2026-12-10. Données lues, jamais écrites :
`Rayman 3 HD (Trial)/NPUB30714_dec/USRDIR/GamedataBIN` (fix.dbg/.lvl/.ptr et, pour chacun des 61 niveaux,
`NIVEAU.dbg/.lvl/.ptr` et `transit.dbg/.lvl/.ptr`, soit 115 .dbg). La démo contient bien tous les niveaux.

Outils : `tools/hd/dbg.py` (lecture des .dbg) et `tools/hd/noms.py` (noms HD reportés sur les décalages Mac).
Sorties : `build/hd/` (16 Mo).

## En bref

- **Le .dbg ne contient aucun nom d'objet.** Ses seules chaînes sont les 242 noms de types `eST_*`. C'est une
  **carte typée des allocations** du .lvl HD : pour chaque bloc, son décalage dans la zone, son type et son nombre
  d'éléments. Il y a 443 975 entrées pour le fixe et 15 millions pour l'ensemble des fichiers.
- **Les noms en clair sont dans les .lvl HD.** Ce sont des données de « mise au point » : les mêmes structures que
  sur Mac, plus des tampons de noms dans cinq types (états, comportements, animations, secteurs, cinématiques).
  C'est ce qu'on voit dans un éditeur hexadécimal. Le .dbg sert à trouver ces instances.
- **La correspondance HD ↔ Mac est établie** pour les modèles d'IA, les comportements, les familles, les états,
  les animations, les secteurs et les cinématiques. Elle s'appuie sur l'ordre des instances et sur leur signature,
  et elle est vérifiée (voir plus bas). Sur toutes les zones :

  | Type | Nommés côté Mac | Remarques |
  |---|---|---|
  | Modèles d'IA | 1 705 / 1 729 | 1 422 ont des arbres identiques |
  | Comportements (règles .rul et réflexes .rfx) | 10 719 | 10 053 ont des arbres identiques |
  | Familles | 824 / 825 | |
  | États | 13 507 | tous de signature identique |
  | Animations (chemin du .a3d) | 8 002 | |
  | Secteurs | 804 / 804 | 787 ont une boîte englobante égale ou proche |
  | Cinématiques | 91 / 91 | nom complet ; le Mac le tronque à 31 caractères |

- **Rien n'est nommé** pour les variables de conception (dsgvar), les macros, les points de passage et les
  graphes, ni pour les sons. Les noms des persos, des modèles et des familles (`tdstObjectTypeElement.szName`) et
  ceux des textures sont déjà dans les données Mac.

## 1. Format du .dbg

Le .dbg est **petit-boutiste**, alors que les .lvl et .ptr HD sont **gros-boutistes** (PowerPC Cell, pointeurs
de 32 bits, comme le Mac).

| Décalage | Contenu |
|---|---|
| 0x00 | u32 `nb_types` = 242 |
| 0x04 | u32 `off_types` = 0x18 |
| 0x08 | u32 `off_index` = 0xb70 (= 0x18 + 12 × 242) |
| 0x0c | u32 `off_donnees` = 0x1300 (= 0xb70 + 8 × 242) |
| 0x10 | u32 `off_chaines` : début de la table des noms de types |
| 0x14 | u32 `fin_chaines` |
| `off_types` | `nb_types` × { u32 taille, u32 alignement, u32 décalage du nom dans la table des chaînes } |
| `off_index` | `nb_types` × { u32 début (en octets, relatif à `off_donnees`), u32 nombre d'entrées } |
| `off_donnees` | entrées de 8 octets { u32 décalage dans la zone, u32 nombre d'éléments } |
| `off_chaines` | noms `eST_Level`, `eST_Animations`, `eST_SuperObject`… séparés par 0, puis 4 octets (somme de contrôle ?) |

Remarques :
- **Les décalages sont relatifs à la zone**, c'est-à-dire au .lvl sans son premier mot, comme pour MNC et walk.py.
- La somme des entrées occupe exactement `off_chaines − off_donnees`, ce qui est vérifié sur les 115 fichiers.
- L'en-tête est identique dans tous les fichiers. On le reconnaît à `f2000000 18000000 700b0000 00130000`. Les
  octets « 8E6 », « SV6 » au début de fix.dbg sont les deux décalages de chaînes (0x364538 et 0x365653), pas des
  marques.
- Le dernier nom (`eST_Menu2DDataEnt…`) n'a pas de 0 final. Les octets qui le suivent varient d'un fichier à
  l'autre.
- Le nombre d'éléments vaut parfois 0 (`eST_Couple`, `eST_Edge`, `eST_DeformationLink`). Quelques entrées ont le
  décalage 0 : ce sont des blocs de l'en-tête du niveau (on y trouve la chaîne « Rayman3.bmp »).
- **Granularité** : une entrée par allocation. Un tableau de N éléments donne une seule entrée × N. En revanche,
  les nœuds d'IA (`eST_NodeInterpret`) donnent une entrée par nœud.
- `eST_*` est l'énumération des types de structures du moteur, celle du contrôle mémoire et de l'écriture
  binaire. Elle n'existe pas dans `src/`.

Tailles des types comparées aux structures C (`dbg.py --tailles`, dispositions i386 32 bits de
`build/loader_layouts.json`) :
- 87 types ont un nom de structure C correspondant et la même taille. Exemples :
  - `HIE_tdstSuperObject` 128, `tdstEngineObject` 44, `tdst3dData` 436, `GLI_tdstMaterial_` 392 ;
  - `CINE_tdstCineActor_` 400, `tdstFamilyList` 80, `AI_tdstAIModel` 20, `tdstDsgVar` 16, `tdstMacro` 8 ;
  - `WP_tdstWayPoint` 20, `GLI_tdstLight` 272, `DNM_tdstMecBaseIdCard` 60…
- 145 types n'ont pas de structure C du même nom (ancres, tableaux de base, blocs dynamiques…). Les tailles du
  .dbg servent alors de référence pour les données Mac, sauf pour les types modifiés en HD (voir la section 2).
  Exemple : `eST_IPTInput` vaut **6 876**, soit la taille lue dans le fichier, alors que l'en-tête C donne 5 848
  (écart déjà signalé dans `docs/portage_natif.md`).
- Les autres types ont une taille différente :
  - certains parce que la HD y ajoute un nom (section 2) ;
  - `eST_Texture` 336 contre 204 (`GLI_tdstTexture_`), pour une cause non étudiée ;
  - `eST_ZdxList` 16 contre `tdstZdxList` 12, et `eST_Edge` 28 contre `GLI_tdstEdge_` 4 : probablement des types
    différents sous un nom voisin ;
  - `eST_TxtFont` 4 836 en HD contre 4 786 sur Mac.

## 2. Les .lvl HD et les .lvl Mac

C'est le même moteur et la même chaîne de binarisation. Les .lvl HD sont aussi des zones gros-boutistes relogées
par un .ptr au même format (u32 N, N × {u32 zone cible, u32 décalage}, puis les externes). Le .lvl HD est plus
grand (intro_10 : 7,66 Mo contre 6,84 Mo) pour trois raisons :

1. **Tampons de noms de mise au point** :

   | Type HD (taille) | Mac (taille) | Nom HD | Exemple |
   |---|---|---|---|
   | `eST_State` (132) | `tdstState` (52) | `char[80]` en +0 ; champs Mac en +80 | `Mano - Wait`, `Murfy - NIN_St_Mur_Fly_c1` |
   | `eST_Comport` (268) | `tdstComport` (12) | `char[256]` en +0 ; champs Mac en +256 | `rayman\YLT_RaymanModel\YLT_RaymanModel.rul^CreateIntelligence^CreateComport:YAM_C_Init` |
   | `eST_Anim3d` (96) | `tdstAnim3d` (16) | `char[80]` en +0 | `Gamedata\World\Graphics\Anims\CagouSnipe\Cs_jump_f.a3d` |
   | `eST_Sector` (416) | `SECT_tdstSector` (164) | `char[255]` en +133, à la place de `aAlign85[3]` | `Gamedata\World\Levels\Intro_10\Intro_10.sct^Sector:sct_cascade` |
   | `eST_Cine` (288) | `CINE_tdstCine_` (64) | `char[256]` en +32 (Mac : `szName[32]`) | `cine_intro15_03c` |

   Les pointeurs HD désignent le début de la structure, nom compris. Exemple : `hFirstState` pointe sur le nom, et
   `hNextBrother` est en +80.
2. **Scripts d'IA retouchés** dans environ 17 % des modèles. Les arbres de nœuds diffèrent, par exemple 8 660
   nœuds contre 8 619 pour les règles de Rayman, et `YAM_GenGratificator` a 8 règles en HD contre 9 sur Mac.
3. **Ordre d'allocation et géométrie différents.** Les décalages ne se déduisent pas par simple translation : sur
   intro_10, seulement 781 blocs de plus de 48 octets se retrouvent à l'identique sur Mac, avec des écarts
   dispersés. En revanche, les animations sont identiques au nombre près. Par exemple, intro_10 a
   18 253 `tdxVector3`, 33 013 quaternions, 2 486 `Hierarchy`, 7 575 `OnlyFrame`, 786 `NTTO` et 180 `A3dGeneral`,
   comme les tableaux Mac relevés par walk.py.

À noter pour le Mac : **`CINE_tdstCineActor_.aUnknown00c[256]` est le nom de l'acteur**, par exemple
`Murfy\IN15_01_01_Murf`. Il est aussi présent dans les données Mac.

## 3. Correspondance HD → Mac (`tools/hd/noms.py`)

Côté HD, les instances viennent du .dbg (`eST_AIModel`, `eST_Family`, `eST_Sector`, `eST_Cine`). Côté Mac, ce
sont les cibles typées des pointeurs relogés de la zone, d'après `build/loader_claims_<zone>.json` (walk.py).

- **Constat** : dans les deux versions, les modèles, familles, secteurs et cinématiques apparaissent **dans le même
  ordre de décalage**.
- **Modèles d'IA** : les deux suites sont alignées (difflib) sur la clé (nombre de règles, nombre de réflexes).
  On contrôle ensuite la signature complète : pour l'ordonnanceur et chaque règle de chaque comportement, la suite
  (profondeur, type) des nœuds. Les comportements sont appariés par indice dans `d_stComport` (règles par
  `p_stScriptAIIntell`, réflexes par `p_stScriptAIReflex`). Le nom du modèle vient du chemin du .rul.
- **Familles** : alignement sur le nombre d'états, contrôle sur la suite (nombre de transitions, nombre d'images
  et de canaux de l'animation) de chaque état. Les états sont appariés dans l'ordre de la liste. L'animation d'un
  état n'est nommée que si ses images et canaux concordent.
- **Secteurs** : appariés dans l'ordre quand les nombres sont égaux (c'est le cas partout), avec un drapeau
  `boite_proche` (`stMinPoint`/`stMaxPoint` à 1 % près).
- **Cinématiques** : appariées par les 31 premiers caractères du nom, puis contrôle du nombre d'acteurs.

**Preuves de la correspondance** :
- les nombres d'instances sont égaux sur les 115 zones ;
- 1 422 modèles et 10 053 comportements ont des arbres strictement identiques ;
- les 13 507 états appariés ont tous une signature identique ;
- les 10 110 comportements de la liste des règles viennent tous d'un `.rul`, et les 609 réflexes tous d'un `.rfx` ;
- les noms de secteurs, triés alphabétiquement, tombent dans l'ordre des décalages Mac ;
- les nombres d'acteurs des cinématiques concordent.

**Limites** :
- 24 modèles ne sont pas appariés, dans 11 zones : swamp_60 (13), wood_10 (2), et un seul pour fix, fact_22,
  intro_17, knaar_45, knaar_60, lept_15, mount_4x, swamp_51 et tower_40. Leur nombre de règles diffère entre les
  deux versions.
- Pour les modèles appariés dont l'arbre diffère, le **nom est fiable** (même position, même modèle), mais le code
  de la HD n'est pas celui du Mac. Le drapeau `arbre_identique` le signale.
- Une famille n'est pas appariée (swamp_60).

## 4. Sorties

- `build/hd/noms_<zone>.json` (par exemple `noms_intro_10_intro_10.json`, `noms_fix.json`) : clés = décalages
  **Mac** dans la zone (hexadécimal), au même repère que walk.py, translate.py et le chargeur C.
  - `modeles` : { nom, hd, regles, reflexes, arbres_identiques } ;
  - `comportements` : { nom, modele, liste (regles|reflexes), indice, genre (rul|rfx), arbre_identique } ;
  - `familles`, `etats` { nom, famille, indice, identique }, `animations` (décalage de `tdstAnim3d` → chemin du
    .a3d), `secteurs` { nom, complet, boite_proche }, `cines` ;
  - `stats`.
- `build/hd/noms_resume.json` : statistiques par zone.
- `build/hd/dbg_resume.json` : pour chaque .dbg, {type : [entrées, éléments]}, plus `_types` (taille,
  alignement).

Commandes :

```
python3 tools/hd/dbg.py "<HD>/intro_10/intro_10.dbg"            # résumé par type
python3 tools/hd/dbg.py "<HD>/intro_10/intro_10.dbg" --liste    # entrées triées : décalage, type, éléments, octets
python3 tools/hd/dbg.py "<HD>/fix.dbg" --json /chemin/fix.json  # carte complète (≈ 10 Mo pour le fixe)
python3 tools/hd/dbg.py --tailles                               # tailles eST_* et structures C
python3 tools/hd/noms.py intro_10/intro_10                      # une zone
python3 tools/hd/noms.py --tout                                 # toutes les zones (≈ 1 min)
```

`noms.py` a besoin de `build/loader_claims_<zone>.json`. Il faut relancer walk.py si le schéma change.

## 5. Exemples utiles pour la stabilisation

- **Intro_10, Murfy** (modèle `NIN_m_MurfyIntro10`, Mac 0x4a2ad4) : comportements `NIN_C_MurfyInit` (0x4a2af8),
  `NIN_C_MurfyWaitForCineEnd`, `NIN_C_MurfyEnd`, `NIN_C_Murfy_WaitForDebug`.
- **Le vol du niveau** est porté par un autre modèle, `NIN_m_GenFlyIntro_10` (Mac 0x482c30). Ses comportements
  sont `NIN_C_FlyInit` (0x482c54), `NIN_C_FlyMvt`, `NIN_C_IsInCine`, `NIN_C_LaunchingRay` et `NIN_C_Vide`.
- **La macro 4733576 (0x483a88)** citée dans `docs/portage_natif.md` est la **macro n° 9 (sur 12) du modèle
  `NIN_m_GenFlyIntro_10`**. Elle est appelée depuis la règle 0 du comportement **`NIN_C_FlyInit`** (nœud
  0x482d3c). Les macros n'ont pas de nom dans la HD : seul son appelant est nommé.
- **Lums d'Intro_10** : modèle `NIN_m_Lums_Int10` (`NIN_C_RedLums_Init`, `NIN_C_RedLums_Waiting`), famille
  `lum`. Leurs dsgvar n'ont **pas** de nom dans la HD.
- **Secteurs d'Intro_10** :
  - `sct_avant_tr` (0x640c), `sct_cascade`, `sct_cine` (0x130474), `sct_descente_01` à `sct_descente_03` ;
  - `sct_mirror`, `sct_retour`, `sct_salle1`, `sct_spovegetal` ;
  - `sctv_background`, `sctv_backg_desc02`, `sctv_clowd`, `sctv_sky`, `sctv_sky_02`, `sctv_star` ;
  - `Univers`.
- **Intro_15, cinématiques** :
  - `cine_intro15_01a` à `01d`, `02`, `03a` à `03d` ;
  - acteurs `Murfy\IN15_01_01_Murf`, `Ray_Cine\IN15_02_Raym`, `CagouBaffe\IN15_03_02_Cbaf1`,
    `Dirigible\IN15_03_02_Diri`… ;
  - modèles `NIN_m_RayCine_Intro15`, `NIN_m_MurfyIntro15` (19 règles et 1 réflexe), `ODA_MultiCineTextLcher`.
- **Caméra** : `StdCam` (fixe) a 26 règles et 4 réflexes. Exemples : `ODA_Mario`, `ODA_MarioHelico`,
  `ODA_RailBezier`, `ODA_ModeSnipe`, `ODA_InitForFPS`, `ODA_Debug_Libre`… Utile pour savoir dans quel mode est la
  caméra quand un comportement natif s'écarte de l'original.
- **États et animations** : 13 507 états de la forme « Famille - état » (par exemple
  `Murfy - NIN_St_Mur_Ray_Fly_c`), et le chemin .a3d de 8 002 animations. Un perso dont l'état courant est connu en
  natif peut ainsi être nommé directement.

## 6. Usage et portée pour le portage

- **Mise au point** : charger `build/hd/noms_<zone>.json` dans les traces natives ou du banc permet d'afficher
  le nom du comportement courant (`tdstIntelligence.p_stCurrentComport`), celui de l'état (`h_CurrentState`), du
  secteur et de la cinématique, au lieu d'un décalage. Comme les clés sont des décalages Mac de la zone, il suffit
  de la table de traduction du chargeur.
- **Typage et longueurs de tableaux** : le .dbg est un oracle du type et du nombre d'éléments de chaque
  allocation, mais de la zone HD.
  - Pour les types de même taille, les totaux concordent avec le schéma de walk.py. Sur intro_10 :
    `ObjectsTableElement` donne 8 tableaux pour 1 788 éléments, égaux ; `ActionTableEntry` 61/183, égaux ; les
    nœuds 4 884 de part et d'autre.
  - **Divergences à examiner** sur intro_10 : `DsgVarInfo` 14 tableaux pour 122 éléments contre 13 pour 121 sur
    Mac (un tableau non atteint, ou un modèle retouché) ; `UnsignedShort` 6 532 contre 6 523.
  - Pour s'en servir par instance, il faudrait étendre l'appariement aux enfants des instances appariées (même
    parcours depuis un modèle, une famille, un secteur…). Ce n'est pas fait.
- **Vues partielles et champs inconnus** :
  - le .dbg donne la taille réelle de 242 types, dont des blocs sans en-tête C (`eST_BaseDynamics` 332,
    `eST_AdvancedDynamics` 468, `eST_ComplexDynamics` 808, `eST_Report` 364, `eST_SaiListEntry` 24, aligné sur 8…) ;
  - le champ `aUnknown00c` de `CINE_tdstCineActor_` est en fait le nom de l'acteur.
- **Ce que le .dbg n'apporte pas** : ni symboles de fonctions ni noms de champs. Pas de noms non plus pour les
  dsgvar, les macros, les points de passage ou les sons. La disposition interne des structures n'est donnée que
  par leur taille.
