/*
 * sav2.c — module SAV2 : liste des sauvegardes existantes, déclaration de valeurs à sauvegarder.
 * Globales : src/sav2/globals.tsv.
 */
#include "sav2.h"

extern ubiS32 SAV2_g_bVibrationsEnabled;
extern ubiU8 SAV2_g_ucModuleId;
extern FIL_tdstFileNameList_ *SAV2_g_p_stExistingSaveFiles;
extern ubiU8 SAV2_g_ucLastError;
extern tdstBlockInfoPriv_ *MMG_g_a_p_stBlockInfoPriv[];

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

/* 0x1a10e0 */
void *SAV2_fn_xGetASingleValue(char *p_szName, void *p_vValue)
{
    return SAV2_fn_xGetAValueAtIndex(p_szName, 0, p_vValue);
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
