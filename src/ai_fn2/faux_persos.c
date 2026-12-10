/*
 * faux_persos.c — listes de « faux » personnages (cheap characters) : un même personnage dessiné à plusieurs
 * positions, avec activation selon la distance à un objet de référence ; procédures et fonctions de l'IA.
 */
#include "ai_fn2.h"

#define AI_C_eProcCheapOptionsFlag 848
#define AI_C_eProcCheapActivate 846           /* 846 : activer, autre : désactiver */
#define AI_C_eProcCheapNearDistance 836       /* 836 : distance « trop près », autre : « trop loin » */
#define AI_C_eFuncCheapGetNearest 139
#define AI_C_eFuncCheapGetFarthest 140
#define AI_C_eFuncCheapGetReactivated 141

#define AI_C_ucCheapModeRemoveNearest 0x1
#define AI_C_ucCheapModeRemoveFarthest 0x2
#define AI_C_ucCheapModeFarthestForever 3     /* les deux bits : l'instance éloignée est désactivée pour de bon */
#define AI_C_lCheapTestRemoved 2              /* résultat du test : une instance a été désactivée */

#define AI_C_xAuraMax 255.0f
#define AI_C_xInv255 0.003921568859368563f    /* 1 / 255 */
#define AI_C_xFarInit 1.0e9f                  /* distance de départ de la recherche de la plus proche */
#define AI_C_xDefaultSqNear 1.0f
#define AI_C_xDefaultSqFar 10.0f

/* Ajoute une instance active à la position donnée. Chaque champ est écrit via l'indice relu, et chaque
 * coordonnée lue juste avant son écriture, comme l'original (une instance hors bornes recouvre le compteur). */
static void fn_vAddInstance(tdstCheapCharacterList *p_stList, const MTH3D_tdstVector *p_stPosition)
{
    p_stList->a_stInstances[p_stList->ulNbInstances].stPosition.xX = p_stPosition->xX;
    p_stList->a_stInstances[p_stList->ulNbInstances].stPosition.xY = p_stPosition->xY;
    p_stList->a_stInstances[p_stList->ulNbInstances].stPosition.xZ = p_stPosition->xZ;
    p_stList->a_stInstances[p_stList->ulNbInstances].xUnknown0c = 0.0f;
    p_stList->a_stInstances[p_stList->ulNbInstances].xDirY = 0.0f;
    p_stList->a_stInstances[p_stList->ulNbInstances].xDirX = 0.0f;
    p_stList->a_stInstances[p_stList->ulNbInstances].cActive = 1;
    p_stList->a_stInstances[p_stList->ulNbInstances].ulDeactivationTime = 0;
    p_stList->ulNbInstances++;
}

/* 0x54ca0 — aura de la liste : matériau, couleur (z ramené au minimum des trois composantes), deux
 * coefficients dont la somme est bornée à 255, rangés divisés par 255 */
void AddCheapCharacterListAura(ubiU32 ulList, GLI_tdstMaterial *hMaterial, MTH3D_tdstVector *p_stColor,
                               MTH_tdxReal xA, MTH_tdxReal xB)
{
    tdstCheapCharacterList *p_stList = &HIE_g_a_stCheapCharacterLists[ulList];
    MTH_tdxReal xValue, xMin;

    xValue = p_stColor->xX;
    if (xValue - p_stColor->xZ < 0.0f)
        p_stColor->xZ = xValue;
    xValue = p_stColor->xY;
    if (xValue - p_stColor->xZ < 0.0f)
        p_stColor->xZ = xValue;
    xMin = (xA - xB >= 0.0f) ? xB : xA;   /* fsel */
    if (xA + xMin > AI_C_xAuraMax)
        xMin = AI_C_xAuraMax - xA;
    p_stList->hAuraMaterial = hMaterial;
    p_stList->stAuraColor.xX = p_stColor->xX;
    p_stList->stAuraColor.xY = p_stColor->xY;
    p_stList->stAuraColor.xZ = p_stColor->xZ;
    p_stList->xAuraA = AI_C_xInv255 * xA;
    p_stList->xAuraB = AI_C_xInv255 * xMin;
    p_stList->ulUnknown540 = 0;
}

/* 0x54a90 — cherche les instances actives la plus proche et la plus éloignée de la référence ; désactive la
 * plus proche si elle est assez près (mode bit 0), sinon la plus éloignée si elle est assez loin (bit 1).
 * Rend 2 si une instance a été désactivée, 0 sinon. */
