/*
 * gli_dx8.h — interfaces Direct3D 8 telles que les imite IndirectX (couche DirectX 8 du portage Mac de Zonic),
 * vues du moteur. En-tête de types seul (aucun prototype de fonction du jeu) : GLI, HEA, WAT, SHW, VIG…
 * l'incluent.
 *
 * Les objets IndirectX sont des objets C++ (CodeWarrior) : premier mot = table des méthodes virtuelles. Disposition
 * des tables mesurée sur les appels du code (décalage = 8 + 4 × (rang D3D8 + 1 si rang ≥ 3)) :
 *  - 2 mots d'en-tête (CodeWarrior : informations de type et décalage) ;
 *  - QueryInterface, AddRef, Release (rangs 0 à 2 de IUnknown) ;
 *  - un mot de plus (destructeur virtuel, supposé) ;
 *  - puis les méthodes dans l'ordre de d3d8.h (ex. IDirect3DDevice8::Clear, rang 36 : +156 ; SetRenderState,
 *    rang 50 : +212 ; SetTextureStageState, rang 63 : +264 ; IDirect3D8::CheckDeviceFormat, rang 10 : +52).
 * Les méthodes sont appelées par pointeur (vecteurs de transition CFM de la bibliothèque IndirectX) ; macros
 * d'appel au style de l'interface C de d3d8.h : IDirect3DDevice8_SetRenderState(p, …).
 * Les types des paramètres sont ceux de d3d8.h (DWORD/UINT : ubiU32, HRESULT : ubiS32, float : float).
 *
 * EN: gli_dx8.h — Direct3D 8 interfaces as imitated by IndirectX (DirectX 8 layer of Zonic's Mac port),
 * as seen by the engine. Types-only header (no prototype of a game function): GLI, HEA, WAT, SHW, VIG…
 * include it.
 *
 * IndirectX objects are C++ objects (CodeWarrior): first word = virtual method table. Table layout
 * measured on the code's calls (offset = 8 + 4 × (D3D8 rank + 1 if rank ≥ 3)):
 *  - 2 header words (CodeWarrior: type information and offset);
 *  - QueryInterface, AddRef, Release (ranks 0 to 2 of IUnknown);
 *  - one more word (virtual destructor, assumed);
 *  - then the methods in d3d8.h order (e.g. IDirect3DDevice8::Clear, rank 36: +156; SetRenderState,
 *    rank 50: +212; SetTextureStageState, rank 63: +264; IDirect3D8::CheckDeviceFormat, rank 10: +52).
 * The methods are called by pointer (CFM transition vectors of the IndirectX library); call macros
 * in the style of the C interface of d3d8.h: IDirect3DDevice8_SetRenderState(p, …).
 * The parameter types are those of d3d8.h (DWORD/UINT: ubiU32, HRESULT: ubiS32, float: float).
 */
#ifndef R3_GLI_DX8_H
#define R3_GLI_DX8_H

#include "../platform/r3_base.h"

typedef ubiS32 DX8_HRESULT;

typedef struct IDirect3D8_ IDirect3D8;
typedef struct IDirect3DDevice8_ IDirect3DDevice8;
typedef struct IDirect3DTexture8_ IDirect3DTexture8;
typedef struct IDirect3DSurface8_ IDirect3DSurface8;
typedef struct IDirect3DVertexBuffer8_ IDirect3DVertexBuffer8;
typedef struct IDirect3DIndexBuffer8_ IDirect3DIndexBuffer8;

#define DX8_M_IUnknownMethods(tdstThis)                                                                   \
    void *a2_pvHeader[2];                       /* en-tête de la table (CodeWarrior) | EN: table header (CodeWarrior) */                   \
    DX8_HRESULT (*QueryInterface)(tdstThis *p_stThis, const void *p_stIID, void **p_pvObject);           \
    ubiU32 (*AddRef)(tdstThis *p_stThis);                                                                \
    ubiU32 (*Release)(tdstThis *p_stThis);                                                               \
    void *p_vDestructor;                        /* méthode virtuelle propre à IndirectX (supposé)
                                                 * EN: virtual method specific to IndirectX (assumed) */

/* ---- IDirect3D8 ----------------------------------------------------------------------------------- */
typedef struct IDirect3D8Vtbl {
    DX8_M_IUnknownMethods(IDirect3D8)
    DX8_HRESULT (*RegisterSoftwareDevice)(IDirect3D8 *p_stThis, void *p_vInit);
    ubiU32 (*GetAdapterCount)(IDirect3D8 *p_stThis);
    DX8_HRESULT (*GetAdapterIdentifier)(IDirect3D8 *p_stThis, ubiU32 ulAdapter, ubiU32 ulFlags, void *p_stId);
    ubiU32 (*GetAdapterModeCount)(IDirect3D8 *p_stThis, ubiU32 ulAdapter);
    DX8_HRESULT (*EnumAdapterModes)(IDirect3D8 *p_stThis, ubiU32 ulAdapter, ubiU32 ulMode, void *p_stMode);
    DX8_HRESULT (*GetAdapterDisplayMode)(IDirect3D8 *p_stThis, ubiU32 ulAdapter, void *p_stMode);
    DX8_HRESULT (*CheckDeviceType)(IDirect3D8 *p_stThis, ubiU32 ulAdapter, ubiU32 eDevType, ubiU32 eDisplayFormat,
                                   ubiU32 eBackBufferFormat, ubiS32 bWindowed);
    DX8_HRESULT (*CheckDeviceFormat)(IDirect3D8 *p_stThis, ubiU32 ulAdapter, ubiU32 eDevType, ubiU32 eAdapterFormat,
                                     ubiU32 ulUsage, ubiU32 eResType, ubiU32 eCheckFormat);
    DX8_HRESULT (*CheckDeviceMultiSampleType)(IDirect3D8 *p_stThis, ubiU32 ulAdapter, ubiU32 eDevType,
                                              ubiU32 eFormat, ubiS32 bWindowed, ubiU32 eMultiSample);
    DX8_HRESULT (*CheckDepthStencilMatch)(IDirect3D8 *p_stThis, ubiU32 ulAdapter, ubiU32 eDevType,
                                          ubiU32 eAdapterFormat, ubiU32 eRenderTargetFormat,
                                          ubiU32 eDepthStencilFormat);
    DX8_HRESULT (*GetDeviceCaps)(IDirect3D8 *p_stThis, ubiU32 ulAdapter, ubiU32 eDevType, void *p_stCaps);
    void *(*GetAdapterMonitor)(IDirect3D8 *p_stThis, ubiU32 ulAdapter);
    DX8_HRESULT (*CreateDevice)(IDirect3D8 *p_stThis, ubiU32 ulAdapter, ubiU32 eDevType, void *hFocusWindow,
                                ubiU32 ulBehaviorFlags, void *p_stParams, IDirect3DDevice8 **p_p_stDevice);
} IDirect3D8Vtbl;
struct IDirect3D8_ { const IDirect3D8Vtbl *lpVtbl; };

