/*
 * send_module_v7.c — envoi d'un module (super-objet) à l'affichage d'une fenêtre (lot moteur, vague 7).
 * Globales : src/hie/globals.tsv, src/gli/globals.tsv.
 * EN: send_module_v7.c — sending a module (superobject) to the display of a window (moteur batch, wave 7).
 * Globals: src/hie/globals.tsv, src/gli/globals.tsv.
 */
#include "hie.h"
#include "../gld/gld.h"
#include "../platform/r3_port.h"

#define HIE_C_lDrawMaskTransparent 0x00000008 /* bit 3 du masque d'affichage (cf. src/pla/pla.h)
                                               * EN: bit 3 of the display mask (cf. src/pla/pla.h) */
#define HIE_C_xMinTransparency 5.0f           /* en dessous : objet non dessiné (sans le bit ci-dessus)
                                               * EN: below this: object not drawn (without the bit above) */
#define HIE_C_xOpaqueZFar 1.0f
#define HIE_C_ulFlagSubdivision 0x400         /* ulFlags du père perso : subdivision à ajouter (supposé)
                                               * EN: ulFlags of the character parent: subdivision to add (assumed) */
#define HIE_C_ulTypeIPO 0x20
#define HIE_C_ulTypeIPOMirrored 0x40
#define HIE_C_ulTypesWithLights 0x480         /* objets géométriques envoyés avec leurs lumières (supposé)
                                               * EN: geometric objects sent with their lights (assumed) */
#define HIE_C_ulTypeModifier 0x80000          /* objet envoyé comme modificateur (supposé)
                                               * EN: object sent as a modifier (assumed) */

/* Choix du RLI des personnages (HIE_g_ucCharacterRLIParam1)
 * EN: Choice of the characters' RLI (HIE_g_ucCharacterRLIParam1) */
#define HIE_C_ucRLIModeSingleLOD 0
#define HIE_C_ucRLIModeIndexed 1
#define HIE_C_ucRLIModeBlend 2

extern ubiU8 HIE_g_ucCharacterRLIParam1;
extern ubiU8 HIE_g_ucCharacterRLIParam2;
extern ubiU8 HIE_g_ucCharacterRLIParam3;
extern MTH_tdxReal HIE_g_xCharacterRLIFactor;
extern void *GLI_g_p_stCurrentIPO;
extern ubiS32 GLI_g_lCurrentSortKey;
extern ubiS32 GLI_g_bElementsAsModifiers;
extern ubiU8 HIE_g_bDrawIPOMirrors;

void GLI_vInitLensFlare(void);
MTH_tdxReal GLI_vGetGlobalAlpha(void);
void GLI_vSetGlobalAlpha(MTH_tdxReal xAlpha);
MTH_tdxReal GEO_xGetZFarTransparencyLevel(void);
void *PO_fn_hGetVisualBoundingVolume(void *hPhysicalObject);
void *PO_fn_hGetVisualSet(void *hPhysicalObject);
void fn_vAddSubdivisionToAll(HIE_tdstSuperObject *hSO);
MTH3D_tdstVector *COL_fn_pGetCenterPointOfBoundingSphere(void *p_stSphere);
MTH_tdxReal COL_fn_xGetRadiusOfBoundingSphere(void *p_stSphere);
ubiS32 GLI_lGetVisualSetNumbertOfLOD(void *p_stVisualSet);
void *GLI_hGetRLI(void *p_stVisualSet, ubiU8 ucIndex);
void *GLI_hComputeBlendRLI(void *p_stVisualSet, ubiU8 ucRLI1, ubiU8 ucRLI2, ubiS16 xLevel, MTH_tdxReal xBlend);
ubiS32 GLI_lSendVisualSetToViewportWithRLI2Flag(GLD_tdstViewportAttributes *p_stVpt, void *p_stVisualSet,
                                                MTH3D_tdstVector *p_stCenter, ubiS32 lDrawMask, void *hRLI,
                                                ubiU32 ulFlags);
ubiS32 GLI_lSendVisualSetToViewportWithRLI2(GLD_tdstViewportAttributes *p_stVpt, void *p_stVisualSet,
                                            MTH3D_tdstVector *p_stCenter, ubiS32 lDrawMask, void *hRLI);
ubiS32 GLI_lSendVisualSetToViewportBV2(GLD_tdstViewportAttributes *p_stVpt, void *p_stVisualSet,
                                       MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius, ubiS32 lDrawMask);
