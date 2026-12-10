/*
 * ago.h — modules AGO, AGO2 et AGO3 (effets graphiques : particules, triangles, icônes, jauges, images 2D,
 * et l'allocateur de blocs à poignées d'AGO2).
 * Pas de template pour ces structures : dispositions déduites des accès du code ; seuls les champs lus ou écrits
 * par les fonctions recompilées sont nommés. Globales : src/ago/globals.tsv.
 */
#ifndef R3_AGO_H
#define R3_AGO_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../mat/mat.h"
#include "../hie/hie.h"
#include "../gld/gld.h"
#include "../gam/gam_engine_struct.h"

typedef struct GLI_tdstMaterial_ AGO_tdstMaterial_;    /* GLI_tdstMaterial (src/gli/gli.h), opaque ici */

/* ======================================================================================================
 * AGO : particules « classiques » (tableau fixe de 800 éléments de 132 octets)
 * ====================================================================================================== */

#define AGO_C_ulMaxParts 800
#define AGO_C_ulMaxLimitedParts 35            /* plafond des particules marquées AGO_C_ulFlagLimited (AGO_vCreatePart) */

/* Champ ulFlags : l'octet de poids faible est le type de la particule */
#define AGO_M_ulType(ulFlags) ((ulFlags) & 0xFF)
#define AGO_C_ulFlagLimited 0x00080000u       /* particule comptée dans AGO_g_lNbLimitedParts */
#define AGO_C_ulFlagDead 0x01000000u          /* particule à détruire (AGO_vDestroyAllParts la retire) */
#define AGO_C_ulFlagsFree 0x60000000u         /* valeur exacte de ulFlags cherchée par AGO_ulGetElderOne (supposé :
                                               * emplacement libre) */
#define AGO_C_ulTypeDemoUnwanted 17           /* type retiré par AGO_vClearUnwanted110AGOsForDemos */
#define AGO_C_ulTypeNeverRecycled1 20         /* types jamais choisis par AGO_ulGetElderOne */
#define AGO_C_ulTypeNeverRecycled2 22

typedef struct AGO_tdstPart {
    ubiU32 ulFlags;                           /* +0x00 type (octet bas) et drapeaux AGO_C_ulFlag… */
    union {
        ubiU32 ulUnknown04;                   /* +0x04 entier converti en réel par AGO_vProcessAllParts */
        MTH_tdxReal xUnknown04;               /* réel pour le type 12 (vitesse de rotation, AGO_vProcessPart) */
    };
    MTH_tdxReal xBirthTime;                   /* +0x08 instant de création (la plus petite = la plus ancienne) */
    MTH3D_tdstVector stPosition;              /* +0x0c */
    ubiU32 ulUnknown18;                       /* +0x18 */
    MTH3D_tdstVector stInitialPosition;       /* +0x1c */
    ubiU32 ulUnknown28;                       /* +0x28 */
    MTH3D_tdstVector stSpeed;                 /* +0x2c */
    ubiU32 ulUnknown38;                       /* +0x38 */
    union {
        struct {
            MTH_tdxReal xParam3c;             /* +0x3c paramètres propres au type (CreateType…AGO) */
            MTH_tdxReal xParam40;             /* +0x40 */
            MTH_tdxReal xParam44;             /* +0x44 */
        };
        MTH3D_tdstVector stParam3c;           /* +0x3c vu comme un vecteur (axes des types 0x2…/0x9…, AGO_vCreatePart) */
    };
    ubiU32 ulUnknown48;                       /* +0x48 */
    void *p_vMaterial4c;                      /* +0x4c reçoit AGO_g_p_vCustomIconMaterial (non relu dans src/) */
    MTH_tdxReal xSize1;                       /* +0x50 */
    MTH_tdxReal xSize2;                       /* +0x54 */
    MTH_tdxReal xParam58;                     /* +0x58 */
    MTH_tdxReal xParam5c;                     /* +0x5c paramètres propres au type (CreateType…AGO) */
    MTH_tdxReal xParam60;                     /* +0x60 */
    MTH_tdxReal xFadeSpeed;                   /* +0x64 vitesse d'extinction (supposé) */
    MTH_tdxReal xUnknown68;                   /* +0x68 */
    AGO_tdstMaterial_ *p_stMaterial;          /* +0x6c */
    MTH_tdxReal xParam70;                     /* +0x70 */
    ubiU32 ulTimeStamp;                       /* +0x74 alpha 0xF000 : tuée quand il diffère de AGO_g_ulTimerPrevious */
    ubiU32 ulDisplayGroup;                    /* +0x78 particules affichées ensemble (AGO_vReDisplayAllParts) */
    ubiU32 bDisplayed;                        /* +0x7c */
    ubiU32 ulUnknown80;                       /* +0x80 */
} AGO_tdstPart;
R3_CHECK_OFFSET(AGO_tdstPart, ulDisplayGroup, 0x78);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO_tdstPart) == 132, "AGO_tdstPart");
#endif

