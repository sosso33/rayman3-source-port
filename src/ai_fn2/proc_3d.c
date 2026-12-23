/*
 * proc_3d.c — procédure de l'IA qui déplace, tourne, oriente ou met à l'échelle un perso, ou l'un de ses canaux
 * d'animation (171 à 253 : chaque procédure « canal » reprend une procédure « perso » avec un numéro de canal
 * en premier argument).
 *
 * EN: proc_3d.c — AI procedure that moves, rotates, orients or scales a character, or one of its animation
 * channels (171 to 253: each "channel" procedure repeats a "perso" procedure with a channel number as first
 * argument).
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"
#include "../dnm/dnm_types.h"

void MEC_vImposeTranslation(DNM_stDynamics *p_stDyn, MTH3D_tdstVector *p_stTranslation);

/* Identifiants (rôles déduits des calculs ; noms supposés)
 * EN: Identifiers (roles deduced from the computations; assumed names) */
#define AI_C_e3DSetPosition 171               /* position (et dynamique) | EN: position (and dynamics) */
#define AI_C_e3DCopyChannelMatrix 172         /* recopie de la matrice d'un canal | EN: copy of a channel's matrix */
#define AI_C_e3DNop173 173
#define AI_C_e3DTranslate 174                 /* translation dans le repère du perso (ou absolu)
                                               * EN: translation in the character's frame (or absolute) */
#define AI_C_e3DSight 175                     /* -J vers une direction | EN: -J toward a direction */
#define AI_C_e3DSightPivot 176                /* idem, autour d'un point | EN: same, around a point */
#define AI_C_e3DRotateX 177                   /* 177 à 179 : rotation autour de X, Y, Z (degrés)
                                               * EN: 177 to 179: rotation around X, Y, Z (degrees) */
#define AI_C_e3DRotateZ 179
#define AI_C_e3DRotateAxis 180                /* rotation autour d'un axe | EN: rotation around an axis */
#define AI_C_e3DRotateAxisPivot 181           /* idem, autour d'un point | EN: same, around a point */
#define AI_C_e3DRotateXPivot 182              /* 182 à 184 : rotation autour de X, Y, Z, autour d'un point
                                               * EN: 182 to 184: rotation around X, Y, Z, around a point */
#define AI_C_e3DRotateZPivot 184
#define AI_C_e3DScale 187                     /* échelle (et dynamique) | EN: scale (and dynamics) */
#define AI_C_e3DChannelSight 239              /* 239 à 242 : canal, position/direction, repère
                                               * EN: 239 to 242: channel, position/direction, frame */
#define AI_C_e3DChannelSetPosition 240
#define AI_C_e3DChannelTranslate 241
#define AI_C_e3DChannelSightPivot 242
#define AI_C_e3DChannelRotateX 243            /* 243 à 245 : canal, rotation autour de X, Y, Z
                                               * EN: 243 to 245: channel, rotation around X, Y, Z */
#define AI_C_e3DChannelRotateZ 245
#define AI_C_e3DChannelRotateAxis 246
#define AI_C_e3DChannelRotateAxisPivot 247
#define AI_C_e3DChannelRotateXPivot 248       /* 248 à 250 */
#define AI_C_e3DChannelRotateZPivot 250
#define AI_C_e3DChannelScale 253

#define AI_C_ucNoChannel 255
#define AI_C_xDegToRad 0.01745329238474369f
#define AI_C_xMinChannelAngle 1.0f            /* rotation d'un canal ignorée en deçà d'un degré
                                               * EN: rotation of a channel ignored below one degree */
#define AI_C_xSightVerticalLimit 0.0010000000474974513f
#define AI_C_xSightUpOffset 2.0f
#define AI_C_ulSOFlagNoScale 0x00000004u      /* ulFlags du super-objet : pas d'échelle (supposé)
                                               * EN: ulFlags of the superobject: no scale (assumed) */
#define AI_C_ulSOFlagUniformScale 0x00000008u /* ulFlags : échelle uniforme (x) (supposé)
                                               * EN: ulFlags: uniform scale (x) (assumed) */
#define AI_C_ulDNMEndFlagScale 0x00001000u    /* ulEndFlags de la dynamique : échelle imposée (supposé)
                                               * EN: ulEndFlags of the dynamics: scale imposed (assumed) */

