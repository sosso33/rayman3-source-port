/*
 * lnk_cutpoint.c — liens entre deux persos (module LNK) : gestion des points de coupure (insertion, suppression,
 * lissage d'un point, découpe d'un segment qui traverse un obstacle). Rangé dans src/cam (lot « cameras » de la
 * vague 7) ; à déplacer dans src/lnk ou à côté de src/ai_interp/link.c. LNK_tdstLinkActor : src/lnk/lnk.h.
 *
 * EN: lnk_cutpoint.c — links between two characters (LNK module): management of cut points (insertion, removal,
 * smoothing of a point, splitting of a segment that crosses an obstacle). Filed in src/cam ("cameras" batch
 * of wave 7); to be moved to src/lnk or next to src/ai_interp/link.c. LNK_tdstLinkActor: src/lnk/lnk.h.
 */
#include "../lnk/lnk.h"
#include "../platform/r3_port.h"
#include <stdint.h>

/* Lancer de rayon de l'IA (fn_vComputeCollideResult ; globales de src/ai_interp et src/ai_fn2)
 * EN: AI ray cast (fn_vComputeCollideResult; globals of src/ai_interp and src/ai_fn2) */
extern MTH3D_tdstVector AI_g_stCollideRayOrigin;
extern MTH3D_tdstVector AI_g_stCollideRayDirection;
extern ubiU32 AI_g_ulCollideRayFlags;
extern ubiU32 AI_g_ulCollideRayTime;
extern HIE_tdstSuperObject *AI_g_ulCollideRayResultB; /* super-objet touché par le rayon (supposé)
                                                       * EN: superobject hit by the ray (assumed) */
extern MTH3D_tdstVector AI_g_stCollideRayNormal;
extern MTH3D_tdstVector CSH_g_stObstacleNormal;
extern MTH3D_tdstVector LNK_g_stDefaultCutPoint;
extern void *LNK_g_a_lInitParams[];

void fn_vComputeCollideResult(HIE_tdstSuperObject *hSO);
void AGO_vAddParticle(ubiU32 ulType, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, void *p_vData,
                      MTH_tdxReal xSize);
void fn_InsertCutPoint(LNK_tdstLinkActor *p_stActor, MTH3D_tdstVector *p_stPosition, MTH3D_tdstVector *p_stDirection,
                       MTH3D_tdstVector *p_stSpeed, int iIndex);

/* Événements réseau (LinkNetEventType) | EN: Network events (LinkNetEventType) */
#define LNK_C_eNetEventInsertPosition 100
#define LNK_C_eNetEventInsertDirection 101
#define LNK_C_eNetEventInsertSpeed 102
#define LNK_C_eNetEventDelete 103

#define LNK_C_lStateReverse 3
#define LNK_C_ulParticleType 45
#define LNK_C_xParticleSize 4.0f
#define LNK_C_ucMaxCutPoints 100          /* capacité de a_stCutPoints | EN: capacity of a_stCutPoints */
#define LNK_C_ulRayFlagsCut 2            /* drapeaux du rayon de fn_CheckNewCutPoint (rôle inconnu)
                                          * EN: ray flags of fn_CheckNewCutPoint (unknown role) */
#define LNK_C_xMinInsertDistance 0.001   /* distance minimale à chaque voisin pour insérer un point
                                          * EN: minimum distance to each neighbor to insert a point */
#define LNK_C_xBendThreshold 0.125f      /* somme des cosinus au-delà de laquelle le point avance avec sa vitesse
                                          * EN: sum of cosines beyond which the point advances with its speed */
#define LNK_C_xSpeedStep 0.5f
#define LNK_C_xSmoothFactor 0.33329999446868896f   /* 0x3eaaa64c */

/* Vecteur nul au sens du bit de signe près (±0 sur les trois composantes)
 * EN: Zero vector up to the sign bit (±0 on all three components) */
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

/* Prépare le lancer de rayon (origine, direction, drapeaux, heure) puis le lance depuis le perso du lien
 * EN: Prepares the ray cast (origin, direction, flags, time) then casts it from the link's character */
