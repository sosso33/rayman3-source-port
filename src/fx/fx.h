/*
 * fx.h — effets de surface sans préfixe de module : eau (WaterFx), feu (FireFx), herbe (GrassFx), et particules
 * semées sur les faces (J_…). Les objets d'effet sont des classes C++ (C_GrassFx…) ; seuls les champs utilisés par
 * les fonctions recompilées sont nommés. Globales : src/fx/globals.tsv.
 */
#ifndef R3_FX_H
#define R3_FX_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../geo/geo.h"
#include "../gli/gli.h"

/* ---- Herbe : objet C_GrassFx (vue ; src/ai_engine/menu.c n'en nomme que le premier champ) ---- */
typedef struct FX_tdstGrassFx {
    void *hElement;                           /* +0x00 GEO_tdstElementIndexedTriangles* */
    ubiU32 ulUnknown04;                       /* +0x04 mis à 4 au début du dessin */
    GLI_tdstD3DMatrix stMatrix;               /* +0x08 matrice monde de l'objet (rétablie en fin de couche) */
    GLI_tdstD3DMatrix stLayerMatrix;          /* +0x48 matrice de la couche en cours (supposé) */
    ubiU32 ulLayer;                           /* +0x88 couche en cours (0 : première) */
    ubiU32 ulSavedZWrite;                     /* +0x8c D3DRS_ZWRITEENABLE avant les couches suivantes */
} FX_tdstGrassFx;
R3_CHECK_OFFSET(FX_tdstGrassFx, ulLayer, 0x88);

typedef struct FX_tdstGrassFxNode {
    FX_tdstGrassFx *hGrass;                   /* +0x00 */
    struct FX_tdstGrassFxNode *hNext;         /* +0x04 */
} FX_tdstGrassFxNode;

/* ---- Eau : objet d'eau (vue) ---- */
typedef struct FX_tdstWaterVector {
    MTH3D_tdstVector stV;
    ubiU32 ulPad;
} FX_tdstWaterVector;

typedef struct FX_tdstWaterFx {
    ubiU8 aUnknown00[0x10];
    FX_tdstWaterVector stMin;                 /* +0x10 boîte déplacée */
    FX_tdstWaterVector stMax;                 /* +0x20 */
    FX_tdstWaterVector stBaseMin;             /* +0x30 boîte d'origine */
    FX_tdstWaterVector stBaseMax;             /* +0x40 */
    ubiU8 aUnknown50[0x70 - 0x50];
    void *hElement;                           /* +0x70 GEO_tdstElementIndexedTriangles* de l'eau */
    GEO_tdstGeometricObject *hGeoObj;         /* +0x74 objet géométrique qui le porte */
    void *p_vParam;                           /* +0x78 troisième paramètre de WaterFx_vAddObjectEIT */
    ubiU8 aUnknown7c[0xcc - 0x7c];
    MTH3D_tdstVector stOffset;                /* +0xcc déplacement courant */
    ubiU8 aUnknownd8[0x118 - 0xd8];
} FX_tdstWaterFx;                             /* objet C++ C_WaterFx (280 octets) */
R3_CHECK_OFFSET(FX_tdstWaterFx, hElement, 0x70);
R3_CHECK_OFFSET(FX_tdstWaterFx, stOffset, 0xcc);
#define FX_C_ulWaterFxSize 280

/* ---- Feu : objet C++ C_FireFx (44 octets ; base C_BaseFx : élément puis table des méthodes virtuelles) ---- */
#define FX_C_ulFireFxNbParticles 30
#define FX_C_ulFireFxParticleSize 48          /* octets d'une particule de feu */
typedef struct FX_tdstFireFx {
    void *hElement;                           /* +0x00 GEO_tdstElementIndexedTriangles* (C_BaseFx) */
    void *p_vVtbl;                            /* +0x04 table des méthodes virtuelles (CodeWarrior) */
    ubiU8 aUnknown08[0x1c - 0x08];
    void *d_vParticles;                       /* +0x1c 30 particules de 48 octets */
    ubiU32 ulNbParticles;                     /* +0x20 */
    ubiU32 ulUnknown24;                       /* +0x24 mis à 1 à la création */
    MTH_tdxReal xLastTime;                    /* +0x28 heure du moteur à la création (supposé) */
} FX_tdstFireFx;
R3_CHECK_OFFSET(FX_tdstFireFx, d_vParticles, 0x1c);
R3_CHECK_OFFSET(FX_tdstFireFx, xLastTime, 0x28);

