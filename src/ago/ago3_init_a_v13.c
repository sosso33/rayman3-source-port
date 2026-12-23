/*
 * ago3_init_a_v13.c — AGO3, vague 13 (lot ago3_a) : méthodes Init, constructeurs et destructeurs de classes C++
 * AGO3, écrites en C avec « this » en premier paramètre (nom lisible AGO3_<Classe>_<préfixe><Méthode>, nom décoré
 * en commentaire). Elles sont appelées par AGO3_vAddPart (src/ago/ago_v12.c), qui alloue l'objet dans un bloc
 * AGO2_MEM, le construit puis l'initialise. Prototypes : ago.h. Globales : src/ago/globals.tsv.
 *
 * Les structures ci-dessous sont des vues des objets (disposition de la version Mac, 32 bits), déduites des
 * accès de ces fonctions et des constructeurs en ligne d'AGO3_vAddPart ; les champs dont le rôle est inconnu
 * gardent leur décalage dans leur nom.
 *
 * EN: ago3_init_a_v13.c — AGO3, wave 13 (batch ago3_a): Init methods, constructors and destructors of AGO3 C++
 * classes, written in C with "this" as first parameter (readable name AGO3_<Class>_<prefix><Method>, mangled name
 * in a comment). They are called by AGO3_vAddPart (src/ago/ago_v12.c), which allocates the object in an
 * AGO2_MEM block, constructs it then initializes it. Prototypes: ago.h. Globals: src/ago/globals.tsv.
 *
 * The structures below are views of the objects (Mac version layout, 32 bits), deduced from the
 * accesses of these functions and of the inline constructors of AGO3_vAddPart; fields whose role is unknown
 * keep their offset in their name.
 */
#include "ago.h"
#include "../platform/r3_port.h"

extern MTH_tdxReal GLI_g_xCurrentTime;
extern ubiS8 AGO_g_bUseCustomIconUVs;
extern MTH_tdxReal AGO_g_a2_xIconUV1[3];
extern MTH_tdxReal AGO_g_a2_xIconUV2[3];
extern MTH_tdxReal AGO_g_xUnknown28cb4;
extern void *AGO_g_p_vCustomIconMaterial;
extern MTH_tdxReal *AGO3_g_p_xCosTable;
extern AGO3_tdstVTable AGO3_g_stVtblPart;
extern AGO3_tdstVTable AGO3_g_stVtblCustomRipple;
extern AGO3_tdstVTable AGO3_g_stVtblSphericalRadiance;
extern AGO3_tdstVTable AGO3_g_stVtblHurricaneUpper;

/* ---- fonctions d'autres modules ---- | EN: ---- functions of other modules ---- */
ubiU32 AGO2_MEM_Alloc(ubiU32 ulSize);
void AGO3_vAddPart(ubiU32 ulType, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2, void *p_stMaterial,
                   MTH_tdxReal xSize, MTH3D_tdstVector *p_stPos3, MTH3D_tdstVector *p_stPos4, void *p_stMaterial2,
                   MTH_tdxReal xSize2);
void AGO_Define_OrthogonalVectorsV1Flat(MTH3D_tdstVector *p_stV1, MTH3D_tdstVector *p_stV2,
                                        MTH3D_tdstVector *p_stV3);
void GLI_fn_vApplyAddColorToMaterial(struct GLI_tdstMaterial_ *p_stMat);

#define AGO3_C_ulTypeChain 20                 /* type d'effet AGO3_Chain (AGO3_vAddPart)
                                               * EN: effect type AGO3_Chain (AGO3_vAddPart) */

/* Réels de la table code+0x296304 | EN: Floats of the table code+0x296304 */
#define AGO3_C_xRandMax 32767.0f
#define AGO3_C_xAlphaMax 255.0f
#define AGO3_C_xTwoPi 6.2831854820251465f
#define AGO3_C_xCosTableScale 81.4873275756836f /* 512 / 2π : radians -> indice de AGO3_g_p_xCosTable
                                                 * EN: 512 / 2π: radians -> index of AGO3_g_p_xCosTable */
#define AGO3_C_ulCosTableMask 511u
#define AGO3_C_lCosQuarterTurn 128            /* cos(θ + π/2) = -sin θ */

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature.
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation. */
static ubiU32 AGO3_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Réel tiré au hasard : xMin + xRange × rand() / 32767 | EN: Float drawn at random: xMin + xRange × rand() / 32767 */
static MTH_tdxReal AGO3_fn_xRandom(MTH_tdxReal xMin, MTH_tdxReal xRange)
{
    return xMin + xRange * (MTH_tdxReal)rand() / AGO3_C_xRandMax;
}

/* Champs de la base AGO3_Part posés par les Init : vivant, position, 1, matériau, heure de création
 * EN: Fields of the AGO3_Part base set by the Inits: alive, position, 1, material, creation time */
static void AGO3_fn_vInitPart(AGO3_tdstObject *p_stPart, MTH3D_tdstVector *p_stPos, void *p_stMaterial)
{
    p_stPart->bDead = 0;
    p_stPart->stPosition.xX = p_stPos->xX;
    p_stPart->stPosition.xY = p_stPos->xY;
    p_stPart->stPosition.xZ = p_stPos->xZ;
    p_stPart->xUnknown10 = 1.0f;
    p_stPart->p_stMaterial = (AGO_tdstMaterial_ *)p_stMaterial;
    p_stPart->xBirthTime = GLI_g_xCurrentTime;
}

/* ==== Destructeurs des éléments de tableaux (appelés par __construct_array en cas d'exception, et par
 * __destroy_arr) : rendent this ; drapeaux (entier court, étendu par l'appelé comme sous CodeWarrior) > 0 :
 * libérer aussi le bloc =====================================================================================
 * EN: ==== Destructors of array elements (called by __construct_array in case of an exception, and by
 * __destroy_arr): return this; flags (short integer, extended by the callee as under CodeWarrior) > 0:
 * also free the block ====================================================================================== */

#define AGO3_C_ulFSNbSides 2                 /* objets C_Vector de chaque AGO3_FS_SpriteData
                                              * EN: C_Vector objects of each AGO3_FS_SpriteData */

/* 0x241f0 __dt__23AGO3Smoke_InternalData_Fv : destructeur d'AGO3Smoke_InternalData_ (rien à détruire)
 * EN: __dt__23AGO3Smoke_InternalData_Fv: destructor of AGO3Smoke_InternalData_ (nothing to destroy) */
void *__dt__23AGO3Smoke_InternalData_Fv(void *p_vThis, ubiS32 lFlags)
{
    if (p_vThis != NULL && (ubiS16)lFlags > 0)
        R3_Delete(p_vThis);
    return p_vThis;
}

/* 0x242b0 __dt__18AGO3_FS_SpriteDataFv : destructeur d'AGO3_FS_SpriteData (détruit ses deux C_Vector)
 * EN: __dt__18AGO3_FS_SpriteDataFv: destructor of AGO3_FS_SpriteData (destroys its two C_Vector) */
void *__dt__18AGO3_FS_SpriteDataFv(void *p_vThis, ubiS32 lFlags)
{
    AGO3_tdstFSSpriteData *p_stThis = (AGO3_tdstFSSpriteData *)p_vThis;

    if (p_stThis != NULL) {
        R3_DestroyArray(p_stThis->a2_stSides, (void *)__dt__8C_VectorFv, sizeof(AGO3_tdstCVector),
                        AGO3_C_ulFSNbSides);
        if ((ubiS16)lFlags > 0)
            R3_Delete(p_stThis);
    }
    return p_vThis;
}

/* ==== AGO3_LinkChainComputing : chaîne entre deux points, faite de maillons AGO3_Chain ==================
 * EN: ==== AGO3_LinkChainComputing: chain between two points, made of AGO3_Chain links ======================= */

#define AGO3_C_ulLinkChainNbPoints 100
#define AGO3_C_ulLinkChainNbPoints2 50
#define AGO3_C_xLinkChainLinksPerUnit 2.0f    /* nombre de maillons par unité de longueur
                                               * EN: number of links per unit of length */
#define AGO3_C_xLinkChainSagFactor -0.5f      /* flèche de la chaîne (parabole) | EN: sag of the chain (parabola) */
#define AGO3_C_xLinkChainEndKeep 0.1f         /* lissage de l'extrémité : 10 % de l'ancienne, 90 % de la nouvelle
                                               * EN: smoothing of the end: 10% of the old, 90% of the new */
#define AGO3_C_xLinkChainEndNew 0.9f
#define AGO3_C_xLinkChainStepMin 2.0f         /* pas entre deux points du tracé ondulé : 2 ou 3 maillons
                                               * EN: step between two points of the wavy path: 2 or 3 links */
#define AGO3_C_xLinkChainFallMin 0.2f         /* décroissance des amplitudes du tracé ondulé
                                               * EN: decay of the amplitudes of the wavy path */
#define AGO3_C_xLinkChainFallRange 0.2f

typedef struct AGO3_tdstLinkChain {
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH3D_tdstVector a2_stEnds[2];            /* +0x20 extrémité lissée ([1] : taille négative) (supposé)
                                               * EN: +0x20 smoothed end ([1]: negative size) (assumed) */
    ubiU32 ulUnknown38;                       /* +0x38 1 à chaque Init | EN: +0x38 1 at each Init */
    ubiU32 ulUnknown3c;                       /* +0x3c */
    ubiU32 bCustom;                           /* +0x40 UV d'icône imposées à l'Init : points du tracé gardés
                                               * EN: +0x40 icon UVs imposed at Init: path points kept */
    void *p_vMaterial2;                       /* +0x44 AGO_g_p_vCustomIconMaterial */
    MTH3D_tdstVector a_stPoints[AGO3_C_ulLinkChainNbPoints];   /* +0x48 extrémités des maillons | EN: +0x48 link ends */
    MTH3D_tdstVector a_stPoints2[AGO3_C_ulLinkChainNbPoints2]; /* +0x4f8 tracé ondulé (supposé)
                                                                * EN: +0x4f8 wavy path (assumed) */
    ubiU32 ulNbLinks;                         /* +0x750 */
    ubiU32 ulNbPoints2;                       /* +0x754 */
    MTH_tdxReal xCustomU1;                    /* +0x758 AGO_g_a2_xIconUV1[0] */
    MTH_tdxReal xUnknown75c;                  /* +0x75c 0 sans UV imposées | EN: +0x75c 0 without imposed UVs */
    ubiU32 bCustomU1;                         /* +0x760 AGO_g_a2_xIconUV1[0] non nul
                                               * EN: +0x760 AGO_g_a2_xIconUV1[0] non-zero */
} AGO3_tdstLinkChain;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstLinkChain, a_stPoints2, 0x4f8);
R3_CHECK_OFFSET(AGO3_tdstLinkChain, xUnknown75c, 0x75c);
_Static_assert(sizeof(AGO3_tdstLinkChain) == 1892, "AGO3_tdstLinkChain");
#endif

