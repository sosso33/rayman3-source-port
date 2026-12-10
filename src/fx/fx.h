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
#include "../platform/r3_port.h"

/* ---- Herbe : objet C_GrassFx (vue ; src/ai_engine/menu.c n'en nomme que le premier champ) ---- */
typedef struct FX_tdstGrassFx {
    void *hElement;                           /* +0x00 GEO_tdstElementIndexedTriangles* */
    ubiS32 lLayersLeft;                       /* +0x04 couches restant à dessiner (4 au début du dessin) */
    GLI_tdstD3DMatrix stMatrix;               /* +0x08 matrice monde de l'objet (rétablie en fin de couche) */
    GLI_tdstD3DMatrix stLayerMatrix;          /* +0x48 matrice de la couche en cours (supposé) */
    ubiU32 ulLayer;                           /* +0x88 0 : couches empilées ; 1 : dernière passe (seuil 192, écriture en
                                                 profondeur coupée puis rétablie par C_GrassFx::NextLayer) */
    ubiU32 ulSavedZWrite;                     /* +0x8c D3DRS_ZWRITEENABLE avant les couches suivantes */
} FX_tdstGrassFx;
R3_CHECK_OFFSET(FX_tdstGrassFx, ulLayer, 0x88);

typedef struct FX_tdstGrassFxNode {
    FX_tdstGrassFx *hGrass;                   /* +0x00 */
    struct FX_tdstGrassFxNode *hNext;         /* +0x04 */
} FX_tdstGrassFxNode;

/* ---- Eau : objet C++ C_WaterFx (280 octets) ---- */
typedef struct FX_tdstWaterVector {
    MTH3D_tdstVector stV;
    MTH_tdxReal xW;                           /* 1.0 pour stMin et stMax (C_WaterFx::Init), non écrit ailleurs */
} FX_tdstWaterVector;

/* Sommet du premier flux de l'eau (position et couleur, 16 octets ; le second flux porte les UV, 8 octets) */
typedef struct FX_tdstWaterVertex {
    MTH_tdxReal xX, xY, xZ;                   /* +0x00 */
    ubiU32 ulColor;                           /* +0x0c couleur interpolée des sommets de l'objet (RLI) */
} FX_tdstWaterVertex;

