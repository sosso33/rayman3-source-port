/*
 * gli_misc.c — module GLI, lot affsys : adaptation d'une caméra à sa fenêtre de rendu (projection, plans de
 * découpe), textures animées et défilement des coordonnées de texture.
 * Globales : src/gli/globals.tsv.
 *
 * EN: gli_misc.c — GLI module, affsys batch: fitting a camera to its rendering window (projection, clipping
 * planes), animated textures and texture coordinate scrolling.
 * Globals: src/gli/globals.tsv.
 */
#include "gli.h"
#include "gli_dx8.h"
#include "../platform/r3_port.h"

/* ==== Caméra ========================================================================================
 * EN: ==== Camera ======================================================================================== */

#define GLI_C_xHalf 0.5f
#define GLI_C_xReferenceRatio 0.75f          /* rapport hauteur / largeur de référence (4/3)
                                              * EN: reference height / width ratio (4/3) */
#define GLI_C_lPerspectiveMode GLI_C_lPerspectiveCameraBis   /* seul mode traité (103) | EN: only mode handled (103) */

/* 1 / tan(xAngle / 2), en double précision puis arrondi | EN: 1 / tan(xAngle / 2), in double precision then rounded */
static float GLI_fn_xCotHalf(float xAngle)
{
    return (float)(1.0 / tan((double)(GLI_C_xHalf * xAngle)));
}

/* Inverse de la norme du vecteur (xA, b), b² donné | EN: Inverse of the norm of the vector (xA, b), b² given */
static float GLI_fn_xInvNorm(float xA, float xBSquare)
{
    return 1.0f / (float)sqrt(R3_FMA(xA, xA, xBSquare));
}

/* 0x1743f0 : adapte la caméra à la fenêtre : centre de l'écran ; caméra en perspective (mode 103) : rapports de
 * projection d'après les ouvertures et le rapport hauteur / largeur (référence 0,75), distance de l'écran,
 * échelles, et les quatre plans de découpe (normales unitaires, distances nulles) d'après le rectangle de
 * découpe. Le résultat n'a pas de sens : c'est la valeur laissée dans r3 par l'original (hauteur de la fenêtre,
 * ou dernière différence calculée avant l'appel de sqrt)
 *
 * EN: fit the camera to the window: screen center; perspective camera (mode 103): projection ratios
 * from the openings and the height / width ratio (reference 0.75), screen distance, scales, and the four
 * clipping planes (unit normals, zero distances) from the clipping rectangle. The result is meaningless: it
 * is the value left in r3 by the original (window height, or last difference computed before the sqrt call) */
