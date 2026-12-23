/*
 * hie.c — module HIE : accesseurs et manipulation de la hiérarchie de super-objets (feuilles).
 * (Un seul fichier : le banc relie à l'original tout appel entre fichiers, même vers une fonction recompilée.)
 * Globales : src/platform/r3_globals.tsv et src/hie/globals.tsv.
 * Commentaire avant chaque fonction : décalages des copies d'origine dans la section de code du fragment Mac.
 *
 * EN: hie.c — HIE module: accessors and manipulation of the superobject hierarchy (leaves).
 * (A single file: the test bench links to the original every call between files, even to a rewritten function.)
 * Globals: src/platform/r3_globals.tsv and src/hie/globals.tsv.
 * Comment before each function: offsets of the original copies in the code section of the Mac fragment.
 */
#include "hie_int.h"
#include "../platform/r3_port.h"

/* 0x3a3b0 0x67b20 0xe9f40 0x139180 0x167080 0x1b5300 0x1ce8a0 0x1d0930 */
ubiU32 HIE_fn_ulGetSuperObjectType(HIE_tdstSuperObject *hSO)
{
    return hSO->ulTypeOfLinkedObject;
}

/* 0x3a350 0x67ac0 0xe9ee0 0x139120 0x1b52a0 0x1f4810 */
void *HIE_fn_hGetSuperObjectObject(HIE_tdstSuperObject *hSO)
{
    return hSO->hLinkedObject;
}

/* 0x3a2b0 0x1b5350 */
HIE_tdstSuperObject *HIE_fn_hGetSuperObjectFirstChild(HIE_tdstSuperObject *hSO)
{
    return hSO->hFirstElement;
}

/* 0x1d29f0 */
HIE_tdstSuperObject *HIE_fn_hGetSuperObjectFather(HIE_tdstSuperObject *hSO)
{
    return hSO->hFather;
}

/* 0x1d2ac0 : tolère un pointeur nul | EN: tolerates a null pointer */
HIE_tdstSuperObject *HIE_fn_hForceGetSuperObjectNextBrother(HIE_tdstSuperObject *hSO)
{
    if (hSO == NULL)
        return NULL;
    return hSO->hNextBrother;
}

/* 0x1d2a50 */
HIE_tdstSuperObject *HIE_fn_hForceGetSuperObjectPrevBrother(HIE_tdstSuperObject *hSO)
{
    if (hSO == NULL)
        return NULL;
    return hSO->hPrevBrother;
}

/* 0x1d2720 : compteur sur 16 bits (comparé après extension de signe), comme l'original
 * EN: 16-bit counter (compared after sign extension), like the original */
HIE_tdstSuperObject *HIE_fn_hGetChildNumber(HIE_tdstSuperObject *hSO, ubiS32 lIndex)
{
    HIE_tdstSuperObject *hChild = hSO->hFirstElement;
    ubiS16 i;

    for (i = 0; i < lIndex; i++)
        hChild = hChild->hNextBrother;
    return hChild;
}

/* 0x1a4160 */
ubiS32 HIE_fn_lGetSuperObjectDrawMask(HIE_tdstSuperObject *hSO)
{
    return hSO->lDrawModeMask;
}

/* 0x1a4100 */
void HIE_fn_vSetSuperObjectDrawMask(HIE_tdstSuperObject *hSO, ubiS32 lMask)
{
    hSO->lDrawModeMask = lMask;
}

/* 0x1d2ca0 : retire le super-objet de la liste de ses frères et de son père (compteur décrémenté,
 * premier/dernier fils mis à jour), puis efface ses liens.
 * EN: remove the superobject from the list of its siblings and from its parent (counter decremented,
 * first/last child updated), then clear its links. */
void HIE_fn_vIsolate(HIE_tdstSuperObject *hSO)
{
    if (hSO->hNextBrother != NULL)
        hSO->hNextBrother->hPrevBrother = hSO->hPrevBrother;
    if (hSO->hPrevBrother != NULL)
        hSO->hPrevBrother->hNextBrother = hSO->hNextBrother;
    if (hSO->hFather != NULL) {
        hSO->hFather->lNumberOfElements--;
        if (hSO->hFather->hFirstElement == hSO)
            hSO->hFather->hFirstElement = hSO->hNextBrother;
        if (hSO->hFather->hLastElement == hSO)
            hSO->hFather->hLastElement = hSO->hPrevBrother;
    }
    hSO->hNextBrother = NULL;
    hSO->hPrevBrother = NULL;
    hSO->hFather = NULL;
}

/* 0x1d3010 */
void HIE_fn_SO_UnsetSuperImposedClipping(HIE_tdstSuperObject *hSO)
{
    hSO->ulFlags &= ~HIE_C_Flag_SuperImposedClipping;
}

/* 0x1d3110 */
void HIE_fn_SO_vSetOutLineMode(HIE_tdstSuperObject *hSO, ubiU8 bOn, ubiU32 ulColor)
{
    if (bOn)
        hSO->ulFlags |= HIE_C_Flag_OutLineMode;
    else
        hSO->ulFlags &= ~HIE_C_Flag_OutLineMode;
    hSO->ulOutlineColor = ulColor;
}

/* 0x184c60 : lumière associée à un acteur, si elle est allumée | EN: light associated with an actor, if it is on */
void *HIE_fn_hGetSuperObjectLight(HIE_tdstSuperObject *hSO)
{
    tdstMSLight *hMSLight;

    if (hSO->ulTypeOfLinkedObject != HIE_C_ulActor)
        return NULL;
    hMSLight = M_hEngineObject(hSO)->h_MSLight;
    if (hMSLight != NULL && hMSLight->bLocalLight != 0)
        return hMSLight->p_stLight;
    return NULL;
}

/* ==== Validité des matrices globales, piles de matrices ==============================================
 * EN: ==== Validity of global matrices, matrix stacks ===================================================== */

/* Une matrice globale est valide si elle a été calculée à la trame courante, ou si elle est marquée -1
 * (toujours valide). Le compteur de trame ne vaut jamais -1.
 * EN: A global matrix is valid if it was computed at the current frame, or if it is marked -1
 * (always valid). The frame counter is never -1. */

/* 0x1d2060 */
void HIE_fn_vValidateGlobalMatrix(HIE_tdstSuperObject *hSO)
{
    hSO->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;
}

/* 0x1d20c0 */
ACP_tdxBool HIE_fn_bIsGlobalMatrixValid(HIE_tdstSuperObject *hSO)
{
    ubiS32 lFrame = hSO->lLastComputeFrame;

    return lFrame == HIE_g_lGlobalMatrixFrameCounter || lFrame == -1;
}

/* 0x1d25d0 */
void HIE_fn_vInitGlobalMatrixFrameCounter(ubiS32 lFrame)
{
    HIE_g_lGlobalMatrixFrameCounter = (lFrame == -1) ? lFrame + 1 : lFrame;
}

/* 0x1d2630 : marque la matrice comme calculée à une trame passée (en évitant -1)
 * EN: mark the matrix as computed at a past frame (avoiding -1) */
void HIE_fn_vInvalidateOneGlobalMatrix(HIE_tdstSuperObject *hSO)
{
    ubiS32 lCounter;

    if (hSO->lLastComputeFrame == -1)
        return;
    lCounter = HIE_g_lGlobalMatrixFrameCounter;
    if (lCounter == 0)
        hSO->lLastComputeFrame = lCounter - 2;
    else
        hSO->lLastComputeFrame = lCounter - 1;
}

/* 0x1d26c0 : passe à la trame suivante (en sautant -1 : deux écritures dans ce cas, comme l'original)
 * EN: move to the next frame (skipping -1: two writes in that case, like the original) */
void HIE_fn_vInvalidateAllGlobalMatrices(void)
{
    ubiS32 lCounter = HIE_g_lGlobalMatrixFrameCounter + 1;

    HIE_g_lGlobalMatrixFrameCounter = lCounter;
    if (lCounter == -1)
        HIE_g_lGlobalMatrixFrameCounter = lCounter + 1;
}

/* 0x1d23e0 : matrice locale = inverse(globale du père) × globale
 * EN: local matrix = inverse(parent's global) × global */
void HIE_fn_vComputeNewRelativeMatrix(HIE_tdstSuperObject *hSO)
{
    MAT_tdstTransformation stInvFather;

    MAT_fn_vInvert(&stInvFather, (MAT_tdstTransformation *)hSO->hFather->hGlobalMatrix);
    MAT_fn_vCompose((MAT_tdstTransformation *)hSO->hLocalMatrix, &stInvFather,
                    (MAT_tdstTransformation *)hSO->hGlobalMatrix);
}

/* 0x1cfc40 */
void *HIE_fn_pGetCurrentInCamCoordsMatrix(void)
{
    return HIE_g_p_stCurrentInCamCoordsMatrix;
}

/* 0x1cfb60 */
void *HIE_hRetrieveCurrentMatrix(void)
{
    return HIE_fn_pGetCurrentInCamCoordsMatrix();
}

/* 0x1cfc90 : dépile ; le sommet devient l'élément d'index (nouveau nombre - 1)
 * EN: pop; the top becomes the element of index (new count - 1) */
ACP_tdxBool HIE_fn_bPopOnCameraMatrixStack(void)
{
    ubiU32 ulIndex = HIE_g_ulCameraMatrixStackIndex;

    if (ulIndex == 0)
        return 0;
    ulIndex--;
    HIE_g_ulCameraMatrixStackIndex = ulIndex;
    HIE_g_p_stCurrentInCamCoordsMatrix = &HIE_g_a_stCameraMatrixStack[(ubiS32)ulIndex - 1];
    return 1;
}

/* ==== Pile des matrices de dessin ====================================================================
 * EN: ==== Drawing matrix stack =========================================================================== */

/* Le sommet de la pile est recopié dans les deux pointeurs de matrice courante (relu après l'écriture du
 * nombre, comme l'original).
 * EN: The top of the stack is copied into the two current matrix pointers (reread after the count is
 * written, like the original). */
static void HIE_fn_vSetStackCount(ubiS32 lNb)
{
    MAT_tdstTransformation *p_stTop;

    HIE_g_lNbMatrixInStack = lNb;
    p_stTop = HIE_g_a_p_stMatrixStack[lNb - 1];
    HIE_g_p_stCurrentMatrix = p_stTop;
    GLI_g_p_stCurrentStackMatrix = p_stTop;
}

/* 0x1cfec0 : empile une matrice (déjà calculée) | EN: push a matrix (already computed) */
ACP_tdxBool HIE_fn_bStoreMatrix(MAT_tdstTransformation *p_stMatrix)
{
    ubiS32 lNb = HIE_g_lNbMatrixInStack;

    if (lNb == HIE_C_lMatrixStackSize)
        return 0;
    HIE_g_a_p_stMatrixStack[lNb] = p_stMatrix;
    HIE_fn_vSetStackCount(lNb + 1);
    return 1;
}

/* 0x1cff60 */
ACP_tdxBool HIE_fn_bPopMatrix(void)
{
    ubiS32 lNb = HIE_g_lNbMatrixInStack;

    if (lNb == 0)
        return 0;
    HIE_fn_vSetStackCount(lNb - 1);
    return 1;
}

/* 0x1cffd0 : empile la matrice du bas de la pile (identité)
 * EN: push the matrix at the bottom of the stack (identity) */
ACP_tdxBool HIE_fn_bLoadIdentity(void)
{
    ubiS32 lNb = HIE_g_lNbMatrixInStack;

    if (lNb == HIE_C_lMatrixStackSize)
        return 0;
    HIE_g_a_p_stMatrixStack[lNb] = HIE_g_a_p_stMatrixStack[0];
    HIE_fn_vSetStackCount(lNb + 1);
    return 1;
}

/* 0x1d0050 : vide la pile, puis y laisse l'identité | EN: empty the stack, then leave the identity in it */
void HIE_fn_vInitMatrixStack(void)
{
    MAT_tdstTransformation *p_stIdentity = HIE_g_a_p_stMatrixStack[0];

    HIE_g_lNbMatrixInStack = 0;
    MAT_fn_vSetIdentity(p_stIdentity);
    HIE_fn_vSetStackCount(HIE_g_lNbMatrixInStack + 1);
}

/* 0x1d00f0 : alloue la matrice identité du bas de la pile
 * EN: allocate the identity matrix at the bottom of the stack */
void HIE_fn_vCreateMatrixStack(void)
{
    MAT_tdstTransformation *p_stIdentity = (MAT_tdstTransformation *)HMU_fn_p_vMalloc(sizeof(MAT_tdstTransformation), 0);

    MAT_fn_vSetIdentity(p_stIdentity);
    HIE_g_a_p_stMatrixStack[0] = p_stIdentity;
    HIE_g_lNbMatrixInStack = 1;
}

