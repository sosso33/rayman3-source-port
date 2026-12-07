/*
 * pla.h — module PLA (animation des acteurs : états, actions, canaux).
 *
 * Écarts avec les templates (le code fait foi) :
 *  - tdst3dData contient une MAT_tdstTransformation (stGLIObjectMatrix, +0x18) qui fait 0x54 octets et non
 *    0x50 : tout ce qui suit est décalé de +4 (h_WantedState en +0x88, ucFlagEndState en +0x90,
 *    ucFlagEndOfAnim en +0x91, hFirstActiveChannel en +0x9c) ;
 *  - tdstState : le template met hPrevBrother en +0x04 et p_stAnim en +0x0c ; le code lit l'animation en
 *    +0x04 (nombre d'images, indicateur de lissage) : la liste des états n'a qu'un lien (suivant), p_stAnim
 *    suit directement.
 * Seuls les champs utilisés sont détaillés.
 */
#ifndef R3_PLA_H
#define R3_PLA_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../mat/mat.h"

/* Animation (seuls les champs utilisés ici) — à déplacer dans le module des animations (A3D) */
typedef struct PLA_tdstAnim_ {
    ubiU16 uwNumberOfFrames;            /* +0x00 */
    ubiU8 ucFrameRate;                  /* +0x02 supposé */
    ubiU8 ucNumberOfChannels;           /* +0x03 nombre de canaux (taille du tableau d'éléments 3D) */
    ubiU8 aUnknown04[4];                /* +0x04 */
    void *p_stMorphData;                /* +0x08 supposé : données de morphing (nul si aucune) */
    ubiU8 aUnknown0c[3];                /* +0x0c */
    ubiU8 bSmoothAnim;                  /* +0x0f nom supposé : animation lissée (interpolée) */
} PLA_tdstAnim_;
R3_CHECK_OFFSET(PLA_tdstAnim_, bSmoothAnim, 0x0f);

/* État d'animation d'une famille d'acteurs (template tdstState moins 8 octets : un seul lien) */
typedef struct tdstState {
    struct tdstState *hNextBrother;     /* +0x00 */
    PLA_tdstAnim_ *p_stAnim;            /* +0x04 nul pour un état sans animation */
    ubiU8 aLists08[0x18];               /* +0x08 listes des transitions et des états interdits */
    struct tdstState *h_NextState;      /* +0x20 */
    void *h_LinkedMechanicsIdCard;      /* +0x24 */
    void *szLevelList;                  /* +0x28 */
    void *szAnimationSectionName;       /* +0x2c */
    ubiU8 ucRepeatAnimation;            /* +0x30 */
    ubiU8 scSpeedAnim;                  /* +0x31 */
    ubiU8 ucTransitionStatusFlag;       /* +0x32 */
    ubiU8 ucCustomBits;                 /* +0x33 */
} tdstState;
R3_CHECK_OFFSET(tdstState, ucTransitionStatusFlag, 0x32);

/* ucTransitionStatusFlag : l'état ne peut être quitté que par ses transitions (supposé) */
#define PLA_C_ucTransitionStatusMandatory 1

/* Famille d'acteurs (template tdstFamily, seuls les champs utilisés) — à déplacer avec les familles */
typedef struct PLA_tdstFamily_ {
    ubiU8 aHeader[0x10];                /* +0x00 liens, type de famille */
    tdstState *hFirstState;             /* +0x10 premier état (hForStateArray) */
    ubiU8 aOther14[0x3a];               /* +0x14 */
    ubiU8 ucStorageBank;                /* +0x4e */
    ubiU8 ucProperties;                 /* +0x4f */
} PLA_tdstFamily_;
R3_CHECK_OFFSET(PLA_tdstFamily_, ucStorageBank, 0x4e);

/* Élément 3D d'une image (6 octets ; seul le canal de morphing est lu ici) — à déplacer avec A3D */
typedef struct PLA_tdstElt3d_ {
    ubiU8 aUnknown00[2];                /* +0x00 */
    ubiU8 ucMorphChannel;               /* +0x02 supposé : canal (numéro de tâche de morphing) */
    ubiU8 aUnknown03[3];                /* +0x03 */
} PLA_tdstElt3d_;

/* Canal d'animation actif (seuls les champs utilisés ici) — à déplacer avec les canaux (CHN) */
typedef struct PLA_tdstChannel_ {
    HIE_tdstSuperObject *hSuperObject;  /* +0x00 super-objet animé par le canal */
    void *hReserved;                    /* +0x04 */
    struct PLA_tdstChannel_ *hNextActiveChannel; /* +0x08 */
} PLA_tdstChannel_;

