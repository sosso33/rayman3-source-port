/*
 * ago3_meth_d_v22.c — AGO3, vague 22 (lot d) : méthodes Process, Display et DesInit des fumées et des ondes des
 * poings de Rayman (AGO3_FistSmoke, AGO3_TurningFistSmoke, AGO3_WaveEnvelopedFist, AGO3_WaveEnvelopedFist2),
 * appelées par la table de méthodes de l'objet (AGO3_vProcessAll, AGO3_vDisplayAll, AGO3_vKill ; src/ago/ago2.c).
 * Les Init de ces classes sont dans ago3_init_a_v13.c et ago3_init_b_v13.c.
 *
 * Chaque objet est unique (poignée ou adresse rangée dans une globale) et tient deux côtés (deux poings) : une file
 * circulaire de sprites (fumées) ou d'entrées (ondes) par côté, avec le nombre d'éléments vivants, l'indice du
 * prochain élément (Init) et celui du plus ancien (Display/Process). L'objet meurt quand les deux côtés sont vides.
 *
 * Noms C : AGO3_<Classe>_v<Méthode>, this : void * en premier paramètre.
 *
 * EN: ago3_meth_d_v22.c — AGO3, wave 22 (batch d): Process, Display and DesInit methods of the smoke and waves of
 * Rayman's fists (AGO3_FistSmoke, AGO3_TurningFistSmoke, AGO3_WaveEnvelopedFist, AGO3_WaveEnvelopedFist2),
 * called through the object's method table (AGO3_vProcessAll, AGO3_vDisplayAll, AGO3_vKill; src/ago/ago2.c).
 * The Inits of these classes are in ago3_init_a_v13.c and ago3_init_b_v13.c.
 *
 * Each object is unique (handle or address stored in a global) and holds two sides (two fists): a circular
 * queue of sprites (smoke) or entries (waves) per side, with the number of living elements, the index of the
 * next element (Init) and that of the oldest (Display/Process). The object dies when both sides are empty.
 *
 * C names: AGO3_<Class>_v<Method>, this: void * as first parameter.
 */
#include "ago.h"
#include "../platform/r3_port.h"

/* ---- fonctions d'autres modules (gli.h non inclus : conflits avec ago.h) ----
 * EN: ---- functions of other modules (gli.h not included: conflicts with ago.h) ---- */
ubiU8 GLI_vDrawWorldSpriteWithUVs(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY, float xU0,
                                  float xV0, float xU1, float xV1, GLD_tdstViewportAttributes *p_stVpt,
                                  ubiU32 ulParam);
void GLI_vDrawWorldSpriteColor(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY,
                               GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam, ubiU32 ulColor);
void GLI_vDrawWorldOrthoPlanarSpriteColor(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY,
                                          GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam,
                                          MTH3D_tdstVector *p_stAxis1, MTH3D_tdstVector *p_stAxis2, ubiU32 ulColor);

extern MTH_tdxReal AGO_g_xFrameParam;
extern MTH_tdxReal *AGO3_g_p_xCosTable;
extern ubiU32 AGO3_g_ulFistSmokeHandle;
extern void *AGO3_g_p_vTurningFistSmoke;
extern ubiU32 AGO3_g_ulWaveEnvelopedFistHandle;
extern ubiU32 AGO3_g_ulWaveEnvelopedFist2Handle;

/* ---- constantes communes (table code+0x296304) ---- | EN: ---- common constants (table code+0x296304) ---- */
#define AGO3_C_xRandMax 32767.0f
#define AGO3_C_xAlphaMax 255.0f
#define AGO3_C_xFreshAlpha 300.0f             /* valeur posée par Init : élément pas encore traité
                                               * EN: value set by Init: element not yet processed */
#define AGO3_C_xInv255 0.003921568859368563f  /* 1 / 255 */

/* ======================================================================================================
 * Fumées des poings (AGO3_FistSmoke, AGO3_TurningFistSmoke)
 * ======================================================================================================
 * EN: ======================================================================================================
 * Fist smoke (AGO3_FistSmoke, AGO3_TurningFistSmoke)
 * ====================================================================================================== */

#define AGO3_C_ulFistNbSides 2
#define AGO3_C_ulFistNbSprites 50             /* sprites de chaque côté | EN: sprites of each side */
#define AGO3_C_ulFistIndexMask 63             /* sic : indices pris modulo 64 par Init et à la mort d'un sprite, mais
                                               * modulo 50 par le parcours (voir AGO3_FistSmoke_vInit)
                                               * EN: sic: indices taken modulo 64 by Init and at the death of a
                                               * sprite, but
                                               * modulo 50 by the traversal (see AGO3_FistSmoke_vInit) */
/* Natif : modulo 50 partout (voir AGO3_M_FistNext dans ago3_init_b_v13.c : le débordement de l'original écrasait les
 * objets voisins du tas). Même code PowerPC.
 * EN: Native: modulo 50 everywhere (see AGO3_M_FistNext in ago3_init_b_v13.c: the original's overflow overwrote
 * neighboring objects of the heap). Same PowerPC code. */
#ifdef R3_NATIVE
#define AGO3_C_ulFistLastIndex (AGO3_C_ulFistNbSprites - 1)
#define AGO3_M_FistNext(i) ((i) + 1 == AGO3_C_ulFistNbSprites ? 0 : (i) + 1)
#else
#define AGO3_C_ulFistLastIndex AGO3_C_ulFistIndexMask
#define AGO3_M_FistNext(i) (((i) + 1) & AGO3_C_ulFistIndexMask)
#endif
#define AGO3_C_ulFistNbRings 6
#define AGO3_C_ulFistNbRingPoints 6
#define AGO3_C_ulFistNbPointsA 3              /* points 0 à 2 poussés par le premier C_Vector, 3 à 5 par le second
                                               * EN: points 0 to 2 pushed by the first C_Vector, 3 to 5 by the second */

#define AGO3_C_xFistUVHalf 0.5f               /* sprite : moitié haute ou basse de la texture
                                               * EN: sprite: upper or lower half of the texture */
#define AGO3_C_xFistUVFull 1.0f
#define AGO3_C_ulFistSpriteFlags 1

#define AGO3_C_xFistMoveSpeed 30.0f           /* déplacement des anneaux : C_Vector × 30 × durée de trame
                                               * EN: movement of the rings: C_Vector × 30 × frame duration */
#define AGO3_C_xFistGrowSpeed 1.29999995f     /* grossissement : 1,3 × trame × (0,1 + 1,2 × hasard)
                                               * EN: growth: 1.3 × frame × (0.1 + 1.2 × random) */
#define AGO3_C_xFistGrowMin 0.100000001f
#define AGO3_C_xFistGrowRange 1.19999993f     /* sic : 0x3f999999, et non 1,2f (0x3f99999a)
                                               * EN: sic: 0x3f999999, and not 1.2f (0x3f99999a) */
