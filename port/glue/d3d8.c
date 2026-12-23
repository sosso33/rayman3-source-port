/*
 * port/glue/d3d8.c — émulation de Direct3D 8 (et des quelques fonctions D3DX) vue par le jeu.
 *
 * Compilé côté jeu (en-têtes de src/, R3_NATIVE) : les tables de méthodes sont celles de src/gli/gli_dx8.h, donc à
 * la place exacte où le code de référence les appelle. Les ressources (textures, surfaces, tampons de sommets et
 * d'index) vivent en mémoire ordinaire : Lock rend un pointeur réel. Les dessins sont transmis à la couche de rendu
 * (port/render/r3_render.h), qui seule parle à une API graphique (dorsals : vulkan, par défaut, et null).
 *
 * Capacités annoncées : celles d'une carte avec transformation et éclairage matériels, 4 étages de texture,
 * formats 16 et 32 bits : le chemin de rendu ordinaire du jeu.
 *
 * Traduction : textures (niveaux modifiés convertis en B8G8R8A8 et envoyés au premier dessin qui les lie), état
 * compact (R3REN_State) construit à chaque dessin depuis les états de rendu et d'étages, transformations, fenêtre,
 * lumières et matériau transmis à leur changement, disposition des sommets tirée du FVF ou de la déclaration du
 * nuanceur (deux flux), effacement de la fenêtre d'affichage, cibles de rendu texture.
 * Variables : R3_D3D_STATS=1 (relevé des appels, états, formats, primitives, sur la sortie d'erreur),
 * R3_RENDER_CAPTURE=n1,n2,… et R3_RENDER_CAPTURE_DIR (PNG des images n), R3_D3D_TEXDUMP=dossier (PNG des textures
 * envoyées, chaque niveau), R3_TEX_NATIVE_WORDS=1 (images source en mots de l'hôte, voir
 * r3d_bSourceWordsBigEndian), R3_CAPS_PC=1 (capacités d'un Direct3D de PC au lieu de celles d'IndirectX : réductions
 * des textures, ronds dans l'eau, reflets de lumière). Mise au point à l'image capturée : R3_DRAW_PROBE=x,y,r (dessins
 * dont un sommet tombe près du point), R3_PROBE_PIXEL=x,y (triangles qui couvrent le point, profondeur),
 * R3_PROBE_WORLD=x,y,z,r (dessins dont un sommet est près du point du monde), R3_PROBE_MIRROR=1 (dessins vus d'une
 * caméra symétrique) ; R3_TELEPORT, R3_DRIVERINFO : port/glue/r3_teleport.c.
 *
 * EN: port/glue/d3d8.c — emulation of Direct3D 8 (and of the few D3DX functions) as seen by the game.
 *
 * Compiled on the game side (src/ headers, R3_NATIVE): the method tables are those of src/gli/gli_dx8.h, so at
 * the exact place where the reference code calls them. Resources (textures, surfaces, vertex and index
 * buffers) live in ordinary memory: Lock returns a real pointer. Draws are passed to the render layer
 * (port/render/r3_render.h), which alone talks to a graphics API (backends: vulkan, the default, and null).
 *
 * Advertised capabilities: those of a card with hardware transform and lighting, 4 texture stages, 16- and
 * 32-bit formats: the game's ordinary render path.
 *
 * Translation: textures (modified levels converted to B8G8R8A8 and sent at the first draw that binds them),
 * compact state (R3REN_State) built at each draw from the render and stage states, transforms, viewport,
 * lights and material passed on when they change, vertex layout taken from the FVF or the shader declaration
 * (two streams), viewport clear, texture render targets.
 * Variables: R3_D3D_STATS=1 (tally of calls, states, formats, primitives, on standard error),
 * R3_RENDER_CAPTURE=n1,n2,… and R3_RENDER_CAPTURE_DIR (PNGs of frames n), R3_D3D_TEXDUMP=directory (PNGs of
 * the textures sent, each level), R3_TEX_NATIVE_WORDS=1 (source images in host words, see
 * r3d_bSourceWordsBigEndian), R3_CAPS_PC=1 (capabilities of a PC Direct3D instead of those of IndirectX:
 * texture mipmaps, ripples in water, light reflections). Debugging on the captured frame: R3_DRAW_PROBE=x,y,r
 * (draws with a vertex falling near the point), R3_PROBE_PIXEL=x,y (triangles covering the point, depth),
 * R3_PROBE_WORLD=x,y,z,r (draws with a vertex near the world point), R3_PROBE_MIRROR=1 (draws seen from a
 * mirrored camera); R3_TELEPORT, R3_DRIVERINFO: port/glue/r3_teleport.c.
 */
#include "../../src/gli/gli_dx8.h"
#include "../../src/platform/r3_port.h"
#include "../render/r3_render.h"
#include "../sys/r3_sys.h"
#include "../r3_prof.h"
#include "../render/common/r3_fx.h"

void *R3HOST_WindowNative(void);
void R3HOST_WindowSetTitleSuffix(const char *szSuffix);

/* <stdio.h> vient de src/platform/r3_port.h (snprintf) | EN: <stdio.h> comes from src/platform/r3_port.h (snprintf) */
void *calloc(R3_size_t ulCount, R3_size_t ulSize);
typedef long long r3d_tdllS64;


/* ---- Relevé des appels (R3_D3D_STATS=1) : méthodes, états et valeurs, formats, primitives ; écrit sur la sortie
 * d'erreur aux images 60, 600, 3000 puis toutes les 3000, et à la libération du périphérique. ----
 * EN: ---- Call tally (R3_D3D_STATS=1): methods, states and values, formats, primitives; written to standard error
 * at frames 60, 600, 3000 then every 3000, and when the device is released. ---- */
char *getenv(const char *szName);
/* Variable d'environnement lue une fois par endroit d'appel (l'environnement ne change plus après le démarrage) :
 * les outils de mise au point ci-dessous sont consultés à chaque dessin, et getenv parcourt l'environnement sous
 * verrou
 * EN: Environment variable read once per call site (the environment no longer changes after startup): the debugging
 * tools below are consulted at each draw, and getenv walks the environment under a lock */
#define R3D_ENV(szName) ({ static int s_bRead; static const char *s_szValue; \
                           if (!s_bRead) { s_szValue = getenv(szName); s_bRead = 1; } s_szValue; })
typedef struct r3d_tdstStat { const char *szTag; ubiU32 a, b, c; ubiU32 ulCount; } r3d_tdstStat;
#define R3D_C_lStatSize 16384
static r3d_tdstStat r3d_a_stStat[R3D_C_lStatSize];
static int r3d_iStats = -1;
static int r3d_bStatsOn(void)
{
    if (r3d_iStats < 0)
        r3d_iStats = getenv("R3_D3D_STATS") != NULL;
    return r3d_iStats;
}
static void r3d_vStat(const char *szTag, ubiU32 a, ubiU32 b, ubiU32 c)
{
    ubiU32 h;
    if (!r3d_bStatsOn())
        return;
    h = ((ubiU32)(R3_size_t)szTag * 2654435761u ^ a * 40503u ^ b * 977u ^ c * 131u) & (R3D_C_lStatSize - 1);
    for (int i = 0; i < R3D_C_lStatSize; i++, h = (h + 1) & (R3D_C_lStatSize - 1)) {
        r3d_tdstStat *e = &r3d_a_stStat[h];
        if (e->szTag == NULL) {
            e->szTag = szTag; e->a = a; e->b = b; e->c = c;
        }
        if (e->szTag == szTag && e->a == a && e->b == b && e->c == c) {
            e->ulCount++;
            return;
        }
    }
}
static int r3d_iStatCmp(const void *x, const void *y)
{
    const r3d_tdstStat *e = x, *f = y;
    int k = strcmp(e->szTag ? e->szTag : "~", f->szTag ? f->szTag : "~");
    if (k) return k;
    if (e->a != f->a) return e->a < f->a ? -1 : 1;
    if (e->b != f->b) return e->b < f->b ? -1 : 1;
    return e->c < f->c ? -1 : e->c > f->c;
}
static void r3d_vStatDump(ubiU32 ulFrame)
{
    static r3d_tdstStat a_stCopy[R3D_C_lStatSize];
    if (!r3d_bStatsOn())
        return;
    memcpy(a_stCopy, r3d_a_stStat, sizeof a_stCopy);
    qsort(a_stCopy, R3D_C_lStatSize, sizeof a_stCopy[0], r3d_iStatCmp);
    fprintf(stderr, "[d3d] ==== relevé à l'image %u ====\n", (unsigned)ulFrame);
    for (int i = 0; i < R3D_C_lStatSize && a_stCopy[i].szTag; i++)
        fprintf(stderr, "[d3d] %-14s %10u %10u 0x%08x  x%u\n", a_stCopy[i].szTag, (unsigned)a_stCopy[i].a,
                (unsigned)a_stCopy[i].b, (unsigned)a_stCopy[i].c, (unsigned)a_stCopy[i].ulCount);
    fflush(stderr);
}
#define R3D_M_STAT(szName) r3d_vStat("m:" szName, 0, 0, 0)

#define R3D_E_FAIL ((DX8_HRESULT)0x80004005)
#define R3D_E_NOTAVAILABLE ((DX8_HRESULT)0x8876086A)   /* D3DERR_NOTAVAILABLE */
#define R3D_E_INVALIDCALL ((DX8_HRESULT)0x8876086C)    /* D3DERR_INVALIDCALL */

/* Octets par point d'un format D3DFMT_… (0 : format compressé ou inconnu)
 * EN: Bytes per pixel of a D3DFMT_… format (0: compressed or unknown format) */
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
    ubiU8 bDirty;                          /* écrit par le jeu depuis le dernier envoi à la couche de rendu
                                            * EN: written by the game since the last upload to the render layer */
    ubiU8 bEvicted;                        /* copie libérée après envoi (r3d_vSyncTexture) : p_ucBits est NULL
                                            * EN: copy freed after upload (r3d_vSyncTexture): p_ucBits is NULL */
    ubiU32 ulLevel;                        /* niveau dans la texture propriétaire
                                            * EN: level within the owning texture */
    void *p_vContainer;                    /* texture propriétaire (niveau), ou NULL
                                            * EN: owning texture (level), or NULL */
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

/* Les niveaux de texture envoyés à la couche de rendu ne gardent pas leur copie en mémoire centrale (le jeu ne relit
 * jamais une texture : il la réécrit entière par D3DXLoadSurfaceFromMemory ou GLI_fn_vUnLockSurfaceForBlit). Un accès
 * ultérieur recrée une copie vide ; bNeedOld : l'appelant relit l'image ou n'en réécrit qu'une partie, ce qui n'arrive
 * pas avec ce jeu (signalé une fois). R3_D3D_KEEPTEX=1 garde les copies.
 * EN: Texture levels sent to the render layer do not keep their copy in main memory (the game never reads a texture
 * back: it rewrites it entirely with D3DXLoadSurfaceFromMemory or GLI_fn_vUnLockSurfaceForBlit). A later access
 * recreates an empty copy; bNeedOld: the caller reads the image back or only rewrites part of it, which does not
 * happen with this game (reported once). R3_D3D_KEEPTEX=1 keeps the copies. */
static int r3d_bKeepTextureCopies(void)
{
    static int iKeep = -1;
    if (iKeep < 0)
        iKeep = getenv("R3_D3D_KEEPTEX") != NULL;
    return iKeep;
}
static ubiU8 *r3d_p_ucSurfBits(r3d_tdstSurface *s, int bNeedOld)
{
    if (s->p_ucBits == NULL) {
        static int bWarned;
        s->p_ucBits = calloc(1, (R3_size_t)s->ulPitch * s->ulHeight);
        if (bNeedOld && s->bEvicted && !bWarned) {
            bWarned = 1;
            fprintf(stderr, "[d3d] texture %ux%u relue après libération de sa copie : contenu perdu "
                            "(R3_D3D_KEEPTEX=1 pour garder les copies)\n", (unsigned)s->ulWidth, (unsigned)s->ulHeight);
        }
        s->bEvicted = 0;
    }
    return s->p_ucBits;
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
    R3D_M_STAT("SurfLock"); r3d_vStat("surflock", ((r3d_tdstSurface *)p)->eFormat, p_vRect != NULL, ulFlags);
    r3d_tdstSurface *s = (r3d_tdstSurface *)p;
    DX8_tdstLockedRect *l = p_vLocked;
    const ubiS32 *a4_lRect = p_vRect;
    if (!(ulFlags & 0x10u))                /* D3DLOCK_READONLY */
        s->bDirty = 1;
    l->lPitch = (ubiS32)s->ulPitch;
    l->p_vBits = r3d_p_ucSurfBits(s, a4_lRect != NULL || (ulFlags & 0x10u));
    if (a4_lRect)
        l->p_vBits = s->p_ucBits + (R3_size_t)a4_lRect[1] * s->ulPitch + (R3_size_t)a4_lRect[0] * r3d_ulBpp(s->eFormat);
    return D3D_OK;
}
static void r3d_vSyncWrittenTexture(r3d_tdstSurface *s);
static DX8_HRESULT r3d_lSurfUnlock(IDirect3DSurface8 *p)
{
    r3d_vSyncWrittenTexture((r3d_tdstSurface *)p);
    return D3D_OK;
}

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

/* ---- Textures (niveaux de détail : surfaces enfants) ---- | EN: ---- Textures (mip levels: child surfaces) ---- */
#define R3D_C_lMaxLevels 16
typedef struct r3d_tdstTexture {
    IDirect3DTexture8 stCom;
    ubiU32 ulRef;
    ubiU32 eFormat, ulUsage, ePool, ulLevels;
    r3d_tdstSurface *a_p_stLevel[R3D_C_lMaxLevels];
    R3REN_Texture hRen;                    /* texture de la couche de rendu | EN: render layer texture */
    ubiU32 eRenFormat;                     /* R3REN_FMT_… des points envoyés (B8G8R8A8 : convertis)
                                            * EN: R3REN_FMT_… of the pixels sent (B8G8R8A8: converted) */
    char *szName;                          /* nom de la texture du jeu (R3D_vTagTexture), NULL si inconnu
                                            * EN: name of the game texture (R3D_vTagTexture), NULL if unknown */
    ubiU32 ulGlowGen;                      /* génération des réglages du glow pour laquelle bGlow est calculé
                                            * EN: generation of the glow settings for which bGlow is computed */
    ubiU8 bGlow;                           /* brille dans le niveau en cours (.spc de la Xbox)
                                            * EN: glows in the current level (Xbox .spc) */
} r3d_tdstTexture;

static const IDirect3DTexture8Vtbl r3d_stTextureVtbl;

static ubiU32 r3d_ulTexAddRef(IDirect3DTexture8 *p) { return ++((r3d_tdstTexture *)p)->ulRef; }
static ubiU32 r3d_ulTexRelease(IDirect3DTexture8 *p)
{
    r3d_tdstTexture *t = (r3d_tdstTexture *)p;
    if (--t->ulRef)
        return t->ulRef;
    R3REN_TextureDestroy(t->hRen);
    free(t->szName);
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
    R3D_M_STAT("TexLock"); r3d_vStat("texlock", ((r3d_tdstTexture *)p)->eFormat, ulLevel, f);
    r3d_tdstTexture *t = (r3d_tdstTexture *)p;
    if (ulLevel >= t->ulLevels)
        return R3D_E_INVALIDCALL;
    return r3d_lSurfLock(&t->a_p_stLevel[ulLevel]->stCom, l, r, f);
}
static DX8_HRESULT r3d_lTexUnlock(IDirect3DTexture8 *p, ubiU32 ulLevel)
{
    r3d_tdstTexture *t = (r3d_tdstTexture *)p;
    if (ulLevel < t->ulLevels)
        r3d_vSyncWrittenTexture(t->a_p_stLevel[ulLevel]);
    return D3D_OK;
}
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
    for (;;) {                             /* 0 niveau demandé : chaîne complète jusqu'à 1×1
                                            * EN: 0 levels requested: full chain down to 1×1 */
        t->a_p_stLevel[n] = r3d_p_stNewSurface(w, h, eFormat, NULL);
        t->a_p_stLevel[n]->p_vContainer = t;
        t->a_p_stLevel[n]->ulLevel = n;
        t->a_p_stLevel[n]->bDirty = 1;
        n++;
        if ((ulLevels && n >= ulLevels) || n >= R3D_C_lMaxLevels || (w == 1 && h == 1))
            break;
        w = w > 1 ? w / 2 : 1;
        h = h > 1 ? h / 2 : 1;
    }
    t->ulLevels = n;
    /* formats 16 bits gardés tels quels si la couche de rendu les accepte (D3DFMT_R5G6B5 23, X1R5G5B5 24,
     * A1R5G5B5 25, A4R4G4B4 26)
     * EN: 16-bit formats kept as is if the render layer accepts them (D3DFMT_R5G6B5 23, X1R5G5B5 24, A1R5G5B5 25,
     * A4R4G4B4 26) */
    if (!(ulUsage & 1u) && eFormat >= 23 && eFormat <= 26 &&
        R3REN_TextureFormatSupported(R3REN_FMT_R5G6B5 + (eFormat - 23)))
        t->eRenFormat = R3REN_FMT_R5G6B5 + (eFormat - 23);
    t->hRen = R3REN_TextureCreate(ulWidth ? ulWidth : 1, ulHeight ? ulHeight : 1, n,
                                  ((ulUsage & 1u) ? R3REN_TEX_RENDERTARGET : 0) |   /* D3DUSAGE_RENDERTARGET */
                                  t->eRenFormat << R3REN_TEX_FMT_SHIFT);
    return t;
}

/* ---- Tampons de sommets et d'index ---- | EN: ---- Vertex and index buffers ---- */
typedef struct r3d_tdstBuffer {
    union {
        IDirect3DVertexBuffer8 stVB;
        IDirect3DIndexBuffer8 stIB;
    } u;
    ubiU32 ulRef;
    ubiU32 ulLength, ulUsage, ulFVFOrFormat, ePool, bIndex;
    ubiU32 ulId, ulVersion;                /* identité et version (chaque verrou en écriture) pour la couche de rendu
                                            * EN: identity and version (each write lock) for the render layer */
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
    R3REN_Finish();                        /* fil de rendu : un dessin enregistré peut encore lire ces sommets
                                            * EN: render thread: a recorded draw may still read these vertices */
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
    r3d_vStat(((r3d_tdstBuffer *)p)->bIndex ? "m:IBLock" : "m:VBLock", 0, 0, 0); r3d_vStat("buflock", ((r3d_tdstBuffer *)p)->bIndex, ulSize == 0, ulFlags);
    r3d_tdstBuffer *b = p;
    (void)ulSize;
    if (!(ulFlags & 0x10u))                /* D3DLOCK_READONLY */
        b->ulVersion++;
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
    {
        static ubiU32 ulNextId;
        b->ulId = ++ulNextId;
    }
    b->p_ucData = calloc(1, ulLength ? ulLength : 1);
    return b;
}

/* ---- Périphérique ---- | EN: ---- Device ---- */
#define R3D_C_lMaxStages 8
#define R3D_C_lMaxLights 32
#define R3D_C_lMaxShaders 64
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
    r3d_tdstBuffer *a2_p_stStream[2], *p_stIndices;
    ubiU32 a2_ulStreamStride[2], ulBaseVertex, ulVertexShader, ulNextShader, ulPalette;
    R3REN_VertexLayout a_stShaderLayout[R3D_C_lMaxShaders];   /* déclarations des nuanceurs (sans fonction)
                                                               * EN: shader declarations (no function) */
    R3REN_VertexLayout stFVFLayout;        /* dernier FVF traduit | EN: last FVF translated */
    ubiU32 ulFVFLayoutKey;
    r3d_tdstSurface *p_stTargetOfTexture;  /* surface cible quand elle appartient à une texture
                                            * EN: target surface when it belongs to a texture */
    ubiU32 ulFrame;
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
    r3d_vStatDump(0);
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

/* D3DDISPLAYMODE : largeur, hauteur, fréquence, format. La fréquence règle la synchronisation adaptative du jeu
 * (GLI_DRV_vFlipDeviceWithSyncro) : 60 Hz, ou R3_REFRESH_HZ (banc de performances : une valeur haute, avec
 * R3_MAX_FPS=0 et FrameRateLimit=0, laisse le jeu tourner aussi vite qu'il peut).
 * EN: D3DDISPLAYMODE: width, height, refresh rate, format. The refresh rate drives the game's adaptive sync
 * (GLI_DRV_vFlipDeviceWithSyncro): 60 Hz, or R3_REFRESH_HZ (performance bench: a high value, with
 * R3_MAX_FPS=0 and FrameRateLimit=0, lets the game run as fast as it can). */
static DX8_HRESULT r3d_lGetDisplayMode(IDirect3DDevice8 *p, void *p_vMode)
{
    ubiU32 *m = p_vMode;
    const char *szHz = getenv("R3_REFRESH_HZ");
    m[0] = R3D_M_DEV(p)->ulWidth;
    m[1] = R3D_M_DEV(p)->ulHeight;
    m[2] = szHz && atoi(szHz) > 0 ? (ubiU32)atoi(szHz) : 60;
    m[3] = R3D_M_DEV(p)->eBackFormat;
    return D3D_OK;
}
/* ---- Traduction vers la couche de rendu ---- | EN: ---- Translation to the render layer ---- */
static ubiU32 r3d_ulReadPixel(const ubiU8 *p, ubiU32 f);
static void r3d_vWritePixel(ubiU8 *p, ubiU32 f, ubiU32 v);
static ubiU32 r3d_ulVertexCount(ubiU32 ePrim, ubiU32 n);

