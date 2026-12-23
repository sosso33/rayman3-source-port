/*
 * proc_interface.c — procédures de l'IA pour l'interface : textes, codes de triche, menu en jeu, captures
 * d'écran, objets graphiques animés (AGO).
 * EN: proc_interface.c — AI procedures for the interface: texts, cheat codes, in-game menu, screenshots,
 * animated graphic objects (AGO).
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"

/* Identifiants des procédures (paramètre du nœud précédent)
 * EN: Procedure identifiers (parameter of the preceding node) */
#define AI_C_eProcTextSetColor 668
#define AI_C_eProcTextSetTransparence 669
#define AI_C_eProcTextFadeIn 670
#define AI_C_eProcTextFadeOut 671
#define AI_C_eProcTextSetFrameMode 672
#define AI_C_eProcInGameMenu 655
#define AI_C_eProcCheat676 676
#define AI_C_eProcCheat677 677
#define AI_C_eProcCheat678 678
#define AI_C_eProcCheat679 679               /* argument évalué, sans effet | EN: argument evaluated, no effect */
#define AI_C_eProcTakePicture 861
#define AI_C_eProcReleasePicture 862
#define AI_C_eProcAGOAddParticle 653
#define AI_C_eProcAGOSetFixClipping 654
#define AI_C_eProcAGOSetIcon 684
#define AI_C_eProcAGOSetGauge 685
#define AI_C_eProcAGOLoadBitmapText 686      /* nom de l'image : texte ou chaîne | EN: image name: text or string */
#define AI_C_eProcAGOLoadBitmapString 687    /* nom de l'image : chaîne | EN: image name: string */
#define AI_C_eProcAGONop694 694              /* 694 à 696 : trois arguments évalués, sans effet
                                              * EN: 694 to 696: three arguments evaluated, no effect */
#define AI_C_eProcAGONop696 696
#define AI_C_eProcAGO3Kill 859
#define AI_C_eProcAGO3ReInit 860

#define AI_C_xPerThousand 1000.0f            /* coordonnées d'écran en millièmes
                                              * EN: screen coordinates in thousandths */

/* Référence à une variable du concepteur, précédée ou non d'un opérateur « perso. » ; rend le nœud suivant
 * EN: Reference to a designer variable, with or without a "perso." operator before it; returns the next node */
static tdstNodeInterpret *fn_p_stGetDsgVarRef(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, void **p_pvVar)
{
    HIE_tdstSuperObject *hPerso;
    ubiU8 bOperator = p_stNode->ucType == AI_C_ucNodeTypeOperator;

    if (bOperator)
        p_stNode = fn_p_stOperatorGetPerso(hSO, p_stNode + 1, &hPerso);
    if (!bOperator)
        hPerso = hSO;
    *p_pvVar = AI_fn_p_vGetDsgVarAddress(hPerso, p_stNode->lParam);
    return p_stNode + 1;
}

static void fn_vCopyVector(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    p_stDst->xX = p_stSrc->xX;
    p_stDst->xY = p_stSrc->xY;
    p_stDst->xZ = p_stSrc->xZ;
}

/* 0x50330 — boîte englobante d'un texte, rangée dans quatre variables du concepteur
 * EN: bounding box of a text, stored in four designer variables */
tdstNodeInterpret *fn_p_stJFFTXTGetBdBox(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 *p_lLeft, *p_lTop, *p_lRight, *p_lBottom;
    ubiS32 lText;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lText = stParam.uParam.lValue;
    p_stNode = fn_p_stGetDsgVarRef(hSO, p_stNode, (void **)&p_lLeft);
    p_stNode = fn_p_stGetDsgVarRef(hSO, p_stNode, (void **)&p_lTop);
    p_stNode = fn_p_stGetDsgVarRef(hSO, p_stNode, (void **)&p_lRight);
    p_stNode = fn_p_stGetDsgVarRef(hSO, p_stNode, (void **)&p_lBottom);
    TXT_GetBoundingBox(lText, p_lLeft, p_lTop, p_lRight, p_lBottom);
    return p_stNode;
}

