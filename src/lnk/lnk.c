/*
 * lnk.c — module LNK : procédures et fonctions d'IA des liens entre personnages.
 * Chaque procédure retrouve l'acteur lié du personnage visé par l'ultra-opérateur, évalue ses arguments
 * (fn_p_stEvalTree) et renvoie le nœud suivant de l'arbre interprété.
 * Globales : src/lnk/globals.tsv.
 *
 * EN: lnk.c — LNK module: AI procedures and functions of the links between characters.
 * Each procedure finds the linked actor of the character targeted by the ultra-operator, evaluates its
 * arguments (fn_p_stEvalTree) and returns the next node of the interpreted tree.
 * Globals: src/lnk/globals.tsv.
 */
#include "lnk.h"
#include "../platform/r3_port.h"

/* États d'un acteur lié (lState, supposés) | EN: States of a linked actor (lState, assumed) */
#define LNK_C_lStateIdle 0
#define LNK_C_lStateUnlaunched 2
#define LNK_C_lStateKilled 4

/* Valeurs par défaut | EN: Default values */
#define LNK_C_lDefaultSendStatusPeriod 2000
#define LNK_C_lDefaultSendDataRate 166      /* ≈ 1000 / 6 */
#define LNK_C_xDefaultLaunchSpeed 5.0f

extern LNK_tdstLinkActor LNK_g_a_stLinkActors[LNK_C_ucNbLinkActors];
extern MTH3D_tdstVector LNK_g_stDefaultCutPoint;
extern void *LNK_g_a_lInitParams[3];   /* matériaux (pointeurs) donnés à LNK_fn_p_Init
                                        * EN: materials (pointers) given to LNK_fn_p_Init */
extern ubiS32 LNK_g_lAgo;
extern MTH_tdxReal LNK_g_xAgo;

/* Acteur lié d'un personnage (NULL s'il n'en a pas) | EN: Linked actor of a character (NULL if it has none) */
static LNK_tdstLinkActor *LNK_fn_p_stFindActor(HIE_tdstSuperObject *hPerso)
{
    ubiU8 i;

    for (i = 0; i < LNK_C_ucNbLinkActors; i++)
        if (LNK_g_a_stLinkActors[i].hPerso == hPerso)
            return &LNK_g_a_stLinkActors[i];
    return NULL;
}

/* Acteur du personnage visé par l'ultra-opérateur de la procédure (identifiant dans le nœud précédent)
 * EN: Actor of the character targeted by the procedure's ultra-operator (identifier in the previous node) */
static LNK_tdstLinkActor *LNK_fn_p_stProcedureActor(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    return LNK_fn_p_stFindActor(hPerso);
}

/* Même chose pour une fonction d'IA | EN: Same thing for an AI function */
static LNK_tdstLinkActor *LNK_fn_p_stFunctionActor(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    return LNK_fn_p_stFindActor(hPerso);
}

/* Valeur entière rendue à l'IA | EN: Integer value returned to the AI */
static void LNK_fn_vReturnInteger(tdstGetSetParam *p_stParam, ubiS32 lValue)
{
    p_stParam->uParam.lValue = lValue;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
}

/* 0x8fd50 : période d'envoi de l'état (0 : valeur par défaut) | EN: state sending period (0: default value) */
tdstNodeInterpret *LNK_fn_SetSendStatusPeriod(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stProcedureActor(hSO, p_stNode);
    tdstGetSetParam stParam;

    if (p_stActor != NULL) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (stParam.uParam.lValue != 0)
            p_stActor->lSendStatusPeriod = stParam.uParam.lValue;
        else
            p_stActor->lSendStatusPeriod = LNK_C_lDefaultSendStatusPeriod;
    }
    return p_stNode;
}

/* 0x8fe90 : débit d'envoi en envois par seconde (octet ; 0 : valeur par défaut), rangé en délai (ms)
 * EN: send rate in sends per second (byte; 0: default value), stored as a delay (ms) */
