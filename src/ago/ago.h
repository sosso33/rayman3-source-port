/*
 * ago.h — modules AGO, AGO2 et AGO3 (effets graphiques : particules, triangles, icônes, jauges, images 2D,
 * et l'allocateur de blocs à poignées d'AGO2).
 * Pas de template pour ces structures : dispositions déduites des accès du code ; seuls les champs lus ou écrits
 * par les fonctions recompilées sont nommés. Globales : src/ago/globals.tsv.
 *
 * EN: ago.h — AGO, AGO2 and AGO3 modules (graphics effects: particles, triangles, icons, gauges, 2D images,
 * and AGO2's handle-based block allocator).
 * No template for these structures: layouts deduced from the code's accesses; only the fields read or written
 * by the rewritten functions are named. Globals: src/ago/globals.tsv.
 */
#ifndef R3_AGO_H
#define R3_AGO_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../mat/mat.h"
#include "../hie/hie.h"
#include "../gld/gld.h"
#include "../gam/gam_engine_struct.h"

typedef struct GLI_tdstMaterial_ AGO_tdstMaterial_;    /* GLI_tdstMaterial (src/gli/gli.h), opaque ici
                                                        * EN: GLI_tdstMaterial (src/gli/gli.h), opaque here */

/* ======================================================================================================
 * AGO : particules « classiques » (tableau fixe de 800 éléments de 132 octets)
 * ======================================================================================================
 * EN: ======================================================================================================
 * AGO: "classic" particles (fixed array of 800 elements of 132 bytes)
 * ====================================================================================================== */

#define AGO_C_ulMaxParts 800
#define AGO_C_ulMaxLimitedParts 35            /* plafond des particules marquées AGO_C_ulFlagLimited (AGO_vCreatePart)
                                               * EN: cap on particles marked AGO_C_ulFlagLimited (AGO_vCreatePart) */

/* Champ ulFlags : l'octet de poids faible est le type de la particule
 * EN: ulFlags field: the low byte is the particle type */
#define AGO_M_ulType(ulFlags) ((ulFlags) & 0xFF)
#define AGO_C_ulFlagLimited 0x00080000u       /* particule comptée dans AGO_g_lNbLimitedParts
                                               * EN: particle counted in AGO_g_lNbLimitedParts */
#define AGO_C_ulFlagDead 0x01000000u          /* particule à détruire (AGO_vDestroyAllParts la retire)
                                               * EN: particle to destroy (AGO_vDestroyAllParts removes it) */
#define AGO_C_ulFlagsFree 0x60000000u         /* valeur exacte de ulFlags cherchée par AGO_ulGetElderOne (supposé :
                                               * emplacement libre)
                                               * EN: exact value of ulFlags searched for by AGO_ulGetElderOne
                                               * (assumed:
                                               * free slot) */
#define AGO_C_ulTypeDemoUnwanted 17           /* type retiré par AGO_vClearUnwanted110AGOsForDemos
                                               * EN: type removed by AGO_vClearUnwanted110AGOsForDemos */
#define AGO_C_ulTypeNeverRecycled1 20         /* types jamais choisis par AGO_ulGetElderOne
                                               * EN: types never chosen by AGO_ulGetElderOne */
#define AGO_C_ulTypeNeverRecycled2 22

