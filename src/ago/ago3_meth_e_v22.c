/*
 * ago3_meth_e_v22.c — AGO3, vague 22 (lot e) : méthodes Process / Display / DesInit des classes C++
 * AGO3_LinkChainComputing, AGO3_Chain, AGO3_CustomRipple, AGO3_CanRipple, AGO3_HurricaneUpper, AGO3_ScrollMatUV et
 * AGO3_Snowboard_SnowEffect (avec les trois générateurs de particules de la neige), appelées par leur table
 * (AGO3_vProcessAll, AGO3_vDisplayAll, destruction ; src/ago/ago2.c).
 *
 * Les structures sont des vues locales des objets (disposition Mac 32 bits en commentaire), recopiées des Init
 * (ago3_init_a_v13.c, ago3_init_b_v13.c, ago.h) et complétées des champs lus ici.
 *
 * EN: ago3_meth_e_v22.c — AGO3, wave 22 (batch e): Process / Display / DesInit methods of the C++ classes
 * AGO3_LinkChainComputing, AGO3_Chain, AGO3_CustomRipple, AGO3_CanRipple, AGO3_HurricaneUpper, AGO3_ScrollMatUV
 * and AGO3_Snowboard_SnowEffect (with the three snow particle generators), called through their table
 * (AGO3_vProcessAll, AGO3_vDisplayAll, destruction; src/ago/ago2.c).
 *
 * The structures are local views of the objects (Mac 32-bit layout in comments), copied from the Inits
 * (ago3_init_a_v13.c, ago3_init_b_v13.c, ago.h) and completed with the fields read here.
 */
#include "ago.h"
#include "../platform/r3_port.h"

extern MTH_tdxReal AGO_g_xFrameParam;
extern MTH3D_tdstVector GLI_g_stSpriteGenUp;
extern MTH3D_tdstVector GLI_g_stSpriteGenSide;
extern MTH_tdxReal AGO3_g_xSnowAirAlpha;

/* ---- fonctions d'autres modules (src/gli, src/mat) ----
 * EN: ---- functions of other modules (src/gli, src/mat) ---- */
ubiU8 GLI_vDrawWorldOrthoPlanarSprite(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY,
                                      GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam,
                                      MTH3D_tdstVector *p_stAxis1, MTH3D_tdstVector *p_stAxis2);
void GLI_vDrawWorldOrthoPlanarOrientedSprite(MTH3D_tdstVector *p_stPos, struct GLI_tdstMaterial_ *p_stMaterial,
                                             float xSizeX, float xSizeY, GLD_tdstViewportAttributes *p_stVpt,
                                             MTH3D_tdstVector *p_stAxis1, MTH3D_tdstVector *p_stAxis2, float xAngle);
ubiU8 GLI_vDrawWorldSpriteWithUVsOrientedOpt(MTH3D_tdstVector *p_stPoint, void *p_vMaterial, float fSizeX,
                                             float fSizeY, float xU0, float xV0, float xU1, float xV1,
                                             GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam, float xAngle);
void GLI_vDrawWorldSemiLookatSpriteWithUVs(float *p_xP1, float *p_xP2, void *p_vMaterial, float xSizeX,
                                           GLD_tdstViewportAttributes *p_stVpt, float xU1, float xV1, float xU2,
                                           float xV2);
/* Le nom décoré annonce neuf réels, mais l'appelant d'origine passe huit réels puis le matériau dans le
 * 14e mot de paramètres, là où l'appelée le lit : huit réels.
 * EN: The mangled name announces nine floats, but the original caller passes eight floats then the material in the
 * 14th parameter word, where the callee reads it: eight floats. */
void GLI_vDrawWorldQuadWithUVsAndAlpha(GLD_tdstViewportAttributes *p_stVpt, float *p_xA, float *p_xB, float *p_xC,
                                       float *p_xD, float xU0, float xV0, float xU1, float xV1, float xAlphaA,
                                       float xAlphaB, float xAlphaC, float xAlphaD, void *p_vMaterial);
void GLI_v_CalculateVectorsFor3DRain(MAT_tdstTransformation *p_stMatrix, float *p_xDirection, float xSizeX,
                                     float xSizeY, float xUnused);
MTH_tdxReal GLI_xSetMaterialTextureDecalage(struct GLI_tdstMaterial_ *p_stMat, ubiS32 lStage, ubiS32 lApply,
                                            MTH_tdxReal xU, MTH_tdxReal xV);

/* Réels de la table code+0x296304 | EN: Floats of the table code+0x296304 */
#define AGO3_C_xRandMax 32767.0f
#define AGO3_C_xAlphaMax 255.0f
#define AGO3_C_xTwoPi 6.2831854820251465f

/* Vue du début de GLI_tdstCamera (src/gli/gli.h) : matrice en +0x04
 * EN: View of the start of GLI_tdstCamera (src/gli/gli.h): matrix at +0x04 */
