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

/* Objets du niveau : au déchargement, leurs couples de hiérarchie sont effacés ; au chargement d'un niveau sans
 * mémoire de transition, les liens de hiérarchie de leur super-objet sont restaurés depuis PLD_g_p_vFixMemory */
typedef struct PLD_tdstLevelObjectList {
    ubiU32 ulNumber;                          /* +0x00 */
    tdstEngineObject *a_hObject[];            /* +0x04 (taille : ulNumber) */
} PLD_tdstLevelObjectList;

/* Liens de hiérarchie d'un super-objet (hFirstElement à hFather, 24 octets) mis de côté dans PLD_g_p_vFixMemory */
#define PLD_C_ulSavedLinksSize 24

/* Position initiale d'un perso du fixe (96 octets) */
typedef struct PLD_tdstFixCharacterPosition {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 */
    MAT_tdstTransformation stMatrix;          /* +0x04 matrice initiale */
    ubiU32 ulFlags;                           /* +0x58 recopié dans HIE_tdstSuperObject.ulFlags */
    ubiU8 ucTransparency;                     /* +0x5c recopié dans fTransparenceLevel et tdst3dData.ucTransparency */
    ubiU8 aPad5d[3];
} PLD_tdstFixCharacterPosition;
_Static_assert(sizeof(PLD_tdstFixCharacterPosition) == 96, "PLD_tdstFixCharacterPosition");

/* Informations du chargement binaire (PLD_g_stBinaryInfo) : table de types de 8 octets dont le premier mot de
 * 16 bits est la taille du type dans le fichier ; le chargeur copie les structures incluses avec ces tailles.
 * Seules les tailles lues par le code sont nommées (valeurs de la version Mac entre parenthèses). */
typedef struct PLD_tdstBinaryInfo {
    ubiU8 aUnknown000[0x280];
    ubiU16 uwFamilyListSize;                  /* +0x280 ancre de la liste des familles (12) */
    ubiU8 aUnknown282[0x378 - 0x282];
    ubiU16 uwCharSize;                        /* +0x378 caractère (1) : le chemin de la vignette en fait 1024 */
    ubiU8 aUnknown37a[0x5c8 - 0x37a];
    ubiU16 uwAnimBankSlotSize;                /* +0x5c8 emplacement de banque d'animations (20) */
    ubiU8 aUnknown5ca[0x600 - 0x5ca];
    ubiU16 uwAlwaysSize;                      /* +0x600 tdstAlways (28) */
    ubiU8 aUnknown602[0x618 - 0x602];
    ubiU16 uwObjectTypesSize;                 /* +0x618 tdstObjectType (36) */
    ubiU8 aUnknown61a[0x680 - 0x61a];
    ubiU16 uwSkippedListSize;                 /* +0x680 ancre sautée par le chargeur (12 ; sans doute la liste des
                                                 caméras, tdstEngineStructure.stCameraList) */
    ubiU8 aUnknown682[0x690 - 0x682];
    ubiU16 uwAlwaysActiveListSize;            /* +0x690 ancre des persos toujours actifs (12) */
    ubiU8 aUnknown692[0x6a0 - 0x692];
    ubiU16 uwList604Size;                     /* +0x6a0 ancre tdstEngineStructure.a_pvList604 (12) */
    ubiU8 aUnknown6a2[0x6d0 - 0x6a2];
    ubiU16 uwSaiInternalSize;                 /* +0x6d0 SAI_tdstInternalStructure (8) */
    ubiU8 aUnknown6d2[0x710 - 0x6d2];
    ubiU16 uwTransformationSize;              /* +0x710 MAT_tdstTransformation (84) */
} PLD_tdstBinaryInfo;
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwFamilyListSize, 0x280);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwCharSize, 0x378);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwAnimBankSlotSize, 0x5c8);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwAlwaysSize, 0x600);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwObjectTypesSize, 0x618);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwSkippedListSize, 0x680);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwAlwaysActiveListSize, 0x690);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwList604Size, 0x6a0);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwSaiInternalSize, 0x6d0);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwTransformationSize, 0x710);