/* 0x505a0 — réglages d'un texte : couleur, transparence, fondus, cadre
 * EN: settings of a text: color, transparency, fades, frame */
tdstNodeInterpret *fn_p_stJFFTXTSettings(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    ubiS32 lText;
    ubiU32 ulRed, ulGreen;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lText = stParam.uParam.lValue;
    switch (eProcId) {
    case AI_C_eProcTextSetColor:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulRed = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ulGreen = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        TXT_vSetColor(lText, ulRed, ulGreen, stParam.uParam.lValue);
        break;
    case AI_C_eProcTextSetTransparence:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        TXT_vSetTransparence(lText, stParam.uParam.lValue);
        break;
    case AI_C_eProcTextFadeIn:
        TXT_vDoFadeIn(lText);
        break;
    case AI_C_eProcTextFadeOut:
        TXT_vDoFadeOut(lText);
        break;
    case AI_C_eProcTextSetFrameMode:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        TXT_vSetFrameMode(lText, (ubiU8)stParam.uParam.lValue);
        break;
    }
    return p_stNode;
}

/* 0x51150 — codes de triche : trois drapeaux (vrai si l'argument est non nul)
 * EN: cheat codes: three flags (true if the argument is non-zero) */
tdstNodeInterpret *fn_p_stCheatCodeProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    AI_tdstCheatCodes_ *p_stCheats = &AI_g_stCheatCodes;

    switch (p_stNode[-1].lParam) {
    case AI_C_eProcCheat676:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stCheats->bCheat676 = stParam.uParam.lValue != 0;
        break;
    case AI_C_eProcCheat677:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stCheats->bCheat677 = stParam.uParam.lValue != 0;
        break;
    case AI_C_eProcCheat678:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stCheats->bCheat678 = stParam.uParam.lValue != 0;
        break;
    case AI_C_eProcCheat679:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        break;
    }
    return p_stNode;
}

/* 0x512a0 — ouverture (argument non nul) ou fermeture du menu en jeu : un seul joueur pendant le menu, puis
 * retour au nombre de joueurs et de colonnes mémorisé
 * EN: opening (non-zero argument) or closing of the in-game menu: a single player during the menu, then back to
 * the stored number of players and columns */
tdstNodeInterpret *fn_p_stInGameMenuProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiU8 *p_bInMenu = &SCT_g_bOnlySpecialCharacters;

    if (p_stNode[-1].lParam != AI_C_eProcInGameMenu)
        return p_stNode;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (stParam.uParam.lValue != 0) {
        *p_bInMenu = 1;
        AI_g_ucSavedNumberOfPlayers = (ubiU8)GAM_MultiVP_fn_ucGetNumberOfPlayers();
        AI_g_ucSavedNumberOfColumns = (ubiU8)GAM_MultiVP_fn_ucGetNumberOfColumns();
        GAM_MultiVP_fn_vSetNumberOfPlayers(1, 1);
    } else {
        *p_bInMenu = 0;
        GAM_MultiVP_fn_vSetNumberOfPlayers(AI_g_ucSavedNumberOfPlayers, AI_g_ucSavedNumberOfColumns);
    }
    return p_stNode;
}

/* 0x513a0 — prend (861) ou libère (862) une capture d'écran | EN: takes (861) or releases (862) a screenshot */
tdstNodeInterpret *fn_p_stTakePictureProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;

    (void)hSO;
    if (eProcId == AI_C_eProcReleasePicture)
        GLI_vReleasePicture();
    else if (eProcId == AI_C_eProcTakePicture)
        GLI_vTakePicture();
    return p_stNode;
}

/* 0x51460 — objets graphiques animés : icônes, jauges, images, particules, découpage de la partie fixe
 * EN: animated graphic objects: icons, gauges, images, particles, clipping of the fixed part */
