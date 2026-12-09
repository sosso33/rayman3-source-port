/*
 * snd.h — module SND : interface C du moteur sonore (bibliothèque C++ « usnd » d'Ubisoft).
 * Les fonctions SND_fn_… délèguent à des singletons C++ (CLinkTypeActorCont, CLinkMicroCont,
 * CSoundSemaphoreCont…) ; leurs méthodes sont appelées sous leur nom décoré (nom C = nom d'origine), avec des
 * alias lisibles. Méthodes non statiques : `this` en premier paramètre.
 * Dispositions d'après les accès du code ; seuls les champs utilisés sont nommés.
 */
#ifndef R3_SND_H
#define R3_SND_H

#include "../platform/r3_base.h"

/* Référence d'événement sonore (_SND_tduRefEvt) : union d'un mot passée par valeur ; ici un pointeur vers la
 * description de l'événement (CEventResData), -1 et 0 valant « aucun ». Scalaire de la taille d'un pointeur
 * (32 bits dans l'original). */
typedef R3_uintptr_t SND_tduRefEvt;
#define SND_C_EventInvalid ((SND_tduRefEvt)-1)

/* Paramètres d'atténuation avec la distance (_RollOffParam) : 9 octets copiés champ par champ */
typedef struct SND_tdstRollOffParam {
    float xStartDistance;                     /* +0x00 supposé */
    float xEndDistance;                       /* +0x04 supposé */
    ubiU8 ucFlag;                             /* +0x08 supposé */
} SND_tdstRollOffParam;

/* Pointeur d'objet identifié (usnd::CIdObjPtr<T>) : objet partagé dont la donnée est à +0x0c */
typedef struct SND_tdstIdObj {
    ubiU8 aUnknown00[0x0c];
    void *pData;                              /* +0x0c CResData* */
} SND_tdstIdObj;

typedef struct SND_tdstIdObjPtr {
    SND_tdstIdObj *pObj;                      /* +0x00 */
} SND_tdstIdObjPtr;

/* Identifiant universel (usnd::CUUID) : deux mots */
typedef struct SND_tdstUUID {
    ubiU32 ulKind;                            /* +0x00 (1 : identifiant de bloc d'événement) */
    ubiU32 ulId;                              /* +0x04 */
} SND_tdstUUID;

/* Description d'un événement (usnd::CEventResData) */
typedef struct SND_tdstEventResData {
    ubiU8 aUnknown00[0x1c];
    float xSemaphore;                         /* +0x1c numéro de sémaphore (0 : aucun) */
    ubiU8 aUnknown20[0x08];
    ubiS32 lType;                             /* +0x28 type d'événement */
    SND_tdstIdObjPtr stResData;               /* +0x2c ressource jouée */
} SND_tdstEventResData;
R3_CHECK_OFFSET(SND_tdstEventResData, lType, 0x28);
R3_CHECK_OFFSET(SND_tdstEventResData, stResData, 0x2c);

/* Son en cours d'un acteur (CExtraEventActor), liste simplement chaînée */
typedef struct SND_tdstExtraEventActor {
    struct SND_tdstExtraEventActor *pNext;    /* +0x00 */
    ubiU8 aUnknown04[0x20];
    ubiS32 lPaused;                           /* +0x24 non nul : son suspendu (supposé) */
} SND_tdstExtraEventActor;
R3_CHECK_OFFSET(SND_tdstExtraEventActor, lPaused, 0x24);

/* Acteur sonore (CLinkActor) */
typedef struct SND_tdstLinkActor {
    ubiU8 aUnknown00[0x0c];
    SND_tdstExtraEventActor *pFirstExtraEvent; /* +0x0c */
    ubiU8 aUnknown10[0x64];
    struct SND_tdstLinkActor *pNext;          /* +0x74 */
} SND_tdstLinkActor;
R3_CHECK_OFFSET(SND_tdstLinkActor, pNext, 0x74);

/* Type d'acteur sonore (CLinkTypeActor) */
typedef struct SND_tdstLinkTypeActor {
    ubiU8 aUnknown00[0x74];
    SND_tdstLinkActor *pFirstActor;           /* +0x74 */
} SND_tdstLinkTypeActor;
R3_CHECK_OFFSET(SND_tdstLinkTypeActor, pFirstActor, 0x74);