/* ===================================================================================================== *
 * Données lues par PLD_fn_vLoadLevel dans les zones chargées (disposition du fichier, pointeurs relogés par
 * MNC). Le chargeur avance un curseur : mots isolés, blocs ci-dessous, et structures incluses copiées avec les
 * tailles de PLD_g_stBinaryInfo.
 * ===================================================================================================== */

/* Zone de transition, après le premier mot (d_stViewportManagement) et l'ancre a_pvList604 */
typedef struct PLD_tdstTransitionWorlds {
    struct GLI_tdstTexture_ *p_stLightMapTexture; /* +0x00 */
    ubiU32 ulBigGlobals5a594;                 /* +0x04 → GLI_BIG_GLOBALS->ulUnknown5a594 (rôle inconnu) */
    HIE_tdstSuperObject *hDynamicWorld;       /* +0x08 ignoré si le niveau précédent avait une mémoire de transition */
    HIE_tdstSuperObject *hRootSuperObject;    /* +0x0c */
    HIE_tdstSuperObject *hTransitionDynamicWorld; /* +0x10 */
    HIE_tdstSuperObject *hInactiveDynamicWorld; /* +0x14 */
} PLD_tdstTransitionWorlds;

/* Objets géométriques de la transition (zone de transition) */
typedef struct PLD_tdstTransitionObjects {
    ubiS32 lNbObjects;                        /* +0x00 */
    ubiU8 *d_ucFlags;                         /* +0x04 */
    struct GEO_tdstGeometricObject **d_p_stObjects; /* +0x08 */
    void **d_p_vParams;                       /* +0x0c */
} PLD_tdstTransitionObjects;

/* Les mêmes dans la zone du niveau, dans un autre ordre */
typedef struct PLD_tdstLevelTransitionObjects {
    ubiS32 lNbObjects;                        /* +0x00 */
    struct GEO_tdstGeometricObject **d_p_stObjects; /* +0x04 */
    void **d_p_vParams;                       /* +0x08 */
    ubiU8 *d_ucFlags;                         /* +0x0c */
} PLD_tdstLevelTransitionObjects;

/* En-tête de la zone du niveau, suivi du chemin de la vignette (PLD_g_stBinaryInfo.uwCharSize × 1024 octets) */
typedef struct PLD_tdstLevelHeader {
    ubiU32 ulFixChecksum;                     /* +0x00 comparé à PLD_g_ulFixChecksum */
    ubiU32 a_ulSignature[3];                  /* +0x04 0x36c, 0x1c3, 0xb2 (non lus) */
    ubiU32 ulDataClass;                       /* +0x10 version des données, comparée à PLD_g_ulEngineDataClass */
    char a_cDate[44];                         /* +0x14 date de fabrication (supposé ; adresse rangée dans
                                                 PLD_g_p_cLevelDate) */
    ubiU32 ulTempMemorySize;                  /* +0x40 ignoré : taille fixe 0x480000 (supposé) */
    ubiU32 bTransitionMemory;                 /* +0x44 créer les mémoires de transition */
} PLD_tdstLevelHeader;
R3_CHECK_OFFSET(PLD_tdstLevelHeader, a_cDate, 0x14);
R3_CHECK_OFFSET(PLD_tdstLevelHeader, bTransitionMemory, 0x44);

/* Mondes du niveau */
typedef struct PLD_tdstLevelWorlds {
    HIE_tdstSuperObject *hRootSuperObject;    /* +0x00 */
    HIE_tdstSuperObject *hDynamicWorld;       /* +0x04 */
    HIE_tdstSuperObject *hUnknown08;          /* +0x08 jamais lu */
    HIE_tdstSuperObject *hInactiveDynamicWorld; /* +0x0c */
    HIE_tdstSuperObject *hSectorWorld;        /* +0x10 */
} PLD_tdstLevelWorlds;

/* Persos et objets de collision du niveau */
typedef struct PLD_tdstLevelCharacters {
    void *p_vUnknown00;                       /* +0x00 → GAM_g_p_vUnknown278d10 */
    HIE_tdstSuperObject *hMainCharacter;      /* +0x04 */
    struct COL_tdstCollideObject *hZdxObject; /* +0x08 (récrit plus loin par PLD_tdstLevelMisc) */
    struct COL_tdstCollideObject *hStaticZdxObject; /* +0x0c (idem) */
} PLD_tdstLevelCharacters;

