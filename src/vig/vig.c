/*
 * vig.c — module VIG : vignette de chargement (surface de blit) et barre de progression dessinée dedans.
 * Globales : src/vig/globals.tsv.
 */
#include "vig.h"
#include "../platform/r3_port.h"

extern FIL_tdstConcatFile_ *VIG_g_p_stBigFileVignette;
extern void *VIG_g_p_vDeviceParam;
extern ubiS16 VIG_g_hViewport;
extern ubiS16 VIG_g_hDevice;
extern VIG_tdstVignetteStructure VIG_g_stVignetteStructure;
extern ubiU8 VIG_g_ucModuleId;
extern VIG_tdstCallback VIG_g_stBarCallback;

#define VIG_C_ulDefaultBarMaxValue 100

/* Décalages du PowerPC (slw, sraw) : seuls les 6 bits faibles du nombre de bits comptent, et un décalage de 32
 * ou plus donne 0 (ou le signe) au lieu d'un comportement indéfini en C. */
static ubiU32 VIG_fn_ulShiftLeft(ubiU32 ulValue, ubiS32 lBits)
{
    lBits &= 63;
    return lBits >= 32 ? 0 : ulValue << lBits;
}

static ubiS32 VIG_fn_lShiftRight(ubiS32 lValue, ubiS32 lBits)
{
    lBits &= 63;
    if (lBits >= 32)
        return lValue < 0 ? -1 : 0;
    return lValue >> lBits;
}

/* 0x171ee0 */
void VIG_fn_vFreeVignette(void)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;
    void *p_vSurface = p_stVig->p_vSurface;

    p_stVig->bLoaded = 0;
    p_stVig->szVignetteName[0] = 0;
    if (p_vSurface != NULL)
        GLI_fn_vFreeSurfaceForBlit(&p_stVig->p_vSurface);
}

/* 0x171f50 : libère la vignette courante (même code que VIG_fn_vFreeVignette) puis charge la nouvelle */
void VIG_fn_vLoadVignetteInStructure(char *p_szName)
{
    VIG_fn_vFreeVignette();
    VIG_fn_vLoadBMPVignette(p_szName);
}

/* Pixel 32 bits (x, y) de la vignette, l'adresse relue à chaque accès comme dans l'original */
static ubiU8 *VIG_fn_p_ucPixel32(ubiS32 lX, ubiS32 lY)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;
    ubiU32 ulIndex = (ubiU32)lX + (ubiU32)p_stVig->lWidth * (ubiU32)lY;

    return (ubiU8 *)p_stVig->p_vBuffer + ulIndex * 4;
}

/* Mélange d'une composante 32 bits (octet 0..255) avec la couleur : alpha * octet / 255 + couleur * (1 - alpha),
 * en double précision comme le fmadd d'origine */
static ubiS32 VIG_fn_lBlend32(ubiU8 ucPixel, MTH_tdxReal xColor, MTH_tdxReal xAlpha, MTH_tdxReal xOneMinusAlpha)
{
    MTH_tdxReal xValue = (MTH_tdxReal)__builtin_fma((double)xAlpha, (double)ucPixel / 255.0,
                                                    (double)(xColor * xOneMinusAlpha));

    return R3_FloatToS32(255.0f * xValue);
}

/* Composante 16 bits ramenée sur 8 bits */
static ubiU32 VIG_fn_ulExtract16(ubiU32 uwPixel, GLD_tdstPixelComponent *p_stComp)
{
    ubiU32 ulValue = (ubiU32)VIG_fn_lShiftRight((ubiS32)(uwPixel & (p_stComp->ulMask & 0xffff)), p_stComp->lShift);

    return VIG_fn_ulShiftLeft(ulValue & 0xffff, 8 - p_stComp->lNbBits) & 0xffff;
}

/* Mélange d'une composante 16 bits : octet * alpha + 255 * couleur * (1 - alpha) */
static ubiS32 VIG_fn_lBlend16(ubiU32 ulPixel8, MTH_tdxReal xColor, MTH_tdxReal xAlpha)
{
    MTH_tdxReal xValue = (MTH_tdxReal)__builtin_fma(255.0 * (double)xColor, 1.0 - (double)xAlpha,
                                                    (double)((MTH_tdxReal)ulPixel8 * xAlpha));

    return R3_FloatToS32(xValue);
}

