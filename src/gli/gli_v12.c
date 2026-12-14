/*
 * gli_v12.c — vague 12 (lot gli_sprites) : envoi d'un élément de triangles indexés au générateur de sprites
 * (particules semées sur les faces : herbe, fleurs…).
 * Globales : src/gli/globals.tsv.
 */
#include "gli.h"
#include "gli_dx8.h"
#include "../fx/fx.h"
#include "../isi/isi.h"
#include "../platform/r3_port.h"

extern void *GLI_g_p_stCurrentIPO;
extern ubiU8 GLI_g_bWorldSpritesInDrawing;
extern float GLI_g_a512_xOverLightCoef[];
#ifdef R3_NATIVE
void R3N_fn_vXboxGradeRLI(ubiU32 *d_ulColors, ubiU32 ulNb);
#endif

/* État du générateur de sprites (rôles supposés ; définitions natives générées par tools/native/gen_globals.py) */
extern ubiU32 GLI_g_bSpriteGenAnimated;       /* données+0x19a618 */
extern ubiU32 GLI_g_ulSpriteGenUnknown19a61c; /* données+0x19a61c */
extern ubiU32 GLI_g_ulSpriteGenNbToDraw;      /* données+0x19a620 */
extern ubiU32 GLI_g_ulSpriteGenPass;   /* données+0x19a624 */
extern ubiU32 GLI_g_ulSpriteGenNbPasses;      /* données+0x19a628 */
extern ubiU32 GLI_g_ulSpriteGenTotal;  /* données+0x19a5fc */
extern ubiU32 GLI_g_ulSpriteGenMax;    /* données+0x10308 */
extern ubiU32 GLI_g_bSpriteGen3D;      /* données+0x1030c */


void *IPO_fn_hGetRadiosity(void *hIPO);
ISI_tdstColor_GLI *ISI_fn_dGetVertexRLI(void *hISI);
void J_RemoveRedundantSprites(J_ParticleSprite *d_stSprites, ubiU32 ulNb);
ubiU32 J_CreateParticlesOnFace(J_ParticleSprite *d_stSprites, ubiU32 ulMax, J_ParticleFace *p_stFace,
                               float xKeyStep, float xValueStep, float xParam1, float xParam2);
/* Dessin d'une liste de sprites (non recompilées) : plats ou en 3D, animés ou non */
void J_Draw3DSpriteGenListAnimated(GLI_tdstMaterial *p_stMat, J_ParticleSprite *d_stSprites, ubiU32 ulNb);
void J_Draw3DSpriteGenList(GLI_tdstMaterial *p_stMat, J_ParticleSprite *d_stSprites, ubiU32 ulNb);
void J_DrawSpriteGenListAnimated(GLI_tdstMaterial *p_stMat, J_ParticleSprite *d_stSprites, ubiU32 ulNb);
void J_DrawSpriteGenList(GLI_tdstMaterial *p_stMat, J_ParticleSprite *d_stSprites, ubiU32 ulNb);

#define GLI_C_lNbSpriteGenSprites 8192          /* place des sprites (le semis en remplit au plus 8191) */
#define GLI_C_lMaxSpriteGenSprites 8191
#define GLI_C_ulSpriteGenDefaultMax 10000       /* GLI_g_ulSpriteGenMax, posé à chaque envoi (supposé : plafond) */
#define GLI_C_xSpriteGenFarDistance 70.0f       /* au-delà (distance à la sphère englobante) : rien n'est envoyé */
#define GLI_C_xSpriteGenFadeStart 30.0f         /* au-delà : nombre de sprites dessinés réduit linéairement… */
#define GLI_C_xSpriteGenFadeLength 40.0f        /* … jusqu'à 0 à 30 + 40 */
#define GLI_C_xSpriteGenMinStep 0.1f            /* pas minimal du semis */
#define GLI_C_xSpriteGenTimeScale 1000.0f       /* GLI_g_xCurrentTime × vitesse de défilement des coordonnées */
#define GLI_C_xSpriteGenNoRLIAlpha 0.1f         /* alpha des sommets sans éclairage précalculé */
#define GLI_C_xRLIToUnit (1.0f / 255.0f)
#define GLI_C_xRLIAlphaOffset 1.0f              /* alpha = 1 + A / 255 (puis borné à 1) */
#define GLI_C_xOverLightLimit 0.5f              /* clarté au-delà de laquelle le coefficient vaut 1 */
#define GLI_C_xOverLightIndexScale 255.0f

/* Sprites semés gardés dans l'élément (p_stDX8Data) quand les coordonnées de texture ne défilent pas : le semis
 * n'est fait qu'une fois (426000 octets, mémoire HMU, canal 1) */
typedef struct GLI_tdstSpriteGenCache {
    ubiU32 ulNbSprites;                       /* +0x00 */
    ubiU8 aUnknown04[0x10 - 0x04];
    J_ParticleSprite a_stSprites[GLI_C_lNbSpriteGenSprites]; /* +0x10 */
} GLI_tdstSpriteGenCache;
R3_CHECK_OFFSET(GLI_tdstSpriteGenCache, a_stSprites, 0x10);
_Static_assert(sizeof(GLI_tdstSpriteGenCache) == 426000, "GLI_tdstSpriteGenCache");

/* fsel de l'original : xTest >= 0 ? xIfPositive : xOtherwise */
#define GLI_M_FSelV12(xTest, xIfPositive, xOtherwise) (((xTest) >= 0.0f) ? (xIfPositive) : (xOtherwise))

/* Composante d'éclairage précalculé : octet signé ramené entre 0 et 1, négatif mis à 0 (test du bit de signe) */
static float GLI_fn_xRLIComponent(ubiS16 xValue)
{
    float xC = GLI_C_xRLIToUnit * (float)xValue;

    if (xC < 0.0f)
        xC = 0.0f;
    return xC;
}

/* Borne *p_x entre 0 et 1 (ordre des tests de l'original) */
static void GLI_fn_vClampUnit(float *p_x)
{
    if (*p_x < 0.0f)
        *p_x = 0.0f;
    if (*p_x > 1.0f)
        *p_x = 1.0f;
}

/* Couleur (attributs) du sommet xPoint d'une face d'après l'éclairage précalculé hRLI : chaque composante au carré,
 * multipliée par le coefficient de surbrillance de la clarté (moyenne du max et du min, divisée par 4) ; alpha d'après
 * l'éclairage et la transparence du sommet (première liste de l'objet en cours). Tout est borné entre 0 et 1. */