ubiS32 GLI_xAdjustCameraToViewport2(GLD_tdstDeviceAttributes *p_stDev, GLD_tdstViewportAttributes *p_stVpt,
                                    GLI_tdstCamera *p_stCam)
{
    /* lus avant la première écriture, comme l'original | EN: read before the first write, like the original */
    float xWidth = (float)p_stVpt->ulWidth;
    float xLeft = (float)p_stVpt->lLeft;
    float xHeight = (float)p_stVpt->ulHeight;
    float xPixelRatioX = p_stDev->xPixelRatioX;
    float xPixelRatioY = p_stDev->xPixelRatioY;
    float xScaledWidth, xRatio, xSide, xFocal, xInv;
    float xHalfSize, xFocalSquare;
    ubiS32 lLastDifference;

    xScaledWidth = xWidth * xPixelRatioX;
    p_stCam->stTrans.xX = R3_FMA(GLI_C_xHalf, xWidth, xLeft);
    xRatio = (xHeight * xPixelRatioY) / xScaledWidth;
    p_stCam->stTrans.xY = R3_FMA(GLI_C_xHalf, xHeight, (float)p_stVpt->lTop);
    if (p_stCam->lCameraMode != GLI_C_lPerspectiveMode)
        return (ubiS32)p_stVpt->ulHeight;

    /* rapports de projection | EN: projection ratios */
    if (!(xRatio < GLI_C_xReferenceRatio)) {
        p_stCam->xXProjectionRatio = GLI_fn_xCotHalf(p_stCam->xAlphaX);
        p_stCam->xYProjectionRatio = (GLI_C_xReferenceRatio * GLI_fn_xCotHalf(p_stCam->xAlphaY)) / xRatio;
    } else {
        p_stCam->xXProjectionRatio = (xRatio * GLI_fn_xCotHalf(p_stCam->xAlphaX)) / GLI_C_xReferenceRatio;
        p_stCam->xYProjectionRatio = GLI_fn_xCotHalf(p_stCam->xAlphaY);
    }
    p_stCam->xScreen = (GLI_C_xHalf * xScaledWidth) * p_stCam->xXProjectionRatio;
    p_stCam->stScale.xX = -(1.0f / p_stDev->xPixelRatioX);
    p_stCam->stScale.xY = -(xHeight / ((2.0f * p_stCam->xScreen) / p_stCam->xYProjectionRatio));

    /* plans gauche et droit | EN: left and right planes */
    xSide = (float)(ubiS32)(p_stVpt->ulClipBottomInPix - p_stVpt->lLeft - (p_stVpt->ulWidth >> 1));
    xHalfSize = (float)(p_stVpt->ulWidth >> 1);
    if (!(xRatio < GLI_C_xReferenceRatio))
        xFocal = xHalfSize / (float)tan((double)(GLI_C_xHalf * p_stCam->xAlphaX));
    else
        xFocal = xHalfSize
                 / (float)tan((double)(GLI_C_xHalf * ((GLI_C_xReferenceRatio * p_stCam->xAlphaX) / xRatio)));
    xFocalSquare = xFocal * xFocal;
    xInv = GLI_fn_xInvNorm(xSide, xFocalSquare);
    p_stCam->stNormPlaneLeft.xX = -xFocal * xInv;
    p_stCam->stNormPlaneLeft.xY = 0.0f;
    p_stCam->stNormPlaneLeft.xZ = -xSide * xInv;
    xSide = (float)(ubiS32)((p_stVpt->ulWidth >> 1) - (p_stVpt->ulClipRightInPix - p_stVpt->lLeft));
    xInv = GLI_fn_xInvNorm(xSide, xFocalSquare);
    p_stCam->stNormPlaneRight.xX = xFocal * xInv;
    p_stCam->stNormPlaneRight.xY = 0.0f;
    p_stCam->stNormPlaneRight.xZ = -xSide * xInv;

    /* plans bas et haut | EN: bottom and top planes */
    xSide = (float)(ubiS32)(p_stVpt->ulClipTopInPix - p_stVpt->lTop - (p_stVpt->ulHeight >> 1));
    xHalfSize = (float)(p_stVpt->ulHeight >> 1);
    if (!(xRatio < GLI_C_xReferenceRatio))
        xFocal = xHalfSize
                 / (float)tan((double)(GLI_C_xHalf * ((p_stCam->xAlphaY * xRatio) / GLI_C_xReferenceRatio)));
    else
        xFocal = xHalfSize / (float)tan((double)(GLI_C_xHalf * p_stCam->xAlphaY));
    xFocalSquare = xFocal * xFocal;
    xInv = GLI_fn_xInvNorm(xSide, xFocalSquare);
    p_stCam->stNormPlaneDown.xX = 0.0f;
    p_stCam->stNormPlaneDown.xY = -xFocal * xInv;
    p_stCam->stNormPlaneDown.xZ = -xSide * xInv;
    lLastDifference = (ubiS32)(p_stVpt->ulClipLeftInPix - p_stVpt->lTop);
    xSide = (float)(ubiS32)((p_stVpt->ulHeight >> 1) - lLastDifference);
    xInv = GLI_fn_xInvNorm(xSide, xFocalSquare);
    p_stCam->stNormPlaneUp.xX = 0.0f;
    p_stCam->stNormPlaneUp.xY = xFocal * xInv;
    p_stCam->stNormPlaneUp.xZ = -xSide * xInv;
    p_stCam->xDistPlaneUp = 0.0f;
    p_stCam->xDistPlaneDown = 0.0f;
    p_stCam->xDistPlaneRight = 0.0f;
    p_stCam->xDistPlaneLeft = 0.0f;
    return lLastDifference;
}

