# Capture plan for the functions never captured in game (2026-12-09)

*[Version française](../plan_capture.md)*

Starting point: **728 written functions never captured** after v9. For each one, the reverse call graph was followed up to a trigger (AI identifier used by a level, menu action, game event, effect type) or up to a reason for never being called in the Mac version.

**Summary: 493 reachable in game (part of them only assumed), 235 unreachable** (to be checked at the random bench or on constructed cases). Status: *established* = code read or data observed; *assumed* = deduced from the graph and the names, to be confirmed by the capture. Among the reachable ones, 38 belong to established steps; among the unreachable ones, 90 are established (AI absent from the data, demo, variable never set), the others assumed.

## Method

- **Call graph** of the Mac fragment (`build/functions.tsv`, disassembly): direct calls `bl`/`b`; function addresses loaded through the TOC (`lwz rX,d(r2)` to a transition vector: function registered as a callback); tables of function pointers in the data (entries located between an address loaded through the TOC and the next one). Roots: main and initialization vectors, transition vectors present in the data and never loaded by the code (C++ virtual tables: game, AGO3, sound).
- **AI tables as triggers**: procedures, functions, conditions, keywords (`build/ai_idmap.json`), and, read again in the data of the fragment: node types (`AI_g_a_fnEvalNode`, 0xf648, 42), operators (0xf1bc, 29), fields (0xf284, 20 × {get, set}), field types (0xf374), design variable types (0xf3b0), **meta-actions** (0xccf8, 13 × 20 bytes: init, execution). The meta-action table of `build/ai_idmap.json` is wrong (20-byte stride not respected: identifiers 0 to 63 mixed with sound procedures); it was ignored.
- **Usage per level**: `build/ai_usage.json`, completed by a listing of the behavior trees (same location method as `tools/ai_usage.py`) that also counts the node types, operators, meta-actions and fields, and the first constant argument of procedure 653 (particle addition: AGO type). Identifiers already seen executed: `build/ai_ids_seen*.json`.
- **Walking up**: for each function, nearest callers already captured (the branch that leads to the function was not taken), and AI identifiers above. Then rules written by hand per group (conditions read in `src/`).
- **Coverage of the level steps**: greedy, on the identifiers **never seen executed** when there are any (otherwise all). A function behind a large dispatch (one C procedure for dozens of identifiers) is reached only for some of its identifiers: the list given is that of the candidates, not the proof of the right one.
- Scripts (not kept in the project): `graph.py` (graph), `usage2.py` and `ago_scan.py` (listings from the `.lvl` files), `analyse.py` (walking up), `plan.py` (rules and assignment), `gen_doc.py` (this document), in the temporary folder of the session.

## End of the captures (2026-12-09)

The in-game captures stop after v12 (wood_19 and its boss). v12 gave 84 snapshots and 51 new functions, all identical. Of the 531 functions named in the steps below (the 493 targeted and others cited as a way in, some of them captured before this plan), 85 are captured.

The steps already played yielded little, because the action does not take the branch that calls the function:

| Step | Captured / targeted |
|---|---|
| Change level (M02; 37 entries, one of them twice) | 2 / 36 |
| Focus (M04) | 4 / 16 |
| Options menu (M06) | 1 / 7 |
| Death by hits (M03) | 0 / 10 |

Falling into the void with hit points remaining is almost never possible in game. The "assumed" link between an action and a function therefore does not hold often enough to justify more sessions.

The rest is checked in other ways:
- **at the bench**, with the coverage measurement (`suite.py --cov`, `difftest2.py --cov`: share of the instructions of the original executed on the draws without fault), then constructed cases for the functions that are poorly covered or not verified;
- **through the playable port**, for the display, the sound and the controller.

## Overview

| Step | Functions | Status |
|---|---:|---|
| IA-wood_19: Level `wood_19` (AI identifiers) | 93 | assumed |
| M14: Particles (AGO, AGO2) of rare types | 57 | assumed |
| M09: Controller plugged in (with force feedback if possible) | 53 | assumed |
| M02: Change level while playing (level exit → next level, with transition) | 37 | assumed |
| M17: Display: sprites, shadows, deformations, sine | 37 | assumed |
| M16: Rare collisions and mechanics | 36 | assumed |
| M12: Mirrors and portals | 17 | assumed |
| M13: Particular dynamic lights | 17 | assumed |
| M04: Lose then regain focus | 16 | assumed |
| M11: Water, heat and grass effects (GLI) | 15 | assumed |
| M05: Photo mode, then album | 14 | established |
| M15: Sound: loading and unloading of banks, microphones | 14 | assumed |
| M01: Quit the game through the menu, capture armed until the end of the process | 12 | established |
| IA-fix: Rayman's situations (`fix.lvl`, any level) | 10 | assumed |
| M03: Die in two ways | 10 | established |
| M07: Bonus pages and end of game | 9 | assumed |
| IA-tower_20: Level `tower_20` (AI identifiers) | 8 | assumed |
| IA?: Design variables of rare types (usage not measured) | 8 | assumed |
| M06: Options menu: controls, texture quality, dialogs | 7 | assumed |
| M19: Saves: delete and overwrite | 6 | assumed |
| IA-tower_40: Level `tower_40` (AI identifiers) | 4 | assumed |
| IA-swamp_81: Level `swamp_81` (AI identifiers) | 3 | assumed |
| M10: Mouse in game | 3 | assumed |
| M18: Split screen / several views | 3 | assumed |
| IA-menu_10: Level `menu_10` (AI identifiers) | 1 | assumed |
| IA-intro_17: Level `intro_17` (AI identifiers) | 1 | assumed |
| M08: Type "reverse" on the keyboard in game | 1 | established |
| M20: Launch the game with the option "-level:<niveau>" | 1 | established |
| **Unreachable** (details below) | **235** | |

## Capture plan, by yield

Order: by number of functions covered (the status of each step is given; at similar yield, start with the established steps). Each step gives the action, the targeted functions and, for the levels, the **AI identifiers to arm** (never seen executed, present in this level): arming the capture by identifier once in the level is enough.

### 1. Level `wood_19` (world 2) — 93 functions (assumed)

Save generated at level `wood_19` (`tools/savetool.py`), play the whole level.

