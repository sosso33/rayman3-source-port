/*
 * col_characters_v8.c — vague 8 : personnages d'un secteur côté moteur.
 *  - collision statique entre deux personnages (priorités, exclusions par catégorie, volumes englobants, zones
 *    de l'autre perso puis objets physiques de ses canaux actifs) ;
 *  - réaction d'un personnage (réflexion puis mécanique de la trame) ;
 *  - traitement d'un personnage de secteur à chaque trame (animation, réaction, lumière, changement de secteur).
 * Globales : src/col/globals.tsv (COL), src/gam, src/cam, src/ai_engine.
 *
 * EN: col_characters_v8.c — wave 8: characters of a sector, engine side.
 *  - static collision between two characters (priorities, exclusions by category, bounding volumes, zones
 *    of the other character then physical objects of its active channels);
 *  - reaction of a character (reflection then mechanics of the frame);
 *  - processing of a sector character at each frame (animation, reaction, light, sector change).
 * Globals: src/col/globals.tsv (COL), src/gam, src/cam, src/ai_engine.
 */
#include "col.h"
#include "../platform/r3_port.h"
#include "../gam/gam_engine_struct.h"
#include "../cam/cam_types.h"
#include "../cine/cine.h"

/* ---- Fonctions d'autres modules (déclarées ici : leurs en-têtes ne s'incluent pas proprement avec col.h) ----
 * EN: ---- Functions of other modules (declared here: their headers do not include cleanly with col.h) ---- */
ubiU8 CS_fn_ucGetCharacterPriority(tdstCollSet *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithProjectile(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter(void *p_stCollSet);
ubiU8 fn_bCollSetGetCharacterNoCollisionWithMainCharacter(void *p_stCollSet);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
ubiU8 fn_ucIsAnAlwaysObject(tdstEngineObject *p_stObject);
void *MC_fn_hGetFirstMainCharNode(void);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(void *hNode);
ubiU8 MC_fn_ucIsCharacterInMainCharacterList(HIE_tdstSuperObject *hCharacter);
COL_tdstCollideObject *fn_hStaticMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);
COL_tdstCollideObject *PCS_fn_hGetGeoObjOfPhysicalCollSet(ubiU8 ucType, void *hCollSet);

ACP_tdxBool PLA_fn_bTestIfEndOfAction(HIE_tdstSuperObject *hSO);
void fn_vKillEngineObjectOrAlwaysByPointer(tdstEngineObject *p_stObject);
void fn_vMakeCharacterThink(HIE_tdstSuperObject *hSO);
ACP_tdxBool fn_bIsTransitionInProgress(void);
ACP_tdxBool CAM_fn_bGetLightComputation(tdstCineinfo *p_stCineInfo);
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);
void *fn_p_stDynamGetParsingDatas(tdstDynam *p_stDynam);
void *fn_hGetStateMechanicsIdCard(tdstState *p_stState);
void DNM_fn_vChangeIdCard(DNM_stDynamics *p_stDyn, void *p_stIdCard);
ubiS32 DNM_fn_eIdentityCardGetType(void *p_stIdCard);
void fn_vDynamSetUsedMechanics(tdstDynam *p_stDynam, ubiU32 eMechanics);

