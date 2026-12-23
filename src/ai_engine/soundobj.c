/*
 * soundobj.c — fonctions « type d'objet » données au module son (SND) pour les objets sonores du jeu : nom,
 * position, vitesse, lien (le son est-il entendu par un micro ?), matériau de sol, coefficients d'atténuation.
 * L'objet sonore est un super-objet (ou 0 / -1 : aucun) ; les fonctions remontent jusqu'au perso qui le porte.
 * Coordonnées rendues au module son en virgule fixe 16.16.
 *
 * EN: soundobj.c — "object type" functions given to the sound module (SND) for the game's sound objects: name,
 * position, velocity, link (is the sound heard by a microphone?), ground material, attenuation coefficients.
 * The sound object is a superobject (or 0 / -1: none); the functions go up to the character that carries it.
 * Coordinates returned to the sound module in 16.16 fixed point.
 */
#include "ai_engine.h"
#include "../mc/mc.h"
#include "../dnm/dnm_types.h"
#include "../gmt/gmt.h"
#include "../platform/r3_port.h"

#define C_ulPersoType 2                       /* HIE_tdstSuperObject.ulTypeOfLinkedObject d'un perso
                                               * EN: HIE_tdstSuperObject.ulTypeOfLinkedObject of a character */
#define C_lNoSoundObject (-1)
#define C_xFixedPointScale 65536.0f           /* 16.16 */
#define C_lFixedPointOne 0x10000

/* Bornes de la vitesse (16.16) dans fn_s32ObjectTypeAnimationExtraCoef
 * EN: Speed bounds (16.16) in fn_s32ObjectTypeAnimationExtraCoef */
#define C_lSpeedMax 0xc80000                  /* 200.0 */
#define C_lSpeedMin 6553                      /* ~0.1 */
#define C_lSpeedShift 7

/* Bits de DNM_tdstReport.m_ulCurrSurfaceState (supposés) | EN: Bits of DNM_tdstReport.m_ulCurrSurfaceState (assumed) */
#define C_ulSurfaceGround 0x01u
#define C_ulSurfaceWall 0x04u
#define C_ulSurfaceCeil 0x10u

/* Liste des secteurs en interaction sonore d'un secteur (SECT_tdstSector.stListOfSectorsInSoundInteraction)
 * EN: List of the sectors in sound interaction of a sector (SECT_tdstSector.stListOfSectorsInSoundInteraction) */
typedef struct tdstSoundInteractionNode {
    HIE_tdstSuperObject *hSector;             /* +0x00 */
    ubiS32 lVolume;                           /* +0x04 nul : secteur inaudible (supposé)
                                               * EN: +0x04 zero: sector inaudible (assumed) */
    struct tdstSoundInteractionNode *hNextBrother; /* +0x08 */
} tdstSoundInteractionNode;

typedef struct tdstSoundInteractionList {
    tdstSoundInteractionNode *hFirstElement;  /* +0x00 */
    tdstSoundInteractionNode *hLastElement;   /* +0x04 */
    ubiU32 ulNumberOfElements;                /* +0x08 */
} tdstSoundInteractionList;

HIE_tdstSuperObject *fn_hMSSoundGetMechaCharacter(tdstMSSound *p_stMSSound);
HIE_tdstSuperObject *MC_fn_hGetCharacterInMainCharacterNode(tdstNodeMainCharacter *p_stNode);
tdstNodeMainCharacter *MC_fn_hGetNextMainCharNode(tdstNodeMainCharacter *p_stNode);

/* Perso qui porte l'objet sonore (lui-même ou un de ses pères), NULL pour 0, -1 ou sans perso
 * EN: Character that carries the sound object (itself or one of its parents), NULL for 0, -1 or without a character */
static HIE_tdstSuperObject *fn_hGetSoundObjectPerso(R3_intptr_t lObject)
{
    HIE_tdstSuperObject *hSO;

    if (lObject == 0 || lObject == C_lNoSoundObject)
        return NULL;
    for (hSO = (HIE_tdstSuperObject *)lObject; hSO != NULL; hSO = hSO->hFather) {
        if (hSO->ulTypeOfLinkedObject == C_ulPersoType)
            return hSO;
    }
    return NULL;
}

