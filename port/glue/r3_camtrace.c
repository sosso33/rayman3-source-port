/*
 * port/glue/r3_camtrace.c — mise au point (R3_TRACE_CAM=1) : à chaque trame du moteur (appel avant la trame, au
 * pompage des messages), pour chaque acteur actif du monde dynamique, une ligne quand son comportement d'IA change :
 * trame, nom du perso, décalage Mac de son modèle d'IA (clé de build/hd/noms_<zone>.json), indice du comportement.
 * Pour les caméras (h_Cineinfo non nul), une ligne quand les drapeaux d'IA (uwIAFlags de hCurrent / hWork,
 * ucVolIAFlags, eState) ou leurs variables de conception 25, 26, 27, 28, 64, 75 (StdCam : 25 « mode Mario actif »,
 * 64 mode demandé, 17 = CHR_Mario, 3 = ODA_Mario) changent, et toutes les R3_TRACE_CAM_EVERY trames (60 par défaut ;
 * 0 : jamais) leur position et celle du joueur principal. R3_TRACE_DSG=perso:i,j,… : variables de conception i, j…
 * d'un perso (8 octets bruts) à chaque changement. Noms des comportements : script de post-traitement qui lit
 * build/hd/noms_<zone>.json (« modele=zZONE:DÉCALAGE regle|reflexe INDICE »). Rien ne change dans src/.
 *
 * EN: port/glue/r3_camtrace.c — debugging (R3_TRACE_CAM=1): at each engine frame (call before the frame, at
 * message pumping), for each active actor of the dynamic world, one line when its AI behavior changes:
 * frame, character name, Mac offset of its AI model (key of build/hd/noms_<zone>.json), behavior index.
 * For cameras (non-null h_Cineinfo), one line when the AI flags (uwIAFlags of hCurrent / hWork, ucVolIAFlags,
 * eState) or their design variables 25, 26, 27, 28, 64, 75 (StdCam: 25 "Mario mode active", 64 requested mode,
 * 17 = CHR_Mario, 3 = ODA_Mario) change, and every R3_TRACE_CAM_EVERY frames (60 by default; 0: never) their
 * position and that of the main player. R3_TRACE_DSG=character:i,j,…: design variables i, j… of a character
 * (8 raw bytes) at each change. Behavior names: post-processing script that reads build/hd/noms_<zone>.json
 * ("modele=zZONE:OFFSET regle|reflexe INDEX"). Nothing changes in src/.
 */
#include "../../src/platform/r3_base.h"
#include "../../src/platform/r3_port.h"
#include "../../src/gam/gam_engine_struct.h"
#include "../../src/gam/gam_object.h"
#include "../../src/ai/ai.h"
#include "../../src/cam/cam_types.h"
#include "../../src/mth/mth.h"
#include "../../src/mat/mat.h"
#include "../../src/mec/mec.h"
#include "../../src/cs/cs_types.h"
#include <stdint.h>
#include <string.h>

char *getenv(const char *szName);
int atoi(const char *s);
extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
/* listes des types d'objets (src/ai_engine/objects.c) : parcours protégé (un perso « always » a un indice >= 0x10000)
 * EN: object type lists (src/ai_engine/objects.c): protected walk (an "always" character has an index >= 0x10000) */
typedef struct r3ctTypeElement {
    struct r3ctTypeElement *hNextBrother;
    void *hPrevBrother;
    void *hFather;
    char *szName;
} r3ctTypeElement;
typedef struct r3ctTypeList {
    r3ctTypeElement *hFirstElement;
    void *hLastElement;
    ubiS32 lNumberOfElements;
} r3ctTypeList;
extern struct { r3ctTypeList a_st[3]; } GAM_g_stObjectTypes;
static char *fn_szFindPersonalTypeNameOfPersonalType(ubiS32 lPersonalType)
{
    r3ctTypeElement *h = GAM_g_stObjectTypes.a_st[2].hFirstElement;
    ubiS32 i;
    if (lPersonalType < 0 || lPersonalType >= GAM_g_stObjectTypes.a_st[2].lNumberOfElements)
        return NULL;
    for (i = 0; i < lPersonalType && h; i++)
        h = h->hNextBrother;
    return h ? h->szName : NULL;
}
int R3N_fn_bMacOffsetOf(const void *p, int *p_iZone, uint32_t *p_ulOff);
HIE_tdstSuperObject *fn_h_SectInfoGetCurrentSector(void *p_stSectInfo);

