/*
 * anim_deform.c — travaux géométriques d'un personnage animé (fn_vComputeGeometricJobs, appelée après le calcul de
 * ses matrices) : morphing des canaux, et déformation par os (« skinning ») des objets géométriques qui ont un
 * ensemble de déformation, sur une copie de l'objet physique (A3D_g_a_stPlayanimTempGeo) remise en place par
 * fn_vPutBackOldGeometricObjects (anim.c). Types : anim_geo.h ; globales : src/ai_engine/globals.tsv.
 *
 * EN: anim_deform.c — geometric jobs of an animated character (fn_vComputeGeometricJobs, called after computing
 * its matrices): morphing of the channels, and bone deformation ("skinning") of the geometric objects that have
 * a deformation set, on a copy of the physical object (A3D_g_a_stPlayanimTempGeo) put back in place by
 * fn_vPutBackOldGeometricObjects (anim.c). Types: anim_geo.h; globals: src/ai_engine/globals.tsv.
 */
#include "ai_engine.h"
#include "anim_geo.h"
#include "../platform/r3_port.h"

#define A3D_C_xNoDistance 3.4028220466166163e+38f    /* 0x7f7ffff8 : distance de départ du plus proche
                                                      * EN: starting distance of the nearest one */
#define A3D_C_xWeightScale 1.5259021893143654e-05f   /* 0x37800080 : 1 / 65 535 */
#define A3D_C_ulMaxPointsPerObject 5000               /* points marqués par fn_vComputeDeformation
                                                       * EN: points marked by fn_vComputeDeformation */
#define A3D_C_ulFlagComputeNormals 0x00200000u        /* bit de HIE_tdstSuperObject.ulFlags : normales recalculées
                                                         avec les points (supposé)
                                                         EN: bit of HIE_tdstSuperObject.ulFlags: normals recomputed
                                                         with the points (assumed) */
#define A3D_C_xNoMorphTask (-1)

extern HIE_tdstSuperObject *A3D_g_hGeometricJobsSuperObject;
extern ubiU32 A3D_g_ulGeometricJobsNbChannels;
extern tdst3dData *GAM_g_p_stCurrent3dData;

HIE_tdstSuperObject *CAM_fn_hGetActiveCamera(ubiS32 lViewport);
ACP_tdxBool MOR_fn_bIsCharacterMorphed(HIE_tdstSuperObject *hCharacter);
ubiS32 MOR_fn_xGetMorphTaskIndex(HIE_tdstSuperObject *hCharacter, ubiS16 xChannel);
void MOR_fn_vDoMorph(ubiS16 xTask);
void *MOR_fn_hGetMorphedObject(ubiS16 xTask);
void GLI_vApplyChangesToObjectVertices(GEO_tdstGeometricObject *p_stObj, ubiU8 ucFlags);
void fn_vComputeMovedPointsObjectNormals(GEO_tdstGeometricObject *p_stObj, char *a_cMoved);

/* Super-objet qui porte le canal (celui du zoom s'il y en a un)
 * EN: Superobject carrying the channel (that of the zoom if there is one) */
static HIE_tdstSuperObject *A3D_fn_hChannelSuperObject(ubiU32 ulChannel)
{
    tdstAChannel *p_stChannel = &GAM_g_p_stCurrent3dData->hArrayOfChannels[(ubiU16)ulChannel];

    if (p_stChannel->hZoomSuperObject != NULL)
        return p_stChannel->hZoomSuperObject;
    return p_stChannel->hSuperObject;
}

/* Place les os : pour chaque os lié à un canal (liens triés par os), position animée dans le repère de l'objet
 * EN: Places the bones: for each bone linked to a channel (links sorted by bone), animated position in the object
 * frame */
