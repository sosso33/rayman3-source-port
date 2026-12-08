/*
 * pld.h — module PLD (chargement et déchargement des niveaux, banques d'animations).
 * Dispositions d'après les accès du code.
 */
#ifndef R3_PLD_H
#define R3_PLD_H

#include "../platform/r3_base.h"
#include "../platform/r3_port.h"
#include "../gam/gam_object.h"
#include "../gam/gam_engine_struct.h"

#define PLD_C_lMaxAnimBanks 100        /* supposé : taille des tableaux parallèles */
#define PLD_C_lNbBankSlots 13          /* emplacements par banque */

/* Emplacement d'une banque d'animations (20 octets, seul le champ +8 est lu ici) */
typedef struct PLD_tdstAnimSlot {
    ubiU8 aUnknown00[8];
    void *p_vData;                            /* +0x08 */
    ubiU8 aUnknown0c[8];
} PLD_tdstAnimSlot;

typedef struct PLD_tdstAnimBank {
    PLD_tdstAnimSlot a_stSlot[PLD_C_lNbBankSlots]; /* 13 × 20 = 260 octets */
} PLD_tdstAnimBank;
_Static_assert(sizeof(PLD_tdstAnimBank) == 260, "PLD_tdstAnimBank");

/* Objet du niveau remis à zéro au déchargement (vue partielle, rôle supposé) */
typedef struct PLD_tdstLevelObject {
    ubiU8 aUnknown00[0x7c];
    ubiU32 ulLevelData;                       /* +0x7c */
    ubiU16 uwLevelState;                      /* +0x80 */
} PLD_tdstLevelObject;
R3_CHECK_OFFSET(PLD_tdstLevelObject, uwLevelState, 0x80);

typedef struct PLD_tdstLevelObjectList {
    ubiU32 ulNumber;                          /* +0x00 */
    PLD_tdstLevelObject **a_hObject[];        /* +0x04 (taille : ulNumber) */
} PLD_tdstLevelObjectList;

/* Position initiale d'un perso du fixe (96 octets) */
typedef struct PLD_tdstFixCharacterPosition {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 */
    MAT_tdstTransformation stMatrix;          /* +0x04 matrice initiale */
    ubiU8 aUnknown58[8];
} PLD_tdstFixCharacterPosition;
_Static_assert(sizeof(PLD_tdstFixCharacterPosition) == 96, "PLD_tdstFixCharacterPosition");

/* Informations du chargement binaire (vue partielle, rôle supposé) */
typedef struct PLD_tdstBinaryInfo {
    ubiU8 aUnknown000[0x5c8];
    ubiU16 uwAnimBankSlotSize;                /* +0x5c8 taille d'un emplacement de banque dans le fichier (supposé) */
} PLD_tdstBinaryInfo;
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwAnimBankSlotSize, 0x5c8);

/* Zones de mémoire de MNC (_tdeAreaName) */
#define PLD_C_ulFixArea 0
#define PLD_C_ulTransition1Area 2
#define PLD_C_ulTransition2Area 3
#define PLD_C_ulFirstFamilyArea 102           /* zone de la banque d'animations n : 102 + n */

typedef char *(*PLD_tdfnAreaName)(char *szName);

void PLD_fn_vUnLoadLevel(void);
void PLD_fn_vReinitPositionOfFixCharacters(void);
void PLD_fn_vUnLoadFix(void);
void PLD_fn_vUnLoadTransition(void);
void PLD_fn_vUnLoadLevelFamilies(void);
void PLD_fn_vReadAnimationsBanks(char **p_pcBuffer, ubiS32 lFirst, ubiS32 lCount);
char *PLD_szLocationFromAreaId(ubiS32 eArea, char *szName);
char *PLD_szLanguageName(char *szName);
char *PLD_szKeyFramesName(char *szName);
char *PLD_szLvlKeyFramesName(char *szName);
char *PLD_szFixKeyFramesName(char *szName);
char *PLD_szAnimationName(char *szName);
char *PLD_szVertexBufferName(char *szName);
char *PLD_szTransitionName(char *szName);
char *PLD_szLevelName(char *szName);
char *PLD_szFixName(char *szName);
void PLD_fn_vClearAnimationsBanks(ubiS32 lFirst, ubiS32 lCount);

/* Fonctions d'autres modules pas encore recompilées */
ubiU8 SND_fn_bUnloadBank(const char *p_szBank);
void HMU_fn_vDeleteLevelMemories(void);
void MNC_fn_pcUnLoadArea(ubiU32 ulArea);           /* ne rend rien malgré son nom */
ACP_tdxBool GAM_fn_vGetLoadingLevel(ubiU32 ulMask);
void SHW_fn_vDesInitShadow(ubiS16 swDisplayDevice);
void HMU_fn_vFree(void **p_pvBlock, ubiU8 bTemp);
ubiS32 fn_lGetTransitionBloc(void);
ubiU8 fn_bDoTransition(void);
ubiU8 HMU_fn_ucGetTransition1NormalMemoryBlock(void);
ubiU8 HMU_fn_ucGetTransition2NormalMemoryBlock(void);
void HMU_fn_vDeleteTransition1Memories(void);
void HMU_fn_vDeleteTransition2Memories(void);
void GLI_TEX_vKillMemoryChannel(ubiU8 ucChannel);
ubiU8 fn_ucFindPersonalIdOfPersonalType(ubiS32 lPersonalType);
ACP_tdxBool GAM_fn_bIsActorToLoad(ubiU8 ucPersonalId);
ubiU8 fn_bGetFamilyProperty(tdstFamilyList *h_Family, ubiU8 ucProperty);

#endif
