/*
 * vig.c — module VIG : vignette de chargement (surface de blit) et barre de progression dessinée dedans.
 * Globales : src/vig/globals.tsv.
 * EN: vig.c — VIG module: loading picture (blit surface) and progress bar drawn in it.
 * Globals: src/vig/globals.tsv.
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
 * ou plus donne 0 (ou le signe) au lieu d'un comportement indéfini en C.
 * EN: PowerPC shifts (slw, sraw): only the low 6 bits of the bit count matter, and a shift of 32 or more gives
 * 0 (or the sign) instead of undefined behavior in C. */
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

/* 0x171f50 : libère la vignette courante (même code que VIG_fn_vFreeVignette) puis charge la nouvelle
 * EN: frees the current loading picture (same code as VIG_fn_vFreeVignette) then loads the new one */
void VIG_fn_vLoadVignetteInStructure(char *p_szName)
{
    VIG_fn_vFreeVignette();
    VIG_fn_vLoadBMPVignette(p_szName);
}

/* Pixel 32 bits (x, y) de la vignette, l'adresse relue à chaque accès comme dans l'original
 * EN: 32-bit pixel (x, y) of the picture, the address reread at each access as in the original */
static ubiU8 *VIG_fn_p_ucPixel32(ubiS32 lX, ubiS32 lY)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;
    ubiU32 ulIndex = (ubiU32)lX + (ubiU32)p_stVig->lWidth * (ubiU32)lY;

    return (ubiU8 *)p_stVig->p_vBuffer + ulIndex * 4;
}

/* Mélange d'une composante 32 bits (octet 0..255) avec la couleur : alpha * octet / 255 + couleur * (1 - alpha),
 * en double précision comme le fmadd d'origine
 * EN: Blend of a 32-bit component (byte 0..255) with the color: alpha * byte / 255 + color * (1 - alpha), in
 * double precision like the original fmadd */
static ubiS32 VIG_fn_lBlend32(ubiU8 ucPixel, MTH_tdxReal xColor, MTH_tdxReal xAlpha, MTH_tdxReal xOneMinusAlpha)
{
    MTH_tdxReal xValue = (MTH_tdxReal)__builtin_fma((double)xAlpha, (double)ucPixel / 255.0,
                                                    (double)(xColor * xOneMinusAlpha));

    return R3_FloatToS32(255.0f * xValue);
}

/* Composante 16 bits ramenée sur 8 bits | EN: 16-bit component brought to 8 bits */
static ubiU32 VIG_fn_ulExtract16(ubiU32 uwPixel, GLD_tdstPixelComponent *p_stComp)
{
    ubiU32 ulValue = (ubiU32)VIG_fn_lShiftRight((ubiS32)(uwPixel & (p_stComp->ulMask & 0xffff)), p_stComp->lShift);

    return VIG_fn_ulShiftLeft(ulValue & 0xffff, 8 - p_stComp->lNbBits) & 0xffff;
}

/* Mélange d'une composante 16 bits : octet * alpha + 255 * couleur * (1 - alpha)
 * EN: Blend of a 16-bit component: byte * alpha + 255 * color * (1 - alpha) */
static ubiS32 VIG_fn_lBlend16(ubiU32 ulPixel8, MTH_tdxReal xColor, MTH_tdxReal xAlpha)
{
    MTH_tdxReal xValue = (MTH_tdxReal)__builtin_fma(255.0 * (double)xColor, 1.0 - (double)xAlpha,
                                                    (double)((MTH_tdxReal)ulPixel8 * xAlpha));

    return R3_FloatToS32(xValue);
}

/* Composante 8 bits remise au format 16 bits | EN: 8-bit component put back in 16-bit format */
static ubiU32 VIG_fn_ulPack16(ubiS32 lValue, GLD_tdstPixelComponent *p_stComp)
{
    ubiU32 ulValue = (ubiU32)VIG_fn_lShiftRight(lValue & 0xff, 8 - p_stComp->lNbBits) & 0xffff;

    return VIG_fn_ulShiftLeft(ulValue, p_stComp->lShift);
}

