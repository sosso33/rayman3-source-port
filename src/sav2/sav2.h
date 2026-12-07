/*
 * sav2.h — module SAV2 (sauvegardes de partie : liste des fichiers, valeurs sauvegardées).
 * Dispositions d'après les accès du code.
 */
#ifndef R3_SAV2_H
#define R3_SAV2_H

#include "../platform/r3_base.h"
#include "../gam/gam.h"
#include "../fil/fil_list.h"

/* Variable d'IA à sauvegarder (vue partielle : seul le type est lu) */
typedef struct SAV2_tdstAIValue {
    ubiU8 aUnknown00[0x0c];
    ubiS32 eVariableType;                     /* +0x0c tdeVariableType */
} SAV2_tdstAIValue;

/* Types de données de sauvegarde (SAV2_tdeDataType, noms supposés) */
#define SAV2_C_eTypeUnknown 0
#define SAV2_C_eTypeByte 1
#define SAV2_C_eTypeShort 2
#define SAV2_C_eTypeLong 3
#define SAV2_C_eTypeReal 4
#define SAV2_C_eTypeVector 5
#define SAV2_C_eTypePointer 6

typedef struct tdstBlockInfoPriv_ tdstBlockInfoPriv_;

void SAV2_fn_vUpdateVibrations(void);
ACP_tdxBool SAV2_LastError(void);
char *SAV2_fn_p_szGetSaveNameOfSaveNumber(ubiU8 ucSave);
ubiU8 SAV2_fn_ucGetNumberOfExistingSave(void);
void SAV2_fn_vClearExistingSaveFileList(void);
ACP_tdxBool SAV2_fn_bEnoughDiskSpaceForSaveGame(char *p_szPath, ubiU32 ulSize);
ubiS32 SAV2_fn_eGiveElementTypeFromAIType(ubiS32 eAIType);
void SAV2_fn_vSetValueForSave(char *p_szName, SAV2_tdstAIValue *p_stValue);
void SAV2_fn_vSetValueInPipeline(char *p_szName, SAV2_tdstAIValue *p_stValue);
void *SAV2_fn_xGetASingleValue(char *p_szName, void *p_vValue);
void SAV2_fn_vSetASingleValue(char *p_szName, void *p_vValue);
void SAV2_fn_vDesInit(void);

/* Fonctions du module pas encore recompilées */
void SAV2_fn_vDeclareAField(char *p_szName, ubiS32 eDataType, ubiU32 ulNumber, ubiU8 ucSave, ubiU8 ucPersistent);
void SAV2_fn_vSetAValueAtIndex(char *p_szName, ubiU32 ulIndex, void *p_vValue);
void *SAV2_fn_xGetAValueAtIndex(char *p_szName, ubiU32 ulIndex, void *p_vValue);

/* Fonctions d'autres modules pas encore recompilées */
void IPT_fn_vResumeAllConstantFFBEffectForAllDevices(ubiU32 ulDevices);
void IPT_fn_vPauseAllConstantFFBEffectForAllDevices(ubiU32 ulDevices);
void Mmg_fn_vDeleteBlock(ubiU8 ucModule, ubiU8 ucBlock, tdstBlockInfoPriv_ *p_stBlockInfo);

#endif