/* Triangles du monde (200 au plus, 80 octets, en données+0x22008 ; date courante en données+0x22000) : le plus ancien
 * est remplacé quand le tableau est plein. AGO_vCreateTriangle (0xb110) n'est pas recompilée : 12 mots d'arguments,
 * que le banc ne sait pas passer ; son 7e réel passe par __cvt_fp2unsigned (sub_28FD20). */
#define AGO_C_ulMaxTriangles 200
#define AGO_C_ulTriangleFlagCopied 2          /* seul bit de ulFlags repris des drapeaux de création */

typedef struct AGO_tdstTriangle {
    MTH3D_tdstVector a_stPoints[3];           /* +0x00 */
    MTH_tdxReal a_xParams[6];                 /* +0x24 six réels de AGO_vCreateTriangle (couleurs ? supposé) */
    void *p_vMaterial;                        /* +0x3c */
    ubiU32 ulParam7;                          /* +0x40 septième réel converti en entier non signé */
    ubiU32 ulFlags;                           /* +0x44 */
    MTH_tdxReal xAlpha;                       /* +0x48 255 à la création */
    ubiU32 ulTimeStamp;                       /* +0x4c copie de AGO_g_ulTriangleTimeStamp à la création */
} AGO_tdstTriangle;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO_tdstTriangle) == 80, "AGO_tdstTriangle");
#endif

/* Traces de pas (100 au plus, 56 octets, en données+0x20018) : quand le tableau est plein, la plus effacée
 * (xAlpha le plus petit) est remplacée. */
#define AGO_C_ulMaxFootSteps 100

typedef struct AGO_tdstFootStep {
    MTH4D_tdstVector stPosition;              /* +0x00 (W = 1) */
    MTH4D_tdstVector stNormal;                /* +0x10 normale du sol (W = 0), puis axe orienté (supposé) */
    MTH4D_tdstVector stSide;                  /* +0x20 normale ^ direction (W = 1) */
    void *p_vMaterial;                        /* +0x30 (supposé) */
    MTH_tdxReal xAlpha;                       /* +0x34 1 à la création (supposé : opacité décroissante) */
} AGO_tdstFootStep;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO_tdstFootStep) == 56, "AGO_tdstFootStep");
#endif

/* ======================================================================================================
 * AGO : éléments 2D (images copiées dans le tampon arrière, icônes, jauges)
 * Coordonnées en pourcentage de la fenêtre de rendu (0..100). Champ uc…Viewport : numéro de fenêtre - 1, ou
 * 255 quand l'appelant passe 0.
 * ====================================================================================================== */

#define AGO_C_ulNbBitmaps 20
#define AGO_C_ulNbIcons 200
#define AGO_C_ulNbGauges 40
#define AGO_C_ucAllViewports 255
#define AGO_C_xPercentScale 100.0f
#define AGO_C_xIconDefaultUV 1.0f             /* coordonnée de texture par défaut (et 3e réel par défaut) */

typedef struct AGO_tdstBitmap {
    MTH_tdxReal xX;                           /* +0x00 */
    MTH_tdxReal xY;                           /* +0x04 */
    MTH_tdxReal xWidth;                       /* +0x08 */
    MTH_tdxReal xHeight;                      /* +0x0c */
    ubiU32 ulParam1;                          /* +0x10 transmis au blit (supposé : position dans la surface) */
    ubiU32 ulParam2;                          /* +0x14 */
    void *p_vSurface;                         /* +0x18 surface de blit (libérée par GLI_fn_vFreeSurfaceForBlit) */
    ubiU8 ucViewport;                         /* +0x1c */
} AGO_tdstBitmap;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO_tdstBitmap) == 32, "AGO_tdstBitmap");
#endif

