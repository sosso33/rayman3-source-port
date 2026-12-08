/*
 * anim.c — animations 3D : tables des animations chargées (A3D « general »), animations intermédiaires
 * (transitions), vitesses et hiérarchies d'une trame, quaternions compressés, canaux pilotés (lèvres).
 */
#include "ai_engine.h"

#define C_uwA3dNoIndex 0xFFFFu
#define C_lA3dNbTransitions 32                /* animations intermédiaires simultanées (bits de
                                                 A3D_g_ulUsedTransitions) */
#define C_xQuatScale 0x1.0002p-15f            /* 1 / 32767 : composante de quaternion compressée sur 16 bits */

extern tdstA3dGeneral *A3D_g_p_stGeneral;
extern tdstA3dTransition A3D_g_a_stTransitions[C_lA3dNbTransitions];
extern ubiU32 A3D_g_ulUsedTransitions;
extern tdstA3dFrame *A3D_g_p_stFrames;
extern tdstA3dHierarchy *A3D_g_p_stHierarchies;
extern tdstA3dQuaternion *A3D_g_p_stQuaternions;
extern MTH3D_tdstVector *A3D_g_p_stVectors;
/* Produits intermédiaires de fn_v_QuatToMatrix (variables statiques de l'original) */
extern MTH_tdxReal A3D_g_xQuatWX, A3D_g_xQuatWY, A3D_g_xQuatWZ, A3D_g_xQuatXX, A3D_g_xQuatXY, A3D_g_xQuatXZ,
    A3D_g_xQuatYY, A3D_g_xQuatYZ, A3D_g_xQuatZZ;
extern tdstAChannel *GAM_g_p_stLipChannel;

void HMU_fn_vFree(void **p_pvPointer, ubiU8 ucChannel);
void fn_v_InitSinTab(void);
MTH3D_tdstVector *fn_p_stGetLinearSpeedVectorForInterAnim(tdstAnim3d *p_stAnim, ubiU16 uwFrame);

/* ---- Tables ---- */

/* 0x18a530 — entrée de la table A3D (le second paramètre n'est pas utilisé) */
tdstA3dGeneral *fn_p_GetA3dGENERAL(ubiU16 uwIndex, ubiU32 ulUnused)
{
    return &A3D_g_p_stGeneral[uwIndex];
}

/* 0x18de10 */
tdstA3dTransition *fn_p_GetA3dGENERALForTransitions(ubiU16 uwIndex)
{
    return &A3D_g_a_stTransitions[uwIndex];
}

/* 0x18dec0 — réserve une entrée libre de la table des animations intermédiaires (nul si toutes sont prises) */
tdstA3dTransition *fn_p_stFindFreeMergeA3dGeneral(ubiU16 *p_uwIndex)
{
    ubiU32 ulMask = 1;
    ubiS32 lI = 0;

    while ((ulMask & A3D_g_ulUsedTransitions) != 0 && lI < C_lA3dNbTransitions) {
        ulMask <<= 1;
        lI++;
    }
    if (lI >= C_lA3dNbTransitions)
        return NULL;
    A3D_g_ulUsedTransitions |= ulMask;
    *p_uwIndex = (ubiU16)lI;
    return &A3D_g_a_stTransitions[lI];
}

/* 0x18de60 — libère une entrée de la table des animations intermédiaires (décalage de 32 à 63 : aucun bit,
 * comme slw) */
void fn_vReleaseMergeA3dGeneral(ubiU16 uwIndex)
{
    ubiU32 ulShift = uwIndex & 0x3f;
    ubiU32 ulMask = ulShift < 32 ? 1u << ulShift : 0;

    A3D_g_ulUsedTransitions &= ~ulMask;
}

/* 0x18c240 */
ubiU16 fn_uwGetFrameInNextAnimForIntermAnim(tdstAnim3d *p_stAnim)
{
    return fn_p_GetA3dGENERALForTransitions(p_stAnim->uwA3dIndex)->uwFrameInNextAnim;
}

