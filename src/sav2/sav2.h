/*
 * sav2.h — module SAV2 (sauvegardes de partie : liste des fichiers, valeurs sauvegardées).
 * Dispositions d'après les accès du code.
 * EN: sav2.h — SAV2 module (game saves: list of files, saved values).
 * Layouts based on the code's accesses.
 */
#ifndef R3_SAV2_H
#define R3_SAV2_H

#include "../platform/r3_base.h"
#include "../gam/gam.h"
#include "../fil/fil_list.h"
#include "../platform/r3_port.h"
#include "../mmg/mmg.h"

/* Variable d'IA à sauvegarder : paramètre de l'IA (tdstGetSetParam ; seul le type, eType, est lu ici). Une vue
 * partielle (12 octets inconnus puis le type) lisait le type au décalage 32 bits +0x0c : en natif il est à +0x10
 * (l'union contient un pointeur), le type lu valait 0 et les champs déclarés par valeur (« save max life »…)
 * étaient écrits avec le type « inconnu », sans valeur.
 * EN: AI variable to save: AI parameter (tdstGetSetParam; only the type, eType, is read here). A partial view
 * (12 unknown bytes then the type) read the type at the 32-bit offset +0x0c: in native it is at +0x10 (the
 * union contains a pointer), the type read was 0 and the fields declared by value ("save max life"…) were
 * written with the "unknown" type, without value. */
typedef tdstGetSetParam SAV2_tdstAIValue;

/* Types de données de sauvegarde (SAV2_tdeDataType, noms supposés)
 * EN: Save data types (SAV2_tdeDataType, names assumed) */
#define SAV2_C_eTypeUnknown 0
#define SAV2_C_eTypeByte 1
#define SAV2_C_eTypeShort 2
#define SAV2_C_eTypeLong 3
#define SAV2_C_eTypeReal 4
#define SAV2_C_eTypeVector 5
#define SAV2_C_eTypePointer 6