typedef struct AGO_tdstIcon {
    MTH_tdxReal xX1;                          /* +0x00 */
    MTH_tdxReal xY1;                          /* +0x04 */
    MTH_tdxReal xX2;                          /* +0x08 */
    MTH_tdxReal xY2;                          /* +0x0c */
    MTH_tdxReal xZ;                           /* +0x10 3e réel de la première position (1 s'il est nul) */
    AGO_tdstMaterial_ *p_stMaterial;          /* +0x14 */
    ubiS32 lAlpha;                            /* +0x18 0 : icône éteinte */
    ubiU8 ucViewport;                         /* +0x1c */
    ubiU8 a_ucPad1d[3];
    MTH_tdxReal xU1;                          /* +0x20 */
    MTH_tdxReal xV1;                          /* +0x24 */
    MTH_tdxReal xU2;                          /* +0x28 */
    MTH_tdxReal xV2;                          /* +0x2c */
} AGO_tdstIcon;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO_tdstIcon) == 48, "AGO_tdstIcon");
#endif

typedef struct AGO_tdstGauge {
    MTH_tdxReal xX1;                          /* +0x00 */
    MTH_tdxReal xY1;                          /* +0x04 */
    MTH_tdxReal xX2;                          /* +0x08 */
    MTH_tdxReal xY2;                          /* +0x0c */
    AGO_tdstMaterial_ *p_stEmptyMaterial;     /* +0x10 partie vide (supposé) */
    AGO_tdstMaterial_ *p_stFullMaterial;      /* +0x14 partie pleine (supposé) */
    MTH_tdxReal xPercent;                     /* +0x18 remplissage, 0..100 */
    ubiS32 lAlpha;                            /* +0x1c 0 : jauge éteinte */
    ubiU8 ucViewport;                         /* +0x20 */
} AGO_tdstGauge;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO_tdstGauge) == 36, "AGO_tdstGauge");
#endif



/* ======================================================================================================
 * AGO2 : particules à fonctions de rappel (208 octets)
 * ====================================================================================================== */

#define AGO2_C_ulFlagDead 1u                  /* particule à détruire (AGO2_vDestroyAllParts) */

typedef struct AGO2_Part_ {
    ubiU32 ulFlags;                           /* +0x00 */
    ubiU32 ulType;                            /* +0x04 */
    ubiU32 ulChannel;                         /* +0x08 */
    AGO_tdstMaterial_ *p_stMaterial;          /* +0x0c */
    void *p_vMaterial2;                       /* +0x10 second matériau (abeilles, supposé) */
    void *a_p_vCallbacks[4];                  /* +0x14 fonctions de rappel (vecteurs CFM : affichage, traitement…) */
    HIE_tdstSuperObject *hSuperObject;        /* +0x24 objet donné à AGO2_vCreatePart (NULL : aucun) */
    ubiU32 ulSpriteFlags;                     /* +0x28 heure de création (GLI_g_xCurrentTime en entier non signé,
                                                 AGO2_vCreatePart), aussi transmise à GLI_vDrawWorldSprite */
    ubiU32 bDisplayed;                        /* +0x2c */
    MTH_tdxReal xZValue;                      /* +0x30 */
    ubiU32 ulUnknown34;                       /* +0x34 */
    MTH3D_tdstVector stPosition;              /* +0x38 */
    ubiU32 ulUnknown44;                       /* +0x44 */
    MTH3D_tdstVector stEnd;                   /* +0x48 autre extrémité (éclair) */
    ubiU32 ulUnknown54;                       /* +0x54 */
    MTH_tdxReal xAlpha;                       /* +0x58 */
    MTH_tdxReal xFadeSpeed;                   /* +0x5c vitesse d'extinction (feu, flot ; supposé) */
    MTH_tdxReal xSizeX;                       /* +0x60 */
    MTH_tdxReal xSizeY;                       /* +0x64 */
    MTH_tdxReal xShrinkSpeed;                 /* +0x68 vitesse de rétrécissement (AGO2_ShrinkNormal, …) */
    MTH_tdxReal xLowerZLimit;                 /* +0x6c sous cette hauteur, une goutte de pluie est relancée */
    ubiU32 ulMemHandle;                       /* +0x70 poignée AGO2_MEM des particules du groupe (0 : aucune) */
    ubiS32 lNbParticles;                      /* +0x74 nombre de particules du groupe (supposé) */
    ubiU8 aUnknown78[0x90 - 0x78];            /* +0x78 */
    MTH_tdxReal xScale;                       /* +0x90 taille des éclats de glace, rayon du cylindre (supposé) */
    MTH_tdxReal xScale2;                      /* +0x94 hauteur du cylindre (supposé) */
    ubiU8 aUnknown98[0xc0 - 0x98];            /* +0x98 */
    MTH_tdxReal xWallId;                      /* +0xc0 identifiant du mur de feu (AGO2_CreateFireWall) */
    ubiU8 aUnknownC4[0xc];                    /* +0xc4 */
} AGO2_Part_;
typedef AGO2_Part_ AGO2_tdstPart;
R3_CHECK_OFFSET(AGO2_Part_, stEnd, 0x48);
R3_CHECK_OFFSET(AGO2_Part_, xScale, 0x90);
R3_CHECK_OFFSET(AGO2_Part_, ulMemHandle, 0x70);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO2_Part_) == 208, "AGO2_Part_");
#endif

