/*
 * closest_v7.c — recherche du perso le plus proche selon un critère, dans un secteur (fn_hGetClosestPersoInSector,
 * code+0x48820 ; appelée par fn_p_stCode4PersoLePlusProche, functions8.c). Vague 7, lot mec_geo.
 * EN: closest_v7.c — search for the closest character according to a criterion, in a sector
 * (fn_hGetClosestPersoInSector, code+0x48820; called by fn_p_stCode4PersoLePlusProche, functions8.c). Wave 7,
 * mec_geo batch.
 */
#include "ai_fn1.h"
#include "../platform/r3_port.h"

extern MTH_tdxReal AI_g_xDistanceActMax;
extern MTH_tdxReal AI_g_xDistanceActMin;
extern HIE_tdstSuperObject *AI_g_hCharacterMaskedForResearch;

void MAT_fn_vApplyOnVertex(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);

#define AI_C_xClosestEpsilon 9.999999717180685e-10f /* borne nulle à 1e-9 près : pas de borne
                                                     * EN: bound zero to within 1e-9: no bound */
#define AI_C_xClosestMinCos 0.5f                    /* cône de 60° autour de la direction (158 à 165)
                                                     * EN: 60° cone around the direction (158 to 165) */
#define AI_C_xClosestOne 1.0f
#define AI_C_xClosestZero 0.0f
#define AI_C_ucMiscFlagNotSearchable 0x01           /* ucMiscFlags bit 0 : perso exclu des recherches (supposé)
                                                     * EN: ucMiscFlags bit 0: character excluded from searches
                                                     * (assumed) */

/* Critères (eFuncId) | EN: Criteria (eFuncId) */
#define AI_C_eClosestDistanceFirst 154              /* 154, 155 : distance seule | EN: 154, 155: distance only */
#define AI_C_eClosestDistanceLast 155
#define AI_C_eClosestConeFirst 158                  /* 158 à 165 : dans un cône autour de la direction
                                                     * EN: 158 to 165: in a cone around the direction */
#define AI_C_eClosestConeLast 165
#define AI_C_eClosestBitsTableFirst 155             /* table des critères qui testent les bits 32 à 63
                                                     * EN: table of the criteria that test bits 32 to 63 */
#define AI_C_lClosestBitsTableSize 16

/* Critères qui testent ulAICustomBits plutôt que ulCustomBits (table de saut de l'original, 155 à 170)
 * EN: Criteria that test ulAICustomBits rather than ulCustomBits (original's jump table, 155 to 170) */
static const ubiU8 AI_a_ucClosestUsesAIBits[AI_C_lClosestBitsTableSize] = {
    1, 0, 0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 1, 0, 1, /* 155, 159, 161, 163, 165, 168, 170 */
};

/* Distance acceptée par les bornes AI_g_xDistanceActMin/Max (borne presque nulle : absente)
 * EN: Distance accepted by the bounds AI_g_xDistanceActMin/Max (bound nearly zero: absent) */
static ACP_tdxBool AI_fn_bInDistanceRange(MTH_tdxReal xDistance)
{
    MTH_tdxReal xMin = AI_g_xDistanceActMin, xMax;

    if (!(xDistance > xMin) && !(M_Abs(xMin) < AI_C_xClosestEpsilon))
        return 0;
    xMax = AI_g_xDistanceActMax;
    if (!(xDistance < xMax) && !(M_Abs(xMax) < AI_C_xClosestEpsilon))
        return 0;
    return 1;
}

/* Inverse avec plancher : x / max(v, 1) (v < 1 : 1) | EN: Inverse with floor: x / max(v, 1) (v < 1: 1) */
static MTH_tdxReal AI_fn_xDivAtLeastOne(MTH_tdxReal x, MTH_tdxReal v)
{
    if (v < AI_C_xClosestOne)
        v = AI_C_xClosestOne;
    return x / v;
}