tdstNodeInterpret *fn_p_stAGOProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    MTH3D_tdstVector stA, stB;
    MTH_tdxReal xA, xB;
    ubiS32 lA, lB, lC, lD;
    void *p_vData;                          /* donnée de l'objet (pointeur rendu par un nœud)
                                             * EN: object data (pointer returned by a node) */
    char *szName;
    GLD_tdstViewportAttributes *p_stViewport = &GAM_g_stEngineStructure.a_stFixViewportAttributes[0];

    if (eProcId == AI_C_eProcAGOSetIcon) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lB = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&stA, &stParam.uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&stB, &stParam.uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xA = AI_fn_xGetRealParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AGO_vSetIcon(lA, lB, &stA.xX, &stB.xX, xA, (void *)stParam.uParam.pValue);
    } else if (eProcId == AI_C_eProcAGOSetGauge) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lB = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&stA, &stParam.uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&stB, &stParam.uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xA = AI_fn_xGetRealParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xB = AI_fn_xGetRealParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_vData = stParam.uParam.pValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AGO_vSetGauge(lA, lB, &stA.xX, &stB.xX, xA, xB, p_vData, stParam.uParam.pValue);
    } else if (eProcId == AI_C_eProcAGOLoadBitmapText || eProcId == AI_C_eProcAGOLoadBitmapString) {
        szName = NULL;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lB = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&stA, &stParam.uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&stB, &stParam.uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (eProcId == AI_C_eProcAGOLoadBitmapText)
            szName = fn_szGetStringFromTextOrStringParam(&stParam);
        else if (eProcId == AI_C_eProcAGOLoadBitmapString)
            szName = (char *)stParam.uParam.pValue;
        if (szName == NULL || *szName == 0)
            GAM_fn_bLoadBitmapForAGO(lB, NULL, 2, lA, &stA.xX, &stB.xX);
        else if (eProcId == AI_C_eProcAGOLoadBitmapText)
            GAM_fn_bLoadBitmapForAGO(lB, szName, 0, lA, &stA.xX, &stB.xX);
        else if (eProcId == AI_C_eProcAGOLoadBitmapString)
            GAM_fn_bLoadBitmapForAGO(lB, szName, 1, lA, &stA.xX, &stB.xX);
    } else if (eProcId == AI_C_eProcAGOAddParticle) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&stA, &stParam.uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&stB, &stParam.uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_vData = stParam.uParam.pValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xA = AI_fn_xGetRealParam(&stParam);
        AGO_g_hParticleOwner = hSO;
        AGO_vAddParticle(lA, &stA, &stB, p_vData, xA);
    } else if (eProcId == AI_C_eProcAGOSetFixClipping) {
        ubiS32 lParam;
        MTH_tdxReal xLeft, xTop, xRight, xBottom;

        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lParam = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lB = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lC = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lD = stParam.uParam.lValue;
        /* (lA, lC) : ordonnées, (lB, lD) : abscisses, en millièmes de la zone d'affichage
         * EN: (lA, lC): y coordinates, (lB, lD): x coordinates, in thousandths of the display area */
        xTop = (MTH_tdxReal)lA / AI_C_xPerThousand;
        xBottom = (MTH_tdxReal)lC / AI_C_xPerThousand;
        xLeft = (MTH_tdxReal)lB / AI_C_xPerThousand;
        xRight = (MTH_tdxReal)lD / AI_C_xPerThousand;
        GAM_g_lFixClippingParam = lParam;
        GAM_fn_vSetFixClippingCoordinates(
            R3_FloatToS32(R3_FMA((MTH_tdxReal)p_stViewport->ulHeight, xTop, (MTH_tdxReal)p_stViewport->ulTopInPix)),
            R3_FloatToS32(R3_FMA((MTH_tdxReal)p_stViewport->ulWidth, xLeft, (MTH_tdxReal)p_stViewport->ulLeftInPix)),
            R3_FloatToS32(R3_FMA((MTH_tdxReal)p_stViewport->ulHeight, xBottom, (MTH_tdxReal)p_stViewport->ulTopInPix)),
            R3_FloatToS32(R3_FMA((MTH_tdxReal)p_stViewport->ulWidth, xRight, (MTH_tdxReal)p_stViewport->ulLeftInPix)));
    } else if (eProcId == AI_C_eProcAGO3Kill) {
        tdstGetSetParam stKillParam = {{0}, 0};

        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stKillParam);
        AGO3_vKill(AI_fn_lGetIntegerParam(&stKillParam));
    } else if (eProcId == AI_C_eProcAGO3ReInit) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = AI_fn_lGetIntegerParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lB = AI_fn_lGetIntegerParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&stA, &stParam.uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vCopyVector(&stB, &stParam.uParam.stVector);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_vData = stParam.uParam.pValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AGO3_ReInit(lA, lB, &stA, &stB, p_vData, AI_fn_xGetRealParam(&stParam));
    } else if (eProcId >= AI_C_eProcAGONop694 && eProcId <= AI_C_eProcAGONop696) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    }
    return p_stNode;
}

