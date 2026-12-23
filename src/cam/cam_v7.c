/*
 * cam_v7.c — module CAM (vague 7) : traitement de la hiérarchie d'une caméra, méta-action cinématique
 * « MoveAToBTgtAC ».
 * EN: cam_v7.c — CAM module (wave 7): processing of a camera's hierarchy, cinematic meta-action
 * "MoveAToBTgtAC".
 */
#include "cam.h"
#include "../gam/gam_engine_struct.h"

void fn_vTreatCharactersInSector(HIE_tdstSuperObject *hSO);
void GAM_fn_vUpdateTooFarFlag(HIE_tdstSuperObject *hSO);
ubiS32 fn_lGetActionParamlValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO);
MTH3D_tdstVector *fn_p_stGetActionParamp_stVertex(ubiU8 ucParam, HIE_tdstSuperObject *hSO);
void fnv_MoveAToB(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                  MTH3D_tdstVector *p_stCurrent, int lStart, int lDuration);

/* tdstStandardGame.ulCustomBits (rôles supposés) | EN: tdstStandardGame.ulCustomBits (assumed roles) */
#define CAM_C_ulCustomBitTreatWhenFrozen 0x00100000u /* acteur traité même moteur figé
                                                      * EN: actor processed even with the engine frozen */
#define CAM_C_ulCustomBitsTooFar 0x004c0000u        /* acteur soumis au drapeau « trop loin »
                                                     * EN: actor subject to the "too far" flag */
#define CAM_C_ulCustomBitCineCamera 0x8000u         /* caméra pilotée par une action cinématique
                                                     * EN: camera driven by a cinematic action */
#define CAM_C_ucMiscFlagActive 0x02                  /* tdstStandardGame.ucMiscFlags */

/* 0x1ad4e0 — parcourt la hiérarchie d'une caméra (matrices empilées) : chaque acteur actif pas encore traité
 * dans cette trame (et non figé) fait traiter les persos de son secteur ; ses fils sont alors traités comme
 * actifs
 * EN: traverses a camera's hierarchy (stacked matrices): each active actor not yet processed in this frame
 * (and not frozen) has the characters of its sector processed; its children are then treated as
 * active */
void fn_vTreatCameraHierarchy(HIE_tdstSuperObject *hSO, ubiU8 bActive)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    ubiU8 bChildActive = 0;
    HIE_tdstSuperObject *hChild;

    HIE_fn_vPushMatrix(hSO);
    if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor
        && (p_stEngine->bEngineFrozen == 0 || (M_hStdGame(hSO)->ulCustomBits & CAM_C_ulCustomBitTreatWhenFrozen))) {
        tdstStandardGame *p_stStdGame;

        if (bActive)
            bChildActive = 1;
        p_stStdGame = M_hStdGame(hSO);
        if (((p_stStdGame->ucMiscFlags >> 1) & 1) == 1 && p_stEngine->ulTrameNumber != p_stStdGame->ulLastTrame) {
            HIE_tdstSuperObject *hCamera = CAM_fn_hGetActiveCamera(0);

            if (hCamera != NULL)   /* résultat inutilisé | EN: unused result */
                (void)CAM_fn_hCineInfoGetSuperObjectTargeted(M_hEngineObject(hCamera)->h_Cineinfo->hCurrent);
            p_stStdGame = M_hStdGame(hSO);
            if (p_stStdGame != NULL && (p_stStdGame->ulCustomBits & CAM_C_ulCustomBitsTooFar))
                GAM_fn_vUpdateTooFarFlag(hSO);
            fn_vTreatCharactersInSector(hSO);
            bChildActive = 1;
        }
        HIE_fn_bPopMatrix();
        HIE_fn_vPushMatrix(hSO);
    }
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        fn_vTreatCameraHierarchy(hChild, bChildActive);
    HIE_fn_bPopMatrix();
}

/* Indices des paramètres de l'action cinématique | EN: Parameter indices of the cinematic action */
#define CINE_C_ucParamVertex0 0
#define CINE_C_ucParamVertex1 1
#define CINE_C_ucParamVertex2 2
#define CINE_C_ucParamStart 3
#define CINE_C_ucParamDuration4 4
#define CINE_C_ucParamDuration5 5
#define AI_C_ucMetaActionContinue 1
#define AI_C_ucMetaActionEnd 4

