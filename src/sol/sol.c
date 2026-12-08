/*
 * sol.c — module SOL.
 */
#include "sol.h"

/* 0x1b7490 : entrée SOL rattachée au super-objet hSO (table de la structure moteur), NULL si aucune */
SOL_tdstSOL *SOL_SearchSOLFromSPO(HIE_tdstSuperObject *hSO)
{
    SOL_tdstSOL **d_p_stSOL = GAM_g_stEngineStructure.d_p_stSOL;
    ubiU32 ulCount;

    for (ulCount = GAM_g_stEngineStructure.ulNbSOL; ulCount != 0; ulCount--, d_p_stSOL++) {
        if ((*d_p_stSOL)->hSuperObject == hSO)
            return *d_p_stSOL;
    }
    return NULL;
}