/* 0x48820 : parmi les persos du secteur hSector (sauf hPerso et le perso masqué ; de la famille p_stFamilyList si
 * elle est donnée ; non exclus des recherches ; portant tous les bits de ulParam), garde le meilleur selon eFuncId :
 * 154, 155 : le plus proche de p_stPosition ; 158 à 165 : le plus proche dans le cône de 60° autour de p_stSight ;
 * autres : dans les cônes horizontal (xCosA) et vertical (xCosB) devant le perso (repère p_stInvRotation), le plus
 * grand score xA/|x| + xB/|xy| + xC/|xyz| (dénominateurs au moins 1). Distances bornées par AI_g_xDistanceActMin/Max.
 * *p_xBestValue (distance) ou *p_xBestValue2 (score) est mis à jour ; rend le meilleur (hBest s'il n'y en a pas de
 * nouveau). uwUseCone n'est pas lu.
 *
 * EN: among the characters of sector hSector (except hPerso and the hidden character; of family p_stFamilyList if
 * given; not excluded from searches; having all the bits of ulParam), keeps the best according to eFuncId:
 * 154, 155: the closest to p_stPosition; 158 to 165: the closest in the 60° cone around p_stSight;
 * others: in the horizontal (xCosA) and vertical (xCosB) cones in front of the character (frame p_stInvRotation),
 * the highest score xA/|x| + xB/|xy| + xC/|xyz| (denominators at least 1). Distances bounded by
 * AI_g_xDistanceActMin/Max. *p_xBestValue (distance) or *p_xBestValue2 (score) is updated; returns the best
 * (hBest if there is no new one). uwUseCone is not read. */
