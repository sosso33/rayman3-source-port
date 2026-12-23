# Plan de capture des fonctions jamais capturées en jeu (2026-12-09)

*[English version](en/plan_capture.md)*

Point de départ : **728 fonctions écrites jamais capturées** après la v9. Pour chacune, le graphe d'appels inverse a été remonté jusqu'à un déclencheur (identifiant de l'IA utilisé par un niveau, action de menu, événement du jeu, type d'effet) ou jusqu'à une raison de ne jamais être appelée dans la version Mac.

**Bilan : 493 atteignables en jeu (dont une partie seulement supposée), 235 inatteignables** (à vérifier au banc aléatoire ou sur cas construits). Statut : *établi* = code lu ou données relevées ; *supposé* = déduit du graphe et des noms, à confirmer par la capture. Parmi les atteignables, 38 relèvent d'étapes établies ; parmi les inatteignables, 90 sont établies (IA absente des données, démo, variable jamais armée), les autres supposées.

## Méthode

- **Graphe d'appels** du fragment Mac (`build/functions.tsv`, désassemblage) : appels directs `bl`/`b` ; adresses de fonctions chargées par le TOC (`lwz rX,d(r2)` vers un vecteur de transition : fonction enregistrée comme rappel) ; tables de pointeurs de fonctions dans les données (entrées situées entre une adresse chargée par le TOC et la suivante). Racines : vecteurs principal et d'initialisation, vecteurs de transition présents dans les données et jamais chargés par le code (tables virtuelles C++ : jeu, AGO3, son).
- **Tables de l'IA comme déclencheurs** : procédures, fonctions, conditions, mots-clés (`build/ai_idmap.json`), et, relus dans les données du fragment : types de nœuds (`AI_g_a_fnEvalNode`, 0xf648, 42), opérateurs (0xf1bc, 29), champs (0xf284, 20 × {get, set}), types de champs (0xf374), types de variables de conception (0xf3b0), **méta-actions** (0xccf8, 13 × 20 octets : init, exécution). La table des méta-actions de `build/ai_idmap.json` est fausse (pas de 20 octets non respecté : identifiants 0 à 63 mêlés à des procédures de son) ; elle a été ignorée.
- **Usage par niveau** : `build/ai_usage.json`, complété par un relevé des arbres de comportement (même repérage que `tools/ai_usage.py`) qui compte aussi les types de nœuds, opérateurs, méta-actions et champs, et le premier argument constant de la procédure 653 (ajout de particule : type AGO). Identifiants déjà vus exécutés : `build/ai_ids_seen*.json`.
- **Remontée** : pour chaque fonction, appelants les plus proches déjà capturés (la branche qui mène à la fonction n'a pas été prise), et identifiants de l'IA au-dessus. Puis règles écrites à la main par groupe (conditions lues dans `src/`).
- **Couverture des étapes de niveau** : gloutonne, sur les identifiants **jamais vus exécutés** quand il y en a (sinon tous). Une fonction derrière un gros aiguillage (une procédure C pour des dizaines d'identifiants) n'est atteinte que pour certains de ses identifiants : la liste donnée est celle des candidats, pas la preuve du bon.
- Scripts (non conservés dans le projet) : `graph.py` (graphe), `usage2.py` et `ago_scan.py` (relevés dans les `.lvl`), `analyse.py` (remontée), `plan.py` (règles et affectation), `gen_doc.py` (ce document), dans le dossier temporaire de la session.

## Arrêt des captures (2026-12-09)

Les captures en jeu s'arrêtent après v12 (wood_19 et son boss). v12 a donné 84 instantanés et 51 fonctions nouvelles, toutes identiques. Sur les 531 fonctions nommées dans les étapes ci-dessous (les 493 visées et d'autres citées comme point de passage, dont certaines déjà capturées avant ce plan), 85 sont capturées.

Les étapes déjà jouées ont peu rapporté, parce que l'action ne prend pas la branche qui appelle la fonction :

| Étape | Capturées / visées |
|---|---|
| Changer de niveau (M02 ; 37 entrées, dont une en double) | 2 / 36 |
| Focus (M04) | 4 / 16 |
| Menu Options (M06) | 1 / 7 |
| Mort par les coups (M03) | 0 / 10 |

La chute dans le vide avec des points de vie restants n'est presque jamais possible en jeu. Le lien « supposé » entre une action et une fonction ne tient donc pas assez souvent pour justifier d'autres sessions.

Le reste se vérifie autrement :
- **au banc**, avec la mesure de couverture (`suite.py --cov`, `difftest2.py --cov` : part des instructions de l'original exécutées sur les tirages sans faute), puis des cas construits pour les fonctions mal couvertes ou non vérifiées ;
- **par le port jouable**, pour l'affichage, le son et la manette.

## Synthèse

| Étape | Fonctions | Statut |
|---|---:|---|
| IA-wood_19 : Niveau `wood_19` (identifiants de l'IA) | 93 | supposé |
| M14 : Particules (AGO, AGO2) de types rares | 57 | supposé |
| M09 : Manette branchée (avec retour de force si possible) | 53 | supposé |
| M02 : Changer de niveau en jouant (sortie de niveau → niveau suivant, avec transition) | 37 | supposé |
| M17 : Affichage : sprites, ombres, déformations, sinus | 37 | supposé |
| M16 : Collisions et mécanique rares | 36 | supposé |
| M12 : Miroirs et portails | 17 | supposé |
| M13 : Lumières dynamiques particulières | 17 | supposé |
| M04 : Perdre puis reprendre le focus | 16 | supposé |
| M11 : Effets d'eau, de chaleur et d'herbe (GLI) | 15 | supposé |
| M05 : Mode photo, puis album | 14 | établi |
| M15 : Son : chargement et déchargement de banques, micros | 14 | supposé |
| M01 : Quitter le jeu par le menu, capture armée jusqu'à la fin du processus | 12 | établi |
| IA-fix : Situations de Rayman (`fix.lvl`, tout niveau) | 10 | supposé |
| M03 : Mourir de deux façons | 10 | établi |
| M07 : Pages Bonus et fin de partie | 9 | supposé |
| IA-tower_20 : Niveau `tower_20` (identifiants de l'IA) | 8 | supposé |
| IA? : Variables de conception de types rares (usage non mesuré) | 8 | supposé |
| M06 : Menu Options : commandes, qualité des textures, dialogues | 7 | supposé |
| M19 : Sauvegardes : effacer et écraser | 6 | supposé |
| IA-tower_40 : Niveau `tower_40` (identifiants de l'IA) | 4 | supposé |
| IA-swamp_81 : Niveau `swamp_81` (identifiants de l'IA) | 3 | supposé |
| M10 : Souris en jeu | 3 | supposé |
| M18 : Écran partagé / plusieurs vues | 3 | supposé |
| IA-menu_10 : Niveau `menu_10` (identifiants de l'IA) | 1 | supposé |
| IA-intro_17 : Niveau `intro_17` (identifiants de l'IA) | 1 | supposé |
| M08 : Taper « reverse » au clavier en jeu | 1 | établi |
| M20 : Lancer le jeu avec l'option « -level:<niveau> » | 1 | établi |
| **Inatteignables** (détail plus bas) | **235** | |

## Plan de capture, par rendement

Ordre : par nombre de fonctions couvertes (le statut de chaque étape est indiqué ; à rendement voisin, commencer par les étapes établies). Chaque étape donne l'action, les fonctions visées et, pour les niveaux, les **identifiants de l'IA à armer** (jamais vus exécutés, présents dans ce niveau) : armer la capture par identifiant une fois dans le niveau suffit.

### 1. Niveau `wood_19` (monde 2) — 93 fonctions (supposé)

Sauvegarde générée au niveau `wood_19` (`tools/savetool.py`), jouer le niveau en entier.

Identifiants à armer (48) : `condition:10`, `condition:12`, `condition:21`, `condition:41`, `condition:81`, `condition:88`, `function:48`, `function:188`, `function:195`, `function:199`, `function:202`, `function:204`, `function:207`, `function:227`, `function:237`, `function:276`, `keyword:30`, `operator:6`, `operator:7`, `operator:8`, `operator:9`, `operator:10`, `operator:11`, `operator:12`, `operator:22`, `operator:23`, `operator:24`, `procedure:6`, `procedure:24`, `procedure:30`, `procedure:60`, `procedure:97`, `procedure:98`, `procedure:99`, `procedure:103`, `procedure:367`, `procedure:372`, `procedure:444`, `procedure:445`, `procedure:459`, `procedure:505`, `procedure:661`, `procedure:670`, `procedure:671`, `procedure:681`, `procedure:752`, `procedure:753`, `procedure:859`

| Aiguillage de l'IA | Identifiants candidats | Fonctions |
|---|---|---|
| `fn_p_stListProcedure` | procedure:30 | `HIE_fn_hGetSuperObjectObject`, `HIE_fn_ulGetSuperObjectType`, `fn_bFindPersoAndDeleteInList`, `fn_h3dDataGetFamily`, `fn_p_stDynamGetDynamics`, `fn_p_stListSelect`, `fn_p_stListSort`, `fn_vFillListWithAllPersoOfAFamilly`, `fn_vFillListWithAllPersoOfAModel`, `fn_vInsertPersoAtPositionInList`, `fn_vPutInList`, `fn_vSortListByFamily`, `fn_vSortListByModel` |
| `fn_p_stAGOProcedure` | procedure:859 | `AGO_fn_vSetBitmap`, `AGO_vSetGauge`, `FIL_fn_vLoadGFFromFileWithInvertPicture`, `FIL_fn_vLoadGFFromFileWithoutInvertPicture`, `GAM_fn_bLoadBitmapForAGO`, `GAM_fn_vSetFixClippingCoordinates` |
| `fn_p_stZDECondition` | condition:21 | `COL_hGetGameMaterialOfIndexedAlignedBox`, `COL_lGetAlignedBoxNbBoxes`, `fn_bThisZdeFromOneVsAllZdeFromTwo`, `fn_ucAtLeastOnePersoInZde`, `fn_vGetAllCharactersInContactWithThisModuleZde` |
| `fn_p_stFunctPS2` | function:237 | `M2D_fn_vDisplayEndOfGameRecapPage`, `M2D_fn_vForbidExitFromMenu`, `SHW_bDidCharacterHaveAShadowLastFrame`, `fn_vNomALaCon2`, `fn_vNomALaCon3` |
| `fn_p_stJFFTXTProcedure` | procedure:661 | `JFFTXT_vModifyCaracter`, `MJ_JFFTXT_vAddText`, `MJ_JFFTXT_vAddText3D`, `TXT_PauseGameIWantToDrawThisStringNumber`, `TXT_PauseInvIWantToDrawThisStringNumber` |
| `fn_p_stJFFTXTSettings` | procedure:670, procedure:671 | `TXT_vDoFadeIn`, `TXT_vDoFadeOut`, `TXT_vSetColor`, `TXT_vSetFrameMode`, `TXT_vSetTransparence` |
| `fn_p_stSoundProcedure` | procedure:752, procedure:753 | `SND_fn_bRemoveSemaphoreSound`, `SND_fn_s32AddSemaphoreSound`, `fn_vDeleteMicro`, `fn_vMSSoundSetMechaCharacter`, `fn_vMicroSetActivationFlag` |
| `fn_p_stSPOSuperimpoed` | procedure:459 | `HIE_fn_SO_SetSuperImposedClipping`, `HIE_fn_SO_SwitchSuperImposedTab`, `HIE_fn_SO_UnsetSuperImposedClipping`, `fn_ucStdGameCheckValidity` |
| `fn_p_stWayFunction` | function:195, function:199, function:202, function:204, function:207 | `MSWay_fn_lChangeCapsForNextWayPointOfPath`, `WPARCLST_fn_lChangeCapabilities`, `WPG_fn_lChangeLinkCapabilities` |
| `fn_p_stGraphToWayFunction` | function:188 | `WPG_fn_hBuildOrderedPathFromAtoB`, `WPG_fn_hRecursiveBuildBestOrderedPathFromAtoB`, `WPG_fn_lBuildRandomPath` |
| `fn_p_stListZDDZDEProcedure` | procedure:24 | `fn_vAffectTypeZdeWithTypeZdeInList`, `fn_vAffectZddInList`, `fn_vThisTypeVsThisType` |
| `fn_p_stListCondition` | condition:41 | `fn_bFindFamilyInList`, `fn_bFindModelInList`, `fn_bFindPersoInList` |
| `fn_p_stGetCollidePoint` | function:276 | `GMT_fn_p_stGetCollideMaterialDirectionHandle`, `GMT_fn_wGetCollideMaterialTypeForAi`, `GMT_fn_xGetCollideMaterialCoeff` |
| `fn_p_stSetCollSetCollisionFlag` | procedure:367 | `fn_vCollSetSetCharacterNoCollisionWithMainCharacter`, `fn_vCollSetSetCharacterNoCollisionWithMap`, `fn_vCollSetSetCharacterNoCollisionWithOtherSectors` |
| `fn_p_stHitPointsAndHitPointsMaxFunction` | function:48 | `fn_ucSubHitPointsMax`, `fn_vAddHitPoints`, `fn_vAddHitPointsMax` |
| `fn_p_stMultiPlayerProcedure` | procedure:681 | `GAM_MultiVP_fn_vInvertOneVP`, `GAM_MultiVP_fn_vInvertViewPorts`, `GAM_MultiVP_fn_vSetAspectRatio` |
| `fn_p_stSetComputationFrequency` | procedure:372 | `fn_v3dDataSetLightComputationFrequency`, `fn_vCollSetSetCollComputeFrequency` |
| `fn_p_stHitPointsMaxProcedure` | procedure:6 | `fn_vSetHitPointsMaxToInitValue`, `fn_vSetHitPointsMaxToMaxValue` |
| `fn_p_stMiscCondition` | condition:81 | `PLA_fn_bTestNewState`, `fn_uwGetNbEngineFrameSinceLastMechEvent` |
| `fn_p_stCapabilityProcedure` | procedure:444, procedure:445 | `fn_vChangeCapabilities`, `fn_vSubCapabilities` |
| `fn_p_stSPORotate` | procedure:505 | `fn_v_RotateOneSpoLinkedToOneSPO`, `fn_v_RotateOneWayPointLinkedToOneSPO` |
| `fn_p_stListZDDZDEProcedure, fn_p_stZDDCondition` | condition:10, condition:12, procedure:24 | `fn_vDetectAllObjectsInThisModule`, `fn_vGetAllObjectsInZdd` |
| `fn_p_stNoGraphKeyWord` | keyword:30 | `fn_p_stNoGraphKeyWord` |
| `fn_p_stZDDCondition` | condition:10, condition:12 | `fn_ucAtLeastOnePersoInZdd` |
| `fn_p_stAffectOperator` | operator:10, operator:11, operator:12, operator:22, operator:23, operator:24, operator:6, operator:7, operator:8, operator:9 | `fn_ucGetTreeNbParam` |
| `fn_p_st_SinusEffect_SetState` | procedure:60 | `GLI_fn_SinusEffect_vGetFlag` |
| `fn_p_stGetZDxCenter` | function:227 | `PCS_fn_hGetZdmGeoObjOfPhysicalCollSet` |
| `fn_p_stGetZDxCenter, fn_p_stListZDDZDEProcedure, fn_p_stZDDCondition` | condition:10, condition:12, function:227, procedure:24 | `PCS_fn_hGetZddGeoObjOfPhysicalCollSet` |
| `fn_p_stMiscProcedure` | procedure:97, procedure:98, procedure:99 | `fn_v3dDataSetGlobalAccelerationFactor` |
| `fn_p_stMiscUltraProcedure` | procedure:103 | `CS_fn_vSetCharacterPriority` |
| `fn_p_stIsPersoActive` | condition:88 | `GAM_fn_bIsCharacterActive` |

### 2. M14 — Particules (AGO, AGO2) de types rares — 57 fonctions (supposé)

Voir l'annexe « types de particules par niveau ».

| Fonction | Type AGO | Niveaux où l'IA crée ce type (constante de la procédure 653) |
|---|---|---|
| `CreateType104AGO` | 104 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |
| `CreateType1202AGO` | 1202 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |
| `CreateType1203AGO` | 1203 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |
| `CreateType13AGO` | 13 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |
| `CreateType15AGO` | 15 | mount_4x |
| `CreateType18AGO` | 18 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |
| `CreateType21AGO` | 21 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |
| `CreateType28AGO` | 28 | swamp_81, swamp_83 |
| `CreateType35AGO` | 35 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |
| `CreateType52AGO` | 52 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |
| `CreateType5AGO` | 5 | fact_34, knaar_60, mount_50 |
| `CreateType65AGO` | 65 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |
| `CreateType67AGO` | 67 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |
| `CreateType72AGO` | 72 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |
| `CreateType83AGO` | 83 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |
| `CreateType8AGO` | 8 | — (type absent des constantes de l'IA : créé par le moteur ou par une variable (supposé)) |

Autres (types AGO2 enregistrés par `AGO2_vFirstInitAndRegisterAGO2Types` : feuilles 7, abeilles 8, feu 9, mur de feu 10/13, anneaux 11/12, champ de force 15, glace 16, cylindre 17, pluie près de la caméra 19 ; créés par `AGO_vAddParticleContd` (types AGO traités hors de l'aiguillage principal), correspondance type AGO → type AGO2 non établie ; et affichages des parties) : `AGO2_CreateBees`, `AGO2_CreateCylinder`, `AGO2_CreateFFRing`, `AGO2_CreateFire`, `AGO2_CreateFireWall`, `AGO2_CreateIce`, `AGO2_CreateOrdinaryParticle`, `AGO2_CreateSerialCameraParticleLeaves`, `AGO2_DisplayBees`, `AGO2_DisplayCylinder`, `AGO2_DisplayFFRing`, `AGO2_DisplayFlow`, `AGO2_DisplayForceField`, `AGO2_DisplayIce`, `AGO2_DisplayLeaves`, `AGO2_DisplayOrdinarySprite`, `AGO2_FadeFire`, `AGO2_FadeNormal`, `AGO2_MEM_Shrink`, `AGO2_ProcessBees`, `AGO2_ProcessDieAtOnce`, `AGO2_ProcessDieAtOnce`, `AGO2_ProcessFire`, `AGO2_ProcessForceField`, `AGO2_ProcessLeavesParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit`, `AGO2_ProcessRainNearCameraParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit`, `AGO2_ProcessSimpleParticleWithSpeedAndGravity`, `AGO2_ShrinkFire`, `AGO2_ShrinkNormal`, `AGO2_bIsTypeAlreadyExists`, `AGO2_vClearParticlesOfThatTypeWithChannel`, `AGO_vCreateFootStep`, `GLI_DX8_vDisplayWorldTriangle`, `GLI_vDisplaySerialLeaves`, `GLI_vDisplayWorldTriangle`, `GLI_vDrawWorldSemiLookatSpriteWithUVs`, `GLI_vDrawWorldSpriteWithUVAnimation`, `GLI_vRemoveLights`, `INT_fn_xDistancePointToLine`, `LUM_TestPosition`, `SND_fn_vSetNearestMicro`

### 3. M09 — Manette branchée (avec retour de force si possible) — 53 fonctions (supposé)

Brancher une manette reconnue avant le lancement ; jouer avec ; la débrancher et la rebrancher ; activer la vibration. Dépend du support des manettes dans rppc.

Fonctions : `INO_M_fGetJoyPos`, `INO_fn_bEnumEffectsProc`, `INO_fn_cStopFFBEffectWithFade`, `INO_fn_hConnectThisDevice`, `INO_fn_ulJoyPreviousButtons`, `INO_fn_uwJoyPreviousDirections`, `INO_fn_vActualizeHistoricJoystick`, `INO_fn_vDeleteAllPreCreatedConstantFFBEffectForDevice`, `INO_fn_vDeletePreCreatedConstantFFBEffect`, `INO_fn_vStartPreCreatedFFBEffect`, `INO_fn_vStopAllFFBEffectForDevice`, `INO_fn_vStopFFBEffect`, `INO_fn_vStopPreCreatedFFBEffect`, `INO_fn_vUpDateDirectionJoystick`, `INO_fn_wActivateDevice`, `INO_fn_wDeactivateDevice`, `INO_fn_wInitJoystickCaps`, `INO_fn_wIsConnected`, `INO_fn_wReadAllDevices`, `INO_fn_wReadJoystick`, `INO_fn_wRealReadJoystick`, `IPT_fn_bIsInvalidatedPadButton`, `IPT_fn_bIsJustInvalidatedPadButton`, `IPT_fn_bIsJustValidatedPadButton`, `IPT_fn_bIsKeyWordValid_JoystickAngularValue`, `IPT_fn_bIsKeyWordValid_JoystickCorrectedNormValue`, `IPT_fn_bIsKeyWordValid_JoystickJustPressed`, `IPT_fn_bIsKeyWordValid_JoystickJustReleased`, `IPT_fn_bIsKeyWordValid_JoystickOrPadJustPressed`, `IPT_fn_bIsKeyWordValid_JoystickOrPadJustPressed`, `IPT_fn_bIsKeyWordValid_JoystickOrPadJustReleased`, `IPT_fn_bIsKeyWordValid_JoystickOrPadJustReleased`, `IPT_fn_bIsKeyWordValid_JoystickOrPadReleased`, `IPT_fn_bIsKeyWordValid_JoystickPressed`, `IPT_fn_bIsKeyWordValid_JoystickReleased`, `IPT_fn_bIsKeyWordValid_JoystickTrueNormValue`, `IPT_fn_bIsKeyWordValid_PadPressed`, `IPT_fn_bIsKeyWordValid_PadReleased`, `IPT_fn_bIsKeyWordValid_SequencePad`, `IPT_fn_bIsKeyWordValid_SequencePadEnd`, `IPT_fn_bIsValidatedPadButton`, `IPT_fn_cPreCreateConstantFFBEffect`, `IPT_fn_cStopFFBEffectWithFade`, `IPT_fn_ucGetFirstValidJoystick`, `IPT_fn_ulGetUniqueValueForHandle`, `IPT_fn_vDeleteAllPreCreatedConstantFFBEffectForAllDevices`, `IPT_fn_vDeleteAllPreCreatedConstantFFBEffectForDevice`, `IPT_fn_vDeletePreCreatedConstantFFBEffect`, `IPT_fn_vGetJoystickAxesForPadNumber2`, `IPT_fn_vSetKeyboardCancelInertiaForPadNumber`, `IPT_fn_vStartPreCreatedFFBEffect`, `IPT_fn_vStopAllConstantFFBEffectForDevice`, `IPT_fn_vStopPreCreatedFFBEffect`

Identifiants de l'IA à armer (dans `fix.lvl`) : `condition:47`, `condition:48`, `function:135`, `function:71`, `procedure:380`, `procedure:529`, `procedure:744`

### 4. M02 — Changer de niveau en jouant (sortie de niveau → niveau suivant, avec transition) — 37 fonctions (supposé)

Sauvegarde générée juste avant une sortie (ex. wood_11 → wood_10, swamp_82 → swamp_81), franchir la sortie ; puis revenir à la carte / au menu depuis un niveau. Armer avant la sortie.

Fonctions : `CAM_fn_vForceBestPosition`, `CAM_fn_vInvalidateViewports`, `GAM_fn_bIsActorToLoad`, `GAM_fn_bIsFamilyToLoad`, `GAM_fn_vSetFamilyToLoad`, `GLI_DX8_vFreeIndexBufferForShadowVol`, `GLI_DX8_vFreeIndexBufferForShadowVol`, `GLI_fn_vFindAndFlagLightReflectionObject`, `GLI_fn_vHandleArrayOfGeometricBeforeEndingPart2`, `GLI_fn_vResetBigGlobalCamera`, `GLI_vCleanAllSpecificData`, `HIE_fn_vApplyFunctionOnHierarchy`, `IPO_fn_bIPOIsUpToDate`, `IPO_fn_fGetPreviousRatioForIPO`, `IPO_fn_vInternalComputeRLI`, `IPO_fn_vUpdateAllIPOAfterTransition`, `MAT_fn_vCopy`, `MEC_fn_vImposeActorMatrix`, `PLD_fn_vClearAnimationsBanks`, `TMR_fn_wStopTimer`, `TXT_vReinitStates`, `fn_otFindFamilyTypeOfFamilyTypeName`, `fn_p_stFreeEngineSuperObject`, `fn_szFindPersonalTypeNameOfPersonalType`, `fn_ucFindFamilyIdOfFamilyType`, `fn_ucFindPersonalIdOfPersonalType`, `fn_ucGetLinkingTypeInTransition`, `fn_v3dDataInitValueSAI`, `fn_vBeginTransition`, `fn_vEndTransition`, `fn_vInitTransitionHierarchy`, `fn_vPartiallyDestroyHierarchy`, `fn_vPlugMicroOnSO`, `fn_vRemoveCharactersFromTransitionSector`, `fn_vRemoveWorldSectInfo`, `fn_vSetLoadIsInProgress`, `fn_vStopEngineClock`

### 5. M17 — Affichage : sprites, ombres, déformations, sinus — 37 fonctions (supposé)

Niveaux variés ; ombres dynamiques sur objets transparents, morphing, effet de sinus.

Fonctions : `FIL_vDivideBitmapSurfaceBy2`, `GEO_vCreateTMPGeometricObjectWithEdges`, `GEO_xComputeNormalWeightedBySurf`, `GLD_vCloseErr`, `GLI_DRV_vDoCopyAdd0`, `GLI_DRV_vDoCopyMul0`, `GLI_DRV_vDoCopyTrans0`, `GLI_DRV_vSendBackgroundOpaqueSpriteWithUV`, `GLI_DX8_fn_vApplyChangesToVerticesAndUvsOfElementIndexedTrianglesOfObject`, `GLI_DX8_vApplyChangesToVerticesOfElementIndexedTrianglesOfObject`, `GLI_fn_SinusEffect_vSetFlag`, `GLI_fn_bAddModifierInList`, `GLI_fn_vSendTransparentSpriteElement`, `GLI_hComputeBlendRLI`, `GLI_lSendVisualSetToViewport2`, `GLI_lSendVisualSetToViewportBV2`, `GLI_vDrawDynamicShadowElem_OnlyLonelyEdges_ForTransparentObject`, `GLI_vDrawIndexedSprite`, `GLI_vDrawTransparentWorldSprites`, `GLI_vDrawWorldPlanarSpriteNow`, `GLI_vSetOutlineMode`, `GLI_vSinusEffectOnNormals`, `GLI_vSinusEffetOn3DVertexDstSrcNormal`, `GLI_v_AddNodeInZList`, `GLI_v_CalculateVectorsFor3DSpriteGen`, `HIE_fn_ulGetSuperObjectType`, `IPO_fn_vInternalComputeRLI_Add`, `IPO_fn_vInternalComputeRLI_Normal`, `ISI_fn_vFreeISI`, `ISI_hComputeBlendRLI`, `MAT_fn_bHasScale`, `MAT_fn_xGetXScale`, `VIG_fn_vCopyVignetteToBackBuffer`, `fn_vAddSubdivisionToAll`, `fn_vComputeMovedPointsObjectNormals`, `fn_vComputeNewVerticesForNode`, `shw_fn_vInternalDrawShadow`

### 6. M16 — Collisions et mécanique rares — 36 fonctions (supposé)

Plates-formes mobiles tournantes, escalade de rebord, accrochage, sol glissant ; voir détail.

Fonctions : `AI_vProcessSetPersoAtModulePosition`, `AI_vProcessSetPersoWithPerso`, `COL_fn_bCollideStaticElementSpheresWithStaticBoundingVolumes`, `COL_fn_vComputeBoundingBoxOfSphereAndBox`, `COL_fn_vUpdateMinMaxBoxWithPoint`, `COL_vComputeObjectParallelBox`, `COL_vCreateObjectListOfParallelBox`, `COL_xGetParallelBoxIndexOfElement`, `GAM_fn_ucGetFirstCallOfEvent`, `GAM_fn_ucGetTypeOfEvent`, `GEO_vAddObjectToArray`, `HIE_fn_ulGetSuperObjectType`, `INT_fn_bIntersectSegmentWithBox`, `MAT_fn_bAreEquivalentWithEps`, `MAT_fn_bAreRotationEquivalent`, `MAT_fn_vScale`, `MEC_fn_hGetFatherActor`, `MEC_fn_vAddSpeed`, `MEC_fn_vAddTiltSpeed`, `MEC_fn_vAdjustScaleData`, `MEC_fn_vAdjustScaleVector`, `MEC_fn_vClimbObstacleManagement`, `MEC_fn_vDeleteClimbBackFace`, `MEC_fn_vDeleteHangingObstacle`, `MEC_fn_vDynamicComputeAbsoluteMatrix`, `MEC_fn_vGroundGuess`, `MEC_fn_vOrient`, `MTH4D_fn_vCopyMatrix`, `MTH_M_xAbs`, `PLA_fn_vUpdateTransparencyForModules`, `SAI_fn_bInsertPointerInTable`, `fnIncDeltaTime`, `fnInvertPad`, `fnRandomPad`, `fn_lGetSubMapNumber`, `fn_vUnuseAllRulesFromSchedule`

### 7. M12 — Miroirs et portails — 17 fonctions (supposé)

Niveaux avec surface réfléchissante (miroir) et portails ; options graphiques « reflets » activées.

Fonctions : `GEO_hGetVisualMaterialOfGeometricObjectElement`, `GEO_lCullingSphere`, `GEO_lGetIndexedTriangleNbFaces`, `GEO_vGetFaceOfIndexedTriangles`, `GEO_vSetElementVisibleInPortalFlag`, `GEO_xGetFaceMapDescriptorVisualMaterial`, `GLI_Material_fn_lGetTextureOp`, `GLI_fn_hGetTextureForRendering`, `GLI_fn_vCreateTextureForRendering`, `GLI_fn_vEndTextureRendering`, `GLI_pstCreateTemporaryTexture`, `GLI_vFreeTemporaryTexture`, `GLI_vRemoveLights`, `HIE_fn_ulGetSuperObjectType`, `HIE_fn_ulGetSuperObjectType`, `fn_iZCompare`, `fn_v_SetRotationOneCharacterImmediateTeleportation`

### 8. M13 — Lumières dynamiques particulières — 17 fonctions (supposé)

Lumières de perso, projecteurs (hot spot) ; voir étapes IA 459.

Fonctions : `GLI_bIsObjectIntersectWithHotSpotLight`, `GLI_vGetLightNearFar`, `GLI_vSetLightNearFar`, `GLI_xGetLightState`, `GLI_xSetLightMatrix`, `HIE_fn_SO_vClearSuperimposedFlag`, `HIE_fn_hGetChildNumber`, `SECT_fn_vAddTailDNMLightsListNode`, `SECT_fn_vIsolateDNMLightsListNode`, `SECT_fn_vSetHandleOfLightsInDNMLightsList`, `fn_bMSLightGetLocalLight`, `fn_bMSLightGetOnlyLocalLight`, `fn_hMSLightGetLightNodeInSector`, `fn_p_stMSLightGetLight`, `fn_vInsertObjectInSectorList`, `fn_vTurnMatrixY`, `fn_xComputeAngleOfPerso`

### 9. M04 — Perdre puis reprendre le focus — 16 fonctions (supposé)

En jeu : Cmd-Tab vers une autre application (ou clic hors de la fenêtre), attendre, revenir. Refaire pendant une vidéo (cinématique) : VIDSPE_fn_vVideoLoseFocus.

Fonctions : `GLI_DRV_vDownLoadTextures`, `GLI_DRV_vUnLoadTextures`, `GLI_DX8_DesInitSpriteEngine`, `GLI_fn_vFreeTextureForBlit`, `GLI_lGetBigestSizeOfTexture`, `GLI_vReloadTextures`, `IPT_fn_vDesactivateAllEntryElements`, `MOR_fn_vRemoveAllMorphedObjects`, `SHW_fn_vDesInitShadow`, `VIDSPE_fn_vVideoLoseFocus`, `fn_b_MFCWinCm_GainFocus`, `fn_b_MFCWinCm_LooseFocus`, `fn_eGetEngineMode`, `fn_vDisplayRestoringDataBitmap`, `fn_vResetEngineFromPaused`, `fn_vSetEngineInPaused`

### 10. M11 — Effets d'eau, de chaleur et d'herbe (GLI) — 15 fonctions (supposé)

Niveaux avec surfaces d'eau à ondes (plonger, éclabousser), chaleur (feu), herbe animée ; options graphiques au maximum.

Fonctions : `GrassFx_vCreateEffectFromEIT`, `GrassFx_vSetCurrentGrass`, `HEA_SpreadHeat`, `HEA_vClose`, `HEA_vGenerateTexture`, `HEA_vSetTexture`, `HEA_vSetTextureSize`, `ISI_ColISIToRGBForLightmapWithoutTexture`, `WAT_bInit`, `WAT_vClose`, `WAT_vRenderTextures`, `WAT_vSetTextureSize`, `WAT_vSetVertexBuffer`, `WAT_vSpreadImpulse`, `WaterFx_SetPosition`

### 11. M05 — Mode photo, puis album — 14 fonctions (établi)

En jeu : touche Photo (F1), viser, Entrée, répondre Oui à « sauvegarder la photo » ; puis menu Bonus > Album : ouvrir, photo suivante / précédente, sortir.

Fonctions : `ActivateInGameMenu2DPhoto`, `FIL_fn_vInvertRedAndBlue`, `FIL_fn_vSaveJPGInFile`, `FIL_fn_xWriteFile`, `GAM_fn_bGetSnapShotName`, `GLD_vGetBackBufferInStretched24BitsAA`, `GLI_IsThisPictureExist`, `GLI_Material_fn_stGetTexture`, `GLI_bLoadSnapShotTexture`, `GLI_vDeleteSnapShotTexture`, `GLI_vReleasePicture`, `GLI_vSavePicture`, `GLI_vTakePicture`, `GLI_xDeleteMaterial`

Identifiants de l'IA à armer (dans `fix.lvl`) : `procedure:861`, `procedure:872`, `procedure:874`

### 12. M15 — Son : chargement et déchargement de banques, micros — 14 fonctions (supposé)

Changer de niveau ; niveaux qui chargent/déchargent des banques en cours de jeu (procédures 752, 753) ; sons en flux ADPCM dont le tampon grandit (usnd_realloc).

Fonctions : `HMU_fn_p_vRealloc`, `HMU_fn_p_vSndRealloc`, `fn_d_hGetInitObjectsTable`, `fn_d_hGetInitObjectsTable`, `fn_d_hGetInitObjectsTable`, `fn_d_hGetInitObjectsTable`, `fn_d_hGetInitObjectsTable`, `fn_p_stDynamGetDynamics`, `fn_p_stDynamGetDynamics`, `fn_p_stDynamGetDynamics`, `fn_p_vDynRealloc`, `fn_p_vGenRealloc`, `fn_p_vStaRealloc`, `fn_s32StringHexa2Int`

### 13. M01 — Quitter le jeu par le menu, capture armée jusqu'à la fin du processus — 12 fonctions (établi)

Menu pause > Quitter, puis menu principal > Quitter ; ne pas tuer rppc avant la fin.

Fonctions : `GLD_bDeleteViewport`, `GLI_fn_hRelease3DEnvironment`, `GLI_fn_vReleaseTextureForBlit`, `GLI_vFreeVertexBufferForRealTimeComputedGeometricObject`, `INO_fn_vDeleteAllPreCreatedConstantFFBEffectForAllDevices`, `INO_fn_vReleaseAllDevices`, `INO_fn_wDestroyDevice`, `INO_fn_wReleaseDevice`, `PLD_fn_vUnLoadFix`, `fn_vDesInitDeadLoop`, `fn_vLastDesinitEngine`, `fn_vLastDesinitFamilyStructure`

### 14. Situations de Rayman (identifiants de `fix.lvl`) — 10 fonctions (supposé)

Ces identifiants sont dans `fix.lvl` (Rayman, menus, caméra) : présents dans tout le jeu, mais exécutés seulement dans une situation précise. Charger n'importe quel niveau, armer par identifiant, et provoquer la situation.

Identifiants à armer (11) : `procedure:295`, `procedure:296`, `procedure:329`, `procedure:330`, `procedure:344`, `procedure:441`, `procedure:451`, `procedure:452`, `procedure:552`, `procedure:798`, `procedure:804`

| Aiguillage de l'IA | Identifiants candidats | Fonctions |
|---|---|---|
| `fn_p_stSetCoordWP` | procedure:441 | `WP_fnb_WayPoint_IsDynamic`, `WP_fnv_WayPoint_SetVertex` |
| `fn_p_stChangeScreen` | procedure:344 | `GLI_xSetCameraRatio`, `fn_vChangeViewportRatio` |
| `fn_p_SetMechanicRealParameter` | procedure:295, procedure:296 | `DNM_fn_vSetHangingLimit` |
| `fn_p_HierFatherLink` | procedure:329, procedure:330 | `MEC_fn_vForcePlatformLink` |
| `fn_p_stSetScrollSpeed` | procedure:451, procedure:452 | `GLI_xSetMaterialTextureScrollingCoef` |
| `fn_p_stSubAnimProc` | procedure:552 | `fn_vSetCustombitSubAnim` |
| `fn_p_stSoundProcedureResume` | procedure:804 | `SND_fn_vResumeAllObjectTypeSound` |
| `fn_p_stSoundProcedurePause` | procedure:798 | `SND_fn_vPauseAllObjectTypeSound` |

### 15. M03 — Mourir de deux façons — 10 fonctions (établi)

(a) tomber dans le vide avec des points de vie restants (fn_vInitAllObjectsWhenPlayerDead) ; (b) perdre tous les points de vie sous les coups (fn_vReinitTheMap : remise à zéro de la carte).

Fonctions : `GAM_p_stGetBlockEventSlotMemory`, `HIE_fn_lGetSuperObjectDrawMask`, `HIE_fn_vSetSuperObjectDrawMask`, `WPG_fn_vReinitAllGraphs`, `fn_vForceReinitAllObjects`, `fn_vInitAllObjectsWhenPlayerDead`, `fn_vReInitAllDynamicAlwaysActiveState`, `fn_vReinitTheMap`, `fn_vSnifThePlayerIsDead`, `fn_vSnifThePlayerIsDeadWithResurrectionAt`

Identifiants de l'IA à armer (dans `fix.lvl`) : `procedure:107`, `procedure:92`, `procedure:95`

### 16. M07 — Pages Bonus et fin de partie — 9 fonctions (supposé)

Sauvegarde générée avec bonus débloqués : menu Bonus > Récapitulatif (code chiffré), Extras (Xtra), Cinématiques ; puis finir le jeu (niveau endgame : page de fin).

Fonctions : `fn_iAppendKey`, `fn_vDraw2DSelectedSpriteWithPercentAndUVs`, `fn_vDrawCinematicPage`, `fn_vDrawRecapPage`, `fn_vDrawXTraPage`, `fn_vEncodeKey`, `fn_vEncrypt`, `fn_vR3SetEndOfGame`, `fn_vXorEncrypt`

Identifiants de l'IA à armer (dans `fix.lvl`) : `procedure:851`, `procedure:852`, `procedure:853`, `procedure:854`

### 17. Niveau `tower_20` (monde 9) — 8 fonctions (supposé)

Sauvegarde générée au niveau `tower_20` (`tools/savetool.py`), jouer le niveau en entier.

Identifiants à armer (4) : `function:216`, `metaaction:2`, `procedure:1`, `procedure:473`

| Aiguillage de l'IA | Identifiants candidats | Fonctions |
|---|---|---|
| `fn_p_stExecuteActionInit` | metaaction:2 | `fn_vSetActionParamp_stVertex`, `fn_vSetActionParamxValue` |
| `fn_p_stGetScrollSpeed` | function:216 | `GLI_DRV_bEndScene`, `fn_vGetScrollSpeedMatCollided` |
| `fn_p_stHitPointsProcedure` | procedure:1 | `fn_vSetHitPointsToInitValue`, `fn_vSetHitPointsToMaxValue` |
| `fn_p_stSetSPOCoordinates` | procedure:473 | `fn_v_TranslateOneSpoImmediateTeleportation`, `fn_v_TranslateOneWaypointImmediateTeleportation` |

### 18. Variables de conception de types rares — 8 fonctions (supposé)

Lecture ou écriture d'une variable de conception d'un type donné (table 0xf3b0). Le type des variables est déclaré dans les modèles, pas dans les arbres : l'usage par niveau n'a pas été mesuré. Toute partie longue les rencontrera si un modèle en déclare ; sinon elles sont mortes.

- `fn_vSetFieldType0To255` (fieldtype:4)
- `fn_ucSetDsgVar0To65535` (dsgvartype:4)
- `fn_ucSetDsgVarList` (dsgvartype:9)
- `fn_ucGetDsgVarGameMaterial` (dsgvartype:16)
- `fn_ucGetDsgVar0To65535` (dsgvartype:4)
- `fn_ucGetDsgVarSOLinks` (dsgvartype:23)
- `fn_ucGetDsgVarLight` (dsgvartype:15)
- `fn_ucGetDsgVarInput` (dsgvartype:13)

### 19. M06 — Menu Options : commandes, qualité des textures, dialogues — 7 fonctions (supposé)

Options > Graphismes : changer la qualité des textures (recalcul des textures) ; Options > Commandes : redéfinir une touche (clavier AZERTY), « réinitialiser » ; changer la vibration ; sauvegarder depuis le menu (dialogue Oui/Non centré).

Fonctions : `GLI_lGetLog2n`, `IPT_fn_swConvertAZERTYtoQWERTY`, `IPT_fn_vStopFFBEffect`, `TEX_ucGetTextureQualityLevel`, `fn_vDrawCenteredYesNo`, `fn_vResetAllKeyRedef`, `fn_vSaveWithTheGoodScore`

### 20. M19 — Sauvegardes : effacer et écraser — 6 fonctions (supposé)

Menu de chargement : effacer une sauvegarde, écraser une sauvegarde existante, nouvelle partie sur un emplacement occupé (procédures 718, 719, 727 de fix.lvl).

Fonctions : `SAV2_fn_bRemoveSaveFromDisk`, `SAV2_fn_vDeleteAField`, `SAV2_fn_vDeleteAllList`, `SAV2_fn_vDeleteAllPipeline`, `SAV2_fn_vFindGoodTypeAndOptionsFromString`, `SAV2_fn_vSetValueInPipeline`

Identifiants de l'IA à armer (dans `fix.lvl`) : `procedure:718`, `procedure:719`, `procedure:727`

### 21. Niveau `tower_40` (monde 9) — 4 fonctions (supposé)

Sauvegarde générée au niveau `tower_40` (`tools/savetool.py`), jouer le niveau en entier.

Identifiants à armer (5) : `function:93`, `procedure:44`, `procedure:45`, `procedure:46`, `procedure:337`

| Aiguillage de l'IA | Identifiants candidats | Fonctions |
|---|---|---|
| `fn_p_stFixePositionZDx` | procedure:337 | `COL_vGetMinMaxPointOfIndexedAlignedBox`, `COL_vGetPointOfObject` |
| `fn_p_stColorFunction` | function:93 | `fn_lAddColor` |
| `fn_p_stFogProcedure` | procedure:44, procedure:45, procedure:46 | `fn_vConvertParamToColor` |

### 22. Niveau `swamp_81` (monde 3) — 3 fonctions (supposé)

Sauvegarde générée au niveau `swamp_81` (`tools/savetool.py`), jouer le niveau en entier.

Identifiants à armer (3) : `function:79`, `procedure:456`, `procedure:457`

| Aiguillage de l'IA | Identifiants candidats | Fonctions |
|---|---|---|
| `fn_p_stFreezeAnim` | procedure:456, procedure:457 | `ANI_fn_vFreeze`, `ANI_fn_vUnFreeze` |
| `fn_p_stMiscFunction` | function:79 | `fn_ulGetNumberOfAlwaysBelongingToMe` |

### 23. M10 — Souris en jeu — 3 fonctions (supposé)

Mode photo et menus à la souris ; entrées définies sur la souris.

Fonctions : `IPT_fn_bIsKeyWordValid_MouseAxePosition`, `IPT_fn_bIsKeyWordValid_MouseJustPressed`, `IPT_fn_bIsKeyWordValid_MouseJustReleased`

### 24. M18 — Écran partagé / plusieurs vues — 3 fonctions (supposé)

Mode bonus multijoueur si proposé (GAM_MultiVP).

Fonctions : `AGO_vReDisplayAllParts`, `GLI_vRemoveLights`, `TXT_vAfficheSimple`

### 25. Niveau `menu_10` (monde 2) — 1 fonctions (supposé)

Sauvegarde générée au niveau `menu_10` (`tools/savetool.py`), jouer le niveau en entier.

Identifiants à armer (2) : `procedure:701`, `procedure:703`

| Aiguillage de l'IA | Identifiants candidats | Fonctions |
|---|---|---|
| `fn_p_stVideoProcedure` | procedure:701, procedure:703 | `VID_fn_vSetVideoQuality` |

### 26. Niveau `intro_17` (monde 1) — 1 fonctions (supposé)

Sauvegarde générée au niveau `intro_17` (`tools/savetool.py`), jouer le niveau en entier.

Identifiants à armer (1) : `procedure:711`

| Aiguillage de l'IA | Identifiants candidats | Fonctions |
|---|---|---|
| `fn_p_stStartCine` | procedure:711 | `fn_vStopEngineCinematics` |

### 27. M08 — Taper « reverse » au clavier en jeu — 1 fonctions (établi)

Inverse le miroir de toutes les caméras (CAM_fn_vSetMirrorFlag).

Fonctions : `CAM_fn_vSetMirrorFlag`

### 28. M20 — Lancer le jeu avec l'option « -level:<niveau> » — 1 fonctions (établi)

fn_vFirstInitEngine impose alors le premier niveau (fn_vSetFirstLevelName) ; il faut que le lanceur de rppc transmette l'argument.

Fonctions : `fn_vSetFirstLevelName`

## Inatteignables en jeu

Ces fonctions ne seront vérifiables qu'au banc aléatoire ou sur états construits.

| Raison | Fonctions | Statut |
|---|---:|---|
| I-IA : IA absente des données : identifiants (mot-clé, champ, méta-action, type de nœud, procédure, fonction, condition) qu'aucun arbre de comportement n'utilise, ni Mac ni PC | 70 | établi |
| I-NONBIN : chargement non binarisé / outils : tables des mini-structures (Alloc, SizeOf, Free) et objets de visualisation des lumières, jamais appelés quand les niveaux sont chargés en binaire | 63 | supposé |
| I-SND3D : rappels de la bibliothèque de son pour le son positionnel (micros, types d'objets) jamais appelés par le pilote son du portage | 39 | supposé |
| I-FORMAT : formats de fichiers absents des données ou non choisis par le portage (BMP, TGA, PNG, JPG chargés ; les vignettes et images de l'installation sont dans les conteneurs .cnt) | 16 | supposé |
| I-DEMO : démo du moteur (DEMO_*) : aucun fichier Demos\<niveau>\ dans l'installation | 13 | établi |
| I-IPT : types de mots-clés d'entrée (séquences, touche relâchée, négation, action validée) qu'aucune entrée de fix.lvl ne semble utiliser : évalués à chaque trame s'ils existaient, jamais capturés | 10 | supposé |
| I-DEBUG : mise au point : touches de développement (capture d'écran du moteur, choix de carte, caméras de mise au point), mode « monkey » | 9 | supposé |
| I-ERR : chemins d'erreur (DirectX, Erm, messages) : seulement sur échec | 8 | supposé |
| I-NEVERSET : variable de déclenchement jamais mise à une valeur non nulle dans le binaire | 7 | établi |

### I-IA (70)

IA absente des données : identifiants (mot-clé, champ, méta-action, type de nœud, procédure, fonction, condition) qu'aucun arbre de comportement n'utilise, ni Mac ni PC.

Identifiants en cause (relevé des arbres, Mac et PC) : mots-clés 18 (`EngineGoto`), 22, 27, 31, 32, 34 à 36 (`While`) ; champs 4 à 6, 8 à 10, 18, 19 ; méta-actions 3 à 12 (`WaitEndOfAction`, `WaitEndOfAnim`, toutes les `CamCine…`) ; types de nœuds 6, 7 (macros), 8 (fin d'arbre, jamais évaluée), 15, 19, 21, 26, 33, 35, 36, 38 (vecteur constant, DsgVarId, LipsSynchro, SOLinks, matériau de jeu, générateur de particules, couleur, lumière) ; procédures et fonctions des caméras « mario / strafe / back », des liens (`LNK_`), des textes formatés, des lumières de perso. Fiabilité du relevé : 228 des 231 fonctions de l'IA capturées y sont retrouvées.

`GLI_xSetLightColor`, `GLI_xSetLightState`, `TEXT_vComputeLengthOgString`, `TFMT_pszReadNextChar2`, `TFMT_wPositionModulesAccordingToText`, `TFMT_wPositionModulesAccordingToText2`, `fn_BackMode`, `fn_CheckNewCutPoint`, `fn_CrunchLink`, `fn_DeleteCutPoint`, `fn_DisplayLinkSegment`, `fn_InsertCutPoint`, `fn_Launch`, `fn_MarioMode`, `fn_MoveCutPoint`, `fn_NetReceiveEvents`, `fn_RotateVectorByAngle`, `fn_StrafeLockMode`, `fn_p_stBeginWhileKeyWord`, `fn_p_stCamCineInit`, `fn_p_stEndWhileKeyWord`, `fn_p_stEngineGotoKeyWord`, `fn_p_stEvalBeginMacro`, `fn_p_stEvalColor`, `fn_p_stEvalConstantVector`, `fn_p_stEvalDsgVarId`, `fn_p_stEvalEndMacro`, `fn_p_stEvalEndOfTree`, `fn_p_stEvalGameMaterialRef`, `fn_p_stEvalLight`, `fn_p_stEvalLipsSynchroRef`, `fn_p_stEvalParticleGenerator`, `fn_p_stEvalSOLinksRef`, `fn_p_stGetActionParamp_stVertex`, `fn_p_stNoActionKeyWord`, `fn_p_stNoGMTKeyWord`, `fn_p_stNoInputKeyWord`, `fn_p_stNoSOLinksWord`, `fn_p_stSkipWhile`, `fn_p_stWhileKeyWord`, `fn_ucCamCineMoveAToBTgtAC`, `fn_ucCamCineMoveAToBTgtC`, `fn_ucCamCinePosAMoveTgtBToC`, `fn_ucCamCinePosATgtB`, `fn_ucCamCinePosATgtBTurnPosH`, `fn_ucCamCinePosATgtBTurnPosV`, `fn_ucCamCinePosATgtBTurnTgtH`, `fn_ucCamCinePosATgtBTurnTgtV`, `fn_ucGetFieldAbsoluteAxisZ`, `fn_ucGetFieldAbsoluteAxisZ`, `fn_ucGetFieldAbsoluteAxisZ`, `fn_ucGetFieldPrevComportReflex`, `fn_ucGetFieldShadowScaleX`, `fn_ucGetFieldShadowScaleY`, `fn_ucGetFieldSystemDate`, `fn_ucGetFieldSystemTime`, `fn_ucSetFieldShadowScaleX`, `fn_ucSetFieldShadowScaleY`, `fn_ucWaitEndOfAction`, `fn_ucWaitEndOfAnim`, `fn_vCrashTheGame`, `fn_vImplementChannelUpdate`, `fn_vMSLightSetColorRGBA`, `fn_vMSLightSetOnOff`, `fn_xAngleVectorVertical`, `fn_xAngleVectorXOY`, `fn_xGetActionParamxValue`, `fnv_MoveAToB`, `fnv_TurnAWithB`, `mac_strchr`

### I-NONBIN (63)

chargement non binarisé / outils : tables des mini-structures (Alloc, SizeOf, Free) et objets de visualisation des lumières, jamais appelés quand les niveaux sont chargés en binaire.

`CAM_fn_ulCineinfoSizeOf`, `CAM_fn_vCineinfoAlloc`, `CAM_fn_vCineinfoCopyClone`, `CAM_fn_vCineinfoFree`, `GEO_fn_vAddObjectToSphere`, `GEO_fn_vComputeBoundingSphereOfOneSphereAndOnePoint`, `GEO_fn_vComputeBoundingSphereOfTwoSpheres`, `GEO_fn_vUpdateMinMaxBoxWithPoint`, `GEO_hGetParallelBox`, `GEO_vComputeObjectParallelBox`, `GEO_vCreateElementCones`, `GEO_vCreateElementSpheres`, `GEO_vCreateObjectListOfParallelBox`, `GEO_vEndModifyObject`, `GEO_vSetCenterPointOfIndexedSphere`, `GEO_vSetPointsOfIndexedCone`, `GEO_vSetRadiusOfIndexedCone`, `GEO_vSetRadiusOfIndexedSphere`, `GEO_vSetVisualMaterialOfIndexedCone`, `GEO_vSetVisualMaterialOfIndexedSphere`, `GEO_xComputeIndexUsedByElements`, `GEO_xComputeObjectNormals`, `GEO_xGetParallelBoxIndexOfElement`, `GLI_vCopyLight`, `GLI_vRemoveLightForInit`, `GLI_vStoreLightForInit`, `GLI_xCreateLight`, `GLI_xSetMaterialColor`, `GMT_fn_hCreateFor3DOS`, `GMT_fn_vCopyFor3DOS`, `GMT_fn_vDestroyFor3DOS`, `PLD_szAnimationName`, `PLD_szFixKeyFramesName`, `PLD_szKeyFramesName`, `PLD_szLanguageName`, `PLD_szLvlKeyFramesName`, `PLD_szVertexBufferName`, `SAI_fn_bInsertMTHRealInTable`, `SAI_fn_bInsertMTHVectorInTable`, `SECT_fn_hCreateElementLstDNMLights`, `fn_h_3dDataRealAlloc`, `fn_pCreateCone`, `fn_pCreateSphere`, `fn_pstAllocMind`, `fn_ul3dDataSizeOf`, `fn_ulCollSetSizeOf`, `fn_ulLightSizeOf`, `fn_ulMSSoundSizeOf`, `fn_ulMicroSizeOf`, `fn_ulSectInfoSizeOf`, `fn_ulStdGameSizeOf`, `fn_v3dDataAlloc`, `fn_vBrainAlloc`, `fn_vLightAlloc`, `fn_vLightCopyClone`, `fn_vLightDesinit`, `fn_vLightFree`, `fn_vLightInit`, `fn_vMSSoundDesinit`, `fn_vMicroAlloc`, `fn_vMicroCopyClone`, `fn_vMicroDesinit`, `fn_vStdGameAlloc`

### I-SND3D (39)

rappels de la bibliothèque de son pour le son positionnel (micros, types d'objets) jamais appelés par le pilote son du portage.

`fn_bGhostObjectInfo`, `fn_bGhostObjectRollOff`, `fn_bObjectPosition`, `fn_bObjectPositionNull`, `fn_bObjectTypeAmbianceInfo`, `fn_bObjectTypeAnimationInfo`, `fn_bObjectTypeAnimationVelocity`, `fn_bObjectTypeMusicInfo`, `fn_bObjectTypeVoiceInfo`, `fn_bRetObjectRollOffNull`, `fn_rGetMicroCoordinateX`, `fn_rGetMicroCoordinateY`, `fn_rGetMicroCoordinateZ`, `fn_rGetMicroNormalX`, `fn_rGetMicroNormalY`, `fn_rGetMicroNormalZ`, `fn_rGetMicroTangentX`, `fn_rGetMicroTangentY`, `fn_rGetMicroTangentZ`, `fn_rGetMicroVelocityX`, `fn_rGetMicroVelocityY`, `fn_rGetMicroVelocityZ`, `fn_s32ObjectTypeAnimationExtraCoef`, `fn_s32ObjectTypeAnimationVX`, `fn_s32ObjectTypeAnimationVY`, `fn_s32ObjectTypeAnimationVZ`, `fn_s32ObjectTypeAnimationX`, `fn_s32ObjectTypeAnimationY`, `fn_s32ObjectTypeAnimationZ`, `fn_vDynamSetUsedMechanics`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`

### I-FORMAT (16)

formats de fichiers absents des données ou non choisis par le portage (BMP, TGA, PNG, JPG chargés ; les vignettes et images de l'installation sont dans les conteneurs .cnt).

`FIL_fn_vCloseFile`, `FIL_fn_vLoadBMPFromFileWithInvertPicture`, `FIL_fn_vLoadBMPFromFileWithoutInvertPicture`, `FIL_fn_vLoadPNGFromFileWithoutInvertPicture`, `FIL_fn_vLoadTGAFromFileWithInvertPicture`, `FIL_fn_vLoadTGAFromFileWithoutInvertPicture`, `FIL_fn_vOpenFile`, `FIL_fn_vPngReadFunction`, `FIL_fn_vPngWriteFunction`, `FIL_fn_vSavePNGInFile`, `FIL_fn_vSeekSet`, `FIL_fn_xReadFile`, `GLD_vBitmapConvert16bPixelFormat`, `GLD_vBitmapConvert24bTo16bPixelFormat`, `GLD_vSetDefinedPixelFormat`, `GLI_fn_vGetSurfacePixelFormat`

### I-DEMO (13)

démo du moteur (DEMO_*) : aucun fichier Demos\<niveau>\ dans l'installation.

Seul chemin : `DEMO_fn_bUpdateDynamicHierarchy` / `DEMO_fn_vReadAndTreatAllExtendedFlag` (lecture d'une démo enregistrée). Voir `docs/couverture_captures.md`.

`ActivateCheapCharacter`, `AddCheapCharacter`, `CINE_fn_hGetCineAtIndex`, `MTH4D_fn_vCopy3DTo4DVector`, `Mmg_fn_p_vGiveTheBeginingAddress`, `SND_fn_vSetSwitchMaterial`, `TMR_fn_wWait`, `fn_hGetVisualMaterialFromIndex`, `fn_vMSLightSetLocalLight`, `fn_vMSLightSetOnlyLocalLight`, `fn_vTimerWait`, `fn_vUpdateCharacterSkinList`, `lCreateCheapCharacterList`

### I-IPT (10)

types de mots-clés d'entrée (séquences, touche relâchée, négation, action validée) qu'aucune entrée de fix.lvl ne semble utiliser : évalués à chaque trame s'ils existaient, jamais capturés.

`IPT_fn_bIsKeyWordValid_ActionInvalidated`, `IPT_fn_bIsKeyWordValid_ActionJustInvalidated`, `IPT_fn_bIsKeyWordValid_ActionJustValidated`, `IPT_fn_bIsKeyWordValid_KeyJustPressed`, `IPT_fn_bIsKeyWordValid_KeyJustReleased`, `IPT_fn_bIsKeyWordValid_KeyReleased`, `IPT_fn_bIsKeyWordValid_Not`, `IPT_fn_bIsKeyWordValid_Sequence`, `IPT_fn_bIsKeyWordValid_SequenceKey`, `IPT_fn_bIsKeyWordValid_SequenceKeyEnd`

### I-DEBUG (9)

mise au point : touches de développement (capture d'écran du moteur, choix de carte, caméras de mise au point), mode « monkey ».

`CAM_fn_bCineInfoGetIsDebugCamera`, `FIL_fn_vSaveGFInFile`, `GAM_fn_vReadStringInUbiIniFile`, `GLD_vGetFrontBufferIn24BitsAA`, `GLI_DRV_bGetFrontBufferIn24BppFormat`, `INO_fn_vSetMonkeyValue`, `fn_hGetDebugCamera`, `fn_vFillLevelNameArrayWithBinarizedLevels`, `fn_vGetAndSaveSnapShotOfScreenAsBMP`

### I-ERR (8)

chemins d'erreur (DirectX, Erm, messages) : seulement sur échec.

`Erm_fn_iMessageBox`, `Erm_fn_v_PrintErrMsgWithPersonalMsg`, `Erm_fn_v_Printsz`, `GLI_DRV_fn_vDX8Error`, `INO_fn_vUpdateLastError`, `TXT_vAfficheSimple2`, `fn_uiReturnBppFromD3DFORMAT`, `fn_vOnAIErm_M_UpdateLastError`

### I-NEVERSET (7)

variable de déclenchement jamais mise à une valeur non nulle dans le binaire.

`GAM_g_bReInitDynamicActorsAtChange` (0x16ba64) n'est chargée que par `GAM_fn_vAskToChangeLevel`, qui la remet à 0 : jamais vraie. `GAM_fn_hGetSubMapPosition` : changement de sous-carte (« niveau$n$p ») dans le même niveau ; aucune chaîne de ce format dans les `.lvl` (supposé).

`GAM_fn_hGetSubMapPosition`, `HIE_fn_hGetSuperObjectFirstChild`, `HIE_fn_hGetSuperObjectObject`, `HIE_fn_ulGetSuperObjectType`, `fn_p_stDynamGetDynamics`, `fn_vReInitAllDynamicActors`, `fn_vReinitActors`

## Annexe : types de particules rares par niveau

Premier argument constant de la procédure 653 (`AGO_vAddParticle`) dans les arbres de comportement ; types utilisés dans 6 niveaux au plus (les types ≥ 10000 sont des AGO3 : type − 10000). Pour les fonctions AGO2 et les types sans `CreateTypeN` écrit, jouer en priorité ces niveaux.

| Type | Niveaux |
|---:|---|
| 0 | fix |
| 5 | fact_34, knaar_60, mount_50 |
| 11 | fact_34 |
| 15 | mount_4x |
| 20 | commando |
| 26 | fix |
| 27 | fix, swamp_81, swamp_83, wood_10, wood_11 |
| 28 | swamp_81, swamp_83 |
| 47 | fact_34, fact_50, fact_55, tower_10 |
| 49 | commando, intro_10, intro_20, menumap, swamp_83, tower_20 |
| 51 | lept_15, mount_4x, tower_20 |
| 60 | fix, moor_00, moor_60, wood_10 |
| 62 | fix, moor_00, moor_60, wood_10 |
| 69 | fix |
| 105 | fix |
| 155 | raz_map |
| 157 | intro_15, wood_50 |
| 175 | moor_60 |
| 176 | knaar_60, knaar_70, mount_50, tower_20, tower_40 |
| 177 | knaar_60 |
| 178 | knaar_60, knaar_70, mount_50, tower_20, tower_40 |
| 1242 | fix, mount_4x, tower_10 |
| 2022 | moor_00, moor_30, moor_60 |
| 2025 | knaar_20, knaar_60, lept_15, moor_60 |
| 2031 | flash_10 |
| 2033 | menu_30 |
| 3001 | ballmap, moor_60, mount_50, swamp_60 |
| 3003 | ballmap, moor_60, mount_50 |
| 3005 | ballmap, moor_60, mount_50 |
| 3006 | ballmap, crush, moor_60, mount_4x, mount_50 |
| 3007 | ballmap, moor_60, mount_50 |
| 3014 | intro_20 |
| 3031 | knaar_10, knaar_20, knaar_30, knaar_45, knaar_60 |
| 3299 | sea_10 |
| 4608 | fix |
| 5000 | fact_55, fix, knaar_10 |
| 5001 | fact_34, sk8_10 |
| 5004 | moor_30 |
| 5006 | fix, knaar_45, lept_15, ship_map, tower_30 |
| 5008 | flash_20, intro_20, swamp_60 |
| 5010 | flash_20, intro_15, intro_20, menu_30 |
| 5012 | fix |
| 5013 | fix |
| 7007 | fact_34 |
| 10002 | ten_map |
| 10003 | fix |
| 10005 | fix, lept_15, wood_50 |
| 10012 | fix |
| 10020 | fix |
| 10022 | fix |
| 10024 | fix, moor_19 |
| 10027 | fix |
| 10028 | fix, intro_10, intro_15, menumap |
| 10029 | fix, intro_15 |
| 10031 | tower_40 |
| 10032 | tower_40 |
| 10033 | fix, lept_15 |
| 10999 | fix, knaar_60 |

## Limites et suites

- Les étapes « supposé » reposent sur le graphe et les noms : une étape qui ne capture rien est une information (fonction probablement morte) à reporter ici.
- Aiguillages de l'IA : seule la lecture du cas C (`case`/`eProcId ==`) dit quel identifiant mène à quelle fonction ; la liste de candidats peut contenir des identifiants qui n'y mènent pas.
- Capture par identifiant : la plupart des fonctions des étapes IA sont derrière des aiguillages déjà capturés (2 instantanés au plus) ; armer par identifiant (et non par fonction) est indispensable.
- Types de particules ≥ 1000 et types AGO2 : la correspondance passe par `AGO_vAddParticleContd` (non décompilée) ; la relever donnerait les niveaux exacts des 30 fonctions AGO2.
- Variables de conception (`IA?`) : relever les types déclarés par les modèles de chaque niveau.