/* ==== Textures animées ================================================================================
 * EN: ==== Animated textures =============================================================================== */

extern ubiU32 GLI_g_ulCyclingTexturesFrame;
extern MTH_tdxReal GLI_g_xCyclingTexturesTime;
extern MTH_tdxReal GLI_g_xCyclingTexturesLastDT;
extern MTH_tdxReal GLI_g_xFrameLengthScale;
extern MTH_tdxReal GLI_g_xWorldSpriteParam;
extern ubiU8 GLI_g_bDrawingWorldSprite;
extern ubiU8 GLI_g_bWorldSpriteFlag;
extern ubiU8 GLI_g_ucWorldSpriteResult;

#define GLI_C_ucRotate 0x08                  /* c_Flags : rotation des coordonnées de texture (supposé)
                                              * EN: c_Flags: rotation of texture coordinates (assumed) */
#define GLI_C_ucNextStageAnimated 0x40       /* c_Flags : l'étage suivant est aussi à animer (supposé)
                                              * EN: c_Flags: the next stage is also to be animated (assumed) */
#define GLI_C_xRoundHalf 0.5f
#define GLI_C_xWorldSpriteTimeScale 0.75f

/* (xCos, xSin) multiplié par (xStepCos, xStepSin) : rotation d'un angle de plus
 * EN: (xCos, xSin) multiplied by (xStepCos, xStepSin): rotation by one more angle */
static void GLI_fn_vRotate(float *p_xCos, float *p_xSin, float xStepCos, float xStepSin)
{
    float xCos = *p_xCos;
    float xSin = *p_xSin;

    *p_xCos = R3_FMS(xCos, xStepCos, xSin * xStepSin);
    *p_xSin = R3_FMA(xCos, xStepSin, xSin * xStepCos);
}

/* Fait défiler et tourner les coordonnées de texture d'un étage selon le dernier pas de temps (rotation : angle
 * de l'étage multiplié par le pas arrondi, par doubles pas puis pas simples)
 * EN: Scroll and rotate the texture coordinates of a stage according to the last time step (rotation: stage
 * angle multiplied by the rounded step, by double steps then single steps) */
static void GLI_fn_vAnimateStage(GLI_tdstMultiTextureMaterial *p_stStage)
{
    if (p_stStage->c_Flags & GLI_C_ucScrollU)
        p_stStage->xCurrentPosU = R3_FMA(p_stStage->xPosU, GLI_g_xCyclingTexturesLastDT, p_stStage->xCurrentPosU);
    if (p_stStage->c_Flags & GLI_C_ucScrollV)
        p_stStage->xCurrentPosV = R3_FMA(p_stStage->xPosV, GLI_g_xCyclingTexturesLastDT, p_stStage->xCurrentPosV);
    if (p_stStage->c_Flags & GLI_C_ucRotate) {
        ubiU32 ulSteps = (ubiU32)R3_FloatToS32(GLI_C_xRoundHalf + GLI_g_xCyclingTexturesLastDT);
        float xCos, xSin, xCurCos, xCurSin;

        if (ulSteps == 2) {
            xCos = p_stStage->xCosDoubleAngle;
            xSin = p_stStage->xSinDoubleAngle;
        } else if (ulSteps == 1) {
            xCos = p_stStage->xCosAngle;
            xSin = p_stStage->xSinAngle;
        } else {
            xCos = 1.0f;
            xSin = 0.0f;
            /* (pas non signé : un pas négatif ferait tourner la boucle environ 2^31 fois, comme l'original)
             * EN: (unsigned step: a negative step would make the loop run about 2^31 times, like the original) */
            for (; ulSteps >= 2; ulSteps -= 2)
                GLI_fn_vRotate(&xCos, &xSin, p_stStage->xCosDoubleAngle, p_stStage->xSinDoubleAngle);
            for (; ulSteps >= 1; ulSteps--)
                GLI_fn_vRotate(&xCos, &xSin, p_stStage->xCosAngle, p_stStage->xSinAngle);
        }
        xCurCos = p_stStage->xCurrentCosAngle;
        xCurSin = p_stStage->xCurrentSinAngle;
        p_stStage->xCurrentSinAngle = R3_FMA(xCurCos, xSin, xCurSin * xCos);
        p_stStage->xCurrentCosAngle = R3_FMS(xCurCos, xCos, xCurSin * xSin);
    }
}

