/*
 * proc_affichage.c — procédures de l'IA pour l'affichage : drapeaux de dessin, effet sinusoïdal, vignettes,
 * matériaux visuels, transparence, matériaux de peau.
 * EN: proc_affichage.c — AI procedures for display: drawing flags, sine effect, vignettes, visual materials,
 * transparency, skin materials.
 */
#include "ai_fn2.h"

/* Mode d'un drapeau : 0 effacer, 1 poser, 2 inverser, autre : inchangé
 * EN: Mode of a flag: 0 clear, 1 set, 2 toggle, other: unchanged */
#define AI_C_lFlagClear 0
#define AI_C_lFlagSet 1
#define AI_C_lFlagToggle 2
#define AI_C_lMaxFlagBit 31

#define AI_C_ulDrawMaskHidden 0x8u            /* bit de lDrawModeMask : objet non dessiné (supposé)
                                               * EN: bit of lDrawModeMask: object not drawn (assumed) */
#define AI_C_ulSOFlagChannelTransparency 0x10000u /* drapeau du super-objet d'un canal rendu transparent (supposé)
                                                   * EN: flag of a channel superobject made transparent (assumed) */

/* Identifiants de procédures | EN: Procedure identifiers */
#define AI_C_eProcSinusSetStateFirst 64       /* 64..67 : effacer / poser le bit 0, effacer / poser le bit 1
                                               * EN: 64..67: clear / set bit 0, clear / set bit 1 */
#define AI_C_eProcSinusRLIAmp 64
#define AI_C_eProcSinusRLIBase 65
#define AI_C_eProcSinusFreqBoth 58            /* deux fréquences seulement, appliquées au maillage et au RLI
                                               * EN: only two frequencies, applied to the mesh and to the RLI */
#define AI_C_eProcSinusFreqBoth2 61
#define AI_C_eProcSinusFreqMesh 62
#define AI_C_eProcSinusFreqRLI 63
#define AI_C_eProcDisplayVignette 131
#define AI_C_eProcHideVignette 132
#define AI_C_eProcMatColor 152
#define AI_C_eProcMatSpecularExponent 153
#define AI_C_eProcMatSpecularColor 154
#define AI_C_eProcMatDiffuse 155
#define AI_C_eProcMatAmbient 156
#define AI_C_eProcMatChromed 157
#define AI_C_eProcMatScrolling 158
#define AI_C_eProcMatLockAnimTexture 159
#define AI_C_eProcMatUnlockAnimTexture 160
#define AI_C_eProcMatAnimTextureNumber 161
#define AI_C_eProcMatRemoveTexture 819
#define AI_C_eProcTransparencyDisplay 11      /* afficher (0) / cacher | EN: show (0) / hide */
#define AI_C_eProcTransparencyLevel 12        /* niveau, puis mise à jour des modules
                                               * EN: level, then update of the modules */
#define AI_C_eProcChannelDisplay 16           /* 16, 17 : afficher / cacher un canal
                                               * EN: 16, 17: show / hide a channel */
#define AI_C_eProcChannelTransparency 18      /* 18, 19 : niveau de transparence d'un canal
                                               * EN: 18, 19: transparency level of a channel */
#define AI_C_eProcSkinMaterialSelect 14
#define AI_C_eProcSkinMaterialIndex 15
#define AI_C_eProcDisplay 130

#define AI_C_xSinusAmplitudeScale 0.1f
#define AI_C_xTransparencyMin 0.0f
#define AI_C_xTransparencyMax 255.0f

/* Fonctions vides de l'original, sans nom dans l'index (build/functions.tsv) : appels reproduits ici
 * EN: Empty functions of the original, without a name in the index (build/functions.tsv): calls reproduced here */
static void GLI_vSetSinusEffectOnRLIBase(MTH_tdxReal xA, MTH_tdxReal xB, MTH_tdxReal xC)
{
    (void)xA; (void)xB; (void)xC;
}

static void GLI_vSetSinusEffectOnRLIAmp(MTH_tdxReal xA, MTH_tdxReal xB, MTH_tdxReal xC)
{
    (void)xA; (void)xB; (void)xC;
}

static void GLI_xGetMaterialSpecularCoef(GLI_tdstMaterial *p_stMat, ubiS32 *p_lExponent, GEO_tdstColor *p_stColor)
{
    (void)p_stMat; (void)p_lExponent; (void)p_stColor;
}