/* Tracé ondulé (UV imposées) : à partir du premier point, avance de 2 ou 3 maillons au hasard et range un point
 * écarté de l'axe des maillons selon les deux axes perpendiculaires (AGO_Define_OrthogonalVectorsV1Flat), avec deux
 * amplitudes qui décroissent au hasard et changent de signe en repartant de 1 ; finit par le dernier point.
 * EN: Wavy path (imposed UVs): from the first point, advances by 2 or 3 links at random and stores a point
 * moved away from the links' axis along the two perpendicular axes (AGO_Define_OrthogonalVectorsV1Flat), with two
 * amplitudes that decay at random and change sign when restarting from 1; ends with the last point. */
static void AGO3_fn_vLinkChainWave(AGO3_tdstLinkChain *p_stThis, ubiU32 ulNbLinks)
{
    MTH3D_tdstVector stDir, stOrtho1, stOrtho2;
    MTH3D_tdstVector *p_stPoint, *p_stLast;
    MTH_tdxReal xSign1, xSign2, xFall1, xFall2, xAmp1, xAmp2, xValue;
    ubiU32 ulPoint = 1;

    p_stThis->a_stPoints2[0].xX = p_stThis->a_stPoints[0].xX;
    p_stThis->a_stPoints2[0].xY = p_stThis->a_stPoints[0].xY;
    p_stThis->a_stPoints2[0].xZ = p_stThis->a_stPoints[0].xZ;
    xSign1 = AGO3_fn_xRandom(-1.0f, 2.0f) > 0.0f ? 1.0f : -1.0f;
    xFall1 = 1.0f;
    xAmp1 = xSign1;
    xSign2 = AGO3_fn_xRandom(-1.0f, 2.0f) > 0.0f ? 1.0f : -1.0f;
    xFall2 = 1.0f;
    xAmp2 = xSign2;

    for (;;) {
        p_stThis->ulNbPoints2++;
        ulPoint += AGO3_fn_ulFloatToU32(AGO3_C_xLinkChainStepMin + (MTH_tdxReal)rand() / AGO3_C_xRandMax);
        if (ulPoint > ulNbLinks) {
            if (ulNbLinks - 1 == 0) {
                p_stThis->ulNbPoints2 = 0;
            } else {
                /* le compte est relu à chaque composante : le tableau n'a pas de borne (supposé : n < 100)
                 * EN: the count is reread at each component: the array has no bound (assumed: n < 100) */
                p_stLast = &p_stThis->a_stPoints[ulNbLinks - 1];
                p_stThis->a_stPoints2[p_stThis->ulNbPoints2].xX = p_stLast->xX;
                p_stThis->a_stPoints2[p_stThis->ulNbPoints2].xY = p_stLast->xY;
                p_stThis->a_stPoints2[p_stThis->ulNbPoints2].xZ = p_stLast->xZ;
            }
            return;
        }
        p_stPoint = &p_stThis->a_stPoints[ulPoint];
        stDir.xX = p_stPoint->xX - p_stPoint[-1].xX;
        stDir.xY = p_stPoint->xY - p_stPoint[-1].xY;
        stDir.xZ = p_stPoint->xZ - p_stPoint[-1].xZ;
        AGO_Define_OrthogonalVectorsV1Flat(&stDir, &stOrtho1, &stOrtho2);

        xValue = R3_FMA(stOrtho1.xX, xAmp1 * (MTH_tdxReal)rand() / AGO3_C_xRandMax, p_stPoint->xX);
        p_stThis->a_stPoints2[p_stThis->ulNbPoints2].xX =
            R3_FMA(stOrtho2.xX, xAmp2 * (MTH_tdxReal)rand() / AGO3_C_xRandMax, xValue);
        xValue = R3_FMA(stOrtho1.xY, xAmp1 * (MTH_tdxReal)rand() / AGO3_C_xRandMax, p_stPoint->xY);
        p_stThis->a_stPoints2[p_stThis->ulNbPoints2].xY =
            R3_FMA(stOrtho2.xY, xAmp2 * (MTH_tdxReal)rand() / AGO3_C_xRandMax, xValue);
        xValue = R3_FMA(stOrtho1.xZ, xAmp1 * (MTH_tdxReal)rand() / AGO3_C_xRandMax, p_stPoint->xZ);
        p_stThis->a_stPoints2[p_stThis->ulNbPoints2].xZ =
            R3_FMA(stOrtho2.xZ, xAmp2 * (MTH_tdxReal)rand() / AGO3_C_xRandMax, xValue);

        /* l'amplitude est calculée avant la remise à 1 : elle est négative au changement de signe
         * EN: the amplitude is computed before being reset to 1: it is negative at the sign change */
        xFall1 = xFall1 - AGO3_fn_xRandom(AGO3_C_xLinkChainFallMin, AGO3_C_xLinkChainFallRange);
        xAmp1 = xSign1 * xFall1;
        if (xFall1 < 0.0f) {
            xFall1 = 1.0f;
            xSign1 = -xSign1;
        }
        xFall2 = xFall2 - AGO3_fn_xRandom(AGO3_C_xLinkChainFallMin, AGO3_C_xLinkChainFallRange);
        xAmp2 = xSign2 * xFall2;
        if (xFall2 < 0.0f) {
            xSign2 = -xSign2;
            xFall2 = 1.0f;
        }
    }
}

/* 0x24920 Init__23AGO3_LinkChainComputingFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f :
 * chaîne de p_stPos2 à p_stPos1 : un maillon AGO3_Chain (AGO3_vAddPart, type 20) par demi-unité de longueur,
 * le long d'une parabole tendue vers l'extrémité lissée (a2_stEnds, choisie par le signe de xSize), qui suit
 * ensuite p_stPos1 ; p_stPos2 nul : l'extrémité est seulement placée en p_stPos1. Avec les UV d'icône imposées,
 * les points sont gardés et un tracé ondulé en est tiré.
 *
 * EN: Init__23AGO3_LinkChainComputingFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f:
 * chain from p_stPos2 to p_stPos1: one AGO3_Chain link (AGO3_vAddPart, type 20) per half unit of length,
 * along a parabola stretched toward the smoothed end (a2_stEnds, chosen by the sign of xSize), which then
 * follows p_stPos1; p_stPos2 zero: the end is only placed at p_stPos1. With imposed icon UVs,
 * the points are kept and a wavy path is drawn from them. */
void AGO3_LinkChainComputing_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                                   void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstLinkChain *p_stThis = (AGO3_tdstLinkChain *)p_vThis;
    MTH3D_tdstVector stPrev, stNew;
    MTH3D_tdstVector *p_stEnd, *p_stPoint;
    MTH_tdxReal xDX, xDY, xDZ, xLength, xNbLinks, xSagFactor, xHalf, xHalf2, xK, xT, xU, xSag;
    MTH_tdxReal xEndDX, xEndDY, xEndDZ, xCustomU1;
    ubiU32 ulEnd, ulNbLinks, ulLinksLeft, bNotFirst;

    p_stThis->ulUnknown38 = 1;
    if (AGO_g_bUseCustomIconUVs != 0) {
        p_stThis->p_vMaterial2 = AGO_g_p_vCustomIconMaterial;
        xCustomU1 = AGO_g_a2_xIconUV1[0];
        p_stThis->xCustomU1 = xCustomU1;
        p_stThis->bCustomU1 = (ubiU8)(0.0f != xCustomU1);
        p_stThis->bCustom = 1;
    } else {
        p_stThis->bCustom = 0;
        p_stThis->bCustomU1 = 0;
        p_stThis->xUnknown75c = 0.0f;
    }
    ulEnd = xSize < 0.0f;
    p_stEnd = &p_stThis->a2_stEnds[ulEnd];

    if (p_stPos2->xX == 0.0f && p_stPos2->xY == 0.0f && p_stPos2->xZ == 0.0f) {
        p_stEnd->xX = p_stPos1->xX;
        p_stEnd->xY = p_stPos1->xY;
        p_stEnd->xZ = p_stPos1->xZ;
        return;
    }

    xDY = p_stPos1->xY - p_stPos2->xY;
    xDX = p_stPos1->xX - p_stPos2->xX;
    xDZ = p_stPos1->xZ - p_stPos2->xZ;
    xLength = R3_FMA(xDZ, xDZ, R3_FMA(xDX, xDX, xDY * xDY));
    if (xLength > 0.0f)
        xLength = (MTH_tdxReal)sqrt(xLength);
    ulNbLinks = AGO3_fn_ulFloatToU32(AGO3_C_xLinkChainLinksPerUnit * xLength);

    xNbLinks = (MTH_tdxReal)ulNbLinks;
    stPrev.xX = p_stPos2->xX;
    stPrev.xY = p_stPos2->xY;
    stPrev.xZ = p_stPos2->xZ;
    xSagFactor = AGO3_C_xLinkChainSagFactor / xNbLinks;
    xK = 1.0f;
    xEndDX = p_stPos1->xX - p_stEnd->xX;
    xEndDY = p_stPos1->xY - p_stEnd->xY;
    xEndDZ = p_stPos1->xZ - p_stEnd->xZ;
    xHalf = 0.5f * xNbLinks;
    xHalf2 = xHalf * xHalf;
    p_stPoint = p_stThis->a_stPoints;
    if (p_stThis->bCustom != 0) {
        *p_stPoint = stPrev;
        p_stPoint++;
    }
    p_stThis->ulNbLinks = ulNbLinks;

    /* maillon k (1..n) : point à t = k / n entre p_stPos2 et p_stPos1, écarté le long de (p_stPos1 - extrémité)
     * d'une flèche -0,5 × (n²/4 - (k - n/2)²) / n
     * EN: link k (1..n): point at t = k / n between p_stPos2 and p_stPos1, moved along (p_stPos1 - end)
     * by a sag -0.5 × (n²/4 - (k - n/2)²) / n */
    bNotFirst = 0;
    for (ulLinksLeft = ulNbLinks; ulLinksLeft != 0; ulLinksLeft--) {
        xT = xK * (1.0f / xNbLinks);
        xU = 1.0f - xT;
        xSag = (xK - xHalf) * (xK - xHalf);
        xSag = xSagFactor * (xHalf2 - xSag);
        stNew.xX = xEndDX * xSag + R3_FMA(p_stPos1->xX, xT, p_stPos2->xX * xU);
        stNew.xY = xEndDY * xSag + R3_FMA(p_stPos1->xY, xT, p_stPos2->xY * xU);
        stNew.xZ = xEndDZ * xSag + R3_FMA(p_stPos1->xZ, xT, p_stPos2->xZ * xU);
        AGO3_vAddPart(AGO3_C_ulTypeChain, &stPrev, &stNew, p_stMaterial, (MTH_tdxReal)bNotFirst, NULL, NULL, NULL,
                      0.0f);
        if (p_stThis->bCustom != 0) {
            *p_stPoint = stNew;               /* sans borne : n < 100 supposé | EN: no bound: n < 100 assumed */
            p_stPoint++;
        }
        bNotFirst = 1;
        xK = xK + 1.0f;
        stPrev = stNew;
    }

    p_stThis->ulNbPoints2 = 0;
    if (p_stThis->bCustom != 0 && ulNbLinks != 0)
        AGO3_fn_vLinkChainWave(p_stThis, ulNbLinks);

    p_stEnd->xX = R3_FMA(p_stEnd->xX, AGO3_C_xLinkChainEndKeep, p_stPos1->xX * AGO3_C_xLinkChainEndNew);
    p_stEnd->xY = R3_FMA(p_stEnd->xY, AGO3_C_xLinkChainEndKeep, p_stPos1->xY * AGO3_C_xLinkChainEndNew);
    p_stEnd->xZ = R3_FMA(p_stEnd->xZ, AGO3_C_xLinkChainEndKeep, p_stPos1->xZ * AGO3_C_xLinkChainEndNew);
}

