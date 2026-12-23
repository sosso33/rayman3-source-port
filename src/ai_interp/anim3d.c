/*
 * anim3d.c — données 3D des persos : animations secondaires, drapeaux d'événements, fréquences de calcul du
 * cerveau et de l'éclairage, cadence d'animation, tableau d'éléments 3D. Globales : src/ai_interp/globals.tsv.
 * EN: anim3d.c — 3D data of the characters: secondary animations, event flags, computation frequencies of the
 * brain and lighting, animation rate, 3D element array. Globals: src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"

extern MTH_tdxReal AI_g_xGlobalAccelerationFactor;

void fn_vPushAllocModeAccordingToObject(void *p_vObject);
void GAM_fn_vPopAllocMode(void);
void fn_vInitAllSubEvents(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
void fn_vDesInitAllSubEvents(HIE_tdstSuperObject *hSO, tdstSubAnimInUse *p_stSubAnim);
ubiS32 fn_scGetSpeedInState(void *h_State); /* rend un char : déclaré int, tronqué par l'appelant (l'original n'étend
                                              * pas forcément le registre)
                                              * EN: returns a char: declared int, truncated by the caller (the
                                              * original does not necessarily extend the
                                              * register) */
ubiU8 SAI_fn_bInsertArrayInTable(void *p_vData, ubiU32 ulSize, ubiU16 uwFlags);

#define AI_C_xMinAccelerationFactor 0.1f
#define AI_C_xMillisecondsPerSecond 1000.0f
#define AI_C_uwSAIFlagsObjectMatrix 50       /* drapeaux de sauvegarde de la matrice de l'objet (supposé)
                                              * EN: save flags of the object's matrix (assumed) */

#define AI_M_p_st3dData(hSO) (M_hEngineObject(hSO)->h_3dData)

/* Animation secondaire numéro ulIndex de la famille du perso (comptage signé, comme l'original)
 * EN: Secondary animation number ulIndex of the character's family (signed counting, like the original) */
static tdstSubAnim *fn_p_stGetFamilySubAnim(tdst3dData *p_st3dData, ubiU32 ulIndex)
{
    tdstSubAnim *p_stSubAnim = p_st3dData->h_Family->hFirstSubAnim;
    ubiS32 i;

    for (i = 0; i < (ubiS32)ulIndex; i++)
        p_stSubAnim = p_stSubAnim->hNextBrother;
    return p_stSubAnim;
}

/* Retire l'élément de sa liste (LST2) | EN: Removes the element from its list (LST2) */
static void fn_vIsolateSubAnimInUse(tdstSubAnimInUse *p_stNode)
{
    if (p_stNode->hNextBrother != NULL)
        p_stNode->hNextBrother->hPrevBrother = p_stNode->hPrevBrother;
    if (p_stNode->hPrevBrother != NULL)
        p_stNode->hPrevBrother->hNextBrother = p_stNode->hNextBrother;
    if (p_stNode->hFather != NULL) {
        p_stNode->hFather->lNumberOfElements--;
        if (p_stNode->hFather->hFirstElement == p_stNode)
            p_stNode->hFather->hFirstElement = p_stNode->hNextBrother;
        if (p_stNode->hFather->hLastElement == p_stNode)
            p_stNode->hFather->hLastElement = p_stNode->hPrevBrother;
    }
    p_stNode->hNextBrother = NULL;
    p_stNode->hPrevBrother = NULL;
    p_stNode->hFather = NULL;
}

/* Image de départ ramenée dans l'animation : au plus la dernière image (fsel : NaN → dernière), au moins 0
 * EN: Start frame brought within the animation: at most the last frame (fsel: NaN → last), at least 0 */
static MTH_tdxReal fn_xClampStartFrame(tdstSubAnim *p_stSubAnim, MTH_tdxReal xFrame)
{
    ubiU16 uwNbFrames = p_stSubAnim->p_stAnim->uwNumberOfFrames;
    MTH_tdxReal xLastFrame = (MTH_tdxReal)(ubiS32)(uwNbFrames - 1);

    xFrame = ((MTH_tdxReal)uwNbFrames - xFrame >= 0.0f) ? xFrame : xLastFrame;
    if (xFrame < 0.0f)
        xFrame = 0.0f;
    return xFrame;
}

