/*
 * gli_dx8.c — module GLI, vague 4 (lot affichage) : pilote Direct3D 8 du portage (IndirectX), états de rendu,
 * tampon stencil, textures de rendu et de copie, lumières.
 * Les appels aux interfaces Direct3D passent par leurs tables de méthodes (src/gli/gli_dx8.h).
 * Globales : src/gli/globals.tsv.
 *
 * EN: gli_dx8.c — GLI module, wave 4 (display batch): Direct3D 8 driver of the port (IndirectX), render states,
 * stencil buffer, render and copy textures, lights.
 * Calls to the Direct3D interfaces go through their method tables (src/gli/gli_dx8.h).
 * Globals: src/gli/globals.tsv.
 */
#include "gli.h"
#include "gli_dx8.h"
#include "../platform/r3_port.h"

/* États de rendu mémorisés par le pilote : GLI_tdstDX8RenderStates (gli_dx8.h)
 * EN: Render states cached by the driver: GLI_tdstDX8RenderStates (gli_dx8.h) */

/* États des étages de texture mémorisés par le pilote : GLI_tdstDX8TextureStages (gli_dx8.h)
 * EN: Texture stage states cached by the driver: GLI_tdstDX8TextureStages (gli_dx8.h) */

/* Tampons Direct3D d'un élément de triangles indexés : GLI_tdstDX8ElementData (gli_dx8.h)
 * EN: Direct3D buffers of an indexed triangles element: GLI_tdstDX8ElementData (gli_dx8.h) */

/* Informations sur le pilote : GLI_tdstDX8DriverInfo (gli_dx8.h)
 * EN: Driver information: GLI_tdstDX8DriverInfo (gli_dx8.h) */

/* GLI_C_ulDriverCapsPerspective : gli_dx8.h */
#define GLI_C_ulSFXLightReflection 1u        /* options d'effets (GLI_vSetSFXOption)
                                              * EN: effect options (GLI_vSetSFXOption) */
#define GLI_C_ulSFXWater 2u

#define GLI_C_ulStencilShadowRef 160        /* valeur de référence du stencil des volumes d'ombre
                                             * EN: stencil reference value of the shadow volumes */
#define GLI_C_ulStencilClearValue 127       /* valeur d'effacement du stencil | EN: stencil clear value */
#define GLI_C_lMaxShadowedCharacters 10     /* SHW : personnages avec ombre, objets d'ombre
                                             * EN: SHW: characters with shadow, shadow objects */
#define GLI_C_ulDX8ErrorStringSize 512

extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;
extern IDirect3D8 *GLI_DX8_g_p_stD3D;
extern ubiU32 GLI_DX8_g_eAdapterFormat;
extern GLI_tdstDX8RenderStates GLI_DX8_g_stRenderStates;
extern ubiU32 GLI_DX8_g_ulSavedZEnable;
extern ubiU8 GLI_DX8_g_ucSceneMarker;
extern char GLI_DX8_g_szErrorString[];
extern IDirect3DSurface8 *GLI_DX8_g_p_stBackBuffer;
extern IDirect3DSurface8 *GLI_DX8_g_p_stZBuffer;
extern IDirect3DSurface8 *GLI_DX8_g_p_stRenderTextureSurface;
extern IDirect3DSurface8 *GLI_DX8_g_p_stRenderTextureZBuffer;
extern GLI_tdstTexture *GLI_g_p_stTextureForBlit;
extern GLI_tdstMaterial *GLI_g_p_stMaterialForBlit;
extern tdstEngineStructure GAM_g_stEngineStructure;
extern ubiU32 GLI_g_ulNbRainVertices;
extern IDirect3DVertexBuffer8 *GLI_g_p_stRainVertexBuffer;
extern IDirect3DIndexBuffer8 *GLI_g_p_stQuadIndexBuffer;
extern IDirect3DVertexBuffer8 *GLI_g_p_stSpriteVertexBuffer;
extern GLI_tdstSpriteVertex *GLI_g_p_vSpriteVertices;
extern IDirect3DVertexBuffer8 *GLI_g_p_stSprite2VertexBuffer;
extern void *GLI_g_p_vSprite2Vertices;
extern IDirect3DVertexBuffer8 *GLI_g_p_stVB3DVertexBuffer;
extern ubiU32 GLI_g_ulNbSpriteVertices;
extern ubiS32 GLI_g_lFirstUndrawnVertexInVB3D;
extern GLI_tdstMaterial *GLI_g_p_stWorldSpriteMaterial;
extern ubiU8 GLI_g_a_bVB3DLocked[];
extern ubiU32 GLI_g_ulCurrentVB3D;
extern ubiU8 GLI_g_bWorldSpritesInDrawing;
extern GLI_tdstMaterial *GLI_g_p_stRainMaterial;
extern ubiS32 HIE_g_lFakeInstanceMaterial;
extern ubiS32 HIE_g_lFakeInstanceTexture;
extern ubiS32 GLI_g_lCurrentSortKey;
extern ubiU8 *GLI_g_p_ucRainVertices;
extern ubiU8 *GLI_g_p_ucRainCurrentVertex;
extern ubiS8 GLI_g_cCurrentGeometricArray;
extern IDirect3DVertexBuffer8 *GLI_g_a2_p_stGeometricArrayVB[2];
extern void *GLI_g_a2_p_vGeometricArrayCopy[2];
extern ubiS32 GLI_g_a2_lGeometricArraySize[2];
extern R3_uintptr_t GLI_g_ulWorldSpriteTexture;   /* adresse de la texture des sprites du monde
                                                       * EN: address of the world sprite texture */
extern GLI_tdstD3DMatrix GLI_DX8_g_stIdentityMatrix;
extern char GAM_g_szRootDirectory[];   /* répertoire racine du jeu ou du CD (chaîne ; supposé)
                                        * EN: root directory of the game or CD (string; assumed) */
extern char GLI_g_szSnapShotExtension[];
extern ubiU8 GLI_g_bSinusTableNotComputed;

/* Fonctions d'autres modules (ou de GLI) pas encore recompilées
 * EN: Functions of other modules (or of GLI) not yet rewritten */
void GLI_vEndWorldSprites(void);
ubiU8 FIL_fn_bIsFileExist(char *szFileName);
void GAM_fn_vEnterTransitionCriticalSection(void);
void GAM_fn_vLeaveTransitionCriticalSection(void);
ACP_tdxBool WAT_bTestCaps(void *p_vCaps);
ACP_tdxBool HEA_bTestCaps(void *p_vCaps);
FIL_tdstConcatFile *FIL_fn_vOpenConcatFile(char *szName);
ubiS32 Erm_fn_iMessageBox(char *szText, char *szTitle, ubiU32 ulStyle);
ubiU8 fn_bDoTransition(void);
void WaterFx_vDesinit(void);
void GrassFx_vDesinit(void);
void FireFx_vDesinit(void);
void MAIN_fn_vTreatWindowsMessages(void);
void MAIN_fn_vCheckForEvent(void);
ubiS16 fn_hGetGLDDevice(ubiU32 ulIndex);
ACP_tdxBool GLD_bFlipDeviceWithSynchro(ubiS16 hDev, GLD_tdeSynchro eSynchro);
void GLI_fn_vBlitSurfaceForBlitInBackBuffer(void *p_vSurface, ubiU32 ulWidth, ubiU32 ulHeight, ubiU32 ulDstRight,
                                            ubiU32 ulDstLeft, ubiU32 ulDstBottom, ubiU32 ulDstTop, ubiU8 bFlag);
void GLI_vDoTransparentTextureSelectionForSpritegen(void);
void GAM_fn_vPushAllocMode(ubiS32 eMode);
void GAM_fn_vPopAllocMode(void);
ACP_tdxBool WAT_bIsWaterMaterial(GEO_tdstElementIndexedTriangles *p_stElement);
void WAT_vClose(void);
ACP_tdxBool HEA_bIsHeatMaterial(GEO_tdstElementIndexedTriangles *p_stElement);
void HEA_vClose(void);
ubiU8 GLI_DX8_bPrepareDuplicateVertexBufferForIndexedTriangleElement(GEO_tdstGeometricObject *p_stObj,
                                                                     IDirect3DVertexBuffer8 **p_p_stVertexBuffer,
                                                                     ubiU32 **p_p_ulData);
ubiU8 GLI_DX8_bDuplicateVertexBufferForIndexedTriangleElement(GEO_tdstGeometricObject *p_stDst,
                                                              GEO_tdstGeometricObject *p_stSrc, ubiS16 xElement,
                                                              IDirect3DVertexBuffer8 *p_stVertexBuffer,
                                                              ubiU32 *p_ulData, ubiU32 *p_ulOffset);
void GLI_vUpdateVertexBufferForShadowVol(IDirect3DVertexBuffer8 *p_stVertexBuffer, MTH3D_tdstVector *d_stVertices,
                                         ubiU32 ulNbVertices);
void FIL_fn_vSaveBMPInFile(char *szFileName, GLI_tdstPicture *p_stPicture);
void FIL_fn_vSaveJPGInFile(char *szFileName, GLI_tdstPicture *p_stPicture);
void FIL_fn_vSavePNGInFile(char *szFileName, GLI_tdstPicture *p_stPicture);
void FIL_fn_vSaveGFInFile(char *szFileName, GLI_tdstPicture *p_stPicture);

/* Texture Direct3D associée à une texture du moteur (champ p_stSpecParam)
 * EN: Direct3D texture associated with an engine texture (p_stSpecParam field) */
#define GLI_M_p_stDX8Texture(p_stTexture) (*(IDirect3DTexture8 **)&(p_stTexture)->p_stSpecParam)

/* ==== Erreurs, capacités, réglages =======================================================================
 * EN: ==== Errors, capabilities, settings ===================================================================== */

/* 0xff050 : texte de l'erreur Direct3D (rangé dans un tampon global, non affiché)
 * EN: Direct3D error text (stored in a global buffer, not displayed) */
void GLI_DRV_fn_vDX8Error(ubiS32 hResult)
{
    D3DXGetErrorStringA(hResult, GLI_DX8_g_szErrorString, GLI_C_ulDX8ErrorStringSize);
}

/* 0xffd40 : transformation et éclairage par le matériel demandés | EN: hardware transform and lighting requested */
ubiS8 GLIDX8_fnc_IsTnLHardware(void)
{
    return (ubiS8)GLI_g_stDisplayModeConfig.bTnLWanted;
}

/* 0xec060 : le format de texture est-il accepté par l'adaptateur ?
 * EN: is the texture format accepted by the adapter? */
ubiU8 GLI_fn_bIsPixelFormatAvailable(ubiU32 eFormat)
{
    return IDirect3D8_CheckDeviceFormat(GLI_DX8_g_p_stD3D, GLI_g_stDisplayModeConfig.lAdapter, D3DDEVTYPE_HAL,
                                        GLI_DX8_g_eAdapterFormat, 0, D3DRTYPE_TEXTURE, eFormat) == D3D_OK;
}

/* 0xffee0 : identifiant de l'adaptateur (GUID) lu dans une chaîne « XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX »
 * EN: adapter identifier (GUID) read from a "XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX" string */
void GLI_fn_vSetAdapterIdentifierByName(char *szName)
{
    ubiU32 ulData1, ulData2, ulData3, a8_ulData4[8];
    GLI_tdstGUID *p_stId = &GLI_g_stDisplayModeConfig.stAdapterIdentifier;
    ubiS32 i;

    sscanf(szName, "%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X", &ulData1, &ulData2, &ulData3, &a8_ulData4[0], &a8_ulData4[1],
           &a8_ulData4[2], &a8_ulData4[3], &a8_ulData4[4], &a8_ulData4[5], &a8_ulData4[6], &a8_ulData4[7]);
    p_stId->uwData2 = (ubiU16)ulData2;
    p_stId->uwData3 = (ubiU16)ulData3;
    p_stId->ulData1 = ulData1;
    for (i = 0; i < 8; i++)
        p_stId->a8_ucData4[i] = (ubiU8)a8_ulData4[i];
}

/* 0xff0b0 : filtrage entre niveaux de mip-map : linéaire en mode trilinéaire, sinon au plus proche
 * EN: filtering between mip-map levels: linear in trilinear mode, otherwise nearest */
void GLI_DRV_fn_vSetMipMapOn(void)
{
    if (GLI_g_stDisplayModeConfig.bTriLinearWanted != 0)
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
    else
        IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_MIPFILTER, D3DTEXF_POINT);
}

/* 0xff160 */
void GLI_DRV_fn_vSetMipMapOff(void)
{
    IDirect3DDevice8_SetTextureStageState(GLI_DX8_g_p_stDevice, 0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
}

/* 0xff350 : la capture d'écran « SnapShot\<nom>.<extension> » existe-t-elle ?
 * EN: does the screenshot "SnapShot\<nom>.<extension>" exist? */
ubiU8 GLI_IsThisPictureExist(char *szName)
{
    char szPath[256];

    sprintf(szPath, "%s%s.%s", "SnapShot\\", szName, GLI_g_szSnapShotExtension);
    return FIL_fn_bIsFileExist(szPath) != 0;
}

/* 0x1200e0 : supprime le nuanceur de sommets du pilote (GLI_g_bDriverIsOpen en est la poignée)
 * EN: delete the driver's vertex shader (GLI_g_bDriverIsOpen is its handle) */
void GLI_vCleanAllSpecificData(void)
{
    if (GLI_g_bDriverIsOpen != 0) {
        IDirect3DDevice8_DeleteVertexShader(GLI_DX8_g_p_stDevice, (ubiU32)GLI_g_bDriverIsOpen);
        GLI_g_bDriverIsOpen = 0;
    }
}

/* ==== Scène, profondeur, découpe =========================================================================
 * EN: ==== Scene, depth, clipping ============================================================================= */

/* 0xfb200 : début de scène : écriture dans le tampon de profondeur rétablie
 * EN: scene start: depth buffer writes restored */
ACP_tdxBool GLI_DRV_bBeginScene(void)
{
    if (GLI_DX8_g_stRenderStates.ulZWriteEnable != 1) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZWRITEENABLE, 1);
        GLI_DX8_g_stRenderStates.ulZWriteEnable = 1;
    }
    GLI_DX8_g_ucSceneMarker = 255;
    return 1;
}

/* 0x10f840 : rétablit le test de profondeur mémorisé par GLI_vDisableDepthTest
 * EN: restore the depth test saved by GLI_vDisableDepthTest */
void GLI_vEnableDepthTest(void)
{
    GLI_vEndWorldSprites();
    if (GLI_DX8_g_stRenderStates.ulZEnable != GLI_DX8_g_ulSavedZEnable) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZENABLE, GLI_DX8_g_ulSavedZEnable);
        GLI_DX8_g_stRenderStates.ulZEnable = GLI_DX8_g_ulSavedZEnable;
    }
}

/* 0x10f8e0 : mémorise puis coupe le test de profondeur | EN: save then disable the depth test */
void GLI_vDisableDepthTest(void)
{
    GLI_vEndWorldSprites();
    IDirect3DDevice8_GetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZENABLE, &GLI_DX8_g_ulSavedZEnable);
    if (GLI_DX8_g_stRenderStates.ulZEnable != 0) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZENABLE, 0);
        GLI_DX8_g_stRenderStates.ulZEnable = 0;
    }
}

/* 0x115ab0 : zone de dessin Direct3D = rectangle de découpe de la fenêtre, profondeur de 0 à 1
 * EN: Direct3D drawing area = window clipping rectangle, depth from 0 to 1 */
void GLI_DRV_fn_vSetClipping(GLD_tdstViewportAttributes *p_stVpt)
{
    DX8_tdstViewport stViewport;

    stViewport.fMinZ = 0.0f;
    stViewport.fMaxZ = 1.0f;
    stViewport.ulX = p_stVpt->ulLeftInPixForClip;
    stViewport.ulY = p_stVpt->ulTopInPixForClip;
    stViewport.ulWidth = p_stVpt->ulRightInPixForClip - p_stVpt->ulLeftInPixForClip + 1;
    stViewport.ulHeight = p_stVpt->ulBottomInPixForClip - p_stVpt->ulTopInPixForClip + 1;
    IDirect3DDevice8_SetViewport(GLI_DX8_g_p_stDevice, &stViewport);
}

/* ==== Tampon stencil (volumes d'ombre) ===================================================================
 * EN: ==== Stencil buffer (shadow volumes) ==================================================================== */

/* 0x115510 */
void GLI_fn_vResetStencil(void)
{
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILENABLE, 0);
}

/* 0x115580 : stencil toujours écrit avec la valeur de référence (mélange coupé)
 * EN: stencil always written with the reference value (blending off) */
void GLI_fn_vSetStencil(void)
{
    if (GLI_DX8_g_stRenderStates.ulAlphaBlendEnable != 0) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHABLENDENABLE, 0);
        GLI_DX8_g_stRenderStates.ulAlphaBlendEnable = 0;
    }
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILENABLE, 1);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILREF, GLI_C_ulStencilShadowRef);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
}

/* 0x115680 */
void GLI_fn_vClearStencilBuffer(void)
{
    IDirect3DDevice8_Clear(GLI_DX8_g_p_stDevice, 0, NULL, D3DCLEAR_STENCIL, 0, 0.0f, GLI_C_ulStencilClearValue);
}

/* 0x114fd0 : faces arrière des volumes d'ombre : décrémentent le stencil
 * EN: back faces of the shadow volumes: decrement the stencil */
void GLI_fn_vDisplayShadowVolumeWithStencil_SetBackFaces(GLD_tdstViewportAttributes *p_stVpt)
{
    (void)p_stVpt;
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILPASS, D3DSTENCILOP_DECR);
    if (GLI_DX8_g_stRenderStates.xCullMode != (float)D3DCULL_CW) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_CULLMODE, D3DCULL_CW);
        GLI_DX8_g_stRenderStates.xCullMode = (float)D3DCULL_CW;
    }
}

