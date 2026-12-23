/*
 * proc_mecanique.c — procédures de l'IA sur les zones de collision, les fréquences de calcul, l'ombre et la
 * mécanique (dynamique) d'un personnage.
 * EN: proc_mecanique.c — AI procedures on collision zones, computation frequencies, the shadow and the
 * mechanics (dynamics) of a character.
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"

#define AI_C_uwErmProcedureNotFound2 40       /* erreur de l'IA : identifiant de procédure inattendu (supposé)
                                               * EN: AI error: unexpected procedure identifier (assumed) */

#define AI_C_ulSOFlagNoZDR 0x1u               /* drapeau du super-objet : zones ZDR désactivées (supposé)
                                               * EN: superobject flag: ZDR zones disabled (assumed) */
#define AI_C_eProcCollFrequency 371
#define AI_C_eProcBrainFrequency 372
#define AI_C_eProcLightFrequency 373
#define AI_C_eProcNoCollMap 365
#define AI_C_eProcNoCollProjectile 366
#define AI_C_eProcNoCollSecondaryChar 367
#define AI_C_eProcNoCollMainChar 368
#define AI_C_eProcNoCollOtherSectors 369
#define AI_C_eProcNoCollZdeProjectile 370
#define AI_C_eProcPrivilegeFirst 352          /* 352..363 : type de zone (rang modulo 4), mode (1, 2, 0)
                                               * EN: 352..363: zone type (rank modulo 4), mode (1, 2, 0) */
#define AI_C_lPrivilegeNbProcs 12
#define AI_C_eProcShadowCustomBit 349
#define AI_C_eProcShadowHeight 350
#define AI_C_eProcShadowDeformation 351
#define AI_C_ulCustomBitShadow 0x100u         /* bit des « custom bits » : ombre (supposé)
                                               * EN: bit of the "custom bits": shadow (assumed) */
#define AI_C_eProcMechanic3RealA 319
#define AI_C_eProcMechanic3RealB 320
#define AI_C_ulDynamicsFlag3RealA 0x1000u     /* drapeau de la mécanique posé avec les trois réels de 319 (supposé)
                                               * EN: mechanics flag set with the three floats of 319 (assumed) */
#define AI_C_eProcResetLastCollided 259
#define AI_C_eProcResetDNMReport 260
#define AI_C_eProcMechanicListAddVector 307


/* Mécanique du personnage, NULL s'il n'en a pas | EN: Mechanics of the character, NULL if it has none */
static DNM_stDynamics *fn_p_stGetPersoDynamics(HIE_tdstSuperObject *hPerso)
{
    void *p_stDynam = M_hEngineObject(hPerso)->h_Dynam;

    if (p_stDynam == NULL)
        return NULL;
    return fn_p_stDynamGetDynamics(p_stDynam);
}

/* 0x5e740 — zones ZDR actives (argument non nul) ou non | EN: ZDR zones active (non-zero argument) or not */
tdstNodeInterpret *fn_p_stActivationZDR(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, p_stNode[-1].lParam);

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (stParam.uParam.lValue != 0)
        hPerso->ulFlags &= ~AI_C_ulSOFlagNoZDR;
    else
        hPerso->ulFlags |= AI_C_ulSOFlagNoZDR;
    return p_stNode;
}

/* 0x5e830 — fréquences de calcul : collisions (371), intelligence (372), éclairage (373)
 * EN: computation frequencies: collisions (371), intelligence (372), lighting (373) */
tdstNodeInterpret *fn_p_stSetComputationFrequency(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    ubiU8 ucFrequency;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucFrequency = (ubiU8)stParam.uParam.lValue;
    switch (eProcId) {
    case AI_C_eProcBrainFrequency:
        fn_v3dDataSetBrainComputationFrequency(M_hEngineObject(hPerso)->h_3dData, ucFrequency);
        break;
    case AI_C_eProcCollFrequency:
        fn_vCollSetSetCollComputeFrequency(M_hEngineObject(hPerso)->h_CollSet, ucFrequency);
        break;
    case AI_C_eProcLightFrequency:
        fn_v3dDataSetLightComputationFrequency(M_hEngineObject(hPerso)->h_3dData, ucFrequency);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound2, NULL);
        break;
    }
    return p_stNode;
}

/* 0x5e980 — absence de collision avec la carte, les projectiles, les personnages… (365..370)
 * EN: no collision with the map, projectiles, characters… (365..370) */
tdstNodeInterpret *fn_p_stSetCollSetCollisionFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    void *p_stCollSet = AI_fn_p_vReadNow((void *const *)&M_hEngineObject(hPerso)->h_CollSet);   /* lu avant le test
                                                                                                 * EN: read before the test */
    ubiU8 ucValue;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucValue = (ubiU8)stParam.uParam.lValue;
    switch (eProcId) {
    case AI_C_eProcNoCollMap:
        fn_vCollSetSetCharacterNoCollisionWithMap(p_stCollSet, ucValue);
        break;
    case AI_C_eProcNoCollSecondaryChar:
        fn_vCollSetSetCharacterNoCollisionWithSecondaryCharacter(p_stCollSet, ucValue);
        break;
    case AI_C_eProcNoCollMainChar:
        fn_vCollSetSetCharacterNoCollisionWithMainCharacter(p_stCollSet, ucValue);
        break;
    case AI_C_eProcNoCollOtherSectors:
        fn_vCollSetSetCharacterNoCollisionWithOtherSectors(p_stCollSet, ucValue);
        break;
    case AI_C_eProcNoCollProjectile:
        fn_vCollSetSetCharacterNoCollisionWithProjectile(p_stCollSet, ucValue);
        break;
    case AI_C_eProcNoCollZdeProjectile:
        fn_vCollSetSetCharacterNoCollisionZdeWithProjectile(p_stCollSet, ucValue);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound2, NULL);
        break;
    }
    return p_stNode;
}

/* 0x5eaf0 — zone d'activation privilégiée (argument : numéro à partir de 1) ; le rang de la procédure dans
 * 352..363 donne le type de zone (modulo 4) et le mode (1, 2 puis 0 par groupe de quatre)
 * EN: preferred activation zone (argument: number from 1); the rank of the procedure in 352..363 gives the
 * zone type (modulo 4) and the mode (1, 2 then 0 per group of four) */