typedef struct AGO3_tdstCameraView {
    ubiS32 lCameraMode;                       /* +0x00 */
    MAT_tdstTransformation stMatrix;          /* +0x04 */
} AGO3_tdstCameraView;

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature (copie d'ago3_init_a_v13.c).
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation (copy of ago3_init_a_v13.c). */
static ubiU32 AGO3_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* xScale × rand() / 32767 (produit puis quotient en simple précision, comme l'original)
 * EN: xScale × rand() / 32767 (product then quotient in single precision, like the original) */
static MTH_tdxReal AGO3_fn_xRandScaled(MTH_tdxReal xScale)
{
    return (xScale * (MTH_tdxReal)rand()) / AGO3_C_xRandMax;
}

/* ==== AGO3_LinkChainComputing ============================================================================ */

#define AGO3_C_ulLinkChainNbPoints 100
#define AGO3_C_ulLinkChainNbPoints2 50
#define AGO3_C_xLinkChainWidth 0.3f           /* largeur du ruban de la chaîne | EN: width of the chain ribbon */
#define AGO3_C_xLinkChainHalf 0.5f

typedef struct AGO3_tdstLinkChain {
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH3D_tdstVector a2_stEnds[2];            /* +0x20 */
    ubiU32 bInitThisFrame;                    /* +0x38 1 à chaque Init, 0 après chaque Process
                                               * EN: +0x38 1 at each Init, 0 after each Process */
    ubiU32 bInitLastFrame;                    /* +0x3c copie de bInitThisFrame faite par Process
                                               * EN: +0x3c copy of bInitThisFrame made by Process */
    ubiU32 bCustom;                           /* +0x40 */
    void *p_vMaterial2;                       /* +0x44 matériau du ruban (AGO_g_p_vCustomIconMaterial)
                                               * EN: +0x44 ribbon material (AGO_g_p_vCustomIconMaterial) */
    MTH3D_tdstVector a_stPoints[AGO3_C_ulLinkChainNbPoints];   /* +0x48 */
    MTH3D_tdstVector a_stPoints2[AGO3_C_ulLinkChainNbPoints2]; /* +0x4f8 tracé ondulé, dessiné en ruban
                                                                * EN: +0x4f8 wavy path, drawn as a ribbon */
    ubiU32 ulNbLinks;                         /* +0x750 */
    ubiU32 ulNbPoints2;                       /* +0x754 */
    MTH_tdxReal xCustomU1;                    /* +0x758 période du compte à rebours xCustomU1Timer
                                               * EN: +0x758 period of the countdown xCustomU1Timer */
    MTH_tdxReal xCustomU1Timer;               /* +0x75c compte à rebours, relancé de xCustomU1 sous 0
                                               * EN: +0x75c countdown, restarted from xCustomU1 below 0 */
    ubiU32 bCustomU1;                         /* +0x760 */
} AGO3_tdstLinkChain;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstLinkChain, a_stPoints2, 0x4f8);
R3_CHECK_OFFSET(AGO3_tdstLinkChain, ulNbPoints2, 0x754);
R3_CHECK_OFFSET(AGO3_tdstLinkChain, bCustomU1, 0x760);
#endif

/* 0x24890 Process__23AGO3_LinkChainComputingFv : note si l'objet a reçu un Init cette trame, fait tourner le
 * compte à rebours xCustomU1Timer (relancé de xCustomU1 quand il passe sous 0)
 * EN: Process__23AGO3_LinkChainComputingFv: notes whether the object received an Init this frame, runs the
 * countdown xCustomU1Timer (restarted from xCustomU1 when it goes below 0) */
void AGO3_LinkChainComputing_vProcess(void *p_vThis)
{
    AGO3_tdstLinkChain *p_stThis = (AGO3_tdstLinkChain *)p_vThis;
    MTH_tdxReal xValue;

    p_stThis->bInitLastFrame = p_stThis->bInitThisFrame;
    if (p_stThis->bCustomU1 != 0) {
        xValue = p_stThis->xCustomU1Timer - AGO_g_xFrameParam;
        p_stThis->xCustomU1Timer = xValue;
        if (xValue < 0.0f)
            p_stThis->xCustomU1Timer = p_stThis->xCustomU1Timer + p_stThis->xCustomU1;
    }
    p_stThis->bInitThisFrame = 0;
}

/* 0x24520 Display__23AGO3_LinkChainComputingFP27GLD_tdstViewportAttributes_ : tracé ondulé dessiné en ruban
 * face à la caméra (un seul segment : sprite semi-orienté) ; un segment sur deux, impair, donne un quad, et le
 * quad qui relie au segment impair précédent est ajouté. Rien si l'objet n'a reçu d'Init ni cette trame ni la
 * précédente.
 * EN: Display__23AGO3_LinkChainComputingFP27GLD_tdstViewportAttributes_: wavy path drawn as a ribbon
 * facing the camera (a single segment: semi-oriented sprite); every other segment, the odd one, gives a quad, and
 * the quad linking to the previous odd segment is added. Nothing if the object received an Init neither this
 * frame nor the previous one. */
void AGO3_LinkChainComputing_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstLinkChain *p_stThis = (AGO3_tdstLinkChain *)p_vThis;
    MAT_tdstTransformation stInvCamera;
    MTH3D_tdstVector stPrev, stCur, stDelta;
    MTH3D_tdstVector stLowA, stLowB, stHighB, stHighA; /* coins des quads (hauts gardés d'un quad à l'autre)
                                                        * EN: quad corners (top ones kept from one quad to the next) */
    MTH_tdxReal xLength, xAX, xAY, xAZ, xBX, xBY, xBZ, xUpX, xUpY, xUpZ;
    ubiU32 i, ulLink = 0;                     /* 0 : aucun quad avant ; 1 : relier au précédent ; 2 : dernier
                                               * EN: 0: no quad before; 1: link to the previous one; 2: last */

    stHighA.xX = stHighA.xY = stHighA.xZ = 0.0f;
    stHighB = stHighA;
    if (p_stThis->bInitLastFrame == 0 && p_stThis->bInitThisFrame == 0)
        return;
    if (p_stThis->ulNbPoints2 == 0 || p_stThis->ulNbLinks == 0)
        return;
    MAT_fn_vInvert(&stInvCamera, &((AGO3_tdstCameraView *)p_stVpt->p_vSpecificToXD->p_stCam)->stMatrix);

    stPrev = p_stThis->a_stPoints2[0];
    /* sic : i va jusqu'à ulNbPoints2 compris (un point de plus que le tracé)
     * EN: sic: i goes up to ulNbPoints2 included (one point more than the path) */
    for (i = 1; i <= p_stThis->ulNbPoints2; i++) {
        stCur = p_stThis->a_stPoints2[i];
        if (p_stThis->ulNbPoints2 == 1) {
            GLI_vDrawWorldSemiLookatSpriteWithUVs(&stPrev.xX, &stCur.xX, p_stThis->p_vMaterial2,
                                                  AGO3_C_xLinkChainWidth, p_stVpt, 0.0f, 0.0f, 1.0f, 1.0f);
            return;
        }
        stDelta.xX = stCur.xX - stPrev.xX;
        stDelta.xY = stCur.xY - stPrev.xY;
        stDelta.xZ = stCur.xZ - stPrev.xZ;
        if (0.0f == stDelta.xX && 0.0f == stDelta.xY && 0.0f == stDelta.xZ)
            continue;                         /* point répété : stPrev gardé | EN: repeated point: stPrev kept */

        xLength = (MTH_tdxReal)sqrt(stDelta.xZ * stDelta.xZ + (stDelta.xX * stDelta.xX + stDelta.xY * stDelta.xY));
        xBX = R3_FMA(AGO3_C_xLinkChainHalf, stDelta.xX, stPrev.xX); /* milieu du segment | EN: middle of the segment */
        xBY = R3_FMA(AGO3_C_xLinkChainHalf, stDelta.xY, stPrev.xY);
        xBZ = R3_FMA(AGO3_C_xLinkChainHalf, stDelta.xZ, stPrev.xZ);
        GLI_v_CalculateVectorsFor3DRain(&stInvCamera, &stDelta.xX, AGO3_C_xLinkChainWidth,
                                        AGO3_C_xLinkChainHalf * xLength, stDelta.xZ);
        xUpX = GLI_g_stSpriteGenUp.xX;
        xUpY = GLI_g_stSpriteGenUp.xY;
        xUpZ = GLI_g_stSpriteGenUp.xZ;
        if ((i & 1) != 0) {
            xAX = xBX - GLI_g_stSpriteGenSide.xX;
            xAY = xBY - GLI_g_stSpriteGenSide.xY;
            xAZ = xBZ - GLI_g_stSpriteGenSide.xZ;
            xBX = xBX + GLI_g_stSpriteGenSide.xX;
            xBY = xBY + GLI_g_stSpriteGenSide.xY;
            xBZ = xBZ + GLI_g_stSpriteGenSide.xZ;
            stLowA.xX = xAX - xUpX;
            stLowA.xY = xAY - xUpY;
            stLowA.xZ = xAZ - xUpZ;
            stLowB.xX = xBX - xUpX;
            stLowB.xY = xBY - xUpY;
            stLowB.xZ = xBZ - xUpZ;
            if (ulLink == 1)
                GLI_vDrawWorldQuadWithUVsAndAlpha(p_stVpt, &stHighA.xX, &stHighB.xX, &stLowB.xX, &stLowA.xX, 0.0f,
                                                  0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, p_stThis->p_vMaterial2);
            stHighB.xX = xUpX + xBX;
            stHighB.xY = xUpY + xBY;
            stHighB.xZ = xUpZ + xBZ;
            stHighA.xX = xUpX + xAX;
            stHighA.xY = xUpY + xAY;
            stHighA.xZ = xUpZ + xAZ;
            ulLink = (p_stThis->ulNbPoints2 == i) + 1;
            GLI_vDrawWorldQuadWithUVsAndAlpha(p_stVpt, &stLowA.xX, &stLowB.xX, &stHighB.xX, &stHighA.xX, 0.0f, 0.0f,
                                              1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, p_stThis->p_vMaterial2);
        }
        stPrev = stCur;
    }
}

/* ==== AGO3_Chain ========================================================================================== */

typedef struct AGO3_tdstChain {
    AGO3_tdstObject stPart;
    MTH3D_tdstVector stMiddle;                /* +0x20 */
    MTH3D_tdstVector stNormal;                /* +0x2c */
    MTH3D_tdstVector stPrevNormal;            /* +0x38 */
    MTH3D_tdstVector stDirection;             /* +0x44 */
    MTH3D_tdstVector stPrevDirection;         /* +0x50 */
    MTH_tdxReal xHalfLength;                  /* +0x5c */
    MTH_tdxReal xHalfLength2;                 /* +0x60 */
    MTH_tdxReal xSize;                        /* +0x64 non nul : second sprite vers le point précédent
                                               * EN: +0x64 non-zero: second sprite toward the previous point */
    MTH_tdxReal xWidth;                       /* +0x68 */
} AGO3_tdstChain;
R3_CHECK_OFFSET(AGO3_tdstChain, xWidth, 0x68);

#define AGO3_C_ulOrthoPlanarFlags 0

/* 0x2bc30 Display__10AGO3_ChainFP27GLD_tdstViewportAttributes_ : maillon en sprite plat au milieu des deux
 * points, et second sprite depuis le point de l'objet si xSize est non nul
 * EN: Display__10AGO3_ChainFP27GLD_tdstViewportAttributes_: link as a flat sprite in the middle of the two
 * points, and second sprite from the object's point if xSize is non-zero */
void AGO3_Chain_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstChain *p_stThis = (AGO3_tdstChain *)p_vThis;

    GLI_vSetGlobalAlpha(AGO3_C_xAlphaMax);
    GLI_vDrawWorldOrthoPlanarSprite(&p_stThis->stMiddle.xX, p_stThis->stPart.p_stMaterial, p_stThis->xWidth,
                                    p_stThis->xHalfLength, p_stVpt, AGO3_C_ulOrthoPlanarFlags, &p_stThis->stNormal,
                                    &p_stThis->stDirection);
    if (0.0f != p_stThis->xSize)
        GLI_vDrawWorldOrthoPlanarSprite(&p_stThis->stPart.stPosition.xX, p_stThis->stPart.p_stMaterial,
                                        p_stThis->xWidth, p_stThis->xHalfLength2, p_stVpt, AGO3_C_ulOrthoPlanarFlags,
                                        &p_stThis->stPrevNormal, &p_stThis->stPrevDirection);
}

/* ==== AGO3_CustomRipple =================================================================================== */

#define AGO3_C_ulCustomRippleMaxRings 64
#define AGO3_C_ulRingStateGrowing 0           /* anneau en cours | EN: current ring */
#define AGO3_C_ulRingStateLast 1              /* anneau du cycle précédent, fondu de sortie (CanRipple)
                                               * EN: ring of the previous cycle, fading out (CanRipple) */
#define AGO3_C_ulRingStateOff 2               /* anneau éteint | EN: ring off */

typedef struct AGO3_tdstCustomRippleRing {
    MTH_tdxReal xSize;                        /* +0x00 */
    MTH_tdxReal xAlpha;                       /* +0x04 */
    MTH_tdxReal xDistance;                    /* +0x08 le long de l'axe | EN: +0x08 along the axis */
    MTH3D_tdstVector stPosition;              /* +0x0c */
    ubiU32 ulState;                           /* +0x18 */
} AGO3_tdstCustomRippleRing;