typedef struct AGO_tdstPart {
    ubiU32 ulFlags;                           /* +0x00 type (octet bas) et drapeaux AGO_C_ulFlag…
                                               * EN: +0x00 type (low byte) and AGO_C_ulFlag… flags */
    union {
        ubiU32 ulStartFrame;                  /* +0x04 image de départ de la texture animée, convertie en
                                               * réel par AGO_vProcessAllParts
                                               * EN: +0x04 starting frame of the animated texture, converted
                                               * to float by AGO_vProcessAllParts */
        MTH_tdxReal xRotationSpeed;           /* réel pour le type 12 (vitesse de rotation, AGO_vProcessPart)
                                               * EN: float for type 12 (rotation speed, AGO_vProcessPart) */
    };
    MTH_tdxReal xBirthTime;                   /* +0x08 instant de création (la plus petite = la plus ancienne)
                                               * EN: +0x08 creation instant (the smallest = the oldest) */
    MTH3D_tdstVector stPosition;              /* +0x0c */
    ubiU32 ulUnknown18;                       /* +0x18 */
    MTH3D_tdstVector stInitialPosition;       /* +0x1c */
    ubiU32 ulUnknown28;                       /* +0x28 */
    MTH3D_tdstVector stSpeed;                 /* +0x2c */
    ubiU32 ulUnknown38;                       /* +0x38 */
    union {
        struct {
            MTH_tdxReal xParam3c;             /* +0x3c paramètres propres au type (CreateType…AGO)
                                               * EN: +0x3c type-specific parameters (CreateType…AGO) */
            MTH_tdxReal xParam40;             /* +0x40 */
            MTH_tdxReal xParam44;             /* +0x44 */
        };
        MTH3D_tdstVector stParam3c;           /* +0x3c vu comme un vecteur (axes des types 0x2…/0x9…, AGO_vCreatePart)
                                               * EN: +0x3c seen as a vector (axes of types 0x2…/0x9…,
                                               * AGO_vCreatePart) */
    };
    ubiU32 ulUnknown48;                       /* +0x48 */
    void *p_vMaterial4c;                      /* +0x4c reçoit AGO_g_p_vCustomIconMaterial (non relu dans src/)
                                               * EN: +0x4c receives AGO_g_p_vCustomIconMaterial (not reread in src/) */
    MTH_tdxReal xSize1;                       /* +0x50 */
    MTH_tdxReal xSize2;                       /* +0x54 */
    MTH_tdxReal xParam58;                     /* +0x58 */
    MTH_tdxReal xParam5c;                     /* +0x5c paramètres propres au type (CreateType…AGO)
                                               * EN: +0x5c type-specific parameters (CreateType…AGO) */
    MTH_tdxReal xParam60;                     /* +0x60 */
    MTH_tdxReal xFadeSpeed;                   /* +0x64 vitesse d'extinction (supposé)
                                               * EN: +0x64 fade-out speed (assumed) */
    MTH_tdxReal xLifeParam;                   /* +0x68 selon les drapeaux : durée de vie, compte à rebours,
                                               * Z de disparition, rayon (types 6 et 12)
                                               * EN: +0x68 depending on the flags: lifetime, countdown,
                                               * Z of disappearance, radius (types 6 and 12) */
    AGO_tdstMaterial_ *p_stMaterial;          /* +0x6c */
    MTH_tdxReal xAlpha;                       /* +0x70 opacité (0 à 255, plus pour rester opaque) ; tuée à 0
                                               * EN: +0x70 opacity (0 to 255, more to stay opaque); killed at 0 */
    ubiU32 ulTimeStamp;                       /* +0x74 alpha 0xF000 : tuée quand il diffère de AGO_g_ulTimerPrevious
                                               * EN: +0x74 alpha 0xF000: killed when it differs from
                                               * AGO_g_ulTimerPrevious */
    ubiU32 ulDisplayGroup;                    /* +0x78 particules affichées ensemble (AGO_vReDisplayAllParts)
                                               * EN: +0x78 particles displayed together (AGO_vReDisplayAllParts) */
    ubiU32 bDisplayed;                        /* +0x7c */
    ubiU32 ulId;                              /* +0x80 identifiant donné à la création, 0 : aucun (supposé)
                                               * EN: +0x80 identifier given at creation, 0: none (assumed) */
} AGO_tdstPart;
R3_CHECK_OFFSET(AGO_tdstPart, ulDisplayGroup, 0x78);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO_tdstPart) == 132, "AGO_tdstPart");
#endif

/* Triangles du monde (200 au plus, 80 octets, en données+0x22008 ; date courante en données+0x22000) : le plus ancien
 * est remplacé quand le tableau est plein. AGO_vCreateTriangle (0xb110) n'est pas recompilée : 12 mots d'arguments,
 * que le banc ne sait pas passer ; son 7e réel passe par __cvt_fp2unsigned (sub_28FD20).
 * EN: World triangles (200 at most, 80 bytes, at data+0x22008; current date at data+0x22000): the oldest
 * is replaced when the array is full. AGO_vCreateTriangle (0xb110) is not rewritten: 12 words of arguments,
 * which the test bench cannot pass; its 7th float goes through __cvt_fp2unsigned (sub_28FD20). */
#define AGO_C_ulMaxTriangles 200
#define AGO_C_ulTriangleFlagCopied 2          /* seul bit de ulFlags repris des drapeaux de création
                                               * EN: only bit of ulFlags taken from the creation flags */

typedef struct AGO_tdstTriangle {
    MTH3D_tdstVector a_stPoints[3];           /* +0x00 */
    MTH_tdxReal a_xParams[6];                 /* +0x24 six réels de AGO_vCreateTriangle (couleurs ? supposé)
                                               * EN: +0x24 six floats of AGO_vCreateTriangle (colors? assumed) */
    void *p_vMaterial;                        /* +0x3c */
    ubiU32 ulParam7;                          /* +0x40 septième réel converti en entier non signé
                                               * EN: +0x40 seventh float converted to unsigned integer */
    ubiU32 ulFlags;                           /* +0x44 */
    MTH_tdxReal xAlpha;                       /* +0x48 255 à la création | EN: +0x48 255 at creation */
    ubiU32 ulTimeStamp;                       /* +0x4c copie de AGO_g_ulTriangleTimeStamp à la création
                                               * EN: +0x4c copy of AGO_g_ulTriangleTimeStamp at creation */
} AGO_tdstTriangle;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO_tdstTriangle) == 80, "AGO_tdstTriangle");
#endif