typedef struct FX_tdstWaterFx {
    void *p_vHeightBlock0;                    /* +0x00 blocs HMU des deux grilles de hauteurs (non alignés) */
    void *p_vHeightBlock1;                    /* +0x04 */
    ubiS16 *a2_d_wHeights[2];                 /* +0x08 grilles alignées sur 8 octets, une hauteur par sommet ;
                                                 ulCurrentHeights choisit la nouvelle, l'autre est la précédente */
    FX_tdstWaterVector stMin;                 /* +0x10 boîte déplacée */
    FX_tdstWaterVector stMax;                 /* +0x20 */
    FX_tdstWaterVector stBaseMin;             /* +0x30 boîte d'origine */
    FX_tdstWaterVector stBaseMax;             /* +0x40 */
    MTH_tdxReal xCellSizeX;                   /* +0x50 largeur d'une case de la grille */
    MTH_tdxReal xCellSizeY;                   /* +0x54 */
    ubiU32 ulNbColumns;                       /* +0x58 sommets par ligne (cases + 1, au moins 3) */
    ubiU32 ulNbRows;                          /* +0x5c lignes de sommets (cases + 1, au moins 3) */
    ubiU32 ulNbCellsX;                        /* +0x60 cases en X (multiple de 16) */
    ubiU32 ulNbCellsY;                        /* +0x64 cases en Y */
    ubiU32 ulCurrentHeights;                  /* +0x68 grille de hauteurs courante (0 ou 1, alternée à chaque trame) */
    void *hMaterial;                          /* +0x6c matériau de l'élément (copié par Init) */
    void *hElement;                           /* +0x70 GEO_tdstElementIndexedTriangles* de l'eau */
    GEO_tdstGeometricObject *hGeoObj;         /* +0x74 objet géométrique qui le porte */
    void *p_vParam;                           /* +0x78 troisième paramètre de WaterFx_vAddObjectEIT : objet ISI
                                                 (couleurs précalculées des sommets) */
    ubiS32 lPerturbationMode;                 /* +0x7c non nul : gouttes tirées au hasard à chaque pas (pluie,
                                                 supposé) ; 0 à la construction */
    MTH_tdxReal xPerturbationForce;           /* +0x80 amplitude des gouttes ; 10 à la construction */
    GLI_tdstD3DMatrix stMatrix;               /* +0x84 matrice monde de l'eau (identité à la construction) */
    ubiU32 ulPlaced;                          /* +0xc4 boîte déplacée par la matrice monde (premier
                                                 C_WaterFx::Process) ; 0 à la construction */
    ubiU32 ulPendingPerturbation;             /* +0xc8 demande de mode de perturbation en attente (eau pas encore
                                                 placée) ; 0 à la construction */
    MTH3D_tdstVector stOffset;                /* +0xcc déplacement courant */
    MTH_tdxReal a2_xPendingPoint[2];          /* +0xd8 demande en attente : point (X, Y) */
    ubiU32 ulUnknowne0;
    MTH_tdxReal xPendingForce;                /* +0xe4 demande en attente : amplitude */
    ubiS32 lPendingMode;                      /* +0xe8 demande en attente : mode */
    ubiU32 ulNbVertices;                      /* +0xec colonnes × lignes */
    ubiU32 ulNbPrimitives;                    /* +0xf0 triangles de la bande */
    ubiU32 ulNbIndices;                       /* +0xf4 index écrits dans la bande */
    IDirect3DVertexBuffer8 *p_stVertexBuffer; /* +0xf8 positions et couleurs (FX_tdstWaterVertex) */
    IDirect3DVertexBuffer8 *p_stUVBuffer;     /* +0xfc coordonnées de texture */
    IDirect3DIndexBuffer8 *p_stIndexBuffer;   /* +0x100 bande de triangles (index 16 bits) */
    ubiU8 *p_ucLockedVertices;                /* +0x104 sommets verrouillés par Init */
    MTH_tdxReal *p_xLockedUVs;                /* +0x108 prochain couple (U, V) à écrire du second flux verrouillé
                                                 (C_WaterFx::Process) ; NULL à la construction */
    MTH_tdxReal xTimeStep;                    /* +0x10c 1/30 à la construction : intervalle entre deux pas (ms ?) */
    MTH_tdxReal xNextTime;                    /* +0x110 heure du moteur du prochain pas ; 0 à la construction */
    MTH_tdxReal xUnknown114;                  /* +0x114 */
} FX_tdstWaterFx;                             /* objet C++ C_WaterFx (280 octets) */
R3_CHECK_OFFSET(FX_tdstWaterFx, xCellSizeX, 0x50);
R3_CHECK_OFFSET(FX_tdstWaterFx, hElement, 0x70);
R3_CHECK_OFFSET(FX_tdstWaterFx, stMatrix, 0x84);
R3_CHECK_OFFSET(FX_tdstWaterFx, stOffset, 0xcc);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(FX_tdstWaterFx, ulNbVertices, 0xec);
R3_CHECK_OFFSET(FX_tdstWaterFx, p_stVertexBuffer, 0xf8);
R3_CHECK_OFFSET(FX_tdstWaterFx, lPendingMode, 0xe8);
R3_CHECK_OFFSET(FX_tdstWaterFx, xTimeStep, 0x10c);
_Static_assert(sizeof(FX_tdstWaterFx) == 0x118, "C_WaterFx");
#endif
#ifndef R3_NATIVE
#define FX_C_ulWaterFxSize 280
#else
#define FX_C_ulWaterFxSize sizeof(FX_tdstWaterFx)   /* natif : taille native (pointeurs de 8 octets) */
#endif

/* ---- Feu : objet C++ C_FireFx (44 octets ; base C_BaseFx : élément puis table des méthodes virtuelles) ---- */
#define FX_C_ulFireFxNbParticles 30
#define FX_C_ulFireFxParticleSize 48          /* octets d'une particule de feu */
typedef struct FX_tdstFireFx {
    void *hElement;                           /* +0x00 GEO_tdstElementIndexedTriangles* (C_BaseFx) */
    void *p_vVtbl;                            /* +0x04 table des méthodes virtuelles (CodeWarrior) */
    MTH_tdxReal a4_xPosition[4];              /* +0x08 position du feu (W = 1) */
    ubiU32 ulUnknown18;
    void *d_vParticles;                       /* +0x1c 30 particules de 48 octets */
    ubiU32 ulNbParticles;                     /* +0x20 */
    ubiU32 ulUnknown24;                       /* +0x24 mis à 1 à la création */
    MTH_tdxReal xLastTime;                    /* +0x28 heure du moteur à la création (supposé) */
} FX_tdstFireFx;
R3_CHECK_OFFSET(FX_tdstFireFx, d_vParticles, 0x1c);
R3_CHECK_OFFSET(FX_tdstFireFx, xLastTime, 0x28);

/* Particule de feu (48 octets) */
typedef struct FX_tdstFireParticle {
    MTH_tdxReal a4_xPosition[4];              /* +0x00 position (W recopié du feu) */
    MTH_tdxReal a4_xSpeed[4];                 /* +0x10 vitesse (W nul) */
    MTH_tdxReal xAlpha;                       /* +0x20 opacité globale du sprite (0..100, supposé) */
    MTH_tdxReal xFadeRate;                    /* +0x24 baisse de l'opacité par seconde (50 à 100 au départ) */
    MTH_tdxReal xSize;                        /* +0x28 taille du sprite */
    ubiU32 ulUnknown2c;
} FX_tdstFireParticle;
_Static_assert(sizeof(FX_tdstFireParticle) == FX_C_ulFireFxParticleSize, "FX_tdstFireParticle");