tdstAnim3d *fn_p_stGetAnimInState(tdstState *hState);
ACP_tdxBool PLA_fn_bSkipCurrentFrame(HIE_tdstSuperObject *hSO);
ACP_tdxBool PLA_fn_bDoAnimPlayerForCharacter(HIE_tdstSuperObject *hSO, ubiU8 ucForce, ubiU8 ucNoEvent);
void PLA_fn_vRefreshFrameNumber(HIE_tdstSuperObject *hSO);
ubiU8 fn_bSubAnimRunning(HIE_tdstSuperObject *hSO);
void DEMO_fn_vGetACompleteCharacterPosition(HIE_tdstSuperObject *hSO);
void fn_vUpdateLight(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(void *p_stSectInfo);
void fn_vSectInfoSetCurrentSector(void *p_stSectInfo, HIE_tdstSuperObject *hSector);
void fn_vInsertObjectInSectorList(HIE_tdstSuperObject *hSector, HIE_tdstSuperObject *hCharacter);
void GAM_fn_vSectInfoTestChangeSectorForCharacter(HIE_tdstSuperObject *hSO);

/* Mécaniques appelées par la dynamique, indexées par le type de la carte d'identité (src/ai_engine/objects.c)
 * EN: Mechanics called by the dynamics, indexed by the identity card type (src/ai_engine/objects.c) */
typedef void *(*COL_tdfnDynamicFunction)(DNM_stDynamics *p_stDynamics, HIE_tdstSuperObject *hSO,
                                         void *p_stParsingDatas, void *p_stIdCard, MTH_tdxReal xDeltaTime);
extern COL_tdfnDynamicFunction GAM_g_a_p_fnDynamicFunctions[2];
extern ubiS32 M2D_g_bInGameMenuActive;
extern ubiU16 CAM_g_uwEngineMode;
extern ubiU8 COL_g_bNoCollisionForCameras;

#define M_stEngine GAM_g_stEngineStructure

/* ucMiscFlags du jeu standard | EN: ucMiscFlags of the standard game */
#define COL_C_ucMiscFlagZdeInClashTest 0x04        /* le perso entre en collision avec les autres persos
                                                    * EN: the character collides with the other characters */
#define COL_C_ucMiscFlag80 0x80                    /* (rôle inconnu) : bloque réflexion et mécanique avec les bits
                                                      0x00080000 et 0x00400000 des bits personnalisés
                                                      EN: (unknown role): blocks reflection and mechanics with bits
                                                      0x00080000 and 0x00400000 of the custom bits */
/* ulCustomBits du jeu standard (rôles supposés) | EN: ulCustomBits of the standard game (assumed roles) */
#define COL_C_ulCustomBitProjectile 0x00000008u    /* perso « projectile » (fn_ulStandardGameGetCustomBitsSO)
                                                    * EN: "projectile" character (fn_ulStandardGameGetCustomBitsSO) */
#define COL_C_ulCustomBitAnim2000 0x00002000u      /* animation jouée seulement si le super-objet a des fils
                                                    * EN: animation played only if the superobject has children */
#define COL_C_ulCustomBitAnim0800 0x00000800u      /* animation jouée si 0x1001 est aussi posé
                                                    * EN: animation played if 0x1001 is also set */
#define COL_C_ulCustomBitsAnim1001 0x00001001u
#define COL_C_ulCustomBitsFrozen 0x00001800u       /* les deux bits : ni réflexion ni mécanique
                                                    * EN: both bits: neither reflection nor mechanics */
#define COL_C_ulCustomBitNoMechanics 0x00008000u
#define COL_C_ulCustomBitThinkBlock 0x00010000u    /* pas de réflexion | EN: no reflection */
#define COL_C_ulCustomBitKillAtEndOfAction 0x00020000u
#define COL_C_ulCustomBitAnim40000 0x00040000u     /* animation jouée si ucMiscFlags & 0x80
                                                    * EN: animation played if ucMiscFlags & 0x80 */
#define COL_C_ulCustomBitThink80000 0x00080000u
#define COL_C_ulCustomBitMechanics400000 0x00400000u
#define COL_C_ulCustomBitAlwaysAnimate 0x00800000u /* animation jouée même quand elle ne serait pas forcée
                                                    * EN: animation played even when it would not be forced */
/* ulFlags du super-objet | EN: ulFlags of the superobject */
#define COL_C_ulSOFlagNoCollideChannel 0x00000002u /* objet physique d'un canal sans collision (supposé)
                                                    * EN: physical object of a channel without collision (assumed) */
#define COL_C_ulSOFlagNoSectorTest 0x00000020u     /* pas de test de changement de secteur
                                                    * EN: no sector change test */
#define COL_C_ulTypePhysicalObject 8               /* ulTypeOfLinkedObject d'un objet physique
                                                    * EN: ulTypeOfLinkedObject of a physical object */

#define COL_C_ucZdmList 3                          /* zones de collision avec les persos (CS_fn_hGetZdxList)
                                                    * EN: collision zones with the characters (CS_fn_hGetZdxList) */
#define COL_C_lInvalidFamily (-1)
#define COL_C_uwEngineModeDemo 2
#define COL_C_ucCameraModeFollow 1
#define COL_C_uwDNMFlagNoSectorTest 0x40           /* uwDNMFlags de la caméra de travail (supposé)
                                                    * EN: uwDNMFlags of the working camera (assumed) */
#define COL_C_ulDynamicsEndFlag2 0x02              /* ulEndFlags et ulFlags de la mécanique (supposé)
                                                    * EN: ulEndFlags and ulFlags of the mechanics (assumed) */
#define COL_C_ulDynamicsEndFlagReport 0x4000       /* ulEndFlags : le compte rendu garde l'état de surface
                                                    * EN: ulEndFlags: the report keeps the surface state */
#define COL_C_xMillisecondsPerSecond 1000.0f

/* Le perso a-t-il le droit de toucher hOther ? (exclusions de la collision du perso : projectile, personnage
 * principal ou secondaire) ; même test dans les deux sens
 * EN: Is the character allowed to touch hOther? (exclusions of the character's collision: projectile, main or
 * secondary character); same test in both directions */
static ACP_tdxBool COL_fn_bCollSetAllowsOther(tdstCollSet *p_stCollSet, HIE_tdstSuperObject *hOther,
                                              HIE_tdstSuperObject *hMainChar)
{
    if (fn_bCollSetGetCharacterNoCollisionWithProjectile(p_stCollSet) &&
        (fn_ulStandardGameGetCustomBitsSO(hOther) & COL_C_ulCustomBitProjectile))
        return 0;
    if (hOther == hMainChar)
        return !fn_bCollSetGetCharacterNoCollisionWithMainCharacter(p_stCollSet);
    if (fn_bCollSetGetCharacterNoCollisionWithSecondaryCharacter(p_stCollSet) &&
        !fn_ucIsAnAlwaysObject(M_hEngineObject(hOther)))
        return 0;
    return 1;
}

/* 0x1ab3c0 — collision statique de l'objet p_stObj de hCharacter (T0 -> T1) contre hOther : seulement si hOther
 * teste ses zones contre les autres persos, n'est pas exclu de la collision, n'est pas de plus haute priorité, et
 * si les exclusions des deux côtés le permettent ; puis volumes englobants, zones ZDM de hOther, objets physiques
 * de ses canaux actifs
 * EN: static collision of object p_stObj of hCharacter (T0 -> T1) against hOther: only if hOther tests its zones
 * against other characters, is not excluded from collision, does not have higher priority, and if the
 * exclusions on both sides allow it; then bounding volumes, ZDM zones of hOther, physical objects of its
 * active channels */
void fn_vNewTestStaticCollideFor2Characters(HIE_tdstSuperObject *hCharacter, COL_tdstCollideObject *p_stObj,
                                            HIE_tdstSuperObject *hOther, MAT_tdstTransformation *p_stT1,
                                            MAT_tdstTransformation *p_stT0)
{
    tdstEngineObject *p_stOther = M_hEngineObject(hOther);
    tdstCollSet *p_stOtherCollSet, *p_stCollSet;
    HIE_tdstSuperObject *hMainChar, *hChannelSO;
    COL_tdstCollideObject *p_stOtherObj;
    tdstAChannel *p_stChannel;
    ubiU8 ucOtherPriority;
    void *hCollSet;

    if (!(p_stOther->h_StandardGame->ucMiscFlags & COL_C_ucMiscFlagZdeInClashTest))
        return;
    if (hOther->ulFlags & COL_C_ulSOFlagNotPickable)
        return;
    p_stOtherCollSet = p_stOther->h_CollSet;
    p_stCollSet = M_hEngineObject(hCharacter)->h_CollSet;
    ucOtherPriority = p_stOtherCollSet != NULL ? CS_fn_ucGetCharacterPriority(p_stOtherCollSet) : 0;
    /* priorité lue même sans ensemble de collision, comme l'original
     * EN: priority read even without a collision set, like the original */
    if ((ubiS32)CS_fn_ucGetCharacterPriority(p_stCollSet) < (ubiS32)ucOtherPriority)
        return;
    hMainChar = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode());
    if (p_stCollSet != NULL && !COL_fn_bCollSetAllowsOther(p_stCollSet, hOther, hMainChar))
        return;
    if (p_stOtherCollSet != NULL && !COL_fn_bCollSetAllowsOther(p_stOtherCollSet, hCharacter, hMainChar))
        return;

    if (hCharacter->hCollideBoundingVolume != NULL && hOther->hCollideBoundingVolume != NULL &&
        !COL_fn_bDetectCollisionStaticGeomObjWithStaticGeomObj(
            hCharacter->hCollideBoundingVolume, p_stT0, hOther->hCollideBoundingVolume, hOther->hGlobalMatrix,
            (ubiU8)(hOther->ulFlags & COL_C_ulSOFlagTranslationOnly),
            (ubiU8)(hCharacter->ulFlags & COL_C_ulSOFlagUnused8), 0))
        return;

    if (p_stOtherCollSet != NULL) {
        p_stOtherObj = fn_hStaticMakeOneObjectFromManyZdx(COL_C_ucZdmList, hOther);
        if (COL_xGetCollideObjectNumberOfPoints(p_stOtherObj) >= 1)
            COL_fn_vCollideStaticGeomObj1WithStaticGeomObj2(
                p_stObj, p_stT1, p_stT0, p_stOtherObj, hOther->hGlobalMatrix, hOther, 1,
                (ubiU8)(hOther->ulFlags & COL_C_ulSOFlagTranslationOnly),
                (ubiU8)(hCharacter->ulFlags & COL_C_ulSOFlagUnused8));
    }

    /* objets physiques portés par les canaux actifs de hOther (super-objet zoomé s'il y en a un)
     * EN: physical objects carried by the active channels of hOther (zoomed superobject if there is one) */
    for (p_stChannel = M_hEngineObject(hOther)->h_3dData->hFirstActiveChannel; p_stChannel != NULL;
         p_stChannel = p_stChannel->hNextActiveChannel) {
        hChannelSO = p_stChannel->hZoomSuperObject;
        if (hChannelSO == NULL)
            hChannelSO = p_stChannel->hSuperObject;
        if (hChannelSO->ulTypeOfLinkedObject != COL_C_ulTypePhysicalObject ||
            (hChannelSO->ulFlags & COL_C_ulSOFlagNoCollideChannel))
            continue;
        hCollSet = PO_fn_hGetCollideSet(hChannelSO->hLinkedObject);
        if (hCollSet == NULL)
            continue;
        p_stOtherObj = PCS_fn_hGetGeoObjOfPhysicalCollSet(COL_C_ucZdmList, hCollSet);
        if (p_stOtherObj == NULL)
            continue;
        COL_fn_vCollideStaticGeomObj1WithStaticGeomObj2(p_stObj, p_stT1, p_stT0, p_stOtherObj,
                                                        hChannelSO->hGlobalMatrix, hChannelSO, 1,
                                                        (ubiU8)(hChannelSO->ulFlags & COL_C_ulSOFlagTranslationOnly),
                                                        (ubiU8)(hCharacter->ulFlags & COL_C_ulSOFlagUnused8));
    }
}