/* Traces de pas (100 au plus, 56 octets, en données+0x20018) : quand le tableau est plein, la plus effacée
 * (xAlpha le plus petit) est remplacée.
 * EN: Footprints (100 at most, 56 bytes, at data+0x20018): when the array is full, the most faded
 * (smallest xAlpha) is replaced. */
#define AGO_C_ulMaxFootSteps 100

typedef struct AGO_tdstFootStep {
    MTH4D_tdstVector stPosition;              /* +0x00 (W = 1) */
    MTH4D_tdstVector stNormal;                /* +0x10 normale du sol (W = 0), puis axe orienté (supposé)
                                               * EN: +0x10 ground normal (W = 0), then oriented axis (assumed) */
    MTH4D_tdstVector stSide;                  /* +0x20 normale ^ direction (W = 1)
                                               * EN: +0x20 normal ^ direction (W = 1) */
    void *p_vMaterial;                        /* +0x30 (supposé) | EN: +0x30 (assumed) */
    MTH_tdxReal xAlpha;                       /* +0x34 1 à la création (supposé : opacité décroissante)
                                               * EN: +0x34 1 at creation (assumed: decreasing opacity) */
} AGO_tdstFootStep;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO_tdstFootStep) == 56, "AGO_tdstFootStep");
#endif

/* ======================================================================================================
 * AGO : éléments 2D (images copiées dans le tampon arrière, icônes, jauges)
 * Coordonnées en pourcentage de la fenêtre de rendu (0..100). Champ uc…Viewport : numéro de fenêtre - 1, ou
 * 255 quand l'appelant passe 0.
 * ======================================================================================================
 *
 * EN: ======================================================================================================
 * AGO: 2D elements (images copied into the back buffer, icons, gauges)
 * Coordinates as a percentage of the render window (0..100). uc…Viewport field: window number - 1, or
 * 255 when the caller passes 0.
 * ====================================================================================================== */

#define AGO_C_ulNbBitmaps 20
#define AGO_C_ulNbIcons 200
#define AGO_C_ulNbGauges 40
#define AGO_C_ucAllViewports 255
#define AGO_C_xPercentScale 100.0f
#define AGO_C_xIconDefaultUV 1.0f             /* coordonnée de texture par défaut (et 3e réel par défaut)
                                               * EN: default texture coordinate (and default 3rd float) */

typedef struct AGO_tdstBitmap {
    MTH_tdxReal xX;                           /* +0x00 */
    MTH_tdxReal xY;                           /* +0x04 */
    MTH_tdxReal xWidth;                       /* +0x08 */
    MTH_tdxReal xHeight;                      /* +0x0c */
    ubiU32 ulParam1;                          /* +0x10 transmis au blit (supposé : position dans la surface)
                                               * EN: +0x10 passed to the blit (assumed: position in the surface) */
    ubiU32 ulParam2;                          /* +0x14 */
    void *p_vSurface;                         /* +0x18 surface de blit (libérée par GLI_fn_vFreeSurfaceForBlit)
                                               * EN: +0x18 blit surface (freed by GLI_fn_vFreeSurfaceForBlit) */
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
    MTH_tdxReal xZ;                           /* +0x10 3e réel de la première position (1 s'il est nul)
                                               * EN: +0x10 3rd float of the first position (1 if it is zero) */
    AGO_tdstMaterial_ *p_stMaterial;          /* +0x14 */
    ubiS32 lAlpha;                            /* +0x18 0 : icône éteinte | EN: +0x18 0: icon off */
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
    AGO_tdstMaterial_ *p_stEmptyMaterial;     /* +0x10 partie vide (supposé) | EN: +0x10 empty part (assumed) */
    AGO_tdstMaterial_ *p_stFullMaterial;      /* +0x14 partie pleine (supposé) | EN: +0x14 full part (assumed) */
    MTH_tdxReal xPercent;                     /* +0x18 remplissage, 0..100 | EN: +0x18 fill, 0..100 */
    ubiS32 lAlpha;                            /* +0x1c 0 : jauge éteinte | EN: +0x1c 0: gauge off */
    ubiU8 ucViewport;                         /* +0x20 */
} AGO_tdstGauge;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO_tdstGauge) == 36, "AGO_tdstGauge");
#endif



/* ======================================================================================================
 * AGO2 : particules à fonctions de rappel (208 octets)
 * ======================================================================================================
 * EN: ======================================================================================================
 * AGO2: particles with callback functions (208 bytes)
 * ====================================================================================================== */

#define AGO2_C_ulFlagDead 1u                  /* particule à détruire (AGO2_vDestroyAllParts)
                                               * EN: particle to destroy (AGO2_vDestroyAllParts) */

