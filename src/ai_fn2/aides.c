/*
 * aides.c — aides communes aux procédures et opérateurs de l'IA : personnage désigné par l'ultra-opérateur,
 * table des types de variables du concepteur, changement de comportement.
 * EN: aides.c — helpers common to the AI procedures and operators: character designated by the ultra-operator,
 * designer variable type table, behavior change.
 */
#include "ai_fn2.h"

#define AI_C_ucProcedureReturnChangeComport 8 /* valeur rendue par la procédure après un changement de comportement (supposé)
                                               * EN: value returned by the procedure after a behavior change
                                               * (assumed) */

/* 0x69690 — personnage visé par l'ultra-opérateur : celui qu'un opérateur « perso. » a mémorisé, sinon le
 * super-objet courant. Le personnage mémorisé n'est consommé que si ucOperator est non nul (sinon *p_hPerso
 * n'est pas écrit).
 * EN: character targeted by the ultra-operator: the one a "perso." operator stored, otherwise the current
 * superobject. The stored character is consumed only if ucOperator is non-zero (otherwise *p_hPerso is not
 * written). */
void fn_vGetUltraOperatorPerso(ubiU8 ucOperator, HIE_tdstSuperObject *hSO, HIE_tdstSuperObject **p_hPerso)
{
    HIE_tdstSuperObject **p_hUltraPerso = &AI_g_hUltraOperatorPerso;

    if (*p_hUltraPerso == NULL) {
        *p_hPerso = hSO;
        return;
    }
    if (ucOperator == 0)
        return;
    *p_hPerso = *p_hUltraPerso;
    *p_hUltraPerso = NULL;
}

/* 0x69720 — mémorise le personnage de l'ultra-opérateur (rien si c'est le super-objet courant)
 * EN: stores the ultra-operator's character (nothing if it is the current superobject) */
void fn_vSetUltraOperatorPerso(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hPerso)
{
    if (hSO == hPerso)
        hPerso = NULL;
    AI_g_hUltraOperatorPerso = hPerso;
}

/* 0x6a590 — évalue le personnage d'un opérateur « perso. » (valeur : objet moteur) ; rend le nœud suivant
 * EN: evaluates the character of a "perso." operator (value: engine object); returns the next node */
tdstNodeInterpret *fn_p_stOperatorGetPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           HIE_tdstSuperObject **p_hPerso)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    tdstEngineObject *p_stObject = (tdstEngineObject *)stParam.uParam.hSuperObject;

    *p_hPerso = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
    return p_stNext;
}

/* 0x6c630 — fonction d'écriture d'une variable du concepteur selon son type
 * EN: write function of a designer variable according to its type */
void *fn_p_fn_pGetDsgVarSetFunctionPtr(ubiS32 eDsgVarTypeId)
{
    return AI_g_a_stDsgVarTypeTable[eDsgVarTypeId].p_fnSet;
}

/* 0x6c690 — fonction de lecture d'une variable du concepteur selon son type
 * EN: read function of a designer variable according to its type */
void *fn_p_fn_pGetDsgVarGetFunctionPtr(ubiS32 eDsgVarTypeId)
{
    return AI_g_a_stDsgVarTypeTable[eDsgVarTypeId].p_fnGet;
}

/* 0x66080 — change le comportement de l'intelligence s'il diffère du comportement courant ; si le changement a
 * eu lieu et que bKeepGoing est nul, la procédure en cours rend « comportement changé » (supposé : arrêt du
 * script courant)
 * EN: changes the intelligence's behavior if it differs from the current one; if the change happened and
 * bKeepGoing is zero, the running procedure returns "behavior changed" (assumed: stops the current
 * script) */
