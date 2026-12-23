/*
 * pld.h — module PLD (chargement et déchargement des niveaux, banques d'animations).
 * Dispositions d'après les accès du code.
 * EN: pld.h — PLD module (loading and unloading of levels, animation banks).
 * Layouts based on the code's accesses.
 */
#ifndef R3_PLD_H
#define R3_PLD_H

#include "../platform/r3_base.h"
#include "../platform/r3_port.h"
#include "../gam/gam_object.h"
#include "../gam/gam_engine_struct.h"

#define PLD_C_lMaxAnimBanks 100        /* supposé : taille des tableaux parallèles
                                        * EN: assumed: size of the parallel arrays */
#define PLD_C_lNbBankSlots 13          /* emplacements par banque | EN: slots per bank */

/* Emplacement d'une banque d'animations (20 octets, seul le champ +8 est lu ici). Aucun pointeur : le champ +8 est
 * la taille de pile de la table (fn_vSetStackSize, vue tdstAnimSlot de src/ai_engine/anim.c) ; il vaut 0x5dc ou 0xfffe
 * dans le fixe et n'est pas relogé par le .ptr. Les tables elles-mêmes suivent les 13 × N emplacements, un mot par
 * emplacement de taille non nulle (PLD_fn_vReadAnimationsBanks).
 * EN: Slot of an animation bank (20 bytes, only field +8 is read here). No pointer: field +8 is the stack size
 * of the table (fn_vSetStackSize, tdstAnimSlot view of src/ai_engine/anim.c); it is 0x5dc or 0xfffe in the
 * fix and is not relocated by the .ptr. The tables themselves follow the 13 × N slots, one word per slot of
 * nonzero size (PLD_fn_vReadAnimationsBanks). */
typedef struct PLD_tdstAnimSlot {
    ubiU32 ulUnknown00;                       /* +0x00 */
    ubiU32 ulNbElements;                      /* +0x04 éléments de la table dans le fichier (relevé : écarts entre les
                                                 13 tables du fixe, au type près ; non lu par le code)
                                                 EN: +0x04 elements of the table in the file (observed: gaps between
                                                 the
                                                 13 tables of the fix, matching the type; not read by the code) */
    ubiU32 ulStackSize;                       /* +0x08 */
    ubiU8 aUnknown0c[8];
} PLD_tdstAnimSlot;
R3_CHECK_OFFSET(PLD_tdstAnimSlot, ulStackSize, 0x08);

typedef struct PLD_tdstAnimBank {
    PLD_tdstAnimSlot a_stSlot[PLD_C_lNbBankSlots]; /* 13 × 20 = 260 octets | EN: 13 × 20 = 260 bytes */
} PLD_tdstAnimBank;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(PLD_tdstAnimBank) == 260, "PLD_tdstAnimBank");
#endif

/* Objets du niveau : au déchargement, leurs couples de hiérarchie sont effacés ; au chargement d'un niveau sans
 * mémoire de transition, les liens de hiérarchie de leur super-objet sont restaurés depuis PLD_g_p_vFixMemory
 * EN: Level objects: on unloading, their hierarchy pairs are cleared; on loading a level without transition
 * memory, the hierarchy links of their superobject are restored from PLD_g_p_vFixMemory */
typedef struct PLD_tdstLevelObjectList {
    ubiU32 ulNumber;                          /* +0x00 */
#ifndef R3_NATIVE
    tdstEngineObject *a_hObject[];            /* +0x04 (taille : ulNumber) | EN: +0x04 (size: ulNumber) */
#else
    tdstEngineObject *a_hObject[20];          /* place de la globale (0x24efbc à 0x24f00c : 20 mots)
                                               * EN: room of the global (0x24efbc to 0x24f00c: 20 words) */
#endif
} PLD_tdstLevelObjectList;

