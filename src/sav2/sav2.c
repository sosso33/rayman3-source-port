/*
 * sav2.c — module SAV2 : liste des sauvegardes existantes, déclaration de valeurs à sauvegarder.
 * Globales : src/sav2/globals.tsv.
 * EN: sav2.c — SAV2 module: list of existing saves, declaration of values to save.
 * Globals: src/sav2/globals.tsv.
 */
#include "sav2.h"

extern ubiS32 SAV2_g_bVibrationsEnabled;
extern ubiU8 SAV2_g_ucModuleId;
extern FIL_tdstFileNameList_ *SAV2_g_p_stExistingSaveFiles;
extern ubiU8 SAV2_g_ucLastError;
extern tdstBlockInfoPriv *MMG_g_a_p_stBlockInfoPriv[];

/* 0x19e640 : relance ou suspend les effets de retour de force selon l'option
 * EN: restarts or suspends the force feedback effects depending on the option */
void SAV2_fn_vUpdateVibrations(void)
{
    if (SAV2_g_bVibrationsEnabled != 0)
        IPT_fn_vResumeAllConstantFFBEffectForAllDevices(GAM_g_stEngineStructure.ulCurrentTimerCount);
    else
        IPT_fn_vPauseAllConstantFFBEffectForAllDevices(GAM_g_stEngineStructure.ulCurrentTimerCount);
}

/* 0x19e6b0 : vrai si la dernière lecture, écriture ou suppression de sauvegarde a échoué (SAV2_g_ucLastError à 0)
 * EN: true if the last read, write or deletion of a save failed (SAV2_g_ucLastError at 0) */
ACP_tdxBool SAV2_LastError(void)
{
    return SAV2_g_ucLastError == 0;
}

/* Nombre de sauvegardes trouvées (sur 8 bits) | EN: Number of saves found (on 8 bits) */
static ubiU8 SAV2_fn_ucCountSaves(void)
{
    if (SAV2_g_p_stExistingSaveFiles == NULL)
        return 0;
    return (ubiU8)FIL_M_ulGetNumberOfFiles(SAV2_g_p_stExistingSaveFiles);   /* FIL_fn_ulGetNumberOfFiles */
}

/* 0x19e6f0 : nom du fichier de la sauvegarde de rang ucSave (NULL au-delà)
 * EN: file name of the save of rank ucSave (NULL beyond) */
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
        FIL_M_vDestroySearchedFile(SAV2_g_p_stExistingSaveFiles);   /* corps de FIL_fn_vDestroySearchedFile (voir fil_list.h)
                                                                     * EN: body of FIL_fn_vDestroySearchedFile (see
                                                                     * fil_list.h) */
    SAV2_g_p_stExistingSaveFiles = NULL;
}

/* 0x1a0f50 : la place n'est pas vérifiée sur Mac : vrai dès qu'un chemin est donné
 * EN: space is not checked on Mac: true as soon as a path is given */
ACP_tdxBool SAV2_fn_bEnoughDiskSpaceForSaveGame(char *p_szPath, ubiU32 ulSize)
{
    (void)ulSize;
    return p_szPath != NULL;
}

/* 0x1a2280 : type de donnée de sauvegarde correspondant à un type de variable d'IA
 * EN: save data type corresponding to an AI variable type */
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

/* 0x1a0fa0 : déclare un champ sauvegardé (persistant) et lui donne la valeur
 * EN: declares a saved (persistent) field and gives it the value */
void SAV2_fn_vSetValueForSave(char *p_szName, SAV2_tdstAIValue *p_stValue)
{
    SAV2_fn_vDeclareAField(p_szName, SAV2_fn_eGiveElementTypeFromAIType(p_stValue->eType), 1, 1, 1);
    SAV2_fn_vSetAValueAtIndex(p_szName, 0, p_stValue);
}

/* 0x1a1040 : idem, champ non persistant (supposé) | EN: likewise, non-persistent field (assumed) */
void SAV2_fn_vSetValueInPipeline(char *p_szName, SAV2_tdstAIValue *p_stValue)
{
    SAV2_fn_vDeclareAField(p_szName, SAV2_fn_eGiveElementTypeFromAIType(p_stValue->eType), 1, 1, 0);
    SAV2_fn_vSetAValueAtIndex(p_szName, 0, p_stValue);
}

/* 0x1a10e0 — rien d'utile dans r3 (reste de SAV2_fn_xGetAValueAtIndex)
 * EN: nothing useful in r3 (leftover of SAV2_fn_xGetAValueAtIndex) */
void SAV2_fn_xGetASingleValue(char *p_szName, void *p_vValue)
{
    SAV2_fn_xGetAValueAtIndex(p_szName, 0, p_vValue);
}

/* 0x1a1140 */
void SAV2_fn_vSetASingleValue(char *p_szName, void *p_vValue)
{
    SAV2_fn_vSetAValueAtIndex(p_szName, 0, p_vValue);
}

/* 0x1a2670 : libère le bloc mémoire du module | EN: frees the module's memory block */
void SAV2_fn_vDesInit(void)
{
    Mmg_fn_vDeleteBlock(0, SAV2_g_ucModuleId, MMG_g_a_p_stBlockInfoPriv[SAV2_g_ucModuleId]);
}

/* ===================================================================================================== *
 * Liste des champs sauvegardés, lecture d'une valeur, fichiers de sauvegarde (lot jeu)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * List of saved fields, reading a value, save files (batch jeu)
 * ===================================================================================================== */

extern SAV2_tdstList SAV2_g_stList;

/* Types de tdstGetSetParam rendus pour chaque type de champ (valeurs de tdstGetSetParam.eType)
 * EN: tdstGetSetParam types returned for each field type (values of tdstGetSetParam.eType) */
#define SAV2_C_eGetSetTypeUnsignedByte 3      /* (AI_C_eGetSetTypeFrequency dans ai.h, supposé)
                                               * EN: (AI_C_eGetSetTypeFrequency in ai.h, assumed) */
#define SAV2_C_eGetSetTypeUnsignedShort 5     /* (supposé) */

/* Champ de nom szName (sans casse), NULL si absent | EN: Field named szName (case-insensitive), NULL if absent */
static SAV2_tdstElement *SAV2_fn_p_stFindElement(char *szName)
{
    SAV2_tdstElement *p_stElement;

    for (p_stElement = SAV2_g_stList.p_stFirstElement; p_stElement != NULL; p_stElement = p_stElement->p_stNext)
        if (stricmp(p_stElement->szName, szName) == 0)
            return p_stElement;
    return NULL;
}

/* 0x1a1970 — vide l'en-tête de la liste puis libère tous les champs
 * EN: empties the list header then frees all the fields */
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

/* 0x1a1a20 — libère le champ s'il n'est pas persistant (en attente)
 * EN: frees the field if it is not persistent (pending) */
void SAV2_fn_vDeletePipelineElement(char *szName)
{
    SAV2_tdstElement *p_stElement = SAV2_fn_p_stFindElement(szName);

    if (p_stElement != NULL && !(p_stElement->ucFlags & SAV2_C_ucFlagPersistent))
        SAV2_fn_vFreeAnElement(p_stElement);
}

/* 0x1a1af0 — libère tous les champs non persistants (chacun cherché à nouveau par son nom)
 * EN: frees all non-persistent fields (each searched again by its name) */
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
 * dépasse. Une chaîne n'est recopiée que dans un paramètre texte. r3 sans signification.
 * EN: value ulIndex of the field into *p_stValue (with its type); nothing if the field is missing or if the
 * index is out of range. A string is only copied into a text parameter. r3 without meaning. */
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
 * extension
 * EN: rebuilds the list of existing saves ("*.sav" in the save directory), names without extension */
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
 * ou non, O/N persistant ou non, C/W/L/F/V/T octet, mot, long, réel, vecteur, texte (octet par défaut)
 * EN: type and options of a field from the letters of its description (case-insensitive): S/D saved or not,
 * O/N persistent or not, C/W/L/F/V/T byte, word, long, float, vector, text (byte by default) */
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
 * ======================================================================================================
 * EN: ======================================================================================================
 * Fields: declaration, freeing; initialization (batch systeme)
 * ====================================================================================================== */