/* ======================================================================================================
 * AGO2_MEM : allocateur de blocs à poignées, dans un tas fixe de 1 Mo compactable.
 *  - un bloc commence par un en-tête de 16 octets (poignée, taille) ; le pointeur rendu est bloc + 16 ;
 *  - la taille d'un bloc est (taille demandée + 31) & ~15 (en-tête compris) ;
 *  - AGO2_g_a_stMemBlocks : un descripteur par bloc alloué (5 000 au plus), retrouvé par sa poignée ;
 *  - AGO2_g_a_stFreeZones : zones libres du tas ; après AGO2_MEM_Shrink, une seule zone (ou aucune si le tas
 *    est plein) ;
 *  - AGO2_MEM_Shrink compacte : les blocs sont recopiés vers le bas du tas par adresse croissante.
 * Structures en mémoire seulement (pas lues dans les fichiers). En natif 64 bits, le tas est aligné sur 16 (voir
 * ago2.c) : les données des blocs (bloc + 16) le restent.
 * ====================================================================================================== */

#define AGO2_C_ulMemHeapSize 0x100000u
#define AGO2_C_ulMaxMemBlocks 5000
#define AGO2_C_ulMemBlockHeaderSize 16

typedef struct AGO2_tdstMemBlock {
    ubiU32 ulHandle;                          /* +0x00 */
    ubiU32 ulSize;                            /* +0x04 taille du bloc, en-tête compris (multiple de 16) */
    ubiU8 *p_ucBlock;                         /* +0x08 début du bloc (en-tête) dans le tas */
    ubiU32 bPlaced;                           /* +0x0c déjà recopié à sa place pendant le compactage */
} AGO2_tdstMemBlock;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO2_tdstMemBlock) == 16, "AGO2_tdstMemBlock");
#endif

typedef struct AGO2_tdstFreeZone {
    ubiU8 *p_ucStart;                         /* +0x00 */
    ubiU8 *p_ucEnd;                           /* +0x04 */
    ubiU32 ulSize;                            /* +0x08 */
} AGO2_tdstFreeZone;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO2_tdstFreeZone) == 12, "AGO2_tdstFreeZone");
#endif

/* ======================================================================================================
 * AGO3 : effets objets (classes C++), repérés par une poignée AGO2_MEM
 * ====================================================================================================== */

#define AGO3_C_ulMaxParts 2048

typedef struct AGO3_tdstDigitalScoreSlot {
    ubiU32 ulHandle0;                         /* +0x00 poignée du compteur créé par AGO3_vAddPart (type 28) */
    ubiU32 ulHandle;                          /* +0x04 poignée AGO2_MEM de l'AGO3_DigitalScoreDisplay du type 29, la
                                                 seule affichée par AGO3_DisplayDigitalScore (0 : aucun) */
} AGO3_tdstDigitalScoreSlot;

/* Vecteur à quatre composantes des créateurs AGO2 (AGO_V4D) */
typedef struct AGO_V4D_ {
    MTH_tdxReal xX, xY, xZ, xW;
} AGO_V4D_;
typedef AGO_V4D_ AGO_V4D;

/* Créateur d'un type AGO2 (paramètres d'après le nom décoré ; rend 1 si la particule est créée) */
#define AGO2_M_CREATE_PARAMS                                                                                         \
    ubiU32 ulType, AGO2_Part_ *p_stPart, AGO_V4D *p_stV1, AGO_V4D *p_stV2, AGO_V4D *p_stV3, AGO_V4D *p_stV4,         \
        AGO_V4D *p_stV5, AGO_V4D *p_stV6, void *p_vParam1, void *p_vParam2, MTH_tdxReal xParam1, MTH_tdxReal xParam2, \
        MTH_tdxReal xParam3, MTH_tdxReal xParam4, HIE_tdstSuperObject *hSO, ubiU32 ulParam

