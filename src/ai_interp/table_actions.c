/*
 * table_actions.c — table d'actions d'une intelligence (entrées prises et libérées par les règles), paramètres
 * par défaut d'une méta-action, et « simulation » de l'allocation d'un esprit : découpage d'un tampon déjà
 * réservé en intelligence, réflexe, tables d'actions et variables de conception, recopiés d'un autre esprit.
 * Globales : src/ai_interp/globals.tsv.
 *
 * EN: table_actions.c — action table of an intelligence (entries taken and released by the rules), default
 * parameters of a meta-action, and "simulation" of a mind's allocation: carving an already reserved buffer
 * into intelligence, reflex, action tables and design variables, copied from another mind.
 * Globals: src/ai_interp/globals.tsv.
 */
#include "ai_interp.h"
#include "../platform/r3_port.h"

extern ubiU8 AI_g_bActionFromTable;
extern ubiU8 AI_g_ucActionResultFlags;

char *szGetMetaActionTypeInParamFromId(ubiS32 eMetaActionId);
void fn_vSetActionParamlValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO, ubiS32 lValue);
void fn_vSetActionParamxValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO, MTH_tdxReal xValue);
void fn_vSetActionParamp_stVertex(ubiU8 ucParam, HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stVertex);
void fn_vSetActionParamStateValue(ubiU8 ucParam, HIE_tdstSuperObject *hSO, void *hState);

/* Remet une entrée à l'état « libre » (les deux drapeaux recopiés des globales, nœud et règle nuls) ; l'original
 * relit le tableau des entrées à chaque écriture
 * EN: Puts an entry back in the "free" state (both flags copied from the globals, node and rule zero); the
 * original re-reads the entry array on each write */
static void fn_vFreeActionTableEntry(tdstIntelligence *p_stIntell, ubiU8 ucEntry)
{
    p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].bNewAction = AI_g_bActionFromTable;
    p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].ucResultFlags = AI_g_ucActionResultFlags;
    p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].bUsed = 0;
    p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].p_stNode = NULL;
    p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].ucRule = 0;
    memset(p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].a_uParam, 0,
           sizeof(p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].a_uParam));
}

/* 0x70b40 — libère toutes les entrées de la table d'actions | EN: frees all the entries of the action table */
void fn_vInitActionTable(tdstIntelligence *p_stIntell)
{
    ubiU8 ucEntry, ucNbEntries;

    p_stIntell->p_stActionTable->ucNbEntriesUsed = 0;
    p_stIntell->p_stActionTable->ucCurrentEntry = 0;
    ucNbEntries = p_stIntell->p_stActionTable->ucNbEntries;
    for (ucEntry = 0; ucEntry < ucNbEntries; ucEntry++)
        fn_vFreeActionTableEntry(p_stIntell, ucEntry);
}

/* 0x70c70 — libère les entrées prises par l'emploi du temps (règle 0). Le nombre d'entrées utilisées devient le
 * nombre total d'entrées moins les entrées libérées, et la boucle s'arrête d'autant plus tôt (fidèle à
 * l'original)
 * EN: frees the entries taken by the schedule (rule 0). The number of used entries becomes the total number of
 * entries minus the freed entries, and the loop stops that much earlier (faithful to the original) */
void fn_vUnuseAllRulesFromSchedule(tdstIntelligence *p_stIntell)
{
    tdstActionTable *p_stTable = p_stIntell->p_stActionTable;
    tdstActionTableEntry *p_stEntry;
    ubiU8 ucEntry, ucCount;

    if (p_stTable->ucNbEntriesUsed == 0)
        return;
    ucCount = p_stTable->ucNbEntries;
    p_stEntry = p_stTable->d_stActionTableEntry;
    for (ucEntry = 0; ucCount > ucEntry; ucEntry++, p_stEntry++) {
        if (p_stEntry->bUsed && p_stEntry->ucRule == 0) {
            fn_vFreeActionTableEntry(p_stIntell, ucEntry);
            ucCount--;
        }
    }
    p_stIntell->p_stActionTable->ucNbEntriesUsed = ucCount;
}

/* 0x70dd0 — libère les entrées prises par les règles de numéro supérieur à ucRule
 * EN: frees the entries taken by the rules with a number higher than ucRule */