/* Saute d'un coup les cycles complets écoulés : *p_xStart avance de floor(écart / durée du cycle) cycles
 * EN: Skip all elapsed complete cycles at once: *p_xStart advances by floor(difference / cycle duration) cycles */
static void GLI_fn_vSkipWholeCycles(GLI_tdstMaterial *p_stMat, float *p_xStart, float xNodeTime)
{
    float xElapsed = GLI_g_xCyclingTexturesTime - *p_xStart;
    float xCycle = (float)p_stMat->lNumberOfDisplayNode * xNodeTime;

    if (xElapsed > xCycle) {
        float xCycles = (float)floor((double)(xElapsed / xCycle));

        *p_xStart = R3_FMA((float)p_stMat->lNumberOfDisplayNode, xCycles * xNodeTime, *p_xStart);
    }
}

/* 0x1776b0 : une fois par trame et par matériau (sauf pendant le dessin d'un sprite du monde) : défilement et
 * rotation des coordonnées de texture des étages animés, puis texture animée : avance d'autant de textures que le
 * temps écoulé le demande (durées multipliées par le facteur du pilote) et la pose dans le matériau (type
 * conservé). Sprite du monde : animation repartie de la première texture, durées en plus multipliées par
 * l'échelle de trame ; arrêt sur la dernière texture pendant le dessin (GLI_g_ucWorldSpriteResult à 1)
 *
 * EN: once per frame and per material (except while drawing a world sprite): scrolling and rotation
 * of the texture coordinates of animated stages, then animated texture: advance by as many textures as the
 * elapsed time requires (durations multiplied by the driver factor) and set it in the material (type
 * kept). World sprite: animation restarted from the first texture, durations also multiplied by
 * the frame scale; stops on the last texture during drawing (GLI_g_ucWorldSpriteResult to 1) */