/* Nœud d'arbre rouge-noir (usnd::stree) de la table des types d'acteurs */
typedef struct SND_tdstTreeNode {
    struct SND_tdstTreeNode *pLeft;           /* +0x00 */
    struct SND_tdstTreeNode *pParent;         /* +0x04 */
    struct SND_tdstTreeNode *pRight;          /* +0x08 */
    ubiU8 aUnknown0c[0x08];
    SND_tdstLinkTypeActor *pTypeActor;        /* +0x14 valeur de la paire (identifiant, type d'acteur) */
} SND_tdstTreeNode;
R3_CHECK_OFFSET(SND_tdstTreeNode, pTypeActor, 0x14);

/* En-tête de l'arbre : pLeft = premier nœud (le plus à gauche) ; l'en-tête sert de fin */
typedef struct SND_tdstTree {
    SND_tdstTreeNode *pLeftmost;              /* +0x00 */
} SND_tdstTree;

/* Conteneur des types d'acteurs (CLinkTypeActorCont), singleton */
typedef struct SND_tdstLinkTypeActorCont {
    SND_tdstTreeNode *pHeader;                /* +0x00 en-tête de l'arbre (fin de parcours) */
} SND_tdstLinkTypeActorCont;

/* Sémaphore sonore (CSoundSemaphore) */
typedef struct SND_tdstSoundSemaphore SND_tdstSoundSemaphore;

/* Actions de mfn_bExecuteActorType / mfn_bExecuteActorInTypeActorInstance */
#define SND_C_lActionStop 1
#define SND_C_lActionPause 2
#define SND_C_lActionResume 3
/* Identifiant « tous les types d'acteurs » */
#define SND_C_lAllTypes (-2)

/* Codes de retour de SND_fn_iTestInitSound / SND_fn_iDesInitSound */
#define SND_C_iSoundNotInitialized (-1)
#define SND_C_iSoundOk 3

/* État d'un son (SND_fn_s32GetSoundHandleState) */
#define SND_C_lSoundPlaying 0
#define SND_C_lSoundStopped 2
#define SND_C_lSoundUnknown 3

/* ---- fonctions d'autres modules pas encore recompilées (méthodes de la bibliothèque usnd) ---- */
/* Identifiant d'acteur sonore (lActorId) : adresse du super-objet émetteur, d'où R3_intptr_t */
SND_tdstLinkTypeActorCont *mfn_roGetInstance__18CLinkTypeActorContFv(void);
void mfn_vSetDefaultRolloff__18CLinkTypeActorContFPC13_RollOffParam(SND_tdstLinkTypeActorCont *pThis,
                                                                    const SND_tdstRollOffParam *p_stParam);
SND_tdstLinkTypeActor *mfn_poGetActorTypeFromId__18CLinkTypeActorContFl(SND_tdstLinkTypeActorCont *pThis,
                                                                        ubiS32 lTypeId);
ubiU8 mfn_bExecuteActorType__18CLinkTypeActorContFll(SND_tdstLinkTypeActorCont *pThis, ubiS32 lAction,
                                                     ubiS32 lTypeId);
ubiS32 mfn_s32AddActorType__18CLinkTypeActorContFlPC22_tdstAllRetObjectSound(SND_tdstLinkTypeActorCont *pThis,
                                                                              ubiS32 lTypeId, const void *p_stRet);
ubiU8 mfn_bSoundPlaying__14CLinkTypeActorFv(SND_tdstLinkTypeActor *pThis);
SND_tdstLinkActor *mfn_poGetActorFromIdInTypeActorInstance__14CLinkTypeActorFl(SND_tdstLinkTypeActor *pThis,
                                                                               R3_intptr_t lActorId);
ubiU8 mfn_bExecuteActorInTypeActorInstance__14CLinkTypeActorFll(SND_tdstLinkTypeActor *pThis, ubiS32 lAction,
                                                               R3_intptr_t lActorId);
ubiU8 fn_bIsSoundPlaying__16CExtraEventActorFl(SND_tdstExtraEventActor *pThis, ubiS32 lHandle);
ubiU8 fn_bIsSoundPlaying__16CExtraEventActorFPQ24usnd8CResData(SND_tdstExtraEventActor *pThis, void *pResData);

