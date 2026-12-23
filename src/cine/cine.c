/*
 * cine.c — module CINE : liste des cinématiques, sons de début et de fin des acteurs, fin de lecture.
 * Globales : src/cine/globals.tsv.
 * EN: cine.c — CINE module: list of cinematics, start and end sounds of the actors, end of playback.
 * Globals: src/cine/globals.tsv.
 */
#include "cine.h"
#include "../platform/r3_port.h"
#include "../pla/pla.h"

extern ubiS32 SND_g_lObjectTypeVoice;
extern ubiS32 SND_g_lObjectTypeSound;
extern ubiS32 SND_g_lObjectTypeAmbiance;
extern ubiS32 SND_g_lObjectTypeMusic;

#define CINE_C_lNoObject (-1)       /* son sans objet émetteur | EN: sound with no emitting object */
#define CINE_C_lPanBegin 0
#define CINE_C_lPanEnd 1

/* 0x1a93e0 : cinématique de rang lIndex (rang <= 0 : la première)
 * EN: cinematic of rank lIndex (rank <= 0: the first) */
CINE_tdstCine_ *CINE_fn_hGetCineAtIndex(ubiS32 lIndex)
{
    CINE_tdstCine_ *p_stCine = GAM_g_stEngineStructure.p_stCineList->p_stFirst;
    ubiS32 i;

    for (i = 0; i < lIndex; i++)
        p_stCine = p_stCine->p_stNext;
    return p_stCine;
}

/* Envoie les sons d'un acteur (début ou fin) : les canaux 0 et 2 sont émis par l'acteur, 1 et 3 sans objet.
 * Renvoie le r3 laissé par le dernier envoi (lValue s'il n'y en a pas) : ces fonctions sans préfixe de type
 * sont comparées sur r3 par le banc.
 * EN: Sends an actor's sounds (start or end): channels 0 and 2 are emitted by the actor, 1 and 3 with no object.
 * Returns the r3 left by the last send (lValue if there is none): these functions without a type prefix
 * are compared on r3 by the test bench. */
static ubiS32 CINE_fn_lSendSounds(HIE_tdstSuperObject *hActor, ubiU8 *a_bSound, void **a_hEvent, ubiS32 lValue)
{
    if (a_bSound[0] != 0 && a_hEvent[0] != NULL)
        lValue = SND_fn_s32SendRequestSound((R3_intptr_t)hActor, -1, SND_g_lObjectTypeVoice, a_hEvent[0], 0, NULL);
    if (a_bSound[2] != 0 && a_hEvent[2] != NULL)
        lValue = SND_fn_s32SendRequestSound(CINE_C_lNoObject, -1, SND_g_lObjectTypeAmbiance, a_hEvent[2], 0, NULL);
    if (a_bSound[1] != 0 && a_hEvent[1] != NULL)
        lValue = SND_fn_s32SendRequestSound((R3_intptr_t)hActor, -1, SND_g_lObjectTypeSound, a_hEvent[1], 0, NULL);
    if (a_bSound[3] != 0 && a_hEvent[3] != NULL)
        lValue = SND_fn_s32SendRequestSound(CINE_C_lNoObject, -1, SND_g_lObjectTypeMusic, a_hEvent[3], 0, NULL);
    return lValue;
}

/* 0x1a9b70 */
ubiS32 CINE_SendRequestsBeginSounds(CINE_tdstCineActor_ *p_stActor)
{
    HIE_tdstSuperObject *hActor;

    SND_fn_vSetPan(CINE_C_lPanBegin);
    hActor = fn_h_StandardGameGetSuperObject(p_stActor->p_stEngineObject->h_StandardGame);
    return CINE_fn_lSendSounds(hActor, p_stActor->a_bBeginSound, p_stActor->a_hBeginSoundEvent,
                               (ubiS32)(R3_intptr_t)hActor);
}

/* 0x1a9ce0 */
ubiS32 CINE_SendRequestsEndSounds(CINE_tdstCineActor_ *p_stActor)
{
    HIE_tdstSuperObject *hActor;
    ubiS32 lValue;

    hActor = fn_h_StandardGameGetSuperObject(p_stActor->p_stEngineObject->h_StandardGame);
    lValue = SND_fn_vSetPan(CINE_C_lPanEnd);
    return CINE_fn_lSendSounds(hActor, p_stActor->a_bEndSound, p_stActor->a_hEndSoundEvent, lValue);
}

