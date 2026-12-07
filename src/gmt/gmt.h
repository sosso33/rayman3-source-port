/*
 * gmt.h — module GMT (matériaux de jeu : son + collision).
 * Disposition : templates GMT_tdstGameMaterial et GMT_tdstCollideMaterial, confirmée par les accès du code.
 */
#ifndef R3_GMT_H
#define R3_GMT_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"

/* Masque d'identifiants de collision (bits « type de zone ») */
typedef ubiU16 GMT_tdxMask;

typedef struct GMT_tdstCollideMaterial {
    ubiS16 wTypeOfZone;                 /* +0x00 */
    GMT_tdxMask xIdentifier;            /* +0x02 */
    MTH3D_tdstVector stDirection;       /* +0x04 */
    MTH_tdxReal xCoeff;                 /* +0x10 */
    ubiU16 wTypeForAi;                  /* +0x14 */
} GMT_tdstCollideMaterial;
R3_CHECK_OFFSET(GMT_tdstCollideMaterial, xCoeff, 0x10);
R3_CHECK_OFFSET(GMT_tdstCollideMaterial, wTypeForAi, 0x14);

typedef struct GMT_tdstGameMaterial {
    void *hSoundMaterial;                       /* +0x00 */
    GMT_tdstCollideMaterial *hCollideMaterial;  /* +0x04 GMT_C_InvalidCollideMaterial si aucun */
} GMT_tdstGameMaterial;

/* Poignées invalides */
#define GMT_C_InvalidCollideMaterial ((GMT_tdstCollideMaterial *)0xFFFFFFFFu)
#define GMT_C_InvalidGameMaterial ((GMT_tdstGameMaterial *)0xCDCDCDCDu) /* motif de mémoire non initialisée */

ACP_tdxBool GMT_fn_b_ulIsValid(GMT_tdstGameMaterial *hGameMat);
GMT_tdxMask GMT_fn_hGetCollideMaterialIdentifier(GMT_tdstCollideMaterial *hCollideMat);
GMT_tdstCollideMaterial *GMT_fn_hGetCollideMaterial(GMT_tdstGameMaterial *hGameMat);
void *GMT_fn_hGetSoundMaterial(GMT_tdstGameMaterial *hGameMat);
MTH3D_tdstVector *GMT_fn_p_stGetCollideMaterialDirectionHandle(GMT_tdstCollideMaterial *hCollideMat);
void GMT_fn_vResetEntireMask(GMT_tdxMask *p_xMask);
ubiU16 GMT_fn_wGetCollideMaterialTypeForAi(GMT_tdstCollideMaterial *hCollideMat);
MTH_tdxReal GMT_fn_xGetCollideMaterialCoeff(GMT_tdstCollideMaterial *hCollideMat);
ACP_tdxBool GMT_fn_xMultipleTestCollideIdentifier(GMT_tdstCollideMaterial *hCollideMat, GMT_tdxMask xMask);
ACP_tdxBool GMT_fn_xTestCollideMaterialTypeOfIdentifier(GMT_tdstCollideMaterial *hCollideMat, ubiU16 uwBit);

#endif
