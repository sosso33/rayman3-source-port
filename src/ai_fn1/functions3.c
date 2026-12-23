/*
 * functions3.c — fonctions de l'IA (suite) : matériaux de jeu, divers (persos « toujours »), entrées, listes,
 * temps.
 * EN: functions3.c — AI functions (continued): game materials, miscellaneous ("always" characters), inputs, lists,
 * time.
 */
#include "ai_fn1.h"

#define M_FuncId(p_stNode) ((p_stNode)[-1].lParam)
#define M_SuperObjectOfPerso(lValue) \
    fn_h_StandardGameGetSuperObject(((tdstEngineObject *)(lValue))->h_StandardGame)

/* Valeur de remplissage de la mémoire non initialisée (rangée telle quelle par l'original)
 * EN: Fill value of uninitialized memory (stored as is by the original) */
#define AI_C_ulUninitializedFill 0xCDCDCDCDu

extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;

static void fn_vSetInteger(tdstGetSetParam *p_stParam, ubiS32 lValue)
{
    p_stParam->uParam.lValue = lValue;
    p_stParam->eType = AI_C_eGetSetTypeBoolean;
}

static void fn_vSetReal(tdstGetSetParam *p_stParam, MTH_tdxReal xValue)
{
    p_stParam->uParam.xValue = xValue;
    p_stParam->eType = AI_C_eGetSetTypeReal;
}

/* Valeur d'un paramètre tronquée en entier ; un entier passe par un réel (arrondi au réel le plus proche)
 * EN: Value of a parameter truncated to an integer; an integer goes through a float (rounded to the nearest float) */
static ubiS32 fn_lGetParamThroughReal(tdstGetSetParam *p_stParam)
{
    MTH_tdxReal xValue;

    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        xValue = p_stParam->uParam.xValue;
    else
        xValue = (MTH_tdxReal)p_stParam->uParam.lValue;
    return R3_FloatToS32(xValue);
}

/* 0x3aec0 — matériau de jeu traversé en dernier par le perso : identifiant de collision (290), rien de plus que
 * le type (291) ; matériau du sol heurté (292). Autres identifiants : la valeur de remplissage 0xCDCDCDCD.
 * EN: game material last traversed by the character: collision identifier (290), nothing more than
 * the type (291); material of the ground hit (292). Other identifiers: the fill value 0xCDCDCDCD. */
tdstNodeInterpret *fn_p_stGameMaterialFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    GMT_tdstGameMaterial *hMaterial = (GMT_tdstGameMaterial *)AI_C_ulUninitializedFill;
    GMT_tdstCollideMaterial *hCollideMaterial;
    DNM_tdstReport *p_stReport;
    tdstBrain *p_stBrain;
    GMT_tdxMask uwIdentifier;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    if (eFuncId == 290 || eFuncId == 291) {
        p_stBrain = M_hEngineObject(hPerso)->h_Brain;
        if (p_stBrain == NULL)
            return p_stNode;
        hMaterial = p_stBrain->hLastCollidedGoThroughMaterial;
        if (!GMT_fn_b_ulIsValid(hMaterial)) {
            p_stParam->uParam.lValue = 0;
        } else if (eFuncId == 290) {
            hCollideMaterial = GMT_fn_hGetCollideMaterial(hMaterial);
            uwIdentifier = 0;
            if (hCollideMaterial != GMT_C_InvalidCollideMaterial)
                uwIdentifier = GMT_fn_hGetCollideMaterialIdentifier(hCollideMaterial);
            p_stParam->uParam.lValue = uwIdentifier;
            p_stParam->eType = AI_C_eGetSetTypeCollideMask;
        }
        p_stParam->eType = AI_C_eGetSetTypeCollideMask;
        return p_stNode;
    }
    if (eFuncId == 292) {
        p_stReport = fn_pstGetDNMReport(hPerso);
        if (p_stReport != NULL)
            hMaterial = p_stReport->m_stGround.hCollidedMaterial;
    }
    p_stParam->uParam.lAddress = (R3_intptr_t)hMaterial;
    p_stParam->eType = AI_C_eGetSetTypeGameMaterial;
    return p_stNode;
}

