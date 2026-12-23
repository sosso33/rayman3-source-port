/*
 * gld.c — module GLD : périphériques d'affichage, fenêtres de rendu, synchronisation, conversions de pixels.
 * Globales : src/gld/globals.tsv.
 * EN: gld.c — GLD module: display devices, rendering viewports, synchronization, pixel conversions.
 * Globals: src/gld/globals.tsv.
 */
#include "gld.h"
#include "../tmr/tmr.h"
#include "../platform/r3_port.h"

#define GLD_C_wNoTimer ((ubiU16)0xBEEF)   /* minuteur de synchronisation pas encore créé
                                           * EN: synchronization timer not yet created */
#define GLD_C_wTimerType 1

extern GLD_tdstDevice *GLD_g_a_p_stDevices[GLD_C_lMaxDevices];
extern ubiU32 GLD_g_ulBackgroundColor;
extern ubiU16 GLD_g_uwSmoothSynchroTimer;
extern ubiS32 GLD_g_lSmoothSynchroCount1;
extern ubiS32 GLD_g_lSmoothSynchroCount2;
extern MTH_tdxReal GLD_g_xMillisecondsPerTick;
extern ubiS32 GLD_g_lNbFlips;
extern ubiS32 GLD_g_bDeviceBusy;
extern ubiS32 GLD_g_bWaitBeforeDraw;

/* Attente active de l'original : la valeur n'est lue qu'une fois, la boucle est donc sans fin si elle est
 * non nulle.
 * EN: Original's busy wait: the value is read only once, so the loop is endless if it is nonzero. */
static void GLD_fn_vWaitWhile(ubiS32 bFlag)
{
    if (bFlag != 0)
        for (;;) {
        }
}

/* 0x12cd70 */
void GLD_fn_vD3DUpdateViewMatrixFromCamera(GLD_tdstViewportAttributes *p_stVpt)
{
    GLI_DRV_fn_vSetClipping(p_stVpt);
    GLI_DX8_bSetD3DViewMatrixFromCamera(p_stVpt->p_vSpecificToXD->p_stCam);
}

/* 0x12ce10 */
ACP_tdxBool GLD_bSetBackgroundColorForDevice(ubiS16 hDev, ubiU32 ulColor)
{
    (void)hDev;
    GLD_g_ulBackgroundColor = ulColor;
    return 1;
}

/* 0x12ce60 : la fenêtre est désignée par hVp (périphérique hVp / 16, fenêtre hVp % 16) ; hDev est ignoré
 * EN: the viewport is designated by hVp (device hVp / 16, viewport hVp % 16); hDev is ignored */
ACP_tdxBool GLD_bGiveSpecificAttributesToViewport(ubiS16 hDev, ubiS16 hVp, void *p_vSpecific)
{
    (void)hDev;
    GLD_g_a_p_stDevices[(ubiS16)(hVp / GLD_C_lMaxViewportsPerDevice)]
        ->a_p_stViewports[(ubiS16)(hVp % GLD_C_lMaxViewportsPerDevice)]
        ->p_vSpecificToXD = (GLD_tdstSpecificAttributes *)p_vSpecific;
    return 1;
}

/* 0x12d180 : échange les tampons, puis relance le minuteur de synchronisation
 * EN: swaps the buffers, then restarts the synchronization timer */
ACP_tdxBool GLD_bFlipDeviceWithSynchro(ubiS16 hDev, GLD_tdeSynchro eSynchro)
{
    ubiS32 lNbFlips = GLD_g_lNbFlips;

    (void)hDev;
    (void)eSynchro;
    GLD_g_bDeviceBusy = 1;
    {
        ubiS32 bWait = GLD_g_bWaitBeforeDraw;

        GLD_g_lNbFlips = lNbFlips + 1;
        GLD_fn_vWaitWhile(bWait);
    }
    GLI_DRV_vFlipDeviceWithSyncro();
    GLD_g_bDeviceBusy = 0;
    TMR_fn_wResetTimer((ubiS16)GLD_g_uwSmoothSynchroTimer);
    TMR_fn_wStartTimer((ubiS16)GLD_g_uwSmoothSynchroTimer);
    return 1;
}

/* 0x12d240 : crée le minuteur au premier appel (et mémorise la durée d'un tic en ms), puis le relance
 * EN: creates the timer on the first call (and memorizes the duration of a tick in ms), then restarts it */