/* Arguments lus et état de la procédure | EN: Arguments read and state of the procedure */
typedef struct AI_tdst3DProc {
    ubiS32 eProcId;
    HIE_tdstSuperObject *hPerso;              /* perso de l'ultra-opérateur | EN: character of the ultra-operator */
    tdstDynam *p_stDynam;                     /* son bloc dynamique | EN: its dynamics block */
    HIE_tdstSuperObject *hTarget;             /* perso ou super-objet du canal traité
                                               * EN: character or superobject of the processed channel */
    HIE_tdstSuperObject *hChannelSO;
    ubiU8 ucChannel;                          /* AI_C_ucNoChannel : le perso lui-même
                                               * EN: AI_C_ucNoChannel: the character itself */
    ubiU8 bAbsolute;                          /* vecteurs absolus ; à 0, exprimés dans le repère d'avant la
                                               * procédure (clrlwi. puis bf eq : repère appliqué si NUL)
                                               * EN: absolute vectors; when 0, expressed in the frame from before the
                                               * procedure (clrlwi. then bf eq: frame
                                               * applied if ZERO) */
    ubiU8 bPivot;                             /* autour d'un point (position recalculée)
                                               * EN: around a point (position recomputed) */
    ubiU8 bScaleDynamics;                     /* échelle recopiée dans la dynamique
                                               * EN: scale copied into the dynamics */
    MTH_tdxReal xAngle;
    MTH3D_tdstVector stVector;                /* position, translation, axe, direction ou échelle
                                               * EN: position, translation, axis, direction or scale */
    MTH3D_tdstVector stPivot;
    MTH3D_tdstVector stPivotWorld;
    tdstGetSetParam stParam;                  /* dernier argument évalué (son vecteur sert de point)
                                               * EN: last evaluated argument (its vector is used as the point) */
    MAT_tdstTransformation stOldMatrix;
} AI_tdst3DProc;

static MTH_tdxReal fn_xParamToReal(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return p_stParam->uParam.xValue;
    return (MTH_tdxReal)p_stParam->uParam.lValue;
}

static void fn_vCopy(MTH3D_tdstVector *p_stDst, const MTH3D_tdstVector *p_stSrc)
{
    p_stDst->xX = p_stSrc->xX;
    p_stDst->xY = p_stSrc->xY;
    p_stDst->xZ = p_stSrc->xZ;
}

static void fn_vCopyWords(MTH3D_tdstVector *p_stDst, const MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

static MTH_tdxReal fn_xNegBits(MTH_tdxReal xValue)
{
    return R3_BitsFloat(R3_FloatBits(xValue) ^ 0x80000000u);
}

static void fn_vNegateWords(MTH3D_tdstVector *p_stV)
{
    p_stV->xX = fn_xNegBits(p_stV->xX);
    p_stV->xY = fn_xNegBits(p_stV->xY);
    p_stV->xZ = fn_xNegBits(p_stV->xZ);
}

static MTH_tdxReal fn_xAbsBits(MTH_tdxReal xValue)
{
    return R3_BitsFloat(R3_FloatBits(xValue) & 0x7FFFFFFFu);
}

static ubiU8 fn_bIsNullBits(MTH_tdxReal xValue)
{
    return (R3_FloatBits(xValue) & 0x7FFFFFFFu) == 0;
}

/* Signe par les bits : ±1, ou 0 pour ±0 | EN: Sign by the bits: ±1, or 0 for ±0 */
static MTH_tdxReal fn_xSignBits(MTH_tdxReal xValue)
{
    ubiU32 ulBits = R3_FloatBits(xValue);

    if ((ulBits & 0x7FFFFFFFu) == 0)
        return 0.0f;
    return R3_BitsFloat((ulBits & 0x80000000u) | 0x3F800000u);
}

/* 1 / norme (racine en double, comme l'original) | EN: 1 / norm (square root in double, like the original) */
static MTH_tdxReal fn_xInvNorm(const MTH3D_tdstVector *p_stV)
{
    return 1.0f / (MTH_tdxReal)sqrt((double)(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY)));
}

static void fn_vNormalize(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xInv = fn_xInvNorm(p_stV);

    p_stV->xX = p_stV->xX * xInv;
    p_stV->xY = xInv * p_stV->xY;
    p_stV->xZ = xInv * p_stV->xZ;
}

/* p_stDst = p_stA - p_stB */
static void fn_vSub(MTH3D_tdstVector *p_stDst, const MTH3D_tdstVector *p_stA, const MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xY = p_stA->xY - p_stB->xY;
    MTH_tdxReal xZ = p_stA->xZ - p_stB->xZ;
    MTH_tdxReal xX = p_stA->xX - p_stB->xX;

    p_stDst->xY = xY;
    p_stDst->xZ = xZ;
    p_stDst->xX = xX;
}

/* Super-objet du canal ucChannel du perso (NULL sans table de canaux)
 * EN: Superobject of channel ucChannel of the character (NULL without a channel table) */
static HIE_tdstSuperObject *fn_hGetChannelSO(HIE_tdstSuperObject *hPerso, ubiU8 ucChannel)
{
    tdstAChannel *a_stChannels = M_hEngineObject(hPerso)->h_3dData->hArrayOfChannels;

    return a_stChannels != NULL ? a_stChannels[ucChannel].hSuperObject : NULL;
}

