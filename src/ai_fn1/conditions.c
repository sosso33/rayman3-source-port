/*
 * conditions.c — conditions de l'IA : fn_p_stXxx(hSO, p_stNode, p_lResult). Le résultat (vrai si non nul) est
 * rangé dans *p_lResult ; la fonction rend le nœud qui suit ses arguments.
 * La plupart commencent par chercher le perso visé (« ultra-opérateur » : soi-même ou un autre perso).
 *
 * EN: conditions.c — AI conditions: fn_p_stXxx(hSO, p_stNode, p_lResult). The result (true if nonzero) is
 * stored in *p_lResult; the function returns the node that follows its arguments.
 * Most start by looking for the targeted character ("ultra-operator": oneself or another character).
 */
#include "ai_fn1.h"

extern AI_tdstFunctionTableEntry AI_g_a_stConditionTable[];

/* Perso visé par la condition d'identifiant eCondId (hPerso : variable locale de la condition, vivante jusqu'au
 * bout, comme dans l'original)
 * EN: Character targeted by the condition of identifier eCondId (hPerso: local variable of the condition, alive to
 * the end, as in the original) */
#define M_GetConditionPerso(eCondId, hSO, hPerso) \
    fn_vGetUltraOperatorPerso(fn_ucGetConditionUltraOperator(eCondId), (hSO), &(hPerso))

/* Identifiant de la condition dont p_stNode est le premier argument
 * EN: Identifier of the condition of which p_stNode is the first argument */
#define M_CondId(p_stNode) ((p_stNode)[-1].lParam)

/* 0x33410 — l'événement donné est-il valide (non nul) | EN: is the given event valid (non-null) */
tdstNodeInterpret *fn_p_stIsEventValid(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    tdstGetSetParam stParam;
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);

    *p_lResult = stParam.uParam.lValue != 0;
    return p_stNext;
}

/* 0x334b0 — un son du type voulu (ambiance : 175, son : 176) est-il en cours
 * EN: is a sound of the wanted type (ambience: 175, sound: 176) playing */
tdstNodeInterpret *fn_p_stIsTypePlaying(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    extern ubiS32 SND_g_lObjectTypeAmbiance;
    extern ubiS32 SND_g_lObjectTypeSound;
    ubiS32 lType = 0;

    (void)hSO;
    switch (M_CondId(p_stNode)) {
    case 175:
        lType = SND_g_lObjectTypeAmbiance;
        break;
    case 176:
        lType = SND_g_lObjectTypeSound;
        break;
    }
    *p_lResult = (ubiS32)SND_fn_bIsTypePlayingSound(lType);
    return p_stNode;
}

/* 0x33580 */
tdstNodeInterpret *fn_p_stIsInStereoMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    (void)hSO;
    *p_lResult = (ubiS32)SND_fn_bGetStereoSound();
    return p_stNode;
}

/* 0x33720 — état de la carte mémoire : l'argument est évalué, le résultat n'est pas écrit (version Mac)
 * EN: memory card state: the argument is evaluated, the result is not written (Mac version) */
tdstNodeInterpret *fn_p_stCheckMCStatus(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    tdstGetSetParam stParam;

    (void)p_lResult;
    if (M_CondId(p_stNode) == 152)
        return fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownId, NULL);
    return p_stNode;
}

/* 0x337d0 — dernière erreur de la sauvegarde | EN: last error of the save */
tdstNodeInterpret *fn_p_stCheckSAV2LastError(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                             ubiS32 *p_lResult)
{
    (void)hSO;
    if (M_CondId(p_stNode) == 151) {
        *p_lResult = (ubiS32)SAV2_LastError();
        return p_stNode;
    }
    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownId, NULL);
    return p_stNode;
}

/* 0x338a0 */
tdstNodeInterpret *fn_p_stLoadInProgress(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    (void)hSO;
    *p_lResult = fn_bIsLoadInProgress();
    return p_stNode;
}

/* 0x38240 — « ultra-opérateur » de la condition (octet de drapeaux de la table des conditions)
 * EN: "ultra-operator" of the condition (flag byte of the condition table) */
ubiU8 fn_ucGetConditionUltraOperator(ubiS32 eCondId)
{
    return AI_g_a_stConditionTable[eCondId].ucFlags;
}