/* Bloc de 52 octets lu avant SAI_g_stInternalStructure */
typedef struct PLD_tdstLevelMisc {
    ubiU32 ulUnknown1b40;                     /* +0x00 → tdstEngineStructure.ulUnknown1b40 */
    ubiU32 ulNbSOL;                           /* +0x04 */
    struct SOL_tdstSOL_ **d_p_stSOL;          /* +0x08 */
    struct CINE_tdstCineList_ *p_stTransitionCineList; /* +0x0c */
    ubiU8 ucUnknown1b35;                      /* +0x10 → tdstEngineStructure.ucUnknown1b35 */
    ubiU8 ucNbRLITables;                      /* +0x11 */
    ubiU8 aPad12[2];
    ubiS32 *d_lOctreeFaceStamp;               /* +0x14 */
    void *p_vUnknown185db8;                   /* +0x18 → COL_g_p_vUnknown185db8 */
    struct COL_tdstCollideObject *hZdxObject; /* +0x1c */
    struct COL_tdstCollideObject *hStaticZdxObject; /* +0x20 */
    ubiU32 ulAmbianceSoundEventId;            /* +0x24 */
    ubiU32 ulNbLevelSoundEvents;              /* +0x28 décalages de d_ulSoundEventOffsets dans la zone du niveau */
    ubiU32 ulNbTransitionSoundEvents;         /* +0x2c ... dans la zone de transition (rangés en premier) */
    ubiU32 *d_ulSoundEventOffsets;            /* +0x30 décalages (NON relogés) de mots qui contiennent un
                                                 identifiant d'événement sonore, remplacé par son adresse */
} PLD_tdstLevelMisc;
R3_CHECK_OFFSET(PLD_tdstLevelMisc, ucNbRLITables, 0x11);
R3_CHECK_OFFSET(PLD_tdstLevelMisc, d_lOctreeFaceStamp, 0x14);
R3_CHECK_OFFSET(PLD_tdstLevelMisc, d_ulSoundEventOffsets, 0x30);

/* Fin de l'entrée d'un perso du fixe (après son super-objet et sa matrice) */
typedef struct PLD_tdstFixCharacterTail {
    ubiU32 ulFlags;                           /* +0x00 */
    ubiU8 ucTransparency;                     /* +0x04 */
    ubiU8 aPad05[3];
} PLD_tdstFixCharacterTail;

/* Mot de la zone désigné par d_ulSoundEventOffsets : identifiant dans le fichier, adresse après chargement */
typedef union PLD_tduSoundEventSlot {
    ubiU32 ulId;
    void *p_stBlockEvent;
} PLD_tduSoundEventSlot;

/* Copie à la façon de CodeWarrior : tailles 1, 2, 4 et 8 en une lecture, les autres par BlockMoveData */
static inline void PLD_fn_vCopyBlock(void *p_vDst, const void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1: *(ubiU8 *)p_vDst = *(const ubiU8 *)p_vSrc; break;
    case 2: *(ubiU16 *)p_vDst = *(const ubiU16 *)p_vSrc; break;
    case 4: *(ubiU32 *)p_vDst = *(const ubiU32 *)p_vSrc; break;
    case 8:
        ((ubiU32 *)p_vDst)[0] = ((const ubiU32 *)p_vSrc)[0];
        ((ubiU32 *)p_vDst)[1] = ((const ubiU32 *)p_vSrc)[1];
        break;
    default: R3_MemMove(p_vDst, p_vSrc, (R3_size_t)lSize); break;
    }
}

/* Zones de mémoire de MNC (_tdeAreaName) */
#define PLD_C_ulFixArea 0
#define PLD_C_ulTransition1Area 2
#define PLD_C_ulTransition2Area 3
#define PLD_C_ulFirstFamilyArea 102           /* zone de la banque d'animations n : 102 + n */

typedef char *(*PLD_tdfnAreaName)(char *szName);

void PLD_fn_vUnLoadLevel(void);
void PLD_fn_vLoadLevel(char *szLevelName);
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
