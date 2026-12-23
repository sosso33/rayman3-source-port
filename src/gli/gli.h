/*
 * gli.h — module GLI (bibliothèque graphique : matériaux, lumières, caméras, projection).
 *
 * Dispositions d'après les accès du code. Écarts avec include/r3_templates.h :
 *  - MAT_tdstTransformation fait 0x54 octets (eType sur 4 octets, puis la matrice 4x4 à +0x04 et l'échelle à
 *    +0x44) ; le template la donne sur 0x50 avec eType et la matrice au même décalage. Tout ce qui suit une
 *    transformation incluse est donc décalé de +4 dans GLI_tdstCamera (xAlphaX : +0x58 et non +0x54, …,
 *    bCameraIsMirrored : +0xd8) et dans GLI_tdstLight (stColor : +0x9c, ucObjectLighted : +0xb1, xRadius :
 *    +0xf0, stBackgroundColor : +0xfc).
 *  - GLI_tdstMaterial et GLI_tdstMultiTextureMaterial : conformes au template.
 *
 * EN: gli.h — GLI module (graphics library: materials, lights, cameras, projection).
 *
 * Layouts based on the code's accesses. Differences from include/r3_templates.h:
 *  - MAT_tdstTransformation is 0x54 bytes (eType on 4 bytes, then the 4x4 matrix at +0x04 and the scale at
 *    +0x44); the template gives it as 0x50 with eType and the matrix at the same offset. Everything following
 *    an embedded transformation is therefore shifted by +4 in GLI_tdstCamera (xAlphaX: +0x58 and not +0x54, …,
 *    bCameraIsMirrored: +0xd8) and in GLI_tdstLight (stColor: +0x9c, ucObjectLighted: +0xb1, xRadius:
 *    +0xf0, stBackgroundColor: +0xfc).
 *  - GLI_tdstMaterial and GLI_tdstMultiTextureMaterial: match the template.
 */
#ifndef R3_GLI_H
#define R3_GLI_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../geo/geo.h"
#include "../tex/tex.h"
#include "../gld/gld.h"
#include "../sai/sai.h"
#include "../mat/mat.h"
#include "../gam/gam_engine_struct.h"
#include "gli_dx8.h"

/* ---- Structures d'autres modules (seulement ce qu'utilise GLI) -------------------------------------
 * EN: ---- Structures from other modules (only what GLI uses) ------------------------------------------- */

/* GEO_tdstColor : src/geo/geo.h */

/* MAT_tdstTransformation : src/mat/mat.h */

/* Jeu de niveaux de détail d'un objet visuel. À déplacer dans src/geo.
 * EN: Level of detail set of a visual object. To be moved to src/geo. */
typedef struct GEO_tdstVisualSet_ {
    MTH_tdxReal xLastDistance;               /* +0x00 */
    ubiS16 xNbLodDefinitions;                /* +0x04 */
    ubiS16 xType;                            /* +0x06 GEO_C_xVisualSetLOD ou autre
                                              * EN: +0x06 GEO_C_xVisualSetLOD or other */
    MTH_tdxReal *d_xThresholdsTable;         /* +0x08 distance de début de chaque niveau
                                              * EN: +0x08 start distance of each level */
    void **d_p_stLodDefinitions;             /* +0x0c objets géométriques (type LOD) ou descripteurs
                                              * EN: +0x0c geometric objects (LOD type) or descriptors */
    void **d_hRLI;                           /* +0x10 éclairages précalculés | EN: +0x10 precomputed lightings */
    ubiS32 lNumberOfRLI;                     /* +0x14 */
} GEO_tdstVisualSet;
R3_CHECK_OFFSET(GEO_tdstVisualSet, lNumberOfRLI, 0x14);

/* Types de jeu visuel (xType) | EN: Visual set types (xType) */
#define GEO_C_xVisualSetLOD 0   /* niveaux de détail : la liste contient directement les objets
                                 * EN: levels of detail: the list directly contains the objects */

/* Vue de GEO_tdstElementIndexedTriangles étendue au champ +0x48 qu'utilise GLI (geo.h s'arrête à +0x30).
 * Champ à ajouter dans src/geo/geo.h.
 * EN: View of GEO_tdstElementIndexedTriangles extended to the +0x48 field that GLI uses (geo.h stops at +0x30).
 * Field to add in src/geo/geo.h. */
#ifndef R3_NATIVE
typedef struct GLI_tdstIndexedTrianglesView {
    GLI_tdhMaterial hMaterial;               /* +0x00 */
    ubiU8 aOtherFields04[0x1c - 0x04];       /* +0x04 champs décrits dans geo.h | EN: +0x04 fields described in geo.h */
    ubiS16 *d_xListOfFacesEdges;             /* +0x1c par face, n° de ses trois arêtes (GLI_vComputeEdges ; aPad1c
                                                dans geo.h)
                                                EN: +0x1c per face, numbers of its three edges (GLI_vComputeEdges;
                                                aPad1c
                                                in geo.h) */
    ubiU8 aOtherFields20[0x48 - 0x20];       /* +0x20 champs décrits dans geo.h | EN: +0x20 fields described in geo.h */
    ubiU32 ulMultiTextureMode;               /* +0x48 GLI_C_ulMultiTexture… (nom supposé)
                                              * EN: +0x48 GLI_C_ulMultiTexture… (assumed name) */
} GLI_tdstIndexedTrianglesView;
#else
/* Natif : même vue aux décalages natifs de GEO_tdstElementIndexedTriangles (pointeurs de 8 octets ; le pointeur des
 * arêtes occupe aPad1c, comme le chargeur le traduit)
 * EN: Native: same view at the native offsets of GEO_tdstElementIndexedTriangles (8-byte pointers; the edge
 * pointer occupies aPad1c, as the loader translates it) */
#define GLI_M_ulITOffset(f) __builtin_offsetof(GEO_tdstElementIndexedTriangles, f)
typedef struct GLI_tdstIndexedTrianglesView {
    GLI_tdhMaterial hMaterial;
    ubiU8 aOtherFields04[GLI_M_ulITOffset(aPad1c) - sizeof(GLI_tdhMaterial)];
    ubiS16 *d_xListOfFacesEdges;
    ubiU8 aOtherFields20[GLI_M_ulITOffset(ulMultiTextureMode) - GLI_M_ulITOffset(aPad1c) - sizeof(ubiS16 *)];
    ubiU32 ulMultiTextureMode;
} GLI_tdstIndexedTrianglesView;
_Static_assert(__builtin_offsetof(GLI_tdstIndexedTrianglesView, ulMultiTextureMode) ==
                   __builtin_offsetof(GEO_tdstElementIndexedTriangles, ulMultiTextureMode), "vue native");
#endif
R3_CHECK_OFFSET(GLI_tdstIndexedTrianglesView, d_xListOfFacesEdges, 0x1c);
R3_CHECK_OFFSET(GLI_tdstIndexedTrianglesView, ulMultiTextureMode, 0x48);

/* Capacités du périphérique Direct3D 8 (D3DCAPS8), seulement le champ lu par la version Mac.
 * EN: Direct3D 8 device capabilities (D3DCAPS8), only the field read by the Mac version. */
typedef struct GLI_tdstDX8Caps {
    ubiU8 aOtherCaps[0x90];                  /* +0x00 DeviceType … FVFCaps */
    ubiU32 ulTextureOpCaps;                  /* +0x90 */
} GLI_tdstDX8Caps;
R3_CHECK_OFFSET(GLI_tdstDX8Caps, ulTextureOpCaps, 0x90);

/* ---- Caméra ---------------------------------------------------------------------------------------
 * EN: ---- Camera --------------------------------------------------------------------------------------- */

typedef struct GLI_tdst2DVertex {
    MTH_tdxReal xX;                          /* +0x00 */
    MTH_tdxReal xY;                          /* +0x04 */
    MTH_tdxReal xOoZ;                        /* +0x08 1/z */
} GLI_tdst2DVertex;

/* Sommet projeté, aligné sur 16 octets | EN: Projected vertex, aligned on 16 bytes */
typedef struct GLI_tdstAligned2DVector_ {
    MTH_tdxReal xX;                          /* +0x00 */
    MTH_tdxReal xY;                          /* +0x04 */
    MTH_tdxReal xOoZ;                        /* +0x08 */
    MTH_tdxReal xAlign;                      /* +0x0c non écrit | EN: +0x0c not written */
} GLI_tdstAligned2DVector;

typedef struct GLI_tdstCamera_ {
    ubiS32 lCameraMode;                      /* +0x00 GLI_C_lCamera… */
    MAT_tdstTransformation stMatrix;         /* +0x04 */
    MTH_tdxReal xAlphaX;                     /* +0x58 ouverture horizontale (« aspect »)
                                              * EN: +0x58 horizontal opening ("aspect") */
    MTH_tdxReal xAlphaY;                     /* +0x5c = xAlphaX * xRatio */
    MTH_tdxReal xNear;                       /* +0x60 */
    MTH_tdxReal xFar;                        /* +0x64 */
    MTH_tdxReal xScreen;                     /* +0x68 distance de l'écran | EN: +0x68 screen distance */
    GLI_tdst2DVertex stScale;                /* +0x6c échelle écran | EN: +0x6c screen scale */
    GLI_tdst2DVertex stTrans;                /* +0x78 centre écran | EN: +0x78 screen center */
    MTH_tdxReal xXProjectionRatio;           /* +0x84 */
    MTH_tdxReal xYProjectionRatio;           /* +0x88 */
    MTH3D_tdstVector stNormPlaneLeft;        /* +0x8c */
    MTH_tdxReal xDistPlaneLeft;              /* +0x98 */
    MTH3D_tdstVector stNormPlaneRight;       /* +0x9c */
    MTH_tdxReal xDistPlaneRight;             /* +0xa8 */
    MTH3D_tdstVector stNormPlaneUp;          /* +0xac */
    MTH_tdxReal xDistPlaneUp;                /* +0xb8 */
    MTH3D_tdstVector stNormPlaneDown;        /* +0xbc */
    MTH_tdxReal xDistPlaneDown;              /* +0xc8 */
    MTH_tdxReal xRatio;                      /* +0xcc */
    ubiU8 ucCameraTransparency;              /* +0xd0 */
    MTH_tdxReal xTranspDist;                 /* +0xd4 */
    ubiU8 bCameraIsMirrored;                 /* +0xd8 */
} GLI_tdstCamera;
R3_CHECK_OFFSET(GLI_tdstCamera, xAlphaX, 0x58);
R3_CHECK_OFFSET(GLI_tdstCamera, stScale, 0x6c);
R3_CHECK_OFFSET(GLI_tdstCamera, stTrans, 0x78);
R3_CHECK_OFFSET(GLI_tdstCamera, xRatio, 0xcc);
R3_CHECK_OFFSET(GLI_tdstCamera, bCameraIsMirrored, 0xd8);

/* Modes de caméra (lCameraMode) : chaque projection existe en deux variantes, traitées de la même façon ici
 * (noms supposés).
 * EN: Camera modes (lCameraMode): each projection exists in two variants, handled the same way here
 * (assumed names). */
#define GLI_C_lOrthoCamera 100
#define GLI_C_lOrthoCameraBis 101
#define GLI_C_lPerspectiveCamera 102
#define GLI_C_lPerspectiveCameraBis 103

/* ---- Lumières --------------------------------------------------------------------------------------
 * EN: ---- Lights ---------------------------------------------------------------------------------------- */

typedef struct GLI_tdstZBufferForLight {
    ubiS32 lSizeX;                           /* +0x00 */
    ubiS32 lSizeY;                           /* +0x04 */
    float fCoefX;                            /* +0x08 */
    float fCoefY;                            /* +0x0c */
    void *p_stZBufferMap;                    /* +0x10 */
    void *p_stMiddleZBufferMap;              /* +0x14 */
} GLI_tdstZBufferForLight;

/* Les lumières de brouillard réutilisent certains champs : xLittleAlpha = distance « infinie »,
 * xBigAlpha = mélange proche, xIntensity_Min = mélange lointain.
 * EN: Fog lights reuse some fields: xLittleAlpha = "infinite" distance,
 * xBigAlpha = near blend, xIntensity_Min = far blend. */