/* ==== Textures de rendu et de copie =====================================================================
 * EN: ==== Render and copy textures ========================================================================== */

/* 0xee010 : fin du rendu dans une texture : retour au tampon d'image et au tampon de profondeur
 * EN: end of rendering to a texture: back to the frame buffer and the depth buffer */
void GLI_fn_vEndTextureRendering(void)
{
    IDirect3DDevice8_EndScene(GLI_DX8_g_p_stDevice);
    IDirect3DDevice8_SetRenderTarget(GLI_DX8_g_p_stDevice, GLI_DX8_g_p_stBackBuffer, GLI_DX8_g_p_stZBuffer);
    IDirect3DDevice8_BeginScene(GLI_DX8_g_p_stDevice);
}

/* 0xedec0 : libère les surfaces et la texture du rendu dans une texture
 * EN: free the surfaces and texture of render-to-texture */
void GLI_fn_vFreeTextureForRendering(void)
{
    if (GLI_DX8_g_p_stRenderTextureZBuffer != NULL) {
        IDirect3DSurface8_Release(GLI_DX8_g_p_stRenderTextureZBuffer);
        GLI_DX8_g_p_stRenderTextureZBuffer = NULL;
    }
    if (GLI_DX8_g_p_stRenderTextureSurface != NULL) {
        IDirect3DSurface8_Release(GLI_DX8_g_p_stRenderTextureSurface);
        GLI_DX8_g_p_stRenderTextureSurface = NULL;
    }
    if (GLI_g_hTextureForRendering != NULL) {
        GLI_tdstTexture *p_stTexture = (GLI_tdstTexture *)GLI_g_hTextureForRendering;

        if (GLI_M_p_stDX8Texture(p_stTexture) != NULL)
            IDirect3DTexture8_Release(GLI_M_p_stDX8Texture(p_stTexture));
        GLI_vFreeTemporaryTexture((GLI_tdstTexture *)GLI_g_hTextureForRendering);
        GLI_g_hTextureForRendering = NULL;
    }
}

/* 0xee370 */
void GLI_fn_vReleaseTextureForBlit(void)
{
    IDirect3DTexture8_Release(GLI_M_p_stDX8Texture(GLI_g_p_stTextureForBlit));
    GLI_g_p_stTextureForBlit->p_stSpecParam = NULL;
    GLI_g_p_stTextureForBlit->bIsAvailable = 0;
}

/* 0x12b480 */
void GLI_xCreateTexture(GLI_tdstTexture **p_p_stTexture)
{
    *p_p_stTexture = (GLI_tdstTexture *)HMU_fn_p_vMalloc(sizeof(GLI_tdstTexture), 0);
    memset(*p_p_stTexture, 0, sizeof(GLI_tdstTexture));
    TEX_vSetTextureQualityLevel(*p_p_stTexture, 20);
}

/* 0x12b3c0 : texture temporaire (canal mémoire 1) de la taille donnée
 * EN: temporary texture (memory channel 1) of the given size */
GLI_tdstTexture *GLI_pstCreateTemporaryTexture(ubiU16 uwHeight, ubiU16 uwWidth)
{
    GLI_tdstTexture *p_stTexture = (GLI_tdstTexture *)HMU_fn_p_vMalloc(sizeof(GLI_tdstTexture), 1);

    memset(p_stTexture, 0, sizeof(GLI_tdstTexture));
    p_stTexture->lRealHeight = uwHeight;
    p_stTexture->lHeight = uwHeight;
    p_stTexture->lRealWidth = uwWidth;
    p_stTexture->lWidth = uwWidth;
    TEX_vSetTextureQualityLevel(p_stTexture, 20);
    return p_stTexture;
}

/* 0x12ab70 : matériau de capture d'écran et sa texture | EN: screenshot material and its texture */
void GLI_vDeleteSnapShotTexture(GLI_tdstMaterial *p_stMaterial)
{
    GLI_tdstTexture *p_stTexture = GLI_Material_fn_stGetTexture(p_stMaterial, 0);

    if (p_stTexture != NULL) {
        void *p_vBlock;

        if (GLI_M_p_stDX8Texture(p_stTexture) != NULL) {
            IDirect3DTexture8_Release(GLI_M_p_stDX8Texture(p_stTexture));
            p_stTexture->p_stSpecParam = NULL;
        }
        p_vBlock = p_stTexture;
        HMU_fn_vFree(&p_vBlock, 1);
    }
    GLI_xDeleteMaterial(p_stMaterial);
}

/* 0xfd230 : décharge les textures Direct3D du canal mémoire ucChannel
 * EN: unload the Direct3D textures of memory channel ucChannel */
void GLI_DRV_vUnLoadTexturesInChannel(ubiU8 ucChannel)
{
    ubiS32 i;

    GAM_fn_vEnterTransitionCriticalSection();
    if (GLI_DX8_g_p_stDevice != NULL)
        IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, NULL);
    GAM_fn_vLeaveTransitionCriticalSection();
    for (i = 0; i < GLI_C_lMaxTextures; i++) {
        GLI_tdstTexture *p_stTexture;
        IDirect3DTexture8 *p_stDX8Texture;

        if (GLI_g_a_ulTextureChannel[i] != ucChannel)
            continue;
        p_stTexture = GLI_g_a_p_stTextures[i];
        if (p_stTexture == NULL || p_stTexture->bIsAvailable == 0 || p_stTexture->p_stSpecParam == NULL)
            continue;
        p_stDX8Texture = GLI_M_p_stDX8Texture(p_stTexture);
        GAM_fn_vEnterTransitionCriticalSection();
        IDirect3DTexture8_Release(p_stDX8Texture);
        GAM_fn_vLeaveTransitionCriticalSection();
        p_stTexture->p_stSpecParam = NULL;
        p_stTexture->bIsAvailable = 0;
    }
}

/* ==== Lumières ===========================================================================================
 * EN: ==== Lights ============================================================================================= */

/* 0x103040 */
void GLI_vCopyLight(GLI_tdstLight *p_stDst, GLI_tdstLight *p_stSrc)
{
    R3_MemMove(p_stDst, p_stSrc, sizeof(GLI_tdstLight));
}

/* 0x103570 : même activité pour toutes les lumières (personnage) | EN: same activity for all lights (character) */
void GLI_vResetTableOfActiveLightsForChar(ubiS8 cActive)
{
    memset(GLI_g_a_ucLightActivityForChar, cActive, GLI_C_lMaxLightsInViewport);
}

/* 0x1029d0 : angles des cônes (petit, grand) et leurs tangentes de demi-angle
 * EN: cone angles (small, large) and their half-angle tangents */
void GLI_vSetLightAlphas(GLI_tdstLight *p_stLight, MTH_tdxReal xLittleAlpha, MTH_tdxReal xBigAlpha)
{
    p_stLight->xLittleAlpha = xLittleAlpha;
    p_stLight->xBigAlpha = xBigAlpha;
    p_stLight->xLittleTangent = (MTH_tdxReal)tan(0.5f * xLittleAlpha);
    p_stLight->xBigTangent = (MTH_tdxReal)tan(0.5f * xBigAlpha);
}

/* 0x102510 : la sphère de l'objet courant touche-t-elle la portée de la lumière ? (vrai si l'objet n'a pas de
 * rayon)
 * EN: does the current object's sphere touch the light's range? (true if the object has no
 * radius) */
ACP_tdxBool GLI_bIsObjectIntersectWithHotSpotLight(GLI_tdstLight *p_stLight)
{
    GLI_tdstInternalGlobalValues *p_stGlobals = GLI_BIG_GLOBALS;
    MTH4D_tdstVector *p_stPos = &p_stLight->stMatrix.stTransformMatrix.stCol_3;
    MTH_tdxReal xDX, xDY, xDZ, xDistance;

    if (p_stGlobals->xCurrentObjectRadius == 0.0f)
        return 1;
    xDY = p_stPos->xY - p_stGlobals->stCurrentObjectCenter.xY;
    xDX = p_stPos->xX - p_stGlobals->stCurrentObjectCenter.xX;
    xDZ = p_stPos->xZ - p_stGlobals->stCurrentObjectCenter.xZ;
    xDistance = (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
    return xDistance < p_stLight->xFar + GLI_BIG_GLOBALS->xCurrentObjectRadius;
}

/* 0x128870 : intensité des modificateurs (mémorisée aussi dans une globale)
 * EN: intensity of the modifiers (also stored in a global) */
void GLI_vSetModifierIntensity(ubiU32 ulIntensity, ubiU32 ulIntensity2)
{
    GLI_tdstInternalGlobalValues *p_stGlobals = GLI_BIG_GLOBALS;

    if (p_stGlobals->ulModifierIntensity == ulIntensity && p_stGlobals->ulModifierIntensity2 == ulIntensity2)
        return;
    p_stGlobals->ulModifierIntensity = ulIntensity;
    GLI_g_ulModifierIntensity = ulIntensity;
    GLI_BIG_GLOBALS->ulModifierIntensity2 = ulIntensity2;
}

/* ==== Vague 4, suite : capacités, matrices monde, fichier des textures =================================
 * EN: ==== Wave 4, continued: capabilities, world matrices, textures file ==================================== */

#define GLI_C_ulInsertCDStyle 0x40035u          /* boîte « réessayer / annuler », au premier plan
                                                 * EN: "retry / cancel" box, in the foreground */
#define GLI_C_lMessageBoxCancel 2               /* IDCANCEL */

/* 0xec110 : capacités de l'adaptateur : correction de perspective, nombre de flux, et effets disponibles (eau,
 * reflets de lumière, chaleur)
 * EN: adapter capabilities: perspective correction, number of streams, and available effects (water,
 * light reflections, heat) */
void *GLI_DX8_fn_hGetDriverCaps(void)
{
    DX8_tdstCaps stCaps;

    memset(&stCaps, 0, sizeof(stCaps));
    IDirect3D8_GetDeviceCaps(GLI_DX8_g_p_stD3D, GLI_g_stDisplayModeConfig.lAdapter, D3DDEVTYPE_HAL, &stCaps);
    GLI_DX8_g_stDriverInfo.ulMaxStreams = stCaps.ulMaxStreams;
    if (stCaps.ulTextureCaps & D3DPTEXTURECAPS_PERSPECTIVE)
        GLI_DX8_g_stDriverInfo.ulCapsFlags |= GLI_C_ulDriverCapsPerspective;
    if (!WAT_bTestCaps(&stCaps))
        GLI_vSetSFXOption(GLI_C_ulSFXWater, 0);
    if (GLI_DX8_g_bReflectionCapsTested == 0) {
        GLI_DX8_g_bReflectionCapsTested = 1;
        GLI_DX8_g_bLightReflectionCaps = stCaps.ulTextureOpCaps & D3DTEXOPCAPS_DISABLE;
    }
    if (GLI_DX8_g_bLightReflectionCaps == 0)
        GLI_vSetSFXOption(GLI_C_ulSFXLightReflection, 0);
    HEA_bTestCaps(&stCaps);
    return NULL;
}

/* 0x1167c0 : enregistre une matrice monde (l'identité si p_stMatrix est nul) dans les blocs de la liste de tri ;
 * un bloc plein passe au suivant, alloué au besoin
 * EN: record a world matrix (identity if p_stMatrix is null) in the sort list blocks;
 * a full block moves to the next, allocated as needed */
void GLI_DX8_vRegisterD3DWorldMatrix(GLI_tdstD3DMatrix *p_stMatrix)
{
    GLI_tdstZListe *p_stList = GLI_BIG_GLOBALS->p_stZList;

    if (p_stMatrix == NULL)
        p_stMatrix = &GLI_DX8_g_stIdentityMatrix;
    if (p_stList->ulNbMatricesInBlock == GLI_C_lMatricesPerBlock) {
        GLI_tdstD3DMatrixBlock *p_stNext;

        if (p_stList->ulCurrentMatrixBlock == p_stList->ulNbMatrixBlocks) {
            p_stList->p_stCurrentMatrixBlock->p_stNext =
                (GLI_tdstD3DMatrixBlock *)HMU_fn_p_vMalloc(sizeof(GLI_tdstD3DMatrixBlock), 1);
            p_stList->p_stCurrentMatrixBlock->p_stNext->p_stNext = NULL;
            p_stList->ulNbMatrixBlocks++;
        }
        p_stNext = p_stList->p_stCurrentMatrixBlock->p_stNext;
        p_stList->p_stCurrentMatrixBlock = p_stNext;
        p_stList->ulCurrentMatrixBlock++;
        p_stList->p_stCurrentMatrix = p_stNext->a_stMatrices;
        p_stList->ulNbMatricesInBlock = 0;
    } else {
        p_stList->p_stCurrentMatrix++;
    }
    R3_MemMove(p_stList->p_stCurrentMatrix, p_stMatrix, sizeof(GLI_tdstD3DMatrix));
    p_stList->ulNbMatricesInBlock++;
}

/* 0x12b570 : ouvre le fichier concaténé des textures ; à défaut, le cherche sur le CD (« <CD>\<nom> ») et
 * réclame le CD jusqu'à l'obtenir (annuler : fin du programme). szName est modifié puis rétabli.
 * EN: open the concatenated textures file; failing that, look for it on the CD ("<CD>\<nom>") and
 * ask for the CD until it is obtained (cancel: end of the program). szName is modified then restored. */
void GLI_fn_vOpenBigFileTextures(char *szName)
{
    char szSavedName[280];

    GAM_fn_vEnterTransitionCriticalSection();
    GLI_g_p_stBigFileTextures = FIL_fn_vOpenConcatFile(szName);
    if (GLI_g_p_stBigFileTextures == NULL) {
        strcpy(szSavedName, szName);
        sprintf(szName, "%s\\%s", GAM_g_szRootDirectory, szSavedName);
        GLI_g_p_stBigFileTextures = FIL_fn_vOpenConcatFile(szName);
#ifdef R3_NATIVE
        /* portage : pas de CD à réclamer ; message, puis fin | EN: port: no CD to ask for; message, then end */
        if (GLI_g_p_stBigFileTextures == NULL)
            R3_vFatalMissingDataFile(szName);
#endif
        while (GLI_g_p_stBigFileTextures == NULL) {
            if (Erm_fn_iMessageBox((char *)"Please insert the CD", (char *)"Please insert the CD", GLI_C_ulInsertCDStyle) ==
                GLI_C_lMessageBoxCancel)
                exit(-1);
            GLI_g_p_stBigFileTextures = FIL_fn_vOpenConcatFile(szName);
        }
        strcpy(szName, szSavedName);
    }
    GAM_fn_vLeaveTransitionCriticalSection();
}

/* ==== Effacements, capture d'écran =======================================================================
 * EN: ==== Clears, screenshot ================================================================================= */

#define GLI_C_ulAllColorChannels 7              /* D3DCOLORWRITEENABLE_RED | GREEN | BLUE */

/* Écriture des composantes rouge, vert, bleu rétablie après un effacement
 * EN: Writing of the red, green, blue components restored after a clear */
static void GLI_fn_vRestoreColorWrite(void)
{
    if (GLI_DX8_g_stRenderStates.ulColorWriteEnable != GLI_C_ulAllColorChannels) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_COLORWRITEENABLE, GLI_C_ulAllColorChannels);
        GLI_DX8_g_stRenderStates.ulColorWriteEnable = GLI_C_ulAllColorChannels;
    }
}

/* 0x100d10 : efface le tampon de profondeur (et le stencil s'il existe) ; la région demandée est ignorée
 * EN: clear the depth buffer (and the stencil if it exists); the requested region is ignored */
void GLI_ClearZBufferRegion(ubiS32 lLeft, ubiS32 lTop, ubiS32 lRight, ubiS32 lBottom)
{
    (void)lLeft;
    (void)lTop;
    (void)lRight;
    (void)lBottom;
    if (!GLI_xIsGliInit())
        return;
    IDirect3DDevice8_Clear(GLI_DX8_g_p_stDevice, 0, NULL,
                           (GLI_g_bStencilAvailable != 0 ? D3DCLEAR_STENCIL : 0) | D3DCLEAR_ZBUFFER, 0, 1.0f,
                           GLI_C_ulStencilClearValue);
    GLI_fn_vRestoreColorWrite();
}

/* 0x100e00 : efface le tampon de profondeur et/ou l'image (couleur ARGB passée en ABGR sans alpha), et le stencil
 * s'il existe
 * EN: clear the depth buffer and/or the image (ARGB color passed as ABGR without alpha), and the stencil
 * if it exists */
void GLI_DRV_vClearDevice(ubiS32 bZBuffer, ubiS32 bColor, ubiU32 ulColor)
{
    ubiU32 ulFlags, ulSwappedColor;

    if (!GLI_xIsGliInit())
        return;
    ulSwappedColor = (ulColor & 0x0000FF00u) | ((ulColor >> 16) & 0x000000FFu) | ((ulColor << 16) & 0x00FF0000u);
    ulFlags = (bZBuffer != 0 ? D3DCLEAR_ZBUFFER : 0) | (bColor != 0 ? D3DCLEAR_TARGET : 0);
    ulFlags |= GLI_g_bStencilAvailable != 0 ? D3DCLEAR_STENCIL : 0;
    IDirect3DDevice8_Clear(GLI_DX8_g_p_stDevice, 0, NULL, ulFlags, ulSwappedColor, 1.0f, GLI_C_ulStencilClearValue);
    GLI_fn_vRestoreColorWrite();
}

/* 0xff230 : enregistre l'image capturée dans « SnapShot\<nom>.<extension> », au format de l'extension
 * EN: save the captured image in "SnapShot\<nom>.<extension>", in the format of the extension */