static void GLI_xSetMaterialSpecularCoef(GLI_tdstMaterial *p_stMat, ubiS32 lExponent, GEO_tdstColor *p_stColor)
{
    (void)p_stMat; (void)lExponent; (void)p_stColor;
}

/* Fonctions de GLI sans nom dans l'index (0x12a820 et 0x12a8a0) : une écriture d'octet chacune
 * EN: GLI functions without a name in the index (0x12a820 and 0x12a8a0): one byte write each */
static void GLI_fn_SinusEffect_vSetFlag(ubiS8 cFlag)
{
    GLI_g_ucSinusEffectFlag = (ubiU8)cFlag;
}

static void GLI_fn_SinusEffect_vSetState(ubiS8 cState)
{
    GLI_g_ucSinusEffectState = (ubiU8)cState;
}

/* Nouveau masque : pose, efface ou inverse le bit ulBit (mode « inverser » : poser s'il est à zéro)
 * EN: New mask: sets, clears or toggles bit ulBit (toggle mode: set if it is zero) */
static ubiU32 fn_ulApplyFlagMode(ubiU32 ulMask, ubiU32 ulBit, ubiS32 lMode)
{
    if (lMode == AI_C_lFlagToggle)
        lMode = (ulMask & ulBit) == 0;
    if (lMode == AI_C_lFlagSet)
        return ulMask | ulBit;
    if (lMode == AI_C_lFlagClear)
        return ulMask & ~ulBit;
    return ulMask;
}

/* 0x52100 — bit du masque de dessin d'un acteur (arguments : acteur, bit, mode)
 * EN: bit of an actor's drawing mask (arguments: actor, bit, mode) */
tdstNodeInterpret *fn_p_st_ACT_SetDrawFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hActor;
    ubiS32 lBit;
    tdst3dData *p_st3dData;
    ubiU32 ulMask;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hActor = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.hSuperObject)->h_StandardGame);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lBit = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (hActor == NULL || lBit < 0 || lBit > AI_C_lMaxFlagBit)
        return p_stNode;
    p_st3dData = M_hEngineObject(hActor)->h_3dData;
    ulMask = fn_ulApplyFlagMode(p_st3dData->lDrawMask, 1u << lBit, stParam.uParam.lValue);
    hActor->lDrawModeMask = ulMask;
    p_st3dData->lDrawMask = ulMask;
    return p_stNode;
}

/* 0x52250 — bit des drapeaux d'affichage du moteur (arguments : bit, mode)
 * EN: bit of the engine's display flags (arguments: bit, mode) */
tdstNodeInterpret *fn_p_st_SPO_SetEngineDisplayModeFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    ubiS32 lBit, lMode;
    ubiU32 ulBit;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lBit = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    if (lBit < 0 || lBit > AI_C_lMaxFlagBit)
        return p_stNode;
    ulBit = 1u << lBit;
    if (lMode == AI_C_lFlagToggle)
        lMode = (p_stEngine->ulDisplayFlags & ulBit) == 0;
    if (lMode == AI_C_lFlagSet)
        p_stEngine->ulDisplayFlags |= ulBit;
    else if (lMode == AI_C_lFlagClear)
        p_stEngine->ulDisplayFlags &= ~ulBit;
    return p_stNode;
}

/* 0x52380 — bit du masque de dessin d'un super-objet (arguments : super-objet, bit, mode)
 * EN: bit of a superobject's drawing mask (arguments: superobject, bit, mode) */
tdstNodeInterpret *fn_p_st_SPO_SetDrawFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    HIE_tdstSuperObject *hTarget;
    ubiS32 lBit;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hTarget = stParam.uParam.hSuperObject;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lBit = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (hTarget == NULL || lBit < 0 || lBit > AI_C_lMaxFlagBit)
        return p_stNode;
    hTarget->lDrawModeMask = fn_ulApplyFlagMode(hTarget->lDrawModeMask, 1u << lBit, stParam.uParam.lValue);
    return p_stNode;
}

/* 0x524b0 — état de l'effet sinusoïdal (valeur < 64), ou bits de ses drapeaux (64 à 67)
 * EN: state of the sine effect (value < 64), or bits of its flags (64 to 67) */