/* Composante 8 bits remise au format 16 bits */
static ubiU32 VIG_fn_ulPack16(ubiS32 lValue, GLD_tdstPixelComponent *p_stComp)
{
    ubiU32 ulValue = (ubiU32)VIG_fn_lShiftRight(lValue & 0xff, 8 - p_stComp->lNbBits) & 0xffff;

    return VIG_fn_ulShiftLeft(ulValue, p_stComp->lShift);
}

/* 0x172e60 : mélange la couleur (selon son alpha) dans le pixel (x, y) de la vignette verrouillée */
void VIG_fn_vSetPointToMemoryBuffer(ubiS32 lX, ubiS32 lY, GEO_tdstColor *p_stColor)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;

    if (lX < 0 || lX >= p_stVig->lWidth || lY < 0 || lY >= p_stVig->lHeight)
        return;

    if (p_stVig->ucBitsPerPixel == 32) {
        ubiU8 *p_ucPixel = VIG_fn_p_ucPixel32(lX, lY);
        ubiU8 uc0 = p_ucPixel[0], uc1 = p_ucPixel[1], uc2 = p_ucPixel[2];
        MTH_tdxReal xAlpha = p_stColor->xA;
        MTH_tdxReal xOneMinusAlpha = 1.0f - xAlpha;
        ubiS32 lRed = VIG_fn_lBlend32(uc0, p_stColor->xR, xAlpha, xOneMinusAlpha);
        ubiS32 lGreen = VIG_fn_lBlend32(uc1, p_stColor->xG, xAlpha, xOneMinusAlpha);
        ubiS32 lBlue = VIG_fn_lBlend32(uc2, p_stColor->xB, xAlpha, xOneMinusAlpha);

        /* l'original lit les octets 0 à 2 et écrit les octets 3 à 1 */
        p_ucPixel[3] = (ubiU8)lRed;
        VIG_fn_p_ucPixel32(lX, lY)[2] = (ubiU8)lGreen;
        VIG_fn_p_ucPixel32(lX, lY)[1] = (ubiU8)lBlue;
    } else if (p_stVig->ucBitsPerPixel == 16) {
        GLD_stPixelFormat stFormat;
        ubiU16 *p_uwPixel;
        ubiU32 uwPixel, ulRed, ulGreen, ulBlue;
        ubiS32 lRed, lGreen, lBlue;
        MTH_tdxReal xAlpha;

        GLI_fn_vGetSurfacePixelFormat(p_stVig->p_vSurface, &stFormat);
        p_uwPixel = (ubiU16 *)p_stVig->p_vBuffer + ((ubiU32)lX + (ubiU32)p_stVig->lWidth * (ubiU32)lY);
        uwPixel = *p_uwPixel;
        ulBlue = VIG_fn_ulExtract16(uwPixel, &stFormat.stBlue);
        ulGreen = VIG_fn_ulExtract16(uwPixel, &stFormat.stGreen);
        ulRed = VIG_fn_ulExtract16(uwPixel, &stFormat.stRed);
        xAlpha = p_stColor->xA;
        lBlue = VIG_fn_lBlend16(ulBlue, p_stColor->xB, xAlpha);
        lGreen = VIG_fn_lBlend16(ulGreen, p_stColor->xG, xAlpha);
        lRed = VIG_fn_lBlend16(ulRed, p_stColor->xR, xAlpha);
        *p_uwPixel = (ubiU16)(VIG_fn_ulPack16(lBlue, &stFormat.stBlue) | VIG_fn_ulPack16(lRed, &stFormat.stRed) |
                              VIG_fn_ulPack16(lGreen, &stFormat.stGreen));
    }
}

