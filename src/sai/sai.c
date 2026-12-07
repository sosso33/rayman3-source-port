/*
 * sai.c — module SAI : liste des valeurs enregistrées (insertion, retrait, restauration par moment).
 * Globales : src/sai/globals.tsv.
 */
#include "sai.h"

extern ubiU8 SAI_g_ucModuleId;
extern SAI_tdstInternalStructure SAI_g_stInternalStructure;

/* Bits « quand » vérifiés par SAI_fn_eVerifyFlags (noms supposés) */
#define SAI_C_uwFlag04 0x0004
#define SAI_C_uwFlag08 0x0008
#define SAI_C_uwFlagsInvalidAlone 0x0032  /* bits qui exigent 0x80 ou 0x200 absents */
#define SAI_C_uwFlag40 0x0040
#define SAI_C_uwFlag80 0x0080
#define SAI_C_uwFlag100 0x0100
#define SAI_C_uwFlag200 0x0200

#define SAI_C_uwErrIncompatibleFlags 5
#define SAI_C_uwErrBadFlags 9

static void SAI_fn_vError(ubiU16 uwError)
{
    Erm_fn_v_UpdateLastError(8, SAI_g_ucModuleId, 0, uwError, -1, 255, 255, NULL);
}

/* Retire de la liste l'élément p_stEntry, précédé de p_stPrev (NULL s'il est en tête) */
static void SAI_fn_vUnlink(SAI_tdstInternalStructure *p_stList, SAI_tdstListEntry *p_stPrev,
                           SAI_tdstListEntry *p_stEntry)
{
    if (p_stPrev != NULL)
        p_stPrev->p_stNext = p_stEntry->p_stNext;
    else
        p_stList->p_stFirst = p_stEntry->p_stNext;
    if (p_stEntry->p_stNext == NULL)
        p_stList->p_stLast = p_stPrev;
}

/* 0x165610 : retire de la liste (sans les libérer) les éléments du bloc mémoire donné */
void SAI_fn_vIsolateAllListEntryByMemoryLevel(SAI_tdstInternalStructure *p_stList, ubiU8 ucMemoryLevel)
{
    SAI_tdstListEntry *p_stEntry;
    SAI_tdstListEntry *p_stPrev = NULL;

    for (p_stEntry = p_stList->p_stFirst; p_stEntry != NULL; p_stEntry = p_stEntry->p_stNext) {
        if (p_stEntry->ucMemoryLevel == ucMemoryLevel)
            SAI_fn_vUnlink(p_stList, p_stPrev, p_stEntry);
        else
            p_stPrev = p_stEntry;
    }
}

/* 0x164b20 : oublie les valeurs enregistrées dans la mémoire du niveau */
void SAI_fn_vFreeLevelMemory(void)
{
    SAI_fn_vIsolateAllListEntryByMemoryLevel(&SAI_g_stInternalStructure, HMU_fn_ucGetLevelNormalMemoryBlock());
}

/* 0x164b80 */
void SAI_fn_vFirstInit(void)
{
    if (SAI_g_ucModuleId == 255)
        SAI_g_ucModuleId = Erm_fn_ucInitErrMsg();
    SAI_g_stInternalStructure.p_stFirst = NULL;
    SAI_g_stInternalStructure.p_stLast = NULL;
}

/* 0x164c80 : restaure toutes les valeurs dont les bits « quand » contiennent uwWhen */
ubiU8 SAI_fn_bInitAllTableWhen(SAI_tdstInternalStructure *p_stList, ubiU16 uwWhen)
{
    SAI_tdstListEntry *p_stEntry;

    for (p_stEntry = p_stList->p_stFirst; p_stEntry != NULL; p_stEntry = p_stEntry->p_stNext) {
        if ((uwWhen & p_stEntry->uwFlags) == uwWhen)
            SAI_fn_bRestoreAnElementFromList(p_stEntry);
    }
    return 1;
}

/* 0x1654f0 : contrôle et complète les bits « quand » (signale les combinaisons incohérentes) */
ubiU32 SAI_fn_eVerifyFlags(ubiU16 uwFlags)
{
    ubiU32 ulFlag40 = uwFlags & SAI_C_uwFlag40;
    ubiU32 ulFlags = uwFlags & SAI_C_uwWhenMask;

    if ((ulFlag40 != 0 && (ulFlags & SAI_C_uwFlag80) != 0) ||
        ((ulFlags & SAI_C_uwFlag100) != 0 && (ulFlags & SAI_C_uwFlag200) != 0)) {
        Erm_fn_ClearLastError(0);
        SAI_fn_vError(SAI_C_uwErrIncompatibleFlags);
    }
    if (ulFlag40 != 0 || (ulFlags & SAI_C_uwFlag80) != 0)
        ulFlags |= SAI_C_uwFlag04;
    if ((ulFlags & SAI_C_uwFlag100) != 0 || (ulFlags & SAI_C_uwFlag200) != 0)
        ulFlags |= SAI_C_uwFlag08;
    if (((ulFlags & SAI_C_uwFlag80) != 0 || (ulFlags & SAI_C_uwFlag200) != 0) &&
        (ulFlags & SAI_C_uwFlagsInvalidAlone) != 0)
        SAI_fn_vError(SAI_C_uwErrBadFlags);
    return ulFlags;
}