typedef struct GLI_tdstLight {               /* même étiquette que sect.h et gam_object.h
                                              * EN: same tag as sect.h and gam_object.h */
    ubiU8 b_lOnOff;                          /* +0x00 */
    ubiU8 bShwCastShadows;                   /* +0x01 */
    ubiS32 bThisLightIsZBuffered;            /* +0x04 */
    ubiU16 lTypeOfLight;                     /* +0x08 GLI_C_lLight… */
    MTH_tdxReal xFar;                        /* +0x0c */
    MTH_tdxReal xNear;                       /* +0x10 */
    MTH_tdxReal xLittleAlpha;                /* +0x14 */
    MTH_tdxReal xBigAlpha;                   /* +0x18 */
    MTH_tdxReal xLittleTangent;              /* +0x1c */
    MTH_tdxReal xBigTangent;                 /* +0x20 */
    MTH_tdxReal xAttenuation0;               /* +0x24 */
    MTH_tdxReal xAttenuation1;               /* +0x28 */
    MTH_tdxReal xAttenuation2;               /* +0x2c */
    MAT_tdstTransformation stMatrix;         /* +0x30 position dans stMatrix.stTransformMatrix.stCol_3
                                              * EN: +0x30 position in stMatrix.stTransformMatrix.stCol_3 */
    GLI_tdstZBufferForLight stZBuffer;       /* +0x84 */
    GEO_tdstColor stColor;                   /* +0x9c */
    MTH_tdxReal fShwMaxIntensity;            /* +0xac */
    ubiU8 bValid;                            /* +0xb0 */
    ubiU8 ucObjectLighted;                   /* +0xb1 */
    ubiU8 bIsPainting;                       /* +0xb2 */
    ubiU8 ucIsAlpha;                         /* +0xb3 */
    MTH3D_tdstVector xInter_Min_Pos;         /* +0xb4 */
    MTH3D_tdstVector xExter_Min_Pos;         /* +0xc0 */
    MTH3D_tdstVector xInter_Max_Pos;         /* +0xcc */
    MTH3D_tdstVector xExter_Max_Pos;         /* +0xd8 */
    MTH3D_tdstVector xCenterBox;             /* +0xe4 */
    MTH_tdxReal xRadius;                     /* +0xf0 */
    MTH_tdxReal xIntensity_Min;              /* +0xf4 */
    MTH_tdxReal xIntensity_Max;              /* +0xf8 */
    GEO_tdstColor stBackgroundColor;         /* +0xfc */
    ubiS32 bCreatesShadows;                  /* +0x10c */
} GLI_tdstLight;
R3_CHECK_OFFSET(GLI_tdstLight, stMatrix, 0x30);
R3_CHECK_OFFSET(GLI_tdstLight, stColor, 0x9c);
R3_CHECK_OFFSET(GLI_tdstLight, ucObjectLighted, 0xb1);
R3_CHECK_OFFSET(GLI_tdstLight, xRadius, 0xf0);
R3_CHECK_OFFSET(GLI_tdstLight, stBackgroundColor, 0xfc);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GLI_tdstLight) == 0x110, "GLI_tdstLight : 272 octets (pas des tableaux de lumières)");
#endif

/* Types de lumière (lTypeOfLight) : valeurs du code, noms supposés d'après les autres jeux OpenSpace
 * EN: Light types (lTypeOfLight): values from the code, names assumed from other OpenSpace games */
#define GLI_C_lParallelLight 1
#define GLI_C_lSphericalLight 2
#define GLI_C_lHotLight 3
#define GLI_C_lAmbientLight 4
#define GLI_C_lSphericalLightWithRadius 5   /* portée = xRadius au lieu de xFar | EN: range = xRadius instead of xFar */
#define GLI_C_lFogLight 6
#define GLI_C_lSphericalLightBis 7

/* ---- Matériaux -------------------------------------------------------------------------------------
 * EN: ---- Materials ------------------------------------------------------------------------------------- */

typedef struct GLI_tdstAnimatedTextureNode_ GLI_tdstAnimatedTextureNode;
struct GLI_tdstAnimatedTextureNode_ {
    GLI_tdstTexture *p_stTexture;            /* +0x00 */
    MTH_tdxReal xDisplayTime;                /* +0x04 */
    GLI_tdstAnimatedTextureNode *p_stNextDisplayNode; /* +0x08 */
};

/* Un étage de multitexture | EN: A multitexture stage */
typedef struct GLI_tdstMultiTextureMaterial {
    GLI_tdstTexture *pst_Texture;            /* +0x00 */
    ubiU8 c_Operator;                        /* +0x04 GLI_C_ucTexOp… */
    ubiU8 c_ColorOperator;                   /* +0x05 */
    ubiU8 c_UVSource;                        /* +0x06 */
    ubiU8 c_Flags;                           /* +0x07 défilement : GLI_C_ucScroll…
                                              * EN: +0x07 scrolling: GLI_C_ucScroll… */
    ubiU32 ulTextureProperties;              /* +0x08 GLI_C_ulTexProp… */
    float fDynamicAngle;                     /* +0x0c */
    float fStaticAngle;                      /* +0x10 */
    MTH_tdxReal xPosU;                       /* +0x14 vitesse (ou décalage) en U | EN: +0x14 speed (or offset) in U */
    MTH_tdxReal xPosV;                       /* +0x18 */
    MTH_tdxReal xCosAngle;                   /* +0x1c */
    MTH_tdxReal xSinAngle;                   /* +0x20 */
    MTH_tdxReal xCosDoubleAngle;             /* +0x24 */
    MTH_tdxReal xSinDoubleAngle;             /* +0x28 */
    MTH_tdxReal xCurrentPosU;                /* +0x2c */
    MTH_tdxReal xCurrentPosV;                /* +0x30 */
    MTH_tdxReal xCurrentCosAngle;            /* +0x34 */
    MTH_tdxReal xCurrentSinAngle;            /* +0x38 */
    MTH_tdxReal xScaleU;                     /* +0x3c */
    MTH_tdxReal xScaleV;                     /* +0x40 */
    ubiU32 ulVTSource;                       /* +0x44 index de la liste de coordonnées de texture
                                              * EN: +0x44 index of the texture coordinate list */
} GLI_tdstMultiTextureMaterial;
R3_CHECK_OFFSET(GLI_tdstMultiTextureMaterial, ulVTSource, 0x44);

#define GLI_C_lNbMaxTextureStages 4

/* Balise GLI_tdstMaterial_ : celle de GLI_tdhMaterial (geo.h)
 * EN: GLI_tdstMaterial_ tag: that of GLI_tdhMaterial (geo.h) */
typedef struct GLI_tdstMaterial_ {
    ubiU32 xMaterialType;                    /* +0x00 GLI_C_ulMat… */
    GEO_tdstColor stAmbient;                 /* +0x04 */
    GEO_tdstColor stDiffuse;                 /* +0x14 */
    GEO_tdstColor stSpecular;                /* +0x24 */
    GEO_tdstColor stColor;                   /* +0x34 */
    ubiU32 lActualRefreshNumber;             /* +0x44 */
    GLI_tdstAnimatedTextureNode *p_stFirstAnimatedTextureNode;  /* +0x48 */
    GLI_tdstAnimatedTextureNode *p_stActualAnimatedTextureNode; /* +0x4c */
    ubiU16 lNumberOfDisplayNode;             /* +0x50 */
    MTH_tdxReal xActualDisplayTimeSinceStartOfLastTexture;      /* +0x54 */
    ubiU8 xIsLocked;                         /* +0x58 */
    ubiU16 uiFlags;                          /* +0x5a GLI_C_uwMat… */
    ubiU32 ulLastModified;                   /* +0x5c compteur de modifications | EN: +0x5c modification counter */
    ubiU32 ulMultiTextureType;               /* +0x60 */
    ubiU32 ulNbTextureStages;                /* +0x64 */
    GLI_tdstMultiTextureMaterial a_stMultiMaterial[GLI_C_lNbMaxTextureStages]; /* +0x68 */
} GLI_tdstMaterial;
R3_CHECK_OFFSET(GLI_tdstMaterial, uiFlags, 0x5a);
R3_CHECK_OFFSET(GLI_tdstMaterial, ulNbTextureStages, 0x64);
R3_CHECK_OFFSET(GLI_tdstMaterial, a_stMultiMaterial, 0x68);

/* Bits de xMaterialType (noms supposés) | EN: xMaterialType bits (assumed names) */
#define GLI_C_ulMatNotChromed 0x00400000u   /* effacé quand le matériau devient chromé
                                             * EN: cleared when the material becomes chrome */
#define GLI_C_ulMatTextured 0x08000000u     /* seul bit conservé par l'ajout de couleur
                                             * EN: only bit kept by color addition */

/* Bits de uiFlags (noms supposés) | EN: uiFlags bits (assumed names) */
#define GLI_C_uwMatLockedAnimatedTexture 0x0001
#define GLI_C_uwMatSpriteGenerator 0x0004
#define GLI_C_uwMatAnimatedSprite 0x0008
#define GLI_C_uwMat3DSprite 0x0010

/* Opérateurs de texture (c_Operator) : valeurs du code, noms supposés
 * EN: Texture operators (c_Operator): values from the code, assumed names */
#define GLI_C_ucTexOpDisable 0
#define GLI_C_ucTexOpSelect 1
#define GLI_C_ucTexOpModulate 2               /* défaut | EN: default */
#define GLI_C_ucTexOpModulateAlpha 3          /* textures à transparence | EN: textures with transparency */
#define GLI_C_ucTexOpBlend 5
#define GLI_C_ucTexOpEnvironmentMap 8
#define GLI_C_ucTexOpAddColor 11

#define GLI_C_ucColorOpDefault 2

/* Bits de ulTextureProperties qui imposent un opérateur (noms supposés)
 * EN: ulTextureProperties bits that force an operator (assumed names) */
#define GLI_C_ulTexPropSelect 0x00000020u     /* -> GLI_C_ucTexOpSelect */
#define GLI_C_ulTexPropEnvironmentMap 0x00000040u /* -> GLI_C_ucTexOpEnvironmentMap */
#define GLI_C_ulTexPropDisable 0x00000080u    /* -> GLI_C_ucTexOpDisable */
#define GLI_C_ulTexPropBlend 0x00000100u      /* -> GLI_C_ucTexOpBlend */

/* Bits de c_Flags : défilement des coordonnées de texture | EN: c_Flags bits: texture coordinate scrolling */
#define GLI_C_ucScrollU 0x02
#define GLI_C_ucScrollV 0x04
#define GLI_C_ucShift 0x10                    /* décalage fixe (« décalage ») | EN: fixed offset ("offset") */

/* Mode rendu par GLI_xGetMaterialTextureScrollingCoef | EN: Mode returned by GLI_xGetMaterialTextureScrollingCoef */
#define GLI_C_lNoScrolling 0
#define GLI_C_lScrolling 1
#define GLI_C_lShift 2

/* Modes multitexture d'un élément (ulMultiTextureMode, noms supposés)
 * EN: Multitexture modes of an element (ulMultiTextureMode, assumed names) */
#define GLI_C_ulMultiTextureNone 0
#define GLI_C_ulMultiTextureOptimized 6
#define GLI_C_ulMultiTextureOptimizedForCharacters 7

/* ---- Variables globales (dans le TOC de l'original ; noms supposés) -------------------------------
 * EN: ---- Global variables (in the original's TOC; assumed names) -------------------------------------- */
extern ubiS32 GLI_g_lIsGliInit;
extern ubiS32 GLI_g_lNbTransparentWorldSprites;
extern MTH_tdxReal GLI_g_xSinEffetBase;
extern ubiS32 GLI_DX8_g_bReflectionCapsTested;
extern ubiS32 GLI_DX8_g_bLightReflectionCaps;

/* ---- Fonctions ------------------------------------------------------------------------------------
 * EN: ---- Functions ------------------------------------------------------------------------------------ */
ACP_tdxBool GLI_DRV_bEndScene(void);
ubiS32 GLI_fn_lGetBrightness(void);
ubiS32 GLI_fn_lGetCurrentDisplayMode(void);
ACP_tdxBool GLI_xIsGliInit(void);
void GLI_vClearTransparentWorldSpritesList(void);
void GLI_vSetSinEffetBase(MTH_tdxReal xBase);
ACP_tdxBool GLI_DX8_fn_bLightReflectionTestCaps(void *p_vCaps);
ubiS32 GLI_DX8_fn_lGetPrecalculatedTextureSize(ubiS8 cBytesPerPixel, ubiS8 cNbLod, ubiS32 lWidth, ubiS32
    lHeight);
ubiS32 GLI_lGetLog2n(ubiS32 l);
void GLI_fn_vFreeTextureForBlit(void **p_pvTexture);
ubiS32 GLI_Material_fn_lGetTextureOp(GLI_tdstMaterial *p_stMat, ubiS32 lStage);
ubiS32 GLI_Material_fn_lSetTextureOp(GLI_tdstMaterial *p_stMat, ubiS32 lStage, ubiS32 lOp);
GLI_tdstTexture *GLI_Material_fn_stGetTexture(GLI_tdstMaterial *p_stMat, ubiS32 lStage);
void GLI_xSetMaterialType(GLI_tdstMaterial *p_stMat, ubiU32 ulType);
void GLI_vSetMaterialAsChromed(GLI_tdstMaterial *p_stMat, ubiS32 bChromed);
void GLI_fn_vApplyAddColorToMaterial(GLI_tdstMaterial *p_stMat);
void GLI_xSetMaterialTexture(GLI_tdstMaterial *p_stMat, GLI_tdstTexture *p_stTexture);
void GLI_xGetMaterialAmbientCoef(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor);
void GLI_xSetMaterialAmbientCoef(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor);
void GLI_xGetMaterialDiffuseCoef(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor);
void GLI_xSetMaterialDiffuseCoef(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor);
void GLI_xGetMaterialColor(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor);
void GLI_xSetMaterialColor(GLI_tdstMaterial *p_stMat, GEO_tdstColor *p_stColor);
ubiS16 GLI_xGetMaterialTextureScrollingCoef(GLI_tdstMaterial *p_stMat, ubiS32 lStage, ubiS32 *p_lMode,
    MTH_tdxReal *p_xU, MTH_tdxReal *p_xV);