void fn_vUnuseAllRulesWhichHaveGreaterNumRule(tdstIntelligence *p_stIntell, ubiU8 ucRule)
{
    tdstActionTable *p_stTable = p_stIntell->p_stActionTable;
    tdstActionTableEntry *p_stEntry;
    ubiU8 ucEntry, ucNbEntries = p_stTable->ucNbEntries;

    if (p_stTable->ucNbEntriesUsed == 0)
        return;
    p_stEntry = p_stTable->d_stActionTableEntry;
    for (ucEntry = 0; ucEntry < ucNbEntries; ucEntry++, p_stEntry++) {
        if (p_stEntry->bUsed && p_stEntry->ucRule > ucRule) {
            fn_vFreeActionTableEntry(p_stIntell, ucEntry);
            p_stIntell->p_stActionTable->ucNbEntriesUsed--;
        }
    }
}

/* 0x70f40 — libère l'entrée courante si elle est prise | EN: frees the current entry if it is taken */
void fn_vUnuseCurrentActionTableEntry(tdstIntelligence *p_stIntell)
{
    ubiU8 ucEntry = p_stIntell->p_stActionTable->ucCurrentEntry;

    if (!p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].bUsed)
        return;
    fn_vFreeActionTableEntry(p_stIntell, ucEntry);
    p_stIntell->p_stActionTable->ucNbEntriesUsed--;
}

/* 0x71060 — prend l'entrée courante pour l'action p_stNode de la règle ucRule, si elle est libre
 * EN: takes the current entry for action p_stNode of rule ucRule, if it is free */
void fn_vUseCurrentActionTableEntry(tdstIntelligence *p_stIntell, ubiU8 ucRule, tdstNodeInterpret *p_stNode)
{
    ubiU8 ucEntry = p_stIntell->p_stActionTable->ucCurrentEntry;

    if (p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].bUsed)
        return;
    p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].bNewAction = AI_g_bActionFromTable;
    p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].ucResultFlags = AI_g_ucActionResultFlags;
    p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].bUsed = 1;
    p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].p_stNode = p_stNode;
    p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].ucRule = ucRule;
    memset(p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].a_uParam, 0,
           sizeof(p_stIntell->p_stActionTable->d_stActionTableEntry[ucEntry].a_uParam));
    p_stIntell->p_stActionTable->ucNbEntriesUsed++;
}

/* Types des paramètres d'une méta-action (chaîne de szGetMetaActionTypeInParamFromId, une lettre par paramètre)
 * EN: Types of a meta-action's parameters (string from szGetMetaActionTypeInParamFromId, one letter per
 * parameter) */
#define AI_C_cActionParamLong 'L'
#define AI_C_cActionParamReal 'X'
#define AI_C_cActionParamVertex 'V'
#define AI_C_cActionParamState 'A'

/* 0x702b0 — initialisation par défaut d'une méta-action : évalue un argument par paramètre et le range dans la
 * table d'actions selon le type annoncé (lettre mise en majuscule)
 * EN: default initialization of a meta-action: evaluates one argument per parameter and stores it in the action
 * table according to the announced type (letter uppercased) */
tdstNodeInterpret *fn_p_stDefaultActionInit(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    const char *szTypes = szGetMetaActionTypeInParamFromId(p_stNode[-1].lParam);
    ubiU8 ucNbParams = (ubiU8)strlen(szTypes);
    tdstGetSetParam stParam;
    ubiU8 ucParam;
    int iType;

    for (ucParam = 0; ucParam < ucNbParams; ucParam++) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        iType = (ubiS8)MSL_M_iToUpper(MSL_g_p_stCurrentLocale->p_stCtypeComponent, (ubiS8)szTypes[ucParam]);
        if (iType == AI_C_cActionParamLong) {
            fn_vSetActionParamlValue(ucParam, hSO, stParam.eType == AI_C_eGetSetTypeReal ?
                                                       R3_FloatToS32(stParam.uParam.xValue) : stParam.uParam.lValue);
        } else if (iType == AI_C_cActionParamReal) {
            fn_vSetActionParamxValue(ucParam, hSO, stParam.eType == AI_C_eGetSetTypeReal ?
                                                       stParam.uParam.xValue : (MTH_tdxReal)stParam.uParam.lValue);
        } else if (iType == AI_C_cActionParamVertex) {
            fn_vSetActionParamp_stVertex(ucParam, hSO, &stParam.uParam.stVector);
        } else if (iType == AI_C_cActionParamState) {
            fn_vSetActionParamStateValue(ucParam, hSO, stParam.uParam.pValue);
        }
    }
    return p_stNode;
}

/* ---- Allocation « simulée » d'un esprit dans un tampon ----
 * EN: ---- "Simulated" allocation of a mind in a buffer ---- */