/* 0x18c2b0 — libère une animation intermédiaire */
void fn_vDeleteIntermediateAnimation(tdstAnim3d *p_stAnim)
{
    fn_vReleaseMergeA3dGeneral(p_stAnim->uwA3dIndex);
    if (p_stAnim->p_stMorphData != NULL)
        HMU_fn_vFree(&p_stAnim->p_stMorphData, 1);
    HMU_fn_vFree((void **)&p_stAnim, 1);
}

/* Emplacement de banque d'animations (PLD_tdstAnimSlot de src/pld : 20 octets, 13 par banque) */
typedef struct tdstAnimSlot {
    ubiU8 aUnknown00[8];
    ubiU32 ulStackSize;                       /* +0x08 */
    ubiU8 aUnknown0c[8];
} tdstAnimSlot;

extern tdstAnimSlot PLD_g_a_stAnimBank[][13];

/* 0x18e150 — taille de pile d'un emplacement de banque d'animations (si elle n'est pas déjà fixée) */
void fn_vSetStackSize(ubiU32 ulBank, ubiU16 uwSlot, ubiU32 ulSize)
{
    ubiU32 *p_ulSize = &PLD_g_a_stAnimBank[ulBank][uwSlot].ulStackSize;

    if (*p_ulSize != 0)
        return;
    *p_ulSize = ulSize;
}

/* 0x18e1b0 */
void fn_v_InitInterpol(void)
{
    fn_v_InitSinTab();
}

/* ---- Trames ---- */

/* 0x18c6a0 — couples père-fils de la trame (dernière trame si uwFrame dépasse) ; *p_ulNb reçoit leur nombre */
tdstA3dHierarchy *fn_p_stGetHierarchy(tdstAnim3d *p_stAnim, ubiU16 uwFrame, ubiU32 *p_ulNb)
{
    tdstA3dGeneral *p_stGeneral;
    tdstA3dFrame *p_stFrame;

    if (uwFrame >= p_stAnim->uwNumberOfFrames)
        uwFrame = (ubiU16)(p_stAnim->uwNumberOfFrames - 1);
    p_stGeneral = fn_p_GetA3dGENERAL(p_stAnim->uwA3dIndex, uwFrame);
    p_stFrame = &A3D_g_p_stFrames[p_stGeneral->uwFirstFrame + uwFrame];
    *p_ulNb = p_stFrame->uwNbHierarchies;
    if (p_stFrame->uwNbHierarchies == 0)
        return NULL;
    return &A3D_g_p_stHierarchies[p_stFrame->uwFirstHierarchy];
}

/* 0x18d060 — matrice de vitesse angulaire de la trame (nul si aucune) */
MTH3D_tdstMatrix *fn_p_stGetAngularSpeedMatrix(tdstAnim3d *p_stAnim, ubiU16 uwFrame, MTH3D_tdstMatrix *p_stMatrix)
{
    tdstA3dGeneral *p_stGeneral;
    ubiU16 uwQuat;
    MTH_tdxReal a_xQuat[4];

    if (uwFrame >= p_stAnim->uwNumberOfFrames)
        return NULL;
    p_stGeneral = fn_p_GetA3dGENERAL(p_stAnim->uwA3dIndex, uwFrame);
    uwQuat = A3D_g_p_stFrames[p_stGeneral->uwFirstFrame + (ubiU16)(uwFrame - p_stGeneral->uwStartFrame)]
                 .uwAngularSpeed;
    if (uwQuat == C_uwA3dNoIndex)
        return NULL;
    fn_v_ExpandQuat(a_xQuat, A3D_g_p_stQuaternions[uwQuat].a_wValues);
    fn_v_QuatToMatrix((MTH_tdxReal(*)[3])p_stMatrix, a_xQuat);
    return p_stMatrix;
}

