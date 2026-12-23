/*
 * menu2d_anim.c — menu 2D : animations mesurées au chronomètre (entrée et sortie des pages, pulsation du texte et
 * des sprites sélectionnés) et page récapitulative (code de fin de partie).
 * EN: menu2d_anim.c — 2D menu: animations measured with the timer (page entry and exit, pulsing of the selected
 * text and sprites) and summary page (end of game code).
 */
#include "ai_engine.h"
#include "../gld/gld.h"
#include "../platform/r3_port.h"

/* Types de page (tdstMenuPage.lPageType) | EN: Page types (tdstMenuPage.lPageType) */
#define C_lMenuPageType0 0
#define C_lMenuPageType2 2                    /* album (supposé) | EN: album (assumed) */
#define C_lMenuPageControls 6
#define C_lMenuPageAudio 8
#define C_lMenuPageType10 10                  /* garde la ligne sélectionnée à l'entrée (supposé)
                                               * EN: keeps the selected line on entry (assumed) */

/* États de M2D_g_lPageAnimState | EN: States of M2D_g_lPageAnimState */
#define C_lPageAnimNone 0
#define C_lPageAnimBegin 3
#define C_lPageAnimType2Ready 4
#define C_lPageAnimState7 7                   /* (rôle inconnu) | EN: (role unknown) */
#define C_lPageAnimState8 8                   /* (rôle inconnu) | EN: (role unknown) */

#define C_xMenuSpeed 4.0f                     /* vitesse des positions animées des pages
                                               * EN: speed of the animated positions of the pages */
#define C_dPageTimeFactor 40.0                /* unités de temps par seconde (entrée et sortie des pages)
                                               * EN: time units per second (page entry and exit) */
#define C_dTextTimeFactor 100.0               /* unités de temps par seconde (texte sélectionné)
                                               * EN: time units per second (selected text) */
#define C_dMicroseconds 1000000.0
#define C_lTextSizeMax 290
#define C_lTextSizeMin 210
#define C_xTextSizeSpeed 5.0f
#define C_xSpriteScaleStep 0.02f
#define C_xSpriteScaleMin 0.7f
#define C_xSpriteScaleMax 1.0f

extern ubiS32 M2D_g_lCurrentPage;
extern ubiU32 M2D_g_ulCurrentGrad;
extern ubiS32 M2D_g_bPageFromRight;
extern ubiS32 M2D_g_lNextPage;
extern ubiS32 M2D_g_lPageAnimState;
extern ubiS32 M2D_g_lAlbumAnimStep;
extern MTH_tdxReal M2D_g_a3_xAlbumAnim[3];
extern MTH_tdxReal M2D_g_xBackgroundScrollU;
extern MTH_tdxReal M2D_g_xBackgroundScrollV;
extern MTH_tdxReal M2D_g_xTitlePos;
extern MTH_tdxReal M2D_g_xPageTargetPos;
extern MTH_tdxReal M2D_g_xPagePos;
extern MTH_tdxReal M2D_g_xFramePos;
extern _stTimerCount M2D_g_stBeginPageLastCount;
extern _stTimerCount M2D_g_stEndPageLastCount;
extern _stTimerCount M2D_g_stTextSizeLastCount;
extern ubiS16 M2D_g_wBeginPageTimer;
extern ubiS16 M2D_g_wEndPageTimer;
extern ubiS16 M2D_g_wTextSizeTimer;
extern ubiS32 M2D_g_bSelectedTextPulse;
extern ubiS32 M2D_g_bSelectedTextGrowing;
extern ubiS32 M2D_g_lSelectedTextSize;
extern ubiS32 M2D_g_bSpriteScaleGrowing;
extern MTH_tdxReal M2D_g_xSpriteScale;
extern ubiU32 M2D_g_a4_ulEndCodeInfo[4];
extern char M2D_g_szEndCode[];
extern ubiS32 M2D_g_a_lTextHandles[];
extern GLD_tdstViewportAttributes *TXT_g_p_stCurrentViewport;

struct GLI_tdstMaterial_;
void GLI_vDraw2DSpriteWithPercentAndUVs(GLD_tdstViewportAttributes *p_stVpt, float xX1, float xY1, float xX2,
                                        float xY2, float xU1, float xU2, float xV1, float xV2,
                                        struct GLI_tdstMaterial_ *p_stMaterial);
void TXT_vAfficheSimpleWithShadow(GLD_tdstViewportAttributes *p_stVpt, char *p_szText, MTH_tdxReal xX,
                                  MTH_tdxReal xY, MTH_tdxReal xSize, ubiU32 ulColor);
char *FON_fn_szGetTextPointerForHandle(ubiS32 hText);

