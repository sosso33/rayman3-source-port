/*
 * lnk.c — module LNK : procédures et fonctions d'IA des liens entre personnages.
 * Chaque procédure retrouve l'acteur lié du personnage visé par l'ultra-opérateur, évalue ses arguments
 * (fn_p_stEvalTree) et renvoie le nœud suivant de l'arbre interprété.
 * Globales : src/lnk/globals.tsv.
 */
#include "lnk.h"

/* États d'un acteur lié (lState, supposés) */
#define LNK_C_lStateIdle 0
#define LNK_C_lStateUnlaunched 2
#define LNK_C_lStateKilled 4

/* Valeurs par défaut */
#define LNK_C_lDefaultSendStatusPeriod 2000
#define LNK_C_lDefaultSendDataRate 166      /* ≈ 1000 / 6 */
#define LNK_C_xDefaultLaunchSpeed 5.0f

extern LNK_tdstLinkActor LNK_g_a_stLinkActors[LNK_C_ucNbLinkActors];
extern MTH3D_tdstVector LNK_g_stDefaultCutPoint;
extern ubiS32 LNK_g_a_lInitParams[3];
extern ubiS32 LNK_g_lAgo;
extern MTH_tdxReal LNK_g_xAgo;
extern LNK_tdstEngineStructure LNK_g_stEngineStructure;

/* Acteur lié d'un personnage (NULL s'il n'en a pas) */
static LNK_tdstLinkActor *LNK_fn_p_stFindActor(HIE_tdstSuperObject *hPerso)
{
    ubiU8 i;

    for (i = 0; i < LNK_C_ucNbLinkActors; i++)
        if (LNK_g_a_stLinkActors[i].hPerso == hPerso)
            return &LNK_g_a_stLinkActors[i];
    return NULL;
}

/* Acteur du personnage visé par l'ultra-opérateur de la procédure (identifiant dans le nœud précédent) */
static LNK_tdstLinkActor *LNK_fn_p_stProcedureActor(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator((ubiS32)p_stNode[-1].ulParam), hSO, &hPerso);
    return LNK_fn_p_stFindActor(hPerso);
}

/* Même chose pour une fonction d'IA */
static LNK_tdstLinkActor *LNK_fn_p_stFunctionActor(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator((ubiS32)p_stNode[-1].ulParam), hSO, &hPerso);
    return LNK_fn_p_stFindActor(hPerso);
}

/* Valeur entière rendue à l'IA */
static void LNK_fn_vReturnInteger(LNK_tdstGetSetParam *p_stParam, ubiS32 lValue)
{
    p_stParam->u.lValue = lValue;
    p_stParam->eType = LNK_C_eParamTypeInteger;
}

/* 0x8fd50 : période d'envoi de l'état (0 : valeur par défaut) */
LNK_tdstNodeInterpret *LNK_fn_SetSendStatusPeriod(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stProcedureActor(hSO, p_stNode);
    LNK_tdstGetSetParam stParam;

    if (p_stActor != NULL) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (stParam.u.lValue != 0)
            p_stActor->lSendStatusPeriod = stParam.u.lValue;
        else
            p_stActor->lSendStatusPeriod = LNK_C_lDefaultSendStatusPeriod;
    }
    return p_stNode;
}

/* 0x8fe90 : débit d'envoi en envois par seconde (octet ; 0 : valeur par défaut), rangé en délai (ms) */
LNK_tdstNodeInterpret *LNK_fn_SetSendDataRate(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stProcedureActor(hSO, p_stNode);
    LNK_tdstGetSetParam stParam;

    if (p_stActor != NULL) {
        ubiU8 ucRate;

        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucRate = (ubiU8)stParam.u.lValue;
        if (ucRate != 0)
            p_stActor->lSendDataRate = 1000 / (ubiS32)ucRate;
        else
            p_stActor->lSendDataRate = LNK_C_lDefaultSendDataRate;
    }
    return p_stNode;
}

/* 0x92620 : passe l'acteur à l'état « non lancé » */
LNK_tdstNodeInterpret *LNK_fn_SetUnlaunch(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stProcedureActor(hSO, p_stNode);

    if (p_stActor != NULL) {
        p_stActor->lState = LNK_C_lStateUnlaunched;
        fn_StateConstructor(p_stActor);
    }
    return p_stNode;
}

/* 0x92730 : drapeau « tout droit » ; la valeur associée vaut 30 sans le drapeau, 0 avec */
LNK_tdstNodeInterpret *LNK_fn_SetFlagStraight(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stProcedureActor(hSO, p_stNode);
    LNK_tdstGetSetParam stParam;

    if (p_stActor != NULL) {
        ubiS32 lFlag;

        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lFlag = stParam.u.lValue;
        p_stActor->lFlagStraight = lFlag;
        p_stActor->xStraightValue = (MTH_tdxReal)(lFlag != 0 ? 0 : 30);
    }
    return p_stNode;
}