/* 0x1d24f0 : empile la matrice globale du super-objet, recalculée (sommet × locale) si elle n'est plus valide
 * EN: push the superobject's global matrix, recomputed (top × local) if it is no longer valid */
void HIE_fn_vPushMatrix(HIE_tdstSuperObject *hSO)
{
    if (HIE_fn_bIsGlobalMatrixValid(hSO)) {
        HIE_fn_bStoreMatrix(hSO->hGlobalMatrix);
        return;
    }
    MAT_fn_vCompose(hSO->hGlobalMatrix, HIE_g_a_p_stMatrixStack[HIE_g_lNbMatrixInStack - 1], hSO->hLocalMatrix);
    HIE_fn_bStoreMatrix(hSO->hGlobalMatrix);
    HIE_fn_vValidateGlobalMatrix(hSO);
}

/* ==== Pile des matrices caméra =======================================================================
 * EN: ==== Camera matrix stack ============================================================================ */

/* 0x1cfd10 : empile sommet × matrice (refusé si la pile est vide ou pleine)
 * EN: push top × matrix (refused if the stack is empty or full) */
ACP_tdxBool HIE_fn_bPushOnCameraMatrixStack(MAT_tdstTransformation *p_stMatrix)
{
    ubiU32 ulIndex = HIE_g_ulCameraMatrixStackIndex;

    if (ulIndex == 0 || ulIndex == HIE_C_lCameraMatrixStackSize)
        return 0;
    MAT_fn_vCompose(&HIE_g_a_stCameraMatrixStack[ulIndex], &HIE_g_a_stCameraMatrixStack[ulIndex - 1], p_stMatrix);
    ulIndex = HIE_g_ulCameraMatrixStackIndex + 1;
    HIE_g_ulCameraMatrixStackIndex = ulIndex;
    HIE_g_p_stCurrentInCamCoordsMatrix = &HIE_g_a_stCameraMatrixStack[ulIndex - 1];
    return 1;
}

/* 0x1d2480 */
void HIE_fn_vPushOnCameraMatrixStack(HIE_tdstSuperObject *hSO)
{
    HIE_fn_bPushOnCameraMatrixStack(hSO->hLocalMatrix);
}

/* ==== Matrices globales de la hiérarchie =============================================================
 * EN: ==== Global matrices of the hierarchy =============================================================== */

/* 0x1d2830 : recalcule les matrices globales de tous les ancêtres, de la racine vers le père ; la matrice
 * courante finit sur la globale du père. (L'original déroule huit niveaux de récursion.)
 * EN: recompute the global matrices of all ancestors, from the root to the parent; the current
 * matrix ends on the parent's global. (The original unrolls eight levels of recursion.) */
void HIE_fn_vRecUpdateGlobalMatrix(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hFather = hSO->hFather;

    if (hFather == NULL)
        return;
    HIE_fn_vRecUpdateGlobalMatrix(hFather);
    MAT_fn_vCompose(hFather->hGlobalMatrix, HIE_g_p_stUpdateCurrentMatrix, hFather->hLocalMatrix);
    HIE_g_p_stUpdateCurrentMatrix = hFather->hGlobalMatrix;
}

/* 0x1d2790 : recalcule la matrice globale du super-objet depuis la racine (bas de la pile = identité)
 * EN: recompute the superobject's global matrix from the root (bottom of the stack = identity) */
void HIE_fn_vUpdateGlobalMatrix(HIE_tdstSuperObject *hSO)
{
    HIE_g_p_stUpdateCurrentMatrix = HIE_g_a_p_stMatrixStack[0];
    HIE_fn_vRecUpdateGlobalMatrix(hSO);
    MAT_fn_vCompose(hSO->hGlobalMatrix, HIE_g_p_stUpdateCurrentMatrix, hSO->hLocalMatrix);
}

/* 0x1d1b50 : invalide les matrices globales du sous-arbre (l'original déroule six niveaux)
 * EN: invalidate the global matrices of the subtree (the original unrolls six levels) */
void HIE_fn_vInvalidateHierarchy(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;

    HIE_fn_vInvalidateOneGlobalMatrix(hSO);
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        HIE_fn_vInvalidateHierarchy(hChild);
}

/* 0x1d2140 : détache le super-objet et le rattache au nouveau père (en premier fils si ucAsFirstChild, en
 * dernier sinon), puis recalcule sa matrice locale pour garder sa position globale. L'original isole deux fois
 * l'objet : la seconde fois ne fait rien (ses liens sont déjà nuls).
 * EN: detach the superobject and attach it to the new parent (as first child if ucAsFirstChild, as
 * last otherwise), then recompute its local matrix to keep its global position. The original isolates the object
 * twice: the second time does nothing (its links are already null). */
void HIE_fn_vChangeFather(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hNewFather, ubiU8 ucAsFirstChild)
{
    HIE_fn_vIsolate(hSO);
    if (ucAsFirstChild) {
        hSO->hNextBrother = hNewFather->hFirstElement;
        hSO->hFather = hNewFather;
        if (hNewFather->hLastElement == NULL)
            hNewFather->hLastElement = hSO;
        else
            hNewFather->hFirstElement->hPrevBrother = hSO;
        hNewFather->hFirstElement = hSO;
    } else {
        hSO->hPrevBrother = hNewFather->hLastElement;
        hSO->hFather = hNewFather;
        if (hNewFather->hFirstElement == NULL)
            hNewFather->hFirstElement = hSO;
        else
            hNewFather->hLastElement->hNextBrother = hSO;
        hNewFather->hLastElement = hSO;
    }
    hNewFather->lNumberOfElements++;
    HIE_fn_vComputeNewRelativeMatrix(hSO);
}

/* ==== Parcours de la hiérarchie ======================================================================
 * EN: ==== Hierarchy traversal ============================================================================ */

/* 0x1cf430 : marque les matrices du sous-arbre comme périmées (trame précédente), sans descendre dans les
 * acteurs (l'original déroule huit niveaux)
 * EN: mark the matrices of the subtree as stale (previous frame), without descending into
 * actors (the original unrolls eight levels) */
void HIE_fn_vResetMatrix(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;

    hSO->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter - 1;
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        if (hChild->ulTypeOfLinkedObject != HIE_C_ulActor)
            HIE_fn_vResetMatrix(hChild);
}

/* 0x1ce600 : vrai si le sous-arbre contient un objet d'un des types « miroir » (l'original déroule huit
 * niveaux)
 * EN: true if the subtree contains an object of one of the "mirror" types (the original unrolls eight
 * levels) */
ACP_tdxBool HIE_fn_bFindMirrorInHierarchy(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;

    if (hSO->ulTypeOfLinkedObject & HIE_C_ulMirrorTypes)
        return 1;
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        if (HIE_fn_bFindMirrorInHierarchy(hChild))
            return 1;
    return 0;
}

/* 0x1d0a60 */
ACP_tdxBool HIE_bDetectIntersectSegmentWithSuperObject(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                                      HIE_tdstSuperObject *hSO)
{
    void *hFound = NULL;
    ubiS16 wNbFound = 0;

    return HIE_cDetectObjectIntersectSegmentWithSuperObject(p_stA, p_stB, hSO, 0, &hFound, &wNbFound) != 0;
}

/* ==== Objets superposés (affichés dans la fenêtre fixe) ==============================================
 * EN: ==== Superimposed objects (displayed in the fixed window) =========================================== */

/* 0x1d3310 */
HIE_tdstSuperObject *HIE_fn_hGetElementFormFixViewport(ubiS16 wIndex)
{
    if (wIndex < HIE_g_wNbSuperImposedObjects)
        return HIE_g_a_hSuperImposedObjects[wIndex];
    return NULL;
}

/* 0x1d3280 : marque l'objet comme superposé et l'ajoute à la table (s'il reste de la place). Renvoie
 * l'objet : valeur laissée dans r3 par l'original.
 * EN: mark the object as superimposed and add it to the table (if there is room left). Returns
 * the object: value left in r3 by the original. */
HIE_tdstSuperObject *HIE_fn_SO_vSetSuperimposedFlag(HIE_tdstSuperObject *hSO)
{
    ubiU32 ulFlags = hSO->ulFlags;
    ubiS16 wNb;

    if ((ulFlags & HIE_C_Flag_SuperImposed) == HIE_C_Flag_SuperImposed)
        return hSO;
    hSO->ulFlags = ulFlags | HIE_C_Flag_SuperImposed | HIE_C_Flag_NotPickable;
    wNb = HIE_g_wNbSuperImposedObjects;
    if (wNb >= HIE_C_lMaxSuperImposedObjects)
        return hSO;
    HIE_g_wNbSuperImposedObjects = wNb + 1;
    HIE_g_a_hSuperImposedObjects[wNb] = hSO;
    return hSO;
}

/* 0x1d3190 : enlève la marque et retire l'objet de la table (remplacé par le dernier). L'original ne renvoie
 * rien explicitement : r3 vaut l'objet, ou 0 s'il a été retiré de la table (reproduit pour le banc).
 * EN: remove the mark and take the object out of the table (replaced by the last). The original returns
 * nothing explicitly: r3 is the object, or 0 if it was removed from the table (reproduced for the test bench). */
HIE_tdstSuperObject *HIE_fn_SO_vClearSuperimposedFlag(HIE_tdstSuperObject *hSO)
{
    ubiU32 ulFlags = hSO->ulFlags;
    ubiS16 wIndex;

    if ((ulFlags & HIE_C_Flag_SuperImposed) != HIE_C_Flag_SuperImposed)
        return hSO;
    hSO->ulFlags = ulFlags & ~(HIE_C_Flag_SuperImposed | HIE_C_Flag_NotPickable);
    if (HIE_g_wNbSuperImposedObjects == 0)
        return hSO;
    for (wIndex = 0; wIndex < HIE_C_lMaxSuperImposedObjects; wIndex++) {
        if (HIE_g_a_hSuperImposedObjects[wIndex] == hSO) {
            ubiS16 wLast = (ubiS16)(HIE_g_wNbSuperImposedObjects - 1);

            HIE_g_wNbSuperImposedObjects = wLast;
            if (wLast != 0)
                HIE_g_a_hSuperImposedObjects[wIndex] = HIE_g_a_hSuperImposedObjects[wLast];
            HIE_g_a_hSuperImposedObjects[wLast] = NULL;
            return NULL;
        }
    }
    return hSO;
}

/* 0x1d3070 : n'agit que sur un objet superposé | EN: only acts on a superimposed object */
void HIE_fn_SO_SetSuperImposedClipping(HIE_tdstSuperObject *hSO, ubiS32 lLeft, ubiS32 lTop, ubiS32 lRight,
                                       ubiS32 lBottom)
{
    ubiU32 ulFlags = hSO->ulFlags;

    if ((ulFlags & HIE_C_Flag_SuperImposed) != HIE_C_Flag_SuperImposed)
        return;
    hSO->ulFlags = ulFlags | HIE_C_Flag_SuperImposedClipping;
    GAM_fn_vSetFixClippingCoordinates(lLeft, lTop, lRight, lBottom);
}

/* Met de côté les wNb objets superposés. Les tables mises de côté ne sont pas bornées : leurs écritures peuvent
 * déborder sur les compteurs et sur la table courante. L'ordre des lectures et des écritures de l'original
 * (boucle déroulée par 8, compteurs relus entre les deux parties) est donc reproduit à l'identique.
 * EN: Set aside the wNb superimposed objects. The set-aside tables are not bounded: their writes may
 * overflow onto the counters and the current table. The order of reads and writes of the original
 * (loop unrolled by 8, counters reread between the two parts) is therefore reproduced identically. */
/* Cache au compilateur l'objet désigné par un pointeur : les tables débordent sur les globales voisines, et
 * clang supposerait sinon qu'un accès indexé reste dans son tableau (et réordonnerait les accès).
 * EN: Hides from the compiler the object designated by a pointer: the tables overflow onto neighboring globals, and
 * clang would otherwise assume that an indexed access stays within its array (and would reorder accesses). */
#define HIE_M_Launder(p) __asm__("" : "+r"(p))

static void HIE_fn_vSaveOneSuperImposedObject(ubiS32 i, ubiS16 wSaved, HIE_tdstSuperObject *hSO, ubiU8 ucLevel)
{
    ubiU8 *a_ucLevels = HIE_g_a_ucSavedSuperImposedLevels;
    HIE_tdstSuperObject **a_hSaved = HIE_g_a_hSavedSuperImposedObjects;

    HIE_M_Launder(a_ucLevels);
    HIE_M_Launder(a_hSaved);
    a_ucLevels[i] = ucLevel;
    HIE_g_wNbSavedSuperImposedObjects = (ubiS16)(wSaved + 1);
    a_hSaved[wSaved] = hSO;
}

