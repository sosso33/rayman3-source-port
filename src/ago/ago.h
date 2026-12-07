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
    ubiU32 ulUnknown04;                       /* +0x04 */
    MTH_tdxReal xBirthTime;                   /* +0x08 instant de création (la plus petite = la plus ancienne) */
    MTH3D_tdstVector stPosition;              /* +0x0c */
    ubiU32 ulUnknown18;                       /* +0x18 */
    MTH3D_tdstVector stInitialPosition;       /* +0x1c */
    ubiU32 ulUnknown28;                       /* +0x28 */
    MTH3D_tdstVector stSpeed;                 /* +0x2c */
    ubiU32 a_ulUnknown38[6];                  /* +0x38 */
    MTH_tdxReal xSize1;                       /* +0x50 */
    MTH_tdxReal xSize2;                       /* +0x54 */
    ubiU32 a_ulUnknown58[4];                  /* +0x58 */
    MTH_tdxReal xUnknown68;                   /* +0x68 */
    AGO_tdstMaterial_ *p_stMaterial;          /* +0x6c */
    ubiU32 ulUnknown70;                       /* +0x70 */
    ubiU32 ulUnknown74;                       /* +0x74 */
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

/* Vue partielle des attributs d'une fenêtre de rendu (à déplacer dans src/gld) : taille et origine en pixels */
typedef struct AGO_tdstViewportView {
    ubiU8 aUnknown00[8];
    ubiU32 ulHeight;                          /* +0x08 (supposé : multiplie les ordonnées) */
    ubiU32 ulWidth;                           /* +0x0c (supposé : multiplie les abscisses) */
    ubiU8 aUnknown10[0x48];
    ubiS32 lLeft;                             /* +0x58 */
    ubiS32 lTop;                              /* +0x5c */
} AGO_tdstViewportView;
R3_CHECK_OFFSET(AGO_tdstViewportView, lLeft, 0x58);

/* Vue partielle de la structure moteur g_stEngineStructure (à déplacer dans src/gam) */
typedef struct AGO_tdstEngineStructureView {
    ubiU8 aUnknown0000[0x1b3c];
    ubiU8 ucUnknown1b3c;                      /* +0x1b3c tant qu'il est non nul, la pause masque les jauges */
} AGO_tdstEngineStructureView;

/* ======================================================================================================
 * AGO2 : particules à fonctions de rappel (208 octets)
 * ====================================================================================================== */

#define AGO2_C_ulFlagDead 1u                  /* particule à détruire (AGO2_vDestroyAllParts) */

typedef struct AGO2_Part_ {
    ubiU32 ulFlags;                           /* +0x00 */
    ubiU32 ulType;                            /* +0x04 */
    ubiU32 ulChannel;                         /* +0x08 */
    AGO_tdstMaterial_ *p_stMaterial;          /* +0x0c */
    ubiU32 ulUnknown10;                       /* +0x10 */
    void *a_p_vCallbacks[4];                  /* +0x14 fonctions de rappel (vecteurs CFM : affichage, traitement…) */
    ubiU32 ulUnknown24;                       /* +0x24 */
    ubiU32 ulSpriteFlags;                     /* +0x28 transmis à GLI_vDrawWorldSprite */
    ubiU32 bDisplayed;                        /* +0x2c */
    MTH_tdxReal xZValue;                      /* +0x30 */
    ubiU32 ulUnknown34;                       /* +0x34 */
    MTH3D_tdstVector stPosition;              /* +0x38 */
    ubiU32 ulUnknown44;                       /* +0x44 */
    MTH3D_tdstVector stEnd;                   /* +0x48 autre extrémité (éclair) */
    ubiU32 ulUnknown54;                       /* +0x54 */
    MTH_tdxReal xAlpha;                       /* +0x58 */
    ubiU32 ulUnknown5c;                       /* +0x5c */
    MTH_tdxReal xSizeX;                       /* +0x60 */
    MTH_tdxReal xSizeY;                       /* +0x64 */
    ubiU8 aUnknown68[0x28];                   /* +0x68 */
    MTH_tdxReal xScale;                       /* +0x90 taille des éclats de glace */
    ubiU8 aUnknown94[0x3c];                   /* +0x94 */
} AGO2_Part_;
typedef AGO2_Part_ AGO2_tdstPart;
R3_CHECK_OFFSET(AGO2_Part_, stEnd, 0x48);
R3_CHECK_OFFSET(AGO2_Part_, xScale, 0x90);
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
    ubiU32 ulUnknown00;                       /* +0x00 */
    ubiU32 ulHandle;                          /* +0x04 poignée AGO2_MEM de l'AGO3_DigitalScoreDisplay (0 : aucun) */
} AGO3_tdstDigitalScoreSlot;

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
ubiU32 AGO_vDisplayIcones(GLD_tdstViewportAttributes *p_stVpt);
ubiU32 GLI_v_DisplayLightning(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stStart,
                              MTH3D_tdstVector *p_stEnd, void *p_vMaterial, float xWidth);
ubiS32 GLI_vDrawWorldSprite(float *p_xPosition, void *p_vMaterial, float xSizeX, float xSizeY,
                            GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulFlags);
void AGO_Define_OrthogonalVectors(MTH3D_tdstVector *p_stAxis, MTH3D_tdstVector *p_stOrtho1,
                                  MTH3D_tdstVector *p_stOrtho2);
ubiU32 DisplayIcePic(AGO2_tdstPart *p_stPart, float xLength, float xWidth, MTH3D_tdstVector *p_stAxis,
                     MTH3D_tdstVector *p_stOrtho1, MTH3D_tdstVector *p_stOrtho2);
void *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(void *hNode); /* copie de PCS_fn_hGetZdd… (src/pcs) */
/* Méthodes C++ (premier paramètre : this). Le mangling n'est pas de la forme Nom__F : le nom C est le nom décoré
 * complet ; le raccord du banc ne connaît que le paramètre déclaré, mais laisse r4 intact (entiers seuls). */
ubiU32 DisplayScore__24AGO3_DigitalScoreDisplayFP27GLD_tdstViewportAttributes_(void *p_vThis,
                                                                              GLD_tdstViewportAttributes *p_stVpt);
ubiU32 DisplayLoadingMessage__15AGO3_TransitionFP27GLD_tdstViewportAttributes_(void *p_vThis,
                                                                              GLD_tdstViewportAttributes *p_stVpt);

#endif
