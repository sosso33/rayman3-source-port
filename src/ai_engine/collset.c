/*
 * collset.c — accesseurs de l'ensemble de collision d'un personnage (tdstCollSet) : drapeaux de non-collision,
 * fréquence de calcul, « collisionneurs » (acteurs, vecteurs, réels rangés par l'IA), zones courantes.
 * EN: collset.c — accessors of a character's collision set (tdstCollSet): non-collision flags,
 * computation frequency, "colliders" (actors, vectors, floats stored by the AI), current zones.
 */
#include "ai_engine.h"

#define C_ucDefaultCollComputeFrequency 1

/* ---- Drapeaux de non-collision (ucCollisionFlag) ---- | EN: ---- Non-collision flags (ucCollisionFlag) ---- */

/* 0x181900 */
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMap(tdstCollSet *p_stCollSet)
{
    return p_stCollSet->ucCollisionFlag & C_ucNoCollisionWithMap;
}

/* 0x181890 */
ubiU8 fn_bCollSetGetCharacterNoCollisionWithProjectile(tdstCollSet *p_stCollSet)
{
    return p_stCollSet->ucCollisionFlag & C_ucNoCollisionWithProjectile;
}

/* 0x181820 */
ubiU8 fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter(tdstCollSet *p_stCollSet)
{
    return p_stCollSet->ucCollisionFlag & C_ucNoCollisionWithSecondaryCharacter;
}

/* 0x1817b0 */
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMainCharacter(tdstCollSet *p_stCollSet)
{
    return p_stCollSet->ucCollisionFlag & C_ucNoCollisionWithMainCharacter;
}

/* 0x181740 */
ubiU8 fn_bCollSetGetCharacterNoCollisionWithOtherSectors(tdstCollSet *p_stCollSet)
{
    return p_stCollSet->ucCollisionFlag & C_ucNoCollisionWithOtherSectors;
}

/* 0x1816d0 */
ubiU8 fn_bCollSetGetCharacterNoCollisionZdeWithProjectile(tdstCollSet *p_stCollSet)
{
    return p_stCollSet->ucCollisionFlag & C_ucNoCollisionZdeWithProjectile;
}

/* Pose ou retire un bit de ucCollisionFlag | EN: Sets or clears a bit of ucCollisionFlag */
static void fn_vCollSetSetCollisionFlag(tdstCollSet *p_stCollSet, ubiU8 ucFlag, ubiU8 bSet)
{
    if (bSet)
        p_stCollSet->ucCollisionFlag |= ucFlag;
    else
        p_stCollSet->ucCollisionFlag &= (ubiU8)~ucFlag;
}

/* 0x181650 */
void fn_vCollSetSetCharacterNoCollisionWithMap(tdstCollSet *p_stCollSet, ubiU8 bNoCollision)
{
    fn_vCollSetSetCollisionFlag(p_stCollSet, C_ucNoCollisionWithMap, bNoCollision);
}

/* 0x181540 */
void fn_vCollSetSetCharacterNoCollisionWithSecondaryCharacter(tdstCollSet *p_stCollSet, ubiU8 bNoCollision)
{
    fn_vCollSetSetCollisionFlag(p_stCollSet, C_ucNoCollisionWithSecondaryCharacter, bNoCollision);
}

/* 0x1814b0 */
void fn_vCollSetSetCharacterNoCollisionWithMainCharacter(tdstCollSet *p_stCollSet, ubiU8 bNoCollision)
{
    fn_vCollSetSetCollisionFlag(p_stCollSet, C_ucNoCollisionWithMainCharacter, bNoCollision);
}

/* 0x181420 */
void fn_vCollSetSetCharacterNoCollisionWithOtherSectors(tdstCollSet *p_stCollSet, ubiU8 bNoCollision)
{
    fn_vCollSetSetCollisionFlag(p_stCollSet, C_ucNoCollisionWithOtherSectors, bNoCollision);
}

/* 0x1815d0 */
void fn_vCollSetSetCharacterNoCollisionWithProjectile(tdstCollSet *p_stCollSet, ubiU8 bNoCollision)
{
    fn_vCollSetSetCollisionFlag(p_stCollSet, C_ucNoCollisionWithProjectile, bNoCollision);
}

/* 0x181390 */
void fn_vCollSetSetCharacterNoCollisionZdeWithProjectile(tdstCollSet *p_stCollSet, ubiU8 bNoCollision)
{
    fn_vCollSetSetCollisionFlag(p_stCollSet, C_ucNoCollisionZdeWithProjectile, bNoCollision);
}

/* 0x181300 — bit 0x10 de l'ensemble de collision du personnage (0 sans personnage ou sans ensemble)
 * EN: bit 0x10 of the character's collision set (0 without a character or set) */
