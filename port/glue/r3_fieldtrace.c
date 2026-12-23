/*
 * port/glue/r3_fieldtrace.c — mise au point des champs du moteur écrits ou lus par l'IA (« perso.champ = … ») et
 * des erreurs Erm. Appelé par src/ai_fn2/operateurs.c (natif seulement) :
 * - toujours, juste avant l'erreur « champ » de fn_p_stAffectOperator (fatale : le jeu se ferme) ;
 * - pour chaque lecture ou écriture de champ si R3_TRACE_FIELD=1.
 * Ligne : trame, opération, numéro du champ, résultat, valeur (entier/réel/vecteur, type), perso qui exécute le
 * script et perso visé, modèle d'IA (clé de build/hd/noms_<zone>.json), comportements en cours (règle, réflexe),
 * nœud du script (décalage Mac). Rien ne change dans le code PowerPC.
 *
 * EN: port/glue/r3_fieldtrace.c — debugging of the engine fields written or read by the AI ("character.field = …")
 * and of Erm errors. Called by src/ai_fn2/operateurs.c (native only):
 * - always, just before the "field" error of fn_p_stAffectOperator (fatal: the game closes);
 * - for each field read or write if R3_TRACE_FIELD=1.
 * Line: frame, operation, field number, result, value (integer/float/vector, type), character running the
 * script and targeted character, AI model (key of build/hd/noms_<zone>.json), current behaviors (rule, reflex),
 * script node (Mac offset). Nothing changes in the PowerPC code.
 */
#include "../../src/platform/r3_base.h"
#include "../../src/platform/r3_port.h"
#include "../../src/gam/gam_engine_struct.h"
#include "../../src/gam/gam_object.h"
#include "../../src/ai/ai.h"
#include <stdint.h>
#include <string.h>

char *getenv(const char *szName);

int R3N_fn_bMacOffsetOf(const void *p, int *p_iZone, uint32_t *p_ulOff);

typedef struct r3ftTypeElement {
    struct r3ftTypeElement *hNextBrother;
    void *hPrevBrother;
    void *hFather;
    char *szName;
} r3ftTypeElement;
typedef struct r3ftTypeList {
    r3ftTypeElement *hFirstElement;
    void *hLastElement;
    ubiS32 lNumberOfElements;
} r3ftTypeList;
extern struct { r3ftTypeList a_st[3]; } GAM_g_stObjectTypes;

static const char *r3ft_szName(HIE_tdstSuperObject *hSO)
{
    tdstEngineObject *p_stObj;
    r3ftTypeElement *h;
    ubiS32 i, lType;

    if (hSO == NULL)
        return "(nul)";
    p_stObj = M_hEngineObject(hSO);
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

static long r3ft_lComport(AI_tdstMind *p_stMind, int bReflex)
{
    tdstIntelligence *p_stI = bReflex ? p_stMind->p_stReflex : p_stMind->p_stIntelligence;
    tdstScriptAI *p_stScript = (tdstScriptAI *)(bReflex ? p_stMind->p_stAIModel->p_stScriptAIReflex
                                                        : p_stMind->p_stAIModel->p_stScriptAIIntell);
    if (p_stI == NULL || p_stI->p_stCurrentComport == NULL || p_stScript == NULL || p_stScript->d_stComport == NULL)
        return -1;
    return (long)(p_stI->p_stCurrentComport - p_stScript->d_stComport);
}

void R3N_fn_vTraceField(const char *szOp, ubiS32 eField, ubiS32 lResult, HIE_tdstSuperObject *hSO,
                        HIE_tdstSuperObject *hTarget, const tdstGetSetParam *p_stParam, const void *p_vNode,
                        int bError)
{
    static int iOn = -1;
    tdstEngineObject *p_stObj;
    AI_tdstMind *p_stMind = NULL;
    int iZone = -1, iNodeZone = -1;
    uint32_t ulOff = 0, ulNodeOff = 0;
    const MTH3D_tdstVector *p_stV = &p_stParam->uParam.stVector;

    if (iOn < 0) {
        const char *sz = getenv("R3_TRACE_FIELD");
        iOn = sz != NULL && sz[0] == '1';
    }
    if (!bError && !iOn)
        return;
    p_stObj = hSO ? M_hEngineObject(hSO) : NULL;
    if (p_stObj && p_stObj->h_Brain)
        p_stMind = p_stObj->h_Brain->p_stMind;
    if (p_stMind && p_stMind->p_stAIModel)
        R3N_fn_bMacOffsetOf(p_stMind->p_stAIModel, &iZone, &ulOff);
    R3N_fn_bMacOffsetOf(p_vNode, &iNodeZone, &ulNodeOff);
    printf("[champ] t%u %s%s champ=%d rendu=%d valeur=(%d | %g %g %g) type=%d perso=%s cible=%s modele=z%d:0x%x "
           "regle=%ld reflexe=%ld noeud=z%d:0x%x\n",
           (unsigned)GAM_g_stEngineStructure.ulTrameNumber, bError ? "ERREUR " : "", szOp, (int)eField,
           (int)lResult, (int)p_stParam->uParam.lValue, p_stV->xX, p_stV->xY, p_stV->xZ, (int)p_stParam->eType,
           r3ft_szName(hSO), r3ft_szName(hTarget), iZone, (unsigned)ulOff,
           p_stMind && p_stMind->p_stAIModel ? r3ft_lComport(p_stMind, 0) : -1L,
           p_stMind && p_stMind->p_stAIModel ? r3ft_lComport(p_stMind, 1) : -1L, iNodeZone, (unsigned)ulNodeOff);
    if (bError)
        fflush(NULL);
}