/* 0x172e60 : mélange la couleur (selon son alpha) dans le pixel (x, y) de la vignette verrouillée
 * EN: blends the color (according to its alpha) into pixel (x, y) of the locked picture */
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

        /* l'original lit les octets 0 à 2 et écrit les octets 3 à 1
         * EN: the original reads bytes 0 to 2 and writes bytes 3 to 1 */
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

/* Composante interpolée entre les quatre coins : somme des couleur * poids / poids total
 * EN: Component interpolated between the four corners: sum of the color * weight / total weight */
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

/* 0x172880 : redessine l'intérieur de la barre (dégradé des quatre coins) entre les abscisses ulStart et ulEnd
 * EN: redraws the inside of the bar (gradient of the four corners) between abscissas ulStart and ulEnd */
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
        ubiU32 ulFromBottom = ulHeight - (p_stVig->ulBarBottom - ulY);   /* poids des coins du bas
                                                                          * EN: weights of the bottom corners */
        ubiU32 ulFromTop = ulHeight - (ulY - p_stVig->ulBarTop);         /* poids des coins du haut
                                                                          * EN: weights of the top corners */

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

/* 0x172ce0 : dessine la barre vide (fond et contour), puis sa partie remplie
 * EN: draws the empty bar (background and outline), then its filled part */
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

/* 0x1731c0 : copie la vignette dans la fenêtre de rendu choisie du tampon arrière
 * EN: copies the picture into the chosen rendering window of the back buffer */
void VIG_fn_vCopyVignetteToBackBuffer(void)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;
    GLD_tdstViewportAttributes stViewport;   /* rempli par GLD_bGetViewportAttributes
                                              * EN: filled in by GLD_bGetViewportAttributes */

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

/* ==== Vague 4 (lot affichage) ============================================================================
 * EN: ==== Wave 4 (affichage batch) ============================================================================= */

#define VIG_C_ulInfinite 0xFFFFFFFFu            /* attente sans limite (INFINITE) | EN: unlimited wait (INFINITE) */

/* 0x173690 : lit les attributs de la fenêtre de la vignette, sous la protection du sémaphore du périphérique
 * (les attributs lus ne servent pas)
 * EN: reads the attributes of the picture's window, under the protection of the device semaphore (the
 * attributes read are not used) */
void VIG_fn_vInitVignette(void)
{
    GLD_tdstViewportAttributes stViewport;

    WaitForSingleObject(VIG_g_p_vDeviceParam, VIG_C_ulInfinite);
    GLD_bGetViewportAttributes(VIG_g_hDevice, VIG_g_hViewport, &stViewport);
    ReleaseSemaphore(VIG_g_p_vDeviceParam, 1, NULL);
}

#define VIG_C_ulInsertCDStyle 0x40035u          /* boîte « réessayer / annuler », au premier plan
                                                 * EN: "retry / cancel" box, in the foreground */
#define VIG_C_lMessageBoxCancel 2               /* IDCANCEL */
#define VIG_C_eSynchroDefault 255

extern char GAM_g_szRootDirectory[];   /* répertoire racine du jeu ou du CD (chaîne ; supposé)
                                        * EN: root directory of the game or CD (string; assumed) */

/* Recopie la vignette dans la fenêtre de rendu et échange les tampons, sous la protection du sémaphore
 * EN: Copies the picture into the rendering window and swaps the buffers, under the protection of the semaphore */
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
 * active)
 * EN: copies the picture to the screen and swaps the buffers (if the picture is loaded and the application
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

/* 0x173260 : affiche la vignette, avec un fondu (bFade) ou par simple échange des tampons
 * EN: displays the picture, with a fade (bFade) or by a simple buffer swap */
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
 * et l'affiche (messages de fenêtre traités quand elle gagne plus d'un cinquantième de sa largeur)
 * EN: Advances the progress bar by ulAdd (out of ulBarMaxValue); if it gains at least one pixel, redraws it and
 * displays it (window messages processed when it gains more than a fiftieth of its width) */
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

/* 0x1726b0 : amène la barre de progression au bout | EN: brings the progress bar to the end */
void VIG_fn_vCompleteProgressBar(void)
{
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;

    if (p_stVig->ulBarAccumulatedValue < p_stVig->ulBarMaxValue)
        VIG_fn_vAdvanceProgressBar(p_stVig, p_stVig->ulBarMaxValue - p_stVig->ulBarAccumulatedValue);
}

