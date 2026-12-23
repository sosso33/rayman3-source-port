/*
 * ago3_meth_a_v22.c — AGO3, vague 22 (lot a) : méthodes Process et Display des cibles (indicateur de visée), des
 * scores flottants, des sprites à durée et à zoom, et Process de la transition. Appelées par leur table
 * (AGO3_vProcessAll, AGO3_vDisplayAll ; src/ago/ago2.c). Vues des objets : disposition de la version Mac (32 bits),
 * recopiées des Init (ago3_init_a_v13.c, ago3_init_b_v13.c) et complétées.
 *
 * Noms C : AGO3_<Classe>_v<Méthode>, this : void * en premier paramètre.
 *
 * EN: ago3_meth_a_v22.c — AGO3, wave 22 (batch a): Process and Display methods of targets (aiming indicator),
 * floating
 * scores, duration and zoom sprites, and Process of the transition. Called through their table
 * (AGO3_vProcessAll, AGO3_vDisplayAll; src/ago/ago2.c). Views of the objects: Mac version layout (32 bits),
 * copied from the Inits (ago3_init_a_v13.c, ago3_init_b_v13.c) and completed.
 *
 * C names: AGO3_<Class>_v<Method>, this: void * as first parameter.
 */
#include "ago.h"
#include "../platform/r3_port.h"

/* ---- fonctions d'autres modules ---- | EN: ---- functions of other modules ---- */
ubiU8 GLI_vDrawWorldSpriteWithUVs(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY, float xU0,
                                  float xV0, float xU1, float xV1, GLD_tdstViewportAttributes *p_stVpt,
                                  ubiU32 ulParam);
ubiU8 GLI_vDrawWorldSpriteWithUVsOrientedOpt(MTH3D_tdstVector *p_stPoint, void *p_vMaterial, float fSizeX,
                                             float fSizeY, float xU0, float xV0, float xU1, float xV1,
                                             GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam, float xAngle);
void GLI_vDrawWorldSemiLookatSprite(float *p_fStart, float *p_fEnd, void *p_vMaterial, float fSize,
                                    GLD_tdstViewportAttributes *p_stVpt, float fParam, ubiS32 lDoubleQuad,
                                    float xStartAlpha, float xEndAlpha);
ubiS32 GLI_xRefreshAnimatedTextureIfNeeded(AGO_tdstMaterial_ *p_stMat);
void GLI_vEnableDepthTest(void);
void GLI_vDisableDepthTest(void);
double GLI_xGetCameraMatrix(void *p_stCam, MAT_tdstTransformation *p_stMatrix);
MAT_tdstTransformation *AGO_GetMainCharacterPosition(MTH3D_tdstVector *p_stPosition);
void AGO_Define_OrthogonalVectorsV1Flat(MTH3D_tdstVector *p_stV1, MTH3D_tdstVector *p_stV2,
                                        MTH3D_tdstVector *p_stV3);
void fn_vTurnMatrixX(MAT_tdstTransformation *p_stMatrix, MTH_tdxReal xAngle);
void fn_vTurnMatrixZ(MAT_tdstTransformation *p_stMatrix, MTH_tdxReal xAngle);
void AGO_vAddParticle(ubiU32 ulType, MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stVec, void *p_vMaterial,
                      float xSize);

extern MTH_tdxReal AGO_g_xFrameParam;
extern MTH_tdxReal GLI_g_xCurrentTime;
extern char AGO3_g_szTransitionDots[];

#define AGO3_C_xAlphaMax 255.0f
#define AGO3_C_ulSpriteFlags 1                /* dernier paramètre des sprites du monde
                                               * EN: last parameter of world sprites */

/* ==== AGO3_Target : cible tournante (indicateur de visée) =================================================
 * EN: ==== AGO3_Target: rotating target (aiming indicator) ==================================================== */

typedef struct AGO3_tdstTarget {
    AGO3_tdstObject stPart;
    MTH_tdxReal xRadius;                      /* +0x20 taille × (k + 0,25 cos(3 t)) : pulsation (supposé)
                                               * EN: +0x20 size × (k + 0.25 cos(3 t)): pulsation (assumed) */
    MTH_tdxReal xSpinSpeed;                   /* +0x24 X du second vecteur : vitesse de rotation (× 5 rad/s)
                                               * EN: +0x24 X of the second vector: rotation speed (× 5 rad/s) */
} AGO3_tdstTarget;

#define AGO3_C_xTargetSpin 5.0f

