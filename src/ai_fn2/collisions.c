/*
 * collisions.c — fonctions de l'IA sur les collisions : valeurs de communication de l'ensemble de collision
 * (type, acteur, vecteur, réel du collisionneur), lancer de rayon avec normale du point touché.
 * EN: collisions.c — AI functions on collisions: communication values of the collision set (type, actor,
 * vector, float of the collider), ray cast with the normal of the hit point.
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"

#define AI_C_eFuncColliderType 293
#define AI_C_eFuncColliderActor 294
#define AI_C_eFuncColliderVector 295
#define AI_C_eFuncColliderReal 296
#define AI_C_ulSOTypeActor 2                  /* super-objet d'un perso | EN: superobject of a character */
#define AI_C_lCollideRayDoneFlags 64          /* valeur rangée dans AI_g_lMiscNo95 après un lancer (supposé)
                                               * EN: value stored in AI_g_lMiscNo95 after a cast (assumed) */
#define AI_C_uwErmBadFunctionId 39            /* erreur de l'IA : identifiant de fonction inattendu (supposé)
                                               * EN: AI error: unexpected function identifier (assumed) */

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
 * d'indice donné, dans l'ensemble de collision du perso de l'ultra-opérateur (valeurs nulles sans ensemble)
 * EN: functions 293 to 296: type, actor (engine object of a character), vector and float of the collider of
 * the given index, in the collision set of the ultra-operator's character (null values without a set) */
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
 * elle a changé
 * EN: Copies the vector into the global if it differs (a NaN component counts as different); true if it
 * changed */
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
 * le lancer n'est refait que si le rayon, l'heure ou les drapeaux ont changé, et jamais pendant une transition
 * EN: function: normal of the ray's collision point (origin, direction, flags, face mask); the ray is cast
 * again only if the ray, the time or the flags changed, and never during a transition */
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

#define AI_C_eFuncCollisionNormal 285         /* normale du point touché par le rayon
                                               * EN: normal of the point hit by the ray */
#define AI_C_eFuncObstacleNormal 286          /* normale du dernier obstacle de la caméra
                                               * EN: normal of the camera's last obstacle */
#define AI_C_eFuncCollisionActor 287          /* perso touché par le rayon | EN: character hit by the ray */
#define AI_C_ulCollideRayDoneNoMask 2         /* AI_g_ulCollideRayDone : lancer sans masque de faces
                                               * EN: AI_g_ulCollideRayDone: cast without a face mask */

extern MTH3D_tdstVector CSH_g_stObstacleNormal;
extern HIE_tdstSuperObject *AI_g_ulCollideRayResultB; /* super-objet touché par le rayon (supposé)
                                                       * EN: superobject hit by the ray (assumed) */

/* 0x42960 — fonctions 285 à 287 : lancer de rayon (origine, direction, drapeaux ; refait seulement si quelque
 * chose a changé), puis normale du point touché, normale de l'obstacle de la caméra, ou perso touché
 * EN: functions 285 to 287: ray cast (origin, direction, flags; redone only if something changed), then
 * normal of the hit point, normal of the camera's obstacle, or hit character */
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
        hTouched = AI_g_ulCollideRayResultB;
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

#define AI_C_eFuncZddMainAxis 254             /* 254 à 256 : axe principal d'une zone ZDD, ZDE, ZDM (supposé)
                                               * EN: 254 to 256: main axis of a ZDD, ZDE, ZDM zone (assumed) */
#define AI_C_eFuncZdeMainAxis 255
#define AI_C_eFuncZdmMainAxis 256
#define AI_C_ucZdxTypeZdm 0                   /* types de zone de fn_hGetCollideZdxOfTypeAtIndex (supposé)
                                               * EN: zone types of fn_hGetCollideZdxOfTypeAtIndex (assumed) */
#define AI_C_ucZdxTypeZdd 1
#define AI_C_ucZdxTypeZde 2
#define AI_C_wElementAlignedBox 8             /* type d'élément : boîte alignée indexée
                                               * EN: element type: indexed aligned box */