#define IDirect3D8_Release(p) (p)->lpVtbl->Release(p)
#define IDirect3D8_CheckDeviceFormat(p, a, b, c, d, e, f) (p)->lpVtbl->CheckDeviceFormat(p, a, b, c, d, e, f)
#define IDirect3D8_GetAdapterIdentifier(p, a, b, c) (p)->lpVtbl->GetAdapterIdentifier(p, a, b, c)
#define IDirect3D8_GetDeviceCaps(p, a, b, c) (p)->lpVtbl->GetDeviceCaps(p, a, b, c)

/* ---- IDirect3DDevice8 ----------------------------------------------------------------------------- */
typedef struct IDirect3DDevice8Vtbl {
    DX8_M_IUnknownMethods(IDirect3DDevice8)
    DX8_HRESULT (*TestCooperativeLevel)(IDirect3DDevice8 *p_stThis);                         /* 3 */
    ubiU32 (*GetAvailableTextureMem)(IDirect3DDevice8 *p_stThis);
    DX8_HRESULT (*ResourceManagerDiscardBytes)(IDirect3DDevice8 *p_stThis, ubiU32 ulBytes);
    DX8_HRESULT (*GetDirect3D)(IDirect3DDevice8 *p_stThis, IDirect3D8 **p_p_stD3D);
    DX8_HRESULT (*GetDeviceCaps)(IDirect3DDevice8 *p_stThis, void *p_stCaps);
    DX8_HRESULT (*GetDisplayMode)(IDirect3DDevice8 *p_stThis, void *p_stMode);
    DX8_HRESULT (*GetCreationParameters)(IDirect3DDevice8 *p_stThis, void *p_stParams);
    DX8_HRESULT (*SetCursorProperties)(IDirect3DDevice8 *p_stThis, ubiU32 ulX, ubiU32 ulY,
                                       IDirect3DSurface8 *p_stBitmap);
    void (*SetCursorPosition)(IDirect3DDevice8 *p_stThis, ubiU32 ulX, ubiU32 ulY, ubiU32 ulFlags);
    ubiS32 (*ShowCursor)(IDirect3DDevice8 *p_stThis, ubiS32 bShow);
    DX8_HRESULT (*CreateAdditionalSwapChain)(IDirect3DDevice8 *p_stThis, void *p_stParams, void **p_p_stSwap);
    DX8_HRESULT (*Reset)(IDirect3DDevice8 *p_stThis, void *p_stParams);
    DX8_HRESULT (*Present)(IDirect3DDevice8 *p_stThis, const void *p_stSrcRect, const void *p_stDstRect,
                           void *hDestWindow, const void *p_stDirtyRegion);
    DX8_HRESULT (*GetBackBuffer)(IDirect3DDevice8 *p_stThis, ubiU32 ulIndex, ubiU32 eType,
                                 IDirect3DSurface8 **p_p_stSurface);
    DX8_HRESULT (*GetRasterStatus)(IDirect3DDevice8 *p_stThis, void *p_stStatus);
    void (*SetGammaRamp)(IDirect3DDevice8 *p_stThis, ubiU32 ulFlags, const void *p_stRamp);
    void (*GetGammaRamp)(IDirect3DDevice8 *p_stThis, void *p_stRamp);
    DX8_HRESULT (*CreateTexture)(IDirect3DDevice8 *p_stThis, ubiU32 ulWidth, ubiU32 ulHeight, ubiU32 ulLevels,
                                 ubiU32 ulUsage, ubiU32 eFormat, ubiU32 ePool, IDirect3DTexture8 **p_p_stTexture);
    void *CreateVolumeTexture;
    void *CreateCubeTexture;
    DX8_HRESULT (*CreateVertexBuffer)(IDirect3DDevice8 *p_stThis, ubiU32 ulLength, ubiU32 ulUsage, ubiU32 ulFVF,
                                      ubiU32 ePool, IDirect3DVertexBuffer8 **p_p_stVB);
    DX8_HRESULT (*CreateIndexBuffer)(IDirect3DDevice8 *p_stThis, ubiU32 ulLength, ubiU32 ulUsage, ubiU32 eFormat,
                                     ubiU32 ePool, IDirect3DIndexBuffer8 **p_p_stIB);
    void *CreateRenderTarget;
    DX8_HRESULT (*CreateDepthStencilSurface)(IDirect3DDevice8 *p_stThis, ubiU32 ulWidth, ubiU32 ulHeight,
                                             ubiU32 eFormat, ubiU32 eMultiSample, IDirect3DSurface8 **p_p_stSurface);
    DX8_HRESULT (*CreateImageSurface)(IDirect3DDevice8 *p_stThis, ubiU32 ulWidth, ubiU32 ulHeight, ubiU32 eFormat,
                                      IDirect3DSurface8 **p_p_stSurface);
    DX8_HRESULT (*CopyRects)(IDirect3DDevice8 *p_stThis, IDirect3DSurface8 *p_stSrc, const void *p_stSrcRects,
                             ubiU32 ulNbRects, IDirect3DSurface8 *p_stDst, const void *p_stDstPoints);
    DX8_HRESULT (*UpdateTexture)(IDirect3DDevice8 *p_stThis, void *p_stSrc, void *p_stDst);
    DX8_HRESULT (*GetFrontBuffer)(IDirect3DDevice8 *p_stThis, IDirect3DSurface8 *p_stDst);
    DX8_HRESULT (*SetRenderTarget)(IDirect3DDevice8 *p_stThis, IDirect3DSurface8 *p_stRenderTarget,
                                   IDirect3DSurface8 *p_stZStencil);
    DX8_HRESULT (*GetRenderTarget)(IDirect3DDevice8 *p_stThis, IDirect3DSurface8 **p_p_stRenderTarget);
    DX8_HRESULT (*GetDepthStencilSurface)(IDirect3DDevice8 *p_stThis, IDirect3DSurface8 **p_p_stZStencil);
    DX8_HRESULT (*BeginScene)(IDirect3DDevice8 *p_stThis);                                   /* 34 */
    DX8_HRESULT (*EndScene)(IDirect3DDevice8 *p_stThis);
    DX8_HRESULT (*Clear)(IDirect3DDevice8 *p_stThis, ubiU32 ulCount, const void *p_stRects, ubiU32 ulFlags,
                         ubiU32 ulColor, float fZ, ubiU32 ulStencil);
    DX8_HRESULT (*SetTransform)(IDirect3DDevice8 *p_stThis, ubiU32 eState, const void *p_stMatrix);
    DX8_HRESULT (*GetTransform)(IDirect3DDevice8 *p_stThis, ubiU32 eState, void *p_stMatrix);
    DX8_HRESULT (*MultiplyTransform)(IDirect3DDevice8 *p_stThis, ubiU32 eState, const void *p_stMatrix);
    DX8_HRESULT (*SetViewport)(IDirect3DDevice8 *p_stThis, const void *p_stViewport);        /* 40 */
    DX8_HRESULT (*GetViewport)(IDirect3DDevice8 *p_stThis, void *p_stViewport);
    DX8_HRESULT (*SetMaterial)(IDirect3DDevice8 *p_stThis, const void *p_stMaterial);
    DX8_HRESULT (*GetMaterial)(IDirect3DDevice8 *p_stThis, void *p_stMaterial);
    DX8_HRESULT (*SetLight)(IDirect3DDevice8 *p_stThis, ubiU32 ulIndex, const void *p_stLight);
    DX8_HRESULT (*GetLight)(IDirect3DDevice8 *p_stThis, ubiU32 ulIndex, void *p_stLight);
    DX8_HRESULT (*LightEnable)(IDirect3DDevice8 *p_stThis, ubiU32 ulIndex, ubiS32 bEnable);
    DX8_HRESULT (*GetLightEnable)(IDirect3DDevice8 *p_stThis, ubiU32 ulIndex, ubiS32 *p_bEnable);
    DX8_HRESULT (*SetClipPlane)(IDirect3DDevice8 *p_stThis, ubiU32 ulIndex, const float *p_fPlane);
    DX8_HRESULT (*GetClipPlane)(IDirect3DDevice8 *p_stThis, ubiU32 ulIndex, float *p_fPlane);
    DX8_HRESULT (*SetRenderState)(IDirect3DDevice8 *p_stThis, ubiU32 eState, ubiU32 ulValue); /* 50 */
    DX8_HRESULT (*GetRenderState)(IDirect3DDevice8 *p_stThis, ubiU32 eState, ubiU32 *p_ulValue);
    void *BeginStateBlock;
    void *EndStateBlock;
    void *ApplyStateBlock;
    void *CaptureStateBlock;
    void *DeleteStateBlock;
    void *CreateStateBlock;
    void *SetClipStatus;
    void *GetClipStatus;
    DX8_HRESULT (*GetTexture)(IDirect3DDevice8 *p_stThis, ubiU32 ulStage, void **p_p_stTexture); /* 60 */
    DX8_HRESULT (*SetTexture)(IDirect3DDevice8 *p_stThis, ubiU32 ulStage, void *p_stTexture);
    DX8_HRESULT (*GetTextureStageState)(IDirect3DDevice8 *p_stThis, ubiU32 ulStage, ubiU32 eType,
                                        ubiU32 *p_ulValue);
    DX8_HRESULT (*SetTextureStageState)(IDirect3DDevice8 *p_stThis, ubiU32 ulStage, ubiU32 eType, ubiU32 ulValue);
    DX8_HRESULT (*ValidateDevice)(IDirect3DDevice8 *p_stThis, ubiU32 *p_ulNumPasses);
    void *GetInfo;
    DX8_HRESULT (*SetPaletteEntries)(IDirect3DDevice8 *p_stThis, ubiU32 ulPalette, const void *p_stEntries);
    DX8_HRESULT (*GetPaletteEntries)(IDirect3DDevice8 *p_stThis, ubiU32 ulPalette, void *p_stEntries);
    DX8_HRESULT (*SetCurrentTexturePalette)(IDirect3DDevice8 *p_stThis, ubiU32 ulPalette);
    DX8_HRESULT (*GetCurrentTexturePalette)(IDirect3DDevice8 *p_stThis, ubiU32 *p_ulPalette);
    DX8_HRESULT (*DrawPrimitive)(IDirect3DDevice8 *p_stThis, ubiU32 eType, ubiU32 ulStartVertex,
                                 ubiU32 ulPrimitiveCount);                                   /* 70 */
    DX8_HRESULT (*DrawIndexedPrimitive)(IDirect3DDevice8 *p_stThis, ubiU32 eType, ubiU32 ulMinIndex,
                                        ubiU32 ulNumVertices, ubiU32 ulStartIndex, ubiU32 ulPrimCount);
    DX8_HRESULT (*DrawPrimitiveUP)(IDirect3DDevice8 *p_stThis, ubiU32 eType, ubiU32 ulPrimitiveCount,
                                   const void *p_vVertexData, ubiU32 ulStride);
    DX8_HRESULT (*DrawIndexedPrimitiveUP)(IDirect3DDevice8 *p_stThis, ubiU32 eType, ubiU32 ulMinIndex,
                                          ubiU32 ulNumVertices, ubiU32 ulPrimitiveCount, const void *p_vIndexData,
                                          ubiU32 eIndexFormat, const void *p_vVertexData, ubiU32 ulStride);
    void *ProcessVertices;
    DX8_HRESULT (*CreateVertexShader)(IDirect3DDevice8 *p_stThis, const ubiU32 *p_ulDeclaration,
                                      const ubiU32 *p_ulFunction, ubiU32 *p_ulHandle, ubiU32 ulUsage);
    DX8_HRESULT (*SetVertexShader)(IDirect3DDevice8 *p_stThis, ubiU32 ulHandle);
    DX8_HRESULT (*GetVertexShader)(IDirect3DDevice8 *p_stThis, ubiU32 *p_ulHandle);
    DX8_HRESULT (*DeleteVertexShader)(IDirect3DDevice8 *p_stThis, ubiU32 ulHandle);
    void *SetVertexShaderConstant;
    void *GetVertexShaderConstant;                                                           /* 80 */
    void *GetVertexShaderDeclaration;
    void *GetVertexShaderFunction;
    DX8_HRESULT (*SetStreamSource)(IDirect3DDevice8 *p_stThis, ubiU32 ulStream, IDirect3DVertexBuffer8 *p_stVB,
                                   ubiU32 ulStride);
    void *GetStreamSource;
    DX8_HRESULT (*SetIndices)(IDirect3DDevice8 *p_stThis, IDirect3DIndexBuffer8 *p_stIB, ubiU32 ulBaseVertex);
    void *GetIndices;
    void *CreatePixelShader;
    void *SetPixelShader;
    void *GetPixelShader;
    void *DeletePixelShader;                                                                 /* 90 */
    void *SetPixelShaderConstant;
    void *GetPixelShaderConstant;
    void *GetPixelShaderFunction;
    void *DrawRectPatch;
    void *DrawTriPatch;
    void *DeletePatch;
} IDirect3DDevice8Vtbl;
struct IDirect3DDevice8_ { const IDirect3DDevice8Vtbl *lpVtbl; };

