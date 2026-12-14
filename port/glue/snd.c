/*
 * port/glue/snd.c — la couche usnd vue par le jeu, au-dessus de la couche de son du portage (port/sound/r3_sound.h).
 *
 * Décision du projet : le moteur de son d'Ubisoft (usnd, C++ du portage Mac) n'est pas décompilé ; on en garde
 * l'interface. Ce fichier définit les 53 fonctions SND_… et méthodes C++ que le code de src/ appelle sans les
 * écrire (catalogue, comportements à préserver et écarts : docs/son_usnd.md).
 *
 * Compilé côté jeu (en-têtes de src/, R3_NATIVE) : les objets que src/snd/snd.c parcourt eux-mêmes sont bien
 * formés aux places qu'il lit (src/snd/snd.h) :
 *   - conteneur des types d'acteurs : arbre usnd::stree (en-tête, sentinelle SND_g_stTreeNilNode, nœuds triés par
 *     identifiant, type à pTypeActor) ; ici une chaîne à droite, que le parcours de snd.c accepte ;
 *   - type → acteurs (pFirstActor, pNext) → canaux (CExtraEventActor : pFirstExtraEvent, pNext, et en +0x24 le
 *     type de l'événement du canal, nommé lPaused dans snd.h : voir docs/son_usnd.md) ;
 *   - événements (CEventResData) : xSemaphore, lType, stResData → objet → ressource.
 * Ce qui relève du son lui-même (banques, voix, volumes en dB, positions, auditeurs) passe par r3_sound.h.
 *
 * Pas d'en-tête de la bibliothèque C de l'hôte : src/platform/r3_port.h déclare ce que le jeu emploie.
 */
#include "../../src/snd/snd.h"
#include "../../src/platform/r3_port.h"
#include "../../src/main/cstring_v11.h"
#include "../../src/vid/vid.h"
#include "../sound/r3_sound.h"
#include "../sys/r3_sys.h"

#define R3SND_OFFSETOF(T, f) __builtin_offsetof(T, f)
#define R3SND_CONTAINER(p, T, f) ((T *)(void *)((char *)(p) - R3SND_OFFSETOF(T, f)))

/* ---- Données du jeu ---- */
extern SND_tdstRollOffParam SND_g_stDefaultRollOff;
extern ubiU8 SND_g_bSoundInitialized;
extern ubiS32 SND_g_lCurrentSoundHandle;
extern SND_tduRefEvt SND_g_hSavedTheme;
extern SND_tduRefEvt SND_g_hCurrentTheme;
extern ubiS8 SND_g_cLastMarker;
extern SND_tdstTreeNode SND_g_stTreeNilNode;
extern ubiS32 SND_g_iNbMusicMarkerSlots;
extern void *SND_g_p_stMusicMarkerSlots;
extern ubiS32 SND_g_iNearestMicro;
extern ubiS32 SND_g_lObjectTypeAmbiance;
extern MTH_tdxReal SND_g_a_xIntToDecibel[128];
extern ubiS32 GAM_g_lSoundLineSound, GAM_g_lSoundLineVoice, GAM_g_lSoundLineMusic, GAM_g_lSoundLineAmbiance,
    GAM_g_lSoundLineMenu;

/* GAM_tdstOptions (src/gam/gam_options.c, vue partielle) */
typedef struct r3snd_tdstOptions {
    ubiU8 aUnknown00[0x10];
    ubiS32 lSoundVolume;                      /* +0x10 */
    ubiS32 lVoiceVolume;                      /* +0x14 */
    ubiS32 lMusicVolume;                      /* +0x18 */
    ubiS32 lAmbianceVolume;                   /* +0x1c */
    ubiS32 lMenuVolume;                       /* +0x20 */
} r3snd_tdstOptions;
extern r3snd_tdstOptions GAM_g_stOptions;

ubiS32 SND_fn_s32GetSoundHandleState(R3_intptr_t lActorId, ubiS32 lTypeId, ubiS32 lHandle);
ubiS32 SND_fn_s32GetVolumeLineSound(ubiS32 lLine);
void SND_fn_vSetVolumeLineSound(ubiS32 lLine, ubiS32 lVolume);
void VID_fn_vSetVideoSoundVolume(ubiU32 ulVolume);

/* Valeurs de l'original */
#define R3SND_C_lFirstHandle 2                /* compteur des poignées de sons (TOC 0x45dc) */
#define R3SND_C_lFirstMicroCounter 1          /* compteur des micros (TOC 0x45e8) : premier micro = 2 */
#define R3SND_C_lNoHandle (-2)
#define R3SND_C_lNoObject (-1)
#define R3SND_C_lAll (-2)                     /* tous les types / tous les acteurs */
#define R3SND_C_lMaxVolume 127
#define R3SND_C_xJingleAttenuation 0.5f       /* données+0x128e8 : ligne d'un jingle réduite de moitié */
#define R3SND_C_lNbObjectCallbacks 15
#define R3SND_C_lNbMicroCallbacks 17
#define R3SND_C_lMicroFilterCallback 12       /* RetMicroSonoreFILTRE : non recopiée par l'original */
#define R3SND_C_lModifierNameSize 256

/* ===================================================================================================== *
 * Verrous : section du module (essai sans attente, comme usnd_uiTryToEnterCritSect) et verrou « STL »
 * ===================================================================================================== */

/* Le fil de transition fait une image pendant que le fil principal est suspendu, peut-être au milieu d'un appel
 * au son : l'original n'attend jamais la section du module (requête refusée, image de synchronisation sautée). */
static ubiU32 r3snd_ulOwner;
static ubiS32 r3snd_lDepth;

static ubiU32 r3snd_ulThreadKey(void)
{
    return R3SYS_ThreadCurrentId() | 0x80000000u;   /* jamais nul */
}

static int r3snd_bTryEnter(void)
{
    ubiU32 ulMe = r3snd_ulThreadKey();
    ubiU32 ulFree = 0;

    if (__atomic_load_n(&r3snd_ulOwner, __ATOMIC_ACQUIRE) == ulMe) {
        r3snd_lDepth++;
        return 1;
    }
    if (!__atomic_compare_exchange_n(&r3snd_ulOwner, &ulFree, ulMe, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED))
        return 0;
    r3snd_lDepth = 1;
    return 1;
}

static void r3snd_vLeave(void)
{
    if (--r3snd_lDepth == 0)
        __atomic_store_n(&r3snd_ulOwner, 0u, __ATOMIC_RELEASE);
}

static R3SYS_Mutex *r3snd_p_stStlMutex;

/* 0x1e2530 : verrou des conteneurs de la bibliothèque (pris par le fil de transition autour de la suspension du
 * fil principal) */
void usnd_vLockSTL(void)
{
    if (r3snd_p_stStlMutex == NULL)
        r3snd_p_stStlMutex = R3SYS_MutexCreate(1);
    R3SYS_MutexLock(r3snd_p_stStlMutex);
}

/* 0x1e24d0 */
void usnd_vUnlockSTL(void)
{
    if (r3snd_p_stStlMutex != NULL)
        R3SYS_MutexUnlock(r3snd_p_stStlMutex);
}

/* ===================================================================================================== *
 * Événements et ressources (CIdObjPtrMgr, CEventResData, CResData)
 * ===================================================================================================== */

typedef struct r3snd_tdstRes {
    ubiU32 ulResId;
    struct r3snd_tdstRes *p_stNext;
} r3snd_tdstRes;

typedef struct r3snd_tdstEvent {
    SND_tdstEventResData stData;              /* vu par le jeu (SND_tduRefEvt) : en tête */
    SND_tdstIdObj stResObj;                   /* stData.stResData.pObj → ici ; pData → r3snd_tdstRes */
    ubiU32 ulId;
    R3SND_EventInfo stInfo;
    struct r3snd_tdstEvent *p_stNextById;
    struct r3snd_tdstEvent *p_stNextByRef;
} r3snd_tdstEvent;

#define R3SND_C_ulNbBuckets 1024u
static r3snd_tdstEvent *r3snd_a_p_stEventsById[R3SND_C_ulNbBuckets];
static r3snd_tdstEvent *r3snd_a_p_stEventsByRef[R3SND_C_ulNbBuckets];
static r3snd_tdstRes *r3snd_p_stFirstRes;

/* Une référence d'événement est rangée par le jeu sur 32 bits (SND_tduRefEvt, emplacements des données, valeurs
 * de l'IA) et passée tantôt comme pointeur, tantôt comme entier : seuls les 32 bits bas sont sûrs. */
static ubiU32 r3snd_ulRefBucket(uintptr_t ulRef)
{
    return ((ubiU32)ulRef >> 4) & (R3SND_C_ulNbBuckets - 1u);
}

static r3snd_tdstEvent *r3snd_p_stEventFromRef(uintptr_t ulRef)
{
    r3snd_tdstEvent *p_stEvent;
    r3snd_tdstEvent *p_stLow = NULL;

    if ((ubiU32)ulRef == 0 || (ubiU32)ulRef == (ubiU32)SND_C_EventInvalid)
        return NULL;
    for (p_stEvent = r3snd_a_p_stEventsByRef[r3snd_ulRefBucket(ulRef)]; p_stEvent != NULL;
         p_stEvent = p_stEvent->p_stNextByRef) {
        if ((uintptr_t)p_stEvent == ulRef)
            return p_stEvent;
        if ((ubiU32)(uintptr_t)p_stEvent == (ubiU32)ulRef)
            p_stLow = p_stEvent;
    }
    return p_stLow;
}

/* Pour le portage natif : événement désigné par une référence de 32 bits (SND_tduRefEvt) ou un pointeur entier ;
 * NULL si inconnu. À employer par src/snd/snd.c (SND_fn_bIsSoundPlaying, sous R3_NATIVE) au lieu de convertir la
 * référence en pointeur : voir docs/son_usnd.md, « Portage 64 bits ». */
SND_tdstEventResData *R3_SND_pstEventFromRef(uintptr_t ulRef)
{
    r3snd_tdstEvent *p_stEvent = r3snd_p_stEventFromRef(ulRef);

    return p_stEvent != NULL ? &p_stEvent->stData : NULL;
}

static r3snd_tdstRes *r3snd_p_stGetRes(ubiU32 ulResId)
{
    r3snd_tdstRes *p_stRes;

    for (p_stRes = r3snd_p_stFirstRes; p_stRes != NULL; p_stRes = p_stRes->p_stNext)
        if (p_stRes->ulResId == ulResId)
            return p_stRes;
    p_stRes = malloc(sizeof *p_stRes);
    if (p_stRes == NULL)
        return NULL;
    p_stRes->ulResId = ulResId;
    p_stRes->p_stNext = r3snd_p_stFirstRes;
    r3snd_p_stFirstRes = p_stRes;
    return p_stRes;
}

static void r3snd_vFillEvent(r3snd_tdstEvent *p_stEvent, const R3SND_EventInfo *p_stInfo, r3snd_tdstRes *p_stRes)
{
    p_stEvent->stInfo = *p_stInfo;
    p_stEvent->stData.xSemaphore = p_stInfo->xSemaphore;
    p_stEvent->stData.lType = p_stInfo->lType;
    p_stEvent->stData.stResData.pObj = &p_stEvent->stResObj;
    p_stEvent->stResObj.pData = p_stRes;
}

/* Les événements ne sont jamais libérés : les emplacements du jeu peuvent garder leur adresse d'un niveau à l'autre.
 * Leur description est relue à chaque demande (banques rechargées). */