void GLI_vSavePicture(char *szName)
{
    char szPath[256];

    sprintf(szPath, "%s%s.%s", "SnapShot\\", szName, GLI_g_szSnapShotExtension);
    if (stricmp(GLI_g_szSnapShotExtension, "Bmp") == 0)
        FIL_fn_vSaveBMPInFile(szPath, &GLI_g_stPicture);
    else if (stricmp(GLI_g_szSnapShotExtension, "Jpg") == 0)
        FIL_fn_vSaveJPGInFile(szPath, &GLI_g_stPicture);
    else if (stricmp(GLI_g_szSnapShotExtension, "Png") == 0)
        FIL_fn_vSavePNGInFile(szPath, &GLI_g_stPicture);
    else if (stricmp(GLI_g_szSnapShotExtension, "Gf") == 0)
        FIL_fn_vSaveGFInFile(szPath, &GLI_g_stPicture);
}

/* ==== Fin du pilote, objets, pluie, volumes d'ombre =====================================================
 * EN: ==== Driver shutdown, objects, rain, shadow volumes ==================================================== */

#define GLI_C_ulRainVertexSize 24               /* position, couleur, coordonnées de texture
                                                 * EN: position, color, texture coordinates */
#define GLI_C_ulRainFVF 0x142u                  /* D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 */
#define D3DPT_TRIANGLELIST 4
#define D3DLOCK_DISCARD 0x2000u

/* Copie à la façon de CodeWarrior : tailles 1, 2, 4 et 8 en une lecture, les autres par BlockMoveData
 * EN: CodeWarrior-style copy: sizes 1, 2, 4 and 8 in a single read, the others through BlockMoveData */
static void GLI_fn_vCopyBlock(void *p_vDst, const void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1: *(ubiU8 *)p_vDst = *(const ubiU8 *)p_vSrc; break;
    case 2: *(ubiU16 *)p_vDst = *(const ubiU16 *)p_vSrc; break;
    case 4: *(ubiU32 *)p_vDst = *(const ubiU32 *)p_vSrc; break;
    case 8:
        ((ubiU32 *)p_vDst)[0] = ((const ubiU32 *)p_vSrc)[0];
        ((ubiU32 *)p_vDst)[1] = ((const ubiU32 *)p_vSrc)[1];
        break;
    default: R3_MemMove(p_vDst, p_vSrc, (R3_size_t)lSize); break;
    }
}

/* 0x101260 : fin de scène, libération du tampon d'image, des textures posées, du périphérique et de Direct3D.
 * Rend le compte de références laissé par la dernière libération.
 * EN: end of scene, release of the frame buffer, of the set textures, of the device and of Direct3D.
 * Returns the reference count left by the last release. */
ubiU32 GLI_fn_hRelease3DEnvironment(void)
{
    if (GLI_DX8_g_p_stDevice != NULL)
        IDirect3DDevice8_EndScene(GLI_DX8_g_p_stDevice);
    if (GLI_DX8_g_p_stBackBuffer != NULL) {
        IDirect3DSurface8_Release(GLI_DX8_g_p_stBackBuffer);
        GLI_DX8_g_p_stBackBuffer = NULL;
    }
    if (GLI_DX8_g_stTextureStages.a_stStages[1].p_stTexture != NULL) {
        IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 1, NULL);
        GLI_DX8_g_stTextureStages.a_stStages[1].p_stTexture = NULL;
    }
    if (GLI_DX8_g_stTextureStages.a_stStages[0].p_stTexture != NULL) {
        IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, NULL);
        GLI_DX8_g_stTextureStages.a_stStages[0].p_stTexture = NULL;
    }
    IDirect3DDevice8_Release(GLI_DX8_g_p_stDevice);
    return IDirect3D8_Release(GLI_DX8_g_p_stD3D);
}

/* 0x100340 : avant la fin du niveau : flux de sommets détachés, tampons des objets libérés (sauf ceux du bloc
 * de transition gardés pour la transition en cours), puis fin des effets eau, herbe, feu
 * EN: before the level ends: vertex streams detached, object buffers freed (except those of the transition
 * block kept for the transition in progress), then end of the water, grass, fire effects */
void GLI_fn_vHandleArrayOfGeometricBeforeEnding(void)
{
    GEO_tdstGeometricObject **p_p_stObj = GLI_g_d_p_stTransitionObjects;
    GEO_tdstGeometricObject **p_p_stEnd = GLI_g_d_p_stTransitionObjects + GLI_g_lNbTransitionObjects;
    ubiS32 i;

    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, NULL, 0);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 1, NULL, 0);
    for (i = 0; (R3_size_t)p_p_stObj < (R3_size_t)p_p_stEnd; p_p_stObj++, i++) {
        if ((ubiU8)fn_bLevelHasTransitionMemory() != 0 && GLI_g_d_ucTransitionObjectsFlags[i] != 0 &&
            fn_bDoTransition() != 0)
            continue;
        if (*p_p_stObj != NULL)
            GLI_DRV_vFreeVertexBuffersForElementsInObject(*p_p_stObj, 1);
    }
    WaterFx_vDesinit();
    GrassFx_vDesinit();
    FireFx_vDesinit();
}

/* 0x111e60 : fin du dessin de la pluie : tampon de sommets rendu, gouttes (quads) dessinées s'il y en a
 * EN: end of rain drawing: vertex buffer returned, drops (quads) drawn if there are any */
#ifdef R3_NATIVE
void R3D_vRainDrawn(ubiU32 ulNbDrops);    /* port/glue/d3d8.c : intensité de la pluie (gouttes sur l'objectif)
                                           * EN: port/glue/d3d8.c: rain intensity (drops on the lens) */
#define GLI_M_vRainDrawn(ulNb) R3D_vRainDrawn(ulNb)
#else
#define GLI_M_vRainDrawn(ulNb)
#endif
void GLI_v_StopDrawingRain(GLD_tdstViewportAttributes *p_stVpt)
{
    (void)p_stVpt;
    GLI_M_vRainDrawn(GLI_g_ulNbRainVertices >> 2);
    if (GLI_g_ulNbRainVertices == 0) {
        IDirect3DVertexBuffer8_Unlock(GLI_g_p_stRainVertexBuffer);
        return;
    }
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stRainVertexBuffer);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stRainVertexBuffer, GLI_C_ulRainVertexSize);
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, 0);
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulRainFVF);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, GLI_g_ulNbRainVertices, 0,
                                          GLI_g_ulNbRainVertices >> 1);
    GLI_g_ulNbRainVertices = 0;
}

/* 0x11a180 : recopie les triangles (index 16 bits) dans le tampon d'index des volumes d'ombre
 * EN: copy the triangles (16-bit indices) into the shadow volume index buffer */
void GLI_vUpdateIndexBufferForShadowVol(IDirect3DIndexBuffer8 *p_stIndexBuffer, GEO_tdstTripledIndex *d_stTriangles,
                                        ubiU32 ulNbTriangles)
{
    ubiU8 *p_ucData;
    DX8_HRESULT hResult = IDirect3DIndexBuffer8_Lock(p_stIndexBuffer, 0, 0, &p_ucData, D3DLOCK_DISCARD);

    if (hResult < 0) {
        GLI_DRV_fn_vDX8Error(hResult);
        return;
    }
    GLI_fn_vCopyBlock(p_ucData, d_stTriangles, (ubiS32)(ulNbTriangles * sizeof(GEO_tdstTripledIndex)));
    hResult = IDirect3DIndexBuffer8_Unlock(p_stIndexBuffer);
    if (hResult < 0)
        GLI_DRV_fn_vDX8Error(hResult);
}

/* 0x11a300 0x11a7d0 (GLI_DX8_vFreeVertexBufferForShadowVol, même code) : libère le tampon
 * EN: (GLI_DX8_vFreeVertexBufferForShadowVol, same code): free the buffer */
void GLI_DX8_vFreeIndexBufferForShadowVol(IDirect3DIndexBuffer8 *p_stIndexBuffer)
{
    IDirect3DIndexBuffer8_Release(p_stIndexBuffer);
}

/* 0x11a390 : tampon d'index (16 bits) pour ulNbTriangles triangles de volumes d'ombre (NULL en cas d'échec)
 * EN: index buffer (16 bits) for ulNbTriangles shadow volume triangles (NULL on failure) */
IDirect3DIndexBuffer8 *GLI_lpCreateIndexBufferForShadowVol(ubiU32 ulNbTriangles)
{
    IDirect3DIndexBuffer8 *p_stIndexBuffer;
    ubiU32 ulUsage = 0x200;                     /* D3DUSAGE_WRITEONLY */
    DX8_HRESULT hResult;

    if (!GLIDX8_fnc_IsTnLHardware())     /* traitement logiciel des sommets sans T&L matériel
                                          * EN: software vertex processing without hardware T&L */
        ulUsage |= 0x10;                        /* D3DUSAGE_SOFTWAREPROCESSING */
    hResult = IDirect3DDevice8_CreateIndexBuffer(GLI_DX8_g_p_stDevice, ulNbTriangles * sizeof(GEO_tdstTripledIndex),
                                                 ulUsage, 101 /* D3DFMT_INDEX16 */, 2 /* D3DPOOL_SYSTEMMEM */,
                                                 &p_stIndexBuffer);
    if (hResult < 0) {
        GLI_DRV_fn_vDX8Error(hResult);
        return NULL;
    }
    return p_stIndexBuffer;
}

/* 0x11a860 : tampon de sommets (positions seules) pour ulNbVertices sommets de volumes d'ombre
 * EN: vertex buffer (positions only) for ulNbVertices shadow volume vertices */
IDirect3DVertexBuffer8 *GLI_lpCreateVertexBufferForShadowVol(ubiU32 ulNbVertices)
{
    IDirect3DVertexBuffer8 *p_stVertexBuffer;
    ubiU32 ulUsage = 0x208;                     /* D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC */
    DX8_HRESULT hResult;

    if (!GLIDX8_fnc_IsTnLHardware())     /* traitement logiciel des sommets sans T&L matériel
                                          * EN: software vertex processing without hardware T&L */
        ulUsage |= 0x10;                        /* D3DUSAGE_SOFTWAREPROCESSING */
    hResult = IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice, ulNbVertices * sizeof(MTH3D_tdstVector),
                                                  ulUsage, 2 /* D3DFVF_XYZ */, 0 /* D3DPOOL_DEFAULT */,
                                                  &p_stVertexBuffer);
    if (hResult < 0) {
        GLI_DRV_fn_vDX8Error(hResult);
        return NULL;
    }
    return p_stVertexBuffer;
}

/* ==== Volumes d'ombre au stencil, moteur de sprites ======================================================
 * EN: ==== Stencil shadow volumes, sprite engine ============================================================== */

#define GLI_C_ulShadowVolumeBufferSize 5000     /* sommets / triangles des tampons de volumes d'ombre
                                                 * EN: vertices / triangles of the shadow volume buffers */
#define GLI_C_ulStencilShadowDrawRef 126
#define D3DBLEND_ZERO 1
#define D3DBLEND_ONE 2
#define D3DCMP_GREATEREQUAL 7
#define D3DSTENCILOP_KEEP 1
#define D3DSHADE_GOURAUD 2

/* 0x114e20 : dessin des volumes d'ombre dans le stencil seulement (ni profondeur ni couleur écrites)
 * EN: drawing of shadow volumes into the stencil only (neither depth nor color written) */
void GLI_fn_vDisplayShadowVolumeWithStencil_SetDrawing(GLD_tdstViewportAttributes *p_stVpt)
{
    (void)p_stVpt;
    if (GLI_DX8_g_stRenderStates.ulZWriteEnable != 0) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZWRITEENABLE, 0);
        GLI_DX8_g_stRenderStates.ulZWriteEnable = 0;
    }
    if (GLI_DX8_g_stRenderStates.ulAlphaBlendEnable != 1) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHABLENDENABLE, 1);
        GLI_DX8_g_stRenderStates.ulAlphaBlendEnable = 1;
    }
    if (GLI_DX8_g_stRenderStates.ulSrcBlend != D3DBLEND_ZERO) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_SRCBLEND, D3DBLEND_ZERO);
        GLI_DX8_g_stRenderStates.ulSrcBlend = D3DBLEND_ZERO;
    }
    if (GLI_DX8_g_stRenderStates.ulDestBlend != D3DBLEND_ONE) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_DESTBLEND, D3DBLEND_ONE);
        GLI_DX8_g_stRenderStates.ulDestBlend = D3DBLEND_ONE;
    }
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILREF, GLI_C_ulStencilShadowDrawRef);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILFUNC, D3DCMP_GREATEREQUAL);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
}

/* 0x1153b0 : fin des volumes d'ombre : stencil coupé, profondeur écrite, mélange coupé, faces arrière cachées
 * EN: end of shadow volumes: stencil off, depth written, blending off, back faces culled */
void GLI_fn_vDisableStencil(GLD_tdstViewportAttributes *p_stVpt)
{
    (void)p_stVpt;
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILENABLE, 0);
    if (GLI_DX8_g_stRenderStates.ulZWriteEnable != 1) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZWRITEENABLE, 1);
        GLI_DX8_g_stRenderStates.ulZWriteEnable = 1;
    }
    if (GLI_DX8_g_stRenderStates.ulAlphaBlendEnable != 0) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHABLENDENABLE, 0);
        GLI_DX8_g_stRenderStates.ulAlphaBlendEnable = 0;
    }
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
    if (GLI_DX8_g_stRenderStates.xCullMode != (float)D3DCULL_CCW) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_CULLMODE, D3DCULL_CCW);
        GLI_DX8_g_stRenderStates.xCullMode = (float)D3DCULL_CCW;
    }
}

/* 0x115850 : dessine un volume d'ombre (triangles indexés) avec sa matrice monde ; les tampons sont créés au
 * premier appel et ne sont remplis que si le volume y tient
 * EN: draw a shadow volume (indexed triangles) with its world matrix; the buffers are created on the
 * first call and are only filled if the volume fits in them */
void GLI_fn_vDrawShadowVolumePrimitive(MTH4D_tdstMatrix *p_stMatrix, MTH3D_tdstVector *d_stVertices,
                                       ubiU32 ulNbVertices, void *d_stTriangles, ubiU32 ulNbTriangles)
{
    if (GLI_g_p_stVertexBufferForShadowVol == NULL)
        GLI_g_p_stVertexBufferForShadowVol = GLI_lpCreateVertexBufferForShadowVol(GLI_C_ulShadowVolumeBufferSize);
    if (ulNbVertices < GLI_C_ulShadowVolumeBufferSize)
        GLI_vUpdateVertexBufferForShadowVol((IDirect3DVertexBuffer8 *)GLI_g_p_stVertexBufferForShadowVol, d_stVertices,
                                            ulNbVertices);
    if (GLI_g_p_stIndexBufferForShadowVol == NULL)
        GLI_g_p_stIndexBufferForShadowVol = GLI_lpCreateIndexBufferForShadowVol(GLI_C_ulShadowVolumeBufferSize);
    if (ulNbTriangles < GLI_C_ulShadowVolumeBufferSize)
        GLI_vUpdateIndexBufferForShadowVol((IDirect3DIndexBuffer8 *)GLI_g_p_stIndexBufferForShadowVol,
                                           (GEO_tdstTripledIndex *)d_stTriangles, ulNbTriangles);
    IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, p_stMatrix);
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, 2 /* D3DFVF_XYZ */);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0,
                                     (IDirect3DVertexBuffer8 *)GLI_g_p_stVertexBufferForShadowVol,
                                     sizeof(MTH3D_tdstVector));
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, (IDirect3DIndexBuffer8 *)GLI_g_p_stIndexBufferForShadowVol, 0);
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, ulNbVertices, 0,
                                          ulNbTriangles);
}

/* 0x10f230 : libère les tampons du moteur de sprites et remet ses compteurs à zéro
 * EN: free the sprite engine buffers and reset its counters to zero */
void GLI_DX8_DesInitSpriteEngine(void)
{
    IDirect3DVertexBuffer8_Release(GLI_g_p_stSpriteVertexBuffer);
    GLI_g_p_vSpriteVertices = NULL;
    IDirect3DVertexBuffer8_Release(GLI_g_p_stSprite2VertexBuffer);
    GLI_g_p_vSprite2Vertices = NULL;
    IDirect3DVertexBuffer8_Release(GLI_g_p_stVB3DVertexBuffer);
    GLI_g_d_stVB3D = NULL;
    if (GLI_g_p_stRainVertexBuffer != NULL) {
        IDirect3DVertexBuffer8_Release(GLI_g_p_stRainVertexBuffer);
        GLI_g_p_stRainVertexBuffer = NULL;
    }
    if (GLI_g_p_stQuadIndexBuffer != NULL) {
        IDirect3DIndexBuffer8_Release(GLI_g_p_stQuadIndexBuffer);
        GLI_g_p_stQuadIndexBuffer = NULL;
    }
    GLI_g_lNbVerticesInVB3D = 0;
    GLI_g_ulNbSpriteVertices = 0;
    GLI_g_lFirstUndrawnVertexInVB3D = 0;
    GLI_g_ulNbRainVertices = 0;
    GLI_g_p_stWorldSpriteMaterial = NULL;
    GLI_g_ulWorldSpriteTexture = 0;
}

#define GLI_C_ulMaxVB3DVertices 4000          /* tampon 3D des sprites du monde | EN: 3D buffer of world sprites */
#define GLI_C_ulMaxSprite2Vertices 64           /* second tampon de sprites | EN: second sprite buffer */
#define GLI_C_ulSprite2DFVF 0x144u              /* D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1 */
#define GLI_C_ulVertex3DFVFDx8 0x142u           /* D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 */

