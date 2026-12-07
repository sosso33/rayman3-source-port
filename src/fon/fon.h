/*
 * fon.h — module FON (polices et textes localisés). Disposition d'après les accès du code.
 */
#ifndef R3_FON_H
#define R3_FON_H

#include "../platform/r3_base.h"

/* Premier descripteur des textes « divers » (hors langue) */
#define FON_C_lFirstMiscTextHandle 20000

/* Textes d'une langue (8 octets par langue) */
typedef struct FON_tdstLanguageTexts {
    char **d_szTexts;                         /* +0x00 textes indexés par descripteur */
    ubiU32 ulUnknown04;                       /* +0x04 */
} FON_tdstLanguageTexts;

/* Textes indépendants de la langue (descripteurs >= FON_C_lFirstMiscTextHandle) */
typedef struct FON_tdstMiscTexts {
    char **d_szTexts;                         /* +0x00 indexés par (descripteur - 20000) */
} FON_tdstMiscTexts;

/* État général du module (FON_g_stGeneral) */
typedef struct FON_tdstGeneral {
    ubiU32 ulUnknown00;                       /* +0x00 remis à 0 par FON_fn_vInitFonts */
    ubiS32 hRndHandle;                        /* +0x04 descripteur réservé auprès de RND */
    ubiU16 uwUnknown08;                       /* +0x08 */
    ubiU8 aPad0a[2];
    FON_tdstLanguageTexts *d_stLanguages;     /* +0x0c une entrée par langue */
    FON_tdstMiscTexts *p_stMiscTexts;         /* +0x10 */
} FON_tdstGeneral;
R3_CHECK_OFFSET(FON_tdstGeneral, d_stLanguages, 0x0c);
R3_CHECK_OFFSET(FON_tdstGeneral, p_stMiscTexts, 0x10);

/* Vue partielle de la structure moteur qui porte la langue courante (à déplacer dans src/gam) */
#define FON_C_ulCurrentLanguageOffset 0x1b3a
typedef struct FON_tdstEngineStructure_ {
    ubiU8 aUnknown0000[FON_C_ulCurrentLanguageOffset];
    ubiU8 ucCurrentLanguage;                  /* +0x1b3a */
} FON_tdstEngineStructure_;

/* --- fonctions d'autres modules pas encore recompilées --- */
ubiS32 RND_fn_hReserveANewHandleIndex(void);
ubiU8 Erm_fn_ucInitErrMsg(void);

#endif
