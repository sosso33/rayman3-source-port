/*
 * shw.c — module SHW : compteur d'ombres de la trame, dessin et envoi à l'affichage des ombres des personnages.
 * Globales : src/shw/globals.tsv.
 * Non recompilée : SHW_fn_vInitShadow (appelle une fonction sans nom, 0x178520, de GLI : matériau).
 *
 * EN: shw.c — SHW module: frame shadow counter, drawing and sending character shadows to the display.
 * Globals: src/shw/globals.tsv.
 * Not rewritten: SHW_fn_vInitShadow (calls an unnamed function, 0x178520, of GLI: material).
 */
#include "shw.h"
#include "../sect/sect.h"
#include "../platform/r3_port.h"

extern ubiS16 SHW_g_wNbShadows;
extern HIE_tdstSuperObject *SHW_g_a_p_stShadowCharacters[SHW_C_lMaxShadows];
extern ubiS16 SHW_g_a_xShadowElements[SHW_C_lMaxShadows];
extern GEO_tdstGeometricObject *SHW_g_a_p_stShadowObjects[SHW_C_lMaxShadows];
extern GLI_tdstMaterial *SHW_g_p_stShadowMaterial;

/* 0x1694b0 0x1694f0 (SHW_fn_vGlobalInitShadowCounter, même code) : aucune ombre dans la trame
 * EN: (SHW_fn_vGlobalInitShadowCounter, same code): no shadow in the frame */
void SHW_fn_vInitShadowCounter(void)
{
    SHW_g_wNbShadows = 0;
}

/* 0x169240 : le personnage figure-t-il parmi les ombres de la trame précédente ?
 * EN: is the character among the shadows of the previous frame? */
ACP_tdxBool SHW_bDidCharacterHaveAShadowLastFrame(HIE_tdstSuperObject *p_stSO)
{
    ubiS32 lNb = SHW_g_wNbShadows, i;

    for (i = 0; i < lNb; i++)
        if (SHW_g_a_p_stShadowCharacters[i] == p_stSO)
            return 1;
    return 0;
}

/* 0x169540 : libère les tampons de sommets des objets d'ombre | EN: frees the vertex buffers of the shadow objects */
void SHW_fn_vDesInitShadow(ubiS16 hDevice)
{
    ubiS16 i;

    (void)hDevice;
    for (i = 0; i < SHW_C_lMaxShadows; i++)
        if (SHW_g_a_p_stShadowObjects[i] != NULL)
            GLI_vFreeVertexBufferForRealTimeComputedGeometricObject(SHW_g_a_p_stShadowObjects[i]);
    GLI_fn_vDeleteVertexBufferForShadowVol();
}

/* 0x169110 : ombre d'un personnage qui en a une, hors transition. Avec le tampon stencil, les ombres de qualité
 * supérieure à 2 (volumes) ne passent pas par ici ; la qualité 3 est dessinée comme la 2.
 * EN: shadow of a character that has one, outside transition. With the stencil buffer, shadows of quality above
 * 2 (volumes) do not go through here; quality 3 is drawn like 2. */
void SHW_fn_vDrawShadow(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *p_stSO,
                        HIE_tdstSuperObject *p_stFather, ubiS32 lDrawMask)
{
    ubiU32 ulCustomBits = fn_ulStandardGameGetCustomBitsSO(p_stSO);
    ubiU8 bTransition = fn_bIsTransitionInProgress();
    tdst3dData *p_st3dData;
    ubiS16 xQuality;

    if ((ulCustomBits & SHW_C_ulCustomBitShadow) == 0 || bTransition != 0)
        return;
    p_st3dData = M_hEngineObject(p_stSO)->h_3dData;
    xQuality = p_st3dData->xShadowQuality;
    if (GLI_g_bStencilAvailable != 0 && xQuality > 2)
        return;
    if (xQuality == SHW_C_xDynamicShadowQuality)
        p_st3dData->xShadowQuality = (ubiS16)(xQuality - 1);
    shw_fn_vInternalDrawShadow(p_stVpt, p_stSO, p_stFather, lDrawMask);
    M_hEngineObject(p_stSO)->h_3dData->xShadowQuality = xQuality;
}

