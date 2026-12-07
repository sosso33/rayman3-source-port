/*
 * hie_int.h — module HIE : déclarations internes (globales du module, fonctions d'autres modules pas encore
 * recompilées). N'est inclus que par les fichiers de src/hie (évite les conflits de prototypes avec les en-têtes
 * des autres modules).
 */
#ifndef R3_HIE_INT_H
#define R3_HIE_INT_H

#include "hie.h"
#include "../mat/mat.h"
#include "../geo/geo.h"
#include "../gld/gld.h"

#define HIE_C_lMatrixStackSize 50
#define HIE_C_lCameraMatrixStackSize 50

/* ---- globales (src/platform/r3_globals.tsv et src/hie/globals.tsv) ---- */
extern ubiS32 HIE_g_lGlobalMatrixFrameCounter;
extern MAT_tdstTransformation *HIE_g_p_stCurrentInCamCoordsMatrix;
extern ubiU32 HIE_g_ulCameraMatrixStackIndex;
extern MAT_tdstTransformation HIE_g_a_stCameraMatrixStack[];

extern ubiS32 HIE_g_lNbMatrixInStack;
extern MAT_tdstTransformation *HIE_g_a_p_stMatrixStack[HIE_C_lMatrixStackSize];
extern MAT_tdstTransformation *HIE_g_p_stCurrentMatrix;
extern MAT_tdstTransformation *HIE_g_p_stCurrentMatrixCopy;
extern MAT_tdstTransformation *HIE_g_p_stUpdateCurrentMatrix;

#define HIE_C_lMaxSuperImposedObjects 32

extern HIE_tdstSuperObject *HIE_g_a_hSuperImposedObjects[HIE_C_lMaxSuperImposedObjects];
extern ubiS16 HIE_g_wNbSuperImposedObjects;
extern HIE_tdstSuperObject *HIE_g_a_hSavedSuperImposedObjects[HIE_C_lMaxSuperImposedObjects];
extern ubiS16 HIE_g_wNbSavedSuperImposedObjects;
extern ubiU8 HIE_g_ucSuperImposedLevel;
extern ubiU8 HIE_g_a_ucSavedSuperImposedLevels[HIE_C_lMaxSuperImposedObjects];

extern ubiU8 HIE_g_ucCharacterRLIParam1;
extern ubiU8 HIE_g_ucCharacterRLIParam2;
extern ubiU8 HIE_g_ucCharacterRLIParam3;
extern MTH_tdxReal HIE_g_xCharacterRLIFactor;

extern GEO_tdstGeometricObject *HIE_g_hMirrorGeometricObject;
extern MTH_tdxReal HIE_g_xMirrorLODThreshold;

/* Liste de « faux » personnages : un même personnage dessiné à plusieurs positions (vue d'après le code) */
#define HIE_C_lMaxCheapCharacters 40
#define HIE_C_ulCheapListOrient 0x4            /* orienter chaque instance selon sa direction (supposé) */

typedef struct HIE_tdstCheapCharacter_ {
    MTH3D_tdstVector stPosition;               /* +0x00 */
    ubiU8 aUnknown0c[4];
    MTH_tdxReal xDirY;                         /* +0x10 (supposé) */
    MTH_tdxReal xDirX;                         /* +0x14 (supposé) */
    ubiU8 aUnknown18[4];
    ubiS8 cActive;                             /* +0x1c */
    ubiU8 aUnknown1d[3];
} HIE_tdstCheapCharacter_;

typedef struct _tdstCheapCharacterList {
    HIE_tdstSuperObject *hCharacter;           /* +0x000 */
    HIE_tdstCheapCharacter_ a_stInstances[HIE_C_lMaxCheapCharacters]; /* +0x004 */
    ubiU32 ulNbInstances;                      /* +0x504 */
    ubiU8 aUnknown508[0x1c];
    ubiU32 ulFlags;                            /* +0x524 */
    ubiU32 ulUnknown528;                       /* +0x528 */
    ubiU8 aUnknown52c[0x14];
    ubiU32 ulUnknown540;                       /* +0x540 posé à 1 si +0x528 est non nul et HIE_g_ulFakeInstanceCondition nul */
    ubiU32 ulUnknown544;                       /* +0x544 posé à 1 au début de l'envoi */
    ubiU8 aUnknown548[0x0c];
} tdstCheapCharacterList;
_Static_assert(sizeof(tdstCheapCharacterList) == 0x554, "tdstCheapCharacterList");
R3_CHECK_OFFSET(tdstCheapCharacterList, ulNbInstances, 0x504);
R3_CHECK_OFFSET(tdstCheapCharacterList, ulUnknown544, 0x544);