/* 0x1aa160 : vide la liste ; l'original renvoie (sans le vouloir) l'adresse de la structure moteur dans r3
 * EN: empties the list; the original returns (unintentionally) the address of the engine structure in r3 */
void *CINE_fn_pResetCineList(void)
{
    GAM_g_stEngineStructure.p_stCineList = NULL;
    return &GAM_g_stEngineStructure;
}

/* 0x1aa260 : met à jour les acteurs de la cinématique et dit si elle est encore en cours (0 : terminée).
 * Après CINE_CheckEndCineActor sur chaque acteur, la cinématique est finie s'il reste un acteur dont l'octet
 * +0x12c est nul et que tous les acteurs dont cet octet est non nul sont au bout de leur animation (ceux-là sont
 * alors marqués « fin d'animation » et repassés par CINE_CheckEndCineActor). Le parcours s'arrête au premier
 * acteur encore en cours. Image courante : même calcul que le lecteur d'animations (PLA).
 *
 * EN: updates the actors of the cinematic and tells whether it is still running (0: finished).
 * After CINE_CheckEndCineActor on each actor, the cinematic is over if there remains an actor whose byte
 * +0x12c is zero and all actors with this byte nonzero are at the end of their animation (those are then
 * marked "animation end" and passed through CINE_CheckEndCineActor again). The traversal stops at the first
 * actor still running. Current frame: same computation as the animation player (PLA). */
ACP_tdxBool CINE_fn_bIsCinePlaying(CINE_tdstCine_ *p_stCine)
{
    CINE_tdstCineActor_ *p_stActor;
    ACP_tdxBool bFinished = 0;

    for (p_stActor = p_stCine->p_stFirstActor; p_stActor != NULL; p_stActor = p_stActor->p_stNext)
        CINE_CheckEndCineActor(p_stActor);
    for (p_stActor = p_stCine->p_stFirstActor; p_stActor != NULL && !bFinished; p_stActor = p_stActor->p_stNext) {
        if (p_stActor->bPlaying == 0)
            bFinished = 1;
    }
    if (!bFinished)
        return 1;

    for (p_stActor = p_stCine->p_stFirstActor; p_stActor != NULL && bFinished; p_stActor = p_stActor->p_stNext) {
        HIE_tdstSuperObject *hSO;
        tdst3dData *h3dData;
        tdstAnim3d *p_stAnim;
        MTH_tdxReal xFrame;

        if (p_stActor->bPlaying == 0)
            continue;
        hSO = fn_h_StandardGameGetSuperObject(p_stActor->p_stEngineObject->h_StandardGame);
        h3dData = M_hEngineObject(hSO)->h_3dData;
        if (GAM_g_stEngineStructure.ulCurrentTimerCount == h3dData->ulTimePreviousFrame)
            continue;                       /* animation déjà calculée à cette trame
                                             * EN: animation already computed this frame */
        p_stAnim = h3dData->h_CurrentState->p_stAnim;
        if (PLA_g_lFrameByFrame != 0)
            xFrame = 1.0f + h3dData->xCurrentFrame;
        else
            xFrame = (MTH_tdxReal)h3dData->ucFrameRate *
                     (MTH_tdxReal)(GAM_g_stEngineStructure.ulCurrentTimerCount - h3dData->ulStartTime) / 1000.0f;
        if (xFrame < (MTH_tdxReal)p_stAnim->uwNumberOfFrames) {
            bFinished = 0;                  /* acteur encore en cours : la cinématique continue
                                             * EN: actor still running: the cinematic continues */
        } else {
            h3dData->ucFlagEndOfAnim = 1;
            CINE_CheckEndCineActor(p_stActor);
        }
    }
    return bFinished ? 0 : 1;
}

/* 0x1aa1a0 : cinématique du niveau de ce nom (sans distinction de casse) ; NULL si aucune, ou sans liste ni
 * nom
 * EN: level cinematic with this name (case-insensitive); NULL if none, or without list or name */
CINE_tdstCine_ *CINE_fn_pFindCine(char *szName)
{
    CINE_tdstCineList_ *p_stList = GAM_g_stEngineStructure.p_stCineList;
    CINE_tdstCine_ *p_stCine;

    if (p_stList == NULL || szName == NULL)
        return NULL;
    for (p_stCine = p_stList->p_stFirst; p_stCine != NULL; p_stCine = p_stCine->p_stNext) {
        if (stricmp(szName, p_stCine->szName) == 0)
            return p_stCine;
    }
    return NULL;
}