tdstNodeInterpret *fn_p_stSetPrivilegeActivationZDx(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    static const ubiU8 a_ucMode[AI_C_lPrivilegeNbProcs / 4] = {1, 2, 0};
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    void *p_stCollSet = AI_fn_p_vReadNow((void *const *)&M_hEngineObject(hPerso)->h_CollSet);   /* lu avant le test
                                                                                                 * EN: read before the test */
    ubiU32 ulCase;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulCase = (ubiU32)(eProcId - AI_C_eProcPrivilegeFirst);
    if (ulCase >= AI_C_lPrivilegeNbProcs) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound2, NULL);
        return p_stNode;
    }
    CS_fn_vSetPrivilegedActivationZone((ubiU8)(ulCase & 3), p_stCollSet, (ubiS16)(stParam.uParam.lValue - 1),
                                       a_ucMode[ulCase / 4]);
    return p_stNode;
}

/* 0x5ed60 — ombre : bit des « custom bits » (349), hauteur (350), vecteur de déformation (351)
 * EN: shadow: bit of the "custom bits" (349), height (350), deformation vector (351) */
tdstNodeInterpret *fn_p_stShadow(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    tdstStandardGame *p_stStdGame;
    tdst3dData *p_st3dData;
    ubiU32 ulCustomBits;

    switch (eProcId) {
    case AI_C_eProcShadowCustomBit:
        /* « custom bits » lus avant l'évaluation | EN: "custom bits" read before the evaluation */
        p_stStdGame = M_hEngineObject(hPerso)->h_StandardGame;
        ulCustomBits = p_stStdGame->ulCustomBits;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (stParam.uParam.lValue != 0)
            p_stStdGame->ulCustomBits = ulCustomBits | AI_C_ulCustomBitShadow;
        else
            p_stStdGame->ulCustomBits = ulCustomBits & ~AI_C_ulCustomBitShadow;
        break;
    case AI_C_eProcShadowHeight:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        M_hEngineObject(hPerso)->h_3dData->xSHWHeight = stParam.uParam.xValue;
        break;
    case AI_C_eProcShadowDeformation:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_st3dData = M_hEngineObject(hPerso)->h_3dData;
        R3_CopyWord(&p_st3dData->stSHWDeformationVector.xX, &stParam.uParam.stVector.xX);
        p_st3dData = M_hEngineObject(hPerso)->h_3dData;
        R3_CopyWord(&p_st3dData->stSHWDeformationVector.xY, &stParam.uParam.stVector.xY);
        p_st3dData = M_hEngineObject(hPerso)->h_3dData;
        R3_CopyWord(&p_st3dData->stSHWDeformationVector.xZ, &stParam.uParam.stVector.xZ);
        break;
    }
    return p_stNode;
}

/* 0x5ef00 — limite de vitesse en escalade (réel ; le personnage de l'ultra-opérateur est consommé, sans usage)
 * EN: climbing speed limit (float; the ultra-operator's character is consumed, unused) */
tdstNodeInterpret *fn_p_SetMechanicClimbSpeedLimit(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};

    (void)AI_fn_hGetProcedurePerso(hSO, p_stNode[-1].lParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    MEC_g_xClimbSpeedLimit = stParam.uParam.xValue;
    return p_stNode;
}

/* 0x5efd0 — trois réels de la mécanique (319 : vecteur +0x48 et drapeau 0x1000 ; 320 : vecteur +0x160)
 * EN: three floats of the mechanics (319: vector +0x48 and flag 0x1000; 320: vector +0x160) */
tdstNodeInterpret *fn_p_SetMechanic3Real(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    DNM_stDynamics *p_stDynamics = fn_p_stGetPersoDynamics(AI_fn_hGetProcedurePerso(hSO, eProcId));
    MTH_tdxReal xA, xB;

    if (p_stDynamics == NULL)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xA = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xB = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == AI_C_eProcMechanic3RealA) {
        p_stDynamics->m_stScale.xX = xA;
        p_stDynamics->m_stScale.xY = xB;
        p_stDynamics->m_stScale.xZ = stParam.uParam.xValue;
        p_stDynamics->ulEndFlags |= AI_C_ulDynamicsFlag3RealA;
    } else if (eProcId == AI_C_eProcMechanic3RealB) {
        p_stDynamics->m_xSlideFactorX = xA;
        p_stDynamics->m_xSlideFactorY = xB;
        p_stDynamics->m_xSlideFactorZ = stParam.uParam.xValue;
    }
    return p_stNode;
}

/* 0x5f150 — oublie le dernier personnage percuté (259, acteurs seulement) ou le rapport de la mécanique (260)
 * EN: forgets the last character bumped into (259, actors only) or the mechanics report (260) */
tdstNodeInterpret *fn_p_stResetLastCollisionActor(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    ubiU32 *p_ulReport;

    if (eProcId == AI_C_eProcResetLastCollided) {
        if (M_hEngineObject(hPerso)->h_StandardGame != NULL)
            fn_vSuperObjectSetLastCollidedCharacter(hPerso, NULL);
    } else if (eProcId == AI_C_eProcResetDNMReport) {
        p_ulReport = (ubiU32 *)fn_pstGetDNMReport(hPerso);
        if (p_ulReport != NULL)
            p_ulReport[1] = 0;               /* +0x04 */
    }
    return p_stNode;
}

/* 0x5f260 — ajoute un vecteur au vecteur +0x17c de la mécanique de chaque personnage d'une liste (307) ; arrêt
 * au premier personnage sans mécanique
 * EN: adds a vector to vector +0x17c of the mechanics of each character of a list (307); stops at the first
 * character without mechanics */
tdstNodeInterpret *fn_p_SetMechanicListParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstList *p_stList;
    ubiU32 i, ulNb;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stList = (tdstList *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId != AI_C_eProcMechanicListAddVector)
        return p_stNode;
    ulNb = p_stList->ucNbElements;
    for (i = 0; i < ulNb; i++) {
        HIE_tdstSuperObject *hPerso = fn_p_stGetPersoInList(p_stList, (ubiU8)i);
        void *p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
        void *p_stTest = fn_p_stDynamGetDynamics(p_stDynam);
        DNM_stDynamics *p_stDynamics;
        MTH3D_tdstVector stSum;

        if (p_stDynam == NULL || p_stTest == NULL)
            return p_stNode;
        p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
        stSum.xX = p_stDynamics->m_stStreamSpeed.xX + stParam.uParam.stVector.xX;
        stSum.xY = p_stDynamics->m_stStreamSpeed.xY + stParam.uParam.stVector.xY;
        stSum.xZ = p_stDynamics->m_stStreamSpeed.xZ + stParam.uParam.stVector.xZ;
        R3_CopyWord(&p_stDynamics->m_stStreamSpeed.xX, &stSum.xX);
        R3_CopyWord(&p_stDynamics->m_stStreamSpeed.xY, &stSum.xY);
        R3_CopyWord(&p_stDynamics->m_stStreamSpeed.xZ, &stSum.xZ);
    }
    return p_stNode;
}

