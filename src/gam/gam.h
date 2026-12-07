/*
 * gam.h — module GAM (objets moteur des acteurs, liens de super-objets, événements).
 * Types de l'objet moteur et de ses blocs : gam_object.h ; structure moteur : gam_engine_struct.h.
 * Dispositions d'après les accès du code ; seuls les champs utilisés par les fonctions recompilées sont nommés.
 */
#ifndef R3_GAM_H
#define R3_GAM_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../gld/gld.h"
#include "gam_object.h"
#include "gam_engine_struct.h"

ubiS32 GAM_AlreadyReferencedInSOLinks(tdstSuperObjectLinks *p_stLinks, void *hObject);
ubiU8 GAM_MultiVP_fn_ucGetMaxNumberOfPlayers(void);
HIE_tdstSuperObject *GAM_fn_hGetCurrentSector(HIE_tdstSuperObject *hCharacter);
ubiU8 GAM_fn_ucGetFirstCallOfEvent(tdstEvent *p_stEvent);
ubiU8 GAM_fn_ucGetTypeOfEvent(tdstEvent *p_stEvent);

/* ---- Fonctions d'autres modules pas encore recompilées ---- */
ubiS32 fn_lGetTransitionBloc(void);
void HMU_fn_vSetMemoriesInFixMode(void);
void HMU_fn_vSetMemoriesInLevelMode(void);
void HMU_fn_vSetMemoriesInTransition1Mode(void);
void HMU_fn_vSetMemoriesInTransition2Mode(void);
ubiU8 HMU_fn_ucGetFixNormalMemoryBlock(void);
ubiU8 HMU_fn_ucGetLevelNormalMemoryBlock(void);
ubiU8 HMU_fn_ucGetTransition1NormalMemoryBlock(void);
ubiU8 HMU_fn_ucGetTransition2NormalMemoryBlock(void);
void GLI_vSignalCurrentMemoryChannel(ubiU8 ucChannel);

#endif