static void GLI_fn_vSpriteGenVertexColor(void *hRLI, ubiS16 xPoint, float *a4_xAttrib)
{
    ISI_tdstColor_GLI *p_stRLI = &ISI_fn_dGetVertexRLI(hRLI)[xPoint];
    MTH_tdxReal **d_p_xVT = (MTH_tdxReal **)GLI_BIG_GLOBALS->p_stCurrentObject->d_dfVertexTransparency;
    float xVT = 1.0f, xR, xG, xB, xMax, xMin, xLight, xCoef;
    int i;

    if (d_p_xVT != NULL && d_p_xVT[0] != NULL)
        xVT = d_p_xVT[0][xPoint];
    xR = GLI_fn_xRLIComponent(p_stRLI->xR);
    xG = GLI_fn_xRLIComponent(p_stRLI->xG);
    xB = GLI_fn_xRLIComponent(p_stRLI->xB);
    xMax = GLI_M_FSelV12(xB - xG, xB, xG);
    if (xR > xMax)
        xMax = xR;
    xMin = GLI_M_FSelV12(xG - xB, xB, xG);
    if (xR < xMin)
        xMin = xR;
    xLight = GLI_C_xOverLightLimit * (GLI_C_xOverLightLimit * (xMax + xMin));
    if (xLight > GLI_C_xOverLightLimit)
        xCoef = 1.0f;
    else
        xCoef = GLI_g_a512_xOverLightCoef[R3_FloatToS32(GLI_C_xOverLightIndexScale * xLight)];
    a4_xAttrib[0] = xCoef * (xR * xR);
    a4_xAttrib[1] = xCoef * (xG * xG);
    a4_xAttrib[2] = xCoef * (xB * xB);
    a4_xAttrib[3] = R3_FMA(GLI_C_xRLIToUnit, (float)p_stRLI->xA, GLI_C_xRLIAlphaOffset) * xVT;
    for (i = 0; i < 4; i++)
        GLI_fn_vClampUnit(&a4_xAttrib[i]);
}

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) */
static ubiU32 GLI_fn_ulFloatToU32V12(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* 0x112450 : sprites semés sur les faces de l'élément (objet en cours de GLI_BIG_GLOBALS) puis dessinés. Rien si
 * la sphère englobante de l'objet est à plus de 70 de la caméra. Semis : pas (diffus R, diffus G du matériau, 0,1
 * au moins), paramètres (ambiant B, ambiant A), coordonnées de texture décalées du défilement de l'étage 0 ; couleur
 * des sommets d'après l'éclairage précalculé de l'objet instancié en cours. Si l'étage 0 ne défile pas, le semis est
 * fait une fois et gardé dans l'élément (p_stDX8Data). Au-delà de 30, le nombre de sprites dessinés décroît. Le
 * dessin est fait en lNumberOfDisplayNode passes (1 au moins) ; la passe n dessine les sprites n et suivants. */
