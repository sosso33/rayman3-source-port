/*
 * pla_player.c — module PLA : changement d'état d'animation, calcul de l'image courante, tas de super-objets
 * et de matrices des modules d'acteurs, matrices globales des modules.
 * Globales : src/pla/globals.tsv.
 */
#include "pla.h"
#include "../mor/mor.h"

/* Données 3D de l'acteur porté par le super-objet */
#define PLA_M_3dData(hSO) (((PLA_tdstEngineObject_ *)(hSO)->hLinkedObject)->h3dData)

/* Valeur « pas d'événement mécanique depuis longtemps » du compteur d'images (saturé) */
#define PLA_C_uwNoMechEvent 0xFFFF
/* Valeur de PLA_fn_vSetCurrFrame : image tirée au hasard */
#define PLA_C_wRandomFrame (-32768)
/* Types de super-objet portant une matrice d'animation (masque de ulTypeOfLinkedObject : 1, 8, 16) */
#define PLA_C_ulTypesWithAnimMatrix 0x19
/* Bit des bits personnalisés de l'acteur : rafraîchir les matrices des modules (supposé) */
#define PLA_C_ulCustomBitRefreshModules 0x2

/* 0x190230 : l'acteur peut-il passer à cet état ? (oui s'il y est déjà, s'il existe une transition vers lui ;
 * non s'il est interdit depuis l'état voulu, ou si l'état voulu ne se quitte que par ses transitions) */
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
 * alloué en mode « fixe » si l'acteur appartient à la partie fixe. */
ACP_tdxBool PLA_fn_vInitNewState(HIE_tdstSuperObject *hSO, tdstState *hState)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    ACP_tdxBool bForcedFixMode;

    if (((PLA_tdstFamily_ *)h3dData->h_Family)->hFirstState == NULL)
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
 * Une vitesse nulle est d'abord remplacée par celle de l'état, le temps de l'appel. */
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
    /* départ de l'animation reculé de la durée des images déjà jouées (en ms), au plus tôt 0 */
    lStartTime = (ubiS32)PLA_g_stEngineStructure.ulCurrentTimerCount - wFrame * 1000 / (ubiS32)ucFrameRate;
    if (lStartTime < 0)
        lStartTime = 0;
    h3dData->ulStartTime = (ubiU32)lStartTime;
    h3dData->ulTimePreviousFrame = PLA_g_stEngineStructure.ulCurrentTimerCount - 1000 / (ubiS32)ucFrameRate;
    PLA_fn_bDoAnimPlayerForCharacter(hSO, 0, 0);
    fn_v3dDataSetFrameRate(h3dData, ucSavedFrameRate);
}

/* 0x1906d0 : comme PLA_fn_bTestNewState, puis passe à l'état à une image tirée au hasard et joue l'animation
 * (le résultat de la recherche de transition est ignoré ici) */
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
    hState->p_stAnim->bSmoothAnim = 0;
    h3dData->h_WantedState = hState;
    h3dData->h_FirstStateOfAction = hState;
    h3dData->ucFlagModifState = 1;
    ucFrame = (ubiU8)RND_fn_ulGetUnsignedLongRandomValue(PLA_g_ulRandomIndex, 0,
                                                         hState->p_stAnim->uwNumberOfFrames - 1);
    h3dData->xForcedFrame = (MTH_tdxReal)ucFrame;
    h3dData->xLastFrame = (MTH_tdxReal)(ucFrame - 1);
    h3dData->ulTimeDelay = 0;
    h3dData->ulTimePreviousFrame = PLA_g_stEngineStructure.ulCurrentTimerCount;
    PLA_fn_bDoAnimPlayerForCharacter(hSO, 0, 0);
    return 1;
}

/* Fin de l'image courante (commune à PLA_fn_vRefreshFrameNumber et PLA_fn_vComputeNextFrame) : une
 * animation d'une image dans un état qui boucle sur lui-même est sautée (image 0) ; sinon l'image calculée
 * est retenue. */
