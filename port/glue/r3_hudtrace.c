/*
 * port/glue/r3_hudtrace.c — mise au point de l'interface pendant les cinématiques (appel avant chaque trame, au
 * pompage des messages ; rien ne change dans src/) :
 *  - R3_TRACE_HUD=1 : une ligne à chaque changement de l'état du format cinémascope (GAM_g_lCinemascopeState, taille,
 *    rapport) et de la visibilité du compteur à chiffres (AGO3_g_bDigitalScoreVisible, rangée 1) ;
 *  - R3_DEBUG_BIT=perso:bit@trame[;perso:bit@trame…] : met à 1, une fois par étape, le bit personnalisé « bit » (numérotation de l'IA, 1 à 64 ;
 *    33 et plus : ulAICustomBits) du perso nommé, à la trame donnée du niveau en cours (0 : dès que possible). Sert à
 *    déclencher une cinématique sans jouer jusqu'à elle (Intro_15, porte de fin : FRG_SwitchSwap_01:33) ;
 *  - R3_DEBUG_TP=perso:x,y,z@trame[;x,y,z@trame…] : téléporte le perso nommé (MEC_vInitTranslation, comme la
 *    procédure d'IA FixePositionPerso) aux trames données du niveau en cours, une étape après l'autre (Intro_15,
 *    devant l'interrupteur de la porte de fin : Rayman:358,75.5,6.5) ;
 *  - R3_DEBUG_WHERE=perso,… : position des persos nommés, une ligne toutes les 100 trames ;
 *  - R3_DEBUG_NOFN=id : vide l'entrée id de la table des fonctions de l'IA (comme une fonction non écrite : arguments
 *    sautés), pour rejouer l'état d'une version antérieure.
 *
 * EN: port/glue/r3_hudtrace.c — debugging of the interface during cinematics (call before each frame, at message
 * pumping; nothing changes in src/):
 *  - R3_TRACE_HUD=1: one line at each change of the cinemascope format state (GAM_g_lCinemascopeState, size,
 *    ratio) and of the visibility of the digit counter (AGO3_g_bDigitalScoreVisible, row 1);
 *  - R3_DEBUG_BIT=character:bit@frame[;character:bit@frame…]: sets to 1, once per step, the custom bit "bit" (AI
 *    numbering, 1 to 64;
 *    33 and up: ulAICustomBits) of the named character, at the given frame of the current level (0: as soon as
 *    possible). Used to trigger a cinematic without playing up to it (Intro_15, end door:
 *    FRG_SwitchSwap_01:33);
 *  - R3_DEBUG_TP=character:x,y,z@frame[;x,y,z@frame…]: teleports the named character (MEC_vInitTranslation,
 *    like the AI procedure FixePositionPerso) at the given frames of the current level, one step after the other
 *    (Intro_15, in front of the switch of the end door: Rayman:358,75.5,6.5);
 *  - R3_DEBUG_WHERE=character,…: position of the named characters, one line every 100 frames;
 *  - R3_DEBUG_NOFN=id: empties entry id of the AI function table (like an unwritten function: arguments
 *    skipped), to replay the state of an earlier version.
 */
#include "../../src/platform/r3_base.h"
#include "../../src/platform/r3_port.h"
#include "../../src/gam/gam_engine_struct.h"
#include "../../src/gam/gam_object.h"
#include <stdint.h>
#include <string.h>
#include "../../src/mth/mth.h"
#include "../../src/mat/mat.h"
#include "../../src/mec/mec.h"

double atof(const char *s);
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);

char *getenv(const char *szName);
int atoi(const char *s);
extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern ubiS32 GAM_g_lCinemascopeState;
extern ubiS32 GAM_g_a_lCinemascopeSize[2];
extern ubiU32 GAM_g_ulCinemascopeRatio;
extern ubiU32 AGO3_g_bDigitalScoreVisible;
extern ubiU32 AGO3_g_bScoreRow1Visible;

typedef struct r3htTypeElement {
    struct r3htTypeElement *hNextBrother;
    void *hPrevBrother;
    void *hFather;
    char *szName;
} r3htTypeElement;
typedef struct r3htTypeList {
    r3htTypeElement *hFirstElement;
    void *hLastElement;
    ubiS32 lNumberOfElements;
} r3htTypeList;
extern struct { r3htTypeList a_st[3]; } GAM_g_stObjectTypes;