/* 0x173570 : ouvre le fichier concaténé des vignettes ; à défaut, le cherche sur le CD (« <CD>\<nom> ») et
 * réclame le CD jusqu'à l'obtenir (annuler : fin du programme). szName est modifié puis rétabli.
 * EN: opens the concatenated file of loading pictures; failing that, looks for it on the CD ("<CD>\<name>") and
 * asks for the CD until it gets it (cancel: end of program). szName is modified then restored. */
void VIG_fn_vOpenBigFileVignette(char *szName)
{
    char szSavedName[280];

    GAM_fn_vEnterTransitionCriticalSection();
    VIG_g_p_stBigFileVignette = FIL_fn_vOpenConcatFile(szName);
    if (VIG_g_p_stBigFileVignette == NULL) {
        strcpy(szSavedName, szName);
        sprintf(szName, "%s\\%s", GAM_g_szRootDirectory, szSavedName);
        VIG_g_p_stBigFileVignette = FIL_fn_vOpenConcatFile(szName);
#ifdef R3_NATIVE
        /* portage : pas de CD à réclamer ; message, puis fin | EN: port: no CD to ask for; message, then end */
        if (VIG_g_p_stBigFileVignette == NULL)
            R3_vFatalMissingDataFile(szName);
#endif
        while (VIG_g_p_stBigFileVignette == NULL) {
            if (Erm_fn_iMessageBox((char *)"Please insert the CD", (char *)"Please insert the CD", VIG_C_ulInsertCDStyle) ==
                VIG_C_lMessageBoxCancel)
                exit(-1);
            VIG_g_p_stBigFileVignette = FIL_fn_vOpenConcatFile(szName);
        }
        strcpy(szName, szSavedName);
    }
    GAM_fn_vLeaveTransitionCriticalSection();
}

/* ==== Vague 7 (lot fx) ==================================================================================
 * EN: ==== Wave 7 (fx batch) ================================================================================== */
#include "../fil/fil.h"

extern VIG_tdstCallback VIG_g_stLoadCallback;
extern char VIG_g_szVignettePath[];

char *stristr(const char *szString, const char *szSearched);
char *fn_szGetVignettesDataPath(void);
void FIL_fn_vLoadJPGFromFileWithoutInvertPicture(char *p_szPath, char *p_szName, FIL_tdstPictureDesc_ *p_stPicture);
ubiU8 GLI_fn_ucAllocSurfaceForBlit(void **p_p_vSurface, ubiU32 ulWidth, ubiU32 ulHeight, ubiU8 ucBitsPerPixel);
void GLD_vBitmapConvert24bTo16bPixelFormat(ubiU16 *p_uwDst, ubiU8 *p_ucSrc, ubiS32 lWidth, ubiS32 lHeight);
void GLD_vBitmapConvert24bTo32bPixelFormat(ubiU8 *p_ucDst, ubiU8 *p_ucSrc, ubiS32 lWidth, ubiS32 lHeight);
void GLD_vBitmapConvert16bPixelFormat(GLD_stPixelFormat *p_stDst, GLD_stPixelFormat *p_stSrc, ubiU16 *p_uwPixels,
                                      ubiS32 lSize);
void GLD_vSetDefinedPixelFormat(GLD_stPixelFormat *p_stFormat, ubiS16 wIndex);

#define VIG_C_ulNameSize 1024
#define VIG_C_uwErmChannel 10
#define VIG_C_uwErrNoPicture 4                /* aucune image trouvée sous ce nom
                                               * EN: no image found under this name */
#define VIG_C_uwErrBadFormat 5                /* conversion impossible vers le format de la surface
                                               * EN: conversion to the surface format impossible */
#define VIG_C_wPixelFormat565 12              /* format défini des pixels 16 bits convertis (supposé)
                                               * EN: defined format of the converted 16-bit pixels (assumed) */

