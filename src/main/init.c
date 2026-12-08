/*
 * init.c — initialisations du moteur (EngMain) : textes localisés des messages système.
 * Globales : src/main/globals.tsv.
 */
#include "main.h"

#define C_lTextLocalizationBase 130           /* M2D_g_a_lTextHandles : premier texte localisé (supposé) */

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
 * à 7 sont vidés */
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
