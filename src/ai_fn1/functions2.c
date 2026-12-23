/*
 * functions2.c — fonctions de l'IA (suite) : personnages principaux, multijoueur, réinitialisation des acteurs,
 * super-objets, couleurs.
 * EN: functions2.c — AI functions (continued): main characters, multiplayer, actor reinitialization,
 * superobjects, colors.
 */
#include "ai_fn1.h"

#define M_FuncId(p_stNode) ((p_stNode)[-1].lParam)
#define M_SuperObjectOfPerso(lValue) \
    fn_h_StandardGameGetSuperObject(((tdstEngineObject *)(lValue))->h_StandardGame)

#define AI_C_lNbMaxActiveMainActors 4
#define AI_C_lColorComponentMax 100

extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hInactiveDynamicWorld;

static void fn_vSetInteger(tdstGetSetParam *p_stParam, ubiS32 lValue)
{
    p_stParam->uParam.lValue = lValue;
    p_stParam->eType = AI_C_eGetSetTypeBoolean;
}

/* Objet moteur d'un super-objet acteur, sinon NULL | EN: Engine object of an actor superobject, otherwise NULL */
static tdstEngineObject *fn_p_stActorOf(HIE_tdstSuperObject *hSO)
{
    return hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hSO) : NULL;
}

/* 0x39de0 — range dans a4_hActors (4 places, remises à zéro) les personnages principaux actifs (bit 2 de l'octet
 * +0x29 des données standard) ; rend leur nombre
 * EN: stores into a4_hActors (4 slots, zeroed) the active main characters (bit 2 of byte
 * +0x29 of the standard data); returns their number */
ubiS32 fn_iGetActiveMainActors(HIE_tdstSuperObject **a4_hActors)
{
    HIE_tdstSuperObject **p_hOut = a4_hActors;
    ubiS32 lCount = 0;
    void *hNode;
    HIE_tdstSuperObject *hCharacter;
    tdstEngineObject *p_stPerso;

    a4_hActors[0] = NULL;
    a4_hActors[1] = NULL;
    a4_hActors[2] = NULL;
    a4_hActors[3] = NULL;
    for (hNode = MC_fn_hGetFirstMainCharNode(); lCount < AI_C_lNbMaxActiveMainActors && hNode != NULL;
         hNode = MC_fn_hGetNextMainCharNode(hNode)) {
        hCharacter = MC_fn_hGetCharacterInMainCharacterNode(hNode);
        if (hCharacter == NULL)
            continue;
        p_stPerso = fn_p_stActorOf(hCharacter);
        if (p_stPerso != NULL && ((p_stPerso->h_StandardGame->ucMiscFlags >> 2) & 1) == 1) {
            *p_hOut++ = hCharacter;
            lCount++;
        }
    }
    return lCount;
}

/* 0x39c40 — personnages principaux actifs (110) : chacun des 4 est rangé dans la variable de conception donnée
 * (de soi-même ou d'un perso donné) si sa lecture réussit ; rend leur nombre
 * EN: active main characters (110): each of the 4 is stored into the given design variable
 * (of oneself or of a given character) if reading it succeeds; returns their number */
tdstNodeInterpret *fn_p_st_GetActiveMainActors(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *a4_hActors[AI_C_lNbMaxActiveMainActors];
    HIE_tdstSuperObject *hPerso;
    tdstGetSetParam stValue;
    AI_tdstMind *p_stMind;
    ubiS32 lCount;
    ubiS32 i;
    ubiU8 bOtherPerso;
    ubiU8 ucVar;

    if (M_FuncId(p_stNode) != 110)
        return p_stNode;
    lCount = fn_iGetActiveMainActors(a4_hActors);
    for (i = 0; i < AI_C_lNbMaxActiveMainActors; i++) {
        bOtherPerso = p_stNode->ucType == 2;
        if (bOtherPerso)
            p_stNode = fn_p_stOperatorGetPerso(hSO, p_stNode + 1, &hPerso);
        if (!bOtherPerso)
            hPerso = hSO;
        ucVar = (ubiU8)p_stNode->lParam;
        p_stNode++;
        p_stMind = M_hEngineObject(hPerso)->h_Brain->p_stMind;
        if (fn_ucGetDsgVar(ucVar, 0, p_stMind, &stValue) == 1) {
            if (a4_hActors[i] == NULL)
                AI_M_vSetNullRefParam(&stValue);
            else
                stValue.uParam.pValue = fn_p_stActorOf(a4_hActors[i]);
            fn_ucSetDsgVar(ucVar, 0, p_stMind, &stValue);
        }
    }
    fn_vSetInteger(p_stParam, lCount);
    return p_stNode;
}

