/*
 * think.c — moteur côté personnages (lot jeu) : réflexion d'un perso (réflexes puis intelligence), persos
 * inactifs, réinitialisation des acteurs d'un secteur qui devient actif.
 * Globales : src/ai_engine/globals.tsv.
 *
 * EN: think.c — engine on the character side (game batch): thinking of a character (reflexes then intelligence),
 * inactive characters, reinitialization of the actors of a sector that becomes active.
 * Globals: src/ai_engine/globals.tsv.
 */
#include "ai_engine.h"

/* Maillon de la liste des persos d'un secteur (vue partielle)
 * EN: Link of the character list of a sector (partial view) */
typedef struct tdstSectorCharNode {
    HIE_tdstSuperObject *hCharacter;          /* +0x00 */
    struct tdstSectorCharNode *p_stNext;      /* +0x04 */
} tdstSectorCharNode;

/* Persos d'un secteur (début de l'objet lié au super-objet secteur, vue partielle)
 * EN: Characters of a sector (start of the object linked to the sector superobject, partial view) */
typedef struct tdstSectorCharList {
    tdstSectorCharNode *p_stFirst;            /* +0x00 */
    tdstSectorCharNode *p_stLast;             /* +0x04 */
    ubiS32 lNumber;                           /* +0x08 */
} tdstSectorCharList;

#define C_ucMiscFlag_Bit0 0x01                /* ucMiscFlags bit 0 (rôle inconnu)
                                               * EN: ucMiscFlags bit 0 (role unknown) */
#define C_ucMiscFlag_DesinitWhenInactive 0x04 /* (supposé) */
#define C_ucObjectInitWhenSectorActive 4
#define C_uwDemoModeRead 2

extern HIE_tdstSuperObject *GAM_g_hInactiveDynamicWorld;
extern ubiS32 SND_g_lObjectTypeVoice;
extern ubiU8 AI_g_ucIfFrameCounter;
extern ubiU16 CAM_g_uwEngineMode;

void fn_v3dDataUpdateBrainCounter(HIE_tdstSuperObject *hSO);
ubiU8 fn_b3dDataCanComputeBrain(HIE_tdstSuperObject *hSO);
void fn_vInitDistanceWaypoint(void);
void fn_vInitDistanceAct(void);
void fn_vInitRecherchePerso(void);
ubiU8 fn_bDoReflexPerso(HIE_tdstSuperObject *hSO);
ubiU8 fn_bDoIntelligencePerso(HIE_tdstSuperObject *hSO);
void PLA_fn_vDesInitAllChildOfCharacter(HIE_tdstSuperObject *hSO, tdstEngineObject *p_stObject);
void SND_fn_vKillObjectSound2(R3_intptr_t lObject, ubiS32 lType);
void fn_vMakeCharacterThink(HIE_tdstSuperObject *hSO);
void fn_vDesinitInactivePerso(void);
void fn_vReInitActorsWhenSectorBecomesActive(HIE_tdstSuperObject *hSector);

/* 0x1ae840 — compteur du cerveau ; si le cerveau doit calculer (et pas pendant une transition, sauf s'il y est
 * autorisé) : réflexes, puis intelligence si aucun réflexe n'a agi
 * EN: brain counter; if the brain must compute (and not during a transition, unless it is
 * allowed to then): reflexes, then intelligence if no reflex acted */