/* 0x301e0 Display__11AGO3_TargetFP27GLD_tdstViewportAttributes_ : sprite opaque, sans test de profondeur, qui
 * tourne avec le temps (angle 5 × temps × xSpinSpeed)
 * EN: Display__11AGO3_TargetFP27GLD_tdstViewportAttributes_: opaque sprite, without depth test, that
 * rotates with time (angle 5 × time × xSpinSpeed) */
void AGO3_Target_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstTarget *p_stThis = (AGO3_tdstTarget *)p_vThis;

    GLI_vSetGlobalAlpha(AGO3_C_xAlphaMax);
    GLI_vDisableDepthTest();
    GLI_vDrawWorldSpriteWithUVsOrientedOpt(&p_stThis->stPart.stPosition, p_stThis->stPart.p_stMaterial,
                                           p_stThis->xRadius, p_stThis->xRadius, 0.0f, 1.0f, 1.0f, 0.0f, p_stVpt,
                                           AGO3_C_ulSpriteFlags,
                                           (AGO3_C_xTargetSpin * GLI_g_xCurrentTime) * p_stThis->xSpinSpeed);
    GLI_vEnableDepthTest();
}

/* ==== AGO3_OrientedTarget : cible posée face à la caméra et tournée vers le personnage principal ===========
 * EN: ==== AGO3_OrientedTarget: target placed facing the camera and turned toward the main character =========== */

typedef struct AGO3_tdstOrientedTarget {
    AGO3_tdstObject stPart;
    MTH3D_tdstVector stMainCharacter;         /* +0x20 second vecteur reçu ; remplacé à chaque affichage par la
                                                 position du personnage principal
                                                 EN: +0x20 second vector received; replaced at each display by the
                                                 position of the main character */
    MTH_tdxReal xAngle;                       /* +0x2c 30° à la construction ; AGO_g_xCustomIconParam degrés si les
                                                 UV d'icône sont imposées : inclinaison vers la caméra
                                                 EN: +0x2c 30° at construction; AGO_g_xCustomIconParam degrees if the
                                                 icon UVs are imposed: tilt toward the camera */
    MTH_tdxReal xSize;                        /* +0x30 */
    MTH3D_tdstVector a4_stCorners[4];         /* +0x34 coins du quadrilatère dessiné
                                               * EN: +0x34 corners of the drawn quadrilateral */
} AGO3_tdstOrientedTarget;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO3_tdstOrientedTarget) == 100, "AGO3_tdstOrientedTarget");
#endif

#define AGO3_C_xHalfPi 1.57079637f
#define AGO3_C_xCosAlmostOne 0.999998987f     /* au-delà, angle nul (acos évité)
                                               * EN: beyond, zero angle (acos avoided) */
#define AGO3_C_xPi 3.14159274f
#define AGO3_C_ulMatrixType 5                 /* MAT_fn_vInitTransformationAndType : rotation (supposé)
                                               * EN: MAT_fn_vInitTransformationAndType: rotation (assumed) */

/* Coins d'un quadrilatère centré en p_stCenter, de demi-axes stX et stY (ordre des écritures de l'original ; le
 * centre est relu à chaque fois)
 * EN: Corners of a quadrilateral centered at p_stCenter, of half-axes stX and stY (order of the original's writes;
 * the center is reread each time) */
static void AGO3_fn_vOrientedTargetCorners(AGO3_tdstOrientedTarget *p_stThis, MTH3D_tdstVector *p_stX,
                                           MTH3D_tdstVector *p_stY)
{
    MTH3D_tdstVector *p_stCenter = &p_stThis->stPart.stPosition;
    MTH3D_tdstVector *a4_stCorner = p_stThis->a4_stCorners;

    a4_stCorner[1].xX = p_stY->xX + (p_stCenter->xX + p_stX->xX);
    a4_stCorner[2].xX = (p_stCenter->xX + p_stX->xX) - p_stY->xX;
    a4_stCorner[0].xX = p_stY->xX + (p_stCenter->xX - p_stX->xX);
    a4_stCorner[3].xX = (p_stCenter->xX - p_stX->xX) - p_stY->xX;
    a4_stCorner[2].xZ = (p_stCenter->xZ + p_stX->xZ) - p_stY->xZ;
    a4_stCorner[3].xZ = (p_stCenter->xZ - p_stX->xZ) - p_stY->xZ;
    a4_stCorner[0].xZ = p_stY->xZ + (p_stCenter->xZ - p_stX->xZ);
    a4_stCorner[1].xZ = p_stY->xZ + (p_stCenter->xZ + p_stX->xZ);
    a4_stCorner[0].xY = p_stY->xY + (p_stCenter->xY - p_stX->xY);
    a4_stCorner[1].xY = p_stY->xY + (p_stCenter->xY + p_stX->xY);
    a4_stCorner[2].xY = (p_stCenter->xY + p_stX->xY) - p_stY->xY;
    a4_stCorner[3].xY = (p_stCenter->xY - p_stX->xY) - p_stY->xY;
}

