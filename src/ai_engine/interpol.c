/*
 * interpol.c — calcul des trames d'animation : objets et vitesses de la trame courante (fn_vUpdateFrame…),
 * positions des canaux interpolées entre deux clés (fn_v_InterpolBetweenKeys), mélange de deux positions et
 * matrice locale du canal (fn_v_MergePositions), animations secondaires (fondu sur 4 trames) et animations
 * intermédiaires (transition lissée d'une trame d'une animation vers une trame d'une autre).
 *
 * EN: interpol.c — computation of animation frames: objects and velocities of the current frame (fn_vUpdateFrame…),
 * channel positions interpolated between two keys (fn_v_InterpolBetweenKeys), blend of two positions and
 * local matrix of the channel (fn_v_MergePositions), secondary animations (fade over 4 frames) and intermediate
 * animations (smoothed transition from a frame of one animation to a frame of another).
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"

#define C_uwA3dNoIndex 0xFFFFu
#define C_xA3dEpsilon 0.005f                  /* tolérance des tests d'échelle et de quaternion identité
                                               * EN: tolerance of the identity scale and quaternion tests */
#define C_xA3dCurveScale 0x1p-13f             /* tdstA3dKeyFrame.wCurve : courbure en 1/8192
                                               * EN: tdstA3dKeyFrame.wCurve: curvature in 1/8192 */
#define C_uwA3dKeyInterAnimFlags 0x0380       /* drapeaux des copies de clés d'une animation intermédiaire
                                                 (dernière clé, bouclage, 0x100 : supposé)
                                                 EN: flags of the key copies of an intermediate animation
                                                 (last key, looping, 0x100: assumed) */
#define C_lInterAnimMaxMorphs 64              /* tâches de morphing d'une animation intermédiaire
                                               * EN: morphing tasks of an intermediate animation */
#define C_ucNoObjectType 2                    /* tdstElement3d.ucObjectType d'un canal sans objet
                                               * EN: tdstElement3d.ucObjectType of a channel without an object */
#define C_ucNoObjectParam 255

extern MTH_tdxReal A3D_g_a4_xIdentityQuaternion[4];
extern MTH3D_tdstVector A3D_g_stInterAnimLinearSpeed;
extern ubiU8 AI_g_bChangeActionFlag;

ACP_tdxBool PLA_bCheckDistForInterpol(HIE_tdstSuperObject *hSO);
ACP_tdxBool GAM_fn_bIsEngineInFixMode(void);
void GAM_fn_vSetEngineInFixMode(void);
void GAM_fn_vSetEngineInLevelMode(void);
void GAM_fn_vPopAllocMode(void);
tdstState *fn_h_TmpStateAlloc(void);

/* Matrice locale du super-objet animé par le canal | EN: Local matrix of the superobject animated by the channel */
#define M_p_stChannelMatrix(p_stAChannel) ((MAT_tdstTransformation *)(p_stAChannel)->hSuperObject->hLocalMatrix)

/* Drapeau passé à fn_v_MergePositions / fn_v_InterpolBetweenKeys d'après l'objet du canal.
 * sic : (ubiU8)(uwFlags & 0x800) vaut toujours 0 (le bit 0x800 n'est pas dans l'octet bas) ; sans doute voulu
 * « (uwFlags & 0x800) != 0 ». fn_v_MergePositions retire donc toujours la translation de base du canal.
 * EN: Flag passed to fn_v_MergePositions / fn_v_InterpolBetweenKeys according to the channel's object.
 * sic: (ubiU8)(uwFlags & 0x800) is always 0 (bit 0x800 is not in the low byte); probably intended
 * "(uwFlags & 0x800) != 0". fn_v_MergePositions therefore always removes the channel's base translation. */
static ubiU8 fn_ucNTTOFlag(ubiU16 uwNTTO)
{
    ubiU16 uwFlags = A3D_g_p_stNTTO[uwNTTO].uwFlags;

    return uwFlags != C_uwA3dNoIndex ? (ubiU8)(uwFlags & C_uwA3dNTTOFlag800) : 0;
}

/* Clé en vigueur du canal à la trame uwFrame ; la dernière clé d'un canal qui boucle est remplacée par la
 * première
 * EN: Key of the channel in effect at frame uwFrame; the last key of a looping channel is replaced by the
 * first */
static tdstA3dKeyFrame *fn_p_stGetKeyOrFirstIfLoop(tdstA3dChannel *p_stChannel, ubiU16 uwFrame)
{
    tdstA3dKeyFrame *p_stKey = &A3D_g_p_stKeyFrames[A3D_g_p_ulChannelKeyFrames[p_stChannel->ulFirstKeyFrame + uwFrame]];

    if ((p_stKey->uwFlags & C_uwA3dKeyLast) && (p_stKey->uwFlags & C_uwA3dKeyLoop))
        return &A3D_g_p_stKeyFrames[A3D_g_p_ulChannelKeyFrames[p_stChannel->ulFirstKeyFrame]];
    return p_stKey;
}

/* Clé en vigueur à la trame uwFrame (*p_p_stKey), clé suivante (*p_p_stNext) et avancement de xFrame entre les
 * deux, corrigé par la courbure (commun à fn_vUpdateFrameMatrix et fn_vUpdateFrameMatrixForSubAnim)
 * EN: Key in effect at frame uwFrame (*p_p_stKey), next key (*p_p_stNext) and progress of xFrame between the
 * two, corrected by the curvature (common to fn_vUpdateFrameMatrix and fn_vUpdateFrameMatrixForSubAnim) */
static MTH_tdxReal fn_xGetKeysAndRatio(tdstA3dChannel *p_stChannel, tdstA3dGeneral *p_stGeneral, ubiU16 uwFrame,
                                       MTH_tdxReal xFrame, tdstA3dKeyFrame **p_p_stKey, tdstA3dKeyFrame **p_p_stNext)
{
    tdstA3dKeyFrame *p_stKey =
        &A3D_g_p_stKeyFrames[A3D_g_p_ulChannelKeyFrames[p_stChannel->ulFirstKeyFrame + uwFrame]];
    tdstA3dKeyFrame *p_stNext;
    MTH_tdxReal xT;

    if (p_stKey->uwFlags & C_uwA3dKeyLast) {
        if (p_stKey->uwFlags & C_uwA3dKeyLoop) {
            /* dernière clé d'un canal qui boucle : vers la première, un tour plus loin
             * EN: last key of a looping channel: toward the first, one cycle further */
            p_stNext = &A3D_g_p_stKeyFrames[A3D_g_p_ulChannelKeyFrames[p_stChannel->ulFirstKeyFrame]];
            xT = (xFrame - (MTH_tdxReal)p_stKey->uwFrame) /
                 (MTH_tdxReal)(ubiS32)(p_stGeneral->uwNbFramesInLoop + p_stNext->uwFrame - p_stKey->uwFrame);
        } else {
            xT = 0.0f;
            p_stNext = p_stKey;
        }
    } else {
        p_stNext = p_stKey + 1;
        if (p_stNext->uwFrame != p_stKey->uwFrame)
            xT = (xFrame - (MTH_tdxReal)p_stKey->uwFrame) /
                 (MTH_tdxReal)(ubiS32)(p_stNext->uwFrame - p_stKey->uwFrame);
        else
            xT = 0.0f;
    }
    /* courbure : celle de la clé suivante, appliquée si la clé courante en a une
     * EN: curvature: that of the next key, applied if the current key has one */
    if (p_stKey->wCurve != 0 && xT != 0.0f) {
        MTH_tdxReal xCurve = C_xA3dCurveScale * (MTH_tdxReal)p_stNext->wCurve;

        xT = xT * (R3_FMA(xT, xCurve, 1.0f) - xCurve);
    }
    *p_p_stKey = p_stKey;
    *p_p_stNext = p_stNext;
    return xT;
}

/* ---- Interpolation ---- */

/* 0x18a600 — interpolation sphérique de deux quaternions (linéaire quand ils sont presque confondus)
 * EN: spherical interpolation of two quaternions (linear when they almost coincide) */