tdstNodeInterpret *LNK_fn_SetSendDataRate(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stProcedureActor(hSO, p_stNode);
    tdstGetSetParam stParam;

    if (p_stActor != NULL) {
        ubiU8 ucRate;

        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        ucRate = (ubiU8)stParam.uParam.lValue;
        if (ucRate != 0)
            p_stActor->lSendDataRate = 1000 / (ubiS32)ucRate;
        else
            p_stActor->lSendDataRate = LNK_C_lDefaultSendDataRate;
    }
    return p_stNode;
}

/* 0x92620 : passe l'acteur à l'état « non lancé » | EN: sets the actor to the "not launched" state */
tdstNodeInterpret *LNK_fn_SetUnlaunch(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stProcedureActor(hSO, p_stNode);

    if (p_stActor != NULL) {
        p_stActor->lState = LNK_C_lStateUnlaunched;
        fn_StateConstructor(p_stActor);
    }
    return p_stNode;
}

/* 0x92730 : drapeau « tout droit » ; la valeur associée vaut 30 sans le drapeau, 0 avec
 * EN: "straight" flag; the associated value is 30 without the flag, 0 with it */
tdstNodeInterpret *LNK_fn_SetFlagStraight(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stProcedureActor(hSO, p_stNode);
    tdstGetSetParam stParam;

    if (p_stActor != NULL) {
        ubiS32 lFlag;

        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lFlag = stParam.uParam.lValue;
        p_stActor->lFlagStraight = lFlag;
        p_stActor->xStraightValue = (MTH_tdxReal)(lFlag != 0 ? 0 : 30);
    }
    return p_stNode;
}

/* 0x92890 : vitesse de lancement (entier non signé) ; 5 si elle n'est pas positive
 * EN: launch speed (unsigned integer); 5 if it is not positive */
tdstNodeInterpret *LNK_fn_SetLaunchSpeed(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stProcedureActor(hSO, p_stNode);
    tdstGetSetParam stParam;

    if (p_stActor != NULL) {
        MTH_tdxReal xSpeed;

        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xSpeed = (MTH_tdxReal)(ubiU32)stParam.uParam.lValue;
        p_stActor->xLaunchSpeed = xSpeed;
        if (!(xSpeed > 0.0f))
            p_stActor->xLaunchSpeed = LNK_C_xDefaultLaunchSpeed;
    }
    return p_stNode;
}

/* 0x929d0 : vitesse de la jauge (réel, ou entier converti) | EN: gauge speed (float, or converted integer) */
tdstNodeInterpret *LNK_fn_p_SetGaugeSpeed(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stProcedureActor(hSO, p_stNode);
    tdstGetSetParam stParam;

    if (p_stActor != NULL) {
        MTH_tdxReal xSpeed;

        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (stParam.eType == AI_C_eGetSetTypeReal)
            xSpeed = stParam.uParam.xValue;
        else
            xSpeed = (MTH_tdxReal)stParam.uParam.lValue;
        p_stActor->xGaugeSpeed = xSpeed;
    }
    return p_stNode;
}

/* 0x92b20 : position du point de coupure demandé (point par défaut hors limites ou sans acteur)
 * EN: position of the requested cut point (default point if out of bounds or without an actor) */