/* Même recherche sans le test de 0 / -1 (l'objet lui-même est lu sans test)
 * EN: Same search without the 0 / -1 test (the object itself is read without a test) */
static HIE_tdstSuperObject *fn_hGetPersoAbove(HIE_tdstSuperObject *hSO)
{
    if (hSO->ulTypeOfLinkedObject == C_ulPersoType)
        return hSO;
    for (hSO = hSO->hFather; hSO != NULL; hSO = hSO->hFather) {
        if (hSO->ulTypeOfLinkedObject == C_ulPersoType)
            break;
    }
    return hSO;
}

/* 0x1b05d0 — nom de l'objet sonore pour le débogage : « Perso: » suivi de « Always », « No intelligence » ou
 * rien ; « Ghost Object » pour -1
 * EN: name of the sound object for debugging: "Perso:" followed by "Always", "No intelligence" or
 * nothing; "Ghost Object" for -1 */
ubiU8 fn_bObjectTypeAnimationInfo(R3_intptr_t lObject, ubiS32 lParam, char *szBuffer, ubiS32 lSize)
{
    HIE_tdstSuperObject *hSO = fn_hGetSoundObjectPerso(lObject);
    tdstEngineObject *p_stObject;
    const char *szSuffix;
    ubiU8 bResult = 0;

    (void)lParam;
    if (hSO != NULL) {
        p_stObject = M_hEngineObject(hSO);
        /* l'original lit le premier bloc avant de tester l'objet
         * EN: the original reads the first block before testing the object */
        if (p_stObject->h_3dData == NULL || p_stObject == NULL)
            return 0;
        if (strncpy(szBuffer, "Perso:", lSize) == NULL)
            return 0;
        szSuffix = "Always";
        if (fn_ucIsAnAlwaysObject(p_stObject) == 0) {
            if (p_stObject->h_Brain != NULL)
                szSuffix = "";
            else
                szSuffix = "No intelligence";
        }
        if (strncat(szBuffer, szSuffix, lSize - strlen(szBuffer)) != NULL)
            bResult = 1;
    } else if (lObject == C_lNoSoundObject) {
        bResult = strncpy(szBuffer, "Ghost Object", lSize) != NULL;
    }
    return bResult;
}

/* 0x1b08b0 — l'objet sonore est-il audible depuis le micro lMicro ? (perso principal, même secteur, ou secteur
 * en interaction sonore avec un volume non nul)
 * EN: is the sound object audible from microphone lMicro? (main character, same sector, or sector
 * in sound interaction with a nonzero volume) */
ubiU8 fn_bObjectTypeAnimationLink(R3_intptr_t lObject, ubiS32 lMicro)
{
    HIE_tdstSuperObject *hSO = fn_hGetPersoAbove((HIE_tdstSuperObject *)lObject);
    HIE_tdstSuperObject *hSector;
    HIE_tdstSuperObject *hMicroSO;
    HIE_tdstSuperObject *hMicroSector;
    tdstNodeMainCharacter *hNode;
    tdstSoundInteractionList *p_stList;
    tdstSoundInteractionNode *hInteraction;
    ubiU32 ulCount;

    if (hSO == NULL)
        return 1;
    if (M_hEngineObject(hSO)->h_SectInfo == NULL)
        return 1;
    hSector = fn_h_SectInfoGetCurrentSector(M_hEngineObject(hSO)->h_SectInfo);
    hMicroSO = fn_h_StandardGameGetSuperObject(fn_hReturnHandleMicroFromIndex(lMicro)->h_StandardGame);
    for (hNode = MC_fn_hGetFirstMainCharNode(); hNode != NULL; hNode = MC_fn_hGetNextMainCharNode(hNode)) {
        if (hSO == MC_fn_hGetCharacterInMainCharacterNode(hNode))
            return 1;
    }
    hMicroSector = fn_h_SectInfoGetCurrentSector(M_hEngineObject(hMicroSO)->h_SectInfo);
    if (hSector == hMicroSector)
        return 1;
    p_stList = (tdstSoundInteractionList *)SECT_M_Sector(hMicroSector)->stListOfSectorsInSoundInteraction;
    hInteraction = p_stList->hFirstElement;
    for (ulCount = p_stList->ulNumberOfElements; ulCount != 0; ulCount--) {
        if (hInteraction->hSector == hSector)
            return hInteraction->lVolume != 0;
        hInteraction = hInteraction->hNextBrother;
    }
    return 1;
}