#define AGO3_C_xFistFadeSpeed 500.0f          /* extinction : (2 ×) 500 × trame × (0,5 + 1,2 × hasard)
                                               * EN: fade-out: (2 ×) 500 × frame × (0.5 + 1.2 × random) */
#define AGO3_C_xFistFadeFactor 2.0f
#define AGO3_C_xFistFadeMin 0.5f
#define AGO3_C_xFistFadeRange 1.20000005f
#define AGO3_C_xHalfPi 1.5707963705062866f
#define AGO3_C_xCosTableScale 81.4873275756836f /* 512 / 2π : radians -> indice de AGO3_g_p_xCosTable
                                                 * EN: 512 / 2π: radians -> index of AGO3_g_p_xCosTable */
#define AGO3_C_ulCosTableQuarter 128          /* un quart de tour | EN: a quarter turn */
#define AGO3_C_ulCosTableMask 511

/* Vue d'un sprite de fumée (AGO3_FS_SpriteData, 512 octets, et début d'AGO3_TFS_SpriteData, 572 octets : même
 * disposition jusqu'à +0x200). Display et Process de la fumée tournante lisent aussi les anneaux 1 à 5, que son
 * Init ne remplit pas (il range ses points intermédiaires dans a5_stSteps) : voir AGO3_TurningFistSmoke_vDisplay.
 * EN: View of a smoke sprite (AGO3_FS_SpriteData, 512 bytes, and start of AGO3_TFS_SpriteData, 572 bytes: same
 * layout up to +0x200). Display and Process of the turning smoke also read rings 1 to 5, which its
 * Init does not fill (it stores its intermediate points in a5_stSteps): see AGO3_TurningFistSmoke_vDisplay. */
typedef struct AGO3_tdstFistSprite {
    MTH_tdxReal xSize;                        /* +0x00 taille du sprite (xSpeed d'ago.h ; grossit à chaque trame)
                                               * EN: +0x00 sprite size (xSpeed of ago.h; grows each frame) */
    MTH_tdxReal xAlpha;                       /* +0x04 300 à l'ajout, puis 255 et décroît (xUnknown04 d'ago.h)
                                               * EN: +0x04 300 at add time, then 255 and decreasing (xUnknown04 of
                                               * ago.h) */
    MTH3D_tdstVector stCenter;                /* +0x08 */
    MTH3D_tdstVector a6_a6_stRings[AGO3_C_ulFistNbRings][AGO3_C_ulFistNbRingPoints]; /* +0x14 */
    ubiU32 a6_bBelow[AGO3_C_ulFistNbRingPoints]; /* +0x1c4 lu par point (j) ici, écrit par anneau par Init (sic) :
                                                  * V de 0 à 0,5 si non nul, de 0,5 à 1 sinon
                                                  * EN: +0x1c4 read per point (j) here, written per ring by Init
                                                  * (sic):
                                                  * V from 0 to 0.5 if non-zero, from 0.5 to 1 otherwise */
    AGO3_tdstCVector a2_stSides[2];           /* +0x1dc déplacement des points 0-2 et 3-5
                                               * EN: +0x1dc movement of points 0-2 and 3-5 */
    ubiU32 ulNbRings;                         /* +0x1fc anneaux intermédiaires (0 à 5)
                                               * EN: +0x1fc intermediate rings (0 to 5) */
} AGO3_tdstFistSprite;

typedef struct AGO3_tdstTurningFistSprite {
    AGO3_tdstFistSprite stSprite;             /* +0x00 */
    MTH3D_tdstVector a5_stSteps[5];           /* +0x200 points intermédiaires (non lus ici)
                                               * EN: +0x200 intermediate points (not read here) */
} AGO3_tdstTurningFistSprite;

/* En-tête commun (vue d'AGO3_tdstFistSmoke d'ago3_init_b_v13.c, avec la file : +0x38)
 * EN: Common header (view of AGO3_tdstFistSmoke of ago3_init_b_v13.c, with the queue: +0x38) */
#define AGO3_M_FIST_SMOKE_HEADER                                                                               \
    AGO3_tdstObject stPart;                                                                                    \
    MTH_tdxReal xSpeed;                       /* +0x20 taille initiale des sprites (supposé) | EN: +0x20 initial sprite size (assumed) */               \
    ubiU8 aUnknown24[0x28 - 0x24];                                                                             \
    ubiU32 a2_ulCount[AGO3_C_ulFistNbSides];  /* +0x28 sprites vivants de chaque côté | EN: +0x28 living sprites on each side */                      \
    ubiU32 a2_ulCurrent[AGO3_C_ulFistNbSides]; /* +0x30 prochain sprite (Init) | EN: +0x30 next sprite (Init) */                             \
    ubiU32 a2_ulOldest[AGO3_C_ulFistNbSides]; /* +0x38 plus ancien sprite vivant | EN: +0x38 oldest living sprite */

typedef struct AGO3_tdstFistSmoke {
    AGO3_M_FIST_SMOKE_HEADER
    AGO3_tdstFistSprite a2_a50_stSprites[AGO3_C_ulFistNbSides][AGO3_C_ulFistNbSprites]; /* +0x40 */
} AGO3_tdstFistSmoke;

typedef struct AGO3_tdstTurningFistSmoke {
    AGO3_M_FIST_SMOKE_HEADER
    AGO3_tdstTurningFistSprite a2_a50_stSprites[AGO3_C_ulFistNbSides][AGO3_C_ulFistNbSprites]; /* +0x40 */
} AGO3_tdstTurningFistSmoke;

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstFistSprite, a6_bBelow, 0x1c4);
R3_CHECK_OFFSET(AGO3_tdstFistSprite, ulNbRings, 0x1fc);
R3_CHECK_OFFSET(AGO3_tdstFistSmoke, a2_ulOldest, 0x38);
_Static_assert(sizeof(AGO3_tdstFistSprite) == 512, "AGO3_tdstFistSprite");
_Static_assert(sizeof(AGO3_tdstTurningFistSprite) == 572, "AGO3_tdstTurningFistSprite");
_Static_assert(sizeof(AGO3_tdstFistSmoke) == 51264, "AGO3_tdstFistSmoke");
_Static_assert(sizeof(AGO3_tdstTurningFistSmoke) == 57264, "AGO3_tdstTurningFistSmoke");
#endif

/* Dessine les 6 points d'un anneau : V de 0 à 0,5 de la texture pour les points marqués « dessous », 0,5 à 1
 * sinon. Le matériau est relu à chaque sprite, comme l'original.
 * EN: Draws the 6 points of a ring: V from 0 to 0.5 of the texture for points marked "below", 0.5 to 1
 * otherwise. The material is reread for each sprite, like the original. */