static r3snd_tdstEvent *r3snd_p_stGetEvent(ubiU32 ulId)
{
    ubiU32 ulBucket = ulId & (R3SND_C_ulNbBuckets - 1u);
    r3snd_tdstEvent *p_stEvent;
    R3SND_EventInfo stInfo;
    r3snd_tdstRes *p_stRes;

    if (!R3SND_GetEventInfo(ulId, &stInfo))
        return NULL;
    p_stRes = r3snd_p_stGetRes(stInfo.ulResId);
    if (p_stRes == NULL)
        return NULL;
    for (p_stEvent = r3snd_a_p_stEventsById[ulBucket]; p_stEvent != NULL; p_stEvent = p_stEvent->p_stNextById)
        if (p_stEvent->ulId == ulId)
            break;
    if (p_stEvent == NULL) {
        ubiU32 ulRefBucket;

        p_stEvent = malloc(sizeof *p_stEvent);
        if (p_stEvent == NULL)
            return NULL;
        memset(p_stEvent, 0, sizeof *p_stEvent);
        p_stEvent->ulId = ulId;
        r3snd_vFillEvent(p_stEvent, &stInfo, p_stRes);
        p_stEvent->p_stNextById = r3snd_a_p_stEventsById[ulBucket];
        r3snd_a_p_stEventsById[ulBucket] = p_stEvent;
        ulRefBucket = r3snd_ulRefBucket((uintptr_t)p_stEvent);
        p_stEvent->p_stNextByRef = r3snd_a_p_stEventsByRef[ulRefBucket];
        r3snd_a_p_stEventsByRef[ulRefBucket] = p_stEvent;
        return p_stEvent;
    }
    r3snd_vFillEvent(p_stEvent, &stInfo, p_stRes);
    return p_stEvent;
}

static r3snd_tdstRes *r3snd_p_stEventRes(r3snd_tdstEvent *p_stEvent)
{
    SND_tdstIdObj *p_stObj = p_stEvent->stData.stResData.pObj;

    return p_stObj != NULL ? (r3snd_tdstRes *)p_stObj->pData : NULL;
}

static ubiU8 r3snd_aucIdObjPtrMgr[16];

/* 0x227480 : singleton du gestionnaire d'objets identifiés */
void *fs_roGetInst__Q24usnd12CIdObjPtrMgrFv(void)
{
    return r3snd_aucIdObjPtrMgr;
}

/* 0x227040 : objet d'identifiant donné ; genre 1 = événement (seul genre demandé par le jeu) ; NULL si inconnu.
 * Appelé pendant les chargements seulement (pas de verrou, comme l'original) */
void *f_poGetIdObj__Q24usnd12CIdObjPtrMgrFRCQ24usnd5CUUID(void *pThis, const SND_tdstUUID *p_stId)
{
    (void)pThis;
    if (p_stId == NULL || p_stId->ulKind != 1)
        return NULL;
    return r3snd_p_stGetEvent(p_stId->ulId);
}

/* ===================================================================================================== *
 * Modificateurs de volume (lignes) et jingles
 * ===================================================================================================== */

typedef struct r3snd_tdstModifier {
    char szName[R3SND_C_lModifierNameSize];
    float xDecibel;
    struct r3snd_tdstModifier *p_stNext;
    ubiS32 lBus;                              /* numéro de bus du dorsal (ordre de création) */
} r3snd_tdstModifier;

static r3snd_tdstModifier *r3snd_p_stFirstModifier;
static ubiS32 r3snd_lNbModifiers;

static r3snd_tdstModifier *r3snd_p_stFindModifier(const char *szName)
{
    r3snd_tdstModifier *p_stModifier;

    if (szName == NULL)
        return NULL;
    for (p_stModifier = r3snd_p_stFirstModifier; p_stModifier != NULL; p_stModifier = p_stModifier->p_stNext)
        if (strcmp(p_stModifier->szName, szName) == 0)
            return p_stModifier;
    return NULL;
}

static void r3snd_vApplyModifier(r3snd_tdstModifier *p_stModifier, float xDecibel)
{
    p_stModifier->xDecibel = xDecibel;
    R3SND_SetBusVolume(p_stModifier->lBus, xDecibel);
}

/* 0x1f4110 : crée le modificateur szName au volume xDecibel ; vrai s'il existe ensuite */
ubiU8 fn_bCreateVolumeModifier(const char *szName, float xDecibel)
{
    r3snd_tdstModifier *p_stModifier = r3snd_p_stFindModifier(szName);

    if (szName == NULL)
        return 0;
    if (p_stModifier == NULL) {
        p_stModifier = malloc(sizeof *p_stModifier);
        if (p_stModifier == NULL)
            return 0;
        memset(p_stModifier, 0, sizeof *p_stModifier);
        strncpy(p_stModifier->szName, szName, R3SND_C_lModifierNameSize - 1);
        p_stModifier->lBus = r3snd_lNbModifiers++;
        p_stModifier->p_stNext = r3snd_p_stFirstModifier;
        r3snd_p_stFirstModifier = p_stModifier;
    }
    r3snd_vApplyModifier(p_stModifier, xDecibel);
    return 1;
}

/* 0x1f3f60 : règle le modificateur (volume 0 à 127 borné, converti par SND_g_a_xIntToDecibel) ; faux s'il
 * n'existe pas */
ubiU8 fn_bSetVolumeModifier(const char *szName, ubiS32 lVolume)
{
    r3snd_tdstModifier *p_stModifier = r3snd_p_stFindModifier(szName);

    if (p_stModifier == NULL)
        return 0;
    if (lVolume < 0)
        lVolume = 0;
    if (lVolume > R3SND_C_lMaxVolume)
        lVolume = R3SND_C_lMaxVolume;
    r3snd_vApplyModifier(p_stModifier, SND_g_a_xIntToDecibel[lVolume]);
    return 1;
}

/* 0x1f4020 : volume (0 à 127) du modificateur, -1 s'il n'existe pas : premier rang k tel que dB < table[k + 1]
 * (l'original lit encore table[128], valeur énorme des données suivantes : rang 127 au-delà) */
ubiS32 fn_s32GetVolumeModifier(const char *szName)
{
    r3snd_tdstModifier *p_stModifier = r3snd_p_stFindModifier(szName);
    ubiS32 k;

    if (p_stModifier == NULL)
        return -1;
    for (k = 0; k < R3SND_C_lMaxVolume; k++)
        if (p_stModifier->xDecibel < SND_g_a_xIntToDecibel[k + 1])
            return k;
    return R3SND_C_lMaxVolume;
}

/* Jingles (class Jingle) : tant qu'un jingle joue sur une ligne, la ligne est à moitié de son volume demandé ;
 * le volume demandé est retenu et rendu à la fin du dernier jingle de la ligne. */
typedef struct r3snd_tdstJingle {
    R3_intptr_t lObject;
    ubiS32 lType, lHandle;
    struct r3snd_tdstJingle *p_stNext;
} r3snd_tdstJingle;

typedef struct r3snd_tdstJingleLine {
    ubiS32 lLine;
    ubiS32 lVolume;                           /* volume demandé pour la ligne */
    r3snd_tdstJingle *p_stFirst;
    struct r3snd_tdstJingleLine *p_stNext;
} r3snd_tdstJingleLine;

static r3snd_tdstJingleLine *r3snd_p_stFirstJingleLine;

static r3snd_tdstJingleLine *r3snd_p_stFindJingleLine(ubiS32 lLine)
{
    r3snd_tdstJingleLine *p_stLine;

    for (p_stLine = r3snd_p_stFirstJingleLine; p_stLine != NULL; p_stLine = p_stLine->p_stNext)
        if (p_stLine->lLine == lLine)
            return p_stLine;
    return NULL;
}

/* 0x1e6db0 : volume à rendre pour la ligne : celui retenu si un jingle la réduit, sinon lModifier */
ubiS32 fs_uGetOldVolume__6JingleFll(ubiS32 lModifier, ubiS32 lLine)
{
    r3snd_tdstJingleLine *p_stLine = r3snd_p_stFindJingleLine(lLine);

    return p_stLine != NULL ? p_stLine->lVolume : lModifier;
}

/* 0x1e6e20 : volume à appliquer : lVolume, ou (si un jingle réduit la ligne) lVolume retenu et sa moitié rendue
 * (octet bas de la conversion, comme l'original) */
ubiS32 fs_uGetVolume__6JingleFll(ubiS32 lVolume, ubiS32 lLine)
{
    r3snd_tdstJingleLine *p_stLine = r3snd_p_stFindJingleLine(lLine);

    if (p_stLine == NULL)
        return lVolume;
    p_stLine->lVolume = lVolume;
    return (ubiS32)(ubiU8)(ubiS32)((float)lVolume * R3SND_C_xJingleAttenuation);
}

/* 0x1e7030 Jingle::fs_vAddJingle */
static void r3snd_vAddJingle(R3_intptr_t lObject, ubiS32 lType, ubiS32 lHandle, ubiS32 lLine)
{
    r3snd_tdstJingleLine *p_stLine = r3snd_p_stFindJingleLine(lLine);
    r3snd_tdstJingle *p_stJingle;

    if (p_stLine == NULL) {
        ubiS32 lVolume = SND_fn_s32GetVolumeLineSound(lLine);

        p_stLine = malloc(sizeof *p_stLine);
        if (p_stLine == NULL)
            return;
        p_stLine->lLine = lLine;
        p_stLine->lVolume = lVolume;
        p_stLine->p_stFirst = NULL;
        p_stLine->p_stNext = r3snd_p_stFirstJingleLine;
        r3snd_p_stFirstJingleLine = p_stLine;
        SND_fn_vSetVolumeLineSound(lLine, lVolume);   /* passe par fs_uGetVolume : ligne réduite */
    }
    p_stJingle = malloc(sizeof *p_stJingle);
    if (p_stJingle == NULL)
        return;
    p_stJingle->lObject = lObject;
    p_stJingle->lType = lType;
    p_stJingle->lHandle = lHandle;
    p_stJingle->p_stNext = p_stLine->p_stFirst;
    p_stLine->p_stFirst = p_stJingle;
}

/* 0x1e6ec0 Jingle::fs_vSynchronise : un jingle fini (état autre que 0 ou 1) est retiré, un par ligne et par image
 * comme l'original ; une ligne sans jingle retrouve son volume */
static void r3snd_vSynchroJingles(void)
{
    r3snd_tdstJingleLine **p_pstLine = &r3snd_p_stFirstJingleLine;

    while (*p_pstLine != NULL) {
        r3snd_tdstJingleLine *p_stLine = *p_pstLine;
        r3snd_tdstJingle *p_stJingle = p_stLine->p_stFirst;

        if (p_stJingle != NULL) {
            ubiS32 lState = SND_fn_s32GetSoundHandleState(p_stJingle->lObject, p_stJingle->lType,
                                                          p_stJingle->lHandle);

            if (lState != 0 && lState != 1) {
                p_stLine->p_stFirst = p_stJingle->p_stNext;
                free(p_stJingle);
            }
        }
        if (p_stLine->p_stFirst == NULL) {
            ubiS32 lLine = p_stLine->lLine, lVolume = p_stLine->lVolume;

            *p_pstLine = p_stLine->p_stNext;
            free(p_stLine);
            SND_fn_vSetVolumeLineSound(lLine, lVolume);
            continue;
        }
        p_pstLine = &p_stLine->p_stNext;
    }
}

/* ===================================================================================================== *
 * Types d'acteurs, acteurs, canaux et sons en cours
 * ===================================================================================================== */

typedef void (*r3snd_tdfnEnd)(ubiS32 lHandle);

typedef struct r3snd_tdstInstance {
    ubiS32 lHandle;
    r3snd_tdstEvent *p_stEvent;
    r3snd_tdstRes *p_stRes;
    R3SND_Voice hVoice;
    r3snd_tdfnEnd p_fnEnd;
    ubiU8 bPaused;
    uint64_t ullStartUs;                      /* départ (R3SYS_TimeMonotonicUs) */
    struct r3snd_tdstInstance *p_stNext;
} r3snd_tdstInstance;

struct r3snd_tdstActor;
typedef struct r3snd_tdstExtra {
    SND_tdstExtraEventActor stGame;           /* vu par le jeu : en tête (pNext, type d'événement en +0x24) */
    R3_intptr_t lChannel;                         /* objet du canal (lVoice des requêtes), -1 : aucun */
    struct r3snd_tdstActor *p_stActor;
    r3snd_tdstInstance *p_stFirst;
} r3snd_tdstExtra;

