/*
 * sct.c — module SCT : envoi des secteurs au viewport, portails, miroirs, changement de secteur.
 * Globales : src/sct/globals.tsv (GLI_g_ucDynShadowState : src/gli/globals.tsv).
 * EN: sct.c — SCT module: sending sectors to the viewport, portals, mirrors, sector change.
 * Globals: src/sct/globals.tsv (GLI_g_ucDynShadowState: src/gli/globals.tsv).
 */
#include "sct.h"
#include "../platform/r3_port.h"

extern ubiU8 GLI_g_ucDynShadowState;
extern ubiU8 SCT_g_bOnlySpecialCharacters;
extern ubiS32 SCT_g_bInitMaterialForGoThrough;
extern ubiU8 SCT_g_ucErrorModuleId;

/* Écart (somme des valeurs absolues) en dessous duquel deux boîtes sont confondues
 * EN: Difference (sum of absolute values) below which two boxes are considered identical */
#define SCT_C_xSameBoxEpsilon 0.01f
/* Nombre maximal de miroirs | EN: Maximum number of mirrors */
#define SCT_C_wMaxMirrors 6
/* Identifiant de module d'erreur pas encore attribué | EN: Error module identifier not yet assigned */
#define SCT_C_ucNoErrorModule 255

/* Valeur absolue par effacement du bit de signe (l'original passe par la mémoire)
 * EN: Absolute value by clearing the sign bit (the original goes through memory) */
