/*
 * gmt.c — module GMT : accesseurs des matériaux de jeu et de collision (feuilles).
 * Les fonctions « x… » de test renvoient un booléen dans r3 (pas de flottant), comme l'original : leur
 * préfixe hongrois vient des macros d'origine.
 */
#include "gmt.h"

/* 0x12eb10 : poignée de matériau ni nulle ni non initialisée */
ACP_tdxBool GMT_fn_b_ulIsValid(GMT_tdstGameMaterial *hGameMat)
{
    return hGameMat != GMT_C_InvalidGameMaterial && hGameMat != NULL;
}

/* 0x12f1c0 : masque d'identifiants (renvoyé étendu sans signe, comme le lhz d'origine) */
GMT_tdxMask GMT_fn_hGetCollideMaterialIdentifier(GMT_tdstCollideMaterial *hCollideMat)
{
    return hCollideMat->xIdentifier;
}

/* 0x12ea70 */
GMT_tdstCollideMaterial *GMT_fn_hGetCollideMaterial(GMT_tdstGameMaterial *hGameMat)
{
    return hGameMat->hCollideMaterial;
}

/* 0x12eac0 */
void *GMT_fn_hGetSoundMaterial(GMT_tdstGameMaterial *hGameMat)
{
    return hGameMat->hSoundMaterial;
}

/* 0x12f150 */
MTH3D_tdstVector *GMT_fn_p_stGetCollideMaterialDirectionHandle(GMT_tdstCollideMaterial *hCollideMat)
{
    return &hCollideMat->stDirection;
}

/* 0x12ef40 */
void GMT_fn_vResetEntireMask(GMT_tdxMask *p_xMask)
{
    *p_xMask = 0;
}

/* 0x12f090 : non signé (lhz), comme le champ */
ubiU16 GMT_fn_wGetCollideMaterialTypeForAi(GMT_tdstCollideMaterial *hCollideMat)
{
    return hCollideMat->wTypeForAi;
}

/* 0x12f0f0 */
MTH_tdxReal GMT_fn_xGetCollideMaterialCoeff(GMT_tdstCollideMaterial *hCollideMat)
{
    return hCollideMat->xCoeff;
}

/* 0x12ef80 : tous les bits du masque sont-ils présents dans l'identifiant ? */
ACP_tdxBool GMT_fn_xMultipleTestCollideIdentifier(GMT_tdstCollideMaterial *hCollideMat, GMT_tdxMask xMask)
{
    return (GMT_tdxMask)(hCollideMat->xIdentifier & xMask) == xMask;
}

/* 0x12f000 : le bit numéro uwBit est-il présent dans l'identifiant ? Décalage du PowerPC (slw) : seuls les
 * 6 bits de poids faible du numéro comptent, et un numéro de 32 à 63 donne 0. */
ACP_tdxBool GMT_fn_xTestCollideMaterialTypeOfIdentifier(GMT_tdstCollideMaterial *hCollideMat, ubiU16 uwBit)
{
    ubiU32 ulShift = uwBit & 0x3F;
    GMT_tdxMask xBit = (GMT_tdxMask)(ulShift < 32 ? 1u << ulShift : 0);

    return (xBit & hCollideMat->xIdentifier) != 0;
}

/* ---- vague 4 ---- */

extern ubiU8 GMT_g_ucModuleId;

#define GMT_C_ucModuleIdUnset 0xff
#define GMT_C_ucMemoryChannel 0     /* canal de mémoire de HMU (supposé) */
#define GMT_C_hInvalidSoundMaterial ((void *)0xFFFFFFFFu)

/* 0x12e910 : tous les bits du masque sont-ils dans l'identifiant de collision du matériau ? Masque vide :
 * vrai ; pas de matériau de collision (nul ou invalide) : faux */
ACP_tdxBool GMT_fn_xMultipleTestCollideIdentifierFromGameMaterial(GMT_tdstGameMaterial *hGameMat, GMT_tdxMask xMask)
{
    GMT_tdstCollideMaterial *hCollideMat;

    if (xMask == 0)
        return 1;
    hCollideMat = hGameMat->hCollideMaterial;
    if (hCollideMat == NULL || hCollideMat == GMT_C_InvalidCollideMaterial)
        return 0;
    return GMT_fn_xMultipleTestCollideIdentifier(hCollideMat, xMask);
}