/* 0x33940 — bits personnalisés d'une sous-animation (condition 141)
 * EN: custom bits of a sub-animation (condition 141) */
tdstNodeInterpret *fn_p_stCheckCustomBitSubAnim(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    M_GetConditionPerso(eCondId, hSO, hPerso);
    tdstGetSetParam stParam;
    ubiU32 ulSubAnim;

    if (eCondId != 141) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownId, NULL);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulSubAnim = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    *p_lResult = (ubiS32)fn_bTestCustomBitSubAnim(hPerso, ulSubAnim, stParam.uParam.lValue);
    return p_stNode;
}

/* 0x33a70 — sous-animation : 140 n'est pas jouée, 142 est jouée, 143 approche de sa fin
 * EN: sub-animation: 140 is not being played, 142 is being played, 143 is nearing its end */
tdstNodeInterpret *fn_p_stCheckSubAnim(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    M_GetConditionPerso(eCondId, hSO, hPerso);
    tdstGetSetParam stParam;

    switch (eCondId) {
    case 140:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        *p_lResult = fn_bTestSubAnim(hPerso, stParam.uParam.lValue) == 0;
        return p_stNode;
    case 142:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        *p_lResult = (ubiS32)fn_bTestSubAnim(hPerso, stParam.uParam.lValue);
        return p_stNode;
    case 143:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        *p_lResult = (ubiS32)fn_bTestSubAnimNearEnd(hPerso, stParam.uParam.lValue);
        return p_stNode;
    }
    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownId, NULL);
    return p_stNode;
}

/* 0x33bf0 — le perso (autre que le personnage principal) est-il « trop loin » (drapeau de ses données
 * standard, testé seulement si certains bits personnalisés sont posés). Pas de données standard : résultat
 * inchangé.
 * EN: is the character (other than the main character) "too far" (flag of its standard
 * data, tested only if certain custom bits are set). No standard data: result
 * unchanged. */
tdstNodeInterpret *fn_p_stTooFarCondition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    HIE_tdstSuperObject *hPerso;
    M_GetConditionPerso(M_CondId(p_stNode), hSO, hPerso);
    tdstStandardGame *p_stStdGame;

    if (hPerso == MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode())) {
        *p_lResult = 0;
        return p_stNode;
    }
    p_stStdGame = M_hEngineObject(hPerso)->h_StandardGame;
    if (p_stStdGame == NULL)
        return p_stNode;
    if (p_stStdGame->ulCustomBits & AI_C_ulCustomBitsTooFarMask)
        *p_lResult = (p_stStdGame->ucMiscFlags & AI_C_ucMiscFlagTooFar) != 0;
    else
        *p_lResult = 0;
    return p_stNode;
}

/* 0x33d70 */
tdstNodeInterpret *fn_p_stAButtonPadJustPressed(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                ubiS32 *p_lResult)
{
    (void)hSO;
    *p_lResult = IPT_fn_bAButtonPadJustPressed();
    return p_stNode;
}

/* 0x33e20 */
tdstNodeInterpret *fn_p_stAKeyJustPressed(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    (void)hSO;
    *p_lResult = IPT_fn_bAKeyJustPressed();
    return p_stNode;
}

/* 0x33ec0 — une manette est-elle branchée (l'argument, un numéro de manette, est ignoré)
 * EN: is a gamepad plugged in (the argument, a gamepad number, is ignored) */
tdstNodeInterpret *fn_p_stAJoypadIsConnected(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                             ubiS32 *p_lResult)
{
    tdstGetSetParam stParam;
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);

    *p_lResult = IPT_fn_bIsJoystickControlAvailable();
    return p_stNext;
}

/* 0x33f70 — le perso est-il de la famille (132) ou du modèle d'IA (133) donné
 * EN: is the character of the given family (132) or AI model (133) */
