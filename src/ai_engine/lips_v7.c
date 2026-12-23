/*
 * lips_v7.c — synchronisation labiale : échelle du canal de la bouche d'après le dernier marqueur de la voix
 * (phonème), avec un passage en trois trames depuis le phonème précédent.
 * EN: lips_v7.c — lip sync: scale of the mouth channel from the last marker of the voice
 * (phoneme), with a three-frame transition from the previous phoneme.
 */
#include "ai_engine.h"

#define C_cMarkerNone '1'                     /* marqueur « rien de neuf » (supposé)
                                               * EN: "nothing new" marker (assumed) */
#define C_cPhonemNone '*'                     /* pas de phonème (bouche au repos) | EN: no phoneme (mouth at rest) */
#define C_xLipsStep1 0.33000001311302185f
#define C_xLipsStep2 0.6600000262260437f

extern ubiS8 GAM_g_cLastPhonem;
extern ubiS32 GAM_g_lPhonemStep;
extern MTH3D_tdstVector GAM_g_stLastPhonemScale;

ubiS32 SND_fn_s32GetLastMarker(void);
ACP_tdxBool fn_bGetVectorFromPhonem(MTH3D_tdstVector *p_stVector, ubiS8 cPhonem, tdstFamilyList *hFamily);
void MAT_fn_vSetScale(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale);

/* Interpolation de l'échelle du phonème précédent vers la nouvelle
 * EN: Interpolation of the scale from the previous phoneme to the new one */
static void fn_vLipsInterpolate(MTH3D_tdstVector *p_stScale, MTH_tdxReal xFactor)
{
    MTH3D_tdstVector *p_stLast = &GAM_g_stLastPhonemScale;

    p_stScale->xY = R3_FMA(xFactor, p_stScale->xY - p_stLast->xY, p_stLast->xY);
    p_stScale->xZ = R3_FMA(xFactor, p_stScale->xZ - p_stLast->xZ, p_stLast->xZ);
    p_stScale->xX = R3_FMA(xFactor, p_stScale->xX - p_stLast->xX, p_stLast->xX);
}

/* 0x1af7f0 — applique au canal le phonème du dernier marqueur de la voix ; sans phonème connu, le canal n'est plus
 * piloté et son échelle est retirée
 * EN: applies to the channel the phoneme of the last voice marker; without a known phoneme, the channel is no
 * longer driven and its scale is removed */
void fn_vPlayNewLipsSynchro(tdstAChannel *p_stChannel, tdstFamilyList *hFamily)
{
    MTH3D_tdstVector stScale;
    ubiS8 cMarker = (ubiS8)SND_fn_s32GetLastMarker();

    if (cMarker == C_cMarkerNone)
        return;
    if (!fn_bGetVectorFromPhonem(&stScale, cMarker, hFamily)) {
        p_stChannel->bLipControlled = 0;
        MAT_fn_vRemoveScale((MAT_tdstTransformation *)p_stChannel->hSuperObject->hLocalMatrix,
                            (MAT_tdstTransformation *)p_stChannel->hSuperObject->hLocalMatrix);
        GAM_g_cLastPhonem = C_cPhonemNone;
        return;
    }
    if (GAM_g_cLastPhonem != cMarker) {
        GAM_g_lPhonemStep = 0;
        fn_bGetVectorFromPhonem(&GAM_g_stLastPhonemScale, GAM_g_cLastPhonem, hFamily);
        GAM_g_cLastPhonem = cMarker;
    }
    if (cMarker == C_cPhonemNone)
        return;
    if (GAM_g_lPhonemStep == 0)
        fn_vLipsInterpolate(&stScale, C_xLipsStep1);
    else if (GAM_g_lPhonemStep == 1)
        fn_vLipsInterpolate(&stScale, C_xLipsStep2);
    GAM_g_lPhonemStep++;
    MAT_fn_vSetScale((MAT_tdstTransformation *)p_stChannel->hSuperObject->hLocalMatrix, &stScale);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS8 GAM_g_cLastPhonem = 42;   /* données+0x4580 */
ubiS32 GAM_g_lPhonemStep;   /* données+0x4584 */
MTH3D_tdstVector GAM_g_stLastPhonemScale;   /* données+0x255d0c */
#endif /* R3_NATIVE */