/* Envoie à la couche de rendu les niveaux modifiés d'une texture (convertis en B8G8R8A8)
 * EN: Sends the modified levels of a texture to the render layer (converted to B8G8R8A8) */
static void r3d_vSyncTexture2(r3d_tdstTexture *t);
static void r3d_vSyncTexture(r3d_tdstTexture *t)
{
    R3PROF_Begin(R3PROF_TEXTURES);
    r3d_vSyncTexture2(t);
    R3PROF_End(R3PROF_TEXTURES);
}
static void r3d_vSyncTexture2(r3d_tdstTexture *t)
{
    static ubiU32 *a_ulTmp;
    static R3_size_t ulTmpSize;
    if (t == NULL || (t->ulUsage & 1u))    /* cible de rendu : son contenu est sur le processeur graphique
                                            * EN: render target: its contents are on the GPU */
        return;
    for (ubiU32 l = 0; l < t->ulLevels; l++) {
        r3d_tdstSurface *s = t->a_p_stLevel[l];
        R3_size_t n = (R3_size_t)s->ulWidth * s->ulHeight;
        ubiU32 ulBpp = r3d_ulBpp(s->eFormat);
        if (!s->bDirty)
            continue;
        s->bDirty = 0;
        if (s->p_ucBits == NULL)           /* marquée modifiée sans avoir été écrite
                                            * EN: marked modified without having been written */
            r3d_p_ucSurfBits(s, 0);
        if (R3D_ENV("R3_D3D_TEXDUMP")) {   /* mise au point : chaque niveau de chaque texture envoyée
                                            * EN: debugging: each level of each texture sent */
            static ubiU32 ulDumped;
            char szPath[1024];
            snprintf(szPath, sizeof szPath, "%s/tex_%04u_%p_f%u_%ux%u_n%u.png", R3D_ENV("R3_D3D_TEXDUMP"), (unsigned)(l ? ulDumped - 1 : ulDumped++),
                     (void *)t, (unsigned)s->eFormat, (unsigned)s->ulWidth, (unsigned)s->ulHeight, (unsigned)l);
            if (s->eFormat == 21)
                R3REN_WritePNG(szPath, s->p_ucBits, s->ulWidth, s->ulHeight, s->ulPitch);
            else if (n <= 1024 * 1024) {    /* autres formats : convertis point par point
                                             * EN: other formats: converted pixel by pixel */
                static ubiU32 a_ulDump[1024 * 1024];
                for (ubiU32 y = 0; y < s->ulHeight; y++)
                    for (ubiU32 x = 0; x < s->ulWidth; x++)
                        a_ulDump[(R3_size_t)y * s->ulWidth + x] =
                            r3d_ulReadPixel(s->p_ucBits + (R3_size_t)y * s->ulPitch + (R3_size_t)x * ulBpp, s->eFormat);
                R3REN_WritePNG(szPath, a_ulDump, s->ulWidth, s->ulHeight, s->ulWidth * 4);
            }
        }
        if (s->eFormat == 21 || t->eRenFormat != R3REN_FMT_B8G8R8A8)   /* A8R8G8B8 (B, G, R, A) ou 16 bits gardés
                                                                        * EN: A8R8G8B8 (B, G, R, A) or kept 16-bit */
            R3REN_TextureUpdate(t->hRen, l, 0, 0, s->ulWidth, s->ulHeight, s->p_ucBits, s->ulPitch);
        else {
            if (n > ulTmpSize) {
                free(a_ulTmp);
                a_ulTmp = malloc(n * 4);
                ulTmpSize = n;
            }
            for (ubiU32 y = 0; y < s->ulHeight; y++) {
                const ubiU8 *p_ucRow = s->p_ucBits + (R3_size_t)y * s->ulPitch;
                for (ubiU32 x = 0; x < s->ulWidth; x++)
                    a_ulTmp[(R3_size_t)y * s->ulWidth + x] = r3d_ulReadPixel(p_ucRow + (R3_size_t)x * ulBpp, s->eFormat);
            }
            R3REN_TextureUpdate(t->hRen, l, 0, 0, s->ulWidth, s->ulHeight, a_ulTmp, s->ulWidth * 4);
        }
        if (s->bOwnsBits && !r3d_bKeepTextureCopies()) {   /* la couche de rendu a recopié l'image
                                                            * EN: the render layer has copied the image */
            free(s->p_ucBits);
            s->p_ucBits = NULL;
            s->bEvicted = 1;
        }
    }
}

/* Niveau de texture que le jeu vient de finir d'écrire (déverrouillage, D3DXLoadSurface…) : envoyé tout de suite à la
 * couche de rendu, ce qui libère sa copie sans attendre que la texture serve à un dessin
 * EN: Texture level the game has just finished writing (unlock, D3DXLoadSurface…): sent right away to the render
 * layer, which frees its copy without waiting for the texture to be used by a draw */
static void r3d_vSyncWrittenTexture(r3d_tdstSurface *s)
{
    if (s->p_vContainer && s->bDirty && !r3d_bKeepTextureCopies())
        r3d_vSyncTexture(s->p_vContainer);
}

/* Disposition des sommets d'un FVF de Direct3D 8 (flux 0, pas ulStride) ; rend la taille d'un sommet
 * EN: Vertex layout of a Direct3D 8 FVF (stream 0, stride ulStride); returns the size of a vertex */
static ubiU32 r3d_ulLayoutFromFVF(R3REN_VertexLayout *l, ubiU32 ulFVF, ubiU32 ulStride)
{
    ubiU32 ulOff = 0, ulPos = ulFVF & 0xEu, ulNbTex = (ulFVF >> 8) & 0xFu;
    memset(l, 0, sizeof *l);
    l->ucNbStreams = 1;
    l->a2_uwStride[0] = (ubiU16)ulStride;
    if (ulPos == 0x4u) {                   /* XYZRHW */
        l->a_stAttrib[R3REN_ATTR_POSITION].eType = R3REN_TYPE_FLOAT4;
        l->bPreTransformed = 1;
        ulOff = 16;
    } else if (ulPos) {                    /* XYZ, puis 0 à 5 poids de mélange (ignorés)
                                            * EN: XYZ, then 0 to 5 blend weights (ignored) */
        l->a_stAttrib[R3REN_ATTR_POSITION].eType = R3REN_TYPE_FLOAT3;
        ulOff = 12 + (ulPos >= 6u ? ((ulPos - 4u) / 2u) * 4u : 0u);
    }
    if (ulFVF & 0x10u) {                   /* NORMAL */
        l->a_stAttrib[R3REN_ATTR_NORMAL].eType = R3REN_TYPE_FLOAT3;
        l->a_stAttrib[R3REN_ATTR_NORMAL].uwOffset = (ubiU16)ulOff;
        ulOff += 12;
    }
    if (ulFVF & 0x20u)                     /* PSIZE */
        ulOff += 4;
    if (ulFVF & 0x40u) {                   /* DIFFUSE */
        l->a_stAttrib[R3REN_ATTR_DIFFUSE].eType = R3REN_TYPE_COLOR;
        l->a_stAttrib[R3REN_ATTR_DIFFUSE].uwOffset = (ubiU16)ulOff;
        ulOff += 4;
    }
    if (ulFVF & 0x80u) {                   /* SPECULAR */
        l->a_stAttrib[R3REN_ATTR_SPECULAR].eType = R3REN_TYPE_COLOR;
        l->a_stAttrib[R3REN_ATTR_SPECULAR].uwOffset = (ubiU16)ulOff;
        ulOff += 4;
    }
    for (ubiU32 i = 0; i < ulNbTex; i++) {
        static const ubiU8 a4_ucDims[4] = {2, 3, 4, 1};   /* D3DFVF_TEXCOORDSIZEn */
        ubiU32 ulDims = a4_ucDims[(ulFVF >> (16 + 2 * i)) & 3u];
        if (i < 4) {
            l->a_stAttrib[R3REN_ATTR_TEXCOORD0 + i].eType = (ubiU8)(R3REN_TYPE_FLOAT1 + ulDims - 1);
            l->a_stAttrib[R3REN_ATTR_TEXCOORD0 + i].uwOffset = (ubiU16)ulOff;
        }
        ulOff += 4 * ulDims;
    }
    return ulOff;
}

/* Disposition des sommets d'une déclaration de nuanceur de Direct3D 8 (registres du pipeline fixe : v0 position,
 * v3 normale, v5 diffuse, v6 spéculaire, v7… coordonnées de texture)
 * EN: Vertex layout of a Direct3D 8 shader declaration (fixed pipeline registers: v0 position, v3 normal,
 * v5 diffuse, v6 specular, v7… texture coordinates) */
static void r3d_vLayoutFromDeclaration(R3REN_VertexLayout *l, const ubiU32 *a_ulTokens)
{
    static const ubiU8 a8_ucSize[8] = {4, 8, 12, 16, 4, 4, 4, 8};
    static const ubiU8 a8_ucType[8] = {R3REN_TYPE_FLOAT1, R3REN_TYPE_FLOAT2, R3REN_TYPE_FLOAT3, R3REN_TYPE_FLOAT4,
                                       R3REN_TYPE_COLOR, R3REN_TYPE_NONE, R3REN_TYPE_NONE, R3REN_TYPE_NONE};
    ubiU32 ulStream = 0, ulOff = 0;
    memset(l, 0, sizeof *l);
    for (int i = 0; i < 64 && a_ulTokens[i] != 0xFFFFFFFFu; i++) {
        ubiU32 t = a_ulTokens[i], eKind = t >> 29;
        if (eKind == 1) {                  /* D3DVSD_STREAM */
            ulStream = t & 0xFu;
            ulOff = 0;
            if (ulStream < 2 && ulStream + 1 > l->ucNbStreams)
                l->ucNbStreams = (ubiU8)(ulStream + 1);
        } else if (eKind == 2) {           /* D3DVSD_REG ou D3DVSD_SKIP | EN: D3DVSD_REG or D3DVSD_SKIP */
            if (t & 0x10000000u) {
                ulOff += 4 * ((t >> 16) & 0xFu);
                continue;
            }
            ubiU32 eType = (t >> 16) & 7u, ulReg = t & 0x1Fu;
            int iAttr = ulReg == 0 ? R3REN_ATTR_POSITION : ulReg == 3 ? R3REN_ATTR_NORMAL : ulReg == 5 ? R3REN_ATTR_DIFFUSE
                      : ulReg == 6 ? R3REN_ATTR_SPECULAR : (ulReg >= 7 && ulReg < 11) ? R3REN_ATTR_TEXCOORD0 + (int)(ulReg - 7) : -1;
            if (iAttr >= 0 && ulStream < 2) {
                l->a_stAttrib[iAttr].eType = a8_ucType[eType];
                l->a_stAttrib[iAttr].ucStream = (ubiU8)ulStream;
                l->a_stAttrib[iAttr].uwOffset = (ubiU16)ulOff;
            }
            ulOff += a8_ucSize[eType];
        }
    }
}

/* Disposition courante (FVF ou nuanceur), avec les pas des flux
 * EN: Current layout (FVF or shader), with the stream strides */
static const R3REN_VertexLayout *r3d_p_stLayout(r3d_tdstDevice *d, ubiU32 ulStrideUP)
{
    ubiU32 h = d->ulVertexShader;
    if (h & 1u) {
        R3REN_VertexLayout *l = &d->a_stShaderLayout[(h >> 1) % R3D_C_lMaxShaders];
        l->a2_uwStride[0] = (ubiU16)(ulStrideUP ? ulStrideUP : d->a2_ulStreamStride[0]);
        l->a2_uwStride[1] = (ubiU16)d->a2_ulStreamStride[1];
        return l;
    }
    {
        ubiU32 ulStride = ulStrideUP ? ulStrideUP : d->a2_ulStreamStride[0];
        if (d->ulFVFLayoutKey != h || d->stFVFLayout.a2_uwStride[0] != ulStride || d->stFVFLayout.ucNbStreams == 0) {
            r3d_ulLayoutFromFVF(&d->stFVFLayout, h, ulStride);
            d->ulFVFLayoutKey = h;
        }
    }
    return &d->stFVFLayout;
}

static float r3d_fBits(ubiU32 v)
{
    float f;
    memcpy(&f, &v, 4);
    return f;
}

/* 2D sur écran large. Le jeu place sa 2D (compteurs, menus, textes) et ses objets superposés en proportion de
 * l'écran : sur un écran plus large que 4:3, ils étaient étirés (la 3D, elle, élargit son champ). Pendant la passe des
 * objets superposés (fn_vDisplayFix, src/main/main.c : R3_vFix2DBegin/End en natif), qui dessine presque toute la
 * 2D, les abscisses d'écran sont ramenées vers le centre d'un facteur (4/3) / (largeur / hauteur) dans le nuanceur
 * de sommets (R3REN_State.fScreenXScale) : 2D et objets superposés gardent ensemble leur composition 4:3, centrée.
 * Exception : un aplat sans texture qui couvre (presque) toute la largeur (fondu, bandes de cinéma) reste pleine
 * largeur. Réglage « Stretch2D » de Rayman3Port.ini : 1 rend l'étirement d'origine.
 *
 * EN: 2D on widescreen. The game places its 2D (counters, menus, text) and its overlaid objects in proportion to
 * the screen: on a screen wider than 4:3, they were stretched (the 3D, for its part, widens its field of view).
 * During the overlaid objects pass (fn_vDisplayFix, src/main/main.c: R3_vFix2DBegin/End in native), which draws
 * almost all of the 2D, screen abscissas are brought toward the center by a factor of (4/3) / (width / height)
 * in the vertex shader (R3REN_State.fScreenXScale): 2D and overlaid objects together keep their 4:3
 * composition, centered. Exception: an untextured flat fill that covers (almost) the whole width (fade,
 * cinematic bars) stays full width. "Stretch2D" setting of Rayman3Port.ini: 1 restores the original stretching. */
static int r3d_bInFix2D;
static float r3d_fFix2DScale = 1.0f, r3d_fDrawXScale = 1.0f;

static void r3d_vGlowCompose(r3d_tdstDevice *d);
void R3_vFix2DBegin(void)
{
    static int iStretch = -1;
    const r3d_tdstDevice *d = r3d_p_stDevice ? R3D_M_DEV(r3d_p_stDevice) : NULL;
    /* effets d'écran de la Xbox (filtres, gouttes, glow) : après la 3D, avant la 2D et l'interface, comme sur Xbox
     * EN: Xbox screen effects (filters, drops, glow): after the 3D, before the 2D and the interface, as on Xbox */
    if (d != NULL)
        r3d_vGlowCompose((r3d_tdstDevice *)d);
    if (iStretch < 0)
        iStretch = GetPrivateProfileIntA("Rayman3", "Stretch2D", 0, "\\Preferences\\Rayman3Port.ini") != 0;
    r3d_bInFix2D = 0;
    if (iStretch || d == NULL || d->ulHeight == 0)
        return;
    r3d_fFix2DScale = (4.0f / 3.0f) / ((float)d->ulWidth / (float)d->ulHeight);
    r3d_bInFix2D = r3d_fFix2DScale < 0.999f;
}

void R3_vFix2DEnd(void)
{
    r3d_bInFix2D = 0;
}

/* Facteur d'un dessin de la passe des objets superposés : 1 pour un aplat sans texture de toute la largeur
 * EN: Factor of a draw in the overlaid objects pass: 1 for a full-width untextured flat fill */
static float r3d_fXScaleOfDraw(const r3d_tdstDevice *d, const R3REN_Draw *st)
{
    const R3REN_VertexLayout *l = st->p_stLayout;
    const R3REN_Attrib *a = &l->a_stAttrib[R3REN_ATTR_POSITION];
    float fMin = 1e30f, fMax = -1e30f;
    if (!r3d_bInFix2D || d->p_stRenderTarget != d->p_stBackBuffer)
        return 1.0f;
    if (l->bPreTransformed && d->a8_p_vTexture[0] == NULL && st->a2_pvStream[a->ucStream] != NULL) {
        for (ubiU32 i = 0; i < st->ulVertexCount; i++) {
            float x;
            memcpy(&x, (const ubiU8 *)st->a2_pvStream[a->ucStream] +
                           (R3_size_t)(st->ulFirstVertex + i) * l->a2_uwStride[a->ucStream] + a->uwOffset, sizeof x);
            fMin = x < fMin ? x : fMin;
            fMax = x > fMax ? x : fMax;
        }
        if (fMax - fMin >= 0.98f * (float)d->ulWidth)
            return 1.0f;
    }
    return r3d_fFix2DScale;
}

/* 2D recadrée : un fond opaque de toute la largeur (menus) laisserait voir, sur les côtés, la couleur d'effacement
 * de la 3D absente ; les bandes sont alors noires, une fois par image
 * EN: reframed 2D: an opaque full-width background (menus) would show, on the sides, the clear color of the absent
 * 3D; the bars are then black, once per frame */
static void r3d_vFix2DBands(const r3d_tdstDevice *d, const R3REN_Draw *st)
{
    static ubiU32 ulDoneFrame = ~0u;
    const R3REN_VertexLayout *l = st->p_stLayout;
    const R3REN_Attrib *a;
    float fMin = 1e30f, fMax = -1e30f;
    int32_t a8_lRect[8];
    ubiU32 ulBand;
    if (r3d_fDrawXScale >= 0.999f || d->p_stRenderTarget != d->p_stBackBuffer || d->a256_ulRenderState[27] != 0 ||
        ulDoneFrame == d->ulFrame || !l->bPreTransformed || st->a2_pvStream[l->a_stAttrib[R3REN_ATTR_POSITION].ucStream] == NULL)
        return;
    a = &l->a_stAttrib[R3REN_ATTR_POSITION];
    for (ubiU32 i = 0; i < st->ulVertexCount; i++) {
        float x;
        memcpy(&x, (const ubiU8 *)st->a2_pvStream[a->ucStream] +
                       (R3_size_t)(st->ulFirstVertex + i) * l->a2_uwStride[a->ucStream] + a->uwOffset, sizeof x);
        fMin = x < fMin ? x : fMin;
        fMax = x > fMax ? x : fMax;
    }
    if (fMax - fMin < 0.98f * (float)d->ulWidth)
        return;
    ulDoneFrame = d->ulFrame;
    ulBand = (ubiU32)((float)d->ulWidth * (1.0f - r3d_fDrawXScale) * 0.5f + 0.5f);
    a8_lRect[0] = 0, a8_lRect[1] = 0, a8_lRect[2] = (int32_t)ulBand, a8_lRect[3] = (int32_t)d->ulHeight;
    a8_lRect[4] = (int32_t)(d->ulWidth - ulBand), a8_lRect[5] = 0;
    a8_lRect[6] = (int32_t)d->ulWidth, a8_lRect[7] = (int32_t)d->ulHeight;
    R3REN_Clear(1, 0xFF000000u, 1.0f, 0, 2, a8_lRect);
}

/* État compact (états de rendu et d'étages de texture du périphérique), textures liées envoyées si modifiées
 * EN: Compact state (the device's render and texture stage states), bound textures sent if modified */
int R3GLUE_bSkipSameState = -1;              /* état identique non renvoyé (R3_STATE_SKIP=0 : toujours ; banc)
                                              * EN: identical state not resent (R3_STATE_SKIP=0: always; bench) */
static R3REN_State r3d_stLastState;          /* dernier état envoyé par r3d_vSendState
                                              * EN: last state sent by r3d_vSendState */
static int r3d_bLastStateValid;

