/*
 * ai_batch.c — module AI (lot systeme) : exécution des déplacements différés des personnages
 * (AI_g_a_stBatchEntries, remplie par src/ai_fn2/proc_ecran.c) ; inscription des variables de conception auprès de SAI.
 * Globales : src/ai_fn2/globals.tsv.
 */
#include "../ai_fn2/ai_fn2.h"
#include "../platform/r3_port.h"

#define AI_C_xOne 1.0f

void AI_vProcessSetPersoAtModulePosition(AI_tdstBatchEntry_ *p_stOrder);
void AI_vProcessSetPersoOrientation(AI_tdstBatchEntry_ *p_stOrder);
void AI_vProcessSetPersoWithPerso(AI_tdstBatchEntry_ *p_stOrder);

/* Matrices des fils à recalculer, puis la hiérarchie du personnage */
static void AI_fn_vRefreshPerso(HIE_tdstSuperObject *hPerso)
{
    HIE_tdstSuperObject *hChild;

    for (hChild = hPerso->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        HIE_fn_vInvalidateHierarchy(hChild);
    HIE_fn_vRefreshHierarchy(hPerso);
}

/* 0x62fb0 — le personnage prend la matrice globale de la cible */
void AI_vProcessSetPersoWithPerso(AI_tdstBatchEntry_ *p_stOrder)
{
    HIE_tdstSuperObject *hTarget = p_stOrder->uData.stSynchro.hTarget;
    HIE_tdstSuperObject *hPerso;
    MAT_tdstTransformation *p_stMatrix;
    tdstDynam *p_stDynam;

    if (hTarget == NULL)
        return;
    hPerso = p_stOrder->hPerso;
    HIE_fn_vUpdateGlobalMatrix(hTarget);
    if (hPerso->hFather != NULL)
        HIE_fn_vUpdateGlobalMatrix(hPerso->hFather);
    p_stMatrix = (MAT_tdstTransformation *)hPerso->hGlobalMatrix;
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    R3_MemMove(p_stMatrix, hTarget->hGlobalMatrix, sizeof(MAT_tdstTransformation));
    if (p_stDynam != NULL && fn_p_stDynamGetDynamics(p_stDynam) != NULL)
        MEC_vImposeRotationMatrix(fn_p_stDynamGetDynamics(p_stDynam), p_stMatrix);
    if (hPerso->hFather != NULL)
        HIE_fn_vComputeNewRelativeMatrix(hPerso);
    AI_fn_vRefreshPerso(hPerso);
}

/* 0x63260 — le personnage prend l'orientation du super-objet d'un canal de la cible, et la position
 * stPosition exprimée dans le repère de ce canal */
void AI_vProcessSetPersoAtModulePosition(AI_tdstBatchEntry_ *p_stOrder)
{
    tdstAChannel *d_stChannels = M_hEngineObject(p_stOrder->uData.stSynchro.hTarget)->h_3dData->hArrayOfChannels;
    HIE_tdstSuperObject *hChannelSO = d_stChannels != NULL
                                          ? d_stChannels[p_stOrder->uData.stSynchro.ucChannel].hSuperObject
                                          : NULL;
    HIE_tdstSuperObject *hPerso;
    MAT_tdstTransformation *p_stChannelMatrix, *p_stMatrix;
    tdstDynam *p_stDynam;
    MTH3D_tdstVector stPosition, stTranslation;

    if (hChannelSO == NULL)
        return;
    hPerso = p_stOrder->hPerso;
    HIE_fn_vUpdateGlobalMatrix(hChannelSO);
    HIE_fn_vUpdateGlobalMatrix(hPerso->hFather);
    p_stChannelMatrix = (MAT_tdstTransformation *)hChannelSO->hGlobalMatrix;
    p_stMatrix = (MAT_tdstTransformation *)hPerso->hGlobalMatrix;
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    MAT_fn_vApplyOnVector(&stPosition, p_stChannelMatrix, &p_stOrder->uData.stSynchro.stPosition);
    stTranslation.xX = p_stChannelMatrix->stTransformMatrix.stCol_3.xX;
    stTranslation.xY = p_stChannelMatrix->stTransformMatrix.stCol_3.xY;
    stTranslation.xZ = p_stChannelMatrix->stTransformMatrix.stCol_3.xZ;
    stPosition.xY = stPosition.xY + stTranslation.xY;
    stPosition.xZ = stPosition.xZ + stTranslation.xZ;
    stPosition.xX = stPosition.xX + stTranslation.xX;

    if (p_stDynam != NULL && fn_p_stDynamGetDynamics(p_stDynam) != NULL)
        MEC_vInitTranslation(fn_p_stDynamGetDynamics(p_stDynam), hPerso, &stPosition);
    else
        p_stDynam = NULL;
    R3_MemMove(p_stMatrix, p_stChannelMatrix, sizeof(MAT_tdstTransformation));
    if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
        p_stMatrix->eType = MAT_C_ucTranslation;
    p_stMatrix->stTransformMatrix.stCol_3.xX = stPosition.xX;
    p_stMatrix->stTransformMatrix.stCol_3.xY = stPosition.xY;
    p_stMatrix->stTransformMatrix.stCol_3.xZ = stPosition.xZ;
    p_stMatrix->stTransformMatrix.stCol_3.xW = AI_C_xOne;
    if (p_stDynam != NULL)
        MEC_vImposeRotationMatrix(fn_p_stDynamGetDynamics(p_stDynam), p_stMatrix);
    HIE_fn_vComputeNewRelativeMatrix(hPerso);
    AI_fn_vRefreshPerso(hPerso);
}

/* ---- Orientation (vague 11) ---- */

/* Axes de rotation imposés par AI_vComputeNewRotationMatrix (uwMode) : l'axe A devient J (0, 1), K (2, 3) ou
 * I (4, 5) ; B donne la direction d'un second axe, le troisième est calculé par produit vectoriel. */
#define AI_C_uwRotAxisJFirst 0   /* A → J, I = A × B, K = I × A */
#define AI_C_uwRotAxisJSecond 1  /* A → J, K = B × A, I = A × K */
#define AI_C_uwRotAxisKFirst 2   /* A → K, I = B × A, J = A × I */
#define AI_C_uwRotAxisKSecond 3  /* A → K, J = A × B, I = J × A */
#define AI_C_uwRotAxisIFirst 4   /* A → I, J = B × A, K = A × J */
#define AI_C_uwRotAxisISecond 5  /* A → I, K = A × B, J = K × A (aussi pour toute valeur > 5) */

/* Le vecteur est-il nul (trois composantes ±0, test sur les bits) ? */
static ACP_tdxBool AI_fn_bIsNullVector(const MTH3D_tdstVector *p_stV)
{
    return (R3_FloatBits(p_stV->xX) & 0x7FFFFFFFu) == 0 && (R3_FloatBits(p_stV->xY) & 0x7FFFFFFFu) == 0 &&
           (R3_FloatBits(p_stV->xZ) & 0x7FFFFFFFu) == 0;
}

/* Normalise le vecteur sur place (1 / sqrt, sans test de longueur nulle) */
static void AI_fn_vNormalize(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xInvNorm =
        AI_C_xOne / (MTH_tdxReal)sqrt(p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY + p_stV->xZ * p_stV->xZ);

    p_stV->xX = p_stV->xX * xInvNorm;
    p_stV->xY = xInvNorm * p_stV->xY;
    p_stV->xZ = xInvNorm * p_stV->xZ;
}

/* p_stR = U × V (chaque composante en un fmsubs) */
static void AI_fn_vCrossProduct(MTH3D_tdstVector *p_stR, const MTH3D_tdstVector *p_stU, const MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xX = R3_FMS(p_stU->xY, p_stV->xZ, p_stU->xZ * p_stV->xY);
    MTH_tdxReal xY = R3_FMS(p_stU->xZ, p_stV->xX, p_stU->xX * p_stV->xZ);
    MTH_tdxReal xZ = R3_FMS(p_stU->xX, p_stV->xY, p_stU->xY * p_stV->xX);

    p_stR->xX = xX;
    p_stR->xY = xY;
    p_stR->xZ = xZ;
}

/* p_stAxis = normalise(U × V), si ce produit n'est pas nul (sinon l'axe garde sa valeur de la matrice) */
static void AI_fn_vSetNormalizedCross(MTH3D_tdstVector *p_stAxis, const MTH3D_tdstVector *p_stU,
                                      const MTH3D_tdstVector *p_stV)
{
    MTH3D_tdstVector stCross;

    AI_fn_vCrossProduct(&stCross, p_stU, p_stV);
    if (!AI_fn_bIsNullVector(&stCross)) {
        AI_fn_vNormalize(&stCross);
        *p_stAxis = stCross;
    }
}

/* -V, par le bit de signe */
static void AI_fn_vNegate(MTH3D_tdstVector *p_stV)
{
    p_stV->xX = R3_BitsFloat(R3_FloatBits(p_stV->xX) ^ 0x80000000u);
    p_stV->xY = R3_BitsFloat(R3_FloatBits(p_stV->xY) ^ 0x80000000u);
    p_stV->xZ = R3_BitsFloat(R3_FloatBits(p_stV->xZ) ^ 0x80000000u);
}

/* 0x64000 — impose la rotation de la matrice : l'axe désigné par uwMode prend la direction A (normalisée),
 * un second axe est déduit de B par produit vectoriel, le troisième complète le repère. Un vecteur A ou B nul
 * est remplacé par un axe de la matrice actuelle. Les vecteurs sont passés par valeur (bits des composantes). */
void AI_vComputeNewRotationMatrix(MAT_tdstTransformation *p_stT, ubiU32 ulAX, ubiU32 ulAY, ubiU32 ulAZ, ubiU32 ulBX,
                                  ubiU32 ulBY, ubiU32 ulBZ, ubiU16 uwMode)
{
    MTH3D_tdstVector stI, stJ, stK, stA, stB;

    stA.xX = R3_BitsFloat(ulAX);
    stA.xY = R3_BitsFloat(ulAY);
    stA.xZ = R3_BitsFloat(ulAZ);
    stB.xX = R3_BitsFloat(ulBX);
    stB.xY = R3_BitsFloat(ulBY);
    stB.xZ = R3_BitsFloat(ulBZ);
    MAT_fn_vGetRotationVectors(p_stT, &stI, &stJ, &stK);

    /* A : l'axe imposé (opposé pour J) ; nul → l'axe actuel de la matrice */
    if (AI_fn_bIsNullVector(&stA)) {
        switch (uwMode) {
        case AI_C_uwRotAxisJFirst:
        case AI_C_uwRotAxisJSecond:
            stA = stJ;
            break;
        case AI_C_uwRotAxisKFirst:
        case AI_C_uwRotAxisKSecond:
            stA = stK;
            break;
        case AI_C_uwRotAxisIFirst:
        case AI_C_uwRotAxisISecond:
            stA = stI;
            break;
        }
    } else {
        AI_fn_vNormalize(&stA);
        if (uwMode == AI_C_uwRotAxisJFirst || uwMode == AI_C_uwRotAxisJSecond)
            AI_fn_vNegate(&stA);
    }

    /* B : direction du second axe ; nul → un axe actuel de la matrice */
    if (AI_fn_bIsNullVector(&stB)) {
        switch (uwMode) {
        case AI_C_uwRotAxisJFirst:
        case AI_C_uwRotAxisIFirst:
            stB = stK;
            break;
        case AI_C_uwRotAxisJSecond:
        case AI_C_uwRotAxisKSecond:
            stB = stI;
            break;
        case AI_C_uwRotAxisKFirst:
        case AI_C_uwRotAxisISecond:
            stB = stJ;
            break;
        }
    } else {
        AI_fn_vNormalize(&stB);
        if (uwMode == AI_C_uwRotAxisKFirst || uwMode == AI_C_uwRotAxisISecond)
            AI_fn_vNegate(&stB);
    }

    switch (uwMode) {
    case AI_C_uwRotAxisJFirst:
        AI_fn_vSetNormalizedCross(&stI, &stA, &stB);
        AI_fn_vCrossProduct(&stK, &stI, &stA);
        break;
    case AI_C_uwRotAxisJSecond:
        AI_fn_vSetNormalizedCross(&stK, &stB, &stA);
        AI_fn_vCrossProduct(&stI, &stA, &stK);
        break;
    case AI_C_uwRotAxisKFirst:
        AI_fn_vSetNormalizedCross(&stI, &stB, &stA);
        AI_fn_vCrossProduct(&stJ, &stA, &stI);
        break;
    case AI_C_uwRotAxisKSecond:
        AI_fn_vSetNormalizedCross(&stJ, &stA, &stB);
        AI_fn_vCrossProduct(&stI, &stJ, &stA);
        break;
    case AI_C_uwRotAxisIFirst:
        AI_fn_vSetNormalizedCross(&stJ, &stB, &stA);
        AI_fn_vCrossProduct(&stK, &stA, &stJ);
        break;
    default: /* AI_C_uwRotAxisISecond et au-delà */
        AI_fn_vSetNormalizedCross(&stK, &stA, &stB);
        AI_fn_vCrossProduct(&stJ, &stK, &stA);
        break;
    }

    if (uwMode < AI_C_uwRotAxisKFirst)
        MAT_fn_vSetRotationVectors(p_stT, &stI, &stA, &stK);
    else if (uwMode < AI_C_uwRotAxisIFirst)
        MAT_fn_vSetRotationVectors(p_stT, &stI, &stJ, &stA);
    else
        MAT_fn_vSetRotationVectors(p_stT, &stA, &stJ, &stK);
}

/* 0x630e0 — oriente le personnage d'après les vecteurs A et B de l'ordre (exprimés dans son repère si
 * ucMode est nul, sinon tels quels) ; met à jour la dynamique et la hiérarchie */
void AI_vProcessSetPersoOrientation(AI_tdstBatchEntry_ *p_stOrder)
{
    HIE_tdstSuperObject *hPerso = p_stOrder->hPerso;
    MAT_tdstTransformation *p_stMatrix;
    tdstDynam *p_stDynam;
    MTH3D_tdstVector stA, stB;

    HIE_fn_vUpdateGlobalMatrix(hPerso);
    p_stMatrix = (MAT_tdstTransformation *)hPerso->hGlobalMatrix;
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    if (p_stOrder->uData.stOrientation.ucMode == 0) {
        MAT_fn_vApplyOnVector(&stA, p_stMatrix, &p_stOrder->uData.stOrientation.stA);
        MAT_fn_vApplyOnVector(&stB, p_stMatrix, &p_stOrder->uData.stOrientation.stB);
    } else {
        stA = p_stOrder->uData.stOrientation.stA;
        stB = p_stOrder->uData.stOrientation.stB;
    }
    AI_vComputeNewRotationMatrix(p_stMatrix, R3_FloatBits(stA.xX), R3_FloatBits(stA.xY), R3_FloatBits(stA.xZ),
                                 R3_FloatBits(stB.xX), R3_FloatBits(stB.xY), R3_FloatBits(stB.xZ),
                                 p_stOrder->uData.stOrientation.uwDuration);
    HIE_fn_vComputeNewRelativeMatrix(hPerso);
    AI_fn_vRefreshPerso(hPerso);
    if (p_stDynam != NULL && fn_p_stDynamGetDynamics(p_stDynam) != NULL)
        MEC_vImposeRotationMatrix(fn_p_stDynamGetDynamics(p_stDynam), p_stMatrix);
}

/* 0x62ee0 — exécute puis vide la table des déplacements différés */
void AI_vBatchProccessOrder(void)
{
    ubiU16 uwIndex;

    for (uwIndex = 0; uwIndex < AI_g_uwNbBatchEntries; uwIndex++) {
        AI_tdstBatchEntry_ *p_stOrder = &AI_g_a_stBatchEntries[uwIndex];

        switch (p_stOrder->ucType) {
        case AI_C_ucBatchModulePosition:
            AI_vProcessSetPersoAtModulePosition(p_stOrder);
            break;
        case AI_C_ucBatchOrientation:
            AI_vProcessSetPersoOrientation(p_stOrder);
            break;
        case AI_C_ucBatchSynchro:
            AI_vProcessSetPersoWithPerso(p_stOrder);
            break;
        }
    }
    AI_g_uwNbBatchEntries = 0;
}

/* ======================================================================================================
 * Variables de conception à sauvegarder (SAI)
 * ====================================================================================================== */

#define AI_C_lDsgVarTypeArray 42               /* fn_GetDsgVarType : tableau */
#define AI_C_ulArrayOfVectors 8                /* type d'élément d'un tableau de vecteurs (3 mots par élément) */

ubiU8 SAI_fn_bInsertArrayInTable(void *p_vData, ubiU32 ulSize, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertPointerInTable(void *p_vData, ubiU16 uwFlags);
ubiU32 fn_ulSizeOfDsgVar(ubiS32 eDsgVarTypeId, ubiU8 ucUnknown);

/* Inscrit une valeur de type eType auprès de SAI : comme pointeur (types 10, 11, 16 à 19), comme tableau
 * d'octets (types 12 à 15, 20 à 23, 31, 32, et tout type hors de 9 à 33), sinon rien */
static void AI_fn_vInsertDsgVarValue(void *p_vValue, ubiS32 eType, ubiU16 uwSaveType)
{
    switch (eType) {
    case 9: case 24: case 25: case 26: case 27: case 28: case 29: case 30: case 33:
        break;
    case 10: case 11: case 16: case 17: case 18: case 19:
        SAI_fn_bInsertPointerInTable(p_vValue, uwSaveType);
        break;
    default:
        SAI_fn_bInsertArrayInTable(p_vValue, fn_ulSizeOfDsgVar(eType, 0), uwSaveType);
        break;
    }
}

/* 0x71df0 — inscrit auprès de SAI (sauvegarde) les variables de conception du perso qui ont un type de
 * sauvegarde ; un tableau élément par élément */
void AI_fn_vInsertDsgVarInSAI(AI_tdstMind *p_stMind)
{
    ubiU8 i, j;

    if (p_stMind == NULL || p_stMind->p_stDsgMem == NULL || p_stMind->p_stAIModel->p_stDsgVar == NULL)
        return;
    for (i = 0; i < p_stMind->p_stAIModel->p_stDsgVar->ucNbDsgVar; i++) {
        tdstDsgMem *p_stDsgMem = p_stMind->p_stDsgMem;
        tdstDsgVarInfo *p_stInfo = &(*p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[i];
        ubiU16 uwSaveType = p_stInfo->eSaveType;
        char *p_cValue;
        ubiS32 eType;

        if (uwSaveType == 0)
            continue;
        p_cValue = p_stDsgMem->p_cDsgMemBuffer + p_stInfo->ulOffsetInDsgMem;
        eType = (ubiS32)p_stInfo->eDsgVarTypeId;
        if (fn_GetDsgVarType(eType) == AI_C_lDsgVarTypeArray) {
            /* tableau : type des éléments (mot 0), nombre (octet 4), éléments à partir de l'octet 8 */
            ubiS32 eElementType = *(ubiS32 *)p_cValue;

            for (j = 0; j < (ubiU8)p_cValue[4]; j++) {
                ubiU32 ulIndex = j;

                if (*(ubiU32 *)p_cValue == AI_C_ulArrayOfVectors)
                    ulIndex *= 3;
                AI_fn_vInsertDsgVarValue(p_cValue + 8 + ulIndex * sizeof(AI_tdxDsgVarWord), eElementType, uwSaveType);
            }
        } else {
            AI_fn_vInsertDsgVarValue(p_cValue, eType, uwSaveType);
        }
    }
}
