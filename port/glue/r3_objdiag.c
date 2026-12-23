/*
 * port/glue/r3_objdiag.c — mise au point : liste des persos et super-objets du monde dynamique (R3_OBJ_DUMP=1),
 * écrite à chaque image capturée (R3_RENDER_CAPTURE, port/glue/d3d8.c). Une ligne par super-objet :
 * profondeur, type, noms (personnel, modèle, famille), position globale, drapeaux, masque d'affichage, état courant
 * et comportement en cours en décalages de zone (Z:0x…, à nommer avec build/hd/noms_<zone>.json).
 * R3_OBJ_HIDE=nom1,nom2 : n'affiche plus les persos dont le nom personnel (modèle pour un « always ») commence par l un de ces préfixes
 * (masque d'affichage mis à 0 à chaque image ; pour identifier un objet à l'écran).
 *
 * EN: port/glue/r3_objdiag.c — debugging: list of the characters and superobjects of the dynamic world
 * (R3_OBJ_DUMP=1), written at each captured frame (R3_RENDER_CAPTURE, port/glue/d3d8.c). One line per
 * superobject: depth, type, names (instance, model, family), global position, flags, display mask, current state
 * and current behavior as zone offsets (Z:0x…, to be named with build/hd/noms_<zone>.json).
 * R3_OBJ_HIDE=name1,name2: no longer displays the characters whose instance name (model for an "always") starts with
 * one of these prefixes
 * (display mask set to 0 at each frame; to identify an object on screen).
 */
#include "../../src/platform/r3_base.h"
#include "../../src/platform/r3_port.h"
#include "../../src/gam/gam_object.h"
#include "../../src/gam/gam_engine_struct.h"
#include "../loader/r3_loader.h"
#include <stdint.h>
#include <string.h>
char *getenv(const char *szName);

extern HIE_tdstSuperObject *GAM_g_hDynamicWorld;
extern HIE_tdstSuperObject *GAM_g_hInactiveDynamicWorld;
void *R3OBJ_g_pvCurrentSO;   /* super-objet en cours d'affichage (mise au point, R3_DRAW_PROBE)
                              * EN: superobject being displayed (debugging, R3_DRAW_PROBE) */
char *fn_szFindPersonalTypeNameOfPersonalType(ubiS32 lPersonalType);
r3l_world *R3N_fn_pWorld(void);
int R3D_bDebugProject(float x, float y, float z, float *p_fX, float *p_fY);

typedef struct r3od_tdstTypeElement {
    struct r3od_tdstTypeElement *hNextBrother;
    void *hPrevBrother;
    void *hFather;
    char *szName;
} r3od_tdstTypeElement;
typedef struct r3od_tdstTypeList {
    r3od_tdstTypeElement *hFirstElement;
    r3od_tdstTypeElement *hLastElement;
    ubiS32 lNumberOfElements;
} r3od_tdstTypeList;
typedef struct r3od_tdstObjectTypes {
    r3od_tdstTypeList stFamilyType, stModelType, stPersonalType;
} r3od_tdstObjectTypes;
extern r3od_tdstObjectTypes GAM_g_stObjectTypes;

static const char *r3od_szName(r3od_tdstTypeList *p_stList, ubiS32 lIndex)
{
    r3od_tdstTypeElement *h = p_stList->hFirstElement;
    if (lIndex < 0)
        return "-";
    if (lIndex >= 0x10000)
        lIndex -= 0x10000;
    while (h != NULL && lIndex-- > 0)
        h = h->hNextBrother;
    return h != NULL && h->szName != NULL ? h->szName : "?";
}

/* Décalage de zone (fichier) d'une adresse native ; "-" si hors des zones
 * EN: Zone offset (file) of a native address; "-" if outside the zones */
static const char *r3od_szOff(const void *p, char *sz)
{
    r3l_world *w = R3N_fn_pWorld();
    int iZ;
    if (p == NULL || w == NULL)
        return strcpy(sz, "0");
    for (iZ = 0; iZ < R3L_NZONES; iZ++) {
        r3l_zone *z = r3l_zone_get(w, iZ);
        size_t n;
        uint8_t *a;
        uint32_t i, st, en, un;
        const char *t;
        if (z == NULL)
            continue;
        a = r3l_zone_arena(z, &n);
        if ((const uint8_t *)p < a || (const uint8_t *)p >= a + n)
            continue;
        {
            uint32_t d = (uint32_t)((const uint8_t *)p - a), bu = 0, bs = 0;
            int bOk = 0;
            for (i = 0; r3l_debug_unit(z, i, &st, &en, &un, &t); i++)
                if (un <= d && (!bOk || un > bu)) {
                    bu = un;
                    bs = st;
                    bOk = 1;
                }
            if (bOk) {
                if (d == bu)
                    sprintf(sz, "%d:0x%x", iZ, bs);
                else
                    sprintf(sz, "%d:0x%x+n%x", iZ, bs, d - bu);
                return sz;
            }
        }
        sprintf(sz, "%d:a+0x%x", iZ, (unsigned)((const uint8_t *)p - a));
        return sz;
    }
    sprintf(sz, "%p", p);
    return sz;
}