/* Procédures de vitesse de la mécanique : nombre de réels lus et première composante écrite (x, y, z, x et
 * y, ou les trois), vecteur visé, drapeaux effacés puis posés
 * EN: Mechanics speed procedures: number of floats read and first component written (x, y, z, x and y, or all
 * three), target vector, flags cleared then set */
typedef struct AI_tdstSpeedProc_ {
    ubiU8 bValid;
    ubiU8 ucNbValues;
    ubiU8 ucFirst;                            /* 0 : x, 1 : y, 2 : z */
    ubiU16 uwOffset;                          /* vecteur visé dans DNM_stDynamics
                                               * EN: target vector in DNM_stDynamics */
    ubiU32 ulClear;
    ubiU32 ulSet;
} AI_tdstSpeedProc_;

#define AI_C_eProcSpeedRealFirst 195          /* 195..326 */
#define AI_C_lSpeedRealNbProcs 132
#define AI_C_eProcSpeedEndFlag 326            /* efface le drapeau 0x400000 des seconds drapeaux
                                               * EN: clears flag 0x400000 of the second flags */
#define AI_C_ulDynamicsEndFlagSpeed 0x400000u

#define M_SPEED(nb, first, field, clear, set) \
    {1, nb, first, (ubiU16)__builtin_offsetof(DNM_stDynamics, field), clear, set}
/* série de cinq : x, y, z, x et y, x y et z | EN: series of five: x, y, z, x and y, x y and z */
#define M_SPEED5(first, field, clear, set, x, y, z) \
    [first - AI_C_eProcSpeedRealFirst] = M_SPEED(1, 0, field, clear, (set) | (x)), \
    [first + 1 - AI_C_eProcSpeedRealFirst] = M_SPEED(1, 1, field, clear, (set) | (y)), \
    [first + 2 - AI_C_eProcSpeedRealFirst] = M_SPEED(1, 2, field, clear, (set) | (z)), \
    [first + 3 - AI_C_eProcSpeedRealFirst] = M_SPEED(2, 0, field, clear, (set) | (x) | (y)), \
    [first + 4 - AI_C_eProcSpeedRealFirst] = M_SPEED(3, 0, field, clear, (set) | (x) | (y) | (z))

static const AI_tdstSpeedProc_ AI_a_stSpeedRealProcs[AI_C_lSpeedRealNbProcs] = {
    M_SPEED5(195, m_stImposeSpeed, 0x4000u, 0, 0x20000u, 0x40000u, 0x80000u),
    M_SPEED5(201, m_stImposeSpeed, 0, 0x4000u, 0x20000u, 0x40000u, 0x80000u),
    M_SPEED5(207, m_stProposeSpeed, 0x8000u, 0, 0x100000u, 0x200000u, 0x400000u),
    M_SPEED5(213, m_stProposeSpeed, 0, 0x8000u, 0x100000u, 0x200000u, 0x400000u),
    M_SPEED5(221, m_stAddSpeed, 0x10000u, 0, 0x800000u, 0x1000000u, 0x2000000u),
    M_SPEED5(227, m_stImposeSpeed, 0, 0x10000u, 0x800000u, 0x1000000u, 0x2000000u),   /* (sic : vecteur +0x24)
                                                                                       * EN: (sic: vector +0x24) */
    [309 - AI_C_eProcSpeedRealFirst] = M_SPEED(1, 0, m_stLimit, 0, 0x4000000u),
    [310 - AI_C_eProcSpeedRealFirst] = M_SPEED(1, 1, m_stLimit, 0, 0x8000000u),
    [311 - AI_C_eProcSpeedRealFirst] = M_SPEED(1, 2, m_stLimit, 0, 0x10000000u),
    [312 - AI_C_eProcSpeedRealFirst] = M_SPEED(3, 0, m_stLimit, 0, 0x1c000000u),
    [313 - AI_C_eProcSpeedRealFirst] = M_SPEED(0, 0, m_stLimit, 0x4000000u, 0),
    [314 - AI_C_eProcSpeedRealFirst] = M_SPEED(0, 0, m_stLimit, 0x8000000u, 0),
    [315 - AI_C_eProcSpeedRealFirst] = M_SPEED(0, 0, m_stLimit, 0x10000000u, 0),
    [316 - AI_C_eProcSpeedRealFirst] = M_SPEED(0, 0, m_stLimit, 0x1c000000u, 0),
};

/* Procédures de vitesse par vecteur (194, 200, 206, 212, 220, 226, 308)
 * EN: Speed procedures by vector (194, 200, 206, 212, 220, 226, 308) */
static const struct {
    ubiS32 eProcId;
    AI_tdstSpeedProc_ stProc;
} AI_a_stSpeedVectorProcs[] = {
    {194, M_SPEED(3, 0, m_stImposeSpeed, 0x4000u, 0xe0000u)},
    {200, M_SPEED(3, 0, m_stImposeSpeed, 0, 0x4000u | 0xe0000u)},
    {206, M_SPEED(3, 0, m_stProposeSpeed, 0x8000u, 0x700000u)},
    {212, M_SPEED(3, 0, m_stProposeSpeed, 0, 0x8000u | 0x700000u)},
    {220, M_SPEED(3, 0, m_stAddSpeed, 0x10000u, 0x3800000u)},
    {226, M_SPEED(3, 0, m_stAddSpeed, 0, 0x10000u | 0x3800000u)},
    {308, M_SPEED(3, 0, m_stLimit, 0, 0x1c000000u)},
};

/* 0x5fa10 — vitesses de la mécanique : un à trois réels rangés dans un vecteur, drapeaux associés ;
 * 313..316 et 326 effacent des drapeaux
 * EN: mechanics speeds: one to three floats stored in a vector, associated flags; 313..316 and 326 clear flags */