tdstNodeInterpret *LNK_fn_p_GetCutPoint(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;
    tdstGetSetParam stIndex;
    LNK_tdstLinkActor *p_stActor;
    const MTH3D_tdstVector *p_stPoint;
    ubiU16 uwIndex;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stIndex);
    uwIndex = (ubiU16)stIndex.uParam.lValue;
    p_stActor = LNK_fn_p_stFindActor(hPerso);
    if (p_stActor != NULL && uwIndex < p_stActor->ucNbCutPoints)
        p_stPoint = &p_stActor->a_stCutPoints[uwIndex].stPosition;
    else
        p_stPoint = &LNK_g_stDefaultCutPoint;
    R3_CopyWord(&p_stParam->uParam.stVector.xX, &p_stPoint->xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY, &p_stPoint->xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ, &p_stPoint->xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* 0x92cd0 : nombre de points de coupure | EN: number of cut points */
tdstNodeInterpret *LNK_fn_p_GetNoCutPoints(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stFunctionActor(hSO, p_stNode);

    LNK_fn_vReturnInteger(p_stParam, p_stActor != NULL ? p_stActor->ucNbCutPoints : 0);
    return p_stNode;
}

/* 0x92e10 : tue le lien ; rend 1 si l'acteur existe | EN: kills the link; returns 1 if the actor exists */
tdstNodeInterpret *LNK_fn_p_Kill(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                     tdstGetSetParam *p_stParam)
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

/* 0x93860 : deux arguments globaux (entier ramené à 0 s'il est négatif, réel)
 * EN: two global arguments (integer brought back to 0 if negative, float) */
tdstNodeInterpret *LNK_fn_p_SetAgo(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    LNK_g_lAgo = stParam.uParam.lValue;
    if (stParam.uParam.lValue < 0)
        LNK_g_lAgo = 0;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    LNK_g_xAgo = stParam.uParam.xValue;
    return p_stNode;
}

/* Position (translation de la matrice globale) du super-objet, copiée mot à mot
 * EN: Position (translation of the global matrix) of the superobject, copied word by word */
static void LNK_fn_vCopyPosition(MTH3D_tdstVector *p_stDst, HIE_tdstSuperObject *const *p_hSO)
{
    R3_CopyWord(&p_stDst->xX, &((MAT_tdstTransformation *)(*p_hSO)->hGlobalMatrix)->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&p_stDst->xY, &((MAT_tdstTransformation *)(*p_hSO)->hGlobalMatrix)->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&p_stDst->xZ, &((MAT_tdstTransformation *)(*p_hSO)->hGlobalMatrix)->stTransformMatrix.stCol_3.xZ);
}

/* 0x93930 : crée le lien du personnage dans le premier emplacement libre (rend 1, 0 s'il n'y en a pas).
 * Arguments : objet de départ, objet d'arrivée, partenaire, trois entiers.
 * EN: creates the character's link in the first free slot (returns 1, 0 if there is none).
 * Arguments: start object, end object, partner, three integers. */
tdstNodeInterpret *LNK_fn_p_Init(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                     tdstGetSetParam *p_stParam)
{
    LNK_tdstLinkActor *p_stActor = NULL;
    tdstGetSetParam stParam;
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
        fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    p_stActor->hEndObject =
        fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hPartner = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame);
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
        LNK_g_a_lInitParams[i] = stParam.uParam.pValue;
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
        ubiU32 ulTime = GAM_g_stEngineStructure.ulCurrentTimerCount;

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
    p_stActor->lReceiveFrame = (p_stActor->bHasPartner != 0);
    p_stActor->ucFlag1484 = 0;
    p_stActor->lValue14b4 = 1;
    LNK_fn_vReturnInteger(p_stParam, 1);
    return p_stNode;
}

/* ===================================================================================================== *
 * Vague 5
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Wave 5
 * ===================================================================================================== */

#define LNK_C_ulNbNetEvents 1000
#define LNK_C_ulNetEventNoTime 30000000u     /* date d'un événement vide (supposé : « jamais »)
                                              * EN: date of an empty event (assumed: "never") */
#define LNK_C_lInitialAgo 21                 /* valeur de LNK_g_lAgo après LNK_fn_p_InitAll
                                              * EN: value of LNK_g_lAgo after LNK_fn_p_InitAll */
#define LNK_C_ucNoIndex 0xff
#define LNK_C_xSpeedScale 1000.0f            /* ulFrameDuration : millièmes | EN: ulFrameDuration: thousandths */
#define LNK_C_xNearDistance 5.0f             /* sous cette longueur, le lien à deux points ralentit (supposé)
                                              * EN: below this length, the two-point link slows down (assumed) */

