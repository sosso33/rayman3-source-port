/*
 * cine.c — module CINE : liste des cinématiques, sons de début et de fin des acteurs, fin de lecture.
 * Globales : src/cine/globals.tsv.
 */
#include "cine.h"
#include "../platform/r3_port.h"
#include "../pla/pla.h"

extern ubiS32 SND_g_lObjectTypeVoice;
extern ubiS32 SND_g_lObjectTypeSound;
extern ubiS32 SND_g_lObjectTypeAmbiance;
extern ubiS32 SND_g_lObjectTypeMusic;

#define CINE_C_lNoObject (-1)       /* son sans objet émetteur */
#define CINE_C_lPanBegin 0
#define CINE_C_lPanEnd 1

/* 0x1a93e0 : cinématique de rang lIndex (rang <= 0 : la première) */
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
 * sont comparées sur r3 par le banc. */
static ubiS32 CINE_fn_lSendSounds(HIE_tdstSuperObject *hActor, ubiU8 *a_bSound, ubiS32 *a_lEvent, ubiS32 lValue)
{
    if (a_bSound[0] != 0 && a_lEvent[0] != 0)
        lValue = SND_fn_s32SendRequestSound((ubiS32)hActor, -1, SND_g_lObjectTypeVoice, a_lEvent[0], 0, NULL);
    if (a_bSound[2] != 0 && a_lEvent[2] != 0)
        lValue = SND_fn_s32SendRequestSound(CINE_C_lNoObject, -1, SND_g_lObjectTypeAmbiance, a_lEvent[2], 0, NULL);
    if (a_bSound[1] != 0 && a_lEvent[1] != 0)
        lValue = SND_fn_s32SendRequestSound((ubiS32)hActor, -1, SND_g_lObjectTypeSound, a_lEvent[1], 0, NULL);
    if (a_bSound[3] != 0 && a_lEvent[3] != 0)
        lValue = SND_fn_s32SendRequestSound(CINE_C_lNoObject, -1, SND_g_lObjectTypeMusic, a_lEvent[3], 0, NULL);
    return lValue;
}

/* 0x1a9b70 */
ubiS32 CINE_SendRequestsBeginSounds(CINE_tdstCineActor_ *p_stActor)
{
    HIE_tdstSuperObject *hActor;

    SND_fn_vSetPan(CINE_C_lPanBegin);
    hActor = fn_h_StandardGameGetSuperObject(p_stActor->p_stEngineObject->h_StandardGame);
    return CINE_fn_lSendSounds(hActor, p_stActor->a_bBeginSound, p_stActor->a_lBeginSoundEvent, (ubiS32)hActor);
}

/* 0x1a9ce0 */
ubiS32 CINE_SendRequestsEndSounds(CINE_tdstCineActor_ *p_stActor)
{
    HIE_tdstSuperObject *hActor;
    ubiS32 lValue;

    hActor = fn_h_StandardGameGetSuperObject(p_stActor->p_stEngineObject->h_StandardGame);
    lValue = SND_fn_vSetPan(CINE_C_lPanEnd);
    return CINE_fn_lSendSounds(hActor, p_stActor->a_bEndSound, p_stActor->a_lEndSoundEvent, lValue);
}

/* 0x1aa160 : vide la liste ; l'original renvoie (sans le vouloir) l'adresse de la structure moteur dans r3 */
void *CINE_fn_pResetCineList(void)
{
    GAM_g_stEngineStructure.p_stCineList = NULL;
    return &GAM_g_stEngineStructure;
}

/* 0x1aa260 : met à jour les acteurs de la cinématique et dit si elle est encore en cours (0 : terminée).
 * Après CINE_CheckEndCineActor sur chaque acteur, la cinématique est finie s'il reste un acteur dont l'octet
 * +0x12c est nul et que tous les acteurs dont cet octet est non nul sont au bout de leur animation (ceux-là sont
 * alors marqués « fin d'animation » et repassés par CINE_CheckEndCineActor). Le parcours s'arrête au premier
 * acteur encore en cours. Image courante : même calcul que le lecteur d'animations (PLA). */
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
            continue;                       /* animation déjà calculée à cette trame */
        p_stAnim = h3dData->h_CurrentState->p_stAnim;
        if (PLA_g_lFrameByFrame != 0)
            xFrame = 1.0f + h3dData->xCurrentFrame;
        else
            xFrame = (MTH_tdxReal)h3dData->ucFrameRate *
                     (MTH_tdxReal)(GAM_g_stEngineStructure.ulCurrentTimerCount - h3dData->ulStartTime) / 1000.0f;
        if (xFrame < (MTH_tdxReal)p_stAnim->uwNumberOfFrames) {
            bFinished = 0;                  /* acteur encore en cours : la cinématique continue */
        } else {
            h3dData->ucFlagEndOfAnim = 1;
            CINE_CheckEndCineActor(p_stActor);
        }
    }
    return bFinished ? 0 : 1;
}

/* 0x1aa1a0 : cinématique du niveau de ce nom (sans distinction de casse) ; NULL si aucune, ou sans liste ni
 * nom */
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

/* ==== Vague 7 (lot fx) ================================================================================== */

#define CINE_C_ulCustomBit16 0x00010000u
#define CINE_C_ulCustomBit15 0x00008000u
#define CINE_C_ulAICustomBitInCine 0x00400000u  /* bit de ulAICustomBits effacé en fin de cinématique (supposé) */
#define CINE_C_ulMatrixSize 0x54                /* sizeof(MAT_tdstTransformation) */

/* 0x1a9e60 : fin de l'acteur de cinématique en cours du perso de p_stActor. Animation secondaire : finie quand
 * elle n'est plus dans la liste des animations secondaires en cours du perso. Sinon : finie au bout d'une
 * animation non répétée ; le perso perd alors ses bits de cinématique, peut être recalé sur un canal, reçoit l'état
 * et les comportements de fin. Dans les deux cas : sons de fin, et bloc de fin remis à zéro. */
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
        if (p_stList->hUnknown60 == hSO)
            p_stList->hUnknown60 = NULL;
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
        /* le test porte sur le champ +0x138 et non sur p_stReflexComport (+0x148), à la différence de l'intelligence
         * (sic ? rôle de +0x138 inconnu) */
        if (p_stCur->bChangeReflexComport != 0 && p_stCur->p_vUnknown138 != NULL) {
            tdstIntelligence *p_stReflex;

            p_stBrain = M_hEngineObject(hSO)->h_Brain;
            p_stReflex = p_stBrain->p_stMind->p_stReflex;
            if (p_stReflex->p_stCurrentComport != p_stCur->p_stReflexComport)
                fn_ucChangeComportIntell(p_stReflex, p_stCur->p_stReflexComport);
        }
    }

    if (bEnded) {
        CINE_SendRequestsEndSounds(p_st3dData->h_CurrentCineActor);
        p_st3dData->h_CurrentCineActor->p_stEndInfo->ulUnknown04 = 0;
    }
}
