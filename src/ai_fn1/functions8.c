/*
 * functions8.c — fonctions de l'IA (suite) : visée, produit scalaire, recherche du perso le plus proche, centres
 * des zones de collision, défilement, capacités, réseaux de points de passage.
 * EN: functions8.c — AI functions (continued): aiming, dot product, search for the closest character, centers
 * of the collision zones, scrolling, abilities, waypoint networks.
 */
#include "ai_fn1.h"

#define M_FuncId(p_stNode) ((p_stNode)[-1].lParam)
#define M_SuperObjectOfPerso(lValue) \
    fn_h_StandardGameGetSuperObject(((tdstEngineObject *)(lValue))->h_StandardGame)
#define M_GlobalMatrix(hSO) ((MAT_tdstTransformation *)(hSO)->hGlobalMatrix)

#define AI_C_xMaxSquareDistance 3.4028220466166163e+38f
#define AI_C_xDistanceActEpsilon 0.0010000000474974513f
/* Types d'élément de collision (premier mot court de l'élément)
 * EN: Collision element types (first short word of the element) */
#define AI_C_wCollideElementSpheres 7
#define AI_C_wCollideElementAlignedBoxes 8
/* Types de zone (ucZdxType) | EN: Zone types (ucZdxType) */
#define AI_C_ucZdd 0
#define AI_C_ucZdm 1
#define AI_C_ucZde 2
#define AI_C_ucZdr 3
/* Types de matrice qui portent une échelle : 3, 4, 6, 7, 8 | EN: Matrix types that carry a scale: 3, 4, 6, 7, 8 */
#define AI_C_ulScaledMatrixTypes 0x3Bu

extern MTH_tdxReal AI_g_xDistanceActMax;
extern MTH_tdxReal AI_g_xDistanceActMin;
extern HIE_tdstSuperObject *AI_g_hCharacterMaskedForResearch;

static void fn_vSetInteger(tdstGetSetParam *p_stParam, ubiS32 lValue)
{
    p_stParam->uParam.lValue = lValue;
    p_stParam->eType = AI_C_eGetSetTypeBoolean;
}

