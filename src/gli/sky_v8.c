/*
 * sky_v8.c — ciel du secteur : sprite de fond qui couvre le rectangle de découpe de la fenêtre, texturé par le
 * matériau visuel du ciel du secteur, défilant selon l'orientation de la caméra (lot mec_divers, vague 8).
 * EN: sky_v8.c — sector sky: background sprite covering the window clipping rectangle, textured by the
 * visual material of the sector sky, scrolling according to the camera orientation (mec_divers batch, wave 8).
 */
#include "gli.h"
#include "../sect/sect.h"
#include "../platform/r3_port.h"

#define GLI_C_xSkyLookUpLimit 0.9f          /* au-delà (axe X de la caméra presque vertical) : U fixe
                                             * EN: beyond this (camera X axis almost vertical): fixed U */
#define GLI_C_xSkyPi 3.1415927f
#define GLI_C_ulSkyDrawMask 0xFFFFFBFFu     /* -1025 : tout sauf le bit 0x400
                                             * EN: -1025: everything except bit 0x400 */
#define GLI_C_lSkyFogMode 2                 /* bFogIsOn pendant le dessin du ciel (supposé : brouillard spécial)
                                             * EN: bFogIsOn while drawing the sky (assumed: special fog) */

void GLI_DRV_vSendBackgroundOpaqueSpriteWithUV(GLI_tdstAligned2DVector *a4_stVertex, float *a8_xUV);

/* 0x1055e0 — dessine le ciel du secteur hSector vu par la caméra hCamera dans la fenêtre p_stVpt : U vient du cap
 * de l'axe X de la caméra (atan2 / π, 0 si cet axe est presque vertical), V de la composante Z de son axe Z.
 * Rend 0 si le secteur n'a pas de ciel
 * EN: draw the sky of sector hSector seen by camera hCamera in window p_stVpt: U comes from the heading
 * of the camera X axis (atan2 / π, 0 if this axis is almost vertical), V from the Z component of its Z axis.
 * Returns 0 if the sector has no sky */
ACP_tdxBool fn_bDisplaySky(HIE_tdstSuperObject *hSector, HIE_tdstSuperObject *hCamera,
                           GLD_tdstViewportAttributes *p_stVpt)
{
    SECT_tdstSector *p_stSector = (SECT_tdstSector *)hSector->hLinkedObject;
    MTH4D_tdstMatrix *p_stMatrix;
    GLI_tdstAligned2DVector a4_stVertex[4];
    MTH_tdxReal a8_xUV[8];
    MTH_tdxReal xU0, xV0, xU1, xV1;
    MTH_tdxReal xRight, xLeft, xBottom, xTop;
    ubiS32 lSavedFog;

    if (p_stSector->pSkyVisualMaterial == NULL)
        return 0;
    p_stMatrix = &((MAT_tdstTransformation *)hCamera->hGlobalMatrix)->stTransformMatrix;
    if (p_stMatrix->stCol_0.xZ > GLI_C_xSkyLookUpLimit)
        xU0 = 0.0f;
    else
        xU0 = -((MTH_tdxReal)atan2(p_stMatrix->stCol_0.xY, p_stMatrix->stCol_0.xX) / GLI_C_xSkyPi);
    xV0 = p_stMatrix->stCol_2.xZ;
    xU1 = 1.0f + xU0;
    xV1 = 1.0f + xV0;

    /* X des sommets lu en +0x40/+0x44, Y en +0x38/+0x3c : les noms de gld.h (supposés) semblent décalés
     * EN: vertex X read at +0x40/+0x44, Y at +0x38/+0x3c: the names in gld.h (assumed) seem shifted */
    xRight = (MTH_tdxReal)p_stVpt->ulClipRightInPix;
    xLeft = (MTH_tdxReal)p_stVpt->ulClipLeftInPix;
    xBottom = (MTH_tdxReal)p_stVpt->ulClipBottomInPix;
    xTop = (MTH_tdxReal)p_stVpt->ulClipTopInPix;
    a4_stVertex[0].xX = xRight;
    a4_stVertex[0].xY = xLeft;
    a4_stVertex[1].xX = xBottom;
    a4_stVertex[1].xY = xLeft;
    a4_stVertex[2].xX = xBottom;
    a4_stVertex[2].xY = xTop;
    a4_stVertex[3].xX = xRight;
    a4_stVertex[3].xY = xTop;
    a8_xUV[0] = xU0;
    a8_xUV[1] = xV0;
    a8_xUV[2] = xU1;
    a8_xUV[3] = xV0;
    a8_xUV[4] = xU1;
    a8_xUV[5] = xV1;
    a8_xUV[6] = xU0;
    a8_xUV[7] = xV1;

    GLI_vSetGlobalAlpha_Normalized(1.0f);
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = (GLI_tdstMaterial *)p_stSector->pSkyVisualMaterial;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->xMaterialType = GLI_C_ulSkyDrawMask;
    GLI_BIG_GLOBALS->ulDrawMask = GLI_C_ulSkyDrawMask;
    GLI_BIG_GLOBALS->ulCurrentDrawMask = GLI_C_ulSkyDrawMask;
    lSavedFog = GLI_BIG_GLOBALS->bFogIsOn;
    GLI_BIG_GLOBALS->bFogIsOn = GLI_C_lSkyFogMode;
    GLI_vDoMaterialSelection();
    GLI_DRV_vSendBackgroundOpaqueSpriteWithUV(a4_stVertex, a8_xUV);
    GLI_BIG_GLOBALS->bFogIsOn = lSavedFog;
    return 1;
}