/* Mécanique de la trame : carte d'identité de l'état courant (changée si besoin), puis fonction de mécanique de
 * son type avec la durée utile de la trame en secondes
 * EN: Mechanics of the frame: identity card of the current state (changed if needed), then mechanics function of
 * its type with the useful frame duration in seconds */
static void COL_fn_vApplyMechanics(HIE_tdstSuperObject *hSO, tdstDynam *p_stDynam)
{
    DNM_stDynamics *p_stDynamics;
    tdstState *p_stState;
    void *p_stIdCard, *p_stParsingDatas;
    ubiS32 eType;

    if (p_stDynam == NULL)
        return;
    p_stDynamics = fn_p_stDynamGetDynamics(p_stDynam);
    if (p_stDynamics == NULL)
        return;
    p_stState = M_hEngineObject(hSO)->h_3dData->h_CurrentState;
    p_stIdCard = p_stState == NULL ? NULL : fn_hGetStateMechanicsIdCard(p_stState);
    if (p_stDynamics->m_pCurrentIdCard != p_stIdCard)
        DNM_fn_vChangeIdCard(p_stDynamics, p_stIdCard);
    if (p_stIdCard == NULL)
        return;
    p_stParsingDatas = fn_p_stDynamGetParsingDatas(M_hEngineObject(hSO)->h_Dynam);
    eType = DNM_fn_eIdentityCardGetType(p_stIdCard);
    GAM_g_a_p_fnDynamicFunctions[eType](p_stDynamics, hSO, p_stParsingDatas, p_stIdCard,
                                        (MTH_tdxReal)M_stEngine.ulUsefulDeltaTime / COL_C_xMillisecondsPerSecond);
    if (p_stDynamics->ulEndFlags & COL_C_ulDynamicsEndFlagReport)
        p_stDynamics->m_pstReport->m_ulPrevSurfaceState = p_stDynamics->m_pstReport->m_ulCurrSurfaceState;
    fn_vDynamSetUsedMechanics(p_stDynam, (ubiU32)DNM_fn_eIdentityCardGetType(p_stIdCard));
}