/* Premier argument d'une procédure « canal » : numéro de canal ; rend 0 (arguments restants sautés) s'il vaut
 * 255, sinon évalue l'argument suivant
 * EN: First argument of a "channel" procedure: channel number; returns 0 (remaining arguments skipped) if it is
 * 255, otherwise evaluates the next argument */
static ubiU8 fn_bReadChannel(HIE_tdstSuperObject *hSO, tdstNodeInterpret **p_p_stNode, AI_tdst3DProc *p_st3D)
{
    p_st3D->ucChannel = (ubiU8)p_st3D->stParam.uParam.lValue;
    if (p_st3D->ucChannel == AI_C_ucNoChannel) {
        *p_p_stNode = fn_p_stSwapNextParameter(*p_p_stNode);
        return 0;
    }
    p_st3D->hChannelSO = fn_hGetChannelSO(p_st3D->hPerso, p_st3D->ucChannel);
    *p_p_stNode = fn_p_stEvalTree(hSO, *p_p_stNode, &p_st3D->stParam);
    return 1;
}

/* Lecture des arguments (le premier est déjà évalué) ; rend 0 si la procédure s'arrête là (*p_p_stNode : nœud
 * à rendre)
 * EN: Reading of the arguments (the first is already evaluated); returns 0 if the procedure stops there
 * (*p_p_stNode: node to return) */
