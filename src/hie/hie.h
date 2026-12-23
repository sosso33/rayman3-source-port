/*
 * hie.h — module HIE (hiérarchie de super-objets).
 * Disposition : template HIE_tdstSuperObject, confirmée par les accès du code.
 * EN: hie.h — HIE module (superobject hierarchy).
 * Layout: template HIE_tdstSuperObject, confirmed by the code's accesses.
 */
#ifndef R3_HIE_H
#define R3_HIE_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"

typedef struct HIE_tdstSuperObject HIE_tdstSuperObject;

struct HIE_tdstSuperObject {
    ubiU32 ulTypeOfLinkedObject;            /* +0x00 */
    void *hLinkedObject;                    /* +0x04 */
    HIE_tdstSuperObject *hFirstElement;     /* +0x08 premier fils | EN: +0x08 first child */
    HIE_tdstSuperObject *hLastElement;      /* +0x0c dernier fils | EN: +0x0c last child */
    ubiS32 lNumberOfElements;               /* +0x10 */
    HIE_tdstSuperObject *hNextBrother;      /* +0x14 */
    HIE_tdstSuperObject *hPrevBrother;      /* +0x18 */
    HIE_tdstSuperObject *hFather;           /* +0x1c */
    void *hLocalMatrix;                     /* +0x20 MAT_tdstTransformation* */
    void *hGlobalMatrix;                    /* +0x24 */
    ubiS32 lLastComputeFrame;               /* +0x28 */
    ubiS32 lDrawModeMask;                   /* +0x2c */
    ubiU32 ulFlags;                         /* +0x30 */
    void *hVisualBoundingVolume;            /* +0x34 */
    void *hCollideBoundingVolume;           /* +0x38 */
    MTH3D_tdstVector stSemiLookAtVector;    /* +0x3c */
    float fTransparenceLevel;               /* +0x48 */
    ubiU32 ulOutlineColor;                  /* +0x4c */
    ubiS32 lDisplayPrioriry;                /* +0x50 */
    ubiS32 lIL_Status;                      /* +0x54 */
    MTH3D_tdstVector stIL_AmbientColor;     /* +0x58 */
    MTH3D_tdstVector stIL_ParallelDirection; /* +0x64 */
    MTH3D_tdstVector stIL_ParallelColor;    /* +0x70 */
    ubiU8 ucSuperImposedOnWhichViewport;    /* +0x7c */
    ubiU8 bIsSPO;                           /* +0x7d */
    ubiU8 xTransition;                      /* +0x7e */
};
R3_CHECK_OFFSET(HIE_tdstSuperObject, ulFlags, 0x30);
R3_CHECK_OFFSET(HIE_tdstSuperObject, ulOutlineColor, 0x4c);
R3_CHECK_OFFSET(HIE_tdstSuperObject, xTransition, 0x7e);

/* Listes de « faux » personnages (HIE_g_a_stCheapCharacterLists) : un même personnage dessiné à plusieurs positions
 * (une instance par position) ; disposition d'après le code de HIE et de l'IA
 * EN: Lists of "fake" characters (HIE_g_a_stCheapCharacterLists): the same character drawn at several positions
 * (one instance per position); layout according to the HIE and AI code */
#define HIE_C_lMaxCheapCharacterLists 10
#define HIE_C_lMaxCheapCharacters 40

typedef struct HIE_tdstCheapCharacter {
    MTH3D_tdstVector stPosition;              /* +0x00 */
    MTH_tdxReal xUnknown0c;                   /* +0x0c mis à 0 à l'ajout | EN: +0x0c set to 0 on addition */
    MTH_tdxReal xDirY;                        /* +0x10 (supposé) | EN: +0x10 (assumed) */
    MTH_tdxReal xDirX;                        /* +0x14 (supposé) | EN: +0x14 (assumed) */
    ubiU32 ulDeactivationTime;                /* +0x18 instant de la désactivation (0 : définitive)
                                               * EN: +0x18 instant of deactivation (0: permanent) */
    ubiS8 cActive;                            /* +0x1c */
    ubiU8 aPad1d[3];
} HIE_tdstCheapCharacter;
_Static_assert(sizeof(HIE_tdstCheapCharacter) == 0x20, "HIE_tdstCheapCharacter");