static const char *r3ht_szName(HIE_tdstSuperObject *hSO)
{
    tdstEngineObject *p_stObj = M_hEngineObject(hSO);
    r3htTypeElement *h;
    ubiS32 lType, i;
    if (p_stObj == NULL || p_stObj->h_StandardGame == NULL)
        return "?";
    lType = p_stObj->h_StandardGame->otObjectPersonalType;
    if (lType < 0 || lType >= GAM_g_stObjectTypes.a_st[2].lNumberOfElements)
        return "?";
    h = GAM_g_stObjectTypes.a_st[2].hFirstElement;
    for (i = 0; i < lType && h; i++)
        h = h->hNextBrother;
    return h && h->szName ? h->szName : "?";
}

static void r3ht_vDebugBit(void)
{
    static int bInit, n, i;
    static char a_szPerso[16][64];
    static int a_iBit[16];
    static unsigned a_ulTrame[16];
    HIE_tdstSuperObject *hChild;
    if (!bInit) {
        const char *sz = getenv("R3_DEBUG_BIT");
        bInit = 1;
        /* étapes « perso:bit@trame » séparées par « ; » | EN: "character:bit@frame" steps separated by ";" */
        while (sz && *sz && n < 16) {
            const char *c = strchr(sz, ':'), *a = strchr(sz, '@'), *f = strchr(sz, ';');
            if (c == NULL || (f && c > f) || (size_t)(c - sz) >= sizeof(a_szPerso[0]))
                break;
            memcpy(a_szPerso[n], sz, (size_t)(c - sz));
            a_iBit[n] = atoi(c + 1);
            a_ulTrame[n] = (a && (!f || a < f)) ? (unsigned)atoi(a + 1) : 0;
            n++;
            sz = f ? f + 1 : NULL;
        }
    }
    if (i >= n || GAM_g_hDynamicWorld == NULL || GAM_g_stEngineStructure.eEngineMode != 9
        || GAM_g_stEngineStructure.ulTrameNumber < a_ulTrame[i])
        return;
    for (hChild = GAM_g_hDynamicWorld->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        tdstEngineObject *p_stObj = M_hEngineObject(hChild);
        int iBit = a_iBit[i];
        if (p_stObj == NULL || p_stObj->h_StandardGame == NULL || strcmp(r3ht_szName(hChild), a_szPerso[i]) != 0)
            continue;
        if (iBit >= 1 && iBit <= 32)
            p_stObj->h_StandardGame->ulCustomBits |= 1u << (iBit - 1);
        else if (iBit > 32 && iBit <= 64)
            p_stObj->h_StandardGame->ulAICustomBits |= 1u << (iBit - 33);
        printf("[hud] t%u bit %d de %s mis à 1\n", (unsigned)GAM_g_stEngineStructure.ulTrameNumber, iBit,
               a_szPerso[i]);
        i++;
        return;
    }
}

static void r3ht_vTrace(void)
{
    static int bInit, bOn;
    static ubiS32 a_l[5] = {0x7fffffff};
    ubiS32 a_lNow[5];
    if (!bInit) {
        const char *sz = getenv("R3_TRACE_HUD");
        bInit = 1;
        bOn = sz && *sz && *sz != '0';
    }
    if (!bOn)
        return;
    a_lNow[0] = GAM_g_lCinemascopeState;
    a_lNow[1] = GAM_g_a_lCinemascopeSize[1];
    a_lNow[2] = (ubiS32)GAM_g_ulCinemascopeRatio;
    a_lNow[3] = (ubiS32)AGO3_g_bDigitalScoreVisible;
    a_lNow[4] = (ubiS32)AGO3_g_bScoreRow1Visible;
    if (memcmp(a_l, a_lNow, sizeof(a_l)) == 0)
        return;
    memcpy(a_l, a_lNow, sizeof(a_l));
    printf("[hud] t%u scope=%d taille=%d rapport=%d score=%d rangee1=%d\n",
           (unsigned)GAM_g_stEngineStructure.ulTrameNumber, a_lNow[0], a_lNow[1], a_lNow[2], a_lNow[3], a_lNow[4]);
}

