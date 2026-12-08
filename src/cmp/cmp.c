/*
 * cmp.c — module CMP (compression) : initialisation. Globales : src/cmp/globals.tsv.
 */
#include "../platform/r3_base.h"

extern ubiU8 CMP_g_ucErmModuleId;
ubiU8 Erm_fn_ucInitErrMsg(void);
void CMP_fn_vFirstInit(void);

/* 0x93fb0 — identifiant du module auprès du gestionnaire d'erreurs, au premier appel */
void CMP_fn_vFirstInit(void)
{
    if (CMP_g_ucErmModuleId == 255)
        CMP_g_ucErmModuleId = Erm_fn_ucInitErrMsg();
}