extern HIE_tdstSuperObject *HIE_g_hCurrentFakeInstance;
extern tdstCheapCharacterList HIE_g_a_stCheapCharacterLists[];
extern ubiS32 HIE_g_lFakeInstanceUnknown1;
extern ubiS32 HIE_g_lFakeInstanceUnknown2;
extern ubiU32 HIE_g_ulFakeInstanceCondition;

/* Variables statiques de HIE_cDetectObjectIntersectSegmentWithSuperObject (zone du TOC et données) */
extern ubiU32 HIE_g_ulDetectType;
extern void *HIE_g_hDetectCollideObject;
extern GEO_tdstGeometricObject *HIE_g_hDetectGeometricObject;
extern ubiU8 HIE_g_bDetectHit;
extern ubiU8 HIE_g_ucDetectIsBox;
extern MTH3D_tdstVector *HIE_g_p_stDetectTranslation;
extern void *HIE_g_p_stDetectBox;
extern void *HIE_g_p_stDetectSphere;
extern MAT_tdstTransformation HIE_g_stDetectInvMatrix;
extern MTH3D_tdstVector HIE_g_stDetectLocalDirection;
extern MTH3D_tdstVector HIE_g_stDetectLocalPoint;
extern MTH3D_tdstVector HIE_g_stDetectBoxMax;
extern MTH3D_tdstVector HIE_g_stDetectBoxMin;

#define HIE_C_lMaxDetectedObjects 50

/* globales d'autres modules (déjà nommées dans leur registre) */
extern ubiU8 AGO_g_ucCurrentViewportId;
extern ubiS8 SECT_g_cFogForced;
extern ubiU8 GLI_g_ucSinusEffectState;

/* Masque de dessin (lDrawModeMask & masque demandé) : bits testés avant d'envoyer un module (rôles supposés) */
#define HIE_C_lDrawMaskVisible 0x02000000
#define HIE_C_lDrawMaskModeA 0x00800000
#define HIE_C_lDrawMaskModeB 0x01000000
#define HIE_C_lDrawMaskSPOForced 0xFC67F7FB   /* bits imposés au masque demandé pour un acteur superposé */

#define HIE_C_lNoCulling 127                  /* code de découpage : ne plus tester la visibilité */

/* Objet « jeu standard » d'un acteur (vue partielle, à déplacer dans src/gam) */
typedef struct HIE_tdstStandardGame_ {
    ubiU8 aUnknown00[0x20];
    ubiU32 ulCustomBits;                      /* +0x20 */
    ubiU8 aUnknown24[4];
    ubiU8 ucUnknown28;                        /* +0x28 père à empiler avant le personnage s'il est non nul (supposé) */
    ubiU8 ucMiscFlags;                        /* +0x29 (0x04 : à afficher ; 0x20 : affiché, supposés) */
} HIE_tdstStandardGame_;

/* Données 3D d'un acteur (vue partielle, à déplacer dans src/gam) */
typedef struct HIE_tds3dData_ {
    ubiU8 aUnknown000[0xec];
    ubiS16 wShadowType;                       /* +0x0ec (3 : ombre dynamique, supposé) */
    ubiU8 aUnknown0ee[0x15c - 0xee];
    MTH3D_tdstVector stShadowDirection;       /* +0x15c (supposé) */
    ubiU8 ucShadowParam2;                     /* +0x168 */
    ubiU8 ucShadowParam1;                     /* +0x169 */
    ubiU8 aUnknown16a[0x178 - 0x16a];
    MTH_tdxReal xShadowSize;                  /* +0x178 (supposé) */
    ubiU8 aUnknown17c[0x194 - 0x17c];
    ubiU32 ulUnknown194;                      /* +0x194 non nul : forcer l'envoi (supposé) */
    void *a_hAnimatedTextureMaterials[4];     /* +0x198 (taille supposée) */
    ubiU32 ulNbAnimatedTextures;              /* +0x1a8 */
    ubiS16 a_wAnimatedTextureFrames[4];       /* +0x1ac (taille supposée) */
} HIE_tds3dData_;
R3_CHECK_OFFSET(HIE_tds3dData_, wShadowType, 0xec);
R3_CHECK_OFFSET(HIE_tds3dData_, stShadowDirection, 0x15c);
R3_CHECK_OFFSET(HIE_tds3dData_, xShadowSize, 0x178);
R3_CHECK_OFFSET(HIE_tds3dData_, a_hAnimatedTextureMaterials, 0x198);
R3_CHECK_OFFSET(HIE_tds3dData_, a_wAnimatedTextureFrames, 0x1ac);

