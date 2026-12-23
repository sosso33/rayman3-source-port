/*
 * init.c — initialisations du moteur (EngMain) : textes localisés des messages système.
 * Globales : src/main/globals.tsv.
 * EN: init.c — engine initializations (EngMain): localized texts of the system messages.
 * Globals: src/main/globals.tsv.
 */
#include "main.h"

#define C_lTextLocalizationBase 130           /* M2D_g_a_lTextHandles : premier texte localisé (supposé)
                                               * EN: M2D_g_a_lTextHandles: first localized text (assumed) */

extern ubiS32 M2D_g_a_lTextHandles[];
extern char GAM_g_szLocalizedText1[];
extern char Erm_g_szMessageBoxLine2[];
extern char Erm_g_szMessageBoxLine3[];
extern char GAM_g_szLocalizedText4[];
extern char GAM_g_szLocalizedText5[];
extern char GAM_g_szLocalizedText6[];
extern char GAM_g_szLocalizedText7[];

char *FON_fn_szGetTextPointerForHandle(ubiS32 hText);

/* 0x15e690 — copie les textes localisés des messages système, si le texte témoin vaut « AA » ; sinon les textes 4
 * à 7 sont vidés
 * EN: copies the localized texts of the system messages, if the marker text is "AA"; otherwise texts 4
 * to 7 are emptied */
void fn_vInitTextForLocalization(void)
{
    ubiS32 hText = M2D_g_a_lTextHandles[C_lTextLocalizationBase] + 1;

    if (strcmp(FON_fn_szGetTextPointerForHandle(hText), "AA") == 0) {
        strcpy(GAM_g_szLocalizedText1, FON_fn_szGetTextPointerForHandle(hText + 1));
        strcpy(Erm_g_szMessageBoxLine2, FON_fn_szGetTextPointerForHandle(hText + 2));
        strcpy(Erm_g_szMessageBoxLine3, FON_fn_szGetTextPointerForHandle(hText + 3));
        strcpy(GAM_g_szLocalizedText4, FON_fn_szGetTextPointerForHandle(hText + 4));
        strcpy(GAM_g_szLocalizedText5, FON_fn_szGetTextPointerForHandle(hText + 5));
        strcpy(GAM_g_szLocalizedText6, FON_fn_szGetTextPointerForHandle(hText + 6));
        strcpy(GAM_g_szLocalizedText7, FON_fn_szGetTextPointerForHandle(hText + 7));
    } else {
        strcpy(GAM_g_szLocalizedText4, "");
        strcpy(GAM_g_szLocalizedText5, "");
        strcpy(GAM_g_szLocalizedText6, "");
        strcpy(GAM_g_szLocalizedText7, "");
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
char GAM_g_szLocalizedText1[256];   /* données+0x20a8b8 */
char GAM_g_szLocalizedText4[200];   /* données+0x1ef8c8 */
char GAM_g_szLocalizedText5[200];   /* données+0x1ef800 */
char GAM_g_szLocalizedText6[200];   /* données+0x1ef738 */
char GAM_g_szLocalizedText7[200];   /* données+0x1ef670 */
#endif /* R3_NATIVE */