/* ---- Textes numérotés (JFFTXT) : procédures 656 à 667 et 688 à 690 ----
 * EN: ---- Numbered texts (JFFTXT): procedures 656 to 667 and 688 to 690 ---- */

void JFFTXT_vAddText(ubiS32 lString, MTH3D_tdstVector *p_stPosition, ubiU8 *p_szText, ubiU8 ucTransparence);
void MJ_JFFTXT_vAddText(ubiS32 lViewport, ubiS32 lString, MTH3D_tdstVector *p_stPosition, ubiU8 *p_szText,
                        ubiU8 ucTransparence);
void MJ_JFFTXT_vAddText3D(ubiS32 lViewport, ubiS32 lString, MTH3D_tdstVector *p_stPosition, MTH_tdxReal xSize3D,
                          ubiU8 *p_szText, ubiU8 ucTransparence, MTH3D_tdstVector *p_stUnused);
void JFFTXT_vExtendText(ubiS32 lString, ubiS32 lCommand, MTH_tdxReal xValue);
void JFFTXT_vModifyCaracter(ubiS32 lString, ubiS32 lIndex, ubiS32 lChar);
ubiS32 TXT_PauseGameIWantToDrawThisStringNumber(ubiS32 lString);
ubiS32 TXT_PauseInvIWantToDrawThisStringNumber(ubiS32 lString);

/* Messages de texte de l'IA (noms supposés : trois messages, un drapeau d'affichage)
 * EN: AI text messages (assumed names: three messages, one display flag) */
typedef struct AI_tdstJFFTXTMessage {
    ubiS32 lString;                           /* +0x00 numéro de la chaîne | EN: +0x00 string number */
    MTH3D_tdstVector stPosition;              /* +0x04 */
    MTH_tdxReal xSize;                        /* +0x10 */
    ubiU8 aUnknown14[4];
} AI_tdstJFFTXTMessage;
typedef struct AI_tdstJFFTXTMessages {
    ubiU32 ulDisplay;                         /* +0x000 (665 ; 667 : 1) */
    ubiU32 ulDisplay2;                        /* +0x004 (666 ; 667 : 0) */
    ubiU32 ulTimer;                           /* +0x008 remis à 0 à chaque nouveau message (supposé)
                                               * EN: +0x008 reset to 0 on each new message (assumed) */
    MTH_tdxReal xAlpha;                       /* +0x00c remis à 0 (supposé) | EN: +0x00c reset to 0 (assumed) */
    ubiU8 aUnknown010[4];
    AI_tdstJFFTXTMessage stMessageA;          /* +0x014 (657) */
    char *szTextA;                            /* +0x02c */
    ubiU8 aUnknown030[0x134 - 0x030];
    AI_tdstJFFTXTMessage stMessageB;          /* +0x134 (658, 659) */
    char a_cTextB[0x34c - 0x14c];             /* +0x14c texte recopié (658) | EN: +0x14c copied text (658) */
    AI_tdstJFFTXTMessage stMessageC;          /* +0x34c (660) */
    char *szTextC;                            /* +0x364 */
} AI_tdstJFFTXTMessages;
R3_CHECK_OFFSET(AI_tdstJFFTXTMessages, szTextA, 0x2c);
R3_CHECK_OFFSET(AI_tdstJFFTXTMessages, stMessageB, 0x134);
R3_CHECK_OFFSET(AI_tdstJFFTXTMessages, a_cTextB, 0x14c);
R3_CHECK_OFFSET(AI_tdstJFFTXTMessages, szTextC, 0x364);
extern AI_tdstJFFTXTMessages AI_g_stJFFTXTMessages;