tdstNodeInterpret *fn_p_SetMechanicSpeedReal(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    DNM_stDynamics *p_stDynamics = fn_p_stGetPersoDynamics(AI_fn_hGetProcedurePerso(hSO, eProcId));
    const AI_tdstSpeedProc_ *p_stProc;
    MTH_tdxReal a_xValues[3], *p_xDest;
    ubiU32 ulCase = (ubiU32)(eProcId - AI_C_eProcSpeedRealFirst);
    ubiU8 i;

    if (p_stDynamics == NULL || ulCase >= AI_C_lSpeedRealNbProcs)
        return p_stNode;
    if (eProcId == AI_C_eProcSpeedEndFlag) {
        p_stDynamics->ulEndFlags &= ~AI_C_ulDynamicsEndFlagSpeed;
        return p_stNode;
    }
    p_stProc = &AI_a_stSpeedRealProcs[ulCase];
    if (!p_stProc->bValid)
        return p_stNode;
    for (i = 0; i < p_stProc->ucNbValues; i++) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        a_xValues[i] = stParam.uParam.xValue;
    }
    p_stDynamics->ulFlags = (p_stDynamics->ulFlags & ~p_stProc->ulClear) | p_stProc->ulSet;
    p_xDest = (MTH_tdxReal *)((ubiU8 *)p_stDynamics + p_stProc->uwOffset) + p_stProc->ucFirst;
    for (i = 0; i < p_stProc->ucNbValues; i++)
        p_xDest[i] = a_xValues[i];
    return p_stNode;
}

/* 0x603a0 — vitesse de la mécanique donnée par un vecteur (copié mot à mot), drapeaux associés
 * EN: mechanics speed given by a vector (copied word by word), associated flags */
tdstNodeInterpret *fn_p_SetMechanicSpeedVector(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    DNM_stDynamics *p_stDynamics;
    MTH3D_tdstVector *p_stDest;
    ubiU32 i;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stDynamics = fn_p_stGetPersoDynamics(hPerso);
    if (p_stDynamics == NULL)
        return p_stNode;
    for (i = 0; i < sizeof(AI_a_stSpeedVectorProcs) / sizeof(AI_a_stSpeedVectorProcs[0]); i++) {
        const AI_tdstSpeedProc_ *p_stProc = &AI_a_stSpeedVectorProcs[i].stProc;

        if (AI_a_stSpeedVectorProcs[i].eProcId != eProcId)
            continue;
        p_stDynamics->ulFlags = (p_stDynamics->ulFlags & ~p_stProc->ulClear) | p_stProc->ulSet;
        p_stDest = (MTH3D_tdstVector *)((ubiU8 *)p_stDynamics + p_stProc->uwOffset);
        R3_CopyWord(&p_stDest->xX, &stParam.uParam.stVector.xX);
        R3_CopyWord(&p_stDest->xY, &stParam.uParam.stVector.xY);
        R3_CopyWord(&p_stDest->xZ, &stParam.uParam.stVector.xZ);
        break;
    }
    return p_stNode;
}

#define AI_C_eProcFatherLink 329              /* argument nul : père inchangé ; sinon nouveau père (plate-forme)
                                               * EN: null argument: parent unchanged; otherwise new parent (platform) */
#define AI_C_eProcFatherUnlink 330
#define AI_C_eProcListChildActors 331         /* liste des acteurs fils | EN: list of child actors */
#define AI_C_eProcPlatformLink 317
#define AI_C_eProcPlatformUnlink 318
#define AI_C_eProcSPOFlagSelf 340
#define AI_C_eProcSPOFlagSelfAndChildren 341
#define AI_C_lIdCardTypePlatform 1            /* type de carte d'identité de la mécanique : plate-forme (supposé)
                                               * EN: type of the mechanics identity card: platform (assumed) */

/* La mécanique a-t-elle une carte d'identité de type plate-forme ?
 * EN: Do the mechanics have a platform-type identity card? */
static ubiU8 fn_bIsPlatformMechanics(DNM_stDynamics *p_stDynamics)
{
    void *p_stIdCard = p_stDynamics->m_pCurrentIdCard;

    return p_stIdCard != NULL && DNM_fn_eIdentityCardGetType(p_stIdCard) == AI_C_lIdCardTypePlatform;
}

/* 0x5f3d0 — lien hiérarchique : rattache le personnage à un nouveau père (329, par la mécanique s'il s'agit
 * d'une plate-forme), le détache (330), ou range ses fils acteurs dans une liste (331)
 * EN: hierarchical link: attaches the character to a new parent (329, through the mechanics if it is a
 * platform), detaches it (330), or stores its child actors in a list (331) */
tdstNodeInterpret *fn_p_HierFatherLink(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    DNM_stDynamics *p_stDynamics = fn_p_stGetPersoDynamics(hPerso);
    HIE_tdstSuperObject *hFather, *hChild;
    tdstList *p_stList;

    switch (eProcId) {
    case AI_C_eProcFatherLink:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (stParam.uParam.lValue == 0) {
            ubiU8 bPlatform = (ubiU8)fn_bStandardGameIsAPlatform(hPerso);

            HIE_fn_vChangeFather(hPerso, hPerso->hFather, bPlatform);
            break;
        }
        hFather = AI_fn_hGetParamSuperObject(&stParam);
        if (p_stDynamics != NULL && fn_bIsPlatformMechanics(p_stDynamics))
            MEC_fn_vForcePlatformLink(p_stDynamics, hPerso, hFather);
        else
            HIE_fn_vChangeFather(hPerso, hFather, 0);
        break;
    case AI_C_eProcFatherUnlink:
        if (p_stDynamics != NULL && fn_bIsPlatformMechanics(p_stDynamics))
            MEC_fn_vFreePlatformLink(p_stDynamics, hPerso);
        else
            fn_vReputCharacterSuperObjectAtTheWorld(hPerso);
        break;
    case AI_C_eProcListChildActors:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stList = (tdstList *)stParam.uParam.pValue;
        p_stList->ucNbElements = 0;
        if (p_stList->ucMaxElements == 0)
            break;
        for (hChild = hPerso->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
            if (hChild->ulTypeOfLinkedObject != HIE_C_ulActor)
                continue;
            fn_vPutInList(p_stList, hChild);
            if (p_stList->ucNbElements == p_stList->ucMaxElements)
                break;
        }
        break;
    }
    return p_stNode;
}

/* 0x5f640 — lien de plate-forme par la mécanique : avec un acteur (317) ou libéré (318)
 * EN: platform link through the mechanics: with an actor (317) or released (318) */
tdstNodeInterpret *fn_p_PlatformLink(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    DNM_stDynamics *p_stDynamics = fn_p_stGetPersoDynamics(hPerso);

    if (p_stDynamics == NULL)
        return p_stNode;
    if (eProcId == AI_C_eProcPlatformLink) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        MEC_fn_vForcePlatformLink(p_stDynamics, hPerso, AI_fn_hGetParamSuperObject(&stParam));
    } else if (eProcId == AI_C_eProcPlatformUnlink) {
        MEC_fn_vFreePlatformLink(p_stDynamics, hPerso);
    }
    return p_stNode;
}