#define IDirect3DDevice8_Release(p) (p)->lpVtbl->Release(p)
#define IDirect3DDevice8_GetDeviceCaps(p, a) (p)->lpVtbl->GetDeviceCaps(p, a)
#define IDirect3DDevice8_CreateTexture(p, a, b, c, d, e, f, g) (p)->lpVtbl->CreateTexture(p, a, b, c, d, e, f, g)
#define IDirect3DDevice8_CreateVertexBuffer(p, a, b, c, d, e) (p)->lpVtbl->CreateVertexBuffer(p, a, b, c, d, e)
#define IDirect3DDevice8_CreateIndexBuffer(p, a, b, c, d, e) (p)->lpVtbl->CreateIndexBuffer(p, a, b, c, d, e)
#define IDirect3DDevice8_CreateImageSurface(p, a, b, c, d) (p)->lpVtbl->CreateImageSurface(p, a, b, c, d)
#define IDirect3DDevice8_CreateDepthStencilSurface(p, a, b, c, d, e) \
    (p)->lpVtbl->CreateDepthStencilSurface(p, a, b, c, d, e)
#define IDirect3DDevice8_GetDepthStencilSurface(p, a) (p)->lpVtbl->GetDepthStencilSurface(p, a)
#define IDirect3DDevice8_GetBackBuffer(p, a, b, c) (p)->lpVtbl->GetBackBuffer(p, a, b, c)
#define IDirect3DDevice8_SetRenderTarget(p, a, b) (p)->lpVtbl->SetRenderTarget(p, a, b)
#define IDirect3DDevice8_BeginScene(p) (p)->lpVtbl->BeginScene(p)
#define IDirect3DDevice8_EndScene(p) (p)->lpVtbl->EndScene(p)
#define IDirect3DDevice8_Clear(p, a, b, c, d, e, f) (p)->lpVtbl->Clear(p, a, b, c, d, e, f)
#define IDirect3DDevice8_SetTransform(p, a, b) (p)->lpVtbl->SetTransform(p, a, b)
#define IDirect3DDevice8_SetViewport(p, a) (p)->lpVtbl->SetViewport(p, a)
#define IDirect3DDevice8_GetViewport(p, a) (p)->lpVtbl->GetViewport(p, a)
#define IDirect3DDevice8_SetMaterial(p, a) (p)->lpVtbl->SetMaterial(p, a)
#define IDirect3DDevice8_SetLight(p, a, b) (p)->lpVtbl->SetLight(p, a, b)
#define IDirect3DDevice8_LightEnable(p, a, b) (p)->lpVtbl->LightEnable(p, a, b)
#define IDirect3DDevice8_SetRenderState(p, a, b) (p)->lpVtbl->SetRenderState(p, a, b)
#define IDirect3DDevice8_GetRenderState(p, a, b) (p)->lpVtbl->GetRenderState(p, a, b)
#define IDirect3DDevice8_SetTexture(p, a, b) (p)->lpVtbl->SetTexture(p, a, b)
#define IDirect3DDevice8_SetTextureStageState(p, a, b, c) (p)->lpVtbl->SetTextureStageState(p, a, b, c)
#define IDirect3DDevice8_SetCurrentTexturePalette(p, a) (p)->lpVtbl->SetCurrentTexturePalette(p, a)
#define IDirect3DDevice8_DrawPrimitive(p, a, b, c) (p)->lpVtbl->DrawPrimitive(p, a, b, c)
#define IDirect3DDevice8_DrawIndexedPrimitive(p, a, b, c, d, e) (p)->lpVtbl->DrawIndexedPrimitive(p, a, b, c, d, e)
#define IDirect3DDevice8_DrawPrimitiveUP(p, a, b, c, d) (p)->lpVtbl->DrawPrimitiveUP(p, a, b, c, d)
#define IDirect3DDevice8_CreateVertexShader(p, a, b, c, d) (p)->lpVtbl->CreateVertexShader(p, a, b, c, d)
#define IDirect3DDevice8_DeleteVertexShader(p, a) (p)->lpVtbl->DeleteVertexShader(p, a)
#define IDirect3DDevice8_SetVertexShader(p, a) (p)->lpVtbl->SetVertexShader(p, a)
#define IDirect3DDevice8_SetStreamSource(p, a, b, c) (p)->lpVtbl->SetStreamSource(p, a, b, c)
#define IDirect3DDevice8_SetIndices(p, a, b) (p)->lpVtbl->SetIndices(p, a, b)

