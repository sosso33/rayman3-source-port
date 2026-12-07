/*
 * teleport.c — déplacements immédiats (téléportations) des personnages, des objets et des points de passage
 * liés à un super-objet plate-forme (SPO) : translation ou rotation de la matrice globale, et des matrices de la
 * dynamique pour qu'elle ne voie pas de mouvement.
 */
#include "ai_engine.h"

#define C_ulDynEndFlag_NoTeleportMatrices 0x00000080u /* matrices de la dynamique non suivies (supposé) */
#define C_ulDynEndFlag_HasComplexBlock 0x00000004u    /* bloc complexe présent (matrices +0x280 et +0x2d4) */

/* Vue des matrices de la dynamique (DNM_stDynamics) */
typedef struct tdstDynamicsMatrices {
    ubiU8 aUnknown000[0x0c];
    ubiU32 ulEndFlags;                        /* +0x00c */
    ubiU8 aUnknown010[0x78 - 0x10];
    MAT_tdstTransformation stPreviousMatrix;  /* +0x078 */
    MAT_tdstTransformation stCurrentMatrix;   /* +0x0cc */
    ubiU8 aUnknown120[0x280 - 0x120];
    MAT_tdstTransformation stComplexMatrix1;  /* +0x280 (bloc complexe) */
    MAT_tdstTransformation stComplexMatrix2;  /* +0x2d4 */
} tdstDynamicsMatrices;
R3_CHECK_OFFSET(tdstDynamicsMatrices, stCurrentMatrix, 0xcc);
R3_CHECK_OFFSET(tdstDynamicsMatrices, stComplexMatrix2, 0x2d4);

extern ubiS32 HIE_g_lGlobalMatrixFrameCounter;

void MAT_fn_vApplyOnVertex(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);
void MAT_fn_vSetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                                MTH3D_tdstVector *p_stK);
void WP_fnv_WayPoint_ComputeLocation(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stLocation);

/* Ajoute p_stDelta à la translation de la matrice (copiée mot à mot) ; une identité devient une translation */
static void fn_vTranslateMatrix(MAT_tdstTransformation *p_stMatrix, MTH3D_tdstVector *p_stDelta)
{
    MTH3D_tdstVector *p_stTranslation = (MTH3D_tdstVector *)&p_stMatrix->stTransformMatrix.stCol_3;
    MTH3D_tdstVector stPosition;
    MTH3D_tdstVector stNew;

    R3_CopyWord(&stPosition.xX, &p_stTranslation->xX);
    R3_CopyWord(&stPosition.xY, &p_stTranslation->xY);
    R3_CopyWord(&stPosition.xZ, &p_stTranslation->xZ);
    stNew.xX = stPosition.xX + p_stDelta->xX;
    stNew.xY = stPosition.xY + p_stDelta->xY;
    stNew.xZ = stPosition.xZ + p_stDelta->xZ;
    if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
        p_stMatrix->eType = MAT_C_ucTranslation;
    R3_CopyWord(&p_stTranslation->xX, &stNew.xX);
    R3_CopyWord(&p_stTranslation->xY, &stNew.xY);
    R3_CopyWord(&p_stTranslation->xZ, &stNew.xZ);
    p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
}

/* La matrice globale du super-objet a changé : elle est datée de la trame courante, la matrice relative suit */
static void fn_vGlobalMatrixChanged(HIE_tdstSuperObject *hSO)
{
    hSO->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;
    HIE_fn_vComputeNewRelativeMatrix(hSO);
}

/* Compose la matrice avec la rotation (à gauche) puis la renormalise */
static void fn_vRotateMatrix(MAT_tdstTransformation *p_stMatrix, MAT_tdstTransformation *p_stRotation)
{
    MAT_fn_vCompose(p_stMatrix, p_stRotation, p_stMatrix);
    MAT_fn_vNormalize(p_stMatrix);
}

/* ---- Translations ---- */

/* 0x1b6a00 — déplace les matrices de la dynamique (sauf si elle ne les suit pas) */
void fn_v_TranslateMechanicsImmediateTeleportation(void *p_stDynamics, MTH3D_tdstVector *p_stDelta)
{
    tdstDynamicsMatrices *p_stDyn = (tdstDynamicsMatrices *)p_stDynamics;

    if (p_stDyn->ulEndFlags & C_ulDynEndFlag_NoTeleportMatrices)
        return;
    fn_vTranslateMatrix(&p_stDyn->stCurrentMatrix, p_stDelta);
    fn_vTranslateMatrix(&p_stDyn->stPreviousMatrix, p_stDelta);
    if (!(p_stDyn->ulEndFlags & C_ulDynEndFlag_HasComplexBlock))
        return;
    fn_vTranslateMatrix(&p_stDyn->stComplexMatrix1, p_stDelta);
    fn_vTranslateMatrix(&p_stDyn->stComplexMatrix2, p_stDelta);
}