typedef struct AGO3_tdstCustomRipple {
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH_tdxReal xSizeScale;                   /* +0x20 0,4 ; V1 imposée | EN: +0x20 0.4; V1 imposed */
    MTH_tdxReal xCycleTime;                   /* +0x24 temps dans le cycle | EN: +0x24 time within the cycle */
    MTH_tdxReal xModeTime;                    /* +0x28 temps depuis le passage en mode 0 (copie de xCycleTime)
                                               * EN: +0x28 time since switching to mode 0 (copy of xCycleTime) */
    MTH_tdxReal xLifeTime;                    /* +0x2c temps total | EN: +0x2c total time */
    AGO3_tdstCustomRippleRing a64_stRings[AGO3_C_ulCustomRippleMaxRings]; /* +0x30 */
    ubiU32 ulFirstRing;                       /* +0x730 */
    MTH3D_tdstVector stAxis;                  /* +0x734 */
    MTH3D_tdstVector stOrtho1;                /* +0x740 */
    MTH3D_tdstVector stOrtho2;                /* +0x74c */
    ubiU32 ulMode;                            /* +0x758 0 : extinction (plus de nouvel anneau) ; 1 : continu
                                               * EN: +0x758 0: dying out (no more new rings); 1: continuous */
    ubiU32 ulNbRings;                         /* +0x75c */
    MTH_tdxReal xLength;                      /* +0x760 */
    ubiU32 bActive;                           /* +0x764 */
    MTH_tdxReal xSpacing;                     /* +0x768 distance entre anneaux | EN: +0x768 distance between rings */
    MTH_tdxReal xSizeGrowth;                  /* +0x76c */
    MTH_tdxReal xSizeStep;                    /* +0x770 croissance de taille d'un anneau au suivant
                                               * EN: +0x770 size growth from one ring to the next */
    MTH_tdxReal xCycleDuration;               /* +0x774 */
    MTH_tdxReal xFadeOutStart;                /* +0x778 longueur - xFadeLength | EN: +0x778 length - xFadeLength */
    MTH_tdxReal xFadeLength;                  /* +0x77c distance de fondu à chaque bout
                                               * EN: +0x77c fade distance at each end */
    MTH_tdxReal xInvFadeLength;               /* +0x780 */
    MTH_tdxReal xLifeDuration;                /* +0x784 0 : sans fin | EN: +0x784 0: endless */
    MTH_tdxReal xLastCycleTime;               /* +0x788 plus de nouveau cycle au-delà
                                               * EN: +0x788 no more new cycles beyond */
    ubiU32 ulFlags;                           /* +0x78c */
} AGO3_tdstCustomRipple;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstCustomRipple, ulFirstRing, 0x730);
R3_CHECK_OFFSET(AGO3_tdstCustomRipple, ulMode, 0x758);
R3_CHECK_OFFSET(AGO3_tdstCustomRipple, xLastCycleTime, 0x788);
_Static_assert(sizeof(AGO3_tdstCustomRipple) == 1936, "AGO3_tdstCustomRipple");
#endif

/* Alpha d'un anneau d'après sa distance : fondu d'entrée sur xFadeLength, de sortie après xFadeOutStart
 * EN: Alpha of a ring according to its distance: fade-in over xFadeLength, fade-out after xFadeOutStart */
static MTH_tdxReal AGO3_fn_xCustomRippleAlpha(AGO3_tdstCustomRipple *p_stThis, MTH_tdxReal xDistance)
{
    if (xDistance < p_stThis->xFadeLength)
        return (AGO3_C_xAlphaMax * xDistance) / p_stThis->xFadeLength;
    if (xDistance > p_stThis->xFadeOutStart)
        return AGO3_C_xAlphaMax -
               (AGO3_C_xAlphaMax * (xDistance - p_stThis->xFadeOutStart)) / p_stThis->xFadeLength;
    return AGO3_C_xAlphaMax;
}

/* Anneau posé à xDistance le long de l'axe | EN: Ring placed at xDistance along the axis */
static void AGO3_fn_vCustomRippleRingAt(AGO3_tdstCustomRipple *p_stThis, AGO3_tdstCustomRippleRing *p_stRing,
                                        MTH_tdxReal xDistance)
{
    p_stRing->xDistance = xDistance;
    p_stRing->stPosition.xX = R3_FMA(p_stThis->stAxis.xX, xDistance, p_stThis->stPart.stPosition.xX);
    p_stRing->stPosition.xY = R3_FMA(p_stThis->stAxis.xY, xDistance, p_stThis->stPart.stPosition.xY);
    p_stRing->stPosition.xZ = R3_FMA(p_stThis->stAxis.xZ, xDistance, p_stThis->stPart.stPosition.xZ);
}

/* 0x25a00 Display__17AGO3_CustomRippleFP27GLD_tdstViewportAttributes_ : anneaux en sprites plats (plan des
 * orthogonaux de l'axe), du premier à la suite circulaire
 * EN: Display__17AGO3_CustomRippleFP27GLD_tdstViewportAttributes_: rings as flat sprites (plane of the
 * axis orthogonals), from the first on in circular order */
void AGO3_CustomRipple_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstCustomRipple *p_stThis = (AGO3_tdstCustomRipple *)p_vThis;
    AGO3_tdstCustomRippleRing *p_stRing;
    ubiU32 ulRing = p_stThis->ulFirstRing, i;

    for (i = 0; i < p_stThis->ulNbRings; i++) {
        p_stRing = &p_stThis->a64_stRings[ulRing];
        GLI_vSetGlobalAlpha(p_stRing->xAlpha);
        GLI_vDrawWorldOrthoPlanarSprite(&p_stRing->stPosition.xX, p_stThis->stPart.p_stMaterial, p_stRing->xSize,
                                        p_stRing->xSize, p_stVpt, AGO3_C_ulOrthoPlanarFlags, &p_stThis->stOrtho1,
                                        &p_stThis->stOrtho2);
        ulRing++;
        if (ulRing == p_stThis->ulNbRings)
            ulRing = 0;
    }
}

/* 0x25af0 Process__17AGO3_CustomRippleFv : avance les anneaux le long de l'axe ; à chaque fin de cycle, un
 * nouvel anneau entre en tête (mode 1) ou s'éteint (mode 0 : l'objet meurt quand tous sont passés) ; durée de vie
 * limitée par xLifeDuration si elle est non nulle
 * EN: Process__17AGO3_CustomRippleFv: advances the rings along the axis; at each end of cycle, a
 * new ring enters at the head (mode 1) or goes out (mode 0: the object dies when all have passed); lifetime
 * limited by xLifeDuration if it is non-zero */
void AGO3_CustomRipple_vProcess(void *p_vThis)
{
    AGO3_tdstCustomRipple *p_stThis = (AGO3_tdstCustomRipple *)p_vThis;
    AGO3_tdstCustomRippleRing *p_stRing;
    MTH_tdxReal xTime, xRatio, xDistance, xSize, xValue;
    ubiU32 bNewCycle, ulRing, i, ulDone;
    ubiS32 lFirst;

    xTime = p_stThis->xCycleTime + AGO_g_xFrameParam;
    p_stThis->xCycleTime = xTime;
    p_stThis->xLifeTime = p_stThis->xLifeTime + AGO_g_xFrameParam;
    bNewCycle = !(xTime < p_stThis->xCycleDuration);
    if (0.0f != p_stThis->xLifeDuration) {
        if (p_stThis->xLifeTime > p_stThis->xLastCycleTime)
            bNewCycle = 0;
        if (p_stThis->xLifeTime > p_stThis->xLifeDuration) {
            p_stThis->stPart.bDead = 1;
            return;
        }
    }
    xRatio = xTime / p_stThis->xCycleDuration;

    if (p_stThis->ulMode == 0) {             /* extinction : mort une fois les anneaux passés
                                              * EN: dying out: dead once the rings have passed */
        xValue = p_stThis->xModeTime + AGO_g_xFrameParam;
        p_stThis->xModeTime = xValue;
        ulDone = xValue > 0.0f ? AGO3_fn_ulFloatToU32(xValue / p_stThis->xCycleDuration) : 0;
        if (ulDone >= p_stThis->ulNbRings - 1)
            p_stThis->stPart.bDead = 1;
    }

    xDistance = p_stThis->xSpacing * xRatio;
    xSize = R3_FMA(p_stThis->xSizeStep, xRatio, 1.0f);
    ulRing = p_stThis->ulFirstRing;
    for (i = 0; i < p_stThis->ulNbRings; i++) {
        p_stRing = &p_stThis->a64_stRings[ulRing];
        if (p_stRing->ulState == AGO3_C_ulRingStateGrowing && bNewCycle != 0)
            p_stRing->ulState = AGO3_C_ulRingStateLast;
        if (p_stRing->ulState != AGO3_C_ulRingStateOff)
            p_stRing->xAlpha = AGO3_fn_xCustomRippleAlpha(p_stThis, xDistance);
        p_stRing->xSize = p_stThis->xSizeScale * xSize;
        AGO3_fn_vCustomRippleRingAt(p_stThis, p_stRing, xDistance);
        xSize = xSize + p_stThis->xSizeStep;
        xDistance = xDistance + p_stThis->xSpacing;
        ulRing++;
        if (ulRing == p_stThis->ulNbRings)
            ulRing = 0;
    }

    if (bNewCycle == 0)
        return;
    p_stThis->xCycleTime = p_stThis->xCycleTime - p_stThis->xCycleDuration;
    lFirst = (ubiS32)p_stThis->ulFirstRing - 1;
    p_stThis->ulFirstRing = (ubiU32)lFirst;
    if (lFirst < 0)
        p_stThis->ulFirstRing = p_stThis->ulNbRings - 1;
    p_stRing = &p_stThis->a64_stRings[p_stThis->ulFirstRing];
    if (p_stThis->ulMode != 0) {
        xRatio = p_stThis->xCycleTime / p_stThis->xCycleDuration;
        p_stRing->xSize = p_stThis->xSizeScale * R3_FMA(p_stThis->xSizeStep, xRatio, 1.0f);
        xDistance = p_stThis->xSpacing * xRatio;
        AGO3_fn_vCustomRippleRingAt(p_stThis, p_stRing, xDistance);
        p_stRing->ulState = AGO3_C_ulRingStateGrowing;
        p_stRing->xAlpha = AGO3_fn_xCustomRippleAlpha(p_stThis, xDistance);
    } else {
        p_stRing->xAlpha = 0.0f;
        p_stRing->ulState = AGO3_C_ulRingStateOff;
    }
}

