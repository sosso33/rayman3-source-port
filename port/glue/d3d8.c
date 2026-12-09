/*
 * port/glue/d3d8.c — émulation de Direct3D 8 (et des quelques fonctions D3DX) vue par le jeu.
 *
 * Compilé côté jeu (en-têtes de src/, R3_NATIVE) : les tables de méthodes sont celles de src/gli/gli_dx8.h, donc à
 * la place exacte où le code de référence les appelle. Les ressources (textures, surfaces, tampons de sommets et
 * d'index) vivent en mémoire ordinaire : Lock rend un pointeur réel. Les dessins sont transmis à la couche de rendu
 * (port/render/r3_render.h), qui seule parle à une API graphique (dorsal « null » aujourd'hui).
 *
 * Capacités annoncées : celles d'une carte avec transformation et éclairage matériels, 4 étages de texture,
 * formats 16 et 32 bits : le chemin de rendu ordinaire du jeu.
 */
#include "../../src/gli/gli_dx8.h"
#include "../../src/platform/r3_port.h"
#include "../render/r3_render.h"

void *R3HOST_WindowNative(void);

/* <stdio.h> vient de src/platform/r3_port.h (snprintf) */
void *calloc(R3_size_t ulCount, R3_size_t ulSize);
typedef long long r3d_tdllS64;

#define R3D_E_FAIL ((DX8_HRESULT)0x80004005)
#define R3D_E_NOTAVAILABLE ((DX8_HRESULT)0x8876086A)   /* D3DERR_NOTAVAILABLE */
#define R3D_E_INVALIDCALL ((DX8_HRESULT)0x8876086C)    /* D3DERR_INVALIDCALL */

/* Octets par point d'un format D3DFMT_… (0 : format compressé ou inconnu) */
static ubiU32 r3d_ulBpp(ubiU32 eFormat)
{
    switch (eFormat) {
    case 20: return 3;                     /* R8G8B8 */
    case 21: case 22: case 75: case 71: case 77: return 4;   /* A8R8G8B8, X8R8G8B8, D24S8, D32, D24X8 */
    case 23: case 24: case 25: case 26: case 80: return 2;   /* R5G6B5, X1R5G5B5, A1R5G5B5, A4R4G4B4, D16 */
    case 28: case 41: case 50: return 1;   /* A8, P8, L8 */
    default: return 4;
    }
}

/* ---- Surfaces ---- */
typedef struct r3d_tdstSurface {
    IDirect3DSurface8 stCom;
    ubiU32 ulRef;
    ubiU32 eFormat, ulWidth, ulHeight, ulPitch;
    ubiU8 *p_ucBits;
    ubiU8 bOwnsBits;
    void *p_vContainer;                    /* texture propriétaire (niveau), ou NULL */
} r3d_tdstSurface;

static const IDirect3DSurface8Vtbl r3d_stSurfaceVtbl;
static IDirect3DDevice8 *r3d_p_stDevice;

static r3d_tdstSurface *r3d_p_stNewSurface(ubiU32 ulWidth, ubiU32 ulHeight, ubiU32 eFormat, ubiU8 *p_ucBits)
{
    r3d_tdstSurface *s = calloc(1, sizeof *s);
    s->stCom.lpVtbl = &r3d_stSurfaceVtbl;
    s->ulRef = 1;
    s->eFormat = eFormat;
    s->ulWidth = ulWidth ? ulWidth : 1;
    s->ulHeight = ulHeight ? ulHeight : 1;
    s->ulPitch = s->ulWidth * r3d_ulBpp(eFormat);
    if (p_ucBits)
        s->p_ucBits = p_ucBits;
    else {
        s->p_ucBits = calloc(1, (R3_size_t)s->ulPitch * s->ulHeight);
        s->bOwnsBits = 1;
    }
    return s;
}

static DX8_HRESULT r3d_lQueryInterfaceFail(void *p_stThis, const void *p_stIID, void **p_pvObject)
{
    (void)p_stThis; (void)p_stIID;
    if (p_pvObject)
        *p_pvObject = NULL;
    return R3D_E_FAIL;
}

static ubiU32 r3d_ulSurfAddRef(IDirect3DSurface8 *p) { return ++((r3d_tdstSurface *)p)->ulRef; }
static ubiU32 r3d_ulSurfRelease(IDirect3DSurface8 *p)
{
    r3d_tdstSurface *s = (r3d_tdstSurface *)p;
    if (--s->ulRef)
        return s->ulRef;
    if (s->bOwnsBits)
        free(s->p_ucBits);
    free(s);
    return 0;
}
static DX8_HRESULT r3d_lSurfGetDevice(IDirect3DSurface8 *p, IDirect3DDevice8 **pp)
{
    (void)p;
    *pp = r3d_p_stDevice;
    return D3D_OK;
}
static DX8_HRESULT r3d_lSurfGetContainer(IDirect3DSurface8 *p, const void *iid, void **pp)
{
    (void)iid;
    *pp = ((r3d_tdstSurface *)p)->p_vContainer;
    return *pp ? D3D_OK : R3D_E_FAIL;
}
static DX8_HRESULT r3d_lSurfGetDesc(IDirect3DSurface8 *p, void *p_vDesc)
{
    r3d_tdstSurface *s = (r3d_tdstSurface *)p;
    DX8_tdstSurfaceDesc *d = p_vDesc;
    memset(d, 0, sizeof *d);
    d->eFormat = s->eFormat;
    d->eType = 1;                          /* D3DRTYPE_SURFACE */
    d->ulSize = s->ulPitch * s->ulHeight;
    d->ulWidth = s->ulWidth;
    d->ulHeight = s->ulHeight;
    return D3D_OK;
}
static DX8_HRESULT r3d_lSurfLock(IDirect3DSurface8 *p, void *p_vLocked, const void *p_vRect, ubiU32 ulFlags)
{
    r3d_tdstSurface *s = (r3d_tdstSurface *)p;
    DX8_tdstLockedRect *l = p_vLocked;
    const ubiS32 *a4_lRect = p_vRect;
    (void)ulFlags;
    l->lPitch = (ubiS32)s->ulPitch;
    l->p_vBits = s->p_ucBits;
    if (a4_lRect)
        l->p_vBits = s->p_ucBits + (R3_size_t)a4_lRect[1] * s->ulPitch + (R3_size_t)a4_lRect[0] * r3d_ulBpp(s->eFormat);
    return D3D_OK;
}
static DX8_HRESULT r3d_lSurfUnlock(IDirect3DSurface8 *p) { (void)p; return D3D_OK; }

static const IDirect3DSurface8Vtbl r3d_stSurfaceVtbl = {
    .QueryInterface = (void *)r3d_lQueryInterfaceFail,
    .AddRef = r3d_ulSurfAddRef,
    .Release = r3d_ulSurfRelease,
    .GetDevice = r3d_lSurfGetDevice,
    .GetContainer = r3d_lSurfGetContainer,
    .GetDesc = r3d_lSurfGetDesc,
    .LockRect = r3d_lSurfLock,
    .UnlockRect = r3d_lSurfUnlock,
};

/* ---- Textures (niveaux de détail : surfaces enfants) ---- */
#define R3D_C_lMaxLevels 16
typedef struct r3d_tdstTexture {
    IDirect3DTexture8 stCom;
    ubiU32 ulRef;
    ubiU32 eFormat, ulUsage, ePool, ulLevels;
    r3d_tdstSurface *a_p_stLevel[R3D_C_lMaxLevels];
} r3d_tdstTexture;

static const IDirect3DTexture8Vtbl r3d_stTextureVtbl;