static void fn_vSetVectorWords(tdstGetSetParam *p_stParam, MTH3D_tdstVector *p_stVector)
{
    R3_CopyWord(&p_stParam->uParam.stVector.xX, &p_stVector->xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY, &p_stVector->xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ, &p_stVector->xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
}

/* Opposé d'un réel par son bit de signe (l'original inverse le bit en mémoire)
 * EN: Opposite of a float through its sign bit (the original flips the bit in memory) */
static void fn_vNegateWord(MTH_tdxReal *p_xDst, const MTH_tdxReal *p_xSrc)
{
    ubiU32 ulBits;

    R3_CopyWord(&ulBits, p_xSrc);
    ulBits ^= 0x80000000u;
    R3_CopyWord(p_xDst, &ulBits);
}

/* 0x43c80 — direction de visée du perso : opposé de l'axe J de sa matrice globale
 * EN: aiming direction of the character: opposite of the J axis of its global matrix */
tdstNodeInterpret *fn_p_stGetPersoSighting(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(M_FuncId(p_stNode)), hSO, &hPerso);
    MAT_fn_vGetRotationVectorBaseJ(M_GlobalMatrix(hPerso), &p_stParam->uParam.stVector);
    fn_vNegateWord(&p_stParam->uParam.stVector.xX, &p_stParam->uParam.stVector.xX);
    fn_vNegateWord(&p_stParam->uParam.stVector.xY, &p_stParam->uParam.stVector.xY);
    fn_vNegateWord(&p_stParam->uParam.stVector.xZ, &p_stParam->uParam.stVector.xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* 0x45220 — produit scalaire de deux vecteurs (fusions de l'original : z.z' + (x.x' + y.y'))
 * EN: dot product of two vectors (fused operations of the original: z.z' + (x.x' + y.y')) */
tdstNodeInterpret *fn_p_stDotProduct(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                     tdstGetSetParam *p_stParam)
{
    MTH_tdxReal xAX, xAY, xAZ;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    xAX = p_stParam->uParam.stVector.xX;
    xAY = p_stParam->uParam.stVector.xY;
    xAZ = p_stParam->uParam.stVector.xZ;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    p_stParam->uParam.xValue = R3_FMA(xAZ, p_stParam->uParam.stVector.xZ,
                                      R3_FMA(xAX, p_stParam->uParam.stVector.xX, xAY * p_stParam->uParam.stVector.xY));
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return p_stNode;
}

/* Le carré de distance passe-t-il la borne : au-delà du minimum (ou minimum nul à 0,001 près)
 * EN: Does the squared distance pass the bound: beyond the minimum (or minimum zero to within 0.001) */
static ubiU8 fn_bAboveMin(MTH_tdxReal xSqDistance, MTH_tdxReal xMin)
{
    return xSqDistance > xMin || M_Abs(xMin) < AI_C_xDistanceActEpsilon;
}

/* … en deçà du maximum (ou maximum nul à 0,001 près) | EN: … below the maximum (or maximum zero to within 0.001) */
static ubiU8 fn_bBelowMax(MTH_tdxReal xSqDistance, MTH_tdxReal xMax)
{
    return xSqDistance < xMax || M_Abs(xMax) < AI_C_xDistanceActEpsilon;
}

/* 0x454a0 — perso du secteur le plus proche de hSO (carré de la distance, comparé aux bornes
 * AI_g_xDistanceActMin/Max) dont les bits personnalisés (157 : bits 32 à 63) ont un bit commun avec ulMask ;
 * hSO et le perso masqué pour la recherche sont exclus
 * EN: character of the sector closest to hSO (squared distance, compared to the bounds
 * AI_g_xDistanceActMin/Max) whose custom bits (157: bits 32 to 63) have a common bit with ulMask;
 * hSO and the character hidden for the search are excluded */
HIE_tdstSuperObject *fn_hGetNearestActorInSectorWithAnyCustombit(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hSector,
                                                                ubiU32 ulMask, ubiS32 eFuncId)
{
    HIE_tdstSuperObject *hNearest = NULL;
    HIE_tdstSuperObject *hCharacter;
    AI_tdstCharacterListNode *p_stNode;
    tdstStandardGame *p_stStdGame;
    volatile MTH3D_tdstVector stOrigin;   /* lue avant la boucle, comme l'original (même faute éventuelle)
                                           * EN: read before the loop, like the original (same possible fault) */
    MTH3D_tdstVector stPosition;
    MTH_tdxReal xBest = AI_C_xMaxSquareDistance;
    MTH_tdxReal xDX, xDY, xDZ, xSqDistance;
    ubiU32 ulBits;

    stOrigin.xX = M_GlobalMatrix(hSO)->stTransformMatrix.stCol_3.xX;
    stOrigin.xY = M_GlobalMatrix(hSO)->stTransformMatrix.stCol_3.xY;
    stOrigin.xZ = M_GlobalMatrix(hSO)->stTransformMatrix.stCol_3.xZ;
    for (p_stNode = ((AI_tdstSector *)hSector->hLinkedObject)->p_stFirstCharacter; p_stNode != NULL;
         p_stNode = p_stNode->p_stNext) {
        hCharacter = p_stNode->hCharacter;
        if (hCharacter == hSO || AI_g_hCharacterMaskedForResearch == hCharacter)
            continue;
        p_stStdGame = M_hEngineObject(hCharacter)->h_StandardGame;
        ulBits = eFuncId == 157 ? p_stStdGame->ulAICustomBits : p_stStdGame->ulCustomBits;
        if ((ulBits & ulMask) == 0)
            continue;
        R3_CopyWord(&stPosition.xX, &M_GlobalMatrix(hCharacter)->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&stPosition.xY, &M_GlobalMatrix(hCharacter)->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&stPosition.xZ, &M_GlobalMatrix(hCharacter)->stTransformMatrix.stCol_3.xZ);
        xDX = stPosition.xX - stOrigin.xX;
        xDY = stPosition.xY - stOrigin.xY;
        xDZ = stPosition.xZ - stOrigin.xZ;
        xSqDistance = xDZ * xDZ + (xDX * xDX + xDY * xDY);
        if (!(xSqDistance < xBest))
            continue;
        if (!fn_bAboveMin(xSqDistance, AI_g_xDistanceActMin))
            continue;
        if (!fn_bBelowMax(xSqDistance, AI_g_xDistanceActMax))
            continue;
        xBest = xSqDistance;
        hNearest = hCharacter;
    }
    return hNearest;
}

/* 0x45320 — perso le plus proche dans le secteur courant du perso, ayant un des bits donnés (156, 157)
 * EN: closest character in the current sector of the character, having one of the given bits (156, 157) */
tdstNodeInterpret *fn_p_stGetNearestActorInCurrentSector(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                         tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    HIE_tdstSuperObject *hNearest;
    tdstGetSetParam stMask;
    ubiU32 ulMask;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stMask);
    ulMask = stMask.eType == AI_C_eGetSetTypeReal ? (ubiU32)R3_FloatToS32(stMask.uParam.xValue) : (ubiU32)stMask.uParam.lValue;
    hNearest = fn_hGetNearestActorInSectorWithAnyCustombit(
        hPerso, fn_h_SectInfoGetCurrentSector(M_hEngineObject(hPerso)->h_SectInfo), ulMask, eFuncId);
    if (hNearest == NULL)
        AI_M_vSetNullRefParam(p_stParam);
    else
        p_stParam->uParam.pValue = hNearest->ulTypeOfLinkedObject == HIE_C_ulActor ? hNearest->hLinkedObject : NULL;
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNode;
}

/* 0x491c0 — centre de la zone de collision (sphère, ou milieu de la première boîte alignée) ; faux pour les
 * autres types d'élément
 * EN: center of the collision zone (sphere, or middle of the first aligned box); false for the
 * other element types */
ubiU8 fn_vGetZoneCenter(void *p_stCollideObject, MTH3D_tdstVector *p_stCenter)
{
    ubiS16 wType = ((AI_tdstCollideObject *)p_stCollideObject)->d_xListOfElementsTypes[0];
    MTH3D_tdstVector stMin, stMax;
    MTH_tdxReal xRadius;
    ubiS16 wMin, wMax;

    if (wType == AI_C_wCollideElementAlignedBoxes) {
        COL_vGetMinMaxPointOfIndexedAlignedBox(p_stCollideObject, 0, 0, &wMin, &wMax);
        COL_vGetPointOfObject(p_stCollideObject, &stMin, wMin);
        COL_vGetPointOfObject(p_stCollideObject, &stMax, wMax);
        p_stCenter->xX = 0.5f * (stMin.xX + stMax.xX);
        p_stCenter->xY = 0.5f * (stMin.xY + stMax.xY);
        p_stCenter->xZ = 0.5f * (stMin.xZ + stMax.xZ);
        return 1;
    }
    if (wType == AI_C_wCollideElementSpheres) {
        COL_fn_vGetInfoFromGeometricSphere(p_stCenter, &xRadius, p_stCollideObject);
        return 1;
    }
    return 0;
}

/* Zone de collision d'un type donné du jeu de collision d'un objet physique
 * EN: Collision zone of a given type of the collision set of a physical object */
static void *fn_p_stGetPhysicalZone(void *p_stCollSet, ubiU8 ucZdxType)
{
    switch (ucZdxType) {
    case AI_C_ucZde: return PCS_fn_hGetZdeGeoObjOfPhysicalCollSet(p_stCollSet);
    case AI_C_ucZdd: return PCS_fn_hGetZddGeoObjOfPhysicalCollSet(p_stCollSet);
    case AI_C_ucZdr: return PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(p_stCollSet);
    case AI_C_ucZdm: return PCS_fn_hGetZdmGeoObjOfPhysicalCollSet(p_stCollSet);
    }
    return NULL;
}

/* 0x48ef0 — centre de la première zone active du perso (de type ucZdxType, portant le type uwType) : dans le
 * repère global si ucGlobal, sinon dans le repère du perso (échelle de sa matrice appliquée). À défaut, zones des
 * objets physiques du perso (visibles), centre ramené dans le repère du perso si !ucGlobal.
 * EN: center of the first active zone of the character (of type ucZdxType, having type uwType): in the
 * global frame if ucGlobal, otherwise in the frame of the character (scale of its matrix applied). Failing that,
 * zones of the character's (visible) physical objects, center brought into the character frame if !ucGlobal. */
void fn_vInternGetZDxCenter(HIE_tdstSuperObject *hSO, ubiU16 uwType, ubiU8 ucZdxType, ubiU8 ucGlobal,
                            MTH3D_tdstVector *p_stCenter)
{
    MAT_tdstTransformation stInverse;
    MAT_tdstTransformation *p_stMatrix;
    MTH3D_tdstVector stScale;
    tdstAChannel *p_stChild;
    HIE_tdstSuperObject *hChild;
    void *p_stZone;
    ubiU32 ulMatrixType;
    ubiS32 lNbZones, i;
    ubiU8 bFound = 0;
    ubiU8 bScaled;

    lNbZones = fn_lGetZdxListNumberOfElements(ucZdxType, hSO);
    for (i = 0; i < lNbZones; i++) {
        p_stZone = fn_hGetCollideZdxOfTypeAtIndex(ucZdxType, (ubiU16)i, hSO);
        if (p_stZone == NULL || fn_hIsTypeExistsInGeoObj(p_stZone, uwType) == NULL
            || fn_hIsThisZoneActive(hSO, ucZdxType, (ubiU8)i) == 0)
            continue;
        bFound = fn_vGetZoneCenter(p_stZone, p_stCenter);
        if (bFound == 0)
            continue;
        if (ucGlobal) {
            MAT_fn_vApplyOnVertex(p_stCenter, M_GlobalMatrix(hSO), p_stCenter);
        } else {
            p_stMatrix = M_GlobalMatrix(hSO);
            ulMatrixType = (ubiU32)(p_stMatrix->eType - 3);
            bScaled = 0;
            if (ulMatrixType <= 5 && ((1u << ulMatrixType) & AI_C_ulScaledMatrixTypes))
                bScaled = 1;
            if (bScaled) {
                MAT_fn_vGetScale(p_stMatrix, &stScale);
                p_stCenter->xX = stScale.xX * p_stCenter->xX;
                p_stCenter->xY = stScale.xY * p_stCenter->xY;
                p_stCenter->xZ = stScale.xZ * p_stCenter->xZ;
            }
        }
        break;
    }
    if (bFound != 0)
        return;
    for (p_stChild = M_hEngineObject(hSO)->h_3dData->hFirstActiveChannel; p_stChild != NULL;
         p_stChild = p_stChild->hNextActiveChannel) {
        hChild = p_stChild->hSuperObject;
        if (hChild == NULL || (hChild->ulTypeOfLinkedObject & HIE_C_ulPhysicalObjectTypes) == 0
            || (hChild->ulFlags & HIE_C_Flag_Hidden))
            continue;
        p_stZone = fn_p_stGetPhysicalZone(PO_fn_hGetCollideSet(hChild->hLinkedObject), ucZdxType);
        if (p_stZone == NULL || fn_hIsTypeExistsInGeoObj(p_stZone, uwType) == NULL
            || fn_vGetZoneCenter(p_stZone, p_stCenter) == 0)
            continue;
        MAT_fn_vApplyOnVertex(p_stCenter, M_GlobalMatrix(hChild), p_stCenter);
        if (!ucGlobal) {
            MAT_fn_vInvert(&stInverse, M_GlobalMatrix(hSO));
            MAT_fn_vApplyOnVertex(p_stCenter, &stInverse, p_stCenter);
        }
        return;
    }
}

/* 0x45690 — centre (repère du perso) d'une zone du perso donné portant le type donné : ZDE (227), ZDM (228),
 * ZDR (229), ZDD (230) ; vecteur nul à défaut
 * EN: center (character frame) of a zone of the given character having the given type: ZDE (227), ZDM (228),
 * ZDR (229), ZDD (230); zero vector failing that */
tdstNodeInterpret *fn_p_stGetZDxCenter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    ubiU16 uwType;
    ubiU8 ucZdxType;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hPerso = M_SuperObjectOfPerso(p_stParam->uParam.pValue);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    uwType = (ubiU16)p_stParam->uParam.lValue;
    p_stParam->uParam.stVector.xX = 0.0f;
    p_stParam->uParam.stVector.xY = 0.0f;
    p_stParam->uParam.stVector.xZ = 0.0f;
    switch (eFuncId) {
    case 227: ucZdxType = AI_C_ucZde; break;
    case 228: ucZdxType = AI_C_ucZdm; break;
    case 229: ucZdxType = AI_C_ucZdr; break;
    case 230: ucZdxType = AI_C_ucZdd; break;
    default: ucZdxType = 255; break;
    }
    p_stParam->eType = AI_C_eGetSetTypeVector;
    fn_vInternGetZDxCenter(hPerso, uwType, ucZdxType, 0, &p_stParam->uParam.stVector);
    return p_stNode;
}

/* 0x457e0 — facteur de traction du perso (226 ; octet +0x1c de ses données standard)
 * EN: traction factor of the character (226; byte +0x1c of its standard data) */
tdstNodeInterpret *fn_p_stTractionFactorFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    tdstEngineObject *p_stPerso;
    ubiU8 ucFactor = 0;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    p_stPerso = hPerso->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hPerso) : NULL;
    if (eFuncId == 226)
        ucFactor = p_stPerso->h_StandardGame->ucTractionFactor;
    p_stParam->uParam.lValue = ucFactor;
    p_stParam->eType = 3;
    return p_stNode;
}