Identifiers to arm (48): `condition:10`, `condition:12`, `condition:21`, `condition:41`, `condition:81`, `condition:88`, `function:48`, `function:188`, `function:195`, `function:199`, `function:202`, `function:204`, `function:207`, `function:227`, `function:237`, `function:276`, `keyword:30`, `operator:6`, `operator:7`, `operator:8`, `operator:9`, `operator:10`, `operator:11`, `operator:12`, `operator:22`, `operator:23`, `operator:24`, `procedure:6`, `procedure:24`, `procedure:30`, `procedure:60`, `procedure:97`, `procedure:98`, `procedure:99`, `procedure:103`, `procedure:367`, `procedure:372`, `procedure:444`, `procedure:445`, `procedure:459`, `procedure:505`, `procedure:661`, `procedure:670`, `procedure:671`, `procedure:681`, `procedure:752`, `procedure:753`, `procedure:859`

| AI dispatch | Candidate identifiers | Functions |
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

### 2. M14 — Particles (AGO, AGO2) of rare types — 57 functions (assumed)

See the appendix "rare particle types per level".

| Function | AGO type | Levels where the AI creates this type (constant of procedure 653) |
|---|---|---|
| `CreateType104AGO` | 104 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |
| `CreateType1202AGO` | 1202 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |
| `CreateType1203AGO` | 1203 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |
| `CreateType13AGO` | 13 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |
| `CreateType15AGO` | 15 | mount_4x |
| `CreateType18AGO` | 18 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |
| `CreateType21AGO` | 21 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |
| `CreateType28AGO` | 28 | swamp_81, swamp_83 |
| `CreateType35AGO` | 35 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |
| `CreateType52AGO` | 52 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |
| `CreateType5AGO` | 5 | fact_34, knaar_60, mount_50 |
| `CreateType65AGO` | 65 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |
| `CreateType67AGO` | 67 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |
| `CreateType72AGO` | 72 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |
| `CreateType83AGO` | 83 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |
| `CreateType8AGO` | 8 | — (type absent from the AI constants: created by the engine or through a variable (assumed)) |

Others (AGO2 types registered by `AGO2_vFirstInitAndRegisterAGO2Types`: leaves 7, bees 8, fire 9, wall of fire 10/13, rings 11/12, force field 15, ice 16, cylinder 17, rain near the camera 19; created by `AGO_vAddParticleContd` (AGO types handled outside the main dispatch), AGO type → AGO2 type mapping not established; and displays of the parts): `AGO2_CreateBees`, `AGO2_CreateCylinder`, `AGO2_CreateFFRing`, `AGO2_CreateFire`, `AGO2_CreateFireWall`, `AGO2_CreateIce`, `AGO2_CreateOrdinaryParticle`, `AGO2_CreateSerialCameraParticleLeaves`, `AGO2_DisplayBees`, `AGO2_DisplayCylinder`, `AGO2_DisplayFFRing`, `AGO2_DisplayFlow`, `AGO2_DisplayForceField`, `AGO2_DisplayIce`, `AGO2_DisplayLeaves`, `AGO2_DisplayOrdinarySprite`, `AGO2_FadeFire`, `AGO2_FadeNormal`, `AGO2_MEM_Shrink`, `AGO2_ProcessBees`, `AGO2_ProcessDieAtOnce`, `AGO2_ProcessDieAtOnce`, `AGO2_ProcessFire`, `AGO2_ProcessForceField`, `AGO2_ProcessLeavesParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit`, `AGO2_ProcessRainNearCameraParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit`, `AGO2_ProcessSimpleParticleWithSpeedAndGravity`, `AGO2_ShrinkFire`, `AGO2_ShrinkNormal`, `AGO2_bIsTypeAlreadyExists`, `AGO2_vClearParticlesOfThatTypeWithChannel`, `AGO_vCreateFootStep`, `GLI_DX8_vDisplayWorldTriangle`, `GLI_vDisplaySerialLeaves`, `GLI_vDisplayWorldTriangle`, `GLI_vDrawWorldSemiLookatSpriteWithUVs`, `GLI_vDrawWorldSpriteWithUVAnimation`, `GLI_vRemoveLights`, `INT_fn_xDistancePointToLine`, `LUM_TestPosition`, `SND_fn_vSetNearestMicro`

### 3. M09 — Controller plugged in (with force feedback if possible) — 53 functions (assumed)

Plug in a recognized controller before launch; play with it; unplug it and plug it back in; enable vibration. Depends on controller support in rppc.

Functions: `INO_M_fGetJoyPos`, `INO_fn_bEnumEffectsProc`, `INO_fn_cStopFFBEffectWithFade`, `INO_fn_hConnectThisDevice`, `INO_fn_ulJoyPreviousButtons`, `INO_fn_uwJoyPreviousDirections`, `INO_fn_vActualizeHistoricJoystick`, `INO_fn_vDeleteAllPreCreatedConstantFFBEffectForDevice`, `INO_fn_vDeletePreCreatedConstantFFBEffect`, `INO_fn_vStartPreCreatedFFBEffect`, `INO_fn_vStopAllFFBEffectForDevice`, `INO_fn_vStopFFBEffect`, `INO_fn_vStopPreCreatedFFBEffect`, `INO_fn_vUpDateDirectionJoystick`, `INO_fn_wActivateDevice`, `INO_fn_wDeactivateDevice`, `INO_fn_wInitJoystickCaps`, `INO_fn_wIsConnected`, `INO_fn_wReadAllDevices`, `INO_fn_wReadJoystick`, `INO_fn_wRealReadJoystick`, `IPT_fn_bIsInvalidatedPadButton`, `IPT_fn_bIsJustInvalidatedPadButton`, `IPT_fn_bIsJustValidatedPadButton`, `IPT_fn_bIsKeyWordValid_JoystickAngularValue`, `IPT_fn_bIsKeyWordValid_JoystickCorrectedNormValue`, `IPT_fn_bIsKeyWordValid_JoystickJustPressed`, `IPT_fn_bIsKeyWordValid_JoystickJustReleased`, `IPT_fn_bIsKeyWordValid_JoystickOrPadJustPressed`, `IPT_fn_bIsKeyWordValid_JoystickOrPadJustPressed`, `IPT_fn_bIsKeyWordValid_JoystickOrPadJustReleased`, `IPT_fn_bIsKeyWordValid_JoystickOrPadJustReleased`, `IPT_fn_bIsKeyWordValid_JoystickOrPadReleased`, `IPT_fn_bIsKeyWordValid_JoystickPressed`, `IPT_fn_bIsKeyWordValid_JoystickReleased`, `IPT_fn_bIsKeyWordValid_JoystickTrueNormValue`, `IPT_fn_bIsKeyWordValid_PadPressed`, `IPT_fn_bIsKeyWordValid_PadReleased`, `IPT_fn_bIsKeyWordValid_SequencePad`, `IPT_fn_bIsKeyWordValid_SequencePadEnd`, `IPT_fn_bIsValidatedPadButton`, `IPT_fn_cPreCreateConstantFFBEffect`, `IPT_fn_cStopFFBEffectWithFade`, `IPT_fn_ucGetFirstValidJoystick`, `IPT_fn_ulGetUniqueValueForHandle`, `IPT_fn_vDeleteAllPreCreatedConstantFFBEffectForAllDevices`, `IPT_fn_vDeleteAllPreCreatedConstantFFBEffectForDevice`, `IPT_fn_vDeletePreCreatedConstantFFBEffect`, `IPT_fn_vGetJoystickAxesForPadNumber2`, `IPT_fn_vSetKeyboardCancelInertiaForPadNumber`, `IPT_fn_vStartPreCreatedFFBEffect`, `IPT_fn_vStopAllConstantFFBEffectForDevice`, `IPT_fn_vStopPreCreatedFFBEffect`