MTH_tdxReal GLI_xSetMaterialTextureScrollingCoef(GLI_tdstMaterial *p_stMat, ubiS32 lStage, ubiS32 lUnused,
    MTH_tdxReal xU, MTH_tdxReal xV);
MTH_tdxReal GLI_xSetMaterialTextureDecalage(GLI_tdstMaterial *p_stMat, ubiS32 lStage, ubiS32 lApply, MTH_tdxReal
    xU, MTH_tdxReal xV);
MTH_tdxReal GLI_xSetMaterialTextureScrollingOnOff(GLI_tdstMaterial *p_stMat, ubiS32 lMode);
void GLI_vLockAnimatedTexture(GLI_tdstMaterial *p_stMat);
void GLI_vUnLockAnimatedTexture(GLI_tdstMaterial *p_stMat);
ubiS32 GLI_lGetMaterialNumberOfAnimatedTexture(GLI_tdstMaterial *p_stMat);
ubiS32 GLI_lGetCurrentAnimatedTextureNumber(GLI_tdstMaterial *p_stMat);
void GLI_fn_vOptimizeMultiTexture(GEO_tdstElementIndexedTriangles *p_stElement, MTH_tdxReal **d_p_xVertexUV);
void GLI_fn_vOptimizeMultiTextureForCharacters(GEO_tdstElementIndexedTriangles *p_stElement);
ubiS16 GLI_xGetLightState(GLI_tdstLight *p_stLight, ubiS32 *p_lOnOff);
void GLI_xSetLightState(GLI_tdstLight *p_stLight, ubiS32 lOnOff);
ubiS32 GLI_lGetLightType(GLI_tdstLight *p_stLight);
void GLI_vSetLightType(GLI_tdstLight *p_stLight, ubiU16 uwType);
ubiU8 GLI_ucGetObjectLighted(GLI_tdstLight *p_stLight);
void GLI_vSetObjectLighted(GLI_tdstLight *p_stLight, ubiU8 ucLighted);
void GLI_vGetLightAlphas(GLI_tdstLight *p_stLight, MTH_tdxReal *p_xLittleAlpha, MTH_tdxReal *p_xBigAlpha);
void GLI_vGetLightNearFar(GLI_tdstLight *p_stLight, MTH_tdxReal *p_xNear, MTH_tdxReal *p_xFar);
void GLI_vSetLightNearFar(GLI_tdstLight *p_stLight, MTH_tdxReal xNear, MTH_tdxReal xFar);
MTH_tdxReal GLI_fn_xFogGetFar(GLI_tdstLight *p_stLight);
MTH_tdxReal GLI_fn_xFogGetNear(GLI_tdstLight *p_stLight);
MTH_tdxReal GLI_fn_xFogGetInfinite(GLI_tdstLight *p_stLight);
MTH_tdxReal GLI_fn_xFogGetBlendNear(GLI_tdstLight *p_stLight);
MTH_tdxReal GLI_fn_xFogGetBlendFar(GLI_tdstLight *p_stLight);
void GLI_xGetLightColor(GLI_tdstLight *p_stLight, GEO_tdstColor *p_stColor);
void GLI_xSetLightColor(GLI_tdstLight *p_stLight, GEO_tdstColor *p_stColor);
void GLI_xGetLightBackgroundColor(GLI_tdstLight *p_stLight, GEO_tdstColor *p_stColor);
double GLI_xSetLightMatrix(GLI_tdstLight *p_stLight, MAT_tdstTransformation *p_stMatrix);
ACP_tdxBool GLI_bDoesLightAffectBV(GLI_tdstLight *p_stLight, MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius);
void GLI_fn_vSetCameraMirrorMode(GLI_tdstCamera *p_stCam, ubiU8 ucMirrored);
void GLI_xGetCameraAspectAndRatio(GLI_tdstCamera *p_stCam, MTH_tdxReal *p_xAspect, MTH_tdxReal *p_xRatio);
MTH_tdxReal GLI_xSetCameraAspectAndRatio(GLI_tdstCamera *p_stCam, MTH_tdxReal xAspect, MTH_tdxReal xRatio);
MTH_tdxReal GLI_xSetCameraRatio(GLI_tdstCamera *p_stCam, MTH_tdxReal xRatio);
MTH_tdxReal GLI_xSetCameraNearFar(GLI_tdstCamera *p_stCam, MTH_tdxReal xNear, MTH_tdxReal xFar);
double GLI_xGetCameraMatrix(GLI_tdstCamera *p_stCam, MAT_tdstTransformation *p_stMatrix);
double GLI_xSetCameraMatrix(GLI_tdstCamera *p_stCam, MAT_tdstTransformation *p_stMatrix);
void GLI_vCopyCamera(GLI_tdstCamera *p_stDst, GLI_tdstCamera *p_stSrc);
ACP_tdxBool GLI_bTestFaceOrientation(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stC,
    MTH3D_tdstVector *p_stDirection);
MTH_tdxReal GLI_xSerialProjection(GLI_tdstCamera *p_stCam, ubiS32 lNb, MTH4D_tdstVector *p_stIn,
    GLI_tdstAligned2DVector *p_stOut);
ubiS32 GLI_lGetVisualSetNumbertOfLOD(GEO_tdstVisualSet *p_stVisualSet);
void *GLI_hGetRLI(GEO_tdstVisualSet *p_stVisualSet, ubiU8 ucIndex);
void *GLI_hGetVisualSetGeometricForADistance(GEO_tdstVisualSet *p_stVisualSet, MTH_tdxReal xDistance);
void GLI_vGetVisualSetLOD(GEO_tdstVisualSet *p_stVisualSet, ubiS32 lLod, MTH_tdxReal *p_xThreshold,
    GEO_tdstGeometricObject **p_hObject);

ACP_tdxBool GLI_Material_IsSpriteGenerator(GLI_tdstMaterial *p_stMat);
ACP_tdxBool GLI_Material_Is3DSpriteGenerator(GLI_tdstMaterial *p_stMat);
ACP_tdxBool GLI_Material_IsAnimatedSpriteGenerator(GLI_tdstMaterial *p_stMat);

/* ==== Vague 2 : globales, appels =======================================================================
 * EN: ==== Wave 2: globals, calls =========================================================================== */

/* Structures de modules qui ne sont pas à GLI (vues partielles)
 * EN: Structures from modules that do not belong to GLI (partial views) */
typedef struct ISI_tdstColor ISI_tdstColor_GLI;                         /* défini dans src/isi/isi.h
                                                                         * EN: defined in src/isi/isi.h */
typedef struct FIL_tdstConcatFile_ FIL_tdstConcatFile;                  /* à déplacer dans src/fil
                                                                         * EN: to be moved to src/fil */

/* Jeu de lumières du pilote (8 au plus), 48 octets | EN: Driver light set (8 at most), 48 bytes */
#define GLI_C_lMaxLightsInSet 8
typedef struct GLI_tdstLightSet_ {
    ubiU8 ucNbLights;                        /* +0x00 */
    GLI_tdstLight *a_p_stLights[GLI_C_lMaxLightsInSet]; /* +0x04 */
    ubiU32 ulAmbientColor;                   /* +0x24 */
    MTH_tdxReal xGlobalAlpha;                /* +0x28 */
    ubiU32 ulDrawMask;                       /* +0x2c GLI_BIG_GLOBALS->ulDrawMask */
} GLI_tdstLightSet;
R3_CHECK_OFFSET(GLI_tdstLightSet, ulDrawMask, 0x2c);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GLI_tdstLightSet) == 0x30, "GLI_tdstLightSet");
#endif

/* Bloc de 256 jeux de lumières, chaînés | EN: Block of 256 light sets, chained */
#define GLI_C_lLightSetsPerBlock 256
typedef struct GLI_tdstLightSetBlock_ GLI_tdstLightSetBlock;
struct GLI_tdstLightSetBlock_ {
    GLI_tdstLightSet a_stSets[GLI_C_lLightSetsPerBlock]; /* +0x0000 */
    GLI_tdstLightSetBlock *p_stNext;         /* +0x3000 */
};
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GLI_tdstLightSetBlock) == 12292, "GLI_tdstLightSetBlock");
#endif

/* Bit de ulLightSetFlags : le jeu courant a servi, GLI_DRV_vBeginNewLightSet passe au suivant (supposé)
 * EN: ulLightSetFlags bit: the current set has been used, GLI_DRV_vBeginNewLightSet moves to the next (assumed) */
#define GLI_C_ulLightSetUsed 1
#define GLI_C_ulLightSetSent 2                  /* jeu courant déjà transmis au pilote (GLI_DX8_vUseCurrentLightSet)
                                                 * EN: current set already sent to the driver
                                                 * (GLI_DX8_vUseCurrentLightSet) */

/* Matrice Direct3D (lignes) | EN: Direct3D matrix (rows) */
typedef struct GLI_tdstD3DMatrix {
    float m[4][4];
} GLI_tdstD3DMatrix;

/* Bloc de matrices monde Direct3D enregistrées pendant une trame (GLI_DX8_vRegisterD3DWorldMatrix), chaînés
 * EN: Block of Direct3D world matrices recorded during a frame (GLI_DX8_vRegisterD3DWorldMatrix), chained */
#define GLI_C_lMatricesPerBlock 256
typedef struct GLI_tdstD3DMatrixBlock_ GLI_tdstD3DMatrixBlock;
struct GLI_tdstD3DMatrixBlock_ {
    GLI_tdstD3DMatrix a_stMatrices[GLI_C_lMatricesPerBlock]; /* +0x0000 */
    GLI_tdstD3DMatrixBlock *p_stNext;        /* +0x4000 */
};
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GLI_tdstD3DMatrixBlock) == 16388, "GLI_tdstD3DMatrixBlock");
#endif

/* Élément à dessiner mis en attente dans une liste de tri (172 octets, noms supposés ; GLI_v_AddNodeInList)
 * EN: Element to draw queued in a sort list (172 bytes, assumed names; GLI_v_AddNodeInList) */
typedef struct GLI_tdstZNode_ GLI_tdstZNode;
struct GLI_tdstZNode_ {
    ubiU32 ulZ;                              /* +0x00 */
    void *p_stIPO;                           /* +0x04 objet physique courant | EN: +0x04 current physical object */
    void *p_vObject;                         /* +0x08 élément à dessiner | EN: +0x08 element to draw */
    void *p_stGeometricObject;               /* +0x0c objet géométrique courant | EN: +0x0c current geometric object */
    GLI_tdstD3DMatrix *p_stWorldMatrix;      /* +0x10 matrice monde enregistrée | EN: +0x10 recorded world matrix */
    MAT_tdstTransformation stMatrix;         /* +0x14 copie de la matrice courante
                                              * EN: +0x14 copy of the current matrix */
    GLI_tdstLightSet *p_stLightSet;          /* +0x68 */
    ubiU8 a20_ucFogParams[20];               /* +0x6c copie des paramètres de brouillard (36 octets)
                                              * EN: +0x6c copy of the fog parameters (36 bytes) */
    MTH_tdxReal xFogFar;                     /* +0x80 -10001 sans brouillard (supposé)
                                              * EN: +0x80 -10001 without fog (assumed) */
    ubiU8 a12_ucFogParams[12];               /* +0x84 */
    void *p_stRLI;                           /* +0x90 éclairage précalculé | EN: +0x90 precomputed lighting */
    ubiU32 ulDrawMask;                       /* +0x94 */
    ubiS32 lFakeInstanceTexture;             /* +0x98 n° de l'image figée de la texture animée
                                              * (HIE_g_lFakeInstanceTexture)
                                              * EN: +0x98 number of the frozen frame of the animated texture
                                              * (HIE_g_lFakeInstanceTexture) */
    ubiS32 lFakeInstanceMaterial;            /* +0x9c matériau à texture animée, 0 : aucun
                                              * (HIE_g_lFakeInstanceMaterial)
                                              * EN: +0x9c material with animated texture, 0: none
                                              * (HIE_g_lFakeInstanceMaterial) */
    ubiS32 lType;                            /* +0xa0 */
    GLI_tdstZNode *p_stNextSorted;           /* +0xa4 liste triée par lSortKey croissante
                                              * EN: +0xa4 list sorted by increasing lSortKey */
    ubiS32 lSortKey;                         /* +0xa8 */
};
R3_CHECK_OFFSET(GLI_tdstZNode, p_stLightSet, 0x68);
R3_CHECK_OFFSET(GLI_tdstZNode, xFogFar, 0x80);
R3_CHECK_OFFSET(GLI_tdstZNode, lSortKey, 0xa8);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GLI_tdstZNode) == 172, "GLI_tdstZNode");
#endif

