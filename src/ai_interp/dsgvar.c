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
#define AI_C_eGetSetTypeString 9
#define AI_C_eGetSetTypeComport 34
#define AI_C_eGetSetTypeText 36
#define AI_C_eGetSetTypeGameMaterial 38
#define AI_C_eGetSetTypeColor 40

/* Lecture / écriture d'une variable de conception d'un type donné (p_vData : son emplacement) */
typedef ubiU8 (*AI_tdfnDsgVarAccess)(void *p_vData, ubiU8 ucIndex, tdstGetSetParam *p_stParam);
/* Champs du moteur */
typedef ubiU8 (*AI_tdfnFieldSet)(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam);
typedef void (*AI_tdfnFieldTypeSet)(tdstGetSetParam *p_stParam);

/* Tableau en variable de conception : type des éléments, nombre, puis les éléments */
typedef struct AI_tdstDsgVarArray {
    ubiU32 eElementType;                   /* +0x00 */
    ubiU32 ulNbElements;                   /* +0x04 (supposé) */
    ubiU32 a_ulData[];                    /* +0x08 éléments (3 mots pour un vecteur) */
} AI_tdstDsgVarArray;

/* Couleur (4 réels entre 0 et 1) — à déplacer */
typedef struct GEO_tdstColor {
    MTH_tdxReal xR, xG, xB, xA;
} GEO_tdstColor;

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
void *fn_p_stDynamGetDynamics(void *p_stDynam);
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
        return (char *)p_stParam->uParam.lValue;
    if (p_stParam->eType == AI_C_eGetSetTypeText)
        return FON_fn_szGetTextPointerForHandle(p_stParam->uParam.lValue);
    return NULL;
}

/* ---- Champs ---- */

/* 0x744d0 — écrit un champ du moteur : la valeur est d'abord mise au type du champ */
ubiU8 fn_ucSetFieldValue(ubiU32 eFieldId, HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    ubiU32 eFieldType = fn_eGetEngineFieldType(eFieldId);
    AI_tdfnFieldSet p_fnSet = fn_p_fn_pGetFieldSetFunctionPtr(eFieldId);
    AI_tdfnFieldTypeSet p_fnTypeSet = fn_p_fn_pGetFieldTypeSetFunctionPtr(eFieldType);

    p_fnTypeSet(p_stParam);
    return p_fnSet(hSO, p_stParam);
}

/* 0x745c0 0x74620 — mise au type « entier 0..255 » d'une valeur de champ */
void fn_vSetFieldType0To255(tdstGetSetParam *p_stParam)
{
    fn_ucIsThereFloatIfYesConvertItToInteger(p_stParam);
}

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
    AI_tdstEngineObject *p_stEngineObject = (AI_tdstEngineObject *)p_stParam->uParam.lValue;

    if (p_stEngineObject != NULL && p_stEngineObject->h_StandardGame != NULL)
        *(HIE_tdstSuperObject **)p_vData = fn_h_StandardGameGetSuperObject(p_stEngineObject->h_StandardGame);
    else
        *(HIE_tdstSuperObject **)p_vData = NULL;
    return 1;
}

/* 0x176120 — lit un comportement ; rend 1 s'il n'est pas nul */
ubiU8 fn_ucGetDsgVarComport(void *p_vData, ubiU8 ucIndex, tdstGetSetParam *p_stParam)
{
    ubiU32 ulValue = *(ubiU32 *)p_vData;

    p_stParam->uParam.lValue = (ubiS32)ulValue;
    p_stParam->eType = AI_C_eGetSetTypeComport;
    return ulValue != 0;
}

/* 0x175d10 — lit un matériau de jeu ; rend 1 s'il est valide */
ubiU8 fn_ucGetDsgVarGameMaterial(void *p_vData, ubiU8 ucIndex, tdstGetSetParam *p_stParam)
{
    void *hGameMaterial = *(void **)p_vData;

    p_stParam->uParam.lValue = (ubiS32)hGameMaterial;
    p_stParam->eType = AI_C_eGetSetTypeGameMaterial;
    return GMT_fn_b_ulIsValid(hGameMaterial) != 0;
}

/* 0x176690 — taille en mémoire d'une variable de conception (ucNbElements : pour un tableau) ; 0 si le type est
 * inconnu */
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
        return 8;
    case 5: case 6: case 7: case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 18:
    case 19: case 20: case 21: case 22: case 23:
        return 4;
    case AI_C_eDsgVarTypeVectorArray:
        return ucNbElements * 3 * 4 + 8;
    case 24: case 25: case 27: case 28: case 29: case 30: case 31: case 32: case 33: case AI_C_eDsgVarTypeLast:
        return (ucNbElements - 1) * 4 + 12;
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
void *fn_pstGetDNMReport(HIE_tdstSuperObject *hSO)
{
    void *p_stDynamics;

    if (AI_M_p_stEngineObject(hSO)->h_Dynam == NULL)
        return NULL;
    p_stDynamics = fn_p_stDynamGetDynamics(AI_M_p_stEngineObject(hSO)->h_Dynam);
    if (p_stDynamics == NULL)
        return NULL;
    return *(void **)((char *)p_stDynamics + 0x148); /* DNM_stDynamics.p_stReport (supposé) */
}

/* 0x736c0 — tourne le perso autour de Z par sa mécanique ; 0 s'il n'en a pas */
ubiU8 fn_ucInternalTurn(HIE_tdstSuperObject *hSO, MTH_tdxReal xAngle)
{
    void *p_stDynamics;

    if (AI_M_p_stEngineObject(hSO)->h_Dynam == NULL)
        return 0;
    p_stDynamics = fn_p_stDynamGetDynamics(AI_M_p_stEngineObject(hSO)->h_Dynam);
    if (p_stDynamics == NULL)
        return 0;
    MEC_vTurnAroundZAxis(p_stDynamics, xAngle);
    return 1;
}
