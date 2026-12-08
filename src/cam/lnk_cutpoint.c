/*
 * lnk_cutpoint.c — liens entre deux persos (module LNK) : gestion des points de coupure (insertion, suppression,
 * lissage d'un point, découpe d'un segment qui traverse un obstacle). Rangé dans src/cam (lot « cameras » de la
 * vague 7) ; à déplacer dans src/lnk ou à côté de src/ai_interp/link.c. LNK_tdstLinkActor : src/lnk/lnk.h.
 */
#include "../lnk/lnk.h"
#include "../platform/r3_port.h"
#include <stdint.h>

/* Lancer de rayon de l'IA (fn_vComputeCollideResult ; globales de src/ai_interp et src/ai_fn2) */
extern MTH3D_tdstVector AI_g_stCollideRayOrigin;
extern MTH3D_tdstVector AI_g_stCollideRayDirection;
extern ubiU32 AI_g_ulCollideRayFlags;
extern ubiU32 AI_g_ulCollideRayTime;
extern ubiU32 AI_g_ulCollideRayResultB;          /* super-objet touché par le rayon (supposé) */
extern MTH3D_tdstVector AI_g_stCollideRayNormal;
extern MTH3D_tdstVector CSH_g_stObstacleNormal;
extern MTH3D_tdstVector LNK_g_stDefaultCutPoint;
extern ubiS32 LNK_g_a_lInitParams[];

void fn_vComputeCollideResult(HIE_tdstSuperObject *hSO);
void AGO_vAddParticle(ubiU32 ulType, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, void *p_vData,
                      MTH_tdxReal xSize);
void fn_InsertCutPoint(LNK_tdstLinkActor *p_stActor, MTH3D_tdstVector *p_stPosition, MTH3D_tdstVector *p_stDirection,
                       MTH3D_tdstVector *p_stSpeed, int iIndex);

/* Événements réseau (LinkNetEventType) */
#define LNK_C_eNetEventInsertPosition 100
#define LNK_C_eNetEventInsertDirection 101
#define LNK_C_eNetEventInsertSpeed 102
#define LNK_C_eNetEventDelete 103

#define LNK_C_lStateReverse 3
#define LNK_C_ulParticleType 45
#define LNK_C_xParticleSize 4.0f
#define LNK_C_ucMaxCutPoints 100          /* capacité de a_stCutPoints */
#define LNK_C_ulRayFlagsCut 2            /* drapeaux du rayon de fn_CheckNewCutPoint (rôle inconnu) */
#define LNK_C_xMinInsertDistance 0.001   /* distance minimale à chaque voisin pour insérer un point */
#define LNK_C_xBendThreshold 0.125f      /* somme des cosinus au-delà de laquelle le point avance avec sa vitesse */
#define LNK_C_xSpeedStep 0.5f
#define LNK_C_xSmoothFactor 0.33329999446868896f   /* 0x3eaaa64c */

/* Vecteur nul au sens du bit de signe près (±0 sur les trois composantes) */
static int LNK_fn_bIsNullVector(const MTH3D_tdstVector *p_stV)
{
    return (R3_FloatBits(p_stV->xX) & 0x7fffffffu) == 0 && (R3_FloatBits(p_stV->xY) & 0x7fffffffu) == 0
        && (R3_FloatBits(p_stV->xZ) & 0x7fffffffu) == 0;
}