AI identifiers to arm (in `fix.lvl`): `condition:47`, `condition:48`, `function:135`, `function:71`, `procedure:380`, `procedure:529`, `procedure:744`

### 4. M02 — Change level while playing (level exit → next level, with transition) — 37 functions (assumed)

Save generated just before an exit (e.g. wood_11 → wood_10, swamp_82 → swamp_81), go through the exit; then return to the map / to the menu from a level. Arm before the exit.

Functions: `CAM_fn_vForceBestPosition`, `CAM_fn_vInvalidateViewports`, `GAM_fn_bIsActorToLoad`, `GAM_fn_bIsFamilyToLoad`, `GAM_fn_vSetFamilyToLoad`, `GLI_DX8_vFreeIndexBufferForShadowVol`, `GLI_DX8_vFreeIndexBufferForShadowVol`, `GLI_fn_vFindAndFlagLightReflectionObject`, `GLI_fn_vHandleArrayOfGeometricBeforeEndingPart2`, `GLI_fn_vResetBigGlobalCamera`, `GLI_vCleanAllSpecificData`, `HIE_fn_vApplyFunctionOnHierarchy`, `IPO_fn_bIPOIsUpToDate`, `IPO_fn_fGetPreviousRatioForIPO`, `IPO_fn_vInternalComputeRLI`, `IPO_fn_vUpdateAllIPOAfterTransition`, `MAT_fn_vCopy`, `MEC_fn_vImposeActorMatrix`, `PLD_fn_vClearAnimationsBanks`, `TMR_fn_wStopTimer`, `TXT_vReinitStates`, `fn_otFindFamilyTypeOfFamilyTypeName`, `fn_p_stFreeEngineSuperObject`, `fn_szFindPersonalTypeNameOfPersonalType`, `fn_ucFindFamilyIdOfFamilyType`, `fn_ucFindPersonalIdOfPersonalType`, `fn_ucGetLinkingTypeInTransition`, `fn_v3dDataInitValueSAI`, `fn_vBeginTransition`, `fn_vEndTransition`, `fn_vInitTransitionHierarchy`, `fn_vPartiallyDestroyHierarchy`, `fn_vPlugMicroOnSO`, `fn_vRemoveCharactersFromTransitionSector`, `fn_vRemoveWorldSectInfo`, `fn_vSetLoadIsInProgress`, `fn_vStopEngineClock`

### 5. M17 — Display: sprites, shadows, deformations, sine — 37 functions (assumed)

Varied levels; dynamic shadows on transparent objects, morphing, sine effect.

Functions: `FIL_vDivideBitmapSurfaceBy2`, `GEO_vCreateTMPGeometricObjectWithEdges`, `GEO_xComputeNormalWeightedBySurf`, `GLD_vCloseErr`, `GLI_DRV_vDoCopyAdd0`, `GLI_DRV_vDoCopyMul0`, `GLI_DRV_vDoCopyTrans0`, `GLI_DRV_vSendBackgroundOpaqueSpriteWithUV`, `GLI_DX8_fn_vApplyChangesToVerticesAndUvsOfElementIndexedTrianglesOfObject`, `GLI_DX8_vApplyChangesToVerticesOfElementIndexedTrianglesOfObject`, `GLI_fn_SinusEffect_vSetFlag`, `GLI_fn_bAddModifierInList`, `GLI_fn_vSendTransparentSpriteElement`, `GLI_hComputeBlendRLI`, `GLI_lSendVisualSetToViewport2`, `GLI_lSendVisualSetToViewportBV2`, `GLI_vDrawDynamicShadowElem_OnlyLonelyEdges_ForTransparentObject`, `GLI_vDrawIndexedSprite`, `GLI_vDrawTransparentWorldSprites`, `GLI_vDrawWorldPlanarSpriteNow`, `GLI_vSetOutlineMode`, `GLI_vSinusEffectOnNormals`, `GLI_vSinusEffetOn3DVertexDstSrcNormal`, `GLI_v_AddNodeInZList`, `GLI_v_CalculateVectorsFor3DSpriteGen`, `HIE_fn_ulGetSuperObjectType`, `IPO_fn_vInternalComputeRLI_Add`, `IPO_fn_vInternalComputeRLI_Normal`, `ISI_fn_vFreeISI`, `ISI_hComputeBlendRLI`, `MAT_fn_bHasScale`, `MAT_fn_xGetXScale`, `VIG_fn_vCopyVignetteToBackBuffer`, `fn_vAddSubdivisionToAll`, `fn_vComputeMovedPointsObjectNormals`, `fn_vComputeNewVerticesForNode`, `shw_fn_vInternalDrawShadow`

### 6. M16 — Rare collisions and mechanics — 36 functions (assumed)

Rotating moving platforms, ledge climbing, hanging, slippery ground; see details.

