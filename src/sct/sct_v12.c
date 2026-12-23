/*
 * sct_v12.c — module SCT, vague 12 (lot menus_barres) : envoi au viewport du secteur où se trouve la caméra et de
 * ses voisins graphiques ; résultats des tests de visibilité gardés dans un tampon CMemBuffer du portage (objet
 * statique construit au premier appel).
 * Globales : src/sct/globals.tsv.
 *
 * EN: sct_v12.c — SCT module, wave 12 (batch menus_barres): sending to the viewport the sector where the camera
 * is and its graphic neighbors; results of the visibility tests kept in a CMemBuffer buffer of the port
 * (static object built on the first call).
 * Globals: src/sct/globals.tsv.
 */
#include "sct.h"
#include "../platform/r3_port.h"
#include "../gli/gli.h"
#include "../gam/gam_engine_struct.h"

extern ubiU8 SCT_g_bOnlySpecialCharacters;
extern ubiU8 SCT_g_bVisibilityBufferBuilt;
extern R3_CMemBuffer SCT_g_stVisibilityBuffer;
extern ubiU8 SCT_g_a12_ucVisibilityBufferRecord[12];

void GLI_vSetModifierIntensity(ubiU32 ulMul, ubiU32 ulAdd);
ACP_tdxBool HIE_fn_bInitCameraMatrixStack(GLD_tdstViewportAttributes *p_stVpt);
ubiS32 SCT_fn_lSendSectorToViewportStatic(MTH3D_tdstVector *p_stCameraPos, GLD_tdstViewportAttributes *p_stVpt,
                                          HIE_tdstSuperObject *hSector, ubiS32 lDrawMask);
void SCT_fn_vSendSectorToViewportDynamic(MTH3D_tdstVector *p_stCameraPos, GLD_tdstViewportAttributes *p_stVpt,
                                         HIE_tdstSuperObject *hSector, ubiS32 lDrawMask, ubiS32 lParam);

#define SCT_C_ucInteractionNoDisplay 2     /* ucInteractionType : voisin non envoyé (sauf caméra de mode 1)
                                            * EN: ucInteractionType: neighbor not sent (except camera of mode 1) */
#define SCT_C_ucCameraModeAll 1            /* ucCameraMode : tous les voisins envoyés (supposé)
                                            * EN: ucCameraMode: all neighbors sent (assumed) */

/* Lumières dynamiques d'un secteur ajoutées au viewport (celles qui éclairent les objets) ; la liste s'arrête aussi
 * sur un nœud qui pointe sur lui-même
 * EN: Dynamic lights of a sector added to the viewport (those that light the objects); the list also stops on a
 * node that points to itself */
static void SCT_fn_vAddSectorLightsToViewport(GLD_tdstViewportAttributes *p_stVpt, SECT_tdstSector *p_stSector)
{
    SECT_tdstListOfDNMLights *p_stNode = p_stSector->stListOfDNMLights.hFirstElement;
    SECT_tdstListOfDNMLights *p_stPrevious = NULL;
    ubiU8 ucLighted;

    while (p_stNode != NULL && p_stNode != p_stPrevious) {
        ucLighted = GLI_ucGetObjectLighted(p_stNode->hDNMLights);
        if (ucLighted & SCT_C_ucLightLightsObjects)
            GLI_vAddLightToViewport(p_stVpt, p_stNode->hDNMLights);
        /* (ucLighted & SCT_C_ucLightIsCartoon) : GLI_vAddCartoonLight(lumière), fonction vide (0x1f84e0)
         * EN: (ucLighted & SCT_C_ucLightIsCartoon): GLI_vAddCartoonLight(light), empty function (0x1f84e0) */
        p_stPrevious = p_stNode;
        p_stNode = p_stNode->hNextBrother;
    }
}

/* 0x165d00 — secteur hSector vu de p_stCameraPos : intensité des modificateurs, lumières du secteur (et de ses
 * voisins graphiques hors transition, avec les lumières AGO), partie statique du secteur puis des voisins (sauf
 * menus : seulement les personnages marqués), partie dynamique de chacun avec son résultat de visibilité
 * EN: sector hSector seen from p_stCameraPos: intensity of the modifiers, lights of the sector (and of its
 * graphic neighbors outside transition, with the AGO lights), static part of the sector then of the
 * neighbors (except menus: only the marked characters), dynamic part of each with its visibility result */
