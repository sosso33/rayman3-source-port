/*
 * procedures2.c — procédures de l'IA (suite) : son, menus 2D, effets spéciaux, eau.
 * EN: procedures2.c — AI procedures (continued): sound, 2D menus, special effects, water.
 */
#include "ai_fn1.h"

#define M_ProcId(p_stNode) ((p_stNode)[-1].lParam)
#define M_SuperObjectOfPerso(lValue) \
    fn_h_StandardGameGetSuperObject(((tdstEngineObject *)(lValue))->h_StandardGame)

/* Type « tous les sons » des procédures de pause, reprise et arrêt (supposé)
 * EN: "All sounds" type of the pause, resume and stop procedures (assumed) */
#define AI_C_lSoundTypeAll (-2)
/* Option d'effet spécial (GLI_vSetSFXOption) | EN: Special effect option (GLI_vSetSFXOption) */
#define AI_C_ulSFXLightReflection 1
#define AI_C_ulSFXWaterCircles 2
/* Super-objet : recalcul des normales autorisé (supposé)
 * EN: Superobject: recomputation of normals allowed (assumed) */
#define AI_C_ulFlagAllowNormalsRecomputing 0x00200000u

extern ubiS32 SND_g_lObjectTypeVoice;
extern ubiS32 SND_g_lObjectTypeSound;
extern ubiS32 SND_g_lObjectTypeMenu;
extern ubiS32 SND_g_lObjectTypeAmbiance;
extern ubiS32 SND_g_lObjectTypeMusic;

/* Valeur entière d'un paramètre : un réel est tronqué | EN: Integer value of a parameter: a float is truncated */
static ubiS32 fn_lGetParamAsInteger(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return R3_FloatToS32(p_stParam->uParam.xValue);
    return p_stParam->uParam.lValue;
}

/* Valeur réelle d'un paramètre : un entier est converti | EN: Float value of a parameter: an integer is converted */
static MTH_tdxReal fn_xGetParamAsReal(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return p_stParam->uParam.xValue;
    return (MTH_tdxReal)p_stParam->uParam.lValue;
}

/* Type de son des procédures de pause, reprise et arrêt : voix, bruitage, ambiance, musique, menus, tous (de
 * lFirstId à lFirstId + 5 ; ordre de la reprise et de la pause), sinon -1
 * EN: Sound type of the pause, resume and stop procedures: voice, sound effect, ambience, music, menus, all (from
 * lFirstId to lFirstId + 5; order of resume and pause), otherwise -1 */
static ubiS32 fn_lGetSoundType(ubiS32 lIndex)
{
    switch (lIndex) {
    case 0: return SND_g_lObjectTypeVoice;
    case 1: return SND_g_lObjectTypeSound;
    case 2: return SND_g_lObjectTypeAmbiance;
    case 3: return SND_g_lObjectTypeMusic;
    case 4: return SND_g_lObjectTypeMenu;
    case 5: return AI_C_lSoundTypeAll;
    }
    return -1;
}

/* 0x4cb10 — son : perso mécanique du son (750), activation du micro (751), sauvegarde (752) et reprise (753) du
 * dernier thème, sémaphores (779 ajout, 780 retrait), banques nommées (781 chargement, 782 libération)
 * EN: sound: mechanical character of the sound (750), microphone activation (751), save (752) and resume (753) of
 * the last theme, semaphores (779 add, 780 remove), named banks (781 load, 782 release) */
tdstNodeInterpret *fn_p_stSoundProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    HIE_tdstSuperObject *hPerso;
    tdstGetSetParam stParam;
    void *uLastTheme;
    void *p_stMSSound;
    HIE_tdstSuperObject *hMecha;
    ubiS32 lSemaphore;
    char *szBank;

    fn_vGetUltraOperatorPerso(fn_ucGetProcedureUltraOperator(eProcId), hSO, &hPerso);
    switch (eProcId) {
    case 750:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        hMecha = M_SuperObjectOfPerso(stParam.uParam.pValue);
        p_stMSSound = M_hEngineObject(hPerso)->h_MSSound;
        if (p_stMSSound != NULL)
            fn_vMSSoundSetMechaCharacter(p_stMSSound, hMecha);
        break;
    case 751:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vMicroSetActivationFlag(M_hEngineObject(hPerso), M_hEngineObject(hPerso)->h_Micro,
                                   (ubiU8)stParam.uParam.lValue);
        break;
    case 752:
        SND_fn_vSaveLastTheme();
        break;
    case 753:
        if (SND_fn_bGetLastTheme(&uLastTheme) == 1)
            SND_fn_s32SendRequestSound(-1, -1, SND_g_lObjectTypeAmbiance, uLastTheme, 0, NULL);
        break;
    case 779:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lSemaphore = stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        SND_fn_s32AddSemaphoreSound(lSemaphore, stParam.uParam.lValue);
        break;
    case 780:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        SND_fn_bRemoveSemaphoreSound(stParam.uParam.lValue);
        break;
    case 781:
    case 782:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        szBank = FON_fn_szGetTextPointerForHandle(stParam.uParam.lValue);
        if (eProcId == 781)
            SND_fn_bLoadBank(szBank);
        if (eProcId == 782)
            SND_fn_bUnloadBank(szBank);
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErrorUnknownProcedureId, NULL);
        break;
    }
    return p_stNode;
}