/* Composante interpolée entre les quatre coins : somme des couleur * poids / poids total */
static MTH_tdxReal VIG_fn_xBilinear(MTH_tdxReal *p_xC0, MTH_tdxReal *p_xC1, MTH_tdxReal *p_xC2, MTH_tdxReal *p_xC3,
                                    ubiU32 ulW0, ubiU32 ulW1, ubiU32 ulW2, ubiU32 ulW3, ubiU32 ulTotal)
{
    MTH_tdxReal xTotal = (MTH_tdxReal)ulTotal;
    MTH_tdxReal xT0 = *p_xC0 * (MTH_tdxReal)ulW0 / xTotal;
    MTH_tdxReal xT1 = *p_xC1 * (MTH_tdxReal)ulW1 / xTotal;
    MTH_tdxReal xT2 = *p_xC2 * (MTH_tdxReal)ulW2 / xTotal;
    MTH_tdxReal xT3 = *p_xC3 * (MTH_tdxReal)ulW3 / xTotal;

    return ((xT0 + xT1) + xT2) + xT3;
}

/* 0x172880 : redessine l'intérieur de la barre (dégradé des quatre coins) entre les abscisses ulStart et ulEnd */
void VIG_fn_vRefreshBarToVignette(ubiU32 ulStart, ubiU32 ulEnd)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;
    GEO_tdstColor *a_stC = p_stVig->a_stBarCornerColor;
    ubiU32 ulWidth, ulHeight, ulTotal, ulX, ulY;

    if (ulStart >= ulEnd)
        return;
    p_stVig->p_vBuffer = GLI_fn_p_vLockSurfaceForBlit(p_stVig->p_vSurface);
    ulHeight = p_stVig->ulBarBottom - p_stVig->ulBarTop;
    ulWidth = p_stVig->ulBarRight - p_stVig->ulBarLeft;
    ulTotal = ulWidth * ulHeight;

    for (ulY = p_stVig->ulBarTop + 2; ulY <= p_stVig->ulBarBottom - 2; ulY++) {
        ubiU32 ulFromBottom = ulHeight - (p_stVig->ulBarBottom - ulY);   /* poids des coins du bas */
        ubiU32 ulFromTop = ulHeight - (ulY - p_stVig->ulBarTop);         /* poids des coins du haut */

        for (ulX = p_stVig->ulBarLeft + (ulStart + 2); ulX <= ulEnd + p_stVig->ulBarLeft + 1; ulX++) {
            ubiU32 ulRight = p_stVig->ulBarRight;
            ubiU32 ulLeftWeight = ulWidth - (ulX - p_stVig->ulBarLeft);
            ubiU32 ulRightWeight = ulWidth - (ulRight - ulX);
            ubiU32 ulTopLeft = ulLeftWeight * ulFromTop;
            ubiU32 ulBottomLeft = ulLeftWeight * ulFromBottom;
            ubiU32 ulTopRight = ulRightWeight * ulFromTop;
            ubiU32 ulBottomRight = ulRightWeight * ulFromBottom;
            GEO_tdstColor stColor;

            stColor.xR = VIG_fn_xBilinear(&a_stC[0].xR, &a_stC[1].xR, &a_stC[2].xR, &a_stC[3].xR, ulTopLeft,
                                          ulTopRight, ulBottomLeft, ulBottomRight, ulTotal);
            stColor.xG = VIG_fn_xBilinear(&a_stC[0].xG, &a_stC[1].xG, &a_stC[2].xG, &a_stC[3].xG, ulTopLeft,
                                          ulTopRight, ulBottomLeft, ulBottomRight, ulTotal);
            stColor.xB = VIG_fn_xBilinear(&a_stC[0].xB, &a_stC[1].xB, &a_stC[2].xB, &a_stC[3].xB, ulTopLeft,
                                          ulTopRight, ulBottomLeft, ulBottomRight, ulTotal);
            stColor.xA = VIG_fn_xBilinear(&a_stC[0].xA, &a_stC[1].xA, &a_stC[2].xA, &a_stC[3].xA, ulTopLeft,
                                          ulTopRight, ulBottomLeft, ulBottomRight, ulTotal);
            if (ulX <= ulRight - 2)
                VIG_fn_vSetPointToMemoryBuffer((ubiS32)ulX, (ubiS32)ulY, &stColor);
        }
    }
    GLI_fn_vUnLockSurfaceForBlit(p_stVig->p_vSurface, &p_stVig->p_vBuffer);
}

