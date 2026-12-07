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
 */
#ifndef R3_IPO_H
#define R3_IPO_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../isi/isi.h"

/* Types de transition (IPO_g_cTransitionType) */
#define IPO_C_cNoTransition 0
#define IPO_C_cChangeTable 1
#define IPO_C_cAddTable 2

typedef struct IPO_tdstInstanciatedPhysicalObject {
    void *hPhysicalObject;              /* +0x00 */
    void *hRadiosity;                   /* +0x04 ISI courante (couleurs affichées) */
    void **d_hRadiosityTables;          /* +0x08 une ISI par table RLI (NULL : pas de table) */
    ubiU32 ulUnknown0c;                 /* +0x0c non utilisé ici */
    ubiU32 ulLastChange;                /* +0x10 IPO_g_ulChangeCounter au dernier calcul (-1 : jamais) */
    MTH_tdxReal xLastRatio;             /* +0x14 rapport au dernier calcul */
} IPO_tdstInstanciatedPhysicalObject;
R3_CHECK_OFFSET(IPO_tdstInstanciatedPhysicalObject, d_hRadiosityTables, 0x08);
R3_CHECK_OFFSET(IPO_tdstInstanciatedPhysicalObject, xLastRatio, 0x14);

/* Structure moteur (g_stEngineStructure) : vue partielle — à déplacer dans src/gam */
typedef struct IPO_tdstEngineStructure_ {
    ubiU8 aUnknown00[0x6c];
    ubiU32 ulCurrentTime;               /* +0x6c temps courant en millisecondes (supposé) */
} IPO_tdstEngineStructure_;
R3_CHECK_OFFSET(IPO_tdstEngineStructure_, ulCurrentTime, 0x6c);

/* Globales (src/ipo/globals.tsv) */
extern IPO_tdstEngineStructure_ IPO_g_stEngineStructure;
extern HIE_tdstSuperObject *IPO_g_hRootSuperObject;
extern ISI_tdstColor IPO_g_stNullRLIColor;
extern ubiU8 IPO_g_ucNbRLITables;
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

/* ---- Fonctions d'autres modules pas encore recompilées */
void GLI_vApplyChangesToObjectRLI(IPO_tdstInstanciatedPhysicalObject *hIPO);
void IPO_fn_vSetRadiosityFromIndex(IPO_tdstInstanciatedPhysicalObject *hIPO, ubiS8 cIndex);

#endif