static void LNK_fn_vCastRay(LNK_tdstLinkActor *p_stActor, MTH_tdxReal xDX, MTH_tdxReal xDY, MTH_tdxReal xDZ,
                            ubiU32 ulFlags)
{
    AI_g_stCollideRayDirection.xX = xDX;
    AI_g_stCollideRayDirection.xY = xDY;
    AI_g_stCollideRayDirection.xZ = xDZ;
    AI_g_ulCollideRayFlags = ulFlags;
    AI_g_ulCollideRayTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    AI_g_ulCollideRayResultB = NULL;
    fn_vComputeCollideResult(p_stActor->hPerso);
}

/* 0x91a60 — retire les points de coupure ucFrom … ucTo (événement réseau pour chacun), décale la suite et remet
 * à zéro la position du premier emplacement libéré
 * EN: removes cut points ucFrom … ucTo (network event for each), shifts the following ones and resets the
 * position of the first freed slot */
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

/* Distance de p_stA au point de coupure (racine de la bibliothèque, ramenée en simple précision)
 * EN: Distance from p_stA to the cut point (library square root, brought back to single precision) */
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
 * confondu avec l'un d'eux) et envoie position, direction et vitesse sur le réseau
 * EN: inserts a cut point at rank iIndex (at the end of the list, or between two points if it does not
 * coincide with one of them) and sends position, direction and speed over the network */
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
                 * (décalage au-delà du tableau) : le premier point n'est sans doute jamais inséré ainsi
                 * EN: sic: 8-bit counter; with iIndex == 0 it wraps from 0 to 255 and the loop does not end
                 * (shift past the array): the first point is probably never inserted this way */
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
 * de leur segment, sauf obstacle sur sa direction
 * EN: smooths cut point uwIndex + 1 between its neighbors: if it has a speed and the link is bent enough there
 * (sum of cosines between the speed and the directions of the neighbors), it advances by half the speed one
 * way or the other, unless there is an obstacle; then, if its two neighbors see each other, it is moved
 * toward the middle of their segment, unless there is an obstacle in its direction */