static void r3d_vSendState(r3d_tdstDevice *d)
{
    const ubiU32 *rs = d->a256_ulRenderState;
    R3REN_State st;
    memset(&st, 0, sizeof st);
    st.bBlend = rs[27] != 0;
    st.eSrcBlend = (ubiU8)rs[19];
    st.eDestBlend = (ubiU8)rs[20];
    st.eBlendOp = (ubiU8)(rs[171] ? rs[171] : 1);
    st.ucColorWriteMask = (ubiU8)(rs[168] & 0xFu);
    st.bZTest = rs[7] != 0 && d->p_stZStencil != NULL;
    st.bZWrite = st.bZTest && rs[14] != 0;
    st.eZFunc = (ubiU8)rs[23];
    st.eCullMode = (ubiU8)rs[22];
    st.eFillMode = (ubiU8)rs[8];
    st.bFlatShade = rs[9] == 1;
    st.bStencil = rs[52] != 0;
    st.eStencilFail = (ubiU8)rs[53];
    st.eStencilZFail = (ubiU8)rs[54];
    st.eStencilPass = (ubiU8)rs[55];
    st.eStencilFunc = (ubiU8)rs[56];
    st.ulStencilRef = rs[57];
    st.ulStencilMask = rs[58];
    st.ulStencilWriteMask = rs[59];
    st.bAlphaTest = rs[15] != 0;
    st.eAlphaFunc = (ubiU8)rs[25];
    st.ucAlphaRef = (ubiU8)rs[24];
    st.bFog = rs[28] != 0;
    st.eFogTableMode = (ubiU8)rs[35];
    st.eFogVertexMode = (ubiU8)rs[140];
    st.bRangeFog = rs[48] != 0;
    st.fFogStart = r3d_fBits(rs[36]);
    st.fFogEnd = r3d_fBits(rs[37]);
    st.fFogDensity = r3d_fBits(rs[38]);
    st.ulFogColor = rs[34];
    st.bLighting = rs[137] != 0;
    st.bSpecular = rs[29] != 0;
    st.bColorVertex = rs[141] != 0;
    st.bLocalViewer = rs[142] != 0;
    st.bNormalizeNormals = rs[143] != 0;
    st.eDiffuseSource = (ubiU8)rs[145];
    st.eSpecularSource = (ubiU8)rs[146];
    st.eAmbientSource = (ubiU8)rs[147];
    st.eEmissiveSource = (ubiU8)rs[148];
    st.ulAmbient = rs[139];
    st.ulTextureFactor = rs[60];
    st.fScreenXScale = r3d_fDrawXScale;   /* 2D sur écran large (R3_vFix2DBegin)
                                           * EN: 2D on widescreen (R3_vFix2DBegin) */
    for (int i = 0; i < R3REN_C_lMaxStages; i++) {
        const ubiU32 *t = d->a8_32_ulTSS[i];
        R3REN_Stage *g = &st.a_stStage[i];
        r3d_tdstTexture *p_stTex = d->a8_p_vTexture[i];
        g->eColorOp = (ubiU8)t[1];
        g->eColorArg1 = (ubiU8)t[2];
        g->eColorArg2 = (ubiU8)t[3];
        g->eAlphaOp = (ubiU8)t[4];
        g->eAlphaArg1 = (ubiU8)t[5];
        g->eAlphaArg2 = (ubiU8)t[6];
        g->ucTexCoordIndex = (ubiU8)(t[11] & 0xFFFFu);
        g->eTexGen = (ubiU8)(t[11] >> 16);
        g->ucTransformFlags = (ubiU8)((t[24] & 0xFFu) | ((t[24] & 0x100u) ? 0x80u : 0u));
        g->eAddressU = (ubiU8)t[13];
        g->eAddressV = (ubiU8)t[14];
        g->eMagFilter = (ubiU8)t[16];
        g->eMinFilter = (ubiU8)t[17];
        g->eMipFilter = (ubiU8)t[18];
        g->eColorArg0 = (ubiU8)t[26];
        g->eAlphaArg0 = (ubiU8)t[27];
        g->eResultArg = (ubiU8)t[28];
        if (p_stTex) {
            r3d_vSyncTexture(p_stTex);
            g->hTexture = p_stTex->hRen;
        }
        if (g->eColorOp == 1)              /* D3DTOP_DISABLE : les étages suivants sont ignorés
                                            * EN: D3DTOP_DISABLE: the following stages are ignored */
            break;
    }
    /* état identique au dernier envoyé : rien à renvoyer (le dorsal le garde) ; oublié quand un autre appelant pose
     * son propre état (films : R3D_vBeginExternalDisplay)
     * EN: state identical to the last one sent: nothing to resend (the backend keeps it); forgotten when another
     * caller
     * sets its own state (movies: R3D_vBeginExternalDisplay) */
    if (R3GLUE_bSkipSameState < 0)
        R3GLUE_bSkipSameState = R3D_ENV("R3_STATE_SKIP") == NULL || R3D_ENV("R3_STATE_SKIP")[0] != '0';
    if (R3GLUE_bSkipSameState && r3d_bLastStateValid && memcmp(&st, &r3d_stLastState, sizeof st) == 0)
        return;
    r3d_stLastState = st;
    r3d_bLastStateValid = 1;
    R3REN_SetState(&st);
}

/* Mise au point (R3_DRAW_PROBE=x,y,r : point de l'image en pixels, rayon) : à l'image qui sera capturée
 * (R3_RENDER_CAPTURE), écrit chaque dessin dont un sommet tombe à moins de r pixels du point (texture, matrice du
 * monde, premier sommet dans le monde). R3OBJ_g_pvCurrentSO : super-objet en cours d'affichage (r3_objdiag.c).
 * EN: Debugging (R3_DRAW_PROBE=x,y,r: image point in pixels, radius): on the frame that will be captured
 * (R3_RENDER_CAPTURE), writes each draw with a vertex falling within r pixels of the point (texture, world
 * matrix, first vertex in the world). R3OBJ_g_pvCurrentSO: superobject being displayed (r3_objdiag.c). */
