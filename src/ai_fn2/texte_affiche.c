/*
 * texte_affiche.c — fonction de l'IA qui affiche un texte par un acteur « lettres » (TFMT) : création de
 * l'acteur texte (un « always »), substitution des paramètres de texte, apparition progressive des lettres.
 * EN: texte_affiche.c — AI function that displays a text through a "letters" actor (TFMT): creation of the text
 * actor (an "always"), substitution of the text parameters, progressive appearance of the letters.
 */
#include "ai_fn2.h"
#include "../platform/r3_port.h"

/* tfmt.h ne s'inclut pas avec ai_fn2.h (prototypes de pla.h en conflit) : vue de son état de lecture
 * EN: tfmt.h cannot be included with ai_fn2.h (conflicting prototypes from pla.h): view of its read state */
#define TFMT_C_ucNbTextSlots 30
typedef struct AI_tdstTfmtStatus {           /* stTfmtStatus de src/tfmt/tfmt.h (0x30 octets)
                                              * EN: stTfmtStatus of src/tfmt/tfmt.h (0x30 bytes) */
    MTH_tdxReal xMaxLineWidth;                /* +0x00 (largeur du texte après TEXT_vComputeLengthOgString)
                                               * EN: +0x00 (width of the text after TEXT_vComputeLengthOgString) */
    ubiU8 aUnknown04[0x2c - 0x04];
    ubiU8 ucAlignment;                        /* +0x2c alignement (« c » : centré, supposé)
                                               * EN: +0x2c alignment ("c": centered, assumed) */
    ubiU8 aUnknown2d[3];
} AI_tdstTfmtStatus;
typedef AI_tdstTfmtStatus stTfmtStatus;
void TFMT_vUpdateScaleTable(char *szValues);
void TFMT_vUpdateSpacingTable(char *szValues);

/* Fonctions d'autres modules | EN: Functions from other modules */
ubiU8 fn_ucIsAnAlwaysModel(tdstEngineObject *p_stModel);
HIE_tdstSuperObject *fn_p_stAllocateAlways(ubiS32 lModelType, HIE_tdstSuperObject *hFather,
                                           HIE_tdstSuperObject *hGenerator, ubiU16 uwAction,
                                           MAT_tdstTransformation *p_stMatrix);
ubiU8 TFMT_ucSetNumber4CurrentTextAffiche(void);
ubiU8 TFMT_ucNumberOfCurrentTextAffiche(HIE_tdstSuperObject *hSO);
/* rend un mot court, mais l'original range le registre entier : déclarée sur 32 bits
 * EN: returns a short word, but the original stores the whole register: declared on 32 bits */
ubiS32 TFMT_wPositionModulesAccordingToText2(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hTextSO, char *szText,
                                             ubiS32 lFirst, ubiS32 lLast, ubiU8 *p_ucState, ubiS16 *p_wPosition,
                                             ubiU32 *p_ulDelay);
void TEXT_vComputeLengthOgString(char *szText, stTfmtStatus *p_stStatus);
void PLA_fn_vRefreshGlobalMatrixUnderCharacter(HIE_tdstSuperObject *hSO);

extern HIE_tdstSuperObject *TFMT_g_a_hTextSuperObject[TFMT_C_ucNbTextSlots];

/* Emplacement de texte affiché (TFMT_tdstTextAffiche, 20 octets ; vue complète de ce qu'utilise l'IA)
 * EN: Displayed text slot (TFMT_tdstTextAffiche, 20 bytes; full view of what the AI uses) */
typedef struct AI_tdstTextSlot {
    ubiU32 ulState;                           /* +0x00 état de l'apparition (octet ; 1 au départ, supposé)
                                               * EN: +0x00 state of the appearance (byte; 1 at start, assumed) */
    ubiS32 lDelay;                            /* +0x04 délai entre deux lettres (ms ; supposé)
                                               * EN: +0x04 delay between two letters (ms; assumed) */
    ubiU32 ulLastTime;                        /* +0x08 heure du moteur de la dernière lettre
                                               * EN: +0x08 engine time of the last letter */
    ubiS32 lResult;                           /* +0x0c dernier résultat de TFMT_wPositionModulesAccordingToText2
                                               * EN: +0x0c last result of TFMT_wPositionModulesAccordingToText2 */
    ubiS16 wPosition;                         /* +0x10 lettres déjà placées | EN: +0x10 letters already placed */
    ubiU8 aPad12[2];
} AI_tdstTextSlot;
_Static_assert(sizeof(AI_tdstTextSlot) == 20, "AI_tdstTextSlot");
extern AI_tdstTextSlot TFMT_g_a_stTextAffiche[TFMT_C_ucNbTextSlots];