#define SND_LinkTypeActorCont_GetInstance mfn_roGetInstance__18CLinkTypeActorContFv
#define SND_LinkTypeActorCont_SetDefaultRollOff mfn_vSetDefaultRolloff__18CLinkTypeActorContFPC13_RollOffParam
#define SND_LinkTypeActorCont_GetActorType mfn_poGetActorTypeFromId__18CLinkTypeActorContFl
#define SND_LinkTypeActorCont_Execute mfn_bExecuteActorType__18CLinkTypeActorContFll
#define SND_LinkTypeActorCont_AddActorType mfn_s32AddActorType__18CLinkTypeActorContFlPC22_tdstAllRetObjectSound
#define SND_LinkTypeActor_IsPlaying mfn_bSoundPlaying__14CLinkTypeActorFv
#define SND_LinkTypeActor_GetActor mfn_poGetActorFromIdInTypeActorInstance__14CLinkTypeActorFl
#define SND_LinkTypeActor_ExecuteActor mfn_bExecuteActorInTypeActorInstance__14CLinkTypeActorFll
#define SND_ExtraEventActor_IsHandlePlaying fn_bIsSoundPlaying__16CExtraEventActorFl
#define SND_ExtraEventActor_IsResPlaying fn_bIsSoundPlaying__16CExtraEventActorFPQ24usnd8CResData

void *mfn_roGetInstance__14CLinkMicroContFv(void);
ubiU8 mfn_bSetMicroInterface__14CLinkMicroContFPC21_tdstAllRetMicroSound(void *pThis, const void *p_stRet);
ubiU8 mfn_bRemoveMicroInstance__14CLinkMicroContFl(void *pThis, ubiS32 lMicro);
ubiS32 mfn_s32AddMicroInstance__14CLinkMicroContFv(void *pThis);
#define SND_LinkMicroCont_GetInstance mfn_roGetInstance__14CLinkMicroContFv
#define SND_LinkMicroCont_SetInterface mfn_bSetMicroInterface__14CLinkMicroContFPC21_tdstAllRetMicroSound
#define SND_LinkMicroCont_RemoveMicro mfn_bRemoveMicroInstance__14CLinkMicroContFl
#define SND_LinkMicroCont_AddMicro mfn_s32AddMicroInstance__14CLinkMicroContFv

void *mfn_roGetInstance__19CSoundSemaphoreContFv(void);
SND_tdstSoundSemaphore *mfn_poAddSoundSemaphore__19CSoundSemaphoreContFll(void *pThis, ubiS32 lId, ubiS32 lMax);
ubiU8 mfn_bRemoveSoundSemaphore__19CSoundSemaphoreContFl(void *pThis, ubiS32 lId);
void mfn_vDelete__19CSoundSemaphoreContFv(void *pThis);
#define SND_SemaphoreCont_GetInstance mfn_roGetInstance__19CSoundSemaphoreContFv
#define SND_SemaphoreCont_Add mfn_poAddSoundSemaphore__19CSoundSemaphoreContFll
#define SND_SemaphoreCont_Remove mfn_bRemoveSoundSemaphore__19CSoundSemaphoreContFl
#define SND_SemaphoreCont_DeleteAll mfn_vDelete__19CSoundSemaphoreContFv

void *fs_roGetInst__Q24usnd12CIdObjPtrMgrFv(void);
void *f_poGetIdObj__Q24usnd12CIdObjPtrMgrFRCQ24usnd5CUUID(void *pThis, const SND_tdstUUID *p_stId);
void fv_FlushCache__Q24usnd12CIdObjLoaderFv(void *pThis);
void f_vClearIndex__Q24usnd12CIdObjLoaderFv(void *pThis);
void fs_vDesInit__Q24usnd12CL2PCCoreMgrFv(void);
void fs_vUpdate__Q24usnd12CL2PCCoreMgrFv(void);
void *fs_roGetInst__Q24usnd13CMicroManagerFv(void);
void fs_vSetPanOn__Q24usnd13CMicroManagerFb(ubiU8 bOn);
void fs_vEmpty__13PostponedPlayFv(void);

ubiU8 fn_bGetVolumeLineModifierString(ubiS32 lLine, char *szName, ubiS32 lSize);
ubiS32 fn_s32GetVolumeModifier(const char *szName);
ubiU8 fn_bSetVolumeModifier(const char *szName, ubiS32 lVolume);
ubiU8 fn_bCreateVolumeModifier(const char *szName, float xVolume);
ubiS32 fs_uGetOldVolume__6JingleFll(ubiS32 lModifier, ubiS32 lLine);
ubiS32 fs_uGetVolume__6JingleFll(ubiS32 lVolume, ubiS32 lLine);

void SND_fn_vSynchroSound(void);
void SND_fn_vScanActor(void);

/* ---- fonctions du module ---- */
ubiS32 SND_fn_iTestInitSound(void);
void SND_fn_vClearLastTheme(void);
void SND_fn_vKillAllObjectTypeSound(ubiS32 lTypeId);

#endif