/* 0x25520 Display__19AGO3_OrientedTargetFP27GLD_tdstViewportAttributes_ : repère tourné vers la caméra (axes
 * orthogonaux à la direction cible → caméra, renversés), incliné de π/2 − xAngle autour de X, puis tourné autour
 * de Z de l'angle horizontal entre la caméra et le personnage principal vus de la cible ; quadrilatère opaque de
 * demi-côté xSize dessiné sans test de profondeur.
 * EN: Display__19AGO3_OrientedTargetFP27GLD_tdstViewportAttributes_: basis turned toward the camera (axes
 * orthogonal to the target → camera direction, reversed), tilted by π/2 − xAngle around X, then turned around
 * Z by the horizontal angle between the camera and the main character seen from the target; opaque quadrilateral
 * of half-side xSize drawn without depth test. */
void AGO3_OrientedTarget_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstOrientedTarget *p_stThis = (AGO3_tdstOrientedTarget *)p_vThis;
    MAT_tdstTransformation stCamera, stInvCamera, stFrame;
    MTH3D_tdstVector stCamPos, stDir, stOrtho1, stOrtho2, stX, stY;
    MTH4D_tdstMatrix *p_stM;
    MTH_tdxReal xToCamX, xToCamY, xToCamZ, xToCharX, xToCharY, xHorizontal2, xInvLength, xSize;

    GLI_xGetCameraMatrix(p_stVpt->p_vSpecificToXD->p_stCam, &stCamera);
    MAT_fn_vInvert(&stInvCamera, &stCamera);
    stCamPos.xX = stInvCamera.stTransformMatrix.stCol_3.xX;
    stCamPos.xY = stInvCamera.stTransformMatrix.stCol_3.xY;
    stCamPos.xZ = stInvCamera.stTransformMatrix.stCol_3.xZ;
    AGO_GetMainCharacterPosition(&p_stThis->stMainCharacter);

    xToCamX = stCamPos.xX - p_stThis->stPart.stPosition.xX;
    xToCamY = stCamPos.xY - p_stThis->stPart.stPosition.xY;
    xToCharX = p_stThis->stMainCharacter.xX - p_stThis->stPart.stPosition.xX;
    xToCamZ = stCamPos.xZ - p_stThis->stPart.stPosition.xZ;
    xToCharY = p_stThis->stMainCharacter.xY - p_stThis->stPart.stPosition.xY;
    xHorizontal2 = xToCamX * xToCamX + xToCamY * xToCamY;

    /* repère : axe Z vers la caméra, axes X et Y renversés
     * EN: basis: Z axis toward the camera, X and Y axes reversed */
    xInvLength = 1.0f / (MTH_tdxReal)sqrt(xToCamZ * xToCamZ + xHorizontal2);
    stDir.xX = xInvLength * xToCamX;
    stDir.xY = xInvLength * xToCamY;
    stDir.xZ = xInvLength * xToCamZ;
    AGO_Define_OrthogonalVectorsV1Flat(&stDir, &stOrtho1, &stOrtho2);
    stOrtho1.xX = -stOrtho1.xX;
    stOrtho1.xY = -stOrtho1.xY;
    stOrtho1.xZ = -stOrtho1.xZ;
    stOrtho2.xX = -stOrtho2.xX;
    stOrtho2.xY = -stOrtho2.xY;
    stOrtho2.xZ = -stOrtho2.xZ;
    MAT_fn_vInitTransformationAndType(&stFrame, AGO3_C_ulMatrixType, &stOrtho1, &stOrtho2, &stDir, NULL);
    fn_vTurnMatrixX(&stFrame, AGO3_C_xHalfPi - p_stThis->xAngle);

    /* rotation autour de Z : angle signé entre (cible → caméra) et (cible → personnage), à plat
     * EN: rotation around Z: signed angle between (target → camera) and (target → character), flattened */
    if (xHorizontal2 != 0.0f) {
        MTH_tdxReal xCamLength = (MTH_tdxReal)sqrt(xHorizontal2);
        MTH_tdxReal xChar2 = R3_FMA(xToCharX, xToCharX, xToCharY * xToCharY);

        if (xChar2 != 0.0f) {
            MTH_tdxReal xCos, xAngle, xCross;

            xCos = R3_FMA(xToCharX, xToCamX, xToCharY * xToCamY) / ((MTH_tdxReal)sqrt(xChar2) * xCamLength);
            if (!(xCos < AGO3_C_xCosAlmostOne))
                xAngle = 0.0f;
            else if (!(xCos > -AGO3_C_xCosAlmostOne))
                xAngle = AGO3_C_xPi;
            else
                xAngle = (MTH_tdxReal)acos(xCos);
            xCross = -R3_FMS(xToCamX, xToCharY, xToCamY * xToCharX);
            xAngle = xCross >= 0.0f ? xAngle : -xAngle;
            fn_vTurnMatrixZ(&stFrame, -xAngle);
        }
    }

    /* coins : colonnes X et Y du repère × xSize | EN: corners: columns X and Y of the basis × xSize */
    p_stM = &stFrame.stTransformMatrix;
    xSize = p_stThis->xSize;
    stX.xX = p_stM->stCol_0.xX * xSize;
    stY.xX = p_stM->stCol_1.xX * xSize;
    stX.xY = p_stM->stCol_0.xY * xSize;
    stX.xZ = p_stM->stCol_0.xZ * xSize;
    stY.xZ = p_stM->stCol_1.xZ * xSize;
    stY.xY = p_stM->stCol_1.xY * xSize;
    AGO3_fn_vOrientedTargetCorners(p_stThis, &stX, &stY);

    GLI_vSetGlobalAlpha(AGO3_C_xAlphaMax);
    GLI_vDisableDepthTest();
    GLI_vDrawWorldQuadWithUVs(p_stVpt, &p_stThis->a4_stCorners[0].xX, &p_stThis->a4_stCorners[1].xX,
                              &p_stThis->a4_stCorners[2].xX, &p_stThis->a4_stCorners[3].xX, 0.0f, 1.0f, 1.0f, 0.0f,
                              p_stThis->stPart.p_stMaterial);
    GLI_vEnableDepthTest();
}