#ifndef R3_NATIVE
#define AI_C_ulActionTableHeaderSize 8
#else
/* natif : l'en-tête de la table (un pointeur puis trois octets) fait 16 octets
 * EN: native: the table header (a pointer then three bytes) is 16 bytes */
#define AI_C_ulActionTableHeaderSize sizeof(tdstActionTable)
#endif

/* 0x71a40 — découpe dans *p_p_cBuffer une table d'actions de ucNbEntries entrées libres ; NULL si aucune
 * EN: carves from *p_p_cBuffer an action table of ucNbEntries free entries; NULL if none */
tdstActionTable *fn_p_stSimulateAllocActionTable(char **p_p_cBuffer, ubiU8 ucNbEntries)
{
    tdstActionTable *p_stTable;
    tdstActionTableEntry *d_stEntries;
    ubiU8 ucEntry;

    if (ucNbEntries == 0)
        return NULL;
    p_stTable = (tdstActionTable *)*p_p_cBuffer;
    memset(p_stTable, 0, AI_C_ulActionTableHeaderSize);
    *p_p_cBuffer += AI_C_ulActionTableHeaderSize;
    p_stTable->ucNbEntries = ucNbEntries;
    d_stEntries = (tdstActionTableEntry *)*p_p_cBuffer;
    memset(d_stEntries, 0, ucNbEntries * sizeof(tdstActionTableEntry));
    *p_p_cBuffer += ucNbEntries * sizeof(tdstActionTableEntry);
    p_stTable->d_stActionTableEntry = d_stEntries;
    p_stTable->ucNbEntriesUsed = 0;
    p_stTable->ucCurrentEntry = 0;
    for (ucEntry = 0; ucEntry < ucNbEntries; ucEntry++) {
        d_stEntries[ucEntry].bNewAction = AI_g_bActionFromTable;
        d_stEntries[ucEntry].ucResultFlags = AI_g_ucActionResultFlags;
    }
    return p_stTable;
}

/* Intelligence (ou réflexe) découpée dans le tampon pour le script *p_p_stScript du modèle ; NULL si le script
 * n'a pas de comportement
 * EN: Intelligence (or reflex) carved from the buffer for script *p_p_stScript of the model; NULL if the script
 * has no behavior */
static tdstIntelligence *fn_p_stSimulateAllocIntelligence(char **p_p_cBuffer, void **p_p_stScript)
{
    tdstScriptAI *p_stScript = (tdstScriptAI *)*p_p_stScript;
    ubiU8 ucNbEntries = p_stScript->ucActionTableNbEntry;
    tdstIntelligence *p_stIntell = NULL;

    if (p_stScript->ulNbComport != 0) {
        p_stIntell = (tdstIntelligence *)*p_p_cBuffer;
        memset(p_stIntell, 0, sizeof(tdstIntelligence));
        *p_p_cBuffer += sizeof(tdstIntelligence);
        p_stIntell->p_stScriptAI = p_p_stScript;
        p_stIntell->p_stInitComport = ((tdstScriptAI *)*p_p_stScript)->p_stComportInitDefault;
        p_stIntell->p_stActionTable = fn_p_stSimulateAllocActionTable(p_p_cBuffer, ucNbEntries);
    }
    return p_stIntell;
}

#ifdef R3_NATIVE
/* natif : dans l'original, l'esprit d'un emplacement « always » est suivi, dans les données du niveau, d'un tampon
 * réservé à sa taille 32 bits, où fn_vSimulateMindAllocationFromAnotherMind découpe intelligence, réflexe, tables
 * d'actions et variables. Le chargeur natif traduit l'esprit seul (20 → 40 octets) : ce qui le suit appartient à
 * d'autres structures, et les structures natives sont plus grandes. Le tampon est donc pris à part, gardé par
 * esprit (un emplacement est réutilisé à chaque création) et agrandi au besoin.
 *
 * EN: native: in the original, the mind of an "always" slot is followed, in the level data, by a buffer reserved
 * at its 32-bit size, where fn_vSimulateMindAllocationFromAnotherMind carves intelligence, reflex, action
 * tables and variables. The native loader translates the mind alone (20 → 40 bytes): what follows it belongs
 * to other structures, and the native structures are larger. The buffer is therefore taken separately, kept
 * per mind (a slot is reused at each creation) and enlarged if needed. */
#define AI_C_ulNativeMindBuffers 1024

typedef struct AI_tdstNativeMindBuffer {
    AI_tdstMind *p_stMind;
    char *p_cBuffer;
    R3_size_t ulSize;
} AI_tdstNativeMindBuffer;

static AI_tdstNativeMindBuffer AI_g_a_stNativeMindBuffers[AI_C_ulNativeMindBuffers];