void fn_v_QuatSlerp(MTH_tdxReal *p_xDst, MTH_tdxReal *p_xQ1, MTH_tdxReal *p_xQ2, MTH_tdxReal xT)
{
    MTH_tdxReal xCos = R3_FMA(p_xQ1[3], p_xQ2[3],
                              R3_FMA(p_xQ1[2], p_xQ2[2], R3_FMA(p_xQ1[0], p_xQ2[0], p_xQ1[1] * p_xQ2[1])));
    MTH_tdxReal xSign, xScale1, xScale2;

    if (xCos < 0.0f) {
        xCos = -xCos;
        xSign = -1.0f;
    } else {
        xSign = 1.0f;
    }
    if (xCos < 0.999f) {
        MTH_tdxReal xOmega = (MTH_tdxReal)acos(xCos);
        MTH_tdxReal xSin = (MTH_tdxReal)sin(xOmega);

        if (xSin != 0.0f) {
            MTH_tdxReal xInvSin = 1.0f / xSin;
            MTH_tdxReal xTOmega = xT * xOmega;

            xScale1 = xInvSin * (MTH_tdxReal)sin(xOmega - xTOmega);
            xScale2 = xInvSin * (MTH_tdxReal)sin(xTOmega);
        } else {
            xScale2 = xT;
            xScale1 = 1.0f - xT;
        }
    } else {
        xScale2 = xT;
        xScale1 = 1.0f - xT;
    }
    xScale2 = xScale2 * xSign;
    p_xDst[0] = R3_FMA(xScale1, p_xQ1[0], xScale2 * p_xQ2[0]);
    p_xDst[1] = R3_FMA(xScale1, p_xQ1[1], xScale2 * p_xQ2[1]);
    p_xDst[2] = R3_FMA(xScale1, p_xQ1[2], xScale2 * p_xQ2[2]);
    p_xDst[3] = R3_FMA(xScale1, p_xQ1[3], xScale2 * p_xQ2[3]);
}

/* 0x18d970 — position du canal à l'avancement xT entre la clé p_stKey et la clé p_stNext : orientation, échelle
 * et son repère, translation (plus la translation de base du canal). uwUnused n'est pas lu.
 * EN: position of the channel at progress xT between key p_stKey and key p_stNext: orientation, scale
 * and its frame, translation (plus the channel's base translation). uwUnused is not read. */
void fn_v_InterpolBetweenKeys(tdstA3dKeyFrame *p_stKey, tdstA3dKeyFrame *p_stNext, tdstA3dChannel *p_stChannel,
                              tdstInterpolatedPosition *p_stPos, ubiU16 uwUnused, MTH_tdxReal xT)
{
    MTH_tdxReal a4_xQuat1[4], a4_xQuat2[4];
    MTH3D_tdstVector *p_stA, *p_stB, *p_stBase;
    MTH_tdxReal xX, xY, xZ;

    /* orientation */
    if (xT == 0.0f || p_stKey->uwQuaternion == p_stNext->uwQuaternion || (p_stKey->uwFlags & C_uwA3dKeyNoInterpol)) {
        if (p_stKey->uwFlags & C_uwA3dKeyIdentityQuat)
            R3_MemMove(p_stPos->a4_xQuaternion, A3D_g_a4_xIdentityQuaternion, sizeof(a4_xQuat1));
        else
            fn_v_ExpandQuat(p_stPos->a4_xQuaternion, A3D_g_p_stQuaternions[p_stKey->uwQuaternion].a_wValues);
    } else {
        fn_v_ExpandQuat(a4_xQuat1, A3D_g_p_stQuaternions[p_stKey->uwQuaternion].a_wValues);
        fn_v_ExpandQuat(a4_xQuat2, A3D_g_p_stQuaternions[p_stNext->uwQuaternion].a_wValues);
        fn_v_QuatSlerp(p_stPos->a4_xQuaternion, a4_xQuat1, a4_xQuat2, xT);
    }

    /* échelle et son repère | EN: scale and its frame */
    if (xT == 0.0f && (p_stKey->uwFlags & C_uwA3dKeyScaleOnly) && (p_stKey->uwFlags & C_uwA3dKeyNoInterpol)) {
        /* l'original reteste C_uwA3dKeyScaleOnly ici (toujours vrai) : sa branche « repère de la clé » est
         * morte
         * EN: the original retests C_uwA3dKeyScaleOnly here (always true): its "key frame" branch is
         * dead */
        R3_MemMove(p_stPos->a4_xScaleQuaternion, A3D_g_a4_xIdentityQuaternion, sizeof(a4_xQuat1));
        R3_MemMove(&p_stPos->stScale, &A3D_g_p_stVectors[p_stKey->uwScale], sizeof(MTH3D_tdstVector));
    } else {
        p_stA = &A3D_g_p_stVectors[p_stKey->uwScale];
        p_stB = &A3D_g_p_stVectors[p_stNext->uwScale];
        xX = R3_FMA(xT, p_stB->xX - p_stA->xX, p_stA->xX);
        xY = R3_FMA(xT, p_stB->xY - p_stA->xY, p_stA->xY);
        xZ = R3_FMA(xT, p_stB->xZ - p_stA->xZ, p_stA->xZ);
        p_stPos->stScale.xX = xX;
        p_stPos->stScale.xY = xY;
        p_stPos->stScale.xZ = xZ;
        if (xT == 0.0f || (p_stKey->uwFlags & C_uwA3dKeyScaleQuatNoInterpol)) {
            if (p_stKey->uwFlags & C_uwA3dKeyIdentityScaleQuat)
                R3_MemMove(p_stPos->a4_xScaleQuaternion, A3D_g_a4_xIdentityQuaternion, sizeof(a4_xQuat1));
            else
                fn_v_ExpandQuat(p_stPos->a4_xScaleQuaternion,
                                A3D_g_p_stQuaternions[p_stKey->uwScaleQuaternion].a_wValues);
        } else {
            fn_v_ExpandQuat(a4_xQuat1, A3D_g_p_stQuaternions[p_stKey->uwScaleQuaternion].a_wValues);
            fn_v_ExpandQuat(a4_xQuat2, A3D_g_p_stQuaternions[p_stNext->uwScaleQuaternion].a_wValues);
            fn_v_QuatSlerp(p_stPos->a4_xScaleQuaternion, a4_xQuat1, a4_xQuat2, xT);
        }
    }

    /* translation, plus la translation de base du canal | EN: translation, plus the channel's base translation */
    if (xT == 0.0f || p_stKey->uwTranslation == p_stNext->uwTranslation ||
        (p_stKey->uwFlags & C_uwA3dKeyNoInterpol)) {
        R3_MemMove(&p_stPos->stTranslation, &A3D_g_p_stVectors[p_stKey->uwTranslation], sizeof(MTH3D_tdstVector));
        xX = p_stPos->stTranslation.xX;
        xY = p_stPos->stTranslation.xY;
        xZ = p_stPos->stTranslation.xZ;
    } else {
        p_stA = &A3D_g_p_stVectors[p_stKey->uwTranslation];
        p_stB = &A3D_g_p_stVectors[p_stNext->uwTranslation];
        xX = R3_FMA(xT, p_stB->xX - p_stA->xX, p_stA->xX);
        xY = R3_FMA(xT, p_stB->xY - p_stA->xY, p_stA->xY);
        xZ = R3_FMA(xT, p_stB->xZ - p_stA->xZ, p_stA->xZ);
        p_stPos->stTranslation.xX = xX;
        p_stPos->stTranslation.xY = xY;
        p_stPos->stTranslation.xZ = xZ;
    }
    p_stBase = &A3D_g_p_stVectors[p_stChannel->uwTranslation];
    {
        MTH_tdxReal xBaseX = p_stBase->xX, xBaseY = p_stBase->xY, xBaseZ = p_stBase->xZ;

        p_stPos->stTranslation.xX = xX + xBaseX;
        p_stPos->stTranslation.xY = xY + xBaseY;
        p_stPos->stTranslation.xZ = xZ + xBaseZ;
    }
}

/* ---- Matrice locale d'un canal ---- | EN: ---- Local matrix of a channel ---- */

static ACP_tdxBool fn_bIsNear(MTH_tdxReal xValue, MTH_tdxReal xRef)
{
    return __builtin_fabsf(xValue - xRef) < C_xA3dEpsilon;
}

static ACP_tdxBool fn_bIsZero(MTH_tdxReal xValue)
{
    return __builtin_fabsf(xValue) < C_xA3dEpsilon;
}

static ACP_tdxBool fn_bIsIdentityQuat(MTH_tdxReal *a4_xQuat)
{
    return fn_bIsZero(a4_xQuat[0]) && fn_bIsZero(a4_xQuat[1]) && fn_bIsZero(a4_xQuat[2]) &&
           fn_bIsNear(a4_xQuat[3], 1.0f);
}

/* Applique l'échelle d'une seule position : rien si elle vaut 1, zoom si elle est uniforme, échelle simple si
 * son repère est l'identité, sinon composition avec une échelle quelconque
 * EN: Applies the scale of a single position: nothing if it is 1, zoom if it is uniform, simple scale if
 * its frame is the identity, otherwise composition with an arbitrary scale */