#define AI_C_eFuncTextAfficheViewport 232     /* variante avec un numéro de fenêtre en premier argument
                                               * EN: variant with a window number as first argument */
#define AI_C_ucNoViewport 255                 /* pas de superposition | EN: no superimposition */
#define AI_C_ucMaxViewport 4
#define AI_C_xScreenRefWidth 640.0f
#define AI_C_xScreenRefHeight 480.0f
#define AI_C_xScreenUnit 1000.0f              /* position à l'écran en millièmes | EN: screen position in thousandths */
#define AI_C_xHalf 0.5f
#define AI_C_ucTextAlignCentered 'c'          /* alignement lu dans l'état de mise en forme (+0x2c ; supposé)
                                               * EN: alignment read in the formatting state (+0x2c; assumed) */
#define AI_C_cTextCommand '/'
#define AI_C_szNoText "No Text"
#define AI_C_szRealFormat "%.3f"

/* Argument texte « /-w… » (largeurs) ou « /-z… » (échelles) : met à jour les tables de mise en forme
 * EN: Text argument "/-w…" (widths) or "/-z…" (scales): updates the formatting tables */
static ubiU8 fn_bTextFormatCommand(char *szText)
{
    if (szText[0] != AI_C_cTextCommand || szText[1] != '-')
        return 0;
    switch (szText[2]) {
    case 'w':
    case 'W':
        TFMT_vUpdateSpacingTable(szText + 3);
        break;
    case 'z':
    case 'Z':
        TFMT_vUpdateScaleTable(szText + 3);
        break;
    }
    return 1;
}

/* Copie le texte en remplaçant « /%iN: » et « /%fN: » par le paramètre de texte entier ou réel N
 * EN: Copies the text, replacing "/%iN:" and "/%fN:" with integer or float text parameter N */
static void fn_vSubstituteTextParameters(char *szDst, const char *szSrc)
{
    char a_cValue[160];
    char cKind = 0;

    strcpy(szDst, szSrc);                     /* recopié d'abord (puis réécrit), comme l'original
                                               * EN: copied first (then rewritten), like the original */
    while (*szSrc != '\0') {
        if (szSrc[0] == AI_C_cTextCommand && szSrc[1] == '%')
            cKind = szSrc[2];
        else
            cKind = 0;
        if (cKind == 'i' || cKind == 'I' || cKind == 'f' || cKind == 'F') {
            if (cKind == 'i' || cKind == 'I')
                itoa(AI_g_a_lTextIntegerParameters[atoi(szSrc + 3)], a_cValue, 10);
            else
                sprintf(a_cValue, AI_C_szRealFormat, (double)AI_g_a_xTextRealParameters[atoi(szSrc + 3)]);
            strcpy(szDst, a_cValue);
            szDst += strlen(a_cValue);
            while (*szSrc != ':')
                szSrc++;
            szSrc++;
        } else {
            *szDst++ = *szSrc++;
        }
    }
    *szDst = '\0';
}

/* Délai rendu par TFMT_wPositionModulesAccordingToText2 : s'il a changé, positif = nouveau délai de
 * l'emplacement, négatif = gardé (en valeur absolue) pour la variable de résultat
 * EN: Delay returned by TFMT_wPositionModulesAccordingToText2: if it changed, positive = new delay of the slot,
 * negative = kept (as an absolute value) for the result variable */
static void fn_vUpdateDelay(ubiU32 *p_ulDelay, ubiU32 ulOld, AI_tdstTextSlot *p_stSlot)
{
    if (*p_ulDelay == ulOld)
        return;
    if ((ubiS32)*p_ulDelay >= 0)
        p_stSlot->lDelay = (ubiS32)*p_ulDelay;
    else
        *p_ulDelay = (ubiU32)-(ubiS32)*p_ulDelay;
}

/* Place l'acteur texte : à l'écran (superposé, fenêtre ucViewport) ou à la position donnée dans le monde
 * EN: Places the text actor: on screen (superimposed, window ucViewport) or at the given position in the world */