static void AGO3_fn_vDrawFistRing(AGO3_tdstObject *p_stPart, AGO3_tdstFistSprite *p_stSprite, ubiU32 ulRing,
                                  MTH_tdxReal xSize, GLD_tdstViewportAttributes *p_stVpt)
{
    ubiU32 j;

    for (j = 0; j < AGO3_C_ulFistNbRingPoints; j++) {
        float *p_xPoint = &p_stSprite->a6_a6_stRings[ulRing][j].xX;

        if (p_stSprite->a6_bBelow[j] == 0)
            GLI_vDrawWorldSpriteWithUVs(p_xPoint, p_stPart->p_stMaterial, xSize, xSize, 0.0f, AGO3_C_xFistUVHalf,
                                        AGO3_C_xFistUVFull, AGO3_C_xFistUVFull, p_stVpt, AGO3_C_ulFistSpriteFlags);
        else
            GLI_vDrawWorldSpriteWithUVs(p_xPoint, p_stPart->p_stMaterial, xSize, xSize, 0.0f, 0.0f,
                                        AGO3_C_xFistUVFull, AGO3_C_xFistUVHalf, p_stVpt, AGO3_C_ulFistSpriteFlags);
    }
}

/* Pousse les points des anneaux 0 à ulNbRings : 0-2 de *p_stMoveA, 3-5 de *p_stMoveB
 * EN: Pushes the points of rings 0 to ulNbRings: 0-2 by *p_stMoveA, 3-5 by *p_stMoveB */
static void AGO3_fn_vMoveFistRings(AGO3_tdstFistSprite *p_stSprite, const AGO3_tdstCVector *p_stMoveA,
                                   const AGO3_tdstCVector *p_stMoveB)
{
    ubiU32 ulRing, j;

    for (ulRing = 0; ulRing < p_stSprite->ulNbRings + 1; ulRing++) {
        for (j = 0; j < AGO3_C_ulFistNbRingPoints; j++) {
            const AGO3_tdstCVector *p_stMove = j < AGO3_C_ulFistNbPointsA ? p_stMoveA : p_stMoveB;
            MTH3D_tdstVector *p_stPoint = &p_stSprite->a6_a6_stRings[ulRing][j];

            p_stPoint->xX = p_stPoint->xX + p_stMove->xX;
            p_stPoint->xY = p_stPoint->xY + p_stMove->xY;
            p_stPoint->xZ = p_stPoint->xZ + p_stMove->xZ;
        }
    }
}

/* Taille et transparence d'un sprite vivant à chaque trame (commun aux deux fumées ; bDoubleFade : extinction
 * doublée, AGO3_FistSmoke). Un sprite mort (transparence <= 0) sort de la file (le plus ancien
 * avance, modulo 64 : sic) mais sa transparence est quand même recalculée.
 * EN: Size and transparency of a living sprite at each frame (common to both smokes; bDoubleFade: doubled
 * fade-out, AGO3_FistSmoke). A dead sprite (transparency <= 0) leaves the queue (the oldest
 * advances, modulo 64: sic) but its transparency is recomputed anyway. */
static void AGO3_fn_vAgeFistSprite(ubiU32 *p_ulCount, ubiU32 *p_ulOldest, AGO3_tdstFistSprite *p_stSprite,
                                   ubiU32 bDoubleFade)
{
    if (!(p_stSprite->xAlpha > 0.0f)) {
        *p_ulCount = *p_ulCount - 1;
        *p_ulOldest = AGO3_M_FistNext(*p_ulOldest);
    } else {
        MTH_tdxReal xRandom = (MTH_tdxReal)rand();

        p_stSprite->xSize = R3_FMA(AGO3_C_xFistGrowSpeed * AGO_g_xFrameParam,
                                   AGO3_C_xFistGrowMin + AGO3_C_xFistGrowRange * xRandom / AGO3_C_xRandMax,
                                   p_stSprite->xSize);
    }
    if (AGO3_C_xFreshAlpha == p_stSprite->xAlpha) {
        p_stSprite->xAlpha = AGO3_C_xAlphaMax;
    } else {
        MTH_tdxReal xRandom = (MTH_tdxReal)rand();
        MTH_tdxReal xFade = AGO3_C_xFistFadeSpeed * AGO_g_xFrameParam;

        if (bDoubleFade)
            xFade = AGO3_C_xFistFadeFactor * xFade;
        p_stSprite->xAlpha = -R3_FMS(xFade, AGO3_C_xFistFadeMin + AGO3_C_xFistFadeRange * xRandom / AGO3_C_xRandMax,
                                     p_stSprite->xAlpha);
    }
}

/* 0x2c990 Display__14AGO3_FistSmokeFP27GLD_tdstViewportAttributes_ : dessine les sprites vivants de chaque côté,
 * du plus ancien au plus récent : l'anneau 0 puis les anneaux intermédiaires, en interpolant taille et
 * transparence vers celles du sprite précédent.
 * EN: Display__14AGO3_FistSmokeFP27GLD_tdstViewportAttributes_: draws the living sprites of each side,
 * from the oldest to the most recent: ring 0 then the intermediate rings, interpolating size and
 * transparency toward those of the previous sprite. */
void AGO3_FistSmoke_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstFistSmoke *p_stThis = (AGO3_tdstFistSmoke *)p_vThis;
    ubiU32 ulSide;

    for (ulSide = 0; ulSide < AGO3_C_ulFistNbSides; ulSide++) {
        AGO3_tdstFistSprite *p_stFirst = &p_stThis->a2_a50_stSprites[ulSide][0];
        AGO3_tdstFistSprite *p_stSprite;
        ubiU32 ulLeft = p_stThis->a2_ulCount[ulSide];
        ubiU32 ulIndex;
        MTH_tdxReal xAlpha, xSize;

        if (ulLeft == 0)
            continue;
        ulIndex = p_stThis->a2_ulOldest[ulSide];
        p_stSprite = p_stFirst + ulIndex;
        /* sic : taille et transparence lues sur le plus ancien sprite seulement ; les suivants héritent de la
         * valeur atteinte à la fin des anneaux du précédent (celle du sprite d'avant)
         * EN: sic: size and transparency read on the oldest sprite only; the following ones inherit the
         * value reached at the end of the previous one's rings (that of the sprite before) */
        xAlpha = p_stSprite->xAlpha;
        xSize = p_stSprite->xSize;
        while (ulLeft-- != 0) {
            GLI_vSetGlobalAlpha(xAlpha);
            if (xSize > 0.0f)
                AGO3_fn_vDrawFistRing(&p_stThis->stPart, p_stSprite, 0, xSize, p_stVpt);
            if (p_stSprite->ulNbRings != 0) {
                AGO3_tdstFistSprite *p_stPrev =
                    p_stFirst + (ulIndex == 0 ? AGO3_C_ulFistLastIndex : ulIndex - 1);
                MTH_tdxReal xNb = (MTH_tdxReal)p_stSprite->ulNbRings;
                MTH_tdxReal xAlphaStep = (p_stPrev->xAlpha - xAlpha) / xNb;
                MTH_tdxReal xSizeStep = (p_stPrev->xSize - xSize) / xNb;
                ubiU32 ulRing;

                for (ulRing = 1; ulRing < p_stSprite->ulNbRings + 1; ulRing++) {
                    xAlpha = xAlpha + xAlphaStep;
                    GLI_vSetGlobalAlpha(xAlpha);
                    xSize = xSize + xSizeStep;
                    if (xSize > 0.0f)
                        AGO3_fn_vDrawFistRing(&p_stThis->stPart, p_stSprite, ulRing, xSize, p_stVpt);
                }
            }
            ulIndex++;
            if (ulIndex == AGO3_C_ulFistNbSprites) {
                p_stSprite = p_stFirst;
                ulIndex = 0;
            } else {
                p_stSprite++;
            }
        }
    }
}