static void PLA_fn_vStoreCurrentFrame(tdst3dData *h3dData, tdstState *hState, PLA_tdstAnim_ *p_stAnim,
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

/* Fin d'état : animation non répétée, arrivée à sa dernière image, et sans état suivant */
static void PLA_fn_vTestEndOfState(tdst3dData *h3dData, tdstState *hState, PLA_tdstAnim_ *p_stAnim)
{
    if (h3dData->ucRepeatAnimation != 0)
        return;
    if (p_stAnim->uwNumberOfFrames != (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame))
        return;
    if (fn_hGetNextStateInState(hState) == NULL)
        h3dData->ucFlagEndState = 1;
}

/* 0x1931f0 : recalcule l'image courante d'après l'horloge (ou avance d'une image en mode image par image) ;
 * au-delà de la fin, se cale sur la dernière image et garde le retard (en ms) */
void PLA_fn_vRefreshFrameNumber(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    tdstState *hState = h3dData->h_CurrentState;
    PLA_tdstAnim_ *p_stAnim;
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
                 (MTH_tdxReal)(PLA_g_stEngineStructure.ulCurrentTimerCount - h3dData->ulStartTime) / 1000.0f;

    if (xFrame < (MTH_tdxReal)p_stAnim->uwNumberOfFrames) {
        h3dData->ulTimeDelay = 0;
    } else {
        MTH_tdxReal xDuration = (MTH_tdxReal)p_stAnim->uwNumberOfFrames / (MTH_tdxReal)ucFrameRate;
        /* horloge - 1000 × durée, en une seule opération (fnmsubs) */
        MTH_tdxReal xEnd = -R3_FMS(1000.0f, xDuration, (MTH_tdxReal)PLA_g_stEngineStructure.ulCurrentTimerCount);

        h3dData->ulTimeDelay = R3_FloatToS32(xEnd - (MTH_tdxReal)h3dData->ulStartTime);
        xFrame = (MTH_tdxReal)(ubiS32)(p_stAnim->uwNumberOfFrames - 1);
    }
    PLA_fn_vStoreCurrentFrame(h3dData, hState, p_stAnim, xFrame);
    if (p_stAnim->uwNumberOfFrames == (ubiU16)R3_FloatToS32(h3dData->xCurrentFrame))
        h3dData->ucFlagEndOfAnim = 1;
    PLA_fn_vTestEndOfState(h3dData, hState, p_stAnim);
}

/* 0x1922f0 : image suivante d'après l'horloge ; en fin d'animation, repart de 0 si la fin était déjà
 * signalée, sinon garde le retard (en ms) et l'image vaut le nombre d'images */
void PLA_fn_vComputeNextFrame(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    tdstState *hState = h3dData->h_CurrentState;
    PLA_tdstAnim_ *p_stAnim;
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
        xFrame = 0.001f * (MTH_tdxReal)(ubiU32)(h3dData->ucFrameRate * (PLA_g_stEngineStructure.ulCurrentTimerCount -
                                                                        h3dData->ulStartTime));

    if (xFrame < (MTH_tdxReal)p_stAnim->uwNumberOfFrames) {
        h3dData->ulTimeDelay = 0;
    } else if (h3dData->ucFlagEndOfAnim != 0) {
        xFrame = 0.0f;
        h3dData->ulTimeDelay = 0;
        h3dData->ulStartTime = PLA_g_stEngineStructure.ulCurrentTimerCount;
    } else {
        MTH_tdxReal xDuration = 1000.0f * (MTH_tdxReal)p_stAnim->uwNumberOfFrames / (MTH_tdxReal)h3dData->ucFrameRate;
        MTH_tdxReal xElapsed = (MTH_tdxReal)PLA_g_stEngineStructure.ulCurrentTimerCount -
                               (MTH_tdxReal)h3dData->ulStartTime;

        h3dData->ulTimeDelay = R3_FloatToS32(xElapsed - xDuration);
        xFrame = (MTH_tdxReal)p_stAnim->uwNumberOfFrames;
    }
    PLA_fn_vStoreCurrentFrame(h3dData, hState, p_stAnim, xFrame);
    /* fin d'animation d'après l'image calculée (et non l'image retenue) */
    h3dData->ucFlagEndOfAnim = !(xFrame < (MTH_tdxReal)p_stAnim->uwNumberOfFrames);
    PLA_fn_vTestEndOfState(h3dData, hState, p_stAnim);
    h3dData->bStateJustModified = 0;
    h3dData->ulTimePreviousFrame = PLA_g_stEngineStructure.ulCurrentTimerCount;
}

/* 0x193480 : prépare l'image (banque de stockage, horloge de départ décalée de la pause si l'acteur n'a pas
 * été calculé, compteurs) ; renvoie 1 si l'image doit être sautée (pas d'état, animation figée, ou saut
 * demandé : la vitesse de l'image est alors transmise à la dynamique) */
ACP_tdxBool PLA_fn_bSkipCurrentFrame(HIE_tdstSuperObject *hSO)
{
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    PLA_tdstAnim_ *p_stAnim;
    ubiS32 lStartTime;

    if (h3dData->h_CurrentState == NULL)
        return 1;
    p_stAnim = h3dData->h_CurrentState->p_stAnim;
    if (p_stAnim == NULL)
        return 0;
    if (h3dData->ucFrameRate == 0)
        return 1;
    fn_vChangeStorageBank(((PLA_tdstFamily_ *)h3dData->h_Family)->ucStorageBank);
    h3dData->ucUserEventFlags = 0;
    if (h3dData->lLastComputeFrame == 0) {
        lStartTime = (ubiS32)(PLA_g_stEngineStructure.ulCurrentTimerCount - PLA_g_stEngineStructure.ulPauseTimerCount +
                              h3dData->ulStartTime);
        if (lStartTime < 0)
            lStartTime = 1;
        h3dData->ulStartTime = (ubiU32)lStartTime;
        h3dData->ulTimePreviousFrame = PLA_g_stEngineStructure.ulCurrentTimerCount;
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
 * dont les liens de frères bouclent sur un même super-objet est détaché de ses frères */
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
 * l'acteur a une déformation */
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
 * détache et le vide */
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

/* Remet les matrices du tas à l'identité et relie chaque super-objet du tas (sans père) à sa matrice */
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


/* V += xCoef × p_stSpeed (produits arrondis séparément) */
static void PLA_fn_vAddScaledSpeed(MTH3D_tdstVector *p_stSum, MTH3D_tdstVector *p_stSpeed, MTH_tdxReal xCoef)
{
    MTH_tdxReal xX = p_stSpeed->xX * xCoef;
    MTH_tdxReal xY = xCoef * p_stSpeed->xY;
    MTH_tdxReal xZ = xCoef * p_stSpeed->xZ;

    p_stSum->xX = p_stSum->xX + xX;
    p_stSum->xY = p_stSum->xY + xY;
    p_stSum->xZ = p_stSum->xZ + xZ;
}

/* V += p_stSpeed (dans l'ordre Y, Z, X de l'original) */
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
 *  - sinon : moyenne des vitesses des images de xLastFrame à l'image courante, × images par seconde. */
MTH3D_tdstVector *PLA_fn_stGetLinearSpeedVector(HIE_tdstSuperObject *hSO, MTH_tdxReal xLastFrame)
{
    MTH3D_tdstVector *p_stSum = &PLA_g_stLinearSpeedVector;
    ubiS32 lLastFrame = R3_FloatToS32(xLastFrame);
    tdst3dData *h3dData = PLA_M_3dData(hSO);
    PLA_tdstAnim_ *p_stAnim = h3dData->h_CurrentState->p_stAnim;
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
        /* part de l'image de départ restant à parcourir (soustraction en double, comme l'original) */
        p_stSpeed = fn_p_stGetLinearSpeedVector(p_stAnim, (ubiU16)(lLastFrame + 1));
        xPart = (MTH_tdxReal)(1.0 - (double)(xLastFrame - (MTH_tdxReal)(ubiS16)lLastFrame));
        if (p_stSpeed != NULL && xPart > 0.0f)
            PLA_fn_vAddScaledSpeed(p_stSum, p_stSpeed, xPart);
        /* part parcourue de l'image courante */
        p_stSpeed = fn_p_stGetLinearSpeedVector(p_stAnim,
                                                (ubiU16)((ubiU16)R3_FloatToS32(h3dData->xCurrentFrame) + 1));
        xPart = h3dData->xCurrentFrame - (MTH_tdxReal)(ubiU16)R3_FloatToS32(h3dData->xCurrentFrame);
        if (p_stSpeed != NULL && xPart > 0.0f)
            PLA_fn_vAddScaledSpeed(p_stSum, p_stSpeed, xPart);
        xInvDuration = 1.0f / ((MTH_tdxReal)PLA_g_stEngineStructure.ulUsefulDeltaTime / 1000.0f);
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
