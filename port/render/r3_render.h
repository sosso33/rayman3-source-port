/*
 * port/render/r3_render.h — couche de rendu du portage : ce que reçoit un dorsal graphique.
 *
 * Le jeu dessine par Direct3D 8 (src/gli, code de référence), pipeline fixe uniquement. L'émulation de Direct3D 8
 * (port/glue/d3d8.c) garde les ressources en mémoire et l'état du périphérique, et traduit ses appels vers cette
 * interface. Dorsals (port/render/<R3_RENDER>/, choisi par tools/native/build.sh) :
 *   null   : rien n'est dessiné ; compte les appels (exécution sans affichage) ;
 *   vulkan : Vulkan 1.1 (MoltenVK sous macOS) ; la fenêtre et la surface viennent de l'hôte (port/host/r3_host.h) ;
 *   gxm    : PS Vita (libgxm), nuanceurs Cg écrits selon l'état et compilés sur la console, gardés en cache.
 * Aucun code hors d'un dorsal n'appelle une API graphique.
 *
 * Conventions :
 *   - matrices de Direct3D (vecteur ligne : v' = v × M), 16 flottants rangés ligne par ligne ;
 *   - couleurs 0xAARRGGBB (D3DCOLOR) ; textures en B8G8R8A8 (octets B, G, R, A : D3DFMT_A8R8G8B8 en mémoire), ou
 *     dans un format 16 bits si le dorsal l'accepte (R3REN_TextureFormatSupported) ; l'émulation convertit les
 *     autres formats avant R3REN_TextureUpdate ;
 *   - énumérations de Direct3D 8 gardées telles quelles dans l'état (D3DBLEND_…, D3DCMP_…, D3DTOP_…, D3DTA_…,
 *     D3DTADDRESS_…, D3DTEXF_…, D3DCULL_…, D3DSTENCILOP_…, D3DPT_…) : leurs valeurs sont celles du SDK ;
 *   - coordonnées d'écran (sommets déjà transformés, rectangles) en points du tampon arrière, origine en haut à
 *     gauche, centres des points aux coordonnées entières (règle de Direct3D 8).
 */
#ifndef R3_RENDER_H
#define R3_RENDER_H

#include <stddef.h>
#include <stdint.h>

/* ---- Cycle de vie ---- */
/* p_vHostWindow : fenêtre de l'hôte (R3HOST_WindowNative), ou NULL ; ulWidth × ulHeight : tampon arrière du jeu.
 * Un dorsal sans fenêtre utilisable dessine hors écran (captures possibles). Rend 1 si réussi. */
int R3REN_Init(void *p_vHostWindow, uint32_t ulWidth, uint32_t ulHeight, int bFullScreen);
void R3REN_Shutdown(void);

/* ---- Textures (et cibles de rendu) ---- */
typedef uint32_t R3REN_Texture;                 /* 0 : aucune */
#define R3REN_TEX_RENDERTARGET 0x1u              /* peut servir de cible (R3REN_SetRenderTarget) */
/* Cible qui partage la profondeur et le gabarit du tampon arrière (même taille que lui) au lieu des siens : les
 * dessins y sont cachés par la scène déjà dessinée (sources du glow). Si le dorsal ne sait pas
 * (R3REN_Supports(R3REN_CAP_SHAREDEPTH) == 0), la cible garde une profondeur à elle. */
#define R3REN_TEX_SHAREDEPTH 0x2u
/* Format des points (bits 8 à 11 de ulFlags ; toujours B8G8R8A8 pour une cible) : les formats 16 bits sont des mots
 * de 16 bits de l'hôte rangés comme ceux de Direct3D (D3DFMT_R5G6B5, X1R5G5B5, A1R5G5B5, A4R4G4B4 : rouge en haut).
 * Un dorsal qui garde ces formats tels quels économise la moitié de la mémoire des textures du mode 16 bits (PS Vita :
 * U5U6U5, U1U5U5U5, U4U4U4U4) ; les autres répondent 0 et reçoivent du B8G8R8A8. */