/* 0x458f0 — événement généré par la cinématique nommée (239), lu puis remis à zéro
 * EN: event generated by the named cinematic (239), read then reset to zero */
tdstNodeInterpret *fn_p_stCINEGetGenerateEvent(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stName;
    AI_tdstCine *p_stCine;
    ubiS32 lEvent;

    if (M_FuncId(p_stNode) != 239) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stName);
    p_stCine = (AI_tdstCine *)CINE_fn_pFindCine(fn_szGetStringFromTextOrStringParam(&stName));
    if (p_stCine != NULL) {
        lEvent = p_stCine->lGeneratedEvent;
        p_stCine->lGeneratedEvent = 0;
    } else {
        lEvent = 0;
    }
    fn_vSetInteger(p_stParam, lEvent);
    return p_stNode;
}

/* 0x45a00 — nombre de persos actifs (166) | EN: number of active characters (166) */
tdstNodeInterpret *fn_p_stGetNbActivePerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           tdstGetSetParam *p_stParam)
{
    (void)hSO;
    if (M_FuncId(p_stNode) == 166)
        fn_vSetInteger(p_stParam, GAM_fn_lGetNbPersoActive());
    else
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
    return p_stNode;
}

/* 0x45ae0 — repère local du super-objet donné : position (222), -J (223), I (224), K (225) ; vecteur nul sans
 * super-objet
 * EN: local frame of the given superobject: position (222), -J (223), I (224), K (225); zero vector without a
 * superobject */
