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

    memset(&SAV2_g_stList, 0, sizeof(SAV2_g_stList.stFixed));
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

/* ======================================================================================================
 * Lot affsys
 * ====================================================================================================== */

/* Noms de champs dont la chaîne est coupée au premier « \ » (noms de sauvegarde, sans chemin) */
static ACP_tdxBool SAV2_fn_bIsNameField(char *p_szName)
{
    return strstr(p_szName, "sg_names") != NULL || strstr(p_szName, "currentgamename") != NULL;
}

/* 0x1a1470 — donne la valeur d'indice ulIndex du champ p_szName (tdstGetSetParam) si le champ existe, si son type
 * correspond au type de la valeur et si l'indice est valide ; vecteurs et chaînes recopiés dans un bloc neuf
 * (l'ancien libéré ; écrit même si l'allocation a échoué, sic) ; chaînes des noms de sauvegarde coupées au premier
 * « \ » */
void SAV2_fn_vSetAValueAtIndex(char *p_szName, ubiU32 ulIndex, void *p_vValue)
{
    tdstGetSetParam *p_stValue = (tdstGetSetParam *)p_vValue;
    SAV2_tdstElement *p_stElement = SAV2_fn_p_stFindElement(p_szName);
    MTH3D_tdstVector *p_stVector;
    char *szString;
    void *p_vOld;

    if (p_stElement == NULL)
        return;
    if ((ubiS32)(p_stElement->ucFlags & SAV2_C_ucTypeMask)
        != SAV2_fn_eGiveElementTypeFromAIType(((SAV2_tdstAIValue *)p_vValue)->eVariableType))
        return;
    if (!(ulIndex < p_stElement->ucNumber))
        return;
    if (p_stElement->ucNumber == 1) {
        switch (p_stElement->ucFlags & SAV2_C_ucTypeMask) {
        case SAV2_C_eTypeByte:
            p_stElement->uValue.ucValue = (ubiU8)*(ubiU32 *)p_vValue;
            break;
        case SAV2_C_eTypeShort:
            p_stElement->uValue.uwValue = (ubiU16)*(ubiU32 *)p_vValue;
            break;
        case SAV2_C_eTypeLong:
            p_stElement->uValue.ulValue = *(ubiU32 *)p_vValue;
            break;
        case SAV2_C_eTypeReal:
            p_stElement->uValue.xValue = *(MTH_tdxReal *)p_vValue;
            break;
        case SAV2_C_eTypeVector:
            p_vOld = p_stElement->uValue.p_stVector;
            if (p_vOld != NULL)
                SAV2_fn_vFreeBlock(p_vOld);
            p_stVector = (MTH3D_tdstVector *)SAV2_fn_p_vAllocBlock(sizeof(MTH3D_tdstVector));
            p_stElement->uValue.p_stVector = p_stVector;
            p_stVector->xX = ((MTH_tdxReal *)p_vValue)[0];
            p_stVector->xY = ((MTH_tdxReal *)p_vValue)[1];
            p_stVector->xZ = ((MTH_tdxReal *)p_vValue)[2];
            break;
        case SAV2_C_eTypePointer:
            szString = fn_szGetStringFromTextOrStringParam(p_stValue);
            p_vOld = p_stElement->uValue.szString;
            if (p_vOld != NULL)
                SAV2_fn_vFreeBlock(p_vOld);
            p_vOld = SAV2_fn_p_vAllocBlock(strlen(szString) + 1);
            p_stElement->uValue.szString = (char *)p_vOld;
            strcpy((char *)p_vOld, szString);
            if (SAV2_fn_bIsNameField(p_szName) && strchr(p_stElement->uValue.szString, '\\') != NULL)
                *strchr(p_stElement->uValue.szString, '\\') = 0;
            break;
        default:
            break;
        }
        return;
    }
    switch (p_stElement->ucFlags & SAV2_C_ucTypeMask) {
    case SAV2_C_eTypeByte:
        p_stElement->uValue.d_ucValues[ulIndex] = (ubiU8)*(ubiU32 *)p_vValue;
        break;
    case SAV2_C_eTypeShort:
        p_stElement->uValue.d_uwValues[ulIndex] = (ubiU16)*(ubiU32 *)p_vValue;
        break;
    case SAV2_C_eTypeLong:
        p_stElement->uValue.d_ulValues[ulIndex] = *(ubiU32 *)p_vValue;
        break;
    case SAV2_C_eTypeReal:
        p_stElement->uValue.d_xValues[ulIndex] = *(MTH_tdxReal *)p_vValue;
        break;
    case SAV2_C_eTypeVector:
        p_vOld = p_stElement->uValue.d_p_stVectors[ulIndex];
        if (p_vOld != NULL)
            SAV2_fn_vFreeBlock(p_vOld);
        p_stVector = (MTH3D_tdstVector *)SAV2_fn_p_vAllocBlock(sizeof(MTH3D_tdstVector));
        p_stElement->uValue.d_p_stVectors[ulIndex] = p_stVector;
        p_stVector = p_stElement->uValue.d_p_stVectors[ulIndex];
        p_stVector->xX = ((MTH_tdxReal *)p_vValue)[0];
        p_stVector->xY = ((MTH_tdxReal *)p_vValue)[1];
        p_stVector->xZ = ((MTH_tdxReal *)p_vValue)[2];
        break;
    case SAV2_C_eTypePointer:
        szString = fn_szGetStringFromTextOrStringParam(p_stValue);
        p_vOld = p_stElement->uValue.d_szStrings[ulIndex];
        if (p_vOld != NULL)
            SAV2_fn_vFreeBlock(p_vOld);
        p_vOld = SAV2_fn_p_vAllocBlock(strlen(szString) + 1);
        p_stElement->uValue.d_szStrings[ulIndex] = (char *)p_vOld;
        strcpy(p_stElement->uValue.d_szStrings[ulIndex], szString);
        if (SAV2_fn_bIsNameField(p_szName) && strchr(p_stElement->uValue.d_szStrings[ulIndex], '\\') != NULL)
            *strchr(p_stElement->uValue.d_szStrings[ulIndex], '\\') = 0;
        break;
    default:
        break;
    }
}