/* taille d'un champ : 24 octets sur la cible d'origine ; en natif, la structure (4 pointeurs et l'union) en fait
 * 48. Avec 24 codé en dur, le nom alloué juste derrière était écrasé par les drapeaux et la valeur du champ (noms
 * et types corrompus dans le fichier .sav).
 * EN: size of a field: 24 bytes on the original target; in native, the structure (4 pointers and the union) is
 * 48. With 24 hardcoded, the name allocated right after was overwritten by the field's flags and value
 * (names and types corrupted in the .sav file). */
#define SAV2_C_ulElementSize sizeof(SAV2_tdstElement)
#define SAV2_C_ucNbMmgBlocks 1
#define SAV2_C_ulMmgUnused 100000
#define SAV2_C_ulBlockSize 0x20000
#define SAV2_C_ucBlockAlignment 4
#define SAV2_C_ucBlockMode 12

extern ubiU8 SAV2_g_a_ucTypeSize[8];

void *fn_p_vGenAlloc(ubiU32 ulSize, ubiU8 ucChannel);
void fn_vGenFree(void *p_vBlock, ubiU8 ucChannel);
ubiU8 Erm_fn_ucInitErrMsg(void);

/* Libère un bloc du bloc Mmg 0 du module | EN: Frees a block of the module's Mmg block 0 */
static void SAV2_fn_vFreeBlock(void *p_vBlock)
{
    Mmg_fn_v_SetModeAlloc(SAV2_g_ucModuleId, 0, 0);
    fn_vGenFree(p_vBlock, 0);
}

/* Alloue ulSize octets dans le bloc Mmg 0 du module, remis à zéro
 * EN: Allocates ulSize bytes in the module's Mmg block 0, zeroed */
static void *SAV2_fn_p_vAllocBlock(ubiU32 ulSize)
{
    void *p_vBlock;

    Mmg_fn_v_SetModeAlloc(SAV2_g_ucModuleId, 0, 0);
    p_vBlock = fn_p_vGenAlloc(ulSize, 0);
    if (p_vBlock != NULL)
        memset(p_vBlock, 0, ulSize);
    return p_vBlock;
}

/* Retire le champ de sa liste | EN: Removes the field from its list */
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
 * son nom et lui-même
 * EN: removes the field from its list and frees its values (one by one for vectors and strings), its name and
 * itself */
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
 * en fin de liste
 * EN: (re)declares field szName: ulNumber values of type eDataType, save flags; appended at the end of the list */
void SAV2_fn_vDeclareAField(char *p_szName, ubiS32 eDataType, ubiU32 ulNumber, ubiU8 ucSave, ubiU8 ucPersistent)
{
    SAV2_tdstAnchor *p_stAnchor = (SAV2_tdstAnchor *)(void *)&SAV2_g_stList.p_stFirstElement;
    SAV2_tdstElement *p_stElement = SAV2_fn_p_stFindElement(p_szName);
    ubiU32 ulSize, ulNb;
    char *szName;

    if (p_stElement != NULL)
        SAV2_fn_vFreeAnElement(p_stElement);
    p_stElement = (SAV2_tdstElement *)SAV2_fn_p_vAllocBlock(SAV2_C_ulElementSize);
    szName = (char *)SAV2_fn_p_vAllocBlock((ubiU32)(strlen(p_szName) + 1));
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

/* 0x1a26d0 — inscription auprès d'Erm et de Mmg (un bloc de 128 Ko), liste vide, taille de chaque type
 * EN: registration with Erm and Mmg (a 128 KB block), empty list, size of each type */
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
    /* tableaux de pointeurs (d_p_stVectors, d_szStrings) : taille d'un pointeur (4 sur la cible d'origine)
     * EN: pointer arrays (d_p_stVectors, d_szStrings): size of a pointer (4 on the original target) */
    SAV2_g_a_ucTypeSize[SAV2_C_eTypeVector] = sizeof(void *);
    SAV2_g_a_ucTypeSize[SAV2_C_eTypePointer] = sizeof(void *);
}

/* ======================================================================================================
 * Lot affsys
 * ======================================================================================================
 * EN: ======================================================================================================
 * Batch affsys
 * ====================================================================================================== */

/* Noms de champs dont la chaîne est coupée au premier « \ » (noms de sauvegarde, sans chemin)
 * EN: Field names whose string is cut at the first "\" (save names, without path) */
static ACP_tdxBool SAV2_fn_bIsNameField(char *p_szName)
{
    return strstr(p_szName, "sg_names") != NULL || strstr(p_szName, "currentgamename") != NULL;
}

/* 0x1a1470 — donne la valeur d'indice ulIndex du champ p_szName (tdstGetSetParam) si le champ existe, si son type
 * correspond au type de la valeur et si l'indice est valide ; vecteurs et chaînes recopiés dans un bloc neuf
 * (l'ancien libéré ; écrit même si l'allocation a échoué, sic) ; chaînes des noms de sauvegarde coupées au premier
 * « \ »
 * EN: gives the value of index ulIndex to field p_szName (tdstGetSetParam) if the field exists, if its type
 * matches the type of the value and if the index is valid; vectors and strings copied into a new block (the
 * old one freed; written even if the allocation failed, sic); strings of save names cut at the first "\" */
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
        != SAV2_fn_eGiveElementTypeFromAIType(((SAV2_tdstAIValue *)p_vValue)->eType))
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
            p_vOld = SAV2_fn_p_vAllocBlock((ubiU32)(strlen(szString) + 1));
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
        p_vOld = SAV2_fn_p_vAllocBlock((ubiU32)(strlen(szString) + 1));
        p_stElement->uValue.d_szStrings[ulIndex] = (char *)p_vOld;
        strcpy(p_stElement->uValue.d_szStrings[ulIndex], szString);
        if (SAV2_fn_bIsNameField(p_szName) && strchr(p_stElement->uValue.d_szStrings[ulIndex], '\\') != NULL)
            *strchr(p_stElement->uValue.d_szStrings[ulIndex], '\\') = 0;
        break;
    default:
        break;
    }
}

/* Options de jeu (GAM_g_stOptions, données+0x24c480 ; vue partielle : volumes)
 * EN: Game options (GAM_g_stOptions, data+0x24c480; partial view: volumes) */
typedef struct SAV2_tdstGameOptionsView {
    ubiU32 ulDetails;                         /* +0x00 GAM_g_ulDetailsValue */
    ubiU8 aUnknown04[0x10 - 0x04];
    ubiS32 lSoundVolume;                      /* +0x10 */
    ubiS32 lVoiceVolume;                      /* +0x14 */
    ubiS32 lMusicVolume;                      /* +0x18 */
    ubiS32 lAmbianceVolume;                   /* +0x1c */
    ubiS32 lMenuVolume;                       /* +0x20 */
} SAV2_tdstGameOptionsView;
#ifdef R3_NATIVE
/* Les deux noms de données+0x24c480 sont deux globales distinctes en natif : GAM_g_ulDetailsValue (4 octets,
 * src/ai_engine/engine.c) et GAM_g_stOptions (36 octets, src/gam/gam_options.c : volumes). L'original copie les
 * 36 octets des options depuis GAM_g_ulDetailsValue : en natif, les volumes écrits venaient d'autres globales, et
 * le chargement écrasait 32 octets derrière GAM_g_ulDetailsValue. Les options passent donc par GAM_g_stOptions et
 * le niveau de détail par GAM_g_ulDetailsValue.
 *
 * EN: The two names of data+0x24c480 are two distinct globals in native: GAM_g_ulDetailsValue (4 bytes,
 * src/ai_engine/engine.c) and GAM_g_stOptions (36 bytes, src/gam/gam_options.c: volumes). The original
 * copies the 36 bytes of the options from GAM_g_ulDetailsValue: in native, the volumes written came from
 * other globals, and loading overwrote 32 bytes after GAM_g_ulDetailsValue. The options therefore go
 * through GAM_g_stOptions and the level of detail through GAM_g_ulDetailsValue. */