void GLD_fn_vInitSmoothSynchro(void)
{
    if (GLD_g_uwSmoothSynchroTimer == GLD_C_wNoTimer) {
        ubiU32 ulFrequency;
        ubiS16 wTimer = TMR_fn_wCreateTimer(GLD_C_wTimerType);

        GLD_g_uwSmoothSynchroTimer = (ubiU16)wTimer;
        TMR_fn_wGetTimerFrequency(wTimer, &ulFrequency);
        GLD_g_xMillisecondsPerTick = 1000.0f / (MTH_tdxReal)ulFrequency;
    }
    GLD_g_lSmoothSynchroCount1 = 0;
    GLD_g_lSmoothSynchroCount2 = 0;
    TMR_fn_wResetTimer((ubiS16)GLD_g_uwSmoothSynchroTimer);
    TMR_fn_wStartTimer((ubiS16)GLD_g_uwSmoothSynchroTimer);
}

/* 0x12d310 : comme GLD_bGiveSpecificAttributesToViewport, le périphérique est hVp / 16
 * EN: like GLD_bGiveSpecificAttributesToViewport, the device is hVp / 16 */
ACP_tdxBool GLD_bWriteToViewportFinished(ubiS16 hDev, ubiS16 hVp)
{
    (void)hDev;
    GLD_g_a_p_stDevices[(ubiS16)(hVp / GLD_C_lMaxViewportsPerDevice)]->bWritingToViewport = 0;
    return 1;
}

/* 0x12d4a0 */
ACP_tdxBool GLD_bEndWriteToDevice(ubiS16 hDev, GLD_tdstViewportAttributes *p_stVpt)
{
    (void)hDev;
    (void)p_stVpt;
    return GLI_DRV_bEndScene();
}

/* 0x12d510 */
ACP_tdxBool GLD_bBeginWriteToDevice(ubiS16 hDev)
{
    (void)hDev;
    return GLI_DRV_bBeginScene();
}

/* 0x12dc80 : bit 1 du choix = tampon de profondeur (supposé), bit 0 = couleur de fond
 * EN: bit 1 of the choice = depth buffer (assumed), bit 0 = background color */
ACP_tdxBool GLD_bClearViewportWithChoice(ubiS16 hDev, ubiS16 hVp, ubiS16 wChoice)
{
    (void)hDev;
    (void)hVp;
    GLI_DRV_vClearDevice(wChoice & 2, wChoice & 1, GLD_g_ulBackgroundColor);
    return 1;
}

/* 0x12dcf0 */
ACP_tdxBool GLD_bClearDevice(ubiS16 hDev)
{
    (void)hDev;
    GLD_g_bDeviceBusy = 1;
    GLD_fn_vWaitWhile(GLD_g_bWaitBeforeDraw);
    GLI_DRV_vClearDevice(2, 1, 0);
    GLD_g_bDeviceBusy = 0;
    return 1;
}

/* 0x12dd80 */
ACP_tdxBool GLD_bIsDeviceHandleValid(ubiS16 hDev)
{
    if (hDev < 0 || hDev >= GLD_C_lMaxDevices)
        return 0;
    return GLD_g_a_p_stDevices[hDev] != NULL;
}

/* 0x12e200 */
void GLD_vGetBackBufferInStretched24BitsAA(ubiS16 hDev, ubiS16 hVp, ubiU32 ulWidth, ubiU32 ulHeight,
                                           ubiU8 *p_ucBuffer)
{
    (void)hDev;
    (void)hVp;
    GLI_DRV_bGetBackBufferInStretched24BppFormat(ulWidth, ulHeight, p_ucBuffer);
}

/* 0x12e270 */
void GLD_vGetFrontBufferIn24BitsAA(ubiS16 hDev, ubiS16 hVp, ubiU32 ulWidth, ubiU32 ulHeight, ubiU8 *p_ucBuffer)
{
    (void)hDev;
    (void)hVp;
    GLI_DRV_bGetFrontBufferIn24BppFormat(ulWidth, ulHeight, p_ucBuffer);
}

/* 0x12e2e0 : RVB 8-8-8 -> 5-6-5 */
void GLD_vBitmapConvert24bTo16bPixelFormat(ubiU16 *p_uwDst, ubiU8 *p_ucSrc, ubiS32 lWidth, ubiS32 lHeight)
{
    ubiS32 lRow, lX, lRowStart = 0;

    for (lRow = 0; lRow < lHeight; lRow++) {
        for (lX = 0; lX < lWidth; lX++) {
            ubiU32 ulG = p_ucSrc[1], ulR = p_ucSrc[0], ulB = p_ucSrc[2];

            p_uwDst[lRowStart + lX] = (ubiU16)(((ulR << 8) & 0xF800) | ((ulG << 3) & 0x07E0) | (ulB >> 3));
            p_ucSrc += 3;
        }
        lRowStart += lWidth;
    }
}