/* 0x39f00 — multijoueur : nombre de joueurs (107), nombre maximal (108), fenêtre du joueur donné (109)
 * EN: multiplayer: number of players (107), maximum number (108), window of the given player (109) */
tdstNodeInterpret *fn_p_st_MultiPlayerFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stPerso;

    switch (M_FuncId(p_stNode)) {
    case 107:
        fn_vSetInteger(p_stParam, GAM_MultiVP_fn_ucGetNumberOfPlayers());
        break;
    case 108:
        fn_vSetInteger(p_stParam, GAM_MultiVP_fn_ucGetMaxNumberOfPlayers());
        break;
    case 109:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stPerso);
        fn_vSetInteger(p_stParam, GAM_MultiVP_fn_vGetViewPortFromPlayer(M_SuperObjectOfPerso(stPerso.uParam.pValue)));
        break;
    }
    return p_stNode;
}

/* 0x3a030 — réinitialise l'IA de chaque acteur de la hiérarchie (l'original déroule la récursion sur quatre
 * niveaux ; le frère suivant est lu avant de descendre dans un fils)
 * EN: reinitializes the AI of every actor of the hierarchy (the original unrolls the recursion over four
 * levels; the next sibling is read before descending into a child) */
void fn_vReinitActors(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;
    HIE_tdstSuperObject *hNext;
    tdstBrain *p_stBrain;

    if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor) {
        p_stBrain = M_hEngineObject(hSO)->h_Brain;
        if (p_stBrain != NULL)
            fn_vReinitAIWithFlags(p_stBrain->p_stMind, 0);
        return;
    }
    hChild = hSO->hFirstElement;
    hNext = HIE_fn_hForceGetSuperObjectNextBrother(hChild);
    while (hChild != NULL) {
        fn_vReinitActors(hChild);
        hChild = hNext;
        hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
    }
}

/* 0x3a400 */
void fn_vReInitAllDynamicActors(void)
{
    fn_vReinitActors(GAM_g_hDynamicWorld);
    fn_vReinitActors(GAM_g_hInactiveDynamicWorld);
}

/* 0x3a500 — bit n (0 à 31) du masque d'affichage du super-objet donné ; -1 si pas de super-objet ou n hors
 * limites
 * EN: bit n (0 to 31) of the display mask of the given superobject; -1 if no superobject or n out of
 * bounds */
tdstNodeInterpret *fn_p_st_SPO_GetDrawFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam;
    HIE_tdstSuperObject *hSPO;
    ubiS32 lBit;
    ubiS32 lResult = -1;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hSPO = (HIE_tdstSuperObject *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lBit = stParam.uParam.lValue;
    if (hSPO != NULL && lBit >= 0 && lBit <= 31)
        lResult = (hSPO->lDrawModeMask & (1u << lBit)) != 0;
    fn_vSetInteger(p_stParam, lResult);
    return p_stNode;
}

/* Composante de couleur ramenée dans [0, 100] | EN: Color component brought into [0, 100] */
static ubiS32 fn_lClampColorComponent(ubiS32 lValue)
{
    if (lValue < 0)
        return 0;
    if (lValue > AI_C_lColorComponentMax)
        return AI_C_lColorComponentMax;
    return lValue;
}

/* 0x3aba0 — somme de deux couleurs (4 composantes d'un octet, dans l'ordre de la mémoire), chaque somme
 * ramenée dans [0, 100]. Les composantes 1 et 2 du second terme sont croisées dans l'original (gardé).
 * EN: sum of two colors (4 one-byte components, in memory order), each sum
 * brought into [0, 100]. Components 1 and 2 of the second term are crossed in the original (kept). */
