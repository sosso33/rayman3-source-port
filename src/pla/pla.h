/*
 * pla.h — module PLA (animation des acteurs : états, actions, canaux).
 *
 * Types de l'objet moteur (données 3D, états, familles, canaux, animations) : src/gam/gam_object.h.
 *
 * EN: pla.h — PLA module (actor animation: states, actions, channels).
 *
 * Engine object types (3D data, states, families, channels, animations): src/gam/gam_object.h.
 */
#ifndef R3_PLA_H
#define R3_PLA_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../mat/mat.h"
#include "../gam/gam_object.h"
#include "../gam/gam_engine_struct.h"

/* ucTransitionStatusFlag : l'état ne peut être quitté que par ses transitions (supposé)
 * EN: ucTransitionStatusFlag: the state can only be left through its transitions (assumed) */
#define PLA_C_ucTransitionStatusMandatory 1

/* Bit de ulFlags du super-objet : transparence gérée à part (non propagée aux modules) — nom supposé
 * EN: Bit of the superobject's ulFlags: transparency managed separately (not propagated to modules) — assumed
 * name */
#define HIE_C_Flag_NotAffectedByActorTransparency 0x00010000u
/* Bit de lDrawModeMask : objet dessiné transparent | EN: Bit of lDrawModeMask: object drawn transparent */
#define HIE_C_lDrawMask_Transparent 0x00000008 /* nom supposé (bit 3 du masque d'affichage)
                                                * EN: assumed name (bit 3 of the display mask) */

ACP_tdxBool PLA_fn_bTestCurrentAction(HIE_tdstSuperObject *hSO, tdstState *hAction);
ACP_tdxBool PLA_fn_bTestIfActorIsInSmoothAnim(HIE_tdstSuperObject *hSO);
ACP_tdxBool PLA_fn_bTestIfEndOfAction(HIE_tdstSuperObject *hSO);
ACP_tdxBool PLA_fn_bTestIfEndOfAnim(HIE_tdstSuperObject *hSO);
ubiU16 PLA_fn_uwGetNbFrameInCurrAnim(HIE_tdstSuperObject *hSO);
void PLA_fn_vUpdateTransparencyForModules(HIE_tdstSuperObject *hSO);

/* Tas de super-objets et de matrices des modules d'acteurs (1 024 entrées + une de secours)
 * EN: Heap of superobjects and matrices of actor modules (1,024 entries + one spare) */
#define PLA_C_ulNbSupObjInHeap 1024
#define PLA_C_ulNbMatricesInHeap (PLA_C_ulNbSupObjInHeap + 1)

extern ubiS32 HIE_g_lGlobalMatrixFrameCounter;
extern MAT_tdstTransformation *PLA_g_a_stMatrixHeap;
extern HIE_tdstSuperObject *PLA_g_a_stSupObjHeap;
extern ubiU32 PLA_g_ulNbSupObjUsed;
extern ubiU32 PLA_g_ulNextFreeSupObj;
extern ubiU32 PLA_g_ulMaxSupObjUsed;
extern ubiU32 PLA_g_ulUnknown24ada8;
extern ubiU16 PLA_g_a_uwSupObjUsed[PLA_C_ulNbSupObjInHeap];
extern ubiU32 PLA_g_ulRandomIndex;
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
extern ubiS32 PLA_g_lFrameByFrame;
extern MTH3D_tdstVector PLA_g_stLinearSpeedVector;

/* Détache le super-objet de ses frères et de son père (HIE_fn_vIsolate en ligne)
 * EN: Detaches the superobject from its siblings and its parent (HIE_fn_vIsolate inline) */
static inline void PLA_fn_vIsolate(HIE_tdstSuperObject *hSO)
{
    if (hSO->hNextBrother != NULL)
        hSO->hNextBrother->hPrevBrother = hSO->hPrevBrother;
    if (hSO->hPrevBrother != NULL)
        hSO->hPrevBrother->hNextBrother = hSO->hNextBrother;
    if (hSO->hFather != NULL) {
        hSO->hFather->lNumberOfElements--;
        if (hSO->hFather->hFirstElement == hSO)
            hSO->hFather->hFirstElement = hSO->hNextBrother;
        if (hSO->hFather->hLastElement == hSO)
            hSO->hFather->hLastElement = hSO->hPrevBrother;
    }
}

/* Rend au tas le super-objet d'un canal (détaché, marqué libre) et vide le lien du canal
 * EN: Returns a channel's superobject to the heap (detached, marked free) and empties the channel link */
static inline void PLA_fn_vFreeChannelSupObj(HIE_tdstSuperObject **p_hSO)
{
    PLA_fn_vIsolate(*p_hSO);
    (*p_hSO)->hNextBrother = NULL;
    (*p_hSO)->hPrevBrother = NULL;
    (*p_hSO)->hFather = NULL;
    if (*p_hSO != &PLA_g_a_stSupObjHeap[PLA_C_ulNbSupObjInHeap])
        PLA_g_a_uwSupObjUsed[(ubiS32)((ubiU8 *)*p_hSO - (ubiU8 *)PLA_g_a_stSupObjHeap) / (ubiS32)sizeof(HIE_tdstSuperObject)] = 0;
    PLA_g_ulNbSupObjUsed--;
    *p_hSO = NULL;
}