Functions: `AI_vProcessSetPersoAtModulePosition`, `AI_vProcessSetPersoWithPerso`, `COL_fn_bCollideStaticElementSpheresWithStaticBoundingVolumes`, `COL_fn_vComputeBoundingBoxOfSphereAndBox`, `COL_fn_vUpdateMinMaxBoxWithPoint`, `COL_vComputeObjectParallelBox`, `COL_vCreateObjectListOfParallelBox`, `COL_xGetParallelBoxIndexOfElement`, `GAM_fn_ucGetFirstCallOfEvent`, `GAM_fn_ucGetTypeOfEvent`, `GEO_vAddObjectToArray`, `HIE_fn_ulGetSuperObjectType`, `INT_fn_bIntersectSegmentWithBox`, `MAT_fn_bAreEquivalentWithEps`, `MAT_fn_bAreRotationEquivalent`, `MAT_fn_vScale`, `MEC_fn_hGetFatherActor`, `MEC_fn_vAddSpeed`, `MEC_fn_vAddTiltSpeed`, `MEC_fn_vAdjustScaleData`, `MEC_fn_vAdjustScaleVector`, `MEC_fn_vClimbObstacleManagement`, `MEC_fn_vDeleteClimbBackFace`, `MEC_fn_vDeleteHangingObstacle`, `MEC_fn_vDynamicComputeAbsoluteMatrix`, `MEC_fn_vGroundGuess`, `MEC_fn_vOrient`, `MTH4D_fn_vCopyMatrix`, `MTH_M_xAbs`, `PLA_fn_vUpdateTransparencyForModules`, `SAI_fn_bInsertPointerInTable`, `fnIncDeltaTime`, `fnInvertPad`, `fnRandomPad`, `fn_lGetSubMapNumber`, `fn_vUnuseAllRulesFromSchedule`

### 7. M12 — Mirrors and portals — 17 functions (assumed)

Levels with a reflecting surface (mirror) and portals; "reflections" graphics options enabled.

Functions: `GEO_hGetVisualMaterialOfGeometricObjectElement`, `GEO_lCullingSphere`, `GEO_lGetIndexedTriangleNbFaces`, `GEO_vGetFaceOfIndexedTriangles`, `GEO_vSetElementVisibleInPortalFlag`, `GEO_xGetFaceMapDescriptorVisualMaterial`, `GLI_Material_fn_lGetTextureOp`, `GLI_fn_hGetTextureForRendering`, `GLI_fn_vCreateTextureForRendering`, `GLI_fn_vEndTextureRendering`, `GLI_pstCreateTemporaryTexture`, `GLI_vFreeTemporaryTexture`, `GLI_vRemoveLights`, `HIE_fn_ulGetSuperObjectType`, `HIE_fn_ulGetSuperObjectType`, `fn_iZCompare`, `fn_v_SetRotationOneCharacterImmediateTeleportation`

### 8. M13 — Particular dynamic lights — 17 functions (assumed)

Perso lights, spotlights (hot spot); see AI steps 459.

Functions: `GLI_bIsObjectIntersectWithHotSpotLight`, `GLI_vGetLightNearFar`, `GLI_vSetLightNearFar`, `GLI_xGetLightState`, `GLI_xSetLightMatrix`, `HIE_fn_SO_vClearSuperimposedFlag`, `HIE_fn_hGetChildNumber`, `SECT_fn_vAddTailDNMLightsListNode`, `SECT_fn_vIsolateDNMLightsListNode`, `SECT_fn_vSetHandleOfLightsInDNMLightsList`, `fn_bMSLightGetLocalLight`, `fn_bMSLightGetOnlyLocalLight`, `fn_hMSLightGetLightNodeInSector`, `fn_p_stMSLightGetLight`, `fn_vInsertObjectInSectorList`, `fn_vTurnMatrixY`, `fn_xComputeAngleOfPerso`

### 9. M04 — Lose then regain focus — 16 functions (assumed)

In game: Cmd-Tab to another application (or click outside the window), wait, come back. Do it again during a video (cinematic): VIDSPE_fn_vVideoLoseFocus.

Functions: `GLI_DRV_vDownLoadTextures`, `GLI_DRV_vUnLoadTextures`, `GLI_DX8_DesInitSpriteEngine`, `GLI_fn_vFreeTextureForBlit`, `GLI_lGetBigestSizeOfTexture`, `GLI_vReloadTextures`, `IPT_fn_vDesactivateAllEntryElements`, `MOR_fn_vRemoveAllMorphedObjects`, `SHW_fn_vDesInitShadow`, `VIDSPE_fn_vVideoLoseFocus`, `fn_b_MFCWinCm_GainFocus`, `fn_b_MFCWinCm_LooseFocus`, `fn_eGetEngineMode`, `fn_vDisplayRestoringDataBitmap`, `fn_vResetEngineFromPaused`, `fn_vSetEngineInPaused`

### 10. M11 — Water, heat and grass effects (GLI) — 15 functions (assumed)

Levels with rippling water surfaces (dive, splash), heat (fire), animated grass; graphics options at maximum.

Functions: `GrassFx_vCreateEffectFromEIT`, `GrassFx_vSetCurrentGrass`, `HEA_SpreadHeat`, `HEA_vClose`, `HEA_vGenerateTexture`, `HEA_vSetTexture`, `HEA_vSetTextureSize`, `ISI_ColISIToRGBForLightmapWithoutTexture`, `WAT_bInit`, `WAT_vClose`, `WAT_vRenderTextures`, `WAT_vSetTextureSize`, `WAT_vSetVertexBuffer`, `WAT_vSpreadImpulse`, `WaterFx_SetPosition`

### 11. M05 — Photo mode, then album — 14 functions (established)

In game: Photo key (F1), aim, Enter, answer Yes to "save the photo"; then Bonus menu > Album: open, next / previous photo, exit.

Functions: `ActivateInGameMenu2DPhoto`, `FIL_fn_vInvertRedAndBlue`, `FIL_fn_vSaveJPGInFile`, `FIL_fn_xWriteFile`, `GAM_fn_bGetSnapShotName`, `GLD_vGetBackBufferInStretched24BitsAA`, `GLI_IsThisPictureExist`, `GLI_Material_fn_stGetTexture`, `GLI_bLoadSnapShotTexture`, `GLI_vDeleteSnapShotTexture`, `GLI_vReleasePicture`, `GLI_vSavePicture`, `GLI_vTakePicture`, `GLI_xDeleteMaterial`

AI identifiers to arm (in `fix.lvl`): `procedure:861`, `procedure:872`, `procedure:874`

### 12. M15 — Sound: loading and unloading of banks, microphones — 14 functions (assumed)

Change level; levels that load/unload banks during play (procedures 752, 753); ADPCM streamed sounds whose buffer grows (usnd_realloc).

Functions: `HMU_fn_p_vRealloc`, `HMU_fn_p_vSndRealloc`, `fn_d_hGetInitObjectsTable`, `fn_d_hGetInitObjectsTable`, `fn_d_hGetInitObjectsTable`, `fn_d_hGetInitObjectsTable`, `fn_d_hGetInitObjectsTable`, `fn_p_stDynamGetDynamics`, `fn_p_stDynamGetDynamics`, `fn_p_stDynamGetDynamics`, `fn_p_vDynRealloc`, `fn_p_vGenRealloc`, `fn_p_vStaRealloc`, `fn_s32StringHexa2Int`