/* ==== AGO3_CustomRipple : ondes concentriques le long d'un axe ==========================================
 * EN: ==== AGO3_CustomRipple: concentric waves along an axis ================================================= */

#define AGO3_C_ulCustomRippleMaxRings 64
#define AGO3_C_ulRippleRingFlagMask 2u        /* bit des drapeaux (ulFlags) qui laisse xUnknown788 inchangé
                                               * EN: flag bit (ulFlags) that leaves xUnknown788 unchanged */
#define AGO3_C_ulRippleRingStateFirst 0       /* état donné au premier anneau à xSize = 2, 2 aux suivants
                                               * EN: state given to the first ring at xSize = 2, 2 to the following
                                               * ones */
#define AGO3_C_ulRippleRingStateNext 2
#define AGO3_C_xRippleMinValue 0.001f         /* remplace une UV imposée nulle | EN: replaces a zero imposed UV */

typedef struct AGO3_tdstCustomRippleRing {
    ubiU8 aUnknown00[0x18];
    ubiU32 ulState;                           /* +0x18 */
} AGO3_tdstCustomRippleRing;

typedef struct AGO3_tdstCustomRipple {
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH_tdxReal xUnknown20;                   /* +0x20 0,4 ; V1 imposée | EN: +0x20 0.4; V1 imposed */
    MTH_tdxReal xUnknown24;                   /* +0x24 */
    MTH_tdxReal xUnknown28;                   /* +0x28 copie de xUnknown24 à xSize = 0
                                               * EN: +0x28 copy of xUnknown24 at xSize = 0 */
    MTH_tdxReal xUnknown2c;                   /* +0x2c */
    AGO3_tdstCustomRippleRing a64_stRings[AGO3_C_ulCustomRippleMaxRings]; /* +0x30 */
    ubiU32 ulFirstRing;                       /* +0x730 */
    MTH3D_tdstVector stAxis;                  /* +0x734 p_stPos2 normé | EN: +0x734 p_stPos2 normalized */
    MTH3D_tdstVector stOrtho1;                /* +0x740 */
    MTH3D_tdstVector stOrtho2;                /* +0x74c */
    ubiU32 ulMode;                            /* +0x758 0 ou 1 (xSize de l'Init)
                                               * EN: +0x758 0 or 1 (xSize of the Init) */
    ubiU32 ulNbRings;                         /* +0x75c */
    MTH_tdxReal xLength;                      /* +0x760 longueur de p_stPos2 | EN: +0x760 length of p_stPos2 */
    ubiU32 bActive;                           /* +0x764 1 à la construction ; 0 : Init ne fait que la base
                                               * EN: +0x764 1 at construction; 0: Init only does the base */
    MTH_tdxReal xSpacing;                     /* +0x768 U1 imposée, puis longueur / (n - 1)
                                               * EN: +0x768 imposed U1, then length / (n - 1) */
    MTH_tdxReal xUnknown76c;                  /* +0x76c */
    MTH_tdxReal xUnknown770;                  /* +0x770 */
    MTH_tdxReal xUnknown774;                  /* +0x774 */
    MTH_tdxReal xUnknown778;                  /* +0x778 */
    MTH_tdxReal xUnknown77c;                  /* +0x77c */
    MTH_tdxReal xUnknown780;                  /* +0x780 1 / xUnknown77c */
    MTH_tdxReal xUnknown784;                  /* +0x784 */
    MTH_tdxReal xUnknown788;                  /* +0x788 */
    ubiU32 ulFlags;                           /* +0x78c AGO_g_xUnknown28cb4 en entier
                                               * EN: +0x78c AGO_g_xUnknown28cb4 as integer */
} AGO3_tdstCustomRipple;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstCustomRipple, ulFirstRing, 0x730);
R3_CHECK_OFFSET(AGO3_tdstCustomRipple, bActive, 0x764);
_Static_assert(sizeof(AGO3_tdstCustomRipple) == 1936, "AGO3_tdstCustomRipple");
#endif

/* 0x26250 __ct__17AGO3_CustomRippleFv : constructeur | EN: __ct__17AGO3_CustomRippleFv: constructor */
void *AGO3_CustomRipple_p_vConstruct(void *p_vThis)
{
    AGO3_tdstCustomRipple *p_stThis = (AGO3_tdstCustomRipple *)p_vThis;

    p_stThis->stPart.p_stVTable = &AGO3_g_stVtblPart;         /* constructeur de la base | EN: base constructor */
    p_stThis->stPart.p_stVTable = &AGO3_g_stVtblCustomRipple;
    p_stThis->xUnknown20 = 0.4000000059604645f;
    p_stThis->xUnknown2c = 0.0f;
    p_stThis->xUnknown28 = 0.0f;
    p_stThis->xUnknown24 = 0.0f;
    p_stThis->ulMode = 1;
    p_stThis->ulNbRings = 0;
    p_stThis->ulFirstRing = 0;
    p_stThis->bActive = 1;
    p_stThis->xUnknown770 = 1.0f;
    p_stThis->xSpacing = 1.0f;
    p_stThis->xUnknown774 = 0.5f;
    p_stThis->xUnknown77c = 1.0f;
    p_stThis->xUnknown780 = 1.0f;
    p_stThis->xUnknown788 = 0.0f;
    p_stThis->xUnknown784 = 0.0f;
    p_stThis->ulFlags = 0;
    return p_vThis;
}

/* 0x25e80 Init__17AGO3_CustomRippleFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f : ondes
 * en p_stPos1 le long de p_stPos2 (un anneau par xSpacing, 64 au plus) ; xSize 0 ou 1 : mode, 2 : anneaux
 * relancés. Les UV d'icône imposées donnent l'espacement et d'autres paramètres.
 * EN: Init__17AGO3_CustomRippleFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f: waves
 * at p_stPos1 along p_stPos2 (one ring per xSpacing, 64 at most); xSize 0 or 1: mode, 2: rings
 * relaunched. The imposed icon UVs give the spacing and other parameters. */
void AGO3_CustomRipple_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                             void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstCustomRipple *p_stThis = (AGO3_tdstCustomRipple *)p_vThis;
    AGO3_tdstCustomRippleRing *p_stRing;
    MTH_tdxReal xValue, xStep, xX, xY, xZ, xInvNorm;
    ubiU32 ulNbRings, i;

    AGO3_fn_vInitPart(&p_stThis->stPart, p_stPos1, p_stMaterial);
    if (0.0f == xSize) {
        p_stThis->ulMode = 0;
        p_stThis->xUnknown28 = p_stThis->xUnknown24;
    } else if (1.0f == xSize) {
        p_stThis->ulMode = 1;
    }
    if (p_stThis->bActive == 0)
        return;

    if (AGO_g_bUseCustomIconUVs != 0) {
        p_stThis->xSpacing = AGO_g_a2_xIconUV1[0];
        xValue = AGO_g_a2_xIconUV1[1];
        p_stThis->xUnknown20 = xValue;
        if (0.0f == xValue)
            p_stThis->xUnknown20 = AGO3_C_xRippleMinValue;
        xValue = AGO_g_a2_xIconUV1[2];
        p_stThis->xUnknown76c = xValue;
        if (0.0f == xValue)
            p_stThis->xUnknown76c = AGO3_C_xRippleMinValue;
        p_stThis->xUnknown76c = p_stThis->xUnknown76c / p_stThis->xUnknown20;
        p_stThis->xUnknown77c = AGO_g_a2_xIconUV2[0];
        p_stThis->xUnknown784 = AGO_g_a2_xIconUV2[2];
        p_stThis->ulFlags = AGO3_fn_ulFloatToU32(AGO_g_xUnknown28cb4);
    }

    xValue = R3_FMA(p_stPos2->xZ, p_stPos2->xZ, R3_FMA(p_stPos2->xX, p_stPos2->xX, p_stPos2->xY * p_stPos2->xY));
    p_stThis->xLength = xValue;
    if (xValue > 0.0f)
        p_stThis->xLength = (MTH_tdxReal)sqrt(xValue);
    ulNbRings = AGO3_fn_ulFloatToU32(0.5f + p_stThis->xLength / p_stThis->xSpacing);
    p_stThis->ulNbRings = ulNbRings;
    if (ulNbRings > AGO3_C_ulCustomRippleMaxRings)
        p_stThis->ulNbRings = AGO3_C_ulCustomRippleMaxRings;

    ulNbRings = p_stThis->ulNbRings;
    if (ulNbRings != 0)
        xStep = 1.0f / (MTH_tdxReal)(ulNbRings - 1);   /* un seul anneau : infini | EN: a single ring: infinite */
    else
        xStep = 1.0f;
    p_stThis->xSpacing = p_stThis->xLength * xStep;
    p_stThis->xUnknown770 = p_stThis->xUnknown76c * xStep;
    p_stThis->xUnknown778 = p_stThis->xLength - p_stThis->xUnknown77c;
    if (p_stThis->xUnknown77c != 0.0f)
        p_stThis->xUnknown780 = 1.0f / p_stThis->xUnknown77c;
    if (AGO_g_bUseCustomIconUVs != 0)
        p_stThis->xUnknown774 = p_stThis->xLength * xStep / AGO_g_a2_xIconUV2[1];
    xValue = p_stThis->xUnknown784;
    if (0.0f != xValue && (p_stThis->ulFlags & AGO3_C_ulRippleRingFlagMask) == 0)
        p_stThis->xUnknown788 = xValue - p_stThis->xUnknown774 * (MTH_tdxReal)p_stThis->ulNbRings;

    /* sic : l'original teste trois fois la seule composante X (le test d'un vecteur nul, X, Y et Z, était sans
     * doute voulu) : un axe (0, y, z) tue l'effet
     * EN: sic: the original tests three times the X component alone (the test for a zero vector, X, Y and Z, was
     * probably intended): an axis (0, y, z) kills the effect */
    xX = p_stPos2->xX;
    if (0.0f == xX) {
        p_stThis->stPart.bDead = 1;
        return;
    }
    xY = p_stPos2->xY;
    xZ = p_stPos2->xZ;
    xInvNorm = 1.0f / (MTH_tdxReal)sqrt(xZ * xZ + (xX * xX + xY * xY));
    p_stThis->stAxis.xX = xInvNorm * p_stPos2->xX;
    p_stThis->stAxis.xY = xInvNorm * p_stPos2->xY;
    p_stThis->stAxis.xZ = xInvNorm * p_stPos2->xZ;
    AGO_Define_OrthogonalVectors(&p_stThis->stAxis, &p_stThis->stOrtho1, &p_stThis->stOrtho2);

    if (2.0f == xSize) {
        p_stRing = &p_stThis->a64_stRings[p_stThis->ulFirstRing];
        for (i = 0; i < p_stThis->ulNbRings; i++)
            p_stRing[i].ulState = i == 0 ? AGO3_C_ulRippleRingStateFirst : AGO3_C_ulRippleRingStateNext;
    }
}

