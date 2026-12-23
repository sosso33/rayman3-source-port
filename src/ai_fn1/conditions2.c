/*
 * conditions2.c — conditions de l'IA (suite) : collisions et comptes rendus de la mécanique, cinématiques,
 * listes, temps, zones de détection, secteurs.
 * EN: conditions2.c — AI conditions (continued): collisions and reports of the mechanics, cinematics,
 * lists, time, detection zones, sectors.
 */
#include "ai_fn1.h"

#define M_CondId(p_stNode) ((p_stNode)[-1].lParam)
#define M_GetConditionPerso(eCondId, hSO, hPerso) \
    fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId), (hSO), &(hPerso))
#define M_SuperObjectOfPerso(lValue) \
    fn_h_StandardGameGetSuperObject(((tdstEngineObject *)(lValue))->h_StandardGame)

/* Le matériau de collision du matériau de jeu porte-t-il tous les bits de uwMask (faux si le matériau n'est pas
 * valide ou n'a pas de matériau de collision)
 * EN: Does the collision material of the game material have all the bits of uwMask (false if the material is not
 * valid or has no collision material) */
static ubiU8 fn_ucGameMaterialHasMask(GMT_tdstGameMaterial *hGameMaterial, GMT_tdxMask uwMask)
{
    GMT_tdstCollideMaterial *hCollideMaterial;

    if (!GMT_fn_b_ulIsValid(hGameMaterial))
        return 0;
    hCollideMaterial = GMT_fn_hGetCollideMaterial(hGameMaterial);
    if (hCollideMaterial == GMT_C_InvalidCollideMaterial)
        return 0;
    return (uwMask & GMT_fn_hGetCollideMaterialIdentifier(hCollideMaterial)) == uwMask;
}

/* 0x350b0 — le matériau heurté (obstacle 73, mur 74, sol 75, plafond 76) porte-t-il le masque donné
 * EN: does the material hit (obstacle 73, wall 74, ground 75, ceiling 76) have the given mask */
tdstNodeInterpret *fn_p_stZDMCollideWithObstacle(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    DNM_tdstReport *p_stReport;
    tdstGetSetParam stParam;
    GMT_tdxMask uwMask;
    ubiU32 ulState;

    M_GetConditionPerso(eCondId, hSO, hPerso);
    p_stReport = fn_pstGetDNMReport(hPerso);
    if (p_stReport == NULL) {
        *p_lResult = 0;
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    uwMask = (GMT_tdxMask)stParam.uParam.lValue;
    ulState = p_stReport->m_ulCurrSurfaceState;
    *p_lResult = 0;
    switch (eCondId) {
    case 73:
        if (ulState != 0)
            *p_lResult = fn_ucGameMaterialHasMask(p_stReport->m_stObstacle.hCollidedMaterial, uwMask);
        break;
    case 74:
        if (ulState & AI_C_ulSurfaceWall)
            *p_lResult = fn_ucGameMaterialHasMask(p_stReport->m_stWall.hCollidedMaterial, uwMask);
        break;
    case 75:
        if (ulState & AI_C_ulSurfaceGround)
            *p_lResult = fn_ucGameMaterialHasMask(p_stReport->m_stGround.hCollidedMaterial, uwMask);
        break;
    case 76:
        if (ulState & AI_C_ulSurfaceCeiling)
            *p_lResult = fn_ucGameMaterialHasMask(p_stReport->m_stCeil.hCollidedMaterial, uwMask);
        break;
    }
    return p_stNode;
}

/* 0x35360 — la cinématique nommée est-elle en cours (149) | EN: is the named cinematic playing (149) */
tdstNodeInterpret *fn_p_stCineIsPlaying(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    tdstGetSetParam stParam;
    void *p_stCine;

    if (M_CondId(p_stNode) != 149) {
        *p_lResult = 0;
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stCine = CINE_fn_pFindCine(fn_szGetStringFromTextOrStringParam(&stParam));
    if (p_stCine != NULL)
        *p_lResult = CINE_fn_bIsCinePlaying(p_stCine);
    else
        *p_lResult = 0;
    return p_stNode;
}

/* 0x35450 — les deux valeurs sont-elles égales | EN: are the two values equal */
tdstNodeInterpret *fn_p_stComparisonOfObjectsCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                       ubiS32 *p_lResult)
{
    tdstGetSetParam a2_stParam[2] = {{{0}, 0}, {{0}, 0}};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &a2_stParam[0]);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &a2_stParam[1]);
    *p_lResult = a2_stParam[1].uParam.lValue == a2_stParam[0].uParam.lValue;
    return p_stNode;
}