static ubiU8 fn_bRead3DArguments(HIE_tdstSuperObject *hSO, tdstNodeInterpret **p_p_stNode, AI_tdst3DProc *p_st3D)
{
    tdstGetSetParam *p_stParam = &p_st3D->stParam;
    HIE_tdstSuperObject *hTarget;
    MTH_tdxReal xValue;
    ubiS32 eProcId = p_st3D->eProcId;

    switch (eProcId) {
    case AI_C_e3DChannelRotateAxisPivot:
        if (!fn_bReadChannel(hSO, p_p_stNode, p_st3D))
            return 0;
        /* puis comme 181 | EN: then like 181 */
    case AI_C_e3DRotateAxisPivot:
        fn_vCopy(&p_st3D->stVector, &p_stParam->uParam.stVector);
        *p_p_stNode = fn_p_stEvalTree(hSO, *p_p_stNode, p_stParam);
        p_st3D->xAngle = fn_xNegBits(AI_C_xDegToRad * fn_xParamToReal(p_stParam));
        *p_p_stNode = fn_p_stEvalTree(hSO, *p_p_stNode, p_stParam);
        p_st3D->bAbsolute = 1;
        p_st3D->bPivot = 1;
        fn_vCopy(&p_st3D->stPivot, &p_stParam->uParam.stVector);
        return 1;
    case AI_C_e3DChannelRotateAxis:
        if (!fn_bReadChannel(hSO, p_p_stNode, p_st3D))
            return 0;
        /* puis comme 180 | EN: then like 180 */
    case AI_C_e3DRotateAxis:
        fn_vCopy(&p_st3D->stVector, &p_stParam->uParam.stVector);
        *p_p_stNode = fn_p_stEvalTree(hSO, *p_p_stNode, p_stParam);
        xValue = AI_C_xDegToRad * fn_xParamToReal(p_stParam);
        p_st3D->bAbsolute = 1;
        p_st3D->xAngle = -xValue;
        return 1;
    case AI_C_e3DCopyChannelMatrix:
        hTarget = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)p_stParam->uParam.pValue)->h_StandardGame);
        /* le perso lui-même : rien (cmplw puis bf eq : la suite n'est faite que si le perso désigné est un AUTRE
         * perso) ; le numéro de canal est évalué dans le contexte de ce perso
         * EN: the character itself: nothing (cmplw then bf eq: the rest is done only if the designated character is
         * ANOTHER character); the channel number is evaluated in that character's context */
        if (hTarget == p_st3D->hPerso) {
            *p_p_stNode = fn_p_stSwapNextParameter(*p_p_stNode);
            return 0;
        }
        *p_p_stNode = fn_p_stEvalTree(hTarget, *p_p_stNode, p_stParam);
        if ((ubiU8)p_stParam->uParam.lValue == AI_C_ucNoChannel) {
            *p_p_stNode = fn_p_stSwapNextParameter(*p_p_stNode);
            return 0;
        }
        p_st3D->hChannelSO = fn_hGetChannelSO(hTarget, (ubiU8)p_stParam->uParam.lValue);
        /* sans super-objet pour ce canal : paramètre suivant, rien d'autre (bf eq après cmplwi 0 : la suite n'est
         * faite que si le super-objet est NON nul)
         * EN: without a superobject for this channel: next parameter, nothing else (bf eq after cmplwi 0: the rest
         * is
         * done only if the superobject is NOT null) */
        if (p_st3D->hChannelSO == NULL) {
            *p_p_stNode = fn_p_stSwapNextParameter(*p_p_stNode);
            return 0;
        }
        p_st3D->ucChannel = AI_C_ucNoChannel;
        p_st3D->bPivot = 1;
        p_st3D->bAbsolute = 1;
        return 1;
    case AI_C_e3DChannelScale:
        if (!fn_bReadChannel(hSO, p_p_stNode, p_st3D))
            return 0;
        /* puis comme 187 | EN: then like 187 */
    case AI_C_e3DScale:
        p_st3D->bAbsolute = 1;
        fn_vCopy(&p_st3D->stVector, &p_stParam->uParam.stVector);
        return 1;
    case AI_C_e3DChannelRotateXPivot:
    case AI_C_e3DChannelRotateXPivot + 1:
    case AI_C_e3DChannelRotateZPivot:
        if (!fn_bReadChannel(hSO, p_p_stNode, p_st3D))
            return 0;
        /* puis comme 182 à 184 | EN: then like 182 to 184 */
    case AI_C_e3DRotateXPivot:
    case AI_C_e3DRotateXPivot + 1:
    case AI_C_e3DRotateZPivot:
        p_st3D->xAngle = fn_xParamToReal(p_stParam) * AI_C_xDegToRad;
        *p_p_stNode = fn_p_stEvalTree(hSO, *p_p_stNode, p_stParam);
        p_st3D->bPivot = 1;
        p_st3D->bAbsolute = 1;
        fn_vCopy(&p_st3D->stVector, &p_stParam->uParam.stVector);
        return 1;
    case AI_C_e3DChannelRotateX:
    case AI_C_e3DChannelRotateX + 1:
    case AI_C_e3DChannelRotateZ:
        if (!fn_bReadChannel(hSO, p_p_stNode, p_st3D))
            return 0;
        /* puis comme 177 à 179 | EN: then like 177 to 179 */
    case AI_C_e3DRotateX:
    case AI_C_e3DRotateX + 1:
    case AI_C_e3DRotateZ:
        xValue = fn_xParamToReal(p_stParam);
        if (eProcId >= AI_C_e3DChannelRotateX && eProcId <= AI_C_e3DChannelRotateZ
            && fn_xAbsBits(xValue) < AI_C_xMinChannelAngle)
            return 0;
        p_st3D->bAbsolute = 1;
        p_st3D->xAngle = xValue * AI_C_xDegToRad;
        return 1;
    case AI_C_e3DSetPosition:
        p_st3D->bPivot = 1;
        p_st3D->bAbsolute = 1;
        fn_vCopy(&p_st3D->stVector, &p_stParam->uParam.stVector);
        return 1;
    case AI_C_e3DSight:
    case AI_C_e3DSightPivot:
        fn_vCopy(&p_st3D->stVector, &p_stParam->uParam.stVector);
        if (eProcId == AI_C_e3DSightPivot) {
            *p_p_stNode = fn_p_stEvalTree(hSO, *p_p_stNode, p_stParam);
            p_st3D->bPivot = 1;
            fn_vCopy(&p_st3D->stPivot, &p_stParam->uParam.stVector);
        }
        p_st3D->bAbsolute = 1;
        return 1;
    case AI_C_e3DTranslate:
        fn_vCopy(&p_st3D->stVector, &p_stParam->uParam.stVector);
        *p_p_stNode = fn_p_stEvalTree(hSO, *p_p_stNode, p_stParam);
        p_st3D->bPivot = 1;
        p_st3D->bAbsolute = (ubiU8)p_stParam->uParam.lValue;
        return 1;
    case AI_C_e3DChannelSight:
    case AI_C_e3DChannelSetPosition:
    case AI_C_e3DChannelTranslate:
    case AI_C_e3DChannelSightPivot:
        fn_vCopy(&p_st3D->stVector, &p_stParam->uParam.stVector);
        *p_p_stNode = fn_p_stEvalTree(hSO, *p_p_stNode, p_stParam);
        if (!fn_bReadChannel(hSO, p_p_stNode, p_st3D))
            return 0;
        p_st3D->bAbsolute = (ubiU8)p_stParam->uParam.lValue;
        if (eProcId == AI_C_e3DChannelSightPivot) {
            *p_p_stNode = fn_p_stEvalTree(hSO, *p_p_stNode, p_stParam);
            p_st3D->bPivot = 1;
            fn_vCopy(&p_st3D->stPivot, &p_stParam->uParam.stVector);
        }
        return 1;
    }
    return 0;
}

/* Matrice de rotation élémentaire autour de X (0), Y (1) ou Z (2), exprimée dans le repère de la matrice puis
 * imposée à la matrice
 * EN: Elementary rotation matrix around X (0), Y (1) or Z (2), expressed in the matrix's frame then imposed on
 * the matrix */