/* Bloc de 1024 éléments en attente, chaînés | EN: Block of 1024 queued elements, chained */
#define GLI_C_lZNodesPerBlock 1024
typedef struct GLI_tdstZNodeBlock_ GLI_tdstZNodeBlock;
struct GLI_tdstZNodeBlock_ {
    GLI_tdstZNode a_stNodes[GLI_C_lZNodesPerBlock]; /* +0x00000 */
    GLI_tdstZNodeBlock *p_stNext;            /* +0x2b000 */
};
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GLI_tdstZNodeBlock) == 0x2b004, "GLI_tdstZNodeBlock");
#endif

/* Liste de tri en Z (noms supposés d'après GLI_xClearViewingList et GLI_v_AddNodeInList)
 * EN: Z sort list (names assumed from GLI_xClearViewingList and GLI_v_AddNodeInList) */
typedef struct GLI_tdstZListe_ {
    GLI_tdstZNodeBlock stFirstNodeBlock;     /* +0x00000 */
    GLI_tdstZNodeBlock *p_stCurrentNodeBlock; /* +0x2b004 */
    GLI_tdstZNode *p_stCurrentNode;          /* +0x2b008 prochain élément libre | EN: +0x2b008 next free element */
    ubiU32 ulNbNodeBlocks;                   /* +0x2b00c blocs alloués en plus du premier
                                              * EN: +0x2b00c blocks allocated besides the first */
    ubiU32 ulCurrentNodeBlock;               /* +0x2b010 rang du bloc courant
                                              * EN: +0x2b010 rank of the current block */
    ubiU32 ulNbNodesInBlock;                 /* +0x2b014 éléments du bloc courant
                                              * EN: +0x2b014 elements of the current block */
    GLI_tdstD3DMatrixBlock stFirstMatrixBlock; /* +0x2b018 premier bloc de matrices monde
                                                * EN: +0x2b018 first block of world matrices */
    GLI_tdstD3DMatrixBlock *p_stCurrentMatrixBlock; /* +0x2f01c */
    GLI_tdstD3DMatrix *p_stCurrentMatrix;    /* +0x2f020 dernière matrice enregistrée (remis à la case qui précède
                                                le premier bloc)
                                                EN: +0x2f020 last matrix recorded (reset to the slot preceding
                                                the first block) */
    ubiU32 ulNbMatrixBlocks;                 /* +0x2f024 blocs alloués en plus du premier
                                              * EN: +0x2f024 blocks allocated besides the first */
    ubiU32 ulCurrentMatrixBlock;             /* +0x2f028 rang du bloc courant
                                              * EN: +0x2f028 rank of the current block */
    ubiU32 ulNbMatricesInBlock;              /* +0x2f02c matrices du bloc courant
                                              * EN: +0x2f02c matrices of the current block */
    GLI_tdstLightSetBlock stFirstLightSetBlock; /* +0x2f030 */
    GLI_tdstLightSetBlock *p_stCurrentLightSetBlock; /* +0x32034 */
    GLI_tdstLightSet *p_stCurrentLightSet;   /* +0x32038 */
    ubiU32 ulNbAllocatedLightSetBlocks;      /* +0x3203c blocs alloués en plus du premier
                                              * EN: +0x3203c blocks allocated besides the first */
    ubiU32 ulCurrentLightSetBlock;           /* +0x32040 rang du bloc courant
                                              * EN: +0x32040 rank of the current block */
    ubiU32 ulLightSetIndexInBlock;           /* +0x32044 */
    ubiU32 ulLightSetFlags;                  /* +0x32048 GLI_C_ulLightSetUsed… (remis à 128)
                                              * EN: +0x32048 GLI_C_ulLightSetUsed… (reset to 128) */
    ubiU32 ulNbEnabledD3DLights;             /* +0x3204c lumières Direct3D allumées par le dernier jeu envoyé
                                              * EN: +0x3204c Direct3D lights turned on by the last set sent */
    GLI_tdstZNode *p_stFirstSortedNode;      /* +0x32050 tête de la liste triée
                                              * EN: +0x32050 head of the sorted list */
} GLI_tdstZListe;
R3_CHECK_OFFSET(GLI_tdstZListe, p_stCurrentNodeBlock, 0x2b004);
R3_CHECK_OFFSET(GLI_tdstZListe, ulNbNodesInBlock, 0x2b014);
R3_CHECK_OFFSET(GLI_tdstZListe, p_stCurrentMatrixBlock, 0x2f01c);
R3_CHECK_OFFSET(GLI_tdstZListe, ulNbMatricesInBlock, 0x2f02c);
R3_CHECK_OFFSET(GLI_tdstZListe, stFirstLightSetBlock, 0x2f030);
R3_CHECK_OFFSET(GLI_tdstZListe, p_stCurrentLightSet, 0x32038);
R3_CHECK_OFFSET(GLI_tdstZListe, p_stFirstSortedNode, 0x32050);
R3_CHECK_OFFSET(GLI_tdstZListe, p_stCurrentLightSet, 0x32038);

/* Paramètres de brouillard (opaque ; GLI_DRV_vComputeFogEffect passe les grosses globales elles-mêmes)
 * EN: Fog parameters (opaque; GLI_DRV_vComputeFogEffect passes the big globals themselves) */
typedef struct tdstFogParams_ tdstFogParams;
/* Paramètres de brouillard (36 octets ; GLI_vSetFog2 les range dans une réserve circulaire, GLI_vSetFogParams les
 * transmet au pilote)
 * EN: Fog parameters (36 bytes; GLI_vSetFog2 stores them in a circular pool, GLI_vSetFogParams sends
 * them to the driver) */
struct tdstFogParams_ {
    MTH_tdxReal xNear;                       /* +0x00 début du brouillard | EN: +0x00 fog start */
    MTH_tdxReal xFar;                        /* +0x04 fin du brouillard | EN: +0x04 fog end */
    MTH_tdxReal xFarDistance;                /* +0x08 au-delà, les jeux visuels ne sont pas dessinés (supposé)
                                              * EN: +0x08 beyond this, visual sets are not drawn (assumed) */
    MTH_tdxReal xBlendNear;                  /* +0x0c densité proche, de 0 à 255
                                              * EN: +0x0c near density, from 0 to 255 */
    MTH_tdxReal xBlendFar;                   /* +0x10 densité lointaine, de 0 à 255
                                              * EN: +0x10 far density, from 0 to 255 */
    GEO_tdstColor stColor;                   /* +0x14 */
};
_Static_assert(sizeof(struct tdstFogParams_) == 36, "tdstFogParams");

/* Modificateur (volume dynamique) mémorisé pour le dessin (36 octets, noms supposés)
 * EN: Modifier (dynamic volume) stored for drawing (36 bytes, assumed names) */
#define GLI_C_lMaxModifiers 100
typedef struct GLI_tdstModifier_ {
    ubiU32 ulType;                           /* +0x00 */
    void *p_vData;                           /* +0x04 */
    MTH4D_tdstMatrix *p_stMatrixData;        /* +0x08 &p_stMatrix->stTransformMatrix */
    GEO_tdstGeometricObject *p_stObject;     /* +0x0c objet en cours | EN: +0x0c current object */
    ubiU32 ulNbVertices;                     /* +0x10 sommets du volume d'ombre | EN: +0x10 shadow volume vertices */
    ubiU32 ulNbTriangles;                    /* +0x14 */
    MTH3D_tdstVector *d_stVertices;          /* +0x18 */
    void *d_stTriangles;                     /* +0x1c GEO_tdstTripledIndex* */
    MAT_tdstTransformation *p_stMatrix;      /* +0x20 matrice de l'objet en cours
                                              * EN: +0x20 matrix of the current object */
} GLI_tdstModifier;
R3_CHECK_OFFSET(GLI_tdstModifier, p_stMatrix, 0x20);

/* Barres de vie (noms supposés) | EN: Health bars (assumed names) */
typedef struct GLI_tdstLifeBars_ {
    float a6_fParams[6];                     /* +0x00 position, taille, valeurs | EN: +0x00 position, size, values */
    GLI_tdstMaterial *p_stMaterial;          /* +0x18 */
} GLI_tdstLifeBars;
typedef struct GLI_tdstBigBossLifeBars_ {
    float a5_fParams[5];                     /* +0x00 */
    GLI_tdstMaterial *p_stMaterial;          /* +0x14 */
} GLI_tdstBigBossLifeBars;

/* Champs de GEO_tdstGeometricObject utilisés par le contour (dans le bourrage de geo.h, à y ajouter)
 * EN: GEO_tdstGeometricObject fields used by the outline (in geo.h padding, to be added there) */
#ifndef R3_NATIVE
typedef struct GLI_tdstGeometricObjectOutlineView {
    ubiU8 aUnknown0[0x3c];
    void *p_vOutlineEdges;                   /* +0x3c arêtes de l'objet (GLI_tdstEdge, calculées à la demande)
                                              * EN: +0x3c object edges (GLI_tdstEdge, computed on demand) */
    ubiS16 xNbOutlineEdges;                  /* +0x40 */
    ubiU8 bOutlineOn;                        /* +0x42 */
} GLI_tdstGeometricObjectOutlineView;
#else
/* Natif : les champs du contour sont ceux de GEO_tdstGeometricObject, aux décalages natifs
 * EN: Native: the outline fields are those of GEO_tdstGeometricObject, at the native offsets */
typedef GEO_tdstGeometricObject GLI_tdstGeometricObjectOutlineView;
#endif
R3_CHECK_OFFSET(GLI_tdstGeometricObjectOutlineView, bOutlineOn, 0x42);
#define GLI_M_OutlineView(p_stObj) ((GLI_tdstGeometricObjectOutlineView *)(p_stObj))

/* Sprite transparent du monde en attente de dessin (noms supposés)
 * EN: Transparent world sprite waiting to be drawn (assumed names) */
typedef struct GLI_tdstTransparentWorldSprite_ {
    ubiS8 cType;                             /* +0x00 GLI_C_cSprite… */
    ubiU8 aUnknown1[3];
    GLI_tdstMaterial *p_stMaterial;          /* +0x04 */
    float a3_fPoint[3];                      /* +0x08 (quad : premier sommet) | EN: +0x08 (quad: first vertex) */
    float a3_fPoint2[3];                     /* +0x14 taille X, taille Y (sprites) ou deuxième sommet (quad)
                                              * EN: +0x14 X size, Y size (sprites) or second vertex (quad) */
    float a3_fPoint3[3];                     /* +0x20 */
    float a3_fPoint4[3];                     /* +0x2c */
    ubiU32 ulColor;                          /* +0x38 */
} GLI_tdstTransparentWorldSprite;
R3_CHECK_OFFSET(GLI_tdstTransparentWorldSprite, ulColor, 0x38);
#define GLI_C_cSprite 0
#define GLI_C_cPlanarSprite 1
#define GLI_C_cOrthoPlanarSprite 2
#define GLI_C_cQuad 3

/* Description d'un sprite (vue partielle, noms supposés ; champs lus par GLI_vDrawIndexedSprite et l'envoi des
 * éléments « sprites »)
 * EN: Description of a sprite (partial view, assumed names; fields read by GLI_vDrawIndexedSprite and the sending of
 * "sprites" elements) */
typedef struct GLI_tdstSpriteDescView {
    ubiU8 aUnknown0[0x04];                   /* +0x00 (0x00010000 dans les données de fact_50)
                                              * EN: +0x00 (0x00010000 in the fact_50 data) */
    ubiS16 *p_xFlags;                        /* +0x04 GLI_C_xSprite… */
    void *p_vUnknown08;                      /* +0x08 relogé dans les données (mot nul visé) ; non lu ici
                                              * EN: +0x08 relocated in the data (zero word targeted); not read here */
    float *p_xSize;                          /* +0x0c demi-largeur, demi-hauteur (p_stCorner1 de la vue de geo.c)
                                              * EN: +0x0c half-width, half-height (p_stCorner1 of the geo.c view) */
    float *p_xCorner2;                       /* +0x10 deux réels (p_stCorner2, GEO_tdstSpriteShapeView de geo.c)
                                              * EN: +0x10 two floats (p_stCorner2, GEO_tdstSpriteShapeView of geo.c) */
    GLI_tdstMaterial **p_hVisualMaterial;    /* +0x14 matériau visuel : pointe sur le matériau
                                              * EN: +0x14 visual material: points to the material */
} GLI_tdstSpriteDescView;
R3_CHECK_OFFSET(GLI_tdstSpriteDescView, p_hVisualMaterial, 0x14);
#define GLI_C_xSpriteWhite 0x0001            /* *p_xFlags : sommets blancs (sinon couleur du matériau)
                                              * EN: *p_xFlags: white vertices (otherwise material color) */
#define GLI_C_xSpriteHidden 0x0004           /* *p_xFlags : sprite non dessiné | EN: *p_xFlags: sprite not drawn */