#define AI_C_eProcJFFTXTAddText 656
#define AI_C_eProcJFFTXTMessageA 657
#define AI_C_eProcJFFTXTMessageB 658
#define AI_C_eProcJFFTXTMessageBKeep 659      /* comme 658, texte inchangé (argument évalué)
                                               * EN: like 658, text unchanged (argument evaluated) */
#define AI_C_eProcJFFTXTMessageC 660
#define AI_C_eProcJFFTXTExtend 661
#define AI_C_eProcJFFTXTModifyChar 662
#define AI_C_eProcJFFTXTPauseGame 663
#define AI_C_eProcJFFTXTPauseInv 664
#define AI_C_eProcJFFTXTDisplay 665
#define AI_C_eProcJFFTXTDisplay2 666
#define AI_C_eProcJFFTXTDisplayReset 667
#define AI_C_eProcJFFTXTAddTextViewport 688
#define AI_C_eProcJFFTXTAddText3D 689
#define AI_C_eProcJFFTXTAddText3DFade 690     /* taille et transparence selon la distance à un point
                                               * EN: size and transparency according to the distance to a point */
#define AI_C_lJFFTXTMaxString3D 60            /* numéro hors de 0..60 : 0 | EN: number outside 0..60: 0 */

/* Argument réel (un entier est converti) | EN: Float argument (an integer is converted) */
static MTH_tdxReal fn_xParamToReal(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return p_stParam->uParam.xValue;
    return (MTH_tdxReal)p_stParam->uParam.lValue;
}

static tdstNodeInterpret *fn_p_stEvalVector(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam, MTH3D_tdstVector *p_stDst)
{
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    fn_vCopyVector(p_stDst, &p_stParam->uParam.stVector);
    return p_stNode;
}

/* Nouveau message : numéro, position, (texte), taille réelle | EN: New message: number, position, (text), float size */
static tdstNodeInterpret *fn_p_stEvalMessageHead(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 tdstGetSetParam *p_stParam, AI_tdstJFFTXTMessage *p_stMessage)
{
    AI_g_stJFFTXTMessages.ulTimer = 0;
    AI_g_stJFFTXTMessages.xAlpha = 0.0f;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    p_stMessage->lString = p_stParam->uParam.lValue;
    return fn_p_stEvalVector(hSO, p_stNode, p_stParam, &p_stMessage->stPosition);
}

/* Numéro de texte 3D (0 hors de 0..60) | EN: 3D text number (0 outside 0..60) */
static ubiS32 fn_lClampString3D(ubiS32 lString)
{
    if (lString < 0 || lString > AI_C_lJFFTXTMaxString3D)
        return 0;
    return lString;
}

/* Texte 3D dont la taille et la transparence dépendent de la distance de la position au point de référence :
 * au-delà de la distance lointaine (stFade.xY) taille 1 et transparent, en deçà de la proche (stFade.xX) taille
 * et transparence (stFade.xZ) données, interpolées entre les deux (sur les carrés des distances)
 * EN: 3D text whose size and transparency depend on the distance from the position to the reference point:
 * beyond the far distance (stFade.xY) size 1 and transparent, below the near one (stFade.xX) the given size
 * and transparency (stFade.xZ), interpolated between the two (on the squared distances) */
