/*
 * channel_v7.c — canaux d'animation créés à la volée : nouveau super-objet fils du perso, placé au hasard autour
 * d'une position, avec un objet de la table d'objets.
 * EN: channel_v7.c — animation channels created on the fly: new superobject, child of the character, placed at
 * random
 * around a position, with an object of the object table.
 */
#include "ai_engine.h"

#define C_xOpaque 255.0f
#define C_xHalf 0.5f
#define C_xScaleEpsilon 9.999999747378752e-05f /* échelle différente de 1 au-delà de cet écart
                                                * EN: scale differs from 1 beyond this difference */

extern ubiU32 TFMT_g_ulRandomChannel;

HIE_tdstSuperObject *PLA_fn_hFindNextFreeSupObj(void);
MTH_tdxReal RND_fn_xGetRealRandomValue(ubiU32 ulChannel, MTH_tdxReal xMin, MTH_tdxReal xMax);
void MAT_fn_vSetScale(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stScale);

/* 0x1b8c70 — met dans le canal wChannel un nouveau super-objet portant l'objet wObject de la table d'objets
 * courante, à la position (xX + xWidth/2 + aléa, 0, xZ + aléa) (aléa dans ±xRandom), à l'échelle xScale ; le
 * canal précédent pointe sur ce canal comme canal actif suivant
 * EN: puts into channel wChannel a new superobject carrying object wObject of the current object table,
 * at position (xX + xWidth/2 + random, 0, xZ + random) (random in ±xRandom), at scale xScale; the
 * previous channel points to this channel as next active channel */
void fn_vImplementChannelUpdate(HIE_tdstSuperObject *hSO, ubiS16 wChannel, ubiS16 wObject, MTH_tdxReal xX,
                                MTH_tdxReal xZ, MTH_tdxReal xWidth, MTH_tdxReal xRandom, MTH_tdxReal xScale)
{
    tdst3dData *p_st3dData = M_hEngineObject(hSO)->h_3dData;
    tdstObjectsTableElement *d_stObjects = p_st3dData->h_CurrentObjectsTable->d_stObjectsTable;
    tdstAChannel *d_stChannels = p_st3dData->hArrayOfChannels;
    tdstAChannel *p_stChannel;
    tdstObjectsTableElement *p_stObject;
    HIE_tdstSuperObject *hNew = PLA_fn_hFindNextFreeSupObj();

    /* nouveau super-objet détaché puis ajouté en queue des fils du perso (macros LST2 en ligne)
     * EN: new superobject detached then appended to the tail of the character's children (inline LST2 macros) */
    if (hNew->hNextBrother != NULL)
        hNew->hNextBrother->hPrevBrother = hNew->hPrevBrother;
    if (hNew->hPrevBrother != NULL)
        hNew->hPrevBrother->hNextBrother = hNew->hNextBrother;
    if (hNew->hFather != NULL) {
        hNew->hFather->lNumberOfElements--;
        if (hNew->hFather->hFirstElement == hNew)
            hNew->hFather->hFirstElement = hNew->hNextBrother;
        if (hNew->hFather->hLastElement == hNew)
            hNew->hFather->hLastElement = hNew->hPrevBrother;
    }
    hNew->hPrevBrother = NULL;
    hNew->hFather = NULL;
    hNew->hNextBrother = NULL;
    hNew->hPrevBrother = hSO->hLastElement;
    hNew->hFather = hSO;
    if (hSO->hFirstElement == NULL)
        hSO->hFirstElement = hNew;
    else
        hSO->hLastElement->hNextBrother = hNew;
    hSO->hLastElement = hNew;
    p_stChannel = &d_stChannels[wChannel];
    hSO->lNumberOfElements++;

    p_stChannel->bControlled = 1;
    MAT_fn_vSetIdentity((MAT_tdstTransformation *)hNew->hLocalMatrix);
    p_stChannel->hSuperObject = hNew;
    p_stObject = &d_stObjects[wObject];
    hNew->ulTypeOfLinkedObject = p_stObject->h_Target != NULL ? HIE_C_ulPhysicalObject : HIE_C_ulTypeUnknown;
    hNew->hLinkedObject = p_stObject->h_Target;
    hNew->fTransparenceLevel = C_xOpaque;
    if (wChannel != 0)
        d_stChannels[wChannel - 1].hNextActiveChannel = p_stChannel;

    if (hNew != NULL) {
        MAT_tdstTransformation *p_stMatrix = (MAT_tdstTransformation *)hNew->hLocalMatrix;
        MTH3D_tdstVector stPosition;
        MTH_tdxReal xDelta;

        stPosition.xX = R3_FMA(C_xHalf, xWidth, xX + RND_fn_xGetRealRandomValue(TFMT_g_ulRandomChannel, -xRandom,
                                                                                  xRandom));
        stPosition.xY = 0.0f;
        stPosition.xZ = xZ + RND_fn_xGetRealRandomValue(TFMT_g_ulRandomChannel, -xRandom, xRandom);
        /* translation posée en ligne (MAT_fn_vSetTranslation) | EN: translation set inline (MAT_fn_vSetTranslation) */
        if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
            p_stMatrix->eType = MAT_C_ucTranslation;
        R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xX, &stPosition.xX);
        R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xY, &stPosition.xY);
        R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xZ, &stPosition.xZ);
        p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
        xDelta = xScale - 1.0f;
        if (__builtin_fabsf(xDelta) > C_xScaleEpsilon) {
            MTH3D_tdstVector stScale;

            stScale.xX = xScale;
            stScale.xY = xScale;
            stScale.xZ = xScale;
            MAT_fn_vSetScale(p_stMatrix, &stScale);
        }
    }
}
