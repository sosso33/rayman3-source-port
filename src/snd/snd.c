/*
 * snd.c — module SND : interface C du moteur sonore (délégation aux singletons de la bibliothèque usnd).
 * Globales : src/snd/globals.tsv.
 * EN: snd.c — SND module: C interface of the sound engine (delegation to the singletons of the usnd library).
 * Globals: src/snd/globals.tsv.
 */
#include "snd.h"

extern SND_tdstRollOffParam SND_g_stDefaultRollOff;
extern ubiU8 SND_g_bSoundInitialized;
extern ubiU8 SND_g_stIdObjLoader[];          /* usnd::CIdObjLoader (objet opaque)
                                              * EN: usnd::CIdObjLoader (opaque object) */
extern ubiS32 SND_g_iNearestMicro;
extern ubiS32 SND_g_bStereoSound;
extern ubiS8 SND_g_cLastMarker;
extern SND_tdstTreeNode SND_g_stTreeNilNode;  /* nœud sentinelle « nil » des arbres usnd::stree
                                               * EN: "nil" sentinel node of the usnd::stree trees */
extern ubiS32 SND_g_lCurrentSoundHandle;
extern SND_tduRefEvt SND_g_hSavedTheme;
extern SND_tduRefEvt SND_g_hCurrentTheme;
extern ubiS32 SND_g_lPauseCount;
extern ubiS32 SND_g_lSynchroLoop;
extern ubiS32 SND_g_iSwitchMaterial;
extern ubiS32 SND_g_iNbMusicMarkerSlots;
extern void *SND_g_p_stMusicMarkerSlots;
extern ubiS32 SND_g_lNextVolumeLine;

/* Marqueur musical « aucun » | EN: "None" music marker */
#define SND_C_cNoMarker 42
/* Taille du nom d'une ligne de volume | EN: Size of the name of a volume line */
#define SND_C_lVolumeLineNameSize 256
/* Tours de synchronisation pour vider les sons | EN: Synchronization rounds to flush the sounds */
#define SND_C_lNbSynchroLoops 5

/* usnd::CIdObjPtr<CResData>::operator CResData* (0x1e3ec0, petite fonction en ligne)
 * EN: usnd::CIdObjPtr<CResData>::operator CResData* (0x1e3ec0, small inline function) */
static void *SND_fn_pGetResData(SND_tdstIdObjPtr *p_stPtr)
{
    SND_tdstIdObj *pObj = p_stPtr->pObj;

    return pObj != NULL ? pObj->pData : NULL;
}

/* Nœud suivant d'un arbre rouge-noir (parcours dans l'ordre, sentinelle nil = SND_g_stTreeNilNode)
 * EN: Next node of a red-black tree (in-order traversal, nil sentinel = SND_g_stTreeNilNode) */
static SND_tdstTreeNode *SND_fn_pNextTreeNode(SND_tdstTreeNode *pNode)
{
    SND_tdstTreeNode *pNext = pNode->pRight;

    if (pNext != &SND_g_stTreeNilNode) {
        while (pNext->pLeft != &SND_g_stTreeNilNode)
            pNext = pNext->pLeft;
        return pNext;
    }
    pNext = pNode->pParent;
    while (pNode == pNext->pRight) {
        pNode = pNext;
        pNext = pNext->pParent;
    }
    if (pNode->pRight != pNext)
        pNode = pNext;
    return pNode;
}

/* 0x1db490 : fixe l'atténuation par défaut | EN: sets the default attenuation */
void SND_fn_vSetDefaultRollOff(const SND_tdstRollOffParam *p_stParam)
{
    SND_LinkTypeActorCont_SetDefaultRollOff(SND_LinkTypeActorCont_GetInstance(), p_stParam);
}

/* 0x1db510 : lit l'atténuation par défaut (le singleton est seulement touché)
 * EN: reads the default attenuation (the singleton is only touched) */
