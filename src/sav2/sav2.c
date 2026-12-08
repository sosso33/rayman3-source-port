/*
 * sav2.c — module SAV2 : liste des sauvegardes existantes, déclaration de valeurs à sauvegarder.
 * Globales : src/sav2/globals.tsv.
 */
#include "sav2.h"

extern ubiS32 SAV2_g_bVibrationsEnabled;
extern ubiU8 SAV2_g_ucModuleId;
extern FIL_tdstFileNameList_ *SAV2_g_p_stExistingSaveFiles;
extern ubiU8 SAV2_g_ucLastError;
extern tdstBlockInfoPriv *MMG_g_a_p_stBlockInfoPriv[];

/* 0x19e640 : relance ou suspend les effets de retour de force selon l'option */
void SAV2_fn_vUpdateVibrations(void)
{
    if (SAV2_g_bVibrationsEnabled != 0)
        IPT_fn_vResumeAllConstantFFBEffectForAllDevices(GAM_g_stEngineStructure.ulCurrentTimerCount);
    else
        IPT_fn_vPauseAllConstantFFBEffectForAllDevices(GAM_g_stEngineStructure.ulCurrentTimerCount);
}

/* 0x19e6b0 : vrai si la dernière opération n'a pas signalé d'erreur */
ACP_tdxBool SAV2_LastError(void)
{
    return SAV2_g_ucLastError == 0;
}

/* Nombre de sauvegardes trouvées (sur 8 bits) */
static ubiU8 SAV2_fn_ucCountSaves(void)
{
    if (SAV2_g_p_stExistingSaveFiles == NULL)
        return 0;
    return (ubiU8)FIL_M_ulGetNumberOfFiles(SAV2_g_p_stExistingSaveFiles);   /* FIL_fn_ulGetNumberOfFiles */
}

/* 0x19e6f0 : nom du fichier de la sauvegarde de rang ucSave (NULL au-delà) */
char *SAV2_fn_p_szGetSaveNameOfSaveNumber(ubiU8 ucSave)
{
    FIL_tdstFileNameListElement_ *p_stFile;
    ubiU32 i;

    if (ucSave >= SAV2_fn_ucCountSaves())
        return NULL;
    p_stFile = SAV2_g_p_stExistingSaveFiles->p_stFirst;
    for (i = 0; i < ucSave; i++)
        p_stFile = p_stFile->p_stNext;
    return p_stFile->p_szFileName;
}

/* 0x19e7f0 */
ubiU8 SAV2_fn_ucGetNumberOfExistingSave(void)
{
    return SAV2_fn_ucCountSaves();
}

/* 0x19e940 */
void SAV2_fn_vClearExistingSaveFileList(void)
{
    if (SAV2_g_p_stExistingSaveFiles != NULL)
        FIL_M_vDestroySearchedFile(SAV2_g_p_stExistingSaveFiles);   /* corps de FIL_fn_vDestroySearchedFile (voir fil_list.h) */
    SAV2_g_p_stExistingSaveFiles = NULL;
}

/* 0x1a0f50 : la place n'est pas vérifiée sur Mac : vrai dès qu'un chemin est donné */
ACP_tdxBool SAV2_fn_bEnoughDiskSpaceForSaveGame(char *p_szPath, ubiU32 ulSize)
{
    (void)ulSize;
    return p_szPath != NULL;
}

/* 0x1a2280 : type de donnée de sauvegarde correspondant à un type de variable d'IA */
ubiS32 SAV2_fn_eGiveElementTypeFromAIType(ubiS32 eAIType)
{
    switch (eAIType) {
    case 1:
    case 2:
    case 3:
        return SAV2_C_eTypeByte;
    case 4:
    case 5:
        return SAV2_C_eTypeShort;
    case 6:
    case 7:
        return SAV2_C_eTypeLong;
    case 8:
        return SAV2_C_eTypeReal;
    case 21:
        return SAV2_C_eTypeVector;
    case 9:
    case 36:
        return SAV2_C_eTypePointer;
    default:
        return SAV2_C_eTypeUnknown;
    }
}

