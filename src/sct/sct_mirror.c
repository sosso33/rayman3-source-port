/*
 * sct_mirror.c — module SCT : envoi du secteur courant au viewport avec ses miroirs (reflet par caméra
 * symétrique) et ses portails à caméra (vue d'une autre caméra, éventuellement rendue dans une texture).
 * Globales : src/sct/globals.tsv.
 *
 * EN: sct_mirror.c — SCT module: sending the current sector to the viewport with its mirrors (reflection by
 * mirrored camera) and its camera portals (view from another camera, possibly rendered into a texture).
 * Globals: src/sct/globals.tsv.
 */
#include "sct.h"
#include "../platform/r3_port.h"
#include "../gli/gli.h"
#include "../mat/mat.h"

extern ubiU8 HIE_g_bDrawIPOMirrors;
extern ubiU32 HIE_g_ulFakeInstanceCondition;
extern ubiU32 GLI_g_bDrawTransparentSpritesNow;
extern ubiU8 SCT_g_bSkipSectorAfterMirrors;
extern ubiS8 SECT_g_cFogForced;
extern MTH_tdxReal SECT_g_xForcedFogBlendNear;
extern MTH_tdxReal SECT_g_xForcedFogNear;
extern MTH_tdxReal SECT_g_xForcedFogBlendFar;
extern MTH_tdxReal SECT_g_xForcedFogFar;
extern MTH_tdxReal SECT_g_xForcedFogInfinite;
extern GEO_tdstColor SECT_g_stForcedFogColor;
extern GLI_tdstInternalGlobalValues *GLI_BIG_GLOBALS;

/* --- fonctions d'autres modules --- | EN: --- functions of other modules --- */
HIE_tdstSuperObject *CAM_fn_hGetActiveCamera(ubiS32 lViewport);
void GEO_fn_vComputeCameraParametersForCulling(GLD_tdstViewportAttributes *p_stVpt, MTH_tdxReal xZFar);
void GLI_vSetFog2(float xBlendNear, float xDistanceA, float xBlendFar, float xDistanceB, float xFarDistance,
                  GEO_tdstColor *p_stColor);
ubiU8 GAM_MultiVP_fn_ucGetNumberOfPlayers(void);
void GEO_vGetNormalOfGeometricObjectElement(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem, ubiS16 xFace,
                                            MTH3D_tdstVector *p_stNormal);
void GLD_fn_vD3DUpdateViewMatrixFromCamera(GLD_tdstViewportAttributes *p_stVpt);
void GLI_vSetWaterplaneOff(void);
void GLI_vSetWaterplaneOn(void);
void GLI_vSetWaterplane(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stNormal, MTH_tdxReal xDistance);
void GLI_vWaterplaneDisable2DSinus(void);
void SCT_fn_vSendSectorWhereIAmToViewport(MTH3D_tdstVector *p_stCameraPos, GLD_tdstViewportAttributes *p_stVpt,
                                          HIE_tdstSuperObject *hSector, ubiS32 lDrawMask);
void AGO_vProcessAllParts(GLD_tdstViewportAttributes *p_stVpt);
void GLI_fn_vCreateTextureForRendering(void);
void GLI_fn_vEndTextureRendering(void);
int fn_iZCompare(const void *p_vA, const void *p_vB);
void fn_vReputCharacterSuperObjectAtTheWorld(HIE_tdstSuperObject *hSO);
void fn_v_SetRotationOneCharacterImmediateTeleportation(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stI,
                                                        MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK);
void CAM_fn_vActualizeAViewport(ubiS32 lViewport);
void GLI_xSendListToViewport(GLD_tdstViewportAttributes *p_stVpt);
void GLI_ClearZBufferRegion(ubiS32 lLeft, ubiS32 lTop, ubiS32 lRight, ubiS32 lBottom);
ACP_tdxBool HIE_fn_bInitCameraMatrixStack(GLD_tdstViewportAttributes *p_stVpt);
void HIE_fn_vPushMatrix(HIE_tdstSuperObject *hSO);
void HIE_fn_vPushOnCameraMatrixStack(HIE_tdstSuperObject *hSO);
ACP_tdxBool HIE_fn_bPopMatrix(void);
ACP_tdxBool HIE_fn_bPopOnCameraMatrixStack(void);
void SECT_fn_vSendDynamicLightsFromWhereIAmToViewport(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO);
void SECT_fn_vSendFogToViewport(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO);
GLI_tdstMaterial *GEO_hGetVisualMaterialOfGeometricObjectElement(GEO_tdstGeometricObject *p_stObj, ubiS16 xElem,
                                                                 ubiS16 xFace);
