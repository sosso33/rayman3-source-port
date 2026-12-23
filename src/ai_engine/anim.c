/*
 * anim.c — animations 3D : tables des animations chargées (A3D « general »), animations intermédiaires
 * (transitions), vitesses et hiérarchies d'une trame, quaternions compressés, canaux pilotés (lèvres).
 * EN: anim.c — 3D animations: tables of the loaded animations (A3D "general"), intermediate animations
 * (transitions), velocities and hierarchies of a frame, compressed quaternions, driven channels (lips).
 */
#include "ai_engine.h"
#include "anim_geo.h"

#define C_uwA3dNoIndex 0xFFFFu
#define C_lA3dNbTransitions 32                /* animations intermédiaires simultanées (bits de
                                                 A3D_g_ulUsedTransitions)
                                                 EN: simultaneous intermediate animations (bits of
                                                 A3D_g_ulUsedTransitions) */
#define C_xQuatScale 0x1.0002p-15f            /* 1 / 32767 : composante de quaternion compressée sur 16 bits
                                               * EN: 1 / 32767: quaternion component compressed to 16 bits */

/* Tables A3D de la banque courante : déclarées dans ai_engine.h
 * EN: A3D tables of the current bank: declared in ai_engine.h */
extern tdstA3dTransition A3D_g_a_stTransitions[C_lA3dNbTransitions];
extern ubiU32 A3D_g_ulUsedTransitions;
/* Produits intermédiaires de fn_v_QuatToMatrix (variables statiques de l'original)
 * EN: Intermediate products of fn_v_QuatToMatrix (static variables of the original) */
extern MTH_tdxReal A3D_g_xQuatWX, A3D_g_xQuatWY, A3D_g_xQuatWZ, A3D_g_xQuatXX, A3D_g_xQuatXY, A3D_g_xQuatXZ,
    A3D_g_xQuatYY, A3D_g_xQuatYZ, A3D_g_xQuatZZ;
extern tdstAChannel *GAM_g_p_stLipChannel;

void HMU_fn_vFree(void **p_pvPointer, ubiU8 ucChannel);
void fn_v_InitSinTab(void);
MTH3D_tdstVector *fn_p_stGetLinearSpeedVectorForInterAnim(tdstAnim3d *p_stAnim, ubiU16 uwFrame);

/* ---- Tables ---- */

/* 0x18a530 — entrée de la table A3D (le second paramètre n'est pas utilisé)
 * EN: A3D table entry (the second parameter is not used) */
tdstA3dGeneral *fn_p_GetA3dGENERAL(ubiU16 uwIndex, ubiU32 ulUnused)
{
    return &A3D_g_p_stGeneral[uwIndex];
}

/* 0x18de10 */
tdstA3dTransition *fn_p_GetA3dGENERALForTransitions(ubiU16 uwIndex)
{
    return &A3D_g_a_stTransitions[uwIndex];
}

/* 0x18dec0 — réserve une entrée libre de la table des animations intermédiaires (nul si toutes sont prises)
 * EN: reserves a free entry of the intermediate animation table (null if all are taken) */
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
 * comme slw)
 * EN: releases an entry of the intermediate animation table (shift of 32 to 63: no bit,
 * like slw) */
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

/* 0x18c2b0 — libère une animation intermédiaire | EN: releases an intermediate animation */
void fn_vDeleteIntermediateAnimation(tdstAnim3d *p_stAnim)
{
    fn_vReleaseMergeA3dGeneral(p_stAnim->uwA3dIndex);
    if (p_stAnim->p_stMorphData != NULL)
        HMU_fn_vFree(&p_stAnim->p_stMorphData, 1);
    HMU_fn_vFree((void **)&p_stAnim, 1);
}

/* Emplacement de banque d'animations (PLD_tdstAnimSlot de src/pld : 20 octets, 13 par banque)
 * EN: Animation bank slot (PLD_tdstAnimSlot of src/pld: 20 bytes, 13 per bank) */
typedef struct tdstAnimSlot {
    ubiU8 aUnknown00[8];
    ubiU32 ulStackSize;                       /* +0x08 */
    ubiU8 aUnknown0c[8];
} tdstAnimSlot;

extern tdstAnimSlot PLD_g_a_stAnimBank[][13];

/* 0x18e150 — taille de pile d'un emplacement de banque d'animations (si elle n'est pas déjà fixée)
 * EN: stack size of an animation bank slot (if not already set) */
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

/* ---- Trames ---- | EN: ---- Frames ---- */