/* 0x1a0fa0 : déclare un champ sauvegardé (persistant) et lui donne la valeur */
void SAV2_fn_vSetValueForSave(char *p_szName, SAV2_tdstAIValue *p_stValue)
{
    SAV2_fn_vDeclareAField(p_szName, SAV2_fn_eGiveElementTypeFromAIType(p_stValue->eVariableType), 1, 1, 1);
    SAV2_fn_vSetAValueAtIndex(p_szName, 0, p_stValue);
}

/* 0x1a1040 : idem, champ non persistant (supposé) */
void SAV2_fn_vSetValueInPipeline(char *p_szName, SAV2_tdstAIValue *p_stValue)
{
    SAV2_fn_vDeclareAField(p_szName, SAV2_fn_eGiveElementTypeFromAIType(p_stValue->eVariableType), 1, 1, 0);
    SAV2_fn_vSetAValueAtIndex(p_szName, 0, p_stValue);
}

/* 0x1a10e0 — rien d'utile dans r3 (reste de SAV2_fn_xGetAValueAtIndex) */
void SAV2_fn_xGetASingleValue(char *p_szName, void *p_vValue)
{
    SAV2_fn_xGetAValueAtIndex(p_szName, 0, p_vValue);
}

/* 0x1a1140 */
void SAV2_fn_vSetASingleValue(char *p_szName, void *p_vValue)
{
    SAV2_fn_vSetAValueAtIndex(p_szName, 0, p_vValue);
}

/* 0x1a2670 : libère le bloc mémoire du module */
void SAV2_fn_vDesInit(void)
{
    Mmg_fn_vDeleteBlock(0, SAV2_g_ucModuleId, MMG_g_a_p_stBlockInfoPriv[SAV2_g_ucModuleId]);
}

/* ===================================================================================================== *
 * Liste des champs sauvegardés, lecture d'une valeur, fichiers de sauvegarde (lot jeu)
 * ===================================================================================================== */

extern SAV2_tdstList SAV2_g_stList;

/* Types de tdstGetSetParam rendus pour chaque type de champ (valeurs de tdstGetSetParam.eType) */
#define SAV2_C_eGetSetTypeUnsignedByte 3      /* (AI_C_eGetSetTypeFrequency dans ai.h, supposé) */
#define SAV2_C_eGetSetTypeUnsignedShort 5     /* (supposé) */

/* Champ de nom szName (sans casse), NULL si absent */
static SAV2_tdstElement *SAV2_fn_p_stFindElement(char *szName)
{
    SAV2_tdstElement *p_stElement;

    for (p_stElement = SAV2_g_stList.p_stFirstElement; p_stElement != NULL; p_stElement = p_stElement->p_stNext)
        if (stricmp(p_stElement->szName, szName) == 0)
            return p_stElement;
    return NULL;
}

/* 0x1a1970 — vide l'en-tête de la liste puis libère tous les champs */
void SAV2_fn_vDeleteAllList(void)
{
    SAV2_tdstElement *p_stElement;
    SAV2_tdstElement *p_stNext;

    memset(&SAV2_g_stList, 0, sizeof(SAV2_g_stList.aUnknown000));
    p_stElement = SAV2_g_stList.p_stFirstElement;
    p_stNext = (p_stElement != NULL) ? p_stElement->p_stNext : NULL;
    while (p_stElement != NULL) {
        SAV2_fn_vFreeAnElement(p_stElement);
        p_stElement = p_stNext;
        p_stNext = (p_stElement != NULL) ? p_stElement->p_stNext : NULL;
    }
}

/* 0x1a1a20 — libère le champ s'il n'est pas persistant (en attente) */
void SAV2_fn_vDeletePipelineElement(char *szName)
{
    SAV2_tdstElement *p_stElement = SAV2_fn_p_stFindElement(szName);

    if (p_stElement != NULL && !(p_stElement->ucFlags & SAV2_C_ucFlagPersistent))
        SAV2_fn_vFreeAnElement(p_stElement);
}

