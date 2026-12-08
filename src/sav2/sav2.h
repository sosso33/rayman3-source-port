/*
 * sav2.h — module SAV2 (sauvegardes de partie : liste des fichiers, valeurs sauvegardées).
 * Dispositions d'après les accès du code.
 */
#ifndef R3_SAV2_H
#define R3_SAV2_H

#include "../platform/r3_base.h"
#include "../gam/gam.h"
#include "../fil/fil_list.h"
#include "../platform/r3_port.h"
#include "../mmg/mmg.h"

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

/* Champ sauvegardé (élément de la liste SAV2_g_stList) */
typedef struct SAV2_tdstElement {
    struct SAV2_tdstElement *p_stNext;        /* +0x00 */
    struct SAV2_tdstElement *p_stPrev;        /* +0x04 */
    void *p_vFather;                          /* +0x08 */
    char *szName;                             /* +0x0c */
    ubiU8 ucFlags;                            /* +0x10 bits 0-3 : type (SAV2_C_eType…), SAV2_C_ucFlagPersistent */
    ubiU8 ucNumber;                           /* +0x11 nombre de valeurs */
    ubiU8 aUnknown12[2];
    union {                                   /* +0x14 valeur (une seule) ou tableau des valeurs */
        ubiU8 ucValue;
        ubiU16 uwValue;
        ubiU32 ulValue;
        MTH_tdxReal xValue;
        MTH3D_tdstVector *p_stVector;
        char *szString;
        ubiU8 *d_ucValues;
        ubiU16 *d_uwValues;
        ubiU32 *d_ulValues;
        MTH_tdxReal *d_xValues;
        MTH3D_tdstVector **d_p_stVectors;
        char **d_szStrings;
    } uValue;
} SAV2_tdstElement;
R3_CHECK_OFFSET(SAV2_tdstElement, uValue, 0x14);

#define SAV2_C_ucTypeMask 0x0f
#define SAV2_C_ucFlagPersistent 0x10            /* champ persistant (sinon : en attente, « pipeline »), supposé */

/* Liste des champs (SAV2_g_stList, vue partielle) */
typedef struct SAV2_tdstList {
    ubiU8 aUnknown000[0xe8];                  /* remis à zéro par SAV2_fn_vDeleteAllList */
    SAV2_tdstElement *p_stFirstElement;       /* +0xe8 */
    SAV2_tdstElement *p_stLastElement;        /* +0xec */
    ubiU32 ulNbElements;                      /* +0xf0 */
} SAV2_tdstList;

/* Ancre d'une liste de champs (p_vFather d'un champ : &SAV2_g_stList.p_stFirstElement) */
typedef struct SAV2_tdstAnchor {
    SAV2_tdstElement *p_stFirst;              /* +0x00 */
    SAV2_tdstElement *p_stLast;               /* +0x04 */
    ubiU32 ulNbElements;                      /* +0x08 */
} SAV2_tdstAnchor;
R3_CHECK_OFFSET(SAV2_tdstList, p_stFirstElement, 0xe8);


void SAV2_fn_vUpdateVibrations(void);
ACP_tdxBool SAV2_LastError(void);
char *SAV2_fn_p_szGetSaveNameOfSaveNumber(ubiU8 ucSave);
ubiU8 SAV2_fn_ucGetNumberOfExistingSave(void);
void SAV2_fn_vClearExistingSaveFileList(void);
ACP_tdxBool SAV2_fn_bEnoughDiskSpaceForSaveGame(char *p_szPath, ubiU32 ulSize);
ubiS32 SAV2_fn_eGiveElementTypeFromAIType(ubiS32 eAIType);
void SAV2_fn_vSetValueForSave(char *p_szName, SAV2_tdstAIValue *p_stValue);
void SAV2_fn_vSetValueInPipeline(char *p_szName, SAV2_tdstAIValue *p_stValue);
void SAV2_fn_xGetASingleValue(char *p_szName, void *p_vValue);
void SAV2_fn_vSetASingleValue(char *p_szName, void *p_vValue);
void SAV2_fn_vDesInit(void);
void SAV2_fn_vDeleteAllList(void);
void SAV2_fn_vDeletePipelineElement(char *szName);
void SAV2_fn_vDeleteAllPipeline(void);
void SAV2_fn_vDeleteAField(char *szName);
ACP_tdxBool SAV2_fn_bIsExist(char *szName);
ACP_tdxBool SAV2_fn_bActualizeExistingSave(void);
void SAV2_fn_vFindGoodTypeAndOptionsFromString(char *szString, ubiS32 *p_eDataType, ubiU8 *p_ucSave,
                                               ubiU8 *p_ucPersistent);

/* Fonctions du module pas encore recompilées */
void SAV2_fn_vDeclareAField(char *p_szName, ubiS32 eDataType, ubiU32 ulNumber, ubiU8 ucSave, ubiU8 ucPersistent);
void SAV2_fn_vSetAValueAtIndex(char *p_szName, ubiU32 ulIndex, void *p_vValue);
void SAV2_fn_vFreeAnElement(SAV2_tdstElement *p_stElement);

void SAV2_fn_xGetAValueAtIndex(char *p_szName, ubiU32 ulIndex, tdstGetSetParam *p_stValue);

/* Fonctions d'autres modules pas encore recompilées */
char *fn_szGetSaveGameDataPath(void);
char *fn_szGetStringFromTextOrStringParam(tdstGetSetParam *p_stParam);
void IPT_fn_vResumeAllConstantFFBEffectForAllDevices(ubiU32 ulDevices);
void IPT_fn_vPauseAllConstantFFBEffectForAllDevices(ubiU32 ulDevices);

#endif
