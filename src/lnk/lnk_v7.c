/*
 * lnk_v7.c — liens entre deux persos (module LNK) : affichage d'un segment, raccourcissement du lien (« crunch »),
 * lancer du bout du lien avec test de collision.
 * EN: lnk_v7.c — links between two characters (LNK module): display of a segment, shortening of the link
 * ("crunch"), throwing of the link's end with collision test.
 */
#include "lnk.h"
#include "../platform/r3_port.h"
#include <stdint.h>

#define LNK_C_lAgoScaled 21                   /* type de particule dont la taille dépend de la longueur du segment
                                               * EN: particle type whose size depends on the segment length */
#define LNK_C_ulParticleOwnLink 51            /* particule d'un lien sans partenaire local mais avec partenaire
                                               * EN: particle of a link without a local partner but with a partner */
#define LNK_C_ulParticleCollision 45          /* particule au point de collision du lancer
                                               * EN: particle at the collision point of the throw */
#define LNK_C_xCollisionParticleSize 8.0f
#define LNK_C_dSegmentSizeBase 0.1
#define LNK_C_dSegmentSizeDivisor 1.5
#define LNK_C_xMilliSeconds 1000.0f
/* Résultat de fn_Launch | EN: Result of fn_Launch */
#define LNK_C_ucLaunchFlying 0
#define LNK_C_ucLaunchArrived 1
#define LNK_C_ucLaunchHit 2

extern ubiS32 LNK_g_lAgo;
extern MTH_tdxReal LNK_g_xAgo;
extern void *LNK_g_a_lInitParams[3];
extern MTH3D_tdstVector AI_g_stCollideRayOrigin;
extern MTH3D_tdstVector AI_g_stCollideRayDirection;
extern MTH3D_tdstVector AI_g_stCollideRayNormal;
extern ubiU32 AI_g_ulCollideRayFlags;
extern ubiU32 AI_g_ulCollideRayTime;
extern HIE_tdstSuperObject *AI_g_ulCollideRayResultB;   /* super-objet touché par le rayon
                                                         * EN: superobject touched by the ray */

void AGO_vAddParticle(ubiU32 ulType, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, void *p_vData,
                      MTH_tdxReal xSize);
void fn_vComputeCollideResult(HIE_tdstSuperObject *hSO);
MTH_tdxReal fn_xLinkLength(LNK_tdstLinkActor *p_stActor, ubiU8 ucFrom, ubiU8 ucTo);
void fn_DisplayLinkSegment(LNK_tdstLinkActor *p_stActor, ubiU16 uwFrom, ubiU16 uwTo);

/* Longueur d'un vecteur (sqrt de la MSL en double, somme z² + (x² + y²) en simple précision)
 * EN: Length of a vector (MSL sqrt in double, sum z² + (x² + y²) in single precision) */
static MTH_tdxReal LNK_fn_xNorm(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ)
{
    return (MTH_tdxReal)sqrt(xZ * xZ + (xX * xX + xY * xY));
}

/* Avance de la trame : vitesse de lancer × durée de la trame (1 si la durée est nulle)
 * EN: Advance of the frame: throw speed × frame duration (1 if the duration is zero) */
static MTH_tdxReal LNK_fn_xFrameStep(LNK_tdstLinkActor *p_stActor)
{
    MTH_tdxReal xDt = (MTH_tdxReal)(ubiU32)(p_stActor->ulCurrentTime - p_stActor->ulTime14a0);

    if (xDt > 0.0f)
        return p_stActor->xLaunchSpeed * xDt / LNK_C_xMilliSeconds;
    return 1.0f;
}

/* 0x8f520 — affiche le segment du lien entre deux points de coupure (particules)
 * EN: displays the segment of the link between two cut points (particles) */
