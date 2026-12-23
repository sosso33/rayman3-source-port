/*
 * erm.h — module Erm (gestionnaire d'erreurs d'ACP) : dernière erreur de chaque canal, boîte de message.
 * Le reste du module (inscription des modules, fenêtre, fonction de sortie) est dans src/ai_interp/misc.c, avec
 * la même vue Erm_tdstLastError.
 * Les fonctions d'affichage (Erm_fn_v_PrintErrMsg…) sont vides dans cette version.
 *
 * EN: erm.h — Erm module (ACP error manager): last error of each channel, message box.
 * The rest of the module (module registration, window, exit function) is in src/ai_interp/misc.c, with the
 * same Erm_tdstLastError view.
 * The display functions (Erm_fn_v_PrintErrMsg…) are empty in this version.
 */
#ifndef R3_ERM_H
#define R3_ERM_H

#include "../platform/r3_base.h"
#include "../platform/r3_port.h"

#define Erm_C_ucNbOfErrorChannel 3

/* Dernière erreur d'un canal (8 octets) ; uwErrorNumber nul : entrée libre
 * EN: Last error of a channel (8 bytes); uwErrorNumber zero: free entry */
typedef struct Erm_tdstLastError {
    ubiU16 uwErrorNumber;                    /* +0x00 */
    ubiU8 ucModuleId;                        /* +0x02 */
    ubiU8 ucPad03;
    ubiU32 ulChannel;                        /* +0x04 */
} Erm_tdstLastError;
R3_CHECK_OFFSET(Erm_tdstLastError, ulChannel, 0x04);

void Erm_fn_v_PrintErrMsgWithPersonalMsg(char *szHeader, char *szMessage, char *szPersonalMsg);
void Erm_fn_v_PrintErrMsg(char *szHeader, char *szMessage);
void Erm_fn_v_Printsz(char *szString);
void Erm_fn_v_UpdateLastError(ubiU16 uwFatalErrorLast, ubiU8 ucModuleId, ubiU32 ulChannel, ubiU16 uwErrorNumber,
                              ubiS32 lDebugLevel, ubiU8 ucOpenInfoWindow, ubiU8 ucStopForDebug,
                              char *szPersonalMsg);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
ubiU16 Erm_fn_uwCheckError(ubiU8 ucModuleId, ubiU32 ulChannel);
ubiS32 Erm_fn_iMessageBox(char *szText, char *szTitle, ubiU32 ulStyle);

/* --- autres modules --- | EN: --- other modules --- */
void GLI_DRV_vClearDevice(ubiS32 bZBuffer, ubiS32 bColor, ubiU32 ulColor);
void GLI_DRV_vFlipDeviceWithSyncro(void);
ACP_tdxBool TXT_vAfficheSimple2(char *p_szText, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xSize, ubiU32 ulColor);
void IPT_fn_vReadInput(ubiU32 ulTime);

#endif
