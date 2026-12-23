/*
 * cine_v7.c — arrêt des cinématiques du moteur : chaque acteur en cours de lecture est remis dans son état de fin
 * (ou son animation secondaire retirée), avec comportements et sons de fin.
 * EN: cine_v7.c — stopping the engine cinematics: each actor being played is put back in its end state
 * (or its secondary animation removed), with end behaviors and sounds.
 */
#include "ai_engine.h"
#include "../ai/ai.h"
#include "../cine/cine.h"

#define C_ulCustomBit16 0x00010000u
#define C_ulCustomBit15 0x00008000u
#define C_ulAICustomBitInCine 0x00800000u     /* bit de ulAICustomBits effacé à l'arrêt (supposé)
                                               * EN: bit of ulAICustomBits cleared on stop (assumed) */
#define C_ucSubAnimBlock 1                    /* bloc de mémoire HMU des animations secondaires
                                               * EN: HMU memory block of the secondary animations */

void fn_vDesInitAllSubEvents(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
void fn_vInternalChangeComportProcedure(tdstIntelligence *p_stIntell, tdstComport *p_stComport, ubiU8 bKeepGoing);

/* 0x1a9470 — arrête une cinématique en cours de lecture | EN: stops a cinematic being played */
void fn_vStopEngineCinematics(CINE_tdstCine_ *p_stCine)
{
    CINE_tdstCineActor_ *p_stActor;

    if (!CINE_fn_bIsCinePlaying(p_stCine))
        return;
    for (p_stActor = p_stCine->p_stFirstActor; p_stActor != NULL; p_stActor = p_stActor->p_stNext) {
        HIE_tdstSuperObject *hSO;
        tdst3dData *p_st3dData;
        tdstStandardGame *p_stStdGame;

        if (p_stActor->bPlaying == 0)
            continue;
        hSO = fn_h_StandardGameGetSuperObject(p_stActor->p_stEngineObject->h_StandardGame);
        p_st3dData = M_hEngineObject(hSO)->h_3dData;
        p_stStdGame = M_hEngineObject(hSO)->h_StandardGame;
        if (p_stActor->bSubAnimMode != 0) {
            /* animation secondaire de l'acteur retirée de la liste du perso et libérée
             * EN: secondary animation of the actor removed from the character's list and freed */
            tdstSubAnimInUse *p_stSubAnim = p_st3dData->stSubAnimInUse.hFirstElement;
            tdstSubAnimInUse *p_stNext = p_stSubAnim != NULL ? p_stSubAnim->hNextBrother : NULL;

            while (p_stSubAnim != NULL) {
                if (p_stSubAnim == p_stActor->hSubAnimInUse) {
                    tdstSubAnimInUse *p_stOwn = (tdstSubAnimInUse *)p_stActor->hSubAnimInUse;

                    if (p_stOwn->hNextBrother != NULL)
                        p_stOwn->hNextBrother->hPrevBrother = p_stOwn->hPrevBrother;
                    p_stOwn = (tdstSubAnimInUse *)p_stActor->hSubAnimInUse;
                    if (p_stOwn->hPrevBrother != NULL)
                        p_stOwn->hPrevBrother->hNextBrother = p_stOwn->hNextBrother;
                    p_stOwn = (tdstSubAnimInUse *)p_stActor->hSubAnimInUse;
                    if (p_stOwn->hFather != NULL) {
                        p_stOwn->hFather->lNumberOfElements--;
                        p_stOwn = (tdstSubAnimInUse *)p_stActor->hSubAnimInUse;
                        if (p_stOwn->hFather->hFirstElement == p_stOwn)
                            p_stOwn->hFather->hFirstElement = p_stOwn->hNextBrother;
                        p_stOwn = (tdstSubAnimInUse *)p_stActor->hSubAnimInUse;
                        if (p_stOwn->hFather->hLastElement == p_stOwn)
                            p_stOwn->hFather->hLastElement = p_stOwn->hPrevBrother;
                    }
                    ((tdstSubAnimInUse *)p_stActor->hSubAnimInUse)->hNextBrother = NULL;
                    ((tdstSubAnimInUse *)p_stActor->hSubAnimInUse)->hPrevBrother = NULL;
                    ((tdstSubAnimInUse *)p_stActor->hSubAnimInUse)->hFather = NULL;
                    fn_vDesInitAllSubEvents(hSO, (tdstSubAnimInUse *)p_stActor->hSubAnimInUse);
                    HMU_fn_vFree(&p_stActor->hSubAnimInUse, C_ucSubAnimBlock);
                }
                p_stSubAnim = p_stNext;
                p_stNext = p_stNext != NULL ? p_stNext->hNextBrother : NULL;
            }
        } else {
            AI_tdstMind *p_stMind;

            PLA_fn_bSetNewState(hSO, p_stActor->hEndState, 1, 0, 0, 0, 0.0f, 0);
            /* drapeaux lus sur l'acteur de cinématique en cours du perso (et non sur p_stActor)
             * EN: flags read from the character's current cinematic actor (and not from p_stActor) */
            if (p_st3dData->h_CurrentCineActor->bKeepCustomBit16 == 0
                && p_st3dData->h_CurrentCineActor->bResetCustomBit16 != 0)
                p_stStdGame->ulCustomBits &= ~C_ulCustomBit16;
            if (p_st3dData->h_CurrentCineActor->bKeepCustomBit15 == 0
                && p_st3dData->h_CurrentCineActor->bResetCustomBit15 != 0)
                p_stStdGame->ulCustomBits &= ~C_ulCustomBit15;
            if (p_stActor->bChangeIntelComport != 0 && p_stActor->p_stIntelComport != NULL) {
                p_stMind = M_hEngineObject(hSO)->h_Brain->p_stMind;
                fn_vInternalChangeComportProcedure(p_stMind->p_stIntelligence, p_stActor->p_stIntelComport,
                                                   p_stMind->bDoingIntel != 0);
            }
            /* sic : le test porte sur le champ +0x138 et non sur p_stReflexComport (+0x148), comme dans
             * CINE_CheckEndCineActor
             * EN: sic: the test is on field +0x138 and not on p_stReflexComport (+0x148), as in
             * CINE_CheckEndCineActor */
            if (p_stActor->bChangeReflexComport != 0 && p_stActor->p_stReflexBegin != NULL) {
                p_stMind = M_hEngineObject(hSO)->h_Brain->p_stMind;
                fn_vInternalChangeComportProcedure(p_stMind->p_stReflex, p_stActor->p_stReflexComport,
                                                   p_stMind->bDoingIntel != 0);
            }
        }
        CINE_SendRequestsEndSounds(p_stActor);
        p_stStdGame->ulAICustomBits &= ~C_ulAICustomBitInCine;
        /* animation de l'état de cinématique remise à nul (l'ancienne vue CINE_tdstEndInfo_ écrivait 4 octets à +4 :
         * en natif, la moitié haute de tdstState.hNextBrother)
         * EN: animation of the cinematic state reset to null (the old view CINE_tdstEndInfo_ wrote 4 bytes at +4:
         * on native, the high half of tdstState.hNextBrother) */
        p_stActor->hCineState->p_stAnim = NULL;
    }
}
