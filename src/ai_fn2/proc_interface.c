/*
 * proc_interface.c — procédures de l'IA pour l'interface : textes, codes de triche, menu en jeu, captures
 * d'écran, objets graphiques animés (AGO).
 */
#include "ai_fn2.h"

/* Identifiants des procédures (paramètre du nœud précédent) */
#define AI_C_eProcTextSetColor 668
#define AI_C_eProcTextSetTransparence 669
#define AI_C_eProcTextFadeIn 670
#define AI_C_eProcTextFadeOut 671
#define AI_C_eProcTextSetFrameMode 672
#define AI_C_eProcInGameMenu 655
#define AI_C_eProcCheat676 676
#define AI_C_eProcCheat677 677
#define AI_C_eProcCheat678 678
#define AI_C_eProcCheat679 679               /* argument évalué, sans effet */
#define AI_C_eProcTakePicture 861
#define AI_C_eProcReleasePicture 862
#define AI_C_eProcAGOAddParticle 653
#define AI_C_eProcAGOSetFixClipping 654
#define AI_C_eProcAGOSetIcon 684
#define AI_C_eProcAGOSetGauge 685
#define AI_C_eProcAGOLoadBitmapText 686      /* nom de l'image : texte ou chaîne */
#define AI_C_eProcAGOLoadBitmapString 687    /* nom de l'image : chaîne */
#define AI_C_eProcAGONop694 694              /* 694 à 696 : trois arguments évalués, sans effet */
#define AI_C_eProcAGONop696 696
#define AI_C_eProcAGO3Kill 859
#define AI_C_eProcAGO3ReInit 860

#define AI_C_xPerThousand 1000.0f            /* coordonnées d'écran en millièmes */

/* Référence à une variable du concepteur, précédée ou non d'un opérateur « perso. » ; rend le nœud suivant */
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

/* 0x50330 — boîte englobante d'un texte, rangée dans quatre variables du concepteur */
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

/* 0x505a0 — réglages d'un texte : couleur, transparence, fondus, cadre */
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

/* 0x51150 — codes de triche : trois drapeaux (vrai si l'argument est non nul) */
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
 * retour au nombre de joueurs et de colonnes mémorisé */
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

/* 0x513a0 — prend (861) ou libère (862) une capture d'écran */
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

/* 0x51460 — objets graphiques animés : icônes, jauges, images, particules, découpage de la partie fixe */
tdstNodeInterpret *fn_p_stAGOProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    MTH3D_tdstVector stA, stB;
    MTH_tdxReal xA, xB;
    ubiS32 lA, lB, lC, lD;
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
        AGO_vSetIcon(lA, lB, &stA.xX, &stB.xX, xA, (void *)stParam.uParam.lValue);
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
        lC = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AGO_vSetGauge(lA, lB, &stA.xX, &stB.xX, xA, xB, (void *)lC, (void *)stParam.uParam.lValue);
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
            szName = (char *)stParam.uParam.lValue;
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
        lB = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xA = AI_fn_xGetRealParam(&stParam);
        AGO_g_hParticleOwner = hSO;
        AGO_vAddParticle(lA, &stA, &stB, (void *)lB, xA);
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
        /* (lA, lC) : ordonnées, (lB, lD) : abscisses, en millièmes de la zone d'affichage */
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
        lC = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AGO3_ReInit(lA, lB, &stA, &stB, (void *)lC, AI_fn_xGetRealParam(&stParam));
    } else if (eProcId >= AI_C_eProcAGONop694 && eProcId <= AI_C_eProcAGONop696) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    }
    return p_stNode;
}
