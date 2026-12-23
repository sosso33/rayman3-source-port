/*
 * dsgvar.c — lecture et écriture typées des variables de conception (DsgVar) et de quelques champs d'un perso
 * pour l'interprète de l'IA ; tailles des blocs de l'objet moteur ; petites fonctions de comparaison (qsort).
 *
 * Les fonctions fn_ucGetDsgVar… reçoivent l'adresse de la variable dans la mémoire du perso, remplissent la
 * valeur et son type (tdstGetSetParam) et rendent 1 si la valeur est utilisable (pointeur non nul…).
 *
 * EN: dsgvar.c — typed reading and writing of the design variables (DsgVar) and of a few fields of a character
 * for the AI interpreter; sizes of the engine object blocks; small comparison functions (qsort).
 *
 * The fn_ucGetDsgVar… functions receive the address of the variable in the character's memory, fill in the
 * value and its type (tdstGetSetParam) and return 1 if the value is usable (non-null pointer…).
 */
#include "ai_engine.h"
#include "../ai/ai.h"

/* Types des valeurs pour lesquels src/ai/ai.h n'a pas encore de nom (supposés d'après la fonction)
 * EN: Types of the values for which src/ai/ai.h has no name yet (assumed from the function) */
#define AI_C_eGetSetTypeWayPoint 10
#define AI_C_eGetSetTypeList 12
#define AI_C_eGetSetTypeAction 24
#define AI_C_eGetSetTypeInput 25
#define AI_C_eGetSetTypeSoundEvent 33
#define AI_C_eGetSetTypeVisualMaterial 39
#define AI_C_eGetSetTypeLight 43
#define AI_C_eGetSetTypeSOLinks 46

#define C_ulPersoType 2                       /* HIE_tdstSuperObject.ulTypeOfLinkedObject d'un perso
                                               * EN: HIE_tdstSuperObject.ulTypeOfLinkedObject of a character */
#define C_lNoText (-1)                        /* texte non défini | EN: undefined text */

/* Tailles des blocs de l'objet moteur | EN: Sizes of the engine object blocks */
#define C_ul3dDataSize 436
#define C_ulCollSetSize 112
#define C_ulMSSoundSize 16
#define C_ulSectInfoSize 24
#define C_ulStdGameSize 100
#define C_ulMicroSize 8
#define C_ulMSLightSize 64

/* ---- Champs d'un perso --------------------------------------------------------------------------------
 * EN: ---- Character fields --------------------------------------------------------------------------------- */

/* 0x6c140 — position du perso (translation de sa matrice globale, mot à mot)
 * EN: position of the character (translation of its global matrix, word by word) */