static void fn_vPlaceTextActor(HIE_tdstSuperObject *hTextSO, char *szText, stTfmtStatus *p_stStatus,
                               ubiU8 ucViewport, ubiS32 lX, ubiS32 lY, ubiS32 lZ, MTH3D_tdstVector *p_stWorldPos)
{
    MAT_tdstTransformation *p_stMatrix;
    tdstDynam *p_stDynam;
    DNM_stDynamics *p_stDynamics;
    GLD_tdstViewportAttributes *p_stViewport;
    MTH3D_tdstVector stPosition, stScale;
    MTH_tdxReal xY, xZ;

    TEXT_vComputeLengthOgString(szText, p_stStatus);
    p_stMatrix = AI_M_hGlobalMatrix(hTextSO);
    p_stDynam = M_hEngineObject(hTextSO)->h_Dynam;
    if (AI_g_ucTextSuperImposed) {
        p_stViewport = &GAM_g_stEngineStructure.a_stFixViewportAttributes[ucViewport];
        stScale.xY = 1.0f;
        stScale.xX = (MTH_tdxReal)p_stViewport->ulWidth / AI_C_xScreenRefWidth;
        stScale.xZ = (MTH_tdxReal)p_stViewport->ulHeight / AI_C_xScreenRefHeight;
        HIE_fn_SO_vSetSuperimposedFlag(hTextSO);
        xY = (MTH_tdxReal)lY / AI_C_xScreenUnit;
        xZ = (MTH_tdxReal)lZ / AI_C_xScreenUnit;
        if (p_stStatus->ucAlignment == AI_C_ucTextAlignCentered) {
            /* centré : position du milieu de l'écran, décalée de la demi-largeur du texte
             * EN: centered: position of the middle of the screen, offset by half the width of the text */
            GLI_vGet3DVertexFromScreenPos(p_stViewport, &stPosition, AI_C_xHalf, xY, xZ);
            stPosition.xX = -R3_FMS(p_stStatus->xMaxLineWidth, AI_C_xHalf, stPosition.xX) * stScale.xX;
        } else {
            GLI_vGet3DVertexFromScreenPos(p_stViewport, &stPosition, (MTH_tdxReal)lX / AI_C_xScreenUnit, xY, xZ);
        }
        MAT_fn_vSetScale(p_stMatrix, &stScale);
    } else {
        HIE_fn_SO_vClearSuperimposedFlag(hTextSO);
        stPosition = *p_stWorldPos;
    }
    if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
        p_stMatrix->eType = MAT_C_ucTranslation;
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xX, &stPosition.xX);
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xY, &stPosition.xY);
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xZ, &stPosition.xZ);
    p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
    if (p_stDynam != NULL) {
        p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
        if (p_stDynamics != NULL)
            MEC_vInitTranslation(p_stDynamics, hTextSO, &stPosition);
    }
    HIE_fn_vComputeNewRelativeMatrix(hTextSO);
    PLA_fn_vRefreshGlobalMatrixUnderCharacter(hTextSO);
}

/* 0x49770 — affiche un texte (231 ; 232 : numéro de fenêtre 1 à 4 en premier argument, 0 = pas superposé) par
 * un acteur « lettres ». Arguments : variable recevant l'acteur texte, acteur texte déjà créé (ou nul), modèle
 * d'« always » à créer, position (dans le monde, ou à l'écran en millièmes), texte, variable recevant le délai.
 * Au premier appel l'acteur est créé et placé ; ensuite une lettre de plus apparaît à chaque délai écoulé.
 * Rend le résultat de TFMT_wPositionModulesAccordingToText2 (entier). Un texte « /-w… » ou « /-z… » met à jour
 * les tables de mise en forme (la dernière variable n'est pas évaluée).
 *
 * EN: displays a text (231; 232: window number 1 to 4 as first argument, 0 = not superimposed) through a
 * "letters" actor. Arguments: variable receiving the text actor, already created text actor (or null),
 * "always" model to create, position (in the world, or on screen in thousandths), text, variable receiving
 * the delay. On the first call the actor is created and placed; then one more letter appears at each elapsed
 * delay. Returns the result of TFMT_wPositionModulesAccordingToText2 (integer). A "/-w…" or "/-z…" text
 * updates the formatting tables (the last variable is not evaluated). */
