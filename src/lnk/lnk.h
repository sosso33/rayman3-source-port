/*
 * lnk.h — module LNK : liens entre deux personnages (« Link ») pilotés par l'IA : jusqu'à 8 acteurs liés,
 * chacun avec ses points de coupure, ses vitesses et ses réglages d'envoi.
 * Disposition de LNK_tdstLinkActor (LinkActorType, 5304 octets) d'après les accès du code ; noms supposés.
 */
#ifndef R3_LNK_H
#define R3_LNK_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"

#define LNK_C_ucNbLinkActors 8
#define LNK_C_ucNbCutPoints 50

/* Point de coupure (52 octets) */
typedef struct LNK_tdstCutPoint {
    MTH3D_tdstVector stPosition;                     /* +0x00 */
    ubiU8 aPad0c[0x18];
    MTH3D_tdstVector stOtherPosition;                /* +0x24 (supposé) */
    ubiU8 aPad30[4];
} LNK_tdstCutPoint;
_Static_assert(sizeof(LNK_tdstCutPoint) == 52, "LNK_tdstCutPoint");

typedef struct LNK_tdstLinkActor {
    ubiU8 ucIndex;                                   /* +0x00 rang (ou celui du partenaire) */
    ubiU8 aPad01[3];
    HIE_tdstSuperObject *hPerso;                     /* +0x04 NULL : emplacement libre */
    HIE_tdstSuperObject *hPartner;                   /* +0x08 */
    HIE_tdstSuperObject *hStartObject;               /* +0x0c (supposé) */
    HIE_tdstSuperObject *hEndObject;                 /* +0x10 (supposé) */
    ubiS32 bHasPartner;                              /* +0x14 */
    ubiS32 lState;                                   /* +0x18 */
    ubiU8 ucNbCutPoints;                             /* +0x1c */
    ubiU8 ucFlag1d;                                  /* +0x1d */
    ubiU8 aPad1e[2];
    MTH_tdxReal xLaunchSpeed;                        /* +0x20 */
    ubiS32 lFlagStraight;                            /* +0x24 */
    MTH_tdxReal xStraightValue;                      /* +0x28 (supposé) */
    MTH_tdxReal xValue2c;                            /* +0x2c */
    MTH_tdxReal xGaugeSpeed;                         /* +0x30 */
    LNK_tdstCutPoint a_stCutPoints[LNK_C_ucNbCutPoints]; /* +0x34 */
    ubiU8 aPadA5c[0x1484 - 0xa5c];
    ubiU8 ucFlag1484;                                /* +0x1484 */
    ubiU8 aPad1485[3];
    ubiS32 lSendDataRate;                            /* +0x1488 délai entre deux envois (ms, supposé) */
    ubiS32 lSendStatusPeriod;                        /* +0x148c */
    ubiU16 uwCounter1490;                            /* +0x1490 */
    ubiU8 aPad1492[2];
    ubiU32 ulHasPartner1494;                         /* +0x1494 */
    ubiS32 lValue1498;                               /* +0x1498 */
    ubiU32 ulTime149c;                               /* +0x149c */
    ubiU32 ulTime14a0;                               /* +0x14a0 */
    ubiU8 aPad14a4[8];
    ubiS32 lValue14ac;                               /* +0x14ac */
    ubiU8 aPad14b0[4];
    ubiS32 lValue14b4;                               /* +0x14b4 */
} LNK_tdstLinkActor;
R3_CHECK_OFFSET(LNK_tdstLinkActor, a_stCutPoints, 0x34);
R3_CHECK_OFFSET(LNK_tdstLinkActor, lSendDataRate, 0x1488);
R3_CHECK_OFFSET(LNK_tdstLinkActor, lValue14b4, 0x14b4);
_Static_assert(sizeof(LNK_tdstLinkActor) == 5304, "LNK_tdstLinkActor");

/* ---- Vues partielles d'autres modules (à déplacer dans src/ai, src/gam) ---- */

/* Nœud de l'arbre interprété (8 octets) : le nœud précédent porte l'identifiant de la procédure */
typedef struct LNK_tdstNodeInterpret {
    ubiU32 ulParam;                                  /* +0x00 */
    ubiU8 aPad04[4];
} LNK_tdstNodeInterpret;

/* Valeur rendue par l'évaluation d'un nœud */
typedef struct LNK_tdstGetSetParam {
    union {
        ubiS32 lValue;
        MTH_tdxReal xValue;
        void *pValue;
        MTH3D_tdstVector stVector;
    } u;                                             /* +0x00 */
    ubiS32 eType;                                    /* +0x0c */
} LNK_tdstGetSetParam;

#define LNK_C_eParamTypeInteger 6
#define LNK_C_eParamTypeReal 8
#define LNK_C_eParamTypeVector 21

/* Objet moteur (tdstEngineObject) : seul le jeu standard sert ici */
typedef struct LNK_tdstEngineObject {
    void *pReserved;                                 /* +0x00 */
    void *p_stStdGame;                               /* +0x04 */
} LNK_tdstEngineObject;

/* Matrice globale d'un super-objet : translation en +0x34 */
typedef struct LNK_tdstTransformation {
    ubiU8 aPad[0x34];
    MTH3D_tdstVector stTranslation;                  /* +0x34 */
} LNK_tdstTransformation;

/* g_stEngineStructure (vue partielle) */
typedef struct LNK_tdstEngineStructure {
    ubiU8 aPad00[0x6c];
    ubiU32 ulCurrentTime;                            /* +0x6c (supposé) */
} LNK_tdstEngineStructure;

/* ---- Fonctions d'autres modules pas encore recompilées ---- */
ubiU8 fn_ucGetProcedureUltraOperator(ubiS32 eProcedureId);
ubiU8 fn_ucGetFunctionUltraOperator(ubiS32 eFuncId);
void fn_vGetUltraOperatorPerso(ubiU8 ucOperator, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject **p_hPerso);
LNK_tdstNodeInterpret *fn_p_stEvalTree(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode,
                                       LNK_tdstGetSetParam *p_stParam);
void fn_StateConstructor(LNK_tdstLinkActor *p_stActor);
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(void *p_stStdGame);

/* ---- LNK ---- */
LNK_tdstNodeInterpret *LNK_fn_SetSendStatusPeriod(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode);
LNK_tdstNodeInterpret *LNK_fn_SetSendDataRate(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode);
LNK_tdstNodeInterpret *LNK_fn_SetUnlaunch(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode);
LNK_tdstNodeInterpret *LNK_fn_SetFlagStraight(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode);
LNK_tdstNodeInterpret *LNK_fn_SetLaunchSpeed(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode);
LNK_tdstNodeInterpret *LNK_fn_p_SetGaugeSpeed(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode);
LNK_tdstNodeInterpret *LNK_fn_p_GetCutPoint(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode,
                                            LNK_tdstGetSetParam *p_stParam);
LNK_tdstNodeInterpret *LNK_fn_p_GetNoCutPoints(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode,
                                               LNK_tdstGetSetParam *p_stParam);
LNK_tdstNodeInterpret *LNK_fn_p_Kill(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode,
                                     LNK_tdstGetSetParam *p_stParam);
LNK_tdstNodeInterpret *LNK_fn_p_SetAgo(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode);
LNK_tdstNodeInterpret *LNK_fn_p_Init(HIE_tdstSuperObject *hSO, LNK_tdstNodeInterpret *p_stNode,
                                     LNK_tdstGetSetParam *p_stParam);

#endif