ubiS32 GLI_lSendVisualSetToViewport2(GLD_tdstViewportAttributes *p_stVpt, void *p_stVisualSet,
                                     MTH3D_tdstVector *p_stCenter, ubiS32 lDrawMask);
void ISI_fn_vFreeISI(void *hISI);
void *IPO_fn_hGetPhysicalObject(void *hIPO);
void *IPO_fn_hGetRadiosity(void *hIPO);
void IPO_fn_vComputeRadiosity(void *hIPO);
void GLI_fn_vDrawMirror(ubiS32 bMirror);
void GLI_xSendObjectToViewportWithLights(GLD_tdstViewportAttributes *p_stVpt, void *p_stObject, ubiS32 lDrawMask);

/* Centre de la sphère englobante, coordonnée par coordonnée (l'original redemande le centre à chaque fois) ;
 * rend le rayon
 * EN: Center of the bounding sphere, coordinate by coordinate (the original asks for the center again each time);
 * returns the radius */
static MTH_tdxReal HIE_fn_xGetSphere(void *p_stSphere, MTH3D_tdstVector *p_stCenter)
{
    R3_CopyWord(&p_stCenter->xX, &COL_fn_pGetCenterPointOfBoundingSphere(p_stSphere)->xX);
    R3_CopyWord(&p_stCenter->xY, &COL_fn_pGetCenterPointOfBoundingSphere(p_stSphere)->xY);
    R3_CopyWord(&p_stCenter->xZ, &COL_fn_pGetCenterPointOfBoundingSphere(p_stSphere)->xZ);
    return COL_fn_xGetRadiusOfBoundingSphere(p_stSphere);
}

/* Envoi d'un objet physique : avec sa sphère englobante si elle existe
 * EN: Sending a physical object: with its bounding sphere if it exists */
static void HIE_fn_vSendWithBoundingVolume(GLD_tdstViewportAttributes *p_stVpt, void *p_stVisualSet,
                                           MTH3D_tdstVector *p_stCenter, void *p_stSphere, MTH_tdxReal xRadius,
                                           ubiS32 lDrawMask)
{
    if (p_stSphere != NULL)
        GLI_lSendVisualSetToViewportBV2(p_stVpt, p_stVisualSet, p_stCenter, xRadius, lDrawMask);
    else
        GLI_lSendVisualSetToViewport2(p_stVpt, p_stVisualSet, p_stCenter, lDrawMask);
}

/* 0x1d0260 — envoie le module hSO (objet physique d'un personnage, IPO, IPO miroir ou objet géométrique) à la
 * fenêtre, avec la transparence du super-objet modulée par celle du plan lointain
 * EN: send module hSO (physical object of a character, IPO, mirror IPO or geometric object) to the
 * window, with the superobject transparency modulated by that of the far plane */