tdstNodeInterpret *fn_p_stIsOf(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    M_GetConditionPerso(eCondId, hSO, hPerso);
    tdstGetSetParam stParam;
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    tdstBrain *p_stBrain;
    ubiU8 bResult;

    switch (eCondId) {
    case 132:
        *p_lResult = M_hEngineObject(hPerso)->h_3dData->h_Family == stParam.uParam.pValue;
        return p_stNext;
    case 133:
        bResult = 0;
        p_stBrain = M_hEngineObject(hPerso)->h_Brain;
        if (p_stBrain != NULL && p_stBrain->p_stMind->p_stAIModel == (void *)stParam.uParam.pValue)
            bResult = 1;
        *p_lResult = bResult;
        return p_stNext;
    }
    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownId, NULL);
    return p_stNext;
}

/* 0x340d0 — drapeaux « pas de collision avec… » du perso (127 à 131)
 * EN: "no collision with…" flags of the character (127 to 131) */
tdstNodeInterpret *fn_p_stIsCollisionFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    M_GetConditionPerso(eCondId, hSO, hPerso);
    void *p_stCollSet = M_hEngineObject(hPerso)->h_CollSet;

    switch (eCondId) {
    case 127:
        *p_lResult = fn_bCollSetGetCharacterNoCollisionWithMap(p_stCollSet);
        break;
    case 128:
        *p_lResult = fn_bCollSetGetCharacterNoCollisionWithProjectile(p_stCollSet);
        break;
    case 129:
        *p_lResult = fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter(p_stCollSet);
        break;
    case 130:
        *p_lResult = fn_bCollSetGetCharacterNoCollisionWithMainCharacter(p_stCollSet);
        break;
    case 131:
        *p_lResult = fn_bCollSetGetCharacterNoCollisionWithOtherSectors(p_stCollSet);
        break;
    }
    return p_stNode;
}

/* 0x34220 — le perso donné est-il actif | EN: is the given character active */
tdstNodeInterpret *fn_p_stIsPersoActive(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    tdstGetSetParam stParam;
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    tdstStandardGame *p_stStdGame = ((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame;

    if (p_stStdGame != NULL)
        *p_lResult = GAM_fn_bIsCharacterActive(fn_h_StandardGameGetSuperObject(p_stStdGame));
    else
        *p_lResult = 0;
    return p_stNext;
}

/* 0x342f0 — capacités : 120/121 masque donné contre valeur donnée, 122 bit donné contre valeur donnée,
 * 123/124 masque donné contre capacités du perso, 125 bit donné contre capacités du perso.
 * 121 et 124 : un bit commun suffit ; sinon tous les bits du masque. Bit hors de 0..31 : résultat faux.
 * EN: abilities: 120/121 given mask against given value, 122 given bit against given value,
 * 123/124 given mask against the character's abilities, 125 given bit against the character's abilities.
 * 121 and 124: one common bit is enough; otherwise all the bits of the mask. Bit outside 0..31: result false. */
tdstNodeInterpret *fn_p_stCheckCapabilities(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    M_GetConditionPerso(eCondId, hSO, hPerso);
    tdstGetSetParam stParam;
    ubiU32 ulCapabilities = 0;
    ubiU32 ulMask = 0;
    ubiU32 ulBit;

    *p_lResult = 0;
    switch (eCondId) {
    case 120:
    case 121:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulCapabilities = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulMask = stParam.uParam.lValue;
        break;
    case 122:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulCapabilities = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulBit = (ubiU8)stParam.uParam.lValue;
        if (ulBit >= 32)
            return p_stNode;
        ulMask = 1u << ulBit;
        break;
    case 123:
    case 124:
        ulCapabilities = fn_ulGetCapabilities(hPerso->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hPerso)
                                                                                             : NULL);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulMask = stParam.uParam.lValue;
        break;
    case 125:
        ulCapabilities = fn_ulGetCapabilities(hPerso->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hPerso)
                                                                                             : NULL);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulBit = (ubiU8)stParam.uParam.lValue;
        if (ulBit >= 32)
            return p_stNode;
        ulMask = 1u << ulBit;
        break;
    }
    if (eCondId == 121 || eCondId == 124)
        *p_lResult = (ulCapabilities & ulMask) != 0;
    else
        *p_lResult = (ulMask & ulCapabilities) == ulMask;
    return p_stNode;
}

