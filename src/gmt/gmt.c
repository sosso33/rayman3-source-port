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