typedef struct AGO2_Part_ {
    ubiU32 ulFlags;                           /* +0x00 */
    ubiU32 ulType;                            /* +0x04 */
    ubiU32 ulChannel;                         /* +0x08 */
    AGO_tdstMaterial_ *p_stMaterial;          /* +0x0c */
    void *p_vMaterial2;                       /* +0x10 second matériau (abeilles, supposé)
                                               * EN: +0x10 second material (bees, assumed) */
    void *a_p_vCallbacks[4];                  /* +0x14 fonctions de rappel (vecteurs CFM : affichage, traitement…)
                                               * EN: +0x14 callback functions (CFM vectors: display, processing…) */
    HIE_tdstSuperObject *hSuperObject;        /* +0x24 objet donné à AGO2_vCreatePart (NULL : aucun)
                                               * EN: +0x24 object given to AGO2_vCreatePart (NULL: none) */
    ubiU32 ulSpriteFlags;                     /* +0x28 heure de création (GLI_g_xCurrentTime en entier non signé,
                                                 AGO2_vCreatePart), aussi transmise à GLI_vDrawWorldSprite
                                                 EN: +0x28 creation time (GLI_g_xCurrentTime as unsigned integer,
                                                 AGO2_vCreatePart), also passed to GLI_vDrawWorldSprite */
    ubiU32 bDisplayed;                        /* +0x2c */
    MTH_tdxReal xZValue;                      /* +0x30 */
    ubiU32 ulUnknown34;                       /* +0x34 */
    MTH3D_tdstVector stPosition;              /* +0x38 */
    ubiU32 ulPositionW;                       /* +0x44 W de la position reçue | EN: +0x44 W of the received position */
    MTH3D_tdstVector stEnd;                   /* +0x48 autre extrémité (éclair) | EN: +0x48 other end (lightning) */
    ubiU32 ulEndW;                            /* +0x54 W du second vecteur reçu
                                               * EN: +0x54 W of the second received vector */
    MTH_tdxReal xAlpha;                       /* +0x58 */
    MTH_tdxReal xFadeSpeed;                   /* +0x5c vitesse d'extinction (feu, flot ; supposé)
                                               * EN: +0x5c fade-out speed (fire, stream; assumed) */
    MTH_tdxReal xSizeX;                       /* +0x60 */
    MTH_tdxReal xSizeY;                       /* +0x64 */
    MTH_tdxReal xShrinkSpeed;                 /* +0x68 vitesse de rétrécissement (AGO2_ShrinkNormal, …)
                                               * EN: +0x68 shrink speed (AGO2_ShrinkNormal, …) */
    MTH_tdxReal xLowerZLimit;                 /* +0x6c sous cette hauteur, une goutte de pluie est relancée
                                               * EN: +0x6c below this height, a raindrop is relaunched */
    ubiU32 ulMemHandle;                       /* +0x70 poignée AGO2_MEM des particules du groupe (0 : aucune)
                                               * EN: +0x70 AGO2_MEM handle of the group's particles (0: none) */
    ubiS32 lNbParticles;                      /* +0x74 nombre de particules du groupe (supposé)
                                               * EN: +0x74 number of particles of the group (assumed) */
    ubiU8 aUnknown78[0x90 - 0x78];            /* +0x78 */
    MTH_tdxReal xScale;                       /* +0x90 taille des éclats de glace, rayon du cylindre (supposé)
                                               * EN: +0x90 size of ice shards, cylinder radius (assumed) */
    MTH_tdxReal xScale2;                      /* +0x94 hauteur du cylindre (supposé)
                                               * EN: +0x94 cylinder height (assumed) */
    ubiU8 aUnknown98[0xc0 - 0x98];            /* +0x98 */
    MTH_tdxReal xWallId;                      /* +0xc0 identifiant du mur de feu (AGO2_CreateFireWall)
                                               * EN: +0xc0 identifier of the fire wall (AGO2_CreateFireWall) */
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
 * ======================================================================================================
 *
 * EN: ======================================================================================================
 * AGO2_MEM: handle-based block allocator, in a fixed 1 MB compactable heap.
 *  - a block starts with a 16-byte header (handle, size); the returned pointer is block + 16;
 *  - the size of a block is (requested size + 31) & ~15 (header included);
 *  - AGO2_g_a_stMemBlocks: one descriptor per allocated block (5 000 at most), found by its handle;
 *  - AGO2_g_a_stFreeZones: free zones of the heap; after AGO2_MEM_Shrink, a single zone (or none if the heap
 *    is full);
 *  - AGO2_MEM_Shrink compacts: blocks are copied toward the bottom of the heap by increasing address.
 * Structures in memory only (not read from files). On native 64-bit, the heap is 16-aligned (see
 * ago2.c): block data (block + 16) stays so.
 * ====================================================================================================== */

#define AGO2_C_ulMemHeapSize 0x100000u
#define AGO2_C_ulMaxMemBlocks 5000
#define AGO2_C_ulMemBlockHeaderSize 16

typedef struct AGO2_tdstMemBlock {
    ubiU32 ulHandle;                          /* +0x00 */
    ubiU32 ulSize;                            /* +0x04 taille du bloc, en-tête compris (multiple de 16)
                                               * EN: +0x04 block size, header included (multiple of 16) */
    ubiU8 *p_ucBlock;                         /* +0x08 début du bloc (en-tête) dans le tas
                                               * EN: +0x08 start of the block (header) in the heap */
    ubiU32 bPlaced;                           /* +0x0c déjà recopié à sa place pendant le compactage
                                               * EN: +0x0c already copied to its place during compaction */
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
 * ======================================================================================================
 * EN: ======================================================================================================
 * AGO3: object effects (C++ classes), identified by an AGO2_MEM handle
 * ====================================================================================================== */

#define AGO3_C_ulMaxParts 2048

typedef struct AGO3_tdstDigitalScoreSlot {
    ubiU32 ulHandle0;                         /* +0x00 poignée du compteur créé par AGO3_vAddPart (type 28)
                                               * EN: +0x00 handle of the counter created by AGO3_vAddPart (type 28) */
    ubiU32 ulHandle;                          /* +0x04 poignée AGO2_MEM de l'AGO3_DigitalScoreDisplay du type 29, la
                                                 seule affichée par AGO3_DisplayDigitalScore (0 : aucun)
                                                 EN: +0x04 AGO2_MEM handle of the AGO3_DigitalScoreDisplay of type
                                                 29, the
                                                 only one displayed by AGO3_DisplayDigitalScore (0: none) */
} AGO3_tdstDigitalScoreSlot;

/* Vecteur à quatre composantes des créateurs AGO2 (AGO_V4D)
 * EN: Four-component vector of the AGO2 creators (AGO_V4D) */
typedef struct AGO_V4D_ {
    MTH_tdxReal xX, xY, xZ, xW;
} AGO_V4D_;
typedef AGO_V4D_ AGO_V4D;

/* Créateur d'un type AGO2 (paramètres d'après le nom décoré ; rend 1 si la particule est créée)
 * EN: Creator of an AGO2 type (parameters from the mangled name; returns 1 if the particle is created) */
#define AGO2_M_CREATE_PARAMS                                                                                         \
    ubiU32 ulType, AGO2_Part_ *p_stPart, AGO_V4D *p_stV1, AGO_V4D *p_stV2, AGO_V4D *p_stV3, AGO_V4D *p_stV4,         \
        AGO_V4D *p_stV5, AGO_V4D *p_stV6, void *p_vParam1, void *p_vParam2, MTH_tdxReal xParam1, MTH_tdxReal xParam2, \
        MTH_tdxReal xParam3, MTH_tdxReal xParam4, HIE_tdstSuperObject *hSO, ubiU32 ulParam

/* Fonctions d'un type AGO2 (28 octets ; table remplie par AGO2_vFirstInitAndRegisterAGO2Types)
 * EN: Functions of an AGO2 type (28 bytes; table filled by AGO2_vFirstInitAndRegisterAGO2Types) */
#define AGO2_C_ulNbTypes 50
typedef ubiU32 (*AGO2_tdfnCreate)(AGO2_M_CREATE_PARAMS);
typedef void (*AGO2_tdfnPartFunction)(AGO2_Part_ *p_stPart);
typedef void (*AGO2_tdfnViewportFunction)(GLD_tdstViewportAttributes *p_stVpt);
typedef struct AGO2_tdstTypeDesc {
    AGO2_tdfnCreate p_fnCreate;                                    /* +0x00 création | EN: +0x00 creation */
    AGO2_tdfnViewportFunction p_fnBeginDisplay;                    /* +0x04 avant les particules du type
                                                                    * EN: +0x04 before the particles of the type */
    AGO2_tdfnPartFunction p_fnDisplay;                             /* +0x08 */
    AGO2_tdfnViewportFunction p_fnEndDisplay;                      /* +0x0c après les particules du type
                                                                    * EN: +0x0c after the particles of the type */
    AGO2_tdfnPartFunction p_fnProcess;                             /* +0x10 */
    AGO2_tdfnPartFunction p_fnFade;                                /* +0x14 extinction | EN: +0x14 fade-out */
    AGO2_tdfnPartFunction p_fnShrink;                              /* +0x18 rétrécissement | EN: +0x18 shrinking */
} AGO2_tdstTypeDesc;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO2_tdstTypeDesc) == 28, "AGO2_tdstTypeDesc");
#endif

