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