/* 0x92890 : vitesse de lancement (entier non signé) ; 5 si elle n'est pas positive */
LNK_tdstNodeInterpret *LNK_fn_SetLaunchSpeed(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stProcedureActor(hSO, p_stNode);
    LNK_tdstGetSetParam stParam;

    if (p_stActor != NULL) {
        MTH_tdxReal xSpeed;

        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xSpeed = (MTH_tdxReal)(ubiU32)stParam.u.lValue;
        p_stActor->xLaunchSpeed = xSpeed;
        if (!(xSpeed > 0.0f))
            p_stActor->xLaunchSpeed = LNK_C_xDefaultLaunchSpeed;
    }
    return p_stNode;
}

/* 0x929d0 : vitesse de la jauge (réel, ou entier converti) */
LNK_tdstNodeInterpret *LNK_fn_p_SetGaugeSpeed(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stProcedureActor(hSO, p_stNode);
    LNK_tdstGetSetParam stParam;

    if (p_stActor != NULL) {
        MTH_tdxReal xSpeed;

        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (stParam.eType == LNK_C_eParamTypeReal)
            xSpeed = stParam.u.xValue;
        else
            xSpeed = (MTH_tdxReal)stParam.u.lValue;
        p_stActor->xGaugeSpeed = xSpeed;
    }
    return p_stNode;
}

/* 0x92b20 : position du point de coupure demandé (point par défaut hors limites ou sans acteur) */
LNK_tdstNodeInterpret *LNK_fn_p_GetCutPoint(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode,
                                            LNK_tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;
    LNK_tdstGetSetParam stIndex;
    LNK_tdstLinkActor *p_stActor;
    const MTH3D_tdstVector *p_stPoint;
    ubiU16 uwIndex;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator((ubiS32)p_stNode[-1].ulParam), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stIndex);
    uwIndex = (ubiU16)stIndex.u.lValue;
    p_stActor = LNK_fn_p_stFindActor(hPerso);
    if (p_stActor != NULL && uwIndex < p_stActor->ucNbCutPoints)
        p_stPoint = &p_stActor->a_stCutPoints[uwIndex].stPosition;
    else
        p_stPoint = &LNK_g_stDefaultCutPoint;
    R3_CopyWord(&p_stParam->u.stVector.xX, &p_stPoint->xX);
    R3_CopyWord(&p_stParam->u.stVector.xY, &p_stPoint->xY);
    R3_CopyWord(&p_stParam->u.stVector.xZ, &p_stPoint->xZ);
    p_stParam->eType = LNK_C_eParamTypeVector;
    return p_stNode;
}

/* 0x92cd0 : nombre de points de coupure */
LNK_tdstNodeInterpret *LNK_fn_p_GetNoCutPoints(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode,
                                               LNK_tdstGetSetParam *p_stParam)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stFunctionActor(hSO, p_stNode);

    LNK_fn_vReturnInteger(p_stParam, p_stActor != NULL ? p_stActor->ucNbCutPoints : 0);
    return p_stNode;
}

/* 0x92e10 : tue le lien ; rend 1 si l'acteur existe */
LNK_tdstNodeInterpret *LNK_fn_p_Kill(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode,
                                     LNK_tdstGetSetParam *p_stParam)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stFunctionActor(hSO, p_stNode);

    if (p_stActor != NULL) {
        p_stActor->lState = LNK_C_lStateKilled;
        fn_StateConstructor(p_stActor);
        LNK_fn_vReturnInteger(p_stParam, 1);
    } else {
        LNK_fn_vReturnInteger(p_stParam, 0);
    }
    return p_stNode;
}

/* 0x93860 : deux arguments globaux (entier ramené à 0 s'il est négatif, réel) */
LNK_tdstNodeInterpret *LNK_fn_p_SetAgo(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode)
{
    LNK_tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    LNK_g_lAgo = stParam.u.lValue;
    if (stParam.u.lValue < 0)
        LNK_g_lAgo = 0;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    LNK_g_xAgo = stParam.u.xValue;
    return p_stNode;
}

/* Position (translation de la matrice globale) du super-objet, copiée mot à mot */
static void LNK_fn_vCopyPosition(MTH3D_tdstVector *p_stDst, HIE_tdstSuperObject *const *p_hSO)
{
    R3_CopyWord(&p_stDst->xX, &((LNK_tdstTransformation *)(*p_hSO)->hGlobalMatrix)->stTranslation.xX);
    R3_CopyWord(&p_stDst->xY, &((LNK_tdstTransformation *)(*p_hSO)->hGlobalMatrix)->stTranslation.xY);
    R3_CopyWord(&p_stDst->xZ, &((LNK_tdstTransformation *)(*p_hSO)->hGlobalMatrix)->stTranslation.xZ);
}

/* 0x93930 : crée le lien du personnage dans le premier emplacement libre (rend 1, 0 s'il n'y en a pas).
 * Arguments : objet de départ, objet d'arrivée, partenaire, trois entiers. */
