/*
 * proc_manette.c — procédures de l'IA pour la manette et le clavier (axes, bornes, centre, boutons), et
 * quelques réglages d'affichage (luminosité, résolution, format des caractères, ombres, textes superposés),
 * tableau de booléens dans une variable du concepteur.
 *
 * EN: proc_manette.c — AI procedures for the gamepad and keyboard (axes, bounds, center, buttons), and a few
 * display settings (brightness, resolution, character format, shadows, overlaid texts), boolean array in a
 * designer variable.
 */
#include "ai_fn2.h"

#define AI_C_uwErmProcedureNotFound 39        /* erreur de l'IA : identifiant de procédure inattendu (supposé)
                                               * EN: AI error: unexpected procedure identifier (assumed) */
#define AI_C_uwErmProcedureNotFound2 40

#define AI_C_ucMaxPadNumber 15                /* numéro de manette au-delà duquel on prend 0
                                               * EN: gamepad number beyond which 0 is used */
#define AI_C_ucMaxPadButton 16
#define AI_C_eProcShadowMode1 407             /* 407..409 : 1 à 3 arguments évalués, sans effet
                                               * EN: 407..409: 1 to 3 arguments evaluated, no effect */
#define AI_C_eProcShadowMode3 409
#define AI_C_eProcSetBooleanInArray 384
#define AI_C_eProcPad2First 399               /* 399..405 */
#define AI_C_eProcInputUniqueValue 406
#define AI_C_eProcJoystickAxes 378
#define AI_C_eProcSaveAxesToDsgVars 379
#define AI_C_eProcSetCenterAndBounds 380
#define AI_C_eProcCancelInertia 381
#define AI_C_cDefaultAxisMin (-50)            /* bornes des axes par défaut | EN: default axis bounds */
#define AI_C_cDefaultAxisMax 50

/* Fonction vide de l'original, sans nom dans l'index (build/functions.tsv) : appel reproduit ici
 * EN: Empty function of the original, without a name in the index (build/functions.tsv): call reproduced here */
static void GLI_fn_vSetBrightness(ubiS32 lBrightness)
{
    (void)lBrightness;
}

/* Numéro de manette : paramètre converti en réel puis tronqué ; au-delà de 15 : 0
 * EN: Gamepad number: parameter converted to float then truncated; above 15: 0 */
static ubiU8 fn_ucGetPadNumber(tdstGetSetParam *p_stParam, ubiU8 ucMax)
{
    ubiS32 lPad = R3_FloatToS32(AI_fn_xGetRealParam(p_stParam));

    if ((ubiU8)lPad > ucMax)
        lPad = 0;
    return (ubiU8)lPad;
}

/* Bornes et centre des axes d'une manette (octets signés : min X, max X, min Y, max Y, centre X, centre Y)
 * EN: Bounds and center of a gamepad's axes (signed bytes: min X, max X, min Y, max Y, center X, center Y) */
typedef struct AI_tdstPadAxes_ {
    ubiS8 cMinX, cMaxX, cMinY, cMaxY;
    ubiS8 cCenterX, cCenterY;
} AI_tdstPadAxes_;

/* Valeur entière d'un axe analogique (0 s'il n'y en a pas)
 * EN: Integer value of an analog axis (0 if there is none) */
static ubiS32 fn_lGetAxisValue(IPT_tdstEntryElement_ *p_stAxis)
{
    if (p_stAxis == NULL)
        return 0;
    return R3_FloatToS32(IPT_fn_xGetAnalogicValue(p_stAxis));
}

/* 0x5b340 — superposition des textes (octet) | EN: text overlay (byte) */
tdstNodeInterpret *fn_p_stTextSuperImposed(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    AI_g_ucTextSuperImposed = (ubiU8)stParam.uParam.lValue;
    return p_stNode;
}

/* 0x5b460 — axes de la manette n° (premier argument) pour la seconde configuration (quatre entrées)
 * EN: axes of gamepad no. (first argument) for the second configuration (four entries) */