/* Vue de l'événement réseau (28 octets) : définition complète LNK_tdstNetEvent dans src/ai_interp/link.c
 * EN: View of the network event (28 bytes): full definition LNK_tdstNetEvent in src/ai_interp/link.c */
typedef struct LNK_tdstNetEventView {
    ubiU8 aUnknown00[8];
    ubiU32 ulTime;                           /* +0x08 */
    ubiU8 aUnknown0c[0x10];
} LNK_tdstNetEventView;
_Static_assert(sizeof(LNK_tdstNetEventView) == 28, "LNK_tdstNetEventView");

extern LNK_tdstNetEventView LNK_g_a_stNetEvents[LNK_C_ulNbNetEvents];
extern ubiU16 LNK_g_uwNetEventIndex;
extern ubiU16 LNK_g_uwNetEventCount;
extern ubiS32 LNK_g_bNetEventAllowed;
extern ubiS32 LNK_g_bNetEventSent;

/* 0x8ffd0 : procédure sans effet | EN: procedure with no effect */
tdstNodeInterpret *LNK_fn_p_SetLag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    (void)hSO;
    return p_stNode;
}

/* 0x93d70 : vide les huit emplacements d'acteurs liés et la file des événements réseau
 * EN: empties the eight linked actor slots and the network event queue */
tdstNodeInterpret *LNK_fn_p_InitAll(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiU32 i;

    (void)hSO;
    for (i = 0; i < LNK_C_ucNbLinkActors; i++) {
        LNK_g_a_stLinkActors[i].hPartner = NULL;
        LNK_g_a_stLinkActors[i].hPerso = NULL;
        LNK_g_a_stLinkActors[i].ucIndex = LNK_C_ucNoIndex;
    }
    LNK_g_uwNetEventIndex = 0;
    LNK_g_uwNetEventCount = 0;
    for (i = LNK_C_ulNbNetEvents; i-- != 0;)
        LNK_g_a_stNetEvents[i].ulTime = LNK_C_ulNetEventNoTime;
    LNK_g_lAgo = LNK_C_lInitialAgo;
    LNK_g_stDefaultCutPoint.xX = 0.0f;
    LNK_g_stDefaultCutPoint.xY = 0.0f;
    LNK_g_stDefaultCutPoint.xZ = 0.0f;
    return p_stNode;
}

/* 0x922f0 : direction du lien depuis son dernier point de coupure (vers l'avant-dernier), mise à la longueur
 * vitesse / distance ; argument : vitesse (sinon xLaunchSpeed). Lien réduit à moins de deux points : état
 * « décroché ». Distance nulle : l'avant-dernier point est supprimé (s'il en reste plus de deux), vecteur nul.
 * EN: direction of the link from its last cut point (toward the second to last), set to length
 * speed / distance; argument: speed (otherwise xLaunchSpeed). Link reduced to fewer than two points:
 * "detached" state. Zero distance: the second to last point is removed (if more than two remain), null
 * vector. */
