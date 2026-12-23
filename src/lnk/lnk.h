/*
 * lnk.h — module LNK : liens entre deux personnages (« Link ») pilotés par l'IA : jusqu'à 8 acteurs liés,
 * chacun avec ses points de coupure, ses vitesses et ses réglages d'envoi.
 * Disposition de LNK_tdstLinkActor (LinkActorType, 5304 octets) d'après les accès du code ; noms supposés.
 *
 * EN: lnk.h — LNK module: links between two characters ("Link") driven by the AI: up to 8 linked actors,
 * each with its cut points, speeds and sending settings.
 * Layout of LNK_tdstLinkActor (LinkActorType, 5304 bytes) from the code's accesses; assumed names.
 */
#ifndef R3_LNK_H
#define R3_LNK_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../mat/mat.h"
#include "../ai/ai.h"
#include "../gam/gam_object.h"
#include "../gam/gam_engine_struct.h"

#define LNK_C_ucNbLinkActors 8
#define LNK_C_ucNbCutPoints 50

/* Point de coupure (52 octets) | EN: Cut point (52 bytes) */
typedef struct LNK_tdstCutPoint {
    MTH3D_tdstVector stPosition;                     /* +0x00 */
    MTH3D_tdstVector stSpeed;                        /* +0x0c vitesse (supposé ; événement 102)
                                                      * EN: +0x0c speed (assumed; event 102) */
    MTH3D_tdstVector stDirection;                    /* +0x18 direction (supposé ; événement 101)
                                                      * EN: +0x18 direction (assumed; event 101) */
    MTH3D_tdstVector stOtherPosition;                /* +0x24 (supposé) | EN: +0x24 (assumed) */
    ubiU8 aPad30[4];
} LNK_tdstCutPoint;
_Static_assert(sizeof(LNK_tdstCutPoint) == 52, "LNK_tdstCutPoint");