static void r3od_vDumpSO(HIE_tdstSuperObject *hSO, int iDepth, int bHide, const char *szHide)
{
    for (; hSO != NULL; hSO = hSO->hNextBrother) {
        MAT_tdstTransformation *p_stG = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
        float x = 0, y = 0, z = 0;
        char szA[32], szB[32];
        if (p_stG != NULL) {
            x = p_stG->stTransformMatrix.stCol_3.xX;
            y = p_stG->stTransformMatrix.stCol_3.xY;
            z = p_stG->stTransformMatrix.stCol_3.xZ;
        }
        printf("[obj] %*s t=%x so=%p flags=%08x draw=%08x pos=(%.2f %.2f %.2f)", iDepth * 2, "",
               (unsigned)hSO->ulTypeOfLinkedObject, (void *)hSO, (unsigned)hSO->ulFlags, (unsigned)hSO->lDrawModeMask,
               x, y, z);
        {
            float sx, sy;
            if (p_stG != NULL && R3D_bDebugProject(x, y, z, &sx, &sy))
                printf(" screen=(%.0f %.0f)", sx, sy);
        }
        if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor && hSO->hLinkedObject != NULL) {
            tdstEngineObject *e = (tdstEngineObject *)hSO->hLinkedObject;
            tdstStandardGame *g = e->h_StandardGame;
            const char *szP = "?";
            if (g != NULL) {
                szP = g->otObjectPersonalType >= 0x10000 ? "(always)"
                                                         : r3od_szName(&GAM_g_stObjectTypes.stPersonalType,
                                                                       g->otObjectPersonalType);
                printf(" P=%s M=%s F=%s misc=%02x cb=%08x", szP,
                       r3od_szName(&GAM_g_stObjectTypes.stModelType, g->otObjectModelType),
                       r3od_szName(&GAM_g_stObjectTypes.stFamilyType, g->otObjectFamilyType), g->ucMiscFlags,
                       (unsigned)g->ulCustomBits);
            }
            if (e->h_3dData != NULL)
                printf(" st=%s", r3od_szOff(e->h_3dData->h_CurrentState, szA));
            if (e->h_Brain != NULL && e->h_Brain->p_stMind != NULL && e->h_Brain->p_stMind->p_stIntelligence != NULL)
                printf(" cp=%s", r3od_szOff(e->h_Brain->p_stMind->p_stIntelligence->p_stCurrentComport, szB));
            if (szHide != NULL && g != NULL) {
                const char *c = szHide;
                while (*c) {
                    size_t k = strcspn(c, ",");
                    if (k && strncmp(szP, c, k) == 0) {
                        hSO->lDrawModeMask = 0;
                        printf(" HIDDEN");
                    }
                    c += k;
                    if (*c == ',')
                        c++;
                }
            }
        }
        printf("\n");
        if (bHide)
            continue;
        r3od_vDumpSO(hSO->hFirstElement, iDepth + 1, bHide, NULL);
    }
}

/* Appelée à chaque image capturée | EN: Called at each captured frame */
void R3OBJ_vDump(ubiU32 ulFrame)
{
    const char *s = getenv("R3_OBJ_DUMP");
    if (s == NULL || *s == 0 || *s == '0' || GAM_g_hDynamicWorld == NULL)
        return;
    printf("[obj] ==== frame %u\n", (unsigned)ulFrame);
    r3od_vDumpSO(GAM_g_hDynamicWorld->hFirstElement, 0, 0, getenv("R3_OBJ_HIDE"));
    if (GAM_g_hInactiveDynamicWorld != NULL) {
        printf("[obj] ---- dynamic world inactive\n");
        r3od_vDumpSO(GAM_g_hInactiveDynamicWorld->hFirstElement, 0, 1, NULL);
    }
}

/* Appelée à chaque image : masque des persos R3_OBJ_HIDE
 * EN: Called at each frame: mask of the R3_OBJ_HIDE characters */
static void r3od_vHide(HIE_tdstSuperObject *hSO, const char *szHide)
{
    for (; hSO != NULL; hSO = hSO->hNextBrother) {
        if (hSO->ulTypeOfLinkedObject == HIE_C_ulActor && hSO->hLinkedObject != NULL &&
            ((tdstEngineObject *)hSO->hLinkedObject)->h_StandardGame != NULL) {
            tdstStandardGame *g = ((tdstEngineObject *)hSO->hLinkedObject)->h_StandardGame;
            const char *szP = g->otObjectPersonalType >= 0x10000
                                  ? r3od_szName(&GAM_g_stObjectTypes.stModelType, g->otObjectModelType)
                                  : r3od_szName(&GAM_g_stObjectTypes.stPersonalType, g->otObjectPersonalType);
            const char *c = szHide;
            while (*c) {
                size_t k = strcspn(c, ",");
                if ((k == 1 && *c == '*') || (k && strncmp(szP, c, k) == 0))
                    hSO->lDrawModeMask = 0;
                c += k;
                if (*c == ',')
                    c++;
            }
        }
        r3od_vHide(hSO->hFirstElement, szHide);
    }
}

void R3OBJ_vEachFrame(void)
{
    static int bRead;                          /* R3_OBJ_HIDE lu une fois (appelé à chaque trame)
                                                * EN: R3_OBJ_HIDE read once (called every frame) */
    static const char *s;
    if (!bRead) {
        s = getenv("R3_OBJ_HIDE");
        bRead = 1;
    }
    if (s != NULL && *s && GAM_g_hDynamicWorld != NULL && GAM_g_stEngineStructure.eEngineMode == 9)
        r3od_vHide(GAM_g_hDynamicWorld->hFirstElement, s);
}