tdstNodeInterpret *fn_p_stGetSPOCoordinates(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    tdstGetSetParam stSPO;
    HIE_tdstSuperObject *hSPO;
    MAT_tdstTransformation *p_stMatrix;
    MTH3D_tdstVector stVector;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stSPO);
    hSPO = (HIE_tdstSuperObject *)stSPO.uParam.pValue;
    stVector.xX = 0.0f;
    stVector.xY = 0.0f;
    stVector.xZ = 0.0f;
    if (hSPO != NULL) {
        /* la matrice n'est lue que pour un identifiant reconnu, comme dans l'original
         * EN: the matrix is read only for a recognized identifier, as in the original */
#define M_LocalMatrix() (p_stMatrix = (MAT_tdstTransformation *)hSPO->hLocalMatrix)
        switch (eFuncId) {
        case 222:
            M_LocalMatrix();
            R3_CopyWord(&stVector.xX, &p_stMatrix->stTransformMatrix.stCol_3.xX);
            R3_CopyWord(&stVector.xY, &p_stMatrix->stTransformMatrix.stCol_3.xY);
            R3_CopyWord(&stVector.xZ, &p_stMatrix->stTransformMatrix.stCol_3.xZ);
            break;
        case 223:
            M_LocalMatrix();
            fn_vNegateWord(&stVector.xX, &p_stMatrix->stTransformMatrix.stCol_1.xX);
            fn_vNegateWord(&stVector.xY, &p_stMatrix->stTransformMatrix.stCol_1.xY);
            fn_vNegateWord(&stVector.xZ, &p_stMatrix->stTransformMatrix.stCol_1.xZ);
            break;
        case 224:
            M_LocalMatrix();
            R3_CopyWord(&stVector.xX, &p_stMatrix->stTransformMatrix.stCol_0.xX);
            R3_CopyWord(&stVector.xY, &p_stMatrix->stTransformMatrix.stCol_0.xY);
            R3_CopyWord(&stVector.xZ, &p_stMatrix->stTransformMatrix.stCol_0.xZ);
            break;
        case 225:
            M_LocalMatrix();
            R3_CopyWord(&stVector.xX, &p_stMatrix->stTransformMatrix.stCol_2.xX);
            R3_CopyWord(&stVector.xY, &p_stMatrix->stTransformMatrix.stCol_2.xY);
            R3_CopyWord(&stVector.xZ, &p_stMatrix->stTransformMatrix.stCol_2.xZ);
            break;
        default:
            fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
            break;
        }
#undef M_LocalMatrix
    }
    fn_vSetVectorWords(p_stParam, &stVector);
    return p_stNode;
}

/* 0x45ea0 — nombre de trames de l'animation courante du perso (218)
 * EN: number of frames of the current animation of the character (218) */
tdstNodeInterpret *fn_p_stGetNbFrame(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                     tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    if (eFuncId == 218)
        fn_vSetInteger(p_stParam, PLA_fn_uwGetNbFrameInCurrAnim(hPerso));
    else
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
    return p_stNode;
}

/* 0x45fa0 — vitesse de défilement du matériau heurté par soi-même (217), pour les deux valeurs données
 * EN: scroll speed of the material hit by oneself (217), for the two given values */
tdstNodeInterpret *fn_p_stMTGetScrollSpeed(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam;
    MTH3D_tdstVector stSpeed;
    ubiU32 ulFirst;

    if (M_FuncId(p_stNode) != 217) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulFirst = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vGetScrollSpeedMatCollided(hSO, &stSpeed, ulFirst, stParam.uParam.lValue);
    fn_vSetVectorWords(p_stParam, &stSpeed);
    return p_stNode;
}

/* 0x460e0 — vitesse de défilement du matériau heurté par le perso (216)
 * EN: scroll speed of the material hit by the character (216) */
tdstNodeInterpret *fn_p_stGetScrollSpeed(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    tdstGetSetParam stParam;
    MTH3D_tdstVector stSpeed;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    if (eFuncId != 216) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vGetScrollSpeedMatCollided(hPerso, &stSpeed, stParam.uParam.lValue, -1);
    fn_vSetVectorWords(p_stParam, &stSpeed);
    return p_stNode;
}

/* 0x46220 — masque de la capacité n (décalage comme slw : 32 à 63 donnent 0)
 * EN: mask of ability n (shift like slw: 32 to 63 give 0) */