/* fn_hGetCollideZdxOfTypeAtIndex, COL_vGetMinMaxPointOfIndexedAlignedBox, COL_vGetPointOfObject : ai_fn2.h
 * EN: fn_hGetCollideZdxOfTypeAtIndex, COL_vGetMinMaxPointOfIndexedAlignedBox, COL_vGetPointOfObject: ai_fn2.h */
void MAT_fn_vRotateVector(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);

/* 0x4aa10 — fonctions 254 à 256 : axe (X, Y ou Z, vecteur unitaire) selon lequel la boîte de la zone n (à partir
 * de 1) du perso de l'ultra-opérateur est la plus longue ; vecteur nul si la zone n'est pas une boîte. Tourné par
 * la matrice du perso courant si le second argument vaut 1.
 * EN: functions 254 to 256: axis (X, Y or Z, unit vector) along which the box of zone n (from 1) of the
 * ultra-operator's character is longest; null vector if the zone is not a box. Rotated by the current
 * character's matrix if the second argument is 1. */
tdstNodeInterpret *fn_p_stCode4LitAxeZDx(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetFunctionPerso(hSO, eFuncId);
    AI_tdstCollideObject_ *p_stZdx;
    /* non initialisé dans l'original, mais fn_p_stEvalTree en lit le contenu de départ : à zéro (voir
     * fn_p_stCode4LitCentreZDx)
     * EN: uninitialized in the original, but fn_p_stEvalTree reads its initial content: zeroed (see
     * fn_p_stCode4LitCentreZDx) */
    tdstGetSetParam stArg = {0};
    MTH3D_tdstVector stAxis, stA, stB;
    MTH_tdxReal xX, xY, xZ;
    ubiS16 wMax = 0, wMin = 0;             /* pile à zéro du banc si COL ne les écrit pas
                                            * EN: test bench's zeroed stack if COL does not write them */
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

#define AI_C_eFuncZddDimension 257            /* 257 à 259 : dimensions d'une zone ZDD, ZDE, ZDM (supposé)
                                               * EN: 257 to 259: dimensions of a ZDD, ZDE, ZDM zone (assumed) */
#define AI_C_eFuncZdeDimension 258
#define AI_C_eFuncZdmDimension 259
#define AI_C_eFuncZddCenter 251               /* 251 à 253 : centre d'une zone ZDD, ZDE, ZDM (supposé)
                                               * EN: 251 to 253: center of a ZDD, ZDE, ZDM zone (assumed) */
#define AI_C_eFuncZdeCenter 252
#define AI_C_eFuncZdmCenter 253
#define AI_C_wElementSphere 7                 /* type d'élément : sphère indexée | EN: element type: indexed sphere */

void COL_fn_vGetInfoFromGeometricSphere(MTH3D_tdstVector *p_stCenter, MTH_tdxReal *p_xRadius,
                                        AI_tdstCollideObject_ *p_stObject);

/* Zone n (à partir de 1) du perso de l'ultra-opérateur, de type choisi par l'identifiant (ZDD, ZDE, ZDM : trois
 * identifiants consécutifs à partir de eFirstId) ; faux si l'identifiant est inattendu (erreur signalée)
 * EN: Zone n (from 1) of the ultra-operator's character, of the type chosen by the identifier (ZDD, ZDE, ZDM:
 * three consecutive identifiers starting at eFirstId); false if the identifier is unexpected (error reported) */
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

/* Extrémités de la boîte (premier élément) de la zone | EN: Ends of the zone's box (first element) */
static void fn_vGetBoxPoints(AI_tdstCollideObject_ *p_stZdx, MTH3D_tdstVector *p_stMax, MTH3D_tdstVector *p_stMin)
{
    ubiS16 wMax = 0, wMin = 0;             /* pile à zéro du banc si COL ne les écrit pas
                                            * EN: test bench's zeroed stack if COL does not write them */

    COL_vGetMinMaxPointOfIndexedAlignedBox(p_stZdx, 0, 0, &wMax, &wMin);
    COL_vGetPointOfObject(p_stZdx, p_stMax, wMax);
    COL_vGetPointOfObject(p_stZdx, p_stMin, wMin);
}

/* 0x4acc0 — fonctions 257 à 259 : dimensions de la zone n du perso de l'ultra-opérateur (côtés d'une boîte,
 * rayon répété d'une sphère ; vecteur nul sinon)
 * EN: functions 257 to 259: dimensions of zone n of the ultra-operator's character (sides of a box, repeated
 * radius of a sphere; null vector otherwise) */
tdstNodeInterpret *fn_p_stCode4LitDimensionZDx(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetFunctionPerso(hSO, eFuncId);
    AI_tdstCollideObject_ *p_stZdx;
    /* non initialisé dans l'original, mais fn_p_stEvalTree en lit le contenu de départ : à zéro (voir
     * fn_p_stCode4LitCentreZDx)
     * EN: uninitialized in the original, but fn_p_stEvalTree reads its initial content: zeroed (see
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
 * point d'une sphère ; vecteur nul sinon)
 * EN: functions 251 to 253: center of zone n of the ultra-operator's character (middle of a box, first point
 * of a sphere; null vector otherwise) */
tdstNodeInterpret *fn_p_stCode4LitCentreZDx(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetFunctionPerso(hSO, eFuncId);
    AI_tdstCollideObject_ *p_stZdx;
    /* stArg n'est pas initialisé dans l'original, mais fn_p_stEvalTree en lit le contenu de départ : à zéro, au
     * lieu de restes de pile qui dépendent du compilateur (clang y laissait hPerso, emplacement réutilisé)
     * EN: stArg is not initialized in the original, but fn_p_stEvalTree reads its initial content: zeroed, instead
     * of compiler-dependent stack leftovers (clang left hPerso there, a reused slot) */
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

/* ---- Premier point de collision d'un rayon, rangé dans des variables de conception ----
 * EN: ---- First collision point of a ray, stored in design variables ---- */

#define AI_C_ulInvalidCollideMaterial 0xFFFFFFFFu
#define AI_M_p_stPersoMind(hSO) (M_hEngineObject(hSO)->h_Brain->p_stMind)

extern void *AI_g_ulCollideRayResultA; /* matériau de collision touché par le rayon (supposé)
                                        * EN: collision material hit by the ray (assumed) */
ubiU16 GMT_fn_hGetCollideMaterialIdentifier(void *hCollideMaterial);

/* Range la valeur dans la variable de conception désignée par le nœud (précédé ou non de « perso. ») ; rend le nœud
 * qui suit la variable
 * EN: Stores the value in the design variable designated by the node (with or without "perso." before it);
 * returns the node that follows the variable */
static tdstNodeInterpret *AI_fn_p_stSetDsgVarArg(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 HIE_tdstSuperObject **p_hPerso, tdstGetSetParam *p_stValue)
{
    p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode, p_hPerso);
    fn_ucSetDsgVar((ubiU8)p_stNode->lParam, 0, AI_M_p_stPersoMind(*p_hPerso), p_stValue);
    return p_stNode + 1;
}

/* 0x42310 — lance un rayon (origine, direction, drapeaux) et range dans quatre variables de conception :
 * l'identifiant du matériau touché, la normale du point touché, la normale de l'obstacle de la caméra, le perso
 * touché ; rend vrai si un objet a été touché
 * EN: casts a ray (origin, direction, flags) and stores in four design variables: the identifier of the hit
 * material, the normal of the hit point, the normal of the camera's obstacle, the hit character; returns true
 * if an object was hit */
tdstNodeInterpret *fn_p_stGetFirstCollisionInfo(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    HIE_tdstSuperObject *a_hPerso[4] = {NULL, NULL, NULL, NULL};
    HIE_tdstSuperObject *hTouched;
    MTH3D_tdstVector stDirection;
    void *ulMaterial;
    ubiU32 ulMaterialId;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    AI_fn_vCopyVectorNow(&AI_g_stCollideRayOrigin, &stArg.uParam.stVector);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    AI_fn_vCopyVectorNow(&AI_g_stCollideRayDirection, &stArg.uParam.stVector);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    stDirection = AI_g_stCollideRayDirection;
    INT_g_ulFaceIdentifierMask = 0;
    AI_g_ulCollideRayTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    AI_g_ulCollideRayFlags = (ubiU32)stArg.uParam.lValue;
    AI_g_ulCollideRayDone = 1;
    fn_vComputeCollideResult(hSO);
    ulMaterial = AI_g_ulCollideRayResultA;
    AI_g_stCollideRayDirection = stDirection;
    INT_g_ulFaceIdentifierMask = 0;
    if (ulMaterial != NULL && ulMaterial != (void *)(R3_uintptr_t)AI_C_ulInvalidCollideMaterial)
        ulMaterialId = (ubiU16)GMT_fn_hGetCollideMaterialIdentifier(ulMaterial);
    else
        ulMaterialId = 0;
    AI_g_lMiscNo95 = AI_C_lCollideRayDoneFlags;
    stArg.uParam.lValue = (ubiS32)ulMaterialId;
    stArg.eType = AI_C_eGetSetTypeCollideMask;
    p_stNode = AI_fn_p_stSetDsgVarArg(hSO, p_stNode, &a_hPerso[0], &stArg);
    p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode, &a_hPerso[1]);
    AI_fn_vCopyVectorNow(&stArg.uParam.stVector, &AI_g_stCollideRayNormal);
    stArg.eType = AI_C_eGetSetTypeVector;
    fn_ucSetDsgVar((ubiU8)p_stNode->lParam, 0, AI_M_p_stPersoMind(a_hPerso[1]), &stArg);
    p_stNode++;
    p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode, &a_hPerso[2]);
    AI_fn_vCopyVectorNow(&stArg.uParam.stVector, &CSH_g_stObstacleNormal);
    stArg.eType = AI_C_eGetSetTypeVector;
    fn_ucSetDsgVar((ubiU8)p_stNode->lParam, 0, AI_M_p_stPersoMind(a_hPerso[2]), &stArg);
    p_stNode++;
    p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode, &a_hPerso[3]);
    hTouched = AI_g_ulCollideRayResultB;
    if (hTouched == NULL || hTouched->ulTypeOfLinkedObject != AI_C_ulSOTypeActor)
        stArg.uParam.pValue = NULL;
    else
        stArg.uParam.pValue = hTouched->hLinkedObject;
    stArg.eType = AI_C_eGetSetTypePerso;
    fn_ucSetDsgVar((ubiU8)p_stNode->lParam, 0, AI_M_p_stPersoMind(a_hPerso[3]), &stArg);
    p_stParam->uParam.lValue = AI_g_ulCollideRayResultB != NULL;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode + 1;
}