/* 0x1b7010 */
void fn_v_TranslateOneSpoImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDelta)
{
    fn_vTranslateMatrix((MAT_tdstTransformation *)hSO->hGlobalMatrix, p_stDelta);
    fn_vGlobalMatrixChanged(hSO);
}

/* 0x1b6890 */
void fn_v_TranslateOneCharacterWithMechanicsImmediateTeleportation(HIE_tdstSuperObject *hSO,
                                                                   MTH3D_tdstVector *p_stDelta)
{
    void *p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);

    fn_vTranslateMatrix((MAT_tdstTransformation *)hSO->hGlobalMatrix, p_stDelta);
    fn_vGlobalMatrixChanged(hSO);
    fn_v_TranslateMechanicsImmediateTeleportation(p_stDynamics, p_stDelta);
}

/* 0x1b6750 */
void fn_v_TranslateOneCharacterImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDelta)
{
    if (M_hEngineObject(hSO)->h_Dynam != NULL) {
        fn_v_TranslateOneCharacterWithMechanicsImmediateTeleportation(hSO, p_stDelta);
        return;
    }
    fn_vTranslateMatrix((MAT_tdstTransformation *)hSO->hGlobalMatrix, p_stDelta);
    fn_vGlobalMatrixChanged(hSO);
}

/* Range la position (globale) d'un point de passage, ramenée dans le repère de son super-objet s'il en a un */
static void fn_vSetWayPointLocation(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stLocation)
{
    if (hWP->m_hSuperObject != NULL) {
        MAT_tdstTransformation stInverse;
        MTH3D_tdstVector stLocal;

        MAT_fn_vInvert(&stInverse, (MAT_tdstTransformation *)hWP->m_hSuperObject->hGlobalMatrix);
        MAT_fn_vApplyOnVertex(&stLocal, &stInverse, p_stLocation);
        hWP->m_stVertex.xX = stLocal.xX;
        hWP->m_stVertex.xY = stLocal.xY;
        hWP->m_stVertex.xZ = stLocal.xZ;
    } else {
        hWP->m_stVertex.xX = p_stLocation->xX;
        hWP->m_stVertex.xY = p_stLocation->xY;
        hWP->m_stVertex.xZ = p_stLocation->xZ;
    }
}

/* 0x1b6e10 */
void fn_v_TranslateOneWaypointImmediateTeleportation(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stDelta)
{
    MTH3D_tdstVector stLocation;
    MTH3D_tdstVector stNew;

    WP_fnv_WayPoint_ComputeLocation(hWP, &stLocation);
    stNew.xX = stLocation.xX + p_stDelta->xX;
    stNew.xY = stLocation.xY + p_stDelta->xY;
    stNew.xZ = stLocation.xZ + p_stDelta->xZ;
    fn_vSetWayPointLocation(hWP, &stNew);
}

/* ---- Rotations ---- */

/* 0x1b6f40 */
void fn_v_RotateOneSpoLinkedToOneSPO(HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stRotation)
{
    fn_vRotateMatrix((MAT_tdstTransformation *)hSO->hGlobalMatrix, p_stRotation);
    fn_vGlobalMatrixChanged(hSO);
}

/* 0x1b65b0 — tourne le personnage et les matrices de sa dynamique */
void fn_v_RotateOneCharacterLinkedToOneSPO(HIE_tdstSuperObject *hSO, MAT_tdstTransformation *p_stRotation)
{
    tdstDynamicsMatrices *p_stDyn;

    if (M_hEngineObject(hSO)->h_Dynam == NULL) {
        fn_vRotateMatrix((MAT_tdstTransformation *)hSO->hGlobalMatrix, p_stRotation);
        fn_vGlobalMatrixChanged(hSO);
        return;
    }
    p_stDyn = (tdstDynamicsMatrices *)fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);
    fn_vRotateMatrix((MAT_tdstTransformation *)hSO->hGlobalMatrix, p_stRotation);
    fn_vGlobalMatrixChanged(hSO);
    if (p_stDyn->ulEndFlags & C_ulDynEndFlag_NoTeleportMatrices)
        return;
    fn_vRotateMatrix(&p_stDyn->stCurrentMatrix, p_stRotation);
    fn_vRotateMatrix(&p_stDyn->stPreviousMatrix, p_stRotation);
    if (!(p_stDyn->ulEndFlags & C_ulDynEndFlag_HasComplexBlock))
        return;
    fn_vRotateMatrix(&p_stDyn->stComplexMatrix1, p_stRotation);
    fn_vRotateMatrix(&p_stDyn->stComplexMatrix2, p_stRotation);
}