extern SAV2_tdstGameOptionsView GAM_g_stOptions;
extern ubiU32 GAM_g_ulDetailsValue;
#define SAV2_M_stGameOptions GAM_g_stOptions
#else
extern SAV2_tdstGameOptionsView GAM_g_ulDetailsValue;   /* nom du registre : premier champ des options
                                                         * EN: registry name: first field of the options */
#define SAV2_M_stGameOptions GAM_g_ulDetailsValue
#endif
extern ubiS32 IPT_g_lPadInvertAxis0;
extern ubiS32 IPT_g_lPadInvertAxis1;
extern ubiU32 M2D_g_a_stEnvScore[20];
extern ubiU32 M2D_g_a4_ulEndCodeInfo[4];
extern ubiU32 M2D_g_ulEndOfGame;
extern ubiS32 M2D_g_lMaxEnvNumber;
extern ubiU32 M2D_g_ulRevisitEnvironmentNumber;
extern ubiU32 M2D_g_ulRevisitOriginEnvironment;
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
 * suspendu
 * EN: after loading a save: redefined keys and buttons, vibrations and axis inversion, volumes, player name,
 * scores and progress taken from the fixed data, force feedback restarted or suspended */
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
    p_stFixed->xCenteringX = 0.0f;
    p_stFixed->xCenteringY = 0.0f;
    p_stFixed->bWideScreen = 0;
    SAV2_g_bVibrationsEnabled = cVibrations;
    IPT_g_lPadInvertAxis1 = cInvert1;
    IPT_g_lPadInvertAxis0 = cInvert0;
    GAM_fn_vSetVolumeMenu(SAV2_M_stGameOptions.lMenuVolume);
    GAM_fn_vSetVolumeSound(SAV2_M_stGameOptions.lSoundVolume);
    GAM_fn_vSetVolumeVoice(SAV2_M_stGameOptions.lVoiceVolume);
    GAM_fn_vSetVolumeMusic(SAV2_M_stGameOptions.lMusicVolume);
    GAM_fn_vSetVolumeAmbiance(SAV2_M_stGameOptions.lAmbianceVolume);
    fn_vUpdatePlayerGameName();
    for (i = 0; i < 20; i++)
        M2D_g_a_stEnvScore[i] = p_stFixed->a20_ulEnvScore[i];
    fn_vR3StoreInitScore();
    {
        /* tout est lu avant d'être écrit, comme l'original
         * EN: everything is read before being written, like the original */
        ubiU32 a4_ulEndCode[4], ulEndOfGame, ulRevisitScore, ulTotalScore, ulUnknownBc;
        ubiS32 lMaxEnv, lCurrentEnv, bRevisit;

        for (i = 0; i < 4; i++)
            a4_ulEndCode[i] = p_stFixed->a4_ulEndCodeInfo[i];
        lCurrentEnv = p_stFixed->lCurrentEnvNumber;
        ulRevisitScore = p_stFixed->ulRevisitScore;
        ulTotalScore = p_stFixed->ulTotalScore;
        ulEndOfGame = p_stFixed->ulEndOfGame;
        lMaxEnv = p_stFixed->lMaxEnvNumber;
        ulUnknownBc = p_stFixed->ulRevisitOriginEnvironment;
        bRevisit = p_stFixed->bInRevisitMode;
        M2D_g_a4_ulEndCodeInfo[3] = a4_ulEndCode[3];
        M2D_g_a4_ulEndCodeInfo[2] = a4_ulEndCode[2];
        M2D_g_a4_ulEndCodeInfo[1] = a4_ulEndCode[1];
        M2D_g_a4_ulEndCodeInfo[0] = a4_ulEndCode[0];
        M2D_g_ulEndOfGame = ulEndOfGame;
        M2D_g_lMaxEnvNumber = lMaxEnv;
        M2D_g_ulRevisitEnvironmentNumber = (ubiU32)lCurrentEnv;
        M2D_g_ulRevisitOriginEnvironment = ulUnknownBc;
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

/* ======================================================================================================
 * Fichiers de sauvegarde sur disque (lot sav) : lecture, écriture, effacement.
 *
 * Format (docs/format_sauvegarde.md) : le contenu (en-tête SAV2_tdstHeader, options du jeu, champs déclarés) est
 * d'abord sérialisé dans un tampon (SAV2_g_p_ucBuffer), en PETIT-BOUTISTE comme sur PC (le portage Mac retourne
 * les octets par CByteSwap), puis écrit compressé et chiffré :
 *   - 4 octets : clé ^ 0xA55AA55A (petit-boutiste) ; clé = rand() | 0x80018001 ;
 *   - paquets : un octet d'en-tête, puis, si son bit 7 est posé, (en-tête & 0x7f) octets du tampon, du DERNIER au
 *     premier ; sinon l'en-tête est le nombre d'octets nuls à insérer (plages de 127 au plus) ;
 *   - chaque octet écrit (en-tête compris) est combiné par ou exclusif avec l'octet faible de la clé, tournée de
 *     29 bits à gauche avant chaque octet.
 * ======================================================================================================
 *
 * EN: ======================================================================================================
 * Save files on disk (batch sav): reading, writing, erasing.
 *
 * Format (docs/format_sauvegarde.md): the content (SAV2_tdstHeader header, game options, declared fields)
 * is first serialized into a buffer (SAV2_g_p_ucBuffer), in LITTLE-ENDIAN as on PC (the Mac port swaps the
 * bytes through CByteSwap), then written compressed and encrypted:
 *   - 4 bytes: key ^ 0xA55AA55A (little-endian); key = rand() | 0x80018001;
 *   - packets: one header byte, then, if its bit 7 is set, (header & 0x7f) bytes of the buffer, from LAST
 *   to
 *     first; otherwise the header is the number of null bytes to insert (runs of 127 at most);
 *   - each byte written (header included) is XORed with the low byte of the key, rotated left by 29 bits
 *     before each byte.
 * ====================================================================================================== */

#define SAV2_C_ulBufferStep 1024                /* taille initiale du tampon, et pas d'agrandissement
                                                 * EN: initial size of the buffer, and growth step */
#define SAV2_C_ulKeyMask 0xA55AA55Au            /* masque de la clé écrite en tête du fichier
                                                 * EN: mask of the key written at the head of the file */
#define SAV2_C_ulKeyForcedBits 0x80018001u      /* bits toujours posés dans la clé | EN: bits always set in the key */
#define SAV2_C_ucPacketLiteral 0x80             /* en-tête de paquet : octets recopiés (sinon : octets nuls)
                                                 * EN: packet header: copied bytes (otherwise: null bytes) */
#define SAV2_C_ucPacketMaxCount 127
#define SAV2_C_ulGameOptionsSize 36             /* tdstGameOptions (GAM_g_stOptions) */
#define SAV2_C_ulVectorSize 12
#define SAV2_C_lMaxSaveNameLength 10            /* nom de sauvegarde : 9 caractères au plus
                                                 * EN: save name: 9 characters at most */
#define SAV2_C_ulPathSize 1024

extern ubiU32 SAV2_g_ulBufferPos;
extern ubiU32 SAV2_g_ulBufferSize;
extern ubiU8 *SAV2_g_p_ucBuffer;
extern ubiU8 SAV2_g_bKeyReady;
extern ubiU32 SAV2_g_ulKey;
extern ubiU32 SAV2_g_ulWarnedUserAboutAutoSave;
extern const ubiS32 *SAV2_g_p_lHeaderTemplate;
extern const ubiS32 *SAV2_g_p_lGameOptionsTemplate;
extern char GAM_g_szSaveLevelName[];

ubiS16 fn_swGetRedefKeyValue(int iRedef);
ubiS16 fn_swGetRedefPadValue(int iRedef);
ubiU8 FIL_fn_bValidatePath(char *p_szPath, char *p_szName);
void fn_vMyFinishWrite(R3_FILE *p_stFile);

/* Clé suivante : tournée de 29 bits à gauche (3 à droite) | EN: Next key: rotated left by 29 bits (right by 3) */
static ubiU32 SAV2_fn_ulNextKey(ubiU32 ulKey)
{
    return (ulKey << 29) | (ulKey >> 3);
}

/* memcpy de CodeWarrior : tailles 1, 2, 4 et 8 copiées directement, les autres par BlockMoveData
 * EN: CodeWarrior memcpy: sizes 1, 2, 4 and 8 copied directly, the others through BlockMoveData */
static void SAV2_fn_vCopyBytes(void *p_vDst, const void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1:
        __builtin_memcpy(p_vDst, p_vSrc, 1);
        break;
    case 2:
        __builtin_memcpy(p_vDst, p_vSrc, 2);
        break;
    case 4:
        __builtin_memcpy(p_vDst, p_vSrc, 4);
        break;
    case 8:
        __builtin_memcpy(p_vDst, p_vSrc, 8);
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, lSize);
        break;
    }
}