static void fn_vApplyOneScale(tdstAChannel *p_stAChannel, MTH3D_tdstVector *p_stScale, MTH_tdxReal *a4_xScaleQuat)
{
    MAT_tdstTransformation stScale;

    if (fn_bIsNear(p_stScale->xX, 1.0f) && fn_bIsNear(p_stScale->xY, 1.0f) && fn_bIsNear(p_stScale->xZ, 1.0f))
        return;
    if (fn_bIsNear(p_stScale->xX, p_stScale->xY) && fn_bIsNear(p_stScale->xX, p_stScale->xZ)) {
        MAT_fn_vZoom(M_p_stChannelMatrix(p_stAChannel), p_stScale->xX);
        return;
    }
    if (fn_bIsIdentityQuat(a4_xScaleQuat)) {
        MAT_fn_vSetScale(M_p_stChannelMatrix(p_stAChannel), p_stScale);
        return;
    }
    MAT_fn_vInitTransformationWithNonDiagonalScale(&stScale, p_stScale, a4_xScaleQuat);
    MAT_fn_vCompose(M_p_stChannelMatrix(p_stAChannel), M_p_stChannelMatrix(p_stAChannel), &stScale);
}

/* 0x18af40 — matrice locale du canal d'après ses positions interpolées (une seule, ou deux mélangées selon leurs
 * poids) ; sauf avec ucKeepBase, la translation de base de l'animation (tournée) est retirée
 * EN: local matrix of the channel from its interpolated positions (a single one, or two blended according to their
 * weights); except with ucKeepBase, the base translation of the animation (rotated) is removed */
void fn_v_MergePositions(tdstA3dChannel *p_stChannel, tdstAChannel *p_stAChannel, ubiU8 ucKeepBase)
{
    tdstInterpolatedPosition *a_stPos = M_a_stInterpolatedPositions(p_stAChannel);
    MTH_tdxReal a4_xQuat[4];
    MTH3D_tdstVector stVector, stBase, stOffset;
    MAT_tdstTransformation stScale;
    MAT_tdstTransformation *p_stMatrix;
    ubiU8 ucI;

    /* orientation */
    if (p_stAChannel->ucNbInterpolatedPositions == 1) {
        MAT_fn_vInitTransformationWithNormQuaternion(M_p_stChannelMatrix(p_stAChannel), a_stPos[0].a4_xQuaternion);
    } else if (a_stPos[0].xWeight == 0.0f) {
        MAT_fn_vInitTransformationWithNormQuaternion(M_p_stChannelMatrix(p_stAChannel), a_stPos[1].a4_xQuaternion);
    } else {
        fn_v_QuatSlerp(a4_xQuat, a_stPos[0].a4_xQuaternion, a_stPos[1].a4_xQuaternion, a_stPos[1].xWeight);
        MAT_fn_vInitTransformationWithNormQuaternion(M_p_stChannelMatrix(p_stAChannel), a4_xQuat);
    }

    /* échelle | EN: scale */
    if (p_stAChannel->ucNbInterpolatedPositions == 1) {
        fn_vApplyOneScale(p_stAChannel, &a_stPos[0].stScale, a_stPos[0].a4_xScaleQuaternion);
    } else if (a_stPos[0].xWeight == 0.0f) {
        fn_vApplyOneScale(p_stAChannel, &a_stPos[1].stScale, a_stPos[1].a4_xScaleQuaternion);
    } else {
        MTH_tdxReal xW0 = a_stPos[0].xWeight, xW1 = a_stPos[1].xWeight;

        stVector.xX = R3_FMA(a_stPos[0].stScale.xX, xW0, a_stPos[1].stScale.xX * xW1);
        stVector.xY = R3_FMA(a_stPos[0].stScale.xY, xW0, a_stPos[1].stScale.xY * xW1);
        stVector.xZ = R3_FMA(a_stPos[0].stScale.xZ, xW0, a_stPos[1].stScale.xZ * xW1);
        if (!(fn_bIsNear(stVector.xX, 1.0f) && fn_bIsNear(stVector.xY, 1.0f) && fn_bIsNear(stVector.xZ, 1.0f))) {
            if (fn_bIsNear(stVector.xX, stVector.xY) && fn_bIsNear(stVector.xX, stVector.xZ)) {
                MAT_fn_vZoom(M_p_stChannelMatrix(p_stAChannel), stVector.xX);
            } else if (fn_bIsIdentityQuat(a_stPos[1].a4_xScaleQuaternion) &&
                       fn_bIsIdentityQuat(a_stPos[0].a4_xScaleQuaternion)) {
                MAT_fn_vSetScale(M_p_stChannelMatrix(p_stAChannel), &stVector);
            } else {
                fn_v_QuatSlerp(a4_xQuat, a_stPos[0].a4_xScaleQuaternion, a_stPos[1].a4_xScaleQuaternion,
                               a_stPos[1].xWeight);
                MAT_fn_vInitTransformationWithNonDiagonalScale(&stScale, &stVector, a4_xQuat);
                MAT_fn_vCompose(M_p_stChannelMatrix(p_stAChannel), M_p_stChannelMatrix(p_stAChannel), &stScale);
            }
        }
    }

    /* translation : somme des translations pondérées (poids positifs)
     * EN: translation: sum of the weighted translations (positive weights) */
    memset(&stVector, 0, sizeof(stVector));
    for (ucI = 0; ucI < p_stAChannel->ucNbInterpolatedPositions; ucI++) {
        MTH_tdxReal xWeight = a_stPos[ucI].xWeight;

        if (xWeight > 0.0f) {
            stVector.xX = R3_FMA(a_stPos[ucI].stTranslation.xX, xWeight, stVector.xX);
            stVector.xY = R3_FMA(a_stPos[ucI].stTranslation.xY, xWeight, stVector.xY);
            stVector.xZ = R3_FMA(a_stPos[ucI].stTranslation.xZ, xWeight, stVector.xZ);
        }
    }
    if (ucKeepBase == 0) {
        MAT_fn_vApplyOnVector(&stBase, M_p_stChannelMatrix(p_stAChannel),
                              &A3D_g_p_stVectors[p_stChannel->uwTranslation]);
        stOffset.xX = stVector.xX - stBase.xX;
        stOffset.xY = stVector.xY - stBase.xY;
        stOffset.xZ = stVector.xZ - stBase.xZ;
        stVector = stOffset;
    }
    p_stMatrix = M_p_stChannelMatrix(p_stAChannel);
    if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
        p_stMatrix->eType = MAT_C_ucTranslation;
    p_stMatrix->stTransformMatrix.stCol_3.xX = stVector.xX;
    p_stMatrix->stTransformMatrix.stCol_3.xY = stVector.xY;
    p_stMatrix->stTransformMatrix.stCol_3.xZ = stVector.xZ;
    p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
}

/* Matrices locales des canaux de la trame uwFrame de la table A3D p_stGeneral (canaux libres seulement)
 * EN: Local matrices of the channels of frame uwFrame of A3D table p_stGeneral (free channels only) */
static void fn_vMergeAllChannels(HIE_tdstSuperObject *hSO, tdstA3dGeneral *p_stGeneral, ubiU16 uwFrame)
{
    tdstAChannel *a_stAChannels = M_hEngineObject(hSO)->h_3dData->hArrayOfChannels;
    tdstA3dChannel *p_stChannel = &A3D_g_p_stChannels[p_stGeneral->uwFirstChannel];
    ubiU16 uwOffset = A3D_g_p_stFrames[p_stGeneral->uwFirstFrame + uwFrame].uwNTTOOffset;
    ubiU16 uwI;

    for (uwI = 0; uwI < p_stGeneral->uwNbChannels; uwI++, p_stChannel++) {
        tdstAChannel *p_stAChannel;

        if (p_stChannel->uwChannelId == C_uwA3dNoIndex)
            continue;
        p_stAChannel = &a_stAChannels[p_stChannel->uwChannelId];
        if (p_stAChannel->bControlled != 0 || p_stAChannel->bLipControlled != 0)
            continue;
        fn_v_MergePositions(p_stChannel, p_stAChannel,
                            fn_ucNTTOFlag(A3D_g_p_uwChannelNTTO[p_stChannel->uwFirstNTTO + uwOffset]));
    }
}

/* 0x18abf0 — matrices locales des canaux pendant une animation intermédiaire (trame de départ ; xFrame n'est pas
 * lu)
 * EN: local matrices of the channels during an intermediate animation (start frame; xFrame is not
 * read) */