#define R3REN_TEX_FMT_SHIFT 8
#define R3REN_TEX_FMT_MASK (0xFu << R3REN_TEX_FMT_SHIFT)
/* R3REN_FMT_NV12 : texture externe d'images vidéo décodées par le matériel (plan Y de largeur × hauteur octets, puis U
 * et V entrelacés, BT.601 plage réduite). Elle ne garde aucun point : R3REN_TextureSetExternal la fait pointer sur une
 * mémoire que le GPU lit déjà (images du décodeur), jusqu'au prochain appel ; R3REN_TextureUpdate l'ignore. Un dorsal
 * sans lecture YUV répond 0 à R3REN_TextureFormatSupported(R3REN_FMT_NV12). */
enum { R3REN_FMT_B8G8R8A8, R3REN_FMT_R5G6B5, R3REN_FMT_X1R5G5B5, R3REN_FMT_A1R5G5B5, R3REN_FMT_A4R4G4B4, R3REN_FMT_NV12 };
int R3REN_TextureFormatSupported(uint32_t eFormat);   /* 1 : R3REN_TextureCreate et R3REN_TextureUpdate l'acceptent */
int R3REN_TextureSetExternal(R3REN_Texture hTex, const void *p_vData);   /* NV12 seulement ; 0 si refusé */
R3REN_Texture R3REN_TextureCreate(uint32_t ulWidth, uint32_t ulHeight, uint32_t ulLevels, uint32_t ulFlags);
/* Remplace un rectangle du niveau ulLevel : points dans le format de la texture, ulPitch octets par ligne. Prise en
 * compte par les dessins qui suivent. */
void R3REN_TextureUpdate(R3REN_Texture hTex, uint32_t ulLevel, uint32_t ulX, uint32_t ulY, uint32_t ulWidth,
                         uint32_t ulHeight, const void *p_vPixels, uint32_t ulPitch);
void R3REN_TextureDestroy(R3REN_Texture hTex);
/* Cible des dessins et effacements suivants : une texture créée avec R3REN_TEX_RENDERTARGET (avec sa profondeur),
 * ou 0 pour le tampon arrière. */
void R3REN_SetRenderTarget(R3REN_Texture hTex);

/* ---- État du pipeline fixe (Direct3D 8 traduit en un état compact) ---- */
#define R3REN_C_lMaxStages 4
#define R3REN_C_lMaxLights 8
typedef struct R3REN_Stage {
    uint8_t eColorOp, eColorArg1, eColorArg2, eColorArg0;   /* D3DTOP_…, D3DTA_… (modificateurs compris) */
    uint8_t eAlphaOp, eAlphaArg1, eAlphaArg2, eAlphaArg0;
    uint8_t eResultArg;                         /* D3DTA_CURRENT ou D3DTA_TEMP */
    uint8_t ucTexCoordIndex;                    /* jeu de coordonnées (D3DTSS_TEXCOORDINDEX & 0xffff) */
    uint8_t eTexGen;                            /* D3DTSS_TEXCOORDINDEX >> 16 : 0 jeu, 1 normale, 2 position, 3 reflet (espace caméra) */
    uint8_t ucTransformFlags;                   /* D3DTTFF_… : nombre de coordonnées (0 : pas de matrice), 0x100 → bit 7 (projeté) */
    uint8_t eAddressU, eAddressV;               /* D3DTADDRESS_… */
    uint8_t eMagFilter, eMinFilter, eMipFilter; /* D3DTEXF_… */
    uint8_t ucPad;
    R3REN_Texture hTexture;
} R3REN_Stage;

typedef struct R3REN_State {
    /* fusion et écriture des couleurs */
    uint8_t bBlend, eSrcBlend, eDestBlend, eBlendOp;   /* D3DBLEND_…, D3DBLENDOP_… */
    uint8_t ucColorWriteMask;                   /* bits 0 R, 1 G, 2 B, 3 A */
    /* profondeur, faces, remplissage */
    uint8_t bZTest, bZWrite, eZFunc, eCullMode, eFillMode, bFlatShade;
    /* gabarit */
    uint8_t bStencil, eStencilFunc, eStencilFail, eStencilZFail, eStencilPass;
    uint32_t ulStencilRef, ulStencilMask, ulStencilWriteMask;
    /* test alpha */
    uint8_t bAlphaTest, eAlphaFunc;
    uint8_t ucAlphaRef;
    /* brouillard : D3DFOG_NONE/EXP/EXP2/LINEAR, par sommet ou par point (table) */
    uint8_t bFog, eFogVertexMode, eFogTableMode, bRangeFog;
    float fFogStart, fFogEnd, fFogDensity;
    uint32_t ulFogColor;
    /* éclairage */
    uint8_t bLighting, bSpecular, bColorVertex, bNormalizeNormals, bLocalViewer;
    uint8_t eDiffuseSource, eAmbientSource, eSpecularSource, eEmissiveSource;   /* D3DMCS_… */
    uint32_t ulAmbient;                         /* D3DRS_AMBIENT */
    uint32_t ulTextureFactor;                   /* D3DRS_TEXTUREFACTOR */
    R3REN_Stage a_stStage[R3REN_C_lMaxStages];
    /* abscisses d'écran multipliées autour du centre de la cible (2D et objets superposés sur écran large) ;
     * 0 ou 1 : aucune */
    float fScreenXScale;
} R3REN_State;
void R3REN_SetState(const R3REN_State *p_stState);