/* ==== AGO3_SpriteDurationFade2 ============================================================================ */

typedef struct AGO3_tdstSpriteDurationFade2 {
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH3D_tdstVector stPos2;                  /* +0x20 */
    MTH_tdxReal xUnknown2c;                   /* +0x2c 0 */
    MTH_tdxReal xAlpha;                       /* +0x30 255 (supposé) | EN: +0x30 255 (assumed) */
    MTH_tdxReal xUnknown34;                   /* +0x34 0 */
    MTH3D_tdstVector stStart;                 /* +0x38 p_stPos1 abaissé de xSize
                                               * EN: +0x38 p_stPos1 lowered by xSize */
    MTH_tdxReal xUnknown44;                   /* +0x44 1 */
} AGO3_tdstSpriteDurationFade2;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO3_tdstSpriteDurationFade2) == 72, "AGO3_tdstSpriteDurationFade2");
#endif

/* 0x26470 Init__24AGO3_SpriteDurationFade2FP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f */
void AGO3_SpriteDurationFade2_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                                    void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstSpriteDurationFade2 *p_stThis = (AGO3_tdstSpriteDurationFade2 *)p_vThis;
    MTH_tdxReal xX, xY, xZ;

    /* base, avec les composantes de p_stPos1 gardées pour stStart
     * EN: base, with the components of p_stPos1 kept for stStart */
    p_stThis->stPart.bDead = 0;
    xX = p_stPos1->xX;
    p_stThis->stPart.stPosition.xX = xX;
    xY = p_stPos1->xY;
    p_stThis->stPart.stPosition.xY = xY;
    xZ = p_stPos1->xZ;
    p_stThis->stPart.stPosition.xZ = xZ;
    p_stThis->stPart.xUnknown10 = 1.0f;
    p_stThis->stPart.p_stMaterial = (AGO_tdstMaterial_ *)p_stMaterial;
    p_stThis->stPart.xBirthTime = GLI_g_xCurrentTime;

    p_stThis->stStart.xX = xX;
    p_stThis->stStart.xY = xY;
    p_stThis->xUnknown44 = 1.0f;
    p_stThis->stStart.xZ = xZ - xSize;
    p_stThis->stPos2.xX = p_stPos2->xX;
    p_stThis->stPos2.xY = p_stPos2->xY;
    p_stThis->stPos2.xZ = p_stPos2->xZ;
    p_stThis->xUnknown2c = 0.0f;
    p_stThis->xUnknown34 = 0.0f;
    p_stThis->xAlpha = AGO3_C_xAlphaMax;
}

/* ==== AGO3_LightExplosion : rayons lumineux autour d'un centre ============================================
 * EN: ==== AGO3_LightExplosion: light rays around a center ===================================================== */

#define AGO3_C_ulLightNbRays 12
#define AGO3_C_ulLightNbRays2 20
#define AGO3_C_ulLightRays2Groups 3u          /* masque du groupe de chaque rayon de la seconde série (i & 3)
                                               * EN: group mask of each ray of the second series (i & 3) */
#define AGO3_C_xLightParamA 0.13539999723434448f /* fréquences des deux angles tirés du paramètre du rayon
                                                  * EN: frequencies of the two angles drawn from the ray parameter */
#define AGO3_C_xLightParamB 0.2320999950170517f
#define AGO3_C_xLightTimeScale 0.10000000149011612f
#define AGO3_C_xLightTimeBase 8.647000312805176f
#define AGO3_C_xLightAngleStep 0.8168140649795532f
#define AGO3_C_xLightRays2Length 2.0f
#define AGO3_C_xLightRays2Size 0.25f

typedef struct AGO3_tdstLightRay {
    MTH_tdxReal xSize;                        /* +0x00 */
    MTH_tdxReal xAlpha;                       /* +0x04 255 pour la première série, 0 pour la seconde
                                               * EN: +0x04 255 for the first series, 0 for the second */
    MTH_tdxReal xAngle;                       /* +0x08 */
    MTH3D_tdstVector stOrigin;                /* +0x0c p_stPos1 */
    MTH3D_tdstVector stEnd;                   /* +0x18 centre + direction normée
                                               * EN: +0x18 center + normalized direction */
} AGO3_tdstLightRay;

typedef struct AGO3_tdstLightExplosion {
    AGO3_tdstObject stPart;                   /* +0x00 */
    void *p_vMaterial2;                       /* +0x20 AGO_g_p_vCustomIconMaterial si les UV sont imposées
                                               * EN: +0x20 AGO_g_p_vCustomIconMaterial if the UVs are imposed */
    MTH3D_tdstVector stCenter;                /* +0x24 p_stPos2 */
    MTH_tdxReal xSize;                        /* +0x30 */
    MTH_tdxReal xUnknown34;                   /* +0x34 */
    ubiU32 ulUnknown38;                       /* +0x38 1 à l'Init | EN: +0x38 1 at Init */
    ubiU32 ulUnknown3c;                       /* +0x3c */
    AGO3_tdstLightRay a12_stRays[AGO3_C_ulLightNbRays];    /* +0x40 */
    AGO3_tdstLightRay a20_stRays2[AGO3_C_ulLightNbRays2];  /* +0x1f0 */
    ubiU32 a20_ulRays2Group[AGO3_C_ulLightNbRays2];        /* +0x4c0 */
} AGO3_tdstLightExplosion;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstLightExplosion, a20_stRays2, 0x1f0);
_Static_assert(sizeof(AGO3_tdstLightExplosion) == 1296, "AGO3_tdstLightExplosion");
#endif

/* Direction d'un rayon tirée de xParam par deux angles (table des cosinus), normée (× 2 pour la seconde série),
 * puis placée autour du centre
 * EN: Direction of a ray drawn from xParam by two angles (cosine table), normalized (× 2 for the second series),
 * then placed around the center */
static void AGO3_fn_vLightRayDirection(AGO3_tdstLightRay *p_stRay, MTH_tdxReal xParam, ubiU32 bDoubleLength,
                                       MTH3D_tdstVector *p_stCenter)
{
    MTH_tdxReal *p_xCos;
    MTH_tdxReal xA, xB, xCosA, xMSinA, xCosB, xMSinB, xX, xY, xZ, xNorm2, xInv;
    ubiS32 lA, lB;

    xA = AGO3_C_xLightParamA * xParam;
    xB = AGO3_C_xLightParamB * xParam;
    p_xCos = AGO3_g_p_xCosTable;
    /* partie fractionnaire (l'entier tronqué est reconverti comme non signé)
     * EN: fractional part (the truncated integer is converted back as unsigned) */
    xA = xA - (MTH_tdxReal)(ubiU32)R3_FloatToS32(xA);
    xB = xB - (MTH_tdxReal)(ubiU32)R3_FloatToS32(xB);
    xA = xA * AGO3_C_xTwoPi;
    xB = xB * AGO3_C_xTwoPi;
    lA = R3_FloatToS32(AGO3_C_xCosTableScale * xA);
    lB = R3_FloatToS32(AGO3_C_xCosTableScale * xB);
    xMSinA = p_xCos[(ubiU32)(lA + AGO3_C_lCosQuarterTurn) & AGO3_C_ulCosTableMask];
    xCosA = p_xCos[(ubiU32)lA & AGO3_C_ulCosTableMask];
    xCosB = p_xCos[(ubiU32)lB & AGO3_C_ulCosTableMask];
    xMSinB = p_xCos[(ubiU32)(lB + AGO3_C_lCosQuarterTurn) & AGO3_C_ulCosTableMask];

    xX = R3_FMA(xCosA, xMSinB, R3_FMA(xCosA, xCosB, xMSinA));
    xY = -R3_FMS(xMSinA, xMSinB, R3_FMA(-xMSinA, xCosB, xCosA));
    xZ = -xMSinB + xCosB;
    p_stRay->stEnd.xX = xX;
    p_stRay->stEnd.xY = xY;
    p_stRay->stEnd.xZ = xZ;
    xNorm2 = R3_FMA(xZ, xZ, R3_FMA(xX, xX, xY * xY));
    if (xNorm2 == 0.0f)
        return;
    xInv = 1.0f / (MTH_tdxReal)sqrt(xNorm2);
    if (bDoubleLength)
        xInv = AGO3_C_xLightRays2Length * xInv;
    xX = p_stRay->stEnd.xX * xInv;
    p_stRay->stEnd.xX = xX;
    xY = p_stRay->stEnd.xY * xInv;
    p_stRay->stEnd.xY = xY;
    xZ = p_stRay->stEnd.xZ * xInv;
    p_stRay->stEnd.xZ = xZ;
    p_stRay->stEnd.xX = xX + p_stCenter->xX;
    p_stRay->stEnd.xY = xY + p_stCenter->xY;
    p_stRay->stEnd.xZ = xZ + p_stCenter->xZ;
}