void fn_vComputeFinalFrameMatrixForInterAnim(HIE_tdstSuperObject *hSO, tdstAnim3d *p_stAnim, MTH_tdxReal xFrame)
{
    tdstA3dTransition *p_stTransition;
    tdstA3dGeneral *p_stGeneral;

    (void)xFrame;
    p_stTransition = fn_p_GetA3dGENERALForTransitions(p_stAnim->uwA3dIndex);
    p_stGeneral = fn_p_GetA3dGENERAL(p_stTransition->uwA3dIndexFrom, p_stTransition->uwFrameInPrevAnim);
    fn_p_GetA3dGENERAL(p_stTransition->uwA3dIndexTo, p_stTransition->uwFrameInNextAnim); /* résultat non lu
                                                                                          * EN: result not read */
    fn_vMergeAllChannels(hSO, p_stGeneral, p_stTransition->uwFrameInPrevAnim);
}

/* 0x18ad90 — matrices locales des canaux à la trame xFrame | EN: local matrices of the channels at frame xFrame */
void fn_vComputeFinalFrameMatrix(HIE_tdstSuperObject *hSO, tdstAnim3d *p_stAnim, MTH_tdxReal xFrame)
{
    ubiU16 uwFrame = (ubiU16)R3_FloatToS32(xFrame);

    if (uwFrame >= p_stAnim->uwNumberOfFrames)
        return;
    if (p_stAnim->bIsInterAnim) {
        fn_vComputeFinalFrameMatrixForInterAnim(hSO, p_stAnim, xFrame);
        return;
    }
    fn_vMergeAllChannels(hSO, fn_p_GetA3dGENERAL(p_stAnim->uwA3dIndex, 0), uwFrame);
}

/* ---- Trame courante (objets, vitesses, hiérarchie) ----
 * EN: ---- Current frame (objects, velocities, hierarchy) ---- */

/* Élément 3D du canal p_stChannel : objet de la trame (décalage uwOffset), type et paramètre
 * EN: 3D element of channel p_stChannel: object of the frame (offset uwOffset), type and parameter */
static void fn_vSetElement3d(tdstElement3d *p_stElt, tdstA3dChannel *p_stChannel, ubiU16 uwOffset, ubiU8 ucParam)
{
    ubiU16 *p_uwNTTO = &A3D_g_p_uwChannelNTTO[p_stChannel->uwFirstNTTO + uwOffset];

    if (*p_uwNTTO != C_uwA3dNoIndex) {
        p_stElt->uwObjectAndFlag = (ubiU16)((p_stElt->uwObjectAndFlag & 1) |
                                            ((A3D_g_p_stNTTO[*p_uwNTTO].uwObjectIndex << 1) & 0xFFFE));
        p_stElt->ucMorphChannel = (ubiU8)p_stChannel->uwChannelId;
        p_stElt->uwObjectAndFlag |= 1;
        p_stElt->ucObjectType = (ubiU8)A3D_g_p_stNTTO[*p_uwNTTO].uwFlags;
        p_stElt->ucObjectByte4 = A3D_g_p_stNTTO[*p_uwNTTO].ucByte4;
        p_stElt->ucSubAnimParam = ucParam;
    } else {
        p_stElt->uwObjectAndFlag = (ubiU16)((p_stElt->uwObjectAndFlag & 1) | 0xFFFE);
        p_stElt->ucMorphChannel = (ubiU8)p_stChannel->uwChannelId;
        p_stElt->uwObjectAndFlag |= 1;
        p_stElt->ucObjectType = C_ucNoObjectType;
        p_stElt->ucObjectByte4 = 0;
        p_stElt->ucSubAnimParam = C_ucNoObjectParam;
    }
}

/* Vitesse linéaire, hiérarchie, déformations et éléments 3D de la trame p_stFrame (fin commune de fn_vUpdateFrame
 * et fn_vUpdateFrameForInterAnim)
 * EN: Linear velocity, hierarchy, deformations and 3D elements of frame p_stFrame (common end of fn_vUpdateFrame
 * and fn_vUpdateFrameForInterAnim) */
static void fn_vSetFrameData(tdstFrame3d *p_stFrame3d, tdstA3dFrame *p_stFrame, tdstA3dGeneral *p_stGeneral,
                             ubiU16 uwNoSpeed)
{
    tdstA3dChannel *p_stChannel = &A3D_g_p_stChannels[p_stGeneral->uwFirstChannel];
    ubiU16 uwOffset = p_stFrame->uwNTTOOffset;
    tdstElement3d *p_stElt;
    ubiU16 uwI;

    if (p_stFrame->uwLinearSpeed == C_uwA3dNoIndex || uwNoSpeed != 0)
        p_stFrame3d->p_stLinearSpeedVector = NULL;
    else
        p_stFrame3d->p_stLinearSpeedVector = &A3D_g_p_stVectors[p_stFrame->uwLinearSpeed];
    if (p_stFrame->uwNbHierarchies != 0)
        p_stFrame3d->p_stHierarchies = &A3D_g_p_stHierarchies[p_stFrame->uwFirstHierarchy];
    else
        p_stFrame3d->p_stHierarchies = NULL;
    p_stFrame3d->ulNbHierarchies = p_stFrame->uwNbHierarchies;
    p_stFrame3d->ulNbDeformations = p_stFrame->uwNbDeformations;
    if (p_stFrame->uwNbDeformations != 0)
        p_stFrame3d->p_stDeformations = &A3D_g_p_stDeformations[p_stFrame->uwFirstDeformation];
    else
        p_stFrame3d->p_stDeformations = NULL;

    p_stElt = p_stFrame3d->p_stArrayOfElts3d;
    for (uwI = 0; uwI < p_stGeneral->uwNbChannels; uwI++, p_stChannel++, p_stElt++)
        fn_vSetElement3d(p_stElt, p_stChannel, uwOffset, 0);
}

/* Matrice de vitesse angulaire de la trame (allouée à la demande, libérée si la trame n'en a pas)
 * EN: Angular velocity matrix of the frame (allocated on demand, freed if the frame has none) */
static void fn_vSetAngularSpeed(tdstFrame3d *p_stFrame3d, tdstA3dFrame *p_stFrame, ubiU16 uwNoSpeed)
{
    MTH_tdxReal a4_xQuat[4];

    if (p_stFrame->uwAngularSpeed == C_uwA3dNoIndex || uwNoSpeed != 0) {
        if (p_stFrame3d->p_stAngularSpeedMatrix != NULL)
            HMU_fn_vFree((void **)&p_stFrame3d->p_stAngularSpeedMatrix, 1);
        p_stFrame3d->p_stAngularSpeedMatrix = NULL;
    } else {
        if (p_stFrame3d->p_stAngularSpeedMatrix == NULL)
            p_stFrame3d->p_stAngularSpeedMatrix = HMU_fn_p_vMalloc(sizeof(MTH3D_tdstMatrix), 1);
        fn_v_ExpandQuat(a4_xQuat, A3D_g_p_stQuaternions[p_stFrame->uwAngularSpeed].a_wValues);
        fn_v_QuatToMatrix(p_stFrame3d->p_stAngularSpeedMatrix, a4_xQuat);
    }
}

/* 0x18caf0 — trame courante d'une animation intermédiaire : celle de départ de la transition
 * EN: current frame of an intermediate animation: the start one of the transition */
void fn_vUpdateFrameForInterAnim(void *hSO, tdstFrame3d *p_stFrame3d, tdstAnim3d *p_stAnim, ubiU16 uwFrame)
{
    tdstA3dTransition *p_stTransition;
    tdstA3dGeneral *p_stGeneral;
    tdstA3dFrame *p_stFrame;

    (void)hSO;
    if (uwFrame >= p_stAnim->uwNumberOfFrames)
        return;
    if (p_stFrame3d->p_stAnim == p_stAnim && p_stFrame3d->uwFrameNumber == uwFrame)
        return;
    p_stFrame3d->p_stAnim = p_stAnim;
    p_stFrame3d->uwFrameNumber = uwFrame;
    p_stFrame3d->ucMatrixUpdated = 0;
    p_stTransition = fn_p_GetA3dGENERALForTransitions(p_stAnim->uwA3dIndex);
    p_stGeneral = fn_p_GetA3dGENERAL(p_stTransition->uwA3dIndexFrom, p_stTransition->uwFrameInPrevAnim);
    p_stFrame = &A3D_g_p_stFrames[p_stGeneral->uwFirstFrame + p_stTransition->uwFrameInPrevAnim];
    fn_vSetAngularSpeed(p_stFrame3d, p_stFrame, p_stTransition->uwNoSpeed);
    fn_vSetFrameData(p_stFrame3d, p_stFrame, p_stGeneral, p_stTransition->uwNoSpeed);
}

