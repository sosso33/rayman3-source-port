/*
 * col_ray_v7.c — lancer de rayon de l'IA (fn_vComputeCollideResult, code+0x4b500) : premier objet touché par le
 * segment (AI_g_stCollideRayOrigin, AI_g_stCollideRayDirection) dans le décor et/ou parmi les personnages.
 * EN: col_ray_v7.c — AI ray cast (fn_vComputeCollideResult, code+0x4b500): first object hit by the segment
 * (AI_g_stCollideRayOrigin, AI_g_stCollideRayDirection) in the scenery and/or among the characters.
 */
#include "col.h"
#include "../platform/r3_port.h"
#include "../gmt/gmt.h"
#include "../hie/hie.h"
#include "../sect/sect.h"
#include "../gam/gam_object.h"

/* Paramètres et résultats du lancer (globales de l'IA, voir src/ai_fn2/collisions.c). Les deux « résultats » sont
 * des poignées : matériau de collision touché (A) et personnage touché (B).
 * EN: Parameters and results of the cast (AI globals, see src/ai_fn2/collisions.c). The two "results" are
 * handles: hit collision material (A) and hit character (B). */
extern MTH3D_tdstVector AI_g_stCollideRayOrigin;
extern MTH3D_tdstVector AI_g_stCollideRayDirection;
extern MTH3D_tdstVector AI_g_stCollideRayNormal;   /* reçoit en fait le point touché
                                                    * EN: actually receives the hit point */
extern MTH3D_tdstVector CSH_g_stObstacleNormal;    /* reçoit la normale au point touché
                                                    * EN: receives the normal at the hit point */
extern GMT_tdstCollideMaterial *AI_g_ulCollideRayResultA;
extern HIE_tdstSuperObject *AI_g_ulCollideRayResultB;
extern ubiU32 AI_g_ulCollideRayFlags;              /* 0 : décor seul ; 1 : personnages seuls ; autre : les deux
                                                    * EN: 0: scenery only; 1: characters only; other: both */
extern ubiU32 AI_g_lMiscNo95;                      /* drapeaux de super-objets ignorés par le décor (supposé)
                                                    * EN: superobject flags ignored by the scenery (assumed) */
extern ubiU32 HIE_g_ulPickIgnoredFlags;
extern HIE_tdstSuperObject *GAM_g_hSectorWorld;

HIE_tdstSuperObject *SECT_fn_hResearchInWhatSectorIAm(HIE_tdstSuperObject *hFatherSector, MTH3D_tdstVector *p_stPoint);
ACP_tdxBool HIE_bIntersectSegmentWithFirstSuperObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                      HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stPoint,
                                                      MTH3D_tdstVector *p_stNormal, HIE_tdstSuperObject **p_hSO,
                                                      GMT_tdstCollideMaterial **p_hMaterial);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);

#define COL_C_ulRayFlagsSceneryOnly 0
#define COL_C_ulRayFlagsCharactersOnly 1
#define COL_C_ucInteractionTypeStop 2             /* nœud d'interaction graphique qui arrête le parcours
                                                   * EN: graphic interaction node that stops the traversal */
#define COL_C_ulCustomBitRayTarget 0x10           /* personnage visé par les rayons de l'IA (supposé)
                                                   * EN: character targeted by the AI rays (assumed) */
#define COL_C_ucMiscFlagRayTarget 0x04            /* ucMiscFlags : idem (supposé) | EN: ucMiscFlags: same (assumed) */
#define COL_C_xZero 0.0f

/* Liste de secteurs (ancre LST2 : premier, dernier, nombre) des interactions d'activité d'un secteur
 * EN: Sector list (LST2 anchor: first, last, count) of the activity interactions of a sector */
typedef struct COL_tdstSectorListNode {
    HIE_tdstSuperObject *hSector;                 /* +0x00 */
    struct COL_tdstSectorListNode *pNext;         /* +0x04 */
} COL_tdstSectorListNode;
typedef struct COL_tdstSectorListAnchor {
    COL_tdstSectorListNode *hFirstElement;        /* +0x00 */
    COL_tdstSectorListNode *hLastElement;         /* +0x04 */
    ubiS32 lNumberOfElements;                     /* +0x08 */
} COL_tdstSectorListAnchor;

/* Lance le rayon sur un objet ; résultats dans les globales | EN: Casts the ray on an object; results in the globals */
static ACP_tdxBool COL_fn_bRayHits(HIE_tdstSuperObject *hTarget, HIE_tdstSuperObject **p_hHit,
                                   GMT_tdstCollideMaterial **p_hMaterial)
{
    return HIE_bIntersectSegmentWithFirstSuperObject(&AI_g_stCollideRayOrigin, &AI_g_stCollideRayDirection, hTarget,
                                                     &AI_g_stCollideRayNormal, &CSH_g_stObstacleNormal, p_hHit,
                                                     p_hMaterial);
}

/* Personnages d'une liste de secteur (sauf hSO) visés par les rayons : l'acteur touché (premier acteur en
 * remontant depuis l'objet touché ; *p_hHit garde la dernière étape de la remontée) devient AI_g_ulCollideRayResultB
 * EN: Characters of a sector list (except hSO) targeted by the rays: the hit actor (first actor going up from
 * the hit object; *p_hHit keeps the last step of the climb) becomes AI_g_ulCollideRayResultB */