struct GLI_tdstMaterial_;                     /* src/gli/gli.h */
typedef struct tdstCheapCharacterList {
    HIE_tdstSuperObject *hCharacter;          /* +0x000 personnage dessiné | EN: +0x000 character drawn */
    HIE_tdstCheapCharacter a_stInstances[HIE_C_lMaxCheapCharacters]; /* +0x004 */
    ubiU32 ulNbInstances;                     /* +0x504 */
    ubiU32 ulMaxInstances;                    /* +0x508 */
    ubiU32 ulFarthest;                        /* +0x50c instance active la plus éloignée de la référence
                                               * EN: +0x50c active instance farthest from the reference */
    ubiU32 ulNearest;                         /* +0x510 instance active la plus proche
                                               * EN: +0x510 closest active instance */
    ubiU32 ulReactivated;                     /* +0x514 instance réactivée par le dernier test
                                               * EN: +0x514 instance reactivated by the last test */
    ubiU32 ulReactivationDelay;               /* +0x518 délai de réactivation (0 : jamais)
                                               * EN: +0x518 reactivation delay (0: never) */
    MTH_tdxReal xSqNearDistance;              /* +0x51c carré de la distance « trop près »
                                               * EN: +0x51c square of the "too close" distance */
    MTH_tdxReal xSqFarDistance;               /* +0x520 carré de la distance « trop loin »
                                               * EN: +0x520 square of the "too far" distance */
    ubiU32 ulFlags;                           /* +0x524 HIE_C_ulCheapList… */
    struct GLI_tdstMaterial_ *hAuraMaterial;  /* +0x528 */
    MTH3D_tdstVector stAuraColor;             /* +0x52c (supposé) | EN: +0x52c (assumed) */
    MTH_tdxReal xAuraA;                       /* +0x538 premier coefficient / 255
                                               * EN: +0x538 first coefficient / 255 */
    MTH_tdxReal xAuraB;                       /* +0x53c second coefficient / 255 */
    ubiU32 ulUnknown540;                      /* +0x540 posé à 1 si hAuraMaterial est non nul et
                                                 HIE_g_ulFakeInstanceCondition nul
                                                 EN: +0x540 set to 1 if hAuraMaterial is nonzero and
                                                 HIE_g_ulFakeInstanceCondition zero */
    ubiU32 bSentThisFrame;                    /* +0x544 posé à l'envoi, remis à 0 après l'affichage des auras
                                               * EN: +0x544 set on sending, reset to 0 after the auras are displayed */
    ubiU32 ulUnknown548;                      /* +0x548 */
    ubiU8 aUnknown54c[4];
    ubiU8 ucMode;                             /* +0x550 bit 0 : enlever la plus proche, bit 1 : la plus éloignée
                                               * EN: +0x550 bit 0: remove the closest, bit 1: the farthest */
    ubiU8 aPad551[3];
} tdstCheapCharacterList;
R3_CHECK_OFFSET(tdstCheapCharacterList, ulNbInstances, 0x504);
R3_CHECK_OFFSET(tdstCheapCharacterList, hAuraMaterial, 0x528);
R3_CHECK_OFFSET(tdstCheapCharacterList, bSentThisFrame, 0x544);
R3_CHECK_OFFSET(tdstCheapCharacterList, ucMode, 0x550);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(tdstCheapCharacterList) == 0x554, "tdstCheapCharacterList");
#endif

/* Types de super-objet (ulTypeOfLinkedObject) | EN: Superobject types (ulTypeOfLinkedObject) */
#define HIE_C_ulActor 2
#define HIE_C_ulTypeUnknown 1                 /* type donné à la création (monde, supposé)
                                               * EN: type given at creation (world, assumed) */
#define HIE_C_ulPhysicalObjectTypes 0x18      /* objet physique (0x08), objet physique miroir (0x10)
                                               * EN: physical object (0x08), mirror physical object (0x10) */
#define HIE_C_ulIPOTypes 0x60                 /* objet physique instancié (0x20), IPO miroir (0x40)
                                               * EN: instanced physical object (0x20), mirror IPO (0x40) */
#define HIE_C_ulMirrorTypes 0x250             /* objet physique miroir, IPO miroir, miroir (0x200)
                                               * EN: mirror physical object, mirror IPO, mirror (0x200) */
#define HIE_C_ulPhysicalObject 0x08
#define HIE_C_ulPOMirror 0x10
#define HIE_C_ulIPOMirror 0x40
#define HIE_C_ulMirror 0x200
#define HIE_C_ulGeometricObject 0x400
#define HIE_C_ulNoGeometryTypes 0x600         /* miroir, objet géométrique : rien à tester | EN: mirror, geometric object: nothing to test */         /* objet géométrique lié directement (supposé)
                                                                                                       * EN: geometric object linked directly (assumed) */

/* Drapeaux (ulFlags) | EN: Flags (ulFlags) */
#define HIE_C_Flag_NotPickable 0x00000001u       /* posé avec le drapeau « superposé » (supposé)
                                                  * EN: set with the "superimposed" flag (assumed) */
#define HIE_C_Flag_TranslationOnly 0x00000004u   /* matrice globale réduite à une translation (supposé)
                                                  * EN: global matrix reduced to a translation (assumed) */
#define HIE_C_Flag_ExploreIfMissed 0x00000200u   /* fils testés même si le volume est manqué (supposé)
                                                  * EN: children tested even if the volume is missed (assumed) */
#define HIE_C_Flag_BoxBoundingVolume 0x00000010u /* volume de visibilité : boîte (sinon sphère)
                                                  * EN: visibility volume: box (otherwise sphere) */