/* 0x18d5e0 — trame courante uwFrame de l'animation : vitesses, hiérarchie, déformations, objets des canaux
 * EN: current frame uwFrame of the animation: velocities, hierarchy, deformations, channel objects */
void fn_vUpdateFrame(void *hSO, tdstFrame3d *p_stFrame3d, tdstAnim3d *p_stAnim, ubiU16 uwFrame)
{
    tdstA3dGeneral *p_stGeneral;
    tdstA3dFrame *p_stFrame;

    if (p_stAnim->bIsInterAnim) {
        fn_vUpdateFrameForInterAnim(hSO, p_stFrame3d, p_stAnim, uwFrame);
        return;
    }
    if (uwFrame >= p_stAnim->uwNumberOfFrames)
        return;
    if (p_stFrame3d->p_stAnim == p_stAnim && p_stFrame3d->uwFrameNumber == uwFrame)
        return;
    p_stFrame3d->p_stAnim = p_stAnim;
    p_stFrame3d->uwFrameNumber = uwFrame;
    p_stFrame3d->ucMatrixUpdated = 0;
    p_stGeneral = fn_p_GetA3dGENERAL(p_stAnim->uwA3dIndex, uwFrame);
    p_stFrame = &A3D_g_p_stFrames[p_stGeneral->uwFirstFrame + (ubiU16)(uwFrame - p_stGeneral->uwStartFrame)];
    fn_vPushAllocModeAccordingToObject(hSO);
    fn_vSetAngularSpeed(p_stFrame3d, p_stFrame, 0);
    GAM_fn_vPopAllocMode();
    fn_vSetFrameData(p_stFrame3d, p_stFrame, p_stGeneral, 0);
}

/* 0x18bd00 — objets des canaux d'une animation secondaire : chaque canal de la trame met à jour l'élément 3D du
 * perso qui porte le même numéro de canal (paramètre ucParam)
 * EN: channel objects of a secondary animation: each channel of the frame updates the 3D element of the
 * character that has the same channel number (parameter ucParam) */
void fn_vUpdateFrameForSubAnim(void *hSO, tdstFrame3d *p_stFrame3d, tdstAnim3d *p_stAnim, ubiU16 uwFrame,
                               ubiU8 ucParam)
{
    tdstA3dGeneral *p_stGeneral = fn_p_GetA3dGENERAL(p_stAnim->uwA3dIndex, uwFrame);
    ubiU16 uwOffset = A3D_g_p_stFrames[p_stGeneral->uwFirstFrame + uwFrame].uwNTTOOffset;
    tdstA3dChannel *p_stChannel = &A3D_g_p_stChannels[p_stGeneral->uwFirstChannel];
    ubiU16 uwI, uwJ;

    (void)hSO;
    for (uwI = 0; uwI < p_stGeneral->uwNbChannels; uwI++, p_stChannel++) {
        tdstElement3d *a_stElts = p_stFrame3d->p_stArrayOfElts3d;
        ubiS32 lNbElts = p_stFrame3d->p_stAnim->ucNumberOfChannels;

        for (uwJ = 0; (ubiS32)uwJ < lNbElts; uwJ++) {
            if (p_stChannel->uwChannelId == a_stElts[uwJ].ucMorphChannel) {
                fn_vSetElement3d(&a_stElts[uwJ], p_stChannel, uwOffset, ucParam);
                break;
            }
        }
    }
}

/* ---- Positions interpolées des canaux ---- | EN: ---- Interpolated channel positions ---- */

/* 0x18d260 — positions des canaux libres à la trame xFrame, interpolées entre les clés (sans interpolation si le
 * perso est loin des caméras) ; une seule position par canal
 * EN: positions of the free channels at frame xFrame, interpolated between the keys (without interpolation if the
 * character is far from the cameras); a single position per channel */
void fn_vUpdateFrameMatrix(void *hSO, tdstFrame3d *p_stFrame3d, tdstAnim3d *p_stAnim, MTH_tdxReal xFrame,
                           ubiU8 ucForce, tdstAChannel *a_stAChannels)
{
    tdstA3dGeneral *p_stGeneral;
    tdstA3dChannel *p_stChannel;
    ubiU16 uwFrame, uwOffset, uwI;
    ubiS32 lFrame;
    MTH_tdxReal xInterpol;

    if (p_stAnim->bIsInterAnim) {
        fn_vUpdateFrameMatrixForInterAnim(hSO, p_stFrame3d, p_stAnim, xFrame, ucForce, a_stAChannels);
        return;
    }
    lFrame = R3_FloatToS32(xFrame);
    p_stFrame3d->ucMatrixUpdated = 1;
    p_stGeneral = fn_p_GetA3dGENERAL(p_stAnim->uwA3dIndex, (ubiU32)lFrame);
    uwFrame = (ubiU16)((ubiU16)lFrame - p_stGeneral->uwStartFrame);
    if (uwFrame >= p_stAnim->uwNumberOfFrames)
        return;
    uwOffset = A3D_g_p_stFrames[p_stGeneral->uwFirstFrame + uwFrame].uwNTTOOffset;
    p_stChannel = &A3D_g_p_stChannels[p_stGeneral->uwFirstChannel];
    xInterpol = PLA_bCheckDistForInterpol((HIE_tdstSuperObject *)hSO) ? 1.0f : 0.0f;

    for (uwI = 0; uwI < p_stGeneral->uwNbChannels; uwI++, p_stChannel++) {
        tdstA3dKeyFrame *p_stKey, *p_stNext;
        tdstAChannel *p_stAChannel;
        MTH_tdxReal xT;
        ubiU16 uwNTTO;

        if (p_stChannel->uwChannelId == C_uwA3dNoIndex)
            continue;
        p_stAChannel = &a_stAChannels[p_stChannel->uwChannelId];
        if (p_stAChannel->bControlled != 0 || p_stAChannel->bLipControlled != 0)
            continue;
        xT = fn_xGetKeysAndRatio(p_stChannel, p_stGeneral, uwFrame, xFrame, &p_stKey, &p_stNext);
        uwNTTO = A3D_g_p_uwChannelNTTO[p_stChannel->uwFirstNTTO + uwOffset];
        xT = xT * xInterpol;
        fn_v_InterpolBetweenKeys(p_stKey, p_stNext, p_stChannel, &M_a_stInterpolatedPositions(p_stAChannel)[0],
                                 fn_ucNTTOFlag(uwNTTO), xT);
        M_a_stInterpolatedPositions(&a_stAChannels[p_stChannel->uwChannelId])[0].xWeight = 1.0f;
        a_stAChannels[p_stChannel->uwChannelId].ucNbInterpolatedPositions = 1;
    }
}

/* Poids des deux positions pendant un fondu : (poids de l'animation principale, poids de l'animation secondaire)
 * EN: Weights of the two positions during a fade: (weight of the main animation, weight of the secondary animation) */
static void fn_vSetSubAnimWeights(tdstAChannel *p_stAChannel, MTH_tdxReal xWeight0, MTH_tdxReal xWeight1)
{
    M_a_stInterpolatedPositions(p_stAChannel)[0].xWeight = xWeight0;
    M_a_stInterpolatedPositions(p_stAChannel)[1].xWeight = xWeight1;
}

/* Poids du fondu à n trames du bord (0 à 3 : 0,8/0,2 … 0,2/0,8 ; au-delà : 0/1)
 * EN: Fade weights at n frames from the edge (0 to 3: 0.8/0.2 … 0.2/0.8; beyond: 0/1) */
static void fn_vSetFadeWeights(tdstAChannel *p_stAChannel, ubiS32 lStep)
{
    switch (lStep) {
    case 0:
        fn_vSetSubAnimWeights(p_stAChannel, 0.8f, 0.2f);
        break;
    case 1:
        fn_vSetSubAnimWeights(p_stAChannel, 0.6f, 0.4f);
        break;
    case 2:
        fn_vSetSubAnimWeights(p_stAChannel, 0.4f, 0.6f);
        break;
    case 3:
        fn_vSetSubAnimWeights(p_stAChannel, 0.2f, 0.8f);
        break;
    default:
        fn_vSetSubAnimWeights(p_stAChannel, 0.0f, 1.0f);
        break;
    }
}

#define C_ucSubAnimFadeIn 0x01                /* fondu sur les 4 premières trames | EN: fade over the first 4 frames */
#define C_ucSubAnimFadeOut 0x02               /* fondu sur les 4 dernières trames | EN: fade over the last 4 frames */

