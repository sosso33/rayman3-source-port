/*
 * procedures4.c — procédure de l'IA sur les sauvegardes (SAV2) : champs déclarés, valeurs rangées ou relues,
 * tableaux de variables du concepteur, écriture et lecture des parties sur le disque.
 * EN: procedures4.c — AI procedure on saves (SAV2): declared fields, values stored or reread,
 * designer variable arrays, writing and reading games on disk.
 */
#include "ai_fn1.h"
#include "../platform/r3_port.h"

/* Module SAV2 (src/sav2/sav2.h ne s'inclut pas avec ai_fn1.h)
 * EN: SAV2 module (src/sav2/sav2.h cannot be included with ai_fn1.h) */
void SAV2_fn_vFindGoodTypeAndOptionsFromString(char *szString, ubiS32 *p_eDataType, ubiU8 *p_ucSave,
                                               ubiU8 *p_ucPersistent);
void SAV2_fn_vDeclareAField(char *szName, ubiS32 eDataType, ubiU32 ulNumber, ubiU8 ucSave, ubiU8 ucPersistent);
void SAV2_fn_vDeleteAField(char *szName);
void SAV2_fn_vDeleteAllPipeline(void);
void SAV2_fn_vDeleteAllList(void);
void SAV2_fn_vSetASingleValue(char *szName, void *p_vValue);
void SAV2_fn_vSetAValueAtIndex(char *szName, ubiU32 ulIndex, void *p_vValue);
void SAV2_fn_vSetValueInPipeline(char *szName, void *p_vValue);
void SAV2_fn_vSetValueForSave(char *szName, void *p_vValue);
ubiS32 SAV2_fn_eGiveElementTypeFromAIType(ubiS32 eAIType);
ubiU8 SAV2_fn_bReadAllFromDisk(char *szName);
ubiU8 SAV2_fn_bRemoveSaveFromDisk(char *szName);
ubiU8 SAV2_fn_bActualizeExistingSave(void);
char *SAV2_fn_p_szGetSaveNameOfSaveNumber(ubiU8 ucSave);
void fn_vRequestSaveAllOnDisk(char *szName);
void fn_vR3StoreInitScore(void);

extern ubiU8 AI_g_ucR3Value854;
extern char M2D_g_szPlayerGameName[];

/* Identifiants des procédures (714 à 732) | EN: Procedure identifiers (714 to 732) */
#define AI_C_eProcSAV2DeclareField 714        /* nom, type et options (texte), nombre d'éléments
                                               * EN: name, type and options (text), number of elements */
#define AI_C_eProcSAV2DeleteField 715
#define AI_C_eProcSAV2DeleteAllPipeline 716
#define AI_C_eProcSAV2DeleteAllList 717
#define AI_C_eProcSAV2SetSingleValue 718
#define AI_C_eProcSAV2SetValueAtIndex 719
#define AI_C_eProcSAV2SetValueInPipeline 720
#define AI_C_eProcSAV2SetValueForSave 721
#define AI_C_eProcSAV2GetSingleValue 722      /* relue, puis l'élément est retiré du tuyau
                                               * EN: reread, then the element is removed from the pipe */
#define AI_C_eProcSAV2GetValueAtIndex 723
#define AI_C_eProcSAV2PutArray 724            /* tableau d'une variable du concepteur rangé dans un champ
                                               * EN: array of a designer variable stored in a field */
#define AI_C_eProcSAV2PutArrayPersistent 725  /* idem, champ persistant | EN: same, persistent field */
#define AI_C_eProcSAV2GetArray 726            /* champ relu dans le tableau, puis retiré du tuyau
                                               * EN: field reread into the array, then removed from the pipe */
#define AI_C_eProcSAV2SaveGame 727            /* partie du joueur (si autorisé par AI_g_ucR3Value854)
                                               * EN: player's game (if allowed by AI_g_ucR3Value854) */