/* 0x1b0a40 — matériau sonore du sol, du mur ou du plafond touché par le perso (commutateur 1 seulement) ;
 * 0 pendant une transition ou si aucun
 * EN: sound material of the ground, wall or ceiling touched by the character (switch 1 only);
 * 0 during a transition or if none */
ubiS32 fn_s32ObjectTypeAnimationSwitch(R3_intptr_t lObject, ubiS32 lSwitch)
{
    HIE_tdstSuperObject *hSO;
    HIE_tdstSuperObject *hMecha;
    DNM_stDynamics *p_stDynamics;
    DNM_tdstReport *p_stReport;
    DNM_tdstObstacle *p_stObstacle;
    ubiS32 lMaterial;
    ubiS32 lResult = 0;

    if (fn_bIsTransitionRunning() != 0)
        return 0;
    if (lSwitch == C_lNoSoundObject)
        return lResult;
    if (fn_hGetSoundObjectPerso(lObject) == NULL)
        return lResult;
    /* la suite part de l'objet sonore lui-même, pas du perso trouvé
     * EN: what follows starts from the sound object itself, not from the character found */
    hSO = (HIE_tdstSuperObject *)lObject;
    if (M_hEngineObject(hSO)->h_MSSound != NULL) {
        hMecha = fn_hMSSoundGetMechaCharacter(M_hEngineObject(hSO)->h_MSSound);
        if (hMecha != NULL)
            hSO = hMecha;
    }
    if (M_hEngineObject(hSO)->h_Dynam == NULL)
        return lResult;
    p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);
    if (p_stDynamics == NULL)
        return lResult;
    if (lSwitch != 1)
        return lResult;
    p_stReport = p_stDynamics->m_pstReport;
    if (p_stReport == NULL)
        return lResult;
    if (p_stReport->m_ulCurrSurfaceState & C_ulSurfaceGround)
        p_stObstacle = &p_stReport->m_stGround;
    else if (p_stReport->m_ulCurrSurfaceState & C_ulSurfaceCeil)
        p_stObstacle = &p_stReport->m_stCeil;
    else if (p_stReport->m_ulCurrSurfaceState & C_ulSurfaceWall)
        p_stObstacle = &p_stReport->m_stWall;
    else
        p_stObstacle = NULL;
    if (p_stObstacle == NULL || p_stObstacle->hCollidedMaterial == NULL)
        return lResult;
    lMaterial = GMT_fn_hGetSoundMaterial(p_stObstacle->hCollidedMaterial);
    if (lMaterial >= 0)
        lResult = lMaterial;
    return lResult;
}

/* 0x1b0bd0 — coefficients du son : *p_lSpeed = vitesse du perso (16.16 bornée, >> 7), *p_lCoefB et *p_lCoefC =
 * 1.0 ; tout à 0 sans perso. Rend 1.0 (16.16), ou 0 sans perso.
 * EN: sound coefficients: *p_lSpeed = speed of the character (bounded 16.16, >> 7), *p_lCoefB and *p_lCoefC =
 * 1.0; all 0 without a character. Returns 1.0 (16.16), or 0 without a character. */