/* ==== Sprites qui s'effacent après un délai (AGO3_SpriteDurationFade2, AGO3_ScoreDisplay) ==================
 * EN: ==== Sprites that fade out after a delay (AGO3_SpriteDurationFade2, AGO3_ScoreDisplay) ================== */

/* Partie commune aux deux classes (même Process) | EN: Part common to the two classes (same Process) */
typedef struct AGO3_tdstDelayedFade {
    AGO3_tdstObject stPart;
    MTH_tdxReal xSize;                        /* +0x20 X du second vecteur | EN: +0x20 X of the second vector */
    MTH_tdxReal xDelay;                       /* +0x24 Y du second vecteur : durée avant l'effacement
                                               * EN: +0x24 Y of the second vector: duration before the fade-out */
    MTH_tdxReal xFadeDuration;                /* +0x28 Z du second vecteur | EN: +0x28 Z of the second vector */
    MTH_tdxReal xElapsed;                     /* +0x2c 0 */
    MTH_tdxReal xAlpha;                       /* +0x30 255 */
    MTH_tdxReal xFadeElapsed;                 /* +0x34 0 */
} AGO3_tdstDelayedFade;

/* AGO3_SpriteDurationFade2 (72 octets) | EN: AGO3_SpriteDurationFade2 (72 bytes) */
typedef struct AGO3_tdstSpriteDurationFade2 {
    AGO3_tdstDelayedFade stFade;              /* +0x00 */
    MTH3D_tdstVector stStart;                 /* +0x38 point reçu abaissé de la taille : bas du sprite
                                               * EN: +0x38 point received lowered by the size: bottom of the sprite */
    MTH_tdxReal xUnknown44;                   /* +0x44 1 */
} AGO3_tdstSpriteDurationFade2;

/* AGO3_ScoreDisplay (60 octets) : « +10 », « +100 »… flottant au-dessus d'un objet ramassé
 * EN: AGO3_ScoreDisplay (60 bytes): "+10", "+100"… floating above a picked-up object */
typedef struct AGO3_tdstScoreDisplay {
    AGO3_tdstDelayedFade stFade;              /* +0x00 */
    ubiU32 ulValueIndex;                      /* +0x38 rang de la valeur dans la planche (Init)
                                               * EN: +0x38 rank of the value in the sheet (Init) */
} AGO3_tdstScoreDisplay;