#define R3CT_C_lMax 256
static struct {
    HIE_tdstSuperObject *hSO;
    tdstComport *p_stComport;
    tdstComport *p_stReflex;
    ubiU16 uwCur, uwWork;
    ubiU8 ucVol;
    ubiS32 eState;
    ubiU8 a_ucDsg[8];
} r3ct_g_a_st[R3CT_C_lMax];
static int r3ct_g_n;

static const char *r3ct_szName(HIE_tdstSuperObject *hSO)
{
    tdstEngineObject *p_stObj = M_hEngineObject(hSO);
    const char *sz = NULL;
    if (p_stObj && p_stObj->h_StandardGame)
        sz = fn_szFindPersonalTypeNameOfPersonalType(p_stObj->h_StandardGame->otObjectPersonalType);
    return sz ? sz : "?";
}

static void r3ct_vComport(const char *szKind, HIE_tdstSuperObject *hSO, AI_tdstMind *p_stMind, int bReflex,
                          tdstComport *p_stComport)
{
    tdstScriptAI *p_stScript;
    int iZone = -1;
    uint32_t ulOff = 0;
    long lIndex = -1;

    p_stScript = (tdstScriptAI *)(bReflex ? p_stMind->p_stAIModel->p_stScriptAIReflex
                                          : p_stMind->p_stAIModel->p_stScriptAIIntell);
    if (p_stScript && p_stComport && p_stScript->d_stComport)
        lIndex = (long)(p_stComport - p_stScript->d_stComport);
    R3N_fn_bMacOffsetOf(p_stMind->p_stAIModel, &iZone, &ulOff);
    printf("[cam] t%u %s %s modele=z%d:0x%x %s %ld\n", (unsigned)GAM_g_stEngineStructure.ulTrameNumber, szKind,
           r3ct_szName(hSO), iZone, (unsigned)ulOff, bReflex ? "reflexe" : "regle", lIndex);
}

/* R3_TRACE_DSG=perso:i,j,… : variables de conception i, j… du perso (8 octets bruts, ordre de l'hôte), à chaque
 * changement
 * EN: R3_TRACE_DSG=character:i,j,…: design variables i, j… of the character (8 raw bytes, host order), at each
 * change */
static void r3ct_vTraceDsg(HIE_tdstSuperObject *hSO, AI_tdstMind *p_stMind)
{
    static char szSpec[256];
    static int bInit, a_i[32], n;
    static unsigned long long a_ullPrev[32];
    const char *szName = r3ct_szName(hSO), *sz;
    char *p;
    tdstDsgVarInfo *p_stInfo;
    char *p_cBuf;
    int k, bChange = 0;
    unsigned long long a_ull[32];

    if (!bInit) {
        bInit = 1;
        sz = getenv("R3_TRACE_DSG");
        if (sz == NULL || strlen(sz) >= sizeof szSpec)
            return;
        strcpy(szSpec, sz);
        p = strchr(szSpec, ':');
        if (p == NULL)
            return;
        *p++ = 0;
        while (*p && n < 32) {
            a_i[n++] = atoi(p);
            while (*p && *p != ',')
                p++;
            if (*p)
                p++;
        }
    }
    if (n == 0 || strcmp(szName, szSpec) != 0 || !p_stMind->p_stDsgMem || !p_stMind->p_stAIModel->p_stDsgVar)
        return;
    p_stInfo = p_stMind->p_stAIModel->p_stDsgVar->p_stDsgVarInfo;
    p_cBuf = p_stMind->p_stDsgMem->p_cDsgMemBuffer;
    for (k = 0; k < n; k++) {
        memcpy(&a_ull[k], p_cBuf + p_stInfo[a_i[k]].ulOffsetInDsgMem, 8);
        bChange |= a_ull[k] != a_ullPrev[k];
        a_ullPrev[k] = a_ull[k];
    }
    if (!bChange)
        return;
    printf("[cam] t%u dsgv %s", (unsigned)GAM_g_stEngineStructure.ulTrameNumber, szName);
    for (k = 0; k < n; k++)
        printf(" %d(t%u)=%llx", a_i[k], (unsigned)p_stInfo[a_i[k]].eDsgVarTypeId, (unsigned long long)a_ull[k]);
    printf("\n");
}

