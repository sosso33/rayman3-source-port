/*
 * dsgvar.c — variables de conception (« DsgVar ») des persos : lecture, écriture, tableaux, tailles ;
 * conversions de valeurs de l'interprète (entier/réel, couleur, texte) ; champs.
 */
#include "ai_interp.h"

/* Types de variables de conception utilisés ici (tdeDsgVarTypeId) */
#define AI_C_eDsgVarTypeVector 8
#define AI_C_eDsgVarTypeVectorArray 26
#define AI_C_eDsgVarTypeLast 34

/* Types de valeurs propres à ce fichier */

/* Lecture / écriture d'une variable de conception d'un type donné (p_vData : son emplacement) */
typedef ubiU8 (*AI_tdfnDsgVarAccess)(void *p_vData, ubiU8 ucIndex, tdstGetSetParam *p_stParam);
/* Champs du moteur */
typedef ubiU8 (*AI_tdfnFieldSet)(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam);
typedef void (*AI_tdfnFieldTypeSet)(tdstGetSetParam *p_stParam);

/* Tableau en variable de conception : AI_tdstDsgVarArray (src/ai/ai.h) */


/* Valeur d'une couleur dans l'interprète : 4 octets entre 0 et 100 */
typedef struct AI_tdstColorParam {
    ubiU8 a_ucComponent[4];
} AI_tdstColorParam;

AI_tdfnDsgVarAccess fn_p_fn_pGetDsgVarSetFunctionPtr(ubiU32 eDsgVarTypeId);
AI_tdfnDsgVarAccess fn_p_fn_pGetDsgVarGetFunctionPtr(ubiU32 eDsgVarTypeId);
ubiU32 fn_eGetEngineFieldType(ubiU32 eFieldId);
AI_tdfnFieldSet fn_p_fn_pGetFieldSetFunctionPtr(ubiU32 eFieldId);
AI_tdfnFieldTypeSet fn_p_fn_pGetFieldTypeSetFunctionPtr(ubiU32 eFieldTypeId);
HIE_tdstSuperObject *fn_h_StandardGameGetSuperObject(void *p_stStdGame);
ubiU32 GMT_fn_b_ulIsValid(void *hGameMaterial);
char *FON_fn_szGetTextPointerForHandle(ubiS32 lTextHandle);
DNM_stDynamics *fn_p_stDynamGetDynamics(tdstDynam *p_stDynam);
void MEC_vTurnAroundZAxis(void *p_stDynamics, MTH_tdxReal xAngle);

#define AI_C_xMaxS32AsReal 2147483648.0f
#define AI_C_xMinS32AsReal (-2147483648.0f)

/* ---- Conversions ---- */

/* 0x73850 — un réel est converti en entier (tronqué ; saturé à ±0x7fffffff hors de l'intervalle, NaN compris
 * côté négatif) ; rend 1 s'il y avait un réel */
ubiU8 fn_ucIsThereFloatIfYesConvertItToInteger(tdstGetSetParam *p_stParam)
{
    ubiU8 bIsReal = p_stParam->eType == AI_C_eGetSetTypeReal;

    if (bIsReal) {
        MTH_tdxReal xValue = p_stParam->uParam.xValue;
        if (xValue < AI_C_xMaxS32AsReal && xValue > AI_C_xMinS32AsReal)
            p_stParam->uParam.lValue = R3_FloatToS32(xValue);
        else if (xValue > 0.0f)
            p_stParam->uParam.lValue = 0x7fffffff;
        else
            p_stParam->uParam.lValue = (ubiS32)0x80000001u;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
    }
    return bIsReal;
}

/* 0x73760 — si l'une des deux valeurs est réelle, l'autre (entière) est convertie en réel, sans changer son
 * type ; rend 1 dans ce cas */
ubiU8 fn_ucAreThereFloatIfYesConvertThem(tdstGetSetParam *p_stParam1, tdstGetSetParam *p_stParam2)
{
    ubiU8 bIsReal = p_stParam1->eType == AI_C_eGetSetTypeReal;

    if (bIsReal) {
        if (p_stParam2->eType != AI_C_eGetSetTypeReal)
            p_stParam2->uParam.xValue = (MTH_tdxReal)p_stParam2->uParam.lValue;
        return bIsReal;
    }
    bIsReal = p_stParam2->eType == AI_C_eGetSetTypeReal;
    if (bIsReal)
        p_stParam1->uParam.xValue = (MTH_tdxReal)p_stParam1->uParam.lValue;
    return bIsReal;
}