/* Sprite indexé d'un élément « sprites » (44 octets ; vue partielle, GEO_tdstIndexedSprite dans geo_int.h)
 * EN: Indexed sprite of a "sprites" element (44 bytes; partial view, GEO_tdstIndexedSprite in geo_int.h) */
typedef struct GLI_tdstIndexedSpriteView {
    GLI_tdstSpriteDescView *p_stSprite;      /* +0x00 (vague 7 : le matériau est lu à travers ce pointeur, et non
                                                à +0x14 du sprite indexé)
                                                EN: +0x00 (wave 7: the material is read through this pointer, and not
                                                at +0x14 of the indexed sprite) */
    ubiU8 aUnknown4[0x28 - 0x04];
    ubiS16 xCenterPoint;                     /* +0x28 point de l'objet où le sprite est placé
                                              * EN: +0x28 point of the object where the sprite is placed */
    ubiU8 aUnknown2a[0x2c - 0x2a];
} GLI_tdstIndexedSpriteView;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GLI_tdstIndexedSpriteView) == 0x2c, "GLI_tdstIndexedSpriteView");
#endif

/* GEO_tdstElementSprite (vue partielle, à déplacer dans src/geo)
 * EN: GEO_tdstElementSprite (partial view, to be moved to src/geo) */
typedef struct GLI_tdstElementSpriteView {
    GLI_tdstIndexedSpriteView *d_stListOfSprites; /* +0x00 */
    ubiS16 xNbSprites;                       /* +0x04 */
    ubiU8 aUnknown6[6];
    GEO_tdstGeometricObject *p_stObject;     /* +0x0c objet auquel appartient l'élément (supposé)
                                              * EN: +0x0c object the element belongs to (assumed) */
} GLI_tdstElementSpriteView;
R3_CHECK_OFFSET(GLI_tdstElementSpriteView, p_stObject, 0x0c);
#ifdef R3_NATIVE
/* Natif : GEO_tdstElementSprites est chargé à sa taille native (16 octets), sans place pour le pointeur que
 * l'original range en +0x0c (p_stObject : écrit à +16 en natif, hors de l'objet) ; il est gardé dans une table à
 * part (gli_v7.c)
 * EN: Native: GEO_tdstElementSprites is loaded at its native size (16 bytes), with no room for the pointer that
 * the original stores at +0x0c (p_stObject: written at +16 in native, outside the object); it is kept in a
 * separate table (gli_v7.c) */
void GLI_fn_vSetSpriteElementObject(GLI_tdstElementSpriteView *p_stElement, GEO_tdstGeometricObject *p_stObj);
GEO_tdstGeometricObject *GLI_fn_pGetSpriteElementObject(GLI_tdstElementSpriteView *p_stElement);
#endif


/* Attributs d'un périphérique d'affichage, copiés par GLD_bGetDeviceAttributes : src/gld/gld.h
 * EN: Attributes of a display device, copied by GLD_bGetDeviceAttributes: src/gld/gld.h */
typedef GLD_tdstDeviceAttributes GLI_tdstDeviceAttributesView;

/* Sommet du tampon de sommets 3D du pilote (position, couleur ARGB, coordonnées de texture)
 * EN: Vertex of the driver's 3D vertex buffer (position, ARGB color, texture coordinates) */
typedef struct GLI_tdstVertex3D {
    float fX, fY, fZ;                        /* +0x00 */
    ubiU32 ulColor;                          /* +0x0c */
    float fU, fV;                            /* +0x10 */
} GLI_tdstVertex3D;
_Static_assert(sizeof(GLI_tdstVertex3D) == 24, "GLI_tdstVertex3D");

/* Sommet transformé du tampon des sprites 2D (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1, 28 octets)
 * EN: Transformed vertex of the 2D sprite buffer (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1, 28 bytes) */
typedef struct GLI_tdstSpriteVertex_ {
    float fX, fY, fZ;                        /* +0x00 position à l'écran | EN: +0x00 screen position */
    float fRHW;                              /* +0x0c */
    ubiU32 ulColor;                          /* +0x10 ARGB */
    float fU, fV;                            /* +0x14 */
} GLI_tdstSpriteVertex;
_Static_assert(sizeof(GLI_tdstSpriteVertex) == 28, "GLI_tdstSpriteVertex");
#define GLI_C_ulSpriteVertexFVF 0x144u      /* D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1 */
#define GLI_C_ulMaxSpriteVertices 1000      /* capacité du tampon des sprites | EN: sprite buffer capacity */
/* Surface de copie (blit) : texture Direct3D et copie en mémoire de son image (noms supposés)
 * EN: Copy (blit) surface: Direct3D texture and in-memory copy of its image (assumed names) */
typedef struct GLI_tdstSurfaceForBlit_ {
    ubiU32 ulTextureWidth;                   /* +0x00 taille de la texture | EN: +0x00 texture size */
    ubiU32 ulTextureHeight;                  /* +0x04 */
    ubiU32 ulWidth;                          /* +0x08 taille de l'image en mémoire
                                              * EN: +0x08 size of the image in memory */
    ubiU32 ulHeight;                         /* +0x0c */
    ubiU32 ulBytesPerPixel;                  /* +0x10 4 ou 2 | EN: +0x10 4 or 2 */
    void *p_vBuffer;                         /* +0x14 image en mémoire | EN: +0x14 image in memory */
    IDirect3DTexture8 *p_stTexture;          /* +0x18 */
} GLI_tdstSurfaceForBlit;
R3_CHECK_OFFSET(GLI_tdstSurfaceForBlit, p_stTexture, 0x18);

/* Image capturée de l'écran (noms supposés) | EN: Image captured from the screen (assumed names) */
typedef struct GLI_tdstPicture_ {
    void *p_vData;                           /* +0x00 */
    ubiU8 ucUnknown4;                        /* +0x04 */
    ubiU8 ucBytesPerPixel;                   /* +0x05 */
    ubiU8 aUnknown6[2];
    ubiU32 ulWidth;                          /* +0x08 */
    ubiU32 ulHeight;                         /* +0x0c */
    ubiU32 ulFormat;                         /* +0x10 format des pixels en décimal (FIL_tdstPictureDesc_)
                                              * EN: +0x10 pixel format in decimal (FIL_tdstPictureDesc_) */
} GLI_tdstPicture;
R3_CHECK_OFFSET(GLI_tdstPicture, ulFormat, 0x10);


#define GLI_C_lMaxTextures 1024
#define GLI_C_ulNoTextureChannel 0xC0DE0005u    /* canal d'une case de texture libre
                                                 * EN: channel of a free texture slot */
#define GLI_C_ulTexCapsTGA 0x00008000u          /* texture chargée depuis un fichier TGA (supposé)
                                                 * EN: texture loaded from a TGA file (assumed) */

/* Arête : ses deux points (GLI_vComputeEdges) | EN: Edge: its two points (GLI_vComputeEdges) */
typedef struct GLI_tdstEdge_ {
    ubiS16 xA;                               /* +0x00 */
    ubiS16 xB;                               /* +0x02 */
} GLI_tdstEdge;
#define GLI_C_lMaxTmpEdges 40000            /* place réservée dans les grosses globales (non vérifiée par le code)
                                             * EN: space reserved in the big globals (not verified by the code) */

/* « Grosses globales » de GLI : une seule structure allouée, pointée par GLI_BIG_GLOBALS. Seuls les champs
 * utilisés sont nommés ; tout se trouve au-delà de +0x5a000 (le début est un tampon de sommets).
 * EN: GLI "big globals": a single allocated structure, pointed to by GLI_BIG_GLOBALS. Only the fields
 * used are named; everything lies beyond +0x5a000 (the start is a vertex buffer). */
typedef struct GLI_tdstInternalGlobalValues_ {
    GLD_tdstViewportAttributes *p_stCurrentViewport; /* +0x00 viewport en cours de dessin
                                                      * EN: +0x00 viewport being drawn */
    GEO_tdstGeometricObject *p_stCurrentObject; /* +0x04 objet en cours de dessin | EN: +0x04 object being drawn */
    ubiU32 ulDrawMask;                       /* +0x08 masque de dessin (supposé) | EN: +0x08 draw mask (assumed) */
    ubiU32 ulCurrentDrawMask;                /* +0x0c masque combiné avec le type du matériau (supposé)
                                              * EN: +0x0c mask combined with the material type (assumed) */
    ubiS32 lUnknown10;                       /* +0x10 -1 à l'initialisation | EN: +0x10 -1 at initialization */
    ubiU32 ulRenderFlags;                    /* +0x14 0x8000 : rendu transparent (supposé) ; remis à 0 avant une
                                                ombre dynamique
                                                EN: +0x14 0x8000: transparent rendering (assumed); reset to 0 before
                                                a
                                                dynamic shadow */
    MTH3D_tdstVector stCurrentObjectCenter;  /* +0x18 centre de l'objet courant (supposé)
                                              * EN: +0x18 center of the current object (assumed) */
    MTH_tdxReal xCurrentObjectRadius;        /* +0x24 rayon de l'objet courant (0 : pas de volume, supposé)
                                              * EN: +0x24 radius of the current object (0: no volume, assumed) */
    ubiU8 aUnknown28[0x29818 - 0x28];
    union {                                  /* +0x29818 zone de travail | EN: +0x29818 work area */
        GLI_tdstEdge a_stTmpEdges[GLI_C_lMaxTmpEdges]; /* arêtes en cours de calcul (GLI_vComputeEdges)
                                                        * EN: edges being computed (GLI_vComputeEdges) */
        struct {
            ubiS16 a_xShadowPointRemap[GLI_C_lMaxTmpEdges]; /* +0x29818 volume d'ombre : par point, 2 × n° de son
                                                               premier sommet (-1 : pas encore créé)
                                                               EN: +0x29818 shadow volume: per point, 2 × number of
                                                               its
                                                               first vertex (-1: not yet created) */
            ubiS16 a_xShadowFaces[GLI_C_lMaxTmpEdges];      /* +0x3d098 faces retenues (objets transparents : n° de
                                                               face et orientation, par paires)
                                                               EN: +0x3d098 faces kept (transparent objects: face
                                                               number
                                                               and orientation, in pairs) */
        };
    };
    GEO_tdstColor stLightsAmbientColor;      /* +0x50918 ambiante des lumières, pondère la diffuse (supposé)
                                              * EN: +0x50918 ambient of the lights, weights the diffuse (assumed) */
    ubiU8 a_ucShadowEdgeUse[GLI_C_lMaxTmpEdges]; /* +0x50928 volume d'ombre : par arête, nombre de faces retenues
                                                qui la bordent
                                                EN: +0x50928 shadow volume: per edge, number of kept faces
                                                bordering it */
    GEO_tdstColor stCurrentAmbient;          /* +0x5a568 couleurs du matériau courant, prêtes pour le pilote
                                              * EN: +0x5a568 colors of the current material, ready for the driver */
    GEO_tdstColor stCurrentDiffuse;          /* +0x5a578 */
    MTH_tdxReal *d_xRLILightMapU;            /* +0x5a588 coordonnées U de carte d'éclairage, objet suivant
                                              * EN: +0x5a588 lightmap U coordinates, next object */
    GLI_tdstTexture *p_stLightMap;           /* +0x5a58c */
    ubiU32 bLightMapSent;                    /* +0x5a590 passe de la carte d'éclairage faite ;
                                              * 0 au choix du matériau multitexture
                                              * EN: +0x5a590 lightmap pass done;
                                              * 0 on multitexture material selection */
    GLI_tdstTexture *p_stTexture5a594;       /* +0x5a594 texture (rôle inconnu) : pointeur relogé lu au curseur
                                                (PLD_fn_vLoadLevel, zone de transition)
                                                EN: +0x5a594 texture (role unknown): relocated pointer read at the
                                                cursor
                                                (PLD_fn_vLoadLevel, transition area) */
    MAT_tdstTransformation *p_stCameraMatrix; /* +0x5a598 &p_stCurrentCamera->stMatrix */
    MAT_tdstTransformation *p_stCurrentMatrix; /* +0x5a59c matrice de l'objet en cours (HIE_g_p_stCurrentMatrix)
                                                * EN: +0x5a59c matrix of the current object (HIE_g_p_stCurrentMatrix) */
    ubiU8 aUnknown5a5a0[0x5a648 - 0x5a5a0];
    GLI_tdstMaterial *p_stCurrentAnimatedMaterial; /* +0x5a648 matériau dont on rafraîchit la texture animée
                                                    * EN: +0x5a648 material whose animated texture is being refreshed */
    GLI_tdstCamera *p_stCurrentCamera;       /* +0x5a64c caméra du viewport en cours (remise à NULL par
                                                GLI_fn_vResetBigGlobalCamera)
                                                EN: +0x5a64c camera of the current viewport (reset to NULL by
                                                GLI_fn_vResetBigGlobalCamera) */
    ubiU32 ulUnknown5a650;                   /* +0x5a650 remis à 0 après le dessin d'un sprite du monde
                                              * EN: +0x5a650 reset to 0 after drawing a world sprite */
    ubiU8 aUnknown5a654[0x5a664 - 0x5a654];
    ubiU32 ulCurrentMaterialColor;           /* +0x5a664 couleur ARGB du matériau courant
                                              * EN: +0x5a664 ARGB color of the current material */
    GLI_tdstZListe *p_stZList;               /* +0x5a668 liste de tri en Z | EN: +0x5a668 Z sort list */
    GLI_tdstZListe *p_stZList2;              /* +0x5a66c deuxième liste (supposé)
                                              * EN: +0x5a66c second list (assumed) */
    GLI_tdstZListe *p_stZList3;              /* +0x5a670 troisième liste (supposé)
                                              * EN: +0x5a670 third list (assumed) */
    GLI_tdstD3DMatrix stSpriteMatrix;        /* +0x5a674 matrice des sprites indexés opaques : matrice monde de
                                                l'objet, puis translation de chaque sprite
                                                EN: +0x5a674 matrix of opaque indexed sprites: world matrix of
                                                the object, then translation of each sprite */
    tdstFogParams *p_stFogParams;            /* +0x5a6b4 paramètres de brouillard demandés
                                              * EN: +0x5a6b4 requested fog parameters */
    tdstFogParams *p_stAppliedFogParams;     /* +0x5a6b8 derniers paramètres transmis au pilote
                                              * EN: +0x5a6b8 last parameters sent to the driver */
    ubiS32 bFogIsOn;                         /* +0x5a6bc */
    ubiS32 bTextureWithAlpha;                /* +0x5a6c0 (supposé) | EN: +0x5a6c0 (assumed) */
    ubiS32 lDrawMirrorMode;                  /* +0x5a6c4 0 ou 3 | EN: +0x5a6c4 0 or 3 */
    ubiU32 ulUnknown5a6c8;                   /* +0x5a6c8 0 à l'initialisation | EN: +0x5a6c8 0 at initialization */
    ubiS32 bSinusEffectOn;                   /* +0x5a6cc choisit la base de l'effet sinusoïdal (supposé)
                                              * EN: +0x5a6cc chooses the base of the sine effect (assumed) */
    MTH_tdxReal xGlobalAlpha;                /* +0x5a6d0 alpha global, entre 0 et 1
                                              * EN: +0x5a6d0 global alpha, between 0 and 1 */
    ubiU32 ulModifierIntensity;              /* +0x5a6d4 */
    ubiU32 ulModifierIntensity2;             /* +0x5a6d8 second paramètre (rôle inconnu)
                                              * EN: +0x5a6d8 second parameter (role unknown) */
    ubiS16 xCurrentElementIndex;             /* +0x5a6dc */
    ubiU32 ulSFXOptions;                     /* +0x5a6e0 bits d'options d'effets | EN: +0x5a6e0 effect option bits */
    ubiU32 ulSFXCaps;                        /* +0x5a6e4 effets disponibles (supposé)
                                              * EN: +0x5a6e4 available effects (assumed) */
} GLI_tdstInternalGlobalValues;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(GLI_tdstInternalGlobalValues) == 0x5a6e8, "GLI_tdstInternalGlobalValues (taille allouée par GLI_xInitGli)");
#endif
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, a_stTmpEdges, 0x29818);
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, a_xShadowFaces, 0x3d098);
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, a_ucShadowEdgeUse, 0x50928);
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, stLightsAmbientColor, 0x50918);
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, stCurrentAmbient, 0x5a568);
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, d_xRLILightMapU, 0x5a588);
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, ulCurrentMaterialColor, 0x5a664);
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, p_stCurrentCamera, 0x5a64c);
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, bTextureWithAlpha, 0x5a6c0);
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, bFogIsOn, 0x5a6bc);
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, stSpriteMatrix, 0x5a674);
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, xGlobalAlpha, 0x5a6d0);
R3_CHECK_OFFSET(GLI_tdstInternalGlobalValues, xCurrentElementIndex, 0x5a6dc);