/* 0x172ce0 : dessine la barre vide (fond et contour), puis sa partie remplie */
void VIG_fn_vAddBarToVignette(void)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;
    ubiU32 ulX, ulY;

    if (p_stVig->ulBarMaxValue == 0)
        p_stVig->ulBarMaxValue = VIG_C_ulDefaultBarMaxValue;
    p_stVig->p_vBuffer = GLI_fn_p_vLockSurfaceForBlit(p_stVig->p_vSurface);

    for (ulY = p_stVig->ulBarTop; ulY <= p_stVig->ulBarBottom; ulY++)
        for (ulX = p_stVig->ulBarLeft; ulX <= p_stVig->ulBarRight; ulX++)
            VIG_fn_vSetPointToMemoryBuffer((ubiS32)ulX, (ubiS32)ulY, &p_stVig->stBarInsideColor);
    for (ulX = p_stVig->ulBarLeft + 1; ulX <= p_stVig->ulBarRight - 1; ulX++) {
        VIG_fn_vSetPointToMemoryBuffer((ubiS32)ulX, (ubiS32)p_stVig->ulBarTop, &p_stVig->stBarOutlineColor);
        VIG_fn_vSetPointToMemoryBuffer((ubiS32)ulX, (ubiS32)p_stVig->ulBarBottom, &p_stVig->stBarOutlineColor);
    }
    for (ulY = p_stVig->ulBarTop; ulY <= p_stVig->ulBarBottom; ulY++) {
        VIG_fn_vSetPointToMemoryBuffer((ubiS32)p_stVig->ulBarLeft, (ubiS32)ulY, &p_stVig->stBarOutlineColor);
        VIG_fn_vSetPointToMemoryBuffer((ubiS32)p_stVig->ulBarRight, (ubiS32)ulY, &p_stVig->stBarOutlineColor);
    }
    GLI_fn_vUnLockSurfaceForBlit(p_stVig->p_vSurface, &p_stVig->p_vBuffer);
    VIG_fn_vRefreshBarToVignette(0, p_stVig->ulBarCurrentValue);
    if (VIG_g_stBarCallback.bDisabled == 0)
        VIG_g_stBarCallback.p_fnCallback();
}

/* 0x1731c0 : copie la vignette dans la fenêtre de rendu choisie du tampon arrière */
void VIG_fn_vCopyVignetteToBackBuffer(void)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;
    GLD_tdstViewportAttributes stViewport;   /* rempli par GLD_bGetViewportAttributes */

    GLD_bGetViewportAttributes(VIG_g_hDevice, VIG_g_hViewport, &stViewport);
    GLI_fn_vBlitSurfaceForBlitInBackBuffer(p_stVig->p_vSurface, (ubiU32)p_stVig->lWidth, (ubiU32)p_stVig->lHeight,
                                           stViewport.ulClipRightInPix, stViewport.ulClipLeftInPix,
                                           stViewport.ulClipBottomInPix, stViewport.ulClipTopInPix, 0);
}

/* 0x1734c0 */
void VIG_fn_vInitDeviceVignette(ubiS16 hDevice, ubiS16 hViewport, void *p_vParam)
{
    VIG_g_hDevice = hDevice;
    VIG_g_hViewport = hViewport;
    VIG_g_p_vDeviceParam = p_vParam;
}

/* 0x173510 */
void VIG_fn_vCloseBigFileVignette(void)
{
    FIL_fn_vCloseConcatFile(&VIG_g_p_stBigFileVignette);
}

/* 0x173720 */
void VIG_fn_vFirstInit(void)
{
    if (VIG_g_ucModuleId == 255)
        VIG_g_ucModuleId = Erm_fn_ucInitErrMsg();
}

/* ==== Vague 4 (lot affichage) ============================================================================ */

#define VIG_C_ulInfinite 0xFFFFFFFFu            /* attente sans limite (INFINITE) */