/* 0x5f780 — bit n° des drapeaux du super-objet du personnage (arguments : bit, valeur) ; le personnage est
 * mémorisé dans AI_g_hLastSpoFlagPerso
 * EN: bit no. of the flags of the character's superobject (arguments: bit, value); the character is stored in
 * AI_g_hLastSpoFlagPerso */
tdstNodeInterpret *fn_p_stChangeActorSpoFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, p_stNode[-1].lParam);
    ubiU32 ulBit;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulBit = AI_fn_ulShiftLeft(1, stParam.uParam.lValue);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    AI_g_hLastSpoFlagPerso = hPerso;
    if (stParam.uParam.lValue != 0)
        hPerso->ulFlags |= ulBit;
    else
        hPerso->ulFlags &= ~ulBit;
    return p_stNode;
}

/* 0x5f890 — bit n° des drapeaux d'un super-objet (340) ou de lui et de ses fils directs (341) ; arguments :
 * super-objet, bit, valeur
 * EN: bit no. of the flags of a superobject (340) or of it and its direct children (341); arguments:
 * superobject, bit, value */
tdstNodeInterpret *fn_SPO_p_stChangeFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hTarget, *hChild;
    ubiS32 lBit;
    ubiU32 ulBit;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hTarget = stParam.uParam.hSuperObject;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lBit = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId != AI_C_eProcSPOFlagSelf && eProcId != AI_C_eProcSPOFlagSelfAndChildren)
        return p_stNode;
    ulBit = AI_fn_ulShiftLeft(1, lBit);
    if (eProcId == AI_C_eProcSPOFlagSelfAndChildren) {
        for (hChild = hTarget->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
            if (stParam.uParam.lValue != 0)
                hChild->ulFlags |= ulBit;
            else
                hChild->ulFlags &= ~ulBit;
        }
    }
    if (stParam.uParam.lValue != 0)
        hTarget->ulFlags |= ulBit;
    else
        hTarget->ulFlags &= ~ulBit;
    return p_stNode;
}

#define AI_C_eProcMechVectorPositive 302      /* composantes strictement positives du vecteur reprises
                                               * EN: strictly positive components of the vector taken over */
#define AI_C_eProcMechVectorSet 304
#define AI_C_eProcMechVectorAdd 306
#define AI_C_eProcMech3RealParam 298
#define AI_C_eProcLightIntensity 339
#define AI_C_eProcMechOptionFirst 272         /* 272..290 */
#define AI_C_lMechOptionNbProcs 19
#define AI_C_eProcMechOptionCopy 273          /* posée : recopie aussi le vecteur +0x100 en +0x1a0
                                               * EN: set: also copies vector +0x100 to +0x1a0 */

/* 0x60620 — vecteurs de la mécanique : composantes positives (302), valeur (304), ajout (306)
 * EN: mechanics vectors: positive components (302), value (304), add (306) */
tdstNodeInterpret *fn_p_SetMechanicVectorParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    DNM_stDynamics *p_stDynamics;
    MTH3D_tdstVector stValue;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stDynamics = fn_p_stGetPersoDynamics(hPerso);
    if (p_stDynamics == NULL)
        return p_stNode;
    switch (eProcId) {
    case AI_C_eProcMechVectorPositive:
        stValue = p_stDynamics->m_stMaxSpeed;
        if (stParam.uParam.stVector.xX > 0.0f)
            stValue.xX = stParam.uParam.stVector.xX;
        if (stParam.uParam.stVector.xY > 0.0f)
            stValue.xY = stParam.uParam.stVector.xY;
        if (stParam.uParam.stVector.xZ > 0.0f)
            stValue.xZ = stParam.uParam.stVector.xZ;
        R3_CopyWord(&p_stDynamics->m_stMaxSpeed.xX, &stValue.xX);
        R3_CopyWord(&p_stDynamics->m_stMaxSpeed.xY, &stValue.xY);
        R3_CopyWord(&p_stDynamics->m_stMaxSpeed.xZ, &stValue.xZ);
        break;
    case AI_C_eProcMechVectorSet:
        R3_CopyWord(&p_stDynamics->m_stStreamSpeed.xX, &stParam.uParam.stVector.xX);
        R3_CopyWord(&p_stDynamics->m_stStreamSpeed.xY, &stParam.uParam.stVector.xY);
        R3_CopyWord(&p_stDynamics->m_stStreamSpeed.xZ, &stParam.uParam.stVector.xZ);
        break;
    case AI_C_eProcMechVectorAdd:
        stValue.xX = p_stDynamics->m_stStreamSpeed.xX + stParam.uParam.stVector.xX;
        stValue.xY = p_stDynamics->m_stStreamSpeed.xY + stParam.uParam.stVector.xY;
        stValue.xZ = p_stDynamics->m_stStreamSpeed.xZ + stParam.uParam.stVector.xZ;
        R3_CopyWord(&p_stDynamics->m_stStreamSpeed.xX, &stValue.xX);
        R3_CopyWord(&p_stDynamics->m_stStreamSpeed.xY, &stValue.xY);
        R3_CopyWord(&p_stDynamics->m_stStreamSpeed.xZ, &stValue.xZ);
        break;
    }
    return p_stNode;
}

/* 0x60830 — trois réels de la mécanique (298 : vecteur +0x14c) ; les arguments sont évalués d'abord
 * EN: three floats of the mechanics (298: vector +0x14c); the arguments are evaluated first */
tdstNodeInterpret *fn_p_SetMechanic3RealParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    DNM_stDynamics *p_stDynamics;
    MTH_tdxReal xA, xB;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xA = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xB = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stDynamics = fn_p_stGetPersoDynamics(hPerso);
    if (p_stDynamics == NULL)
        return p_stNode;
    if (eProcId == AI_C_eProcMech3RealParam) {
        p_stDynamics->m_xInertiaX = xA;
        p_stDynamics->m_xInertiaY = xB;
        p_stDynamics->m_xInertiaZ = stParam.uParam.xValue;
    }
    return p_stNode;
}

/* 0x60bc0 — couleur de la lumière d'un acteur (339 ; arguments : acteur, rouge, vert, bleu, intensité)
 * EN: color of an actor's light (339; arguments: actor, red, green, blue, intensity) */