static char *AI_fn_p_cNativeZeroAlloc(R3_size_t ulSize)
{
    char *p_cBuffer = (char *)malloc(ulSize);

    if (p_cBuffer != NULL)
        memset(p_cBuffer, 0, ulSize);
    return p_cBuffer;
}

static R3_size_t AI_fn_ulNativeIntelligenceSize(void *p_stScript)
{
    tdstScriptAI *p_stScriptAI = (tdstScriptAI *)p_stScript;
    R3_size_t ulSize;

    if (p_stScriptAI == NULL || p_stScriptAI->ulNbComport == 0)
        return 0;
    ulSize = sizeof(tdstIntelligence);
    if (p_stScriptAI->ucActionTableNbEntry != 0)
        ulSize += AI_C_ulActionTableHeaderSize + p_stScriptAI->ucActionTableNbEntry * sizeof(tdstActionTableEntry);
    return ulSize;
}

static char *AI_fn_p_cNativeMindBuffer(AI_tdstMind *p_stMind, AI_tdstMind *p_stSrcMind)
{
    AI_tdstAIModel *p_stModel = p_stSrcMind->p_stAIModel;
    AI_tdstNativeMindBuffer *p_stSlot = NULL;
    R3_size_t ulSize = 16;
    ubiU32 i;

    if (p_stModel == NULL)
        return NULL;
    ulSize += AI_fn_ulNativeIntelligenceSize(p_stModel->p_stScriptAIIntell);
    ulSize += AI_fn_ulNativeIntelligenceSize(p_stModel->p_stScriptAIReflex);
    if (p_stModel->p_stDsgVar != NULL && p_stModel->p_stDsgVar->ulSize != 0)
        ulSize += sizeof(tdstDsgMem) + 2 * (R3_size_t)p_stModel->p_stDsgVar->ulSize + 16;
    for (i = 0; i < AI_C_ulNativeMindBuffers; i++) {
        if (AI_g_a_stNativeMindBuffers[i].p_stMind == p_stMind) {
            p_stSlot = &AI_g_a_stNativeMindBuffers[i];
            break;
        }
        if (p_stSlot == NULL && AI_g_a_stNativeMindBuffers[i].p_stMind == NULL)
            p_stSlot = &AI_g_a_stNativeMindBuffers[i];
    }
    if (p_stSlot == NULL)                     /* table pleine : tampon non gardé | EN: table full: buffer not kept */
        return AI_fn_p_cNativeZeroAlloc(ulSize);
    if (p_stSlot->ulSize < ulSize) {
        /* l'ancien tampon n'est pas libéré : l'esprit d'avant peut encore être lu pendant cette trame
         * EN: the old buffer is not freed: the previous mind may still be read during this frame */
        p_stSlot->p_cBuffer = AI_fn_p_cNativeZeroAlloc(ulSize);
        p_stSlot->ulSize = p_stSlot->p_cBuffer != NULL ? ulSize : 0;
    }
    p_stSlot->p_stMind = p_stMind;
    return p_stSlot->p_cBuffer;
}
#endif

/* 0x715d0 — construit l'esprit p_stMind dans le tampon qui le suit, sur le modèle de p_stSrcMind : intelligence,
 * réflexe (comportement initial repris), variables de conception (valeurs initiales recopiées, ou valeurs par
 * défaut du modèle)
 * EN: builds mind p_stMind in the buffer that follows it, on the model of p_stSrcMind: intelligence, reflex
 * (initial behavior taken over), design variables (initial values copied, or the model's default values) */