#define HIE_C_Flag_SuperImposed 0x00000020u
#define HIE_C_Flag_IgnoreCulling 0x00000800u     /* fils exploré même découpé (supposé)
                                                  * EN: child explored even if clipped (assumed) */
#define HIE_C_Flag_Hidden 0x00000002u            /* pas envoyé à l'affichage (supposé)
                                                  * EN: not sent to display (assumed) */
#define HIE_C_Flag_NoViewportLights 0x00020000u  /* lumières de la fenêtre éteintes pendant l'envoi (supposé)
                                                  * EN: window lights turned off during the send (assumed) */
#define HIE_C_Flag_SuperImposedClipping 0x00040000u
#define HIE_C_Flag_OutLineMode 0x00080000u

ubiU32 HIE_fn_ulGetSuperObjectType(HIE_tdstSuperObject *hSO);
void *HIE_fn_hGetSuperObjectObject(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *HIE_fn_hGetSuperObjectFirstChild(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *HIE_fn_hGetSuperObjectFather(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *HIE_fn_hForceGetSuperObjectNextBrother(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *HIE_fn_hForceGetSuperObjectPrevBrother(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *HIE_fn_hGetChildNumber(HIE_tdstSuperObject *hSO, ubiS32 lIndex);
ubiS32 HIE_fn_lGetSuperObjectDrawMask(HIE_tdstSuperObject *hSO);
void HIE_fn_vSetSuperObjectDrawMask(HIE_tdstSuperObject *hSO, ubiS32 lMask);
void HIE_fn_vIsolate(HIE_tdstSuperObject *hSO);
void HIE_fn_SO_UnsetSuperImposedClipping(HIE_tdstSuperObject *hSO);
void HIE_fn_SO_vSetOutLineMode(HIE_tdstSuperObject *hSO, ubiU8 bOn, ubiU32 ulColor);
void *HIE_fn_hGetSuperObjectLight(HIE_tdstSuperObject *hSO);
void HIE_fn_vValidateGlobalMatrix(HIE_tdstSuperObject *hSO);
ACP_tdxBool HIE_fn_bIsGlobalMatrixValid(HIE_tdstSuperObject *hSO);
void HIE_fn_vInvalidateOneGlobalMatrix(HIE_tdstSuperObject *hSO);
void HIE_fn_vInvalidateHierarchy(HIE_tdstSuperObject *hSO);
void HIE_fn_vResetMatrix(HIE_tdstSuperObject *hSO);
void HIE_fn_vComputeNewRelativeMatrix(HIE_tdstSuperObject *hSO);
void HIE_fn_vUpdateGlobalMatrix(HIE_tdstSuperObject *hSO);
void HIE_fn_vRecUpdateGlobalMatrix(HIE_tdstSuperObject *hSO);
void HIE_fn_vChangeFather(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hNewFather, ubiU8 ucAsFirstChild);
void HIE_fn_vPushMatrix(HIE_tdstSuperObject *hSO);
void HIE_fn_vRefreshHierarchy(HIE_tdstSuperObject *hSO);
ACP_tdxBool HIE_fn_bPopMatrix(void);
ACP_tdxBool HIE_fn_bLoadIdentity(void);
void HIE_fn_vInitMatrixStack(void);
void HIE_fn_vCreateMatrixStack(void);
void HIE_fn_vPushOnCameraMatrixStack(HIE_tdstSuperObject *hSO);
ACP_tdxBool HIE_fn_bPopOnCameraMatrixStack(void);
ACP_tdxBool HIE_fn_bFindMirrorInHierarchy(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *HIE_fn_p_stCreateSuperObjectTab(ubiS32 lNb);
HIE_tdstSuperObject *HIE_fn_hGetElementFormFixViewport(ubiS16 wIndex);
HIE_tdstSuperObject *HIE_fn_SO_vSetSuperimposedFlag(HIE_tdstSuperObject *hSO); /* r3 de l'original
                                                                                * EN: r3 of the original */
HIE_tdstSuperObject *HIE_fn_SO_vClearSuperimposedFlag(HIE_tdstSuperObject *hSO); /* r3 de l'original
                                                                                  * EN: r3 of the original */
void HIE_fn_SO_SetSuperImposedClipping(HIE_tdstSuperObject *hSO, ubiS32 lLeft, ubiS32 lTop, ubiS32 lRight,
                                       ubiS32 lBottom);
ubiU32 HIE_fn_SO_SwitchSuperImposedTab(ubiS32 lSave); /* renvoie ce que l'original laisse dans r3
                                                       * EN: returns what the original leaves in r3 */
void HIE_vSetCharactereRLI(ubiU8 ucParam1, ubiU8 ucParam2, ubiU8 ucParam3, MTH_tdxReal xFactor);
ACP_tdxBool HIE_bDetectIntersectSegmentWithSuperObject(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                                      HIE_tdstSuperObject *hSO);

#endif