void SND_fn_vGetDefaultRollOff(SND_tdstRollOffParam *p_stParam)
{
    SND_LinkTypeActorCont_GetInstance();
    R3_CopyWord(&p_stParam->xStartDistance, &SND_g_stDefaultRollOff.xStartDistance);
    R3_CopyWord(&p_stParam->xEndDistance, &SND_g_stDefaultRollOff.xEndDistance);
    p_stParam->ucFlag = SND_g_stDefaultRollOff.ucFlag;
}

/* 0x1db5a0 : arrête le moteur sonore | EN: stops the sound engine */
ubiS32 SND_fn_iDesInitSound(void)
{
    fs_vDesInit__Q24usnd12CL2PCCoreMgrFv();
    return SND_C_iSoundOk;
}

/* 0x1db5f0 : le son est-il initialisé ? | EN: is the sound initialized? */
ubiS32 SND_fn_iTestInitSound(void)
{
    if (SND_g_bSoundInitialized == 0)
        return SND_C_iSoundNotInitialized;
    return SND_C_iSoundOk;
}

/* 0x1db8c0 : bloc d'événements d'identifiant donné | EN: event block of given identifier */
void *SND_fn_pstGetBlockEventFromId(ubiU32 ulId)
{
    SND_tdstUUID stId;

    stId.ulId = ulId;
    stId.ulKind = 1;
    return f_poGetIdObj__Q24usnd12CIdObjPtrMgrFRCQ24usnd5CUUID(fs_roGetInst__Q24usnd12CIdObjPtrMgrFv(), &stId);
}

/* 0x1dfe70 : vide le cache et l'index du chargeur de données sonores
 * EN: empties the cache and the index of the sound data loader */
ACP_tdxBool SND_fn_bDesInitDataLoadSnd(void)
{
    fv_FlushCache__Q24usnd12CIdObjLoaderFv(SND_g_stIdObjLoader);
    f_vClearIndex__Q24usnd12CIdObjLoaderFv(SND_g_stIdObjLoader);
    return 1;
}

/* 0x1e27c0 */
void SND_fn_vSetNearestMicro(ubiS32 iMicro)
{
    SND_g_iNearestMicro = iMicro;
}

/* 0x1e2800 : un son d'un type d'acteur est-il en cours ? | EN: is a sound of an actor type playing? */
ACP_tdxBool SND_fn_bIsTypePlayingSound(ubiS32 lTypeId)
{
    SND_tdstLinkTypeActor *pType = SND_LinkTypeActorCont_GetActorType(SND_LinkTypeActorCont_GetInstance(), lTypeId);

    return SND_LinkTypeActor_IsPlaying(pType);
}

/* 0x1e2870 : non géré par cette version | EN: not handled by this version */
void *SND_fn_pstGetLastEventForObjectTypeSound(ubiS32 lTypeId)
{
    (void)lTypeId;
    return NULL;
}

/* 0x1e2900 */
ACP_tdxBool SND_fn_bGetStereoSound(void)
{
    return (ACP_tdxBool)SND_g_bStereoSound;
}

/* 0x1e2940 : panoramique actif si iPan vaut 1 | EN: panning active if iPan is 1 */
void SND_fn_vSetPan(ubiS32 iPan)
{
    fs_roGetInst__Q24usnd13CMicroManagerFv();
    fs_vSetPanOn__Q24usnd13CMicroManagerFb(iPan == 1);
}

/* 0x1e2cd0 */
void SND_fn_vResetLastMarker(void)
{
    SND_g_cLastMarker = SND_C_cNoMarker;
}

/* 0x1e2d10 */
ubiS32 SND_fn_s32GetLastMarker(void)
{
    return SND_g_cLastMarker;
}

/* 0x1e2d90 : la ressource de l'événement est-elle jouée par un acteur quelconque ?
 * EN: is the event's resource being played by any actor? */