tdstNodeInterpret *fn_p_stChangeLigthIntensity(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    void *p_stMSLight;
    MTH_tdxReal xR, xG, xB;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stMSLight = ((tdstEngineObject *)stParam.uParam.hSuperObject)->h_MSLight;
    if (p_stMSLight == NULL || eProcId != AI_C_eProcLightIntensity)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xR = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xG = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xB = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vMSLightSetColorRGBA(p_stMSLight, xR * stParam.uParam.xValue, xG * stParam.uParam.xValue,
                            xB * stParam.uParam.xValue, 0.0f);
    return p_stNode;
}

/* Options de la mécanique : drapeau posé (argument non nul) ou effacé, dans les drapeaux ou les seconds
 * EN: Mechanics options: flag set (non-zero argument) or cleared, in the flags or the second ones */
static const struct {
    ubiU8 bEndFlags;
    ubiU32 ulBit;
} AI_a_stMechanicOptions[AI_C_lMechOptionNbProcs] = {
    {0, 0x1u}, {0, 0x2u}, {0, 0x4u}, {0, 0x8u}, {0, 0x10u}, {0, 0x40u}, {0, 0x20u},     /* 272..278 */
    {1, 0x100u}, {1, 0x200u}, {1, 0x100000u}, {1, 0x200000u}, {1, 0x4000000u},         /* 279..283 */
    {0, 0x80u}, {0, 0x100u}, {0, 0x200u}, {0, 0x400u}, {0, 0x800u}, {0, 0x1000u},       /* 284..289 */
    {0, 0x2000u},                                                                       /* 290 */
};

/* 0x60d20 — options de la mécanique (272..290) | EN: mechanics options (272..290) */
tdstNodeInterpret *fn_p_SetMechanicOption(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    DNM_stDynamics *p_stDynamics;
    ubiU32 ulCase = (ubiU32)(eProcId - AI_C_eProcMechOptionFirst);
    ubiU32 *p_ulFlags;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stDynamics = fn_p_stGetPersoDynamics(hPerso);
    if (p_stDynamics == NULL || ulCase >= AI_C_lMechOptionNbProcs)
        return p_stNode;
    p_ulFlags = AI_a_stMechanicOptions[ulCase].bEndFlags ? &p_stDynamics->ulEndFlags : &p_stDynamics->ulFlags;
    if (stParam.uParam.lValue != 0)
        *p_ulFlags |= AI_a_stMechanicOptions[ulCase].ulBit;
    else
        *p_ulFlags &= ~AI_a_stMechanicOptions[ulCase].ulBit;
    if (eProcId == AI_C_eProcMechOptionCopy && stParam.uParam.lValue != 0) {
        R3_CopyWord(&p_stDynamics->m_stCollisionTranslation.xX,
                    &p_stDynamics->m_stCurrentMatrix.stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&p_stDynamics->m_stCollisionTranslation.xY,
                    &p_stDynamics->m_stCurrentMatrix.stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&p_stDynamics->m_stCollisionTranslation.xZ,
                    &p_stDynamics->m_stCurrentMatrix.stTransformMatrix.stCol_3.xZ);
    }
    return p_stNode;
}

/* ---- Paramètres réels de la mécanique (lecture et écriture) ----
 * EN: ---- Float parameters of the mechanics (read and write) ---- */

#define AI_C_uwErmFunctionNotFound 39         /* erreur de l'IA : identifiant de fonction inattendu (supposé)
                                               * EN: AI error: unexpected function identifier (assumed) */
#define AI_C_xDegToRad 0.01745329238474369f
#define AI_C_ulEndFlagHanging 0x00400000u     /* bits posés par le paramètre « accrochage » (supposés)
                                               * EN: bits set by the "snapping" parameter (assumed) */
#define AI_C_ulFlagHanging 0x182u

extern MTH_tdxReal MEC_g_xMechanicParam327;
extern MTH_tdxReal MEC_g_xMechanicParam328;
void DNM_fn_vSetHangingLimit(DNM_stDynamics *p_stDyn, MTH_tdxReal xLimit);

/* Identifiants : procédures 291 à 328 (écriture), fonctions 313 à 331 (lecture)
 * EN: Identifiers: procedures 291 to 328 (write), functions 313 to 331 (read) */
#define AI_C_eProcMecGravity 291
#define AI_C_eProcMecSlide 292
#define AI_C_eProcMecRebound 293
#define AI_C_eProcMecSlopeAngle 294
#define AI_C_eProcMecInertiaX 295
#define AI_C_eProcMecInertiaY 296
#define AI_C_eProcMecInertiaZ 297
#define AI_C_eProcMecTiltIntensity 299
#define AI_C_eProcMecTiltInertia 300
#define AI_C_eProcMecTiltOrigin 301
#define AI_C_eProcMecStreamPriority 303
#define AI_C_eProcMecStreamFactor 305
#define AI_C_eProcMecSlideFactorX 321
#define AI_C_eProcMecSlideFactorY 322
#define AI_C_eProcMecSlideFactorZ 323
#define AI_C_eProcMecHangingLimit 325
#define AI_C_eProcMecGlobal327 327
#define AI_C_eProcMecGlobal328 328

#define AI_C_eFuncMecGravity 313
#define AI_C_eFuncMecSlide 314
#define AI_C_eFuncMecRebound 315
#define AI_C_eFuncMecSlope 316
#define AI_C_eFuncMecInertiaX 317
#define AI_C_eFuncMecInertiaY 318
#define AI_C_eFuncMecInertiaZ 319
#define AI_C_eFuncMecTiltIntensity 320
#define AI_C_eFuncMecTiltInertia 321
#define AI_C_eFuncMecTiltOrigin 322
#define AI_C_eFuncMecMaxSpeed 323
#define AI_C_eFuncMecStreamPriority 324
#define AI_C_eFuncMecStreamSpeed 325
#define AI_C_eFuncMecStreamFactor 326
#define AI_C_eFuncMecSlideFactorX 327
#define AI_C_eFuncMecSlideFactorY 328
#define AI_C_eFuncMecSlideFactorZ 329
#define AI_C_eFuncMecSpeedAnim 331

/* 0x60990 — fixe un paramètre réel (argument 1) de la mécanique du perso ; la pente est donnée en degrés
 * (tangente et cosinus rangés), l'accrochage pose aussi des drapeaux, glissement 1 et rebond 0
 * EN: sets a float parameter (argument 1) of the character's mechanics; the slope is given in degrees (tangent
 * and cosine stored), snapping also sets flags, slide 1 and rebound 0 */