/* 0x12e4f0 : RVB 8-8-8 -> xRVB 8-8-8-8 (l'octet x n'est pas écrit)
 * EN: RGB 8-8-8 -> xRGB 8-8-8-8 (byte x is not written) */
void GLD_vBitmapConvert24bTo32bPixelFormat(ubiU8 *p_ucDst, ubiU8 *p_ucSrc, ubiS32 lWidth, ubiS32 lHeight)
{
    ubiS32 lNb = lHeight * lWidth, i;

    for (i = 0; i < lNb; i++) {
        p_ucDst[1] = p_ucSrc[0];
        p_ucDst[2] = p_ucSrc[1];
        p_ucDst[3] = p_ucSrc[2];
        p_ucSrc += 3;
        p_ucDst += 4;
    }
}

/* Décalages comme slw / sraw sur des valeurs positives : seuls 6 bits du décalage comptent, 0 au-delà de 31
 * EN: Shifts like slw / sraw on positive values: only 6 bits of the shift count, 0 beyond 31 */
static ubiU32 GLD_fn_ulShiftLeft(ubiU32 ulValue, ubiS32 lShift)
{
    lShift &= 63;
    return lShift >= 32 ? 0 : ulValue << lShift;
}

static ubiU32 GLD_fn_ulShiftRight(ubiU32 ulValue, ubiS32 lShift)
{
    lShift &= 63;
    return lShift >= 32 ? 0 : ulValue >> lShift;
}

/* Une composante : extraite selon le format source, ramenée à 8 bits, puis au format destination. Les
 * nombres de bits sont lus une fois avant la boucle, masques et décalages à chaque pixel (les pixels peuvent
 * recouvrir les formats : comme l'original).
 * EN: One component: extracted according to the source format, brought to 8 bits, then to the destination
 * format. The bit counts are read once before the loop, masks and shifts at each pixel (the pixels may
 * overlap the formats: like the original). */
static ubiU32 GLD_fn_ulConvertComponent(ubiU16 uwPixel, GLD_tdstPixelComponent *p_stDst,
                                        GLD_tdstPixelComponent *p_stSrc, ubiS32 lSrcTo8, ubiS32 l8ToDst)
{
    ubiU16 uwValue = (ubiU16)GLD_fn_ulShiftRight(uwPixel & (ubiU16)p_stSrc->ulMask, p_stSrc->lShift);

    uwValue = (ubiU16)GLD_fn_ulShiftLeft(uwValue, lSrcTo8);
    uwValue = (ubiU16)GLD_fn_ulShiftRight(uwValue, l8ToDst);
    return GLD_fn_ulShiftLeft(uwValue, p_stDst->lShift);
}

/* 0x12e670 : convertit sur place lSize octets de pixels 16 bits du format p_stSrc au format p_stDst
 * EN: converts in place lSize bytes of 16-bit pixels from format p_stSrc to format p_stDst */
void GLD_vBitmapConvert16bPixelFormat(GLD_stPixelFormat *p_stDst, GLD_stPixelFormat *p_stSrc, ubiU16 *p_uwPixels,
                                      ubiS32 lSize)
{
    unsigned long ulEnd;
    ubiS32 lRSrc, lGSrc, lBSrc, lRDst, lGDst, lBDst;

    if (p_stDst->wFormat == p_stSrc->wFormat)
        return;
    lRSrc = 8 - p_stSrc->stRed.lNbBits;
    lGSrc = 8 - p_stSrc->stGreen.lNbBits;
    lBSrc = 8 - p_stSrc->stBlue.lNbBits;
    lRDst = 8 - p_stDst->stRed.lNbBits;
    lGDst = 8 - p_stDst->stGreen.lNbBits;
    lBDst = 8 - p_stDst->stBlue.lNbBits;
    /* fin calculée en adresse non signée (comme l'original : une taille négative peut faire le tour)
     * EN: end computed as an unsigned address (like the original: a negative size can wrap around) */
    ulEnd = (unsigned long)p_uwPixels + (unsigned long)(ubiU32)((lSize / 2) * 2);
    for (; (unsigned long)p_uwPixels < ulEnd; p_uwPixels++) {
        ubiU16 uwPixel = *p_uwPixels;
        ubiU32 ulR = GLD_fn_ulConvertComponent(uwPixel, &p_stDst->stRed, &p_stSrc->stRed, lRSrc, lRDst);
        ubiU32 ulG = GLD_fn_ulConvertComponent(uwPixel, &p_stDst->stGreen, &p_stSrc->stGreen, lGSrc, lGDst);
        ubiU32 ulB = GLD_fn_ulConvertComponent(uwPixel, &p_stDst->stBlue, &p_stSrc->stBlue, lBSrc, lBDst);

        *p_uwPixels = (ubiU16)(ulB | ulR | ulG);
    }
}

