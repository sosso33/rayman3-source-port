# Bugs et bizarreries du code original de Rayman 3 (Mac 1.0.2)

Le code de référence de `src/` reproduit le jeu **au bit près**, y compris ses erreurs : une correction changerait
le comportement et le banc différentiel la signalerait comme un écart. Ce document recense ce qui, dans le code
**d'origine**, est une erreur, un comportement indéfini ou une incohérence, pour qu'un portage puisse décider, en
connaissance de cause, de les garder (fidélité) ou de les corriger (derrière une option, par exemple).

Dans le code, ces endroits portent un commentaire `sic` ou une explication. Les adresses sont des décalages dans la
section de code du fragment Mac (`/* 0x… */` avant chaque fonction).

À ne pas confondre avec les erreurs **de la recompilation** (conditions inversées, champs décalés…) : celles-là sont
corrigées dans `src/` et listées dans l'État du README.

## 1. Erreurs de logique (effet réel ou intention manquée)

| Fonction | Adresse | Fichier | Ce que fait l'original | Ce qui était sans doute voulu |
|---|---|---|---|---|
| `fn_vReinitAnimsStackSizes` | 0x18df60 | `src/ai_engine/anim.c` | n'écrit 0 que dans les tailles de pile **déjà nulles** (`bf eq` après `cmplwi 0`) : la remise à zéro des banques 1 à 99 n'a aucun effet | remettre à zéro les tailles non nulles |
| `AGO2_MEM_Alloc` | 0x22080 | `src/ago/ago2.c` | recherche du « meilleur » bloc libre : retient une zone **plus petite** que la demande dont l'écart (négatif, donc énorme en non signé) est inférieur au reste ; en pratique la première zone assez grande est presque toujours gardée | garder la zone assez grande au plus petit reste |
| `FIL_fn_lReadFileInConcatFile` | 0xa0e30 | `src/fil/fil.c` | quand la lecture déborde du tampon, la position courante avance de **ce qui reste à lire**, pas de ce qui a été lu | avancer du nombre d'octets lus |
| `IPT_fn_vActualizeHistoric` | 0x13a400 | `src/ipt/ipt_read.c` | lit des masques de boutons **au-delà des 32 entrées** de leur table et des codes au-delà des 44 | s'arrêter à la taille des tables |
| `IPT_fn_vInitDevices` | 0x1400a0 | `src/ipt/ipt_read.c` | vide aussi l'octet d'un 20e emplacement, qui est en fait le premier compteur de touche | 19 emplacements |
| `fn_vStaFree` | 0x15cb20 | `src/ai_engine/memory.c` | sur une zone déjà libre ou une liste qui boucle, abandonne **sans quitter la section critique** (blocage possible des autres fils) | quitter la section critique avant de sortir |
| `fn_p_vDynRealloc` | 0x15d120 | `src/ai_engine/memory.c` | quand la zone rétrécit, demande `(taille - 1) * 4` octets | demander la nouvelle taille |
| `GLI_fn_vGetSurfacePixelFormat` | 0xeea10 | `src/gli/gli_dx8.c` | masque du vert du format R5G6B5 : `0xF7E0` | `0x07E0` (le rouge déborde dans le masque du vert) |
| `GLI_DX8_fn_lGetPrecalculatedTextureSize` | 0xebfc0 | `src/gli/gli.c` | à chaque niveau de mip-map, divise la hauteur par 2 selon un test sur la **largeur** | tester la hauteur |
| `CAM_memcpy` | 0x8c730 | `src/cam/cam.c` | copie les mots, puis les octets restants en avançant de **4** octets à chaque fois | avancer d'un octet |
| `CAM_fn_p_stChangeSecondTgtPerso` | 0x80a40 | `src/cam/cam.c` | mode -1 : reprend la cible de la structure d'initialisation (`hInit->hSuperObjectTargeted`), pas la seconde cible | probablement la seconde cible |
| `CAM_fnx_ComputePosPound` | 0x8e1b0 | `src/cam/cam.c` | ramène θ de la candidate dans ]-π, π] sans ramener θ voulu de la même façon (écart d'angle mal plié dans certains cas) | plier les deux angles pareil |
| `CAM_fn_vSendParametersToParsing` | 0x8aa10 | `src/cam/cam.c` | si la vitesse d'accélération **angulaire** est nulle, met le minimum dans l'accélération **linéaire** | corriger l'accélération angulaire |
| `CAM_fn_xComputeVerticalAngle` (aide `CAM_fn_xElevationV5`) | 0x14a240 | `src/cam/cam.c` | « vecteur orthogonal à l'axe » : produit scalaire < 0,001 pour A, exactement nul pour B | le même test pour les deux |
| `MAT_fn_vInitTransformation` | 0x58c0 | `src/mat/mat.c` | les W des trois premières colonnes valent 1, et W de la translation est écrit deux fois | W = 0 pour les colonnes de rotation |
| `VIG_fn_vSetPointToMemoryBuffer` | 0x172e60 | `src/vig/vig.c` | mélange de couleur : lit les octets 0 à 2 du pixel et écrit les octets 3 à 1 (composantes décalées) | lire et écrire les mêmes octets |
| `fn_p_SetMechanicListParameter` (procédure 227) | 0x5f260 | `src/ai_fn2/proc_mecanique.c` | la procédure de vitesse 227 écrit dans la vitesse **imposée** (vecteur +0x24) au lieu de la vitesse ajoutée, comme sa voisine 221 | vitesse ajoutée |
| `fn_p_stPrepareMorphMT` | 0x6ce30 | `src/ai_fn2/proc_morph.c` | les tableaux des cibles et des taux sont lus avec le « mind » du **second** personnage | le personnage qui exécute la procédure (supposé) |
| `CreateType60AGO` | 0x13d70 | `src/ago/ago.c` | la première taille des éclats est la hauteur du point de départ | une taille fixe ou la taille passée |
| `CreateType1204AGO` | 0x11d20 | `src/ago/ago.c` | hauteur des particules tirée entre 0 et 0,3 au-dessus de la position | (intention inconnue) |
| `LNK_fn_p_FollowLinkDirection` | 0x922f0 | `src/lnk/lnk.c` | calcule le perso désigné par l'ultra-opérateur, puis cherche l'acteur de `hSO` lui-même (le perso calculé n'est jamais utilisé) | utiliser le perso de l'ultra-opérateur |
| `DEMO_fn_vLoadFromFile` | 0x19b550 | `src/demo/demo.c` | si le fichier de démo ne s'ouvre pas, redemande le CD **sans fin** (« Please insert the CD ») | abandonner après un refus |
| `fn_ucSetFieldValue` | 0x744d0 | `src/ai_interp/dsgvar.c` | aucun contrôle de l'identifiant de champ : au-delà des 20 champs, la table des variables de conception est lue à la place, et la fonction appelée reçoit trop peu d'arguments | refuser un identifiant hors table |

## 2. Lectures de mémoire non initialisée (comportement indéfini)

L'original lit une variable locale jamais écrite, ou recopie de la pile jamais remplie. Sur la vraie machine, la
valeur est ce que la pile contenait. Le code de référence met ces variables à **zéro** (avec un commentaire) quand
cela ne change rien au comportement défini ; sinon le banc les classe comme écarts propres au banc.

- **Paramètre `stArg` des fonctions de l'IA** (`fn_p_stCode4Lit…ZDx`, procédures de texte, de mécanique,
  d'orientation, de collisions, opérateurs) : `fn_p_stEvalTree` en lit le contenu de départ. Mis à zéro dans `src/`.
- **Perso de l'ultra-opérateur** (`hPerso`, voir `AI_fn_hGetProcedurePerso`) : non initialisé quand l'ultra-opérateur
  ne désigne rien. Mis à `NULL` dans `src/`.
- **`GLI_fn_vSetAdapterIdentifierByName`** (0xffee0) : si `sscanf` échoue (chaîne vide ou mal formée), le GUID de
  l'adaptateur est rempli avec des variables jamais écrites.
- **`GAM_fn_vReadUbiIniFileForGame`** (0x196840) : même cas, `sscanf` sur une chaîne vide.
- **Micros du son** (`SND_fn_lCreateMicroSound`, `SND_fn_vSetRetMicroSound`, `SND_fn_s32AddVolumeLineSound`,
  `fn_vAddMicro`, `fn_vMicroInit`) et **`fn_v_EngMain_GlobalInitAfterCreateFrame`** : recopient dans un objet des
  octets de pile jamais remplis (dans le code de la bibliothèque système appelée).
- **`GAM_MultiVP_…`** (`src/gam/gam_viewport.c`) : deux caméras locales non initialisées sur certains chemins.
- **`MAT_fn_vCompose`** : pour un type de matrice invalide, recopie un tampon local jamais rempli.

## 3. Valeurs rendues qui ne correspondent pas au nom

Fonctions dont le nom promet un résultat que l'original ne calcule pas (la valeur rendue est ce qui reste dans r3
ou f1), ou qui rendent une valeur malgré un préfixe « v ». Le code de référence le note fonction par fonction.

- Préfixe de résultat mais rien de rendu : plusieurs fonctions de HIE (`src/hie/hie.c`), `GEO_xReinitZFarTransparencyLevel` (0xe6e90,
  `src/geo/geo_zfar.c`) et deux fonctions de `src/geo/geo.c`, deux fonctions de SND qui rendent leur argument (`src/snd/snd.c`,
  0x1e65b0, 0x1e65f0), `GLI_xSetMaterialTextureScrollingOnOff` (f1 non défini), `GLI_lSendVisualSetToViewport…`
  (r3 sans signification).
- Préfixe « v » mais une valeur rendue : `fn_vNomALaCon`, `fn_vNomALaCon3` (`src/ai_engine/divers.c`).
- `GAM_g_szRootDirectory` (0x24beb8) : lue aussi comme un octet isolé par une fonction de l'IA (`functions6.c`).

## 4. Restes d'autres versions (sans effet dans celle-ci)

Procédures de l'IA qui évaluent leurs arguments sans rien faire dans la version Mac 1.0.2 : langue (version PS2),
triche 679, AGO 694 à 696, mode des ombres 407 à 409, carte mémoire, affichage de segment 708… (voir
`src/ai_fn1/procedures3.c`, `src/ai_fn2/proc_interface.c`, `src/ai_fn2/proc_manette.c`, `src/ai_fn2/proc_perso.c`),
et `LNK` 0x8ffd0 (procédure vide). Les pilotes d'affichage sans effet sur Mac renvoient toujours « réussi »
(`src/gli/gli.c`).

## Pour un portage

Le code de référence reste fidèle. Un portage qui veut corriger ces erreurs devrait le faire **en dehors** du code
de référence, ou derrière une option, et vérifier l'effet en jeu : certaines erreurs sont compensées ailleurs
(la boucle sur le CD de `DEMO_fn_vLoadFromFile`, par exemple, ne se produit pas quand les données sont installées).
Les entrées de la section 1 n'ont pas toutes été observées en jeu : celles qui ne sont vérifiées qu'au banc aléatoire
restent à confirmer sur des captures.