/* Tirages des particules de feu (C_FireFx::Process et première apparition, src/fx/fx_v12.c) */
#define FX_C_xRandMax 32767.0f
#define FX_C_xFireSpeedXYMin -2.0f
#define FX_C_xFireSpeedXYRange 4.0f
#define FX_C_xFireSpeedZMin 4.30000019f
#define FX_C_xFireSpeedZRange 2.89999962f
#define FX_C_xFireSpreadMin -0.200000003f
#define FX_C_xFireSpreadRange 0.400000006f
#define FX_C_xFireAlphaMin 50.0f
#define FX_C_xFireAlphaRange 30.0f
#define FX_C_xFireFadeMin 50.0f
#define FX_C_xFireFadeRange 50.0f
#define FX_C_xFireSizeMin 0.600000024f
#define FX_C_xFireSizeRange 0.25f

/* Réel tiré au hasard : xMin + xRange × rand() / 32767 */
static inline MTH_tdxReal FX_fn_xRandom(MTH_tdxReal xMin, MTH_tdxReal xRange)
{
    return xMin + xRange * (MTH_tdxReal)rand() / FX_C_xRandMax;
}

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature. */
static inline ubiU32 FX_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Liste d'effets C_FxList : maillons { effet, suivant } (premier champ de chaque effet : son élément) */
typedef struct FX_tdstFxNode {
    void *hFx;                                /* +0x00 C_BaseFx* */
    struct FX_tdstFxNode *hNext;              /* +0x04 */
} FX_tdstFxNode;
typedef struct FX_tdstFxList {
    FX_tdstFxNode *hFirst;                    /* +0x00 */
} FX_tdstFxList;

/* Base des effets C++ (C_BaseFx) : élément, puis table des méthodes virtuelles (CodeWarrior : deux mots d'en-tête,
 * puis le destructeur ; drapeau > 0 : libérer l'objet) */
typedef struct FX_tdstBaseFxVtbl {
    void *a2_p_vHeader[2];
    void (*p_fnDestructor)(void *p_vThis, ubiS16 wFlags);  /* +0x08 */
} FX_tdstBaseFxVtbl;
typedef struct FX_tdstBaseFx {
    void *hElement;                           /* +0x00 */
    FX_tdstBaseFxVtbl *p_stVtbl;              /* +0x04 */
} FX_tdstBaseFx;

#define FX_C_wDtorDelete 1                    /* drapeau du destructeur CodeWarrior : libérer l'objet */

/* Méthodes C++ du jeu écrites en C (vague 12) : nom lisible, this en premier paramètre (nom décoré en commentaire
 * de la définition, src/fx/fx_v12.c) */
FX_tdstBaseFx *FX_FxList_p_stSearchElement(FX_tdstFxList *p_stThis, void *p_vElement);
void FX_FxList_vAddElement(FX_tdstFxList *p_stThis, void *p_vFx);
void FX_FxList_vDeleteAll(FX_tdstFxList *p_stThis);
FX_tdstWaterFx *FX_WaterFx_p_stConstruct(FX_tdstWaterFx *p_stThis);
FX_tdstWaterFx *FX_WaterFx_p_stDestroy(FX_tdstWaterFx *p_stThis, ubiS16 wFlags);
void FX_WaterFx_vInit(FX_tdstWaterFx *p_stThis);
FX_tdstWaterFx *FX_fn_p_stFindWaterByElement(void *p_vKey);
/* vague 13 (src/fx/fx_v13.c) */
struct ISI_tdstColor;
void FX_WaterFx_vProcess(FX_tdstWaterFx *p_stThis, GLI_tdstD3DMatrix *p_stMatrix);
ubiS32 FX_WaterFx_bSetPerturbationMode(FX_tdstWaterFx *p_stThis, float *p_xPoint, ubiS32 lMode, float xForce);
void FX_WaterFx_vPerturb(FX_tdstWaterFx *p_stThis, float *p_xPoint, float xForce);
void FX_WaterFx_vPerturbFromCharacterPosition(FX_tdstWaterFx *p_stThis, float *p_xPoint, float xForce); /* vague 14 */
ubiU32 FX_WaterFx_ulGetInterpolatedColor(FX_tdstWaterFx *p_stThis, float *p_xPoint, MTH3D_tdstVector *d_stPoints,
                                         struct ISI_tdstColor *d_stColors, ubiU32 ulNbPoints);
void FX_FireFx_vProcess(FX_tdstFireFx *p_stThis, float xDeltaTime);
ubiS32 FX_GrassFx_bNextLayer(FX_tdstGrassFx *p_stThis);   /* src/fx/fx.c : objet d'eau de l'élément, ou NULL */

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
    ubiU32 ulUnknown0c;
    MTH_tdxReal a4_xColor[4];                 /* +0x10 couleur R, V, B et opacité (0..1 ; J_Draw…SpriteGenList) */
    ubiU8 ucState;                            /* +0x20 J_C_ucSprite… */
    ubiU8 ucFirst;                            /* +0x21 premier sprite d'une face (supposé ; non nul : axes des sprites
                                                 3D recalculés, J_Draw3DSpriteGenList…) */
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