/* 0x2cc70 Process__14AGO3_FistSmokeFv : fait grossir, pâlir et dériver (C_Vector du sprite × 30 × trame) les
 * sprites vivants ; retire les sprites éteints ; l'objet meurt quand les deux côtés sont vides.
 * EN: Process__14AGO3_FistSmokeFv: makes the living sprites grow, fade and drift (sprite's C_Vector × 30 × frame);
 * removes the faded sprites; the object dies when both sides are empty. */
void AGO3_FistSmoke_vProcess(void *p_vThis)
{
    AGO3_tdstFistSmoke *p_stThis = (AGO3_tdstFistSmoke *)p_vThis;
    ubiU32 ulSide;

    for (ulSide = 0; ulSide < AGO3_C_ulFistNbSides; ulSide++) {
        AGO3_tdstFistSprite *p_stFirst = &p_stThis->a2_a50_stSprites[ulSide][0];
        AGO3_tdstFistSprite *p_stSprite;
        ubiU32 ulLeft = p_stThis->a2_ulCount[ulSide];
        ubiU32 ulIndex;
        MTH_tdxReal xMove;

        if (ulLeft == 0)
            continue;
        xMove = AGO3_C_xFistMoveSpeed * AGO_g_xFrameParam;
        ulIndex = p_stThis->a2_ulOldest[ulSide];
        p_stSprite = p_stFirst + ulIndex;
        while (ulLeft-- != 0) {
            AGO3_tdstCVector stMoveA, stMoveB;

            AGO3_fn_vAgeFistSprite(&p_stThis->a2_ulCount[ulSide], &p_stThis->a2_ulOldest[ulSide], p_stSprite, 1);
            stMoveA.xX = p_stSprite->a2_stSides[0].xX * xMove;
            stMoveA.xY = p_stSprite->a2_stSides[0].xY * xMove;
            stMoveA.xZ = p_stSprite->a2_stSides[0].xZ * xMove;
            stMoveA.xW = p_stSprite->a2_stSides[0].xW;
            stMoveB.xX = p_stSprite->a2_stSides[1].xX * xMove;
            stMoveB.xY = p_stSprite->a2_stSides[1].xY * xMove;
            stMoveB.xZ = p_stSprite->a2_stSides[1].xZ * xMove;
            stMoveB.xW = p_stSprite->a2_stSides[1].xW;
            AGO3_fn_vMoveFistRings(p_stSprite, &stMoveA, &stMoveB);
            ulIndex++;
            if (ulIndex == AGO3_C_ulFistNbSprites) {
                p_stSprite = p_stFirst;
                ulIndex = 0;
            } else {
                p_stSprite++;
            }
        }
    }
    if (p_stThis->a2_ulCount[0] == 0 && p_stThis->a2_ulCount[1] == 0) {
        AGO3_g_ulFistSmokeHandle = 0;
        p_stThis->stPart.bDead = 1;
    }
}

/* 0x2d760 DesInit__14AGO3_FistSmokeFv : vide les deux files, oublie la poignée de l'objet et le marque mort
 * EN: DesInit__14AGO3_FistSmokeFv: empties both queues, forgets the object's handle and marks it dead */
void AGO3_FistSmoke_vDesInit(void *p_vThis)
{
    AGO3_tdstFistSmoke *p_stThis = (AGO3_tdstFistSmoke *)p_vThis;

    p_stThis->a2_ulCount[1] = 0;
    p_stThis->a2_ulCount[0] = 0;
    p_stThis->a2_ulCurrent[1] = 0;
    p_stThis->a2_ulCurrent[0] = 0;
    p_stThis->a2_ulOldest[1] = 0;
    p_stThis->a2_ulOldest[0] = 0;
    AGO3_g_ulFistSmokeHandle = 0;
    p_stThis->stPart.bDead = 1;
}

/* 0x2d7c0 Display__21AGO3_TurningFistSmokeFP27GLD_tdstViewportAttributes_ : dessine les sprites de chaque côté,
 * du plus récent au plus ancien (indices modulo 50), chacun à sa taille et sa transparence.
 * EN: Display__21AGO3_TurningFistSmokeFP27GLD_tdstViewportAttributes_: draws the sprites of each side,
 * from the most recent to the oldest (indices modulo 50), each at its size and transparency. */
void AGO3_TurningFistSmoke_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstTurningFistSmoke *p_stThis = (AGO3_tdstTurningFistSmoke *)p_vThis;
    ubiU32 ulSide;

    for (ulSide = 0; ulSide < AGO3_C_ulFistNbSides; ulSide++) {
        AGO3_tdstTurningFistSprite *p_stFirst = &p_stThis->a2_a50_stSprites[ulSide][0];
        AGO3_tdstTurningFistSprite *p_stSprite;
        ubiU32 ulLeft = p_stThis->a2_ulCount[ulSide];
        ubiU32 ulIndex;

        if (ulLeft == 0)
            continue;
        ulIndex = (p_stThis->a2_ulCurrent[ulSide] + AGO3_C_ulFistNbSprites - 1) % AGO3_C_ulFistNbSprites;
        p_stSprite = p_stFirst + ulIndex;
        while (ulLeft-- != 0) {
            ubiU32 ulRing;

            GLI_vSetGlobalAlpha(p_stSprite->stSprite.xAlpha);
            AGO3_fn_vDrawFistRing(&p_stThis->stPart, &p_stSprite->stSprite, 0, p_stSprite->stSprite.xSize,
                                  p_stVpt);
            /* sic : anneaux 1 à ulNbSteps de la disposition d'AGO3_FistSmoke, jamais remplis par
             * AGO3_TurningFistSmoke_vInit (ses points intermédiaires sont dans a5_stSteps, jamais dessinés)
             * EN: sic: rings 1 to ulNbSteps of the AGO3_FistSmoke layout, never filled by
             * AGO3_TurningFistSmoke_vInit (its intermediate points are in a5_stSteps, never drawn) */
            for (ulRing = 1; ulRing < p_stSprite->stSprite.ulNbRings + 1; ulRing++)
                AGO3_fn_vDrawFistRing(&p_stThis->stPart, &p_stSprite->stSprite, ulRing,
                                      p_stSprite->stSprite.xSize, p_stVpt);
            if (ulIndex == 0) {
                p_stSprite = p_stFirst + (AGO3_C_ulFistNbSprites - 1);
                ulIndex = AGO3_C_ulFistNbSprites - 1;
            } else {
                p_stSprite--;
                ulIndex--;
            }
        }
    }
}