#define GLI_C_ulNbSpriteQuads 1000             /* quads du tampon d'index créé ici
                                                * EN: quads of the index buffer created here */

extern ubiU32 GLI_g_ulNbSprite2Vertices;

IDirect3DIndexBuffer8 *GLI_lpCreateVertexBufferIndexArrayForSpriteGenQuads(ubiU32 ulNbQuads);

/* 0x10f380 : crée les tampons du moteur de sprites (sommets 3D, sprites 2D, second tampon de sprites), remet les
 * compteurs à zéro, initialise profondeur et 1/w des 1000 sommets de sprites 2D ; tampon d'index des quads créé au
 * besoin. Arrêt à la première erreur.
 * EN: create the sprite engine buffers (3D vertices, 2D sprites, second sprite buffer), reset the
 * counters to zero, initialize depth and 1/w of the 1000 2D sprite vertices; quad index buffer created as
 * needed. Stops at the first error. */
void GLI_DX8_InitSpriteEngine(void)
{
    ubiU32 ulUsage = 0x208;                     /* D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC */
    IDirect3DVertexBuffer8 *p_stSpriteBuffer;
    DX8_HRESULT hResult;
    ubiU32 i;

    if (!GLIDX8_fnc_IsTnLHardware())     /* traitement logiciel des sommets sans T&L matériel
                                          * EN: software vertex processing without hardware T&L */
        ulUsage |= 0x10;                        /* D3DUSAGE_SOFTWAREPROCESSING */
    hResult = IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice,
                                                  GLI_C_ulMaxVB3DVertices * sizeof(GLI_tdstVertex3D), ulUsage,
                                                  GLI_C_ulVertex3DFVFDx8, 0, &GLI_g_p_stVB3DVertexBuffer);
    if (hResult < 0) {
        GLI_DRV_fn_vDX8Error(hResult);
        return;
    }
    hResult = IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice,
                                                  GLI_C_ulMaxVB3DVertices * sizeof(GLI_tdstSpriteVertex), ulUsage,
                                                  GLI_C_ulSprite2DFVF, 0, &GLI_g_p_stSpriteVertexBuffer);
    if (hResult < 0) {
        GLI_DRV_fn_vDX8Error(hResult);
        return;
    }
    hResult = IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice,
                                                  GLI_C_ulMaxSprite2Vertices * sizeof(GLI_tdstSpriteVertex), ulUsage,
                                                  GLI_C_ulSprite2DFVF, 0, &GLI_g_p_stSprite2VertexBuffer);
    if (hResult < 0) {
        GLI_DRV_fn_vDX8Error(hResult);
        return;
    }
    p_stSpriteBuffer = GLI_g_p_stSpriteVertexBuffer;
    GLI_g_lNbVerticesInVB3D = 0;
    GLI_g_ulNbSpriteVertices = 0;
    GLI_g_ulNbSprite2Vertices = 0;
    GLI_g_lFirstUndrawnVertexInVB3D = 0;
    if (p_stSpriteBuffer == NULL) {
        GLI_g_p_vSpriteVertices = NULL;
        return;
    }
    if (IDirect3DVertexBuffer8_Lock(p_stSpriteBuffer, 0, 0, (ubiU8 **)&GLI_g_p_vSpriteVertices, D3DLOCK_NOOVERWRITE)
        < 0) {
        GLI_g_p_vSpriteVertices = NULL;
        return;
    }
    for (i = 0; i < GLI_C_ulMaxSpriteVertices; i++) {
        GLI_g_p_vSpriteVertices[i].fZ = 0.0f;
        GLI_g_p_vSpriteVertices[i].fRHW = 0.99999f;
    }
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSpriteVertexBuffer);
    if (GLI_g_p_stSprite2VertexBuffer == NULL) {
        GLI_g_p_vSprite2Vertices = NULL;
        return;
    }
    if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stSprite2VertexBuffer, 0, 0, (ubiU8 **)&GLI_g_p_vSprite2Vertices,
                                    D3DLOCK_DISCARD) < 0) {
        GLI_g_p_vSprite2Vertices = NULL;
        return;
    }
    IDirect3DVertexBuffer8_Unlock(GLI_g_p_stSprite2VertexBuffer);
    if (GLI_g_p_stQuadIndexBuffer == NULL)
        GLI_g_p_stQuadIndexBuffer = GLI_lpCreateVertexBufferIndexArrayForSpriteGenQuads(GLI_C_ulNbSpriteQuads);
}

/* ==== Surfaces de copie, mode des textures, effet sinusoïdal =============================================
 * EN: ==== Copy surfaces, texture mode, sine effect ========================================================== */

#define D3DLOCK_NOSYSLOCK 0x800u
#define GL_RGBA 0x1908u
#define GL_UNSIGNED_BYTE 0x1401u
#define GL_UNSIGNED_SHORT 0x1403u
#define GL_UNPACK_ROW_LENGTH 0x0CF2u

/* D3DSURFACE_DESC : DX8_tdstSurfaceDesc (gli_dx8.h) */

static void GLI_fn_vSetPixelComponent(GLD_tdstPixelComponent *p_stComponent, ubiS32 lNbBits, ubiS32 lShift,
                                      ubiU32 ulMask)
{
    p_stComponent->lNbBits = lNbBits;
    p_stComponent->lShift = lShift;
    p_stComponent->ulMask = ulMask;
}

/* 0xeea10 : format de pixel de la texture d'une surface de copie (32 bits xRVB ou 16 bits RVB 5-6-5)
 * EN: pixel format of a copy surface texture (32-bit xRGB or 16-bit RGB 5-6-5) */
void GLI_fn_vGetSurfacePixelFormat(void *p_vSurface, GLD_stPixelFormat *p_stFormat)
{
    GLI_tdstSurfaceForBlit *p_stSurface = (GLI_tdstSurfaceForBlit *)p_vSurface;
    DX8_tdstSurfaceDesc stDesc;

    IDirect3DTexture8_GetLevelDesc(p_stSurface->p_stTexture, 0, &stDesc);
    if (stDesc.eFormat == D3DFMT_X8R8G8B8) {
        p_stFormat->bHasAlpha = 1;
        p_stFormat->lBitsPerPixel = 32;
        p_stFormat->ulPixelMask = 0xFFFFFFFFu;
        p_stFormat->lBytesPerPixel = 4;
        GLI_fn_vSetPixelComponent(&p_stFormat->stRed, 8, 16, 0x00FF0000u);
        GLI_fn_vSetPixelComponent(&p_stFormat->stGreen, 8, 8, 0x0000FF00u);
        GLI_fn_vSetPixelComponent(&p_stFormat->stBlue, 8, 0, 0x000000FFu);
        GLI_fn_vSetPixelComponent(&p_stFormat->stAlpha, 8, 24, 0xFF000000u);
    } else if (stDesc.eFormat == D3DFMT_R5G6B5) {
        p_stFormat->bHasAlpha = 0;
        p_stFormat->lBitsPerPixel = 16;
        p_stFormat->ulPixelMask = 0xFFFFu;
        p_stFormat->lBytesPerPixel = 2;
        GLI_fn_vSetPixelComponent(&p_stFormat->stRed, 5, 11, 0xF800u);
        GLI_fn_vSetPixelComponent(&p_stFormat->stGreen, 6, 5, 0xF7E0u);   /* sic : 0x07E0 attendu
                                                                           * EN: sic: 0x07E0 expected */
        GLI_fn_vSetPixelComponent(&p_stFormat->stBlue, 5, 0, 0x001Fu);
        GLI_fn_vSetPixelComponent(&p_stFormat->stAlpha, 0, 0, 0);
    }
}

/* 0xeecb0 : verrouille la texture de la surface ; rend l'image en mémoire (NULL si le verrouillage échoue)
 * EN: lock the surface texture; returns the image in memory (NULL if the lock fails) */
void *GLI_fn_p_vLockSurfaceForBlit(void *p_vSurface)
{
    GLI_tdstSurfaceForBlit *p_stSurface = (GLI_tdstSurfaceForBlit *)p_vSurface;
    DX8_tdstLockedRect stLocked;

    if (IDirect3DTexture8_LockRect(p_stSurface->p_stTexture, 0, &stLocked, NULL, 0x8800u) < 0)
        return NULL;
    return p_stSurface->p_vBuffer;
}

/* 0xeeba0 : recopie l'image en mémoire, mise à l'échelle, dans la texture, puis la déverrouille
 * EN: copy the in-memory image, scaled, into the texture, then unlock it */
void GLI_fn_vUnLockSurfaceForBlit(void *p_vSurface, void **p_p_vBuffer)
{
    GLI_tdstSurfaceForBlit *p_stSurface = (GLI_tdstSurfaceForBlit *)p_vSurface;
    DX8_tdstLockedRect stLocked;

    if (IDirect3DTexture8_LockRect(p_stSurface->p_stTexture, 0, &stLocked, NULL, D3DLOCK_NOSYSLOCK) < 0)
        return;
    glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    gluScaleImage(GL_RGBA, (ubiS32)p_stSurface->ulWidth, (ubiS32)p_stSurface->ulHeight,
                  p_stSurface->ulBytesPerPixel == 4 ? GL_UNSIGNED_BYTE : GL_UNSIGNED_SHORT, p_stSurface->p_vBuffer,
                  (ubiS32)p_stSurface->ulTextureWidth, (ubiS32)p_stSurface->ulTextureHeight, GL_UNSIGNED_BYTE,
                  stLocked.p_vBits);
    IDirect3DTexture8_UnlockRect(p_stSurface->p_stTexture, 0);
    *p_p_vBuffer = NULL;
}

/* 0xeed50 : libère la surface de copie (texture, image en mémoire, structure)
 * EN: free the copy surface (texture, in-memory image, structure) */
void GLI_fn_vFreeSurfaceForBlit(void **p_p_vSurface)
{
    GLI_tdstSurfaceForBlit *p_stSurface = (GLI_tdstSurfaceForBlit *)*p_p_vSurface;

    IDirect3DTexture8_Release(p_stSurface->p_stTexture);
    free(p_stSurface->p_vBuffer);
    free(p_stSurface);
    *p_p_vSurface = NULL;
}

/* 0xfd350 : décharge toutes les textures Direct3D, puis reprend le tampon d'image et rouvre la scène
 * EN: unload all Direct3D textures, then take back the frame buffer and reopen the scene */
void GLI_DRV_vUnLoadTextures(void)
{
    ubiS32 i;

    if (GLI_DX8_g_p_stDevice != NULL) {
        IDirect3DDevice8_EndScene(GLI_DX8_g_p_stDevice);
        IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, NULL);
        IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 1, NULL);
        IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 2, NULL);
    }
    for (i = 0; i < GLI_C_lMaxTextures; i++) {
        GLI_tdstTexture *p_stTexture;

        if (GLI_g_a_ulTextureChannel[i] == GLI_C_ulNoTextureChannel)
            continue;
        p_stTexture = GLI_g_a_p_stTextures[i];
        if (p_stTexture == NULL || p_stTexture->bIsAvailable == 0 || p_stTexture->p_stSpecParam == NULL)
            continue;
        IDirect3DTexture8_Release(GLI_M_p_stDX8Texture(p_stTexture));
        p_stTexture->p_stSpecParam = NULL;
        p_stTexture->bIsAvailable = 0;
    }
    IDirect3DDevice8_GetBackBuffer(GLI_DX8_g_p_stDevice, 0, 0 /* D3DBACKBUFFER_TYPE_MONO */,
                                   &GLI_DX8_g_p_stBackBuffer);
    IDirect3DDevice8_BeginScene(GLI_DX8_g_p_stDevice);
}

/* 0x12b8b0 : paramètre de chargement des textures d'après le nom du mode (mémoire vidéo ou AGP)
 * EN: texture loading parameter according to the mode name (video memory or AGP) */
void GLI_vSetTextureMode(char *szMode)
{
    if (stricmp(szMode, "Vram") == 0)
        GLI_g_lTextureDownloadParam = 0;
    else if (stricmp(szMode, "Vram+") == 0)
        GLI_g_lTextureDownloadParam = 1;
    else if (stricmp(szMode, "Vram4") == 0)
        GLI_g_lTextureDownloadParam = 2;
    else if (stricmp(szMode, "Vram8") == 0)
        GLI_g_lTextureDownloadParam = 3;
    else if (stricmp(szMode, "Agp") == 0)
        GLI_g_lTextureDownloadParam = 6;
    else if (stricmp(szMode, "Agp4") == 0)
        GLI_g_lTextureDownloadParam = 4;
    else if (stricmp(szMode, "Agp8") == 0)
        GLI_g_lTextureDownloadParam = 5;
    else
        GLI_g_lTextureDownloadParam = 6;
}

#define GLI_C_lSinusTableSize 64
#define GLI_C_dSinusTableStep 0x1.921fb6p-4     /* 2 pi / 64, arrondi en simple précision
                                                 * EN: 2 pi / 64, rounded to single precision */

/* 0x129b60 : effet sinusoïdal (plans d'eau) : table des cosinus (une seule fois), paramètres par défaut
 * EN: sine effect (water surfaces): cosine table (only once), default parameters */
void GLI_vInitWaterplaneModule(void)
{
    GLI_g_xSinEffetBaseOff = (MTH_tdxReal)(3.0 * pow(2.0, 23.0));
    if (GLI_g_bSinusTableNotComputed != 0) {
        ubiS32 i;

        for (i = 0; i < GLI_C_lSinusTableSize; i++)
            GLI_g_a64_xSinusTable[i] = 2.0f * (MTH_tdxReal)cos(GLI_C_dSinusTableStep * (double)(MTH_tdxReal)i);
    }
    GLI_g_bSinusTableNotComputed = 0;
    GLI_g_stSinusAmplitude.xX = 1.0f;
    GLI_g_stSinusAmplitude.xY = 0.0f;
    GLI_g_stSinusAmplitude.xZ = 0.0f;
    GLI_g_xSinusPreMultiplierX = 1.0f;
    GLI_g_xSinusPreMultiplierY = 1.0f;
    GLI_g_xSinusPreMultiplierZ = 1.0f;
    GLI_g_a3_lSinusFreqMesh[0] = 1;
    GLI_g_a3_lSinusFreqMesh[1] = 0;
    GLI_g_a3_lSinusFreqMesh[2] = 0;
    GLI_g_stSinusPhase.xX = 0.0f;
    GLI_g_stSinusPhase.xY = 0.0f;
    GLI_g_stSinusPhase.xZ = 0.0f;
    GLI_g_a3_lSinusFreqRLI[0] = 1;
    GLI_g_a3_lSinusFreqRLI[1] = 0;
    GLI_g_a3_lSinusFreqRLI[2] = 0;
    GLI_g_stSinusPhaseRLI.xX = 0.0f;
    GLI_g_stSinusPhaseRLI.xY = 0.0f;
    GLI_g_stSinusPhaseRLI.xZ = 0.0f;
    GLI_g_xSinusTime = 10.0f;
    GLI_g_ucSinusEffectState = 0;
    GLI_g_ucSinusEffectFlag = 0;
}

/* ==== Création des surfaces et de la texture de copie ====================================================
 * EN: ==== Creation of the surfaces and the copy texture ====================================================== */

#define GLI_C_ulBlitTextureSize 512
#define D3DPOOL_MANAGED 1

/* 0xeedf0 : surface de copie : texture 512 x 512 (16 bits si demandé, sinon 32) et image en mémoire de
 * ulWidth x ulHeight ; rend la profondeur obtenue en bits (0 si format inconnu). *p_p_vSurface est NULL en cas
 * d'échec (la structure n'est alors pas libérée).
 * EN: copy surface: 512 x 512 texture (16 bits if requested, otherwise 32) and in-memory image of
 * ulWidth x ulHeight; returns the depth obtained in bits (0 if unknown format). *p_p_vSurface is NULL on
 * failure (the structure is then not freed). */
ubiU8 GLI_fn_ucAllocSurfaceForBlit(void **p_p_vSurface, ubiU32 ulWidth, ubiU32 ulHeight, ubiU8 ucBitsPerPixel)
{
    GLI_tdstSurfaceForBlit *p_stSurface;
    DX8_tdstSurfaceDesc stDesc;
    ubiU32 ulBits = 0, eFormat;
    DX8_HRESULT hResult;

    IDirect3DSurface8_GetDesc(GLI_DX8_g_p_stBackBuffer, &stDesc);
    eFormat = ucBitsPerPixel == 16 ? D3DFMT_R5G6B5 : D3DFMT_A8R8G8B8;
    p_stSurface = (GLI_tdstSurfaceForBlit *)malloc(sizeof(GLI_tdstSurfaceForBlit));
    p_stSurface->ulTextureWidth = GLI_C_ulBlitTextureSize;
    p_stSurface->ulTextureHeight = GLI_C_ulBlitTextureSize;
    p_stSurface->ulWidth = ulWidth;
    p_stSurface->ulHeight = ulHeight;
    hResult = IDirect3DDevice8_CreateTexture(GLI_DX8_g_p_stDevice, GLI_C_ulBlitTextureSize, GLI_C_ulBlitTextureSize, 1,
                                             0, eFormat, D3DPOOL_MANAGED, &p_stSurface->p_stTexture);
    if (hResult < 0)
        GLI_DRV_fn_vDX8Error(hResult);
    hResult = IDirect3DTexture8_GetLevelDesc(p_stSurface->p_stTexture, 0, &stDesc);
    if (stDesc.eFormat == D3DFMT_X8R8G8B8 || stDesc.eFormat == D3DFMT_A8R8G8B8)
        ulBits = 32;
    else if (stDesc.eFormat == D3DFMT_R5G6B5)
        ulBits = 16;
    if (hResult == D3D_OK && p_stSurface->p_stTexture != NULL)
        *p_p_vSurface = p_stSurface;
    else
        *p_p_vSurface = NULL;
    p_stSurface->ulBytesPerPixel = ulBits >> 3;
    p_stSurface->p_vBuffer = malloc(p_stSurface->ulBytesPerPixel * (p_stSurface->ulWidth * p_stSurface->ulHeight));
    return (ubiU8)ulBits;
}