tdstNodeInterpret *fn_p_SetMechanicRealParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = NULL;   /* non initialisé dans l'original (voir AI_fn_hGetProcedurePerso)
                                           * EN: uninitialized in the original (see AI_fn_hGetProcedurePerso) */
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    DNM_stDynamics *p_stDynamics;
    tdstDynam *p_stDynam;
    MTH_tdxReal xValue, xTan;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    xValue = stArg.uParam.xValue;
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    if (p_stDynam == NULL)
        return p_stNode;
    p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
    if (p_stDynamics == NULL)
        return p_stNode;
    switch (eProcId) {
    case AI_C_eProcMecGravity:
        p_stDynamics->m_xGravity = xValue;
        break;
    case AI_C_eProcMecSlide:
        p_stDynamics->m_xSlide = xValue;
        break;
    case AI_C_eProcMecRebound:
        p_stDynamics->m_xRebound = xValue;
        break;
    case AI_C_eProcMecSlopeAngle:
        xTan = (MTH_tdxReal)tan(AI_C_xDegToRad * xValue);
        p_stDynamics->m_xSlopeLimit = xTan;
        p_stDynamics->m_xCosSlope = (MTH_tdxReal)sqrt(1.0f / (1.0f + xTan * xTan));
        break;
    case AI_C_eProcMecInertiaX:
        p_stDynamics->m_xInertiaX = xValue;
        break;
    case AI_C_eProcMecInertiaY:
        p_stDynamics->m_xInertiaY = xValue;
        break;
    case AI_C_eProcMecInertiaZ:
        p_stDynamics->m_xInertiaZ = xValue;
        break;
    case AI_C_eProcMecTiltIntensity:
        p_stDynamics->m_xTiltIntensity = xValue;
        break;
    case AI_C_eProcMecTiltInertia:
        p_stDynamics->m_xTiltInertia = xValue;
        break;
    case AI_C_eProcMecTiltOrigin:
        p_stDynamics->m_xTiltOrigin = xValue;
        break;
    case AI_C_eProcMecStreamPriority:
        p_stDynamics->m_xStreamPriority = xValue;
        break;
    case AI_C_eProcMecStreamFactor:
        p_stDynamics->m_xStreamFactor = xValue;
        break;
    case AI_C_eProcMecSlideFactorX:
        p_stDynamics->m_xSlideFactorX = xValue;
        break;
    case AI_C_eProcMecSlideFactorY:
        p_stDynamics->m_xSlideFactorY = xValue;
        break;
    case AI_C_eProcMecSlideFactorZ:
        p_stDynamics->m_xSlideFactorZ = xValue;
        break;
    case AI_C_eProcMecHangingLimit:
        p_stDynamics->ulEndFlags |= AI_C_ulEndFlagHanging;
        p_stDynamics->ulFlags |= AI_C_ulFlagHanging;
        p_stDynamics->m_xSlide = 1.0f;
        p_stDynamics->m_xRebound = 0.0f;
        DNM_fn_vSetHangingLimit(p_stDynamics, xValue);
        break;
    case AI_C_eProcMecGlobal327:
        MEC_g_xMechanicParam327 = xValue;
        break;
    case AI_C_eProcMecGlobal328:
        MEC_g_xMechanicParam328 = xValue;
        break;
    }
    return p_stNode;
}

static inline tdstNodeInterpret *AI_fn_p_stReturnReal(tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam,
                                                      MTH_tdxReal xValue)
{
    p_stParam->uParam.xValue = xValue;
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return p_stNode;
}

/* Vecteur lu en entier avant d'être rendu | EN: Vector read entirely before being returned */
static inline tdstNodeInterpret *AI_fn_p_stReturnVector(tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam,
                                                        const MTH3D_tdstVector *p_stVector)
{
    ubiU32 ulX = *(const ubiU32 *)&p_stVector->xX;
    ubiU32 ulY = *(const ubiU32 *)&p_stVector->xY;
    ubiU32 ulZ = *(const ubiU32 *)&p_stVector->xZ;

    *(ubiU32 *)&p_stParam->uParam.stVector.xX = ulX;
    *(ubiU32 *)&p_stParam->uParam.stVector.xY = ulY;
    *(ubiU32 *)&p_stParam->uParam.stVector.xZ = ulZ;
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* 0x418a0 — paramètre de la mécanique du perso (0 s'il n'en a pas) ; la pente rend tan(pente en degrés)
 * EN: parameter of the character's mechanics (0 if it has none); the slope returns tan(slope in degrees) */
tdstNodeInterpret *fn_p_GetMechanicParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                             tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = NULL;   /* non initialisé dans l'original (voir AI_fn_hGetProcedurePerso)
                                           * EN: uninitialized in the original (see AI_fn_hGetProcedurePerso) */
    tdstDynam *p_stDynam;
    DNM_stDynamics *p_stDyn;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    if (p_stDynam == NULL || fn_p_stDynamGetDynamics(p_stDynam) == NULL)
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, 0.0f);
    p_stDyn = fn_p_stDynamGetDynamics(p_stDynam);
    switch (eFuncId) {
    case AI_C_eFuncMecGravity:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xGravity);
    case AI_C_eFuncMecSlide:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xSlide);
    case AI_C_eFuncMecRebound:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xRebound);
    case AI_C_eFuncMecSlope:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam,
                                    (MTH_tdxReal)tan(AI_C_xDegToRad * p_stDyn->m_xSlopeLimit));
    case AI_C_eFuncMecInertiaX:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xInertiaX);
    case AI_C_eFuncMecInertiaY:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xInertiaY);
    case AI_C_eFuncMecInertiaZ:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xInertiaZ);
    case AI_C_eFuncMecTiltIntensity:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xTiltIntensity);
    case AI_C_eFuncMecTiltInertia:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xTiltInertia);
    case AI_C_eFuncMecTiltOrigin:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xTiltOrigin);
    case AI_C_eFuncMecMaxSpeed:
        return AI_fn_p_stReturnVector(p_stNode, p_stParam, &p_stDyn->m_stMaxSpeed);
    case AI_C_eFuncMecStreamPriority:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xStreamPriority);
    case AI_C_eFuncMecStreamSpeed:
        return AI_fn_p_stReturnVector(p_stNode, p_stParam, &p_stDyn->m_stStreamSpeed);
    case AI_C_eFuncMecStreamFactor:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xStreamFactor);
    case AI_C_eFuncMecSlideFactorX:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xSlideFactorX);
    case AI_C_eFuncMecSlideFactorY:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xSlideFactorY);
    case AI_C_eFuncMecSlideFactorZ:
        return AI_fn_p_stReturnReal(p_stNode, p_stParam, p_stDyn->m_xSlideFactorZ);
    case AI_C_eFuncMecSpeedAnim:
        /* composantes recopiées une à une (lecture, écriture) | EN: components copied one by one (read, write) */
        R3_CopyWord(&p_stParam->uParam.stVector.xX, &p_stDyn->m_stSpeedAnim.xX);
        R3_CopyWord(&p_stParam->uParam.stVector.xY, &p_stDyn->m_stSpeedAnim.xY);
        R3_CopyWord(&p_stParam->uParam.stVector.xZ, &p_stDyn->m_stSpeedAnim.xZ);
        p_stParam->eType = AI_C_eGetSetTypeVector;
        return p_stNode;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmFunctionNotFound, NULL);
        return p_stNode;
    }
}

