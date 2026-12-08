/*
 * sons.c — procédures de l'IA sur la musique : emplacements de marqueurs de musique.
 */
#include "ai_fn1.h"
#include "../platform/r3_port.h"

#define AI_C_eProcMusicMarkerSlotClear 812    /* efface le nom d'un emplacement de marqueur (supposé) */
#define AI_C_uwErmBadProcedureId 40           /* identifiant de procédure inattendu (supposé) */

/* 0x4c160 — procédure 812 : vide le nom de l'emplacement de marqueur de musique n (de 1 au nombre
 * d'emplacements) ; un autre identifiant est une erreur de l'IA */
tdstNodeInterpret *fn_p_stMusicMarkerSlotControlProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    ubiS32 lSlot;

    if (p_stNode[-1].lParam != AI_C_eProcMusicMarkerSlotClear) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadProcedureId, NULL);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lSlot = stParam.uParam.lValue - 1;
    if (lSlot < SND_fn_iGetNbMusicMarkerSlots() && lSlot >= 0)
        strcpy((char *)SND_fn_p_stGetMusicMarkerSlots()[lSlot].lMarker, "");
    return p_stNode;
}