/* ==== AGO3_CanRipple ====================================================================================== */

#define AGO3_C_ulCanRippleNbRings 4
#define AGO3_C_ulCanRippleRingMask 3u
#define AGO3_C_xCanRippleCycle 0.5f           /* durée d'un cycle | EN: duration of a cycle */
#define AGO3_C_ulCanRippleMaxCycles 3         /* cycles du mode 1 avant la mort | EN: cycles of mode 1 before death */
#define AGO3_C_xCanRippleHeightStep 0.3333333432674408f /* hauteur gagnée d'un anneau au suivant
                                                         * EN: height gained from one ring to the next */
#define AGO3_C_xCanRippleSizeStep 0.6666666865348816f   /* taille gagnée d'un anneau au suivant
                                                         * EN: size gained from one ring to the next */
#define AGO3_C_xCanRippleFadeStart 340.0f     /* alpha d'un anneau du cycle précédent : 340 - 85 × (rang + temps)
                                               * EN: alpha of a ring of the previous cycle: 340 - 85 × (rank + time) */
#define AGO3_C_xCanRippleFadeStep 85.0f
#define AGO3_C_xCanRippleBaseOffset 0.2f      /* décalage des anneaux le long de l'axe, de part et d'autre
                                               * EN: offset of the rings along the axis, on either side */
#define AGO3_C_ulCanRippleNbSides 2

typedef struct AGO3_tdstCanRippleRing {
    MTH_tdxReal xSize;                        /* +0x00 */
    MTH_tdxReal xAlpha;                       /* +0x04 */
    MTH_tdxReal xHeight;                      /* +0x08 décalage le long de l'axe | EN: +0x08 offset along the axis */
    ubiU32 ulState;                           /* +0x0c */
} AGO3_tdstCanRippleRing;

typedef struct AGO3_tdstCanRipple {
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH_tdxReal xSizeScale;                   /* +0x20 */
    MTH_tdxReal xCycleTime;                   /* +0x24 */
    MTH_tdxReal xModeTime;                    /* +0x28 */
    AGO3_tdstCanRippleRing a4_stRings[AGO3_C_ulCanRippleNbRings]; /* +0x2c */
    ubiU32 ulAxis;                            /* +0x6c première composante non nulle de l'axe (2 : Z)
                                               * EN: +0x6c first non-zero component of the axis (2: Z) */
    ubiU32 ulFirstRing;                       /* +0x70 */
    MTH3D_tdstVector stOrtho1;                /* +0x74 */
    MTH3D_tdstVector stOrtho2;                /* +0x80 */
    ubiU32 ulMode;                            /* +0x8c */
} AGO3_tdstCanRipple;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstCanRipple, ulAxis, 0x6c);
_Static_assert(sizeof(AGO3_tdstCanRipple) == 144, "AGO3_tdstCanRipple");
#endif

/* Composante ulAxis (0 : X, 1 : Y, 2 : Z) d'un vecteur | EN: Component ulAxis (0: X, 1: Y, 2: Z) of a vector */
static MTH_tdxReal AGO3_fn_xComponent(MTH3D_tdstVector *p_stVector, ubiU32 ulAxis)
{
    return (&p_stVector->xX)[ulAxis];
}

/* 0x2ad50 Display__14AGO3_CanRippleFP27GLD_tdstViewportAttributes_ : les quatre anneaux, deux fois (de part et
 * d'autre du point, décalés de ±0,2 le long de l'axe)
 * EN: Display__14AGO3_CanRippleFP27GLD_tdstViewportAttributes_: the four rings, twice (on either
 * side of the point, offset by ±0.2 along the axis) */
void AGO3_CanRipple_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstCanRipple *p_stThis = (AGO3_tdstCanRipple *)p_vThis;
    AGO3_tdstCanRippleRing *p_stRing;
    MTH3D_tdstVector stPoint;
    MTH_tdxReal xSign = 1.0f, xBase;
    ubiU32 ulSide, ulRing = p_stThis->ulFirstRing, i;

    stPoint = p_stThis->stPart.stPosition;
    for (ulSide = 0; ulSide < AGO3_C_ulCanRippleNbSides; ulSide++) {
        xBase = R3_FMA(AGO3_C_xCanRippleBaseOffset, xSign,
                       AGO3_fn_xComponent(&p_stThis->stPart.stPosition, p_stThis->ulAxis));
        for (i = 0; i < AGO3_C_ulCanRippleNbRings; i++) {
            p_stRing = &p_stThis->a4_stRings[ulRing];
            /* sic : la hauteur va toujours dans Z, quel que soit l'axe (base prise sur la composante ulAxis)
             * EN: sic: the height always goes into Z, whatever the axis (base taken on component ulAxis) */
            stPoint.xZ = R3_FMA(p_stRing->xHeight, xSign, xBase);
            GLI_vSetGlobalAlpha(p_stRing->xAlpha);
            GLI_vDrawWorldOrthoPlanarSprite(&stPoint.xX, p_stThis->stPart.p_stMaterial, p_stRing->xSize,
                                            p_stRing->xSize, p_stVpt, AGO3_C_ulOrthoPlanarFlags, &p_stThis->stOrtho1,
                                            &p_stThis->stOrtho2);
            ulRing = (ulRing + 1) & AGO3_C_ulCanRippleRingMask;
        }
        xSign = -1.0f;
    }
}

/* 0x2ae90 Process__14AGO3_CanRippleFv : quatre anneaux qui montent et grandissent pendant un cycle d'une
 * demi-seconde ; à chaque fin de cycle, le dernier anneau repart du point (mode 1) ou s'éteint (mode 0)
 * EN: Process__14AGO3_CanRippleFv: four rings that rise and grow during a half-second
 * cycle; at each end of cycle, the last ring restarts from the point (mode 1) or goes out (mode 0) */