/* GUID (identifiant d'adaptateur Direct3D) | EN: GUID (Direct3D adapter identifier) */
typedef struct GLI_tdstGUID_ {
    ubiU32 ulData1;                          /* +0x00 */
    ubiU16 uwData2;                          /* +0x04 */
    ubiU16 uwData3;                          /* +0x06 */
    ubiU8 a8_ucData4[8];                     /* +0x08 */
} GLI_tdstGUID;

/* Réglages du pilote d'affichage (structure globale, noms supposés)
 * EN: Display driver settings (global structure, assumed names) */
typedef struct GLI_tdstDisplayModeConfig_ {
    ubiU8 bWantedFullScreen;                 /* +0x00 mode réglé dans les préférences (GLI_fnv_SetModeByString)
                                              * EN: +0x00 mode set in the preferences (GLI_fnv_SetModeByString) */
    ubiU8 aUnknown01[0x04 - 0x01];
    ubiS32 lWantedWidth;                     /* +0x04 lu par GLI_fn_hInitialize3DEnvironment en fenêtre
                                              * EN: +0x04 read by GLI_fn_hInitialize3DEnvironment in windowed mode */
    ubiS32 lWantedHeight;                    /* +0x08 */
    ubiS32 lWantedBPP;                       /* +0x0c */
    ubiU8 bFullScreen;                       /* +0x10 */
    ubiS32 lWidth;                           /* +0x14 */
    ubiS32 lHeight;                          /* +0x18 */
    ubiS32 lBPP;                             /* +0x1c bits par pixel | EN: +0x1c bits per pixel */
    ubiS32 lAdapter;                         /* +0x20 */
    ubiU8 bTnLWanted;                        /* +0x24 */
    ubiU8 bCompressTexture;                  /* +0x25 */
    ubiU8 bTriLinearWanted;                  /* +0x26 */
    ubiU8 aUnknown27[0x30 - 0x27];
    GLI_tdstGUID stAdapterIdentifier;        /* +0x30 identifiant de l'adaptateur (GUID)
                                              * EN: +0x30 adapter identifier (GUID) */
    ubiU8 aUnknown40[0x44 - 0x40];
} GLI_tdstDisplayModeConfig;
R3_CHECK_OFFSET(GLI_tdstDisplayModeConfig, lAdapter, 0x20);
R3_CHECK_OFFSET(GLI_tdstDisplayModeConfig, lWantedBPP, 0x0c);
R3_CHECK_OFFSET(GLI_tdstDisplayModeConfig, stAdapterIdentifier, 0x30);
_Static_assert(sizeof(GLI_tdstDisplayModeConfig) == 0x44, "GLI_tdstDisplayModeConfig : 68 octets");
R3_CHECK_OFFSET(GLI_tdstDisplayModeConfig, bTriLinearWanted, 0x26);

#define GLI_C_lMaxLightsInViewport 50
#define GLI_C_lDrawMirrorOn 3

extern GLI_tdstInternalGlobalValues *GLI_BIG_GLOBALS;
extern GLI_tdstDisplayModeConfig GLI_g_stDisplayModeConfig;
extern ubiS32 GLI_g_lNbLightsInViewport;
extern GLI_tdstLight *GLI_g_a_p_stLightsInViewport[];
extern ubiU8 GLI_g_a_ucLightActivityForChar[];
extern ubiU8 GLI_g_bSendingACharacter;
extern ISI_tdstColor_GLI *GLI_g_p_stRLIForNextObject;
extern ubiU32 GLI_g_ulTEXCurrentMemoryChannel;
extern ubiU32 GLI_g_ulInstantFadeInParam;
extern ubiU32 GLI_g_ulInstantFadeInCounter;
extern char GLI_g_szPathOfTexture[];
extern ubiU8 GLI_g_ucDynShadowState;
extern ubiU8 GLI_g_ucOutlineMode;
extern ubiU32 GLI_g_ulOutlineColor;
extern MTH_tdxReal GLI_g_xOutlineWidth;
extern MTH_tdxReal GLI_g_xSinusPreMultiplierX;
extern MTH_tdxReal GLI_g_xSinusPreMultiplierY;
extern MTH_tdxReal GLI_g_xSinusPreMultiplierZ;
extern MTH3D_tdstVector GLI_g_stSinusAmplitude;
extern ubiS32 GLI_g_a3_lSinusFreqRLI[3];
extern ubiS32 GLI_g_a3_lSinusFreqMesh[3];
extern ubiU8 GLI_g_ucSinusEffectFlag;
extern ubiU8 GLI_g_ucSinusEffectState;
extern void *GLI_g_hTextureForRendering;
extern GLI_tdstPicture GLI_g_stPicture;
extern ubiU32 GLI_g_ulTextReadNbTextures;
extern MTH_tdxReal GLI_g_xFrameLengthScale;
extern GLI_tdstVertex3D *GLI_g_d_stVB3D;
extern ubiS32 GLI_g_lNbVerticesInVB3D;
extern MTH_tdxReal GLI_g_xMaterialColorOffset;
extern GLI_tdstCamera *GLI_g_p_stLastViewportCamera;
extern MTH3D_tdstVector GLI_g_stShadowDirection;
extern MTH3D_tdstVector GLI_g_stLocalShadowDirection;
extern MTH4D_tdstVector GLI_g_stLocalShadowDirection4D;
extern MTH3D_tdstVector GLI_g_stLocalShadowExtrusion;
extern MTH_tdxReal GLI_g_xShadowExtrusionLength;
extern ubiU32 GLI_g_ulShadowOpaqueFlag;
extern ubiU8 GLI_g_bDrawingWorldSprite;
extern ubiU8 GLI_g_bWorldSpriteFlag;
extern ubiU8 GLI_g_ucWorldSpriteResult;
extern MTH_tdxReal GLI_g_xWorldSpriteParam;
extern ubiU8 GLI_g_bShadowVolumeDisabled;
extern GLI_tdstLight GLI_g_stInternalAmbientLight;
extern GLI_tdstLight GLI_g_stInternalParallelLight;
extern MTH_tdxReal GLI_g_xSinEffetBaseOff;
extern MTH_tdxReal GLI_g_a64_xSinusTable[];
extern MTH_tdxReal GLI_g_xSinusTime;
extern MTH3D_tdstVector GLI_g_stSinusSpeed;
extern MTH3D_tdstVector GLI_g_stSinusPhaseRLI;
extern MTH3D_tdstVector GLI_g_stSinusPhase;
extern MTH_tdxReal GLI_g_xSavedSinusTime;
extern ubiU8 GLI_g_ucSavedSinusEffectFlag;
extern ubiU8 GLI_g_ucSavedSinusEffectState;
extern MTH3D_tdstVector GLI_g_stSavedSinusSpeed;
extern MTH3D_tdstVector GLI_g_stSavedSinusAmplitude;
extern ubiS32 GLI_g_a3_lSavedSinusFreqRLI[3];
extern MTH3D_tdstVector GLI_g_stSavedSinusPhaseRLI;
extern ubiU8 GLI_g_a_ucDownloadBuffer[];
extern ubiS32 GLI_g_a3_lSavedSinusFreqMesh[3];
extern MTH3D_tdstVector GLI_g_stSavedSinusPhase;
extern void **GLI_g_d_p_vTransitionObjectsParams;
extern ubiS32 GLI_g_lMatrixStackIndex;
extern MAT_tdstTransformation GLI_g_a_stMatrixStack[];
extern MAT_tdstTransformation *GLI_g_p_stCurrentStackMatrix;
extern MAT_tdstTransformation GLI_g_stInvertedCameraMatrix;
extern MTH4D_tdstVector GLI_g_stAGOCameraAxisX;
extern MTH4D_tdstVector GLI_g_stAGOCameraAxisY;
extern GEO_tdstGeometricObject **GLI_g_d_p_stGeometricArray;
extern ubiS32 GLI_g_lNbGeometricInArray;
extern ubiU8 *GLI_g_d_ucGeometricArrayFlags;
extern MTH_tdxReal GLI_g_xFadeValue;
extern MTH_tdxReal GLI_g_xFadeSpeed;
extern MTH_tdxReal GLI_g_xFadeStartValue;
extern MTH_tdxReal GLI_g_xFadeStartTime;
extern ubiU32 GLI_g_ulFadeColor;
extern MTH_tdxReal GLI_g_xCurrentTime;
extern GLI_tdstMaterial *GLI_g_p_stDefaultMaterial;
extern ubiU32 GLI_g_ulNbAGOLights;
extern GLI_tdstLight GLI_g_a_stAGOLights[];
extern ubiS32 GLI_g_lNbTransitionObjects;
extern GEO_tdstGeometricObject **GLI_g_d_p_stTransitionObjects;
extern ubiU8 *GLI_g_d_ucTransitionObjectsFlags;
extern void *GLI_g_p_stCurrentIPO;
extern MAT_tdstTransformation *HIE_g_p_stCurrentMatrix;
extern GLI_tdstMaterial *GLI_g_p_stShadowMaterial;
extern ubiS32 GLI_g_lTexelFieldSize;
extern void *GLI_g_p_vTexelField;
extern ubiS32 GLI_g_lNbLoadedTextures;
extern ubiS32 GLI_g_lTextureDownloadParam;
extern ubiU32 GLI_g_a_ulTextureChannel[];
extern GLI_tdstTexture *GLI_g_a_p_stTextures[];
extern ubiU32 GLI_g_ulBigBossLifeBarsAlpha;
extern ubiU32 GLI_g_ulLifeBarsAlpha;
extern GLI_tdstBigBossLifeBars GLI_g_stBigBossLifeBars;
extern GLI_tdstLifeBars GLI_g_stLifeBars;
extern ubiU32 GLI_g_ulNbModifiers;
extern GLI_tdstModifier GLI_g_a_stModifiers[];
extern ubiU32 GLI_g_ulModifierIntensity;
extern ubiU8 GLI_g_bStencilAvailable;
extern ubiU32 GLI_g_ulDynShadowCounter1;
extern ubiU32 GLI_g_ulNbShadowFaces;
extern ubiU32 GLI_g_ulDynShadowCounter3;
extern ubiU32 GLI_g_ulDynShadowCounter4;
extern void *GLI_g_p_stVertexBufferForShadowVol;
extern void *GLI_g_p_stIndexBufferForShadowVol;
extern MTH_tdxReal GLI_g_xCyclingTexturesLastDT;
extern MTH_tdxReal GLI_g_xCyclingTexturesTime;
extern ubiU32 GLI_g_ulCyclingTexturesFrame;
extern FIL_tdstConcatFile *GLI_g_p_stBigFileTextures;
extern ubiS32 GLI_g_bDriverIsOpen;