extern void *R3OBJ_g_pvCurrentSO;
int R3TP_iMirrorMode(void);
#define R3D_M_MirrorMode() R3TP_iMirrorMode()
void R3TP_vEachFrame(unsigned ulFrame);
void R3TP_vDriverInfo(unsigned ulFrame);
void R3TP_vMirrors(unsigned ulFrame);
float sqrtf(float);
static int r3d_bCaptureFrame(ubiU32 ulFrame);
static void r3d_vDebugTakeView(r3d_tdstDevice *d, const R3REN_VertexLayout *l);
static void r3d_vProbe(r3d_tdstDevice *d, const R3REN_Draw *st)
{
    static int bInit, bOn;
    static float fX, fY, fR;
    const R3REN_VertexLayout *l = st->p_stLayout;
    const R3REN_Attrib *a;
    const float *W = d->a512_16_fTransform[256], *V = d->a512_16_fTransform[2], *P = d->a512_16_fTransform[3];
    ubiU32 i, n = 0;
    float fBest = 1e30f;
    if (!bInit) {
        const char *s = R3D_ENV("R3_DRAW_PROBE");
        bInit = 1;
        bOn = s != NULL && sscanf(s, "%f,%f,%f", &fX, &fY, &fR) == 3;
    }
    if (r3d_bCaptureFrame(d->ulFrame + 1) && R3D_ENV("R3_PROBE_MIRROR") != NULL) {
        /* dessins de l'image capturée vus d'une caméra symétrique (miroir) : déterminant négatif de la vue
         * EN: draws of the captured frame seen from a mirrored camera (mirror): negative view determinant */
        float fDet = V[0] * (V[5] * V[10] - V[6] * V[9]) - V[1] * (V[4] * V[10] - V[6] * V[8]) + V[2] * (V[4] * V[9] - V[5] * V[8]);
        static ubiU32 ulLastFrame, ulNeg, ulAll;
        if (ulLastFrame != d->ulFrame + 1) {
            if (ulLastFrame)
                printf("[probe] image %u : %u dessins dont %u vus en miroir\n", (unsigned)ulLastFrame, (unsigned)ulAll, (unsigned)ulNeg);
            ulLastFrame = d->ulFrame + 1;
            ulNeg = ulAll = 0;
        }
        ulAll++;
        ulNeg += fDet < 0.0f;
        if (fDet >= 0.0f && R3D_ENV("R3_PROBE_MIRROR")[0] == '2')
            printf("[probe] reflet image %u proche=%g W.t=(%.1f %.1f %.1f) prim=%u nb=%u tex=%p cull=%u zf=%u zen=%u blend=%u stencil=%u clip=%u\n", (unsigned)d->ulFrame + 1,
                   -P[14] / P[10], W[12], W[13], W[14],
                   (unsigned)st->ePrimitive, (unsigned)st->ulVertexCount, d->a8_p_vTexture[0], (unsigned)d->a256_ulRenderState[22],
                   (unsigned)d->a256_ulRenderState[23], (unsigned)d->a256_ulRenderState[7], (unsigned)d->a256_ulRenderState[27],
                   (unsigned)d->a256_ulRenderState[52], (unsigned)d->a256_ulRenderState[152]);
        if (R3D_M_MirrorMode() == 3 && l != NULL) {
            /* objet du miroir (surface de l'eau) : GLI_fn_vDrawMirror(1) en cours
             * EN: mirror object (water surface): GLI_fn_vDrawMirror(1) in progress */
            const R3REN_Attrib *pa = &l->a_stAttrib[R3REN_ATTR_POSITION];
            const float *v0 = st->a2_pvStream[pa->ucStream] ? (const float *)((const ubiU8 *)st->a2_pvStream[pa->ucStream] + (R3_size_t)st->ulFirstVertex * l->a2_uwStride[pa->ucStream] + pa->uwOffset) : NULL;
            const ubiU32 *rs = d->a256_ulRenderState, *t0 = d->a8_32_ulTSS[0];
            printf("[probe] miroir-objet image %u prim=%u nb=%u fvf=%x tex=%p fmt=%u W.t=(%.2f %.2f %.2f) v0=(%.2f %.2f %.2f) zen=%u zw=%u zf=%u "
                   "blend=%u/%u/%u at=%u/%u/%u cull=%u op=%u/%u/%u aop=%u/%u/%u light=%u fog=%u tf=%x stencil=%u\n",
                   (unsigned)d->ulFrame + 1, (unsigned)st->ePrimitive, (unsigned)st->ulVertexCount, (unsigned)d->ulVertexShader,
                   d->a8_p_vTexture[0], d->a8_p_vTexture[0] ? (unsigned)((r3d_tdstTexture *)d->a8_p_vTexture[0])->eFormat : 0u,
                   W[12], W[13], W[14], v0 ? v0[0] : 0.f, v0 ? v0[1] : 0.f, v0 ? v0[2] : 0.f, (unsigned)rs[7], (unsigned)rs[14],
                   (unsigned)rs[23], (unsigned)rs[27], (unsigned)rs[19], (unsigned)rs[20], (unsigned)rs[15], (unsigned)rs[25],
                   (unsigned)rs[24], (unsigned)rs[22], (unsigned)t0[1], (unsigned)t0[2], (unsigned)t0[3], (unsigned)t0[4],
                   (unsigned)t0[5], (unsigned)t0[6], (unsigned)rs[137], (unsigned)rs[28], (unsigned)rs[60], (unsigned)rs[52]);
        }
    }
    {
        /* R3_PROBE_WORLD=x,y,z,r : dessins de l'image capturée dont la matrice du monde est à moins de r du point
         * EN: R3_PROBE_WORLD=x,y,z,r: draws of the captured frame whose world matrix is within r of the point */
        static int bWInit, bWOn;
        static float fWX, fWY, fWZ, fWR;
        if (!bWInit) {
            const char *s = R3D_ENV("R3_PROBE_WORLD");
            bWInit = 1;
            bWOn = s != NULL && sscanf(s, "%f,%f,%f,%f", &fWX, &fWY, &fWZ, &fWR) == 4;
        }
        int bNear = 0;
        if (bWOn && r3d_bCaptureFrame(d->ulFrame + 1) && l != NULL && !l->bPreTransformed
            && l->a_stAttrib[R3REN_ATTR_POSITION].eType != R3REN_TYPE_NONE
            && st->a2_pvStream[l->a_stAttrib[R3REN_ATTR_POSITION].ucStream] != NULL) {
            const R3REN_Attrib *pa = &l->a_stAttrib[R3REN_ATTR_POSITION];
            for (ubiU32 k = st->ulFirstVertex; k < st->ulFirstVertex + st->ulVertexCount && !bNear; k++) {
                const float *v = (const float *)((const ubiU8 *)st->a2_pvStream[pa->ucStream] + (R3_size_t)k * l->a2_uwStride[pa->ucStream] + pa->uwOffset);
                float wx = v[0] * W[0] + v[1] * W[4] + v[2] * W[8] + W[12], wy = v[0] * W[1] + v[1] * W[5] + v[2] * W[9] + W[13],
                      wz = v[0] * W[2] + v[1] * W[6] + v[2] * W[10] + W[14];
                bNear = (wx - fWX) * (wx - fWX) + (wy - fWY) * (wy - fWY) + (wz - fWZ) * (wz - fWZ) < fWR * fWR;
            }
        }
        if (bNear) {
            const ubiU32 *rs = d->a256_ulRenderState, *t0 = d->a8_32_ulTSS[0], *t1 = d->a8_32_ulTSS[1];
            printf("[probe] monde image %u prim=%u nb=%u prem=%u fvf=%x tex=%p tex1=%p W.t=(%.3f %.3f %.3f) zen=%u zw=%u zf=%u zbias=%u "
                   "blend=%u/%u/%u at=%u/%u cull=%u etage0=%u/%u/%u tci=%x etage1=%u tci1=%x light=%u\n",
                   (unsigned)d->ulFrame + 1, (unsigned)st->ePrimitive, (unsigned)st->ulVertexCount, (unsigned)st->ulFirstVertex,
                   (unsigned)d->ulVertexShader, d->a8_p_vTexture[0], d->a8_p_vTexture[1], W[12], W[13], W[14],
                   (unsigned)rs[7], (unsigned)rs[14], (unsigned)rs[23], (unsigned)rs[47], (unsigned)rs[27],
                   (unsigned)rs[19], (unsigned)rs[20], (unsigned)rs[15], (unsigned)rs[24], (unsigned)rs[22],
                   (unsigned)t0[1], (unsigned)t0[2], (unsigned)t0[3], (unsigned)t0[11], (unsigned)t1[1], (unsigned)t1[11],
                   (unsigned)rs[137]);
            {
                const float *P = d->a512_16_fTransform[3];
                float n = -P[14] / P[10], f = P[14] / (1.0f - P[10]);
                printf("[probe]   proj P10=%g P14=%g P11=%g P15=%g proche=%g loin=%g\n", P[10], P[14], P[11], P[15], n, f);
            }
            fflush(stdout);
        }
    }
    {
        /* R3_PROBE_PIXEL=x,y : triangles de l'image capturée qui couvrent ce point (profondeur z/w au point)
         * EN: R3_PROBE_PIXEL=x,y: triangles of the captured frame that cover this point (z/w depth at the point) */
        static int bPInit, bPOn;
        static float fPX, fPY;
        if (!bPInit) {
            const char *s = R3D_ENV("R3_PROBE_PIXEL");
            bPInit = 1;
            bPOn = s != NULL && sscanf(s, "%f,%f", &fPX, &fPY) == 2;
        }
        if (bPOn && r3d_bCaptureFrame(d->ulFrame + 1) && l != NULL && !l->bPreTransformed
            && l->a_stAttrib[R3REN_ATTR_POSITION].eType != R3REN_TYPE_NONE
            && st->a2_pvStream[l->a_stAttrib[R3REN_ATTR_POSITION].ucStream] != NULL
            && (st->ePrimitive == 4 || st->ePrimitive == 5)) {
            const R3REN_Attrib *pa = &l->a_stAttrib[R3REN_ATTR_POSITION];
            ubiU32 nIdx = st->p_uwIndices ? st->ulIndexCount : st->ulVertexCount, nTri = st->ePrimitive == 4 ? nIdx / 3 : (nIdx >= 3 ? nIdx - 2 : 0);
            for (ubiU32 t = 0; t < nTri; t++) {
                ubiU32 a3[3];
                float sx[3], sy[3], sz[3], sw[3];
                int ok = 1;
                for (int k = 0; k < 3; k++) {
                    ubiU32 j = st->ePrimitive == 4 ? 3 * t + (ubiU32)k : t + (ubiU32)k;
                    a3[k] = st->p_uwIndices ? st->p_uwIndices[j] : st->ulFirstVertex + j;
                }
                if (st->ePrimitive == 5 && (t & 1)) { ubiU32 x = a3[0]; a3[0] = a3[1]; a3[1] = x; }
                for (int k = 0; k < 3 && ok; k++) {
                    const float *v = (const float *)((const ubiU8 *)st->a2_pvStream[pa->ucStream] + (R3_size_t)a3[k] * l->a2_uwStride[pa->ucStream] + pa->uwOffset);
                    float w4[4], v4[4], c[4];
                    for (int q = 0; q < 4; q++)
                        w4[q] = v[0] * W[q] + v[1] * W[4 + q] + v[2] * W[8 + q] + W[12 + q];
                    for (int q = 0; q < 4; q++)
                        v4[q] = w4[0] * V[q] + w4[1] * V[4 + q] + w4[2] * V[8 + q] + w4[3] * V[12 + q];
                    for (int q = 0; q < 4; q++)
                        c[q] = v4[0] * P[q] + v4[1] * P[4 + q] + v4[2] * P[8 + q] + v4[3] * P[12 + q];
                    if (c[3] <= 1e-6f) { ok = 0; break; }
                    sx[k] = (float)d->stViewport.ulX + (c[0] / c[3] + 1.0f) * 0.5f * (float)d->stViewport.ulWidth;
                    sy[k] = (float)d->stViewport.ulY + (1.0f - c[1] / c[3]) * 0.5f * (float)d->stViewport.ulHeight;
                    sz[k] = c[2] / c[3];
                    sw[k] = c[3];
                }
                if (!ok)
                    continue;
                {
                    float d0 = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
                    float b1, b2, b0, z;
                    if (d0 == 0.0f) continue;
                    b1 = ((fPX - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (fPY - sy[0])) / d0;
                    b2 = ((sx[1] - sx[0]) * (fPY - sy[0]) - (fPX - sx[0]) * (sy[1] - sy[0])) / d0;
                    b0 = 1.0f - b1 - b2;
                    if (b0 < 0.0f || b1 < 0.0f || b2 < 0.0f) continue;
                    z = b0 * sz[0] + b1 * sz[1] + b2 * sz[2];
                    printf("[probe] pixel image %u prim=%u tri=%u idx=(%u %u %u) z=%.9f w=(%.3f %.3f %.3f) tex=%p tex1=%p zf=%u zw=%u blend=%u/%u/%u at=%u cull=%u W.t=(%.2f %.2f %.2f) aire=%.1f\n",
                           (unsigned)d->ulFrame + 1, (unsigned)st->ePrimitive, (unsigned)t, (unsigned)a3[0], (unsigned)a3[1], (unsigned)a3[2], z,
                           sw[0], sw[1], sw[2], d->a8_p_vTexture[0], d->a8_p_vTexture[1], (unsigned)d->a256_ulRenderState[23],
                           (unsigned)d->a256_ulRenderState[14], (unsigned)d->a256_ulRenderState[27], (unsigned)d->a256_ulRenderState[19],
                           (unsigned)d->a256_ulRenderState[20], (unsigned)d->a256_ulRenderState[15], (unsigned)d->a256_ulRenderState[22],
                           W[12], W[13], W[14], d0);
                    fflush(stdout);
                }
            }
        }
    }
    if (R3D_ENV("R3_PROBE_ALPHA") != NULL && r3d_bCaptureFrame(d->ulFrame + 1) && d->a8_p_vTexture[0] != NULL
        && ((r3d_tdstTexture *)d->a8_p_vTexture[0])->eFormat == 21 && d->a256_ulRenderState[27] == 0
        && d->a256_ulRenderState[15] == 0 && d->a8_32_ulTSS[0][1] != 1) {
        /* texture à alpha dessinée sans mélange ni test alpha (carrés opaques possibles)
         * EN: texture with alpha drawn without blending or alpha test (opaque squares possible) */
        printf("[probe] alpha image %u prim=%u nb=%u fvf=%x pretr=%u tex=%p W.t=(%.2f %.2f %.2f) op=%u/%u/%u aop=%u/%u/%u\n",
               (unsigned)d->ulFrame + 1, (unsigned)st->ePrimitive, (unsigned)st->ulVertexCount, (unsigned)d->ulVertexShader,
               l ? (unsigned)l->bPreTransformed : 9u, d->a8_p_vTexture[0], W[12], W[13], W[14], (unsigned)d->a8_32_ulTSS[0][1],
               (unsigned)d->a8_32_ulTSS[0][2], (unsigned)d->a8_32_ulTSS[0][3], (unsigned)d->a8_32_ulTSS[0][4],
               (unsigned)d->a8_32_ulTSS[0][5], (unsigned)d->a8_32_ulTSS[0][6]);
        fflush(stdout);
    }
    if (!bOn || !r3d_bCaptureFrame(d->ulFrame + 1) || l == NULL)
        return;
    a = &l->a_stAttrib[R3REN_ATTR_POSITION];
    if (a->eType == R3REN_TYPE_NONE || st->a2_pvStream[a->ucStream] == NULL)
        return;
    for (i = st->ulFirstVertex; i < st->ulFirstVertex + st->ulVertexCount; i++) {
        const float *v = (const float *)((const ubiU8 *)st->a2_pvStream[a->ucStream] + (R3_size_t)i * l->a2_uwStride[a->ucStream] + a->uwOffset);
        float sx, sy, dd;
        if (l->bPreTransformed) {
            sx = v[0];
            sy = v[1];
        } else {
            float w4[4], v4[4], c[4];
            for (int k = 0; k < 4; k++)
                w4[k] = v[0] * W[k] + v[1] * W[4 + k] + v[2] * W[8 + k] + W[12 + k];
            for (int k = 0; k < 4; k++)
                v4[k] = w4[0] * V[k] + w4[1] * V[4 + k] + w4[2] * V[8 + k] + w4[3] * V[12 + k];
            for (int k = 0; k < 4; k++)
                c[k] = v4[0] * P[k] + v4[1] * P[4 + k] + v4[2] * P[8 + k] + v4[3] * P[12 + k];
            if (c[3] <= 1e-6f)
                continue;
            sx = (float)d->stViewport.ulX + (c[0] / c[3] + 1.0f) * 0.5f * (float)d->stViewport.ulWidth;
            sy = (float)d->stViewport.ulY + (1.0f - c[1] / c[3]) * 0.5f * (float)d->stViewport.ulHeight;
        }
        dd = (sx - fX) * (sx - fX) + (sy - fY) * (sy - fY);
        if (dd < fBest) {
            fBest = dd;
            n = i;
        }
    }
    if (fBest <= fR * fR) {
        const float *v = (const float *)((const ubiU8 *)st->a2_pvStream[a->ucStream] + (R3_size_t)n * l->a2_uwStride[a->ucStream] + a->uwOffset);
        printf("[probe] image %u dessin prim=%u n=%u fvf/vs=%x pretr=%u tex=%p so=%p W.t=(%.2f %.2f %.2f) v=(%.2f %.2f %.2f) "
               "zen=%u zw=%u blend=%u/%u/%u dist=%.1f\n",
               (unsigned)d->ulFrame + 1, (unsigned)st->ePrimitive, (unsigned)st->ulVertexCount, (unsigned)d->ulVertexShader,
               (unsigned)l->bPreTransformed, d->a8_p_vTexture[0], R3OBJ_g_pvCurrentSO, W[12], W[13], W[14], v[0], v[1], v[2],
               (unsigned)d->a256_ulRenderState[7], (unsigned)d->a256_ulRenderState[14], (unsigned)d->a256_ulRenderState[27],
               (unsigned)d->a256_ulRenderState[19], (unsigned)d->a256_ulRenderState[20], sqrtf(fBest));
        {
            /* éclairage, matériau, lumières, étages, couleur du sommet le plus proche
             * EN: lighting, material, lights, stages, color of the nearest vertex */
            const ubiU32 *rs = d->a256_ulRenderState, *t0 = d->a8_32_ulTSS[0], *t1 = d->a8_32_ulTSS[1];
            const float *m = (const float *)d->a68_ucMaterial;
            const R3REN_Attrib *c = &l->a_stAttrib[R3REN_ATTR_DIFFUSE];
            ubiU32 ulCol = 0xFFFFFFFFu;
            r3d_tdstTexture *t0x = d->a8_p_vTexture[0], *t1x = d->a8_p_vTexture[1];
            if (c->eType == R3REN_TYPE_COLOR && st->a2_pvStream[c->ucStream] != NULL)
                memcpy(&ulCol, (const ubiU8 *)st->a2_pvStream[c->ucStream] + (R3_size_t)n * l->a2_uwStride[c->ucStream] + c->uwOffset, 4);
            printf("[probe]   light=%u colvtx=%u src d/a/e=%u/%u/%u amb=%08x fog=%u/%08x zf=%u at=%u/%u/%u coul=%08x "
                   "matD=(%.2f %.2f %.2f %.2f) matA=(%.2f %.2f %.2f) matE=(%.2f %.2f %.2f)\n",
                   (unsigned)rs[137], (unsigned)rs[141], (unsigned)rs[145], (unsigned)rs[147], (unsigned)rs[148],
                   (unsigned)rs[139], (unsigned)rs[28], (unsigned)rs[34], (unsigned)rs[23], (unsigned)rs[15],
                   (unsigned)rs[25], (unsigned)rs[24], (unsigned)ulCol, m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[12],
                   m[13], m[14]);
            printf("[probe]   etage0 op=%u/%u/%u a=%u/%u/%u tci=%x fmt=%u | etage1 op=%u/%u/%u a=%u tci=%x fmt=%u tex1=%p\n",
                   (unsigned)t0[1], (unsigned)t0[2], (unsigned)t0[3], (unsigned)t0[4], (unsigned)t0[5], (unsigned)t0[6],
                   (unsigned)t0[11], t0x ? (unsigned)t0x->eFormat : 0u, (unsigned)t1[1], (unsigned)t1[2], (unsigned)t1[3],
                   (unsigned)t1[4], (unsigned)t1[11], t1x ? (unsigned)t1x->eFormat : 0u, (void *)t1x);
            for (int k = 0; k < R3D_C_lMaxLights; k++) {
                const float *L = (const float *)d->a32_104_ucLight[k];
                if (!d->a32_bLightOn[k])
                    continue;
                printf("[probe]   lumiere %d type=%u diff=(%.2f %.2f %.2f) amb=(%.2f %.2f %.2f) pos=(%.1f %.1f %.1f) "
                       "dir=(%.2f %.2f %.2f) portee=%.1f att=(%.3f %.3f %.3f)\n",
                       k, *(const ubiU32 *)L, L[1], L[2], L[3], L[9], L[10], L[11], L[13], L[14], L[15], L[16], L[17], L[18],
                       L[19], L[21], L[22], L[23]);
            }
        }
        fflush(stdout);
    }
}

/* Mise au point (R3_TRACE_2D=N) : dessins aux sommets transformés (2D) de l'image N, quatre premiers sommets ; sert
 * à comparer deux plateformes au niveau de la colle, commune aux dorsals de rendu
 * EN: Debugging (R3_TRACE_2D=N): draws with transformed (2D) vertices of frame N, first four vertices; used to
 * compare two platforms at the level of the glue, common to the render backends */
static ubiU32 r3d_ulScreenFilterFrames;       /* images depuis l'allumage du filtre d'écran (R3D_vXboxEffect)
                                               * EN: frames since the screen filter was turned on (R3D_vXboxEffect) */
static void r3d_vTrace2D(r3d_tdstDevice *d, const R3REN_Draw *st)
{
    static long lFrame = -2;
    const R3REN_VertexLayout *l = st->p_stLayout;
    const R3REN_Attrib *pa, *pt, *pc;
    r3d_tdstTexture *t = d->a8_p_vTexture[0];
    if (lFrame == -2)
        lFrame = R3D_ENV("R3_TRACE_2D") ? atol(R3D_ENV("R3_TRACE_2D")) : -1;
    /* R3_XBOX_SCREENFX_TRACE : aussi la 2D de la 30e image d'un filtre d'écran de la Xbox
     * EN: R3_XBOX_SCREENFX_TRACE: also the 2D of the 30th frame of an Xbox screen filter */
    if (!(r3d_ulScreenFilterFrames == 30 && R3D_ENV("R3_XBOX_SCREENFX_TRACE")) &&
        (lFrame < 0 || d->ulFrame + 1 != (ubiU32)lFrame))
        return;
    if (l == NULL || !l->bPreTransformed)
        return;
    printf("[2d] texture %s, facteur %08x, couleur 2D %d\n", t && t->szName ? t->szName : "-",
           (unsigned)d->a256_ulRenderState[60], r3d_bInFix2D);
    pa = &l->a_stAttrib[R3REN_ATTR_POSITION];
    pt = &l->a_stAttrib[R3REN_ATTR_TEXCOORD0];
    pc = &l->a_stAttrib[R3REN_ATTR_DIFFUSE];
    printf("[2d] filtres=%u/%u/%u z=%u/%u/%u at=%u/%u/%u blend=%u/%u/%u cull=%u\n", (unsigned)d->a8_32_ulTSS[0][16],
           (unsigned)d->a8_32_ulTSS[0][17], (unsigned)d->a8_32_ulTSS[0][18], (unsigned)d->a256_ulRenderState[7],
           (unsigned)d->a256_ulRenderState[14], (unsigned)d->a256_ulRenderState[23], (unsigned)d->a256_ulRenderState[15],
           (unsigned)d->a256_ulRenderState[25], (unsigned)d->a256_ulRenderState[24], (unsigned)d->a256_ulRenderState[27],
           (unsigned)d->a256_ulRenderState[19], (unsigned)d->a256_ulRenderState[20], (unsigned)d->a256_ulRenderState[22]);
    printf("[2d] prim=%u n=%u sommets=%u+%u idx=%u tex=%ux%u fmt=%u niveaux=%u\n", (unsigned)st->ePrimitive, (unsigned)st->ulPrimitiveCount,
           (unsigned)st->ulFirstVertex, (unsigned)st->ulVertexCount, (unsigned)st->ulIndexCount,
           t && t->a_p_stLevel[0] ? (unsigned)t->a_p_stLevel[0]->ulWidth : 0u,
           t && t->a_p_stLevel[0] ? (unsigned)t->a_p_stLevel[0]->ulHeight : 0u, t ? (unsigned)t->eFormat : 0u, t ? (unsigned)t->ulLevels : 0u);
    for (ubiU32 k = 0; k < st->ulVertexCount && k < 4; k++) {
        ubiU32 v = st->p_uwIndices ? st->p_uwIndices[k] : st->ulFirstVertex + k;
        const ubiU8 *b0 = (const ubiU8 *)st->a2_pvStream[pa->ucStream] + (R3_size_t)v * l->a2_uwStride[pa->ucStream];
        float x[4] = {0}, u[2] = {0};
        ubiU32 c = 0;
        memcpy(x, b0 + pa->uwOffset, sizeof x);
        if (pt->eType != R3REN_TYPE_NONE)
            memcpy(u, (const ubiU8 *)st->a2_pvStream[pt->ucStream] + (R3_size_t)v * l->a2_uwStride[pt->ucStream] + pt->uwOffset, sizeof u);
        if (pc->eType == R3REN_TYPE_COLOR)
            memcpy(&c, (const ubiU8 *)st->a2_pvStream[pc->ucStream] + (R3_size_t)v * l->a2_uwStride[pc->ucStream] + pc->uwOffset, 4);
        printf("[2d]   v%u (%.1f %.1f %.3f %.3f) uv (%.4f %.4f) c %08x\n", (unsigned)v, x[0], x[1], x[2], x[3], u[0], u[1], (unsigned)c);
    }
}

/* Envoi d'un dessin : flux, disposition, état | EN: Submitting a draw: streams, layout, state */
/* ---- Glow de la Xbox (XboxGlow, port/glue/r3_xbox_grading.c ; passes : port/render/common/r3_fx.c) ----
 * EN: ---- Xbox glow (XboxGlow, port/glue/r3_xbox_grading.c; passes: port/render/common/r3_fx.c) ---- */
int R3XG_bGlowParams(float *p_xA, float *p_xB, ubiU32 *p_ulGen);
int R3XG_bIsGlowTexture(const char *szName);
ubiU8 fn_bIsEngineInPause(void);           /* src/ai_engine/engine.c */

static ubiU32 r3d_ulGlowDraws, r3d_ulTagged, r3d_ulDrawsNamed;
/* Nom de la texture du jeu d'une texture Direct3D (src/gli/gli_tex.c, sous R3_NATIVE)
 * EN: Game texture name of a Direct3D texture (src/gli/gli_tex.c, under R3_NATIVE) */
void R3D_vTagTexture(void *p_vTexture, const char *szName)
{
    r3d_tdstTexture *t = p_vTexture;
    if (t == NULL || szName == NULL)
        return;
    free(t->szName);
    r3d_ulTagged++;
    t->szName = malloc(strlen(szName) + 1);
    if (t->szName != NULL)
        strcpy(t->szName, szName);
    t->ulGlowGen = 0;
}

/* Le dessin qui vient d'être fait sur le tampon arrière a-t-il une texture qui brille ? Alors il est redessiné dans
 * le tampon du glow, additif (srcA, 1), profondeur testée sans écriture, sans brouillard (sources de la Xbox).
 * EN: Does the draw just made on the back buffer have a glowing texture? Then it is redrawn into the glow buffer,
 * additive (srcA, 1), depth tested without writing, without fog (Xbox sources). */
static int r3d_bInMirror;                    /* secteur vu dans un miroir dessiné dans l'image à part (r3_fx.c)
                                              * EN: sector seen in a mirror drawn into the separate image (r3_fx.c) */
static ubiU32 r3d_ulLastClearColor;           /* couleur du dernier effacement de l'image (début du reflet)
                                               * EN: color of the last clear of the frame (start of the reflection) */

/* Sources regroupées : chaque source est enregistrée (état, matrices, fenêtre, matériau, lumières, sommets et index
 * recopiés) et toutes sont dessinées ensemble avant la composition (r3d_vGlowFlush), dans une seule passe sur le
 * tampon du glow au lieu d'un aller-retour de cible par source (PS Vita : une scène GXM par changement de cible ;
 * Wood_10 : ~32 scènes par image au lieu de 5). La profondeur testée est alors celle de toute la scène 3D.
 * EN: Grouped sources: each source is recorded (state, matrices, viewport, material, lights, vertices and indices
 * copied) and all are drawn together before compositing (r3d_vGlowFlush), in a single pass on the glow buffer
 * instead of a target round trip per source (PS Vita: one GXM scene per target change; Wood_10: ~32 scenes per
 * frame instead of 5). The depth tested is then that of the whole 3D scene. */
typedef struct r3d_tdstGlowRec {
    R3REN_State stState;
    R3REN_Draw stDraw;                     /* pointeurs : décalages dans r3d_g_p_ucGlowData, corrigés au dessin
                                            * EN: pointers: offsets into r3d_g_p_ucGlowData, fixed up at draw time */
    R3REN_VertexLayout stLayout;
    float a7_16_fXform[7][16];             /* monde, vue, projection, textures 0 à 3
                                            * EN: world, view, projection, textures 0 to 3 */
    DX8_tdstViewport stViewport;
    ubiU8 a68_ucMaterial[68];
    ubiU8 a8_104_ucLight[R3REN_C_lMaxLights][104], a8_bLightOn[R3REN_C_lMaxLights];
    R3_size_t a2_ulStreamOff[2], ulIndexOff;
} r3d_tdstGlowRec;
static r3d_tdstGlowRec *r3d_g_a_stGlowRec;
static ubiU32 r3d_g_ulGlowRecs, r3d_g_ulGlowRecCap;
static ubiU8 *r3d_g_p_ucGlowData;
static R3_size_t r3d_g_ulGlowData, r3d_g_ulGlowDataCap;
static const ubiU32 r3d_a7_ulGlowXform[7] = {256, 2, 3, 16, 17, 18, 19};

static int r3d_iXform(ubiU32 e);
static void r3d_vSendLight(r3d_tdstDevice *d, ubiU32 i);
static R3_size_t r3d_ulGlowAppend(const void *p_vSrc, R3_size_t ulBytes)
{
    R3_size_t ulOff = (r3d_g_ulGlowData + 15) & ~(R3_size_t)15;
    if (ulOff + ulBytes > r3d_g_ulGlowDataCap) {
        R3_size_t ulCap = r3d_g_ulGlowDataCap ? r3d_g_ulGlowDataCap : 65536;
        ubiU8 *p;
        while (ulCap < ulOff + ulBytes)
            ulCap *= 2;
        if ((p = realloc(r3d_g_p_ucGlowData, ulCap)) == NULL)
            return (R3_size_t)-1;
        r3d_g_p_ucGlowData = p;
        r3d_g_ulGlowDataCap = ulCap;
    }
    memcpy(r3d_g_p_ucGlowData + ulOff, p_vSrc, ulBytes);
    r3d_g_ulGlowData = ulOff + ulBytes;
    return ulOff;
}

static void r3d_vGlowRecord(const r3d_tdstDevice *d, const R3REN_State *p_stState, const R3REN_Draw *p_stDraw)
{
    r3d_tdstGlowRec *r;
    if (r3d_g_ulGlowRecs == r3d_g_ulGlowRecCap) {
        ubiU32 ulCap = r3d_g_ulGlowRecCap ? 2 * r3d_g_ulGlowRecCap : 32;
        r3d_tdstGlowRec *p = realloc(r3d_g_a_stGlowRec, ulCap * sizeof *p);
        if (p == NULL)
            return;
        r3d_g_a_stGlowRec = p;
        r3d_g_ulGlowRecCap = ulCap;
    }
    r = &r3d_g_a_stGlowRec[r3d_g_ulGlowRecs];
    r->stState = *p_stState;
    r->stDraw = *p_stDraw;
    r->stLayout = *p_stDraw->p_stLayout;
    for (int i = 0; i < 7; i++)
        memcpy(r->a7_16_fXform[i], d->a512_16_fTransform[r3d_a7_ulGlowXform[i]], 64);
    r->stViewport = d->stViewport;
    memcpy(r->a68_ucMaterial, d->a68_ucMaterial, 68);
    for (int i = 0; i < R3REN_C_lMaxLights; i++) {
        memcpy(r->a8_104_ucLight[i], d->a32_104_ucLight[i], 104);
        r->a8_bLightOn[i] = d->a32_bLightOn[i];
    }
    /* sommets lus (ulFirstVertex à + ulVertexCount − 1) et index recopiés : les tampons du jeu changent dans l'image
     * EN: vertices read (ulFirstVertex to + ulVertexCount − 1) and indices copied: the game's buffers change within
     * the
     * frame */
    for (int i = 0; i < 2; i++) {
        R3_size_t ulStride = r->stLayout.a2_uwStride[i];
        r->a2_ulStreamOff[i] = (R3_size_t)-1;
        if (p_stDraw->a2_pvStream[i] == NULL || i >= r->stLayout.ucNbStreams)
            continue;
        r->a2_ulStreamOff[i] = r3d_ulGlowAppend((const ubiU8 *)p_stDraw->a2_pvStream[i] +
                                                (R3_size_t)p_stDraw->ulFirstVertex * ulStride,
                                                (R3_size_t)p_stDraw->ulVertexCount * ulStride);
        if (r->a2_ulStreamOff[i] == (R3_size_t)-1)
            return;
    }
    r->ulIndexOff = (R3_size_t)-1;
    if (p_stDraw->p_uwIndices != NULL &&
        (r->ulIndexOff = r3d_ulGlowAppend(p_stDraw->p_uwIndices, (R3_size_t)p_stDraw->ulIndexCount * 2)) == (R3_size_t)-1)
        return;
    r3d_g_ulGlowRecs++;
}

static void r3d_vGlowDiscard(void)
{
    r3d_g_ulGlowRecs = 0;
    r3d_g_ulGlowData = 0;
}

/* Dessine les sources enregistrées dans le tampon du glow, puis rend au jeu sa cible, ses matrices, sa fenêtre, son
 * matériau et ses lumières
 * EN: Draws the recorded sources into the glow buffer, then gives the game back its target, matrices, viewport,
 * material and lights */
static void r3d_vGlowFlush(r3d_tdstDevice *d)
{
    if (r3d_g_ulGlowRecs == 0)
        return;
    if (R3FX_bGlowBeginSource(d->ulWidth, d->ulHeight)) {
        for (ubiU32 n = 0; n < r3d_g_ulGlowRecs; n++) {
            r3d_tdstGlowRec *r = &r3d_g_a_stGlowRec[n];
            R3REN_Draw st = r->stDraw;
            for (int i = 0; i < 7; i++)
                if (r3d_iXform(r3d_a7_ulGlowXform[i]) >= 0)
                    R3REN_SetTransform((ubiU32)r3d_iXform(r3d_a7_ulGlowXform[i]), r->a7_16_fXform[i]);
            R3REN_SetViewport((const R3REN_Viewport *)&r->stViewport);
            R3REN_SetMaterial((const R3REN_Material *)r->a68_ucMaterial);
            for (ubiU32 i = 0; i < R3REN_C_lMaxLights; i++)
                R3REN_SetLight(i, r->a8_bLightOn[i] ? (const R3REN_Light *)r->a8_104_ucLight[i] : NULL);
            st.p_stLayout = &r->stLayout;
            for (int i = 0; i < 2; i++) {
                st.a2_ulBufferId[i] = st.a2_ulBufferVersion[i] = 0;
                st.a2_pvStream[i] = r->a2_ulStreamOff[i] == (R3_size_t)-1 ? NULL
                    : r3d_g_p_ucGlowData + r->a2_ulStreamOff[i] - (R3_size_t)st.ulFirstVertex * r->stLayout.a2_uwStride[i];
            }
            st.p_uwIndices = r->ulIndexOff == (R3_size_t)-1 ? NULL : (const uint16_t *)(r3d_g_p_ucGlowData + r->ulIndexOff);
            st.ulIndexBufferId = st.ulIndexBufferVersion = 0;
            R3REN_SetState(&r->stState);
            R3REN_Submit(&st);
        }
        R3REN_SetRenderTarget(0);
    }
    r3d_vGlowDiscard();
    for (int i = 0; i < 7; i++)
        if (r3d_iXform(r3d_a7_ulGlowXform[i]) >= 0)
            R3REN_SetTransform((ubiU32)r3d_iXform(r3d_a7_ulGlowXform[i]), d->a512_16_fTransform[r3d_a7_ulGlowXform[i]]);
    R3REN_SetViewport((const R3REN_Viewport *)&d->stViewport);
    R3REN_SetMaterial((const R3REN_Material *)d->a68_ucMaterial);
    for (ubiU32 i = 0; i < R3REN_C_lMaxLights; i++)
        r3d_vSendLight(d, i);
    r3d_bLastStateValid = 0;
}
static void r3d_vGlowSource(r3d_tdstDevice *d, const R3REN_Draw *p_stDraw)
{
    r3d_tdstTexture *t = d->a8_p_vTexture[0];
    float xA, xB;
    ubiU32 ulGen;
    R3REN_State st;
    if (t != NULL && t->szName != NULL)
        r3d_ulDrawsNamed++;
    if (t == NULL || t->szName == NULL || !R3XG_bGlowParams(&xA, &xB, &ulGen))
        return;
    if (r3d_bInMirror || (d->p_stRenderTarget != NULL && d->p_stRenderTarget != d->p_stBackBuffer))
        return;
    if (t->ulGlowGen != ulGen) {
        t->bGlow = (ubiU8)R3XG_bIsGlowTexture(t->szName);
        t->ulGlowGen = ulGen;
    }
    if (!t->bGlow || (xA == 0.0f && xB == 0.0f))
        return;
    r3d_ulGlowDraws++;
    st = r3d_stLastState;
    st.bBlend = 1;
    st.eSrcBlend = 5;                      /* D3DBLEND_SRCALPHA */
    st.eDestBlend = 2;                     /* D3DBLEND_ONE */
    st.eBlendOp = 1;
    st.bZWrite = 0;
    st.bFog = 0;
    if (st.eZFunc == 2)                    /* D3DCMP_LESS : l'objet est déjà à cette profondeur → LESSEQUAL
                                            * EN: D3DCMP_LESS: the object is already at this depth → LESSEQUAL */
        st.eZFunc = 4;
    r3d_vGlowRecord(d, &st, p_stDraw);
}

/* ---- Reflets flous (XboxMirrorBlur ; accroches dans src/sct/sct_mirror.c, sous R3_NATIVE) ----
 * EN: ---- Blurred reflections (XboxMirrorBlur; hooks in src/sct/sct_mirror.c, under R3_NATIVE) ---- */
int R3XG_bMirrorBlur(void);
static ubiU32 r3d_ulMirrorCalls, r3d_ulMirrorDone;
void R3D_vMirrorBegin(void)
{
    r3d_tdstDevice *d = r3d_p_stDevice ? R3D_M_DEV(r3d_p_stDevice) : NULL;
    r3d_ulMirrorCalls++;
    if (d != NULL && R3D_ENV("R3_XBOX_MIRROR_TRACE") && (r3d_ulMirrorCalls & (r3d_ulMirrorCalls - 1)) == 0)
        fprintf(stderr, "[xbox_mirror] image %u : %u reflets, %u recopiés\n", (unsigned)d->ulFrame,
                (unsigned)r3d_ulMirrorCalls, (unsigned)r3d_ulMirrorDone);
    if (d == NULL || r3d_bInMirror || !R3XG_bMirrorBlur())
        return;
    if (d->p_stRenderTarget != NULL && d->p_stRenderTarget != d->p_stBackBuffer)
        return;
    if (!R3FX_bMirrorBegin(d->ulWidth, d->ulHeight, r3d_ulLastClearColor))
        return;
    r3d_bInMirror = 1;
    R3REN_SetViewport((const R3REN_Viewport *)&d->stViewport);
}
void R3D_vMirrorEnd(void)
{
    r3d_tdstDevice *d = r3d_p_stDevice ? R3D_M_DEV(r3d_p_stDevice) : NULL;
    if (d == NULL || !r3d_bInMirror)
        return;
    r3d_bInMirror = 0;
    r3d_ulMirrorDone++;
    R3FX_vMirrorEnd();
    r3d_bLastStateValid = 0;
    R3REN_SetRenderTarget(0);
    R3REN_SetViewport((const R3REN_Viewport *)&d->stViewport);
}

/* ---- Effets d'écran de la Xbox lancés par les scripts (XboxScreenFx ; accroche dans AGO_vAddParticleContd, types
 * sans effet sur Mac). 5013 : contours (Edge2) allumés si la taille et x de la position sont non nuls, sinon éteints
 * (filtre 0x2000 de la Xbox, aiguillage vers 0xa780e). Éteints aussi au changement de niveau. ----
 * EN: ---- Xbox screen effects triggered by scripts (XboxScreenFx; hook in AGO_vAddParticleContd, types with no
 * effect on Mac). 5013: outlines (Edge2) turned on if the size and x of the position are non-zero, otherwise
 * turned off (Xbox filter 0x2000, branch to 0xa780e). Also turned off on level change. ---- */
int R3XG_bScreenFx(void);
static ubiU8 r3d_ucScreenFilter;               /* R3REN_TOP_XBOX_… en cours, 0 : aucun
                                                * EN: R3REN_TOP_XBOX_… in progress, 0: none */
char *fn_p_szGetLevelName(void);
void R3D_vXboxEffect(ubiU32 ulType, const float *p_stPos, const float *p_stVec, float xSize)   /* vecteurs x, y, z
                                                                                                * EN: x, y, z vectors */
{
    (void)p_stVec;
    if (R3D_ENV("R3_XBOX_SCREENFX_TRACE"))
        fprintf(stderr, "[xbox_fx] effet %u : taille %g, position %g %g %g\n", (unsigned)ulType, xSize,
                p_stPos ? p_stPos[0] : 0.0f, p_stPos ? p_stPos[1] : 0.0f, p_stPos ? p_stPos[2] : 0.0f);
    if (!R3XG_bScreenFx())
        return;
    if (ulType == 5013)
        r3d_ucScreenFilter = (xSize != 0.0f && p_stPos != NULL && p_stPos[0] != 0.0f) ? R3REN_TOP_XBOX_EDGE2 : 0;
}

/* ---- Gouttes sur l'objectif (XboxLensDrops ; pluie comptée dans GLI_v_StopDrawingRain, sous R3_NATIVE) ----
 * EN: ---- Drops on the lens (XboxLensDrops; rain counted in GLI_v_StopDrawingRain, under R3_NATIVE) ---- */
int R3XG_bLensDrops(void);
static ubiU32 r3d_ulRainDrops;
void R3D_vRainDrawn(ubiU32 ulNbDrops) { r3d_ulRainDrops += ulNbDrops; }

/* Avant la présentation : glow (flou et ajout) et gouttes sur l'objectif, sur le tampon arrière, puis cible, fenêtre
 * et état du jeu remis
 * EN: Before presentation: glow (blur and add) and lens drops, on the back buffer, then the game's target, viewport
 * and state restored */
static void r3d_vGlowCompose(r3d_tdstDevice *d)
{
    float xA, xB;
    ubiU32 ulGen;
    r3d_tdstTexture *t;
    int bGlow = R3XG_bGlowParams(&xA, &xB, &ulGen), bDrops = R3XG_bLensDrops();
    ubiU32 ulRain = r3d_ulRainDrops;
    r3d_ulRainDrops = 0;
    if (!bGlow)
        r3d_vGlowDiscard();
    if (R3XG_bScreenFx()) {
        static char a64_cLevel[64];
        const char *szLevel = fn_p_szGetLevelName();
        if (szLevel != NULL && strcmp(szLevel, a64_cLevel) != 0) {   /* changement de niveau : filtres éteints
                                                                      * EN: level change: filters turned off */
            snprintf(a64_cLevel, sizeof a64_cLevel, "%s", szLevel);
            r3d_ucScreenFilter = 0;
        }
        if (R3D_ENV("R3_XBOX_SCREENFX_FORCE"))  /* mise au point : 200 contours, 201 gris, 202 noir et blanc, 203 négatif
                                                 * EN: debugging: 200 outlines, 201 grayscale, 202 black and white,
                                                 * 203 negative */
            r3d_ucScreenFilter = (ubiU8)atoi(R3D_ENV("R3_XBOX_SCREENFX_FORCE"));
        r3d_ulScreenFilterFrames = r3d_ucScreenFilter != 0 ? r3d_ulScreenFilterFrames + 1 : 0;
        if (r3d_ucScreenFilter != 0) {
            R3FX_vScreenFilter(d->ulWidth, d->ulHeight, r3d_ucScreenFilter);
            if (!bGlow && !bDrops) {
                r3d_bLastStateValid = 0;
                t = d->p_stRenderTarget ? d->p_stRenderTarget->p_vContainer : NULL;
                R3REN_SetRenderTarget(t ? t->hRen : 0);
                R3REN_SetViewport((const R3REN_Viewport *)&d->stViewport);
            }
        }
    }
    if (R3D_ENV("R3_XBOX_DROPS_TRACE") && (d->ulFrame % 300) == 0)
        fprintf(stderr, "[xbox_drops] image %u : %u gouttes de pluie\n", (unsigned)d->ulFrame, (unsigned)ulRain);
    if (!bGlow && !bDrops)
        return;
    if (bDrops)
        R3FX_vDropsFrame(d->ulWidth, d->ulHeight, ulRain, fn_bIsEngineInPause() != 0);
    if (!bGlow) {
        r3d_bLastStateValid = 0;
        t = d->p_stRenderTarget ? d->p_stRenderTarget->p_vContainer : NULL;
        R3REN_SetRenderTarget(t ? t->hRen : 0);
        R3REN_SetViewport((const R3REN_Viewport *)&d->stViewport);
        return;
    }
    r3d_vGlowFlush(d);
    if (R3D_ENV("R3_XBOX_GLOW_TRACE") && (d->ulFrame % 300) == 0)
        fprintf(stderr, "[xbox_glow] image %u : %u textures nommées, %u dessins à texture nommée, %u dessins sources\n",
                (unsigned)d->ulFrame, (unsigned)r3d_ulTagged, (unsigned)r3d_ulDrawsNamed, (unsigned)r3d_ulGlowDraws);
    R3FX_vGlowCompose(xA, xB, fn_bIsEngineInPause() != 0);
    r3d_bLastStateValid = 0;
    t = d->p_stRenderTarget ? d->p_stRenderTarget->p_vContainer : NULL;
    R3REN_SetRenderTarget(t ? t->hRen : 0);
    R3REN_SetViewport((const R3REN_Viewport *)&d->stViewport);
}

/* XboxScreenFx : la version Xbox n'a pas le calque bleu additif plein écran de la libération des cages
 * (sfx\freeze_back.tga, absent de son fix.lvl) ; elle filtre l'image (contours, R3D_vXboxEffect). Le calque n'est
 * donc pas dessiné, si le dorsal sait faire les filtres (copie de l'image et opérations Xbox) ; sinon il reste,
 * comme à l'origine, pour ne pas perdre l'effet.
 * EN: XboxScreenFx: the Xbox version does not have the full-screen additive blue layer of cage freeing
 * (sfx\freeze_back.tga, absent from its fix.lvl); it filters the image (outlines, R3D_vXboxEffect). The layer
 * is therefore not drawn, if the backend can do the filters (image copy and Xbox operations); otherwise it
 * stays, as originally, so as not to lose the effect. */
static int r3d_bXboxSkipsDraw(const r3d_tdstDevice *d)
{
    static int iFilters = -1;
    const r3d_tdstTexture *t = d->a8_p_vTexture[0];
    if (t == NULL || t->szName == NULL || !R3XG_bScreenFx() || strcmp(t->szName, "sfx\\freeze_back.tga") != 0)
        return 0;
    if (iFilters < 0)
        iFilters = R3REN_Supports(R3REN_CAP_XBOXFILTERS) && R3REN_Supports(R3REN_CAP_COPYBACKBUFFER);
    return iFilters;
}

static void r3d_vSubmit(r3d_tdstDevice *d, ubiU32 ePrim, ubiU32 ulPrims, const void *p_vUP, ubiU32 ulStrideUP,
                        ubiU32 ulFirst, ubiU32 ulCount, const ubiU16 *p_uwIdx, ubiU32 ulIdxCount, r3d_tdstBuffer *p_stIB)
{
    R3REN_Draw st;
    if (p_vUP && ulStrideUP == 0 && !(d->ulVertexShader & 1u)) {
        /* pas nul : l'enveloppe Direct3D du Mac (IndirectX) prend la taille du format de sommets courant, ce dont
         * dépend le code de référence (gli_2d.c, quad de copie)
         * EN: zero stride: the Mac's Direct3D wrapper (IndirectX) takes the size of the current vertex format, which
         * the
         * reference code depends on (gli_2d.c, copy quad) */
        R3REN_VertexLayout stTmp;
        ulStrideUP = r3d_ulLayoutFromFVF(&stTmp, d->ulVertexShader, 0);
    }
    memset(&st, 0, sizeof st);
    st.ePrimitive = ePrim;
    st.ulPrimitiveCount = ulPrims;
    st.p_stLayout = r3d_p_stLayout(d, ulStrideUP);
    st.ulFirstVertex = ulFirst;
    st.ulVertexCount = ulCount;
    st.p_uwIndices = p_uwIdx;
    st.ulIndexCount = ulIdxCount;
    if (p_stIB) {
        st.ulIndexBufferId = p_stIB->ulId;
        st.ulIndexBufferVersion = p_stIB->ulVersion;
    }
    if (p_vUP)
        st.a2_pvStream[0] = p_vUP;
    else
        for (int i = 0; i < 2; i++) {
            r3d_tdstBuffer *b = d->a2_p_stStream[i];
            if (b == NULL)
                continue;
            st.a2_pvStream[i] = b->p_ucData + (p_uwIdx ? (R3_size_t)d->ulBaseVertex * d->a2_ulStreamStride[i] : 0);
            st.a2_ulBufferId[i] = b->ulId;
            st.a2_ulBufferVersion[i] = b->ulVersion;
        }
    if (st.a2_pvStream[0] == NULL)
        return;
    r3d_vProbe(d, &st);
    r3d_vTrace2D(d, &st);
    if (r3d_bXboxSkipsDraw(d))
        return;
    r3d_vDebugTakeView(d, st.p_stLayout);
    if (r3d_bStatsOn()) {
        const ubiU32 *rs = d->a256_ulRenderState, *t0 = d->a8_32_ulTSS[0], *t1 = d->a8_32_ulTSS[1];
        r3d_vStat("ds:etat", d->ulVertexShader, rs[137] | rs[28] << 1 | rs[27] << 2 | rs[15] << 3 | rs[141] << 4 | rs[145] << 8 |
                  rs[147] << 12 | rs[148] << 16 | rs[146] << 20, rs[139]);
        r3d_vStat("ds:etages", d->ulVertexShader, t0[1] | t0[2] << 8 | t0[3] << 16 | t1[1] << 24,
                  t0[4] | t0[5] << 8 | t0[6] << 16 | (d->a8_p_vTexture[0] != NULL) << 24 | (d->a8_p_vTexture[1] != NULL) << 25);
        r3d_vStat("ds:etage1", d->ulVertexShader, t1[1] | t1[2] << 8 | t1[3] << 16, t1[4] | t1[5] << 8 | t1[6] << 16 | t1[11] << 24);
        r3d_vStat("ds:fog", d->ulVertexShader, rs[28] | rs[35] << 4 | rs[140] << 8, rs[34]);
        r3d_vStat("ds:fogse", (ubiU32)(r3d_fBits(rs[36])), (ubiU32)(r3d_fBits(rs[37])), d->ulVertexShader);
        r3d_vStat("ds:mat", d->ulVertexShader, *(const ubiU32 *)&d->a68_ucMaterial[0], *(const ubiU32 *)&d->a68_ucMaterial[48]);
    }
    R3PROF_Begin(R3PROF_DESSINS);
    r3d_fDrawXScale = r3d_fXScaleOfDraw(d, &st);
    r3d_vFix2DBands(d, &st);
    r3d_vSendState(d);
    R3REN_Submit(&st);
    r3d_vGlowSource(d, &st);
    R3PROF_End(R3PROF_DESSINS);
}

void R3OBJ_vDump(ubiU32 ulFrame);
void R3OBJ_vEachFrame(void);
/* Mise au point (r3_objdiag.c) : point du monde → pixel, avec les dernières vue et projection reçues. Rend 0
 * derrière la caméra ou sans périphérique.
 * EN: Debugging (r3_objdiag.c): world point → pixel, with the last view and projection received. Returns 0 behind
 * the camera or without a device. */
static float r3d_a16_fDebugView[16], r3d_a16_fDebugProj[16];
static int r3d_bDebugViewTaken, r3d_bDebugViewValid;
static void r3d_vDebugTakeView(r3d_tdstDevice *d, const R3REN_VertexLayout *l)
{
    if (r3d_bDebugViewTaken || l == NULL || l->bPreTransformed)
        return;
    memcpy(r3d_a16_fDebugView, d->a512_16_fTransform[2], 64);   /* vue et projection du premier dessin 3D
                                                                 * EN: view and projection of the first 3D draw */
    memcpy(r3d_a16_fDebugProj, d->a512_16_fTransform[3], 64);
    r3d_bDebugViewTaken = r3d_bDebugViewValid = 1;
}
int R3D_bDebugProject(float x, float y, float z, float *p_fX, float *p_fY)
{
    r3d_tdstDevice *d = r3d_p_stDevice ? R3D_M_DEV(r3d_p_stDevice) : NULL;
    const float *V, *P;
    float v4[4], c[4];
    if (d == NULL || !r3d_bDebugViewValid)
        return 0;
    V = r3d_a16_fDebugView;
    P = r3d_a16_fDebugProj;
    for (int k = 0; k < 4; k++)
        v4[k] = x * V[k] + y * V[4 + k] + z * V[8 + k] + V[12 + k];
    for (int k = 0; k < 4; k++)
        c[k] = v4[0] * P[k] + v4[1] * P[4 + k] + v4[2] * P[8 + k] + v4[3] * P[12 + k];
    if (c[3] <= 1e-6f)
        return 0;
    *p_fX = (float)d->stViewport.ulX + (c[0] / c[3] + 1.0f) * 0.5f * (float)d->stViewport.ulWidth;
    *p_fY = (float)d->stViewport.ulY + (1.0f - c[1] / c[3]) * 0.5f * (float)d->stViewport.ulHeight;
    return 1;
}

/* Vrai si l'image ulFrame est à capturer (R3_RENDER_CAPTURE)
 * EN: True if frame ulFrame is to be captured (R3_RENDER_CAPTURE) */
static int r3d_bCaptureFrame(ubiU32 ulFrame)
{
    const char *szList = R3D_ENV("R3_RENDER_CAPTURE");
    ubiU32 n = 0;
    if (szList == NULL)
        return 0;
    for (const char *c = szList;; c++) {
        if (*c >= '0' && *c <= '9')
            n = n * 10 + (ubiU32)(*c - '0');
        else {
            if (n == ulFrame)
                return 1;
            n = 0;
            if (*c == 0)
                return 0;
        }
    }
}
/* Captures d'images (R3_RENDER_CAPTURE=n1,n2,… ; dossier R3_RENDER_CAPTURE_DIR) : PNG du tampon arrière
 * EN: Frame captures (R3_RENDER_CAPTURE=n1,n2,…; directory R3_RENDER_CAPTURE_DIR): PNG of the back buffer */
static void r3d_vCapture(r3d_tdstDevice *d)
{
    const char *szList = R3D_ENV("R3_RENDER_CAPTURE"), *szDir = R3D_ENV("R3_RENDER_CAPTURE_DIR");
    char szPath[1024];
    ubiU32 n = 0;
    int bWanted = 0;
    if (szList == NULL)
        return;
    for (const char *c = szList;; c++) {
        if (*c >= '0' && *c <= '9')
            n = n * 10 + (ubiU32)(*c - '0');
        else {
            if (n == d->ulFrame)
                bWanted = 1;
            n = 0;
            if (*c == 0)
                break;
        }
    }
    if (!bWanted)
        return;
    R3OBJ_vDump(d->ulFrame);   /* liste des persos (R3_OBJ_DUMP=1, port/glue/r3_objdiag.c)
                                * EN: list of characters (R3_OBJ_DUMP=1, port/glue/r3_objdiag.c) */
    {
        ubiU8 *p_ucPixels = malloc((R3_size_t)d->ulWidth * d->ulHeight * 4);
        if (p_ucPixels && R3REN_ReadBackbuffer(p_ucPixels, d->ulWidth * 4, d->ulWidth, d->ulHeight)) {
            snprintf(szPath, sizeof szPath, "%s/image_%05u.png", szDir ? szDir : ".", (unsigned)d->ulFrame);
            if (R3REN_WritePNG(szPath, p_ucPixels, d->ulWidth, d->ulHeight, d->ulWidth * 4))
                fprintf(stderr, "[d3d] image %u capturée : %s\n", (unsigned)d->ulFrame, szPath);
        }
        free(p_ucPixels);
    }
}

/* D3DTS_… → transformation de la couche de rendu (-1 : non transmise)
 * EN: D3DTS_… → render layer transform (-1: not passed on) */
static int r3d_iXform(ubiU32 e)
{
    if (e == 256) return R3REN_XF_WORLD;
    if (e == 2) return R3REN_XF_VIEW;
    if (e == 3) return R3REN_XF_PROJECTION;
    if (e >= 16 && e < 16 + R3REN_C_lMaxStages) return R3REN_XF_TEXTURE0 + (int)(e - 16);
    return -1;
}

static void r3d_vSendLight(r3d_tdstDevice *d, ubiU32 i)
{
    if (i >= R3REN_C_lMaxLights)
        return;
    R3REN_SetLight(i, d->a32_bLightOn[i] ? (const R3REN_Light *)d->a32_104_ucLight[i] : NULL);   /* = D3DLIGHT8 */
}

/* Limite d'images par seconde, appliquée à la fin de chaque image (Present). Réglage « MaxFPS » de
 * \Preferences\Rayman3Port.ini (section Rayman3), remplacé par la variable d'environnement R3_MAX_FPS ; 60 par
 * défaut, 0 : pas de limite (la synchronisation verticale du dorsal reste active, R3_VK_NOVSYNC pour l'ôter). Le
 * jeu d'origine tourne à 60 images par seconde au plus ; sur un écran à 120 Hz, sans limite, il en ferait 120.
 * EN: Frames-per-second limit, applied at the end of each frame (Present). "MaxFPS" setting of
 * \Preferences\Rayman3Port.ini (section Rayman3), overridden by the environment variable R3_MAX_FPS; 60 by
 * default, 0: no limit (the backend's vertical sync stays on, R3_VK_NOVSYNC to remove it). The original game
 * runs at 60 frames per second at most; on a 120 Hz screen, without a limit, it would do 120. */
uint32_t GetPrivateProfileIntA(const char *, const char *, int32_t, const char *);
static void r3d_vLimitFrameRate(void)
{
    static int32_t lMaxFps = -1;
    static uint64_t ullNext;
    uint64_t ullNow, ullPeriod;
    if (lMaxFps < 0) {
        const char *szEnv = getenv("R3_MAX_FPS");
        lMaxFps = szEnv ? atoi(szEnv) : (int32_t)GetPrivateProfileIntA("Rayman3", "MaxFPS", 60, "\\Preferences\\Rayman3Port.ini");
        if (lMaxFps < 0)
            lMaxFps = 0;
    }
    if (lMaxFps == 0)
        return;
    ullPeriod = 1000000u / (uint32_t)lMaxFps;
    ullNow = R3SYS_TimeMonotonicUs();
    if (ullNext == 0 || ullNow > ullNext + ullPeriod)   /* premier appel, ou image très en retard : on repart
                                                         * EN: first call, or frame very late: start over */
        ullNext = ullNow;
    /* attente passive jusqu'à 0,3 ms de l'échéance, puis fine : le fil du jeu se réveille à l'heure
     * (R3SYS_ThreadSetFramePacing, port/glue/r3_glue.c ; sans elle, ~2 ms de retard sous macOS)
     * EN: passive wait until 0.3 ms before the deadline, then fine-grained: the game thread wakes on time
     * (R3SYS_ThreadSetFramePacing, port/glue/r3_glue.c; without it, ~2 ms of delay on macOS) */
    while (ullNow + 300 < ullNext) {
        R3SYS_SleepUs((uint32_t)(ullNext - ullNow - 200));
        ullNow = R3SYS_TimeMonotonicUs();
    }
    while (ullNow < ullNext) {
        R3SYS_SleepMs(0);
        ullNow = R3SYS_TimeMonotonicUs();
    }
    ullNext += ullPeriod;
}

/* Synchronisation adaptative du jeu (GLI_DRV_vFlipDeviceWithSyncro, src/gli/gli_v8.c) : réglage « AdaptiveSync » de
 * Rayman3Port.ini, 0 par défaut (attente du jeu sautée, cadence tenue par MaxFPS et la synchronisation verticale) ;
 * 1 : comportement d'origine (une image sous 50 images/s bride le jeu à 36 images/s pendant 59 images).
 * EN: The game's adaptive sync (GLI_DRV_vFlipDeviceWithSyncro, src/gli/gli_v8.c): "AdaptiveSync" setting of
 * Rayman3Port.ini, 0 by default (the game's wait is skipped, pace held by MaxFPS and vertical sync); 1:
 * original behavior (one frame below 50 frames/s throttles the game to 36 frames/s for 59 frames). */
int R3_bAdaptiveSync(void)
{
    static int iOn = -1;
    if (iOn < 0)
        iOn = GetPrivateProfileIntA("Rayman3", "AdaptiveSync", 0, "\\Preferences\\Rayman3Port.ini") != 0;
    return iOn;
}

/* Compteur d'images dans le titre de la fenêtre (réglage « ShowFPS » de Rayman3Port.ini, 0 par défaut ; aussi
 * r3 --set ShowFPS=1) : images présentées par seconde et durée moyenne, mis à jour deux fois par seconde.
 * EN: Frame counter in the window title ("ShowFPS" setting of Rayman3Port.ini, 0 by default; also
 * r3 --set ShowFPS=1): frames presented per second and average duration, updated twice a second. */
void R3GLUE_vDumpControls(ubiU32 ulFrame);
static void r3d_vShowFrameRate(void)
{
    static int iOn = -1;
    static uint64_t ullStart;
    static uint32_t ulFrames;
    uint64_t ullNow;
    if (iOn < 0)
        iOn = GetPrivateProfileIntA("Rayman3", "ShowFPS", 0, "\\Preferences\\Rayman3Port.ini") != 0;
    if (!iOn)
        return;
    ullNow = R3SYS_TimeMonotonicUs();
    if (ullStart == 0) {
        ullStart = ullNow;
        return;
    }
    ulFrames++;
    if (ullNow - ullStart >= 500000u) {
        char sz[64];
        double dSec = (double)(ullNow - ullStart) / 1e6;
        snprintf(sz, sizeof sz, " — %.0f images/s (%.1f ms)", ulFrames / dSec, 1000.0 * dSec / ulFrames);
        R3HOST_WindowSetTitleSuffix(sz);
        ullStart = ullNow;
        ulFrames = 0;
    }
}

/* Mise au point (R3_FRAME_SPIKES=ms, 25 par défaut si la valeur est vide ou 1) : chaque image plus longue que le
 * seuil, sur la sortie d'erreur, avec sa répartition (jeu : de la fin de la présentation précédente au début de
 * celle-ci ; présentation : R3REN_Present ; attente : limiteur MaxFPS) et ce qui s'est passé pendant l'image
 * (pipelines créées et leur durée, textures envoyées).
 * EN: Debugging (R3_FRAME_SPIKES=ms, 25 by default if the value is empty or 1): each frame longer than the
 * threshold, on standard error, with its breakdown (game: from the end of the previous presentation to the
 * start of this one; presentation: R3REN_Present; wait: MaxFPS limiter) and what happened during the frame
 * (pipelines created and their duration, textures sent). */
static double r3d_dSpikeMs(void)
{
    static double dMs = -1.0;
    if (dMs < 0.0) {
        const char *s = R3D_ENV("R3_FRAME_SPIKES");
        dMs = s == NULL ? 0.0 : (atof(s) > 1.0 ? atof(s) : 25.0);
    }
    return dMs;
}

static DX8_HRESULT r3d_lPresent(IDirect3DDevice8 *p, const void *a, const void *b, void *c, const void *dd)
{
    r3d_tdstDevice *d = R3D_M_DEV(p);
    static uint64_t ullLastEnd;
    static R3REN_Stats stLast;
    uint64_t ullT0 = R3SYS_TimeMonotonicUs(), ullT1, ullT2;
    (void)a; (void)b; (void)c; (void)dd;
    R3D_M_STAT("Present");
    r3d_vGlowDiscard();                        /* sources non composées (image sans passe 2D) : oubliées
                                                * EN: sources not composited (frame without a 2D pass): forgotten */
    R3PROF_Begin(R3PROF_PRESENTATION);
    R3REN_Present();
    R3PROF_End(R3PROF_PRESENTATION);
    ullT1 = R3SYS_TimeMonotonicUs();
    R3PROF_Begin(R3PROF_LIMITEUR);
    r3d_vLimitFrameRate();
    R3PROF_End(R3PROF_LIMITEUR);
    ullT2 = R3SYS_TimeMonotonicUs();
    if (r3d_dSpikeMs() > 0.0) {
        R3REN_Stats st;
        R3REN_GetStats(&st);
        if (ullLastEnd != 0 && (double)(ullT2 - ullLastEnd) / 1000.0 >= r3d_dSpikeMs())
            fprintf(stderr, "[saccade] image %u : %.1f ms (jeu %.1f, présentation %.1f, attente %.1f) ; pipelines +%llu "
                    "(%.1f ms) ; textures +%llu (%llu Ko)\n", (unsigned)d->ulFrame, (double)(ullT2 - ullLastEnd) / 1000.0,
                    (double)(ullT0 - ullLastEnd) / 1000.0, (double)(ullT1 - ullT0) / 1000.0,
                    (double)(ullT2 - ullT1) / 1000.0, (unsigned long long)(st.ullPipelines - stLast.ullPipelines),
                    st.dPipelineMs - stLast.dPipelineMs,
                    (unsigned long long)(st.ullTextureUploads - stLast.ullTextureUploads),
                    (unsigned long long)((st.ullTextureBytes - stLast.ullTextureBytes) >> 10));
        stLast = st;
        ullLastEnd = ullT2;
    }
    r3d_vShowFrameRate();
    d->ulFrame++;
    R3OBJ_vEachFrame();        /* R3_OBJ_HIDE (port/glue/r3_objdiag.c) */
    R3TP_vEachFrame(d->ulFrame);   /* R3_TELEPORT, R3_DRIVERINFO (port/glue/r3_teleport.c) */
    R3TP_vDriverInfo(d->ulFrame);
    R3TP_vMirrors(d->ulFrame);
    R3GLUE_vDumpControls(d->ulFrame);   /* R3_DUMP_CONTROLS (port/glue/r3_glue.c) */
    r3d_vCapture(d);
    r3d_bDebugViewTaken = 0;
    if (d->ulFrame == 60 || d->ulFrame == 600 || d->ulFrame % 3000 == 0)
        r3d_vStatDump(d->ulFrame);
    R3PROF_FrameEnd();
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
    memset(s, 0, 8);                       /* D3DRASTER_STATUS : InVBlank, ScanLine
                                            * EN: D3DRASTER_STATUS: InVBlank, ScanLine */
    return D3D_OK;
}
static void r3d_vGamma(IDirect3DDevice8 *p, ubiU32 f, const void *r) { (void)p; (void)f; (void)r; }
static void r3d_vGetGamma(IDirect3DDevice8 *p, void *r) { (void)p; memset(r, 0, 3 * 256 * 2); }
static DX8_HRESULT r3d_lCreateTexture(IDirect3DDevice8 *p, ubiU32 w, ubiU32 h, ubiU32 l, ubiU32 u, ubiU32 f, ubiU32 pool,
                                      IDirect3DTexture8 **pp)
{
    R3D_M_STAT("CreateTexture"); r3d_vStat("createtex", f, u, pool | l << 8); r3d_vStat("texsize", w, h, 0);
    (void)p;
    *pp = &r3d_p_stNewTexture(w, h, l, u, f, pool)->stCom;
    return D3D_OK;
}
static DX8_HRESULT r3d_lCreateVB(IDirect3DDevice8 *p, ubiU32 n, ubiU32 u, ubiU32 fvf, ubiU32 pool, IDirect3DVertexBuffer8 **pp)
{
    R3D_M_STAT("CreateVB"); r3d_vStat("createvb", fvf, u, pool);
    (void)p;
    *pp = &r3d_p_stNewBuffer(0, n, u, fvf, pool)->u.stVB;
    return D3D_OK;
}
static DX8_HRESULT r3d_lCreateIB(IDirect3DDevice8 *p, ubiU32 n, ubiU32 u, ubiU32 f, ubiU32 pool, IDirect3DIndexBuffer8 **pp)
{
    R3D_M_STAT("CreateIB"); r3d_vStat("createib", f, u, pool);
    (void)p;
    *pp = &r3d_p_stNewBuffer(1, n, u, f, pool)->u.stIB;
    return D3D_OK;
}
static DX8_HRESULT r3d_lCreateDepth(IDirect3DDevice8 *p, ubiU32 w, ubiU32 h, ubiU32 f, ubiU32 ms, IDirect3DSurface8 **pp)
{
    R3D_M_STAT("CreateDepth"); r3d_vStat("createdepth", f, w, h);
    (void)p; (void)ms;
    *pp = &r3d_p_stNewSurface(w, h, f, NULL)->stCom;
    return D3D_OK;
}
static DX8_HRESULT r3d_lCreateImage(IDirect3DDevice8 *p, ubiU32 w, ubiU32 h, ubiU32 f, IDirect3DSurface8 **pp)
{
    R3D_M_STAT("CreateImage"); r3d_vStat("createimage", f, w, h);
    (void)p;
    *pp = &r3d_p_stNewSurface(w, h, f, NULL)->stCom;
    return D3D_OK;
}

/* CopyRects : copie entre surfaces de même format (rectangles source, points de destination ; NULL : toute la
 * surface à l'origine)
 * EN: CopyRects: copy between surfaces of the same format (source rectangles, destination points; NULL: the whole
 * surface at the origin) */
static DX8_HRESULT r3d_lCopyRects(IDirect3DDevice8 *p, IDirect3DSurface8 *p_stSrc, const void *p_vRects, ubiU32 n,
                                  IDirect3DSurface8 *p_stDst, const void *p_vPoints)
{
    R3D_M_STAT("CopyRects");
    r3d_tdstSurface *s = (r3d_tdstSurface *)p_stSrc, *d = (r3d_tdstSurface *)p_stDst;
    const ubiS32 *a_lRects = p_vRects, *a_lPoints = p_vPoints;
    ubiU32 ulBpp = r3d_ulBpp(s->eFormat);
    (void)p;
    if (s->eFormat != d->eFormat)
        return R3D_E_INVALIDCALL;
    if (a_lRects == NULL)
        n = 1;
    d->bDirty = 1;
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
                memcpy(r3d_p_ucSurfBits(d, 1) + (R3_size_t)(dy + y - y0) * d->ulPitch + (R3_size_t)dx * ulBpp,
                       r3d_p_ucSurfBits(s, 1) + (R3_size_t)y * s->ulPitch + (R3_size_t)x0 * ulBpp, (R3_size_t)w * ulBpp);
        }
    }
    return D3D_OK;
}
static DX8_HRESULT r3d_lUpdateTexture(IDirect3DDevice8 *p, void *s, void *d) {
    R3D_M_STAT("UpdateTexture"); (void)p; (void)s; (void)d; return D3D_OK; }