#define AI_C_eProcSAV2SaveAllOnDisk 728
#define AI_C_eProcSAV2ReadAllFromDisk 729
#define AI_C_eProcSAV2RemoveSave 730
#define AI_C_eProcSAV2ActualizeSaves 731
#define AI_C_eProcSAV2GetSaveName 732         /* nom de la sauvegarde n recopié dans un texte
                                               * EN: name of save n copied into a text */

/* Argument entier (un réel est tronqué) | EN: Integer argument (a float is truncated) */
static ubiS32 fn_lParamToLong(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return R3_FloatToS32(p_stParam->uParam.xValue);
    return p_stParam->uParam.lValue;
}

/* Variable du concepteur de type tableau, d'un perso (« perso.variable ») ou de hSO : numéro, esprit et
 * nombre d'éléments ; rend le nœud qui suit la référence
 * EN: Array-type designer variable, of a character ("character.variable") or of hSO: number, mind and
 * number of elements; returns the node that follows the reference */
static tdstNodeInterpret *fn_p_stGetArrayVariable(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                  ubiU8 *p_ucVar, AI_tdstMind **p_p_stMind, ubiU32 *p_ulNb)
{
    ubiU8 bOtherPerso = p_stNode->ucType == AI_C_ucNodeTypeOperator;
    HIE_tdstSuperObject *hPerso;
    tdstDsgMem *p_stDsgMem;
    AI_tdstMind *p_stMind;
    ubiU32 ulParam;

    if (bOtherPerso)
        p_stNode = fn_p_stOperatorGetPerso(hSO, p_stNode + 1, &hPerso);
    if (!bOtherPerso)
        hPerso = hSO;
    ulParam = (ubiU32)p_stNode->lParam;
    p_stMind = M_hEngineObject(hPerso)->h_Brain->p_stMind;
    p_stDsgMem = p_stMind->p_stDsgMem;
    *p_ucVar = (ubiU8)ulParam;
    *p_p_stMind = p_stMind;
    *p_ulNb = ((AI_tdstDsgVarArray *)(p_stDsgMem->p_cDsgMemBuffer
                                      + (*p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[(ubiU8)ulParam].ulOffsetInDsgMem))
                  ->ucNbElements;
    return p_stNode;
}

/* 0x4eee0 — sauvegardes (714 à 732) : le premier argument est le nom du champ ou de la partie (sauf 716, 717,
 * 727, 731, 732) ; voir les identifiants ci-dessus
 * EN: saves (714 to 732): the first argument is the name of the field or of the game (except 716, 717,
 * 727, 731, 732); see the identifiers above */
tdstNodeInterpret *fn_p_stSAV2SaveProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stParam = {{0}, 0};
    char *szName = NULL, *szString;
    ubiS32 eDataType = 0;
    ubiU8 ucSave = 0, ucPersistent = 0, ucVar;
    AI_tdstMind *p_stMind;
    ubiU32 ulNb, ulIndex;
    ubiS32 lNumber;

    if (eProcId != AI_C_eProcSAV2DeleteAllPipeline && eProcId != AI_C_eProcSAV2DeleteAllList
        && eProcId != AI_C_eProcSAV2ActualizeSaves && eProcId != AI_C_eProcSAV2GetSaveName
        && eProcId != AI_C_eProcSAV2SaveGame) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        szName = fn_szGetStringFromTextOrStringParam(&stParam);
    }
    switch (eProcId) {
    case AI_C_eProcSAV2DeclareField:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        szString = fn_szGetStringFromTextOrStringParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lNumber = fn_lParamToLong(&stParam);
        SAV2_fn_vFindGoodTypeAndOptionsFromString(szString, &eDataType, &ucSave, &ucPersistent);
        SAV2_fn_vDeclareAField(szName, eDataType, (ubiU32)lNumber, ucSave, ucPersistent);
        break;
    case AI_C_eProcSAV2DeleteField:
        SAV2_fn_vDeleteAField(szName);
        break;
    case AI_C_eProcSAV2DeleteAllPipeline:
        SAV2_fn_vDeleteAllPipeline();
        break;
    case AI_C_eProcSAV2DeleteAllList:
        SAV2_fn_vDeleteAllList();
        break;
    case AI_C_eProcSAV2SetSingleValue:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        SAV2_fn_vSetASingleValue(szName, &stParam);
        break;
    case AI_C_eProcSAV2SetValueAtIndex:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lNumber = fn_lParamToLong(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        SAV2_fn_vSetAValueAtIndex(szName, (ubiU32)lNumber, &stParam);
        break;
    case AI_C_eProcSAV2SetValueInPipeline:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        SAV2_fn_vSetValueInPipeline(szName, &stParam);
        break;
    case AI_C_eProcSAV2SetValueForSave:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        SAV2_fn_vSetValueForSave(szName, &stParam);
        break;
    case AI_C_eProcSAV2GetSingleValue:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        SAV2_fn_xGetASingleValue(szName, &stParam);
        SAV2_fn_vDeletePipelineElement(szName);
        break;
    case AI_C_eProcSAV2GetValueAtIndex:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lNumber = fn_lParamToLong(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        SAV2_fn_xGetAValueAtIndex(szName, (ubiU32)lNumber, &stParam);
        break;
    case AI_C_eProcSAV2PutArray:
    case AI_C_eProcSAV2PutArrayPersistent:
        p_stNode = fn_p_stGetArrayVariable(hSO, p_stNode, &ucVar, &p_stMind, &ulNb);
        fn_ucGetDsgVar(ucVar, 0, p_stMind, &stParam);
        SAV2_fn_vDeclareAField(szName, SAV2_fn_eGiveElementTypeFromAIType(stParam.eType), ulNb, 1,
                               eProcId == AI_C_eProcSAV2PutArrayPersistent ? 1 : 0);
        for (ulIndex = 0; ulIndex < ulNb; ulIndex++) {
            fn_ucGetDsgVar(ucVar, (ubiU8)ulIndex, p_stMind, &stParam);
            SAV2_fn_vSetAValueAtIndex(szName, ulIndex, &stParam);
        }
        return p_stNode + 1;
    case AI_C_eProcSAV2GetArray:
        p_stNode = fn_p_stGetArrayVariable(hSO, p_stNode, &ucVar, &p_stMind, &ulNb);
        for (ulIndex = 0; ulIndex < ulNb; ulIndex++) {
            fn_ucGetDsgVar(ucVar, (ubiU8)ulIndex, p_stMind, &stParam);
            SAV2_fn_xGetAValueAtIndex(szName, ulIndex, &stParam);
            fn_ucSetDsgVar(ucVar, (ubiU8)ulIndex, p_stMind, &stParam);
        }
        SAV2_fn_vDeletePipelineElement(szName);
        return p_stNode + 1;
    case AI_C_eProcSAV2SaveGame:
        if (AI_g_ucR3Value854 == 1) {
            fn_vR3StoreInitScore();
            fn_vRequestSaveAllOnDisk(M2D_g_szPlayerGameName);
        }
        break;
    case AI_C_eProcSAV2SaveAllOnDisk:
        fn_vRequestSaveAllOnDisk(szName);
        break;
    case AI_C_eProcSAV2ReadAllFromDisk:
        SAV2_fn_bReadAllFromDisk(szName);
        break;
    case AI_C_eProcSAV2RemoveSave:
        SAV2_fn_bRemoveSaveFromDisk(szName);
        break;
    case AI_C_eProcSAV2ActualizeSaves:
        SAV2_fn_bActualizeExistingSave();
        break;
    case AI_C_eProcSAV2GetSaveName:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        szString = SAV2_fn_p_szGetSaveNameOfSaveNumber((ubiU8)fn_lParamToLong(&stParam));
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        strcpy(fn_szGetStringFromTextOrStringParam(&stParam), szString);
        break;
    }
    return p_stNode;
}