void fn_DisplayLinkSegment(LNK_tdstLinkActor *p_stActor, ubiU16 uwFrom, ubiU16 uwTo)
{
    MTH_tdxReal xSize;
    ubiU32 ulType;

    if (LNK_g_lAgo == LNK_C_lAgoScaled) {
        MTH3D_tdstVector *p_stA = &p_stActor->a_stCutPoints[uwFrom].stPosition;
        MTH3D_tdstVector *p_stB = &p_stActor->a_stCutPoints[uwTo].stPosition;
        MTH_tdxReal xLength = LNK_fn_xNorm(p_stB->xX - p_stA->xX, p_stB->xY - p_stA->xY, p_stB->xZ - p_stA->xZ);

        xSize = (MTH_tdxReal)floor(LNK_C_dSegmentSizeBase + (double)xLength / LNK_C_dSegmentSizeDivisor);
    } else {
        xSize = LNK_g_xAgo;
    }
    if (p_stActor->bHasPartner == 0 && p_stActor->hPartner != NULL)
        ulType = LNK_C_ulParticleOwnLink;
    else
        ulType = (ubiU32)LNK_g_lAgo;
    AGO_vAddParticle(ulType, &p_stActor->a_stCutPoints[uwFrom].stPosition, &p_stActor->a_stCutPoints[uwTo].stPosition,
                     LNK_g_a_lInitParams[p_stActor->bHasPartner == 0], xSize);
}

/* 0x90030 — raccourcit le lien de l'avance de la trame : garde les points de coupure jusqu'à la longueur voulue et
 * place le dernier sur son segment ; rend 1 s'il n'y a qu'un point, 0 sinon
 * EN: shortens the link by the frame's advance: keeps the cut points up to the wanted length and
 * places the last one on its segment; returns 1 if there is only one point, 0 otherwise */
ubiS32 fn_CrunchLink(LNK_tdstLinkActor *p_stActor)
{
    MTH_tdxReal xStep = LNK_fn_xFrameStep(p_stActor);
    MTH_tdxReal xDx = 0.0f, xDy = 0.0f, xDz = 0.0f;
    MTH_tdxReal xSum = 0.0f;
    MTH_tdxReal xTarget;
    MTH_tdxReal xLength2;
    MTH_tdxReal xLength;
    ubiU8 ucNbCutPoints = p_stActor->ucNbCutPoints;
    ubiS32 lLast;
    ubiU8 ucI;

    if (ucNbCutPoints <= 1)
        return 1;
    lLast = ucNbCutPoints - 1;
    xTarget = fn_xLinkLength(p_stActor, 0, (ubiU8)lLast) - xStep;
    for (ucI = 0; (ubiS32)ucI < lLast && xSum < xTarget; ucI++) {
        MTH3D_tdstVector *p_stA = &p_stActor->a_stCutPoints[ucI].stPosition;
        MTH3D_tdstVector *p_stB = &p_stActor->a_stCutPoints[ucI + 1].stPosition;

        xDx = p_stB->xX - p_stA->xX;
        xDy = p_stB->xY - p_stA->xY;
        xDz = p_stB->xZ - p_stA->xZ;
        xSum += LNK_fn_xNorm(xDx, xDy, xDz);
    }
    p_stActor->ucNbCutPoints = (ubiU8)(ucI + 1);
    xLength2 = xDz * xDz + (xDx * xDx + xDy * xDy);
    xLength = (MTH_tdxReal)sqrt(xLength2);
    if (xLength > 0.0f) {
        MTH3D_tdstVector *p_stPrev = &p_stActor->a_stCutPoints[ucI - 1].stPosition;
        MTH3D_tdstVector *p_stLast = &p_stActor->a_stCutPoints[ucI].stPosition;
        MTH_tdxReal xRatio;

        xSum -= (MTH_tdxReal)sqrt(xLength2);    /* racine recalculée, comme l'original
                                                 * EN: root recomputed, like the original */
        xRatio = (xTarget - xSum) / xLength;
        xDx *= xRatio;
        xDy *= xRatio;
        xDz *= xRatio;
        p_stLast->xX = xDx + p_stPrev->xX;
        p_stLast->xY = xDy + p_stPrev->xY;
        p_stLast->xZ = xDz + p_stPrev->xZ;
    }
    return 0;
}