void AGO3_CanRipple_vProcess(void *p_vThis)
{
    AGO3_tdstCanRipple *p_stThis = (AGO3_tdstCanRipple *)p_vThis;
    AGO3_tdstCanRippleRing *p_stRing;
    MTH_tdxReal xTime, xRatio, xValue, xHeight, xFadeIn, xSize, xFadeOut;
    ubiU32 bNewCycle, ulDone, ulRing, i;

    xTime = p_stThis->xCycleTime + AGO_g_xFrameParam;
    p_stThis->xCycleTime = xTime;
    bNewCycle = !(xTime < AGO3_C_xCanRippleCycle);
    xRatio = xTime / AGO3_C_xCanRippleCycle;
    if (p_stThis->ulMode == 0) {             /* extinction : mort après 3 cycles | EN: dying out: dead after 3 cycles */
        xValue = p_stThis->xModeTime + AGO_g_xFrameParam;
        p_stThis->xModeTime = xValue;
        ulDone = xValue > 0.0f ? AGO3_fn_ulFloatToU32(xValue / AGO3_C_xCanRippleCycle) : 0;
        if (ulDone >= AGO3_C_ulCanRippleMaxCycles)
            p_stThis->stPart.bDead = 1;
    }

    xHeight = AGO3_C_xCanRippleHeightStep * xRatio;
    xFadeIn = AGO3_C_xAlphaMax * xRatio;
    xSize = R3_FMA(AGO3_C_xCanRippleSizeStep, xRatio, 1.0f);
    xFadeOut = -R3_FMS(AGO3_C_xCanRippleFadeStep, xRatio, AGO3_C_xCanRippleFadeStart);
    ulRing = p_stThis->ulFirstRing;
    for (i = 0; i < AGO3_C_ulCanRippleNbRings; i++) {
        p_stRing = &p_stThis->a4_stRings[ulRing];
        if (p_stRing->ulState == AGO3_C_ulRingStateGrowing) {
            if (bNewCycle != 0)
                p_stRing->ulState = AGO3_C_ulRingStateLast;
            else
                p_stRing->xAlpha = xFadeIn;
        }
        if (p_stRing->ulState == AGO3_C_ulRingStateLast)
            p_stRing->xAlpha = xFadeOut;
        ulRing = (ulRing + 1) & AGO3_C_ulCanRippleRingMask;
        p_stRing->xSize = p_stThis->xSizeScale * xSize;
        xFadeOut = xFadeOut - AGO3_C_xCanRippleFadeStep;
        xSize = xSize + AGO3_C_xCanRippleSizeStep;
        p_stRing->xHeight = xHeight;
        xHeight = xHeight + AGO3_C_xCanRippleHeightStep;
    }

    if (bNewCycle == 0)
        return;
    p_stThis->xCycleTime = p_stThis->xCycleTime - AGO3_C_xCanRippleCycle;
    p_stThis->ulFirstRing = (p_stThis->ulFirstRing + AGO3_C_ulCanRippleNbRings - 1) & AGO3_C_ulCanRippleRingMask;
    p_stRing = &p_stThis->a4_stRings[p_stThis->ulFirstRing];
    if (p_stThis->ulMode != 0) {
        xRatio = p_stThis->xCycleTime / AGO3_C_xCanRippleCycle;
        p_stRing->xSize = p_stThis->xSizeScale * R3_FMA(AGO3_C_xCanRippleSizeStep, xRatio, 1.0f);
        p_stRing->xAlpha = AGO3_C_xAlphaMax * xRatio;
        p_stRing->xHeight = R3_FMA(AGO3_C_xCanRippleHeightStep, xRatio,
                                   AGO3_fn_xComponent(&p_stThis->stPart.stPosition, p_stThis->ulAxis));
        p_stRing->ulState = AGO3_C_ulRingStateGrowing;
    } else {
        p_stRing->xAlpha = 0.0f;
        p_stRing->ulState = AGO3_C_ulRingStateOff;
    }
}

/* ==== AGO3_HurricaneUpper (vue : ago.h) ==================================================================
 * EN: ==== AGO3_HurricaneUpper (view: ago.h) ================================================================== */

#define AGO3_C_xHurricaneLevelAngle 0.3490658700466156f /* 20 degrés de rotation d'un étage au suivant
                                                         * EN: 20 degrees of rotation from one tier to the next */
#define AGO3_C_xHurricaneStepTime 0.025f      /* un étage monte d'un cran toutes les 25 ms
                                               * EN: a tier moves up one notch every 25 ms */
#define AGO3_C_xHurricaneFadeTime 0.6f        /* durée du fondu quand l'Init n'est plus appelé
                                               * EN: duration of the fade when Init is no longer called */
#define AGO3_C_xHurricaneSpin 5.0f            /* tours par seconde | EN: turns per second */
#define AGO3_C_xHurricaneLevelHeight 0.12f
#define AGO3_C_xHurricaneFadeLevel 0.0416666679084301f /* 1/24 : fondu d'un étage au suivant
                                                        * EN: 1/24: fade from one tier to the next */
#define AGO3_C_ulHurricaneLastLevel (AGO3_C_ulHurricaneNbLevels - 1)
#define AGO3_C_ulHurricaneShiftMask 0x18u

/* Rayons des anneaux (table code+0x295d2c), suivis du mot lu au-delà par Process (sic : radii[25], le premier
 * mot de la donnée suivante lu comme un entier)
 * EN: Ring radii (table code+0x295d2c), followed by the word read beyond by Process (sic: radii[25], the first
 * word of the next datum read as an integer) */
static const ubiS32 AGO3_a26_lHurricaneRadii[AGO3_C_ulHurricaneNbLevels + 1] = {
    20, 20, 21, 22, 23, 25, 27, 29, 31, 33, 36, 40, 42, 45, 48, 53, 57, 62, 67, 74, 80, 87, 95, 106, 118,
    1049609476};

/* Étage suivant, circulaire | EN: Next tier, circular */
static ubiU32 AGO3_fn_ulHurricaneNextLevel(ubiU32 ulLevel)
{
    ulLevel = ulLevel == AGO3_C_ulHurricaneLastLevel ? 0 : ulLevel + 1;
    if (ulLevel == AGO3_C_ulHurricaneNbLevels)   /* jamais vrai : test redondant de l'original
                                                  * EN: never true: redundant test of the original */
        ulLevel = 0;
    return ulLevel;
}

/* 0x2b340 Display__19AGO3_HurricaneUpperFP27GLD_tdstViewportAttributes_ : les 25 étages en sprites plats
 * orientés, tournés de 20 degrés d'un étage au suivant ; objet tué si les étages ne sont pas posés
 * EN: Display__19AGO3_HurricaneUpperFP27GLD_tdstViewportAttributes_: the 25 tiers as oriented flat
 * sprites, turned 20 degrees from one tier to the next; object killed if the tiers are not laid */
void AGO3_HurricaneUpper_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstHurricaneUpper *p_stThis = (AGO3_tdstHurricaneUpper *)p_vThis;
    AGO3_tdstHurricaneLevel *p_stLevel;
    MTH3D_tdstVector stPoint;
    MTH_tdxReal xAngle;
    ubiU32 i;

    if (p_stThis->bLevelsInitialized == 0) {
        p_stThis->stPart.bDead = 1;
        return;
    }
    stPoint.xX = p_stThis->stBase.xX;
    stPoint.xY = p_stThis->stBase.xY;
    xAngle = p_stThis->xAngle;
    for (i = 0; i < AGO3_C_ulHurricaneNbLevels; i++) {
        p_stLevel = &p_stThis->a25_stLevels[i];
        stPoint.xZ = p_stLevel->xZ;
        if (!(p_stLevel->xAlpha < 0.0f)) {
            GLI_vSetGlobalAlpha(p_stLevel->xAlpha);
            GLI_vDrawWorldOrthoPlanarOrientedSprite(&stPoint, p_stThis->stPart.p_stMaterial, p_stLevel->xRadius,
                                                    p_stLevel->xRadius, p_stVpt, p_stLevel->p_stOrtho1,
                                                    p_stLevel->p_stOrtho2, xAngle);
        }
        xAngle = xAngle + AGO3_C_xHurricaneLevelAngle;
    }
}

/* Pas de la tornade aux étages posés : rotation, rayons interpolés pendant la montée d'un cran (le premier étage
 * apparaît, le dernier s'efface) ; sans Init cette trame : fondu de 0,6 s puis étages oubliés ; avec Init : tous
 * les 25 ms, les étages montent d'un cran et un nouvel étage entre en bas
 * EN: Tornado step with tiers laid: rotation, radii interpolated during the rise of a notch (the first tier
 * appears, the last fades); without Init this frame: 0.6 s fade then tiers forgotten; with Init: every
 * 25 ms, the tiers move up a notch and a new tier enters at the bottom */