ubiU32 TestPositionOfCheapCharacter(ubiU32 ulList, HIE_tdstSuperObject *hReference)
{
    tdstCheapCharacterList *p_stList = &HIE_g_a_stCheapCharacterLists[ulList];
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    MTH3D_tdstVector *p_stRef;
    MTH_tdxReal xMin = AI_C_xFarInit, xMax = 0.0f, xDX, xDY, xDZ, xSqDist;
    ubiU32 i, ulTime;

    p_stList->ulFarthest = HIE_C_lMaxCheapCharacters;
    p_stList->ulNearest = HIE_C_lMaxCheapCharacters;
    p_stRef = AI_M_pstTranslation(AI_M_hGlobalMatrix(hReference));
    for (i = 0; i < p_stList->ulNbInstances; i++) {
        HIE_tdstCheapCharacter *p_stInst = &p_stList->a_stInstances[i];

        if (p_stInst->cActive == 0)
            continue;
        xDY = p_stInst->stPosition.xY - p_stRef->xY;
        xDX = p_stInst->stPosition.xX - p_stRef->xX;
        xDZ = p_stInst->stPosition.xZ - p_stRef->xZ;
        xSqDist = R3_FMA(xDZ, xDZ, R3_FMA(xDX, xDX, xDY * xDY));
        if (xSqDist < xMin) {
            xMin = xSqDist;
            p_stList->ulNearest = i;
        }
        if (!(xSqDist < xMax)) {
            xMax = xSqDist;
            p_stList->ulFarthest = i;
        }
    }
    if ((p_stList->ucMode & AI_C_ucCheapModeRemoveNearest) && !(xMin > p_stList->xSqNearDistance)) {
        ulTime = p_stEngine->ulCurrentTimerCount;
        p_stList->a_stInstances[p_stList->ulNearest].cActive = 0;
        p_stList->a_stInstances[p_stList->ulNearest].ulDeactivationTime = ulTime;
        return AI_C_lCheapTestRemoved;
    }
    if ((p_stList->ucMode & AI_C_ucCheapModeRemoveFarthest) && !(xMax < p_stList->xSqFarDistance)) {
        p_stList->a_stInstances[p_stList->ulFarthest].cActive = 0;
        if (p_stList->ucMode == AI_C_ucCheapModeFarthestForever)
            p_stList->a_stInstances[p_stList->ulFarthest].ulDeactivationTime = 0;
        else
            p_stList->a_stInstances[p_stList->ulFarthest].ulDeactivationTime = p_stEngine->ulCurrentTimerCount;
        return AI_C_lCheapTestRemoved;
    }
    return 0;
}

/* 0x54f60 — initialise une liste (au plus 40 instances) */
void InitCheapCharacterList(ubiU32 ulList, ubiU32 ulMaxInstances, HIE_tdstSuperObject *hCharacter)
{
    tdstCheapCharacterList *p_stList = &HIE_g_a_stCheapCharacterLists[ulList];

    p_stList->ulNbInstances = 0;
    if (ulMaxInstances > HIE_C_lMaxCheapCharacters)
        ulMaxInstances = HIE_C_lMaxCheapCharacters;
    p_stList->ulMaxInstances = ulMaxInstances;
    p_stList->hCharacter = hCharacter;
    p_stList->xSqNearDistance = AI_C_xDefaultSqNear;
    p_stList->xSqFarDistance = AI_C_xDefaultSqFar;
    p_stList->ulReactivationDelay = 0;
    p_stList->ucMode = AI_C_ucCheapModeRemoveNearest;
    p_stList->ulFlags = 0;
    p_stList->ulUnknown544 = 0;
    p_stList->ulUnknown548 = 0;
    p_stList->hAuraMaterial = NULL;
    p_stList->ulUnknown540 = 0;
}

/* 0x54c40 */
void ActivateCheapCharacter(ubiU32 ulList, ubiU32 ulInstance, ubiU8 bActive)
{
    HIE_g_a_stCheapCharacterLists[ulList].a_stInstances[ulInstance].cActive = bActive != 0;
}

/* 0x54da0 — ajoute une instance (rien si la liste est pleine) */
void AddCheapCharacter(ubiU32 ulList, MTH3D_tdstVector *p_stPosition)
{
    tdstCheapCharacterList *p_stList = &HIE_g_a_stCheapCharacterLists[ulList];

    if (!(p_stList->ulNbInstances < p_stList->ulMaxInstances))
        return;
    fn_vAddInstance(p_stList, p_stPosition);
}