/* 0xee400 : texture de copie 512 x 512 au format du tampon d'image, et son matériau (créés au premier appel)
 * EN: 512 x 512 copy texture in the frame buffer format, and its material (created on the first call) */
void GLI_fn_vCreateTextureForBlit(void)
{
    GEO_tdstColor stWhite = { 1.0f, 1.0f, 1.0f, 1.0f };
    IDirect3DTexture8 *p_stDX8Texture;
    DX8_tdstSurfaceDesc stDesc;

    if (GLI_g_p_stTextureForBlit != NULL && GLI_g_p_stTextureForBlit->p_stSpecParam != NULL)
        return;
    IDirect3DSurface8_GetDesc(GLI_DX8_g_p_stBackBuffer, &stDesc);
    D3DXCreateTexture(GLI_DX8_g_p_stDevice, GLI_C_ulBlitTextureSize, GLI_C_ulBlitTextureSize, 1, 0, stDesc.eFormat,
                      D3DPOOL_MANAGED, &p_stDX8Texture);
    if (GLI_g_p_stTextureForBlit == NULL) {
        GLI_xCreateTexture(&GLI_g_p_stTextureForBlit);
        TEX_vSetTextureCyclingMode(GLI_g_p_stTextureForBlit, 0);
        TEX_vSetTextureQualityLevel(GLI_g_p_stTextureForBlit, 30);
        TEX_vSetTextureTilingMode(GLI_g_p_stTextureForBlit, 0, 0);
        strcpy(GLI_g_p_stTextureForBlit->a128_cFileName, "BlitTexture");
        GLI_g_p_stTextureForBlit->lNumberOfLod = 1;
        GLI_g_p_stTextureForBlit->lWidth = GLI_C_ulBlitTextureSize;
        GLI_g_p_stTextureForBlit->lRealWidth = GLI_C_ulBlitTextureSize;
        GLI_g_p_stTextureForBlit->lHeight = GLI_C_ulBlitTextureSize;
        GLI_g_p_stTextureForBlit->lRealHeight = GLI_C_ulBlitTextureSize;
        GLI_xCreateMaterial(&GLI_g_p_stMaterialForBlit);
        GLI_xSetMaterialType(GLI_g_p_stMaterialForBlit, 0xFFFFFFF7u /* tous les types sauf le bit 3 | EN: all types except bit 3 */);
        GLI_xSetMaterialTexture(GLI_g_p_stMaterialForBlit, GLI_g_p_stTextureForBlit);
        GLI_Material_fn_lSetTextureOp(GLI_g_p_stMaterialForBlit, 0, GLI_C_ucTexOpModulate);
        GLI_xSetMaterialAmbientCoef(GLI_g_p_stMaterialForBlit, &stWhite);
    }
    GLI_g_p_stTextureForBlit->p_stSpecParam = p_stDX8Texture;
    GLI_g_p_stTextureForBlit->bIsAvailable = 1;
}

/* ==== Fondu d'entrée, capture chargée en texture =========================================================
 * EN: ==== Fade-in, screenshot loaded as texture ============================================================== */

#define GLI_C_eSynchroFade 254

/* 0x125100 : fondu d'entrée de l'image de la surface sur ulNbSteps trames (moteur hors pause) : à chaque trame,
 * l'image est recopiée puis assombrie d'un rectangle noir de moins en moins opaque. Sans effet en pause.
 * EN: fade-in of the surface image over ulNbSteps frames (engine not paused): at each frame,
 * the image is copied again then darkened by a less and less opaque black rectangle. No effect when paused. */
void GLI_fn_vDoCompleteFadeIn(ubiU32 ulNbSteps, void *p_vSurface)
{
    GLD_tdstViewportAttributes stViewport;
    ubiU32 ulWidth, ulHeight;

    if ((ubiU8)fn_bIsEngineInPause() != 0)
        return;
    GLI_g_ulInstantFadeInParam = ulNbSteps;
    GLI_g_ulInstantFadeInCounter = 0;
    GLI_BIG_GLOBALS->p_stCurrentCamera = NULL;
    WaitForSingleObject(GAM_g_stEngineStructure.hDrawSemaphore, 0xFFFFFFFFu);
    GLD_bGetViewportAttributes(0, 0, &stViewport);
    ulWidth = stViewport.ulWidth;
    ulHeight = stViewport.ulHeight;
    while (GLI_g_ulInstantFadeInCounter < GLI_g_ulInstantFadeInParam) {
        MAIN_fn_vTreatWindowsMessages();
        MAIN_fn_vCheckForEvent();
        if ((ubiU8)fn_bIsEngineInPause() != 0) {
            GLI_g_ulInstantFadeInCounter = GLI_g_ulInstantFadeInParam;
            continue;
        }
        GLI_fn_vBlitSurfaceForBlitInBackBuffer(p_vSurface, ulWidth, ulHeight, 0, 0, ulWidth, ulHeight, 0);
        if ((ubiU8)fn_bLevelHadTransitionMemory() != 0 && (ubiU8)fn_bLevelHasTransitionMemory() != 0) {
            GLI_g_ulInstantFadeInCounter++;
        } else if (GLI_g_ulInstantFadeInCounter < GLI_g_ulInstantFadeInParam) {
            GLI_g_ulInstantFadeInCounter++;
            if ((ubiU8)fn_bIsEngineInPause() == 0) {
                GLD_tdstViewportAttributes stScreen;
                ubiU32 ulAlpha;

                GLD_bGetViewportAttributes(0, 0, &stScreen);
                ulAlpha = (GLI_g_ulInstantFadeInParam - GLI_g_ulInstantFadeInCounter) * 255 /
                          GLI_g_ulInstantFadeInParam;
                GLI_vDraw2DRectangleWithColor(0.0f, (MTH_tdxReal)stScreen.ulWidth, 0.0f,
                                              (MTH_tdxReal)stScreen.ulHeight, GLI_g_p_stShadowMaterial,
                                              ulAlpha << 24);
            }
        }
        GLD_bFlipDeviceWithSynchro(fn_hGetGLDDevice(0), GLI_C_eSynchroFade);
    }
    ReleaseSemaphore(GAM_g_stEngineStructure.hDrawSemaphore, 1, NULL);
}

/* Libère la texture n° 0 du matériau et sa texture Direct3D (existence de celle-ci vérifiée ou non, comme
 * l'original selon le cas)
 * EN: Free texture #0 of the material and its Direct3D texture (the latter's existence checked or not, like
 * the original depending on the case) */
static void GLI_fn_vFreeMaterialTexture(GLI_tdstMaterial *p_stMaterial, ACP_tdxBool bCheckDX8Texture)
{
    GLI_tdstTexture *p_stTexture = GLI_Material_fn_stGetTexture(p_stMaterial, 0);
    void *p_vBlock;

    if (p_stTexture == NULL)
        return;
    if (!bCheckDX8Texture || GLI_M_p_stDX8Texture(p_stTexture) != NULL) {
        IDirect3DTexture8_Release(GLI_M_p_stDX8Texture(p_stTexture));
        p_stTexture->p_stSpecParam = NULL;
    }
    p_vBlock = p_stTexture;
    HMU_fn_vFree(&p_vBlock, 1);
}

/* 0x12a970 : charge une capture d'écran (fichier image) en texture du matériau *p_p_stMaterial (créé au besoin,
 * ancienne texture libérée) ; en cas d'échec, le matériau et sa texture sont détruits
 * EN: load a screenshot (image file) as the texture of material *p_p_stMaterial (created as needed,
 * old texture freed); on failure, the material and its texture are destroyed */
ACP_tdxBool GLI_bLoadSnapShotTexture(char *szFileName, GLI_tdstMaterial **p_p_stMaterial)
{
    IDirect3DTexture8 *p_stDX8Texture = NULL;
    DX8_tdstSurfaceDesc stDesc;
    GLI_tdstTexture *p_stTexture;
    ubiU16 uwDescWidth, uwDescHeight;

    if (D3DXCreateTextureFromFileA(GLI_DX8_g_p_stDevice, szFileName, &p_stDX8Texture) < 0) {
        GLI_tdstMaterial *p_stMaterial = *p_p_stMaterial;

        if (p_stMaterial != NULL) {
            GLI_fn_vFreeMaterialTexture(p_stMaterial, 1);
            GLI_xDeleteMaterial(p_stMaterial);
            *p_p_stMaterial = NULL;
        }
        return 0;
    }
    if (*p_p_stMaterial == NULL)
        GLI_xCreateMaterial(p_p_stMaterial);
    else
        GLI_fn_vFreeMaterialTexture(*p_p_stMaterial, 0);
    IDirect3DTexture8_GetLevelDesc(p_stDX8Texture, 0, &stDesc);
    uwDescHeight = (ubiU16)stDesc.ulHeight;
    uwDescWidth = (ubiU16)stDesc.ulWidth;
    p_stTexture = (GLI_tdstTexture *)HMU_fn_p_vMalloc(sizeof(GLI_tdstTexture), 1);
    memset(p_stTexture, 0, sizeof(GLI_tdstTexture));
    /* comme GLI_pstCreateTemporaryTexture(largeur, hauteur) : les champs « Height » reçoivent la largeur
     * EN: like GLI_pstCreateTemporaryTexture(largeur, hauteur): the "Height" fields receive the width */
    p_stTexture->lRealHeight = uwDescWidth;
    p_stTexture->lHeight = uwDescWidth;
    p_stTexture->lRealWidth = uwDescHeight;
    p_stTexture->lWidth = uwDescHeight;
    TEX_vSetTextureQualityLevel(p_stTexture, 20);
    GLI_xSetMaterialTexture(*p_p_stMaterial, p_stTexture);
    p_stTexture->p_stSpecParam = p_stDX8Texture;
    p_stTexture->bIsAvailable = 1;
    return 1;
}

/* ==== Matériaux : multitexture, reflets ==================================================================
 * EN: ==== Materials: multitexture, reflections =============================================================== */

#define GLI_C_ucTexOpNone 255                   /* étage de texture inutilisé | EN: unused texture stage */
#define GLI_C_ucTexOpReflection 9               /* étage de reflet (supposé) | EN: reflection stage (assumed) */
#define GLI_C_ulReflectionType1 0x10u           /* bits de GEO_tdstGeometricObject.ulReflectionType
                                                 * EN: bits of GEO_tdstGeometricObject.ulReflectionType */
#define GLI_C_ulReflectionType2 0x20u
#define GLI_C_ulReflectionHeat 0x08u

/* 0x177460 : étages de multitexture remis à zéro : inutilisés, échelle et cosinus à 1, liste de coordonnées n° i
 * EN: multitexture stages reset: unused, scale and cosine at 1, coordinate list #i */
void GLI_Material_fn_vInitMultiTexturePart(GLI_tdstMaterial *p_stMaterial)
{
    GLI_tdstMultiTextureMaterial *p_stStage;
    ubiU32 ulStage = 0;

    memset(p_stMaterial->a_stMultiMaterial, 0, sizeof(p_stMaterial->a_stMultiMaterial));
    for (p_stStage = p_stMaterial->a_stMultiMaterial;
         (R3_size_t)p_stStage < (R3_size_t)(p_stMaterial->a_stMultiMaterial + GLI_C_lNbMaxTextureStages);
         p_stStage++) {
        p_stStage->c_Operator = GLI_C_ucTexOpNone;
        p_stStage->xScaleV = 1.0f;
        p_stStage->xScaleU = 1.0f;
        p_stStage->xCurrentCosAngle = 1.0f;
        p_stStage->xCosDoubleAngle = 1.0f;
        p_stStage->xCosAngle = 1.0f;
        p_stStage->ulVTSource = ulStage++;
    }
}

/* Genre de reflet d'après le nom de la texture : 1 « _reflect1 », 2 « _reflect2 », 3 « _heatfx », 0 aucun
 * EN: Kind of reflection according to the texture name: 1 "_reflect1", 2 "_reflect2", 3 "_heatfx", 0 none */
static ubiS32 GLI_fn_lGetReflectionKind(GLI_tdstTexture *p_stTexture)
{
    char *szName = p_stTexture->a128_cFileName;

    if (szName[0] == 0)
        return 0;
    if (strstr(szName, "_reflect1") != NULL || strstr(szName, "_REFLECT1") != NULL)
        return 1;
    if (strstr(szName, "_reflect2") != NULL || strstr(szName, "_REFLECT2") != NULL)
        return 2;
    if (strstr(szName, "_heatfx") != NULL || strstr(szName, "_HEATFX") != NULL)
        return 3;
    return 0;
}

/* 0x1005c0 : marque l'objet selon le premier élément (triangles) dont une texture porte un suffixe de reflet ou
 * de chaleur ; l'étage concerné passe en opérateur de reflet (sauf « _reflect2 »)
 * EN: mark the object according to the first (triangles) element with a texture bearing a reflection or
 * heat suffix; the stage concerned switches to the reflection operator (except "_reflect2") */
void GLI_fn_vFindAndFlagLightReflectionObject(GEO_tdstGeometricObject *p_stObj)
{
    ACP_tdxBool bFound = 0;
    ubiS16 xElem;

    for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
        GLI_tdstMaterial *p_stMaterial;
        ubiU32 ulStage;

        if (p_stObj->d_xListOfElementsTypes[xElem] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stMaterial =
            (GLI_tdstMaterial *)((GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElem])->hMaterial;
        for (ulStage = 0; ulStage < GLI_C_lNbMaxTextureStages; ulStage++) {
            GLI_tdstMultiTextureMaterial *p_stStage = &p_stMaterial->a_stMultiMaterial[ulStage];

            if (p_stStage->pst_Texture == NULL)
                continue;
            switch (GLI_fn_lGetReflectionKind(p_stStage->pst_Texture)) {
            case 1:
                p_stObj->ulReflectionType |= GLI_C_ulReflectionType1;
                p_stStage->c_Operator = GLI_C_ucTexOpReflection;
                bFound = 1;
                break;
            case 2:
                p_stObj->ulReflectionType |= GLI_C_ulReflectionType2;
                bFound = 1;
                break;
            case 3:
                p_stObj->ulReflectionType |= GLI_C_ulReflectionHeat;
                p_stStage->c_Operator = GLI_C_ucTexOpReflection;
                bFound = 1;
                break;
            default:
                break;
            }
        }
        if (bFound)
            return;
    }
}

/* ==== Sprites du monde ===================================================================================
 * EN: ==== World sprites ====================================================================================== */

#define GLI_C_lMaxQuadsInVB3D 1000              /* au-delà, le tampon 3D repart du début
                                                 * EN: beyond this, the 3D buffer starts over from the beginning */
#define GLI_C_ulVertex3DFVF 0x142u              /* D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1 */

/* 0x10e030 : dessine les sprites du monde accumulés dans le tampon 3D depuis le dernier dessin (quads avec le
 * matériau courant), puis repart du début du tampon s'il est presque plein
 * EN: draw the world sprites accumulated in the 3D buffer since the last draw (quads with the
 * current material), then start over from the beginning of the buffer if it is almost full */
void GLI_vEndWorldSprites(void)
{
    GLI_tdstMaterial *p_stSavedMaterial;
    ubiS32 lNbVertices;

    if (GLI_g_p_stWorldSpriteMaterial == NULL) {
        if (GLI_g_a_bVB3DLocked[GLI_g_ulCurrentVB3D] != 0)
            IDirect3DVertexBuffer8_Unlock(GLI_g_p_stVB3DVertexBuffer);
        GLI_g_lFirstUndrawnVertexInVB3D = GLI_g_lNbVerticesInVB3D;
        GLI_g_a_bVB3DLocked[GLI_g_ulCurrentVB3D] = 0;
        return;
    }
    if (GLI_g_lNbVerticesInVB3D - GLI_g_lFirstUndrawnVertexInVB3D == 0)
        return;
    p_stSavedMaterial = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = GLI_g_p_stWorldSpriteMaterial;
    GLI_g_bWorldSpritesInDrawing = 1;
    GLI_xRefreshAnimatedTexture(GLI_g_p_stWorldSpriteMaterial);
    GLI_DRV_vBeginNewLightSet();
    GLI_vDoTransparentTextureSelectionForSpritegen();
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = p_stSavedMaterial;
    if (IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &GLI_DX8_g_stIdentityMatrix) < 0)
        return;
    if (GLI_g_a_bVB3DLocked[GLI_g_ulCurrentVB3D] != 0)
        IDirect3DVertexBuffer8_Unlock(GLI_g_p_stVB3DVertexBuffer);
    GLI_g_a_bVB3DLocked[GLI_g_ulCurrentVB3D] = 0;
    IDirect3DDevice8_SetIndices(GLI_DX8_g_p_stDevice, GLI_g_p_stQuadIndexBuffer, (ubiU32)GLI_g_lFirstUndrawnVertexInVB3D);
    IDirect3DDevice8_SetStreamSource(GLI_DX8_g_p_stDevice, 0, GLI_g_p_stVB3DVertexBuffer, sizeof(GLI_tdstVertex3D));
    IDirect3DDevice8_SetVertexShader(GLI_DX8_g_p_stDevice, GLI_C_ulVertex3DFVF);
    lNbVertices = GLI_g_lNbVerticesInVB3D - GLI_g_lFirstUndrawnVertexInVB3D;
    IDirect3DDevice8_DrawIndexedPrimitive(GLI_DX8_g_p_stDevice, D3DPT_TRIANGLELIST, 0, (ubiU32)lNbVertices, 0,
                                          (ubiU32)lNbVertices >> 1);
    GLI_g_bWorldSpritesInDrawing = 0;
    lNbVertices = GLI_g_lNbVerticesInVB3D;
    GLI_g_lFirstUndrawnVertexInVB3D = lNbVertices;
    if ((ubiU32)(lNbVertices + 4) >> 2 >= GLI_C_lMaxQuadsInVB3D) {
        GLI_g_lNbVerticesInVB3D = 0;
        GLI_g_lFirstUndrawnVertexInVB3D = 0;
    }
}

