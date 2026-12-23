/*
 * game_loop.c — boucles du jeu : initialisation d'une partie (niveau de départ ou suivant).
 * EN: game_loop.c — game loops: initialization of a game (start level or next one).
 */
#include "ai_engine.h"

#define C_uwInitWhenNewGame 1                 /* SAI_fn_bInitAllWhen : nouvelle partie (supposé)
                                               * EN: SAI_fn_bInitAllWhen: new game (assumed) */
#define C_ucEngineModeInitLevel 5             /* mode pendant l'initialisation du niveau (supposé)
                                               * EN: mode during level initialization (assumed) */

void fn_vReinitEngineClock(void);
void GAM_fn_vSetEngineInLevelMode(void);
void HIE_fn_vInitGlobalMatrixFrameCounter(ubiS32 lFrame);
void fn_vSetLevelName(char *szName);
void fn_vInitAllObjectsWhenNewGameStart(void);
ubiU8 SAI_fn_bInitAllWhen(ubiU16 uwWhen);
void fn_vInitLevelLoop(void);
void fn_vTestUnusedComport(void);
void TFMT_vInitTextAfficheStructure(void);
void GAM_MultiVP_fn_vInitMultiPlayerMode(void);

/* 0x1a4c20 — début de partie : moteur en mode niveau, horloge remise à zéro, niveau suivant (ou premier niveau),
 * objets et sauvegarde initialisés, niveau initialisé (mode du moteur rétabli ensuite)
 * EN: start of a game: engine in level mode, clock reset, next level (or first level),
 * objects and save initialized, level initialized (engine mode restored afterwards) */
void fn_vInitGameLoop(void)
{
    ubiU8 eMode = GAM_g_stEngineStructure.eEngineMode;

    GAM_fn_vSetEngineInLevelMode();
    fn_vReinitEngineClock();
    HIE_fn_vInitGlobalMatrixFrameCounter(0);
    if (fn_bIsNextLevelNameValid()) {
        fn_vSetLevelName(fn_p_szGetNextLevelName());
        fn_vFreeNextLevelName();
    } else {
        fn_vSetLevelName(fn_p_szGetFirstLevelName());
    }
    fn_vInitAllObjectsWhenNewGameStart();
    SAI_fn_bInitAllWhen(C_uwInitWhenNewGame);
    fn_vChangeEngineMode(C_ucEngineModeInitLevel);
    fn_vInitLevelLoop();
    fn_vChangeEngineMode(eMode);
    fn_vTestUnusedComport();
    TFMT_vInitTextAfficheStructure();
    GAM_MultiVP_fn_vInitMultiPlayerMode();
}

/* ---- Nom du niveau ---- | EN: ---- Level name ---- */

#include "../platform/r3_port.h"

#define C_cSubMapSeparator '$'                /* « niveau$carte$sous-carte » (supposé)
                                               * EN: "level$map$submap" (assumed) */
#define C_uwErmErrorBadSubMapNumber 24        /* (supposé) */

extern char GAM_g_szSaveLevelName[];

/* Nombre écrit après un « $ ». sic : le contrôle du caractère (chiffre, « + » ou « - » attendus) ne peut jamais
 * signaler d'erreur dans l'original (comparaisons inversées : « < '0' et > '9' ») ; il est reproduit tel quel.
 * EN: Number written after a "$". sic: the character check (digit, "+" or "-" expected) can never
 * report an error in the original (inverted comparisons: "< '0' and > '9'"); it is reproduced as is. */
static ubiU32 fn_ulReadSubMapNumber(char *szNumber)
{
    volatile signed char cFirst = (signed char)*szNumber; /* volatile : le test, toujours faux, reste écrit
                                                           * EN: volatile: the test, always false, stays written */

    if (cFirst < '0' && cFirst > '9' && cFirst != '+' && cFirst != '-') {
        Erm_fn_ClearLastError(0);
        Erm_fn_v_UpdateLastError(C_uwErmCallerEngineObject, GAM_g_ucModuleId, 0, C_uwErmErrorBadSubMapNumber, -1,
                                 255, 255, NULL);
    }
    return strtoul(szNumber, NULL, 10);
}

/* 0x197c60 — nom du niveau courant ; « niveau$a$b » donne lSubMapNumber = (a << 16) + (b & 0xffff) (a n'est lu
 * que si lSubMapNumber était déjà non nul), sans « $ » lSubMapNumber = 0. Le nom est aussi mémorisé pour la
 * sauvegarde.
 * EN: name of the current level; "level$a$b" gives lSubMapNumber = (a << 16) + (b & 0xffff) (a is only
 * read if lSubMapNumber was already nonzero), without "$" lSubMapNumber = 0. The name is also remembered for the
 * save. */
void fn_vSetLevelName(char *szName)
{
    char *p_cSeparator;
    char *szNumber;
    ubiU32 ulFirst, ulSecond;

    strcpy(GAM_g_stEngineStructure.szLevelName, szName);
    p_cSeparator = strchr(GAM_g_stEngineStructure.szLevelName, C_cSubMapSeparator);
    if (p_cSeparator == NULL) {
        GAM_g_stEngineStructure.lSubMapNumber = 0;
    } else {
        *p_cSeparator = 0;
        szNumber = p_cSeparator + 1;
        ulFirst = GAM_g_stEngineStructure.lSubMapNumber != 0 ? fn_ulReadSubMapNumber(szNumber) : 0;
        p_cSeparator = strchr(szNumber, C_cSubMapSeparator);
        ulSecond = p_cSeparator != NULL ? fn_ulReadSubMapNumber(p_cSeparator + 1) : 0;
        GAM_g_stEngineStructure.lSubMapNumber = (ubiS32)((ulFirst << 16) + (ulSecond & 0xffff));
    }
    strcpy(GAM_g_szSaveLevelName, GAM_g_stEngineStructure.szLevelName);
}