tdstNodeInterpret *fn_p_stCapabilityFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                             tdstGetSetParam *p_stParam)
{
    ubiU32 ulShift;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    ulShift = (ubiU8)p_stParam->uParam.lValue & 63;
    p_stParam->uParam.lValue = ulShift >= 32 ? 0 : 1u << ulShift;
    p_stParam->eType = AI_C_eGetSetTypeCapability;
    return p_stNode;
}

/* 0x462e0 — capacités du perso | EN: abilities of the character */
tdstNodeInterpret *fn_p_stPersoCapabilityFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                  tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(M_FuncId(p_stNode)), hSO, &hPerso);
    p_stParam->uParam.lValue =
        fn_ulGetCapabilities(hPerso->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hPerso) : NULL);
    p_stParam->eType = AI_C_eGetSetTypeCapability;
    return p_stNode;
}

/* 0x46650 — type du point de passage (argument 2) dans le graphe (argument 1) : m_lTypeOfWP de son nœud (0 si le
 * point n'est pas dans le graphe). Les arguments sont un graphe et un point (variables de l'IA), et non une liste
 * chaînée de types : l'original parcourt les nœuds du graphe (suivant en +0, point en +0x0c, type en +0x10).
 * EN: type of the waypoint (argument 2) in the graph (argument 1): m_lTypeOfWP of its node (0 if the
 * point is not in the graph). The arguments are a graph and a point (AI variables), and not a linked
 * list of types: the original walks the graph nodes (next at +0, point at +0x0c, type at +0x10). */
tdstNodeInterpret *fn_p_stMiscFuncOnTypeOfWP(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                             tdstGetSetParam *p_stParam)
{
    WP_tdstGraph *hGraph;
    WP_tdstGraphNode *hNode;
    WP_tdstGraphNode *hFound = NULL;
    WP_tdstWayPoint *hWayPoint;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hGraph = (WP_tdstGraph *)p_stParam->uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    hWayPoint = (WP_tdstWayPoint *)p_stParam->uParam.pValue;
    for (hNode = hGraph->hFirstElement; hNode != NULL; hNode = hNode->hNextBrother) {
        if (hNode->m_hWayPoint == hWayPoint) {
            hFound = hNode;
            break;
        }
    }
    p_stParam->uParam.lValue = hFound != NULL ? hFound->m_lTypeOfWP : 0;
    p_stParam->eType = AI_C_eGetSetTypeCapability;
    return p_stNode;
}

/* 0x475f0 — graphe le plus proche de la position donnée (171) | EN: graph closest to the given position (171) */
tdstNodeInterpret *fn_p_stGetCloserNetwork(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    MTH3D_tdstVector stPosition;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    stPosition.xX = p_stParam->uParam.stVector.xX;
    stPosition.xY = p_stParam->uParam.stVector.xY;
    stPosition.xZ = p_stParam->uParam.stVector.xZ;
    if (eFuncId == 171) {
        p_stParam->uParam.pValue = WPG_fn_hGetNearestGraph(&stPosition);
        p_stParam->eType = AI_C_eGetSetTypeGraph;
    } else {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
    }
    return p_stNode;
}

/* 0x48e50 — perso exclu de la recherche du plus proche | EN: character excluded from the closest search */
void fn_vSetCharacterMaskedForResearch(HIE_tdstSuperObject *hSO)
{
    AI_g_hCharacterMaskedForResearch = hSO;
}

/* 0x48eb0 */
void fn_vInitRecherchePerso(void)
{
    AI_g_hCharacterMaskedForResearch = NULL;
}

/* 0x4a140 */
void fn_vSetDistanceActMax(MTH_tdxReal xDistance)
{
    AI_g_xDistanceActMax = xDistance;
}

/* 0x4a180 */
void fn_vSetDistanceActMin(MTH_tdxReal xDistance)
{
    AI_g_xDistanceActMin = xDistance;
}

/* 0x4a1c0 */
void fn_vInitDistanceAct(void)
{
    AI_g_xDistanceActMin = 0.0f;
    AI_g_xDistanceActMax = 0.0f;
}

/* 0x4a210 — vitesse horizontale du perso (242, 243) : toujours 0 dans cette version, si le perso a un compte
 * rendu de collision
 * EN: horizontal speed of the character (242, 243): always 0 in this version, if the character has a
 * collision report */
tdstNodeInterpret *fn_p_stCode4VitesseHorizontaleDuPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                         tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    if (fn_pstGetDNMReport(hPerso) == NULL)
        return p_stNode;
    if (eFuncId == 242 || eFuncId == 243) {
        p_stParam->uParam.xValue = 0.0f;
        p_stParam->eType = AI_C_eGetSetTypeReal;
    } else {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
    }
    return p_stNode;
}

/* 0x42c20 — dernier perso heurté par le perso donné (297) | EN: last character hit by the given character (297) */
tdstNodeInterpret *fn_p_stGetLastCollisionActor(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stPerso;
    HIE_tdstSuperObject *hCollided;

    if (M_FuncId(p_stNode) != 297) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stPerso);
    hCollided = fn_hSuperObjectGetLastCollidedCharacter(M_SuperObjectOfPerso(stPerso.uParam.pValue));
    if (hCollided == NULL)
        AI_M_vSetNullRefParam(p_stParam);
    else
        p_stParam->uParam.pValue = hCollided->ulTypeOfLinkedObject == HIE_C_ulActor ? hCollided->hLinkedObject : NULL;
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNode;
}

/* 0x42180 — vecteur de rebond (298) : k (V - 2 (V.N) N), V vecteur incident (argument 1), N normale (argument 2),
 * k coefficient (argument 3, réel ou entier converti) ; les arguments sont évalués directement dans le résultat
 * EN: bounce vector (298): k (V - 2 (V.N) N), V incident vector (argument 1), N normal (argument 2),
 * k coefficient (argument 3, float or converted integer); the arguments are evaluated directly into the result */