tdstNodeInterpret *fn_p_st_SinusEffect_SetState(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS8 cValue, cFlag;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    cValue = (ubiS8)stParam.uParam.lValue;
    if (cValue < AI_C_eProcSinusSetStateFirst) {
        GLI_fn_SinusEffect_vSetState(cValue);
        return p_stNode;
    }
    cFlag = (ubiS8)GLI_fn_SinusEffect_vGetFlag();
    switch (cValue) {
    case 64: cFlag = (ubiS8)(cFlag & ~1); break;
    case 65: cFlag = (ubiS8)(cFlag | 1); break;
    case 66: cFlag = (ubiS8)(cFlag & ~2); break;
    case 67: cFlag = (ubiS8)(cFlag | 2); break;
    }
    GLI_fn_SinusEffect_vSetFlag(cFlag);
    return p_stNode;
}

/* 0x525d0 — paramètres de l'effet sinusoïdal sur l'éclairage (RLI) : base (65) ou amplitude (64) ; les
 * fonctions appelées sont vides dans cette version
 * EN: parameters of the sine effect on the lighting (RLI): base (65) or amplitude (64); the functions called
 * are empty in this version */
tdstNodeInterpret *fn_p_st_SinusEffect_SetRLIParams(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    MTH_tdxReal xA, xB;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xA = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xB = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == AI_C_eProcSinusRLIBase)
        GLI_vSetSinusEffectOnRLIBase(xA, xB, stParam.uParam.xValue);
    else if (eProcId == AI_C_eProcSinusRLIAmp)
        GLI_vSetSinusEffectOnRLIAmp(xA, xB, stParam.uParam.xValue);
    return p_stNode;
}

/* 0x526f0 — amplitude de l'effet sinusoïdal : vecteur en dixièmes
 * EN: amplitude of the sine effect: vector in tenths */
tdstNodeInterpret *fn_p_st_SinusEffect_SetAmplitude(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    MTH3D_tdstVector stAmplitude;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    stAmplitude.xX = stParam.uParam.stVector.xX * AI_C_xSinusAmplitudeScale;
    stAmplitude.xY = stParam.uParam.stVector.xY * AI_C_xSinusAmplitudeScale;
    stAmplitude.xZ = stParam.uParam.stVector.xZ * AI_C_xSinusAmplitudeScale;
    GLI_fn_SinusEffect_vSetAmplitude(&stAmplitude);
    return p_stNode;
}

/* 0x527d0 — prémultiplicateurs de l'effet sinusoïdal (trois réels)
 * EN: premultipliers of the sine effect (three floats) */
tdstNodeInterpret *fn_p_st_SinusEffect_SetPreMultiplier(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    MTH_tdxReal xA, xB;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xA = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xB = stParam.uParam.xValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    GLI_fn_vSetSinusPreMultiplier(xA, xB, stParam.uParam.xValue);
    return p_stNode;
}

/* 0x528c0 — fréquences de l'effet sinusoïdal (entiers 16 bits) pour le maillage et / ou l'éclairage
 * EN: frequencies of the sine effect (16-bit integers) for the mesh and / or the lighting */
tdstNodeInterpret *fn_p_st_SinusEffect_SetFreq(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    ubiS32 lA, lB, lC;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lA = (ubiS16)stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lB = (ubiS16)stParam.uParam.lValue;
    lC = 0;
    if (eProcId != AI_C_eProcSinusFreqBoth) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        lC = (ubiS16)stParam.uParam.lValue;
    }
    if (eProcId == AI_C_eProcSinusFreqBoth || eProcId == AI_C_eProcSinusFreqBoth2) {
        GLI_fn_SinusEffect_vSetFreqMesh(lA, lB, lC);
        GLI_fn_SinusEffect_vSetFreqRLI(lA, lB, lC);
    } else if (eProcId == AI_C_eProcSinusFreqMesh) {
        GLI_fn_SinusEffect_vSetFreqMesh(lA, lB, lC);
    } else if (eProcId == AI_C_eProcSinusFreqRLI) {
        GLI_fn_SinusEffect_vSetFreqRLI(lA, lB, lC);
    }
    return p_stNode;
}

/* 0x52a20 — affiche une vignette (nom : texte ou chaîne) ou l'enlève
 * EN: displays a vignette (name: text or string) or removes it */
tdstNodeInterpret *fn_p_stMenuAndVignetteProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};

    switch (p_stNode[-1].lParam) {
    case AI_C_eProcDisplayVignette:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vAskToDisplayVignette(fn_szGetStringFromTextOrStringParam(&stParam));
        break;
    case AI_C_eProcHideVignette:
        fn_vAskToDisplayVignette(NULL);
        break;
    }
    return p_stNode;
}

