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

/* Emplacement d'une banque d'animations (20 octets, seul le champ +8 est lu ici). Aucun pointeur : le champ +8 est
 * la taille de pile de la table (fn_vSetStackSize, vue tdstAnimSlot de src/ai_engine/anim.c) ; il vaut 0x5dc ou 0xfffe
 * dans le fixe et n'est pas relogé par le .ptr. Les tables elles-mêmes suivent les 13 × N emplacements, un mot par
 * emplacement de taille non nulle (PLD_fn_vReadAnimationsBanks). */
typedef struct PLD_tdstAnimSlot {
    ubiU32 ulUnknown00;                       /* +0x00 */
    ubiU32 ulNbElements;                      /* +0x04 éléments de la table dans le fichier (relevé : écarts entre les
                                                 13 tables du fixe, au type près ; non lu par le code) */
    ubiU32 ulStackSize;                       /* +0x08 */
    ubiU8 aUnknown0c[8];
} PLD_tdstAnimSlot;
R3_CHECK_OFFSET(PLD_tdstAnimSlot, ulStackSize, 0x08);

typedef struct PLD_tdstAnimBank {
    PLD_tdstAnimSlot a_stSlot[PLD_C_lNbBankSlots]; /* 13 × 20 = 260 octets */
} PLD_tdstAnimBank;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(PLD_tdstAnimBank) == 260, "PLD_tdstAnimBank");
#endif

/* Objets du niveau : au déchargement, leurs couples de hiérarchie sont effacés ; au chargement d'un niveau sans
 * mémoire de transition, les liens de hiérarchie de leur super-objet sont restaurés depuis PLD_g_p_vFixMemory */
typedef struct PLD_tdstLevelObjectList {
    ubiU32 ulNumber;                          /* +0x00 */
#ifndef R3_NATIVE
    tdstEngineObject *a_hObject[];            /* +0x04 (taille : ulNumber) */
#else
    tdstEngineObject *a_hObject[20];          /* place de la globale (0x24efbc à 0x24f00c : 20 mots) */
#endif
} PLD_tdstLevelObjectList;

/* Liens de hiérarchie d'un super-objet (hFirstElement à hFather, 24 octets en 32 bits) mis de côté dans
 * PLD_g_p_vFixMemory */
#define PLD_C_ulSavedLinksSize                                                                                    \
    ((ubiU32)(__builtin_offsetof(HIE_tdstSuperObject, hFather) + sizeof(HIE_tdstSuperObject *)                   \
              - __builtin_offsetof(HIE_tdstSuperObject, hFirstElement)))

/* Position initiale d'un perso du fixe (96 octets) */
typedef struct PLD_tdstFixCharacterPosition {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 */
    MAT_tdstTransformation stMatrix;          /* +0x04 matrice initiale */
    ubiU32 ulFlags;                           /* +0x58 recopié dans HIE_tdstSuperObject.ulFlags */
    ubiU8 ucTransparency;                     /* +0x5c recopié dans fTransparenceLevel et tdst3dData.ucTransparency */
    ubiU8 aPad5d[3];
} PLD_tdstFixCharacterPosition;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(PLD_tdstFixCharacterPosition) == 96, "PLD_tdstFixCharacterPosition");
#endif

/* Informations du chargement binaire (PLD_g_stBinaryInfo) : table de types de 8 octets dont le premier mot de
 * 16 bits est la taille du type dans le fichier ; le chargeur copie les structures incluses avec ces tailles.
 * Seules les tailles lues par le code sont nommées (valeurs de la version Mac entre parenthèses). */