struct r3snd_tdstType;
typedef struct r3snd_tdstActor {
    SND_tdstLinkActor stGame;                 /* vu par le jeu : en tête (pFirstExtraEvent, pNext) */
    R3_intptr_t lObject;
    struct r3snd_tdstType *p_stType;
} r3snd_tdstActor;

typedef struct r3snd_tdstType {
    SND_tdstTreeNode stNode;                  /* nœud de l'arbre du conteneur ; stNode.pTypeActor = &stGame */
    SND_tdstLinkTypeActor stGame;             /* vu par le jeu (pFirstActor) */
    ubiS32 lId;
    ubiS32 lLine;
    ubiS32 lBus;
    void *a_p_fnRet[R3SND_C_lNbObjectCallbacks];   /* _tdstAllRetObjectSound */
    struct r3snd_tdstType *p_stNext;          /* par identifiant croissant */
} r3snd_tdstType;

static SND_tdstTreeNode r3snd_stTreeHeader;
static SND_tdstLinkTypeActorCont r3snd_stTypeCont;
static r3snd_tdstType *r3snd_p_stFirstType;
static ubiS32 r3snd_lNextTypeId;              /* TOC 0x45f8 */
static ubiS32 r3snd_lNextHandle = R3SND_C_lFirstHandle;
static R3SND_Caps r3snd_stCaps;

/* Arbre vu par snd.c : chaîne à droite (gauche = sentinelle), en-tête : pLeft = premier, pRight = dernier,
 * pParent = racine ; un nœud seul a l'en-tête pour parent */
static void r3snd_vRebuildTree(void)
{
    SND_tdstTreeNode *p_stNil = &SND_g_stTreeNilNode;
    SND_tdstTreeNode *p_stPrev = &r3snd_stTreeHeader;
    r3snd_tdstType *p_stType;

    r3snd_stTypeCont.pHeader = &r3snd_stTreeHeader;
    r3snd_stTreeHeader.pLeft = &r3snd_stTreeHeader;
    r3snd_stTreeHeader.pRight = &r3snd_stTreeHeader;
    r3snd_stTreeHeader.pParent = p_stNil;
    for (p_stType = r3snd_p_stFirstType; p_stType != NULL; p_stType = p_stType->p_stNext) {
        SND_tdstTreeNode *p_stNode = &p_stType->stNode;

        p_stNode->pLeft = p_stNil;
        p_stNode->pRight = p_stNil;
        p_stNode->pParent = p_stPrev;
        p_stNode->pTypeActor = &p_stType->stGame;
        if (p_stPrev == &r3snd_stTreeHeader) {
            r3snd_stTreeHeader.pLeft = p_stNode;
            r3snd_stTreeHeader.pParent = p_stNode;
        } else {
            p_stPrev->pRight = p_stNode;
        }
        r3snd_stTreeHeader.pRight = p_stNode;
        p_stPrev = p_stNode;
    }
}

static r3snd_tdstType *r3snd_p_stTypeOf(SND_tdstLinkTypeActor *pType)
{
    return pType != NULL ? R3SND_CONTAINER(pType, r3snd_tdstType, stGame) : NULL;
}

static r3snd_tdstType *r3snd_p_stFindType(ubiS32 lTypeId)
{
    r3snd_tdstType *p_stType;

    for (p_stType = r3snd_p_stFirstType; p_stType != NULL; p_stType = p_stType->p_stNext)
        if (p_stType->lId == lTypeId)
            return p_stType;
    return NULL;
}

static r3snd_tdstActor *r3snd_p_stFindActor(r3snd_tdstType *p_stType, R3_intptr_t lObject)
{
    SND_tdstLinkActor *pActor;

    for (pActor = p_stType->stGame.pFirstActor; pActor != NULL; pActor = pActor->pNext)
        if (((r3snd_tdstActor *)pActor)->lObject == lObject)
            return (r3snd_tdstActor *)pActor;
    return NULL;
}

/* CLinkTypeActor::mfn_poAddActorInTypeActorInstance (0x1eacf0) : acteur de l'objet, créé au besoin, en tête de
 * liste comme l'original (CLinkActor::f_vInsertAfter sur le type). L'acteur « sans objet », créé avec le type, reste
 * donc le dernier : mfn_bSoundPlaying arrête son parcours sur lui. */
static r3snd_tdstActor *r3snd_p_stGetActor(r3snd_tdstType *p_stType, R3_intptr_t lObject)
{
    r3snd_tdstActor *p_stActor = r3snd_p_stFindActor(p_stType, lObject);

    if (p_stActor != NULL)
        return p_stActor;
    p_stActor = malloc(sizeof *p_stActor);
    if (p_stActor == NULL)
        return NULL;
    memset(p_stActor, 0, sizeof *p_stActor);
    p_stActor->lObject = lObject;
    p_stActor->p_stType = p_stType;
    p_stActor->stGame.pNext = p_stType->stGame.pFirstActor;
    p_stType->stGame.pFirstActor = &p_stActor->stGame;
    return p_stActor;
}

/* CLinkActor::mfn_poGetExtraEventActorInstance (0x1e7770) : canal (objet du canal, type de l'événement ; NULL :
 * type 0) */
static r3snd_tdstExtra *r3snd_p_stFindExtra(r3snd_tdstActor *p_stActor, R3_intptr_t lChannel, r3snd_tdstEvent *p_stEvent)
{
    ubiS32 lEventType = p_stEvent != NULL ? p_stEvent->stData.lType : 0;
    SND_tdstExtraEventActor *pExtra;

    for (pExtra = p_stActor->stGame.pFirstExtraEvent; pExtra != NULL; pExtra = pExtra->pNext)
        if (pExtra->lPaused == lEventType && ((r3snd_tdstExtra *)pExtra)->lChannel == lChannel)
            return (r3snd_tdstExtra *)pExtra;
    return NULL;
}

/* CLinkActor::mfn_poAddExtraEventActorInstance (0x1e75e0) : canal, créé au besoin (en tête de liste) */
static r3snd_tdstExtra *r3snd_p_stGetExtra(r3snd_tdstActor *p_stActor, R3_intptr_t lChannel, r3snd_tdstEvent *p_stEvent)
{
    r3snd_tdstExtra *p_stExtra = r3snd_p_stFindExtra(p_stActor, lChannel, p_stEvent);

    if (p_stExtra != NULL)
        return p_stExtra;
    p_stExtra = malloc(sizeof *p_stExtra);
    if (p_stExtra == NULL)
        return NULL;
    memset(p_stExtra, 0, sizeof *p_stExtra);
    p_stExtra->stGame.lPaused = p_stEvent != NULL ? p_stEvent->stData.lType : 0;
    p_stExtra->lChannel = lChannel;
    p_stExtra->p_stActor = p_stActor;
    p_stExtra->stGame.pNext = p_stActor->stGame.pFirstExtraEvent;
    p_stActor->stGame.pFirstExtraEvent = &p_stExtra->stGame;
    return p_stExtra;
}

static int r3snd_bInstanceAlive(const r3snd_tdstInstance *p_stInstance)
{
    return R3SND_VoiceState(p_stInstance->hVoice) != R3SND_VOICE_ENDED;
}

/* Retire un son du canal (fin, arrêt) ; la fonction de fin de la requête reçoit la poignée */
static void r3snd_vRemoveInstance(r3snd_tdstExtra *p_stExtra, r3snd_tdstInstance *p_stInstance)
{
    r3snd_tdstInstance **p_pstInstance;

    for (p_pstInstance = &p_stExtra->p_stFirst; *p_pstInstance != NULL; p_pstInstance = &(*p_pstInstance)->p_stNext)
        if (*p_pstInstance == p_stInstance) {
            *p_pstInstance = p_stInstance->p_stNext;
            break;
        }
    R3SND_StopVoice(p_stInstance->hVoice);
    if (p_stInstance->p_fnEnd != NULL)
        p_stInstance->p_fnEnd(p_stInstance->lHandle);
    free(p_stInstance);
}

/* Commandes d'usnd (CExtraEventActor::mfn_bExecute) : 1 arrêt, 2 pause, 3 reprise ; p_stRes : seulement cette
 * ressource. Rend vrai si au moins un son est concerné. */
static int r3snd_bExecuteExtra(r3snd_tdstExtra *p_stExtra, ubiS32 lAction, r3snd_tdstRes *p_stRes)
{
    r3snd_tdstInstance *p_stInstance = p_stExtra->p_stFirst;
    int bDone = 0;

    while (p_stInstance != NULL) {
        r3snd_tdstInstance *p_stNext = p_stInstance->p_stNext;

        if (p_stRes == NULL || p_stInstance->p_stRes == p_stRes) {
            bDone = 1;
            switch (lAction) {
            case SND_C_lActionStop:
                r3snd_vRemoveInstance(p_stExtra, p_stInstance);
                break;
            case SND_C_lActionPause:
                p_stInstance->bPaused = 1;
                R3SND_PauseVoice(p_stInstance->hVoice, 1);
                break;
            case SND_C_lActionResume:
                p_stInstance->bPaused = 0;
                R3SND_PauseVoice(p_stInstance->hVoice, 0);
                break;
            default:
                break;
            }
        }
        p_stInstance = p_stNext;
    }
    return bDone;
}

static void r3snd_vExecuteActor(r3snd_tdstActor *p_stActor, ubiS32 lAction)
{
    SND_tdstExtraEventActor *pExtra = p_stActor->stGame.pFirstExtraEvent;

    while (pExtra != NULL) {
        SND_tdstExtraEventActor *pNext = pExtra->pNext;

        r3snd_bExecuteExtra((r3snd_tdstExtra *)pExtra, lAction, NULL);
        pExtra = pNext;
    }
}

static void r3snd_vExecuteType(r3snd_tdstType *p_stType, ubiS32 lAction)
{
    SND_tdstLinkActor *pActor;

    for (pActor = p_stType->stGame.pFirstActor; pActor != NULL; pActor = pActor->pNext)
        r3snd_vExecuteActor((r3snd_tdstActor *)pActor, lAction);
}

/* 0x1eb0f0 : singleton du conteneur des types d'acteurs (arbre vide au premier appel) */
SND_tdstLinkTypeActorCont *mfn_roGetInstance__18CLinkTypeActorContFv(void)
{
    if (r3snd_stTypeCont.pHeader == NULL)
        r3snd_vRebuildTree();
    return &r3snd_stTypeCont;
}

/* 0x1ec8d0 : atténuation par défaut (statique lue par SND_fn_vGetDefaultRollOff) */
void mfn_vSetDefaultRolloff__18CLinkTypeActorContFPC13_RollOffParam(SND_tdstLinkTypeActorCont *pThis,
                                                                    const SND_tdstRollOffParam *p_stParam)
{
    (void)pThis;
    if (p_stParam == NULL)
        return;
    R3_CopyWord(&SND_g_stDefaultRollOff.xStartDistance, &p_stParam->xStartDistance);
    R3_CopyWord(&SND_g_stDefaultRollOff.xEndDistance, &p_stParam->xEndDistance);
    SND_g_stDefaultRollOff.ucFlag = p_stParam->ucFlag;
}

/* 0x1ed8c0 : type d'identifiant donné, NULL sinon */
SND_tdstLinkTypeActor *mfn_poGetActorTypeFromId__18CLinkTypeActorContFl(SND_tdstLinkTypeActorCont *pThis,
                                                                        ubiS32 lTypeId)
{
    r3snd_tdstType *p_stType = r3snd_p_stFindType(lTypeId);

    (void)pThis;
    return p_stType != NULL ? &p_stType->stGame : NULL;
}