/* 0x3b310 — divers : numéro de sous-carte (81, mot haut), octet +0x1b38 du moteur (80), nombre de persos
 * « toujours » du perso donné (79), type 22 pour la valeur donnée (305), création d'un perso « toujours » du
 * modèle donné à la position donnée (78)
 * EN: miscellaneous: submap number (81, high word), byte +0x1b38 of the engine (80), number of
 * "always" characters of the given character (79), type 22 for the given value (305), creation of an "always"
 * character of the given model at the given position (78) */
tdstNodeInterpret *fn_p_stMiscFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    tdstEngineObject *p_stModel;
    HIE_tdstSuperObject *hAlways;
    MAT_tdstTransformation stMatrix;
    ubiS32 lModelType;

    switch (M_FuncId(p_stNode)) {
    case 81:
        fn_vSetInteger(p_stParam, (ubiU32)fn_lGetSubMapNumber() >> 16);
        return p_stNode;
    case 80:
        fn_vSetInteger(p_stParam, GAM_g_stEngineStructure.ucWorldMapFlag);
        return p_stNode;
    case 79:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        fn_vSetInteger(p_stParam,
                       fn_ulGetNumberOfAlwaysBelongingToMe(M_SuperObjectOfPerso(p_stParam->uParam.pValue)));
        return p_stNode;
    case 305:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        p_stParam->eType = 22;
        return p_stNode;
    case 78:
        hAlways = NULL;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        p_stModel = (tdstEngineObject *)p_stParam->uParam.pValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        if (p_stModel != NULL && fn_ucIsAnAlwaysModel(p_stModel)) {
            lModelType = p_stModel->h_StandardGame->otObjectModelType;
            MAT_fn_vSetIdentity(&stMatrix);
            if (stMatrix.eType == 1)
                stMatrix.eType = 2;
            R3_CopyWord(&stMatrix.stTransformMatrix.stCol_3.xX, &p_stParam->uParam.stVector.xX);
            R3_CopyWord(&stMatrix.stTransformMatrix.stCol_3.xY, &p_stParam->uParam.stVector.xY);
            R3_CopyWord(&stMatrix.stTransformMatrix.stCol_3.xZ, &p_stParam->uParam.stVector.xZ);
            stMatrix.stTransformMatrix.stCol_3.xW = 1.0f;
            hAlways = fn_p_stAllocateAlways(lModelType, GAM_g_hDynamicWorld, hSO, 0, &stMatrix);
        }
        if (hAlways == NULL)
            AI_M_vSetNullRefParam(p_stParam);
        else
            p_stParam->uParam.pValue = hAlways->ulTypeOfLinkedObject == HIE_C_ulActor ? hAlways->hLinkedObject : NULL;
        p_stParam->eType = AI_C_eGetSetTypePerso;
        return p_stNode;
    }
    return p_stNode;
}

/* Valeur analogique d'une entrée, en entier (tronquée) ou en réel
 * EN: Analog value of an input, as an integer (truncated) or a float */
static void fn_vSetAnalogicValue(tdstGetSetParam *p_stParam, void *p_stEntry, ubiU8 bAsInteger)
{
    if (bAsInteger) {
        MTH_tdxReal xValue = IPT_fn_xGetAnalogicValue(p_stEntry);

        fn_vSetInteger(p_stParam, R3_FloatToS32(xValue));
    } else {
        fn_vSetReal(p_stParam, IPT_fn_xGetAnalogicValue(p_stEntry));
    }
}

/* 0x3b530 — entrées : première manette valide (70) ; axes de la manette n (71/72 horizontal, 73/74 vertical ;
 * second jeu d'axes : 124/125, 126/127, 123 lecture seule) en entier puis en réel ; valeur analogique d'une
 * entrée (75 entier, 76 réel) ; valeur unique d'une entrée (121)
 * EN: inputs: first valid gamepad (70); axes of gamepad n (71/72 horizontal, 73/74 vertical;
 * second set of axes: 124/125, 126/127, 123 read only) as integer then float; analog value of an
 * input (75 integer, 76 float); single value of an input (121) */