typedef struct PLD_tdstBinaryInfo {
    ubiU8 aUnknown000[0x280];
    ubiU16 uwFamilyListSize;                  /* +0x280 ancre de la liste des familles (12) */
    ubiU8 aUnknown282[0x350 - 0x282];
    ubiU16 uwDebugInputEntriesSize;           /* +0x350 GAM_g_a_hDebugInputEntries (lu dans le fixe) */
    ubiU8 aUnknown352[0x358 - 0x352];
    ubiU16 uwInputSize;                       /* +0x358 IPT_tdstInput (lu dans le fixe) */
    ubiU8 aUnknown35a[0x378 - 0x35a];
    ubiU16 uwCharSize;                        /* +0x378 caractère (1) : le chemin de la vignette en fait 1024 */
    ubiU8 aUnknown37a[0x5c8 - 0x37a];
    ubiU16 uwAnimBankSlotSize;                /* +0x5c8 emplacement de banque d'animations (20) */
    ubiU8 aUnknown5ca[0x600 - 0x5ca];
    ubiU16 uwAlwaysSize;                      /* +0x600 tdstAlways (28) */
    ubiU8 aUnknown602[0x618 - 0x602];
    ubiU16 uwObjectTypesSize;                 /* +0x618 tdstObjectType (36) */
    ubiU8 aUnknown61a[0x640 - 0x61a];
    ubiU16 uwFonGeneralSize;                  /* +0x640 FON_tdstGeneral (lu dans le fixe) */
    ubiU8 aUnknown642[0x680 - 0x642];
    ubiU16 uwSkippedListSize;                 /* +0x680 ancre sautée par le chargeur (12 ; sans doute la liste des
                                                 caméras, tdstEngineStructure.stCameraList) */
    ubiU8 aUnknown682[0x690 - 0x682];
    ubiU16 uwAlwaysActiveListSize;            /* +0x690 ancre des persos toujours actifs (12) */
    ubiU8 aUnknown692[0x6a0 - 0x692];
    ubiU16 uwList604Size;                     /* +0x6a0 ancre tdstEngineStructure.a_pvList604 (12) */
    ubiU8 aUnknown6a2[0x6b8 - 0x6a2];
    ubiU16 uwRandomStructureSize;             /* +0x6b8 RND_tdstRandomStructure (lu dans le fixe) */
    ubiU8 aUnknown6ba[0x6d0 - 0x6ba];
    ubiU16 uwSaiInternalSize;                 /* +0x6d0 SAI_tdstInternalStructure (8) */
    ubiU8 aUnknown6d2[0x710 - 0x6d2];
    ubiU16 uwTransformationSize;              /* +0x710 MAT_tdstTransformation (84) */
    ubiU8 aUnknown712[0x728 - 0x712];
    ubiU16 uwFontSize;                        /* +0x728 TXT_tdstFont (une par police chargée) */
    ubiU8 aUnknown72a[0x730 - 0x72a];
    ubiU16 uwVideoListSize;                   /* +0x730 VID_tdstVideoList */
    ubiU8 aUnknown732[0x788 - 0x732];
    ubiU16 uwTextHandleSize;                  /* +0x788 identifiant de texte du menu (M2D_g_a_lTextHandles : 131) */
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
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwDebugInputEntriesSize, 0x350);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwInputSize, 0x358);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwFonGeneralSize, 0x640);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwRandomStructureSize, 0x6b8);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwFontSize, 0x728);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwVideoListSize, 0x730);
R3_CHECK_OFFSET(PLD_tdstBinaryInfo, uwTextHandleSize, 0x788);

/* En-tête de la zone du fixe (comme PLD_tdstLevelHeader, sans la somme de contrôle en tête) */
typedef struct PLD_tdstFixHeader {
    ubiU32 a_ulSignature[3];                  /* +0x00 (non lus) */
    ubiU32 ulDataClass;                       /* +0x0c version des données, comparée à PLD_g_ulEngineDataClass */
    char a_cDate[44];                         /* +0x10 date de fabrication (supposé ; adresse rangée dans
                                                 PLD_g_p_cFixDate) */
    ubiU32 ulUnknown3c;                       /* +0x3c (non lu) */
    ubiU32 ulUnknown40;                       /* +0x40 (non lu ; taille de mémoire temporaire au niveau) */
    ubiU32 ulUnknown44;                       /* +0x44 → PLD_g_ulFixUnknown44 (rôle inconnu) */
} PLD_tdstFixHeader;
R3_CHECK_OFFSET(PLD_tdstFixHeader, ulDataClass, 0x0c);
R3_CHECK_OFFSET(PLD_tdstFixHeader, ulUnknown44, 0x44);