/* 0x165340 : retire de la liste l'élément de clé p_vData et de mêmes bits « quand » (sans le libérer) */
ubiU8 SAI_fn_bFreeAnElementFromList(SAI_tdstInternalStructure *p_stList, void *p_vData, ubiU16 uwFlags)
{
    SAI_tdstListEntry *p_stPrev = NULL;
    SAI_tdstListEntry *p_stEntry = p_stList->p_stFirst;
    ubiU8 bFound = 0;
    ubiU16 uwWhen = (ubiU16)SAI_fn_eVerifyFlags(uwFlags);

    for (; p_stEntry != NULL; p_stEntry = p_stEntry->p_stNext) {
        if (p_stEntry->p_vData == p_vData && (p_stEntry->uwFlags & SAI_C_uwWhenMask) == uwWhen) {
            bFound = 1;
            break;
        }
        p_stPrev = p_stEntry;
    }
    if (bFound)
        SAI_fn_vUnlink(p_stList, p_stPrev, p_stEntry);
    return bFound;
}

/* 0x165750 */
ubiU8 SAI_fn_bInitAllWhen(ubiU16 uwWhen)
{
    return SAI_fn_bInitAllTableWhen(&SAI_g_stInternalStructure, uwWhen);
}

/* 0x1657b0 */
ubiU8 SAI_fn_bInsertArrayInTable(void *p_vData, ubiU32 ulSize, ubiU16 uwFlags)
{
    return SAI_fn_bInsertAnElementInList(&SAI_g_stInternalStructure, p_vData, ulSize, SAI_C_uwTypeArray, uwFlags);
}

/* 0x165830 : adresse de la copie enregistrée d'une valeur (NULL si absente) */
void *SAI_fn_p_vGetTableValuePointerOf(void *p_vData, ubiU16 uwFlags)
{
    ubiU32 ulWhen = SAI_fn_eVerifyFlags(uwFlags);
    SAI_tdstListEntry *p_stEntry = fn_hSearchAnElementInList(&SAI_g_stInternalStructure, p_vData, (ubiU16)ulWhen);

    if (p_stEntry == NULL)
        return NULL;
    switch (p_stEntry->uwFlags & SAI_C_uwTypeMask) {
    case SAI_C_uwTypeChar:
    case SAI_C_uwTypeShort:
    case SAI_C_uwTypeReal:
    case SAI_C_uwTypeLong:
    case SAI_C_uwTypePointer:
    case SAI_C_uwTypeBool:
        return p_stEntry->a_ulSavedValue;
    case SAI_C_uwTypeArray:
        /* la copie d'un tableau est allouée à part */
        return (void *)p_stEntry->a_ulSavedValue[0];
    default:
        return NULL;
    }
}

/* 0x165960 */
ubiU8 SAI_fn_bRemoveValueFromTable(void *p_vData, ubiU16 uwFlags)
{
    return SAI_fn_bFreeAnElementFromList(&SAI_g_stInternalStructure, p_vData, uwFlags);
}

/* 0x1659d0 : un vecteur est enregistré comme un tableau de 12 octets */
ubiU8 SAI_fn_bInsertMTHVectorInTable(void *p_vData, ubiU16 uwFlags)
{
    return SAI_fn_bInsertAnElementInList(&SAI_g_stInternalStructure, p_vData, 12, SAI_C_uwTypeArray, uwFlags);
}

/* 0x165a40 0x165b20 */
ubiU8 SAI_fn_bInsertMTHRealInTable(void *p_vData, ubiU16 uwFlags)
{
    return SAI_fn_bInsertAnElementInList(&SAI_g_stInternalStructure, p_vData, 4, SAI_C_uwTypeReal, uwFlags);
}

/* 0x165ab0 */
ubiU8 SAI_fn_bInsertPointerInTable(void *p_vData, ubiU16 uwFlags)
{
    return SAI_fn_bInsertAnElementInList(&SAI_g_stInternalStructure, p_vData, 8, SAI_C_uwTypePointer, uwFlags);
}

/* 0x165b90 */
ubiU8 SAI_fn_bInsertCharInTable(void *p_vData, ubiU16 uwFlags)
{
    return SAI_fn_bInsertAnElementInList(&SAI_g_stInternalStructure, p_vData, 1, SAI_C_uwTypeChar, uwFlags);
}

/* 0x165c00 : pour un booléen, la « taille » transmise est la valeur à enregistrer (supposé) */
ubiU8 SAI_fn_bInsertBoolInTable(void *p_vData, ubiU8 bValue, ubiU16 uwFlags)
{
    return SAI_fn_bInsertAnElementInList(&SAI_g_stInternalStructure, p_vData, bValue, SAI_C_uwTypeBool, uwFlags);
}