/* 0x73450 — couleur (réels 0..1) → valeur de l'interprète (octets 0..100) */
void fn_vConvertColorToParam(GEO_tdstColor *p_stColor, tdstGetSetParam *p_stParam)
{
    AI_tdstColorParam *p_stDst = (AI_tdstColorParam *)&p_stParam->uParam;

    p_stDst->a_ucComponent[0] = (ubiU8)R3_FloatToS32(100.0f * p_stColor->xR);
    p_stDst->a_ucComponent[1] = (ubiU8)R3_FloatToS32(100.0f * p_stColor->xG);
    p_stDst->a_ucComponent[2] = (ubiU8)R3_FloatToS32(100.0f * p_stColor->xB);
    p_stDst->a_ucComponent[3] = (ubiU8)R3_FloatToS32(100.0f * p_stColor->xA);
    p_stParam->eType = AI_C_eGetSetTypeColor;
}

/* Composante 0..100 → 0..1 */
static MTH_tdxReal fn_xColorComponent(ubiU8 ucValue)
{
    MTH_tdxReal xValue = (MTH_tdxReal)ucValue;

    if (xValue < 0.0f)
        return 0.0f;
    if (xValue > 100.0f)
        return 1.0f;
    return xValue * 0.01f;
}

/* 0x73520 — valeur de l'interprète (octets 0..100) → couleur (réels 0..1) */
void fn_vConvertParamToColor(tdstGetSetParam *p_stParam, GEO_tdstColor *p_stColor)
{
    AI_tdstColorParam *p_stSrc = (AI_tdstColorParam *)&p_stParam->uParam;

    p_stColor->xR = fn_xColorComponent(p_stSrc->a_ucComponent[0]);
    p_stColor->xG = fn_xColorComponent(p_stSrc->a_ucComponent[1]);
    p_stColor->xB = fn_xColorComponent(p_stSrc->a_ucComponent[2]);
    p_stColor->xA = fn_xColorComponent(p_stSrc->a_ucComponent[3]);
}

/* 0x74000 — chaîne d'une valeur « chaîne » ou « texte » (NULL sinon) */
char *fn_szGetStringFromTextOrStringParam(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeString)
        return (char *)p_stParam->uParam.pValue;
    if (p_stParam->eType == AI_C_eGetSetTypeText)
        return FON_fn_szGetTextPointerForHandle(p_stParam->uParam.lValue);
    return NULL;
}

/* ---- Champs ---- */

/* 0x744d0 — écrit un champ du moteur : la valeur est d'abord mise au type du champ. Pas de contrôle de
 * l'identifiant (sic) : au-delà des 20 champs, les tables suivantes (types de champs, puis types de variables du
 * concepteur) sont lues comme des champs */
#ifdef R3_NATIVE
void *R3N_fn_pvMissingAIEntry(const char *szKind, ubiS32 lId);
#endif
ubiU8 fn_ucSetFieldValue(ubiU32 eFieldId, HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    ubiU32 eFieldType = fn_eGetEngineFieldType(eFieldId);
    AI_tdfnFieldSet p_fnSet = fn_p_fn_pGetFieldSetFunctionPtr(eFieldId);
    AI_tdfnFieldTypeSet p_fnTypeSet = fn_p_fn_pGetFieldTypeSetFunctionPtr(eFieldType);

#ifdef R3_NATIVE
    if (p_fnSet == NULL) {    /* écriture de champ non écrite (port/glue/r3_zones.c) */
        R3N_fn_pvMissingAIEntry("écriture de champ", (ubiS32)eFieldId);
        return 0;
    }
#endif
    p_fnTypeSet(p_stParam);
    return p_fnSet(hSO, p_stParam);
}

/* 0x745c0 0x74620 — mise au type « entier 0..255 » d'une valeur de champ */
void fn_vSetFieldType0To255(tdstGetSetParam *p_stParam)
{
    fn_ucIsThereFloatIfYesConvertItToInteger(p_stParam);
}