/* 0x29770 Init__19AGO3_LightExplosionFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f :
 * explosion de lumière en p_stPos1 vers p_stPos2 : 12 rayons (paramètre tiré de l'heure) et 20 rayons plus
 * longs et quatre fois plus fins (paramètre tiré au hasard)
 * EN: Init__19AGO3_LightExplosionFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f:
 * light explosion at p_stPos1 toward p_stPos2: 12 rays (parameter drawn from the time) and 20 rays longer
 * and four times thinner (parameter drawn at random) */
void AGO3_LightExplosion_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                               void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstLightExplosion *p_stThis = (AGO3_tdstLightExplosion *)p_vThis;
    AGO3_tdstLightRay *p_stRay;
    MTH_tdxReal xParam, xAngle, xTime;
    ubiU32 i;

    AGO3_fn_vInitPart(&p_stThis->stPart, p_stPos1, p_stMaterial);
    if (AGO_g_bUseCustomIconUVs != 0)
        p_stThis->p_vMaterial2 = AGO_g_p_vCustomIconMaterial;
    p_stThis->stCenter.xX = p_stPos2->xX;
    p_stThis->stCenter.xY = p_stPos2->xY;
    p_stThis->stCenter.xZ = p_stPos2->xZ;
    p_stThis->xSize = xSize;
    p_stThis->ulUnknown38 = 1;

    xTime = GLI_g_xCurrentTime;
    xParam = R3_FMA(AGO3_C_xLightTimeScale, xTime - (MTH_tdxReal)AGO3_fn_ulFloatToU32(xTime), AGO3_C_xLightTimeBase);
    xAngle = 0.0f;
    for (i = 0; i < AGO3_C_ulLightNbRays; i++) {
        p_stRay = &p_stThis->a12_stRays[i];
        AGO3_fn_vLightRayDirection(p_stRay, xParam, 0, p_stPos2);
        p_stRay->xSize = p_stThis->xSize;
        xParam = xParam + 1.0f;
        p_stRay->xAlpha = AGO3_C_xAlphaMax;
        p_stRay->xAngle = xAngle;
        xAngle = xAngle + AGO3_C_xLightAngleStep;
        p_stRay->stOrigin.xX = p_stPos1->xX;
        p_stRay->stOrigin.xY = p_stPos1->xY;
        p_stRay->stOrigin.xZ = p_stPos1->xZ;
    }

    xParam = (MTH_tdxReal)rand() / AGO3_C_xRandMax;
    for (i = 0; i < AGO3_C_ulLightNbRays2; i++) {
        p_stRay = &p_stThis->a20_stRays2[i];
        AGO3_fn_vLightRayDirection(p_stRay, xParam, 1, p_stPos2);
        xParam = xParam + 1.0f;
        p_stRay->xSize = AGO3_C_xLightRays2Size * p_stThis->xSize;
        p_stRay->xAlpha = 0.0f;
        p_stRay->xAngle = 0.0f;
        p_stRay->stOrigin.xX = p_stPos1->xX;
        p_stRay->stOrigin.xY = p_stPos1->xY;
        p_stRay->stOrigin.xZ = p_stPos1->xZ;
        p_stThis->a20_ulRays2Group[i] = i & AGO3_C_ulLightRays2Groups;
    }
}

/* ==== AGO3_SphericalRadiance ============================================================================= */

#define AGO3_C_ulRadianceMaxRays 25
#define AGO3_C_xRadianceDefault53c 3.0f

typedef struct AGO3_tdstSphericalRadiance {
    AGO3_tdstObject stPart;                   /* +0x00 */
    ubiU8 aUnknown20[0x510 - 0x20];
    MTH3D_tdstVector stUnknown510;            /* +0x510 AGO_g_a2_xIconUV2, sinon (0, 0, 1) ; Z ramené selon le mode
                                               * EN: +0x510 AGO_g_a2_xIconUV2, otherwise (0, 0, 1); Z brought back
                                               * according to the mode */
    ubiU32 ulMode;                            /* +0x51c 0, 1, 2 selon Z (0 ; 0,5 ; 1), sinon 3
                                               * EN: +0x51c 0, 1, 2 according to Z (0; 0.5; 1), otherwise 3 */
    MTH_tdxReal xUnknown520;                  /* +0x520 */
    MTH_tdxReal xUnknown524;                  /* +0x524 AGO_g_xUnknown28cb4, sinon 1
                                               * EN: +0x524 AGO_g_xUnknown28cb4, otherwise 1 */
    MTH_tdxReal xUnknown528;                  /* +0x528 1 / xUnknown524 */
    ubiU8 aUnknown52c[0x534 - 0x52c];
    ubiU32 ulNbRays;                          /* +0x534 25 au plus (supposé) | EN: +0x534 25 at most (assumed) */
    MTH_tdxReal xUnknown538;                  /* +0x538 */
    MTH_tdxReal xUnknown53c;                  /* +0x53c */
    ubiU32 bCustomU1;                         /* +0x540 AGO_g_a2_xIconUV1[0] non nul
                                               * EN: +0x540 AGO_g_a2_xIconUV1[0] non-zero */
    ubiU32 ulIndex;                           /* +0x544 rang (AGO3_vAddPart) | EN: +0x544 rank (AGO3_vAddPart) */
} AGO3_tdstSphericalRadiance;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstSphericalRadiance, ulNbRays, 0x534);
_Static_assert(sizeof(AGO3_tdstSphericalRadiance) == 1352, "AGO3_tdstSphericalRadiance");
#endif

/* 0x2a2d0 Init__22AGO3_SphericalRadianceFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f :
 * position et matériau (ni heure ni état « mort »), puis les composantes positives de p_stPos2 : nombre de rayons
 * (25 au plus), deux réels. xSize n'est pas lu.
 * EN: Init__22AGO3_SphericalRadianceFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f:
 * position and material (neither time nor "dead" state), then the positive components of p_stPos2: number of rays
 * (25 at most), two floats. xSize is not read. */
void AGO3_SphericalRadiance_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                                  void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstSphericalRadiance *p_stThis = (AGO3_tdstSphericalRadiance *)p_vThis;
    MTH_tdxReal xValue;
    ubiU32 ulNbRays;

    (void)xSize;
    p_stThis->stPart.stPosition.xX = p_stPos1->xX;
    p_stThis->stPart.stPosition.xY = p_stPos1->xY;
    p_stThis->stPart.stPosition.xZ = p_stPos1->xZ;
    p_stThis->stPart.xUnknown10 = 1.0f;
    p_stThis->stPart.p_stMaterial = (AGO_tdstMaterial_ *)p_stMaterial;
    xValue = p_stPos2->xX;
    if (!(xValue < 0.0f)) {
        ulNbRays = AGO3_fn_ulFloatToU32(xValue);
        p_stThis->ulNbRays = ulNbRays;
        if (ulNbRays > AGO3_C_ulRadianceMaxRays)
            p_stThis->ulNbRays = AGO3_C_ulRadianceMaxRays;
    }
    xValue = p_stPos2->xY;
    if (!(xValue < 0.0f))
        p_stThis->xUnknown538 = xValue;
    xValue = p_stPos2->xZ;
    if (!(xValue < 0.0f))
        p_stThis->xUnknown53c = xValue;
}

/* 0x2a400 __ct__22AGO3_SphericalRadianceFv : constructeur (paramètres imposés par les UV d'icône)
 * EN: __ct__22AGO3_SphericalRadianceFv: constructor (parameters imposed by the icon UVs) */
void *AGO3_SphericalRadiance_p_vConstruct(void *p_vThis)
{
    AGO3_tdstSphericalRadiance *p_stThis = (AGO3_tdstSphericalRadiance *)p_vThis;
    MTH_tdxReal xZ;

    p_stThis->stPart.p_stVTable = &AGO3_g_stVtblPart;         /* constructeur de la base | EN: base constructor */
    p_stThis->stPart.p_stVTable = &AGO3_g_stVtblSphericalRadiance;
    p_stThis->ulNbRays = AGO3_C_ulRadianceMaxRays;
    p_stThis->xUnknown538 = 1.0f;
    p_stThis->xUnknown53c = AGO3_C_xRadianceDefault53c;
    if (AGO_g_bUseCustomIconUVs != 0) {
        p_stThis->xUnknown524 = AGO_g_xUnknown28cb4;
        p_stThis->bCustomU1 = (ubiU8)(0.0f != AGO_g_a2_xIconUV1[0]);
        p_stThis->stUnknown510.xX = AGO_g_a2_xIconUV2[0];
        p_stThis->stUnknown510.xY = AGO_g_a2_xIconUV2[1];
        p_stThis->stUnknown510.xZ = AGO_g_a2_xIconUV2[2];
    } else {
        p_stThis->xUnknown524 = 1.0f;
        p_stThis->bCustomU1 = 0;
        p_stThis->stUnknown510.xX = 0.0f;
        p_stThis->stUnknown510.xY = 0.0f;
        p_stThis->stUnknown510.xZ = 1.0f;
    }
    p_stThis->xUnknown528 = 1.0f / p_stThis->xUnknown524;
    xZ = p_stThis->stUnknown510.xZ;
    if (0.0f == xZ) {
        p_stThis->ulMode = 0;
    } else if (0.5f == xZ) {
        p_stThis->ulMode = 1;
    } else if (1.0f == xZ) {
        p_stThis->ulMode = 2;
    } else {
        p_stThis->ulMode = 3;
        p_stThis->stUnknown510.xZ = xZ - 1.0f;
    }
    p_stThis->xUnknown520 = 0.0f;
    p_stThis->stPart.bDead = 0;
    return p_vThis;
}

/* ==== AGO3_SwirlingBubbles ================================================================================ */

typedef struct AGO3_tdstSwirlingBubbles {
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH3D_tdstVector stTarget;                /* +0x20 p_stPos2 */
    MTH3D_tdstVector stPrevPosition;          /* +0x2c position précédente | EN: +0x2c previous position */
    MTH_tdxReal xUnknown38;                   /* +0x38 */
    ubiU32 a3_ulUnknown3c[3];                 /* +0x3c */
    ubiU32 ulUnknown48;                       /* +0x48 1 à chaque Init | EN: +0x48 1 at each Init */
    ubiU32 bHasPosition;                      /* +0x4c position précédente valable (supposé)
                                               * EN: +0x4c previous position valid (assumed) */
} AGO3_tdstSwirlingBubbles;