/* ==== Tampons de sommets des éléments ====================================================================
 * EN: ==== Element vertex buffers ============================================================================= */

/* 0xf8d10 : écriture en profondeur coupée pour les faces transparentes si le masque de dessin le demande
 * EN: depth write off for transparent faces if the draw mask requests it */
void GLI_fn_vSetRenderParametersBeforeTransparencyFace(void)
{
    if (GLI_BIG_GLOBALS->ulCurrentDrawMask & 0x08000000u) {
        if (GLI_DX8_g_stRenderStates.ulZWriteEnable != 0) {
            IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZWRITEENABLE, 0);
            GLI_DX8_g_stRenderStates.ulZWriteEnable = 0;
        }
    } else if (GLI_DX8_g_stRenderStates.ulZWriteEnable != 1) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZWRITEENABLE, 1);
        GLI_DX8_g_stRenderStates.ulZWriteEnable = 1;
    }
}

/* 0x11b8b0 : libère les tampons Direct3D des éléments (triangles) d'un objet calculé à chaque trame
 * EN: free the Direct3D buffers of the (triangle) elements of an object computed at each frame */
void GLI_vFreeVertexBufferForRealTimeComputedGeometricObject(GEO_tdstGeometricObject *p_stObj)
{
    ubiS16 xElem;

    for (xElem = 0; xElem < p_stObj->xNbElements; xElem++) {
        GEO_tdstElementIndexedTriangles *p_stElement;
        void *p_vBlock;

        if (p_stObj->d_xListOfElementsTypes[xElem] != GEO_C_xElementIndexedTriangles)
            continue;
        p_stElement = (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElem];
        p_vBlock = p_stElement->p_stDX8Data;
        IDirect3DVertexBuffer8_Release(((GLI_tdstDX8ElementData *)p_vBlock)->p_stVertexBuffer);
        IDirect3DIndexBuffer8_Release(((GLI_tdstDX8ElementData *)p_vBlock)->p_stIndexBuffer);
        HMU_fn_vFree(&p_vBlock, 1);
        p_stElement->p_stDX8Data = NULL;
    }
}

/* 0x11be00 : copie les tampons de sommets des éléments de p_stSrc pour p_stDst (un tampon commun préparé
 * d'avance) ; à défaut, ou en cas d'échec, crée des tampons propres à p_stDst (faux après un échec)
 * EN: copy the vertex buffers of the elements of p_stSrc for p_stDst (a common buffer prepared
 * in advance); failing that, or on failure, create buffers specific to p_stDst (false after a failure) */
ubiU8 GLI_DX8_bDuplicateVertexBuffersForElementsInObject(GEO_tdstGeometricObject *p_stDst,
                                                         GEO_tdstGeometricObject *p_stSrc)
{
    IDirect3DVertexBuffer8 *p_stVertexBuffer;
    ubiU32 *p_ulData;
    ubiU32 ulOffset = 0;
    ubiU8 bPrepared = GLI_DX8_bPrepareDuplicateVertexBufferForIndexedTriangleElement(p_stSrc, &p_stVertexBuffer,
                                                                                     &p_ulData);
    ubiS16 xElem;

    for (xElem = 0; xElem < p_stSrc->xNbElements; xElem++) {
        if (p_stSrc->d_xListOfElementsTypes[xElem] != GEO_C_xElementIndexedTriangles)
            continue;
        if (!bPrepared) {
            GLI_DX8_bCreateVertexBufferForIndexedTriangleElement(p_stDst, NULL, xElem, (ubiU32)p_stDst->xNbPoints, 1);
            continue;
        }
        if (GLI_DX8_bDuplicateVertexBufferForIndexedTriangleElement(p_stDst, p_stSrc, xElem, p_stVertexBuffer,
                                                                    p_ulData, &ulOffset) == 0) {
            IDirect3DVertexBuffer8_Unlock(p_stVertexBuffer);
            IDirect3DVertexBuffer8_Release(p_stVertexBuffer);
            GLI_DX8_bCreateVertexBufferForIndexedTriangleElement(p_stDst, NULL, xElem, (ubiU32)p_stDst->xNbPoints, 1);
            return 0;
        }
    }
    if (bPrepared)
        IDirect3DVertexBuffer8_Unlock(p_stVertexBuffer);
    return 1;
}

/* ==== Quads, pluie, tableaux de géométrie ================================================================
 * EN: ==== Quads, rain, geometry arrays ======================================================================= */

#define GLI_C_ulNbRainQuads 2000
#define GLI_C_ulRainBufferSize 48000            /* octets du tampon de sommets de la pluie
                                                 * EN: bytes of the rain vertex buffer */

/* 0x112190 : tampon d'index (16 bits) de ulNbQuads quads, deux triangles (0 1 2, 0 2 3) par quad ; NULL en cas
 * d'échec
 * EN: index buffer (16 bits) of ulNbQuads quads, two triangles (0 1 2, 0 2 3) per quad; NULL on
 * failure */
IDirect3DIndexBuffer8 *GLI_lpCreateVertexBufferIndexArrayForSpriteGenQuads(ubiU32 ulNbQuads)
{
    IDirect3DIndexBuffer8 *p_stIndexBuffer;
    ubiU8 *p_ucData = NULL;
    ubiU32 ulUsage = 0x200;                     /* D3DUSAGE_WRITEONLY */
    ubiU32 ulSize = ulNbQuads * 24, ulNb, ulQuad, ulVertex = 0;
    DX8_HRESULT hResult;

    if (!GLIDX8_fnc_IsTnLHardware())     /* traitement logiciel des sommets sans T&L matériel
                                          * EN: software vertex processing without hardware T&L */
        ulUsage |= 0x10;                        /* D3DUSAGE_SOFTWAREPROCESSING */
    hResult = IDirect3DDevice8_CreateIndexBuffer(GLI_DX8_g_p_stDevice, (ulSize >> 1) & 0x7FFFFFFEu, ulUsage,
                                                 101 /* D3DFMT_INDEX16 */, 2 /* D3DPOOL_SYSTEMMEM */, &p_stIndexBuffer);
    if (hResult < 0) {
        GLI_DRV_fn_vDX8Error(hResult);
        return NULL;
    }
    if (IDirect3DIndexBuffer8_Lock(p_stIndexBuffer, 0, 0, &p_ucData, D3DLOCK_DISCARD) < 0) {
        IDirect3DIndexBuffer8_Release(p_stIndexBuffer);
        return NULL;
    }
    if (p_ucData == NULL)
        return NULL;
    ulNb = ulSize / 24;
    for (ulQuad = 0; ulQuad < ulNb; ulQuad++) {
        ubiU16 *p_uwIndex = (ubiU16 *)p_ucData + 6 * ulQuad;

        p_uwIndex[0] = (ubiU16)ulVertex;
        p_uwIndex[1] = (ubiU16)(ulVertex + 1);
        p_uwIndex[2] = (ubiU16)(ulVertex + 2);
        p_uwIndex[3] = (ubiU16)ulVertex;
        p_uwIndex[4] = (ubiU16)(ulVertex + 2);
        p_uwIndex[5] = (ubiU16)(ulVertex + 3);
        ulVertex += 4;
    }
    if (IDirect3DIndexBuffer8_Unlock(p_stIndexBuffer) < 0) {
        IDirect3DIndexBuffer8_Release(p_stIndexBuffer);
        return NULL;
    }
    return p_stIndexBuffer;
}

/* 0x111fb0 : début du dessin de la pluie : matrice monde identité, tampons et matériau créés au besoin, tampon
 * de sommets verrouillé (GLI_g_p_ucRainVertices NULL en cas d'échec)
 * EN: start of rain drawing: identity world matrix, buffers and material created as needed, vertex
 * buffer locked (GLI_g_p_ucRainVertices NULL on failure) */
void GLI_v_StartDrawingRain(GLD_tdstViewportAttributes *p_stVpt)
{
    GLI_tdstD3DMatrix stIdentity = { { { 1.0f, 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f, 0.0f },
                                       { 0.0f, 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 0.0f, 1.0f } } };

    (void)p_stVpt;
    if (IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_WORLD, &stIdentity) < 0)
        return;
    if (GLI_g_p_stRainVertexBuffer == NULL) {
        IDirect3DVertexBuffer8 *p_stVertexBuffer;
        ubiU32 ulUsage = 0x208;                 /* D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC */
        DX8_HRESULT hResult;

        if (!GLIDX8_fnc_IsTnLHardware())     /* traitement logiciel des sommets sans T&L matériel
                                              * EN: software vertex processing without hardware T&L */
            ulUsage |= 0x10;                    /* D3DUSAGE_SOFTWAREPROCESSING */
        hResult = IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice, GLI_C_ulRainBufferSize, ulUsage,
                                                      GLI_C_ulRainFVF, 0 /* D3DPOOL_DEFAULT */, &p_stVertexBuffer);
        if (hResult < 0) {
            GLI_DRV_fn_vDX8Error(hResult);
            p_stVertexBuffer = NULL;
        }
        GLI_g_p_stRainVertexBuffer = p_stVertexBuffer;
    }
    if (GLI_g_p_stQuadIndexBuffer == NULL)
        GLI_g_p_stQuadIndexBuffer = GLI_lpCreateVertexBufferIndexArrayForSpriteGenQuads(GLI_C_ulNbRainQuads);
    if (GLI_g_p_stRainMaterial == NULL)
        GLI_xCreateMaterial(&GLI_g_p_stRainMaterial);
    if (GLI_g_p_stRainVertexBuffer == NULL) {
        GLI_g_p_ucRainVertices = NULL;
        return;
    }
    if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stRainVertexBuffer, 0, 0, &GLI_g_p_ucRainVertices, D3DLOCK_DISCARD) < 0)
        GLI_g_p_ucRainVertices = NULL;
    else
        GLI_g_p_ucRainCurrentVertex = GLI_g_p_ucRainVertices;
}

/* 0x11f1c0 : relit dans leurs copies en mémoire les deux tampons de sommets du tableau de géométrie courant
 * EN: reread from their in-memory copies the two vertex buffers of the current geometry array */
void GLI_fn_vFinishInitArrayOfGeometrics(void)
{
    ubiS32 i;

    if (GLI_g_a2_p_stGeometricArrayVB[GLI_g_cCurrentGeometricArray] == NULL)
        return;
    for (i = 0; i < 2; i++) {
        ubiU8 *p_ucData;
        DX8_HRESULT hResult;

        if (GLI_g_a2_p_vGeometricArrayCopy[i] == NULL)
            continue;
        hResult = IDirect3DVertexBuffer8_Lock(GLI_g_a2_p_stGeometricArrayVB[i], 0, 0, &p_ucData, D3DLOCK_DISCARD);
        if (hResult < 0)
            GLI_DRV_fn_vDX8Error(hResult);
        GLI_fn_vCopyBlock(GLI_g_a2_p_vGeometricArrayCopy[i], p_ucData, GLI_g_a2_lGeometricArraySize[i]);
        hResult = IDirect3DVertexBuffer8_Unlock(GLI_g_a2_p_stGeometricArrayVB[i]);
        if (hResult < 0)
            GLI_DRV_fn_vDX8Error(hResult);
    }
}

/* 0x11bbc0 : libère les tampons Direct3D d'un élément (sauf générateur de sprites) ; avec bFreeShared, aussi les
 * données partagées, dont la référence est effacée dans les éléments des objets du bloc de transition. Ferme
 * l'effet d'eau ou de chaleur si l'élément en porte un.
 * EN: free the Direct3D buffers of an element (except sprite generator); with bFreeShared, also the
 * shared data, whose reference is cleared in the elements of the transition block objects. Closes
 * the water or heat effect if the element carries one. */
void GLI_DX8_vFreeVertexBufferForIndexedTriangleElement(GEO_tdstGeometricObject *p_stObj, ubiS16 xElement,
                                                        ubiS32 bFreeShared)
{
    GEO_tdstElementIndexedTriangles *p_stElement =
        (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElement];
    GLI_tdstDX8ElementData *p_stData = (GLI_tdstDX8ElementData *)p_stElement->p_stDX8Data;

    if (p_stData != NULL && GLI_Material_IsSpriteGenerator((GLI_tdstMaterial *)p_stElement->hMaterial) == 0) {
        void *p_vShared;

        if (p_stData->ulFirstVertex == 0) {
            ubiS32 i;

            IDirect3DVertexBuffer8_Release(p_stData->p_stVertexBuffer);
            for (i = 0; i < GLI_C_lNbExtraBuffers; i++)
                if (p_stData->a5_p_stExtraBuffers[i] != NULL)
                    IDirect3DVertexBuffer8_Release(p_stData->a5_p_stExtraBuffers[i]);
        }
        IDirect3DIndexBuffer8_Release(p_stData->p_stIndexBuffer);
        p_vShared = p_stData->p_vSharedData;
        if (p_vShared != NULL && bFreeShared != 0) {
            GEO_tdstGeometricObject **p_p_stObj = GLI_g_d_p_stTransitionObjects;
            GEO_tdstGeometricObject **p_p_stEnd = GLI_g_d_p_stTransitionObjects + GLI_g_lNbTransitionObjects;

            HMU_fn_vFree(&p_stData->p_vSharedData, 1);
            for (; (R3_size_t)p_p_stObj < (R3_size_t)p_p_stEnd; p_p_stObj++) {
                ubiS32 lElem;

                for (lElem = 0; lElem < (*p_p_stObj)->xNbElements; lElem++) {
                    GLI_tdstDX8ElementData *p_stOther;

                    if ((*p_p_stObj)->d_xListOfElementsTypes[lElem] != GEO_C_xElementIndexedTriangles)
                        continue;
                    p_stOther = (GLI_tdstDX8ElementData *)((GEO_tdstElementIndexedTriangles *)(*p_p_stObj)
                                                               ->d_stListOfElements[lElem])->p_stDX8Data;
                    if (p_stOther != NULL && p_stOther->p_vSharedData == p_vShared)
                        p_stOther->p_vSharedData = NULL;
                }
            }
        }
        {
            void *p_vBlock = p_stData;

            HMU_fn_vFree(&p_vBlock, 1);
        }
    }
    ((GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElement])->p_stDX8Data = NULL;
    if (WAT_bIsWaterMaterial(p_stElement))
        WAT_vClose();
    if (HEA_bIsHeatMaterial(p_stElement))
        HEA_vClose();
}

/* 0x119e20 : matrice de vue Direct3D (repère de la caméra, axe X inversé sauf en miroir, faces cachées selon le
 * sens), inverse de la matrice de la caméra, et projection en perspective. Faux si Direct3D refuse une matrice.
 * EN: Direct3D view matrix (camera frame, X axis inverted except in mirror, face culling according to
 * direction), inverse of the camera matrix, and perspective projection. False if Direct3D refuses a matrix. */
ACP_tdxBool GLI_DX8_bSetD3DViewMatrixFromCamera(GLI_tdstCamera *p_stCamera)
{
    MTH4D_tdstMatrix *p_stM = &p_stCamera->stMatrix.stTransformMatrix;
    GLI_tdstD3DMatrix stView, stProjection;
    MTH_tdxReal xQ;

    GLI_vEndWorldSprites();
    stView.m[0][0] = -p_stM->stCol_0.xX;
    stView.m[1][0] = -p_stM->stCol_1.xX;
    stView.m[2][0] = -p_stM->stCol_2.xX;
    stView.m[0][1] = p_stM->stCol_0.xY;
    stView.m[1][1] = p_stM->stCol_1.xY;
    stView.m[2][1] = p_stM->stCol_2.xY;
    stView.m[0][2] = p_stM->stCol_0.xZ;
    stView.m[1][2] = p_stM->stCol_1.xZ;
    stView.m[2][2] = p_stM->stCol_2.xZ;
    if (!p_stCamera->bCameraIsMirrored) {
        stView.m[3][0] = -p_stM->stCol_3.xX;
        if (GLI_DX8_g_stRenderStates.xCullMode != (float)D3DCULL_CW) {
            IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_CULLMODE, D3DCULL_CW);
            GLI_DX8_g_stRenderStates.xCullMode = (float)D3DCULL_CW;
        }
    } else {
        stView.m[3][0] = p_stM->stCol_3.xX;
        stView.m[0][0] = p_stM->stCol_0.xX;
        stView.m[1][0] = p_stM->stCol_1.xX;
        stView.m[2][0] = p_stM->stCol_2.xX;
        if (GLI_DX8_g_stRenderStates.xCullMode != (float)D3DCULL_CCW) {
            IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_CULLMODE, D3DCULL_CCW);
            GLI_DX8_g_stRenderStates.xCullMode = (float)D3DCULL_CCW;
        }
    }
    stView.m[3][1] = p_stM->stCol_3.xY;
    stView.m[3][2] = p_stM->stCol_3.xZ;
    stView.m[2][3] = 0.0f;
    stView.m[1][3] = 0.0f;
    stView.m[0][3] = 0.0f;
    stView.m[3][3] = 1.0f;
    MAT_fn_vInvert(&GLI_g_stInvertedCameraMatrix, &p_stCamera->stMatrix);
    if (IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_VIEW, &stView) < 0)
        return 0;
    memset(&stProjection, 0, sizeof(stProjection));
    stProjection.m[0][0] = p_stCamera->xXProjectionRatio;
    stProjection.m[1][1] = p_stCamera->xYProjectionRatio;
    xQ = p_stCamera->xFar / (p_stCamera->xFar - p_stCamera->xNear);
    stProjection.m[2][3] = 1.0f;
    stProjection.m[2][2] = xQ;
    stProjection.m[3][2] = -(xQ * p_stCamera->xNear);
    return IDirect3DDevice8_SetTransform(GLI_DX8_g_p_stDevice, D3DTS_PROJECTION, &stProjection) >= 0;
}