/* 0x17c640 — l'animation secondaire ulIndex est-elle en cours ? | EN: is secondary animation ulIndex running? */
ubiU8 fn_bTestSubAnim(HIE_tdstSuperObject *hSO, ubiU32 ulIndex)
{
    tdst3dData *p_st3dData = AI_M_p_st3dData(hSO);
    tdstSubAnim *p_stSubAnim = fn_p_stGetFamilySubAnim(p_st3dData, ulIndex);
    tdstSubAnimInUse *p_stNode;

    for (p_stNode = p_st3dData->stSubAnimInUse.hFirstElement; p_stNode != NULL; p_stNode = p_stNode->hNextBrother)
        if (p_stNode->hSubAnim == p_stSubAnim)
            return 1;
    return 0;
}

/* 0x17c720 — bit ulBit des bits personnalisés de l'animation secondaire ulIndex en cours (0 si elle n'est pas en
 * cours)
 * EN: bit ulBit of the custom bits of the running secondary animation ulIndex (0 if it is not running) */
ubiU8 fn_bTestCustomBitSubAnim(HIE_tdstSuperObject *hSO, ubiU32 ulIndex, ubiU32 ulBit)
{
    tdst3dData *p_st3dData = AI_M_p_st3dData(hSO);
    tdstSubAnim *p_stSubAnim = fn_p_stGetFamilySubAnim(p_st3dData, ulIndex);
    tdstSubAnimInUse *p_stNode;

    for (p_stNode = p_st3dData->stSubAnimInUse.hFirstElement; p_stNode != NULL; p_stNode = p_stNode->hNextBrother)
        if (p_stNode->hSubAnim == p_stSubAnim)
            return (p_stNode->ulCustomBits & AI_M_ulBit(ulBit)) != 0;
    return 0;
}

/* 0x17c220 — l'animation secondaire ulIndex en cours a-t-elle dépassé sa dernière image ?
 * EN: has the running secondary animation ulIndex passed its last frame? */
ubiU8 fn_bTestSubAnimNearEnd(HIE_tdstSuperObject *hSO, ubiU32 ulIndex)
{
    tdst3dData *p_st3dData = AI_M_p_st3dData(hSO);
    tdstSubAnim *p_stSubAnim = fn_p_stGetFamilySubAnim(p_st3dData, ulIndex);
    tdstSubAnimInUse *p_stNode;

    for (p_stNode = p_st3dData->stSubAnimInUse.hFirstElement; p_stNode != NULL; p_stNode = p_stNode->hNextBrother) {
        if (p_stNode->hSubAnim == p_stSubAnim) {
            ubiU32 ulElapsed = GAM_g_stEngineStructure.ulCurrentTimerCount + GAM_g_stEngineStructure.ulDeltaTimerCount
                               - p_stNode->ulStartTime;
            tdstAnim3d *p_stAnim = p_stSubAnim->p_stAnim;
            MTH_tdxReal xSeconds = (MTH_tdxReal)ulElapsed / AI_C_xMillisecondsPerSecond;
            MTH_tdxReal xFrames = xSeconds * ((MTH_tdxReal)p_stAnim->ucFrameRate * AI_g_xGlobalAccelerationFactor);
            return xFrames > (MTH_tdxReal)p_stAnim->uwNumberOfFrames;
        }
    }
    return 0;
}

/* 0x17c3e0 — l'animation secondaire ulIndex en cours s'arrêtera à sa fin
 * EN: the running secondary animation ulIndex will stop at its end */
void fn_vStopSubAnimationAtEnd(HIE_tdstSuperObject *hSO, ubiU32 ulIndex)
{
    tdst3dData *p_st3dData = AI_M_p_st3dData(hSO);
    tdstSubAnim *p_stSubAnim = fn_p_stGetFamilySubAnim(p_st3dData, ulIndex);
    tdstSubAnimInUse *p_stNode;

    for (p_stNode = p_st3dData->stSubAnimInUse.hFirstElement; p_stNode != NULL; p_stNode = p_stNode->hNextBrother) {
        if (p_stNode->hSubAnim == p_stSubAnim) {
            p_stNode->ulStopAtEnd = 1;
            return;
        }
    }
}