void SCT_fn_vSendSectorWhereIAmToViewport(MTH3D_tdstVector *p_stCameraPos, GLD_tdstViewportAttributes *p_stVpt,
                                          HIE_tdstSuperObject *hSector, ubiS32 lDrawMask)
{
    SECT_tdstSector *p_stSector = SECT_M_Sector(hSector);
    SECT_tdstSector *p_stLightSector;
    SCT_tdstGraphicInteractionNode *p_stNode;
    ubiS32 *d_lVisibility;
    ubiS32 *p_lVisibility;

    GLI_vSetModifierIntensity((ubiU32)p_stSector->lModifierMulIntensity, (ubiU32)p_stSector->lModifierAddIntensity);
    if (SCT_g_bVisibilityBufferBuilt == 0) {
        R3_CMemBuffer_Construct(&SCT_g_stVisibilityBuffer, 0, 0);
        R3_RegisterGlobalObject(&SCT_g_stVisibilityBuffer, R3_g_p_fnCMemBufferDestructor,
                                SCT_g_a12_ucVisibilityBufferRecord);
        SCT_g_bVisibilityBufferBuilt = 1;
    }
    /* un résultat pour le secteur, un par voisin graphique | EN: one result for the sector, one per graphic neighbor */
    if (!R3_CMemBuffer_GrowBufferToSize(&SCT_g_stVisibilityBuffer,
                                        (ubiU32)(p_stSector->lNbGraphicInteraction + 1) * sizeof(ubiS32), 0))
        return;
    d_lVisibility = (ubiS32 *)R3_CMemBuffer_GetBufferData(&SCT_g_stVisibilityBuffer, 0);

    p_stLightSector = SECT_M_Sector(hSector);
    SCT_fn_vAddSectorLightsToViewport(p_stVpt, p_stLightSector);
    if (!fn_bIsTransitionInProgress()) {
        for (p_stNode = p_stLightSector->hFirstGraphicInteraction; p_stNode != NULL; p_stNode = p_stNode->pNext)
            SCT_fn_vAddSectorLightsToViewport(p_stVpt, SECT_M_Sector(p_stNode->hSector));
        GLI_vSendAGOLightsToViewport(p_stVpt);
    }
    HIE_fn_bInitCameraMatrixStack(p_stVpt);

    R3_PROF_BEGIN(STATIQUE);
    if (SCT_g_bOnlySpecialCharacters == 0)
        d_lVisibility[0] = SCT_fn_lSendSectorToViewportStatic(p_stCameraPos, p_stVpt, hSector, lDrawMask);
    if (SCT_g_bOnlySpecialCharacters == 0 && !fn_bIsTransitionInProgress()) {
        p_lVisibility = d_lVisibility;
        for (p_stNode = p_stSector->hFirstGraphicInteraction; p_stNode != NULL; p_stNode = p_stNode->pNext) {
            if (GAM_g_stEngineStructure.ucCameraMode == SCT_C_ucCameraModeAll
                || p_stNode->ucInteractionType != SCT_C_ucInteractionNoDisplay)
                p_lVisibility[1] = SCT_fn_lSendSectorToViewportStatic(p_stCameraPos, p_stVpt, p_stNode->hSector,
                                                                      lDrawMask);
            p_lVisibility++;
        }
    }
    R3_PROF_END(STATIQUE);

    R3_PROF_BEGIN(DYNAMIQUE);
    SCT_fn_vSendSectorToViewportDynamic(p_stCameraPos, p_stVpt, hSector, lDrawMask, d_lVisibility[0]);
    if (!fn_bIsTransitionInProgress()) {
        p_lVisibility = d_lVisibility;
        for (p_stNode = p_stSector->hFirstGraphicInteraction; p_stNode != NULL; p_stNode = p_stNode->pNext) {
            if (SCT_g_bOnlySpecialCharacters != 0 || GAM_g_stEngineStructure.ucCameraMode == SCT_C_ucCameraModeAll
                || p_stNode->ucInteractionType != SCT_C_ucInteractionNoDisplay)
                SCT_fn_vSendSectorToViewportDynamic(p_stCameraPos, p_stVpt, p_stNode->hSector, lDrawMask,
                                                    p_lVisibility[1]);
            p_lVisibility++;
        }
    }
    R3_PROF_END(DYNAMIQUE);
    GLI_vClearListOfLightInViewport(p_stVpt);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 SCT_g_a12_ucVisibilityBufferRecord[12];   /* données+0x1f8998 */
ubiU8 SCT_g_bVisibilityBufferBuilt;   /* données+0x44e8 */
R3_CMemBuffer SCT_g_stVisibilityBuffer;   /* données+0x1f898c */
#endif /* R3_NATIVE */
