/*
 * ago2.c — modules AGO2 et AGO3 : particules à fonctions de rappel, allocateur de blocs à poignées (AGO2_MEM, voir
 * ago.h). Globales : src/ago/globals.tsv.
 */
#include "ago.h"

extern ubiU32 AGO2_g_ulNbParts;
extern AGO2_tdstPart AGO2_g_a_stParts[];
extern GLD_tdstViewportAttributes *AGO2_g_p_stCurrentViewport;
extern AGO2_tdstMemBlock AGO2_g_a_stMemBlocks[];
extern ubiU8 AGO2_g_a_ucMemHeap[];
extern AGO2_tdstFreeZone AGO2_g_a_stFreeZones[];
extern ubiU32 AGO2_g_ulNextHandle;
extern ubiU32 AGO2_g_ulNbFreeZones;
extern ubiU32 AGO2_g_ulNbMemBlocks;

/* ---- AGO2_MEM ---- */

/* 0x21ff0 : données du bloc d'une poignée (après l'en-tête de 16 octets), NULL si la poignée est inconnue */
void *AGO2_MEM_GetPointerFromHandle(ubiU32 ulHandle)
{
    ubiU32 ulNb = AGO2_g_ulNbMemBlocks;
    ubiU32 i = 0;

    while (i < ulNb && ulHandle != AGO2_g_a_stMemBlocks[i].ulHandle)
        i++;
    if (i == ulNb)
        return NULL;
    return AGO2_g_a_stMemBlocks[i].p_ucBlock + AGO2_C_ulMemBlockHeaderSize;
}

/* 0x21f90 : tas vide, une seule zone libre (tout le tas). Fonction sans résultat dans l'original : r3 y vaut la
 * fin du tas, que le banc compare, d'où le résultat. */
ubiU8 *AGO2_MEM_Init(void)
{
    AGO2_g_ulNbMemBlocks = 0;
    AGO2_g_ulNextHandle = 1;
    AGO2_g_ulNbFreeZones = 1;
    AGO2_g_a_stFreeZones[0].p_ucStart = AGO2_g_a_ucMemHeap;
    AGO2_g_a_stFreeZones[0].p_ucEnd = AGO2_g_a_ucMemHeap + AGO2_C_ulMemHeapSize;
    AGO2_g_a_stFreeZones[0].ulSize = AGO2_C_ulMemHeapSize;
    return AGO2_g_a_ucMemHeap + AGO2_C_ulMemHeapSize;
}

/* 0x21d50 : compactage du tas. Les blocs sont recopiés, par adresse croissante, à la suite les uns des autres
 * depuis le début du tas ; il reste une seule zone libre (aucune si le tas est plein).
 * Fonction sans résultat dans l'original : r3 y vaut le début de la zone libre, que le banc compare. */
ubiU8 *AGO2_MEM_Shrink(void)
{
    AGO2_tdstFreeZone *p_stZone = &AGO2_g_a_stFreeZones[0];
    ubiU32 ulNb = AGO2_g_ulNbMemBlocks;
    ubiU8 *p_ucDest = AGO2_g_a_ucMemHeap;
    ubiU8 *p_ucNone = AGO2_g_a_ucMemHeap + AGO2_C_ulMemHeapSize + 1;   /* au-delà de toute adresse de bloc */
    ACP_tdxBool bFound;
    ubiU32 i, ulFree;

    AGO2_g_ulNbFreeZones = 1;
    p_stZone->p_ucStart = AGO2_g_a_ucMemHeap;
    p_stZone->p_ucEnd = AGO2_g_a_ucMemHeap + AGO2_C_ulMemHeapSize;
    p_stZone->ulSize = AGO2_C_ulMemHeapSize;
    for (i = 0; i < ulNb; i++)
        AGO2_g_a_stMemBlocks[i].bPlaced = 0;

    do {
        /* bloc non encore placé de plus petite adresse */
        ubiU8 *p_ucLowest = p_ucNone;
        ubiU32 ulLowest = 0;

        bFound = 0;
        ulNb = AGO2_g_ulNbMemBlocks;
        for (i = 0; i < ulNb; i++) {
            AGO2_tdstMemBlock *p_stBlock = &AGO2_g_a_stMemBlocks[i];

            if (p_stBlock->bPlaced == 0 && p_stBlock->p_ucBlock < p_ucLowest) {
                p_ucLowest = p_stBlock->p_ucBlock;
                ulLowest = i;
                bFound = 1;
            }
        }
        if (bFound) {
            AGO2_tdstMemBlock *p_stBlock = &AGO2_g_a_stMemBlocks[ulLowest];
            ubiU8 *p_ucFirstFree;
            ubiU32 ulSize;

            if (p_ucDest != p_ucLowest) {
                ubiU32 ulNbWords = p_stBlock->ulSize >> 2;
                ubiU32 *p_ulSrc = (ubiU32 *)p_ucLowest;
                ubiU32 *p_ulDst = (ubiU32 *)p_ucDest;

                while (ulNbWords-- != 0)
                    R3_CopyWord(p_ulDst++, p_ulSrc++);
            }
            p_ucFirstFree = p_stZone->p_ucStart;
            p_stBlock->bPlaced = 1;
            p_stBlock->p_ucBlock = p_ucDest;
            ulSize = p_stBlock->ulSize;
            p_stZone->p_ucStart = p_ucFirstFree + ulSize;
            p_ucDest += ulSize;
        }
    } while (bFound);

    ulFree = (ubiU32)(p_stZone->p_ucEnd - p_stZone->p_ucStart);
    p_stZone->ulSize = ulFree;
    if (ulFree == 0)
        AGO2_g_ulNbFreeZones = 0;
    return p_stZone->p_ucStart;
}