static void A3D_fn_vComputeBones(ubiU32 ulChannel, tdstPLA_Deformation *p_stDeformation,
                                 GEO_tdstElementDeformationSetInfo *p_stSet)
{
    MAT_tdstTransformation stInvChannel;
    MAT_tdstTransformation stRest;
    tdstA3dDeformationBone *p_stBone = A3D_g_a_stDeformationBones;
    ubiU32 ulLink = 0;
    ubiU32 ulBone;

    MAT_fn_vFastInvert(&stInvChannel, (MAT_tdstTransformation *)A3D_fn_hChannelSuperObject(ulChannel)->hGlobalMatrix);
    for (ulBone = 0; ulBone < p_stSet->ucNbBones; ulBone++, p_stBone++) {
        tdstPLA_DeformationElement *p_stLink;
        GEO_tdstDeformationBone *p_stRest;

        MAT_fn_vSetIdentity(&p_stBone->stMatrix);
        if (p_stDeformation->p_stFirst[p_stDeformation->ulNumber - 1].uwBone < ulBone) {
            p_stBone->bValid = 0;             /* au-delà du dernier os lié | EN: beyond the last linked bone */
            continue;
        }
        p_stLink = &p_stDeformation->p_stFirst[ulLink];
        if (ulBone != p_stLink->uwBone) {
            p_stBone->bValid = 0;
            continue;
        }
        MAT_fn_vCompose(&p_stBone->stChannelMatrix, &stInvChannel,
                        (MAT_tdstTransformation *)A3D_fn_hChannelSuperObject(p_stLink->uwLinkedChannel)->hGlobalMatrix);
        p_stRest = &p_stSet->d_stBones[ulBone];
        if (p_stRest->uwInvert != 0)
            MAT_fn_vFastInvert(&p_stBone->stInvChannelMatrix, &p_stBone->stChannelMatrix);
        p_stRest = &p_stSet->d_stBones[ulBone];
        MAT_fn_vInitTransformation(&stRest, &p_stRest->stMatrix, &p_stRest->stTranslation);
        MAT_fn_vCompose(&p_stBone->stMatrix, &p_stBone->stChannelMatrix, &stRest);
        ulLink++;
        p_stBone->bValid = 1;
    }
}

/* Point déplacé par plusieurs os : moyenne des positions données par chaque os placé, pondérée par les poids (le
 * reste du poids garde la position d'origine)
 * EN: Point moved by several bones: average of the positions given by each placed bone, weighted by the weights (the
 * rest of the weight keeps the original position) */
static void A3D_fn_vBlendPoint(GEO_tdstDeformationPoint *p_stPoint, MTH3D_tdstVector *p_stVertex)
{
    MTH3D_tdstVector stMoved;
    MTH3D_tdstVector stSum;
    ubiU32 ulRest = GEO_C_uwFullWeight;
    MTH_tdxReal xWeight;
    ubiU32 ulWeight;
    MTH_tdxReal xX, xY, xZ;

    stSum.xX = 0.0f;
    stSum.xY = 0.0f;
    stSum.xZ = 0.0f;
    for (ulWeight = 0; ulWeight < p_stPoint->ucNbWeights; ulWeight++) {
        GEO_tdstDeformationWeight *p_stWeight = &p_stPoint->d_stWeights[ulWeight];
        tdstA3dDeformationBone *p_stBone = &A3D_g_a_stDeformationBones[p_stWeight->ucBone - 1];

        if (p_stBone->bValid == 0)
            continue;
        ulRest -= p_stWeight->uwWeight;
        MAT_fn_vApplyOnVertex(&stMoved, &p_stBone->stMatrix, p_stVertex);
        xWeight = A3D_C_xWeightScale * (MTH_tdxReal)p_stWeight->uwWeight;
        stSum.xX = R3_FMA(xWeight, stMoved.xX, stSum.xX);
        stSum.xY = R3_FMA(xWeight, stMoved.xY, stSum.xY);
        stSum.xZ = R3_FMA(xWeight, stMoved.xZ, stSum.xZ);
    }
    xWeight = A3D_C_xWeightScale * (MTH_tdxReal)(ubiS32)ulRest;
    xX = p_stVertex->xX;
    xY = p_stVertex->xY;
    xZ = p_stVertex->xZ;
    p_stVertex->xX = R3_FMA(xWeight, xX, stSum.xX);
    p_stVertex->xY = R3_FMA(xWeight, xY, stSum.xY);
    p_stVertex->xZ = R3_FMA(xWeight, xZ, stSum.xZ);
}

