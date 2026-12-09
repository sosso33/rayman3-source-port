/*
 * fon.h — module FON (polices et textes localisés). Disposition d'après les accès du code.
 */
#ifndef R3_FON_H
#define R3_FON_H

#include "../platform/r3_base.h"
#include "../gam/gam_engine_struct.h"

/* Premier descripteur des textes « divers » (hors langue) */
#define FON_C_lFirstMiscTextHandle 20000

/* Textes d'une langue (8 octets par langue) */
typedef struct FON_tdstLanguageTexts {
    char **d_szTexts;                         /* +0x00 textes indexés par descripteur */
    ubiU16 uwUnknown04;                       /* +0x04 (égal à uwNbTexts dans le fixe) */
    ubiU16 uwNbTexts;                         /* +0x06 longueur de d_szTexts (relevé dans le fixe : mots relogés ou
                                                 nuls sur cette longueur exactement ; non lu par le code) */
} FON_tdstLanguageTexts;
R3_CHECK_OFFSET(FON_tdstLanguageTexts, uwNbTexts, 0x06);

/* Textes indépendants de la langue (descripteurs >= FON_C_lFirstMiscTextHandle) */
typedef struct FON_tdstMiscTexts {
    char **d_szTexts;                         /* +0x00 indexés par (descripteur - 20000) */
    ubiU16 uwUnknown04;                       /* +0x04 (660 dans le fixe : plus grand que la table) */
    ubiU16 uwNbTexts;                         /* +0x06 longueur de d_szTexts (relevé dans le fixe, comme
                                                 FON_tdstLanguageTexts ; non lu par le code) */
} FON_tdstMiscTexts;
R3_CHECK_OFFSET(FON_tdstMiscTexts, uwNbTexts, 0x06);

/* État général du module (FON_g_stGeneral) */
typedef struct FON_tdstGeneral {
    ubiU32 ulUnknown00;                       /* +0x00 remis à 0 par FON_fn_vInitFonts */
    ubiS32 hRndHandle;                        /* +0x04 descripteur réservé auprès de RND */
    ubiU16 uwNbLanguages;                     /* +0x08 entrées de d_stLanguages (remis à 0 par FON_fn_vInitFonts ;
                                                 vaut ucNbLanguages dans le fixe) */
    ubiU8 aPad0a[2];
    FON_tdstLanguageTexts *d_stLanguages;     /* +0x0c une entrée par langue */
    FON_tdstMiscTexts *p_stMiscTexts;         /* +0x10 */
} FON_tdstGeneral;
R3_CHECK_OFFSET(FON_tdstGeneral, d_stLanguages, 0x0c);
R3_CHECK_OFFSET(FON_tdstGeneral, p_stMiscTexts, 0x10);


/* --- fonctions d'autres modules pas encore recompilées --- */
ubiS32 RND_fn_hReserveANewHandleIndex(void);
ubiU8 Erm_fn_ucInitErrMsg(void);

#endif