/* Transformations (D3DTS_WORLD, VIEW, PROJECTION, TEXTUREn) */
enum { R3REN_XF_WORLD, R3REN_XF_VIEW, R3REN_XF_PROJECTION, R3REN_XF_TEXTURE0, R3REN_XF_COUNT = R3REN_XF_TEXTURE0 + R3REN_C_lMaxStages };
void R3REN_SetTransform(uint32_t eWhich, const float a16_fMatrix[16]);

typedef struct R3REN_Viewport { uint32_t ulX, ulY, ulWidth, ulHeight; float fMinZ, fMaxZ; } R3REN_Viewport;
void R3REN_SetViewport(const R3REN_Viewport *p_stViewport);

typedef struct R3REN_Color { float r, g, b, a; } R3REN_Color;
typedef struct R3REN_Light {                    /* D3DLIGHT8 */
    uint32_t eType;                             /* 1 point, 2 projecteur, 3 directionnelle */
    R3REN_Color stDiffuse, stSpecular, stAmbient;
    float a3_fPosition[3], a3_fDirection[3];
    float fRange, fFalloff, fAttenuation0, fAttenuation1, fAttenuation2, fTheta, fPhi;
} R3REN_Light;
void R3REN_SetLight(uint32_t ulIndex, const R3REN_Light *p_stLight);   /* NULL : lumière éteinte */

typedef struct R3REN_Material { R3REN_Color stDiffuse, stAmbient, stSpecular, stEmissive; float fPower; } R3REN_Material;
void R3REN_SetMaterial(const R3REN_Material *p_stMaterial);

/* ---- Sommets : disposition (tirée d'un FVF ou d'une déclaration de nuanceur de Direct3D 8) ---- */
enum {
    R3REN_ATTR_POSITION, R3REN_ATTR_NORMAL, R3REN_ATTR_DIFFUSE, R3REN_ATTR_SPECULAR,
    R3REN_ATTR_TEXCOORD0, R3REN_ATTR_COUNT = R3REN_ATTR_TEXCOORD0 + 4
};
enum { R3REN_TYPE_NONE, R3REN_TYPE_FLOAT1, R3REN_TYPE_FLOAT2, R3REN_TYPE_FLOAT3, R3REN_TYPE_FLOAT4, R3REN_TYPE_COLOR };
typedef struct R3REN_Attrib { uint8_t eType, ucStream; uint16_t uwOffset; } R3REN_Attrib;
typedef struct R3REN_VertexLayout {
    R3REN_Attrib a_stAttrib[R3REN_ATTR_COUNT];  /* absent : NONE (couleur diffuse blanche, spéculaire noire, 0) */
    uint8_t bPreTransformed;                    /* position x, y écran, z [0, 1], 1/w (D3DFVF_XYZRHW) */
    uint8_t ucNbStreams;
    uint16_t a2_uwStride[2];
} R3REN_VertexLayout;

/* ---- Dessin ---- */
/* Un appel : primitive D3DPT_…, ulPrimitiveCount primitives. Sommets : a2_pvStream[i] désigne le sommet 0 de chaque
 * flux (base comprise) ; seuls les sommets ulFirstVertex à ulFirstVertex + ulVertexCount − 1 sont lus. Index 16 bits
 * facultatifs (relatifs au sommet 0). Identités de tampon facultatives (0 : données passagères) : un dorsal peut
 * garder sur le processeur graphique une copie d'un tampon tant que sa version ne change pas. */
