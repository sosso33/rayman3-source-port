/*
 * sai.c — module SAI : liste des valeurs enregistrées (insertion, retrait, restauration par moment).
 * Globales : src/sai/globals.tsv.
 * EN: sai.c — SAI module: list of saved values (insertion, removal, restoration by moment).
 * Globals: src/sai/globals.tsv.
 */
#include "sai.h"
#include "../platform/r3_port.h"

extern ubiU8 SAI_g_ucModuleId;
extern SAI_tdstInternalStructure SAI_g_stInternalStructure;

/* Bits « quand » vérifiés par SAI_fn_eVerifyFlags (noms supposés)
 * EN: "When" bits checked by SAI_fn_eVerifyFlags (names assumed) */
#define SAI_C_uwFlag04 0x0004
#define SAI_C_uwFlag08 0x0008
#define SAI_C_uwFlagsInvalidAlone 0x0032  /* bits qui exigent 0x80 ou 0x200 absents
                                           * EN: bits that require 0x80 or 0x200 to be absent */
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

/* Retire de la liste l'élément p_stEntry, précédé de p_stPrev (NULL s'il est en tête)
 * EN: Removes element p_stEntry from the list, preceded by p_stPrev (NULL if it is at the head) */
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

/* 0x165610 : retire de la liste (sans les libérer) les éléments du bloc mémoire donné
 * EN: removes from the list (without freeing them) the elements of the given memory block */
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

/* 0x164b20 : oublie les valeurs enregistrées dans la mémoire du niveau
 * EN: forgets the values saved in the level memory */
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

/* 0x164c80 : restaure toutes les valeurs dont les bits « quand » contiennent uwWhen
 * EN: restores all values whose "when" bits contain uwWhen */
ubiU8 SAI_fn_bInitAllTableWhen(SAI_tdstInternalStructure *p_stList, ubiU16 uwWhen)
{
    SAI_tdstListEntry *p_stEntry;

    for (p_stEntry = p_stList->p_stFirst; p_stEntry != NULL; p_stEntry = p_stEntry->p_stNext) {
        if ((uwWhen & p_stEntry->uwFlags) == uwWhen)
            SAI_fn_bRestoreAnElementFromList(p_stEntry);
    }
    return 1;
}

/* 0x1654f0 : contrôle et complète les bits « quand » (signale les combinaisons incohérentes)
 * EN: checks and completes the "when" bits (signals inconsistent combinations) */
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

/* 0x165340 : retire de la liste l'élément de clé p_vData et de mêmes bits « quand » (sans le libérer)
 * EN: removes from the list the element with key p_vData and the same "when" bits (without freeing it) */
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

/* 0x165830 : adresse de la copie enregistrée d'une valeur (NULL si absente)
 * EN: address of the saved copy of a value (NULL if absent) */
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
        return &p_stEntry->uValue;
    case SAI_C_uwTypeArray:
        /* la copie d'un tableau est allouée à part | EN: the copy of an array is allocated separately */
        return p_stEntry->uValue.stArray.p_vCopy;
    default:
        return NULL;
    }
}

/* 0x165960 */
ubiU8 SAI_fn_bRemoveValueFromTable(void *p_vData, ubiU16 uwFlags)
{
    return SAI_fn_bFreeAnElementFromList(&SAI_g_stInternalStructure, p_vData, uwFlags);
}

/* 0x1659d0 : un vecteur est enregistré comme un tableau de 12 octets | EN: a vector is saved as a 12-byte array */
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

/* 0x165c00 : pour un booléen, la « taille » transmise est la valeur à enregistrer (supposé)
 * EN: for a boolean, the "size" passed is the value to save (assumed) */
ubiU8 SAI_fn_bInsertBoolInTable(void *p_vData, ubiU8 bValue, ubiU16 uwFlags)
{
    return SAI_fn_bInsertAnElementInList(&SAI_g_stInternalStructure, p_vData, bValue, SAI_C_uwTypeBool, uwFlags);
}