ubiS32 fn_s32ObjectTypeAnimationExtraCoef(R3_intptr_t lObject, ubiS32 uRefEvt, ubiS32 *p_lSpeed, ubiS32 *p_lCoefB,
                                          ubiS32 *p_lCoefC)
{
    HIE_tdstSuperObject *hSO = fn_hGetPersoAbove((HIE_tdstSuperObject *)lObject);
    DNM_stDynamics *p_stDynamics;
    MTH3D_tdstVector stSpeed;
    MTH_tdxReal xNorm;
    ubiS32 lSpeed;

    (void)uRefEvt;
    if (hSO == NULL) {
        *p_lSpeed = 0;
        *p_lCoefB = 0;
        *p_lCoefC = 0;
        return 0;
    }
    if (p_lSpeed != NULL) {
        if (M_hEngineObject(hSO)->h_Dynam == NULL) {
            *p_lSpeed = 0;
        } else {
            p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);
            if (p_stDynamics == NULL) {
                *p_lSpeed = 0;
            } else {
                stSpeed = p_stDynamics->m_stPreviousSpeed;
                xNorm = (MTH_tdxReal)sqrt(stSpeed.xX * stSpeed.xX + stSpeed.xY * stSpeed.xY +
                                          stSpeed.xZ * stSpeed.xZ);
                lSpeed = R3_FloatToS32(C_xFixedPointScale * xNorm);
                if (lSpeed > C_lSpeedMax)
                    lSpeed = C_lSpeedMax;
                else if (lSpeed < C_lSpeedMin)
                    lSpeed = C_lSpeedMin;
                *p_lSpeed = lSpeed >> C_lSpeedShift;
            }
        }
    }
    if (p_lCoefC != NULL)
        *p_lCoefC = C_lFixedPointOne;
    if (p_lCoefB != NULL)
        *p_lCoefB = C_lFixedPointOne;
    return C_lFixedPointOne;
}

/* Position du perso de l'objet sonore (translation de sa matrice globale) ; *p_stPosition inchangé sinon
 * EN: Position of the character of the sound object (translation of its global matrix); *p_stPosition unchanged
 * otherwise */
static void fn_vGetSoundObjectPosition(R3_intptr_t lObject, MTH3D_tdstVector *p_stPosition)
{
    HIE_tdstSuperObject *hSO = fn_hGetSoundObjectPerso(lObject);
    MAT_tdstTransformation *p_stMatrix;

    if (hSO == NULL)
        return;
    p_stMatrix = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
    if (p_stMatrix == NULL)
        return;
    p_stPosition->xX = p_stMatrix->stTransformMatrix.stCol_3.xX;
    p_stPosition->xY = p_stMatrix->stTransformMatrix.stCol_3.xY;
    p_stPosition->xZ = p_stMatrix->stTransformMatrix.stCol_3.xZ;
}

/* 0x1b0f90 — Z de l'objet sonore en 16.16 (0 sans perso)
 * EN: Z of the sound object in 16.16 (0 without a character) */
ubiS32 fn_s32ObjectTypeAnimationZ(R3_intptr_t lObject)
{
    MTH3D_tdstVector stPosition;

    stPosition.xZ = 0.0f;
    fn_vGetSoundObjectPosition(lObject, &stPosition);
    return R3_FloatToS32(C_xFixedPointScale * stPosition.xZ);
}

/* 0x1b1080 */
ubiS32 fn_s32ObjectTypeAnimationY(R3_intptr_t lObject)
{
    MTH3D_tdstVector stPosition;

    stPosition.xY = 0.0f;
    fn_vGetSoundObjectPosition(lObject, &stPosition);
    return R3_FloatToS32(C_xFixedPointScale * stPosition.xY);
}

/* 0x1b1170 */
ubiS32 fn_s32ObjectTypeAnimationX(R3_intptr_t lObject)
{
    MTH3D_tdstVector stPosition;

    stPosition.xX = 0.0f;
    fn_vGetSoundObjectPosition(lObject, &stPosition);
    return R3_FloatToS32(C_xFixedPointScale * stPosition.xX);
}

/* 0x1b1260 — vitesse du perso de l'objet sonore (celui du second objet s'il en a un)
 * EN: speed of the character of the sound object (that of the second object if there is one) */
ubiU8 fn_bObjectTypeAnimationVelocity(R3_intptr_t lObject, R3_intptr_t lOtherObject, MTH3D_tdstVector *p_stVelocity)
{
    HIE_tdstSuperObject *hSO;
    HIE_tdstSuperObject *hOther;
    DNM_stDynamics *p_stDynamics;

    if (p_stVelocity == NULL)
        return 0;
    hSO = fn_hGetSoundObjectPerso(lObject);
    if (hSO == NULL)
        return 0;
    hOther = fn_hGetSoundObjectPerso(lOtherObject);
    if (hOther != NULL)
        hSO = hOther;
    if (M_hEngineObject(hSO)->h_Dynam == NULL)
        return 0;
    p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hSO)->h_Dynam);
    if (p_stDynamics == NULL)
        return 0;
    *p_stVelocity = p_stDynamics->m_stPreviousSpeed;
    return 1;
}