static MTH_tdxReal SCT_fn_xAbs(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

/* lIfNegative si x < 0, sinon -lIfNegative (NaN : -lIfNegative)
 * EN: lIfNegative if x < 0, otherwise -lIfNegative (NaN: -lIfNegative) */
static ubiS32 SCT_fn_lSign(MTH_tdxReal x, ubiS32 lIfNegative)
{
    return x < 0.0f ? lIfNegative : -lIfNegative;
}

/* COL_fn_pGetMinPointOfParallelBox (0x967d0, réduite à « blr » et absente de l'index : écrite ici)
 * EN: COL_fn_pGetMinPointOfParallelBox (0x967d0, reduced to "blr" and absent from the index: written here) */
static MTH3D_tdstVector *SCT_fn_pGetMinPointOfParallelBox(COL_tdstParallelBox *p_stBox)
{
    return (MTH3D_tdstVector *)p_stBox;
}

/* Point dans les bornes d'un secteur (bornes copiées comme l'original, comparaisons fcmpo : NaN = dedans)
 * EN: Point within the bounds of a sector (bounds copied like the original, fcmpo comparisons: NaN = inside) */
static ACP_tdxBool SCT_fn_bIsInSectorBox(MTH3D_tdstVector *p_stPoint, SECT_tdstSector *p_stSector)
{
    MTH_tdxReal a_xBox[6];

    R3_CopyWord(&a_xBox[0], &p_stSector->stMinPoint.xX);
    R3_CopyWord(&a_xBox[1], &p_stSector->stMinPoint.xY);
    R3_CopyWord(&a_xBox[2], &p_stSector->stMinPoint.xZ);
    R3_CopyWord(&a_xBox[3], &p_stSector->stMaxPoint.xX);
    R3_CopyWord(&a_xBox[4], &p_stSector->stMaxPoint.xY);
    R3_CopyWord(&a_xBox[5], &p_stSector->stMaxPoint.xZ);
    if (p_stPoint->xX < a_xBox[0] || p_stPoint->xX > a_xBox[3])
        return 0;
    if (p_stPoint->xY < a_xBox[1] || p_stPoint->xY > a_xBox[4])
        return 0;
    if (p_stPoint->xZ < a_xBox[2] || p_stPoint->xZ > a_xBox[5])
        return 0;
    return 1;
}

/* 0x166050 : envoie au viewport la partie dynamique d'un secteur (lumières statiques, brouillard, personnages
 * et leurs ombres)
 * EN: sends to the viewport the dynamic part of a sector (static lights, fog, characters and their shadows) */
void SCT_fn_vSendSectorToViewportDynamic(MTH3D_tdstVector *p_stCameraPos, GLD_tdstViewportAttributes *p_stVpt,
                                         HIE_tdstSuperObject *hSector, ubiS32 lDrawMask, ubiS32 lParam)
{
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSector);
    SECT_tdstStaticLightNode *p_stLightNode;
    SECT_tdstListOfSOCharacters *p_stCharNode;
    ubiU32 ulNbLights = 0;
    ubiS32 lNbAdded;
    ubiU8 ucLighted;

    (void)p_stCameraPos;
    if (fn_bIsTransitionInProgress() && hSector->xTransition == 0)
        return;
    if (lParam == 0 && SCT_g_bOnlySpecialCharacters == 0)
        return;
    GLI_vResetTableOfActiveLightsForChar(1);
    SECT_fn_vSendFogToViewport(p_stVpt, hSector);
    if ((lDrawMask & SCT_C_DrawMask_Lighted) && (hSector->lDrawModeMask & SCT_C_DrawMask_Lighted)) {
        lNbAdded = 0;
        for (p_stLightNode = SECT_M_Sector(hSector)->stListOfStaticLights.hFirstElement; p_stLightNode != NULL;
             p_stLightNode = p_stLightNode->hNextBrother) {
            GLI_tdstLight *p_stLight = p_stLightNode->hLight;

            ucLighted = GLI_ucGetObjectLighted(p_stLight);
            if (ucLighted & SCT_C_ucLightLightsObjects) {
                GLI_vAddLightToViewport(p_stVpt, p_stLight);
                lNbAdded++;
            }
            /* (ucLighted & SCT_C_ucLightIsCartoon) : GLI_vAddCartoonLight(p_stLight), fonction vide (0x1f84e0)
             * EN: (ucLighted & SCT_C_ucLightIsCartoon): GLI_vAddCartoonLight(p_stLight), empty function (0x1f84e0) */
        }
        ulNbLights = lNbAdded;
    }
    GEO_vSetZFar(fn_xGetSectorZFar(hSector));
    GEO_vSetZFarTransparencyZone(0.0f);
    for (p_stCharNode = p_stSector->stListOfCharacters.hFirstElement; p_stCharNode != NULL;
         p_stCharNode = p_stCharNode->hNextBrother) {
        HIE_tdstSuperObject *hChar = p_stCharNode->hPointerOfCharacter;
        ubiS32 lCharMask = hChar->lDrawModeMask;
        ubiU32 ulCustomBits = fn_ulStandardGameGetCustomBitsSO(hChar);

        GEO_xReinitZFarTransparencyLevel();
        if ((SCT_g_bOnlySpecialCharacters == 0 || (ulCustomBits & SCT_C_CustomBit_AlwaysDisplay))
            && (lCharMask & SCT_C_DrawMask_Visible)) {
            ubiU8 ucShadowState = GLI_g_ucDynShadowState;

            R3_PROF_BEGIN(PERSONNAGES);
            HIE_fn_vSendCharacterToViewport(p_stVpt, hChar, lCharMask & lDrawMask, lParam);
            R3_PROF_END(PERSONNAGES);
            GLI_g_ucDynShadowState = ucShadowState;
            R3_PROF_BEGIN(OMBRES_SIMPLES);
            SHW_fn_vDrawShadow(p_stVpt, hChar, hSector, lDrawMask);
            R3_PROF_END(OMBRES_SIMPLES);
        }
    }
    if ((ubiS16)ulNbLights != 0)
        GLI_vPopLightsInViewport(p_stVpt, (ubiU32)(ubiS32)(ubiS16)ulNbLights);
}

/* 0x166270 : envoie au viewport la partie statique d'un secteur ; renvoie le résultat du test de visibilité
 * de sa boîte (boîte visuelle, ou bornes du secteur quand elles diffèrent)
 * EN: sends to the viewport the static part of a sector; returns the result of the visibility test of its box
 * (visual box, or bounds of the sector when they differ) */