/* 0x1ae510 — réaction d'un personnage (hors menu en jeu) : destruction en fin d'action si demandé, réflexion,
 * puis mécanique (pas pendant une transition, ni pour une caméra dont le calcul est suspendu)
 * EN: reaction of a character (outside the in-game menu): destruction at the end of an action if requested,
 * reflection, then mechanics (not during a transition, nor for a camera whose computation is suspended) */
void fn_vMakeCharacterReact(HIE_tdstSuperObject *hSO)
{
    tdstStandardGame *p_stStdGame = M_hEngineObject(hSO)->h_StandardGame;
    tdstEngineObject *p_stObject;
    ubiU32 ulCustomBits;

    if (M2D_g_bInGameMenuActive != 0)
        return;
    if (p_stStdGame->otObjectFamilyType == COL_C_lInvalidFamily)
        return;
    ulCustomBits = p_stStdGame->ulCustomBits;
    if ((ulCustomBits & COL_C_ulCustomBitKillAtEndOfAction) && PLA_fn_bTestIfEndOfAction(hSO)) {
        fn_vKillEngineObjectOrAlwaysByPointer(M_hEngineObject(hSO));
        return;
    }
    if ((ulCustomBits & COL_C_ulCustomBitsFrozen) == COL_C_ulCustomBitsFrozen)
        return;
    if (!(ulCustomBits & COL_C_ulCustomBitThinkBlock) &&
        (!(ulCustomBits & COL_C_ulCustomBitThink80000) || !(p_stStdGame->ucMiscFlags & COL_C_ucMiscFlag80))) {
        R3_PROF_BEGIN(IA);
        fn_vMakeCharacterThink(hSO);
        R3_PROF_END(IA);
        /* la réflexion a pu changer le jeu standard et ses bits
         * EN: reflection may have changed the standard game and its bits */
        p_stStdGame = M_hEngineObject(hSO)->h_StandardGame;
        if (p_stStdGame != NULL)
            ulCustomBits = p_stStdGame->ulCustomBits;
    }
    if (p_stStdGame == NULL)
        return;
    if (ulCustomBits & COL_C_ulCustomBitNoMechanics)
        return;
    if ((ulCustomBits & COL_C_ulCustomBitMechanics400000) && (p_stStdGame->ucMiscFlags & COL_C_ucMiscFlag80))
        return;
    if (fn_bIsTransitionInProgress())
        return;
    p_stObject = M_hEngineObject(hSO);
    if (p_stObject->h_Cineinfo != NULL) {
        if (CAM_fn_bGetLightComputation(p_stObject->h_Cineinfo))
            return;
        p_stObject = M_hEngineObject(hSO);
    }
    R3_PROF_BEGIN(MECANIQUE);
    COL_fn_vApplyMechanics(hSO, p_stObject->h_Dynam);
    R3_PROF_END(MECANIQUE);
}