void GLI_vSendEITToSpriteGenerator(GEO_tdstElementIndexedTriangles *p_stElement)
{
    J_ParticleSprite a_stLocalSprites[GLI_C_lNbSpriteGenSprites];
    GLI_tdstSpriteGenCache *p_stNewCache = NULL;
    ubiU32 bStatic = 0;
    GLI_tdstSpriteGenCache *p_stCache;
    MTH3D_tdstVector *d_stPoints;
    GEO_tdstGeometricObject *p_stObj;
    GLI_tdstMaterial *p_stMat;
    MAT_tdstTransformation stInvCamera;
    MTH3D_tdstVector stCenter, stCamera;
    J_ParticleSprite *d_stSprites;
    J_ParticleFace stFace;
    GEO_tdstTripledIndex *p_stFace, *p_stUV;
    ACP_tdst2DUVValues *d_stUV;
    void *hRLI;
    float xRadius, xDistance, xKeyStep, xValueStep, xParam1, xParam2, xTime, xScrollU, xScrollV;
    ubiU32 ulNbSprites = 0, ulFace, ulNbPasses, ulNbToDraw, ulPass;
    int k;

    d_stPoints = GLI_BIG_GLOBALS->p_stCurrentObject->d_stListOfPoints;
    p_stCache = (GLI_tdstSpriteGenCache *)p_stElement->p_stDX8Data;
    hRLI = GLI_g_p_stCurrentIPO != NULL ? IPO_fn_hGetRadiosity(GLI_g_p_stCurrentIPO) : NULL;

    /* distance de la caméra à la sphère englobante de l'objet */
    p_stObj = GLI_BIG_GLOBALS->p_stCurrentObject;
    xRadius = p_stObj->xBoundingSphereRadius;
    MAT_fn_vFastInvert(&stInvCamera, GLI_BIG_GLOBALS->p_stCameraMatrix);
    stCamera.xX = stInvCamera.stTransformMatrix.stCol_3.xX;
    stCamera.xY = stInvCamera.stTransformMatrix.stCol_3.xY;
    stCamera.xZ = stInvCamera.stTransformMatrix.stCol_3.xZ;
    MAT_fn_vApplyOnVertex(&stCenter, GLI_BIG_GLOBALS->p_stCurrentMatrix, &p_stObj->stBoundingSphereCenter);
    stCenter.xX = stCenter.xX - stCamera.xX;
    stCenter.xY = stCenter.xY - stCamera.xY;
    stCenter.xZ = stCenter.xZ - stCamera.xZ;
    xDistance = (float)sqrt(stCenter.xZ * stCenter.xZ + (stCenter.xX * stCenter.xX + stCenter.xY * stCenter.xY))
                - xRadius;
    GLI_g_ulSpriteGenUnknown19a61c = 0;
    GLI_g_ulSpriteGenNbToDraw = 0;
    GLI_g_ulSpriteGenMax = GLI_C_ulSpriteGenDefaultMax;
    GLI_g_ulSpriteGenNbPasses = 0;
    if (xDistance > GLI_C_xSpriteGenFarDistance)
        return;

    GLI_g_bSpriteGenAnimated = 0;
    if (GLI_Material_IsAnimatedSpriteGenerator(p_stElement->hMaterial))
        GLI_g_bSpriteGenAnimated = 1;
    GLI_g_bSpriteGen3D = 0;
    if (GLI_Material_Is3DSpriteGenerator(p_stElement->hMaterial))
        GLI_g_bSpriteGen3D = 1;
    p_stMat = p_stElement->hMaterial;
    if (0.0f == p_stMat->a_stMultiMaterial[0].xPosU && 0.0f == p_stMat->a_stMultiMaterial[0].xPosV)
        bStatic = 1;

    if (p_stCache != NULL && bStatic != 0) {
        /* semis déjà fait */
        ulNbSprites = p_stCache->ulNbSprites;
        d_stSprites = p_stCache->a_stSprites;
    } else {
        if (bStatic != 0) {
            p_stCache = (GLI_tdstSpriteGenCache *)HMU_fn_p_vMalloc(sizeof(GLI_tdstSpriteGenCache), 1);
            memset(&p_stCache->a_stSprites[0], 0, 20);   /* position et 8 octets suivants du premier sprite */
            d_stSprites = p_stCache->a_stSprites;
            p_stNewCache = p_stCache;
            p_stElement->p_stDX8Data = p_stCache;
        } else {
            d_stSprites = a_stLocalSprites;
        }
        p_stMat = p_stElement->hMaterial;
        xKeyStep = p_stMat->stDiffuse.xR;
        xValueStep = p_stMat->stDiffuse.xG;
        xParam1 = p_stMat->stAmbient.xB;
        xParam2 = p_stMat->stAmbient.xA;
        if (!(xKeyStep > GLI_C_xSpriteGenMinStep))
            xKeyStep = GLI_C_xSpriteGenMinStep;
        if (!(xValueStep > GLI_C_xSpriteGenMinStep))
            xValueStep = GLI_C_xSpriteGenMinStep;
        xTime = GLI_C_xSpriteGenTimeScale * GLI_g_xCurrentTime;
        xScrollU = xTime * p_stMat->a_stMultiMaterial[0].xPosU;
        xScrollV = xTime * p_stMat->a_stMultiMaterial[0].xPosV;
        p_stFace = p_stElement->d_stListOfFacesTripled;
        p_stUV = p_stElement->d_stListOfFacesTripledIndexOfUV;
        d_stUV = p_stElement->d_stListOfUV;
        /* sic : l'original n'écrit jamais la 4e composante des sommets de la face, que J_CreateParticlesOnFace
         * interpole pourtant dans les sprites (reste de pile) ; mise à 0 ici */
        for (k = 0; k < 3; k++)
            stFace.a3_a4_xPoint[k][3] = 0.0f;
        for (ulFace = 0; ulFace < (ubiU32)(ubiS32)p_stElement->xNbFaces; ulFace++, p_stFace++, p_stUV++) {
            for (k = 0; k < 3; k++) {
                MTH3D_tdstVector *p_stPoint = &d_stPoints[p_stFace->a3_xIndex[k]];

                stFace.a3_a4_xPoint[k][0] = p_stPoint->xX;
                stFace.a3_a4_xPoint[k][1] = p_stPoint->xY;
                stFace.a3_a4_xPoint[k][2] = p_stPoint->xZ;
            }
            if (hRLI == NULL) {
                for (k = 0; k < 3; k++) {
                    stFace.a3_a4_xAttrib[k][0] = 1.0f;
                    stFace.a3_a4_xAttrib[k][1] = 1.0f;
                    stFace.a3_a4_xAttrib[k][2] = 1.0f;
                    stFace.a3_a4_xAttrib[k][3] = GLI_C_xSpriteGenNoRLIAlpha;
                }
            } else {
                for (k = 0; k < 3; k++)
                    GLI_fn_vSpriteGenVertexColor(hRLI, p_stFace->a3_xIndex[k], stFace.a3_a4_xAttrib[k]);
            }
            for (k = 0; k < 3; k++) {
                stFace.a3_stKey[k].xKey = xScrollU + d_stUV[p_stUV->a3_xIndex[k]].xU;
                stFace.a3_stKey[k].xValue = xScrollV + d_stUV[p_stUV->a3_xIndex[k]].xV;
            }
            ulNbSprites += J_CreateParticlesOnFace(&d_stSprites[ulNbSprites], GLI_C_lMaxSpriteGenSprites - ulNbSprites,
                                                   &stFace, xKeyStep, xValueStep, xParam1, xParam2);
        }
        J_RemoveRedundantSprites(d_stSprites, ulNbSprites);
        if (bStatic != 0) {
            d_stSprites = p_stCache->a_stSprites;
            p_stNewCache->ulNbSprites = ulNbSprites;
        }
    }

    /* nombre de sprites dessinés, passes de dessin */
    GLI_g_ulSpriteGenTotal += ulNbSprites;
    if (xDistance > GLI_C_xSpriteGenFadeStart)
        GLI_g_ulSpriteGenNbToDraw = GLI_fn_ulFloatToU32V12(
            (1.0f - (xDistance - GLI_C_xSpriteGenFadeStart) / GLI_C_xSpriteGenFadeLength) * (float)ulNbSprites);
    else
        GLI_g_ulSpriteGenNbToDraw = ulNbSprites;
    ulNbPasses = p_stElement->hMaterial->lNumberOfDisplayNode;
    if (ulNbPasses == 0)
        ulNbPasses = 1;
    GLI_g_ulSpriteGenPass = 0;
    GLI_g_ulSpriteGenNbPasses = ulNbPasses;
    GLI_g_bWorldSpritesInDrawing = 1;
    while (GLI_g_ulSpriteGenPass < GLI_g_ulSpriteGenNbPasses) {
        if (GLI_g_bSpriteGenAnimated != 0)
            GLI_BIG_GLOBALS->xGlobalAlpha = 1.0f;   /* sprites animés : alpha global plein */
        ulNbToDraw = GLI_g_ulSpriteGenNbToDraw;
        ulPass = GLI_g_ulSpriteGenPass;
        if (ulNbToDraw != 0 && ulNbToDraw > ulPass) {
            if (GLI_g_bSpriteGen3D != 0) {
                if (GLI_g_bSpriteGenAnimated != 0)
                    J_Draw3DSpriteGenListAnimated(p_stElement->hMaterial, &d_stSprites[ulPass], ulNbToDraw - ulPass);
                else
                    J_Draw3DSpriteGenList(p_stElement->hMaterial, &d_stSprites[ulPass], ulNbToDraw - ulPass);
            } else {
                if (GLI_g_bSpriteGenAnimated != 0)
                    J_DrawSpriteGenListAnimated(p_stElement->hMaterial, &d_stSprites[ulPass], ulNbToDraw - ulPass);
                else
                    J_DrawSpriteGenList(p_stElement->hMaterial, &d_stSprites[ulPass], ulNbToDraw - ulPass);
            }
        }
        GLI_g_ulSpriteGenPass++;
    }
    GLI_g_bWorldSpritesInDrawing = 0;
}

/* ==== Tampons d'un élément dans le tableau de géométrie partagé ========================================= */

#define GLI_C_lNbGeometricArraysV12 2
#define GLI_C_lMaxColorStreamsV12 5
#define GEO_C_xElementIndexedTrianglesBisV12 13 /* type d'élément accepté avec les triangles indexés (supposé) */
#define GLI_C_ulMultiTextureTypeDualV12 2       /* ulMultiTextureType : deux textures, coordonnées communes */
#define GLI_C_ucTexOpOverLightV12 3             /* c_Operator de l'étage 0 : surbrillance par la table de 512 */
#define GLI_C_ulMatColorOpaqueV12 0x04000000u   /* xMaterialType : couleurs des sommets opaques (supposé) */
#define GLI_C_ulOpaqueAlphaV12 0xFF000000u
#define GLI_C_ulArrayIndexUsage 0x200u          /* D3DUSAGE_DYNAMIC */
#define GLI_C_ulUsageSoftwareV12 0x10u          /* D3DUSAGE_SOFTWAREPROCESSING */
#define GLI_C_ulFmtIndex16V12 101               /* D3DFMT_INDEX16 */
#define GLI_C_ulPoolSystemMemV12 2              /* D3DPOOL_SYSTEMMEM */
#define GLI_C_ucDX8BufferCreatingV12 0x02       /* GLI_g_a_ucDownloadBuffer[0] : création de tampon en cours */
#define GLI_C_ulElementDataArray 2              /* GLI_tdstDX8ElementData.ulUnknown00 (comme 0x11cc70) */
#define GLI_C_xArrayLightMapU 0.5f              /* coordonnée fixe des cartes d'éclairage */
#define GLI_C_xArrayAlphaScale 255.0f
#define GLI_C_lArrayVTStages 4                  /* étages supplémentaires : alpha des sommets pour les 4 premiers */