#ifdef R3_NATIVE /* fonctions natives seulement (tables de fonctions : entrées « pas en C ») */
/* 0x74340 0x742d0 — lecture d'un champ de type entier (ou 0..255) : un réel est tronqué */
void fn_vGetFieldTypeInteger(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType != AI_C_eGetSetTypeReal)
        return;
    p_stParam->uParam.lValue = R3_FloatToS32(p_stParam->uParam.xValue);
    p_stParam->eType = AI_C_eGetSetTypeInteger;
}

/* 0x743b0 0x74680 — lecture ou écriture d'un champ de type réel : un entier est converti */
void fn_vGetFieldTypeFloat(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return;
    p_stParam->uParam.xValue = (MTH_tdxReal)p_stParam->uParam.lValue;
    p_stParam->eType = AI_C_eGetSetTypeReal;
}

/* 0x74430 0x74480 0x74700 0x74750 — vecteur, comportement : rien */
void fn_vGetFieldTypeVector(tdstGetSetParam *p_stParam)
{
    (void)p_stParam;
}

/* 0x6c4f0 — écriture d'un champ en lecture seule : refusée */
ubiU8 fn_ucSetFieldDefaultFunction(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    (void)p_stParam;
    return 0;
}

/* 0x6c0e0 — écriture de l'orientation : refusée (comme un champ en lecture seule) */
ubiU8 fn_ucSetFieldOrientation(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    (void)p_stParam;
    return 0;
}

/* 0x6b170 — écriture de la date du système : sans effet, acceptée */
ubiU8 fn_ucSetFieldSystemDate(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    (void)p_stParam;
    return 1;
}

/* 0x6b030 — écriture de l'heure du système : sans effet, acceptée */
ubiU8 fn_ucSetFieldSystemTime(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    (void)hSO;
    (void)p_stParam;
    return 1;
}

#endif /* R3_NATIVE */

/* ---- Variables de conception ---- */

