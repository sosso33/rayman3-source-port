/*
 * transition_v7.c — fin d'une transition entre niveaux : le niveau chargé en arrière-plan (mondes, racine,
 * graphes, fenêtres, cinématiques) devient le niveau courant, les persos du niveau quitté passent dans le monde
 * dynamique de transition.
 *
 * EN: transition_v7.c — end of a transition between levels: the level loaded in the background (worlds, root,
 * graphs, windows, cinematics) becomes the current level, the characters of the level left go into the transition
 * dynamic world.
 */
#include "ai_engine.h"
#include "../platform/r3_port.h"

#define C_ucNbMainCharOldSectors 4
#define C_lThreadPriorityAboveNormal 1
#define C_eObjectInitDesinitTransition 1      /* tdeObjectTreeInit passé à fn_vDesinitOneObject (supposé)
                                               * EN: tdeObjectTreeInit passed to fn_vDesinitOneObject (assumed) */

struct CINE_tdstCineList_;

extern ubiU8 GAM_g_bTransitionInProgress;
extern ubiU8 GAM_g_bTransitionStarted;
extern ubiU8 GAM_g_bDoTransition;
extern void *GAM_g_hTransitionThread;
extern ubiS32 GAM_g_lTransitionLoaded;
extern HIE_tdstSuperObject *GAM_g_hTransitionDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hInactiveDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hSectorWorld;
extern HIE_tdstSuperObject *GAM_g_a_hMainCharOldSector[C_ucNbMainCharOldSectors];
extern HIE_tdstSuperObject *GAM_g_hTransitionRootSuperObject;
extern HIE_tdstSuperObject *GAM_g_hTransitionInactiveDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hTransitionSectorWorld;
extern struct WPG_tdstListOfGraphs *GAM_g_hTransitionListOfGraphs;
extern void *GAM_g_a_pvTransitionList604[3];
extern tdstViewportManagement *GAM_g_d_stTransitionViewportManagement;
extern struct CINE_tdstCineList_ *GAM_g_p_stTransitionCineList;
extern HIE_tdstSuperObject *IPO_g_hRootSuperObject;

void GLI_fn_vHandleArrayOfGeometricBeforeEndingPart2(void);
void GLI_vCleanAllSpecificData(void);
void fn_vRemoveAllMicros(void);
void PLD_fn_vUnLoadTransition(void);
void GLI_fn_vResetBigGlobalCamera(void);
void MOR_fn_vRemoveAllMorphedObjects(void);
void fn_vLastDeinitMorphTaskList(void);

/* 0x1a5c70 — attend la fin du chargement de la transition, suspend son fil, désinitialise les persos du monde
 * dynamique (déplacés dans le monde dynamique de transition) et installe le niveau chargé
 * EN: waits for the end of the transition loading, suspends its thread, deinitializes the characters of the dynamic
 * world (moved into the transition dynamic world) and installs the loaded level */