static DX8_HRESULT r3d_lGetFrontBuffer(IDirect3DDevice8 *p, IDirect3DSurface8 *p_stDst)
{
    r3d_tdstDevice *d = R3D_M_DEV(p);
    r3d_tdstSurface *s = (r3d_tdstSurface *)p_stDst;
    ubiU32 *a_ulPixels;
    R3D_M_STAT("GetFrontBuffer");
    a_ulPixels = malloc((R3_size_t)d->ulWidth * d->ulHeight * 4);
    if (a_ulPixels == NULL)
        return R3D_E_FAIL;
    if (R3REN_ReadBackbuffer(a_ulPixels, d->ulWidth * 4, d->ulWidth, d->ulHeight))
        for (ubiU32 y = 0; y < s->ulHeight && y < d->ulHeight; y++)
            for (ubiU32 x = 0; x < s->ulWidth && x < d->ulWidth; x++)
                r3d_vWritePixel(r3d_p_ucSurfBits(s, 0) + (R3_size_t)y * s->ulPitch + (R3_size_t)x * r3d_ulBpp(s->eFormat), s->eFormat,
                                a_ulPixels[(R3_size_t)y * d->ulWidth + x] | 0xFF000000u);
    s->bDirty = 1;
    free(a_ulPixels);
    return D3D_OK;
}
/* Affichage hors du jeu (lecteur de films, port/video/r3_video.h) : tampon arrière entier, puis état du jeu remis
 * (l'état du pipeline est renvoyé à chaque dessin ; restent la cible et la fenêtre de dessin)
 * EN: Display outside the game (movie player, port/video/r3_video.h): whole back buffer, then the game's state
 * restored (pipeline state is resent at each draw; the target and the viewport remain) */