/* 0x1ecf90 : nouveau type d'objet sonore joué sur la ligne de volume lLine (le modificateur « volume line
 * modifier = <lLine> » doit exister) ; rend son identifiant (compteur commun, avancé même en cas d'échec) ou -1.
 * L'original remplace des rappels incomplets par ceux d'un objet fantôme ; ici un rappel nul n'est pas appelé. */
ubiS32 mfn_s32AddActorType__18CLinkTypeActorContFlPC22_tdstAllRetObjectSound(SND_tdstLinkTypeActorCont *pThis,
                                                                              ubiS32 lLine, const void *p_stRet)
{
    char szName[R3SND_C_lModifierNameSize];
    r3snd_tdstModifier *p_stModifier = NULL;
    r3snd_tdstType *p_stType;
    r3snd_tdstType **p_pstType;
    ubiS32 lId = -1;
    ubiS32 i;

    (void)pThis;
    if (fn_bGetVolumeLineModifierString(lLine, szName, R3SND_C_lModifierNameSize))
        p_stModifier = r3snd_p_stFindModifier(szName);
    if (p_stModifier != NULL) {
        p_stType = malloc(sizeof *p_stType);
        if (p_stType != NULL) {
            memset(p_stType, 0, sizeof *p_stType);
            p_stType->lId = r3snd_lNextTypeId;
            p_stType->lLine = lLine;
            p_stType->lBus = p_stModifier->lBus;
            if (p_stRet != NULL)
                for (i = 0; i < R3SND_C_lNbObjectCallbacks; i++)
                    p_stType->a_p_fnRet[i] = ((void *const *)p_stRet)[i];
            for (p_pstType = &r3snd_p_stFirstType; *p_pstType != NULL && (*p_pstType)->lId < p_stType->lId;
                 p_pstType = &(*p_pstType)->p_stNext)
                ;
            p_stType->p_stNext = *p_pstType;
            *p_pstType = p_stType;
            r3snd_vRebuildTree();
            r3snd_p_stGetActor(p_stType, R3SND_C_lNoObject);   /* acteur « sans objet », toujours présent */
            lId = r3snd_lNextTypeId;
        }
    }
    r3snd_lNextTypeId++;
    return lId;
}

/* 0x1ecb70 : commande (1 arrêt, 2 pause, 3 reprise) sur tous les sons d'un type, ou de tous (-2) */
ubiU8 mfn_bExecuteActorType__18CLinkTypeActorContFll(SND_tdstLinkTypeActorCont *pThis, ubiS32 lAction,
                                                     ubiS32 lTypeId)
{
    r3snd_tdstType *p_stType;

    (void)pThis;
    if (lTypeId == R3SND_C_lAll) {
        for (p_stType = r3snd_p_stFirstType; p_stType != NULL; p_stType = p_stType->p_stNext)
            r3snd_vExecuteType(p_stType, lAction);
        return 1;
    }
    p_stType = r3snd_p_stFindType(lTypeId);
    if (p_stType == NULL)
        return 0;
    r3snd_vExecuteType(p_stType, lAction);
    return 1;
}

/* Nombre de sons en cours sur un canal (pause comprise) : ce que l'objet usnd du canal tient pour « en cours »
 * (CActorProgramContext, liste des objets courants, hors programmes résidents) */
static ubiS32 r3snd_lExtraRunningCount(const r3snd_tdstExtra *p_stExtra)
{
    const r3snd_tdstInstance *p_stInstance;
    ubiS32 lCount = 0;

    for (p_stInstance = p_stExtra->p_stFirst; p_stInstance != NULL; p_stInstance = p_stInstance->p_stNext)
        if (r3snd_bInstanceAlive(p_stInstance))
            lCount++;
    return lCount;
}

/* 0x1eaa00 : un son du type est-il en cours ? Chaque canal (CExtraEventActor) a son objet usnd (CActorResObj, +0x0c),
 * dont le contexte de programme (CActorProgramContext, +172) tient la liste des objets courants. L'original :
 *  - parcourt les acteurs depuis le premier, jusqu'au bout ou jusqu'à l'acteur « sans objet » (identifiant -1,
 *    créé avec le type et donc le dernier) exclu ; pour chaque canal, méthode 9 du contexte
 *    (fv_bAreThereRunningObjs : l'objet courant le plus récent existe et n'est pas résident) ; vrai au premier trouvé ;
 *  - sinon, sur l'acteur « sans objet », seul son premier canal (le plus récemment créé) compte : méthode 5
 *    (fv_uiGetAllRunningObjs(NULL, 0), nombre d'objets courants, résidents compris) au moins 2. L'objet usnd d'un
 *    canal sans objet est le « Themeactor » (themeprog.hxc), qui porte toujours un objet résident (le gestionnaire
 *    de thème) : « au moins 2 » veut dire « au moins un son ».
 * La version PC (même bibliothèque) fait de même (méthodes 7 et 3 de sa table, « > 1 »). Ici les canaux ne portent
 * que des sons (pas de résident) : un son en cours suffit dans les deux cas. NULL (type inconnu) : faux ; l'original
 * lirait l'adresse 0x74. */
ubiU8 mfn_bSoundPlaying__14CLinkTypeActorFv(SND_tdstLinkTypeActor *pThis)
{
    SND_tdstLinkActor *pActor;
    SND_tdstExtraEventActor *pExtra;

    if (pThis == NULL)
        return 0;
    for (pActor = pThis->pFirstActor;
         pActor != NULL && ((r3snd_tdstActor *)pActor)->lObject != R3SND_C_lNoObject; pActor = pActor->pNext)
        for (pExtra = pActor->pFirstExtraEvent; pExtra != NULL; pExtra = pExtra->pNext)
            if (r3snd_lExtraRunningCount((r3snd_tdstExtra *)pExtra) != 0)
                return 1;
    if (pActor == NULL || pActor->pFirstExtraEvent == NULL)
        return 0;
    return r3snd_lExtraRunningCount((r3snd_tdstExtra *)pActor->pFirstExtraEvent) != 0;
}

/* 0x1eadd0 : acteur de l'objet lActorId, NULL sinon */
SND_tdstLinkActor *mfn_poGetActorFromIdInTypeActorInstance__14CLinkTypeActorFl(SND_tdstLinkTypeActor *pThis,
                                                                               R3_intptr_t lActorId)
{
    r3snd_tdstType *p_stType = r3snd_p_stTypeOf(pThis);
    r3snd_tdstActor *p_stActor;

    if (p_stType == NULL)
        return NULL;
    p_stActor = r3snd_p_stFindActor(p_stType, lActorId);
    return p_stActor != NULL ? &p_stActor->stGame : NULL;
}

/* 0x1eab10 : commande sur les sons de l'acteur lActorId du type (-2 : tous les acteurs) ; vrai si trouvé */
ubiU8 mfn_bExecuteActorInTypeActorInstance__14CLinkTypeActorFll(SND_tdstLinkTypeActor *pThis, ubiS32 lAction,
                                                               R3_intptr_t lActorId)
{
    r3snd_tdstType *p_stType = r3snd_p_stTypeOf(pThis);
    r3snd_tdstActor *p_stActor;

    if (p_stType == NULL)
        return 0;
    if (lActorId == R3SND_C_lAll) {
        r3snd_vExecuteType(p_stType, lAction);
        return 1;
    }
    p_stActor = r3snd_p_stFindActor(p_stType, lActorId);
    if (p_stActor == NULL)
        return 0;
    r3snd_vExecuteActor(p_stActor, lAction);
    return 1;
}

/* 0x1e5130 : le son de poignée lHandle est-il en cours sur ce canal (pause comprise) ? */
ubiU8 fn_bIsSoundPlaying__16CExtraEventActorFl(SND_tdstExtraEventActor *pThis, ubiS32 lHandle)
{
    r3snd_tdstInstance *p_stInstance;

    if (pThis == NULL)
        return 0;
    for (p_stInstance = ((r3snd_tdstExtra *)pThis)->p_stFirst; p_stInstance != NULL;
         p_stInstance = p_stInstance->p_stNext)
        if (p_stInstance->lHandle == lHandle && r3snd_bInstanceAlive(p_stInstance))
            return 1;
    return 0;
}

/* 0x1e5260 : la ressource est-elle en cours sur ce canal ? */
ubiU8 fn_bIsSoundPlaying__16CExtraEventActorFPQ24usnd8CResData(SND_tdstExtraEventActor *pThis, void *pResData)
{
    r3snd_tdstInstance *p_stInstance;

    if (pThis == NULL || pResData == NULL)
        return 0;
    for (p_stInstance = ((r3snd_tdstExtra *)pThis)->p_stFirst; p_stInstance != NULL;
         p_stInstance = p_stInstance->p_stNext)
        if (p_stInstance->p_stRes == (r3snd_tdstRes *)pResData && r3snd_bInstanceAlive(p_stInstance))
            return 1;
    return 0;
}

/* 0x1e43d0 : revue des acteurs (après un arrêt général) : canaux sans son libérés. Les acteurs restent : l'état
 * d'une poignée arrêtée reste 2 (arrêté) et non 3 (acteur inconnu), comme avec les acteurs durables d'usnd. */
void SND_fn_vScanActor(void)
{
    r3snd_tdstType *p_stType;
    SND_tdstLinkActor *pActor;

    for (p_stType = r3snd_p_stFirstType; p_stType != NULL; p_stType = p_stType->p_stNext)
        for (pActor = p_stType->stGame.pFirstActor; pActor != NULL; pActor = pActor->pNext) {
            SND_tdstExtraEventActor **p_pExtra = &pActor->pFirstExtraEvent;

            while (*p_pExtra != NULL) {
                r3snd_tdstExtra *p_stExtra = (r3snd_tdstExtra *)*p_pExtra;

                if (p_stExtra->p_stFirst == NULL) {
                    *p_pExtra = p_stExtra->stGame.pNext;
                    free(p_stExtra);
                } else {
                    p_pExtra = &p_stExtra->stGame.pNext;
                }
            }
        }
}

/* ===================================================================================================== *
 * Sémaphores (au plus lMax sons simultanés par sémaphore)
 * ===================================================================================================== */

typedef struct r3snd_tdstRequest {
    R3_intptr_t lObject;
    ubiS32 lType, lHandle;
    struct r3snd_tdstRequest *p_stNext;
} r3snd_tdstRequest;

struct SND_tdstSoundSemaphore {
    ubiS32 lId;
    ubiS32 lMax;
    ubiS32 lCount;
    r3snd_tdstRequest *p_stFirst;
    struct SND_tdstSoundSemaphore *p_stNext;
};

static SND_tdstSoundSemaphore *r3snd_p_stFirstSemaphore;
static ubiU8 r3snd_aucSemaphoreCont[16];

static SND_tdstSoundSemaphore *r3snd_p_stFindSemaphore(ubiS32 lId)
{
    SND_tdstSoundSemaphore *p_stSem;

    for (p_stSem = r3snd_p_stFirstSemaphore; p_stSem != NULL; p_stSem = p_stSem->p_stNext)
        if (p_stSem->lId == lId)
            return p_stSem;
    return NULL;
}

static int r3snd_bSemaphoreFull(const SND_tdstSoundSemaphore *p_stSem)
{
    return p_stSem->lCount == p_stSem->lMax;
}

/* CSoundSemaphore::mfn_bAddSoundRequest (0x1ee2d0) : refusé si plein ou si la poignée y est déjà */
static int r3snd_bAddRequest(SND_tdstSoundSemaphore *p_stSem, R3_intptr_t lObject, ubiS32 lType, ubiS32 lHandle)
{
    r3snd_tdstRequest *p_stRequest;

    if (r3snd_bSemaphoreFull(p_stSem))
        return 0;
    for (p_stRequest = p_stSem->p_stFirst; p_stRequest != NULL; p_stRequest = p_stRequest->p_stNext)
        if (p_stRequest->lHandle == lHandle)
            return 0;
    p_stRequest = malloc(sizeof *p_stRequest);
    if (p_stRequest == NULL)
        return 0;
    p_stRequest->lObject = lObject;
    p_stRequest->lType = lType;
    p_stRequest->lHandle = lHandle;
    p_stRequest->p_stNext = p_stSem->p_stFirst;
    p_stSem->p_stFirst = p_stRequest;
    p_stSem->lCount++;
    return 1;
}