/* Fonctions d'un type AGO2 (28 octets ; table remplie par AGO2_vFirstInitAndRegisterAGO2Types) */
#define AGO2_C_ulNbTypes 50
typedef ubiU32 (*AGO2_tdfnCreate)(AGO2_M_CREATE_PARAMS);
typedef void (*AGO2_tdfnPartFunction)(AGO2_Part_ *p_stPart);
typedef void (*AGO2_tdfnViewportFunction)(GLD_tdstViewportAttributes *p_stVpt);
typedef struct AGO2_tdstTypeDesc {
    AGO2_tdfnCreate p_fnCreate;                                    /* +0x00 création */
    AGO2_tdfnViewportFunction p_fnBeginDisplay;                    /* +0x04 avant les particules du type */
    AGO2_tdfnPartFunction p_fnDisplay;                             /* +0x08 */
    AGO2_tdfnViewportFunction p_fnEndDisplay;                      /* +0x0c après les particules du type */
    AGO2_tdfnPartFunction p_fnProcess;                             /* +0x10 */
    AGO2_tdfnPartFunction p_fnFade;                                /* +0x14 extinction */
    AGO2_tdfnPartFunction p_fnShrink;                              /* +0x18 rétrécissement */
} AGO2_tdstTypeDesc;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO2_tdstTypeDesc) == 28, "AGO2_tdstTypeDesc");
#endif

/* Objet AGO3 (classe C++ AGO3_Part et dérivées ; champs de la base posés par AGO3_vAddPart, type 1) */
typedef struct AGO3_tdstObject AGO3_tdstObject;
typedef struct AGO3_tdstVTable {
    void *a_p_vHeader[2];                                          /* +0x00 */
    void (*p_fnDestroy)(AGO3_tdstObject *p_stThis);                /* +0x08 DesInit (d'après les tables des classes) */
    ubiU32 (*p_fnKill)(AGO3_tdstObject *p_stThis);                 /* +0x0c rend non nul si l'objet accepte de mourir */
    void (*p_fnProcess)(AGO3_tdstObject *p_stThis);                /* +0x10 */
    void (*p_fnDisplay)(AGO3_tdstObject *p_stThis, GLD_tdstViewportAttributes *p_stVpt); /* +0x14 */
} AGO3_tdstVTable;
struct AGO3_tdstObject {
    MTH_tdxReal xBirthTime;                   /* +0x00 GLI_g_xCurrentTime à la création (supposé) */
    MTH3D_tdstVector stPosition;              /* +0x04 */
    MTH_tdxReal xUnknown10;                   /* +0x10 1 à la création */
    AGO_tdstMaterial_ *p_stMaterial;          /* +0x14 */
    ubiU8 bDead;                              /* +0x18 à détruire par AGO3_vBurryDiedParts */
    ubiU8 aUnknown19[3];
    AGO3_tdstVTable *p_stVTable;              /* +0x1c */
};

/* ---- fonctions recompilées ---- */
void AGO_vDestroyAllParts(void);
void AGO_vClearUnwanted110AGOsForDemos(void);
ubiU32 AGO_ulGetElderOne(void);
void *AGO2_MEM_GetPointerFromHandle(ubiU32 ulHandle);

/* ---- fonctions d'autres modules pas encore recompilées ---- */
void GLI_vSetGlobalAlpha(float xAlpha);
void GLI_vPrepareDisplayingAGOs(GLD_tdstViewportAttributes *p_stVpt);
ACP_tdxBool fn_bIsEngineInPause(void);
void TXT_vAffiche(GLD_tdstViewportAttributes *p_stVpt, float xParam);
void GLI_vDraw2DSpriteWithPercent(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xY1, float xX2, float xY2,
                                  AGO_tdstMaterial_ *p_stMaterial);
void GLI_fn_vFreeSurfaceForBlit(void **p_p_vSurface);
void GLI_fn_vBlitSurfaceForBlitInBackBuffer(void *p_vSurface, ubiU32 ulParam1, ubiU32 ulParam2, ubiU32 ulX1,
                                            ubiU32 ulY1, ubiU32 ulX2, ubiU32 ulY2, ubiU8 ucParam);
void GLI_vDesinitLifeBars(void);              /* recompilée dans src/gli/gli_state.c, sans prototype en en-tête */
void GLI_vDesinitBigBossLifeBars(void);       /* idem */
void AGO3_vInit(void);
void AGO2_vReInit(void);
/* Les fonctions « v » suivantes laissent dans r3 une valeur que l'appelant d'origine renvoie à son tour (ou teste,
 * pour GLI_vDrawWorldSprite) : elles sont déclarées avec un résultat entier. */