/* ==== Vague 4 (lot affichage) ============================================================================
 * EN: ==== Wave 4 (affichage batch) ============================================================================= */

extern GLD_stPixelFormat GLD_g_a_stDefinedPixelFormats[];

/* Fenêtre hVp : périphérique hVp / 16, rang hVp % 16 (division signée, comme l'original)
 * EN: Viewport hVp: device hVp / 16, rank hVp % 16 (signed division, like the original) */
static GLD_tdstViewportAttributes *GLD_fn_p_stGetViewport(ubiS16 hVp)
{
    return GLD_g_a_p_stDevices[(ubiS16)(hVp / GLD_C_lMaxViewportsPerDevice)]
        ->a_p_stViewports[(ubiS16)(hVp % GLD_C_lMaxViewportsPerDevice)];
}

/* 0x12d020 : nouvelle position (et taille) de la fenêtre hVp : attributs recopiés, tailles en pixels recalculées,
 * puis rendus à l'appelant
 * EN: new position (and size) of viewport hVp: attributes copied, sizes in pixels recomputed, then returned to
 * the caller */
ACP_tdxBool GLD_bSetViewportPosition(ubiS16 hDev, ubiS16 hVp, GLD_tdstViewportAttributes *p_stVpt)
{
    GLD_tdstDevice *p_stDevice;
    GLD_tdstViewportAttributes *p_stViewport;

    (void)hDev;
    GLD_g_bDeviceBusy = 1;
    GLD_fn_vWaitWhile(GLD_g_bWaitBeforeDraw);
    p_stDevice = GLD_g_a_p_stDevices[(ubiS16)(hVp / GLD_C_lMaxViewportsPerDevice)];
    p_stViewport = p_stDevice->a_p_stViewports[(ubiS16)(hVp % GLD_C_lMaxViewportsPerDevice)];
    memset(p_stViewport, 0, GLD_C_ulViewportAllocSize);
    R3_MemMove(p_stViewport, p_stVpt, sizeof(GLD_tdstViewportAttributes));
    fn_vUpdateViewportSizesInPixels(p_stDevice, p_stViewport);
    p_stViewport->p_cVirtualScreen = NULL;
    p_stViewport->lPitch = -1;
    R3_MemMove(p_stVpt, p_stViewport, sizeof(GLD_tdstViewportAttributes));
    GLD_g_bDeviceBusy = 0;
    return 1;
}

/* 0x12d370 : début d'écriture dans la fenêtre hVp : attributs rendus, découpe et matrice de vue du pilote
 * EN: start of writing in viewport hVp: attributes returned, clipping and view matrix of the driver */
ACP_tdxBool GLD_bRequestWriteToViewport(ubiS16 hDev, ubiS16 hVp, GLD_tdstViewportAttributes *p_stVpt,
                                        ubiS32 *p_bCanWrite)
{
    GLD_tdstDevice *p_stDevice;

    (void)hDev;
    GLD_g_bDeviceBusy = 1;
    GLD_fn_vWaitWhile(GLD_g_bWaitBeforeDraw);
    p_stDevice = GLD_g_a_p_stDevices[(ubiS16)(hVp / GLD_C_lMaxViewportsPerDevice)];
    *p_bCanWrite = 1;
    R3_MemMove(p_stVpt, p_stDevice->a_p_stViewports[(ubiS16)(hVp % GLD_C_lMaxViewportsPerDevice)],
               sizeof(GLD_tdstViewportAttributes));
    p_stDevice->bWritingToViewport = 1;
    GLD_g_bDeviceBusy = 0;
    GLI_DRV_fn_vSetClipping(p_stVpt);
    GLI_DX8_bSetD3DViewMatrixFromCamera(p_stVpt->p_vSpecificToXD->p_stCam);
    return 1;
}