tdstNodeInterpret *fn_p_stInputFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    void *p_stAxisH;
    void *p_stAxisV;

    switch (eFuncId) {
    case 121:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        fn_vSetInteger(p_stParam, IPT_fn_ulGetUniqueValueForHandle((void *)p_stParam->uParam.pValue));
        break;
    case 124:
    case 125:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        IPT_fn_vGetJoystickAxesForPadNumber2(fn_lGetParamThroughReal(p_stParam), &p_stAxisH, &p_stAxisV);
        if (eFuncId == 124)
            fn_vSetAnalogicValue(p_stParam, p_stAxisH, 1);
        else if (eFuncId == 125)
            fn_vSetAnalogicValue(p_stParam, p_stAxisH, 0);
        break;
    case 126:
    case 127:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        IPT_fn_vGetJoystickAxesForPadNumber2(fn_lGetParamThroughReal(p_stParam), &p_stAxisH, &p_stAxisV);
        if (eFuncId == 126)
            fn_vSetAnalogicValue(p_stParam, p_stAxisV, 1);
        else if (eFuncId == 127)
            fn_vSetAnalogicValue(p_stParam, p_stAxisV, 0);
        break;
    case 123:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        IPT_fn_vGetJoystickAxesForPadNumber2(fn_lGetParamThroughReal(p_stParam), &p_stAxisH, &p_stAxisV);
        break;
    case 71:
    case 72:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        IPT_fn_vGetJoystickAxesForPadNumber(fn_lGetParamThroughReal(p_stParam), &p_stAxisH, &p_stAxisV);
        if (eFuncId == 71)
            fn_vSetAnalogicValue(p_stParam, p_stAxisH, 1);
        else if (eFuncId == 72)
            fn_vSetAnalogicValue(p_stParam, p_stAxisH, 0);
        break;
    case 73:
    case 74:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        IPT_fn_vGetJoystickAxesForPadNumber(fn_lGetParamThroughReal(p_stParam), &p_stAxisH, &p_stAxisV);
        if (eFuncId == 73)
            fn_vSetAnalogicValue(p_stParam, p_stAxisV, 1);
        else if (eFuncId == 74)
            fn_vSetAnalogicValue(p_stParam, p_stAxisV, 0);
        break;
    case 75:
    case 76:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        if (eFuncId == 75)
            fn_vSetAnalogicValue(p_stParam, (void *)p_stParam->uParam.pValue, 1);
        else if (eFuncId == 76)
            fn_vSetAnalogicValue(p_stParam, (void *)p_stParam->uParam.pValue, 0);
        break;
    case 70:
        fn_vSetInteger(p_stParam, IPT_fn_ucGetFirstValidJoystick());
        break;
    }
    return p_stNode;
}

/* 0x3b9c0 — listes : nombre d'éléments (52), perso d'indice donné (53 ; 0 si absent ou pas un acteur)
 * EN: lists: number of elements (52), character of given index (53; 0 if absent or not an actor) */
tdstNodeInterpret *fn_p_stListFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = M_FuncId(p_stNode);
    ubiU8 *p_stList;
    HIE_tdstSuperObject *hElement;
    void *pPerso;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    p_stList = (ubiU8 *)p_stParam->uParam.pValue;
    switch (eFuncId) {
    case 53:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        if (fn_p_stGetPersoInList(p_stList, (ubiU8)p_stParam->uParam.lValue) == NULL) {
            pPerso = NULL;
        } else {
            hElement = fn_p_stGetPersoInList(p_stList, (ubiU8)p_stParam->uParam.lValue);
            if (hElement->ulTypeOfLinkedObject != HIE_C_ulActor)
                pPerso = NULL;
            else
                pPerso = fn_p_stGetPersoInList(p_stList, (ubiU8)p_stParam->uParam.lValue)->hLinkedObject;
        }
        p_stParam->uParam.pValue = pPerso;
        p_stParam->eType = AI_C_eGetSetTypePerso;
        break;
    case 52:
        fn_vSetInteger(p_stParam, *p_stList); /* premier octet de la liste : nombre d'éléments
                                               * EN: first byte of the list: number of elements */
        break;
    }
    return p_stNode;
}

/* 0x3bb30 — temps : temps courant du moteur, ou écart (absolu, non signé) avec l'instant donné (67)
 * EN: time: current engine time, or difference (absolute, unsigned) from the given instant (67) */
tdstNodeInterpret *fn_p_stTimeFunction(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                       tdstGetSetParam *p_stParam)
{
    ubiU32 ulTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    ubiU32 ulStart;

    if (M_FuncId(p_stNode) == 67) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        ulStart = p_stParam->uParam.lValue;
        ulTime = ulTime < ulStart ? ulStart - ulTime : ulTime - ulStart;
    }
    p_stParam->uParam.lValue = ulTime;
    p_stParam->eType = AI_C_eGetSetTypeTime;
    return p_stNode;
}