/* Données 3D d'un acteur (template tdst3dData, décalé comme dit plus haut) */
typedef struct tdst3dData {
    tdstState *h_InitialState;          /* +0x00 */
    tdstState *h_CurrentState;          /* +0x04 */
    tdstState *h_FirstStateOfAction;    /* +0x08 premier état de l'action en cours */
    void *h_InitialObjectsTable;        /* +0x0c */
    void *h_CurrentObjectsTable;        /* +0x10 */
    void *h_Family;                     /* +0x14 */
    MAT_tdstTransformation stGLIObjectMatrix; /* +0x18 */
    MAT_tdstTransformation *p_stGLIObjectAbsoluteMatrix; /* +0x6c */
    MTH_tdxReal xCurrentFrame;          /* +0x70 */
    ubiU8 ucRepeatAnimation;            /* +0x74 */
    ubiU8 ucNextEvent;                  /* +0x75 */
    void *d_ucEventActivation;          /* +0x78 */
    void *p_stCurrentHieCouples;        /* +0x7c */
    ubiU16 wCurrentHieNbCouples;        /* +0x80 */
    ubiU16 wSizeOfArrayOfElts3d;        /* +0x82 */
    tdstState *h_StateInLastFrame;      /* +0x84 */
    tdstState *h_WantedState;           /* +0x88 */
    MTH_tdxReal xForcedFrame;           /* +0x8c */
    ubiU8 ucFlagEndState;               /* +0x90 */
    ubiU8 ucFlagEndOfAnim;              /* +0x91 */
    void *hArrayOfChannels;             /* +0x94 */
    ubiU32 ulNumberOfChannels;          /* +0x98 */
    PLA_tdstChannel_ *hFirstActiveChannel; /* +0x9c */
    /* stFrame3d (+0xa0) */
    PLA_tdstElt3d_ *p_stArrayOfElts3d;  /* +0xa0 */
    void *p_stAngularSpeedMatrix;       /* +0xa4 */
    void *p_stLinearSpeedVector;        /* +0xa8 */
    void *a2_stHierarchy[2];            /* +0xac */
    void *a2_stDeformation[2];          /* +0xb4 */
    void *p_stFrameAnim;                /* +0xbc stFrame3d.p_stAnim */
    ubiU16 uwFrameNumber;               /* +0xc0 */
    ubiU8 ucMatrixUpdated;              /* +0xc2 */
    ubiU8 ucCacheEntry;                 /* +0xc3 */
    void *hMorphChannelList;            /* +0xc4 */
    ubiU32 ulStartTime;                 /* +0xc8 */
    ubiS32 ulTimeDelay;                 /* +0xcc */
    ubiU32 ulTimePreviousFrame;         /* +0xd0 */
    MTH_tdxReal xLastFrame;             /* +0xd4 */
    ubiU8 bStateJustModified;           /* +0xd8 */
    ubiU8 bSkipCurrentFrame;            /* +0xd9 */
    void *p_stShadowVisualMaterial;     /* +0xdc */
    void *p_stShadowTexture;            /* +0xe0 */
    MTH_tdxReal xShadowScaleX;          /* +0xe4 */
    MTH_tdxReal xShadowScaleY;          /* +0xe8 */
    ubiS16 xShadowQuality;              /* +0xec */
    ubiU16 uwNbEngineFrameSinceLastMechEvent; /* +0xee */
    ubiU8 ucFrameRate;                  /* +0xf0 images par seconde (0 : animation figée) */
    ubiU8 ucFlagModifState;             /* +0xf1 */
    ubiS32 lDrawMaskInit;               /* +0xf4 */
    ubiS32 lDrawMask;                   /* +0xf8 */
    ubiS32 lLastComputeFrame;           /* +0xfc */
    MAT_tdstTransformation stLastEventGlobalPosition; /* +0x100 */
    ubiU8 bAnimMatrixChanged;           /* +0x154 */
    ubiU8 ucUserEventFlags;             /* +0x155 */
    ubiU8 ucBrainComputationFrequency;  /* +0x156 */
    ubiU8 cBrainCounter;                /* +0x157 */
    ubiU16 uwBrainMainCounter;          /* +0x158 */
    ubiU8 ucTransparency;               /* +0x15a */
    ubiU8 bDiscreetSpeed;               /* +0x15b */
} tdst3dData;
R3_CHECK_OFFSET(tdst3dData, a2_stDeformation, 0xb4);
R3_CHECK_OFFSET(tdst3dData, hMorphChannelList, 0xc4);
R3_CHECK_OFFSET(tdst3dData, ucFrameRate, 0xf0);
R3_CHECK_OFFSET(tdst3dData, lLastComputeFrame, 0xfc);
R3_CHECK_OFFSET(tdst3dData, bDiscreetSpeed, 0x15b);
R3_CHECK_OFFSET(tdst3dData, h_WantedState, 0x88);
R3_CHECK_OFFSET(tdst3dData, ucFlagEndState, 0x90);
R3_CHECK_OFFSET(tdst3dData, ucFlagEndOfAnim, 0x91);
R3_CHECK_OFFSET(tdst3dData, hFirstActiveChannel, 0x9c);