tdstNodeInterpret *fn_p_stSetAnalogJoystickAxes2(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiU8 ucPad;
    IPT_tdstEntryElement_ *a_pstEntries[3];

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucPad = fn_ucGetPadNumber(&stParam, AI_C_ucMaxPadNumber);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    a_pstEntries[0] = (IPT_tdstEntryElement_ *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    a_pstEntries[1] = (IPT_tdstEntryElement_ *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    a_pstEntries[2] = (IPT_tdstEntryElement_ *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    IPT_fn_vSetJoystickAxesForPadNumber2(ucPad, a_pstEntries[0], a_pstEntries[1], a_pstEntries[2],
                                         (IPT_tdstEntryElement_ *)stParam.uParam.pValue);
    return p_stNode;
}

/* 0x5b5b0 — mode des ombres (407..409 : 1 à 3 arguments évalués, sans effet dans cette version)
 * EN: shadow mode (407..409: 1 to 3 arguments evaluated, no effect in this version) */
tdstNodeInterpret *fn_p_stSHWSetShadowMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    ubiS32 i;

    if (eProcId < AI_C_eProcShadowMode1 || eProcId > AI_C_eProcShadowMode3) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound, NULL);
        return p_stNode;
    }
    for (i = AI_C_eProcShadowMode1; i <= eProcId; i++)
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    return p_stNode;
}

/* 0x5bda0 — luminosité (fonction vide dans cette version) | EN: brightness (empty function in this version) */
tdstNodeInterpret *fn_p_stChangeBrightness(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    GLI_fn_vSetBrightness(stParam.uParam.lValue);
    return p_stNode;
}

/* 0x5be40 — demande un changement de mode d'affichage | EN: requests a display mode change */
tdstNodeInterpret *fn_p_stSelectResolution(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    GLI_fn_lRequestNewDisplayMode(stParam.uParam.lValue);
    return p_stNode;
}

/* 0x5bf60 — valeurs par défaut du format des caractères (trois réels)
 * EN: default values of the character format (three floats) */
tdstNodeInterpret *fn_p_stSetDefaultFormatCharacter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    MTH_tdxReal xA, xB;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xA = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xB = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    TFMT_vSetDefaultValuesCharacter(xA, xB, stParam.uParam.xValue);
    return p_stNode;
}

/* 0x5c050 — pose ou efface le bit n° (à partir de 1) d'un tableau de mots rangé dans une variable du concepteur
 * (arguments : variable, numéro, valeur)
 * EN: sets or clears bit no. (from 1) of a word array stored in a designer variable (arguments: variable,
 * number, value) */
tdstNodeInterpret *fn_p_stSetBooleanInArray(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso;
    AI_tdstMind *p_stMind;
    ubiU8 ucDsgVar, bValue;
    ubiU32 ulIndex, ulBit;

    p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode, &hPerso);
    ucDsgVar = (ubiU8)p_stNode->lParam;
    p_stMind = M_hEngineObject(hPerso)->h_Brain->p_stMind;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode + 1, &stParam);
    ulIndex = stParam.uParam.lValue - 1;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    bValue = stParam.uParam.lValue != 0;
    if (eProcId != AI_C_eProcSetBooleanInArray) {
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmProcedureNotFound2, NULL);
        return p_stNode;
    }
    if ((ubiU8)fn_ucGetDsgVar(ucDsgVar, (ubiU8)(ulIndex >> 5), p_stMind, &stParam) != 1)
        return p_stNode;
    ulBit = 1u << (ulIndex & 31);
    stParam.uParam.lValue = bValue ? (stParam.uParam.lValue | ulBit) : (stParam.uParam.lValue & ~ulBit);
    stParam.eType = AI_C_eGetSetTypeInteger;
    fn_ucSetDsgVar(ucDsgVar, (ubiU8)(ulIndex >> 5), p_stMind, &stParam);
    return p_stNode;
}

/* 0x5c1f0 — réglages de la manette n° (399..405) ; le même argument donne le numéro (octet, 0 au-delà de 15)
 * et la valeur : vecteur global, axe horizontal, vertical, force analogique, force réelle, angle, secteur
 * EN: settings of gamepad no. (399..405); the same argument gives the number (byte, 0 above 15) and the value:
 * global vector, horizontal axis, vertical, analog force, real force, angle, sector */