/* Structure à données+0x1173c : +0x0c désigne PLD_fn_vLoadFix, rappelée à la fin du chargement du fixe si +0x04
 * est nul (vaut 4 dans les données ; rôle inconnu) */
typedef struct PLD_tdstFixReload {
    ubiU32 ulUnknown00;                       /* +0x00 0xd4f70933 dans les données */
    ubiU32 ulUnknown04;                       /* +0x04 */
    ubiU32 ulUnknown08;                       /* +0x08 */
    void (*p_fnLoadFix)(void);                /* +0x0c */
} PLD_tdstFixReload;

/* ===================================================================================================== *
 * Données lues par PLD_fn_vLoadLevel dans les zones chargées (disposition du fichier, pointeurs relogés par
 * MNC). Le chargeur avance un curseur : mots isolés, blocs ci-dessous, et structures incluses copiées avec les
 * tailles de PLD_g_stBinaryInfo.
 * ===================================================================================================== */

/* Zone de transition, après le premier mot (d_stViewportManagement) et l'ancre a_pvList604 */
typedef struct PLD_tdstTransitionWorlds {
    struct GLI_tdstTexture_ *p_stLightMapTexture; /* +0x00 */
    struct GLI_tdstTexture_ *p_stTexture5a594; /* +0x04 → GLI_BIG_GLOBALS->p_stTexture5a594 (rôle inconnu) : relogé, sa
                                                 cible a la forme d'une texture (204 octets, comme la précédente) */
    HIE_tdstSuperObject *hDynamicWorld;       /* +0x08 ignoré si le niveau précédent avait une mémoire de transition */
    HIE_tdstSuperObject *hRootSuperObject;    /* +0x0c */
    HIE_tdstSuperObject *hTransitionDynamicWorld; /* +0x10 */
    HIE_tdstSuperObject *hInactiveDynamicWorld; /* +0x14 */
} PLD_tdstTransitionWorlds;
R3_CHECK_OFFSET(PLD_tdstTransitionWorlds, hInactiveDynamicWorld, 0x14);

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
    ubiU32 ulNbOctreeFaceStamps;              /* +0x18 → COL_g_p_vUnknown185db8 : entier non relogé, longueur de
                                                 d_lOctreeFaceStamp (relevé : la cible suivante commence juste après
                                                 le tableau, dans les niveaux examinés) */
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
R3_CHECK_OFFSET(PLD_tdstLevelMisc, ulNbOctreeFaceStamps, 0x18);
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

/* Lecture au curseur et chargement d'une zone (PLD_fn_vLoadLevel, PLD_fn_vLoadFix) */
extern PLD_tdstBinaryInfo PLD_g_stBinaryInfo;
extern char GAM_g_szLoadedFixPath[];
char *MNC_fn_pcLoadArea(char *szName, ubiU32 ulArea);

/* ===================================================================================================== *
 * Lecture au curseur
 * ===================================================================================================== */

/* Mot de 32 bits */
static inline ubiU32 PLD_fn_ulReadLong(char **p_pcCursor)
{
    ubiU32 ulValue = *(ubiU32 *)*p_pcCursor;

    *p_pcCursor += sizeof(ubiU32);
    return ulValue;
}

#ifndef R3_NATIVE
/* Pointeur relogé */
static inline void *PLD_fn_pvReadPointer(char **p_pcCursor)
{
    void *p_vValue = *(void **)*p_pcCursor;

    *p_pcCursor += sizeof(void *);
    return p_vValue;
}

/* Structure incluse de taille uwSize (PLD_g_stBinaryInfo) : copiée puis sautée */
#define PLD_M_vReadStruct(p_cCursor, p_vDst, uwSizeField) \
    do { \
        PLD_fn_vCopyBlock((p_vDst), (p_cCursor), PLD_g_stBinaryInfo.uwSizeField); \
        (p_cCursor) += PLD_g_stBinaryInfo.uwSizeField; \
    } while (0)