/* 0x35550 — la sauvegarde nommée existe-t-elle (70) | EN: does the named save exist (70) */
tdstNodeInterpret *fn_p_stSAV2Condition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    tdstGetSetParam stParam;
    ubiU8 bResult = 0;
    char *szName;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    szName = fn_szGetStringFromTextOrStringParam(&stParam);
    if (eCondId == 70)
        bResult = SAV2_fn_bIsExist(szName);
    *p_lResult = bResult;
    return p_stNode;
}

/* 0x356d0 — manette valide (68) ; 69 : toujours faux | EN: valid gamepad (68); 69: always false */
tdstNodeInterpret *fn_p_stInputCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    tdstGetSetParam stParam;
    ubiU8 bResult = 0;

    switch (M_CondId(p_stNode)) {
    case 68:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        bResult = IPT_fn_bIsValidJoystick((ubiU8)stParam.uParam.lValue);
        break;
    case 69:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        bResult = 0;
        break;
    }
    *p_lResult = bResult;
    return p_stNode;
}

/* 0x357c0 — le perso est-il dans la liste des persos toujours actifs (66), et activé dynamiquement (67)
 * EN: is the character in the list of always-active characters (66), and dynamically activated (67) */
tdstNodeInterpret *fn_p_stAlwaysActiveCond(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    ubiU8 bResult = 0;

    M_GetConditionPerso(eCondId, hSO, hPerso);
    switch (eCondId) {
    case 66:
        bResult = fn_bGetIfCharacterIsInAlwaysActiveCharacterList(hPerso);
        break;
    case 67:
        bResult = fn_bGetIfCharacterIsInAlwaysActiveCharacterListAndDynamicallyActived(hPerso);
        break;
    }
    *p_lResult = bResult;
    return p_stNode;
}

/* 0x358b0 — transition d'éclairage (RLI) en cours (65) | EN: lighting (RLI) transition in progress (65) */
tdstNodeInterpret *fn_p_stRLITransitionCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 ubiS32 *p_lResult)
{
    ubiS32 lResult = 0;

    (void)hSO;
    if (M_CondId(p_stNode) == 65)
        lResult = IPO_fn_bRLITransitionInProgress();
    *p_lResult = lResult;
    return p_stNode;
}

/* 0x35970 — le perso « toujours » donné a-t-il été généré par le perso visé (ultra-opérateur de la
 * condition 61)
 * EN: was the given "always" character generated by the targeted character (ultra-operator of
 * condition 61) */