void fn_vSendOneModuleToViewPort(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *hSO, ubiS32 lDrawMask)
{
    MTH3D_tdstVector stCenter;
    MTH_tdxReal xSavedAlpha, xZFar, xRadius;
    void *p_stSphere;
    void *p_stVisualSet;
    void *hRLI;
    void *hIPO;
    HIE_tdstSuperObject *hFather;
    ubiS32 lType;

    GLI_vInitLensFlare();
    GLI_g_p_stCurrentIPO = NULL;
    GLI_g_lCurrentSortKey = 0;
    xSavedAlpha = GLI_vGetGlobalAlpha();
    xZFar = GEO_xGetZFarTransparencyLevel();
    GLI_vSetGlobalAlpha(xZFar * hSO->fTransparenceLevel);
    /* sic : ces deux sorties ne rétablissent pas la transparence globale
     * EN: sic: these two exits do not restore the global transparency */
    if (!(lDrawMask & HIE_C_lDrawMaskTransparent) && hSO->fTransparenceLevel < HIE_C_xMinTransparency)
        return;
    lType = (ubiS32)hSO->ulTypeOfLinkedObject;
    if (lType == HIE_C_ulPhysicalObject) {
        p_stSphere = PO_fn_hGetVisualBoundingVolume(hSO->hLinkedObject);
        if (xZFar < HIE_C_xOpaqueZFar)
            return;
        hFather = hSO->hFather;
        if (hFather->ulTypeOfLinkedObject == HIE_C_ulActor && (hFather->ulFlags & HIE_C_ulFlagSubdivision))
            fn_vAddSubdivisionToAll(hFather);
        xRadius = HIE_fn_xGetSphere(p_stSphere, &stCenter);
        p_stVisualSet = PO_fn_hGetVisualSet(hSO->hLinkedObject);
        if (HIE_g_ucCharacterRLIParam1 == HIE_C_ucRLIModeSingleLOD && GLI_lGetVisualSetNumbertOfLOD(p_stVisualSet) == 1) {
            hRLI = GLI_hGetRLI(p_stVisualSet, 0);
            GLI_lSendVisualSetToViewportWithRLI2Flag(p_stVpt, p_stVisualSet, &stCenter, lDrawMask, hRLI, hSO->ulFlags);
        } else if (HIE_g_ucCharacterRLIParam1 == HIE_C_ucRLIModeIndexed) {
            hRLI = GLI_hGetRLI(p_stVisualSet, HIE_g_ucCharacterRLIParam2);
            GLI_lSendVisualSetToViewportWithRLI2Flag(p_stVpt, p_stVisualSet, &stCenter, lDrawMask, hRLI, hSO->ulFlags);
        } else if (HIE_g_ucCharacterRLIParam1 == HIE_C_ucRLIModeBlend) {
            hRLI = GLI_hComputeBlendRLI(p_stVisualSet, HIE_g_ucCharacterRLIParam2, HIE_g_ucCharacterRLIParam3, 0,
                                        HIE_g_xCharacterRLIFactor);
            if (hRLI != NULL) {
                GLI_lSendVisualSetToViewportWithRLI2Flag(p_stVpt, p_stVisualSet, &stCenter, lDrawMask, hRLI,
                                                         hSO->ulFlags);
                ISI_fn_vFreeISI(hRLI);
            } else {
                HIE_fn_vSendWithBoundingVolume(p_stVpt, p_stVisualSet, &stCenter, p_stSphere, xRadius, lDrawMask);
            }
        } else {
            HIE_fn_vSendWithBoundingVolume(p_stVpt, p_stVisualSet, &stCenter, p_stSphere, xRadius, lDrawMask);
        }
    } else if (lType == HIE_C_ulTypeIPO) {
        HIE_fn_xGetSphere(PO_fn_hGetVisualBoundingVolume(IPO_fn_hGetPhysicalObject(hSO->hLinkedObject)), &stCenter);
        hIPO = hSO->hLinkedObject;
        GLI_g_p_stCurrentIPO = hIPO;
        GLI_g_lCurrentSortKey = hSO->lDisplayPrioriry;
        hRLI = IPO_fn_hGetRadiosity(hIPO);
        IPO_fn_vComputeRadiosity(hIPO);
        GLI_lSendVisualSetToViewportWithRLI2(p_stVpt, PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(hSO->hLinkedObject)),
                                             &stCenter, lDrawMask, hRLI);
    } else if (lType == HIE_C_ulTypeIPOMirrored) {
        if (HIE_g_bDrawIPOMirrors != 0) {
            HIE_fn_xGetSphere(PO_fn_hGetVisualBoundingVolume(IPO_fn_hGetPhysicalObject(hSO->hLinkedObject)),
                              &stCenter);
            hRLI = IPO_fn_hGetRadiosity(hSO->hLinkedObject);
            GLI_fn_vDrawMirror(1);
            GLI_lSendVisualSetToViewportWithRLI2(p_stVpt,
                                                 PO_fn_hGetVisualSet(IPO_fn_hGetPhysicalObject(hSO->hLinkedObject)),
                                                 &stCenter, lDrawMask, hRLI);
            GLI_fn_vDrawMirror(0);
        }
    } else if (lType & HIE_C_ulTypesWithLights) {
        GLI_xSendObjectToViewportWithLights(p_stVpt, hSO->hLinkedObject, lDrawMask);
    } else if (lType & HIE_C_ulTypeModifier) {
        GLI_g_bElementsAsModifiers = 1;
        GLI_xSendObjectToViewportWithLights(p_stVpt, *(void **)hSO->hLinkedObject, lDrawMask);
        GLI_g_bElementsAsModifiers = 0;
    }
    GLI_vSetGlobalAlpha(xSavedAlpha);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 HIE_g_bDrawIPOMirrors;   /* données+0x1f89ec */
ubiU8 HIE_g_ucCharacterRLIParam1;   /* données+0x271c3a */
ubiU8 HIE_g_ucCharacterRLIParam2;   /* données+0x271c39 */
ubiU8 HIE_g_ucCharacterRLIParam3;   /* données+0x271c38 */
MTH_tdxReal HIE_g_xCharacterRLIFactor;   /* données+0x271c34 */
#endif /* R3_NATIVE */