/* ---- Fonctions de la vague 2 (section « Vague 2 » de gli.c) ----
 * EN: ---- Wave 2 functions ("Wave 2" section of gli.c) ---- */
void GLI_fn_vResetBigGlobalCamera(void);
void GLI_fn_vDrawMirror(ubiS32 bDraw);
void GLI_fn_vSetLightMap(GLI_tdstTexture *p_stTexture);
void GLI_xSetRLILightMapUForNextObjectToDraw(MTH_tdxReal *d_xU);
void GLI_fn_vResetGliBigGlobalCurrentElementIndex(void);
void GLI_vFogOn(void);
void GLI_vFogOff(void);
float GLI_fGetGlobalAlpha_Normalized(void);
float GLI_vGetGlobalAlpha(void);
ubiS32 GLI_fn_lDisplayModeBPP(void);
ubiS32 GLI_fn_lDisplayModeHeight(void);
ubiS32 GLI_fn_lDisplayModeWidth(void);
ubiS32 GLI_fn_lIsFullScreenMode(void);
void GLI_fn_vSetCompressTexture(ubiS32 lCompress);
void GLI_fn_vSetAdapter(ubiS32 lAdapter);
void GLI_fn_vSetTriLinearWanted(ubiU8 bWanted);
void GLI_fn_vSetTnLWanted(ubiU8 bWanted);
void GLI_DRV_vCloseDriver(void);
void GLI_vAddLightToViewport(GLD_tdstViewportAttributes *p_stVpt, GLI_tdstLight *p_stLight);
void GLI_xSetViewportLightsOnOff(ubiU8 ucOnOff);
void GLI_vClearListOfLightInViewport(GLD_tdstViewportAttributes *p_stVpt);
void GLI_vPopLightsInViewport(GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulNb);
void GLI_vSetLightActivityForChar(ubiS32 lLight, ubiU8 ucActive);
void GLI_TEX_vSignalCurrentMemoryChannel(ubiU8 ucChannel);
void GLI_vSignalCurrentMemoryChannel(ubiU8 ucChannel);
ubiU8 GLI_GetSendingACharacter(void);
void GLI_vSetSendingACharacter(ubiU8 bSending);
void GLI_xSetRLIForNextObjectToDraw(ISI_tdstColor_GLI *p_stRLI, GEO_tdstGeometricObject *p_stObj);
void GLI_fn_vInitInstantFadeIn(ubiU32 ulParam);
char *GLI_fn_szGetPathOfTexture(void);
void GLI_vSetDynShadowState(ubiU8 ucState);
void *GLI_fn_hGetTextureForRendering(void);
void GLI_vSetOutlineMode(ubiU8 ucMode, ubiU32 ulColor, float fWidth);
void GLI_vDesinitBigBossLifeBars(void);
void GLI_vDesinitLifeBars(void);
void GLI_fn_vSetSinusPreMultiplier(MTH_tdxReal xX, MTH_tdxReal xY, MTH_tdxReal xZ);
MTH3D_tdstVector *GLI_fn_SinusEffect_vSetAmplitude(MTH3D_tdstVector *p_stAmplitude);
void GLI_fn_SinusEffect_vSetFreqRLI(ubiS32 lX, ubiS32 lY, ubiS32 lZ);
void GLI_fn_SinusEffect_vSetFreqMesh(ubiS32 lX, ubiS32 lY, ubiS32 lZ);
ubiS8 GLI_fn_SinusEffect_cIsSecondViewportAffected(void);
ubiU8 GLI_fn_SinusEffect_vGetFlag(void);
ubiU8 GLI_fn_SinusEffect_vGetState(void);
void GLI_vFreeTemporaryTexture(GLI_tdstTexture *p_stTexture);
void GLI_xDeleteMaterial(GLI_tdstMaterial *p_stMat);
void GLI_vReleasePicture(void);
void GLI_fn_vCloseBigFileTextures(void);
void GLI_vDisplayWorldTriangle(GLD_tdstViewportAttributes *p_stVpt, float (*a3_xPoints)[3], float (*a2_xUV)[2], void *p_vMaterial);
void GLI_vApplyChangesToObjectVertices(GEO_tdstGeometricObject *p_stObj, ubiU8 ucFlags);
void GLI_xSendObjectToViewportWithLightsFlag(GLD_tdstViewportAttributes *p_stVpt, GEO_tdstGeometricObject *p_stObj, ubiS32 lDrawMask, ubiU32 ulFlags);
void GLI_vCloseGli(void);
void GLI_vSetSFXOption(ubiU32 ulOptions, ubiS32 bSet);
void GLI_DRV_vComputeFogEffect(void);
void GLI_vSetGlobalAlpha_Normalized(float fAlpha);
void GLI_vSetGlobalAlpha(float fAlpha);
ubiS32 GLI_xRefreshAnimatedTextureIfNeeded(GLI_tdstMaterial *p_stMat);
void GLI_fn_vDeleteVertexBufferForShadowVol(void);
void GLI_DX8_vAddLightInCurrentLightSet(GLI_tdstLight *p_stLight);
void GLI_DX8_vSetAmbientInCurrentLightSet(ubiU32 ulColor);
void GLI_v_AddNodeInZList(void *p_vNode, ubiU32 ulZ, ubiS32 lType);
ACP_tdxBool GLI_fn_bAddModifierInList(void *p_vData, ubiU32 ulType);
void GLI_fn_vReInitDynamicShadows(void);
void GLI_TEX_vKillMemoryChannel(ubiU8 ucChannel);
void *GLI_hComputeBlendRLI(GEO_tdstVisualSet *p_stVisualSet, ubiU8 ucRLI1, ubiU8 ucRLI2, ubiS16 xLevel, float fBlend);
void GLI_xGetViewportCamera(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera **p_p_stCam);
void GLI_vRefreshAllCyclingTextures(float fDT);
void GLI_vAddInternalLightToViewport(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stAmbient, MTH3D_tdstVector *p_stDirection, MTH3D_tdstVector *p_stColor);
void GLI_DRV_vFreeVertexBuffersForElementsInObject(GEO_tdstGeometricObject *p_stObj, ubiS32 lParam);
void GLI_fn_vApplyChangesToObjectVerticesAndUvs(GEO_tdstGeometricObject *p_stObj);
void GLI_vCreateVertexBufferForRealTimeComputedGeometricObject(GEO_tdstGeometricObject *p_stObj);
ubiS32 GLI_fn_vInitGeometricObjectFromArray(GEO_tdstGeometricObject *p_stObj, void *p_vArray, ubiS32 lParam1, ubiS32 lParam2);
ACP_tdxBool GLI_fn_bIsObjectInTransitionBloc(GEO_tdstGeometricObject *p_stObj);
void GLI_vSendAGOLightsToViewport(GLD_tdstViewportAttributes *p_stVpt);
void GLI_vDrawOutline(void);
void GLI_fn_vInitDynamicShadows(void);
void GLI_vDrawVisualSetDynamicShadow(GEO_tdstVisualSet *p_stVisualSet);
void GLI_vTakePicture(void);
void GLI_fn_vUnallocAllTextures(void);
void GLI_vIniTextRead(void);
ubiS32 GLI_lComputeTexturesSizeInChannel(ubiU8 ucChannel);
ubiU32 GLI_ulLoadTextureInTexelField(GLI_tdstTexture *p_stTex, ubiS32 *p_lTexelField, ubiS32 lUnused);
void GLI_vReloadTextures(void);
void GLI_xInitMatrixStack(void);
void GLI_vPrepareDisplayingAGOs(GLD_tdstViewportAttributes *p_stVpt);
void GLI_fn_vHandleArrayOfGeometricBeforeEndingPart2(void);
void GLI_vDoCompleteFade(ubiS32 bFadeIn, float *a3_fRGB, float fDuration);
void GLI_vDisplayFrame(float *a2_fTopLeft, float *a2_fBottomRight, float fAlpha, GLD_tdstViewportAttributes *p_stVpt);
void GLI_fn_vDrawAllDynamicModifierVolumes(ubiU8 bCompute);
MTH_tdxReal GLI_xCreateCamera(GLI_tdstCamera **p_p_stCam, ubiS32 lMode);
void GLI_vSetCurrentAnimatedTextureNumber(GLI_tdstMaterial *p_stMat, ubiS32 lNumber);
void GLI_vSinusEffetOn3DVertex(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc);
void GLI_vSinusEffetOn3DVertexWithAttenuation(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc, MTH_tdxReal xAttenuation);
void GLI_vSaveSinusContext(void);
void GLI_vRestoreSinusContext(void);
MTH_tdxReal GLI_xCreateLight(GLI_tdstLight **p_p_stLight, ubiS32 lType);
void GLI_vStoreLightForInit(GLI_tdstLight *p_stLight, ubiU16 uwFlags);
void GLI_vRemoveLightForInit(GLI_tdstLight *p_stLight, ubiU16 uwFlags);
GEO_tdstVisualSet *GLI_p_stCreateTMPVisualSet(ubiS32 lNb);
void GLI_fn_vUnallocTextureInChannel(ubiU8 ucChannel);
void GLI_fn_vHandleArrayOfGeometricAfterLoading(void);
void GLI_xClearViewingList(void);
ubiS32 GLI_lGetBigestSizeOfTexture(void);
ubiS32 GLI_lGetBigestSizeOfTextureInChannel(ubiU8 ucChannel);
void GLI_vComputeTexturesInChannel(ubiU8 ucChannel);
ACP_tdxBool GLI_DRV_bCreateVertexBuffersForElementsInObject(GEO_tdstGeometricObject *p_stObj, void *p_vParam);
void GLI_DRV_vBeginNewLightSet(void);
MTH_tdxReal GLI_fGetAttenuationFromSphericalLight(GLI_tdstLight *p_stLight, GEO_tdstGeometricObject *p_stObj);
void GLI_vUpdateEffectData(ubiU32 ulDT);
/* Les tracés de sprites du monde suivants rendent GLI_g_ucWorldSpriteResult (lbz r3 en fin de fonction ; testé par
 * AGO_vDisplayPart : non nul, la particule meurt)
 * EN: The following world sprite draws return GLI_g_ucWorldSpriteResult (lbz r3 at function end; tested by
 * AGO_vDisplayPart: nonzero, the particle dies) */