ubiS32 SCT_fn_lSendSectorToViewportStatic(MTH3D_tdstVector *p_stCameraPos, GLD_tdstViewportAttributes *p_stVpt,
                                          HIE_tdstSuperObject *hSector, ubiS32 lDrawMask)
{
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSector);
    COL_tdstParallelBox *p_stBox;
    MTH3D_tdstVector *p_stMin, *p_stMax, *p_stBoxMin, *p_stBoxMax;
    MTH3D_tdstVector stDMin, stDMax;
    ubiS32 lCulling, lMinSigns, lMaxSigns;

    (void)p_stCameraPos;
    SECT_fn_vSendFogToViewport(p_stVpt, hSector);
    p_stBox = (COL_tdstParallelBox *)hSector->hVisualBoundingVolume;
    p_stMin = SECT_fn_p_stGetMinPointInBorder(p_stSector);
    p_stMax = SECT_fn_p_stGetMaxPointInBorder(p_stSector);
    if (p_stBox == NULL)
        return GEO_lCullingBox(p_stVpt, p_stMin, p_stMax, 0);

    p_stBoxMin = SCT_fn_pGetMinPointOfParallelBox(p_stBox);
    p_stBoxMax = COL_fn_pGetMaxPointOfParallelBox(p_stBox);
    lCulling = GEO_lCullingBox(p_stVpt, p_stBoxMin, p_stBoxMax, 0);
    stDMin.xX = p_stMin->xX - p_stBoxMin->xX;
    stDMin.xY = p_stMin->xY - p_stBoxMin->xY;
    stDMin.xZ = p_stMin->xZ - p_stBoxMin->xZ;
    stDMax.xX = p_stMax->xX - p_stBoxMax->xX;
    stDMax.xY = p_stMax->xY - p_stBoxMax->xY;
    stDMax.xZ = p_stMax->xZ - p_stBoxMax->xZ;

    /* boîte visuelle et bornes confondues : le test de la boîte suffit
     * EN: visual box and bounds identical: the box test is enough */
    if (SCT_fn_xAbs(SCT_fn_xAbs(stDMin.xZ) + (SCT_fn_xAbs(stDMin.xX) + SCT_fn_xAbs(stDMin.xY))) < SCT_C_xSameBoxEpsilon
        && SCT_fn_xAbs(SCT_fn_xAbs(stDMax.xZ) + (SCT_fn_xAbs(stDMax.xX) + SCT_fn_xAbs(stDMax.xY)))
               < SCT_C_xSameBoxEpsilon) {
        /* rien | EN: nothing */
    } else {
        /* +3 / -3 : les bornes du secteur sont toutes en deçà (ou au-delà) du minimum de la boîte
         * EN: +3 / -3: the sector bounds are all short of (or beyond) the box minimum */
        lMinSigns = SCT_fn_lSign(stDMin.xZ, 1) + (SCT_fn_lSign(stDMin.xX, 1) + SCT_fn_lSign(stDMin.xY, 1));
        if (lMinSigns == -3 || lMinSigns == 3)
            lMaxSigns = SCT_fn_lSign(stDMax.xZ, -1) + (SCT_fn_lSign(stDMax.xX, -1) + SCT_fn_lSign(stDMax.xY, -1));
        else
            lMaxSigns = 0;
        if (lMinSigns != lMaxSigns) {
            if (lCulling == 0)
                lCulling = GEO_lCullingBox(p_stVpt, p_stMin, p_stMax, 0);
        } else if (lMinSigns > 0) {
            lCulling = GEO_lCullingBox(p_stVpt, p_stMin, p_stMax, 0);
        }
    }
    if (lCulling != 0 || (hSector->ulFlags & SCT_C_Flag_AlwaysSendStatic))
        HIE_fn_vSendStaticWorldToViewport(p_stVpt, hSector, lDrawMask, lCulling);
    return lCulling;
}

/* 0x1668e0 */
void SCT_fn_vInitMaterialForGoThrough(void)
{
    SCT_g_bInitMaterialForGoThrough = 1;
}