extern ubiU32 GLI_g_ulGeometricArrayFVF;
extern ubiS32 GLI_g_bGeometricArrayColorStreams;
extern ubiS32 GLI_g_lGeometricArrayNbStages;
extern ubiS32 GLI_g_lGeometricArrayNbUVSets;
extern ubiS32 GLI_g_a2_lGeometricArrayNbVertices[GLI_C_lNbGeometricArraysV12];
extern ubiS32 GLI_g_lGeometricArrayUnknownEC;
extern ubiS32 GLI_g_lGeometricArrayUnknownF0;
extern ubiS32 GLI_g_lGeometricArrayUnknownF4;
extern ubiS32 GLI_g_lGeometricArrayVertexSize;
extern IDirect3DVertexBuffer8 *GLI_g_a5x2_p_stGeometricArrayColorVB[GLI_C_lMaxColorStreamsV12][GLI_C_lNbGeometricArraysV12];
extern IDirect3DVertexBuffer8 *GLI_g_a2_p_stGeometricArrayVB[GLI_C_lNbGeometricArraysV12];
extern void *GLI_g_a2_p_vGeometricArrayCopy[GLI_C_lNbGeometricArraysV12];
extern ubiS8 GLI_g_cCurrentGeometricArray;
extern ubiU8 GLI_g_a_ucDownloadBuffer[];
extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;

ubiS8 GLIDX8_fnc_IsTnLHardware(void);
void GLI_DRV_fn_vDX8Error(ubiS32 hResult);
ubiS16 ISI_fn_xGetNbVertexRLI(void *hISI);
void *ISI_fn_dGetVertexRLILODLightMapU(void *hISI, ubiS16 xLOD);

#define GLI_M_ucDX8BufferFlagsV12 (GLI_g_a_ucDownloadBuffer[0])
#define GLI_M_p_stArrayVB() (GLI_g_a2_p_stGeometricArrayVB[GLI_g_cCurrentGeometricArray])
#define GLI_M_p_stArrayColorVB(lStage) (GLI_g_a5x2_p_stGeometricArrayColorVB[lStage][GLI_g_cCurrentGeometricArray])

/* Tous les éléments de l'objet sont-ils des triangles indexés (types 1 ou 13) ? (comme gli_v7.c) */
static ubiS32 GLI_fn_bOnlyTriangleElementsV12(GEO_tdstGeometricObject *p_stObj)
{
    ubiS32 lNb = p_stObj->xNbElements;
    ubiS16 *p_xType = p_stObj->d_xListOfElementsTypes;

    for (; lNb > 0; lNb--, p_xType++)
        if (*p_xType != GEO_C_xElementIndexedTriangles && *p_xType != GEO_C_xElementIndexedTrianglesBisV12)
            return 0;
    return 1;
}

/* Mode multitexture à carte d'éclairage (3, 4 ou 6) : couleurs propres aux deux premiers étages (supposé) */
static ACP_tdxBool GLI_fn_bLightMapColorMode(ubiU32 ulMode)
{
    return ulMode - 3 <= 1 || ulMode == 6;
}

/* Couleur précalculée du point xPoint, rendue opaque si le matériau le demande */
static ubiU32 GLI_fn_ulArrayColor(GEO_tdstElementIndexedTriangles *p_stElement, ubiU32 *d_ulColors, ubiS16 xPoint)
{
    if (p_stElement->hMaterial->xMaterialType & GLI_C_ulMatColorOpaqueV12)
        return d_ulColors[xPoint] | GLI_C_ulOpaqueAlphaV12;
    return d_ulColors[xPoint];
}

/* Transparence des sommets de l'étage lStage (liste ulVTSource de l'objet ; NULL s'il n'y en a pas) */
static MTH_tdxReal *GLI_fn_d_xStageVT(GEO_tdstGeometricObject *p_stObj, GEO_tdstElementIndexedTriangles *p_stElement,
                                     ubiS32 lStage)
{
    return ((MTH_tdxReal **)p_stObj->d_dfVertexTransparency)
        [p_stElement->hMaterial->a_stMultiMaterial[lStage].ulVTSource];
}

/* Alpha de la couleur *p_ulColor remplacé par la transparence du point xPoint */
static void GLI_fn_vSetArrayAlpha(ubiU32 *p_ulColor, MTH_tdxReal *d_xVT, ubiS16 xPoint)
{
    ubiU32 ulAlpha = GLI_fn_ulFloatToU32V12(GLI_C_xArrayAlphaScale * d_xVT[xPoint]);

    *p_ulColor = (*p_ulColor & 0x00FFFFFFu) | (ulAlpha << 24);
}

/* Transparence de l'étage lStage utilisable : objet, listes, transparence non détournée en sinus */
static MTH_tdxReal *GLI_fn_d_xCheckedStageVT(GEO_tdstGeometricObject *p_stObj,
                                            GEO_tdstElementIndexedTriangles *p_stElement, ubiS32 lStage)
{
    if (p_stObj == NULL || p_stObj->d_dfVertexTransparency == NULL || p_stObj->bVT_Used_As_Sinus_Percent != 0)
        return NULL;
    return GLI_fn_d_xStageVT(p_stObj, p_stElement, lStage);
}

/* Libère les tampons de couleurs du tableau courant (sic : l'original en parcourt GLI_g_lGeometricArrayNbUVSets,
 * le nombre de jeux de coordonnées, alors qu'il y en a un par étage : GLI_g_lGeometricArrayNbStages ; sans test de
 * pointeur nul), puis le tampon de sommets et le tampon d'index */
static void GLI_fn_vReleaseArrayBuffers(IDirect3DIndexBuffer8 *p_stIndexBuffer)
{
    ubiS32 i;

    for (i = 0; i < GLI_g_lGeometricArrayNbUVSets; i++)
        IDirect3DVertexBuffer8_Release(GLI_M_p_stArrayColorVB(i));
    IDirect3DVertexBuffer8_Release(GLI_M_p_stArrayVB());
    IDirect3DIndexBuffer8_Release(p_stIndexBuffer);
}

/* Abandon : drapeau « création en cours » retombé, échec rendu */
static ubiS32 GLI_fn_lEndArrayCreation(ubiS32 lResult)
{
    GLI_M_ucDX8BufferFlagsV12 &= (ubiU8)~GLI_C_ucDX8BufferCreatingV12;
    return lResult;
}

/* 0x11d860 : tampons de l'élément xElement (triangles indexés) de p_stObj dans le tableau de géométrie courant
 * (GLI_fn_vPrepareInitArrayOfGeometrics) : sommets à la suite de ceux du tableau (position, normale, couleur
 * précalculée de hISI s'il y en a une et sans flux de couleurs séparés, coordonnées de chaque jeu, coordonnées de
 * la carte d'éclairage, jeux vides jusqu'au nombre du tableau), couleurs par étage dans les flux séparés, tampon
 * d'index propre ; sommets distincts (point, index de texture) ou, si xValue32, bande de triangles préparée.
 * Passe au tableau suivant si le courant est plein. bTransition : bloc alloué dans la mémoire de transition (si le
 * niveau en a une) ; bSharedCopy : l'élément pointe sur la copie en mémoire du tableau. Rend 1 si les tampons sont
 * faits (élément déjà muni : ses tampons du tableau sont libérés, 0 rendu). */