/* 0x12d560 : copie des attributs de la fenêtre hVp | EN: copy of the attributes of viewport hVp */
ACP_tdxBool GLD_bGetViewportAttributes(ubiS16 hDev, ubiS16 hVp, GLD_tdstViewportAttributes *p_stVpt)
{
    GLD_tdstViewportAttributes *p_stViewport;

    (void)hDev;
    GLD_g_bDeviceBusy = 1;
    GLD_fn_vWaitWhile(GLD_g_bWaitBeforeDraw);
    p_stViewport = GLD_fn_p_stGetViewport(hVp);
    p_stViewport->lPitch = -1;
    p_stViewport->p_cVirtualScreen = NULL;
    R3_MemMove(p_stVpt, p_stViewport, sizeof(GLD_tdstViewportAttributes));
    GLD_g_bDeviceBusy = 0;
    return 1;
}

/* 0x12d890 : copie des attributs du périphérique hDev (faux s'il n'existe pas ; le drapeau « occupé » reste
 * alors levé, comme dans l'original)
 * EN: copy of the attributes of device hDev (false if it does not exist; the "busy" flag then remains set, as in
 * the original) */
ACP_tdxBool GLD_bGetDeviceAttributes(ubiS16 hDev, GLD_tdstDeviceAttributes *p_stAttributes)
{
    GLD_tdstDevice *p_stDevice;

    GLD_g_bDeviceBusy = 1;
    GLD_fn_vWaitWhile(GLD_g_bWaitBeforeDraw);
    p_stDevice = GLD_g_a_p_stDevices[hDev];
    if (p_stDevice == NULL)
        return 0;
    R3_MemMove(p_stAttributes, &p_stDevice->stAttributes, sizeof(GLD_tdstDeviceAttributes));
    GLD_g_bDeviceBusy = 0;
    return 1;
}

/* 0x12e800 : copie du format de pixel prédéfini n° wIndex (malgré le nom, la table n'est pas modifiée)
 * EN: copy of predefined pixel format no. wIndex (despite the name, the table is not modified) */
void GLD_vSetDefinedPixelFormat(GLD_stPixelFormat *p_stFormat, ubiS16 wIndex)
{
    R3_MemMove(p_stFormat, &GLD_g_a_stDefinedPixelFormats[wIndex], sizeof(GLD_stPixelFormat));
}

/* ===================================================================================================== *
 * Vague 5 : création et destruction des fenêtres de rendu, fermeture sur erreur
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 5: creation and destruction of rendering viewports, shutdown on error
 * ===================================================================================================== */

#define GLD_C_ucFillPattern 0xcc                 /* octet de remplissage des blocs libérés ou invalides
                                                  * EN: fill byte of freed or invalid blocks */
#define GLD_C_ulDeviceAllocSize 192
#define GLD_C_ucModeAllocDefault 255
#define GLD_C_uwErmCaller 52                     /* appelant passé à Erm_fn_v_UpdateLastError (supposé)
                                                  * EN: caller passed to Erm_fn_v_UpdateLastError (assumed) */
#define GLD_C_uwErmNoMoreViewport 32             /* erreur : plus de fenêtre libre (supposé)
                                                  * EN: error: no more free viewport (assumed) */
#define GLD_C_iExitOnError (-4)

extern ubiU8 GLD_g_ucErmModuleId;

ubiU8 Mmg_fn_ucGiveChannelId(ubiU32 ulThreadId, ubiU8 ucParam);
void Mmg_fn_v_SetModeAlloc(ubiU8 ucModuleId, ubiU8 ucMode, ubiU8 ucChannel);
void *fn_p_vGenAlloc(ubiU32 ulSize, ubiU8 ucChannel);
void fn_vGenFree(void *p_vBlock, ubiU8 ucChannel);
void Erm_fn_v_UpdateLastError(ubiU16 uwModuleId, ubiU8 ucModuleId, ubiU32 ulChannel, ubiU16 uwErrorId,
                              ubiS32 lDebugLevel, ubiU8 ucOpenInfoWindow, ubiU8 ucStopForDebug, char *szMessage);

/* Mode d'allocation du module, canal du fil courant | EN: Module allocation mode, channel of the current thread */
static void GLD_fn_vSetModeAlloc(void)
{
    Mmg_fn_v_SetModeAlloc(GLD_g_ucErmModuleId, GLD_C_ucModeAllocDefault,
                          Mmg_fn_ucGiveChannelId(GetCurrentThreadId(), 0));
}