/* 0x18eeb0 — déforme les points de l'objet p_stGeo (copie remplaçante) par les os de l'ensemble p_stSet, placés
 * d'après les liens de déformation du canal ; puis les normales des points déplacés si bNormals
 * EN: deforms the points of object p_stGeo (replacement copy) by the bones of set p_stSet, placed
 * according to the deformation links of the channel; then the normals of the moved points if bNormals */
void fn_vComputeDeformation(GEO_tdstGeometricObject *p_stGeo, ubiU32 ulNbPoints, ubiU32 ulChannel,
                            tdstPLA_Deformation *p_stDeformation, GEO_tdstElementDeformationSetInfo *p_stSet,
                            int bNormals)
{
    char a_cMoved[A3D_C_ulMaxPointsPerObject];  /* sic : taille fixe, xNbPoints n'est pas borné
                                                 * EN: sic: fixed size, xNbPoints is not bounded */
    ubiU32 ulPoint;

    memset(a_cMoved, 0, p_stGeo->xNbPoints);
    R3_PROF_BEGIN(SKINNING);
    A3D_fn_vComputeBones(ulChannel, p_stDeformation, p_stSet);
    for (ulPoint = 0; ulPoint < (ubiU32)(ubiS32)p_stSet->xNbPoints; ulPoint++) {
        GEO_tdstDeformationPoint *p_stPoint = &p_stSet->d_stPoints[ulPoint];
        MTH3D_tdstVector *p_stVertex;

        if (!((ubiU32)(ubiS32)p_stPoint->xPoint < ulNbPoints))
            break;
        a_cMoved[p_stPoint->xPoint] = 1;
        p_stVertex = &p_stGeo->d_stListOfPoints[p_stPoint->xPoint];
        if (p_stPoint->ucNbWeights == 1 && p_stPoint->d_stWeights[0].uwWeight == GEO_C_uwFullWeight) {
            /* un seul os, de poids plein | EN: a single bone, with full weight */
            tdstA3dDeformationBone *p_stBone = &A3D_g_a_stDeformationBones[p_stPoint->d_stWeights[0].ucBone - 1];

            if (p_stBone->bValid != 0)
                MAT_fn_vApplyOnVertex(p_stVertex, &p_stBone->stMatrix, p_stVertex);
        } else {
            A3D_fn_vBlendPoint(p_stPoint, p_stVertex);
        }
    }
    R3_PROF_END(SKINNING);
    if (bNormals != 0) {
        R3_PROF_BEGIN(NORMALES);
        fn_vComputeMovedPointsObjectNormals(p_stGeo, a_cMoved);
        R3_PROF_END(NORMALES);
    }
}

/* Le personnage est-il plus près d'une caméra active que sa distance de déformation (xDistNoDEnv) ?
 * EN: Is the character closer to an active camera than its deformation distance (xDistNoDEnv)? */