/* Retourne une valeur de lSize octets si c'est une taille de scalaire (1, 2 ou 4). Appliqué aussi aux noms et aux
 * chaînes (sic) : un nom de 1 ou 3 caractères (2 ou 4 octets avec le zéro final) est écrit à l'envers dans le
 * fichier sur Mac, et relu à l'endroit ; les fichiers du PC ne sont pas retournés.
 * EN: Byte-swaps a value of lSize bytes if it is a scalar size (1, 2 or 4). Also applied to names and strings
 * (sic): a name of 1 or 3 characters (2 or 4 bytes with the terminating zero) is written backwards in the
 * file on Mac, and read back the right way round; PC files are not swapped. */
static void SAV2_fn_vSwapValue(void *p_vValue, ubiS32 lSize)
{
    if ((ubiU32)(lSize - 1) <= 1 || lSize == 4)
        R3_ByteSwapDataBlock(p_vValue, lSize, 1);
}

/* Lecture : la clé, au premier paquet (petit-boutiste, démasquée)
 * EN: Reading: the key, on the first packet (little-endian, unmasked) */
static void SAV2_fn_vReadKeyIfNeeded(R3_FILE *p_stFile)
{
    if (SAV2_g_bKeyReady != 0)
        return;
    R3_ByteSwapFread(&SAV2_g_ulKey, 4, 1, p_stFile);
    SAV2_g_bKeyReady = 1;
    SAV2_g_ulKey ^= SAV2_C_ulKeyMask;
}

/* Lecture de lCount octets déchiffrés, rangés du dernier (p_ucDst[lCount - 1]) au premier ; rend le résultat du
 * dernier fread (1 : octet lu)
 * EN: Reading lCount decrypted bytes, stored from last (p_ucDst[lCount - 1]) to first; returns the result of
 * the last fread (1: byte read) */
static R3_size_t SAV2_fn_ulReadPacket(ubiU8 *p_ucDst, ubiS32 lCount, R3_FILE *p_stFile)
{
    R3_size_t ulRead = 0;
    ubiU8 *p_ucByte = p_ucDst + lCount - 1;
    ubiS32 i;

    SAV2_fn_vReadKeyIfNeeded(p_stFile);
    for (i = lCount - 1; i >= 0; i--) {
        SAV2_g_ulKey = SAV2_fn_ulNextKey(SAV2_g_ulKey);
        ulRead = fread(p_ucByte, 1, 1, p_stFile);
        *p_ucByte ^= (ubiU8)SAV2_g_ulKey;
        p_ucByte--;
    }
    return ulRead;
}

/* Lit tout le fichier dans un tampon neuf (SAV2_g_p_ucBuffer, position 0). Le tampon fait 1024 octets et n'est
 * jamais agrandi pendant la lecture (sic : un fichier qui se décode en plus de 1024 octets déborde ; ceux du jeu
 * en font 510)
 * EN: Reads the whole file into a new buffer (SAV2_g_p_ucBuffer, position 0). The buffer is 1024 bytes and is
 * never grown during reading (sic: a file that decodes to more than 1024 bytes overflows; those of the game
 * are 510) */
static void SAV2_fn_vDecodeFile(R3_FILE *p_stFile)
{
    ubiU32 ulDecoded = 0;
    ubiU8 ucHeader = 0;

    SAV2_g_bKeyReady = 0;
    SAV2_g_p_ucBuffer = (ubiU8 *)malloc(SAV2_C_ulBufferStep);
    SAV2_g_ulBufferSize = SAV2_C_ulBufferStep;
    SAV2_g_ulBufferPos = 0;
    while (SAV2_fn_ulReadPacket(&ucHeader, 1, p_stFile) == 1) {
        if (ucHeader & SAV2_C_ucPacketLiteral) {
            ucHeader &= ~SAV2_C_ucPacketLiteral;
            SAV2_fn_ulReadPacket(SAV2_g_p_ucBuffer + ulDecoded, ucHeader, p_stFile);
        } else {
            memset(SAV2_g_p_ucBuffer + ulDecoded, 0, ucHeader);
        }
        ulDecoded += ucHeader;
    }
}

/* Libère le tampon | EN: Frees the buffer */
static void SAV2_fn_vFreeBuffer(void)
{
    if (SAV2_g_p_ucBuffer == NULL)
        return;
    free(SAV2_g_p_ucBuffer);
    SAV2_g_p_ucBuffer = NULL;
    SAV2_g_ulBufferSize = 0;
    SAV2_g_ulBufferPos = 0;
}

/* Octet suivant du tampon (retourné comme une valeur d'un octet : sans effet)
 * EN: Next byte of the buffer (swapped like a one-byte value: no effect) */
static ubiU8 SAV2_fn_ucReadByte(void)
{
    ubiU8 ucValue = SAV2_g_p_ucBuffer[SAV2_g_ulBufferPos];

    R3_ByteSwapDataBlock(&ucValue, 1, 1);
    SAV2_g_ulBufferPos++;
    return ucValue;
}

/* Valeur de lSize octets du tampon (nom ou chaîne : copiée, puis retournée si 1, 2 ou 4 octets)
 * EN: Value of lSize bytes of the buffer (name or string: copied, then swapped if 1, 2 or 4 bytes) */
static void SAV2_fn_vReadValue(void *p_vDst, ubiS32 lSize)
{
    SAV2_fn_vCopyBytes(p_vDst, SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, lSize);
    SAV2_fn_vSwapValue(p_vDst, lSize);
    SAV2_g_ulBufferPos += lSize;
}

/* Tableau de lCount valeurs de lElementSize octets, retournées une à une
 * EN: Array of lCount values of lElementSize bytes, swapped one by one */
