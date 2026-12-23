/*
 * gam.h — module GAM (objets moteur des acteurs, liens de super-objets, événements).
 * Types de l'objet moteur et de ses blocs : gam_object.h ; structure moteur : gam_engine_struct.h.
 * Dispositions d'après les accès du code ; seuls les champs utilisés par les fonctions recompilées sont nommés.
 *
 * EN: gam.h — GAM module (actor engine objects, superobject links, events).
 * Types of the engine object and its blocks: gam_object.h; engine structure: gam_engine_struct.h.
 * Layouts from the code's accesses; only the fields used by the rewritten functions are named.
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

/* ---- Fonctions d'autres modules pas encore recompilées ----
 * EN: ---- Functions of other modules not yet rewritten ---- */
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

/* ---- gam_load.c (lot jeu) : chargement, fichier Ubi.ini, paramètres de la ligne de commande ----
 * EN: ---- gam_load.c (game batch): loading, Ubi.ini file, command line parameters ---- */
void GAM_fn_vEnterTransitionCriticalSection(void);
void GAM_fn_vLeaveTransitionCriticalSection(void);
void GAM_fn_vSetLoadingLevel(char *szName);
void GAM_fn_vInitLoadingLevels(void);
char *GAM_GetCDLabel(void);
void GAM_fn_vWriteStringInUbiIniFile(char *szSection, char *szKey, char *szValue);
void GAM_fn_vReadStringInUbiIniFile(char *szSection, char *szKey, ubiS32 lSize, char *szResult);
void GAM_fn_vTreatExeParameters(void);
void *fn_hGetMainThreadHandle(void);
char *fn_szGetExeCommandLine(void);
ubiS32 GLI_fnl_InitDll(void);
void fn_vSetGameDataPath(char *szPath);
ubiS32 Erm_fn_iMessageBox(char *szText, char *szTitle, ubiU32 ulStyle);

#endif