/* 0x1a1af0 — libère tous les champs non persistants (chacun cherché à nouveau par son nom) */
void SAV2_fn_vDeleteAllPipeline(void)
{
    SAV2_tdstElement *p_stCurrent;
    SAV2_tdstElement *p_stNext;
    SAV2_tdstElement *p_stElement;

    p_stCurrent = SAV2_g_stList.p_stFirstElement;
    p_stNext = (p_stCurrent != NULL) ? p_stCurrent->p_stNext : NULL;
    while (p_stCurrent != NULL) {
        p_stElement = SAV2_fn_p_stFindElement(p_stCurrent->szName);
        if (p_stElement != NULL && !(p_stElement->ucFlags & SAV2_C_ucFlagPersistent))
            SAV2_fn_vFreeAnElement(p_stElement);
        p_stCurrent = p_stNext;
        p_stNext = (p_stCurrent != NULL) ? p_stCurrent->p_stNext : NULL;
    }
}

/* 0x1a1c00 */
void SAV2_fn_vDeleteAField(char *szName)
{
    SAV2_tdstElement *p_stElement = SAV2_fn_p_stFindElement(szName);

    if (p_stElement != NULL)
        SAV2_fn_vFreeAnElement(p_stElement);
}

/* 0x1a1f40 */
ACP_tdxBool SAV2_fn_bIsExist(char *szName)
{
    return SAV2_fn_p_stFindElement(szName) != NULL;
}

/* 0x1a11a0 — valeur ulIndex du champ dans *p_stValue (avec son type) ; rien si le champ manque ou si l'indice
 * dépasse. Une chaîne n'est recopiée que dans un paramètre texte. r3 sans signification. */
void SAV2_fn_xGetAValueAtIndex(char *p_szName, ubiU32 ulIndex, tdstGetSetParam *p_stValue)
{
    SAV2_tdstElement *p_stElement = SAV2_fn_p_stFindElement(p_szName);
    MTH3D_tdstVector *p_stVector;

    if (p_stElement == NULL || ulIndex >= p_stElement->ucNumber)
        return;
    if (p_stElement->ucNumber == 1) {
        switch (p_stElement->ucFlags & SAV2_C_ucTypeMask) {
        case SAV2_C_eTypeByte:
            p_stValue->uParam.lValue = p_stElement->uValue.ucValue;
            p_stValue->eType = SAV2_C_eGetSetTypeUnsignedByte;
            break;
        case SAV2_C_eTypeShort:
            p_stValue->uParam.lValue = p_stElement->uValue.uwValue;
            p_stValue->eType = SAV2_C_eGetSetTypeUnsignedShort;
            break;
        case SAV2_C_eTypeLong:
            p_stValue->uParam.lValue = (ubiS32)p_stElement->uValue.ulValue;
            p_stValue->eType = AI_C_eGetSetTypeInteger;
            break;
        case SAV2_C_eTypeReal:
            p_stValue->uParam.xValue = p_stElement->uValue.xValue;
            p_stValue->eType = AI_C_eGetSetTypeReal;
            break;
        case SAV2_C_eTypeVector:
            p_stVector = p_stElement->uValue.p_stVector;
            p_stValue->uParam.stVector.xX = p_stVector->xX;
            p_stValue->uParam.stVector.xY = p_stVector->xY;
            p_stValue->uParam.stVector.xZ = p_stVector->xZ;
            p_stValue->eType = AI_C_eGetSetTypeVector;
            break;
        case SAV2_C_eTypePointer:
            if (p_stValue->eType == AI_C_eGetSetTypeText && p_stElement->uValue.szString != NULL)
                strcpy(fn_szGetStringFromTextOrStringParam(p_stValue), p_stElement->uValue.szString);
            break;
        }
    } else {
        switch (p_stElement->ucFlags & SAV2_C_ucTypeMask) {
        case SAV2_C_eTypeByte:
            p_stValue->uParam.lValue = p_stElement->uValue.d_ucValues[ulIndex];
            p_stValue->eType = SAV2_C_eGetSetTypeUnsignedByte;
            break;
        case SAV2_C_eTypeShort:
            p_stValue->uParam.lValue = p_stElement->uValue.d_uwValues[ulIndex];
            p_stValue->eType = SAV2_C_eGetSetTypeUnsignedShort;
            break;
        case SAV2_C_eTypeLong:
            p_stValue->uParam.lValue = (ubiS32)p_stElement->uValue.d_ulValues[ulIndex];
            p_stValue->eType = AI_C_eGetSetTypeInteger;
            break;
        case SAV2_C_eTypeReal:
            p_stValue->uParam.xValue = p_stElement->uValue.d_xValues[ulIndex];
            p_stValue->eType = AI_C_eGetSetTypeReal;
            break;
        case SAV2_C_eTypeVector:
            p_stVector = p_stElement->uValue.d_p_stVectors[ulIndex];
            p_stValue->uParam.stVector.xX = p_stVector->xX;
            p_stValue->uParam.stVector.xY = p_stVector->xY;
            p_stValue->uParam.stVector.xZ = p_stVector->xZ;
            p_stValue->eType = AI_C_eGetSetTypeVector;
            break;
        case SAV2_C_eTypePointer:
            if (p_stValue->eType == AI_C_eGetSetTypeText && p_stElement->uValue.d_szStrings[ulIndex] != NULL)
                strcpy(fn_szGetStringFromTextOrStringParam(p_stValue), p_stElement->uValue.d_szStrings[ulIndex]);
            break;
        }
    }
}