void AGO_vDisplayIcones(GLD_tdstViewportAttributes *p_stVpt);
ubiU32 GLI_v_DisplayLightning(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stStart,
                              MTH3D_tdstVector *p_stEnd, void *p_vMaterial, float xWidth);
ubiU32 GLI_vDrawWorldQuadWithUVs(GLD_tdstViewportAttributes *p_stVpt, MTH_tdxReal *p_xA, MTH_tdxReal *p_xB,
                                 MTH_tdxReal *p_xC, MTH_tdxReal *p_xD, MTH_tdxReal xU0, MTH_tdxReal xV0,
                                 MTH_tdxReal xU1, MTH_tdxReal xV1, void *p_stMaterial); /* r3 : DisplayIcePic */
ubiU8 GLI_vDrawWorldSprite(float *p_xPosition, void *p_vMaterial, float xSizeX, float xSizeY,
                            GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulFlags);
void AGO_Define_OrthogonalVectors(MTH3D_tdstVector *p_stAxis, MTH3D_tdstVector *p_stOrtho1,
                                  MTH3D_tdstVector *p_stOrtho2);
ubiU32 DisplayIcePic(AGO2_tdstPart *p_stPart, float xLength, float xWidth, MTH3D_tdstVector *p_stAxis,
                     MTH3D_tdstVector *p_stOrtho1, MTH3D_tdstVector *p_stOrtho2);
MTH_tdxReal INT_fn_xDistancePointToLine(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stOrigin,
                                        MTH3D_tdstVector *p_stDir, MTH_tdxReal *p_xT, MTH3D_tdstVector *p_stProj);
void *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(void *hNode); /* copie de PCS_fn_hGetZdd… (src/pcs) */
/* ---- Classes AGO3 partagées par les lots ago3_a et ago3_b (vague 13 ; dispositions de la version Mac) ---- */

/* C_Vector (classe C++ du jeu, 16 octets ; constructeur 0x243d0 et destructeur 0x24120, non recompilés : passés à
 * __construct_array / __destroy_arr) */
typedef struct AGO3_tdstCVector {
    MTH_tdxReal xX, xY, xZ, xW;
} AGO3_tdstCVector;
void *__ct__8C_VectorFv(void *p_vThis);
void *__dt__8C_VectorFv(void *p_vThis, ubiS16 wFlags);

/* Sprite de fumée des poings (AGO3_FS_SpriteData, 512 octets) : 100 dans AGO3_FistSmoke (deux côtés de 50) */
#define AGO3_C_ulFistNbRings 6                /* anneau 0 autour du point, puis jusqu'à 5 anneaux intermédiaires */
#define AGO3_C_ulFistNbRingPoints 6
typedef struct AGO3_tdstFSSpriteData {
    MTH_tdxReal xSpeed;                       /* +0x00 recopie de la vitesse de l'objet (supposé) */
    MTH_tdxReal xUnknown04;                   /* +0x04 300 à l'ajout */
    MTH3D_tdstVector stCenter;                /* +0x08 point du poing */
    MTH3D_tdstVector a6_a6_stRings[AGO3_C_ulFistNbRings][AGO3_C_ulFistNbRingPoints]; /* +0x14 */
    ubiU32 a6_bBelow[AGO3_C_ulFistNbRings];   /* +0x1c4 dernier point de l'anneau sous son centre (décalage Z < 0) */
    AGO3_tdstCVector a2_stSides[2];           /* +0x1dc C_Vector construits par __construct_array */
    ubiU32 ulNbRings;                         /* +0x1fc anneaux intermédiaires (0 à 5) */
} AGO3_tdstFSSpriteData;

/* Sprite de fumée des poings tournants (AGO3_TFS_SpriteData, 572 octets) : 100 dans AGO3_TurningFistSmoke */
typedef struct AGO3_tdstTFSSpriteData {
    MTH_tdxReal xSpeed;                       /* +0x00 */
    MTH_tdxReal xUnknown04;                   /* +0x04 300 à l'ajout */
    MTH3D_tdstVector stCenter;                /* +0x08 */
    MTH3D_tdstVector a6_stRing[AGO3_C_ulFistNbRingPoints]; /* +0x14 */
    ubiU8 aUnknown5c[0x1c4 - 0x5c];
    ubiU32 a6_bBelow[AGO3_C_ulFistNbRingPoints]; /* +0x1c4 point sous le centre (décalage Z < 0) */
    AGO3_tdstCVector a2_stSides[2];           /* +0x1dc C_Vector construits par __construct_array */
    ubiU32 ulNbSteps;                         /* +0x1fc points intermédiaires (0 à 5) */
    MTH3D_tdstVector a5_stSteps[5];           /* +0x200 entre le point précédent et celui-ci */
} AGO3_tdstTFSSpriteData;

