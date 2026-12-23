/*
 * cs_types.h — module CS : ensemble de collision d'un objet moteur (bloc tdstEngineObject.h_CollSet), listes de
 * zones (ZDD, ZDE, ZDM, ZDR) et listes d'activation. Seulement des types (inclus aussi par src/ai_engine).
 * EN: cs_types.h — CS module: collision set of an engine object (block tdstEngineObject.h_CollSet), zone lists
 * (ZDD, ZDE, ZDM, ZDR) and activation lists. Types only (also included by src/ai_engine).
 */
#ifndef R3_CS_TYPES_H
#define R3_CS_TYPES_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"

typedef struct COL_tdstCollideObject COL_tdstCollideObject;   /* src/col/col.h */

/* Listes de zones (ZDx) d'un ensemble de collision et ensembles de zones actives (vues d'après le code)
 * EN: Zone lists (ZDx) of a collision set and sets of active zones (views from the code) */
typedef struct tdstZdxListNode {
    struct tdstZdxListNode *hNextBrother;     /* +0x00 */
    COL_tdstCollideObject *hGeoObj;           /* +0x04 */
} tdstZdxListNode;

typedef struct tdstZdxList {
    tdstZdxListNode *hFirstElement;           /* +0x00 */
    tdstZdxListNode *hLastElement;            /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstZdxList;

typedef struct tdstZoneSetNode {
    struct tdstZoneSetNode *hNextBrother;     /* +0x00 */
    ubiU16 uwZdxIndex;                        /* +0x04 indice de la zone active dans la liste du type
                                               * EN: +0x04 index of the active zone in the list of the type */
} tdstZoneSetNode;

typedef struct tdstZoneSet {
    tdstZoneSetNode *hFirstElement;           /* +0x00 zones actives, par indice croissant
                                               * EN: +0x00 active zones, by increasing index */
    tdstZoneSetNode *hLastElement;            /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstZoneSet;

/* Ensemble de collision d'un personnage (template tdstCollSet, confirmé par le code)
 * EN: Collision set of a character (template tdstCollSet, confirmed by the code) */
typedef struct tdstCollSet {
    void *hZddList;                           /* +0x00 tdstZdxList* */
    void *hZdeList;                           /* +0x04 */
    void *hZdmList;                           /* +0x08 */
    void *hZdrList;                           /* +0x0c */
    void *hZddActivationList;                 /* +0x10 */
    void *hZdeActivationList;                 /* +0x14 */
    void *hZdmActivationList;                 /* +0x18 */
    void *hZdrActivationList;                 /* +0x1c */
    tdstZoneSet *hZddCurrentActivation;              /* +0x20 */
    tdstZoneSet *hZdeCurrentActivation;              /* +0x24 */
    tdstZoneSet *hZdrCurrentActivation;              /* +0x28 */
    tdstZoneSet *hZdmCurrentActivation;              /* +0x2c */
    ubiU32 ulFBZddPriviligedZones;            /* +0x30 */
    ubiU32 ulFBZdePriviligedZones;            /* +0x34 */
    ubiU32 ulFBZdmPriviligedZones;            /* +0x38 */
    ubiU32 ulFBZdrPriviligedZones;            /* +0x3c */
    ubiU8 ucCollComputeFrequency;             /* +0x40 */
    ubiU8 ucCharacterPriority;                /* +0x41 */
    ubiU8 ucCollisionFlag;                    /* +0x42 C_ucNoCollision… */
    ubiU8 ucPad43;
    HIE_tdstSuperObject *a_hColliderActors[2]; /* +0x44 */
    MTH3D_tdstVector a_stColliderVectors[2];  /* +0x4c */
    MTH_tdxReal a_xColliderReals[2];          /* +0x64 */
    ubiU8 ucColliderType;                     /* +0x6c */
    ubiU8 ucColliderPriority;                 /* +0x6d */
    ubiU8 a2_ucUnused[2];                     /* +0x6e */
} tdstCollSet;
R3_CHECK_OFFSET(tdstCollSet, ucCollisionFlag, 0x42);
R3_CHECK_OFFSET(tdstCollSet, a_stColliderVectors, 0x4c);
R3_CHECK_OFFSET(tdstCollSet, ucColliderPriority, 0x6d);

#define C_lNbColliders 2

/* Bits de tdstCollSet.ucCollisionFlag : le personnage ne collisionne pas avec…
 * EN: Bits of tdstCollSet.ucCollisionFlag: the character does not collide with… */
#define C_ucNoCollisionWithMap 0x01
#define C_ucNoCollisionWithProjectile 0x02
#define C_ucNoCollisionWithSecondaryCharacter 0x04
#define C_ucNoCollisionWithMainCharacter 0x08
#define C_ucForceCollisionWhenNotMoving 0x10   /* (supposé, d'après fn_bGetCharacterForceCollisionWhenNotMoving)
                                                * EN: (assumed, from fn_bGetCharacterForceCollisionWhenNotMoving) */
#define C_ucNoCollisionWithOtherSectors 0x20
#define C_ucNoCollisionZdeWithProjectile 0x40

/* Types de zone (paramètre ucType, partagé avec PCS) | EN: Zone types (parameter ucType, shared with PCS) */
#define C_ucType_Zdd 0
#define C_ucType_Zdm 1
#define C_ucType_Zde 2
#define C_ucType_Zdr 3

/* Entrée d'une liste d'activation (12 octets) | EN: Entry of an activation list (12 bytes) */
typedef struct tdstCsaNode {
    struct tdstCsaNode *hNextBrother;         /* +0x00 */
    tdstZoneSet *hZoneSet;                    /* +0x04 zones actives dans cet état
                                               * EN: +0x04 active zones in this state */
    ubiU16 uwState;                           /* +0x08 numéro de l'état | EN: +0x08 state number */
} tdstCsaNode;

/* Liste d'activation (tdstCsaList) | EN: Activation list (tdstCsaList) */
typedef struct tdstCsaList {
    tdstCsaNode *hFirstElement;               /* +0x00 */
    tdstCsaNode *hLastElement;                /* +0x04 */
    ubiS32 lNumberOfElements;                 /* +0x08 */
} tdstCsaList;

#endif