static void HIE_fn_vSaveSuperImposedObjects(ubiS16 wNb)
{
    ubiS32 i = 0;

    if (wNb <= 0)
        return;
    if (wNb > 8) {
        ubiU32 ulNbGroups = (ubiU32)(wNb - 8 + 7) >> 3;
        ubiU8 ucLevel = HIE_g_ucSuperImposedLevel;
        ubiU8 *a_ucLevels = HIE_g_a_ucSavedSuperImposedLevels;
        HIE_tdstSuperObject **a_hSaved = HIE_g_a_hSavedSuperImposedObjects;

        HIE_M_Launder(a_ucLevels);
        HIE_M_Launder(a_hSaved);
        for (; ulNbGroups != 0; ulNbGroups--, i += 8) {
            HIE_tdstSuperObject **a_hSrc = HIE_g_a_hSuperImposedObjects;

            HIE_M_Launder(a_hSrc);
            a_hSrc += i;
            ubiU8 *a_ucDst = &a_ucLevels[i];
            ubiS16 wK = HIE_g_wNbSavedSuperImposedObjects;
            HIE_tdstSuperObject *hA = a_hSrc[0], *hB;

            /* lectures de la table courante en avance d'un objet sur les écritures, comme l'original
             * EN: reads of the current table one object ahead of the writes, like the original */
            a_ucDst[0] = ucLevel;
            hB = a_hSrc[1];
            HIE_g_wNbSavedSuperImposedObjects = (ubiS16)(wK + 1);
            a_hSaved[wK] = hA;
            a_ucDst[1] = ucLevel;
            HIE_g_wNbSavedSuperImposedObjects = (ubiS16)(wK + 2);
            a_hSaved[(ubiS16)(wK + 1)] = hB;
            hA = a_hSrc[2];
            HIE_g_wNbSavedSuperImposedObjects = (ubiS16)(wK + 3);
            a_ucDst[2] = ucLevel;
            a_hSaved[(ubiS16)(wK + 2)] = hA;
            hA = a_hSrc[3];
            HIE_g_wNbSavedSuperImposedObjects = (ubiS16)(wK + 4);
            a_ucDst[3] = ucLevel;
            a_hSaved[(ubiS16)(wK + 3)] = hA;
            hA = a_hSrc[4];
            HIE_g_wNbSavedSuperImposedObjects = (ubiS16)(wK + 5);
            a_ucDst[4] = ucLevel;
            a_hSaved[(ubiS16)(wK + 4)] = hA;
            hA = a_hSrc[5];
            HIE_g_wNbSavedSuperImposedObjects = (ubiS16)(wK + 6);
            a_ucDst[5] = ucLevel;
            a_hSaved[(ubiS16)(wK + 5)] = hA;
            HIE_g_wNbSavedSuperImposedObjects = (ubiS16)(wK + 7);
            hA = a_hSrc[6];
            a_ucDst[6] = ucLevel;
            hB = a_hSrc[7];
            a_hSaved[(ubiS16)(wK + 6)] = hA;
            a_ucDst[7] = ucLevel;
            HIE_g_wNbSavedSuperImposedObjects = (ubiS16)(wK + 8);
            a_hSaved[(ubiS16)(wK + 7)] = hB;
        }
    }
    {
        ubiS16 wNb2 = HIE_g_wNbSuperImposedObjects;    /* relu | EN: reread */
        ubiU8 ucLevel = HIE_g_ucSuperImposedLevel;
        HIE_tdstSuperObject **a_hSrc = HIE_g_a_hSuperImposedObjects;

        HIE_M_Launder(a_hSrc);
        for (; i < wNb2; i++) {
            ubiS16 wSaved = HIE_g_wNbSavedSuperImposedObjects;

            HIE_fn_vSaveOneSuperImposedObject(i, wSaved, a_hSrc[i], ucLevel);
        }
    }
}

/* 0x1d2d60 : lSave non nul : met de côté la table des objets superposés (avec le niveau courant) et monte
 * d'un niveau ; nul : descend d'un niveau et reprend les objets mis de côté à ce niveau qui sont encore
 * valides. (Le niveau est rangé à l'index de l'objet dans la table, non à sa place parmi les objets mis de
 * côté : comme l'original.) L'original ne renvoie rien explicitement : la valeur rendue est ce qu'il laisse
 * dans r3 (ancien niveau, dernier niveau lu ou ancien nombre d'objets mis de côté), reproduite pour le banc.
 *
 * EN: lSave nonzero: set aside the superimposed object table (with the current level) and go up
 * one level; zero: go down one level and take back the objects set aside at that level that are still
 * valid. (The level is stored at the object's index in the table, not at its place among the objects set
 * aside: like the original.) The original returns nothing explicitly: the value returned is what it leaves
 * in r3 (old level, last level read or old number of objects set aside), reproduced for the test bench. */
ubiU32 HIE_fn_SO_SwitchSuperImposedTab(ubiS32 lSave)
{
    ubiU32 ulR3;

    if (lSave != 0) {
        ubiS16 wNb = HIE_g_wNbSuperImposedObjects;

        if (wNb != 0) {
            HIE_fn_vSaveSuperImposedObjects(wNb);
            HIE_g_wNbSuperImposedObjects = 0;
        }
        ulR3 = HIE_g_ucSuperImposedLevel;
        HIE_g_ucSuperImposedLevel = (ubiU8)(ulR3 + 1);
        return ulR3;
    }
    {
        ubiS16 wSaved = HIE_g_wNbSavedSuperImposedObjects;

        ulR3 = HIE_g_ucSuperImposedLevel;
        HIE_g_ucSuperImposedLevel = (ubiU8)(ulR3 - 1);
        if (wSaved == 0)
            return ulR3;
    }
    HIE_g_wNbSuperImposedObjects = 0;
    while (HIE_g_wNbSavedSuperImposedObjects > 0) {
        ubiS16 wSaved;

        ulR3 = HIE_g_a_ucSavedSuperImposedLevels[HIE_g_wNbSavedSuperImposedObjects - 1];
        if (ulR3 != HIE_g_ucSuperImposedLevel)
            break;
        if (fn_ucStdGameCheckValidity(HIE_g_a_hSavedSuperImposedObjects[HIE_g_wNbSavedSuperImposedObjects - 1])) {
            ubiS16 wNb = HIE_g_wNbSuperImposedObjects;
            HIE_tdstSuperObject *hSO = HIE_g_a_hSavedSuperImposedObjects[HIE_g_wNbSavedSuperImposedObjects - 1];
            HIE_tdstSuperObject **a_hDst = HIE_g_a_hSuperImposedObjects;

            HIE_M_Launder(a_hDst);
            HIE_g_wNbSuperImposedObjects = wNb + 1;
            a_hDst[wNb] = hSO;
        }
        wSaved = HIE_g_wNbSavedSuperImposedObjects;
        ulR3 = (ubiU32)(ubiS32)wSaved;
        HIE_g_wNbSavedSuperImposedObjects = wSaved - 1;
    }
    return ulR3;
}

/* ==== Divers =========================================================================================
 * EN: ==== Miscellaneous ================================================================================== */

/* 0x1d0980 : paramètres de l'éclairage précalculé (RLI) des personnages ; les deux derniers indices sont
 * donnés à partir de 1
 * EN: parameters of the precomputed lighting (RLI) of characters; the last two indices are
 * given starting from 1 */
void HIE_vSetCharactereRLI(ubiU8 ucParam1, ubiU8 ucParam2, ubiU8 ucParam3, MTH_tdxReal xFactor)
{
    HIE_g_ucCharacterRLIParam1 = ucParam1;
    HIE_g_ucCharacterRLIParam2 = (ubiU8)(ucParam2 - 1);
    HIE_g_ucCharacterRLIParam3 = (ubiU8)(ucParam3 - 1);
    HIE_g_xCharacterRLIFactor = xFactor;
}

/* 0x1d2b30 : alloue et initialise un tableau de lNb super-objets (matrice globale identité allouée ; la
 * matrice locale n'est pas touchée)
 * EN: allocate and initialize an array of lNb superobjects (identity global matrix allocated; the
 * local matrix is not touched) */
HIE_tdstSuperObject *HIE_fn_p_stCreateSuperObjectTab(ubiS32 lNb)
{
    HIE_tdstSuperObject *a_stTab = (HIE_tdstSuperObject *)HMU_fn_p_vMalloc((ubiU32)lNb * sizeof(HIE_tdstSuperObject), 0);
    HIE_tdstSuperObject *hSO = a_stTab;
    ubiS32 i;

    for (i = 0; i < lNb; i++, hSO++) {
        hSO->hFirstElement = NULL;
        hSO->hLastElement = NULL;
        hSO->lNumberOfElements = 0;
        hSO->hNextBrother = NULL;
        hSO->hPrevBrother = NULL;
        hSO->hFather = NULL;
        hSO->ulTypeOfLinkedObject = HIE_C_ulTypeUnknown;
        hSO->hLinkedObject = NULL;
        hSO->hVisualBoundingVolume = NULL;
        hSO->hCollideBoundingVolume = NULL;
        hSO->lDrawModeMask = -1;
        hSO->ulFlags = 0;
        hSO->hGlobalMatrix = GEO_fn_hCreateMatrix();
        MAT_fn_vSetIdentity(hSO->hGlobalMatrix);
        hSO->lLastComputeFrame = 0;
        HIE_fn_vInvalidateOneGlobalMatrix(hSO);
        hSO->stSemiLookAtVector.xX = 0.0f;
        hSO->stSemiLookAtVector.xY = 0.0f;
        hSO->stSemiLookAtVector.xZ = 0.0f;
        hSO->fTransparenceLevel = 255.0f;
        hSO->ulFlags &= ~HIE_C_Flag_NoViewportLights;
        hSO->lDisplayPrioriry = 0;
        hSO->ulOutlineColor = 0;
        hSO->bIsSPO = 0;
        hSO->lIL_Status = 0;
        hSO->stIL_AmbientColor.xX = 0.0f;
        hSO->stIL_AmbientColor.xY = 0.0f;
        hSO->stIL_AmbientColor.xZ = 0.0f;
        hSO->stIL_ParallelDirection.xX = 0.0f;
        hSO->stIL_ParallelDirection.xY = 0.0f;
        hSO->stIL_ParallelDirection.xZ = 0.0f;
        hSO->stIL_ParallelColor.xX = 0.0f;
        hSO->stIL_ParallelColor.xY = 0.0f;
        hSO->stIL_ParallelColor.xZ = 0.0f;
        hSO->ucSuperImposedOnWhichViewport = 0;
    }
    return a_stTab;
}

/* 0x1cdd20 : objet géométrique d'un super-objet : direct (type 0x400) ou premier niveau de détail du
 * jeu visuel de l'objet physique (types 0x08/0x10 : objet physique, 0x20/0x40 : objet physique instancié)
 * EN: geometric object of a superobject: direct (type 0x400) or first level of detail of the
 * visual set of the physical object (types 0x08/0x10: physical object, 0x20/0x40: instanced physical object) */
GEO_tdstGeometricObject *HIE_fn_p_stGetGeometricObjectFromSuperObject(HIE_tdstSuperObject *hSO)
{
    GEO_tdstGeometricObject *p_stGeo = NULL;
    MTH_tdxReal xThreshold;
    ubiU32 ulType = hSO->ulTypeOfLinkedObject;

    if (ulType == HIE_C_ulGeometricObject)
        p_stGeo = (GEO_tdstGeometricObject *)hSO->hLinkedObject;
    else if (ulType & HIE_C_ulPhysicalObjectTypes)
        GLI_vGetVisualSetLOD(PO_fn_hGetVisualSet(hSO->hLinkedObject), 0, &xThreshold, &p_stGeo);
    else if (ulType & HIE_C_ulIPOTypes)
        GLI_vGetVisualSetLOD(PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(hSO->hLinkedObject)), 0, &xThreshold,
                             &p_stGeo);
    return p_stGeo;
}

/* 0x1d1d70 : recalcule les matrices globales du sous-arbre en le parcourant avec la pile de dessin
 * (l'original déroule six niveaux)
 * EN: recompute the global matrices of the subtree by walking it with the drawing stack
 * (the original unrolls six levels) */
void HIE_fn_vRefreshHierarchy(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;

    HIE_fn_vPushMatrix(hSO);
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        HIE_fn_vRefreshHierarchy(hChild);
    HIE_fn_bPopMatrix();
}