LNK_tdstNodeInterpret *LNK_fn_p_Init(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode,
                                     LNK_tdstGetSetParam *p_stParam)
{
    LNK_tdstLinkActor *p_stActor = NULL;
    LNK_tdstGetSetParam stParam;
    HIE_tdstSuperObject *hPartner;
    ubiU8 i;

    for (i = 0; i < LNK_C_ucNbLinkActors; i++) {
        if (LNK_g_a_stLinkActors[i].hPerso == NULL) {
            p_stActor = &LNK_g_a_stLinkActors[i];
            p_stActor->ucIndex = i;
            p_stActor->hPerso = hSO;
            break;
        }
    }
    if (p_stActor == NULL) {
        LNK_fn_vReturnInteger(p_stParam, 0);
        return p_stNode;
    }
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stActor->hStartObject =
        fn_h_StandardGameGetSuperObject(((LNK_tdstEngineObject *)stParam.u.pValue)->p_stStdGame);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stActor->hEndObject =
        fn_h_StandardGameGetSuperObject(((LNK_tdstEngineObject *)stParam.u.pValue)->p_stStdGame);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hPartner = fn_h_StandardGameGetSuperObject(((LNK_tdstEngineObject *)stParam.u.pValue)->p_stStdGame);
    if (hPartner != NULL && hPartner != hSO) {
        LNK_tdstLinkActor *p_stOther;

        p_stActor->bHasPartner = 1;
        p_stOther = LNK_fn_p_stFindActor(hPartner);
        if (p_stOther != NULL) {
            p_stActor->ucIndex = p_stOther->ucIndex;
            p_stOther->hPartner = hSO;
        }
    } else {
        p_stActor->bHasPartner = 0;
    }
    for (i = 0; i < 3; i++) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        LNK_g_a_lInitParams[i] = stParam.u.lValue;
    }

    p_stActor->xValue2c = 0.7f;
    p_stActor->ucNbCutPoints = 2;
    LNK_fn_vCopyPosition(&p_stActor->a_stCutPoints[0].stPosition, &p_stActor->hStartObject);
    p_stActor->a_stCutPoints[0].stPosition.xZ = p_stActor->a_stCutPoints[0].stPosition.xZ + 1.2f;
    LNK_fn_vCopyPosition(&p_stActor->a_stCutPoints[1].stPosition, &p_stActor->hEndObject);
    p_stActor->a_stCutPoints[1].stPosition.xZ = p_stActor->a_stCutPoints[1].stPosition.xZ + 0.05f;
    p_stActor->lFlagStraight = 0;
    p_stActor->xStraightValue = 30.0f;
    p_stActor->xLaunchSpeed = 100.0f;
    p_stActor->xGaugeSpeed = 1.0f;
    p_stActor->ucFlag1d = 1;
    p_stActor->lSendDataRate = LNK_C_lDefaultSendDataRate;
    p_stActor->lSendStatusPeriod = LNK_C_lDefaultSendStatusPeriod;
    p_stActor->lValue14ac = 0;
    p_stActor->uwCounter1490 = 0;
    {
        ubiU32 ulTime = LNK_g_stEngineStructure.ulCurrentTime;

        p_stActor->ulTime14a0 = ulTime;
        p_stActor->ulTime149c = ulTime;
    }
    p_stActor->lState = LNK_C_lStateIdle;
    fn_StateConstructor(p_stActor);
    for (i = 0; i < LNK_C_ucNbCutPoints; i++) {
        p_stActor->a_stCutPoints[i].stOtherPosition.xX = 0.0f;
        p_stActor->a_stCutPoints[i].stOtherPosition.xY = 0.0f;
        p_stActor->a_stCutPoints[i].stOtherPosition.xZ = 0.0f;
    }
    R3_CopyWord(&p_stActor->a_stCutPoints[0].stOtherPosition.xX, &p_stActor->a_stCutPoints[0].stPosition.xX);
    R3_CopyWord(&p_stActor->a_stCutPoints[0].stOtherPosition.xY, &p_stActor->a_stCutPoints[0].stPosition.xY);
    R3_CopyWord(&p_stActor->a_stCutPoints[0].stOtherPosition.xZ, &p_stActor->a_stCutPoints[0].stPosition.xZ);
    R3_CopyWord(&p_stActor->a_stCutPoints[1].stOtherPosition.xX, &p_stActor->a_stCutPoints[1].stPosition.xX);
    R3_CopyWord(&p_stActor->a_stCutPoints[1].stOtherPosition.xY, &p_stActor->a_stCutPoints[1].stPosition.xY);
    R3_CopyWord(&p_stActor->a_stCutPoints[1].stOtherPosition.xZ, &p_stActor->a_stCutPoints[1].stPosition.xZ);
    p_stActor->lValue1498 = 0;
    p_stActor->ulHasPartner1494 = (p_stActor->bHasPartner != 0);
    p_stActor->ucFlag1484 = 0;
    p_stActor->lValue14b4 = 1;
    LNK_fn_vReturnInteger(p_stParam, 1);
    return p_stNode;
}