/* 0x1692e0 : envoie l'objet d'ombre de la trame à l'affichage, avec le matériau d'ombre du personnage et un alpha
 * global adapté (plan lointain, transparence du super-objet ou opaque)
 * EN: sends the frame's shadow object to the display, with the character's shadow material and an adapted
 * global alpha (far plane, superobject transparency or opaque) */
void SHW_fn_vSentToViewPort(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *p_stSO,
                            HIE_tdstSuperObject *p_stFather, ubiS32 lDrawMask, GEO_tdstGeometricObject *p_stObject)
{
    ubiS32 lAddedMask = 0;
    MTH_tdxReal xSavedAlpha;

    (void)p_stFather;
    SHW_g_p_stShadowMaterial = (GLI_tdstMaterial *)M_hEngineObject(p_stSO)->h_3dData->p_stShadowVisualMaterial;
    GEO_vSetVisualMaterialOfIndexedTriangles(p_stObject, SHW_g_a_xShadowElements[SHW_g_wNbShadows],
                                             SHW_g_p_stShadowMaterial);
    HIE_fn_bLoadIdentity();
    if (fn_ulStandardGameGetCustomBitsSO(p_stSO) & SHW_C_ulCustomBitZFarFade) {
        MTH_tdxReal xTransparency;

        xSavedAlpha = GLI_vGetGlobalAlpha();
        xTransparency = p_stSO->fTransparenceLevel;
        GLI_vSetGlobalAlpha(GEO_xGetZFarTransparencyLevel() * xTransparency);
        lDrawMask &= ~SHW_C_lDrawMaskCleared;
    } else if ((p_stSO->lDrawModeMask & SHW_C_lDrawModeTransparent) == 0) {
        lDrawMask &= ~SHW_C_lDrawMaskCleared;
        xSavedAlpha = GLI_vGetGlobalAlpha();
        GLI_vSetGlobalAlpha(p_stSO->fTransparenceLevel);
    } else {
        xSavedAlpha = GLI_vGetGlobalAlpha();
        GLI_vSetGlobalAlpha(SHW_C_xOpaqueAlpha);
        lAddedMask = SHW_C_lDrawMaskOpaqueShadow;
    }
    GLI_fn_vApplyChangesToObjectVerticesAndUvs(p_stObject);
    GLI_fn_vResetGliBigGlobalCurrentElementIndex();
    GLI_xSendObjectToViewportWithLights(p_stVpt, p_stObject, lDrawMask | lAddedMask);
    GLI_vSetGlobalAlpha(xSavedAlpha);
    HIE_fn_bPopMatrix();
}

/* ==== Lot affsys =====================================================================================
 * EN: ==== affsys batch ================================================================================== */

extern GLI_tdstMaterial *SHW_g_p_stSavedShadowMaterial;
extern GLD_tdstDeviceAttributes SHW_g_stDeviceAttributes;
extern GLI_tdstTexture *SHW_g_p_stShadowTexture;

ubiU8 HMU_fn_ucGetActualNormalMemoryBlockUsed(void);
ubiU8 HMU_fn_ucGetActualTempMemoryBlockUsed(void);
void HMU_fn_vSetMemoriesInFixMode(void);
void HMU_fn_vSetActualNormalMemoryBlock(ubiU8 ucBlock);
void HMU_fn_vSetActualTempMemoryBlock(ubiU8 ucBlock);
void GLI_xSetMaterialSpecularCoef(GLI_tdstMaterial *p_stMat, ubiS32 lExponent, GEO_tdstColor *p_stColor);
void GEO_vCreateGeometricObject(GEO_tdstGeometricObject **p_hObj, ubiS16 xNbPoints, ubiS16 xNbElements);
void GEO_vCreateElementIndexedTriangles(GEO_tdstGeometricObject *p_stObj, ubiS16 *p_xElem, ubiS16 xNbFaces,
                                        ubiS16 xNbElementUV, ubiS16 xNbUVSets);

#define SHW_C_xNbShadowPoints 100             /* points d'un objet d'ombre | EN: points of a shadow object */
#define SHW_C_xNbShadowFaces 48               /* faces de l'élément d'ombre | EN: faces of the shadow element */
#define SHW_C_lShadowSpecularExponent 2
#define SHW_C_ulShadowMaterialType 0xFFFFFFFFu

