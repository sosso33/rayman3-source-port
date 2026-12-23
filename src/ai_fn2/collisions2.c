/*
 * collisions2.c — fonctions de l'IA sur le compte rendu de collision de la mécanique d'un perso : points de
 * contact, taux, matériaux de collision touchés (identifiants, direction, coefficient, type pour l'IA).
 * EN: collisions2.c — AI functions on the collision report of a character's mechanics: contact points, rates,
 * touched collision materials (identifiers, direction, coefficient, type for the AI).
 */
#include "ai_fn2.h"
#include "../gmt/gmt.h"

#define AI_C_eFuncObstacleContact 275         /* point de contact de l'obstacle | EN: contact point of the obstacle */
#define AI_C_eFuncContactOfType 276           /* point de contact d'un type d'obstacle (argument 1)
                                               * EN: contact point of an obstacle type (argument 1) */
#define AI_C_eFuncGroundContactIfBit2 277     /* point de contact du sol si son matériau a l'identifiant 2
                                               * EN: contact point of the ground if its material has identifier 2 */
#define AI_C_eFuncObstacleRate 278
#define AI_C_eFuncRateOfType 279
#define AI_C_eFuncTouchedMaterials 280        /* identifiants réunis des matériaux des surfaces touchées
                                               * EN: combined identifiers of the materials of the touched surfaces */
#define AI_C_eFuncMaterialOfType 281
#define AI_C_eFuncObstacleMaterialDirection 282
#define AI_C_eFuncObstacleMaterialCoeff 283
#define AI_C_eFuncObstacleMaterialAiType 284
#define AI_C_lNoObstacleType 0xFFFF           /* type pendant une transition : aucun
                                               * EN: type during a transition: none */
#define AI_C_uwCollideIdentifierBit2 2
#define AI_C_ulSurfaceGround 0x00000001u      /* bits de m_ulCurrSurfaceState (noms supposés)
                                               * EN: bits of m_ulCurrSurfaceState (assumed names) */
#define AI_C_ulSurfaceWall 0x00000004u
#define AI_C_ulSurfaceCeiling 0x00000010u
#define AI_C_ulSurfaceWater 0x00000040u
#define AI_C_ulSurfaceCharacter 0x00010000u
#define AI_C_uwErmBadFunctionId 39            /* erreur de l'IA : identifiant de fonction inattendu (supposé)
                                               * EN: AI error: unexpected function identifier (assumed) */

ubiU8 fn_bIsTransitionInProgress(void);

/* Obstacle du compte rendu par type (0 obstacle, 1 sol, 2 mur, 3 perso, 4 eau, 5 plafond), NULL sinon
 * EN: Obstacle of the report by type (0 obstacle, 1 ground, 2 wall, 3 character, 4 water, 5 ceiling), else NULL */
static DNM_tdstObstacle *AI_fn_p_stObstacleOfType(DNM_tdstReport *p_stReport, ubiS32 lType)
{
    switch (lType) {
    case 0:
        return &p_stReport->m_stObstacle;
    case 1:
        return &p_stReport->m_stGround;
    case 2:
        return &p_stReport->m_stWall;
    case 3:
        return &p_stReport->m_stCharacter;
    case 4:
        return &p_stReport->m_stWater;
    case 5:
        return &p_stReport->m_stCeil;
    default:
        return NULL;
    }
}

/* Matériau de collision valide (ni nul, ni invalide) | EN: Valid collision material (neither null nor invalid) */
static inline ubiS32 AI_fn_bIsCollideMaterial(GMT_tdstCollideMaterial *hCollideMat)
{
    return hCollideMat != NULL && hCollideMat != GMT_C_InvalidCollideMaterial;
}

/* Identifiant du matériau de collision touché par l'obstacle (0 sans matériau valide)
 * EN: Identifier of the collision material touched by the obstacle (0 without a valid material) */
static ubiU32 AI_fn_ulObstacleMaterialId(DNM_tdstObstacle *p_stObstacle)
{
    GMT_tdstGameMaterial *hGameMat;
    GMT_tdstCollideMaterial *hCollideMat;

    if (p_stObstacle == NULL)
        return 0;
    hGameMat = p_stObstacle->hCollidedMaterial;
    if (!GMT_fn_b_ulIsValid(hGameMat))
        return 0;
    hCollideMat = GMT_fn_hGetCollideMaterial(hGameMat);
    if (!AI_fn_bIsCollideMaterial(hCollideMat))
        return 0;
    return GMT_fn_hGetCollideMaterialIdentifier(hCollideMat);
}