typedef struct LNK_tdstLinkActor {
    ubiU8 ucIndex;                                   /* +0x00 rang (ou celui du partenaire)
                                                      * EN: +0x00 rank (or that of the partner) */
    ubiU8 aPad01[3];
    HIE_tdstSuperObject *hPerso;                     /* +0x04 NULL : emplacement libre | EN: +0x04 NULL: free slot */
    HIE_tdstSuperObject *hPartner;                   /* +0x08 */
    HIE_tdstSuperObject *hStartObject;               /* +0x0c (supposé) | EN: +0x0c (assumed) */
    HIE_tdstSuperObject *hEndObject;                 /* +0x10 (supposé) | EN: +0x10 (assumed) */
    ubiS32 bHasPartner;                              /* +0x14 */
    ubiS32 lState;                                   /* +0x18 */
    ubiU8 ucNbCutPoints;                             /* +0x1c */
    ubiU8 ucFlag1d;                                  /* +0x1d */
    ubiU8 aPad1e[2];
    MTH_tdxReal xLaunchSpeed;                        /* +0x20 */
    ubiS32 lFlagStraight;                            /* +0x24 */
    MTH_tdxReal xStraightValue;                      /* +0x28 (supposé) | EN: +0x28 (assumed) */
    MTH_tdxReal xValue2c;                            /* +0x2c */
    MTH_tdxReal xGaugeSpeed;                         /* +0x30 */
    LNK_tdstCutPoint a_stCutPoints[100]; /* +0x34 … +0x1484 (fn_InsertCutPoint : jusqu'à 100 points)
                                          * EN: +0x34 … +0x1484 (fn_InsertCutPoint: up to 100 points) */
    ubiU8 ucFlag1484;                                /* +0x1484 */
    ubiU8 aPad1485[3];
    ubiS32 lSendDataRate;                            /* +0x1488 délai entre deux envois (ms, supposé)
                                                      * EN: +0x1488 delay between two sends (ms, assumed) */
    ubiS32 lSendStatusPeriod;                        /* +0x148c */
    ubiU16 uwCounter1490;                            /* +0x1490 */
    ubiU8 aPad1492[2];
    ubiS32 lReceiveFrame;                            /* +0x1494 trame de réception : fn_NetReceiveEvents traite
                                                      * les événements de temps <= (supposé)
                                                      * EN: +0x1494 receive frame: fn_NetReceiveEvents processes
                                                      * events with time <= (assumed) */
    ubiS32 lValue1498;                               /* +0x1498 compteur de trames (supposé)
                                                      * EN: +0x1498 frame counter (assumed) */
    ubiU32 ulTime149c;                               /* +0x149c */
    ubiU32 ulTime14a0;                               /* +0x14a0 heure de la trame précédente
                                                      * EN: +0x14a0 time of the previous frame */
    ubiU32 ulCurrentTime;                            /* +0x14a4 heure du moteur au dernier LNK_fn_p_DoBehaviour
                                                      * EN: +0x14a4 engine time at the last LNK_fn_p_DoBehaviour */
    ubiU32 ulFrameDuration;                          /* +0x14a8 durée de la dernière trame (ms) ; 0 : vitesse 1
                                                      * dans LNK_fn_p_FollowLinkDirection
                                                      * EN: +0x14a8 duration of the last frame (ms); 0: speed 1
                                                      * in LNK_fn_p_FollowLinkDirection */
    ubiS32 lValue14ac;                               /* +0x14ac heure du dernier envoi de données (supposé)
                                                      * EN: +0x14ac time of the last data send (assumed) */
    ubiU32 ulLastStatusTime;                         /* +0x14b0 heure du dernier envoi d'état (supposé)
                                                      * EN: +0x14b0 time of the last state send (assumed) */
    ubiS32 lValue14b4;                               /* +0x14b4 envoi de données de cette trame (supposé)
                                                      * EN: +0x14b4 data send of this frame (assumed) */
} LNK_tdstLinkActor;
R3_CHECK_OFFSET(LNK_tdstLinkActor, a_stCutPoints, 0x34);
R3_CHECK_OFFSET(LNK_tdstLinkActor, lSendDataRate, 0x1488);
R3_CHECK_OFFSET(LNK_tdstLinkActor, lValue14b4, 0x14b4);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(LNK_tdstLinkActor) == 5304, "LNK_tdstLinkActor");
#endif

/* ---- Événements réseau (file circulaire LNK_g_a_stNetEvents, écrite par fn_NetSendEvent, lue par
 * fn_NetReceiveEvents ; un événement lu prend l'index d'acteur 0xff) ----
 * EN: ---- Network events (circular queue LNK_g_a_stNetEvents, written by fn_NetSendEvent, read by
 * fn_NetReceiveEvents; a read event takes actor index 0xff) ---- */

#define LNK_C_uwNbNetEvents 1000
#define LNK_C_ulNetEventEndMark 30000000u    /* temps d'un emplacement libre (marque de fin de file)
                                              * EN: time of a free slot (end-of-queue mark) */
#define LNK_C_ucNetEventRead 0xff            /* ucActorIndex d'un événement déjà traité
                                              * EN: ucActorIndex of an already processed event */

/* Types d'événements (LinkNetEventType) | EN: Event types (LinkNetEventType) */
#define LNK_C_eNetEventInsertCutPoint 100    /* insère un point de coupure en ucParam (position)
                                              * EN: inserts a cut point at ucParam (position) */
#define LNK_C_eNetEventCutDirection 101
#define LNK_C_eNetEventCutSpeed 102
#define LNK_C_eNetEventDeleteCutPoint 103    /* retire le point de coupure ucParam | EN: removes cut point ucParam */
#define LNK_C_eNetEventCutPosition 104
#define LNK_C_eNetEventValue 105             /* xStraightValue */
#define LNK_C_eNetEventKill 106
#define LNK_C_eNetEventFullLink 107          /* nombre de points (ucParam) et xStraightValue
                                              * EN: number of points (ucParam) and xStraightValue */