/* 0x19e870 — refait la liste des sauvegardes présentes (« *.sav » du répertoire des sauvegardes), noms sans
 * extension */
ACP_tdxBool SAV2_fn_bActualizeExistingSave(void)
{
    char szPattern[1024];
    FIL_tdstFileNameListElement_ *p_stFile;

    if (SAV2_g_p_stExistingSaveFiles != NULL)
        FIL_fn_vDestroySearchedFile(SAV2_g_p_stExistingSaveFiles);
    sprintf(szPattern, "%s\\*.sav", fn_szGetSaveGameDataPath());
    SAV2_g_p_stExistingSaveFiles = FIL_fn_hSearchFile(szPattern, 0);
    for (p_stFile = SAV2_g_p_stExistingSaveFiles->p_stFirst; p_stFile != NULL; p_stFile = p_stFile->p_stNext)
        *strrchr(p_stFile->p_szFileName, '.') = '\0';
    return 1;
}

/* 0x1a2360 — type et options d'un champ d'après les lettres de sa description (sans casse) : S/D sauvegardé
 * ou non, O/N persistant ou non, C/W/L/F/V/T octet, mot, long, réel, vecteur, texte (octet par défaut) */
void SAV2_fn_vFindGoodTypeAndOptionsFromString(char *szString, ubiS32 *p_eDataType, ubiU8 *p_ucSave,
                                               ubiU8 *p_ucPersistent)
{
    *p_eDataType = SAV2_C_eTypeByte;
    *p_ucSave = 0;
    *p_ucPersistent = 0;
    if (strchr(szString, 'S') != NULL || strchr(szString, 's') != NULL)
        *p_ucSave = 1;
    else if (strchr(szString, 'D') != NULL || strchr(szString, 'd') != NULL)
        *p_ucSave = 0;
    if (strchr(szString, 'O') != NULL || strchr(szString, 'o') != NULL)
        *p_ucPersistent = 1;
    else if (strchr(szString, 'N') != NULL || strchr(szString, 'n') != NULL)
        *p_ucPersistent = 0;
    if (strchr(szString, 'C') != NULL || strchr(szString, 'c') != NULL)
        *p_eDataType = SAV2_C_eTypeByte;
    else if (strchr(szString, 'W') != NULL || strchr(szString, 'w') != NULL)
        *p_eDataType = SAV2_C_eTypeShort;
    else if (strchr(szString, 'L') != NULL || strchr(szString, 'l') != NULL)
        *p_eDataType = SAV2_C_eTypeLong;
    else if (strchr(szString, 'F') != NULL || strchr(szString, 'f') != NULL)
        *p_eDataType = SAV2_C_eTypeReal;
    else if (strchr(szString, 'V') != NULL || strchr(szString, 'v') != NULL)
        *p_eDataType = SAV2_C_eTypeVector;
    else if (strchr(szString, 'T') != NULL || strchr(szString, 't') != NULL)
        *p_eDataType = SAV2_C_eTypePointer;
}

