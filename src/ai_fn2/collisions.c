/*
 * collisions.c — fonctions de l'IA sur les collisions : valeurs de communication de l'ensemble de collision
 * (type, acteur, vecteur, réel du collisionneur), lancer de rayon avec normale du point touché.
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"

#define AI_C_eFuncColliderType 293
#define AI_C_eFuncColliderActor 294
#define AI_C_eFuncColliderVector 295
#define AI_C_eFuncColliderReal 296
#define AI_C_ulSOTypeActor 2                  /* super-objet d'un perso */
#define AI_C_lCollideRayDoneFlags 64          /* valeur rangée dans AI_g_lMiscNo95 après un lancer (supposé) */
#define AI_C_uwErmBadFunctionId 39            /* erreur de l'IA : identifiant de fonction inattendu (supposé) */

ubiU8 fn_ucCollSetGetColliderType(tdstCollSet *p_stCollSet);
HIE_tdstSuperObject *fn_stCollSetGetColliderActor(tdstCollSet *p_stCollSet, ubiS16 wIndex);
MTH3D_tdstVector fn_stCollSetGetColliderVector(tdstCollSet *p_stCollSet, ubiS16 wIndex);
MTH_tdxReal fn_xCollSetGetColliderReal(tdstCollSet *p_stCollSet, ubiS16 wIndex);
ubiU8 fn_bIsTransitionInProgress(void);
void fn_vComputeCollideResult(HIE_tdstSuperObject *hSO);

extern MTH3D_tdstVector AI_g_stCollideRayOrigin;
extern MTH3D_tdstVector AI_g_stCollideRayDirection;
extern MTH3D_tdstVector AI_g_stCollideRayNormal;
extern ubiU32 AI_g_ulCollideRayFlags;
extern ubiU32 AI_g_ulCollideRayTime;
extern ubiU32 AI_g_ulCollideRayDone;
extern ubiU32 INT_g_ulFaceIdentifierMask;

/* 0x43d80 — fonctions 293 à 296 : type, acteur (objet moteur d'un perso), vecteur et réel du collisionneur
 * d'indice donné, dans l'ensemble de collision du perso de l'ultra-opérateur (valeurs nulles sans ensemble) */
tdstNodeInterpret *fn_p_stCollideCommunicationFunc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                   tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetFunctionPerso(hSO, eFuncId);
    tdstCollSet *p_stCollSet = M_hEngineObject(hPerso)->h_CollSet;
    HIE_tdstSuperObject *hActor;
    MTH3D_tdstVector stVector;
    ubiS16 wIndex;
    ubiU8 ucType = 0;

    switch (eFuncId) {
    case AI_C_eFuncColliderType:
        if (p_stCollSet != NULL)
            ucType = fn_ucCollSetGetColliderType(p_stCollSet);
        p_stParam->uParam.lValue = (ubiS16)ucType;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
        break;
    case AI_C_eFuncColliderActor:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        wIndex = (ubiS16)p_stParam->uParam.lValue;
        if (p_stCollSet == NULL) {
            p_stParam->uParam.pValue = NULL;
        } else if (fn_stCollSetGetColliderActor(p_stCollSet, wIndex) == NULL ||
                   fn_stCollSetGetColliderActor(p_stCollSet, wIndex)->ulTypeOfLinkedObject != AI_C_ulSOTypeActor) {
            p_stParam->uParam.pValue = NULL;
        } else {
            hActor = fn_stCollSetGetColliderActor(p_stCollSet, wIndex);
            p_stParam->uParam.pValue = hActor->hLinkedObject;
        }
        p_stParam->eType = AI_C_eGetSetTypePerso;
        break;
    case AI_C_eFuncColliderVector:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        wIndex = (ubiS16)p_stParam->uParam.lValue;
        if (p_stCollSet != NULL) {
            stVector = fn_stCollSetGetColliderVector(p_stCollSet, wIndex);
            p_stParam->uParam.stVector.xX = stVector.xX;
            p_stParam->uParam.stVector.xY = stVector.xY;
            p_stParam->uParam.stVector.xZ = stVector.xZ;
        } else {
            p_stParam->uParam.stVector.xX = 0.0f;
            p_stParam->uParam.stVector.xY = 0.0f;
            p_stParam->uParam.stVector.xZ = 0.0f;
        }
        p_stParam->eType = AI_C_eGetSetTypeVector;
        break;
    case AI_C_eFuncColliderReal:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        wIndex = (ubiS16)p_stParam->uParam.lValue;
        p_stParam->uParam.xValue = p_stCollSet != NULL ? fn_xCollSetGetColliderReal(p_stCollSet, wIndex) : 0.0f;
        p_stParam->eType = AI_C_eGetSetTypeReal;
        break;
    default:
        break;
    }
    return p_stNode;
}