/* 0x2ac50 Init__20AGO3_SwirlingBubblesFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f */
void AGO3_SwirlingBubbles_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                                void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstSwirlingBubbles *p_stThis = (AGO3_tdstSwirlingBubbles *)p_vThis;

    (void)xSize;
    p_stThis->ulUnknown48 = 1;
    if (p_stThis->bHasPosition != 0) {
        p_stThis->stPrevPosition.xX = p_stThis->stPart.stPosition.xX;
        p_stThis->stPrevPosition.xY = p_stThis->stPart.stPosition.xY;
        p_stThis->stPrevPosition.xZ = p_stThis->stPart.stPosition.xZ;
    }
    AGO3_fn_vInitPart(&p_stThis->stPart, p_stPos1, p_stMaterial);
    p_stThis->stTarget.xX = p_stPos2->xX;
    p_stThis->stTarget.xY = p_stPos2->xY;
    p_stThis->stTarget.xZ = p_stPos2->xZ;
}

/* ==== AGO3_CanRipple ====================================================================================== */

#define AGO3_C_ulCanRippleNbRings 4

typedef struct AGO3_tdstCanRippleRing {
    ubiU8 aUnknown00[0x0c];
    ubiU32 ulState;                           /* +0x0c */
} AGO3_tdstCanRippleRing;

typedef struct AGO3_tdstCanRipple {
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH_tdxReal xUnknown20;                   /* +0x20 */
    MTH_tdxReal xUnknown24;                   /* +0x24 */
    MTH_tdxReal xUnknown28;                   /* +0x28 copie de xUnknown24 à xSize = 0
                                               * EN: +0x28 copy of xUnknown24 at xSize = 0 */
    AGO3_tdstCanRippleRing a4_stRings[AGO3_C_ulCanRippleNbRings]; /* +0x2c */
    ubiU32 ulAxis;                            /* +0x6c première composante non nulle de p_stPos2 (2 : Z)
                                               * EN: +0x6c first non-zero component of p_stPos2 (2: Z) */
    ubiU32 ulFirstRing;                       /* +0x70 */
    MTH3D_tdstVector stOrtho1;                /* +0x74 */
    MTH3D_tdstVector stOrtho2;                /* +0x80 */
    ubiU32 ulMode;                            /* +0x8c */
} AGO3_tdstCanRipple;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstCanRipple, ulAxis, 0x6c);
_Static_assert(sizeof(AGO3_tdstCanRipple) == 144, "AGO3_tdstCanRipple");
#endif

/* 0x2b150 Init__14AGO3_CanRippleFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f : ondes en
 * p_stPos1 autour de l'axe p_stPos2 ; xSize 0 ou 1 : mode, 2 : les quatre anneaux sont relancés à partir de
 * ulFirstRing (sans borne : ulFirstRing est 0 à la création)
 * EN: Init__14AGO3_CanRippleFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f: waves at
 * p_stPos1 around the axis p_stPos2; xSize 0 or 1: mode, 2: the four rings are relaunched from
 * ulFirstRing (no bound: ulFirstRing is 0 at creation) */
void AGO3_CanRipple_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                          void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstCanRipple *p_stThis = (AGO3_tdstCanRipple *)p_vThis;
    AGO3_tdstCanRippleRing *p_stRing;
    ubiU32 i;

    AGO3_fn_vInitPart(&p_stThis->stPart, p_stPos1, p_stMaterial);
    AGO_Define_OrthogonalVectors(p_stPos2, &p_stThis->stOrtho1, &p_stThis->stOrtho2);
    if (0.0f != p_stPos2->xX)
        p_stThis->ulAxis = 0;
    else if (0.0f != p_stPos2->xY)
        p_stThis->ulAxis = 1;
    else
        p_stThis->ulAxis = 2;

    if (0.0f == xSize) {
        p_stThis->ulMode = 0;
        p_stThis->xUnknown28 = p_stThis->xUnknown24;
    } else if (1.0f == xSize) {
        p_stThis->ulMode = 1;
    } else if (2.0f == xSize) {
        p_stRing = &p_stThis->a4_stRings[p_stThis->ulFirstRing];
        for (i = 0; i < AGO3_C_ulCanRippleNbRings; i++)
            p_stRing[i].ulState = i == 0 ? AGO3_C_ulRippleRingStateFirst : AGO3_C_ulRippleRingStateNext;
    }
}

/* ==== AGO3_HurricaneUpper ================================================================================= */

#define AGO3_C_xHurricaneScale 0.05833333358168602f

/* rayons des anneaux (table code+0x295d2c) | EN: ring radii (table code+0x295d2c) */
static const ubiS32 AGO3_a25_lHurricaneRadii[AGO3_C_ulHurricaneNbLevels] = {
    20, 20, 21, 22, 23, 25, 27, 29, 31, 33, 36, 40, 42, 45, 48, 53, 57, 62, 67, 74, 80, 87, 95, 106, 118};

/* AGO3_tdstHurricaneUpper : ago.h (partagée avec le lot ago3_b)
 * EN: AGO3_tdstHurricaneUpper: ago.h (shared with batch ago3_b) */

/* 0x2bac0 __ct__19AGO3_HurricaneUpperFv : constructeur (25 anneaux de rayons croissants)
 * EN: __ct__19AGO3_HurricaneUpperFv: constructor (25 rings of increasing radii) */
void *AGO3_HurricaneUpper_p_vConstruct(void *p_vThis)
{
    AGO3_tdstHurricaneUpper *p_stThis = (AGO3_tdstHurricaneUpper *)p_vThis;
    ubiU32 i;

    p_stThis->stPart.p_stVTable = &AGO3_g_stVtblPart;         /* constructeur de la base | EN: base constructor */
    p_stThis->stPart.p_stVTable = &AGO3_g_stVtblHurricaneUpper;
    p_stThis->xScale = AGO3_C_xHurricaneScale;
    p_stThis->xAngle = 0.0f;
    for (i = 0; i < AGO3_C_ulHurricaneNbLevels; i++) {
        p_stThis->a25_stLevels[i].xRadius = p_stThis->xScale * (MTH_tdxReal)AGO3_a25_lHurricaneRadii[i];
        p_stThis->a25_stLevels[i].xAlpha = AGO3_C_xAlphaMax;
    }
    p_stThis->ulUnknown478 = 1;
    p_stThis->bLevelsInitialized = 0;
    p_stThis->xUnknown48c = 1.0f;
    p_stThis->xUnknown490 = 0.0f;
    p_stThis->ulUnknown21c = 0;
    return p_vThis;
}

/* ==== AGO3_ShootSmoke ===================================================================================== */

#define AGO3_C_ulShootSmokeNbPuffs 14

typedef struct AGO3_tdstShootSmoke {
    AGO3_tdstObject stPart;                   /* +0x00 */
    ubiU8 aUnknown20[0x2c - 0x20];
    MTH_tdxReal xUnknown2c;                   /* +0x2c 0 */
    MTH3D_tdstVector stOrtho1;                /* +0x30 perpendiculaires à p_stPos2
                                               * EN: +0x30 perpendiculars to p_stPos2 */
    MTH3D_tdstVector stOrtho2;                /* +0x3c */
    MTH3D_tdstVector stAxisX;                 /* +0x48 repère : stOrtho1, p_stPos2, stOrtho2
                                               * EN: +0x48 basis: stOrtho1, p_stPos2, stOrtho2 */
    MTH3D_tdstVector stAxisY;                 /* +0x54 */
    MTH3D_tdstVector stAxisZ;                 /* +0x60 */
    MTH_tdxReal xAlpha;                       /* +0x6c 255 (supposé) | EN: +0x6c 255 (assumed) */
    MTH_tdxReal xUnknown70;                   /* +0x70 0,5 */
    MTH3D_tdstVector a14_stSpeeds[AGO3_C_ulShootSmokeNbPuffs]; /* +0x74 */
    MTH_tdxReal a14_xUnknown11c[AGO3_C_ulShootSmokeNbPuffs];   /* +0x11c 0,6 à 1,4 */
    MTH_tdxReal a14_xUnknown154[AGO3_C_ulShootSmokeNbPuffs];   /* +0x154 0 à 128 */
} AGO3_tdstShootSmoke;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(AGO3_tdstShootSmoke, a14_stSpeeds, 0x74);
_Static_assert(sizeof(AGO3_tdstShootSmoke) == 396, "AGO3_tdstShootSmoke");
#endif

/* 0x2e7a0 Init__15AGO3_ShootSmokeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f : fumée de tir
 * en p_stPos1 dans la direction p_stPos2 : repère, puis 14 bouffées aux vitesses tirées au hasard
 * EN: Init__15AGO3_ShootSmokeFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f: shot smoke
 * at p_stPos1 in direction p_stPos2: basis, then 14 puffs with velocities drawn at random */
void AGO3_ShootSmoke_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                           void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstShootSmoke *p_stThis = (AGO3_tdstShootSmoke *)p_vThis;
    ubiU32 i;

    (void)xSize;
    AGO3_fn_vInitPart(&p_stThis->stPart, p_stPos1, p_stMaterial);
    p_stThis->xUnknown2c = 0.0f;
    p_stThis->xAlpha = AGO3_C_xAlphaMax;
    p_stThis->xUnknown70 = 0.5f;
    AGO_Define_OrthogonalVectors(p_stPos2, &p_stThis->stOrtho1, &p_stThis->stOrtho2);
    p_stThis->stAxisX.xX = p_stThis->stOrtho1.xX;
    p_stThis->stAxisX.xY = p_stThis->stOrtho1.xY;
    p_stThis->stAxisX.xZ = p_stThis->stOrtho1.xZ;
    p_stThis->stAxisY.xX = p_stPos2->xX;
    p_stThis->stAxisY.xY = p_stPos2->xY;
    p_stThis->stAxisY.xZ = p_stPos2->xZ;
    p_stThis->stAxisZ.xX = p_stThis->stOrtho2.xX;
    p_stThis->stAxisZ.xY = p_stThis->stOrtho2.xY;
    p_stThis->stAxisZ.xZ = p_stThis->stOrtho2.xZ;
    for (i = 0; i < AGO3_C_ulShootSmokeNbPuffs; i++) {
        p_stThis->a14_stSpeeds[i].xX = AGO3_fn_xRandom(-0.10000000149011612f, 0.20000000298023224f);
        p_stThis->a14_stSpeeds[i].xY = AGO3_fn_xRandom(-0.30000001192092896f, 0.6000000238418579f);
        p_stThis->a14_stSpeeds[i].xZ = AGO3_fn_xRandom(-0.10000000149011612f, 0.20000000298023224f);
        p_stThis->a14_xUnknown11c[i] = AGO3_fn_xRandom(0.6000000238418579f, 0.7999999523162842f);
        p_stThis->a14_xUnknown154[i] = 128.0f * (MTH_tdxReal)rand() / AGO3_C_xRandMax;
    }
}