/* ======================================================================================================
 * Champs : déclaration, libération ; initialisation (lot systeme)
 * ====================================================================================================== */

#define SAV2_C_ulElementSize 24
#define SAV2_C_ucNbMmgBlocks 1
#define SAV2_C_ulMmgUnused 100000
#define SAV2_C_ulBlockSize 0x20000
#define SAV2_C_ucBlockAlignment 4
#define SAV2_C_ucBlockMode 12

extern ubiU8 SAV2_g_a_ucTypeSize[8];

void *fn_p_vGenAlloc(ubiU32 ulSize, ubiU8 ucChannel);
void fn_vGenFree(void *p_vBlock, ubiU8 ucChannel);
ubiU8 Erm_fn_ucInitErrMsg(void);

/* Libère un bloc du bloc Mmg 0 du module */
static void SAV2_fn_vFreeBlock(void *p_vBlock)
{
    Mmg_fn_v_SetModeAlloc(SAV2_g_ucModuleId, 0, 0);
    fn_vGenFree(p_vBlock, 0);
}

/* Alloue ulSize octets dans le bloc Mmg 0 du module, remis à zéro */
static void *SAV2_fn_p_vAllocBlock(ubiU32 ulSize)
{
    void *p_vBlock;

    Mmg_fn_v_SetModeAlloc(SAV2_g_ucModuleId, 0, 0);
    p_vBlock = fn_p_vGenAlloc(ulSize, 0);
    if (p_vBlock != NULL)
        memset(p_vBlock, 0, ulSize);
    return p_vBlock;
}

/* Retire le champ de sa liste */
static void SAV2_fn_vUnlinkElement(SAV2_tdstElement *p_stElement)
{
    if (p_stElement->p_stNext != NULL)
        p_stElement->p_stNext->p_stPrev = p_stElement->p_stPrev;
    if (p_stElement->p_stPrev != NULL)
        p_stElement->p_stPrev->p_stNext = p_stElement->p_stNext;
    if (p_stElement->p_vFather != NULL) {
        ((SAV2_tdstAnchor *)p_stElement->p_vFather)->ulNbElements--;
        if (((SAV2_tdstAnchor *)p_stElement->p_vFather)->p_stFirst == p_stElement)
            ((SAV2_tdstAnchor *)p_stElement->p_vFather)->p_stFirst = p_stElement->p_stNext;
        if (((SAV2_tdstAnchor *)p_stElement->p_vFather)->p_stLast == p_stElement)
            ((SAV2_tdstAnchor *)p_stElement->p_vFather)->p_stLast = p_stElement->p_stPrev;
    }
}

/* 0x1a1ff0 — retire le champ de sa liste et libère ses valeurs (une par une pour les vecteurs et les chaînes),
 * son nom et lui-même */
void SAV2_fn_vFreeAnElement(SAV2_tdstElement *p_stElement)
{
    ubiS32 eType;
    ubiU32 i;

    SAV2_fn_vUnlinkElement(p_stElement);
    p_stElement->p_stNext = NULL;
    p_stElement->p_stPrev = NULL;
    p_stElement->p_vFather = NULL;
    if (p_stElement->ucNumber != 1) {
        eType = p_stElement->ucFlags & SAV2_C_ucTypeMask;
        if (eType == SAV2_C_eTypeVector || eType == SAV2_C_eTypePointer) {
            for (i = 0; i < p_stElement->ucNumber; i++) {
                void *p_vValue = p_stElement->uValue.d_szStrings[i];

                if (p_vValue != NULL)
                    SAV2_fn_vFreeBlock(p_vValue);
            }
        }
        if (p_stElement->uValue.d_ucValues != NULL)
            SAV2_fn_vFreeBlock(p_stElement->uValue.d_ucValues);
    } else {
        eType = p_stElement->ucFlags & SAV2_C_ucTypeMask;
        if ((eType == SAV2_C_eTypeVector || eType == SAV2_C_eTypePointer) && p_stElement->uValue.szString != NULL)
            SAV2_fn_vFreeBlock(p_stElement->uValue.szString);
    }
    if (p_stElement->szName != NULL)
        SAV2_fn_vFreeBlock(p_stElement->szName);
    if (p_stElement != NULL)
        SAV2_fn_vFreeBlock(p_stElement);
}