/* 0x1b6ca0 — fait tourner la position d'un point de passage */
void fn_v_RotateOneWayPointLinkedToOneSPO(WP_tdstWayPoint *hWP, MAT_tdstTransformation *p_stRotation)
{
    MTH3D_tdstVector stLocation;
    MAT_tdstTransformation stMatrix;
    MTH3D_tdstVector *p_stTranslation = (MTH3D_tdstVector *)&stMatrix.stTransformMatrix.stCol_3;

    WP_fnv_WayPoint_ComputeLocation(hWP, &stLocation);
    MAT_fn_vSetIdentity(&stMatrix);
    if (stMatrix.eType == MAT_C_ucIdentityMatrix)
        stMatrix.eType = MAT_C_ucTranslation;
    R3_CopyWord(&p_stTranslation->xX, &stLocation.xX);
    R3_CopyWord(&p_stTranslation->xY, &stLocation.xY);
    R3_CopyWord(&p_stTranslation->xZ, &stLocation.xZ);
    stMatrix.stTransformMatrix.stCol_3.xW = 1.0f;
    MAT_fn_vCompose(&stMatrix, p_stRotation, &stMatrix);
    R3_CopyWord(&stLocation.xX, &p_stTranslation->xX);
    R3_CopyWord(&stLocation.xY, &p_stTranslation->xY);
    R3_CopyWord(&stLocation.xZ, &p_stTranslation->xZ);
    if (hWP->m_hSuperObject != NULL) {
        MAT_tdstTransformation stInverse;

        MAT_fn_vInvert(&stInverse, (MAT_tdstTransformation *)hWP->m_hSuperObject->hGlobalMatrix);
        MAT_fn_vApplyOnVertex(&stLocation, &stInverse, &stLocation);
    }
    hWP->m_stVertex.xX = stLocation.xX;
    hWP->m_stVertex.xY = stLocation.xY;
    hWP->m_stVertex.xZ = stLocation.xZ;
}

/* 0x1b72b0 — oriente les matrices de la dynamique (sauf si elle ne les suit pas) */
void fn_v_SetRotationMechanicsImmediateTeleportation(void *p_stDynamics, HIE_tdstSuperObject *hSO,
                                                     MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                                                     MTH3D_tdstVector *p_stK)
{
    tdstDynamicsMatrices *p_stDyn = (tdstDynamicsMatrices *)p_stDynamics;

    if (p_stDyn->ulEndFlags & C_ulDynEndFlag_NoTeleportMatrices)
        return;
    MAT_fn_vSetRotationVectors(&p_stDyn->stCurrentMatrix, p_stI, p_stJ, p_stK);
    MAT_fn_vSetRotationVectors(&p_stDyn->stPreviousMatrix, p_stI, p_stJ, p_stK);
    if (!(p_stDyn->ulEndFlags & C_ulDynEndFlag_HasComplexBlock))
        return;
    MAT_fn_vSetRotationVectors(&p_stDyn->stComplexMatrix1, p_stI, p_stJ, p_stK);
    MAT_fn_vSetRotationVectors(&p_stDyn->stComplexMatrix2, p_stI, p_stJ, p_stK);
}

/* 0x1b7130 — oriente le personnage (axes I, J, K) et les matrices de sa dynamique */
void fn_v_SetRotationOneCharacterImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stI,
                                                        MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK)
{
    void *p_stDynamics;

    if (M_hEngineObject(hSO)->h_Dynam == NULL) {
        MAT_fn_vSetRotationVectors((MAT_tdstTransformation *)hSO->hGlobalMatrix, p_stI, p_stJ, p_stK);
        HIE_fn_vComputeNewRelativeMatrix(hSO);
        return;
    }
    p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);
    MAT_fn_vSetRotationVectors((MAT_tdstTransformation *)hSO->hGlobalMatrix, p_stI, p_stJ, p_stK);
    HIE_fn_vComputeNewRelativeMatrix(hSO);
    fn_v_SetRotationMechanicsImmediateTeleportation(p_stDynamics, hSO, p_stI, p_stJ, p_stK);
}

