/*
 * ipo.h — module IPO (objets physiques instanciés : éclairage précalculé « RLI » et transitions entre tables RLI).
 * Pas de template pour ces structures : dispositions d'après les accès du code ; les noms marqués « supposé »
 * sont déduits de l'usage.
 *
 * Transitions RLI : un niveau a plusieurs tables de couleurs par sommet (une ISI par table dans chaque IPO).
 *  - changement de table (type 1) : interpolation de la table courante vers la suivante, table par table jusqu'à
 *    la table cible ;
 *  - ajout (type 2) : ajout pondéré d'une table aux couleurs courantes, jusqu'au rapport cible.
 * Le rapport courant avance à chaque trame (vitesse × temps écoulé).
 *
 * EN: ipo.h — IPO module (instantiated physical objects: precomputed "RLI" lighting and transitions between RLI
 * tables). No template for these structures: layouts from the code's accesses; names marked "assumed"
 * are inferred from usage.
 *
 * RLI transitions: a level has several per-vertex color tables (one ISI per table in each IPO).
 *  - table change (type 1): interpolation from the current table to the next, table by table up to
 *    the target table;
 *  - addition (type 2): weighted addition of a table to the current colors, up to the target ratio.
 * The current ratio advances every frame (speed × elapsed time).
 */
#ifndef R3_IPO_H
#define R3_IPO_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../isi/isi.h"
#include "../gam/gam_engine_struct.h"

/* Types de transition (IPO_g_cTransitionType) | EN: Transition types (IPO_g_cTransitionType) */
#define IPO_C_cNoTransition 0
#define IPO_C_cChangeTable 1
#define IPO_C_cAddTable 2

typedef struct IPO_tdstInstanciatedPhysicalObject {
    void *hPhysicalObject;              /* +0x00 */
    void *hRadiosity;                   /* +0x04 ISI courante (couleurs affichées)
                                         * EN: +0x04 current ISI (displayed colors) */
    void **d_hRadiosityTables;          /* +0x08 une ISI par table RLI (NULL : pas de table)
                                         * EN: +0x08 one ISI per RLI table (NULL: no table) */
    void *hPortalCamera;                /* +0x0c caméra de portail (fn_hGetPortalCamera)
                                         * EN: +0x0c portal camera (fn_hGetPortalCamera) */
    ubiU32 ulLastChange;                /* +0x10 IPO_g_ulChangeCounter au dernier calcul (-1 : jamais)
                                         * EN: +0x10 IPO_g_ulChangeCounter at the last computation (-1: never) */
    MTH_tdxReal xLastRatio;             /* +0x14 rapport au dernier calcul | EN: +0x14 ratio at the last computation */
} IPO_tdstInstanciatedPhysicalObject;
R3_CHECK_OFFSET(IPO_tdstInstanciatedPhysicalObject, d_hRadiosityTables, 0x08);
R3_CHECK_OFFSET(IPO_tdstInstanciatedPhysicalObject, xLastRatio, 0x14);


/* Globales (src/ipo/globals.tsv) | EN: Globals (src/ipo/globals.tsv) */
extern HIE_tdstSuperObject *IPO_g_hRootSuperObject;
extern ISI_tdstColor IPO_g_stNullRLIColor;
extern ubiU8 IPO_g_ucNbRLITables;
extern char *IPO_g_a_szRLITableNames[10];
ubiU8 IPO_fn_ucGetRLITableIndex(char *szName);
extern ubiS8 IPO_g_cTransitionBlocked;
extern ubiS8 IPO_g_cTransitionInProgress;
extern ubiS8 IPO_g_cTransitionType;
extern ubiU32 IPO_g_ulChangeCounter;
extern ubiU32 IPO_g_ulTransitionDuration;
extern ubiU32 IPO_g_ulLastFrameTime;
extern MTH_tdxReal IPO_g_xCurrentRatio;
extern MTH_tdxReal IPO_g_xRatioStep;
extern MTH_tdxReal IPO_g_xLastRatio;
extern MTH_tdxReal IPO_g_xSpeed;
extern MTH_tdxReal IPO_g_xAddTarget;
extern ubiU8 IPO_g_ucAddTable;
extern ubiU8 IPO_g_ucTargetTable;
extern ubiU8 IPO_g_ucNextTable;
extern ubiU8 IPO_g_ucCurrentTable;

MTH_tdxReal IPO_fn_fGetPreviousRatioForIPO(IPO_tdstInstanciatedPhysicalObject *hIPO);
ubiS8 IPO_fn_bIPOIsUpToDate(IPO_tdstInstanciatedPhysicalObject *hIPO);
void IPO_fn_vInternalComputeRLI_Add(IPO_tdstInstanciatedPhysicalObject *hIPO, MTH_tdxReal xRatio,
                                    MTH_tdxReal xPreviousRatio);
void IPO_fn_vInternalComputeRLI_Normal(IPO_tdstInstanciatedPhysicalObject *hIPO, MTH_tdxReal xRatio);
void IPO_fn_vInternalComputeRLI(IPO_tdstInstanciatedPhysicalObject *hIPO, MTH_tdxReal xRatio);
void IPO_fn_vComputeRadiosity(IPO_tdstInstanciatedPhysicalObject *hIPO);
void IPO_fn_vUpdateAllIPOAfterTransition(HIE_tdstSuperObject *hSO);
void IPO_fn_vFrameEndForRLITables(void);
void IPO_fn_vFrameInitForRLITables(void);
void IPO_fn_vSetAddRLITable(ubiS8 cTable, ubiU32 ulDuration, MTH_tdxReal xTarget);
void IPO_fn_vSetChangeOfRLITable(ubiS8 cTable, ubiU32 ulDuration, ubiS8 cAbsolute);
void IPO_fn_vSetRLITransitionsBlocking(ubiS8 cBlocked);
ubiS8 IPO_fn_bRLITransitionInProgress(void);
void IPO_fn_vReInitIPO(HIE_tdstSuperObject *hSO);
void IPO_fn_vLevelReInitRLI(void);
void IPO_fn_vSetRadiosity(IPO_tdstInstanciatedPhysicalObject *hIPO, void *hRadiosity);
void *IPO_fn_hGetRadiosity(IPO_tdstInstanciatedPhysicalObject *hIPO);
void *IPO_fn_hGetPhysicalObject(IPO_tdstInstanciatedPhysicalObject *hIPO);

/* ---- Fonctions d'autres modules pas encore recompilées | EN: ---- Functions of other modules not yet rewritten */
void GLI_vApplyChangesToObjectRLI(IPO_tdstInstanciatedPhysicalObject *hIPO);
void IPO_fn_vSetRadiosityFromIndex(IPO_tdstInstanciatedPhysicalObject *hIPO, ubiS8 cIndex);
ubiS32 IPO_fn_vSetRadiosityToArray(IPO_tdstInstanciatedPhysicalObject *hIPO, ubiS8 cIndex);
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
void *ISI_fn_pCreateISILODLightMapU(void *hISI, ubiS16 xLOD, ubiS16 xNb);
ISI_tdstColor *ISI_fn_hCreateISILOD(void *hISI, ubiS16 xLOD, ubiS16 xNb);
ISI_tdstISI *ISI_fn_hCreateISI(ubiS16 xNbLOD);

#endif