/* Libère un bloc dans le canal du fil courant (rempli de 0xcc auparavant par l'appelant)
 * EN: Frees a block in the channel of the current thread (filled with 0xcc beforehand by the caller) */
static void GLD_fn_vFree(void *p_vBlock)
{
    GLD_fn_vSetModeAlloc();
    fn_vGenFree(p_vBlock, Mmg_fn_ucGiveChannelId(GetCurrentThreadId(), 0));
}

/* 0x12cef0 : détruit la fenêtre hVp (périphérique hVp / 16, fenêtre hVp % 16 ; hDev est ignoré)
 * EN: destroys viewport hVp (device hVp / 16, viewport hVp % 16; hDev is ignored) */
ACP_tdxBool GLD_bDeleteViewport(ubiS16 hDev, ubiS16 hVp)
{
    GLD_tdstViewportAttributes **p_p_stSlot;
    GLD_tdstViewportAttributes *p_stViewport;

    (void)hDev;
    GLD_g_bDeviceBusy = 1;
    GLD_fn_vWaitWhile(GLD_g_bWaitBeforeDraw);
    p_p_stSlot = &GLD_g_a_p_stDevices[(ubiS16)(hVp / GLD_C_lMaxViewportsPerDevice)]
                      ->a_p_stViewports[(ubiS16)(hVp % GLD_C_lMaxViewportsPerDevice)];
    p_stViewport = *p_p_stSlot;
    memset(p_stViewport, GLD_C_ucFillPattern, GLD_C_ulViewportAllocSize);
    GLD_fn_vFree(p_stViewport);
    *p_p_stSlot = NULL;
    GLD_g_bDeviceBusy = 0;
    return 1;
}

/* 0x12e050 : fermeture sur erreur : détruit la fenêtre 0, vide les fenêtres du premier périphérique, le libère et
 * quitte le programme
 * EN: shutdown on error: destroys viewport 0, empties the viewports of the first device, frees it and quits the
 * program */
void GLD_vCloseErr(void)
{
    GLD_tdstDevice *p_stDevice;
    ubiS16 i;

    GLD_bDeleteViewport(0, 0);
    GLD_g_bDeviceBusy = 1;
    GLD_fn_vWaitWhile(GLD_g_bWaitBeforeDraw);
    p_stDevice = GLD_g_a_p_stDevices[0];
    for (i = 0; i < GLD_C_lMaxViewportsPerDevice; i++) {
        if (p_stDevice->a_p_stViewports[i] != NULL) {
            memset(p_stDevice->a_p_stViewports[i], GLD_C_ucFillPattern, GLD_C_ulViewportAllocSize);
            p_stDevice->a_p_stViewports[i] = NULL;
        }
    }
    memset(p_stDevice, GLD_C_ucFillPattern, GLD_C_ulDeviceAllocSize);
    GLD_fn_vFree(p_stDevice);
    GLD_g_a_p_stDevices[0] = NULL;
    exit(GLD_C_iExitOnError);
}

/* 0x12d660 : crée une fenêtre dans le premier emplacement libre du périphérique hDev, d'après p_stVpt (qui reçoit en
 * retour les tailles en pixels) ; *p_hVp = hDev × 16 + emplacement, ou -1 (p_stVpt alors rempli de 0xcc)
 * EN: creates a viewport in the first free slot of device hDev, from p_stVpt (which receives the sizes in pixels
 * in return); *p_hVp = hDev × 16 + slot, or -1 (p_stVpt then filled with 0xcc) */