/* 0x18b750 — seconde position des canaux libres pour une animation secondaire à la trame xFrame, mélangée à la
 * première avec un fondu d'entrée et/ou de sortie (ucFade) ; ucUnused n'est pas lu
 * EN: second position of the free channels for a secondary animation at frame xFrame, blended with the
 * first with a fade in and/or fade out (ucFade); ucUnused is not read */
void fn_vUpdateFrameMatrixForSubAnim(void *hSO, tdstFrame3d *p_stFrame3d, tdstAnim3d *p_stAnim, MTH_tdxReal xFrame,
                                     tdstAChannel *a_stAChannels, ubiU8 ucUnused, ubiU8 ucFade)
{
    ubiS32 lFrame = R3_FloatToS32(xFrame);
    ubiU16 uwFrame = (ubiU16)lFrame;
    tdstA3dGeneral *p_stGeneral = fn_p_GetA3dGENERAL(p_stAnim->uwA3dIndex, (ubiU32)lFrame);
    ubiU16 uwOffset = A3D_g_p_stFrames[p_stGeneral->uwFirstFrame + uwFrame].uwNTTOOffset;
    tdstA3dChannel *p_stChannel = &A3D_g_p_stChannels[p_stGeneral->uwFirstChannel];
    ubiU16 uwI;

    (void)p_stFrame3d;
    (void)ucUnused;
    for (uwI = 0; uwI < p_stGeneral->uwNbChannels; uwI++, p_stChannel++) {
        tdstA3dKeyFrame *p_stKey, *p_stNext;
        tdstAChannel *p_stAChannel;
        MTH_tdxReal xT;
        ubiU8 ucFlag;

        if (p_stChannel->uwChannelId == C_uwA3dNoIndex)
            continue;
        p_stAChannel = &a_stAChannels[p_stChannel->uwChannelId];
        if (p_stAChannel->bControlled != 0 || p_stAChannel->bLipControlled != 0)
            continue;
        xT = fn_xGetKeysAndRatio(p_stChannel, p_stGeneral, uwFrame, xFrame, &p_stKey, &p_stNext);
        ucFlag = fn_ucNTTOFlag(A3D_g_p_uwChannelNTTO[p_stChannel->uwFirstNTTO + uwOffset]);
        if (!PLA_bCheckDistForInterpol((HIE_tdstSuperObject *)hSO))
            xT = 0.0f;
        fn_v_InterpolBetweenKeys(p_stKey, p_stNext, p_stChannel,
                                 &M_a_stInterpolatedPositions(&a_stAChannels[p_stChannel->uwChannelId])[1], ucFlag,
                                 xT);
        if (ucFade & C_ucSubAnimFadeIn)
            fn_vSetFadeWeights(&a_stAChannels[p_stChannel->uwChannelId], uwFrame);
        if (ucFade & C_ucSubAnimFadeOut)
            fn_vSetFadeWeights(&a_stAChannels[p_stChannel->uwChannelId], p_stAnim->uwNumberOfFrames - uwFrame - 1);
        if (ucFade == 0)
            fn_vSetSubAnimWeights(&a_stAChannels[p_stChannel->uwChannelId], 0.0f, 1.0f);
        a_stAChannels[p_stChannel->uwChannelId].ucNbInterpolatedPositions = 2;
    }
}

/* 0x18c780 — position des canaux libres pendant une animation intermédiaire : interpolation de la clé de départ
 * vers la clé d'arrivée, à l'avancement xFrame / nombre de trames (corrigé par la courbure de la transition)
 * EN: position of the free channels during an intermediate animation: interpolation from the start key
 * to the end key, at progress xFrame / number of frames (corrected by the curvature of the transition) */
void fn_vUpdateFrameMatrixForInterAnim(void *hSO, tdstFrame3d *p_stFrame3d, tdstAnim3d *p_stAnim,
                                       MTH_tdxReal xFrame, ubiU8 ucForce, tdstAChannel *a_stAChannels)
{
    tdstA3dTransition *p_stTransition;
    tdstA3dGeneral *p_stGeneralFrom, *p_stGeneralTo;
    tdstA3dChannel *p_stChannelFrom, *p_stChannelTo;
    ubiU16 uwOffset, uwI;

    fn_vUpdateFrameForInterAnim(hSO, p_stFrame3d, p_stAnim, (ubiU16)R3_FloatToS32(xFrame));
    if (p_stFrame3d->ucMatrixUpdated != 0 && ucForce == 0)
        return;
    p_stFrame3d->ucMatrixUpdated = 1;
    p_stTransition = fn_p_GetA3dGENERALForTransitions(p_stAnim->uwA3dIndex);
    p_stGeneralFrom = fn_p_GetA3dGENERAL(p_stTransition->uwA3dIndexFrom, p_stTransition->uwFrameInPrevAnim);
    p_stGeneralTo = fn_p_GetA3dGENERAL(p_stTransition->uwA3dIndexTo, p_stTransition->uwFrameInNextAnim);
    uwOffset = A3D_g_p_stFrames[p_stGeneralFrom->uwFirstFrame + p_stTransition->uwFrameInPrevAnim].uwNTTOOffset;
    p_stChannelFrom = &A3D_g_p_stChannels[p_stGeneralFrom->uwFirstChannel];
    p_stChannelTo = &A3D_g_p_stChannels[p_stGeneralTo->uwFirstChannel];

    for (uwI = 0; uwI < p_stGeneralFrom->uwNbChannels; uwI++, p_stChannelFrom++, p_stChannelTo++) {
        tdstA3dKeyFrame stKeyFrom, stKeyTo;
        tdstA3dKeyFrame *p_stKeyFrom, *p_stKeyTo;
        tdstAChannel *p_stAChannel;
        MTH_tdxReal xT;
        ubiU8 ucFlag;

        if (p_stChannelFrom->uwChannelId == C_uwA3dNoIndex)
            continue;
        p_stAChannel = &a_stAChannels[p_stChannelFrom->uwChannelId];
        if (p_stAChannel->bControlled != 0 || p_stAChannel->bLipControlled != 0)
            continue;
        p_stKeyFrom = fn_p_stGetKeyOrFirstIfLoop(p_stChannelFrom, p_stTransition->uwFrameInPrevAnim);
        p_stKeyTo = fn_p_stGetKeyOrFirstIfLoop(p_stChannelTo, p_stTransition->uwFrameInNextAnim);
        xT = xFrame / (MTH_tdxReal)p_stAnim->uwNumberOfFrames;
        if (xT != 0.0f)
            xT = xT * (R3_FMA(xT, p_stTransition->xCurve, 1.0f) - p_stTransition->xCurve);
        ucFlag = fn_ucNTTOFlag(A3D_g_p_uwChannelNTTO[p_stChannelFrom->uwFirstNTTO + uwOffset]);
        R3_MemMove(&stKeyFrom, p_stKeyFrom, sizeof(tdstA3dKeyFrame));
        R3_MemMove(&stKeyTo, p_stKeyTo, sizeof(tdstA3dKeyFrame));
        stKeyFrom.uwFlags = C_uwA3dKeyInterAnimFlags;
        stKeyTo.uwFlags = C_uwA3dKeyInterAnimFlags;
        fn_v_InterpolBetweenKeys(&stKeyFrom, &stKeyTo, p_stChannelFrom,
                                 &M_a_stInterpolatedPositions(&a_stAChannels[p_stChannelFrom->uwChannelId])[0],
                                 ucFlag, xT);
        M_a_stInterpolatedPositions(&a_stAChannels[p_stChannelFrom->uwChannelId])[0].xWeight = 1.0f;
        a_stAChannels[p_stChannelFrom->uwChannelId].ucNbInterpolatedPositions = 1;
    }
}

/* 0x18ce20 — vitesse linéaire d'une animation intermédiaire à la trame uwFrame : interpolée de la vitesse de la
 * trame de départ vers celle de la première trame de l'animation d'arrivée (nulle sans vitesse) ; rendue dans une
 * variable globale (nul au-delà de la dernière trame)
 * EN: linear velocity of an intermediate animation at frame uwFrame: interpolated from the velocity of the
 * start frame to that of the first frame of the end animation (zero without velocity); returned in a
 * global variable (null beyond the last frame) */