/* 0x166e70 : pré-découpage de tous les portails de la hiérarchie (l'original déroule 8 niveaux de récursion)
 * EN: pre-clipping of all the portals of the hierarchy (the original unrolls 8 levels of recursion) */
void SCT_fn_vDoPreClippingForPortal(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;

    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        if (hChild->ulTypeOfLinkedObject & SCT_C_Type_Portal)
            SCT_fn_vPreClippingForOnePortal(hChild);
        else
            SCT_fn_vDoPreClippingForPortal(hChild);
    }
}

/* 0x166dc0 : marque les secteurs qui contiennent un miroir et prépare leurs portails
 * EN: marks the sectors that contain a mirror and prepares their portals */
void SCT_fn_vInitMirrorFlagForAllSectors(HIE_tdstSuperObject *hFatherSector)
{
    HIE_tdstSuperObject *hSector;

    for (hSector = hFatherSector->hFirstElement; hSector != NULL; hSector = hSector->hNextBrother) {
        if (HIE_fn_bFindMirrorInHierarchy(hSector) != 0) {
            hSector->lDrawModeMask &= ~SCT_C_DrawMask_NoMirror;
            SCT_fn_vDoPreClippingForPortal(hSector);
        }
    }
}

/* 0x168310 : miroirs du secteur visible et des secteurs en interaction graphique ; a_hMirrorSector reçoit le
 * secteur de chaque miroir trouvé
 * EN: mirrors of the visible sector and of the sectors in graphic interaction; a_hMirrorSector receives the
 * sector of each mirror found */
void SCT_fn_vFindAllMirrorsInVisibleSector(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSector,
                                           HIE_tdstSuperObject **a_hMirrorSO, void **a_hMirrorGeo,
                                           HIE_tdstSuperObject **a_hMirrorSector, ubiS16 *p_wNbMirrors)
{
    SCT_tdstGraphicInteractionNode *p_stNode;
    ubiS16 wIndex, wPrevNb, wNbSectors;

    *p_wNbMirrors = 0;
    if (fn_bIsTransitionInProgress())
        return;
    if ((hSector->lDrawModeMask & SCT_C_DrawMask_NoMirror) == 0)
        HIE_fn_hFindAllMirrorsInHierarchy(p_stVpt, hSector, a_hMirrorSO, a_hMirrorGeo, p_wNbMirrors,
                                          SCT_C_wMaxMirrors);
    for (wIndex = 0; wIndex < (wPrevNb = *p_wNbMirrors); wIndex++)
        a_hMirrorSector[wIndex] = hSector;

    p_stNode = ((SCT_tdstSectorInteractions *)hSector->hLinkedObject)->hFirstGraphic;
    wNbSectors = (ubiS16)((SCT_tdstSectorInteractions *)hSector->hLinkedObject)->lNbGraphic;
    for (; wNbSectors > 0; wNbSectors--) {
        if ((p_stNode->hSector->lDrawModeMask & SCT_C_DrawMask_NoMirror) == 0)
            HIE_fn_hFindAllMirrorsInHierarchy(p_stVpt, p_stNode->hSector, a_hMirrorSO, a_hMirrorGeo, p_wNbMirrors,
                                              SCT_C_wMaxMirrors);
        for (wIndex = wPrevNb; wIndex < (wPrevNb = *p_wNbMirrors); wIndex++)
            a_hMirrorSector[wIndex] = p_stNode->hSector;
        p_stNode = p_stNode->pNext;
    }
}

/* 0x178cb0 */
void SCT_fn_vFirstInit(void)
{
    if (SCT_g_ucErrorModuleId == SCT_C_ucNoErrorModule)
        SCT_g_ucErrorModuleId = Erm_fn_ucInitErrMsg();
}

/* 0x1797f0 : met à jour le secteur courant (*p_hSector) d'un point qui a bougé, en essayant d'abord les secteurs
 * voisins (collision) avant une recherche complète
 * EN: updates the current sector (*p_hSector) of a point that has moved, trying the neighboring (collision)
 * sectors first before a full search */