void R3D_vBeginExternalDisplay(ubiU32 *p_ulWidth, ubiU32 *p_ulHeight)
{
    r3d_tdstDevice *d = r3d_p_stDevice ? R3D_M_DEV(r3d_p_stDevice) : NULL;
    R3REN_Viewport stFull = {0, 0, 0, 0, 0.0f, 1.0f};
    if (d == NULL) {
        *p_ulWidth = *p_ulHeight = 0;
        return;
    }
    stFull.ulWidth = *p_ulWidth = d->ulWidth;
    stFull.ulHeight = *p_ulHeight = d->ulHeight;
    r3d_bLastStateValid = 0;               /* le lecteur de films pose son propre état
                                            * EN: the movie player sets its own state */
    R3REN_SetRenderTarget(0);
    R3REN_SetViewport(&stFull);
}
void R3D_vEndExternalDisplay(void)
{
    r3d_tdstDevice *d = r3d_p_stDevice ? R3D_M_DEV(r3d_p_stDevice) : NULL;
    r3d_tdstTexture *t;
    if (d == NULL)
        return;
    t = d->p_stRenderTarget ? d->p_stRenderTarget->p_vContainer : NULL;
    R3REN_SetRenderTarget(t ? t->hRen : 0);
    R3REN_SetViewport((const R3REN_Viewport *)&d->stViewport);
}