### 13. M01 — Quit the game through the menu, capture armed until the end of the process — 12 functions (established)

Pause menu > Quit, then main menu > Quit; do not kill rppc before the end.

Functions: `GLD_bDeleteViewport`, `GLI_fn_hRelease3DEnvironment`, `GLI_fn_vReleaseTextureForBlit`, `GLI_vFreeVertexBufferForRealTimeComputedGeometricObject`, `INO_fn_vDeleteAllPreCreatedConstantFFBEffectForAllDevices`, `INO_fn_vReleaseAllDevices`, `INO_fn_wDestroyDevice`, `INO_fn_wReleaseDevice`, `PLD_fn_vUnLoadFix`, `fn_vDesInitDeadLoop`, `fn_vLastDesinitEngine`, `fn_vLastDesinitFamilyStructure`

### 14. Rayman's situations (identifiers of `fix.lvl`) — 10 functions (assumed)

These identifiers are in `fix.lvl` (Rayman, menus, camera): present throughout the game, but executed only in a specific situation. Load any level, arm by identifier, and provoke the situation.

Identifiers to arm (11): `procedure:295`, `procedure:296`, `procedure:329`, `procedure:330`, `procedure:344`, `procedure:441`, `procedure:451`, `procedure:452`, `procedure:552`, `procedure:798`, `procedure:804`

| AI dispatch | Candidate identifiers | Functions |
|---|---|---|
| `fn_p_stSetCoordWP` | procedure:441 | `WP_fnb_WayPoint_IsDynamic`, `WP_fnv_WayPoint_SetVertex` |
| `fn_p_stChangeScreen` | procedure:344 | `GLI_xSetCameraRatio`, `fn_vChangeViewportRatio` |
| `fn_p_SetMechanicRealParameter` | procedure:295, procedure:296 | `DNM_fn_vSetHangingLimit` |
| `fn_p_HierFatherLink` | procedure:329, procedure:330 | `MEC_fn_vForcePlatformLink` |
| `fn_p_stSetScrollSpeed` | procedure:451, procedure:452 | `GLI_xSetMaterialTextureScrollingCoef` |
| `fn_p_stSubAnimProc` | procedure:552 | `fn_vSetCustombitSubAnim` |
| `fn_p_stSoundProcedureResume` | procedure:804 | `SND_fn_vResumeAllObjectTypeSound` |
| `fn_p_stSoundProcedurePause` | procedure:798 | `SND_fn_vPauseAllObjectTypeSound` |

### 15. M03 — Die in two ways — 10 functions (established)

(a) fall into the void with hit points remaining (fn_vInitAllObjectsWhenPlayerDead); (b) lose all hit points by being hit (fn_vReinitTheMap: reset of the map).

Functions: `GAM_p_stGetBlockEventSlotMemory`, `HIE_fn_lGetSuperObjectDrawMask`, `HIE_fn_vSetSuperObjectDrawMask`, `WPG_fn_vReinitAllGraphs`, `fn_vForceReinitAllObjects`, `fn_vInitAllObjectsWhenPlayerDead`, `fn_vReInitAllDynamicAlwaysActiveState`, `fn_vReinitTheMap`, `fn_vSnifThePlayerIsDead`, `fn_vSnifThePlayerIsDeadWithResurrectionAt`

AI identifiers to arm (in `fix.lvl`): `procedure:107`, `procedure:92`, `procedure:95`

### 16. M07 — Bonus pages and end of game — 9 functions (assumed)

Save generated with bonuses unlocked: Bonus menu > Recap (encrypted code), Extras (Xtra), Cinematics; then finish the game (endgame level: end page).

Functions: `fn_iAppendKey`, `fn_vDraw2DSelectedSpriteWithPercentAndUVs`, `fn_vDrawCinematicPage`, `fn_vDrawRecapPage`, `fn_vDrawXTraPage`, `fn_vEncodeKey`, `fn_vEncrypt`, `fn_vR3SetEndOfGame`, `fn_vXorEncrypt`

AI identifiers to arm (in `fix.lvl`): `procedure:851`, `procedure:852`, `procedure:853`, `procedure:854`

### 17. Level `tower_20` (world 9) — 8 functions (assumed)

Save generated at level `tower_20` (`tools/savetool.py`), play the whole level.

Identifiers to arm (4): `function:216`, `metaaction:2`, `procedure:1`, `procedure:473`

| AI dispatch | Candidate identifiers | Functions |
|---|---|---|
| `fn_p_stExecuteActionInit` | metaaction:2 | `fn_vSetActionParamp_stVertex`, `fn_vSetActionParamxValue` |
| `fn_p_stGetScrollSpeed` | function:216 | `GLI_DRV_bEndScene`, `fn_vGetScrollSpeedMatCollided` |
| `fn_p_stHitPointsProcedure` | procedure:1 | `fn_vSetHitPointsToInitValue`, `fn_vSetHitPointsToMaxValue` |
| `fn_p_stSetSPOCoordinates` | procedure:473 | `fn_v_TranslateOneSpoImmediateTeleportation`, `fn_v_TranslateOneWaypointImmediateTeleportation` |

### 18. Design variables of rare types — 8 functions (assumed)

Read or write of a design variable of a given type (table 0xf3b0). The type of the variables is declared in the models, not in the trees: the usage per level was not measured. Any long playthrough will meet them if a model declares some; otherwise they are dead.

- `fn_vSetFieldType0To255` (fieldtype:4)
- `fn_ucSetDsgVar0To65535` (dsgvartype:4)
- `fn_ucSetDsgVarList` (dsgvartype:9)
- `fn_ucGetDsgVarGameMaterial` (dsgvartype:16)
- `fn_ucGetDsgVar0To65535` (dsgvartype:4)
- `fn_ucGetDsgVarSOLinks` (dsgvartype:23)
- `fn_ucGetDsgVarLight` (dsgvartype:15)
- `fn_ucGetDsgVarInput` (dsgvartype:13)

### 19. M06 — Options menu: controls, texture quality, dialogs — 7 functions (assumed)

Options > Graphics: change the texture quality (textures recomputed); Options > Controls: redefine a key (AZERTY keyboard), "reset"; change the vibration; save from the menu (centered Yes/No dialog).

Functions: `GLI_lGetLog2n`, `IPT_fn_swConvertAZERTYtoQWERTY`, `IPT_fn_vStopFFBEffect`, `TEX_ucGetTextureQualityLevel`, `fn_vDrawCenteredYesNo`, `fn_vResetAllKeyRedef`, `fn_vSaveWithTheGoodScore`