tdstNodeInterpret *fn_p_stComputeRebondVector(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                              tdstGetSetParam *p_stParam)
{
    MTH_tdxReal xVx, xVy, xVz, xNx, xNy, xNz, xK, xDot;
    MTH3D_tdstVector stResult;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    xVx = p_stParam->uParam.stVector.xX;
    xVy = p_stParam->uParam.stVector.xY;
    xVz = p_stParam->uParam.stVector.xZ;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    xNx = p_stParam->uParam.stVector.xX;
    xNy = p_stParam->uParam.stVector.xY;
    xNz = p_stParam->uParam.stVector.xZ;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        xK = p_stParam->uParam.xValue;
    else
        xK = (MTH_tdxReal)p_stParam->uParam.lValue;
    xDot = -2.0f * R3_FMA(xVz, xNz, R3_FMA(xVx, xNx, xVy * xNy));
    stResult.xX = (xDot * xNx + xVx) * xK;
    stResult.xY = xK * (xDot * xNy + xVy);
    stResult.xZ = xK * (xDot * xNz + xVz);
    fn_vSetVectorWords(p_stParam, &stResult);
    return p_stNode;
}

/* 0x4a350 — position de la zone n (n à partir de 1) du perso : ZDM (248), ZDE (249), ZDD (250) ; premier point
 * pour des sphères, coin minimal de la première boîte pour des boîtes alignées ; rien sinon
 * EN: position of zone n (n starting at 1) of the character: ZDM (248), ZDE (249), ZDD (250); first point
 * for spheres, minimum corner of the first box for aligned boxes; nothing otherwise */
tdstNodeInterpret *fn_p_stCode4LitPositionZDx(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                              tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    tdstGetSetParam stIndex;
    AI_tdstCollideObject *p_stZone;
    MTH3D_tdstVector stPoint;
    ubiS16 wMin, wMax;
    ubiU8 ucZdxType;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stIndex);
    switch (eFuncId) {
    case 248: ucZdxType = AI_C_ucZdm; break;
    case 249: ucZdxType = AI_C_ucZde; break;
    case 250: ucZdxType = AI_C_ucZdd; break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
        return p_stNode;
    }
    p_stZone = (AI_tdstCollideObject *)fn_hGetCollideZdxOfTypeAtIndex(ucZdxType, (ubiU16)(stIndex.uParam.lValue - 1),
                                                                      hPerso);
    if (p_stZone == NULL)
        return p_stNode;
    switch (p_stZone->d_xListOfElementsTypes[0]) {
    case AI_C_wCollideElementSpheres:
        R3_CopyWord(&p_stParam->uParam.stVector.xX, &p_stZone->d_stListOfPoints[0].xX);
        R3_CopyWord(&p_stParam->uParam.stVector.xY, &p_stZone->d_stListOfPoints[0].xY);
        R3_CopyWord(&p_stParam->uParam.stVector.xZ, &p_stZone->d_stListOfPoints[0].xZ);
        p_stParam->eType = AI_C_eGetSetTypeVector;
        break;
    case AI_C_wCollideElementAlignedBoxes:
        COL_vGetMinMaxPointOfIndexedAlignedBox(p_stZone, 0, 0, &wMin, &wMax);
        COL_vGetPointOfObject(p_stZone, &stPoint, wMin);
        fn_vSetVectorWords(p_stParam, &stPoint);
        break;
    }
    return p_stNode;
}

/* ---- Recherche du perso le plus proche selon un critère (154 à 170) ----
 * EN: ---- Search for the closest character according to a criterion (154 to 170) ---- */

#include "../platform/r3_port.h"

HIE_tdstSuperObject *fn_hGetClosestPersoInSector(HIE_tdstSuperObject *hBest, MTH_tdxReal *p_xBestValue,
                                                 MTH_tdxReal *p_xBestValue2, HIE_tdstSuperObject *hPerso,
                                                 MTH3D_tdstVector *p_stPosition, MTH3D_tdstVector *p_stSight,
                                                 MAT_tdstTransformation *p_stInvRotation,
                                                 HIE_tdstSuperObject *hSector, ubiU32 ulParam, MTH_tdxReal xA,
                                                 MTH_tdxReal xB, MTH_tdxReal xC, ubiU16 uwUseCone,
                                                 MTH_tdxReal xCosA, MTH_tdxReal xCosB, void *p_stFamilyList,
                                                 ubiS32 eFuncId);
void MAT_fn_vApplyOnVector(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);
void MAT_fn_vGetRotationVectorBaseJ(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stJ);
void MAT_fn_vGetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                                MTH3D_tdstVector *p_stK);
void MAT_fn_vSetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                                MTH3D_tdstVector *p_stK);
void MAT_fn_vInvertRotation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);

#define AI_C_eFuncClosestFirst 154            /* identifiants traités : 154 à 170 (sauf 156, 157 et 166)
                                               * EN: identifiers handled: 154 to 170 (except 156, 157 and 166) */
#define AI_C_lClosestNbFuncs 17
#define AI_C_xClosestInitBest 3.4028220466166163e+38f
#define AI_C_xClosestInitBest2 -1.7014110233083082e+38f
#define AI_C_xClosestDefaultCos 0.8944000005722046f
#define AI_C_xDegToRad 0.01745329238474369f
#define AI_C_xSightAlignedLimit 0.0020000000949949026f

/* Catégories d'identifiants (d'après la table de sauts de l'original ; noms supposés)
 * EN: Identifier categories (according to the original's jump table; names assumed) */