void fn_vInternalChangeComportProcedure(tdstIntelligence *p_stIntell, tdstComport *p_stComport, ubiU8 bKeepGoing)
{
    if (p_stIntell->p_stCurrentComport == p_stComport)
        return;
    if ((ubiU8)fn_ucChangeComportIntell(p_stIntell, p_stComport) == 0)
        return;
    if (bKeepGoing != 0)
        return;
    AI_g_lLoopDepth = 0;   /* plus aucune boucle en cours | EN: no loop running anymore */
    fn_vSetProcedureActionReturn(AI_C_ucProcedureReturnChangeComport);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_fn_ucGetDsgVar0To255[] __asm__(R3_ASM_NAME("fn_ucGetDsgVar0To255"));
extern char r3n_fn_ucGetDsgVar0To65535[] __asm__(R3_ASM_NAME("fn_ucGetDsgVar0To65535"));
extern char r3n_fn_ucGetDsgVarAction[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarAction"));
extern char r3n_fn_ucGetDsgVarArray[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarArray"));
extern char r3n_fn_ucGetDsgVarCaps[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarCaps"));
extern char r3n_fn_ucGetDsgVarComport[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarComport"));
extern char r3n_fn_ucGetDsgVarFloat[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarFloat"));
extern char r3n_fn_ucGetDsgVarGameMaterial[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarGameMaterial"));
extern char r3n_fn_ucGetDsgVarGraph[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarGraph"));
extern char r3n_fn_ucGetDsgVarInput[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarInput"));
extern char r3n_fn_ucGetDsgVarInteger[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarInteger"));
extern char r3n_fn_ucGetDsgVarLight[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarLight"));
extern char r3n_fn_ucGetDsgVarList[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarList"));
extern char r3n_fn_ucGetDsgVarPerso[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarPerso"));
extern char r3n_fn_ucGetDsgVarSOLinks[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarSOLinks"));
extern char r3n_fn_ucGetDsgVarSoundEvent[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarSoundEvent"));
extern char r3n_fn_ucGetDsgVarSuperObject[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarSuperObject"));
extern char r3n_fn_ucGetDsgVarText[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarText"));
extern char r3n_fn_ucGetDsgVarVector[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarVector"));
extern char r3n_fn_ucGetDsgVarVisualMaterial[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarVisualMaterial"));
extern char r3n_fn_ucGetDsgVarWayPoint[] __asm__(R3_ASM_NAME("fn_ucGetDsgVarWayPoint"));
extern char r3n_fn_ucGetDsgVar_128To127[] __asm__(R3_ASM_NAME("fn_ucGetDsgVar_128To127"));
extern char r3n_fn_ucGetDsgVar_32768To32767[] __asm__(R3_ASM_NAME("fn_ucGetDsgVar_32768To32767"));
extern char r3n_fn_ucGetFieldAbsoluteAxisZ[] __asm__(R3_ASM_NAME("fn_ucGetFieldAbsoluteAxisZ"));
extern char r3n_fn_ucGetFieldNormSpeed[] __asm__(R3_ASM_NAME("fn_ucGetFieldNormSpeed"));
extern char r3n_fn_ucGetFieldOrientation[] __asm__(R3_ASM_NAME("fn_ucGetFieldOrientation"));
extern char r3n_fn_ucGetFieldPadAnalogForce[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadAnalogForce"));
extern char r3n_fn_ucGetFieldPadGlobalVector[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadGlobalVector"));
extern char r3n_fn_ucGetFieldPadHorizontalAxis[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadHorizontalAxis"));
extern char r3n_fn_ucGetFieldPadRotationAngle[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadRotationAngle"));
extern char r3n_fn_ucGetFieldPadSector[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadSector"));
extern char r3n_fn_ucGetFieldPadTrueAnalogForce[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadTrueAnalogForce"));
extern char r3n_fn_ucGetFieldPadVerticalAxis[] __asm__(R3_ASM_NAME("fn_ucGetFieldPadVerticalAxis"));
extern char r3n_fn_ucGetFieldPosition[] __asm__(R3_ASM_NAME("fn_ucGetFieldPosition"));
extern char r3n_fn_ucGetFieldPrevComportIntell[] __asm__(R3_ASM_NAME("fn_ucGetFieldPrevComportIntell"));
extern char r3n_fn_ucGetFieldPrevComportReflex[] __asm__(R3_ASM_NAME("fn_ucGetFieldPrevComportReflex"));
extern char r3n_fn_ucGetFieldShadowScaleX[] __asm__(R3_ASM_NAME("fn_ucGetFieldShadowScaleX"));
extern char r3n_fn_ucGetFieldShadowScaleY[] __asm__(R3_ASM_NAME("fn_ucGetFieldShadowScaleY"));
extern char r3n_fn_ucGetFieldSpeed[] __asm__(R3_ASM_NAME("fn_ucGetFieldSpeed"));
extern char r3n_fn_ucGetFieldSystemDate[] __asm__(R3_ASM_NAME("fn_ucGetFieldSystemDate"));
extern char r3n_fn_ucGetFieldSystemTime[] __asm__(R3_ASM_NAME("fn_ucGetFieldSystemTime"));
extern char r3n_fn_ucSetDsgVar0To255[] __asm__(R3_ASM_NAME("fn_ucSetDsgVar0To255"));
extern char r3n_fn_ucSetDsgVar0To65535[] __asm__(R3_ASM_NAME("fn_ucSetDsgVar0To65535"));
extern char r3n_fn_ucSetDsgVarAction[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarAction"));
extern char r3n_fn_ucSetDsgVarArray[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarArray"));
extern char r3n_fn_ucSetDsgVarCaps[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarCaps"));
extern char r3n_fn_ucSetDsgVarComport[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarComport"));
extern char r3n_fn_ucSetDsgVarFloat[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarFloat"));
extern char r3n_fn_ucSetDsgVarList[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarList"));
extern char r3n_fn_ucSetDsgVarPerso[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarPerso"));
extern char r3n_fn_ucSetDsgVarPositiveInteger[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarPositiveInteger"));
extern char r3n_fn_ucSetDsgVarSuperObject[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarSuperObject"));
extern char r3n_fn_ucSetDsgVarVector[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarVector"));
extern char r3n_fn_ucSetFieldDefaultFunction[] __asm__(R3_ASM_NAME("fn_ucSetFieldDefaultFunction"));
extern char r3n_fn_ucSetFieldOrientation[] __asm__(R3_ASM_NAME("fn_ucSetFieldOrientation"));
extern char r3n_fn_ucSetFieldPadAnalogForce[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadAnalogForce"));
extern char r3n_fn_ucSetFieldPadGlobalVector[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadGlobalVector"));
extern char r3n_fn_ucSetFieldPadHorizontalAxis[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadHorizontalAxis"));
extern char r3n_fn_ucSetFieldPadRotationAngle[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadRotationAngle"));
extern char r3n_fn_ucSetFieldPadSector[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadSector"));
extern char r3n_fn_ucSetFieldPadTrueAnalogForce[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadTrueAnalogForce"));
extern char r3n_fn_ucSetFieldPadVerticalAxis[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadVerticalAxis"));
extern char r3n_fn_ucSetFieldShadowScaleX[] __asm__(R3_ASM_NAME("fn_ucSetFieldShadowScaleX"));
extern char r3n_fn_ucSetFieldShadowScaleY[] __asm__(R3_ASM_NAME("fn_ucSetFieldShadowScaleY"));
extern char r3n_fn_ucSetFieldSystemDate[] __asm__(R3_ASM_NAME("fn_ucSetFieldSystemDate"));
extern char r3n_fn_ucSetFieldSystemTime[] __asm__(R3_ASM_NAME("fn_ucSetFieldSystemTime"));
extern char r3n_fn_vGetFieldTypeFloat[] __asm__(R3_ASM_NAME("fn_vGetFieldTypeFloat"));
extern char r3n_fn_vGetFieldTypeInteger[] __asm__(R3_ASM_NAME("fn_vGetFieldTypeInteger"));
extern char r3n_fn_vGetFieldTypeVector[] __asm__(R3_ASM_NAME("fn_vGetFieldTypeVector"));
extern char r3n_fn_vSetFieldType0To255[] __asm__(R3_ASM_NAME("fn_vSetFieldType0To255"));
ubiS32 AI_g_a_lLoopCount[50];   /* données+0x16bcc0 */
ubiS32 AI_g_a_lTextIntegerParameters[10];   /* données+0x16f308 */
tdstNodeInterpret *AI_g_a_p_stLoopBody[50];   /* données+0x16bbf8 */
tdstNodeInterpret *AI_g_a_p_stLoopStart[50];   /* données+0x16bb30 */
AI_tdstBatchEntry_ AI_g_a_stBatchEntries[20];   /* données+0x16f3b0 */
AI_tdstDsgVarTypeEntry_ AI_g_a_stDsgVarTypeTable[35] = {{1, (void *)r3n_fn_ucGetDsgVar_128To127 /* fn_ucGetDsgVarBoolean : même code */, (void *)r3n_fn_ucSetDsgVar0To255 /* fn_ucSetDsgVarBoolean : même code */}, {2, (void *)r3n_fn_ucGetDsgVar_128To127, (void *)r3n_fn_ucSetDsgVar0To255 /* fn_ucSetDsgVar_128To127 : même code */}, {3, (void *)r3n_fn_ucGetDsgVar0To255, (void *)r3n_fn_ucSetDsgVar0To255}, {4, (void *)r3n_fn_ucGetDsgVar_32768To32767, (void *)r3n_fn_ucSetDsgVar0To65535 /* fn_ucSetDsgVar_32768To32767 : même code */}, {5, (void *)r3n_fn_ucGetDsgVar0To65535, (void *)r3n_fn_ucSetDsgVar0To65535}, {6, (void *)r3n_fn_ucGetDsgVarInteger, (void *)r3n_fn_ucSetDsgVarPositiveInteger /* fn_ucSetDsgVarInteger : même code */}, {7, (void *)r3n_fn_ucGetDsgVarInteger /* fn_ucGetDsgVarPositiveInteger : même code */, (void *)r3n_fn_ucSetDsgVarPositiveInteger}, {8, (void *)r3n_fn_ucGetDsgVarFloat, (void *)r3n_fn_ucSetDsgVarFloat}, {21, (void *)r3n_fn_ucGetDsgVarVector, (void *)r3n_fn_ucSetDsgVarVector}, {12, (void *)r3n_fn_ucGetDsgVarList, (void *)r3n_fn_ucSetDsgVarList}, {34, (void *)r3n_fn_ucGetDsgVarComport, (void *)r3n_fn_ucSetDsgVarComport}, {24, (void *)r3n_fn_ucGetDsgVarAction, (void *)r3n_fn_ucSetDsgVarAction}, {44, (void *)r3n_fn_ucGetDsgVarCaps, (void *)r3n_fn_ucSetDsgVarCaps}, {25, (void *)r3n_fn_ucGetDsgVarInput, (void *)r3n_fn_ucSetDsgVarAction /* fn_ucSetDsgVarInput : même code */}, {33, (void *)r3n_fn_ucGetDsgVarSoundEvent, (void *)r3n_fn_ucSetDsgVarAction /* fn_ucSetDsgVarSoundEvent : même code */}, {43, (void *)r3n_fn_ucGetDsgVarLight, (void *)r3n_fn_ucSetDsgVarAction /* fn_ucSetDsgVarLight : même code */}, {38, (void *)r3n_fn_ucGetDsgVarGameMaterial, (void *)r3n_fn_ucSetDsgVarComport /* fn_ucSetDsgVarGameMaterial : même code */}, {39, (void *)r3n_fn_ucGetDsgVarVisualMaterial, (void *)r3n_fn_ucSetDsgVarComport /* fn_ucSetDsgVarVisualMaterial : même code */}, {11, (void *)r3n_fn_ucGetDsgVarPerso, (void *)r3n_fn_ucSetDsgVarPerso}, {10, (void *)r3n_fn_ucGetDsgVarWayPoint, (void *)r3n_fn_ucSetDsgVarAction /* fn_ucSetDsgVarWayPoint : même code */}, {45, (void *)r3n_fn_ucGetDsgVarGraph, (void *)r3n_fn_ucSetDsgVarAction /* fn_ucSetDsgVarGraph : même code */}, {36, (void *)r3n_fn_ucGetDsgVarText, (void *)r3n_fn_ucSetDsgVarCaps /* fn_ucSetDsgVarText : même code */}, {30, (void *)r3n_fn_ucGetDsgVarSuperObject, (void *)r3n_fn_ucSetDsgVarSuperObject}, {46, (void *)r3n_fn_ucGetDsgVarSOLinks, (void *)r3n_fn_ucSetDsgVarSuperObject /* fn_ucSetDsgVarSOLinks : même code */}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}};   /* données+0xf3ac */
AI_tdstFieldTableEntry_ AI_g_a_stFieldTable[20] = {{2, (void *)r3n_fn_ucGetFieldPosition, (void *)r3n_fn_ucSetFieldDefaultFunction}, {2, (void *)r3n_fn_ucGetFieldOrientation, (void *)r3n_fn_ucSetFieldOrientation}, {2, (void *)r3n_fn_ucGetFieldSpeed, (void *)r3n_fn_ucSetFieldDefaultFunction}, {1, (void *)r3n_fn_ucGetFieldNormSpeed, (void *)r3n_fn_ucSetFieldDefaultFunction}, {2, (void *)r3n_fn_ucGetFieldAbsoluteAxisZ /* fn_ucGetFieldAbsoluteAxisX : même code */, (void *)r3n_fn_ucSetFieldDefaultFunction}, {2, (void *)r3n_fn_ucGetFieldAbsoluteAxisZ /* fn_ucGetFieldAbsoluteAxisY : même code */, (void *)r3n_fn_ucSetFieldDefaultFunction}, {2, (void *)r3n_fn_ucGetFieldAbsoluteAxisZ, (void *)r3n_fn_ucSetFieldDefaultFunction}, {3, (void *)r3n_fn_ucGetFieldPrevComportIntell, (void *)r3n_fn_ucSetFieldDefaultFunction}, {3, (void *)r3n_fn_ucGetFieldPrevComportReflex, (void *)r3n_fn_ucSetFieldDefaultFunction}, {1, (void *)r3n_fn_ucGetFieldShadowScaleX, (void *)r3n_fn_ucSetFieldShadowScaleX}, {1, (void *)r3n_fn_ucGetFieldShadowScaleY, (void *)r3n_fn_ucSetFieldShadowScaleY}, {2, (void *)r3n_fn_ucGetFieldPadGlobalVector, (void *)r3n_fn_ucSetFieldPadGlobalVector}, {0, (void *)r3n_fn_ucGetFieldPadHorizontalAxis, (void *)r3n_fn_ucSetFieldPadHorizontalAxis}, {0, (void *)r3n_fn_ucGetFieldPadVerticalAxis, (void *)r3n_fn_ucSetFieldPadVerticalAxis}, {1, (void *)r3n_fn_ucGetFieldPadAnalogForce, (void *)r3n_fn_ucSetFieldPadAnalogForce}, {1, (void *)r3n_fn_ucGetFieldPadTrueAnalogForce, (void *)r3n_fn_ucSetFieldPadTrueAnalogForce}, {1, (void *)r3n_fn_ucGetFieldPadRotationAngle, (void *)r3n_fn_ucSetFieldPadRotationAngle}, {0, (void *)r3n_fn_ucGetFieldPadSector, (void *)r3n_fn_ucSetFieldPadSector}, {0, (void *)r3n_fn_ucGetFieldSystemDate, (void *)r3n_fn_ucSetFieldSystemDate}, {0, (void *)r3n_fn_ucGetFieldSystemTime, (void *)r3n_fn_ucSetFieldSystemTime}};   /* données+0xf280 */
AI_tdstFieldTableEntry_ AI_g_a_stFieldTypeTable[5] = {{6, (void *)r3n_fn_vGetFieldTypeInteger, (void *)r3n_fn_vSetFieldType0To255 /* fn_vSetFieldTypeInteger : même code */}, {8, (void *)r3n_fn_vGetFieldTypeFloat, (void *)r3n_fn_vGetFieldTypeFloat /* fn_vSetFieldTypeFloat : même code */}, {21, (void *)r3n_fn_vGetFieldTypeVector, (void *)r3n_fn_vGetFieldTypeVector /* fn_vSetFieldTypeVector : même code */}, {34, (void *)r3n_fn_vGetFieldTypeVector /* fn_vGetFieldTypeComport : même code */, (void *)r3n_fn_vGetFieldTypeVector /* fn_vSetFieldTypeComport : même code */}, {3, (void *)r3n_fn_vGetFieldTypeInteger /* fn_vGetFieldType0To255 : même code */, (void *)r3n_fn_vSetFieldType0To255}};   /* données+0xf370 */
MTH_tdxReal AI_g_a_xTextRealParameters[10];   /* données+0x16f2e0 */
GLI_tdstMaterial *AI_g_hCurrentSkinMaterial;   /* données+0x4448 */
HIE_tdstSuperObject *AI_g_hUltraOperatorPerso;   /* données+0x16fb24 */
ubiU32 AI_g_lSPOMoveUnknown;   /* données+0x16f2d8 */
AI_tdstMagicAndAirPoints_ AI_g_stMagicAndAirPoints;   /* données+0x16fca0 */
ubiU8 AI_g_ucSavedNumberOfColumns;   /* données+0x4445 */
ubiU8 AI_g_ucSavedNumberOfPlayers;   /* données+0x4446 */
ubiU8 AI_g_ucTextSuperImposed = 0x1u;   /* données+0xea59 */
ubiU16 AI_g_uwNbBatchEntries;   /* données+0x444c */
#endif /* R3_NATIVE */