/* 0x1695d0 : matériau d'ombre (créé une fois, noir, texture des ombres) et objets d'ombre (créés avec bCreate,
 * en mémoire fixe), tampons de sommets recalculés à chaque trame. Sans bCreate, seulement si le matériau existe
 * déjà (réinitialisation)
 * EN: shadow material (created once, black, shadow texture) and shadow objects (created with bCreate, in fix
 * memory), vertex buffers recomputed every frame. Without bCreate, only if the material already exists
 * (reinitialization) */
void SHW_fn_vInitShadow(ubiS16 hDevice, ubiS32 bCreate)
{
    GEO_tdstColor stBlack;
    ubiU8 ucNormalBlock, ucTempBlock;
    ubiS16 i;

    if (bCreate == 0 && SHW_g_p_stShadowMaterial == NULL)
        return;
    ucNormalBlock = HMU_fn_ucGetActualNormalMemoryBlockUsed();
    ucTempBlock = HMU_fn_ucGetActualTempMemoryBlockUsed();
    HMU_fn_vSetMemoriesInFixMode();
    if (SHW_g_p_stShadowMaterial == NULL) {
        GLI_xCreateMaterial(&SHW_g_p_stShadowMaterial);
        SHW_g_p_stSavedShadowMaterial = SHW_g_p_stShadowMaterial;
    } else {
        SHW_g_p_stShadowMaterial = SHW_g_p_stSavedShadowMaterial;
    }
    stBlack.xR = 0.0f;
    stBlack.xG = 0.0f;
    stBlack.xB = 0.0f;
    stBlack.xA = 0.0f;
    GLI_xSetMaterialAmbientCoef(SHW_g_p_stShadowMaterial, &stBlack);
    GLI_xSetMaterialDiffuseCoef(SHW_g_p_stShadowMaterial, &stBlack);
    GLI_xSetMaterialSpecularCoef(SHW_g_p_stShadowMaterial, SHW_C_lShadowSpecularExponent, &stBlack);
    GLI_xSetMaterialType(SHW_g_p_stShadowMaterial, SHW_C_ulShadowMaterialType);
    GLD_bGetDeviceAttributes(hDevice, &SHW_g_stDeviceAttributes);
    GLI_xSetMaterialTexture(SHW_g_p_stShadowMaterial, SHW_g_p_stShadowTexture);
    for (i = 0; i < SHW_C_lMaxShadows; i++) {
        if (bCreate != 0 && SHW_g_a_p_stShadowObjects[i] == NULL) {
            GEO_vCreateGeometricObject(&SHW_g_a_p_stShadowObjects[i], SHW_C_xNbShadowPoints, 1);
            GEO_vCreateElementIndexedTriangles(SHW_g_a_p_stShadowObjects[i], &SHW_g_a_xShadowElements[i],
                                               SHW_C_xNbShadowFaces, SHW_C_xNbShadowPoints, 1);
        }
        GEO_vSetVisualMaterialOfIndexedTriangles(SHW_g_a_p_stShadowObjects[i], SHW_g_a_xShadowElements[i],
                                                 SHW_g_p_stShadowMaterial);
        GLI_vCreateVertexBufferForRealTimeComputedGeometricObject(SHW_g_a_p_stShadowObjects[i]);
    }
    HMU_fn_vSetActualNormalMemoryBlock(ucNormalBlock);
    HMU_fn_vSetActualTempMemoryBlock(ucTempBlock);
}

/* ==== Vague 9 : ombre plate sous un personnage ========================================================
 * EN: ==== Wave 9: flat shadow under a character ========================================================= */

extern ubiU32 HIE_g_ulPickIgnoredFlags;
extern ubiU8 HIE_g_ucPickNotPickable;

#define SHW_C_xRayStartHeight 0.3f            /* départ du rayon au-dessus du personnage ; aussi l'écart minimal
                                                 de l'ombre sous lui, et le coefficient de rétrécissement
                                                 EN: start of the ray above the character; also the minimum gap
                                                 of the shadow under it, and the shrinking coefficient */
#define SHW_C_xRayLength -30.0f               /* rayon vertical vers le bas | EN: vertical ray downward */
#define SHW_C_xMinGroundNormalZ 0.5f          /* sol : composante verticale de la normale au-delà
                                               * EN: ground: vertical component of the normal above */