/* 0x52b00 — réglages d'un matériau visuel (premier argument) ; matériau nul : arguments sautés
 * EN: settings of a visual material (first argument); null material: arguments skipped */
tdstNodeInterpret *fn_p_stVisualMaterialProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    ubiS32 lSpecularExponent = 0;
    GEO_tdstColor stColor = {0, 0, 0, 0};
    GLI_tdstMaterial *hMaterial;
    tdstNodeInterpret *p_stNext;
    MTH_tdxReal xU;

    p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hMaterial = (GLI_tdstMaterial *)stParam.uParam.pValue;
    if (hMaterial == NULL)
        return fn_p_stSwapNextParameter2(p_stNode);
    p_stNode = p_stNext;
    switch (eProcId) {
    case AI_C_eProcMatColor:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vConvertParamToColor(&stParam, &stColor);
        GLI_xSetMaterialColor(hMaterial, &stColor);
        break;
    case AI_C_eProcMatSpecularExponent:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GLI_xGetMaterialSpecularCoef(hMaterial, &lSpecularExponent, &stColor);
        lSpecularExponent = AI_fn_lGetIntegerParam(&stParam);
        GLI_xSetMaterialSpecularCoef(hMaterial, lSpecularExponent, &stColor);
        break;
    case AI_C_eProcMatSpecularColor:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GLI_xGetMaterialSpecularCoef(hMaterial, &lSpecularExponent, &stColor);
        fn_vConvertParamToColor(&stParam, &stColor);
        GLI_xSetMaterialSpecularCoef(hMaterial, lSpecularExponent, &stColor);
        break;
    case AI_C_eProcMatDiffuse:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vConvertParamToColor(&stParam, &stColor);
        GLI_xSetMaterialDiffuseCoef(hMaterial, &stColor);
        break;
    case AI_C_eProcMatAmbient:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vConvertParamToColor(&stParam, &stColor);
        GLI_xSetMaterialAmbientCoef(hMaterial, &stColor);
        break;
    case AI_C_eProcMatChromed:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GLI_vSetMaterialAsChromed(hMaterial, stParam.uParam.lValue);
        break;
    case AI_C_eProcMatScrolling:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        xU = AI_fn_xGetRealParam(&stParam);
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GLI_xSetMaterialTextureScrollingCoef(hMaterial, 0, 1, xU, AI_fn_xGetRealParam(&stParam));
        break;
    case AI_C_eProcMatLockAnimTexture:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GLI_vLockAnimatedTexture(hMaterial);
        break;
    case AI_C_eProcMatUnlockAnimTexture:
        GLI_vUnLockAnimatedTexture(hMaterial);
        break;
    case AI_C_eProcMatAnimTextureNumber:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        GLI_vSetCurrentAnimatedTextureNumber(hMaterial, AI_fn_lGetIntegerParam(&stParam));
        break;
    case AI_C_eProcMatRemoveTexture:
        fn_RemoveTextureFromMaterial(hMaterial);
        break;
    }
    return p_stNode;
}

/* 0x52ed0 — transparence et affichage d'un personnage (11, 12) ou d'un de ses canaux (16 à 19)
 * EN: transparency and display of a character (11, 12) or one of its channels (16 to 19) */