static void r3snd_vFreeSemaphore(SND_tdstSoundSemaphore *p_stSem)
{
    while (p_stSem->p_stFirst != NULL) {
        r3snd_tdstRequest *p_stNext = p_stSem->p_stFirst->p_stNext;

        free(p_stSem->p_stFirst);
        p_stSem->p_stFirst = p_stNext;
    }
    free(p_stSem);
}

/* CSoundSemaphoreCont::mfn_bSynchroSoundSemaphore (0x1f0a00) : les requêtes dont le son n'est plus en cours
 * libèrent leur place */
static void r3snd_vSynchroSemaphores(void)
{
    SND_tdstSoundSemaphore *p_stSem;

    for (p_stSem = r3snd_p_stFirstSemaphore; p_stSem != NULL; p_stSem = p_stSem->p_stNext) {
        r3snd_tdstRequest **p_pstRequest = &p_stSem->p_stFirst;

        while (*p_pstRequest != NULL) {
            r3snd_tdstRequest *p_stRequest = *p_pstRequest;

            if (SND_fn_s32GetSoundHandleState(p_stRequest->lObject, p_stRequest->lType, p_stRequest->lHandle)
                != SND_C_lSoundPlaying) {
                *p_pstRequest = p_stRequest->p_stNext;
                free(p_stRequest);
                p_stSem->lCount--;
            } else {
                p_pstRequest = &p_stRequest->p_stNext;
            }
        }
    }
}

/* 0x1f3080 */
void *mfn_roGetInstance__19CSoundSemaphoreContFv(void)
{
    return r3snd_aucSemaphoreCont;
}

/* 0x1f0b00 : sémaphore lId (lMax sons) ; -3, -2, -1 refusés ; existant : son maximum devient lMax */
SND_tdstSoundSemaphore *mfn_poAddSoundSemaphore__19CSoundSemaphoreContFll(void *pThis, ubiS32 lId, ubiS32 lMax)
{
    SND_tdstSoundSemaphore *p_stSem;

    (void)pThis;
    if (lId == -3 || lId == -2 || lId == -1)
        return NULL;
    p_stSem = r3snd_p_stFindSemaphore(lId);
    if (p_stSem != NULL) {
        p_stSem->lMax = lMax;
        return p_stSem;
    }
    p_stSem = malloc(sizeof *p_stSem);
    if (p_stSem == NULL)
        return NULL;
    memset(p_stSem, 0, sizeof *p_stSem);
    p_stSem->lId = lId;
    p_stSem->lMax = lMax;
    p_stSem->p_stNext = r3snd_p_stFirstSemaphore;
    r3snd_p_stFirstSemaphore = p_stSem;
    return p_stSem;
}

/* 0x1f07e0 */
ubiU8 mfn_bRemoveSoundSemaphore__19CSoundSemaphoreContFl(void *pThis, ubiS32 lId)
{
    SND_tdstSoundSemaphore **p_pstSem;

    (void)pThis;
    for (p_pstSem = &r3snd_p_stFirstSemaphore; *p_pstSem != NULL; p_pstSem = &(*p_pstSem)->p_stNext)
        if ((*p_pstSem)->lId == lId) {
            SND_tdstSoundSemaphore *p_stSem = *p_pstSem;

            *p_pstSem = p_stSem->p_stNext;
            r3snd_vFreeSemaphore(p_stSem);
            return 1;
        }
    return 0;
}

/* 0x1f18d0 : tous les sémaphores détruits */
void mfn_vDelete__19CSoundSemaphoreContFv(void *pThis)
{
    (void)pThis;
    while (r3snd_p_stFirstSemaphore != NULL) {
        SND_tdstSoundSemaphore *p_stNext = r3snd_p_stFirstSemaphore->p_stNext;

        r3snd_vFreeSemaphore(r3snd_p_stFirstSemaphore);
        r3snd_p_stFirstSemaphore = p_stNext;
    }
}

/* ===================================================================================================== *
 * Micros (auditeurs)
 * ===================================================================================================== */

typedef struct r3snd_tdstVector {
    float xX, xY, xZ;                         /* MTH3D_tdstVector */
} r3snd_tdstVector;

typedef ubiU8 (*r3snd_tdfnMicroVector)(ubiS32 lMicro, r3snd_tdstVector *p_stVector);

typedef struct r3snd_tdstMicro {
    ubiS32 lId;
    struct r3snd_tdstMicro *p_stNext;
} r3snd_tdstMicro;

static r3snd_tdstMicro *r3snd_p_stFirstMicro;
static ubiS32 r3snd_lMicroCounter = R3SND_C_lFirstMicroCounter;
static void *r3snd_a_p_fnMicroRet[R3SND_C_lNbMicroCallbacks];
static ubiU8 r3snd_aucMicroCont[16];
static ubiU8 r3snd_aucMicroManager[16];
static ubiU8 r3snd_bPanOn = 1;                /* données+0x1b804 : panoramique actif au départ */

/* 0x1e82d0 */
void *mfn_roGetInstance__14CLinkMicroContFv(void)
{
    return r3snd_aucMicroCont;
}

/* 0x1e9ac0 : fonctions de micro du jeu (17 ; la 13e, filtre, n'est pas recopiée par l'original) */
ubiU8 mfn_bSetMicroInterface__14CLinkMicroContFPC21_tdstAllRetMicroSound(void *pThis, const void *p_stRet)
{
    ubiS32 i;

    (void)pThis;
    if (p_stRet == NULL)
        return 0;
    for (i = 0; i < R3SND_C_lNbMicroCallbacks; i++)
        if (i != R3SND_C_lMicroFilterCallback)
            r3snd_a_p_fnMicroRet[i] = ((void *const *)p_stRet)[i];
    return 1;
}

/* 0x1ea150 : nouveau micro ; identifiant = compteur + 1 (premier : 2) */
ubiS32 mfn_s32AddMicroInstance__14CLinkMicroContFv(void *pThis)
{
    r3snd_tdstMicro *p_stMicro = malloc(sizeof *p_stMicro);
    r3snd_tdstMicro **p_pstMicro;

    (void)pThis;
    if (p_stMicro == NULL)
        return -1;
    p_stMicro->lId = ++r3snd_lMicroCounter;
    p_stMicro->p_stNext = NULL;
    for (p_pstMicro = &r3snd_p_stFirstMicro; *p_pstMicro != NULL; p_pstMicro = &(*p_pstMicro)->p_stNext)
        ;
    *p_pstMicro = p_stMicro;
    return p_stMicro->lId;
}

/* 0x1e9bb0 */
ubiU8 mfn_bRemoveMicroInstance__14CLinkMicroContFl(void *pThis, ubiS32 lMicro)
{
    r3snd_tdstMicro **p_pstMicro;

    (void)pThis;
    for (p_pstMicro = &r3snd_p_stFirstMicro; *p_pstMicro != NULL; p_pstMicro = &(*p_pstMicro)->p_stNext)
        if ((*p_pstMicro)->lId == lMicro) {
            r3snd_tdstMicro *p_stMicro = *p_pstMicro;

            *p_pstMicro = p_stMicro->p_stNext;
            free(p_stMicro);
            return 1;
        }
    return 0;
}

/* 0x231c60 */
void *fs_roGetInst__Q24usnd13CMicroManagerFv(void)
{
    return r3snd_aucMicroManager;
}

/* 0x1e29b0 */
void fs_vSetPanOn__Q24usnd13CMicroManagerFb(ubiU8 bOn)
{
    r3snd_bPanOn = bOn;
    R3SND_SetPan(bOn);
}

static void r3snd_vMicroVector(ubiS32 lIndex, ubiS32 lMicro, R3SND_Vec3 *p_stOut)
{
    r3snd_tdfnMicroVector p_fn = (r3snd_tdfnMicroVector)r3snd_a_p_fnMicroRet[lIndex];
    r3snd_tdstVector stVector = {0.0f, 0.0f, 0.0f};

    if (p_fn != NULL && !p_fn(lMicro, &stVector))
        stVector.xX = stVector.xY = stVector.xZ = 0.0f;
    p_stOut->xX = stVector.xX;
    p_stOut->xY = stVector.xY;
    p_stOut->xZ = stVector.xZ;
}

/* CLinkMicroCont::mfn_bSynchroMicroInstance (0x1e99b0) : micros → auditeurs du dorsal (position 13, vitesse 14,
 * normale 15, tangente 16 : fn_bGetMicro…) */
static void r3snd_vSynchroMicros(void)
{
    r3snd_tdstMicro *p_stMicro;
    ubiS32 lCount = 0;

    for (p_stMicro = r3snd_p_stFirstMicro; p_stMicro != NULL; p_stMicro = p_stMicro->p_stNext) {
        R3SND_Listener stListener;

        r3snd_vMicroVector(13, p_stMicro->lId, &stListener.stPosition);
        r3snd_vMicroVector(14, p_stMicro->lId, &stListener.stVelocity);
        r3snd_vMicroVector(15, p_stMicro->lId, &stListener.stFront);
        r3snd_vMicroVector(16, p_stMicro->lId, &stListener.stUp);
        R3SND_SetListener(lCount++, &stListener);
    }
    R3SND_SetListenerCount(lCount);
}

/* ===================================================================================================== *
 * Objets sonores : paramètres 3D par les rappels du jeu (_tdstAllRetObjectSound)
 * ===================================================================================================== */

typedef ubiU8 (*r3snd_tdfnObjectVector)(R3_intptr_t lObject, R3_intptr_t lOther, r3snd_tdstVector *p_stVector);
typedef ubiU8 (*r3snd_tdfnObjectLink)(R3_intptr_t lObject, ubiS32 lMicro);
typedef ubiS32 (*r3snd_tdfnObjectSwitch)(R3_intptr_t lObject, ubiS32 lSwitch);
typedef ubiS32 (*r3snd_tdfnObjectExtraCoef)(R3_intptr_t lObject, ubiS32 uRefEvt, ubiS32 *p_lSpeed, ubiS32 *p_lCoefB,
                                            ubiS32 *p_lCoefC);
typedef ubiU8 (*r3snd_tdfnObjectReverb)(R3_intptr_t lObject);

#define R3SND_C_lRetReverb 6
#define R3SND_C_lRetExtraCoef 7
#define R3SND_C_lRetSwitch 8
#define R3SND_C_lRetLink 9
#define R3SND_C_lRetPosition 10
#define R3SND_C_lRetVelocity 11
#define R3SND_C_xFixedOne 65536.0f

#define R3SND_C_lRetLinkBis 12
#define R3SND_C_lRetRollOff 13

typedef ubiU8 (*r3snd_tdfnObjectLinkBis)(R3_intptr_t lObject, R3_intptr_t lOther, ubiS32 lMicro);
typedef ubiU8 (*r3snd_tdfnObjectRollOff)(R3_intptr_t lObject, R3_intptr_t lOther, SND_tdstRollOffParam *p_stRollOff);

/* CExtraEventActor::mfn_bApplySectorActivation (0x1e5b30) : l'objet est audible si le rappel 12 (LinkBis) l'est
 * depuis l'UN des micros (tous essayés, dans l'ordre de la liste), ou s'il n'y a aucun micro ; un objet -1 l'est
 * toujours. L'ancienne colle n'interrogeait que le premier micro (rappel 9). */
