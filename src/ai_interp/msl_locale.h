/*
 * msl_locale.h — paramètres régionaux de la bibliothèque C de CodeWarrior (MSL), tels que le code compilé les lit
 * quand toupper/tolower sont développés en ligne. Globale : src/ai_interp/globals.tsv.
 * EN: msl_locale.h — locale settings of the CodeWarrior C library (MSL), as the compiled code reads them when
 * toupper/tolower are expanded inline. Global: src/ai_interp/globals.tsv.
 */
#ifndef R3_MSL_LOCALE_H
#define R3_MSL_LOCALE_H

#include "../platform/r3_base.h"

/* ---- Paramètres régionaux de la MSL (_current_locale, donnée importée de la bibliothèque C) ----
 * CodeWarrior développe toupper/tolower en ligne : lecture de la table de casse des paramètres régionaux
 * courants pour un caractère de 0 à 255, caractère inchangé sinon.
 * EN: ---- Locale settings of the MSL (_current_locale, data imported from the C library) ----
 * CodeWarrior expands toupper/tolower inline: read of the case table of the current locale settings for a
 * character from 0 to 255, character unchanged otherwise. */
typedef struct MSL_tdstCtypeComponent {
    char a8_cName[8];                     /* +0x00 */
    const ubiU16 *p_uwCtypeMap;           /* +0x08 */
    const ubiU8 *p_ucUpperMap;            /* +0x0c */
    const ubiU8 *p_ucLowerMap;            /* +0x10 */
} MSL_tdstCtypeComponent;
R3_CHECK_OFFSET(MSL_tdstCtypeComponent, p_ucLowerMap, 0x10);

typedef struct MSL_tdstLocale {
    void *p_stNextLocale;                 /* +0x00 */
    char a48_cName[48];                   /* +0x04 */
    void *p_stCollateComponent;           /* +0x34 */
    MSL_tdstCtypeComponent *p_stCtypeComponent; /* +0x38 */
} MSL_tdstLocale;
R3_CHECK_OFFSET(MSL_tdstLocale, p_stCtypeComponent, 0x38);

/* Entrée du TOC qui contient l'adresse de _current_locale (remplie au chargement du fragment)
 * EN: TOC entry that contains the address of _current_locale (filled when the fragment is loaded) */
extern MSL_tdstLocale *MSL_g_p_stCurrentLocale;

/* toupper / tolower de la MSL (c : caractère signé, comme le code d'origine)
 * EN: toupper / tolower of the MSL (c: signed character, like the original code) */
static inline int MSL_M_iToUpper(const MSL_tdstCtypeComponent *p_stCtype, int iChar)
{
    return ((ubiU32)iChar < 256) ? p_stCtype->p_ucUpperMap[iChar] : iChar;
}

static inline int MSL_M_iToLower(const MSL_tdstCtypeComponent *p_stCtype, int iChar)
{
    return ((ubiU32)iChar < 256) ? p_stCtype->p_ucLowerMap[iChar] : iChar;
}

#endif