static ACP_tdxBool A3D_fn_bNearACamera(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = M_hEngineObject(hSO)->h_3dData;
    MTH_tdxReal xMin = A3D_C_xNoDistance;
    ubiU32 ulViewport;

    for (ulViewport = 0; (ubiU8)ulViewport < GAM_g_stEngineStructure.ucNumberOfPlayers; ulViewport++) {
        HIE_tdstSuperObject *hCamera = CAM_fn_hGetActiveCamera((ubiU8)ulViewport);
        MAT_tdstTransformation *p_stMine = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
        MAT_tdstTransformation *p_stCamera = (MAT_tdstTransformation *)hCamera->hGlobalMatrix;
        MTH_tdxReal xDx = p_stMine->stTransformMatrix.stCol_3.xX - p_stCamera->stTransformMatrix.stCol_3.xX;
        MTH_tdxReal xDy = p_stMine->stTransformMatrix.stCol_3.xY - p_stCamera->stTransformMatrix.stCol_3.xY;
        MTH_tdxReal xDz = p_stMine->stTransformMatrix.stCol_3.xZ - p_stCamera->stTransformMatrix.stCol_3.xZ;
        MTH_tdxReal xDist = (MTH_tdxReal)sqrt((double)(xDz * xDz + (xDx * xDx + xDy * xDy)));

        xMin = xDist - xMin >= 0.0f ? xMin : xDist;   /* fsel : un écart NaN retient xDist
                                                       * EN: fsel: a NaN difference keeps xDist */
    }
    return xMin < h3dData->xDistNoDEnv;
}

/* Objet déjà remplacé pour ce personnage et ce super-objet de canal : son indice, sinon le nombre d'objets
 * remplacés
 * EN: Object already replaced for this character and this channel superobject: its index, otherwise the number of
 * replaced objects */
static ubiU32 A3D_fn_ulFindTempGeo(HIE_tdstSuperObject *hSO, tdstPlayanimPhysicalObject **p_hSlot)
{
    ubiU32 ulNb = A3D_g_ulNbPlayanimTempGeo;
    tdstPlayanimTempGeo *p_stTemp = A3D_g_a_stPlayanimTempGeo;
    ubiU32 i;

    for (i = 0; i < ulNb; i++, p_stTemp++) {
        if (p_stTemp->hSuperObject == hSO && p_stTemp->p_hDestination == p_hSlot)
            break;
    }
    return i;
}

/* Remplace l'objet physique du super-objet du canal par une copie dont les points sont pris dans
 * A3D_g_a_stPlayanimTempPoints, puis la déforme ; rend l'objet géométrique de la copie
 * EN: Replaces the physical object of the channel superobject by a copy whose points are taken from
 * A3D_g_a_stPlayanimTempPoints, then deforms it; returns the geometric object of the copy */