/* 0x17c850 — pose (bSet non nul) ou efface le bit ulBit des animations secondaires ulIndex en cours ; le suivant
 * de chaque élément est lu avant de le traiter
 * EN: sets (bSet non-zero) or clears bit ulBit of the running secondary animations ulIndex; the next of each
 * element is read before processing it */
void fn_vSetCustombitSubAnim(HIE_tdstSuperObject *hSO, ubiU32 ulIndex, ubiU32 ulBit, int bSet)
{
    tdst3dData *p_st3dData = AI_M_p_st3dData(hSO);
    tdstSubAnim *p_stSubAnim = fn_p_stGetFamilySubAnim(p_st3dData, ulIndex);
    tdstSubAnimInUse *p_stNode = p_st3dData->stSubAnimInUse.hFirstElement;
    tdstSubAnimInUse *p_stNext = p_stNode != NULL ? p_stNode->hNextBrother : NULL;
    ubiU32 ulMask = AI_M_ulBit(ulBit);

    while (p_stNode != NULL) {
        if (p_stNode->hSubAnim == p_stSubAnim) {
            if (bSet != 0)                   /* vague 10 : condition inversée corrigée (greffe sur Moor_60)
                                              * EN: wave 10: inverted condition fixed (grafted onto Moor_60) */
                p_stNode->ulCustomBits |= ulMask;
            else
                p_stNode->ulCustomBits &= ~ulMask;
        }
        p_stNode = p_stNext;
        p_stNext = p_stNext != NULL ? p_stNext->hNextBrother : NULL;
    }
}

/* 0x17cb90 — lance l'animation secondaire ulIndex (ou la relance si elle est déjà en cours) à partir de l'image
 * xFrame
 * EN: starts secondary animation ulIndex (or restarts it if already running) from frame xFrame */
void fn_vAddSubAnimation(HIE_tdstSuperObject *hSO, ubiU32 ulIndex, ubiU8 ucMode, ubiU32 ulStopAtEnd,
                         ubiU8 ucPriority, MTH_tdxReal xFrame)
{
    tdst3dData *p_st3dData = AI_M_p_st3dData(hSO);
    tdstSubAnim *p_stSubAnim;
    tdstSubAnimInUse *p_stNode;
    ubiU8 bRunning;

    fn_vPushAllocModeAccordingToObject(hSO);
    bRunning = fn_bTestSubAnim(hSO, ulIndex);
    if (bRunning == 1) {
        p_stSubAnim = fn_p_stGetFamilySubAnim(p_st3dData, ulIndex);
        for (p_stNode = p_st3dData->stSubAnimInUse.hFirstElement; p_stNode != NULL; p_stNode = p_stNode->hNextBrother) {
            if (p_stNode->hSubAnim == p_stSubAnim) {
                p_stNode->xCurrentFrame = fn_xClampStartFrame(p_stNode->hSubAnim, xFrame);
                p_stNode->ucMode = ucMode;
                p_stNode->ulStopAtEnd = ulStopAtEnd;
                p_stNode->ulStartTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
                fn_vInitAllSubEvents(hSO, p_stNode);
                break;
            }
        }
    } else {
        p_stSubAnim = fn_p_stGetFamilySubAnim(p_st3dData, ulIndex);
        if (p_stSubAnim != NULL) {
            tdstSubAnimInUseList *p_stAnchor = &p_st3dData->stSubAnimInUse;

            p_stNode = HMU_fn_p_vMalloc(sizeof(tdstSubAnimInUse), 1);
            p_stNode->hSubAnim = p_stSubAnim;
            p_stNode->ulCustomBits = 0;
            p_stNode->xCurrentFrame = fn_xClampStartFrame(p_stSubAnim, xFrame);
            p_stNode->ucMode = ucMode;
            p_stNode->ulStopAtEnd = ulStopAtEnd;
            p_stNode->ucPriority = ucPriority;
            p_stNode->ulStartTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
            fn_vInitAllSubEvents(hSO, p_stNode);
            p_stNode->hNextBrother = NULL;
            p_stNode->hPrevBrother = NULL;
            p_stNode->hFather = NULL;
            fn_vIsolateSubAnimInUse(p_stNode);  /* (sans effet : déjà isolé) | EN: (no effect: already isolated) */
            /* ajout en fin de liste | EN: append at the end of the list */
            p_stNode->hPrevBrother = p_stAnchor->hLastElement;
            p_stNode->hFather = p_stAnchor;
            if (p_stAnchor->hFirstElement == NULL)
                p_stAnchor->hFirstElement = p_stNode;
            else
                p_stAnchor->hLastElement->hNextBrother = p_stNode;
            p_stAnchor->hLastElement = p_stNode;
            p_stAnchor->lNumberOfElements++;
        }
    }
    GAM_fn_vPopAllocMode();
}