/* Liens de hiérarchie d'un super-objet (hFirstElement à hFather, 24 octets en 32 bits) mis de côté dans
 * PLD_g_p_vFixMemory
 * EN: Hierarchy links of a superobject (hFirstElement to hFather, 24 bytes in 32 bits) set aside in
 * PLD_g_p_vFixMemory */
#define PLD_C_ulSavedLinksSize                                                                                    \
    ((ubiU32)(__builtin_offsetof(HIE_tdstSuperObject, hFather) + sizeof(HIE_tdstSuperObject *)                   \
              - __builtin_offsetof(HIE_tdstSuperObject, hFirstElement)))

/* Position initiale d'un perso du fixe (96 octets) | EN: Initial position of a fix character (96 bytes) */
typedef struct PLD_tdstFixCharacterPosition {
    HIE_tdstSuperObject *hSuperObject;        /* +0x00 */
    MAT_tdstTransformation stMatrix;          /* +0x04 matrice initiale | EN: +0x04 initial matrix */
    ubiU32 ulFlags;                           /* +0x58 recopié dans HIE_tdstSuperObject.ulFlags
                                               * EN: +0x58 copied into HIE_tdstSuperObject.ulFlags */
    ubiU8 ucTransparency;                     /* +0x5c recopié dans fTransparenceLevel et tdst3dData.ucTransparency
                                               * EN: +0x5c copied into fTransparenceLevel and
                                               * tdst3dData.ucTransparency */
    ubiU8 aPad5d[3];
} PLD_tdstFixCharacterPosition;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(PLD_tdstFixCharacterPosition) == 96, "PLD_tdstFixCharacterPosition");
#endif

/* Informations du chargement binaire (PLD_g_stBinaryInfo) : table de types de 8 octets dont le premier mot de
 * 16 bits est la taille du type dans le fichier ; le chargeur copie les structures incluses avec ces tailles.
 * Seules les tailles lues par le code sont nommées (valeurs de la version Mac entre parenthèses).
 * EN: Information of the binary loading (PLD_g_stBinaryInfo): table of 8-byte types whose first 16-bit word is
 * the size of the type in the file; the loader copies the embedded structures with these sizes. Only the
 * sizes read by the code are named (values of the Mac version in parentheses). */