### 20. M19 — Saves: delete and overwrite — 6 functions (assumed)

Load menu: delete a save, overwrite an existing save, new game on an occupied slot (procedures 718, 719, 727 of fix.lvl).

Functions: `SAV2_fn_bRemoveSaveFromDisk`, `SAV2_fn_vDeleteAField`, `SAV2_fn_vDeleteAllList`, `SAV2_fn_vDeleteAllPipeline`, `SAV2_fn_vFindGoodTypeAndOptionsFromString`, `SAV2_fn_vSetValueInPipeline`

AI identifiers to arm (in `fix.lvl`): `procedure:718`, `procedure:719`, `procedure:727`

### 21. Level `tower_40` (world 9) — 4 functions (assumed)

Save generated at level `tower_40` (`tools/savetool.py`), play the whole level.

Identifiers to arm (5): `function:93`, `procedure:44`, `procedure:45`, `procedure:46`, `procedure:337`

| AI dispatch | Candidate identifiers | Functions |
|---|---|---|
| `fn_p_stFixePositionZDx` | procedure:337 | `COL_vGetMinMaxPointOfIndexedAlignedBox`, `COL_vGetPointOfObject` |
| `fn_p_stColorFunction` | function:93 | `fn_lAddColor` |
| `fn_p_stFogProcedure` | procedure:44, procedure:45, procedure:46 | `fn_vConvertParamToColor` |

### 22. Level `swamp_81` (world 3) — 3 functions (assumed)

Save generated at level `swamp_81` (`tools/savetool.py`), play the whole level.

Identifiers to arm (3): `function:79`, `procedure:456`, `procedure:457`

| AI dispatch | Candidate identifiers | Functions |
|---|---|---|
| `fn_p_stFreezeAnim` | procedure:456, procedure:457 | `ANI_fn_vFreeze`, `ANI_fn_vUnFreeze` |
| `fn_p_stMiscFunction` | function:79 | `fn_ulGetNumberOfAlwaysBelongingToMe` |

### 23. M10 — Mouse in game — 3 functions (assumed)

Photo mode and menus with the mouse; inputs defined on the mouse.

Functions: `IPT_fn_bIsKeyWordValid_MouseAxePosition`, `IPT_fn_bIsKeyWordValid_MouseJustPressed`, `IPT_fn_bIsKeyWordValid_MouseJustReleased`

### 24. M18 — Split screen / several views — 3 functions (assumed)

Multiplayer bonus mode if offered (GAM_MultiVP).

Functions: `AGO_vReDisplayAllParts`, `GLI_vRemoveLights`, `TXT_vAfficheSimple`

### 25. Level `menu_10` (world 2) — 1 function (assumed)

Save generated at level `menu_10` (`tools/savetool.py`), play the whole level.

Identifiers to arm (2): `procedure:701`, `procedure:703`

| AI dispatch | Candidate identifiers | Functions |
|---|---|---|
| `fn_p_stVideoProcedure` | procedure:701, procedure:703 | `VID_fn_vSetVideoQuality` |

### 26. Level `intro_17` (world 1) — 1 function (assumed)

Save generated at level `intro_17` (`tools/savetool.py`), play the whole level.

Identifiers to arm (1): `procedure:711`

| AI dispatch | Candidate identifiers | Functions |
|---|---|---|
| `fn_p_stStartCine` | procedure:711 | `fn_vStopEngineCinematics` |

### 27. M08 — Type "reverse" on the keyboard in game — 1 function (established)

Inverts the mirror of all the cameras (CAM_fn_vSetMirrorFlag).

Functions: `CAM_fn_vSetMirrorFlag`

### 28. M20 — Launch the game with the option "-level:<niveau>" — 1 function (established)

fn_vFirstInitEngine then imposes the first level (fn_vSetFirstLevelName); the rppc launcher must pass the argument on.

Functions: `fn_vSetFirstLevelName`

## Unreachable in game

These functions can only be verified at the random bench or on constructed states.

| Reason | Functions | Status |
|---|---:|---|
| I-IA: AI absent from the data: identifiers (keyword, field, meta-action, node type, procedure, function, condition) that no behavior tree uses, neither Mac nor PC | 70 | established |
| I-NONBIN: non-binarized loading / tools: tables of the mini-structures (Alloc, SizeOf, Free) and light visualization objects, never called when the levels are loaded in binary | 63 | assumed |
| I-SND3D: callbacks of the sound library for positional sound (microphones, object types) never called by the sound driver of the port | 39 | assumed |
| I-FORMAT: file formats absent from the data or not chosen by the port (BMP, TGA, PNG, JPG loaded; the vignettes and images of the installation are in the .cnt containers) | 16 | assumed |
| I-DEMO: engine demo (DEMO_*): no Demos\<niveau>\ file in the installation | 13 | established |
| I-IPT: input keyword types (sequences, key released, negation, action validated) that no input of fix.lvl seems to use: they would be evaluated at each tick if they existed, never captured | 10 | assumed |
| I-DEBUG: debugging: development keys (engine screenshot, map selection, debug cameras), "monkey" mode | 9 | assumed |
| I-ERR: error paths (DirectX, Erm, messages): only on failure | 8 | assumed |
| I-NEVERSET: trigger variable never set to a non-zero value in the binary | 7 | established |

### I-IA (70)

AI absent from the data: identifiers (keyword, field, meta-action, node type, procedure, function, condition) that no behavior tree uses, neither Mac nor PC.

Identifiers involved (listing of the trees, Mac and PC): keywords 18 (`EngineGoto`), 22, 27, 31, 32, 34 to 36 (`While`); fields 4 to 6, 8 to 10, 18, 19; meta-actions 3 to 12 (`WaitEndOfAction`, `WaitEndOfAnim`, all the `CamCine…`); node types 6, 7 (macros), 8 (end of tree, never evaluated), 15, 19, 21, 26, 33, 35, 36, 38 (constant vector, DsgVarId, LipsSynchro, SOLinks, game material, particle generator, color, light); procedures and functions of the "mario / strafe / back" cameras, of the links (`LNK_`), of the formatted texts, of the perso lights. Reliability of the listing: 228 of the 231 captured AI functions are found in it.