ACP_tdxBool PLA_fn_bTestNewState(HIE_tdstSuperObject *hSO, tdstState *hState);
ACP_tdxBool PLA_fn_vInitNewState(HIE_tdstSuperObject *hSO, tdstState *hState);
ACP_tdxBool PLA_fn_bSetNewStateWithRandom(HIE_tdstSuperObject *hSO, tdstState *hState);
void PLA_fn_vSetCurrFrame(HIE_tdstSuperObject *hSO, ubiS16 wFrame);
void PLA_fn_vFirstInit(void);
ACP_tdxBool PLA_bCheckDistForInterpol(HIE_tdstSuperObject *hSO);
MTH3D_tdstMatrix *PLA_fn_stGetAngularSpeedMatrix(HIE_tdstSuperObject *hSO, MTH_tdxReal xFrame);
MTH3D_tdstMatrix *fn_p_stGetAngularSpeedMatrix(tdstAnim3d *p_stAnim, ubiU16 uwFrame, MTH3D_tdstMatrix *p_stMatrix);
ACP_tdxBool PLA_bCheckDistForMorph(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *CAM_fn_hGetActiveCamera(ubiS32 lViewport);
void PLA_fn_vRefreshFrameNumber(HIE_tdstSuperObject *hSO);
void PLA_fn_vComputeNextFrame(HIE_tdstSuperObject *hSO);
ACP_tdxBool PLA_fn_bSkipCurrentFrame(HIE_tdstSuperObject *hSO);
void PLA_fn_vStopCurrentMorphAnim(HIE_tdstSuperObject *hSO);
void PLA_fn_vRefreshGlobalMatrixUnderCharacter(HIE_tdstSuperObject *hSO);
void PLA_fn_vRefreshGlobalMatrixOfAnimsHierarchy(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *PLA_fn_hFindNextFreeSupObj(void);
void PLA_fn_vInitHeaps(void);
MTH3D_tdstVector *PLA_fn_stGetLinearSpeedVector(HIE_tdstSuperObject *hSO, MTH_tdxReal xLastFrame);
void PLA_fn_vDesInitAllChildOfCharacter(HIE_tdstSuperObject *hSO, tdstEngineObject *p_stEngineObject);

/* Fonctions d'autres modules pas encore recompilées (retours courts déclarés sur 32 bits : l'original
 * les tronque lui-même)
 * EN: Functions of other modules not yet rewritten (short returns declared as 32-bit: the original truncates
 * them itself) */
ACP_tdxBool PLA_fn_bDoAnimPlayerForCharacter(HIE_tdstSuperObject *hSO, ubiU8 ucForce, ubiU8 ucNoEvent);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
void MAT_fn_vCompose(MAT_tdstTransformation *p_stDst, MAT_tdstTransformation *p_stA,
                     MAT_tdstTransformation *p_stB);
tdstState *fn_hIfExistTransitionalWithTargetState(tdstState *hCurrent, tdstState *hTarget);
tdstState *fn_hIfExistProhibitedState(tdstState *hCurrent, tdstState *hTarget);
ubiU32 fn_bIsInFix(void *p_stEngineObject);
ACP_tdxBool GAM_fn_bIsEngineInFixMode(void);
void GAM_fn_vSetEngineInFixMode(void);
void GAM_fn_vSetEngineInLevelMode(void);
void fn_vAllocArrayOfElts3d(tdst3dData *h3dData, ubiU16 uwNbElts);
void fn_vFreeArrayOfElts3d(tdst3dData *h3dData);
void fn_vUpdateCurrentActivationForCharacter(HIE_tdstSuperObject *hSO);
ubiS32 fn_scGetSpeedInState(tdstState *hState);
void fn_v3dDataSetFrameRate(tdst3dData *h3dData, ubiU8 ucFrameRate);
void fn_vInitAllEvents(HIE_tdstSuperObject *hSO, ubiU16 uwFrame);
void fn_vDesInitAllEvents(HIE_tdstSuperObject *hSO, tdstState *hState, ubiS32 iMode);
ubiU32 RND_fn_ulGetUnsignedLongRandomValue(ubiU32 ulIndex, ubiU32 ulMin, ubiU32 ulMax);
void fn_vChangeStorageBank(ubiU8 ucBank);
MTH3D_tdstVector *fn_p_stGetLinearSpeedVector(tdstAnim3d *p_stAnim, ubiU16 uwFrame);
void fn_vTransferSpeedInformationPLA_DNM(HIE_tdstSuperObject *hSO, MTH_tdxReal xLastFrame);
tdstState *fn_hGetNextStateInState(tdstState *hState);
void fn_vFreeCSOList(tdstAChannel **p_hArrayOfChannels);
void fn_vRemoveAllSubAnimations(HIE_tdstSuperObject *hSO);
void HMU_fn_vFree(void **p_p_vPointer, ubiU8 ucBlockId);

#endif