/* Options de jeu (GAM_g_stOptions, données+0x24c480 ; vue partielle : volumes) */
typedef struct SAV2_tdstGameOptionsView {
    ubiU32 ulDetails;                         /* +0x00 GAM_g_ulDetailsValue */
    ubiU8 aUnknown04[0x10 - 0x04];
    ubiS32 lSoundVolume;                      /* +0x10 */
    ubiS32 lVoiceVolume;                      /* +0x14 */
    ubiS32 lMusicVolume;                      /* +0x18 */
    ubiS32 lAmbianceVolume;                   /* +0x1c */
    ubiS32 lMenuVolume;                       /* +0x20 */
} SAV2_tdstGameOptionsView;
extern SAV2_tdstGameOptionsView GAM_g_ulDetailsValue;   /* nom du registre : premier champ des options */
extern ubiS32 IPT_g_lPadInvertAxis0;
extern ubiS32 IPT_g_lPadInvertAxis1;
extern ubiU32 M2D_g_a_stEnvScore[20];
extern ubiU32 M2D_g_a4_ulEndCodeInfo[4];
extern ubiU32 M2D_g_ulEndOfGame;
extern ubiS32 M2D_g_lMaxEnvNumber;
extern ubiU32 M2D_g_ulRevisitEnvironmentNumber;
extern ubiU32 M2D_g_ulUnknown2572a0;
extern ubiS32 M2D_g_bInRevisitMode;
extern ubiU32 M2D_g_ulInitRevisitScore;
extern ubiU32 M2D_g_ulInitTotalScore;
extern ubiU32 M2D_g_ulRevisitScore;
extern ubiU32 M2D_g_ulTotalScore;
extern ubiS32 M2D_g_lCurrentEnvNumber;
extern char GAM_g_szPlayerGameName[];

void fn_vSetRedefKeyValue(int iRedef, ubiS16 swValue);
void fn_vSetRedefPadValue(int iRedef, ubiS16 swValue);
void GAM_fn_vSetVolumeMenu(ubiS32 lVolume);
void GAM_fn_vSetVolumeSound(ubiS32 lVolume);
void GAM_fn_vSetVolumeVoice(ubiS32 lVolume);
void GAM_fn_vSetVolumeMusic(ubiS32 lVolume);
void GAM_fn_vSetVolumeAmbiance(ubiS32 lVolume);
void fn_vUpdatePlayerGameName(void);
void fn_vR3StoreInitScore(void);

/* 0x19e3c0 — après le chargement d'une sauvegarde : touches et boutons redéfinis, vibrations et inversion des
 * axes, volumes, nom du joueur, scores et progression repris des données fixes, retour de force relancé ou
 * suspendu */