`GLI_xSetLightColor`, `GLI_xSetLightState`, `TEXT_vComputeLengthOgString`, `TFMT_pszReadNextChar2`, `TFMT_wPositionModulesAccordingToText`, `TFMT_wPositionModulesAccordingToText2`, `fn_BackMode`, `fn_CheckNewCutPoint`, `fn_CrunchLink`, `fn_DeleteCutPoint`, `fn_DisplayLinkSegment`, `fn_InsertCutPoint`, `fn_Launch`, `fn_MarioMode`, `fn_MoveCutPoint`, `fn_NetReceiveEvents`, `fn_RotateVectorByAngle`, `fn_StrafeLockMode`, `fn_p_stBeginWhileKeyWord`, `fn_p_stCamCineInit`, `fn_p_stEndWhileKeyWord`, `fn_p_stEngineGotoKeyWord`, `fn_p_stEvalBeginMacro`, `fn_p_stEvalColor`, `fn_p_stEvalConstantVector`, `fn_p_stEvalDsgVarId`, `fn_p_stEvalEndMacro`, `fn_p_stEvalEndOfTree`, `fn_p_stEvalGameMaterialRef`, `fn_p_stEvalLight`, `fn_p_stEvalLipsSynchroRef`, `fn_p_stEvalParticleGenerator`, `fn_p_stEvalSOLinksRef`, `fn_p_stGetActionParamp_stVertex`, `fn_p_stNoActionKeyWord`, `fn_p_stNoGMTKeyWord`, `fn_p_stNoInputKeyWord`, `fn_p_stNoSOLinksWord`, `fn_p_stSkipWhile`, `fn_p_stWhileKeyWord`, `fn_ucCamCineMoveAToBTgtAC`, `fn_ucCamCineMoveAToBTgtC`, `fn_ucCamCinePosAMoveTgtBToC`, `fn_ucCamCinePosATgtB`, `fn_ucCamCinePosATgtBTurnPosH`, `fn_ucCamCinePosATgtBTurnPosV`, `fn_ucCamCinePosATgtBTurnTgtH`, `fn_ucCamCinePosATgtBTurnTgtV`, `fn_ucGetFieldAbsoluteAxisZ`, `fn_ucGetFieldAbsoluteAxisZ`, `fn_ucGetFieldAbsoluteAxisZ`, `fn_ucGetFieldPrevComportReflex`, `fn_ucGetFieldShadowScaleX`, `fn_ucGetFieldShadowScaleY`, `fn_ucGetFieldSystemDate`, `fn_ucGetFieldSystemTime`, `fn_ucSetFieldShadowScaleX`, `fn_ucSetFieldShadowScaleY`, `fn_ucWaitEndOfAction`, `fn_ucWaitEndOfAnim`, `fn_vCrashTheGame`, `fn_vImplementChannelUpdate`, `fn_vMSLightSetColorRGBA`, `fn_vMSLightSetOnOff`, `fn_xAngleVectorVertical`, `fn_xAngleVectorXOY`, `fn_xGetActionParamxValue`, `fnv_MoveAToB`, `fnv_TurnAWithB`, `mac_strchr`

### I-NONBIN (63)

non-binarized loading / tools: tables of the mini-structures (Alloc, SizeOf, Free) and light visualization objects, never called when the levels are loaded in binary.

`CAM_fn_ulCineinfoSizeOf`, `CAM_fn_vCineinfoAlloc`, `CAM_fn_vCineinfoCopyClone`, `CAM_fn_vCineinfoFree`, `GEO_fn_vAddObjectToSphere`, `GEO_fn_vComputeBoundingSphereOfOneSphereAndOnePoint`, `GEO_fn_vComputeBoundingSphereOfTwoSpheres`, `GEO_fn_vUpdateMinMaxBoxWithPoint`, `GEO_hGetParallelBox`, `GEO_vComputeObjectParallelBox`, `GEO_vCreateElementCones`, `GEO_vCreateElementSpheres`, `GEO_vCreateObjectListOfParallelBox`, `GEO_vEndModifyObject`, `GEO_vSetCenterPointOfIndexedSphere`, `GEO_vSetPointsOfIndexedCone`, `GEO_vSetRadiusOfIndexedCone`, `GEO_vSetRadiusOfIndexedSphere`, `GEO_vSetVisualMaterialOfIndexedCone`, `GEO_vSetVisualMaterialOfIndexedSphere`, `GEO_xComputeIndexUsedByElements`, `GEO_xComputeObjectNormals`, `GEO_xGetParallelBoxIndexOfElement`, `GLI_vCopyLight`, `GLI_vRemoveLightForInit`, `GLI_vStoreLightForInit`, `GLI_xCreateLight`, `GLI_xSetMaterialColor`, `GMT_fn_hCreateFor3DOS`, `GMT_fn_vCopyFor3DOS`, `GMT_fn_vDestroyFor3DOS`, `PLD_szAnimationName`, `PLD_szFixKeyFramesName`, `PLD_szKeyFramesName`, `PLD_szLanguageName`, `PLD_szLvlKeyFramesName`, `PLD_szVertexBufferName`, `SAI_fn_bInsertMTHRealInTable`, `SAI_fn_bInsertMTHVectorInTable`, `SECT_fn_hCreateElementLstDNMLights`, `fn_h_3dDataRealAlloc`, `fn_pCreateCone`, `fn_pCreateSphere`, `fn_pstAllocMind`, `fn_ul3dDataSizeOf`, `fn_ulCollSetSizeOf`, `fn_ulLightSizeOf`, `fn_ulMSSoundSizeOf`, `fn_ulMicroSizeOf`, `fn_ulSectInfoSizeOf`, `fn_ulStdGameSizeOf`, `fn_v3dDataAlloc`, `fn_vBrainAlloc`, `fn_vLightAlloc`, `fn_vLightCopyClone`, `fn_vLightDesinit`, `fn_vLightFree`, `fn_vLightInit`, `fn_vMSSoundDesinit`, `fn_vMicroAlloc`, `fn_vMicroCopyClone`, `fn_vMicroDesinit`, `fn_vStdGameAlloc`

### I-SND3D (39)

callbacks of the sound library for positional sound (microphones, object types) never called by the sound driver of the port.

