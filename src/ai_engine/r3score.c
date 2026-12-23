/*
 * r3score.c — scores des environnements de Rayman 3 (nombre de cages, score de chaque environnement ; l'entrée 0
 * reçoit le total des entrées 1 à 9), mode revisite, environnement courant, compteurs du menu.
 * EN: r3score.c — scores of the Rayman 3 environments (number of cages, score of each environment; entry 0
 * receives the total of entries 1 to 9), revisit mode, current environment, menu counters.
 */
#include "ai_engine.h"

#define C_ulR3NbEnvironments 10

typedef struct tdstR3EnvScore {
    ubiU32 ulNbCage;                          /* +0x00 */
    ubiU32 ulScore;                           /* +0x04 (entrée 0 : total des autres)
                                               * EN: +0x04 (entry 0: total of the others) */
} tdstR3EnvScore;

extern tdstR3EnvScore M2D_g_a_stEnvScore[C_ulR3NbEnvironments];
extern ubiU32 M2D_g_ulTotalScore;
extern ubiU32 M2D_g_ulInitTotalScore;
extern ubiU32 M2D_g_ulRevisitScore;
extern ubiU32 M2D_g_ulInitRevisitScore;
extern ubiS32 M2D_g_bInRevisitMode;
extern ubiS32 M2D_g_lCurrentEnvNumber;
extern ubiS32 M2D_g_lMaxEnvNumber;
extern ubiS32 M2D_g_lLastEnvNumber;
extern ubiU32 M2D_g_ulCurrentEnvScore;
extern ubiU8 M2D_g_ucNbCineOpen;
extern ubiU8 M2D_g_ucNbBonusOpen;
extern ubiU32 M2D_g_ulEndOfGame;

/* Recalcule le total (entrée 0) et le range aussi dans M2D_g_ulTotalScore ; rend le total
 * EN: Recomputes the total (entry 0) and also stores it in M2D_g_ulTotalScore; returns the total */
static ubiU32 fn_ulR3ComputeTotalScore(void)
{
    ubiU32 ulEnv;

    M2D_g_a_stEnvScore[0].ulScore = 0;
    for (ulEnv = 1; ulEnv < C_ulR3NbEnvironments; ulEnv++)
        M2D_g_a_stEnvScore[0].ulScore += M2D_g_a_stEnvScore[ulEnv].ulScore;
    M2D_g_ulTotalScore = M2D_g_a_stEnvScore[0].ulScore;
    return M2D_g_ulTotalScore;
}

/* 0x1c3560 — sans contrôle de l'indice | EN: without checking the index */
ubiU32 fn_ulR3GetEnvNbCage(ubiU32 ulEnv)
{
    return M2D_g_a_stEnvScore[ulEnv].ulNbCage;
}

/* 0x1c37f0 */
void fn_vR3SetEnvNbCage(ubiU32 ulEnv, ubiU32 ulNbCage)
{
    if (ulEnv >= C_ulR3NbEnvironments)
        return;
    M2D_g_a_stEnvScore[ulEnv].ulNbCage = ulNbCage;
}

/* 0x1c3720 — score de l'environnement (entrée 0 : total recalculé)
 * EN: score of the environment (entry 0: total recomputed) */
ubiU32 fn_ulR3GetEnvScore(ubiU32 ulEnv)
{
    fn_ulR3ComputeTotalScore();
    if (ulEnv >= C_ulR3NbEnvironments)
        return 0;
    return M2D_g_a_stEnvScore[ulEnv].ulScore;
}

/* 0x1c35a0 — en revisite : le total pour l'environnement 0, le score de la revisite sinon
 * EN: in revisit: the total for environment 0, the revisit score otherwise */
ubiU32 fn_ulR3GetEnvScoreWithRevisit(ubiU32 ulEnv)
{
    ubiU32 ulTotal = fn_ulR3ComputeTotalScore();

    if (M2D_g_bInRevisitMode != 0)
        return ulEnv == 0 ? ulTotal : M2D_g_ulRevisitScore;
    fn_ulR3ComputeTotalScore();
    if (ulEnv >= C_ulR3NbEnvironments)
        return 0;
    return M2D_g_a_stEnvScore[ulEnv].ulScore;
}