/* ---- Objets liés à un super-objet plate-forme (SOL) ---- */

/* Types des objets liés (d_eTypeOfLinkedObj) ; tout autre type arrête le parcours */
#define C_eLinkedSuperObject 1                /* super-objet */
#define C_eLinkedCharacter 2                  /* objet moteur d'un personnage */
#define C_eLinkedWayPoint 3                   /* point de passage */

/* Remplace la translation de la matrice (copiée mot à mot) ; une identité devient une translation */
static void fn_vSetMatrixTranslation(MAT_tdstTransformation *p_stMatrix, MTH3D_tdstVector *p_stPosition)
{
    MTH3D_tdstVector *p_stTranslation = (MTH3D_tdstVector *)&p_stMatrix->stTransformMatrix.stCol_3;

    if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
        p_stMatrix->eType = MAT_C_ucTranslation;
    R3_CopyWord(&p_stTranslation->xX, &p_stPosition->xX);
    R3_CopyWord(&p_stTranslation->xY, &p_stPosition->xY);
    R3_CopyWord(&p_stTranslation->xZ, &p_stPosition->xZ);
    p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
}

/* Translation (copiée mot à mot) d'une matrice initiale */
static void fn_vGetInitTranslation(MAT_tdstTransformation *p_stMatrix, MTH3D_tdstVector *p_stPosition)
{
    MTH3D_tdstVector *p_stTranslation = (MTH3D_tdstVector *)&p_stMatrix->stTransformMatrix.stCol_3;

    R3_CopyWord(&p_stPosition->xX, &p_stTranslation->xX);
    R3_CopyWord(&p_stPosition->xY, &p_stTranslation->xY);
    R3_CopyWord(&p_stPosition->xZ, &p_stTranslation->xZ);
}

/* 0x1b5ee0 — replace la plate-forme et ses objets liés à leurs positions initiales */
void fn_vReinitSOLTranslation(tdstSOLinks *p_stLinks)
{
    MTH3D_tdstVector stPosition;
    HIE_tdstSuperObject *hSPO;
    ubiU32 ulI;

    fn_vGetInitTranslation(&p_stLinks->stPOS_SPO_Init, &stPosition);
    hSPO = p_stLinks->h_SPORef;
    fn_vSetMatrixTranslation((MAT_tdstTransformation *)hSPO->hGlobalMatrix, &stPosition);
    fn_vGlobalMatrixChanged(hSPO);

    for (ulI = 0; ulI < p_stLinks->ulNbLinkedObjects; ulI++) {
        switch (p_stLinks->d_eTypeOfLinkedObj[ulI]) {
        case C_eLinkedSuperObject: {
            HIE_tdstSuperObject *hSO;

            fn_vGetInitTranslation(&p_stLinks->d_stPOS_InitOfLinkedObj[ulI], &stPosition);
            hSO = (HIE_tdstSuperObject *)p_stLinks->d_hLinkedObj[ulI];
            fn_vSetMatrixTranslation((MAT_tdstTransformation *)hSO->hGlobalMatrix, &stPosition);
            fn_vGlobalMatrixChanged(hSO);
            break;
        }
        case C_eLinkedCharacter: {
            tdstEngineObject *p_stObject = (tdstEngineObject *)p_stLinks->d_hLinkedObj[ulI];
            HIE_tdstSuperObject *hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);

            if (hSO == NULL)
                break;
            fn_vGetInitTranslation(&p_stLinks->d_stPOS_InitOfLinkedObj[ulI], &stPosition);
            if (M_hEngineObject(hSO)->h_Dynam != NULL) {
                tdstDynamicsMatrices *p_stDyn =
                    (tdstDynamicsMatrices *)fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);
                MTH3D_tdstVector stCurrent;
                MTH3D_tdstVector stDelta;

                fn_vSetMatrixTranslation((MAT_tdstTransformation *)hSO->hGlobalMatrix, &stPosition);
                HIE_fn_vComputeNewRelativeMatrix(hSO);
                fn_vGetInitTranslation(&p_stDyn->stCurrentMatrix, &stCurrent);
                stDelta.xX = stPosition.xX - stCurrent.xX;
                stDelta.xY = stPosition.xY - stCurrent.xY;
                stDelta.xZ = stPosition.xZ - stCurrent.xZ;
                fn_v_TranslateMechanicsImmediateTeleportation(p_stDyn, &stDelta);
            } else {
                fn_vSetMatrixTranslation((MAT_tdstTransformation *)hSO->hGlobalMatrix, &stPosition);
                HIE_fn_vComputeNewRelativeMatrix(hSO);
            }
            break;
        }
        case C_eLinkedWayPoint:
            fn_vGetInitTranslation(&p_stLinks->d_stPOS_InitOfLinkedObj[ulI], &stPosition);
            fn_vSetWayPointLocation((WP_tdstWayPoint *)p_stLinks->d_hLinkedObj[ulI], &stPosition);
            break;
        default:
            return;
        }
    }
}