/* 0x1a1cb0 — (re)déclare le champ szName : ulNumber valeurs de type eDataType, drapeaux de sauvegarde ; ajouté
 * en fin de liste */
void SAV2_fn_vDeclareAField(char *p_szName, ubiS32 eDataType, ubiU32 ulNumber, ubiU8 ucSave, ubiU8 ucPersistent)
{
    SAV2_tdstAnchor *p_stAnchor = (SAV2_tdstAnchor *)(void *)&SAV2_g_stList.p_stFirstElement;
    SAV2_tdstElement *p_stElement = SAV2_fn_p_stFindElement(p_szName);
    ubiU32 ulSize, ulNb;
    char *szName;

    if (p_stElement != NULL)
        SAV2_fn_vFreeAnElement(p_stElement);
    p_stElement = (SAV2_tdstElement *)SAV2_fn_p_vAllocBlock(SAV2_C_ulElementSize);
    szName = (char *)SAV2_fn_p_vAllocBlock(strlen(p_szName) + 1);
    p_stElement->szName = szName;
    strcpy(szName, p_szName);
    p_stElement->uValue.d_ucValues = NULL;
    p_stElement->ucFlags = (ubiU8)(eDataType | (ucSave << 4) | (ucPersistent * 48));
    p_stElement->ucNumber = (ubiU8)ulNumber;
    if (ulNumber != 1) {
        ulSize = SAV2_g_a_ucTypeSize[eDataType] * ulNumber;
        p_stElement->uValue.d_ucValues = (ubiU8 *)SAV2_fn_p_vAllocBlock(ulSize);
    }
    SAV2_fn_vUnlinkElement(p_stElement);
    p_stElement->p_stPrev = NULL;
    p_stElement->p_vFather = NULL;
    p_stElement->p_stNext = NULL;
    p_stElement->p_stPrev = p_stAnchor->p_stLast;
    p_stElement->p_vFather = p_stAnchor;
    if (p_stAnchor->p_stFirst == NULL)
        p_stAnchor->p_stFirst = p_stElement;
    else
        p_stAnchor->p_stLast->p_stNext = p_stElement;
    ulNb = p_stAnchor->ulNbElements;
    p_stAnchor->p_stLast = p_stElement;
    p_stAnchor->ulNbElements = ulNb + 1;
}

/* 0x1a26d0 — inscription auprès d'Erm et de Mmg (un bloc de 128 Ko), liste vide, taille de chaque type */
void SAV2_fn_vFirstInit(void)
{
    if (SAV2_g_ucModuleId == 255)
        SAV2_g_ucModuleId = Erm_fn_ucInitErrMsg();
    Mmg_fn_v_InitMmg(SAV2_g_ucModuleId, SAV2_C_ucNbMmgBlocks, SAV2_C_ulMmgUnused);
    Mmg_fn_vCheckAlignmentValidity();
    Mmg_fn_vInitSpecificBlock(0, SAV2_g_ucModuleId, MMG_g_a_p_stBlockInfoPriv[SAV2_g_ucModuleId],
                              SAV2_C_ulBlockSize, SAV2_C_ulMmgUnused, SAV2_C_ucBlockAlignment, SAV2_C_ucBlockMode);
    SAV2_g_stList.p_stFirstElement = NULL;
    SAV2_g_stList.p_stLastElement = NULL;
    SAV2_g_stList.ulNbElements = 0;
    SAV2_g_a_ucTypeSize[SAV2_C_eTypeByte] = 1;
    SAV2_g_a_ucTypeSize[SAV2_C_eTypeShort] = 2;
    SAV2_g_a_ucTypeSize[SAV2_C_eTypeLong] = 4;
    SAV2_g_a_ucTypeSize[SAV2_C_eTypeReal] = 4;
    SAV2_g_a_ucTypeSize[SAV2_C_eTypeVector] = 4;
    SAV2_g_a_ucTypeSize[SAV2_C_eTypePointer] = 4;
}