static void SAV2_fn_vReadArray(void *p_vDst, ubiS32 lElementSize, ubiS32 lCount)
{
    ubiS32 lSize = lElementSize * lCount;

    SAV2_fn_vCopyBytes(p_vDst, SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, lSize);
    R3_ByteSwapDataBlock(p_vDst, lElementSize, lCount);
    SAV2_g_ulBufferPos += lSize;
}

/* Lecture des valeurs d'un champ (déjà déclaré) depuis le tampon
 * EN: Reading the values of an (already declared) field from the buffer */
static void SAV2_fn_vReadElementValues(SAV2_tdstElement *p_stElement)
{
    ubiU8 ucNumber = p_stElement->ucNumber;
    ubiU8 ucSize, ucI;
    void *p_vBlock;

    if (ucNumber == 1) {
        switch (p_stElement->ucFlags & SAV2_C_ucTypeMask) {
        case SAV2_C_eTypeByte:
            p_stElement->uValue.ucValue = SAV2_g_p_ucBuffer[SAV2_g_ulBufferPos];
            R3_ByteSwapDataBlock(&p_stElement->uValue, 1, 1);
            SAV2_g_ulBufferPos += 1;
            break;
        case SAV2_C_eTypeShort:
            __builtin_memcpy(&p_stElement->uValue.uwValue, SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, 2);
            R3_ByteSwapDataBlock(&p_stElement->uValue, 2, 1);
            SAV2_g_ulBufferPos += 2;
            break;
        case SAV2_C_eTypeLong:
        case SAV2_C_eTypeReal:
            __builtin_memcpy(&p_stElement->uValue.ulValue, SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, 4);
            R3_ByteSwapDataBlock(&p_stElement->uValue, 4, 1);
            SAV2_g_ulBufferPos += 4;
            break;
        case SAV2_C_eTypeVector:
            /* trois réels copiés tels quels, SANS retournement (sic : les vecteurs d'un fichier Mac sont
             * gros-boutistes, ceux d'un fichier PC petit-boutistes)
             * EN: three floats copied as is, WITHOUT swapping (sic: the vectors of a Mac file are big-endian, those
             * of a PC
             * file little-endian) */
            p_vBlock = SAV2_fn_p_vAllocBlock(SAV2_C_ulVectorSize);
            p_stElement->uValue.p_stVector = (MTH3D_tdstVector *)p_vBlock;
            R3_MemMove(p_vBlock, SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, SAV2_C_ulVectorSize);
            SAV2_g_ulBufferPos += SAV2_C_ulVectorSize;
            break;
        case SAV2_C_eTypePointer:
            ucSize = SAV2_fn_ucReadByte();
            p_vBlock = SAV2_fn_p_vAllocBlock(ucSize);
            p_stElement->uValue.szString = (char *)p_vBlock;
            SAV2_fn_vReadValue(p_vBlock, ucSize);
            break;
        default:
            break;
        }
        return;
    }
    switch (p_stElement->ucFlags & SAV2_C_ucTypeMask) {
    case SAV2_C_eTypeByte:
        SAV2_fn_vReadArray(p_stElement->uValue.d_ucValues, 1, ucNumber);
        break;
    case SAV2_C_eTypeShort:
        SAV2_fn_vReadArray(p_stElement->uValue.d_uwValues, 2, ucNumber);
        break;
    case SAV2_C_eTypeLong:
    case SAV2_C_eTypeReal:
        SAV2_fn_vReadArray(p_stElement->uValue.d_ulValues, 4, ucNumber);
        break;
    case SAV2_C_eTypeVector:
        /* sic : pour CHAQUE vecteur, ucNumber * 12 octets sont recopiés dans son bloc de 12 octets (débordement)
         * et sautés dans le tampon ; voulu : 12. L'écriture fait de même : un fichier écrit par le jeu se relit.
         * EN: sic: for EACH vector, ucNumber * 12 bytes are copied into its 12-byte block (overflow) and skipped in
         * the
         * buffer; intended: 12. Writing does the same: a file written by the game can be read back. */
        for (ucI = 0; ucI < p_stElement->ucNumber; ucI++) {
            ubiS32 lSize;

            p_stElement->uValue.d_p_stVectors[ucI] = (MTH3D_tdstVector *)SAV2_fn_p_vAllocBlock(SAV2_C_ulVectorSize);
            lSize = p_stElement->ucNumber * SAV2_C_ulVectorSize;
            SAV2_fn_vCopyBytes(p_stElement->uValue.d_p_stVectors[ucI], SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos,
                               lSize);
            SAV2_g_ulBufferPos += lSize;
        }
        break;
    case SAV2_C_eTypePointer:
        for (ucI = 0; ucI < p_stElement->ucNumber; ucI++) {
            ucSize = SAV2_fn_ucReadByte();
            p_stElement->uValue.d_szStrings[ucI] = (char *)SAV2_fn_p_vAllocBlock(ucSize);
            SAV2_fn_vReadValue(p_stElement->uValue.d_szStrings[ucI], ucSize);
        }
        break;
    default:
        break;
    }
}

/* 0x19ea80 — charge la sauvegarde p_szName : champs écrits sur disque (SAV2_C_ucFlagOnDisk) libérés (les autres
 * signalés par printf), en-tête dans SAV2_g_stList, options du jeu, puis chaque champ du fichier redéclaré
 * (sauvegardé, persistant) avec ses valeurs ; options du menu et progression appliquées. Faux si le fichier ne
 * s'ouvre pas. SAV2_g_ucLastError : 1 si réussi, 0 sinon.
 * EN: loads save p_szName: fields written to disk (SAV2_C_ucFlagOnDisk) freed (the others reported by printf),
 * header into SAV2_g_stList, game options, then each field of the file redeclared (saved, persistent) with
 * its values; menu options and progress applied. False if the file does not open. SAV2_g_ucLastError: 1 on
 * success, 0 otherwise. */
ACP_tdxBool SAV2_fn_bReadAllFromDisk(char *p_szName)
{
    char szPath[SAV2_C_ulPathSize];
    char szFieldName[256];
    R3_FILE *p_stFile;
    SAV2_tdstElement *p_stElement, *p_stNext;
    ubiU8 ucNameSize, ucFlags, ucNumber;

    sprintf(szPath, "%s\\%s.sav", fn_szGetSaveGameDataPath(), p_szName);
    p_stFile = fopen(szPath, "rb");
    if (p_stFile == NULL) {
        SAV2_g_ucLastError = 0;
        return 0;
    }
    SAV2_fn_vDecodeFile(p_stFile);

    p_stElement = SAV2_g_stList.p_stFirstElement;
    p_stNext = (p_stElement != NULL) ? p_stElement->p_stNext : NULL;
    while (p_stElement != NULL) {
        if (p_stElement->ucFlags & SAV2_C_ucFlagOnDisk)
            SAV2_fn_vFreeAnElement(p_stElement);
        else
            printf("\nVar name: %s", p_stElement->szName);
        p_stElement = p_stNext;
        p_stNext = (p_stNext != NULL) ? p_stNext->p_stNext : NULL;
    }

    R3_MemMove(&SAV2_g_stList.stFixed, SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, sizeof(SAV2_tdstHeader));
    SAV2_g_ulBufferPos += sizeof(SAV2_tdstHeader);
    R3_ByteSwapApplyTemplate(&SAV2_g_stList.stFixed, SAV2_g_p_lHeaderTemplate, 1, 0);
    SAV2_g_ulWarnedUserAboutAutoSave = SAV2_g_stList.stFixed.ulWarnedUserAboutAutoSave;
    R3_MemMove(&SAV2_M_stGameOptions, SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, SAV2_C_ulGameOptionsSize);
    SAV2_g_ulBufferPos += SAV2_C_ulGameOptionsSize;
    ucNameSize = SAV2_fn_ucReadByte();
    R3_ByteSwapApplyTemplate(&SAV2_M_stGameOptions, SAV2_g_p_lGameOptionsTemplate, 1, 0);
#ifdef R3_NATIVE
    GAM_g_ulDetailsValue = SAV2_M_stGameOptions.ulDetails;
#endif
    SAV2_fn_vActualizeMenuOptionsAfterLoad();

    /* champs : taille du nom (0 : fin), nom, drapeaux, nombre de valeurs, valeurs
     * EN: fields: size of the name (0: end), name, flags, number of values, values */
    while (ucNameSize != 0) {
        SAV2_fn_vReadValue(szFieldName, ucNameSize);
        ucFlags = SAV2_fn_ucReadByte();
        ucNumber = SAV2_fn_ucReadByte();
        SAV2_fn_vDeclareAField(szFieldName, ucFlags & SAV2_C_ucTypeMask, ucNumber, 1, 1);
        SAV2_fn_vReadElementValues(SAV2_fn_p_stFindElement(szFieldName));
        ucNameSize = SAV2_fn_ucReadByte();
    }

    SAV2_fn_vFreeBuffer();
    fclose(p_stFile);
    SAV2_g_ucLastError = 1;
    return 1;
}