tdstNodeInterpret *fn_p_stAlw_IsMine(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    HIE_tdstSuperObject *hPerso;
    tdstGetSetParam stParam;
    tdstEngineObject *p_stAlways;

    M_GetConditionPerso(61, hSO, hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stAlways = (tdstEngineObject *)stParam.uParam.pValue;
    if (p_stAlways != NULL && p_stAlways->h_StandardGame != NULL)
        *p_lResult = fn_ucIsAlwaysGeneratedByMe(fn_h_StandardGameGetSuperObject(p_stAlways->h_StandardGame), hPerso);
    else
        *p_lResult = 0;
    return p_stNode;
}

/* 0x35a80 — événement utilisateur de l'animation (42 à 44 ; numéro 0 à 7) ; 43 et 44 rangent la position de
 * l'événement dans une variable de conception, 44 aussi son axe -Y transformé. Un rangement refusé rend faux
 * (original 0x35b84 et 0x35c08 : clrlwi. r0,r3,24 ; bf eq : résultat mis à 0 quand fn_ucSetDsgVar rend 0 ; le C
 * avait le test inversé, d'où un événement jamais vu quand le rangement réussit : tirs des cagoulards…).
 * EN: user event of the animation (42 to 44; number 0 to 7); 43 and 44 store the position of
 * the event into a design variable, 44 also its transformed -Y axis. A refused store returns false
 * (original 0x35b84 and 0x35c08: clrlwi. r0,r3,24; bf eq: result set to 0 when fn_ucSetDsgVar returns 0; the C
 * had the test inverted, hence an event never seen when the store succeeds: shots of the Hoodlums…). */
tdstNodeInterpret *fn_p_st_UserEvent_IsSet(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    tdstGetSetParam stParam;
    MTH3D_tdstVector stPosition;
    MTH3D_tdstVector stAxis;
    MAT_tdstTransformation stMatrix;
    ubiU8 ucPositionVar = 0;
    ubiU8 ucAxisVar = 0;
    ubiU8 ucEvent;
    ubiU32 ulResult;

    if (eCondId >= 45 || eCondId < 42)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucEvent = (ubiU8)stParam.uParam.lValue;
    if (eCondId == 43 || eCondId == 44) {
        ucPositionVar = (ubiU8)p_stNode->lParam;
        p_stNode++;
    }
    if (eCondId == 44) {
        ucAxisVar = (ubiU8)p_stNode->lParam;
        p_stNode++;
    }
    if (ucEvent > 7) {
        *p_lResult = 0;
        return p_stNode;
    }
    ulResult = fn_b3dDataGetUserEventFlag(M_hEngineObject(hSO)->h_3dData, ucEvent, &stMatrix);
    *p_lResult = (ubiS32)ulResult;
    if (ulResult != 0 && (eCondId == 43 || eCondId == 44)) {
        R3_CopyWord(&stPosition.xX, &stMatrix.stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&stPosition.xY, &stMatrix.stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&stPosition.xZ, &stMatrix.stTransformMatrix.stCol_3.xZ);
        R3_CopyWord(&stParam.uParam.stVector.xX, &stPosition.xX);
        R3_CopyWord(&stParam.uParam.stVector.xY, &stPosition.xY);
        R3_CopyWord(&stParam.uParam.stVector.xZ, &stPosition.xZ);
        stParam.eType = AI_C_eGetSetTypeVector;
        if (!fn_ucSetDsgVar(ucPositionVar, 0, M_hEngineObject(hSO)->h_Brain->p_stMind, &stParam))
            *p_lResult = 0;
    }
    if (*p_lResult != 0 && eCondId == 44) {
        stAxis.xX = 0.0f;
        stAxis.xY = -1.0f;
        stAxis.xZ = 0.0f;
        MAT_fn_vApplyOnVector(&stAxis, &stMatrix, &stAxis);
        R3_CopyWord(&stParam.uParam.stVector.xX, &stAxis.xX);
        R3_CopyWord(&stParam.uParam.stVector.xY, &stAxis.xY);
        R3_CopyWord(&stParam.uParam.stVector.xZ, &stAxis.xZ);
        stParam.eType = AI_C_eGetSetTypeVector;
        if (!fn_ucSetDsgVar(ucAxisVar, 0, M_hEngineObject(hSO)->h_Brain->p_stMind, &stParam))
            *p_lResult = 0;
    }
    return p_stNode;
}

/* 0x35ca0 — le perso donné est-il celui que le moteur désigne (champ +0x14 de ses données standard ; supposé)
 * EN: is the given character the one the engine designates (field +0x14 of its standard data; assumed) */
tdstNodeInterpret *fn_p_st_HandledCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            ubiS32 *p_lResult)
{
    tdstGetSetParam stParam;
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);

    *p_lResult = ((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame->ulLastTrame
                 == GAM_g_stEngineStructure.ulTrameNumber;
    return p_stNext;
}

/* 0x35d50 — le perso est-il activé (bit 1 de l'octet +0x29 de ses données standard)
 * EN: is the character activated (bit 1 of byte +0x29 of its standard data) */
tdstNodeInterpret *fn_p_st_ActivationCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               ubiS32 *p_lResult)
{
    HIE_tdstSuperObject *hPerso;
    tdstEngineObject *p_stPerso;

    M_GetConditionPerso(M_CondId(p_stNode), hSO, hPerso);
    p_stPerso = hPerso->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hPerso) : NULL;
    *p_lResult = ((p_stPerso->h_StandardGame->ucMiscFlags >> 1) & 1) == 1;
    return p_stNode;
}

/* 0x35e40 — lumière du perso : allumée (62), pulsée (63), gyrophare (64)
 * EN: light of the character: on (62), pulsed (63), rotating beacon (64) */