/* Structure incluse dont la taille native diffère du type de la destination (natif seulement) */
#define PLD_M_vReadStructN(p_cCursor, p_vDst, uwSizeField, lNativeSize) \
    PLD_M_vReadStruct(p_cCursor, p_vDst, uwSizeField)

/* Bloc décrit dans ce fichier, lu en place au curseur, et sa taille dans le fichier */
#define PLD_M_pvAtCursor(p_cCursor) ((void *)(p_cCursor))
#define PLD_M_lFileSizeOf(Type) ((ubiS32)sizeof(Type))
#else
/* Natif (port/glue/r3_zones.c, chargeur port/loader) : le curseur reste dans le tampon de la zone, à la position
 * du fichier (vrac dans l'ordre des octets de l'hôte) ; un mot pointeur se lit par la table du chargeur (4 octets
 * dans le fichier) ; une structure ou un bloc du répertoire se lit à son adresse native (unité recopiée si sa
 * disposition native diffère), à la taille native, le curseur avançant de la taille du fichier. */
void *R3N_fn_pvReadPointerAt(const char *p_cCursor);
void *R3N_fn_pvAddrAt(const char *p_cCursor);
ubiU32 R3N_fn_ulLevelPathSize(void);
void R3N_fn_vResolveSoundEvents(ubiU32 ulArea);
void MNC_fn_vSetLevelAreaName(const char *szName);

static inline void *PLD_fn_pvReadPointer(char **p_pcCursor)
{
    void *p_vValue = R3N_fn_pvReadPointerAt(*p_pcCursor);

    *p_pcCursor += 4;
    return p_vValue;
}

#define PLD_M_vReadStructN(p_cCursor, p_vDst, uwSizeField, lNativeSize) \
    do { \
        R3_MemMove((p_vDst), R3N_fn_pvAddrAt(p_cCursor), (R3_size_t)(lNativeSize)); \
        (p_cCursor) += PLD_g_stBinaryInfo.uwSizeField; \
    } while (0)
#define PLD_M_vReadStruct(p_cCursor, p_vDst, uwSizeField) \
    PLD_M_vReadStructN(p_cCursor, p_vDst, uwSizeField, sizeof(*(p_vDst)))

#define PLD_M_pvAtCursor(p_cCursor) R3N_fn_pvAddrAt(p_cCursor)
/* tailles 32 bits des blocs de ce fichier (disposition du fichier) */
#define PLD_C_lFileSize_PLD_tdstTransitionWorlds 24
#define PLD_C_lFileSize_PLD_tdstTransitionObjects 16
#define PLD_C_lFileSize_PLD_tdstLevelTransitionObjects 16
#define PLD_C_lFileSize_PLD_tdstLevelHeader 0x48
#define PLD_C_lFileSize_PLD_tdstFixHeader 0x48
#define PLD_C_lFileSize_PLD_tdstLevelWorlds 20
#define PLD_C_lFileSize_PLD_tdstLevelCharacters 16
#define PLD_C_lFileSize_PLD_tdstLevelMisc 52
#define PLD_C_lFileSize_PLD_tdstFixCharacterTail 8
#define PLD_M_lFileSizeOf(Type) PLD_C_lFileSize_##Type
#endif

/* Charge le fichier de la zone eArea (forme en ligne de l'original) : le chemin du fixe est gardé, et la zone
 * de transition suit le bloc de transition courant */
static inline char *PLD_fn_pcLoadAreaOf(ubiS32 eArea, char *szName)
{
    char *szFile = PLD_szLocationFromAreaId(eArea, szName);

    if (eArea == PLD_C_ulFixArea)
        strcpy(GAM_g_szLoadedFixPath, szFile);
    else if (eArea == PLD_C_ulTransition1Area)
        eArea = (fn_lGetTransitionBloc() == 2) ? PLD_C_ulTransition1Area : PLD_C_ulTransition2Area;
    return MNC_fn_pcLoadArea(szFile, (ubiU32)eArea);
}

#endif