static void LNK_fn_vCopyVector(MTH3D_tdstVector *p_stDst, const MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* Prépare le lancer de rayon (origine, direction, drapeaux, heure) puis le lance depuis le perso du lien */
static void LNK_fn_vCastRay(LNK_tdstLinkActor *p_stActor, MTH_tdxReal xDX, MTH_tdxReal xDY, MTH_tdxReal xDZ,
                            ubiU32 ulFlags)
{
    AI_g_stCollideRayDirection.xX = xDX;
    AI_g_stCollideRayDirection.xY = xDY;
    AI_g_stCollideRayDirection.xZ = xDZ;
    AI_g_ulCollideRayFlags = ulFlags;
    AI_g_ulCollideRayTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    AI_g_ulCollideRayResultB = 0;
    fn_vComputeCollideResult(p_stActor->hPerso);
}

/* 0x91a60 — retire les points de coupure ucFrom … ucTo (événement réseau pour chacun), décale la suite et remet
 * à zéro la position du premier emplacement libéré */
void fn_DeleteCutPoint(LNK_tdstLinkActor *p_stActor, ubiU8 ucFrom, ubiU8 ucTo)
{
    LNK_tdstCutPoint *a_stCut = p_stActor->a_stCutPoints;
    ubiS32 lCount = ucTo - ucFrom + 1;
    ubiS32 i;

    if (ucFrom > ucTo || p_stActor->ucNbCutPoints == 0)
        return;
    p_stActor->ucNbCutPoints = (ubiU8)(p_stActor->ucNbCutPoints - lCount);
    for (i = ucFrom; i <= ucTo; i++)
        fn_NetSendEvent(p_stActor, LNK_C_eNetEventDelete, (ubiU8)i, &LNK_g_stDefaultCutPoint, 0.0f);
    if (ucFrom == p_stActor->ucNbCutPoints)
        return;
    for (i = ucFrom; i < p_stActor->ucNbCutPoints; i++)
        R3_MemMove(&a_stCut[i], &a_stCut[lCount + i], sizeof(LNK_tdstCutPoint));
    a_stCut[p_stActor->ucNbCutPoints].stPosition.xX = 0.0f;
    a_stCut[p_stActor->ucNbCutPoints].stPosition.xY = 0.0f;
    a_stCut[p_stActor->ucNbCutPoints].stPosition.xZ = 0.0f;
}

/* Distance de p_stA au point de coupure (racine de la bibliothèque, ramenée en simple précision) */
static MTH_tdxReal LNK_fn_xDistance(const MTH3D_tdstVector *p_stA, const MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xDX = p_stA->xX - p_stB->xX;
    MTH_tdxReal xDY = p_stA->xY - p_stB->xY;
    MTH_tdxReal xDZ = p_stA->xZ - p_stB->xZ;

    return (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
}

static void LNK_fn_vSetCutPoint(LNK_tdstCutPoint *p_stCut, MTH3D_tdstVector *p_stPosition,
                                MTH3D_tdstVector *p_stDirection, MTH3D_tdstVector *p_stSpeed)
{
    LNK_fn_vCopyVector(&p_stCut->stPosition, p_stPosition);
    LNK_fn_vCopyVector(&p_stCut->stDirection, p_stDirection);
    LNK_fn_vCopyVector(&p_stCut->stSpeed, p_stSpeed);
}

/* 0x91bb0 — insère un point de coupure au rang iIndex (en fin de liste, ou entre deux points s'il n'est pas
 * confondu avec l'un d'eux) et envoie position, direction et vitesse sur le réseau */
void fn_InsertCutPoint(LNK_tdstLinkActor *p_stActor, MTH3D_tdstVector *p_stPosition, MTH3D_tdstVector *p_stDirection,
                       MTH3D_tdstVector *p_stSpeed, int iIndex)
{
    LNK_tdstCutPoint *a_stCut = p_stActor->a_stCutPoints;
    ubiU8 bInsert = 1;

    if (p_stActor->ucNbCutPoints < LNK_C_ucMaxCutPoints) {
        if (iIndex == p_stActor->ucNbCutPoints) {
            LNK_fn_vSetCutPoint(&a_stCut[iIndex], p_stPosition, p_stDirection, p_stSpeed);
            p_stActor->ucNbCutPoints++;
        } else {
            ubiU8 i;

            if (iIndex > 0)
                bInsert = LNK_fn_xDistance(p_stPosition, &a_stCut[iIndex - 1].stPosition) > LNK_C_xMinInsertDistance;
            if (bInsert)
                bInsert = LNK_fn_xDistance(p_stPosition, &a_stCut[iIndex].stPosition) > LNK_C_xMinInsertDistance;
            if (bInsert) {
                /* sic : compteur sur 8 bits ; avec iIndex == 0 il repasse de 0 à 255 et la boucle ne finit pas
                 * (décalage au-delà du tableau) : le premier point n'est sans doute jamais inséré ainsi */
                for (i = (ubiU8)(p_stActor->ucNbCutPoints - 1); !(i < iIndex); i--)
                    R3_MemMove(&a_stCut[i + 1], &a_stCut[i], sizeof(LNK_tdstCutPoint));
                LNK_fn_vSetCutPoint(&a_stCut[iIndex], p_stPosition, p_stDirection, p_stSpeed);
                p_stActor->ucNbCutPoints++;
            }
        }
    }
    if (bInsert) {
        fn_NetSendEvent(p_stActor, LNK_C_eNetEventInsertPosition, (ubiU8)iIndex, p_stPosition, 0.0f);
        fn_NetSendEvent(p_stActor, LNK_C_eNetEventInsertDirection, (ubiU8)iIndex, p_stDirection, 0.0f);
        fn_NetSendEvent(p_stActor, LNK_C_eNetEventInsertSpeed, (ubiU8)iIndex, p_stSpeed, 0.0f);
    }
}

/* 0x90a00 — lisse le point de coupure uwIndex + 1 entre ses voisins : s'il a une vitesse et que le lien y est
 * assez plié (somme des cosinus entre la vitesse et les directions des voisins), il avance d'une demi-vitesse
 * dans un sens ou dans l'autre, sauf obstacle ; puis, si ses deux voisins se voient, il est rapproché du milieu
 * de leur segment, sauf obstacle sur sa direction */
void fn_MoveCutPoint(LNK_tdstLinkActor *p_stActor, ubiU16 uwIndex)
{
    LNK_tdstCutPoint *p_stPrev = &p_stActor->a_stCutPoints[uwIndex];
    LNK_tdstCutPoint *p_stCut = &p_stActor->a_stCutPoints[uwIndex + 1];
    LNK_tdstCutPoint *p_stNext = &p_stActor->a_stCutPoints[uwIndex + 2];
    MTH3D_tdstVector stNew = { 0.0f, 0.0f, 0.0f };   /* lu seulement s'il a été calculé */
    ubiS32 bMoved = 0;
    MTH_tdxReal xDX, xDY, xDZ, xInv, xDot;

    if (!LNK_fn_bIsNullVector(&p_stCut->stSpeed)) {
        xDY = p_stPrev->stPosition.xY - p_stCut->stPosition.xY;
        xDX = p_stPrev->stPosition.xX - p_stCut->stPosition.xX;
        xDZ = p_stPrev->stPosition.xZ - p_stCut->stPosition.xZ;
        xInv = 1.0f / (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
        xDot = R3_FMA(xInv * xDZ, p_stCut->stSpeed.xZ,
                      R3_FMA(xDX * xInv, p_stCut->stSpeed.xX, (xInv * xDY) * p_stCut->stSpeed.xY));
        xDX = p_stNext->stPosition.xX - p_stCut->stPosition.xX;
        xDY = p_stNext->stPosition.xY - p_stCut->stPosition.xY;
        xDZ = p_stNext->stPosition.xZ - p_stCut->stPosition.xZ;
        xInv = 1.0f / (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
        xDot = xDot + R3_FMA(xInv * xDZ, p_stCut->stSpeed.xZ,
                             R3_FMA(xDX * xInv, p_stCut->stSpeed.xX, (xInv * xDY) * p_stCut->stSpeed.xY));
        if (xDot > LNK_C_xBendThreshold) {
            bMoved = 1;
            stNew.xX = p_stCut->stPosition.xX + LNK_C_xSpeedStep * p_stCut->stSpeed.xX;
            stNew.xY = p_stCut->stPosition.xY + LNK_C_xSpeedStep * p_stCut->stSpeed.xY;
            stNew.xZ = p_stCut->stPosition.xZ + LNK_C_xSpeedStep * p_stCut->stSpeed.xZ;
        } else if (xDot < -LNK_C_xBendThreshold) {
            bMoved = 1;
            stNew.xX = p_stCut->stPosition.xX - LNK_C_xSpeedStep * p_stCut->stSpeed.xX;
            stNew.xY = p_stCut->stPosition.xY - LNK_C_xSpeedStep * p_stCut->stSpeed.xY;
            stNew.xZ = p_stCut->stPosition.xZ - LNK_C_xSpeedStep * p_stCut->stSpeed.xZ;
        }
        if (bMoved) {
            LNK_fn_vCopyVector(&AI_g_stCollideRayOrigin, &p_stCut->stPosition);
            LNK_fn_vCastRay(p_stActor, stNew.xX - p_stCut->stPosition.xX, stNew.xY - p_stCut->stPosition.xY,
                            stNew.xZ - p_stCut->stPosition.xZ, 0);
            if (LNK_fn_bIsNullVector(&AI_g_stCollideRayNormal))
                LNK_fn_vCopyVector(&p_stCut->stPosition, &stNew);
        }
    }

    /* les deux voisins se voient-ils ? */
    LNK_fn_vCopyVector(&AI_g_stCollideRayOrigin, &p_stNext->stPosition);
    LNK_fn_vCastRay(p_stActor, p_stPrev->stPosition.xX - p_stNext->stPosition.xX,
                    p_stPrev->stPosition.xY - p_stNext->stPosition.xY,
                    p_stPrev->stPosition.xZ - p_stNext->stPosition.xZ, 0);
    if (!LNK_fn_bIsNullVector(&AI_g_stCollideRayNormal))
        return;
    {
        MTH3D_tdstVector stA, stB;
        MTH3D_tdstVector *p_stDir = &p_stCut->stDirection;
        MTH3D_tdstVector *p_stPos = &p_stCut->stPosition;

        stNew.xX = p_stPos->xX + (((p_stPrev->stPosition.xX - p_stPos->xX) + p_stNext->stPosition.xX) - p_stPos->xX)
                                     * LNK_C_xSmoothFactor;
        stNew.xY = p_stPos->xY + LNK_C_xSmoothFactor
                                     * (((p_stPrev->stPosition.xY - p_stPos->xY) + p_stNext->stPosition.xY) - p_stPos->xY);
        stNew.xZ = p_stPos->xZ + LNK_C_xSmoothFactor
                                     * (((p_stPrev->stPosition.xZ - p_stPos->xZ) + p_stNext->stPosition.xZ) - p_stPos->xZ);
        /* rayon de part et d'autre du point le long de sa direction */
        stA.xX = p_stPos->xX + p_stDir->xX;
        stA.xY = p_stPos->xY + p_stDir->xY;
        stA.xZ = p_stPos->xZ + p_stDir->xZ;
        stB.xX = p_stPos->xX - p_stDir->xX;
        stB.xY = p_stPos->xY - p_stDir->xY;
        stB.xZ = p_stPos->xZ - p_stDir->xZ;
        AI_g_stCollideRayOrigin = stA;
        LNK_fn_vCastRay(p_stActor, stB.xX - stA.xX, stB.xY - stA.xY, stB.xZ - stA.xZ, 0);
        if (LNK_fn_bIsNullVector(&AI_g_stCollideRayNormal))
            LNK_fn_vCopyVector(&p_stCut->stPosition, &stNew);
    }
}

/* 0x91260 — le segment uwIndex → uwIndex + 1 traverse-t-il un obstacle (autre que les deux extrémités du lien) ?
 * Lien droit : particule et retour. Sinon un point de coupure est inséré au rang uwIndex + 1, au point de
 * contact écarté de l'obstacle (contact unique), ou entre les deux contacts aller et retour (direction
 * moyenne des deux obstacles, ou leur produit vectoriel quand elles s'annulent) */
void fn_CheckNewCutPoint(LNK_tdstLinkActor *p_stActor, ubiU16 uwIndex)
{
    LNK_tdstCutPoint *p_stCut = &p_stActor->a_stCutPoints[uwIndex];
    LNK_tdstCutPoint *p_stNextCut = &p_stActor->a_stCutPoints[uwIndex + 1];
    ubiS32 lNewIndex;
    MTH3D_tdstVector stHit1, stNormal1, stHit2, stNormal2, stCross, stPos, stDir;
    MTH_tdxReal xScale;
    HIE_tdstSuperObject *hTouched;

    LNK_fn_vCopyVector(&AI_g_stCollideRayOrigin, &p_stCut->stPosition);
    LNK_fn_vCastRay(p_stActor, p_stNextCut->stPosition.xX - p_stCut->stPosition.xX,
                    p_stNextCut->stPosition.xY - p_stCut->stPosition.xY,
                    p_stNextCut->stPosition.xZ - p_stCut->stPosition.xZ, LNK_C_ulRayFlagsCut);
    if (LNK_fn_bIsNullVector(&AI_g_stCollideRayNormal))
        return;
    hTouched = (HIE_tdstSuperObject *)(uintptr_t)AI_g_ulCollideRayResultB;
    if (hTouched == p_stActor->hEndObject || hTouched == p_stActor->hStartObject)
        return;
    if (p_stActor->lFlagStraight != 0) {
        AGO_vAddParticle(LNK_C_ulParticleType, &AI_g_stCollideRayNormal, &AI_g_stCollideRayNormal,
                         (void *)(uintptr_t)LNK_g_a_lInitParams[p_stActor->ucFlag1d], LNK_C_xParticleSize);
        p_stActor->lState = LNK_C_lStateReverse;
        fn_StateConstructor(p_stActor);
        return;
    }

    /* rayon retour */
    lNewIndex = uwIndex + 1;
    LNK_fn_vCopyVector(&stHit1, &AI_g_stCollideRayNormal);
    LNK_fn_vCopyVector(&stNormal1, &CSH_g_stObstacleNormal);
    LNK_fn_vCopyVector(&AI_g_stCollideRayOrigin, &p_stNextCut->stPosition);
    LNK_fn_vCastRay(p_stActor, p_stCut->stPosition.xX - p_stNextCut->stPosition.xX,
                    p_stCut->stPosition.xY - p_stNextCut->stPosition.xY,
                    p_stCut->stPosition.xZ - p_stNextCut->stPosition.xZ, LNK_C_ulRayFlagsCut);
    if (LNK_fn_bIsNullVector(&AI_g_stCollideRayNormal)) {
        /* contact unique : point écarté de l'obstacle */
        xScale = p_stActor->xValue2c;
        stNormal1.xX = stNormal1.xX * xScale;
        stNormal1.xY = xScale * stNormal1.xY;
        stNormal1.xZ = xScale * stNormal1.xZ;
        stHit1.xX = stHit1.xX + stNormal1.xX;
        stHit1.xY = stHit1.xY + stNormal1.xY;
        stHit1.xZ = stHit1.xZ + stNormal1.xZ;
        fn_InsertCutPoint(p_stActor, &stHit1, &stNormal1, &LNK_g_stDefaultCutPoint, lNewIndex);
        return;
    }

    LNK_fn_vCopyVector(&stHit2, &AI_g_stCollideRayNormal);
    LNK_fn_vCopyVector(&stNormal2, &CSH_g_stObstacleNormal);
    /* produit vectoriel des deux normales (MTH3D_M_vCrossProductVector) */
    stCross.xX = R3_FMS(stNormal1.xY, stNormal2.xZ, stNormal1.xZ * stNormal2.xY);
    stCross.xY = R3_FMS(stNormal1.xZ, stNormal2.xX, stNormal1.xX * stNormal2.xZ);
    stCross.xZ = R3_FMS(stNormal1.xX, stNormal2.xY, stNormal1.xY * stNormal2.xX);
    if (!LNK_fn_bIsNullVector(&stCross)) {
        MTH_tdxReal xInv = 1.0f / (MTH_tdxReal)sqrt(stCross.xZ * stCross.xZ
                                                    + (stCross.xX * stCross.xX + stCross.xY * stCross.xY));
        stCross.xX = stCross.xX * xInv;
        stCross.xY = xInv * stCross.xY;
        stCross.xZ = xInv * stCross.xZ;
    }
    /* milieu des contacts, direction moyenne des obstacles */
    stPos.xX = (stHit1.xX + stHit2.xX) * LNK_C_xSpeedStep;
    stPos.xY = LNK_C_xSpeedStep * (stHit1.xY + stHit2.xY);
    stPos.xZ = LNK_C_xSpeedStep * (stHit1.xZ + stHit2.xZ);
    stDir.xX = (stNormal1.xX + stNormal2.xX) * LNK_C_xSpeedStep;
    stDir.xY = LNK_C_xSpeedStep * (stNormal1.xY + stNormal2.xY);
    stDir.xZ = LNK_C_xSpeedStep * (stNormal1.xZ + stNormal2.xZ);
    if (LNK_fn_bIsNullVector(&stDir)) {
        /* obstacles opposés : rayon de part et d'autre du milieu, d'après les autres positions des extrémités */
        MTH_tdxReal xEX, xEY, xEZ, xRX, xRY, xRZ;

        xEX = ((p_stNextCut->stOtherPosition.xX - p_stCut->stPosition.xX) + p_stCut->stOtherPosition.xX)
              - p_stCut->stPosition.xX;
        xEY = ((p_stNextCut->stOtherPosition.xY - p_stCut->stPosition.xY) + p_stCut->stOtherPosition.xY)
              - p_stCut->stPosition.xY;
        xEZ = ((p_stNextCut->stOtherPosition.xZ - p_stCut->stPosition.xZ) + p_stCut->stOtherPosition.xZ)
              - p_stCut->stPosition.xZ;
        stCross.xX = xEX;
        stCross.xY = xEY;
        stCross.xZ = xEZ;
        stPos.xX = stPos.xX + xEX;
        stPos.xY = stPos.xY + xEY;
        stPos.xZ = stPos.xZ + xEZ;
        xRX = -2.0f * xEX;
        xRY = -2.0f * xEY;
        xRZ = -2.0f * xEZ;
        LNK_fn_vCopyVector(&AI_g_stCollideRayOrigin, &stPos);
        LNK_fn_vCastRay(p_stActor, xRX, xRY, xRZ, LNK_C_ulRayFlagsCut);
        if (!LNK_fn_bIsNullVector(&AI_g_stCollideRayNormal)) {
            LNK_fn_vCopyVector(&stPos, &AI_g_stCollideRayNormal);
            LNK_fn_vCopyVector(&stDir, &CSH_g_stObstacleNormal);
        } else {
            MTH_tdxReal xInv;

            xRX = -xRX;
            xRY = -xRY;
            xRZ = -xRZ;
            xInv = 1.0f / (MTH_tdxReal)sqrt(xRZ * xRZ + (xRX * xRX + xRY * xRY));
            stDir.xX = xInv * xRX;
            stDir.xY = xInv * xRY;
            stDir.xZ = xInv * xRZ;
        }
        /* les deux extrémités du segment reviennent à leur autre position */
        LNK_fn_vCopyVector(&p_stCut->stPosition, &p_stCut->stOtherPosition);
        LNK_fn_vCopyVector(&p_stActor->a_stCutPoints[lNewIndex].stPosition,
                           &p_stActor->a_stCutPoints[lNewIndex].stOtherPosition);
        stCross.xX = 0.0f;
        stCross.xY = 0.0f;
        stCross.xZ = 0.0f;
    }
    xScale = p_stActor->xValue2c;
    stDir.xX = stDir.xX * xScale;
    stDir.xY = xScale * stDir.xY;
    stDir.xZ = xScale * stDir.xZ;
    stPos.xX = stPos.xX + stDir.xX;
    stPos.xY = stPos.xY + stDir.xY;
    stPos.xZ = stPos.xZ + stDir.xZ;
    fn_InsertCutPoint(p_stActor, &stPos, &stDir, &stCross, lNewIndex);
}