/* 0x18d170 — vecteur de vitesse linéaire de la trame (nul si aucun) */
MTH3D_tdstVector *fn_p_stGetLinearSpeedVector(tdstAnim3d *p_stAnim, ubiU16 uwFrame)
{
    tdstA3dGeneral *p_stGeneral;
    ubiU16 uwVector;

    if (p_stAnim->bIsInterAnim)
        return fn_p_stGetLinearSpeedVectorForInterAnim(p_stAnim, uwFrame);
    if (uwFrame >= p_stAnim->uwNumberOfFrames)
        return NULL;
    p_stGeneral = fn_p_GetA3dGENERAL(p_stAnim->uwA3dIndex, uwFrame);
    uwVector = A3D_g_p_stFrames[p_stGeneral->uwFirstFrame + (ubiU16)(uwFrame - p_stGeneral->uwStartFrame)]
                   .uwLinearSpeed;
    if (uwVector == C_uwA3dNoIndex)
        return NULL;
    return &A3D_g_p_stVectors[uwVector];
}

/* ---- Quaternions ---- */

/* 0x18a960 — quaternion compressé (4 entiers 16 bits signés) vers 4 réels */
void fn_v_ExpandQuat(MTH_tdxReal *p_xQuat, ubiS16 *p_wCompressed)
{
    p_xQuat[0] = (MTH_tdxReal)p_wCompressed[0] * C_xQuatScale;
    p_xQuat[1] = (MTH_tdxReal)p_wCompressed[1] * C_xQuatScale;
    p_xQuat[2] = (MTH_tdxReal)p_wCompressed[2] * C_xQuatScale;
    p_xQuat[3] = (MTH_tdxReal)p_wCompressed[3] * C_xQuatScale;
}

/* 0x18a800 — matrice de rotation 3×3 du quaternion (x, y, z, w) ; les produits intermédiaires sont rangés dans
 * des variables globales, comme dans l'original */
void fn_v_QuatToMatrix(MTH_tdxReal (*a_xMatrix)[3], MTH_tdxReal *p_xQuat)
{
    MTH_tdxReal xX2 = p_xQuat[0] + p_xQuat[0];
    MTH_tdxReal xY2 = p_xQuat[1] + p_xQuat[1];
    MTH_tdxReal xZ2 = p_xQuat[2] + p_xQuat[2];

    A3D_g_xQuatWX = p_xQuat[3] * xX2;
    A3D_g_xQuatWY = p_xQuat[3] * xY2;
    A3D_g_xQuatWZ = p_xQuat[3] * xZ2;
    A3D_g_xQuatXX = p_xQuat[0] * xX2;
    A3D_g_xQuatXY = p_xQuat[0] * xY2;
    A3D_g_xQuatXZ = p_xQuat[0] * xZ2;
    A3D_g_xQuatYY = p_xQuat[1] * xY2;
    A3D_g_xQuatYZ = p_xQuat[1] * xZ2;
    A3D_g_xQuatZZ = p_xQuat[2] * xZ2;

    a_xMatrix[0][0] = 1.0f - (A3D_g_xQuatYY + A3D_g_xQuatZZ);
    a_xMatrix[1][0] = A3D_g_xQuatXY + A3D_g_xQuatWZ;
    a_xMatrix[2][0] = A3D_g_xQuatXZ - A3D_g_xQuatWY;
    a_xMatrix[0][1] = A3D_g_xQuatXY - A3D_g_xQuatWZ;
    a_xMatrix[1][1] = 1.0f - (A3D_g_xQuatXX + A3D_g_xQuatZZ);
    a_xMatrix[2][1] = A3D_g_xQuatYZ + A3D_g_xQuatWX;
    a_xMatrix[0][2] = A3D_g_xQuatXZ + A3D_g_xQuatWY;
    a_xMatrix[1][2] = A3D_g_xQuatYZ - A3D_g_xQuatWX;
    a_xMatrix[2][2] = 1.0f - (A3D_g_xQuatXX + A3D_g_xQuatYY);
}

/* 0x18a7b0 — reste de xValue modulo xModulus (multiple de xModulus cherché par additions successives) */
MTH_tdxReal fn_xRModulus(MTH_tdxReal xValue, MTH_tdxReal xModulus)
{
    MTH_tdxReal xMultiple = xModulus;

    while (!(xMultiple > xValue))
        xMultiple += xModulus;
    xMultiple -= xModulus;
    return xValue - xMultiple;
}

/* ---- Objets géométriques remplacés pendant une animation ---- */

