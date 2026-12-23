/*
 * proc_divers.c — procédures de l'IA diverses : réinitialisation du comportement, carte d'identité de la
 * mécanique, mort du joueur, priorité de collision, cadence d'animation, valeurs de la progression (R3).
 * EN: proc_divers.c — miscellaneous AI procedures: behavior reset, identity card of the mechanics, player
 * death, collision priority, animation rate, progress values (R3).
 */
#include "ai_fn2.h"

#define AI_C_eProcPlayerIsDead 92
#define AI_C_eProcResetIdCard 93
#define AI_C_eProcRestartComport 94
#define AI_C_eProcMiscNo95 95
#define AI_C_ucProcedureReturnRestart 11      /* le comportement repart du début (supposé)
                                               * EN: the behavior starts over from the beginning (assumed) */
#define AI_C_eProcFrameRate 103
#define AI_C_eProcCharacterPriority 104
#define AI_C_eProcAlwaysActive 106
#define AI_C_eProcWarnMechanics 261
#define AI_C_eProcResetGoThroughMaterial 262
#define AI_C_ulInvalidPointer 0xcdcdcdcdu     /* motif « mémoire non initialisée »
                                               * EN: "uninitialized memory" pattern */
#define AI_C_eProcR3First 849                 /* 849..855 */
#define AI_C_eProcR3TwoArgsLast 850           /* 849, 850 : deux arguments | EN: 849, 850: two arguments */

/* 0x68e40 — mort du joueur (92), carte d'identité courante de la mécanique (93), comportement repris au
 * début (94), drapeau remis à zéro (95)
 * EN: player death (92), current identity card of the mechanics (93), behavior restarted from the beginning
 * (94), flag reset to zero (95) */
tdstNodeInterpret *fn_p_stMiscNoProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    AI_tdstMind *p_stMind;
    tdstIntelligence *p_stIntell;
    tdstComport *p_stComport;
    void *p_stDynam, *p_stDynamics, *p_stIdCard;

    switch (p_stNode[-1].lParam) {
    case AI_C_eProcMiscNo95:
        AI_g_lMiscNo95 = 0;
        break;
    case AI_C_eProcRestartComport:
        p_stMind = M_hEngineObject(hSO)->h_Brain->p_stMind;
        p_stIntell = p_stMind->bDoingIntel != 0 ? p_stMind->p_stIntelligence : p_stMind->p_stReflex;
        p_stComport = p_stIntell->p_stCurrentComport;
        fn_vInitActionTable(p_stIntell);
        if (p_stComport->p_stSchedule != NULL)
            p_stIntell->p_stCurrentSchedule = p_stComport->p_stSchedule->p_stNodeInterpret;
        else
            p_stIntell->p_stCurrentSchedule = NULL;
        AI_g_lLoopDepth = 0;
        fn_vSetProcedureActionReturn(AI_C_ucProcedureReturnRestart);
        break;
    case AI_C_eProcResetIdCard:
        p_stDynam = M_hEngineObject(hSO)->h_Dynam;
        if (p_stDynam == NULL)
            break;
        p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
        if (p_stDynamics == NULL)
            break;
        p_stIdCard = fn_h_GetCurrentDNMIdCard(hSO);
        if (p_stIdCard != NULL)
            DNM_fn_vChangeIdCard(p_stDynamics, p_stIdCard);
        break;
    case AI_C_eProcPlayerIsDead:
        fn_vSnifThePlayerIsDead();
        break;
    }
    return p_stNode;
}

/* 0x68fd0 — réglages du personnage de l'ultra-opérateur : cadence d'animation (103), priorité de collision
 * (104), toujours actif (106), avertissement de la mécanique (261), matériau traversé oublié (262)
 * EN: settings of the ultra-operator's character: animation rate (103), collision priority (104), always
 * active (106), mechanics warning (261), traversed material forgotten (262) */
tdstNodeInterpret *fn_p_stMiscUltraProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);

    switch (eProcId) {
    case AI_C_eProcCharacterPriority:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        CS_fn_vSetCharacterPriority(M_hEngineObject(hPerso)->h_CollSet, (ubiU8)AI_fn_lGetIntegerParam(&stParam));
        break;
    case AI_C_eProcResetGoThroughMaterial:
        M_hEngineObject(hPerso)->h_Brain->hLastCollidedGoThroughMaterial = (void *)AI_C_ulInvalidPointer;
        break;
    case AI_C_eProcFrameRate:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_v3dDataFactorFrameRate(M_hEngineObject(hPerso)->h_3dData, (ubiU32)AI_fn_lGetIntegerParam(&stParam));
        break;
    case AI_C_eProcWarnMechanics:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        M_hEngineObject(hPerso)->h_Brain->bWarnMechanicsFlag = (ubiU8)stParam.uParam.lValue;
        break;
    case AI_C_eProcAlwaysActive:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vChangeDynamicAlwaysActiveState(hPerso, (ubiU8)stParam.uParam.lValue);
        break;
    }
    return p_stNode;
}

/* 0x691e0 — valeurs de la progression (849..855) : score d'un environnement, nombre de cages (deux
 * arguments), environnement courant, cinématiques et bonus ouverts, octet, fin du jeu
 * EN: progress values (849..855): score of an environment, number of cages (two arguments), current
 * environment, unlocked cinematics and bonuses, byte, end of game */
tdstNodeInterpret *fn_p_stR3SetValue(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    ubiU32 ulFirst = 0, ulValue;

    if (eProcId >= AI_C_eProcR3First && eProcId <= AI_C_eProcR3TwoArgsLast) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulFirst = stParam.uParam.lValue;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulValue = stParam.uParam.lValue;
    switch ((ubiU32)(eProcId - AI_C_eProcR3First)) {
    case 0: fn_vR3SetEnvScoreWithRevisit(ulFirst, ulValue); break;
    case 1: fn_vR3SetEnvNbCage(ulFirst, ulValue); break;
    case 2: fn_vR3SetCurrentEnvNumber(ulValue); break;
    case 3: fn_vR3SetNbCineOpen(ulValue); break;
    case 4: fn_vR3SetNbBonusOpen(ulValue); break;
    case 5: AI_g_ucR3Value854 = (ubiU8)ulValue; break;
    case 6: fn_vR3SetEndOfGame(ulValue); break;
    }
    return p_stNode;
}