/* ---- Ressources : textures, surfaces, tampons ------------------------------------------------------
 * EN: ---- Resources: textures, surfaces, buffers -------------------------------------------------------- */
#define DX8_M_ResourceMethods(tdstThis)                                                                   \
    DX8_M_IUnknownMethods(tdstThis)                                                                       \
    DX8_HRESULT (*GetDevice)(tdstThis *p_stThis, IDirect3DDevice8 **p_p_stDevice);                        \
    void *SetPrivateData;                                                                                 \
    void *GetPrivateData;                                                                                 \
    void *FreePrivateData;                                                                                \
    ubiU32 (*SetPriority)(tdstThis *p_stThis, ubiU32 ulPriority);                                         \
    ubiU32 (*GetPriority)(tdstThis *p_stThis);                                                            \
    void (*PreLoad)(tdstThis *p_stThis);                                                                  \
    ubiU32 (*GetType)(tdstThis *p_stThis);

typedef struct IDirect3DTexture8Vtbl {
    DX8_M_ResourceMethods(IDirect3DTexture8)
    ubiU32 (*SetLOD)(IDirect3DTexture8 *p_stThis, ubiU32 ulLOD);                             /* 11 */
    ubiU32 (*GetLOD)(IDirect3DTexture8 *p_stThis);
    ubiU32 (*GetLevelCount)(IDirect3DTexture8 *p_stThis);
    DX8_HRESULT (*GetLevelDesc)(IDirect3DTexture8 *p_stThis, ubiU32 ulLevel, void *p_stDesc);
    DX8_HRESULT (*GetSurfaceLevel)(IDirect3DTexture8 *p_stThis, ubiU32 ulLevel, IDirect3DSurface8 **p_p_stSurface);
    DX8_HRESULT (*LockRect)(IDirect3DTexture8 *p_stThis, ubiU32 ulLevel, void *p_stLockedRect, const void *p_stRect,
                            ubiU32 ulFlags);
    DX8_HRESULT (*UnlockRect)(IDirect3DTexture8 *p_stThis, ubiU32 ulLevel);
    DX8_HRESULT (*AddDirtyRect)(IDirect3DTexture8 *p_stThis, const void *p_stRect);
} IDirect3DTexture8Vtbl;
struct IDirect3DTexture8_ { const IDirect3DTexture8Vtbl *lpVtbl; };