static ubiU8 r3snd_bObjectAudible(r3snd_tdstType *p_stType, R3_intptr_t lObject, R3_intptr_t lChannel)
{
    r3snd_tdfnObjectLinkBis p_fnLinkBis = (r3snd_tdfnObjectLinkBis)p_stType->a_p_fnRet[R3SND_C_lRetLinkBis];
    r3snd_tdfnObjectLink p_fnLink = (r3snd_tdfnObjectLink)p_stType->a_p_fnRet[R3SND_C_lRetLink];
    r3snd_tdstMicro *p_stMicro;

    if (lObject == R3SND_C_lNoObject || r3snd_p_stFirstMicro == NULL)
        return 1;
    for (p_stMicro = r3snd_p_stFirstMicro; p_stMicro != NULL; p_stMicro = p_stMicro->p_stNext) {
        if (p_fnLinkBis != NULL) {
            if (p_fnLinkBis(lObject, lChannel, p_stMicro->lId))
                return 1;
        } else if (p_fnLink == NULL || p_fnLink(lObject, p_stMicro->lId))
            return 1;                        /* rappels incomplets : l'original prend l'objet fantôme (audible) */
    }
    return 0;
}

/* Atténuation de l'objet : rappel 13 (fn_bObjectTypeAnimationRollOff : celle du MSSound du perso, sinon celle par
 * défaut), comme CExtraEventActor::mfn_bApplyAllParams (0x1e5890) qui en fait un CRolloffParam(saturation / 65536,
 * fond / 65536, int2dB(drapeau)) ; sans rappel ou s'il échoue : atténuation par défaut (8, 64, int2dB(0)) */
static void r3snd_vObjectRollOff(r3snd_tdstType *p_stType, R3_intptr_t lObject, R3_intptr_t lChannel,
                                 R3SND_Voice3D *p_st3D)
{
    r3snd_tdfnObjectRollOff p_fnRollOff = (r3snd_tdfnObjectRollOff)p_stType->a_p_fnRet[R3SND_C_lRetRollOff];
    SND_tdstRollOffParam stRollOff;
    ubiU32 ulStart, ulEnd;
    ubiS32 lFloor;

    memset(&stRollOff, 0, sizeof stRollOff);
    if (p_fnRollOff == NULL || lObject == R3SND_C_lNoObject || !p_fnRollOff(lObject, lChannel, &stRollOff)) {
        R3_CopyWord(&stRollOff.xStartDistance, &SND_g_stDefaultRollOff.xStartDistance);
        R3_CopyWord(&stRollOff.xEndDistance, &SND_g_stDefaultRollOff.xEndDistance);
        stRollOff.ucFlag = 0;                /* mfn_vSetDefaultRolloff range int2dB(0) */
    }
    /* entiers 16.16 rangés dans SND_tdstRollOffParam (voir SND_fn_iInitSound et game.c) */
    R3_CopyWord(&ulStart, &stRollOff.xStartDistance);
    R3_CopyWord(&ulEnd, &stRollOff.xEndDistance);
    p_st3D->xRollOffStart = (float)(ubiS32)ulStart / R3SND_C_xFixedOne;
    p_st3D->xRollOffEnd = (float)(ubiS32)ulEnd / R3SND_C_xFixedOne;
    lFloor = stRollOff.ucFlag > 127 ? 127 : stRollOff.ucFlag;      /* int2dB (0x1f41d0) borne à 0..127 */
    p_st3D->xRollOffMinGain = lFloor == 0 ? 0.0f : __builtin_powf(10.0f, SND_g_a_xIntToDecibel[lFloor] / 20.0f);
}

/* lChannel : objet du canal (super-objet ou -1), de la taille d'un pointeur ; en ubiS32, l'adresse d'un canal des
 * lèvres (voix des cinématiques d'Intro_15) était tronquée puis déréférencée par fn_bObjectTypeAnimationPosition */
static void r3snd_vObject3D(r3snd_tdstType *p_stType, R3_intptr_t lObject, R3_intptr_t lChannel, R3SND_Voice3D *p_st3D)
{
    r3snd_tdfnObjectVector p_fnPos = (r3snd_tdfnObjectVector)p_stType->a_p_fnRet[R3SND_C_lRetPosition];
    r3snd_tdfnObjectVector p_fnVel = (r3snd_tdfnObjectVector)p_stType->a_p_fnRet[R3SND_C_lRetVelocity];
    r3snd_tdfnObjectReverb p_fnReverb = (r3snd_tdfnObjectReverb)p_stType->a_p_fnRet[R3SND_C_lRetReverb];
    r3snd_tdstVector stVector;

    memset(p_st3D, 0, sizeof *p_st3D);
    stVector.xX = stVector.xY = stVector.xZ = 0.0f;
    if (p_fnPos != NULL && p_fnPos(lObject, lChannel, &stVector)) {
        p_st3D->stPosition.xX = stVector.xX;
        p_st3D->stPosition.xY = stVector.xY;
        p_st3D->stPosition.xZ = stVector.xZ;
    }
    stVector.xX = stVector.xY = stVector.xZ = 0.0f;
    if (p_fnVel != NULL && p_fnVel(lObject, lChannel, &stVector)) {
        p_st3D->stVelocity.xX = stVector.xX;
        p_st3D->stVelocity.xY = stVector.xY;
        p_st3D->stVelocity.xZ = stVector.xZ;
    }
    p_st3D->bAudible = r3snd_bObjectAudible(p_stType, lObject, lChannel);
    p_st3D->ucReverb = p_fnReverb != NULL ? p_fnReverb(lObject) : 0;
    r3snd_vObjectRollOff(p_stType, lObject, lChannel, p_st3D);
}

/* ===================================================================================================== *
 * Requêtes de son
 * ===================================================================================================== */

/* PostponedPlay::fs_bPlay (0x1f3840) : l'original diffère le départ à la synchronisation suivante ; ici la voix
 * part tout de suite (l'état « en cours » est le même pour le jeu) */
static int r3snd_bTrace(void);

static ubiS32 r3snd_lPlay(r3snd_tdstType *p_stType, r3snd_tdstActor *p_stActor, r3snd_tdstExtra *p_stExtra,
                          r3snd_tdstEvent *p_stEvent, ubiS32 lPriority, r3snd_tdfnEnd p_fnEnd)
{
    R3SND_PlayDesc stDesc;
    r3snd_tdstInstance *p_stInstance;
    R3_intptr_t lObject = p_stActor->lObject;

    memset(&stDesc, 0, sizeof stDesc);
    stDesc.ulEventId = p_stEvent->ulId;
    stDesc.ulResId = p_stEvent->stInfo.ulResId;
    stDesc.lBus = p_stType->lBus;
    stDesc.lPriority = lPriority;
    stDesc.xPitchCoef = 1.0f;
    stDesc.st3D.bAudible = 1;
    stDesc.b3D = (ubiU8)(lObject != R3SND_C_lNoObject);
    if (r3snd_stCaps.bWants3D && stDesc.b3D) {
        r3snd_tdfnObjectSwitch p_fnSwitch = (r3snd_tdfnObjectSwitch)p_stType->a_p_fnRet[R3SND_C_lRetSwitch];
        r3snd_tdfnObjectExtraCoef p_fnCoef = (r3snd_tdfnObjectExtraCoef)p_stType->a_p_fnRet[R3SND_C_lRetExtraCoef];

        r3snd_vObject3D(p_stType, lObject, p_stExtra->lChannel, &stDesc.st3D);
        if (p_fnSwitch != NULL)
            stDesc.lSwitch = p_fnSwitch(lObject, 1);
        if (p_fnCoef != NULL) {
            ubiS32 lSpeed = 0, lCoefB = 0, lCoefC = 0;

            stDesc.xPitchCoef = (float)p_fnCoef(lObject, (ubiS32)p_stEvent->ulId, &lSpeed, &lCoefB, &lCoefC)
                / R3SND_C_xFixedOne;
        }
    }
    /* Portage : un thème redemandé sur le même canal moins de 2 s après son départ garde l'instance qui joue (sa
     * poignée est rendue). Au début d'un niveau, fn_vInitLevelLoop lance le thème d'ambiance, puis l'IA du niveau le
     * redemande ; le gestionnaire de thème (themeprog : SetNewTheme) fait alors un fondu et repart du début. Dans
     * l'original, les deux lectures partent ensemble à la synchronisation suivante (PostponedPlay) et l'ouverture ne
     * s'entend qu'une fois ; ici la première jouait pendant la fin du chargement (~1 s) : ouverture entendue deux
     * fois (intro_10). Un thème redemandé plus tard (après une mort…) repart, comme dans l'original. */
    if (p_stEvent->stInfo.bIsTheme) {
        r3snd_tdstInstance *p_stOld;
        uint64_t ullNow = R3SYS_TimeMonotonicUs();

        for (p_stOld = p_stExtra->p_stFirst; p_stOld != NULL; p_stOld = p_stOld->p_stNext)
            if (p_stOld->p_stEvent == p_stEvent && !p_stOld->bPaused && r3snd_bInstanceAlive(p_stOld)
                && ullNow - p_stOld->ullStartUs < 2000000u) {
                if (r3snd_bTrace())
                    printf("[son] thème %08x redemandé %.2f s après son départ : instance %d gardée\n", p_stEvent->ulId,
                           (double)(ullNow - p_stOld->ullStartUs) / 1e6, (int)p_stOld->lHandle);
                return p_stOld->lHandle;
            }
    }
    p_stInstance = malloc(sizeof *p_stInstance);
    if (p_stInstance == NULL)
        return R3SND_C_lNoHandle;
    p_stInstance->ullStartUs = R3SYS_TimeMonotonicUs();
    p_stInstance->hVoice = R3SND_Play(&stDesc);
    if (p_stInstance->hVoice == 0) {
        free(p_stInstance);
        return R3SND_C_lNoHandle;
    }
    p_stInstance->lHandle = r3snd_lNextHandle++;
    p_stInstance->p_stEvent = p_stEvent;
    p_stInstance->p_stRes = r3snd_p_stEventRes(p_stEvent);
    p_stInstance->p_fnEnd = p_fnEnd;
    p_stInstance->bPaused = 0;
    p_stInstance->p_stNext = p_stExtra->p_stFirst;
    p_stExtra->p_stFirst = p_stInstance;
    return p_stInstance->lHandle;
}

/* 0x1e3950 : retient le thème musical (événement « jouer » dont la ressource est un thème) */
static void r3snd_vStoreCurrentTheme(r3snd_tdstEvent *p_stEvent)
{
    if (p_stEvent != NULL && p_stEvent->stData.lType == R3SND_EVT_PLAY && p_stEvent->stInfo.bIsTheme)
        SND_g_hCurrentTheme = (SND_tduRefEvt)(uintptr_t)p_stEvent;
}

/* R3_SOUND_TRACE=1 : chaque requête (événement, type d'objet sonore, objet, canal, résultat) sur la sortie */
char *getenv(const char *szName);
static int r3snd_bTrace(void)
{
    static int iTrace = -1;

    if (iTrace < 0) {
        const char *sz = getenv("R3_SOUND_TRACE");
        iTrace = sz != NULL && sz[0] != '\0' && sz[0] != '0';
    }
    return iTrace;
}

static ubiS32 r3snd_lSendRequest(R3_intptr_t lObject, R3_intptr_t lVoice, ubiS32 lType, void *hEvent,
                                 ubiS32 lPriority, void (*p_fnEnd)(ubiS32));

/* 0x1e3000 : requête de son. lObject : objet sonore (superobjet, -1 : aucun) ; lVoice : objet du canal (-1) ;
 * lType : type d'objet sonore (SND_g_lObjectType…) ; hEvent : événement (pointeur rendu par
 * SND_fn_pstGetBlockEventFromId, éventuellement réduit à 32 bits) ; p_fnEnd : appelée avec la poignée à la fin.
 * Rend la poignée du son (>= 2), 1 pour un événement d'arrêt exécuté, -2 sinon ; la retient dans
 * SND_g_lCurrentSoundHandle (sauf si la section du module est occupée). */