HIE_tdstSuperObject *fn_hGetClosestPersoInSector(HIE_tdstSuperObject *hBest, MTH_tdxReal *p_xBestValue,
                                                 MTH_tdxReal *p_xBestValue2, HIE_tdstSuperObject *hPerso,
                                                 MTH3D_tdstVector *p_stPosition, MTH3D_tdstVector *p_stSight,
                                                 MAT_tdstTransformation *p_stInvRotation,
                                                 HIE_tdstSuperObject *hSector, ubiU32 ulParam, MTH_tdxReal xA,
                                                 MTH_tdxReal xB, MTH_tdxReal xC, ubiU16 uwUseCone,
                                                 MTH_tdxReal xCosA, MTH_tdxReal xCosB, void *p_stFamilyList,
                                                 ubiS32 eFuncId)
{
    ubiU8 bAIBits, bCone;
    AI_tdstCharacterListNode *p_stNode;
    HIE_tdstSuperObject *hCharacter;
    tdstStandardGame *p_stStdGame;
    MTH3D_tdstVector stPos, stLocal;
    MTH_tdxReal xDX, xDY, xDZ, xDistance, xInv, xHoriz, xVert, xScore;
    ubiU32 ulBits;

    bAIBits = (ubiU32)(eFuncId - AI_C_eClosestBitsTableFirst) < AI_C_lClosestBitsTableSize
                  ? AI_a_ucClosestUsesAIBits[eFuncId - AI_C_eClosestBitsTableFirst]
                  : 0;
    bCone = eFuncId >= AI_C_eClosestConeFirst && eFuncId <= AI_C_eClosestConeLast;

    for (p_stNode = ((AI_tdstSector *)hSector->hLinkedObject)->p_stFirstCharacter; p_stNode != NULL;
         p_stNode = p_stNode->p_stNext) {
        hCharacter = p_stNode->hCharacter;
        if (hCharacter == hPerso)
            continue;
        if (p_stFamilyList != NULL && (void *)M_hEngineObject(hCharacter)->h_3dData->h_Family != p_stFamilyList)
            continue;
        if (AI_g_hCharacterMaskedForResearch == hCharacter)
            continue;
        p_stStdGame = M_hEngineObject(hCharacter)->h_StandardGame;
        ulBits = 0;
        if (p_stStdGame != NULL)
            ulBits = bAIBits ? p_stStdGame->ulAICustomBits : p_stStdGame->ulCustomBits;
        if (p_stStdGame == NULL)
            continue;
        if (p_stStdGame->ucMiscFlags & AI_C_ucMiscFlagNotSearchable)
            continue;
        if ((ulParam & ulBits) != ulParam)
            continue;
        R3_CopyWord(&stPos.xX, &((MAT_tdstTransformation *)hCharacter->hGlobalMatrix)->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&stPos.xY, &((MAT_tdstTransformation *)hCharacter->hGlobalMatrix)->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&stPos.xZ, &((MAT_tdstTransformation *)hCharacter->hGlobalMatrix)->stTransformMatrix.stCol_3.xZ);

        if (eFuncId == AI_C_eClosestDistanceFirst || eFuncId == AI_C_eClosestDistanceLast) {
            xDY = stPos.xY - p_stPosition->xY;
            xDX = stPos.xX - p_stPosition->xX;
            xDZ = stPos.xZ - p_stPosition->xZ;
            xDistance = (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
            if (!(xDistance < *p_xBestValue) || !AI_fn_bInDistanceRange(xDistance))
                continue;
            *p_xBestValue = xDistance;
            hBest = hCharacter;
        } else if (bCone) {
            /* direction normée vers le perso, dans le cône de 60° autour de p_stSight
             * EN: normalized direction toward the character, in the 60° cone around p_stSight */
            xDY = p_stPosition->xY - stPos.xY;
            xDX = p_stPosition->xX - stPos.xX;
            xDZ = p_stPosition->xZ - stPos.xZ;
            xInv = AI_C_xClosestOne / (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
            stPos.xX = xDX * xInv;
            stPos.xY = xInv * xDY;
            stPos.xZ = xInv * xDZ;
            if (!(R3_FMA(p_stSight->xZ, stPos.xZ, R3_FMA(p_stSight->xX, stPos.xX, p_stSight->xY * stPos.xY))
                  > AI_C_xClosestMinCos))
                continue;
            /* sic : distance entre la direction normée et la position (et non entre les deux persos)
             * EN: sic: distance between the normalized direction and the position (and not between the two
             * characters) */
            xDY = stPos.xY - p_stPosition->xY;
            xDX = stPos.xX - p_stPosition->xX;
            xDZ = stPos.xZ - p_stPosition->xZ;
            xDistance = (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
            if (!(xDistance < *p_xBestValue) || !AI_fn_bInDistanceRange(xDistance))
                continue;
            *p_xBestValue = xDistance;
            hBest = hCharacter;
        } else {
            /* position dans le repère du perso : devant lui selon -Y
             * EN: position in the frame of the character: in front of it along -Y */
            MAT_fn_vApplyOnVertex(&stLocal, p_stInvRotation, &stPos);
            xHoriz = (MTH_tdxReal)sqrt(
                (double)(AI_C_xClosestZero * AI_C_xClosestZero + (stLocal.xX * stLocal.xX + stLocal.xY * stLocal.xY)));
            xVert = (MTH_tdxReal)sqrt(
                (double)(stLocal.xZ * stLocal.xZ + (AI_C_xClosestZero * AI_C_xClosestZero + stLocal.xY * stLocal.xY)));
            if (!(R3_BitsFloat(R3_FloatBits(stLocal.xY) ^ 0x80000000u) > xCosA * xHoriz))
                continue;
            if (!(R3_BitsFloat(R3_FloatBits(stLocal.xY) ^ 0x80000000u) > xCosB * xVert))
                continue;
            xDistance = (MTH_tdxReal)sqrt(
                (double)(stLocal.xZ * stLocal.xZ + (stLocal.xX * stLocal.xX + stLocal.xY * stLocal.xY)));
            xScore = AI_fn_xDivAtLeastOne(xA, M_Abs(stLocal.xX));
            xScore = xScore + AI_fn_xDivAtLeastOne(
                                  xB, (MTH_tdxReal)sqrt((double)(stLocal.xX * stLocal.xX + stLocal.xY * stLocal.xY)));
            xScore = xScore + AI_fn_xDivAtLeastOne(xC, xDistance);
            if (!(xScore > *p_xBestValue2) || !AI_fn_bInDistanceRange(xDistance))
                continue;
            *p_xBestValue2 = xScore;
            hBest = hCharacter;
        }
    }
    return hBest;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
HIE_tdstSuperObject *AI_g_hCharacterMaskedForResearch;   /* données+0x16b940 */
MTH_tdxReal AI_g_xDistanceActMax;   /* données+0x16b938 */
MTH_tdxReal AI_g_xDistanceActMin;   /* données+0x16b93c */
#endif /* R3_NATIVE */