/* 0x263e0 0x28df0 Process__24AGO3_SpriteDurationFade2Fv (aussi Process__17AGO3_ScoreDisplayFv) : passé le délai,
 * l'alpha décroît linéairement de 255 à 0 en xFadeDuration secondes
 * EN: Process__24AGO3_SpriteDurationFade2Fv (also Process__17AGO3_ScoreDisplayFv): past the delay,
 * alpha decreases linearly from 255 to 0 in xFadeDuration seconds */
void AGO3_DelayedFade_vProcess(void *p_vThis)
{
    AGO3_tdstDelayedFade *p_stThis = (AGO3_tdstDelayedFade *)p_vThis;

    if (p_stThis->xElapsed > p_stThis->xDelay) {
        MTH_tdxReal xFadeElapsed = p_stThis->xFadeElapsed + AGO_g_xFrameParam;

        p_stThis->xFadeElapsed = xFadeElapsed;
        p_stThis->xAlpha = AGO3_C_xAlphaMax * ((p_stThis->xFadeDuration - xFadeElapsed) / p_stThis->xFadeDuration);
    }
    p_stThis->xElapsed = p_stThis->xElapsed + AGO_g_xFrameParam;
}

/* 0x262f0 Display__24AGO3_SpriteDurationFade2FP27GLD_tdstViewportAttributes_ : sprite tourné vers la caméra autour
 * de l'axe stStart → position (texture animée rafraîchie) ; mort quand l'alpha est épuisé
 * EN: Display__24AGO3_SpriteDurationFade2FP27GLD_tdstViewportAttributes_: sprite turned toward the camera around
 * the stStart → position axis (animated texture refreshed); dead when alpha is exhausted */
void AGO3_SpriteDurationFade2_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstSpriteDurationFade2 *p_stThis = (AGO3_tdstSpriteDurationFade2 *)p_vThis;

    if (!(p_stThis->stFade.xAlpha > 0.0f)) {
        p_stThis->stFade.stPart.bDead = 1;
        return;
    }
    GLI_xRefreshAnimatedTextureIfNeeded(p_stThis->stFade.stPart.p_stMaterial);
    GLI_vDrawWorldSemiLookatSprite(&p_stThis->stStart.xX, &p_stThis->stFade.stPart.stPosition.xX,
                                   p_stThis->stFade.stPart.p_stMaterial, p_stThis->stFade.xSize, p_stVpt, 1.0f, 0,
                                   p_stThis->stFade.xAlpha, p_stThis->stFade.xAlpha);
}

/* Planche des scores (code+0x295ee0) : coin (U, V) de chaque valeur de AGO3_ScoreDisplay (ordre des valeurs de
 * l'Init : -1, 10, 30, 100, 250, 1500, -2, 20, 60, 200, 500, 3000) ; une case fait 1/2 × 1/6 (code+0x295f40)
 * EN: Score sheet (code+0x295ee0): corner (U, V) of each value of AGO3_ScoreDisplay (order of the Init's
 * values: -1, 10, 30, 100, 250, 1500, -2, 20, 60, 200, 500, 3000); a cell is 1/2 × 1/6 (code+0x295f40) */
#define AGO3_C_ulNbScoreValues 12
static const MTH_tdxReal AGO3_a12_a2_xScoreUV[AGO3_C_ulNbScoreValues][2] = {
    { 0.5f, 0.833333373f }, { 0.5f, 0.666666687f }, { 0.5f, 0.5f }, { 0.5f, 0.333333343f },
    { 0.5f, 0.166666672f }, { 0.5f, 0.0f }, { 0.0f, 0.833333373f }, { 0.0f, 0.666666687f },
    { 0.0f, 0.5f }, { 0.0f, 0.333333343f }, { 0.0f, 0.166666672f }, { 0.0f, 0.0f },
};
static const MTH_tdxReal AGO3_a2_xScoreCellSize[2] = { 0.5f, 0.166666672f };
#define AGO3_C_xScoreHeightRatio 0.333333343f /* hauteur = largeur / 3 | EN: height = width / 3 */

/* 0x28d00 Display__17AGO3_ScoreDisplayFP27GLD_tdstViewportAttributes_ : case de la valeur, face à la caméra,
 * avec l'alpha de l'effacement ; mort quand il est épuisé
 * EN: Display__17AGO3_ScoreDisplayFP27GLD_tdstViewportAttributes_: cell of the value, facing the camera,
 * with the fade-out alpha; dead when it is exhausted */
