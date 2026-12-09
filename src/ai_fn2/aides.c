/*
 * aides.c — aides communes aux procédures et opérateurs de l'IA : personnage désigné par l'ultra-opérateur,
 * table des types de variables du concepteur, changement de comportement.
 */
#include "ai_fn2.h"

#define AI_C_ucProcedureReturnChangeComport 8 /* valeur rendue par la procédure après un changement de comportement (supposé) */

/* 0x69690 — personnage visé par l'ultra-opérateur : celui qu'un opérateur « perso. » a mémorisé, sinon le
 * super-objet courant. Le personnage mémorisé n'est consommé que si ucOperator est non nul (sinon *p_hPerso
 * n'est pas écrit). */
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

/* 0x69720 — mémorise le personnage de l'ultra-opérateur (rien si c'est le super-objet courant) */
void fn_vSetUltraOperatorPerso(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hPerso)
{
    if (hSO == hPerso)
        hPerso = NULL;
    AI_g_hUltraOperatorPerso = hPerso;
}

/* 0x6a590 — évalue le personnage d'un opérateur « perso. » (valeur : objet moteur) ; rend le nœud suivant */
tdstNodeInterpret *fn_p_stOperatorGetPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                           HIE_tdstSuperObject **p_hPerso)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    tdstEngineObject *p_stObject = (tdstEngineObject *)stParam.uParam.hSuperObject;

    *p_hPerso = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);
    return p_stNext;
}

/* 0x6c630 — fonction d'écriture d'une variable du concepteur selon son type */
void *fn_p_fn_pGetDsgVarSetFunctionPtr(ubiS32 eDsgVarTypeId)
{
    return AI_g_a_stDsgVarTypeTable[eDsgVarTypeId].p_fnSet;
}

/* 0x6c690 — fonction de lecture d'une variable du concepteur selon son type */
void *fn_p_fn_pGetDsgVarGetFunctionPtr(ubiS32 eDsgVarTypeId)
{
    return AI_g_a_stDsgVarTypeTable[eDsgVarTypeId].p_fnGet;
}

/* 0x66080 — change le comportement de l'intelligence s'il diffère du comportement courant ; si le changement a
 * eu lieu et que bKeepGoing est nul, la procédure en cours rend « comportement changé » (supposé : arrêt du
 * script courant) */
