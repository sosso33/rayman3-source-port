/*
 * pla_player.c — module PLA : changement d'état d'animation, calcul de l'image courante, tas de super-objets
 * et de matrices des modules d'acteurs, matrices globales des modules.
 * Globales : src/pla/globals.tsv.
 *
 * EN: pla_player.c — PLA module: animation state change, computation of the current frame, heap of superobjects
 * and matrices of actor modules, global matrices of the modules.
 * Globals: src/pla/globals.tsv.
 */
#include "pla.h"
#include "../platform/r3_port.h"
#include "../mor/mor.h"

/* Données 3D de l'acteur porté par le super-objet | EN: 3D data of the actor carried by the superobject */
#define PLA_M_3dData(hSO) (M_hEngineObject(hSO)->h_3dData)

/* Valeur « pas d'événement mécanique depuis longtemps » du compteur d'images (saturé)
 * EN: "No mechanical event for a long time" value of the frame counter (saturated) */
#define PLA_C_uwNoMechEvent 0xFFFF
/* Valeur de PLA_fn_vSetCurrFrame : image tirée au hasard | EN: Value of PLA_fn_vSetCurrFrame: randomly drawn frame */
#define PLA_C_wRandomFrame (-32768)
/* Types de super-objet portant une matrice d'animation (masque de ulTypeOfLinkedObject : 1, 8, 16)
 * EN: Superobject types carrying an animation matrix (mask of ulTypeOfLinkedObject: 1, 8, 16) */
#define PLA_C_ulTypesWithAnimMatrix 0x19
/* Bit des bits personnalisés de l'acteur : rafraîchir les matrices des modules (supposé)
 * EN: Bit of the actor's custom bits: refresh the module matrices (assumed) */
#define PLA_C_ulCustomBitRefreshModules 0x2

/* 0x190230 : l'acteur peut-il passer à cet état ? (oui s'il y est déjà, s'il existe une transition vers lui ;
 * non s'il est interdit depuis l'état voulu, ou si l'état voulu ne se quitte que par ses transitions)
 * EN: can the actor move to this state? (yes if already in it, or if there is a transition to it; no if it
 * is forbidden from the wanted state, or if the wanted state can only be left through its transitions) */
ACP_tdxBool PLA_fn_bTestNewState(HIE_tdstSuperObject *hSO, tdstState *hState)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);

    if (hState == h3dData->h_FirstStateOfAction)
        return 1;
    if (fn_hIfExistTransitionalWithTargetState(h3dData->h_WantedState, hState) != NULL)
        return 1;
    if (fn_hIfExistProhibitedState(h3dData->h_WantedState, hState) != NULL)
        return 0;
    if (h3dData->h_WantedState->ucTransitionStatusFlag == PLA_C_ucTransitionStatusMandatory)
        return 0;
    return 1;
}

/* 0x190320 : entre dans l'état (image 0) ; 0 si la famille n'a aucun état. Le tableau d'éléments 3D est
 * alloué en mode « fixe » si l'acteur appartient à la partie fixe.
 * EN: enters the state (frame 0); 0 if the family has no state. The 3D element array is allocated in "fix"
 * mode if the actor belongs to the fix part. */
ACP_tdxBool PLA_fn_vInitNewState(HIE_tdstSuperObject *hSO, tdstState *hState)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    ACP_tdxBool bForcedFixMode;

    if (h3dData->h_Family->hFirstState == NULL)
        return 0;
    h3dData->ucFlagEndState = 0;
    h3dData->ucFlagModifState = 1;
    h3dData->xCurrentFrame = 0.0f;
    h3dData->xLastFrame = -1.0f;
    h3dData->h_WantedState = hState;
    if (hState->p_stAnim != NULL) {
        bForcedFixMode = 0;
        if ((ubiU8)fn_bIsInFix(hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? hSO->hLinkedObject : NULL) &&
            !GAM_fn_bIsEngineInFixMode()) {
            GAM_fn_vSetEngineInFixMode();
            bForcedFixMode = 1;
        }
        fn_vAllocArrayOfElts3d(h3dData, hState->p_stAnim->ucNumberOfChannels);
        if (bForcedFixMode)
            GAM_fn_vSetEngineInLevelMode();
    } else {
        fn_vFreeArrayOfElts3d(h3dData);
    }
    h3dData->h_CurrentState = hState;
    fn_vUpdateCurrentActivationForCharacter(hSO);
    h3dData->h_FirstStateOfAction = hState;
    fn_v3dDataSetFrameRate(h3dData, (ubiU8)fn_scGetSpeedInState(hState));
    if (hState->p_stAnim != NULL)
        fn_vInitAllEvents(hSO, 0);
    return 1;
}

/* 0x190520 : force l'image courante (bornée à l'animation, ou tirée au hasard), puis joue l'animation.
 * Une vitesse nulle est d'abord remplacée par celle de l'état, le temps de l'appel.
 * EN: forces the current frame (clamped to the animation, or randomly drawn), then plays the animation.
 * A zero speed is first replaced by that of the state, for the duration of the call. */
void PLA_fn_vSetCurrFrame(HIE_tdstSuperObject *hSO, ubiS16 wFrame)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    ubiU8 ucSavedFrameRate = h3dData->ucFrameRate;
    ubiU8 ucFrameRate = ucSavedFrameRate;
    ubiU16 uwNbFrames = h3dData->h_CurrentState->p_stAnim->uwNumberOfFrames;
    ubiS32 lStartTime;

    if (wFrame == PLA_C_wRandomFrame)
        wFrame = (ubiS16)RND_fn_ulGetUnsignedLongRandomValue(PLA_g_ulRandomIndex, 0, uwNbFrames - 1);
    else if (wFrame < 0)
        wFrame = 0;
    else if (wFrame >= uwNbFrames)
        wFrame = (ubiS16)(uwNbFrames - 1);

    h3dData->xForcedFrame = (MTH_tdxReal)wFrame;
    h3dData->xLastFrame = (MTH_tdxReal)(wFrame - 1);
    h3dData->ucFlagModifState = 1;
    h3dData->h_WantedState = h3dData->h_CurrentState;
    h3dData->ucFlagEndOfAnim = 0;
    h3dData->ucFlagEndState = 0;
    if (ucSavedFrameRate == 0) {
        ucFrameRate = (ubiU8)fn_scGetSpeedInState(h3dData->h_CurrentState);
        fn_v3dDataSetFrameRate(h3dData, ucFrameRate);
    }
    /* départ de l'animation reculé de la durée des images déjà jouées (en ms), au plus tôt 0
     * EN: animation start moved back by the duration of the frames already played (in ms), no earlier than 0 */
    lStartTime = (ubiS32)GAM_g_stEngineStructure.ulCurrentTimerCount - wFrame * 1000 / (ubiS32)ucFrameRate;
    if (lStartTime < 0)
        lStartTime = 0;
    h3dData->ulStartTime = (ubiU32)lStartTime;
    h3dData->ulTimePreviousFrame = GAM_g_stEngineStructure.ulCurrentTimerCount - 1000 / (ubiS32)ucFrameRate;
    PLA_fn_bDoAnimPlayerForCharacter(hSO, 0, 0);
    fn_v3dDataSetFrameRate(h3dData, ucSavedFrameRate);
}