void fn_vSendOneModuleToViewPort(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO, ubiS32 lDrawMask);

#define SCT_C_wMaxMirrors 6
#define SCT_C_wNbReflectedMirrors 1          /* seul le premier miroir trouvé est rendu par reflet
                                              * EN: only the first mirror found is rendered by reflection */
#define SCT_C_wMaxPortalPoints 12            /* points de l'objet d'un portail à caméra (triangles indexés)
                                              * EN: points of the object of a camera portal (indexed triangles) */
#define SCT_C_ulSFXMirror 0x8                /* GLI_BIG_GLOBALS : bit des options et des capacités d'effets
                                              * EN: GLI_BIG_GLOBALS: bit of the effect options and capabilities */
#define SCT_C_ulCustomBitRenderToTexture 0x4 /* portail à caméra rendu dans une texture (supposé)
                                              * EN: camera portal rendered into a texture (assumed) */
#define SCT_C_lMirrorDrawMaskDelta 0x2100000 /* retranché du masque d'affichage pour le secteur vu dans un miroir
                                              * EN: subtracted from the display mask for the sector seen in a mirror */
#define SCT_C_lPortalDrawMaskDelta 0x100000  /* … pour le secteur vu par un portail
                                              * EN: … for the sector seen through a portal */
#define SCT_C_lDrawMaskNoMirrorObject 0x08000000 /* retiré du masque pour afficher l'objet du miroir
                                                  * EN: removed from the mask to display the mirror's object */
#define SCT_C_lTextureOpRendering 2          /* opération de texture pendant le rendu dans une texture (supposé)
                                              * EN: texture operation during rendering into a texture (assumed) */
#define SCT_C_ulClipMax 0x10000

#ifdef R3_NATIVE
/* Portage : reflets flous de la Xbox (port/glue/d3d8.c, XboxMirrorBlur) : le secteur vu dans le miroir est dessiné
 * dans une image à part, recopiée floue avant l'effacement du z ; sans le réglage, rien ne change
 * EN: Port: blurred reflections of the Xbox (port/glue/d3d8.c, XboxMirrorBlur): the sector seen in the mirror
 * is drawn into a separate image, copied back blurred before the z clear; without the setting, nothing
 * changes */
void R3D_vMirrorBegin(void);
void R3D_vMirrorEnd(void);
#define SCT_M_vMirrorBegin() R3D_vMirrorBegin()
#define SCT_M_vMirrorEnd() R3D_vMirrorEnd()
#else
#define SCT_M_vMirrorBegin()
#define SCT_M_vMirrorEnd()
#endif

/* Normalise un vecteur (somme z² + (x² + y²), racine en double)
 * EN: Normalizes a vector (sum z² + (x² + y²), square root in double) */
static void SCT_fn_vNormalize(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xY2 = p_stV->xY * p_stV->xY;
    MTH_tdxReal xX2 = p_stV->xX * p_stV->xX;
    MTH_tdxReal xZ2 = p_stV->xZ * p_stV->xZ;
    MTH_tdxReal xInv = 1.0f / (MTH_tdxReal)sqrt((double)(xZ2 + (xX2 + xY2)));

    p_stV->xX = p_stV->xX * xInv;
    p_stV->xY = xInv * p_stV->xY;
    p_stV->xZ = xInv * p_stV->xZ;
}

/* Remet la caméra hCamera en p_stPos avec les axes p_stI, p_stJ, p_stK, puis actualise le viewport 0
 * EN: Puts camera hCamera back at p_stPos with axes p_stI, p_stJ, p_stK, then updates viewport 0 */