/* 0x17c980 — arrête l'animation secondaire ulIndex (la première en cours)
 * EN: stops secondary animation ulIndex (the first running one) */
void fn_vRemoveSubAnimation(HIE_tdstSuperObject *hSO, ubiU32 ulIndex)
{
    tdst3dData *p_st3dData = AI_M_p_st3dData(hSO);
    tdstSubAnim *p_stSubAnim;
    tdstSubAnimInUse *p_stNode, *p_stNext;

    if (!(ulIndex < p_st3dData->h_Family->ulNbSubAnim))
        return;
    fn_vPushAllocModeAccordingToObject(hSO);
    p_stSubAnim = fn_p_stGetFamilySubAnim(p_st3dData, ulIndex);
    p_stNode = p_st3dData->stSubAnimInUse.hFirstElement;
    p_stNext = p_stNode != NULL ? p_stNode->hNextBrother : NULL;
    while (p_stNode != NULL) {
        if (p_stNode->hSubAnim == p_stSubAnim) {
            fn_vIsolateSubAnimInUse(p_stNode);
            fn_vDesInitAllSubEvents(hSO, p_stNode);
            HMU_fn_vFree((void **)&p_stNode, 1);
            break;
        }
        p_stNode = p_stNext;
        p_stNext = p_stNext != NULL ? p_stNext->hNextBrother : NULL;
    }
    GAM_fn_vPopAllocMode();
}

/* 0x17c4c0 — arrête toutes les animations secondaires du perso
 * EN: stops all the secondary animations of the character */
void fn_vRemoveAllSubAnimations(HIE_tdstSuperObject *hSO)
{
    tdstSubAnimInUse *p_stNode = AI_M_p_st3dData(hSO)->stSubAnimInUse.hFirstElement;
    tdstSubAnimInUse *p_stNext = p_stNode != NULL ? p_stNode->hNextBrother : NULL;

    while (p_stNode != NULL) {
        fn_vIsolateSubAnimInUse(p_stNode);
        fn_vDesInitAllSubEvents(hSO, p_stNode);
        HMU_fn_vFree((void **)&p_stNode, 1);
        p_stNode = p_stNext;
        p_stNext = p_stNext != NULL ? p_stNext->hNextBrother : NULL;
    }
}

/* 0x17c380 — au moins une animation secondaire en cours ? | EN: at least one secondary animation running? */
ubiU8 fn_bSubAnimRunning(HIE_tdstSuperObject *hSO)
{
    return AI_M_p_st3dData(hSO)->stSubAnimInUse.lNumberOfElements > 0;
}

/* ---- Événements utilisateur ---- | EN: ---- User events ---- */

/* Recopie d'une transformation comme l'original : un mot, puis des paires de mots doubles (lfd, lfd, stfd, stfd),
 * ordre qui compte si les deux zones se recouvrent
 * EN: Copy of a transform like the original: one word, then pairs of double words (lfd, lfd, stfd, stfd), an
 * order that matters if the two areas overlap */
static void fn_vCopyTransformation(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stSrc)
{
    ubiU32 *p_ulDst = (ubiU32 *)p_stDst, *p_ulSrc = (ubiU32 *)p_stSrc;
    int i;

    p_ulDst[0] = p_ulSrc[0];
    for (i = 0; i < 5; i++) {
        unsigned long long ullA, ullB;
        __builtin_memcpy(&ullA, &p_ulSrc[1 + 4 * i], 8);
        __builtin_memcpy(&ullB, &p_ulSrc[3 + 4 * i], 8);
        __builtin_memcpy(&p_ulDst[1 + 4 * i], &ullA, 8);
        __builtin_memcpy(&p_ulDst[3 + 4 * i], &ullB, 8);
    }
}

/* 0x17d0c0 — pose ou efface le drapeau d'événement ucEvent ; mémorise la position si elle est donnée
 * EN: sets or clears event flag ucEvent; stores the position if it is given */