/* Remplacement d'objet géométrique (244 octets ; vue partielle) */
typedef struct tdstPlayanimTempGeo {
    ubiU8 aUnknown000[0xc0];
    void **p_hDestination;                    /* +0xc0 reçoit l'objet d'origine à la remise en place */
    void **p_hOriginal;                       /* +0xc4 */
    ubiU8 aUnknown0c8[0xe4 - 0xc8];
    void **p_hReplacement;                    /* +0xe4 */
    ubiU8 aUnknown0e8[0xf4 - 0xe8];
} tdstPlayanimTempGeo;
_Static_assert(sizeof(tdstPlayanimTempGeo) == 244, "tdstPlayanimTempGeo");

/* Objet géométrique visé : premier élément du tableau pointé à +0x0c de l'objet (vue partielle) */
typedef struct tdstPlayanimGeoView {
    ubiU8 aUnknown00[0x3c];
    ubiU32 ulField3c;                         /* +0x3c */
    ubiS16 wField40;                          /* +0x40 */
    ubiU8 aUnknown42[0x50 - 0x42];
    ubiU32 ulField50;                         /* +0x50 */
} tdstPlayanimGeoView;

extern tdstPlayanimTempGeo A3D_g_a_stPlayanimTempGeo[];
extern ubiU32 A3D_g_ulNbPlayanimTempGeo;
extern ubiU32 A3D_g_ulPlayanimTempGeo2;

#define M_p_stPlayanimDestGeo(p_stTemp) \
    (*(tdstPlayanimGeoView **)(*(void ***)((ubiU8 *)*(p_stTemp)->p_hOriginal + 0x0c)))
#define M_p_stPlayanimSrcGeo(p_stTemp) ((tdstPlayanimGeoView *)*(p_stTemp)->p_hReplacement)

/* 0x18f3a0 */
void fn_vClearPlayanimTempGeometricObjects(void)
{
    A3D_g_ulNbPlayanimTempGeo = 0;
    A3D_g_ulPlayanimTempGeo2 = 0;
}

/* 0x18f3f0 — remet les champs d'origine dans les objets géométriques remplacés (chaînes relues à chaque champ,
 * comme l'original) */
void fn_vPutBackOldGeometricObjects(void)
{
    tdstPlayanimTempGeo *p_stTemp = A3D_g_a_stPlayanimTempGeo;
    ubiU32 ulI;

    for (ulI = 0; ulI < A3D_g_ulNbPlayanimTempGeo; ulI++, p_stTemp++) {
        M_p_stPlayanimDestGeo(p_stTemp)->ulField3c = M_p_stPlayanimSrcGeo(p_stTemp)->ulField3c;
        M_p_stPlayanimDestGeo(p_stTemp)->wField40 = M_p_stPlayanimSrcGeo(p_stTemp)->wField40;
        M_p_stPlayanimDestGeo(p_stTemp)->ulField50 = M_p_stPlayanimSrcGeo(p_stTemp)->ulField50;
        *p_stTemp->p_hDestination = (void *)p_stTemp->p_hOriginal;
    }
}

/* ---- Canaux pilotés (lèvres) ---- */

/* 0x1a8f30 — prend le canal uwChannel du personnage pour la synchronisation labiale (l'ancien canal piloté est
 * rendu) ; sans personnage ni canal, oublie le canal piloté */
void fn_vTakeControlOfLipChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel)
{
    tdstAChannel *a_stChannels;

    if (p_stObject == NULL && uwChannel == 0) {
        GAM_g_p_stLipChannel = NULL;
        return;
    }
    a_stChannels = p_stObject->h_3dData->hArrayOfChannels;
    if (a_stChannels == NULL)
        return;
    if (GAM_g_p_stLipChannel != NULL) {
        GAM_g_p_stLipChannel->bLipControlled = 0;
        SND_fn_vResetLastMarker();
    }
    a_stChannels[uwChannel].bLipControlled = 1;
    GAM_g_p_stLipChannel = &a_stChannels[uwChannel];
}