ACP_tdxBool SND_fn_bIsSoundPlaying(SND_tduRefEvt hEvent)
{
#ifdef R3_NATIVE
    /* en natif, la référence désigne l'événement de la colle (port/glue/snd.c), pas une structure usnd en place
     * EN: in native, the reference designates the glue's event (port/glue/snd.c), not a usnd structure in place */
    SND_tdstEventResData *R3_SND_pstEventFromRef(R3_uintptr_t ulRef);
    SND_tdstEventResData *p_stEvent = R3_SND_pstEventFromRef(hEvent);
#else
    SND_tdstEventResData *p_stEvent = (SND_tdstEventResData *)hEvent;
#endif
    SND_tdstLinkTypeActorCont *pCont;
    SND_tdstTreeNode *pNode;
    SND_tdstLinkActor *pActor;
    SND_tdstExtraEventActor *pExtra;
    void *pResData;

    if (hEvent == SND_C_EventInvalid || hEvent == 0)
        return 0;
#ifdef R3_NATIVE
    if (p_stEvent == NULL)
        return 0;
#endif
    pResData = SND_fn_pGetResData(&p_stEvent->stResData);
    if (pResData == NULL)
        return 0;
    pCont = SND_LinkTypeActorCont_GetInstance();
    for (pNode = pCont->pHeader->pLeft; pNode != pCont->pHeader; pNode = SND_fn_pNextTreeNode(pNode))
        for (pActor = pNode->pTypeActor->pFirstActor; pActor != NULL; pActor = pActor->pNext)
            for (pExtra = pActor->pFirstExtraEvent; pExtra != NULL; pExtra = pExtra->pNext)
                if (SND_ExtraEventActor_IsResPlaying(pExtra, pResData))
                    return 1;
    return 0;
}

/* 0x1e2ef0 : état du son lHandle de l'acteur lActorId du type lTypeId
 * EN: state of sound lHandle of actor lActorId of type lTypeId */
ubiS32 SND_fn_s32GetSoundHandleState(R3_intptr_t lActorId, ubiS32 lTypeId, ubiS32 lHandle)
{
    SND_tdstLinkTypeActor *pType;
    SND_tdstLinkActor *pActor;
    SND_tdstExtraEventActor *pExtra;
    ubiS32 lState;

    if (lHandle == -2)
        return -1;
    pType = SND_LinkTypeActorCont_GetActorType(SND_LinkTypeActorCont_GetInstance(), lTypeId);
    if (pType == NULL)
        return SND_C_lSoundUnknown;
    pActor = SND_LinkTypeActor_GetActor(pType, lActorId);
    if (pActor == NULL)
        return SND_C_lSoundUnknown;
    lState = SND_C_lSoundStopped;
    for (pExtra = pActor->pFirstExtraEvent; pExtra != NULL && lState == SND_C_lSoundStopped; pExtra = pExtra->pNext)
        if (pExtra->lPaused == 0 && SND_ExtraEventActor_IsHandlePlaying(pExtra, lHandle))
            lState = SND_C_lSoundPlaying;
    return lState;
}

/* 0x1e42c0 : suspend puis arrête tous les sons d'un type d'acteur
 * EN: suspends then stops all the sounds of an actor type */
void SND_fn_vKillAllObjectTypeSound(ubiS32 lTypeId)
{
    SND_LinkTypeActorCont_Execute(SND_LinkTypeActorCont_GetInstance(), SND_C_lActionPause, lTypeId);
    SND_LinkTypeActorCont_Execute(SND_LinkTypeActorCont_GetInstance(), SND_C_lActionStop, lTypeId);
}

/* 0x1e34d0 */
ACP_tdxBool SND_fn_bRemoveSemaphoreSound(ubiS32 lId)
{
    ACP_tdxBool bRemoved = 0;

    if (SND_SemaphoreCont_Remove(SND_SemaphoreCont_GetInstance(), lId))
        bRemoved = 1;
    return bRemoved;
}