#define IDirect3DTexture8_Release(p) (p)->lpVtbl->Release(p)
#define IDirect3DTexture8_GetLevelDesc(p, a, b) (p)->lpVtbl->GetLevelDesc(p, a, b)
#define IDirect3DTexture8_GetSurfaceLevel(p, a, b) (p)->lpVtbl->GetSurfaceLevel(p, a, b)
#define IDirect3DTexture8_LockRect(p, a, b, c, d) (p)->lpVtbl->LockRect(p, a, b, c, d)
#define IDirect3DTexture8_UnlockRect(p, a) (p)->lpVtbl->UnlockRect(p, a)

typedef struct IDirect3DSurface8Vtbl {
    DX8_M_IUnknownMethods(IDirect3DSurface8)
    DX8_HRESULT (*GetDevice)(IDirect3DSurface8 *p_stThis, IDirect3DDevice8 **p_p_stDevice);  /* 3 */
    void *SetPrivateData;
    void *GetPrivateData;
    void *FreePrivateData;
    DX8_HRESULT (*GetContainer)(IDirect3DSurface8 *p_stThis, const void *p_stIID, void **p_pvContainer);
    DX8_HRESULT (*GetDesc)(IDirect3DSurface8 *p_stThis, void *p_stDesc);
    DX8_HRESULT (*LockRect)(IDirect3DSurface8 *p_stThis, void *p_stLockedRect, const void *p_stRect, ubiU32 ulFlags);
    DX8_HRESULT (*UnlockRect)(IDirect3DSurface8 *p_stThis);
} IDirect3DSurface8Vtbl;
struct IDirect3DSurface8_ { const IDirect3DSurface8Vtbl *lpVtbl; };

#define IDirect3DSurface8_Release(p) (p)->lpVtbl->Release(p)
#define IDirect3DSurface8_GetDesc(p, a) (p)->lpVtbl->GetDesc(p, a)
#define IDirect3DSurface8_LockRect(p, a, b, c) (p)->lpVtbl->LockRect(p, a, b, c)
#define IDirect3DSurface8_UnlockRect(p) (p)->lpVtbl->UnlockRect(p)

typedef struct IDirect3DVertexBuffer8Vtbl {
    DX8_M_ResourceMethods(IDirect3DVertexBuffer8)
    DX8_HRESULT (*Lock)(IDirect3DVertexBuffer8 *p_stThis, ubiU32 ulOffset, ubiU32 ulSize, ubiU8 **p_p_ucData,
                        ubiU32 ulFlags);                                                     /* 11 */
    DX8_HRESULT (*Unlock)(IDirect3DVertexBuffer8 *p_stThis);
    DX8_HRESULT (*GetDesc)(IDirect3DVertexBuffer8 *p_stThis, void *p_stDesc);
} IDirect3DVertexBuffer8Vtbl;
struct IDirect3DVertexBuffer8_ { const IDirect3DVertexBuffer8Vtbl *lpVtbl; };

#define IDirect3DVertexBuffer8_Release(p) (p)->lpVtbl->Release(p)
#define IDirect3DVertexBuffer8_Lock(p, a, b, c, d) (p)->lpVtbl->Lock(p, a, b, c, d)
#define IDirect3DVertexBuffer8_Unlock(p) (p)->lpVtbl->Unlock(p)
#define IDirect3DVertexBuffer8_GetDesc(p, a) (p)->lpVtbl->GetDesc(p, a)

typedef struct IDirect3DIndexBuffer8Vtbl {
    DX8_M_ResourceMethods(IDirect3DIndexBuffer8)
    DX8_HRESULT (*Lock)(IDirect3DIndexBuffer8 *p_stThis, ubiU32 ulOffset, ubiU32 ulSize, ubiU8 **p_p_ucData,
                        ubiU32 ulFlags);                                                     /* 11 */
    DX8_HRESULT (*Unlock)(IDirect3DIndexBuffer8 *p_stThis);
    DX8_HRESULT (*GetDesc)(IDirect3DIndexBuffer8 *p_stThis, void *p_stDesc);
} IDirect3DIndexBuffer8Vtbl;
struct IDirect3DIndexBuffer8_ { const IDirect3DIndexBuffer8Vtbl *lpVtbl; };

#define IDirect3DIndexBuffer8_Release(p) (p)->lpVtbl->Release(p)
#define IDirect3DIndexBuffer8_Lock(p, a, b, c, d) (p)->lpVtbl->Lock(p, a, b, c, d)
#define IDirect3DIndexBuffer8_Unlock(p) (p)->lpVtbl->Unlock(p)

/* Décalages vérifiés par les appels du code d'origine | EN: Offsets verified by the calls of the original code */
R3_CHECK_OFFSET(IDirect3D8Vtbl, CheckDeviceFormat, 52);
R3_CHECK_OFFSET(IDirect3DDevice8Vtbl, Release, 16);
R3_CHECK_OFFSET(IDirect3DDevice8Vtbl, Clear, 156);
R3_CHECK_OFFSET(IDirect3DDevice8Vtbl, SetRenderState, 212);
R3_CHECK_OFFSET(IDirect3DDevice8Vtbl, SetTexture, 256);
R3_CHECK_OFFSET(IDirect3DDevice8Vtbl, SetTextureStageState, 264);
R3_CHECK_OFFSET(IDirect3DDevice8Vtbl, SetCurrentTexturePalette, 284);

/* D3DVIEWPORT8 */
typedef struct DX8_tdstViewport {
    ubiU32 ulX;
    ubiU32 ulY;
    ubiU32 ulWidth;
    ubiU32 ulHeight;
    float fMinZ;
    float fMaxZ;
} DX8_tdstViewport;

