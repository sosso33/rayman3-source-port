/*
 * ago2.c — modules AGO2 et AGO3 : particules à fonctions de rappel, allocateur de blocs à poignées (AGO2_MEM, voir
 * ago.h). Globales : src/ago/globals.tsv.
 * EN: ago2.c — AGO2 and AGO3 modules: particles with callback functions, handle-based block allocator (AGO2_MEM, see
 * ago.h). Globals: src/ago/globals.tsv.
 */
#include "ago.h"

extern ubiU32 AGO2_g_ulNbParts;
extern AGO2_tdstPart AGO2_g_a_stParts[];
extern GLD_tdstViewportAttributes *AGO2_g_p_stCurrentViewport;
extern AGO2_tdstMemBlock AGO2_g_a_stMemBlocks[];
#ifdef R3_NATIVE
/* natif : tas aligné sur 16 (s'applique à la définition générée plus bas), pour que les données des blocs
 * (bloc + 16, tailles multiples de 16) soient alignées pour les pointeurs et les vecteurs
 * EN: native: heap aligned on 16 (applies to the definition generated below), so that block data
 * (block + 16, sizes multiple of 16) is aligned for pointers and vectors */
extern ubiU8 AGO2_g_a_ucMemHeap[] __attribute__((aligned(16)));
#else
extern ubiU8 AGO2_g_a_ucMemHeap[];
#endif
extern AGO2_tdstFreeZone AGO2_g_a_stFreeZones[];
extern ubiU32 AGO2_g_ulNextHandle;
extern ubiU32 AGO2_g_ulNbFreeZones;
extern ubiU32 AGO2_g_ulNbMemBlocks;

/* ---- AGO2_MEM ---- */

#ifdef R3_NATIVE
/* mise au point du tas (port/glue/r3_agocheck.c) : tailles demandées, empoisonnement ASan hors des données des blocs
 * EN: heap debugging (port/glue/r3_agocheck.c): requested sizes, ASan poisoning outside block data */
void R3N_fn_vAgoMemNoteAlloc(ubiU32 ulHandle, ubiU32 ulSize);
void R3N_fn_vAgoMemUnpoison(void);
void R3N_fn_vAgoMemRepoison(void);
void R3N_fn_vAgoMemNoteShrink(void);
void R3N_fn_vAgoMemNoteFree(ubiU32 ulHandle, void *p_vCaller);
#endif

/* 0x21ff0 : données du bloc d'une poignée (après l'en-tête de 16 octets), NULL si la poignée est inconnue
 * EN: data of a handle's block (after the 16-byte header), NULL if the handle is unknown */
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
 * fin du tas, que le banc compare, d'où le résultat.
 * EN: empty heap, a single free zone (the whole heap). Function with no result in the original: r3 holds the
 * end of the heap there, which the test bench compares, hence the result. */
ubiU8 *AGO2_MEM_Init(void)
{
    AGO2_g_ulNbMemBlocks = 0;
    AGO2_g_ulNextHandle = 1;
    AGO2_g_ulNbFreeZones = 1;
    AGO2_g_a_stFreeZones[0].p_ucStart = AGO2_g_a_ucMemHeap;
    AGO2_g_a_stFreeZones[0].p_ucEnd = AGO2_g_a_ucMemHeap + AGO2_C_ulMemHeapSize;
    AGO2_g_a_stFreeZones[0].ulSize = AGO2_C_ulMemHeapSize;
#ifdef R3_NATIVE
    R3N_fn_vAgoMemRepoison();
#endif
    return AGO2_g_a_ucMemHeap + AGO2_C_ulMemHeapSize;
}

/* 0x21d50 : compactage du tas. Les blocs sont recopiés, par adresse croissante, à la suite les uns des autres
 * depuis le début du tas ; il reste une seule zone libre (aucune si le tas est plein).
 * Fonction sans résultat dans l'original : r3 y vaut le début de la zone libre, que le banc compare.
 * EN: heap compaction. Blocks are copied, by increasing address, one after the other
 * from the start of the heap; a single free zone remains (none if the heap is full).
 * Function with no result in the original: r3 holds the start of the free zone there, which the bench compares. */