tdstNodeInterpret *fn_p_stLightCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    tdstEngineObject *p_stPerso;
    void *p_stMSLight;
    ubiU8 bResult = 0;

    M_GetConditionPerso(eCondId, hSO, hPerso);
    p_stPerso = hPerso->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hPerso) : NULL;
    p_stMSLight = p_stPerso->h_MSLight;
    if (p_stMSLight != NULL) {
        switch (eCondId) {
        case 62:
            bResult = fn_ucMSLightGetOnOff(p_stMSLight);
            break;
        case 63:
            bResult = fn_bMSLightGetPulse(p_stMSLight);
            break;
        case 64:
            bResult = fn_bMSLightGetGiroPhare(p_stMSLight);
            break;
        }
    }
    *p_lResult = bResult;
    return p_stNode;
}

/* 0x360b0 — le segment [point 1, point 2] coupe-t-il le décor : secteur du perso 1, secteur du perso 2, puis
 * secteurs en interaction graphique avec le premier. Un perso sans secteur : faux.
 * EN: does segment [point 1, point 2] cross the scenery: sector of character 1, sector of character 2, then
 * sectors in graphic interaction with the first. A character without a sector: false. */
ACP_tdxBool fn_bPerso1Point1IntersectPerso2Point2(HIE_tdstSuperObject *hSO1, MTH3D_tdstVector *p_stPoint1,
                                                  HIE_tdstSuperObject *hSO2, MTH3D_tdstVector *p_stPoint2)
{
    HIE_tdstSuperObject *hSector1 = GAM_fn_hGetCurrentSector(hSO1);
    HIE_tdstSuperObject *hSector2;
    AI_tdstSectorListNode *p_stNeighbour;
    MTH3D_tdstVector stSegment;
    ubiS32 lCount;

    if (hSector1 == NULL)
        return 0;
    hSector2 = GAM_fn_hGetCurrentSector(hSO2);
    if (hSector2 == NULL)
        return 0;
    stSegment.xX = p_stPoint2->xX - p_stPoint1->xX;
    stSegment.xY = p_stPoint2->xY - p_stPoint1->xY;
    stSegment.xZ = p_stPoint2->xZ - p_stPoint1->xZ;
    if (HIE_bDetectIntersectSegmentWithSuperObject(p_stPoint1, &stSegment, hSector1))
        return 1;
    if (hSector1 != hSector2 && HIE_bDetectIntersectSegmentWithSuperObject(p_stPoint1, &stSegment, hSector2))
        return 1;
    lCount = ((AI_tdstSector *)hSector1->hLinkedObject)->lNbGraphicNeighbours;
    p_stNeighbour = ((AI_tdstSector *)hSector1->hLinkedObject)->p_stFirstGraphicNeighbour;
    for (; lCount > 0; lCount--, p_stNeighbour = p_stNeighbour->p_stNext) {
        if (p_stNeighbour->hSector != hSector2
            && HIE_bDetectIntersectSegmentWithSuperObject(p_stPoint1, &stSegment, p_stNeighbour->hSector))
            return 1;
    }
    return 0;
}

/* 0x35f60 — le perso visé voit-il le perso donné (58) : pas de décor entre les centres de leurs volumes
 * EN: does the targeted character see the given character (58): no scenery between the centers of their volumes */
tdstNodeInterpret *fn_p_stSectorCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    HIE_tdstSuperObject *hViewer;
    HIE_tdstSuperObject *hOther;
    tdstGetSetParam stParam;
    MTH3D_tdstVector stCenter1;
    MTH3D_tdstVector stCenter2;

    M_GetConditionPerso(eCondId, hSO, hPerso);
    if (eCondId != 58) {
        *p_lResult = 0;
        return p_stNode;
    }
    hViewer = hPerso;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hOther = M_SuperObjectOfPerso(stParam.uParam.pValue);
    fn_vGetCenterOfBoundingVolume(hViewer, &stCenter1);
    fn_vGetCenterOfBoundingVolume(hOther, &stCenter2);
    *p_lResult = fn_bPerso1Point1IntersectPerso2Point2(hViewer, &stCenter1, hOther, &stCenter2) == 0;
    return p_stNode;
}