/* ==== Vague 7 (lot fx) ==================================================================================
 * EN: ==== Wave 7 (fx batch) ================================================================================== */

#define CINE_C_ulCustomBit16 0x00010000u
#define CINE_C_ulCustomBit15 0x00008000u
#define CINE_C_ulAICustomBitInCine 0x00400000u  /* bit de ulAICustomBits effacé en fin de cinématique (supposé)
                                                 * EN: ulAICustomBits bit cleared at the end of the cinematic
                                                 * (assumed) */
#define CINE_C_ulMatrixSize 0x54                /* sizeof(MAT_tdstTransformation) */

/* 0x1a9e60 : fin de l'acteur de cinématique en cours du perso de p_stActor. Animation secondaire : finie quand
 * elle n'est plus dans la liste des animations secondaires en cours du perso. Sinon : finie au bout d'une
 * animation non répétée ; le perso perd alors ses bits de cinématique, peut être recalé sur un canal, reçoit l'état
 * et les comportements de fin. Dans les deux cas : sons de fin, et bloc de fin remis à zéro.
 * EN: end of the current cinematic actor of p_stActor's character. Secondary animation: finished when it is no
 * longer in the character's list of running secondary animations. Otherwise: finished at the end of a
 * non-repeated animation; the character then loses its cinematic bits, may be snapped back onto a channel,
 * receives the end state and behaviors. In both cases: end sounds, and end block reset to zero. */
void CINE_CheckEndCineActor(CINE_tdstCineActor_ *p_stActor)
{
    HIE_tdstSuperObject *hSO;
    tdst3dData *p_st3dData;
    CINE_tdstCineActor_ *p_stCur;
    ubiU8 bEnded = 0;

    hSO = fn_h_StandardGameGetSuperObject(p_stActor->p_stEngineObject->h_StandardGame);
    p_st3dData = M_hEngineObject(hSO)->h_3dData;
    p_stCur = p_st3dData->h_CurrentCineActor;
    if (p_stCur == NULL || p_stCur->bPlaying == 0)
        return;

    if (p_stActor->bSubAnimMode != 0) {
        tdstSubAnimInUse *p_stSubAnim;
        ubiU8 bFound = 0;

        for (p_stSubAnim = p_st3dData->stSubAnimInUse.hFirstElement; p_stSubAnim != NULL;
             p_stSubAnim = p_stSubAnim->hNextBrother)
            if (p_stSubAnim == p_stCur->hSubAnimInUse)
                bFound = 1;
        if (!bFound) {
            bEnded = 1;
            p_stCur->bPlaying = 0;
        }
    } else if (p_st3dData->ucFlagEndOfAnim != 0 && p_st3dData->ucRepeatAnimation == 0) {
        tdstStandardGame *p_stStdGame = M_hStdGame(hSO);
        CINE_tdstCineList_ *p_stList;
        tdstDynam *p_stDynam;
        tdstBrain *p_stBrain;

        bEnded = 1;
        p_stCur->bPlaying = 0;
        p_stList = GAM_g_stEngineStructure.p_stCineList;
        if (p_stList->hCameraActor == hSO)
            p_stList->hCameraActor = NULL;
        p_stCur = p_st3dData->h_CurrentCineActor;
        if (p_stCur->bKeepCustomBit16 == 0 && p_stCur->bResetCustomBit16 != 0)
            p_stStdGame->ulCustomBits &= ~CINE_C_ulCustomBit16;
        p_stCur = p_st3dData->h_CurrentCineActor;
        if (p_stCur->bKeepCustomBit15 == 0 && p_stCur->bResetCustomBit15 != 0)
            p_stStdGame->ulCustomBits &= ~CINE_C_ulCustomBit15;
        p_stStdGame->ulAICustomBits &= ~CINE_C_ulAICustomBitInCine;

        p_stCur = p_st3dData->h_CurrentCineActor;
        if (p_stCur->bSnapToChannel != 0) {
            HIE_tdstSuperObject *hChannelSO = p_st3dData->hArrayOfChannels != NULL
                                                  ? p_st3dData->hArrayOfChannels[p_stCur->uwChannel].hSuperObject
                                                  : NULL;

            if (hChannelSO != NULL) {
                p_stDynam = M_hEngineObject(hSO)->h_Dynam;
                HIE_fn_vUpdateGlobalMatrix(hSO);
                HIE_fn_vUpdateGlobalMatrix(hChannelSO);
                R3_MemMove(hSO->hGlobalMatrix, hChannelSO->hGlobalMatrix, CINE_C_ulMatrixSize);
                HIE_fn_vComputeNewRelativeMatrix(hSO);
                if (p_stDynam != NULL)
                    MEC_vImposeRotationMatrix(fn_p_stDynamGetDynamics(p_stDynam),
                                              (MAT_tdstTransformation *)hSO->hGlobalMatrix);
            }
        }
        PLA_fn_bSetNewState(hSO, p_st3dData->h_CurrentCineActor->hEndState, 1, 0, 0, 0, 0.0f, 0);

        p_stCur = p_st3dData->h_CurrentCineActor;
        if (p_stCur->bChangeIntelComport != 0 && p_stCur->p_stIntelComport != NULL) {
            tdstIntelligence *p_stIntell;

            p_stBrain = M_hEngineObject(hSO)->h_Brain;
            p_stIntell = p_stBrain->p_stMind->p_stIntelligence;
            if (p_stIntell->p_stCurrentComport != p_stCur->p_stIntelComport)
                fn_ucChangeComportIntell(p_stIntell, p_stCur->p_stIntelComport);
        }
        p_stCur = p_st3dData->h_CurrentCineActor;
        /* sic : le test porte sur le comportement de réflexe du lancement (+0x138) et non sur celui de fin
         * (p_stReflexComport, +0x148), à la différence de l'intelligence
         * EN: sic: the test is on the launch reflex behavior (+0x138) and not on the end one
         * (p_stReflexComport, +0x148), unlike the intelligence */
        if (p_stCur->bChangeReflexComport != 0 && p_stCur->p_stReflexBegin != NULL) {
            tdstIntelligence *p_stReflex;

            p_stBrain = M_hEngineObject(hSO)->h_Brain;
            p_stReflex = p_stBrain->p_stMind->p_stReflex;
            if (p_stReflex->p_stCurrentComport != p_stCur->p_stReflexComport)
                fn_ucChangeComportIntell(p_stReflex, p_stCur->p_stReflexComport);
        }
    }

    if (bEnded) {
        CINE_SendRequestsEndSounds(p_st3dData->h_CurrentCineActor);
        p_st3dData->h_CurrentCineActor->hCineState->p_stAnim = NULL;
    }
}