ubiS32 fn_lAddColor(ubiS32 lColorA, ubiS32 lColorB)
{
    AI_tdstColor stA, stB, stSum;
    ubiS32 lSum;

    R3_CopyWord(&stA, &lColorA);
    R3_CopyWord(&stB, &lColorB);
    stSum.a4_ucComponent[0] = (ubiU8)fn_lClampColorComponent(stA.a4_ucComponent[0] + stB.a4_ucComponent[0]);
    stSum.a4_ucComponent[1] = (ubiU8)fn_lClampColorComponent(stA.a4_ucComponent[1] + stB.a4_ucComponent[2]);
    stSum.a4_ucComponent[2] = (ubiU8)fn_lClampColorComponent(stA.a4_ucComponent[2] + stB.a4_ucComponent[1]);
    stSum.a4_ucComponent[3] = (ubiU8)fn_lClampColorComponent(stA.a4_ucComponent[3] + stB.a4_ucComponent[3]);
    R3_CopyWord(&lSum, &stSum);
    return lSum;
}

/* Valeur entière d'un paramètre : un réel est tronqué | EN: Integer value of a parameter: a float is truncated */
static ubiS32 fn_lGetParamAsInteger(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return R3_FloatToS32(p_stParam->uParam.xValue);
    return p_stParam->uParam.lValue;
}

/* Composante ramenée dans [0, 100], le dépassement testé d'abord
 * EN: Component brought into [0, 100], overflow tested first */
static ubiU8 fn_ucColorComponentOfParam(tdstGetSetParam *p_stParam)
{
    ubiS32 lValue = fn_lGetParamAsInteger(p_stParam);

    if (lValue > AI_C_lColorComponentMax)
        return AI_C_lColorComponentMax;
    if (lValue < 0)
        return 0;
    return (ubiU8)lValue;
}

#define M_ParamColor(p_stParam) ((AI_tdstColor *)&(p_stParam)->uParam)

/* 0x3a620 — couleurs : somme de deux couleurs (87), ajout à une composante (88 à 91), couleur RVBA (92) ou RVB
 * (93) à partir de ses composantes, lecture d'une composante (94 à 97)
 * EN: colors: sum of two colors (87), addition to a component (88 to 91), RGBA (92) or RGB
 * (93) color from its components, reading of a component (94 to 97) */
tdstNodeInterpret *fn_p_stColorFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    AI_tdstColor stAdd = {{0, 0, 0, 0}};
    tdstGetSetParam a4_stComponent[4];
    ubiS32 lColor;
    ubiS32 lAdd;
    ubiS32 lComponent = 0;
    ubiS32 i;

    switch (eFuncId) {
    case 87:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lColor = p_stParam->uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        p_stParam->uParam.lValue = fn_lAddColor(lColor, p_stParam->uParam.lValue);
        p_stParam->eType = AI_C_eGetSetTypeColor;
        return p_stNode;
    case 88:
    case 89:
    case 90:
    case 91:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lColor = p_stParam->uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        stAdd.a4_ucComponent[eFuncId - 88] = (ubiU8)fn_lGetParamAsInteger(p_stParam);
        R3_CopyWord(&lAdd, &stAdd);
        p_stParam->uParam.lValue = fn_lAddColor(lColor, lAdd);
        p_stParam->eType = AI_C_eGetSetTypeColor;
        return p_stNode;
    case 92:
    case 93:
        p_stParam->uParam.lValue = 0;
        M_ParamColor(p_stParam)->a4_ucComponent[3] = 0;
        for (i = 0; i < 3; i++) {
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &a4_stComponent[i]);
            M_ParamColor(p_stParam)->a4_ucComponent[i] = fn_ucColorComponentOfParam(&a4_stComponent[i]);
        }
        p_stParam->eType = AI_C_eGetSetTypeColor;
        if (eFuncId == 92) {
            p_stNode = fn_p_stEvalTree(hSO, p_stNode, &a4_stComponent[3]);
            M_ParamColor(p_stParam)->a4_ucComponent[3] = fn_ucColorComponentOfParam(&a4_stComponent[3]);
        }
        return p_stNode;
    case 94:
    case 95:
    case 96:
    case 97:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        lComponent = M_ParamColor(p_stParam)->a4_ucComponent[eFuncId - 94];
        break;
    }
    fn_vSetInteger(p_stParam, fn_lClampColorComponent(lComponent));
    return p_stNode;
}