static void fn_vRotateAroundBaseAxis(MAT_tdstTransformation *p_stMatrix, ubiS32 lAxis, MTH_tdxReal xAngle)
{
    MTH3D_tdstVector stI = {0}, stJ = {0}, stK = {0};
    MTH_tdxReal xCos = (MTH_tdxReal)cos((double)xAngle);
    MTH_tdxReal xSin = (MTH_tdxReal)sin((double)xAngle);

    switch (lAxis) {
    case 0:
        stI.xX = 1.0f, stI.xY = 0.0f, stI.xZ = 0.0f;
        stJ.xX = 0.0f, stJ.xY = xCos, stJ.xZ = xSin;
        stK.xX = 0.0f, stK.xY = -xSin, stK.xZ = xCos;
        break;
    case 1:
        stI.xX = xCos, stI.xY = 0.0f, stI.xZ = xSin;
        stJ.xX = 0.0f, stJ.xY = 1.0f, stJ.xZ = 0.0f;
        stK.xX = -xSin, stK.xY = 0.0f, stK.xZ = xCos;
        break;
    default:
        stI.xX = xCos, stI.xY = xSin, stI.xZ = 0.0f;
        stJ.xX = -xSin, stJ.xY = xCos, stJ.xZ = 0.0f;
        stK.xX = 0.0f, stK.xY = 0.0f, stK.xZ = 1.0f;
        break;
    }
    MAT_fn_vRotateVector(&stI, p_stMatrix, &stI);
    MAT_fn_vRotateVector(&stJ, p_stMatrix, &stJ);
    MAT_fn_vRotateVector(&stK, p_stMatrix, &stK);
    MAT_fn_vSetRotationVectors(p_stMatrix, &stI, &stJ, &stK);
}

/* Oriente -J (J = vecteur D) vers la direction donnée (nulle : J actuel), I horizontal autant que possible ;
 * K garde le côté de l'ancien K
 * EN: Orients -J (J = vector D) toward the given direction (null: current J), I as horizontal as possible; K
 * keeps the side of the old K */
static void fn_vSightMatrix(MAT_tdstTransformation *p_stMatrix, MTH3D_tdstVector *p_stDir, ubiU8 bAbsolute,
                            MAT_tdstTransformation *p_stOldMatrix)
{
    MTH3D_tdstVector stI, stJ, stK, stD;
    MTH_tdxReal xZero = 0.0f, xInv;
    ubiU8 bOldKUp, bNewKUp;

    MAT_fn_vGetRotationVectors(p_stMatrix, &stI, &stJ, &stK);
    if (fn_bIsNullBits(p_stDir->xX) && fn_bIsNullBits(p_stDir->xY) && fn_bIsNullBits(p_stDir->xZ)) {
        fn_vCopy(&stD, &stJ);
    } else {
        fn_vNegateWords(p_stDir);
        if (!bAbsolute)
            MAT_fn_vApplyOnVector(p_stDir, p_stOldMatrix, p_stDir);
        xInv = fn_xInvNorm(p_stDir);
        stD.xX = xInv * p_stDir->xX;
        stD.xY = xInv * p_stDir->xY;
        stD.xZ = xInv * p_stDir->xZ;
    }
    /* vecteur de référence (dans J) : au-dessus de la direction, ou ancien J, ou ancien K si vertical
     * EN: reference vector (in J): above the direction, or old J, or old K if vertical */
    if (fn_xAbsBits(stD.xX) < AI_C_xSightVerticalLimit && fn_xAbsBits(stD.xY) < AI_C_xSightVerticalLimit) {
        if (fn_xAbsBits(stJ.xX) < AI_C_xSightVerticalLimit && fn_xAbsBits(stJ.xY) < AI_C_xSightVerticalLimit)
            fn_vCopy(&stJ, &stK);
    } else {
        stJ.xX = fn_xNegBits(stD.xX);
        stJ.xY = fn_xNegBits(stD.xY);
        stJ.xZ = AI_C_xSightUpOffset + stD.xZ;
    }
    bOldKUp = !(fn_xSignBits(stK.xZ) < xZero);
    /* I = J ^ D (sans sa composante z, posée à 0), K = I ^ D
     * EN: I = J ^ D (without its z component, set to 0), K = I ^ D */
    stI.xX = R3_FMS(stJ.xY, stD.xZ, stJ.xZ * stD.xY);
    stI.xY = R3_FMS(stJ.xZ, stD.xX, stJ.xX * stD.xZ);
    stI.xZ = xZero;
    stK.xX = R3_FMS(stI.xY, stD.xZ, xZero * stD.xY);
    stK.xY = R3_FMS(xZero, stD.xX, stI.xX * stD.xZ);
    stK.xZ = R3_FMS(stI.xX, stD.xY, stI.xY * stD.xX);
    bNewKUp = !(fn_xSignBits(stK.xZ) < xZero);
    if (bOldKUp != bNewKUp)
        fn_vNegateWords(&stK);
    /* I = D ^ K, puis I et K normés | EN: I = D ^ K, then I and K normalized */
    stI.xX = R3_FMS(stD.xY, stK.xZ, stD.xZ * stK.xY);
    stI.xY = R3_FMS(stD.xZ, stK.xX, stD.xX * stK.xZ);
    stI.xZ = R3_FMS(stD.xX, stK.xY, stD.xY * stK.xX);
    fn_vNormalize(&stI);
    fn_vNormalize(&stK);
    MAT_fn_vSetRotationVectors(p_stMatrix, &stI, &stD, &stK);
}