/* D3DCAPS8 (212 octets) | EN: D3DCAPS8 (212 bytes) */
typedef struct DX8_tdstCaps {
    ubiU32 eDeviceType;                      /* +0x00 */
    ubiU32 ulAdapterOrdinal;
    ubiU32 ulCaps;
    ubiU32 ulCaps2;
    ubiU32 ulCaps3;                          /* +0x10 */
    ubiU32 ulPresentationIntervals;
    ubiU32 ulCursorCaps;
    ubiU32 ulDevCaps;
    ubiU32 ulPrimitiveMiscCaps;              /* +0x20 */
    ubiU32 ulRasterCaps;
    ubiU32 ulZCmpCaps;
    ubiU32 ulSrcBlendCaps;
    ubiU32 ulDestBlendCaps;                  /* +0x30 */
    ubiU32 ulAlphaCmpCaps;
    ubiU32 ulShadeCaps;
    ubiU32 ulTextureCaps;                    /* +0x3c */
    ubiU32 ulTextureFilterCaps;              /* +0x40 */
    ubiU32 ulCubeTextureFilterCaps;
    ubiU32 ulVolumeTextureFilterCaps;
    ubiU32 ulTextureAddressCaps;
    ubiU32 ulVolumeTextureAddressCaps;       /* +0x50 */
    ubiU32 ulLineCaps;
    ubiU32 ulMaxTextureWidth;
    ubiU32 ulMaxTextureHeight;
    ubiU32 ulMaxVolumeExtent;                /* +0x60 */
    ubiU32 ulMaxTextureRepeat;
    ubiU32 ulMaxTextureAspectRatio;
    ubiU32 ulMaxAnisotropy;
    float fMaxVertexW;                       /* +0x70 */
    float fGuardBandLeft;
    float fGuardBandTop;
    float fGuardBandRight;
    float fGuardBandBottom;                  /* +0x80 */
    float fExtentsAdjust;
    ubiU32 ulStencilCaps;
    ubiU32 ulFVFCaps;
    ubiU32 ulTextureOpCaps;                  /* +0x90 */
    ubiU32 ulMaxTextureBlendStages;
    ubiU32 ulMaxSimultaneousTextures;
    ubiU32 ulVertexProcessingCaps;
    ubiU32 ulMaxActiveLights;                /* +0xa0 */
    ubiU32 ulMaxUserClipPlanes;
    ubiU32 ulMaxVertexBlendMatrices;
    ubiU32 ulMaxVertexBlendMatrixIndex;
    float fMaxPointSize;                     /* +0xb0 */
    ubiU32 ulMaxPrimitiveCount;
    ubiU32 ulMaxVertexIndex;
    ubiU32 ulMaxStreams;                     /* +0xbc */
    ubiU32 ulMaxStreamStride;                /* +0xc0 */
    ubiU32 ulVertexShaderVersion;
    ubiU32 ulMaxVertexShaderConst;
    ubiU32 ulPixelShaderVersion;
    float fMaxPixelShaderValue;              /* +0xd0 */
} DX8_tdstCaps;
R3_CHECK_OFFSET(DX8_tdstCaps, ulTextureOpCaps, 0x90);
R3_CHECK_OFFSET(DX8_tdstCaps, ulMaxStreams, 0xbc);
_Static_assert(sizeof(DX8_tdstCaps) == 212, "D3DCAPS8");

#define D3DPTEXTURECAPS_PERSPECTIVE 0x00000001u
#define D3DTEXOPCAPS_DISABLE 0x00000001u

/* D3DLOCKED_RECT */
typedef struct DX8_tdstLockedRect {
    ubiS32 lPitch;
    void *p_vBits;
} DX8_tdstLockedRect;

/* D3DSURFACE_DESC */
typedef struct DX8_tdstSurfaceDesc {
    ubiU32 eFormat;
    ubiU32 eType;
    ubiU32 ulUsage;
    ubiU32 ePool;
    ubiU32 ulSize;
    ubiU32 eMultiSampleType;
    ubiU32 ulWidth;
    ubiU32 ulHeight;
} DX8_tdstSurfaceDesc;

/* D3DVERTEXBUFFER_DESC */
typedef struct DX8_tdstVertexBufferDesc {
    ubiU32 eFormat;
    ubiU32 eType;
    ubiU32 ulUsage;
    ubiU32 ePool;
    ubiU32 ulSize;                           /* +0x10 taille en octets | EN: +0x10 size in bytes */
    ubiU32 ulFVF;                            /* +0x14 format des sommets | EN: +0x14 vertex format */
} DX8_tdstVertexBufferDesc;

/* ---- Constantes de d3d8types.h utilisées par le moteur --------------------------------------------
 * EN: ---- Constants of d3d8types.h used by the engine -------------------------------------------------- */
#define D3D_OK 0
#define D3DDEVTYPE_HAL 1
#define D3DRTYPE_TEXTURE 3

/* Formats (D3DFORMAT) */
#define D3DFMT_R8G8B8 20
#define D3DFMT_A8R8G8B8 21
#define D3DFMT_X8R8G8B8 22
#define D3DFMT_R5G6B5 23
#define D3DFMT_A1R5G5B5 25
#define D3DFMT_A4R4G4B4 26

#define D3DCLEAR_TARGET 0x00000001u
#define D3DCLEAR_ZBUFFER 0x00000002u
#define D3DCLEAR_STENCIL 0x00000004u

/* États de rendu (D3DRENDERSTATETYPE) | EN: Render states (D3DRENDERSTATETYPE) */
#define D3DRS_ZENABLE 7
#define D3DRS_FILLMODE 8
#define D3DRS_SHADEMODE 9
#define D3DRS_ZWRITEENABLE 14
#define D3DRS_ALPHATESTENABLE 15
#define D3DRS_SRCBLEND 19
#define D3DRS_DESTBLEND 20
#define D3DRS_CULLMODE 22
#define D3DRS_ZFUNC 23
#define D3DRS_ALPHAREF 24
#define D3DRS_ALPHAFUNC 25
#define D3DRS_DITHERENABLE 26
#define D3DRS_ALPHABLENDENABLE 27
#define D3DRS_FOGENABLE 28
#define D3DRS_SPECULARENABLE 29
#define D3DRS_FOGCOLOR 34
#define D3DRS_FOGSTART 36
#define D3DRS_FOGEND 37
#define D3DRS_STENCILENABLE 52
#define D3DRS_STENCILFAIL 53
#define D3DRS_STENCILZFAIL 54
#define D3DRS_STENCILPASS 55
#define D3DRS_STENCILFUNC 56
#define D3DRS_STENCILREF 57
#define D3DRS_STENCILMASK 58
#define D3DRS_STENCILWRITEMASK 59
#define D3DRS_TEXTUREFACTOR 60
#define D3DRS_LIGHTING 137
#define D3DRS_NORMALIZENORMALS 143
#define D3DRS_AMBIENT 139
#define D3DRS_COLORVERTEX 141
#define D3DRS_DIFFUSEMATERIALSOURCE 145
#define D3DRS_AMBIENTMATERIALSOURCE 147
#define D3DRS_EMISSIVEMATERIALSOURCE 148
#define D3DRS_COLORWRITEENABLE 168

/* États des étages de texture (D3DTEXTURESTAGESTATETYPE) | EN: Texture stage states (D3DTEXTURESTAGESTATETYPE) */
#define D3DTSS_COLOROP 1
#define D3DTSS_COLORARG1 2
#define D3DTSS_COLORARG2 3
#define D3DTSS_ALPHAOP 4
#define D3DTSS_ALPHAARG1 5
#define D3DTSS_ALPHAARG2 6
#define D3DTSS_TEXCOORDINDEX 11
#define D3DTSS_ADDRESSU 13
#define D3DTSS_ADDRESSV 14
#define D3DTSS_MAGFILTER 16
#define D3DTSS_MINFILTER 17
#define D3DTSS_MIPFILTER 18
#define D3DTSS_TEXTURETRANSFORMFLAGS 24

