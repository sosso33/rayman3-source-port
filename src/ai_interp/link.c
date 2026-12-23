/*
 * link.c — liens entre deux persos (« Link », module LNK) appelés par l'IA : affichage, collision du lien droit,
 * suppression des boucles, changements d'état (LNK_tdstLinkActor : src/lnk/lnk.h).
 * Globales : src/ai_interp/globals.tsv.
 *
 * EN: link.c — links between two characters ("Link", LNK module) called by the AI: display, collision of the
 * straight link, removal of loops, state changes (LNK_tdstLinkActor: src/lnk/lnk.h).
 * Globals: src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"
#include "../lnk/lnk.h"
#include "../platform/r3_port.h"

/* Point de coupure vu comme trois vecteurs (+0 position, +0x0c vitesse, +0x18 direction ; noms supposés)
 * EN: Cut point seen as three vectors (+0 position, +0x0c speed, +0x18 direction; assumed names) */
typedef struct LNK_tdstCutPointView {
    MTH3D_tdstVector stPosition;           /* +0x00 */
    MTH3D_tdstVector stSpeed;              /* +0x0c */
    MTH3D_tdstVector stDirection;          /* +0x18 */
} LNK_tdstCutPointView;
#define LNK_M_p_stCut(p_stActor, i) ((LNK_tdstCutPointView *)&(p_stActor)->a_stCutPoints[i])

/* Résultat de fn_stSegmentDistance | EN: Result of fn_stSegmentDistance */
typedef struct LNK_tdstSegmentDistance {
    MTH_tdxReal xDistance;                 /* +0x00 */
    MTH3D_tdstVector stPoint;              /* +0x04 point le plus proche (supposé)
                                            * EN: +0x04 nearest point (assumed) */
} LNK_tdstSegmentDistance;

/* Modes d'affichage (LinkDisplayMode) | EN: Display modes (LinkDisplayMode) */
#define LNK_C_eDisplayFirstSegment 0
#define LNK_C_eDisplayAllFirst 1
#define LNK_C_eDisplayAllLast 3

/* États (lState) | EN: States (lState) */
#define LNK_C_lStateInit 0
#define LNK_C_lStateLaunch 1
#define LNK_C_lStateWait 2
#define LNK_C_lStateReverse 3
#define LNK_C_lStateKill 4

#define LNK_C_ulParticleType 45
#define LNK_C_xParticleSize 4.0f
#define LNK_C_ulNetEventKill 106
#define LNK_C_xSpeedBlend 0.5f
#define LNK_C_xSpeedToDirection 0.3f

extern void *LNK_g_a_lInitParams[];
extern MTH3D_tdstVector LNK_g_stDefaultCutPoint;
extern MTH3D_tdstVector LNK_g_stLoopDirA;
extern MTH3D_tdstVector LNK_g_stLoopDirB;
/* Lancer de rayon (voir perso.c) | EN: Ray cast (see perso.c) */
extern MTH3D_tdstVector AI_g_stCollideRayOrigin;
extern MTH3D_tdstVector AI_g_stCollideRayDirection;
extern ubiU32 AI_g_ulCollideRayFlags;
extern ubiU32 AI_g_ulCollideRayTime;
extern HIE_tdstSuperObject *AI_g_ulCollideRayResultB;
extern MTH3D_tdstVector AI_g_stCollideRayNormal;

void fn_DisplayLinkSegment(LNK_tdstLinkActor *p_stActor, ubiU16 uwFrom, ubiU16 uwTo);
void fn_vComputeCollideResult(HIE_tdstSuperObject *hSO);
void AGO_vAddParticle(ubiU32 ulType, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, void *p_vData,
                      MTH_tdxReal xSize);
void fn_NetSendEvent(LNK_tdstLinkActor *p_stActor, ubiU32 eEvent, ubiU8 ucParam, MTH3D_tdstVector *p_stPos,
                     MTH_tdxReal xValue);
LNK_tdstSegmentDistance *fn_stSegmentDistance(LNK_tdstLinkActor *p_stActor, ubiU16 uwSegA, ubiU16 uwSegB);
void fn_DeleteCutPoint(LNK_tdstLinkActor *p_stActor, ubiU8 ucFrom, ubiU8 ucTo);