/* 0x2da30 Process__21AGO3_TurningFistSmokeFv : comme AGO3_FistSmoke_vProcess (extinction deux fois plus lente),
 * mais la dérive est modulée par 1 + cos(π/2 + π/2 × transparence / 255) = 1 - sin(π/2 × transparence / 255) :
 * nulle à 255, pleine à 0.
 * EN: Process__21AGO3_TurningFistSmokeFv: like AGO3_FistSmoke_vProcess (fade-out twice as slow),
 * but the drift is modulated by 1 + cos(π/2 + π/2 × transparency / 255) = 1 - sin(π/2 × transparency / 255):
 * zero at 255, full at 0. */
void AGO3_TurningFistSmoke_vProcess(void *p_vThis)
{
    AGO3_tdstTurningFistSmoke *p_stThis = (AGO3_tdstTurningFistSmoke *)p_vThis;
    ubiU32 ulSide;

    for (ulSide = 0; ulSide < AGO3_C_ulFistNbSides; ulSide++) {
        AGO3_tdstTurningFistSprite *p_stFirst = &p_stThis->a2_a50_stSprites[ulSide][0];
        AGO3_tdstTurningFistSprite *p_stSprite;
        ubiU32 ulLeft = p_stThis->a2_ulCount[ulSide];
        ubiU32 ulIndex;
        MTH_tdxReal xMove;

        if (ulLeft == 0)
            continue;
        xMove = AGO3_C_xFistMoveSpeed * AGO_g_xFrameParam;
        ulIndex = p_stThis->a2_ulOldest[ulSide];
        p_stSprite = p_stFirst + ulIndex;
        while (ulLeft-- != 0) {
            AGO3_tdstFistSprite *p_stData = &p_stSprite->stSprite;
            AGO3_tdstCVector stMoveA, stMoveB;
            ubiU32 ulAngle;
            MTH_tdxReal xFactor;

            AGO3_fn_vAgeFistSprite(&p_stThis->a2_ulCount[ulSide], &p_stThis->a2_ulOldest[ulSide], p_stData, 0);
            ulAngle = (ubiU32)R3_FloatToS32(AGO3_C_xCosTableScale *
                                            (AGO3_C_xHalfPi * (AGO3_C_xInv255 * p_stData->xAlpha)));
            xFactor = xMove * (1.0f + AGO3_g_p_xCosTable[(ulAngle + AGO3_C_ulCosTableQuarter) &
                                                         AGO3_C_ulCosTableMask]);
            stMoveA.xX = p_stData->a2_stSides[0].xX * xFactor;
            stMoveA.xY = p_stData->a2_stSides[0].xY * xFactor;
            stMoveA.xZ = p_stData->a2_stSides[0].xZ * xFactor;
            stMoveA.xW = p_stData->a2_stSides[0].xW;
            stMoveB.xX = p_stData->a2_stSides[1].xX * xFactor;
            stMoveB.xY = p_stData->a2_stSides[1].xY * xFactor;
            stMoveB.xZ = p_stData->a2_stSides[1].xZ * xFactor;
            stMoveB.xW = p_stData->a2_stSides[1].xW;
            /* sic : anneaux 1 à 5 de la disposition d'AGO3_FistSmoke (voir le Display)
             * EN: sic: rings 1 to 5 of the AGO3_FistSmoke layout (see Display) */
            AGO3_fn_vMoveFistRings(p_stData, &stMoveA, &stMoveB);
            ulIndex++;
            if (ulIndex == AGO3_C_ulFistNbSprites) {
                p_stSprite = p_stFirst;
                ulIndex = 0;
            } else {
                p_stSprite++;
            }
        }
    }
    if (p_stThis->a2_ulCount[0] == 0 && p_stThis->a2_ulCount[1] == 0) {
        AGO3_g_p_vTurningFistSmoke = NULL;
        p_stThis->stPart.bDead = 1;
    }
}

/* ======================================================================================================
 * Ondes des poings (AGO3_WaveEnvelopedFist, AGO3_WaveEnvelopedFist2)
 * ======================================================================================================
 * EN: ======================================================================================================
 * Fist waves (AGO3_WaveEnvelopedFist, AGO3_WaveEnvelopedFist2)
 * ====================================================================================================== */

#define AGO3_C_ulWaveNbSides 2
#define AGO3_C_ulWaveNbEntries 64
#define AGO3_C_ulWaveIndexMask 63
#define AGO3_C_ulWaveMaxSteps 10              /* points intermédiaires entre deux entrées
                                               * EN: intermediate points between two entries */
#define AGO3_C_xWaveStepsRound 0.5f
#define AGO3_C_xWaveSizeTableScale 50.0f      /* transparence 255 -> 0 : indice 0 -> 50 de la table des tailles
                                               * EN: transparency 255 -> 0: index 0 -> 50 of the size table */
#define AGO3_C_ulWaveSizeTableLast 50
#define AGO3_C_ulWaveSpriteFlags 0
/* AGO3_WaveEnvelopedFist2 */
#define AGO3_C_xWave2StepsFactor 4.0f
#define AGO3_C_xWave2FadeSpeed 1000.0f
#define AGO3_C_xWave2StartAlpha 191.0f
/* AGO3_WaveEnvelopedFist */
#define AGO3_C_xWave1StepsFactor 2.0f
#define AGO3_C_xWave1FadeSpeed 750.0f
#define AGO3_C_xWave1StartAlpha 255.0f

/* Profil de taille d'une onde (code+0x295c60, entiers), indicé par 50 × (255 - transparence) / 255
 * EN: Size profile of a wave (code+0x295c60, integers), indexed by 50 × (255 - transparency) / 255 */
static const ubiS32 AGO3_a51_lWaveSizeProfile[AGO3_C_ulWaveSizeTableLast + 1] = {
    11, 28, 36, 44, 49, 53, 56, 58, 60, 61, 62, 63, 63, 63, 63, 63, 62, 60, 59, 57, 54, 51, 47, 43, 40, 36,
    32, 29, 26, 23, 20, 17, 15, 14, 12, 10, 9,  8,  7,  7,  6,  4,  4,  3,  3,  2,  2,  1,  1,  0,  0};

/* Entrée d'une onde (vue d'AGO3_tdstWaveFistEntry d'ago.h, complétée)
 * EN: Entry of a wave (view of AGO3_tdstWaveFistEntry of ago.h, completed) */
