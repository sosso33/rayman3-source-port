/*
 * port/render/common/r3_render_backend.h — renommage d'un dorsal derrière la couche multifil (r3_render_mt.c).
 *
 * Construction avec fil de rendu (tools/native/build_vita.sh, R3_RENDER_MT_BUILD=1) : les fichiers du dorsal sont
 * compilés avec « -include » de cet en-tête ; leurs fonctions R3REN_… deviennent R3RENB_…, et r3_render_mt.c fournit
 * les R3REN_… que le reste du portage appelle. Avec R3_RENDER_BACKEND_PROTOTYPES défini, cet en-tête déclare les
 * R3RENB_… (pour r3_render_mt.c) au lieu de renommer.
 *
 * EN: port/render/common/r3_render_backend.h — renaming of a backend behind the multithreaded layer
 * (r3_render_mt.c).
 *
 * Build with a render thread (tools/native/build_vita.sh, R3_RENDER_MT_BUILD=1): the backend files are compiled
 * with "-include" of this header; their R3REN_… functions become R3RENB_…, and r3_render_mt.c provides the
 * R3REN_… that the rest of the port calls. With R3_RENDER_BACKEND_PROTOTYPES defined, this header declares the
 * R3RENB_… (for r3_render_mt.c) instead of renaming.
 */
#ifndef R3_RENDER_BACKEND_PROTOTYPES

#define R3REN_Init R3RENB_Init
#define R3REN_Shutdown R3RENB_Shutdown
#define R3REN_TextureFormatSupported R3RENB_TextureFormatSupported
#define R3REN_TextureSetExternal R3RENB_TextureSetExternal
#define R3REN_TextureCreate R3RENB_TextureCreate
#define R3REN_TextureUpdate R3RENB_TextureUpdate
#define R3REN_TextureDestroy R3RENB_TextureDestroy
#define R3REN_SetRenderTarget R3RENB_SetRenderTarget
#define R3REN_SetState R3RENB_SetState
#define R3REN_SetTransform R3RENB_SetTransform
#define R3REN_SetViewport R3RENB_SetViewport
#define R3REN_SetLight R3RENB_SetLight
#define R3REN_SetMaterial R3RENB_SetMaterial
#define R3REN_Submit R3RENB_Submit
#define R3REN_Clear R3RENB_Clear
#define R3REN_BeginFrame R3RENB_BeginFrame
#define R3REN_Present R3RENB_Present
#define R3REN_ReadBackbuffer R3RENB_ReadBackbuffer
#define R3REN_GetStats R3RENB_GetStats
#define R3REN_Supports R3RENB_Supports
#define R3REN_CopyBackbuffer R3RENB_CopyBackbuffer

#else

int R3RENB_Init(void *p_vHostWindow, uint32_t ulWidth, uint32_t ulHeight, int bFullScreen);
void R3RENB_Shutdown(void);
int R3RENB_TextureFormatSupported(uint32_t eFormat);
int R3RENB_TextureSetExternal(R3REN_Texture hTex, const void *p_vData);
R3REN_Texture R3RENB_TextureCreate(uint32_t ulWidth, uint32_t ulHeight, uint32_t ulLevels, uint32_t ulFlags);
void R3RENB_TextureUpdate(R3REN_Texture hTex, uint32_t ulLevel, uint32_t ulX, uint32_t ulY, uint32_t ulWidth,
                          uint32_t ulHeight, const void *p_vPixels, uint32_t ulPitch);
void R3RENB_TextureDestroy(R3REN_Texture hTex);
void R3RENB_SetRenderTarget(R3REN_Texture hTex);
void R3RENB_SetState(const R3REN_State *p_stState);
void R3RENB_SetTransform(uint32_t eWhich, const float a16_fMatrix[16]);
void R3RENB_SetViewport(const R3REN_Viewport *p_stViewport);
void R3RENB_SetLight(uint32_t ulIndex, const R3REN_Light *p_stLight);
void R3RENB_SetMaterial(const R3REN_Material *p_stMaterial);
void R3RENB_Submit(const R3REN_Draw *p_stDraw);
void R3RENB_Clear(uint32_t ulFlags, uint32_t ulColor, float fZ, uint32_t ulStencil, uint32_t ulNbRects,
                  const int32_t *a4_lRects);
void R3RENB_BeginFrame(void);
void R3RENB_Present(void);
int R3RENB_ReadBackbuffer(void *p_vPixels, uint32_t ulPitch, uint32_t ulWidth, uint32_t ulHeight);
void R3RENB_GetStats(R3REN_Stats *p_stStats);
int R3RENB_Supports(uint32_t eCap);
void R3RENB_CopyBackbuffer(R3REN_Texture hDst);

#endif