ubiU8 GLI_vDrawWorldSprite(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY, GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam);
ubiU8 GLI_vDrawWorldPlanarSprite(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY, GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam);
ubiU8 GLI_vDrawWorldOrthoPlanarSprite(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY, GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam, MTH3D_tdstVector *p_stAxis1, MTH3D_tdstVector *p_stAxis2);
ubiU8 GLI_vDrawWorldSpriteWithUVs(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY, float xU0, float xV0, float xU1, float xV1, GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam);
void GLI_vDrawWorldSemiLookatSprite(float *p_fStart, float *p_fEnd, void *p_vMaterial, float fSize, GLD_tdstViewportAttributes *p_stVpt, float fParam, ubiS32 lDoubleQuad, float xStartAlpha, float xEndAlpha);
void GLI_vDrawWorldTwoTrianglesWithUVs(GLD_tdstViewportAttributes *p_stVpt, float *p_fA1, float *p_fB1, float *p_fC1, float xU1, float xV1, float xU2, float xV2, float *p_fA2, float *p_fB2, float *p_fC2, float xU3, float xV3, float xU4, float xV4, void *p_vMaterial);
void GLI_vDrawWorldSpriteColor(float *p_fPoint, void *p_vMaterial, float fSizeX, float fSizeY, GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulParam, ubiU32 ulColor);
void GLI_vDrawTransparentWorldSprites(GLI_tdstTransparentWorldSprite *p_stSprite);
void GLI_vDoMaterialSelectionForSpriteGenerator(void);
void GLI_fn_vDisplayShadowVolume(GLD_tdstViewportAttributes *p_stVpt);
void GLI_fn_vDoInstantFadeIn(void);
void GLI_vGet3DVertexFromScreenPos(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stOut, float xX, float xY, float xZ);
void GLI_fn_vSendTransparentSpriteElement(GLI_tdstElementSpriteView *p_stElement);
void GLI_vDrawDynamicShadow(void);
ubiU32 GLI_DX8_ulNbOfDifferentPointsForVB(GEO_tdstElementIndexedTriangles *p_stElement);
ubiS16 GLI_xAdjustCameraToViewport(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera *p_stCam);
ubiS16 GLI_xSetViewportCamera(ubiS16 hDev, ubiS16 hVpt, GLI_tdstCamera *p_stCam);
void GLI_vDoMaterialSelection(void);
void GLI_DRV_vDoMultiTextureSelection(ubiU32 ulMode);
void GLI_vDrawWorldSpriteNow(float *p_fPoint, float fSizeX, float fSizeY, GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulColor);
void GLI_vDrawWorldSpriteColorNow(float *p_fPoint, float fSizeX, float fSizeY, GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulColor);
ubiU8 GLI_vDrawWorldSpriteWithUVAnimation(GLI_tdstMaterial *p_stMat, MTH3D_tdstVector *p_stPoint, float fSizeX, float fSizeY, float xStartTime);
ACP_tdxBool GLI_vAdjustCameraToMirror(GEO_tdstGeometricObject *p_stObj, MAT_tdstTransformation *p_stObjMatrix, MAT_tdstTransformation *p_stCamMatrix, GLI_tdstCamera *p_stCam, GLD_tdstViewportAttributes *p_stVpt, ubiS32 lMode);
MTH_tdxReal GLI_xSerialLinearOp(ubiS32 lNb, MTH3D_tdstVector *p_stIn, MTH4D_tdstVector *p_stOut, MAT_tdstTransformation *p_stMatrix);
/* ---- fin des fonctions de la vague 2 ---- | EN: ---- end of wave 2 functions ---- */

/* ---- Fonctions d'autres modules pas encore recompilées --------------------------------------------
 * EN: ---- Functions of other modules not yet rewritten ------------------------------------------------- */
void HMU_fn_vFree(void **p_pvPointer, ubiU8 ucChannel);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
void FIL_fn_vCloseConcatFile(FIL_tdstConcatFile **p_p_stFile);

/* ---- Fonctions GLI pas encore recompilées ---------------------------------------------------------
 * EN: ---- GLI functions not yet rewritten -------------------------------------------------------------- */
ubiU32 GLI_fn_hRelease3DEnvironment(void);
void GLI_DX8_vDisplayWorldTriangle(GLD_tdstViewportAttributes *p_stVpt, float (*a3_xPoints)[3],
    float (*a2_xUV)[2], void *p_vMaterial);
void GLI_DX8_vApplyChangesToVerticesOfObject(GEO_tdstGeometricObject *p_stObj, ubiU8 ucFlags);
void GLI_fn_vReleaseTextureForBlit(void);
void GLI_vSetFogParams(tdstFogParams *p_stFogParams);
void GLI_xRefreshAnimatedTexture(GLI_tdstMaterial *p_stMat);
void GLI_DX8_vFreeVertexBufferForShadowVol(void *p_stVertexBuffer);
void GLI_DX8_vFreeIndexBufferForShadowVol(IDirect3DIndexBuffer8 *p_stIndexBuffer);
void GLI_v_AddNodeInList(void *p_vNode, ubiU32 ulZ, GLI_tdstZListe *p_stList, ubiS32 lType);
void GLI_fn_vClearStencilBuffer(void);
void GLI_DRV_vUnLoadTexturesInChannel(ubiU8 ucChannel);
void *ISI_hComputeBlendRLI(void *hRLI1, void *hRLI2, ubiS16 xLevel, float fBlend);
ACP_tdxBool GLD_bGetViewportAttributes(ubiS16 hDev, ubiS16 hVpt, GLD_tdstViewportAttributes *p_stVpt);
void GLD_vGetBackBufferInStretched24BitsAA(ubiS16 hDev, ubiS16 hVpt, ubiU32 ulWidth, ubiU32 ulHeight,
    ubiU8 *p_ucBuffer);
void GLI_DX8_vFreeVertexBufferForIndexedTriangleElement(GEO_tdstGeometricObject *p_stObj, ubiS16 xElement,
    ubiS32 lParam);
void GLI_vApplyChangesToObjectRLI(void *p_stIPO);
void GLI_vComputeEdges(void);
void GLI_DX8_fn_vApplyChangesToVerticesAndUvsOfElementIndexedTrianglesOfObject(ubiS16 xElement,
    GEO_tdstGeometricObject *p_stObj);
ACP_tdxBool GLI_DX8_bCreateVertexBuffersForRealTimeComputedEIT(GEO_tdstGeometricObject *p_stObj, ubiS16 xElement);
ubiS32 GLI_fn_vCreateSpecialValueForElementOfObject(GEO_tdstGeometricObject *p_stObj, void *hISI,
    ubiS16 xElement, ubiS32 bTransition, ubiS32 bSharedCopy); /* rend 1 si les tampons sont faits
                                                               * EN: returns 1 if the buffers are built */
void GLI_xCreateMaterial(GLI_tdstMaterial **p_hMat);
void GLI_DRV_vDownLoadTextures(ubiS32 lParam1, ubiS32 lParam2, ubiS32 lParam3);
ubiU32 GLI_ulLoadTextureTGA(GLI_tdstTexture *p_stTex, char *szFileName, ubiS32 *p_lTexelField);
ubiS32 GLI_DRV_lGetTextureSize(GLI_tdstTexture *p_stTex, ubiU32 ulFormat);
/* MAT (recompilées : même disposition que src/mat/mat.h, en-tête non inclus à cause du type local)
 * EN: MAT (rewritten: same layout as src/mat/mat.h, header not included because of the local type) */
void MAT_fn_vSetIdentity(MAT_tdstTransformation *p_stT);
void MAT_fn_vInvert(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
void GLI_vDraw2DSpriteWithPercent(GLD_tdstViewportAttributes *p_stVpt, float fX1, float fY1, float fX2, float fY2,
    GLI_tdstMaterial *p_stMat);
void fn_vComputeNewVerticesForNode(GLI_tdstModifier *p_stNode);
void GLI_fn_vDrawShadowVolumePrimitive(MTH4D_tdstMatrix *p_stMatrix, MTH3D_tdstVector *d_stVertices,
    ubiU32 ulNbVertices, void *d_stTriangles, ubiU32 ulNbTriangles);
void GLI_DRV_xSendElementTIToClip_TRIANGLES(void *p_stElement);
ubiU8 fn_bLevelHasTransitionMemory(void);
void GAM_fn_vSetEngineInTransitionMode(void);
void GAM_fn_vSetEngineInLevelMode(void);
void GLI_fn_vFindAndFlagLightReflectionObject(GEO_tdstGeometricObject *p_stObj);
MTH_tdxReal MAT_fn_xGetMaxScale(MAT_tdstTransformation *p_stT);
ACP_tdxBool GLI_DX8_bCreateVertexBufferForIndexedTriangleElement(GEO_tdstGeometricObject *p_stObj, void *hISI,
    ubiS16 xElement, ubiU32 ulNbPoints, ubiU8 bLightMap);
ubiS32 WaterFx_bIsWaterMaterial(void *p_stElement);
void WaterFx_vAddObjectEIT(GEO_tdstGeometricObject *p_stObj, void *p_stElement, void *p_vParam);
ubiS32 GrassFx_bIsGrassMaterial(void *p_stElement);
void GrassFx_vCreateEffectFromEIT(void *p_stElement);
ubiS32 FireFx_bIsFireMaterial(void *p_stElement);
void FireFx_vAddObject(void *p_stElement);
ubiS32 TEX_lComputeCompressionInChannel(ubiU8 ucChannel);
void GLI_DRV_vDownLoadTexturesInChannel(ubiU8 ucChannel, ubiS32 lParam1, ubiS32 lParam2, ubiS32 lParam3,
    ubiU8 *p_ucBuffer);
void GLI_vDrawWorldPlanarSpriteNow(float *p_fPoint, float fSizeX, float fSizeY, GLD_tdstViewportAttributes *p_stVpt,
    ubiU32 ulColor);
void GLI_vDrawWorldOrthoPlanarSpriteNow(float *p_fPoint, float fSizeX, float fSizeY,
    GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulColor, MTH3D_tdstVector *p_stAxis1, MTH3D_tdstVector *p_stAxis2);
void GLI_vDrawWorldQuadNow(float *p_fA, float *p_fB, float *p_fC, float *p_fD, ubiU32 ulColor);
void GLI_vDoTransparentTextureSelection(void);
void GLI_fn_vDisplayShadowVolumeWithStencil_SetFrontFaces(GLD_tdstViewportAttributes *p_stVpt);
void GLI_fn_vDisplayShadowVolumeWithStencil_SetBackFaces(GLD_tdstViewportAttributes *p_stVpt);
void GLI_fn_vDisplayShadowVolumeWithStencil_SetDrawing(GLD_tdstViewportAttributes *p_stVpt);
void GLI_fn_vDisableStencil(GLD_tdstViewportAttributes *p_stVpt);
void GLI_vDraw2DRectangleWithColor(float fX1, float fX2, float fY1, float fY2, GLI_tdstMaterial *p_stMat,
    ubiU32 ulColor);
ubiU8 fn_bLevelHadTransitionMemory(void);
ubiU8 fn_bIsEngineInPause(void);
MTH_tdxReal MAT_fn_xGetXScale(MAT_tdstTransformation *p_stT);
void MAT_fn_vApplyOnVertex(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);
void GLI_vDrawIndexedSprite(GLD_tdstViewportAttributes *p_stVpt, GEO_tdstGeometricObject *p_stObj,
    GLI_tdstIndexedSpriteView *p_stSprite, GLI_tdstD3DMatrix *p_stMatrix);
void MAT_fn_vApplyOnVector(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);
void GLI_vDrawDynamicShadowElem_OnlyLonelyEdges_ForOpaqueObject(GEO_tdstElementIndexedTriangles *p_stElement,
    ubiS16 *p_xUnused);
void GLI_vDrawDynamicShadowElem_OnlyLonelyEdges_ForTransparentObject(GEO_tdstElementIndexedTriangles *p_stElement,
    ubiS16 *p_xUnused);
ACP_tdxBool GLD_bGetDeviceAttributes(ubiS16 hDev, GLI_tdstDeviceAttributesView *p_stDev);
ubiS32 GLI_xAdjustCameraToViewport2(GLI_tdstDeviceAttributesView *p_stDev, GLD_tdstViewportAttributes *p_stVpt,
    GLI_tdstCamera *p_stCam);
void GLI_DRV_vDoOpaqueTextureSelection(void);
void GLI_DRV_vDoMultiTextureSelection1(ubiU32 ulMode);
void M_LockVB3DOpt(ubiU32 ulNbVertices);
void GEO_vGetPointOfObject(GEO_tdstGeometricObject *p_stObj, MTH3D_tdstVector *p_stPoint, ubiS16 xIndex);
void MAT_fn_vCompose(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
void GLI_xSendObjectToViewportWithLights(GLD_tdstViewportAttributes *p_stVpt, GEO_tdstGeometricObject *p_stObj,
    ubiS32 lDrawMask);

/* ---- Vague 7 ----------------------------------------------------------------------------------------------
 * EN: ---- Wave 7 ----------------------------------------------------------------------------------------------- */

/* Copie de lSize octets telle que CodeWarrior développe BlockMoveData : 1, 2, 4 ou 8 octets d'un coup (8 : lfd/stfd,
 * bits conservés), sinon appel de BlockMoveData
 * EN: Copy of lSize bytes as CodeWarrior expands BlockMoveData: 1, 2, 4 or 8 bytes at once (8: lfd/stfd,
 * bits preserved), otherwise a BlockMoveData call */
static inline void GLI_M_vCopyBySize(void *p_vDst, const void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(const ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(const ubiU16 *)p_vSrc;
        break;
    case 4:
        *(ubiU32 *)p_vDst = *(const ubiU32 *)p_vSrc;
        break;
    case 8:
        *(unsigned long long *)p_vDst = *(const unsigned long long *)p_vSrc;
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, (R3_uintptr_t)lSize);
        break;
    }
}

void GLI_DX8_vApplyChangesToVerticesOfElementIndexedTrianglesOfObject(ubiS16 xElement, GEO_tdstGeometricObject *p_stObj,
                                                                      ubiU8 bNormals);

#endif