static GEO_tdstGeometricObject *A3D_fn_p_stDeformCopy(HIE_tdstSuperObject *hSO, tdstPlayanimPhysicalObject **p_hSlot,
                                                     ubiS16 xNbPoints, ubiU32 ulChannel,
                                                     tdstPLA_Deformation *p_stDeformation,
                                                     GEO_tdstElementDeformationSetInfo *p_stSet, ubiU32 bNormals)
{
    tdstPlayanimTempGeo *p_stTemp = &A3D_g_a_stPlayanimTempGeo[A3D_g_ulNbPlayanimTempGeo++];
    GEO_tdstGeometricObject *p_stGeo = &p_stTemp->a2_stGeo[0];
    ubiS32 lSize;
    ubiU32 ulFirst;

    p_stTemp->p_hDestination = p_hSlot;
    p_stTemp->hOriginal = *p_hSlot;
    p_stTemp->hSuperObject = hSO;
    R3_MemMove(&p_stTemp->stPO, *p_hSlot, sizeof(tdstPlayanimPhysicalObject));
    p_stTemp->stPO.hVisualSet = &p_stTemp->stVisualSet;
    R3_MemMove(&p_stTemp->stVisualSet, (*p_hSlot)->hVisualSet, sizeof(tdstPlayanimVisualSet));
    p_stTemp->stVisualSet.xNbLodDefinitions = 1;
    p_stTemp->a2_hLod[0] = &p_stTemp->a2_stGeo[0];
    p_stTemp->a2_hLod[1] = &p_stTemp->a2_stGeo[1];
    p_stTemp->stVisualSet.d_p_stLodDefinitions = p_stTemp->a2_hLod;
    R3_MemMove(p_stGeo, M_hPlayanimGeoOfPO(*p_hSlot), sizeof(GEO_tdstGeometricObject));
    *p_hSlot = &p_stTemp->stPO;
    ulFirst = A3D_g_ulPlayanimTempGeo2;
    A3D_g_ulPlayanimTempGeo2 = ulFirst + xNbPoints;
    p_stGeo->d_stListOfPoints = &A3D_g_a_stPlayanimTempPoints[ulFirst];
    if ((ubiU8)bNormals != 0) {
        ulFirst = A3D_g_ulPlayanimTempGeo2;
        A3D_g_ulPlayanimTempGeo2 = ulFirst + xNbPoints;
        p_stGeo->d_stListOfPointsNormals = &A3D_g_a_stPlayanimTempPoints[ulFirst];
    }
    /* points (et normales) d'origine ; memcpy de CodeWarrior développé en ligne, qui ne copie directement que
     * 1, 2, 4 ou 8 octets : jamais ici (multiple de 12)
     * EN: original points (and normals); CodeWarrior memcpy expanded inline, which copies directly only
     * 1, 2, 4 or 8 bytes: never here (multiple of 12) */
    lSize = (ubiS32)xNbPoints * (ubiS32)sizeof(MTH3D_tdstVector);
    R3_MemMove(p_stGeo->d_stListOfPoints, M_hPlayanimGeoOfPO(p_stTemp->hOriginal)->d_stListOfPoints, lSize);
    if ((ubiU8)bNormals != 0)
        R3_MemMove(p_stGeo->d_stListOfPointsNormals, M_hPlayanimGeoOfPO(p_stTemp->hOriginal)->d_stListOfPointsNormals,
                   lSize);
    fn_vComputeDeformation(p_stGeo, (ubiU32)(ubiS32)xNbPoints, (ubiU16)ulChannel, p_stDeformation, p_stSet,
                           (ubiU8)bNormals);
    return p_stGeo;
}

/* 0x18e930 — travaux géométriques du personnage hSO (morphing, déformations), si l'un de ses canaux est en
 * morphing ou s'il a des déformations et qu'il est près d'une caméra
 * EN: geometric jobs of character hSO (morphing, deformations), if one of its channels is morphing
 * or if it has deformations and is near a camera */