/* ---- particules ---- */

/* 0x20a80 : marque à détruire les particules d'un type et d'un canal */
void AGO2_vClearParticlesOfThatTypeWithChannel(ubiU32 ulType, ubiU32 ulChannel)
{
    ubiU32 ulNb = AGO2_g_ulNbParts;
    AGO2_tdstPart *p_stPart = AGO2_g_a_stParts;

    for (; ulNb != 0; ulNb--, p_stPart++)
        if (ulType == p_stPart->ulType && ulChannel == p_stPart->ulChannel)
            p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* 0x20b10 : marque à détruire les particules d'un type */
void AGO2_vClearParticlesOfThatType(ubiU32 ulType)
{
    ubiU32 ulNb = AGO2_g_ulNbParts;
    AGO2_tdstPart *p_stPart = AGO2_g_a_stParts;

    for (; ulNb != 0; ulNb--, p_stPart++)
        if (ulType == p_stPart->ulType)
            p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* 0x20b90 : première particule du type, ou NULL (le « b » du nom ment : c'est un pointeur) */
AGO2_tdstPart *AGO2_bIsTypeAlreadyExists(ubiU32 ulType)
{
    ubiU32 ulNb = AGO2_g_ulNbParts;
    ubiU32 i = 0;

    while (i < ulNb && ulType != AGO2_g_a_stParts[i].ulType)
        i++;
    if (i == ulNb)
        return NULL;
    return &AGO2_g_a_stParts[i];
}

/* 0x1ff80 : éclair entre la position et l'extrémité, puis la particule meurt.
 * Résultat : ce que GLI_v_DisplayLightning laisse dans r3 (l'original le laisse à son appelant). */
ubiU32 AGO2_DisplayLightning(AGO2_tdstPart *p_stPart)
{
    ubiU32 ulRet = GLI_v_DisplayLightning(AGO2_g_p_stCurrentViewport, &p_stPart->stPosition, &p_stPart->stEnd,
                                          p_stPart->p_stMaterial, p_stPart->xSizeX);

    p_stPart->ulFlags |= AGO2_C_ulFlagDead;
    return ulRet;
}

/* 0x209d0 : sprite simple ; la particule meurt si le tracé le demande. Résultat : celui du tracé. */
ubiS32 AGO2_DisplayOrdinarySprite(AGO2_tdstPart *p_stPart)
{
    ubiS32 lRet;

    GLI_vSetGlobalAlpha(p_stPart->xAlpha);
    lRet = GLI_vDrawWorldSprite(&p_stPart->stPosition.xX, p_stPart->p_stMaterial, p_stPart->xSizeX,
                                p_stPart->xSizeY, AGO2_g_p_stCurrentViewport, p_stPart->ulSpriteFlags);
    if (lRet != 0)
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
    return lRet;
}

/* Un éclat de glace dans la direction (x, y, z) */
static ubiU32 AGO2_fn_ulIcePic(AGO2_tdstPart *p_stPart, float xLength, float xWidth, MTH3D_tdstVector *p_stAxis,
                               MTH3D_tdstVector *p_stOrtho1, MTH3D_tdstVector *p_stOrtho2, float x, float y, float z)
{
    p_stAxis->xX = x;
    p_stAxis->xY = y;
    p_stAxis->xZ = z;
    AGO_Define_OrthogonalVectors(p_stAxis, p_stOrtho1, p_stOrtho2);
    return DisplayIcePic(p_stPart, xLength, xWidth, p_stAxis, p_stOrtho1, p_stOrtho2);
}

#define AGO2_C_xIceDiag 0.707f                 /* composante d'une diagonale (≈ 1/√2) */

/* 0x19d90 : bloc de glace = 11 éclats : 5 axes (±X, ±Y, +Z) longs, puis 4 diagonales hautes et 2 basses.
 * Résultat : celui du dernier DisplayIcePic (laissé dans r3). */
ubiU32 AGO2_DisplayIce(AGO2_tdstPart *p_stPart)
{
    /* vecteurs de pile réutilisés d'un éclat à l'autre ; nuls au départ comme la pile du banc */
    MTH3D_tdstVector stAxis = { 0 }, stOrtho1 = { 0 }, stOrtho2 = { 0 };
    float xLength = 1.5f * p_stPart->xScale;
    float xWidth = 0.25f * xLength;
    const float d = AGO2_C_xIceDiag;

    AGO2_fn_ulIcePic(p_stPart, xLength, xWidth, &stAxis, &stOrtho1, &stOrtho2, 0.0f, 0.0f, 1.0f);
    AGO2_fn_ulIcePic(p_stPart, xLength, xWidth, &stAxis, &stOrtho1, &stOrtho2, 1.0f, 0.0f, 0.0f);
    AGO2_fn_ulIcePic(p_stPart, xLength, xWidth, &stAxis, &stOrtho1, &stOrtho2, -1.0f, 0.0f, 0.0f);
    AGO2_fn_ulIcePic(p_stPart, xLength, xWidth, &stAxis, &stOrtho1, &stOrtho2, 0.0f, 1.0f, 0.0f);
    AGO2_fn_ulIcePic(p_stPart, xLength, xWidth, &stAxis, &stOrtho1, &stOrtho2, 0.0f, -1.0f, 0.0f);
    xLength = 0.9f * p_stPart->xScale;
    AGO2_fn_ulIcePic(p_stPart, xLength, xWidth, &stAxis, &stOrtho1, &stOrtho2, d, d, d);
    AGO2_fn_ulIcePic(p_stPart, xLength, xWidth, &stAxis, &stOrtho1, &stOrtho2, -d, d, d);
    AGO2_fn_ulIcePic(p_stPart, xLength, xWidth, &stAxis, &stOrtho1, &stOrtho2, d, -d, d);
    AGO2_fn_ulIcePic(p_stPart, xLength, xWidth, &stAxis, &stOrtho1, &stOrtho2, -d, -d, d);
    xLength = 1.2f * p_stPart->xScale;
    AGO2_fn_ulIcePic(p_stPart, xLength, xWidth, &stAxis, &stOrtho1, &stOrtho2, d, d, -d);
    return AGO2_fn_ulIcePic(p_stPart, xLength, xWidth, &stAxis, &stOrtho1, &stOrtho2, -d, -d, -d);
}

/* ======================================================================================================
 * AGO3 (dans ce fichier : le banc ne relie pas les appels entre deux fichiers recompilés, et AGO3 appelle
 * AGO2_MEM_GetPointerFromHandle)
 * ====================================================================================================== */

extern ubiU32 AGO3_g_ulLastHandle;
extern ubiU32 AGO3_g_ulTransitionHandle;
extern AGO3_tdstDigitalScoreSlot AGO3_g_stDigitalScore;

/* 0x224f0 */
ubiU32 AGO3_dwGetLastHandle(void)
{
    return AGO3_g_ulLastHandle;
}

/* 0x28c70 : affiche le score numérique s'il existe.
 * Résultat : ce que l'original laisse dans r3 (la poignée nulle, ou le résultat de DisplayScore). */
ubiU32 AGO3_DisplayDigitalScore(GLD_tdstViewportAttributes *p_stVpt)
{
    ubiU32 ulHandle = AGO3_g_stDigitalScore.ulHandle;

    if (ulHandle == 0)
        return ulHandle;
    return DisplayScore__24AGO3_DigitalScoreDisplayFP27GLD_tdstViewportAttributes_(
        AGO2_MEM_GetPointerFromHandle(ulHandle), p_stVpt);
}

/* 0x25480 : affiche le message de chargement de la transition en cours, s'il y en a une (même résultat que
 * ci-dessus) */
ubiU32 AGO3_DisplayTransitionMessage(GLD_tdstViewportAttributes *p_stVpt)
{
    ubiU32 ulHandle = AGO3_g_ulTransitionHandle;

    if (ulHandle == 0)
        return ulHandle;
    return DisplayLoadingMessage__15AGO3_TransitionFP27GLD_tdstViewportAttributes_(
        AGO2_MEM_GetPointerFromHandle(ulHandle), p_stVpt);
}

/* ===================================================================================================== *
 * Affichage des groupes de particules AGO2 (feuilles, abeilles, flot, pluie) — lot jeu
 * ===================================================================================================== */
#include "../platform/r3_port.h"

extern GLD_tdstViewportAttributes *AGO2_g_p_stCurrentViewport;

void GLI_vDisplaySerialLeaves(GLD_tdstViewportAttributes *p_stVpt, void *d_stLeaves, ubiS32 lNb, void *p_stMaterial,
                              MTH_tdxReal xSizeX, MTH_tdxReal xSizeY);
void GLI_vDisplaySerialFlow(GLD_tdstViewportAttributes *p_stVpt, void *d_stDrops, ubiS32 lNb, void *p_stMaterial,
                            MTH_tdxReal xSizeX, MTH_tdxReal xSizeY);
void GLI_vDisplaySerialBees(GLD_tdstViewportAttributes *p_stVpt, void *d_stBees, ubiS32 lNb, void *p_stMaterial,
                            void *p_stMaterial2, MTH_tdxReal xSizeX, MTH_tdxReal xSizeY);
void GLI_vDisplaySerialParticleRain(GLD_tdstViewportAttributes *p_stVpt, void *d_stDrops, ubiS32 lNb,
                                    void *p_stMaterial, MTH_tdxReal xSizeX, MTH_tdxReal xSizeY);
void AGO2_DisplayFlowMotionBlur(AGO2_Part_ *p_stPart);
void AGO2_DisplayLeaves(AGO2_Part_ *p_stPart);
void AGO2_DisplayFlow(AGO2_Part_ *p_stPart);
void AGO2_DisplayBees(AGO2_Part_ *p_stPart);
void AGO2_DisplayRainParticleSpriteGroup(AGO2_Part_ *p_stPart);

/* 0x20250 — flou de mouvement du flot : rien d'affiché ; message si la poignée des particules est perdue */
void AGO2_DisplayFlowMotionBlur(AGO2_Part_ *p_stPart)
{
    if (p_stPart->ulMemHandle != 0 && AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle) == NULL)
        printf("AGO2MEM DECONNE UN MAX !!!\n");
}

/* 0x1d5e0 */
void AGO2_DisplayLeaves(AGO2_Part_ *p_stPart)
{
    void *d_vParticles;

    if (p_stPart->ulMemHandle == 0)
        return;
    d_vParticles = AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (d_vParticles == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return;
    }
    GLI_vDisplaySerialLeaves(AGO2_g_p_stCurrentViewport, d_vParticles, p_stPart->lNbParticles, p_stPart->p_stMaterial,
                             p_stPart->xSizeX, p_stPart->xSizeY);
}

/* 0x202d0 */
void AGO2_DisplayFlow(AGO2_Part_ *p_stPart)
{
    void *d_vParticles;

    if (p_stPart->ulMemHandle == 0)
        return;
    d_vParticles = AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (d_vParticles == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return;
    }
    GLI_vDisplaySerialFlow(AGO2_g_p_stCurrentViewport, d_vParticles, p_stPart->lNbParticles, p_stPart->p_stMaterial,
                           p_stPart->xSizeX, p_stPart->xSizeY);
}

/* 0x1cc50 */
void AGO2_DisplayBees(AGO2_Part_ *p_stPart)
{
    void *d_vParticles;

    if (p_stPart->ulMemHandle == 0)
        return;
    d_vParticles = AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (d_vParticles == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return;
    }
    GLI_vDisplaySerialBees(AGO2_g_p_stCurrentViewport, d_vParticles, p_stPart->lNbParticles, p_stPart->p_stMaterial,
                           p_stPart->p_vMaterial2, p_stPart->xSizeX, p_stPart->xSizeY);
}

/* 0x1f2e0 — pluie (rien si le groupe est vide) */
void AGO2_DisplayRainParticleSpriteGroup(AGO2_Part_ *p_stPart)
{
    void *d_vParticles;

    if (p_stPart->ulMemHandle == 0)
        return;
    d_vParticles = AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (d_vParticles == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return;
    }
    if (p_stPart->lNbParticles == 0)
        return;
    GLI_vDisplaySerialParticleRain(AGO2_g_p_stCurrentViewport, d_vParticles, p_stPart->lNbParticles,
                                   p_stPart->p_stMaterial, p_stPart->xSizeX, p_stPart->xSizeY);
}

/* ===================================================================================================== *
 * Réinitialisations AGO2 et AGO3 (lot jeu)
 * ===================================================================================================== */

#define AGO2_C_lNbCosValues 512
#define AGO2_C_xCosStep 0x1.921fb6p-7f        /* 2 pi / 512 */
#define AGO3_C_ulMaxParts 2048
#define AGO3_C_ulTypeOffset 10000

extern ubiU32 AGO2_g_ulNbParts;
extern MTH_tdxReal AGO2_g_a_xCosTable[AGO2_C_lNbCosValues];
extern ubiU32 AGO3_g_a_ulPartHandles[AGO3_C_ulMaxParts];
extern ubiU32 AGO3_g_ulReInitId;
extern ubiU32 AGO3_g_bReInitInProgress;

void AGO3_vAddPart(ubiU32 ulType, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2, void *p_stMaterial,
                   MTH_tdxReal xSize, MTH3D_tdstVector *p_stPos3, MTH3D_tdstVector *p_stPos4, void *p_stMaterial2,
                   MTH_tdxReal xSize2);
void AGO2_vReInit(void);
void AGO3_ReInit(ubiU32 ulId, ubiU32 ulType, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                 void *p_stMaterial, MTH_tdxReal xSize);

/* 0x217a0 — aucune particule, tas vidé, table des cosinus (512 pas sur un tour) */
void AGO2_vReInit(void)
{
    MTH_tdxReal xAngle = 0.0f;
    ubiS32 i;

    AGO2_g_ulNbParts = 0;
    AGO2_MEM_Init();
    for (i = 0; i < AGO2_C_lNbCosValues; i++) {
        AGO2_g_a_xCosTable[i] = (MTH_tdxReal)cos((double)xAngle);
        xAngle += AGO2_C_xCosStep;
    }
}

/* 0x22340 — recrée la particule AGO3 d'identifiant ulId si elle existe (type - 10000) */
void AGO3_ReInit(ubiU32 ulId, ubiU32 ulType, MTH3D_tdstVector *p_stPos1, MTH3D_tdstVector *p_stPos2,
                 void *p_stMaterial, MTH_tdxReal xSize)
{
    ubiU32 i;

    AGO3_g_ulReInitId = 0;
    for (i = 0; i < AGO3_C_ulMaxParts; i++) {
        if (ulId == AGO3_g_a_ulPartHandles[i]) {
            AGO3_g_ulReInitId = ulId;
            AGO3_g_bReInitInProgress = 1;
            AGO3_vAddPart(ulType - AGO3_C_ulTypeOffset, p_stPos1, p_stPos2, p_stMaterial, xSize, NULL, NULL, NULL,
                          0.0f);
            AGO3_g_bReInitInProgress = 0;
            return;
        }
    }
}

/* ===================================================================================================== *
 * Traitement de toutes les particules AGO2, ballons (lot jeu)
 * ===================================================================================================== */

typedef void (*AGO2_tdfnPartCallback)(AGO2_Part_ *p_stPart);

/* Ballon d'un groupe (116 octets, vue d'après AGO2_DisplayBalloon) */
typedef struct AGO2_tdstBalloon {
    ubiU8 aUnknown00[12];
    MTH3D_tdstVector a4_stCorner[4];          /* +0x0c coins du quadrilatère */
    ubiU8 aUnknown3c[0x54 - 0x3c];
    MTH_tdxReal a4_xUV[4];                    /* +0x54 coordonnées de texture */
    MTH_tdxReal xAlpha;                       /* +0x64 */
    ubiU32 ulUnknown68;
    ubiU32 bDisplayed;                        /* +0x6c */
    ubiU32 ulUnknown70;
} AGO2_tdstBalloon;
_Static_assert(sizeof(AGO2_tdstBalloon) == 116, "AGO2_tdstBalloon");


extern AGO2_Part_ AGO2_g_a_stParts[];

void AGO2_MEM_FreeFromHandle(ubiU32 ulHandle);
void GLI_vSetGlobalAlpha(MTH_tdxReal xAlpha);
void GLI_vDrawWorldQuadWithUVs(GLD_tdstViewportAttributes *p_stVpt, MTH_tdxReal *p_xA, MTH_tdxReal *p_xB,
                               MTH_tdxReal *p_xC, MTH_tdxReal *p_xD, MTH_tdxReal xU0, MTH_tdxReal xV0,
                               MTH_tdxReal xU1, MTH_tdxReal xV1, void *p_stMaterial);
void AGO2_vDestroyAllParts(void);
void AGO2_vProcessAllParts(void);
void AGO2_DisplayBalloon(AGO2_Part_ *p_stPart);

/* 0x21070 — retire les particules mortes (leurs blocs libérés) en tassant le tableau */
void AGO2_vDestroyAllParts(void)
{
    AGO2_Part_ *p_stPart = AGO2_g_a_stParts;
    AGO2_Part_ *p_stDst = AGO2_g_a_stParts;
    ubiU32 ulNb = AGO2_g_ulNbParts;
    ubiU32 ulNbDead = 0;
    ubiU32 i;

    for (i = 0; i < ulNb; i++, p_stPart++) {
        if (p_stPart->ulFlags & AGO2_C_ulFlagDead) {
            if (p_stPart->ulMemHandle != 0)
                AGO2_MEM_FreeFromHandle(p_stPart->ulMemHandle);
            ulNbDead++;
        } else {
            if (p_stPart != p_stDst)
                R3_MemMove(p_stDst, p_stPart, sizeof(AGO2_Part_));
            p_stDst++;
        }
    }
    AGO2_g_ulNbParts -= ulNbDead;
}

/* 0x20f90 — retire les mortes, puis appelle les trois rappels de traitement de chaque particule */
void AGO2_vProcessAllParts(void)
{
    AGO2_Part_ *p_stPart;
    AGO2_tdfnPartCallback p_fnCallback;
    ubiU32 i;
    ubiS32 l;

    AGO2_vDestroyAllParts();
    p_stPart = AGO2_g_a_stParts;
    for (i = 0; i < AGO2_g_ulNbParts; i++, p_stPart++) {
        for (l = 1; l <= 3; l++) {
            p_fnCallback = (AGO2_tdfnPartCallback)p_stPart->a_p_vCallbacks[l];
            if (p_fnCallback != NULL)
                p_fnCallback(p_stPart);
        }
    }
}

/* 0x1a440 — ballons visibles (transparence non nulle) ; poignée perdue : message et particule tuée */
void AGO2_DisplayBalloon(AGO2_Part_ *p_stPart)
{
    AGO2_tdstBalloon *p_stBalloon;
    ubiU32 i;

    p_stBalloon = (AGO2_tdstBalloon *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stBalloon == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return;
    }
    for (i = 0; i < (ubiU32)p_stPart->lNbParticles; i++, p_stBalloon++) {
        if (p_stBalloon->xAlpha > 0.0f) {
            GLI_vSetGlobalAlpha(p_stBalloon->xAlpha);
            GLI_vDrawWorldQuadWithUVs(AGO2_g_p_stCurrentViewport, &p_stBalloon->a4_stCorner[0].xX,
                                      &p_stBalloon->a4_stCorner[1].xX, &p_stBalloon->a4_stCorner[2].xX,
                                      &p_stBalloon->a4_stCorner[3].xX, p_stBalloon->a4_xUV[0],
                                      p_stBalloon->a4_xUV[1], p_stBalloon->a4_xUV[2], p_stBalloon->a4_xUV[3],
                                      p_stPart->p_stMaterial);
            p_stBalloon->bDisplayed = 1;
        }
    }
}

/* ===================================================================================================== *
 * Champ de force, extinction du feu et du flot (lot jeu)
 * ===================================================================================================== */

/* Particule de feu ou de flot (64 octets, vue d'après les fondus) */
typedef struct AGO2_tdstFadingParticle {
    ubiU8 aUnknown00[0x20];
    MTH_tdxReal xLife;                        /* +0x20 décrémentée à chaque trame, la particule s'éteint à 0 */
    ubiU32 ulFlags;                           /* +0x24 AGO2_C_ulFlagDead */
    ubiU8 aUnknown28[0x18];
} AGO2_tdstFadingParticle;
_Static_assert(sizeof(AGO2_tdstFadingParticle) == 64, "AGO2_tdstFadingParticle");

#define AGO2_C_xForceFieldAlphaScale 255.0f

extern MTH_tdxReal AGO_g_xFrameParam;

void AGO2_DisplayForceField(AGO2_Part_ *p_stPart);
void AGO2_FadeFire(AGO2_Part_ *p_stPart);
void AGO2_FadeFlow(AGO2_Part_ *p_stPart);

/* 0x1a540 — comme AGO2_DisplayBalloon, transparence × 255 */
void AGO2_DisplayForceField(AGO2_Part_ *p_stPart)
{
    AGO2_tdstBalloon *p_stQuad;
    ubiU32 i;

    p_stQuad = (AGO2_tdstBalloon *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stQuad == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return;
    }
    for (i = 0; i < (ubiU32)p_stPart->lNbParticles; i++, p_stQuad++) {
        if (p_stQuad->xAlpha > 0.0f) {
            GLI_vSetGlobalAlpha(AGO2_C_xForceFieldAlphaScale * p_stQuad->xAlpha);
            GLI_vDrawWorldQuadWithUVs(AGO2_g_p_stCurrentViewport, &p_stQuad->a4_stCorner[0].xX,
                                      &p_stQuad->a4_stCorner[1].xX, &p_stQuad->a4_stCorner[2].xX,
                                      &p_stQuad->a4_stCorner[3].xX, p_stQuad->a4_xUV[0], p_stQuad->a4_xUV[1],
                                      p_stQuad->a4_xUV[2], p_stQuad->a4_xUV[3], p_stPart->p_stMaterial);
            p_stQuad->bDisplayed = 1;
        }
    }
}

/* Extinction commune au feu et au flot : la vie de chaque particule baisse de (trame × vitesse en +0x5c) ; le
 * groupe meurt quand plus aucune particule ne vit (ou s'il n'a pas de bloc) */
static void AGO2_fn_vFade(AGO2_Part_ *p_stPart)
{
    AGO2_tdstFadingParticle *p_stParticle;
    MTH_tdxReal xDecrease;
    MTH_tdxReal xLife;
    ubiU32 bAlive = 0;
    ubiU32 i;

    if (p_stPart->ulMemHandle == 0) {
        p_stPart->lNbParticles = 0;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return;
    }
    p_stParticle = (AGO2_tdstFadingParticle *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stParticle == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return;
    }
    xDecrease = AGO_g_xFrameParam * p_stPart->xFadeSpeed;
    for (i = 0; i < (ubiU32)p_stPart->lNbParticles; i++, p_stParticle++) {
        if (p_stParticle->ulFlags & AGO2_C_ulFlagDead)
            continue;
        xLife = p_stParticle->xLife - xDecrease;
        p_stParticle->xLife = xLife;
        if (xLife < 0.0f) {
            p_stParticle->xLife = 0.0f;
            p_stParticle->ulFlags |= AGO2_C_ulFlagDead;
        } else {
            bAlive = 1;
        }
    }
    if (bAlive == 0)
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* 0x1c6f0 */
void AGO2_FadeFire(AGO2_Part_ *p_stPart)
{
    AGO2_fn_vFade(p_stPart);
}

/* 0x20120 */
void AGO2_FadeFlow(AGO2_Part_ *p_stPart)
{
    AGO2_fn_vFade(p_stPart);
}

/* ===================================================================================================== *
 * Mouvement du feu et du flot (lot jeu)
 * ===================================================================================================== */

/* Particule de feu ou de flot en mouvement (mêmes 64 octets que AGO2_tdstFadingParticle) */
typedef struct AGO2_tdstMovingParticle {
    MTH3D_tdstVector stPosition;              /* +0x00 */
    ubiU32 ulUnknown0c;
    MTH3D_tdstVector stSpeed;                 /* +0x10 */
    MTH_tdxReal xLife;                        /* +0x1c */
    ubiU32 ulUnknown20;
    ubiU32 ulFlags;                           /* +0x24 AGO2_C_ulFlagDead */
    ubiU8 aUnknown28[8];
    MTH3D_tdstVector stPreviousPosition;      /* +0x30 position de la trame précédente (flot) */
    ubiU32 ulUnknown3c;
} AGO2_tdstMovingParticle;
_Static_assert(sizeof(AGO2_tdstMovingParticle) == 64, "AGO2_tdstMovingParticle");

#define AGO2_C_xMaxFrameLength 0.0333333351f  /* 1/30 s */
#define AGO2_C_xGravity 9.81000042f
#define AGO2_C_xFlowGravityScale 2.0f

void AGO2_ProcessFire(AGO2_Part_ *p_stPart);
void AGO2_ProcessFlow(AGO2_Part_ *p_stPart);

/* Bloc des particules d'un groupe ; groupe sans bloc : tué ; poignée perdue : message (NULL dans les deux cas) */
static AGO2_tdstMovingParticle *AGO2_fn_p_stGetMovingParticles(AGO2_Part_ *p_stPart)
{
    AGO2_tdstMovingParticle *d_stParticles;

    if (p_stPart->ulMemHandle == 0) {
        p_stPart->lNbParticles = 0;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return NULL;
    }
    d_stParticles = (AGO2_tdstMovingParticle *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (d_stParticles == NULL)
        printf("AGO2MEM DECONNE UN MAX !!!\n");
    return d_stParticles;
}

/* 0x1c820 — flammes : montent (vitesse verticale + 9,81 × durée), durée de trame bornée à 1/30 s */
void AGO2_ProcessFire(AGO2_Part_ *p_stPart)
{
    AGO2_tdstMovingParticle *p_stParticle;
    MTH_tdxReal xFrame;
    MTH_tdxReal xRise;
    MTH_tdxReal xSpeedZ;
    ubiU32 i;

    p_stParticle = AGO2_fn_p_stGetMovingParticles(p_stPart);
    if (p_stParticle == NULL)
        return;
    xFrame = (AGO_g_xFrameParam > AGO2_C_xMaxFrameLength) ? AGO2_C_xMaxFrameLength : AGO_g_xFrameParam;
    xRise = AGO2_C_xGravity * xFrame;
    for (i = 0; i < (ubiU32)p_stPart->lNbParticles; i++, p_stParticle++) {
        if (p_stParticle->ulFlags & AGO2_C_ulFlagDead)
            continue;
        xSpeedZ = p_stParticle->stSpeed.xZ + xRise;
        p_stParticle->stSpeed.xZ = xSpeedZ;
        p_stParticle->stPosition.xX = R3_FMA(p_stParticle->stSpeed.xX, xFrame, p_stParticle->stPosition.xX);
        p_stParticle->stPosition.xY = R3_FMA(p_stParticle->stSpeed.xY, xFrame, p_stParticle->stPosition.xY);
        p_stParticle->stPosition.xZ = R3_FMA(xSpeedZ, xFrame, p_stParticle->stPosition.xZ);
    }
}

/* 0x20380 — flot : chute (2 × 9,81 × durée) ; la position d'avant le pas (calculée à rebours) est gardée */
void AGO2_ProcessFlow(AGO2_Part_ *p_stPart)
{
    AGO2_tdstMovingParticle *p_stParticle;
    MTH_tdxReal xFrame;
    MTH_tdxReal xFall;
    MTH_tdxReal xSpeedZ;
    MTH_tdxReal xPrevX, xPrevZ;
    ubiU32 i;

    p_stParticle = AGO2_fn_p_stGetMovingParticles(p_stPart);
    if (p_stParticle == NULL)
        return;
    xFrame = AGO_g_xFrameParam;
    xFall = AGO2_C_xFlowGravityScale * (AGO2_C_xGravity * xFrame);
    for (i = 0; i < (ubiU32)p_stPart->lNbParticles; i++, p_stParticle++) {
        if (p_stParticle->ulFlags & AGO2_C_ulFlagDead)
            continue;
        xSpeedZ = p_stParticle->stSpeed.xZ - xFall;
        p_stParticle->stSpeed.xZ = xSpeedZ;
        /* fnmsubs : -(v × t - p) */
        xPrevX = -R3_FMS(p_stParticle->stSpeed.xX, xFrame, p_stParticle->stPosition.xX);
        xPrevZ = -R3_FMS(xSpeedZ, xFrame, p_stParticle->stPosition.xZ);
        p_stParticle->stPreviousPosition.xX = xPrevX;
        p_stParticle->stPreviousPosition.xY = -R3_FMS(p_stParticle->stSpeed.xY, xFrame, p_stParticle->stPosition.xY);
        p_stParticle->stPreviousPosition.xZ = xPrevZ;
        p_stParticle->stPosition.xX = R3_FMA(p_stParticle->stSpeed.xX, xFrame, p_stParticle->stPosition.xX);
        p_stParticle->stPosition.xY = R3_FMA(p_stParticle->stSpeed.xY, xFrame, p_stParticle->stPosition.xY);
        p_stParticle->stPosition.xZ = R3_FMA(xSpeedZ, xFrame, p_stParticle->stPosition.xZ);
    }
}