/* ---- Vague 7 : enregistrement et restauration d'une valeur ----
 * EN: ---- Wave 7: saving and restoring a value ---- */

#define SAI_C_uwErrNotEnoughMemory 4
#define SAI_C_uwErrArraySizeChanged 6     /* supposé : un même tableau réenregistré avec une autre taille
                                           * EN: assumed: one same array saved again with another size */
#define SAI_C_uwNoBlock 0xffff            /* pointeur nul ou hors des blocs du gestionnaire de mémoire
                                           * EN: null pointer or outside the memory manager's blocks */
#define SAI_C_ucNoBitInMask 10            /* rang « aucun bit » d'un masque de booléen nul
                                           * EN: "no bit" rank of a null boolean mask */

/* Copie de ulSize octets : 1, 2, 4 et 8 octets copiés directement, le reste par R3_MemMove
 * EN: Copy of ulSize bytes: 1, 2, 4 and 8 bytes copied directly, the rest by R3_MemMove */
static void SAI_fn_vCopyValue(void *p_vDst, const void *p_vSrc, ubiU32 ulSize)
{
    ubiU32 ulWord0, ulWord1;

    switch (ulSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(const ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(const ubiU16 *)p_vSrc;
        break;
    case 4:
        *(ubiU32 *)p_vDst = *(const ubiU32 *)p_vSrc;
        break;
    case 8:
        /* l'original copie les 8 octets par un flottant double (lfd/stfd) : tout lu avant d'écrire
         * EN: the original copies the 8 bytes through a double float (lfd/stfd): all read before writing */
        ulWord0 = ((const ubiU32 *)p_vSrc)[0];
        ulWord1 = ((const ubiU32 *)p_vSrc)[1];
        ((ubiU32 *)p_vDst)[0] = ulWord0;
        ((ubiU32 *)p_vDst)[1] = ulWord1;
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, ulSize);
        break;
    }
}

/* 0x164d30 : remet à l'adresse enregistrée la valeur sauvegardée ; 0 si le type est inconnu
 * EN: puts the saved value back at the recorded address; 0 if the type is unknown */
ubiU8 SAI_fn_bRestoreAnElementFromList(SAI_tdstListEntry *p_stEntry)
{
    ubiU32 ulWord0, ulWord1;

    switch (p_stEntry->uwFlags & SAI_C_uwTypeMask) {
    case SAI_C_uwTypeBool:
        /* sic : l'original efface les bits de la valeur enregistrée puis les remet ; un bit enregistré à 0
         * n'est donc jamais remis à 0 (il fallait sans doute effacer le bit de rang ucBitIndex)
         * EN: sic: the original clears the bits of the saved value then sets them again; a bit saved as 0 is
         * therefore
         * never reset to 0 (it was probably meant to clear the bit of rank ucBitIndex) */
        *(ubiU8 *)p_stEntry->p_vData &= (ubiU8)~p_stEntry->uValue.stBool.ucMaskedValue;
        *(ubiU8 *)p_stEntry->p_vData |= p_stEntry->uValue.stBool.ucMaskedValue;
        break;
    case SAI_C_uwTypeChar:
        *(ubiU8 *)p_stEntry->p_vData = p_stEntry->uValue.ucChar;
        break;
    case SAI_C_uwTypeShort:
        *(ubiU16 *)p_stEntry->p_vData = p_stEntry->uValue.uwShort;
        break;
    case SAI_C_uwTypeReal:
        *(ubiU32 *)p_stEntry->p_vData = p_stEntry->uValue.a_ulSavedValue[0];
        break;
    case SAI_C_uwTypeLong:
        ulWord0 = p_stEntry->uValue.a_ulSavedValue[0];
        ulWord1 = p_stEntry->uValue.a_ulSavedValue[1];
        ((ubiU32 *)p_stEntry->p_vData)[1] = ulWord1;
        ((ubiU32 *)p_stEntry->p_vData)[0] = ulWord0;
        break;
    case SAI_C_uwTypePointer:
        /* remet le mot enregistré tel quel (décalage dans le bloc si le pointeur était dans un bloc)
         * EN: puts the saved word back as is (offset in the block if the pointer was in a block) */
        *(void **)p_stEntry->p_vData = p_stEntry->uValue.stPointer.p_vValue;
        break;
    case SAI_C_uwTypeArray:
        SAI_fn_vCopyValue(p_stEntry->p_vData, p_stEntry->uValue.stArray.p_vCopy, p_stEntry->uValue.stArray.ulSize);
        break;
    default:
        return 0;
    }
    return 1;
}