/* Mode de l'animation secondaire d'un acteur de cinématique (tdstSubAnimInUse.ucMode, supposé)
 * EN: Mode of a cinematic actor's secondary animation (tdstSubAnimInUse.ucMode, assumed) */
#define CINE_C_ucSubAnimModeCine 1

/* Animation secondaire de l'acteur (champ non typé : src/ai_engine/cine_v7.c en passe l'adresse à HMU_fn_vFree)
 * EN: Actor's secondary animation (untyped field: src/ai_engine/cine_v7.c passes its address to HMU_fn_vFree) */
#define CINE_M_hSubAnim(p_stActor) ((tdstSubAnimInUse *)(p_stActor)->hSubAnimInUse)

/* Accroche l'animation secondaire de l'acteur en fin de liste des animations secondaires du perso (après
 * l'avoir détachée : sans effet ici, ses liens venant d'être vidés). Le lien de l'acteur est relu à chaque
 * accès, comme l'original.
 * EN: Hooks the actor's secondary animation at the end of the character's list of secondary animations (after
 * detaching it: no effect here, its links having just been cleared). The actor's link is reread on each
 * access, like the original. */
static void CINE_fn_vAddSubAnimInUse(CINE_tdstCineActor_ *p_stActor, tdstSubAnimInUseList *p_stList)
{
    CINE_M_hSubAnim(p_stActor)->hNextBrother = NULL;
    CINE_M_hSubAnim(p_stActor)->hPrevBrother = NULL;
    CINE_M_hSubAnim(p_stActor)->hFather = NULL;
    if (CINE_M_hSubAnim(p_stActor)->hNextBrother != NULL)
        CINE_M_hSubAnim(p_stActor)->hNextBrother->hPrevBrother = CINE_M_hSubAnim(p_stActor)->hPrevBrother;
    if (CINE_M_hSubAnim(p_stActor)->hPrevBrother != NULL)
        CINE_M_hSubAnim(p_stActor)->hPrevBrother->hNextBrother = CINE_M_hSubAnim(p_stActor)->hNextBrother;
    if (CINE_M_hSubAnim(p_stActor)->hFather != NULL) {
        CINE_M_hSubAnim(p_stActor)->hFather->lNumberOfElements--;
        if (CINE_M_hSubAnim(p_stActor)->hFather->hFirstElement == CINE_M_hSubAnim(p_stActor))
            CINE_M_hSubAnim(p_stActor)->hFather->hFirstElement = CINE_M_hSubAnim(p_stActor)->hNextBrother;
        if (CINE_M_hSubAnim(p_stActor)->hFather->hLastElement == CINE_M_hSubAnim(p_stActor))
            CINE_M_hSubAnim(p_stActor)->hFather->hLastElement = CINE_M_hSubAnim(p_stActor)->hPrevBrother;
    }
    CINE_M_hSubAnim(p_stActor)->hNextBrother = NULL;
    CINE_M_hSubAnim(p_stActor)->hPrevBrother = NULL;
    CINE_M_hSubAnim(p_stActor)->hFather = NULL;
    CINE_M_hSubAnim(p_stActor)->hNextBrother = NULL;
    CINE_M_hSubAnim(p_stActor)->hPrevBrother = p_stList->hLastElement;
    CINE_M_hSubAnim(p_stActor)->hFather = p_stList;
    if (p_stList->hFirstElement == NULL)
        p_stList->hFirstElement = CINE_M_hSubAnim(p_stActor);
    else
        p_stList->hLastElement->hNextBrother = CINE_M_hSubAnim(p_stActor);
    p_stList->hLastElement = CINE_M_hSubAnim(p_stActor);
    p_stList->lNumberOfElements++;
}