/* Temps écoulé depuis la lecture précédente du chronomètre *p_wTimer, en unités de dFactor par seconde, borné à
 * 1 ; le chronomètre est créé au premier appel (temps nul)
 * EN: Time elapsed since the previous reading of timer *p_wTimer, in units of dFactor per second, capped at
 * 1; the timer is created on the first call (zero time) */
static MTH_tdxReal fn_xMenuElapsedTime(ubiS16 *p_wTimer, _stTimerCount *p_stLast, double dFactor)
{
    _stTimerCount stCount;
    double dElapsed;

    if (*p_wTimer == 0) {
        *p_wTimer = TMR_fn_wCreateTimer(1);
        TMR_fn_wResetTimer(*p_wTimer);
        TMR_fn_wStartTimer(*p_wTimer);
        return 0.0f;
    }
    stCount.ulHighPart = 0;
    stCount.ulLowPart = 0;
    TMR_fn_wReadTimer(*p_wTimer, &stCount);
    dElapsed = dFactor * (double)(stCount.ulLowPart - p_stLast->ulLowPart) / C_dMicroseconds;
    *p_stLast = stCount;
    return (MTH_tdxReal)(1.0 < dElapsed ? 1.0 : dElapsed);
}

/* 0x1cbfe0 — animation d'entrée d'une page : titre, lignes et cadre glissent vers leur place ; une fois arrivés,
 * l'animation s'arrête (état particulier pour une page de type 2) ; le fond défile
 * EN: entry animation of a page: title, lines and frame slide into place; once they have arrived,
 * the animation stops (special state for a page of type 2); the background scrolls */
void fn_vAnimeBeginPage(void)
{
    MTH_tdxReal xDt = fn_xMenuElapsedTime(&M2D_g_wBeginPageTimer, &M2D_g_stBeginPageLastCount, C_dPageTimeFactor);
    MTH_tdxReal xTarget;
    MTH_tdxReal xU, xV;
    ubiS32 bFromRight;

    if (M2D_g_xTitlePos < 12.0f)
        M2D_g_xTitlePos = R3_FMA(C_xMenuSpeed, xDt, M2D_g_xTitlePos);
    bFromRight = M2D_g_bPageFromRight;
    xTarget = M2D_g_xPageTargetPos;
    if (bFromRight != 0) {
        if (M2D_g_xPagePos < xTarget)
            M2D_g_xPagePos = R3_FMA(C_xMenuSpeed, xDt, M2D_g_xPagePos);
        if (M2D_g_xPagePos > xTarget)
            M2D_g_xPagePos = xTarget;
    } else {
        if (M2D_g_xPagePos > xTarget)
            M2D_g_xPagePos = -R3_FMS(C_xMenuSpeed, xDt, M2D_g_xPagePos);
        if (M2D_g_xPagePos < xTarget)
            M2D_g_xPagePos = xTarget;
    }
    if (M2D_g_xFramePos > 80.0f)
        M2D_g_xFramePos = -R3_FMS(C_xMenuSpeed, xDt, M2D_g_xFramePos);

    if (!(M2D_g_xTitlePos < 12.0f) &&
        (bFromRight != 0 ? !(M2D_g_xPagePos < xTarget) : !(M2D_g_xPagePos > xTarget)) &&
        !(M2D_g_xFramePos > 80.0f)) {
        /* arrivée | EN: arrival */
        M2D_g_xPagePos = xTarget;
        if (M2D_g_a_stPages[M2D_g_lCurrentPage].lPageType == C_lMenuPageType2) {
            M2D_g_lPageAnimState = C_lPageAnimType2Ready;
            M2D_g_lAlbumAnimStep = 0;
            M2D_g_a3_xAlbumAnim[0] = 50.0f;
            M2D_g_a3_xAlbumAnim[1] = 50.0f;
            M2D_g_a3_xAlbumAnim[2] = 6.0f;
        } else {
            M2D_g_lPageAnimState = C_lPageAnimNone;
        }
    }
    xU = R3_FMA(0.3f, xDt, M2D_g_xBackgroundScrollU);
    xV = -R3_FMS(0.4f, xDt, M2D_g_xBackgroundScrollV);
    M2D_g_xBackgroundScrollU = xU;
    M2D_g_xBackgroundScrollV = xV;
}

/* 0x1cbd40 — animation de sortie d'une page : titre, lignes et cadre s'en vont ; une fois sortis, la page suivante
 * (M2D_g_lNextPage) commence son entrée ; le fond défile à l'envers
 * EN: exit animation of a page: title, lines and frame move away; once out, the next page
 * (M2D_g_lNextPage) starts its entry; the background scrolls backward */