/* ---- Normale de collision du compte rendu de la mécanique ----
 * EN: ---- Collision normal from the mechanics report ---- */

#define AI_C_eFuncNormalSum 271               /* somme normée des normales des surfaces touchées
                                               * EN: normalized sum of the normals of the touched surfaces */
#define AI_C_eFuncNormalSumSlopeArg 272       /* … et pente (variable de conception) ; un argument de plus
                                               * EN: … and slope (design variable); one more argument */
#define AI_C_eFuncNormalSumSlope 273
#define AI_C_eFuncNormalOfType 274            /* normale d'un type d'obstacle (argument 1)
                                               * EN: normal of an obstacle type (argument 1) */
#define AI_C_lNoObstacleType 0xFFFF           /* type pendant une transition : aucun
                                               * EN: type during a transition: none */
#define AI_C_ulSurfaceGround 0x00000001u      /* bits de m_ulCurrSurfaceState (noms supposés)
                                               * EN: bits of m_ulCurrSurfaceState (assumed names) */
#define AI_C_ulSurfaceWall 0x00000004u
#define AI_C_ulSurfaceCeiling 0x00000010u
#define AI_C_ulSurfaceWater 0x00000040u
#define AI_C_ulSurfaceCharacter 0x00010000u
#define AI_C_xRadToDeg 57.295780181884766f