/* 0x34530 — le perso visé est-il un fils du perso donné : par la plate-forme de sa mécanique si elle en a
 * une (bit 2 des drapeaux de fin), sinon dans la hiérarchie des super-objets
 * EN: is the targeted character a child of the given character: through the platform of its mechanics if it has
 * one (bit 2 of the end flags), otherwise in the superobject hierarchy */
tdstNodeInterpret *fn_p_stHierarchySon(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    HIE_tdstSuperObject *hPerso;
    M_GetConditionPerso(M_CondId(p_stNode), hSO, hPerso);
    tdstGetSetParam stParam;
    HIE_tdstSuperObject *hFather;
    HIE_tdstSuperObject *hChild;
    DNM_stDynamics *p_stDynamics;
    void *p_stDynam;

    *p_lResult = 0;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hFather = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame);
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    if (p_stDynam != NULL && (p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam)) != NULL
        && (p_stDynamics->ulEndFlags & DNM_C_ulEndFlagOnPlatform)) {
        if (p_stDynamics->m_hPlatform == hFather)
            *p_lResult = 1;
        return p_stNode;
    }
    for (hChild = hFather->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        if (hChild == hPerso) {
            *p_lResult = 1;
            return p_stNode;
        }
    }
    return p_stNode;
}

/* 0x34690 — le perso est-il dans une animation lissée (119) | EN: is the character in a smoothed animation (119) */
tdstNodeInterpret *fn_p_stCheckAnimSmooth(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    M_GetConditionPerso(eCondId, hSO, hPerso);

    if (eCondId == 119) {
        *p_lResult = (ubiS32)PLA_fn_bTestIfActorIsInSmoothAnim(hPerso);
        return p_stNode;
    }
    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownId, NULL);
    return p_stNode;
}

/* 0x34780 — fin d'animation (118), fin d'action (89), action courante égale à l'état donné (82)
 * EN: end of animation (118), end of action (89), current action equal to the given state (82) */
tdstNodeInterpret *fn_p_stCheckAnimEnd(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    M_GetConditionPerso(eCondId, hSO, hPerso);
    tdstGetSetParam stParam;

    switch (eCondId) {
    case 118:
        *p_lResult = (ubiS32)PLA_fn_bTestIfEndOfAnim(hPerso);
        return p_stNode;
    case 89:
        *p_lResult = (ubiS32)PLA_fn_bTestIfEndOfAction(hPerso);
        return p_stNode;
    case 82:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        *p_lResult = (ubiS32)PLA_fn_bTestCurrentAction(hPerso, (void *)stParam.uParam.pValue);
        return p_stNode;
    }
    fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownId, NULL);
    return p_stNode;
}

/* 0x348d0 — options de la mécanique du perso (91 à 114) : un bit des drapeaux (ulFlags) ou des drapeaux de fin
 * (ulEndFlags) ; 91, 92 et 112 lisent puis effacent leur bit ; 113 range en plus, si le bit est posé, le
 * vecteur m_stFallTranslation dans la variable de conception donnée (d'un perso donné ou de soi-même).
 * EN: options of the character's mechanics (91 to 114): a bit of the flags (ulFlags) or of the end flags
 * (ulEndFlags); 91, 92 and 112 read then clear their bit; 113 also stores, if the bit is set, the
 * vector m_stFallTranslation into the given design variable (of a given character or of oneself). */