enum {
    AI_C_eClosestError,                       /* 156, 157, 166 : erreur 39 | EN: 156, 157, 166: error 39 */
    AI_C_eClosestFromPosition,                /* 154, 155 : depuis la position du perso
                                               * EN: 154, 155: from the position of the character */
    AI_C_eClosestFromSight,                   /* 158, 159, 162, 163 : position et direction de visée
                                               * EN: 158, 159, 162, 163: position and aiming direction */
    AI_C_eClosestFamilyFromSight,             /* 160, 161, 164, 165 : idem, liste de familles en argument
                                               * EN: 160, 161, 164, 165: same, family list as argument */
    AI_C_eClosestInCone                       /* 167 à 170 : dans un repère orienté (cône pour 169, 170)
                                               * EN: 167 to 170: in an oriented frame (cone for 169, 170) */
};
static const ubiU8 AI_g_a_ucClosestCategory[AI_C_lClosestNbFuncs] = {
    AI_C_eClosestFromPosition, AI_C_eClosestFromPosition, AI_C_eClosestError, AI_C_eClosestError,
    AI_C_eClosestFromSight, AI_C_eClosestFromSight, AI_C_eClosestFamilyFromSight, AI_C_eClosestFamilyFromSight,
    AI_C_eClosestFromSight, AI_C_eClosestFromSight, AI_C_eClosestFamilyFromSight, AI_C_eClosestFamilyFromSight,
    AI_C_eClosestError, AI_C_eClosestInCone, AI_C_eClosestInCone, AI_C_eClosestInCone, AI_C_eClosestInCone
};

/* Argument réel (un entier est converti) | EN: Float argument (an integer is converted) */
static MTH_tdxReal fn_xParamToReal(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return p_stParam->uParam.xValue;
    return (MTH_tdxReal)p_stParam->uParam.lValue;
}

/* Argument entier (un réel est tronqué) | EN: Integer argument (a float is truncated) */
static ubiS32 fn_lParamToLong(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return R3_FloatToS32(p_stParam->uParam.xValue);
    return p_stParam->uParam.lValue;
}

static ubiU8 fn_bIsNullBits(const MTH_tdxReal *p_xValue)
{
    return (*(const ubiU32 *)p_xValue & 0x7FFFFFFFu) == 0;
}

/* Repère orienté selon la direction : J = -direction normée ; I et K recalculés par produits vectoriels
 * (K = I ^ J d'abord si J est presque l'ancien K, sinon I = J ^ K d'abord)
 * EN: Frame oriented along the direction: J = -normalized direction; I and K recomputed by cross products
 * (K = I ^ J first if J is almost the old K, otherwise I = J ^ K first) */
static void fn_vOrientMatrix(MAT_tdstTransformation *p_stMatrix, MTH3D_tdstVector *p_stDir)
{
    MTH3D_tdstVector stI, stJ, stK;
    MTH_tdxReal xInvNorm, xX, xY, xZ, xDot;

    MAT_fn_vGetRotationVectors(p_stMatrix, &stI, &stJ, &stK);
    fn_vNegateWord(&p_stDir->xX, &p_stDir->xX);
    fn_vNegateWord(&p_stDir->xY, &p_stDir->xY);
    fn_vNegateWord(&p_stDir->xZ, &p_stDir->xZ);
    xInvNorm = 1.0f / (MTH_tdxReal)sqrt((double)(p_stDir->xZ * p_stDir->xZ
                                                + (p_stDir->xX * p_stDir->xX + p_stDir->xY * p_stDir->xY)));
    xY = xInvNorm * p_stDir->xY;
    xX = xInvNorm * p_stDir->xX;
    xZ = xInvNorm * p_stDir->xZ;
    stJ.xX = xX;
    stJ.xY = xY;
    stJ.xZ = xZ;
    xDot = R3_FMA(xZ, stK.xZ, R3_FMA(xX, stK.xX, xY * stK.xY)) - 1.0f;
    if (R3_BitsFloat(R3_FloatBits(xDot) & 0x7FFFFFFFu) < AI_C_xSightAlignedLimit) {
        stK.xZ = R3_FMS(stI.xX, xY, stI.xY * xX);
        stK.xX = R3_FMS(stI.xY, xZ, stI.xZ * xY);
        stK.xY = R3_FMS(stI.xZ, xX, stI.xX * xZ);
        stI.xY = R3_FMS(xZ, stK.xX, xX * stK.xZ);
        stI.xZ = R3_FMS(xX, stK.xY, xY * stK.xX);
        stI.xX = R3_FMS(xY, stK.xZ, xZ * stK.xY);
    } else {
        MTH_tdxReal xIX = R3_FMS(xY, stK.xZ, xZ * stK.xY);
        MTH_tdxReal xIY = R3_FMS(xZ, stK.xX, xX * stK.xZ);
        MTH_tdxReal xIZ = R3_FMS(xX, stK.xY, xY * stK.xX);

        stI.xX = xIX;
        stI.xY = xIY;
        stI.xZ = xIZ;
        stK.xY = R3_FMS(xIZ, xX, xIX * xZ);
        stK.xZ = R3_FMS(xIX, xY, xIY * xX);
        stK.xX = R3_FMS(xIY, xZ, xIZ * xY);
    }
    MAT_fn_vSetRotationVectors(p_stMatrix, &stI, &stJ, &stK);
}

/* 0x48110 — perso le plus proche selon un critère (154 à 170) : recherche dans le secteur courant du perso puis
 * dans ses voisins graphiques, par fn_hGetClosestPersoInSector ; rend l'objet moteur trouvé (ou 0). Premier
 * argument : paramètre entier du critère ; selon l'identifiant, position décalée (162 à 165), liste de familles
 * (160, 161, 164, 165), ou trois bornes, une direction et deux angles de cône (167 à 170)
 * EN: closest character according to a criterion (154 to 170): search in the current sector of the character then
 * in its graphic neighbors, through fn_hGetClosestPersoInSector; returns the engine object found (or 0). First
 * argument: integer parameter of the criterion; according to the identifier, offset position (162 to 165), family
 * list (160, 161, 164, 165), or three bounds, a direction and two cone angles (167 to 170) */