/* 0x1906d0 : comme PLA_fn_bTestNewState, puis passe à l'état à une image tirée au hasard et joue l'animation
 * (le résultat de la recherche de transition est ignoré ici)
 * EN: like PLA_fn_bTestNewState, then moves to the state at a randomly drawn frame and plays the animation
 * (the result of the transition search is ignored here) */
ACP_tdxBool PLA_fn_bSetNewStateWithRandom(HIE_tdstSuperObject *hSO, tdstState *hState)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    ubiU8 ucFrame;

    if (hState == h3dData->h_FirstStateOfAction)
        return 1;
    fn_hIfExistTransitionalWithTargetState(h3dData->h_WantedState, hState);
    if (fn_hIfExistProhibitedState(h3dData->h_WantedState, hState) != NULL)
        return 0;
    if (h3dData->h_WantedState->ucTransitionStatusFlag == PLA_C_ucTransitionStatusMandatory)
        return 0;

    h3dData->uwNbEngineFrameSinceLastMechEvent = PLA_C_uwNoMechEvent;
    h3dData->ulStartTime = 0;
    h3dData->h_StateInLastFrame = h3dData->h_CurrentState;
    hState->p_stAnim->bIsInterAnim = 0;
    h3dData->h_WantedState = hState;
    h3dData->h_FirstStateOfAction = hState;
    h3dData->ucFlagModifState = 1;
    ucFrame = (ubiU8)RND_fn_ulGetUnsignedLongRandomValue(PLA_g_ulRandomIndex, 0,
                                                         hState->p_stAnim->uwNumberOfFrames - 1);
    h3dData->xForcedFrame = (MTH_tdxReal)ucFrame;
    h3dData->xLastFrame = (MTH_tdxReal)(ucFrame - 1);
    h3dData->ulTimeDelay = 0;
    h3dData->ulTimePreviousFrame = GAM_g_stEngineStructure.ulCurrentTimerCount;
    PLA_fn_bDoAnimPlayerForCharacter(hSO, 0, 0);
    return 1;
}

/* Fin de l'image courante (commune à PLA_fn_vRefreshFrameNumber et PLA_fn_vComputeNextFrame) : une
 * animation d'une image dans un état qui boucle sur lui-même est sautée (image 0) ; sinon l'image calculée
 * est retenue.
 * EN: End of the current frame (common to PLA_fn_vRefreshFrameNumber and PLA_fn_vComputeNextFrame): a
 * one-frame animation in a state that loops on itself is skipped (frame 0); otherwise the computed frame is
 * retained. */
static void PLA_fn_vStoreCurrentFrame(tdst3dData *h3dData, tdstState *hState, tdstAnim3d *p_stAnim,
                                      MTH_tdxReal xFrame)
{
    if (p_stAnim->uwNumberOfFrames == 1 && h3dData->bStateJustModified == 0 &&
        fn_hGetNextStateInState(hState) == hState) {
        h3dData->bSkipCurrentFrame = 1;
        h3dData->xCurrentFrame = 0.0f;
    } else {
        h3dData->xCurrentFrame = xFrame;
    }
}

/* Fin d'état : animation non répétée, arrivée à sa dernière image, et sans état suivant
 * EN: End of state: non-repeated animation, at its last frame, and with no next state */
static void PLA_fn_vTestEndOfState(tdst3dData *h3dData, tdstState *hState, tdstAnim3d *p_stAnim)
{
    if (h3dData->ucRepeatAnimation != 0)
        return;
    if (p_stAnim->uwNumberOfFrames != (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame))
        return;
    if (fn_hGetNextStateInState(hState) == NULL)
        h3dData->ucFlagEndState = 1;
}

/* 0x1931f0 : recalcule l'image courante d'après l'horloge (ou avance d'une image en mode image par image) ;
 * au-delà de la fin, se cale sur la dernière image et garde le retard (en ms)
 * EN: recomputes the current frame from the clock (or advances by one frame in frame-by-frame mode); past the
 * end, settles on the last frame and keeps the lag (in ms) */
void PLA_fn_vRefreshFrameNumber(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    tdstState *hState = h3dData->h_CurrentState;
    tdstAnim3d *p_stAnim;
    ubiU8 ucFrameRate;
    MTH_tdxReal xFrame;

    if (hState == NULL)
        return;
    p_stAnim = hState->p_stAnim;
    if (p_stAnim == NULL)
        return;
    ucFrameRate = h3dData->ucFrameRate;
    if (ucFrameRate == 0)
        return;

    if (PLA_g_lFrameByFrame != 0)
        xFrame = 1.0f + h3dData->xCurrentFrame;
    else
        xFrame = (MTH_tdxReal)ucFrameRate *
                 (MTH_tdxReal)(GAM_g_stEngineStructure.ulCurrentTimerCount - h3dData->ulStartTime) / 1000.0f;

    if (xFrame < (MTH_tdxReal)p_stAnim->uwNumberOfFrames) {
        h3dData->ulTimeDelay = 0;
    } else {
        MTH_tdxReal xDuration = (MTH_tdxReal)p_stAnim->uwNumberOfFrames / (MTH_tdxReal)ucFrameRate;
        /* horloge - 1000 × durée, en une seule opération (fnmsubs)
         * EN: clock - 1000 × duration, in a single operation (fnmsubs) */
        MTH_tdxReal xEnd = -R3_FMS(1000.0f, xDuration, (MTH_tdxReal)GAM_g_stEngineStructure.ulCurrentTimerCount);

        h3dData->ulTimeDelay = R3_FloatToS32(xEnd - (MTH_tdxReal)h3dData->ulStartTime);
        xFrame = (MTH_tdxReal)(ubiS32)(p_stAnim->uwNumberOfFrames - 1);
    }
    PLA_fn_vStoreCurrentFrame(h3dData, hState, p_stAnim, xFrame);
    if (p_stAnim->uwNumberOfFrames == (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame))
        h3dData->ucFlagEndOfAnim = 1;
    PLA_fn_vTestEndOfState(h3dData, hState, p_stAnim);
}