void R3GLUE_vTraceCamera(void)
{
    static int iOn = -1, iEvery = 60;
    HIE_tdstSuperObject *hChild;
    int bPeriodic;

    if (iOn < 0) {
        const char *sz = getenv("R3_TRACE_CAM");
        iOn = sz != NULL && sz[0] == '1';
        sz = getenv("R3_TRACE_CAM_EVERY");
        if (sz)
            iEvery = atoi(sz);
    }
    if (!iOn || GAM_g_hDynamicWorld == NULL || GAM_g_stEngineStructure.eEngineMode != 9)
        return;
    bPeriodic = iEvery > 0 && GAM_g_stEngineStructure.ulTrameNumber % (ubiU32)iEvery == 0;
    for (hChild = GAM_g_hDynamicWorld->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        tdstEngineObject *p_stObj = M_hEngineObject(hChild);
        AI_tdstMind *p_stMind;
        int i;
        if (p_stObj == NULL)
            continue;
        for (i = 0; i < r3ct_g_n && r3ct_g_a_st[i].hSO != hChild; i++)
            ;
        if (i == r3ct_g_n) {
            if (r3ct_g_n == R3CT_C_lMax)
                continue;
            r3ct_g_n++;
            memset(&r3ct_g_a_st[i], 0, sizeof r3ct_g_a_st[i]);
            r3ct_g_a_st[i].hSO = hChild;
            r3ct_g_a_st[i].eState = -99;
        }
        p_stMind = p_stObj->h_Brain ? p_stObj->h_Brain->p_stMind : NULL;
        if (p_stMind && p_stMind->p_stAIModel) {
            tdstComport *p_stC = p_stMind->p_stIntelligence ? p_stMind->p_stIntelligence->p_stCurrentComport : NULL;
            tdstComport *p_stR = p_stMind->p_stReflex ? p_stMind->p_stReflex->p_stCurrentComport : NULL;
            if (p_stC != r3ct_g_a_st[i].p_stComport)
                r3ct_vComport("comport", hChild, p_stMind, 0, p_stC);
            if (p_stR != r3ct_g_a_st[i].p_stReflex)
                r3ct_vComport("comport", hChild, p_stMind, 1, p_stR);
            r3ct_g_a_st[i].p_stComport = p_stC;
            r3ct_vTraceDsg(hChild, p_stMind);
            r3ct_g_a_st[i].p_stReflex = p_stR;
        }
        if (p_stObj->h_Cineinfo) {
            tdstCineinfo *p_stCI = p_stObj->h_Cineinfo;
            ubiU16 uwCur = p_stCI->hCurrent ? p_stCI->hCurrent->uwIAFlags : 0;
            ubiU16 uwWork = p_stCI->hWork ? p_stCI->hWork->uwIAFlags : 0;
            if (uwCur != r3ct_g_a_st[i].uwCur || uwWork != r3ct_g_a_st[i].uwWork || p_stCI->ucVolIAFlags != r3ct_g_a_st[i].ucVol
                || p_stCI->eState != r3ct_g_a_st[i].eState)
                printf("[cam] t%u drapeaux %s cur=%04x work=%04x vol=%02x etat=%d\n",
                       (unsigned)GAM_g_stEngineStructure.ulTrameNumber, r3ct_szName(hChild), uwCur, uwWork,
                       p_stCI->ucVolIAFlags, (int)p_stCI->eState);
            r3ct_g_a_st[i].uwCur = uwCur;
            r3ct_g_a_st[i].uwWork = uwWork;
            r3ct_g_a_st[i].ucVol = p_stCI->ucVolIAFlags;
            r3ct_g_a_st[i].eState = p_stCI->eState;
            if (p_stMind && p_stMind->p_stDsgMem && p_stMind->p_stAIModel->p_stDsgVar) {
                static const int a_iIdx[6] = {25, 26, 27, 28, 64, 75};
                tdstDsgVarInfo *p_stInfo = p_stMind->p_stAIModel->p_stDsgVar->p_stDsgVarInfo;
                char *p_cBuf = p_stMind->p_stDsgMem->p_cDsgMemBuffer;
                int k, bChange = 0;
                ubiU8 a_uc[6];
                for (k = 0; k < 6; k++) {
                    a_uc[k] = (ubiU8)p_cBuf[p_stInfo[a_iIdx[k]].ulOffsetInDsgMem];
                    bChange |= a_uc[k] != r3ct_g_a_st[i].a_ucDsg[k];
                    r3ct_g_a_st[i].a_ucDsg[k] = a_uc[k];
                }
                if (bChange)
                    printf("[cam] t%u dsg %s 25=%u 26=%u 27=%u 28=%u 64=%u 75=%u\n",
                           (unsigned)GAM_g_stEngineStructure.ulTrameNumber, r3ct_szName(hChild), a_uc[0], a_uc[1],
                           a_uc[2], a_uc[3], a_uc[4], a_uc[5]);
            }
            if (bPeriodic && hChild->hGlobalMatrix) {
                MTH3D_tdstVector *p = (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hChild->hGlobalMatrix)->stTransformMatrix.stCol_3;
                HIE_tdstSuperObject *hTgt = p_stCI->hCurrent ? p_stCI->hCurrent->hSuperObjectTargeted : NULL;
                HIE_tdstSuperObject *hMain = GAM_g_stEngineStructure.a_hMainPlayer[0];
                MTH3D_tdstVector *q = hMain && hMain->hGlobalMatrix
                                          ? (MTH3D_tdstVector *)&((MAT_tdstTransformation *)hMain->hGlobalMatrix)->stTransformMatrix.stCol_3 : NULL;
                printf("[cam] t%u pos %s (%.2f %.2f %.2f) cible=%s joueur (%.2f %.2f %.2f)\n",
                       (unsigned)GAM_g_stEngineStructure.ulTrameNumber, r3ct_szName(hChild), p->xX, p->xY, p->xZ,
                       hTgt ? r3ct_szName(hTgt) : "-", q ? q->xX : 0.f, q ? q->xY : 0.f, q ? q->xZ : 0.f);
            }
        }
    }
}

