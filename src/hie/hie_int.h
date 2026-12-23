/*
 * hie_int.h — module HIE : déclarations internes (globales du module, fonctions d'autres modules pas encore
 * recompilées). N'est inclus que par les fichiers de src/hie (évite les conflits de prototypes avec les en-têtes
 * des autres modules).
 *
 * EN: hie_int.h — HIE module: internal declarations (module globals, functions of other modules not yet
 * rewritten). Included only by the files of src/hie (avoids prototype conflicts with the headers
 * of other modules).
 */
#ifndef R3_HIE_INT_H
#define R3_HIE_INT_H

#include "hie.h"
#include "../mat/mat.h"
#include "../geo/geo.h"
#include "../gld/gld.h"
#include "../gam/gam_object.h"
#include "../gam/gam_engine_struct.h"
#include "../col/col.h"
#include "../gmt/gmt.h"

#define HIE_C_lMatrixStackSize 50
#define HIE_C_lCameraMatrixStackSize 50

/* ---- globales (src/platform/r3_globals.tsv et src/hie/globals.tsv) ----
 * EN: ---- globals (src/platform/r3_globals.tsv and src/hie/globals.tsv) ---- */
extern ubiS32 HIE_g_lGlobalMatrixFrameCounter;
extern MAT_tdstTransformation *HIE_g_p_stCurrentInCamCoordsMatrix;
extern ubiU32 HIE_g_ulCameraMatrixStackIndex;
extern MAT_tdstTransformation HIE_g_a_stCameraMatrixStack[];

extern ubiS32 HIE_g_lNbMatrixInStack;
extern MAT_tdstTransformation *HIE_g_a_p_stMatrixStack[HIE_C_lMatrixStackSize];
extern MAT_tdstTransformation *HIE_g_p_stCurrentMatrix;
extern MAT_tdstTransformation *GLI_g_p_stCurrentStackMatrix;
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

/* tdstCheapCharacterList.ulFlags (types : hie.h) | EN: tdstCheapCharacterList.ulFlags (types: hie.h) */
#define HIE_C_ulCheapListOrient 0x4            /* orienter chaque instance selon sa direction (supposé)
                                                * EN: orient each instance according to its direction (assumed) */


extern HIE_tdstSuperObject *HIE_g_hCurrentFakeInstance;
extern tdstCheapCharacterList HIE_g_a_stCheapCharacterLists[];
extern ubiS32 HIE_g_lFakeInstanceUnknown1;
extern ubiS32 HIE_g_lFakeInstanceUnknown2;
extern ubiU32 HIE_g_ulFakeInstanceCondition;

/* Variables statiques de HIE_cDetectObjectIntersectSegmentWithSuperObject (zone du TOC et données)
 * EN: Static variables of HIE_cDetectObjectIntersectSegmentWithSuperObject (TOC area and data) */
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

/* globales d'autres modules (déjà nommées dans leur registre)
 * EN: globals of other modules (already named in their registry) */
extern ubiU8 AGO_g_ucCurrentViewportId;
extern ubiS8 SECT_g_cFogForced;
extern ubiU8 GLI_g_ucSinusEffectState;

/* Masque de dessin (lDrawModeMask & masque demandé) : bits testés avant d'envoyer un module (rôles supposés)
 * EN: Draw mask (lDrawModeMask & requested mask): bits tested before sending a module (assumed roles) */
#define HIE_C_lDrawMaskVisible 0x02000000
#define HIE_C_lDrawMaskModeA 0x00800000
#define HIE_C_lDrawMaskModeB 0x01000000
#define HIE_C_lDrawMaskSPOForced 0xFC67F7FB   /* bits imposés au masque demandé pour un acteur superposé
                                               * EN: bits forced on the requested mask for a superimposed actor */

#define HIE_C_lNoCulling 127                  /* code de découpage : ne plus tester la visibilité
                                               * EN: clipping code: no longer test visibility */

extern ubiS32 GLI_g_lNbLightsInViewport;
extern void *GLI_g_a_p_stLightsInViewport[50];
extern ubiU32 HIE_g_ulNbCheapCharacterLists;

#define HIE_C_ulCustomBitNotInFixViewport 0x800  /* supposé | EN: assumed */
#define HIE_C_ucMiscFlagInFixViewport 0x20       /* supposé | EN: assumed */

/* Résultat d'une prise par segment (HIE_tdstPickInfo ; disposition d'après HIE_bIntersectSegmentWithFirstSuperObject,
 * taille réelle inconnue : la fonction appelée remplit une zone de la pile de l'appelant, 0x120 octets au plus)
 * EN: Result of a segment hold (HIE_tdstPickInfo; layout according to HIE_bIntersectSegmentWithFirstSuperObject,
 * real size unknown: the called function fills an area of the caller's stack, 0x120 bytes at most) */