/* Événement réseau (28 octets) | EN: Network event (28 bytes) */
typedef struct LNK_tdstNetEvent {
    ubiU8 ucActorIndex;                    /* +0x00 */
    ubiU8 aPad01[3];
    ubiS32 eType;                          /* +0x04 */
    ubiU32 ulTime;                         /* +0x08 trame d'envoi (lValue1498 de l'émetteur)
                                            * EN: +0x08 send frame (lValue1498 of the sender) */
    ubiU8 ucParam;                         /* +0x0c */
    ubiU8 aPad0d[3];
    union {
        MTH_tdxReal xValue;
        MTH3D_tdstVector stVector;
    } uData;                               /* +0x10 */
} LNK_tdstNetEvent;
_Static_assert(sizeof(LNK_tdstNetEvent) == 28, "LNK_tdstNetEvent");

/* ---- Fonctions d'autres modules pas encore recompilées ----
 * EN: ---- Functions of other modules not yet rewritten ---- */
ubiU8 fn_ucGetProcedureUltraOperator(ubiS32 eProcedureId);
ubiU8 fn_ucGetFunctionUltraOperator(ubiS32 eFuncId);
void fn_vGetUltraOperatorPerso(ubiU8 ucOperator, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject **p_hPerso);
void fn_StateConstructor(LNK_tdstLinkActor *p_stActor);
void fn_DeleteCutPoint(LNK_tdstLinkActor *p_stActor, ubiU8 ucFrom, ubiU8 ucTo);
void fn_CheckStraightCollision(LNK_tdstLinkActor *p_stActor);
ubiS32 fn_DeleteLoops(LNK_tdstLinkActor *p_stActor);
void fn_CheckNewCutPoint(LNK_tdstLinkActor *p_stActor, ubiU16 uwIndex);
ubiS32 fn_CheckDeletedCutPoint(LNK_tdstLinkActor *p_stActor, ubiS32 lIndex);
void fn_MoveCutPoint(LNK_tdstLinkActor *p_stActor, ubiU16 uwIndex);
void fn_NetSendEvent(LNK_tdstLinkActor *p_stActor, ubiU32 eEvent, ubiU8 ucParam, MTH3D_tdstVector *p_stPos,
                     MTH_tdxReal xValue);
void fn_NetReceiveEvents(LNK_tdstLinkActor *p_stActor);
void fn_DisplayLink(LNK_tdstLinkActor *p_stActor, ubiU32 eMode);
ubiU8 fn_Launch(LNK_tdstLinkActor *p_stActor);
ubiS32 fn_CrunchLink(LNK_tdstLinkActor *p_stActor);
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(void *p_stStdGame);

/* ---- LNK ---- */
tdstNodeInterpret *LNK_fn_SetSendStatusPeriod(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *LNK_fn_SetSendDataRate(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *LNK_fn_SetUnlaunch(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *LNK_fn_SetFlagStraight(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *LNK_fn_SetLaunchSpeed(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *LNK_fn_p_SetGaugeSpeed(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *LNK_fn_p_GetCutPoint(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                            tdstGetSetParam *p_stParam);
tdstNodeInterpret *LNK_fn_p_GetNoCutPoints(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam);
tdstNodeInterpret *LNK_fn_p_Kill(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                     tdstGetSetParam *p_stParam);
tdstNodeInterpret *LNK_fn_p_SetAgo(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *LNK_fn_p_SetLag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *LNK_fn_p_InitAll(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode);
tdstNodeInterpret *LNK_fn_p_FollowLinkDirection(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam);
tdstNodeInterpret *LNK_fn_p_DoBehaviour(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                        tdstGetSetParam *p_stParam);
tdstNodeInterpret *LNK_fn_p_Init(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                     tdstGetSetParam *p_stParam);

#endif