/* Animation forcée (passée au lecteur d'animation) ? Oui pour un état sans animation. (p_st3dData non nul)
 * EN: Forced animation (passed to the animation player)? Yes for a state without animation. (p_st3dData non-null) */
static ubiU8 COL_fn_ucMustPlayAnim(HIE_tdstSuperObject *hSO, tdst3dData *p_st3dData, ubiU32 ulCustomBits)
{
    tdstAnim3d *p_stAnim = p_st3dData->h_CurrentState != NULL ? fn_p_stGetAnimInState(p_st3dData->h_CurrentState)
                                                               : NULL;

    if (p_stAnim == NULL)
        return 1;
    if ((ulCustomBits & COL_C_ulCustomBitAnim2000) && hSO->lNumberOfElements > 0)
        return 1;
    if ((ulCustomBits & COL_C_ulCustomBitAnim0800) && (ulCustomBits & COL_C_ulCustomBitsAnim1001))
        return 1;
    if ((ulCustomBits & COL_C_ulCustomBitAnim40000) &&
        (M_hEngineObject(hSO)->h_StandardGame->ucMiscFlags & COL_C_ucMiscFlag80))
        return 1;
    return 0;
}

/* Animation de la trame, puis réaction. Rend 0 si le perso n'a plus de jeu standard (fin du traitement).
 * EN: Animation of the frame, then reaction. Returns 0 if the character no longer has a standard game (end of
 * processing). */