/* 0x1e3560 : crée un sémaphore (lMax sons simultanés) ; renvoie son identifiant ou -3
 * EN: creates a semaphore (lMax simultaneous sounds); returns its identifier or -3 */
ubiS32 SND_fn_s32AddSemaphoreSound(ubiS32 lId, ubiS32 lMax)
{
    ubiS32 lResult = -3;

    if (SND_SemaphoreCont_Add(SND_SemaphoreCont_GetInstance(), lId, lMax) != NULL)
        lResult = lId;
    return lResult;
}

/* 0x1e3600 */
ubiS32 SND_fn_hGetCurrentSoundHandle(void)
{
    return SND_g_lCurrentSoundHandle;
}

/* 0x1e3640 */
void SND_fn_vClearLastTheme(void)
{
    SND_g_hCurrentTheme = 0;
    SND_g_hSavedTheme = 0;
}

/* 0x1e3690 : rend (et oublie) le thème musical sauvegardé | EN: returns (and forgets) the saved music theme */
ACP_tdxBool SND_fn_bGetLastTheme(SND_tduRefEvt *p_hTheme)
{
    ACP_tdxBool bFound = 0;

    if (SND_g_hSavedTheme != 0 && p_hTheme != NULL) {
        bFound = 1;
        *p_hTheme = SND_g_hSavedTheme;
        SND_g_hCurrentTheme = 0;
        SND_g_hSavedTheme = 0;
    }
    return bFound;
}

/* 0x1e3fb0 : arrête tous les sons des objets et remet le moteur à zéro
 * EN: stops all the sounds of objects and resets the engine */
void SND_fn_vKillAllObjectSound(void)
{
    fs_vEmpty__13PostponedPlayFv();
    SND_fn_vSynchroSound();
    if (SND_g_lPauseCount == 0) {
        SND_LinkTypeActorCont_Execute(SND_LinkTypeActorCont_GetInstance(), SND_C_lActionPause, SND_C_lAllTypes);
        if (SND_fn_iTestInitSound() == SND_C_iSoundOk)
            fs_vUpdate__Q24usnd12CL2PCCoreMgrFv();
    }
    SND_g_lPauseCount++;
    SND_LinkTypeActorCont_Execute(SND_LinkTypeActorCont_GetInstance(), SND_C_lActionPause, SND_C_lAllTypes);
    SND_LinkTypeActorCont_Execute(SND_LinkTypeActorCont_GetInstance(), SND_C_lActionStop, SND_C_lAllTypes);
    /* le compteur de boucle est une globale | EN: the loop counter is a global */
    for (SND_g_lSynchroLoop = 0; SND_g_lSynchroLoop < SND_C_lNbSynchroLoops; SND_g_lSynchroLoop++) {
        SND_fn_vSynchroSound();
        SND_fn_vSynchroSound();
    }
    SND_SemaphoreCont_DeleteAll(SND_SemaphoreCont_GetInstance());
    SND_fn_vScanActor();
    SND_fn_vClearLastTheme();
    SND_g_lPauseCount = 0;
}

/* 0x1e40c0 : reprend les sons quand le compteur de pauses retombe à zéro
 * EN: resumes the sounds when the pause counter falls back to zero */
void SND_fn_vResumeSound(void)
{
    ubiS32 lCount = (ubiS32)((ubiU32)SND_g_lPauseCount - 1u);   /* sans débordement signé (indéfini en C)
                                                                 * EN: without signed overflow (undefined in C) */

    SND_g_lPauseCount = lCount;
    if (lCount > 0)
        return;
    SND_g_lPauseCount = 0;
    SND_LinkTypeActorCont_Execute(SND_LinkTypeActorCont_GetInstance(), SND_C_lActionResume, SND_C_lAllTypes);
    if (SND_fn_iTestInitSound() == SND_C_iSoundOk)
        fs_vUpdate__Q24usnd12CL2PCCoreMgrFv();
}