/* 0x18c6a0 — couples père-fils de la trame (dernière trame si uwFrame dépasse) ; *p_ulNb reçoit leur nombre
 * EN: parent-child pairs of the frame (last frame if uwFrame goes past); *p_ulNb receives their number */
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

/* 0x18d060 — matrice de vitesse angulaire de la trame (nul si aucune)
 * EN: angular velocity matrix of the frame (null if none) */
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

/* 0x18d170 — vecteur de vitesse linéaire de la trame (nul si aucun)
 * EN: linear velocity vector of the frame (null if none) */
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

/* 0x18a960 — quaternion compressé (4 entiers 16 bits signés) vers 4 réels
 * EN: compressed quaternion (4 signed 16-bit integers) to 4 floats */
void fn_v_ExpandQuat(MTH_tdxReal *p_xQuat, ubiS16 *p_wCompressed)
{
    p_xQuat[0] = (MTH_tdxReal)p_wCompressed[0] * C_xQuatScale;
    p_xQuat[1] = (MTH_tdxReal)p_wCompressed[1] * C_xQuatScale;
    p_xQuat[2] = (MTH_tdxReal)p_wCompressed[2] * C_xQuatScale;
    p_xQuat[3] = (MTH_tdxReal)p_wCompressed[3] * C_xQuatScale;
}

/* 0x18a800 — matrice de rotation 3×3 du quaternion (x, y, z, w) ; les produits intermédiaires sont rangés dans
 * des variables globales, comme dans l'original
 * EN: 3×3 rotation matrix of the quaternion (x, y, z, w); the intermediate products are stored in
 * global variables, as in the original */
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

/* 0x18a7b0 — reste de xValue modulo xModulus (multiple de xModulus cherché par additions successives)
 * EN: remainder of xValue modulo xModulus (multiple of xModulus found by successive additions) */
MTH_tdxReal fn_xRModulus(MTH_tdxReal xValue, MTH_tdxReal xModulus)
{
    MTH_tdxReal xMultiple = xModulus;

    while (!(xMultiple > xValue))
        xMultiple += xModulus;
    xMultiple -= xModulus;
    return xValue - xMultiple;
}

/* ---- Objets géométriques remplacés pendant une animation ----
 * EN: ---- Geometric objects replaced during an animation ---- */

/* Types et globales : anim_geo.h | EN: Types and globals: anim_geo.h */
#define M_p_stPlayanimDestGeo(p_stTemp) M_hPlayanimGeoOfPO((p_stTemp)->hOriginal)
#define M_p_stPlayanimSrcGeo(p_stTemp) ((p_stTemp)->stVisualSet.d_p_stLodDefinitions[0])

/* 0x18f3a0 */
void fn_vClearPlayanimTempGeometricObjects(void)
{
    A3D_g_ulNbPlayanimTempGeo = 0;
    A3D_g_ulPlayanimTempGeo2 = 0;
}

/* 0x18f3f0 — remet les champs d'origine dans les objets géométriques remplacés (chaînes relues à chaque champ,
 * comme l'original)
 * EN: puts the original fields back in the replaced geometric objects (chains reread for each field,
 * as in the original) */
void fn_vPutBackOldGeometricObjects(void)
{
    tdstPlayanimTempGeo *p_stTemp = A3D_g_a_stPlayanimTempGeo;
    ubiU32 ulI;

    for (ulI = 0; ulI < A3D_g_ulNbPlayanimTempGeo; ulI++, p_stTemp++) {
        M_p_stPlayanimDestGeo(p_stTemp)->p_vOutlineEdges =
            M_p_stPlayanimSrcGeo(p_stTemp)->p_vOutlineEdges;
        M_p_stPlayanimDestGeo(p_stTemp)->xNbOutlineEdges =
            M_p_stPlayanimSrcGeo(p_stTemp)->xNbOutlineEdges;
        M_p_stPlayanimDestGeo(p_stTemp)->p_stCartoonData =
            M_p_stPlayanimSrcGeo(p_stTemp)->p_stCartoonData;
        *p_stTemp->p_hDestination = p_stTemp->hOriginal;
    }
}

/* ---- Canaux pilotés (lèvres) ---- | EN: ---- Driven channels (lips) ---- */

/* 0x1a8f30 — prend le canal uwChannel du personnage pour la synchronisation labiale (l'ancien canal piloté est
 * rendu) ; sans personnage ni canal, oublie le canal piloté
 * EN: takes channel uwChannel of the character for lip sync (the previous driven channel is
 * given back); without a character or channel, forgets the driven channel */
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