/* 0x1b13c0 — position du perso de l'objet sonore (celui du second objet s'il en a un)
 * EN: position of the character of the sound object (that of the second object if there is one) */
ubiU8 fn_bObjectTypeAnimationPosition(R3_intptr_t lObject, R3_intptr_t lOtherObject, MTH3D_tdstVector *p_stPosition)
{
    HIE_tdstSuperObject *hSO;
    HIE_tdstSuperObject *hOther;
    MAT_tdstTransformation *p_stMatrix;

    if (p_stPosition == NULL)
        return 0;
    hSO = fn_hGetSoundObjectPerso(lObject);
    if (hSO == NULL)
        return 0;
    hOther = fn_hGetSoundObjectPerso(lOtherObject);
    if (hOther != NULL)
        hSO = hOther;
    p_stMatrix = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
    if (p_stMatrix == NULL)
        return 0;
    *p_stPosition = *(MTH3D_tdstVector *)&p_stMatrix->stTransformMatrix.stCol_3;
    return 1;
}

/* 0x1b14f0 — paramètres d'atténuation avec la distance (_RollOffParam) d'un objet sonore : remis à zéro (deux
 * mots). fn_bRetObjectLinkBisNull, sa voisine, est en 0x1b1550
 * EN: distance attenuation parameters (_RollOffParam) of a sound object: reset to zero (two
 * words). fn_bRetObjectLinkBisNull, its neighbor, is at 0x1b1550 */
ubiU8 fn_bRetObjectRollOffNull(R3_intptr_t lObject, ubiS32 lMicro, ubiS32 *p_lLink)
{
    (void)lObject;
    (void)lMicro;
    if (p_lLink == NULL)
        return 0;
    p_lLink[1] = 0;
    p_lLink[0] = 0;
    return 1;
}

/* 0x1b1590 — position d'un objet sans position : origine | EN: position of an object without a position: origin */
ubiU8 fn_bObjectPositionNull(R3_intptr_t lObject, ubiS32 lMicro, MTH3D_tdstVector *p_stPosition)
{
    (void)lObject;
    (void)lMicro;
    if (p_stPosition == NULL)
        return 0;
    p_stPosition->xX = 0.0f;
    p_stPosition->xY = 0.0f;
    p_stPosition->xZ = 0.0f;
    return 1;
}

/* Paramètres d'atténuation d'un objet sonore (_RollOffParam ; même disposition que le début de tdstMSSound)
 * EN: Attenuation parameters of a sound object (_RollOffParam; same layout as the start of tdstMSSound) */
typedef struct tdstRollOffParam {
    ubiS32 lSaturationDistance;               /* +0x00 */
    ubiS32 lBackGroundDistance;               /* +0x04 */
    ubiU8 ucRollOffFlag;                      /* +0x08 */
} tdstRollOffParam;

/* 0x1edc20 — atténuation d'un objet fantôme : tout à zéro | EN: attenuation of a phantom object: all zero */
ubiU8 fn_bGhostObjectRollOff(R3_intptr_t lObject, ubiS32 lMicro, tdstRollOffParam *p_stRollOff)
{
    (void)lObject;
    (void)lMicro;
    if (p_stRollOff == NULL)
        return 0;
    p_stRollOff->lBackGroundDistance = 0;
    p_stRollOff->lSaturationDistance = 0;
    p_stRollOff->ucRollOffFlag = 0;
    return 1;
}

/* 0x1edcd0 — position d'un objet fantôme : origine (copie de fn_bObjectPositionNull dans un autre fichier)
 * EN: position of a phantom object: origin (copy of fn_bObjectPositionNull in another file) */
ubiU8 fn_bObjectPosition(R3_intptr_t lObject, ubiS32 lMicro, MTH3D_tdstVector *p_stPosition)
{
    (void)lObject;
    (void)lMicro;
    if (p_stPosition == NULL)
        return 0;
    p_stPosition->xX = 0.0f;
    p_stPosition->xY = 0.0f;
    p_stPosition->xZ = 0.0f;
    return 1;
}