/* ==== AGO3_WaveEnvelopedFist2 ============================================================================= */

#define AGO3_C_ulWaveFistEntryMask 63u
#define AGO3_C_lWaveFistColorBase 150
#define AGO3_C_ulWaveFistColorAlpha 0xFF000000u
#define AGO3_C_xWaveFistUnknown04 300.0f

/* AGO3_tdstWaveEnvelopedFist (vue commune aux deux classes) : ago.h (partagée avec le lot ago3_b)
 * EN: AGO3_tdstWaveEnvelopedFist (view common to the two classes): ago.h (shared with batch ago3_b) */

/* 0x2ef90 Init__23AGO3_WaveEnvelopedFist2FP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f :
 * nouvelle onde du poing 0 (xSize >= 0) ou 1 (xSize < 0, |xSize| gardé) en p_stPos1, de couleur fonction de
 * |xSize| ; la première onde pose aussi la base et applique la couleur additive au matériau
 * EN: Init__23AGO3_WaveEnvelopedFist2FP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f:
 * new wave of fist 0 (xSize >= 0) or 1 (xSize < 0, |xSize| kept) at p_stPos1, with a color that depends on
 * |xSize|; the first wave also sets the base and applies the additive color to the material */
void AGO3_WaveEnvelopedFist2_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                                   void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstWaveEnvelopedFist *p_stThis = (AGO3_tdstWaveEnvelopedFist *)p_vThis;
    AGO3_tdstWaveFistEntry *p_stWave;
    MTH_tdxReal xOneMinus;
    ubiS32 lBlue, lRed, lGreen;
    ubiU32 ulFist, ulWave;

    (void)p_stPos2;
    if (xSize < 0.0f) {
        xSize = -xSize;
        ulFist = 1;
    } else {
        ulFist = 0;
    }
    /* copie des bits (lwz/stw) | EN: copy of the bits (lwz/stw) */
    R3_CopyWord(&p_stThis->a2_stLastPosition[ulFist].xX, &p_stPos1->xX);
    R3_CopyWord(&p_stThis->a2_stLastPosition[ulFist].xY, &p_stPos1->xY);
    R3_CopyWord(&p_stThis->a2_stLastPosition[ulFist].xZ, &p_stPos1->xZ);
    if (p_stThis->a2_ulCount[ulFist] == 0) {
        AGO3_fn_vInitPart(&p_stThis->stPart, p_stPos1, p_stMaterial);
        GLI_fn_vApplyAddColorToMaterial((struct GLI_tdstMaterial_ *)p_stMaterial);
    }

    xOneMinus = 1.0f - xSize;
    ulWave = p_stThis->a2_ulCurrent[ulFist];
    lBlue = R3_FloatToS32(92.5f * xSize);
    lRed = R3_FloatToS32(21.5f * xOneMinus);
    lGreen = R3_FloatToS32(R3_FMA(25.0f, xOneMinus, 59.0f * xSize));
    p_stThis->a2_ulColor[ulFist] = (((ubiU32)(AGO3_C_lWaveFistColorBase - lRed) << 16) | AGO3_C_ulWaveFistColorAlpha) |
                                   ((ubiU32)(AGO3_C_lWaveFistColorBase - lGreen) << 8) |
                                   (ubiU32)(AGO3_C_lWaveFistColorBase - lBlue);

    p_stWave = &p_stThis->a2_a64_stEntries[ulFist][ulWave];
    p_stWave->xSpeed = p_stThis->xSpeed;
    p_stWave->xUnknown04 = AGO3_C_xWaveFistUnknown04;
    p_stWave->stPosition.xX = p_stPos1->xX;
    p_stWave->stPosition.xY = p_stPos1->xY;
    p_stWave->stPosition.xZ = p_stPos1->xZ;
    p_stWave->ulUnknown2c = 0;
    p_stThis->a2_ulCurrent[ulFist] = (p_stThis->a2_ulCurrent[ulFist] + 1) & AGO3_C_ulWaveFistEntryMask;
    p_stThis->a2_ulCount[ulFist] = p_stThis->a2_ulCount[ulFist] + 1;
}

/* ==== AGO3_BeamWithUVs ==================================================================================== */

typedef struct AGO3_tdstBeamWithUVs {
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH_tdxReal xWidth;                       /* +0x20 (supposé) | EN: +0x20 (assumed) */
    MTH_tdxReal xSize;                        /* +0x24 */
    MTH3D_tdstVector stEnd;                   /* +0x28 p_stPos2 */
    ubiU32 ulUnknown34;                       /* +0x34 */
} AGO3_tdstBeamWithUVs;

/* 0x2fb20 Init__16AGO3_BeamWithUVsFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_ff : rayon de
 * p_stPos1 à p_stPos2
 * EN: Init__16AGO3_BeamWithUVsFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_ff: beam from
 * p_stPos1 to p_stPos2 */
void AGO3_BeamWithUVs_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                            void *p_stMaterial, MTH_tdxReal xWidth, MTH_tdxReal xSize)
{
    AGO3_tdstBeamWithUVs *p_stThis = (AGO3_tdstBeamWithUVs *)p_vThis;

    AGO3_fn_vInitPart(&p_stThis->stPart, p_stPos1, p_stMaterial);
    p_stThis->stEnd.xX = p_stPos2->xX;
    p_stThis->stEnd.xY = p_stPos2->xY;
    p_stThis->stEnd.xZ = p_stPos2->xZ;
    p_stThis->xWidth = xWidth;
    p_stThis->xSize = xSize;
}

/* ==== AGO3_Smoke ========================================================================================== */

#define AGO3_C_ulSmokeNbPuffs 8

typedef struct AGO3_tdstSmokePuff {           /* AGO3Smoke_InternalData_ (56 octets)
                                               * EN: AGO3Smoke_InternalData_ (56 bytes) */
    MTH4D_tdstVector stPosition;              /* +0x00 (W = 1) */
    MTH4D_tdstVector stSpeed;                 /* +0x10 (W = 0) */
    MTH_tdxReal xUnknown20;                   /* +0x20 40 */
    MTH_tdxReal xUnknown24;                   /* +0x24 -3 à 3 */
    MTH_tdxReal xUnknown28;                   /* +0x28 -6 à 6 */
    MTH_tdxReal xUnknown2c;                   /* +0x2c 0,75 à 1,5 */
    MTH_tdxReal xUnknown30;                   /* +0x30 25 à 40 */
    MTH_tdxReal xUnknown34;                   /* +0x34 0 */
} AGO3_tdstSmokePuff;

typedef struct AGO3_tdstSmoke {
    AGO3_tdstObject stPart;                   /* +0x00 */
    AGO3_tdstSmokePuff a8_stPuffs[AGO3_C_ulSmokeNbPuffs]; /* +0x20 */
} AGO3_tdstSmoke;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO3_tdstSmoke) == 480, "AGO3_tdstSmoke");
#endif

/* 0x2fe20 Init__10AGO3_SmokeFP17MTH3D_tdstVector_P17GLI_tdstMaterial_f : fumée en p_stPos : 8 bouffées
 * dispersées au hasard autour du point. xSize n'est pas lu.
 * EN: Init__10AGO3_SmokeFP17MTH3D_tdstVector_P17GLI_tdstMaterial_f: smoke at p_stPos: 8 puffs
 * scattered at random around the point. xSize is not read. */
void AGO3_Smoke_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos, void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstSmoke *p_stThis = (AGO3_tdstSmoke *)p_vThis;
    AGO3_tdstSmokePuff *p_stPuff;
    MTH_tdxReal xOffset;
    ubiU32 i;

    (void)xSize;
    AGO3_fn_vInitPart(&p_stThis->stPart, p_stPos, p_stMaterial);
    for (i = 0; i < AGO3_C_ulSmokeNbPuffs; i++) {
        p_stPuff = &p_stThis->a8_stPuffs[i];
        p_stPuff->stPosition.xX = p_stPos->xX;
        p_stPuff->stPosition.xY = p_stPos->xY;
        p_stPuff->stPosition.xZ = p_stPos->xZ;
        p_stPuff->stPosition.xW = 1.0f;
        xOffset = AGO3_fn_xRandom(-1.5f, 3.0f);
        p_stPuff->stPosition.xX = p_stPuff->stPosition.xX + xOffset;
        xOffset = AGO3_fn_xRandom(-1.5f, 3.0f);
        p_stPuff->stPosition.xY = p_stPuff->stPosition.xY + xOffset;
        xOffset = AGO3_fn_xRandom(-1.5f, 3.0f);
        p_stPuff->stPosition.xZ = p_stPuff->stPosition.xZ + xOffset;
        (void)rand();                         /* sic : tirage perdu (valeur remplacée par la constante 40)
                                               * EN: sic: lost draw (value replaced by the constant 40) */
        p_stPuff->xUnknown20 = 40.0f;
        p_stPuff->stSpeed.xX = AGO3_fn_xRandom(-1.5f, 3.0f);
        p_stPuff->stSpeed.xY = AGO3_fn_xRandom(-1.5f, 3.0f);
        p_stPuff->stSpeed.xZ = AGO3_fn_xRandom(1.5f, 1.0999999046325684f);
        p_stPuff->stSpeed.xW = 0.0f;
        p_stPuff->xUnknown24 = AGO3_fn_xRandom(-3.0f, 6.0f);
        p_stPuff->xUnknown28 = AGO3_fn_xRandom(-6.0f, 12.0f);
        p_stPuff->xUnknown2c = AGO3_fn_xRandom(0.75f, 0.75f);
        p_stPuff->xUnknown30 = AGO3_fn_xRandom(25.0f, 15.0f);
        p_stPuff->xUnknown34 = 0.0f;
    }
}

/* ==== AGO3_GrowingUVAnimatedFireBallMoving ================================================================ */

typedef struct AGO3_tdstGrowingFireBallMoving {
    AGO3_tdstObject stPart;                   /* +0x00 */
    MTH_tdxReal xUnknown20;                   /* +0x20 0,5 à 0,8 */
    ubiU8 aUnknown24[0x2c - 0x24];
    MTH_tdxReal xUnknown2c;                   /* +0x2c 0,5 à 1 */
    MTH_tdxReal xUnknown30;                   /* +0x30 -5 à 5 */
    MTH3D_tdstVector stDestination;           /* +0x34 p_stPos2 (supposé) | EN: +0x34 p_stPos2 (assumed) */
    ubiU32 ulUnknown40;                       /* +0x40 */
} AGO3_tdstGrowingFireBallMoving;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO3_tdstGrowingFireBallMoving) == 68, "AGO3_tdstGrowingFireBallMoving");
#endif