tdstNodeInterpret *fn_p_stMechanicOption(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    M_GetConditionPerso(eCondId, hSO, hPerso);
    void *p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    DNM_stDynamics *p_stDyn;
    ubiU32 ulBit;
    ubiU32 ulFlags;

    if (p_stDynam == NULL || fn_p_stDynamGetDynamics(p_stDynam) == NULL) {
        *p_lResult = 0;
        return p_stNode;
    }
    p_stDyn = fn_p_stDynamGetDynamics(p_stDynam);
    switch (eCondId) {
    case 91:
    case 92:
        ulFlags = p_stDyn->ulEndFlags;
        p_stDyn->ulEndFlags = ulFlags & ~0x00010000u;
        ulBit = (ulFlags >> 16) & 1;
        break;
    case 93: ulBit = p_stDyn->ulFlags & 1; break;
    case 94: ulBit = (p_stDyn->ulFlags >> 1) & 1; break;
    case 95: ulBit = (p_stDyn->ulFlags >> 2) & 1; break;
    case 96: ulBit = (p_stDyn->ulFlags >> 3) & 1; break;
    case 97: ulBit = (p_stDyn->ulFlags >> 4) & 1; break;
    case 98: ulBit = (p_stDyn->ulFlags >> 6) & 1; break;
    case 99: ulBit = (p_stDyn->ulFlags >> 5) & 1; break;
    case 100: ulBit = (p_stDyn->ulEndFlags >> 8) & 1; break;
    case 101: ulBit = (p_stDyn->ulEndFlags >> 9) & 1; break;
    case 102: ulBit = (p_stDyn->ulEndFlags >> 9) & 1; break;
    case 103: ulBit = (p_stDyn->ulEndFlags >> 21) & 1; break;
    case 104: ulBit = (p_stDyn->ulFlags >> 7) & 1; break;
    case 105: ulBit = (p_stDyn->ulFlags >> 8) & 1; break;
    case 106: ulBit = (p_stDyn->ulFlags >> 9) & 1; break;
    case 107: ulBit = (p_stDyn->ulFlags >> 10) & 1; break;
    case 108: ulBit = (p_stDyn->ulFlags >> 11) & 1; break;
    case 109: ulBit = (p_stDyn->ulFlags >> 12) & 1; break;
    case 110: ulBit = (p_stDyn->ulEndFlags >> 5) & 1; break;
    case 111: ulBit = (p_stDyn->ulFlags >> 13) & 1; break;
    case 112:
        ulFlags = p_stDyn->ulEndFlags;
        p_stDyn->ulEndFlags = ulFlags & ~0x00002000u;
        ulBit = (ulFlags >> 13) & 1;
        break;
    case 113:
        ulBit = (p_stDyn->ulEndFlags >> 6) & 1;
        if (ulBit != 0) {
            HIE_tdstSuperObject *hTarget;
            tdstGetSetParam stValue;
            ubiU8 bOtherPerso = p_stNode->ucType == 2;
            ubiU8 ucVar;

            if (bOtherPerso)
                p_stNode = fn_p_stOperatorGetPerso(hSO, p_stNode + 1, &hTarget);
            if (!bOtherPerso)
                hTarget = hSO;
            stValue.uParam.stVector = p_stDyn->m_stFallTranslation;
            stValue.eType = AI_C_eGetSetTypeVector;
            ucVar = (ubiU8)p_stNode->lParam;
            p_stNode++;
            fn_ucSetDsgVar(ucVar, 0, M_hEngineObject(hTarget)->h_Brain->p_stMind, &stValue);
        } else {
            p_stNode = fn_p_stSkipThisArgument(p_stNode);
        }
        break;
    case 114: ulBit = (p_stDyn->ulEndFlags >> 19) & 1; break;
    default: ulBit = 0; break;
    }
    *p_lResult = ulBit != 0;
    return p_stNode;
}

/* 0x34c00 — vecteur nul : chaque composante inférieure en valeur absolue à 1e-5
 * EN: zero vector: each component less than 1e-5 in absolute value */
tdstNodeInterpret *fn_p_stNullVector(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    tdstGetSetParam stParam;
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ubiU8 bXYNull = 0;
    ubiU8 bNull = 0;

    if (M_Abs(stParam.uParam.stVector.xX) < AI_C_xNullEpsilon && M_Abs(stParam.uParam.stVector.xY) < AI_C_xNullEpsilon)
        bXYNull = 1;
    if (bXYNull && M_Abs(stParam.uParam.stVector.xZ) < AI_C_xNullEpsilon)
        bNull = 1;
    *p_lResult = bNull;
    return p_stNext;
}

/* 0x34d20 — le perso donné est-il dans le rayon du point de passage donné : 1 sauf si la distance au carré moins
 * le rayon au carré est strictement positive (original : fcmpo puis bf gt vers « 1 »). La version précédente rendait
 * l'inverse (erreur de décompilation : le banc aléatoire n'atteignait pas la comparaison, 3 999 fautes sur 4 001) ;
 * l'ODA_Director d'Intro_15 restait alors dans ODA_rul_Director_ExecuteEffect et forçait la caméra.
 * EN: is the given character within the radius of the given waypoint: 1 unless the squared distance minus
 * the squared radius is strictly positive (original: fcmpo then bf gt to "1"). The previous version returned
 * the opposite (decompilation error: the random test bench did not reach the comparison, 3,999 faults out of
 * 4,001); Intro_15's ODA_Director then stayed in ODA_rul_Director_ExecuteEffect and forced the camera. */