/* Position finale (171, 174, 240…) : translation de la matrice, et de la dynamique pour 171 et 174
 * EN: Final position (171, 174, 240…): translation of the matrix, and of the dynamics for 171 and 174 */
static void fn_vSetTranslation(AI_tdst3DProc *p_st3D, MAT_tdstTransformation *p_stMatrix)
{
    DNM_stDynamics *p_stDynamics;

    if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
        p_stMatrix->eType = MAT_C_ucTranslation;
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xX, &p_st3D->stVector.xX);
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xY, &p_st3D->stVector.xY);
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xZ, &p_st3D->stVector.xZ);
    p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
    if ((p_st3D->eProcId == AI_C_e3DSetPosition || p_st3D->eProcId == AI_C_e3DTranslate) && p_st3D->p_stDynam != NULL
        && fn_p_stDynamGetDynamics(p_st3D->p_stDynam) != NULL) {
        p_stDynamics = fn_p_stDynamGetDynamics(p_st3D->p_stDynam);
        MEC_vImposeTranslation(p_stDynamics, &p_st3D->stVector);
    }
}

/* Translation relative (174, 241, et après une rotation autour d'un point) : ajoutée à la position
 * EN: Relative translation (174, 241, and after a rotation around a point): added to the position */
static void fn_vAddTranslation(AI_tdst3DProc *p_st3D, MAT_tdstTransformation *p_stMatrix)
{
    MTH3D_tdstVector stPos;

    if (!p_st3D->bAbsolute)
        MAT_fn_vApplyOnVector(&p_st3D->stVector, &p_st3D->stOldMatrix, &p_st3D->stVector);
    fn_vCopyWords(&stPos, AI_M_pstTranslation(p_stMatrix));
    p_st3D->stVector.xX = p_st3D->stVector.xX + stPos.xX;
    p_st3D->stVector.xY = p_st3D->stVector.xY + stPos.xY;
    p_st3D->stVector.xZ = p_st3D->stVector.xZ + stPos.xZ;
    fn_vSetTranslation(p_st3D, p_stMatrix);
}

/* Après une rotation autour d'un point : déplacement qui garde le point fixe (point repéré avant - après)
 * EN: After a rotation around a point: displacement that keeps the point fixed (point as located before - after) */
static void fn_vKeepPivot(AI_tdst3DProc *p_st3D, MAT_tdstTransformation *p_stMatrix, MTH3D_tdstVector *p_stPivot)
{
    MAT_fn_vApplyOnVector(&p_st3D->stVector, p_stMatrix, p_stPivot);
    fn_vSub(&p_st3D->stVector, &p_st3D->stPivotWorld, &p_st3D->stVector);
    fn_vAddTranslation(p_st3D, p_stMatrix);
}

/* Application à la matrice ; rend 0 si rien n'est à recalculer ensuite (identifiants sans effet), 2 pour un
 * arrêt immédiat (super-objet sans échelle)
 * EN: Application to the matrix; returns 0 if nothing needs recomputing afterwards (identifiers with no effect),
 * 2 for an immediate stop (superobject without scale) */