/* 0x173690 : lit les attributs de la fenêtre de la vignette, sous la protection du sémaphore du périphérique
 * (les attributs lus ne servent pas) */
void VIG_fn_vInitVignette(void)
{
    GLD_tdstViewportAttributes stViewport;

    WaitForSingleObject(VIG_g_p_vDeviceParam, VIG_C_ulInfinite);
    GLD_bGetViewportAttributes(VIG_g_hDevice, VIG_g_hViewport, &stViewport);
    ReleaseSemaphore(VIG_g_p_vDeviceParam, 1, NULL);
}

#define VIG_C_ulInsertCDStyle 0x40035u          /* boîte « réessayer / annuler », au premier plan */
#define VIG_C_lMessageBoxCancel 2               /* IDCANCEL */
#define VIG_C_eSynchroDefault 255

extern ubiU8 AI_g_ucExecuteVariableFlag;        /* en fait : début du chemin du CD (chaîne), voir vig.c */
extern const char VIG_g_szFormatCDPath[];
extern const char VIG_g_szInsertCD[];

/* Recopie la vignette dans la fenêtre de rendu et échange les tampons, sous la protection du sémaphore */
static void VIG_fn_vBlitAndFlip(VIG_tdstVignetteStructure *p_stVig)
{
    GLD_tdstViewportAttributes stViewport;

    WaitForSingleObject(VIG_g_p_vDeviceParam, VIG_C_ulInfinite);
    GLD_bGetViewportAttributes(VIG_g_hDevice, VIG_g_hViewport, &stViewport);
    GLI_fn_vBlitSurfaceForBlitInBackBuffer(p_stVig->p_vSurface, (ubiU32)p_stVig->lWidth, (ubiU32)p_stVig->lHeight,
                                           stViewport.ulClipRightInPix, stViewport.ulClipLeftInPix,
                                           stViewport.ulClipBottomInPix, stViewport.ulClipTopInPix, 0);
    ReleaseSemaphore(VIG_g_p_vDeviceParam, 1, NULL);
    WaitForSingleObject(VIG_g_p_vDeviceParam, VIG_C_ulInfinite);
    GLD_bFlipDeviceWithSynchro(VIG_g_hDevice, VIG_C_eSynchroDefault);
    ReleaseSemaphore(VIG_g_p_vDeviceParam, 1, NULL);
}

/* 0x1733a0 : recopie la vignette à l'écran et échange les tampons (si la vignette est chargée et l'application
 * active) */
void VIG_fn_vRefreshActualVignette(void)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;

    if (p_stVig->p_vSurface == NULL)
        return;
    MAIN_fn_vTreatWindowsMessages();
    MAIN_fn_vCheckForEvent();
    if (!MAIN_fn_bIsAppliActiveAndReady())
        return;
    VIG_fn_vBlitAndFlip(p_stVig);
}

/* 0x173260 : affiche la vignette, avec un fondu (bFade) ou par simple échange des tampons */
void VIG_fn_vDisplayVignette(ubiU8 bFade)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;
    GLD_tdstViewportAttributes stViewport;

    MAIN_fn_vTreatWindowsMessages();
    MAIN_fn_vCheckForEvent();
    if (!MAIN_fn_bIsAppliActiveAndReady())
        return;
    WaitForSingleObject(VIG_g_p_vDeviceParam, VIG_C_ulInfinite);
    GLD_bGetViewportAttributes(VIG_g_hDevice, VIG_g_hViewport, &stViewport);
    GLI_fn_vBlitSurfaceForBlitInBackBuffer(p_stVig->p_vSurface, (ubiU32)p_stVig->lWidth, (ubiU32)p_stVig->lHeight,
                                           stViewport.ulClipRightInPix, stViewport.ulClipLeftInPix,
                                           stViewport.ulClipBottomInPix, stViewport.ulClipTopInPix, 0);
    ReleaseSemaphore(VIG_g_p_vDeviceParam, 1, NULL);
    if (bFade) {
        GLI_fn_vDoCompleteFadeIn(4, p_stVig->p_vSurface);
    } else {
        WaitForSingleObject(VIG_g_p_vDeviceParam, VIG_C_ulInfinite);
        GLD_bFlipDeviceWithSynchro(VIG_g_hDevice, VIG_C_eSynchroDefault);
        ReleaseSemaphore(VIG_g_p_vDeviceParam, 1, NULL);
    }
}