/* 0x54eb0 — réserve une nouvelle liste (au plus 10) ; rend son numéro, ou -1 */
ubiS32 lCreateCheapCharacterList(ubiU32 ulMaxInstances, HIE_tdstSuperObject *hCharacter)
{
    ubiS32 lList = (ubiS32)HIE_g_ulNbCheapCharacterLists;

    if ((ubiU32)lList < HIE_C_lMaxCheapCharacterLists)
        HIE_g_ulNbCheapCharacterLists = lList + 1;
    else
        lList = -1;
    if (lList >= 0)
        InitCheapCharacterList(lList, ulMaxInstances, hCharacter);
    return lList;
}

/* 0x55010 */
void InitListOfCheapCharacterList(void)
{
    HIE_g_ulNbCheapCharacterLists = 0;
}

/* 0x53b40 — pose (valeur 1) ou efface un drapeau de la liste (arguments : liste, numéro du bit à partir de 1,
 * valeur) */
tdstNodeInterpret *fn_p_stSetCheapCharacterOptions(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstCheapCharacterList *p_stList;
    ubiS32 lBit;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stList = &HIE_g_a_stCheapCharacterLists[stParam.uParam.lValue];
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lBit = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == AI_C_eProcCheapOptionsFlag) {
        if (stParam.uParam.lValue == 1)
            p_stList->ulFlags |= AI_fn_ulShiftLeft(1, lBit - 1);
        else
            p_stList->ulFlags &= ~AI_fn_ulShiftLeft(1, lBit - 1);
    }
    return p_stNode;
}

/* 0x53c70 — aura de la liste (arguments : liste, matériau, couleur, deux coefficients) */
tdstNodeInterpret *fn_p_stSetCheapCharacterListAura(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiU32 ulList;
    GLI_tdstMaterial *hMaterial;
    MTH3D_tdstVector stColor;
    MTH_tdxReal xA;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulList = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hMaterial = (GLI_tdstMaterial *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    stColor = stParam.uParam.stVector;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xA = AI_fn_xGetRealParam(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    AddCheapCharacterListAura(ulList, hMaterial, &stColor, xA, AI_fn_xGetRealParam(&stParam));
    return p_stNode;
}

/* 0x53e10 — active (846) ou désactive une instance existante (arguments : liste, instance) */
tdstNodeInterpret *fn_p_stActivateCheapCharacter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstCheapCharacterList *p_stList;
    ubiU32 ulInstance;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stList = &HIE_g_a_stCheapCharacterLists[stParam.uParam.lValue];
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulInstance = stParam.uParam.lValue;
    if (ulInstance < p_stList->ulNbInstances)
        p_stList->a_stInstances[ulInstance].cActive = eProcId == AI_C_eProcCheapActivate;
    return p_stNode;
}

/* Vide une liste et désactive toutes ses places */
static void fn_vResetList(tdstCheapCharacterList *p_stList)
{
    ubiU32 i;

    p_stList->ulNbInstances = 0;
    p_stList->hCharacter = NULL;
    p_stList->ulFlags = 0;
    for (i = 0; i < p_stList->ulMaxInstances; i++)
        p_stList->a_stInstances[i].cActive = 0;
    p_stList->hAuraMaterial = NULL;
    p_stList->ulUnknown540 = 0;
}

/* 0x53f10 — vide la liste et désactive toutes ses places */
tdstNodeInterpret *fn_p_stResetCheapCharacterList(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    fn_vResetList(&HIE_g_a_stCheapCharacterLists[stParam.uParam.lValue]);
    return p_stNode;
}

/* 0x53ff0 — ajoute une instance (arguments : liste, position) */
tdstNodeInterpret *fn_p_stAddCheapCharacter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    tdstCheapCharacterList *p_stList;
    ubiU32 ulList;
    MTH3D_tdstVector stPosition;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulList = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stList = &HIE_g_a_stCheapCharacterLists[ulList];
    stPosition = stParam.uParam.stVector;
    if (p_stList->ulNbInstances < p_stList->ulMaxInstances)
        fn_vAddInstance(p_stList, &stPosition);
    return p_stNode;
}

/* 0x54320 — mode de la liste (bits AI_C_ucCheapMode…) */
tdstNodeInterpret *fn_p_stSetCheapCharacterMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiU32 ulList;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulList = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    HIE_g_a_stCheapCharacterLists[ulList].ucMode = (ubiU8)stParam.uParam.lValue;
    return p_stNode;
}