/* 0x1a8ea0 — rend le canal uwChannel */
void fn_vLooseControlOfLipChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel)
{
    tdstAChannel *a_stChannels = p_stObject->h_3dData->hArrayOfChannels;

    if (a_stChannels == NULL)
        return;
    a_stChannels[uwChannel].bLipControlled = 0;
    SND_fn_vResetLastMarker();
}

/* ---- lot jeu : banque d'animations courante ---- */
extern ubiU32 A3D_g_ulCurrentStorageBank;
extern void *A3D_g_p_vTable380;
extern void *A3D_g_p_vTable384;
extern void *A3D_g_p_vTable388;
extern void *A3D_g_p_vTable38c;
extern void *A3D_g_p_vTable390;
extern void *A3D_g_p_vTable394;
extern void *A3D_g_p_vTable398;
extern void *A3D_g_p_vTable3a0;
extern ubiU32 PLD_g_a_ulAnimBankSlotData[];   /* [13][100] : tables de chaque banque, rangées par table */

#define A3D_M_p_vBankTable(lTable, ucBank) ((void *)PLD_g_a_ulAnimBankSlotData[(lTable) * 100 + (ucBank)])

/* 0x18e200 — rend courantes les 13 tables d'animation de la banque ucBank */
void fn_vChangeStorageBank(ubiU8 ucBank)
{
    void *p_v0 = A3D_M_p_vBankTable(0, ucBank), *p_v1 = A3D_M_p_vBankTable(1, ucBank);
    void *p_v2 = A3D_M_p_vBankTable(2, ucBank), *p_v3 = A3D_M_p_vBankTable(3, ucBank);
    void *p_v4 = A3D_M_p_vBankTable(4, ucBank), *p_v5 = A3D_M_p_vBankTable(5, ucBank);
    void *p_v6 = A3D_M_p_vBankTable(6, ucBank), *p_v7 = A3D_M_p_vBankTable(7, ucBank);
    void *p_v8 = A3D_M_p_vBankTable(8, ucBank), *p_v9 = A3D_M_p_vBankTable(9, ucBank);
    void *p_v10 = A3D_M_p_vBankTable(10, ucBank), *p_v11 = A3D_M_p_vBankTable(11, ucBank);
    void *p_v12 = A3D_M_p_vBankTable(12, ucBank);

    A3D_g_ulCurrentStorageBank = ucBank;
    A3D_g_p_stGeneral = p_v12;
    A3D_g_p_stVectors = p_v11;
    A3D_g_p_stQuaternions = p_v10;
    A3D_g_p_stHierarchies = p_v9;
    A3D_g_p_vTable3a0 = p_v8;
    A3D_g_p_stFrames = p_v7;
    A3D_g_p_vTable398 = p_v6;
    A3D_g_p_vTable394 = p_v5;
    A3D_g_p_vTable390 = p_v4;
    A3D_g_p_vTable38c = p_v3;
    A3D_g_p_vTable388 = p_v2;
    A3D_g_p_vTable384 = p_v1;
    A3D_g_p_vTable380 = p_v0;
}

#define C_ulNbAnimBanks 100
#define C_uwNbAnimSlots 13

/* 0x18df60 — devait remettre à zéro les tailles de pile des banques d'animations 1 à 99 (sans effet, voir
 * plus bas), puis rend la banque 0 courante
 * (fn_vChangeStorageBank en ligne dans l'original) */
void fn_vReinitAnimsStackSizes(void)
{
    ubiU32 ulBank;
    ubiU16 uwSlot;

    for (ulBank = 1; ulBank < C_ulNbAnimBanks; ulBank++) {
        for (uwSlot = 0; uwSlot < C_uwNbAnimSlots; uwSlot++) {
            /* sic : l'original n'écrit 0 que dans une taille qui vaut déjà 0 (bf eq après cmplwi 0) ; la
             * remise à zéro annoncée n'a donc aucun effet */
            if (PLD_g_a_stAnimBank[ulBank][uwSlot].ulStackSize == 0)
                PLD_g_a_stAnimBank[ulBank][uwSlot].ulStackSize = 0;
        }
    }
    fn_vChangeStorageBank(0);
}