tdstNodeInterpret *fn_p_st_PAD2_Procedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    MTH3D_tdstVector stVector = {0.0f, 0.0f, 0.0f};
    ubiS32 lValue;
    ubiU8 ucPad;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lValue = stParam.uParam.lValue;
    ucPad = (ubiU8)lValue;
    if (ucPad > AI_C_ucMaxPadNumber)
        ucPad = 0;
    switch ((ubiU32)(eProcId - AI_C_eProcPad2First)) {
    case 0:
        stVector = stParam.uParam.stVector;
        IPT_fn_vSetGlobalVectorForPadNumber(ucPad, &stVector);
        break;
    case 1:
        IPT_fn_vSetHAxisForPadNumber(ucPad, (ubiS16)lValue);
        break;
    case 2:
        IPT_fn_vSetVAxisForPadNumber(ucPad, (ubiS16)lValue);
        break;
    case 3:
        IPT_fn_vSetAnalogForceForPadNumber(ucPad, AI_fn_xGetRealParam(&stParam));
        break;
    case 4:
        IPT_fn_vSetTrueAnalogForceForPadNumber(ucPad, AI_fn_xGetRealParam(&stParam));
        break;
    case 5:
        IPT_fn_vSetRotationAngleForPadNumber(ucPad, AI_fn_xGetRealParam(&stParam));
        break;
    case 6:
        IPT_fn_vSetSectorForPadNumber(ucPad, lValue);
        break;
    }
    return p_stNode;
}

/* 0x5c3c0 — valeur unique d'une entrée (406 ; arguments : entrée, valeur)
 * EN: single value of an entry (406; arguments: entry, value) */
tdstNodeInterpret *fn_p_st_InputProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    IPT_tdstEntryElement_ *p_stEntry;

    if (p_stNode[-1].lParam != AI_C_eProcInputUniqueValue)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stEntry = (IPT_tdstEntryElement_ *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    IPT_fn_vSetUniqueValueForHandle(p_stEntry, stParam.uParam.lValue);
    return p_stNode;
}

/* Lit les bornes et la position courante des deux axes analogiques d'une manette
 * EN: Reads the bounds and current position of a gamepad's two analog axes */
static void fn_vGetPadAxes(ubiU8 ucPad, AI_tdstPadAxes_ *p_stAxes, ubiS32 *p_lX, ubiS32 *p_lY)
{
    IPT_tdstEntryElement_ *p_stAxisX = NULL, *p_stAxisY = NULL;

    IPT_fn_vGetJoystickAxesForPadNumber(ucPad, &p_stAxisX, &p_stAxisY);
    IPT_fn_vGetMinMaxAxeXForPadNumber(ucPad, &p_stAxes->cMinX, &p_stAxes->cMaxX);
    IPT_fn_vGetMinMaxAxeYForPadNumber(ucPad, &p_stAxes->cMinY, &p_stAxes->cMaxY);
    *p_lX = fn_lGetAxisValue(p_stAxisX);
    *p_lY = fn_lGetAxisValue(p_stAxisY);
}

/* 0x5c4a0 — étend les bornes des axes de la manette n° à la position courante des axes
 * EN: extends the axis bounds of gamepad no. to the current axis position */
tdstNodeInterpret *fn_p_stSetMaximalValues(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    AI_tdstPadAxes_ stAxes = {0, 0, 0, 0, 0, 0};
    ubiS32 lX, lY;
    ubiU8 ucPad;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucPad = fn_ucGetPadNumber(&stParam, AI_C_ucMaxPadNumber);
    fn_vGetPadAxes(ucPad, &stAxes, &lX, &lY);
    if ((ubiS16)lY > stAxes.cMaxY)
        stAxes.cMaxY = (ubiS8)lY;
    else if ((ubiS16)lY < stAxes.cMinY)
        stAxes.cMinY = (ubiS8)lY;
    if ((ubiS16)lX > stAxes.cMaxX)
        stAxes.cMaxX = (ubiS8)lX;
    else if ((ubiS16)lX < stAxes.cMinX)
        stAxes.cMinX = (ubiS8)lX;
    IPT_fn_vSetMinMaxAxeXForPadNumber(ucPad, stAxes.cMinX, stAxes.cMaxX);
    IPT_fn_vSetMinMaxAxeYForPadNumber(ucPad, stAxes.cMinY, stAxes.cMaxY);
    return p_stNode;
}

/* 0x5c690 — centre des axes de la manette n° à leur position courante (bornes repoussées d'une unité au-delà)
 * EN: axis center of gamepad no. at its current position (bounds pushed one unit beyond) */