/* Objet AGO3 (classe C++ AGO3_Part et dérivées ; champs de la base posés par AGO3_vAddPart, type 1)
 * EN: AGO3 object (C++ class AGO3_Part and derived; base fields set by AGO3_vAddPart, type 1) */
typedef struct AGO3_tdstObject AGO3_tdstObject;
typedef struct AGO3_tdstVTable {
    void *a_p_vHeader[2];                                          /* +0x00 */
    void (*p_fnDestroy)(AGO3_tdstObject *p_stThis);                /* +0x08 DesInit (d'après les tables des classes)
                                                                    * EN: +0x08 DesInit (according to the class
                                                                    * tables) */
    ubiU32 (*p_fnKill)(AGO3_tdstObject *p_stThis);                 /* +0x0c rend non nul si l'objet accepte de mourir
                                                                    * EN: +0x0c returns non-zero if the object accepts
                                                                    * to die */
    void (*p_fnProcess)(AGO3_tdstObject *p_stThis);                /* +0x10 */
    void (*p_fnDisplay)(AGO3_tdstObject *p_stThis, GLD_tdstViewportAttributes *p_stVpt); /* +0x14 */
} AGO3_tdstVTable;
struct AGO3_tdstObject {
    MTH_tdxReal xBirthTime;                   /* +0x00 GLI_g_xCurrentTime à la création (supposé)
                                               * EN: +0x00 GLI_g_xCurrentTime at creation (assumed) */
    MTH3D_tdstVector stPosition;              /* +0x04 */
    MTH_tdxReal xPositionW;                   /* +0x10 W de stPosition, 1 à la création
                                               * EN: +0x10 W of stPosition, 1 at creation */
    AGO_tdstMaterial_ *p_stMaterial;          /* +0x14 */
    ubiU8 bDead;                              /* +0x18 à détruire par AGO3_vBurryDiedParts
                                               * EN: +0x18 to be destroyed by AGO3_vBurryDiedParts */
    ubiU8 aUnknown19[3];
    AGO3_tdstVTable *p_stVTable;              /* +0x1c */
};