/* 0x30890 Init__36AGO3_GrowingUVAnimatedFireBallMovingFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f :
 * boule de feu de p_stPos1 vers p_stPos2 (paramètres tirés au hasard, comme le type 4 d'AGO3_vAddPart)
 * EN: Init__36AGO3_GrowingUVAnimatedFireBallMovingFP17MTH3D_tdstVector_P17MTH3D_tdstVector_P17GLI_tdstMaterial_f:
 * fireball from p_stPos1 toward p_stPos2 (parameters drawn at random, like type 4 of AGO3_vAddPart) */
void AGO3_GrowingUVAnimatedFireBallMoving_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1,
                                                MTH3D_tdstVector *p_stPos2, void *p_stMaterial, MTH_tdxReal xSize)
{
    AGO3_tdstGrowingFireBallMoving *p_stThis = (AGO3_tdstGrowingFireBallMoving *)p_vThis;

    (void)xSize;
    p_stThis->xUnknown30 = AGO3_fn_xRandom(-5.0f, 10.0f);
    p_stThis->xUnknown2c = AGO3_fn_xRandom(0.5f, 0.5f);
    AGO3_fn_vInitPart(&p_stThis->stPart, p_stPos1, p_stMaterial);
    p_stThis->stDestination.xX = p_stPos2->xX;
    p_stThis->stDestination.xY = p_stPos2->xY;
    p_stThis->stDestination.xZ = p_stPos2->xZ;
    p_stThis->xUnknown20 = AGO3_fn_xRandom(0.5f, 0.30000001192092896f);
}

/* ==== AGO3_SimpleSparks =================================================================================== */

typedef struct AGO3_tdstSpark {
    MTH4D_tdstVector stPosition;              /* +0x00 (W = 1) */
    MTH4D_tdstVector stSpeed;                 /* +0x10 -1 à 1 sur chaque axe (W = 0)
                                               * EN: +0x10 -1 to 1 on each axis (W = 0) */
} AGO3_tdstSpark;

typedef struct AGO3_tdstSimpleSparks {
    AGO3_tdstObject stPart;                   /* +0x00 */
    ubiU32 ulSparksHandle;                    /* +0x20 poignée AGO2_MEM du tableau d'étincelles
                                               * EN: +0x20 AGO2_MEM handle of the spark array */
    MTH_tdxReal xAlpha;                       /* +0x24 255 (supposé) | EN: +0x24 255 (assumed) */
    ubiU32 ulNbSparks;                        /* +0x28 */
    MTH_tdxReal xUnknown2c;                   /* +0x2c 0,2 */
} AGO3_tdstSimpleSparks;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(AGO3_tdstSimpleSparks) == 48, "AGO3_tdstSimpleSparks");
#endif

/* 0x30d40 Init__17AGO3_SimpleSparksFP17MTH3D_tdstVector_P17GLI_tdstMaterial_P17MTH3D_tdstVector_f : xSize
 * étincelles (1 au moins) en p_stPos1, de vitesses tirées au hasard, dans un bloc AGO2_MEM ; sans bloc, l'objet
 * meurt. p_stPos2 n'est pas lu.
 * EN: Init__17AGO3_SimpleSparksFP17MTH3D_tdstVector_P17GLI_tdstMaterial_P17MTH3D_tdstVector_f: xSize
 * sparks (1 at least) at p_stPos1, with velocities drawn at random, in an AGO2_MEM block; without a block, the
 * object dies. p_stPos2 is not read. */
void AGO3_SimpleSparks_vInit(void *p_vThis, MTH3D_tdstVector *p_stPos1, void *p_stMaterial,
                             MTH3D_tdstVector *p_stPos2, MTH_tdxReal xSize)
{
    AGO3_tdstSimpleSparks *p_stThis = (AGO3_tdstSimpleSparks *)p_vThis;
    AGO3_tdstSpark *p_stSparks, *p_stSpark;
    ubiU32 ulNbSparks, ulHandle, i;

    (void)p_stPos2;
    AGO3_fn_vInitPart(&p_stThis->stPart, p_stPos1, p_stMaterial);
    ulNbSparks = AGO3_fn_ulFloatToU32(xSize);
    p_stThis->ulNbSparks = ulNbSparks;
    if (ulNbSparks == 0)
        p_stThis->ulNbSparks = 1;
    ulHandle = AGO2_MEM_Alloc(p_stThis->ulNbSparks * (ubiU32)sizeof(AGO3_tdstSpark));
    p_stThis->ulSparksHandle = ulHandle;
    if (ulHandle == 0) {
        p_stThis->stPart.bDead = 1;
    } else {
        p_stSparks = (AGO3_tdstSpark *)AGO2_MEM_GetPointerFromHandle(ulHandle);
        for (i = 0; i < p_stThis->ulNbSparks; i++) {
            p_stSpark = &p_stSparks[i];
            p_stSpark->stPosition.xX = p_stPos1->xX;
            p_stSpark->stPosition.xY = p_stPos1->xY;
            p_stSpark->stPosition.xZ = p_stPos1->xZ;
            p_stSpark->stPosition.xW = 1.0f;
            p_stSpark->stSpeed.xX = AGO3_fn_xRandom(-1.0f, 2.0f);
            p_stSpark->stSpeed.xY = AGO3_fn_xRandom(-1.0f, 2.0f);
            p_stSpark->stSpeed.xZ = AGO3_fn_xRandom(-1.0f, 2.0f);
            p_stSpark->stSpeed.xW = 0.0f;
        }
    }
    p_stThis->xUnknown2c = 0.20000000298023224f;
    p_stThis->xAlpha = AGO3_C_xAlphaMax;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_AGO2_g_a_xCosTable[] __asm__(R3_ASM_NAME("AGO2_g_a_xCosTable"));
extern char r3n_AGO3_CustomRipple_vDisplay[] __asm__(R3_ASM_NAME("AGO3_CustomRipple_vDisplay"));
extern char r3n_AGO3_CustomRipple_vProcess[] __asm__(R3_ASM_NAME("AGO3_CustomRipple_vProcess"));
extern char r3n_AGO3_HurricaneUpper_ulKillEnabled[] __asm__(R3_ASM_NAME("AGO3_HurricaneUpper_ulKillEnabled"));
extern char r3n_AGO3_HurricaneUpper_vDisplay[] __asm__(R3_ASM_NAME("AGO3_HurricaneUpper_vDisplay"));
extern char r3n_AGO3_HurricaneUpper_vProcess[] __asm__(R3_ASM_NAME("AGO3_HurricaneUpper_vProcess"));
extern char r3n_AGO3_Part_ulKillEnabled[] __asm__(R3_ASM_NAME("AGO3_Part_ulKillEnabled"));
extern char r3n_AGO3_Part_vDisplay[] __asm__(R3_ASM_NAME("AGO3_Part_vDisplay"));
extern char r3n_AGO3_Part_vDoNothing[] __asm__(R3_ASM_NAME("AGO3_Part_vDoNothing"));
extern char r3n_AGO3_Part_vProcess[] __asm__(R3_ASM_NAME("AGO3_Part_vProcess"));
extern char r3n_AGO3_SphericalRadiance_vDesInit[] __asm__(R3_ASM_NAME("AGO3_SphericalRadiance_vDesInit"));
extern char r3n_AGO3_SphericalRadiance_vDisplay[] __asm__(R3_ASM_NAME("AGO3_SphericalRadiance_vDisplay"));
extern char r3n_AGO3_SphericalRadiance_vProcess[] __asm__(R3_ASM_NAME("AGO3_SphericalRadiance_vProcess"));
extern char r3n_AGO3_g_stVtblCanRipple[] __asm__(R3_ASM_NAME("AGO3_g_stVtblCanRipple"));
extern char r3n_AGO3_g_stVtblLightExplosion[] __asm__(R3_ASM_NAME("AGO3_g_stVtblLightExplosion"));
extern char r3n_AGO3_g_stVtblOrientedTarget[] __asm__(R3_ASM_NAME("AGO3_g_stVtblOrientedTarget"));
MTH_tdxReal *AGO3_g_p_xCosTable = (void *)r3n_AGO2_g_a_xCosTable;   /* données+0xafb8 */
AGO3_tdstVTable AGO3_g_stVtblCustomRipple = {{(void *)(r3n_AGO3_g_stVtblOrientedTarget + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_CustomRipple_vProcess /* Process__17AGO3_CustomRippleFv : même code */, (void *)r3n_AGO3_CustomRipple_vDisplay /* Display__17AGO3_CustomRippleFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb0b8 */
AGO3_tdstVTable AGO3_g_stVtblHurricaneUpper = {{(void *)(r3n_AGO3_g_stVtblCanRipple + 40)}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_HurricaneUpper_ulKillEnabled /* Kill_Enabled__19AGO3_HurricaneUpperFv : même code */, (void *)r3n_AGO3_HurricaneUpper_vProcess /* Process__19AGO3_HurricaneUpperFv : même code */, (void *)r3n_AGO3_HurricaneUpper_vDisplay /* Display__19AGO3_HurricaneUpperFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb268 */
AGO3_tdstVTable AGO3_g_stVtblPart = {{0 /* données+0xb008 : cible sans nom */}, (void *)r3n_AGO3_Part_vDoNothing /* DesInit__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_vProcess /* Process__9AGO3_PartFv : même code */, (void *)r3n_AGO3_Part_vDisplay /* Display__9AGO3_PartFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb570 */
AGO3_tdstVTable AGO3_g_stVtblSphericalRadiance = {{(void *)(r3n_AGO3_g_stVtblLightExplosion + 40)}, (void *)r3n_AGO3_SphericalRadiance_vDesInit /* DesInit__22AGO3_SphericalRadianceFv : même code */, (void *)r3n_AGO3_Part_ulKillEnabled /* Kill_Enabled__9AGO3_PartFv : même code */, (void *)r3n_AGO3_SphericalRadiance_vProcess /* Process__22AGO3_SphericalRadianceFv : même code */, (void *)r3n_AGO3_SphericalRadiance_vDisplay /* Display__22AGO3_SphericalRadianceFP27GLD_tdstViewportAttributes_ : même code */};   /* données+0xb1d8 */
#endif /* R3_NATIVE */