/* 0x1a9750 : lance la cinématique si elle n'est pas en cours : pour chaque acteur, le perso devient l'acteur
 * en cours (heure de départ, matrices à recalculer), est placé au besoin sur un super-objet, puis joue
 * l'animation de l'acteur, soit en animation secondaire (allouée ici), soit par l'état de cinématique
 * (animation, état suivant, répétitions, vitesse) avec les comportements de lancement ; bits de cinématique
 * posés, sons de début envoyés
 *
 * EN: launches the cinematic if it is not running: for each actor, the character becomes the current actor
 * (start time, matrices to recompute), is placed on a superobject if needed, then plays the actor's
 * animation, either as a secondary animation (allocated here) or through the cinematic state (animation,
 * next state, repetitions, speed) with the launch behaviors; cinematic bits set, start sounds sent */
void fn_vLaunchEngineCinematics(CINE_tdstCine_ *p_stCine)
{
    CINE_tdstCineActor_ *p_stActor;
    HIE_tdstSuperObject *hSO, *hChild;
    tdst3dData *h3dData;
    tdstStandardGame *p_stStdGame;
    tdstDynam *p_stDynam;
    AI_tdstMind *p_stMind;
    ubiU32 ulCustomBits;

    if (CINE_fn_bIsCinePlaying(p_stCine))
        return;
    p_stCine->ulLastEvent = 0;
    for (p_stActor = p_stCine->p_stFirstActor; p_stActor != NULL; p_stActor = p_stActor->p_stNext) {
        hSO = fn_h_StandardGameGetSuperObject(p_stActor->p_stEngineObject->h_StandardGame);
        h3dData = M_hEngineObject(hSO)->h_3dData;
        h3dData->h_CurrentCineActor = p_stActor;
        p_stStdGame = M_hStdGame(hSO);
        h3dData->ulStartTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
        h3dData->lLastComputeFrame = -1;

        if (p_stActor->bSnapAtBegin != 0 && p_stActor->hSnapSuperObject != NULL) {
            p_stDynam = M_hEngineObject(hSO)->h_Dynam;
            HIE_fn_vUpdateGlobalMatrix(hSO);
            R3_MemMove(hSO->hGlobalMatrix, p_stActor->hSnapSuperObject->hGlobalMatrix, CINE_C_ulMatrixSize);
            HIE_fn_vComputeNewRelativeMatrix(hSO);
            for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
                HIE_fn_vInvalidateHierarchy(hChild);
            hSO->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;
            HIE_fn_vRefreshHierarchy(hSO);
            if (p_stDynam != NULL)
                MEC_vImposeRotationMatrix(fn_p_stDynamGetDynamics(p_stDynam), (MAT_tdstTransformation *)hSO->hGlobalMatrix);
        }
        p_stActor->bPlaying = 1;

        if (p_stActor->bSubAnimMode != 0) {
            /* L'acteur sert lui-même d'animation secondaire (tdstSubAnim : suivant, animation)
             * EN: The actor itself serves as the secondary animation (tdstSubAnim: next, animation) */
            p_stActor->hSubAnimInUse = HMU_fn_p_vMalloc(sizeof(tdstSubAnimInUse), 1);
            CINE_M_hSubAnim(p_stActor)->hSubAnim = (tdstSubAnim *)p_stActor;
            CINE_M_hSubAnim(p_stActor)->ulCustomBits = 0;
            CINE_M_hSubAnim(p_stActor)->xCurrentFrame = 0.0f;
            CINE_M_hSubAnim(p_stActor)->ucMode = CINE_C_ucSubAnimModeCine;
            CINE_M_hSubAnim(p_stActor)->ulStopAtEnd = p_stActor->ucRepeatAnimation + 1;
            CINE_M_hSubAnim(p_stActor)->ulStartTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
            fn_vInitAllSubEvents(hSO, CINE_M_hSubAnim(p_stActor));
            CINE_fn_vAddSubAnimInUse(p_stActor, &h3dData->stSubAnimInUse);
        } else {
            fn_vSetAnimInState(p_stActor->hCineState, p_stActor->p_stAnim);
            fn_vSetNextStateInState(p_stActor->hCineState,
                                    p_stActor->hEndState != p_stActor->hCineState ? p_stActor->hEndState : NULL);
            fn_vSetRepeatAnimationInState(p_stActor->hCineState, p_stActor->ucRepeatAnimation);
            fn_vSetSpeedInState(p_stActor->hCineState, p_stActor->scSpeed);
            PLA_fn_bSetNewState(hSO, p_stActor->hCineState, 1, 0, 0, 0, 0.0f, 0);
            if (p_stActor->bChangeIntelBegin != 0 && p_stActor->p_stIntelBegin != NULL) {
                p_stMind = M_hEngineObject(hSO)->h_Brain->p_stMind;
                fn_vInternalChangeComportProcedure(p_stMind->p_stIntelligence, p_stActor->p_stIntelBegin,
                                                   p_stMind->bDoingIntel == 0);
            }
            if (p_stActor->bChangeReflexBegin != 0 && p_stActor->p_stReflexBegin != NULL) {
                p_stMind = M_hEngineObject(hSO)->h_Brain->p_stMind;
                fn_vInternalChangeComportProcedure(p_stMind->p_stReflex, p_stActor->p_stReflexBegin,
                                                   p_stMind->bDoingIntel);
            }
        }

        /* sic : l'octet garde l'octet bas du bit masqué (0x10000 ou 0x8000), toujours nul ; voulu sans doute
         * « le bit était déjà posé » (CINE_CheckEndCineActor ne l'efface alors jamais)
         * EN: sic: the byte keeps the low byte of the masked bit (0x10000 or 0x8000), always zero; probably meant
         * "the bit was already set" (so CINE_CheckEndCineActor never clears it) */
        ulCustomBits = p_stStdGame->ulCustomBits;
        p_stActor->bKeepCustomBit16 = (ubiU8)(ulCustomBits & CINE_C_ulCustomBit16);
        p_stActor->bKeepCustomBit15 = (ubiU8)(ulCustomBits & CINE_C_ulCustomBit15);
        if (p_stActor->bResetCustomBit16 != 0) {
            ulCustomBits |= CINE_C_ulCustomBit16;
            p_stStdGame->ulCustomBits = ulCustomBits;
        }
        if (p_stActor->bResetCustomBit15 != 0)
            p_stStdGame->ulCustomBits = ulCustomBits | CINE_C_ulCustomBit15;
        CINE_SendRequestsBeginSounds(p_stActor);
        p_stStdGame->ulAICustomBits |= CINE_C_ulAICustomBitInCine;
    }
    p_stCine->bLaunched = 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 SND_g_lObjectTypeAmbiance = -1;   /* données+0x1213c */
ubiS32 SND_g_lObjectTypeMusic = -1;   /* données+0x12140 */
ubiS32 SND_g_lObjectTypeSound = -1;   /* données+0x12134 */
ubiS32 SND_g_lObjectTypeVoice = -1;   /* données+0x12130 */
#endif /* R3_NATIVE */