static ubiU32 r3d_ulTexAddRef(IDirect3DTexture8 *p) { return ++((r3d_tdstTexture *)p)->ulRef; }
static ubiU32 r3d_ulTexRelease(IDirect3DTexture8 *p)
{
    r3d_tdstTexture *t = (r3d_tdstTexture *)p;
    if (--t->ulRef)
        return t->ulRef;
    for (ubiU32 i = 0; i < t->ulLevels; i++) {
        t->a_p_stLevel[i]->p_vContainer = NULL;
        r3d_ulSurfRelease(&t->a_p_stLevel[i]->stCom);
    }
    free(t);
    return 0;
}
static DX8_HRESULT r3d_lTexGetDevice(IDirect3DTexture8 *p, IDirect3DDevice8 **pp) { (void)p; *pp = r3d_p_stDevice; return D3D_OK; }
static ubiU32 r3d_ulTexSetPriority(IDirect3DTexture8 *p, ubiU32 n) { (void)p; (void)n; return 0; }
static ubiU32 r3d_ulTexGetPriority(IDirect3DTexture8 *p) { (void)p; return 0; }
static void r3d_vTexPreLoad(IDirect3DTexture8 *p) { (void)p; }
static ubiU32 r3d_ulTexGetType(IDirect3DTexture8 *p) { (void)p; return D3DRTYPE_TEXTURE; }
static ubiU32 r3d_ulTexSetLOD(IDirect3DTexture8 *p, ubiU32 n) { (void)p; (void)n; return 0; }
static ubiU32 r3d_ulTexGetLOD(IDirect3DTexture8 *p) { (void)p; return 0; }
static ubiU32 r3d_ulTexGetLevelCount(IDirect3DTexture8 *p) { return ((r3d_tdstTexture *)p)->ulLevels; }
static DX8_HRESULT r3d_lTexGetLevelDesc(IDirect3DTexture8 *p, ubiU32 ulLevel, void *p_vDesc)
{
    r3d_tdstTexture *t = (r3d_tdstTexture *)p;
    DX8_tdstSurfaceDesc *d = p_vDesc;
    if (ulLevel >= t->ulLevels)
        return R3D_E_INVALIDCALL;
    r3d_lSurfGetDesc(&t->a_p_stLevel[ulLevel]->stCom, d);
    d->ulUsage = t->ulUsage;
    d->ePool = t->ePool;
    return D3D_OK;
}
static DX8_HRESULT r3d_lTexGetSurfaceLevel(IDirect3DTexture8 *p, ubiU32 ulLevel, IDirect3DSurface8 **pp)
{
    r3d_tdstTexture *t = (r3d_tdstTexture *)p;
    if (ulLevel >= t->ulLevels)
        return R3D_E_INVALIDCALL;
    t->a_p_stLevel[ulLevel]->ulRef++;
    *pp = &t->a_p_stLevel[ulLevel]->stCom;
    return D3D_OK;
}
static DX8_HRESULT r3d_lTexLock(IDirect3DTexture8 *p, ubiU32 ulLevel, void *l, const void *r, ubiU32 f)
{
    r3d_tdstTexture *t = (r3d_tdstTexture *)p;
    if (ulLevel >= t->ulLevels)
        return R3D_E_INVALIDCALL;
    return r3d_lSurfLock(&t->a_p_stLevel[ulLevel]->stCom, l, r, f);
}
static DX8_HRESULT r3d_lTexUnlock(IDirect3DTexture8 *p, ubiU32 ulLevel) { (void)p; (void)ulLevel; return D3D_OK; }
static DX8_HRESULT r3d_lTexAddDirtyRect(IDirect3DTexture8 *p, const void *r) { (void)p; (void)r; return D3D_OK; }

static const IDirect3DTexture8Vtbl r3d_stTextureVtbl = {
    .QueryInterface = (void *)r3d_lQueryInterfaceFail,
    .AddRef = r3d_ulTexAddRef,
    .Release = r3d_ulTexRelease,
    .GetDevice = r3d_lTexGetDevice,
    .SetPriority = r3d_ulTexSetPriority,
    .GetPriority = r3d_ulTexGetPriority,
    .PreLoad = r3d_vTexPreLoad,
    .GetType = r3d_ulTexGetType,
    .SetLOD = r3d_ulTexSetLOD,
    .GetLOD = r3d_ulTexGetLOD,
    .GetLevelCount = r3d_ulTexGetLevelCount,
    .GetLevelDesc = r3d_lTexGetLevelDesc,
    .GetSurfaceLevel = r3d_lTexGetSurfaceLevel,
    .LockRect = r3d_lTexLock,
    .UnlockRect = r3d_lTexUnlock,
    .AddDirtyRect = r3d_lTexAddDirtyRect,
};

static r3d_tdstTexture *r3d_p_stNewTexture(ubiU32 ulWidth, ubiU32 ulHeight, ubiU32 ulLevels, ubiU32 ulUsage,
                                          ubiU32 eFormat, ubiU32 ePool)
{
    r3d_tdstTexture *t = calloc(1, sizeof *t);
    ubiU32 w = ulWidth ? ulWidth : 1, h = ulHeight ? ulHeight : 1, n = 0;
    t->stCom.lpVtbl = &r3d_stTextureVtbl;
    t->ulRef = 1;
    t->eFormat = eFormat;
    t->ulUsage = ulUsage;
    t->ePool = ePool;
    for (;;) {                             /* 0 niveau demandé : chaîne complète jusqu'à 1×1 */
        t->a_p_stLevel[n] = r3d_p_stNewSurface(w, h, eFormat, NULL);
        t->a_p_stLevel[n]->p_vContainer = t;
        n++;
        if ((ulLevels && n >= ulLevels) || n >= R3D_C_lMaxLevels || (w == 1 && h == 1))
            break;
        w = w > 1 ? w / 2 : 1;
        h = h > 1 ? h / 2 : 1;
    }
    t->ulLevels = n;
    return t;
}

/* ---- Tampons de sommets et d'index ---- */
typedef struct r3d_tdstBuffer {
    union {
        IDirect3DVertexBuffer8 stVB;
        IDirect3DIndexBuffer8 stIB;
    } u;
    ubiU32 ulRef;
    ubiU32 ulLength, ulUsage, ulFVFOrFormat, ePool, bIndex;
    ubiU8 *p_ucData;
} r3d_tdstBuffer;

static const IDirect3DVertexBuffer8Vtbl r3d_stVBVtbl;
static const IDirect3DIndexBuffer8Vtbl r3d_stIBVtbl;

static ubiU32 r3d_ulBufAddRef(void *p) { return ++((r3d_tdstBuffer *)p)->ulRef; }
static ubiU32 r3d_ulBufRelease(void *p)
{
    r3d_tdstBuffer *b = p;
    if (--b->ulRef)
        return b->ulRef;
    free(b->p_ucData);
    free(b);
    return 0;
}
static DX8_HRESULT r3d_lBufGetDevice(void *p, IDirect3DDevice8 **pp) { (void)p; *pp = r3d_p_stDevice; return D3D_OK; }
static ubiU32 r3d_ulBufSetPriority(void *p, ubiU32 n) { (void)p; (void)n; return 0; }
static ubiU32 r3d_ulBufGetPriority(void *p) { (void)p; return 0; }
static void r3d_vBufPreLoad(void *p) { (void)p; }
static ubiU32 r3d_ulVBGetType(void *p) { (void)p; return 6; }   /* D3DRTYPE_VERTEXBUFFER */
static ubiU32 r3d_ulIBGetType(void *p) { (void)p; return 7; }   /* D3DRTYPE_INDEXBUFFER */
static DX8_HRESULT r3d_lBufLock(void *p, ubiU32 ulOffset, ubiU32 ulSize, ubiU8 **pp, ubiU32 ulFlags)
{
    r3d_tdstBuffer *b = p;
    (void)ulSize; (void)ulFlags;
    if (ulOffset > b->ulLength)
        return R3D_E_INVALIDCALL;
    *pp = b->p_ucData + ulOffset;
    return D3D_OK;
}
static DX8_HRESULT r3d_lBufUnlock(void *p) { (void)p; return D3D_OK; }
static DX8_HRESULT r3d_lBufGetDesc(void *p, void *p_vDesc)
{
    r3d_tdstBuffer *b = p;
    DX8_tdstVertexBufferDesc *d = p_vDesc;
    memset(d, 0, sizeof *d);
    d->eFormat = b->bIndex ? b->ulFVFOrFormat : 100;   /* D3DFMT_VERTEXDATA */
    d->eType = b->bIndex ? 7 : 6;
    d->ulUsage = b->ulUsage;
    d->ePool = b->ePool;
    d->ulSize = b->ulLength;
    d->ulFVF = b->bIndex ? 0 : b->ulFVFOrFormat;
    return D3D_OK;
}