typedef struct AGO3_tdstWaveEntry {
    MTH_tdxReal xSize;                        /* +0x00 (xSpeed d'ago.h) | EN: +0x00 (xSpeed of ago.h) */
    MTH_tdxReal xAlpha;                       /* +0x04 300 à l'ajout (xUnknown04 d'ago.h)
                                               * EN: +0x04 300 at add time (xUnknown04 of ago.h) */
    MTH3D_tdstVector stPosition;              /* +0x08 */
    MTH3D_tdstVector stOrtho1;                /* +0x14 } plan du sprite (AGO3_WaveEnvelopedFist)
                                               * EN: +0x14 } sprite plane (AGO3_WaveEnvelopedFist) */
    MTH3D_tdstVector stOrtho2;                /* +0x20 } */
    ubiU32 ulNbSteps;                         /* +0x2c points intermédiaires vers l'entrée précédente (0 à 10)
                                               * EN: +0x2c intermediate points toward the previous entry (0 to 10) */
    MTH3D_tdstVector a10_stSteps[AGO3_C_ulWaveMaxSteps]; /* +0x30 */
} AGO3_tdstWaveEntry;

typedef struct AGO3_tdstWaveFist {
    AGO3_tdstObject stPart;
    MTH_tdxReal xSpeed;                       /* +0x20 taille de base des ondes (supposé)
                                               * EN: +0x20 base size of the waves (assumed) */
    MTH3D_tdstVector a2_stLastPosition[AGO3_C_ulWaveNbSides]; /* +0x24 dernier point reçu de chaque côté
                                                               * EN: +0x24 last point received on each side */
    ubiU32 a2_ulCount[AGO3_C_ulWaveNbSides];  /* +0x3c entrées vivantes | EN: +0x3c living entries */
    ubiU32 a2_ulCurrent[AGO3_C_ulWaveNbSides]; /* +0x44 prochaine entrée (Init) | EN: +0x44 next entry (Init) */
    ubiU32 a2_ulOldest[AGO3_C_ulWaveNbSides]; /* +0x4c plus ancienne entrée vivante | EN: +0x4c oldest living entry */
    ubiU32 a2_ulColor[AGO3_C_ulWaveNbSides];  /* +0x54 couleur ARGB | EN: +0x54 ARGB color */
    AGO3_tdstWaveEntry a2_a64_stEntries[AGO3_C_ulWaveNbSides][AGO3_C_ulWaveNbEntries]; /* +0x5c */
} AGO3_tdstWaveFist;

#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstWaveFist, a2_ulOldest, 0x4c);
R3_CHECK_OFFSET(AGO3_tdstWaveFist, a2_a64_stEntries, 0x5c);
_Static_assert(sizeof(AGO3_tdstWaveEntry) == 168, "AGO3_tdstWaveEntry");
_Static_assert(sizeof(AGO3_tdstWaveFist) == 21596, "AGO3_tdstWaveFist");
#endif

/* Indice du profil de taille pour une transparence | EN: Size profile index for a transparency */
static ubiU32 AGO3_fn_ulWaveProfileIndex(MTH_tdxReal xAlpha)
{
    return (ubiU32)R3_FloatToS32(AGO3_C_xInv255 * (AGO3_C_xWaveSizeTableScale * (AGO3_C_xAlphaMax - xAlpha)));
}

/* Process commun aux deux ondes : points intermédiaires de la dernière entrée de chaque côté (vers l'entrée
 * précédente, depuis le dernier point reçu), puis extinction et taille des entrées vivantes ; l'objet meurt
 * (et sa poignée est oubliée) quand les deux côtés sont vides. Les entrées éteintes sont retirées par
 * Display.
 * EN: Process common to both waves: intermediate points of the last entry of each side (toward the previous
 * entry, from the last point received), then fade-out and size of the living entries; the object dies
 * (and its handle is forgotten) when both sides are empty. Faded entries are removed by
 * Display. */
static void AGO3_fn_vProcessWaveFist(AGO3_tdstWaveFist *p_stThis, MTH_tdxReal xStepsFactor, MTH_tdxReal xFadeSpeed,
                                     MTH_tdxReal xStartAlpha, ubiU32 *p_ulHandle)
{
    ubiU32 ulSide;

    for (ulSide = 0; ulSide < AGO3_C_ulWaveNbSides; ulSide++) {
        AGO3_tdstWaveEntry *p_stFirst = &p_stThis->a2_a64_stEntries[ulSide][0];
        AGO3_tdstWaveEntry *p_stEntry;
        ubiU32 ulCount = p_stThis->a2_ulCount[ulSide];
        ubiU32 ulLast, ulIndex, n;

        if (ulCount == 0)
            continue;
        ulLast = (p_stThis->a2_ulCurrent[ulSide] + AGO3_C_ulWaveIndexMask) & AGO3_C_ulWaveIndexMask;
        p_stEntry = p_stFirst + ulLast;
        if (ulCount > 1) {
            AGO3_tdstWaveEntry *p_stPrev = p_stFirst + ((ulLast + AGO3_C_ulWaveIndexMask) & AGO3_C_ulWaveIndexMask);
            ubiU32 ulNb = (ubiU32)R3_FloatToS32(AGO3_C_xWaveStepsRound + xStepsFactor * AGO_g_xFrameParam /
                                                GAM_g_stEngineStructure.xFrameLength) - 1;
            MTH_tdxReal xDX, xDY, xDZ, xInc, xT;
            ubiU32 k;

            p_stEntry->ulNbSteps = ulNb;
            if (ulNb > AGO3_C_ulWaveMaxSteps)
                p_stEntry->ulNbSteps = AGO3_C_ulWaveMaxSteps;
            xInc = 1.0f / (MTH_tdxReal)(p_stEntry->ulNbSteps + 1);
            xDX = p_stPrev->stPosition.xX - p_stThis->a2_stLastPosition[ulSide].xX;
            xDY = p_stPrev->stPosition.xY - p_stThis->a2_stLastPosition[ulSide].xY;
            xDZ = p_stPrev->stPosition.xZ - p_stThis->a2_stLastPosition[ulSide].xZ;
            xT = xInc;
            for (k = 0; k < p_stEntry->ulNbSteps; k++) {
                p_stEntry->a10_stSteps[k].xX = R3_FMA(xDX, xT, p_stThis->a2_stLastPosition[ulSide].xX);
                p_stEntry->a10_stSteps[k].xY = R3_FMA(xDY, xT, p_stThis->a2_stLastPosition[ulSide].xY);
                p_stEntry->a10_stSteps[k].xZ = R3_FMA(xDZ, xT, p_stThis->a2_stLastPosition[ulSide].xZ);
                xT = xT + xInc;
            }
        }

        ulIndex = p_stThis->a2_ulOldest[ulSide];
        p_stEntry = p_stFirst + ulIndex;
        for (n = ulCount; n != 0; n--) {
            MTH_tdxReal xAlpha;

            if (AGO3_C_xFreshAlpha == p_stEntry->xAlpha)
                p_stEntry->xAlpha = xStartAlpha;
            else
                p_stEntry->xAlpha = -R3_FMS(xFadeSpeed, AGO_g_xFrameParam, p_stEntry->xAlpha);
            xAlpha = p_stEntry->xAlpha;
            if (!(xAlpha > 0.0f) || xAlpha > AGO3_C_xAlphaMax) {
                p_stEntry->xSize = 0.0f;
                p_stEntry->xAlpha = 0.0f;
            } else {
                p_stEntry->xSize =
                    p_stThis->xSpeed * (MTH_tdxReal)AGO3_a51_lWaveSizeProfile[AGO3_fn_ulWaveProfileIndex(xAlpha)];
            }
            ulIndex++;
            if (ulIndex == AGO3_C_ulWaveNbEntries) {
                p_stEntry = p_stFirst;
                ulIndex = 0;
            } else {
                p_stEntry++;
            }
        }
    }
    if (p_stThis->a2_ulCount[0] == 0 && p_stThis->a2_ulCount[1] == 0) {
        *p_ulHandle = 0;
        p_stThis->stPart.bDead = 1;
    }
}

