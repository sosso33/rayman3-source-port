/*
 * ani.c — module ANI : gel et dégel de l'animation d'un acteur (cadence d'images nulle = animation figée).
 * EN: ani.c — ANI module: freezing and unfreezing an actor's animation (zero frame rate = frozen animation).
 */
#include "ani.h"

/* 0x18e4b0 : dégèle l'animation figée : cadence de l'état courant, et reprise à l'image suivante
 * EN: unfreezes the frozen animation: rate of the current state, and resume at the next frame */
void ANI_fn_vUnFreeze(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = M_hEngineObject(hSO)->h_3dData;

    if (h3dData->ucFrameRate != 0)
        return;
    fn_v3dDataSetFrameRate(h3dData, (ubiU8)fn_scGetSpeedInState(h3dData->h_CurrentState));
    PLA_fn_vSetCurrFrame(hSO, (ubiS16)((ubiU16)R3_FloatToS32(h3dData->xCurrentFrame) + 1));
}

/* 0x18e570 : gèle l'animation (cadence nulle), si elle tourne
 * EN: freezes the animation (zero rate), if it is running */
void ANI_fn_vFreeze(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = M_hEngineObject(hSO)->h_3dData;

    if (h3dData->ucFrameRate != 0)
        fn_v3dDataSetFrameRate(h3dData, 0);
}