/* 0x90240 — avance le bout du lien (point 2) vers le point 1 en testant la collision du rayon partant du point 0 :
 * rend 2 si un obstacle est touché (particule au point de collision), 1 si le bout est arrivé (direction nulle ou
 * reste plus court que l'avance), 0 sinon
 * EN: advances the end of the link (point 2) toward point 1, testing the collision of the ray from point 0:
 * returns 2 if an obstacle is hit (particle at the collision point), 1 if the end has arrived (zero
 * direction
 * or remainder shorter than the advance), 0 otherwise */
ubiU8 fn_Launch(LNK_tdstLinkActor *p_stActor)
{
    MTH_tdxReal xStep = LNK_fn_xFrameStep(p_stActor);
    MTH3D_tdstVector *p_stTarget = &p_stActor->a_stCutPoints[1].stPosition;
    MTH3D_tdstVector *p_stEnd = &p_stActor->a_stCutPoints[2].stPosition;
    MTH3D_tdstVector stDir;
    MTH_tdxReal xInvLength;
    MTH_tdxReal xDz;

    stDir.xY = p_stTarget->xY - p_stEnd->xY;
    stDir.xZ = p_stTarget->xZ - p_stEnd->xZ;
    stDir.xX = p_stTarget->xX - p_stEnd->xX;
    R3_CopyWord(&AI_g_stCollideRayOrigin.xX, &p_stActor->a_stCutPoints[0].stPosition.xX);
    R3_CopyWord(&AI_g_stCollideRayOrigin.xY, &p_stActor->a_stCutPoints[0].stPosition.xY);
    R3_CopyWord(&AI_g_stCollideRayOrigin.xZ, &p_stActor->a_stCutPoints[0].stPosition.xZ);
    R3_CopyWord(&AI_g_stCollideRayDirection.xX, &stDir.xX);
    R3_CopyWord(&AI_g_stCollideRayDirection.xY, &stDir.xY);
    R3_CopyWord(&AI_g_stCollideRayDirection.xZ, &stDir.xZ);
    AI_g_ulCollideRayFlags = 0;
    AI_g_ulCollideRayTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    AI_g_ulCollideRayResultB = NULL;
    fn_vComputeCollideResult(p_stActor->hPerso);

    if ((R3_FloatBits(AI_g_stCollideRayNormal.xX) & 0x7fffffffu) != 0
        || (R3_FloatBits(AI_g_stCollideRayNormal.xY) & 0x7fffffffu) != 0
        || (R3_FloatBits(AI_g_stCollideRayNormal.xZ) & 0x7fffffffu) != 0) {
        AGO_vAddParticle(LNK_C_ulParticleCollision, &AI_g_stCollideRayNormal, &AI_g_stCollideRayNormal,
                         LNK_g_a_lInitParams[p_stActor->ucFlag1d], LNK_C_xCollisionParticleSize);
        return LNK_C_ucLaunchHit;
    }
    if ((R3_FloatBits(stDir.xX) & 0x7fffffffu) == 0 && (R3_FloatBits(stDir.xY) & 0x7fffffffu) == 0
        && (R3_FloatBits(stDir.xZ) & 0x7fffffffu) == 0)
        return LNK_C_ucLaunchArrived;

    /* le bout avance de xStep vers le point 1 | EN: the end advances by xStep toward point 1 */
    xInvLength = 1.0f / LNK_fn_xNorm(stDir.xX, stDir.xY, stDir.xZ);
    stDir.xX = stDir.xX * xInvLength * xStep;
    stDir.xY = xStep * (xInvLength * stDir.xY);
    xDz = xStep * (xInvLength * stDir.xZ);
    p_stEnd->xX = p_stEnd->xX + stDir.xX;
    p_stEnd->xY = p_stEnd->xY + stDir.xY;
    p_stEnd->xZ = p_stEnd->xZ + xDz;
    stDir.xY = p_stTarget->xY - p_stEnd->xY;
    stDir.xX = p_stTarget->xX - p_stEnd->xX;
    stDir.xZ = p_stTarget->xZ - p_stEnd->xZ;
    return LNK_fn_xNorm(stDir.xX, stDir.xY, stDir.xZ) < xStep;
}