/* ==== Envoi à l'affichage des objets superposés ======================================================
 * EN: ==== Sending superimposed objects to display ======================================================== */

/* Fonction d'une instruction de COL (0x96660, absente de l'index) : le centre est au début de la sphère
 * EN: One-instruction function of COL (0x96660, absent from the index): the center is at the start of the sphere */
static MTH3D_tdstVector *HIE_fn_p_stGetCenterOfBoundingSphere(void *p_stSphere)
{
    return (MTH3D_tdstVector *)p_stSphere;
}

/* Fonction d'une instruction de GLI (0x12a8a0, sans nom dans l'index)
 * EN: One-instruction function of GLI (0x12a8a0, unnamed in the index) */
static void HIE_fn_vSinusEffectSetState(ubiU8 ucState)
{
    GLI_g_ucSinusEffectState = ucState;
}

/* Test du masque avant d'envoyer un module (rlwinm. sur les bits 8, 6, 7 : 0x1cf98c, 0x1ce074, 0x1cf800, 0x1cf678,
 * 0x1cec2c) : mode A avec le bit 0x02000000, ou mode B sans lui. Le reflet d'un miroir est envoyé avec le masque
 * moins 0x2100000 (bit 0x02000000 retiré, SCT_fn_vSendSectorWhereIAmToViewportWithMirror) : seuls les modules du
 * mode B y sont dessinés.
 * EN: Mask test before sending a module (rlwinm. on bits 8, 6, 7: 0x1cf98c, 0x1ce074, 0x1cf800, 0x1cf678,
 * 0x1cec2c): mode A with bit 0x02000000, or mode B without it. A mirror's reflection is sent with the mask
 * minus 0x2100000 (bit 0x02000000 removed, SCT_fn_vSendSectorWhereIAmToViewportWithMirror): only the mode B
 * modules are drawn there. */
static ACP_tdxBool HIE_fn_bMaskSelectsModule(ubiS32 lMask)
{
    if ((lMask & HIE_C_lDrawMaskModeA) && (lMask & HIE_C_lDrawMaskVisible))
        return 1;
    return (lMask & HIE_C_lDrawMaskModeB) && !(lMask & HIE_C_lDrawMaskVisible);
}

/* Un module est envoyé si le masque le choisit (voir ci-dessus) et qu'il n'est pas caché
 * EN: A module is sent if the mask chooses it (see above) and it is not hidden */
static ACP_tdxBool HIE_fn_bModuleIsDrawn(HIE_tdstSuperObject *hSO, ubiS32 lMask)
{
    return HIE_fn_bMaskSelectsModule(lMask) && !(hSO->ulFlags & HIE_C_Flag_Hidden);
}

/* 0x1cdf70 : envoie un objet superposé (et ses fils qui ne sont pas des acteurs) à la fenêtre fixe courante.
 * Un acteur n'est envoyé que s'il a des fils et que sa sphère de visibilité passe le découpage.
 * EN: send a superimposed object (and its children that are not actors) to the current fixed window.
 * An actor is only sent if it has children and its visibility sphere passes clipping. */
void HIE_fn_vSendSPOToFixViewport(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO, ubiS32 lDrawMask,
                                  ubiS32 lCulling)
{
    HIE_tdstSuperObject *hChild;

    if (hSO->ucSuperImposedOnWhichViewport != AGO_g_ucCurrentViewportId)
        return;
    HIE_fn_vPushMatrix(hSO);
    HIE_fn_vPushOnCameraMatrixStack(hSO);
    if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor) {
        if (hSO->lNumberOfElements > 0) {
            void *p_stSphere = hSO->hVisualBoundingVolume;
            tdstStandardGame *p_stStdGame = M_hEngineObject(hSO)->h_StandardGame;
            MTH3D_tdstVector stCenter;
            MTH_tdxReal xRadius = 0.0f;
            ubiU32 ulCustomBits;
            ACP_tdxBool bDrawn;
            void *hLight;
            ubiU8 ucRLI1, ucRLI2, ucRLI0;
            MTH_tdxReal xRLIFactor;

            if (p_stSphere != NULL) {
                R3_CopyWord(&stCenter.xX, &HIE_fn_p_stGetCenterOfBoundingSphere(p_stSphere)->xX);
                R3_CopyWord(&stCenter.xY, &HIE_fn_p_stGetCenterOfBoundingSphere(p_stSphere)->xY);
                R3_CopyWord(&stCenter.xZ, &HIE_fn_p_stGetCenterOfBoundingSphere(p_stSphere)->xZ);
                xRadius = COL_fn_xGetRadiusOfBoundingSphere(p_stSphere);
            }
            if (lCulling != HIE_C_lNoCulling && p_stSphere != NULL)
                lCulling = GEO_lCullingSphereNoMMM(p_stVpt, &stCenter, xRadius, hSO->hGlobalMatrix, lCulling);
            else
                lCulling = HIE_C_lNoCulling;
            lDrawMask = (lDrawMask | (ubiS32)HIE_C_lDrawMaskSPOForced) & hSO->lDrawModeMask;
            ulCustomBits = fn_ulStandardGameGetCustomBitsSO(hSO);
            if (HIE_fn_bModuleIsDrawn(hSO, lDrawMask) && lCulling != 0) {
                p_stStdGame->ucMiscFlags |= HIE_C_ucMiscFlagInFixViewport;
                ulCustomBits &= ~HIE_C_ulCustomBitNotInFixViewport;
                bDrawn = 1;
            } else {
                if (AGO_g_ucCurrentViewportId != 0)
                    ulCustomBits |= HIE_C_ulCustomBitNotInFixViewport;
                p_stStdGame->ucMiscFlags &= ~HIE_C_ucMiscFlagInFixViewport;
                bDrawn = 0;
            }
            p_stStdGame->ulCustomBits = ulCustomBits;
            if (bDrawn) {
                if (hSO->ulFlags & HIE_C_Flag_NoViewportLights)
                    GLI_xSetViewportLightsOnOff(0);
                hLight = HIE_fn_hGetSuperObjectLight(hSO);
                if (hLight != NULL)
                    GLI_vAddLightToViewport(p_stVpt, hLight);
                ucRLI0 = fn_ucGetNumberOfRLIFromCharacter(hSO, &ucRLI1, &ucRLI2, &xRLIFactor);
                HIE_vSetCharactereRLI(ucRLI0, ucRLI1, ucRLI2, xRLIFactor);
                for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
                    if (hChild->ulTypeOfLinkedObject == HIE_C_ulActor)
                        continue;
                    hChild->ucSuperImposedOnWhichViewport = hSO->ucSuperImposedOnWhichViewport;
                    HIE_fn_vSendSPOToFixViewport(p_stVpt, hChild, lDrawMask, lCulling);
                }
                if (hLight != NULL)
                    GLI_vPopLightsInViewport(p_stVpt, 1);
                if (hSO->ulFlags & HIE_C_Flag_NoViewportLights)
                    GLI_xSetViewportLightsOnOff(1);
                HIE_vSetCharactereRLI(0, 0, 0, 0.0f);
            }
        }
    } else {
        lDrawMask &= hSO->lDrawModeMask;
        if (HIE_fn_bModuleIsDrawn(hSO, lDrawMask))
            fn_vSendOneModuleToViewPort(p_stVpt, hSO, lDrawMask);
        for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
            if (hChild->ulTypeOfLinkedObject == HIE_C_ulActor)
                continue;
            hChild->ucSuperImposedOnWhichViewport = hSO->ucSuperImposedOnWhichViewport;
            HIE_fn_vSendSPOToFixViewport(p_stVpt, hChild, lDrawMask, lCulling);
        }
    }
    HIE_fn_bPopMatrix();
    HIE_fn_bPopOnCameraMatrixStack();
}

/* 0x1cde10 : envoie tous les objets superposés à la fenêtre fixe (brouillard coupé, effet sinusoïdal coupé si
 * la seconde fenêtre n'en veut pas), chacun avec son découpage propre
 * EN: send all superimposed objects to the fixed window (fog off, sine effect off if
 * the second window does not want it), each with its own clipping */
ACP_tdxBool HIE_fn_bSendSPOToFixViewport(GLD_tdstViewportAttributes *p_stVpt, ubiS32 lDrawMask)
{
    ubiS8 cFogForced = SECT_g_cFogForced;
    ubiU8 ucSinusState;
    ubiS16 wIndex;

    SECT_g_cFogForced = 0;
    GLI_vFogOff();
    ucSinusState = GLI_fn_SinusEffect_vGetState();
    if (GLI_fn_SinusEffect_cIsSecondViewportAffected() != 0)
        HIE_fn_vSinusEffectSetState(0);
    HIE_fn_bInitCameraMatrixStack(p_stVpt);
    for (wIndex = 0; wIndex < HIE_g_wNbSuperImposedObjects; wIndex++) {
        /* le drapeau vient d'être posé : le test de l'original est toujours vrai
         * EN: the flag has just been set: the original's test is always true */
        HIE_g_a_hSuperImposedObjects[wIndex]->ulFlags |= HIE_C_Flag_SuperImposedClipping;
        GAM_fn_vClipFixObject(p_stVpt);
        HIE_fn_vSendSPOToFixViewport(p_stVpt, HIE_g_a_hSuperImposedObjects[wIndex],
                                     lDrawMask & HIE_g_a_hSuperImposedObjects[wIndex]->lDrawModeMask, 0);
        HIE_g_a_hSuperImposedObjects[wIndex]->ulFlags |= HIE_C_Flag_SuperImposedClipping;
        GAM_fn_vResetClipFixObject(p_stVpt);
    }
    HIE_fn_vSinusEffectSetState(ucSinusState);
    SECT_g_cFogForced = cFogForced;
    if (cFogForced != 0)
        GLI_vFogOn();
    return 1;
}

/* Fonction d'une instruction de COL (0x967d0, absente de l'index) : le point minimal est au début de la boîte
 * EN: One-instruction function of COL (0x967d0, absent from the index): the minimum point is at the start of the box */
static MTH3D_tdstVector *HIE_fn_p_stGetMinPointOfParallelBox(void *p_stBox)
{
    return (MTH3D_tdstVector *)p_stBox;
}

/* 0x1ce2d0 : range dans les tables les miroirs visibles du sous-arbre (et leur objet géométrique), dans la
 * limite de wMax. Un objet dont le volume de visibilité est découpé n'est pas exploré.
 * L'original ne renvoie rien explicitement : la valeur rendue est ce qu'il laisse dans r3 (fenêtre, résultat
 * du dernier découpage, ancien nombre de miroirs, ou valeur du dernier fils exploré), reproduite pour le banc.
 * EN: store in the tables the visible mirrors of the subtree (and their geometric object), within the
 * limit of wMax. An object whose visibility volume is clipped is not explored.
 * The original returns nothing explicitly: the value returned is what it leaves in r3 (window, result
 * of the last clipping, old number of mirrors, or value of the last child explored), reproduced for the test
 * bench. */