void fn_vOnAIErm_M_UpdateLastError(ubiU16 uwError, char *szMessage);

static inline ubiS32 AI_fn_bIsZeroVectorBits(const MTH3D_tdstVector *p_stV)
{
    return (R3_FloatBits(p_stV->xX) & 0x7FFFFFFFu) == 0 && (R3_FloatBits(p_stV->xY) & 0x7FFFFFFFu) == 0 &&
           (R3_FloatBits(p_stV->xZ) & 0x7FFFFFFFu) == 0;
}

static inline void AI_fn_vAddNormal(MTH3D_tdstVector *p_stSum, const DNM_tdstObstacle *p_stObstacle)
{
    p_stSum->xY = p_stSum->xY + p_stObstacle->m_stNorm.xY;
    p_stSum->xZ = p_stSum->xZ + p_stObstacle->m_stNorm.xZ;
    p_stSum->xX = p_stSum->xX + p_stObstacle->m_stNorm.xX;
}

/* Norme le vecteur s'il n'est pas nul | EN: Normalizes the vector if it is not null */
static inline void AI_fn_vNormalizeIfNotNull(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xInv;

    if (AI_fn_bIsZeroVectorBits(p_stV))
        return;
    xInv = 1.0f / (MTH_tdxReal)sqrt(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY));
    p_stV->xX = p_stV->xX * xInv;
    p_stV->xY = xInv * p_stV->xY;
    p_stV->xZ = xInv * p_stV->xZ;
}