/* 0x1922f0 : image suivante d'après l'horloge ; en fin d'animation, repart de 0 si la fin était déjà
 * signalée, sinon garde le retard (en ms) et l'image vaut le nombre d'images
 * EN: next frame from the clock; at the end of animation, restarts from 0 if the end was already signaled,
 * otherwise keeps the lag (in ms) and the frame is the number of frames */
void PLA_fn_vComputeNextFrame(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    tdstState *hState = h3dData->h_CurrentState;
    tdstAnim3d *p_stAnim;
    MTH_tdxReal xFrame;

    if (hState == NULL)
        return;
    p_stAnim = hState->p_stAnim;
    if (p_stAnim == NULL)
        return;
    h3dData->xLastFrame = h3dData->xCurrentFrame;

    if (PLA_g_lFrameByFrame != 0)
        xFrame = 1.0f + h3dData->xCurrentFrame;
    else
        xFrame = 0.001f * (MTH_tdxReal)(ubiU32)(h3dData->ucFrameRate * (GAM_g_stEngineStructure.ulCurrentTimerCount -
                                                                        h3dData->ulStartTime));

    if (xFrame < (MTH_tdxReal)p_stAnim->uwNumberOfFrames) {
        h3dData->ulTimeDelay = 0;
    } else if (h3dData->ucFlagEndOfAnim != 0) {
        xFrame = 0.0f;
        h3dData->ulTimeDelay = 0;
        h3dData->ulStartTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    } else {
        MTH_tdxReal xDuration = 1000.0f * (MTH_tdxReal)p_stAnim->uwNumberOfFrames / (MTH_tdxReal)h3dData->ucFrameRate;
        MTH_tdxReal xElapsed = (MTH_tdxReal)GAM_g_stEngineStructure.ulCurrentTimerCount -
                               (MTH_tdxReal)h3dData->ulStartTime;

        h3dData->ulTimeDelay = R3_FloatToS32(xElapsed - xDuration);
        xFrame = (MTH_tdxReal)p_stAnim->uwNumberOfFrames;
    }
    PLA_fn_vStoreCurrentFrame(h3dData, hState, p_stAnim, xFrame);
    /* fin d'animation d'après l'image calculée (et non l'image retenue)
     * EN: end of animation based on the computed frame (not the retained frame) */
    h3dData->ucFlagEndOfAnim = !(xFrame < (MTH_tdxReal)p_stAnim->uwNumberOfFrames);
    PLA_fn_vTestEndOfState(h3dData, hState, p_stAnim);
    h3dData->bStateJustModified = 0;
    h3dData->ulTimePreviousFrame = GAM_g_stEngineStructure.ulCurrentTimerCount;
}

/* 0x193480 : prépare l'image (banque de stockage, horloge de départ décalée de la pause si l'acteur n'a pas
 * été calculé, compteurs) ; renvoie 1 si l'image doit être sautée (pas d'état, animation figée, ou saut
 * demandé : la vitesse de l'image est alors transmise à la dynamique)
 * EN: prepares the frame (storage bank, start clock shifted by the pause if the actor was not computed,
 * counters); returns 1 if the frame must be skipped (no state, frozen animation, or skip requested: the
 * frame's speed is then passed to the dynamics) */
ACP_tdxBool PLA_fn_bSkipCurrentFrame(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    tdstAnim3d *p_stAnim;
    ubiS32 lStartTime;

    if (h3dData->h_CurrentState == NULL)
        return 1;
    p_stAnim = h3dData->h_CurrentState->p_stAnim;
    if (p_stAnim == NULL)
        return 0;
    if (h3dData->ucFrameRate == 0)
        return 1;
    fn_vChangeStorageBank(h3dData->h_Family->ucStorageBank);
    h3dData->ucUserEventFlags = 0;
    if (h3dData->lLastComputeFrame == 0) {
        lStartTime = (ubiS32)(GAM_g_stEngineStructure.ulCurrentTimerCount - GAM_g_stEngineStructure.ulPauseTime +
                              h3dData->ulStartTime);
        if (lStartTime < 0)
            lStartTime = 1;
        h3dData->ulStartTime = (ubiU32)lStartTime;
        h3dData->ulTimePreviousFrame = GAM_g_stEngineStructure.ulCurrentTimerCount;
    }
    h3dData->lLastComputeFrame = HIE_g_lGlobalMatrixFrameCounter;
    if (h3dData->uwNbEngineFrameSinceLastMechEvent != PLA_C_uwNoMechEvent)
        h3dData->uwNbEngineFrameSinceLastMechEvent++;
    if (h3dData->bSkipCurrentFrame == 0)
        return 0;
    if (h3dData->bDiscreetSpeed == 0 &&
        fn_p_stGetLinearSpeedVector(p_stAnim, (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame)) != NULL)
        fn_vTransferSpeedInformationPLA_DNM(hSO, h3dData->xLastFrame);
    h3dData->bSkipCurrentFrame = 0;
    return 1;
}

/* 0x191040 : matrice globale = globale du père × locale, pour ce super-objet et ses descendants ; un fils
 * dont les liens de frères bouclent sur un même super-objet est détaché de ses frères
 * EN: global matrix = parent's global × local, for this superobject and its descendants; a child whose sibling
 * links loop on one same superobject is detached from its siblings */
void PLA_fn_vRefreshGlobalMatrixOfAnimsHierarchy(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;

    if ((hSO->ulTypeOfLinkedObject & PLA_C_ulTypesWithAnimMatrix) == 0)
        return;
    MAT_fn_vCompose(hSO->hGlobalMatrix, hSO->hFather->hGlobalMatrix, hSO->hLocalMatrix);
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        hChild->hFather = hSO;
        if (hChild->hNextBrother != NULL && hChild->hNextBrother == hChild->hPrevBrother) {
            hChild->hNextBrother = NULL;
            hChild->hPrevBrother = NULL;
        }
        PLA_fn_vRefreshGlobalMatrixOfAnimsHierarchy(hChild);
    }
}

/* 0x190f40 : rafraîchit les matrices des modules de l'acteur si c'est demandé (bit personnalisé) ou si
 * l'acteur a une déformation
 * EN: refreshes the matrices of the actor's modules if requested (custom bit) or if the actor has a
 * deformation */
