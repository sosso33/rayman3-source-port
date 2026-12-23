#!/usr/bin/env python3
"""Plan de capture : affecte chaque fonction de v9_reste.txt à une étape (ou à une raison d'inatteignabilité),
à partir d'analyse.json (graphe d'appels), usage2.json / ai_usage.json (identifiants de l'IA par niveau),
ago_types.json (types de particules par niveau) et de règles écrites à la main (ci-dessous). Écrit plan.json.

EN: Capture plan: assigns each function of v9_reste.txt to a step (or to a reason for unreachability), from
analyse.json (call graph), usage2.json / ai_usage.json (AI identifiers per level), ago_types.json (particle
types per level) and hand-written rules (below). Writes plan.json."""
import json, os
from collections import defaultdict, Counter
HERE = os.path.dirname(os.path.abspath(__file__))
A = json.load(open(HERE + '/analyse.json'))
LV = json.load(open(os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../build/levels_for_capture.json'))))
ORDER = LV['ordre']
WORLD = LV['monde']

# ---------------------------------------------------------------- étapes (moteur et menus)
# statut : E = établi (code lu / données relevées), S = supposé
# EN: ---------------------------------------------------------------- steps (engine and menus)
# status: E = established (code read / data observed), S = assumed
STEPS = {
 'M01': ('Quitter le jeu par le menu, capture armée jusqu\'à la fin du processus',
         'Menu pause > Quitter, puis menu principal > Quitter ; ne pas tuer rppc avant la fin.', 'E'),
 'M02': ('Changer de niveau en jouant (sortie de niveau → niveau suivant, avec transition)',
         'Sauvegarde générée juste avant une sortie (ex. wood_11 → wood_10, swamp_82 → swamp_81), franchir la '
         'sortie ; puis revenir à la carte / au menu depuis un niveau. Armer avant la sortie.', 'S'),
 'M03': ('Mourir de deux façons',
         '(a) tomber dans le vide avec des points de vie restants (fn_vInitAllObjectsWhenPlayerDead) ; '
         '(b) perdre tous les points de vie sous les coups (fn_vReinitTheMap : remise à zéro de la carte).', 'E'),
 'M04': ('Perdre puis reprendre le focus',
         'En jeu : Cmd-Tab vers une autre application (ou clic hors de la fenêtre), attendre, revenir. '
         'Refaire pendant une vidéo (cinématique) : VIDSPE_fn_vVideoLoseFocus.', 'S'),
 'M05': ('Mode photo, puis album',
         'En jeu : touche Photo (F1), viser, Entrée, répondre Oui à « sauvegarder la photo » ; puis menu '
         'Bonus > Album : ouvrir, photo suivante / précédente, sortir.', 'E'),
 'M06': ('Menu Options : commandes, qualité des textures, dialogues',
         'Options > Graphismes : changer la qualité des textures (recalcul des textures) ; Options > Commandes : redéfinir une touche (clavier AZERTY), « réinitialiser » ; changer la vibration ; '
         'sauvegarder depuis le menu (dialogue Oui/Non centré).', 'S'),
 'M07': ('Pages Bonus et fin de partie',
         'Sauvegarde générée avec bonus débloqués : menu Bonus > Récapitulatif (code chiffré), Extras (Xtra), '
         'Cinématiques ; puis finir le jeu (niveau endgame : page de fin).', 'S'),
 'M08': ('Taper « reverse » au clavier en jeu', 'Inverse le miroir de toutes les caméras (CAM_fn_vSetMirrorFlag).',
         'E'),
 'M09': ('Manette branchée (avec retour de force si possible)',
         'Brancher une manette reconnue avant le lancement ; jouer avec ; la débrancher et la rebrancher ; '
         'activer la vibration. Dépend du support des manettes dans rppc.', 'S'),
 'M10': ('Souris en jeu', 'Mode photo et menus à la souris ; entrées définies sur la souris.', 'S'),
 'M11': ('Effets d\'eau, de chaleur et d\'herbe (GLI)',
         'Niveaux avec surfaces d\'eau à ondes (plonger, éclabousser), chaleur (feu), herbe animée ; '
         'options graphiques au maximum.', 'S'),
 'M12': ('Miroirs et portails',
         'Niveaux avec surface réfléchissante (miroir) et portails ; options graphiques « reflets » activées.', 'S'),
 'M13': ('Lumières dynamiques particulières', 'Lumières de perso, projecteurs (hot spot) ; voir étapes IA 459.',
         'S'),
 'M14': ('Particules (AGO, AGO2) de types rares', 'Voir l\'annexe « types de particules par niveau ».', 'S'),
 'M15': ('Son : chargement et déchargement de banques, micros',
         'Changer de niveau ; niveaux qui chargent/déchargent des banques en cours de jeu (procédures 752, 753) ; '
         'sons en flux ADPCM dont le tampon grandit (usnd_realloc).',
         'S'),
 'M16': ('Collisions et mécanique rares',
         'Plates-formes mobiles tournantes, escalade de rebord, accrochage, sol glissant ; voir détail.', 'S'),
 'M17': ('Affichage : sprites, ombres, déformations, sinus',
         'Niveaux variés ; ombres dynamiques sur objets transparents, morphing, effet de sinus.', 'S'),
 'M18': ('Écran partagé / plusieurs vues', 'Mode bonus multijoueur si proposé (GAM_MultiVP).', 'S'),
 'M20': ('Lancer le jeu avec l\'option « -level:<niveau> »',
         'fn_vFirstInitEngine impose alors le premier niveau (fn_vSetFirstLevelName) ; il faut que le lanceur de rppc '
         'transmette l\'argument.', 'E'),
 'MXX': ('Branche non élucidée sous une fonction déjà capturée',
         'L\'appelant est capturé ; la condition qui mène à la fonction n\'a pas été identifiée.', 'S'),
}
INAT = {
 'I-IA': 'IA absente des données : identifiants (mot-clé, champ, méta-action, type de nœud, procédure, fonction, '
         'condition) qu\'aucun arbre de comportement n\'utilise, ni Mac ni PC',
 'I-DEMO': 'démo du moteur (DEMO_*) : aucun fichier Demos\\<niveau>\\ dans l\'installation',
 'I-DEBUG': 'mise au point : touches de développement (capture d\'écran du moteur, choix de carte, caméras de mise '
            'au point), mode « monkey »',
 'I-NONBIN': 'chargement non binarisé / outils : tables des mini-structures (Alloc, SizeOf, Free) et objets de '
             'visualisation des lumières, jamais appelés quand les niveaux sont chargés en binaire',
 'I-NEVERSET': 'variable de déclenchement jamais mise à une valeur non nulle dans le binaire',
 'I-FORMAT': 'formats de fichiers absents des données ou non choisis par le portage (BMP, TGA, PNG, JPG '
             'chargés ; les vignettes et images de l\'installation sont dans les conteneurs .cnt)',
 'I-ERR': 'chemins d\'erreur (DirectX, Erm, messages) : seulement sur échec',
 'I-IPT': 'types de mots-clés d\'entrée (séquences, touche relâchée, négation, action validée) qu\'aucune '
          'entrée de fix.lvl ne semble utiliser : évalués à chaque trame s\'ils existaient, jamais capturés',
 'I-SND3D': 'rappels de la bibliothèque de son pour le son positionnel (micros, types d\'objets) jamais appelés '
            'par le pilote son du portage',
}
# statut des raisons d'inatteignabilité
# EN: status of the reasons for unreachability
INAT_ST = {'I-IA': 'E', 'I-DEMO': 'E', 'I-DEBUG': 'S', 'I-NONBIN': 'S', 'I-NEVERSET': 'E', 'I-FORMAT': 'S',
           'I-ERR': 'S', 'I-SND3D': 'S', 'I-IPT': 'S'}

# ---------------------------------------------------------------- règles par nom (ou par décalage)
# EN: ---------------------------------------------------------------- rules by name (or by offset)
N = {}
def put(code, *names):
    for n in names:
        N[n] = code

put('M01', 'fn_vLastDesinitEngine', 'fn_vLastDesinitFamilyStructure', 'fn_vDesInitDeadLoop', 'PLD_fn_vUnLoadFix',
    'GLI_vFreeVertexBufferForRealTimeComputedGeometricObject', 'GLI_fn_vReleaseTextureForBlit',
    'GLI_fn_hRelease3DEnvironment', 'GLD_bDeleteViewport', 'INO_fn_vReleaseAllDevices', 'INO_fn_wDestroyDevice',
    'INO_fn_wReleaseDevice', 'INO_fn_vDeleteAllPreCreatedConstantFFBEffectForAllDevices')
put('M02', 'TMR_fn_wStopTimer', 'fn_vStopEngineClock', 'fn_vPartiallyDestroyHierarchy', 'fn_vRemoveWorldSectInfo',
    'fn_vRemoveCharactersFromTransitionSector', 'fn_otFindFamilyTypeOfFamilyTypeName', 'CAM_fn_vInvalidateViewports',
    'GLI_fn_vHandleArrayOfGeometricBeforeEndingPart2', 'GLI_vCleanAllSpecificData', 'fn_vEndTransition',
    'fn_vSetLoadIsInProgress', 'fn_vBeginTransition', 'fn_vInitTransitionHierarchy', 'fn_vPlugMicroOnSO',
    'HIE_fn_vApplyFunctionOnHierarchy', 'fn_v3dDataInitValueSAI', 'GAM_fn_bIsFamilyToLoad', 'GAM_fn_vSetFamilyToLoad',
    'fn_szFindPersonalTypeNameOfPersonalType', 'fn_ucFindFamilyIdOfFamilyType', 'PLD_fn_vClearAnimationsBanks',
    'GAM_fn_bIsActorToLoad', 'fn_ucFindPersonalIdOfPersonalType', 'GLI_fn_vResetBigGlobalCamera',
    'MEC_fn_vImposeActorMatrix', 'IPO_fn_fGetPreviousRatioForIPO', 'IPO_fn_bIPOIsUpToDate',
    'IPO_fn_vInternalComputeRLI', 'IPO_fn_vUpdateAllIPOAfterTransition', 'TXT_vReinitStates',
    'GLI_fn_vFindAndFlagLightReflectionObject', 'GLI_DX8_vFreeIndexBufferForShadowVol', 'fn_p_stFreeEngineSuperObject',
    'MAT_fn_vCopy', 'fn_ucGetLinkingTypeInTransition', 'CAM_fn_vForceBestPosition',
    )
put('M20', 'fn_vSetFirstLevelName')
put('M06', 'GLI_lGetLog2n', 'TEX_ucGetTextureQualityLevel')
put('M03', 'WPG_fn_vReinitAllGraphs', 'fn_vReinitTheMap', 'fn_vReInitAllDynamicAlwaysActiveState',
    'GAM_p_stGetBlockEventSlotMemory', 'fn_vInitAllObjectsWhenPlayerDead', 'fn_vForceReinitAllObjects',
    'HIE_fn_vSetSuperObjectDrawMask', 'HIE_fn_lGetSuperObjectDrawMask')
put('M04', 'GLI_fn_vFreeTextureForBlit', 'GLI_DRV_vUnLoadTextures', 'GLI_DRV_vDownLoadTextures',
    'GLI_DX8_DesInitSpriteEngine', 'GLI_vReloadTextures', 'GLI_lGetBigestSizeOfTexture',
    'IPT_fn_vDesactivateAllEntryElements', 'VIDSPE_fn_vVideoLoseFocus', 'fn_b_MFCWinCm_GainFocus',
    'fn_b_MFCWinCm_LooseFocus', 'fn_vDisplayRestoringDataBitmap', 'fn_vResetEngineFromPaused',
    'fn_vSetEngineInPaused', 'fn_eGetEngineMode', 'SHW_fn_vDesInitShadow', 'MOR_fn_vRemoveAllMorphedObjects')
put('M05', 'GLI_vSavePicture', 'GLI_IsThisPictureExist', 'GLI_vReleasePicture', 'GLI_bLoadSnapShotTexture',
    'GLI_vDeleteSnapShotTexture', 'GLI_xDeleteMaterial', 'GLI_Material_fn_stGetTexture', 'FIL_fn_vSaveJPGInFile',
    'FIL_fn_xWriteFile', 'FIL_fn_vInvertRedAndBlue')
put('M06', 'fn_vResetAllKeyRedef', 'fn_vSaveWithTheGoodScore', 'IPT_fn_vStopFFBEffect', 'fn_vDrawCenteredYesNo',
    'IPT_fn_swConvertAZERTYtoQWERTY')
put('M07', 'fn_vDrawRecapPage', 'fn_vDrawXTraPage', 'fn_vDrawCinematicPage', 'fn_vDraw2DSelectedSpriteWithPercentAndUVs',
    'fn_vEncodeKey', 'fn_vEncrypt', 'fn_vXorEncrypt', 'fn_iAppendKey')
put('M08', 'CAM_fn_vSetMirrorFlag')
put('M09', 'INO_fn_vActualizeHistoricJoystick', 'INO_fn_vUpDateDirectionJoystick', 'INO_fn_wRealReadJoystick',
    'INO_fn_wReadJoystick', 'INO_fn_wInitJoystickCaps', 'INO_fn_wIsConnected', 'INO_fn_wReadAllDevices',
    'INO_fn_uwJoyPreviousDirections', 'INO_M_fGetJoyPos', 'INO_fn_ulJoyPreviousButtons', 'INO_fn_hConnectThisDevice',
    'INO_fn_bEnumEffectsProc', 'INO_fn_vStopFFBEffect', 'IPT_fn_bIsKeyWordValid_JoystickOrPadReleased',
    'IPT_fn_bIsKeyWordValid_JoystickOrPadJustReleased', 'IPT_fn_bIsKeyWordValid_JoystickOrPadJustPressed',
    'IPT_fn_bIsKeyWordValid_JoystickReleased', 'IPT_fn_bIsKeyWordValid_JoystickPressed',
    'IPT_fn_bIsKeyWordValid_JoystickJustReleased', 'IPT_fn_bIsKeyWordValid_JoystickJustPressed',
    'IPT_fn_bIsKeyWordValid_JoystickCorrectedNormValue', 'IPT_fn_bIsKeyWordValid_JoystickTrueNormValue',
    'IPT_fn_bIsKeyWordValid_JoystickAngularValue', 'IPT_fn_bIsKeyWordValid_PadReleased',
    'IPT_fn_bIsKeyWordValid_PadPressed', 'IPT_fn_bIsKeyWordValid_SequencePadEnd', 'IPT_fn_bIsKeyWordValid_SequencePad')
put('M10', 'IPT_fn_bIsKeyWordValid_MouseJustReleased', 'IPT_fn_bIsKeyWordValid_MouseJustPressed',
    'IPT_fn_bIsKeyWordValid_MouseAxePosition')
put('M11', 'HEA_vSetTexture', 'HEA_SpreadHeat', 'HEA_vClose', 'HEA_vGenerateTexture', 'HEA_vSetTextureSize',
    'WAT_vRenderTextures', 'WAT_vSpreadImpulse', 'WAT_vSetVertexBuffer', 'WAT_vClose', 'WAT_bInit', 'WAT_vSetTextureSize',
    'WaterFx_SetPosition', 'GrassFx_vSetCurrentGrass', 'GrassFx_vCreateEffectFromEIT', 'ISI_ColISIToRGBForLightmapWithoutTexture')
put('M12', 'GEO_xGetFaceMapDescriptorVisualMaterial', 'GEO_hGetVisualMaterialOfGeometricObjectElement',
    'GLI_fn_hGetTextureForRendering', 'GLI_fn_vEndTextureRendering', 'GLI_fn_vCreateTextureForRendering',
    'GLI_pstCreateTemporaryTexture', 'GLI_vFreeTemporaryTexture', 'fn_iZCompare', 'GLI_Material_fn_lGetTextureOp',
    'fn_v_SetRotationOneCharacterImmediateTeleportation', 'GEO_lCullingSphere', 'GEO_vSetElementVisibleInPortalFlag',
    'GEO_lGetIndexedTriangleNbFaces', 'GEO_vGetFaceOfIndexedTriangles')
put('M13', 'GLI_vGetLightNearFar', 'GLI_vSetLightNearFar', 'GLI_xSetLightMatrix', 'GLI_xGetLightState',
    'fn_xComputeAngleOfPerso', 'fn_vTurnMatrixY', 'GLI_bIsObjectIntersectWithHotSpotLight',
    'SECT_fn_vSetHandleOfLightsInDNMLightsList', 'fn_p_stMSLightGetLight', 'HIE_fn_hGetChildNumber',
    'SECT_fn_vAddTailDNMLightsListNode', 'fn_bMSLightGetOnlyLocalLight', 'fn_bMSLightGetLocalLight',
    'SECT_fn_vIsolateDNMLightsListNode', 'fn_hMSLightGetLightNodeInSector', 'fn_vInsertObjectInSectorList',
    'HIE_fn_SO_vClearSuperimposedFlag')
put('M14', 'AGO_vCreateFootStep', 'LUM_TestPosition', 'AGO2_vClearParticlesOfThatTypeWithChannel',
    'AGO2_bIsTypeAlreadyExists', 'AGO2_MEM_Shrink', 'INT_fn_xDistancePointToLine', 'SND_fn_vSetNearestMicro',
    'GLI_vDisplayWorldTriangle', 'GLI_DX8_vDisplayWorldTriangle', 'GLI_vDrawWorldSpriteWithUVAnimation',
    'GLI_vDisplaySerialLeaves', 'GLI_vDrawWorldSemiLookatSpriteWithUVs')
put('M15', 'fn_s32StringHexa2Int')
put('M16', 'MTH_M_xAbs', 'MAT_fn_bAreEquivalentWithEps', 'MAT_fn_bAreRotationEquivalent',
    'MEC_fn_vDynamicComputeAbsoluteMatrix', 'MEC_fn_vGroundGuess', 'MEC_fn_vClimbObstacleManagement', 'MEC_fn_vOrient',
    'MEC_fn_vAdjustScaleData', 'MEC_fn_vAddSpeed', 'MEC_fn_vAddTiltSpeed', 'MEC_fn_vDeleteClimbBackFace',
    'MEC_fn_vAdjustScaleVector', 'MEC_fn_hGetFatherActor', 'MEC_fn_vDeleteHangingObstacle',
    'COL_fn_vComputeBoundingBoxOfSphereAndBox', 'COL_xGetParallelBoxIndexOfElement',
    'COL_fn_bCollideStaticElementSpheresWithStaticBoundingVolumes', 'COL_vComputeObjectParallelBox',
    'COL_vCreateObjectListOfParallelBox', 'COL_fn_vUpdateMinMaxBoxWithPoint', 'INT_fn_bIntersectSegmentWithBox',
    'MAT_fn_vScale', 'MTH4D_fn_vCopyMatrix', 'AI_vProcessSetPersoWithPerso', 'AI_vProcessSetPersoAtModulePosition',
    'fn_vUnuseAllRulesFromSchedule', 'GAM_fn_ucGetFirstCallOfEvent', 'GAM_fn_ucGetTypeOfEvent',
    'PLA_fn_vUpdateTransparencyForModules', 'fn_lGetSubMapNumber', 'fnIncDeltaTime', 'fnRandomPad', 'fnInvertPad',
    'SAI_fn_bInsertPointerInTable', 'GEO_vAddObjectToArray')
put('M17', 'GLI_vDrawTransparentWorldSprites', 'GLI_fn_vSendTransparentSpriteElement', 'GLI_vDrawIndexedSprite',
    'MAT_fn_bHasScale', 'MAT_fn_xGetXScale', 'GLI_DX8_vApplyChangesToVerticesOfElementIndexedTrianglesOfObject',
    'GLI_DX8_fn_vApplyChangesToVerticesAndUvsOfElementIndexedTrianglesOfObject',
    'GLI_vDrawDynamicShadowElem_OnlyLonelyEdges_ForTransparentObject', 'fn_vComputeNewVerticesForNode',
    'GLI_fn_bAddModifierInList', 'GLI_vSetOutlineMode', 'GLI_vSinusEffectOnNormals',
    'GLI_vSinusEffetOn3DVertexDstSrcNormal', 'GLI_fn_SinusEffect_vSetFlag', 'GLI_hComputeBlendRLI',
    'GLI_lSendVisualSetToViewport2', 'GLI_lSendVisualSetToViewportBV2', 'ISI_fn_vFreeISI', 'ISI_hComputeBlendRLI',
    'fn_vAddSubdivisionToAll', 'GEO_xComputeNormalWeightedBySurf', 'fn_vComputeMovedPointsObjectNormals',
    'GEO_vCreateTMPGeometricObjectWithEdges', 'GLI_DRV_vSendBackgroundOpaqueSpriteWithUV', 'GLI_vDrawWorldPlanarSpriteNow',
    'GLI_v_CalculateVectorsFor3DSpriteGen', 'GLI_v_AddNodeInZList', 'shw_fn_vInternalDrawShadow',
    'VIG_fn_vCopyVignetteToBackBuffer', 'GLD_vCloseErr', 'IPO_fn_vInternalComputeRLI_Add',
    'IPO_fn_vInternalComputeRLI_Normal', 'FIL_vDivideBitmapSurfaceBy2', 'GLI_DRV_vDoCopyMul0', 'GLI_DRV_vDoCopyAdd0',
    'GLI_DRV_vDoCopyTrans0')
put('M18', 'AGO_vReDisplayAllParts', 'TXT_vAfficheSimple')
put('I-DEMO', 'TMR_fn_wWait', 'fn_vTimerWait', 'fn_vUpdateCharacterSkinList', 'ActivateCheapCharacter',
    'AddCheapCharacter', 'lCreateCheapCharacterList', 'fn_hGetVisualMaterialFromIndex',
    'Mmg_fn_p_vGiveTheBeginingAddress', 'MTH4D_fn_vCopy3DTo4DVector', 'CINE_fn_hGetCineAtIndex', 'SND_fn_vSetSwitchMaterial',
    'fn_vMSLightSetOnlyLocalLight', 'fn_vMSLightSetLocalLight')
put('I-DEBUG', 'GLI_DRV_bGetFrontBufferIn24BppFormat', 'GLD_vGetFrontBufferIn24BitsAA', 'GAM_fn_vReadStringInUbiIniFile',
    'fn_vFillLevelNameArrayWithBinarizedLevels', 'fn_vGetAndSaveSnapShotOfScreenAsBMP', 'fn_hGetDebugCamera',
    'CAM_fn_bCineInfoGetIsDebugCamera', 'INO_fn_vSetMonkeyValue', 'FIL_fn_vSaveGFInFile',
    'IPT_fn_bIsKeyWordValid_SequenceKeyEnd', 'IPT_fn_bIsKeyWordValid_SequenceKey', 'IPT_fn_bIsKeyWordValid_Sequence',
    'IPT_fn_bIsKeyWordValid_ActionInvalidated', 'IPT_fn_bIsKeyWordValid_ActionJustInvalidated',
    'IPT_fn_bIsKeyWordValid_ActionJustValidated', 'IPT_fn_bIsKeyWordValid_KeyReleased',
    'IPT_fn_bIsKeyWordValid_KeyJustReleased', 'IPT_fn_bIsKeyWordValid_KeyJustPressed', 'IPT_fn_bIsKeyWordValid_Not')
put('I-NONBIN', 'GMT_fn_vDestroyFor3DOS', 'GMT_fn_vCopyFor3DOS', 'GMT_fn_hCreateFor3DOS')
for n in ('IPT_fn_bIsKeyWordValid_SequenceKeyEnd', 'IPT_fn_bIsKeyWordValid_SequenceKey', 'IPT_fn_bIsKeyWordValid_Sequence',
          'IPT_fn_bIsKeyWordValid_ActionInvalidated', 'IPT_fn_bIsKeyWordValid_ActionJustInvalidated',
          'IPT_fn_bIsKeyWordValid_ActionJustValidated', 'IPT_fn_bIsKeyWordValid_KeyReleased',
          'IPT_fn_bIsKeyWordValid_KeyJustReleased', 'IPT_fn_bIsKeyWordValid_KeyJustPressed', 'IPT_fn_bIsKeyWordValid_Not'):
    N[n] = 'I-IPT'
put('I-NONBIN', 'fn_pstAllocMind', 'GEO_vSetVisualMaterialOfIndexedCone', 'GEO_vSetRadiusOfIndexedCone',
    'GEO_vSetPointsOfIndexedCone', 'GEO_vCreateElementCones', 'GEO_vSetVisualMaterialOfIndexedSphere',
    'GEO_vSetRadiusOfIndexedSphere', 'GEO_vSetCenterPointOfIndexedSphere', 'GEO_vCreateElementSpheres',
    'GEO_xGetParallelBoxIndexOfElement', 'GEO_hGetParallelBox', 'GEO_vCreateObjectListOfParallelBox',
    'GEO_vEndModifyObject', 'GEO_xComputeIndexUsedByElements', 'GEO_xComputeObjectNormals',
    'GEO_vComputeObjectParallelBox', 'GEO_fn_vUpdateMinMaxBoxWithPoint', 'GEO_fn_vAddObjectToSphere',
    'GEO_fn_vComputeBoundingSphereOfOneSphereAndOnePoint', 'GEO_fn_vComputeBoundingSphereOfTwoSpheres',
    'GLI_vRemoveLightForInit', 'GLI_vStoreLightForInit', 'GLI_vCopyLight', 'GLI_xCreateLight',
    'SAI_fn_bInsertMTHVectorInTable', 'SAI_fn_bInsertMTHRealInTable', 'GLI_xSetMaterialColor',
    'SECT_fn_hCreateElementLstDNMLights', 'fn_ul3dDataSizeOf', 'fn_h_3dDataRealAlloc', 'fn_v3dDataAlloc',
    'fn_vBrainAlloc', 'CAM_fn_vCineinfoCopyClone', 'CAM_fn_vCineinfoFree', 'CAM_fn_vCineinfoAlloc',
    'CAM_fn_ulCineinfoSizeOf', 'fn_ulCollSetSizeOf', 'fn_vMicroCopyClone', 'fn_vMicroDesinit', 'fn_vMicroAlloc',
    'fn_ulMicroSizeOf', 'fn_vLightCopyClone', 'fn_vLightDesinit', 'fn_vLightInit', 'fn_vLightFree', 'fn_vLightAlloc',
    'fn_ulLightSizeOf', 'fn_pCreateCone', 'fn_pCreateSphere', 'fn_vMSSoundDesinit', 'fn_ulMSSoundSizeOf',
    'fn_ulSectInfoSizeOf', 'fn_vStdGameAlloc', 'fn_ulStdGameSizeOf', 'PLD_szLanguageName', 'PLD_szKeyFramesName',
    'PLD_szLvlKeyFramesName', 'PLD_szFixKeyFramesName', 'PLD_szAnimationName', 'PLD_szVertexBufferName')
put('I-NEVERSET', 'fn_vReinitActors', 'HIE_fn_hGetSuperObjectFirstChild', 'fn_vReInitAllDynamicActors',
    'GAM_fn_hGetSubMapPosition')
put('I-FORMAT', 'FIL_fn_vLoadBMPFromFileWithoutInvertPicture', 'FIL_fn_vLoadBMPFromFileWithInvertPicture',
    'FIL_fn_vLoadPNGFromFileWithoutInvertPicture', 'FIL_fn_vPngReadFunction', 'FIL_fn_vSeekSet', 'FIL_fn_xReadFile',
    'FIL_fn_vCloseFile', 'FIL_fn_vOpenFile', 'FIL_fn_vLoadTGAFromFileWithoutInvertPicture',
    'FIL_fn_vLoadTGAFromFileWithInvertPicture', 'GLD_vBitmapConvert24bTo16bPixelFormat',
    'GLD_vBitmapConvert16bPixelFormat', 'GLD_vSetDefinedPixelFormat', 'GLI_fn_vGetSurfacePixelFormat',
    'FIL_fn_vSavePNGInFile', 'FIL_fn_vPngWriteFunction')
put('I-ERR', 'Erm_fn_v_PrintErrMsgWithPersonalMsg', 'Erm_fn_v_Printsz', 'Erm_fn_iMessageBox', 'TXT_vAfficheSimple2',
    'GLI_DRV_fn_vDX8Error', 'INO_fn_vUpdateLastError', 'fn_uiReturnBppFromD3DFORMAT')
put('I-SND3D', 'fn_rGetMicroTangentZ', 'fn_rGetMicroTangentY', 'fn_rGetMicroTangentX', 'fn_rGetMicroNormalZ',
    'fn_rGetMicroNormalY', 'fn_rGetMicroNormalX', 'fn_rGetMicroVelocityZ', 'fn_rGetMicroVelocityY',
    'fn_rGetMicroVelocityX', 'fn_rGetMicroCoordinateZ', 'fn_rGetMicroCoordinateY', 'fn_rGetMicroCoordinateX',
    'fn_bObjectTypeAmbianceInfo', 'fn_bObjectTypeMusicInfo', 'fn_bObjectTypeVoiceInfo', 'fn_bObjectTypeAnimationInfo',
    'fn_s32ObjectTypeAnimationExtraCoef', 'fn_s32ObjectTypeAnimationVZ', 'fn_s32ObjectTypeAnimationVY',
    'fn_s32ObjectTypeAnimationVX', 'fn_s32ObjectTypeAnimationZ', 'fn_s32ObjectTypeAnimationY',
    'fn_s32ObjectTypeAnimationX', 'fn_bObjectTypeAnimationVelocity', 'fn_bRetObjectRollOffNull', 'fn_bObjectPositionNull',
    'fn_bGhostObjectInfo', 'fn_bGhostObjectRollOff', 'fn_bObjectPosition', 'fn_vMSSoundSetSaturationDistance',
    'fn_vDynamSetUsedMechanics')
put('M15', 'HMU_fn_p_vSndRealloc', 'HMU_fn_p_vRealloc', 'fn_p_vGenRealloc', 'fn_p_vStaRealloc', 'fn_p_vDynRealloc')
# règles par décalage (doublons de nom ; copies d'accesseurs)
# EN: rules by offset (duplicate names; copies of accessors)
O = {}
for o in ('0x3a310', '0x3a350', '0x3a3b0'):
    O[o] = 'I-NEVERSET'
for o in ('0x1d5ff0', '0x1d75e0', '0x1dbf10', '0x1dbfe0', '0x1dcd90', '0x1e9830', '0x1ec740', '0x1f2f80'):
    O[o] = 'M15'
O['0xe9f40'] = 'M16'        # HIE_fn_ulGetSuperObjectType <- GEO_vGetGeometricObjectsFromSector
O['0x167080'] = 'M12'       # <- SCT_fn_vDoPreClippingForPortal
O['0x1ce8a0'] = 'M12'       # <- HIE_fn_bFindMirrorInHierarchy
O['0x1d0930'] = 'M17'       # <- fn_vAddSubdivisionToAll
O['0xffd80'] = 'M18'        # GLI_vRemoveLights <- GAM_MultiVP_fn_bWriteFrameToViewPort
O['0x100110'] = 'M12'       # GLI_vRemoveLights <- SCT_fn_vSendSectorWhereIAmToViewportWithMirror

# particules : type -> niveaux où l'IA crée ce type en constante (ago_types.json)
# EN: particles: type -> levels where the AI creates this type as a constant (ago_types.json)
AGO = json.load(open(HERE + '/ago_types.json'))
def ago_levels(t):
    return sorted(AGO.get(f'653:{t}', {}))

# ---------------------------------------------------------------- affectation
# EN: ---------------------------------------------------------------- assignment
plan = []
for x in A:
    name, off = x['name'], hex(int(x['off'], 16))
    rec = dict(off=off, name=name, file=x['file'], reach=x['reach'])
    used = {k: v for k, v in x['ai_ids'].items() if v['levels'] and v['levels'] != ['?']}
    q = {k: v for k, v in x['ai_ids'].items() if v['levels'] == ['?']}
    code = O.get(off) or N.get(name)
    if x['reach'] == 'ia-morte':
        code = 'I-IA'
    elif name.startswith('CreateType') and name.endswith('AGO'):
        t = int(name[10:-3])
        lv = ago_levels(t)
        code = 'M14'
        rec['ago_type'] = t
        rec['levels'] = lv
        if not lv:
            rec['note'] = 'type absent des constantes de l\'IA : créé par le moteur ou par une variable (supposé)'
    elif name.startswith('AGO2_') and code is None:
        code = 'M14'
    if code is None and x['reach'] == 'ia':
        code = 'IA' if used else ('IA?' if q else 'I-IA')
    if code is None and x['reach'] == 'moteur':
        code = 'IA' if used else 'MXX'
    rec['step'] = code
    if code in ('IA', 'IA?') or used:
        rec['ai'] = {k: dict(levels=v['levels'], seen=v['seen'], via=v['fn']) for k, v in used.items()}
    if q:
        rec['ai_unmeasured'] = sorted(q)
    rec['frontier'] = [f['f'] for f in x['frontier'][:3]]
    rec['callers'] = list(x['callers'])[:4]
    plan.append(rec)

# ---------------------------------------------------------------- IA : couverture gloutonne par niveau
# EN: ---------------------------------------------------------------- AI: greedy coverage per level
ia = [r for r in plan if r['step'] == 'IA']
def cand(r):
    """identifiants candidats : ceux jamais vus exécutés s'il y en a, sinon tous
    EN: candidate identifiers: those never seen executed if any, otherwise all"""
    ids = r['ai']
    un = {k: v for k, v in ids.items() if not v['seen']}
    return un or ids
lvl_of = defaultdict(set)    # niveau -> fonctions couvertes | EN: level -> covered functions
for r in ia:
    for k, v in cand(r).items():
        for l in v['levels']:
            lvl_of[l].add(r['off'])
remaining = {r['off'] for r in ia}
greedy = []
while remaining:
    best = max(lvl_of, key=lambda l: (len(lvl_of[l] & remaining), l != 'fix', -ORDER.index(l) if l in ORDER else -99))
    got = lvl_of[best] & remaining
    if not got:
        break
    greedy.append((best, sorted(got)))
    remaining -= got
by_off = {r['off']: r for r in plan}
for lv, offs in greedy:
    for o in offs:
        r = by_off[o]
        r['ia_level'] = lv
        r['ia_ids_here'] = sorted(k for k, v in cand(r).items() if lv in v['levels'])
VIA_STEP = {'fn_p_stTakePictureProcedure': 'M05', 'fn_p_st2DMenuProcedure': 'M05', 'fn_p_stFFBProcedures': 'M09',
            'fn_p_stFFBFunctions': 'M09', 'fn_p_stActiveJoystickAnal': 'M09', 'fn_p_stButtonCondition': 'M09',
            'fn_p_stSetAnalogJoystickAxes': 'M09', 'fn_p_stInputFunction': 'M09', 'fn_p_stSAV2SaveProcedure': 'M19',
            'fn_p_stR3SetValue': 'M07', 'fn_p_stFunctPS2': 'M07', 'fn_p_stMiscNoProcedure': 'M03',
            'fn_p_stMiscMoreProcedure': 'M03'}
ALWAYS = {'fn_p_stFFBProcedures', 'fn_p_stFFBFunctions', 'fn_p_stActiveJoystickAnal', 'fn_p_stInputFunction',
          'fn_p_stSetAnalogJoystickAxes'}
for r in plan:
    if r['name'] == 'fn_vOnAIErm_M_UpdateLastError':
        r['step'] = 'I-ERR'
        continue
    if r['step'] == 'IA':
        vias = {r['ai'][k]['via'] for k in r['ia_ids_here']}
        if vias and vias <= ALWAYS:
            r['step'] = 'M09'
            continue
    if r['step'] == 'IA' and r.get('ia_level') == 'fix':
        vias = {r['ai'][k]['via'] for k in r['ia_ids_here']}
        if vias and all(v in VIA_STEP for v in vias):
            r['step'] = VIA_STEP[sorted(vias)[0]]
    if r['step'] == 'MXX' and r.get('ai') is not None and not r['ai']:
        r['step'] = 'I-IA'
    if r['step'] == 'MXX' and r['name'] == 'GLI_vRemoveLights':
        r['step'] = 'M14'
    if r['step'] == 'MXX' and r['name'] in ('GLI_xSetLightColor', 'GLI_xSetLightState', 'fn_vMSLightSetColorRGBA',
                                             'fn_vMSLightSetOnOff'):
        r['step'] = 'I-IA'
        r['note'] = 'appelée seulement par la démo du moteur et par des procédures de l\'IA absentes des données'
STEPS['M19'] = ('Sauvegardes : effacer et écraser',
                'Menu de chargement : effacer une sauvegarde, écraser une sauvegarde existante, nouvelle partie sur '
                'un emplacement occupé (procédures 718, 719, 727 de fix.lvl).', 'S')
json.dump(dict(plan=plan, greedy=greedy, steps=STEPS, inat=INAT, inat_st=INAT_ST), open(HERE + '/plan.json', 'w'),
          indent=1, ensure_ascii=False)
c = Counter(r['step'] for r in plan)
for k, v in sorted(c.items()):
    print(k, v)
print('glouton IA :', [(l, len(o)) for l, o in greedy])