/* 0x1a8ea0 — rend le canal uwChannel | EN: gives back channel uwChannel */
void fn_vLooseControlOfLipChannel(tdstEngineObject *p_stObject, ubiU16 uwChannel)
{
    tdstAChannel *a_stChannels = p_stObject->h_3dData->hArrayOfChannels;

    if (a_stChannels == NULL)
        return;
    a_stChannels[uwChannel].bLipControlled = 0;
    SND_fn_vResetLastMarker();
}

/* ---- lot jeu : banque d'animations courante ---- | EN: ---- game batch: current animation bank ---- */
extern ubiU32 A3D_g_ulCurrentStorageBank;
extern void *A3D_g_p_vTable384;
extern void *A3D_g_p_vTable388;
extern void *PLD_g_a_ulAnimBankSlotData[];   /* [13][100] : tables de chaque banque, rangées par table
                                              * EN: [13][100]: tables of each bank, arranged by table */

#define A3D_M_p_vBankTable(lTable, ucBank) (PLD_g_a_ulAnimBankSlotData[(lTable) * 100 + (ucBank)])

/* 0x18e200 — rend courantes les 13 tables d'animation de la banque ucBank
 * EN: makes the 13 animation tables of bank ucBank current */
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
    A3D_g_p_stNTTO = p_v8;
    A3D_g_p_stFrames = p_v7;
    A3D_g_p_stChannels = p_v6;
    A3D_g_p_uwChannelNTTO = p_v5;
    A3D_g_p_ulChannelKeyFrames = p_v4;
    A3D_g_p_stKeyFrames = p_v3;
    A3D_g_p_vTable388 = p_v2;
    A3D_g_p_vTable384 = p_v1;
    A3D_g_p_stDeformations = p_v0;
}

#define C_ulNbAnimBanks 100
#define C_uwNbAnimSlots 13

/* 0x18df60 — devait remettre à zéro les tailles de pile des banques d'animations 1 à 99 (sans effet, voir
 * plus bas), puis rend la banque 0 courante
 * (fn_vChangeStorageBank en ligne dans l'original)
 * EN: was meant to reset the stack sizes of animation banks 1 to 99 (no effect, see
 * below), then makes bank 0 current
 * (fn_vChangeStorageBank inlined in the original) */
void fn_vReinitAnimsStackSizes(void)
{
    ubiU32 ulBank;
    ubiU16 uwSlot;

    for (ulBank = 1; ulBank < C_ulNbAnimBanks; ulBank++) {
        for (uwSlot = 0; uwSlot < C_uwNbAnimSlots; uwSlot++) {
            /* sic : l'original n'écrit 0 que dans une taille qui vaut déjà 0 (bf eq après cmplwi 0) ; la
             * remise à zéro annoncée n'a donc aucun effet
             * EN: sic: the original only writes 0 into a size that is already 0 (bf eq after cmplwi 0); the
             * announced reset therefore has no effect */
            if (PLD_g_a_stAnimBank[ulBank][uwSlot].ulStackSize == 0)
                PLD_g_a_stAnimBank[ulBank][uwSlot].ulStackSize = 0;
        }
    }
    fn_vChangeStorageBank(0);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
tdstA3dDeformationBone A3D_g_a_stDeformationBones[A3D_C_ulNbDeformationBones];   /* données+0x216dc8 */
tdstPlayanimTempGeo A3D_g_a_stPlayanimTempGeo[A3D_C_ulNbPlayanimTempGeo];   /* données+0x21adc8 */
MTH3D_tdstVector A3D_g_a_stPlayanimTempPoints[11000];   /* données+0x22a1d0 */
tdstA3dTransition A3D_g_a_stTransitions[C_lA3dNbTransitions];   /* données+0x20f178 */
void *A3D_g_p_vTable384;   /* données+0x20f384 */
void *A3D_g_p_vTable388;   /* données+0x20f388 */
ubiU32 A3D_g_ulCurrentStorageBank;   /* données+0x20f37c */
ubiU32 A3D_g_ulNbPlayanimTempGeo;   /* données+0x4544 */
ubiU32 A3D_g_ulPlayanimTempGeo2;   /* données+0x4540 */
ubiU32 A3D_g_ulUsedTransitions;   /* données+0x20f378 */
MTH_tdxReal A3D_g_xQuatWX, A3D_g_xQuatWY, A3D_g_xQuatWZ, A3D_g_xQuatXX, A3D_g_xQuatXY, A3D_g_xQuatXZ,
    A3D_g_xQuatYY, A3D_g_xQuatYZ, A3D_g_xQuatZZ;   /* données+0x451c */
tdstAChannel *GAM_g_p_stLipChannel;   /* données+0x456c */
#endif /* R3_NATIVE */