/* Copie de lSize octets : 1, 2, 4 et 8 octets copiés directement (comme l'original), sinon BlockMoveData
 * EN: Copy of lSize bytes: 1, 2, 4 and 8 bytes copied directly (like the original), otherwise BlockMoveData */
static void VIG_fn_vCopyPixels(void *p_vDst, void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(ubiU16 *)p_vSrc;
        break;
    case 4:
        *(ubiU32 *)p_vDst = *(ubiU32 *)p_vSrc;
        break;
    case 8:
        ((ubiU32 *)p_vDst)[0] = ((ubiU32 *)p_vSrc)[0];
        ((ubiU32 *)p_vDst)[1] = ((ubiU32 *)p_vSrc)[1];
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, (ubiU32)lSize);
        break;
    }
}

/* Remplace l'extension du nom (à partir du dernier point)
 * EN: Replaces the extension of the name (from the last dot) */
static void VIG_fn_vSetExtension(char *szName, const char *szExtension)
{
    strcpy(strrchr(szName, '.'), szExtension);
}

/* 0x171fe0 — charge l'image de la vignette (« Random<nom,min,max> » : nom suivi d'un numéro tiré entre min et max)
 * dans une surface de blit : GF du fichier concaténé, sinon TGA, JPG, PNG, BMP ; pixels convertis si la surface
 * n'a pas la profondeur de l'image.
 * EN: loads the loading picture's image ("Random<name,min,max>": name followed by a number drawn between min
 * and max) into a blit surface: GF from the concatenated file, otherwise TGA, JPG, PNG, BMP; pixels
 * converted if the surface does not have the depth of the image. */