/* Objet moteur d'un acteur, seul le premier bloc est utilisé ici — à déplacer dans le module des acteurs */
typedef struct PLA_tdstEngineObject_ {
    tdst3dData *h3dData;                /* +0x00 */
} PLA_tdstEngineObject_;

/* Bit de ulFlags du super-objet : transparence gérée à part (non propagée aux modules) — nom supposé */
#define HIE_C_Flag_NotAffectedByActorTransparency 0x00010000u
/* Bit de lDrawModeMask : objet dessiné transparent */
#define HIE_C_lDrawMask_Transparent 0x00000008 /* nom supposé (bit 3 du masque d'affichage) */

ACP_tdxBool PLA_fn_bTestCurrentAction(HIE_tdstSuperObject *hSO, tdstState *hAction);
ACP_tdxBool PLA_fn_bTestIfActorIsInSmoothAnim(HIE_tdstSuperObject *hSO);
ACP_tdxBool PLA_fn_bTestIfEndOfAction(HIE_tdstSuperObject *hSO);
ACP_tdxBool PLA_fn_bTestIfEndOfAnim(HIE_tdstSuperObject *hSO);
ubiU16 PLA_fn_uwGetNbFrameInCurrAnim(HIE_tdstSuperObject *hSO);
void PLA_fn_vUpdateTransparencyForModules(HIE_tdstSuperObject *hSO);

/* Tas de super-objets et de matrices des modules d'acteurs (1 024 entrées + une de secours) */
#define PLA_C_ulNbSupObjInHeap 1024
#define PLA_C_ulNbMatricesInHeap (PLA_C_ulNbSupObjInHeap + 1)

/* Moteur (g_stEngineStructure du module GAM), seuls les champs lus ici — à déplacer dans src/gam */
typedef struct PLA_tdstEngineStructure_ {
    ubiU8 aUnknown00[0x6c];
    ubiU32 ulCurrentTimerCount;         /* +0x6c horloge courante en ms (supposé) */
    ubiU8 aUnknown70[0x44];
    ubiU32 ulUsefulDeltaTime;           /* +0xb4 durée de la trame en ms (supposé) */
    ubiU32 ulPauseTimerCount;           /* +0xb8 supposé : horloge de référence (pause) */
} PLA_tdstEngineStructure_;
R3_CHECK_OFFSET(PLA_tdstEngineStructure_, ulPauseTimerCount, 0xb8);

extern PLA_tdstEngineStructure_ PLA_g_stEngineStructure;
extern ubiS32 HIE_g_lGlobalMatrixFrameCounter;
extern MAT_tdstTransformation *PLA_g_a_stMatrixHeap;
extern HIE_tdstSuperObject *PLA_g_a_stSupObjHeap;
extern ubiU32 PLA_g_ulNbSupObjUsed;
extern ubiU32 PLA_g_ulNextFreeSupObj;
extern ubiU32 PLA_g_ulMaxSupObjUsed;
extern ubiU32 PLA_g_ulUnknown24ada8;
extern ubiU16 PLA_g_a_uwSupObjUsed[PLA_C_ulNbSupObjInHeap];
extern ubiU32 PLA_g_ulRandomIndex;
extern ubiS32 PLA_g_lFrameByFrame;
extern MTH3D_tdstVector PLA_g_stLinearSpeedVector;

/* Détache le super-objet de ses frères et de son père (HIE_fn_vIsolate en ligne) */
static inline void PLA_fn_vIsolate(HIE_tdstSuperObject *hSO)
{
    if (hSO->hNextBrother != NULL)
        hSO->hNextBrother->hPrevBrother = hSO->hPrevBrother;
    if (hSO->hPrevBrother != NULL)
        hSO->hPrevBrother->hNextBrother = hSO->hNextBrother;
    if (hSO->hFather != NULL) {
        hSO->hFather->lNumberOfElements--;
        if (hSO->hFather->hFirstElement == hSO)
            hSO->hFather->hFirstElement = hSO->hNextBrother;
        if (hSO->hFather->hLastElement == hSO)
            hSO->hFather->hLastElement = hSO->hPrevBrother;
    }
}