/* D3DCMPFUNC, D3DSTENCILOP, D3DCULL */
#define D3DCMP_ALWAYS 8
#define D3DSTENCILOP_REPLACE 3
#define D3DSTENCILOP_DECR 8
#define D3DCULL_NONE 1
#define D3DCULL_CW 2
#define D3DCULL_CCW 3

#define D3DTEXF_NONE 0
#define D3DTEXF_POINT 1
#define D3DTEXF_LINEAR 2

#define D3DTS_VIEW 2
#define D3DTS_PROJECTION 3
#define D3DTS_WORLD 256

/* ---- États de rendu mémorisés par le pilote (76 octets ; seuls les champs lus ici sont nommés) ----
 * EN: ---- Render states cached by the driver (76 bytes; only the fields read here are named) ---- */
typedef struct GLI_tdstDX8RenderStates_ {
    ubiU32 ulSrcBlend;                       /* +0x00 D3DRS_SRCBLEND */
    ubiU32 ulDestBlend;                      /* +0x04 D3DRS_DESTBLEND */
    float xCullMode;                         /* +0x08 D3DRS_CULLMODE, rangé en flottant
                                              * EN: +0x08 D3DRS_CULLMODE, stored as float */
    ubiU32 ulAmbient;                        /* +0x0c D3DRS_AMBIENT */
    float xFogStart;                         /* +0x10 D3DRS_FOGSTART */
    float xFogEnd;                           /* +0x14 D3DRS_FOGEND */
    ubiU32 ulFogColor;                       /* +0x18 D3DRS_FOGCOLOR */
    ubiU32 ulZFunc;                          /* +0x1c D3DRS_ZFUNC */
    ubiU32 ulAmbientMaterialSource;          /* +0x20 D3DRS_AMBIENTMATERIALSOURCE */
    ubiU32 ulDiffuseMaterialSource;          /* +0x24 D3DRS_DIFFUSEMATERIALSOURCE */
    ubiU32 ulEmissiveMaterialSource;         /* +0x28 D3DRS_EMISSIVEMATERIALSOURCE */
    ubiU32 ulFogEnable;                      /* +0x2c D3DRS_FOGENABLE */
    ubiU32 ulAlphaTestEnable;                /* +0x30 D3DRS_ALPHATESTENABLE */
    ubiU32 ulAlphaBlendEnable;               /* +0x34 D3DRS_ALPHABLENDENABLE */
    ubiU32 ulLighting;                       /* +0x38 D3DRS_LIGHTING (WAT_vRenderTextures) */
    ubiU32 ulZWriteEnable;                   /* +0x3c D3DRS_ZWRITEENABLE */
    ubiU32 ulZEnable;                        /* +0x40 D3DRS_ZENABLE */
    ubiU32 ulNormalizeNormals;               /* +0x44 D3DRS_NORMALIZENORMALS (GLI_DRV_vDoOpaqueTextureSelection) */
    ubiU32 ulColorWriteEnable;               /* +0x48 D3DRS_COLORWRITEENABLE */
} GLI_tdstDX8RenderStates;
R3_CHECK_OFFSET(GLI_tdstDX8RenderStates, ulZEnable, 0x40);
R3_CHECK_OFFSET(GLI_tdstDX8RenderStates, ulFogEnable, 0x2c);
_Static_assert(sizeof(GLI_tdstDX8RenderStates) == 0x4c, "GLI_tdstDX8RenderStates");
extern GLI_tdstDX8RenderStates GLI_DX8_g_stRenderStates;

/* ---- Informations sur le pilote (112 octets ; seuls les champs lus ici sont nommés) ----
 * EN: ---- Driver information (112 bytes; only the fields read here are named) ---- */
typedef struct GLI_tdstDX8DriverInfo_ {
    ubiU32 ulUnknown00;                      /* +0x00 */
    ubiU32 ulFlags;                          /* +0x04 GLI_C_ulDriverFlag… */
    ubiU32 ulCapsFlags;                      /* +0x08 GLI_C_ulDriverCaps… */
    ubiU8 aUnknown0c[0x14 - 0x0c];
    ubiU32 ulMaxTextureSize;                 /* +0x14 côté maximal d'une texture (supposé)
                                              * EN: +0x14 maximum side of a texture (assumed) */
    ubiU8 aUnknown18[0x24 - 0x18];
    ubiS32 lFixTextureMemory;                /* +0x24 mémoire de textures permise : canal fixe (supposé)
                                              * EN: +0x24 allowed texture memory: fixed channel (assumed) */
    ubiS32 lLevelTextureMemory;              /* +0x28 canal du niveau | EN: +0x28 level channel */
    ubiS32 lTransitionTextureMemory;         /* +0x2c canal de la transition 1 | EN: +0x2c channel of transition 1 */
    ubiS32 lOtherTextureMemory;              /* +0x30 autres canaux | EN: +0x30 other channels */
    ubiU8 aUnknown34[0x38 - 0x34];
    float xRefreshRate;                      /* +0x38 fréquence de l'affichage en Hz (60 si hors de 40..210) : fixe la
                                                durée d'une trame ; multiplie la durée des textures animées
                                                EN: +0x38 display frequency in Hz (60 if outside 40..210): sets the
                                                duration of a frame; multiplies the duration of animated textures */
    ubiU32 ulMaxStreams;                     /* +0x3c D3DCAPS8.MaxStreams */
    ubiU8 aUnknown40[0x70 - 0x40];
} GLI_tdstDX8DriverInfo;
R3_CHECK_OFFSET(GLI_tdstDX8DriverInfo, ulMaxStreams, 0x3c);
R3_CHECK_OFFSET(GLI_tdstDX8DriverInfo, lOtherTextureMemory, 0x30);
_Static_assert(sizeof(GLI_tdstDX8DriverInfo) == 0x70, "GLI_tdstDX8DriverInfo");
extern GLI_tdstDX8DriverInfo GLI_DX8_g_stDriverInfo;
#define GLI_C_ulDriverCapsPerspective 0x00000004u /* ulCapsFlags : correction de perspective des textures (sans
                                                     elle, une seule réduction par texture)
                                                     EN: ulCapsFlags: perspective correction of textures (without
                                                     it, a single reduction per texture) */

/* ---- États des étages de texture mémorisés par le pilote (8 étages de 44 octets) ----
 * EN: ---- Texture stage states cached by the driver (8 stages of 44 bytes) ---- */