static void SCT_fn_vPlaceCamera(HIE_tdstSuperObject *hCamera, MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ,
                                MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK,
                                GLD_tdstViewportAttributes *p_stVpt)
{
    MAT_tdstTransformation *p_stLocal;

    fn_vReputCharacterSuperObjectAtTheWorld(hCamera);
    p_stLocal = hCamera->hLocalMatrix;
    if (p_stLocal->eType == 1)
        p_stLocal->eType = 2;
    p_stLocal->stTransformMatrix.stCol_3.xX = xX;
    p_stLocal->stTransformMatrix.stCol_3.xY = xY;
    p_stLocal->stTransformMatrix.stCol_3.xZ = xZ;
    p_stLocal->stTransformMatrix.stCol_3.xW = 1.0f;
    MAT_fn_vCompose(hCamera->hGlobalMatrix, hCamera->hFather->hGlobalMatrix, hCamera->hLocalMatrix);
    fn_v_SetRotationOneCharacterImmediateTeleportation(hCamera, p_stI, p_stJ, p_stK);
    CAM_fn_vActualizeAViewport(0);
    GLD_fn_vD3DUpdateViewMatrixFromCamera(p_stVpt);
}

/* Portail à caméra sans rendu dans une texture : repère du portail (arête de ses deux premiers points triés,
 * normale de l'objet), position et axes de la caméra vue à travers le portail (p_stPos, p_stI/J/K)
 * EN: Camera portal without rendering into a texture: frame of the portal (edge of its first two sorted points,
 * object normal), position and axes of the camera seen through the portal (p_stPos, p_stI/J/K) */
static void SCT_fn_vComputePortalView(GEO_tdstGeometricObject *p_stGeo, HIE_tdstSuperObject *hPortalCamera,
                                      MAT_tdstTransformation *p_stCameraMatrix, MTH3D_tdstVector *p_stCameraI,
                                      MTH3D_tdstVector *p_stSavedPos, MTH3D_tdstVector *p_stPos,
                                      MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ, MTH3D_tdstVector *p_stK)
{
    ubiS16 a_wUsed[SCT_C_wMaxPortalPoints];
    MTH3D_tdstVector a_stPoints[SCT_C_wMaxPortalPoints];
    MTH3D_tdstVector stEdge, stNormal, stCross;
    MAT_tdstTransformation stPortal, stInverse, stPortalCamera;
    ubiS16 wNbFaces, wA, wB, wC;
    ubiS16 wNbPoints;
    ubiS16 w;
    MTH_tdxReal xDot;

    wNbFaces = (ubiS16)GEO_lGetIndexedTriangleNbFaces(p_stGeo, 0);
    for (w = 0; w < SCT_C_wMaxPortalPoints; w++)
        a_wUsed[w] = 0;
    for (w = 0; w < wNbFaces; w++) {
        GEO_vGetFaceOfIndexedTriangles(p_stGeo, 0, w, &wA, &wB, &wC);
        a_wUsed[wA] = 1;
        a_wUsed[wB] = 1;
        a_wUsed[wC] = 1;
    }
    wNbPoints = 0;
    for (w = 0; w < SCT_C_wMaxPortalPoints; w++) {
        if (a_wUsed[w] != 0)
            GEO_vGetPointOfObject(p_stGeo, &a_stPoints[wNbPoints++], w);
    }
    qsort(a_stPoints, (R3_size_t)wNbPoints, sizeof(MTH3D_tdstVector), fn_iZCompare);

    /* arête orientée vers l'axe I de la caméra | EN: edge oriented toward the camera's I axis */
    stEdge.xX = a_stPoints[1].xX - a_stPoints[0].xX;
    stEdge.xY = a_stPoints[1].xY - a_stPoints[0].xY;
    stEdge.xZ = a_stPoints[1].xZ - a_stPoints[0].xZ;
    xDot = R3_FMA(stEdge.xZ, p_stCameraI->xZ, R3_FMA(stEdge.xX, p_stCameraI->xX, stEdge.xY * p_stCameraI->xY));
    if (!(xDot < 0.0f)) {
        stEdge.xX = a_stPoints[0].xX - a_stPoints[1].xX;
        stEdge.xY = a_stPoints[0].xY - a_stPoints[1].xY;
        stEdge.xZ = a_stPoints[0].xZ - a_stPoints[1].xZ;
    }
    SCT_fn_vNormalize(&stEdge);
    GEO_vGetNormalOfGeometricObjectElement(p_stGeo, 0, 0, &stNormal);
    stCross.xX = R3_FMS(stEdge.xY, stNormal.xZ, stEdge.xZ * stNormal.xY);
    stCross.xY = R3_FMS(stEdge.xZ, stNormal.xX, stEdge.xX * stNormal.xZ);
    stCross.xZ = R3_FMS(stEdge.xX, stNormal.xY, stEdge.xY * stNormal.xX);
    SCT_fn_vNormalize(&stCross);
    MAT_fn_vSetIdentity(&stPortal);
    MAT_fn_vSetRotationVectors(&stPortal, &stEdge, &stNormal, &stCross);
    if (stPortal.eType == 1)
        stPortal.eType = 2;
    /* origine du repère : le premier point si l'arête n'a pas été retournée, sinon le second
     * EN: origin of the frame: the first point if the edge was not flipped, otherwise the second */
    stPortal.stTransformMatrix.stCol_3.xX = (xDot < 0.0f) ? a_stPoints[0].xX : a_stPoints[1].xX;
    stPortal.stTransformMatrix.stCol_3.xZ = (xDot < 0.0f) ? a_stPoints[0].xZ : a_stPoints[1].xZ;
    stPortal.stTransformMatrix.stCol_3.xY = (xDot < 0.0f) ? a_stPoints[0].xY : a_stPoints[1].xY;
    stPortal.stTransformMatrix.stCol_3.xW = 1.0f;

    R3_MemMove(&stPortalCamera, hPortalCamera->hGlobalMatrix, sizeof(MAT_tdstTransformation));
    MAT_fn_vInvert(&stInverse, &stPortal);
    MAT_fn_vApplyOnVertex(p_stPos, &stInverse, p_stSavedPos);
    MAT_fn_vApplyOnVertex(p_stPos, &stPortalCamera, p_stPos);
    MAT_fn_vCompose(&stInverse, &stPortal, p_stCameraMatrix);
    MAT_fn_vCompose(&stPortalCamera, &stPortalCamera, &stInverse);
    p_stI->xX = stPortalCamera.stTransformMatrix.stCol_0.xX;
    p_stI->xY = stPortalCamera.stTransformMatrix.stCol_0.xY;
    p_stI->xZ = stPortalCamera.stTransformMatrix.stCol_0.xZ;
    p_stJ->xX = stPortalCamera.stTransformMatrix.stCol_1.xX;
    p_stJ->xY = stPortalCamera.stTransformMatrix.stCol_1.xY;
    p_stJ->xZ = stPortalCamera.stTransformMatrix.stCol_1.xZ;
    p_stK->xX = stPortalCamera.stTransformMatrix.stCol_2.xX;
    p_stK->xY = stPortalCamera.stTransformMatrix.stCol_2.xY;
    p_stK->xZ = stPortalCamera.stTransformMatrix.stCol_2.xZ;
}