static const IDirect3DVertexBuffer8Vtbl r3d_stVBVtbl = {
    .QueryInterface = (void *)r3d_lQueryInterfaceFail,
    .AddRef = (void *)r3d_ulBufAddRef,
    .Release = (void *)r3d_ulBufRelease,
    .GetDevice = (void *)r3d_lBufGetDevice,
    .SetPriority = (void *)r3d_ulBufSetPriority,
    .GetPriority = (void *)r3d_ulBufGetPriority,
    .PreLoad = (void *)r3d_vBufPreLoad,
    .GetType = (void *)r3d_ulVBGetType,
    .Lock = (void *)r3d_lBufLock,
    .Unlock = (void *)r3d_lBufUnlock,
    .GetDesc = (void *)r3d_lBufGetDesc,
};
static const IDirect3DIndexBuffer8Vtbl r3d_stIBVtbl = {
    .QueryInterface = (void *)r3d_lQueryInterfaceFail,
    .AddRef = (void *)r3d_ulBufAddRef,
    .Release = (void *)r3d_ulBufRelease,
    .GetDevice = (void *)r3d_lBufGetDevice,
    .SetPriority = (void *)r3d_ulBufSetPriority,
    .GetPriority = (void *)r3d_ulBufGetPriority,
    .PreLoad = (void *)r3d_vBufPreLoad,
    .GetType = (void *)r3d_ulIBGetType,
    .Lock = (void *)r3d_lBufLock,
    .Unlock = (void *)r3d_lBufUnlock,
    .GetDesc = (void *)r3d_lBufGetDesc,
};

static r3d_tdstBuffer *r3d_p_stNewBuffer(int bIndex, ubiU32 ulLength, ubiU32 ulUsage, ubiU32 ulFVFOrFormat, ubiU32 ePool)
{
    r3d_tdstBuffer *b = calloc(1, sizeof *b);
    if (bIndex)
        b->u.stIB.lpVtbl = &r3d_stIBVtbl;
    else
        b->u.stVB.lpVtbl = &r3d_stVBVtbl;
    b->ulRef = 1;
    b->bIndex = (ubiU32)bIndex;
    b->ulLength = ulLength;
    b->ulUsage = ulUsage;
    b->ulFVFOrFormat = ulFVFOrFormat;
    b->ePool = ePool;
    b->p_ucData = calloc(1, ulLength ? ulLength : 1);
    return b;
}

/* ---- Périphérique ---- */
#define R3D_C_lMaxStages 8
#define R3D_C_lMaxLights 32
typedef struct r3d_tdstDevice {
    IDirect3DDevice8 stCom;
    ubiU32 ulRef;
    ubiU32 ulWidth, ulHeight, eBackFormat;
    r3d_tdstSurface *p_stBackBuffer, *p_stDepth, *p_stRenderTarget, *p_stZStencil;
    ubiU32 a256_ulRenderState[256];
    ubiU32 a8_32_ulTSS[R3D_C_lMaxStages][32];
    void *a8_p_vTexture[R3D_C_lMaxStages];
    float a512_16_fTransform[512][16];
    DX8_tdstViewport stViewport;
    ubiU8 a68_ucMaterial[68];
    ubiU8 a32_104_ucLight[R3D_C_lMaxLights][104];
    ubiU8 a32_bLightOn[R3D_C_lMaxLights];
    r3d_tdstBuffer *p_stStream0, *p_stIndices;
    ubiU32 ulStreamStride, ulBaseVertex, ulVertexShader, ulNextShader, ulPalette;
} r3d_tdstDevice;

#define R3D_M_DEV(p) ((r3d_tdstDevice *)(p))

static ubiU32 r3d_ulDevAddRef(IDirect3DDevice8 *p) { return ++R3D_M_DEV(p)->ulRef; }
static ubiU32 r3d_ulDevRelease(IDirect3DDevice8 *p)
{
    r3d_tdstDevice *d = R3D_M_DEV(p);
    if (--d->ulRef)
        return d->ulRef;
    r3d_ulSurfRelease(&d->p_stBackBuffer->stCom);
    r3d_ulSurfRelease(&d->p_stDepth->stCom);
    R3REN_Shutdown();
    r3d_p_stDevice = NULL;
    free(d);
    return 0;
}
static DX8_HRESULT r3d_lOk(void) { return D3D_OK; }
static DX8_HRESULT r3d_lFail(void) { return R3D_E_FAIL; }
static DX8_HRESULT r3d_lTestCoop(IDirect3DDevice8 *p) { (void)p; return D3D_OK; }
static ubiU32 r3d_ulAvailTexMem(IDirect3DDevice8 *p) { (void)p; return 256u << 20; }
static DX8_HRESULT r3d_lGetDirect3D(IDirect3DDevice8 *p, IDirect3D8 **pp);
static void r3d_vFillCaps(DX8_tdstCaps *c);
static DX8_HRESULT r3d_lDevGetCaps(IDirect3DDevice8 *p, void *p_vCaps) { (void)p; r3d_vFillCaps(p_vCaps); return D3D_OK; }