/* 0x543f0 — personnage dessiné par la liste */
tdstNodeInterpret *fn_p_stSetCheapCharacterRefObj(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiU32 ulList;
    HIE_tdstSuperObject *hCharacter;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulList = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hCharacter = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.hSuperObject)->h_StandardGame);
    HIE_g_a_stCheapCharacterLists[ulList].hCharacter = hCharacter;
    return p_stNode;
}

/* 0x544c0 — délai de réactivation des instances désactivées */
tdstNodeInterpret *fn_p_stSetCheapCharacterTimer(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiU32 ulList;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulList = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    HIE_g_a_stCheapCharacterLists[ulList].ulReactivationDelay = stParam.uParam.lValue;
    return p_stNode;
}

/* 0x54590 — distance « trop près » (836) ou « trop loin » ; rangée au carré */
tdstNodeInterpret *fn_p_stSetCheapCharacterDistance(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    ubiU32 ulList;
    MTH_tdxReal xDistance;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulList = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xDistance = stParam.uParam.xValue;
    if (eProcId == AI_C_eProcCheapNearDistance)
        HIE_g_a_stCheapCharacterLists[ulList].xSqNearDistance = xDistance * xDistance;
    else
        HIE_g_a_stCheapCharacterLists[ulList].xSqFarDistance = xDistance * xDistance;
    return p_stNode;
}

/* 0x54690 — instance la plus proche (139), la plus éloignée (140) ou réactivée (141) au dernier test */
tdstNodeInterpret *fn_p_stGetCheapCharacter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eFuncId = p_stNode[-1].lParam;
    tdstCheapCharacterList *p_stList;
    ubiU32 ulResult;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stList = &HIE_g_a_stCheapCharacterLists[stParam.uParam.lValue];
    switch (eFuncId) {
    case AI_C_eFuncCheapGetNearest: ulResult = p_stList->ulNearest; break;
    case AI_C_eFuncCheapGetFarthest: ulResult = p_stList->ulFarthest; break;
    case AI_C_eFuncCheapGetReactivated: ulResult = p_stList->ulReactivated; break;
    default: ulResult = 0; break;
    }
    p_stParam->uParam.lValue = ulResult;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x547b0 — test de la liste par rapport à un objet de référence : réactive la première instance désactivée
 * depuis assez longtemps (résultat 1), puis applique TestPositionOfCheapCharacter (résultat + 2) */
tdstNodeInterpret *fn_p_stTestCheapCharacterList(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiU32 ulList, ulDelay, ulNb, ulTime, i;
    HIE_tdstSuperObject *hReference;
    tdstCheapCharacterList *p_stList;
    ubiU32 ulReactivated = 0;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulList = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hReference = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.hSuperObject)->h_StandardGame);
    p_stList = &HIE_g_a_stCheapCharacterLists[ulList];
    p_stList->ulReactivated = 0;
    ulDelay = p_stList->ulReactivationDelay;
    if (ulDelay != 0) {
        ulTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
        ulNb = p_stList->ulNbInstances;
        for (i = 0; i < ulNb; i++) {
            HIE_tdstCheapCharacter *p_stInst = &p_stList->a_stInstances[i];

            if (p_stInst->cActive != 0 || p_stInst->ulDeactivationTime == 0)
                continue;
            if (ulTime - p_stInst->ulDeactivationTime < ulDelay)
                continue;
            p_stInst->cActive = 1;
            p_stList->ulReactivated = i;
            p_stInst->ulDeactivationTime = 0;
            ulReactivated = 1;
            break;
        }
    }
    p_stParam->uParam.lValue = ulReactivated + TestPositionOfCheapCharacter(ulList, hReference);
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}

/* 0x54950 — crée une liste pour le personnage de l'ultra-opérateur (argument : nombre d'instances) ; rend son
 * numéro, ou affiche une erreur s'il y en a déjà 10 */
tdstNodeInterpret *fn_p_stCreateCheapCharacterList(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                   tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hPerso = NULL;
    ubiS32 lList;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetFunctionUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lList = (ubiS32)HIE_g_ulNbCheapCharacterLists;
    if ((ubiU32)lList < HIE_C_lMaxCheapCharacterLists)
        HIE_g_ulNbCheapCharacterLists = lList + 1;
    else
        lList = -1;
    if (lList >= 0)
        InitCheapCharacterList(lList, stParam.uParam.lValue, hPerso);
    if (lList >= 0) {
        p_stParam->uParam.lValue = lList;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
    } else {
        Erm_fn_iMessageBox("too many cheap character lists", "ERROR", 16);
    }
    return p_stNode;
}

