/*
 * gam.c — module GAM : accesseurs feuilles (secteur courant, liens de super-objets, événements).
 * Commentaire avant chaque fonction : décalages des copies d'origine dans la section de code du fragment Mac.
 * EN: gam.c — GAM module: leaf accessors (current sector, superobject links, events).
 * Comment before each function: offsets of the original copies in the code section of the Mac fragment.
 */
#include "gam.h"

/* 0x1b7800 : rang (à partir de 1) de hObject parmi les objets liés, 0 s'il n'y figure pas
 * EN: rank (from 1) of hObject among the linked objects, 0 if it is not there */
ubiS32 GAM_AlreadyReferencedInSOLinks(tdstSuperObjectLinks *p_stLinks, void *hObject)
{
    ubiU32 ulNb = p_stLinks->ulNbLinkedObjects;
    ubiU32 i;

    for (i = 0; i < ulNb; i++) {
        if (p_stLinks->d_hLinkedObj[i] == hObject)
            return (ubiS32)i + 1;
    }
    return 0;
}

/* 0x1b3020 */
ubiU8 GAM_MultiVP_fn_ucGetMaxNumberOfPlayers(void)
{
    return GAM_C_ucMaxNumberOfPlayers;
}

/* 0x1886e0 : secteur où se trouve un acteur ; NULL si le super-objet n'est pas un acteur ou n'a pas d'infos de
 * secteur
 * EN: sector where an actor is; NULL if the superobject is not an actor or has no sector info */
HIE_tdstSuperObject *GAM_fn_hGetCurrentSector(HIE_tdstSuperObject *hCharacter)
{
    tdstSectInfo *p_stSectInfo;

    if (hCharacter->ulTypeOfLinkedObject != HIE_C_ulActor)
        return NULL;
    p_stSectInfo = M_hEngineObject(hCharacter)->h_SectInfo;
    if (p_stSectInfo == NULL)
        return NULL;
    return p_stSectInfo->hCurrentSector;
}

/* 0x195210 */
ubiU8 GAM_fn_ucGetFirstCallOfEvent(tdstEvent *p_stEvent)
{
    return p_stEvent->p_stDescription->ucFirstCall;
}

/* 0x195260 */
ubiU8 GAM_fn_ucGetTypeOfEvent(tdstEvent *p_stEvent)
{
    return p_stEvent->p_stDescription->ucTypeOfEvent;
}