ubiU8 *AGO2_MEM_Shrink(void)
{
    AGO2_tdstFreeZone *p_stZone = &AGO2_g_a_stFreeZones[0];
    ubiU32 ulNb = AGO2_g_ulNbMemBlocks;
    ubiU8 *p_ucDest = AGO2_g_a_ucMemHeap;
    ubiU8 *p_ucNone = AGO2_g_a_ucMemHeap + AGO2_C_ulMemHeapSize + 1;   /* au-delà de toute adresse de bloc
                                                                        * EN: beyond any block address */
    ACP_tdxBool bFound;
    ubiU32 i, ulFree;

#ifdef R3_NATIVE
    R3N_fn_vAgoMemUnpoison();
#endif
    AGO2_g_ulNbFreeZones = 1;
    p_stZone->p_ucStart = AGO2_g_a_ucMemHeap;
    p_stZone->p_ucEnd = AGO2_g_a_ucMemHeap + AGO2_C_ulMemHeapSize;
    p_stZone->ulSize = AGO2_C_ulMemHeapSize;
    for (i = 0; i < ulNb; i++)
        AGO2_g_a_stMemBlocks[i].bPlaced = 0;

    do {
        /* bloc non encore placé de plus petite adresse | EN: not-yet-placed block of smallest address */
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
#ifdef R3_NATIVE
    R3N_fn_vAgoMemNoteShrink();
    R3N_fn_vAgoMemRepoison();
#endif
    return p_stZone->p_ucStart;
}

/* ---- particules ---- | EN: ---- particles ---- */

/* 0x20a80 : marque à détruire les particules d'un type et d'un canal
 * EN: marks for destruction the particles of a type and a channel */
void AGO2_vClearParticlesOfThatTypeWithChannel(ubiU32 ulType, ubiU32 ulChannel)
{
    ubiU32 ulNb = AGO2_g_ulNbParts;
    AGO2_tdstPart *p_stPart = AGO2_g_a_stParts;

    for (; ulNb != 0; ulNb--, p_stPart++)
        if (ulType == p_stPart->ulType && ulChannel == p_stPart->ulChannel)
            p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* 0x20b10 : marque à détruire les particules d'un type | EN: marks for destruction the particles of a type */
void AGO2_vClearParticlesOfThatType(ubiU32 ulType)
{
    ubiU32 ulNb = AGO2_g_ulNbParts;
    AGO2_tdstPart *p_stPart = AGO2_g_a_stParts;

    for (; ulNb != 0; ulNb--, p_stPart++)
        if (ulType == p_stPart->ulType)
            p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* 0x20b90 : première particule du type, ou NULL (le « b » du nom ment : c'est un pointeur)
 * EN: first particle of the type, or NULL (the "b" in the name lies: it is a pointer) */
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
 * Résultat : ce que GLI_v_DisplayLightning laisse dans r3 (l'original le laisse à son appelant).
 * EN: lightning between the position and the end, then the particle dies.
 * Result: what GLI_v_DisplayLightning leaves in r3 (the original leaves it to its caller). */
ubiU32 AGO2_DisplayLightning(AGO2_tdstPart *p_stPart)
{
    ubiU32 ulRet = GLI_v_DisplayLightning(AGO2_g_p_stCurrentViewport, &p_stPart->stPosition, &p_stPart->stEnd,
                                          p_stPart->p_stMaterial, p_stPart->xSizeX);

    p_stPart->ulFlags |= AGO2_C_ulFlagDead;
    return ulRet;
}

/* 0x209d0 : sprite simple ; la particule meurt si le tracé le demande. Résultat : celui du tracé.
 * EN: simple sprite; the particle dies if the draw asks for it. Result: that of the draw. */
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

/* Base d'un éclat de glace tournée d'un angle fixe (supposé : pour que les éclats ne soient pas alignés sur les
 * axes) : rotation dans le plan YZ (cos ≈ 0,532, sin ≈ 0,847) puis dans le plan XZ (cos ≈ -0,444, sin ≈ -0,896)
 * EN: Basis of an ice shard rotated by a fixed angle (assumed: so that the shards are not aligned with the
 * axes): rotation in the YZ plane (cos ≈ 0.532, sin ≈ 0.847) then in the XZ plane (cos ≈ -0.444, sin ≈ -0.896) */
#define AGO2_C_xIceRotSinA 0.846831858f
#define AGO2_C_xIceRotCosA 0.531860709f
#define AGO2_C_xIceRotCosB -0.444130599f
#define AGO2_C_xIceRotSinB -0.895962059f

static void AGO2_fn_vRotateIceVector(MTH3D_tdstVector *p_stOut, const MTH3D_tdstVector *p_stIn)
{
    MTH_tdxReal xT = R3_FMA(AGO2_C_xIceRotSinA, -p_stIn->xY, AGO2_C_xIceRotCosA * p_stIn->xZ);

    p_stOut->xX = R3_FMA(AGO2_C_xIceRotCosB, p_stIn->xX, AGO2_C_xIceRotSinB * xT);
    p_stOut->xY = R3_FMA(AGO2_C_xIceRotCosA, p_stIn->xY, AGO2_C_xIceRotSinA * p_stIn->xZ);
    p_stOut->xZ = R3_FMS(AGO2_C_xIceRotSinB, -p_stIn->xX, AGO2_C_xIceRotCosB * xT);
}

/* 0x1a0f0 : un éclat de glace : deux quadrilatères croisés (UV 0..1) de la position de la particule à la pointe
 * position + xLength × axe, de demi-largeur xWidth le long des deux orthogonales (les trois vecteurs tournés par
 * AGO2_fn_vRotateIceVector). Résultat : ce que le second tracé laisse dans r3.
 * EN: an ice shard: two crossed quadrilaterals (UV 0..1) from the particle position to the tip
 * position + xLength × axis, of half-width xWidth along the two orthogonals (the three vectors rotated by
 * AGO2_fn_vRotateIceVector). Result: what the second draw leaves in r3. */
ubiU32 DisplayIcePic(AGO2_tdstPart *p_stPart, float xLength, float xWidth, MTH3D_tdstVector *p_stAxis,
                     MTH3D_tdstVector *p_stOrtho1, MTH3D_tdstVector *p_stOrtho2)
{
    MTH3D_tdstVector stO1, stO2, stAxis, stTip, stA, stB, stC;
    MTH_tdxReal xPosX, xPosY, xPosZ, xLeftX, xLeftY, xLeftZ;

    AGO2_fn_vRotateIceVector(&stO1, p_stOrtho1);
    AGO2_fn_vRotateIceVector(&stO2, p_stOrtho2);
    AGO2_fn_vRotateIceVector(&stAxis, p_stAxis);
    xPosX = p_stPart->stPosition.xX;
    xPosY = p_stPart->stPosition.xY;
    xPosZ = p_stPart->stPosition.xZ;
    xLeftX = xPosX - xWidth * stO1.xX;
    xLeftY = xPosY - xWidth * stO1.xY;
    xLeftZ = xPosZ - xWidth * stO1.xZ;
    stA.xX = xLeftX - xWidth * stO2.xX;
    stA.xY = xLeftY - xWidth * stO2.xY;
    stA.xZ = xLeftZ - xWidth * stO2.xZ;
    stB.xX = xLeftX + xWidth * stO2.xX;
    stB.xY = xLeftY + xWidth * stO2.xY;
    stB.xZ = xLeftZ + xWidth * stO2.xZ;
    stC.xX = xPosX + xWidth * stO1.xX;
    stC.xY = xPosY + xWidth * stO1.xY;
    stC.xZ = xPosZ + xWidth * stO1.xZ;
    stTip.xX = R3_FMA(xLength, stAxis.xX, xPosX);
    stTip.xY = R3_FMA(xLength, stAxis.xY, xPosY);
    stTip.xZ = R3_FMA(xLength, stAxis.xZ, xPosZ);
    GLI_vDrawWorldQuadWithUVs(AGO2_g_p_stCurrentViewport, &stA.xX, &stB.xX, &stC.xX, &stTip.xX, 0.0f, 0.0f, 1.0f,
                              1.0f, p_stPart->p_stMaterial);
    return GLI_vDrawWorldQuadWithUVs(AGO2_g_p_stCurrentViewport, &stB.xX, &stA.xX, &stTip.xX, &stC.xX, 0.0f, 0.0f,
                                     1.0f, 1.0f, p_stPart->p_stMaterial);
}

/* Un éclat de glace dans la direction (x, y, z) | EN: An ice shard in direction (x, y, z) */
static ubiU32 AGO2_fn_ulIcePic(AGO2_tdstPart *p_stPart, float xLength, float xWidth, MTH3D_tdstVector *p_stAxis,
                               MTH3D_tdstVector *p_stOrtho1, MTH3D_tdstVector *p_stOrtho2, float x, float y, float z)
{
    p_stAxis->xX = x;
    p_stAxis->xY = y;
    p_stAxis->xZ = z;
    AGO_Define_OrthogonalVectors(p_stAxis, p_stOrtho1, p_stOrtho2);
    return DisplayIcePic(p_stPart, xLength, xWidth, p_stAxis, p_stOrtho1, p_stOrtho2);
}

#define AGO2_C_xIceDiag 0.707f                 /* composante d'une diagonale (≈ 1/√2)
                                                * EN: component of a diagonal (≈ 1/√2) */

/* 0x19d90 : bloc de glace = 11 éclats : 5 axes (±X, ±Y, +Z) longs, puis 4 diagonales hautes et 2 basses.
 * Résultat : celui du dernier DisplayIcePic (laissé dans r3).
 * EN: ice block = 11 shards: 5 long axes (±X, ±Y, +Z), then 4 upper diagonals and 2 lower ones.
 * Result: that of the last DisplayIcePic (left in r3). */
ubiU32 AGO2_DisplayIce(AGO2_tdstPart *p_stPart)
{
    /* vecteurs de pile réutilisés d'un éclat à l'autre ; nuls au départ comme la pile du banc
     * EN: stack vectors reused from one shard to the next; zero at the start like the bench's stack */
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
 * ======================================================================================================
 * EN: ======================================================================================================
 * AGO3 (in this file: the test bench does not link calls between two rewritten files, and AGO3 calls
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

/* 0x28c70 : affiche le score numérique s'il existe | EN: displays the digital score if it exists */
void AGO3_DisplayDigitalScore(GLD_tdstViewportAttributes *p_stVpt)
{
    ubiU32 ulHandle = AGO3_g_stDigitalScore.ulHandle;

    if (ulHandle == 0)
        return;
#ifdef R3_NATIVE
    if (AGO2_MEM_GetPointerFromHandle(ulHandle) == NULL) {   /* détruit sans DesInit (non écrite)
                                                              * EN: destroyed without DesInit (not written) */
        AGO3_g_stDigitalScore.ulHandle = 0;
        return;
    }
#endif
    AGO3_DigitalScoreDisplay_vDisplayScore(
        (struct AGO3_tdstDigitalScoreDisplay *)AGO2_MEM_GetPointerFromHandle(ulHandle), p_stVpt);
}

/* 0x25480 : affiche le message de chargement de la transition en cours, s'il y en a une
 * EN: displays the loading message of the current transition, if there is one */
void AGO3_DisplayTransitionMessage(GLD_tdstViewportAttributes *p_stVpt)
{
    ubiU32 ulHandle = AGO3_g_ulTransitionHandle;

    if (ulHandle == 0)
        return;
    AGO3_Transition_vDisplayLoadingMessage((struct AGO3_tdstTransition *)AGO2_MEM_GetPointerFromHandle(ulHandle),
                                           p_stVpt);
}

/* ===================================================================================================== *
 * Affichage des groupes de particules AGO2 (feuilles, abeilles, flot, pluie) — lot jeu
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Display of AGO2 particle groups (leaves, bees, stream, rain) — game batch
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

/* 0x20250 — flou de mouvement du flot : rien d'affiché ; message si la poignée des particules est perdue
 * EN: stream motion blur: nothing displayed; message if the particle handle is lost */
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

/* 0x1f2e0 — pluie (rien si le groupe est vide) | EN: rain (nothing if the group is empty) */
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
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * AGO2 and AGO3 reinitializations (game batch)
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

/* 0x217a0 — aucune particule, tas vidé, table des cosinus (512 pas sur un tour)
 * EN: no particles, heap emptied, cosine table (512 steps per turn) */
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

/* 0x22340 — recrée la particule AGO3 d'identifiant ulId si elle existe (type - 10000)
 * EN: recreates the AGO3 particle of identifier ulId if it exists (type - 10000) */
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
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Processing of all AGO2 particles, balloons (game batch)
 * ===================================================================================================== */

typedef void (*AGO2_tdfnPartCallback)(AGO2_Part_ *p_stPart);

/* Ballon d'un groupe (116 octets) ; même disposition pour les éclats du champ de force
 * EN: Balloon of a group (116 bytes); same layout for the force field shards */
typedef struct AGO2_tdstBalloon {
    MTH3D_tdstVector stCenter;                /* +0x00 */
    MTH3D_tdstVector a4_stCorner[4];          /* +0x0c coins du quadrilatère | EN: +0x0c quadrilateral corners */
    MTH3D_tdstVector stAngularSpeed;          /* +0x3c vitesses de rotation autour de X, Y, Z (ballon)
                                               * EN: +0x3c rotation speeds around X, Y, Z (balloon) */
    MTH3D_tdstVector stSpeed;                 /* +0x48 */
    MTH_tdxReal a4_xUV[4];                    /* +0x54 coordonnées de texture | EN: +0x54 texture coordinates */
    MTH_tdxReal xAlpha;                       /* +0x64 */
    MTH_tdxReal xFadeSpeed;                   /* +0x68 */
    ubiU32 bDisplayed;                        /* +0x6c */
    MTH_tdxReal xGravityOrSpin;               /* +0x70 facteur de gravité (ballon), vitesse de rotation autour
                                               * de Z (champ de force)
                                               * EN: +0x70 gravity factor (balloon), rotation speed around
                                               * Z (force field) */
} AGO2_tdstBalloon;
_Static_assert(sizeof(AGO2_tdstBalloon) == 116, "AGO2_tdstBalloon");


extern AGO2_Part_ AGO2_g_a_stParts[];

void AGO2_MEM_FreeFromHandle(ubiU32 ulHandle);
void GLI_vSetGlobalAlpha(MTH_tdxReal xAlpha);
void AGO2_vDestroyAllParts(void);
void AGO2_vProcessAllParts(void);
void AGO2_DisplayBalloon(AGO2_Part_ *p_stPart);

/* 0x21070 — retire les particules mortes (leurs blocs libérés) en tassant le tableau
 * EN: removes dead particles (their blocks freed) by compacting the array */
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

/* 0x20f90 — retire les mortes, puis appelle les trois rappels de traitement de chaque particule
 * EN: removes the dead ones, then calls the three processing callbacks of each particle */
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

/* 0x1a440 — ballons visibles (transparence non nulle) ; poignée perdue : message et particule tuée
 * EN: visible balloons (non-zero transparency); lost handle: message and particle killed */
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
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Force field, fade-out of fire and stream (game batch)
 * ===================================================================================================== */

/* Particule de feu ou de flot (64 octets, vue d'après les fondus)
 * EN: Fire or stream particle (64 bytes, view from the fades) */
typedef struct AGO2_tdstFadingParticle {
    ubiU8 aUnknown00[0x20];
    MTH_tdxReal xLife;                        /* +0x20 décrémentée à chaque trame, la particule s'éteint à 0
                                               * EN: +0x20 decremented each frame, the particle goes out at 0 */
    ubiU32 ulFlags;                           /* +0x24 AGO2_C_ulFlagDead */
    ubiU8 aUnknown28[0x18];
} AGO2_tdstFadingParticle;
_Static_assert(sizeof(AGO2_tdstFadingParticle) == 64, "AGO2_tdstFadingParticle");

#define AGO2_C_xForceFieldAlphaScale 255.0f

extern MTH_tdxReal AGO_g_xFrameParam;

void AGO2_DisplayForceField(AGO2_Part_ *p_stPart);
void AGO2_FadeFire(AGO2_Part_ *p_stPart);
void AGO2_FadeFlow(AGO2_Part_ *p_stPart);

/* 0x1a540 — comme AGO2_DisplayBalloon, transparence × 255 | EN: like AGO2_DisplayBalloon, transparency × 255 */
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
 * groupe meurt quand plus aucune particule ne vit (ou s'il n'a pas de bloc)
 * EN: Fade-out common to fire and stream: the life of each particle drops by (frame × speed at +0x5c); the
 * group dies when no particle is alive anymore (or if it has no block) */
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
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Movement of fire and stream (game batch)
 * ===================================================================================================== */

/* Particule de feu ou de flot en mouvement (mêmes 64 octets que AGO2_tdstFadingParticle)
 * EN: Moving fire or stream particle (same 64 bytes as AGO2_tdstFadingParticle) */
typedef struct AGO2_tdstMovingParticle {
    MTH3D_tdstVector stPosition;              /* +0x00 */
    ubiU32 ulUnknown0c;
    MTH3D_tdstVector stSpeed;                 /* +0x10 */
    ubiU32 ulUnknown1c;
    MTH_tdxReal xLife;                        /* +0x20 (= AGO2_tdstFadingParticle.xLife) */
    ubiU32 ulFlags;                           /* +0x24 AGO2_C_ulFlagDead */
    ubiU8 aUnknown28[8];
    MTH3D_tdstVector stPreviousPosition;      /* +0x30 position de la trame précédente (flot)
                                               * EN: +0x30 previous frame's position (stream) */
    ubiU32 ulUnknown3c;
} AGO2_tdstMovingParticle;
_Static_assert(sizeof(AGO2_tdstMovingParticle) == 64, "AGO2_tdstMovingParticle");

#define AGO2_C_xMaxFrameLength 0.0333333351f  /* 1/30 s */
#define AGO2_C_xGravity 9.81000042f
#define AGO2_C_xFlowGravityScale 2.0f

void AGO2_ProcessFire(AGO2_Part_ *p_stPart);
void AGO2_ProcessFlow(AGO2_Part_ *p_stPart);

/* Bloc des particules d'un groupe ; groupe sans bloc : tué ; poignée perdue : message (NULL dans les deux cas)
 * EN: Block of a group's particles; group without a block: killed; lost handle: message (NULL in both cases) */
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

/* 0x1c820 — flammes : montent (vitesse verticale + 9,81 × durée), durée de trame bornée à 1/30 s
 * EN: flames: rise (vertical velocity + 9.81 × duration), frame duration capped at 1/30 s */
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

/* 0x20380 — flot : chute (2 × 9,81 × durée) ; la position d'avant le pas (calculée à rebours) est gardée
 * EN: stream: fall (2 × 9.81 × duration); the pre-step position (computed backwards) is kept */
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
        /* fnmsubs : -(v × t - p) | EN: fnmsubs: -(v × t - p) */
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

/* ===================================================================================================== *
 * Vague 5 : créateurs et traitements simples, allocation et libération AGO2_MEM, boucles AGO3
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 5: simple creators and processing, AGO2_MEM allocation and freeing, AGO3 loops
 * ===================================================================================================== */

#define AGO2_C_xAlphaMax 255.0f
#define AGO2_C_xMinShrinkSize 0.01f           /* taille sous laquelle une flamme rétrécie meurt
                                               * EN: size below which a shrunk flame dies */
#define AGO2_C_xLightningWidth 2.5f           /* largeur d'un éclair (supposé)
                                               * EN: width of a lightning bolt (assumed) */
#define AGO2_C_xLightningHeight 2.0f
#define AGO2_C_ulNoZone 1000                  /* indice « aucune zone libre » (= nombre maximal de zones)
                                               * EN: "no free zone" index (= maximum number of zones) */

/* 0x20870 : particule ordinaire, rien à préparer | EN: ordinary particle, nothing to prepare */
ubiU32 AGO2_CreateOrdinaryParticle(AGO2_M_CREATE_PARAMS)
{
    return 1;
}

/* 0x195f0 : cylindre (deux dimensions) | EN: cylinder (two dimensions) */
ubiU32 AGO2_CreateCylinder(AGO2_M_CREATE_PARAMS)
{
    p_stPart->xScale = xParam1;
    p_stPart->xScale2 = xParam2;
    return 1;
}

/* 0x1a3a0 : bloc de glace (taille des éclats) | EN: ice block (shard size) */
ubiU32 AGO2_CreateIce(AGO2_M_CREATE_PARAMS)
{
    p_stPart->xScale = xParam1;
    return 1;
}

/* 0x1bd90 : anneau de champ de force, opaque | EN: force field ring, opaque */
ubiU32 AGO2_CreateFFRing(AGO2_M_CREATE_PARAMS)
{
    p_stPart->xSizeX = xParam1;
    p_stPart->xSizeY = 1.0f;
    p_stPart->xAlpha = AGO2_C_xAlphaMax;
    return 1;
}

/* 0x20050 : éclair, taille fixe, opaque | EN: lightning, fixed size, opaque */
ubiU32 AGO2_CreateLightning(AGO2_M_CREATE_PARAMS)
{
    p_stPart->xFadeSpeed = 0.0f;
    p_stPart->xSizeX = AGO2_C_xLightningWidth;
    p_stPart->xSizeY = AGO2_C_xLightningHeight;
    p_stPart->xShrinkSpeed = 0.0f;
    p_stPart->xAlpha = AGO2_C_xAlphaMax;
    return 1;
}

/* 0x195a0 0x1a350 : la particule meurt tout de suite | EN: the particle dies right away */
void AGO2_ProcessDieAtOnce(AGO2_Part_ *p_stPart)
{
    p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* 0x1c670 : la flamme rétrécit proportionnellement (facteur 1 - vitesse × durée) ; trop petite, elle meurt
 * EN: the flame shrinks proportionally (factor 1 - speed × duration); too small, it dies */
void AGO2_ShrinkFire(AGO2_Part_ *p_stPart)
{
    MTH_tdxReal xFactor = -R3_FMS(AGO_g_xFrameParam, p_stPart->xShrinkSpeed, 1.0f);
    MTH_tdxReal xSizeX = p_stPart->xSizeX * xFactor;

    p_stPart->xSizeX = xSizeX;
    p_stPart->xSizeY = p_stPart->xSizeY * xFactor;
    if (xSizeX < AGO2_C_xMinShrinkSize)
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* 0x207e0 : extinction linéaire ; à 0 la particule meurt ; bornée à 255
 * EN: linear fade-out; at 0 the particle dies; capped at 255 */
void AGO2_FadeNormal(AGO2_Part_ *p_stPart)
{
    MTH_tdxReal xAlpha = -R3_FMS(AGO_g_xFrameParam, p_stPart->xFadeSpeed, p_stPart->xAlpha);

    p_stPart->xAlpha = xAlpha;
    if (xAlpha < 0.0f) {
        p_stPart->xAlpha = 0.0f;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
    } else if (!(xAlpha < AGO2_C_xAlphaMax)) {
        p_stPart->xAlpha = AGO2_C_xAlphaMax;
    }
}

/* 0x20750 : rétrécissement linéaire des deux dimensions ; la particule meurt quand l'une n'est plus positive
 * EN: linear shrinking of both dimensions; the particle dies when one is no longer positive */
void AGO2_ShrinkNormal(AGO2_Part_ *p_stPart)
{
    MTH_tdxReal xSizeX = -R3_FMS(AGO_g_xFrameParam, p_stPart->xShrinkSpeed, p_stPart->xSizeX);

    p_stPart->xSizeX = xSizeX;
    p_stPart->xSizeY = -R3_FMS(AGO_g_xFrameParam, p_stPart->xShrinkSpeed, p_stPart->xSizeY);
    if (!(xSizeX > 0.0f) || !(p_stPart->xSizeY > 0.0f))
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* 0x20920 : chute libre ; stEnd sert ici de vitesse | EN: free fall; stEnd serves here as velocity */
void AGO2_ProcessSimpleParticleWithSpeedAndGravity(AGO2_Part_ *p_stPart)
{
    MTH_tdxReal xSpeedZ = -R3_FMS(AGO2_C_xGravity, AGO_g_xFrameParam, p_stPart->stEnd.xZ);

    p_stPart->stEnd.xZ = xSpeedZ;
    p_stPart->stPosition.xX = R3_FMA(p_stPart->stEnd.xX, AGO_g_xFrameParam, p_stPart->stPosition.xX);
    p_stPart->stPosition.xY = R3_FMA(p_stPart->stEnd.xY, AGO_g_xFrameParam, p_stPart->stPosition.xY);
    p_stPart->stPosition.xZ = R3_FMA(xSpeedZ, AGO_g_xFrameParam, p_stPart->stPosition.xZ);
}

/* 0x22080 : bloc de ulSize octets (mis à zéro) dans la première zone libre assez grande (voir la recherche du
 * « meilleur » reste ci-dessous, faussée dans l'original) ; rend sa poignée
 * (0 : plus de descripteur, ou pas de place même après compactage)
 * EN: block of ulSize bytes (zeroed) in the first free zone large enough (see the search for the
 * "best" remainder below, broken in the original); returns its handle
 * (0: no more descriptors, or no room even after compaction) */
ubiU32 AGO2_MEM_Alloc(ubiU32 ulSize)
{
    ubiU32 ulNbZones, ulBlockSize, ulBest, ulRest, i;
    ubiU32 ulHandle, ulNbBlocks;
    ubiU32 *p_ulHeader;

    if (AGO2_g_ulNbMemBlocks >= AGO2_C_ulMaxMemBlocks) {
        printf("AGO2 : Too many allocations done !!\n");
        return 0;
    }
    ulNbZones = AGO2_g_ulNbFreeZones;
    ulBlockSize = (ulSize + AGO2_C_ulMemBlockHeaderSize + 15) & ~15u;
    for (i = 0; i < ulNbZones && AGO2_g_a_stFreeZones[i].ulSize < ulBlockSize; i++)
        ;
    if (i == ulNbZones) {
        if (ulNbZones <= 1)
            return 0;
        AGO2_MEM_Shrink();
        return AGO2_MEM_Alloc(ulSize);
    }
    ulBest = i;
    ulRest = AGO2_g_a_stFreeZones[i].ulSize - ulBlockSize;
    for (i = ulBest + 1; i < ulNbZones; i++) {
        ubiU32 ulZoneSize = AGO2_g_a_stFreeZones[i].ulSize;

        /* sic : la condition de l'original retient une zone TROP PETITE dont l'écart (négatif, donc énorme en
         * non signé) est inférieur au reste ; en pratique la première zone assez grande est presque toujours gardée
         * EN: sic: the original's condition keeps a zone that is TOO SMALL whose difference (negative, hence huge as
         * unsigned) is less than the remainder; in practice the first large enough zone is almost always kept */
        if (ulZoneSize < ulBlockSize && ulZoneSize - ulBlockSize < ulRest) {
            ulRest = ulZoneSize - ulBlockSize;
            ulBest = i;
        }
    }
    AGO2_g_a_stMemBlocks[AGO2_g_ulNbMemBlocks].p_ucBlock = AGO2_g_a_stFreeZones[ulBest].p_ucStart;
#ifdef R3_NATIVE
    R3N_fn_vAgoMemUnpoison();
#endif
    memset(AGO2_g_a_stFreeZones[ulBest].p_ucStart, 0, ulBlockSize);
    ulNbBlocks = AGO2_g_ulNbMemBlocks;
    ulHandle = AGO2_g_ulNextHandle;
    AGO2_g_a_stMemBlocks[ulNbBlocks].ulHandle = ulHandle;
    AGO2_g_a_stMemBlocks[ulNbBlocks].ulSize = ulBlockSize;
    p_ulHeader = (ubiU32 *)AGO2_g_a_stMemBlocks[ulNbBlocks].p_ucBlock;
    p_ulHeader[0] = ulHandle;
    p_ulHeader[1] = ulBlockSize;
    AGO2_g_a_stFreeZones[ulBest].p_ucStart += ulBlockSize;
    AGO2_g_ulNbMemBlocks = AGO2_g_ulNbMemBlocks + 1;
    ulHandle = AGO2_g_ulNextHandle;
    AGO2_g_ulNextHandle = ulHandle + 1;
    AGO2_g_a_stFreeZones[ulBest].ulSize -= ulBlockSize;
#ifdef R3_NATIVE
    R3N_fn_vAgoMemNoteAlloc(ulHandle, ulSize);
    R3N_fn_vAgoMemRepoison();
#endif
    return ulHandle;
}

/* 0x218d0 : libère le bloc d'une poignée ; sa place rejoint la zone libre voisine (avant, après ou les deux), ou
 * devient une nouvelle zone (compactage si le tableau des zones est plein)
 * EN: frees the block of a handle; its space joins the neighboring free zone (before, after or both), or
 * becomes a new zone (compaction if the zone array is full) */
void AGO2_MEM_FreeFromHandle(ubiU32 ulHandle)
{
    ubiU32 ulNbBlocks = AGO2_g_ulNbMemBlocks;
    ubiU32 ulNbZones;
    ubiU32 ulAfter = AGO2_C_ulNoZone;          /* zone qui commence à la fin du bloc
                                                * EN: zone that starts at the end of the block */
    ubiU32 ulBefore = AGO2_C_ulNoZone;         /* zone qui finit au début du bloc
                                                * EN: zone that ends at the start of the block */
    AGO2_tdstMemBlock *p_stBlock;
    ubiU8 *p_ucStart, *p_ucEnd;
    ubiU32 i, k;

#ifdef R3_NATIVE
    R3N_fn_vAgoMemNoteFree(ulHandle, __builtin_return_address(0));
#endif
    for (i = 0; i < ulNbBlocks && ulHandle != AGO2_g_a_stMemBlocks[i].ulHandle; i++)
        ;
    if (i == ulNbBlocks) {
        printf("HEHO !!! CA VA PAS LA TETE !!??\n\n");
        return;
    }
    p_stBlock = &AGO2_g_a_stMemBlocks[i];
    p_ucStart = p_stBlock->p_ucBlock;
    p_ucEnd = p_ucStart + p_stBlock->ulSize;
    ulNbZones = AGO2_g_ulNbFreeZones;
    for (k = 0; k < ulNbZones; k++) {
        if (AGO2_g_a_stFreeZones[k].p_ucStart == p_ucEnd)
            ulAfter = k;
        else if (AGO2_g_a_stFreeZones[k].p_ucEnd == p_ucStart)
            ulBefore = k;
    }
    if (ulAfter == AGO2_C_ulNoZone && ulBefore == AGO2_C_ulNoZone) {
        AGO2_tdstFreeZone *p_stZone = &AGO2_g_a_stFreeZones[ulNbZones];

        p_stZone->p_ucStart = p_ucStart;
        AGO2_g_ulNbFreeZones = AGO2_g_ulNbFreeZones + 1;
        p_stZone->p_ucEnd = p_ucEnd;
        p_stZone->ulSize = p_stBlock->ulSize;
        if (AGO2_g_ulNbFreeZones == AGO2_C_ulNoZone)
            AGO2_MEM_Shrink();
    } else if (ulAfter != AGO2_C_ulNoZone && ulBefore != AGO2_C_ulNoZone) {
        /* les deux zones et le bloc n'en font plus qu'une | EN: the two zones and the block become one */
        AGO2_tdstFreeZone *p_stZone = &AGO2_g_a_stFreeZones[ulBefore];
        ubiU8 *p_ucNewEnd = AGO2_g_a_stFreeZones[ulAfter].p_ucEnd;

        p_stZone->p_ucEnd = p_ucNewEnd;
        p_stZone->ulSize = (ubiU32)(p_ucNewEnd - p_stZone->p_ucStart);
        for (k = ulAfter + 1; k < AGO2_g_ulNbFreeZones; k++) {
            AGO2_g_a_stFreeZones[k - 1].p_ucStart = AGO2_g_a_stFreeZones[k].p_ucStart;
            AGO2_g_a_stFreeZones[k - 1].p_ucEnd = AGO2_g_a_stFreeZones[k].p_ucEnd;
            AGO2_g_a_stFreeZones[k - 1].ulSize = AGO2_g_a_stFreeZones[k].ulSize;
        }
        AGO2_g_ulNbFreeZones = AGO2_g_ulNbFreeZones - 1;
    } else if (ulAfter != AGO2_C_ulNoZone) {
        AGO2_g_a_stFreeZones[ulAfter].p_ucStart = p_ucStart;
        AGO2_g_a_stFreeZones[ulAfter].ulSize += p_stBlock->ulSize;
    } else {
        AGO2_g_a_stFreeZones[ulBefore].p_ucEnd = p_ucEnd;
        AGO2_g_a_stFreeZones[ulBefore].ulSize += p_stBlock->ulSize;
    }
    /* retrait du descripteur (bPlaced n'est pas recopié) | EN: removal of the descriptor (bPlaced is not copied) */
    for (k = i + 1; k < AGO2_g_ulNbMemBlocks; k++) {
        AGO2_g_a_stMemBlocks[k - 1].ulHandle = AGO2_g_a_stMemBlocks[k].ulHandle;
        AGO2_g_a_stMemBlocks[k - 1].ulSize = AGO2_g_a_stMemBlocks[k].ulSize;
        AGO2_g_a_stMemBlocks[k - 1].p_ucBlock = AGO2_g_a_stMemBlocks[k].p_ucBlock;
    }
    AGO2_g_ulNbMemBlocks = AGO2_g_ulNbMemBlocks - 1;
#ifdef R3_NATIVE
    R3N_fn_vAgoMemRepoison();
#endif
}

/* ---- AGO3 : objets repérés par leur poignée AGO2_MEM ----
 * EN: ---- AGO3: objects identified by their AGO2_MEM handle ---- */

extern ubiU32 AGO3_g_ulNbParts;
extern ubiU32 AGO3_g_bFakeInstanceDisplay;
extern ubiU32 AGO3_g_ulLastProcessedFrame;
extern ubiU32 HIE_g_ulFakeInstanceCondition;
float GLI_vGetGlobalAlpha(void);
ubiU8 EngineIsFrozen(void);

/* Objet d'une poignée | EN: Object of a handle */
static AGO3_tdstObject *AGO3_fn_p_stObject(ubiU32 ulHandle)
{
    return (AGO3_tdstObject *)AGO2_MEM_GetPointerFromHandle(ulHandle);
}

#ifdef R3_NATIVE
void R3N_fn_vMissingAGO3Method(const void *p_vVTable, int lSlot, int lPart); /* port/glue/r3_ago3.c */
#endif

/* Détruit l'objet de l'emplacement i et libère son bloc | EN: Destroys the object in slot i and frees its block */
static void AGO3_fn_vDestroySlot(AGO3_tdstObject *p_stObject, ubiU32 i)
{
#ifdef R3_NATIVE
    if (p_stObject->p_stVTable->p_fnDestroy == NULL)   /* méthode non écrite | EN: method not written */
        R3N_fn_vMissingAGO3Method(p_stObject->p_stVTable, 2, (int)i);
    else
#endif
    p_stObject->p_stVTable->p_fnDestroy(p_stObject);
    AGO2_MEM_FreeFromHandle(AGO3_g_a_ulPartHandles[i]);
    AGO3_g_a_ulPartHandles[i] = 0;
    AGO3_g_ulNbParts = AGO3_g_ulNbParts - 1;
}

/* 0x22440 : demande à l'objet de poignée ulHandle de mourir ; marqué mort s'il accepte
 * EN: asks the object of handle ulHandle to die; marked dead if it accepts */
void AGO3_vKill(ubiS32 lHandle)
{
    ubiU32 i;

    for (i = 0; i < AGO3_C_ulMaxParts; i++) {
        if ((ubiU32)lHandle == AGO3_g_a_ulPartHandles[i]) {
            AGO3_tdstObject *p_stObject = AGO3_fn_p_stObject(AGO3_g_a_ulPartHandles[i]);

#ifdef R3_NATIVE
            if (p_stObject != NULL && p_stObject->p_stVTable->p_fnKill == NULL) {   /* méthode non écrite
                                                                                     * EN: method not written */
                R3N_fn_vMissingAGO3Method(p_stObject->p_stVTable, 3, (int)i);
                p_stObject->bDead = 1;
                return;
            }
#endif
            if (p_stObject != NULL && p_stObject->p_stVTable->p_fnKill(p_stObject) != 0)
                p_stObject->bDead = 1;
            return;
        }
    }
}

/* 0x31330 : détruit tous les objets AGO3 et vide la table des poignées
 * EN: destroys all AGO3 objects and empties the handle table */
void AGO3_vInit(void)
{
    ubiU32 i;

    for (i = 0; i < AGO3_C_ulMaxParts; i++) {
        AGO3_tdstObject *p_stObject;

        if (AGO3_g_a_ulPartHandles[i] == 0)
            continue;
        p_stObject = AGO3_fn_p_stObject(AGO3_g_a_ulPartHandles[i]);
        if (p_stObject != NULL)
            AGO3_fn_vDestroySlot(p_stObject, i);
    }
    memset(AGO3_g_a_ulPartHandles, 0, sizeof(AGO3_g_a_ulPartHandles));
}

/* 0x31280 : traite chaque objet une fois par trame du moteur | EN: processes each object once per engine frame */
void AGO3_vProcessAll(void)
{
    ubiU32 i;

    if (AGO3_g_ulLastProcessedFrame == GAM_g_stEngineStructure.ulTrameNumber)
        return;
    AGO3_g_ulLastProcessedFrame = GAM_g_stEngineStructure.ulTrameNumber;
    for (i = 0; i < AGO3_C_ulMaxParts; i++) {
        if (AGO3_g_a_ulPartHandles[i] != 0) {
            AGO3_tdstObject *p_stObject = AGO3_fn_p_stObject(AGO3_g_a_ulPartHandles[i]);

#ifdef R3_NATIVE
            if (p_stObject->p_stVTable->p_fnProcess == NULL)   /* méthode non écrite (table « pas en C »)
                                                                * EN: method not written ("not in C" table) */
                R3N_fn_vMissingAGO3Method(p_stObject->p_stVTable, 4, (int)i);
            else
#endif
            p_stObject->p_stVTable->p_fnProcess(p_stObject);
        }
    }
}

/* 0x31190 : affiche chaque objet (alpha global rétabli après chacun)
 * EN: displays each object (global alpha restored after each) */
void AGO3_vDisplayAll(GLD_tdstViewportAttributes *p_stVpt)
{
    MTH_tdxReal xAlpha = GLI_vGetGlobalAlpha();
    ubiU32 i;

    for (i = 0; i < AGO3_C_ulMaxParts; i++) {
        if (AGO3_g_a_ulPartHandles[i] != 0) {
            AGO3_tdstObject *p_stObject = AGO3_fn_p_stObject(AGO3_g_a_ulPartHandles[i]);

#ifdef R3_NATIVE
            if (p_stObject->p_stVTable->p_fnDisplay == NULL)   /* méthode non écrite (table « pas en C »)
                                                                * EN: method not written ("not in C" table) */
                R3N_fn_vMissingAGO3Method(p_stObject->p_stVTable, 5, (int)i);
            else
#endif
            p_stObject->p_stVTable->p_fnDisplay(p_stObject, p_stVpt);
            GLI_vSetGlobalAlpha(xAlpha);
        }
    }
    AGO3_g_bFakeInstanceDisplay = (HIE_g_ulFakeInstanceCondition != 0);
}

/* 0x31090 : détruit les objets marqués morts (pas pendant la pause, le gel du moteur ni l'affichage des fausses
 * instances)
 * EN: destroys objects marked dead (not during pause, engine freeze or display of fake
 * instances) */
void AGO3_vBurryDiedParts(void)
{
    ubiU32 i;

    if (AGO3_g_bFakeInstanceDisplay != 0 || fn_bIsEngineInPause() != 0 || EngineIsFrozen() != 0)
        return;
    for (i = 0; i < AGO3_C_ulMaxParts; i++) {
        if (AGO3_g_a_ulPartHandles[i] != 0) {
            AGO3_tdstObject *p_stObject = AGO3_fn_p_stObject(AGO3_g_a_ulPartHandles[i]);

            if (p_stObject->bDead != 0)
                AGO3_fn_vDestroySlot(p_stObject, i);
        }
    }
}

/* ---- créateurs et traitements de groupes ---- | EN: ---- group creators and processing ---- */

#define AGO2_C_xRandMax 32767.0f              /* RAND_MAX de la bibliothèque C | EN: RAND_MAX of the C library */
#define AGO2_C_xFlowFadeSpeed 100.0f
#define AGO2_C_xFlowSpread 10.0f              /* vitesse horizontale : -5 + 10 × hasard
                                               * EN: horizontal velocity: -5 + 10 × random */
#define AGO2_C_xFlowSpreadMin -5.0f
#define AGO2_C_xFlowRise 32.0f                /* vitesse verticale : -6,5 + 32 × hasard
                                               * EN: vertical velocity: -6.5 + 32 × random */
#define AGO2_C_xFlowRiseMin -6.5f
#define AGO2_C_xFireFadeSpeed 400.0f
#define AGO2_C_xFireSize 0.3f
#define AGO2_C_xFireSpread 2.6f               /* position : ±1,3 autour du centre
                                               * EN: position: ±1.3 around the center */
#define AGO2_C_xFireSpreadMin -1.3f
#define AGO2_C_xFireSpeedMin -0.5f            /* vitesse horizontale : -0,5 + hasard
                                               * EN: horizontal velocity: -0.5 + random */
#define AGO2_C_xFireRise 0.100000024f         /* vitesse verticale : 1,5 + 0,1 × hasard
                                               * EN: vertical velocity: 1.5 + 0.1 × random */
#define AGO2_C_xFireRiseMin 1.5f
#define AGO2_C_xGroupSize 0.1f                /* taille et rétrécissement initiaux d'un groupe de flot
                                               * EN: initial size and shrinking of a stream group */

/* Bloc des particules d'un nouveau groupe ; groupe tué sans bloc, message si la poignée est perdue
 * EN: Block of a new group's particles; group killed without a block, message if the handle is lost */
static AGO2_tdstMovingParticle *AGO2_fn_p_stAllocParticles(AGO2_Part_ *p_stPart, ubiU32 ulNb)
{
    AGO2_tdstMovingParticle *d_stParticles;

    p_stPart->lNbParticles = (ubiS32)ulNb;
    p_stPart->ulMemHandle = AGO2_MEM_Alloc(ulNb * sizeof(AGO2_tdstMovingParticle));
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

/* 0x1c480 : mur de feu. Si une particule du même type porte déjà cet identifiant, elle reprend la position et
 * l'extrémité de la nouvelle (qui n'est pas créée : résultat 0) ; la particule retenue est remise à neuf.
 * EN: fire wall. If a particle of the same type already carries this identifier, it takes the position and
 * end of the new one (which is not created: result 0); the retained particle is reset to new. */
ubiU32 AGO2_CreateFireWall(AGO2_M_CREATE_PARAMS)
{
    ubiS32 lId = R3_FloatToS32(xParam1);
    ubiU32 ulNb = AGO2_g_ulNbParts;
    ACP_tdxBool bFound = 0;
    ubiU32 i = 0;

    while (i < ulNb && !bFound) {
        if (p_stPart->ulType == AGO2_g_a_stParts[i].ulType && lId == R3_FloatToS32(AGO2_g_a_stParts[i].xWallId))
            bFound = 1;
        else
            i++;
    }
    if (bFound) {
        AGO2_Part_ *p_stOld = &AGO2_g_a_stParts[i];

        p_stOld->stPosition = p_stPart->stPosition;
        p_stOld->ulUnknown44 = p_stPart->ulUnknown44;
        p_stOld->stEnd = p_stPart->stEnd;
        p_stOld->ulUnknown54 = p_stPart->ulUnknown54;
        p_stOld->ulFlags = 0;
        p_stPart = p_stOld;
    }
    p_stPart->xWallId = xParam1;
    p_stPart->xSizeX = 1.0f;
    p_stPart->xSizeY = 1.0f;
    p_stPart->xAlpha = AGO2_C_xAlphaMax;
    return bFound ? 0 : 1;
}

/* 0x204d0 : flot de ulParam gouttes parties de V1, vitesses tirées au hasard autour de V2
 * EN: stream of ulParam drops starting from V1, velocities drawn at random around V2 */
ubiU32 AGO2_CreateFlow(AGO2_M_CREATE_PARAMS)
{
    AGO2_tdstMovingParticle *p_stDrop;
    ubiU32 i;

    p_stDrop = AGO2_fn_p_stAllocParticles(p_stPart, ulParam);
    if (p_stDrop == NULL)
        return 0;
    p_stPart->xFadeSpeed = AGO2_C_xFlowFadeSpeed;
    p_stPart->xSizeX = AGO2_C_xGroupSize;
    p_stPart->xSizeY = AGO2_C_xGroupSize;
    p_stPart->xShrinkSpeed = AGO2_C_xGroupSize;
    for (i = 0; i < ulParam; i++, p_stDrop++) {
        /* trois tirages perdus | EN: three lost draws */
        rand();
        rand();
        rand();
        p_stDrop->stPosition.xX = p_stV1->xX;
        p_stDrop->stPosition.xY = p_stV1->xY;
        p_stDrop->stPosition.xZ = p_stV1->xZ;
        p_stDrop->xLife = AGO2_C_xAlphaMax;
        p_stDrop->stSpeed.xX = p_stV2->xX + (AGO2_C_xFlowSpreadMin + AGO2_C_xFlowSpread * (MTH_tdxReal)rand() / AGO2_C_xRandMax);
        p_stDrop->stSpeed.xY = p_stV2->xY + (AGO2_C_xFlowSpreadMin + AGO2_C_xFlowSpread * (MTH_tdxReal)rand() / AGO2_C_xRandMax);
        p_stDrop->stSpeed.xZ = p_stV2->xZ + (AGO2_C_xFlowRiseMin + AGO2_C_xFlowRise * (MTH_tdxReal)rand() / AGO2_C_xRandMax);
        p_stDrop->ulFlags = 0;
    }
    return 1;
}

/* 0x1c950 : feu de 2 × ulParam flammes autour de V1, montant au hasard
 * EN: fire of 2 × ulParam flames around V1, rising at random */
ubiU32 AGO2_CreateFire(AGO2_M_CREATE_PARAMS)
{
    AGO2_tdstMovingParticle *p_stFlame;
    ubiU32 ulNb = 2 * ulParam;
    ubiU32 i;

    p_stFlame = AGO2_fn_p_stAllocParticles(p_stPart, ulNb);
    if (p_stFlame == NULL)
        return 0;
    p_stPart->xFadeSpeed = AGO2_C_xFireFadeSpeed;
    p_stPart->xSizeX = AGO2_C_xFireSize;
    p_stPart->xSizeY = AGO2_C_xFireSize;
    p_stPart->xShrinkSpeed = AGO2_C_xGroupSize;
    for (i = 0; i < ulNb; i++, p_stFlame++) {
        p_stFlame->stPosition.xX = p_stV1->xX + (AGO2_C_xFireSpreadMin + AGO2_C_xFireSpread * (MTH_tdxReal)rand() / AGO2_C_xRandMax);
        p_stFlame->stPosition.xY = p_stV1->xY + (AGO2_C_xFireSpreadMin + AGO2_C_xFireSpread * (MTH_tdxReal)rand() / AGO2_C_xRandMax);
        p_stFlame->stPosition.xZ = p_stV1->xZ + (AGO2_C_xFireSpreadMin + AGO2_C_xFireSpread * (MTH_tdxReal)rand() / AGO2_C_xRandMax);
        p_stFlame->xLife = AGO2_C_xAlphaMax;
        p_stFlame->stSpeed.xX = AGO2_C_xFireSpeedMin + (MTH_tdxReal)rand() / AGO2_C_xRandMax;
        p_stFlame->stSpeed.xY = AGO2_C_xFireSpeedMin + (MTH_tdxReal)rand() / AGO2_C_xRandMax;
        p_stFlame->stSpeed.xZ = AGO2_C_xFireRiseMin + AGO2_C_xFireRise * (MTH_tdxReal)rand() / AGO2_C_xRandMax;
        p_stFlame->ulFlags = 0;
    }
    return 1;
}

/* Bloc des quadrilatères d'un groupe ; groupe tué et message si la poignée est perdue
 * EN: Block of a group's quadrilaterals; group killed and message if the handle is lost */
static AGO2_tdstBalloon *AGO2_fn_p_stGetQuads(AGO2_Part_ *p_stPart)
{
    AGO2_tdstBalloon *d_stQuads = (AGO2_tdstBalloon *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);

    if (d_stQuads == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
    }
    return d_stQuads;
}

/* 0x196a0 : éclats du champ de force : s'éteignent et tournent autour de la position du groupe (axe Z) ; le groupe
 * meurt quand tous sont éteints
 * EN: force field shards: fade out and rotate around the group position (Z axis); the group
 * dies when all are out */
void AGO2_ProcessForceField(AGO2_Part_ *p_stPart)
{
    AGO2_tdstBalloon *p_stQuad = AGO2_fn_p_stGetQuads(p_stPart);
    ACP_tdxBool bAlive = 0;
    ubiU32 i, j;

    if (p_stQuad == NULL)
        return;
    for (i = 0; i < (ubiU32)p_stPart->lNbParticles; i++, p_stQuad++) {
        MTH_tdxReal xCos, xSin;

        p_stQuad->xAlpha = -R3_FMS(p_stQuad->xFadeSpeed, AGO_g_xFrameParam, p_stQuad->xAlpha);
        xCos = (MTH_tdxReal)cos((double)(p_stQuad->xGravityOrSpin * AGO_g_xFrameParam));
        xSin = (MTH_tdxReal)sin((double)(p_stQuad->xGravityOrSpin * AGO_g_xFrameParam));
        if (p_stQuad->xAlpha > 0.0f) {
            MTH3D_tdstVector a4_stRel[4];

            bAlive = 1;
            for (j = 0; j < 4; j++) {
                MTH_tdxReal xDX = p_stQuad->a4_stCorner[j].xX - p_stPart->stPosition.xX;
                MTH_tdxReal xDY = p_stQuad->a4_stCorner[j].xY - p_stPart->stPosition.xY;

                a4_stRel[j].xX = R3_FMA(xCos, xDX, xSin * xDY);
                a4_stRel[j].xY = R3_FMA(xSin, -xDX, xCos * xDY);
                a4_stRel[j].xZ = p_stQuad->a4_stCorner[j].xZ - p_stPart->stPosition.xZ;
            }
            for (j = 0; j < 4; j++) {
                p_stQuad->a4_stCorner[j].xX = p_stPart->stPosition.xX + a4_stRel[j].xX;
                p_stQuad->a4_stCorner[j].xY = p_stPart->stPosition.xY + a4_stRel[j].xY;
                p_stQuad->a4_stCorner[j].xZ = p_stPart->stPosition.xZ + a4_stRel[j].xZ;
            }
        }
    }
    if (!bAlive)
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* 0x1a650 : ballons : s'éteignent, tombent (gravité × facteur), se déplacent et tournent sur eux-mêmes (X, Y puis
 * Z) ; le groupe meurt quand tous sont éteints
 * EN: balloons: fade out, fall (gravity × factor), move and spin on themselves (X, Y then
 * Z); the group dies when all are out */
void AGO2_ProcessBalloon(AGO2_Part_ *p_stPart)
{
    AGO2_tdstBalloon *p_stBalloon = AGO2_fn_p_stGetQuads(p_stPart);
    ACP_tdxBool bAlive = 0;
    ubiU32 i, j;

    if (p_stBalloon == NULL)
        return;
    for (i = 0; i < (ubiU32)p_stPart->lNbParticles; i++, p_stBalloon++) {
        MTH3D_tdstVector a4_stRel[4];
        MTH_tdxReal xAlpha, xSpeedZ;

        xAlpha = -R3_FMS(p_stBalloon->xFadeSpeed, AGO_g_xFrameParam, p_stBalloon->xAlpha);
        p_stBalloon->xAlpha = xAlpha;
        if (!(xAlpha > 0.0f))
            continue;
        bAlive = 1;
        xSpeedZ = -R3_FMS(AGO2_C_xGravity * AGO_g_xFrameParam, p_stBalloon->xGravityOrSpin, p_stBalloon->stSpeed.xZ);
        for (j = 0; j < 4; j++) {
            a4_stRel[j].xX = p_stBalloon->a4_stCorner[j].xX - p_stBalloon->stCenter.xX;
            a4_stRel[j].xY = p_stBalloon->a4_stCorner[j].xY - p_stBalloon->stCenter.xY;
            a4_stRel[j].xZ = p_stBalloon->a4_stCorner[j].xZ - p_stBalloon->stCenter.xZ;
        }
        p_stBalloon->stSpeed.xZ = xSpeedZ;
        p_stBalloon->stCenter.xX = R3_FMA(p_stBalloon->stSpeed.xX, AGO_g_xFrameParam, p_stBalloon->stCenter.xX);
        p_stBalloon->stCenter.xY = R3_FMA(p_stBalloon->stSpeed.xY, AGO_g_xFrameParam, p_stBalloon->stCenter.xY);
        p_stBalloon->stCenter.xZ = R3_FMA(xSpeedZ, AGO_g_xFrameParam, p_stBalloon->stCenter.xZ);
        for (j = 0; j < 4; j++) {
            MTH_tdxReal xX = a4_stRel[j].xX, xY = a4_stRel[j].xY, xZ = a4_stRel[j].xZ;
            MTH_tdxReal xAngle, xCos, xSin, xY1, xZ1, xX2, xZ2;

            /* autour de X | EN: around X */
            xAngle = p_stBalloon->stAngularSpeed.xX * AGO_g_xFrameParam;
            xCos = (MTH_tdxReal)cos((double)xAngle);
            xSin = (MTH_tdxReal)sin((double)xAngle);
            xY1 = R3_FMA(xCos, xY, xSin * xZ);
            xZ1 = R3_FMA(-xSin, xY, xCos * xZ);
            /* autour de Y | EN: around Y */
            xAngle = p_stBalloon->stAngularSpeed.xY * AGO_g_xFrameParam;
            xCos = (MTH_tdxReal)cos((double)xAngle);
            xSin = (MTH_tdxReal)sin((double)xAngle);
            xX2 = R3_FMA(xCos, xX, xSin * xZ1);
            xZ2 = R3_FMA(-xSin, xX, xCos * xZ1);
            /* autour de Z | EN: around Z */
            xAngle = p_stBalloon->stAngularSpeed.xZ * AGO_g_xFrameParam;
            xCos = (MTH_tdxReal)cos((double)xAngle);
            xSin = (MTH_tdxReal)sin((double)xAngle);
            a4_stRel[j].xX = R3_FMA(xCos, xX2, xSin * xY1);
            a4_stRel[j].xY = R3_FMA(-xSin, xX2, xCos * xY1);
            a4_stRel[j].xZ = xZ2;
        }
        for (j = 0; j < 4; j++) {
            p_stBalloon->a4_stCorner[j].xX = p_stBalloon->stCenter.xX + a4_stRel[j].xX;
            p_stBalloon->a4_stCorner[j].xY = p_stBalloon->stCenter.xY + a4_stRel[j].xY;
            p_stBalloon->a4_stCorner[j].xZ = p_stBalloon->stCenter.xZ + a4_stRel[j].xZ;
        }
    }
    if (!bAlive)
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* ---- affichage de toutes les particules ---- | EN: ---- display of all particles ---- */

extern AGO2_tdstTypeDesc AGO2_g_a_stTypes[AGO2_C_ulNbTypes];
extern ubiU8 AGO2_g_a_ucTypeDisplayed[AGO2_C_ulNbTypes];
extern MTH_tdxReal GLI_g_xFrameLengthScale;
void GLI_vEndWorldSprites(void);

/* 0x20c20 : affiche les particules type par type (dans l'ordre de la première particule de chaque type), et dans un
 * type par matériau : chaque passe encadrée par les fonctions de début et de fin du type affiche les particules du
 * matériau de la première non encore affichée.
 * EN: displays particles type by type (in the order of the first particle of each type), and within a
 * type by material: each pass, framed by the type's begin and end functions, displays the particles with the
 * material of the first not yet displayed. */
void AGO2_vDisplayAllParts(GLD_tdstViewportAttributes *p_stVpt)
{
    MTH_tdxReal xAlpha;
    ACP_tdxBool bTypeFound;
    ubiU32 i;

    AGO2_g_p_stCurrentViewport = p_stVpt;
    xAlpha = GLI_vGetGlobalAlpha();
    for (i = 0; i < AGO2_C_ulNbTypes; i++)
        AGO2_g_a_ucTypeDisplayed[i] = 0;
    for (i = 0; i < AGO2_g_ulNbParts; i++)
        AGO2_g_a_stParts[i].bDisplayed = 0;
    do {
        ubiU32 ulFirst, ulNb = AGO2_g_ulNbParts;

        bTypeFound = 0;
        for (ulFirst = 0; ulFirst < ulNb && AGO2_g_a_ucTypeDisplayed[AGO2_g_a_stParts[ulFirst].ulType] == 1;
             ulFirst++)
            ;
        if (ulFirst < ulNb) {
            ubiU32 ulType = AGO2_g_a_stParts[ulFirst].ulType;
            AGO2_tdstTypeDesc *p_stType = &AGO2_g_a_stTypes[ulType];
            ubiU32 ulRemaining;

            bTypeFound = 1;
            AGO2_g_a_ucTypeDisplayed[ulType] = 1;
            do {
                AGO_tdstMaterial_ *p_stMaterial = NULL;
                ACP_tdxBool bBegun = 0;
                ubiU32 k;

                ulRemaining = ulNb;
                for (k = ulFirst; k < AGO2_g_ulNbParts; k++) {
                    AGO2_Part_ *p_stPart = &AGO2_g_a_stParts[k];
                    ACP_tdxBool bOtherMaterial = 0;

                    if (p_stPart->ulType != ulType || p_stPart->bDisplayed != 0)
                        continue;
                    if (!bBegun) {
                        if (p_stType->p_fnBeginDisplay != NULL)
                            p_stType->p_fnBeginDisplay(p_stVpt);
                        p_stMaterial = p_stPart->p_stMaterial;
                        bBegun = 1;
                    } else if (p_stPart->p_stMaterial != p_stMaterial) {
                        ulRemaining = k;
                        bOtherMaterial = 1;
                    }
                    GLI_g_xFrameLengthScale = p_stPart->xZValue;
                    if (!bOtherMaterial) {
                        if (p_stPart->a_p_vCallbacks[0] != NULL)
                            ((AGO2_tdfnPartCallback)p_stPart->a_p_vCallbacks[0])(p_stPart);
                        p_stPart->bDisplayed = 1;
                    }
                }
                if (bBegun && p_stType->p_fnEndDisplay != NULL)
                    p_stType->p_fnEndDisplay(p_stVpt);
                ulNb = AGO2_g_ulNbParts;
            } while (ulRemaining != ulNb);
        }
    } while (bTypeFound);
    GLI_vEndWorldSprites();
    GLI_g_xFrameLengthScale = 1.0f;
    GLI_vSetGlobalAlpha(xAlpha);
}

/* ---- cylindre, abeilles ---- | EN: ---- cylinder, bees ---- */

#define AGO2_C_xCylinderStep 0.628000021f     /* pas angulaire d'une facette (≈ 2 pi / 10)
                                               * EN: angular step of a face (≈ 2 pi / 10) */
#define AGO2_C_xCylinderEnd 6.0f              /* angle au-delà duquel la dernière facette referme le cylindre
                                               * EN: angle beyond which the last face closes the cylinder */
#define AGO2_C_xCylinderUStep 0.1f            /* coordonnée de texture U par facette
                                               * EN: U texture coordinate per face */
#define AGO2_C_xBeeDistanceScale 150.0f       /* distance² au but / 150 … | EN: distance² to target / 150 … */
#define AGO2_C_xBeeDistanceMax 3.0f           /* … bornée à 3 | EN: … capped at 3 */
#define AGO2_C_xBeeJitterMin -2.0f            /* écart aléatoire : -2 + 4 × hasard
                                               * EN: random spread: -2 + 4 × random */
#define AGO2_C_xBeeJitter 4.0f
#define AGO2_C_xBeeJitterBase 0.3f
#define AGO2_C_ulBeeDead 1u

/* Abeille (80 octets) | EN: Bee (80 bytes) */
typedef struct AGO2_tdstBee {
    MTH3D_tdstVector stPosition;              /* +0x00 */
    ubiU32 ulUnknown0c;
    MTH3D_tdstVector stSpeed;                 /* +0x10 direction du vol (normée)
                                               * EN: +0x10 flight direction (normalized) */
    ubiU32 ulUnknown1c;
    MTH_tdxReal xOffsetZ;                     /* +0x20 décalage vertical propre à l'abeille
                                               * EN: +0x20 vertical offset specific to the bee */
    ubiU32 ulFlags;                           /* +0x24 AGO2_C_ulBeeDead */
    ubiS32 lOffsetX;                          /* +0x28 décalages horizontaux propres à l'abeille
                                               * EN: +0x28 horizontal offsets specific to the bee */
    ubiS32 lOffsetY;                          /* +0x2c */
    MTH3D_tdstVector stToTarget;              /* +0x30 direction du but (normée)
                                               * EN: +0x30 direction to the target (normalized) */
    ubiU32 ulUnknown3c;
    MTH_tdxReal xSpeed;                       /* +0x40 */
    ubiU8 aUnknown44[0xc];
} AGO2_tdstBee;
_Static_assert(sizeof(AGO2_tdstBee) == 80, "AGO2_tdstBee");

extern AGO_V4D AGO2_g_stBeesTarget;
void AGO_Define_OrthogonalVectors(MTH3D_tdstVector *p_stV1, MTH3D_tdstVector *p_stV2, MTH3D_tdstVector *p_stV3);

/* Point du cercle de rayon xRadius autour de p_stCenter (xCos et xSin déjà multipliés par le rayon)
 * EN: Point of the circle of radius xRadius around p_stCenter (xCos and xSin already multiplied by the radius) */
static void AGO2_fn_vCirclePoint(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRCos,
                                 MTH_tdxReal xRSin, MTH3D_tdstVector *p_stO1, MTH3D_tdstVector *p_stO2)
{
    p_stDst->xX = R3_FMA(xRSin, p_stO2->xX, R3_FMA(xRCos, p_stO1->xX, p_stCenter->xX));
    p_stDst->xY = R3_FMA(xRSin, p_stO2->xY, R3_FMA(xRCos, p_stO1->xY, p_stCenter->xY));
    p_stDst->xZ = R3_FMA(xRSin, p_stO2->xZ, R3_FMA(xRCos, p_stO1->xZ, p_stCenter->xZ));
}

/* 0x19250 : cylindre de rayon xScale entre la position et l'extrémité, en facettes de 0,628 rad
 * EN: cylinder of radius xScale between the position and the end, in faces of 0.628 rad */
void AGO2_DisplayCylinder(AGO2_Part_ *p_stPart)
{
    GLD_tdstViewportAttributes *p_stVpt;
    MTH3D_tdstVector stAxis, stO1, stO2;
    MTH3D_tdstVector stA, stB, stC, stD, stFirstA, stFirstB;
    MTH_tdxReal xRadius = p_stPart->xScale;
    MTH_tdxReal xLength, xInv, xRCos, xRSin, xAngle, xU, xPrevU;

    stAxis.xX = p_stPart->stEnd.xX - p_stPart->stPosition.xX;
    stAxis.xY = p_stPart->stEnd.xY - p_stPart->stPosition.xY;
    stAxis.xZ = p_stPart->stEnd.xZ - p_stPart->stPosition.xZ;
    xLength = (MTH_tdxReal)sqrt(stAxis.xZ * stAxis.xZ + (stAxis.xX * stAxis.xX + stAxis.xY * stAxis.xY));
    xInv = 1.0f / xLength;
    stAxis.xX = xInv * stAxis.xX;
    stAxis.xY = xInv * stAxis.xY;
    stAxis.xZ = xInv * stAxis.xZ;
    AGO_Define_OrthogonalVectors(&stAxis, &stO1, &stO2);

    /* première arête (angle 0), gardée pour refermer le cylindre
     * EN: first edge (angle 0), kept to close the cylinder */
    xRCos = xRadius * (MTH_tdxReal)cos(0.0);
    xRSin = xRadius * (MTH_tdxReal)sin(0.0);
    stA.xX = p_stPart->stPosition.xX + xRCos * stO1.xX + xRSin * stO2.xX;
    stA.xY = p_stPart->stPosition.xY + xRCos * stO1.xY + xRSin * stO2.xY;
    stA.xZ = p_stPart->stPosition.xZ + xRCos * stO1.xZ + xRSin * stO2.xZ;
    stB.xX = p_stPart->stEnd.xX + xRCos * stO1.xX + xRSin * stO2.xX;
    stB.xY = p_stPart->stEnd.xY + xRCos * stO1.xY + xRSin * stO2.xY;
    stB.xZ = p_stPart->stEnd.xZ + xRCos * stO1.xZ + xRSin * stO2.xZ;
    stFirstA = stA;
    stFirstB = stB;

    p_stVpt = AGO2_g_p_stCurrentViewport;
    xPrevU = 0.0f;
    xU = 0.0f;
    for (xAngle = AGO2_C_xCylinderStep; xAngle < AGO2_C_xCylinderEnd; xAngle += AGO2_C_xCylinderStep) {
        xU += AGO2_C_xCylinderUStep;
        xRCos = xRadius * (MTH_tdxReal)cos((double)xAngle);
        xRSin = xRadius * (MTH_tdxReal)sin((double)xAngle);
        AGO2_fn_vCirclePoint(&stC, &p_stPart->stPosition, xRCos, xRSin, &stO1, &stO2);
        AGO2_fn_vCirclePoint(&stD, &p_stPart->stEnd, xRCos, xRSin, &stO1, &stO2);
        GLI_vDrawWorldQuadWithUVs(p_stVpt, &stC.xX, &stA.xX, &stB.xX, &stD.xX, xU, 0.0f, xPrevU, 1.0f,
                                  p_stPart->p_stMaterial);
        xPrevU = xU;
        stA = stC;
        stB = stD;
    }
    GLI_vDrawWorldQuadWithUVs(p_stVpt, &stFirstA.xX, &stA.xX, &stB.xX, &stFirstB.xX, xU + AGO2_C_xCylinderUStep,
                              0.0f, xU, 1.0f, p_stPart->p_stMaterial);
}

/* Écart aléatoire d'une abeille sur un axe : décalage propre × xNear + (0,3 + xNear) × (-2 + 4 × hasard)
 * EN: Random spread of a bee on one axis: own offset × xNear + (0.3 + xNear) × (-2 + 4 × random) */
static MTH_tdxReal AGO2_fn_xBeeJitter(MTH_tdxReal xOffset, MTH_tdxReal xNear, MTH_tdxReal xSpread)
{
    MTH_tdxReal xRandom = (MTH_tdxReal)rand();

    return R3_FMA(xOffset, xNear, xSpread * (AGO2_C_xBeeJitterMin + AGO2_C_xBeeJitter * xRandom / AGO2_C_xRandMax));
}

/* 0x1cd00 : chaque abeille vise un point tiré autour du but (plus large de loin), accélère vers lui et avance
 * EN: each bee aims at a point drawn around the target (wider when far), accelerates toward it and advances */
void AGO2_ProcessBees(AGO2_Part_ *p_stPart)
{
    AGO2_tdstBee *p_stBee;
    MTH_tdxReal xFrame;
    ubiU32 i;

    if (p_stPart->ulMemHandle == 0) {
        p_stPart->lNbParticles = 0;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return;
    }
    p_stBee = (AGO2_tdstBee *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stBee == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return;
    }
    xFrame = AGO_g_xFrameParam;
    for (i = 0; i < (ubiU32)p_stPart->lNbParticles; i++, p_stBee++) {
        MTH3D_tdstVector stAim;
        MTH_tdxReal xDX, xDY, xDZ, xNear, xSpread;
        MTH_tdxReal xVX, xVY, xVZ, xSqSpeed, xInv;

        if (p_stBee->ulFlags & AGO2_C_ulBeeDead)
            continue;
        xDX = AGO2_g_stBeesTarget.xX - p_stBee->stPosition.xX;
        xDY = AGO2_g_stBeesTarget.xY - p_stBee->stPosition.xY;
        xDZ = AGO2_g_stBeesTarget.xZ - p_stBee->stPosition.xZ;
        xNear = (xDZ * xDZ + (xDX * xDX + xDY * xDY)) / AGO2_C_xBeeDistanceScale;
        if (xNear > AGO2_C_xBeeDistanceMax)
            xNear = AGO2_C_xBeeDistanceMax;
        xNear = xNear + AGO2_C_xGroupSize;
        stAim.xX = AGO2_g_stBeesTarget.xX;
        stAim.xY = AGO2_g_stBeesTarget.xY;
        stAim.xZ = AGO2_g_stBeesTarget.xZ;
        xSpread = AGO2_C_xBeeJitterBase + xNear;
        stAim.xX = stAim.xX + AGO2_fn_xBeeJitter((MTH_tdxReal)p_stBee->lOffsetX, xNear, xSpread);
        stAim.xY = stAim.xY + AGO2_fn_xBeeJitter((MTH_tdxReal)p_stBee->lOffsetY, xNear, xSpread);
        stAim.xZ = stAim.xZ + AGO2_fn_xBeeJitter(p_stBee->xOffsetZ, xNear, xSpread);

        xVX = (stAim.xX - p_stBee->stPosition.xX) + p_stBee->stSpeed.xX;
        p_stBee->stSpeed.xX = xVX;
        xVY = (stAim.xY - p_stBee->stPosition.xY) + p_stBee->stSpeed.xY;
        p_stBee->stSpeed.xY = xVY;
        xVZ = (stAim.xZ - p_stBee->stPosition.xZ) + p_stBee->stSpeed.xZ;
        p_stBee->stSpeed.xZ = xVZ;
        xSqSpeed = xVZ * xVZ + (xVX * xVX + xVY * xVY);
        p_stBee->stToTarget.xX = AGO2_g_stBeesTarget.xX - p_stBee->stPosition.xX;
        p_stBee->stToTarget.xY = AGO2_g_stBeesTarget.xY - p_stBee->stPosition.xY;
        p_stBee->stToTarget.xZ = AGO2_g_stBeesTarget.xZ - p_stBee->stPosition.xZ;
        p_stBee->stPosition.xX = R3_FMA(p_stBee->xSpeed, xVX * xFrame, p_stBee->stPosition.xX);
        p_stBee->stPosition.xY = R3_FMA(p_stBee->xSpeed, xVY * xFrame, p_stBee->stPosition.xY);
        p_stBee->stPosition.xZ = R3_FMA(p_stBee->xSpeed, xVZ * xFrame, p_stBee->stPosition.xZ);
        xInv = 1.0f / (MTH_tdxReal)sqrt(xSqSpeed);
        p_stBee->stSpeed.xX = xInv * p_stBee->stSpeed.xX;
        p_stBee->stSpeed.xY = xInv * p_stBee->stSpeed.xY;
        p_stBee->stSpeed.xZ = xInv * p_stBee->stSpeed.xZ;
        xDX = p_stBee->stToTarget.xX;
        xDY = p_stBee->stToTarget.xY;
        xDZ = p_stBee->stToTarget.xZ;
        xInv = 1.0f / (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
        p_stBee->stToTarget.xX = xInv * p_stBee->stToTarget.xX;
        p_stBee->stToTarget.xY = xInv * p_stBee->stToTarget.xY;
        p_stBee->stToTarget.xZ = xInv * p_stBee->stToTarget.xZ;
    }
}

/* ---- pluie autour de la caméra ---- | EN: ---- rain around the camera ---- */

#define AGO2_C_xRainMaxFrame 0.0333333351f    /* durée de trame bornée à 1/30 s | EN: frame duration capped at 1/30 s */
#define AGO2_C_xRainMinDot 0.85f              /* goutte relancée hors de ce cône de vision
                                               * EN: drop relaunched if outside this cone of vision */
#define AGO2_C_xRainLife 85.0f

/* Goutte de pluie (48 octets) | EN: Raindrop (48 bytes) */
typedef struct AGO2_tdstRainDrop {
    MTH3D_tdstVector stPosition;              /* +0x00 */
    ubiU32 ulUnknown0c;
    MTH3D_tdstVector stSpeed;                 /* +0x10 */
    ubiU32 ulUnknown1c;
    MTH_tdxReal xLife;                        /* +0x20 */
    ubiU32 ulFlags;                           /* +0x24 bit 0 : morte | EN: +0x24 bit 0: dead */
    ubiU8 aUnknown28[8];
} AGO2_tdstRainDrop;
_Static_assert(sizeof(AGO2_tdstRainDrop) == 48, "AGO2_tdstRainDrop");

/* Réglages d'une pluie : distance de relance et vitesses de relance (base + amplitude × hasard)
 * EN: Settings of a rain: relaunch distance and relaunch velocities (base + amplitude × random) */
typedef struct AGO2_tdstRainSettings {
    MTH_tdxReal xDistBase, xDistRange;
    MTH_tdxReal xSpeedXYBase, xSpeedXYRange;
    MTH_tdxReal xSpeedZBase, xSpeedZRange;
} AGO2_tdstRainSettings;

extern AGO_V4D AGO2_g_stCameraDirection;
extern AGO_V4D AGO2_g_stCameraPosition;

/* Base + amplitude × hasard | EN: Base + amplitude × random */
static MTH_tdxReal AGO2_fn_xRandomIn(MTH_tdxReal xBase, MTH_tdxReal xRange)
{
    MTH_tdxReal xRandom = (MTH_tdxReal)rand();

    return xBase + xRange * xRandom / AGO2_C_xRandMax;
}

/* Gouttes qui tombent ; celle qui passe sous xLowerZLimit ou sort du cône de vision est relancée devant la caméra, à
 * une distance et avec une vitesse tirées au hasard
 * EN: Falling drops; one that goes below xLowerZLimit or leaves the cone of vision is relaunched in front of the
 * camera, at a distance and with a velocity drawn at random */
static void AGO2_fn_vProcessRain(AGO2_Part_ *p_stPart, const AGO2_tdstRainSettings *p_stSet)
{
    AGO2_tdstRainDrop *p_stDrop;
    MTH_tdxReal xFrame, xFall;
    ubiU32 i;

    if (p_stPart->ulMemHandle == 0) {
        p_stPart->lNbParticles = 0;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return;
    }
    p_stDrop = (AGO2_tdstRainDrop *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stDrop == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return;
    }
    xFrame = (AGO_g_xFrameParam > AGO2_C_xRainMaxFrame) ? AGO2_C_xRainMaxFrame : AGO_g_xFrameParam;
    xFall = AGO2_C_xGravity * xFrame;
    for (i = 0; i < (ubiU32)p_stPart->lNbParticles; i++, p_stDrop++) {
        MTH_tdxReal xPX, xPY, xPZ, xDX, xDY, xDZ, xInv, xDot;

        if (p_stDrop->ulFlags & 1)
            continue;
        p_stDrop->stSpeed.xZ = p_stDrop->stSpeed.xZ - xFall;
        xPX = R3_FMA(p_stDrop->stSpeed.xX, xFrame, p_stDrop->stPosition.xX);
        p_stDrop->stPosition.xX = xPX;
        xPY = R3_FMA(p_stDrop->stSpeed.xY, xFrame, p_stDrop->stPosition.xY);
        p_stDrop->stPosition.xY = xPY;
        xPZ = R3_FMA(p_stDrop->stSpeed.xZ, xFrame, p_stDrop->stPosition.xZ);
        p_stDrop->stPosition.xZ = xPZ;
        xDX = xPX - AGO2_g_stCameraPosition.xX;
        xDY = xPY - AGO2_g_stCameraPosition.xY;
        xDZ = xPZ - AGO2_g_stCameraPosition.xZ;
        xInv = 1.0f / (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
        xDY = xDY * xInv;
        xDX = xDX * xInv;
        xDZ = xDZ * xInv;
        xDot = R3_FMA(xDZ, AGO2_g_stCameraDirection.xZ, R3_FMA(xDX, AGO2_g_stCameraDirection.xX,
                                                               xDY * AGO2_g_stCameraDirection.xY));
        if (p_stDrop->stPosition.xZ < p_stPart->xLowerZLimit || xDot < AGO2_C_xRainMinDot) {
            MTH_tdxReal xDist = AGO2_fn_xRandomIn(p_stSet->xDistBase, p_stSet->xDistRange);
            MTH_tdxReal xJX = AGO2_fn_xRandomIn(-xDist, xDist + xDist);
            MTH_tdxReal xJY = AGO2_fn_xRandomIn(-xDist, xDist + xDist);
            MTH_tdxReal xJZ = AGO2_fn_xRandomIn(-xDist, xDist + xDist);

            p_stDrop->stPosition.xX = xJX + R3_FMA(xDist, AGO2_g_stCameraDirection.xX, AGO2_g_stCameraPosition.xX);
            p_stDrop->stPosition.xY = xJY + R3_FMA(xDist, AGO2_g_stCameraDirection.xY, AGO2_g_stCameraPosition.xY);
            p_stDrop->stPosition.xZ = xJZ + R3_FMA(xDist, AGO2_g_stCameraDirection.xZ, AGO2_g_stCameraPosition.xZ);
            p_stDrop->xLife = AGO2_C_xRainLife;
            p_stDrop->stSpeed.xX = AGO2_fn_xRandomIn(p_stSet->xSpeedXYBase, p_stSet->xSpeedXYRange);
            p_stDrop->stSpeed.xY = AGO2_fn_xRandomIn(p_stSet->xSpeedXYBase, p_stSet->xSpeedXYRange);
            p_stDrop->stSpeed.xZ = AGO2_fn_xRandomIn(p_stSet->xSpeedZBase, p_stSet->xSpeedZRange);
        }
    }
}

/* 0x1f7a0 : pluie lointaine (relance de 10 à 100 devant la caméra)
 * EN: far rain (relaunch from 10 to 100 in front of the camera) */
void AGO2_ProcessRainParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit(AGO2_Part_ *p_stPart)
{
    static const AGO2_tdstRainSettings stSettings = { 10.0f, 90.0f, 0.5f, 30.0f, -60.0f, 30.0f };

    AGO2_fn_vProcessRain(p_stPart, &stSettings);
}

/* 0x1f3a0 : pluie proche de la caméra (relance de 3 à 50) | EN: rain close to the camera (relaunch from 3 to 50) */
void AGO2_ProcessRainNearCameraParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit(AGO2_Part_ *p_stPart)
{
    static const AGO2_tdstRainSettings stSettings = { 3.0f, 47.0f, -1.5f, 3.0f, -45.0f, 25.0f };

    AGO2_fn_vProcessRain(p_stPart, &stSettings);
}

/* ---- créateurs de groupes uniques (pluie autour de la caméra, essaim) ----
 * EN: ---- creators of single groups (rain around the camera, swarm) ---- */

#define AGO2_C_xRainSizeX 0.15f
#define AGO2_C_xRainZLimitBelowCamera 6.0f    /* hauteur sous la caméra où les gouttes sont relancées
                                               * EN: height below the camera where drops are relaunched */
#define AGO2_C_xRainSpawnHeight 15.0f         /* gouttes créées 15 au-dessus du point visé
                                               * EN: drops created 15 above the aimed point */
#define AGO2_C_xBeesFade 100.0f
#define AGO2_C_xBeeSize 0.03f
#define AGO2_C_xBeesTargetHeight 1.0f

/* Une particule de ce type existe-t-elle déjà ? | EN: Does a particle of this type already exist? */
static ACP_tdxBool AGO2_fn_bTypeExists(ubiU32 ulType)
{
    ubiU32 ulNb = AGO2_g_ulNbParts;
    ubiU32 i;

    for (i = 0; i < ulNb && ulType != AGO2_g_a_stParts[i].ulType; i++)
        ;
    return i != ulNb;
}

/* 0x1fb90 : pluie autour de la caméra (une seule à la fois). V1 : position de la caméra, V2 : direction de visée ;
 * gouttes semées devant elle à une distance de 10 à 50.
 * EN: rain around the camera (only one at a time). V1: camera position, V2: aiming direction;
 * drops seeded in front of it at a distance of 10 to 50. */
ubiU32 AGO2_CreateSerialCameraParticleRain(AGO2_M_CREATE_PARAMS)
{
    AGO2_tdstRainDrop *p_stDrop;
    ubiU32 i;

    AGO2_g_stCameraPosition = *p_stV1;
    AGO2_g_stCameraDirection = *p_stV2;
    if (AGO2_fn_bTypeExists(ulType))
        return 0;
    p_stPart->lNbParticles = (ubiS32)ulParam;
    p_stPart->ulMemHandle = AGO2_MEM_Alloc(ulParam * sizeof(AGO2_tdstRainDrop));
    if (p_stPart->ulMemHandle == 0) {
        p_stPart->lNbParticles = 0;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return 0;
    }
    p_stDrop = (AGO2_tdstRainDrop *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stDrop == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return 0;
    }
    p_stPart->xLowerZLimit = AGO2_g_stCameraPosition.xZ - AGO2_C_xRainZLimitBelowCamera;
    p_stPart->xFadeSpeed = 0.0f;
    p_stPart->xSizeX = AGO2_C_xRainSizeX;
    p_stPart->xSizeY = 1.0f;
    p_stPart->xShrinkSpeed = 0.0f;
    for (i = 0; i < ulParam; i++, p_stDrop++) {
        MTH_tdxReal xDist = AGO2_fn_xRandomIn(10.0f, 40.0f);
        MTH_tdxReal xJX = AGO2_fn_xRandomIn(-xDist, xDist + xDist);
        MTH_tdxReal xJY = AGO2_fn_xRandomIn(-xDist, xDist + xDist);

        p_stDrop->stPosition.xX = xJX + R3_FMA(xDist, p_stV2->xX, p_stV1->xX);
        p_stDrop->stPosition.xY = xJY + R3_FMA(xDist, p_stV2->xY, p_stV1->xY);
        p_stDrop->stPosition.xZ = AGO2_C_xRainSpawnHeight + R3_FMA(xDist, p_stV2->xZ, p_stV1->xZ);
        p_stDrop->xLife = AGO2_C_xRainLife;
        p_stDrop->stSpeed.xX = AGO2_fn_xRandomIn(10.5f, 10.0f);
        p_stDrop->stSpeed.xY = AGO2_fn_xRandomIn(10.5f, 10.0f);
        p_stDrop->stSpeed.xZ = AGO2_fn_xRandomIn(-60.0f, 30.0f);
        p_stDrop->ulFlags = 0;
    }
    return 1;
}

/* 0x1d100 : essaim d'abeilles (un seul à la fois) autour de V1, dont le but est V1 relevé de 1 (V1 est modifié)
 * EN: bee swarm (only one at a time) around V1, whose target is V1 raised by 1 (V1 is modified) */
ubiU32 AGO2_CreateBees(AGO2_M_CREATE_PARAMS)
{
    AGO2_tdstBee *p_stBee;
    ubiU32 i;

    p_stV1->xZ = p_stV1->xZ + AGO2_C_xBeesTargetHeight;
    AGO2_g_stBeesTarget = *p_stV1;
    if (AGO2_fn_bTypeExists(ulType))
        return 0;
    p_stPart->lNbParticles = (ubiS32)ulParam;
    p_stPart->ulMemHandle = AGO2_MEM_Alloc(ulParam * sizeof(AGO2_tdstBee));
    if (p_stPart->ulMemHandle == 0) {
        p_stPart->lNbParticles = 0;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return 0;
    }
    p_stBee = (AGO2_tdstBee *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stBee == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return 0;
    }
    p_stPart->xFadeSpeed = AGO2_C_xBeesFade;
    p_stPart->xSizeX = AGO2_C_xBeeSize;
    p_stPart->xSizeY = AGO2_C_xBeeSize;
    p_stPart->xShrinkSpeed = AGO2_C_xGroupSize;
    for (i = 0; i < ulParam; i++, p_stBee++) {
        MTH_tdxReal xRadius = AGO2_fn_xRandomIn(60.0f, 90.0f);
        MTH_tdxReal xJX = AGO2_fn_xRandomIn(-xRadius, xRadius + xRadius);
        MTH_tdxReal xJY = AGO2_fn_xRandomIn(-xRadius, xRadius + xRadius);
        MTH_tdxReal xJZ = AGO2_fn_xRandomIn(-xRadius, xRadius + xRadius);

        p_stBee->lOffsetX = R3_FloatToS32(AGO2_fn_xRandomIn(-5.0f, 10.0f));
        p_stBee->lOffsetY = R3_FloatToS32(AGO2_fn_xRandomIn(-5.0f, 10.0f));
        p_stBee->xOffsetZ = AGO2_fn_xRandomIn(-5.0f, 10.0f);
        p_stBee->stPosition.xX = p_stV1->xX + xJX;
        p_stBee->stPosition.xY = p_stV1->xY + xJY;
        p_stBee->stPosition.xZ = p_stV1->xZ + xJZ;
        p_stBee->stSpeed.xX = AGO2_fn_xRandomIn(-5.0f, 10.0f);
        p_stBee->stSpeed.xY = AGO2_fn_xRandomIn(-5.0f, 10.0f);
        p_stBee->stSpeed.xZ = AGO2_fn_xRandomIn(-6.5f, 32.0f);
        p_stBee->xSpeed = AGO2_fn_xRandomIn(0.5f, 1.5f);
        p_stBee->ulFlags = 0;
    }
    return 1;
}

/* ---- anneau de champ de force ---- | EN: ---- force field ring ---- */

#define AGO2_C_ulFFRingNbFaces 12.0f          /* facettes par tour (12 × π/6) | EN: faces per turn (12 × π/6) */
#define AGO2_C_xFFRingStep 0.52359879f        /* π / 6 */
#define AGO2_C_xFFRingRadiusScale 0.25f
#define AGO2_C_xFFRingSpin1 5.0f              /* vitesse de rotation de la première couronne
                                               * EN: rotation speed of the first crown */
#define AGO2_C_xFFRingSpin2 -5.65498686f      /* … de la deuxième | EN: … of the second */
#define AGO2_C_xFFRingSpin3 30.75f            /* … des rubans montants (sens inverse)
                                               * EN: … of the rising ribbons (opposite direction) */
#define AGO2_C_xFFRingOuter 1.1f
#define AGO2_C_xFFRingOuter2 0.3f
#define AGO2_C_xFFRingHeightScale 2.0f
#define AGO2_C_xFFRingNbRibbons 5.0f
#define AGO2_C_xFFRingRibbonStart -1.0f       /* hauteur du premier ruban | EN: height of the first ribbon */
#define AGO2_C_xFFRingRibbonStep 0.2f         /* montée d'un ruban à chaque facette
                                               * EN: rise of a ribbon at each face */
#define AGO2_C_xFFRingRibbonHeight 2.3f
#define AGO2_C_xFFRingAlphaStep 5.0f

extern MTH_tdxReal GLI_g_xCurrentTime;
void GLI_vDrawWorldQuad(GLD_tdstViewportAttributes *p_stVpt, float *p_fA, float *p_fB, float *p_fC, float *p_fD,
                        void *p_vMaterial);

/* 0x1b870 : anneau de champ de force autour de la position : deux couronnes qui tournent (rayon intérieur
 * stEnd.xY, extérieur stEnd.xZ ; hauteur stEnd.xX, divisée par deux à chaque affichage), puis des rubans montants de
 * plus en plus transparents. La particule meurt après un affichage.
 * EN: force field ring around the position: two rotating crowns (inner radius stEnd.xY, outer stEnd.xZ; height
 * stEnd.xX, halved at each display), then rising ribbons more and more transparent. The particle dies after
 * one display. */
void AGO2_DisplayFFRing(AGO2_Part_ *p_stPart)
{
    GLD_tdstViewportAttributes **p_p_stVpt = &AGO2_g_p_stCurrentViewport;
    MTH3D_tdstVector stP0, stP1, stP2, stP3;
    MTH_tdxReal xAngle, xRCos, xRSin, xCos, xSin, xHeight, xAlpha;
    ubiS32 i, j;

    /* première couronne | EN: first crown */
    xAngle = AGO2_C_xFFRingSpin1 * GLI_g_xCurrentTime;
    p_stPart->stEnd.xX = p_stPart->stEnd.xX * 0.5f;
    xRCos = AGO2_C_xFFRingRadiusScale * (MTH_tdxReal)cos((double)xAngle);
    xRSin = AGO2_C_xFFRingRadiusScale * (MTH_tdxReal)sin((double)xAngle);
    for (i = 0; (MTH_tdxReal)i < AGO2_C_ulFFRingNbFaces; i++) {
        stP0.xX = R3_FMA(p_stPart->stEnd.xY, xRCos, p_stPart->stPosition.xX);
        xAngle += AGO2_C_xFFRingStep;
        stP0.xY = R3_FMA(p_stPart->stEnd.xY, xRSin, p_stPart->stPosition.xY);
        stP0.xZ = p_stPart->stPosition.xZ;
        stP1.xX = R3_FMA(AGO2_C_xFFRingOuter, p_stPart->stEnd.xZ * xRCos, p_stPart->stPosition.xX);
        stP1.xY = R3_FMA(AGO2_C_xFFRingOuter, p_stPart->stEnd.xZ * xRSin, p_stPart->stPosition.xY);
        stP1.xZ = R3_FMA(AGO2_C_xFFRingHeightScale, p_stPart->stEnd.xX, p_stPart->stPosition.xZ);
        xRCos = AGO2_C_xFFRingRadiusScale * (MTH_tdxReal)cos((double)xAngle);
        xRSin = AGO2_C_xFFRingRadiusScale * (MTH_tdxReal)sin((double)xAngle);
        stP2.xX = R3_FMA(p_stPart->stEnd.xY, xRCos, p_stPart->stPosition.xX);
        stP2.xY = R3_FMA(p_stPart->stEnd.xY, xRSin, p_stPart->stPosition.xY);
        stP2.xZ = p_stPart->stPosition.xZ;
        stP3.xX = R3_FMA(AGO2_C_xFFRingOuter, p_stPart->stEnd.xZ * xRCos, p_stPart->stPosition.xX);
        stP3.xY = R3_FMA(AGO2_C_xFFRingOuter, p_stPart->stEnd.xZ * xRSin, p_stPart->stPosition.xY);
        stP3.xZ = R3_FMA(AGO2_C_xFFRingHeightScale, p_stPart->stEnd.xX, p_stPart->stPosition.xZ);
        GLI_vDrawWorldQuad(*p_p_stVpt, &stP2.xX, &stP0.xX, &stP1.xX, &stP3.xX, p_stPart->p_stMaterial);
    }

    /* deuxième couronne | EN: second crown */
    xAngle = AGO2_C_xFFRingSpin2 * GLI_g_xCurrentTime;
    xCos = (MTH_tdxReal)cos((double)xAngle);
    xSin = (MTH_tdxReal)sin((double)xAngle);
    for (i = 0; (MTH_tdxReal)i < AGO2_C_ulFFRingNbFaces; i++) {
        stP0.xX = R3_FMA(AGO2_C_xFFRingRadiusScale, p_stPart->stEnd.xY * xCos, p_stPart->stPosition.xX);
        xAngle += AGO2_C_xFFRingStep;
        stP0.xY = R3_FMA(AGO2_C_xFFRingRadiusScale, p_stPart->stEnd.xY * xSin, p_stPart->stPosition.xY);
        stP0.xZ = p_stPart->stPosition.xZ;
        stP1.xX = R3_FMA(AGO2_C_xFFRingOuter2, AGO2_C_xFFRingOuter * (p_stPart->stEnd.xZ * xCos),
                         p_stPart->stPosition.xX);
        stP1.xY = R3_FMA(AGO2_C_xFFRingOuter2, AGO2_C_xFFRingOuter * (p_stPart->stEnd.xZ * xSin),
                         p_stPart->stPosition.xY);
        stP1.xZ = stP0.xZ + p_stPart->stEnd.xX;
        xCos = (MTH_tdxReal)cos((double)xAngle);
        xSin = (MTH_tdxReal)sin((double)xAngle);
        stP2.xX = R3_FMA(AGO2_C_xFFRingRadiusScale, p_stPart->stEnd.xY * xCos, p_stPart->stPosition.xX);
        stP2.xY = R3_FMA(AGO2_C_xFFRingRadiusScale, p_stPart->stEnd.xY * xSin, p_stPart->stPosition.xY);
        stP2.xZ = p_stPart->stPosition.xZ;
        stP3.xX = R3_FMA(AGO2_C_xFFRingOuter2, AGO2_C_xFFRingOuter * (p_stPart->stEnd.xZ * xCos),
                         p_stPart->stPosition.xX);
        stP3.xY = R3_FMA(AGO2_C_xFFRingOuter2, AGO2_C_xFFRingOuter * (p_stPart->stEnd.xZ * xSin),
                         p_stPart->stPosition.xY);
        stP3.xZ = stP2.xZ + p_stPart->stEnd.xX;
        GLI_vDrawWorldQuad(*p_p_stVpt, &stP2.xX, &stP0.xX, &stP1.xX, &stP3.xX, p_stPart->p_stMaterial);
    }

    /* rubans montants, de plus en plus transparents | EN: rising ribbons, more and more transparent */
    xAngle = AGO2_C_xFFRingSpin3 * -GLI_g_xCurrentTime;
    xHeight = AGO2_C_xFFRingRibbonStart;
    xAlpha = AGO2_C_xAlphaMax;
    for (j = 0; (MTH_tdxReal)j < AGO2_C_xFFRingNbRibbons; j++) {
        xRCos = AGO2_C_xFFRingRadiusScale * (MTH_tdxReal)cos((double)xAngle);
        xRSin = AGO2_C_xFFRingRadiusScale * (MTH_tdxReal)sin((double)xAngle);
        for (i = 0; (MTH_tdxReal)i < AGO2_C_ulFFRingNbFaces; i++) {
            stP0.xX = R3_FMA(p_stPart->stEnd.xY, xRCos, p_stPart->stPosition.xX);
            xAngle += AGO2_C_xFFRingStep;
            stP0.xY = R3_FMA(p_stPart->stEnd.xY, xRSin, p_stPart->stPosition.xY);
            stP1.xZ = p_stPart->stPosition.xZ + xHeight;
            stP1.xX = stP0.xX;
            stP1.xY = stP0.xY;
            stP0.xZ = AGO2_C_xFFRingRibbonHeight + stP1.xZ;
            xRCos = AGO2_C_xFFRingRadiusScale * (MTH_tdxReal)cos((double)xAngle);
            xRSin = AGO2_C_xFFRingRadiusScale * (MTH_tdxReal)sin((double)xAngle);
            xHeight += AGO2_C_xFFRingRibbonStep;
            stP2.xX = R3_FMA(p_stPart->stEnd.xY, xRCos, p_stPart->stPosition.xX);
            stP2.xY = R3_FMA(p_stPart->stEnd.xY, xRSin, p_stPart->stPosition.xY);
            stP3.xZ = p_stPart->stPosition.xZ + xHeight;
            stP3.xX = stP2.xX;
            stP3.xY = stP2.xY;
            stP2.xZ = AGO2_C_xFFRingRibbonHeight + stP3.xZ;
            GLI_vSetGlobalAlpha(xAlpha);
            xAlpha = xAlpha - AGO2_C_xFFRingAlphaStep;
            if (!(xAlpha > 0.0f))
                xAlpha = 0.0f;
            GLI_vDrawWorldQuad(*p_p_stVpt, &stP2.xX, &stP0.xX, &stP1.xX, &stP3.xX, p_stPart->p_stMaterial);
        }
    }
    p_stPart->ulFlags |= AGO2_C_ulFlagDead;
}

/* ===================================================================================================== *
 * Vague 7 (lot fx) : enregistrement des types AGO2
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 7 (fx batch): registration of AGO2 types
 * ===================================================================================================== */

/* Fonctions des types pas encore déclarées (certaines laissent un résultat dans r3 : déclarées comme telles plus
 * haut, d'où les conversions dans la table)
 * EN: Functions of types not yet declared (some leave a result in r3: declared as such above, hence the
 * conversions in the table) */
void AGO2_ProcessLightning(AGO2_Part_ *p_stPart);
ubiU32 AGO2_CreateSerialCameraParticleSnow(AGO2_M_CREATE_PARAMS);
void AGO2_ProcessSnowParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit(AGO2_Part_ *p_stPart);
ubiU32 AGO2_CreateSerialCameraParticleLeaves(AGO2_M_CREATE_PARAMS);
void AGO2_ProcessLeavesParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit(AGO2_Part_ *p_stPart);
void AGO2_ProcessEmpty(AGO2_Part_ *p_stPart);
void AGO2_DisplayFireWall(AGO2_Part_ *p_stPart);
void AGO2_DisplayFireWall2(AGO2_Part_ *p_stPart);
void AGO2_DisplayFFWhirl(AGO2_Part_ *p_stPart);
ubiU32 AGO2_CreateBalloon(AGO2_M_CREATE_PARAMS);
void AGO2_ProcessIce(AGO2_Part_ *p_stPart);
ubiU32 AGO2_CreateForceField(AGO2_M_CREATE_PARAMS);
void AGO2_DisplayAuraStorm(AGO2_Part_ *p_stPart);
void GLI_v_StartDrawingRain(GLD_tdstViewportAttributes *p_stVpt);
void GLI_v_StopDrawingRain(GLD_tdstViewportAttributes *p_stVpt);

/* Types AGO2 | EN: AGO2 types */
#define AGO2_C_ulTypeOrdinary 1
#define AGO2_C_ulTypeRain 2
#define AGO2_C_ulTypeLightning 3
#define AGO2_C_ulTypeFlow 4
#define AGO2_C_ulTypeFlowMotionBlur 5
#define AGO2_C_ulTypeSnow 6
#define AGO2_C_ulTypeLeaves 7
#define AGO2_C_ulTypeBees 8
#define AGO2_C_ulTypeFire 9
#define AGO2_C_ulTypeFireWall 10
#define AGO2_C_ulTypeFFRing 11
#define AGO2_C_ulTypeFFWhirl 12
#define AGO2_C_ulTypeFireWall2 13
#define AGO2_C_ulTypeBalloon 14
#define AGO2_C_ulTypeForceField 15
#define AGO2_C_ulTypeIce 16
#define AGO2_C_ulTypeCylinder 17
#define AGO2_C_ulTypeAuraStorm 18
#define AGO2_C_ulTypeRainNearCamera 19

/* Remplit une entrée de la table des types | EN: Fills an entry of the type table */
static void AGO2_fn_vSetType(ubiU32 ulType, AGO2_tdfnCreate p_fnCreate, AGO2_tdfnViewportFunction p_fnBegin,
                             AGO2_tdfnPartFunction p_fnDisplay, AGO2_tdfnViewportFunction p_fnEnd,
                             AGO2_tdfnPartFunction p_fnProcess, AGO2_tdfnPartFunction p_fnFade,
                             AGO2_tdfnPartFunction p_fnShrink)
{
    AGO2_tdstTypeDesc *p_stType = &AGO2_g_a_stTypes[ulType];

    p_stType->p_fnCreate = p_fnCreate;
    p_stType->p_fnBeginDisplay = p_fnBegin;
    p_stType->p_fnDisplay = p_fnDisplay;
    p_stType->p_fnEndDisplay = p_fnEnd;
    p_stType->p_fnProcess = p_fnProcess;
    p_stType->p_fnFade = p_fnFade;
    p_stType->p_fnShrink = p_fnShrink;
}

/* 0x213d0 — première initialisation : table des types vidée puis remplie (types 0 à 19), aucune particule, tas
 * vidé, table des cosinus. Les types de pluie (et feu, flots, neige, feuilles) encadrent leur affichage par le début
 * et la fin du dessin de la pluie.
 * EN: first initialization: type table emptied then filled (types 0 to 19), no particles, heap
 * emptied, cosine table. The rain types (and fire, streams, snow, leaves) frame their display with the begin
 * and end of the rain drawing. */
void AGO2_vFirstInitAndRegisterAGO2Types(void)
{
    MTH_tdxReal xAngle = 0.0f;
    ubiS32 i;

    memset(AGO2_g_a_stTypes, 0, sizeof(AGO2_tdstTypeDesc) * AGO2_C_ulNbTypes);
    AGO2_g_ulNbParts = 0;
    AGO2_MEM_Init();
    for (i = 0; i < AGO2_C_lNbCosValues; i++) {
        AGO2_g_a_xCosTable[i] = (MTH_tdxReal)cos((double)xAngle);
        xAngle += AGO2_C_xCosStep;
    }

    AGO2_fn_vSetType(0, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeOrdinary, AGO2_CreateOrdinaryParticle, NULL,
                     (AGO2_tdfnPartFunction)(void *)AGO2_DisplayOrdinarySprite, NULL,
                     AGO2_ProcessSimpleParticleWithSpeedAndGravity, AGO2_FadeNormal, AGO2_ShrinkNormal);
    AGO2_fn_vSetType(AGO2_C_ulTypeRain, AGO2_CreateSerialCameraParticleRain, GLI_v_StartDrawingRain,
                     AGO2_DisplayRainParticleSpriteGroup, GLI_v_StopDrawingRain,
                     AGO2_ProcessRainParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit, NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeLightning, AGO2_CreateLightning, NULL,
                     (AGO2_tdfnPartFunction)(void *)AGO2_DisplayLightning, NULL, AGO2_ProcessLightning, NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeFlow, AGO2_CreateFlow, GLI_v_StartDrawingRain, AGO2_DisplayFlow,
                     GLI_v_StopDrawingRain, AGO2_ProcessFlow, AGO2_FadeFlow, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeFlowMotionBlur, AGO2_CreateFlow, GLI_v_StartDrawingRain,
                     AGO2_DisplayFlowMotionBlur, GLI_v_StopDrawingRain, AGO2_ProcessFlow, AGO2_FadeFlow, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeSnow, AGO2_CreateSerialCameraParticleSnow, GLI_v_StartDrawingRain,
                     AGO2_DisplayFlow, GLI_v_StopDrawingRain,
                     AGO2_ProcessSnowParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit, NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeLeaves, AGO2_CreateSerialCameraParticleLeaves, GLI_v_StartDrawingRain,
                     AGO2_DisplayLeaves, GLI_v_StopDrawingRain,
                     AGO2_ProcessLeavesParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit, NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeBees, AGO2_CreateBees, NULL, AGO2_DisplayBees, NULL, AGO2_ProcessBees, NULL,
                     NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeFire, AGO2_CreateFire, GLI_v_StartDrawingRain, AGO2_DisplayFlow,
                     GLI_v_StopDrawingRain, AGO2_ProcessFire, AGO2_FadeFire, AGO2_ShrinkFire);
    AGO2_fn_vSetType(AGO2_C_ulTypeFireWall, AGO2_CreateFireWall, NULL, AGO2_DisplayFireWall, NULL,
                     AGO2_ProcessEmpty, NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeFFRing, AGO2_CreateFFRing, NULL, AGO2_DisplayFFRing, NULL, AGO2_ProcessEmpty,
                     NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeFFWhirl, AGO2_CreateFFRing, NULL, AGO2_DisplayFFWhirl, NULL, AGO2_ProcessEmpty,
                     NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeFireWall2, AGO2_CreateFireWall, NULL, AGO2_DisplayFireWall2, NULL,
                     AGO2_ProcessEmpty, NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeBalloon, AGO2_CreateBalloon, NULL, AGO2_DisplayBalloon, NULL,
                     AGO2_ProcessBalloon, NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeForceField, AGO2_CreateForceField, NULL, AGO2_DisplayForceField, NULL,
                     AGO2_ProcessForceField, NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeIce, AGO2_CreateIce, NULL, (AGO2_tdfnPartFunction)(void *)AGO2_DisplayIce, NULL,
                     AGO2_ProcessIce, NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeCylinder, AGO2_CreateCylinder, NULL, AGO2_DisplayCylinder, NULL,
                     AGO2_ProcessDieAtOnce, NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeAuraStorm, AGO2_CreateCylinder, NULL, AGO2_DisplayAuraStorm, NULL,
                     AGO2_ProcessDieAtOnce, NULL, NULL);
    AGO2_fn_vSetType(AGO2_C_ulTypeRainNearCamera, AGO2_CreateSerialCameraParticleRain, GLI_v_StartDrawingRain,
                     AGO2_DisplayRainParticleSpriteGroup, GLI_v_StopDrawingRain,
                     AGO2_ProcessRainNearCameraParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit, NULL, NULL);
}

/* ===================================================================================================== *
 * Vague 8 : feuilles qui tombent autour de la caméra (lot cameras_ago)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 8: leaves falling around the camera (cameras_ago batch)
 * ===================================================================================================== */

/* Feuille (144 octets) : elle se balance (angle xAngle, rayon xSwingRadius) autour d'un point qui tombe ; ses deux
 * axes (normale et côté, unitaires) tournent avec le balancement
 * EN: Leaf (144 bytes): it sways (angle xAngle, radius xSwingRadius) around a falling point; its two
 * axes (normal and side, unit) rotate with the swaying */
typedef struct AGO2_tdstLeaf {
    MTH3D_tdstVector stPosition;              /* +0x00 position affichée | EN: +0x00 displayed position */
    ubiU32 ulUnknown0c;
    MTH3D_tdstVector stSpeed;                 /* +0x10 */
    ubiU32 ulUnknown1c;
    MTH3D_tdstVector stCenter;                /* +0x20 point de chute autour duquel la feuille se balance
                                               * EN: +0x20 falling point around which the leaf sways */
    ubiU32 ulUnknown2c;
    MTH4D_tdstVector stAxis;                  /* +0x30 normale tirée au hasard (W jamais écrit)
                                               * EN: +0x30 normal drawn at random (W never written) */
    MTH4D_tdstVector stSide;                  /* +0x40 axe perpendiculaire (W jamais écrit)
                                               * EN: +0x40 perpendicular axis (W never written) */
    MTH4D_tdstVector stTurnedAxis;            /* +0x50 normale après balancement | EN: +0x50 normal after swaying */
    MTH4D_tdstVector stTurnedSide;            /* +0x60 côté après balancement | EN: +0x60 side after swaying */
    MTH_tdxReal xSwingRadius;                 /* +0x70 */
    MTH_tdxReal xUnknown74;                   /* +0x74 tiré au hasard dans [-2, 2] (non utilisé ici)
                                               * EN: +0x74 drawn at random in [-2, 2] (not used here) */
    MTH_tdxReal xUnknown78;                   /* +0x78 tiré au hasard dans [-1, 0,5] (non utilisé ici)
                                               * EN: +0x78 drawn at random in [-1, 0.5] (not used here) */
    MTH_tdxReal xDrag;                        /* +0x7c freinage de la chute (supposé)
                                               * EN: +0x7c braking of the fall (assumed) */
    MTH_tdxReal xUnknown80;                   /* +0x80 150 (non utilisé ici) | EN: +0x80 150 (not used here) */
    ubiU32 ulFlags;                           /* +0x84 AGO2_C_ulFlagDead */
    MTH_tdxReal xAngle;                       /* +0x88 */
    MTH_tdxReal xUnknown8c;                   /* +0x8c tiré au hasard dans [-10, 10] (non utilisé ici)
                                               * EN: +0x8c drawn at random in [-10, 10] (not used here) */
} AGO2_tdstLeaf;
_Static_assert(sizeof(AGO2_tdstLeaf) == 144, "AGO2_tdstLeaf");

#define AGO2_C_xLeavesZLimitBelowCamera 20.0f /* hauteur sous la caméra où les feuilles sont relancées
                                               * EN: height below the camera where leaves are relaunched */
#define AGO2_C_xLeavesSize 0.5f
#define AGO2_C_xLeavesSpawnHeight 15.0f       /* à la création, feuilles semées 15 au-dessus du point visé
                                               * EN: at creation, leaves seeded 15 above the aimed point */
#define AGO2_C_xLeavesMinDot 0.8f             /* hors de ce cône devant la caméra, la feuille est relancée
                                               * EN: outside this cone in front of the camera, the leaf is relaunched */
#define AGO2_C_xLeavesDragScale 3.5f
#define AGO2_C_xLeavesSwingSpeed 2.0f         /* vitesse angulaire du balancement (radians par seconde)
                                               * EN: angular speed of the swaying (radians per second) */
#define AGO2_C_xLeavesMinAxisNorm2 0.0001f
#define AGO2_C_xLeavesMinSideNorm2 0.01f

void AGO2_ProcessLeavesParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit(AGO2_Part_ *p_stPart);
ubiU32 AGO2_CreateSerialCameraParticleLeaves(AGO2_M_CREATE_PARAMS);

/* Tirages d'une feuille relancée ou créée, après sa position : vitesse, balancement, axes. Les normes sont
 * relues dans la feuille, dans l'ordre de l'original.
 * EN: Draws of a relaunched or created leaf, after its position: velocity, swaying, axes. The norms are
 * reread from the leaf, in the original's order. */
static void AGO2_fn_vInitLeaf(AGO2_tdstLeaf *p_stLeaf)
{
    MTH_tdxReal xA, xB, xC, xNorm2, xInv;

    p_stLeaf->xUnknown80 = 150.0f;
    p_stLeaf->stSpeed.xX = AGO2_fn_xRandomIn(-6.0f, 12.0f);
    p_stLeaf->stSpeed.xY = AGO2_fn_xRandomIn(-6.0f, 12.0f);
    p_stLeaf->stSpeed.xZ = AGO2_fn_xRandomIn(-30.0f, 15.0f);
    p_stLeaf->xSwingRadius = AGO2_fn_xRandomIn(-2.0f, 4.0f);
    p_stLeaf->xUnknown74 = AGO2_fn_xRandomIn(-2.0f, 4.0f);
    p_stLeaf->xUnknown78 = AGO2_fn_xRandomIn(-1.0f, 1.5f);
    p_stLeaf->xDrag = AGO2_fn_xRandomIn(0.01f, 0.99f);
    /* normale : tirée dans le cube [-1, 1]³ jusqu'à ce qu'elle ne soit pas nulle
     * EN: normal: drawn in the cube [-1, 1]³ until it is not zero */
    do {
        p_stLeaf->stAxis.xX = AGO2_fn_xRandomIn(-1.0f, 2.0f);
        p_stLeaf->stAxis.xY = AGO2_fn_xRandomIn(-1.0f, 2.0f);
        p_stLeaf->stAxis.xZ = AGO2_fn_xRandomIn(-1.0f, 2.0f);
    } while (!(p_stLeaf->stAxis.xZ * p_stLeaf->stAxis.xZ +
                   (p_stLeaf->stAxis.xX * p_stLeaf->stAxis.xX + p_stLeaf->stAxis.xY * p_stLeaf->stAxis.xY) >
               AGO2_C_xLeavesMinAxisNorm2));
    /* second vecteur au hasard, pour le côté | EN: second random vector, for the side */
    do {
        xA = AGO2_fn_xRandomIn(-1.0f, 2.0f);
        xB = AGO2_fn_xRandomIn(-1.0f, 2.0f);
        xC = AGO2_fn_xRandomIn(-1.0f, 2.0f);
        xNorm2 = xC * xC + (xA * xA + xB * xB);
    } while (!(xNorm2 > AGO2_C_xLeavesMinSideNorm2));
    xInv = 1.0f / (MTH_tdxReal)sqrt(p_stLeaf->stAxis.xZ * p_stLeaf->stAxis.xZ +
                                    (p_stLeaf->stAxis.xX * p_stLeaf->stAxis.xX +
                                     p_stLeaf->stAxis.xY * p_stLeaf->stAxis.xY));
    p_stLeaf->stAxis.xX = xInv * p_stLeaf->stAxis.xX;
    p_stLeaf->stAxis.xY = xInv * p_stLeaf->stAxis.xY;
    p_stLeaf->stAxis.xZ = xInv * p_stLeaf->stAxis.xZ;
    xInv = 1.0f / (MTH_tdxReal)sqrt(xNorm2);
    xB = xB * xInv;
    xC = xC * xInv;
    xA = xA * xInv;
    /* côté = normale ^ (A, B, C), normalisé | EN: side = normal ^ (A, B, C), normalized */
    p_stLeaf->stSide.xX = R3_FMS(p_stLeaf->stAxis.xY, xC, p_stLeaf->stAxis.xZ * xB);
    p_stLeaf->stSide.xY = R3_FMS(p_stLeaf->stAxis.xZ, xA, p_stLeaf->stAxis.xX * xC);
    p_stLeaf->stSide.xZ = R3_FMS(p_stLeaf->stAxis.xX, xB, p_stLeaf->stAxis.xY * xA);
    xInv = 1.0f / (MTH_tdxReal)sqrt(p_stLeaf->stSide.xZ * p_stLeaf->stSide.xZ +
                                    (p_stLeaf->stSide.xX * p_stLeaf->stSide.xX +
                                     p_stLeaf->stSide.xY * p_stLeaf->stSide.xY));
    p_stLeaf->stSide.xX = xInv * p_stLeaf->stSide.xX;
    p_stLeaf->stSide.xY = xInv * p_stLeaf->stSide.xY;
    p_stLeaf->stSide.xZ = xInv * p_stLeaf->stSide.xZ;
    p_stLeaf->stTurnedAxis = p_stLeaf->stAxis;
    p_stLeaf->stTurnedSide.xX = p_stLeaf->stSide.xX;
    p_stLeaf->stTurnedSide.xY = p_stLeaf->stSide.xY;
    p_stLeaf->stTurnedSide.xZ = p_stLeaf->stSide.xZ;
    p_stLeaf->stTurnedSide.xW = p_stLeaf->stSide.xW;
    p_stLeaf->stCenter = p_stLeaf->stPosition;
}

/* Rend un vecteur (X, Y, Z) unitaire | EN: Makes a vector (X, Y, Z) unit */
static void AGO2_fn_vNormalizeLeafVector(MTH4D_tdstVector *p_stV)
{
    MTH_tdxReal xInv = 1.0f / (MTH_tdxReal)sqrt(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY));

    p_stV->xX = xInv * p_stV->xX;
    p_stV->xY = xInv * p_stV->xY;
    p_stV->xZ = xInv * p_stV->xZ;
}

/* 0x1d690 — chute des feuilles : freinage de la vitesse verticale, chute du centre (moins vite quand la feuille est
 * à plat), balancement autour du centre ; une feuille trop basse ou sortie du cône de vue est relancée devant la
 * caméra, à une distance de 10 à 100
 * EN: fall of the leaves: braking of the vertical velocity, fall of the center (slower when the leaf is
 * flat), swaying around the center; a leaf too low or out of the view cone is relaunched in front of the
 * camera, at a distance of 10 to 100 */
void AGO2_ProcessLeavesParticleGroupWithSpeedAndGravityAndKillWithLowerZLimit(AGO2_Part_ *p_stPart)
{
    AGO2_tdstLeaf *p_stLeaf;
    MTH_tdxReal xFrame, xSwing, xNX, xNY, xNZ, xInv, xDot, xFlat, xCos, xSin;
    MTH_tdxReal xDX, xDY, xDZ, xDist, xJX, xJY, xJZ;
    ubiS32 lNb;

    if (p_stPart->ulMemHandle == 0) {
        p_stPart->lNbParticles = 0;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return;
    }
    p_stLeaf = (AGO2_tdstLeaf *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stLeaf == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return;
    }
    xFrame = (AGO_g_xFrameParam > AGO2_C_xMaxFrameLength) ? AGO2_C_xMaxFrameLength : AGO_g_xFrameParam;
    xSwing = AGO2_C_xLeavesSwingSpeed * xFrame;
    for (lNb = p_stPart->lNbParticles; lNb != 0; lNb--, p_stLeaf++) {
        if (p_stLeaf->ulFlags & AGO2_C_ulFlagDead)
            continue;
        p_stLeaf->stSpeed.xZ = -R3_FMS(AGO2_C_xLeavesDragScale * p_stLeaf->xDrag, xFrame, p_stLeaf->stSpeed.xZ);
        /* normale de la feuille balancée : axe ^ côté, unitaire | EN: normal of the swayed leaf: axis ^ side, unit */
        xNY = R3_FMS(p_stLeaf->stTurnedAxis.xZ, p_stLeaf->stTurnedSide.xX,
                     p_stLeaf->stTurnedAxis.xX * p_stLeaf->stTurnedSide.xZ);
        xNX = R3_FMS(p_stLeaf->stTurnedAxis.xY, p_stLeaf->stTurnedSide.xZ,
                     p_stLeaf->stTurnedAxis.xZ * p_stLeaf->stTurnedSide.xY);
        xNZ = R3_FMS(p_stLeaf->stTurnedAxis.xX, p_stLeaf->stTurnedSide.xY,
                     p_stLeaf->stTurnedAxis.xY * p_stLeaf->stTurnedSide.xX);
        xInv = 1.0f / (MTH_tdxReal)sqrt(xNZ * xNZ + (xNX * xNX + xNY * xNY));
        xNY = xNY * xInv;
        xNX = xNX * xInv;
        xNZ = xNZ * xInv;
        /* composante verticale (Z vers le bas) : une feuille à plat tombe moins vite
         * EN: vertical component (Z downward): a flat leaf falls more slowly */
        xDot = R3_FMA(xNZ, -1.0f, R3_FMA(xNX, 0.0f, xNY * 0.0f));
        xDot = xDot * xDot;
        p_stLeaf->stCenter.xX = R3_FMA(xDot, p_stLeaf->stSpeed.xX * xFrame, p_stLeaf->stCenter.xX);
        xFlat = 1.0f - xDot;
        xFlat = xFlat * xFlat;
        p_stLeaf->stCenter.xY = R3_FMA(xDot, p_stLeaf->stSpeed.xY * xFrame, p_stLeaf->stCenter.xY);
        p_stLeaf->stCenter.xZ = R3_FMA(xFlat, p_stLeaf->stSpeed.xZ * xFrame, p_stLeaf->stCenter.xZ);
        p_stLeaf->xAngle = p_stLeaf->xAngle + xSwing;
        xCos = (MTH_tdxReal)cos(p_stLeaf->xAngle);
        xSin = (MTH_tdxReal)sin(p_stLeaf->xAngle);
        p_stLeaf->stPosition.xX = R3_FMA(p_stLeaf->xSwingRadius, xSin, p_stLeaf->stCenter.xX);
        p_stLeaf->stPosition.xY = R3_FMA(p_stLeaf->xSwingRadius, xCos, p_stLeaf->stCenter.xY);
        p_stLeaf->stPosition.xZ = p_stLeaf->stCenter.xZ;
        /* axes balancés : X par le sinus, Y par le cosinus, Z par les deux
         * EN: swayed axes: X by the sine, Y by the cosine, Z by both */
        p_stLeaf->stTurnedAxis.xX = p_stLeaf->stAxis.xX * xSin;
        p_stLeaf->stTurnedAxis.xY = p_stLeaf->stAxis.xY * xCos;
        p_stLeaf->stTurnedAxis.xZ = xCos * (p_stLeaf->stAxis.xZ * xSin);
        p_stLeaf->stTurnedSide.xX = p_stLeaf->stSide.xX * xSin;
        p_stLeaf->stTurnedSide.xY = p_stLeaf->stSide.xY * xCos;
        p_stLeaf->stTurnedSide.xZ = xCos * (p_stLeaf->stSide.xZ * xSin);
        AGO2_fn_vNormalizeLeafVector(&p_stLeaf->stTurnedAxis);
        AGO2_fn_vNormalizeLeafVector(&p_stLeaf->stTurnedSide);
        /* direction caméra -> feuille | EN: direction camera -> leaf */
        xDX = p_stLeaf->stPosition.xX - AGO2_g_stCameraPosition.xX;
        xDY = p_stLeaf->stPosition.xY - AGO2_g_stCameraPosition.xY;
        xDZ = p_stLeaf->stPosition.xZ - AGO2_g_stCameraPosition.xZ;
        xInv = 1.0f / (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
        xDX = xDX * xInv;
        xDY = xDY * xInv;
        xDZ = xDZ * xInv;
        if (!(p_stLeaf->stPosition.xZ < p_stPart->xLowerZLimit)) {
            xDot = R3_FMA(xDZ, AGO2_g_stCameraDirection.xZ,
                          R3_FMA(xDX, AGO2_g_stCameraDirection.xX, xDY * AGO2_g_stCameraDirection.xY));
            if (!(xDot < AGO2_C_xLeavesMinDot))
                continue;
        }
        /* relance devant la caméra | EN: relaunch in front of the camera */
        xDist = AGO2_fn_xRandomIn(10.0f, 90.0f);
        xJX = AGO2_fn_xRandomIn(-xDist, xDist + xDist);
        xJY = AGO2_fn_xRandomIn(-xDist, xDist + xDist);
        xJZ = AGO2_fn_xRandomIn(-xDist, xDist + xDist);
        p_stLeaf->xAngle = AGO2_fn_xRandomIn(0.2f, 1.0f);
        p_stLeaf->xUnknown8c = AGO2_fn_xRandomIn(-10.0f, 20.0f);
        p_stLeaf->stPosition.xX = xJX + R3_FMA(xDist, AGO2_g_stCameraDirection.xX, AGO2_g_stCameraPosition.xX);
        p_stLeaf->stPosition.xY = xJY + R3_FMA(xDist, AGO2_g_stCameraDirection.xY, AGO2_g_stCameraPosition.xY);
        p_stLeaf->stPosition.xZ = xJZ + R3_FMA(xDist, AGO2_g_stCameraDirection.xZ, AGO2_g_stCameraPosition.xZ);
        AGO2_fn_vInitLeaf(p_stLeaf);
    }
}

/* 0x1e130 : feuilles autour de la caméra (un seul groupe à la fois). V1 : position de la caméra, V2 : direction de
 * visée ; ulParam feuilles semées devant elle à une distance de 10 à 100.
 * EN: leaves around the camera (only one group at a time). V1: camera position, V2: aiming
 * direction; ulParam leaves seeded in front of it at a distance of 10 to 100. */
ubiU32 AGO2_CreateSerialCameraParticleLeaves(AGO2_M_CREATE_PARAMS)
{
    AGO2_tdstLeaf *p_stLeaf;
    MTH_tdxReal xDist, xJX, xJY;
    ubiU32 i;

    AGO2_g_stCameraPosition = *p_stV1;
    AGO2_g_stCameraDirection = *p_stV2;
    if (AGO2_fn_bTypeExists(ulType))
        return 0;
    p_stPart->lNbParticles = (ubiS32)ulParam;
    p_stPart->ulMemHandle = AGO2_MEM_Alloc(ulParam * sizeof(AGO2_tdstLeaf));
    if (p_stPart->ulMemHandle == 0) {
        p_stPart->lNbParticles = 0;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return 0;
    }
    p_stLeaf = (AGO2_tdstLeaf *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stLeaf == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return 0;
    }
    p_stPart->xLowerZLimit = AGO2_g_stCameraPosition.xZ - AGO2_C_xLeavesZLimitBelowCamera;
    p_stPart->xFadeSpeed = 0.0f;
    p_stPart->xSizeX = AGO2_C_xLeavesSize;
    p_stPart->xSizeY = AGO2_C_xLeavesSize;
    p_stPart->xShrinkSpeed = 0.0f;
    for (i = 0; i < ulParam; i++, p_stLeaf++) {
        xDist = AGO2_fn_xRandomIn(10.0f, 90.0f);
        xJX = AGO2_fn_xRandomIn(-xDist, xDist + xDist);
        xJY = AGO2_fn_xRandomIn(-xDist, xDist + xDist);
        p_stLeaf->xAngle = AGO2_fn_xRandomIn(0.2f, 1.0f);
        p_stLeaf->xUnknown8c = AGO2_fn_xRandomIn(-10.0f, 20.0f);
        p_stLeaf->stPosition.xX = xJX + R3_FMA(xDist, p_stV2->xX, p_stV1->xX);
        p_stLeaf->stPosition.xY = xJY + R3_FMA(xDist, p_stV2->xY, p_stV1->xY);
        p_stLeaf->stPosition.xZ = AGO2_C_xLeavesSpawnHeight + R3_FMA(xDist, p_stV2->xZ, p_stV1->xZ);
        AGO2_fn_vInitLeaf(p_stLeaf);
        p_stLeaf->ulFlags = 0;
    }
    return 1;
}

/* ---- ballon (sphère découpée en quadrilatères qui s'envolent) ----
 * EN: ---- balloon (sphere cut into quadrilaterals that fly off) ---- */

#define AGO2_C_xBalloonStepScale 0.02f        /* pas en hauteur : 0,02 × (25 - nombre de tranches), 0,1 au moins
                                               * EN: height step: 0.02 × (25 - number of slices), 0.1 at least */
#define AGO2_C_xBalloonStepBase 25.0f
#define AGO2_C_xBalloonMinStep 0.1f
#define AGO2_C_xBalloonBottom (-0.9f)         /* hauteurs relatives parcourues : de -0,9 à 0,8
                                               * EN: relative heights traversed: from -0.9 to 0.8 */
#define AGO2_C_xBalloonTop 0.8f
#define AGO2_C_xBalloonKeepScale 10.0f
#define AGO2_C_xBalloonKeepChance 3.0f        /* un morceau est gardé si 10 × hasard < 3
                                               * EN: a piece is kept if 10 × random < 3 */
#define AGO2_C_xBalloonAlpha 512.0f
#define AGO2_C_xTwoPi 6.28318548f

ubiU32 AGO2_CreateBalloon(AGO2_M_CREATE_PARAMS);

/* Coordonnées de texture d'un morceau selon le mode (xParam2 du créateur) : 0 : sous-carré de 0,1 au hasard ;
 * 1 : toute la texture ; 2 et 3 : une case d'une grille 2 × 2 ou 4 × 4 au hasard ; autre : non écrites
 * EN: Texture coordinates of a piece according to the mode (xParam2 of the creator): 0: random 0.1 sub-square;
 * 1: whole texture; 2 and 3: a random cell of a 2 × 2 or 4 × 4 grid; other: not written */
static void AGO2_fn_vBalloonUVs(AGO2_tdstBalloon *p_stBalloon, MTH_tdxReal xMode)
{
    MTH_tdxReal xCell;
    ubiS32 lU, lV, lCells;

    if (xMode == 0.0f) {
        p_stBalloon->a4_xUV[0] = 0.899999976f * (MTH_tdxReal)rand() / AGO2_C_xRandMax;
        p_stBalloon->a4_xUV[1] = 0.899999976f * (MTH_tdxReal)rand() / AGO2_C_xRandMax;
        p_stBalloon->a4_xUV[2] = 0.1f + p_stBalloon->a4_xUV[0];
        p_stBalloon->a4_xUV[3] = 0.1f + p_stBalloon->a4_xUV[1];
        return;
    }
    if (xMode == 1.0f) {
        p_stBalloon->a4_xUV[0] = 0.0f;
        p_stBalloon->a4_xUV[1] = 0.0f;
        p_stBalloon->a4_xUV[2] = 1.0f;
        p_stBalloon->a4_xUV[3] = 1.0f;
        return;
    }
    if (xMode == 2.0f) {
        lCells = 2;
        xCell = 0.5f;
    } else if (xMode == 3.0f) {
        lCells = 4;
        xCell = 0.25f;
    } else {
        return;
    }
    lU = R3_FloatToS32((MTH_tdxReal)lCells * (MTH_tdxReal)rand() / AGO2_C_xRandMax);
    lV = R3_FloatToS32((MTH_tdxReal)lCells * (MTH_tdxReal)rand() / AGO2_C_xRandMax);
    p_stBalloon->a4_xUV[0] = xCell * (MTH_tdxReal)lU;
    p_stBalloon->a4_xUV[1] = xCell * (MTH_tdxReal)lV;
    p_stBalloon->a4_xUV[2] = xCell + p_stBalloon->a4_xUV[0];
    p_stBalloon->a4_xUV[3] = xCell + p_stBalloon->a4_xUV[1];
}

/* 0x1a9f0 : ballon qui éclate. Sphère de rayon xParam1 autour de la position de la particule, découpée en V2.z
 * tranches et en bandes de hauteur ; environ 30 % des quadrilatères sont gardés (ulParam au plus), resserrés vers
 * leur centre par V2.y, et partent du centre de la sphère à une vitesse de (0,5 à 3) × xParam3 en tournant.
 * Résultat 1, avec le nombre de morceaux gardés ; 0 sans mémoire.
 * EN: bursting balloon. Sphere of radius xParam1 around the particle position, cut into V2.z
 * slices and height bands; about 30% of the quadrilaterals are kept (ulParam at most), tightened toward
 * their center by V2.y, and leave the center of the sphere at a speed of (0.5 to 3) × xParam3 while spinning.
 * Result 1, with the number of pieces kept; 0 without memory. */
ubiU32 AGO2_CreateBalloon(AGO2_M_CREATE_PARAMS)
{
    AGO2_tdstBalloon *p_stBalloon;
    MTH3D_tdstVector *p_stCorner;
    MTH_tdxReal xSlices, xStep, xAngleStep, xV, xNextV, xR0, xR1, xH0, xH1, xAngle, xNextAngle;
    MTH_tdxReal xCos0, xSin0, xCos1, xSin1, xSpeed, xInv, xDX, xDY, xDZ;
    ubiU32 ulNbKept = 0, j, k;

    p_stPart->lNbParticles = (ubiS32)ulParam;
    p_stPart->ulMemHandle = AGO2_MEM_Alloc(ulParam * sizeof(AGO2_tdstBalloon));
    if (p_stPart->ulMemHandle == 0) {
        p_stPart->lNbParticles = 0;
        p_stPart->ulFlags |= AGO2_C_ulFlagDead;
        return 0;
    }
    p_stBalloon = (AGO2_tdstBalloon *)AGO2_MEM_GetPointerFromHandle(p_stPart->ulMemHandle);
    if (p_stBalloon == NULL) {
        printf("AGO2MEM DECONNE UN MAX !!!\n");
        return 0;
    }
    xSlices = p_stV2->xZ;
    xStep = AGO2_C_xBalloonStepScale * (AGO2_C_xBalloonStepBase - xSlices);
    if (xStep < AGO2_C_xBalloonMinStep)
        xStep = AGO2_C_xBalloonMinStep;
    xAngleStep = AGO2_C_xTwoPi / xSlices;
    for (xV = AGO2_C_xBalloonBottom; xV < AGO2_C_xBalloonTop; xV = xV + xStep) {
        xNextV = xV + xStep;
        xAngle = 0.0f;
        xR0 = (MTH_tdxReal)sqrt(-R3_FMS(xV, xV, 1.0f));
        xR1 = (MTH_tdxReal)sqrt(-R3_FMS(xNextV, xNextV, 1.0f));
        xH0 = xV * xParam1;
        xH1 = xNextV * xParam1;
        for (j = 0; (MTH_tdxReal)j < xSlices; j++, xAngle = xAngle + xAngleStep) {
            if (!(AGO2_C_xBalloonKeepScale * (MTH_tdxReal)rand() / AGO2_C_xRandMax < AGO2_C_xBalloonKeepChance))
                continue;
            if (!(ulNbKept < (ubiU32)p_stPart->lNbParticles))
                continue;
            xCos0 = (MTH_tdxReal)cos(xAngle);
            xSin0 = (MTH_tdxReal)sin(xAngle);
            xNextAngle = xAngle + xAngleStep;
            xCos1 = (MTH_tdxReal)cos(xNextAngle);
            xSin1 = (MTH_tdxReal)sin(xNextAngle);
            /* quadrilatère entre les deux bandes et les deux angles ; centre : milieu des coins 0 et 1 en X et
             * en Y, des coins 0 et 2 en Z (sic, sans conséquence : les coins 0 et 1 ont la même hauteur)
             * EN: quadrilateral between the two bands and the two angles; center: middle of corners 0 and 1 in X and
             * in Y, of corners 0 and 2 in Z (sic, harmless: corners 0 and 1 have the same height) */
            p_stBalloon->a4_stCorner[0].xX = R3_FMA(xParam1, xCos0 * xR0, p_stPart->stPosition.xX);
            p_stBalloon->a4_stCorner[0].xY = R3_FMA(xParam1, xSin0 * xR0, p_stPart->stPosition.xY);
            p_stBalloon->a4_stCorner[0].xZ = p_stPart->stPosition.xZ + xH0;
            p_stBalloon->a4_stCorner[1].xX = R3_FMA(xParam1, xCos1 * xR0, p_stPart->stPosition.xX);
            p_stBalloon->a4_stCorner[1].xY = R3_FMA(xParam1, xSin1 * xR0, p_stPart->stPosition.xY);
            p_stBalloon->a4_stCorner[1].xZ = p_stPart->stPosition.xZ + xH0;
            p_stBalloon->a4_stCorner[2].xX = R3_FMA(xParam1, xCos1 * xR1, p_stPart->stPosition.xX);
            p_stBalloon->a4_stCorner[2].xY = R3_FMA(xParam1, xSin1 * xR1, p_stPart->stPosition.xY);
            p_stBalloon->a4_stCorner[2].xZ = p_stPart->stPosition.xZ + xH1;
            p_stBalloon->a4_stCorner[3].xX = R3_FMA(xParam1, xCos0 * xR1, p_stPart->stPosition.xX);
            p_stBalloon->a4_stCorner[3].xY = R3_FMA(xParam1, xSin0 * xR1, p_stPart->stPosition.xY);
            p_stBalloon->a4_stCorner[3].xZ = p_stPart->stPosition.xZ + xH1;
            p_stBalloon->stCenter.xX = 0.5f * (p_stBalloon->a4_stCorner[0].xX + p_stBalloon->a4_stCorner[1].xX);
            p_stBalloon->stCenter.xY = 0.5f * (p_stBalloon->a4_stCorner[0].xY + p_stBalloon->a4_stCorner[1].xY);
            p_stBalloon->stCenter.xZ = 0.5f * (p_stBalloon->a4_stCorner[0].xZ + p_stBalloon->a4_stCorner[2].xZ);
            /* coins resserrés vers le centre (facteur V2.y, relu à chaque coordonnée)
             * EN: corners tightened toward the center (factor V2.y, reread at each coordinate) */
            for (k = 0, p_stCorner = p_stBalloon->a4_stCorner; k < 4; k++, p_stCorner++) {
                p_stCorner->xX = R3_FMA(p_stV2->xY, p_stCorner->xX - p_stBalloon->stCenter.xX, p_stBalloon->stCenter.xX);
                p_stCorner->xY = R3_FMA(p_stV2->xY, p_stCorner->xY - p_stBalloon->stCenter.xY, p_stBalloon->stCenter.xY);
                p_stCorner->xZ = R3_FMA(p_stV2->xY, p_stCorner->xZ - p_stBalloon->stCenter.xZ, p_stBalloon->stCenter.xZ);
            }
            AGO2_fn_vBalloonUVs(p_stBalloon, xParam2);
            p_stBalloon->stAngularSpeed.xX = AGO2_fn_xRandomIn(-5.0f, 10.0f);
            p_stBalloon->stAngularSpeed.xY = AGO2_fn_xRandomIn(-5.0f, 10.0f);
            p_stBalloon->stAngularSpeed.xZ = AGO2_fn_xRandomIn(-5.0f, 10.0f);
            /* vitesse : du centre de la sphère vers le morceau
             * EN: velocity: from the center of the sphere toward the piece */
            xSpeed = xParam3 * AGO2_fn_xRandomIn(0.5f, 2.5f);
            xDX = p_stBalloon->stCenter.xX - p_stPart->stPosition.xX;
            p_stBalloon->stSpeed.xX = xDX;
            xDY = p_stBalloon->stCenter.xY - p_stPart->stPosition.xY;
            p_stBalloon->stSpeed.xY = xDY;
            xDZ = p_stBalloon->stCenter.xZ - p_stPart->stPosition.xZ;
            p_stBalloon->stSpeed.xZ = xDZ;
            xInv = 1.0f / (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
            p_stBalloon->stSpeed.xX = xSpeed * (xInv * p_stBalloon->stSpeed.xX);
            p_stBalloon->stSpeed.xY = xSpeed * (xInv * p_stBalloon->stSpeed.xY);
            p_stBalloon->stSpeed.xZ = xSpeed * (xInv * p_stBalloon->stSpeed.xZ);
            p_stBalloon->xAlpha = AGO2_C_xBalloonAlpha;
            p_stBalloon->xFadeSpeed = AGO2_fn_xRandomIn(255.0f, 257.0f);
            p_stBalloon->bDisplayed = 0;
            p_stBalloon->xGravityOrSpin = AGO2_fn_xRandomIn(1.0f, 2.0f);
            ulNbKept++;
            p_stBalloon++;
        }
    }
    p_stPart->lNbParticles = (ubiS32)ulNbKept;
    return 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
AGO2_tdstFreeZone AGO2_g_a_stFreeZones[1002];   /* données+0x166448 */
AGO2_tdstMemBlock AGO2_g_a_stMemBlocks[5000];   /* données+0x52bc8 */
AGO2_tdstPart AGO2_g_a_stParts[310];   /* données+0x42fc0 */
AGO2_tdstTypeDesc AGO2_g_a_stTypes[AGO2_C_ulNbTypes];   /* données+0x42a48 */
ubiU8 AGO2_g_a_ucMemHeap[1048576] __attribute__((aligned(16)));   /* données+0x66448 */
ubiU8 AGO2_g_a_ucTypeDisplayed[AGO2_C_ulNbTypes];   /* données+0x42a14 */
MTH_tdxReal AGO2_g_a_xCosTable[AGO2_C_lNbCosValues];   /* données+0x523b0 */
GLD_tdstViewportAttributes *AGO2_g_p_stCurrentViewport;   /* données+0x42a0c */
AGO_V4D AGO2_g_stBeesTarget;   /* données+0x52380 */
AGO_V4D AGO2_g_stCameraDirection;   /* données+0x52390 */
AGO_V4D AGO2_g_stCameraPosition;   /* données+0x523a0 */
ubiU32 AGO2_g_ulNbFreeZones = 0x1u;   /* données+0x442c */
ubiU32 AGO2_g_ulNbMemBlocks;   /* données+0x4430 */
ubiU32 AGO2_g_ulNbParts;   /* données+0x42a10 */
ubiU32 AGO2_g_ulNextHandle = 0x1u;   /* données+0x4428 */
ubiU32 AGO3_g_a_ulPartHandles[AGO3_C_ulMaxParts];   /* données+0x169598 */
ubiU32 AGO3_g_bFakeInstanceDisplay;   /* données+0x169584 */
ubiU32 AGO3_g_bReInitInProgress;   /* données+0x169590 */
AGO3_tdstDigitalScoreSlot AGO3_g_stDigitalScore;   /* données+0x169350 */
ubiU32 AGO3_g_ulLastHandle;   /* données+0x169594 */
ubiU32 AGO3_g_ulLastProcessedFrame = 0xffffffffu;   /* données+0xafbc */
ubiU32 AGO3_g_ulNbParts;   /* données+0x169588 */
ubiU32 AGO3_g_ulReInitId;   /* données+0x16958c */
ubiU32 AGO3_g_ulTransitionHandle;   /* données+0x169344 */
#endif /* R3_NATIVE */