/* Erreur du module après effacement de la précédente | EN: Module error after clearing the previous one */
static void SAI_fn_vClearAndError(ubiU16 uwError)
{
    Erm_fn_ClearLastError(0);
    SAI_fn_vError(uwError);
}

/* 0x164f10 : enregistre la valeur à l'adresse p_vData (crée l'élément s'il n'existe pas pour ces bits « quand ») ;
 * pour un booléen, ulSize est le masque des bits enregistrés ; 0 si le type est inconnu
 * EN: saves the value at address p_vData (creates the element if it does not exist for these "when" bits); for
 * a boolean, ulSize is the mask of the saved bits; 0 if the type is unknown */
ubiU8 SAI_fn_bInsertAnElementInList(SAI_tdstInternalStructure *p_stList, void *p_vData, ubiU32 ulSize,
                                    ubiU16 uwType, ubiU16 uwFlags)
{
    ubiU32 ulWhen = SAI_fn_eVerifyFlags(uwFlags);
    SAI_tdstListEntry *p_stEntry = fn_hSearchAnElementInList(p_stList, p_vData, (ubiU16)ulWhen);
    ubiU16 uwBlockId;
    void *p_vBlockBegin;
    ubiU8 ucMask, ucBit;
    ubiU32 ulWord0, ulWord1;

    if (p_stEntry == NULL) {
        p_stEntry = HMU_fn_p_vMalloc(sizeof(SAI_tdstListEntry), 1);
        if (p_stEntry == NULL)
            SAI_fn_vClearAndError(SAI_C_uwErrNotEnoughMemory);
        memset(p_stEntry, 0, sizeof(SAI_tdstListEntry));     /* même si l'allocation a échoué (sic)
                                                              * EN: even if the allocation failed (sic) */
        p_stEntry->ucMemoryLevel = HMU_fn_ucGetActualNormalMemoryBlockUsed();
        /* vague 10 : condition inversée corrigée (greffe sur Intro_15, 0x164fec : bf eq = type différent de
         * booléen → en tête)
         * EN: wave 10: inverted condition fixed (graft on Intro_15, 0x164fec: bf eq = type other than boolean → at
         * the
         * head) */
        if (uwType == SAI_C_uwTypeBool) {
            /* booléens en queue de liste | EN: booleans at the tail of the list */
            p_stEntry->p_stNext = NULL;
            if (p_stList->p_stLast != NULL)
                p_stList->p_stLast->p_stNext = p_stEntry;
            else
                p_stList->p_stFirst = p_stEntry;
            p_stList->p_stLast = p_stEntry;
        } else {
            /* autres valeurs en tête de liste | EN: other values at the head of the list */
            p_stEntry->p_stNext = p_stList->p_stFirst;
            p_stList->p_stFirst = p_stEntry;
            if (p_stList->p_stLast == NULL)
                p_stList->p_stLast = p_stEntry;
        }
    }
    p_stEntry->p_vData = p_vData;

    switch (uwType) {
    case SAI_C_uwTypeBool:
        p_stEntry->uwFlags = (ubiU16)(ulWhen | SAI_C_uwTypeBool);
        ucMask = (ubiU8)ulSize;
        for (ucBit = 0; ucBit < 8; ucBit++) {
            if (ucMask & 1)
                break;
            ucMask >>= 1;
        }
        if (ucBit >= 8)
            ucBit = SAI_C_ucNoBitInMask;
        p_stEntry->uValue.stBool.ucBitIndex = ucBit;
        p_stEntry->uValue.stBool.ucMaskedValue = *(ubiU8 *)p_vData & (ubiU8)ulSize;
        break;
    case SAI_C_uwTypeChar:
        p_stEntry->uwFlags = (ubiU16)(ulWhen | SAI_C_uwTypeChar);
        p_stEntry->uValue.ucChar = *(ubiU8 *)p_vData;
        break;
    case SAI_C_uwTypeShort:
        p_stEntry->uwFlags = (ubiU16)(ulWhen | SAI_C_uwTypeShort);
        p_stEntry->uValue.uwShort = *(ubiU16 *)p_vData;
        break;
    case SAI_C_uwTypeReal:
        p_stEntry->uwFlags = (ubiU16)(ulWhen | SAI_C_uwTypeReal);
        p_stEntry->uValue.a_ulSavedValue[0] = *(ubiU32 *)p_vData;
        break;
    case SAI_C_uwTypeLong:
        p_stEntry->uwFlags = (ubiU16)(ulWhen | SAI_C_uwTypeLong);
        ulWord0 = ((ubiU32 *)p_vData)[0];
        ulWord1 = ((ubiU32 *)p_vData)[1];
        p_stEntry->uValue.a_ulSavedValue[1] = ulWord1;
        p_stEntry->uValue.a_ulSavedValue[0] = ulWord0;
        break;
    case SAI_C_uwTypePointer:
        p_stEntry->uwFlags = (ubiU16)(ulWhen | SAI_C_uwTypePointer);
        if (*(void **)p_vData != NULL) {
            /* pointeur rangé comme décalage dans son bloc mémoire (adresse brute s'il est hors bloc)
             * EN: pointer stored as an offset in its memory block (raw address if outside a block) */
            Mmg_fn_vWhereIs(*(void **)p_vData, &uwBlockId, &p_vBlockBegin);
            p_stEntry->uValue.stPointer.uwBlockId = uwBlockId;
            if (uwBlockId == SAI_C_uwNoBlock)
                p_stEntry->uValue.stPointer.p_vValue = *(void **)p_vData;
            else
                p_stEntry->uValue.stPointer.p_vValue =
                    (void *)((ubiU8 *)*(void **)p_vData - (ubiU8 *)p_vBlockBegin);
        } else {
            p_stEntry->uValue.stPointer.uwBlockId = SAI_C_uwNoBlock;
            p_stEntry->uValue.stPointer.p_vValue = NULL;
        }
        break;
    case SAI_C_uwTypeArray:
        p_stEntry->uwFlags = (ubiU16)(ulWhen | SAI_C_uwTypeArray);
        if (p_stEntry->uValue.stArray.p_vCopy == NULL) {
            /* première fois : copie allouée, taille arrondie à 16 octets
             * EN: first time: copy allocated, size rounded to 16 bytes */
            p_stEntry->uValue.stArray.p_vCopy = HMU_fn_p_vMalloc((ulSize + 15) & ~15u, 1);
            if (p_stEntry->uValue.stArray.p_vCopy == NULL)
                SAI_fn_vClearAndError(SAI_C_uwErrNotEnoughMemory);
            p_stEntry->uValue.stArray.ulSize = ulSize;
        }
        if (p_stEntry->uValue.stArray.ulSize != ulSize)
            SAI_fn_vClearAndError(SAI_C_uwErrArraySizeChanged);
        else
            SAI_fn_vCopyValue(p_stEntry->uValue.stArray.p_vCopy, p_vData, ulSize);
        break;
    default:
        return 0;
    }
    return 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
SAI_tdstInternalStructure SAI_g_stInternalStructure;   /* données+0x275068 */
ubiU8 SAI_g_ucModuleId = 0xffu;   /* données+0x133cb */
#endif /* R3_NATIVE */