static ubiU8 fn_ucApply3D(AI_tdst3DProc *p_st3D, MAT_tdstTransformation *p_stMatrix)
{
    MTH3D_tdstVector stScale;
    ubiU32 ulFlags;
    ubiS32 eProcId = p_st3D->eProcId;

    switch (eProcId) {
    case AI_C_e3DRotateAxisPivot:
    case AI_C_e3DChannelRotateAxisPivot:
        MAT_fn_vApplyOnVector(&p_st3D->stPivotWorld, p_stMatrix, &p_st3D->stPivot);
        /* puis comme 180 | EN: then like 180 */
    case AI_C_e3DRotateAxis:
    case AI_C_e3DChannelRotateAxis:
        fn_vNormalize(&p_st3D->stVector);
        MAT_fn_vRotateAroundAxisNoTranslation(p_stMatrix, &p_st3D->stVector, p_st3D->xAngle);
        if (p_st3D->bPivot)
            fn_vKeepPivot(p_st3D, p_stMatrix, &p_st3D->stPivot);
        return 1;
    case AI_C_e3DCopyChannelMatrix:
        R3_MemMove(p_stMatrix, p_st3D->hChannelSO->hGlobalMatrix, sizeof(MAT_tdstTransformation));
        return 1;
    case AI_C_e3DScale:
    case AI_C_e3DChannelScale:
        if (eProcId == AI_C_e3DScale)
            p_st3D->bScaleDynamics = 1;
        ulFlags = p_st3D->hTarget->ulFlags;
        if (ulFlags & AI_C_ulSOFlagNoScale)
            return 2;
        if (ulFlags & AI_C_ulSOFlagUniformScale) {
            p_st3D->stVector.xY = p_st3D->stVector.xX;
            p_st3D->stVector.xZ = p_st3D->stVector.xX;
        }
        if (p_st3D->ucChannel != AI_C_ucNoChannel || p_st3D->p_stDynam == NULL) {
            fn_vCopy(&stScale, &p_st3D->stVector);
            MAT_fn_vSetScale(p_stMatrix, &stScale);
        }
        return 1;
    case AI_C_e3DRotateXPivot:
    case AI_C_e3DRotateXPivot + 1:
    case AI_C_e3DRotateZPivot:
    case AI_C_e3DChannelRotateXPivot:
    case AI_C_e3DChannelRotateXPivot + 1:
    case AI_C_e3DChannelRotateZPivot:
        MAT_fn_vApplyOnVector(&p_st3D->stPivotWorld, p_stMatrix, &p_st3D->stVector);
        /* puis comme 177 à 179 | EN: then like 177 to 179 */
    case AI_C_e3DRotateX:
    case AI_C_e3DRotateX + 1:
    case AI_C_e3DRotateZ:
    case AI_C_e3DChannelRotateX:
    case AI_C_e3DChannelRotateX + 1:
    case AI_C_e3DChannelRotateZ:
        /* axe : rang dans la série de trois (X, Y, Z) | EN: axis: rank in the series of three (X, Y, Z) */
        if (eProcId >= AI_C_e3DChannelRotateXPivot)
            fn_vRotateAroundBaseAxis(p_stMatrix, eProcId - AI_C_e3DChannelRotateXPivot, p_st3D->xAngle);
        else if (eProcId >= AI_C_e3DChannelRotateX)
            fn_vRotateAroundBaseAxis(p_stMatrix, eProcId - AI_C_e3DChannelRotateX, p_st3D->xAngle);
        else if (eProcId >= AI_C_e3DRotateXPivot)
            fn_vRotateAroundBaseAxis(p_stMatrix, eProcId - AI_C_e3DRotateXPivot, p_st3D->xAngle);
        else
            fn_vRotateAroundBaseAxis(p_stMatrix, eProcId - AI_C_e3DRotateX, p_st3D->xAngle);
        if (p_st3D->bPivot)
            fn_vKeepPivot(p_st3D, p_stMatrix, &p_st3D->stVector);
        return 1;
    case AI_C_e3DSightPivot:
    case AI_C_e3DChannelSightPivot:
        MAT_fn_vApplyOnVector(&p_st3D->stParam.uParam.stVector, p_stMatrix, &p_st3D->stPivot);
        /* puis comme 175 | EN: then like 175 */
    case AI_C_e3DSight:
    case AI_C_e3DChannelSight:
        fn_vSightMatrix(p_stMatrix, &p_st3D->stVector, p_st3D->bAbsolute, &p_st3D->stOldMatrix);
        if (p_st3D->bPivot) {
            MAT_fn_vApplyOnVector(&p_st3D->stPivot, p_stMatrix, &p_st3D->stPivot);
            p_st3D->stVector.xX = p_st3D->stParam.uParam.stVector.xX - p_st3D->stPivot.xX;
            p_st3D->stVector.xY = p_st3D->stParam.uParam.stVector.xY - p_st3D->stPivot.xY;
            p_st3D->stVector.xZ = p_st3D->stParam.uParam.stVector.xZ - p_st3D->stPivot.xZ;
            fn_vAddTranslation(p_st3D, p_stMatrix);
        }
        return 1;
    case AI_C_e3DTranslate:
    case AI_C_e3DChannelTranslate:
        fn_vAddTranslation(p_st3D, p_stMatrix);
        return 1;
    case AI_C_e3DChannelSetPosition:
        if (!p_st3D->bAbsolute)
            MAT_fn_vApplyOnVertex(&p_st3D->stVector, &p_st3D->stOldMatrix, &p_st3D->stVector);
        fn_vSetTranslation(p_st3D, p_stMatrix);
        return 1;
    case AI_C_e3DSetPosition:
        fn_vSetTranslation(p_st3D, p_stMatrix);
        return 1;
    }
    return 0;
}