tdstNodeInterpret *fn_p_stSetCenterPosition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    AI_tdstPadAxes_ stAxes = {0, 0, 0, 0, 0, 0};
    ubiS32 lX, lY;
    ubiS8 cX, cY;
    ubiU8 ucPad;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucPad = fn_ucGetPadNumber(&stParam, AI_C_ucMaxPadNumber);
    fn_vGetPadAxes(ucPad, &stAxes, &lX, &lY);
    cX = (ubiS8)lX;
    cY = (ubiS8)lY;
    if (!(cX < stAxes.cMaxX))
        stAxes.cMaxX = (ubiS8)(cX + 1);
    if (!(cX > stAxes.cMinX))
        stAxes.cMinX = (ubiS8)(cX - 1);
    if (!(cY < stAxes.cMaxY))
        stAxes.cMaxY = (ubiS8)(cY + 1);
    if (!(cY > stAxes.cMinY))
        stAxes.cMinY = (ubiS8)(cY - 1);
    IPT_fn_vSetCenterForPadNumber(ucPad, cX, cY);
    IPT_fn_vSetMinMaxAxeXForPadNumber(ucPad, stAxes.cMinX, stAxes.cMaxX);
    IPT_fn_vSetMinMaxAxeYForPadNumber(ucPad, stAxes.cMinY, stAxes.cMaxY);
    return p_stNode;
}

/* 0x5c890 — touche et bouton de manette n° (arguments : manette, bouton, entrée clavier, entrée manette)
 * EN: key and button of gamepad no. (arguments: gamepad, button, keyboard entry, gamepad entry) */