ubiS32 SND_fn_s32SendRequestSound(R3_intptr_t lObject, R3_intptr_t lVoice, ubiS32 lType, void *hEvent, ubiS32 lPriority,
                                  void (*p_fnEnd)(ubiS32))
{
    ubiS32 lResult = r3snd_lSendRequest(lObject, lVoice, lType, hEvent, lPriority, p_fnEnd);

    if (r3snd_bTrace()) {
        r3snd_tdstEvent *p_stEvent = r3snd_p_stEventFromRef((uintptr_t)hEvent);

        printf("[son] requête évt %08x (genre %d%s) type %d objet %08x canal %08x -> %d\n",
               p_stEvent != NULL ? p_stEvent->ulId : 0xFFFFFFFFu, p_stEvent != NULL ? (int)p_stEvent->stData.lType : -9,
               p_stEvent != NULL && p_stEvent->stInfo.bIsTheme ? ", thème" : "", (int)lType, (unsigned)lObject,
               (unsigned)lVoice, (int)lResult);
        if (p_stEvent == NULL && hEvent != NULL)
            printf("[son]   référence inconnue %016llx\n", (unsigned long long)(uintptr_t)hEvent);
    }
    return lResult;
}

static ubiS32 r3snd_lSendRequest(R3_intptr_t lObject, R3_intptr_t lVoice, ubiS32 lType, void *hEvent,
                                 ubiS32 lPriority, void (*p_fnEnd)(ubiS32))
{
    ubiS32 lResult = R3SND_C_lNoHandle;
    r3snd_tdstEvent *p_stEvent;
    r3snd_tdstType *p_stType;
    r3snd_tdstActor *p_stActor;
    r3snd_tdstExtra *p_stExtra;

    if (!r3snd_bTryEnter())
        return R3SND_C_lNoHandle;
    p_stEvent = r3snd_p_stEventFromRef((uintptr_t)hEvent);
    if (p_stEvent == NULL)
        goto done;
    if (lType == SND_g_lObjectTypeAmbiance)
        r3snd_vStoreCurrentTheme(p_stEvent);
    switch (p_stEvent->stData.lType) {
    case R3SND_EVT_STOP_ALL:
        SND_fn_vKillAllObjectTypeSound(R3SND_C_lAll);
        R3SND_StopAll();                     /* et le thème (ReInit du gestionnaire de thème) */
        lResult = 1;
        break;
    case R3SND_EVT_STOP:
        p_stType = r3snd_p_stFindType(lType);
        p_stActor = p_stType != NULL ? r3snd_p_stFindActor(p_stType, lObject) : NULL;
        p_stExtra = p_stActor != NULL ? r3snd_p_stFindExtra(p_stActor, lVoice, NULL) : NULL;
        if (p_stExtra != NULL) {
            r3snd_bExecuteExtra(p_stExtra, SND_C_lActionStop, r3snd_p_stEventRes(p_stEvent));
            lResult = 1;
        }
        break;
    case 0: case 2: case 3: case 4: case 6: {
        SND_tdstSoundSemaphore *p_stSem = NULL;

        /* sémaphore de l'événement : créé au besoin, maximum forcé à 1 */
        if (p_stEvent->stData.xSemaphore != 0.0f)
            p_stSem = mfn_poAddSoundSemaphore__19CSoundSemaphoreContFll(r3snd_aucSemaphoreCont,
                                                                        (ubiS32)p_stEvent->stData.xSemaphore, 1);
        if (p_stSem != NULL && r3snd_bSemaphoreFull(p_stSem)) {
            if (r3snd_bTrace())
                printf("[son] requête évt %08x refusée : sémaphore d'événement %d plein (poignée %d)\n",
                       p_stEvent->ulId, (int)p_stSem->lId,
                       p_stSem->p_stFirst != NULL ? (int)p_stSem->p_stFirst->lHandle : -1);
            break;
        }
        p_stType = r3snd_p_stFindType(lType);
        if (p_stType == NULL)
            break;
        p_stActor = r3snd_p_stGetActor(p_stType, lObject);
        p_stExtra = p_stActor != NULL ? r3snd_p_stGetExtra(p_stActor, lVoice, p_stEvent) : NULL;
        if (p_stExtra == NULL)
            break;
        lResult = r3snd_lPlay(p_stType, p_stActor, p_stExtra, p_stEvent, lPriority, p_fnEnd);
        if (lResult != R3SND_C_lNoHandle && p_stSem != NULL)
            r3snd_bAddRequest(p_stSem, lObject, lType, lResult);
        break;
    }
    default:
        break;
    }
done:
    SND_g_lCurrentSoundHandle = lResult;
    r3snd_vLeave();
    return lResult;
}

/* 0x1e3380 : requête limitée par le sémaphore lSemaphore (refusée s'il est plein) */
ubiS32 SND_fn_s32SendRequestSemaphoreSound(ubiS32 lSemaphore, R3_intptr_t lObject, R3_intptr_t lVoice, ubiS32 lType,
                                           void *hEvent, ubiS32 lPriority, void (*p_fnEnd)(ubiS32))
{
    SND_tdstSoundSemaphore *p_stSem;
    ubiS32 lHandle = R3SND_C_lNoHandle;

    if (!r3snd_bTryEnter())
        return R3SND_C_lNoHandle;
    p_stSem = r3snd_p_stFindSemaphore(lSemaphore);
    if (p_stSem == NULL || !r3snd_bSemaphoreFull(p_stSem)) {
        lHandle = SND_fn_s32SendRequestSound(lObject, lVoice, lType, hEvent, lPriority, p_fnEnd);
        if (p_stSem != NULL && lHandle != R3SND_C_lNoHandle)
            r3snd_bAddRequest(p_stSem, lObject, lType, lHandle);
    } else if (r3snd_bTrace()) {
        r3snd_tdstEvent *p_stEvent = r3snd_p_stEventFromRef((uintptr_t)hEvent);

        printf("[son] requête évt %08x refusée : sémaphore %d plein\n",
               p_stEvent != NULL ? p_stEvent->ulId : 0xFFFFFFFFu, (int)lSemaphore);
    }
    r3snd_vLeave();
    return lHandle;
}

/* 0x1e3270 : jingle sur la ligne lLine (réduite de moitié tant qu'il joue) */
ubiS32 SND_fn_s32SendRequestJingle(R3_intptr_t lObject, R3_intptr_t lVoice, ubiS32 lType, void *hEvent, ubiS32 lPriority,
                                   void (*p_fnEnd)(ubiS32), ubiS32 lLine)
{
    ubiS32 lHandle;

    if (!r3snd_bTryEnter())
        return R3SND_C_lNoHandle;
    lHandle = SND_fn_s32SendRequestSound(lObject, lVoice, lType, hEvent, lPriority, p_fnEnd);
    if (lHandle != R3SND_C_lNoHandle)
        r3snd_vAddJingle(lObject, lType, lHandle, lLine);
    r3snd_vLeave();
    return lHandle;
}

/* 0x1e2d50, 0x1e2a40, 0x1e2a00, 0x1e28c0, 0x1e1380 : fonctions vides dans le portage Mac (volume d'un événement,
 * effet Doppler, stéréo, fondu de la musique, dossier du logiciel) */
void SND_fn_vChangeVolumeSound(R3_intptr_t lObject, ubiS32 lEvent, ubiS32 lType, ubiS32 lVolume)
{
    (void)lObject; (void)lEvent; (void)lType; (void)lVolume;
}
void SND_fn_vSetDopplerFactorSound(ubiS32 lFactor) { (void)lFactor; }
void SND_fn_vSetStereoSound(ubiS32 bStereo) { (void)bStereo; }
void SND_fn_vSetMusicFadeOut(MTH_tdxReal xFadeOut) { (void)xFadeOut; }
void SND_fn_vSetSoftDirectory(const char *szPath) { (void)szPath; }

/* 0x1e3810 : met de côté le thème en cours s'il joue encore sur le canal « sans objet » du type ambiance ;
 * sinon l'oublie */
void SND_fn_vSaveLastTheme(void)
{
    r3snd_tdstEvent *p_stTheme;
    r3snd_tdstType *p_stType;
    r3snd_tdstActor *p_stActor;
    r3snd_tdstExtra *p_stExtra;
    ubiU8 bPlaying = 0;

    SND_g_hSavedTheme = 0;
    if (SND_g_hCurrentTheme == 0)
        return;
    p_stType = r3snd_p_stFindType(SND_g_lObjectTypeAmbiance);
    p_stActor = p_stType != NULL ? r3snd_p_stFindActor(p_stType, R3SND_C_lNoObject) : NULL;
    p_stExtra = p_stActor != NULL ? r3snd_p_stFindExtra(p_stActor, R3SND_C_lNoObject, NULL) : NULL;
    if (p_stExtra == NULL)
        return;
    p_stTheme = r3snd_p_stEventFromRef((uintptr_t)SND_g_hCurrentTheme);
    if (p_stTheme != NULL)
        bPlaying = fn_bIsSoundPlaying__16CExtraEventActorFPQ24usnd8CResData(&p_stExtra->stGame,
                                                                            r3snd_p_stEventRes(p_stTheme));
    if (bPlaying)
        SND_g_hSavedTheme = SND_g_hCurrentTheme;
    else
        SND_g_hCurrentTheme = 0;
}

/* Sons finis : retirés de leur canal (fonction de fin appelée) ; positions 3D mises à jour */
static void r3snd_vSynchroActors(void)
{
    r3snd_tdstType *p_stType;

    for (p_stType = r3snd_p_stFirstType; p_stType != NULL; p_stType = p_stType->p_stNext) {
        SND_tdstLinkActor *pActor;

        for (pActor = p_stType->stGame.pFirstActor; pActor != NULL; pActor = pActor->pNext) {
            r3snd_tdstActor *p_stActor = (r3snd_tdstActor *)pActor;
            SND_tdstExtraEventActor *pExtra;

            for (pExtra = pActor->pFirstExtraEvent; pExtra != NULL; pExtra = pExtra->pNext) {
                r3snd_tdstExtra *p_stExtra = (r3snd_tdstExtra *)pExtra;
                r3snd_tdstInstance *p_stInstance = p_stExtra->p_stFirst;

                while (p_stInstance != NULL) {
                    r3snd_tdstInstance *p_stNext = p_stInstance->p_stNext;

                    if (!r3snd_bInstanceAlive(p_stInstance)) {
                        r3snd_vRemoveInstance(p_stExtra, p_stInstance);
                    } else if (r3snd_stCaps.bWants3D && p_stActor->lObject != R3SND_C_lNoObject
                               && !p_stInstance->bPaused) {
                        R3SND_Voice3D st3D;

                        r3snd_vObject3D(p_stType, p_stActor->lObject, p_stExtra->lChannel, &st3D);
                        R3SND_SetVoice3D(p_stInstance->hVoice, &st3D);
                    }
                    p_stInstance = p_stNext;
                }
            }
        }
    }
}

/* Marqueurs : phonème de la voix (SND_g_cLastMarker, lèvres), marqueurs musicaux (emplacements du jeu).
 * AI_tdstMusicMarkerSlot (src/ai_fn1/ai_fn1.h, dont les déclarations SND_ diffèrent de celles de ce fichier) : 40
 * octets dans les données, 48 en natif (copie du chargeur) */
typedef struct AI_tdstMusicMarkerSlot {
    char szName[0x20];                        /* +0x00 nom de l'emplacement (préfixe des marqueurs) */
    char *szMarker;                           /* +0x20 tampon : dernier marqueur reçu */
    ubiS32 lSize;                             /* +0x24 taille du tampon */
} AI_tdstMusicMarkerSlot;

/* R3_TRACE_MARKERS=1 : phonèmes et marqueurs musicaux reçus, état des emplacements */
static int r3snd_bTraceMarkers(void)
{
    static int iTrace = -1;

    if (iTrace < 0) {
        const char *sz = getenv("R3_TRACE_MARKERS");

        iTrace = sz != NULL && sz[0] != '\0' && sz[0] != '0';
    }
    return iTrace;
}