void fn_vAnimeEndPage(void)
{
    MTH_tdxReal xDt = fn_xMenuElapsedTime(&M2D_g_wEndPageTimer, &M2D_g_stEndPageLastCount, C_dPageTimeFactor);
    MTH_tdxReal xU, xV;
    ubiS32 bFromRight;

    if (!(M2D_g_xTitlePos < -20.0f))
        M2D_g_xTitlePos = -R3_FMS(C_xMenuSpeed, xDt, M2D_g_xTitlePos);
    bFromRight = M2D_g_bPageFromRight;
    if (bFromRight != 0) {
        if (!(M2D_g_xPagePos > 75.0f))
            M2D_g_xPagePos = R3_FMA(C_xMenuSpeed, xDt, M2D_g_xPagePos);
    } else {
        if (!(M2D_g_xPagePos < 0.0f))
            M2D_g_xPagePos = -R3_FMS(C_xMenuSpeed, xDt, M2D_g_xPagePos);
    }
    if (!(M2D_g_xFramePos > 95.0f))
        M2D_g_xFramePos = R3_FMA(C_xMenuSpeed, xDt, M2D_g_xFramePos);

    if (M2D_g_xTitlePos < -20.0f && (M2D_g_xPagePos > 75.0f || M2D_g_xPagePos < 0.0f)) {
        /* sortie finie : entrée de la page suivante | EN: exit finished: entry of the next page */
        ubiS32 lPage = M2D_g_lNextPage;

        if (M2D_g_a_stPages[lPage].lPageType != C_lMenuPageType10)
            M2D_g_ulCurrentGrad = 0;
        M2D_g_lPageAnimState = C_lPageAnimBegin;
        M2D_g_lCurrentPage = lPage;
        M2D_g_xTitlePos = -20.0f;
        M2D_g_xPagePos = bFromRight != 0 ? 0.0f : 75.0f;
        switch (M2D_g_a_stPages[lPage].lPageType) {
        case C_lMenuPageType0:
            M2D_g_xPageTargetPos = 18.0f;
            break;
        case C_lMenuPageControls:
        case C_lMenuPageAudio:
            M2D_g_xPageTargetPos = 27.0f;
            break;
        default:
            M2D_g_xPageTargetPos = 39.0f;
            break;
        }
    }
    xU = M2D_g_xBackgroundScrollU - 0.3f;
    xV = M2D_g_xBackgroundScrollV + 0.4f;
    M2D_g_xBackgroundScrollU = xU;
    M2D_g_xBackgroundScrollV = xV;
}

/* 0x1cc400 — pulsation de la taille du texte sélectionné (entre 210 et 290), sauf pendant les états 7 et 8
 * EN: pulsing of the size of the selected text (between 210 and 290), except during states 7 and 8 */
void fn_vUpdateSelectedTextSize(void)
{
    MTH_tdxReal xDt = fn_xMenuElapsedTime(&M2D_g_wTextSizeTimer, &M2D_g_stTextSizeLastCount, C_dTextTimeFactor);

    if (M2D_g_bSelectedTextPulse == 0 || M2D_g_lPageAnimState == C_lPageAnimState7 ||
        M2D_g_lPageAnimState == C_lPageAnimState8)
        return;
    if (M2D_g_bSelectedTextGrowing != 0) {
        M2D_g_lSelectedTextSize =
            R3_FloatToS32(R3_FMA(C_xTextSizeSpeed, xDt, (MTH_tdxReal)M2D_g_lSelectedTextSize));
        if (M2D_g_lSelectedTextSize > C_lTextSizeMax)
            M2D_g_bSelectedTextGrowing = 0;
    } else {
        M2D_g_lSelectedTextSize =
            R3_FloatToS32(-R3_FMS(C_xTextSizeSpeed, xDt, (MTH_tdxReal)M2D_g_lSelectedTextSize));
        if (M2D_g_lSelectedTextSize < C_lTextSizeMin)
            M2D_g_bSelectedTextGrowing = 1;
    }
}

/* 0x1cc270 — sprite sélectionné : dessiné à l'échelle M2D_g_xSpriteScale autour de son centre ; l'échelle pulse
 * entre 0,7 et 1
 * EN: selected sprite: drawn at scale M2D_g_xSpriteScale around its center; the scale pulses
 * between 0.7 and 1 */
