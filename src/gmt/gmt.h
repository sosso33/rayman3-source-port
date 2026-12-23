/*
 * gmt.h — module GMT (matériaux de jeu : son + collision).
 * Disposition : templates GMT_tdstGameMaterial et GMT_tdstCollideMaterial, confirmée par les accès du code.
 * EN: gmt.h — GMT module (game materials: sound + collision).
 * Layout: templates GMT_tdstGameMaterial and GMT_tdstCollideMaterial, confirmed by the code's accesses.
 */
#ifndef R3_GMT_H
#define R3_GMT_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"

/* Masque d'identifiants de collision (bits « type de zone ») | EN: Collision identifier mask ("zone type" bits) */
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
    ubiS32 lSoundMaterial;                      /* +0x00 identifiant du matériau sonore, pas un pointeur (-1 :
                                                   aucun ; lu comme entier par soundobj.c ; valeurs 0x0c, 0x23 dans
                                                   les niveaux)
                                                   EN: +0x00 sound material identifier, not a pointer (-1:
                                                   none; read as integer by soundobj.c; values 0x0c, 0x23 in
                                                   the levels) */
    GMT_tdstCollideMaterial *hCollideMaterial;  /* +0x04 GMT_C_InvalidCollideMaterial si aucun
                                                 * EN: +0x04 GMT_C_InvalidCollideMaterial if none */
} GMT_tdstGameMaterial;

/* Poignées invalides | EN: Invalid handles */
#define GMT_C_InvalidCollideMaterial ((GMT_tdstCollideMaterial *)0xFFFFFFFFu)
#define GMT_C_InvalidGameMaterial ((GMT_tdstGameMaterial *)0xCDCDCDCDu) /* motif de mémoire non initialisée
                                                                         * EN: uninitialized memory pattern */

ACP_tdxBool GMT_fn_b_ulIsValid(GMT_tdstGameMaterial *hGameMat);
GMT_tdxMask GMT_fn_hGetCollideMaterialIdentifier(GMT_tdstCollideMaterial *hCollideMat);
GMT_tdstCollideMaterial *GMT_fn_hGetCollideMaterial(GMT_tdstGameMaterial *hGameMat);
ubiS32 GMT_fn_hGetSoundMaterial(GMT_tdstGameMaterial *hGameMat);
MTH3D_tdstVector *GMT_fn_p_stGetCollideMaterialDirectionHandle(GMT_tdstCollideMaterial *hCollideMat);
void GMT_fn_vResetEntireMask(GMT_tdxMask *p_xMask);
ubiU16 GMT_fn_wGetCollideMaterialTypeForAi(GMT_tdstCollideMaterial *hCollideMat);
MTH_tdxReal GMT_fn_xGetCollideMaterialCoeff(GMT_tdstCollideMaterial *hCollideMat);
ACP_tdxBool GMT_fn_xMultipleTestCollideIdentifier(GMT_tdstCollideMaterial *hCollideMat, GMT_tdxMask xMask);
ACP_tdxBool GMT_fn_xTestCollideMaterialTypeOfIdentifier(GMT_tdstCollideMaterial *hCollideMat, ubiU16 uwBit);

/* Fonctions recompilées (vague 4) | EN: Rewritten functions (wave 4) */
ACP_tdxBool GMT_fn_xMultipleTestCollideIdentifierFromGameMaterial(GMT_tdstGameMaterial *hGameMat, GMT_tdxMask xMask);
ACP_tdxBool GMT_fn_xTestCollideIdentifierTypeOfGameMaterial(GMT_tdstGameMaterial *hGameMat, ubiU16 uwBit);
void GMT_fn_vInitGameMaterialErrorAndMemory(void);
void GMT_fn_vDestroyFor3DOS(GMT_tdstGameMaterial *hGameMat);
GMT_tdstGameMaterial *GMT_fn_hCreateFor3DOS(void);
void GMT_fn_vCopyFor3DOS(GMT_tdstGameMaterial *hDst, GMT_tdstGameMaterial *hSrc);
void GMT_fn_vInitFor3DOS(void);
/* fonctions d'autres modules | EN: functions of other modules */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);
ubiU8 Erm_fn_ucInitErrMsg(void);

#endif