/* 0x12e9d0 : le bit uwBit est-il dans l'identifiant de collision du matériau ? (faux sans matériau valide) */
ACP_tdxBool GMT_fn_xTestCollideIdentifierTypeOfGameMaterial(GMT_tdstGameMaterial *hGameMat, ubiU16 uwBit)
{
    if (hGameMat->hCollideMaterial == GMT_C_InvalidCollideMaterial)
        return 0;
    return GMT_fn_xTestCollideMaterialTypeOfIdentifier(hGameMat->hCollideMaterial, uwBit);
}

/* 0x12ec00 : identifiant du module auprès d'Erm, attribué une fois */
void GMT_fn_vInitGameMaterialErrorAndMemory(void)
{
    if (GMT_g_ucModuleId == GMT_C_ucModuleIdUnset)
        GMT_g_ucModuleId = Erm_fn_ucInitErrMsg();
}

/* 0x12ed00 : libère un matériau de jeu */
void GMT_fn_vDestroyFor3DOS(GMT_tdstGameMaterial *hGameMat)
{
    HMU_fn_vFree((void **)&hGameMat, GMT_C_ucMemoryChannel);
}

/* 0x12ede0 : alloue un matériau de jeu, sans son ni collision (poignées invalides) ; NULL si échec */
GMT_tdstGameMaterial *GMT_fn_hCreateFor3DOS(void)
{
    GMT_tdstGameMaterial *hGameMat = HMU_fn_p_vMalloc(sizeof(GMT_tdstGameMaterial), GMT_C_ucMemoryChannel);

    if (hGameMat == NULL)
        return NULL;
    hGameMat->hSoundMaterial = GMT_C_hInvalidSoundMaterial;
    hGameMat->hCollideMaterial = GMT_C_InvalidCollideMaterial;
    return hGameMat;
}

/* ======================================================================================================
 * Vague 7
 * ====================================================================================================== */

/* Fonctions de gestion des matériaux de jeu offertes au moteur 3D (noms supposés) */
extern void (*GMT_g_p_fn_vCopyGameMaterial)(GMT_tdstGameMaterial *hDst, GMT_tdstGameMaterial *hSrc);
extern void (*GMT_g_p_fn_vDestroyGameMaterial)(GMT_tdstGameMaterial *hGameMat);
extern GMT_tdstGameMaterial *(*GMT_g_p_fn_hCreateGameMaterial)(void);

/* 0x12ed70 : copie d'un matériau de jeu (poignées de son et de collision, mots bruts) */
void GMT_fn_vCopyFor3DOS(GMT_tdstGameMaterial *hDst, GMT_tdstGameMaterial *hSrc)
{
    hDst->hSoundMaterial = hSrc->hSoundMaterial;
    hDst->hCollideMaterial = hSrc->hCollideMaterial;
}

/* 0x12ee50 : branche la création, la copie et la destruction des matériaux de jeu pour le moteur 3D, puis
 * initialise le module */
void GMT_fn_vInitFor3DOS(void)
{
    GMT_g_p_fn_hCreateGameMaterial = GMT_fn_hCreateFor3DOS;
    GMT_g_p_fn_vCopyGameMaterial = GMT_fn_vCopyFor3DOS;
    GMT_g_p_fn_vDestroyGameMaterial = GMT_fn_vDestroyFor3DOS;
    GMT_fn_vInitGameMaterialErrorAndMemory();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
GMT_tdstGameMaterial *(*GMT_g_p_fn_hCreateGameMaterial)(void);   /* données+0x1e0bf4 */
void (*GMT_g_p_fn_vCopyGameMaterial)(GMT_tdstGameMaterial *hDst, GMT_tdstGameMaterial *hSrc);   /* données+0x1e0bec */
void (*GMT_g_p_fn_vDestroyGameMaterial)(GMT_tdstGameMaterial *hGameMat);   /* données+0x1e0bf0 */
ubiU8 GMT_g_ucModuleId = 0xffu;   /* données+0x10b90 */
#endif /* R3_NATIVE */