/* Affiche l'objet du miroir j (après le rendu du reflet) ; avec rendu dans une texture, la texture de rendu
 * remplace un temps celle du premier matériau de l'objet du portail hIPO
 * EN: Displays the object of mirror j (after rendering the reflection); with rendering into a texture, the
 * render texture temporarily replaces that of the first material of the object of portal hIPO */
static void SCT_fn_vSendMirrorObject(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hMirror,
                                     HIE_tdstSuperObject *hSector, void *hIPO, ubiU8 bRenderToTexture,
                                     ubiS32 lDrawMask)
{
    MTH_tdxReal xThreshold;
    GEO_tdstGeometricObject *p_stLodGeo;
    GLI_tdstMaterial *p_stMaterial;
    GLI_tdstTexture *p_stTexture;
    ubiS32 lTextureOp;

    HIE_g_bDrawIPOMirrors = 1;
    GLI_vWaterplaneDisable2DSinus();
    HIE_fn_bInitCameraMatrixStack(p_stVpt);
    HIE_fn_vPushMatrix(hMirror);
    HIE_fn_vPushOnCameraMatrixStack(hMirror);
    SECT_fn_vSendDynamicLightsFromWhereIAmToViewport(p_stVpt, hSector);
    SECT_fn_vSendFogToViewport(p_stVpt, hSector);
    if (bRenderToTexture) {
        GLI_vGetVisualSetLOD((GEO_tdstVisualSet *)PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(hIPO)), 0,
                             &xThreshold, &p_stLodGeo);
        p_stMaterial = GEO_hGetVisualMaterialOfGeometricObjectElement(p_stLodGeo, 0, 0);
        p_stTexture = GLI_Material_fn_stGetTexture(p_stMaterial, 0);
        lTextureOp = GLI_Material_fn_lGetTextureOp(p_stMaterial, 0);
        GLI_xSetMaterialTexture(p_stMaterial, GLI_fn_hGetTextureForRendering());
        GLI_Material_fn_lSetTextureOp(p_stMaterial, 0, SCT_C_lTextureOpRendering);
        fn_vSendOneModuleToViewPort(p_stVpt, hMirror, lDrawMask);
        GLI_xSendListToViewport(p_stVpt);
        GLI_xSetMaterialTexture(p_stMaterial, p_stTexture);
        GLI_Material_fn_lSetTextureOp(p_stMaterial, 0, lTextureOp);
    } else {
        fn_vSendOneModuleToViewPort(p_stVpt, hMirror, lDrawMask);
    }
    GLI_xSendListToViewport(p_stVpt);
    GLI_xClearViewingList();
    GLI_vClearListOfLightInViewport(p_stVpt);
    HIE_fn_bPopMatrix();
    HIE_fn_bPopOnCameraMatrixStack();
    HIE_g_bDrawIPOMirrors = 0;
}