/* Liste d'effets C_FxList : maillons { effet, suivant } (premier champ de chaque effet : son élément) */
typedef struct FX_tdstFxNode {
    void *hFx;                                /* +0x00 C_BaseFx* */
    struct FX_tdstFxNode *hNext;              /* +0x04 */
} FX_tdstFxNode;
typedef struct FX_tdstFxList {
    FX_tdstFxNode *hFirst;                    /* +0x00 */
} FX_tdstFxList;

/* Méthodes C++ appelées (non recompilées : noms décorés) */
void *SearchElement__8C_FxListFPv(FX_tdstFxList *p_stThis, void *p_vElement);
void vAddElement__8C_FxListFP8C_BaseFx(FX_tdstFxList *p_stThis, void *p_vFx);
void DeleteAll__8C_FxListFv(FX_tdstFxList *p_stThis);
FX_tdstWaterFx *__ct__9C_WaterFxFv(FX_tdstWaterFx *p_stThis);
void __dt__9C_WaterFxFv(FX_tdstWaterFx *p_stThis, ubiS16 wDtorFlags);
void Init__9C_WaterFxFv(FX_tdstWaterFx *p_stThis);

typedef struct FX_tdstWaterFxNode {
    FX_tdstWaterFx *hWater;                   /* +0x00 */
    struct FX_tdstWaterFxNode *hNext;         /* +0x04 */
} FX_tdstWaterFxNode;

/* ---- Particules sur les faces ---- */

/* Sprite de particule (52 octets) */
#define J_C_ucSpriteAlive 1
#define J_C_ucSpriteRedundant 2
typedef struct J_ParticleSprite_ {
    MTH3D_tdstVector stPosition;              /* +0x00 */
    ubiU8 aUnknown0c[0x20 - 0x0c];
    ubiU8 ucState;                            /* +0x20 J_C_ucSprite… */
    ubiU8 ucFirst;                            /* +0x21 premier sprite d'une face (supposé) */
    ubiU8 aPad22[2];
    MTH3D_tdstVector stNormal;                /* +0x24 normale de la face */
    ubiU32 ulUnknown30;
} J_ParticleSprite_;
typedef J_ParticleSprite_ J_ParticleSprite;
_Static_assert(sizeof(J_ParticleSprite) == 52, "J_ParticleSprite");

/* Face (trois sommets, trois attributs, et une clé/valeur par sommet) */
typedef struct J_tdstFaceKey {
    MTH_tdxReal xKey;                         /* coordonnée le long de laquelle on interpole */
    MTH_tdxReal xValue;
} J_tdstFaceKey;

typedef struct J_ParticleFace_ {
    MTH_tdxReal a3_a4_xPoint[3][4];           /* +0x00 */
    MTH_tdxReal a3_a4_xAttrib[3][4];          /* +0x30 */
    J_tdstFaceKey a3_stKey[3];                /* +0x60 */
} J_ParticleFace_;
typedef J_ParticleFace_ J_ParticleFace;

/* Point interpolé sur une arête (40 octets) */
typedef struct J_InterpolPoint_ {
    MTH_tdxReal a4_xPoint[4];                 /* +0x00 */
    MTH_tdxReal a4_xAttrib[4];                /* +0x10 */
    MTH_tdxReal xKey;                         /* +0x20 */
    MTH_tdxReal xValue;                       /* +0x24 */
} J_InterpolPoint_;
typedef J_InterpolPoint_ J_InterpolPoint;

#endif