/* 0x61dc0 — transformations d'un perso ou d'un de ses canaux (171 à 253, voir les identifiants) : les
 * arguments sont lus, la matrice globale modifiée, puis la matrice locale recalculée et la hiérarchie
 * invalidée ; pour le perso lui-même (sans canal), sa dynamique reçoit la rotation (et l'échelle) ; pour un canal,
 * les données 3D reçoivent le drapeau de matrice d'animation changée. (Correction de la décompilation : le test du
 * canal était inversé ; l'original, 0x62df4 : « clrlwi r0, r30, 24 ; cmplwi r0, 255 ; bf eq » saute la dynamique
 * quand il y a un canal. Sans elle, la mécanique remettait l'ancienne rotation et le perso de l'écran-titre ne
 * tournait plus.)
 *
 * EN: transformations of a character or one of its channels (171 to 253, see the identifiers): the arguments
 * are read, the global matrix modified, then the local matrix recomputed and the hierarchy invalidated; for the
 * character itself (without a channel), its dynamics receives the rotation (and the scale); for a channel, the
 * 3D data receives the changed animation matrix flag. (Decompilation fix: the channel test was reversed; the
 * original, 0x62df4: "clrlwi r0, r30, 24 ; cmplwi r0, 255 ; bf eq" skips the dynamics when there is a channel.
 * Without it, the mechanics restored the old rotation and the title screen character no longer turned.) */
tdstNodeInterpret *fn_p_st3DProc(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    AI_tdst3DProc st3D;
    MAT_tdstTransformation *p_stMatrix;
    HIE_tdstSuperObject *hChild;
    DNM_stDynamics *p_stDynamics;
    ubiU8 ucApplied;

    /* champs lus sans être écrits selon l'identifiant : à zéro (l'original met à zéro le vecteur, l'angle et
     * les drapeaux ; le reste suit la pile à zéro du banc)
     * EN: fields read without being written depending on the identifier: zeroed (the original zeroes the vector, the
     * angle and the flags; the rest follows the test bench's zeroed stack) */
    st3D.hChannelSO = NULL;
    st3D.bAbsolute = 0;
    st3D.bPivot = 0;
    st3D.bScaleDynamics = 0;
    st3D.xAngle = 0.0f;
    st3D.stVector.xX = 0.0f;
    st3D.stVector.xY = 0.0f;
    st3D.stVector.xZ = 0.0f;
    st3D.stParam.uParam.lValue = 0;
    st3D.stParam.eType = 0;
    st3D.eProcId = p_stNode[-1].lParam;
    st3D.ucChannel = AI_C_ucNoChannel;
    st3D.hPerso = hSO;
    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(st3D.eProcId), hSO, &st3D.hPerso);
    st3D.p_stDynam = M_hEngineObject(st3D.hPerso)->h_Dynam;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &st3D.stParam);
    if (!fn_bRead3DArguments(hSO, &p_stNode, &st3D))
        return p_stNode;

    st3D.hTarget = st3D.hPerso;
    if (st3D.ucChannel != AI_C_ucNoChannel) {
        if (st3D.hChannelSO == NULL)
            return p_stNode;
        st3D.hTarget = st3D.hChannelSO;
    }
    HIE_fn_vUpdateGlobalMatrix(st3D.hTarget);
    p_stMatrix = AI_M_hGlobalMatrix(st3D.hTarget);
    if (!st3D.bAbsolute)
        R3_MemMove(&st3D.stOldMatrix, p_stMatrix, sizeof(MAT_tdstTransformation));
    ucApplied = fn_ucApply3D(&st3D, p_stMatrix);
    if (ucApplied == 2)
        return p_stNode;
    if (ucApplied) {
        HIE_fn_vComputeNewRelativeMatrix(st3D.hTarget);
        for (hChild = st3D.hTarget->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
            HIE_fn_vInvalidateHierarchy(hChild);
        if (st3D.ucChannel == AI_C_ucNoChannel && st3D.p_stDynam != NULL) {
            p_stDynamics = fn_p_stDynamGetDynamics(st3D.p_stDynam);
            if (p_stDynamics != NULL) {
                if (st3D.bScaleDynamics) {
                    p_stDynamics->m_stScale.xX = st3D.stVector.xX;
                    p_stDynamics->m_stScale.xY = st3D.stVector.xY;
                    p_stDynamics->m_stScale.xZ = st3D.stVector.xZ;
                    p_stDynamics->ulEndFlags |= AI_C_ulDNMEndFlagScale;
                }
                MEC_vImposeRotationMatrix(fn_p_stDynamGetDynamics(st3D.p_stDynam), p_stMatrix);
            }
        }
    }
    if (st3D.ucChannel != AI_C_ucNoChannel)
        M_hEngineObject(st3D.hPerso)->h_3dData->bAnimMatrixChanged = 1;
    return p_stNode;
}
