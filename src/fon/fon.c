/*
 * fon.c — module FON : initialisation et accès aux textes par descripteur.
 * Globales : src/fon/globals.tsv.
 * EN: fon.c — FON module: initialization and access to texts by handle.
 * Globals: src/fon/globals.tsv.
 */
#include "fon.h"

#define FON_C_ucNoModuleId 0xff               /* identifiant d'erreur pas encore attribué
                                               * EN: error identifier not yet assigned */

extern FON_tdstGeneral FON_g_stGeneral;
extern ubiU8 FON_g_ucModuleId;

/* 0x195e70 */
void FON_fn_vInitFonts(void)
{
    FON_tdstGeneral *p_stGeneral = &FON_g_stGeneral;

    p_stGeneral->uwNbLanguages = 0;
    p_stGeneral->d_stLanguages = NULL;
    p_stGeneral->p_stMiscTexts = NULL;
    p_stGeneral->ulUnknown00 = 0;
    p_stGeneral->hRndHandle = RND_fn_hReserveANewHandleIndex();
}

/* 0x195f60 : obtient l'identifiant d'erreur du module s'il n'en a pas encore
 * EN: gets the module's error identifier if it does not have one yet */
void FON_fn_vFirstInit(void)
{
    if (FON_g_ucModuleId == FON_C_ucNoModuleId)
        FON_g_ucModuleId = Erm_fn_ucInitErrMsg();
}

/* 0x196050 : texte d'un descripteur (NULL pour -1) : textes de la langue courante, ou textes divers
 * EN: text of a handle (NULL for -1): texts of the current language, or miscellaneous texts */
char *FON_fn_szGetTextPointerForHandle(ubiS32 hText)
{
    if (hText == -1)
        return NULL;
    if (hText < FON_C_lFirstMiscTextHandle)
        return FON_g_stGeneral.d_stLanguages[GAM_g_stEngineStructure.ucCurrentLanguage].d_szTexts[hText];
    return FON_g_stGeneral.p_stMiscTexts->d_szTexts[hText - FON_C_lFirstMiscTextHandle];
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
FON_tdstGeneral FON_g_stGeneral;   /* données+0x278d38 */
ubiU8 FON_g_ucModuleId = 0xffu;   /* données+0x11e8c */
#endif /* R3_NATIVE */