void SCT_fn_vTestChangeSectorWithHistory(MTH3D_tdstVector *p_stOldPos, MTH3D_tdstVector *p_stNewPos,
                                         HIE_tdstSuperObject **p_hSector)
{
    HIE_tdstSuperObject *hSector = *p_hSector;
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSector);
    SCT_tdstCollisionInteractionNode *p_stNode;
    ubiS32 lCount;

    (void)p_stOldPos;
    if (SCT_fn_bIsInSectorBox(p_stNewPos, p_stSector) && p_stSector->xVirtual == 0) {
        /* toujours dans le secteur : un voisin plus prioritaire qui contient le point l'emporte
         * EN: still in the sector: a higher-priority neighbor that contains the point wins */
        lCount = ((SCT_tdstSectorInteractions *)hSector->hLinkedObject)->lNbCollision;
        p_stNode = ((SCT_tdstSectorInteractions *)hSector->hLinkedObject)->hFirstCollision;
        if (lCount <= 0)
            return;
        do {
            HIE_tdstSuperObject *hOther = p_stNode->hSector;
            SECT_tdstSector *p_stOther = SECT_M_Sector(hOther);

            if (!((ubiS8)p_stOther->cPriority > (ubiS8)p_stSector->cPriority))
                return;
            if (p_stOther->xVirtual == 0 && SCT_fn_bIsInSectorBox(p_stNewPos, p_stOther)) {
                *p_hSector = hOther;
                return;
            }
            p_stNode = p_stNode->pNext;
        } while (--lCount != 0);
        return;
    }
    lCount = ((SCT_tdstSectorInteractions *)hSector->hLinkedObject)->lNbCollision;
    p_stNode = ((SCT_tdstSectorInteractions *)hSector->hLinkedObject)->hFirstCollision;
    if (lCount > 0) {
        do {
            HIE_tdstSuperObject *hOther = p_stNode->hSector;

            if (SECT_M_Sector(hOther)->xVirtual == 0 && SCT_fn_bIsInSectorBox(p_stNewPos, SECT_M_Sector(hOther))) {
                *p_hSector = hOther;
                return;
            }
            p_stNode = p_stNode->pNext;
        } while (--lCount != 0);
    }
    *p_hSector = SECT_fn_hResearchInWhatSectorIAm(hSector->hFather, p_stNewPos);
}

/* ---- vague 6 ---- | EN: ---- wave 6 ---- */

#define SCT_C_Type_IPO 0x20         /* ulTypeOfLinkedObject : objet physique instancié (supposé)
                                     * EN: ulTypeOfLinkedObject: instantiated physical object (assumed) */
#define SCT_C_xVisualSetLOD 0       /* jeu visuel à niveaux de détail | EN: visual set with levels of detail */
#define SCT_C_xElementIndexedTriangles 1

/* 0x1670d0 : pré-découpage d'un portail : dans le secteur de sa caméra, chaque élément « triangles » des objets
 * du secteur est marqué visible dans le portail s'il a une face dont le premier sommet est devant la caméra
 * (dans le sens de son axe J). S'arrête au premier objet dont le jeu visuel n'est pas à niveaux de détail.
 * EN: pre-clipping of a portal: in the sector of its camera, each "triangles" element of the sector's objects
 * is marked visible in the portal if it has a face whose first vertex is in front of the camera (in the
 * direction of its J axis). Stops at the first object whose visual set does not have levels of detail. */