/* ---- fonctions recompilées ---- | EN: ---- rewritten functions ---- */
void AGO_vDestroyAllParts(void);
void AGO_vClearUnwanted110AGOsForDemos(void);
ubiU32 AGO_ulGetElderOne(void);
void *AGO2_MEM_GetPointerFromHandle(ubiU32 ulHandle);

/* ---- fonctions d'autres modules pas encore recompilées ----
 * EN: ---- functions of other modules not yet rewritten ---- */
void GLI_vSetGlobalAlpha(float xAlpha);
void GLI_vPrepareDisplayingAGOs(GLD_tdstViewportAttributes *p_stVpt);
ubiU8 fn_bIsEngineInPause(void);
void TXT_vAffiche(GLD_tdstViewportAttributes *p_stVpt, float xParam);
void GLI_vDraw2DSpriteWithPercent(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xY1, float xX2, float xY2,
                                  AGO_tdstMaterial_ *p_stMaterial);
void GLI_fn_vFreeSurfaceForBlit(void **p_p_vSurface);
void GLI_fn_vBlitSurfaceForBlitInBackBuffer(void *p_vSurface, ubiU32 ulParam1, ubiU32 ulParam2, ubiU32 ulX1,
                                            ubiU32 ulY1, ubiU32 ulX2, ubiU32 ulY2, ubiU8 ucParam);
void GLI_vDesinitLifeBars(void);              /* recompilée dans src/gli/gli_state.c, sans prototype en en-tête
                                               * EN: rewritten in src/gli/gli_state.c, with no prototype in a header */
void GLI_vDesinitBigBossLifeBars(void);       /* idem | EN: same */
void AGO3_vInit(void);
void AGO2_vReInit(void);
/* Les fonctions « v » suivantes laissent dans r3 une valeur que l'appelant d'origine renvoie à son tour (ou teste,
 * pour GLI_vDrawWorldSprite) : elles sont déclarées avec un résultat entier.
 * EN: The following "v" functions leave in r3 a value that the original caller in turn returns (or tests,
 * for GLI_vDrawWorldSprite): they are declared with an integer result. */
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
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(void *hNode); /* copie de PCS_fn_hGetZdd… (src/pcs)
                                                                           * EN: copy of PCS_fn_hGetZdd… (src/pcs) */
/* ---- Classes AGO3 partagées par les lots ago3_a et ago3_b (vague 13 ; dispositions de la version Mac) ----
 * EN: ---- AGO3 classes shared by batches ago3_a and ago3_b (wave 13; Mac version layouts) ---- */

/* C_Vector (classe C++ du jeu, 16 octets ; constructeur 0x243d0 et destructeur 0x24120, non recompilés : passés à
 * __construct_array / __destroy_arr)
 * EN: C_Vector (C++ class of the game, 16 bytes; constructor 0x243d0 and destructor 0x24120, not rewritten: passed
 * to
 * __construct_array / __destroy_arr) */
typedef struct AGO3_tdstCVector {
    MTH_tdxReal xX, xY, xZ, xW;
} AGO3_tdstCVector;
void *__ct__8C_VectorFv(void *p_vThis);
void *__dt__8C_VectorFv(void *p_vThis, ubiS16 wFlags);

/* Sprite de fumée des poings (AGO3_FS_SpriteData, 512 octets) : 100 dans AGO3_FistSmoke (deux côtés de 50)
 * EN: Fist smoke sprite (AGO3_FS_SpriteData, 512 bytes): 100 in AGO3_FistSmoke (two sides of 50) */