void AGO3_ScoreDisplay_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstScoreDisplay *p_stThis = (AGO3_tdstScoreDisplay *)p_vThis;
    const MTH_tdxReal *p_xUV;
    MTH_tdxReal xWidth;

    if (!(p_stThis->stFade.xAlpha > 0.0f)) {
        p_stThis->stFade.stPart.bDead = 1;
        return;
    }
    GLI_vSetGlobalAlpha(p_stThis->stFade.xAlpha);
    p_xUV = AGO3_a12_a2_xScoreUV[p_stThis->ulValueIndex];
    xWidth = p_stThis->stFade.xSize;
    GLI_vDrawWorldSpriteWithUVs(&p_stThis->stFade.stPart.stPosition.xX, p_stThis->stFade.stPart.p_stMaterial, xWidth,
                                AGO3_C_xScoreHeightRatio * xWidth, p_xUV[0], p_xUV[1],
                                AGO3_a2_xScoreCellSize[0] + p_xUV[0], AGO3_a2_xScoreCellSize[1] + p_xUV[1], p_stVpt,
                                AGO3_C_ulSpriteFlags);
}

/* ==== AGO3_SpriteZoom : sprite dont la taille passe de 1 à Z fois X en Y secondes =========================
 * EN: ==== AGO3_SpriteZoom: sprite whose size goes from 1 to Z times X in Y seconds =========================== */

typedef struct AGO3_tdstSpriteZoom {
    AGO3_tdstObject stPart;
    MTH_tdxReal xBaseSize;                    /* +0x20 X du second vecteur | EN: +0x20 X of the second vector */
    MTH_tdxReal xDuration;                    /* +0x24 Y */
    MTH_tdxReal xEndScale;                    /* +0x28 Z : facteur atteint à la fin
                                               * EN: +0x28 Z: factor reached at the end */
    MTH_tdxReal xElapsed;                     /* +0x2c 0 */
    MTH_tdxReal xScale;                       /* +0x30 1 */
    MTH_tdxReal xSize;                        /* +0x34 X du second vecteur, puis xBaseSize × xScale
                                               * EN: +0x34 X of the second vector, then xBaseSize × xScale */
} AGO3_tdstSpriteZoom;

/* 0x2c540 Process__15AGO3_SpriteZoomFv : facteur interpolé de 1 à xEndScale selon le temps écoulé (rien à la
 * première trame, temps nul) ; mort une fois la durée atteinte
 * EN: Process__15AGO3_SpriteZoomFv: factor interpolated from 1 to xEndScale according to elapsed time (nothing at
 * the first frame, zero time); dead once the duration is reached */
void AGO3_SpriteZoom_vProcess(void *p_vThis)
{
    AGO3_tdstSpriteZoom *p_stThis = (AGO3_tdstSpriteZoom *)p_vThis;
    MTH_tdxReal xElapsed = p_stThis->xElapsed;

    if (0.0f != xElapsed) {
        MTH_tdxReal xEndScale = p_stThis->xEndScale;

        if (!(xEndScale < 1.0f))
            p_stThis->xScale = R3_FMA(xEndScale - 1.0f, xElapsed / p_stThis->xDuration, 1.0f);
        else
            p_stThis->xScale = -R3_FMS(1.0f - xEndScale, xElapsed / p_stThis->xDuration, 1.0f);
        p_stThis->xSize = p_stThis->xBaseSize * p_stThis->xScale;
        if (p_stThis->xElapsed > p_stThis->xDuration) {
            p_stThis->xElapsed = p_stThis->xDuration;
            p_stThis->stPart.bDead = 1;
        }
    }
    p_stThis->xElapsed = p_stThis->xElapsed + AGO_g_xFrameParam;
}

/* 0x2c490 Display__15AGO3_SpriteZoomFP27GLD_tdstViewportAttributes_ : sprite opaque de taille xSize
 * EN: Display__15AGO3_SpriteZoomFP27GLD_tdstViewportAttributes_: opaque sprite of size xSize */
void AGO3_SpriteZoom_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstSpriteZoom *p_stThis = (AGO3_tdstSpriteZoom *)p_vThis;

    GLI_vSetGlobalAlpha(AGO3_C_xAlphaMax);
    GLI_vDrawWorldSprite(&p_stThis->stPart.stPosition.xX, p_stThis->stPart.p_stMaterial, p_stThis->xSize,
                         p_stThis->xSize, p_stVpt, AGO3_C_ulSpriteFlags);
}

/* ==== AGO3_SpriteDurationFade : apparition, maintien, puis effacement =====================================
 * EN: ==== AGO3_SpriteDurationFade: fade-in, hold, then fade-out ============================================== */