/* 0x1e4150 : suspend tous les sons (pauses imbriquées comptées) | EN: suspends all sounds (nested pauses counted) */
void SND_fn_vPauseSound(void)
{
    if (SND_g_lPauseCount == 0) {
        SND_LinkTypeActorCont_Execute(SND_LinkTypeActorCont_GetInstance(), SND_C_lActionPause, SND_C_lAllTypes);
        if (SND_fn_iTestInitSound() == SND_C_iSoundOk)
            fs_vUpdate__Q24usnd12CL2PCCoreMgrFv();
    }
    SND_g_lPauseCount++;
}

/* 0x1e41e0 */
void SND_fn_vResumeAllObjectTypeSound(ubiS32 lTypeId)
{
    SND_LinkTypeActorCont_Execute(SND_LinkTypeActorCont_GetInstance(), SND_C_lActionResume, lTypeId);
}

/* 0x1e4250 */
void SND_fn_vPauseAllObjectTypeSound(ubiS32 lTypeId)
{
    SND_LinkTypeActorCont_Execute(SND_LinkTypeActorCont_GetInstance(), SND_C_lActionPause, lTypeId);
}

/* 0x1e4340 : arrête les sons de l'acteur lActorId du type lTypeId
 * EN: stops the sounds of actor lActorId of type lTypeId */
void SND_fn_vKillObjectSound2(R3_intptr_t lActorId, ubiS32 lTypeId)
{
    SND_tdstLinkTypeActor *pType = SND_LinkTypeActorCont_GetActorType(SND_LinkTypeActorCont_GetInstance(), lTypeId);

    if (pType != NULL)
        SND_LinkTypeActor_ExecuteActor(pType, SND_C_lActionStop, lActorId);
}

/* 0x1e44e0 : déclare un type d'objet sonore et ses fonctions de rappel
 * EN: declares a sound object type and its callback functions */
ubiS32 SND_fn_lAddObjectTypeSound2(const void *p_stRetObjectSound, ubiS32 lTypeId)
{
    return SND_LinkTypeActorCont_AddActorType(SND_LinkTypeActorCont_GetInstance(), lTypeId, p_stRetObjectSound);
}

/* 0x1e5090 */
void SND_fn_vSetSwitchMaterial(ubiS32 iSwitch)
{
    SND_g_iSwitchMaterial = iSwitch;
}

/* 0x1e65b0 : l'original ne touche pas r3, qui garde l'argument : on le renvoie
 * EN: the original does not touch r3, which keeps the argument: it is returned */
ubiS32 SND_fn_iSetNbMusicMarkerSlots(ubiS32 iNb)
{
    SND_g_iNbMusicMarkerSlots = iNb;
    return iNb;
}

/* 0x1e65f0 : l'original ne touche pas r3, qui garde l'argument : on le renvoie
 * EN: the original does not touch r3, which keeps the argument: it is returned */
void *SND_fn_p_stSetMusicMarkerSlots(void *p_stSlots)
{
    SND_g_p_stMusicMarkerSlots = p_stSlots;
    return p_stSlots;
}

/* 0x1e6650 */
ubiS32 SND_fn_iGetNbMusicMarkerSlots(void)
{
    return SND_g_iNbMusicMarkerSlots;
}

/* 0x1e6690 */
void *SND_fn_p_stGetMusicMarkerSlots(void)
{
    return SND_g_p_stMusicMarkerSlots;
}

/* 0x1f31f0 */
void SND_fn_vSetRetMicroSound(const void *p_stRetMicroSound)
{
    SND_LinkMicroCont_SetInterface(SND_LinkMicroCont_GetInstance(), p_stRetMicroSound);
}

/* 0x1f3270 */
void SND_fn_vDestroyMicroSound(ubiS32 lMicro)
{
    SND_LinkMicroCont_RemoveMicro(SND_LinkMicroCont_GetInstance(), lMicro);
}

/* 0x1f32e0 */
ubiS32 SND_fn_lCreateMicroSound(void)
{
    return SND_LinkMicroCont_AddMicro(SND_LinkMicroCont_GetInstance());
}