MTH3D_tdstVector *fn_p_stGetLinearSpeedVectorForInterAnim(tdstAnim3d *p_stAnim, ubiU16 uwFrame)
{
    tdstA3dTransition *p_stTransition;
    tdstA3dGeneral *p_stGeneralFrom, *p_stGeneralTo;
    tdstA3dFrame *p_stFrameFrom, *p_stFrameTo;
    MTH3D_tdstVector stFrom, stTo;
    MTH_tdxReal xT;

    if (uwFrame >= p_stAnim->uwNumberOfFrames)
        return NULL;
    p_stTransition = fn_p_GetA3dGENERALForTransitions(p_stAnim->uwA3dIndex);
    p_stGeneralFrom = fn_p_GetA3dGENERAL(p_stTransition->uwA3dIndexFrom, p_stTransition->uwFrameInPrevAnim);
    p_stGeneralTo = fn_p_GetA3dGENERAL(p_stTransition->uwA3dIndexTo, 0);
    xT = (MTH_tdxReal)uwFrame / (MTH_tdxReal)p_stAnim->uwNumberOfFrames;
    p_stFrameTo = &A3D_g_p_stFrames[p_stGeneralTo->uwFirstFrame];
    p_stFrameFrom = &A3D_g_p_stFrames[p_stGeneralFrom->uwFirstFrame + p_stTransition->uwFrameInPrevAnim];
    if (xT != 0.0f)
        xT = xT * (R3_FMA(xT, p_stTransition->xCurve, 1.0f) - p_stTransition->xCurve);
    if (p_stFrameTo->uwLinearSpeed == C_uwA3dNoIndex || p_stTransition->uwNoSpeed != 0)
        memset(&stTo, 0, sizeof(stTo));
    else
        R3_MemMove(&stTo, &A3D_g_p_stVectors[p_stFrameTo->uwLinearSpeed], sizeof(stTo));
    if (p_stFrameFrom->uwLinearSpeed == C_uwA3dNoIndex || p_stTransition->uwNoSpeed != 0)
        memset(&stFrom, 0, sizeof(stFrom));
    else
        R3_MemMove(&stFrom, &A3D_g_p_stVectors[p_stFrameFrom->uwLinearSpeed], sizeof(stFrom));
    A3D_g_stInterAnimLinearSpeed.xX = stFrom.xX + (stTo.xX - stFrom.xX) * xT;
    A3D_g_stInterAnimLinearSpeed.xY = stFrom.xY + (stTo.xY - stFrom.xY) * xT;
    A3D_g_stInterAnimLinearSpeed.xZ = stFrom.xZ + (stTo.xZ - stFrom.xZ) * xT;
    return &A3D_g_stInterAnimLinearSpeed;
}

/* ---- Animations intermédiaires ---- | EN: ---- Intermediate animations ---- */

/* 0x18bf00 — les deux animations ont-elles la même position (translation, orientation, échelle et repère de
 * chaque canal) à leurs trames uwFrame1 et uwFrame2 ?
 * EN: do the two animations have the same position (translation, orientation, scale and frame of
 * each channel) at their frames uwFrame1 and uwFrame2? */
ubiU8 fn_bTestSamePosition(tdstAnim3d *p_stAnim1, tdstAnim3d *p_stAnim2, ubiU16 uwFrame1, ubiU16 uwFrame2)
{
    tdstA3dKeyFrame *a_p_stKeys1[256], *a_p_stKeys2[256];
    tdstA3dGeneral *p_stGeneral1, *p_stGeneral2;
    tdstA3dChannel *p_stChannel;
    ubiU16 uwI;

    memset(a_p_stKeys1, 0, sizeof(a_p_stKeys1));
    memset(a_p_stKeys2, 0, sizeof(a_p_stKeys2));
    p_stGeneral1 = fn_p_GetA3dGENERAL(p_stAnim1->uwA3dIndex, uwFrame1);
    p_stChannel = &A3D_g_p_stChannels[p_stGeneral1->uwFirstChannel];
    for (uwI = 0; uwI < p_stGeneral1->uwNbChannels; uwI++, p_stChannel++)
        if (p_stChannel->uwChannelId != C_uwA3dNoIndex)
            a_p_stKeys1[uwI] = fn_p_stGetKeyOrFirstIfLoop(p_stChannel, uwFrame1);
    p_stGeneral2 = fn_p_GetA3dGENERAL(p_stAnim2->uwA3dIndex, uwFrame2);
    p_stChannel = &A3D_g_p_stChannels[p_stGeneral2->uwFirstChannel];
    for (uwI = 0; uwI < p_stGeneral2->uwNbChannels; uwI++, p_stChannel++)
        if (p_stChannel->uwChannelId != C_uwA3dNoIndex)
            a_p_stKeys2[uwI] = fn_p_stGetKeyOrFirstIfLoop(p_stChannel, uwFrame2);

    for (uwI = 0; uwI < p_stGeneral1->uwNbChannels; uwI++) {
        if (memcmp(&A3D_g_p_stVectors[a_p_stKeys1[uwI]->uwTranslation],
                   &A3D_g_p_stVectors[a_p_stKeys2[uwI]->uwTranslation], sizeof(MTH3D_tdstVector)) != 0)
            return 0;
        if (memcmp(&A3D_g_p_stQuaternions[a_p_stKeys1[uwI]->uwQuaternion],
                   &A3D_g_p_stQuaternions[a_p_stKeys2[uwI]->uwQuaternion], sizeof(tdstA3dQuaternion)) != 0)
            return 0;
        if (memcmp(&A3D_g_p_stVectors[a_p_stKeys1[uwI]->uwScale], &A3D_g_p_stVectors[a_p_stKeys2[uwI]->uwScale],
                   sizeof(MTH3D_tdstVector)) != 0 ||
            memcmp(&A3D_g_p_stQuaternions[a_p_stKeys1[uwI]->uwScaleQuaternion],
                   &A3D_g_p_stQuaternions[a_p_stKeys2[uwI]->uwScaleQuaternion], sizeof(tdstA3dQuaternion)) != 0)
            return 0;
    }
    return 1;
}

/* 0x18c340 — crée l'animation intermédiaire (ulNbFrames trames) de la trame uwFrame1 de p_stAnim1 vers la trame
 * uwFrame2 de p_stAnim2, avec une tâche de morphing par trame pour chaque canal dont l'objet change ; nul si
 * p_stAnim1 est déjà intermédiaire ou si la mémoire ou la table des transitions manque
 * EN: creates the intermediate animation (ulNbFrames frames) from frame uwFrame1 of p_stAnim1 to frame
 * uwFrame2 of p_stAnim2, with one morphing task per frame for each channel whose object changes; null if
 * p_stAnim1 is already intermediate or if memory or the transition table runs out */