void SAV2_fn_vActualizeMenuOptionsAfterLoad(void)
{
    SAV2_tdstFixedData *p_stFixed = &SAV2_g_stList.stFixed;
    ubiS32 i;
    ubiS8 cVibrations, cInvert1, cInvert0;

    for (i = 0; i < SAV2_C_lNbRedefKeys; i++) {
        fn_vSetRedefKeyValue(i, p_stFixed->a13_swRedefKey[i]);
        fn_vSetRedefPadValue(i, p_stFixed->a13_swRedefPad[i]);
    }
    cVibrations = p_stFixed->cVibrations;
    cInvert1 = p_stFixed->cPadInvertAxis1;
    cInvert0 = p_stFixed->cPadInvertAxis0;
    p_stFixed->xUnknown68 = 0.0f;
    p_stFixed->xUnknown6c = 0.0f;
    p_stFixed->ucUnknown70 = 0;
    SAV2_g_bVibrationsEnabled = cVibrations;
    IPT_g_lPadInvertAxis1 = cInvert1;
    IPT_g_lPadInvertAxis0 = cInvert0;
    GAM_fn_vSetVolumeMenu(GAM_g_ulDetailsValue.lMenuVolume);
    GAM_fn_vSetVolumeSound(GAM_g_ulDetailsValue.lSoundVolume);
    GAM_fn_vSetVolumeVoice(GAM_g_ulDetailsValue.lVoiceVolume);
    GAM_fn_vSetVolumeMusic(GAM_g_ulDetailsValue.lMusicVolume);
    GAM_fn_vSetVolumeAmbiance(GAM_g_ulDetailsValue.lAmbianceVolume);
    fn_vUpdatePlayerGameName();
    for (i = 0; i < 20; i++)
        M2D_g_a_stEnvScore[i] = p_stFixed->a20_ulEnvScore[i];
    fn_vR3StoreInitScore();
    {
        /* tout est lu avant d'être écrit, comme l'original */
        ubiU32 a4_ulEndCode[4], ulEndOfGame, ulRevisitScore, ulTotalScore, ulUnknownBc;
        ubiS32 lMaxEnv, lCurrentEnv, bRevisit;

        for (i = 0; i < 4; i++)
            a4_ulEndCode[i] = p_stFixed->a4_ulEndCodeInfo[i];
        lCurrentEnv = p_stFixed->lCurrentEnvNumber;
        ulRevisitScore = p_stFixed->ulRevisitScore;
        ulTotalScore = p_stFixed->ulTotalScore;
        ulEndOfGame = p_stFixed->ulEndOfGame;
        lMaxEnv = p_stFixed->lMaxEnvNumber;
        ulUnknownBc = p_stFixed->ulUnknownBc;
        bRevisit = p_stFixed->bInRevisitMode;
        M2D_g_a4_ulEndCodeInfo[3] = a4_ulEndCode[3];
        M2D_g_a4_ulEndCodeInfo[2] = a4_ulEndCode[2];
        M2D_g_a4_ulEndCodeInfo[1] = a4_ulEndCode[1];
        M2D_g_a4_ulEndCodeInfo[0] = a4_ulEndCode[0];
        M2D_g_ulEndOfGame = ulEndOfGame;
        M2D_g_lMaxEnvNumber = lMaxEnv;
        M2D_g_ulRevisitEnvironmentNumber = (ubiU32)lCurrentEnv;
        M2D_g_ulUnknown2572a0 = ulUnknownBc;
        M2D_g_bInRevisitMode = bRevisit;
        M2D_g_ulInitRevisitScore = ulRevisitScore;
        M2D_g_ulInitTotalScore = ulTotalScore;
        M2D_g_ulRevisitScore = ulRevisitScore;
        M2D_g_ulTotalScore = ulTotalScore;
        M2D_g_lCurrentEnvNumber = lCurrentEnv;
    }
    strcpy(GAM_g_szPlayerGameName, p_stFixed->szGameName);
    if (SAV2_g_bVibrationsEnabled != 0)
        IPT_fn_vResumeAllConstantFFBEffectForAllDevices(GAM_g_stEngineStructure.ulCurrentTimerCount);
    else
        IPT_fn_vPauseAllConstantFFBEffectForAllDevices(GAM_g_stEngineStructure.ulCurrentTimerCount);
}