/* D3DDISPLAYMODE : largeur, hauteur, fréquence, format */
static DX8_HRESULT r3d_lGetDisplayMode(IDirect3DDevice8 *p, void *p_vMode)
{
    ubiU32 *m = p_vMode;
    m[0] = R3D_M_DEV(p)->ulWidth;
    m[1] = R3D_M_DEV(p)->ulHeight;
    m[2] = 60;
    m[3] = R3D_M_DEV(p)->eBackFormat;
    return D3D_OK;
}
static DX8_HRESULT r3d_lPresent(IDirect3DDevice8 *p, const void *a, const void *b, void *c, const void *d)
{
    (void)p; (void)a; (void)b; (void)c; (void)d;
    R3REN_Present();
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetBackBuffer(IDirect3DDevice8 *p, ubiU32 i, ubiU32 t, IDirect3DSurface8 **pp)
{
    (void)i; (void)t;
    R3D_M_DEV(p)->p_stBackBuffer->ulRef++;
    *pp = &R3D_M_DEV(p)->p_stBackBuffer->stCom;
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetRasterStatus(IDirect3DDevice8 *p, void *s)
{
    (void)p;
    memset(s, 0, 8);                       /* D3DRASTER_STATUS : InVBlank, ScanLine */
    return D3D_OK;
}
static void r3d_vGamma(IDirect3DDevice8 *p, ubiU32 f, const void *r) { (void)p; (void)f; (void)r; }
static void r3d_vGetGamma(IDirect3DDevice8 *p, void *r) { (void)p; memset(r, 0, 3 * 256 * 2); }
static DX8_HRESULT r3d_lCreateTexture(IDirect3DDevice8 *p, ubiU32 w, ubiU32 h, ubiU32 l, ubiU32 u, ubiU32 f, ubiU32 pool,
                                      IDirect3DTexture8 **pp)
{
    (void)p;
    *pp = &r3d_p_stNewTexture(w, h, l, u, f, pool)->stCom;
    return D3D_OK;
}
static DX8_HRESULT r3d_lCreateVB(IDirect3DDevice8 *p, ubiU32 n, ubiU32 u, ubiU32 fvf, ubiU32 pool, IDirect3DVertexBuffer8 **pp)
{
    (void)p;
    *pp = &r3d_p_stNewBuffer(0, n, u, fvf, pool)->u.stVB;
    return D3D_OK;
}
static DX8_HRESULT r3d_lCreateIB(IDirect3DDevice8 *p, ubiU32 n, ubiU32 u, ubiU32 f, ubiU32 pool, IDirect3DIndexBuffer8 **pp)
{
    (void)p;
    *pp = &r3d_p_stNewBuffer(1, n, u, f, pool)->u.stIB;
    return D3D_OK;
}
static DX8_HRESULT r3d_lCreateDepth(IDirect3DDevice8 *p, ubiU32 w, ubiU32 h, ubiU32 f, ubiU32 ms, IDirect3DSurface8 **pp)
{
    (void)p; (void)ms;
    *pp = &r3d_p_stNewSurface(w, h, f, NULL)->stCom;
    return D3D_OK;
}
static DX8_HRESULT r3d_lCreateImage(IDirect3DDevice8 *p, ubiU32 w, ubiU32 h, ubiU32 f, IDirect3DSurface8 **pp)
{
    (void)p;
    *pp = &r3d_p_stNewSurface(w, h, f, NULL)->stCom;
    return D3D_OK;
}

/* CopyRects : copie entre surfaces de même format (rectangles source, points de destination ; NULL : toute la
 * surface à l'origine) */
static DX8_HRESULT r3d_lCopyRects(IDirect3DDevice8 *p, IDirect3DSurface8 *p_stSrc, const void *p_vRects, ubiU32 n,
                                  IDirect3DSurface8 *p_stDst, const void *p_vPoints)
{
    r3d_tdstSurface *s = (r3d_tdstSurface *)p_stSrc, *d = (r3d_tdstSurface *)p_stDst;
    const ubiS32 *a_lRects = p_vRects, *a_lPoints = p_vPoints;
    ubiU32 ulBpp = r3d_ulBpp(s->eFormat);
    (void)p;
    if (s->eFormat != d->eFormat)
        return R3D_E_INVALIDCALL;
    if (a_lRects == NULL)
        n = 1;
    for (ubiU32 i = 0; i < n; i++) {
        ubiS32 x0 = a_lRects ? a_lRects[4 * i] : 0, y0 = a_lRects ? a_lRects[4 * i + 1] : 0;
        ubiS32 x1 = a_lRects ? a_lRects[4 * i + 2] : (ubiS32)s->ulWidth, y1 = a_lRects ? a_lRects[4 * i + 3] : (ubiS32)s->ulHeight;
        ubiS32 dx = a_lPoints ? a_lPoints[2 * i] : x0, dy = a_lPoints ? a_lPoints[2 * i + 1] : y0;
        for (ubiS32 y = y0; y < y1; y++) {
            if (dy + (y - y0) >= (ubiS32)d->ulHeight || y >= (ubiS32)s->ulHeight)
                break;
            ubiS32 w = x1 - x0;
            if (dx + w > (ubiS32)d->ulWidth)
                w = (ubiS32)d->ulWidth - dx;
            if (w > 0)
                memcpy(d->p_ucBits + (R3_size_t)(dy + y - y0) * d->ulPitch + (R3_size_t)dx * ulBpp,
                       s->p_ucBits + (R3_size_t)y * s->ulPitch + (R3_size_t)x0 * ulBpp, (R3_size_t)w * ulBpp);
        }
    }
    return D3D_OK;
}
static DX8_HRESULT r3d_lUpdateTexture(IDirect3DDevice8 *p, void *s, void *d) { (void)p; (void)s; (void)d; return D3D_OK; }
static DX8_HRESULT r3d_lGetFrontBuffer(IDirect3DDevice8 *p, IDirect3DSurface8 *d)
{
    return r3d_lCopyRects(p, &R3D_M_DEV(p)->p_stBackBuffer->stCom, NULL, 0, d, NULL) == D3D_OK ? D3D_OK : D3D_OK;
}
static DX8_HRESULT r3d_lSetRenderTarget(IDirect3DDevice8 *p, IDirect3DSurface8 *rt, IDirect3DSurface8 *zs)
{
    if (rt)
        R3D_M_DEV(p)->p_stRenderTarget = (r3d_tdstSurface *)rt;
    R3D_M_DEV(p)->p_stZStencil = (r3d_tdstSurface *)zs;
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetRenderTarget(IDirect3DDevice8 *p, IDirect3DSurface8 **pp)
{
    r3d_tdstSurface *s = R3D_M_DEV(p)->p_stRenderTarget;
    s->ulRef++;
    *pp = &s->stCom;
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetDepth(IDirect3DDevice8 *p, IDirect3DSurface8 **pp)
{
    r3d_tdstSurface *s = R3D_M_DEV(p)->p_stZStencil;
    if (s == NULL)
        return R3D_E_NOTAVAILABLE;
    s->ulRef++;
    *pp = &s->stCom;
    return D3D_OK;
}
static DX8_HRESULT r3d_lBeginScene(IDirect3DDevice8 *p) { (void)p; R3REN_BeginFrame(); return D3D_OK; }
static DX8_HRESULT r3d_lEndScene(IDirect3DDevice8 *p) { (void)p; return D3D_OK; }
static DX8_HRESULT r3d_lClear(IDirect3DDevice8 *p, ubiU32 n, const void *r, ubiU32 f, ubiU32 c, float z, ubiU32 s)
{
    (void)p; (void)n; (void)r;
    R3REN_Clear(f, c, z, s);
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetTransform(IDirect3DDevice8 *p, ubiU32 e, const void *m)
{
    if (e < 512)
        memcpy(R3D_M_DEV(p)->a512_16_fTransform[e], m, 64);
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetTransform(IDirect3DDevice8 *p, ubiU32 e, void *m)
{
    if (e >= 512)
        return R3D_E_INVALIDCALL;
    memcpy(m, R3D_M_DEV(p)->a512_16_fTransform[e], 64);
    return D3D_OK;
}
static DX8_HRESULT r3d_lMultiplyTransform(IDirect3DDevice8 *p, ubiU32 e, const void *m)
{
    float r[16], *a;
    const float *b = m;
    if (e >= 512)
        return R3D_E_INVALIDCALL;
    a = R3D_M_DEV(p)->a512_16_fTransform[e];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            r[4 * i + j] = a[4 * i] * b[j] + a[4 * i + 1] * b[4 + j] + a[4 * i + 2] * b[8 + j] + a[4 * i + 3] * b[12 + j];
    memcpy(a, r, sizeof r);
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetViewport(IDirect3DDevice8 *p, const void *v) { memcpy(&R3D_M_DEV(p)->stViewport, v, sizeof(DX8_tdstViewport)); return D3D_OK; }
static DX8_HRESULT r3d_lGetViewport(IDirect3DDevice8 *p, void *v) { memcpy(v, &R3D_M_DEV(p)->stViewport, sizeof(DX8_tdstViewport)); return D3D_OK; }
static DX8_HRESULT r3d_lSetMaterial(IDirect3DDevice8 *p, const void *m) { memcpy(R3D_M_DEV(p)->a68_ucMaterial, m, 68); return D3D_OK; }
static DX8_HRESULT r3d_lGetMaterial(IDirect3DDevice8 *p, void *m) { memcpy(m, R3D_M_DEV(p)->a68_ucMaterial, 68); return D3D_OK; }
static DX8_HRESULT r3d_lSetLight(IDirect3DDevice8 *p, ubiU32 i, const void *l)
{
    if (i < R3D_C_lMaxLights)
        memcpy(R3D_M_DEV(p)->a32_104_ucLight[i], l, 104);
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetLight(IDirect3DDevice8 *p, ubiU32 i, void *l)
{
    if (i >= R3D_C_lMaxLights)
        return R3D_E_INVALIDCALL;
    memcpy(l, R3D_M_DEV(p)->a32_104_ucLight[i], 104);
    return D3D_OK;
}
static DX8_HRESULT r3d_lLightEnable(IDirect3DDevice8 *p, ubiU32 i, ubiS32 b)
{
    if (i < R3D_C_lMaxLights)
        R3D_M_DEV(p)->a32_bLightOn[i] = b != 0;
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetLightEnable(IDirect3DDevice8 *p, ubiU32 i, ubiS32 *b)
{
    *b = i < R3D_C_lMaxLights ? R3D_M_DEV(p)->a32_bLightOn[i] : 0;
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetClipPlane(IDirect3DDevice8 *p, ubiU32 i, const float *f) { (void)p; (void)i; (void)f; return D3D_OK; }
static DX8_HRESULT r3d_lGetClipPlane(IDirect3DDevice8 *p, ubiU32 i, float *f) { (void)p; (void)i; memset(f, 0, 16); return D3D_OK; }
static DX8_HRESULT r3d_lSetRenderState(IDirect3DDevice8 *p, ubiU32 e, ubiU32 v)
{
    if (e < 256)
        R3D_M_DEV(p)->a256_ulRenderState[e] = v;
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetRenderState(IDirect3DDevice8 *p, ubiU32 e, ubiU32 *v)
{
    *v = e < 256 ? R3D_M_DEV(p)->a256_ulRenderState[e] : 0;
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetTexture(IDirect3DDevice8 *p, ubiU32 s, void **pp)
{
    *pp = s < R3D_C_lMaxStages ? R3D_M_DEV(p)->a8_p_vTexture[s] : NULL;
    if (*pp)
        ((r3d_tdstTexture *)*pp)->ulRef++;
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetTexture(IDirect3DDevice8 *p, ubiU32 s, void *t)
{
    if (s < R3D_C_lMaxStages)
        R3D_M_DEV(p)->a8_p_vTexture[s] = t;
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetTSS(IDirect3DDevice8 *p, ubiU32 s, ubiU32 e, ubiU32 *v)
{
    *v = (s < R3D_C_lMaxStages && e < 32) ? R3D_M_DEV(p)->a8_32_ulTSS[s][e] : 0;
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetTSS(IDirect3DDevice8 *p, ubiU32 s, ubiU32 e, ubiU32 v)
{
    if (s < R3D_C_lMaxStages && e < 32)
        R3D_M_DEV(p)->a8_32_ulTSS[s][e] = v;
    return D3D_OK;
}
static DX8_HRESULT r3d_lValidate(IDirect3DDevice8 *p, ubiU32 *n) { (void)p; *n = 1; return D3D_OK; }
static DX8_HRESULT r3d_lSetPalette(IDirect3DDevice8 *p, ubiU32 i, const void *e) { (void)p; (void)i; (void)e; return D3D_OK; }
static DX8_HRESULT r3d_lGetPalette(IDirect3DDevice8 *p, ubiU32 i, void *e) { (void)p; (void)i; memset(e, 0, 1024); return D3D_OK; }
static DX8_HRESULT r3d_lSetCurPalette(IDirect3DDevice8 *p, ubiU32 i) { R3D_M_DEV(p)->ulPalette = i; return D3D_OK; }
static DX8_HRESULT r3d_lGetCurPalette(IDirect3DDevice8 *p, ubiU32 *i) { *i = R3D_M_DEV(p)->ulPalette; return D3D_OK; }

/* Nombre de sommets d'une primitive D3DPT_… */
static ubiU32 r3d_ulVertexCount(ubiU32 ePrim, ubiU32 n)
{
    switch (ePrim) {
    case 1: return n;                      /* points */
    case 2: return 2 * n;                  /* liste de segments */
    case 3: return n + 1;                  /* bande de segments */
    case 4: return 3 * n;                  /* liste de triangles */
    default: return n + 2;                 /* bande, éventail */
    }
}

static DX8_HRESULT r3d_lDrawPrimitive(IDirect3DDevice8 *p, ubiU32 e, ubiU32 ulStart, ubiU32 n)
{
    r3d_tdstDevice *d = R3D_M_DEV(p);
    R3REN_Draw st = {e, n, NULL, d->ulStreamStride, d->ulVertexShader, r3d_ulVertexCount(e, n), NULL, 0};
    if (d->p_stStream0)
        st.p_vVertices = d->p_stStream0->p_ucData + (R3_size_t)ulStart * d->ulStreamStride;
    R3REN_Submit(&st);
    return D3D_OK;
}
static DX8_HRESULT r3d_lDrawIndexedPrimitive(IDirect3DDevice8 *p, ubiU32 e, ubiU32 ulMin, ubiU32 ulNum, ubiU32 ulStart, ubiU32 n)
{
    r3d_tdstDevice *d = R3D_M_DEV(p);
    R3REN_Draw st = {e, n, NULL, d->ulStreamStride, d->ulVertexShader, ulMin + ulNum, NULL, r3d_ulVertexCount(e, n)};
    if (d->p_stStream0)
        st.p_vVertices = d->p_stStream0->p_ucData + (R3_size_t)d->ulBaseVertex * d->ulStreamStride;
    if (d->p_stIndices)
        st.p_uwIndices = (const ubiU16 *)d->p_stIndices->p_ucData + ulStart;
    R3REN_Submit(&st);
    return D3D_OK;
}
static DX8_HRESULT r3d_lDrawPrimitiveUP(IDirect3DDevice8 *p, ubiU32 e, ubiU32 n, const void *v, ubiU32 ulStride)
{
    R3REN_Draw st = {e, n, v, ulStride, R3D_M_DEV(p)->ulVertexShader, r3d_ulVertexCount(e, n), NULL, 0};
    R3REN_Submit(&st);
    return D3D_OK;
}
static DX8_HRESULT r3d_lDrawIndexedPrimitiveUP(IDirect3DDevice8 *p, ubiU32 e, ubiU32 ulMin, ubiU32 ulNum, ubiU32 n,
                                               const void *pi, ubiU32 eIdx, const void *pv, ubiU32 ulStride)
{
    R3REN_Draw st = {e, n, pv, ulStride, R3D_M_DEV(p)->ulVertexShader, ulMin + ulNum,
                     eIdx == 101 ? (const ubiU16 *)pi : NULL, r3d_ulVertexCount(e, n)};   /* D3DFMT_INDEX16 */
    R3REN_Submit(&st);
    return D3D_OK;
}
static DX8_HRESULT r3d_lCreateVS(IDirect3DDevice8 *p, const ubiU32 *a, const ubiU32 *b, ubiU32 *h, ubiU32 u)
{
    (void)a; (void)b; (void)u;
    /* poignées de nuanceurs programmables : au-delà des FVF (bit 0 mis, comme Direct3D 8) */
    *h = ((++R3D_M_DEV(p)->ulNextShader) << 1) | 1u;
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetVS(IDirect3DDevice8 *p, ubiU32 h) { R3D_M_DEV(p)->ulVertexShader = h; return D3D_OK; }
static DX8_HRESULT r3d_lGetVS(IDirect3DDevice8 *p, ubiU32 *h) { *h = R3D_M_DEV(p)->ulVertexShader; return D3D_OK; }
static DX8_HRESULT r3d_lDeleteVS(IDirect3DDevice8 *p, ubiU32 h) { (void)p; (void)h; return D3D_OK; }
static DX8_HRESULT r3d_lSetStreamSource(IDirect3DDevice8 *p, ubiU32 s, IDirect3DVertexBuffer8 *vb, ubiU32 ulStride)
{
    if (s == 0) {
        R3D_M_DEV(p)->p_stStream0 = (r3d_tdstBuffer *)vb;
        R3D_M_DEV(p)->ulStreamStride = ulStride;
    }
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetIndices(IDirect3DDevice8 *p, IDirect3DIndexBuffer8 *ib, ubiU32 ulBase)
{
    R3D_M_DEV(p)->p_stIndices = (r3d_tdstBuffer *)ib;
    R3D_M_DEV(p)->ulBaseVertex = ulBase;
    return D3D_OK;
}

static const IDirect3DDevice8Vtbl r3d_stDeviceVtbl = {
    .QueryInterface = (void *)r3d_lQueryInterfaceFail,
    .AddRef = r3d_ulDevAddRef,
    .Release = r3d_ulDevRelease,
    .TestCooperativeLevel = r3d_lTestCoop,
    .GetAvailableTextureMem = r3d_ulAvailTexMem,
    .ResourceManagerDiscardBytes = (void *)r3d_lOk,
    .GetDirect3D = r3d_lGetDirect3D,
    .GetDeviceCaps = r3d_lDevGetCaps,
    .GetDisplayMode = r3d_lGetDisplayMode,
    .GetCreationParameters = (void *)r3d_lFail,
    .SetCursorProperties = (void *)r3d_lOk,
    .SetCursorPosition = (void *)r3d_lOk,
    .ShowCursor = (void *)r3d_lOk,
    .CreateAdditionalSwapChain = (void *)r3d_lFail,
    .Reset = (void *)r3d_lOk,
    .Present = r3d_lPresent,
    .GetBackBuffer = r3d_lGetBackBuffer,
    .GetRasterStatus = r3d_lGetRasterStatus,
    .SetGammaRamp = r3d_vGamma,
    .GetGammaRamp = r3d_vGetGamma,
    .CreateTexture = r3d_lCreateTexture,
    .CreateVolumeTexture = (void *)r3d_lFail,
    .CreateCubeTexture = (void *)r3d_lFail,
    .CreateVertexBuffer = r3d_lCreateVB,
    .CreateIndexBuffer = r3d_lCreateIB,
    .CreateRenderTarget = (void *)r3d_lFail,
    .CreateDepthStencilSurface = r3d_lCreateDepth,
    .CreateImageSurface = r3d_lCreateImage,
    .CopyRects = r3d_lCopyRects,
    .UpdateTexture = r3d_lUpdateTexture,
    .GetFrontBuffer = r3d_lGetFrontBuffer,
    .SetRenderTarget = r3d_lSetRenderTarget,
    .GetRenderTarget = r3d_lGetRenderTarget,
    .GetDepthStencilSurface = r3d_lGetDepth,
    .BeginScene = r3d_lBeginScene,
    .EndScene = r3d_lEndScene,
    .Clear = r3d_lClear,
    .SetTransform = r3d_lSetTransform,
    .GetTransform = r3d_lGetTransform,
    .MultiplyTransform = r3d_lMultiplyTransform,
    .SetViewport = r3d_lSetViewport,
    .GetViewport = r3d_lGetViewport,
    .SetMaterial = r3d_lSetMaterial,
    .GetMaterial = r3d_lGetMaterial,
    .SetLight = r3d_lSetLight,
    .GetLight = r3d_lGetLight,
    .LightEnable = r3d_lLightEnable,
    .GetLightEnable = r3d_lGetLightEnable,
    .SetClipPlane = r3d_lSetClipPlane,
    .GetClipPlane = r3d_lGetClipPlane,
    .SetRenderState = r3d_lSetRenderState,
    .GetRenderState = r3d_lGetRenderState,
    .BeginStateBlock = (void *)r3d_lFail,
    .EndStateBlock = (void *)r3d_lFail,
    .ApplyStateBlock = (void *)r3d_lFail,
    .CaptureStateBlock = (void *)r3d_lFail,
    .DeleteStateBlock = (void *)r3d_lFail,
    .CreateStateBlock = (void *)r3d_lFail,
    .SetClipStatus = (void *)r3d_lOk,
    .GetClipStatus = (void *)r3d_lFail,
    .GetTexture = r3d_lGetTexture,
    .SetTexture = r3d_lSetTexture,
    .GetTextureStageState = r3d_lGetTSS,
    .SetTextureStageState = r3d_lSetTSS,
    .ValidateDevice = r3d_lValidate,
    .GetInfo = (void *)r3d_lFail,
    .SetPaletteEntries = r3d_lSetPalette,
    .GetPaletteEntries = r3d_lGetPalette,
    .SetCurrentTexturePalette = r3d_lSetCurPalette,
    .GetCurrentTexturePalette = r3d_lGetCurPalette,
    .DrawPrimitive = r3d_lDrawPrimitive,
    .DrawIndexedPrimitive = r3d_lDrawIndexedPrimitive,
    .DrawPrimitiveUP = r3d_lDrawPrimitiveUP,
    .DrawIndexedPrimitiveUP = r3d_lDrawIndexedPrimitiveUP,
    .ProcessVertices = (void *)r3d_lFail,
    .CreateVertexShader = r3d_lCreateVS,
    .SetVertexShader = r3d_lSetVS,
    .GetVertexShader = r3d_lGetVS,
    .DeleteVertexShader = r3d_lDeleteVS,
    .SetVertexShaderConstant = (void *)r3d_lOk,
    .GetVertexShaderConstant = (void *)r3d_lFail,
    .GetVertexShaderDeclaration = (void *)r3d_lFail,
    .GetVertexShaderFunction = (void *)r3d_lFail,
    .SetStreamSource = r3d_lSetStreamSource,
    .GetStreamSource = (void *)r3d_lFail,
    .SetIndices = r3d_lSetIndices,
    .GetIndices = (void *)r3d_lFail,
    .CreatePixelShader = (void *)r3d_lFail,
    .SetPixelShader = (void *)r3d_lOk,
    .GetPixelShader = (void *)r3d_lFail,
    .DeletePixelShader = (void *)r3d_lOk,
    .SetPixelShaderConstant = (void *)r3d_lOk,
    .GetPixelShaderConstant = (void *)r3d_lFail,
    .GetPixelShaderFunction = (void *)r3d_lFail,
    .DrawRectPatch = (void *)r3d_lFail,
    .DrawTriPatch = (void *)r3d_lFail,
    .DeletePatch = (void *)r3d_lFail,
};

/* ---- IDirect3D8 ---- */
static ubiU32 r3d_ulD3DRef = 1;
static ubiU32 r3d_ulD3DAddRef(IDirect3D8 *p) { (void)p; return ++r3d_ulD3DRef; }
static ubiU32 r3d_ulD3DRelease(IDirect3D8 *p) { (void)p; return r3d_ulD3DRef > 1 ? --r3d_ulD3DRef : 0; }
static ubiU32 r3d_ulAdapterCount(IDirect3D8 *p) { (void)p; return 1; }

/* D3DADAPTER_IDENTIFIER8 : pilote (512), description (512), version, identifiants… */
static DX8_HRESULT r3d_lAdapterIdentifier(IDirect3D8 *p, ubiU32 a, ubiU32 f, void *p_vId)
{
    (void)p; (void)a; (void)f;
    memset(p_vId, 0, 1100);
    strcpy((char *)p_vId, "r3port");
    strcpy((char *)p_vId + 512, "Rayman 3 native port");
    return D3D_OK;
}
/* Modes : ceux de l'écran principal (hôte), sinon une liste par défaut ; chacun en X8R8G8B8 (22) puis R5G6B5 (23) */
int R3HOST_DisplayModeCount(void);
int R3HOST_DisplayMode(int iIndex, int *p_iWidth, int *p_iHeight, int *p_iRefreshHz);
int R3HOST_DesktopMode(int *p_iWidth, int *p_iHeight, int *p_iRefreshHz);
static const ubiU32 r3d_a_ulModes[][2] = {{640, 480}, {800, 600}, {1024, 768}, {1280, 960}, {1600, 1200}};
static ubiU32 r3d_ulNbSizes(void)
{
    int n = R3HOST_DisplayModeCount();
    return n > 0 ? (ubiU32)n : 5;
}
static void r3d_vSize(ubiU32 i, ubiU32 *p_ulW, ubiU32 *p_ulH, ubiU32 *p_ulHz)
{
    int w, h, hz;
    if (R3HOST_DisplayModeCount() > 0 && R3HOST_DisplayMode((int)i, &w, &h, &hz)) {
        *p_ulW = (ubiU32)w;
        *p_ulH = (ubiU32)h;
        *p_ulHz = hz > 0 ? (ubiU32)hz : 60;
    } else {
        *p_ulW = r3d_a_ulModes[i % 5][0];
        *p_ulH = r3d_a_ulModes[i % 5][1];
        *p_ulHz = 60;
    }
}
static ubiU32 r3d_ulModeCount(IDirect3D8 *p, ubiU32 a) { (void)p; (void)a; return 2 * r3d_ulNbSizes(); }
static DX8_HRESULT r3d_lEnumModes(IDirect3D8 *p, ubiU32 a, ubiU32 i, void *p_vMode)
{
    ubiU32 *m = p_vMode, n = r3d_ulNbSizes();
    (void)p; (void)a;
    if (i >= 2 * n)
        return R3D_E_INVALIDCALL;
    r3d_vSize(i % n, &m[0], &m[1], &m[2]);
    m[3] = i < n ? 22u : 23u;              /* X8R8G8B8, puis R5G6B5 */
    return D3D_OK;
}
static DX8_HRESULT r3d_lAdapterDisplayMode(IDirect3D8 *p, ubiU32 a, void *p_vMode)
{
    ubiU32 *m = p_vMode;
    int w, h, hz;
    (void)p; (void)a;
    if (R3HOST_DesktopMode(&w, &h, &hz)) {
        m[0] = (ubiU32)w;
        m[1] = (ubiU32)h;
        m[2] = hz > 0 ? (ubiU32)hz : 60;
    } else {
        m[0] = 1024;
        m[1] = 768;
        m[2] = 60;
    }
    m[3] = 22;
    return D3D_OK;
}
static DX8_HRESULT r3d_lCheckType(IDirect3D8 *p, ubiU32 a, ubiU32 t, ubiU32 df, ubiU32 bf, ubiS32 w)
{
    (void)p; (void)a; (void)t; (void)df; (void)bf; (void)w;
    return D3D_OK;
}
static DX8_HRESULT r3d_lCheckFormat(IDirect3D8 *p, ubiU32 a, ubiU32 t, ubiU32 af, ubiU32 u, ubiU32 rt, ubiU32 f)
{
    (void)p; (void)a; (void)t; (void)af; (void)u; (void)rt;
    switch (f) {
    case 20: case 21: case 22: case 23: case 24: case 25: case 26: case 28: case 50: case 75: case 77: case 80:
        return D3D_OK;
    default:
        return R3D_E_NOTAVAILABLE;         /* formats compressés et palettisés : le jeu prend un format 16/32 bits */
    }
}
static DX8_HRESULT r3d_lCheckMS(IDirect3D8 *p, ubiU32 a, ubiU32 t, ubiU32 f, ubiS32 w, ubiU32 m)
{
    (void)p; (void)a; (void)t; (void)f; (void)w;
    return m == 0 ? D3D_OK : R3D_E_NOTAVAILABLE;
}
static DX8_HRESULT r3d_lCheckDepth(IDirect3D8 *p, ubiU32 a, ubiU32 t, ubiU32 af, ubiU32 rf, ubiU32 df)
{
    (void)p; (void)a; (void)t; (void)af; (void)rf; (void)df;
    return D3D_OK;
}

static void r3d_vFillCaps(DX8_tdstCaps *c)
{
    memset(c, 0, sizeof *c);
    c->eDeviceType = D3DDEVTYPE_HAL;
    c->ulDevCaps = 0x00010000u | 0x00080000u | 0x00100000u;   /* HWTRANSFORMANDLIGHT, PUREDEVICE?, HWRASTERIZATION */
    c->ulPrimitiveMiscCaps = 0xFFFFFFFFu;
    c->ulRasterCaps = 0xFFFFFFFFu;
    c->ulZCmpCaps = 0xFF;
    c->ulSrcBlendCaps = 0x1FFF;
    c->ulDestBlendCaps = 0x1FFF;
    c->ulAlphaCmpCaps = 0xFF;
    c->ulShadeCaps = 0xFFFFFFFFu;
    c->ulTextureCaps = D3DPTEXTURECAPS_PERSPECTIVE | 0x4 | 0x2 | 0x4000;   /* perspective, alpha, carrées, mipmaps */
    c->ulTextureFilterCaps = 0x03030300u;
    c->ulTextureAddressCaps = 0x3F;
    c->ulLineCaps = 0xFF;
    c->ulMaxTextureWidth = c->ulMaxTextureHeight = 2048;
    c->ulMaxTextureRepeat = 8192;
    c->ulMaxTextureAspectRatio = 2048;
    c->ulMaxAnisotropy = 1;
    c->fMaxVertexW = 1.0e10f;
    c->ulStencilCaps = 0xFF;
    c->ulFVFCaps = 8;                      /* 8 jeux de coordonnées de texture */
    c->ulTextureOpCaps = 0xFFFFFFFFu;
    c->ulMaxTextureBlendStages = 4;
    c->ulMaxSimultaneousTextures = 4;
    c->ulVertexProcessingCaps = 0x3F;
    c->ulMaxActiveLights = 8;
    c->ulMaxUserClipPlanes = 6;
    c->fMaxPointSize = 64.0f;
    c->ulMaxPrimitiveCount = 0xFFFFF;
    c->ulMaxVertexIndex = 0xFFFFF;
    c->ulMaxStreams = 16;
    c->ulMaxStreamStride = 255;
    c->ulVertexShaderVersion = 0xFFFE0101u;
    c->ulMaxVertexShaderConst = 96;
}

static DX8_HRESULT r3d_lD3DGetCaps(IDirect3D8 *p, ubiU32 a, ubiU32 t, void *p_vCaps)
{
    (void)p; (void)a; (void)t;
    r3d_vFillCaps(p_vCaps);
    return D3D_OK;
}

/* D3DPRESENT_PARAMETERS : largeur, hauteur, format du tampon arrière (+0x00, +0x04, +0x08) */
static DX8_HRESULT r3d_lCreateDevice(IDirect3D8 *p, ubiU32 a, ubiU32 t, void *hWnd, ubiU32 ulFlags, void *p_vParams,
                                     IDirect3DDevice8 **pp)
{
    const ubiU32 *a_ulParams = p_vParams;
    r3d_tdstDevice *d = calloc(1, sizeof *d);
    (void)p; (void)a; (void)t; (void)hWnd; (void)ulFlags;
    d->stCom.lpVtbl = &r3d_stDeviceVtbl;
    d->ulRef = 1;
    d->ulWidth = a_ulParams[0] ? a_ulParams[0] : 1024;
    d->ulHeight = a_ulParams[1] ? a_ulParams[1] : 768;
    d->eBackFormat = a_ulParams[2] ? a_ulParams[2] : 22;
    d->p_stBackBuffer = r3d_p_stNewSurface(d->ulWidth, d->ulHeight, d->eBackFormat, NULL);
    d->p_stDepth = r3d_p_stNewSurface(d->ulWidth, d->ulHeight, 80, NULL);
    d->p_stRenderTarget = d->p_stBackBuffer;
    d->p_stZStencil = d->p_stDepth;
    d->stViewport.ulWidth = d->ulWidth;
    d->stViewport.ulHeight = d->ulHeight;
    d->stViewport.fMaxZ = 1.0f;
    for (int i = 0; i < 512; i++)
        for (int k = 0; k < 4; k++)
            d->a512_16_fTransform[i][5 * k] = 1.0f;
    if (!R3REN_Init(R3HOST_WindowNative(), d->ulWidth, d->ulHeight, 0)) {
        free(d);
        return R3D_E_NOTAVAILABLE;
    }
    r3d_p_stDevice = &d->stCom;
    *pp = &d->stCom;
    return D3D_OK;
}

static const IDirect3D8Vtbl r3d_stD3DVtbl = {
    .QueryInterface = (void *)r3d_lQueryInterfaceFail,
    .AddRef = r3d_ulD3DAddRef,
    .Release = r3d_ulD3DRelease,
    .RegisterSoftwareDevice = (void *)r3d_lFail,
    .GetAdapterCount = r3d_ulAdapterCount,
    .GetAdapterIdentifier = r3d_lAdapterIdentifier,
    .GetAdapterModeCount = r3d_ulModeCount,
    .EnumAdapterModes = r3d_lEnumModes,
    .GetAdapterDisplayMode = r3d_lAdapterDisplayMode,
    .CheckDeviceType = r3d_lCheckType,
    .CheckDeviceFormat = r3d_lCheckFormat,
    .CheckDeviceMultiSampleType = r3d_lCheckMS,
    .CheckDepthStencilMatch = r3d_lCheckDepth,
    .GetDeviceCaps = r3d_lD3DGetCaps,
    .GetAdapterMonitor = (void *)r3d_lFail,
    .CreateDevice = r3d_lCreateDevice,
};
static IDirect3D8 r3d_stD3D = {&r3d_stD3DVtbl};

static DX8_HRESULT r3d_lGetDirect3D(IDirect3DDevice8 *p, IDirect3D8 **pp)
{
    (void)p;
    r3d_ulD3DRef++;
    *pp = &r3d_stD3D;
    return D3D_OK;
}

void *Direct3DCreate8(ubiU32 ulSdkVersion)   /* déclaré par le jeu (src/platform/r3_port.h) : IDirect3D8* */
{
    (void)ulSdkVersion;
    return &r3d_stD3D;
}

/* ---- D3DX ---- */
ubiS32 D3DXCreateTexture(void *p_stDevice, ubiU32 ulWidth, ubiU32 ulHeight, ubiU32 ulMipLevels, ubiU32 ulUsage,
                         ubiU32 eFormat, ubiU32 ePool, void *p_p_stTexture)
{
    return r3d_lCreateTexture(p_stDevice, ulWidth, ulHeight, ulMipLevels, ulUsage, eFormat, ePool,
                              (IDirect3DTexture8 **)p_p_stTexture);
}

/* À FAIRE avec le rendu réel : décoder l'image (le jeu ne s'en sert que pour des fichiers de son dossier). */
ubiS32 D3DXCreateTextureFromFileA(void *p_stDevice, const char *szFileName, void *p_p_stTexture)
{
    (void)p_stDevice; (void)szFileName;
    *(void **)p_p_stTexture = NULL;
    return R3D_E_NOTAVAILABLE;
}

ubiS32 D3DXGetErrorStringA(ubiS32 hResult, char *szBuffer, ubiU32 ulSize)
{
    if (szBuffer && ulSize)
        snprintf(szBuffer, ulSize, "Erreur Direct3D 0x%08x", (unsigned)hResult);
    return D3D_OK;
}

/* Lecture d'un point de format f en A8R8G8B8, écriture d'un point A8R8G8B8 en format f */
static ubiU32 r3d_ulReadPixel(const ubiU8 *p, ubiU32 f)
{
    ubiU32 v;
    switch (f) {
    case 20: return 0xFF000000u | (ubiU32)p[2] << 16 | (ubiU32)p[1] << 8 | p[0];
    case 21: memcpy(&v, p, 4); return v;
    case 22: memcpy(&v, p, 4); return v | 0xFF000000u;
    case 23: { ubiU16 w; memcpy(&w, p, 2);
               return 0xFF000000u | (ubiU32)((w >> 11) * 255 / 31) << 16 | (ubiU32)(((w >> 5) & 63) * 255 / 63) << 8 | (ubiU32)((w & 31) * 255 / 31); }
    case 24: case 25: { ubiU16 w; memcpy(&w, p, 2);
               return ((f == 25 && !(w & 0x8000)) ? 0u : 0xFF000000u) | (ubiU32)(((w >> 10) & 31) * 255 / 31) << 16 |
                      (ubiU32)(((w >> 5) & 31) * 255 / 31) << 8 | (ubiU32)((w & 31) * 255 / 31); }
    case 26: { ubiU16 w; memcpy(&w, p, 2);
               return (ubiU32)((w >> 12) * 17) << 24 | (ubiU32)(((w >> 8) & 15) * 17) << 16 | (ubiU32)(((w >> 4) & 15) * 17) << 8 | (ubiU32)((w & 15) * 17); }
    case 28: return (ubiU32)p[0] << 24;
    case 50: return 0xFF000000u | (ubiU32)p[0] * 0x010101u;
    default: return 0xFFFF00FFu;
    }
}

static void r3d_vWritePixel(ubiU8 *p, ubiU32 f, ubiU32 v)
{
    ubiU32 a = v >> 24, r = (v >> 16) & 255, g = (v >> 8) & 255, b = v & 255;
    ubiU16 w;
    switch (f) {
    case 20: p[0] = (ubiU8)b; p[1] = (ubiU8)g; p[2] = (ubiU8)r; return;
    case 21: case 22: memcpy(p, &v, 4); return;
    case 23: w = (ubiU16)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)); memcpy(p, &w, 2); return;
    case 24: case 25: w = (ubiU16)((a >= 128 ? 0x8000u : 0u) | (r >> 3) << 10 | (g >> 3) << 5 | (b >> 3)); memcpy(p, &w, 2); return;
    case 26: w = (ubiU16)((a >> 4) << 12 | (r >> 4) << 8 | (g >> 4) << 4 | (b >> 4)); memcpy(p, &w, 2); return;
    case 28: p[0] = (ubiU8)a; return;
    case 50: p[0] = (ubiU8)((r * 77 + g * 150 + b * 29) >> 8); return;
    default: memcpy(p, &v, 4); return;
    }
}

/* Copie d'une image en mémoire vers une surface, avec conversion de format et mise à l'échelle au plus proche
 * (rectangles : gauche, haut, droite, bas ; NULL : toute l'image) */
ubiS32 D3DXLoadSurfaceFromMemory(void *p_stDstSurface, const void *p_stDstPalette, const void *p_stDstRect,
                                 const void *p_vSrcMemory, ubiU32 eSrcFormat, ubiU32 ulSrcPitch,
                                 const void *p_stSrcPalette, const void *p_stSrcRect, ubiU32 ulFilter,
                                 ubiU32 ulColorKey)
{
    r3d_tdstSurface *d = p_stDstSurface;
    const ubiS32 *rd = p_stDstRect, *rs = p_stSrcRect;
    ubiS32 dx0 = rd ? rd[0] : 0, dy0 = rd ? rd[1] : 0, dx1 = rd ? rd[2] : (ubiS32)d->ulWidth, dy1 = rd ? rd[3] : (ubiS32)d->ulHeight;
    ubiS32 sx0 = rs ? rs[0] : 0, sy0 = rs ? rs[1] : 0, sx1 = rs ? rs[2] : dx1 - dx0, sy1 = rs ? rs[3] : dy1 - dy0;
    ubiU32 ulSrcBpp = r3d_ulBpp(eSrcFormat), ulDstBpp = r3d_ulBpp(d->eFormat);
    (void)p_stDstPalette; (void)p_stSrcPalette; (void)ulFilter;
    if (dx1 <= dx0 || dy1 <= dy0 || sx1 <= sx0 || sy1 <= sy0)
        return D3D_OK;
    for (ubiS32 y = dy0; y < dy1 && y < (ubiS32)d->ulHeight; y++) {
        ubiS32 sy = sy0 + (ubiS32)((r3d_tdllS64)(y - dy0) * (sy1 - sy0) / (dy1 - dy0));
        for (ubiS32 x = dx0; x < dx1 && x < (ubiS32)d->ulWidth; x++) {
            ubiS32 sx = sx0 + (ubiS32)((r3d_tdllS64)(x - dx0) * (sx1 - sx0) / (dx1 - dx0));
            ubiU32 v = r3d_ulReadPixel((const ubiU8 *)p_vSrcMemory + (R3_size_t)sy * ulSrcPitch + (R3_size_t)sx * ulSrcBpp,
                                       eSrcFormat);
            if (ulColorKey && v == ulColorKey)
                v = 0;
            r3d_vWritePixel(d->p_ucBits + (R3_size_t)y * d->ulPitch + (R3_size_t)x * ulDstBpp, d->eFormat, v);
        }
    }
    return D3D_OK;
}

ubiS32 D3DXLoadSurfaceFromSurface(void *p_stDstSurface, const void *p_stDstPalette, const void *p_stDstRect,
                                  void *p_stSrcSurface, const void *p_stSrcPalette, const void *p_stSrcRect,
                                  ubiU32 ulFilter, ubiU32 ulColorKey)
{
    r3d_tdstSurface *s = p_stSrcSurface;
    return D3DXLoadSurfaceFromMemory(p_stDstSurface, p_stDstPalette, p_stDstRect, s->p_ucBits, s->eFormat, s->ulPitch,
                                     p_stSrcPalette, p_stSrcRect, ulFilter, ulColorKey);
}

/* ---- Restes OpenGL du portage Mac : mise à l'échelle d'une image (GL_RGBA/GL_UNSIGNED_BYTE, au plus proche) ---- */
void glPixelStorei(ubiU32 ePName, ubiS32 lParam) { (void)ePName; (void)lParam; }

ubiS32 gluScaleImage(ubiU32 eFormat, ubiS32 lWidthIn, ubiS32 lHeightIn, ubiU32 eTypeIn, const void *p_vDataIn,
                     ubiS32 lWidthOut, ubiS32 lHeightOut, ubiU32 eTypeOut, void *p_vDataOut)
{
    ubiS32 lComp = eFormat == 0x1908 ? 4 : eFormat == 0x1907 ? 3 : eFormat == 0x80E1 ? 4 : 4;   /* RGBA, RGB, BGRA */
    (void)eTypeIn; (void)eTypeOut;
    if (lWidthIn <= 0 || lHeightIn <= 0)
        return 0;
    for (ubiS32 y = 0; y < lHeightOut; y++)
        for (ubiS32 x = 0; x < lWidthOut; x++) {
            ubiS32 sx = (ubiS32)((r3d_tdllS64)x * lWidthIn / lWidthOut), sy = (ubiS32)((r3d_tdllS64)y * lHeightIn / lHeightOut);
            memcpy((ubiU8 *)p_vDataOut + ((R3_size_t)y * (R3_size_t)lWidthOut + (R3_size_t)x) * (R3_size_t)lComp,
                   (const ubiU8 *)p_vDataIn + ((R3_size_t)sy * (R3_size_t)lWidthIn + (R3_size_t)sx) * (R3_size_t)lComp,
                   (R3_size_t)lComp);
        }
    return 0;
}