void fn_vDraw2DSelectedSpriteWithPercentAndUVs(GLD_tdstViewportAttributes *p_stVpt, MTH_tdxReal xX1,
                                               MTH_tdxReal xY1, MTH_tdxReal xX2, MTH_tdxReal xY2,
                                               MTH_tdxReal xU1, MTH_tdxReal xU2, MTH_tdxReal xV1,
                                               MTH_tdxReal xV2, struct GLI_tdstMaterial_ *p_stMaterial)
{
    MTH_tdxReal xWidth = xX2 - xX1;
    MTH_tdxReal xHeight = xY2 - xY1;
    MTH_tdxReal xScaledWidth = xWidth * M2D_g_xSpriteScale;
    MTH_tdxReal xScaledHeight = xHeight * M2D_g_xSpriteScale;
    MTH_tdxReal xNewX1 = R3_FMA(xWidth - xScaledWidth, 0.5f, xX1);
    MTH_tdxReal xNewY1 = R3_FMA(xHeight - xScaledHeight, 0.5f, xY1);
    MTH_tdxReal xScale;

    GLI_vDraw2DSpriteWithPercentAndUVs(p_stVpt, xNewX1, xNewY1, xNewX1 + xScaledWidth, xNewY1 + xScaledHeight, xU1,
                                       xU2, xV1, xV2, p_stMaterial);
    if (M2D_g_bSpriteScaleGrowing != 0) {
        xScale = M2D_g_xSpriteScale + C_xSpriteScaleStep;
        M2D_g_xSpriteScale = xScale;
        if (!(xScale < C_xSpriteScaleMax))
            M2D_g_bSpriteScaleGrowing = 0;
    } else {
        xScale = M2D_g_xSpriteScale - C_xSpriteScaleStep;
        M2D_g_xSpriteScale = xScale;
        if (!(xScale > C_xSpriteScaleMin))
            M2D_g_bSpriteScaleGrowing = 1;
    }
}

#define C_lTextRecapBefore 102                /* M2D_g_a_lTextHandles : textes autour du code (supposés)
                                               * EN: M2D_g_a_lTextHandles: texts around the code (assumed) */
#define C_lTextRecapAfter 103
#define C_ulRecapColor 0xfff5e9cfu
#define C_lRecapTextSize 2080

/* 0x1c6820 — page récapitulative : code de fin de partie (« - » remplacés par « | ») entre deux textes
 * EN: summary page: end of game code ("-" replaced by "|") between two texts */
void fn_vDrawRecapPage(void)
{
    char szText[C_lRecapTextSize];
    ubiU32 ulNbCages = fn_ulR3GetEnvNbCage(0);
    ubiU32 ulScore = fn_ulR3GetEnvScore(0);
    char *szAfter, *szBefore;
    ubiU32 ulI;

    fn_vEncodeKey((ubiU8 *)M2D_g_szEndCode, ulScore, ulNbCages, M2D_g_a4_ulEndCodeInfo[3]);
    for (ulI = 0; ulI < strlen(M2D_g_szEndCode); ulI++)
        if (M2D_g_szEndCode[ulI] == '-')
            M2D_g_szEndCode[ulI] = '|';
    szAfter = FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[C_lTextRecapAfter]);
    szBefore = FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[C_lTextRecapBefore]);
    sprintf(szText, "\\jc%s\\l\\l%s\\l\\l%s", szBefore, M2D_g_szEndCode, szAfter);
    TXT_vAfficheSimpleWithShadow(TXT_g_p_stCurrentViewport, szText, 500.0f, 120.0f, 0.0f, C_ulRecapColor);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH_tdxReal M2D_g_a3_xAlbumAnim[3] = {0x1.9000000000000p+5f, 0x1.9000000000000p+5f, 0x1.8000000000000p+2f};   /* données+0x1269c */
ubiU32 M2D_g_a4_ulEndCodeInfo[4];   /* données+0x257050 */
ubiS32 M2D_g_bSelectedTextGrowing = 1;   /* données+0x125f0 */
ubiS32 M2D_g_bSelectedTextPulse = 1;   /* données+0x125f4 */
ubiS32 M2D_g_bSpriteScaleGrowing;   /* données+0x2708a0 */
ubiS32 M2D_g_lAlbumAnimStep;   /* données+0x26f980 */
ubiS32 M2D_g_lSelectedTextSize = 250;   /* données+0x125ec */
_stTimerCount M2D_g_stBeginPageLastCount;   /* données+0x270890 */
_stTimerCount M2D_g_stEndPageLastCount;   /* données+0x270888 */
_stTimerCount M2D_g_stTextSizeLastCount;   /* données+0x2708a8 */
char M2D_g_szEndCode[20];   /* données+0x26fdd0 */
ubiS16 M2D_g_wBeginPageTimer;   /* données+0x4590 */
ubiS16 M2D_g_wEndPageTimer;   /* données+0x458e */
ubiS16 M2D_g_wTextSizeTimer;   /* données+0x4592 */
MTH_tdxReal M2D_g_xBackgroundScrollU;   /* données+0x27089c */
MTH_tdxReal M2D_g_xBackgroundScrollV;   /* données+0x270898 */
MTH_tdxReal M2D_g_xFramePos = 0x1.7c00000000000p+6f;   /* données+0x12608 */
MTH_tdxReal M2D_g_xPagePos = 0x1.2c00000000000p+6f;   /* données+0x12604 */
MTH_tdxReal M2D_g_xTitlePos = -0x1.4000000000000p+4f;   /* données+0x125fc */
#endif /* R3_NATIVE */