static void r3ht_vTeleport(void)
{
    static int bInit, n, i;
    static char szPerso[128];
    static MTH3D_tdstVector a_stPos[64];
    static unsigned a_ulTrame[64];
    HIE_tdstSuperObject *hChild;
    if (!bInit) {
        const char *sz = getenv("R3_DEBUG_TP"), *c;
        bInit = 1;
        if (sz == NULL || (c = strchr(sz, ':')) == NULL || (size_t)(c - sz) >= sizeof(szPerso))
            return;
        memcpy(szPerso, sz, (size_t)(c - sz));
        /* étapes « x,y,z@trame » séparées par « ; » | EN: "x,y,z@frame" steps separated by ";" */
        while (c && n < 64) {
            const char *e = c + 1, *a = strchr(e, '@'), *f = strchr(e, ';');
            a_stPos[n].xX = (float)atof(e);
            e = strchr(e, ',');
            a_stPos[n].xY = e ? (float)atof(e + 1) : 0.0f;
            e = e ? strchr(e + 1, ',') : NULL;
            a_stPos[n].xZ = e ? (float)atof(e + 1) : 0.0f;
            a_ulTrame[n] = (a && (!f || a < f)) ? (unsigned)atoi(a + 1) : 0;
            n++;
            c = f;
        }
    }
    if (i >= n || GAM_g_hDynamicWorld == NULL || GAM_g_stEngineStructure.eEngineMode != 9
        || GAM_g_stEngineStructure.ulTrameNumber < a_ulTrame[i])
        return;
    for (hChild = GAM_g_hDynamicWorld->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        tdstEngineObject *p_stObj = M_hEngineObject(hChild);
        DNM_stDynamics *p_stDyn;
        if (p_stObj == NULL || p_stObj->h_Dynam == NULL || strcmp(r3ht_szName(hChild), szPerso) != 0)
            continue;
        p_stDyn = fn_p_stDynamGetDynamics(p_stObj->h_Dynam);
        if (p_stDyn == NULL)
            continue;
        MEC_vInitTranslation(p_stDyn, hChild, &a_stPos[i]);
        printf("[hud] t%u %s téléporté en (%.2f %.2f %.2f)\n", (unsigned)GAM_g_stEngineStructure.ulTrameNumber,
               szPerso, a_stPos[i].xX, a_stPos[i].xY, a_stPos[i].xZ);
        i++;
        return;
    }
}

static void r3ht_vWhere(void)
{
    static int bInit;
    static const char *szList;
    HIE_tdstSuperObject *hChild;
    if (!bInit) {
        bInit = 1;
        szList = getenv("R3_DEBUG_WHERE");
    }
    if (szList == NULL || GAM_g_hDynamicWorld == NULL || GAM_g_stEngineStructure.eEngineMode != 9
        || GAM_g_stEngineStructure.ulTrameNumber % 100 != 0)
        return;
    for (hChild = GAM_g_hDynamicWorld->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        const char *szN = r3ht_szName(hChild);
        MAT_tdstTransformation *m = (MAT_tdstTransformation *)hChild->hGlobalMatrix;
        size_t k = strlen(szN);
        const char *f = strstr(szList, szN);
        if (m == NULL || k == 0 || f == NULL || (f != szList && f[-1] != ',') || (f[k] != 0 && f[k] != ','))
            continue;
        printf("[hud] t%u où %s (%.2f %.2f %.2f)\n", (unsigned)GAM_g_stEngineStructure.ulTrameNumber, szN,
               m->stTransformMatrix.stCol_3.xX, m->stTransformMatrix.stCol_3.xY, m->stTransformMatrix.stCol_3.xZ);
    }
}

typedef struct r3htFunctionTableEntry {
    void *p_fnFunction;
    ubiU8 ucFlags;
    ubiU8 aPad05[3];
} r3htFunctionTableEntry;
extern r3htFunctionTableEntry AI_g_a_stFunctionTable[];

void R3GLUE_vDebugHud(void)
{
    static int bNoFn;
    if (!bNoFn) {
        const char *sz = getenv("R3_DEBUG_NOFN");
        bNoFn = 1;
        if (sz && *sz) {
            AI_g_a_stFunctionTable[atoi(sz)].p_fnFunction = NULL;
            printf("[hud] fonction d'IA %d vidée\n", atoi(sz));
        }
    }
    r3ht_vTeleport();
    r3ht_vWhere();
    r3ht_vDebugBit();
    r3ht_vTrace();
}