/* 0x19f7d0 — lit seulement l'en-tête de la sauvegarde p_szName (le fichier entier est décodé) dans *p_stHeader, et
 * l'état du fichier (fstat) dans p_vStat s'il est donné. SAV2_g_ucLastError n'est pas touché.
 * EN: reads only the header of save p_szName (the whole file is decoded) into *p_stHeader, and the file status
 * (fstat) into p_vStat if it is given. SAV2_g_ucLastError is not touched. */
ACP_tdxBool SAV2_fn_bReadHeaderFromDisk(char *p_szName, SAV2_tdstHeader *p_stHeader, void *p_vStat)
{
    char szPath[SAV2_C_ulPathSize];
    R3_FILE *p_stFile;

    sprintf(szPath, "%s\\%s.sav", fn_szGetSaveGameDataPath(), p_szName);
    p_stFile = fopen(szPath, "rb");
    if (p_stFile == NULL)
        return 0;
    SAV2_fn_vDecodeFile(p_stFile);
    R3_MemMove(p_stHeader, SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, sizeof(SAV2_tdstHeader));
    SAV2_g_ulBufferPos += sizeof(SAV2_tdstHeader);
    R3_ByteSwapApplyTemplate(p_stHeader, SAV2_g_p_lHeaderTemplate, 1, 0);
    if (p_vStat != NULL)
        fstat(fileno(p_stFile), p_vStat);
    SAV2_fn_vFreeBuffer();
    fclose(p_stFile);
    return 1;
}

/* Écriture : agrandit le tampon de 1024 octets s'il ne peut recevoir ulSize octets de plus (une seule fois : sic,
 * un ajout de plus de 1024 octets déborderait ; seul un tableau de plus de 85 vecteurs y arrive)
 * EN: Writing: grows the buffer by 1024 bytes if it cannot take ulSize more bytes (only once: sic, an addition
 * of more than 1024 bytes would overflow; only an array of more than 85 vectors gets there) */
static void SAV2_fn_vReserve(ubiU32 ulSize)
{
    if (SAV2_g_ulBufferSize < SAV2_g_ulBufferPos + ulSize) {
        SAV2_g_p_ucBuffer = (ubiU8 *)realloc(SAV2_g_p_ucBuffer, SAV2_g_ulBufferSize + SAV2_C_ulBufferStep);
        SAV2_g_ulBufferSize += SAV2_C_ulBufferStep;
    }
}

/* Écriture d'un octet dans le tampon | EN: Writing a byte into the buffer */
static void SAV2_fn_vWriteByte(ubiU8 ucValue)
{
    SAV2_fn_vReserve(1);
    SAV2_g_p_ucBuffer[SAV2_g_ulBufferPos] = ucValue;
    R3_ByteSwapDataBlock(SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, 1, 1);
    SAV2_g_ulBufferPos += 1;
}

/* Écriture d'un nom ou d'une chaîne : taille (zéro final compris, sur un octet), puis les octets (retournés si 1,
 * 2 ou 4 octets, sic)
 * EN: Writing a name or a string: size (terminating zero included, on one byte), then the bytes (swapped if 1,
 * 2 or 4 bytes, sic) */
static void SAV2_fn_vWriteString(char *const *p_p_szString)
{
    ubiU8 ucSize = (ubiU8)(strlen(*p_p_szString) + 1);
    char *szString;

    SAV2_fn_vWriteByte(ucSize);
    szString = *p_p_szString;
    SAV2_fn_vReserve(ucSize);
    SAV2_fn_vCopyBytes(SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, szString, ucSize);
    SAV2_fn_vSwapValue(SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, ucSize);
    SAV2_g_ulBufferPos += ucSize;
}

/* Écriture d'une valeur scalaire de lSize octets (2 ou 4), retournée dans le tampon
 * EN: Writing a scalar value of lSize bytes (2 or 4), swapped in the buffer */
static void SAV2_fn_vWriteScalar(const void *p_vValue, ubiS32 lSize)
{
    SAV2_fn_vReserve(lSize);
    if (lSize == 2)
        __builtin_memcpy(SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, p_vValue, 2);
    else
        __builtin_memcpy(SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, p_vValue, 4);
    R3_ByteSwapDataBlock(SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, lSize, 1);
    SAV2_g_ulBufferPos += lSize;
}

/* Écriture d'un tableau de lCount valeurs de lElementSize octets, retournées une à une
 * EN: Writing an array of lCount values of lElementSize bytes, swapped one by one */
static void SAV2_fn_vWriteArray(const void *p_vValues, ubiS32 lElementSize, ubiS32 lCount)
{
    ubiS32 lSize = lElementSize * lCount;

    SAV2_fn_vReserve(lSize);
    SAV2_fn_vCopyBytes(SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, p_vValues, lSize);
    R3_ByteSwapDataBlock(SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, lElementSize, lCount);
    SAV2_g_ulBufferPos += lSize;
}

/* Écriture d'un champ : nom, drapeaux, nombre de valeurs, valeurs
 * EN: Writing a field: name, flags, number of values, values */
static void SAV2_fn_vWriteElement(SAV2_tdstElement *p_stElement)
{
    ubiU8 ucNumber, ucI;

    SAV2_fn_vWriteString(&p_stElement->szName);
    SAV2_fn_vWriteByte(p_stElement->ucFlags);
    SAV2_fn_vWriteByte(p_stElement->ucNumber);
    ucNumber = p_stElement->ucNumber;
    if (ucNumber == 1) {
        switch (p_stElement->ucFlags & SAV2_C_ucTypeMask) {
        case SAV2_C_eTypeByte:
            SAV2_fn_vWriteByte(p_stElement->uValue.ucValue);
            break;
        case SAV2_C_eTypeShort:
            SAV2_fn_vWriteScalar(&p_stElement->uValue.uwValue, 2);
            break;
        case SAV2_C_eTypeLong:
        case SAV2_C_eTypeReal:
            SAV2_fn_vWriteScalar(&p_stElement->uValue.ulValue, 4);
            break;
        case SAV2_C_eTypeVector: {
            MTH3D_tdstVector *p_stVector = p_stElement->uValue.p_stVector;

            /* tel quel, sans retournement (voir la lecture) | EN: as is, without swapping (see reading) */
            SAV2_fn_vReserve(SAV2_C_ulVectorSize);
            R3_MemMove(SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, p_stVector, SAV2_C_ulVectorSize);
            SAV2_g_ulBufferPos += SAV2_C_ulVectorSize;
            break;
        }
        case SAV2_C_eTypePointer:
            SAV2_fn_vWriteString(&p_stElement->uValue.szString);
            break;
        default:
            break;
        }
        return;
    }
    switch (p_stElement->ucFlags & SAV2_C_ucTypeMask) {
    case SAV2_C_eTypeByte:
        SAV2_fn_vWriteArray(p_stElement->uValue.d_ucValues, 1, ucNumber);
        break;
    case SAV2_C_eTypeShort:
        SAV2_fn_vWriteArray(p_stElement->uValue.d_uwValues, 2, ucNumber);
        break;
    case SAV2_C_eTypeLong:
    case SAV2_C_eTypeReal:
        SAV2_fn_vWriteArray(p_stElement->uValue.d_ulValues, 4, ucNumber);
        break;
    case SAV2_C_eTypeVector:
        /* sic : ucNumber * 12 octets écrits pour chaque vecteur (voir la lecture)
         * EN: sic: ucNumber * 12 bytes written for each vector (see reading) */
        for (ucI = 0; ucI < p_stElement->ucNumber; ucI++) {
            ubiS32 lSize = p_stElement->ucNumber * SAV2_C_ulVectorSize;
            MTH3D_tdstVector *p_stVector = p_stElement->uValue.d_p_stVectors[ucI];

            SAV2_fn_vReserve(lSize);
            SAV2_fn_vCopyBytes(SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, p_stVector, lSize);
            SAV2_g_ulBufferPos += lSize;
        }
        break;
    case SAV2_C_eTypePointer:
        for (ucI = 0; ucI < p_stElement->ucNumber; ucI++)
            SAV2_fn_vWriteString(&p_stElement->uValue.d_szStrings[ucI]);
        break;
    default:
        break;
    }
}