/* strnicmp de la bibliothèque C du portage Mac (MSL) : comparaison sans casse (ASCII) des n premiers caractères */
static int r3snd_iStrnicmp(const char *szA, const char *szB, R3_size_t ulSize)
{
    for (; ulSize > 0; ulSize--, szA++, szB++) {
        int a = (unsigned char)*szA, b = (unsigned char)*szB;

        if (a >= 'A' && a <= 'Z')
            a += 'a' - 'A';
        if (b >= 'A' && b <= 'Z')
            b += 'a' - 'A';
        if (a != b)
            return a - b;
        if (a == 0)
            break;
    }
    return 0;
}

/* Tampon d'un emplacement : vidé, puis reçoit le marqueur (taille − 1 caractères au plus, strncpy) */
static void r3snd_vFillMusicMarkerSlot(AI_tdstMusicMarkerSlot *p_stSlot, const char *szMarker)
{
    if (p_stSlot->szMarker == NULL || p_stSlot->lSize <= 0)
        return;                               /* écart : l'original écrirait quand même (aucun cas dans les données) */
    memset(p_stSlot->szMarker, 0, (R3_size_t)p_stSlot->lSize);
    strncpy(p_stSlot->szMarker, szMarker, (R3_size_t)(p_stSlot->lSize - 1));
}

/* 0x1e6ab0 CMusicMarkerNotifTarget::fv_vVarChanged : sMarker du Themeactor vient de recevoir szMarker (à chaque
 * affectation, même valeur comprise : CStringVar ne compare pas). Emplacements 0 à n−2 : tampon rempli si le nom de
 * l'emplacement est un préfixe du marqueur (strnicmp sur la longueur du nom ; nom vide : toujours) ; le dernier
 * emplacement reçoit toujours le marqueur. Sans emplacements (pointeur nul) : rien. */
static void r3snd_vMusicMarkerChanged(const char *szMarker)
{
    AI_tdstMusicMarkerSlot *a_stSlots = (AI_tdstMusicMarkerSlot *)SND_g_p_stMusicMarkerSlots;
    ubiS32 lNb = SND_g_iNbMusicMarkerSlots, i;

    if (a_stSlots == NULL)
        return;
    if (lNb <= 0)
        return;                               /* écart : l'original écrit l'emplacement −1 (hors du tableau) */
    for (i = 0; i < lNb - 1; i++) {
        const char *szName = a_stSlots[i].szName;
        R3_size_t ulLen = 0;

        while (ulLen < sizeof a_stSlots[i].szName && szName[ulLen] != '\0')
            ulLen++;
        if (r3snd_iStrnicmp(szName, szMarker, ulLen) == 0)
            r3snd_vFillMusicMarkerSlot(&a_stSlots[i], szMarker);
    }
    r3snd_vFillMusicMarkerSlot(&a_stSlots[lNb - 1], szMarker);
    if (r3snd_bTraceMarkers()) {
        printf("[son] marqueur « %s » :", szMarker);
        for (i = 0; i < lNb; i++)
            printf(" %d « %.32s »[%d]=« %s »", (int)i + 1, a_stSlots[i].szName, (int)a_stSlots[i].lSize,
                   a_stSlots[i].szMarker != NULL ? a_stSlots[i].szMarker : "(nul)");
        printf("\n");
    }
}

static void r3snd_vPollMarkers(void)
{
    R3SND_Marker stMarker;

    if (!r3snd_stCaps.bWantsMarkers)
        return;
    while (R3SND_PollMarker(&stMarker)) {
        if (stMarker.lKind == R3SND_MARKER_PHONEME) {
            SND_g_cLastMarker = (ubiS8)stMarker.lValue;
            if (r3snd_bTraceMarkers())
                printf("[son] phonème « %c » (voix %08x)\n", (char)stMarker.lValue, (unsigned)stMarker.hVoice);
        } else if (stMarker.lKind == R3SND_MARKER_MUSIC) {
            stMarker.szLabel[sizeof stMarker.szLabel - 1] = '\0';
            r3snd_vMusicMarkerChanged(stMarker.szLabel);
        }
    }
}

/* 0x1e2a80 : synchronisation d'une image (début de fn_vEngine) : micros, sons des acteurs, sémaphores, jingles,
 * puis le dorsal ; sautée si la section du module est occupée */
void SND_fn_vSynchroSound(void)
{
    if (!r3snd_bTryEnter())
        return;
    R3PROF_Begin(R3PROF_SON_ACTEURS);
    if (r3snd_stCaps.bWants3D)
        r3snd_vSynchroMicros();
    r3snd_vSynchroActors();
    r3snd_vSynchroSemaphores();
    r3snd_vSynchroJingles();
    R3PROF_End(R3PROF_SON_ACTEURS);
    R3PROF_Begin(R3PROF_SON_DORSAL);
    R3SND_Update();
    r3snd_vPollMarkers();
    R3PROF_End(R3PROF_SON_DORSAL);
    r3snd_vLeave();
}

/* 0x1f3440 : requêtes différées vidées (aucune ici : les voix partent à la requête) */
void fs_vEmpty__13PostponedPlayFv(void) {}

/* ===================================================================================================== *
 * Initialisation, données, banques
 * ===================================================================================================== */

/* Langue des voix d'après le code du portage Mac (même table que PLD_fn_vLoadFix : 00 et 99 anglais, 01 français,
 * 02 allemand, 03 italien, 06 espagnol) */
const char *R3_szLanguageCode(void);
static const char *r3snd_szVoiceLanguage(const char *szCode)
{
    static const char *const a2_szCodes[][2] = {{"01", "fr"}, {"02", "de"}, {"03", "it"}, {"06", "es"}};
    ubiU32 i;
    for (i = 0; i < sizeof a2_szCodes / sizeof a2_szCodes[0]; i++)
        if (strcmp(szCode, a2_szCodes[i][0]) == 0)
            return a2_szCodes[i][1];
    return "en";
}

/* 0x1db640 : une seule fois : sortie 44,1 kHz stéréo 16 bits, atténuation par défaut (8 et 64 en 16.16 ;
 * l'original les relit dans dll\SND_CPA.INI, [Options] SXD_DIST_SATUR et SXD_DIST_BACK) ; rend 3 */
ubiS32 SND_fn_iInitSound(const void *p_stInit)
{
    R3SND_InitParams stParams;
    SND_tdstRollOffParam stRollOff;
    ubiU32 ulStart = 0x80000u, ulEnd = 0x400000u;

    (void)p_stInit;
    if (SND_g_bSoundInitialized != 0)
        return SND_C_iSoundOk;
    stParams.ulSampleRate = 44100;
    stParams.ulChannels = 2;
    stParams.ulBitsPerSample = 16;
    R3SND_Init(&stParams);
    R3SND_SetLanguage(r3snd_szVoiceLanguage(R3_szLanguageCode()));
    R3SND_GetCaps(&r3snd_stCaps);
    R3SND_SetPan(r3snd_bPanOn);
    R3_CopyWord(&stRollOff.xStartDistance, &ulStart);
    R3_CopyWord(&stRollOff.xEndDistance, &ulEnd);
    stRollOff.ucFlag = 0;
    mfn_vSetDefaultRolloff__18CLinkTypeActorContFPC13_RollOffParam(mfn_roGetInstance__18CLinkTypeActorContFv(),
                                                                   &stRollOff);
    SND_g_bSoundInitialized = 1;
    return SND_C_iSoundOk;
}

/* 0x28fab0 (CL2PCCoreMgr) : arrêt du moteur */
void fs_vDesInit__Q24usnd12CL2PCCoreMgrFv(void)
{
    R3SND_Shutdown();
}

/* 0x28fa50 (CL2PCCoreMgr) : applique tout de suite les changements (pause, reprise) */
void fs_vUpdate__Q24usnd12CL2PCCoreMgrFv(void)
{
    R3SND_Update();
}

/* 0x1e1760 : dossier de données sonores ajouté */
ubiU8 SND_fn_bAddDataDirectory(const char *szDirectory)
{
    if (szDirectory == NULL)
        return 0;
    R3SND_AddDataDirectory(szDirectory);
    return 1;
}

/* 0x1e13c0 : dossiers oubliés, « . » remis */
void SND_fn_vPurgeDataDirectory(void)
{
    R3SND_ClearDataDirectories();
    R3SND_AddDataDirectory(".");
}

/* 0x1dfee0 : début d'un chargement (index du projet « Rayman3 ») */
ubiU8 SND_fn_bInitDataLoadSnd(const char *szName)
{
    return (ubiU8)(R3SND_BeginDataLoad(szName) != 0);
}

/* 0x1de750 */
ubiU8 SND_fn_bLoadBank(const char *szBank)
{
    return (ubiU8)(R3SND_LoadBank(szBank) != 0);
}

/* 0x1db930 : fin du chargement des banques (l'original vide aussi cache et index du chargeur) */
void SND_fn_vFinishLoad(const char *szBank)
{
    R3SND_FinishLoad(szBank);
}

/* 0x1de650 : banque déchargée ; caches vidés et thème oublié */
ubiU8 SND_fn_bUnloadBank(const char *szBank)
{
    ubiU8 bDone = (ubiU8)(R3SND_UnloadBank(szBank) != 0);

    R3SND_EndDataLoad();
    SND_fn_vClearLastTheme();
    return bDone;
}

/* 0x21e950, 0x21c020 (CIdObjLoader) : cache vidé (fin du chargement), index effacé (rien de plus ici) */
void fv_FlushCache__Q24usnd12CIdObjLoaderFv(void *pThis)
{
    (void)pThis;
    R3SND_EndDataLoad();
}

void f_vClearIndex__Q24usnd12CIdObjLoaderFv(void *pThis)
{
    (void)pThis;
}

/* 0x19dd00 — volumes par défaut des lignes et des options. L'original demande à CMacGame (méthode virtuelle 13,
 * code « nomu ») si la musique est coupée : ici le réglage « NoMusic » des préférences. Musique et voix à 0 dans
 * ce cas, sinon 90 et 127 ; bruitages, ambiance et menu à 90 ; volume des vidéos = bruitages. */
void fn_vInitDefaultValuesForSoundVolumes(void)
{
    R3_CString stName;
    ubiS32 bNoMusic;

    MAIN_fn_vConstructCString(&stName, "NoMusic");
    bNoMusic = R3_GetGameFlag(&stName) != 0;
    MAIN_fn_vDestroyCString(&stName);
    if (bNoMusic) {
        GAM_g_stOptions.lMusicVolume = 0;
        SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineMusic, 0);
        GAM_g_stOptions.lVoiceVolume = 0;
        SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineVoice, 0);
    } else {
        GAM_g_stOptions.lMusicVolume = 90;
        SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineMusic, 90);
        GAM_g_stOptions.lVoiceVolume = 127;
        SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineVoice, 127);
    }
    GAM_g_stOptions.lSoundVolume = 90;
    SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineSound, 90);
    VID_fn_vSetVideoSoundVolume((ubiU32)GAM_g_stOptions.lSoundVolume);
    GAM_g_stOptions.lAmbianceVolume = 90;
    SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineAmbiance, 90);
    GAM_g_stOptions.lMenuVolume = 90;
    SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineMenu, 90);
}


/* Volume du son des films (port/video/r3_video.h), en dB : réglage « bruitages » du jeu, rangé ×206 par
 * VIDSPE_fn_vSetVideoSoundVolume (src/vid/vid.c), converti par la table du son du jeu ; rend aussi la valeur brute */
float R3GLUE_xVideoVolumeDb(uint32_t *p_ulRaw)
{
    extern VIDSPE_tdstPlayer VIDSPE_g_stPlayer;
    ubiU32 ulVolume = VIDSPE_g_stPlayer.ulSoundVolume / 206u;
    if (p_ulRaw != NULL)
        *p_ulRaw = VIDSPE_g_stPlayer.ulSoundVolume;
    if (ulVolume > R3SND_C_lMaxVolume)
        ulVolume = R3SND_C_lMaxVolume;
    return SND_g_a_xIntToDecibel[ulVolume];
}