ubiU8 fn_bGetCharacterForceCollisionWhenNotMoving(HIE_tdstSuperObject *hCharacter)
{
    tdstCollSet *p_stCollSet = hCharacter != NULL ? M_hEngineObject(hCharacter)->h_CollSet : NULL;

    if (p_stCollSet == NULL)
        return 0;
    return p_stCollSet->ucCollisionFlag & C_ucForceCollisionWhenNotMoving;
}

/* ---- Fréquence de calcul des collisions ---- | EN: ---- Collision computation frequency ---- */

/* 0x181230 */
ubiU8 fn_ucCollSetGetCollComputeFrequency(tdstCollSet *p_stCollSet)
{
    if (p_stCollSet == NULL)
        return C_ucDefaultCollComputeFrequency;
    return p_stCollSet->ucCollComputeFrequency;
}

/* 0x181190 */
ubiU8 fn_ucCollSetGetCollComputeFrequencySO(HIE_tdstSuperObject *hCharacter)
{
    tdstCollSet *p_stCollSet = hCharacter != NULL ? M_hEngineObject(hCharacter)->h_CollSet : NULL;

    if (p_stCollSet == NULL)
        return C_ucDefaultCollComputeFrequency;
    return p_stCollSet->ucCollComputeFrequency;
}

/* 0x1812a0 */
void fn_vCollSetSetCollComputeFrequency(tdstCollSet *p_stCollSet, ubiU8 ucFrequency)
{
    p_stCollSet->ucCollComputeFrequency = ucFrequency;
}

/* ---- Collisionneurs ---- | EN: ---- Colliders ---- */

/* 0x181f70 */
ubiU8 fn_ucCollSetGetColliderPriority(tdstCollSet *p_stCollSet)
{
    return p_stCollSet->ucColliderPriority;
}

/* 0x181d50 */
void fn_vCollSetSetColliderPriority(tdstCollSet *p_stCollSet, ubiU8 ucPriority)
{
    p_stCollSet->ucColliderPriority = ucPriority;
}

/* 0x181f20 */
ubiU8 fn_ucCollSetGetColliderType(tdstCollSet *p_stCollSet)
{
    return p_stCollSet->ucColliderType;
}

/* 0x181d00 */
void fn_vCollSetSetColliderType(tdstCollSet *p_stCollSet, ubiU8 ucType)
{
    p_stCollSet->ucColliderType = ucType;
}

/* 0x181eb0 — acteur collisionneur d'indice wIndex (nul hors de [0, 2[ ; indice comparé non signé)
 * EN: collider actor of index wIndex (null outside [0, 2[; index compared unsigned) */
HIE_tdstSuperObject *fn_stCollSetGetColliderActor(tdstCollSet *p_stCollSet, ubiS16 wIndex)
{
    if ((ubiU16)wIndex >= C_lNbColliders)
        return NULL;
    return p_stCollSet->a_hColliderActors[wIndex];
}

/* 0x181e10 — vecteur collisionneur d'indice wIndex (nul hors de [0, 2[)
 * EN: collider vector of index wIndex (null outside [0, 2[) */
MTH3D_tdstVector fn_stCollSetGetColliderVector(tdstCollSet *p_stCollSet, ubiS16 wIndex)
{
    MTH3D_tdstVector stNull = { 0.0f, 0.0f, 0.0f };
    MTH3D_tdstVector *p_stSrc;
    MTH3D_tdstVector stResult;

    p_stSrc = (ubiU16)wIndex < C_lNbColliders ? &p_stCollSet->a_stColliderVectors[wIndex] : &stNull;
    R3_CopyWord(&stResult.xX, &p_stSrc->xX);
    R3_CopyWord(&stResult.xY, &p_stSrc->xY);
    R3_CopyWord(&stResult.xZ, &p_stSrc->xZ);
    return stResult;
}

/* 0x181da0 — réel collisionneur d'indice wIndex (0 hors de [0, 2[)
 * EN: collider float of index wIndex (0 outside [0, 2[) */
MTH_tdxReal fn_xCollSetGetColliderReal(tdstCollSet *p_stCollSet, ubiS16 wIndex)
{
    if ((ubiU16)wIndex >= C_lNbColliders)
        return 0.0f;
    return p_stCollSet->a_xColliderReals[wIndex];
}

/* 0x181bf0 */
void fn_vCollSetSetColliderActor(tdstCollSet *p_stCollSet, ubiS16 wIndex, HIE_tdstSuperObject *hActor)
{
    if (wIndex < 0 || wIndex >= C_lNbColliders)
        return;
    p_stCollSet->a_hColliderActors[wIndex] = hActor;
}