static void AGO3_fn_vHurricaneUpdate(AGO3_tdstHurricaneUpper *p_stThis)
{
    AGO3_tdstHurricaneLevel *p_stLevel;
    MTH_tdxReal xRatio, xNew, xOld, xFade, xZ, xTop, xAlpha;
    ubiU32 bFading, ulLevel, i;

    p_stThis->xStepTimer = p_stThis->xStepTimer + AGO_g_xFrameParam;
    bFading = p_stThis->bInitThisFrame == 0;   /* pas d'Init depuis le dernier Process
                                              * EN: no Init since the last Process */
    xRatio = p_stThis->xStepTimer / AGO3_C_xHurricaneStepTime;
    xNew = xRatio > 1.0f ? 1.0f : xRatio;
    xOld = 1.0f - xNew;
    xFade = 1.0f;
    if (bFading) {
        if (0.0f == p_stThis->xFadeTimer) {
            p_stThis->xFadeTimer = AGO3_C_xHurricaneFadeTime;
        } else if (p_stThis->xFadeTimer > 0.0f) {
            p_stThis->xFadeTimer = p_stThis->xFadeTimer - AGO_g_xFrameParam;
        } else {
            p_stThis->bLevelsInitialized = 0;
            p_stThis->xFadeTimer = 0.0f;
            p_stThis->xAngle = 0.0f;
        }
        xFade = p_stThis->xFadeTimer / AGO3_C_xHurricaneFadeTime;
        if (xFade > 1.0f)
            xFade = 1.0f;
    }

    p_stThis->xAngle = R3_FMA(AGO3_C_xTwoPi, AGO3_C_xHurricaneSpin * AGO_g_xFrameParam, p_stThis->xAngle);
    xZ = p_stThis->stBase.xZ;
    xTop = 1.0f;
    ulLevel = p_stThis->ulFirstLevel;
    for (i = 0; i < AGO3_C_ulHurricaneNbLevels; i++) {
        p_stLevel = &p_stThis->a25_stLevels[ulLevel];
        if (0.0f != p_stLevel->xAlpha) {
            /* sic : pour i = 24, radii[25] est lu au-delà de la table
             * EN: sic: for i = 24, radii[25] is read beyond the table */
            p_stLevel->xRadius = p_stThis->xScale * R3_FMA(xOld, (MTH_tdxReal)AGO3_a26_lHurricaneRadii[i],
                                                            xNew * (MTH_tdxReal)AGO3_a26_lHurricaneRadii[i + 1]);
            if (i == 0)
                p_stLevel->xAlpha = AGO3_C_xAlphaMax * xNew;
            else if (i == AGO3_C_ulHurricaneLastLevel)
                p_stLevel->xAlpha = AGO3_C_xAlphaMax * xOld;
            else
                p_stLevel->xAlpha = AGO3_C_xAlphaMax;
            if (bFading && !(xTop < xFade)) {
                xAlpha = AGO3_C_xAlphaMax * (xFade - xTop);
                p_stLevel->xAlpha = xAlpha;
                if (!(xAlpha > 0.0f))
                    p_stLevel->xAlpha = 0.0f;
            }
            if (p_stLevel->xAlpha > AGO3_C_xAlphaMax)
                p_stLevel->xAlpha = AGO3_C_xAlphaMax;
            p_stLevel->xZ = xZ;
        }
        ulLevel = AGO3_fn_ulHurricaneNextLevel(ulLevel);
        xZ = xZ + AGO3_C_xHurricaneLevelHeight;
        xTop = xTop - AGO3_C_xHurricaneFadeLevel;
    }

    if (!bFading && !(p_stThis->xStepTimer < AGO3_C_xHurricaneStepTime)) {
        p_stThis->xStepTimer = p_stThis->xStepTimer - AGO3_C_xHurricaneStepTime;
        xNew = xRatio - 1.0f;
        xOld = 1.0f - xNew;
        /* sic : (premier + 24) & 0x18 et non (premier + 24) % 25 : le premier étage ne prend que 0, 8, 16, 24
         * EN: sic: (first + 24) & 0x18 and not (first + 24) % 25: the first tier only takes 0, 8, 16, 24 */
        ulLevel = (p_stThis->ulFirstLevel + AGO3_C_ulHurricaneLastLevel) & AGO3_C_ulHurricaneShiftMask;
        p_stThis->ulFirstLevel = ulLevel;
        p_stLevel = &p_stThis->a25_stLevels[ulLevel];
        p_stLevel->xRadius = p_stThis->xScale * R3_FMA((MTH_tdxReal)AGO3_a26_lHurricaneRadii[0], xOld,
                                                        (MTH_tdxReal)AGO3_a26_lHurricaneRadii[1] * xNew);
        p_stLevel->xAlpha = AGO3_C_xAlphaMax * xNew;
        p_stLevel->xZ = R3_FMA(AGO3_C_xHurricaneLevelHeight, xNew, p_stThis->stBase.xZ);
        for (i = 0; i < AGO3_C_ulHurricaneNbLevels; i++) {
            p_stLevel = &p_stThis->a25_stLevels[ulLevel];
            p_stLevel->p_stOrtho1 = &p_stThis->a25_stOrtho1[i];
            p_stLevel->p_stOrtho2 = &p_stThis->a25_stOrtho2[i];
            ulLevel = AGO3_fn_ulHurricaneNextLevel(ulLevel);
        }
    }
    p_stThis->bInitThisFrame = 0;
}

/* 0x2b460 Process__19AGO3_HurricaneUpperFv : pas de la tornade si ses étages sont posés
 * EN: Process__19AGO3_HurricaneUpperFv: tornado step if its tiers are laid */
void AGO3_HurricaneUpper_vProcess(void *p_vThis)
{
    AGO3_tdstHurricaneUpper *p_stThis = (AGO3_tdstHurricaneUpper *)p_vThis;

    if (p_stThis->bLevelsInitialized != 0)
        AGO3_fn_vHurricaneUpdate(p_stThis);
    if (p_stThis->bLevelsInitialized == 0)
        p_stThis->bLevelsInitialized = 0;     /* sic : écriture sans effet, gardée (l'original la fait)
                                               * EN: sic: write with no effect, kept (the original does it) */
}

/* ==== AGO3_ScrollMatUV ==================================================================================== */

#define AGO3_C_ulScrollNbChannels 2           /* U puis V | EN: U then V */
#define AGO3_C_lScrollStage 0
#define AGO3_C_lScrollApply 2

/* Une voie de défilement (U ou V) : de xStart à xEnd selon la courbe
 * EN: A scrolling channel (U or V): from xStart to xEnd according to the curve */
typedef struct AGO3_tdstScrollChannel {
    MTH_tdxReal xScroll;                      /* +0x00 coefficient de défilement du matériau (courbe 0, et DesInit)
                                               * EN: +0x00 scroll coefficient of the material (curve 0, and DesInit) */
    MTH_tdxReal xStart;                       /* +0x04 */
    MTH_tdxReal xEnd;                         /* +0x08 */
    MTH_tdxReal xPower;                       /* +0x0c courbe 3 : t^(1 + entier(xPower))
                                               * EN: +0x0c curve 3: t^(1 + integer(xPower)) */
    ubiS32 lCurve;                            /* +0x10 0 : xScroll ; 1 : √t ; 2 : t ; 3 : puissance
                                               * EN: +0x10 0: xScroll; 1: √t; 2: t; 3: power */
} AGO3_tdstScrollChannel;

/* Vue par voies d'AGO3_ScrollMatUV (dans la vue de l'Init, ago3_init_b_v13.c, xStartU/xStartV sont le début et la
 * fin de la voie U, xEndU/xEndV ceux de la voie V)
 * EN: Per-channel view of AGO3_ScrollMatUV (in the Init's view, ago3_init_b_v13.c, xStartU/xStartV are the start and
 * end of channel U, xEndU/xEndV those of channel V) */
typedef struct AGO3_tdstScrollMatUVView {
    AGO3_tdstObject stPart;
    MTH_tdxReal xElapsed;                     /* +0x20 */
    MTH_tdxReal xDuration;                    /* +0x24 */
    MTH_tdxReal xInvDuration;                 /* +0x28 */
    AGO3_tdstScrollChannel a2_stChannels[AGO3_C_ulScrollNbChannels]; /* +0x2c, +0x40 */
} AGO3_tdstScrollMatUVView;
R3_CHECK_OFFSET(AGO3_tdstScrollMatUVView, a2_stChannels, 0x2c);

#define AGO3_C_ulScrollCurveScroll 0
#define AGO3_C_ulScrollCurveSqrt 1
#define AGO3_C_ulScrollCurveLinear 2
#define AGO3_C_ulScrollCurvePower 3

/* 0x2c000 Process__16AGO3_ScrollMatUVFv : décalage des UV du matériau interpolé d'un bout à l'autre de chaque voie
 * selon sa courbe ; l'objet meurt au bout de sa durée (première trame : décalage de départ)
 * EN: Process__16AGO3_ScrollMatUVFv: offset of the material UVs interpolated from one end to the other of each
 * channel according to its curve; the object dies at the end of its duration (first frame: starting offset) */
void AGO3_ScrollMatUV_vProcess(void *p_vThis)
{
    AGO3_tdstScrollMatUVView *p_stThis = (AGO3_tdstScrollMatUVView *)p_vThis;
    AGO3_tdstScrollChannel *p_stChannel;
    MTH_tdxReal a2_xUV[AGO3_C_ulScrollNbChannels], xTime, xT;
    ubiU32 c, j;

    if (p_stThis->stPart.bDead == 1)
        return;
    if (0.0f == p_stThis->xElapsed) {
        p_stThis->xElapsed = p_stThis->xElapsed + AGO_g_xFrameParam;
        a2_xUV[0] = p_stThis->a2_stChannels[0].xStart;
        a2_xUV[1] = p_stThis->a2_stChannels[1].xStart;
    } else {
        xTime = p_stThis->xElapsed + AGO_g_xFrameParam;
        p_stThis->xElapsed = xTime;
        if (!(xTime < p_stThis->xDuration))
            p_stThis->stPart.bDead = 1;
        xT = p_stThis->xElapsed * p_stThis->xInvDuration;
        for (c = 0; c < AGO3_C_ulScrollNbChannels; c++) {
            p_stChannel = &p_stThis->a2_stChannels[c];
            /* sic : courbe hors de 0 à 3 : valeur non posée (reste de pile dans l'original ; 0 ici)
             * EN: sic: curve outside 0 to 3: value not set (stack leftover in the original; 0 here) */
            a2_xUV[c] = 0.0f;
            switch (p_stChannel->lCurve) {
            case AGO3_C_ulScrollCurveScroll:
                a2_xUV[c] = p_stChannel->xScroll;
                break;
            case AGO3_C_ulScrollCurveSqrt:
                a2_xUV[c] = (MTH_tdxReal)sqrt(xT);
                break;
            case AGO3_C_ulScrollCurveLinear:
                a2_xUV[c] = xT;
                break;
            case AGO3_C_ulScrollCurvePower:
                a2_xUV[c] = xT;
                for (j = 0; j < AGO3_fn_ulFloatToU32(p_stChannel->xPower); j++)
                    a2_xUV[c] = a2_xUV[c] * xT;
                break;
            default:
                break;
            }
            a2_xUV[c] = R3_FMA(a2_xUV[c], p_stChannel->xEnd - p_stChannel->xStart, p_stChannel->xStart);
        }
    }
    GLI_xSetMaterialTextureDecalage(p_stThis->stPart.p_stMaterial, AGO3_C_lScrollStage, AGO3_C_lScrollApply,
                                    a2_xUV[0], a2_xUV[1]);
}