static ACP_tdxBool COL_fn_bAnimateAndReact(HIE_tdstSuperObject *hSO, tdst3dData *p_st3dData)
{
    ubiU32 ulCustomBits = M_hEngineObject(hSO)->h_StandardGame->ulCustomBits;
    CINE_tdstCineActor_ *p_stCineActor;
    ubiU8 ucForce;
    ubiU32 ulSkip;

    ucForce = COL_fn_ucMustPlayAnim(hSO, p_st3dData, ulCustomBits);
    if (p_st3dData->h_CurrentCineActor != NULL)
        ucForce = 0;
    if (!ucForce || (ulCustomBits & COL_C_ulCustomBitAlwaysAnimate)) {
        /* image sautée : rafraîchissement du numéro d'image seul ; sinon lecteur d'animation. Ces opérations
         * travaillent sur 32 bits, seul l'octet de poids faible est testé ensuite.
         * EN: skipped frame: refresh of the frame number only; otherwise animation player. These operations work on
         * 32 bits, only the low byte is tested afterwards. */
        ulSkip = (ubiU32)PLA_fn_bSkipCurrentFrame(hSO);
        p_stCineActor = p_st3dData->h_CurrentCineActor;
        ulSkip = (ulSkip & (ubiU32)(p_st3dData->bAnimMatrixChanged == 0)) | p_st3dData->ucFlagEndState;
        if (p_stCineActor != NULL && p_stCineActor->bPlaying != 0)
            CINE_CheckEndCineActor(p_stCineActor);
        ulSkip &= (ubiU32)((ubiU32)fn_bSubAnimRunning(hSO) == 0);
        if ((ubiU8)ulSkip == 0 && p_st3dData->ucFlagEndState != 0)
            p_st3dData->xCurrentFrame =
                (MTH_tdxReal)(ubiU16)(p_st3dData->h_CurrentState->p_stAnim->uwNumberOfFrames - 1);
        R3_PROF_BEGIN(ANIMATION);
        if ((ubiU8)ulSkip == 0)
            PLA_fn_bDoAnimPlayerForCharacter(hSO, ucForce, 0);
        else
            PLA_fn_vRefreshFrameNumber(hSO);
        R3_PROF_END(ANIMATION);
    }
    fn_vMakeCharacterReact(hSO);
    return M_hEngineObject(hSO)->h_StandardGame != NULL;
}