tdstNodeInterpret *fn_p_stInitKeyBoardPadButton(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiU8 ucPad, ucButton;
    IPT_tdstEntryElement_ *p_stKey;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucPad = fn_ucGetPadNumber(&stParam, AI_C_ucMaxPadNumber);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucButton = fn_ucGetPadNumber(&stParam, AI_C_ucMaxPadButton);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stKey = (IPT_tdstEntryElement_ *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    IPT_fn_vSetKeyAndPadButtonForPadNumber(ucPad, ucButton, p_stKey, (IPT_tdstEntryElement_ *)stParam.uParam.pValue);
    return p_stNode;
}

/* 0x5ca30 — touches de direction du clavier pour la manette n° (cinq entrées, passées dans l'ordre 3, 4, 1,
 * 2, 5)
 * EN: keyboard direction keys for gamepad no. (five entries, passed in the order 3, 4, 1, 2, 5) */
tdstNodeInterpret *fn_p_stInitKeyBoardDirections(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    IPT_tdstEntryElement_ *a_pstKeys[4];
    ubiU8 ucPad;
    ubiS32 i;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ucPad = fn_ucGetPadNumber(&stParam, AI_C_ucMaxPadNumber);
    for (i = 0; i < 4; i++) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        a_pstKeys[i] = (IPT_tdstEntryElement_ *)stParam.uParam.pValue;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    IPT_fn_vSetKeyboardAxesForPadNumber(ucPad, a_pstKeys[2], a_pstKeys[3], a_pstKeys[0], a_pstKeys[1],
                                        (IPT_tdstEntryElement_ *)stParam.uParam.pValue);
    return p_stNode;
}

/* Variable du concepteur (octet de poids faible de la référence) : valeur entière lValue, élément 0
 * EN: Designer variable (low byte of the reference): integer value lValue, element 0 */
static tdstNodeInterpret *fn_p_stSetIntegerDsgVar(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                  ubiS32 lValue)
{
    tdstGetSetParam stParam;
    HIE_tdstSuperObject *hPerso;
    ubiU8 ucDsgVar;

    p_stNode = AI_fn_p_stGetDsgVarRefPerso(hSO, p_stNode, &hPerso);
    ucDsgVar = (ubiU8)p_stNode->lParam;
    stParam.uParam.lValue = lValue;
    stParam.eType = AI_C_eGetSetTypeInteger;
    fn_ucSetDsgVar(ucDsgVar, 0, M_hEngineObject(hPerso)->h_Brain->p_stMind, &stParam);
    return p_stNode + 1;
}

/* 0x5cba0 — axes analogiques de la manette n° : entrées (378), sauvegarde du centre et des bornes dans deux
 * variables (379), centre et bornes donnés (380 ; bornes nulles : ±50), annulation de l'inertie (381)
 * EN: analog axes of gamepad no.: entries (378), save of center and bounds into two variables (379), given
 * center and bounds (380; zero bounds: ±50), inertia cancellation (381) */
tdstNodeInterpret *fn_p_stSetAnalogJoystickAxes(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    AI_tdstPadAxes_ stAxes = {0, 0, 0, 0, 0, 0};
    IPT_tdstEntryElement_ *p_stAxisX;
    ubiU32 ulValue;
    ubiU8 ucPad;

    switch (eProcId) {
    case AI_C_eProcCancelInertia:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        IPT_fn_vSetKeyboardCancelInertiaForPadNumber(fn_ucGetPadNumber(&stParam, AI_C_ucMaxPadNumber), 1);
        break;
    case AI_C_eProcSaveAxesToDsgVars:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucPad = fn_ucGetPadNumber(&stParam, AI_C_ucMaxPadNumber);
        IPT_fn_vGetMinMaxAxeXForPadNumber(ucPad, &stAxes.cMinX, &stAxes.cMaxX);
        IPT_fn_vGetMinMaxAxeYForPadNumber(ucPad, &stAxes.cMinY, &stAxes.cMaxY);
        IPT_fn_vGetCenterForPadNumber(ucPad, &stAxes.cCenterX, &stAxes.cCenterY);
        /* centre : X + (Y << 8) sur 16 bits ; bornes : min X, max X, min Y, max Y (octet de poids fort non
         * signé)
         * EN: center: X + (Y << 8) on 16 bits; bounds: min X, max X, min Y, max Y (high byte unsigned) */
        p_stNode = fn_p_stSetIntegerDsgVar(hSO, p_stNode,
                                           (ubiU16)((ubiU32)(ubiS32)stAxes.cCenterX +
                                                    ((ubiU32)(ubiS32)stAxes.cCenterY << 8)));
        ulValue = ((ubiU32)(ubiU8)stAxes.cMaxY << 24) + (((ubiU32)(ubiS32)stAxes.cMinY << 16) +
                  ((ubiU32)(ubiS32)stAxes.cMinX + ((ubiU32)(ubiS32)stAxes.cMaxX << 8)));
        p_stNode = fn_p_stSetIntegerDsgVar(hSO, p_stNode, (ubiS32)ulValue);
        break;
    case AI_C_eProcSetCenterAndBounds:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucPad = fn_ucGetPadNumber(&stParam, AI_C_ucMaxPadNumber);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulValue = stParam.uParam.lValue;
        stAxes.cCenterX = (ubiS8)ulValue;
        stAxes.cCenterY = (ubiS8)(ulValue >> 8);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulValue = stParam.uParam.lValue;
        stAxes.cMinX = (ubiS8)ulValue;
        if (stAxes.cMinX == 0)
            stAxes.cMinX = AI_C_cDefaultAxisMin;
        stAxes.cMaxX = (ubiS8)(ulValue >> 8);
        if (stAxes.cMaxX == 0)
            stAxes.cMaxX = AI_C_cDefaultAxisMax;
        stAxes.cMinY = (ubiS8)(ulValue >> 16);
        if (stAxes.cMinY == 0)
            stAxes.cMinY = AI_C_cDefaultAxisMin;
        stAxes.cMaxY = (ubiS8)(ulValue >> 24);
        if (stAxes.cMaxY == 0)
            stAxes.cMaxY = AI_C_cDefaultAxisMax;
        /* centre ramené strictement entre les bornes | EN: center brought strictly inside the bounds */
        if (!(stAxes.cCenterX > stAxes.cMinX))
            stAxes.cCenterX = (ubiS8)(stAxes.cMinX + 1);
        if (!(stAxes.cCenterX < stAxes.cMaxX))
            stAxes.cCenterX = (ubiS8)(stAxes.cMaxX - 1);
        if (!(stAxes.cCenterY > stAxes.cMinY))
            stAxes.cCenterY = (ubiS8)(stAxes.cMinY + 1);
        if (!(stAxes.cCenterY < stAxes.cMaxY))
            stAxes.cCenterY = (ubiS8)(stAxes.cMaxY - 1);
        IPT_fn_vSetCenterForPadNumber(ucPad, stAxes.cCenterX, stAxes.cCenterY);
        IPT_fn_vSetMinMaxAxeXForPadNumber(ucPad, stAxes.cMinX, stAxes.cMaxX);
        IPT_fn_vSetMinMaxAxeYForPadNumber(ucPad, stAxes.cMinY, stAxes.cMaxY);
        break;
    case AI_C_eProcJoystickAxes:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucPad = fn_ucGetPadNumber(&stParam, AI_C_ucMaxPadNumber);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stAxisX = (IPT_tdstEntryElement_ *)stParam.uParam.pValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        IPT_fn_vSetJoystickAxesForPadNumber(ucPad, p_stAxisX, (IPT_tdstEntryElement_ *)stParam.uParam.pValue);
        break;
    }
    return p_stNode;
}

/* 0x5e620 — commande de la mécanique par l'IA (bit 0x40000000 des drapeaux de la mécanique, supposé)
 * EN: mechanics controlled by the AI (bit 0x40000000 of the mechanics flags, assumed) */
tdstNodeInterpret *fn_p_LinkControl(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, p_stNode[-1].lParam);
    void *p_stDynam;
    DNM_stDynamics *p_stDynamics;
    ubiU8 bOn;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    bOn = (ubiU8)stParam.uParam.lValue;
    p_stDynam = M_hEngineObject(hPerso)->h_Dynam;
    if (p_stDynam == NULL)
        return p_stNode;
    p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
    if (p_stDynamics == NULL)
        return p_stNode;
    /* drapeaux (+0x08 en 32 bits) : par le champ, le décalage change en natif
     * EN: flags (+0x08 in 32-bit): by field, the offset changes in native */
    if (bOn != 0)
        p_stDynamics->ulFlags |= AI_C_ulDynamicsFlagLinkControl;
    else
        p_stDynamics->ulFlags &= ~AI_C_ulDynamicsFlagLinkControl;
    return p_stNode;
}