typedef struct PLD_tdstBinaryInfo {
    ubiU8 aUnknown000[0x280];
    ubiU16 uwFamilyListSize;                  /* +0x280 ancre de la liste des familles (12)
                                               * EN: +0x280 anchor of the family list (12) */
    ubiU8 aUnknown282[0x350 - 0x282];
    ubiU16 uwDebugInputEntriesSize;           /* +0x350 GAM_g_a_hDebugInputEntries (lu dans le fixe)
                                               * EN: +0x350 GAM_g_a_hDebugInputEntries (read in the fix) */
    ubiU8 aUnknown352[0x358 - 0x352];
    ubiU16 uwInputSize;                       /* +0x358 IPT_tdstInput (lu dans le fixe)
                                               * EN: +0x358 IPT_tdstInput (read in the fix) */
    ubiU8 aUnknown35a[0x378 - 0x35a];
    ubiU16 uwCharSize;                        /* +0x378 caractère (1) : le chemin de la vignette en fait 1024
                                               * EN: +0x378 character (1): the loading picture path has 1024 of them */
    ubiU8 aUnknown37a[0x5c8 - 0x37a];
    ubiU16 uwAnimBankSlotSize;                /* +0x5c8 emplacement de banque d'animations (20)
                                               * EN: +0x5c8 animation bank slot (20) */
    ubiU8 aUnknown5ca[0x600 - 0x5ca];
    ubiU16 uwAlwaysSize;                      /* +0x600 tdstAlways (28) */
    ubiU8 aUnknown602[0x618 - 0x602];
    ubiU16 uwObjectTypesSize;                 /* +0x618 tdstObjectType (36) */
    ubiU8 aUnknown61a[0x640 - 0x61a];
    ubiU16 uwFonGeneralSize;                  /* +0x640 FON_tdstGeneral (lu dans le fixe)
                                               * EN: +0x640 FON_tdstGeneral (read in the fix) */
    ubiU8 aUnknown642[0x680 - 0x642];
    ubiU16 uwSkippedListSize;                 /* +0x680 ancre sautée par le chargeur (12 ; sans doute la liste des
                                                 caméras, tdstEngineStructure.stCameraList)
                                                 EN: +0x680 anchor skipped by the loader (12; probably the list of
                                                 cameras, tdstEngineStructure.stCameraList) */
    ubiU8 aUnknown682[0x690 - 0x682];
    ubiU16 uwAlwaysActiveListSize;            /* +0x690 ancre des persos toujours actifs (12)
                                               * EN: +0x690 anchor of the always-active characters (12) */
    ubiU8 aUnknown692[0x6a0 - 0x692];
    ubiU16 uwList604Size;                     /* +0x6a0 ancre tdstEngineStructure.a_pvList604 (12)
                                               * EN: +0x6a0 anchor tdstEngineStructure.a_pvList604 (12) */
    ubiU8 aUnknown6a2[0x6b8 - 0x6a2];
    ubiU16 uwRandomStructureSize;             /* +0x6b8 RND_tdstRandomStructure (lu dans le fixe)
                                               * EN: +0x6b8 RND_tdstRandomStructure (read in the fix) */
    ubiU8 aUnknown6ba[0x6d0 - 0x6ba];
    ubiU16 uwSaiInternalSize;                 /* +0x6d0 SAI_tdstInternalStructure (8) */
    ubiU8 aUnknown6d2[0x710 - 0x6d2];
    ubiU16 uwTransformationSize;              /* +0x710 MAT_tdstTransformation (84) */
    ubiU8 aUnknown712[0x728 - 0x712];
    ubiU16 uwFontSize;                        /* +0x728 TXT_tdstFont (une par police chargée)
                                               * EN: +0x728 TXT_tdstFont (one per loaded font) */
    ubiU8 aUnknown72a[0x730 - 0x72a];
    ubiU16 uwVideoListSize;                   /* +0x730 VID_tdstVideoList */
    ubiU8 aUnknown732[0x788 - 0x732];
    ubiU16 uwTextHandleSize;                  /* +0x788 identifiant de texte du menu (M2D_g_a_lTextHandles : 131)
                                               * EN: +0x788 text identifier of the menu (M2D_g_a_lTextHandles: 131) */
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

/* En-tête de la zone du fixe (comme PLD_tdstLevelHeader, sans la somme de contrôle en tête)
 * EN: Header of the fix area (like PLD_tdstLevelHeader, without the leading checksum) */
typedef struct PLD_tdstFixHeader {
    ubiU32 a_ulSignature[3];                  /* +0x00 (non lus) | EN: +0x00 (not read) */
    ubiU32 ulDataClass;                       /* +0x0c version des données, comparée à PLD_g_ulEngineDataClass
                                               * EN: +0x0c data version, compared with PLD_g_ulEngineDataClass */
    char a_cDate[44];                         /* +0x10 date de fabrication (supposé ; adresse rangée dans
                                                 PLD_g_p_cFixDate)
                                                 EN: +0x10 build date (assumed; address stored in
                                                 PLD_g_p_cFixDate) */
    ubiU32 ulUnknown3c;                       /* +0x3c (non lu) | EN: +0x3c (not read) */
    ubiU32 ulUnknown40;                       /* +0x40 (non lu ; taille de mémoire temporaire au niveau)
                                               * EN: +0x40 (not read; temporary memory size at level) */
    ubiU32 ulUnknown44;                       /* +0x44 → PLD_g_ulFixUnknown44 (rôle inconnu)
                                               * EN: +0x44 → PLD_g_ulFixUnknown44 (role unknown) */
} PLD_tdstFixHeader;
R3_CHECK_OFFSET(PLD_tdstFixHeader, ulDataClass, 0x0c);
R3_CHECK_OFFSET(PLD_tdstFixHeader, ulUnknown44, 0x44);

/* Structure à données+0x1173c : +0x0c désigne PLD_fn_vLoadFix, rappelée à la fin du chargement du fixe si +0x04
 * est nul (vaut 4 dans les données ; rôle inconnu)
 * EN: Structure at data+0x1173c: +0x0c designates PLD_fn_vLoadFix, called back at the end of loading the fix if
 * +0x04 is null (is 4 in the data; role unknown) */
typedef struct PLD_tdstFixReload {
    ubiU32 ulUnknown00;                       /* +0x00 0xd4f70933 dans les données | EN: +0x00 0xd4f70933 in the data */
    ubiU32 ulUnknown04;                       /* +0x04 */
    ubiU32 ulUnknown08;                       /* +0x08 */
    void (*p_fnLoadFix)(void);                /* +0x0c */
} PLD_tdstFixReload;

/* ===================================================================================================== *
 * Données lues par PLD_fn_vLoadLevel dans les zones chargées (disposition du fichier, pointeurs relogés par
 * MNC). Le chargeur avance un curseur : mots isolés, blocs ci-dessous, et structures incluses copiées avec les
 * tailles de PLD_g_stBinaryInfo.
 * =====================================================================================================
 *
 * EN: ===================================================================================================== *
 * Data read by PLD_fn_vLoadLevel in the loaded areas (file layout, pointers relocated by MNC). The loader
 * advances a cursor: isolated words, blocks below, and embedded structures copied with the sizes of
 * PLD_g_stBinaryInfo.
 * ===================================================================================================== */

/* Zone de transition, après le premier mot (d_stViewportManagement) et l'ancre a_pvList604
 * EN: Transition area, after the first word (d_stViewportManagement) and the a_pvList604 anchor */
typedef struct PLD_tdstTransitionWorlds {
    struct GLI_tdstTexture_ *p_stLightMapTexture; /* +0x00 */
    struct GLI_tdstTexture_ *p_stTexture5a594; /* +0x04 → GLI_BIG_GLOBALS->p_stTexture5a594 (rôle inconnu) : relogé, sa
                                                 cible a la forme d'une texture (204 octets, comme la précédente)
                                                 EN: +0x04 → GLI_BIG_GLOBALS->p_stTexture5a594 (role unknown):
                                                 relocated, its
                                                 target has the shape of a texture (204 bytes, like the previous one) */
    HIE_tdstSuperObject *hDynamicWorld;       /* +0x08 ignoré si le niveau précédent avait une mémoire de transition
                                               * EN: +0x08 ignored if the previous level had a transition memory */
    HIE_tdstSuperObject *hRootSuperObject;    /* +0x0c */
    HIE_tdstSuperObject *hTransitionDynamicWorld; /* +0x10 */
    HIE_tdstSuperObject *hInactiveDynamicWorld; /* +0x14 */
} PLD_tdstTransitionWorlds;
R3_CHECK_OFFSET(PLD_tdstTransitionWorlds, hInactiveDynamicWorld, 0x14);

/* Objets géométriques de la transition (zone de transition)
 * EN: Geometric objects of the transition (transition area) */
typedef struct PLD_tdstTransitionObjects {
    ubiS32 lNbObjects;                        /* +0x00 */
    ubiU8 *d_ucFlags;                         /* +0x04 */
    struct GEO_tdstGeometricObject **d_p_stObjects; /* +0x08 */
    void **d_p_vParams;                       /* +0x0c */
} PLD_tdstTransitionObjects;

/* Les mêmes dans la zone du niveau, dans un autre ordre | EN: The same ones in the level area, in another order */
typedef struct PLD_tdstLevelTransitionObjects {
    ubiS32 lNbObjects;                        /* +0x00 */
    struct GEO_tdstGeometricObject **d_p_stObjects; /* +0x04 */
    void **d_p_vParams;                       /* +0x08 */
    ubiU8 *d_ucFlags;                         /* +0x0c */
} PLD_tdstLevelTransitionObjects;

/* En-tête de la zone du niveau, suivi du chemin de la vignette (PLD_g_stBinaryInfo.uwCharSize × 1024 octets)
 * EN: Header of the level area, followed by the loading picture path (PLD_g_stBinaryInfo.uwCharSize × 1024
 * bytes) */
typedef struct PLD_tdstLevelHeader {
    ubiU32 ulFixChecksum;                     /* +0x00 comparé à PLD_g_ulFixChecksum
                                               * EN: +0x00 compared with PLD_g_ulFixChecksum */
    ubiU32 a_ulSignature[3];                  /* +0x04 0x36c, 0x1c3, 0xb2 (non lus)
                                               * EN: +0x04 0x36c, 0x1c3, 0xb2 (not read) */
    ubiU32 ulDataClass;                       /* +0x10 version des données, comparée à PLD_g_ulEngineDataClass
                                               * EN: +0x10 data version, compared with PLD_g_ulEngineDataClass */
    char a_cDate[44];                         /* +0x14 date de fabrication (supposé ; adresse rangée dans
                                                 PLD_g_p_cLevelDate)
                                                 EN: +0x14 build date (assumed; address stored in
                                                 PLD_g_p_cLevelDate) */
    ubiU32 ulTempMemorySize;                  /* +0x40 ignoré : taille fixe 0x480000 (supposé)
                                               * EN: +0x40 ignored: fixed size 0x480000 (assumed) */
    ubiU32 bTransitionMemory;                 /* +0x44 créer les mémoires de transition
                                               * EN: +0x44 create the transition memories */
} PLD_tdstLevelHeader;
R3_CHECK_OFFSET(PLD_tdstLevelHeader, a_cDate, 0x14);
R3_CHECK_OFFSET(PLD_tdstLevelHeader, bTransitionMemory, 0x44);

/* Mondes du niveau | EN: Worlds of the level */
typedef struct PLD_tdstLevelWorlds {
    HIE_tdstSuperObject *hRootSuperObject;    /* +0x00 */
    HIE_tdstSuperObject *hDynamicWorld;       /* +0x04 */
    HIE_tdstSuperObject *hUnknown08;          /* +0x08 jamais lu | EN: +0x08 never read */
    HIE_tdstSuperObject *hInactiveDynamicWorld; /* +0x0c */
    HIE_tdstSuperObject *hSectorWorld;        /* +0x10 */
} PLD_tdstLevelWorlds;

/* Persos et objets de collision du niveau | EN: Characters and collision objects of the level */
typedef struct PLD_tdstLevelCharacters {
    void *p_vUnknown00;                       /* +0x00 → GAM_g_p_vUnknown278d10 */
    HIE_tdstSuperObject *hMainCharacter;      /* +0x04 */
    struct COL_tdstCollideObject *hZdxObject; /* +0x08 (récrit plus loin par PLD_tdstLevelMisc)
                                               * EN: +0x08 (rewritten further on by PLD_tdstLevelMisc) */
    struct COL_tdstCollideObject *hStaticZdxObject; /* +0x0c (idem) | EN: +0x0c (likewise) */
} PLD_tdstLevelCharacters;

/* Bloc de 52 octets lu avant SAI_g_stInternalStructure | EN: 52-byte block read before SAI_g_stInternalStructure */
typedef struct PLD_tdstLevelMisc {
    ubiU32 ulUnknown1b40;                     /* +0x00 → tdstEngineStructure.ulUnknown1b40 */
    ubiU32 ulNbSOL;                           /* +0x04 */
    struct SOL_tdstSOL_ **d_p_stSOL;          /* +0x08 */
    struct CINE_tdstCineList_ *p_stTransitionCineList; /* +0x0c */
    ubiU8 ucUnknown1b35;                      /* +0x10 → tdstEngineStructure.ucUnknown1b35 */
    ubiU8 ucNbRLITables;                      /* +0x11 */
    ubiU8 aPad12[2];
    ubiS32 *d_lOctreeFaceStamp;               /* +0x14 */
    ubiU32 ulNbOctreeFaceStamps;              /* +0x18 → COL_g_p_vNbOctreeFaceStamps : entier non relogé, longueur de
                                                 d_lOctreeFaceStamp (relevé : la cible suivante commence juste après
                                                 le tableau, dans les niveaux examinés)
                                                 EN: +0x18 → COL_g_p_vNbOctreeFaceStamps: non-relocated integer, length
                                                 of d_lOctreeFaceStamp (observed: the next target starts right
                                                 after the array, in the levels examined) */
    struct COL_tdstCollideObject *hZdxObject; /* +0x1c */
    struct COL_tdstCollideObject *hStaticZdxObject; /* +0x20 */
    ubiU32 ulAmbianceSoundEventId;            /* +0x24 */
    ubiU32 ulNbLevelSoundEvents;              /* +0x28 décalages de d_ulSoundEventOffsets dans la zone du niveau
                                               * EN: +0x28 offsets of d_ulSoundEventOffsets in the level area */
    ubiU32 ulNbTransitionSoundEvents;         /* +0x2c ... dans la zone de transition (rangés en premier)
                                               * EN: +0x2c ... in the transition area (stored first) */
    ubiU32 *d_ulSoundEventOffsets;            /* +0x30 décalages (NON relogés) de mots qui contiennent un
                                                 identifiant d'événement sonore, remplacé par son adresse
                                                 EN: +0x30 (NOT relocated) offsets of words that contain a sound
                                                 event
                                                 identifier, replaced by its address */
} PLD_tdstLevelMisc;
R3_CHECK_OFFSET(PLD_tdstLevelMisc, ucNbRLITables, 0x11);
R3_CHECK_OFFSET(PLD_tdstLevelMisc, d_lOctreeFaceStamp, 0x14);
R3_CHECK_OFFSET(PLD_tdstLevelMisc, ulNbOctreeFaceStamps, 0x18);
R3_CHECK_OFFSET(PLD_tdstLevelMisc, d_ulSoundEventOffsets, 0x30);

/* Fin de l'entrée d'un perso du fixe (après son super-objet et sa matrice)
 * EN: End of the entry of a fix character (after its superobject and its matrix) */
typedef struct PLD_tdstFixCharacterTail {
    ubiU32 ulFlags;                           /* +0x00 */
    ubiU8 ucTransparency;                     /* +0x04 */
    ubiU8 aPad05[3];
} PLD_tdstFixCharacterTail;

/* Mot de la zone désigné par d_ulSoundEventOffsets : identifiant dans le fichier, adresse après chargement
 * EN: Word of the area designated by d_ulSoundEventOffsets: identifier in the file, address after loading */
typedef union PLD_tduSoundEventSlot {
    ubiU32 ulId;
    void *p_stBlockEvent;
} PLD_tduSoundEventSlot;

/* Copie à la façon de CodeWarrior : tailles 1, 2, 4 et 8 en une lecture, les autres par BlockMoveData
 * EN: CodeWarrior-style copy: sizes 1, 2, 4 and 8 in a single read, the others through BlockMoveData */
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

/* Zones de mémoire de MNC (_tdeAreaName) | EN: MNC memory areas (_tdeAreaName) */
#define PLD_C_ulFixArea 0
#define PLD_C_ulTransition1Area 2
#define PLD_C_ulTransition2Area 3
#define PLD_C_ulFirstFamilyArea 102           /* zone de la banque d'animations n : 102 + n
                                               * EN: area of animation bank n: 102 + n */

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

/* Fonctions d'autres modules pas encore recompilées | EN: Functions of other modules not yet rewritten */
ubiU8 SND_fn_bUnloadBank(const char *p_szBank);
void HMU_fn_vDeleteLevelMemories(void);
void MNC_fn_pcUnLoadArea(ubiU32 ulArea);           /* ne rend rien malgré son nom
                                                    * EN: returns nothing despite its name */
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

/* Lecture au curseur et chargement d'une zone (PLD_fn_vLoadLevel, PLD_fn_vLoadFix)
 * EN: Cursor reading and loading of an area (PLD_fn_vLoadLevel, PLD_fn_vLoadFix) */
extern PLD_tdstBinaryInfo PLD_g_stBinaryInfo;
extern char GAM_g_szLoadedFixPath[];
char *MNC_fn_pcLoadArea(char *szName, ubiU32 ulArea);

/* ===================================================================================================== *
 * Lecture au curseur
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Cursor reading
 * ===================================================================================================== */

/* Mot de 32 bits | EN: 32-bit word */
static inline ubiU32 PLD_fn_ulReadLong(char **p_pcCursor)
{
    ubiU32 ulValue = *(ubiU32 *)*p_pcCursor;

    *p_pcCursor += sizeof(ubiU32);
    return ulValue;
}

#ifndef R3_NATIVE
/* Pointeur relogé | EN: Relocated pointer */
static inline void *PLD_fn_pvReadPointer(char **p_pcCursor)
{
    void *p_vValue = *(void **)*p_pcCursor;

    *p_pcCursor += sizeof(void *);
    return p_vValue;
}

/* Structure incluse de taille uwSize (PLD_g_stBinaryInfo) : copiée puis sautée
 * EN: Embedded structure of size uwSize (PLD_g_stBinaryInfo): copied then skipped */
#define PLD_M_vReadStruct(p_cCursor, p_vDst, uwSizeField) \
    do { \
        PLD_fn_vCopyBlock((p_vDst), (p_cCursor), PLD_g_stBinaryInfo.uwSizeField); \
        (p_cCursor) += PLD_g_stBinaryInfo.uwSizeField; \
    } while (0)

/* Structure incluse dont la taille native diffère du type de la destination (natif seulement)
 * EN: Embedded structure whose native size differs from the destination type (native only) */
#define PLD_M_vReadStructN(p_cCursor, p_vDst, uwSizeField, lNativeSize) \
    PLD_M_vReadStruct(p_cCursor, p_vDst, uwSizeField)

/* Bloc décrit dans ce fichier, lu en place au curseur, et sa taille dans le fichier
 * EN: Block described in this file, read in place at the cursor, and its size in the file */
#define PLD_M_pvAtCursor(p_cCursor) ((void *)(p_cCursor))
#define PLD_M_lFileSizeOf(Type) ((ubiS32)sizeof(Type))
#else
/* Natif (port/glue/r3_zones.c, chargeur port/loader) : le curseur reste dans le tampon de la zone, à la position
 * du fichier (vrac dans l'ordre des octets de l'hôte) ; un mot pointeur se lit par la table du chargeur (4 octets
 * dans le fichier) ; une structure ou un bloc du répertoire se lit à son adresse native (unité recopiée si sa
 * disposition native diffère), à la taille native, le curseur avançant de la taille du fichier.
 * EN: Native (port/glue/r3_zones.c, loader port/loader): the cursor stays in the area buffer, at the file
 * position (loose data in the host's byte order); a pointer word is read through the loader's table (4
 * bytes in the file); a structure or block of the directory is read at its native address (unit copied
 * again if its native layout differs), at the native size, the cursor advancing by the file size. */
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
/* tailles 32 bits des blocs de ce fichier (disposition du fichier)
 * EN: 32-bit sizes of the blocks of this file (file layout) */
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
 * de transition suit le bloc de transition courant
 * EN: Loads the file of area eArea (inline form of the original): the path of the fix is kept, and the
 * transition area follows the current transition block */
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