tdstNodeInterpret *fn_p_stCode4PersoLePlusProche(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso, *hSector, *hBest;
    tdstGetSetParam stParam = {{0}, 0};
    MTH_tdxReal xBestValue = AI_C_xClosestInitBest, xBestValue2 = AI_C_xClosestInitBest2;
    MTH_tdxReal xA = 0.0f, xB = 0.0f, xC = 0.0f;
    MTH_tdxReal xCosA = AI_C_xClosestDefaultCos, xCosB = AI_C_xClosestDefaultCos;
    ubiU16 uwUseCone = 0;
    void *p_stFamilyList = NULL;
    ubiU32 ulParam;
    /* position, visée et repère inverse : selon l'identifiant, certains restent non initialisés dans
     * l'original (et sont passés quand même) : à zéro comme la pile du banc
     * EN: position, aim and inverse frame: according to the identifier, some remain uninitialized in
     * the original (and are passed anyway): zeroed like the test bench stack */
    MTH3D_tdstVector stPosition = {0}, stSight = {0}, stDir, stOffset;
    MAT_tdstTransformation stInvRotation = {0}, stMatrix;
    MAT_tdstTransformation *p_stMatrix;
    AI_tdstSectorListNode *p_stNeighbour;
    ubiS32 lCount;
    ubiU32 ulCase;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulParam = (ubiU32)fn_lParamToLong(&stParam);
    ulCase = (ubiU32)(eFuncId - AI_C_eFuncClosestFirst);
    switch (ulCase < AI_C_lClosestNbFuncs ? AI_g_a_ucClosestCategory[ulCase] : AI_C_eClosestError) {
    case AI_C_eClosestFromPosition:
        p_stMatrix = M_GlobalMatrix(hPerso);
        R3_CopyWord(&stPosition.xX, &p_stMatrix->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&stPosition.xY, &p_stMatrix->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&stPosition.xZ, &p_stMatrix->stTransformMatrix.stCol_3.xZ);
        break;
    case AI_C_eClosestFamilyFromSight:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stFamilyList = stParam.uParam.pValue;
        /* puis comme ci-dessous | EN: then as below */
    case AI_C_eClosestFromSight:
        p_stMatrix = M_GlobalMatrix(hPerso);
        R3_CopyWord(&stPosition.xX, &p_stMatrix->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&stPosition.xY, &p_stMatrix->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&stPosition.xZ, &p_stMatrix->stTransformMatrix.stCol_3.xZ);
        MAT_fn_vGetRotationVectorBaseJ(p_stMatrix, &stSight);
        if (eFuncId == 164 || eFuncId == 165 || eFuncId == 162 || eFuncId == 163) {
            /* position décalée d'un vecteur exprimé dans le repère du perso
             * EN: position offset by a vector expressed in the frame of the character */
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
            stOffset.xX = stParam.uParam.stVector.xX;
            stOffset.xY = stParam.uParam.stVector.xY;
            stOffset.xZ = stParam.uParam.stVector.xZ;
            MAT_fn_vApplyOnVector(&stOffset, p_stMatrix, &stOffset);
            stPosition.xY = stPosition.xY + stOffset.xY;
            stPosition.xZ = stPosition.xZ + stOffset.xZ;
            stPosition.xX = stPosition.xX + stOffset.xX;
        }
        break;
    case AI_C_eClosestInCone:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xA = fn_xParamToReal(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xB = fn_xParamToReal(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xC = fn_xParamToReal(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        stDir.xX = stParam.uParam.stVector.xX;
        stDir.xY = stParam.uParam.stVector.xY;
        stDir.xZ = stParam.uParam.stVector.xZ;
        uwUseCone = 1;
        if (eFuncId == 169 || eFuncId == 170) {
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
            xCosA = (MTH_tdxReal)cos((double)(AI_C_xDegToRad * fn_xParamToReal(&stParam)));
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
            xCosB = (MTH_tdxReal)cos((double)(AI_C_xDegToRad * fn_xParamToReal(&stParam)));
        }
        R3_MemMove(&stMatrix, M_GlobalMatrix(hPerso), sizeof(MAT_tdstTransformation));
        if (!(fn_bIsNullBits(&stDir.xX) && fn_bIsNullBits(&stDir.xY) && fn_bIsNullBits(&stDir.xZ)))
            fn_vOrientMatrix(&stMatrix, &stDir);
        MAT_fn_vInvertRotation(&stInvRotation, &stMatrix);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownFunctionId, NULL);
        return p_stNode;
    }
    /* secteur courant, puis ses voisins graphiques | EN: current sector, then its graphic neighbors */
    hSector = fn_h_SectInfoGetCurrentSector(M_hEngineObject(hPerso)->h_SectInfo);
    hBest = fn_hGetClosestPersoInSector(NULL, &xBestValue, &xBestValue2, hPerso, &stPosition, &stSight,
                                        &stInvRotation, hSector, ulParam, xA, xB, xC, uwUseCone, xCosA, xCosB,
                                        p_stFamilyList, eFuncId);
    lCount = ((AI_tdstSector *)hSector->hLinkedObject)->lNbGraphicNeighbours;
    p_stNeighbour = ((AI_tdstSector *)hSector->hLinkedObject)->p_stFirstGraphicNeighbour;
    for (; lCount > 0; lCount--) {
        hBest = fn_hGetClosestPersoInSector(hBest, &xBestValue, &xBestValue2, hPerso, &stPosition, &stSight,
                                            &stInvRotation, p_stNeighbour->hSector, ulParam, xA, xB, xC,
                                            uwUseCone, xCosA, xCosB, p_stFamilyList, eFuncId);
        p_stNeighbour = p_stNeighbour->p_stNext;
    }
    if (hBest == NULL)
        AI_M_vSetNullRefParam(p_stParam);
    else if (hBest->ulTypeOfLinkedObject == HIE_C_ulActor)
        p_stParam->uParam.pValue = hBest->hLinkedObject;
    else
        AI_M_vSetNullRefParam(p_stParam);
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNode;
}