/* 0x36290 — conditions diverses (77 à 85) | EN: miscellaneous conditions (77 to 85) */
tdstNodeInterpret *fn_p_stMiscCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    tdstGetSetParam stParam;
    DNM_tdstReport *p_stReport;
    tdstIntelligence *p_stIntelligence;
    HIE_tdstSuperObject *hOther;
    void *p_stCollSet;
    ubiU16 uwMask;
    ubiU16 uwNbFrames;
    ubiU8 ucVar;
    ubiU8 bResult;

    switch (eCondId) {
    case 77: /* les deux masques ont-ils un bit commun | EN: do the two masks have a common bit */
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        uwMask = (ubiU16)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        *p_lResult = (uwMask & (ubiU16)stParam.uParam.lValue) != 0;
        return p_stNode;
    case 78: /* priorité de collision posée : lue puis effacée | EN: collision priority set: read then cleared */
        bResult = 0;
        p_stCollSet = M_hEngineObject(hSO)->h_CollSet;
        if (p_stCollSet != NULL && fn_ucCollSetGetColliderPriority(p_stCollSet))
            bResult = 1;
        *p_lResult = bResult;
        if (bResult)
            fn_vCollSetSetColliderPriority(p_stCollSet, 0);
        return p_stNode;
    case 79: /* le sol heurté porte-t-il le masque donné | EN: does the ground hit have the given mask */
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stReport = fn_pstGetDNMReport(hSO);
        if (p_stReport == NULL) {
            *p_lResult = 0;
            return p_stNode;
        }
        if (p_stReport->m_ulCurrSurfaceState != 0) {
            uwMask = (ubiU16)stParam.uParam.lValue;
            p_stReport = fn_pstGetDNMReport(hSO);
            if (p_stReport == NULL)
                *p_lResult = 0;
            else
                *p_lResult = fn_ucGameMaterialHasMask(p_stReport->m_stGround.hCollidedMaterial, uwMask);
        } else {
            *p_lResult = 0;
        }
        return p_stNode;
    case 80: /* le perso donné est-il dans le comportement donné (intelligence : 80, réflexe : 81)
              * EN: is the given character in the given behavior (intelligence: 80, reflex: 81) */
    case 81:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        hOther = M_SuperObjectOfPerso(stParam.uParam.pValue);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (eCondId == 80)
            p_stIntelligence = M_hEngineObject(hOther)->h_Brain->p_stMind->p_stIntelligence;
        else
            p_stIntelligence = M_hEngineObject(hOther)->h_Brain->p_stMind->p_stReflex;
        if (p_stIntelligence != NULL)
            *p_lResult = (void *)stParam.uParam.lAddress == p_stIntelligence->p_stCurrentComport;
        else
            *p_lResult = 0;
        return p_stNode;
    case 83: /* nouvel état | EN: new state */
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        *p_lResult = (ubiS32)PLA_fn_bTestNewState(hSO, (void *)stParam.uParam.pValue);
        return p_stNode;
    case 84: /* le moteur n'est pas dans le mode 9 | EN: the engine is not in mode 9 */
        *p_lResult = GAM_g_stEngineStructure.eEngineMode != 9;
        return p_stNode;
    case 85: /* trames depuis le dernier événement de la mécanique, rangées dans la variable donnée
              * EN: frames since the last event of the mechanics, stored into the given variable */
        ucVar = (ubiU8)p_stNode->lParam;
        uwNbFrames = fn_uwGetNbEngineFrameSinceLastMechEvent(hSO);
        if (uwNbFrames == 0xFFFF) {
            *p_lResult = 0;
        } else {
            stParam.uParam.lValue = uwNbFrames;
            stParam.eType = AI_C_eGetSetTypeBoolean;
            /* original (0x36530 : clrlwi. r0,r3,24 ; bf eq) : vrai quand le rangement réussit (le C avait le test
             * inversé)
             * EN: original (0x36530: clrlwi. r0,r3,24; bf eq): true when the store succeeds (the C had the test
             * inverted) */
            if (fn_ucSetDsgVar(ucVar, 0, M_hEngineObject(hSO)->h_Brain->p_stMind, &stParam))
                *p_lResult = 1;
            else
                *p_lResult = 0;
        }
        return p_stNode + 1;
    }
    *p_lResult = 0;
    return p_stNode;
}

/* 0x365e0 — validité de la valeur : 50 perso valide (données standard présentes, bit 0 de l'octet +0x29 nul,
 * premier mot différent de -1), 55 différente de -1, 51 à 54, 56, 57 non nulle
 * EN: validity of the value: 50 valid character (standard data present, bit 0 of byte +0x29 zero,
 * first word different from -1), 55 different from -1, 51 to 54, 56, 57 nonzero */