ubiU32 HIE_fn_hFindAllMirrorsInHierarchy(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO,
                                         HIE_tdstSuperObject **a_hMirrors, GEO_tdstGeometricObject **a_hGeo,
                                         ubiS16 *p_wNb, ubiS16 wMax)
{
    ubiU32 ulType = hSO->ulTypeOfLinkedObject;
    ubiU32 ulIsBox = hSO->ulFlags & HIE_C_Flag_BoxBoundingVolume;
    void *p_stBox = ulIsBox ? hSO->hVisualBoundingVolume : NULL;
    void *p_stSphere = ulIsBox ? NULL : hSO->hVisualBoundingVolume;
    MTH3D_tdstVector stCenter, stMin, stMax;
    MTH_tdxReal xRadius = 0.0f;
    ubiU32 ulR3 = (ubiU32)(unsigned long)p_stVpt;
    HIE_tdstSuperObject *hChild;

    if (ulIsBox && p_stBox != NULL) {
        MTH3D_tdstVector *p_stMin = HIE_fn_p_stGetMinPointOfParallelBox(p_stBox);
        MTH3D_tdstVector *p_stMax = COL_fn_pGetMaxPointOfParallelBox(p_stBox);
        MTH3D_tdstVector *p_stT = (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hSO->hGlobalMatrix)
                                      ->stTransformMatrix.stCol_3;
        MAT_tdstTransformation stUnused;   /* mise à l'identité par l'original, jamais lue
                                            * EN: set to identity by the original, never read */

        stMin.xY = p_stMin->xY + p_stT->xY;
        stMin.xX = p_stMin->xX + p_stT->xX;
        stMin.xZ = p_stMin->xZ + p_stT->xZ;
        stMax.xY = p_stMax->xY + p_stT->xY;
        stMax.xX = p_stMax->xX + p_stT->xX;
        stMax.xZ = p_stMax->xZ + p_stT->xZ;
        MAT_fn_vSetIdentity(&stUnused);
    }
    if (!ulIsBox && p_stSphere != NULL) {
        R3_CopyWord(&stCenter.xX, &HIE_fn_p_stGetCenterOfBoundingSphere(p_stSphere)->xX);
        R3_CopyWord(&stCenter.xY, &HIE_fn_p_stGetCenterOfBoundingSphere(p_stSphere)->xY);
        R3_CopyWord(&stCenter.xZ, &HIE_fn_p_stGetCenterOfBoundingSphere(p_stSphere)->xZ);
        xRadius = COL_fn_xGetRadiusOfBoundingSphere(p_stSphere);
    }
    if (p_stSphere != NULL || p_stBox != NULL) {
        ubiS32 lVisible;

        if (!ulIsBox)
            lVisible = GEO_lCullingSphere(p_stVpt, &stCenter, xRadius, hSO->hGlobalMatrix, 0);
        else
            lVisible = GEO_lCullingBox(p_stVpt, &stMin, &stMax, 0);
        ulR3 = (ubiU32)lVisible;
        if (lVisible == 0)
            return ulR3;
    }
    if (ulType & HIE_C_ulMirrorTypes) {
        ubiS16 wNb = *p_wNb;

        ulR3 = (ubiU32)(ubiS32)wNb;
        if (wNb < wMax) {
            a_hMirrors[wNb] = hSO;
            if (ulType == HIE_C_ulMirror) {
                a_hGeo[*p_wNb] = (GEO_tdstGeometricObject *)hSO->hLinkedObject;
            } else if (ulType == HIE_C_ulPOMirror) {
                GLI_vGetVisualSetLOD(PO_fn_hGetVisualSet(hSO->hLinkedObject), 0, &HIE_g_xMirrorLODThreshold,
                                     &HIE_g_hMirrorGeometricObject);
                a_hGeo[*p_wNb] = HIE_g_hMirrorGeometricObject;
            } else if (ulType == HIE_C_ulIPOMirror) {
                GLI_vGetVisualSetLOD(PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(hSO->hLinkedObject)), 0,
                                     &HIE_g_xMirrorLODThreshold, &HIE_g_hMirrorGeometricObject);
                a_hGeo[*p_wNb] = HIE_g_hMirrorGeometricObject;
            }
            wNb = *p_wNb;
            ulR3 = (ubiU32)(ubiS32)wNb;
            *p_wNb = wNb + 1;
        }
    }
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        ulR3 = HIE_fn_hFindAllMirrorsInHierarchy(p_stVpt, hChild, a_hMirrors, a_hGeo, p_wNb, wMax);
    return ulR3;
}

/* ==== Envoi à l'affichage des personnages ============================================================
 * EN: ==== Sending characters to display ================================================================== */

/* 0x1cf790 : envoie les modules d'un personnage (sous-arbre sans les acteurs fils ni les objets superposés),
 * avec sa lumière propre
 * EN: send the modules of a character (subtree without the child actors or superimposed objects),
 * with its own light */
void HIE_fn_vSendCharacterModulesToViewPort(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO,
                                            ubiS32 lDrawMask)
{
    HIE_tdstSuperObject *hChild;
    void *hLight;

    if (hSO->ulFlags & HIE_C_Flag_SuperImposed)
        return;
    HIE_fn_vPushMatrix(hSO);
    HIE_fn_vPushOnCameraMatrixStack(hSO);
    if (hSO->ulFlags & HIE_C_Flag_NoViewportLights)
        GLI_xSetViewportLightsOnOff(0);
    hLight = HIE_fn_hGetSuperObjectLight(hSO);
    if (hLight != NULL)
        GLI_vAddLightToViewport(p_stVpt, hLight);
    lDrawMask &= hSO->lDrawModeMask;
    if (HIE_fn_bModuleIsDrawn(hSO, lDrawMask))
        fn_vSendOneModuleToViewPort(p_stVpt, hSO, lDrawMask);
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        if (hChild->ulTypeOfLinkedObject != HIE_C_ulActor)
            HIE_fn_vSendCharacterModulesToViewPort(p_stVpt, hChild, lDrawMask);
    if (hLight != NULL)
        GLI_vPopLightsInViewport(p_stVpt, 1);
    if (hSO->ulFlags & HIE_C_Flag_NoViewportLights)
        GLI_xSetViewportLightsOnOff(1);
    HIE_fn_bPopMatrix();
    HIE_fn_bPopOnCameraMatrixStack();
}

/* 0x1cf630 : dessine l'ombre dynamique des objets physiques d'un personnage
 * EN: draw the dynamic shadow of a character's physical objects */
void HIE_fn_vSendCharacterDynShadowToViewPort(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO,
                                              ubiS32 lDrawMask)
{
    HIE_tdstSuperObject *hChild;

    if (hSO->ulFlags & HIE_C_Flag_SuperImposed)
        return;
    HIE_fn_vPushMatrix(hSO);
    HIE_fn_vPushOnCameraMatrixStack(hSO);
    lDrawMask &= hSO->lDrawModeMask;
    if (HIE_fn_bModuleIsDrawn(hSO, lDrawMask) && hSO->ulTypeOfLinkedObject == HIE_C_ulPhysicalObject)
        GLI_vDrawVisualSetDynamicShadow(PO_fn_hGetVisualSet(hSO->hLinkedObject));
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        if (hChild->ulTypeOfLinkedObject != HIE_C_ulActor)
            HIE_fn_vSendCharacterDynShadowToViewPort(p_stVpt, hChild, lDrawMask);
    HIE_fn_bPopMatrix();
    HIE_fn_bPopOnCameraMatrixStack();
}

/* ==== Envoi à l'affichage du monde statique et des fausses instances ==================================
 * EN: ==== Sending the static world and fake instances to display ========================================= */

/* 0x1cf930 : envoie le sous-arbre du monde statique ; chaque fils est découpé par sa boîte de visibilité
 * (dans le repère du monde : translation seule), et n'est exploré que s'il est visible (ou marqué).
 * EN: send the static world subtree; each child is clipped by its visibility box
 * (in the world frame: translation only), and is only explored if it is visible (or marked). */
void HIE_fn_vSendStaticWorldToViewport(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO,
                                       ubiS32 lDrawMask, ubiS32 lCulling)
{
    HIE_tdstSuperObject *hChild;

    lDrawMask &= hSO->lDrawModeMask;
    HIE_fn_vPushMatrix(hSO);
    HIE_fn_vPushOnCameraMatrixStack(hSO);
    if (hSO->ulFlags & HIE_C_Flag_OutLineMode)
        GLI_vSetOutlineMode(1, hSO->ulOutlineColor, 0.5f);
    if (lCulling != 0 && HIE_fn_bModuleIsDrawn(hSO, lDrawMask))
        fn_vSendOneModuleToViewPort(p_stVpt, hSO, lDrawMask);
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        void *p_stBox = hChild->hVisualBoundingVolume;
        ubiS32 lChildCulling;

        if (p_stBox != NULL) {
            MTH3D_tdstVector *p_stMin = HIE_fn_p_stGetMinPointOfParallelBox(p_stBox);
            MTH3D_tdstVector *p_stMax = COL_fn_pGetMaxPointOfParallelBox(p_stBox);
            MAT_tdstTransformation *p_stGlobal = hChild->hGlobalMatrix;
            MTH3D_tdstVector stMin, stMax;

            if (p_stGlobal->eType != MAT_C_ucIdentityMatrix) {
                MTH3D_tdstVector *p_stT = (MTH3D_tdstVector *)&p_stGlobal->stTransformMatrix.stCol_3;

                stMin.xY = p_stT->xY + p_stMin->xY;
                stMin.xZ = p_stT->xZ + p_stMin->xZ;
                stMin.xX = p_stT->xX + p_stMin->xX;
                stMax.xY = p_stT->xY + p_stMax->xY;
                stMax.xX = p_stT->xX + p_stMax->xX;
                stMax.xZ = p_stT->xZ + p_stMax->xZ;
                p_stMin = &stMin;
                p_stMax = &stMax;
            }
            lChildCulling = GEO_lCullingBox(p_stVpt, p_stMin, p_stMax, lCulling);
        } else {
            lChildCulling = 64;   /* pas de boîte : visible | EN: no box: visible */
        }
        if (lChildCulling != 0 || (hChild->ulFlags & HIE_C_Flag_IgnoreCulling))
            HIE_fn_vSendStaticWorldToViewport(p_stVpt, hChild, lDrawMask, lChildCulling);
    }
    if (hSO->ulFlags & HIE_C_Flag_OutLineMode)
        GLI_vSetOutlineMode(0, hSO->ulOutlineColor, 0.5f);
    HIE_fn_bPopMatrix();
    HIE_fn_bPopOnCameraMatrixStack();
}

/* Place la matrice locale du personnage en p_stPosition (une matrice identité devient « translation »)
 * EN: Place the character's local matrix at p_stPosition (an identity matrix becomes "translation") */
static void HIE_fn_vSetCharacterPosition(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPosition)
{
    MAT_tdstTransformation *p_stLocal = hSO->hLocalMatrix;

    if (p_stLocal->eType == MAT_C_ucIdentityMatrix)
        p_stLocal->eType = MAT_C_ucTranslation;
    R3_CopyWord(&p_stLocal->stTransformMatrix.stCol_3.xX, &p_stPosition->xX);
    R3_CopyWord(&p_stLocal->stTransformMatrix.stCol_3.xY, &p_stPosition->xY);
    R3_CopyWord(&p_stLocal->stTransformMatrix.stCol_3.xZ, &p_stPosition->xZ);
    p_stLocal->stTransformMatrix.stCol_3.xW = 1.0f;
}

/* 0x1cf170 : dessine le personnage de la liste à chacune de ses positions actives (en déplaçant sa matrice
 * locale, rétablie à la fin)
 * EN: draw the list's character at each of its active positions (by moving its local matrix,
 * restored at the end) */