tdstNodeInterpret *LNK_fn_p_FollowLinkDirection(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso;
    LNK_tdstLinkActor *p_stActor;
    MTH3D_tdstVector stDir;
    tdstGetSetParam stParam;
    MTH_tdxReal xSpeed, xDist;
    ubiU8 ucNb;

    fn_vGetUltraOperatorPerso(fn_ucGetFunctionUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    stDir.xX = 0.0f;
    stDir.xY = 0.0f;
    stDir.xZ = 0.0f;
    /* l'original cherche l'acteur de hSO lui-même : le personnage de l'ultra-opérateur n'est pas utilisé
     * EN: the original looks up the actor of hSO itself: the ultra-operator's character is not used */
    p_stActor = LNK_fn_p_stFindActor(hSO);
    if (p_stActor != NULL) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (stParam.eType == AI_C_eGetSetTypeReal)
            xSpeed = stParam.uParam.xValue;
        else
            xSpeed = (MTH_tdxReal)stParam.uParam.lValue;
        if (!(xSpeed > 0.0f))
            xSpeed = p_stActor->xLaunchSpeed;
        ucNb = p_stActor->ucNbCutPoints;
        if (ucNb > 1) {
            MTH3D_tdstVector *p_stLast = &p_stActor->a_stCutPoints[ucNb - 1].stPosition;
            MTH3D_tdstVector *p_stPrev = &p_stActor->a_stCutPoints[ucNb - 2].stPosition;
            MTH_tdxReal xDX = p_stPrev->xX - p_stLast->xX;
            MTH_tdxReal xDY = p_stPrev->xY - p_stLast->xY;
            MTH_tdxReal xDZ = p_stPrev->xZ - p_stLast->xZ;

            stDir.xX = xDX;
            stDir.xY = xDY;
            stDir.xZ = xDZ;
            xDist = (MTH_tdxReal)sqrt(xDZ * xDZ + (xDX * xDX + xDY * xDY));
            if (p_stActor->ulFrameDuration != 0)
                xSpeed = xSpeed * (MTH_tdxReal)p_stActor->ulFrameDuration / LNK_C_xSpeedScale;
            else
                xSpeed = 1.0f;
            if (xDist > 0.0f) {
                if (ucNb == 2) {
                    /* lien direct : longueur entre les deux extrémités, adoucie de près
                     * EN: direct link: length between the two ends, smoothed when close */
                    MTH3D_tdstVector *p_stA = &p_stActor->a_stCutPoints[0].stPosition;
                    MTH3D_tdstVector *p_stB = &p_stActor->a_stCutPoints[1].stPosition;
                    MTH_tdxReal xAX = p_stA->xX - p_stB->xX;
                    MTH_tdxReal xAY = p_stA->xY - p_stB->xY;
                    MTH_tdxReal xAZ = p_stA->xZ - p_stB->xZ;

                    xDist = (MTH_tdxReal)sqrt(xAZ * xAZ + (xAX * xAX + xAY * xAY));
                    if (xDist < LNK_C_xNearDistance)
                        xDist = (MTH_tdxReal)((double)xDist * (3.5 - (double)(xDist * 0.5f)));
                }
                xDist = xSpeed / xDist;
                stDir.xX = stDir.xX * xDist;
                stDir.xY = stDir.xY * xDist;
                stDir.xZ = stDir.xZ * xDist;
            } else {
                if (ucNb > 2)
                    fn_DeleteCutPoint(p_stActor, (ubiU8)(ucNb - 2), (ubiU8)(ucNb - 2));
                stDir.xX = 0.0f;
                stDir.xY = 0.0f;
                stDir.xZ = 0.0f;
            }
        } else {
            p_stActor->lState = LNK_C_lStateUnlaunched;
            fn_StateConstructor(p_stActor);
        }
    }
    p_stParam->uParam.stVector = stDir;
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

#define LNK_C_lStateLaunched 1               /* lien tendu entre ses deux objets (supposé)
                                              * EN: link taut between its two objects (assumed) */
#define LNK_C_lStateCrunchStart 2            /* lien qui se replie vers l'objet de départ (supposé)
                                              * EN: link retracting toward the start object (assumed) */
#define LNK_C_lStateCrunchEnd 3              /* lien qui se replie vers l'objet d'arrivée (supposé)
                                              * EN: link retracting toward the end object (assumed) */
#define LNK_C_ulNetEventCutPoints 107        /* événement réseau envoyé après le déplacement des points (supposé)
                                              * EN: network event sent after the points are moved (assumed) */
#define LNK_C_xStartHeight 1.2f              /* hauteur du point de départ au-dessus de son objet
                                              * EN: height of the start point above its object */
#define LNK_C_xEndHeight 0.05f               /* hauteur du point d'arrivée au-dessus de son objet
                                              * EN: height of the end point above its object */
#define LNK_C_xStraightMax 60.0f             /* xStraightValue au-delà de laquelle le lien droit cède (supposé)
                                              * EN: xStraightValue beyond which the straight link gives way (assumed) */

/* Résultats de LNK_fn_p_DoBehaviour (supposés) | EN: Results of LNK_fn_p_DoBehaviour (assumed) */
#define LNK_C_ulBehaviourIdle 0
#define LNK_C_ulBehaviourActive 1
#define LNK_C_ulBehaviourLaunching 2
#define LNK_C_ulBehaviourCrunchedStart 3
#define LNK_C_ulBehaviourCrunchedEnd 4
#define LNK_C_ulBehaviourStraightBroken 5

/* Envoi autorisé 9 fois sur 10 (supposé : perte de paquets simulée)
 * EN: Sending allowed 9 times out of 10 (assumed: simulated packet loss) */
static ubiS32 LNK_fn_bRandomSend(void)
{
    return (rand() % 10) < 9;
}

/* Point de coupure placé sur l'objet (translation de sa matrice globale), relevé de xHeight
 * EN: Cut point placed on the object (translation of its global matrix), raised by xHeight */
static void LNK_fn_vPlaceCutPoint(LNK_tdstCutPoint *p_stCut, HIE_tdstSuperObject *const *p_hSO, MTH_tdxReal xHeight)
{
    LNK_fn_vCopyPosition(&p_stCut->stPosition, p_hSO);
    p_stCut->stPosition.xZ = p_stCut->stPosition.xZ + xHeight;
}

/* Suivant d'un objet de départ dans la chaîne des liens : objet d'arrivée du premier acteur placé qui part de lui
 * EN: Successor of a start object in the chain of links: end object of the first placed actor that starts from
 * it */
static HIE_tdstSuperObject *LNK_fn_hNextInChain(HIE_tdstSuperObject *hObject)
{
    ubiU8 i;

    if (hObject == NULL)
        return NULL;
    for (i = 0; i < LNK_C_ucNbLinkActors; i++)
        if (LNK_g_a_stLinkActors[i].hStartObject == hObject && (ubiS8)LNK_g_a_stLinkActors[i].ucIndex >= 0)
            return LNK_g_a_stLinkActors[i].hEndObject;
    return NULL;
}

/* 0x92f60 : une trame du lien du personnage : horloges et envois réseau, puis selon l'état : lancement,
 * suivi des objets et des points de coupure, repli. Rend à l'IA un entier décrivant la situation.
 * EN: one frame of the character's link: network clocks and sends, then depending on the state: launch,
 * following of the objects and cut points, retraction. Returns to the AI an integer describing the
 * situation. */
tdstNodeInterpret *LNK_fn_p_DoBehaviour(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam)
{
    LNK_tdstLinkActor *p_stActor = LNK_fn_p_stFindActor(hSO);
    ubiS32 lOldState;
    ubiU32 ulResult;
    ubiU8 ucNb;

    if (p_stActor == NULL) {
        LNK_fn_vReturnInteger(p_stParam, 0);
        return p_stNode;
    }
    lOldState = p_stActor->lState;
    p_stActor->ulCurrentTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    /* vague 10 : condition inversée corrigée (greffe sur Wood_19) : les envois sont tirés quand l'acteur n'a PAS
     * de partenaire (bf eq après cmpwi bHasPartner, 0)
     * EN: wave 10: inverted condition fixed (graft on Wood_19): sends are drawn when the actor has NO
     * partner (bf eq after cmpwi bHasPartner, 0) */
    if (p_stActor->bHasPartner == 0) {
        if (p_stActor->ulCurrentTime - (ubiU32)p_stActor->lValue14ac > (ubiU32)p_stActor->lSendDataRate) {
            p_stActor->lValue14ac = (ubiS32)p_stActor->ulCurrentTime;
            p_stActor->lValue14b4 = LNK_fn_bRandomSend();
        } else {
            p_stActor->lValue14b4 = 0;
        }
        if (p_stActor->ulCurrentTime - p_stActor->ulLastStatusTime > (ubiU32)p_stActor->lSendStatusPeriod) {
            p_stActor->ulLastStatusTime = p_stActor->ulCurrentTime;
            LNK_g_bNetEventAllowed = LNK_fn_bRandomSend();
        } else {
            LNK_g_bNetEventAllowed = 0;
        }
    } else {
        p_stActor->lValue14b4 = 0;
        LNK_g_bNetEventAllowed = 0;
    }
    LNK_g_bNetEventSent = p_stActor->lValue14b4;
    p_stActor->lValue1498++;

    ucNb = p_stActor->ucNbCutPoints;
    switch (p_stActor->lState) {
    case LNK_C_lStateLaunched: {
        ubiU16 uw;

        LNK_fn_vPlaceCutPoint(&p_stActor->a_stCutPoints[0], &p_stActor->hStartObject, LNK_C_xStartHeight);
        LNK_fn_vPlaceCutPoint(&p_stActor->a_stCutPoints[ucNb - 1], &p_stActor->hEndObject, LNK_C_xEndHeight);
        if (p_stActor->bHasPartner != 0) {
            fn_NetReceiveEvents(p_stActor);
        } else if (p_stActor->lFlagStraight != 0) {
            fn_CheckStraightCollision(p_stActor);
        } else {
            ubiS32 lLast;
            ubiU16 uwNbMoved;

            fn_DeleteLoops(p_stActor);
            lLast = (ubiS32)p_stActor->ucNbCutPoints - 1;
            for (uw = 0; (ubiS32)uw < lLast; uw++)
                fn_CheckNewCutPoint(p_stActor, uw);
            uw = 0;
            while ((ubiS32)uw < (ubiS32)p_stActor->ucNbCutPoints - 2)
                if (fn_CheckDeletedCutPoint(p_stActor, uw) == 0)
                    uw++;
            uwNbMoved = (ubiU16)(p_stActor->ucNbCutPoints - 2);
            if (uwNbMoved != 0) {
                for (uw = 0; uw < uwNbMoved; uw++)
                    fn_MoveCutPoint(p_stActor, uw);
                if (LNK_g_bNetEventAllowed != 0)
                    fn_NetSendEvent(p_stActor, LNK_C_ulNetEventCutPoints, 0, &LNK_g_stDefaultCutPoint, 0.0f);
            }
        }
        /* position de chaque point (sauf le dernier) mémorisée
         * EN: position of each point (except the last) memorized */
        {
            ubiS32 lNb = (ubiS32)p_stActor->ucNbCutPoints - 1;

            for (uw = 0; (ubiS32)uw < lNb; uw++) {
                LNK_tdstCutPoint *p_stCut = &p_stActor->a_stCutPoints[uw];

                R3_CopyWord(&p_stCut->stOtherPosition.xX, &p_stCut->stPosition.xX);
                R3_CopyWord(&p_stCut->stOtherPosition.xY, &p_stCut->stPosition.xY);
                R3_CopyWord(&p_stCut->stOtherPosition.xZ, &p_stCut->stPosition.xZ);
            }
        }
        fn_DisplayLink(p_stActor, 1);
        break;
    }
    case LNK_C_lStateIdle:
        LNK_fn_vPlaceCutPoint(&p_stActor->a_stCutPoints[0], &p_stActor->hStartObject, LNK_C_xStartHeight);
        LNK_fn_vPlaceCutPoint(&p_stActor->a_stCutPoints[1], &p_stActor->hEndObject, LNK_C_xEndHeight);
        switch (fn_Launch(p_stActor)) {
        case 0:
            fn_DisplayLink(p_stActor, 0);   /* affiché deux fois dans l'original
                                             * EN: displayed twice in the original */
            break;
        case 1: {
            /* chaîne des liens refermée sur l'objet de départ : repli ; chaîne ouverte : lien tendu
             * EN: chain of links closed back on the start object: retraction; open chain: taut link */
            HIE_tdstSuperObject *hObject = p_stActor->hStartObject;

            do
                hObject = LNK_fn_hNextInChain(hObject);
            while (hObject != NULL && hObject != p_stActor->hStartObject);
            /* vague 10 : condition inversée corrigée (greffe sur Wood_19) : bf eq après cmplwi r5, 0
             * EN: wave 10: inverted condition fixed (graft on Wood_19): bf eq after cmplwi r5, 0 */
            p_stActor->lState = (hObject != NULL) ? LNK_C_lStateCrunchEnd : LNK_C_lStateLaunched;
            fn_StateConstructor(p_stActor);
            break;
        }
        case 2:
            p_stActor->lState = LNK_C_lStateCrunchEnd;
            fn_StateConstructor(p_stActor);
            break;
        default:
            break;
        }
        fn_DisplayLink(p_stActor, 0);
        break;
    case LNK_C_lStateCrunchStart:
    case LNK_C_lStateCrunchEnd:
        if (lOldState == LNK_C_lStateCrunchStart)
            LNK_fn_vPlaceCutPoint(&p_stActor->a_stCutPoints[0], &p_stActor->hStartObject, LNK_C_xStartHeight);
        else
            LNK_fn_vPlaceCutPoint(&p_stActor->a_stCutPoints[0], &p_stActor->hEndObject, LNK_C_xEndHeight);
        if (fn_CrunchLink(p_stActor) != 0) {
            p_stActor->ucNbCutPoints = 0;
            p_stActor->lState = LNK_C_lStateKilled;
            fn_StateConstructor(p_stActor);
        } else {
            fn_DisplayLink(p_stActor, lOldState == LNK_C_lStateCrunchStart ? 2 : 3);
        }
        break;
    default:
        break;
    }

    p_stActor->ulFrameDuration = p_stActor->ulCurrentTime - p_stActor->ulTime14a0;
    p_stActor->ulTime14a0 = p_stActor->ulCurrentTime;
    switch (p_stActor->lState) {
    case LNK_C_lStateKilled:
        if (lOldState == LNK_C_lStateCrunchStart)
            ulResult = LNK_C_ulBehaviourCrunchedStart;
        else if (lOldState == LNK_C_lStateCrunchEnd)
            ulResult = LNK_C_ulBehaviourCrunchedEnd;
        else
            ulResult = LNK_C_ulBehaviourIdle;
        break;
    case LNK_C_lStateIdle:
        ulResult = LNK_C_ulBehaviourLaunching;
        break;
    default:
        if (p_stActor->lFlagStraight != 0 && !(p_stActor->xStraightValue < LNK_C_xStraightMax)) {
            p_stActor->xStraightValue = 0.0f;
            ulResult = LNK_C_ulBehaviourStraightBroken;
        } else {
            ulResult = LNK_C_ulBehaviourActive;
        }
        break;
    }
    LNK_fn_vReturnInteger(p_stParam, (ubiS32)ulResult);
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
void *LNK_g_a_lInitParams[3];   /* données+0x183130 */
LNK_tdstLinkActor LNK_g_a_stLinkActors[LNK_C_ucNbLinkActors];   /* données+0x178b70 */
ubiS32 LNK_g_lAgo;   /* données+0x171e04 */
MTH3D_tdstVector LNK_g_stDefaultCutPoint;   /* données+0x18313c */
ubiU16 LNK_g_uwNetEventCount;   /* données+0x171e0a */
MTH_tdxReal LNK_g_xAgo;   /* données+0x171e00 */
#endif /* R3_NATIVE */