static void COL_fn_vRayOnCharacters(SECT_tdstListOfSOCharacters *p_stNode, HIE_tdstSuperObject *hSO,
                                    HIE_tdstSuperObject **p_hHit, GMT_tdstCollideMaterial **p_hMaterial)
{
    HIE_tdstSuperObject *hChar, *hActor;

    for (; p_stNode != NULL; p_stNode = p_stNode->hNextBrother) {
        hChar = p_stNode->hPointerOfCharacter;
        if (hChar == hSO)
            continue;
        if (!(fn_ulStandardGameGetCustomBitsSO(hChar) & COL_C_ulCustomBitRayTarget))
            continue;
        if (!(M_hStdGame(hChar)->ucMiscFlags & COL_C_ucMiscFlagRayTarget))
            continue;
        if (!COL_fn_bRayHits(hChar, p_hHit, p_hMaterial))
            continue;
        while ((hActor = *p_hHit) != NULL && hActor->ulTypeOfLinkedObject != HIE_C_ulActor)
            *p_hHit = hActor->hFather;
        if (hActor != NULL)
            AI_g_ulCollideRayResultB = hActor;
    }
}

/* 0x4b500 : lancer de rayon de l'IA depuis le secteur de l'origine. Selon AI_g_ulCollideRayFlags : décor (secteur
 * de l'origine ou monde entier, puis secteurs en interaction graphique non virtuels, jusqu'au premier nœud de
 * type 2), et/ou personnages visés du secteur et des secteurs en interaction d'activité dont la boîte est
 * traversée (hSO exclu). Point touché, normale, matériau (A) et personnage (B) dans les globales.
 * EN: AI ray cast from the sector of the origin. According to AI_g_ulCollideRayFlags: scenery (sector of the
 * origin or whole world, then non-virtual sectors in graphic interaction, up to the first type 2 node),
 * and/or targeted characters of the sector and of the sectors in activity interaction whose box is
 * crossed (hSO excluded). Hit point, normal, material (A) and character (B) in the globals. */
void fn_vComputeCollideResult(HIE_tdstSuperObject *hSO)
{
    GMT_tdstCollideMaterial *hMaterial = NULL;
    HIE_tdstSuperObject *hHit = NULL;
    HIE_tdstSuperObject *hSector, *hOther;
    SECT_tdstSector *p_stSector, *p_stOther;
    SCT_tdstGraphicInteractionNode *p_stGraphic;
    COL_tdstSectorListAnchor *p_stActivity;
    COL_tdstSectorListNode *p_stNode;
    MTH3D_tdstVector stMin, stMax;
    ubiS32 lNb;

    AI_g_stCollideRayNormal.xX = COL_C_xZero;
    AI_g_stCollideRayNormal.xY = COL_C_xZero;
    AI_g_stCollideRayNormal.xZ = COL_C_xZero;
    CSH_g_stObstacleNormal.xX = COL_C_xZero;
    CSH_g_stObstacleNormal.xY = COL_C_xZero;
    CSH_g_stObstacleNormal.xZ = COL_C_xZero;
    AI_g_ulCollideRayResultB = NULL;
    AI_g_ulCollideRayResultA = NULL;
    hSector = SECT_fn_hResearchInWhatSectorIAm(GAM_g_hSectorWorld, &AI_g_stCollideRayOrigin);

    if (AI_g_ulCollideRayFlags != COL_C_ulRayFlagsCharactersOnly) {
        HIE_g_ulPickIgnoredFlags = AI_g_lMiscNo95;
        if (hSector == NULL) {
            COL_fn_bRayHits(GAM_g_hSectorWorld, &AI_g_ulCollideRayResultB, &hMaterial);
        } else {
            COL_fn_bRayHits(hSector, &AI_g_ulCollideRayResultB, &hMaterial);
            p_stSector = SECT_M_Sector(hSector);
            lNb = p_stSector->lNbGraphicInteraction;
            for (p_stGraphic = p_stSector->hFirstGraphicInteraction; lNb > 0; lNb--) {
                if (p_stGraphic->ucInteractionType == COL_C_ucInteractionTypeStop)
                    break;
                hOther = p_stGraphic->hSector;
                if (!SECT_fn_bIsThisSectorVirtual(hOther))
                    COL_fn_bRayHits(hOther, &AI_g_ulCollideRayResultB, &hMaterial);
                p_stGraphic = p_stGraphic->pNext;
            }
        }
        if (AI_g_ulCollideRayFlags == COL_C_ulRayFlagsSceneryOnly) {
            AI_g_ulCollideRayResultA = hMaterial;
            return;
        }
    }

    HIE_g_ulPickIgnoredFlags = 0;
    /* hSector n'est pas testé ici : NULL fait une faute, comme dans l'original
     * EN: hSector is not tested here: NULL faults, as in the original */
    COL_fn_vRayOnCharacters(SECT_M_Sector(hSector)->stListOfCharacters.hFirstElement, hSO, &hHit, &hMaterial);
    p_stActivity = (COL_tdstSectorListAnchor *)SECT_M_Sector(hSector)->stListOfSectorsInActivityInteraction;
    lNb = p_stActivity->lNumberOfElements;
    for (p_stNode = p_stActivity->hFirstElement; lNb > 0; lNb--) {
        hOther = p_stNode->hSector;
        p_stOther = SECT_M_Sector(hOther);
        SECT_fn_vGetMinPointInBorder(p_stOther, &stMin);
        SECT_fn_vGetMaxPointInBorder(p_stOther, &stMax);
        if (INT_fn_bDetectIntersectSegmentWithBox(&AI_g_stCollideRayOrigin, &AI_g_stCollideRayDirection, &stMin,
                                                  &stMax, NULL))
            COL_fn_vRayOnCharacters(SECT_M_Sector(hOther)->stListOfCharacters.hFirstElement, hSO, &hHit, &hMaterial);
        p_stNode = p_stNode->pNext;
    }
    AI_g_ulCollideRayResultA = hMaterial;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU32 AI_g_lMiscNo95 = 0x40u;   /* données+0xcaac */
#endif /* R3_NATIVE */