tdstNodeInterpret *fn_p_stValidityCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    tdstGetSetParam stParam;
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    tdstEngineObject *p_stPerso;
    tdstStandardGame *p_stStdGame;
    ubiU8 bHasStdGame = 0, bActive = 0, bValid = 0;

    switch (eCondId) {
    case 50:
        p_stPerso = (tdstEngineObject *)stParam.uParam.pValue;
        if (p_stPerso != NULL && (p_stStdGame = p_stPerso->h_StandardGame) != NULL)
            bHasStdGame = 1;
        if (bHasStdGame && (p_stStdGame->ucMiscFlags & 1) == 0)
            bActive = 1;
        if (bActive && p_stPerso->h_StandardGame->otObjectFamilyType != -1)
            bValid = 1;
        *p_lResult = bValid;
        return p_stNext;
    case 55:
        *p_lResult = stParam.uParam.lValue != -1;
        return p_stNext;
    case 51: case 52: case 53: case 54: case 56: case 57:
        *p_lResult = stParam.uParam.lValue != 0;
        return p_stNext;
    }
    *p_lResult = 0;
    return p_stNext;
}

/* 0x367d0 — le temps écoulé depuis l'instant donné (écart absolu, non signé) atteint-il la durée donnée
 * EN: has the time elapsed since the given instant (absolute difference, unsigned) reached the given duration */
tdstNodeInterpret *fn_p_stTimeCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiU32 ulNow = GAM_g_stEngineStructure.ulCurrentTimerCount;
    tdstGetSetParam stParam;
    ubiU32 ulStart;
    ubiU32 ulElapsed;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulStart = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulElapsed = ulNow < ulStart ? ulStart - ulNow : ulNow - ulStart;
    *p_lResult = ulElapsed >= (ubiU32)stParam.uParam.lValue;
    return p_stNode;
}

/* 0x368d0 — listes : le perso (38), le modèle (39), la famille (40) est-il dans la liste ; liste vide (41)
 * EN: lists: is the character (38), the model (39), the family (40) in the list; empty list (41) */
tdstNodeInterpret *fn_p_stListCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    tdstGetSetParam stList;
    tdstGetSetParam stItem;

    switch (M_CondId(p_stNode)) {
    case 38:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stList);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stItem);
        *p_lResult = fn_bFindPersoInList((void *)stList.uParam.pValue, M_SuperObjectOfPerso(stItem.uParam.pValue));
        return p_stNode;
    case 39:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stList);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stItem);
        *p_lResult = fn_bFindModelInList((void *)stList.uParam.pValue, (void *)stItem.uParam.pValue);
        return p_stNode;
    case 40:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stList);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stItem);
        *p_lResult = fn_bFindFamilyInList((void *)stList.uParam.pValue, (void *)stItem.uParam.pValue);
        return p_stNode;
    case 41:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stList);
        *p_lResult = *(ubiU8 *)stList.uParam.pValue == 0;
        return p_stNode;
    }
    *p_lResult = 0;
    return p_stNode;
}

/* 0x36a70 — matériau propre de la surface touchée : sol (34), mur (35), plafond (37) porte-t-il le masque ;
 * 36 : aucune surface touchée ne le porte (la première touchée, dans l'ordre sol, mur, plafond)
 * EN: own material of the touched surface: does the ground (34), wall (35), ceiling (37) have the mask;
 * 36: no touched surface has it (the first touched, in the order ground, wall, ceiling) */