/* ---- Vitesse d'après la manette analogique ---- | EN: ---- Speed from the analog gamepad ---- */

#define AI_C_eFuncAnalogPadSpeed 77
#define AI_C_xAnalogPadRange 100.0f           /* amplitude des axes de la manette (supposé)
                                               * EN: amplitude of the gamepad axes (assumed) */

/* 0x4b220 — fonction 77 : vecteur horizontal (X, 0, Z) de norme n (argument 3) dans la direction des axes
 * (arguments 1 et 2, rapportés à 100 et changés de signe) ; un autre identifiant ne rend rien
 * EN: function 77: horizontal vector (X, 0, Z) of magnitude n (argument 3) in the direction of the axes
 * (arguments 1 and 2, relative to 100 and sign-flipped); another identifier returns nothing */
tdstNodeInterpret *fn_p_stCode4VitessePadAnalogique(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                    tdstGetSetParam *p_stParam)
{
    MTH_tdxReal xAxisA, xAxisB, xNorm, xInv;
    MTH3D_tdstVector stDir;
    ubiS32 lNorm;

    if (p_stNode[-1].lParam != AI_C_eFuncAnalogPadSpeed)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    xAxisA = R3_BitsFloat(R3_FloatBits(AI_fn_xGetRealParam(p_stParam)) ^ 0x80000000u);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    xAxisB = R3_BitsFloat(R3_FloatBits(AI_fn_xGetRealParam(p_stParam)) ^ 0x80000000u);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    lNorm = AI_fn_lGetIntegerParam(p_stParam);
    stDir.xX = (MTH_tdxReal)lNorm * (xAxisB / AI_C_xAnalogPadRange);
    stDir.xY = 0.0f;
    stDir.xZ = (MTH_tdxReal)lNorm * (xAxisA / AI_C_xAnalogPadRange);
    xNorm = (MTH_tdxReal)sqrt(stDir.xZ * stDir.xZ + (stDir.xX * stDir.xX + stDir.xY * stDir.xY));
    xInv = 1.0f / xNorm;
    p_stParam->uParam.stVector.xX = stDir.xX * xInv * (MTH_tdxReal)lNorm;
    p_stParam->uParam.stVector.xY = (MTH_tdxReal)lNorm * (xInv * stDir.xY);
    p_stParam->uParam.stVector.xZ = (MTH_tdxReal)lNorm * (xInv * stDir.xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}
