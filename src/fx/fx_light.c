/*
 * fx_light.c — lumière d'un perso (bloc tdstMSLight) : position et orientation suivant le perso, gyrophare,
 * pulsation de la portée, objet de visualisation. Vague 7 (lot fx). Globales : src/fx/globals.tsv.
 * EN: fx_light.c — light of a character (block tdstMSLight): position and orientation following the character,
 * rotating beacon, range pulsation, visualization object. Wave 7 (fx batch). Globals: src/fx/globals.tsv.
 */
#include "fx.h"
#include "../gam/gam_object.h"
#include "../platform/r3_port.h"

extern ubiU8 FX_g_bShowLights;
extern MTH_tdxReal FX_g_xLightAngleX;
extern MTH_tdxReal FX_g_xLightAngleY;
extern MTH_tdxReal FX_g_xLightAngleZ;
extern MTH_tdxReal FX_g_xLightPulseStep;

ubiS16 GLI_xGetLightState(GLI_tdstLight *p_stLight, ubiS32 *p_lOnOff);
void GLI_vGetLightNearFar(GLI_tdstLight *p_stLight, MTH_tdxReal *p_xNear, MTH_tdxReal *p_xFar);
void GLI_vSetLightNearFar(GLI_tdstLight *p_stLight, MTH_tdxReal xNear, MTH_tdxReal xFar);
double GLI_xSetLightMatrix(GLI_tdstLight *p_stLight, MAT_tdstTransformation *p_stMatrix);
void MAT_fn_vSetIdentity(MAT_tdstTransformation *p_stT);
MTH_tdxReal fn_xComputeAngleOfPerso(HIE_tdstSuperObject *hSO);
void fn_vTurnMatrixX(MAT_tdstTransformation *p_stMatrix, MTH_tdxReal xAngle);
void fn_vTurnMatrixY(MAT_tdstTransformation *p_stMatrix, MTH_tdxReal xAngle);
void fn_vTurnMatrixZ(MAT_tdstTransformation *p_stMatrix, MTH_tdxReal xAngle);
void GEO_vSetPointOfObject(void *p_stObject, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex);

#define FX_C_ulTypeCharacter 2                /* HIE_tdstSuperObject.ulTypeOfLinkedObject : perso
                                               * EN: HIE_tdstSuperObject.ulTypeOfLinkedObject: character */
#define FX_C_lMatrixTypeIdentity 1
#define FX_C_lMatrixTypeTranslation 2
#define FX_C_xTwoPi 6.28318548f
#define FX_C_xPulseRebound 2.0f               /* recul après inversion de la pulsation
                                               * EN: step back after reversing the pulsation */
#define FX_C_ulMatrixSize 0x54                /* sizeof(MAT_tdstTransformation) */

/* Bloc lumière du perso (lu comme l'original : objet moteur nul si le super-objet n'est pas un perso)
 * EN: Light block of the character (read like the original: null engine object if the superobject is not a
 * character) */
static tdstMSLight *FX_fn_p_stMSLight(HIE_tdstSuperObject *hSO)
{
    tdstEngineObject *p_stEngine =
        hSO->ulTypeOfLinkedObject == FX_C_ulTypeCharacter ? (tdstEngineObject *)hSO->hLinkedObject : NULL;

    return p_stEngine->h_MSLight;
}

static GLI_tdstLight *FX_fn_p_stLight(HIE_tdstSuperObject *hSO)
{
    return (GLI_tdstLight *)FX_fn_p_stMSLight(hSO)->p_stLight;
}

/* Translation (W = 1) d'une matrice qui n'est plus l'identité
 * EN: Translation (W = 1) of a matrix that is no longer the identity */
static void FX_fn_vSetTranslation(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stV)
{
    if (p_stT->eType == FX_C_lMatrixTypeIdentity)
        p_stT->eType = FX_C_lMatrixTypeTranslation;
    R3_CopyWord(&p_stT->stTransformMatrix.stCol_3.xX, &p_stV->xX);
    R3_CopyWord(&p_stT->stTransformMatrix.stCol_3.xY, &p_stV->xY);
    R3_CopyWord(&p_stT->stTransformMatrix.stCol_3.xZ, &p_stV->xZ);
    p_stT->stTransformMatrix.stCol_3.xW = 1.0f;
}