/* Description de la variable ucDsgVar de l'esprit */
static tdstDsgVarInfo *fn_p_stDsgVarInfo(AI_tdstMind *p_stMind, ubiU8 ucDsgVar)
{
    return &(*p_stMind->p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[ucDsgVar];
}

/* 0x174e00 — écrit la variable de conception ucDsgVar (élément ucIndex pour un tableau) */
ubiU8 fn_ucSetDsgVar(ubiU8 ucDsgVar, ubiU8 ucIndex, AI_tdstMind *p_stMind, tdstGetSetParam *p_stParam)
{
    AI_tdfnDsgVarAccess p_fnSet =
        fn_p_fn_pGetDsgVarSetFunctionPtr(fn_p_stDsgVarInfo(p_stMind, ucDsgVar)->eDsgVarTypeId);
    tdstDsgMem *p_stDsgMem = p_stMind->p_stDsgMem;

    return p_fnSet(p_stDsgMem->p_cDsgMemBuffer + (*p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[ucDsgVar].ulOffsetInDsgMem,
                   ucIndex, p_stParam);
}

/* 0x175b10 — lit la variable de conception ucDsgVar (élément ucIndex pour un tableau) */
ubiU8 fn_ucGetDsgVar(ubiU8 ucDsgVar, ubiU8 ucIndex, AI_tdstMind *p_stMind, tdstGetSetParam *p_stParam)
{
    tdstDsgMem *p_stDsgMem = p_stMind->p_stDsgMem;
    tdstDsgVarInfo *p_stInfo = &(*p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[ucDsgVar];
    char *p_cData = p_stDsgMem->p_cDsgMemBuffer + p_stInfo->ulOffsetInDsgMem;
    AI_tdfnDsgVarAccess p_fnGet = fn_p_fn_pGetDsgVarGetFunctionPtr(p_stInfo->eDsgVarTypeId);

    return p_fnGet(p_cData, ucIndex, p_stParam);
}

/* Emplacement de l'élément ucIndex d'un tableau */
static void *fn_p_vDsgVarArrayElement(AI_tdstDsgVarArray *p_stArray, ubiU8 ucIndex)
{
    ubiU32 ulWord = ucIndex;

    if (p_stArray->eElementType == AI_C_eDsgVarTypeVector)
        ulWord *= 3;
    return &p_stArray->a_ulData[ulWord];
}

/* 0x174ef0 — écrit l'élément ucIndex d'un tableau */
ubiU8 fn_ucSetDsgVarArray(void *p_vData, ubiU8 ucIndex, tdstGetSetParam *p_stParam)
{
    AI_tdstDsgVarArray *p_stArray = p_vData;
    AI_tdfnDsgVarAccess p_fnSet = fn_p_fn_pGetDsgVarSetFunctionPtr(p_stArray->eElementType);

    return p_fnSet(fn_p_vDsgVarArrayElement(p_stArray, ucIndex), 0, p_stParam);
}

/* 0x175be0 — lit l'élément ucIndex d'un tableau */
ubiU8 fn_ucGetDsgVarArray(void *p_vData, ubiU8 ucIndex, tdstGetSetParam *p_stParam)
{
    AI_tdstDsgVarArray *p_stArray = p_vData;
    AI_tdfnDsgVarAccess p_fnGet = fn_p_fn_pGetDsgVarGetFunctionPtr(p_stArray->eElementType);

    return p_fnGet(fn_p_vDsgVarArrayElement(p_stArray, ucIndex), 0, p_stParam);
}

/* 0x175080 0x175120 — écrit un entier positif (32 bits) */
ubiU8 fn_ucSetDsgVarPositiveInteger(void *p_vData, ubiU8 ucIndex, tdstGetSetParam *p_stParam)
{
    fn_ucIsThereFloatIfYesConvertItToInteger(p_stParam);
    *(ubiS32 *)p_vData = p_stParam->uParam.lValue;
    return 1;
}

/* 0x1751b0 0x175240 — écrit un entier 0..65535 */
ubiU8 fn_ucSetDsgVar0To65535(void *p_vData, ubiU8 ucIndex, tdstGetSetParam *p_stParam)
{
    fn_ucIsThereFloatIfYesConvertItToInteger(p_stParam);
    *(ubiU16 *)p_vData = (ubiU16)p_stParam->uParam.lValue;
    return 1;
}

/* 0x1752d0 0x175360 0x1753f0 — écrit un entier 0..255 */
ubiU8 fn_ucSetDsgVar0To255(void *p_vData, ubiU8 ucIndex, tdstGetSetParam *p_stParam)
{
    fn_ucIsThereFloatIfYesConvertItToInteger(p_stParam);
    *(ubiU8 *)p_vData = (ubiU8)p_stParam->uParam.lValue;
    return 1;
}

/* 0x1759e0 — écrit un perso : la valeur est un objet moteur, la variable reçoit son super-objet */
ubiU8 fn_ucSetDsgVarPerso(void *p_vData, ubiU8 ucIndex, tdstGetSetParam *p_stParam)
{
    tdstEngineObject *p_stEngineObject = (tdstEngineObject *)p_stParam->uParam.pValue;

    if (p_stEngineObject != NULL && p_stEngineObject->h_StandardGame != NULL)
        *(HIE_tdstSuperObject **)p_vData = fn_h_StandardGameGetSuperObject(p_stEngineObject->h_StandardGame);
    else
        *(HIE_tdstSuperObject **)p_vData = NULL;
    return 1;
}

/* 0x176120 — lit un comportement ; rend 1 s'il n'est pas nul */
ubiU8 fn_ucGetDsgVarComport(void *p_vData, ubiU8 ucIndex, tdstGetSetParam *p_stParam)
{
    void *hComport = *(void **)p_vData;

    p_stParam->uParam.pValue = hComport;
    p_stParam->eType = AI_C_eGetSetTypeComport;
    return hComport != NULL;
}

/* 0x175d10 — lit un matériau de jeu ; rend 1 s'il est valide */
ubiU8 fn_ucGetDsgVarGameMaterial(void *p_vData, ubiU8 ucIndex, tdstGetSetParam *p_stParam)
{
    void *hGameMaterial = *(void **)p_vData;

    p_stParam->uParam.pValue = hGameMaterial;
    p_stParam->eType = AI_C_eGetSetTypeGameMaterial;
    return GMT_fn_b_ulIsValid(hGameMaterial) != 0;
}

/* 0x176690 — taille en mémoire d'une variable de conception (ucNbElements : pour un tableau) ; 0 si le type est
 * inconnu. Taille NATIVE : sur la cible 32 bits, celle de l'original (pointeur = 4 octets) ; en natif 64 bits, les
 * types qui portent un pointeur (10, 11, 13 à 20, 22, 23 : lus par *(void **), fn_ucGetDsgVarHandle et autres,
 * src/ai_engine/dsgvar.c), la liste de persos (tdstList) et les mots des tableaux (AI_tdxDsgVarWord) prennent leur
 * taille native. Sert aux copies brutes (SAI : AI_fn_vInsertDsgVarValue ; réinitialisation) : les décalages
 * tdstDsgVarInfo.ulOffsetInDsgMem et tdstDsgVar.ulSize des données, calculés avec les tailles 32 bits, sont à
 * recalculer par le chargeur natif avec ces tailles. Restent de 4 octets : entiers, réel, capacités (12) et texte
 * (21, identifiant : fn_ucGetDsgVarText). */
ubiU32 fn_ulSizeOfDsgVar(ubiU32 eDsgVarTypeId, ubiU8 ucNbElements)
{
    switch (eDsgVarTypeId) {
    case 0: case 1: case 2:
        return 1;
    case 3: case 4:
        return 2;
    case AI_C_eDsgVarTypeVector:
        return 12;
    case 9:
        return sizeof(tdstList);
    case 5: case 6: case 7: case 12: case 21:
        return 4;
    case 10: case 11: case 13: case 14: case 15: case 16: case 17: case 18: case 19: case 20: case 22: case 23:
        return sizeof(void *);
    case AI_C_eDsgVarTypeVectorArray:
        return ucNbElements * 3 * sizeof(AI_tdxDsgVarWord) + 8;
    case 24: case 25: case 27: case 28: case 29: case 30: case 31: case 32: case 33: case AI_C_eDsgVarTypeLast:
        return (ucNbElements - 1) * sizeof(AI_tdxDsgVarWord) + 8 + sizeof(AI_tdxDsgVarWord);
    default:
        return 0;
    }
}

/* ---- Divers sur les persos ---- */

/* 0x73370 */
ubiU8 fn_bIsValidObject(HIE_tdstSuperObject *hSO)
{
    return hSO != NULL;
}

/* 0x73990 — compte rendu de la mécanique (dynamique) du perso, NULL s'il n'en a pas */
DNM_tdstReport *fn_pstGetDNMReport(HIE_tdstSuperObject *hSO)
{
    DNM_stDynamics *p_stDynamics;

    if (M_hEngineObject(hSO)->h_Dynam == NULL)
        return NULL;
    p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);
    if (p_stDynamics == NULL)
        return NULL;
    return p_stDynamics->m_pstReport;
}

/* 0x736c0 — tourne le perso autour de Z par sa mécanique ; 0 s'il n'en a pas */
ubiU8 fn_ucInternalTurn(HIE_tdstSuperObject *hSO, MTH_tdxReal xAngle)
{
    DNM_stDynamics *p_stDynamics;

    if (M_hEngineObject(hSO)->h_Dynam == NULL)
        return 0;
    p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);
    if (p_stDynamics == NULL)
        return 0;
    MEC_vTurnAroundZAxis(p_stDynamics, xAngle);
    return 1;
}

/* ---- Réinitialisation des variables de conception d'un esprit ---- */

#define AI_C_eGetSetTypeArray 42              /* type de valeur d'une variable tableau (supposé) */
#define AI_C_eDsgVarTypePersoList 9           /* liste de persos (tdstList, 8 octets) */

ubiS32 fn_GetDsgVarType(ubiS32 eDsgVarTypeId);

/* Taille d'une variable de conception ; un tableau lit son nombre d'éléments dans les valeurs par défaut du
 * modèle (octet +4 de la variable) */
static ubiU32 fn_ulSizeOfMindDsgVar(AI_tdstMind *p_stMind, ubiU32 ulVar, ubiU32 eDsgVarTypeId)
{
    tdstDsgVarInfo *p_stInfo;

    if (fn_GetDsgVarType((ubiS32)eDsgVarTypeId) == AI_C_eGetSetTypeArray) {
        p_stInfo = &(*p_stMind->p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[ulVar];
        return fn_ulSizeOfDsgVar(eDsgVarTypeId,
                                 ((ubiU8 *)p_stMind->p_stAIModel->p_stDsgVar->p_cDsgMemDefaultInit)[p_stInfo->ulOffsetInDsgMem + 4]);
    }
    return fn_ulSizeOfDsgVar(eDsgVarTypeId, 0);
}

/* 0x71fd0 — remet à leur valeur initiale (ou par défaut du modèle) les variables de conception qui en ont une */
void ReinitDesignerVariables(AI_tdstMind *p_stMind)
{
    char *p_cBuffer, *p_cInit;
    tdstDsgVarInfo *p_stInfo;
    ubiU32 ulOffset, eTypeId;
    ubiU8 ucVar;

    if (p_stMind == NULL || p_stMind->p_stDsgMem == NULL)
        return;
    p_cBuffer = p_stMind->p_stDsgMem->p_cDsgMemBuffer;
    p_cInit = p_stMind->p_stDsgMem->p_cDsgMemBufferInit;
    if (p_cInit == NULL)
        p_cInit = (char *)p_stMind->p_stAIModel->p_stDsgVar->p_cDsgMemDefaultInit;
    for (ucVar = 0; ucVar < p_stMind->p_stAIModel->p_stDsgVar->ucNbDsgVar; ucVar++) {
        p_stInfo = &(*p_stMind->p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[ucVar];
        eTypeId = p_stInfo->eDsgVarTypeId;
        if (p_stInfo->eInitType == 0)
            continue;
        ulOffset = p_stInfo->ulOffsetInDsgMem;
        AI_M_vCopyBySize(p_cBuffer + ulOffset, p_cInit + ulOffset,
                         (ubiS32)fn_ulSizeOfMindDsgVar(p_stMind, ucVar, eTypeId));
    }
}

/* 0x72180 — même chose pour les variables dont le type d'initialisation est au moins eInit ; une liste de persos
 * est vidée (capacité et éléments repris) quel que soit son type d'initialisation */
void fn_vReinitDesignerVariablesWithFlags(AI_tdstMind *p_stMind, ubiS32 eInit)
{
    char *p_cBuffer, *p_cInit;
    tdstDsgVarInfo *p_stInfo;
    tdstList *p_stList, *p_stInitList;
    ubiU32 ulOffset, eTypeId;
    ubiU8 ucVar;

    if (p_stMind == NULL || p_stMind->p_stDsgMem == NULL)
        return;
    p_cBuffer = p_stMind->p_stDsgMem->p_cDsgMemBuffer;
    p_cInit = p_stMind->p_stDsgMem->p_cDsgMemBufferInit;
    if (p_cInit == NULL)
        p_cInit = (char *)p_stMind->p_stAIModel->p_stDsgVar->p_cDsgMemDefaultInit;
    for (ucVar = 0; ucVar < p_stMind->p_stAIModel->p_stDsgVar->ucNbDsgVar; ucVar++) {
        p_stInfo = &(*p_stMind->p_stDsgMem->p_p_stDsgVar)->p_stDsgVarInfo[ucVar];
        eTypeId = p_stInfo->eDsgVarTypeId;
        if (eTypeId == AI_C_eDsgVarTypePersoList) {
            p_stInitList = (tdstList *)(p_cInit + p_stInfo->ulOffsetInDsgMem);
            p_stList = (tdstList *)(p_cBuffer + p_stInfo->ulOffsetInDsgMem);
            p_stList->d_hElements = p_stInitList->d_hElements;
            p_stList->ucNbElements = 0;
            p_stList->ucMaxElements = p_stInitList->ucMaxElements;
            continue;
        }
        if (eInit > (ubiS32)p_stInfo->eInitType)
            continue;
        ulOffset = p_stInfo->ulOffsetInDsgMem;
        AI_M_vCopyBySize(p_cBuffer + ulOffset, p_cInit + ulOffset,
                         (ubiS32)fn_ulSizeOfMindDsgVar(p_stMind, ucVar, eTypeId));
    }
}