/* 0x2c210 DesInit__16AGO3_ScrollMatUVFv : objet marqué mort, défilement du matériau rendu à ses coefficients
 * EN: DesInit__16AGO3_ScrollMatUVFv: object marked dead, material scrolling reset to its coefficients */
void AGO3_ScrollMatUV_vDesInit(void *p_vThis)
{
    AGO3_tdstScrollMatUVView *p_stThis = (AGO3_tdstScrollMatUVView *)p_vThis;

    p_stThis->stPart.bDead = 1;
    GLI_xSetMaterialTextureDecalage(p_stThis->stPart.p_stMaterial, AGO3_C_lScrollStage, AGO3_C_lScrollApply,
                                    p_stThis->a2_stChannels[0].xScroll, p_stThis->a2_stChannels[1].xScroll);
}

/* ==== AGO3_Snowboard_SnowEffect =========================================================================== */

#define AGO3_C_ulSnowNbParts 64
#define AGO3_C_ulSnowPartMask 63u
#define AGO3_C_ulSnowModeGround 0
#define AGO3_C_ulSnowModeAir 2
#define AGO3_C_ulSnowModeLanding 3
#define AGO3_C_ulSnowModeKill 5
#define AGO3_C_xSnowGroundNbNew 32.0f         /* passé par __cvt_fp2unsigned | EN: goes through __cvt_fp2unsigned */
#define AGO3_C_ulSnowAirNbNew 16
#define AGO3_C_xSnowAlpha 128.0f
#define AGO3_C_xSnowAirFade 0.95f             /* alpha des nouvelles particules en l'air, réduit à chaque trame
                                               * EN: alpha of new airborne particles, decreased every frame */
#define AGO3_C_xSnowSpawnMin -1.25f           /* position : point + déplacement × (-1,25 à 0,15)
                                               * EN: position: point + displacement × (-1.25 to 0.15) */
#define AGO3_C_xSnowSpawnRange 1.4f
#define AGO3_C_xSnowSpeedFactor 0.5f          /* vitesse : moitié du déplacement
                                               * EN: velocity: half the displacement */
#define AGO3_C_xSnowSizeFactor 5.0f
#define AGO3_C_xSnowSizeMin 0.02f
#define AGO3_C_xSnowGroundSizeRange 0.05f
#define AGO3_C_xSnowAirSizeRange 0.030000001192092896f /* (un cran au-dessus de 0,03f : constante distincte)
                                                        * EN: (one step above 0.03f: distinct constant) */
#define AGO3_C_xSnowGroundJitterMin -0.2f     /* agitation des particules, au sol
                                               * EN: particle jitter, on the ground */
#define AGO3_C_xSnowGroundJitterRange 0.4f
#define AGO3_C_xSnowAirJitterMin -0.05f       /* en l'air | EN: in the air */
#define AGO3_C_xSnowAirJitterRange 0.1f
#define AGO3_C_xSnowSpinFactor 0.1f           /* rotation : 0,1 × xSize par trame
                                               * EN: rotation: 0.1 × xSize per frame */
#define AGO3_C_xSnowLandingMin -2.0f          /* atterrissage : gerbe de ±2 autour du point
                                               * EN: landing: burst of ±2 around the point */
#define AGO3_C_xSnowLandingRange 4.0f
#define AGO3_C_xSnowLandingZRange 2.0f
#define AGO3_C_xSnowLandingSizeMin 0.03f
#define AGO3_C_xSnowLandingSizeRange 0.22f
#define AGO3_C_ulSnowSpriteFlags 1

typedef struct AGO3_tdstSnowPart {
    MTH3D_tdstVector stPosition;              /* +0x00 */
    MTH3D_tdstVector stSpeed;                 /* +0x0c */
    MTH_tdxReal xSize;                        /* +0x18 */
    MTH_tdxReal xAngle;                       /* +0x1c */
    MTH_tdxReal xAlpha;                       /* +0x20 */
} AGO3_tdstSnowPart;

typedef struct AGO3_tdstSnowEffect {
    AGO3_tdstObject stPart;
    MTH3D_tdstVector stOrient;                /* +0x20 */
    AGO_tdstMaterial_ *p_stCustomMaterial;    /* +0x2c */
    MTH3D_tdstVector stDirection;             /* +0x30 */
    MTH3D_tdstVector stMove;                  /* +0x3c déplacement depuis le point précédent
                                               * EN: +0x3c displacement since the previous point */
    ubiU32 ulMode;                            /* +0x48 */
    ubiU8 aUnknown4c[0x50 - 0x4c];
    MTH_tdxReal xUnknown50;                   /* +0x50 */
    AGO3_tdstSnowPart a64_stParts[AGO3_C_ulSnowNbParts]; /* +0x54 tableau circulaire | EN: +0x54 circular array */
    ubiU32 ulNbParts;                         /* +0x954 */
    ubiU32 ulNextPart;                        /* +0x958 prochaine case écrite | EN: +0x958 next slot written */
    ubiU32 ulFirstPart;                       /* +0x95c première case dessinée et animée (jamais posée : 0)
                                               * EN: +0x95c first slot drawn and animated (never set: 0) */
    ubiU32 bInAir;                            /* +0x960 l'alpha des particules en l'air est lancé
                                               * EN: +0x960 the alpha of the airborne particles is started */
    MTH_tdxReal xSize;                        /* +0x964 */
    MTH_tdxReal xSign;                        /* +0x968 */
    MTH3D_tdstVector stLastPosition;          /* +0x96c */
    ubiU32 bFirstInit;                        /* +0x978 */
    MTH_tdxReal xMoveLength;                  /* +0x97c */
    MTH_tdxReal xPhase1;                      /* +0x980 */
    MTH_tdxReal xPhase2;                      /* +0x984 */
} AGO3_tdstSnowEffect;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstSnowEffect, a64_stParts, 0x54);
R3_CHECK_OFFSET(AGO3_tdstSnowEffect, ulNbParts, 0x954);
R3_CHECK_OFFSET(AGO3_tdstSnowEffect, xSize, 0x964);
_Static_assert(sizeof(AGO3_tdstSnowEffect) == 2440, "AGO3_tdstSnowEffect");
#endif

/* Nouvelle particule à ulNextPart, lancée du point de l'objet le long du déplacement (sol et air)
 * EN: New particle at ulNextPart, launched from the object's point along the displacement (ground and air) */
static void AGO3_fn_vSnowNewPart(AGO3_tdstSnowEffect *p_stThis, MTH_tdxReal xSizeRange, MTH_tdxReal xAlpha)
{
    AGO3_tdstSnowPart *p_stNew = &p_stThis->a64_stParts[p_stThis->ulNextPart];

    p_stNew->stPosition.xX = R3_FMA(p_stThis->stMove.xX,
                                    AGO3_C_xSnowSpawnMin + AGO3_fn_xRandScaled(AGO3_C_xSnowSpawnRange),
                                    p_stThis->stPart.stPosition.xX);
    p_stNew->stPosition.xY = R3_FMA(p_stThis->stMove.xY,
                                    AGO3_C_xSnowSpawnMin + AGO3_fn_xRandScaled(AGO3_C_xSnowSpawnRange),
                                    p_stThis->stPart.stPosition.xY);
    p_stNew->stPosition.xZ = R3_FMA(p_stThis->stMove.xZ,
                                    AGO3_C_xSnowSpawnMin + AGO3_fn_xRandScaled(AGO3_C_xSnowSpawnRange),
                                    p_stThis->stPart.stPosition.xZ);
    p_stNew->stSpeed.xX = AGO3_C_xSnowSpeedFactor * p_stThis->stMove.xX;
    p_stNew->stSpeed.xY = AGO3_C_xSnowSpeedFactor * p_stThis->stMove.xY;
    p_stNew->stSpeed.xZ = AGO3_C_xSnowSpeedFactor * p_stThis->stMove.xZ;
    p_stNew->xSize = AGO3_C_xSnowSizeFactor * (AGO3_C_xSnowSizeMin + AGO3_fn_xRandScaled(xSizeRange));
    p_stNew->xAngle = AGO3_fn_xRandScaled(AGO3_C_xTwoPi);
    p_stNew->xAlpha = xAlpha;
    p_stThis->ulNextPart = (p_stThis->ulNextPart + 1) & AGO3_C_ulSnowPartMask;
}

/* Particules animées : agitation au hasard en X, Y, vitesse, rotation
 * EN: Animated particles: random jitter in X, Y, velocity, rotation */