void SCT_fn_vPreClippingForOnePortal(HIE_tdstSuperObject *hPortal)
{
    HIE_tdstSuperObject *hCamera, *hChild;
    MAT_tdstTransformation stCamMatrix;
    MTH3D_tdstVector stAxisJ, stCamPos, stPoint, stDelta;
    GEO_tdstGeometricObject *p_stObj;
    void *hPO;
    ubiS16 xElem, xFace, xNbFaces, xA, xB, xC;

    hCamera = (HIE_tdstSuperObject *)fn_hGetPortalCamera(hPortal->hLinkedObject);
    if (hCamera == NULL)
        return;
    R3_MemMove(&stCamMatrix, hCamera->hGlobalMatrix, sizeof(MAT_tdstTransformation));
    stAxisJ.xX = stCamMatrix.stTransformMatrix.stCol_1.xX;
    stAxisJ.xY = stCamMatrix.stTransformMatrix.stCol_1.xY;
    stAxisJ.xZ = stCamMatrix.stTransformMatrix.stCol_1.xZ;
    stCamPos.xX = stCamMatrix.stTransformMatrix.stCol_3.xX;
    stCamPos.xY = stCamMatrix.stTransformMatrix.stCol_3.xY;
    stCamPos.xZ = stCamMatrix.stTransformMatrix.stCol_3.xZ;
    for (hChild = GAM_fn_hGetCurrentSector(hCamera)->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        if (!(hChild->ulTypeOfLinkedObject & SCT_C_Type_IPO))
            continue;
        hPO = IPO_fn_hGetPhysicalObject(hChild->hLinkedObject);
        if (PO_fn_hGetVisualSet(hPO)->xType != SCT_C_xVisualSetLOD)
            return;
        p_stObj = PO_fn_hGetVisualSet(hPO)->d_p_stLodDefinitions[0];
        for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
            if (p_stObj->d_xListOfElementsTypes[xElem] != SCT_C_xElementIndexedTriangles)
                continue;
            GEO_vSetElementVisibleInPortalFlag(p_stObj, xElem, 0);
            xNbFaces = (ubiS16)GEO_lGetIndexedTriangleNbFaces(p_stObj, xElem);
            for (xFace = 0; xFace < xNbFaces; xFace++) {
                GEO_vGetFaceOfIndexedTriangles(p_stObj, xElem, xFace, &xA, &xB, &xC);
                GEO_vGetPointOfObject(p_stObj, &stPoint, xA);
                stDelta.xY = stCamPos.xY - stPoint.xY;
                stDelta.xX = stCamPos.xX - stPoint.xX;
                stDelta.xZ = stCamPos.xZ - stPoint.xZ;
                if (R3_FMA(stAxisJ.xZ, stDelta.xZ, R3_FMA(stAxisJ.xX, stDelta.xX, stAxisJ.xY * stDelta.xY))
                    > 0.0f) {
                    GEO_vSetElementVisibleInPortalFlag(p_stObj, xElem, 1);
                    break;
                }
            }
        }
    }
}

#define SCT_C_xMinusTwo -2.0f
#define SCT_C_xTwo 2.0f
#define SCT_C_xOne 1.0f

/* 1 - 2 a² (fnmsubs de l'original : -(2 a² - 1) en une seule opération)
 * EN: 1 - 2 a² (the original's fnmsubs: -(2 a² - 1) in a single operation) */
static MTH_tdxReal SCT_fn_xOneMinusTwoSquare(MTH_tdxReal xA)
{
    return -R3_FMS(SCT_C_xTwo, xA * xA, SCT_C_xOne);
}

/* 0x1684f0 : matrice de la caméra vue dans le miroir de plan (p_stNormal, p_stPlanePoint) : p_stMatrix est la
 * matrice de la caméra (repère monde -> caméra, supposé), p_stResult la matrice symétrique, p_stPosition la
 * position symétrique de la caméra.
 * EN: camera matrix seen in the mirror of plane (p_stNormal, p_stPlanePoint): p_stMatrix is the camera matrix
 * (world space -> camera, assumed), p_stResult the mirrored matrix, p_stPosition the mirrored position of
 * the camera. */