void HIE_fn_SendListOfFakeInstanceToViewport(GLD_tdstViewportAttributes *p_stVpt, tdstCheapCharacterList *p_stList)
{
    MTH3D_tdstVector stSavedPosition;
    ubiS32 lDrawMask;
    ubiU32 i;

    HIE_g_hCurrentFakeInstance = p_stList->hCharacter;
    HIE_g_lFakeInstanceUnknown2 = -1;
    HIE_g_lFakeInstanceUnknown1 = 0;
    p_stList->ulUnknown544 = 1;
    {
        HIE_tdstSuperObject *hSO = HIE_g_hCurrentFakeInstance;
        MAT_tdstTransformation *p_stLocal = hSO->hLocalMatrix;

        lDrawMask = hSO->lDrawModeMask;
        R3_CopyWord(&stSavedPosition.xX, &p_stLocal->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&stSavedPosition.xY, &p_stLocal->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&stSavedPosition.xZ, &p_stLocal->stTransformMatrix.stCol_3.xZ);
    }
    if (p_stList->hAuraMaterial != NULL && HIE_g_ulFakeInstanceCondition == 0)
        p_stList->ulUnknown540 = 1;
    for (i = 0; i < p_stList->ulNbInstances; i++) {
        HIE_tdstCheapCharacter *p_stInst = &p_stList->a_stInstances[i];
        HIE_tdstSuperObject *hChild;
        HIE_tdstSuperObject *hSO;

        if (p_stInst->cActive == 0)
            continue;
        HIE_fn_vSetCharacterPosition(HIE_g_hCurrentFakeInstance, &p_stInst->stPosition);
        if (p_stList->ulFlags & HIE_C_ulCheapListOrient) {
            MTH3D_tdstVector stI, stJ, stK;
            HIE_tdstSuperObject *hFake = HIE_g_hCurrentFakeInstance;

            stI.xX = -p_stInst->xDirX;
            stI.xY = p_stInst->xDirY;
            stI.xZ = 0.0f;
            stJ.xX = -p_stInst->xDirY;
            stJ.xY = -p_stInst->xDirX;
            stJ.xZ = 0.0f;
            stK.xX = 0.0f;
            stK.xY = 0.0f;
            stK.xZ = 1.0f;
            MAT_fn_vSetRotationVectors(hFake->hLocalMatrix, &stI, &stJ, &stK);
        }
        HIE_fn_vResetMatrix(HIE_g_hCurrentFakeInstance);
        HIE_fn_vRefreshHierarchy(HIE_g_hCurrentFakeInstance);
        HIE_fn_vPushMatrix(HIE_g_hCurrentFakeInstance);
        hSO = HIE_g_hCurrentFakeInstance;
        if (fn_bIsInFix(hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? hSO->hLinkedObject : NULL))
            GLI_vSetSendingACharacter(2);
        else
            GLI_vSetSendingACharacter(1);
        for (hChild = HIE_g_hCurrentFakeInstance->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
            if (hChild->ulTypeOfLinkedObject != HIE_C_ulActor)
                HIE_fn_vSendCharacterModulesToViewPort(p_stVpt, hChild, lDrawMask);
        GLI_vSetSendingACharacter(0);
        HIE_fn_bPopMatrix();
    }
    HIE_fn_vSetCharacterPosition(HIE_g_hCurrentFakeInstance, &stSavedPosition);
    HIE_fn_vResetMatrix(HIE_g_hCurrentFakeInstance);
    HIE_g_hCurrentFakeInstance = NULL;
}

/* ==== Intersection d'un segment avec la hiérarchie ===================================================
 * EN: ==== Intersection of a segment with the hierarchy =================================================== */

/* Codes renvoyés par HIE_cDetectObjectIntersectSegmentWithSuperObject
 * EN: Codes returned by HIE_cDetectObjectIntersectSegmentWithSuperObject */
#define HIE_C_cDetectNone 0
#define HIE_C_cDetectPicked 1        /* segment qui touche l'objet de collision (prise)
                                      * EN: segment that touches the collision object (hold) */
#define HIE_C_cDetectFace 2          /* segment qui traverse une face de l'objet de collision
                                      * EN: segment that crosses a face of the collision object */
#define HIE_C_cDetectAll 3           /* mode « tous » : liste remplie | EN: "all" mode: list filled */

/* 0x1d0b30 : cherche les objets de collision du sous-arbre touchés par le segment (p_stPoint, p_stVector).
 * cCollectAll nul : s'arrête au premier (rangé en a_hFound[0]) ; sinon les range tous (50 au plus).
 * Les variables de travail sont statiques dans l'original (globales ici), donc écrasées par la récursion.
 * EN: look for the collision objects of the subtree touched by the segment (p_stPoint, p_stVector).
 * cCollectAll zero: stops at the first (stored in a_hFound[0]); otherwise stores them all (50 at most).
 * The working variables are static in the original (globals here), therefore overwritten by the recursion. */
ubiS8 HIE_cDetectObjectIntersectSegmentWithSuperObject(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stVector,
                                                       HIE_tdstSuperObject *hSO, ubiS8 cCollectAll,
                                                       void **a_hFound, ubiS16 *p_wNbFound)
{
    HIE_tdstSuperObject *hChild;
    ubiU32 ulFlags;

    *p_wNbFound = 0;
    HIE_g_p_stDetectSphere = NULL;
    HIE_g_p_stDetectBox = NULL;
    HIE_g_hDetectGeometricObject = NULL;
    HIE_g_hDetectCollideObject = NULL;
    ulFlags = hSO->ulFlags;
    if ((ulFlags & HIE_C_Flag_Hidden) && (ulFlags & HIE_C_Flag_NotPickable))
        return HIE_C_cDetectNone;
    HIE_g_p_stDetectTranslation =
        (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3;
    HIE_g_ucDetectIsBox = (ubiU8)(hSO->ulFlags & HIE_C_Flag_BoxBoundingVolume);

    /* volume de visibilité | EN: visibility volume */
    if (HIE_g_ucDetectIsBox) {
        HIE_g_p_stDetectBox = hSO->hVisualBoundingVolume;
        if (HIE_g_p_stDetectBox != NULL) {
            MTH3D_tdstVector *p_stMin = HIE_fn_p_stGetMinPointOfParallelBox(HIE_g_p_stDetectBox);
            MTH3D_tdstVector *p_stMax = COL_fn_pGetMaxPointOfParallelBox(HIE_g_p_stDetectBox);
            MTH3D_tdstVector *p_stT = HIE_g_p_stDetectTranslation;
            MTH_tdxReal xTY = p_stT->xY, xTZ = p_stT->xZ, xTX = p_stT->xX;

            HIE_g_stDetectBoxMin.xY = p_stMin->xY + xTY;
            HIE_g_stDetectBoxMin.xX = p_stMin->xX + xTX;
            HIE_g_stDetectBoxMin.xZ = p_stMin->xZ + xTZ;
            HIE_g_stDetectBoxMax.xY = p_stMax->xY + xTY;
            HIE_g_stDetectBoxMax.xX = p_stMax->xX + xTX;
            HIE_g_stDetectBoxMax.xZ = p_stMax->xZ + xTZ;
        }
    } else {
        HIE_g_p_stDetectSphere = hSO->hVisualBoundingVolume;
    }
    if (HIE_g_p_stDetectSphere == NULL && HIE_g_p_stDetectBox == NULL) {
        HIE_g_bDetectHit = 1;
    } else if (HIE_g_ucDetectIsBox == 0) {
        void *p_stSphere = HIE_g_p_stDetectSphere;
        MAT_tdstTransformation *p_stGlobal = hSO->hGlobalMatrix;
        MTH3D_tdstVector stCenter;
        MTH_tdxReal xScale;

        MAT_fn_vApplyOnVertex(&stCenter, p_stGlobal, HIE_fn_p_stGetCenterOfBoundingSphere(p_stSphere));
        xScale = MAT_fn_xGetMaxScale(p_stGlobal);
        HIE_g_bDetectHit = INT_fn_bDetectIntersectSegmentWithSphere(
            p_stPoint, p_stVector, &stCenter, COL_fn_xGetRadiusOfBoundingSphere(p_stSphere) * xScale);
    } else {
        HIE_g_bDetectHit = INT_fn_bDetectIntersectSegmentWithBox(p_stPoint, p_stVector, &HIE_g_stDetectBoxMin,
                                                                 &HIE_g_stDetectBoxMax, NULL);
    }

    /* objet de collision de ce super-objet | EN: collision object of this superobject */
    if (HIE_g_bDetectHit) {
        ubiU32 ulType = hSO->ulTypeOfLinkedObject;

        HIE_g_ulDetectType = ulType;
        if (ulType & HIE_C_ulNoGeometryTypes) {
            HIE_g_hDetectGeometricObject = NULL;
            HIE_g_hDetectCollideObject = NULL;
        } else if (ulType & HIE_C_ulPhysicalObjectTypes) {
            GLI_vGetVisualSetLOD(PO_fn_hGetVisualSet(hSO->hLinkedObject), 0, &HIE_g_xMirrorLODThreshold,
                                 &HIE_g_hMirrorGeometricObject);
            HIE_g_hDetectCollideObject = NULL;
            HIE_g_hDetectGeometricObject = HIE_g_hMirrorGeometricObject;
        } else if (ulType & HIE_C_ulIPOTypes) {
            void *hCollSet = PO_fn_hGetCollideSet(IPO_fn_hGetPhysicalObject(hSO->hLinkedObject));

            HIE_g_hDetectCollideObject = hCollSet != NULL ? PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(hCollSet) : NULL;
        } else if (ulType == HIE_C_ulActor) {
            HIE_g_hDetectGeometricObject = NULL;
            HIE_g_hDetectCollideObject = fn_hMakeOneObjectFromManyZdx(3, hSO);
        }
        if (HIE_g_hDetectGeometricObject != NULL || HIE_g_hDetectCollideObject != NULL) {
            ubiU32 a_ulPicked[0x118 / 4];   /* PIC_tdstPickedObject (taille inconnue ; 0x50 réservés dans l'original,
                                              suivis de la liste des fils), non lu ensuite
                                              EN: PIC_tdstPickedObject (size unknown; 0x50 reserved in the original,
                                              followed by the list of children), not read afterwards */
            ubiU32 k;

            for (k = 0; k < sizeof(a_ulPicked) / 4; k++)
                a_ulPicked[k] = 0;

            /* segment dans le repère de l'objet | EN: segment in the object's frame */
            if (hSO->ulFlags & HIE_C_Flag_TranslationOnly) {
                MTH3D_tdstVector *p_stT = HIE_g_p_stDetectTranslation;

                HIE_g_stDetectLocalPoint.xY = p_stPoint->xY - p_stT->xY;
                HIE_g_stDetectLocalPoint.xX = p_stPoint->xX - p_stT->xX;
                HIE_g_stDetectLocalPoint.xZ = p_stPoint->xZ - p_stT->xZ;
                R3_CopyWord(&HIE_g_stDetectLocalDirection.xX, &p_stVector->xX);
                R3_CopyWord(&HIE_g_stDetectLocalDirection.xY, &p_stVector->xY);
                R3_CopyWord(&HIE_g_stDetectLocalDirection.xZ, &p_stVector->xZ);
            } else {
                MAT_fn_vInvert(&HIE_g_stDetectInvMatrix, hSO->hGlobalMatrix);
                MAT_fn_vApplyOnVertex(&HIE_g_stDetectLocalPoint, &HIE_g_stDetectInvMatrix, p_stPoint);
                MAT_fn_vApplyOnVector(&HIE_g_stDetectLocalDirection, &HIE_g_stDetectInvMatrix, p_stVector);
            }
            if (HIE_g_hDetectCollideObject != NULL
                && PIC_bIntersectSegmentWithCollideObject(&HIE_g_stDetectLocalPoint, &HIE_g_stDetectLocalDirection,
                                                          HIE_g_hDetectCollideObject, a_ulPicked) != 0) {
                if (!cCollectAll) {
                    a_hFound[0] = HIE_g_hDetectCollideObject;
                    *p_wNbFound = 1;
                    return HIE_C_cDetectPicked;
                }
                if (*p_wNbFound < HIE_C_lMaxDetectedObjects) {
                    a_hFound[*p_wNbFound] = HIE_g_hDetectCollideObject;
                    (*p_wNbFound)++;
                }
            }
            if (HIE_g_hDetectCollideObject != NULL
                && INT_fn_bDetectIntersectSegmentWithFaceOfCollideObject(
                       &HIE_g_stDetectLocalPoint, &HIE_g_stDetectLocalDirection, HIE_g_hDetectCollideObject)
                && !cCollectAll) {
                a_hFound[0] = HIE_g_hDetectCollideObject;
                *p_wNbFound = 1;
                return HIE_C_cDetectFace;
            }
        }
    }

    /* fils (pas les acteurs) | EN: children (not the actors) */
    if (HIE_g_bDetectHit != 0 || (hSO->ulFlags & HIE_C_Flag_ExploreIfMissed)) {
        for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
            void *a_hChildFound[HIE_C_lMaxDetectedObjects];
            ubiS16 wNbChildFound, wIndex;
            ubiS8 cResult;

            if (hChild->ulTypeOfLinkedObject == HIE_C_ulActor)
                continue;
            cResult = HIE_cDetectObjectIntersectSegmentWithSuperObject(p_stPoint, p_stVector, hChild, cCollectAll,
                                                                       a_hChildFound, &wNbChildFound);
            if (!cCollectAll) {
                if (cResult != 0) {
                    a_hFound[0] = a_hChildFound[0];
                    return cResult;
                }
                continue;
            }
            for (wIndex = 0; wIndex < wNbChildFound; wIndex++) {
                ubiS16 wNb = *p_wNbFound;

                if (wNb >= HIE_C_lMaxDetectedObjects)
                    break;
                a_hFound[wNb] = a_hChildFound[wIndex];
                *p_wNbFound = *p_wNbFound + 1;
            }
        }
    }
    if (!cCollectAll) {
        a_hFound[0] = NULL;
        *p_wNbFound = 0;
        return HIE_C_cDetectNone;
    }
    return HIE_C_cDetectAll;
}

/* ==== Envoi d'un personnage à l'affichage ============================================================
 * EN: ==== Sending a character to display ================================================================= */

#define HIE_C_ulCustomBitZFarOverride 0x200000    /* plan lointain propre au personnage (supposé)
                                                   * EN: far plane specific to the character (assumed) */
#define HIE_C_ulCustomBitDynShadow 0x100          /* ombre dynamique (supposé) | EN: dynamic shadow (assumed) */
#define HIE_C_ucMiscFlagToDisplay 0x04            /* supposé | EN: assumed */
#define HIE_C_ulFlagZFarOverride 0x10000          /* posé pendant l'envoi avec plan lointain propre (supposé)
                                                   * EN: set while sending with its own far plane (assumed) */
#define HIE_C_lDrawMaskZFarCleared 0x8            /* retiré du masque pendant ce temps (supposé)
                                                   * EN: removed from the mask during that time (assumed) */
#define HIE_C_lCullingZFarCleared 0x30
#define HIE_C_lILStatusNoLights 2                 /* éclairage interne seul (supposé)
                                                   * EN: internal lighting only (assumed) */
#define HIE_C_lILStatusHidden 4                   /* supposé | EN: assumed */
#define HIE_C_wShadowDynamic 3

/* Applique le plan lointain propre au personnage (zone de transparence entre min et max)
 * EN: Apply the character's own far plane (transparency zone between min and max) */
static void HIE_fn_vSetCharacterZFar(HIE_tdstSuperObject *hSO, MTH_tdxReal xZFar)
{
    MTH_tdxReal xMax = (MTH_tdxReal)fn_ucStandardGameGetTransparencyZoneMaxSO(hSO);
    MTH_tdxReal xMin = (MTH_tdxReal)fn_ucStandardGameGetTransparencyZoneMinSO(hSO);

    if ((R3_FloatBits(xZFar) & 0x7FFFFFFF) == 0) {
        GEO_vSetZFar(xMax);
        GEO_vSetZFarTransparencyZone(xMax - xMin);
    } else if (xMin < xZFar) {
        GEO_vSetZFar(xZFar - xMax >= 0.0f ? xMax : xZFar);   /* fsel */
        GEO_vSetZFarTransparencyZone(GEO_xGetZFar() - xMin);
    }
}

/* 0x1ce8f0 : envoie un personnage (acteur) à l'affichage : ses fausses instances, son ombre dynamique, ses
 * lumières et ses modules, après découpage par sa sphère de visibilité
 * EN: send a character (actor) to display: its fake instances, its dynamic shadow, its
 * lights and its modules, after clipping by its visibility sphere */
void HIE_fn_vSendCharacterToViewport(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO, ubiS32 lDrawMask,
                                     ubiS32 lCulling)
{
    ubiS32 lVisibleMask = lDrawMask & HIE_C_lDrawMaskVisible;
    MTH_tdxReal xZFar = 0.0f, xZFarZone = 0.0f, xRadius = 0.0f;
    MTH3D_tdstVector *p_stCenter = NULL;
    void *p_stSphere;
    void *hLight = NULL;
    ubiU32 ulSavedFlags = 0;
    ubiS32 lSavedDrawMask = 0;
    ubiU8 bDynShadowOn = 0;
    ubiU8 bFatherPushed;
    ubiU8 bDrawn;
    ubiU32 ulCustomBits;
    ubiU32 i;
    HIE_tdstSuperObject *hFather;
    HIE_tdstSuperObject *hChild;
    tdst3dData *p_st3dData;
    tdstStandardGame *p_stStdGame;

    /* fausses instances de ce personnage | EN: fake instances of this character */
    for (i = 0; i < HIE_g_ulNbCheapCharacterLists; i++) {
        tdstCheapCharacterList *p_stList = &HIE_g_a_stCheapCharacterLists[i];

        if (p_stList->ulNbInstances != 0 && p_stList->hCharacter == hSO
            && (lVisibleMask != 0 || p_stList->ulFlags == 0)) {
            R3_PROF_BEGIN(FAUSSES);
            HIE_fn_SendListOfFakeInstanceToViewport(p_stVpt, p_stList);
            R3_PROF_END(FAUSSES);
        }
    }
    R3_PROF_BEGIN(HIERARCHIE);
    HIE_fn_vRefreshHierarchy(hSO);
    R3_PROF_END(HIERARCHIE);
    if (hSO->ulFlags & HIE_C_Flag_SuperImposed)
        return;
    if (!(M_hEngineObject(hSO)->h_StandardGame->ucMiscFlags & HIE_C_ucMiscFlagToDisplay))
        return;
    ulCustomBits = fn_ulStandardGameGetCustomBitsSO(hSO);
    if ((hSO->ulFlags & HIE_C_Flag_Hidden)
        || (hSO->lIL_Status == HIE_C_lILStatusHidden && !(GAM_g_stEngineStructure.ulTrameNumber & 1))) {
        p_stStdGame = M_hEngineObject(hSO)->h_StandardGame;
        p_stStdGame->ulCustomBits = ulCustomBits | HIE_C_ulCustomBitNotInFixViewport;
        p_stStdGame->ucMiscFlags &= ~HIE_C_ucMiscFlagInFixViewport;
        return;
    }

    /* matrices : celles du père d'abord s'il le demande | EN: matrices: the parent's first if it asks for it */
    hFather = hSO->hFather;
    bFatherPushed = 0;
    if (hFather != NULL && hFather->ulTypeOfLinkedObject == HIE_C_ulActor
        && M_hEngineObject(hFather)->h_StandardGame->ucPlatFormType != 0) {
        bFatherPushed = 1;
        HIE_fn_vPushMatrix(hFather);
        HIE_fn_vPushOnCameraMatrixStack(hFather);
    }
    HIE_fn_vPushMatrix(hSO);
    HIE_fn_vPushOnCameraMatrixStack(hSO);

    /* textures animées propres au personnage | EN: textures animated specifically for the character */
    p_st3dData = M_hEngineObject(hSO)->h_3dData;
    {
        R3_uintptr_t ulForced = (R3_uintptr_t)p_st3dData->h_CurrentCineActor;

        HIE_g_lFakeInstanceUnknown2 = -1;
        HIE_g_lFakeInstanceUnknown1 = 0;
        bDrawn = ulForced != 0;
    }
    if (p_st3dData->ulNbSkinMaterials != 0) {
        for (i = 0; i < p_st3dData->ulNbSkinMaterials; i++) {
            GLI_vSetCurrentAnimatedTextureNumber(p_st3dData->a_hSkinMaterial[i],
                                                 p_st3dData->a_wSkinIndex[i]);
            GLI_vLockAnimatedTexture(p_st3dData->a_hSkinMaterial[i]);
        }
    }

    /* sphère de visibilité, plan lointain propre | EN: visibility sphere, own far plane */
    p_stSphere = hSO->hVisualBoundingVolume;
    if (p_stSphere != NULL) {
        p_stCenter = HIE_fn_p_stGetCenterOfBoundingSphere(p_stSphere);
        xRadius = COL_fn_xGetRadiusOfBoundingSphere(p_stSphere);
    }
    if (ulCustomBits & HIE_C_ulCustomBitZFarOverride) {
        xZFar = GEO_xGetZFar();
        xZFarZone = GEO_xGetZFarTransparencyZone();
        HIE_fn_vSetCharacterZFar(hSO, xZFar);
        lCulling &= ~HIE_C_lCullingZFarCleared;
        ulSavedFlags = hSO->ulFlags;
        hSO->ulFlags = ulSavedFlags | HIE_C_ulFlagZFarOverride;
        lSavedDrawMask = hSO->lDrawModeMask;
        hSO->lDrawModeMask = lSavedDrawMask & ~HIE_C_lDrawMaskZFarCleared;
    }
    if (lCulling != HIE_C_lNoCulling && p_stSphere != NULL)
        lCulling = GEO_lCullingSphereNoMMM(p_stVpt, p_stCenter, xRadius, hSO->hGlobalMatrix, lCulling);
    else
        lCulling = HIE_C_lNoCulling;
    lDrawMask = (lDrawMask | (ubiS32)HIE_C_lDrawMaskSPOForced) & hSO->lDrawModeMask;

    /* visible ? (envoyé aussi hors découpage si les données 3D le demandent)
     * EN: visible? (also sent outside clipping if the 3D data requests it) */
    if (HIE_fn_bModuleIsDrawn(hSO, lDrawMask) && (lCulling != 0 || bDrawn)) {
        ulCustomBits &= ~HIE_C_ulCustomBitNotInFixViewport;
        bDrawn = 1;
        M_hEngineObject(hSO)->h_StandardGame->ucMiscFlags |= HIE_C_ucMiscFlagInFixViewport;
    } else {
        if (AGO_g_ucCurrentViewportId != 0)
            ulCustomBits |= HIE_C_ulCustomBitNotInFixViewport;
        bDrawn = 0;
        M_hEngineObject(hSO)->h_StandardGame->ucMiscFlags &= ~HIE_C_ucMiscFlagInFixViewport;
    }
    M_hEngineObject(hSO)->h_StandardGame->ulCustomBits = ulCustomBits;

    /* ombre dynamique | EN: dynamic shadow */
    p_st3dData = M_hEngineObject(hSO)->h_3dData;
    if (p_st3dData->xShadowQuality == HIE_C_wShadowDynamic && HIE_fn_bMaskSelectsModule(lDrawMask)
        && (ulCustomBits & HIE_C_ulCustomBitDynShadow)
        && !(hSO->ulFlags & HIE_C_Flag_Hidden)) {
        MTH_tdxReal xSize = p_st3dData->xSHWHeight;
        MTH3D_tdstVector *p_stDir = &p_st3dData->stLightDirForDynamicShadow;

        /* découpage déjà conclu (résultat non nul) : l'ombre est envoyée telle quelle ; sinon on découpe
         * d'abord la sphère de l'ombre
         * EN: clipping already concluded (nonzero result): the shadow is sent as is; otherwise the shadow sphere is
         * clipped first */
        if (lCulling == 0) {
            MTH_tdxReal xHalf = 0.5f * xSize;
            MTH3D_tdstVector stShadowCenter;

            stShadowCenter.xX = xHalf * p_stDir->xX;
            stShadowCenter.xY = xHalf * p_stDir->xY;
            stShadowCenter.xZ = xHalf * p_stDir->xZ;
            stShadowCenter.xY = p_stCenter->xY + stShadowCenter.xY;
            stShadowCenter.xZ = p_stCenter->xZ + stShadowCenter.xZ;
            stShadowCenter.xX = stShadowCenter.xX + p_stCenter->xX;
            if (GEO_lCullingSphereNoMMM(p_stVpt, &stShadowCenter, xHalf + xRadius, hSO->hGlobalMatrix, 0) != 0) {
                GLI_vSetDynShadowParam(0, p_stDir, p_st3dData->ucShadowRecLevel, xSize, p_st3dData->ucIsShadowClosed);
                for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
                    if (hChild->ulTypeOfLinkedObject != HIE_C_ulActor)
                        HIE_fn_vSendCharacterDynShadowToViewPort(p_stVpt, hChild, lDrawMask);
            }
        } else {
            GLI_vSetDynShadowParam(1, p_stDir, p_st3dData->ucShadowRecLevel, xSize, p_st3dData->ucIsShadowClosed);
            bDynShadowOn = 1;
        }
    }

    /* modules, avec lumières | EN: modules, with lights */
    if (bDrawn && hSO->lNumberOfElements > 0) {
        ubiU8 ucRLI0, ucRLI1, ucRLI2;
        MTH_tdxReal xRLIFactor;
        ACP_tdxBool bCanComputeLight;

        if (hSO->ulFlags & HIE_C_Flag_OutLineMode)
            GLI_vSetOutlineMode(1, hSO->ulOutlineColor, 0.5f);
        ucRLI0 = fn_ucGetNumberOfRLIFromCharacter(hSO, &ucRLI1, &ucRLI2, &xRLIFactor);
        HIE_vSetCharactereRLI(ucRLI0, ucRLI1, ucRLI2, xRLIFactor);
        fn_v3dDataUpdateLightCounter(hSO);
        bCanComputeLight = fn_b3dDataCanComputeLight(hSO);
        if (ucRLI0 != 0) {
            GLI_xSetViewportLightsOnOff(0);
        } else {
            if (hSO->ulFlags & HIE_C_Flag_NoViewportLights)
                GLI_xSetViewportLightsOnOff(0);
            hLight = HIE_fn_hGetSuperObjectLight(hSO);
            if (hLight != NULL)
                GLI_vAddLightToViewport(p_stVpt, hLight);
        }
        if (hSO->lIL_Status != 0) {
            GLI_xSetViewportLightsOnOff(hSO->lIL_Status == HIE_C_lILStatusNoLights ? 0 : 1);
            GLI_vAddInternalLightToViewport(p_stVpt, &hSO->stIL_AmbientColor, &hSO->stIL_ParallelDirection,
                                            &hSO->stIL_ParallelColor);
        } else if (ucRLI0 != 0) {
            GLI_xSetViewportLightsOnOff(1);
        }
        if (hSO->lIL_Status != HIE_C_lILStatusNoLights) {
            if (p_stSphere != NULL) {
                MAT_tdstTransformation *p_stGlobal = hSO->hGlobalMatrix;
                MTH3D_tdstVector stWorldCenter;
                ubiS32 lLight;

                xRadius = xRadius * MAT_fn_xGetMaxScale(p_stGlobal);
                MAT_fn_vApplyOnVertex(&stWorldCenter, p_stGlobal, p_stCenter);
                for (lLight = 0; lLight < GLI_g_lNbLightsInViewport; lLight++) {
                    if (GLI_bDoesLightAffectBV(GLI_g_a_p_stLightsInViewport[lLight], &stWorldCenter, xRadius))
                        GLI_vSetLightActivityForChar(lLight, 1);
                    else
                        GLI_vSetLightActivityForChar(lLight, 0);
                }
            } else {
                GLI_vResetTableOfActiveLightsForChar((ubiS8)(bCanComputeLight != 0));
            }
        }
        R3_PROF_BEGIN(DEFORMATIONS);
        fn_vComputeGeometricJobs(hSO);
        R3_PROF_END(DEFORMATIONS);
        if (fn_bIsInFix(hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? hSO->hLinkedObject : NULL))
            GLI_vSetSendingACharacter(2);
        else
            GLI_vSetSendingACharacter(1);
        R3_PROF_BEGIN(MODULES);
        for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
            if (hChild->ulTypeOfLinkedObject != HIE_C_ulActor)
                HIE_fn_vSendCharacterModulesToViewPort(p_stVpt, hChild, lDrawMask);
        R3_PROF_END(MODULES);
        GLI_vSetSendingACharacter(0);
        if (ucRLI0 != 0) {
            GLI_xSetViewportLightsOnOff(1);
        } else {
            if (hLight != NULL)
                GLI_vPopLightsInViewport(p_stVpt, 1);
            if (hSO->ulFlags & HIE_C_Flag_NoViewportLights)
                GLI_xSetViewportLightsOnOff(1);
        }
        HIE_vSetCharactereRLI(0, 0, 0, 0.0f);
        fn_vPutBackOldGeometricObjects();
        if (hSO->ulFlags & HIE_C_Flag_OutLineMode)
            GLI_vSetOutlineMode(0, hSO->ulOutlineColor, 0.5f);
    }

    /* rétablissements | EN: restorations */
    if (bDynShadowOn)
        GLI_vSetDynShadowState(0);
    if (ulCustomBits & HIE_C_ulCustomBitZFarOverride) {
        GEO_vSetZFar(xZFar);
        GEO_vSetZFarTransparencyZone(xZFarZone);
        hSO->ulFlags = ulSavedFlags;
        hSO->lDrawModeMask = lSavedDrawMask;
    }
    HIE_fn_bPopMatrix();
    HIE_fn_bPopOnCameraMatrixStack();
    if (bFatherPushed) {
        HIE_fn_bPopMatrix();
        HIE_fn_bPopOnCameraMatrixStack();
    }
    HIE_g_lFakeInstanceUnknown1 = 0;
    HIE_g_lFakeInstanceUnknown2 = -1;
}

/* ---- vague 4 ---- | EN: ---- wave 4 ---- */

/* Matrice d'une caméra GLI (GLI_tdstCamera_.stMatrix, +0x04 : src/gli/gli.h, qui ne s'inclut pas ici)
 * EN: Matrix of a GLI camera (GLI_tdstCamera_.stMatrix, +0x04: src/gli/gli.h, which is not included here) */
#define HIE_M_p_stGliCameraMatrix(p_stCam) ((MAT_tdstTransformation *)((ubiU8 *)(p_stCam) + 0x04))

/* 0x1cfdf0 : pile des matrices caméra réinitialisée avec la matrice de la caméra de la fenêtre
 * EN: camera matrix stack reset with the matrix of the window camera */
ACP_tdxBool HIE_fn_bInitCameraMatrixStack(GLD_tdstViewportAttributes *p_stVpt)
{
    ubiU32 ulIndex;

    HIE_g_ulCameraMatrixStackIndex = 0;
    R3_MemMove(&HIE_g_a_stCameraMatrixStack[0], HIE_M_p_stGliCameraMatrix(p_stVpt->p_vSpecificToXD->p_stCam),
               sizeof(MAT_tdstTransformation));
    ulIndex = HIE_g_ulCameraMatrixStackIndex + 1;
    HIE_g_ulCameraMatrixStackIndex = ulIndex;
    HIE_g_p_stCurrentInCamCoordsMatrix = &HIE_g_a_stCameraMatrixStack[ulIndex - 1];
    return 1;
}

/* 0x1d1960 : applique p_fnFunction au super-objet puis, récursivement, à ses descendants (ordre préfixe)
 * EN: apply p_fnFunction to the superobject then, recursively, to its descendants (preorder) */
void HIE_fn_vApplyFunctionOnHierarchy(HIE_tdstSuperObject *hSO, void (*p_fnFunction)(HIE_tdstSuperObject *))
{
    HIE_tdstSuperObject *hChild;

    p_fnFunction(hSO);
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
        HIE_fn_vApplyFunctionOnHierarchy(hChild, p_fnFunction);
}

/* ==== vague 6 ==== | EN: ==== wave 6 ==== */

#define HIE_C_ulTypesPickable 0x0000067Au   /* types d'objets liés rendus par la prise (supposé)
                                             * EN: linked object types returned by the hold (assumed) */
#define HIE_C_xElementSpheres 7

/* Normalise le vecteur sur place (composantes relues après sqrt, comme l'original)
 * EN: Normalize the vector in place (components reread after sqrt, like the original) */
static void HIE_fn_vNormalizeInPlace(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xInv = 1.0f / (MTH_tdxReal)sqrt((double)(p_stV->xZ * p_stV->xZ
                                                         + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY)));
    MTH_tdxReal xX = xInv * p_stV->xX, xY = xInv * p_stV->xY, xZ = xInv * p_stV->xZ;

    p_stV->xX = xX;
    p_stV->xY = xY;
    p_stV->xZ = xZ;
}