void GLI_xRefreshAnimatedTexture(GLI_tdstMaterial *p_stMat)
{
    GLI_tdstMultiTextureMaterial *p_stStage;
    GLI_tdstAnimatedTextureNode *p_stNext;
    float xNodeTime;
    ubiU32 ulSavedType;
    ubiU8 bDrawing;

    if (p_stMat->lActualRefreshNumber != GLI_g_ulCyclingTexturesFrame) {
        p_stStage = &p_stMat->a_stMultiMaterial[0];
        for (;;) {
            GLI_fn_vAnimateStage(p_stStage);
            if (!(p_stStage->c_Flags & GLI_C_ucNextStageAnimated))
                break;
            p_stStage++;
        }
        if (p_stMat->a_stMultiMaterial[0].pst_Texture != NULL && p_stMat->lNumberOfDisplayNode > 1
            && (p_stMat->uiFlags & GLI_C_uwMatLockedAnimatedTexture) == 0) {
            GLI_g_ucWorldSpriteResult = 0;
            if (GLI_g_bWorldSpriteFlag != 0) {
                p_stMat->p_stActualAnimatedTextureNode = p_stMat->p_stFirstAnimatedTextureNode;
                xNodeTime = GLI_g_xFrameLengthScale
                            * (p_stMat->p_stFirstAnimatedTextureNode->xDisplayTime * GLI_DX8_g_stDriverInfo.xRefreshRate);
                GLI_fn_vSkipWholeCycles(p_stMat, &GLI_g_xWorldSpriteParam, xNodeTime);
                bDrawing = GLI_g_bDrawingWorldSprite;
                while (GLI_g_xCyclingTexturesTime - GLI_g_xWorldSpriteParam > xNodeTime) {
                    GLI_g_xWorldSpriteParam = GLI_g_xWorldSpriteParam + xNodeTime;
                    p_stNext = p_stMat->p_stActualAnimatedTextureNode->p_stNextDisplayNode;
                    if (p_stNext != NULL) {
                        p_stMat->p_stActualAnimatedTextureNode = p_stNext;
                    } else if (bDrawing != 0) {
                        GLI_g_ucWorldSpriteResult = 1;
                        break;
                    } else {
                        p_stMat->p_stActualAnimatedTextureNode = p_stMat->p_stFirstAnimatedTextureNode;
                    }
                    /* sic : le facteur 0,75 ne s'applique qu'à partir de la deuxième texture
                     * EN: sic: the 0.75 factor only applies from the second texture on */
                    xNodeTime = GLI_g_xFrameLengthScale
                                * (GLI_C_xWorldSpriteTimeScale
                                   * (p_stMat->p_stActualAnimatedTextureNode->xDisplayTime
                                      * GLI_DX8_g_stDriverInfo.xRefreshRate));
                }
            } else if (p_stMat->p_stActualAnimatedTextureNode->xDisplayTime > 0.0f) {
                xNodeTime = p_stMat->p_stActualAnimatedTextureNode->xDisplayTime * GLI_DX8_g_stDriverInfo.xRefreshRate;
                GLI_fn_vSkipWholeCycles(p_stMat, &p_stMat->xActualDisplayTimeSinceStartOfLastTexture, xNodeTime);
                while (GLI_g_xCyclingTexturesTime - p_stMat->xActualDisplayTimeSinceStartOfLastTexture > xNodeTime) {
                    p_stMat->xActualDisplayTimeSinceStartOfLastTexture =
                        p_stMat->xActualDisplayTimeSinceStartOfLastTexture + xNodeTime;
                    p_stNext = p_stMat->p_stActualAnimatedTextureNode->p_stNextDisplayNode;
                    if (p_stNext != NULL)
                        p_stMat->p_stActualAnimatedTextureNode = p_stNext;
                    else
                        p_stMat->p_stActualAnimatedTextureNode = p_stMat->p_stFirstAnimatedTextureNode;
                    xNodeTime = p_stMat->p_stActualAnimatedTextureNode->xDisplayTime
                                * GLI_DX8_g_stDriverInfo.xRefreshRate;
                }
            }
            ulSavedType = p_stMat->xMaterialType;
            GLI_xSetMaterialTexture(p_stMat, p_stMat->p_stActualAnimatedTextureNode->p_stTexture);
            p_stMat->xMaterialType = ulSavedType;
        }
    }
    if (GLI_g_bWorldSpriteFlag == 0)
        p_stMat->lActualRefreshNumber = GLI_g_ulCyclingTexturesFrame;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 GLI_g_bDrawingWorldSprite;   /* données+0x20a7f0 */
ubiU8 GLI_g_bWorldSpriteFlag;   /* données+0x20a7f1 */
ubiU8 GLI_g_ucWorldSpriteResult;   /* données+0x20a7f2 */
ubiU32 GLI_g_ulCyclingTexturesFrame;   /* données+0x20a7f8 */
MTH_tdxReal GLI_g_xCyclingTexturesLastDT;   /* données+0x20a800 */
MTH_tdxReal GLI_g_xCyclingTexturesTime;   /* données+0x20a7fc */
MTH_tdxReal GLI_g_xFrameLengthScale;   /* données+0x28cd8 */
MTH_tdxReal GLI_g_xWorldSpriteParam;   /* données+0x20a7f4 */
#endif /* R3_NATIVE */