void PLA_fn_vRefreshGlobalMatrixUnderCharacter(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;

    if ((fn_ulStandardGameGetCustomBitsSO(hSO) & PLA_C_ulCustomBitRefreshModules) == 0) {
        ACP_tdxBool bDeformed = hSO->ulTypeOfLinkedObject == HIE_C_ulActor && PLA_M_3dData(hSO)->a2_stDeformation[0] != NULL;

        if (!bDeformed)
            return;
    }
    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        hChild->hFather = hSO;
        PLA_fn_vRefreshGlobalMatrixOfAnimsHierarchy(hChild);
    }
}

/* 0x191fb0 : prend un super-objet libre dans le tas (le 1 025e, de secours, quand le tas est plein), le
 * détache et le vide
 * EN: takes a free superobject from the heap (the 1,025th, the spare, when the heap is full), detaches it and
 * empties it */
HIE_tdstSuperObject *PLA_fn_hFindNextFreeSupObj(void)
{
    HIE_tdstSuperObject *hSO;
    ubiU32 ulNbUsed = PLA_g_ulNbSupObjUsed + 1;

    PLA_g_ulNbSupObjUsed = ulNbUsed;
    if (ulNbUsed >= PLA_C_ulNbSupObjInHeap) {
        hSO = &PLA_g_a_stSupObjHeap[PLA_C_ulNbSupObjInHeap];
    } else {
        while (PLA_g_a_uwSupObjUsed[PLA_g_ulNextFreeSupObj] != 0) {
            PLA_g_ulNextFreeSupObj++;
            if (PLA_g_ulNextFreeSupObj == PLA_C_ulNbSupObjInHeap)
                PLA_g_ulNextFreeSupObj = 0;
        }
        PLA_g_a_uwSupObjUsed[PLA_g_ulNextFreeSupObj] = 1;
        hSO = &PLA_g_a_stSupObjHeap[PLA_g_ulNextFreeSupObj];
    }
    hSO->lDrawModeMask = -1;
    hSO->ulFlags = 0;
    if (PLA_g_ulMaxSupObjUsed < PLA_g_ulNbSupObjUsed)
        PLA_g_ulMaxSupObjUsed++;
    PLA_fn_vIsolate(hSO);
    hSO->hNextBrother = NULL;
    hSO->hPrevBrother = NULL;
    hSO->hFather = NULL;
    hSO->ulTypeOfLinkedObject = MOR_C_ulTypeEmpty;
    hSO->hLinkedObject = NULL;
    return hSO;
}

/* Remet les matrices du tas à l'identité et relie chaque super-objet du tas (sans père) à sa matrice
 * EN: Resets the heap matrices to identity and links each heap superobject (with no parent) to its matrix */
static void PLA_fn_vResetHeaps(void)
{
    ubiU32 ulIndex;
    HIE_tdstSuperObject *hSO;
    MAT_tdstTransformation *p_stMatrix;

    for (ulIndex = 0; ulIndex < PLA_C_ulNbMatricesInHeap; ulIndex++)
        MAT_fn_vSetIdentity(&PLA_g_a_stMatrixHeap[ulIndex]);
    p_stMatrix = PLA_g_a_stMatrixHeap;
    for (hSO = PLA_g_a_stSupObjHeap; hSO != &PLA_g_a_stSupObjHeap[PLA_C_ulNbMatricesInHeap]; hSO++, p_stMatrix++) {
        hSO->hFather = NULL;
        hSO->hLocalMatrix = p_stMatrix;
    }
}

/* 0x192230 */
void PLA_fn_vInitHeaps(void)
{
    PLA_fn_vResetHeaps();
    PLA_g_ulNextFreeSupObj = 0;
    PLA_g_ulNbSupObjUsed = 0;
}


/* V += xCoef × p_stSpeed (produits arrondis séparément) | EN: V += xCoef × p_stSpeed (products rounded separately) */
static void PLA_fn_vAddScaledSpeed(MTH3D_tdstVector *p_stSum, MTH3D_tdstVector *p_stSpeed, MTH_tdxReal xCoef)
{
    MTH_tdxReal xX = p_stSpeed->xX * xCoef;
    MTH_tdxReal xY = xCoef * p_stSpeed->xY;
    MTH_tdxReal xZ = xCoef * p_stSpeed->xZ;

    p_stSum->xX = p_stSum->xX + xX;
    p_stSum->xY = p_stSum->xY + xY;
    p_stSum->xZ = p_stSum->xZ + xZ;
}

/* V += p_stSpeed (dans l'ordre Y, Z, X de l'original) | EN: V += p_stSpeed (in the original's Y, Z, X order) */
static void PLA_fn_vAddSpeed(MTH3D_tdstVector *p_stSum, MTH3D_tdstVector *p_stSpeed)
{
    MTH_tdxReal xY = p_stSum->xY + p_stSpeed->xY;
    MTH_tdxReal xZ = p_stSum->xZ + p_stSpeed->xZ;
    MTH_tdxReal xX = p_stSum->xX + p_stSpeed->xX;

    p_stSum->xY = xY;
    p_stSum->xZ = xZ;
    p_stSum->xX = xX;
}

/* 0x18fd40 : vitesse linéaire de l'animation entre l'image xLastFrame et l'image courante (vecteur statique ;
 * nul si l'état n'a pas d'animation).
 *  - vitesse « discrète » : somme des vitesses des images entières traversées, les images partielles des deux
 *    bouts comptées au prorata, divisée par la durée de la trame (s) ;
 *  - sinon : moyenne des vitesses des images de xLastFrame à l'image courante, × images par seconde.
 *
 * EN: linear speed of the animation between frame xLastFrame and the current frame (static vector; null if the
 * state has no animation).
 *  - "discrete" speed: sum of the speeds of the whole frames crossed, the partial frames at both ends
 *    counted pro rata, divided by the frame time (s);
 *  - otherwise: average of the speeds of the frames from xLastFrame to the current frame, × frames per
 *  second. */