ubiS32 GLI_fn_vCreateSpecialValueForElementOfObject(GEO_tdstGeometricObject *p_stObj, void *hISI, ubiS16 xElement,
                                                    ubiS32 bTransition, ubiS32 bSharedCopy)
{
    GEO_tdstElementIndexedTriangles *p_stElement =
        (GEO_tdstElementIndexedTriangles *)p_stObj->d_stListOfElements[xElement];
    ubiU8 *p_ucVertex;
    GLI_tdstDX8ElementData *p_stData;
    ubiU16 *p_uwIndex;
    ubiU32 *d_ulColors = NULL, *d_ulLightMapColors = NULL;
    float *d_xLightMapU = NULL;
    ISI_tdstColor_GLI *d_stRLI;
    IDirect3DIndexBuffer8 *p_stIndexBuffer;
    ubiU32 *a5_p_ulColor[GLI_C_lMaxColorStreamsV12];
    ubiS16 *p_xFace, *p_xUV, *d_xVertexIndices;
    ubiS16 xNbVertices, xNbDone, xCorner, xVertex, xSet, xStage, xNbStages, i;
    ubiU32 ulUsage;
    ubiS32 bFound, lUVStride;
    MTH_tdxReal *d_xVT;
    DX8_HRESULT hResult;

    if (GLI_DX8_g_stDriverInfo.ulMaxStreams == 0)
        return 0;
    if (!GLI_fn_bOnlyTriangleElementsV12(p_stObj))
        return 0;
    if (GLI_Material_IsSpriteGenerator(p_stElement->hMaterial))
        return 0;
    if (p_stElement->p_stDX8Data != NULL) {
        /* élément déjà muni : tampons du tableau courant libérés */
        if (GLI_M_p_stArrayVB() != NULL)
            IDirect3DVertexBuffer8_Release(GLI_M_p_stArrayVB());
        GLI_M_p_stArrayVB() = NULL;
        if (GLI_g_a2_p_vGeometricArrayCopy[GLI_g_cCurrentGeometricArray] != NULL)
            HMU_fn_vFree(&GLI_g_a2_p_vGeometricArrayCopy[GLI_g_cCurrentGeometricArray], 1);
        return 0;
    }
    if (p_stElement->hMaterial->ulMultiTextureType == GLI_C_ulMultiTextureTypeDualV12)
        return 0;
    xNbVertices = p_stElement->xValue32;
    if (xNbVertices == 0)
        xNbVertices = (ubiS16)GLI_DX8_ulNbOfDifferentPointsForVB(p_stElement);
    ulUsage = GLI_C_ulArrayIndexUsage;
    if (!GLIDX8_fnc_IsTnLHardware())
        ulUsage |= GLI_C_ulUsageSoftwareV12;

    /* tampon d'index : faces, ou bande puis faces en liste */
    if (p_stElement->xValue32 == 0)
        hResult = IDirect3DDevice8_CreateIndexBuffer(GLI_DX8_g_p_stDevice, (ubiU32)(p_stElement->xNbFaces * 6),
                                                     ulUsage, GLI_C_ulFmtIndex16V12, GLI_C_ulPoolSystemMemV12,
                                                     &p_stIndexBuffer);
    else
        hResult = IDirect3DDevice8_CreateIndexBuffer(
            GLI_DX8_g_p_stDevice,
            (ubiU32)((p_stElement->xNbStripIndices + p_stElement->xNbStripListFaces * 3) * 2), ulUsage,
            GLI_C_ulFmtIndex16V12, GLI_C_ulPoolSystemMemV12, &p_stIndexBuffer);
    if (hResult < 0) {
        GLI_M_ucDX8BufferFlagsV12 &= (ubiU8)~GLI_C_ucDX8BufferCreatingV12;
        GLI_DRV_fn_vDX8Error(hResult);
        return 0;
    }

    /* tableau courant plein : passage au suivant */
    if ((ubiU32)GLI_g_lGeometricArrayUnknownEC
        >= (ubiU32)GLI_g_a2_lGeometricArrayNbVertices[GLI_g_cCurrentGeometricArray]) {
        GLI_g_cCurrentGeometricArray = (ubiS8)((ubiU8)GLI_g_cCurrentGeometricArray + 1);
        GLI_g_lGeometricArrayUnknownF4 = 0;
        GLI_g_lGeometricArrayUnknownF0 = 0;
        GLI_g_lGeometricArrayUnknownEC = 0;
    }
    if (IDirect3DVertexBuffer8_Lock(GLI_M_p_stArrayVB(), 0, 0, &p_ucVertex, D3DLOCK_DISCARD) < 0) {
        GLI_fn_vReleaseArrayBuffers(p_stIndexBuffer);
        return GLI_fn_lEndArrayCreation(0);
    }
    p_ucVertex += GLI_g_lGeometricArrayUnknownF4 * 4;
    if (GLI_g_bGeometricArrayColorStreams != 0) {
        for (xStage = 0; xStage < GLI_g_lGeometricArrayNbStages; xStage++) {
            if (IDirect3DVertexBuffer8_Lock(GLI_M_p_stArrayColorVB(xStage), 0, 0, (ubiU8 **)&a5_p_ulColor[xStage],
                                            D3DLOCK_DISCARD) < 0) {
                GLI_fn_vReleaseArrayBuffers(p_stIndexBuffer);
                return GLI_fn_lEndArrayCreation(0);
            }
            a5_p_ulColor[xStage] += GLI_g_lGeometricArrayUnknownF0;
        }
    }

    /* bloc de description, dans la mémoire du niveau ou de la transition */
    if ((ubiU8)fn_bLevelHasTransitionMemory() && bTransition != 0)
        GAM_fn_vSetEngineInTransitionMode();
    p_stData = (GLI_tdstDX8ElementData *)HMU_fn_p_vMalloc(
        (ubiU32)(xNbVertices * (p_stElement->xNbUVSets + 1)) * 2 + sizeof(GLI_tdstDX8ElementData), 1);
    if ((ubiU8)fn_bLevelHasTransitionMemory() && bTransition != 0)
        GAM_fn_vSetEngineInLevelMode();
    if (p_stData == NULL) {
        GLI_fn_vReleaseArrayBuffers(p_stIndexBuffer);
        return GLI_fn_lEndArrayCreation(0);
    }
    p_stData->ulVertexFormat = GLI_g_ulGeometricArrayFVF;
    p_stData->ulFirstVertex = (ubiU32)GLI_g_lGeometricArrayUnknownEC;
    p_stData->ulUnknown38 = (ubiU32)GLI_g_lGeometricArrayUnknownEC;
    p_stData->ulUnknown00 = GLI_C_ulElementDataArray;
    p_stData->p_stVertexBuffer = GLI_M_p_stArrayVB();
    p_stData->p_stIndexBuffer = p_stIndexBuffer;
    p_stData->ulVertexStride = (ubiU32)GLI_g_lGeometricArrayVertexSize * 4;
    xNbStages = (ubiS16)GLI_g_lGeometricArrayNbStages;
    for (i = 0; i < GLI_g_lGeometricArrayNbStages; i++)
        p_stData->a5_p_stExtraBuffers[i] = GLI_g_bGeometricArrayColorStreams != 0 ? GLI_M_p_stArrayColorVB(i) : NULL;
    for (i = xNbStages; i < GLI_C_lNbExtraBuffers; i++)
        p_stData->a5_p_stExtraBuffers[i] = NULL;
    if (IDirect3DIndexBuffer8_Lock(p_stIndexBuffer, 0, 0, (ubiU8 **)&p_uwIndex, D3DLOCK_DISCARD) < 0) {
        IDirect3DIndexBuffer8_Release(p_stIndexBuffer);     /* sic : ni les tampons du tableau ni le bloc libérés */
        return GLI_fn_lEndArrayCreation(0);
    }
    p_xFace = &p_stElement->d_stListOfFacesTripled[0].a3_xIndex[0];
    p_xUV = &p_stElement->d_stListOfFacesTripledIndexOfUV[0].a3_xIndex[0];
    d_xVertexIndices = p_stData->a_xVertexIndices;

    /* couleurs précalculées des points */
    if (hISI != NULL) {
        GLI_tdstMaterial *p_stMat;

        d_ulColors = (ubiU32 *)HMU_fn_p_vMalloc((ubiU32)(ubiS32)ISI_fn_xGetNbVertexRLI(hISI) * 4, 1);
        d_stRLI = ISI_fn_dGetVertexRLI(hISI);
        d_xLightMapU = (float *)ISI_fn_dGetVertexRLILODLightMapU(hISI, 0);
        p_stMat = p_stElement->hMaterial;
        if (p_stMat->a_stMultiMaterial[0].c_Operator == GLI_C_ucTexOpOverLightV12
            || (p_stObj != NULL && p_stObj->d_dfVertexTransparency != NULL && p_stObj->bVT_Used_As_Sinus_Percent == 0
                && ((void **)p_stObj->d_dfVertexTransparency)[p_stMat->a_stMultiMaterial[0].ulVTSource] != NULL)) {
            ISI_ColISIToRGB(d_ulColors, d_stRLI, (ubiU32)(ubiS32)ISI_fn_xGetNbVertexRLI(hISI),
                            GLI_g_a512_xOverLightCoef);
        } else {
            if (GLI_fn_bLightMapColorMode(p_stElement->ulMultiTextureMode)) {
                d_ulLightMapColors = (ubiU32 *)HMU_fn_p_vMalloc((ubiU32)(ubiS32)ISI_fn_xGetNbVertexRLI(hISI) * 4, 1);
                ISI_ColISIToRGBForLightmapWithoutTextureMultiTex(d_ulLightMapColors, d_stRLI,
                                                                 (ubiU32)(ubiS32)ISI_fn_xGetNbVertexRLI(hISI), NULL);
            }
            ISI_ColISIToRGB(d_ulColors, d_stRLI, (ubiU32)(ubiS32)ISI_fn_xGetNbVertexRLI(hISI), NULL);
        }
#ifdef R3_NATIVE
        /* « restauré » : étalonnage de la version Xbox (port/glue/r3_xbox_grading.c ; sans effet par défaut) */
        R3N_fn_vXboxGradeRLI(d_ulColors, (ubiU32)(ubiS32)ISI_fn_xGetNbVertexRLI(hISI));
        if (d_ulLightMapColors != NULL)
            R3N_fn_vXboxGradeRLI(d_ulLightMapColors, (ubiU32)(ubiS32)ISI_fn_xGetNbVertexRLI(hISI));
#endif
    }
    p_stData->ulNbVertices = (ubiU32)(ubiS32)xNbVertices;

    if (p_stElement->xValue32 == 0) {
        /* un sommet par couple (point, index de texture) distinct ; chaque coin de face pointe sur le sien */
        xNbDone = 0;
        for (xCorner = 0; xCorner < p_stElement->xNbFaces * 3; xCorner++, p_uwIndex++, p_xFace++, p_xUV++) {
            lUVStride = p_stElement->xNbFaces * 3;
            bFound = 0;
            for (xVertex = 0; xVertex < xNbDone; xVertex++) {
                ubiS32 lNbSets = p_stElement->xNbUVSets;
                ubiS32 lBase = (lNbSets + 1) * xVertex;

                if (*p_xFace != d_xVertexIndices[lBase])
                    continue;
                bFound = 1;
                for (xSet = 0; xSet < lNbSets; xSet++)
                    if (d_xVertexIndices[lBase + xSet + 1] != p_xUV[xSet * lUVStride])
                        bFound = 0;
                if (bFound == 1) {
                    *p_uwIndex = (ubiU16)xVertex;
                    break;
                }
            }
            if (bFound != 0)
                continue;

            /* nouveau sommet : position, normale */
            d_xVertexIndices[(p_stElement->xNbUVSets + 1) * xNbDone] = *p_xFace;
            *p_uwIndex = (ubiU16)xNbDone;
            R3_MemMove(p_ucVertex, &p_stObj->d_stListOfPoints[*p_xFace], sizeof(MTH3D_tdstVector));
            p_ucVertex += sizeof(MTH3D_tdstVector);
            GLI_g_lGeometricArrayUnknownF4 += 3;
            R3_MemMove(p_ucVertex, &p_stObj->d_stListOfPointsNormals[*p_xFace], sizeof(MTH3D_tdstVector));
            p_ucVertex += sizeof(MTH3D_tdstVector);
            GLI_g_lGeometricArrayUnknownF4 += 3;
            /* couleur dans le sommet (sans flux séparés) */
            if (hISI != NULL && GLI_g_bGeometricArrayColorStreams == 0) {
                *(ubiU32 *)p_ucVertex = GLI_fn_ulArrayColor(p_stElement, d_ulColors, *p_xFace);
                p_ucVertex += sizeof(ubiU32);
                GLI_g_lGeometricArrayUnknownF4 += 1;
            }
            /* coordonnées de chaque jeu */
            for (xSet = 0; xSet < p_stElement->xNbUVSets; xSet++) {
                d_xVertexIndices[(p_stElement->xNbUVSets + 1) * xNbDone + xSet + 1] =
                    p_xUV[xSet * p_stElement->xNbFaces * 3];
                *(ACP_tdst2DUVValues *)p_ucVertex =
                    p_stElement->d_stListOfUV[p_xUV[xSet * p_stElement->xNbFaces * 3]];
                p_ucVertex += sizeof(ACP_tdst2DUVValues);
                GLI_g_lGeometricArrayUnknownF4 += 2;
            }
            /* flux de couleurs des étages du matériau */
            for (xStage = 0; xStage < (ubiS32)p_stElement->hMaterial->ulNbTextureStages; xStage++) {
                if (GLI_g_bGeometricArrayColorStreams == 0 || hISI == NULL)
                    continue;
                if (GLI_fn_bLightMapColorMode(p_stElement->ulMultiTextureMode) && xStage < 2
                    && d_ulLightMapColors != NULL) {
                    *a5_p_ulColor[xStage] = GLI_fn_ulArrayColor(p_stElement, d_ulLightMapColors, *p_xFace);
                    /* sic : ni objet nul ni transparence détournée en sinus testés ici */
                    if (p_stObj->d_dfVertexTransparency != NULL) {
                        d_xVT = GLI_fn_d_xStageVT(p_stObj, p_stElement, xStage);
                        if (d_xVT != NULL)
                            GLI_fn_vSetArrayAlpha(a5_p_ulColor[xStage], d_xVT, *p_xFace);
                    }
                } else {
                    *a5_p_ulColor[xStage] = GLI_fn_ulArrayColor(p_stElement, d_ulColors, *p_xFace);
                    /* sic : l'objet est lu avant d'être testé */
                    if (p_stObj->d_dfVertexTransparency != NULL) {
                        d_xVT = GLI_fn_d_xStageVT(p_stObj, p_stElement, xStage);
                        if (d_xVT != NULL && GLI_fn_d_xCheckedStageVT(p_stObj, p_stElement, xStage) != NULL)
                            GLI_fn_vSetArrayAlpha(a5_p_ulColor[xStage], d_xVT, *p_xFace);
                    }
                }
                a5_p_ulColor[xStage]++;
            }
            /* carte d'éclairage : coordonnées, couleur de l'étage suivant */
            if (hISI != NULL) {
                ((float *)p_ucVertex)[0] = GLI_C_xArrayLightMapU;
                ((float *)p_ucVertex)[1] = d_xLightMapU[*p_xFace];
                p_ucVertex += sizeof(ACP_tdst2DUVValues);
                GLI_g_lGeometricArrayUnknownF4 += 2;
                if (GLI_g_bGeometricArrayColorStreams != 0) {
                    if (GLI_fn_bLightMapColorMode(p_stElement->ulMultiTextureMode) && d_ulLightMapColors != NULL)
                        *a5_p_ulColor[xStage] = GLI_fn_ulArrayColor(p_stElement, d_ulLightMapColors, *p_xFace);
                    else
                        *a5_p_ulColor[xStage] = GLI_fn_ulArrayColor(p_stElement, d_ulColors, *p_xFace);
                    a5_p_ulColor[xStage]++;
                }
            }
            /* jeux de coordonnées vides jusqu'au nombre du tableau */
            for (xSet = hISI != NULL ? p_stElement->xNbUVSets + 1 : p_stElement->xNbUVSets;
                 xSet < GLI_g_lGeometricArrayNbUVSets; xSet++) {
                p_ucVertex += sizeof(ACP_tdst2DUVValues);
                GLI_g_lGeometricArrayUnknownF4 += 2;
            }
            /* étages restants du tableau : couleur précalculée, alpha des sommets pour les 4 premiers */
            for (xStage = hISI != NULL ? (ubiS16)(p_stElement->hMaterial->ulNbTextureStages + 1)
                                       : (ubiS16)p_stElement->hMaterial->ulNbTextureStages;
                 xStage < GLI_g_lGeometricArrayNbStages; xStage++) {
                if (GLI_g_bGeometricArrayColorStreams == 0 || hISI == NULL)
                    continue;
                *a5_p_ulColor[xStage] = GLI_fn_ulArrayColor(p_stElement, d_ulColors, *p_xFace);
                if (p_stObj != NULL && p_stObj->d_dfVertexTransparency != NULL
                    && p_stObj->bVT_Used_As_Sinus_Percent == 0 && xStage < GLI_C_lArrayVTStages) {
                    d_xVT = GLI_fn_d_xStageVT(p_stObj, p_stElement, xStage);
                    if (d_xVT != NULL)
                        GLI_fn_vSetArrayAlpha(a5_p_ulColor[xStage], d_xVT, *p_xFace);
                }
                a5_p_ulColor[xStage]++;
            }
            if (GLI_g_bGeometricArrayColorStreams != 0)
                GLI_g_lGeometricArrayUnknownF0 += 1;
            xNbDone++;
            GLI_g_lGeometricArrayUnknownEC += 1;
        }
    } else {
        /* bande de triangles préparée : sommets dans l'ordre de l'élément */
        ubiS16 xStageMax;

        for (xVertex = 0; xVertex < p_stElement->xValue32; xVertex++) {
            ubiS16 xPoint;

            d_xVertexIndices[(p_stElement->xNbUVSets + 1) * xVertex] = p_stElement->d_xStripPoints[xVertex];
            R3_MemMove(p_ucVertex, &p_stObj->d_stListOfPoints[p_stElement->d_xStripPoints[xVertex]],
                       sizeof(MTH3D_tdstVector));
            p_ucVertex += sizeof(MTH3D_tdstVector);
            GLI_g_lGeometricArrayUnknownF4 += 3;
            R3_MemMove(p_ucVertex, &p_stObj->d_stListOfPointsNormals[p_stElement->d_xStripPoints[xVertex]],
                       sizeof(MTH3D_tdstVector));
            p_ucVertex += sizeof(MTH3D_tdstVector);
            GLI_g_lGeometricArrayUnknownF4 += 3;
            if (hISI != NULL && GLI_g_bGeometricArrayColorStreams == 0) {
                *(ubiU32 *)p_ucVertex =
                    GLI_fn_ulArrayColor(p_stElement, d_ulColors, p_stElement->d_xStripPoints[xVertex]);
                p_ucVertex += sizeof(ubiU32);
                GLI_g_lGeometricArrayUnknownF4 += 1;
            }
            for (xSet = 0; xSet < p_stElement->xNbUVSets; xSet++) {
                d_xVertexIndices[(p_stElement->xNbUVSets + 1) * xVertex + xSet + 1] =
                    p_stElement->d_xStripUVs[xVertex * p_stElement->xNbUVSets + xSet];
                *(ACP_tdst2DUVValues *)p_ucVertex =
                    p_stElement->d_stListOfUV[p_stElement->d_xStripUVs[xVertex * p_stElement->xNbUVSets + xSet]];
                p_ucVertex += sizeof(ACP_tdst2DUVValues);
                GLI_g_lGeometricArrayUnknownF4 += 2;
            }
            xStageMax = p_stElement->hMaterial->ulNbTextureStages != 0
                            ? (ubiS16)p_stElement->hMaterial->ulNbTextureStages : 1;
            for (xStage = 0; xStage < xStageMax; xStage++) {
                if (GLI_g_bGeometricArrayColorStreams == 0 || hISI == NULL)
                    continue;
                xPoint = p_stElement->d_xStripPoints[xVertex];
                if (GLI_fn_bLightMapColorMode(p_stElement->ulMultiTextureMode) && xStage < 2
                    && d_ulLightMapColors != NULL)
                    *a5_p_ulColor[xStage] = GLI_fn_ulArrayColor(p_stElement, d_ulLightMapColors, xPoint);
                else
                    *a5_p_ulColor[xStage] = GLI_fn_ulArrayColor(p_stElement, d_ulColors, xPoint);
                d_xVT = GLI_fn_d_xCheckedStageVT(p_stObj, p_stElement, xStage);
                if (d_xVT != NULL)
                    GLI_fn_vSetArrayAlpha(a5_p_ulColor[xStage], d_xVT, p_stElement->d_xStripPoints[xVertex]);
                a5_p_ulColor[xStage]++;
            }
            if (hISI != NULL) {
                ((float *)p_ucVertex)[0] = GLI_C_xArrayLightMapU;
                ((float *)p_ucVertex)[1] = d_xLightMapU[p_stElement->d_xStripPoints[xVertex]];
                p_ucVertex += sizeof(ACP_tdst2DUVValues);
                GLI_g_lGeometricArrayUnknownF4 += 2;
                if (GLI_g_bGeometricArrayColorStreams != 0 && p_stElement->ulMultiTextureMode != 6) {
                    xPoint = p_stElement->d_xStripPoints[xVertex];
                    if (p_stElement->ulMultiTextureMode - 3 <= 1 && d_ulLightMapColors != NULL)
                        *a5_p_ulColor[xStage] = GLI_fn_ulArrayColor(p_stElement, d_ulLightMapColors, xPoint);
                    else
                        *a5_p_ulColor[xStage] = GLI_fn_ulArrayColor(p_stElement, d_ulColors, xPoint);
                    d_xVT = GLI_fn_d_xCheckedStageVT(p_stObj, p_stElement, xStage);
                    if (d_xVT != NULL)
                        GLI_fn_vSetArrayAlpha(a5_p_ulColor[xStage], d_xVT, p_stElement->d_xStripPoints[xVertex]);
                    a5_p_ulColor[xStage]++;
                }
            }
            for (xSet = hISI != NULL ? p_stElement->xNbUVSets + 1 : p_stElement->xNbUVSets;
                 xSet < GLI_g_lGeometricArrayNbUVSets; xSet++) {
                p_ucVertex += sizeof(ACP_tdst2DUVValues);
                GLI_g_lGeometricArrayUnknownF4 += 2;
            }
            /* étages restants : pointeurs seulement avancés (pas de couleur écrite, à la différence des faces) */
            {
                ubiS32 lNbStages = GLI_g_lGeometricArrayNbStages;
                ubiS32 bStreams = GLI_g_bGeometricArrayColorStreams;

                for (xStage = hISI != NULL ? xStageMax + 1 : xStageMax; xStage < lNbStages; xStage++)
                    if (bStreams != 0 && hISI != NULL)
                        a5_p_ulColor[xStage]++;
            }
            if (GLI_g_bGeometricArrayColorStreams != 0)
                GLI_g_lGeometricArrayUnknownF0 += 1;
            GLI_g_lGeometricArrayUnknownEC += 1;
        }
        for (i = 0; i < p_stElement->xNbStripIndices; i++)
            *p_uwIndex++ = (ubiU16)p_stElement->d_xStripIndices[i];
        for (i = 0; i < p_stElement->xNbStripListFaces * 3; i++)
            *p_uwIndex++ = (ubiU16)p_stElement->d_xStripListFaces[i];
    }

    p_stData->ulLightMapUVSet = hISI != NULL ? (ubiU32)(ubiS32)p_stElement->xNbUVSets : 0xFFFFFFFFu;
    if (d_ulColors != NULL)
        HMU_fn_vFree((void **)&d_ulColors, 1);
    if (GLI_fn_bLightMapColorMode(p_stElement->ulMultiTextureMode) && d_ulLightMapColors != NULL)
        HMU_fn_vFree((void **)&d_ulLightMapColors, 1);
    p_stData->p_vSharedData = bSharedCopy != 0 ? GLI_g_a2_p_vGeometricArrayCopy[GLI_g_cCurrentGeometricArray] : NULL;
    if (IDirect3DVertexBuffer8_Unlock(GLI_M_p_stArrayVB()) < 0) {
        IDirect3DVertexBuffer8_Release(GLI_M_p_stArrayVB());
        HMU_fn_vFree((void **)&p_stData, 1);
        return GLI_fn_lEndArrayCreation(0);
    }
    if (GLI_g_bGeometricArrayColorStreams != 0) {
        for (xStage = 0; xStage < GLI_g_lGeometricArrayNbStages; xStage++) {
            if (IDirect3DVertexBuffer8_Unlock(GLI_M_p_stArrayColorVB(xStage)) < 0) {
                IDirect3DVertexBuffer8_Release(GLI_M_p_stArrayColorVB(xStage));
                HMU_fn_vFree((void **)&p_stData, 1);
                return GLI_fn_lEndArrayCreation(0);
            }
        }
    }
    if (IDirect3DIndexBuffer8_Unlock(p_stIndexBuffer) < 0) {
        GLI_fn_vReleaseArrayBuffers(p_stIndexBuffer);
        HMU_fn_vFree((void **)&p_stData, 1);
        return GLI_fn_lEndArrayCreation(0);
    }
    GLI_M_ucDX8BufferFlagsV12 &= (ubiU8)~GLI_C_ucDX8BufferCreatingV12;
    p_stData->ulUnknown3c = 0;
    p_stElement->p_stDX8Data = p_stData;
    return 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 GLI_g_a2_lGeometricArrayNbVertices[GLI_C_lNbGeometricArraysV12];   /* données+0x19ade0 */
IDirect3DVertexBuffer8 *GLI_g_a5x2_p_stGeometricArrayColorVB[GLI_C_lMaxColorStreamsV12][GLI_C_lNbGeometricArraysV12];   /* données+0x19ae00 */
ubiU8 GLI_g_a_ucDownloadBuffer[12756];   /* données+0x255a3c */
ubiS32 GLI_g_bGeometricArrayColorStreams;   /* données+0x19add4 */
ubiU32 GLI_g_bSpriteGen3D = 0x1u;   /* données+0x1030c */
ubiU32 GLI_g_bSpriteGenAnimated;   /* données+0x19a618 */
ubiS32 GLI_g_lGeometricArrayNbStages;   /* données+0x19add8 */
ubiS32 GLI_g_lGeometricArrayNbUVSets;   /* données+0x19addc */
ubiS32 GLI_g_lGeometricArrayUnknownEC;   /* données+0x19adec */
ubiS32 GLI_g_lGeometricArrayUnknownF0;   /* données+0x19adf0 */
ubiS32 GLI_g_lGeometricArrayUnknownF4;   /* données+0x19adf4 */
ubiS32 GLI_g_lGeometricArrayVertexSize;   /* données+0x19adf8 */
void *GLI_g_p_stCurrentIPO;   /* données+0x271c40 */
ubiU32 GLI_g_ulGeometricArrayFVF;   /* données+0x19add0 */
ubiU32 GLI_g_ulSpriteGenMax = 0x2710u;   /* données+0x10308 */
ubiU32 GLI_g_ulSpriteGenNbPasses;   /* données+0x19a628 */
ubiU32 GLI_g_ulSpriteGenNbToDraw;   /* données+0x19a620 */
ubiU32 GLI_g_ulSpriteGenPass;   /* données+0x19a624 */
ubiU32 GLI_g_ulSpriteGenTotal;   /* données+0x19a5fc */
ubiU32 GLI_g_ulSpriteGenUnknown19a61c;   /* données+0x19a61c */
#endif /* R3_NATIVE */