tdstAnim3d *fn_p_stCreateIntermediateAnimation(tdstAnim3d *p_stAnim1, tdstAnim3d *p_stAnim2, ubiU16 uwFrame1,
                                               ubiU16 uwFrame2, ubiU32 ulNbFrames, MTH_tdxReal xCurve)
{
    /* sic : tableau laissé non initialisé ; les octets des tâches que la boucle n'écrit pas sont recopiés tels
     * quels (contenu de la pile)
     * EN: sic: array left uninitialized; the bytes of the tasks that the loop does not write are copied as
     * is (stack content) */
    tdstInterAnimMorph a_stMorphs[C_lInterAnimMaxMorphs];
    tdstA3dGeneral *p_stGeneral1, *p_stGeneral2;
    tdstA3dChannel *p_stChannel1, *p_stChannel2;
    tdstA3dTransition *p_stTransition;
    tdstInterAnimMorph *p_stMorph = a_stMorphs;
    tdstAnim3d *p_stNew;
    ubiU16 uwOffset1, uwOffset2, uwI, uwJ;
    ubiS32 lNbMorphs = 0;

    if (p_stAnim1->bIsInterAnim == 1)
        return NULL;
    p_stGeneral1 = fn_p_GetA3dGENERAL(p_stAnim1->uwA3dIndex, uwFrame1);
    p_stGeneral2 = fn_p_GetA3dGENERAL(p_stAnim2->uwA3dIndex, uwFrame2);
    p_stNew = (tdstAnim3d *)HMU_fn_p_vMalloc(sizeof(tdstAnim3d), 1);
    if (p_stNew == NULL)
        return NULL;
    p_stNew->uwNumberOfFrames = (ubiU16)ulNbFrames;
    p_stNew->ucFrameRate = p_stAnim1->ucFrameRate;
    p_stNew->ucNumberOfChannels = p_stAnim1->ucNumberOfChannels;
    p_stNew->p_stEvents = NULL;
    p_stNew->ucNbEvents = 0;

    uwOffset1 = A3D_g_p_stFrames[p_stGeneral1->uwFirstFrame + uwFrame1].uwNTTOOffset;
    uwOffset2 = A3D_g_p_stFrames[p_stGeneral2->uwFirstFrame + uwFrame2].uwNTTOOffset;
    p_stChannel1 = &A3D_g_p_stChannels[p_stGeneral1->uwFirstChannel];
    p_stChannel2 = &A3D_g_p_stChannels[p_stGeneral2->uwFirstChannel];
    for (uwI = 0; uwI < p_stGeneral1->uwNbChannels && lNbMorphs < C_lInterAnimMaxMorphs;
         uwI++, p_stChannel1++, p_stChannel2++) {
        ubiU16 *p_uwNTTO2 = &A3D_g_p_uwChannelNTTO[p_stChannel2->uwFirstNTTO + uwOffset2];
        tdstA3dNTTO *p_stNTTO1 = &A3D_g_p_stNTTO[A3D_g_p_uwChannelNTTO[p_stChannel1->uwFirstNTTO + uwOffset1]];
        tdstA3dNTTO *p_stNTTO2;

        /* objets de type 0 (octet bas des drapeaux) seulement, et différents d'une trame à l'autre
         * EN: objects of type 0 (low byte of the flags) only, and different from one frame to the other */
        if ((ubiU8)p_stNTTO1->uwFlags != 0)
            continue;
        p_stNTTO2 = &A3D_g_p_stNTTO[*p_uwNTTO2];
        if ((ubiU8)p_stNTTO2->uwFlags != 0)
            continue;
        if (p_stNTTO1->uwObjectIndex == p_stNTTO2->uwObjectIndex)
            continue;
        for (uwJ = 0; uwJ < ulNbFrames && lNbMorphs < C_lInterAnimMaxMorphs; uwJ++, p_stMorph++) {
            p_stMorph->ucActive = 1;
            lNbMorphs++;
            p_stMorph->uwObjectIndex = A3D_g_p_stNTTO[*p_uwNTTO2].uwObjectIndex;
            p_stMorph->ucPercent = (ubiU8)((ubiU32)uwJ * 100 / ulNbFrames);
            p_stMorph->uwChannel = uwI;
            p_stMorph->uwFrame = uwJ;
        }
    }
    if (lNbMorphs == 0) {
        p_stNew->p_stMorphData = NULL;
    } else {
        ubiU32 ulSize = (ubiU32)lNbMorphs * sizeof(tdstInterAnimMorph);

        p_stNew->p_stMorphData = HMU_fn_p_vMalloc(ulSize, 1);
        /* (l'original traite à part les tailles 1, 2, 4 et 8, impossibles ici)
         * EN: (the original handles sizes 1, 2, 4 and 8 separately, impossible here) */
        if (p_stNew->p_stMorphData != NULL)
            R3_MemMove(p_stNew->p_stMorphData, a_stMorphs, ulSize);
    }
    p_stNew->bIsInterAnim = 1;
    p_stTransition = fn_p_stFindFreeMergeA3dGeneral(&p_stNew->uwA3dIndex);
    if (p_stTransition == NULL)
        return NULL; /* sic : l'animation allouée (et ses tâches de morphing) n'est pas libérée
                      * EN: sic: the allocated animation (and its morphing tasks) is not freed */
    p_stTransition->uwA3dIndexFrom = p_stAnim1->uwA3dIndex;
    p_stTransition->uwA3dIndexTo = p_stAnim2->uwA3dIndex;
    p_stTransition->uwFrameInPrevAnim = uwFrame1;
    p_stTransition->uwFrameInNextAnim = uwFrame2;
    p_stTransition->uwNbMorphTasks = (ubiU16)lNbMorphs;
    p_stTransition->uwNoSpeed = AI_g_bChangeActionFlag;
    p_stTransition->xCurve = xCurve;
    return p_stNew;
}

/* Passe le moteur en mode « fixe » si l'objet du super-objet est dans le fixe ; rend 1 s'il a fallu le faire
 * EN: Switches the engine to "fix" mode if the superobject's object is in the fix; returns 1 if it had to be done */
static ubiU8 fn_ucEnterFixModeIfNeeded(HIE_tdstSuperObject *hSO)
{
    tdstEngineObject *p_stObject = hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hSO) : NULL;

    if (fn_bIsInFix(p_stObject) && !GAM_fn_bIsEngineInFixMode()) {
        GAM_fn_vSetEngineInFixMode();
        return 1;
    }
    return 0;
}

/* 0x18e670 — état temporaire jouant l'animation intermédiaire de la trame uwFrame de p_stAnim vers la trame
 * uwFrame2 de l'animation de l'état p_stState (qui le suit) ; nul si les deux animations ne sont pas compatibles
 * (canaux, hiérarchie), si les positions sont déjà les mêmes, ou si la création échoue
 * EN: temporary state playing the intermediate animation from frame uwFrame of p_stAnim to frame
 * uwFrame2 of the animation of state p_stState (which follows it); null if the two animations are not compatible
 * (channels, hierarchy), if the positions are already the same, or if the creation fails */
tdstState *fn_hMergeAnimForInterpolation(tdstAnim3d *p_stAnim, ubiU16 uwFrame, tdstState *p_stState, ubiU16 uwFrame2,
                                         HIE_tdstSuperObject *hSO, ubiU32 ulNbFrames, MTH_tdxReal xCurve)
{
    tdstAnim3d *p_stAnim2 = p_stState->p_stAnim;
    tdst3dData *p_st3dData;
    tdstA3dHierarchy *p_stCouples, *p_stHierarchy;
    tdstAnim3d *p_stNew;
    tdstState *p_stTmpState;
    ubiU32 ulNbCouples;
    ubiU8 ucFix;

    if (p_stAnim->ucNumberOfChannels != p_stAnim2->ucNumberOfChannels || p_stAnim2->ucNumberOfChannels < 2)
        return NULL;
    p_st3dData = M_hEngineObject(hSO)->h_3dData;
    p_stCouples = (tdstA3dHierarchy *)p_st3dData->p_stCurrentHieCouples;
    p_stHierarchy = fn_p_stGetHierarchy(p_stAnim2, 0, &ulNbCouples);
    if (p_stCouples != NULL && p_stHierarchy == NULL)
        return NULL;
    if (p_stCouples == NULL && p_stHierarchy != NULL)
        return NULL;
    if (ulNbCouples != p_st3dData->wCurrentHieNbCouples)
        return NULL;
    if (p_stCouples != NULL && p_stHierarchy != NULL &&
        memcmp(p_stCouples, p_stHierarchy, (ubiU16)p_st3dData->wCurrentHieNbCouples * sizeof(tdstA3dHierarchy)) != 0)
        return NULL;
    if (uwFrame >= p_stAnim->uwNumberOfFrames)
        uwFrame = (ubiU16)(p_stAnim->uwNumberOfFrames - 1);
    if (fn_bTestSamePosition(p_stAnim, p_stAnim2, uwFrame, uwFrame2))
        return NULL;

    ucFix = fn_ucEnterFixModeIfNeeded(hSO);
    p_stNew = fn_p_stCreateIntermediateAnimation(p_stAnim, p_stAnim2, uwFrame, uwFrame2, ulNbFrames, xCurve);
    if (ucFix)
        GAM_fn_vSetEngineInLevelMode();
    if (p_stNew == NULL)
        return NULL;

    ucFix = fn_ucEnterFixModeIfNeeded(hSO);
    p_stTmpState = fn_h_TmpStateAlloc();
    if (p_stTmpState == NULL) {
        fn_vDeleteIntermediateAnimation(p_stNew);
        if (ucFix)
            GAM_fn_vSetEngineInLevelMode();
        return NULL;
    }
    if (ucFix)
        GAM_fn_vSetEngineInLevelMode();
    p_stTmpState->p_stAnim = p_stNew;
    p_stTmpState->h_NextState = p_stState;
    p_stTmpState->scSpeedAnim = (signed char)p_stNew->ucFrameRate;
    p_stTmpState->h_LinkedMechanicsIdCard = p_st3dData->h_CurrentState->h_LinkedMechanicsIdCard;
    p_stNew->bIsInterAnim = 1;
    return p_stTmpState;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH_tdxReal A3D_g_a4_xIdentityQuaternion[4] = {0, 0, 0, 0x1.0000000000000p+0f};   /* données+0x11df8 */
MTH3D_tdstVector A3D_g_stInterAnimLinearSpeed;   /* données+0x20f150 */
ubiU8 AI_g_bChangeActionFlag;   /* données+0x16bd88 */
#endif /* R3_NATIVE */