void fn_MoveCutPoint(LNK_tdstLinkActor *p_stActor, ubiU16 uwIndex)
{
    LNK_tdstCutPoint *p_stPrev = &p_stActor->a_stCutPoints[uwIndex];
    LNK_tdstCutPoint *p_stCut = &p_stActor->a_stCutPoints[uwIndex + 1];
    LNK_tdstCutPoint *p_stNext = &p_stActor->a_stCutPoints[uwIndex + 2];
    MTH3D_tdstVector stNew = { 0.0f, 0.0f, 0.0f };   /* lu seulement s'il a été calculé
                                                      * EN: read only if it was computed */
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

    /* les deux voisins se voient-ils ? | EN: do the two neighbors see each other? */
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
        /* rayon de part et d'autre du point le long de sa direction
         * EN: ray on either side of the point along its direction */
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
 * moyenne des deux obstacles, ou leur produit vectoriel quand elles s'annulent)
 * EN: does segment uwIndex → uwIndex + 1 cross an obstacle (other than the two ends of the link)?
 * Straight link: particle and return. Otherwise a cut point is inserted at rank uwIndex + 1, at the contact
 * point moved away from the obstacle (single contact), or between the forward and return contacts (mean
 * direction of the two obstacles, or their cross product when they cancel out) */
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
    hTouched = AI_g_ulCollideRayResultB;
    if (p_stActor->hEndObject == hTouched || p_stActor->hStartObject == hTouched)
        return;
    if (p_stActor->lFlagStraight != 0) {
        AGO_vAddParticle(LNK_C_ulParticleType, &AI_g_stCollideRayNormal, &AI_g_stCollideRayNormal,
                         LNK_g_a_lInitParams[p_stActor->ucFlag1d], LNK_C_xParticleSize);
        p_stActor->lState = LNK_C_lStateReverse;
        fn_StateConstructor(p_stActor);
        return;
    }

    /* rayon retour | EN: return ray */
    lNewIndex = uwIndex + 1;
    LNK_fn_vCopyVector(&stHit1, &AI_g_stCollideRayNormal);
    LNK_fn_vCopyVector(&stNormal1, &CSH_g_stObstacleNormal);
    LNK_fn_vCopyVector(&AI_g_stCollideRayOrigin, &p_stNextCut->stPosition);
    LNK_fn_vCastRay(p_stActor, p_stCut->stPosition.xX - p_stNextCut->stPosition.xX,
                    p_stCut->stPosition.xY - p_stNextCut->stPosition.xY,
                    p_stCut->stPosition.xZ - p_stNextCut->stPosition.xZ, LNK_C_ulRayFlagsCut);
    if (LNK_fn_bIsNullVector(&AI_g_stCollideRayNormal)) {
        /* contact unique : point écarté de l'obstacle | EN: single contact: point moved away from the obstacle */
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
    /* produit vectoriel des deux normales (MTH3D_M_vCrossProductVector)
     * EN: cross product of the two normals (MTH3D_M_vCrossProductVector) */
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
    /* milieu des contacts, direction moyenne des obstacles
     * EN: middle of the contacts, mean direction of the obstacles */
    stPos.xX = (stHit1.xX + stHit2.xX) * LNK_C_xSpeedStep;
    stPos.xY = LNK_C_xSpeedStep * (stHit1.xY + stHit2.xY);
    stPos.xZ = LNK_C_xSpeedStep * (stHit1.xZ + stHit2.xZ);
    stDir.xX = (stNormal1.xX + stNormal2.xX) * LNK_C_xSpeedStep;
    stDir.xY = LNK_C_xSpeedStep * (stNormal1.xY + stNormal2.xY);
    stDir.xZ = LNK_C_xSpeedStep * (stNormal1.xZ + stNormal2.xZ);
    if (LNK_fn_bIsNullVector(&stDir)) {
        /* obstacles opposés : rayon de part et d'autre du milieu, d'après les autres positions des extrémités
         * EN: opposite obstacles: ray on either side of the middle, from the other positions of the ends */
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
        /* les deux extrémités du segment reviennent à leur autre position
         * EN: both ends of the segment return to their other position */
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

/* ---- Vague 11 : distance entre deux segments, suppression d'un point inutile ----
 * EN: ---- Wave 11: distance between two segments, removal of a useless point ---- */

/* Résultat de fn_stSegmentDistance (même disposition que la vue de src/ai_interp/link.c, son appelant)
 * EN: Result of fn_stSegmentDistance (same layout as the view in src/ai_interp/link.c, its caller) */
typedef struct LNK_tdstSegmentDistance {
    MTH_tdxReal xDistance;                 /* +0x00 carré de la distance ; -1 : pas de rapprochement intérieur
                                            * EN: +0x00 squared distance; -1: no interior closest approach */
    MTH3D_tdstVector stPoint;              /* +0x04 milieu des deux points les plus proches
                                            * EN: +0x04 middle of the two closest points */
} LNK_tdstSegmentDistance;

extern LNK_tdstSegmentDistance LNK_g_stSegmentDistance;

LNK_tdstSegmentDistance *fn_stSegmentDistance(LNK_tdstLinkActor *p_stActor, ubiU16 uwSegA, ubiU16 uwSegB);
ubiS32 fn_CheckDeletedCutPoint(LNK_tdstLinkActor *p_stActor, ubiS32 lIndex);

#define LNK_C_xNoDistance (-1.0f)                /* segments parallèles, ou plus proches hors des segments
                                                  * EN: parallel segments, or closest outside the segments */
#define LNK_C_xHalf 0.5f
#define LNK_C_dMinSegmentLength 0.1              /* longueur (double) en dessous de laquelle le point est retiré
                                                  * EN: length (double) below which the point is removed */

/* 0x907c0 — rapprochement de deux segments du lien (points uwSegA → uwSegA + 1 et uwSegB → uwSegB + 1) :
 * paramètres s, t des points les plus proches ; s'ils sont tous deux dans [0, 1], carré de la distance et
 * milieu de ces deux points, sinon distance -1. Rend un résultat statique.
 * EN: closest approach of two segments of the link (points uwSegA → uwSegA + 1 and uwSegB → uwSegB + 1):
 * parameters s, t of the closest points; if both are in [0, 1], squared distance and middle of these two
 * points, otherwise distance -1. Returns a static result. */
LNK_tdstSegmentDistance *fn_stSegmentDistance(LNK_tdstLinkActor *p_stActor, ubiU16 uwSegA, ubiU16 uwSegB)
{
    LNK_tdstSegmentDistance *p_stResult = &LNK_g_stSegmentDistance;
    MTH3D_tdstVector *p_stA = &p_stActor->a_stCutPoints[uwSegA].stPosition;
    MTH3D_tdstVector *p_stA1 = &p_stActor->a_stCutPoints[uwSegA + 1].stPosition;
    MTH3D_tdstVector *p_stB = &p_stActor->a_stCutPoints[uwSegB].stPosition;
    MTH3D_tdstVector *p_stB1 = &p_stActor->a_stCutPoints[uwSegB + 1].stPosition;
    MTH3D_tdstVector stU, stV, stW;  /* U = A1 - A, V = B1 - B, W = A - B */
    MTH_tdxReal xUU, xUV, xVV, xUW, xVW, xWW, xDenom, xS, xT, xSum;

    stU.xX = p_stA1->xX - p_stA->xX;
    stU.xY = p_stA1->xY - p_stA->xY;
    stU.xZ = p_stA1->xZ - p_stA->xZ;
    stV.xX = p_stB1->xX - p_stB->xX;
    stV.xY = p_stB1->xY - p_stB->xY;
    stV.xZ = p_stB1->xZ - p_stB->xZ;
    stW.xX = p_stA->xX - p_stB->xX;
    stW.xY = p_stA->xY - p_stB->xY;
    stW.xZ = p_stA->xZ - p_stB->xZ;
    xUV = R3_FMA(stU.xZ, stV.xZ, R3_FMA(stU.xX, stV.xX, stU.xY * stV.xY));
    xUU = R3_FMA(stU.xZ, stU.xZ, R3_FMA(stU.xX, stU.xX, stU.xY * stU.xY));
    xVV = R3_FMA(stV.xZ, stV.xZ, R3_FMA(stV.xX, stV.xX, stV.xY * stV.xY));
    xVW = R3_FMA(stV.xZ, stW.xZ, R3_FMA(stV.xX, stW.xX, stV.xY * stW.xY));
    xUW = R3_FMA(stU.xZ, stW.xZ, R3_FMA(stU.xX, stW.xX, stU.xY * stW.xY));
    xWW = R3_FMA(stW.xZ, stW.xZ, R3_FMA(stW.xX, stW.xX, stW.xY * stW.xY));
    xDenom = R3_FMS(xUU, xVV, (-xUV) * (-xUV));
    if (!(xDenom > 0.0f)) {
        p_stResult->xDistance = LNK_C_xNoDistance;
        return p_stResult;
    }
    xS = R3_FMS(-xUV, -xVW, xVV * xUW) / xDenom;
    xT = R3_FMS(-xUV, xUW, xUU * (-xVW)) / xDenom;
    if (xS < 0.0f || xS > 1.0f || xT < 0.0f || xT > 1.0f) {
        p_stResult->xDistance = LNK_C_xNoDistance;
        return p_stResult;
    }
    /* |W + sU - tV|² développé | EN: |W + sU - tV|² expanded */
    xSum = R3_FMA(-xVW, xT, R3_FMA(xT, (-xUV) * xS, xUW * xS));
    xSum = 2.0f * xSum;
    xSum = R3_FMA(xS, xUU * xS, xSum);
    xSum = R3_FMA(xT, xVV * xT, xSum);
    p_stResult->stPoint.xX = LNK_C_xHalf * ((stU.xX * xS + p_stA->xX) + (stV.xX * xT + p_stB->xX));
    p_stResult->xDistance = xWW + xSum;
    p_stResult->stPoint.xY = LNK_C_xHalf * ((stU.xY * xS + p_stA->xY) + (stV.xY * xT + p_stB->xY));
    p_stResult->stPoint.xZ = LNK_C_xHalf * ((stU.xZ * xS + p_stA->xZ) + (stV.xZ * xT + p_stB->xZ));
    return p_stResult;
}

/* 0x90fc0 — le point lIndex + 1 est-il inutile ? Oui si l'un des segments qui le touchent mesure moins de 0,1,
 * ou si la direction du point ne revient pas en arrière (somme des cosinus avec les deux segments non
 * négative). Dans ce cas le point lIndex prend le milieu (position et direction) des points lIndex et
 * lIndex + 1, et ce dernier est retiré.
 * EN: is point lIndex + 1 useless? Yes if one of the segments touching it is shorter than 0.1, or if the point's
 * direction does not turn back (sum of the cosines with both segments non-negative). In that case point
 * lIndex takes the middle (position and direction) of points lIndex and lIndex + 1, and the latter is
 * removed. */
ubiS32 fn_CheckDeletedCutPoint(LNK_tdstLinkActor *p_stActor, ubiS32 lIndex)
{
    LNK_tdstCutPoint *p_stCut = &p_stActor->a_stCutPoints[lIndex];
    LNK_tdstCutPoint *p_stNext = &p_stActor->a_stCutPoints[lIndex + 1];
    LNK_tdstCutPoint *p_stAfter = &p_stActor->a_stCutPoints[lIndex + 2];
    MTH3D_tdstVector stPrev, stFollow;
    MTH_tdxReal xLength2, xInvLength, xCosPrev, xCosFollow;
    ubiS32 bDelete;

    stPrev.xX = p_stCut->stPosition.xX - p_stNext->stPosition.xX;
    stPrev.xY = p_stCut->stPosition.xY - p_stNext->stPosition.xY;
    stPrev.xZ = p_stCut->stPosition.xZ - p_stNext->stPosition.xZ;
    xLength2 = stPrev.xZ * stPrev.xZ + (stPrev.xX * stPrev.xX + stPrev.xY * stPrev.xY);
    if ((double)(MTH_tdxReal)sqrt(xLength2) < LNK_C_dMinSegmentLength) {
        bDelete = 1;
    } else {
        xInvLength = 1.0f / (MTH_tdxReal)sqrt(xLength2);
        stFollow.xX = p_stAfter->stPosition.xX - p_stNext->stPosition.xX;
        stFollow.xY = p_stAfter->stPosition.xY - p_stNext->stPosition.xY;
        stFollow.xZ = p_stAfter->stPosition.xZ - p_stNext->stPosition.xZ;
        stPrev.xY = stPrev.xY * xInvLength;
        stPrev.xX = stPrev.xX * xInvLength;
        stPrev.xZ = stPrev.xZ * xInvLength;
        xCosPrev = R3_FMA(stPrev.xZ, p_stNext->stDirection.xZ,
                          R3_FMA(stPrev.xX, p_stNext->stDirection.xX, stPrev.xY * p_stNext->stDirection.xY));
        xLength2 = stFollow.xZ * stFollow.xZ + (stFollow.xX * stFollow.xX + stFollow.xY * stFollow.xY);
        if ((double)(MTH_tdxReal)sqrt(xLength2) < LNK_C_dMinSegmentLength) {
            bDelete = 1;
        } else {
            xInvLength = 1.0f / (MTH_tdxReal)sqrt(xLength2);
            stFollow.xY = stFollow.xY * xInvLength;
            stFollow.xX = stFollow.xX * xInvLength;
            stFollow.xZ = stFollow.xZ * xInvLength;
            xCosFollow = R3_FMA(stFollow.xZ, p_stNext->stDirection.xZ,
                                R3_FMA(stFollow.xX, p_stNext->stDirection.xX,
                                       stFollow.xY * p_stNext->stDirection.xY));
            bDelete = !(xCosPrev + xCosFollow < 0.0f);
        }
    }
    if (bDelete != 0) {
        p_stCut->stPosition.xX = LNK_C_xHalf * (p_stCut->stPosition.xX + p_stNext->stPosition.xX);
        p_stCut->stPosition.xY = LNK_C_xHalf * (p_stCut->stPosition.xY + p_stNext->stPosition.xY);
        p_stCut->stPosition.xZ = LNK_C_xHalf * (p_stCut->stPosition.xZ + p_stNext->stPosition.xZ);
        p_stCut->stDirection.xX = LNK_C_xHalf * (p_stCut->stDirection.xX + p_stNext->stDirection.xX);
        p_stCut->stDirection.xY = LNK_C_xHalf * (p_stCut->stDirection.xY + p_stNext->stDirection.xY);
        p_stCut->stDirection.xZ = LNK_C_xHalf * (p_stCut->stDirection.xZ + p_stNext->stDirection.xZ);
        fn_DeleteCutPoint(p_stActor, (ubiU8)(lIndex + 1), (ubiU8)(lIndex + 1));
    }
    return bDelete;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
LNK_tdstSegmentDistance LNK_g_stSegmentDistance;   /* données+0x171de8 */
#endif /* R3_NATIVE */