/* DesInit commun : vide les deux files, oublie la poignée et marque l'objet mort
 * EN: Common DesInit: empties both queues, forgets the handle and marks the object dead */
static void AGO3_fn_vDesInitWaveFist(AGO3_tdstWaveFist *p_stThis, ubiU32 *p_ulHandle)
{
    p_stThis->a2_ulCount[1] = 0;
    p_stThis->a2_ulCount[0] = 0;
    p_stThis->a2_ulCurrent[1] = 0;
    p_stThis->a2_ulCurrent[0] = 0;
    p_stThis->a2_ulOldest[1] = 0;
    p_stThis->a2_ulOldest[0] = 0;
    *p_ulHandle = 0;
    p_stThis->stPart.bDead = 1;
}

/* 0x2ea40 Display__23AGO3_WaveEnvelopedFist2FP27GLD_tdstViewportAttributes_ : dessine les entrées vivantes de
 * chaque côté (sprite face caméra de la couleur du côté) et leurs points intermédiaires, dont la transparence va
 * de celle de l'entrée vers celle de la précédente (300 compté 191) ; retire les entrées éteintes.
 * EN: Display__23AGO3_WaveEnvelopedFist2FP27GLD_tdstViewportAttributes_: draws the living entries of
 * each side (camera-facing sprite of the side's color) and their intermediate points, whose transparency goes
 * from that of the entry toward that of the previous one (300 counted as 191); removes faded entries. */
void AGO3_WaveEnvelopedFist2_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstWaveFist *p_stThis = (AGO3_tdstWaveFist *)p_vThis;
    ubiU32 ulSide;

    for (ulSide = 0; ulSide < AGO3_C_ulWaveNbSides; ulSide++) {
        AGO3_tdstWaveEntry *p_stFirst = &p_stThis->a2_a64_stEntries[ulSide][0];
        AGO3_tdstWaveEntry *p_stEntry;
        ubiU32 ulLeft = p_stThis->a2_ulCount[ulSide];
        ubiU32 ulIndex;

        if (ulLeft == 0)
            continue;
        ulIndex = p_stThis->a2_ulOldest[ulSide];
        p_stEntry = p_stFirst + ulIndex;
        while (ulLeft-- != 0) {
            if (!(p_stEntry->xAlpha > 0.0f)) {
                p_stThis->a2_ulCount[ulSide] = p_stThis->a2_ulCount[ulSide] - 1;
                p_stThis->a2_ulOldest[ulSide] = (p_stThis->a2_ulOldest[ulSide] + 1) & AGO3_C_ulWaveIndexMask;
            } else {
                GLI_vSetGlobalAlpha(p_stEntry->xAlpha);
                GLI_vDrawWorldSpriteColor(&p_stEntry->stPosition.xX, p_stThis->stPart.p_stMaterial,
                                          p_stEntry->xSize, p_stEntry->xSize, p_stVpt, AGO3_C_ulWaveSpriteFlags,
                                          p_stThis->a2_ulColor[ulSide]);
            }
            /* les points intermédiaires d'une entrée éteinte sont encore dessinés
             * EN: the intermediate points of a faded entry are still drawn */
            if (p_stEntry->ulNbSteps != 0) {
                AGO3_tdstWaveEntry *p_stPrev = p_stFirst + (ulIndex == 0 ? AGO3_C_ulWaveIndexMask : ulIndex - 1);
                MTH_tdxReal xPrevAlpha = p_stPrev->xAlpha, xAlpha = p_stEntry->xAlpha, xStep;
                ubiU32 k;

                if (AGO3_C_xFreshAlpha == xPrevAlpha)
                    xPrevAlpha = AGO3_C_xWave2StartAlpha;
                if (AGO3_C_xFreshAlpha == xAlpha)
                    xAlpha = AGO3_C_xWave2StartAlpha;
                xStep = (1.0f / (MTH_tdxReal)(p_stEntry->ulNbSteps + 1)) * (xPrevAlpha - xAlpha);
                for (k = 0; k < p_stEntry->ulNbSteps; k++) {
                    /* indice pris avant l'avancée de la transparence, borné à 50 (non signé)
                     * EN: index taken before the transparency advances, capped at 50 (unsigned) */
                    ubiU32 ulProfile = AGO3_fn_ulWaveProfileIndex(xAlpha);
                    MTH_tdxReal xSize;

                    if (ulProfile > AGO3_C_ulWaveSizeTableLast)
                        ulProfile = AGO3_C_ulWaveSizeTableLast;
                    xAlpha = xAlpha + xStep;
                    xSize = p_stThis->xSpeed * (MTH_tdxReal)AGO3_a51_lWaveSizeProfile[ulProfile];
                    GLI_vSetGlobalAlpha(xAlpha);
                    GLI_vDrawWorldSpriteColor(&p_stEntry->a10_stSteps[k].xX, p_stThis->stPart.p_stMaterial, xSize,
                                              xSize, p_stVpt, AGO3_C_ulWaveSpriteFlags, p_stThis->a2_ulColor[ulSide]);
                }
            }
            ulIndex++;
            if (ulIndex == AGO3_C_ulWaveNbEntries) {
                p_stEntry = p_stFirst;
                ulIndex = 0;
            } else {
                p_stEntry++;
            }
        }
    }
}

/* 0x2ecd0 Process__23AGO3_WaveEnvelopedFist2Fv : points intermédiaires (4 × trame / durée moteur), extinction de
 * 1000 par unité de trame, taille d'après le profil ; l'objet meurt quand les deux côtés sont vides.
 * EN: Process__23AGO3_WaveEnvelopedFist2Fv: intermediate points (4 × frame / engine duration), fade-out of
 * 1000 per unit of frame, size from the profile; the object dies when both sides are empty. */
void AGO3_WaveEnvelopedFist2_vProcess(void *p_vThis)
{
    AGO3_fn_vProcessWaveFist((AGO3_tdstWaveFist *)p_vThis, AGO3_C_xWave2StepsFactor, AGO3_C_xWave2FadeSpeed,
                             AGO3_C_xWave2StartAlpha, &AGO3_g_ulWaveEnvelopedFist2Handle);
}