#define AGO3_C_ulFistNbRings 6                /* anneau 0 autour du point, puis jusqu'à 5 anneaux intermédiaires
                                               * EN: ring 0 around the point, then up to 5 intermediate rings */
#define AGO3_C_ulFistNbRingPoints 6
typedef struct AGO3_tdstFSSpriteData {
    MTH_tdxReal xSize;                        /* +0x00 recopie de xInitialSize de l'objet
                                               * EN: +0x00 copy of the object's xInitialSize */
    MTH_tdxReal xAlpha;                       /* +0x04 300 à l'ajout | EN: +0x04 300 at add time */
    MTH3D_tdstVector stCenter;                /* +0x08 point du poing | EN: +0x08 fist point */
    MTH3D_tdstVector a6_a6_stRings[AGO3_C_ulFistNbRings][AGO3_C_ulFistNbRingPoints]; /* +0x14 */
    ubiU32 a6_bBelow[AGO3_C_ulFistNbRings];   /* +0x1c4 dernier point de l'anneau sous son centre (décalage Z < 0)
                                               * EN: +0x1c4 last point of the ring below its center (Z offset < 0) */
    AGO3_tdstCVector a2_stSides[2];           /* +0x1dc C_Vector construits par __construct_array
                                               * EN: +0x1dc C_Vectors constructed by __construct_array */
    ubiU32 ulNbRings;                         /* +0x1fc anneaux intermédiaires (0 à 5)
                                               * EN: +0x1fc intermediate rings (0 to 5) */
} AGO3_tdstFSSpriteData;

/* Sprite de fumée des poings tournants (AGO3_TFS_SpriteData, 572 octets) : 100 dans AGO3_TurningFistSmoke
 * EN: Turning fists smoke sprite (AGO3_TFS_SpriteData, 572 bytes): 100 in AGO3_TurningFistSmoke */
typedef struct AGO3_tdstTFSSpriteData {
    MTH_tdxReal xSize;                        /* +0x00 */
    MTH_tdxReal xAlpha;                       /* +0x04 300 à l'ajout | EN: +0x04 300 at add time */
    MTH3D_tdstVector stCenter;                /* +0x08 */
    MTH3D_tdstVector a6_stRing[AGO3_C_ulFistNbRingPoints]; /* +0x14 */
    ubiU8 aUnknown5c[0x1c4 - 0x5c];
    ubiU32 a6_bBelow[AGO3_C_ulFistNbRingPoints]; /* +0x1c4 point sous le centre (décalage Z < 0)
                                                  * EN: +0x1c4 point below the center (Z offset < 0) */
    AGO3_tdstCVector a2_stSides[2];           /* +0x1dc C_Vector construits par __construct_array
                                               * EN: +0x1dc C_Vectors constructed by __construct_array */
    ubiU32 ulNbSteps;                         /* +0x1fc points intermédiaires (0 à 5)
                                               * EN: +0x1fc intermediate points (0 to 5) */
    MTH3D_tdstVector a5_stSteps[5];           /* +0x200 entre le point précédent et celui-ci
                                               * EN: +0x200 between the previous point and this one */
} AGO3_tdstTFSSpriteData;

/* AGO3_HurricaneUpper (1172 octets) : 25 étages | EN: AGO3_HurricaneUpper (1172 bytes): 25 tiers */
#define AGO3_C_ulHurricaneNbLevels 25
typedef struct AGO3_tdstHurricaneLevel {
    MTH_tdxReal xRadius;                      /* +0x00 posé par le constructeur (supposé)
                                               * EN: +0x00 set by the constructor (assumed) */
    MTH_tdxReal xAlpha;                       /* +0x04 255 (constructeur ; supposé)
                                               * EN: +0x04 255 (constructor; assumed) */
    MTH_tdxReal xZ;                           /* +0x08 hauteur de l'étage | EN: +0x08 tier height */
    MTH3D_tdstVector *p_stOrtho1;             /* +0x0c -> a25_stOrtho1 de l'objet (pointeurs : disposition 32 bits)
                                               * EN: +0x0c -> the object's a25_stOrtho1 (pointers: 32-bit layout) */
    MTH3D_tdstVector *p_stOrtho2;             /* +0x10 -> a25_stOrtho2 */
} AGO3_tdstHurricaneLevel;
typedef struct AGO3_tdstHurricaneUpper {
    AGO3_tdstObject stPart;
    MTH_tdxReal xScale;                       /* +0x20 (constructeur) | EN: +0x20 (constructor) */
    MTH_tdxReal xAngle;                       /* +0x24 augmenté de 2π × 5 × AGO_g_xFrameParam à chaque Init
                                               * EN: +0x24 increased by 2π × 5 × AGO_g_xFrameParam at each Init */
    AGO3_tdstHurricaneLevel a25_stLevels[AGO3_C_ulHurricaneNbLevels]; /* +0x28 */
    ubiU32 ulFirstLevel;                      /* +0x21c */
    MTH3D_tdstVector a25_stOrtho1[AGO3_C_ulHurricaneNbLevels]; /* +0x220 */
    MTH3D_tdstVector a25_stOrtho2[AGO3_C_ulHurricaneNbLevels]; /* +0x34c */
    ubiU32 bInitThisFrame;                    /* +0x478 1 (constructeur et Init)
                                               * EN: +0x478 1 (constructor and Init) */
    ubiU32 bLevelsInitialized;                /* +0x47c étages posés par le premier Init
                                               * EN: +0x47c tiers laid by the first Init */
    MTH3D_tdstVector stBase;                  /* +0x480 point reçu, Z abaissé de 1,5
                                               * EN: +0x480 point received, Z lowered by 1.5 */
    MTH_tdxReal xStepTimer;                   /* +0x48c */
    MTH_tdxReal xFadeTimer;                   /* +0x490 */
} AGO3_tdstHurricaneUpper;