/* 0x1d1060 : premier objet touché par le segment (p_stStart, p_stVector) dans la hiérarchie hSO : objet (NULL si
 * son type n'est pas retenu), point touché, normale (repère monde ; pour une sphère, du centre vers le point) et
 * matériau de collision (si p_hMaterial n'est pas nul et que l'élément a un matériau). Renvoie 1 si un objet est
 * touché.
 * EN: first object touched by the segment (p_stStart, p_stVector) in the hierarchy hSO: object (NULL if
 * its type is not kept), touched point, normal (world frame; for a sphere, from the center to the point) and
 * collision material (if p_hMaterial is not null and the element has a material). Returns 1 if an object is
 * touched. */
ACP_tdxBool HIE_bIntersectSegmentWithFirstSuperObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                      HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPoint,
                                                      MTH3D_tdstVector *p_stNormal, HIE_tdstSuperObject **p_hSO,
                                                      GMT_tdstCollideMaterial **p_hMaterial)
{
    HIE_tdstPickInfo stPick;
    COL_tdstCollideObject *p_stObj;
    MTH3D_tdstVector stCenter, stLocalNormal;
    GMT_tdstGameMaterial *hGameMaterial;
    ubiS16 xNb = 0, xFound;

    HIE_fn_bLoadIdentity();
    xFound = fn_xIntersectSegmentWithRepositioningSuperObject(p_stStart, p_stVector, hSO, &stPick, &xNb);
    HIE_fn_bPopMatrix();
    if (!(xFound > 0))
        return 0;
    p_stObj = stPick.hCollideObject;
    *p_hSO = (stPick.hSuperObject->ulTypeOfLinkedObject & HIE_C_ulTypesPickable) ? stPick.hSuperObject : NULL;
    R3_CopyWord(&p_stPoint->xX, &stPick.stContact.xX);
    R3_CopyWord(&p_stPoint->xY, &stPick.stContact.xY);
    R3_CopyWord(&p_stPoint->xZ, &stPick.stContact.xZ);
    if (p_hSO != NULL && p_stObj->d_xListOfElementsTypes[stPick.xElement] == HIE_C_xElementSpheres) {
        COL_tdstElementSpheres *p_stSpheres = (COL_tdstElementSpheres *)p_stObj->d_stListOfElements[stPick.xElement];

        MAT_fn_vApplyOnVertex(
            &stCenter, (MAT_tdstTransformation *)(*p_hSO)->hGlobalMatrix,
            &p_stObj->d_stListOfPoints[p_stSpheres->d_stListOfSpheres[stPick.xFace].xCenterPoint]);
        {
            MTH_tdxReal xX = p_stPoint->xX - stCenter.xX;
            MTH_tdxReal xY = p_stPoint->xY - stCenter.xY;
            MTH_tdxReal xZ = p_stPoint->xZ - stCenter.xZ;

            p_stNormal->xX = xX;
            p_stNormal->xY = xY;
            p_stNormal->xZ = xZ;
        }
    } else {
        COL_vGetNormalOfGeometricObjectElement(p_stObj, stPick.xElement, stPick.xFace, &stLocalNormal);
        MAT_fn_vApplyOnVector(p_stNormal, (MAT_tdstTransformation *)(*p_hSO)->hGlobalMatrix, &stLocalNormal);
    }
    HIE_fn_vNormalizeInPlace(p_stNormal);
    if (p_hMaterial != NULL) {
        hGameMaterial = NULL;
        COL_vGetGameMaterialOfIndexedTriangles(p_stObj, stPick.xElement, &hGameMaterial);
        if (hGameMaterial != NULL)
            *p_hMaterial = GMT_fn_hGetCollideMaterial(hGameMaterial);
    }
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
void *GLI_g_a_p_stLightsInViewport[50];   /* données+0x18b2e8 */
ubiS32 GLI_g_lNbLightsInViewport;   /* données+0x18b2e0 */
ubiU8 GLI_g_ucSinusEffectState;   /* données+0x1de89d */
HIE_tdstSuperObject *HIE_g_a_hSavedSuperImposedObjects[HIE_C_lMaxSuperImposedObjects];   /* données+0x270968 */
HIE_tdstSuperObject *HIE_g_a_hSuperImposedObjects[HIE_C_lMaxSuperImposedObjects];   /* données+0x2709e8 */
MAT_tdstTransformation *HIE_g_a_p_stMatrixStack[HIE_C_lMatrixStackSize];   /* données+0x271b50 */
MAT_tdstTransformation HIE_g_a_stCameraMatrixStack[51];   /* données+0x270a88 */
ubiU8 HIE_g_a_ucSavedSuperImposedLevels[HIE_C_lMaxSuperImposedObjects];   /* données+0x271dd8 */
ubiU8 HIE_g_bDetectHit;   /* données+0x45a4 */
HIE_tdstSuperObject *HIE_g_hCurrentFakeInstance;   /* données+0x27095c */
void *HIE_g_hDetectCollideObject;   /* données+0x459c */
GEO_tdstGeometricObject *HIE_g_hDetectGeometricObject;   /* données+0x45a0 */
GEO_tdstGeometricObject *HIE_g_hMirrorGeometricObject;   /* données+0x27093c */
ubiS32 HIE_g_lNbMatrixInStack;   /* données+0x271b44 */
MAT_tdstTransformation *HIE_g_p_stCurrentInCamCoordsMatrix;   /* données+0x270a68 */
MAT_tdstTransformation *HIE_g_p_stCurrentMatrix;   /* données+0x271b48 */
void *HIE_g_p_stDetectBox;   /* données+0x45ac */
void *HIE_g_p_stDetectSphere;   /* données+0x45b0 */
MTH3D_tdstVector *HIE_g_p_stDetectTranslation;   /* données+0x45a8 */
MAT_tdstTransformation *HIE_g_p_stUpdateCurrentMatrix;   /* données+0x271dd0 */
MTH3D_tdstVector HIE_g_stDetectBoxMax;   /* données+0x271cc8 */
MTH3D_tdstVector HIE_g_stDetectBoxMin;   /* données+0x271cd4 */
MAT_tdstTransformation HIE_g_stDetectInvMatrix;   /* données+0x271c5c */
MTH3D_tdstVector HIE_g_stDetectLocalDirection;   /* données+0x271cb0 */
MTH3D_tdstVector HIE_g_stDetectLocalPoint;   /* données+0x271cbc */
ubiU8 HIE_g_ucDetectIsBox;   /* données+0x45a5 */
ubiU8 HIE_g_ucSuperImposedLevel;   /* données+0x271dd4 */
ubiU32 HIE_g_ulCameraMatrixStackIndex;   /* données+0x270a84 */
ubiU32 HIE_g_ulDetectType;   /* données+0x4598 */
ubiS16 HIE_g_wNbSavedSuperImposedObjects;   /* données+0x270960 */
MTH_tdxReal HIE_g_xMirrorLODThreshold;   /* données+0x270940 */
#endif /* R3_NATIVE */