/* 0x1b5cd0 — rend à la plate-forme (matrice locale) et à ses objets liés leurs orientations initiales */
void fn_vReinitSOLRotation(tdstSOLinks *p_stLinks)
{
    MTH3D_tdstVector stI;
    MTH3D_tdstVector stJ;
    MTH3D_tdstVector stK;
    ubiU32 ulI;

    MAT_fn_vGetRotationVectors(&p_stLinks->stPOS_SPO_Init, &stI, &stJ, &stK);
    MAT_fn_vSetRotationVectors((MAT_tdstTransformation *)p_stLinks->h_SPORef->hLocalMatrix, &stI, &stJ, &stK);
    for (ulI = 0; ulI < p_stLinks->ulNbLinkedObjects; ulI++) {
        switch (p_stLinks->d_eTypeOfLinkedObj[ulI]) {
        case C_eLinkedSuperObject:
            MAT_fn_vGetRotationVectors(&p_stLinks->d_stPOS_InitOfLinkedObj[ulI], &stI, &stJ, &stK);
            MAT_fn_vSetRotationVectors(
                (MAT_tdstTransformation *)((HIE_tdstSuperObject *)p_stLinks->d_hLinkedObj[ulI])->hLocalMatrix, &stI,
                &stJ, &stK);
            break;
        case C_eLinkedCharacter: {
            tdstEngineObject *p_stObject = (tdstEngineObject *)p_stLinks->d_hLinkedObj[ulI];
            HIE_tdstSuperObject *hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);

            if (hSO == NULL)
                break;
            MAT_fn_vGetRotationVectors(&p_stLinks->d_stPOS_InitOfLinkedObj[ulI], &stI, &stJ, &stK);
            fn_v_SetRotationOneCharacterImmediateTeleportation(hSO, &stI, &stJ, &stK);
            break;
        }
        default:
            break;
        }
    }
}

/* 0x1b5c60 */
void fn_vReinitSOL(tdstSOLinks *p_stLinks)
{
    fn_vReinitSOLTranslation(p_stLinks);
    fn_vReinitSOLRotation(p_stLinks);
}

/* 0x1b6240 — déplace la plate-forme et ses objets liés de p_stDelta */
void fn_v_TranslateSOL(tdstSOLinks *p_stLinks, MTH3D_tdstVector *p_stDelta)
{
    ubiU32 ulI;

    fn_v_TranslateOneSpoImmediateTeleportation(p_stLinks->h_SPORef, p_stDelta);
    for (ulI = 0; ulI < p_stLinks->ulNbLinkedObjects; ulI++) {
        switch (p_stLinks->d_eTypeOfLinkedObj[ulI]) {
        case C_eLinkedSuperObject:
            fn_v_TranslateOneSpoImmediateTeleportation((HIE_tdstSuperObject *)p_stLinks->d_hLinkedObj[ulI],
                                                       p_stDelta);
            break;
        case C_eLinkedCharacter: {
            tdstEngineObject *p_stObject = (tdstEngineObject *)p_stLinks->d_hLinkedObj[ulI];
            HIE_tdstSuperObject *hSO = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);

            if (hSO == NULL)
                break;
            if (M_hEngineObject(hSO)->h_Dynam != NULL)
                fn_v_TranslateOneCharacterWithMechanicsImmediateTeleportation(hSO, p_stDelta);
            else
                fn_v_TranslateOneSpoImmediateTeleportation(hSO, p_stDelta);
            break;
        }
        case C_eLinkedWayPoint:
            fn_v_TranslateOneWaypointImmediateTeleportation((WP_tdstWayPoint *)p_stLinks->d_hLinkedObj[ulI],
                                                            p_stDelta);
            break;
        default:
            return;
        }
    }
}