ubiU8 fn_ucGetFieldPosition(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    /* la matrice globale est relue après chaque écriture, comme dans l'original
     * EN: the global matrix is reread after each write, as in the original */
    R3_CopyWord(&p_stParam->uParam.stVector.xX,
                &((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY,
                &((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ,
                &((MAT_tdstTransformation *)hSO->hGlobalMatrix)->stTransformMatrix.stCol_3.xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return 1;
}

/* 0x6c1d0 */
ubiU8 fn_ucSetFieldShadowScaleY(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    M_hEngineObject(hSO)->h_3dData->xShadowScaleY = p_stParam->uParam.xValue;
    return 1;
}

/* 0x6c250 */
ubiU8 fn_ucGetFieldShadowScaleY(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    p_stParam->uParam.xValue = M_hEngineObject(hSO)->h_3dData->xShadowScaleY;
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return 1;
}

/* 0x6c2d0 */
ubiU8 fn_ucSetFieldShadowScaleX(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    M_hEngineObject(hSO)->h_3dData->xShadowScaleX = p_stParam->uParam.xValue;
    return 1;
}

/* 0x6c350 */
ubiU8 fn_ucGetFieldShadowScaleX(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    p_stParam->uParam.xValue = M_hEngineObject(hSO)->h_3dData->xShadowScaleX;
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return 1;
}

/* 0x6c3d0 — comportement réflexe précédent | EN: previous reflex behavior */
ubiU8 fn_ucGetFieldPrevComportReflex(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    p_stParam->uParam.pValue = M_hEngineObject(hSO)->h_Brain->p_stMind->p_stReflex->p_stPrevComport;
    p_stParam->eType = AI_C_eGetSetTypeComport;
    return 1;
}

/* 0x6c460 — comportement intelligent précédent | EN: previous intelligent behavior */
ubiU8 fn_ucGetFieldPrevComportIntell(HIE_tdstSuperObject *hSO, tdstGetSetParam *p_stParam)
{
    p_stParam->uParam.pValue = M_hEngineObject(hSO)->h_Brain->p_stMind->p_stIntelligence->p_stPrevComport;
    p_stParam->eType = AI_C_eGetSetTypeComport;
    return 1;
}

/* ---- Variables de conception ----------------------------------------------------------------------------
 * EN: ---- Design variables ----------------------------------------------------------------------------------- */

/* 0x175480 — copie une liste dans une variable liste (tronquée à sa capacité) ; la copie des éléments est le
 * memcpy de CodeWarrior : tailles 1, 2, 4 et 8 copiées directement, les autres par BlockMoveData
 * EN: copies a list into a list variable (truncated to its capacity); the elements are copied by
 * CodeWarrior's memcpy: sizes 1, 2, 4 and 8 copied directly, the others through BlockMoveData */
ubiU8 fn_ucSetDsgVarList(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    tdstList *p_stDst = (tdstList *)p_vVar;
    tdstList *p_stSrc = (tdstList *)p_stParam->uParam.pValue;
    ubiU8 ucNb = p_stSrc->ucNbElements;
    ubiU32 ulSize;
    void *p_vSrc;
    void *p_vDst;

    (void)ucDsgVar;
    if (ucNb > p_stDst->ucMaxElements)
        ucNb = p_stDst->ucMaxElements;
    p_stDst->ucNbElements = ucNb;
    ulSize = (ubiU32)ucNb * sizeof(HIE_tdstSuperObject *);
    p_vSrc = p_stSrc->d_hElements;
    p_vDst = p_stDst->d_hElements;
    switch (ulSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(ubiU16 *)p_vSrc;
        break;
    case 4:
        *(ubiU32 *)p_vDst = *(ubiU32 *)p_vSrc;
        break;
    case 8:
        *(unsigned long long *)p_vDst = *(unsigned long long *)p_vSrc;
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, ulSize);
        break;
    }
    return 1;
}

/* 0x1756d0 */
ubiU8 fn_ucSetDsgVarVector(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    MTH3D_tdstVector *p_stVar = (MTH3D_tdstVector *)p_vVar;

    (void)ucDsgVar;
    R3_CopyWord(&p_stVar->xX, &p_stParam->uParam.stVector.xX);
    R3_CopyWord(&p_stVar->xY, &p_stParam->uParam.stVector.xY);
    R3_CopyWord(&p_stVar->xZ, &p_stParam->uParam.stVector.xZ);
    return 1;
}

/* 0x175a80 — réel ; une valeur d'un autre type est prise comme un entier et convertie
 * EN: float; a value of another type is taken as an integer and converted */
ubiU8 fn_ucSetDsgVarFloat(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    MTH_tdxReal xValue;

    (void)ucDsgVar;
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        xValue = p_stParam->uParam.xValue;
    else
        xValue = (MTH_tdxReal)p_stParam->uParam.lValue;
    *(MTH_tdxReal *)p_vVar = xValue;
    return 1;
}

/* Variable de type pointeur : valeur et type, 1 si le pointeur est non nul
 * EN: Pointer-type variable: value and type, 1 if the pointer is non-null */
static ubiU8 fn_ucGetDsgVarHandle(void *p_vVar, tdstGetSetParam *p_stParam, ubiS32 eType)
{
    void *p_vValue = *(void **)p_vVar;

    p_stParam->uParam.pValue = p_vValue;
    p_stParam->eType = eType;
    return p_vValue != NULL;
}

/* 0x175ca0 */
ubiU8 fn_ucGetDsgVarVisualMaterial(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    return fn_ucGetDsgVarHandle(p_vVar, p_stParam, AI_C_eGetSetTypeVisualMaterial);
}

/* 0x175e70 */
ubiU8 fn_ucGetDsgVar0To65535(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    p_stParam->uParam.lValue = *(ubiU16 *)p_vVar;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return 1;
}

/* 0x175ed0 */
ubiU8 fn_ucGetDsgVar_32768To32767(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    p_stParam->uParam.lValue = *(ubiS16 *)p_vVar;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return 1;
}

/* 0x175f30 */
ubiU8 fn_ucGetDsgVar0To255(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    p_stParam->uParam.lValue = *(ubiU8 *)p_vVar;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return 1;
}

#ifdef R3_NATIVE /* fonctions natives seulement (tables de fonctions : entrées « pas en C »)
                  * EN: native functions only (function tables: "not in C" entries) */
/* 0x175e10 0x175da0 — entier (32 bits ; aussi entier positif) | EN: integer (32 bits; also positive integer) */
ubiU8 fn_ucGetDsgVarInteger(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    p_stParam->uParam.lValue = *(ubiS32 *)p_vVar;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return 1;
}

/* 0x175f90 0x175ff0 — entier -128..127 (aussi booléen : octet signé)
 * EN: integer -128..127 (also boolean: signed byte) */
ubiU8 fn_ucGetDsgVar_128To127(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    p_stParam->uParam.lValue = *(ubiS8 *)p_vVar;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
    return 1;
}

/* Natif : valeur « pointeur » d'un paramètre. L'original copie le premier mot (4 octets) ; si la valeur a été posée
 * comme entier, réel ou vecteur (lValue, xValue, stVector : 4 octets), les 4 octets suivants ne sont pas ceux d'un
 * pointeur : on prend le mot seul (étendu par zéros), comme l'original.
 * EN: Native: "pointer" value of a parameter. The original copies the first word (4 bytes); if the value was set
 * as an integer, float or vector (lValue, xValue, stVector: 4 bytes), the following 4 bytes are not those of a
 * pointer: the word alone is taken (zero-extended), like the original. */
static void *fn_pvDsgVarPointerValue(const tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeInteger || p_stParam->eType == AI_C_eGetSetTypeReal ||
        p_stParam->eType == AI_C_eGetSetTypeVector || p_stParam->eType == 0)
        return (void *)(R3_intptr_t)(ubiU32)p_stParam->uParam.lValue;
    return p_stParam->uParam.pValue;
}

/* 0x175740 0x175020 0x174fb0 — comportement, matériau de jeu ou visuel (pointeur) ; rend 1 s'il n'est pas nul
 * EN: behavior, game or visual material (pointer); returns 1 if not null */
ubiU8 fn_ucSetDsgVarComport(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    *(void **)p_vVar = fn_pvDsgVarPointerValue(p_stParam);
    return fn_pvDsgVarPointerValue(p_stParam) != NULL;
}

/* 0x1757a0 0x1758b0 0x175850 0x175800 0x175580 0x1755e0 — action, entrée, événement sonore, lumière, point de
 * passage, graphe (pointeur)
 * EN: action, input, sound event, light,
 * waypoint, graph (pointer) */
ubiU8 fn_ucSetDsgVarAction(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    *(void **)p_vVar = fn_pvDsgVarPointerValue(p_stParam);
    return 1;
}

/* 0x175630 0x175680 — capacités, texte (mot de 32 bits) | EN: abilities, text (32-bit word) */
ubiU8 fn_ucSetDsgVarCaps(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    *(ubiS32 *)p_vVar = p_stParam->uParam.lValue;
    return 1;
}

/* 0x175970 0x175900 — super-objet, liens (pointeur ; NULL écrit tel quel)
 * EN: superobject, links (pointer; NULL written as is) */
ubiU8 fn_ucSetDsgVarSuperObject(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    *(void **)p_vVar = fn_pvDsgVarPointerValue(p_stParam) != NULL ? fn_pvDsgVarPointerValue(p_stParam) : NULL;
    return 1;
}

#endif /* R3_NATIVE */

/* 0x176050 — la valeur est l'adresse de la liste elle-même | EN: the value is the address of the list itself */
ubiU8 fn_ucGetDsgVarList(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    p_stParam->uParam.pValue = p_vVar;
    p_stParam->eType = AI_C_eGetSetTypeList;
    return 1;
}

/* 0x1760b0 — numéro de texte, 1 s'il est défini | EN: text number, 1 if it is defined */
ubiU8 fn_ucGetDsgVarText(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    ubiS32 lText = *(ubiS32 *)p_vVar;

    (void)ucDsgVar;
    p_stParam->uParam.lValue = lText;
    p_stParam->eType = AI_C_eGetSetTypeText;
    return lText != C_lNoText;
}

/* 0x176190 */
ubiU8 fn_ucGetDsgVarAction(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    return fn_ucGetDsgVarHandle(p_vVar, p_stParam, AI_C_eGetSetTypeAction);
}

/* 0x176200 */
ubiU8 fn_ucGetDsgVarWayPoint(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    p_stParam->uParam.pValue = *(void **)p_vVar;
    p_stParam->eType = AI_C_eGetSetTypeWayPoint;
    return 1;
}

/* 0x176260 */
ubiU8 fn_ucGetDsgVarGraph(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    p_stParam->uParam.pValue = *(void **)p_vVar;
    p_stParam->eType = AI_C_eGetSetTypeGraph;
    return 1;
}

/* 0x1762c0 */
ubiU8 fn_ucGetDsgVarCaps(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    p_stParam->uParam.lValue = *(ubiS32 *)p_vVar;
    p_stParam->eType = AI_C_eGetSetTypeCapability;
    return 1;
}

/* 0x176320 — vecteur, copié mot à mot | EN: vector, copied word by word */
ubiU8 fn_ucGetDsgVarVector(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    MTH3D_tdstVector *p_stVar = (MTH3D_tdstVector *)p_vVar;

    (void)ucDsgVar;
    R3_CopyWord(&p_stParam->uParam.stVector.xX, &p_stVar->xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY, &p_stVar->xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ, &p_stVar->xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return 1;
}

/* 0x176390 */
ubiU8 fn_ucGetDsgVarSOLinks(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    return fn_ucGetDsgVarHandle(p_vVar, p_stParam, AI_C_eGetSetTypeSOLinks);
}

/* 0x176400 */
ubiU8 fn_ucGetDsgVarSuperObject(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    return fn_ucGetDsgVarHandle(p_vVar, p_stParam, AI_C_eGetSetTypeSuperObject);
}

/* 0x176470 */
ubiU8 fn_ucGetDsgVarLight(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    return fn_ucGetDsgVarHandle(p_vVar, p_stParam, AI_C_eGetSetTypeLight);
}

/* 0x1764d0 */
ubiU8 fn_ucGetDsgVarSoundEvent(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    return fn_ucGetDsgVarHandle(p_vVar, p_stParam, AI_C_eGetSetTypeSoundEvent);
}

/* 0x176540 */
ubiU8 fn_ucGetDsgVarInput(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    return fn_ucGetDsgVarHandle(p_vVar, p_stParam, AI_C_eGetSetTypeInput);
}

/* 0x1765a0 — perso : la variable contient un super-objet ; la valeur est son objet moteur s'il s'agit d'un
 * perso (0 sinon) ; 1 si le super-objet est non nul
 * EN: character: the variable contains a superobject; the value is its engine object if it is a
 * character (0 otherwise); 1 if the superobject is non-null */
ubiU8 fn_ucGetDsgVarPerso(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hSO = *(HIE_tdstSuperObject **)p_vVar;
    void *p_vPerso;

    (void)ucDsgVar;
    if (hSO == NULL)
        p_vPerso = NULL;
    else if (hSO->ulTypeOfLinkedObject != C_ulPersoType)
        p_vPerso = NULL;
    else
        p_vPerso = hSO->hLinkedObject;
    p_stParam->uParam.pValue = p_vPerso;
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return hSO != NULL;
}

/* 0x176630 */
ubiU8 fn_ucGetDsgVarFloat(void *p_vVar, ubiU8 ucDsgVar, tdstGetSetParam *p_stParam)
{
    (void)ucDsgVar;
    p_stParam->uParam.xValue = *(MTH_tdxReal *)p_vVar;
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return 1;
}

/* ---- Blocs de l'objet moteur ----------------------------------------------------------------------------
 * EN: ---- Engine object blocks ------------------------------------------------------------------------------- */

/* 0x17d890 */
ubiU32 fn_ul3dDataSizeOf(void)
{
    return C_ul3dDataSize;
}

/* 0x182580 */
ubiU32 fn_ulCollSetSizeOf(void)
{
    return C_ulCollSetSize;
}

/* 0x1846e0 — recopie le micro (8 octets) du modèle dans le clone
 * EN: copies the microphone (8 bytes) of the model into the clone */
void fn_vMicroCopyClone(tdstEngineObject *p_stDst, tdstEngineObject *p_stSrc)
{
    *p_stDst->h_Micro = *p_stSrc->h_Micro;
}

/* 0x184bb0 */
ubiU32 fn_ulMicroSizeOf(void)
{
    return C_ulMicroSize;
}

/* 0x186300 */
ubiU32 fn_ulLightSizeOf(void)
{
    return C_ulMSLightSize;
}

/* 0x186dd0 */
ubiU32 fn_ulMSSoundSizeOf(void)
{
    return C_ulMSSoundSize;
}

/* 0x189200 — le bloc n'est pas libéré : seul le pointeur est oublié
 * EN: the block is not freed: only the pointer is forgotten */
void fn_vSectInfoFree(tdstEngineObject *p_stObject)
{
    p_stObject->h_SectInfo = NULL;
}

/* 0x188be0 — vide dans l'original (blr) : le bloc des secteurs n'est pas copié du modèle (la création d'un « always »
 * pose le secteur courant elle-même)
 * EN: empty in the original (blr): the sector block is not copied from the model (creating an "always"
 * sets the current sector itself) */
void fn_vSectInfoCopyClone(tdstEngineObject *p_stDst, tdstEngineObject *p_stSrc)
{
    (void)p_stDst;
    (void)p_stSrc;
}

/* 0x189350 */
ubiU32 fn_ulSectInfoSizeOf(void)
{
    return C_ulSectInfoSize;
}

/* 0x18a470 */
ubiU32 fn_ulStdGameSizeOf(void)
{
    return C_ulStdGameSize;
}

/* ---- Comparaisons (qsort) ------------------------------------------------------------------------------
 * EN: ---- Comparisons (qsort) ------------------------------------------------------------------------------- */

/* 0x1682c0 — tri par Z décroissant (troisième réel de l'élément)
 * EN: sort by descending Z (third float of the element) */
int fn_iZCompare(const void *p_vA, const void *p_vB)
{
    const MTH3D_tdstVector *p_stA = (const MTH3D_tdstVector *)p_vA;
    const MTH3D_tdstVector *p_stB = (const MTH3D_tdstVector *)p_vB;

    return R3_FloatToS32(p_stB->xZ - p_stA->xZ);
}

/* 0x1c3dd0 — tri par premier mot décroissant | EN: sort by descending first word */
int fn_iCompareFileEntry(const void *p_vA, const void *p_vB)
{
    return *(const ubiS32 *)p_vB - *(const ubiS32 *)p_vA;
}