/* (C - A) + p_stB, chaque composante de A et C relue par un appel
 * EN: (C - A) + p_stB, each component of A and C reread by a call */
static void CAM_fn_vShiftedTarget(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xCX = fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex2, hSO)->xX;
    MTH_tdxReal xCY = fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex2, hSO)->xY;
    MTH_tdxReal xCZ = fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex2, hSO)->xZ;
    MTH_tdxReal xAX = fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO)->xX;
    MTH_tdxReal xAY = fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO)->xY;
    MTH_tdxReal xAZ = fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO)->xZ;
    MTH_tdxReal xDX = xCX - xAX, xDY = xCY - xAY, xDZ = xCZ - xAZ;
    MTH_tdxReal xBX, xBY, xBZ;

    if (p_stB == NULL) {   /* B : vecteur 1 de l'action, relu aussi composante par composante
                            * EN: B: vector 1 of the action, also reread component by component */
        xBX = fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO)->xX;
        xBY = fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO)->xY;
        xBZ = fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO)->xZ;
    } else {
        xBX = p_stB->xX;
        xBY = p_stB->xY;
        xBZ = p_stB->xZ;
    }
    p_stDst->xX = xDX + xBX;
    p_stDst->xY = xDY + xBY;
    p_stDst->xZ = xDZ + xBZ;
}

static void CAM_fn_vSetUp(MTH3D_tdstVector *p_stUp)
{
    p_stUp->xX = 0.0f;
    p_stUp->xY = 0.0f;
    p_stUp->xZ = 1.0f;
}

/* 0x794a0 — caméra qui se déplace de A (vecteur 0) vers B (vecteur 1) ; la cible garde le décalage C - A
 * (vecteur 2 moins vecteur 0) par rapport à la caméra
 * EN: camera moving from A (vector 0) to B (vector 1); the target keeps the offset C - A
 * (vector 2 minus vector 0) relative to the camera */
ubiU8 fn_ucCamCineMoveAToBTgtAC(HIE_tdstSuperObject *hSO)
{
    MTH3D_tdstVector stCamera, stTarget, stPos;
    ubiS32 lStart, lDuration;

    lStart = fn_lGetActionParamlValue(CINE_C_ucParamStart, hSO);
    if (!(GAM_g_stEngineStructure.ulCurrentTimerCount
          < (ubiU32)(fn_lGetActionParamlValue(CINE_C_ucParamDuration5, hSO) + lStart))) {
        CAM_fn_vForceCameraPos(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO));
        CAM_fn_vShiftedTarget(hSO, &stTarget, NULL);
        CAM_fn_vSetUp(&stCamera);
        CAM_fn_vForceCameraTgt(hSO, &stTarget, &stCamera);
        M_hStdGame(hSO)->ulCustomBits &= ~CAM_C_ulCustomBitCineCamera;
        return AI_C_ucMetaActionEnd;
    }
    R3_CopyWord(&stPos.xX, &((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&stPos.xY, &((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&stPos.xZ, &((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3.xZ);
    R3_CopyWord(&stCamera.xX, &fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO)->xX);
    R3_CopyWord(&stCamera.xY, &fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO)->xY);
    R3_CopyWord(&stCamera.xZ, &fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex1, hSO)->xZ);
    lDuration = fn_lGetActionParamlValue(CINE_C_ucParamDuration4, hSO);
    lStart = fn_lGetActionParamlValue(CINE_C_ucParamStart, hSO);
    fnv_MoveAToB(hSO, fn_p_stGetActionParamp_stVertex(CINE_C_ucParamVertex0, hSO), &stCamera, &stPos, lStart,
                 lDuration);
    CAM_fn_vForceCameraPos(hSO, &stCamera);
    CAM_fn_vShiftedTarget(hSO, &stTarget, &stCamera);
    CAM_fn_vSetUp(&stCamera);
    CAM_fn_vForceCameraTgt(hSO, &stTarget, &stCamera);
    return AI_C_ucMetaActionContinue;
}