/* AGO3_WaveEnvelopedFist et AGO3_WaveEnvelopedFist2 (21596 octets) : deux côtés de 64 entrées
 * EN: AGO3_WaveEnvelopedFist and AGO3_WaveEnvelopedFist2 (21596 bytes): two sides of 64 entries */
#define AGO3_C_ulWaveFistNbEntries 64
typedef struct AGO3_tdstWaveFistEntry {
    MTH_tdxReal xSize;                        /* +0x00 */
    MTH_tdxReal xAlpha;                       /* +0x04 300 à l'ajout | EN: +0x04 300 at add time */
    MTH3D_tdstVector stPosition;              /* +0x08 */
    MTH3D_tdstVector stOrtho1;                /* +0x14 } orthogonaux à la direction reçue
                                               * EN: +0x14 } orthogonal to the received direction */
    MTH3D_tdstVector stOrtho2;                /* +0x20 } */
    ubiU32 ulNbSteps;                         /* +0x2c 0 à l'ajout | EN: +0x2c 0 at add time */
    ubiU8 aUnknown30[0xa8 - 0x30];
} AGO3_tdstWaveFistEntry;
typedef struct AGO3_tdstWaveEnvelopedFist {
    AGO3_tdstObject stPart;
    MTH_tdxReal xInitialSize;                 /* +0x20 (supposé) | EN: +0x20 (assumed) */
    MTH3D_tdstVector a2_stLastPosition[2];    /* +0x24 dernier point reçu de chaque côté
                                               * EN: +0x24 last point received on each side */
    ubiU32 a2_ulCount[2];                     /* +0x3c points reçus de chaque côté
                                               * EN: +0x3c points received on each side */
    ubiU32 a2_ulCurrent[2];                   /* +0x44 prochaine entrée (modulo 64)
                                               * EN: +0x44 next entry (modulo 64) */
    ubiU8 aUnknown4c[0x54 - 0x4c];
    ubiU32 a2_ulColor[2];                     /* +0x54 couleur ARGB (selon la taille reçue)
                                               * EN: +0x54 ARGB color (according to the size received) */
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
 * la définition)
 * EN: C++ methods of AGO3 written in C (src/ago/ago3_v11.c; this as first parameter, mangled name in a comment of
 * the definition) */
struct AGO3_tdstDigitalScoreDisplay;
struct AGO3_tdstTransition;
void AGO3_DigitalScoreDisplay_vDisplayScore(struct AGO3_tdstDigitalScoreDisplay *p_stThis,
                                            GLD_tdstViewportAttributes *p_stVpt);
void AGO3_Transition_vDisplayLoadingMessage(struct AGO3_tdstTransition *p_stThis,
                                            GLD_tdstViewportAttributes *p_stVpt);
/* src/ago/ago3_init_a_v13.c (lot ago3_a, vague 13) : Init, constructeurs, destructeurs (this : void *, comme les
 * appels d'AGO3_vAddPart ; les destructeurs et les constructeurs rendent this). Les deux destructeurs gardent leur
 * nom décoré : leur adresse est passée à __construct_array, et le banc ne retrouve que les noms d'origine.
 * EN: src/ago/ago3_init_a_v13.c (batch ago3_a, wave 13): Init, constructors, destructors (this: void *, like the
 * calls of AGO3_vAddPart; destructors and constructors return this). The two destructors keep their mangled
 * name: their address is passed to __construct_array, and the test bench only finds the original names. */
#define AGO3_M_INIT_A_PARAMS                                                                                       \
    void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2, void *p_stMaterial, MTH_tdxReal xSize
void *__dt__23AGO3Smoke_InternalData_Fv(void *p_vThis, ubiS32 lFlags); /* lFlags : entier court (ubiS16)
                                                                        * EN: lFlags: short integer (ubiS16) */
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
 * décoré (leur adresse est passée à __construct_array : le banc la relie par le nom de base de l'original)
 * EN: src/ago/ago3_init_b_v13.c (batch ago3_b, wave 13): Init and SetSizes; constructors and destructor under their
 * mangled name (their address is passed to __construct_array: the bench links it by the original's base name) */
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
