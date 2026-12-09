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
    ubiU32 ulParam4c;                         /* +0x4c */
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
_Static_assert(sizeof(AGO_tdstPart) == 132, "AGO_tdstPart");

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
_Static_assert(sizeof(AGO_tdstTriangle) == 80, "AGO_tdstTriangle");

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
_Static_assert(sizeof(AGO_tdstBitmap) == 32, "AGO_tdstBitmap");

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
_Static_assert(sizeof(AGO_tdstIcon) == 48, "AGO_tdstIcon");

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
_Static_assert(sizeof(AGO_tdstGauge) == 36, "AGO_tdstGauge");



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
_Static_assert(sizeof(AGO2_Part_) == 208, "AGO2_Part_");

/* ======================================================================================================
 * AGO2_MEM : allocateur de blocs à poignées, dans un tas fixe de 1 Mo compactable.
 *  - un bloc commence par un en-tête de 16 octets (poignée, taille) ; le pointeur rendu est bloc + 16 ;
 *  - la taille d'un bloc est (taille demandée + 31) & ~15 (en-tête compris) ;
 *  - AGO2_g_a_stMemBlocks : un descripteur par bloc alloué (5 000 au plus), retrouvé par sa poignée ;
 *  - AGO2_g_a_stFreeZones : zones libres du tas ; après AGO2_MEM_Shrink, une seule zone (ou aucune si le tas
 *    est plein) ;
 *  - AGO2_MEM_Shrink compacte : les blocs sont recopiés vers le bas du tas par adresse croissante.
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
_Static_assert(sizeof(AGO2_tdstMemBlock) == 16, "AGO2_tdstMemBlock");

typedef struct AGO2_tdstFreeZone {
    ubiU8 *p_ucStart;                         /* +0x00 */
    ubiU8 *p_ucEnd;                           /* +0x04 */
    ubiU32 ulSize;                            /* +0x08 */
} AGO2_tdstFreeZone;
_Static_assert(sizeof(AGO2_tdstFreeZone) == 12, "AGO2_tdstFreeZone");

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
/* Méthodes C++ d'AGO3 écrites en C (src/ago/ago3_v11.c ; this en premier paramètre, nom décoré en commentaire de
 * la définition) */
struct AGO3_tdstDigitalScoreDisplay;
struct AGO3_tdstTransition;
void AGO3_DigitalScoreDisplay_vDisplayScore(struct AGO3_tdstDigitalScoreDisplay *p_stThis,
                                            GLD_tdstViewportAttributes *p_stVpt);
void AGO3_Transition_vDisplayLoadingMessage(struct AGO3_tdstTransition *p_stThis,
                                            GLD_tdstViewportAttributes *p_stVpt);

#endif