/* 0x181c70 */
void fn_vCollSetSetColliderVector(tdstCollSet *p_stCollSet, ubiS16 wIndex, MTH3D_tdstVector *p_stVector)
{
    if (wIndex < 0 || wIndex >= C_lNbColliders)
        return;
    p_stCollSet->a_stColliderVectors[wIndex].xX = p_stVector->xX;
    p_stCollSet->a_stColliderVectors[wIndex].xY = p_stVector->xY;
    p_stCollSet->a_stColliderVectors[wIndex].xZ = p_stVector->xZ;
}

/* 0x181b80 */
void fn_vCollSetSetColliderReal(tdstCollSet *p_stCollSet, ubiS16 wIndex, MTH_tdxReal xValue)
{
    if (wIndex < 0 || wIndex >= C_lNbColliders)
        return;
    p_stCollSet->a_xColliderReals[wIndex] = xValue;
}

/* ---- Activations courantes des zones ---- | EN: ---- Current zone activations ---- */

/* 0x180ef0 — activation courante des zones du type donné (nul pour un type inconnu)
 * EN: current activation of the zones of the given type (null for an unknown type) */
tdstZoneSet *fn_hGetCurrentZoneSetOfType(ubiU8 ucType, tdstCollSet *p_stCollSet)
{
    switch (ucType) {
    case C_ucType_Zdd:
        return p_stCollSet->hZddCurrentActivation;
    case C_ucType_Zdm:
        return p_stCollSet->hZdmCurrentActivation;
    case C_ucType_Zde:
        return p_stCollSet->hZdeCurrentActivation;
    case C_ucType_Zdr:
        return p_stCollSet->hZdrCurrentActivation;
    default:
        return NULL;
    }
}

/* 0x180f90 */
void fn_vSetCurrentZoneSetOfType(ubiU8 ucType, tdstCollSet *p_stCollSet, tdstZoneSet *hZoneSet)
{
    switch (ucType) {
    case C_ucType_Zdd:
        p_stCollSet->hZddCurrentActivation = hZoneSet;
        break;
    case C_ucType_Zdm:
        p_stCollSet->hZdmCurrentActivation = hZoneSet;
        break;
    case C_ucType_Zde:
        p_stCollSet->hZdeCurrentActivation = hZoneSet;
        break;
    case C_ucType_Zdr:
        p_stCollSet->hZdrCurrentActivation = hZoneSet;
        break;
    }
}

/* ---- Allocation ---- */

/* 0x1823e0 — alloue un ensemble de collision vide (fréquence de calcul 1)
 * EN: allocates an empty collision set (computation frequency 1) */
tdstCollSet *fn_h_CollSetRealAlloc(void)
{
    tdstCollSet *p_stCollSet = (tdstCollSet *)HMU_fn_p_vMalloc(sizeof(tdstCollSet), 0);

    p_stCollSet->ucCharacterPriority = 0;
    p_stCollSet->hZddList = NULL;
    p_stCollSet->hZdeList = NULL;
    p_stCollSet->hZdmList = NULL;
    p_stCollSet->hZdrList = NULL;
    p_stCollSet->hZddActivationList = NULL;
    p_stCollSet->hZdeActivationList = NULL;
    p_stCollSet->hZdmActivationList = NULL;
    p_stCollSet->hZdrActivationList = NULL;
    p_stCollSet->ucColliderPriority = 0;
    p_stCollSet->ulFBZddPriviligedZones = 0;
    p_stCollSet->ulFBZdePriviligedZones = 0;
    p_stCollSet->ulFBZdmPriviligedZones = 0;
    p_stCollSet->ulFBZdrPriviligedZones = 0;
    p_stCollSet->ucCollComputeFrequency = C_ucDefaultCollComputeFrequency;
    return p_stCollSet;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
tdstA3dChannel *A3D_g_p_stChannels;   /* données+0x20f398 */
tdstA3dDeformation *A3D_g_p_stDeformations;   /* données+0x20f380 */
tdstA3dFrame *A3D_g_p_stFrames;   /* données+0x20f39c */
tdstA3dGeneral *A3D_g_p_stGeneral;   /* données+0x20f3b0 */
tdstA3dHierarchy *A3D_g_p_stHierarchies;   /* données+0x20f3a4 */
tdstA3dKeyFrame *A3D_g_p_stKeyFrames;   /* données+0x20f38c */
tdstA3dNTTO *A3D_g_p_stNTTO;   /* données+0x20f3a0 */
tdstA3dQuaternion *A3D_g_p_stQuaternions;   /* données+0x20f3a8 */
MTH3D_tdstVector *A3D_g_p_stVectors;   /* données+0x20f3ac */
ubiU32 *A3D_g_p_ulChannelKeyFrames;   /* données+0x20f390 */
ubiU16 *A3D_g_p_uwChannelNTTO;   /* données+0x20f394 */
#endif /* R3_NATIVE */