/* ==== Copie d'images dans les textures, sommets des éléments ==============================================
 * EN: ==== Copying images into textures, element vertices ===================================================== */

#define D3DX_FILTER_POINT 2
#define GLI_C_ulDX8ErrorStringBufferSize 1024

/* D3DSURFACE_DESC et RECT, vus du code de copie | EN: D3DSURFACE_DESC and RECT, as seen by the copy code */
typedef struct GLI_tdstRect_ {
    ubiS32 lLeft, lTop, lRight, lBottom;
} GLI_tdstRect;

/* 0xfdd50 : copie une image en mémoire (format codé en décimal : 888, 8888, 1888, 565, 1555, 4444) dans le niveau
 * ulLevel de la texture. Faux si l'image est absente ou le format inconnu.
 * EN: copy an in-memory image (format coded in decimal: 888, 8888, 1888, 565, 1555, 4444) into level
 * ulLevel of the texture. False if the image is absent or the format unknown. */
ACP_tdxBool GLI_DX8_bCopyBitmapToSurface(char *p_cBits, IDirect3DTexture8 *p_stTexture, ubiU32 ulFormat,
                                         ubiU32 ulLevel)
{
    DX8_tdstSurfaceDesc stDesc;
    GLI_tdstRect stRect;
    IDirect3DSurface8 *p_stSurface;
    ubiU32 eFormat, ulBytesPerPixel;
    char szError[GLI_C_ulDX8ErrorStringBufferSize];

    if (p_cBits == NULL)
        return 0;
    IDirect3DTexture8_GetLevelDesc(p_stTexture, ulLevel, &stDesc);
    stRect.lLeft = 0;
    stRect.lTop = 0;
    stRect.lRight = (ubiS32)stDesc.ulWidth;
    stRect.lBottom = (ubiS32)stDesc.ulHeight;
    if (ulFormat == 888) {
        eFormat = D3DFMT_R8G8B8;
        ulBytesPerPixel = 3;
    } else if (ulFormat == 8888 || ulFormat == 1888) {
        eFormat = D3DFMT_A8R8G8B8;
        ulBytesPerPixel = 4;
    } else if (ulFormat == 565) {
        eFormat = D3DFMT_R5G6B5;
        ulBytesPerPixel = 2;
    } else if (ulFormat == 1555) {
        eFormat = D3DFMT_A1R5G5B5;
        ulBytesPerPixel = 2;
    } else if (ulFormat == 4444) {
        eFormat = D3DFMT_A4R4G4B4;
        ulBytesPerPixel = 2;
    } else {
        return 0;
    }
    IDirect3DTexture8_GetSurfaceLevel(p_stTexture, ulLevel, &p_stSurface);
    D3DXLoadSurfaceFromMemory(p_stSurface, NULL, NULL, p_cBits, eFormat, stDesc.ulWidth * ulBytesPerPixel, NULL,
                              &stRect, D3DX_FILTER_POINT, 0);
    /* le compte de références rendu par Release est traduit comme un code d'erreur (sans effet)
     * EN: the reference count returned by Release is translated as an error code (no effect) */
    D3DXGetErrorStringA((DX8_HRESULT)IDirect3DSurface8_Release(p_stSurface), szError, sizeof(szError));
    return 1;
}

/* 0x11b380 : recopie dans le tampon de sommets de l'élément les positions (et les normales si bNormals) des points
 * de l'objet ; la taille d'un sommet dépend de son format
 * EN: copy into the element's vertex buffer the positions (and normals if bNormals) of the object's
 * points; the size of a vertex depends on its format */
void GLI_DX8_vApplyChangesToVerticesOfElementIndexedTrianglesOfObject(ubiS16 xElement, GEO_tdstGeometricObject *p_stObj,
                                                                      ubiU8 bNormals)
{
    GEO_tdstElementIndexedTriangles *p_stElement =
        (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElement];
    MTH3D_tdstVector *d_stPoints = p_stObj->d_stListOfPoints;
    MTH3D_tdstVector *d_stNormals = p_stObj->d_stListOfPointsNormals;
    GLI_tdstDX8ElementData *p_stData = (GLI_tdstDX8ElementData *)p_stElement->p_stDX8Data;
    ubiS16 *p_xIndex = p_stData->a_xVertexIndices;
    IDirect3DVertexBuffer8 *p_stVertexBuffer = p_stData->p_stVertexBuffer;
    ubiU32 ulFormat = p_stData->ulVertexFormat;
    ubiU32 ulNbWords = 6;
    ubiU8 *p_ucVertex;
    ubiS32 lNb;

    if (ulFormat & GLI_C_ulDX8VertexColor)
        ulNbWords = 7;
    switch (ulFormat & GLI_C_ulDX8VertexTexCountMask) {
    case 0x100: ulNbWords += 2; break;
    case 0x200: ulNbWords += 4; break;
    case 0x300: ulNbWords += 6; break;
    case 0x400: ulNbWords += 8; break;
    default: break;
    }
    if (!(ulFormat & GLI_C_ulDX8VertexNormal))   /* vague 7 : condition corrigée (bf eq : -3 si le bit est nul)
                                                  * EN: wave 7: condition fixed (bf eq: -3 if the bit is zero) */
        ulNbWords -= 3;
    if (IDirect3DVertexBuffer8_Lock(p_stVertexBuffer, (ubiU8)ulNbWords * p_stData->ulFirstVertex * 4,
                                    (ubiU8)ulNbWords * p_stData->ulNbVertices * 4, &p_ucVertex, 0) < 0)
        return;
    lNb = (ubiS16)p_stData->ulNbVertices;
    do {
        float *p_fVertex = (float *)p_ucVertex;

        p_fVertex[0] = d_stPoints[*p_xIndex].xX;
        p_fVertex[1] = d_stPoints[*p_xIndex].xY;
        p_fVertex[2] = d_stPoints[*p_xIndex].xZ;
        if (bNormals) {
            p_fVertex[3] = d_stNormals[*p_xIndex].xX;
            p_fVertex[4] = d_stNormals[*p_xIndex].xY;
            p_fVertex[5] = d_stNormals[*p_xIndex].xZ;
        }
        lNb--;
        p_ucVertex += (ulNbWords << 2) & 0x3FCu;
        p_xIndex += p_stElement->xNbUVSets + 1;
    } while ((ubiS16)lNb != 0);
    IDirect3DVertexBuffer8_Unlock(p_stVertexBuffer);
}

/* ==== Création des matériaux =============================================================================
 * EN: ==== Material creation ================================================================================== */

#define GLI_C_uwMatFlagUnknown1 0x0001          /* uiFlags : bit effacé à la création (rôle inconnu)
                                                 * EN: uiFlags: bit cleared at creation (role unknown) */
#define GLI_C_uwMatFlagUnknown2 0x0002          /* uiFlags : bit posé à la création (rôle inconnu)
                                                 * EN: uiFlags: bit set at creation (role unknown) */

/* 0x178910 : nouveau matériau (canal mémoire 0) : ambiante (0 ; 0,1 ; 0,1), diffuse (0,8 ; 0,8 ; 0,8), tous les
 * types, horloge des textures animées, étages de multitexture inutilisés
 * EN: new material (memory channel 0): ambient (0; 0.1; 0.1), diffuse (0.8; 0.8; 0.8), all types,
 * animated texture clock, unused multitexture stages */
void GLI_xCreateMaterial(GLI_tdstMaterial **p_p_stMaterial)
{
    GLI_tdstMaterial *p_stMaterial;

    *p_p_stMaterial = (GLI_tdstMaterial *)HMU_fn_p_vMalloc(sizeof(GLI_tdstMaterial), 0);
    (*p_p_stMaterial)->stAmbient.xR = 0.0f;
    (*p_p_stMaterial)->stAmbient.xG = 0.1f;
    (*p_p_stMaterial)->stAmbient.xB = 0.1f;
    (*p_p_stMaterial)->stDiffuse.xR = 0.8f;
    (*p_p_stMaterial)->stDiffuse.xG = 0.8f;
    (*p_p_stMaterial)->stDiffuse.xB = 0.8f;
    (*p_p_stMaterial)->xMaterialType = 0xFFFFFFFFu;
    (*p_p_stMaterial)->ulLastModified = 0;
    (*p_p_stMaterial)->ulMultiTextureType = 0;
    (*p_p_stMaterial)->p_stFirstAnimatedTextureNode = NULL;
    (*p_p_stMaterial)->p_stActualAnimatedTextureNode = NULL;
    (*p_p_stMaterial)->lNumberOfDisplayNode = 0;
    (*p_p_stMaterial)->xActualDisplayTimeSinceStartOfLastTexture = GLI_g_xCyclingTexturesTime;
    (*p_p_stMaterial)->lActualRefreshNumber = GLI_g_ulCyclingTexturesFrame;
    (*p_p_stMaterial)->uiFlags &= (ubiU16)~GLI_C_uwMatFlagUnknown1;
    (*p_p_stMaterial)->uiFlags |= GLI_C_uwMatFlagUnknown2;
    p_stMaterial = *p_p_stMaterial;
    GLI_Material_fn_vInitMultiTexturePart(p_stMaterial);
}

/* ==== Listes de tri ======================================================================================
 * EN: ==== Sort lists ========================================================================================= */

#define GLI_C_xNoFogFar -10001.0f              /* xFogFar d'un élément sans brouillard
                                                * EN: xFogFar of an element without fog */

/* 0x116970 : met un élément à dessiner en attente dans la liste : objet, matrices, jeu de lumières, brouillard,
 * éclairage précalculé et masque courants ; puis l'insère dans la liste triée par clé (après les éléments de même
 * clé). Un bloc plein passe au suivant, alloué au besoin (mode d'allocation fixe).
 * EN: queue an element to draw in the list: current object, matrices, light set, fog,
 * precomputed lighting and mask; then insert it into the list sorted by key (after elements of the same
 * key). A full block moves to the next, allocated as needed (fixed allocation mode). */
void GLI_v_AddNodeInList(void *p_vNode, ubiU32 ulZ, GLI_tdstZListe *p_stList, ubiS32 lType)
{
    GLI_tdstZListe *p_stMainList;
    GLI_tdstZNode *p_stNode, *p_stPrev, *p_stCur;
    tdstFogParams *p_stFog;

    if (p_stList->ulNbNodesInBlock == GLI_C_lZNodesPerBlock) {
        GLI_tdstZNodeBlock *p_stNext;

        if (p_stList->ulCurrentNodeBlock == p_stList->ulNbNodeBlocks) {
            GAM_fn_vPushAllocMode(0);
            p_stList->p_stCurrentNodeBlock->p_stNext =
                (GLI_tdstZNodeBlock *)HMU_fn_p_vMalloc(sizeof(GLI_tdstZNodeBlock), 1);
            GAM_fn_vPopAllocMode();
            p_stList->p_stCurrentNodeBlock->p_stNext->p_stNext = NULL;
            p_stList->ulNbNodeBlocks++;
        }
        p_stNext = p_stList->p_stCurrentNodeBlock->p_stNext;
        p_stList->p_stCurrentNodeBlock = p_stNext;
        p_stList->ulCurrentNodeBlock++;
        p_stList->p_stCurrentNode = p_stNext->a_stNodes;
        p_stList->ulNbNodesInBlock = 0;
    }
    p_stList->p_stCurrentNode->p_vObject = p_vNode;
    p_stList->p_stCurrentNode->p_stIPO = GLI_g_p_stCurrentIPO;
    p_stList->p_stCurrentNode->p_stGeometricObject = GLI_BIG_GLOBALS->p_stCurrentObject;
    p_stList->p_stCurrentNode->ulZ = ulZ;
    p_stList->p_stCurrentNode->p_stRLI = GLI_g_p_stRLIForNextObject;
    p_stList->p_stCurrentNode->p_stWorldMatrix = GLI_BIG_GLOBALS->p_stZList->p_stCurrentMatrix;
    R3_MemMove(&p_stList->p_stCurrentNode->stMatrix, GLI_BIG_GLOBALS->p_stCurrentMatrix,
               sizeof(MAT_tdstTransformation));
    p_stMainList = GLI_BIG_GLOBALS->p_stZList;
    if ((p_stMainList->ulLightSetFlags & GLI_C_ulLightSetUsed) == 0) {
        p_stMainList->ulLightSetIndexInBlock++;
        GLI_BIG_GLOBALS->p_stZList->ulLightSetFlags |= GLI_C_ulLightSetUsed;
    }
    p_stList->p_stCurrentNode->p_stLightSet = GLI_BIG_GLOBALS->p_stZList->p_stCurrentLightSet;
    p_stFog = GLI_BIG_GLOBALS->p_stFogParams;
    if (p_stFog != NULL)
        R3_MemMove(p_stList->p_stCurrentNode->a20_ucFogParams, p_stFog, 36);
    else
        p_stList->p_stCurrentNode->xFogFar = GLI_C_xNoFogFar;
    p_stList->p_stCurrentNode->ulDrawMask = GLI_BIG_GLOBALS->ulCurrentDrawMask;
    p_stList->p_stCurrentNode->lFakeInstanceTexture = HIE_g_lFakeInstanceTexture;
    p_stList->p_stCurrentNode->lFakeInstanceMaterial = HIE_g_lFakeInstanceMaterial;
    p_stList->p_stCurrentNode->lType = lType;
    p_stList->p_stCurrentNode->lSortKey = GLI_g_lCurrentSortKey;
    p_stNode = p_stList->p_stCurrentNode;
    p_stList->p_stCurrentNode = p_stNode + 1;
    p_stList->ulNbNodesInBlock++;

    p_stPrev = p_stList->p_stFirstSortedNode;
    if (p_stPrev == NULL) {
        p_stNode->p_stNextSorted = NULL;
        p_stList->p_stFirstSortedNode = p_stNode;
        return;
    }
    if (p_stPrev->lSortKey > p_stNode->lSortKey) {
        p_stNode->p_stNextSorted = p_stPrev;
        p_stList->p_stFirstSortedNode = p_stNode;
        return;
    }
    for (p_stCur = p_stPrev->p_stNextSorted; p_stCur != NULL; p_stCur = p_stCur->p_stNextSorted) {
        if (p_stNode->lSortKey < p_stCur->lSortKey) {
            p_stNode->p_stNextSorted = p_stCur;
            p_stPrev->p_stNextSorted = p_stNode;
            return;
        }
        p_stPrev = p_stCur;
    }
    p_stNode->p_stNextSorted = NULL;
    p_stPrev->p_stNextSorted = p_stNode;
}

/* ==== Rendu dans une texture, volumes d'ombre (faces avant) ==============================================
 * EN: ==== Render to texture, shadow volumes (front faces) ==================================================== */

#define D3DFMT_D16 80
#define D3DUSAGE_RENDERTARGET 1
#define D3DSHADE_FLAT 1
#define D3DSTENCILOP_INCR 7

/* 0x1150d0 : faces avant des volumes d'ombre : incrémentent le stencil (sans texture, ni profondeur, ni couleur
 * écrites)
 * EN: front faces of the shadow volumes: increment the stencil (without texture, depth, or color
 * writes) */
void GLI_fn_vDisplayShadowVolumeWithStencil_SetFrontFaces(GLD_tdstViewportAttributes *p_stVpt)
{
    (void)p_stVpt;
    if (GLI_DX8_g_stRenderStates.ulZWriteEnable != 0) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ZWRITEENABLE, 0);
        GLI_DX8_g_stRenderStates.ulZWriteEnable = 0;
    }
    if (GLI_DX8_g_stRenderStates.ulAlphaBlendEnable != 1) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_ALPHABLENDENABLE, 1);
        GLI_DX8_g_stRenderStates.ulAlphaBlendEnable = 1;
    }
    if (GLI_DX8_g_stRenderStates.ulSrcBlend != D3DBLEND_ZERO) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_SRCBLEND, D3DBLEND_ZERO);
        GLI_DX8_g_stRenderStates.ulSrcBlend = D3DBLEND_ZERO;
    }
    if (GLI_DX8_g_stRenderStates.ulDestBlend != D3DBLEND_ONE) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_DESTBLEND, D3DBLEND_ONE);
        GLI_DX8_g_stRenderStates.ulDestBlend = D3DBLEND_ONE;
    }
    if (GLI_DX8_g_stTextureStages.a_stStages[0].p_stTexture != NULL) {
        IDirect3DDevice8_SetTexture(GLI_DX8_g_p_stDevice, 0, NULL);
        GLI_DX8_g_stTextureStages.a_stStages[0].p_stTexture = NULL;
    }
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILENABLE, 1);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_SHADEMODE, D3DSHADE_FLAT);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILREF, 1);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILMASK, 0xFFFFFFFFu);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILWRITEMASK, 0xFFFFFFFFu);
    IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_STENCILPASS, D3DSTENCILOP_INCR);
    if (GLI_DX8_g_stRenderStates.xCullMode != (float)D3DCULL_CCW) {
        IDirect3DDevice8_SetRenderState(GLI_DX8_g_p_stDevice, D3DRS_CULLMODE, D3DCULL_CCW);
        GLI_DX8_g_stRenderStates.xCullMode = (float)D3DCULL_CCW;
    }
}