tdstNodeInterpret *fn_p_stReportOnZDMSurfaceCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                      ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    DNM_tdstReport *p_stReport;
    tdstGetSetParam stParam;
    GMT_tdxMask uwMask;
    ubiU32 ulState;

    M_GetConditionPerso(eCondId, hSO, hPerso);
    p_stReport = fn_pstGetDNMReport(hPerso);
    if (p_stReport == NULL) {
        *p_lResult = 0;
        return p_stNode;
    }
    ulState = p_stReport->m_ulCurrSurfaceState;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    uwMask = (GMT_tdxMask)stParam.uParam.lValue;
    switch (eCondId) {
    case 34:
        if ((ulState & AI_C_ulSurfaceGround) == AI_C_ulSurfaceGround)
            *p_lResult = fn_ucGameMaterialHasMask(p_stReport->m_stGround.hMyMaterial, uwMask);
        else
            *p_lResult = 0;
        return p_stNode;
    case 35:
        if ((ulState & AI_C_ulSurfaceWall) == AI_C_ulSurfaceWall)
            *p_lResult = fn_ucGameMaterialHasMask(p_stReport->m_stWall.hMyMaterial, uwMask);
        else
            *p_lResult = 0;
        return p_stNode;
    case 36:
        if (ulState == 0)
            *p_lResult = 1;
        else if ((ulState & AI_C_ulSurfaceGround) == AI_C_ulSurfaceGround)
            *p_lResult = fn_ucGameMaterialHasMask(p_stReport->m_stGround.hMyMaterial, uwMask) == 0;
        else if ((ulState & AI_C_ulSurfaceWall) == AI_C_ulSurfaceWall)
            *p_lResult = fn_ucGameMaterialHasMask(p_stReport->m_stWall.hMyMaterial, uwMask) == 0;
        else if ((ulState & AI_C_ulSurfaceCeiling) == AI_C_ulSurfaceCeiling)
            *p_lResult = fn_ucGameMaterialHasMask(p_stReport->m_stCeil.hMyMaterial, uwMask) == 0;
        else
            *p_lResult = 1;
        return p_stNode;
    case 37:
        if ((ulState & AI_C_ulSurfaceCeiling) == AI_C_ulSurfaceCeiling)
            *p_lResult = fn_ucGameMaterialHasMask(p_stReport->m_stCeil.hMyMaterial, uwMask);
        else
            *p_lResult = 0;
        return p_stNode;
    }
    *p_lResult = 0;
    return p_stNode;
}

/* 0x36e70 — le perso visé a-t-il heurté le perso donné (acteur père du super-objet heurté)
 * EN: did the targeted character hit the given character (parent actor of the superobject hit) */
tdstNodeInterpret *fn_p_stReportThisPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    HIE_tdstSuperObject *hPerso;
    HIE_tdstSuperObject *hOther;
    DNM_tdstReport *p_stReport;
    tdstGetSetParam stParam;

    M_GetConditionPerso(M_CondId(p_stNode), hSO, hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hOther = M_SuperObjectOfPerso(stParam.uParam.pValue);
    p_stReport = fn_pstGetDNMReport(hPerso);
    if (p_stReport == NULL) {
        *p_lResult = 0;
        return p_stNode;
    }
    if ((p_stReport->m_ulCurrSurfaceState & AI_C_ulSurfaceCharacter) == AI_C_ulSurfaceCharacter
        && p_stReport->m_stCharacter.mp_stSupObj != NULL)
        *p_lResult = hOther == MEC_fn_hGetFatherActor(p_stReport->m_stCharacter.mp_stSupObj);
    else
        *p_lResult = 0;
    return p_stNode;
}

/* 0x36fb0 — surface touchée : sol (27), mur (28), aucune (29), plafond (30), perso (31), eau (32)
 * EN: surface touched: ground (27), wall (28), none (29), ceiling (30), character (31), water (32) */
tdstNodeInterpret *fn_p_stReportOnSurfaceCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                   ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    DNM_tdstReport *p_stReport;
    ubiU32 ulState;

    M_GetConditionPerso(eCondId, hSO, hPerso);
    p_stReport = fn_pstGetDNMReport(hPerso);
    if (p_stReport == NULL) {
        *p_lResult = 0;
        return p_stNode;
    }
    ulState = p_stReport->m_ulCurrSurfaceState;
    switch (eCondId) {
    case 27: *p_lResult = (ulState & AI_C_ulSurfaceGround) == AI_C_ulSurfaceGround; break;
    case 28: *p_lResult = (ulState & AI_C_ulSurfaceWall) == AI_C_ulSurfaceWall; break;
    case 29: *p_lResult = ulState == 0; break;
    case 30: *p_lResult = (ulState & AI_C_ulSurfaceCeiling) == AI_C_ulSurfaceCeiling; break;
    case 31: *p_lResult = (ulState & AI_C_ulSurfaceCharacter) == AI_C_ulSurfaceCharacter; break;
    case 32: *p_lResult = (ulState & AI_C_ulSurfaceWater) == AI_C_ulSurfaceWater; break;
    default: *p_lResult = 0; break;
    }
    return p_stNode;
}

/* 0x37180 — zones de détection (ZDE) : 15 à 18 zone contre zone (types 0/1 de chaque côté), 19 et 20 zone
 * contre toutes les zones, 21 à 24 type de zone contre type de zone (masques absents : vides), 25 et 26 au
 * moins un perso dans la zone
 * EN: detection zones (ZDE): 15 to 18 zone against zone (types 0/1 on each side), 19 and 20 zone
 * against all zones, 21 to 24 zone type against zone type (absent masks: empty), 25 and 26 at
 * least one character in the zone */