ACP_tdxBool GLD_bCreateViewport(ubiS16 hDev, GLD_tdstViewportAttributes *p_stVpt, ubiS16 *p_hVp)
{
    GLD_tdstDevice *p_stDevice = GLD_g_a_p_stDevices[hDev];
    GLD_tdstViewportAttributes *p_stViewport;
    ubiS16 i;

    for (i = 0; i < GLD_C_lMaxViewportsPerDevice && p_stDevice->a_p_stViewports[i] != NULL; i++)
        ;
    if (i == GLD_C_lMaxViewportsPerDevice) {
        *p_hVp = -1;
        memset(p_stVpt, GLD_C_ucFillPattern, sizeof(GLD_tdstViewportAttributes));
        Erm_fn_v_UpdateLastError(GLD_C_uwErmCaller, GLD_g_ucErmModuleId, 0, GLD_C_uwErmNoMoreViewport, -1, 255, 255,
                                 "V5.9.0 - August 11th 1997");
        return 0;
    }
    GLD_fn_vSetModeAlloc();
    p_stViewport = (GLD_tdstViewportAttributes *)fn_p_vGenAlloc(GLD_C_ulViewportAllocSize,
                                                                 Mmg_fn_ucGiveChannelId(GetCurrentThreadId(), 0));
    if (p_stViewport == NULL) {
        *p_hVp = -1;
        memset(p_stVpt, GLD_C_ucFillPattern, sizeof(GLD_tdstViewportAttributes));
        return 0;
    }
    memset(p_stViewport, 0, GLD_C_ulViewportAllocSize);
    R3_MemMove(p_stViewport, p_stVpt, sizeof(GLD_tdstViewportAttributes));
    fn_vUpdateViewportSizesInPixels(p_stDevice, p_stViewport);
    p_stViewport->ulUnknown00 = p_stViewport->ulHeight;
    p_stViewport->ulUnknown04 = p_stViewport->ulWidth;
    p_stViewport->p_vSpecificToXD = NULL;
    p_stViewport->p_cVirtualScreen = NULL;
    p_stViewport->lPitch = -1;
    ((ubiU32 *)p_stViewport)[sizeof(GLD_tdstViewportAttributes) / 4] = 0;   /* mot qui suit les attributs
                                                                             * EN: word following the attributes */
    R3_MemMove(p_stVpt, p_stViewport, sizeof(GLD_tdstViewportAttributes));
    GLD_g_a_p_stDevices[hDev]->a_p_stViewports[i] = p_stViewport;
    *p_hVp = (ubiS16)(i + hDev * GLD_C_lMaxViewportsPerDevice);
    return 1;
}

/* ==== Lot affsys =====================================================================================
 * EN: ==== affsys batch ================================================================================== */

extern ubiS32 GLD_g_bFirstCreate;
extern ubiU8 GLD_g_ucErmModuleId;

void GLD_vCloseErr(void);
void Erm_fn_vSetCallBackForExit(void (*p_fnCallBack)(void));
ubiU8 Erm_fn_ucInitErrMsg(void);
void Mmg_fn_v_InitMmg(ubiU8 ucModuleId, ubiU8 ucNbBlocks, ubiU32 ulUnused);
void Mmg_fn_v_SetModeAlloc(ubiU8 ucModuleId, ubiU8 ucBlockId, ubiU8 ucChannel);
ubiU8 Mmg_fn_ucGiveChannelId(ubiU32 ulThreadId, ubiU8 ucUnknown);
void *fn_p_vGenAlloc(ubiU32 ulSize, ubiU8 ucChannel);
ubiS16 TMR_fn_wInitLibrary(void);

#define GLD_C_ucMmgNbBlocks 4
#define GLD_C_ulMmgModuleSize 100000
#define GLD_C_wTimerLibraryError 32767
#define GLD_C_uwErrTimerLibrary 54
#define GLD_C_xDefaultPixelRatio 0.0003125f      /* 1 / 3200 */

/* 0x12d960 : crée un périphérique d'affichage (premier appel : gestionnaires d'erreurs et de mémoire, liste des
 * périphériques, minuteurs et synchronisation) avec les attributs donnés, complétés (taille demandée, rapports des
 * pixels), et rend son numéro dans *p_hDevice. S'il n'y a plus de place, le numéro est -1 et le périphérique est
 * rangé avant la liste (sic : GLD_g_a_p_stDevices[-1])
 * EN: creates a display device (first call: error and memory managers, device list, timers and synchronization)
 * with the given attributes, completed (requested size, pixel ratios), and returns its number in
 * *p_hDevice. If there is no more room, the number is -1 and the device is stored before the list (sic:
 * GLD_g_a_p_stDevices[-1]) */