/* AGO3_HurricaneUpper (1172 octets) : 25 étages */
#define AGO3_C_ulHurricaneNbLevels 25
typedef struct AGO3_tdstHurricaneLevel {
    MTH_tdxReal xRadius;                      /* +0x00 posé par le constructeur (supposé) */
    MTH_tdxReal xAlpha;                       /* +0x04 255 (constructeur ; supposé) */
    MTH_tdxReal xZ;                           /* +0x08 hauteur de l'étage */
    MTH3D_tdstVector *p_stOrtho1;             /* +0x0c -> a25_stOrtho1 de l'objet (pointeurs : disposition 32 bits) */
    MTH3D_tdstVector *p_stOrtho2;             /* +0x10 -> a25_stOrtho2 */
} AGO3_tdstHurricaneLevel;
typedef struct AGO3_tdstHurricaneUpper {
    AGO3_tdstObject stPart;
    MTH_tdxReal xScale;                       /* +0x20 (constructeur) */
    MTH_tdxReal xAngle;                       /* +0x24 augmenté de 2π × 5 × AGO_g_xFrameParam à chaque Init */
    AGO3_tdstHurricaneLevel a25_stLevels[AGO3_C_ulHurricaneNbLevels]; /* +0x28 */
    ubiU32 ulUnknown21c;                      /* +0x21c */
    MTH3D_tdstVector a25_stOrtho1[AGO3_C_ulHurricaneNbLevels]; /* +0x220 */
    MTH3D_tdstVector a25_stOrtho2[AGO3_C_ulHurricaneNbLevels]; /* +0x34c */
    ubiU32 ulUnknown478;                      /* +0x478 1 (constructeur et Init) */
    ubiU32 bLevelsInitialized;                /* +0x47c étages posés par le premier Init */
    MTH3D_tdstVector stBase;                  /* +0x480 point reçu, Z abaissé de 1,5 */
    MTH_tdxReal xUnknown48c;                  /* +0x48c */
    MTH_tdxReal xUnknown490;                  /* +0x490 */
} AGO3_tdstHurricaneUpper;

/* AGO3_WaveEnvelopedFist et AGO3_WaveEnvelopedFist2 (21596 octets) : deux côtés de 64 entrées */
#define AGO3_C_ulWaveFistNbEntries 64
typedef struct AGO3_tdstWaveFistEntry {
    MTH_tdxReal xSpeed;                       /* +0x00 */
    MTH_tdxReal xUnknown04;                   /* +0x04 300 à l'ajout */
    MTH3D_tdstVector stPosition;              /* +0x08 */
    MTH3D_tdstVector stOrtho1;                /* +0x14 } orthogonaux à la direction reçue */
    MTH3D_tdstVector stOrtho2;                /* +0x20 } */
    ubiU32 ulUnknown2c;                       /* +0x2c 0 à l'ajout */
    ubiU8 aUnknown30[0xa8 - 0x30];
} AGO3_tdstWaveFistEntry;
typedef struct AGO3_tdstWaveEnvelopedFist {
    AGO3_tdstObject stPart;
    MTH_tdxReal xSpeed;                       /* +0x20 (supposé) */
    MTH3D_tdstVector a2_stLastPosition[2];    /* +0x24 dernier point reçu de chaque côté */
    ubiU32 a2_ulCount[2];                     /* +0x3c points reçus de chaque côté */
    ubiU32 a2_ulCurrent[2];                   /* +0x44 prochaine entrée (modulo 64) */
    ubiU8 aUnknown4c[0x54 - 0x4c];
    ubiU32 a2_ulColor[2];                     /* +0x54 couleur ARGB (selon la taille reçue) */
    AGO3_tdstWaveFistEntry a2_a64_stEntries[2][AGO3_C_ulWaveFistNbEntries]; /* +0x5c */
} AGO3_tdstWaveEnvelopedFist;

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstFSSpriteData, ulNbRings, 0x1fc);
_Static_assert(sizeof(AGO3_tdstFSSpriteData) == 512, "AGO3_tdstFSSpriteData");
R3_CHECK_OFFSET(AGO3_tdstTFSSpriteData, a5_stSteps, 0x200);
_Static_assert(sizeof(AGO3_tdstTFSSpriteData) == 572, "AGO3_tdstTFSSpriteData");
R3_CHECK_OFFSET(AGO3_tdstHurricaneUpper, a25_stOrtho1, 0x220);
R3_CHECK_OFFSET(AGO3_tdstHurricaneUpper, bLevelsInitialized, 0x47c);
_Static_assert(sizeof(AGO3_tdstHurricaneUpper) == 1172, "AGO3_tdstHurricaneUpper");
R3_CHECK_OFFSET(AGO3_tdstWaveEnvelopedFist, a2_ulColor, 0x54);
_Static_assert(sizeof(AGO3_tdstWaveEnvelopedFist) == 21596, "AGO3_tdstWaveEnvelopedFist");
#endif