/* 0x19fae0 — écrit la sauvegarde p_szName (« ODI » si le nom est vide : recopié dans p_szName ; 9 caractères au
 * plus) : en-tête rempli d'après l'état du jeu (touches, options, scores, progression, niveau), options du jeu,
 * champs SAV2_C_ucFlagOnDisk, octet nul final ; puis compression et chiffrement (fn_vMyFinishWrite).
 * SAV2_g_ucLastError : 1 si réussi, 0 sinon. Le tampon n'est pas libéré quand le nom est trop long ou le fichier
 * impossible à créer. L'heure lue (GetLocalTime) n'est pas utilisée. Après l'écriture, l'en-tête de
 * SAV2_g_stList reste au format du fichier (retourné sur Mac).
 *
 * EN: writes save p_szName ("ODI" if the name is empty: copied into p_szName; 9 characters at most): header
 * filled from the game state (keys, options, scores, progress, level), game options,
 * SAV2_C_ucFlagOnDisk fields, final null byte; then compression and encryption (fn_vMyFinishWrite).
 * SAV2_g_ucLastError: 1 on success, 0 otherwise. The buffer is not freed when the name is too long or the
 * file cannot be created. The time read (GetLocalTime) is not used. After writing, the header of
 * SAV2_g_stList stays in the file format (swapped on Mac). */
ACP_tdxBool SAV2_fn_bSaveAllOnDisk(char *p_szName)
{
    char szPath[SAV2_C_ulPathSize];
    R3_SYSTEMTIME stTime;
    SAV2_tdstGameOptionsView stOptions;
    SAV2_tdstHeader *p_stHeader = &SAV2_g_stList.stFixed;
    SAV2_tdstElement *p_stElement;
    R3_FILE *p_stFile;
    int i;

    if (strlen(p_szName) == 0)
        strcpy(p_szName, "ODI");
    sprintf(szPath, "%s\\%s.sav", fn_szGetSaveGameDataPath(), p_szName);
    GetLocalTime(&stTime);
    SAV2_g_ulKey = (ubiU32)rand() | SAV2_C_ulKeyForcedBits;
    SAV2_g_bKeyReady = 0;
    SAV2_g_p_ucBuffer = (ubiU8 *)malloc(SAV2_C_ulBufferStep);
    SAV2_g_ulBufferSize = SAV2_C_ulBufferStep;
    SAV2_g_ulBufferPos = 0;
    if (strlen(p_szName) >= SAV2_C_lMaxSaveNameLength) {
        SAV2_g_ucLastError = 0;
        return 0;
    }
    FIL_fn_bValidatePath(".", szPath);
    p_stFile = fopen(szPath, "wb");
    if (p_stFile == NULL) {
        SAV2_g_ucLastError = 0;
        return 0;
    }

    /* en-tête | EN: header */
    for (i = 0; i < SAV2_C_lNbRedefKeys; i++) {
        p_stHeader->a13_swRedefKey[i] = fn_swGetRedefKeyValue(i);
        p_stHeader->a13_swRedefPad[i] = fn_swGetRedefPadValue(i);
    }
    p_stHeader->bWideScreen = 0;
    p_stHeader->cVibrations = (ubiS8)SAV2_g_bVibrationsEnabled;
    p_stHeader->cPadInvertAxis1 = (ubiS8)IPT_g_lPadInvertAxis1;
    p_stHeader->cPadInvertAxis0 = (ubiS8)IPT_g_lPadInvertAxis0;
    p_stHeader->ulWarnedUserAboutAutoSave = SAV2_g_ulWarnedUserAboutAutoSave;
    p_stHeader->xCenteringX = 0.0f;
    p_stHeader->xCenteringY = 0.0f;
    for (i = 0; i < 2 * SAV2_C_lNbEnvironments; i++)
        p_stHeader->a20_ulEnvScore[i] = M2D_g_a_stEnvScore[i];
    strcpy(p_stHeader->szLevelName, GAM_g_szSaveLevelName);
    strcpy(p_stHeader->szGameName, GAM_g_szPlayerGameName);
    p_stHeader->a4_ulEndCodeInfo[3] = M2D_g_a4_ulEndCodeInfo[3];
    p_stHeader->a4_ulEndCodeInfo[2] = M2D_g_a4_ulEndCodeInfo[2];
    p_stHeader->a4_ulEndCodeInfo[1] = M2D_g_a4_ulEndCodeInfo[1];
    p_stHeader->a4_ulEndCodeInfo[0] = M2D_g_a4_ulEndCodeInfo[0];
    p_stHeader->ulEndOfGame = M2D_g_ulEndOfGame;
    p_stHeader->lMaxEnvNumber = M2D_g_lMaxEnvNumber;
    p_stHeader->lCurrentEnvNumber = (ubiS32)M2D_g_ulRevisitEnvironmentNumber;
    p_stHeader->ulRevisitOriginEnvironment = M2D_g_ulRevisitOriginEnvironment;
    p_stHeader->bInRevisitMode = M2D_g_bInRevisitMode;
    p_stHeader->ulRevisitScore = M2D_g_ulInitRevisitScore;
    p_stHeader->ulTotalScore = M2D_g_ulInitTotalScore;
    R3_ByteSwapApplyTemplate(p_stHeader, SAV2_g_p_lHeaderTemplate, 1, 0);
    R3_MemMove(&stOptions, &SAV2_M_stGameOptions, SAV2_C_ulGameOptionsSize);
#ifdef R3_NATIVE
    stOptions.ulDetails = GAM_g_ulDetailsValue;
#endif
    R3_ByteSwapApplyTemplate(&stOptions, SAV2_g_p_lGameOptionsTemplate, 1, 0);

    SAV2_fn_vReserve(sizeof(SAV2_tdstHeader));
    R3_MemMove(SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, p_stHeader, sizeof(SAV2_tdstHeader));
    SAV2_g_ulBufferPos += sizeof(SAV2_tdstHeader);
    SAV2_fn_vReserve(SAV2_C_ulGameOptionsSize);
    R3_MemMove(SAV2_g_p_ucBuffer + SAV2_g_ulBufferPos, &stOptions, SAV2_C_ulGameOptionsSize);
    SAV2_g_ulBufferPos += SAV2_C_ulGameOptionsSize;

    for (p_stElement = SAV2_g_stList.p_stFirstElement; p_stElement != NULL; p_stElement = p_stElement->p_stNext)
        if (p_stElement->ucFlags & SAV2_C_ucFlagOnDisk)
            SAV2_fn_vWriteElement(p_stElement);
    SAV2_fn_vWriteByte(0);

    fn_vMyFinishWrite(p_stFile);
    fclose(p_stFile);
    SAV2_g_ucLastError = 1;
    return 1;
}