void VIG_fn_vLoadBMPVignette(char *p_szName)
{
    char szName[VIG_C_ulNameSize];
    ubiS32 lMin, lMax, lNumber;
    FIL_tdstPictureDesc_ stPicture;
    GLD_stPixelFormat stSurfaceFormat, stDefinedFormat;
    VIG_tdstVignetteStructure *p_stVig = &VIG_g_stVignetteStructure;
    ubiU8 ucBitsPerPixel;

    if (stristr(p_szName, "Random") != NULL) {
        sscanf(p_szName, "Random<%[^,],%d,%d>", szName, &lMin, &lMax);
        if (lMax == lMin) {
            lNumber = lMax;
        } else {
            ubiS32 lBase;

            srand(time(NULL));
            lBase = lMin;
            lNumber = lBase + rand() % (lMax - lBase);
        }
        sprintf(szName, "%s%02d.gf", szName, lNumber);
    } else {
        strcpy(szName, p_szName);
    }
    strcpy(VIG_g_szVignettePath, fn_szGetVignettesDataPath());
    VIG_fn_vSetExtension(szName, ".gf");
    FIL_fn_vLoadGFFromConcatFileWithInvertPicture(VIG_g_p_stBigFileVignette, VIG_g_szVignettePath, szName,
                                                  &stPicture);
    if (stPicture.p_ucData == NULL) {
        VIG_fn_vSetExtension(szName, ".tga");
        FIL_fn_vLoadTGAFromFileWithInvertPicture(VIG_g_szVignettePath, szName, &stPicture);
    }
    if (stPicture.p_ucData == NULL) {
        VIG_fn_vSetExtension(szName, ".jpg");
        FIL_fn_vLoadJPGFromFileWithoutInvertPicture(VIG_g_szVignettePath, szName, &stPicture);
    }
    if (stPicture.p_ucData == NULL) {
        VIG_fn_vSetExtension(szName, ".png");
        FIL_fn_vLoadPNGFromFileWithoutInvertPicture(VIG_g_szVignettePath, szName, &stPicture);
    }
    if (stPicture.p_ucData == NULL) {
        VIG_fn_vSetExtension(szName, ".bmp");
        FIL_fn_vLoadBMPFromFileWithInvertPicture(VIG_g_szVignettePath, szName, &stPicture);
    }
    if (stPicture.p_ucData == NULL) {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(VIG_C_uwErmChannel, VIG_g_ucModuleId, 0, VIG_C_uwErrNoPicture, -1, 255, 255, NULL);
        return;
    }

    p_stVig->lWidth = (ubiS32)stPicture.ulWidth;
    p_stVig->lHeight = (ubiS32)stPicture.ulHeight;
    ucBitsPerPixel = (ubiU8)(stPicture.ucBytesPerPixel << 3);
    strcpy(p_stVig->szVignetteName, szName);
    if (p_stVig->p_vSurface != NULL)
        GLI_fn_vFreeSurfaceForBlit(&p_stVig->p_vSurface);
    p_stVig->ucBitsPerPixel =
        GLI_fn_ucAllocSurfaceForBlit(&p_stVig->p_vSurface, p_stVig->lWidth, p_stVig->lHeight, ucBitsPerPixel);
    p_stVig->p_vBuffer = GLI_fn_p_vLockSurfaceForBlit(p_stVig->p_vSurface);
    if (p_stVig->ucBitsPerPixel == ucBitsPerPixel) {
        ubiU32 ulSize = ((ubiU32)p_stVig->ucBitsPerPixel * ((ubiU32)p_stVig->lWidth * (ubiU32)p_stVig->lHeight)) >> 3;

        VIG_fn_vCopyPixels(p_stVig->p_vBuffer, stPicture.p_ucData, (ubiS32)ulSize);
    } else if (p_stVig->ucBitsPerPixel == 32 && ucBitsPerPixel == 24) {
        GLD_vBitmapConvert24bTo32bPixelFormat((ubiU8 *)p_stVig->p_vBuffer, stPicture.p_ucData, p_stVig->lWidth,
                                              p_stVig->lHeight);
    } else if (p_stVig->ucBitsPerPixel == 16 && ucBitsPerPixel == 24) {
        GLD_vBitmapConvert24bTo16bPixelFormat((ubiU16 *)p_stVig->p_vBuffer, stPicture.p_ucData, p_stVig->lWidth,
                                              p_stVig->lHeight);
        GLD_vSetDefinedPixelFormat(&stDefinedFormat, VIG_C_wPixelFormat565);
        GLI_fn_vGetSurfacePixelFormat(p_stVig->p_vSurface, &stSurfaceFormat);
        GLD_vBitmapConvert16bPixelFormat(&stSurfaceFormat, &stDefinedFormat, (ubiU16 *)p_stVig->p_vBuffer,
                                         p_stVig->lHeight * (p_stVig->lWidth << 1));
    } else {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(VIG_C_uwErmChannel, VIG_g_ucModuleId, 0, VIG_C_uwErrBadFormat, -1, 255, 255, NULL);
    }
    GLI_fn_vUnLockSurfaceForBlit(p_stVig->p_vSurface, &p_stVig->p_vBuffer);
    FIL_fn_vFreePicture(&stPicture);
    if (VIG_g_stLoadCallback.bDisabled == 0)
        VIG_g_stLoadCallback.p_fnCallback();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_VIG_fn_vAddBarToVignette[] __asm__(R3_ASM_NAME("VIG_fn_vAddBarToVignette"));
extern char r3n_VIG_fn_vLoadBMPVignette[] __asm__(R3_ASM_NAME("VIG_fn_vLoadBMPVignette"));
ubiS16 VIG_g_hDevice;   /* données+0x206d1a */
ubiS16 VIG_g_hViewport;   /* données+0x206d18 */
FIL_tdstConcatFile_ *VIG_g_p_stBigFileVignette;   /* données+0x206d10 */
void *VIG_g_p_vDeviceParam;   /* données+0x206d14 */
VIG_tdstCallback VIG_g_stBarCallback = {{212, 247, 9, 51}, 0x4u, {0, 0, 0, 132}, (void *)r3n_VIG_fn_vAddBarToVignette};   /* données+0x11ce0 */
VIG_tdstCallback VIG_g_stLoadCallback = {{212, 247, 9, 51}, 0x4u, {0, 0, 0, 132}, (void *)r3n_VIG_fn_vLoadBMPVignette};   /* données+0x11c5c */
VIG_tdstVignetteStructure VIG_g_stVignetteStructure;   /* données+0x206d20 */
char VIG_g_szVignettePath[100];   /* données+0x206cac */
ubiU8 VIG_g_ucModuleId = 0xffu;   /* données+0x11c5a */
#endif /* R3_NATIVE */