tdstNodeInterpret *fn_p_stTransparenceProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    HIE_tdstSuperObject *hChannelSO = NULL;
    ubiU8 bChannel = 0;
    tdstAChannel *a_stChannels;
    ubiU32 ulChannel, ulMask;
    MTH_tdxReal xLevel;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    switch (eProcId) {
    case AI_C_eProcChannelTransparency:
    case AI_C_eProcChannelTransparency + 1:
        /* le personnage visé devient le super-objet du canal
         * EN: the targeted character becomes the channel's superobject */
        ulChannel = (ubiU16)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        a_stChannels = M_hEngineObject(hPerso)->h_3dData->hArrayOfChannels;
        if (a_stChannels == NULL)
            return p_stNode;
        hPerso = a_stChannels[ulChannel].hSuperObject;
        if (hPerso == NULL)
            return p_stNode;
        hPerso->ulFlags |= AI_C_ulSOFlagChannelTransparency;
        /* fall through */
    case AI_C_eProcTransparencyLevel:
        xLevel = AI_fn_xGetRealParam(&stParam);
        if (xLevel < AI_C_xTransparencyMin)
            xLevel = AI_C_xTransparencyMin;
        else if (xLevel > AI_C_xTransparencyMax)
            xLevel = AI_C_xTransparencyMax;
        hPerso->fTransparenceLevel = xLevel;
        if (eProcId == AI_C_eProcTransparencyLevel)
            PLA_fn_vUpdateTransparencyForModules(hPerso);
        break;
    case AI_C_eProcChannelDisplay:
    case AI_C_eProcChannelDisplay + 1:
        ulChannel = (ubiU16)stParam.uParam.lValue;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        a_stChannels = M_hEngineObject(hPerso)->h_3dData->hArrayOfChannels;
        if (a_stChannels == NULL)
            return p_stNode;
        hChannelSO = a_stChannels[ulChannel].hSuperObject;
        if (hChannelSO == NULL)
            return p_stNode;
        bChannel = 1;
        /* fall through */
    case AI_C_eProcTransparencyDisplay:
        /* masque calculé depuis celui du personnage, rangé dans le super-objet du canal le cas échéant
         * EN: mask computed from the character's, stored in the channel's superobject where applicable */
        ulMask = hPerso->lDrawModeMask;
        if (stParam.uParam.lValue != 0) {
            ulMask &= ~AI_C_ulDrawMaskHidden;
        } else {
            ulMask |= AI_C_ulDrawMaskHidden;
            if (bChannel)
                hChannelSO->ulFlags &= ~AI_C_ulSOFlagChannelTransparency;
        }
        if (bChannel) {
            hChannelSO->lDrawModeMask = ulMask;
        } else {
            M_hEngineObject(hPerso)->h_3dData->lDrawMask = ulMask;
            hPerso->lDrawModeMask = ulMask;
        }
        break;
    }
    return p_stNode;
}

/* 0x53380 — associe l'indice wIndex au matériau de peau (ajouté s'il manque et qu'il reste de la place)
 * EN: associates index wIndex with the skin material (added if missing and there is room left) */
void fn_vUpdateCharacterSkinList(tdst3dData *p_st3dData, GLI_tdstMaterial *hMaterial, ubiS16 wIndex)
{
    ubiU32 i;

    for (i = 0; i < p_st3dData->ulNbSkinMaterials; i++) {
        if (p_st3dData->a_hSkinMaterial[i] == hMaterial) {
            p_st3dData->a_wSkinIndex[i] = wIndex;
            return;
        }
    }
    if (i == C_lMaxSkinMaterials)
        return;
    p_st3dData->a_hSkinMaterial[i] = hMaterial;
    p_st3dData->a_wSkinIndex[i] = wIndex;
    p_st3dData->ulNbSkinMaterials++;
}

/* 0x53160 — matériau de peau : choix du matériau (14, indice remis à 0) puis de son indice (15)
 * EN: skin material: choice of the material (14, index reset to 0) then of its index (15) */
tdstNodeInterpret *fn_p_stSkinMaterialProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);

    switch (eProcId) {
    case AI_C_eProcSkinMaterialSelect:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        AI_g_hCurrentSkinMaterial = (GLI_tdstMaterial *)stParam.uParam.pValue;
        if (AI_g_hCurrentSkinMaterial == NULL)
            break;
        fn_vUpdateCharacterSkinList(M_hEngineObject(hPerso)->h_3dData, AI_g_hCurrentSkinMaterial, 0);
        break;
    case AI_C_eProcSkinMaterialIndex:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        fn_vUpdateCharacterSkinList(M_hEngineObject(hPerso)->h_3dData, AI_g_hCurrentSkinMaterial,
                                    (ubiS16)stParam.uParam.lValue);
        break;
    }
    return p_stNode;
}

/* 0x53450 — cache le personnage (130) | EN: hides the character (130) */
tdstNodeInterpret *fn_p_stDisplayProcedure(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = AI_fn_hGetProcedurePerso(hSO, eProcId);
    ubiU32 ulMask;

    if (eProcId == AI_C_eProcDisplay) {
        ulMask = hPerso->lDrawModeMask | AI_C_ulDrawMaskHidden;
        M_hEngineObject(hPerso)->h_3dData->lDrawMask = ulMask;
        hPerso->lDrawModeMask = ulMask;
    }
    return p_stNode;
}