static void fn_vAddText3DFade(ubiS32 lViewport, ubiS32 lString, MTH3D_tdstVector *p_stPosition,
                              MTH3D_tdstVector *p_stRef, MTH_tdxReal xSize, ubiU8 *p_szText,
                              MTH3D_tdstVector *p_stExtra, MTH3D_tdstVector *p_stFade)
{
    MTH_tdxReal xDx = p_stRef->xX - p_stPosition->xX;
    MTH_tdxReal xDy = p_stRef->xY - p_stPosition->xY;
    MTH_tdxReal xDz = p_stRef->xZ - p_stPosition->xZ;
    MTH_tdxReal xFar2 = p_stFade->xY * p_stFade->xY;
    MTH_tdxReal xNear2 = p_stFade->xX * p_stFade->xX;
    MTH_tdxReal xDist2 = R3_FMA(xDz, xDz, R3_FMA(xDx, xDx, xDy * xDy));
    MTH_tdxReal xRange, xRatio;

    if (!(xDist2 < xFar2)) {
        MJ_JFFTXT_vAddText3D(lViewport, lString, p_stPosition, 1.0f, p_szText, 0, p_stExtra);
    } else if (!(xDist2 > xNear2)) {
        MJ_JFFTXT_vAddText3D(lViewport, lString, p_stPosition, xSize, p_szText,
                             (ubiU8)R3_FloatToS32(p_stFade->xZ), p_stExtra);
    } else {
        xRange = xFar2 - xNear2;
        if (!(xRange > 0.0f))
            xRange = 1.0f;
        xRatio = (xDist2 - xNear2) / xRange;
        MJ_JFFTXT_vAddText3D(lViewport, lString, p_stPosition, -R3_FMS(xSize - 1.0f, xRatio, xSize), p_szText,
                             (ubiU8)R3_FloatToS32(-R3_FMS(p_stFade->xZ, xRatio, p_stFade->xZ)), p_stExtra);
    }
}

/* 0x50750 — textes numérotés (JFFTXT) : placement en 2D (656, 688) ou en 3D (689, 690), messages de l'IA (657 à
 * 660), réglages (661), changement d'un caractère (662), affichage pendant les pauses (663, 664), drapeaux
 * d'affichage (665 à 667). Transparences et tailles entières converties en réels.
 * EN: numbered texts (JFFTXT): placement in 2D (656, 688) or 3D (689, 690), AI messages (657 to 660), settings
 * (661), change of a character (662), display during pauses (663, 664), display flags (665 to 667).
 * Integer transparencies and sizes converted to floats. */