void fn_vComputeGeometricJobs(HIE_tdstSuperObject *hSO)
{
    ubiU32 bNormals = (hSO->ulFlags & A3D_C_ulFlagComputeNormals) != 0;
    ACP_tdxBool bNear = 0;
    tdst3dData *h3dData;
    ubiU32 ulChannel = 0;

    A3D_g_hGeometricJobsSuperObject = hSO;
    h3dData = M_hEngineObject(hSO)->h_3dData;
    GAM_g_p_stCurrent3dData = h3dData;
    A3D_g_ulGeometricJobsNbChannels = h3dData->ulNumberOfChannels;
    if (h3dData->a2_stDeformation[0] != NULL)
        bNear = A3D_fn_bNearACamera(hSO);
    if (MOR_fn_bIsCharacterMorphed(hSO) == 0 && bNear == 0)
        return;
    for (; (ubiU16)ulChannel < A3D_g_ulGeometricJobsNbChannels; ulChannel++) {
        tdstAChannel *p_stChannel = &GAM_g_p_stCurrent3dData->hArrayOfChannels[(ubiU16)ulChannel];
        HIE_tdstSuperObject *hChannelSO;
        GEO_tdstGeometricObject *p_stGeo = NULL;
        GEO_tdstGeometricObject *p_stSrcGeo;
        GEO_tdstElementDeformationSetInfo *p_stSet;
        tdstPlayanimPhysicalObject **p_hSlot;
        tdstPLA_Deformation stDeformation;
        ubiS16 xTask;
        ubiS16 xNbPoints;
        ubiS16 xNbElements;
        ubiS16 xElement;
        ubiU32 ulTemp;

        hChannelSO = p_stChannel->hZoomSuperObject;
        if (hChannelSO == NULL) {
            hChannelSO = p_stChannel->hSuperObject;
            if (hChannelSO == NULL)
                continue;
        }
        /* morphing : l'objet physique du canal devient l'objet morphé
         * EN: morphing: the physical object of the channel becomes the morphed object */
        xTask = (ubiS16)MOR_fn_xGetMorphTaskIndex(hSO, (ubiS16)ulChannel);
        if (xTask != A3D_C_xNoMorphTask) {
            tdstPlayanimPhysicalObject *hMorphed;

            R3_PROF_BEGIN(MORPHING);
            MOR_fn_vDoMorph(xTask);
            R3_PROF_END(MORPHING);
            hMorphed = (tdstPlayanimPhysicalObject *)MOR_fn_hGetMorphedObject(xTask);
            hChannelSO->ulTypeOfLinkedObject = hMorphed != NULL ? HIE_C_ulPhysicalObject : HIE_C_ulTypeUnknown;
            hChannelSO->hLinkedObject = hMorphed;
            p_stGeo = M_hPlayanimGeoOfPO(hMorphed);   /* sic : lu même si hMorphed est nul (type 1 posé juste
                                                         avant) ; il fallait sans doute passer au canal suivant
                                                         EN: sic: read even if hMorphed is null (type 1 set just
                                                         before); it should probably have moved on to the next
                                                         channel */
        }
        if (hChannelSO->ulTypeOfLinkedObject != HIE_C_ulPhysicalObject)
            continue;
        p_hSlot = (tdstPlayanimPhysicalObject **)&hChannelSO->hLinkedObject;
        ulTemp = A3D_fn_ulFindTempGeo(hSO, p_hSlot);
        if (ulTemp < A3D_g_ulNbPlayanimTempGeo) {
            /* déjà remplacé à cette trame | EN: already replaced on this frame */
            *p_hSlot = &A3D_g_a_stPlayanimTempGeo[ulTemp].stPO;
            R3_PROF_BEGIN(SOMMETS);
            GLI_vApplyChangesToObjectVertices(&A3D_g_a_stPlayanimTempGeo[ulTemp].a2_stGeo[0], (ubiU8)bNormals);
            R3_PROF_END(SOMMETS);
            continue;
        }
        /* ensemble de déformation de l'objet géométrique | EN: deformation set of the geometric object */
        p_stSrcGeo = M_hPlayanimGeoOfPO(*p_hSlot);
        xNbPoints = p_stSrcGeo->xNbPoints;
        xNbElements = p_stSrcGeo->xNbElements;
        p_stSet = NULL;
        for (xElement = 0; xElement < xNbElements; xElement++) {
            if (p_stSrcGeo->d_xListOfElementsTypes[xElement] == GEO_C_xElementDeformationSet) {
                p_stSet = (GEO_tdstElementDeformationSetInfo *)p_stSrcGeo->d_stListOfElements[xElement];
                break;
            }
        }
        if (p_stSet != NULL) {
            fn_vGetDeformationInfoForChannel((ubiU16)ulChannel, &stDeformation);
            if (stDeformation.ulNumber != 0)
                p_stGeo = A3D_fn_p_stDeformCopy(hSO, p_hSlot, xNbPoints, ulChannel, &stDeformation, p_stSet, bNormals);
        }
        if (p_stGeo != NULL) {
            R3_PROF_BEGIN(SOMMETS);
            GLI_vApplyChangesToObjectVertices(p_stGeo, (ubiU8)bNormals);
            R3_PROF_END(SOMMETS);
        }
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
HIE_tdstSuperObject *A3D_g_hGeometricJobsSuperObject;   /* données+0x454c */
ubiU32 A3D_g_ulGeometricJobsNbChannels;   /* données+0x4548 */
tdst3dData *GAM_g_p_stCurrent3dData;   /* données+0x22a1c8 */
#endif /* R3_NATIVE */