static void fn_vCopyVector(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

static void fn_vAddLinkParticle(LNK_tdstLinkActor *p_stActor, MTH3D_tdstVector *p_stPos)
{
    AGO_vAddParticle(LNK_C_ulParticleType, p_stPos, p_stPos, LNK_g_a_lInitParams[p_stActor->ucFlag1d],
                     LNK_C_xParticleSize);
}

/* 0x8f400 — affiche le lien : premier segment seulement (mode 0) ou tous les segments (modes 1 à 3)
 * EN: displays the link: first segment only (mode 0) or all segments (modes 1 to 3) */
void fn_DisplayLink(LNK_tdstLinkActor *p_stActor, ubiU32 eMode)
{
    ubiS32 lLast = p_stActor->ucNbCutPoints - 1;
    ubiU16 i;

    if ((ubiS32)eMode == LNK_C_eDisplayFirstSegment) {
        fn_DisplayLinkSegment(p_stActor, 0, 2);
    } else if ((ubiS32)eMode >= LNK_C_eDisplayAllFirst && (ubiS32)eMode <= LNK_C_eDisplayAllLast) {
        for (i = 0; i < lLast; i++)
            fn_DisplayLinkSegment(p_stActor, (ubiU8)i, (ubiU8)(i + 1));
    }
}

/* 0x92130 — entrée dans l'état courant du lien | EN: entry into the current state of the link */
void fn_StateConstructor(LNK_tdstLinkActor *p_stActor)
{
    ubiU8 i, ucHalf;

    switch (p_stActor->lState) {
    case LNK_C_lStateInit:
        p_stActor->ulTime14a0 = GAM_g_stEngineStructure.ulCurrentTimerCount;
        p_stActor->ulTime149c = GAM_g_stEngineStructure.ulCurrentTimerCount;
        fn_vCopyVector(&LNK_M_p_stCut(p_stActor, 2)->stPosition, &LNK_M_p_stCut(p_stActor, 0)->stPosition);
        break;
    case LNK_C_lStateLaunch:
        fn_vCopyVector(&LNK_M_p_stCut(p_stActor, 1)->stPosition, &LNK_M_p_stCut(p_stActor, 2)->stPosition);
        fn_vAddLinkParticle(p_stActor, &LNK_M_p_stCut(p_stActor, 1)->stPosition);
        break;
    case LNK_C_lStateWait:
        p_stActor->ulTime149c = GAM_g_stEngineStructure.ulCurrentTimerCount;
        break;
    case LNK_C_lStateReverse:
        /* les points de coupure sont pris dans l'ordre inverse | EN: the cut points are taken in reverse order */
        p_stActor->ulTime149c = GAM_g_stEngineStructure.ulCurrentTimerCount;
        ucHalf = p_stActor->ucNbCutPoints >> 1;
        for (i = 0; i < ucHalf; i++) {
            ubiU32 *p_ulA = (ubiU32 *)&LNK_M_p_stCut(p_stActor, i)->stPosition;
            ubiU32 *p_ulB = (ubiU32 *)&LNK_M_p_stCut(p_stActor, p_stActor->ucNbCutPoints - 1 - i)->stPosition;
            int k;
            for (k = 0; k < 3; k++) {
                ubiU32 ulA = p_ulA[k], ulB = p_ulB[k];
                p_ulA[k] = ulB;
                p_ulB[k] = ulA;
            }
        }
        break;
    case LNK_C_lStateKill:
        fn_NetSendEvent(p_stActor, LNK_C_ulNetEventKill, 0, &LNK_g_stDefaultCutPoint, 0.0f);
        p_stActor->ucIndex = 0xff;
        p_stActor->hPartner = NULL;
        p_stActor->hPerso = NULL;
        break;
    default:
        break;
    }
}

/* 0x91eb0 — rayon du premier point de coupure vers le second : en cas d'obstacle, particule et passage à l'état
 * « retour »
 * EN: ray from the first cut point to the second: in case of obstacle, particle and switch to the "return"
 * state */
void fn_CheckStraightCollision(LNK_tdstLinkActor *p_stActor)
{
    LNK_tdstCutPointView *p_stCut0 = LNK_M_p_stCut(p_stActor, 0), *p_stCut1 = LNK_M_p_stCut(p_stActor, 1);
    MTH_tdxReal xDY = p_stCut1->stPosition.xY - p_stCut0->stPosition.xY;
    MTH_tdxReal xDZ = p_stCut1->stPosition.xZ - p_stCut0->stPosition.xZ;
    MTH_tdxReal xDX = p_stCut1->stPosition.xX - p_stCut0->stPosition.xX;
    MTH3D_tdstVector *p_stNormal = &AI_g_stCollideRayNormal;

    fn_vCopyVector(&AI_g_stCollideRayOrigin, &p_stCut0->stPosition);
    AI_g_stCollideRayDirection.xX = xDX;
    AI_g_stCollideRayDirection.xY = xDY;
    AI_g_stCollideRayDirection.xZ = xDZ;
    AI_g_ulCollideRayFlags = 0;
    AI_g_ulCollideRayTime = GAM_g_stEngineStructure.ulCurrentTimerCount;
    AI_g_ulCollideRayResultB = NULL;
    fn_vComputeCollideResult(p_stActor->hPerso);
    if ((R3_FloatBits(p_stNormal->xX) & 0x7fffffffu) == 0 && (R3_FloatBits(p_stNormal->xY) & 0x7fffffffu) == 0
        && (R3_FloatBits(p_stNormal->xZ) & 0x7fffffffu) == 0)
        return;
    fn_vAddLinkParticle(p_stActor, p_stNormal);
    p_stActor->lState = LNK_C_lStateReverse;
    fn_StateConstructor(p_stActor);
}

/* 0x90520 — cherche deux segments non voisins assez proches (boucle du lien) ; s'il y en a, la boucle est
 * supprimée (points de coupure retirés, vitesses moyennées) ; rend 1 dans ce cas
 * EN: looks for two non-adjacent segments close enough (loop of the link); if there are any, the loop is removed
 * (cut points removed, speeds averaged); returns 1 in that case */
ubiS32 fn_DeleteLoops(LNK_tdstLinkActor *p_stActor)
{
    ubiS32 bFound = 0;
    LNK_tdstSegmentDistance *p_stDistance = NULL;
    ubiS32 lNbSegments;
    ubiS16 wA = -1;
    ubiU16 uwB = 0;

    if (!(p_stActor->ucNbCutPoints > 3))
        return 0;
    lNbSegments = p_stActor->ucNbCutPoints - 2;
    while (bFound == 0 && wA < lNbSegments) {
        wA++;
        for (uwB = 0; uwB < lNbSegments; uwB++) {
            if (wA == uwB || wA == uwB - 1 || wA == uwB + 1)
                continue;
            p_stDistance = fn_stSegmentDistance(p_stActor, (ubiU16)wA, uwB);
            if (p_stDistance->xDistance < 0.0f || !(p_stDistance->xDistance < p_stActor->xValue2c))
                continue;
            bFound = 1;
            break;
        }
    }
    if (bFound == 0)
        return 0;
    if (uwB < wA) {
        ubiU16 uwTmp = (ubiU16)wA;
        wA = (ubiS16)uwB;
        uwB = uwTmp;
    }
    {
        LNK_tdstCutPointView *p_stA = LNK_M_p_stCut(p_stActor, wA), *p_stA1 = LNK_M_p_stCut(p_stActor, wA + 1);
        LNK_tdstCutPointView *p_stB = LNK_M_p_stCut(p_stActor, uwB), *p_stB1 = LNK_M_p_stCut(p_stActor, uwB + 1);
        MTH_tdxReal xX, xY, xZ;

        xY = p_stA1->stPosition.xY - p_stA->stPosition.xY;
        xZ = p_stA1->stPosition.xZ - p_stA->stPosition.xZ;
        xX = p_stA1->stPosition.xX - p_stA->stPosition.xX;
        LNK_g_stLoopDirA.xY = xY;
        LNK_g_stLoopDirA.xZ = xZ;
        LNK_g_stLoopDirA.xX = xX;
        xY = p_stB->stPosition.xY - p_stB1->stPosition.xY;
        xZ = p_stB->stPosition.xZ - p_stB1->stPosition.xZ;
        xX = p_stB->stPosition.xX - p_stB1->stPosition.xX;
        LNK_g_stLoopDirB.xY = xY;
        LNK_g_stLoopDirB.xZ = xZ;
        LNK_g_stLoopDirB.xX = xX;
        fn_vCopyVector(&p_stA1->stPosition, &p_stDistance->stPoint);
        xX = LNK_C_xSpeedBlend * (p_stA1->stDirection.xX + p_stB->stDirection.xX);
        xY = LNK_C_xSpeedBlend * (p_stA1->stDirection.xY + p_stB->stDirection.xY);
        xZ = LNK_C_xSpeedBlend * (p_stA1->stDirection.xZ + p_stB->stDirection.xZ);
        p_stA1->stDirection.xX = xX;
        p_stA1->stDirection.xY = xY;
        p_stA1->stDirection.xZ = xZ;
        p_stA1->stSpeed.xX = LNK_C_xSpeedToDirection * xX;
        p_stA1->stSpeed.xY = LNK_C_xSpeedToDirection * xY;
        p_stA1->stSpeed.xZ = LNK_C_xSpeedToDirection * xZ;
    }
    fn_DeleteCutPoint(p_stActor, (ubiU8)(wA + 2), (ubiU8)uwB);
    fn_vAddLinkParticle(p_stActor, &p_stDistance->stPoint);
    return bFound;
}

/* ---- Événements réseau ---- | EN: ---- Network events ---- */

/* File des événements (LNK_tdstNetEvent, types LNK_C_eNetEvent…) : src/lnk/lnk.h
 * EN: Event queue (LNK_tdstNetEvent, types LNK_C_eNetEvent…): src/lnk/lnk.h */

extern LNK_tdstNetEvent LNK_g_a_stNetEvents[LNK_C_uwNbNetEvents];
extern ubiU16 LNK_g_uwNetEventIndex;
extern ubiS32 LNK_g_bNetEventSent;
extern ubiS32 LNK_g_bNetEventAllowed;

/* Nouvel événement à la position courante de la file ; rend-le (la position n'avance pas)
 * EN: New event at the current position of the queue; returns it (the position does not advance) */
static LNK_tdstNetEvent *fn_p_stNewNetEvent(LNK_tdstLinkActor *p_stActor, ubiS32 eType, ubiU8 ucParam)
{
    LNK_tdstNetEvent *p_stEvent = &LNK_g_a_stNetEvents[LNK_g_uwNetEventIndex];

    p_stEvent->ucActorIndex = p_stActor->ucIndex;
    p_stEvent->eType = eType;
    p_stEvent->ulTime = (ubiU32)p_stActor->lValue1498;
    p_stEvent->ucParam = ucParam;
    return p_stEvent;
}

static void fn_vNextNetEvent(void)
{
    LNK_g_uwNetEventIndex = (ubiU16)((LNK_g_uwNetEventIndex + 1) % LNK_C_uwNbNetEvents);
}

/* 0x8f6b0 — met un événement dans la file réseau (si le lien n'a pas de partenaire local) ; l'événement « lien
 * complet » envoie aussi tous les points de coupure intermédiaires (position, direction, vitesse)
 * EN: puts an event into the network queue (if the link has no local partner); the "complete link" event also
 * sends all the intermediate cut points (position, direction, speed) */
void fn_NetSendEvent(LNK_tdstLinkActor *p_stActor, ubiU32 eEvent, ubiU8 ucParam, MTH3D_tdstVector *p_stPos,
                     MTH_tdxReal xValue)
{
    ubiS32 eType = (ubiS32)eEvent;
    LNK_tdstNetEvent *p_stEvent;
    ubiU8 k;

    if (p_stActor->bHasPartner != 0)
        return;
    if (LNK_g_bNetEventSent == 0 && LNK_g_bNetEventAllowed == 0 && eType != LNK_C_eNetEventKill
        && eType != LNK_C_eNetEventInsertCutPoint && eType != LNK_C_eNetEventDeleteCutPoint)
        return;
    LNK_g_bNetEventSent = 1;
    if (eType != LNK_C_eNetEventFullLink) {
        p_stEvent = fn_p_stNewNetEvent(p_stActor, eType, ucParam);
        if (eType == LNK_C_eNetEventValue) {
            p_stEvent->uData.xValue = xValue;
        } else {
            R3_CopyWord(&p_stEvent->uData.stVector.xX, &p_stPos->xX);
            R3_CopyWord(&p_stEvent->uData.stVector.xY, &p_stPos->xY);
            R3_CopyWord(&p_stEvent->uData.stVector.xZ, &p_stPos->xZ);
        }
        fn_vNextNetEvent();
        LNK_g_a_stNetEvents[LNK_g_uwNetEventIndex].ulTime = LNK_C_ulNetEventEndMark;
        return;
    }

    p_stEvent = fn_p_stNewNetEvent(p_stActor, LNK_C_eNetEventFullLink, p_stActor->ucNbCutPoints);
    R3_CopyWord(&p_stEvent->uData.xValue, &p_stActor->xStraightValue);
    fn_vNextNetEvent();
    for (k = 1; (ubiS32)k < p_stActor->ucNbCutPoints - 1; k++) {
        LNK_tdstCutPointView *p_stCut = LNK_M_p_stCut(p_stActor, k);

        p_stEvent = fn_p_stNewNetEvent(p_stActor, LNK_C_eNetEventCutPosition, k);
        fn_vCopyVector(&p_stEvent->uData.stVector, &p_stCut->stPosition);
        fn_vNextNetEvent();
        p_stEvent = fn_p_stNewNetEvent(p_stActor, LNK_C_eNetEventCutDirection, k);
        fn_vCopyVector(&p_stEvent->uData.stVector, &p_stCut->stDirection);
        fn_vNextNetEvent();
        p_stEvent = fn_p_stNewNetEvent(p_stActor, LNK_C_eNetEventCutSpeed, k);
        fn_vCopyVector(&p_stEvent->uData.stVector, &p_stCut->stSpeed);
        fn_vNextNetEvent();
    }
    LNK_g_a_stNetEvents[LNK_g_uwNetEventIndex].ulTime = LNK_C_ulNetEventEndMark;
}

extern ubiU16 LNK_g_uwNetEventCount;
void fn_MoveCutPoint(LNK_tdstLinkActor *p_stActor, ubiU16 uwIndex);

#define LNK_C_uwNoUnreadEvent LNK_C_uwNbNetEvents  /* aucun événement d'un autre acteur laissé en file
                                                    * EN: no event of another actor left in the queue */

/* Copie mot à mot du vecteur d'un événement (lwz/stw dans l'original)
 * EN: Word-by-word copy of an event's vector (lwz/stw in the original) */
static void fn_vCopyEventVector(MTH3D_tdstVector *p_stDst, LNK_tdstNetEvent *p_stEvent)
{
    R3_CopyWord(&p_stDst->xX, &p_stEvent->uData.stVector.xX);
    R3_CopyWord(&p_stDst->xY, &p_stEvent->uData.stVector.xY);
    R3_CopyWord(&p_stDst->xZ, &p_stEvent->uData.stVector.xZ);
}

/* Applique à l'acteur un événement qui lui est destiné | EN: Applies to the actor an event intended for it */
static void fn_vApplyNetEvent(LNK_tdstLinkActor *p_stActor, LNK_tdstNetEvent *p_stEvent)
{
    ubiU8 ucIndex;
    ubiS32 i;

    switch (p_stEvent->eType) {
    case LNK_C_eNetEventInsertCutPoint: {
        LNK_tdstNetEvent *p_stCurrent;
        ubiU32 ulX, ulY, ulZ;

        ucIndex = p_stEvent->ucParam;
        if (p_stActor->ucNbCutPoints != 0) {
            for (i = p_stActor->ucNbCutPoints - 1; i >= ucIndex; i--)
                R3_MemMove(&p_stActor->a_stCutPoints[i + 1], &p_stActor->a_stCutPoints[i], sizeof(LNK_tdstCutPoint));
        }
        /* l'événement est relu à la position courante de la file (le même)
         * EN: the event is re-read at the current position of the queue (the same one) */
        p_stCurrent = &LNK_g_a_stNetEvents[LNK_g_uwNetEventCount];
        R3_CopyWord(&ulX, &p_stCurrent->uData.stVector.xX);
        R3_CopyWord(&p_stActor->a_stCutPoints[ucIndex].stPosition.xX, &ulX);
        R3_CopyWord(&ulY, &p_stCurrent->uData.stVector.xY);
        R3_CopyWord(&p_stActor->a_stCutPoints[ucIndex].stPosition.xY, &ulY);
        R3_CopyWord(&ulZ, &p_stCurrent->uData.stVector.xZ);
        R3_CopyWord(&p_stActor->a_stCutPoints[ucIndex].stPosition.xZ, &ulZ);
        R3_CopyWord(&p_stActor->a_stCutPoints[ucIndex].stOtherPosition.xX, &ulX);
        R3_CopyWord(&p_stActor->a_stCutPoints[ucIndex].stOtherPosition.xY, &ulY);
        R3_CopyWord(&p_stActor->a_stCutPoints[ucIndex].stOtherPosition.xZ, &ulZ);
        p_stActor->ucNbCutPoints++;
        break;
    }
    case LNK_C_eNetEventCutDirection:
        fn_vCopyEventVector(&p_stActor->a_stCutPoints[p_stEvent->ucParam].stDirection, p_stEvent);
        break;
    case LNK_C_eNetEventFullLink:
        p_stActor->ucNbCutPoints = p_stEvent->ucParam;
        p_stActor->xStraightValue = LNK_g_a_stNetEvents[LNK_g_uwNetEventCount].uData.xValue;
        break;
    case LNK_C_eNetEventCutSpeed:
        fn_vCopyEventVector(&p_stActor->a_stCutPoints[p_stEvent->ucParam].stSpeed, p_stEvent);
        break;
    case LNK_C_eNetEventDeleteCutPoint: {
        ubiU8 ucNbCutPoints;

        i = p_stEvent->ucParam;
        ucNbCutPoints = (ubiU8)(p_stActor->ucNbCutPoints - 1);
        p_stActor->ucNbCutPoints = ucNbCutPoints;
        for (; i < ucNbCutPoints; i++)
            R3_MemMove(&p_stActor->a_stCutPoints[i], &p_stActor->a_stCutPoints[i + 1], sizeof(LNK_tdstCutPoint));
        break;
    }
    case LNK_C_eNetEventCutPosition:
        fn_vCopyEventVector(&p_stActor->a_stCutPoints[p_stEvent->ucParam].stPosition, p_stEvent);
        break;
    case LNK_C_eNetEventValue:
        p_stActor->xStraightValue = p_stEvent->uData.xValue;
        break;
    case LNK_C_eNetEventKill:
        p_stActor->lState = LNK_C_lStateKill;
        fn_StateConstructor(p_stActor);
        break;
    }
}

/* 0x8f9e0 — une trame de réception : avance la trame de réception, déplace les points de coupure (et renvoie le
 * lien complet si l'envoi est autorisé) ; puis, sauf si ucFlag1484 est posé, traite dans l'ordre les événements de
 * la file dont la trame est atteinte : ceux de l'acteur sont appliqués et marqués lus ; la position de lecture
 * revient ensuite au premier événement non lu d'un autre acteur, s'il y en a un
 * EN: one reception frame: advances the reception frame, moves the cut points (and sends the complete link again
 * if sending is allowed); then, unless ucFlag1484 is set, processes in order the queue's events whose frame
 * is reached: the actor's are applied and marked as read; the read position then returns to the first unread
 * event of another actor, if there is one */
void fn_NetReceiveEvents(LNK_tdstLinkActor *p_stActor)
{
    ubiU16 uwFirstUnread = LNK_C_uwNoUnreadEvent;
    ubiU16 uwNbMoved;
    ubiU16 uwIndex;

    p_stActor->lReceiveFrame++;
    uwNbMoved = (ubiU16)(p_stActor->ucNbCutPoints - 2);
    if (uwNbMoved != 0) {
        ubiU16 i;

        for (i = 0; i < uwNbMoved; i++)
            fn_MoveCutPoint(p_stActor, i);
        if (LNK_g_bNetEventAllowed != 0)
            fn_NetSendEvent(p_stActor, LNK_C_eNetEventFullLink, 0, &LNK_g_stDefaultCutPoint, 0.0f);
    }
    if (p_stActor->ucFlag1484 != 0)
        return;
    p_stActor->lValue14ac = (ubiS32)p_stActor->ulCurrentTime;
    for (;;) {
        LNK_tdstNetEvent *p_stEvent;

        uwIndex = LNK_g_uwNetEventCount;
        p_stEvent = &LNK_g_a_stNetEvents[uwIndex];
        if (p_stActor->lReceiveFrame < (ubiS32)p_stEvent->ulTime)
            break;
        if (p_stEvent->ucActorIndex == p_stActor->ucIndex) {
            fn_vApplyNetEvent(p_stActor, p_stEvent);
            uwIndex = LNK_g_uwNetEventCount;
            LNK_g_a_stNetEvents[uwIndex].ucActorIndex = LNK_C_ucNetEventRead;
        } else if (uwFirstUnread == LNK_C_uwNoUnreadEvent && (ubiS8)p_stEvent->ucActorIndex >= 0) {
            uwFirstUnread = uwIndex;
        }
        LNK_g_uwNetEventCount = (ubiU16)((uwIndex + 1) % LNK_C_uwNbNetEvents);
    }
    if (uwFirstUnread != LNK_C_uwNoUnreadEvent)
        LNK_g_uwNetEventCount = uwFirstUnread;
}

/* 0x92030 — longueur du lien entre les points de coupure ucFrom et ucTo (somme des segments)
 * EN: length of the link between cut points ucFrom and ucTo (sum of the segments) */
MTH_tdxReal fn_xLinkLength(LNK_tdstLinkActor *p_stActor, ubiU8 ucFrom, ubiU8 ucTo)
{
    MTH_tdxReal xLength = 0.0f;
    MTH3D_tdstVector *p_stA, *p_stB;
    MTH_tdxReal xX, xY, xZ;
    ubiU8 i;

    for (i = ucFrom; i < ucTo; i++) {
        p_stA = &LNK_M_p_stCut(p_stActor, i)->stPosition;
        p_stB = &LNK_M_p_stCut(p_stActor, i + 1)->stPosition;
        xX = p_stB->xX - p_stA->xX;
        xY = p_stB->xY - p_stA->xY;
        xZ = p_stB->xZ - p_stA->xZ;
        xLength += (MTH_tdxReal)sqrt(xZ * xZ + (xX * xX + xY * xY));
    }
    return xLength;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
MTH3D_tdstVector AI_g_stCollideRayDirection;   /* données+0x16ba90 */
MTH3D_tdstVector AI_g_stCollideRayOrigin;   /* données+0x16ba9c */
ubiU32 AI_g_ulCollideRayFlags = 0xffffffffu;   /* données+0xcaa8 */
HIE_tdstSuperObject *AI_g_ulCollideRayResultB;   /* données+0x16ba74 */
ubiU32 AI_g_ulCollideRayTime;   /* données+0x16ba6c */
LNK_tdstNetEvent LNK_g_a_stNetEvents[LNK_C_uwNbNetEvents];   /* données+0x171e10 */
ubiS32 LNK_g_bNetEventAllowed;   /* données+0x171df8 */
ubiS32 LNK_g_bNetEventSent;   /* données+0x171dfc */
MTH3D_tdstVector LNK_g_stLoopDirA;   /* données+0x171dd8 */
MTH3D_tdstVector LNK_g_stLoopDirB;   /* données+0x171dcc */
ubiU16 LNK_g_uwNetEventIndex;   /* données+0x171e08 */
#endif /* R3_NATIVE */