typedef struct AGO3_tdstSpriteDurationFade {
    AGO3_tdstObject stPart;
    MTH_tdxReal xSize;                        /* +0x20 X du second vecteur | EN: +0x20 X of the second vector */
    MTH_tdxReal xEndTime;                     /* +0x24 Y du second vecteur + durée : début de l'effacement
                                               * EN: +0x24 Y of the second vector + duration: start of the fade-out */
    MTH_tdxReal xDuration;                    /* +0x28 taille reçue : durée de l'apparition
                                               * EN: +0x28 size received: duration of the fade-in */
    MTH_tdxReal xFadeDuration;                /* +0x2c Z du second vecteur | EN: +0x2c Z of the second vector */
    MTH_tdxReal xElapsed;                     /* +0x30 0 */
    MTH_tdxReal xAlpha;                       /* +0x34 255 */
    ubiU8 aUnknown38[0x3c - 0x38];
    MTH_tdxReal xFadeElapsed;                 /* +0x3c 0 */
    MTH_tdxReal xAlphaPerSecond;              /* +0x40 255 / durée (non posé si la durée est nulle)
                                               * EN: +0x40 255 / duration (not set if the duration is zero) */
    MTH_tdxReal xFadePerSecond;               /* +0x44 255 / xFadeDuration (non posé si nulle)
                                               * EN: +0x44 255 / xFadeDuration (not set if zero) */
} AGO3_tdstSpriteDurationFade;

/* 0x2c7b0 Process__23AGO3_SpriteDurationFadeFv : alpha croissant pendant xDuration, 255 jusqu'à xEndTime, puis
 * décroissant (négatif une fois xFadeDuration écoulée : Display tue alors l'objet)
 * EN: Process__23AGO3_SpriteDurationFadeFv: alpha increasing during xDuration, 255 until xEndTime, then
 * decreasing (negative once xFadeDuration has elapsed: Display then kills the object) */
void AGO3_SpriteDurationFade_vProcess(void *p_vThis)
{
    AGO3_tdstSpriteDurationFade *p_stThis = (AGO3_tdstSpriteDurationFade *)p_vThis;
    MTH_tdxReal xElapsed = p_stThis->xElapsed;

    if (xElapsed < p_stThis->xDuration) {
        p_stThis->xAlpha = xElapsed * p_stThis->xAlphaPerSecond;
    } else if (xElapsed > p_stThis->xEndTime) {
        MTH_tdxReal xFadeElapsed = p_stThis->xFadeElapsed + AGO_g_xFrameParam;

        p_stThis->xFadeElapsed = xFadeElapsed;
        p_stThis->xAlpha = p_stThis->xFadePerSecond * (p_stThis->xFadeDuration - xFadeElapsed);
    } else {
        p_stThis->xAlpha = AGO3_C_xAlphaMax;
    }
    p_stThis->xElapsed = p_stThis->xElapsed + AGO_g_xFrameParam;
}

/* 0x2c6e0 Display__23AGO3_SpriteDurationFadeFP27GLD_tdstViewportAttributes_ : sprite de taille xSize avec l'alpha
 * courant ; mort quand il est épuisé
 * EN: Display__23AGO3_SpriteDurationFadeFP27GLD_tdstViewportAttributes_: sprite of size xSize with the current
 * alpha; dead when it is exhausted */
void AGO3_SpriteDurationFade_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstSpriteDurationFade *p_stThis = (AGO3_tdstSpriteDurationFade *)p_vThis;

    if (!(p_stThis->xAlpha > 0.0f)) {
        p_stThis->stPart.bDead = 1;
        return;
    }
    GLI_vSetGlobalAlpha(p_stThis->xAlpha);
    GLI_vDrawWorldSprite(&p_stThis->stPart.stPosition.xX, p_stThis->stPart.p_stMaterial, p_stThis->xSize,
                         p_stThis->xSize, p_stVpt, AGO3_C_ulSpriteFlags);
}

/* ==== AGO3_Transition : message de chargement entre deux niveaux ========================================
 * EN: ==== AGO3_Transition: loading message between two levels ================================================ */