static void AGO3_fn_vSnowMoveParts(AGO3_tdstSnowEffect *p_stThis, MTH_tdxReal xJitterMin, MTH_tdxReal xJitterRange)
{
    /* sic : de ulFirstPart sans retour au début du tableau (ulFirstPart vaut toujours 0)
     * EN: sic: from ulFirstPart without wrapping to the start of the array (ulFirstPart is always 0) */
    AGO3_tdstSnowPart *p_stPart = &p_stThis->a64_stParts[p_stThis->ulFirstPart];
    ubiU32 i;

    for (i = 0; i < p_stThis->ulNbParts; i++, p_stPart++) {
        p_stPart->stPosition.xX = p_stPart->stPosition.xX +
                                  (p_stPart->stSpeed.xX + (xJitterMin + AGO3_fn_xRandScaled(xJitterRange)));
        p_stPart->stPosition.xY = p_stPart->stPosition.xY +
                                  (p_stPart->stSpeed.xY + (xJitterMin + AGO3_fn_xRandScaled(xJitterRange)));
        p_stPart->stPosition.xZ = p_stPart->stPosition.xZ + p_stPart->stSpeed.xZ;
        p_stPart->xAngle = R3_FMA(AGO3_C_xSnowSpinFactor, p_stThis->xSize, p_stPart->xAngle);
    }
}

/* 0x26cb0 GeneratePartsOnGround__25AGO3_Snowboard_SnowEffectFv : au sol, 32 nouvelles particules (64 au plus),
 * puis toutes animées
 * EN: GeneratePartsOnGround__25AGO3_Snowboard_SnowEffectFv: on the ground, 32 new particles (64 at most),
 * then all animated */
void AGO3_SnowboardSnowEffect_vGeneratePartsOnGround(void *p_vThis)
{
    AGO3_tdstSnowEffect *p_stThis = (AGO3_tdstSnowEffect *)p_vThis;
    ubiU32 ulNbNew, i;

    p_stThis->bInAir = 0;
    ulNbNew = AGO3_fn_ulFloatToU32(AGO3_C_xSnowGroundNbNew);
    for (i = 0; i < ulNbNew; i++) {
        AGO3_fn_vSnowNewPart(p_stThis, AGO3_C_xSnowGroundSizeRange, AGO3_C_xSnowAlpha);
        p_stThis->ulNbParts++;
        if (p_stThis->ulNbParts == AGO3_C_ulSnowNbParts)
            break;
    }
    if (p_stThis->ulNbParts > AGO3_C_ulSnowNbParts)
        p_stThis->ulNbParts = AGO3_C_ulSnowNbParts;
    AGO3_fn_vSnowMoveParts(p_stThis, AGO3_C_xSnowGroundJitterMin, AGO3_C_xSnowGroundJitterRange);
}

/* 0x26930 GeneratePartsOnAir__25AGO3_Snowboard_SnowEffectFv : en l'air, particules animées puis 16 nouvelles,
 * d'un alpha commun (128 au décollage, × 0,95 à chaque trame)
 * EN: GeneratePartsOnAir__25AGO3_Snowboard_SnowEffectFv: in the air, particles animated then 16 new ones,
 * with a shared alpha (128 at takeoff, × 0.95 every frame) */
void AGO3_SnowboardSnowEffect_vGeneratePartsOnAir(void *p_vThis)
{
    AGO3_tdstSnowEffect *p_stThis = (AGO3_tdstSnowEffect *)p_vThis;
    ubiU32 i;

    if (p_stThis->bInAir == 0) {
        AGO3_g_xSnowAirAlpha = AGO3_C_xSnowAlpha;
        p_stThis->bInAir = 1;
    } else {
        AGO3_g_xSnowAirAlpha = AGO3_g_xSnowAirAlpha * AGO3_C_xSnowAirFade;
    }
    AGO3_fn_vSnowMoveParts(p_stThis, AGO3_C_xSnowAirJitterMin, AGO3_C_xSnowAirJitterRange);
    for (i = 0; i < AGO3_C_ulSnowAirNbNew; i++) {
        AGO3_fn_vSnowNewPart(p_stThis, AGO3_C_xSnowAirSizeRange, AGO3_g_xSnowAirAlpha);
        p_stThis->ulNbParts++;
    }
    if (p_stThis->ulNbParts > AGO3_C_ulSnowNbParts)
        p_stThis->ulNbParts = AGO3_C_ulSnowNbParts;
}

/* 0x26710 GeneratePartsOnLanding__25AGO3_Snowboard_SnowEffectFv : à l'atterrissage, les 64 particules refaites
 * en gerbe autour du point, montant à vitesse 1
 * EN: GeneratePartsOnLanding__25AGO3_Snowboard_SnowEffectFv: on landing, the 64 particles are redone
 * as a burst around the point, rising at velocity 1 */
void AGO3_SnowboardSnowEffect_vGeneratePartsOnLanding(void *p_vThis)
{
    AGO3_tdstSnowEffect *p_stThis = (AGO3_tdstSnowEffect *)p_vThis;
    AGO3_tdstSnowPart *p_stNew;
    ubiU32 i;

    p_stThis->bInAir = 0;
    for (i = 0; i < AGO3_C_ulSnowNbParts; i++) {
        p_stNew = &p_stThis->a64_stParts[i];
        p_stNew->stPosition.xX = p_stThis->stPart.stPosition.xX +
                                 (AGO3_C_xSnowLandingMin + AGO3_fn_xRandScaled(AGO3_C_xSnowLandingRange));
        p_stNew->stPosition.xY = p_stThis->stPart.stPosition.xY +
                                 (AGO3_C_xSnowLandingMin + AGO3_fn_xRandScaled(AGO3_C_xSnowLandingRange));
        p_stNew->stPosition.xZ = p_stThis->stPart.stPosition.xZ + AGO3_fn_xRandScaled(AGO3_C_xSnowLandingZRange);
        p_stNew->stSpeed.xX = 0.0f;
        p_stNew->stSpeed.xY = 0.0f;
        p_stNew->stSpeed.xZ = 1.0f;
        p_stNew->xSize = AGO3_C_xSnowSizeFactor *
                         (AGO3_C_xSnowLandingSizeMin + AGO3_fn_xRandScaled(AGO3_C_xSnowLandingSizeRange));
        p_stNew->xAngle = AGO3_fn_xRandScaled(AGO3_C_xTwoPi);
        p_stNew->xAlpha = AGO3_C_xSnowAlpha;
    }
    p_stThis->ulNbParts = AGO3_C_ulSnowNbParts;
    p_stThis->ulNextPart = 0;
}

/* 0x26670 Process__25AGO3_Snowboard_SnowEffectFv : particules selon le mode (sol, air, atterrissage ; 5 : mort)
 * EN: Process__25AGO3_Snowboard_SnowEffectFv: particles according to the mode (ground, air, landing; 5: dead) */
void AGO3_SnowboardSnowEffect_vProcess(void *p_vThis)
{
    AGO3_tdstSnowEffect *p_stThis = (AGO3_tdstSnowEffect *)p_vThis;

    if (p_stThis->ulMode == AGO3_C_ulSnowModeGround)
        AGO3_SnowboardSnowEffect_vGeneratePartsOnGround(p_vThis);
    else if (p_stThis->ulMode == AGO3_C_ulSnowModeAir)
        AGO3_SnowboardSnowEffect_vGeneratePartsOnAir(p_vThis);
    else if (p_stThis->ulMode == AGO3_C_ulSnowModeLanding)
        AGO3_SnowboardSnowEffect_vGeneratePartsOnLanding(p_vThis);
    else if (p_stThis->ulMode == AGO3_C_ulSnowModeKill)
        p_stThis->stPart.bDead = 1;
}

/* 0x26570 Display__25AGO3_Snowboard_SnowEffectFP27GLD_tdstViewportAttributes_ : particules en sprites orientés,
 * seulement si un matériau d'icône imposé a été reçu (sic : c'est pourtant le matériau de base qui est dessiné)
 * EN: Display__25AGO3_Snowboard_SnowEffectFP27GLD_tdstViewportAttributes_: particles as oriented sprites,
 * only if a forced icon material was received (sic: yet it is the base material that is drawn) */
void AGO3_SnowboardSnowEffect_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstSnowEffect *p_stThis = (AGO3_tdstSnowEffect *)p_vThis;
    AGO3_tdstSnowPart *p_stPart;
    ubiU32 i;

    if (p_stThis->p_stCustomMaterial == NULL)
        return;
    p_stPart = &p_stThis->a64_stParts[p_stThis->ulFirstPart]; /* sic : sans retour au début, comme l'animation
                                                               * EN: sic: without wrapping to the start, like the
                                                               * animation */
    for (i = 0; i < p_stThis->ulNbParts; i++, p_stPart++) {
        GLI_vSetGlobalAlpha(p_stPart->xAlpha);
        GLI_vDrawWorldSpriteWithUVsOrientedOpt(&p_stPart->stPosition, p_stThis->stPart.p_stMaterial, p_stPart->xSize,
                                               p_stPart->xSize, 0.0f, 0.0f, 1.0f, 1.0f, p_stVpt,
                                               AGO3_C_ulSnowSpriteFlags, p_stPart->xAngle);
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
MTH_tdxReal AGO3_g_xSnowAirAlpha;   /* données+0x4434 */
#endif /* R3_NATIVE */