typedef struct R3REN_Draw {
    uint32_t ePrimitive, ulPrimitiveCount;
    const R3REN_VertexLayout *p_stLayout;
    const void *a2_pvStream[2];
    uint32_t a2_ulBufferId[2], a2_ulBufferVersion[2];
    uint32_t ulFirstVertex, ulVertexCount;
    const uint16_t *p_uwIndices;                /* NULL : sans index */
    uint32_t ulIndexCount;
    uint32_t ulIndexBufferId, ulIndexBufferVersion;
} R3REN_Draw;
void R3REN_Submit(const R3REN_Draw *p_stDraw);

/* Effacement (D3DCLEAR_TARGET 1, ZBUFFER 2, STENCIL 4) de rectangles {gauche, haut, droite, bas} de la cible
 * courante ; aucun rectangle : toute la cible. */
void R3REN_Clear(uint32_t ulFlags, uint32_t ulColor, float fZ, uint32_t ulStencil, uint32_t ulNbRects,
                 const int32_t *a4_lRects);

/* ---- Images ---- */
void R3REN_BeginFrame(void);                    /* BeginScene (indicatif) */
void R3REN_Present(void);                       /* fin de l'image : affichage */
/* Relit la dernière image présentée (tampon arrière) en B8G8R8A8, ulPitch octets par ligne, à la taille du tampon
 * arrière ; synchrone (tests, vignettes). Rend 1 si réussi. */
int R3REN_ReadBackbuffer(void *p_vPixels, uint32_t ulPitch, uint32_t ulWidth, uint32_t ulHeight);
/* Attend que tous les appels déjà faits aient été exécutés par le dorsal (fil de rendu : r3_render_mt.c) : avant de
 * libérer une mémoire qu'un dessin enregistré lit encore (tampons de sommets du jeu). Sans fil de rendu : rien. */
void R3REN_Finish(void);

/* ---- Capacités facultatives ----
 * Un dorsal qui ne sait pas faire une chose facultative répond 0 et la demande correspondante reste sans effet ;
 * le code commun interroge la capacité plutôt que le dorsal (docs/portage_natif.md). */
enum { R3REN_CAP_SHAREDEPTH = 1, R3REN_CAP_COPYBACKBUFFER = 2, R3REN_CAP_XBOXFILTERS = 3 };
/* Opérations réservées au portage, hors de la plage de Direct3D, pour l'étage 0 (eColorOp) d'un dessin plein écran
 * dont les 4 étages lisent la même texture (R3REN_CAP_XBOXFILTERS) : filtres d'écran de la version Xbox de 2003
 * (docs/xbox_rendu.md §4.3). EDGE2 : contours (luminances des étages 1 et 3 comparées à l'étage 2) × (2 × luminance
 * de l'étage 2 + 0,35 × couleur de l'étage 0) ; GREY, BW (seuil 0,5), NEGATIVE : sur l'étage 0. */
#define R3REN_TOP_XBOX_EDGE2 200
#define R3REN_TOP_XBOX_GREY 201
#define R3REN_TOP_XBOX_BW 202
#define R3REN_TOP_XBOX_NEGATIVE 203
int R3REN_Supports(uint32_t eCap);
/* Recopie l'image en cours du tampon arrière (dessins déjà faits) dans hDst, de même taille, pour la lire comme
 * texture (R3REN_CAP_COPYBACKBUFFER ; sinon sans effet). */
void R3REN_CopyBackbuffer(R3REN_Texture hDst);

/* ---- Statistiques ---- */
typedef struct R3REN_Stats {
    uint64_t ullFrames, ullDraws, ullPrimitives, ullClears, ullTextureUploads, ullPipelines;
    uint64_t ullTextureBytes;                  /* octets de texture envoyés (cumul) */
    double dPipelineMs;                        /* temps passé à créer les pipelines (cumul, ms) */
    uint64_t ullImageBytes, ullBufferBytes;    /* mémoire du GPU : images (textures, cibles) et tampons, actuelle */
} R3REN_Stats;
void R3REN_GetStats(R3REN_Stats *p_stStats);

/* ---- Services communs à tous les dorsals (port/render/common/) ---- */
/* Écrit une image B8G8R8A8 en PNG (RGBA, 8 bits) ; rend 1 si réussi */
int R3REN_WritePNG(const char *szPath, const void *p_vPixels, uint32_t ulWidth, uint32_t ulHeight, uint32_t ulPitch);

#endif