/* 0xee0c0 : rendu dans une texture : texture 512 x 512 (cible de rendu si possible) et son tampon de profondeur
 * créés au premier appel, puis la scène passe sur cette cible (profondeur effacée)
 * EN: render to texture: 512 x 512 texture (render target if possible) and its depth buffer
 * created on the first call, then the scene switches to this target (depth cleared) */
void GLI_fn_vCreateTextureForRendering(void)
{
    IDirect3DTexture8 *p_stDX8Texture = NULL;

    if (GLI_g_hTextureForRendering == NULL ||
        GLI_M_p_stDX8Texture((GLI_tdstTexture *)GLI_g_hTextureForRendering) == NULL) {
        DX8_tdstSurfaceDesc stDesc;
        DX8_HRESULT hResult;

        IDirect3DSurface8_GetDesc(GLI_DX8_g_p_stBackBuffer, &stDesc);
        hResult = D3DXCreateTexture(GLI_DX8_g_p_stDevice, GLI_C_ulBlitTextureSize, GLI_C_ulBlitTextureSize, 1,
                                    D3DUSAGE_RENDERTARGET, stDesc.eFormat, 0 /* D3DPOOL_DEFAULT */, &p_stDX8Texture);
        if (hResult < 0) {
            hResult = D3DXCreateTexture(GLI_DX8_g_p_stDevice, GLI_C_ulBlitTextureSize, GLI_C_ulBlitTextureSize, 1, 0,
                                        stDesc.eFormat, 0 /* D3DPOOL_DEFAULT */, &p_stDX8Texture);
            if (hResult < 0) {
                char szError[512];

                D3DXGetErrorStringA(hResult, szError, sizeof(szError));
                printf("%s\n", szError);
                return;
            }
        }
        hResult = IDirect3DDevice8_CreateDepthStencilSurface(GLI_DX8_g_p_stDevice, GLI_C_ulBlitTextureSize,
                                                             GLI_C_ulBlitTextureSize, D3DFMT_D16, 0,
                                                             &GLI_DX8_g_p_stRenderTextureZBuffer);
        if (hResult < 0) {
            GLI_DRV_fn_vDX8Error(hResult);
            return;
        }
        if (GLI_g_hTextureForRendering == NULL) {
            GLI_g_hTextureForRendering = GLI_pstCreateTemporaryTexture(GLI_C_ulBlitTextureSize, GLI_C_ulBlitTextureSize);
            TEX_vSetTextureCyclingMode((GLI_tdstTexture *)GLI_g_hTextureForRendering, 0);
            TEX_vSetTextureQualityLevel((GLI_tdstTexture *)GLI_g_hTextureForRendering, 30);
            TEX_vSetTextureTilingMode((GLI_tdstTexture *)GLI_g_hTextureForRendering, 0, 0);
            strcpy(((GLI_tdstTexture *)GLI_g_hTextureForRendering)->a128_cFileName, "RenderingTexture");
            ((GLI_tdstTexture *)GLI_g_hTextureForRendering)->lNumberOfLod = 1;
        }
        ((GLI_tdstTexture *)GLI_g_hTextureForRendering)->p_stSpecParam = p_stDX8Texture;
        ((GLI_tdstTexture *)GLI_g_hTextureForRendering)->bIsAvailable = 1;
        IDirect3DTexture8_GetSurfaceLevel(p_stDX8Texture, 0, &GLI_DX8_g_p_stRenderTextureSurface);
    }
    IDirect3DDevice8_GetDepthStencilSurface(GLI_DX8_g_p_stDevice, &GLI_DX8_g_p_stZBuffer);
    IDirect3DDevice8_EndScene(GLI_DX8_g_p_stDevice);
    IDirect3DDevice8_SetRenderTarget(GLI_DX8_g_p_stDevice, GLI_DX8_g_p_stRenderTextureSurface,
                                     GLI_DX8_g_p_stRenderTextureZBuffer);
    GLI_ClearZBufferRegion(0, 0, 0, 0);
    IDirect3DDevice8_BeginScene(GLI_DX8_g_p_stDevice);
}

/* ==== Vague 5 (lot affichage) : verrouillage du tampon 3D des sprites ====================================
 * EN: ==== Wave 5 (display batch): locking the 3D sprite buffer =============================================== */

#define D3DLOCK_NOOVERWRITE 0x1000u
#define GLI_C_lVB3DMaxVertices 4000

/* 0x10f6e0 : prépare l'ajout de ulNbVertices sommets au tampon 3D des sprites du monde. Tampon trop plein :
 * les sprites en attente sont dessinés et le tampon repart de zéro (verrou « discard ») ; sinon, si la texture du
 * matériau courant change, ils sont dessinés et le tampon est reverrouillé à la suite (« no overwrite »).
 * EN: prepare the addition of ulNbVertices vertices to the 3D buffer of world sprites. Buffer too full:
 * the pending sprites are drawn and the buffer starts over from zero ("discard" lock); otherwise, if the
 * texture of the current material changes, they are drawn and the buffer is relocked appending
 * ("no overwrite"). */
void M_LockVB3DOpt(ubiU32 ulNbVertices)
{
    DX8_HRESULT hResult;

    if ((ubiU32)GLI_g_lNbVerticesInVB3D + ulNbVertices < GLI_C_lVB3DMaxVertices) {
        if (GLI_g_ulWorldSpriteTexture ==
            (R3_uintptr_t)GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->a_stMultiMaterial[0].pst_Texture)
            return;
        GLI_vEndWorldSprites();
        GLI_g_p_stWorldSpriteMaterial = GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial;
        GLI_g_ulWorldSpriteTexture =
            (R3_uintptr_t)GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial->a_stMultiMaterial[0].pst_Texture;
        hResult = IDirect3DVertexBuffer8_Lock(GLI_g_p_stVB3DVertexBuffer, 0, 0, (ubiU8 **)&GLI_g_d_stVB3D,
                                              D3DLOCK_NOOVERWRITE);
        if (hResult < 0)
            GLI_g_d_stVB3D = NULL;
        else
            GLI_g_a_bVB3DLocked[GLI_g_ulCurrentVB3D] = 1;
        return;
    }
    GLI_vEndWorldSprites();
    hResult = IDirect3DVertexBuffer8_Lock(GLI_g_p_stVB3DVertexBuffer, 0, 0, (ubiU8 **)&GLI_g_d_stVB3D, D3DLOCK_DISCARD);
    if (hResult < 0) {
        GLI_g_d_stVB3D = NULL;
        return;
    }
    GLI_g_lNbVerticesInVB3D = 0;
    GLI_g_a_bVB3DLocked[GLI_g_ulCurrentVB3D] = 1;
    GLI_g_lFirstUndrawnVertexInVB3D = 0;
}

/* ==== Vague 5 (lot affichage) : bandes cinémascope =======================================================
 * EN: ==== Wave 5 (display batch): cinemascope bars =========================================================== */

extern GLI_tdstMaterial GLI_g_stCinemascopeMaterial;
extern ubiS32 GLI_g_bCinemascopeMaterialReady;

#define GLI_C_ulPercent 100

/* 0x104f20 : deux bandes noires, en haut (ulTopPercent % de la hauteur, + 1 ligne) et en bas (ulBottomPercent %)
 * EN: two black bars, at the top (ulTopPercent % of the height, + 1 line) and at the bottom (ulBottomPercent %) */
void GLI_fn_vDrawCinemascopeBorders(GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulTopPercent, ubiU32 ulBottomPercent)
{
    ubiU32 ulHeight, ulTop, ulBottom;

    if (GLI_g_bCinemascopeMaterialReady == 0) {
        memset(&GLI_g_stCinemascopeMaterial, 0, sizeof(GLI_tdstMaterial));
        GLI_Material_fn_vInitMultiTexturePart(&GLI_g_stCinemascopeMaterial);
        GLI_g_bCinemascopeMaterialReady = 1;
    }
    ulHeight = p_stVpt->ulInitialHeight;
    ulTop = ulHeight * ulTopPercent / GLI_C_ulPercent + 1;
    GLI_vDraw2DRectangleWithColor(0.0f, (float)p_stVpt->ulWidth, 0.0f, (float)(ubiS32)ulTop,
                                  &GLI_g_stCinemascopeMaterial, 0);
    ulBottom = ulHeight * ulBottomPercent / GLI_C_ulPercent;
    GLI_vDraw2DRectangleWithColor(0.0f, (float)p_stVpt->ulWidth, (float)(ubiS32)(ulTop + ulBottom - 1),
                                  (float)p_stVpt->ulInitialHeight, &GLI_g_stCinemascopeMaterial, 0);
}

/* ==== Lot affsys : listes de sprites générés (feuilles, pluie…) ======================================
 * EN: ==== Affsys batch: lists of generated sprites (leaves, rain…) ======================================= */

extern MTH3D_tdstVector GLI_g_stSpriteGenUp;
extern MTH3D_tdstVector GLI_g_stSpriteGenSide;
extern GLI_tdstCamera *GLI_g_p_stSpriteGenCamera;

void GLI_vDoTransparentTextureSelectionForSpritegen(void);
void MAT_fn_vFastInvert(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);

#define GLI_C_ulMaterialCopySize 392        /* octets du matériau recopiés dans le matériau de la liste
                                             * EN: material bytes copied into the list material */

/* 0x114b10 : début d'une liste de sprites générés : tampon de sommets (pluie), tampon d'index des quads et matériau
 * de la liste créés au besoin ; matériau courant recopié (défilement remis à 0) et choisi ; axes « largeur » et
 * « hauteur » des sprites d'après l'inverse de (caméra × matrice courante), multipliés par les tailles ; tampon
 * verrouillé (vidé) pour l'écriture des sommets
 * EN: start of a list of generated sprites: vertex buffer (rain), quad index buffer and list
 * material created as needed; current material copied (scrolling reset to 0) and selected; "width" and
 * "height" axes of the sprites from the inverse of (camera × current matrix), multiplied by the sizes; buffer
 * locked (discarded) for writing the vertices */
void GLI_vStartDrawWorldSpriteList(void *p_vUnused, float xSizeX, float xSizeY, GLD_tdstViewportAttributes *p_stVpt,
                                   ubiU32 ulUnused)
{
    MAT_tdstTransformation stMatrix;
    GLI_tdstCamera *p_stCam;

    (void)p_vUnused;
    (void)ulUnused;
    if (GLI_g_p_stRainVertexBuffer == NULL) {
        IDirect3DVertexBuffer8 *p_stVertexBuffer;
        ubiU32 ulUsage = 0x208;                 /* D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC */
        DX8_HRESULT hResult;

        if (!GLIDX8_fnc_IsTnLHardware())
            ulUsage |= 0x10;                    /* D3DUSAGE_SOFTWAREPROCESSING */
        hResult = IDirect3DDevice8_CreateVertexBuffer(GLI_DX8_g_p_stDevice, GLI_C_ulRainBufferSize, ulUsage,
                                                      GLI_C_ulRainFVF, 0 /* D3DPOOL_DEFAULT */, &p_stVertexBuffer);
        if (hResult < 0) {
            GLI_DRV_fn_vDX8Error(hResult);
            p_stVertexBuffer = NULL;
        }
        GLI_g_p_stRainVertexBuffer = p_stVertexBuffer;
    }
    if (GLI_g_p_stQuadIndexBuffer == NULL)
        GLI_g_p_stQuadIndexBuffer = GLI_lpCreateVertexBufferIndexArrayForSpriteGenQuads(GLI_C_ulNbRainQuads);
    if (GLI_g_p_stRainMaterial == NULL)
        GLI_xCreateMaterial(&GLI_g_p_stRainMaterial);
    R3_MemMove(GLI_g_p_stRainMaterial, GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial, GLI_C_ulMaterialCopySize);
    GLI_g_p_stRainMaterial->a_stMultiMaterial[0].xCurrentPosU = 0.0f;
    GLI_g_p_stRainMaterial->a_stMultiMaterial[0].xCurrentPosV = 0.0f;
    GLI_BIG_GLOBALS->p_stCurrentAnimatedMaterial = GLI_g_p_stRainMaterial;
    GLI_BIG_GLOBALS->d_xRLILightMapU = NULL;
    GLI_vDoTransparentTextureSelectionForSpritegen();
    p_stCam = (GLI_tdstCamera *)p_stVpt->p_vSpecificToXD->p_stCam;
    GLI_g_p_stSpriteGenCamera = p_stCam;
    MAT_fn_vCompose(&stMatrix, &p_stCam->stMatrix, GLI_BIG_GLOBALS->p_stCurrentMatrix);
    MAT_fn_vFastInvert(&stMatrix, &stMatrix);
    GLI_g_stSpriteGenSide.xX = stMatrix.stTransformMatrix.stCol_0.xX * xSizeX;
    GLI_g_stSpriteGenSide.xY = stMatrix.stTransformMatrix.stCol_0.xY * xSizeX;
    GLI_g_stSpriteGenSide.xZ = stMatrix.stTransformMatrix.stCol_0.xZ * xSizeX;
    GLI_g_stSpriteGenUp.xX = stMatrix.stTransformMatrix.stCol_1.xX * xSizeY;
    GLI_g_stSpriteGenUp.xY = stMatrix.stTransformMatrix.stCol_1.xY * xSizeY;
    GLI_g_stSpriteGenUp.xZ = stMatrix.stTransformMatrix.stCol_1.xZ * xSizeY;
    if (GLI_g_p_stRainVertexBuffer == NULL) {
        GLI_g_p_ucRainVertices = NULL;
        return;
    }
    if (IDirect3DVertexBuffer8_Lock(GLI_g_p_stRainVertexBuffer, 0, 0, &GLI_g_p_ucRainVertices, D3DLOCK_DISCARD) < 0)
        GLI_g_p_ucRainVertices = NULL;
    else
        GLI_g_p_ucRainCurrentVertex = GLI_g_p_ucRainVertices;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU32 GLI_DX8_g_eAdapterFormat = 0x16u;   /* données+0x1012c */
IDirect3DSurface8 *GLI_DX8_g_p_stBackBuffer;   /* données+0x18adc4 */
IDirect3D8 *GLI_DX8_g_p_stD3D;   /* données+0x18b280 */
IDirect3DSurface8 *GLI_DX8_g_p_stRenderTextureSurface;   /* données+0x18ac04 */
IDirect3DSurface8 *GLI_DX8_g_p_stRenderTextureZBuffer;   /* données+0x18abfc */
IDirect3DSurface8 *GLI_DX8_g_p_stZBuffer;   /* données+0x18ac00 */
GLI_tdstDX8DriverInfo GLI_DX8_g_stDriverInfo;   /* données+0x18ab00 */
GLI_tdstDX8RenderStates GLI_DX8_g_stRenderStates;   /* données+0x18ac14 */
GLI_tdstDX8TextureStages GLI_DX8_g_stTextureStages;   /* données+0x18ac60 */
char GLI_DX8_g_szErrorString[512];   /* données+0x18af20 */
ubiU8 GLI_DX8_g_ucSceneMarker = 0xffu;   /* données+0x446c */
ubiU32 GLI_DX8_g_ulSavedZEnable = 0x1u;   /* données+0x10158 */
ubiS32 GLI_g_a2_lGeometricArraySize[2];   /* données+0x19ae28 */
IDirect3DVertexBuffer8 *GLI_g_a2_p_stGeometricArrayVB[2];   /* données+0x19ae38 */
void *GLI_g_a2_p_vGeometricArrayCopy[2];   /* données+0x19ae30 */
ubiU8 GLI_g_a_bVB3DLocked[4];   /* données+0x19a5c4 */
ubiS32 GLI_g_bCinemascopeMaterialReady;   /* données+0x448c */
ubiU8 GLI_g_bSinusTableNotComputed = 0x1u;   /* données+0x44ac */
ubiS8 GLI_g_cCurrentGeometricArray;   /* données+0x19ade8 */
ubiS32 GLI_g_lCurrentSortKey;   /* données+0x271c3c */
GLI_tdstMaterial *GLI_g_p_stMaterialForBlit;   /* données+0x18ac0c */
GLI_tdstMaterial *GLI_g_p_stRainMaterial;   /* données+0x19a600 */
IDirect3DVertexBuffer8 *GLI_g_p_stRainVertexBuffer;   /* données+0x19a610 */
IDirect3DVertexBuffer8 *GLI_g_p_stSprite2VertexBuffer;   /* données+0x19a5b0 */
GLI_tdstCamera *GLI_g_p_stSpriteGenCamera;   /* données+0x19a648 */
GLI_tdstTexture *GLI_g_p_stTextureForBlit;   /* données+0x18ac10 */
GLI_tdstMaterial *GLI_g_p_stWorldSpriteMaterial;   /* données+0x19a5d4 */
ubiU8 *GLI_g_p_ucRainCurrentVertex;   /* données+0x19a604 */
ubiU8 *GLI_g_p_ucRainVertices;   /* données+0x19a608 */
void *GLI_g_p_vSprite2Vertices;   /* données+0x19a5a8 */
GLI_tdstMaterial GLI_g_stCinemascopeMaterial;   /* données+0x18b3e0 */
char GLI_g_szSnapShotExtension[4] = {66, 109, 112, 0};   /* données+0x10130 */
ubiU32 GLI_g_ulNbRainVertices;   /* données+0x19a614 */
ubiU32 GLI_g_ulNbSprite2Vertices;   /* données+0x19a5b8 */
R3_uintptr_t GLI_g_ulWorldSpriteTexture;   /* données+0x19a5d0 */
ubiS32 HIE_g_lFakeInstanceMaterial;   /* données+0x19adac */
ubiS32 HIE_g_lFakeInstanceTexture;   /* données+0x19adb0 */
#endif /* R3_NATIVE */
