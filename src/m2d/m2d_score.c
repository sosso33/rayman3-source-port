/*
 * m2d_score.c — module M2D : scores mis de côté à l'entrée d'un environnement, sauvegarde avec le score du début
 * de l'environnement. Le tableau des scores (tdstR3EnvScore[10], src/ai_engine/r3score.c : nombre de cages puis
 * score de chaque environnement, l'entrée 0 recevant le total) est vu en mots, comme dans src/ai_engine/menu2d.c.
 * Globales : src/m2d/globals.tsv.
 *
 * EN: m2d_score.c — M2D module: scores set aside on entering an environment, save with the score from the start
 * of the environment. The score array (tdstR3EnvScore[10], src/ai_engine/r3score.c: number of cages then
 * score of each environment, entry 0 receiving the total) is viewed as words, as in src/ai_engine/menu2d.c.
 * Globals: src/m2d/globals.tsv.
 */
#include "../platform/r3_base.h"

#define M2D_C_ulNbEnvironments 10
#define M2D_C_lPageAnimEnd 1                  /* M2D_g_lPageAnimState après la sauvegarde (supposé)
                                               * EN: M2D_g_lPageAnimState after the save (assumed) */

/* Mot du score de l'environnement ulEnv dans M2D_g_a_stEnvScore
 * EN: Score word of environment ulEnv in M2D_g_a_stEnvScore */
#define M2D_M_ulScore(ulEnv) M2D_g_a_stEnvScore[2 * (ulEnv) + 1]

extern ubiU32 M2D_g_a_stEnvScore[2 * M2D_C_ulNbEnvironments];
extern ubiU32 M2D_g_ulTotalScore;
extern ubiU32 M2D_g_ulInitTotalScore;
extern ubiU32 M2D_g_ulRevisitScore;
extern ubiU32 M2D_g_ulInitRevisitScore;
extern ubiS32 M2D_g_bInRevisitMode;
extern ubiS32 M2D_g_lCurrentEnvNumber;
extern ubiS32 M2D_g_lLastEnvNumber;
extern ubiU32 M2D_g_ulCurrentEnvScore;
extern ubiU32 M2D_g_ulStoredTotalScore;
extern ubiS32 M2D_g_lPageAnimState;
extern char M2D_g_szPlayerGameName[];

ACP_tdxBool SAV2_fn_bSaveAllOnDisk(char *szName);

/* Total des environnements 1 à 9 rangé dans l'entrée 0 et dans M2D_g_ulTotalScore (fn_ulR3ComputeTotalScore de
 * r3score.c, inline dans l'original, qui l'appelle souvent plusieurs fois de suite sans effet de plus)
 * EN: Total of environments 1 to 9 stored in entry 0 and in M2D_g_ulTotalScore (fn_ulR3ComputeTotalScore of
 * r3score.c, inline in the original, which often calls it several times in a row with no further effect) */
static ubiU32 M2D_fn_ulComputeTotalScore(void)
{
    ubiU32 ulEnv;

    M2D_M_ulScore(0) = 0;
    for (ulEnv = 1; ulEnv < M2D_C_ulNbEnvironments; ulEnv++)
        M2D_M_ulScore(0) += M2D_M_ulScore(ulEnv);
    M2D_g_ulTotalScore = M2D_M_ulScore(0);
    return M2D_g_ulTotalScore;
}

/* Score de l'environnement (0 hors du tableau) | EN: Score of the environment (0 outside the array) */
static ubiU32 M2D_fn_ulEnvScore(ubiU32 ulEnv)
{
    return ulEnv < M2D_C_ulNbEnvironments ? M2D_M_ulScore(ulEnv) : 0;
}

/* 0x1c3120 — scores du début de l'environnement mis de côté (repris par fn_vR3ReInitScore) ; en revisite, le score
 * de la revisite au début devient le meilleur score de l'environnement s'il le dépasse
 * EN: scores from the start of the environment set aside (taken back by fn_vR3ReInitScore); in revisit, the
 * revisit's score at the start becomes the environment's best score if it exceeds it */
void fn_vR3StoreInitScore(void)
{
    ubiU32 ulTotal = M2D_fn_ulComputeTotalScore();

    if (M2D_g_bInRevisitMode != 0) {
        ubiU32 ulEnv = (ubiU32)M2D_g_lCurrentEnvNumber;
        ubiU32 ulEnvScore;

        M2D_g_ulInitTotalScore = ulTotal;
        M2D_fn_ulComputeTotalScore();
        M2D_g_ulInitRevisitScore = M2D_g_ulRevisitScore;
        ulEnvScore = M2D_fn_ulEnvScore(ulEnv);
        if (M2D_g_ulInitRevisitScore > ulEnvScore) {
            if ((ubiU32)M2D_g_lCurrentEnvNumber < M2D_C_ulNbEnvironments)
                M2D_M_ulScore(M2D_g_lCurrentEnvNumber) = M2D_g_ulInitRevisitScore;
            M2D_fn_ulComputeTotalScore();
        }
        if (M2D_g_ulInitTotalScore > M2D_fn_ulComputeTotalScore())
            M2D_fn_ulComputeTotalScore();     /* sans effet : seul le total est recalculé
                                               * EN: no effect: only the total is recomputed */
    }
    {
        ubiU32 ulEnv = (ubiU32)M2D_g_lCurrentEnvNumber;

        M2D_g_ulStoredTotalScore = M2D_fn_ulComputeTotalScore();
        M2D_fn_ulComputeTotalScore();
        M2D_g_ulCurrentEnvScore = M2D_fn_ulEnvScore(ulEnv);
        M2D_g_lLastEnvNumber = M2D_g_lCurrentEnvNumber;
    }
}

/* 0x1bfd50 — sauvegarde la partie avec le score de l'environnement courant ramené à celui de son début, puis rend
 * le score courant
 * EN: saves the game with the current environment's score brought back to that of its start, then restores
 * the current score */
void fn_vSaveWithTheGoodScore(void)
{
    ubiU32 ulEnv = (ubiU32)M2D_g_lCurrentEnvNumber;
    ubiU32 ulCurrentScore;
    ubiU32 ulInitScore;

    M2D_fn_ulComputeTotalScore();
    ulCurrentScore = M2D_fn_ulEnvScore(ulEnv);
    ulEnv = (ubiU32)M2D_g_lCurrentEnvNumber;
    ulInitScore = M2D_g_ulCurrentEnvScore;
    M2D_fn_ulComputeTotalScore();
    if (ulEnv < M2D_C_ulNbEnvironments)
        M2D_M_ulScore(ulEnv) = ulInitScore;
    M2D_fn_ulComputeTotalScore();
    SAV2_fn_bSaveAllOnDisk(M2D_g_szPlayerGameName);
    ulEnv = (ubiU32)M2D_g_lCurrentEnvNumber;
    M2D_fn_ulComputeTotalScore();
    if (ulEnv < M2D_C_ulNbEnvironments)
        M2D_M_ulScore(ulEnv) = ulCurrentScore;
    M2D_g_lPageAnimState = M2D_C_lPageAnimEnd;
    M2D_fn_ulComputeTotalScore();
}
