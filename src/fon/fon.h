/*
 * fon.h — module FON (polices et textes localisés). Disposition d'après les accès du code.
 * EN: fon.h — FON module (fonts and localized texts). Layout from the code's accesses.
 */
#ifndef R3_FON_H
#define R3_FON_H

#include "../platform/r3_base.h"
#include "../gam/gam_engine_struct.h"

/* Premier descripteur des textes « divers » (hors langue)
 * EN: First handle of the "miscellaneous" texts (language independent) */
#define FON_C_lFirstMiscTextHandle 20000

/* Textes d'une langue (8 octets par langue) | EN: Texts of a language (8 bytes per language) */
typedef struct FON_tdstLanguageTexts {
    char **d_szTexts;                         /* +0x00 textes indexés par descripteur
                                               * EN: +0x00 texts indexed by handle */
    ubiU16 uwUnknown04;                       /* +0x04 (égal à uwNbTexts dans le fixe)
                                               * EN: +0x04 (equal to uwNbTexts in the fix) */
    ubiU16 uwNbTexts;                         /* +0x06 longueur de d_szTexts (relevé dans le fixe : mots relogés ou
                                                 nuls sur cette longueur exactement ; non lu par le code)
                                                 EN: +0x06 length of d_szTexts (found in the fix: words relocated or
                                                 zero over exactly this length; not read
                                                 by the code) */
} FON_tdstLanguageTexts;
R3_CHECK_OFFSET(FON_tdstLanguageTexts, uwNbTexts, 0x06);

/* Textes indépendants de la langue (descripteurs >= FON_C_lFirstMiscTextHandle)
 * EN: Language-independent texts (handles >= FON_C_lFirstMiscTextHandle) */
typedef struct FON_tdstMiscTexts {
    char **d_szTexts;                         /* +0x00 indexés par (descripteur - 20000)
                                               * EN: +0x00 indexed by (handle - 20000) */
    ubiU16 uwUnknown04;                       /* +0x04 (660 dans le fixe : plus grand que la table)
                                               * EN: +0x04 (660 in the fix: larger than the table) */
    ubiU16 uwNbTexts;                         /* +0x06 longueur de d_szTexts (relevé dans le fixe, comme
                                                 FON_tdstLanguageTexts ; non lu par le code)
                                                 EN: +0x06 length of d_szTexts (found in the fix, like
                                                 FON_tdstLanguageTexts; not read by the code) */
} FON_tdstMiscTexts;
R3_CHECK_OFFSET(FON_tdstMiscTexts, uwNbTexts, 0x06);

/* État général du module (FON_g_stGeneral) | EN: General state of the module (FON_g_stGeneral) */
typedef struct FON_tdstGeneral {
    ubiU32 ulUnknown00;                       /* +0x00 remis à 0 par FON_fn_vInitFonts
                                               * EN: +0x00 reset to 0 by FON_fn_vInitFonts */
    ubiS32 hRndHandle;                        /* +0x04 descripteur réservé auprès de RND
                                               * EN: +0x04 handle reserved with RND */
    ubiU16 uwNbLanguages;                     /* +0x08 entrées de d_stLanguages (remis à 0 par FON_fn_vInitFonts ;
                                                 vaut ucNbLanguages dans le fixe)
                                                 EN: +0x08 entries of d_stLanguages (reset to 0 by FON_fn_vInitFonts;
                                                 equals ucNbLanguages in the fix) */
    ubiU8 aPad0a[2];
    FON_tdstLanguageTexts *d_stLanguages;     /* +0x0c une entrée par langue | EN: +0x0c one entry per language */
    FON_tdstMiscTexts *p_stMiscTexts;         /* +0x10 */
} FON_tdstGeneral;
R3_CHECK_OFFSET(FON_tdstGeneral, d_stLanguages, 0x0c);
R3_CHECK_OFFSET(FON_tdstGeneral, p_stMiscTexts, 0x10);


/* --- fonctions d'autres modules pas encore recompilées ---
 * EN: --- functions of other modules not yet rewritten --- */
ubiS32 RND_fn_hReserveANewHandleIndex(void);
ubiU8 Erm_fn_ucInitErrMsg(void);

#endif