tdstNodeInterpret *fn_p_stZDECondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    tdstGetSetParam stParam;
    HIE_tdstSuperObject *hPerso1;
    HIE_tdstSuperObject *hPerso2 = NULL;
    GMT_tdxMask uwMask1, uwMask2;
    ubiU8 ucType1, ucType2, ucZde1, ucZde2;
    ubiU16 uwZde2;

    if (eCondId >= 15 && eCondId <= 18) {
        ucType1 = 0;
        ucType2 = 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        hPerso1 = M_SuperObjectOfPerso(stParam.uParam.lAddress);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucZde1 = (ubiU8)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        hPerso2 = M_SuperObjectOfPerso(stParam.uParam.lAddress);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucZde2 = (ubiU8)stParam.uParam.lValue;
        if (eCondId == 15) {
            ucType1 = 0;
            ucType2 = 0;
        } else if (eCondId == 16) {
            ucType1 = 1;
            ucType2 = 0;
        } else if (eCondId == 17) {
            ucType1 = 0;
            ucType2 = 1;
        } else if (eCondId == 18) {
            ucType1 = 1;
            ucType2 = 1;
        }
        if (hPerso1 != NULL && hPerso2 != NULL)
            *p_lResult = fn_bThisZdeFromOneVsThisZdeFromTwo(hPerso1, ucType1, ucZde1, hPerso2, ucType2, ucZde2);
        else
            *p_lResult = 0;
        return p_stNode;
    }
    if (eCondId == 19 || eCondId == 20) {
        ucType1 = 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        hPerso1 = M_SuperObjectOfPerso(stParam.uParam.lAddress);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucZde1 = (ubiU8)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        hPerso2 = M_SuperObjectOfPerso(stParam.uParam.lAddress);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        uwZde2 = (ubiU16)stParam.uParam.lValue;
        if (eCondId == 19)
            ucType1 = 0;
        else if (eCondId == 20)
            ucType1 = 1;
        if (hPerso1 != NULL && hPerso2 != NULL)
            *p_lResult = fn_bThisZdeFromOneVsAllZdeFromTwo(hPerso1, ucType1, ucZde1, hPerso2, uwZde2);
        else
            *p_lResult = 0;
        return p_stNode;
    }
    if (eCondId >= 21 && eCondId <= 24) {
        GMT_fn_vResetEntireMask(&uwMask1);
        GMT_fn_vResetEntireMask(&uwMask2);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        hPerso1 = M_SuperObjectOfPerso(stParam.uParam.lAddress);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (eCondId == 22) {
            hPerso2 = M_SuperObjectOfPerso(stParam.uParam.lAddress);
        } else if (eCondId == 24) {
            hPerso2 = M_SuperObjectOfPerso(stParam.uParam.lAddress);
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
            uwMask2 = (GMT_tdxMask)stParam.uParam.lValue;
        } else if (eCondId == 23) {
            uwMask1 = (GMT_tdxMask)stParam.uParam.lValue;
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
            hPerso2 = M_SuperObjectOfPerso(stParam.uParam.lAddress);
        } else if (eCondId == 21) {
            uwMask1 = (GMT_tdxMask)stParam.uParam.lValue;
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
            hPerso2 = M_SuperObjectOfPerso(stParam.uParam.lAddress);
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
            uwMask2 = (GMT_tdxMask)stParam.uParam.lValue;
        }
        if (hPerso1 != NULL && hPerso2 != NULL)
            *p_lResult = fn_bThisTypeFromOneVsThisTypeFromTwo(hPerso1, uwMask1, hPerso2, uwMask2);
        else
            *p_lResult = 0;
        return p_stNode;
    }
    if (eCondId == 25 || eCondId == 26) {
        ucType1 = eCondId != 25;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        hPerso1 = M_SuperObjectOfPerso(stParam.uParam.lAddress);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucZde1 = (ubiU8)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        uwZde2 = (ubiU16)stParam.uParam.lValue;
        if (hPerso1 != NULL)
            *p_lResult = fn_ucAtLeastOnePersoInZde(hPerso1, ucType1, ucZde1, uwZde2);
        else
            *p_lResult = 0;
        return p_stNode;
    }
    *p_lResult = 0;
    return p_stNode;
}
