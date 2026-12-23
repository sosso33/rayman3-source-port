# Bugs et bizarreries du code original de Rayman 3 (Mac 1.0.2)

*[English version](en/bugs_originaux.md)*

Le code de référence de `src/` reproduit le jeu **au bit près**, y compris ses erreurs : une correction changerait
le comportement et le banc différentiel la signalerait comme un écart. Ce document recense ce qui, dans le code
**d'origine**, est une erreur, un comportement indéfini ou une incohérence, pour qu'un portage puisse décider, en
connaissance de cause, de les garder (fidélité) ou de les corriger (derrière une option, par exemple).

Dans le code, ces endroits portent un commentaire `sic` ou une explication. Les adresses sont des décalages dans la
section de code du fragment Mac (`/* 0x… */` avant chaque fonction).

À ne pas confondre avec les erreurs **de la recompilation** (conditions inversées, champs décalés…) : celles-là sont
corrigées dans `src/` et listées dans l'État de `decompilation.md`.

## 1. Erreurs de logique (effet réel ou intention manquée)

| Fonction | Adresse | Fichier | Ce que fait l'original | Ce qui était sans doute voulu |
|---|---|---|---|---|
| `fn_vReinitAnimsStackSizes` | 0x18df60 | `src/ai_engine/anim.c` | n'écrit 0 que dans les tailles de pile **déjà nulles** (`bf eq` après `cmplwi 0`) : la remise à zéro des banques 1 à 99 n'a aucun effet | remettre à zéro les tailles non nulles |
| `AGO2_MEM_Alloc` | 0x22080 | `src/ago/ago2.c` | recherche du « meilleur » bloc libre : retient une zone **plus petite** que la demande dont l'écart (négatif, donc énorme en non signé) est inférieur au reste ; en pratique la première zone assez grande est presque toujours gardée | garder la zone assez grande au plus petit reste |
| `FIL_fn_lReadFileInConcatFile` | 0xa0e30 | `src/fil/fil.c` | quand la lecture déborde du tampon, la position courante avance de **ce qui reste à lire**, pas de ce qui a été lu | avancer du nombre d'octets lus |
| `INO_fn_wRealReadJoystick` | 0x134c30 | `src/ino/ino_dev.c` | ne range que les axes X et Y de la manette ; l'IA de la caméra lit pourtant à chaque image `Action_Pad0_AxeZ` et `Action_Pad0_AxeV` (axes 2 et 5 d'IPT, réglages imposés à 2 et 5 : stick droit d'une manette PC), toujours nuls : le stick droit ne tourne pas la caméra sur Mac | ranger aussi Z, Rx, Ry, Rz (fait sous `R3_NATIVE`) |
| `IPT_fn_vActualizeHistoric` | 0x13a400 | `src/ipt/ipt_read.c` | la boucle des boutons (codes 12 à 74) lit le masque d'indice code − 12 : 63 masques lus dans une table qui n'en a que **32** (au-delà : 0 puis des valeurs étrangères, 0x65e8…) ; la table des codes, elle, a 76 entrées (codes 0 à 75), sa lecture reste dans les bornes | s'arrêter au 32e masque (code 43) |
| `IPT_fn_vInitDevices` | 0x1400a0 | `src/ipt/ipt_read.c` | vide aussi l'octet d'un 20e emplacement, qui est en fait le premier compteur de touche | 19 emplacements |
| `fn_vStaFree` | 0x15cb20 | `src/ai_engine/memory.c` | sur une zone déjà libre ou une liste qui boucle, abandonne **sans quitter la section critique** (blocage possible des autres fils) | quitter la section critique avant de sortir |
| `fn_p_vDynRealloc` | 0x15d120 | `src/ai_engine/memory.c` | quand la zone rétrécit, demande `(taille - 1) * 4` octets | demander la nouvelle taille |
| `GLI_fn_vGetSurfacePixelFormat` | 0xeea10 | `src/gli/gli_dx8.c` | masque du vert du format R5G6B5 : `0xF7E0` | `0x07E0` (le rouge déborde dans le masque du vert) |
| `GLI_DX8_fn_lGetPrecalculatedTextureSize` | 0xebfc0 | `src/gli/gli.c` | à chaque niveau de mip-map, divise la hauteur par 2 selon un test sur la **largeur** | tester la hauteur |
| `CAM_memcpy` | 0x8c730 | `src/cam/cam.c` | copie les mots, puis les octets restants en avançant de **4** octets à chaque fois | avancer d'un octet |
| `CAM_fn_p_stChangeSecondTgtPerso` | 0x80a40 | `src/cam/cam.c` | mode -1 : reprend la cible de la structure d'initialisation (`hInit->hSuperObjectTargeted`), pas la seconde cible | probablement la seconde cible |
| `CAM_fnx_ComputePosPound` | 0x8e1b0 | `src/cam/cam.c` | ramène θ de la candidate dans ]-π, π] sans ramener θ voulu de la même façon (écart d'angle mal plié dans certains cas) | plier les deux angles pareil |
| `CAM_fn_vSendParametersToParsing` | 0x8aa10 | `src/cam/cam.c` | si l'accélération **angulaire** (+0x48) est nulle, met le minimum dans l'accélération **linéaire** (+0x3c) ; puis, sur le même test de l'accélération angulaire, met le minimum dans l'accélération de la **cible** (+0x54) | corriger l'accélération angulaire, puis tester l'accélération de la cible |
| `CAM_fn_xComputeVerticalAngle` (aide `CAM_fn_xElevationV5`) | 0x14a240 | `src/cam/cam.c` | « vecteur orthogonal à l'axe » : produit scalaire < 0,001 pour A, exactement nul pour B | le même test pour les deux |
| `MAT_fn_vInitTransformation` | 0x58c0 | `src/mat/mat.c` | les W des trois premières colonnes valent 1, et W de la translation est écrit deux fois | W = 0 pour les colonnes de rotation |
| `VIG_fn_vSetPointToMemoryBuffer` | 0x172e60 | `src/vig/vig.c` | mélange de couleur : lit les octets 0 à 2 du pixel et écrit les octets 3 à 1 (composantes décalées) | lire et écrire les mêmes octets |
| `fn_p_SetMechanicSpeedReal` (procédures 227 à 231) | 0x5fa10 | `src/ai_fn2/proc_mecanique.c` | les procédures de vitesse 227 à 231 (drapeaux 0x10000 et 0x800000…) écrivent dans la vitesse **imposée** (vecteur +0x24) au lieu de la vitesse ajoutée (+0x188), où écrit leur voisine 221 | vitesse ajoutée |
| `fn_p_stPrepareMorphMT` | 0x6ce30 | `src/ai_fn2/proc_morph.c` | les tableaux des cibles et des taux sont lus avec le « mind » du **second** personnage | le personnage qui exécute la procédure (supposé) |
| `CreateType60AGO` | 0x13d70 | `src/ago/ago.c` | la première taille des éclats est la hauteur du point de départ | une taille fixe ou la taille passée |
| `CreateType1204AGO` | 0x11d20 | `src/ago/ago.c` | le Z de la particule est **remplacé** par une valeur tirée entre 0 et 0,3 (Z absolu, pas un décalage au-dessus de la position ; X et Y sont ceux de la position) | (intention inconnue) |
| `LNK_fn_p_FollowLinkDirection` | 0x922f0 | `src/lnk/lnk.c` | calcule le perso désigné par l'ultra-opérateur, puis cherche l'acteur de `hSO` lui-même (le perso calculé n'est jamais utilisé) | utiliser le perso de l'ultra-opérateur |
| `fn_ucSetFieldValue` | 0x744d0 | `src/ai_interp/dsgvar.c` | aucun contrôle de l'identifiant de champ (table de 20 entrées, 0xf280) : les identifiants 20 à 24 lisent la table des types de champs (0xf370), les suivants celle des types de variables du concepteur (0xf3ac) ; la fonction d'écriture lue est alors appelée avec (perso, paramètre) sans être écrite pour, et le « type » lu (6, 8, 0x15, 0x22…) indexe la table des types de champs (5 entrées) hors bornes | refuser un identifiant hors table |
| `CAM_fn_vComputeSpeed` | 0x7b470 | `src/cam/cam.c` | drapeau DNM 0x04 : la vitesse linéaire calculée sert aussi de vitesse angulaire (remise à zéro faite dans l'autre branche seulement) ; un test porte sur `ucPerIAFlags & 0x1000`, bit hors d'un octet, toujours faux | vitesse angulaire nulle ; un bit de l'octet |
| `fn_p_InitCamShooter` | 0x8a5a0 | `src/ai_interp/cam_shooter.c` | sans dynamique pour le perso suivi, écrit trois zéros à travers l'ancien pointeur `p_stTargetSpeed` | faire pointer le champ sur un vecteur nul |
| `WPG_fn_lShortestPath` | 0x6e9e0 | `src/wp/wpg.c` | en retirant un nœud de la liste ouverte, déplace un élément de trop : lit après la fin de la liste (et du bloc si elle est pleine) | déplacer (n − i − 1) éléments |
| `fn_p_stCreditsManagementFunctions` (cas 377) | 0x3eef0 | `src/ai_fn1/credits.c` | valeurs d'en-tête \1, \2… rangées par un pointeur sans borne (une cinquième écraserait `AI_g_d_szCreditsLines`) | borner à la table |
| `fn_p_stCode4TextAffiche` | 0x49770 | `src/ai_fn2/texte_affiche.c` | acteur texte non créé : état final écrit dans l'emplacement 0 ; acteur non trouvé : le numéro 30 indexe hors de la table | ne rien écrire |
| `fn_vComputeFinalFrameMatrix`, `…ForInterAnim`, `fn_vUpdateFrameMatrix`, `…ForSubAnim`, `…ForInterAnim` | 0x18ad90, 0x18abf0, 0x18d260, 0x18b750, 0x18c780 | `src/ai_engine/interpol.c` | drapeau passé à `fn_v_MergePositions` : `(ubiU8)(drapeaux & 0x800)`, toujours 0 ; la translation de base tournée est donc toujours retirée | `(drapeaux & 0x800) != 0` |
| `fn_p_stCreateIntermediateAnimation` | 0x18c340 | `src/ai_engine/interpol.c` | tâches de morphing de 38 octets en partie non remplies (pile recopiée dans le tas) ; table des transitions pleine : rend NULL sans libérer l'animation (fuite) | initialiser ; libérer |
| `fn_v_InterpolBetweenKeys` | 0x18d970 | `src/ai_engine/interpol.c` | la branche t == 0 / 0x40 / 0x2000 reteste le bit 0x40, déjà vrai : le cas « repère d'échelle de la clé » est du code mort | tester un autre bit |
| `fn_p_vStaRealloc` | 0x15c0c0 | `src/ai_engine/memory.c` | zone libre plus bas : copie la NOUVELLE taille (lecture au-delà de la zone quand elle grandit) ; zone agrandie alors que la liste des zones libres est **vide** (voisine d'en dessous nulle) : lit une taille à l'adresse 0 | copier l'ancienne taille |
| `fn_vSetLevelName` | 0x197c60 | `src/ai_engine/game_loop.c` | contrôle des chiffres après « $ » (`< '0' && > '9'`) impossible ; premier nombre lu seulement si `lSubMapNumber` était déjà non nul | `||` ; lecture inconditionnelle |
| `fn_v_EngMain_GlobalInitBeforeCreateFrame` | 0x17a990 | `src/main/init.c` | sans « : » dans le chemin, `strncpy` de longueur -1 et écriture de `szDirectory[-1]` | gérer l'absence de « : » |
| `fn_bTestSamePosition` | 0x18bf00 | `src/ai_engine/interpol.c` | déréférence les entrées nulles des canaux sans numéro (page 0) | ignorer ces canaux |
| `FIL_fn_bValidatePath` | 0xa6120 | `src/fil/fil.c` | chemin commençant par « \ » : la boucle s'arrête après `chdir("\\")`, les niveaux suivants ne sont ni créés ni visités | avancer au niveau suivant |
| `FIL_fn_vSaveGFInFile` | 0xa2970 | `src/fil/fil.c` | une suite qui atteint la fin de la composante est écrite avec un octet de moins | |
| `GLI_vSetFog2` | 0x125650 | `src/gli/gli_fog.c` | distance d'affichage inférieure à la fin du brouillard : `xFarDistance` reçoit le 4e paramètre au lieu de la fin | borner à la fin |
| `GLI_xRefreshAnimatedTexture` | 0x1776b0 | `src/gli/gli_misc.c` | sprite du monde : le facteur 0,75 ne s'applique pas à la première texture | toutes les textures |
| `GLD_bCreateDevice` | 0x12d960 | `src/gld/gld.c` | plus de place : le périphérique est rangé dans `GLD_g_a_p_stDevices[-1]` | refuser |
| `INO_fn_vReleaseAllDevices` | 0x132d20 | `src/ino/ino_dev.c` | `Release` avant `Unacquire` | l'ordre inverse |
| `INO_fn_hCreateDevice` | 0x133e50 | `src/ino/ino_dev.c` | fuite mémoire pour un type inconnu, et de l'historique quand l'association échoue | libérer |
| `GrassFx_vCreateEffectFromEIT`, `SAV2_fn_vSetAValueAtIndex` | 0xfcd40, 0x1a1470 | `src/fx/fx.c`, `src/sav2/sav2.c` | écriture dans un bloc NULL si l'allocation échoue | tester l'allocation |
| `TFMT_pszReadNextChar` | 0x1b9f40 | `src/tfmt/tfmt.c` | après une commande « /L » (fin de ligne), une commande qui la suit immédiatement est lue avec « / » pour lettre, et sa valeur est sautée sans être traitée (les autres enchaînements de commandes sont lus normalement) | lire la commande suivante |
| `SAV2_fn_bReadAllFromDisk`, `SAV2_fn_bReadHeaderFromDisk` | 0x19ea80, 0x19f7d0 | `src/sav2/sav2.c` | le tampon de décodage de 1 024 octets n'est jamais agrandi en lecture (il l'est en écriture) : un contenu de plus de 1 024 octets déborde (ceux du jeu font ~510) | agrandir comme en écriture |
| `SAV2_fn_bReadAllFromDisk`, `SAV2_fn_bSaveAllOnDisk` (tableaux de vecteurs) | 0x19f4fc, 0x1a086c | `src/sav2/sav2.c` | pour chaque vecteur, N × 12 octets copiés au lieu de 12 (débordement ; symétrique, le jeu n'en utilise pas) | 12 octets par vecteur |
| copie des valeurs (lecture et écriture) | — | `src/sav2/sav2.c` | les chaînes de 2 ou 4 octets sont retournées, les vecteurs jamais : sur Mac, noms de 1 ou 3 caractères à l'envers et vecteurs gros-boutiens, fichiers incompatibles avec le PC | même conversion que le PC |
| `SAV2_fn_bSaveAllOnDisk` | 0x19fae0 | `src/sav2/sav2.c` | tampon perdu (fuite) si le nom fait 10 caractères ou plus ou si `fopen` échoue ; `Reserve` n'agrandit qu'une fois de 1 024 octets ; heure de `GetLocalTime` lue mais inutilisée ; en-tête en mémoire laissé retourné après l'écriture | libérer ; agrandir autant que nécessaire ; rétablir l'en-tête |
| `fn_InsertCutPoint` | 0x91bb0 | `src/cam/lnk_cutpoint.c` | compteur de la boucle de décalage sur 8 bits : avec un rang 0, la boucle ne finit pas (les appelants passent toujours ≥ 1) | compteur entier |
| `fn_p_stReadAnalogJoystickMario` | 0x5d0e0 | `src/cam/cam_joystick.c` | les deux codes de triche appellent `fnRandomPad` ([3]) ; `fnInvertPad` ([2]) n'est jamais appelé | appeler [2] pour le second |
| `MAT_fn_vInitTransformationAndType` | 0x5520 | `src/mat/mat.c` | bases par défaut J = (0,0,1), K = (0,1,0) : repère indirect | J = (0,1,0), K = (0,0,1) |
| `JR_GetABCForInterpolation` | 0x124520 | `src/mth/mth.c` | « norme » = √(x² + y² + 2z) | √(x² + y² + z²) |
| `fn_xIntersectSegmentWithRepositioningSuperObject` | 0x1d1390 | `src/int/int_pick_v7.c` | `!bits & 0x200` toujours faux : l'acteur n'est jamais écarté | `!(bits & 0x200)` |
| `fn_hGetClosestPersoInSector` (critères 158 à 165) | 0x48820 | `src/ai_fn1/closest_v7.c` | la direction normée écrase la position, la distance est prise entre la direction et la position | distance entre les deux persos |
| `MEC_fn_vClimbObstacleManagement` | 0x150330 | `src/mec/mec_obstacles_v7.c` | test « mur d'escalade à une face » et branche « obstacle sans mur » inatteignables ; `sqrt` inutile | — |
| `SAI_fn_bRestoreAnElementFromList` | 0x164d30 | `src/sai/sai.c` | booléen : `*p &= ~v; *p \|= v` avec la valeur sauvée : un bit sauvé à 0 n'est jamais remis à 0 | effacer le masque puis poser la valeur |
| `SAI_fn_bInsertAnElementInList` | 0x164f10 | `src/sai/sai.c` | `memset` de l'élément même si l'allocation a échoué | sortir sur échec |
| `fn_vInitAllEvents` | 0x195c10 | `src/pla/pla_events.c` | sans état courant, sort sans rétablir le mode mémoire forcé en « fixe » | rétablir |
| `GAM_fn_vAskToChangeLevel` | 0x1973c0 | `src/gam/gam_level.c` | contrôle du numéro de sous-carte `c < '0' && c > '9'` jamais vrai : l'erreur 24 n'est jamais signalée | OU |
| `fn_vSendOneModuleToViewPort` | 0x1d0260 | `src/hie/send_module_v7.c` | les deux sorties anticipées ne rétablissent pas l'alpha global | rétablir |
| `GAM_fn_bLoadBitmapForAGO` | 0x196160 | `src/gam/gam_ago.c` | copie à largeur paire jamais libérée quand tout réussit (fuite) | libérer |
| `FIL_fn_vLoadTGAFromFileWithoutInvertPicture` | 0xa67d0 | `src/fil/fil.c` | format refusé : fichier non fermé ; types 2, 3, 10 : palette sautée en entrées et non en octets ; image en mémoire : message d'erreur avec un nom jamais écrit | fermer ; sauter en octets |
| `fn_vFirstInitEngine` | 0x1a33f0 | `src/gam/gam_firstinit.c` | date d'enregistrement de 64 caractères sans zéro final passée à `DrawTextA` (longueur −1) | terminer la chaîne |
| `GLI_DX8_bPrepareDuplicateVertexBufferForIndexedTriangleElement` | 0x11c9b0 | `src/gli/gli_v7.c` | l'attente du bit « occupé » relit le registre et non la mémoire : boucle sans fin si le bit est posé (même motif dans `GLI_DX8_bCreateVertexBufferForIndexedTriangleElement`, 0x11ce80) | relire la mémoire |
| `GLI_DX8_bCreateVertexBuffersForRealTimeComputedEIT` | 0x11c140 | `src/gli/gli_v7.c` | allocation échouée : tampon d'index non libéré ; création du tampon d'index échouée : tampon de sommets non libéré | libérer les deux |
| `GLI_ulLoadTextureTGA` | 0x12af30 | `src/gli/gli_tex.c` | `strcpy(strrchr(nom, '.'), ".gf")` sans test d'un nom sans point | tester |
| `GLI_DX8_vApplyChangesToVerticesOfObject` | 0x11af80 | `src/gli/gli_v7.c` | boucles « faire tant que » : un sommet écrit même pour un élément sans sommet | tester avant |
| `TFMT_pszReadNextChar2` | 0x1b8f30 | `src/tfmt/tfmt.c` | teste `'/' + 1 == 'E'` au lieu du caractère suivant : la commande E n'est jamais reconnue | `szText[index + 1]` |
| `TXT_vDrawString` | 0x16a2a0 | `src/txt/txt_draw.c` | ligne recopiée sans borne dans `TXT_g_szLineBuffer[300]` : une ligne plus longue écrase les globales suivantes | borner |
| `WAT_vSetVertexBuffer` | 0x121610 | `src/wat/wat.c` | tests de format indépendants : les formats à poids de mélange avancent trop (XYZB1 de 8 octets au lieu de 4, XYZB3 de 20 au lieu de 12) | tests exclusifs |
| `WAT_bInit` | 0x121b20 | `src/wat/wat.c` | échec de la première texture : rend 0 sans `WAT_vClose`, palettes non libérées | libérer |
| `fn_vDemoReadCompressedTransform` | 0x19b8a0 | `src/demo/demo.c` | flottant trop grand : la mantisse de repli 1023 est décalée de 13 bits et vaut 0 | mantisse 1023 |
| `CINE_CheckEndCineActor`, `fn_vStopEngineCinematics` | 0x1a9e60 | `src/cine/cine.c`, `src/ai_engine/cine_v7.c` | en fin de cinématique, teste le réflexe **de début** (+0x138, `p_stReflexBegin`) au lieu du réflexe de fin (+0x148) | réflexe de fin |
| `fn_vTreatDynamicHierarchyOfPlatForms` | 0x1ad660 | `src/hie/hie_dyn_v7.c` | `ulCustomBits == 0x00100000` (égalité stricte) au lieu du seul bit, comme sa fonction sœur | `& 0x100000` |
| `fn_vTreatDynamicHierarchy` | 0x1ad800 | `src/hie/hie_dyn_v7.c` | boucle des plates-formes : la caméra testée est `hSO` et non le fils | le fils |
| `fn_vSetDataPathsInBinaryMode` | 0x1a3c20 | `src/ai_engine/paths_v7.c` | compare l'adresse du tableau `DPT_g_a_cDataPaths` à NULL : le chemin « GameData » n'est jamais posé | tester le premier caractère |
| `fn_vPartiallyDestroyHierarchy` | 0x1b4800 | `src/ai_engine/objects.c` | refait le test « dans le fixe » après la libération : relit un objet libéré, et désinitialise une seconde fois un acteur du fixe | tester avant de libérer |
| `GLI_fn_vBlitSurfaceForBlitInBackBuffer` | 0xee5c0 | `src/gli/gli_2d.c` | `DrawPrimitiveUP` reçoit un pas de sommet nul ; sans effet sous IndirectX (qui le remplace par la taille du format), mais un vrai Direct3D répéterait le premier sommet | passer la taille du sommet |
| `fn_vLaunchEngineCinematics` | 0x1a9750 | `src/cine/cine.c` | `bKeepCustomBit16/15` = octet bas de `ulCustomBits & 0x10000 / 0x8000` : toujours 0 | tester le bit (`!= 0`) |
| `PLA_fn_vDoFrame` | 0x193620 | `src/pla/pla_anim.c` | l'image tirée d'une animation secondaire n'est jamais remise : elle reste pour les éléments suivants du même canal | la remettre pour chaque élément (supposé) |
| `fn_BackMode` (manette à courbe) | 0x867a0 | `src/cam/cam_shooter_modes.c` | coin haut gauche du viseur depuis la position non lissée, coin bas droit depuis la position lissée (l'autre branche part de la même position) | même position pour les deux coins |
| `fn_vDrawKeyRedefinitionPage` | 0x1c8dc0 | `src/m2d/m2d_pages.c` | commande d'un type hors 1 à 3 : tampon de ligne non réécrit, affiche la ligne précédente (ou la pile pour la première) | ligne vide |
| `fn_vInitLoadPage` | 0x1c3c60 | `src/m2d/m2d_init.c` | sauvegarde illisible : en-tête et date repris de la précédente (tampons jamais initialisés, retour de lecture ignoré) | entrée vide ou ignorée |
| `fn_vDrawSavePage` | 0x1c7890 | `src/m2d/m2d_pages.c` | une ligne du clavier commencée est dessinée jusqu'au bout, au-delà du zéro final de la chaîne des caractères | s'arrêter au zéro |
| `GLI_DRV_vDoMultiTextureSelection1`, sélections opaque et transparentes | 0xf1a20, 0xf5600, 0xf6d70, 0xf8e00 | `src/gli/gli_v7.c`, `src/gli/gli_v8.c` | test « brouillard changé » toujours vrai pour des paramètres non nuls : `GLI_vSetFogParams` rappelée à chaque fois (appels redondants, sans autre effet) | ne renvoyer que s'ils ont changé |
| `GLI_DRV_vSendBackgroundOpaqueSpriteWithUV` | 0x1077d0 | `src/gli/gli_v8.c` | remise à 0 de la profondeur avec le compteur déjà avancé de 4 : touche les 4 sommets suivants ; à 1000, écrit les sommets 1000 à 1003 (au-delà de la capacité logique de 1000, mais dans le tampon alloué de 4000) | remettre les sommets du sprite dessiné |
| `GLI_DRV_vFlipDeviceWithSyncro` | 0x1008d0 | `src/gli/gli_v8.c` | table de 60 fréquences : initialisation et minimum sur 59 cases ; la dernière est écrite mais jamais lue | 60 cases |
| `AGO_vAddParticle`, type 23 | 0xf398 | `src/ago/ago.c` | la position décalée le long du vecteur est calculée puis écrasée : la particule naît autour de l'origine | garder le décalage |
| `AGO_vAddParticle`, types 30 et 55 | 0xfc60, 0x1065c | `src/ago/ago.c` | boucle `n != 0` sur un compte issu d'un réel : avec une taille négative (30) ou y < −1 (55), environ 2³² tours | `n > 0` |
| `PLD_fn_vLoadLevel` | 0x161f1c, 0x162060 | `src/pld/pld_load.c` | un perso du fixe qui n'est pas un perso donne un objet moteur nul, dont `h_3dData` est lu à l'adresse 0 (jamais le cas avec les données du jeu) | tester le type |
| `PLD_fn_vLoadLevel` / déchargement | 0x1622f0, 0x160ac8 | `src/pld/pld_load.c`, `src/pld/pld.c` | la banque de sons d'un acteur est chargée selon le bit 0x01 de `ucOptional` et déchargée selon le bit 0x02 : banque jamais déchargée, ou déchargement d'une banque jamais chargée, selon les données | le même bit |
| `SCT_fn_vSendSectorWhereIAmToViewportWithMirror` | 0x1680e4 | `src/sct/sct_mirror.c` | un seul miroir rendu par reflet, mais tous les miroirs affichés avec l'IPO et le choix « rendu dans une texture » du premier (visible avec plusieurs miroirs) | les valeurs de chaque miroir |
| `GLI_xSendListToViewport` (reflets) | 0x117834 | `src/gli/gli_v8.c` | les données Direct3D sont lues au mot +0x2c du nœud (dans sa copie de matrice) au lieu de l'élément ; pour l'étage de reflet k, coordonnées et texture prises sur l'étage 0 | +0x2c de l'élément ; étage k |
| `GLI_DX8_bCreateVertexBufferForIndexedTriangleElement` | 0x11cc70 | `src/gli/gli_v7.c` | attente du bit « occupé » sans relecture (boucle sans fin) ; tampons et bloc non libérés sur plusieurs échecs | relire ; libérer |
| `GLI_fn_vPrepareInitArrayOfGeometrics` | 0x11f350 | `src/gli/gli_v7.c` | bit « création en cours » laissé posé après un succès (sans effet) ; deux compteurs de sommets seulement : au-delà, écriture dans les jetons du nuanceur | effacer ; borner |
| `fn_vComputeGeometricJobs` | 0x18e930 | `src/ai_engine/anim_deform.c` | si `MOR_fn_hGetMorphedObject` rend NULL, l'objet géométrique est lu à travers le pointeur nul | passer au canal suivant |
| `fn_vComputeDeformation` | 0x18eeb0 | `src/ai_engine/anim_deform.c` | tableau de 5 000 octets sur la pile, `memset` sur le nombre de points sans borne | borner |
| `fn_vComputeNewVerticesForNode` | 0x128250 | `src/gli/gli_shadowvol_v9.c` | tableau de 505 réels sur la pile, boucle sur le nombre de points sans borne | borner |

Cas douteux, non marqués « sic » : `CAM_fn_vComputeSpeed` (un écart à la distance minimale > 1 divise la vitesse
angulaire, < −1 la multiplie) ; `COL_fn_vCollideStaticSphereWithStaticAlignedBox` (0x97650 : le point de contact
passe dans le repère monde par la seule translation) ; `fn_vAddSubdivisionToAll` (0x1d06e0 : le drapeau 0x400,
choisi selon le nombre de points, est ensuite posé sans condition) ; `GLI_xSendObjectElement` (0x1194e0 : ligne 1 de
la matrice des sprites mise à 0 avec une échelle, sans effet car jamais utilisée) ; `GAM_fn_bInitSoundTypes`
(0x1aff60 : le type menu reprend les rappels du troisième type) ; `WAT_vSpreadImpulse` (0x120b20 : pas d'une ligne
fixé à 512 quelle que soit la taille de texture) ; `fn_vDisplayInGameMenu2D` (0x1c3ea0 : textes de confirmation de
sortie en anglais écrits en dur, non localisés) ; `fn_p_stCode4FormateTexte` (0x5acb0, cas 535 : même valeur
découpée en jours, année = v/372, et en millisecondes, heures sans modulo 24 ; tampon `sprintf` de 8 octets).

Vague 11 (fonctions écrites après le squelette natif) :

| Fonction | Adresse | Fichier | Ce que fait l'original | Ce qui était sans doute voulu |
|---|---|---|---|---|
| `AGO3_Transition::DisplayLoadingMessage` | 0x25120 | `src/ago/ago3_v11.c` | `sprintf` du message **avant** le test `szText == NULL` | tester d'abord |
| `WaterFx_vAddObjectEIT` | 0x1224c0 | `src/fx/fx.c` | écrit +0x70 à +0x78 sans tester le résultat de `new` | ne rien faire si l'allocation échoue |
| `FireFx_vAddObject` | 0xfb790 | `src/fx/fx.c` | ajoute un objet nul à la liste si `new` échoue | idem |
| `AGO2_DisplayAuraStorm` | 0x18e40 | `src/ago/ago2_v11.c` | partie fractionnaire : troncature signée relue en non signé (une valeur négative donne ≈ 2³²) | `x − (float)(int)x` |
| `AGO3_DigitalScoreDisplay::DisplayScore` | 0x273c0 | `src/ago/ago3_v11.c` | indice d'icône non borné ; chiffre déroulant ≥ 10 lu hors de la table | borner |
| `GLI_DRV_xSendElementTIToClip_TRIANGLES` | 0x116db0 | `src/gli/gli_v11.c` | boucles d'alpha en `do…while` : 2³² tours avec 0 sommet ; couleur écrite au mot 6 même sans normale (pas de 4 mots) | `while` ; mot selon le format |
| `GLI_DX8_vUseCurrentLightSet` | 0x115b80 | `src/gli/gli_v11.c` | lit le type avant de tester le rang : une case au-delà de la table quand rien ne convient | tester le rang d'abord |
| `GLI_vSendObjectToLights` | 0x101bf0 | `src/gli/gli_v11.c` | tableau local de 50 drapeaux non borné par `lNbLights` | borner |
| `fn_vDisplayAll` | 0x19d880 | `src/ai_engine/display_v11.c` | un chemin de sortie (même joueur sur toutes les fenêtres, fenêtre ≠ 0, sans caméra de mise au point) ne rend pas le sémaphore de dessin (probable) | le rendre avant de sortir |
| `AGO_vDisplayPart` | 0x15790 | `src/ago/ago.c` | sans matériau, sort sans retirer le décalage d'oscillation (types 7, 8, 11) ; vecteur « côté » (−dy, dz, 0) pour les quartets 4 et 5 (sic ?) ; `rand()` ignoré (type 32) | retirer le décalage ; (−dy, dx, 0) |
| `AGO_vAddParticleContd` | 0xb6a0 | `src/ago/ago.c` | type 71 : amplitude de taille nulle (0,3·x − 0,3·x) ; type 163 : extrémité écrite dans la particule d'indice `AGO_g_ulNbParts` (hors du tableau quand il est plein) ; `rand()` ignoré (2023, 2028) ; vecteurs de l'appelant récrits (2023, 2028, 3031, 3252, 3102) | — |
| `CreateType3AGO` | 0x119a0 | `src/ago/ago.c` | tirage dans [−UV1[2], 0] : amplitude non doublée (sic ?) | [−UV1[2], UV1[2]] |
| `fn_ulDetermineUsefulDT` | 0x1aa9e0 | `src/ai_engine/engine_v11.c` | moyenne sur `ulCount + 1` cases (dont la prochaine à remplir) tant que moins de 5 durées ; résultat de `ceil` inutilisé | `ulCount` cases |
| `fn_lLoadSnappedPictureFileNames` | 0x1a5400 | `src/ai_engine/menu_v11.c` | revient au début quand `GAM_g_lCurrentSnapShot` vaut 100 au lieu de tester le nombre de photos : au-delà de 100 photos, écrit hors du tableau ; recherche jamais refermée | borner ; refermer |
| `fn_uiGetSomeBytes` | 0x1cd590 | `src/ai_engine/engine_v11.c` | avec `ulSize` = 0, rend `p_ulBuffer[-1]` | rendre 0 |
| `FIL_fn_vSaveBMPInFile` | 0xa0b90 | `src/fil/fil.c` | échange rouge et bleu dans l'image de l'appelant, qui reste inversée | travailler sur une copie |
| `fn_vOneTrame` | 0x15e950 | `src/main/main.c` | `FrameRateLimit` nul : `divwu` par zéro (garde à 0 dans le C, pour les hôtes où la division fait une exception) | garde |
| `PLD_fn_vLoadFix` | 0x1629a0 | `src/pld/pld_fix.c` | l'alignement avant les langues ajoute toujours 4 − (adresse & 3), soit 4 octets quand l'adresse est déjà alignée ; un nom de 30 caractères lu puis ignoré | `(4 − (a & 3)) & 3` |

Vague 12 :

| Fonction | Adresse | Fichier | Ce que fait l'original | Ce qui était sans doute voulu |
|---|---|---|---|---|
| `DrawToby` | 0xec5c0 | `src/gli/toby_v12.c` | direction B − A divisée par le **carré** de sa longueur : la largeur du ruban dépend de la longueur du segment ; le tampon est repris de zéro (DISCARD) dès 4 sommets présents (condition reproduite, non marquée) | `1/sqrt(len²)` |
| `GLI_vSendEITToSpriteGenerator` | 0x112450 | `src/gli/gli_v12.c` | 4ᵉ composante des sommets de la face locale jamais écrite, puis interpolée (reste de pile ; mise à 0 dans le C) | l'écrire |
| `GLI_fn_vCreateSpecialValueForElementOfObject` | 0x11d860 | `src/gli/gli_v12.c` | chemins d'erreur : libèrent sur `NbUVSets` au lieu de `NbStages`, sans test de nul ; fuite si le verrouillage des index échoue ; objet lu avant d'être testé ; écriture par des pointeurs non initialisés si le matériau a plus d'étages que `NbStages` (non reproduit) | — |
| `GLI_vDisplayLifeBars` | 0x1065b0 | `src/gli/lifebars_v12.c` | le compte de sommets avance toujours de 16 (8 à 16 dessinés) ; rallonge réduite d'une longueur X × échelle Y (moins sûr) ; cadran écrit à l'adresse lue avant le second `Lock` ; échec de verrouillage : brouillard non rétabli (aussi dans les barres du boss) | ajouter le nombre dessiné |
| `GLI_vDisplayBigBossLifeBars` | — | `src/gli/lifebars_v12.c` | compteur à 0 : le 4ᵉ quad (chiffre 1) est écrit mais pas dessiné | — |
| `fn_vInitMenuPages` | 0x1c1540 | `src/m2d/m2d_v12.c` | `ulNbLines` de la page du message remis à 0 deux fois, celui du récapitulatif jamais | `pages[Recap].ulNbLines = 0` |
| `fn_bEnumDeviceCallback` | 0x1332e0 | `src/ino/ino_ffb.c` | un périphérique d'un autre type est créé puis jamais libéré | `Release` |
| `FIL_fn_vLoadJPGFromFileWithoutInvertPicture` | 0xa2fd0 | `src/fil/fil.c` | après une erreur de la libjpeg (longjmp), pas de `jpeg_destroy_decompress` (fuite) | le détruire |
| `C_WaterFx::Init` | 0x1235a0 | `src/fx/fx_v12.c` | boîte : X et Y sur tous les points, Z du premier seulement ; tampon d'index plus grand que la bande écrite (signalés, peut-être voulus) | — |

Vague 13 :

| Fonction | Adresse | Fichier | Ce que fait l'original | Ce qui était sans doute voulu |
|---|---|---|---|---|
| `AGO3_FistSmoke::Init`, `AGO3_TurningFistSmoke::Init` | 0x2d090, 0x2deb0 | `src/ago/ago3_init_b_v13.c` | l'indice de sprite revient à 0 après 64, mais chaque côté n'a que 50 sprites : les sprites 50 à 63 du côté 0 écrasent ceux du côté 1, ceux du côté 1 dépassent l'objet | revenir après 50 ; **corrigé en natif** (indices modulo 50 : débordement qui écrasait la table de méthodes de l'objet voisin) |
| `AGO3_DigitalScoreDisplay::Init` | 0x27fd0 | `src/ago/ago3_init_b_v13.c` | +0x48 (`ulNbDigits`) reçoit la coordonnée Z puis est aussitôt écrasé par un drapeau 0/1 : le fond (≥ 3 chiffres) n'est jamais dessiné après Init | deux champs distincts |
| `AGO3_CustomRipple::Init` | 0x25e80 | `src/ago/ago3_init_a_v13.c` | trois `bt eq` sur le même test `X == 0` : un axe (0, y, z) tue l'effet | tester le vecteur nul (X, Y, Z) |
| `AGO3_Smoke::Init` | 0x2fe20 | `src/ago/ago3_init_a_v13.c` | `rand()` tiré puis remplacé par la constante 40 | — |

Vagues 14 à 16 :

| Fonction | Adresse | Fichier | Ce que fait l'original | Ce qui était sans doute voulu |
|---|---|---|---|---|
| `GLI_DRV_bGetBackBufferInStretched24BppFormat` | 0xff480 | `src/gli/gli_v14.c` | bandes de centrage calculées sur H − H × (hauteur / largeur de l'affichage) : H au lieu de la largeur demandée (identique pour une vignette carrée) ; colonne de droite non couverte ; tampon d'image obtenu par `GetBackBuffer` jamais rendu (`Release`, fuite d'une référence à chaque capture) | la largeur ; `Release` |
| `GLI_fn_hInitialize3DEnvironment` | 0x1013a0 | `src/gli/gli_v14.c` | un échec de `GetBackBuffer` rend 0 (« réussi ») sans lire la fréquence ni les capacités | rendre 1 |
| `Mmg_fn_vInitSpecificBlock` | 0x15d580 | `src/mmg/mmg.c` | mode « remplissage » : 2 mots retirés de la taille, mais le remplissage commence au 5ᵉ mot : il déborde de 2 mots après la fin du bloc | commencer au 3ᵉ mot (ou retirer 4 mots) |
| `fn_b_WinMain_CreateMainWindow` | 0x17bb00 | `src/main/main_v16.c` | `if (MAIN_g_hRestoringDataBitmap == NULL) MAIN_g_hRestoringDataBitmap = NULL;` : sans effet | libérer l'image si elle existe, puis la remettre à NULL |
| `WinMain` | 0x17bce0 | `src/main/main_v16.c` | « English » copié dans une variable puis comparé à French, Spanish, Italian, German : seule la branche anglaise des textes de secours peut s'exécuter (traduction espagnole de « Pause » : « Rotura ») | la langue choisie |
| `fn_p_stListSelect` | 0x77130 | `src/ai_interp/lists.c` | la liste résultat est recopiée sur n × 4 + 8 octets lus dans la pile au-delà de la liste de travail (reproduit) | copier la taille de la liste |
| `AGO3_SwirlingBubbles_vProcess` | 0x2a640 | `src/ago/ago3_meth_c_v22.c` | tête de file `(tête + 1) & 0x200` au lieu de `& 0x1ff` (retombe à 0 ou vaut 512 ; Display lit alors après la fin de l'objet) ; `and.` bit à bit au lieu de `&&` (la position n'avance qu'un sous-pas sur deux) ; suspect : 4 places réservées par sous-pas pour 2 bulles | `& 0x1ff` ; `&&` |
| `AGO3_LightExplosion_vProcess` (suspect) | 0x291b0 | `src/ago/ago3_meth_c_v22.c` | alpha de la première série négatif entre 0,75 s et 1 s, rayons toujours dessinés | borner l'alpha |
| `AGO3_GrowingUVAnimatedFireBall` Display / Process mobile | 0x30450 / 0x30630 | `src/ago/ago3_meth_b_v22.c` | Display n'utilise pas l'image de la planche 4×4 calculée par Process (animation jamais visible) ; montée de la version mobile (0,15 × âge par trame) probablement dépendante de la fréquence d'images | utiliser l'image calculée ; multiplier par dt |
| `AGO3_FistSmoke` / `AGO3_TurningFistSmoke` | 0x2c990, 0x2d7c0, 0x2da30 | `src/ago/ago3_meth_d_v22.c` | taille et transparence lues sur le seul plus ancien sprite ; TurningFistSmoke lit la disposition des anneaux de FistSmoke (jamais remplie par son Init), ses points intermédiaires (+0x200) ne sont jamais dessinés ; indices modulo 64 ou 50 selon la fonction (débordement de l'objet côté 1) ; indicateur « dessous » écrit par anneau, lu par point ; grossissement 0x3f999999 au lieu de 1,2f | — |
| Ondes des poings (`AGO3_WaveEnvelopedFist`, `…Fist2`) | 0x2c990–0x2f9b0 | `src/ago/ago3_meth_d_v22.c` | points intermédiaires d'une entrée éteinte dessinés ; WaveEnvelopedFist ne borne pas l'indice du profil de taille (Fist2 le borne à 50) | borner |
| `AGO3_HurricaneUpper_vProcess` | 0x2b460 | `src/ago/ago3_meth_e_v22.c` | lit `radii[25]`, au-delà de la table de 25 rayons (dernier étage énorme) ; premier étage `(premier + 24) & 0x18` au lieu de `% 25` ; test `== 25` impossible | `% 25`, borne 24 |
| `AGO3_LinkChainComputing_vDisplay` | 0x24520 | `src/ago/ago3_meth_e_v22.c` | boucle jusqu'à `ulNbPoints2` compris : un point lu au-delà du tracé | `<` |
| `AGO3_CanRipple` Display / Process | 0x2ad50 | `src/ago/ago3_meth_e_v22.c` | base prise sur l'axe `ulAxis` mais hauteur toujours écrite dans Z ; supposé : nouvel anneau à hauteur absolue au lieu de relative | écrire sur `ulAxis` |
| `AGO3_Snowboard_SnowEffect_vDisplay` | 0x26570 | `src/ago/ago3_meth_e_v22.c` | ne dessine que si un matériau d'icône est imposé (+0x2c) mais dessine avec le matériau de base (+0x14) ; parcours depuis +0x95c sans revenir au début (sans effet : toujours 0) | — |
| `AGO3_ScrollMatUV_vProcess` | 0x2c000 | `src/ago/ago3_meth_e_v22.c` | courbe hors de 0 à 3 : valeur UV non initialisée | valeur par défaut |
| `AGO3_Transition_vProcess` | 0x25340 | `src/ago/ago3_meth_a_v22.c` | vecteur passé à la particule 262 : seul X initialisé (Y et Z non lus pour ce type) | — |
| `GLI_vDrawWorldQuadWithUVsAndFade`, `…AndAlpha`, `GLI_vDrawWorldQuadWithUVs` | 0x10b6f0, 0x10bd80 | `src/gli/gli_quads_v22.c` | l'ancien masque de dessin est remis dans `xMaterialType` du matériau et non dans le masque : `ulDrawMask` reste à 0xFFFFFBFF ; le nom décoré de 0x10bd80 annonce 9 réels, la fonction en lit 8 | remettre le masque |
| `fn_vManageMenu2D` (page de chargement, menu en jeu) | 0x1bf420 | `src/m2d/m2d_manage.c` | Entrée demande la confirmation même quand la liste des sauvegardes est vide ; après « oui », lit l'entrée 0 (nom vide ou périmé), ignore l'échec de la lecture et charge `stFixed.szLevelName`, vide si aucune sauvegarde n'a été écrite ni lue dans la session | ignorer Entrée sur une liste vide (la ligne « Continue » du menu de démarrage est, elle, grisée) |
| `MNC_fn_hOpenAreaFile` (statique, appelée par `MNC_fn_pcLoadAreaWithAllocator` 0x15dbb0) | — | `src/mnc/mnc.c` | fichier de niveau absent du dossier et de la racine du CD : boucle sans fin sur `fn_TestTheCDLabel` (qui ne fait que relire Ubi.ini) ; seuls les `.ptr` affichent « Please insert the CD » | message, puis abandon |

## 2. Lectures de mémoire non initialisée (comportement indéfini)

L'original lit une variable locale jamais écrite, ou recopie de la pile jamais remplie. Sur la vraie machine, la
valeur est ce que la pile contenait. Le code de référence met ces variables à **zéro** (avec un commentaire) quand
cela ne change rien au comportement défini ; sinon le banc les classe comme écarts propres au banc.

- **Arc ajouté par `WPG_fn_hBuildOrderedPathFromAtoB`** (0x6e380, `src/wp/wparclst.c`) : le poids et les capacités
  de l'arc copié (r1+72, r1+76) ne sont jamais écrits ; pour un chemin d'un seul nœud (arc direct A → B), l'arc
  A → A ajouté à la fin reçoit des restes de pile. Mis à zéro dans `src/` (vague 10, greffe sur Wood_19).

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
- **`MAT_fn_vCompose`** (0x6f90) : quand la destination est aussi une source, calcule dans un tampon de pile qu'il
  ne remplit en entier que pour des types valides ; pour un type invalide (0 ou ≥ 9), recopie quand même les
  84 octets. Sans effet en jeu ; cause des échecs instables au banc de `MEC_fn_vDynamicComputeAbsoluteMatrix` et
  `MEC_vTurnAroundZAxis` (le banc tire le type au hasard).
- **`fn_vBinary_LoadLevelFileAndSetEngineFields`** (0x1a3050) : relit la valeur sauvée de la fenêtre 4, écrite
  seulement s'il y a plus de 4 joueurs. Mise à zéro dans `src/`.
- **`usnd::CVar::CVar(const char *)`** (0x244c40, bibliothèque son) : range dans l'objet (+21) un octet de pile jamais
  écrit ; vu en rejouant `GAM_fn_bInitSoundTypes` (la valeur dépend des appels précédents).
- **`ComputePixelWidthAndHeightOfString`** (0x16a760) : tampon de paramètre de 8 octets ; un paramètre de `\w`, `\h`
  ou `\z` de 8 caractères ou plus écrase un temporaire (les textes du jeu en ont 1 à 3).
- **`GLI_DRV_vFlipDeviceWithSyncro`** (0x1008d0, premier échange) : `GetDisplayMode` du périphérique D3D8 (couche
  DirectX du jeu, hors fragment principal) se résume à `return D3DERR_INVALIDCALL` (0x8876086c) sans rien écrire ;
  la fréquence d'affichage est donc lue dans le champ `ulRefreshRate` d'une structure de pile jamais remplie (72(r1)),
  presque jamais nul : `GLI_g_xRefreshRate` et les 60 fréquences mesurées reçoivent un entier quelconque (en jeu, une
  adresse de code laissée dans la pile : 0x1114d94, soit 1,79e7 Hz) au lieu de 60. Conséquence : une mesure n'est
  retenue que si elle dépasse 10 % de cette fréquence (jamais), la table garde la valeur quelconque et l'attente
  active (1/durée > minimum + 20 %) ne se déclenche jamais : pas de limitation de cadence en pratique. Écart
  propre au banc (contenu de la pile) dans la capture snap_v9 0110ed90_0 ; `src/` lit aussi la structure non remplie.
- **`fn_b_WinMain_CreateEngineView`** (0x17b960) : les attributs du périphérique (`GLD_tdstDeviceAttributes`, 96 octets
  en pile à 80(r1)) ne sont écrits qu'aux champs +0x1c à +0x34 ; `GLD_bCreateDevice` écrit +0x00 à +0x14 puis recopie
  les 96 octets dans le périphérique alloué : +0x38 à +0x5f (dont `lWindowLeft`/`lWindowTop`) y reçoivent des restes de
  pile (0x6f3968, 0x6bd6e0…). Mis à zéro dans `src/` (`memset`) ; écart propre au banc dans la capture snap_v9
  01189e20_0 (octet +0x39 du périphérique).

## 3. Valeurs rendues qui ne correspondent pas au nom

Fonctions dont le nom promet un résultat que l'original ne calcule pas (la valeur rendue est ce qui reste dans r3
ou f1), ou qui rendent une valeur malgré un préfixe « v ». Le code de référence le note fonction par fonction.

- Préfixe de résultat mais rien de rendu : plusieurs fonctions de HIE (`src/hie/hie.c`), `GEO_xReinitZFarTransparencyLevel` (0xe6e90,
  `src/geo/geo_zfar.c`) et deux fonctions de `src/geo/geo.c`, deux fonctions de SND qui rendent leur argument (`src/snd/snd.c`,
  0x1e65b0, 0x1e65f0), `GLI_xSetMaterialTextureScrollingOnOff` (f1 non défini), `GLI_lSendVisualSetToViewport…`
  (r3 sans signification).
- Préfixe « v » mais une valeur rendue : `fn_vNomALaCon`, `fn_vNomALaCon3` (`src/ai_engine/divers.c`).
- `GAM_g_szRootDirectory` (0x24beb8) : lue aussi comme un octet isolé par une fonction de l'IA (`functions6.c`).

## Données du jeu

- **Somme de contrôle du fixe dans les niveaux Mac** : `PLD_tdstLevelHeader.ulFixChecksum` vaut une valeur différente
  dans chaque niveau Mac (menumap 0x0a0008cf, intro_15 0x0a286957, wood_11 0x09f8b113…) et jamais la somme de
  fix.lvl (0x0a0eae15) : les niveaux refabriqués pour le Mac n'ont pas été remis à jour. Le jeu affiche seulement
  « level checksum doesn't match with fix checksum !!! » (`PLD_fn_vLoadLevel`) et continue.
- **tower_30, version PC** : l'élément de collision `COL_tdstElementIndexedTriangles` à 0x1070a8 de la zone du niveau
  a 7 340 faces, mais sa liste `d_xListOfFacesEdges` n'a que 12 574 entrées (au lieu de 3 × 7 340) et déborde sur
  `d_stListOfEdges` (4 191 arêtes) : le jeu PC lit des réels comme index d'arêtes (jusqu'à ±32 760) dans
  `COL_fn_vCollideStaticSphereWithFaceEdge` (`src/col/col.c`). Les données Mac, refaites, sont correctes (11 271
  arêtes pour le même élément). Aucun autre cas dans toutes les zones Mac et PC (vague 19). Le portage ne
  borne pas ces index et lit donc, comme le jeu PC, des réels sans rapport (10 525 index, 3 638 faces). Calculé sur le
  fichier (2026-12-23) : toutes ces lectures restent dans la zone du niveau (7,4 Mo), donc sans plantage attendu ;
  l'effet sur les collisions de ce maillage n'a pas été essayé en jeu.

## Son (usnd, Ubisoft ADPCM)

Relevé par l'étude des banques de sons (`docs/son_banques.md` §7), code du fragment Mac :
- `my_g721_dec` : la borne basse du coefficient a1 compare a2 à a2 − 960 et n'agit donc jamais.
- `unpack_input_mac` : pour une sous-trame finale de 4k + 1 ou 4k + 2 octets, le dernier mot est lu au-delà de la
  sous-trame (reste de tampon) : au plus les 2 à 4 derniers codes d'un son. Les décodeurs du portage y mettent 0.
- `GetDataSample` : le 1er échantillon de chaque canal est remplacé par le mot +8 du 1er en-tête de trame (0 en
  pratique).
- `TAdpcm::Decoder` (Mac) range deux int16 par `a | b << 16` : sur un processeur gros-boutiste, l'ordre de chaque
  paire d'échantillons est inversé en mémoire, sauf traitement en aval non suivi (le PC est dans l'ordre naturel).

## 4. Restes d'autres versions (sans effet dans celle-ci)

Procédures de l'IA qui évaluent leurs arguments sans rien faire dans la version Mac 1.0.2 : langue (version PS2),
triche 679, AGO 694 à 696, mode des ombres 407 à 409, carte mémoire, affichage de segment 708… (voir
`src/ai_fn1/procedures3.c`, `src/ai_fn2/proc_interface.c`, `src/ai_fn2/proc_manette.c`, `src/ai_fn2/proc_perso.c`),
et `LNK` 0x8ffd0 (procédure vide). Les pilotes d'affichage sans effet sur Mac renvoient toujours « réussi »
(`src/gli/gli.c`).

## 5. Dépendances à l'enveloppe Direct3D du Mac (IndirectX)

Le code de référence appelle Direct3D 8 tel que l'enveloppe du Mac le traduisait vers OpenGL ; un vrai Direct3D 8 (et
l'émulation du portage, `port/glue/d3d8.c`) doit reproduire ces écarts :

- `GLI_fn_vBlitSurfaceForBlitInBackBuffer` (0xee5c0, `src/gli/gli_2d.c`) : `DrawPrimitiveUP` avec un **pas de 0** ;
  IndirectX prend la taille du format de sommets courant, Direct3D répéterait le premier sommet (quad invisible).
- `GLI_DX8_bCopyBitmapToSurface` (0xfdd50, `src/gli/gli_dx8.c`) : images 8888 (et 16 bits) des fichiers GF du Mac
  passées à `D3DXLoadSurfaceFromMemory` en **mots du PowerPC** (octets A, R, G, B), alors que Direct3D attend des mots
  petit-boutistes (B, G, R, A) ; les images 888 aussi, en R, G, B (lues par IndirectX comme un mot gros-boutiste),
  là où Direct3D attend B, G, R (corrigé le 2026-12-10, commit ef02353 : on les avait d'abord crues en B, G, R, ce
  qui échangeait rouge et bleu ; `docs/portage_natif.md`, « Lums rouges bleus »).

## Entrées retirées

- `MEC_fn_vGiObstacleManagement` (0x1515d0) : le bloc « plafond touché en un seul point » avait été déclaré
  inatteignable. C'était une condition inversée dans le C (test de type 7/8 du plafond) ; il est atteint quand tous
  les plafonds sont de type 7/8 (vague 10).

## Pour un portage

Le code de référence reste fidèle. Un portage qui veut corriger ces erreurs devrait le faire **en dehors** du code
de référence, ou derrière une option, et vérifier l'effet en jeu : certaines erreurs sont compensées ailleurs.
Les entrées de la section 1 n'ont pas toutes été observées en jeu : celles qui ne sont vérifiées qu'au banc aléatoire
restent à confirmer sur des captures.