MTH3D_tdstVector *PLA_fn_stGetLinearSpeedVector(HIE_tdstSuperObject *hSO, MTH_tdxReal xLastFrame)
{
    MTH3D_tdstVector *p_stSum = &PLA_g_stLinearSpeedVector;
    ubiS32 lLastFrame = R3_FloatToS32(xLastFrame);
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    tdstAnim3d *p_stAnim = h3dData->h_CurrentState->p_stAnim;
    MTH3D_tdstVector *p_stSpeed;
    ubiS32 lFrame;

    if (p_stAnim == NULL)
        return NULL;

    if (h3dData->bDiscreetSpeed != 0) {
        MTH_tdxReal xPart;
        MTH_tdxReal xInvDuration;

        p_stSum->xX = 0.0f;
        p_stSum->xY = 0.0f;
        p_stSum->xZ = 0.0f;
        for (lFrame = (ubiS16)lLastFrame + 2; lFrame <= (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame); lFrame++) {
            p_stSpeed = fn_p_stGetLinearSpeedVector(p_stAnim, (ubiU16)lFrame);
            if (p_stSpeed != NULL)
                PLA_fn_vAddSpeed(p_stSum, p_stSpeed);
        }
        /* part de l'image de départ restant à parcourir (soustraction en double, comme l'original)
         * EN: part of the start frame left to cover (subtraction in double, like the original) */
        p_stSpeed = fn_p_stGetLinearSpeedVector(p_stAnim, (ubiU16)(lLastFrame + 1));
        xPart = (MTH_tdxReal)(1.0 - (double)(xLastFrame - (MTH_tdxReal)(ubiS16)lLastFrame));
        if (p_stSpeed != NULL && xPart > 0.0f)
            PLA_fn_vAddScaledSpeed(p_stSum, p_stSpeed, xPart);
        /* part parcourue de l'image courante | EN: part of the current frame covered */
        p_stSpeed = fn_p_stGetLinearSpeedVector(p_stAnim,
                                                (ubiU16)((ubiU16)R3_FloatToS32(h3dData->xCurrentFrame) + 1));
        xPart = h3dData->xCurrentFrame - (MTH_tdxReal)(ubiU16)R3_FloatToS32(h3dData->xCurrentFrame);
        if (p_stSpeed != NULL && xPart > 0.0f)
            PLA_fn_vAddScaledSpeed(p_stSum, p_stSpeed, xPart);
        xInvDuration = 1.0f / ((MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime / 1000.0f);
        p_stSum->xX = p_stSum->xX * xInvDuration;
        p_stSum->xY = xInvDuration * p_stSum->xY;
        p_stSum->xZ = xInvDuration * p_stSum->xZ;
    } else {
        ubiS32 lNbFrames = 1;
        MTH_tdxReal xInvNbFrames;
        MTH_tdxReal xFrameRate;

        p_stSpeed = fn_p_stGetLinearSpeedVector(p_stAnim, (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame));
        if (p_stSpeed != NULL) {
            R3_CopyWord(&p_stSum->xX, &p_stSpeed->xX);
            R3_CopyWord(&p_stSum->xY, &p_stSpeed->xY);
            R3_CopyWord(&p_stSum->xZ, &p_stSpeed->xZ);
        } else {
            p_stSum->xX = 0.0f;
            p_stSum->xY = 0.0f;
            p_stSum->xZ = 0.0f;
        }
        for (lFrame = (ubiS16)lLastFrame + 1; lFrame < (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame);
             lFrame++, lNbFrames++) {
            p_stSpeed = fn_p_stGetLinearSpeedVector(p_stAnim, (ubiU16)lFrame);
            if (p_stSpeed != NULL)
                PLA_fn_vAddSpeed(p_stSum, p_stSpeed);
        }
        xInvNbFrames = 1.0f / (MTH_tdxReal)lNbFrames;
        p_stSum->xX = p_stSum->xX * xInvNbFrames;
        p_stSum->xY = xInvNbFrames * p_stSum->xY;
        p_stSum->xZ = xInvNbFrames * p_stSum->xZ;
        xFrameRate = (MTH_tdxReal)h3dData->ucFrameRate;
        p_stSum->xX = p_stSum->xX * xFrameRate;
        p_stSum->xY = p_stSum->xY * xFrameRate;
        p_stSum->xZ = p_stSum->xZ * xFrameRate;
    }
    return p_stSum;
}

/* ---- vague 4 ---- | EN: ---- wave 4 ---- */

/* 0x194b20 : toute la table des super-objets du tas est libre | EN: the whole table of heap superobjects is free */
void PLA_fn_vFirstInit(void)
{
    memset(PLA_g_a_uwSupObjUsed, 0, sizeof(PLA_g_a_uwSupObjUsed));
}

#define PLA_C_xInfiniteDistance 3.4028220466166163e+38f /* 0x7f7ffff8 */

/* Plus petite distance de l'acteur aux caméras actives (une par joueur)
 * EN: Smallest distance from the actor to the active cameras (one per player) */
static MTH_tdxReal PLA_fn_xDistToNearestCamera(HIE_tdstSuperObject *hSO)
{
    MTH_tdxReal xMin = PLA_C_xInfiniteDistance, xDist, xDX, xDY, xDZ;
    MTH4D_tdstVector *p_stObj, *p_stCam;
    HIE_tdstSuperObject *hCamera;
    ubiU8 i;

    for (i = 0; i < GAM_g_stEngineStructure.ucNumberOfPlayers; i++) {
        hCamera = CAM_fn_hGetActiveCamera(i);
        p_stObj = &((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3;
        p_stCam = &((MAT_tdstTransformation *)hCamera->hGlobalMatrix)->stTransformMatrix.stCol_3;
        xDY = p_stObj->xY - p_stCam->xY;
        xDX = p_stObj->xX - p_stCam->xX;
        xDZ = p_stObj->xZ - p_stCam->xZ;
        xDist = (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
        xMin = (xDist - xMin >= 0.0f) ? xMin : xDist;
    }
    return xMin;
}

/* 0x194840 : l'acteur est-il assez près d'une caméra pour que ses animations soient interpolées ?
 * EN: is the actor close enough to a camera for its animations to be interpolated? */
ACP_tdxBool PLA_bCheckDistForInterpol(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = M_hEngineObject(hSO)->h_3dData;

    return PLA_fn_xDistToNearestCamera(hSO) < h3dData->xDistNoInterpol;
}

/* 0x1949b0 : l'acteur est-il assez près d'une caméra pour que son morphing soit calculé ?
 * EN: is the actor close enough to a camera for its morphing to be computed? */
ACP_tdxBool PLA_bCheckDistForMorph(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = M_hEngineObject(hSO)->h_3dData;

    return PLA_fn_xDistToNearestCamera(hSO) < h3dData->xDistNoMorphing;
}

extern MTH3D_tdstMatrix PLA_g_stAngularSpeedMatrix;

/* Élément (ligne i) de M × colonne v : M.c1[i]·v.y, + M.c0[i]·v.x, + M.c2[i]·v.z
 * EN: Element (row i) of M × column v: M.c1[i]·v.y, + M.c0[i]·v.x, + M.c2[i]·v.z */
#define PLA_M_Row3(p_stM, i, p_stV) \
    R3_FMA((&(p_stM)->stCol_2.xX)[i], (p_stV)->xZ, \
           R3_FMA((&(p_stM)->stCol_0.xX)[i], (p_stV)->xX, (&(p_stM)->stCol_1.xX)[i] * (p_stV)->xY))

/* 0x18fb10 : rotation cumulée de l'animation courante de l'acteur depuis l'image xFrame (exclue) jusqu'à
 * l'image courante : produit des matrices de vitesse angulaire des images. NULL si l'état n'a pas
 * d'animation, si l'image vaut 0xFFFF, ou si aucune image n'a de vitesse angulaire.
 * EN: cumulative rotation of the actor's current animation from frame xFrame (excluded) to the current frame:
 * product of the frames' angular velocity matrices. NULL if the state has no animation, if the frame is
 * 0xFFFF, or if no frame has an angular velocity. */
MTH3D_tdstMatrix *PLA_fn_stGetAngularSpeedMatrix(HIE_tdstSuperObject *hSO, MTH_tdxReal xFrame)
{
    tdst3dData *h3dData = M_hEngineObject(hSO)->h_3dData;
    MTH3D_tdstMatrix *p_stResult = &PLA_g_stAngularSpeedMatrix;
    MTH3D_tdstMatrix stSpeed, stProduct;
    ubiU16 uwFrame = (ubiU16)R3_FloatToS32(xFrame);
    tdstAnim3d *p_stAnim = h3dData->h_CurrentState->p_stAnim;
    ACP_tdxBool bFound = 0;
    ubiS32 i;

    if (p_stAnim == NULL)
        return NULL;
    if (uwFrame == 0xFFFF)
        return NULL;
    p_stResult->stCol_0.xY = 0.0f;
    p_stResult->stCol_0.xX = 1.0f;
    p_stResult->stCol_0.xZ = 0.0f;
    p_stResult->stCol_1 = (MTH3D_tdstVector){ 0.0f, 1.0f, 0.0f };
    p_stResult->stCol_2 = (MTH3D_tdstVector){ 0.0f, 0.0f, 1.0f };
    for (i = uwFrame + 1; i <= (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame); i++) {
        if (fn_p_stGetAngularSpeedMatrix(p_stAnim, (ubiU16)i, &stSpeed) == NULL)
            continue;
        stProduct.stCol_0.xX = PLA_M_Row3(p_stResult, 0, &stSpeed.stCol_0);
        stProduct.stCol_0.xY = PLA_M_Row3(p_stResult, 1, &stSpeed.stCol_0);
        stProduct.stCol_0.xZ = PLA_M_Row3(p_stResult, 2, &stSpeed.stCol_0);
        stProduct.stCol_1.xX = PLA_M_Row3(p_stResult, 0, &stSpeed.stCol_1);
        stProduct.stCol_1.xY = PLA_M_Row3(p_stResult, 1, &stSpeed.stCol_1);
        stProduct.stCol_1.xZ = PLA_M_Row3(p_stResult, 2, &stSpeed.stCol_1);
        stProduct.stCol_2.xX = PLA_M_Row3(p_stResult, 0, &stSpeed.stCol_2);
        stProduct.stCol_2.xY = PLA_M_Row3(p_stResult, 1, &stSpeed.stCol_2);
        stProduct.stCol_2.xZ = PLA_M_Row3(p_stResult, 2, &stSpeed.stCol_2);
        R3_MemMove(p_stResult, &stProduct, sizeof(MTH3D_tdstMatrix));
        bFound = 1;
    }
    return bFound ? p_stResult : NULL;
}

/* ---- vague 6 ---- | EN: ---- wave 6 ---- */

/* Bloc lu à la fin de PLA_fn_vCreateAndInitHeaps (données+0x11e08 ; disposition et rôle inconnus)
 * EN: Block read at the end of PLA_fn_vCreateAndInitHeaps (data+0x11e08; layout and role unknown) */
typedef struct PLA_tdstHeapsCallback {
    ubiU32 ulUnknown00;                       /* +0x00 0xd4f70933 au départ | EN: +0x00 0xd4f70933 initially */
    ubiU32 ulUnknown04;                       /* +0x04 nul : appeler p_fnCallback (4 au départ et en jeu)
                                               * EN: +0x04 null: call p_fnCallback (4 initially and in game) */
    ubiU32 ulUnknown08;                       /* +0x08 */
    void (*p_fnCallback)(void);               /* +0x0c PLA_fn_vCreateAndInitHeaps au départ
                                               * EN: +0x0c PLA_fn_vCreateAndInitHeaps initially */
    ubiU32 aUnknown10[2];
} PLA_tdstHeapsCallback;

extern PLA_tdstHeapsCallback PLA_g_stHeapsCallback;

#define PLA_C_ucMemoryChannelHeaps 0

/* 0x192110 : alloue les tas des modules d'acteurs (1 025 matrices et 1 025 super-objets), les initialise, remet
 * les compteurs à zéro, puis appelle le rappel du bloc PLA_g_stHeapsCallback si son mot +0x04 est nul
 * EN: allocates the heaps of the actor modules (1,025 matrices and 1,025 superobjects), initializes them,
 * resets the counters, then calls the callback of block PLA_g_stHeapsCallback if its word +0x04 is null */
void PLA_fn_vCreateAndInitHeaps(void)
{
    PLA_g_a_stMatrixHeap = (MAT_tdstTransformation *)HMU_fn_p_vMalloc(
        PLA_C_ulNbMatricesInHeap * sizeof(MAT_tdstTransformation), PLA_C_ucMemoryChannelHeaps);
    PLA_g_a_stSupObjHeap = HIE_fn_p_stCreateSuperObjectTab(PLA_C_ulNbMatricesInHeap);
    PLA_g_ulRandomIndex = 0;
    PLA_fn_vResetHeaps();
    PLA_g_ulNextFreeSupObj = 0;
    PLA_g_ulNbSupObjUsed = 0;
    PLA_g_ulMaxSupObjUsed = 0;
    PLA_g_ulUnknown24ada8 = 0;
    /* cmplwi 0 puis bf eq : l'appel n'est fait que si le mot est NUL (en jeu il vaut 4 : pas d'appel)
     * EN: cmplwi 0 then bf eq: the call is made only if the word is NULL (in game it is 4: no call) */
    if (PLA_g_stHeapsCallback.ulUnknown04 == 0)
        PLA_g_stHeapsCallback.p_fnCallback();
}

/* ---- vague 11 : changement d'état avec transition ou interpolation ----
 * EN: ---- wave 11: state change with transition or interpolation ---- */

tdstState *fn_hGetStateToGoInTransition(tdstTransition *hTransition);
ubiU8 fn_ucGetLinkingTypeInTransition(tdstTransition *hTransition);
tdstState *fn_hMergeAnimForInterpolation(tdstAnim3d *p_stAnim, ubiU16 uwFrame, tdstState *p_stState, ubiU16 uwFrame2,
                                         HIE_tdstSuperObject *hSO, ubiU32 ulNbFrames, MTH_tdxReal xCurve);
ubiU32 PLA_fn_bSetNewState(HIE_tdstSuperObject *hSO, tdstState *p_stState, ubiU8 ucForce, ubiU8 ucNoEvent,
                           ubiU8 ucNoTransition, ubiU32 ulNbInterpolFrames, MTH_tdxReal xInterpolCurve,
                           ubiU8 ucInterpolMode);

/* Modes d'interpolation de PLA_fn_bSetNewState (image de départ dans la nouvelle animation)
 * EN: Interpolation modes of PLA_fn_bSetNewState (start frame in the new animation) */
#define PLA_C_ucInterpolNone 0         /* image 0 | EN: frame 0 */
#define PLA_C_ucInterpolSameRatio 1    /* même avancement relatif que l'animation courante
                                        * EN: same relative progress as the current animation */
#define PLA_C_ucInterpolReverseRatio 2 /* avancement relatif complémentaire | EN: complementary relative progress */
#define PLA_C_ucLinkingTypeKeepFrame 1 /* transition qui garde l'avancement de l'animation (supposé)
                                        * EN: transition that keeps the animation progress (assumed) */
#define PLA_C_xMilliseconds 1000.0f

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature (même code que AGO_fn_ulFloatToU32, src/ago)
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation (same code as AGO_fn_ulFloatToU32, src/ago) */
static ubiU32 PLA_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Heure de départ recalée sur la durée de la nouvelle animation (uwNewFrames images contre uwCurFrames), pas
 * dans le futur ; rend la nouvelle heure de départ (calcul signé sur 32 bits, comme l'original)
 * EN: Start time readjusted to the duration of the new animation (uwNewFrames frames against uwCurFrames), not
 * in the future; returns the new start time (signed 32-bit computation, like the original) */
static ubiS32 PLA_fn_lRescaleStartTime(tdst3dData *h3dData, ubiU16 uwNewFrames, ubiU16 uwCurFrames)
{
    ubiS32 lTime = (ubiS32)GAM_g_stEngineStructure.ulCurrentTimerCount;
    ubiS32 lStart;

    lStart = lTime - (ubiS32)((ubiU32)(lTime - (ubiS32)h3dData->ulStartTime) * uwNewFrames) / (ubiS32)uwCurFrames;
    if (lStart < 0)
        lStart = 0;
    return lStart;
}

/* Date de l'image précédente : départ + xFrame images à la vitesse de l'état
 * EN: Date of the previous frame: start + xFrame frames at the state's speed */
static void PLA_fn_vSetPreviousFrameTime(tdst3dData *h3dData, ubiS32 lStart, MTH_tdxReal xFrame, tdstState *hState)
{
    ubiS8 scSpeed = (ubiS8)fn_scGetSpeedInState(hState);

    h3dData->ulTimePreviousFrame =
        PLA_fn_ulFloatToU32((MTH_tdxReal)(ubiU32)lStart + PLA_C_xMilliseconds * xFrame / (MTH_tdxReal)scSpeed);
}

/* 0x190880 : passe l'acteur dans l'état p_stState (rien si c'est déjà le premier état de l'action, sauf
 * ucForce). Sans ucNoTransition, passe par la transition vers cet état s'il en existe une ; sinon, près d'une
 * caméra et avec ulNbInterpolFrames, enchaîne par une animation intermédiaire (fn_hMergeAnimForInterpolation).
 * Rend 0 si l'état est interdit depuis l'état voulu, ou si l'état voulu ne se quitte que par ses transitions ;
 * 1 sinon (l'animation est alors jouée une fois, PLA_fn_bDoAnimPlayerForCharacter).
 *
 * EN: moves the actor to state p_stState (nothing if it is already the first state of the action, unless
 * ucForce). Without ucNoTransition, goes through the transition to this state if there is one; otherwise,
 * near a camera and with ulNbInterpolFrames, chains through an intermediate animation
 * (fn_hMergeAnimForInterpolation). Returns 0 if the state is forbidden from the wanted state, or if the
 * wanted state can only be left through its transitions; 1 otherwise (the animation is then played once,
 * PLA_fn_bDoAnimPlayerForCharacter). */
ubiU32 PLA_fn_bSetNewState(HIE_tdstSuperObject *hSO, tdstState *p_stState, ubiU8 ucForce, ubiU8 ucNoEvent,
                           ubiU8 ucNoTransition, ubiU32 ulNbInterpolFrames, MTH_tdxReal xInterpolCurve,
                           ubiU8 ucInterpolMode)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    tdst3dData *h3dDataReread;
    tdstTransition *hTransition;
    tdstState *hNewState, *hCurrent;
    tdstAnim3d *p_stAnim;
    MTH_tdxReal xFrame, xLastFrame;
    ubiU16 uwFrame, uwNewFrames, uwCurFrames;
    ubiS32 lStart, i;

    if (p_stState == h3dData->h_FirstStateOfAction && ucForce == 0)
        return 1;
    if (ucNoTransition != 0) {
        hNewState = p_stState;
        hTransition = NULL;
    } else {
        hTransition = (tdstTransition *)fn_hIfExistTransitionalWithTargetState(h3dData->h_WantedState, p_stState);
        if (hTransition != NULL) {
            hNewState = fn_hGetStateToGoInTransition(hTransition);
        } else {
            hCurrent = h3dData->h_CurrentState;
            if (ulNbInterpolFrames != 0 && hCurrent != p_stState
                && PLA_fn_xDistToNearestCamera(hSO) < PLA_M_3dData(hSO)->xDistNoInterpol
                && hCurrent->p_stAnim->bIsInterAnim == 0) {
                /* enchaînement par une animation intermédiaire | EN: chaining through an intermediate animation */
                xFrame = 0.0f;
                uwFrame = 0;
                if (fn_hIfExistProhibitedState(h3dData->h_WantedState, p_stState) != NULL)
                    return 0;
                if (h3dData->h_WantedState->ucTransitionStatusFlag == PLA_C_ucTransitionStatusMandatory)
                    return 0;
                if (ucInterpolMode == PLA_C_ucInterpolSameRatio) {
                    uwNewFrames = p_stState->p_stAnim->uwNumberOfFrames;
                    xFrame = h3dData->xCurrentFrame * (MTH_tdxReal)uwNewFrames;
                    xFrame = xFrame / (MTH_tdxReal)hCurrent->p_stAnim->uwNumberOfFrames;
                    uwFrame = (ubiU16)((ubiU32)R3_FloatToS32(xFrame) + ulNbInterpolFrames);
                    if (!(uwFrame < uwNewFrames))
                        uwFrame = (ubiU16)(uwFrame % uwNewFrames);
                } else if (ucInterpolMode == PLA_C_ucInterpolReverseRatio) {
                    uwCurFrames = hCurrent->p_stAnim->uwNumberOfFrames;
                    uwNewFrames = p_stState->p_stAnim->uwNumberOfFrames;
                    xFrame = 1.0f - h3dData->xCurrentFrame / (MTH_tdxReal)uwCurFrames;
                    xFrame = xFrame * (MTH_tdxReal)uwNewFrames;
                    uwFrame = (ubiU16)((ubiU32)R3_FloatToS32(xFrame) + ulNbInterpolFrames);
                    if (!(uwFrame < uwNewFrames))
                        uwFrame = (ubiU16)(uwFrame % uwNewFrames);
                }
                hNewState = fn_hMergeAnimForInterpolation(hCurrent->p_stAnim,
                                                          (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame), p_stState,
                                                          uwFrame, hSO, ulNbInterpolFrames, xInterpolCurve);
                if (hNewState == NULL) {
                    /* pas d'animation intermédiaire : l'état est pris directement, à l'image calculée
                     * EN: no intermediate animation: the state is taken directly, at the computed frame */
                    if (ucInterpolMode != PLA_C_ucInterpolNone) {
                        xLastFrame = (MTH_tdxReal)(ubiS32)(p_stState->p_stAnim->uwNumberOfFrames - 1);
                        xFrame = (xLastFrame - xFrame >= 0.0f) ? xFrame : xLastFrame;
                        h3dData->xForcedFrame = xFrame;
                        lStart = PLA_fn_lRescaleStartTime(h3dData, p_stState->p_stAnim->uwNumberOfFrames,
                                                          h3dData->h_CurrentState->p_stAnim->uwNumberOfFrames);
                        h3dData->ulStartTime = (ubiU32)lStart;
                        h3dData->xLastFrame = xFrame;
                        PLA_fn_vSetPreviousFrameTime(h3dData, lStart, xFrame, p_stState);
                    }
                    hNewState = p_stState;
                }
            } else {
                if (fn_hIfExistProhibitedState(h3dData->h_WantedState, p_stState) != NULL)
                    return 0;
                if (h3dData->h_WantedState->ucTransitionStatusFlag == PLA_C_ucTransitionStatusMandatory)
                    return 0;
                hNewState = p_stState;
            }
        }
    }

    /* morphing de l'animation courante arrêté sur chaque canal
     * EN: morphing of the current animation stopped on each channel */
    h3dDataReread = PLA_M_3dData(hSO);
    p_stAnim = h3dDataReread->h_CurrentState->p_stAnim;
    if (p_stAnim != NULL && p_stAnim->p_stMorphData != NULL && h3dDataReread->p_stArrayOfElts3d != NULL) {
        for (i = 0; i < p_stAnim->ucNumberOfChannels; i++)
            MOR_fn_xStopMorph(hSO, h3dDataReread->p_stArrayOfElts3d[i].ucMorphChannel);
    }

    if (hTransition != NULL && fn_ucGetLinkingTypeInTransition(hTransition) == PLA_C_ucLinkingTypeKeepFrame) {
        /* transition liée : même avancement relatif dans l'animation de l'état atteint
         * EN: linked transition: same relative progress in the animation of the reached state */
        uwNewFrames = hNewState->p_stAnim->uwNumberOfFrames;
        uwCurFrames = h3dData->h_CurrentState->p_stAnim->uwNumberOfFrames;
        xFrame = h3dData->xCurrentFrame * (MTH_tdxReal)uwNewFrames;
        xFrame = xFrame / (MTH_tdxReal)uwCurFrames;
        if (!(R3_FloatToS32(xFrame) < (ubiS32)uwNewFrames))
            xFrame = (MTH_tdxReal)(ubiS32)(uwNewFrames - 1);
        lStart = PLA_fn_lRescaleStartTime(h3dData, uwNewFrames, uwCurFrames);
        h3dData->ulStartTime = (ubiU32)lStart;
        h3dData->xForcedFrame = xFrame;
        h3dData->xLastFrame = xFrame;
        PLA_fn_vSetPreviousFrameTime(h3dData, lStart, xFrame, hNewState);
    } else {
        h3dData->ulTimeDelay = 0;
        h3dData->xCurrentFrame = 0.0f;
        h3dData->ulTimePreviousFrame = GAM_g_stEngineStructure.ulCurrentTimerCount;
    }
    h3dData->bSkipCurrentFrame = 0;
    h3dData->uwNbEngineFrameSinceLastMechEvent = PLA_C_uwNoMechEvent;
    h3dData->h_StateInLastFrame = h3dData->h_CurrentState;
    h3dData->h_WantedState = hNewState;
    h3dData->h_FirstStateOfAction = p_stState;
    h3dData->ucFlagModifState = 1;
    if (hNewState->p_stAnim != NULL)
        h3dData->ucFlagEndOfAnim =
            (ubiU8)(R3_FloatToS32(h3dData->xForcedFrame) - (ubiS32)hNewState->p_stAnim->uwNumberOfFrames == 0);
    PLA_fn_bDoAnimPlayerForCharacter(hSO, 0, ucNoEvent);
    return 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_PLA_fn_vCreateAndInitHeaps[] __asm__(R3_ASM_NAME("PLA_fn_vCreateAndInitHeaps"));
MTH3D_tdstMatrix PLA_g_stAngularSpeedMatrix;   /* données+0x24a570 */
PLA_tdstHeapsCallback PLA_g_stHeapsCallback = {0xd4f70933u, 0x4u, 0x84u, (void *)r3n_PLA_fn_vCreateAndInitHeaps, {0x4u}};   /* données+0x11e08 */
#endif /* R3_NATIVE */