void fn_vEndTransition(void)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    HIE_tdstSuperObject **p_hTransitionWorld = &GAM_g_hTransitionDynamicWorld;
    HIE_tdstSuperObject *hChild;
    HIE_tdstSuperObject *hNext;
    HIE_tdstSuperObject *hRoot;
    HIE_tdstSuperObject *hDynamicWorld;
    HIE_tdstSuperObject *hInactiveWorld;
    HIE_tdstSuperObject *hSectorWorld;
    WPG_tdstListOfGraphs *p_stGraphs;
    WPG_tdstListOfGraphs *p_stTransitionGraphs;
    tdstViewportManagement *d_stViewportManagement;
    struct CINE_tdstCineList_ *p_stCineList;
    ubiS32 lI;

    GAM_g_bTransitionInProgress = 0;
    GAM_g_bTransitionStarted = 0;
    while (GAM_g_lTransitionLoaded == 0)
        Sleep(0);
    SuspendThread(GAM_g_hTransitionThread);
    SetThreadPriority(GAM_g_hTransitionThread, C_lThreadPriorityAboveNormal);
    for (lI = 0; lI < C_ucNbMainCharOldSectors; lI++)
        GAM_g_a_hMainCharOldSector[lI] = NULL;
    GLI_fn_vHandleArrayOfGeometricBeforeEndingPart2();
    GLI_vCleanAllSpecificData();
    fn_vRemoveAllMicros();

    hChild = GAM_g_hDynamicWorld->hFirstElement;
    hNext = HIE_fn_hForceGetSuperObjectNextBrother(hChild);
    while (hChild != NULL) {
        if (hChild->ulTypeOfLinkedObject == HIE_C_ulActor) {
            HIE_tdstSuperObject *hWorld;

            /* maillon de la liste des persos du secteur oublié (le secteur va disparaître)
             * EN: link of the character list of the forgotten sector (the sector is going to disappear) */
            M_hEngineObject(hChild)->h_SectInfo->hNodeInSector->hPrevBrother = NULL;
            M_hEngineObject(hChild)->h_SectInfo->hNodeInSector->hNextBrother = NULL;
            M_hEngineObject(hChild)->h_SectInfo->hNodeInSector->hFather = NULL;
            fn_vDesinitOneObject(hChild->ulTypeOfLinkedObject == HIE_C_ulActor
                                     ? (tdstEngineObject *)hChild->hLinkedObject : NULL,
                                 C_eObjectInitDesinitTransition);
            /* déplacé en queue du monde dynamique de transition (macros LST2 en ligne)
             * EN: moved to the tail of the transition dynamic world (inline LST2 macros) */
            hWorld = *p_hTransitionWorld;
            if (hChild->hNextBrother != NULL)
                hChild->hNextBrother->hPrevBrother = hChild->hPrevBrother;
            if (hChild->hPrevBrother != NULL)
                hChild->hPrevBrother->hNextBrother = hChild->hNextBrother;
            if (hChild->hFather != NULL) {
                hChild->hFather->lNumberOfElements--;
                if (hChild->hFather->hFirstElement == hChild)
                    hChild->hFather->hFirstElement = hChild->hNextBrother;
                if (hChild->hFather->hLastElement == hChild)
                    hChild->hFather->hLastElement = hChild->hPrevBrother;
            }
            hChild->hPrevBrother = NULL;
            hChild->hFather = NULL;
            hChild->hNextBrother = NULL;
            hChild->hPrevBrother = hWorld->hLastElement;
            hChild->hFather = hWorld;
            if (hWorld->hFirstElement == NULL)
                hWorld->hFirstElement = hChild;
            else
                hWorld->hLastElement->hNextBrother = hChild;
            hWorld->hLastElement = hChild;
            hWorld->lNumberOfElements++;
        }
        hChild = hNext;
        hNext = HIE_fn_hForceGetSuperObjectNextBrother(hNext);
    }

    /* mondes et racine du niveau chargé (lus avant d'être écrits)
     * EN: worlds and root of the loaded level (read before being written) */
    hDynamicWorld = *p_hTransitionWorld;
    hRoot = GAM_g_hTransitionRootSuperObject;
    hInactiveWorld = GAM_g_hTransitionInactiveDynamicWorld;
    hSectorWorld = GAM_g_hTransitionSectorWorld;
    IPO_g_hRootSuperObject = hRoot;
    GAM_g_hDynamicWorld = hDynamicWorld;
    GAM_g_hInactiveDynamicWorld = hInactiveWorld;
    GAM_g_hSectorWorld = hSectorWorld;

    /* graphes du niveau de transition détachés de la liste du moteur
     * EN: graphs of the transition level detached from the engine's list */
    p_stTransitionGraphs = GAM_g_hTransitionListOfGraphs;
    for (p_stGraphs = p_stEngine->hListOfGraphs; p_stGraphs != NULL; p_stGraphs = p_stGraphs->hNext) {
        if (p_stGraphs->hNext == p_stTransitionGraphs) {
            p_stGraphs->hNext = NULL;
            break;
        }
    }
    R3_MemMove(p_stEngine->a_pvList604, GAM_g_a_pvTransitionList604, sizeof(p_stEngine->a_pvList604));
    PLD_fn_vUnLoadTransition();
    d_stViewportManagement = GAM_g_d_stTransitionViewportManagement;
    p_stCineList = GAM_g_p_stTransitionCineList;
    p_stEngine->d_stViewportManagement = d_stViewportManagement;
    p_stEngine->p_stCineList = p_stCineList;
    GLI_fn_vResetBigGlobalCamera();
    MOR_fn_vRemoveAllMorphedObjects();
    fn_vLastDeinitMorphTaskList();
    GAM_g_bDoTransition = 0;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
void *GAM_g_a_pvTransitionList604[3];   /* données+0x2558d4 */
tdstViewportManagement *GAM_g_d_stTransitionViewportManagement;   /* données+0x2558e0 */
HIE_tdstSuperObject *GAM_g_hTransitionInactiveDynamicWorld;   /* données+0x278d18 */
struct WPG_tdstListOfGraphs *GAM_g_hTransitionListOfGraphs;   /* données+0x2558c8 */
HIE_tdstSuperObject *GAM_g_hTransitionRootSuperObject;   /* données+0x278d24 */
HIE_tdstSuperObject *GAM_g_hTransitionSectorWorld;   /* données+0x278d1c */
struct CINE_tdstCineList_ *GAM_g_p_stTransitionCineList;   /* données+0x2558d0 */
HIE_tdstSuperObject *IPO_g_hRootSuperObject;   /* données+0x278d34 */
#endif /* R3_NATIVE */