void fn_v3dDataSetUserEventFlag(tdst3dData *p_st3dData, ubiU8 ucEvent, int bSet, MAT_tdstTransformation *p_stPos)
{
    ubiU8 ucMask = (ubiU8)AI_M_ulBit(ucEvent);

    if (bSet != 0)
        p_st3dData->ucUserEventFlags |= ucMask;
    else
        p_st3dData->ucUserEventFlags &= (ubiU8)~ucMask;
    if (p_stPos != NULL)
        fn_vCopyTransformation(&p_st3dData->stLastEventGlobalPosition, p_stPos);
}

/* 0x17d1c0 — drapeau d'événement ucEvent ; recopie la dernière position d'événement si demandé
 * EN: event flag ucEvent; copies the last event position if requested */
ubiU8 fn_b3dDataGetUserEventFlag(tdst3dData *p_st3dData, ubiU8 ucEvent, MAT_tdstTransformation *p_stPos)
{
    ubiU8 ucMask = (ubiU8)AI_M_ulBit(ucEvent);

    if (p_stPos != NULL)
        fn_vCopyTransformation(p_stPos, &p_st3dData->stLastEventGlobalPosition);
    return p_st3dData->ucUserEventFlags & ucMask;
}

/* ---- Fréquences de calcul ---- | EN: ---- Computation frequencies ---- */

/* 0x17d500 */
void fn_v3dDataSetBrainComputationFrequency(tdst3dData *p_st3dData, ubiU8 ucFrequency)
{
    p_st3dData->ucBrainComputationFrequency = ucFrequency;
    if (p_st3dData->cBrainCounter >= (ubiS32)ucFrequency)
        p_st3dData->cBrainCounter = 0;
}

/* 0x17d380 */
void fn_v3dDataSetLightComputationFrequency(tdst3dData *p_st3dData, ubiU8 ucFrequency)
{
    p_st3dData->ucLightComputationFrequency = ucFrequency;
    if (p_st3dData->cLightCounter >= (ubiS32)ucFrequency)
        p_st3dData->cLightCounter = 0;
}

/* 0x17d2f0 — avance le compteur d'éclairage (remis à 0 quand il atteint la fréquence)
 * EN: advances the lighting counter (reset to 0 when it reaches the frequency) */
void fn_v3dDataUpdateLightCounter(HIE_tdstSuperObject *hSO)
{
    tdst3dData *p_st3dData;

    if (hSO == NULL)
        return;
    p_st3dData = AI_M_p_st3dData(hSO);
    if (p_st3dData == NULL)
        return;
    p_st3dData->cLightCounter++;
    if (p_st3dData->cLightCounter == (ubiS32)p_st3dData->ucLightComputationFrequency)
        p_st3dData->cLightCounter = 0;
}

/* 0x17d3f0 — le cerveau est-il calculé à cette image ? (oui sans données 3D)
 * EN: is the brain computed on this frame? (yes without 3D data) */
ubiU8 fn_b3dDataCanComputeBrain(HIE_tdstSuperObject *hSO)
{
    tdst3dData *p_st3dData;

    if (hSO == NULL)
        return 1;
    p_st3dData = AI_M_p_st3dData(hSO);
    if (p_st3dData == NULL)
        return 1;
    return p_st3dData->cBrainCounter == 0;
}

/* 0x17d470 — avance le compteur du cerveau (remis à 0 quand il atteint la fréquence)
 * EN: advances the brain counter (reset to 0 when it reaches the frequency) */
void fn_v3dDataUpdateBrainCounter(HIE_tdstSuperObject *hSO)
{
    tdst3dData *p_st3dData;

    if (hSO == NULL)
        return;
    p_st3dData = AI_M_p_st3dData(hSO);
    if (p_st3dData == NULL)
        return;
    p_st3dData->cBrainCounter++;
    if (p_st3dData->cBrainCounter >= (ubiS32)p_st3dData->ucBrainComputationFrequency)
        p_st3dData->cBrainCounter = 0;
}

/* ---- Cadence d'animation ---- | EN: ---- Animation rate ---- */

/* 0x17d570 — facteur global d'accélération des animations (au moins 0,1)
 * EN: global animation speed-up factor (at least 0.1) */
