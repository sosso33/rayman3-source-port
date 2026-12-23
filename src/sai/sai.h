/*
 * sai.h — module SAI (sauvegarde et restauration de valeurs du moteur à des moments donnés : chargement de
 * niveau, mort du joueur…). Dispositions d'après les accès du code.
 * EN: sai.h — SAI module (saving and restoring engine values at given moments: level loading, player death…).
 * Layouts based on the code's accesses.
 */
#ifndef R3_SAI_H
#define R3_SAI_H

#include "../platform/r3_base.h"

/* Une valeur enregistrée | EN: A saved value */
typedef struct SAI_tdstListEntry {
    struct SAI_tdstListEntry *p_stNext;       /* +0x00 */
    void *p_vData;                            /* +0x04 adresse de la valeur sauvegardée (clé de recherche)
                                               * EN: +0x04 address of the saved value (search key) */
    union {                                   /* +0x08 copie de la valeur, selon le type
                                               * EN: +0x08 copy of the value, depending on the type */
        ubiU32 a_ulSavedValue[2];             /* réel (un mot), type 0x4000 (deux mots)
                                               * EN: float (one word), type 0x4000 (two words) */
        ubiU8 ucChar;                         /* +0x08 */
        ubiU16 uwShort;                       /* +0x08 */
        struct {
            ubiU8 ucBitIndex;                 /* +0x08 rang du bit le plus bas du masque (10 si masque nul)
                                               * EN: +0x08 rank of the lowest bit of the mask (10 if null mask) */
            ubiU8 ucMaskedValue;              /* +0x09 valeur & masque au moment de l'enregistrement
                                               * EN: +0x09 value & mask at the time of saving */
        } stBool;
        struct {
            void *p_vCopy;                    /* +0x08 copie allouée à part | EN: +0x08 copy allocated separately */
            ubiU32 ulSize;                    /* +0x0c taille en octets | EN: +0x0c size in bytes */
        } stArray;
        struct {
            void *p_vValue;                   /* +0x08 décalage dans le bloc mémoire, ou adresse si hors bloc
                                               * EN: +0x08 offset in the memory block, or address if outside a block */
            ubiU16 uwBlockId;                 /* +0x0c bloc (0xffff : hors bloc ou pointeur nul)
                                               * EN: +0x0c block (0xffff: outside a block or null pointer) */
        } stPointer;
    } uValue;
    ubiU16 uwFlags;                           /* +0x10 bits 0-9 : quand restaurer ; bits 10-15 : type
                                               * EN: +0x10 bits 0-9: when to restore; bits 10-15: type */
    ubiU8 ucMemoryLevel;                      /* +0x12 bloc mémoire (fixe / niveau)
                                               * EN: +0x12 memory block (fix / level) */
    ubiU8 aPad13[0x18 - 0x13];                /* allocation de 24 octets | EN: 24-byte allocation */
} SAI_tdstListEntry;
R3_CHECK_OFFSET(SAI_tdstListEntry, uValue, 0x08);
R3_CHECK_OFFSET(SAI_tdstListEntry, uwFlags, 0x10);
R3_CHECK_OFFSET(SAI_tdstListEntry, ucMemoryLevel, 0x12);

/* Liste des valeurs enregistrées | EN: List of saved values */
typedef struct SAI_tdstInternalStructure {
    SAI_tdstListEntry *p_stFirst;             /* +0x00 */
    SAI_tdstListEntry *p_stLast;              /* +0x04 */
} SAI_tdstInternalStructure;

/* Bits « quand » (uwFlags & SAI_C_uwWhenMask) | EN: "When" bits (uwFlags & SAI_C_uwWhenMask) */
#define SAI_C_uwWhenMask 0x03ff
/* Types de valeur (uwFlags & SAI_C_uwTypeMask) | EN: Value types (uwFlags & SAI_C_uwTypeMask) */
#define SAI_C_uwTypeMask 0xfc00
#define SAI_C_uwTypeChar 0x1000
#define SAI_C_uwTypeShort 0x2000      /* supposé | EN: assumed */
#define SAI_C_uwTypeReal 0x3000
#define SAI_C_uwTypeLong 0x4000       /* supposé | EN: assumed */
#define SAI_C_uwTypeArray 0x5000
#define SAI_C_uwTypePointer 0x7000
#define SAI_C_uwTypeBool 0x8000

void SAI_fn_vIsolateAllListEntryByMemoryLevel(SAI_tdstInternalStructure *p_stList, ubiU8 ucMemoryLevel);
void SAI_fn_vFreeLevelMemory(void);
void SAI_fn_vFirstInit(void);
ubiU8 SAI_fn_bInitAllTableWhen(SAI_tdstInternalStructure *p_stList, ubiU16 uwWhen);
ubiU32 SAI_fn_eVerifyFlags(ubiU16 uwFlags);
ubiU8 SAI_fn_bFreeAnElementFromList(SAI_tdstInternalStructure *p_stList, void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInitAllWhen(ubiU16 uwWhen);
ubiU8 SAI_fn_bInsertArrayInTable(void *p_vData, ubiU32 ulSize, ubiU16 uwFlags);
void *SAI_fn_p_vGetTableValuePointerOf(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bRemoveValueFromTable(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertMTHVectorInTable(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertMTHRealInTable(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertPointerInTable(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertCharInTable(void *p_vData, ubiU16 uwFlags);
ubiU8 SAI_fn_bInsertBoolInTable(void *p_vData, ubiU8 bValue, ubiU16 uwFlags);

ubiU8 SAI_fn_bRestoreAnElementFromList(SAI_tdstListEntry *p_stEntry);
ubiU8 SAI_fn_bInsertAnElementInList(SAI_tdstInternalStructure *p_stList, void *p_vData, ubiU32 ulSize,
                                    ubiU16 uwType, ubiU16 uwFlags);

/* Fonctions d'autres modules (hmu, ai_interp) | EN: Functions of other modules (hmu, ai_interp) */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
ubiU8 HMU_fn_ucGetActualNormalMemoryBlockUsed(void);
void Mmg_fn_vWhereIs(void *p_vAddress, ubiU16 *p_uwBlockId, void **p_p_vBegin);
SAI_tdstListEntry *fn_hSearchAnElementInList(SAI_tdstInternalStructure *p_stList, void *p_vData,
                                             ubiU16 uwFlags);

/* Fonctions d'autres modules pas encore recompilées | EN: Functions of other modules not yet rewritten */
ubiU8 HMU_fn_ucGetLevelNormalMemoryBlock(void);
ubiU8 Erm_fn_ucInitErrMsg(void);
void Erm_fn_ClearLastError(ubiU32 ulChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwErrType, ubiU8 ucModuleId, ubiU32 ulErrNumber, ubiU16 uwMessage,
                              ubiS32 lDebugInfo, ubiU8 ucChannel, ubiU8 ucMessageType, char *p_szText);

#endif
