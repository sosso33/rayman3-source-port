/*
 * cmp.c — module CMP (compression) : initialisation. Globales : src/cmp/globals.tsv.
 * EN: cmp.c — CMP module (compression): initialization. Globals: src/cmp/globals.tsv.
 */
#include "../platform/r3_base.h"

extern ubiU8 CMP_g_ucErmModuleId;
ubiU8 Erm_fn_ucInitErrMsg(void);
void CMP_fn_vFirstInit(void);

/* 0x93fb0 — identifiant du module auprès du gestionnaire d'erreurs, au premier appel
 * EN: module identifier with the error manager, on the first call */
void CMP_fn_vFirstInit(void)
{
    if (CMP_g_ucErmModuleId == 255)
        CMP_g_ucErmModuleId = Erm_fn_ucInitErrMsg();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 CMP_g_ucErmModuleId = 0xffu;   /* données+0x133cd */
#endif /* R3_NATIVE */