/* Recopie le vecteur dans la globale s'il en diffère (une composante NaN compte comme différente) ; vrai si
 * elle a changé */
static ubiU8 fn_bUpdateRayVector(MTH3D_tdstVector *p_stGlobal, MTH3D_tdstVector *p_stValue)
{
    if (p_stGlobal->xX == p_stValue->xX && p_stGlobal->xY == p_stValue->xY && p_stGlobal->xZ == p_stValue->xZ)
        return 0;
    R3_CopyWord(&p_stGlobal->xX, &p_stValue->xX);
    R3_CopyWord(&p_stGlobal->xY, &p_stValue->xY);
    R3_CopyWord(&p_stGlobal->xZ, &p_stValue->xZ);
    return 1;
}

/* 0x426f0 — fonction : normale du point de collision du rayon (origine, direction, drapeaux, masque des faces) ;
 * le lancer n'est refait que si le rayon, l'heure ou les drapeaux ont changé, et jamais pendant une transition */
tdstNodeInterpret *fn_p_stGetCollisionWithCollideMaterial(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                          tdstGetSetParam *p_stParam)
{
    ubiU8 bChanged = 0;
    ubiU32 ulFlags, ulFaceMask;
    MTH3D_tdstVector stDirection;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    if (fn_bUpdateRayVector(&AI_g_stCollideRayOrigin, &p_stParam->uParam.stVector))
        bChanged = 1;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    if (fn_bUpdateRayVector(&AI_g_stCollideRayDirection, &p_stParam->uParam.stVector))
        bChanged = 1;
    if (!fn_bIsTransitionInProgress()) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ulFlags = (ubiU32)p_stParam->uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ulFaceMask = (ubiU32)p_stParam->uParam.lValue;
        if (bChanged || AI_g_ulCollideRayTime != GAM_g_stEngineStructure.ulCurrentTimerCount ||
            AI_g_ulCollideRayFlags != ulFlags || AI_g_ulCollideRayDone != 1) {
            stDirection = AI_g_stCollideRayDirection;
            INT_g_ulFaceIdentifierMask = ulFaceMask;
            AI_g_ulCollideRayTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
            AI_g_ulCollideRayFlags = ulFlags;
            AI_g_ulCollideRayDone = 1;
            fn_vComputeCollideResult(hSO);
            AI_g_stCollideRayDirection = stDirection;
            INT_g_ulFaceIdentifierMask = 0;
        }
    }
    AI_g_lMiscNo95 = AI_C_lCollideRayDoneFlags;
    R3_CopyWord(&p_stParam->uParam.stVector.xX, &AI_g_stCollideRayNormal.xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY, &AI_g_stCollideRayNormal.xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ, &AI_g_stCollideRayNormal.xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

#define AI_C_eFuncCollisionNormal 285         /* normale du point touché par le rayon */
#define AI_C_eFuncObstacleNormal 286          /* normale du dernier obstacle de la caméra */
#define AI_C_eFuncCollisionActor 287          /* perso touché par le rayon */
#define AI_C_ulCollideRayDoneNoMask 2         /* AI_g_ulCollideRayDone : lancer sans masque de faces */

extern MTH3D_tdstVector CSH_g_stObstacleNormal;
extern ubiU32 AI_g_ulCollideRayResultB;          /* super-objet touché par le rayon (supposé) */

/* 0x42960 — fonctions 285 à 287 : lancer de rayon (origine, direction, drapeaux ; refait seulement si quelque
 * chose a changé), puis normale du point touché, normale de l'obstacle de la caméra, ou perso touché */
tdstNodeInterpret *fn_p_stGetCollision(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    ubiU8 bChanged = 0;
    ubiU32 ulFlags;
    MTH3D_tdstVector stDirection;
    HIE_tdstSuperObject *hTouched;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    if (fn_bUpdateRayVector(&AI_g_stCollideRayOrigin, &p_stParam->uParam.stVector))
        bChanged = 1;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    if (fn_bUpdateRayVector(&AI_g_stCollideRayDirection, &p_stParam->uParam.stVector))
        bChanged = 1;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    ulFlags = (ubiU32)p_stParam->uParam.lValue;
    if (bChanged || AI_g_ulCollideRayTime != GAM_g_stEngineStructure.ulCurrentTimerCount ||
        AI_g_ulCollideRayFlags != ulFlags || AI_g_ulCollideRayDone != AI_C_ulCollideRayDoneNoMask) {
        stDirection = AI_g_stCollideRayDirection;
        AI_g_ulCollideRayTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
        AI_g_ulCollideRayFlags = ulFlags;
        AI_g_ulCollideRayDone = AI_C_ulCollideRayDoneNoMask;
        INT_g_ulFaceIdentifierMask = 0;
        fn_vComputeCollideResult(hSO);
        AI_g_stCollideRayDirection = stDirection;
    }
    switch (eFuncId) {
    case AI_C_eFuncCollisionNormal:
        R3_CopyWord(&p_stParam->uParam.stVector.xX, &AI_g_stCollideRayNormal.xX);
        R3_CopyWord(&p_stParam->uParam.stVector.xY, &AI_g_stCollideRayNormal.xY);
        R3_CopyWord(&p_stParam->uParam.stVector.xZ, &AI_g_stCollideRayNormal.xZ);
        p_stParam->eType = AI_C_eGetSetTypeVector;
        break;
    case AI_C_eFuncObstacleNormal:
        R3_CopyWord(&p_stParam->uParam.stVector.xX, &CSH_g_stObstacleNormal.xX);
        R3_CopyWord(&p_stParam->uParam.stVector.xY, &CSH_g_stObstacleNormal.xY);
        R3_CopyWord(&p_stParam->uParam.stVector.xZ, &CSH_g_stObstacleNormal.xZ);
        p_stParam->eType = AI_C_eGetSetTypeVector;
        break;
    case AI_C_eFuncCollisionActor:
        hTouched = (HIE_tdstSuperObject *)AI_g_ulCollideRayResultB;
        if (hTouched == NULL || hTouched->ulTypeOfLinkedObject != AI_C_ulSOTypeActor)
            p_stParam->uParam.pValue = NULL;
        else
            p_stParam->uParam.pValue = hTouched->hLinkedObject;
        p_stParam->eType = AI_C_eGetSetTypePerso;
        break;
    default:
        break;
    }
    AI_g_lMiscNo95 = AI_C_lCollideRayDoneFlags;
    return p_stNode;
}

#define AI_C_eFuncZddMainAxis 254             /* 254 à 256 : axe principal d'une zone ZDD, ZDE, ZDM (supposé) */
#define AI_C_eFuncZdeMainAxis 255
#define AI_C_eFuncZdmMainAxis 256
#define AI_C_ucZdxTypeZdm 0                   /* types de zone de fn_hGetCollideZdxOfTypeAtIndex (supposé) */
#define AI_C_ucZdxTypeZdd 1
#define AI_C_ucZdxTypeZde 2
#define AI_C_wElementAlignedBox 8             /* type d'élément : boîte alignée indexée */

/* fn_hGetCollideZdxOfTypeAtIndex, COL_vGetMinMaxPointOfIndexedAlignedBox, COL_vGetPointOfObject : ai_fn2.h */
void MAT_fn_vRotateVector(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);

/* 0x4aa10 — fonctions 254 à 256 : axe (X, Y ou Z, vecteur unitaire) selon lequel la boîte de la zone n (à partir
 * de 1) du perso de l'ultra-opérateur est la plus longue ; vecteur nul si la zone n'est pas une boîte. Tourné par
 * la matrice du perso courant si le second argument vaut 1. */
tdstNodeInterpret *fn_p_stCode4LitAxeZDx(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetFunctionPerso(hSO, eFuncId);
    AI_tdstCollideObject_ *p_stZdx;
    /* non initialisé dans l'original, mais fn_p_stEvalTree en lit le contenu de départ : à zéro (voir
     * fn_p_stCode4LitCentreZDx) */
    tdstGetSetParam stArg = {0};
    MTH3D_tdstVector stAxis, stA, stB;
    MTH_tdxReal xX, xY, xZ;
    ubiS16 wMax = 0, wMin = 0;             /* pile à zéro du banc si COL ne les écrit pas */
    ubiS32 lIndex, lRotate;
    ubiU8 ucType;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    lIndex = stArg.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    lRotate = p_stParam->uParam.lValue;
    switch (eFuncId) {
    case AI_C_eFuncZddMainAxis:
        ucType = AI_C_ucZdxTypeZdd;
        break;
    case AI_C_eFuncZdeMainAxis:
        ucType = AI_C_ucZdxTypeZde;
        break;
    case AI_C_eFuncZdmMainAxis:
        ucType = AI_C_ucZdxTypeZdm;
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadFunctionId, NULL);
        return p_stNode;
    }
    p_stZdx = fn_hGetCollideZdxOfTypeAtIndex(ucType, (ubiU16)(lIndex - 1), hPerso);
    stAxis.xX = 0.0f;
    stAxis.xY = 0.0f;
    stAxis.xZ = 0.0f;
    if (p_stZdx != NULL && *p_stZdx->p_wType == AI_C_wElementAlignedBox) {
        COL_vGetMinMaxPointOfIndexedAlignedBox(p_stZdx, 0, 0, &wMax, &wMin);
        COL_vGetPointOfObject(p_stZdx, &stA, wMax);
        COL_vGetPointOfObject(p_stZdx, &stB, wMin);
        xX = stB.xX - stA.xX;
        xY = stB.xY - stA.xY;
        xZ = stB.xZ - stA.xZ;
        if (xX > xY && xX > xZ)
            stAxis.xX = 1.0f;
        if (xY > xX && xY > xZ)
            stAxis.xY = 1.0f;
        if (xZ > xX && xZ > xY)
            stAxis.xZ = 1.0f;
    }
    if (lRotate == 1)
        MAT_fn_vRotateVector(&stAxis, AI_M_hGlobalMatrix(hSO), &stAxis);
    p_stParam->uParam.stVector = stAxis;
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

#define AI_C_eFuncZddDimension 257            /* 257 à 259 : dimensions d'une zone ZDD, ZDE, ZDM (supposé) */
#define AI_C_eFuncZdeDimension 258
#define AI_C_eFuncZdmDimension 259
#define AI_C_eFuncZddCenter 251               /* 251 à 253 : centre d'une zone ZDD, ZDE, ZDM (supposé) */
#define AI_C_eFuncZdeCenter 252
#define AI_C_eFuncZdmCenter 253
#define AI_C_wElementSphere 7                 /* type d'élément : sphère indexée */

void COL_fn_vGetInfoFromGeometricSphere(MTH3D_tdstVector *p_stCenter, MTH_tdxReal *p_xRadius,
                                        AI_tdstCollideObject_ *p_stObject);

/* Zone n (à partir de 1) du perso de l'ultra-opérateur, de type choisi par l'identifiant (ZDD, ZDE, ZDM : trois
 * identifiants consécutifs à partir de eFirstId) ; faux si l'identifiant est inattendu (erreur signalée) */
static ubiU8 fn_bGetZdxOfFunction(HIE_tdstSuperObject *hPerso, ubiS32 eFuncId, ubiS32 eFirstId, ubiS32 lIndex,
                                  AI_tdstCollideObject_ **p_p_stZdx)
{
    static const ubiU8 a3_ucTypes[3] = {AI_C_ucZdxTypeZdd, AI_C_ucZdxTypeZde, AI_C_ucZdxTypeZdm};

    if (eFuncId < eFirstId || eFuncId > eFirstId + 2) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadFunctionId, NULL);
        return 0;
    }
    *p_p_stZdx = fn_hGetCollideZdxOfTypeAtIndex(a3_ucTypes[eFuncId - eFirstId], (ubiU16)(lIndex - 1), hPerso);
    return 1;
}