static DX8_HRESULT r3d_lSetRenderTarget(IDirect3DDevice8 *p, IDirect3DSurface8 *rt, IDirect3DSurface8 *zs)
{
    r3d_tdstDevice *d = R3D_M_DEV(p);
    R3D_M_STAT("SetRenderTarget");
    r3d_vStat("rendertarget", rt == &d->p_stBackBuffer->stCom, zs == &d->p_stDepth->stCom, rt ? ((r3d_tdstSurface *)rt)->ulWidth : 0);
    if (rt) {
        r3d_tdstSurface *s = (r3d_tdstSurface *)rt;
        r3d_tdstTexture *t = s->p_vContainer;
        d->p_stRenderTarget = s;
        R3REN_SetRenderTarget(t ? t->hRen : 0);
        /* Direct3D 8 : la fenêtre d'affichage devient toute la nouvelle cible
         * EN: Direct3D 8: the viewport becomes the whole new target */
        d->stViewport.ulX = d->stViewport.ulY = 0;
        d->stViewport.ulWidth = s->ulWidth;
        d->stViewport.ulHeight = s->ulHeight;
        d->stViewport.fMinZ = 0.0f;
        d->stViewport.fMaxZ = 1.0f;
        R3REN_SetViewport((const R3REN_Viewport *)&d->stViewport);
    }
    d->p_stZStencil = (r3d_tdstSurface *)zs;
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
static DX8_HRESULT r3d_lBeginScene(IDirect3DDevice8 *p) {
    R3D_M_STAT("BeginScene"); (void)p; R3REN_BeginFrame(); return D3D_OK; }
static DX8_HRESULT r3d_lEndScene(IDirect3DDevice8 *p) {
    R3D_M_STAT("EndScene"); (void)p; return D3D_OK; }
static DX8_HRESULT r3d_lClear(IDirect3DDevice8 *p, ubiU32 n, const void *r, ubiU32 f, ubiU32 c, float z, ubiU32 s)
{
    r3d_tdstDevice *d = R3D_M_DEV(p);
    R3D_M_STAT("Clear");
    r3d_vStat("clear", f, n, c);
    if (R3D_ENV("R3_PROBE_MIRROR") != NULL && r3d_bCaptureFrame(d->ulFrame + 1))
        printf("[probe] effacement image %u drapeaux=%x couleur=%08x z=%g rects=%u vp=(%u %u %u %u)\n", (unsigned)d->ulFrame + 1,
               (unsigned)f, (unsigned)c, z, (unsigned)n, (unsigned)d->stViewport.ulX, (unsigned)d->stViewport.ulY,
               (unsigned)d->stViewport.ulWidth, (unsigned)d->stViewport.ulHeight);
    if ((f & 1) && !r3d_bInMirror)
        r3d_ulLastClearColor = c;
    if (r && n)
        R3REN_Clear(f, c, z, s, n, (const int32_t *)r);
    else {                                 /* sans rectangle : la fenêtre d'affichage
                                            * EN: without a rectangle: the viewport */
        int32_t a4_lRect[4] = {(int32_t)d->stViewport.ulX, (int32_t)d->stViewport.ulY,
                               (int32_t)(d->stViewport.ulX + d->stViewport.ulWidth),
                               (int32_t)(d->stViewport.ulY + d->stViewport.ulHeight)};
        R3REN_Clear(f, c, z, s, 1, a4_lRect);
    }
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetTransform(IDirect3DDevice8 *p, ubiU32 e, const void *m)
{
    int x = r3d_iXform(e);
    R3D_M_STAT("SetTransform");
    r3d_vStat("transform", e, 0, 0);
    if (e < 512)
        memcpy(R3D_M_DEV(p)->a512_16_fTransform[e], m, 64);
    if (x >= 0)
        R3REN_SetTransform((ubiU32)x, m);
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
    int x = r3d_iXform(e);
    R3D_M_STAT("MultiplyTransform");
    if (e >= 512)
        return R3D_E_INVALIDCALL;
    a = R3D_M_DEV(p)->a512_16_fTransform[e];
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            r[4 * i + j] = a[4 * i] * b[j] + a[4 * i + 1] * b[4 + j] + a[4 * i + 2] * b[8 + j] + a[4 * i + 3] * b[12 + j];
    memcpy(a, r, sizeof r);
    if (x >= 0)
        R3REN_SetTransform((ubiU32)x, a);
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetViewport(IDirect3DDevice8 *p, const void *v)
{
    R3D_M_STAT("SetViewport");
    memcpy(&R3D_M_DEV(p)->stViewport, v, sizeof(DX8_tdstViewport));
    R3REN_SetViewport((const R3REN_Viewport *)v);   /* même disposition que D3DVIEWPORT8
                                                     * EN: same layout as D3DVIEWPORT8 */
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetViewport(IDirect3DDevice8 *p, void *v) {
    R3D_M_STAT("GetViewport"); memcpy(v, &R3D_M_DEV(p)->stViewport, sizeof(DX8_tdstViewport)); return D3D_OK; }
static DX8_HRESULT r3d_lSetMaterial(IDirect3DDevice8 *p, const void *m)
{
    R3D_M_STAT("SetMaterial");
    memcpy(R3D_M_DEV(p)->a68_ucMaterial, m, 68);
    R3REN_SetMaterial((const R3REN_Material *)m);   /* même disposition que D3DMATERIAL8
                                                     * EN: same layout as D3DMATERIAL8 */
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetMaterial(IDirect3DDevice8 *p, void *m) { memcpy(m, R3D_M_DEV(p)->a68_ucMaterial, 68); return D3D_OK; }
static DX8_HRESULT r3d_lSetLight(IDirect3DDevice8 *p, ubiU32 i, const void *l)
{
    R3D_M_STAT("SetLight");
    r3d_vStat("light", i, *(const ubiU32 *)l, 0);
    if (i < R3D_C_lMaxLights) {
        memcpy(R3D_M_DEV(p)->a32_104_ucLight[i], l, 104);
        r3d_vSendLight(R3D_M_DEV(p), i);
    }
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
    R3D_M_STAT("LightEnable");
    r3d_vStat("lightenable", i, b != 0, 0);
    if (i < R3D_C_lMaxLights) {
        R3D_M_DEV(p)->a32_bLightOn[i] = b != 0;
        r3d_vSendLight(R3D_M_DEV(p), i);
    }
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetLightEnable(IDirect3DDevice8 *p, ubiU32 i, ubiS32 *b)
{
    *b = i < R3D_C_lMaxLights ? R3D_M_DEV(p)->a32_bLightOn[i] : 0;
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetClipPlane(IDirect3DDevice8 *p, ubiU32 i, const float *f) {
    R3D_M_STAT("SetClipPlane"); (void)p; (void)i; (void)f; return D3D_OK; }
static DX8_HRESULT r3d_lGetClipPlane(IDirect3DDevice8 *p, ubiU32 i, float *f) { (void)p; (void)i; memset(f, 0, 16); return D3D_OK; }
static DX8_HRESULT r3d_lSetRenderState(IDirect3DDevice8 *p, ubiU32 e, ubiU32 v)
{
    R3D_M_STAT("SetRenderState"); r3d_vStat("rs", e, (e == 24 || e == 34 || e == 36 || e == 37 || e == 60 || e == 139 || e == 57) ? 0 : v, (e == 24 || e == 34 || e == 60 || e == 139 || e == 57) ? v : 0);
    if (e < 256)
        R3D_M_DEV(p)->a256_ulRenderState[e] = v;
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetRenderState(IDirect3DDevice8 *p, ubiU32 e, ubiU32 *v)
{
    R3D_M_STAT("GetRenderState"); r3d_vStat("getrs", e, 0, 0);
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
    R3D_M_STAT("SetTexture"); r3d_vStat("settex", s, t != NULL, t ? ((r3d_tdstTexture *)t)->eFormat : 0);
    if (s < R3D_C_lMaxStages) {
        /* comme Direct3D 8 : l'étage tient une référence sur sa texture (le jeu peut relâcher une texture encore
         * posée, ex. GLI_DRV_vUnLoadTexturesInChannel ; elle reste valide jusqu'à ce qu'un autre SetTexture la
         * remplace)
         * EN: like Direct3D 8: the stage holds a reference on its texture (the game may release a texture still
         * bound,
         * e.g. GLI_DRV_vUnLoadTexturesInChannel; it stays valid until another SetTexture replaces it) */
        void *pOld = R3D_M_DEV(p)->a8_p_vTexture[s];
        if (t != NULL)
            r3d_ulTexAddRef((IDirect3DTexture8 *)t);
        R3D_M_DEV(p)->a8_p_vTexture[s] = t;
        if (pOld != NULL)
            r3d_ulTexRelease((IDirect3DTexture8 *)pOld);
    }
    return D3D_OK;
}
static DX8_HRESULT r3d_lGetTSS(IDirect3DDevice8 *p, ubiU32 s, ubiU32 e, ubiU32 *v)
{
    *v = (s < R3D_C_lMaxStages && e < 32) ? R3D_M_DEV(p)->a8_32_ulTSS[s][e] : 0;
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetTSS(IDirect3DDevice8 *p, ubiU32 s, ubiU32 e, ubiU32 v)
{
    R3D_M_STAT("SetTSS"); r3d_vStat("tss", s, e, v);
    if (s < R3D_C_lMaxStages && e < 32)
        R3D_M_DEV(p)->a8_32_ulTSS[s][e] = v;
    return D3D_OK;
}
static DX8_HRESULT r3d_lValidate(IDirect3DDevice8 *p, ubiU32 *n) { (void)p; *n = 1; return D3D_OK; }
static DX8_HRESULT r3d_lSetPalette(IDirect3DDevice8 *p, ubiU32 i, const void *e) {
    R3D_M_STAT("SetPaletteEntries"); (void)p; (void)i; (void)e; return D3D_OK; }
static DX8_HRESULT r3d_lGetPalette(IDirect3DDevice8 *p, ubiU32 i, void *e) { (void)p; (void)i; memset(e, 0, 1024); return D3D_OK; }
static DX8_HRESULT r3d_lSetCurPalette(IDirect3DDevice8 *p, ubiU32 i) {
    R3D_M_STAT("SetCurrentTexturePalette"); R3D_M_DEV(p)->ulPalette = i; return D3D_OK; }
static DX8_HRESULT r3d_lGetCurPalette(IDirect3DDevice8 *p, ubiU32 *i) { *i = R3D_M_DEV(p)->ulPalette; return D3D_OK; }

/* Nombre de sommets d'une primitive D3DPT_… | EN: Number of vertices of a D3DPT_… primitive */
static ubiU32 r3d_ulVertexCount(ubiU32 ePrim, ubiU32 n)
{
    switch (ePrim) {
    case 1: return n;                      /* points */
    case 2: return 2 * n;                  /* liste de segments | EN: line list */
    case 3: return n + 1;                  /* bande de segments | EN: line strip */
    case 4: return 3 * n;                  /* liste de triangles | EN: triangle list */
    default: return n + 2;                 /* bande, éventail | EN: strip, fan */
    }
}

static DX8_HRESULT r3d_lDrawPrimitive(IDirect3DDevice8 *p, ubiU32 e, ubiU32 ulStart, ubiU32 n)
{
    r3d_tdstDevice *d = R3D_M_DEV(p);
    R3D_M_STAT("DrawPrimitive");
    r3d_vStat("draw:DP", e, d->ulVertexShader, d->a2_ulStreamStride[0]);
    r3d_vSubmit(d, e, n, NULL, 0, ulStart, r3d_ulVertexCount(e, n), NULL, 0, NULL);
    return D3D_OK;
}
static DX8_HRESULT r3d_lDrawIndexedPrimitive(IDirect3DDevice8 *p, ubiU32 e, ubiU32 ulMin, ubiU32 ulNum, ubiU32 ulStart, ubiU32 n)
{
    r3d_tdstDevice *d = R3D_M_DEV(p);
    R3D_M_STAT("DrawIndexedPrimitive");
    r3d_vStat("draw:DIP", e, d->ulVertexShader, d->a2_ulStreamStride[0]);
    if (d->p_stIndices == NULL)
        return R3D_E_INVALIDCALL;
    r3d_vSubmit(d, e, n, NULL, 0, ulMin, ulNum, (const ubiU16 *)d->p_stIndices->p_ucData + ulStart, r3d_ulVertexCount(e, n),
                d->p_stIndices);
    return D3D_OK;
}
static DX8_HRESULT r3d_lDrawPrimitiveUP(IDirect3DDevice8 *p, ubiU32 e, ubiU32 n, const void *v, ubiU32 ulStride)
{
    R3D_M_STAT("DrawPrimitiveUP");
    r3d_vStat("draw:DPUP", e, R3D_M_DEV(p)->ulVertexShader, ulStride);
    r3d_vSubmit(R3D_M_DEV(p), e, n, v, ulStride, 0, r3d_ulVertexCount(e, n), NULL, 0, NULL);
    return D3D_OK;
}
static DX8_HRESULT r3d_lDrawIndexedPrimitiveUP(IDirect3DDevice8 *p, ubiU32 e, ubiU32 ulMin, ubiU32 ulNum, ubiU32 n,
                                               const void *pi, ubiU32 eIdx, const void *pv, ubiU32 ulStride)
{
    R3D_M_STAT("DrawIndexedPrimitiveUP");
    r3d_vStat("draw:DIPUP", e, R3D_M_DEV(p)->ulVertexShader, ulStride);
    if (eIdx != 101)                       /* D3DFMT_INDEX16 seulement | EN: D3DFMT_INDEX16 only */
        return R3D_E_INVALIDCALL;
    r3d_vSubmit(R3D_M_DEV(p), e, n, pv, ulStride, ulMin, ulNum, pi, r3d_ulVertexCount(e, n), NULL);
    return D3D_OK;
}
static DX8_HRESULT r3d_lCreateVS(IDirect3DDevice8 *p, const ubiU32 *a, const ubiU32 *b, ubiU32 *h, ubiU32 u)
{
    r3d_tdstDevice *d = R3D_M_DEV(p);
    (void)u;
    R3D_M_STAT("CreateVertexShader");
    for (int k = 0; k < 16; k++) {
        r3d_vStat("vsdecl", d->ulNextShader + 1, k, a[k]);
        if (a[k] == 0xFFFFFFFFu)
            break;
    }
    if (b != NULL)                         /* nuanceur programmable : non émulé
                                            * EN: programmable shader: not emulated */
        r3d_vStat("vsfunction", 0, 0, 0);
    /* poignées de nuanceurs : au-delà des FVF (bit 0 mis, comme Direct3D 8)
     * EN: shader handles: beyond FVFs (bit 0 set, like Direct3D 8) */
    *h = ((++d->ulNextShader) << 1) | 1u;
    r3d_vLayoutFromDeclaration(&d->a_stShaderLayout[d->ulNextShader % R3D_C_lMaxShaders], a);
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetVS(IDirect3DDevice8 *p, ubiU32 h) {
    R3D_M_STAT("SetVertexShader"); r3d_vStat("setvs", h, 0, 0); R3D_M_DEV(p)->ulVertexShader = h; return D3D_OK; }
static DX8_HRESULT r3d_lGetVS(IDirect3DDevice8 *p, ubiU32 *h) { *h = R3D_M_DEV(p)->ulVertexShader; return D3D_OK; }
static DX8_HRESULT r3d_lDeleteVS(IDirect3DDevice8 *p, ubiU32 h) {
    R3D_M_STAT("DeleteVertexShader"); (void)p; (void)h; return D3D_OK; }
static DX8_HRESULT r3d_lSetStreamSource(IDirect3DDevice8 *p, ubiU32 s, IDirect3DVertexBuffer8 *vb, ubiU32 ulStride)
{
    R3D_M_STAT("SetStreamSource");
    r3d_vStat("stream", s, ulStride, vb ? ((r3d_tdstBuffer *)vb)->ulFVFOrFormat : 0);
    if (s < 2) {
        R3D_M_DEV(p)->a2_p_stStream[s] = (r3d_tdstBuffer *)vb;
        R3D_M_DEV(p)->a2_ulStreamStride[s] = ulStride;
    }
    return D3D_OK;
}
static DX8_HRESULT r3d_lSetIndices(IDirect3DDevice8 *p, IDirect3DIndexBuffer8 *ib, ubiU32 ulBase)
{
    R3D_M_STAT("SetIndices"); r3d_vStat("indices", ulBase, ib ? ((r3d_tdstBuffer *)ib)->ulFVFOrFormat : 0, 0);
    R3D_M_DEV(p)->p_stIndices = (r3d_tdstBuffer *)ib;
    R3D_M_DEV(p)->ulBaseVertex = ulBase;
    return D3D_OK;
}

/* méthodes sans effet : relevées par leur nom | EN: methods with no effect: tallied by name */
static DX8_HRESULT r3d_lStub_ResourceManagerDiscardBytes(void) { R3D_M_STAT("ResourceManagerDiscardBytes"); return D3D_OK; }
static DX8_HRESULT r3d_lStub_GetCreationParameters(void) { R3D_M_STAT("GetCreationParameters"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_SetCursorProperties(void) { R3D_M_STAT("SetCursorProperties"); return D3D_OK; }
static DX8_HRESULT r3d_lStub_SetCursorPosition(void) { R3D_M_STAT("SetCursorPosition"); return D3D_OK; }
static DX8_HRESULT r3d_lStub_ShowCursor(void) { R3D_M_STAT("ShowCursor"); return D3D_OK; }
static DX8_HRESULT r3d_lStub_CreateAdditionalSwapChain(void) { R3D_M_STAT("CreateAdditionalSwapChain"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_Reset(void) { R3D_M_STAT("Reset"); return D3D_OK; }
static DX8_HRESULT r3d_lStub_CreateVolumeTexture(void) { R3D_M_STAT("CreateVolumeTexture"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_CreateCubeTexture(void) { R3D_M_STAT("CreateCubeTexture"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_CreateRenderTarget(void) { R3D_M_STAT("CreateRenderTarget"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_BeginStateBlock(void) { R3D_M_STAT("BeginStateBlock"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_EndStateBlock(void) { R3D_M_STAT("EndStateBlock"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_ApplyStateBlock(void) { R3D_M_STAT("ApplyStateBlock"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_CaptureStateBlock(void) { R3D_M_STAT("CaptureStateBlock"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_DeleteStateBlock(void) { R3D_M_STAT("DeleteStateBlock"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_CreateStateBlock(void) { R3D_M_STAT("CreateStateBlock"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_SetClipStatus(void) { R3D_M_STAT("SetClipStatus"); return D3D_OK; }
static DX8_HRESULT r3d_lStub_GetClipStatus(void) { R3D_M_STAT("GetClipStatus"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_GetInfo(void) { R3D_M_STAT("GetInfo"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_ProcessVertices(void) { R3D_M_STAT("ProcessVertices"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_SetVertexShaderConstant(void) { R3D_M_STAT("SetVertexShaderConstant"); return D3D_OK; }
static DX8_HRESULT r3d_lStub_GetVertexShaderConstant(void) { R3D_M_STAT("GetVertexShaderConstant"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_GetVertexShaderDeclaration(void) { R3D_M_STAT("GetVertexShaderDeclaration"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_GetVertexShaderFunction(void) { R3D_M_STAT("GetVertexShaderFunction"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_GetStreamSource(void) { R3D_M_STAT("GetStreamSource"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_GetIndices(void) { R3D_M_STAT("GetIndices"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_CreatePixelShader(void) { R3D_M_STAT("CreatePixelShader"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_SetPixelShader(void) { R3D_M_STAT("SetPixelShader"); return D3D_OK; }
static DX8_HRESULT r3d_lStub_GetPixelShader(void) { R3D_M_STAT("GetPixelShader"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_DeletePixelShader(void) { R3D_M_STAT("DeletePixelShader"); return D3D_OK; }
static DX8_HRESULT r3d_lStub_SetPixelShaderConstant(void) { R3D_M_STAT("SetPixelShaderConstant"); return D3D_OK; }
static DX8_HRESULT r3d_lStub_GetPixelShaderConstant(void) { R3D_M_STAT("GetPixelShaderConstant"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_GetPixelShaderFunction(void) { R3D_M_STAT("GetPixelShaderFunction"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_DrawRectPatch(void) { R3D_M_STAT("DrawRectPatch"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_DrawTriPatch(void) { R3D_M_STAT("DrawTriPatch"); return R3D_E_FAIL; }
static DX8_HRESULT r3d_lStub_DeletePatch(void) { R3D_M_STAT("DeletePatch"); return R3D_E_FAIL; }

static const IDirect3DDevice8Vtbl r3d_stDeviceVtbl = {
    .QueryInterface = (void *)r3d_lQueryInterfaceFail,
    .AddRef = r3d_ulDevAddRef,
    .Release = r3d_ulDevRelease,
    .TestCooperativeLevel = r3d_lTestCoop,
    .GetAvailableTextureMem = r3d_ulAvailTexMem,
    .ResourceManagerDiscardBytes = (void *)r3d_lStub_ResourceManagerDiscardBytes,
    .GetDirect3D = r3d_lGetDirect3D,
    .GetDeviceCaps = r3d_lDevGetCaps,
    .GetDisplayMode = r3d_lGetDisplayMode,
    .GetCreationParameters = (void *)r3d_lStub_GetCreationParameters,
    .SetCursorProperties = (void *)r3d_lStub_SetCursorProperties,
    .SetCursorPosition = (void *)r3d_lStub_SetCursorPosition,
    .ShowCursor = (void *)r3d_lStub_ShowCursor,
    .CreateAdditionalSwapChain = (void *)r3d_lStub_CreateAdditionalSwapChain,
    .Reset = (void *)r3d_lStub_Reset,
    .Present = r3d_lPresent,
    .GetBackBuffer = r3d_lGetBackBuffer,
    .GetRasterStatus = r3d_lGetRasterStatus,
    .SetGammaRamp = r3d_vGamma,
    .GetGammaRamp = r3d_vGetGamma,
    .CreateTexture = r3d_lCreateTexture,
    .CreateVolumeTexture = (void *)r3d_lStub_CreateVolumeTexture,
    .CreateCubeTexture = (void *)r3d_lStub_CreateCubeTexture,
    .CreateVertexBuffer = r3d_lCreateVB,
    .CreateIndexBuffer = r3d_lCreateIB,
    .CreateRenderTarget = (void *)r3d_lStub_CreateRenderTarget,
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
    .BeginStateBlock = (void *)r3d_lStub_BeginStateBlock,
    .EndStateBlock = (void *)r3d_lStub_EndStateBlock,
    .ApplyStateBlock = (void *)r3d_lStub_ApplyStateBlock,
    .CaptureStateBlock = (void *)r3d_lStub_CaptureStateBlock,
    .DeleteStateBlock = (void *)r3d_lStub_DeleteStateBlock,
    .CreateStateBlock = (void *)r3d_lStub_CreateStateBlock,
    .SetClipStatus = (void *)r3d_lStub_SetClipStatus,
    .GetClipStatus = (void *)r3d_lStub_GetClipStatus,
    .GetTexture = r3d_lGetTexture,
    .SetTexture = r3d_lSetTexture,
    .GetTextureStageState = r3d_lGetTSS,
    .SetTextureStageState = r3d_lSetTSS,
    .ValidateDevice = r3d_lValidate,
    .GetInfo = (void *)r3d_lStub_GetInfo,
    .SetPaletteEntries = r3d_lSetPalette,
    .GetPaletteEntries = r3d_lGetPalette,
    .SetCurrentTexturePalette = r3d_lSetCurPalette,
    .GetCurrentTexturePalette = r3d_lGetCurPalette,
    .DrawPrimitive = r3d_lDrawPrimitive,
    .DrawIndexedPrimitive = r3d_lDrawIndexedPrimitive,
    .DrawPrimitiveUP = r3d_lDrawPrimitiveUP,
    .DrawIndexedPrimitiveUP = r3d_lDrawIndexedPrimitiveUP,
    .ProcessVertices = (void *)r3d_lStub_ProcessVertices,
    .CreateVertexShader = r3d_lCreateVS,
    .SetVertexShader = r3d_lSetVS,
    .GetVertexShader = r3d_lGetVS,
    .DeleteVertexShader = r3d_lDeleteVS,
    .SetVertexShaderConstant = (void *)r3d_lStub_SetVertexShaderConstant,
    .GetVertexShaderConstant = (void *)r3d_lStub_GetVertexShaderConstant,
    .GetVertexShaderDeclaration = (void *)r3d_lStub_GetVertexShaderDeclaration,
    .GetVertexShaderFunction = (void *)r3d_lStub_GetVertexShaderFunction,
    .SetStreamSource = r3d_lSetStreamSource,
    .GetStreamSource = (void *)r3d_lStub_GetStreamSource,
    .SetIndices = r3d_lSetIndices,
    .GetIndices = (void *)r3d_lStub_GetIndices,
    .CreatePixelShader = (void *)r3d_lStub_CreatePixelShader,
    .SetPixelShader = (void *)r3d_lStub_SetPixelShader,
    .GetPixelShader = (void *)r3d_lStub_GetPixelShader,
    .DeletePixelShader = (void *)r3d_lStub_DeletePixelShader,
    .SetPixelShaderConstant = (void *)r3d_lStub_SetPixelShaderConstant,
    .GetPixelShaderConstant = (void *)r3d_lStub_GetPixelShaderConstant,
    .GetPixelShaderFunction = (void *)r3d_lStub_GetPixelShaderFunction,
    .DrawRectPatch = (void *)r3d_lStub_DrawRectPatch,
    .DrawTriPatch = (void *)r3d_lStub_DrawTriPatch,
    .DeletePatch = (void *)r3d_lStub_DeletePatch,
};

/* ---- IDirect3D8 ---- */
static ubiU32 r3d_ulD3DRef = 1;
static ubiU32 r3d_ulD3DAddRef(IDirect3D8 *p) { (void)p; return ++r3d_ulD3DRef; }
static ubiU32 r3d_ulD3DRelease(IDirect3D8 *p) { (void)p; return r3d_ulD3DRef > 1 ? --r3d_ulD3DRef : 0; }
static ubiU32 r3d_ulAdapterCount(IDirect3D8 *p) { (void)p; return 1; }

/* D3DADAPTER_IDENTIFIER8 : pilote (512), description (512), version, identifiants…
 * EN: D3DADAPTER_IDENTIFIER8: driver (512), description (512), version, identifiers… */
static DX8_HRESULT r3d_lAdapterIdentifier(IDirect3D8 *p, ubiU32 a, ubiU32 f, void *p_vId)
{
    (void)p; (void)a; (void)f;
    memset(p_vId, 0, 1100);
    strcpy((char *)p_vId, "r3port");
    strcpy((char *)p_vId + 512, "Rayman 3 native port");
    return D3D_OK;
}
/* Modes : ceux de l'écran principal (hôte), sinon une liste par défaut ; chacun en X8R8G8B8 (22) puis R5G6B5 (23)
 * EN: Modes: those of the main screen (host), otherwise a default list; each in X8R8G8B8 (22) then R5G6B5 (23) */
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
    m[3] = i < n ? 22u : 23u;              /* X8R8G8B8, puis R5G6B5 | EN: X8R8G8B8, then R5G6B5 */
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
        return R3D_E_NOTAVAILABLE;         /* formats compressés et palettisés : le jeu prend un format 16/32 bits
                                            * EN: compressed and palettized formats: the game takes a 16/32-bit
                                            * format */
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
    const char *szPC = getenv("R3_CAPS_PC");
    int bPC = szPC != NULL && *szPC == '1';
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
    /* IndirectX (Mac) ne déclarait pas D3DPTEXTURECAPS_PERSPECTIVE : le GLI ne garde alors qu'un niveau par texture
     * (GLI_fn_ulPrepareTextureForDownload ; ulCapsFlags = 0 dans les instantanés de l'original). Les réductions des
     * données Mac (points prélevés, dernier niveau vide) donnaient des carrés sombres dans les feuillages testés en
     * alpha. R3_CAPS_PC=1 : capacités d'un Direct3D de PC (réductions, toutes les opérations de texture).
     * EN: IndirectX (Mac) did not declare D3DPTEXTURECAPS_PERSPECTIVE: the GLI then keeps only one level per texture
     * (GLI_fn_ulPrepareTextureForDownload; ulCapsFlags = 0 in the snapshots of the original). The mipmaps of the
     * Mac data (point-sampled, last level empty) gave dark squares in alpha-tested foliage. R3_CAPS_PC=1:
     * capabilities of a PC Direct3D (mipmaps, all texture operations). */
    c->ulTextureCaps = 0x4 | 0x2 | 0x4000;   /* alpha, carrées, mipmaps | EN: alpha, square, mipmaps */
    if (bPC)
        c->ulTextureCaps |= D3DPTEXTURECAPS_PERSPECTIVE;
    c->ulTextureFilterCaps = 0x03030300u;
    c->ulTextureAddressCaps = 0x3F;
    c->ulLineCaps = 0xFF;
    c->ulMaxTextureWidth = c->ulMaxTextureHeight = 2048;
    c->ulMaxTextureRepeat = 8192;
    c->ulMaxTextureAspectRatio = 2048;
    c->ulMaxAnisotropy = 1;
    c->fMaxVertexW = 1.0e10f;
    c->ulStencilCaps = 0xFF;
    c->ulFVFCaps = 8;                      /* 8 jeux de coordonnées de texture | EN: 8 sets of texture coordinates */
    /* IndirectX : ni D3DTEXOPCAPS_DISABLE ni ADDSIGNED et SUBTRACT ensemble (instantanés de l'original : HEA_g_bCapsOk
     * = WAT_g_bCapsOk = 0, options d'effets 0xfffffffc) ; le jeu coupe alors les ronds dans l'eau et les reflets de
     * lumière (GLI_DX8_fn_hGetDriverCaps).
     * EN: IndirectX: neither D3DTEXOPCAPS_DISABLE nor ADDSIGNED and SUBTRACT together (snapshots of the original:
     * HEA_g_bCapsOk = WAT_g_bCapsOk = 0, effect options 0xfffffffc); the game then turns off ripples in water and
     * light reflections (GLI_DX8_fn_hGetDriverCaps). */
    c->ulTextureOpCaps = 0xFFFFFFFFu & ~(0x1u | 0x80u | 0x200u);   /* DISABLE, ADDSIGNED, SUBTRACT */
    if (bPC)
        c->ulTextureOpCaps = 0xFFFFFFFFu;
    c->ulMaxTextureBlendStages = 4;
    c->ulMaxSimultaneousTextures = 4;
    c->ulVertexProcessingCaps = 0x3F;
    c->ulMaxActiveLights = 8;
    c->ulMaxUserClipPlanes = 6;
    c->fMaxPointSize = 64.0f;
    c->ulMaxPrimitiveCount = 0xFFFFF;
    c->ulMaxVertexIndex = 0xFFFFF;
    c->ulMaxStreams = 8;                   /* valeur d'IndirectX (instantanés de l'original)
                                            * EN: IndirectX value (snapshots of the original) */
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

/* États par défaut de Direct3D 8 | EN: Direct3D 8 default states */
static void r3d_vDefaultStates(r3d_tdstDevice *d)
{
    ubiU32 *rs = d->a256_ulRenderState;
    float f1 = 1.0f;
    rs[7] = 1;                             /* ZENABLE (tampon de profondeur automatique)
                                            * EN: ZENABLE (automatic depth buffer) */
    rs[8] = 3;                             /* FILLMODE solide | EN: FILLMODE solid */
    rs[9] = 2;                             /* SHADEMODE Gouraud */
    rs[14] = 1;                            /* ZWRITEENABLE */
    rs[19] = 2;                            /* SRCBLEND ONE */
    rs[20] = 1;                            /* DESTBLEND ZERO */
    rs[22] = 3;                            /* CULLMODE CCW */
    rs[23] = 4;                            /* ZFUNC LESSEQUAL */
    rs[25] = 8;                            /* ALPHAFUNC ALWAYS */
    rs[26] = 0;
    memcpy(&rs[37], &f1, 4);               /* FOGEND 1 */
    memcpy(&rs[38], &f1, 4);               /* FOGDENSITY 1 */
    rs[53] = rs[54] = rs[55] = 1;          /* STENCILFAIL, ZFAIL, PASS : KEEP */
    rs[56] = 8;                            /* STENCILFUNC ALWAYS */
    rs[58] = rs[59] = 0xFFFFFFFFu;         /* masques | EN: masks */
    rs[60] = 0xFFFFFFFFu;                  /* TEXTUREFACTOR */
    rs[136] = 1;                           /* CLIPPING */
    rs[137] = 1;                           /* LIGHTING */
    rs[141] = 1;                           /* COLORVERTEX */
    rs[142] = 1;                           /* LOCALVIEWER */
    rs[145] = 1;                           /* DIFFUSEMATERIALSOURCE COLOR1 */
    rs[146] = 2;                           /* SPECULARMATERIALSOURCE COLOR2 */
    rs[168] = 0xF;                         /* COLORWRITEENABLE */
    rs[171] = 1;                           /* BLENDOP ADD */
    for (ubiU32 i = 0; i < R3D_C_lMaxStages; i++) {
        ubiU32 *t = d->a8_32_ulTSS[i];
        t[1] = i == 0 ? 4u : 1u;           /* COLOROP : MODULATE, puis DISABLE | EN: COLOROP: MODULATE, then DISABLE */
        t[2] = 2;                          /* COLORARG1 TEXTURE */
        t[3] = 1;                          /* COLORARG2 CURRENT */
        t[4] = i == 0 ? 2u : 1u;           /* ALPHAOP : SELECTARG1, puis DISABLE
                                            * EN: ALPHAOP: SELECTARG1, then DISABLE */
        t[5] = 2;
        t[6] = 1;
        t[11] = i;                         /* TEXCOORDINDEX */
        t[13] = t[14] = t[25] = 1;         /* ADDRESSU, V, W : WRAP */
        t[16] = t[17] = 1;                 /* MAGFILTER, MINFILTER : POINT */
        t[26] = t[27] = t[28] = 1;         /* COLORARG0, ALPHAARG0, RESULTARG : CURRENT */
    }
}

/* D3DPRESENT_PARAMETERS : largeur, hauteur, format du tampon arrière (+0x00, +0x04, +0x08)
 * EN: D3DPRESENT_PARAMETERS: back buffer width, height, format (+0x00, +0x04, +0x08) */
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
    /* image et profondeur : rendues par le GPU, leur copie en mémoire centrale n'est créée qu'au premier verrouillage
     * (r3d_p_ucSurfBits) : 34 Mo de moins en 3024×1964 (profileur, 2026-12-13)
     * EN: image and depth: rendered by the GPU, their copy in main memory is only created at the first lock
     * (r3d_p_ucSurfBits): 34 MB less at 3024×1964 (profiler, 2026-12-13) */
    for (int i = 0; i < 2; i++) {
        r3d_tdstSurface *s = i ? d->p_stDepth : d->p_stBackBuffer;
        free(s->p_ucBits);
        s->p_ucBits = NULL;
    }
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
    r3d_vDefaultStates(d);
    R3REN_SetViewport((const R3REN_Viewport *)&d->stViewport);
    for (int i = 0; i < 512; i++)
        if (r3d_iXform((ubiU32)i) >= 0)
            R3REN_SetTransform((ubiU32)r3d_iXform((ubiU32)i), d->a512_16_fTransform[i]);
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

void *Direct3DCreate8(ubiU32 ulSdkVersion)   /* déclaré par le jeu (src/platform/r3_port.h) : IDirect3D8*
                                              * EN: declared by the game (src/platform/r3_port.h): IDirect3D8* */
{
    (void)ulSdkVersion;
    return &r3d_stD3D;
}

/* ---- D3DX ---- */
ubiS32 D3DXCreateTexture(void *p_stDevice, ubiU32 ulWidth, ubiU32 ulHeight, ubiU32 ulMipLevels, ubiU32 ulUsage,
                         ubiU32 eFormat, ubiU32 ePool, void *p_p_stTexture)
{
    R3D_M_STAT("D3DXCreateTexture");
    return r3d_lCreateTexture(p_stDevice, ulWidth, ulHeight, ulMipLevels, ulUsage, eFormat, ePool,
                              (IDirect3DTexture8 **)p_p_stTexture);
}

/* À FAIRE avec le rendu réel : décoder l'image (le jeu ne s'en sert que pour des fichiers de son dossier).
 * EN: TODO with real rendering: decode the image (the game only uses it for files in its directory). */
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

/* Lecture d'un point de format f en A8R8G8B8, écriture d'un point A8R8G8B8 en format f
 * EN: Reading a pixel of format f into A8R8G8B8, writing an A8R8G8B8 pixel in format f */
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

/* Ordre des octets des images source de D3DXLoadSurfaceFromMemory : le code de référence est celui du Mac, dont
 * l'enveloppe Direct3D lisait les formats de 16, 24 et 32 bits en mots du PowerPC (gros-boutistes : A, R, G, B pour
 * A8R8G8B8, R, G, B pour R8G8B8). Le chargeur GF du Mac (FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture) range
 * les plans du fichier (B, V, R[, A]) à rebours dans chaque point : A, R, V, B en 32 bits, R, V, B en 24 bits.
 * Lire le 24 bits en B, V, R échangeait rouge et bleu sur toutes les textures 888 (lums rouges bleus, forêt
 * violette). Données PC : même lecture (les GF des archives sont les mêmes octets ; couleurs identiques au Mac,
 * vérifié le 2026-12-12). R3_TEX_NATIVE_WORDS=1 : mots de l'hôte (mise au point).
 *
 * EN: Byte order of the source images of D3DXLoadSurfaceFromMemory: the reference code is the Mac's, whose Direct3D
 * wrapper read 16-, 24- and 32-bit formats as PowerPC words (big-endian: A, R, G, B for A8R8G8B8, R, G, B for
 * R8G8B8). The Mac GF loader (FIL_fn_vLoadGFFromConcatFileWithoutInvertPicture) stores the file's planes
 * (B, G, R[, A]) backwards in each pixel: A, R, G, B in 32-bit, R, G, B in 24-bit. Reading 24-bit as B, G, R
 * swapped red and blue on all 888 textures (red lums blue, forest purple). PC data: same reading (the GFs of
 * the archives are the same bytes; colors identical to the Mac, verified on 2026-12-12).
 * R3_TEX_NATIVE_WORDS=1: host words (debugging). */
static int r3d_bSourceWordsBigEndian(void)
{
    static int iBig = -1;
    if (iBig < 0)
        iBig = getenv("R3_TEX_NATIVE_WORDS") == NULL;
    return iBig;
}

/* Copie d'une image en mémoire vers une surface, avec conversion de format et mise à l'échelle au plus proche
 * (rectangles : gauche, haut, droite, bas ; NULL : toute l'image)
 * EN: Copy of an image in memory to a surface, with format conversion and nearest-neighbor scaling (rectangles:
 * left, top, right, bottom; NULL: whole image) */
static ubiS32 r3d_lLoadSurface(int bBigWords, void *p_stDstSurface, const void *p_stDstPalette, const void *p_stDstRect,
                                 const void *p_vSrcMemory, ubiU32 eSrcFormat, ubiU32 ulSrcPitch,
                                 const void *p_stSrcPalette, const void *p_stSrcRect, ubiU32 ulFilter,
                                 ubiU32 ulColorKey)
{
    r3d_tdstSurface *d = p_stDstSurface;
    r3d_vStat("m:D3DXLoadSurfaceFromMemory", 0, 0, 0);
    r3d_vStat("d3dxload", eSrcFormat, d->eFormat, ulColorKey);
    const ubiS32 *rd = p_stDstRect, *rs = p_stSrcRect;
    ubiS32 dx0 = rd ? rd[0] : 0, dy0 = rd ? rd[1] : 0, dx1 = rd ? rd[2] : (ubiS32)d->ulWidth, dy1 = rd ? rd[3] : (ubiS32)d->ulHeight;
    ubiS32 sx0 = rs ? rs[0] : 0, sy0 = rs ? rs[1] : 0, sx1 = rs ? rs[2] : dx1 - dx0, sy1 = rs ? rs[3] : dy1 - dy0;
    ubiU32 ulSrcBpp = r3d_ulBpp(eSrcFormat), ulDstBpp = r3d_ulBpp(d->eFormat);
    int bSwap = (ulSrcBpp == 2 || ulSrcBpp == 3 || ulSrcBpp == 4) && bBigWords;   /* mots gros-boutistes, 24 bits compris
                                                                                   * EN: big-endian words, 24-bit included */
    (void)p_stDstPalette; (void)p_stSrcPalette; (void)ulFilter;
    if (dx1 <= dx0 || dy1 <= dy0 || sx1 <= sx0 || sy1 <= sy0)
        return D3D_OK;
    r3d_p_ucSurfBits(d, dx0 > 0 || dy0 > 0 || dx1 < (ubiS32)d->ulWidth || dy1 < (ubiS32)d->ulHeight);
    for (ubiS32 y = dy0; y < dy1 && y < (ubiS32)d->ulHeight; y++) {
        ubiS32 sy = sy0 + (ubiS32)((r3d_tdllS64)(y - dy0) * (sy1 - sy0) / (dy1 - dy0));
        for (ubiS32 x = dx0; x < dx1 && x < (ubiS32)d->ulWidth; x++) {
            ubiS32 sx = sx0 + (ubiS32)((r3d_tdllS64)(x - dx0) * (sx1 - sx0) / (dx1 - dx0));
            const ubiU8 *p_ucSrc = (const ubiU8 *)p_vSrcMemory + (R3_size_t)sy * ulSrcPitch + (R3_size_t)sx * ulSrcBpp;
            ubiU8 a4_ucSwapped[4];
            ubiU32 v;
            if (bSwap) {
                for (ubiU32 b = 0; b < ulSrcBpp; b++)
                    a4_ucSwapped[b] = p_ucSrc[ulSrcBpp - 1 - b];
                p_ucSrc = a4_ucSwapped;
            }
            v = r3d_ulReadPixel(p_ucSrc, eSrcFormat);
            if (ulColorKey && v == ulColorKey)
                v = 0;
            r3d_vWritePixel(d->p_ucBits + (R3_size_t)y * d->ulPitch + (R3_size_t)x * ulDstBpp, d->eFormat, v);
        }
    }
    d->bDirty = 1;
    r3d_vSyncWrittenTexture(d);
    return D3D_OK;
}

ubiS32 D3DXLoadSurfaceFromMemory(void *p_stDstSurface, const void *p_stDstPalette, const void *p_stDstRect,
                                 const void *p_vSrcMemory, ubiU32 eSrcFormat, ubiU32 ulSrcPitch,
                                 const void *p_stSrcPalette, const void *p_stSrcRect, ubiU32 ulFilter,
                                 ubiU32 ulColorKey)
{
    return r3d_lLoadSurface(r3d_bSourceWordsBigEndian(), p_stDstSurface, p_stDstPalette, p_stDstRect, p_vSrcMemory,
                            eSrcFormat, ulSrcPitch, p_stSrcPalette, p_stSrcRect, ulFilter, ulColorKey);
}

ubiS32 D3DXLoadSurfaceFromSurface(void *p_stDstSurface, const void *p_stDstPalette, const void *p_stDstRect,
                                  void *p_stSrcSurface, const void *p_stSrcPalette, const void *p_stSrcRect,
                                  ubiU32 ulFilter, ubiU32 ulColorKey)
{
    r3d_tdstSurface *s = p_stSrcSurface;
    R3D_M_STAT("D3DXLoadSurfaceFromSurface");
    return r3d_lLoadSurface(0, p_stDstSurface, p_stDstPalette, p_stDstRect, r3d_p_ucSurfBits(s, 1), s->eFormat, s->ulPitch,
                                     p_stSrcPalette, p_stSrcRect, ulFilter, ulColorKey);
}

/* ---- Restes OpenGL du portage Mac : mise à l'échelle d'une image (GL_RGBA/GL_UNSIGNED_BYTE, au plus proche) ----
 * Seul appelant : GLI_fn_vUnLockSurfaceForBlit (vignettes, logo Ubisoft, images AGO), qui copie une image écrite
 * octet par octet en mots du PowerPC (GLD_vBitmapConvert24bTo32bPixelFormat : x, R, V, B) dans le verrou d'une
 * texture A8R8G8B8, qu'IndirectX lisait en mots gros-boutistes. Ici la texture est en mots de l'hôte : chaque point
 * de 4 octets est retourné (sauf R3_TEX_NATIVE_WORDS=1), sans quoi le bleu tombe dans l'octet x jamais écrit et
 * l'image vire au jaune.
 *
 * EN: ---- OpenGL leftovers of the Mac port: image scaling (GL_RGBA/GL_UNSIGNED_BYTE, nearest) ----
 * Only caller: GLI_fn_vUnLockSurfaceForBlit (thumbnails, Ubisoft logo, AGO images), which copies an image
 * written byte by byte as PowerPC words (GLD_vBitmapConvert24bTo32bPixelFormat: x, R, G, B) into the lock of an
 * A8R8G8B8 texture, which IndirectX read as big-endian words. Here the texture is in host words: each 4-byte
 * pixel is reversed (except R3_TEX_NATIVE_WORDS=1), otherwise blue falls into the never-written x byte and the
 * image turns yellow. */
void glPixelStorei(ubiU32 ePName, ubiS32 lParam) { (void)ePName; (void)lParam; }

ubiS32 gluScaleImage(ubiU32 eFormat, ubiS32 lWidthIn, ubiS32 lHeightIn, ubiU32 eTypeIn, const void *p_vDataIn,
                     ubiS32 lWidthOut, ubiS32 lHeightOut, ubiU32 eTypeOut, void *p_vDataOut)
{
    ubiS32 lComp = eFormat == 0x1908 ? 4 : eFormat == 0x1907 ? 3 : eFormat == 0x80E1 ? 4 : 4;   /* RGBA, RGB, BGRA */
    (void)eTypeIn; (void)eTypeOut;
    int bSwap = lComp == 4 && eTypeIn == 0x1401 && r3d_bSourceWordsBigEndian();   /* GL_UNSIGNED_BYTE */
    if (lWidthIn <= 0 || lHeightIn <= 0)
        return 0;
    for (ubiS32 y = 0; y < lHeightOut; y++)
        for (ubiS32 x = 0; x < lWidthOut; x++) {
            ubiS32 sx = (ubiS32)((r3d_tdllS64)x * lWidthIn / lWidthOut), sy = (ubiS32)((r3d_tdllS64)y * lHeightIn / lHeightOut);
            ubiU8 *p_ucOut = (ubiU8 *)p_vDataOut + ((R3_size_t)y * (R3_size_t)lWidthOut + (R3_size_t)x) * (R3_size_t)lComp;
            const ubiU8 *p_ucIn = (const ubiU8 *)p_vDataIn + ((R3_size_t)sy * (R3_size_t)lWidthIn + (R3_size_t)sx) * (R3_size_t)lComp;
            if (bSwap) {
                p_ucOut[0] = p_ucIn[3]; p_ucOut[1] = p_ucIn[2]; p_ucOut[2] = p_ucIn[1]; p_ucOut[3] = p_ucIn[0];
            } else {
                memcpy(p_ucOut, p_ucIn, (R3_size_t)lComp);
            }
        }
    return 0;
}