/* 0x4cd80 — reprise des sons d'un type (799 à 803), ou de tous (804)
 * EN: resume of the sounds of a type (799 to 803), or of all (804) */
tdstNodeInterpret *fn_p_stSoundProcedureResume(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;
    ubiS32 lType;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lType = (ubiU32)(eProcId - 799) <= 5 ? fn_lGetSoundType(eProcId - 799) : -1;
    if (lType == AI_C_lSoundTypeAll)
        SND_fn_vResumeSound();
    else
        SND_fn_vResumeAllObjectTypeSound(lType);
    return p_stNode;
}

/* 0x4ceb0 — pause des sons d'un type (793 à 797), ou de tous (798)
 * EN: pause of the sounds of a type (793 to 797), or of all (798) */
tdstNodeInterpret *fn_p_stSoundProcedurePause(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);
    tdstGetSetParam stParam;
    ubiS32 lType;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lType = (ubiU32)(eProcId - 793) <= 5 ? fn_lGetSoundType(eProcId - 793) : -1;
    if (lType == AI_C_lSoundTypeAll)
        SND_fn_vPauseSound();
    else
        SND_fn_vPauseAllObjectTypeSound(lType);
    return p_stNode;
}

/* 0x4cfe0 — arrêt des sons d'un type (771 à 775), ou de tous (776)
 * EN: stop of the sounds of a type (771 to 775), or of all (776) */
tdstNodeInterpret *fn_p_stSoundProcedureStopRequest(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = M_ProcId(p_stNode);

    (void)hSO;
    SND_fn_vKillAllObjectTypeSound((ubiU32)(eProcId - 771) <= 5 ? fn_lGetSoundType(eProcId - 771) : -1);
    return p_stNode;
}

/* 0x4d700 — autorise (valeur non nulle) ou interdit le recalcul des normales du super-objet
 * EN: allows (nonzero value) or forbids the recomputation of the superobject's normals */
tdstNodeInterpret *fn_p_stAllowNormalsRecomputing(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (fn_lGetParamAsInteger(&stParam) != 0)
        hSO->ulFlags |= AI_C_ulFlagAllowNormalsRecomputing;
    else
        hSO->ulFlags &= ~AI_C_ulFlagAllowNormalsRecomputing;
    return p_stNode;
}

/* 0x4d7e0 — menus 2D en jeu : principal (870), départ (871), photo (872), bonus (873, 874)
 * EN: in-game 2D menus: main (870), start (871), photo (872), bonus (873, 874) */
tdstNodeInterpret *fn_p_st2DMenuProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    (void)hSO;
    switch (M_ProcId(p_stNode)) {
    case 870: ActivateInGameMenu2D(); break;
    case 871: ActivateInGameMenu2DStart(); break;
    case 872: ActivateInGameMenu2DPhoto(); break;
    case 873: ActivateInGameMenu2DBonus(0); break;
    case 874: ActivateInGameMenu2DBonus(1); break;
    }
    return p_stNode;
}

/* 0x4d920 0x4e290 0x5b3d0 0x5bd20 0x5bee0 0x68430 — procédure sans effet ici : l'argument est évalué
 * EN: procedure with no effect here: the argument is evaluated */
tdstNodeInterpret *fn_p_stGcSetActiveMcSlot(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    return fn_p_stEvalTree(hSO, p_stNode, &stParam);
}

/* 0x4d9a0 */
tdstNodeInterpret *fn_p_stSFX_ActivateWaterCircles(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    GLI_vSetSFXOption(AI_C_ulSFXWaterCircles, fn_lGetParamAsInteger(&stParam));
    return p_stNode;
}

/* 0x4da70 */
tdstNodeInterpret *fn_p_stSFX_ActivateLightReflection(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    GLI_vSetSFXOption(AI_C_ulSFXLightReflection, fn_lGetParamAsInteger(&stParam));
    return p_stNode;
}

/* 0x4db40 — éclaboussure à la position donnée (force, nombre) | EN: splash at the given position (strength, count) */
tdstNodeInterpret *fn_p_stWaterEffect_GenerateSplash(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    MTH3D_tdstVector stPosition;
    MTH_tdxReal xForce;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    stPosition.xX = stParam.uParam.stVector.xX;
    stPosition.xY = stParam.uParam.stVector.xY;
    stPosition.xZ = stParam.uParam.stVector.xZ;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xForce = fn_xGetParamAsReal(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    WAT_vGenerateSplash(&stPosition, xForce, fn_lGetParamAsInteger(&stParam));
    return p_stNode;
}

/* 0x4dc90 — impulsion à la position donnée | EN: impulse at the given position */
tdstNodeInterpret *fn_p_stWaterEffect_GenerateImpulse(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam;
    MTH3D_tdstVector stPosition;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    stPosition.xX = stParam.uParam.stVector.xX;
    stPosition.xY = stParam.uParam.stVector.xY;
    stPosition.xZ = stParam.uParam.stVector.xZ;
    WAT_vGenerateImpulse(&stPosition);
    return p_stNode;
}