tdstNodeInterpret *fn_p_stCode4TextAffiche(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};
    stTfmtStatus stStatus = {0};              /* lu sans avoir été rempli dans certains cas : à zéro (pile du banc)
                                               * EN: read without having been filled in some cases: zeroed (test
                                               * bench's stack) */
    MAT_tdstTransformation stMatrix;
    MTH3D_tdstVector stWorldPos;
    char a_cText[600];
    char *szText;
    HIE_tdstSuperObject *hTextSO, *hNewTextSO;
    tdstEngineObject *p_stModel;
    AI_tdstTextSlot *p_stSlot;
    ubiS32 lResult = 0, lX, lY, lZ;
    ubiU32 ulDelay, ulOldDelay, ulDelay2, ulTime;
    ubiU8 ucSlot = 0, ucViewport = AI_C_ucNoViewport, ucViewportIndex = AI_C_ucMaxViewport;
    ubiU8 ucState = 1, ucVarTextSO, ucVarDelay;
    ubiS16 wPosition = 0;

    if (p_stNode[-1].lParam == AI_C_eFuncTextAfficheViewport) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucViewport = (ubiU8)stParam.uParam.lValue;
        if (ucViewport == 0) {
            ucViewport = AI_C_ucNoViewport;
            ucViewportIndex = AI_C_ucMaxViewport;
        } else {
            ucViewport--;
            if (ucViewport < AI_C_ucMaxViewport) {
                ucViewportIndex = ucViewport;
            } else {
                ucViewport = AI_C_ucMaxViewport - 1;
                ucViewportIndex = AI_C_ucMaxViewport - 1;
            }
        }
    }
    ucVarTextSO = (ubiU8)p_stNode->lParam;    /* variable du concepteur (nœud non évalué pour ce numéro)
                                               * EN: designer variable (node not evaluated for this number) */
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hTextSO = stParam.uParam.pValue != NULL
                  ? fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame)
                  : NULL;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stModel = (tdstEngineObject *)stParam.uParam.pValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    R3_CopyWord(&stWorldPos.xX, &stParam.uParam.stVector.xX);
    R3_CopyWord(&stWorldPos.xY, &stParam.uParam.stVector.xY);
    R3_CopyWord(&stWorldPos.xZ, &stParam.uParam.stVector.xZ);
    lZ = R3_FloatToS32(stWorldPos.xZ);
    lY = R3_FloatToS32(stWorldPos.xY);
    lX = R3_FloatToS32(stWorldPos.xX);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    szText = fn_szGetStringFromTextOrStringParam(&stParam);
    if (szText == NULL)
        szText = AI_C_szNoText;
    if (fn_bTextFormatCommand(szText)) {
        p_stParam->uParam.lValue = 0;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
        return fn_p_stSkipThisArgument(p_stNode);
    }
    fn_vSubstituteTextParameters(a_cText, szText);
    ucVarDelay = (ubiU8)p_stNode->lParam;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulDelay = (ubiU32)stParam.uParam.lValue;

    if (hTextSO != NULL) {
        /* texte déjà affiché : rien à faire s'il est entièrement apparu
         * EN: text already displayed: nothing to do if it has fully appeared */
        ucSlot = TFMT_ucNumberOfCurrentTextAffiche(hTextSO);   /* 30 (hors de la table) si absent : non testé
                                                                * EN: 30 (outside the table) if absent: not tested */
        p_stSlot = &TFMT_g_a_stTextAffiche[ucSlot];
        ucState = (ubiU8)p_stSlot->ulState;
        wPosition = p_stSlot->wPosition;
        lResult = p_stSlot->lResult;
        if (!(wPosition < (ubiS16)strlen(a_cText))) {
            p_stParam->uParam.lValue = lResult;
            p_stParam->eType = AI_C_eGetSetTypeInteger;
            return p_stNode;
        }
    }

    if (hTextSO == NULL) {
        /* création de l'acteur texte (un « always » du modèle donné), placé puis rangé dans la variable
         * EN: creation of the text actor (an "always" of the given model), placed then stored in the variable */
        if (p_stModel != NULL && fn_ucIsAnAlwaysModel(p_stModel)) {
            MAT_fn_vSetIdentity(&stMatrix);
            if (stMatrix.eType == MAT_C_ucIdentityMatrix)
                stMatrix.eType = MAT_C_ucTranslation;
            stMatrix.stTransformMatrix.stCol_3.xX = 1.0f;
            stMatrix.stTransformMatrix.stCol_3.xY = 1.0f;
            stMatrix.stTransformMatrix.stCol_3.xZ = 1.0f;
            stMatrix.stTransformMatrix.stCol_3.xW = 1.0f;
            hNewTextSO = fn_p_stAllocateAlways(p_stModel->h_StandardGame->otObjectModelType, GAM_g_hDynamicWorld,
                                               hSO, 0, &stMatrix);
            if (hNewTextSO != NULL) {
                ulOldDelay = ulDelay;
                hNewTextSO->ucSuperImposedOnWhichViewport = ucViewport;
                M_hEngineObject(hNewTextSO)->h_3dData->ucFlagEndState = 1;
                ucSlot = TFMT_ucSetNumber4CurrentTextAffiche();
                TFMT_g_a_hTextSuperObject[ucSlot] = hNewTextSO;
                p_stSlot = &TFMT_g_a_stTextAffiche[ucSlot];
                p_stSlot->ulLastTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
                p_stSlot->lDelay = (ubiS32)ulDelay;
                stParam.uParam.pValue = hNewTextSO->ulTypeOfLinkedObject == HIE_C_ulActor
                                            ? hNewTextSO->hLinkedObject : NULL;
                stParam.eType = AI_C_eGetSetTypePerso;
                fn_ucSetDsgVar(ucVarTextSO, 0, M_hEngineObject(hSO)->h_Brain->p_stMind, &stParam);
                if (ulDelay == 0) {
                    /* sans délai : tout le texte d'un coup | EN: without delay: the whole text at once */
                    wPosition = -1;
                    lResult = TFMT_wPositionModulesAccordingToText2(&stStatus, hNewTextSO, a_cText, 0, -1, &ucState,
                                                                    &wPosition, &ulDelay);
                    wPosition = (ubiS16)strlen(a_cText);
                } else {
                    lResult = TFMT_wPositionModulesAccordingToText2(&stStatus, hNewTextSO, a_cText, 0, -1, &ucState,
                                                                    &wPosition, &ulDelay);
                }
                fn_vUpdateDelay(&ulDelay, ulOldDelay, p_stSlot);
                fn_vPlaceTextActor(hNewTextSO, a_cText, &stStatus, ucViewportIndex, lX, lY, lZ, &stWorldPos);
            }
        }
    } else {
        /* une lettre de plus quand le délai de l'emplacement est écoulé
         * EN: one more letter when the slot's delay has elapsed */
        p_stSlot = &TFMT_g_a_stTextAffiche[ucSlot];
        ucState = (ubiU8)p_stSlot->ulState;
        if (GAM_g_stEngineStructure.ulCurrentTimerCount - p_stSlot->ulLastTime >= ulDelay) {
            ulOldDelay = (ubiU32)p_stSlot->lDelay;
            ulDelay = ulOldDelay;
            if (ulOldDelay == 0) {
                /* sans délai : toutes les lettres restantes, sauf si la mise en forme en impose un
                 * EN: without delay: all the remaining letters, unless the formatting imposes one */
                while (wPosition < (ubiS16)strlen(a_cText) && ulDelay == 0)
                    lResult = TFMT_wPositionModulesAccordingToText2(&stStatus, hTextSO, a_cText, 0, -1, &ucState,
                                                                    &wPosition, &ulDelay);
            } else {
                lResult = TFMT_wPositionModulesAccordingToText2(&stStatus, hTextSO, a_cText, 0, -1, &ucState,
                                                                &wPosition, &ulDelay);
            }
            ulTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
            p_stSlot->ulLastTime = ulTime;
            fn_vUpdateDelay(&ulDelay, ulOldDelay, p_stSlot);
            p_stSlot->ulLastTime = ulTime;    /* écrit deux fois, comme l'original
                                               * EN: written twice, like the original */
        } else if (lResult != 0) {
            ulOldDelay = (ubiU32)p_stSlot->lDelay;
            ulDelay2 = ulOldDelay;
            lResult = TFMT_wPositionModulesAccordingToText2(&stStatus, hTextSO, a_cText, 0, -1, &ucState,
                                                            &wPosition, &ulDelay2);
            if (ulDelay2 != ulOldDelay) {
                fn_vUpdateDelay(&ulDelay2, ulOldDelay, p_stSlot);
                ulDelay = ulDelay2;
            }
        }
    }

    /* état de l'emplacement (l'emplacement 0 si l'acteur n'a pas pu être créé) et variable du délai
     * EN: state of the slot (slot 0 if the actor could not be created) and delay variable */
    p_stSlot = &TFMT_g_a_stTextAffiche[ucSlot];
    stParam.uParam.lValue = (ubiS32)ulDelay;
    p_stSlot->ulState = ucState;
    stParam.eType = AI_C_eGetSetTypeInteger;
    p_stSlot->lResult = lResult;
    p_stSlot->wPosition = wPosition;
    fn_ucSetDsgVar(ucVarDelay, 0, M_hEngineObject(hSO)->h_Brain->p_stMind, &stParam);
    p_stParam->uParam.lValue = lResult;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return p_stNode;
}