/* R3_TRACE_POS=perso1,perso2… : à chaque trame (une fois), durée de la trame (ms), position globale et axes X et Y
 * de la matrice globale, état courant (décalage Mac) et comportement en cours des persos nommés. Pour mesurer un
 * tremblement image par image. Les « always » (poings, projectiles) n'ont pas de nom : « ? ». R3_TRACE_POS_DNM=1 :
 * en plus, drapeaux et vitesse de la mécanique, état du compte rendu de collision, secteur et zones ZDM
 * privilégiées (ulFBZdmPriviligedZones).
 *
 * EN: R3_TRACE_POS=character1,character2…: at each frame (once), frame duration (ms), global position and X and Y
 * axes of the global matrix, current state (Mac offset) and current behavior of the named characters. To measure
 * jitter frame by frame. "Always" objects (fists, projectiles) have no name: "?". R3_TRACE_POS_DNM=1: in
 * addition, flags and speed of the mechanics, state of the collision report, sector and privileged ZDM zones
 * (ulFBZdmPriviligedZones). */
void R3GLUE_vTracePos(void)
{
    static const char *szList;
    static int bInit;
    static ubiU32 ulLast = 0xffffffff;
    HIE_tdstSuperObject *hChild;
    if (!bInit) {
        bInit = 1;
        szList = getenv("R3_TRACE_POS");
    }
    if (szList == NULL || !*szList || GAM_g_hDynamicWorld == NULL || GAM_g_stEngineStructure.eEngineMode != 9
        || GAM_g_stEngineStructure.ulTrameNumber == ulLast)
        return;
    ulLast = GAM_g_stEngineStructure.ulTrameNumber;
    for (hChild = GAM_g_hDynamicWorld->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        tdstEngineObject *p_stObj = M_hEngineObject(hChild);
        const char *szN = r3ct_szName(hChild), *c = szList;
        int bMatch = 0;
        MAT_tdstTransformation *m;
        int iZ = -1, iZc = -1;
        uint32_t ulSt = 0, ulCp = 0;
        while (*c) {
            const char *e = strchr(c, ',');
            size_t k = e ? (size_t)(e - c) : strlen(c);
            if (k && strncmp(szN, c, k) == 0 && szN[k] == 0)
                bMatch = 1;
            c += k;
            if (*c == ',')
                c++;
        }
        if (!bMatch || p_stObj == NULL || hChild->hGlobalMatrix == NULL)
            continue;
        m = (MAT_tdstTransformation *)hChild->hGlobalMatrix;
        if (p_stObj->h_3dData)
            R3N_fn_bMacOffsetOf(p_stObj->h_3dData->h_CurrentState, &iZ, &ulSt);
        if (p_stObj->h_Brain && p_stObj->h_Brain->p_stMind && p_stObj->h_Brain->p_stMind->p_stIntelligence)
            R3N_fn_bMacOffsetOf(p_stObj->h_Brain->p_stMind->p_stIntelligence->p_stCurrentComport, &iZc, &ulCp);
        printf("[pos] t%u dt=%u %s p=(%.4f %.4f %.4f) x=(%.4f %.4f %.4f) y=(%.4f %.4f %.4f) st=z%d:%x cp=z%d:%x\n",
               (unsigned)GAM_g_stEngineStructure.ulTrameNumber, (unsigned)GAM_g_stEngineStructure.ulUsefulDeltaTime,
               szN, m->stTransformMatrix.stCol_3.xX, m->stTransformMatrix.stCol_3.xY, m->stTransformMatrix.stCol_3.xZ,
               m->stTransformMatrix.stCol_0.xX, m->stTransformMatrix.stCol_0.xY, m->stTransformMatrix.stCol_0.xZ,
               m->stTransformMatrix.stCol_1.xX, m->stTransformMatrix.stCol_1.xY, m->stTransformMatrix.stCol_1.xZ,
               iZ, (unsigned)ulSt, iZc, (unsigned)ulCp);
        if (getenv("R3_TRACE_POS_DNM")) {   /* mécanique, compte rendu, secteur, zones ZDM privilégiées
                                             * EN: mechanics, report, sector, privileged ZDM zones */
            DNM_stDynamics *p_stD = p_stObj->h_Dynam ? fn_p_stDynamGetDynamics(p_stObj->h_Dynam) : NULL;
            HIE_tdstSuperObject *hS = p_stObj->h_SectInfo ? fn_h_SectInfoGetCurrentSector(p_stObj->h_SectInfo) : NULL;
            int iZs = -1;
            uint32_t ulS = 0;
            if (hS)
                R3N_fn_bMacOffsetOf(hS->hLinkedObject, &iZs, &ulS);
            printf("[pos]   dnm fl=%08x end=%08x v=(%.3f %.3f %.3f) rep=%08x sect=z%d:%x zdmpriv=%08x\n",
                   p_stD ? (unsigned)p_stD->ulFlags : 0u, p_stD ? (unsigned)p_stD->ulEndFlags : 0u,
                   p_stD ? p_stD->m_stPreviousSpeed.xX : 0.f, p_stD ? p_stD->m_stPreviousSpeed.xY : 0.f,
                   p_stD ? p_stD->m_stPreviousSpeed.xZ : 0.f,
                   p_stD && p_stD->m_pstReport ? (unsigned)p_stD->m_pstReport->m_ulCurrSurfaceState : 0xffffffffu, iZs,
                   (unsigned)ulS, p_stObj->h_CollSet ? (unsigned)p_stObj->h_CollSet->ulFBZdmPriviligedZones : 0u);
        }
        if (p_stObj->h_3dData)
            printf("[pos]   anim fr=%.3f nfr=%u last=%.3f rate=%u\n", p_stObj->h_3dData->xCurrentFrame,
                   (unsigned)p_stObj->h_3dData->uwFrameNumber, p_stObj->h_3dData->xLastFrame,
                   (unsigned)p_stObj->h_3dData->ucFrameRate);
        {
            HIE_tdstSuperObject *hC = hChild->hFirstElement;
            int k;
            for (k = 0; hC != NULL && k < 4; hC = hC->hNextBrother, k++) {
                MAT_tdstTransformation *mc = (MAT_tdstTransformation *)hC->hGlobalMatrix;
                if (mc)
                    printf("[pos]   ch%d p=(%.4f %.4f %.4f) x=(%.4f %.4f %.4f)\n", k, mc->stTransformMatrix.stCol_3.xX,
                           mc->stTransformMatrix.stCol_3.xY, mc->stTransformMatrix.stCol_3.xZ,
                           mc->stTransformMatrix.stCol_0.xX, mc->stTransformMatrix.stCol_0.xY,
                           mc->stTransformMatrix.stCol_0.xZ);
            }
        }
    }
}