/* 0x1f3ab0 : volume précédent de la ligne de volume lLine (-1 si elle n'existe pas)
 * EN: previous volume of volume line lLine (-1 if it does not exist) */
ubiS32 SND_fn_s32GetVolumeLineSound(ubiS32 lLine)
{
    char szName[SND_C_lVolumeLineNameSize];
    ubiS32 lVolume = -1;

    if (fn_bGetVolumeLineModifierString(lLine, szName, SND_C_lVolumeLineNameSize))
        lVolume = fs_uGetOldVolume__6JingleFll(fn_s32GetVolumeModifier(szName), lLine);
    return lVolume;
}

/* 0x1f3b50 : règle le volume de la ligne lLine | EN: sets the volume of line lLine */
void SND_fn_vSetVolumeLineSound(ubiS32 lLine, ubiS32 lVolume)
{
    char szName[SND_C_lVolumeLineNameSize];

    if (fn_bGetVolumeLineModifierString(lLine, szName, SND_C_lVolumeLineNameSize))
        fn_bSetVolumeModifier(szName, fs_uGetVolume__6JingleFll(lVolume, lLine));
}

/* 0x1f3bf0 : crée une nouvelle ligne de volume ; renvoie son numéro ou -1
 * EN: creates a new volume line; returns its number or -1 */
ubiS32 SND_fn_s32AddVolumeLineSound(void)
{
    char szName[SND_C_lVolumeLineNameSize];
    ubiS32 lLine = -1;

    if (fn_bGetVolumeLineModifierString(SND_g_lNextVolumeLine, szName, SND_C_lVolumeLineNameSize)
        && fn_bCreateVolumeModifier(szName, 0.0f)) {
        lLine = SND_g_lNextVolumeLine;
        SND_g_lNextVolumeLine = lLine + 1;
    }
    return lLine;
}

/* ---- lot jeu ---- | EN: ---- game batch ---- */
#include "../platform/r3_port.h"


/* 0x1e1310 — répertoire courant des sons : toujours « . » | EN: current directory of sounds: always "." */
ACP_tdxBool SND_fn_bGetCurrentDirectory(char *szDirectory, ubiS32 lSize)
{
    strncpy(szDirectory, ".", (R3_size_t)lSize);
    return 1;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 SND_g_bSoundInitialized;   /* données+0x271f2c */
ubiS32 SND_g_bStereoSound = 1;   /* données+0x127ac */
ubiS8 SND_g_cLastMarker = 42;   /* données+0x127b8 */
SND_tduRefEvt SND_g_hCurrentTheme;   /* données+0x27201c */
SND_tduRefEvt SND_g_hSavedTheme;   /* données+0x272018 */
ubiS32 SND_g_iNbMusicMarkerSlots;   /* données+0x272620 */
ubiS32 SND_g_iNearestMicro = 1;   /* données+0x45e0 */
ubiS32 SND_g_iSwitchMaterial = -1;   /* données+0x127b4 */
ubiS32 SND_g_lCurrentSoundHandle = -2;   /* données+0x45d8 */
ubiS32 SND_g_lNextVolumeLine;   /* données+0x4608 */
ubiS32 SND_g_lPauseCount;   /* données+0x272044 */
ubiS32 SND_g_lSynchroLoop;   /* données+0x272628 */
void *SND_g_p_stMusicMarkerSlots;   /* données+0x272624 */
SND_tdstRollOffParam SND_g_stDefaultRollOff;   /* données+0x272820 */
ubiU8 SND_g_stIdObjLoader[64];   /* données+0x271e10 */
SND_tdstTreeNode SND_g_stTreeNilNode = {0, 0, 0, {0, 0, 0, 1, 0, 0, 0, 12}, 0 /* données+0x18e70 : cible sans nom */};   /* données+0x1b6d0 */
#endif /* R3_NATIVE */