/* ---- Impulsion de saut ---- | EN: ---- Jump impulse ---- */

#define AI_C_xJumpExtraHeightRate 0.07999999821186066f /* hauteur ajoutée, en proportion de la vitesse verticale
                                                        * EN: added height, in proportion to the vertical speed */

extern ubiS32 AI_g_bJumpExtraHeight;          /* ajoute une marge à la hauteur du saut (supposé ; seul usage ici)
                                               * EN: adds a margin to the jump height (assumed; only use here) */

/* Vecteur nul rendu (recopié mot à mot) | EN: Null vector returned (copied word by word) */
static tdstNodeInterpret *AI_fn_p_stReturnZeroVector(tdstNodeInterpret *p_stNode, tdstGetSetParam *p_stParam,
                                                     const MTH3D_tdstVector *p_stZero)
{
    return AI_fn_p_stReturnVector(p_stNode, p_stParam, p_stZero);
}

/* 0x40ce0 — vitesse initiale d'un saut balistique du point A (argument 1) au point B (argument 2) qui monte de h
 * (argument 3) au-dessus du plus haut des deux, d'après la gravité de la mécanique du perso de l'ultra-opérateur ;
 * vecteur nul si h <= 0, sans mécanique, gravité nulle ou point inaccessible
 * EN: initial velocity of a ballistic jump from point A (argument 1) to point B (argument 2) that rises h
 * (argument 3) above the higher of the two, according to the gravity of the mechanics of the ultra-operator's
 * character; null vector if h <= 0, without mechanics, zero gravity or unreachable point */
tdstNodeInterpret *fn_p_ComputeJumpImpulsion(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                             tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso = NULL;   /* non initialisé dans l'original (voir AI_fn_hGetProcedurePerso)
                                           * EN: uninitialized in the original (see AI_fn_hGetProcedurePerso) */
    tdstGetSetParam stArg = {0};          /* non initialisé dans l'original (voir fn_p_stCode4LitCentreZDx)
                                           * EN: uninitialized in the original (see fn_p_stCode4LitCentreZDx) */
    MTH3D_tdstVector stZero, stSpeed, stFrom, stTo;
    DNM_stDynamics *p_stDyn;
    tdstDynam *p_stDynam;
    MTH_tdxReal xHeight, xTop, xGravity, xVz, xA, xDisc, xRoot, xTime;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetFunctionUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    stZero.xX = 0.0f;
    stZero.xY = 0.0f;
    stZero.xZ = 0.0f;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    stFrom = stArg.uParam.stVector;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    stTo = stArg.uParam.stVector;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stArg);
    xHeight = AI_fn_xGetRealParam(&stArg);
    if (!(xHeight > 0.0f))
        return AI_fn_p_stReturnZeroVector(p_stNode, p_stParam, &stZero);
    /* sommet : h au-dessus du plus haut des deux points | EN: apex: h above the higher of the two points */
    xTop = (xHeight + stTo.xZ - stFrom.xZ >= 0.0f) ? xHeight + stTo.xZ : xHeight + stFrom.xZ;
    stSpeed.xX = 0.0f;
    stSpeed.xY = 0.0f;
    stSpeed.xZ = 0.0f;
    AI_fn_p_stReturnVector(p_stNode, p_stParam, &stSpeed);
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    if (p_stDynam == NULL || (p_stDyn = fn_p_stDynamGetDynamics(p_stDynam)) == NULL)
        return AI_fn_p_stReturnZeroVector(p_stNode, p_stParam, &stZero);
    xGravity = p_stDyn->m_xGravity;
    if ((R3_FloatBits(xGravity) & 0x7FFFFFFFu) == 0)
        return AI_fn_p_stReturnZeroVector(p_stNode, p_stParam, &stZero);
    xVz = (MTH_tdxReal)sqrt(xGravity * (2.0f * (xTop - stFrom.xZ)));
    stSpeed.xZ = xVz;
    /* durée du vol : racine de a t² + vz t + (zA - zB) = 0, a = -g / 2
     * EN: flight duration: root of a t² + vz t + (zA - zB) = 0, a = -g / 2 */
    xA = -0.5f * xGravity;
    xDisc = -R3_FMS(4.0f, xA * (stFrom.xZ - stTo.xZ), xVz * xVz);
    if (xDisc < 0.0f)
        return AI_fn_p_stReturnZeroVector(p_stNode, p_stParam, &stZero);
    xRoot = (MTH_tdxReal)sqrt(xDisc);
    xTime = (R3_BitsFloat(R3_FloatBits(xVz) ^ 0x80000000u) - xRoot) / (2.0f * xA);
    stSpeed.xX = (stTo.xX - stFrom.xX) / xTime;
    stSpeed.xY = (stTo.xY - stFrom.xY) / xTime;
    if (AI_g_bJumpExtraHeight != 0) {
        xTop = R3_FMA(AI_C_xJumpExtraHeightRate, stSpeed.xZ, xTop);
        stSpeed.xZ = (MTH_tdxReal)sqrt(xGravity * (2.0f * (xTop - stFrom.xZ)));
    }
    return AI_fn_p_stReturnVector(p_stNode, p_stParam, &stSpeed);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 AI_g_bJumpExtraHeight;   /* données+0x1ef190 */
MTH_tdxReal MEC_g_xMechanicParam327 = 0x1.0000000000000p+0f;   /* données+0x10e8c */
MTH_tdxReal MEC_g_xMechanicParam328 = 0x1.0000000000000p+0f;   /* données+0x10e90 */
#endif /* R3_NATIVE */