/* Extrémités de la boîte (premier élément) de la zone */
static void fn_vGetBoxPoints(AI_tdstCollideObject_ *p_stZdx, MTH3D_tdstVector *p_stMax, MTH3D_tdstVector *p_stMin)
{
    ubiS16 wMax = 0, wMin = 0;             /* pile à zéro du banc si COL ne les écrit pas */

    COL_vGetMinMaxPointOfIndexedAlignedBox(p_stZdx, 0, 0, &wMax, &wMin);
    COL_vGetPointOfObject(p_stZdx, p_stMax, wMax);
    COL_vGetPointOfObject(p_stZdx, p_stMin, wMin);
}

/* 0x4acc0 — fonctions 257 à 259 : dimensions de la zone n du perso de l'ultra-opérateur (côtés d'une boîte,
 * rayon répété d'une sphère ; vecteur nul sinon) */
tdstNodeInterpret *fn_p_stCode4LitDimensionZDx(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetFunctionPerso(hSO, eFuncId);
    AI_tdstCollideObject_ *p_stZdx;
    /* non initialisé dans l'original, mais fn_p_stEvalTree en lit le contenu de départ : à zéro (voir
     * fn_p_stCode4LitCentreZDx) */
    tdstGetSetParam stArg = {0};
    MTH3D_tdstVector stResult, stMin;
    MTH_tdxReal xRadius;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    if (!fn_bGetZdxOfFunction(hPerso, eFuncId, AI_C_eFuncZddDimension, stArg.uParam.lValue, &p_stZdx))
        return p_stNode;
    stResult.xX = 0.0f;
    stResult.xY = 0.0f;
    stResult.xZ = 0.0f;
    if (p_stZdx != NULL) {
        if (*p_stZdx->p_wType == AI_C_wElementAlignedBox) {
            fn_vGetBoxPoints(p_stZdx, &stResult, &stMin);
            stResult.xX = __builtin_fabsf(stResult.xX - stMin.xX);
            stResult.xY = __builtin_fabsf(stResult.xY - stMin.xY);
            stResult.xZ = __builtin_fabsf(stResult.xZ - stMin.xZ);
        } else if (*p_stZdx->p_wType == AI_C_wElementSphere) {
            COL_fn_vGetInfoFromGeometricSphere(&stResult, &xRadius, p_stZdx);
            stResult.xX = xRadius;
            stResult.xY = xRadius;
            stResult.xZ = xRadius;
        }
    }
    p_stParam->uParam.stVector = stResult;
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* 0x4af60 — fonctions 251 à 253 : centre de la zone n du perso de l'ultra-opérateur (milieu d'une boîte, premier
 * point d'une sphère ; vecteur nul sinon) */
tdstNodeInterpret *fn_p_stCode4LitCentreZDx(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetFunctionPerso(hSO, eFuncId);
    AI_tdstCollideObject_ *p_stZdx;
    /* stArg n'est pas initialisé dans l'original, mais fn_p_stEvalTree en lit le contenu de départ : à zéro, au
     * lieu de restes de pile qui dépendent du compilateur (clang y laissait hPerso, emplacement réutilisé) */
    tdstGetSetParam stArg = {0};
    MTH3D_tdstVector stMax, stMin;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    if (!fn_bGetZdxOfFunction(hPerso, eFuncId, AI_C_eFuncZddCenter, stArg.uParam.lValue, &p_stZdx))
        return p_stNode;
    if (p_stZdx != NULL && *p_stZdx->p_wType == AI_C_wElementSphere) {
        R3_CopyWord(&p_stParam->uParam.stVector.xX, &p_stZdx->d_stListOfPoints->xX);
        R3_CopyWord(&p_stParam->uParam.stVector.xY, &p_stZdx->d_stListOfPoints->xY);
        R3_CopyWord(&p_stParam->uParam.stVector.xZ, &p_stZdx->d_stListOfPoints->xZ);
    } else if (p_stZdx != NULL && *p_stZdx->p_wType == AI_C_wElementAlignedBox) {
        fn_vGetBoxPoints(p_stZdx, &stMax, &stMin);
        p_stParam->uParam.stVector.xX = (stMax.xX + stMin.xX) * 0.5f;
        p_stParam->uParam.stVector.xY = 0.5f * (stMax.xY + stMin.xY);
        p_stParam->uParam.stVector.xZ = 0.5f * (stMax.xZ + stMin.xZ);
    } else {
        p_stParam->uParam.stVector.xX = 0.0f;
        p_stParam->uParam.stVector.xY = 0.0f;
        p_stParam->uParam.stVector.xZ = 0.0f;
    }
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}