void SCT_fn_vGetSymMatrixOfCameraInMirror(MAT_tdstTransformation *p_stMatrix, MAT_tdstTransformation *p_stResult,
                                          MTH3D_tdstVector *p_stPosition, MTH3D_tdstVector *p_stNormal,
                                          MTH3D_tdstVector *p_stPlanePoint)
{
    MAT_tdstTransformation stCamera, stSymmetry, stCopy;
    MTH3D_tdstVector stI, stJ, stK, stPos, stSymPos;
    MTH_tdxReal xNX, xNY, xNZ, xXY, xXZ, xYZ, xDist;

    MAT_fn_vSetIdentity(&stCamera);
    MAT_fn_vInvert(&stCamera, p_stMatrix);

    /* symétrie par rapport au plan : I - 2 N tN | EN: reflection about the plane: I - 2 N tN */
    MAT_fn_vSetIdentity(&stSymmetry);
    xNY = p_stNormal->xY;
    xNZ = p_stNormal->xZ;
    xNX = p_stNormal->xX;
    xYZ = SCT_C_xMinusTwo * (xNY * xNZ);
    xXY = SCT_C_xMinusTwo * (xNX * xNY);
    xXZ = SCT_C_xMinusTwo * (xNX * xNZ);
    stI.xX = SCT_fn_xOneMinusTwoSquare(xNX);
    stI.xY = xXY;
    stI.xZ = xXZ;
    stJ.xX = xXY;
    stJ.xY = SCT_fn_xOneMinusTwoSquare(xNY);
    stJ.xZ = xYZ;
    stK.xX = xXZ;
    stK.xY = xYZ;
    stK.xZ = SCT_fn_xOneMinusTwoSquare(xNZ);
    MAT_fn_vSetRotationVectors(&stSymmetry, &stI, &stJ, &stK);

    /* position symétrique de la caméra | EN: mirrored position of the camera */
    stPos.xX = stCamera.stTransformMatrix.stCol_3.xX;
    stPos.xY = stCamera.stTransformMatrix.stCol_3.xY;
    stPos.xZ = stCamera.stTransformMatrix.stCol_3.xZ;
    xDist = SCT_C_xMinusTwo
            * R3_FMA(stPos.xZ - p_stPlanePoint->xZ, p_stNormal->xZ,
                     R3_FMA(stPos.xX - p_stPlanePoint->xX, p_stNormal->xX,
                            (stPos.xY - p_stPlanePoint->xY) * p_stNormal->xY));
    stSymPos.xX = xDist * p_stNormal->xX + stPos.xX;
    stSymPos.xY = xDist * p_stNormal->xY + stPos.xY;
    stSymPos.xZ = xDist * p_stNormal->xZ + stPos.xZ;

    R3_MemMove(&stCopy, &stCamera, sizeof(MAT_tdstTransformation));
    MAT_fn_vCompose(&stCamera, &stSymmetry, &stCopy);
    if (stCamera.eType == MAT_C_ucIdentityMatrix)
        stCamera.eType = MAT_C_ucTranslation;
    R3_CopyWord(&stCamera.stTransformMatrix.stCol_3.xX, &stSymPos.xX);
    R3_CopyWord(&stCamera.stTransformMatrix.stCol_3.xY, &stSymPos.xY);
    R3_CopyWord(&stCamera.stTransformMatrix.stCol_3.xZ, &stSymPos.xZ);
    stCamera.stTransformMatrix.stCol_3.xW = SCT_C_xOne;
    R3_CopyWord(&p_stPosition->xX, &stSymPos.xX);
    R3_CopyWord(&p_stPosition->xY, &stSymPos.xY);
    R3_CopyWord(&p_stPosition->xZ, &stSymPos.xZ);
    MAT_fn_vSetIdentity(p_stResult);
    MAT_fn_vInvert(p_stResult, &stCamera);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 GLI_g_ucDynShadowState;   /* données+0x1de774 */
ubiS32 SCT_g_bInitMaterialForGoThrough = 1;   /* données+0x44e4 */
ubiU8 SCT_g_bOnlySpecialCharacters;   /* données+0x16bb24 */
ubiU8 SCT_g_ucErrorModuleId = 0xffu;   /* données+0x11df0 */
#endif /* R3_NATIVE */