void fn_v3dDataSetGlobalAccelerationFactor(MTH_tdxReal xFactor)
{
    if (xFactor < AI_C_xMinAccelerationFactor)
        xFactor = AI_C_xMinAccelerationFactor;
    AI_g_xGlobalAccelerationFactor = xFactor;
}

/* Recale l'heure de départ pour garder l'image courante quand la cadence passe de ucFrameRate à ucNewRate
 * (division non signée, par zéro comprise : instruction divwu)
 * EN: Readjusts the start time to keep the current frame when the rate goes from ucFrameRate to ucNewRate
 * (unsigned division, by zero included: divwu instruction) */
static ubiU32 fn_ulRescaleStartTime(tdst3dData *p_st3dData, ubiU32 ulNewRate)
{
    ubiU32 ulNow = GAM_g_stEngineStructure.ulCurrentTimerCount;

    return ulNow - (p_st3dData->ucFrameRate * (ulNow - p_st3dData->ulStartTime)) / ulNewRate;
}

/* 0x17d6a0 — fixe la cadence d'animation (multipliée par le facteur global)
 * EN: sets the animation rate (multiplied by the global factor) */
void fn_v3dDataSetFrameRate(tdst3dData *p_st3dData, ubiU8 ucFrameRate)
{
    ubiS32 lRate = R3_FloatToS32((MTH_tdxReal)ucFrameRate * AI_g_xGlobalAccelerationFactor);

    if (ucFrameRate > 1)
        p_st3dData->ulStartTime = fn_ulRescaleStartTime(p_st3dData, (ubiU8)lRate);
    p_st3dData->ucFrameRate = (ubiU8)lRate;
}

/* 0x17d5d0 — applique un facteur (en %) et la vitesse de l'état courant à la cadence d'animation
 * EN: applies a factor (in %) and the speed of the current state to the animation rate */
void fn_v3dDataFactorFrameRate(tdst3dData *p_st3dData, ubiU32 ulFactor)
{
    ubiS8 cSpeed = (ubiS8)fn_scGetSpeedInState(p_st3dData->h_CurrentState);
    ubiU8 ucRate = (ubiU8)((ulFactor * (ubiU32)(ubiS32)cSpeed) / 100);

    if (ucRate > 1) {
        p_st3dData->ulStartTime = fn_ulRescaleStartTime(p_st3dData, ucRate);
        p_st3dData->ucFrameRate = ucRate;
    }
}

/* 0x17d820 — inscrit la matrice de l'objet dans la table de sauvegarde (SAI)
 * EN: records the object's matrix in the save table (SAI) */
void fn_v3dDataInitValueSAI(tdst3dData *p_st3dData)
{
    SAI_fn_bInsertArrayInTable(&p_st3dData->stGLIObjectMatrix, sizeof(MAT_tdstTransformation),
                               AI_C_uwSAIFlagsObjectMatrix);
}

/* ---- Tableau d'éléments 3D ---- | EN: ---- 3D element array ---- */

/* 0x17cf80 */
void fn_vFreeArrayOfElts3d(tdst3dData *p_st3dData)
{
    void *p_vArray = p_st3dData->p_stArrayOfElts3d;

    if (p_vArray != NULL)
        HMU_fn_vFree(&p_vArray, 1);
    p_st3dData->p_stArrayOfElts3d = NULL;
    p_st3dData->wSizeOfArrayOfElts3d = 0;
}

/* 0x17d010 — agrandit le tableau d'éléments 3D (6 octets par élément) s'il est trop petit
 * EN: enlarges the 3D element array (6 bytes per element) if it is too small */
void fn_vAllocArrayOfElts3d(tdst3dData *p_st3dData, ubiU16 uwSize)
{
    if (!(uwSize > p_st3dData->wSizeOfArrayOfElts3d))
        return;
    if (p_st3dData->p_stArrayOfElts3d != NULL)
        HMU_fn_vFree((void **)&p_st3dData->p_stArrayOfElts3d, 1);
    p_st3dData->p_stArrayOfElts3d = HMU_fn_p_vMalloc(uwSize * 6, 1);
    p_st3dData->wSizeOfArrayOfElts3d = uwSize;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH_tdxReal AI_g_xGlobalAccelerationFactor = 0x1.0000000000000p+0f;   /* données+0x11df4 */
#endif /* R3_NATIVE */