#define SHW_C_xMinAxisComponent 0.1f          /* axe X du personnage presque vertical : remplacé
                                               * EN: X axis of the character nearly vertical: replaced */
#define SHW_C_xDefaultAxisComponent 0.70710677f /* … par la diagonale (1/√2, 1/√2)
                                                 * EN: … by the diagonal (1/√2, 1/√2) */
#define SHW_C_xShadowAboveGround 0.06f        /* ombre décollée du sol | EN: shadow lifted off the ground */
#define SHW_C_ulCustomBitShadowReceiver 0x00000200u /* bits personnalisés : reçoit les ombres (supposé)
                                                     * EN: custom bits: receives shadows (assumed) */
#define SHW_C_ucMiscFlagShadowReceiver 0x04   /* ucMiscFlags (C_ucMiscFlag_ZdeInClashTest dans src/ai_engine)
                                               * EN: ucMiscFlags (C_ucMiscFlag_ZdeInClashTest in src/ai_engine) */
#define SHW_C_ulFlagNoShadow 0x00000020u      /* HIE_tdstSuperObject.ulFlags : pas d'ombre (supposé)
                                               * EN: HIE_tdstSuperObject.ulFlags: no shadow (assumed) */
#define SHW_C_ulTypeActor 0x00000002u        /* ulTypeOfLinkedObject du père : personnage (l'ombre tombe sur lui)
                                              * EN: ulTypeOfLinkedObject of the parent: character (the shadow falls
                                              * on it) */
#define SHW_C_ulPickIgnoreCharacters 0x80u    /* HIE_g_ulPickIgnoredFlags pendant les tests contre le décor
                                               * EN: HIE_g_ulPickIgnoredFlags during the tests against the scenery */
#define SHW_C_lDrawModeSinusEffect ((ubiS32)0x80000000) /* lDrawModeMask : touché par l'effet sinusoïdal (supposé)
                                                         * EN: lDrawModeMask: affected by the sine effect (assumed) */
#define SHW_C_xNoShadowQuality 0
#define SHW_C_lNbShadowQuadPoints 4
#define SHW_C_xNbShadowQuadFaces 2

static MTH_tdxReal SHW_fn_xAbs(MTH_tdxReal x)
{
    return R3_BitsFloat(R3_FloatBits(x) & 0x7FFFFFFFu);
}

/* Rayon lancé sous le personnage et son résultat | EN: Ray cast under the character and its result */
typedef struct SHW_tdstShadowRay {
    MTH3D_tdstVector stNormal;                /* normale au point touché | EN: normal at the hit point */
    MTH3D_tdstVector stStart;
    MTH3D_tdstVector stVector;
    MTH3D_tdstVector stHit;                   /* point touché | EN: hit point */
    HIE_tdstSuperObject *hHitSO;              /* super-objet touché | EN: superobject hit */
} SHW_tdstShadowRay;

/* Le rayon touche-t-il hTarget sur un sol (normale assez verticale) ?
 * EN: Does the ray hit hTarget on a ground (fairly vertical normal)? */
static ubiS32 SHW_fn_bRayHitsGround(SHW_tdstShadowRay *p_stRay, HIE_tdstSuperObject *hTarget)
{
    if (!HIE_bIntersectSegmentWithFirstSuperObject(&p_stRay->stStart, &p_stRay->stVector, hTarget, &p_stRay->stHit,
                                                   &p_stRay->stNormal, &p_stRay->hHitSO, NULL))
        return 0;
    return p_stRay->stNormal.xZ > SHW_C_xMinGroundNormalZ;
}

/* Le personnage hCharacter reçoit-il les ombres, et le rayon touche-t-il son sol ?
 * EN: Does character hCharacter receive shadows, and does the ray hit its ground? */
static ubiS32 SHW_fn_bRayHitsCharacter(SHW_tdstShadowRay *p_stRay, HIE_tdstSuperObject *hCharacter)
{
    if (!(fn_ulStandardGameGetCustomBitsSO(hCharacter) & SHW_C_ulCustomBitShadowReceiver))
        return 0;
    if (!(M_hStdGame(hCharacter)->ucMiscFlags & SHW_C_ucMiscFlagShadowReceiver))
        return 0;
    return SHW_fn_bRayHitsGround(p_stRay, hCharacter);
}