/* 0x1c3840 — range le score d'un environnement (en revisite : score de la revisite, et meilleur score de
 * l'environnement) ; le total est recalculé
 * EN: stores the score of an environment (in revisit: revisit score, and best score of
 * the environment); the total is recomputed */
void fn_vR3SetEnvScoreWithRevisit(ubiU32 ulEnv, ubiU32 ulScore)
{
    if (ulEnv < C_ulR3NbEnvironments) {
        if (M2D_g_bInRevisitMode != 0) {
            if (ulEnv == 0)
                M2D_g_ulTotalScore = ulScore;
            if (ulEnv != 0)
                M2D_g_ulRevisitScore = ulScore;
            if (ulScore > M2D_g_a_stEnvScore[ulEnv].ulScore)
                M2D_g_a_stEnvScore[ulEnv].ulScore = ulScore;
        } else {
            M2D_g_a_stEnvScore[ulEnv].ulScore = ulScore;
            fn_ulR3ComputeTotalScore();
        }
    }
    fn_ulR3ComputeTotalScore();
}

/* 0x1c2e00 — change d'environnement courant ; en arrivant dans un nouvel environnement, son score courant est
 * repris de la table
 * EN: changes the current environment; on arriving in a new environment, its current score is
 * taken from the table */
void fn_vR3SetCurrentEnvNumber(ubiS32 lEnv)
{
    M2D_g_lCurrentEnvNumber = lEnv;
    if (lEnv > M2D_g_lMaxEnvNumber)
        M2D_g_lMaxEnvNumber = lEnv;
    if (lEnv == M2D_g_lLastEnvNumber)
        return;
    M2D_g_lLastEnvNumber = M2D_g_lCurrentEnvNumber;
    M2D_g_ulCurrentEnvScore = M2D_g_a_stEnvScore[M2D_g_lCurrentEnvNumber].ulScore;
}

/* 0x1c2f20 — revient aux scores du début de l'environnement : score courant remis dans la table, environnement
 * courant ramené au dernier environnement entré
 * EN: goes back to the scores of the start of the environment: current score put back in the table, current
 * environment brought back to the last environment entered */
void fn_vR3ReInitScore(void)
{
    ubiU32 ulEnv;
    ubiU32 ulCurrentScore;

    if (M2D_g_bInRevisitMode != 0) {
        M2D_g_ulRevisitScore = M2D_g_ulInitRevisitScore;
        M2D_g_ulTotalScore = M2D_g_ulInitTotalScore;
    }
    ulEnv = (ubiU32)M2D_g_lCurrentEnvNumber;
    ulCurrentScore = M2D_g_ulCurrentEnvScore;
    fn_ulR3ComputeTotalScore();
    if (ulEnv < C_ulR3NbEnvironments)
        M2D_g_a_stEnvScore[ulEnv].ulScore = ulCurrentScore;
    M2D_g_lCurrentEnvNumber = M2D_g_lLastEnvNumber;
    fn_ulR3ComputeTotalScore();
}

/* 0x1c2d80 */
void fn_vR3SetNbCineOpen(ubiU32 ulNb)
{
    M2D_g_ucNbCineOpen = (ubiU8)ulNb;
}

/* 0x1c2dc0 */
void fn_vR3SetNbBonusOpen(ubiU32 ulNb)
{
    M2D_g_ucNbBonusOpen = (ubiU8)ulNb;
}

/* 0x1c3a70 */
void fn_vR3SetEndOfGame(ubiU32 ulEndOfGame)
{
    M2D_g_ulEndOfGame = ulEndOfGame;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 M2D_g_lLastEnvNumber = 1;   /* données+0x12484 */
ubiU8 M2D_g_ucNbBonusOpen;   /* données+0x26fde5 */
ubiU32 M2D_g_ulCurrentEnvScore;   /* données+0x257298 */
ubiU32 M2D_g_ulInitRevisitScore;   /* données+0x2572b4 */
ubiU32 M2D_g_ulInitTotalScore;   /* données+0x2572ac */
ubiU32 M2D_g_ulRevisitScore;   /* données+0x2572b0 */
ubiU32 M2D_g_ulTotalScore;   /* données+0x2572a8 */
#endif /* R3_NATIVE */
