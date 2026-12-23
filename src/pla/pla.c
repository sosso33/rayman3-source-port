/*
 * pla.c — module PLA : tests sur l'état d'animation d'un acteur, propagation de sa transparence (feuilles).
 * EN: pla.c — PLA module: tests on an actor's animation state, propagation of its transparency (leaves).
 */
#include "pla.h"

/* Données 3D de l'acteur porté par le super-objet | EN: 3D data of the actor carried by the superobject */
#define PLA_M_3dData(hSO) (M_hEngineObject(hSO)->h_3dData)

/* 0x1901c0 : l'acteur joue-t-il l'action qui commence par cet état ?
 * EN: is the actor playing the action that starts with this state? */
ACP_tdxBool PLA_fn_bTestCurrentAction(HIE_tdstSuperObject *hSO, tdstState *hAction)
{
    return PLA_M_3dData(hSO)->h_FirstStateOfAction == hAction;
}

/* 0x18f9b0 : l'animation de l'état courant est-elle lissée ? (0 si l'état n'a pas d'animation)
 * EN: is the animation of the current state smoothed? (0 if the state has no animation) */
ACP_tdxBool PLA_fn_bTestIfActorIsInSmoothAnim(HIE_tdstSuperObject *hSO)
{
    tdstState *hState = PLA_M_3dData(hSO)->h_CurrentState;

    if (hState == NULL)
        return 0;
    return hState->p_stAnim->bIsInterAnim;
}

/* 0x18fa90 : fin d'action : fin d'état signalée et l'état voulu est atteint (état courant)
 * EN: end of action: end of state signaled and the wanted state is reached (current state) */
ACP_tdxBool PLA_fn_bTestIfEndOfAction(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);

    return h3dData->ucFlagEndState != 0 && h3dData->h_CurrentState == h3dData->h_WantedState;
}

/* 0x18fa30 */
ACP_tdxBool PLA_fn_bTestIfEndOfAnim(HIE_tdstSuperObject *hSO)
{
    return PLA_M_3dData(hSO)->ucFlagEndOfAnim != 0;
}

/* 0x1904b0 : nombre d'images de l'animation de l'état courant
 * EN: number of frames of the current state's animation */
ubiU16 PLA_fn_uwGetNbFrameInCurrAnim(HIE_tdstSuperObject *hSO)
{
    return PLA_M_3dData(hSO)->h_CurrentState->p_stAnim->uwNumberOfFrames;
}

/* 0x191ea0 : recopie la transparence de l'acteur (niveau et bit du masque d'affichage) sur les super-objets
 * de ses canaux actifs, sauf ceux qui gèrent leur transparence eux-mêmes. Niveau et masque de l'acteur sont
 * lus une fois avant la boucle.
 * EN: copies the actor's transparency (level and display mask bit) to the superobjects of its active channels,
 * except those that manage their transparency themselves. The actor's level and mask are read once before
 * the loop. */
void PLA_fn_vUpdateTransparencyForModules(HIE_tdstSuperObject *hSO)
{
    tdstEngineObject *p_stEngineObject = hSO->hLinkedObject;
    ubiS32 lDrawMask = hSO->lDrawModeMask;
    float fTransparency = hSO->fTransparenceLevel;
    ACP_tdxBool bTransparent = (lDrawMask & HIE_C_lDrawMask_Transparent) == HIE_C_lDrawMask_Transparent;
    tdstAChannel *hChannel;
    HIE_tdstSuperObject *hModule;

    for (hChannel = p_stEngineObject->h_3dData->hFirstActiveChannel; hChannel != NULL;
         hChannel = hChannel->hNextActiveChannel) {
        hModule = hChannel->hSuperObject;
        if ((hModule->ulFlags & HIE_C_Flag_NotAffectedByActorTransparency) == HIE_C_Flag_NotAffectedByActorTransparency)
            continue;
        hModule->fTransparenceLevel = fTransparency;
        if (bTransparent)
            hModule->lDrawModeMask |= HIE_C_lDrawMask_Transparent;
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
MAT_tdstTransformation *PLA_g_a_stMatrixHeap;   /* données+0x4550 */
MTH3D_tdstVector PLA_g_stLinearSpeedVector;   /* données+0x24a594 */
ubiU32 PLA_g_ulMaxSupObjUsed;   /* données+0x24adac */
ubiU32 PLA_g_ulNextFreeSupObj;   /* données+0x4558 */
ubiU32 PLA_g_ulRandomIndex;   /* données+0x24adb0 */
ubiU32 PLA_g_ulUnknown24ada8;   /* données+0x24ada8 */
#endif /* R3_NATIVE */
