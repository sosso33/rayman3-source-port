/*
 * txt_v12.c — module TXT, vague 12 (lot menus_barres) : affichage direct d'un texte dans une couleur, avec le
 * contournement du portage Mac (réglage « TextWorkaround » : police déjà teintée, texture choisie par couleur).
 * Globales : src/txt/globals.tsv.
 *
 * EN: txt_v12.c — TXT module, wave 12 (batch menus_barres): direct display of a text in a color, with the Mac
 * port's workaround ("TextWorkaround" setting: font already tinted, texture chosen by color).
 * Globals: src/txt/globals.tsv.
 */
#include "txt.h"
#include "../tex/tex.h"
#include "../platform/r3_port.h"
#include "../main/cstring_v11.h"

extern GLI_tdstTexture *TXT_g_p_stCurrentTexture;
extern ubiU32 TXT_g_ulDefaultColor;
extern ubiU8 TXT_g_ucDrawState;
extern ubiS32 TXT_g_bMeasureOnly;
extern ubiU8 TXT_g_bTextWorkaroundRead;
extern ubiU8 TXT_g_bTextWorkaround;

/* Texture de pilote de la police déjà teintée dans la couleur 0x00RRGGBB (portage Mac ; NULL si aucune)
 * EN: Driver texture of the font already tinted in color 0x00RRGGBB (Mac port; NULL if none) */
void *GetDXTextureForFontColour(ubiU32 ulColor);   /* src/txt/txt_v14.c */

#define TXT_C_ucOpaque 255
#define TXT_C_ulNoTint 0xFFFFFFFFu      /* couleur par défaut « sans teinte » (police déjà teintée)
                                         * EN: "untinted" default color (font already tinted) */

/* 0x169bd0 — texte dans la couleur ulColor (couleur par défaut le temps du dessin) ; avec le réglage
 * « TextWorkaround » du portage (lu une fois), la texture de la police est remplacée par celle de cette couleur
 * et le texte dessiné sans teinte. Couleur par défaut et texture de la police rétablies ensuite.
 * EN: text in color ulColor (default color for the time of the drawing); with the port's "TextWorkaround"
 * setting (read once), the font texture is replaced by that of this color and the text drawn without tint.
 * Default color and font texture restored afterwards. */
void TXT_vAfficheSimpleWithColor(GLD_tdstViewportAttributes *p_stVpt, char *p_szText, MTH_tdxReal xX,
                                 MTH_tdxReal xY, MTH_tdxReal xSize, ubiU32 ulColor)
{
    _JFFTXT stString;
    void *p_vSavedTexture;
    void *p_vTintedTexture;
    ubiU32 ulSavedColor;
    R3_CString stName;

    ulSavedColor = TXT_g_ulDefaultColor;
    p_vSavedTexture = TXT_g_p_stCurrentTexture->p_stSpecParam;
    if (TXT_g_bTextWorkaroundRead == 0) {
        MAIN_fn_vConstructCString(&stName, "TextWorkaround");
        TXT_g_bTextWorkaround = R3_GetGameFlag(&stName) != 0;
        MAIN_fn_vDestroyCString(&stName);
        TXT_g_bTextWorkaroundRead = 1;
    }
    if (TXT_g_bTextWorkaround != 0) {
        p_vTintedTexture = GetDXTextureForFontColour(ulColor);
        TXT_g_ulDefaultColor = TXT_C_ulNoTint;
        if (p_vTintedTexture != NULL)
            TXT_g_p_stCurrentTexture->p_stSpecParam = p_vTintedTexture;
    } else {
        TXT_g_ulDefaultColor = ulColor;
    }
    if (p_szText != NULL) {
        /* champs que l'original laisse indéfinis : mis à 0 (comme TXT_vAfficheSimple)
         * EN: fields the original leaves undefined: set to 0 (like TXT_vAfficheSimple) */
        stString.ucUnknown19 = 0;
        stString.ulFrameValue = 0;
        stString.ucViewport = 0;
        stString.bDrawDuringPauseGame = 0;
        stString.bDrawDuringPauseInventory = 0;
        stString.p_szText = p_szText;
        stString.ucTransparence = TXT_C_ucOpaque;
        stString.xX = xX;
        stString.xY = xY;
        stString.xSize = xSize;
        stString.ulColor = TXT_g_ulDefaultColor;
        stString.ucMode = 0;
        TXT_g_ucDrawState = 0;
        TXT_g_bMeasureOnly = 0;
        TXT_vDrawString(p_stVpt, &stString);
    }
    TXT_g_ulDefaultColor = ulSavedColor;
    TXT_g_p_stCurrentTexture->p_stSpecParam = p_vSavedTexture;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 TXT_g_bTextWorkaround;   /* données+0x44f9 */
ubiU8 TXT_g_bTextWorkaroundRead;   /* données+0x44f8 */
#endif /* R3_NATIVE */