/* Rayon contre les personnages du secteur hSector (sauf hExcept si bExcept)
 * EN: Ray against the characters of sector hSector (except hExcept if bExcept) */
static ubiS32 SHW_fn_bRayHitsSectorCharacters(SHW_tdstShadowRay *p_stRay, HIE_tdstSuperObject *hSector,
                                              ubiS32 bExcept, HIE_tdstSuperObject *hExcept)
{
    SECT_tdstListOfSOCharacters *hNode;
    HIE_tdstSuperObject *hCharacter;
    ubiS32 bHit = 0;

    for (hNode = SECT_M_Sector(hSector)->stListOfCharacters.hFirstElement; hNode != NULL;
         hNode = hNode->hNextBrother) {
        hCharacter = hNode->hPointerOfCharacter;
        if (bExcept == 0 || hCharacter != hExcept)
            bHit |= SHW_fn_bRayHitsCharacter(p_stRay, hCharacter);
    }
    return bHit;
}

/* Rayon contre le monde autour du personnage : personnages du secteur, décor du secteur, personnages des secteurs
 * en interaction d'activité dont la boîte est traversée, décor des secteurs en interaction de collision
 * EN: Ray against the world around the character: characters of the sector, scenery of the sector, characters
 * of the sectors in activity interaction whose box is crossed, scenery of the sectors in collision
 * interaction */
static ubiS32 SHW_fn_bRayHitsWorld(SHW_tdstShadowRay *p_stRay, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hSector)
{
    SECT_tdstSectorInteractionNode *p_stNode;
    SECT_tdstSector *p_stOther;
    MTH3D_tdstVector stMin, stMax;
    ubiS32 bHit, lCount;

    bHit = SHW_fn_bRayHitsSectorCharacters(p_stRay, hSector, 1, hSO);
    HIE_g_ulPickIgnoredFlags = SHW_C_ulPickIgnoreCharacters;
    bHit |= SHW_fn_bRayHitsGround(p_stRay, hSector);
    HIE_g_ulPickIgnoredFlags = 0;
    lCount = SECT_M_Sector(hSector)->stActivityInteractions.lNumberOfElements;
    p_stNode = SECT_M_Sector(hSector)->stActivityInteractions.hFirstElement;
    for (; lCount > 0; p_stNode = p_stNode->hNextBrother, lCount--) {
        p_stOther = SECT_M_Sector(p_stNode->hSector);
        SECT_fn_vGetMinPointInBorder(p_stOther, &stMin);
        SECT_fn_vGetMaxPointInBorder(p_stOther, &stMax);
        if (INT_fn_bDetectIntersectSegmentWithBox(&p_stRay->stStart, &p_stRay->stVector, &stMin, &stMax, NULL))
            bHit |= SHW_fn_bRayHitsSectorCharacters(p_stRay, p_stNode->hSector, 0, NULL);
    }
    HIE_g_ulPickIgnoredFlags = SHW_C_ulPickIgnoreCharacters;   /* (laissé ainsi au retour)
                                                                * EN: (left this way on return) */
    lCount = SECT_M_Sector(hSector)->stCollisionInteractions.lNumberOfElements;
    p_stNode = SECT_M_Sector(hSector)->stCollisionInteractions.hFirstElement;
    for (; lCount > 0; p_stNode = p_stNode->hNextBrother, lCount--)
        bHit |= SHW_fn_bRayHitsGround(p_stRay, p_stNode->hSector);
    return bHit;
}

/* Hauteur de l'ombre avec l'effet sinusoïdal (eau) : selon l'état de l'effet et l'objet touché, relevée de
 * l'amplitude, sans dépasser le départ du rayon moins l'écart minimal
 * EN: Height of the shadow with the sine effect (water): depending on the state of the effect and the object
 * hit, raised by the amplitude, without exceeding the start of the ray minus the minimum gap */