/* Structure moteur (vue partielle, à déplacer dans src/gam) */
typedef struct HIE_tdstEngineStructure_ {
    ubiU8 aUnknown00[0x64];
    ubiU32 ulUnknown64;                       /* +0x64 bit 0 lu par HIE_fn_vSendCharacterToViewport */
} HIE_tdstEngineStructure_;
extern HIE_tdstEngineStructure_ HIE_g_stEngineStructure;
extern ubiS32 GLI_g_lNbLightsInViewport;
extern void *GLI_g_a_p_stLightsInViewport[50];
extern ubiU32 HIE_g_ulNbCheapCharacterLists;

/* « Mini-structure » lumière d'un acteur (vue partielle, à déplacer dans src/gam) */
typedef struct HIE_tdstMSLight_ {
    ubiU8 bLightOn;                           /* +0x00 */
    ubiU8 aPad[0x2b];
    void *hLight;                             /* +0x2c */
} HIE_tdstMSLight_;

/* Objet moteur d'un acteur (vue partielle, à déplacer dans src/gam) */
typedef struct HIE_tdstEngineObject_ {
    struct HIE_tds3dData_ *h3dData;           /* +0x00 */
    HIE_tdstStandardGame_ *hStandardGame;     /* +0x04 */
    void *aReserved[5];                       /* +0x08 … +0x18 */
    HIE_tdstMSLight_ *hMSLight;               /* +0x1c */
} HIE_tdstEngineObject_;

#define HIE_C_ulCustomBitNotInFixViewport 0x800  /* supposé */
#define HIE_C_ucMiscFlagInFixViewport 0x20       /* supposé */

/* ---- fonctions de HIE à types d'autres modules ---- */
GEO_tdstGeometricObject *HIE_fn_p_stGetGeometricObjectFromSuperObject(HIE_tdstSuperObject *hSO);
ubiS8 HIE_cDetectObjectIntersectSegmentWithSuperObject(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stVector,
                                                       HIE_tdstSuperObject *hSO, ubiS8 cCollectAll,
                                                       void **a_hFound, ubiS16 *p_wNbFound);