/* 0x1adc40 — traitement d'un personnage de secteur pour la trame : animation et réaction (position lue dans la
 * démo en mode démo), lumière, puis secteur : une caméra sans collision prend celui du personnage principal, les
 * autres testent leur changement de secteur
 * EN: processing of a sector character for the frame: animation and reaction (position read from the demo in
 * demo mode), light, then sector: a camera without collision takes that of the main character, the others
 * test their sector change */
void fn_vTreatCharactersInSector(HIE_tdstSuperObject *hSO)
{
    tdstEngineObject *p_stObject;
    tdst3dData *p_st3dData;
    DNM_stDynamics *p_stDynamics;
    HIE_tdstSuperObject *hMainChar, *hSector;
    ubiU8 bTestSector = 1;

    M_hEngineObject(hSO)->h_StandardGame->ulLastTrame = M_stEngine.ulTrameNumber;
    /* l'original recopie ici la translation de la matrice globale dans une variable locale jamais relue
     * EN: the original copies here the translation of the global matrix into a local variable never reread */
    if (MC_fn_ucIsCharacterInMainCharacterList(hSO) && COL_g_bNoCollisionForCameras != 0)
        return;
    if (CAM_g_uwEngineMode == COL_C_uwEngineModeDemo) {
        DEMO_fn_vGetACompleteCharacterPosition(hSO);
    } else {
        p_st3dData = M_hEngineObject(hSO)->h_3dData;
        if (p_st3dData != NULL && !COL_fn_bAnimateAndReact(hSO, p_st3dData))
            return;
    }
    fn_vUpdateLight(hSO);
    if (COL_g_bNoCollisionForCameras != 0 && CAM_fn_bSuperObjectIsACamera(hSO)) {
        hMainChar = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode());
        p_stObject = M_hEngineObject(hSO);
        hSector = fn_h_SectInfoGetCurrentSector(M_hEngineObject(hMainChar)->h_SectInfo);
        fn_vSectInfoSetCurrentSector(p_stObject->h_SectInfo, hSector);
        fn_vInsertObjectInSectorList(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hSO)->h_SectInfo), hSO);
        return;
    }
    if (hSO->ulFlags & COL_C_ulSOFlagNoSectorTest)
        return;
    if (CAM_fn_bSuperObjectIsACamera(hSO) && M_stEngine.ucCameraMode == COL_C_ucCameraModeFollow &&
        (M_hEngineObject(hSO)->h_Cineinfo->hWork->uwDNMFlags & COL_C_uwDNMFlagNoSectorTest))
        return;
    if (M_hEngineObject(hSO)->h_Dynam != NULL) {
        p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);
        if (p_stDynamics != NULL) {
            if ((p_stDynamics->ulEndFlags & COL_C_ulDynamicsEndFlag2) && (p_stDynamics->ulFlags & COL_C_ulDynamicsEndFlag2))
                bTestSector = (ubiS8)p_stDynamics->m_cCollideCounter == 0;
            else
                bTestSector = 1;
        }
    }
    if (fn_bIsTransitionInProgress())
        return;
    if (!bTestSector)
        return;
    GAM_fn_vSectInfoTestChangeSectorForCharacter(hSO);
}