static void SHW_fn_vApplySinusEffect(SHW_tdstShadowRay *p_stRay)
{
    ubiU8 ucState = GLI_g_ucSinusEffectState;
    MTH_tdxReal xZ;

    if (!((ucState == 1 && !(p_stRay->hHitSO->lDrawModeMask & SHW_C_lDrawModeSinusEffect))
          || ((ubiS8)ucState == 2 && (p_stRay->hHitSO->lDrawModeMask & SHW_C_lDrawModeSinusEffect))
          || (ubiS8)ucState == 3))
        return;
    xZ = p_stRay->stHit.xZ + GLI_g_stSinusAmplitude.xY;
    p_stRay->stHit.xZ = xZ;
    if (p_stRay->stStart.xZ - xZ < SHW_C_xRayStartHeight)
        p_stRay->stHit.xZ = p_stRay->stStart.xZ - SHW_C_xRayStartHeight;
}

/* Point du quadrilatère d'ombre décalé de (xDX, xDY) du point touché, posé sur le plan du sol
 * EN: Point of the shadow quad offset by (xDX, xDY) from the hit point, laid on the ground plane */
static void SHW_fn_vGroundPoint(SHW_tdstShadowRay *p_stRay, MTH3D_tdstVector *p_stPoint, MTH_tdxReal xDX,
                                MTH_tdxReal xDY, MTH_tdxReal xInvNormalZ)
{
    MTH_tdxReal xHitX = p_stRay->stHit.xX, xHitY = p_stRay->stHit.xY, xX, xY;

    xY = xHitY + xDY;
    xX = xHitX + xDX;
    p_stPoint->xY = xY;
    p_stPoint->xX = xX;
    p_stPoint->xZ = -R3_FMS(xInvNormalZ,
                            R3_FMA(p_stRay->stNormal.xX, xX - xHitX, p_stRay->stNormal.xY * (xY - xHitY)),
                            p_stRay->stHit.xZ);
}

/* Point opposé (symétrique par rapport au point touché) | EN: Opposite point (symmetric about the hit point) */
static void SHW_fn_vOppositePoint(MTH3D_tdstVector *p_stPoint, MTH3D_tdstVector *p_stDoubleHit)
{
    p_stPoint->xX = p_stDoubleHit->xX - p_stPoint->xX;
    p_stPoint->xY = p_stDoubleHit->xY - p_stPoint->xY;
    p_stPoint->xZ = p_stDoubleHit->xZ - p_stPoint->xZ;
}

static void SHW_fn_vSetUV(GEO_tdstGeometricObject *p_stObj, ubiS16 xIndex, MTH_tdxReal xU, MTH_tdxReal xV)
{
    ACP_tdst2DUVValues stUV;

    stUV.xU = xU;
    stUV.xV = xV;
    GEO_vSetUVOfIndexedTriangles(p_stObj, 0, xIndex, &stUV);
}

/* 0x1687f0 : ombre plate d'un personnage : s'il en a déjà une dans la trame, elle est renvoyée telle quelle ; sinon
 * (au plus 10, et selon ses drapeaux et sa qualité d'ombre), un rayon vertical cherche le sol sous lui (père,
 * ou personnages et décor de son secteur et des secteurs voisins) et un quadrilatère texturé est posé sur le plan
 * du sol, orienté selon son axe X et rétréci avec la hauteur, puis envoyé à l'affichage.
 * EN: flat shadow of a character: if it already has one in the frame, it is returned as is; otherwise (at most
 * 10, and depending on its flags and shadow quality), a vertical ray looks for the ground under it (parent,
 * or characters and scenery of its sector and neighboring sectors) and a textured quad is laid on the
 * ground plane, oriented along its X axis and shrunk with height, then sent to the display. */