/* 0x43fe0 — normale de collision du perso de l'ultra-opérateur, d'après le compte rendu de sa mécanique : normale
 * d'un type d'obstacle (274 : 0 obstacle, 1 sol, 2 mur, 3 perso, 4 eau, 5 plafond), ou somme normée des normales
 * des surfaces touchées (271) ; 272 et 273 rangent en plus la pente (angle avec Z, en degrés) dans une variable
 * de conception et rendent la direction de la ligne de plus grande pente
 * EN: collision normal of the ultra-operator's character, from its mechanics report: normal of an obstacle
 * type (274: 0 obstacle, 1 ground, 2 wall, 3 character, 4 water, 5 ceiling), or normalized sum of the normals
 * of the touched surfaces (271); 272 and 273 also store the slope (angle with Z, in degrees) in a design
 * variable and return the direction of the line of steepest slope */
tdstNodeInterpret *fn_p_stGetNormalCollideVector(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 tdstGetSetParam *p_stParam)
{
    static const MTH3D_tdstVector c_stUp = {0.0f, 0.0f, 1.0f};
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = NULL;   /* non initialisé dans l'original (voir AI_fn_hGetProcedurePerso)
                                           * EN: uninitialized in the original (see AI_fn_hGetProcedurePerso) */
    HIE_tdstSuperObject *hVarPerso = NULL;
    tdstGetSetParam stSlope = {0};        /* seuls la valeur et le type sont écrits dans l'original
                                           * EN: only the value and the type are written in the original */
    MTH3D_tdstVector stNormal, stUp, stCross;
    DNM_tdstReport *p_stReport;
    DNM_tdstObstacle *p_stObstacle;
    AI_tdstMind *p_stMind;
    MTH_tdxReal xSlope;
    ubiU32 ulState;
    ubiS32 lType;
    ubiU8 ucDsgVar;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    stNormal.xX = 0.0f;
    stNormal.xY = 0.0f;
    stNormal.xZ = 0.0f;
    p_stReport = fn_pstGetDNMReport(hPerso);
    if (eFuncId == AI_C_eFuncNormalOfType) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lType = p_stParam->uParam.lValue;
        if (fn_bIsTransitionInProgress())
            lType = AI_C_lNoObstacleType;
        switch (lType) {
        case 0:
            p_stObstacle = &p_stReport->m_stObstacle;
            break;
        case 1:
            p_stObstacle = &p_stReport->m_stGround;
            break;
        case 2:
            p_stObstacle = &p_stReport->m_stWall;
            break;
        case 3:
            p_stObstacle = &p_stReport->m_stCharacter;
            break;
        case 4:
            p_stObstacle = &p_stReport->m_stWater;
            break;
        case 5:
            p_stObstacle = &p_stReport->m_stCeil;
            break;
        default:
            AI_fn_vCopyVectorNow(&p_stParam->uParam.stVector, &stNormal);
            p_stParam->eType = AI_C_eGetSetTypeVector;
            return p_stNode;
        }
        AI_fn_vCopyVectorNow(&p_stParam->uParam.stVector, &p_stObstacle->m_stNorm);
        p_stParam->eType = AI_C_eGetSetTypeVector;
        return p_stNode;
    }
    if (eFuncId < AI_C_eFuncNormalSum || eFuncId > AI_C_eFuncNormalOfType) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadFunctionId, NULL);
        return p_stNode;
    }
    ulState = p_stReport->m_ulCurrSurfaceState;
    if ((ulState & AI_C_ulSurfaceCharacter) == AI_C_ulSurfaceCharacter)
        AI_fn_vAddNormal(&stNormal, &p_stReport->m_stCharacter);
    if ((ulState & AI_C_ulSurfaceGround) == AI_C_ulSurfaceGround)
        AI_fn_vAddNormal(&stNormal, &p_stReport->m_stGround);
    if ((ulState & AI_C_ulSurfaceWall) == AI_C_ulSurfaceWall)
        AI_fn_vAddNormal(&stNormal, &p_stReport->m_stWall);
    if ((ulState & AI_C_ulSurfaceWater) == AI_C_ulSurfaceWater)
        AI_fn_vAddNormal(&stNormal, &p_stReport->m_stWater);
    if ((ulState & AI_C_ulSurfaceCeiling) == AI_C_ulSurfaceCeiling)
        AI_fn_vAddNormal(&stNormal, &p_stReport->m_stCeil);
    if (ulState != 0)
        AI_fn_vAddNormal(&stNormal, &p_stReport->m_stObstacle);
    AI_fn_vNormalizeIfNotNull(&stNormal);
    if (eFuncId == AI_C_eFuncNormalSumSlopeArg || eFuncId == AI_C_eFuncNormalSumSlope) {
        AI_fn_vCopyVectorNow(&stUp, &c_stUp);
        if (eFuncId == AI_C_eFuncNormalSumSlopeArg)
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode, &hVarPerso);
        ucDsgVar = (ubiU8)p_stNode->lParam;
        p_stNode++;
        p_stMind = AI_M_p_stPersoMind(hVarPerso);
        xSlope = AI_C_xRadToDeg *
                 (MTH_tdxReal)acos(R3_FMA(stUp.xZ, stNormal.xZ, R3_FMA(stUp.xX, stNormal.xX, stUp.xY * stNormal.xY)));
        /* ligne de plus grande pente : (N × Z) × N | EN: line of steepest slope: (N × Z) × N */
        stCross.xZ = R3_FMS(stNormal.xX, stUp.xY, stNormal.xY * stUp.xX);
        stCross.xY = R3_FMS(stNormal.xZ, stUp.xX, stNormal.xX * stUp.xZ);
        stCross.xX = R3_FMS(stNormal.xY, stUp.xZ, stNormal.xZ * stUp.xY);
        stUp = stCross;
        stCross.xX = R3_FMS(stUp.xY, stNormal.xZ, stUp.xZ * stNormal.xY);
        stCross.xZ = R3_FMS(stUp.xX, stNormal.xY, stUp.xY * stNormal.xX);
        stCross.xY = R3_FMS(stUp.xZ, stNormal.xX, stUp.xX * stNormal.xZ);
        stNormal = stCross;
        AI_fn_vNormalizeIfNotNull(&stNormal);
        stSlope.uParam.xValue = xSlope;
        stSlope.eType = AI_C_eGetSetTypeReal;
        fn_ucSetDsgVar(ucDsgVar, 0, p_stMind, &stSlope);
    }
    AI_fn_vCopyVectorNow(&p_stParam->uParam.stVector, &stNormal);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU32 AI_g_ulCollideRayDone;   /* données+0x16ba68 */
MTH3D_tdstVector CSH_g_stObstacleNormal;   /* données+0x16ba78 */
#endif /* R3_NATIVE */