/* 0x167330 — envoie au viewport le secteur hSector vu de p_stCameraPos, précédé du reflet du premier miroir
 * visible (caméra symétrique) ou de la vue d'un portail à caméra ; les objets miroirs sont affichés ensuite
 * EN: sends to the viewport sector hSector seen from p_stCameraPos, preceded by the reflection of the first
 * visible mirror (mirrored camera) or the view of a camera portal; the mirror objects are displayed
 * afterwards */
void SCT_fn_vSendSectorWhereIAmToViewportWithMirror(MTH3D_tdstVector *p_stCameraPos, ubiS16 swDevice,
                                                    ubiS16 swViewport, GLD_tdstViewportAttributes *p_stVpt,
                                                    HIE_tdstSuperObject *hSector, ubiS32 lDrawMask)
{
    HIE_tdstSuperObject *a_hMirrorSO[SCT_C_wMaxMirrors];
    HIE_tdstSuperObject *a_hMirrorSector[SCT_C_wMaxMirrors];
    GEO_tdstGeometricObject *a_hMirrorGeo[SCT_C_wMaxMirrors];
    MAT_tdstTransformation *a_pMirrorMatrix[SCT_C_wMaxMirrors];
    ubiS8 a_bVisible[8];
    ubiS8 a_bNoReflection[8];
    GLD_tdstDeviceAttributes stDevice;
    GLI_tdstCamera stCamera, stSavedCamera;
    GLI_tdstCamera *p_stViewportCamera;
    MAT_tdstTransformation stMatrix;
    MAT_tdstTransformation *p_stMirrorMatrix;
    MAT_tdstTransformation *p_stCameraMatrix;
    MTH3D_tdstVector stPoint, stPlanePoint, stNormal, stPos;
    MTH3D_tdstVector stSavedPos = { 0.0f, 0.0f, 0.0f };
    MTH3D_tdstVector stSavedI, stSavedJ, stSavedK;
    MTH3D_tdstVector stI, stJ, stK;
    HIE_tdstSuperObject *hCamera;
    HIE_tdstSuperObject *hPortalCamera;
    SECT_tdstSector *p_stMirrorSector;
    void *hIPO = NULL;
    ubiU8 bRenderToTexture = 0;
    ubiS16 wNbMirrors;
    ubiS16 w;
    ubiU32 ulClipRight, ulClipBottom, ulClipLeft, ulClipTop;
    ubiU32 ulMinRight, ulMaxBottom, ulMinLeft, ulMaxTop;
    MTH_tdxReal xDot;

    hCamera = CAM_fn_hGetActiveCamera(0);
    GEO_fn_vComputeCameraParametersForCulling(p_stVpt, fn_xGetSectorZFar(hSector));
    if (SECT_g_cFogForced != 0) {
        GLI_vSetFog2(SECT_g_xForcedFogBlendNear, SECT_g_xForcedFogNear, SECT_g_xForcedFogBlendFar,
                     SECT_g_xForcedFogFar, SECT_g_xForcedFogInfinite, &SECT_g_stForcedFogColor);
        GLI_vFogOn();
    }
    if (GAM_MultiVP_fn_ucGetNumberOfPlayers() < 2)
        SCT_fn_vFindAllMirrorsInVisibleSector(p_stVpt, hSector, a_hMirrorSO, (void **)a_hMirrorGeo, a_hMirrorSector,
                                              &wNbMirrors);
    else
        wNbMirrors = 0;
    HIE_g_ulFakeInstanceCondition = 1;

    if (wNbMirrors != 0) {
        ulClipRight = p_stVpt->ulClipRightInPix;
        ulMinRight = SCT_C_ulClipMax;
        ulClipBottom = p_stVpt->ulClipBottomInPix;
        ulMaxBottom = 0;
        ulMinLeft = SCT_C_ulClipMax;
        ulClipLeft = p_stVpt->ulClipLeftInPix;
        ulMaxTop = 0;
        ulClipTop = p_stVpt->ulClipTopInPix;
        for (w = 0; w < wNbMirrors; w++)
            a_bNoReflection[w] = 0;
        GLD_bGetDeviceAttributes(swDevice, &stDevice);

        for (w = 0; w < SCT_C_wNbReflectedMirrors; w++) {
            if (GAM_MultiVP_fn_ucGetNumberOfPlayers() >= 2)
                break;
            if ((GLI_BIG_GLOBALS->ulSFXOptions & SCT_C_ulSFXMirror) != SCT_C_ulSFXMirror)
                break;
            if ((GLI_BIG_GLOBALS->ulSFXCaps & SCT_C_ulSFXMirror) != SCT_C_ulSFXMirror)
                break;

            /* plan du miroir : point et normale, côté de la caméra | EN: mirror plane: point and normal, camera side */
            a_bVisible[w] = 1;
            a_pMirrorMatrix[w] = a_hMirrorSO[w]->hGlobalMatrix;
            GEO_vGetPointOfObject(a_hMirrorGeo[w], &stPoint, 0);
            p_stMirrorMatrix = a_pMirrorMatrix[w];
            MAT_fn_vApplyOnVertex(&stPlanePoint, p_stMirrorMatrix, &stPoint);
            GEO_vGetNormalOfGeometricObjectElement(a_hMirrorGeo[w], 0, 0, &stPoint);
            R3_MemMove(&stMatrix, p_stMirrorMatrix, sizeof(MAT_tdstTransformation));
            MAT_fn_vRemoveScale(&stMatrix, &stMatrix);
            MAT_fn_vApplyOnVector(&stNormal, &stMatrix, &stPoint);
            xDot = R3_FMA(p_stCameraPos->xZ - stPlanePoint.xZ, stNormal.xZ,
                          R3_FMA(p_stCameraPos->xX - stPlanePoint.xX, stNormal.xX,
                                 (p_stCameraPos->xY - stPlanePoint.xY) * stNormal.xY));
            if (xDot < 0.0f)
                a_bVisible[w] = 0;
            if (a_bVisible[w] == 0)
                continue;

            hIPO = a_hMirrorSO[w]->hLinkedObject;
            hPortalCamera = (HIE_tdstSuperObject *)fn_hGetPortalCamera(hIPO);
            if (hPortalCamera == NULL) {
                /* miroir : caméra symétrique par rapport au plan | EN: mirror: camera mirrored about the plane */
                GLI_xGetViewportCamera(swDevice, swViewport, &p_stViewportCamera);
                GLI_vCopyCamera(&stCamera, p_stViewportCamera);
                GLI_vCopyCamera(&stSavedCamera, p_stViewportCamera);
                GLI_xGetCameraMatrix(&stCamera, &stMatrix);
                SCT_fn_vGetSymMatrixOfCameraInMirror(&stMatrix, &stMatrix, &stPos, &stNormal, &stPlanePoint);
                GLI_xSetCameraMatrix(&stCamera, &stMatrix);
                GLI_xSetViewportCamera(swDevice, swViewport, &stCamera);
                if (!GLI_vAdjustCameraToMirror(a_hMirrorGeo[w], p_stMirrorMatrix, &stMatrix, &stCamera, p_stVpt,
                                               lDrawMask))
                    a_bNoReflection[w] = 1;
                GLI_xAdjustCameraToViewport2(&stDevice, p_stVpt, &stCamera);
                if (!GLI_vAdjustCameraToMirror(a_hMirrorGeo[w], p_stMirrorMatrix, &stMatrix, &stCamera, p_stVpt,
                                               lDrawMask))
                    a_bNoReflection[w] = 1;
                GLI_xAdjustCameraToViewport2(&stDevice, p_stVpt, &stCamera);
                GEO_fn_vComputeCameraParametersForCulling(p_stVpt, fn_xGetSectorZFar(hSector));
                GLD_fn_vD3DUpdateViewMatrixFromCamera(p_stVpt);
                if (a_bVisible[w] != 0 && a_bNoReflection[w] == 0) {
                    SCT_M_vMirrorBegin();
                    p_stMirrorSector = (SECT_tdstSector *)a_hMirrorSector[w]->hLinkedObject;
                    if (a_hMirrorGeo[w]->xNbElements == 1)
                        GLI_vSetWaterplane(p_stVpt, &stNormal,
                                           R3_FMA(stPlanePoint.xZ, stNormal.xZ,
                                                  R3_FMA(stPlanePoint.xX, stNormal.xX, stPlanePoint.xY * stNormal.xY)));
                    else
                        GLI_vSetWaterplaneOff();
                    if (p_stMirrorSector->xVirtual != 0)
                        SCT_fn_vSendSectorWhereIAmToViewport(&stPos, p_stVpt, hSector,
                                                             lDrawMask - SCT_C_lMirrorDrawMaskDelta);
                    else
                        SCT_fn_vSendSectorWhereIAmToViewport(&stPos, p_stVpt, a_hMirrorSector[w],
                                                             lDrawMask - SCT_C_lMirrorDrawMaskDelta);
                    GLI_g_bDrawTransparentSpritesNow = 1;
                    AGO_vProcessAllParts(p_stVpt);
                    GLI_g_bDrawTransparentSpritesNow = 0;
                }
            } else {
                /* portail à caméra : la caméra active est déplacée le temps du rendu
                 * EN: camera portal: the active camera is moved for the time of the rendering */
                bRenderToTexture = (fn_ulStandardGameGetCustomBitsSO(hPortalCamera) & SCT_C_ulCustomBitRenderToTexture) != 0;
                GLI_xGetViewportCamera(swDevice, swViewport, &p_stViewportCamera);
                p_stCameraMatrix = hCamera->hGlobalMatrix;
                stSavedPos.xX = p_stCameraMatrix->stTransformMatrix.stCol_3.xX;
                stSavedPos.xY = p_stCameraMatrix->stTransformMatrix.stCol_3.xY;
                stSavedPos.xZ = p_stCameraMatrix->stTransformMatrix.stCol_3.xZ;
                stSavedI.xX = p_stCameraMatrix->stTransformMatrix.stCol_0.xX;
                stSavedI.xY = p_stCameraMatrix->stTransformMatrix.stCol_0.xY;
                stSavedI.xZ = p_stCameraMatrix->stTransformMatrix.stCol_0.xZ;
                stSavedJ.xX = p_stCameraMatrix->stTransformMatrix.stCol_1.xX;
                stSavedJ.xY = p_stCameraMatrix->stTransformMatrix.stCol_1.xY;
                stSavedJ.xZ = p_stCameraMatrix->stTransformMatrix.stCol_1.xZ;
                stSavedK.xX = p_stCameraMatrix->stTransformMatrix.stCol_2.xX;
                stSavedK.xY = p_stCameraMatrix->stTransformMatrix.stCol_2.xY;
                stSavedK.xZ = p_stCameraMatrix->stTransformMatrix.stCol_2.xZ;
                if (!bRenderToTexture) {
                    SCT_fn_vComputePortalView(a_hMirrorGeo[w], hPortalCamera, p_stCameraMatrix, &stSavedI,
                                              &stSavedPos, &stPos, &stI, &stJ, &stK);
                } else {
                    GLI_fn_vCreateTextureForRendering();
                    p_stCameraMatrix = hPortalCamera->hGlobalMatrix;
                    stPos.xX = p_stCameraMatrix->stTransformMatrix.stCol_3.xX;
                    stPos.xY = p_stCameraMatrix->stTransformMatrix.stCol_3.xY;
                    stPos.xZ = p_stCameraMatrix->stTransformMatrix.stCol_3.xZ;
                    stI.xX = p_stCameraMatrix->stTransformMatrix.stCol_0.xX;
                    stI.xY = p_stCameraMatrix->stTransformMatrix.stCol_0.xY;
                    stI.xZ = p_stCameraMatrix->stTransformMatrix.stCol_0.xZ;
                    stJ.xX = p_stCameraMatrix->stTransformMatrix.stCol_1.xX;
                    stJ.xY = p_stCameraMatrix->stTransformMatrix.stCol_1.xY;
                    stJ.xZ = p_stCameraMatrix->stTransformMatrix.stCol_1.xZ;
                    stK.xX = p_stCameraMatrix->stTransformMatrix.stCol_2.xX;
                    stK.xY = p_stCameraMatrix->stTransformMatrix.stCol_2.xY;
                    stK.xZ = p_stCameraMatrix->stTransformMatrix.stCol_2.xZ;
                }
                SCT_fn_vPlaceCamera(hCamera, stPos.xX, stPos.xY, stPos.xZ, &stI, &stJ, &stK, p_stVpt);
                SCT_fn_vSendSectorWhereIAmToViewport(&stPos, p_stVpt, GAM_fn_hGetCurrentSector(hPortalCamera),
                                                     lDrawMask - SCT_C_lPortalDrawMaskDelta);
                if (bRenderToTexture)
                    GLI_fn_vEndTextureRendering();
                GLI_g_bDrawTransparentSpritesNow = 1;
                AGO_vProcessAllParts(p_stVpt);
                GLI_g_bDrawTransparentSpritesNow = 0;
            }

            if (a_bVisible[w] == 0)
                continue;
            /* union des rectangles de découpe (calculée mais jamais utilisée), puis rectangle d'origine
             * EN: union of the clipping rectangles (computed but never used), then original rectangle */
            if (ulMinRight > p_stVpt->ulClipRightInPix)
                ulMinRight = p_stVpt->ulClipRightInPix;
            if (ulMinLeft > p_stVpt->ulClipLeftInPix)
                ulMinLeft = p_stVpt->ulClipLeftInPix;
            if (ulMaxBottom < p_stVpt->ulClipBottomInPix)
                ulMaxBottom = p_stVpt->ulClipBottomInPix;
            if (ulMaxTop < p_stVpt->ulClipTopInPix)
                ulMaxTop = p_stVpt->ulClipTopInPix;
            (void)ulMinRight; (void)ulMinLeft; (void)ulMaxBottom; (void)ulMaxTop;
            p_stVpt->ulClipRightInPix = ulClipRight;
            p_stVpt->ulClipBottomInPix = ulClipBottom;
            p_stVpt->ulClipLeftInPix = ulClipLeft;
            p_stVpt->ulClipTopInPix = ulClipTop;
            if (a_bNoReflection[w] == 0) {
                if (a_hMirrorGeo[w]->xNbElements != 1)
                    GLI_vSetWaterplaneOn();
                GLI_xSendListToViewport(p_stVpt);
                GLI_xClearViewingList();
                SCT_M_vMirrorEnd();
                GLI_ClearZBufferRegion(0, 0, 0, 0);
            }
            if (hPortalCamera == NULL) {
                GLI_vCopyCamera(p_stViewportCamera, &stSavedCamera);
                GLI_xSetViewportCamera(swDevice, swViewport, p_stViewportCamera);
                GEO_fn_vComputeCameraParametersForCulling(p_stVpt, fn_xGetSectorZFar(hSector));
                GLD_fn_vD3DUpdateViewMatrixFromCamera(p_stVpt);
            } else {
                SCT_fn_vPlaceCamera(hCamera, stSavedPos.xX, stSavedPos.xY, stSavedPos.xZ, &stSavedI, &stSavedJ,
                                    &stSavedK, p_stVpt);
            }
        }

        /* objets des miroirs | EN: mirror objects */
        for (w = 0; w < wNbMirrors; w++) {
            if (a_bNoReflection[w] == 0)
                SCT_fn_vSendMirrorObject(p_stVpt, a_hMirrorSO[w], a_hMirrorSector[w], hIPO, bRenderToTexture,
                                         lDrawMask & ~SCT_C_lDrawMaskNoMirrorObject);
        }
    }

    HIE_g_ulFakeInstanceCondition = 0;
    if (!SCT_g_bSkipSectorAfterMirrors)
        SCT_fn_vSendSectorWhereIAmToViewport(p_stCameraPos, p_stVpt, hSector, lDrawMask);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 SCT_g_bSkipSectorAfterMirrors;   /* données+0x1f89e4 */
#endif /* R3_NATIVE */
