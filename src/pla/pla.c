/*
 * pla.c — module PLA : tests sur l'état d'animation d'un acteur, propagation de sa transparence (feuilles).
 */
#include "pla.h"

/* Données 3D de l'acteur porté par le super-objet */
#define PLA_M_3dData(hSO) (((PLA_tdstEngineObject_ *)(hSO)->hLinkedObject)->h3dData)

/* 0x1901c0 : l'acteur joue-t-il l'action qui commence par cet état ? */
ACP_tdxBool PLA_fn_bTestCurrentAction(HIE_tdstSuperObject *hSO, tdstState *hAction)
{
    return PLA_M_3dData(hSO)->h_FirstStateOfAction == hAction;
}

/* 0x18f9b0 : l'animation de l'état courant est-elle lissée ? (0 si l'état n'a pas d'animation) */
ACP_tdxBool PLA_fn_bTestIfActorIsInSmoothAnim(HIE_tdstSuperObject *hSO)
{
    tdstState *hState = PLA_M_3dData(hSO)->h_CurrentState;

    if (hState == NULL)
        return 0;
    return hState->p_stAnim->bSmoothAnim;
}

/* 0x18fa90 : fin d'action : fin d'état signalée et l'état voulu est atteint (état courant) */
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

/* 0x1904b0 : nombre d'images de l'animation de l'état courant */
ubiU16 PLA_fn_uwGetNbFrameInCurrAnim(HIE_tdstSuperObject *hSO)
{
    return PLA_M_3dData(hSO)->h_CurrentState->p_stAnim->uwNumberOfFrames;
}

/* 0x191ea0 : recopie la transparence de l'acteur (niveau et bit du masque d'affichage) sur les super-objets
 * de ses canaux actifs, sauf ceux qui gèrent leur transparence eux-mêmes. Niveau et masque de l'acteur sont
 * lus une fois avant la boucle. */
void PLA_fn_vUpdateTransparencyForModules(HIE_tdstSuperObject *hSO)
{
    PLA_tdstEngineObject_ *p_stEngineObject = hSO->hLinkedObject;
    ubiS32 lDrawMask = hSO->lDrawModeMask;
    float fTransparency = hSO->fTransparenceLevel;
    ACP_tdxBool bTransparent = (lDrawMask & HIE_C_lDrawMask_Transparent) == HIE_C_lDrawMask_Transparent;
    PLA_tdstChannel_ *hChannel;
    HIE_tdstSuperObject *hModule;

    for (hChannel = p_stEngineObject->h3dData->hFirstActiveChannel; hChannel != NULL;
         hChannel = hChannel->hNextActiveChannel) {
        hModule = hChannel->hSuperObject;
        if ((hModule->ulFlags & HIE_C_Flag_NotAffectedByActorTransparency) == HIE_C_Flag_NotAffectedByActorTransparency)
            continue;
        hModule->fTransparenceLevel = fTransparency;
        if (bTransparent)
            hModule->lDrawModeMask |= HIE_C_lDrawMask_Transparent;
    }
}