ACP_tdxBool GLD_bCreateDevice(GLD_tdstDeviceAttributes *p_stAttributes, ubiS16 *p_hDevice)
{
    GLD_tdstDevice *p_stDevice;
    ubiS16 i;

    if (p_stAttributes->ulUnknown2c == 0)
        p_stAttributes->ulUnknown2c = p_stAttributes->ulUnknown28;
    if (p_stAttributes->ulUnknown28 == 0)
        p_stAttributes->ulUnknown28 = p_stAttributes->ulUnknown2c;
    if (GLD_g_bFirstCreate != 0) {
        Erm_fn_vSetCallBackForExit(GLD_vCloseErr);
        if (GLD_g_ucErmModuleId == 255)
            GLD_g_ucErmModuleId = Erm_fn_ucInitErrMsg();
        Mmg_fn_v_InitMmg(GLD_g_ucErmModuleId, GLD_C_ucMmgNbBlocks, GLD_C_ulMmgModuleSize);
        Mmg_fn_v_SetModeAlloc(GLD_g_ucErmModuleId, 255, 0);
        memset(GLD_g_a_p_stDevices, 0, sizeof(GLD_g_a_p_stDevices));
        if (TMR_fn_wInitLibrary() == GLD_C_wTimerLibraryError) {
            Erm_fn_v_UpdateLastError(GLD_C_uwErmCaller, GLD_g_ucErmModuleId, 0, GLD_C_uwErrTimerLibrary, -1, 255,
                                     255, "V5.9.0 - August 11th 1997");
            return 0;
        }
        GLD_fn_vInitSmoothSynchro();      /* en ligne dans l'original | EN: inline in the original */
        GLD_g_bFirstCreate = 0;
    }
    if (p_stAttributes->bExclusive != 0) {
        for (i = 0; i < GLD_C_lMaxDevices; i++) {
            if (GLD_g_a_p_stDevices[i] != NULL && GLD_g_a_p_stDevices[i]->stAttributes.bExclusive != 0) {
                p_stAttributes->bExclusive = 0;
                break;
            }
        }
    }
    Mmg_fn_v_SetModeAlloc(GLD_g_ucErmModuleId, 255, Mmg_fn_ucGiveChannelId(GetCurrentThreadId(), 0));
    p_stDevice = (GLD_tdstDevice *)fn_p_vGenAlloc(sizeof(GLD_tdstDevice),
                                                  Mmg_fn_ucGiveChannelId(GetCurrentThreadId(), 0));
    memset(p_stDevice, 0, sizeof(GLD_tdstDevice));
    p_stAttributes->ulHeight = p_stAttributes->ulRequestedHeight;
    p_stAttributes->ulWidth = p_stAttributes->ulRequestedWidth;
    for (i = 0; i < GLD_C_lMaxDevices; i++) {
        if (GLD_g_a_p_stDevices[i] == NULL)
            break;
    }
    *p_hDevice = i < GLD_C_lMaxDevices ? i : -1;
    GLD_g_a_p_stDevices[*p_hDevice] = p_stDevice;
    p_stAttributes->xPixelRatioX = GLD_C_xDefaultPixelRatio;
    p_stAttributes->xPixelRatioY = GLD_C_xDefaultPixelRatio;
    p_stAttributes->ulUnknown10 = 0;
    p_stAttributes->lUnknown14 = -1;
    R3_MemMove(p_stDevice, p_stAttributes, sizeof(GLD_tdstDeviceAttributes));
    p_stDevice->bWritingToViewport = 0;
    p_stDevice->ulUnknownBc = 0;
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
GLD_tdstDevice *GLD_g_a_p_stDevices[GLD_C_lMaxDevices];   /* données+0x1e0b78 */
GLD_stPixelFormat GLD_g_a_stDefinedPixelFormats[4] = {{0}, {1, 0, {0}, 16, 0xffffu, 2, {5, 0, 0x1fu}, {5, 5, 0x3e0u}, {5, 10, 0x7c00u}}, {2, 0x1u, {0}, 16, 0xffffu, 2, {5, 0, 0x1fu}, {5, 5, 0x3e0u}, {5, 10, 0x7c00u}, {1, 15, 0x8000u}}, {3, 0, {0}, 16, 0xffffu, 2, {5, 10, 0x7c00u}, {5, 5, 0x3e0u}, {5, 0, 0x1fu}}};   /* données+0x10390 */
ubiS32 GLD_g_bDeviceBusy;   /* données+0x1e0b6c */
ubiS32 GLD_g_bFirstCreate = 1;   /* données+0x44b8 */
ubiS32 GLD_g_bWaitBeforeDraw;   /* données+0x1e0b70 */
ubiS32 GLD_g_lNbFlips;   /* données+0x1e0bb8 */
ubiS32 GLD_g_lSmoothSynchroCount1;   /* données+0x44c0 */
ubiS32 GLD_g_lSmoothSynchroCount2;   /* données+0x44c4 */
ubiU32 GLD_g_ulBackgroundColor;   /* données+0x44cc */
ubiU16 GLD_g_uwSmoothSynchroTimer = 0xbeefu;   /* données+0x44bc */
MTH_tdxReal GLD_g_xMillisecondsPerTick;   /* données+0x44c8 */
#endif /* R3_NATIVE */