typedef struct AGO3_tdstTransition {
    AGO3_tdstObject stPart;
    MTH_tdxReal xFadeLength;                  /* +0x20 1 à la création ; AGO_g_a2_xIconUV1[0] s'il est imposé :
                                                 longueur du fondu (particule 262) au premier Process
                                                 EN: +0x20 1 at creation; AGO_g_a2_xIconUV1[0] if it is imposed:
                                                 length of the fade (particle 262) at the first Process */
    MTH_tdxReal xMessageDelay;                /* +0x24 2 à la création : le message apparaît ensuite
                                               * EN: +0x24 2 at creation: the message appears afterwards */
    MTH_tdxReal xElapsed;                     /* +0x28 */
    MTH_tdxReal xDotTimer;                    /* +0x2c un point de suspension de plus toutes les 1/3 s
                                               * EN: +0x2c one more ellipsis dot every 1/3 s */
    MTH_tdxReal xMessageX, xMessageY;         /* +0x30 (ago3_v11.c) */
    MTH_tdxReal xDotsX, xDotsY;               /* +0x38 */
    char szMessage[0x5c - 0x40];              /* +0x40 « \z306:<texte> » | EN: +0x40 "\z306:<text>" */
    char szDots[0x68 - 0x5c];                 /* +0x5c « \z306: » suivi de 0 à ulNbDots points
                                               * EN: +0x5c "\z306:" followed by 0 to ulNbDots dots */
    ubiU32 ulNbDots;                          /* +0x68 longueur de AGO3_g_szTransitionDots (« ... »)
                                               * EN: +0x68 length of AGO3_g_szTransitionDots ("...") */
    ubiU32 ulDotCount;                        /* +0x6c points affichés | EN: +0x6c dots displayed */
} AGO3_tdstTransition;
R3_CHECK_OFFSET(AGO3_tdstTransition, szDots, 0x5c);
R3_CHECK_OFFSET(AGO3_tdstTransition, ulDotCount, 0x6c);

#define AGO3_C_ulParticleCompleteFade 262     /* AGO_vAddParticle : GLI_vDoCompleteFade
                                               * EN: AGO_vAddParticle: GLI_vDoCompleteFade */
#define AGO3_C_xDotPeriod 0.333333343f
#define AGO3_C_ulDotsStyleLength 6            /* longueur de « \z306: » | EN: length of "\z306:" */

/* 0x25340 Process__15AGO3_TransitionFv : au premier Process (temps nul), fondu complet de l'écran ; une fois le
 * délai du message écoulé, les points de suspension s'allongent d'un point toutes les 1/3 s, en boucle
 * EN: Process__15AGO3_TransitionFv: at the first Process (zero time), complete screen fade; once the
 * message delay has elapsed, the ellipsis grows by one dot every 1/3 s, looping */
void AGO3_Transition_vProcess(void *p_vThis)
{
    AGO3_tdstTransition *p_stThis = (AGO3_tdstTransition *)p_vThis;
    MTH_tdxReal xElapsed, xTimer;

    if (0.0f == p_stThis->xElapsed) {
        MTH3D_tdstVector stFadeIn, stColor;

        /* seul X du premier vecteur est lu pour le type 262 ; l'original laisse Y et Z indéfinis
         * EN: only X of the first vector is read for type 262; the original leaves Y and Z undefined */
        stFadeIn.xX = 1.0f;
        stFadeIn.xY = 0.0f;
        stFadeIn.xZ = 0.0f;
        stColor.xX = 0.0f;
        stColor.xY = 0.0f;
        stColor.xZ = 0.0f;
        AGO_vAddParticle(AGO3_C_ulParticleCompleteFade, &stFadeIn, &stColor, NULL, p_stThis->xFadeLength);
    }
    xElapsed = p_stThis->xElapsed + AGO_g_xFrameParam;
    p_stThis->xElapsed = xElapsed;
    if (xElapsed < p_stThis->xMessageDelay)
        return;
    xTimer = p_stThis->xDotTimer + AGO_g_xFrameParam;
    p_stThis->xDotTimer = xTimer;
    if (!(xTimer > AGO3_C_xDotPeriod))
        return;
    p_stThis->xDotTimer = p_stThis->xDotTimer - AGO3_C_xDotPeriod;
    p_stThis->ulDotCount = p_stThis->ulDotCount + 1;
    if (p_stThis->ulDotCount > p_stThis->ulNbDots)
        p_stThis->ulDotCount = 0;
    if (p_stThis->ulDotCount != 0)
        sprintf(p_stThis->szDots, "\\z306:%s", AGO3_g_szTransitionDots);
    p_stThis->szDots[AGO3_C_ulDotsStyleLength + p_stThis->ulDotCount] = '\0';
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
char AGO3_g_szTransitionDots[4] = {46, 46, 46, 0};   /* données+0xb000 */
#endif /* R3_NATIVE */