/* Rend au tas le super-objet d'un canal (détaché, marqué libre) et vide le lien du canal */
static inline void PLA_fn_vFreeChannelSupObj(HIE_tdstSuperObject **p_hSO)
{
    PLA_fn_vIsolate(*p_hSO);
    (*p_hSO)->hNextBrother = NULL;
    (*p_hSO)->hPrevBrother = NULL;
    (*p_hSO)->hFather = NULL;
    if (*p_hSO != &PLA_g_a_stSupObjHeap[PLA_C_ulNbSupObjInHeap])
        PLA_g_a_uwSupObjUsed[(ubiS32)((ubiU8 *)*p_hSO - (ubiU8 *)PLA_g_a_stSupObjHeap) / (ubiS32)sizeof(HIE_tdstSuperObject)] = 0;
    PLA_g_ulNbSupObjUsed--;
    *p_hSO = NULL;
}

ACP_tdxBool PLA_fn_bTestNewState(HIE_tdstSuperObject *hSO, tdstState *hState);
ACP_tdxBool PLA_fn_vInitNewState(HIE_tdstSuperObject *hSO, tdstState *hState);
ACP_tdxBool PLA_fn_bSetNewStateWithRandom(HIE_tdstSuperObject *hSO, tdstState *hState);
void PLA_fn_vSetCurrFrame(HIE_tdstSuperObject *hSO, ubiS16 wFrame);
void PLA_fn_vRefreshFrameNumber(HIE_tdstSuperObject *hSO);
void PLA_fn_vComputeNextFrame(HIE_tdstSuperObject *hSO);
ACP_tdxBool PLA_fn_bSkipCurrentFrame(HIE_tdstSuperObject *hSO);
void PLA_fn_vStopCurrentMorphAnim(HIE_tdstSuperObject *hSO);
void PLA_fn_vRefreshGlobalMatrixUnderCharacter(HIE_tdstSuperObject *hSO);
void PLA_fn_vRefreshGlobalMatrixOfAnimsHierarchy(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *PLA_fn_hFindNextFreeSupObj(void);
void PLA_fn_vInitHeaps(void);
MTH3D_tdstVector *PLA_fn_stGetLinearSpeedVector(HIE_tdstSuperObject *hSO, MTH_tdxReal xLastFrame);
void PLA_fn_vDesInitAllChildOfCharacter(HIE_tdstSuperObject *hSO, PLA_tdstEngineObject_ *p_stEngineObject);

/* Fonctions d'autres modules pas encore recompilées (retours courts déclarés sur 32 bits : l'original
 * les tronque lui-même) */
ACP_tdxBool PLA_fn_bDoAnimPlayerForCharacter(HIE_tdstSuperObject *hSO, ubiU8 ucForce, ubiU8 ucNoEvent);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
void MAT_fn_vCompose(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA,
                     MAT_tdstTransformation *p_stB);
tdstState *fn_hIfExistTransitionalWithTargetState(tdstState *hCurrent, tdstState *hTarget);
tdstState *fn_hIfExistProhibitedState(tdstState *hCurrent, tdstState *hTarget);
ubiU32 fn_bIsInFix(void *p_stEngineObject);
ACP_tdxBool GAM_fn_bIsEngineInFixMode(void);
void GAM_fn_vSetEngineInFixMode(void);
void GAM_fn_vSetEngineInLevelMode(void);
void fn_vAllocArrayOfElts3d(tdst3dData *h3dData, ubiU16 uwNbElts);
void fn_vFreeArrayOfElts3d(tdst3dData *h3dData);
void fn_vUpdateCurrentActivationForCharacter(HIE_tdstSuperObject *hSO);
ubiS32 fn_scGetSpeedInState(tdstState *hState);
void fn_v3dDataSetFrameRate(tdst3dData *h3dData, ubiU8 ucFrameRate);
void fn_vInitAllEvents(HIE_tdstSuperObject *hSO, ubiU16 uwFrame);
void fn_vDesInitAllEvents(HIE_tdstSuperObject *hSO, tdstState *hState, ubiS32 iMode);
ubiU32 RND_fn_ulGetUnsignedLongRandomValue(ubiU32 ulIndex, ubiU32 ulMin, ubiU32 ulMax);
void fn_vChangeStorageBank(ubiU8 ucBank);
MTH3D_tdstVector *fn_p_stGetLinearSpeedVector(PLA_tdstAnim_ *p_stAnim, ubiU16 uwFrame);
void fn_vTransferSpeedInformationPLA_DNM(HIE_tdstSuperObject *hSO, MTH_tdxReal xLastFrame);
tdstState *fn_hGetNextStateInState(tdstState *hState);
void fn_vFreeCSOList(void **p_hArrayOfChannels);
void fn_vRemoveAllSubAnimations(HIE_tdstSuperObject *hSO);
void HMU_fn_vFree(void **p_p_vPointer, ubiU8 ucBlockId);

#endif