typedef struct GLI_tdstDX8StageState_ {
    ubiU32 ulColorOp;                        /* +0x00 D3DTSS_COLOROP */
    ubiU32 ulColorArg1;                      /* +0x04 */
    ubiU32 ulColorArg2;                      /* +0x08 */
    ubiU32 ulAlphaOp;                        /* +0x0c */
    ubiU32 ulAlphaArg1;                      /* +0x10 */
    ubiU32 ulAlphaArg2;                      /* +0x14 */
    ubiU32 ulAddressU;                       /* +0x18 D3DTSS_ADDRESSU (WAT_vRenderTextures) */
    ubiU32 ulAddressV;                       /* +0x1c D3DTSS_ADDRESSV */
    float xTextureTransformFlags;            /* +0x20 D3DTSS_TEXTURETRANSFORMFLAGS, rangé en flottant
                                              * EN: +0x20 D3DTSS_TEXTURETRANSFORMFLAGS, stored as float */
    float xTexCoordIndex;                    /* +0x24 D3DTSS_TEXCOORDINDEX, rangé en flottant
                                              * EN: +0x24 D3DTSS_TEXCOORDINDEX, stored as float */
    void *p_stTexture;                       /* +0x28 texture posée sur l'étage (NULL : aucune)
                                              * EN: +0x28 texture set on the stage (NULL: none) */
} GLI_tdstDX8StageState;
#define GLI_C_lDX8NbStages 8
typedef struct GLI_tdstDX8TextureStages_ {
    GLI_tdstDX8StageState a_stStages[GLI_C_lDX8NbStages]; /* +0x00 */
} GLI_tdstDX8TextureStages;
R3_CHECK_OFFSET(GLI_tdstDX8TextureStages, a_stStages[1].p_stTexture, 0x54);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GLI_tdstDX8TextureStages) == 0x160, "GLI_tdstDX8TextureStages");
#endif
extern GLI_tdstDX8TextureStages GLI_DX8_g_stTextureStages;

/* Valeurs de d3d8types.h utilisées par le dessin 2D (mêmes textes que dans gli_dx8.c : redéfinition permise)
 * EN: Values of d3d8types.h used by 2D drawing (same texts as in gli_dx8.c: redefinition allowed) */
#define D3DTOP_SELECTARG2 3
#define D3DTA_DIFFUSE 0
#define D3DTA_TEXTURE 2
#define D3DBLEND_ZERO 1
#define D3DBLEND_ONE 2
#define D3DBLEND_SRCALPHA 5
#define D3DBLEND_INVSRCALPHA 6
#define D3DCMP_LESSEQUAL 4
#define D3DPT_TRIANGLELIST 4
#define D3DLOCK_NOSYSLOCK 0x800u
#define D3DLOCK_NOOVERWRITE 0x1000u
#define D3DLOCK_DISCARD 0x2000u

/* ---- Tampons Direct3D d'un élément de triangles indexés (vue partielle) ----
 * EN: ---- Direct3D buffers of an indexed triangles element (partial view) ---- */
#define GLI_C_lNbExtraBuffers 5
typedef struct GLI_tdstDX8ElementData_ {
    ubiU32 ulMaterialLastModified;           /* +0x00 dernier ulLastModified du matériau pris en
                                              * compte (recopié à la duplication)
                                              * EN: +0x00 last ulLastModified of the material taken into
                                              * account (copied on duplication) */
    ubiU32 ulLightMapUVSet;                  /* +0x04 jeu de coordonnées de la carte d'éclairage (0xFFFFFFFF : aucun ;
                                                recopié à la duplication ; supposé)
                                                EN: +0x04 lightmap coordinate set (0xFFFFFFFF: none;
                                                copied on duplication; assumed) */
    IDirect3DVertexBuffer8 *p_stVertexBuffer; /* +0x08 */
    void *p_vSharedData;                     /* +0x0c données partagées entre objets (supposé)
                                              * EN: +0x0c data shared between objects (assumed) */
    IDirect3DVertexBuffer8 *a5_p_stExtraBuffers[GLI_C_lNbExtraBuffers]; /* +0x10 (supposé) | EN: +0x10 (assumed) */
    ubiU32 ulNbVertices;                     /* +0x24 */
    ubiU32 ulVertexStride;                   /* +0x28 taille d'un sommet en octets
                                              * EN: +0x28 size of a vertex in bytes */
    ubiU32 ulVertexFormat;                   /* +0x2c GLI_C_ulDX8Vertex… */
    IDirect3DIndexBuffer8 *p_stIndexBuffer;  /* +0x30 (supposé) | EN: +0x30 (assumed) */
    ubiU32 ulFirstVertex;                    /* +0x34 premier sommet dans un tampon partagé (non nul : tampon de
                                                sommets à ne pas libérer)
                                                EN: +0x34 first vertex in a shared buffer (nonzero: vertex
                                                buffer not to be freed) */
    ubiU32 ulFirstSharedVertex;              /* +0x38 premier sommet de l'élément dans la copie en mémoire
                                                p_vSharedData (supposé ; 0 à la création)
                                                EN: +0x38 first vertex of the element in the in-memory copy
                                                p_vSharedData (assumed; 0 at creation) */
    ubiU32 ulUnknown3c;                      /* +0x3c (mis à 0 à la création) | EN: +0x3c (set to 0 at creation) */
    ubiS16 a_xVertexIndices[1];              /* +0x40 par sommet : n° du point, puis un index par jeu de
                                                coordonnées de texture
                                                EN: +0x40 per vertex: point number, then one index per texture
                                                coordinate set */
} GLI_tdstDX8ElementData;
R3_CHECK_OFFSET(GLI_tdstDX8ElementData, a_xVertexIndices, 0x40);

/* Bits de ulVertexFormat (D3DFVF) : composantes de chaque sommet (mots de 4 octets ; 6 de base = position et normale)
 * EN: Bits of ulVertexFormat (D3DFVF): components of each vertex (4-byte words; base 6 = position and normal) */
#define GLI_C_ulDX8VertexColor 0x00000040u      /* + 1 mot : couleur | EN: + 1 word: color */
#define GLI_C_ulDX8VertexNormal 0x00000010u     /* normale présente (D3DFVF_NORMAL) ; absente : 3 mots de moins
                                                 * EN: normal present (D3DFVF_NORMAL); absent: 3 words fewer */
#define GLI_C_ulDX8VertexTexCountMask 0x00000F00u /* nombre de jeux de coordonnées (1 à 4) << 8, 2 mots chacun
                                                   * EN: number of coordinate sets (1 to 4) << 8, 2 words each */
R3_CHECK_OFFSET(GLI_tdstDX8ElementData, p_stIndexBuffer, 0x30);

#endif