void fn_vMakeCharacterThink(HIE_tdstSuperObject *hSO)
{
    tdst3dData *p_st3dData;
    tdstBrain *p_stBrain;

    fn_v3dDataUpdateBrainCounter(hSO);
    if (!fn_b3dDataCanComputeBrain(hSO))
        return;
    p_stBrain = M_hEngineObject(hSO)->h_Brain;
    if (p_stBrain == NULL || p_stBrain->p_stMind == NULL)
        return;
    if (p_stBrain->bActiveDuringTransition == 0 && fn_bIsTransitionInProgress())
        return;
    p_st3dData = M_hEngineObject(hSO)->h_3dData;
    if (p_st3dData != NULL)
        p_st3dData->uwBrainMainCounter++;
    p_st3dData = M_hEngineObject(hSO)->h_3dData;
    AI_g_ucIfFrameCounter = (ubiU8)((p_st3dData != NULL) ? p_st3dData->uwBrainMainCounter : 0);
    fn_vInitDistanceWaypoint();
    fn_vInitDistanceAct();
    fn_vInitRecherchePerso();
    if (fn_bDoReflexPerso(hSO))
        return;
    p_stBrain = M_hEngineObject(hSO)->h_Brain;
    if (p_stBrain != NULL && p_stBrain->p_stMind != NULL)
        fn_bDoIntelligencePerso(hSO);
}

/* Désinitialise les enfants d'un perso et coupe ses voix
 * EN: Deinitializes the children of a character and cuts its voices */
static void fn_vDesinitOnePerso(HIE_tdstSuperObject *hSO)
{
    PLA_fn_vDesInitAllChildOfCharacter(hSO, M_hEngineObject(hSO));
    M_hStdGame(hSO)->ucMiscFlags &= ~C_ucMiscFlag_DesinitWhenInactive;
    SND_fn_vKillObjectSound2((R3_intptr_t)hSO, SND_g_lObjectTypeVoice);
}

/* 0x1ac830 — persos inactifs marqués : désinitialisés (et leurs persos fils pour une plate-forme)
 * EN: marked inactive characters: deinitialized (and their child characters for a platform) */
void fn_vDesinitInactivePerso(void)
{
    HIE_tdstSuperObject *hSO;
    HIE_tdstSuperObject *hChild;
    tdstStandardGame *p_stStdGame;

    for (hSO = GAM_g_hInactiveDynamicWorld->hFirstElement; hSO != NULL; hSO = hSO->hNextBrother) {
        p_stStdGame = M_hStdGame(hSO);
        if (((p_stStdGame->ucMiscFlags >> 2) & 1) != 1)
            continue;
        if (p_stStdGame->ucPlatFormType != 0) {
            for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
                if (hChild->ulTypeOfLinkedObject == 2)   /* perso | EN: character */
                    fn_vDesinitOnePerso(hChild);
        }
        fn_vDesinitOnePerso(hSO);
    }
}

/* 0x1b3c10 — réinitialise les acteurs (non « always ») du secteur qui doivent l'être quand il redevient actif
 * (sauf pendant la lecture d'une démo)
 * EN: reinitializes the (non-"always") actors of the sector that must be when it becomes active again
 * (except while a demo is playing) */
void fn_vReInitActorsWhenSectorBecomesActive(HIE_tdstSuperObject *hSector)
{
    tdstSectorCharList *p_stList = (tdstSectorCharList *)hSector->hLinkedObject;
    tdstSectorCharNode *p_stNode = p_stList->p_stFirst;
    tdstSectorCharNode *p_stNext = (p_stNode != NULL) ? p_stNode->p_stNext : NULL;
    ubiS32 lLeft = p_stList->lNumber;
    tdstEngineObject *p_stObject;
    tdstStandardGame *p_stStdGame;
    ACP_tdxBool bInit;

    while (p_stNode != NULL && lLeft != 0) {
        p_stObject = M_hEngineObject(p_stNode->hCharacter);
        p_stStdGame = p_stObject->h_StandardGame;
        if (p_stStdGame->ucMiscFlags & C_ucMiscFlag_Bit0)
            bInit = p_stStdGame->eInitFlagWhenDeadOrTaken <= 1;
        else
            bInit = p_stStdGame->eInitFlagWhenOutOfZone == 0;
        if (bInit && !fn_ucIsAnAlwaysObject(p_stObject) && CAM_g_uwEngineMode != C_uwDemoModeRead)
            fn_vInitOneObject(p_stObject, C_ucObjectInitWhenSectorActive);
        p_stNode = p_stNext;
        lLeft--;
        p_stNext = (p_stNode != NULL) ? p_stNode->p_stNext : NULL;
    }
}