/* 0x2f1b0 DesInit__23AGO3_WaveEnvelopedFist2Fv : vide les files, oublie la poignée, marque l'objet mort
 * EN: DesInit__23AGO3_WaveEnvelopedFist2Fv: empties the queues, forgets the handle, marks the object dead */
void AGO3_WaveEnvelopedFist2_vDesInit(void *p_vThis)
{
    AGO3_fn_vDesInitWaveFist((AGO3_tdstWaveFist *)p_vThis, &AGO3_g_ulWaveEnvelopedFist2Handle);
}

/* 0x2f220 Display__22AGO3_WaveEnvelopedFistFP27GLD_tdstViewportAttributes_ : comme celui d'AGO3_WaveEnvelopedFist2,
 * mais sprites plans orientés par les deux vecteurs de l'entrée, 300 compté 255, transparence avancée avant de
 * choisir la taille (indice non borné), et une entrée éteinte voit sa transparence remise à 0.
 * EN: Display__22AGO3_WaveEnvelopedFistFP27GLD_tdstViewportAttributes_: like that of AGO3_WaveEnvelopedFist2,
 * but planar sprites oriented by the entry's two vectors, 300 counted as 255, transparency advanced before
 * choosing the size (unbounded index), and a faded entry has its transparency reset to 0. */
void AGO3_WaveEnvelopedFist_vDisplay(void *p_vThis, GLD_tdstViewportAttributes *p_stVpt)
{
    AGO3_tdstWaveFist *p_stThis = (AGO3_tdstWaveFist *)p_vThis;
    ubiU32 ulSide;

    for (ulSide = 0; ulSide < AGO3_C_ulWaveNbSides; ulSide++) {
        AGO3_tdstWaveEntry *p_stFirst = &p_stThis->a2_a64_stEntries[ulSide][0];
        AGO3_tdstWaveEntry *p_stEntry;
        ubiU32 ulLeft = p_stThis->a2_ulCount[ulSide];
        ubiU32 ulIndex;

        if (ulLeft == 0)
            continue;
        ulIndex = p_stThis->a2_ulOldest[ulSide];
        p_stEntry = p_stFirst + ulIndex;
        while (ulLeft-- != 0) {
            if (!(p_stEntry->xAlpha > 0.0f)) {
                p_stThis->a2_ulCount[ulSide] = p_stThis->a2_ulCount[ulSide] - 1;
                p_stThis->a2_ulOldest[ulSide] = (p_stThis->a2_ulOldest[ulSide] + 1) & AGO3_C_ulWaveIndexMask;
                p_stEntry->xAlpha = 0.0f;
            } else {
                GLI_vSetGlobalAlpha(p_stEntry->xAlpha);
                GLI_vDrawWorldOrthoPlanarSpriteColor(&p_stEntry->stPosition.xX, p_stThis->stPart.p_stMaterial,
                                                     p_stEntry->xSize, p_stEntry->xSize, p_stVpt,
                                                     AGO3_C_ulWaveSpriteFlags, &p_stEntry->stOrtho1,
                                                     &p_stEntry->stOrtho2, p_stThis->a2_ulColor[ulSide]);
            }
            if (p_stEntry->ulNbSteps != 0) {
                AGO3_tdstWaveEntry *p_stPrev = p_stFirst + (ulIndex == 0 ? AGO3_C_ulWaveIndexMask : ulIndex - 1);
                MTH_tdxReal xPrevAlpha = p_stPrev->xAlpha, xAlpha = p_stEntry->xAlpha, xStep;
                ubiU32 k;

                if (AGO3_C_xFreshAlpha == xPrevAlpha)
                    xPrevAlpha = AGO3_C_xWave1StartAlpha;
                if (AGO3_C_xFreshAlpha == xAlpha)
                    xAlpha = AGO3_C_xWave1StartAlpha;
                xStep = (1.0f / (MTH_tdxReal)(p_stEntry->ulNbSteps + 1)) * (xPrevAlpha - xAlpha);
                for (k = 0; k < p_stEntry->ulNbSteps; k++) {
                    MTH_tdxReal xSize;

                    xAlpha = xAlpha + xStep;
                    /* indice non borné : transparences de 0 à 255 en pratique (Process)
                     * EN: unbounded index: transparencies from 0 to 255 in practice (Process) */
                    xSize = p_stThis->xSpeed *
                            (MTH_tdxReal)AGO3_a51_lWaveSizeProfile[AGO3_fn_ulWaveProfileIndex(xAlpha)];
                    GLI_vSetGlobalAlpha(xAlpha);
                    GLI_vDrawWorldOrthoPlanarSpriteColor(&p_stEntry->a10_stSteps[k].xX, p_stThis->stPart.p_stMaterial,
                                                         xSize, xSize, p_stVpt, AGO3_C_ulWaveSpriteFlags,
                                                         &p_stEntry->stOrtho1, &p_stEntry->stOrtho2,
                                                         p_stThis->a2_ulColor[ulSide]);
                }
            }
            ulIndex++;
            if (ulIndex == AGO3_C_ulWaveNbEntries) {
                p_stEntry = p_stFirst;
                ulIndex = 0;
            } else {
                p_stEntry++;
            }
        }
    }
}

/* 0x2f4c0 Process__22AGO3_WaveEnvelopedFistFv : comme celui d'AGO3_WaveEnvelopedFist2, avec 2 × trame / durée
 * moteur points intermédiaires, une extinction de 750 et 300 ramené à 255.
 * EN: Process__22AGO3_WaveEnvelopedFistFv: like that of AGO3_WaveEnvelopedFist2, with 2 × frame / engine
 * duration intermediate points, a fade-out of 750 and 300 brought back to 255. */
void AGO3_WaveEnvelopedFist_vProcess(void *p_vThis)
{
    AGO3_fn_vProcessWaveFist((AGO3_tdstWaveFist *)p_vThis, AGO3_C_xWave1StepsFactor, AGO3_C_xWave1FadeSpeed,
                             AGO3_C_xWave1StartAlpha, &AGO3_g_ulWaveEnvelopedFistHandle);
}

/* 0x2f9b0 DesInit__22AGO3_WaveEnvelopedFistFv : vide les files, oublie la poignée, marque l'objet mort
 * EN: DesInit__22AGO3_WaveEnvelopedFistFv: empties the queues, forgets the handle, marks the object dead */
void AGO3_WaveEnvelopedFist_vDesInit(void *p_vThis)
{
    AGO3_fn_vDesInitWaveFist((AGO3_tdstWaveFist *)p_vThis, &AGO3_g_ulWaveEnvelopedFistHandle);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
void *AGO3_g_p_vTurningFistSmoke;   /* données+0x16950c */
ubiU32 AGO3_g_ulFistSmokeHandle;   /* données+0x169508 */
ubiU32 AGO3_g_ulWaveEnvelopedFist2Handle;   /* données+0x169578 */
ubiU32 AGO3_g_ulWaveEnvelopedFistHandle;   /* données+0x16957c */
#endif /* R3_NATIVE */