/* ---- fonctions d'autres modules pas encore recompilées ---- */
void MAT_fn_vInvert(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
void MAT_fn_vCompose(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
MAT_tdstTransformation *GEO_fn_hCreateMatrix(void);
void *PO_fn_hGetVisualSet(void *hPhysicalObject);
void *IPO_fn_hGetPhysicalObject(void *hIPO);
void GLI_vGetVisualSetLOD(void *p_stVisualSet, ubiS32 lLod, MTH_tdxReal *p_xThreshold,
                          GEO_tdstGeometricObject **p_hObject);
MTH3D_tdstVector *COL_fn_pGetMaxPointOfParallelBox(void *p_stBox);
ubiS32 GEO_lCullingSphere(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius,
                          MAT_tdstTransformation *p_stMatrix, ubiS32 lCulling);
ubiS32 GEO_lCullingBox(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                       ubiS32 lCulling);
MTH_tdxReal COL_fn_xGetRadiusOfBoundingSphere(void *p_stSphere);
ubiS32 GEO_lCullingSphereNoMMM(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius,
                               MAT_tdstTransformation *p_stMatrix, ubiS32 lCulling);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
void GLI_xSetViewportLightsOnOff(ubiU8 ucOn);
void GLI_vAddLightToViewport(GLD_tdstViewportAttributes *p_stVpt, void *p_stLight);
void GLI_vPopLightsInViewport(GLD_tdstViewportAttributes *p_stVpt, ubiU32 ulNb);
ubiU8 fn_ucGetNumberOfRLIFromCharacter(HIE_tdstSuperObject *hSO, ubiU8 *p_uc1, ubiU8 *p_uc2, MTH_tdxReal *p_xFactor);
void fn_vSendOneModuleToViewPort(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO, ubiS32 lDrawMask);
void GLI_vFogOff(void);
void GLI_vSetCurrentAnimatedTextureNumber(void *p_stMaterial, ubiS32 lNumber);
void GLI_vLockAnimatedTexture(void *p_stMaterial);
MTH_tdxReal GEO_xGetZFar(void);
MTH_tdxReal GEO_xGetZFarTransparencyZone(void);
void GEO_vSetZFar(MTH_tdxReal xZFar);
void GEO_vSetZFarTransparencyZone(MTH_tdxReal xZone);
ubiU8 fn_ucStandardGameGetTransparencyZoneMaxSO(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucStandardGameGetTransparencyZoneMinSO(HIE_tdstSuperObject *hSO);
void GLI_vSetDynShadowParam(ubiU8 ucMode, MTH3D_tdstVector *p_stDirection, ubiU32 ulParam, MTH_tdxReal xSize,
                            ubiU8 ucParam);
void GLI_vSetDynShadowState(ubiU8 ucState);
void fn_v3dDataUpdateLightCounter(HIE_tdstSuperObject *hSO);
ACP_tdxBool fn_b3dDataCanComputeLight(HIE_tdstSuperObject *hSO);
void GLI_vAddInternalLightToViewport(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stAmbient,
                                     MTH3D_tdstVector *p_stDirection, MTH3D_tdstVector *p_stColor);
ACP_tdxBool GLI_bDoesLightAffectBV(void *p_stLight, MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius);
void GLI_vSetLightActivityForChar(ubiS32 lIndex, ubiU8 ucOn);
void GLI_vResetTableOfActiveLightsForChar(ubiS8 cValue);
void fn_vComputeGeometricJobs(HIE_tdstSuperObject *hSO);
void fn_vPutBackOldGeometricObjects(void);
MTH_tdxReal MAT_fn_xGetMaxScale(MAT_tdstTransformation *p_stT);
ACP_tdxBool INT_fn_bDetectIntersectSegmentWithSphere(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                                     MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius);
ACP_tdxBool INT_fn_bDetectIntersectSegmentWithBox(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                                  MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                                                  MTH_tdxReal *p_xRate);
void *PO_fn_hGetCollideSet(void *hPhysicalObject);
void *PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(void *hCollSet);
void *fn_hMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hSO);
ubiS32 PIC_bIntersectSegmentWithCollideObject(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stDirection,
                                              void *p_stCollideObject, void *p_stPicked);
ACP_tdxBool INT_fn_bDetectIntersectSegmentWithFaceOfCollideObject(MTH3D_tdstVector *p_stPoint,
                                                                  MTH3D_tdstVector *p_stDirection,
                                                                  void *p_stCollideObject);
void GLI_vSetOutlineMode(ubiU8 ucOn, ubiU32 ulColor, MTH_tdxReal xWidth);
void MAT_fn_vSetRotationVectors(MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stI, MTH3D_tdstVector *p_stJ,
                                MTH3D_tdstVector *p_stK);
ACP_tdxBool fn_bIsInFix(void *p_stEngineObject);
void GLI_vSetSendingACharacter(ubiU8 ucMode);
void GLI_vDrawVisualSetDynamicShadow(void *p_stVisualSet);
void GLI_vFogOn(void);
ubiU8 GLI_fn_SinusEffect_vGetState(void);
ubiS8 GLI_fn_SinusEffect_cIsSecondViewportAffected(void);
ACP_tdxBool HIE_fn_bInitCameraMatrixStack(GLD_tdstViewportAttributes *p_stVpt);
void GAM_fn_vClipFixObject(GLD_tdstViewportAttributes *p_stVpt);
void GAM_fn_vResetClipFixObject(GLD_tdstViewportAttributes *p_stVpt);
ubiU8 fn_ucStdGameCheckValidity(HIE_tdstSuperObject *hSO);
void GAM_fn_vSetFixClippingCoordinates(ubiS32 lLeft, ubiS32 lTop, ubiS32 lRight, ubiS32 lBottom);

#endif