/* Écriture : la clé, au premier paquet (démasquée par 0xA55AA55A, écrite en petit-boutiste octet par octet ;
 * l'original retourne le mot à la main avant fwrite)
 * EN: Writing: the key, on the first packet (unmasked by 0xA55AA55A, written in little-endian byte by byte; the
 * original swaps the word by hand before fwrite) */
static void SAV2_fn_vWriteKeyIfNeeded(R3_FILE *p_stFile)
{
    ubiU32 ulMasked;
    ubiU8 a4_ucKey[4];

    if (SAV2_g_bKeyReady != 0)
        return;
    ulMasked = SAV2_g_ulKey ^ SAV2_C_ulKeyMask;
    a4_ucKey[0] = (ubiU8)ulMasked;
    a4_ucKey[1] = (ubiU8)(ulMasked >> 8);
    a4_ucKey[2] = (ubiU8)(ulMasked >> 16);
    a4_ucKey[3] = (ubiU8)(ulMasked >> 24);
    fwrite(a4_ucKey, 4, 1, p_stFile);
    SAV2_g_bKeyReady = 1;
}

/* Écriture de lCount octets chiffrés, du dernier (p_ucSrc[lCount - 1]) au premier
 * EN: Writing lCount encrypted bytes, from last (p_ucSrc[lCount - 1]) to first */
static void SAV2_fn_vWritePacket(const ubiU8 *p_ucSrc, ubiS32 lCount, R3_FILE *p_stFile)
{
    const ubiU8 *p_ucByte = p_ucSrc + lCount - 1;
    ubiU8 ucOut;
    ubiS32 i;

    SAV2_fn_vWriteKeyIfNeeded(p_stFile);
    for (i = lCount - 1; i >= 0; i--) {
        SAV2_g_ulKey = SAV2_fn_ulNextKey(SAV2_g_ulKey);
        ucOut = (ubiU8)SAV2_g_ulKey ^ *p_ucByte;
        fwrite(&ucOut, 1, 1, p_stFile);
        p_ucByte--;
    }
}

/* 0x1a0be0 — compresse et chiffre le tampon (SAV2_g_ulBufferPos octets) dans le fichier, puis le libère : plages
 * d'octets nuls et plages d'octets non nuls alternées, 127 au plus par paquet (une plage plus longue continue
 * dans un paquet du même genre ; une plage vide donne un paquet vide)
 * EN: compresses and encrypts the buffer (SAV2_g_ulBufferPos bytes) into the file, then frees it: alternating
 * runs of null bytes and runs of non-null bytes, 127 at most per packet (a longer run continues in a packet
 * of the same kind; an empty run gives an empty packet) */
void fn_vMyFinishWrite(R3_FILE *p_stFile)
{
    ubiU32 ulPos = 0;
    ubiU32 ulEnd;
    ubiU8 *p_ucData;
    ubiU8 ucCount = 0;

    if (SAV2_g_p_ucBuffer == NULL)
        return;
    while (ulPos < SAV2_g_ulBufferPos) {
        do {                                            /* octets nuls : l'en-tête seul
                                                         * EN: null bytes: the header alone */
            ucCount = 0;
            ulEnd = SAV2_g_ulBufferPos;
            p_ucData = SAV2_g_p_ucBuffer + ulPos;
            while (p_ucData[ucCount] == 0 && ulPos + ucCount < ulEnd && ucCount < SAV2_C_ucPacketMaxCount)
                ucCount++;
            SAV2_fn_vWritePacket(&ucCount, 1, p_stFile);
            ulPos += ucCount;
        } while (ucCount == SAV2_C_ucPacketMaxCount);
        do {                                            /* octets non nuls : en-tête, puis les octets
                                                         * EN: non-null bytes: header, then the bytes */
            ubiU8 ucHeader;

            ucCount = 0;
            ulEnd = SAV2_g_ulBufferPos;
            p_ucData = SAV2_g_p_ucBuffer + ulPos;
            while (p_ucData[ucCount] != 0 && ulPos + ucCount < ulEnd && ucCount < SAV2_C_ucPacketMaxCount)
                ucCount++;
            ucHeader = ucCount | SAV2_C_ucPacketLiteral;
            SAV2_fn_vWritePacket(&ucHeader, 1, p_stFile);
            SAV2_fn_vWritePacket(SAV2_g_p_ucBuffer + ulPos, ucCount, p_stFile);
            ulPos += ucCount;
        } while (ucCount == SAV2_C_ucPacketMaxCount);
    }
    free(SAV2_g_p_ucBuffer);
    SAV2_g_p_ucBuffer = NULL;
    SAV2_g_ulBufferPos = 0;
    SAV2_g_ulBufferSize = 0;
}

/* 0x19e9c0 — efface le fichier de la sauvegarde p_szName ; SAV2_g_ucLastError : 1 si réussi, 0 sinon
 * EN: erases the file of save p_szName; SAV2_g_ucLastError: 1 on success, 0 otherwise */
ACP_tdxBool SAV2_fn_bRemoveSaveFromDisk(char *p_szName)
{
    char szPath[SAV2_C_ulPathSize];

    sprintf(szPath, "%s\\%s.sav", fn_szGetSaveGameDataPath(), p_szName);
    if (R3_Unlink(szPath) == 0) {
        SAV2_g_ucLastError = 1;
        return 1;
    }
    SAV2_g_ucLastError = 0;
    return 0;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
static const int r3d_189d8[1] = {1};   /* données+0x189d8, sans nom (taille supposée) */
static const int r3d_18aa0[1] = {1};   /* données+0x18aa0, sans nom (taille supposée) */
char GAM_g_szPlayerGameName[20];   /* données+0x24c4d0 */
ubiU32 M2D_g_ulRevisitOriginEnvironment;   /* données+0x2572a0 */
ubiU8 SAV2_g_a_ucTypeSize[8];   /* données+0x24c4fc */
ubiU8 SAV2_g_bKeyReady;   /* données+0x24c4c8 */
ubiS32 SAV2_g_bVibrationsEnabled = 1;   /* données+0x1248c */
const ubiS32 *SAV2_g_p_lGameOptionsTemplate = r3d_18aa0;   /* données+0x18b18 */
const ubiS32 *SAV2_g_p_lHeaderTemplate = r3d_189d8;   /* données+0x18a98 */
FIL_tdstFileNameList_ *SAV2_g_p_stExistingSaveFiles;   /* données+0x24c504 */
ubiU8 *SAV2_g_p_ucBuffer;   /* données+0x24c4c4 */
SAV2_tdstList SAV2_g_stList;   /* données+0x24c508 */
ubiU8 SAV2_g_ucLastError;   /* données+0x24c5fc */
ubiU8 SAV2_g_ucModuleId = 0xffu;   /* données+0x133c5 */
ubiU32 SAV2_g_ulBufferPos;   /* données+0x24c4bc */
ubiU32 SAV2_g_ulBufferSize;   /* données+0x24c4c0 */
ubiU32 SAV2_g_ulKey;   /* données+0x24c4cc */
ubiU32 SAV2_g_ulWarnedUserAboutAutoSave;   /* données+0x24c4f8 */
#endif /* R3_NATIVE */