/* Champ sauvegardé (élément de la liste SAV2_g_stList) | EN: Saved field (element of the SAV2_g_stList list) */
typedef struct SAV2_tdstElement {
    struct SAV2_tdstElement *p_stNext;        /* +0x00 */
    struct SAV2_tdstElement *p_stPrev;        /* +0x04 */
    void *p_vFather;                          /* +0x08 */
    char *szName;                             /* +0x0c */
    ubiU8 ucFlags;                            /* +0x10 bits 0-3 : type (SAV2_C_eType…), SAV2_C_ucFlagPersistent
                                               * EN: +0x10 bits 0-3: type (SAV2_C_eType…), SAV2_C_ucFlagPersistent */
    ubiU8 ucNumber;                           /* +0x11 nombre de valeurs | EN: +0x11 number of values */
    ubiU8 aUnknown12[2];
    union {                                   /* +0x14 valeur (une seule) ou tableau des valeurs
                                               * EN: +0x14 value (a single one) or array of the values */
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
#define SAV2_C_ucFlagPersistent 0x10            /* posé par ucSave et par ucPersistent : un champ sans ce bit est
                                                   libéré par SAV2_fn_vDeleteAllPipeline (« en attente »)
                                                   EN: set by ucSave and by ucPersistent: a field without this bit is
                                                   freed by SAV2_fn_vDeleteAllPipeline ("pending") */
#define SAV2_C_ucFlagOnDisk 0x20                /* posé par ucPersistent : champ écrit dans le fichier .sav (et
                                                   remplacé par celui du fichier au chargement)
                                                   EN: set by ucPersistent: field written in the .sav file (and
                                                   replaced by that of the file on loading) */

/* En-tête de la sauvegarde : options et progression, 232 octets, en tête de SAV2_g_stList et du fichier décodé.
 * Nom d'origine SAV2_tdstHeader (gabarit de byte-swap du portage Mac, include/r3_templates.json) ; noms du gabarit
 * entre crochets. Sur disque : petit-boutiste (voir docs/format_sauvegarde.md).
 * EN: Header of the save: options and progress, 232 bytes, at the head of SAV2_g_stList and of the decoded
 * file. Original name SAV2_tdstHeader (byte-swap template of the Mac port, include/r3_templates.json);
 * template names in brackets. On disk: little-endian (see docs/format_sauvegarde.md). */
#define SAV2_C_lNbRedefKeys 13
#define SAV2_C_lNbEnvironments 10                /* environnement 0 : total ; 1 à 9 : les mondes
                                                  * EN: environment 0: total; 1 to 9: the worlds */
typedef struct SAV2_tdstFixedData {
    ubiU32 a20_ulEnvScore[20];                /* +0x00 [aEnvValue] tdstEnvironmentValue[10] = {ulNbCage, ulScore} ;
                                                 recopié dans M2D_g_a_stEnvScore
                                                 EN: +0x00 [aEnvValue] tdstEnvironmentValue[10] = {ulNbCage,
                                                 ulScore};
                                                 copied into M2D_g_a_stEnvScore */
    ubiU32 a4_ulEndCodeInfo[4];               /* +0x50 [aForKeyAlgo] recopié dans M2D_g_a4_ulEndCodeInfo
                                               * EN: +0x50 [aForKeyAlgo] copied into M2D_g_a4_ulEndCodeInfo */
    ubiU32 ulEndOfGame;                       /* +0x60 [EndOfGameIsDone] */
    ubiS32 lMaxEnvNumber;                     /* +0x64 [MaxIndCurrentEnv] */
    /* +0x68 [stMenuOptions] SAV2_MenuOptionHeader (64 octets)
     * EN: +0x68 [stMenuOptions] SAV2_MenuOptionHeader (64 bytes) */
    MTH_tdxReal xCenteringX;                  /* +0x68 [fCenteringX] écrit 0, remis à 0 au chargement
                                               * EN: +0x68 [fCenteringX] written 0, reset to 0 on loading */
    MTH_tdxReal xCenteringY;                  /* +0x6c [fCenteringY] idem | EN: +0x6c [fCenteringY] likewise */
    ubiU8 bWideScreen;                        /* +0x70 [bWideScreen] idem | EN: +0x70 [bWideScreen] likewise */
    ubiS8 cVibrations;                        /* +0x71 [bVibration] SAV2_g_bVibrationsEnabled */
    ubiS8 cPadInvertAxis1;                    /* +0x72 [bInversionHor] IPT_g_lPadInvertAxis1 */
    ubiS8 cPadInvertAxis0;                    /* +0x73 [bInversionVert] IPT_g_lPadInvertAxis0 */
    ubiS16 a13_swRedefKey[SAV2_C_lNbRedefKeys]; /* +0x74 [aswRedefinedKey] touches redéfinies
                                                 * EN: +0x74 [aswRedefinedKey] redefined keys */
    ubiS16 a13_swRedefPad[SAV2_C_lNbRedefKeys]; /* +0x8e [aswRedefinedPad] boutons de manette redéfinis
                                                 * EN: +0x8e [aswRedefinedPad] redefined gamepad buttons */
    ubiU32 ulWarnedUserAboutAutoSave;         /* +0xa8 [ulWarnedUserAboutAutoSave] SAV2_g_ulWarnedUserAboutAutoSave */
    ubiS32 bInRevisitMode;                    /* +0xac [RevisitMode] */
    ubiU32 ulRevisitScore;                    /* +0xb0 [RevisitEnvScore] */
    ubiU32 ulTotalScore;                      /* +0xb4 [RevisitGlobalScore] */
    ubiS32 lCurrentEnvNumber;                 /* +0xb8 [RevisitEnvironment] (aussi environnement courant)
                                               * EN: +0xb8 [RevisitEnvironment] (also current environment) */
    ubiU32 ulRevisitOriginEnvironment;        /* +0xbc [RevisitOriginEnvironment] M2D_g_ulRevisitOriginEnvironment */
    union {
        char szLevelName[20];                 /* +0xc0 [szLevelName] niveau chargé à la reprise (GAM_g_szSaveLevelName)
                                               * EN: +0xc0 [szLevelName] level loaded on resume
                                               * (GAM_g_szSaveLevelName) */
        ubiU8 aUnknownC0[20];                 /* (ancien nom, encore employé par src/ai_engine/menu2d.c)
                                               * EN: (old name, still used by src/ai_engine/menu2d.c) */
    };
    char szGameName[0xe8 - 0xd4];             /* +0xd4 [szLevelNameAfterRevisit] GAM_g_szPlayerGameName */
} SAV2_tdstFixedData;
typedef SAV2_tdstFixedData SAV2_tdstHeader;
R3_CHECK_OFFSET(SAV2_tdstFixedData, a13_swRedefPad, 0x8e);
R3_CHECK_OFFSET(SAV2_tdstFixedData, ulWarnedUserAboutAutoSave, 0xa8);
R3_CHECK_OFFSET(SAV2_tdstFixedData, szLevelName, 0xc0);
R3_CHECK_OFFSET(SAV2_tdstFixedData, szGameName, 0xd4);
_Static_assert(sizeof(SAV2_tdstFixedData) == 0xe8, "SAV2_tdstFixedData");

/* Liste des champs (SAV2_g_stList, vue partielle) | EN: List of fields (SAV2_g_stList, partial view) */
typedef struct SAV2_tdstList {
    SAV2_tdstFixedData stFixed;               /* +0x00 remis à zéro par SAV2_fn_vDeleteAllList
                                               * EN: +0x00 reset to zero by SAV2_fn_vDeleteAllList */
    SAV2_tdstElement *p_stFirstElement;       /* +0xe8 */
    SAV2_tdstElement *p_stLastElement;        /* +0xec */
    ubiU32 ulNbElements;                      /* +0xf0 */
} SAV2_tdstList;

/* Ancre d'une liste de champs (p_vFather d'un champ : &SAV2_g_stList.p_stFirstElement)
 * EN: Anchor of a field list (p_vFather of a field: &SAV2_g_stList.p_stFirstElement) */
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

/* Fonctions du module pas encore recompilées | EN: Functions of the module not yet rewritten */
void SAV2_fn_vDeclareAField(char *p_szName, ubiS32 eDataType, ubiU32 ulNumber, ubiU8 ucSave, ubiU8 ucPersistent);
void SAV2_fn_vSetAValueAtIndex(char *p_szName, ubiU32 ulIndex, void *p_vValue);
void SAV2_fn_vFreeAnElement(SAV2_tdstElement *p_stElement);

void SAV2_fn_xGetAValueAtIndex(char *p_szName, ubiU32 ulIndex, tdstGetSetParam *p_stValue);

/* Fonctions d'autres modules pas encore recompilées | EN: Functions of other modules not yet rewritten */
char *fn_szGetSaveGameDataPath(void);
char *fn_szGetStringFromTextOrStringParam(tdstGetSetParam *p_stParam);
void IPT_fn_vResumeAllConstantFFBEffectForAllDevices(ubiU32 ulDevices);
void IPT_fn_vPauseAllConstantFFBEffectForAllDevices(ubiU32 ulDevices);

#endif