void fn_vInternalChangeComportProcedure(tdstIntelligence *p_stIntell, tdstComport *p_stComport, ubiU8 bKeepGoing)
{
    if (p_stIntell->p_stCurrentComport == p_stComport)
        return;
    if ((ubiU8)fn_ucChangeComportIntell(p_stIntell, p_stComport) == 0)
        return;
    if (bKeepGoing != 0)
        return;
    AI_g_lLoopDepth = 0;   /* plus aucune boucle en cours */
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
extern char r3n_fn_ucSetDsgVarArray[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarArray"));
extern char r3n_fn_ucSetDsgVarFloat[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarFloat"));
extern char r3n_fn_ucSetDsgVarList[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarList"));
extern char r3n_fn_ucSetDsgVarPerso[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarPerso"));
extern char r3n_fn_ucSetDsgVarPositiveInteger[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarPositiveInteger"));
extern char r3n_fn_ucSetDsgVarVector[] __asm__(R3_ASM_NAME("fn_ucSetDsgVarVector"));
extern char r3n_fn_ucSetFieldPadAnalogForce[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadAnalogForce"));
extern char r3n_fn_ucSetFieldPadGlobalVector[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadGlobalVector"));
extern char r3n_fn_ucSetFieldPadHorizontalAxis[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadHorizontalAxis"));
extern char r3n_fn_ucSetFieldPadRotationAngle[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadRotationAngle"));
extern char r3n_fn_ucSetFieldPadSector[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadSector"));
extern char r3n_fn_ucSetFieldPadTrueAnalogForce[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadTrueAnalogForce"));
extern char r3n_fn_ucSetFieldPadVerticalAxis[] __asm__(R3_ASM_NAME("fn_ucSetFieldPadVerticalAxis"));
extern char r3n_fn_ucSetFieldShadowScaleX[] __asm__(R3_ASM_NAME("fn_ucSetFieldShadowScaleX"));
extern char r3n_fn_ucSetFieldShadowScaleY[] __asm__(R3_ASM_NAME("fn_ucSetFieldShadowScaleY"));
extern char r3n_fn_vSetFieldType0To255[] __asm__(R3_ASM_NAME("fn_vSetFieldType0To255"));
ubiS32 AI_g_a_lLoopCount[50];   /* données+0x16bcc0 */
ubiS32 AI_g_a_lTextIntegerParameters[10];   /* données+0x16f308 */
tdstNodeInterpret *AI_g_a_p_stLoopBody[50];   /* données+0x16bbf8 */
tdstNodeInterpret *AI_g_a_p_stLoopStart[50];   /* données+0x16bb30 */
AI_tdstBatchEntry_ AI_g_a_stBatchEntries[20];   /* données+0x16f3b0 */
AI_tdstDsgVarTypeEntry_ AI_g_a_stDsgVarTypeTable[35] = {{1, 0 /* code+0x175ff0 fn_ucGetDsgVarBoolean : pas en C */, 0 /* code+0x1753f0 fn_ucSetDsgVarBoolean : pas en C */}, {2, 0 /* code+0x175f90 fn_ucGetDsgVar_128To127 : pas en C */, 0 /* code+0x175360 fn_ucSetDsgVar_128To127 : pas en C */}, {3, (void *)r3n_fn_ucGetDsgVar0To255, (void *)r3n_fn_ucSetDsgVar0To255}, {4, (void *)r3n_fn_ucGetDsgVar_32768To32767, 0 /* code+0x175240 fn_ucSetDsgVar_32768To32767 : pas en C */}, {5, (void *)r3n_fn_ucGetDsgVar0To65535, (void *)r3n_fn_ucSetDsgVar0To65535}, {6, 0 /* code+0x175e10 fn_ucGetDsgVarInteger : pas en C */, 0 /* code+0x175120 fn_ucSetDsgVarInteger : pas en C */}, {7, 0 /* code+0x175da0 fn_ucGetDsgVarPositiveInteger : pas en C */, (void *)r3n_fn_ucSetDsgVarPositiveInteger}, {8, (void *)r3n_fn_ucGetDsgVarFloat, (void *)r3n_fn_ucSetDsgVarFloat}, {21, (void *)r3n_fn_ucGetDsgVarVector, (void *)r3n_fn_ucSetDsgVarVector}, {12, (void *)r3n_fn_ucGetDsgVarList, (void *)r3n_fn_ucSetDsgVarList}, {34, (void *)r3n_fn_ucGetDsgVarComport, 0 /* code+0x175740 fn_ucSetDsgVarComport : pas en C */}, {24, (void *)r3n_fn_ucGetDsgVarAction, 0 /* code+0x1757a0 fn_ucSetDsgVarAction : pas en C */}, {44, (void *)r3n_fn_ucGetDsgVarCaps, 0 /* code+0x175630 fn_ucSetDsgVarCaps : pas en C */}, {25, (void *)r3n_fn_ucGetDsgVarInput, 0 /* code+0x1758b0 fn_ucSetDsgVarInput : pas en C */}, {33, (void *)r3n_fn_ucGetDsgVarSoundEvent, 0 /* code+0x175850 fn_ucSetDsgVarSoundEvent : pas en C */}, {43, (void *)r3n_fn_ucGetDsgVarLight, 0 /* code+0x175800 fn_ucSetDsgVarLight : pas en C */}, {38, (void *)r3n_fn_ucGetDsgVarGameMaterial, 0 /* code+0x175020 fn_ucSetDsgVarGameMaterial : pas en C */}, {39, (void *)r3n_fn_ucGetDsgVarVisualMaterial, 0 /* code+0x174fb0 fn_ucSetDsgVarVisualMaterial : pas en C */}, {11, (void *)r3n_fn_ucGetDsgVarPerso, (void *)r3n_fn_ucSetDsgVarPerso}, {10, (void *)r3n_fn_ucGetDsgVarWayPoint, 0 /* code+0x175580 fn_ucSetDsgVarWayPoint : pas en C */}, {45, (void *)r3n_fn_ucGetDsgVarGraph, 0 /* code+0x1755e0 fn_ucSetDsgVarGraph : pas en C */}, {36, (void *)r3n_fn_ucGetDsgVarText, 0 /* code+0x175680 fn_ucSetDsgVarText : pas en C */}, {30, (void *)r3n_fn_ucGetDsgVarSuperObject, 0 /* code+0x175970 fn_ucSetDsgVarSuperObject : pas en C */}, {46, (void *)r3n_fn_ucGetDsgVarSOLinks, 0 /* code+0x175900 fn_ucSetDsgVarSOLinks : pas en C */}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}, {42, (void *)r3n_fn_ucGetDsgVarArray, (void *)r3n_fn_ucSetDsgVarArray}};   /* données+0xf3ac */
AI_tdstFieldTableEntry_ AI_g_a_stFieldTable[20] = {{2, (void *)r3n_fn_ucGetFieldPosition, 0 /* code+0x6c4f0 fn_ucSetFieldDefaultFunction : pas en C */}, {2, (void *)r3n_fn_ucGetFieldOrientation, 0 /* code+0x6c0e0 fn_ucSetFieldOrientation : pas en C */}, {2, (void *)r3n_fn_ucGetFieldSpeed, 0 /* code+0x6c4f0 fn_ucSetFieldDefaultFunction : pas en C */}, {1, (void *)r3n_fn_ucGetFieldNormSpeed, 0 /* code+0x6c4f0 fn_ucSetFieldDefaultFunction : pas en C */}, {2, 0 /* code+0x6bcd0 fn_ucGetFieldAbsoluteAxisX : pas en C */, 0 /* code+0x6c4f0 fn_ucSetFieldDefaultFunction : pas en C */}, {2, 0 /* code+0x6bc10 fn_ucGetFieldAbsoluteAxisY : pas en C */, 0 /* code+0x6c4f0 fn_ucSetFieldDefaultFunction : pas en C */}, {2, (void *)r3n_fn_ucGetFieldAbsoluteAxisZ, 0 /* code+0x6c4f0 fn_ucSetFieldDefaultFunction : pas en C */}, {3, (void *)r3n_fn_ucGetFieldPrevComportIntell, 0 /* code+0x6c4f0 fn_ucSetFieldDefaultFunction : pas en C */}, {3, (void *)r3n_fn_ucGetFieldPrevComportReflex, 0 /* code+0x6c4f0 fn_ucSetFieldDefaultFunction : pas en C */}, {1, (void *)r3n_fn_ucGetFieldShadowScaleX, (void *)r3n_fn_ucSetFieldShadowScaleX}, {1, (void *)r3n_fn_ucGetFieldShadowScaleY, (void *)r3n_fn_ucSetFieldShadowScaleY}, {2, (void *)r3n_fn_ucGetFieldPadGlobalVector, (void *)r3n_fn_ucSetFieldPadGlobalVector}, {0, (void *)r3n_fn_ucGetFieldPadHorizontalAxis, (void *)r3n_fn_ucSetFieldPadHorizontalAxis}, {0, (void *)r3n_fn_ucGetFieldPadVerticalAxis, (void *)r3n_fn_ucSetFieldPadVerticalAxis}, {1, (void *)r3n_fn_ucGetFieldPadAnalogForce, (void *)r3n_fn_ucSetFieldPadAnalogForce}, {1, (void *)r3n_fn_ucGetFieldPadTrueAnalogForce, (void *)r3n_fn_ucSetFieldPadTrueAnalogForce}, {1, (void *)r3n_fn_ucGetFieldPadRotationAngle, (void *)r3n_fn_ucSetFieldPadRotationAngle}, {0, (void *)r3n_fn_ucGetFieldPadSector, (void *)r3n_fn_ucSetFieldPadSector}, {0, (void *)r3n_fn_ucGetFieldSystemDate, 0 /* code+0x6b170 fn_ucSetFieldSystemDate : pas en C */}, {0, (void *)r3n_fn_ucGetFieldSystemTime, 0 /* code+0x6b030 fn_ucSetFieldSystemTime : pas en C */}};   /* données+0xf280 */
AI_tdstFieldTableEntry_ AI_g_a_stFieldTypeTable[5] = {{6, 0 /* code+0x74340 fn_vGetFieldTypeInteger : pas en C */, 0 /* code+0x74620 fn_vSetFieldTypeInteger : pas en C */}, {8, 0 /* code+0x743b0 fn_vGetFieldTypeFloat : pas en C */, 0 /* code+0x74680 fn_vSetFieldTypeFloat : pas en C */}, {21, 0 /* code+0x74430 fn_vGetFieldTypeVector : pas en C */, 0 /* code+0x74700 fn_vSetFieldTypeVector : pas en C */}, {34, 0 /* code+0x74480 fn_vGetFieldTypeComport : pas en C */, 0 /* code+0x74750 fn_vSetFieldTypeComport : pas en C */}, {3, 0 /* code+0x742d0 fn_vGetFieldType0To255 : pas en C */, (void *)r3n_fn_vSetFieldType0To255}};   /* données+0xf370 */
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