/* 0x184e50 — met à jour la lumière allumée du perso hSO : placée au décalage (tourné avec le perso) de sa
 * position, orientée par ses angles, en gyrophare (angle qui avance d'un pas, remis à 0 après un tour) ou en
 * pulsation (portée qui avance d'un pas et rebondit entre 0 et la portée maximale). Si les lumières sont
 * affichées, l'objet de visualisation suit. Les angles passent par des globales (comme l'original).
 * EN: updates the lit light of character hSO: placed at the offset (rotated with the character) from its
 * position, oriented by its angles, as a rotating beacon (angle advancing one step, reset to 0 after a full
 * turn) or pulsating (range advancing one step and bouncing between 0 and the maximum range). If lights are
 * displayed, the visualization object follows. The angles go through globals (like the original). */
void fn_vUpdateLight(HIE_tdstSuperObject *hSO)
{
    ubiS32 lState;
    MTH_tdxReal xPersoAngle;
    MAT_tdstTransformation *p_stGlobal;
    MAT_tdstTransformation stLightMatrix, stOffsetRotation, stShowMatrix;
    MTH3D_tdstVector stOffset, stPosition, stShowPosition;
    tdstMSLight *p_stMSLight;

    if (FX_fn_p_stMSLight(hSO) == NULL)
        return;
    GLI_xGetLightState(FX_fn_p_stLight(hSO), &lState);
    if ((ubiU8)lState == 0)
        return;

    xPersoAngle = fn_xComputeAngleOfPerso(hSO);
    p_stGlobal = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
    R3_MemMove(&stLightMatrix, p_stGlobal, FX_C_ulMatrixSize);
    R3_MemMove(&stOffset, &FX_fn_p_stMSLight(hSO)->stOffsetVect, sizeof(MTH3D_tdstVector));

    /* décalage tourné comme le perso | EN: offset rotated like the character */
    MAT_fn_vSetIdentity(&stOffsetRotation);
    FX_fn_vSetTranslation(&stOffsetRotation, &stOffset);
    fn_vTurnMatrixZ(&stOffsetRotation, xPersoAngle);
    R3_CopyWord(&stOffset.xX, &stOffsetRotation.stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&stOffset.xY, &stOffsetRotation.stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&stOffset.xZ, &stOffsetRotation.stTransformMatrix.stCol_3.xZ);
    R3_CopyWord(&stPosition.xX, &p_stGlobal->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&stPosition.xY, &p_stGlobal->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&stPosition.xZ, &p_stGlobal->stTransformMatrix.stCol_3.xZ);
    stPosition.xX = stPosition.xX + stOffset.xX;
    stPosition.xY = stPosition.xY + stOffset.xY;
    stPosition.xZ = stPosition.xZ + stOffset.xZ;

    /* orientation */
    p_stMSLight = FX_fn_p_stMSLight(hSO);
    FX_g_xLightAngleX = p_stMSLight->stAngle.xX;
    FX_g_xLightAngleY = p_stMSLight->stAngle.xY;
    FX_g_xLightAngleZ = p_stMSLight->stAngle.xZ;
    fn_vTurnMatrixZ(&stLightMatrix, FX_g_xLightAngleZ);
    fn_vTurnMatrixX(&stLightMatrix, FX_g_xLightAngleX);
    if (FX_g_xLightAngleY != 0.0f)
        fn_vTurnMatrixY(&stLightMatrix, FX_g_xLightAngleY);
    FX_fn_vSetTranslation(&stLightMatrix, &stPosition);
    if (FX_g_bShowLights != 0) {
        stShowPosition.xY = 0.0f;
        stShowPosition.xX = -1.0f;
        stShowPosition.xZ = 0.0f;
        MAT_fn_vSetIdentity(&stShowMatrix);
        FX_fn_vSetTranslation(&stShowMatrix, &stShowPosition);
        fn_vTurnMatrixX(&stShowMatrix, FX_g_xLightAngleX);
        fn_vTurnMatrixY(&stShowMatrix, FX_g_xLightAngleY);
        fn_vTurnMatrixZ(&stShowMatrix, FX_g_xLightAngleZ);
    }

    /* gyrophare | EN: rotating beacon */
    if (FX_fn_p_stMSLight(hSO)->bGiroPhare != 0) {
        MTH_tdxReal xAngle;

        FX_g_xLightAngleY = FX_fn_p_stMSLight(hSO)->xGiroAngle;
        fn_vTurnMatrixZ(&stLightMatrix, FX_g_xLightAngleY);
        if (FX_g_bShowLights != 0)
            fn_vTurnMatrixZ(&stShowMatrix, FX_g_xLightAngleY);
        FX_fn_vSetTranslation(&stLightMatrix, &stPosition);
        xAngle = FX_g_xLightAngleY + FX_fn_p_stMSLight(hSO)->xStepGiro;
        FX_g_xLightAngleY = xAngle;
        if (xAngle > FX_C_xTwoPi)
            FX_g_xLightAngleY = 0.0f;
        FX_fn_p_stMSLight(hSO)->xGiroAngle = FX_g_xLightAngleY;
    }

    /* pulsation de la portée | EN: range pulsation */
    if (FX_fn_p_stMSLight(hSO)->bPulsing != 0) {
        MTH_tdxReal xNear, xFar, xStep;

        GLI_vGetLightNearFar(FX_fn_p_stLight(hSO), &xNear, &xFar);
        FX_g_xLightAngleX = xFar;            /* globale réutilisée pour la portée | EN: global reused for the range */
        xStep = FX_fn_p_stMSLight(hSO)->xStepPulse;
        FX_g_xLightPulseStep = xStep;
        FX_g_xLightAngleX = FX_g_xLightAngleX + xStep;
        if (FX_g_xLightAngleX > FX_fn_p_stMSLight(hSO)->xMaxRangePulse || FX_g_xLightAngleX < 0.0f) {
            FX_g_xLightPulseStep = -xStep;
            FX_g_xLightAngleX = R3_FMA(FX_C_xPulseRebound, -xStep, FX_g_xLightAngleX);
        }
        FX_fn_p_stMSLight(hSO)->xStepPulse = FX_g_xLightPulseStep;
        GLI_vSetLightNearFar(FX_fn_p_stLight(hSO), 0.0f, FX_g_xLightAngleX);
    }

    GLI_xSetLightMatrix(FX_fn_p_stLight(hSO), &stLightMatrix);
    if (FX_g_bShowLights != 0) {
        R3_CopyWord(&stShowPosition.xX, &stShowMatrix.stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&stShowPosition.xY, &stShowMatrix.stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&stShowPosition.xZ, &stShowMatrix.stTransformMatrix.stCol_3.xZ);
        stShowPosition.xX = stShowPosition.xX + FX_fn_p_stMSLight(hSO)->stOffsetVect.xX;
        stShowPosition.xY = stShowPosition.xY + FX_fn_p_stMSLight(hSO)->stOffsetVect.xY;
        stShowPosition.xZ = stShowPosition.xZ + FX_fn_p_stMSLight(hSO)->stOffsetVect.xZ;
        GEO_vSetPointOfObject(FX_fn_p_stMSLight(hSO)->p_stVisuLight, &stShowPosition, 1);
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 FX_g_bShowLights;   /* données+0x278cf0 */
MTH_tdxReal FX_g_xLightAngleX;   /* données+0x4518 */
MTH_tdxReal FX_g_xLightAngleY;   /* données+0x4514 */
MTH_tdxReal FX_g_xLightAngleZ;   /* données+0x4510 */
MTH_tdxReal FX_g_xLightPulseStep = 0x1.99999a0000000p-3f;   /* données+0x450c */
#endif /* R3_NATIVE */