tdstNodeInterpret *fn_p_stJFFTXTProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    MTH3D_tdstVector stPosition, stRef, stExtra, stFade;
    ubiS32 lA, lB, lString;
    MTH_tdxReal xSize, xTransparence;
    ubiU8 *p_szText;

    switch (p_stNode[-1].lParam) {
    case AI_C_eProcJFFTXTAddText:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lString = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalVector(hSO, p_stNode, &stParam, &stPosition);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_szText = (ubiU8 *)fn_szGetStringFromTextOrStringParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        JFFTXT_vAddText(lString, &stPosition, p_szText, (ubiU8)R3_FloatToS32(fn_xParamToReal(&stParam)));
        break;
    case AI_C_eProcJFFTXTMessageA:
        p_stNode = fn_p_stEvalMessageHead(hSO, p_stNode, &stParam, &AI_g_stJFFTXTMessages.stMessageA);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AI_g_stJFFTXTMessages.szTextA = fn_szGetStringFromTextOrStringParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AI_g_stJFFTXTMessages.stMessageA.xSize = fn_xParamToReal(&stParam);
        break;
    case AI_C_eProcJFFTXTMessageB:
        p_stNode = fn_p_stEvalMessageHead(hSO, p_stNode, &stParam, &AI_g_stJFFTXTMessages.stMessageB);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        strcpy(AI_g_stJFFTXTMessages.a_cTextB, fn_szGetStringFromTextOrStringParam(&stParam));
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AI_g_stJFFTXTMessages.stMessageB.xSize = fn_xParamToReal(&stParam);
        break;
    case AI_C_eProcJFFTXTMessageBKeep:
        p_stNode = fn_p_stEvalMessageHead(hSO, p_stNode, &stParam, &AI_g_stJFFTXTMessages.stMessageB);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AI_g_stJFFTXTMessages.stMessageB.xSize = fn_xParamToReal(&stParam);
        break;
    case AI_C_eProcJFFTXTMessageC:
        p_stNode = fn_p_stEvalMessageHead(hSO, p_stNode, &stParam, &AI_g_stJFFTXTMessages.stMessageC);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AI_g_stJFFTXTMessages.szTextC = fn_szGetStringFromTextOrStringParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AI_g_stJFFTXTMessages.stMessageC.xSize = fn_xParamToReal(&stParam);
        break;
    case AI_C_eProcJFFTXTExtend:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lB = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        JFFTXT_vExtendText(lA, lB, fn_xParamToReal(&stParam));
        break;
    case AI_C_eProcJFFTXTModifyChar:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lB = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        JFFTXT_vModifyCaracter(lA, lB, stParam.uParam.lValue);
        break;
    case AI_C_eProcJFFTXTPauseGame:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        TXT_PauseGameIWantToDrawThisStringNumber(stParam.uParam.lValue);
        break;
    case AI_C_eProcJFFTXTPauseInv:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        TXT_PauseInvIWantToDrawThisStringNumber(stParam.uParam.lValue);
        break;
    case AI_C_eProcJFFTXTDisplay:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AI_g_stJFFTXTMessages.ulDisplay = (ubiU32)stParam.uParam.lValue;
        break;
    case AI_C_eProcJFFTXTDisplay2:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AI_g_stJFFTXTMessages.ulDisplay2 = (ubiU32)stParam.uParam.lValue;
        break;
    case AI_C_eProcJFFTXTDisplayReset:
        AI_g_stJFFTXTMessages.ulDisplay = 1;
        AI_g_stJFFTXTMessages.ulDisplay2 = 0;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        break;
    case AI_C_eProcJFFTXTAddTextViewport:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lString = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalVector(hSO, p_stNode, &stParam, &stPosition);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_szText = (ubiU8 *)fn_szGetStringFromTextOrStringParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        MJ_JFFTXT_vAddText(lA, lString, &stPosition, p_szText, (ubiU8)R3_FloatToS32(fn_xParamToReal(&stParam)));
        break;
    case AI_C_eProcJFFTXTAddText3D:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lString = fn_lClampString3D(stParam.uParam.lValue);
        p_stNode = fn_p_stEvalVector(hSO, p_stNode, &stParam, &stPosition);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xSize = fn_xParamToReal(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_szText = (ubiU8 *)fn_szGetStringFromTextOrStringParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xTransparence = fn_xParamToReal(&stParam);
        p_stNode = fn_p_stEvalVector(hSO, p_stNode, &stParam, &stExtra);
        MJ_JFFTXT_vAddText3D(lA, lString, &stPosition, xSize, p_szText, (ubiU8)R3_FloatToS32(xTransparence),
                             &stExtra);
        break;
    case AI_C_eProcJFFTXTAddText3DFade:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lA = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lString = fn_lClampString3D(stParam.uParam.lValue);
        p_stNode = fn_p_stEvalVector(hSO, p_stNode, &stParam, &stPosition);
        p_stNode = fn_p_stEvalVector(hSO, p_stNode, &stParam, &stRef);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xSize = fn_xParamToReal(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_szText = (ubiU8 *)fn_szGetStringFromTextOrStringParam(&stParam);
        p_stNode = fn_p_stEvalVector(hSO, p_stNode, &stParam, &stExtra);
        p_stNode = fn_p_stEvalVector(hSO, p_stNode, &stParam, &stFade);
        fn_vAddText3DFade(lA, lString, &stPosition, &stRef, xSize, p_szText, &stExtra, &stFade);
        break;
    }
    return p_stNode;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
AI_tdstJFFTXTMessages AI_g_stJFFTXTMessages;   /* données+0x16f688 */
#endif /* R3_NATIVE */