#define AI_C_eProcKillPerso 149               /* acteur donné par un argument */
#define AI_C_eProcKillPersoAndClearVariable 150 /* acteur rangé dans une variable du concepteur, remise à 0 */
#define AI_C_ucProcedureReturnKilledSelf 3

/* Objet moteur d'un super-objet acteur, NULL sinon */
static tdstEngineObject *fn_p_stActorObject(HIE_tdstSuperObject *hSO)
{
    return hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hSO) : NULL;
}

/* Tue un acteur : les listes de faux personnages qui le dessinent sont vidées ; s'il s'agit du super-objet
 * courant, la procédure le signale */
static void fn_vKillActor(HIE_tdstSuperObject *hSO, tdstEngineObject *p_stObject)
{
    ubiU32 i;

    for (i = 0; i < HIE_g_ulNbCheapCharacterLists; i++) {
        tdstCheapCharacterList *p_stList = &HIE_g_a_stCheapCharacterLists[i];

        if (p_stList->ulNbInstances != 0 && fn_p_stActorObject(p_stList->hCharacter) == p_stObject)
            fn_vResetList(p_stList);
    }
    fn_vKillEngineObjectOrAlwaysByPointer(p_stObject);
    if (p_stObject == fn_p_stActorObject(hSO))
        fn_vSetProcedureActionReturn(AI_C_ucProcedureReturnKilledSelf);
}

/* 0x68ad0 — tue un acteur donné en argument (149) ou rangé dans une variable du concepteur, remise à 0 (150) */
tdstNodeInterpret *fn_p_stKillPersoAndClearVariableProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso;
    AI_tdstMind *p_stMind;
    ubiU8 ucDsgVar;

    if (eProcId == AI_C_eProcKillPersoAndClearVariable) {
        p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode, &hPerso);
        ucDsgVar = (ubiU8)p_stNode->lParam;
        p_stMind = M_hEngineObject(hPerso)->h_Brain->p_stMind;
        if ((ubiU8)fn_ucGetDsgVar(ucDsgVar, 0, p_stMind, &stParam) == 1) {
            fn_vKillActor(hSO, (tdstEngineObject *)stParam.uParam.hSuperObject);
            AI_M_vSetNullRefParam(&stParam);
            fn_ucSetDsgVar(ucDsgVar, 0, p_stMind, &stParam);
        }
        return p_stNode + 1;
    }
    if (eProcId == AI_C_eProcKillPerso) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vKillActor(hSO, (tdstEngineObject *)stParam.uParam.hSuperObject);
    }
    return p_stNode;
}

#define AI_C_eProcSetCheapCharacterPosition 842
#define AI_C_eProcSetCheapCharacterDirection 843

/* 0x54170 — procédures 842 (position) et 843 (direction, normée) d'une fausse instance d'une liste ; rien si
 * l'indice dépasse le nombre d'instances */
tdstNodeInterpret *fn_p_stSetCheapCharacterPos(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stParam;
    tdstCheapCharacterList *p_stList;
    HIE_tdstCheapCharacter *p_stInstance;
    MTH3D_tdstVector *p_stDir;
    ubiU32 ulList, ulInstance;
    MTH_tdxReal xInvNorm;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulList = (ubiU32)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulInstance = (ubiU32)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stList = &HIE_g_a_stCheapCharacterLists[ulList];
    if (ulInstance > p_stList->ulNbInstances)
        return p_stNode;
    p_stInstance = &p_stList->a_stInstances[ulInstance];
    if (eProcId == AI_C_eProcSetCheapCharacterPosition) {
        p_stInstance->stPosition = stParam.uParam.stVector;
    } else if (eProcId == AI_C_eProcSetCheapCharacterDirection) {
        /* direction : les trois réels qui suivent la position (xUnknown0c, xDirY, xDirX) */
        p_stDir = (MTH3D_tdstVector *)&p_stInstance->xUnknown0c;
        p_stDir->xX = stParam.uParam.stVector.xX;
        p_stDir->xY = stParam.uParam.stVector.xY;
        p_stDir->xZ = stParam.uParam.stVector.xZ;
        xInvNorm = 1.0f / (MTH_tdxReal)sqrt(stParam.uParam.stVector.xZ * stParam.uParam.stVector.xZ +
                                            (stParam.uParam.stVector.xX * stParam.uParam.stVector.xX +
                                             p_stDir->xY * p_stDir->xY));
        p_stDir->xX = xInvNorm * p_stDir->xX;
        p_stDir->xY = xInvNorm * p_stDir->xY;
        p_stDir->xZ = xInvNorm * p_stDir->xZ;
    }
    return p_stNode;
}