void shw_fn_vInternalDrawShadow(GLD_tdstViewportAttributes *p_stVpt, HIE_tdstSuperObject *p_stSO,
                                HIE_tdstSuperObject *p_stFather, ubiS32 lDrawMask)
{
    tdst3dData *p_st3dData = M_hEngineObject(p_stSO)->h_3dData;
    ubiS16 xQuality = p_st3dData->xShadowQuality;
    SHW_tdstShadowRay stRay;
    GEO_tdstGeometricObject *p_stObj;
    MAT_tdstTransformation *p_stMatrix;
    HIE_tdstSuperObject *hFather;
    MTH3D_tdstVector stAxis, stPoint, stDoubleHit;
    MTH_tdxReal xScaleX, xScaleY, xInvNormalZ, xInvNorm, xShrink, xXX, xXY, xYX, xYY;
    ubiS32 bHit = 0, i, lNb;

    stRay.hHitSO = NULL;
    if (p_st3dData->p_stShadowVisualMaterial == NULL)
        return;
    /* déjà une ombre dans la trame : la même | EN: already a shadow in the frame: the same one */
    lNb = SHW_g_wNbShadows;
    for (i = 0; i < lNb; i++) {
        if (SHW_g_a_p_stShadowCharacters[i] == p_stSO) {
            HIE_g_ucPickNotPickable = 1;
            SHW_fn_vSentToViewPort(p_stVpt, p_stSO, p_stFather, lDrawMask, SHW_g_a_p_stShadowObjects[i]);
            HIE_g_ucPickNotPickable = 0;
            return;
        }
    }
    if (p_stSO->ulFlags & SHW_C_ulFlagNoShadow)
        return;
    if (!(M_hStdGame(p_stSO)->ucMiscFlags & SHW_C_ucMiscFlagShadowReceiver))
        return;
    if ((fn_ulStandardGameGetCustomBitsSO(p_stSO) & SHW_C_ulCustomBitZFarFade) && GEO_xGetZFarTransparencyLevel() == 0.0f)
        return;
    if (xQuality == SHW_C_xNoShadowQuality || xQuality == SHW_C_xDynamicShadowQuality)
        return;
    HIE_g_ucPickNotPickable = 1;
    if (SHW_g_wNbShadows < SHW_C_lMaxShadows) {
        lNb = SHW_g_wNbShadows;
        p_stObj = SHW_g_a_p_stShadowObjects[lNb];
        stRay.stHit.xX = 0.0f;
        stRay.stHit.xY = 0.0f;
        stRay.stHit.xZ = 0.0f;
        stRay.stNormal.xX = 0.0f;
        stRay.stNormal.xY = 0.0f;
        stRay.stNormal.xZ = 0.0f;
        p_stMatrix = (MAT_tdstTransformation *)p_stSO->hGlobalMatrix;
        stRay.stStart.xX = p_stMatrix->stTransformMatrix.stCol_3.xX;
        stRay.stStart.xY = p_stMatrix->stTransformMatrix.stCol_3.xY;
        stRay.stStart.xZ = p_stMatrix->stTransformMatrix.stCol_3.xZ;
        SHW_g_a_p_stShadowCharacters[lNb] = p_stSO;
        stRay.stStart.xZ = stRay.stStart.xZ + SHW_C_xRayStartHeight;
        xScaleX = SHW_fn_xAbs(M_hEngineObject(p_stSO)->h_3dData->xShadowScaleX);
        xScaleY = SHW_fn_xAbs(M_hEngineObject(p_stSO)->h_3dData->xShadowScaleY);
        stRay.stVector.xX = 0.0f;
        stRay.stVector.xY = 0.0f;
        stRay.stVector.xZ = SHW_C_xRayLength;
        HIE_g_ulPickIgnoredFlags = 0;

        /* sol sous le personnage | EN: ground under the character */
        hFather = p_stSO->hFather;
        if (hFather->ulTypeOfLinkedObject & SHW_C_ulTypeActor)
            bHit = SHW_fn_bRayHitsCharacter(&stRay, hFather);
        else
            bHit = SHW_fn_bRayHitsWorld(&stRay, p_stSO, p_stFather);

        if (bHit != 0 && stRay.stNormal.xZ > SHW_C_xMinGroundNormalZ) {
            xInvNormalZ = 1.0f / stRay.stNormal.xZ;
            /* axe X du personnage dans le plan horizontal, normé
             * EN: X axis of the character in the horizontal plane, normalized */
            MAT_fn_vGetRotationVectors(p_stMatrix, &stAxis, &stPoint, &stPoint);
            stAxis.xZ = 0.0f;
            if (SHW_fn_xAbs(stAxis.xX) < SHW_C_xMinAxisComponent && SHW_fn_xAbs(stAxis.xY) < SHW_C_xMinAxisComponent) {
                stAxis.xX = SHW_C_xDefaultAxisComponent;
                stAxis.xY = SHW_C_xDefaultAxisComponent;
            }
            xInvNorm = 1.0f / (MTH_tdxReal)sqrt(stAxis.xZ * stAxis.xZ + (stAxis.xX * stAxis.xX + stAxis.xY * stAxis.xY));
            xShrink = 1.0f / R3_FMA(SHW_C_xRayStartHeight, stRay.stStart.xZ - stRay.stHit.xZ, 1.0f);
            stAxis.xX = stAxis.xX * xInvNorm;
            stAxis.xY = xInvNorm * stAxis.xY;
            stAxis.xZ = xInvNorm * stAxis.xZ;
            xScaleX = xScaleX * xShrink;
            xScaleY = xScaleY * xShrink;
            xXX = xScaleX * stAxis.xX;
            xYX = xScaleY * stAxis.xX;
            xXY = xScaleX * stAxis.xY;
            xYY = xScaleY * stAxis.xY;
            SHW_fn_vApplySinusEffect(&stRay);

            /* quadrilatère : points 0 et 2, puis 1 et 3, opposés deux à deux autour du point touché
             * EN: quad: points 0 and 2, then 1 and 3, opposite in pairs around the hit point */
            stRay.stHit.xZ = stRay.stHit.xZ + SHW_C_xShadowAboveGround;
            SHW_fn_vGroundPoint(&stRay, &stPoint, xXX - xYY, xXY + xYX, xInvNormalZ);
            GEO_vSetPointOfObject(p_stObj, &stPoint, 0);
            SHW_fn_vSetUV(p_stObj, 0, 0.0f, 0.0f);
            stDoubleHit.xX = 2.0f * stRay.stHit.xX;
            stDoubleHit.xY = 2.0f * stRay.stHit.xY;
            stDoubleHit.xZ = 2.0f * stRay.stHit.xZ;
            SHW_fn_vOppositePoint(&stPoint, &stDoubleHit);
            GEO_vSetPointOfObject(p_stObj, &stPoint, 2);
            SHW_fn_vSetUV(p_stObj, 2, 1.0f, 1.0f);
            SHW_fn_vGroundPoint(&stRay, &stPoint, xXX + xYY, xXY - xYX, xInvNormalZ);
            GEO_vSetPointOfObject(p_stObj, &stPoint, 1);
            SHW_fn_vSetUV(p_stObj, 1, 1.0f, 0.0f);
            SHW_fn_vOppositePoint(&stPoint, &stDoubleHit);
            GEO_vSetPointOfObject(p_stObj, &stPoint, 3);
            SHW_fn_vSetUV(p_stObj, 3, 0.0f, 1.0f);
            GEO_vSetFaceOfIndexedTriangles(p_stObj, 0, 0, 0, 3, 1);
            GEO_vSetIndexedUVOfFaceOfIndexedTriangles(p_stObj, 0, 0, 0, 3, 1);
            GEO_vSetFaceOfIndexedTriangles(p_stObj, 0, 1, 1, 3, 2);
            GEO_vSetIndexedUVOfFaceOfIndexedTriangles(p_stObj, 0, 1, 1, 3, 2);
            p_stObj->xNbPoints = SHW_C_lNbShadowQuadPoints;
            ((GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[0])->xNbFaces = SHW_C_xNbShadowQuadFaces;
            SHW_fn_vSentToViewPort(p_stVpt, p_stSO, p_stFather, lDrawMask, p_stObj);
            SHW_g_wNbShadows++;
        }
    }
    HIE_g_ucPickNotPickable = 0;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
HIE_tdstSuperObject *SHW_g_a_p_stShadowCharacters[SHW_C_lMaxShadows];   /* données+0x1f8a10 */
GEO_tdstGeometricObject *SHW_g_a_p_stShadowObjects[SHW_C_lMaxShadows];   /* données+0x1f8a50 */
ubiS16 SHW_g_a_xShadowElements[SHW_C_lMaxShadows];   /* données+0x1f8a38 */
GLI_tdstMaterial *SHW_g_p_stSavedShadowMaterial;   /* données+0x44ec */
GLI_tdstMaterial *SHW_g_p_stShadowMaterial;   /* données+0x1f8a7c */
GLI_tdstTexture *SHW_g_p_stShadowTexture;   /* données+0x1f8a08 */
GLD_tdstDeviceAttributes SHW_g_stDeviceAttributes;   /* données+0x1f8a80 */
ubiS16 SHW_g_wNbShadows;   /* données+0x1f8a78 */
#endif /* R3_NATIVE */