typedef struct HIE_tdstPickInfo {
    HIE_tdstSuperObject *hSuperObject;               /* +0x00 objet touché | EN: +0x00 touched object */
#ifndef R3_NATIVE
    ubiU8 aUnknown04[4];
    COL_tdstCollideObject *hCollideObject;           /* +0x08 son objet de collision | EN: +0x08 its collision object */
    ubiU8 aUnknown0c[8];
#else
    /* natif : même disposition que INT_tdstPickInfo (src/int/int_pick_v7.c), qui la remplit : mot nul, objet de
     * collision, puis PIC_tdstPickedObject (pointeur, nombre, points). Avec les bourrages 32 bits, l'élément et la
     * face étaient lus 8 octets trop tôt (dans le point touché) et le point touché dans l'en-tête
     * EN: native: same layout as INT_tdstPickInfo (src/int/int_pick_v7.c), which fills it: zero word, collision
     * object, then PIC_tdstPickedObject (pointer, count, points). With the 32-bit padding, the element and the
     * face were read 8 bytes too early (in the touched point) and the touched point in the header */
    ubiU32 ulUnknown04;
    COL_tdstCollideObject *hCollideObject;
    void *p_vPickedObject;
    ubiS16 xNbPicked;
    ubiU8 aPad[2];
#endif
    MTH3D_tdstVector stContact;                      /* +0x14 point touché | EN: +0x14 touched point */
    ubiU8 aUnknown20[4];
    ubiS16 xElement;                                 /* +0x24 élément touché | EN: +0x24 touched element */
    ubiS16 xFace;                                    /* +0x26 face (ou sphère) touchée
                                                      * EN: +0x26 touched face (or sphere) */
    ubiU8 aUnknown28[0x120 - 0x28];
} HIE_tdstPickInfo;
R3_CHECK_OFFSET(HIE_tdstPickInfo, xFace, 0x26);

/* ---- fonctions de HIE à types d'autres modules ---- | EN: ---- HIE functions with types from other modules ---- */
GEO_tdstGeometricObject *HIE_fn_p_stGetGeometricObjectFromSuperObject(HIE_tdstSuperObject *hSO);
ubiS8 HIE_cDetectObjectIntersectSegmentWithSuperObject(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stVector,
                                                       HIE_tdstSuperObject *hSO, ubiS8 cCollectAll,
                                                       void **a_hFound, ubiS16 *p_wNbFound);

/* ---- fonctions d'autres modules pas encore recompilées ----
 * EN: ---- functions of other modules not yet rewritten ---- */
ubiS16 fn_xIntersectSegmentWithRepositioningSuperObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                        HIE_tdstSuperObject *hSO, HIE_tdstPickInfo *p_stPickInfo,
                                                        ubiS16 *p_xNb);
void MAT_fn_vInvert(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc);
void MAT_fn_vCompose(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA, MAT_tdstTransformation *p_stB);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
MAT_tdstTransformation *GEO_fn_hCreateMatrix(void);
void *PO_fn_hGetVisualSet(void *hPhysicalObject);
void *IPO_fn_hGetPhysicalObject(void *hIPO);
void GLI_vGetVisualSetLOD(void *p_stVisualSet, ubiS32 lLod, MTH_tdxReal *p_xThreshold,
                          GEO_tdstGeometricObject **p_hObject);
ubiS32 GEO_lCullingSphere(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius,
                          MAT_tdstTransformation *p_stMatrix, ubiS32 lCulling);
ubiS32 GEO_lCullingBox(GLD_tdstViewportAttributes *p_stVpt, MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax,
                       ubiS32 lCulling);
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
void *fn_hMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hSO);
ubiS32 PIC_bIntersectSegmentWithCollideObject(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stDirection,
                                              void *p_stCollideObject, void *p_stPicked);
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
void HIE_fn_vApplyFunctionOnHierarchy(HIE_tdstSuperObject *hSO, void (*p_fnFunction)(HIE_tdstSuperObject *));
void GAM_fn_vClipFixObject(GLD_tdstViewportAttributes *p_stVpt);
void GAM_fn_vResetClipFixObject(GLD_tdstViewportAttributes *p_stVpt);
ubiU8 fn_ucStdGameCheckValidity(HIE_tdstSuperObject *hSO);
void GAM_fn_vSetFixClippingCoordinates(ubiS32 lLeft, ubiS32 lTop, ubiS32 lRight, ubiS32 lBottom);

#endif