/* Méthodes C++ d'AGO3 écrites en C (src/ago/ago3_v11.c ; this en premier paramètre, nom décoré en commentaire de
 * la définition) */
struct AGO3_tdstDigitalScoreDisplay;
struct AGO3_tdstTransition;
void AGO3_DigitalScoreDisplay_vDisplayScore(struct AGO3_tdstDigitalScoreDisplay *p_stThis,
                                            GLD_tdstViewportAttributes *p_stVpt);
void AGO3_Transition_vDisplayLoadingMessage(struct AGO3_tdstTransition *p_stThis,
                                            GLD_tdstViewportAttributes *p_stVpt);
/* src/ago/ago3_init_a_v13.c (lot ago3_a, vague 13) : Init, constructeurs, destructeurs (this : void *, comme les
 * appels d'AGO3_vAddPart ; les destructeurs et les constructeurs rendent this). Les deux destructeurs gardent leur
 * nom décoré : leur adresse est passée à __construct_array, et le banc ne retrouve que les noms d'origine. */
#define AGO3_M_INIT_A_PARAMS                                                                                       \
    void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2, void *p_stMaterial, MTH_tdxReal xSize
void *__dt__23AGO3Smoke_InternalData_Fv(void *p_vThis, ubiS32 lFlags); /* lFlags : entier court (ubiS16) */
void *__dt__18AGO3_FS_SpriteDataFv(void *p_vThis, ubiS32 lFlags);
void *AGO3_CustomRipple_p_vConstruct(void *p_vThis);
void *AGO3_SphericalRadiance_p_vConstruct(void *p_vThis);
void *AGO3_HurricaneUpper_p_vConstruct(void *p_vThis);
void AGO3_LinkChainComputing_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_CustomRipple_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_SpriteDurationFade2_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_LightExplosion_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_SphericalRadiance_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_SwirlingBubbles_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_CanRipple_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_ShootSmoke_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_WaveEnvelopedFist2_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_GrowingUVAnimatedFireBallMoving_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_BeamWithUVs_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                            void *p_stMaterial, MTH_tdxReal xWidth, MTH_tdxReal xSize);
void AGO3_Smoke_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos, void *p_stMaterial, MTH_tdxReal xSize);
void AGO3_SimpleSparks_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, void *p_stMaterial,
                             MTH3D_tdstVector *p_stPos2, MTH_tdxReal xSize);
/* src/ago/ago3_init_b_v13.c (lot ago3_b, vague 13) : Init et SetSizes ; constructeurs et destructeur sous leur nom
 * décoré (leur adresse est passée à __construct_array : le banc la relie par le nom de base de l'original) */
void *__ct__23AGO3Smoke_InternalData_Fv(void *p_vThis);
void *__ct__18AGO3_FS_SpriteDataFv(void *p_vThis);
void *__ct__19AGO3_TFS_SpriteDataFv(void *p_vThis);
void *__dt__19AGO3_TFS_SpriteDataFv(void *p_vThis, ubiS16 wFlags);
void AGO3_OrientedTarget_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_SpriteZoom_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_SpriteDurationFade_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_Target_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_ScoreDisplay_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_SnowboardSnowEffect_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_DigitalScoreDisplay_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_DigitalScoreDisplay_vSetSizes(void *p_vThis, MTH_tdxReal xSize);
void AGO3_DigitalScoreDisplay_vDesInit(void *p_vThis);
void AGO3_HurricaneUpper_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_Chain_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_ScrollMatUV_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_FistSmoke_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_TurningFistSmoke_vInit(AGO3_M_INIT_A_PARAMS);
void AGO3_WaveEnvelopedFist_vInit(AGO3_M_INIT_A_PARAMS);

#endif