/* Avance la barre de progression de ulAdd (sur ulBarMaxValue) ; si elle gagne au moins un pixel, la redessine
 * et l'affiche (messages de fenêtre traités quand elle gagne plus d'un cinquantième de sa largeur) */
static void VIG_fn_vAdvanceProgressBar(VIG_tdstVignetteStructure *p_stVig, ubiU32 ulAdd)
{
    ubiU32 ulWidth = p_stVig->ulBarRight - p_stVig->ulBarLeft - 3;
    ubiU32 ulPos;

    if (!p_stVig->bLoaded)
        return;
    p_stVig->ulBarAccumulatedValue += ulAdd;
    ulPos = p_stVig->ulBarAccumulatedValue * ulWidth / p_stVig->ulBarMaxValue;
    p_stVig->ulBarCurrentValue = ulPos;
    if (!(ulPos > p_stVig->ulBarDrawnPos))
        return;
    if (ulPos - p_stVig->ulBarDrawnPos > ulWidth / 10 / 5)
        MAIN_fn_vTreatWindowsMessages();
    MAIN_fn_vCheckForEvent();
    if (!MAIN_fn_bIsAppliActiveAndReady())
        return;
    VIG_fn_vRefreshBarToVignette(p_stVig->ulBarDrawnPos, p_stVig->ulBarCurrentValue);
    if (p_stVig->bLoaded && p_stVig->ulBarCurrentValue > p_stVig->ulBarDrawnPos) {
        MAIN_fn_vTreatWindowsMessages();
        MAIN_fn_vCheckForEvent();
        if (MAIN_fn_bIsAppliActiveAndReady())
            VIG_fn_vBlitAndFlip(p_stVig);
    }
    p_stVig->ulBarDrawnPos = p_stVig->ulBarCurrentValue;
}

/* 0x1724f0 */
void VIG_fn_vAddToProgressBar(ubiU32 ulAdd)
{
    VIG_fn_vAdvanceProgressBar(&VIG_g_stVignetteStructure, ulAdd);
}

/* 0x1726b0 : amène la barre de progression au bout */
void VIG_fn_vCompleteProgressBar(void)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;

    if (p_stVig->ulBarAccumulatedValue < p_stVig->ulBarMaxValue)
        VIG_fn_vAdvanceProgressBar(p_stVig, p_stVig->ulBarMaxValue - p_stVig->ulBarAccumulatedValue);
}

/* 0x173570 : ouvre le fichier concaténé des vignettes ; à défaut, le cherche sur le CD (« <CD>\<nom> ») et
 * réclame le CD jusqu'à l'obtenir (annuler : fin du programme). szName est modifié puis rétabli. */
void VIG_fn_vOpenBigFileVignette(char *szName)
{
    char szSavedName[280];

    GAM_fn_vEnterTransitionCriticalSection();
    VIG_g_p_stBigFileVignette = FIL_fn_vOpenConcatFile(szName);
    if (VIG_g_p_stBigFileVignette == NULL) {
        strcpy(szSavedName, szName);
        sprintf(szName, VIG_g_szFormatCDPath, (char *)&AI_g_ucExecuteVariableFlag, szSavedName);
        VIG_g_p_stBigFileVignette = FIL_fn_vOpenConcatFile(szName);
        while (VIG_g_p_stBigFileVignette == NULL) {
            if (Erm_fn_iMessageBox((char *)VIG_g_szInsertCD, (char *)VIG_g_szInsertCD, VIG_C_ulInsertCDStyle) ==
                VIG_C_lMessageBoxCancel)
                exit(-1);
            VIG_g_p_stBigFileVignette = FIL_fn_vOpenConcatFile(szName);
        }
        strcpy(szName, szSavedName);
    }
    GAM_fn_vLeaveTransitionCriticalSection();
}