tdstNodeInterpret *fn_p_stCollisionWP(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    tdstGetSetParam stParam;
    HIE_tdstSuperObject *hPerso;
    WP_tdstWayPoint *p_stWayPoint;
    MTH3D_tdstVector stPosition;
    MTH3D_tdstVector *p_stPersoPos;
    MTH_tdxReal xDX, xDY, xDZ;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hPerso = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stWayPoint = (WP_tdstWayPoint *)stParam.uParam.lAddress;
    if (hPerso == NULL || p_stWayPoint == NULL) {
        *p_lResult = 0;
        return p_stNode;
    }
    if (p_stWayPoint->m_hSuperObject != NULL) {
        WP_fnv_WayPoint_ComputeLocation(p_stWayPoint, &stPosition);
        p_stPersoPos = (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hPerso->hGlobalMatrix)->stTransformMatrix.stCol_3;
        xDX = stPosition.xX - p_stPersoPos->xX;
        xDY = stPosition.xY - p_stPersoPos->xY;
        xDZ = stPosition.xZ - p_stPersoPos->xZ;
    } else {
        p_stPersoPos = (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hPerso->hGlobalMatrix)->stTransformMatrix.stCol_3;
        xDX = p_stWayPoint->m_stVertex.xX - p_stPersoPos->xX;
        xDY = p_stWayPoint->m_stVertex.xY - p_stPersoPos->xY;
        xDZ = p_stWayPoint->m_stVertex.xZ - p_stPersoPos->xZ;
    }
    if (xDZ * xDZ + (xDX * xDX + xDY * xDY) - p_stWayPoint->m_xRadius * p_stWayPoint->m_xRadius > 0.0f)
        *p_lResult = 0;
    else
        *p_lResult = 1;
    return p_stNode;
}

/* Décalage à gauche comme slw : seuls les 6 bits bas du décalage comptent, 32 et plus donnent 0
 * EN: Left shift like slw: only the 6 low bits of the shift count, 32 and above give 0 */
static ubiU32 fn_ulShiftLeftWord(ubiU32 ulValue, ubiS32 lShift)
{
    ubiU32 ulAmount = (ubiU32)lShift & 63;

    return ulAmount >= 32 ? 0 : ulValue << ulAmount;
}

/* 0x34f00 — bit personnalisé n (1 à 64) du perso (87) ; bits personnalisés de son état courant (90)
 * EN: custom bit n (1 to 64) of the character (87); custom bits of its current state (90) */
tdstNodeInterpret *fn_p_stCustomBitsCond(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = M_CondId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    M_GetConditionPerso(eCondId, hSO, hPerso);
    tdstGetSetParam stParam;
    tdstStandardGame *p_stStdGame;
    void *hState;
    ubiS32 lBit;
    ubiU32 ulMask;
    ubiU8 bResult;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    switch (eCondId) {
    case 87:
        lBit = (ubiS16)(stParam.uParam.lValue - 1);
        p_stStdGame = M_hEngineObject(hPerso)->h_StandardGame;
        if (lBit < 32)
            *p_lResult = (fn_ulShiftLeftWord(1, lBit) & p_stStdGame->ulCustomBits) != 0;
        else
            *p_lResult = (fn_ulShiftLeftWord(1, lBit - 32) & p_stStdGame->ulAICustomBits) != 0;
        break;
    case 90:
        bResult = 0;
        ulMask = stParam.uParam.lValue;
        hState = M_hEngineObject(hPerso)->h_3dData->h_CurrentState;
        if (hState != NULL && (ulMask & fn_ucGetStateCustomBits(hState)))
            bResult = 1;
        *p_lResult = bResult;
        break;
    default:
        *p_lResult = 0;
        break;
    }
    return p_stNode;
}