`fn_bGhostObjectInfo`, `fn_bGhostObjectRollOff`, `fn_bObjectPosition`, `fn_bObjectPositionNull`, `fn_bObjectTypeAmbianceInfo`, `fn_bObjectTypeAnimationInfo`, `fn_bObjectTypeAnimationVelocity`, `fn_bObjectTypeMusicInfo`, `fn_bObjectTypeVoiceInfo`, `fn_bRetObjectRollOffNull`, `fn_rGetMicroCoordinateX`, `fn_rGetMicroCoordinateY`, `fn_rGetMicroCoordinateZ`, `fn_rGetMicroNormalX`, `fn_rGetMicroNormalY`, `fn_rGetMicroNormalZ`, `fn_rGetMicroTangentX`, `fn_rGetMicroTangentY`, `fn_rGetMicroTangentZ`, `fn_rGetMicroVelocityX`, `fn_rGetMicroVelocityY`, `fn_rGetMicroVelocityZ`, `fn_s32ObjectTypeAnimationExtraCoef`, `fn_s32ObjectTypeAnimationVX`, `fn_s32ObjectTypeAnimationVY`, `fn_s32ObjectTypeAnimationVZ`, `fn_s32ObjectTypeAnimationX`, `fn_s32ObjectTypeAnimationY`, `fn_s32ObjectTypeAnimationZ`, `fn_vDynamSetUsedMechanics`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`, `fn_vMSSoundSetSaturationDistance`

### I-FORMAT (16)

file formats absent from the data or not chosen by the port (BMP, TGA, PNG, JPG loaded; the vignettes and images of the installation are in the .cnt containers).

`FIL_fn_vCloseFile`, `FIL_fn_vLoadBMPFromFileWithInvertPicture`, `FIL_fn_vLoadBMPFromFileWithoutInvertPicture`, `FIL_fn_vLoadPNGFromFileWithoutInvertPicture`, `FIL_fn_vLoadTGAFromFileWithInvertPicture`, `FIL_fn_vLoadTGAFromFileWithoutInvertPicture`, `FIL_fn_vOpenFile`, `FIL_fn_vPngReadFunction`, `FIL_fn_vPngWriteFunction`, `FIL_fn_vSavePNGInFile`, `FIL_fn_vSeekSet`, `FIL_fn_xReadFile`, `GLD_vBitmapConvert16bPixelFormat`, `GLD_vBitmapConvert24bTo16bPixelFormat`, `GLD_vSetDefinedPixelFormat`, `GLI_fn_vGetSurfacePixelFormat`

### I-DEMO (13)

engine demo (DEMO_*): no Demos\<niveau>\ file in the installation.

Only path: `DEMO_fn_bUpdateDynamicHierarchy` / `DEMO_fn_vReadAndTreatAllExtendedFlag` (playback of a recorded demo). See `docs/en/couverture_captures.md`.

`ActivateCheapCharacter`, `AddCheapCharacter`, `CINE_fn_hGetCineAtIndex`, `MTH4D_fn_vCopy3DTo4DVector`, `Mmg_fn_p_vGiveTheBeginingAddress`, `SND_fn_vSetSwitchMaterial`, `TMR_fn_wWait`, `fn_hGetVisualMaterialFromIndex`, `fn_vMSLightSetLocalLight`, `fn_vMSLightSetOnlyLocalLight`, `fn_vTimerWait`, `fn_vUpdateCharacterSkinList`, `lCreateCheapCharacterList`

### I-IPT (10)

input keyword types (sequences, key released, negation, action validated) that no input of fix.lvl seems to use: they would be evaluated at each tick if they existed, never captured.

`IPT_fn_bIsKeyWordValid_ActionInvalidated`, `IPT_fn_bIsKeyWordValid_ActionJustInvalidated`, `IPT_fn_bIsKeyWordValid_ActionJustValidated`, `IPT_fn_bIsKeyWordValid_KeyJustPressed`, `IPT_fn_bIsKeyWordValid_KeyJustReleased`, `IPT_fn_bIsKeyWordValid_KeyReleased`, `IPT_fn_bIsKeyWordValid_Not`, `IPT_fn_bIsKeyWordValid_Sequence`, `IPT_fn_bIsKeyWordValid_SequenceKey`, `IPT_fn_bIsKeyWordValid_SequenceKeyEnd`

### I-DEBUG (9)

debugging: development keys (engine screenshot, map selection, debug cameras), "monkey" mode.

`CAM_fn_bCineInfoGetIsDebugCamera`, `FIL_fn_vSaveGFInFile`, `GAM_fn_vReadStringInUbiIniFile`, `GLD_vGetFrontBufferIn24BitsAA`, `GLI_DRV_bGetFrontBufferIn24BppFormat`, `INO_fn_vSetMonkeyValue`, `fn_hGetDebugCamera`, `fn_vFillLevelNameArrayWithBinarizedLevels`, `fn_vGetAndSaveSnapShotOfScreenAsBMP`

### I-ERR (8)

error paths (DirectX, Erm, messages): only on failure.

`Erm_fn_iMessageBox`, `Erm_fn_v_PrintErrMsgWithPersonalMsg`, `Erm_fn_v_Printsz`, `GLI_DRV_fn_vDX8Error`, `INO_fn_vUpdateLastError`, `TXT_vAfficheSimple2`, `fn_uiReturnBppFromD3DFORMAT`, `fn_vOnAIErm_M_UpdateLastError`

### I-NEVERSET (7)

trigger variable never set to a non-zero value in the binary.

`GAM_g_bReInitDynamicActorsAtChange` (0x16ba64) is loaded only by `GAM_fn_vAskToChangeLevel`, which resets it to 0: never true. `GAM_fn_hGetSubMapPosition`: change of sub-map ("niveau$n$p") within the same level; no string of this format in the `.lvl` files (assumed).

`GAM_fn_hGetSubMapPosition`, `HIE_fn_hGetSuperObjectFirstChild`, `HIE_fn_hGetSuperObjectObject`, `HIE_fn_ulGetSuperObjectType`, `fn_p_stDynamGetDynamics`, `fn_vReInitAllDynamicActors`, `fn_vReinitActors`

## Appendix: rare particle types per level

First constant argument of procedure 653 (`AGO_vAddParticle`) in the behavior trees; types used in at most 6 levels (types ≥ 10000 are AGO3: type − 10000). For the AGO2 functions and the types without a written `CreateTypeN`, play these levels first.

| Type | Levels |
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

## Limits and next steps

- The "assumed" steps rest on the graph and the names: a step that captures nothing is information (function probably dead) to be recorded here.
- AI dispatches: only reading the C case (`case`/`eProcId ==`) tells which identifier leads to which function; the list of candidates may contain identifiers that do not lead to it.
- Capture by identifier: most of the functions of the AI steps are behind dispatches already captured (2 snapshots at most); arming by identifier (and not by function) is essential.
- Particle types ≥ 1000 and AGO2 types: the mapping goes through `AGO_vAddParticleContd` (not decompiled); reading it would give the exact levels of the 30 AGO2 functions.
- Design variables (`IA?`): list the types declared by the models of each level.