static inline void AI_fn_vSetVectorWords(tdstGetSetParam *p_stParam, const MTH3D_tdstVector *p_stV)
{
    R3_CopyWord(&p_stParam->uParam.stVector.xX, &p_stV->xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY, &p_stV->xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ, &p_stV->xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
}

/* Type d'obstacle de l'argument (aucun pendant une transition)
 * EN: Obstacle type of the argument (none during a transition) */
static ubiS32 AI_fn_lObstacleTypeArg(tdstGetSetParam *p_stParam)
{
    ubiS32 lType = p_stParam->uParam.lValue;

    if (fn_bIsTransitionInProgress())
        lType = AI_C_lNoObstacleType;
    return lType;
}

/* 0x42d40 — fonctions 275 à 284 sur le compte rendu de collision du perso de l'ultra-opérateur
 * EN: functions 275 to 284 on the collision report of the ultra-operator's character */
tdstNodeInterpret *fn_p_stGetCollidePoint(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                          tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    HIE_tdstSuperObject *hPerso = NULL;   /* non initialisé dans l'original (voir AI_fn_hGetProcedurePerso)
                                           * EN: uninitialized in the original (see AI_fn_hGetProcedurePerso) */
    DNM_tdstReport *p_stReport;
    DNM_tdstObstacle *p_stObstacle;
    GMT_tdstCollideMaterial *hCollideMat;
    MTH3D_tdstVector stZero;
    ubiU32 ulState, ulIds;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetFunctionUltraOperator(eFuncId), hSO, &hPerso);
    p_stReport = fn_pstGetDNMReport(hPerso);
    switch (eFuncId) {
    case AI_C_eFuncTouchedMaterials:
        if (fn_bIsTransitionInProgress()) {
            p_stParam->uParam.lValue = 0;
            p_stParam->eType = AI_C_eGetSetTypeCollideMask;
            return p_stNode;
        }
        ulIds = 0;
        ulState = p_stReport->m_ulCurrSurfaceState;
        if ((ulState & AI_C_ulSurfaceCharacter) == AI_C_ulSurfaceCharacter)
            ulIds = AI_fn_ulObstacleMaterialId(&p_stReport->m_stCharacter);
        if ((ulState & AI_C_ulSurfaceGround) == AI_C_ulSurfaceGround)
            ulIds |= AI_fn_ulObstacleMaterialId(&p_stReport->m_stGround);
        if ((ulState & AI_C_ulSurfaceWall) == AI_C_ulSurfaceWall)
            ulIds |= AI_fn_ulObstacleMaterialId(&p_stReport->m_stWall);
        if ((ulState & AI_C_ulSurfaceWater) == AI_C_ulSurfaceWater)
            ulIds |= AI_fn_ulObstacleMaterialId(&p_stReport->m_stWater);
        if ((ulState & AI_C_ulSurfaceCeiling) == AI_C_ulSurfaceCeiling)
            ulIds |= AI_fn_ulObstacleMaterialId(&p_stReport->m_stCeil);
        if (ulState != 0)
            ulIds |= AI_fn_ulObstacleMaterialId(&p_stReport->m_stObstacle);
        p_stParam->uParam.lValue = (ubiU16)ulIds;
        p_stParam->eType = AI_C_eGetSetTypeCollideMask;
        return p_stNode;
    case AI_C_eFuncMaterialOfType:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        p_stObstacle = AI_fn_p_stObstacleOfType(p_stReport, AI_fn_lObstacleTypeArg(p_stParam));
        p_stParam->uParam.lValue = p_stObstacle != NULL ? (ubiU16)AI_fn_ulObstacleMaterialId(p_stObstacle) : 0;
        p_stParam->eType = AI_C_eGetSetTypeCollideMask;
        return p_stNode;
    case AI_C_eFuncContactOfType:
        stZero.xX = 0.0f;
        stZero.xY = 0.0f;
        stZero.xZ = 0.0f;
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        p_stObstacle = AI_fn_p_stObstacleOfType(p_stReport, AI_fn_lObstacleTypeArg(p_stParam));
        AI_fn_vSetVectorWords(p_stParam, p_stObstacle != NULL ? &p_stObstacle->m_stContact : &stZero);
        return p_stNode;
    case AI_C_eFuncGroundContactIfBit2:
        p_stParam->eType = AI_C_eGetSetTypeVector;
        if (GMT_fn_xTestCollideIdentifierTypeOfGameMaterial(p_stReport->m_stGround.hCollidedMaterial,
                                                             AI_C_uwCollideIdentifierBit2)) {
            p_stParam->uParam.stVector.xX = p_stReport->m_stGround.m_stContact.xX;
            p_stParam->uParam.stVector.xY = p_stReport->m_stGround.m_stContact.xY;
            p_stParam->uParam.stVector.xZ = p_stReport->m_stGround.m_stContact.xZ;
        } else {
            p_stParam->uParam.stVector.xX = 0.0f;
            p_stParam->uParam.stVector.xY = 0.0f;
            p_stParam->uParam.stVector.xZ = 0.0f;
        }
        return p_stNode;
    case AI_C_eFuncObstacleContact:
        AI_fn_vSetVectorWords(p_stParam, &p_stReport->m_stObstacle.m_stContact);
        return p_stNode;
    case AI_C_eFuncRateOfType:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        p_stObstacle = AI_fn_p_stObstacleOfType(p_stReport, p_stParam->uParam.lValue);
        p_stParam->uParam.xValue = p_stObstacle != NULL ? p_stObstacle->m_xRate : 0.0f;
        p_stParam->eType = AI_C_eGetSetTypeReal;
        return p_stNode;
    case AI_C_eFuncObstacleRate:
        p_stParam->uParam.xValue = 1.0f;
        p_stParam->eType = AI_C_eGetSetTypeReal;
        p_stParam->uParam.xValue = p_stReport->m_stObstacle.m_xRate;
        p_stParam->eType = AI_C_eGetSetTypeReal;
        return p_stNode;
    case AI_C_eFuncObstacleMaterialDirection:
        stZero.xX = 0.0f;
        stZero.xY = 0.0f;
        stZero.xZ = 0.0f;
        if (fn_bIsTransitionInProgress()) {
            AI_fn_vSetVectorWords(p_stParam, &stZero);
            return p_stNode;
        }
        hCollideMat = GMT_fn_hGetCollideMaterial(p_stReport->m_stObstacle.hCollidedMaterial);
        if (!AI_fn_bIsCollideMaterial(hCollideMat)) {
            AI_fn_vSetVectorWords(p_stParam, &stZero);
            return p_stNode;
        }
        R3_CopyWord(&p_stParam->uParam.stVector.xX, &GMT_fn_p_stGetCollideMaterialDirectionHandle(hCollideMat)->xX);
        R3_CopyWord(&p_stParam->uParam.stVector.xY, &GMT_fn_p_stGetCollideMaterialDirectionHandle(hCollideMat)->xY);
        R3_CopyWord(&p_stParam->uParam.stVector.xZ, &GMT_fn_p_stGetCollideMaterialDirectionHandle(hCollideMat)->xZ);
        p_stParam->eType = AI_C_eGetSetTypeVector;
        return p_stNode;
    case AI_C_eFuncObstacleMaterialCoeff:
        if (!fn_bIsTransitionInProgress()) {
            hCollideMat = GMT_fn_hGetCollideMaterial(p_stReport->m_stObstacle.hCollidedMaterial);
            if (AI_fn_bIsCollideMaterial(hCollideMat)) {
                p_stParam->uParam.xValue = GMT_fn_xGetCollideMaterialCoeff(hCollideMat);
                p_stParam->eType = AI_C_eGetSetTypeReal;
                return p_stNode;
            }
        }
        p_stParam->uParam.xValue = 0.0f;
        p_stParam->eType = AI_C_eGetSetTypeReal;
        return p_stNode;
    case AI_C_eFuncObstacleMaterialAiType:
        if (!fn_bIsTransitionInProgress()) {
            hCollideMat = GMT_fn_hGetCollideMaterial(p_stReport->m_stObstacle.hCollidedMaterial);
            if (AI_fn_bIsCollideMaterial(hCollideMat)) {
                p_stParam->uParam.lValue = GMT_fn_wGetCollideMaterialTypeForAi(hCollideMat);
                p_stParam->eType = AI_C_eGetSetTypeInteger;
                return p_stNode;
            }
        }
        p_stParam->uParam.lValue = 0;
        p_stParam->eType = AI_C_eGetSetTypeInteger;
        return p_stNode;
    default:
        fn_vOnAIErm_M_UpdateLastError(AI_C_uwErmBadFunctionId, NULL);
        return p_stNode;
    }
}