void fn_vSimulateMindAllocationFromAnotherMind(AI_tdstMind *p_stSrcMind, AI_tdstMind *p_stMind)
{
    char *p_cBuffer;
    AI_tdstAIModel *p_stModel;
    tdstDsgVar **p_p_stDsgVar;
    tdstDsgMem *p_stDsgMem;
    ubiU32 ulSize;
    char *p_cData;

    if (p_stSrcMind == NULL || p_stMind == NULL)
        return;
#ifndef R3_NATIVE
    p_cBuffer = (char *)p_stMind + sizeof(AI_tdstMind);
#else
    p_cBuffer = AI_fn_p_cNativeMindBuffer(p_stMind, p_stSrcMind);
    if (p_cBuffer == NULL)
        return;
#endif
    p_stModel = p_stSrcMind->p_stAIModel;
    p_stMind->p_stAIModel = p_stModel;

    /* intelligence (le comportement initial est recopié deux fois quand le modèle a un script)
     * EN: intelligence (the initial behavior is copied twice when the model has a script) */
    if (p_stModel->p_stScriptAIIntell != NULL) {
        p_stMind->p_stIntelligence = fn_p_stSimulateAllocIntelligence(&p_cBuffer, &p_stModel->p_stScriptAIIntell);
        if (p_stSrcMind->p_stIntelligence != NULL)
            p_stMind->p_stIntelligence->p_stInitComport = p_stSrcMind->p_stIntelligence->p_stInitComport;
    } else {
        p_stMind->p_stIntelligence = NULL;
    }
    if (p_stSrcMind->p_stIntelligence != NULL)
        p_stMind->p_stIntelligence->p_stInitComport = p_stSrcMind->p_stIntelligence->p_stInitComport;

    /* réflexe | EN: reflex */
    if (p_stModel->p_stScriptAIReflex != NULL) {
        p_stMind->p_stReflex = fn_p_stSimulateAllocIntelligence(&p_cBuffer, &p_stModel->p_stScriptAIReflex);
        if (p_stSrcMind->p_stReflex != NULL)
            p_stMind->p_stReflex->p_stInitComport = p_stSrcMind->p_stReflex->p_stInitComport;
    } else {
        p_stMind->p_stReflex = NULL;
    }

    /* variables de conception | EN: design variables */
    p_stMind->p_stDsgMem = NULL;
    p_p_stDsgVar = &p_stMind->p_stAIModel->p_stDsgVar;
    if (*p_p_stDsgVar != NULL && (ulSize = (*p_p_stDsgVar)->ulSize) != 0) {
        p_stDsgMem = (tdstDsgMem *)p_cBuffer;
        memset(p_stDsgMem, 0, sizeof(tdstDsgMem));
        p_cBuffer += sizeof(tdstDsgMem);
        p_stDsgMem->p_p_stDsgVar = p_p_stDsgVar;
        p_stDsgMem->p_cDsgMemBufferInit = NULL;
        p_cData = p_cBuffer;
        p_cBuffer += ulSize;
        memset(p_cData, 0, ulSize);
        p_stDsgMem->p_cDsgMemBuffer = p_cData;
        p_stMind->p_stDsgMem = p_stDsgMem;
        *p_stDsgMem->p_p_stDsgVar = *p_stSrcMind->p_stDsgMem->p_p_stDsgVar;
        if (p_stSrcMind->p_stDsgMem->p_cDsgMemBufferInit != NULL) {
            p_cData = p_cBuffer;
            ulSize = p_stMind->p_stAIModel->p_stDsgVar->ulSize;
            p_cBuffer += ulSize;
            memset(p_cData, 0, ulSize);
            p_stMind->p_stDsgMem->p_cDsgMemBufferInit = p_cData;
            AI_M_vCopyBySize(p_stMind->p_stDsgMem->p_cDsgMemBufferInit, p_stSrcMind->p_stDsgMem->p_cDsgMemBufferInit,
                             (ubiS32)p_stMind->p_stAIModel->p_stDsgVar->ulSize);
        }
    }

    /* comportements courants = comportement initial | EN: current behaviors = initial behavior */
    if (p_stMind->p_stIntelligence != NULL) {
        p_stMind->p_stIntelligence->p_stCurrentComport = p_stMind->p_stIntelligence->p_stInitComport;
        p_stMind->p_stIntelligence->p_stPrevComport = p_stMind->p_stIntelligence->p_stInitComport;
    }
    if (p_stMind->p_stReflex != NULL) {
        p_stMind->p_stReflex->p_stCurrentComport = p_stMind->p_stReflex->p_stInitComport;
        p_stMind->p_stReflex->p_stPrevComport = p_stMind->p_stReflex->p_stInitComport;
    }

    /* valeurs courantes des variables : valeurs initiales, sinon valeurs par défaut du modèle
     * EN: current values of the variables: initial values, otherwise the model's default values */
    p_stDsgMem = p_stMind->p_stDsgMem;
    if (p_stDsgMem == NULL)
        return;
    if (p_stDsgMem->p_cDsgMemBufferInit == NULL)
        AI_M_vCopyBySize(p_stDsgMem->p_cDsgMemBuffer, p_stMind->p_stAIModel->p_stDsgVar->p_cDsgMemDefaultInit,
                         (ubiS32)p_stMind->p_stAIModel->p_stDsgVar->ulSize);
    else
        AI_M_vCopyBySize(p_stDsgMem->p_cDsgMemBuffer, p_stDsgMem->p_cDsgMemBufferInit,
                         (ubiS32)p_stMind->p_stAIModel->p_stDsgVar->ulSize);
}
