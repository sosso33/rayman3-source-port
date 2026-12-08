/*
 * cam.c — module CAM : accesseurs des informations de caméra, angles, projection, objets transparents
 * fonctions de l'IA, viewports, mise à jour des caméras.
 * Tout le module tient dans ce fichier : le banc relie à l'original tout appel qui sort d'un fichier.
 * Globales : src/cam/globals.tsv.
 */
#include "cam.h"
#include "../platform/r3_port.h"

#define CAM_C_xZero 0.0f
#define CAM_C_xPi 3.1415927410125732f      /* 0x40490fdb */
#define CAM_C_x2Pi 6.2831854820251465f     /* 0x40c90fdb */

/* 0x17faf0 */
ACP_tdxBool CAM_fn_bCineInfoGetIsDebugCamera(tdstInternalStructurCineinfo *p_stInternal)
{
    return p_stInternal->bDebugCamera;
}

/* 0x8bad0 : les deux points sont-ils à une distance au plus égale à xEpsilon ? (comparaison des carrés ;
 * vrai aussi si la distance est NaN) */
ACP_tdxBool CAM_fn_bEqualVectorWithEpsilon(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH_tdxReal xEpsilon)
{
    MTH_tdxReal xDX = p_stA->xX - p_stB->xX;
    MTH_tdxReal xDY = p_stA->xY - p_stB->xY;
    MTH_tdxReal xDZ = p_stA->xZ - p_stB->xZ;
    MTH_tdxReal xSqDist = xDZ * xDZ + (xDX * xDX + xDY * xDY);

    return !(xSqDist > xEpsilon * xEpsilon);
}

/* 0x17ea70 */
ACP_tdxBool CAM_fn_bGetLightComputation(tdstCineinfo *p_stCineInfo)
{
    return p_stCineInfo->bLightComputation;
}

/* 0x17eac0 */
ACP_tdxBool CAM_fn_bGetMirrorFlag(tdstCineinfo *p_stCineInfo)
{
    return p_stCineInfo->bCameraIsMirrored;
}

/* 0x1ba9b0 : un super-objet est une caméra si c'est un acteur doté d'informations de caméra */
ACP_tdxBool CAM_fn_bSuperObjectIsACamera(HIE_tdstSuperObject *hSO)
{
    if (hSO->ulTypeOfLinkedObject != HIE_C_ulActor)
        return 0;
    return M_hEngineObject(hSO)->h_Cineinfo != NULL;
}

/* 0x17fb50 */
char CAM_fn_cCineInfoGetChannel(tdstInternalStructurCineinfo *p_stInternal)
{
    return p_stInternal->cChannel;
}

/* 0x17fbb0 */
HIE_tdstSuperObject *CAM_fn_hCineInfoGetSuperObjectTargeted(tdstInternalStructurCineinfo *p_stInternal)
{
    return p_stInternal->hSuperObjectTargeted;
}

/* 0x17eb60 */
ubiU8 CAM_fn_ucGetTransparencyFlag(tdstCineinfo *p_stCineInfo)
{
    return p_stCineInfo->ucTransparencyFlag;
}

/* 0x17ef20 */
void CAM_fn_vCineInfoSetSuperObjectTargeted(tdstInternalStructurCineinfo *p_stInternal, HIE_tdstSuperObject *hSO)
{
    p_stInternal->hSuperObjectTargeted = hSO;
}

/* 0x8beb0 : projection du vecteur sur le plan de normale (unitaire) p_stNormal : V - (V.N) N.
 * Si V.N vaut ±0, V est recopié tel quel (bits, composante par composante). */
void CAM_fn_vComputeProjection(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stVector, MTH3D_tdstVector *p_stNormal)
{
    MTH_tdxReal xVX = p_stVector->xX, xVY = p_stVector->xY, xVZ = p_stVector->xZ;
    MTH_tdxReal xNX = p_stNormal->xX, xNY = p_stNormal->xY, xNZ = p_stNormal->xZ;
    MTH_tdxReal xDot = R3_FMA(xVZ, xNZ, R3_FMA(xVX, xNX, xVY * xNY));

    if ((R3_FloatBits(xDot) & 0x7FFFFFFFu) == 0) {
        R3_CopyWord(&p_stDst->xX, &p_stVector->xX);
        R3_CopyWord(&p_stDst->xY, &p_stVector->xY);
        R3_CopyWord(&p_stDst->xZ, &p_stVector->xZ);
        return;
    }
    p_stDst->xX = xVX - xDot * xNX;
    p_stDst->xY = xVY - xDot * xNY;
    p_stDst->xZ = xVZ - xDot * xNZ;
}

/* 0x17ee10 : remet à zéro l'indicateur « transparence croissante » de chaque objet transparent */
void CAM_fn_vResetArrayOfTransparentSuperObject(tdstCineinfo *p_stCineInfo)
{
    tdstTransparentSuperObjectForCamera *p_stItem = p_stCineInfo->a10_stTransparentSuperObjectForCamera;
    tdstTransparentSuperObjectForCamera *p_stEnd = p_stItem + p_stCineInfo->xNumberOfTransparentSuperObjectForCamera;

    for (; p_stItem < p_stEnd; p_stItem++)
        p_stItem->bIncrease = 0;
}

/* 0x17ec00 : rend aux objets rendus transparents leur masque d'affichage et leur transparence d'origine.
 * Le super-objet est relu après la première écriture (elle pourrait le recouvrir). */
void CAM_fn_vRestoreTransparencyOnSuperObject(tdstCineinfo *p_stCineInfo)
{
    tdstTransparentSuperObjectForCamera *p_stItem = p_stCineInfo->a10_stTransparentSuperObjectForCamera;
    tdstTransparentSuperObjectForCamera *p_stEnd = p_stItem + p_stCineInfo->xNumberOfTransparentSuperObjectForCamera;

    for (; p_stItem < p_stEnd; p_stItem++) {
        if (p_stItem->hSuperObject != NULL) {
            p_stItem->hSuperObject->lDrawModeMask = p_stItem->lInitialDrawMask;
            p_stItem->hSuperObject->fTransparenceLevel = p_stItem->fInitialTransparenceLevel;
        }
    }
}

/* 0x17ea20 */
void CAM_fn_vSetLightComputation(tdstCineinfo *p_stCineInfo, ubiU8 bOn)
{
    p_stCineInfo->bLightComputation = bOn;
}

/* 0x17eb10 */
void CAM_fn_vSetMirrorFlag(tdstCineinfo *p_stCineInfo, ubiU8 bOn)
{
    p_stCineInfo->bCameraIsMirrored = bOn;
}

/* 0x17ebb0 */
void CAM_fn_vSetTransparencyFlag(tdstCineinfo *p_stCineInfo, ubiU8 ucFlag)
{
    p_stCineInfo->ucTransparencyFlag = ucFlag;
}

/* 0x8b820 : ramène un angle dans [0, 2π[ (une seule correction de 2π) */
MTH_tdxReal CAM_fn_xSetAngleInInterval02Pi(MTH_tdxReal xAngle)
{
    if (xAngle < CAM_C_xZero)
        return CAM_C_x2Pi + xAngle;
    if (xAngle < CAM_C_x2Pi)
        return xAngle;
    return xAngle - CAM_C_x2Pi;
}

/* 0x8b890 : ramène un angle dans ]-π, π] (une seule correction de 2π) */
MTH_tdxReal CAM_fn_xSetAngleInIntervalPiPi(MTH_tdxReal xAngle)
{
    if (xAngle > CAM_C_xPi)
        return xAngle - CAM_C_x2Pi;
    if (xAngle > -CAM_C_xPi)
        return xAngle;
    return CAM_C_x2Pi + xAngle;
}

/* 0x8c730 : copie par mots de 32 bits, puis les 0 à 3 octets restants. Défaut de l'original conservé :
 * les octets restants sont pris de 4 en 4 (source et destination avancent de 4 par octet copié).
 * Une taille négative n'est pas prévue (elle copie « (ubiU32)lSize » octets de 4 en 4).
 * L'original laisse dans r3 le pointeur de destination à la fin de la copie : on le renvoie. */
void *CAM_memcpy(void *p_vDst, void *p_vSrc, ubiS32 lSize)
{
    ubiU32 *p_ulDst = p_vDst, *p_ulSrc = p_vSrc;
    ubiU8 *p_ucDst, *p_ucSrc;
    ubiU32 ulCount, i;

    if (lSize >= 4) {
        ulCount = (ubiU32)lSize >> 2;
        for (i = 0; i < ulCount; i++)
            *p_ulDst++ = *p_ulSrc++;
        lSize -= (ubiS32)(ulCount * 4);
    }
    p_ucDst = (ubiU8 *)p_ulDst;
    p_ucSrc = (ubiU8 *)p_ulSrc;
    ulCount = (ubiU32)lSize;
    for (i = 0; i < ulCount; i++) {
        *p_ucDst = *p_ucSrc;
        p_ucDst += 4;   /* sic */
        p_ucSrc += 4;
    }
    return p_ucDst;
}

/* ======== Fonctions et procédures de l'IA ========
 * Une fonction de l'IA reçoit le super-objet qui l'exécute et le nœud qui suit le sien ; elle évalue ses
 * paramètres (fn_p_stEvalTree) et rend le nœud suivant. La caméra visée est « l'ultra-opérateur » du nœud. */
/* Identifiants des fonctions et procédures traitées ici (valeur du nœud précédent) */
#define CAM_C_eFuncSetMirrorFlag 411          /* écriture du drapeau de miroir */
#define CAM_C_eFuncGetMirrorFlag 412          /* lecture du drapeau de miroir */
#define CAM_C_eProcSaveConstants 617          /* constantes courantes -> sauvegarde */
#define CAM_C_eProcRestoreConstants 618       /* sauvegarde -> constantes courantes */

#define CAM_C_lConstantsSize ((ubiS32)sizeof(CAM_tdstCameraConstants))

/* Super-objet désigné par l'ultra-opérateur d'une fonction de l'IA */
static HIE_tdstSuperObject *CAM_fn_hGetFunctionPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetFunctionUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    return hPerso;
}

/* Même chose pour une procédure */
static HIE_tdstSuperObject *CAM_fn_hGetProcedurePerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetProcedureUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    return hPerso;
}

static void CAM_fn_vSetIntegerResult(tdstGetSetParam *p_stParam, ubiS32 lValue)
{
    p_stParam->uParam.lValue = lValue;
    p_stParam->eType = AI_C_eGetSetTypeInteger;
}

/* Copie d'un vecteur mot à mot */
static void CAM_fn_vCopyVectorBits(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* 0x7f0b0 : mode de caméra du moteur = valeur du paramètre */
tdstNodeInterpret *CAM_fn_p_stCameraMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);

    GAM_g_stEngineStructure.ucCameraMode = (ubiU8)stParam.uParam.lValue;
    return p_stNext;
}

/* 0x7fa00 : réinitialise complètement les informations de la caméra */
tdstNodeInterpret *CAM_fn_p_stReset(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetProcedurePerso(hSO, p_stNode);

    CAM_fn_vInitCompleteCineinfo(CAM_M_hCineinfo(hCamera));
    return p_stNode;
}

/* 0x7fcb0 : sauvegarde (617) ou restaure (618) les constantes des caméras */
tdstNodeInterpret *CAM_fn_p_stConstants(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;

    if (eProcId == CAM_C_eProcRestoreConstants)
        CAM_memcpy(&CAM_g_stCameraConstants, &CAM_g_stSavedCameraConstants, CAM_C_lConstantsSize);
    else if (eProcId == CAM_C_eProcSaveConstants)
        CAM_memcpy(&CAM_g_stSavedCameraConstants, &CAM_g_stCameraConstants, CAM_C_lConstantsSize);
    return p_stNode;
}

/* 0x7d9c0 : rend le drapeau de transparence de la caméra */
tdstNodeInterpret *CAM_fn_p_stGetSetTransparencyFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                     tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetFunctionPerso(hSO, p_stNode);

    CAM_fn_vSetIntegerResult(p_stParam, CAM_fn_ucGetTransparencyFlag(CAM_M_hCineinfo(hCamera)));
    return p_stNode;
}

/* 0x7e100 : rend le type de caméra du secteur où se trouve l'acteur */
tdstNodeInterpret *CAM_fn_p_stGetSectorCameraType(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                  tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso = CAM_fn_hGetFunctionPerso(hSO, p_stNode);
    HIE_tdstSuperObject *hSector = fn_h_SectInfoGetCurrentSector(M_hEngineObject(hPerso)->h_SectInfo);

    CAM_fn_vSetIntegerResult(p_stParam, (ubiS8)fn_cGetSectorCameraType(hSector));
    return p_stNode;
}

/* 0x7efc0 : drapeau de transparence = paramètre */
tdstNodeInterpret *CAM_fn_p_stCameraSetTransparencyFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);

    CAM_fn_vSetTransparencyFlag(p_stCineinfo, (ubiU8)stParam.uParam.lValue);
    return p_stNext;
}

/* 0x7f750 : revient à l'état normal (en reprenant les paramètres de visibilité s'ils étaient en vigueur) */
tdstNodeInterpret *CAM_fn_p_stForceNormalState(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));

    if (p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility)
        CAM_fn_vSetCineinfoCurrentFromVisibility(p_stCineinfo);
    p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_VisFailure;
    p_stCineinfo->eState = CAM_C_lStateNormal;
    return p_stNode;
}

/* 0x7ffa0 : affichage des informations de la caméra (1 : oui, 0 : non, autre : inchangé) */
tdstNodeInterpret *CAM_fn_p_stShowInfo(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);

    if (stParam.uParam.lValue == 1)
        p_stCineinfo->ucPerIAFlags |= CAM_C_ucPerIAFlag_ShowInfo;
    else if (stParam.uParam.lValue == 0)
        p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_ShowInfo;
    return p_stNext;
}

/* 0x7dcd0 : cible courante de la caméra (celle de ses données de pilotage), si elle a une mécanique */
tdstNodeInterpret *CAM_fn_p_stComputeCurrentTarget(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                   tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetFunctionPerso(hSO, p_stNode);
    tdstDynam *p_stDynam = M_hEngineObject(hCamera)->h_Dynam;
    DNM_tdstParsingDatas *p_stParsing;

    if (p_stDynam == NULL)
        return p_stNode;
    p_stParsing = fn_p_stDynamGetParsingDatas(p_stDynam);
    if (p_stParsing == NULL)
        return p_stNode;
    CAM_fn_vCopyVectorBits(&p_stParam->uParam.stVector, &p_stParsing->stVector);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* 0x807d0 : active ou désactive la caméra (paramètres : mode, activation) */
tdstNodeInterpret *CAM_fn_p_stActivate(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    ubiS32 lMode;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    CAM_fn_vActivateCamera(p_stCineinfo, lMode, stParam.uParam.lValue != 0);
    return p_stNode;
}

/* 0x7d880 : lit (412) ou écrit (411) le drapeau de miroir de la caméra ; l'écriture le rend aussi */
tdstNodeInterpret *CAM_fn_p_stGetSetMirrorFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetFunctionPerso(hSO, p_stNode));
    ubiU8 bMirror;

    if (eFuncId == CAM_C_eFuncGetMirrorFlag) {
        CAM_fn_vSetIntegerResult(p_stParam, CAM_fn_bGetMirrorFlag(p_stCineinfo));
    } else if (eFuncId == CAM_C_eFuncSetMirrorFlag) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        bMirror = (ubiU8)p_stParam->uParam.lValue;
        CAM_fn_vSetMirrorFlag(p_stCineinfo, bMirror);
        p_stParam->eType = AI_C_eGetSetTypeInteger;
        p_stParam->uParam.lValue = bMirror;
    }
    return p_stNode;
}

/* ======== Viewports ======== */

#define CAM_C_lGLICameraMode 103             /* mode des caméras GLI créées pour les viewports */
#define CAM_C_xViewportAspect 1.5f
#define CAM_C_xViewportRatio 0.75f

/* Gestion d'un viewport ; NULL hors de 0 … CAM_C_lMaxViewport (l'original la déréférence quand même) */
static tdstViewportManagement *CAM_fn_p_stGetViewport(ubiS32 lViewport)
{
    if (lViewport > CAM_C_lMaxViewport || lViewport < 0)
        return NULL;
    return &GAM_g_stEngineStructure.d_stViewportManagement[lViewport];
}

/* 0x1bad90 */
HIE_tdstSuperObject *CAM_fn_hGetActiveCamera(ubiS32 lViewport)
{
    return CAM_fn_p_stGetViewport(lViewport)->hCamera;
}

/* 0x1bad00 */
void CAM_fn_vAssignCameraToAViewport(ubiS32 lViewport, HIE_tdstSuperObject *hCamera)
{
    tdstViewportManagement *p_stViewport = CAM_fn_p_stGetViewport(lViewport);

    p_stViewport->hCamera = hCamera;
    p_stViewport->bValid = 1;
}

/* 0x1ba8d0 : invalide les viewports 3 … 0 dont la caméra n'est pas dans la partie fixe */
void CAM_fn_vInvalidateViewports(void)
{
    ubiS32 lViewport;

    for (lViewport = 3; lViewport >= 0; lViewport--) {
        tdstViewportManagement *p_stViewport = CAM_fn_p_stGetViewport(lViewport);
        HIE_tdstSuperObject *hCamera = p_stViewport->hCamera;
        tdstEngineObject *p_stObject;

        if (hCamera == NULL)
            continue;
        p_stObject = hCamera->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hCamera) : NULL;
        if (!(ubiU8)fn_bIsInFix(p_stObject))
            p_stViewport->bValid = 0;
    }
}

/* 0x1baa30 : crée les caméras GLI des viewports et charge les constantes des caméras */
void CAM_fn_vInitCameras(void)
{
    ubiS32 lViewport;

    CAM_fn_vReInitCameras();
    if ((ubiU8)fn_bLevelHasTransitionMemory()) {
        if (fn_lGetTransitionBloc() == 1)
            HMU_fn_vSetMemoriesInTransition2Mode();
        else
            HMU_fn_vSetMemoriesInTransition1Mode();
    }
    for (lViewport = 0; lViewport <= CAM_C_lMaxViewport; lViewport++) {
        tdstViewportManagement *p_stViewport = CAM_fn_p_stGetViewport(lViewport);

        GLI_xCreateCamera(&p_stViewport->p_stCamera, CAM_C_lGLICameraMode);
        GLI_xSetCameraAspectAndRatio(p_stViewport->p_stCamera, CAM_C_xViewportAspect, CAM_C_xViewportRatio);
        GAM_g_stEngineStructure.a_hViewportCamera[lViewport] = p_stViewport->p_stCamera;
        GLI_xSetViewportCamera(GAM_g_stEngineStructure.swDisplayDevice, GAM_g_stEngineStructure.a_swViewport[lViewport],
                               p_stViewport->p_stCamera);
    }
    HMU_fn_vSetMemoriesInLevelMode();
    CAM_fn_vLoadCameraConstants();
    CAM_fn_vReInitCameras();
    if ((ubiU8)fn_bLevelHasTransitionMemory())
        GAM_fn_vSetEngineInLevelMode();
}

/* ======== Accès à la mécanique des acteurs ======== */

/* Mécanique d'un acteur (NULL s'il n'en a pas) */
static DNM_stDynamics *CAM_fn_p_stGetDynamics(HIE_tdstSuperObject *hSO)
{
    tdstDynam *p_stDynam = M_hEngineObject(hSO)->h_Dynam;

    if (p_stDynam == NULL)
        return NULL;
    return fn_p_stDynamGetDynamics(p_stDynam);
}

/* Compte rendu de la mécanique d'un acteur (NULL s'il n'en a pas) */
static DNM_tdstReport *CAM_fn_p_stGetReport(HIE_tdstSuperObject *hSO)
{
    DNM_stDynamics *p_stDynamics = CAM_fn_p_stGetDynamics(hSO);

    if (p_stDynamics == NULL)
        return NULL;
    return p_stDynamics->m_pstReport;
}

/* 0x8bfa0 : plate-forme qui porte l'acteur, s'il est sur une plate-forme */
HIE_tdstSuperObject *CAM_fn_hGetFather(HIE_tdstSuperObject *hSO)
{
    DNM_stDynamics *p_stDynamics;

    if (hSO == NULL)
        return NULL;
    p_stDynamics = CAM_fn_p_stGetDynamics(hSO);
    if (p_stDynamics == NULL)
        return NULL;
    if (!(p_stDynamics->ulEndFlags & DNM_C_ulEndFlagOnPlatform))
        return NULL;
    return p_stDynamics->m_hPlatform;
}

/* 0x8c050 : l'acteur est-il au sol ? Si oui, rend la normale du sol */
ACP_tdxBool CAM_fn_bPersoOnFace(HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stNormal)
{
    DNM_tdstReport *p_stReport = CAM_fn_p_stGetReport(hSO);

    if (p_stReport == NULL)
        return 0;
    if (!(p_stReport->m_ulCurrSurfaceState & DNM_C_ulSurfaceStateOnGround))
        return 0;
    CAM_fn_vCopyVectorBits(p_stNormal, &p_stReport->m_stGround.m_stNorm);
    return 1;
}

/* 0x8c140 : l'acteur tourne-t-il (vitesse angulaire au-delà du seuil) ? Rend la vitesse si oui, 0 sinon */
ACP_tdxBool CAM_fn_bPersoIsTurning(HIE_tdstSuperObject *hSO, MTH_tdxReal *p_xSpeed)
{
    DNM_tdstReport *p_stReport;
    MTH_tdxReal xSpeed;

    if (p_xSpeed != NULL)
        *p_xSpeed = 0.0f;
    p_stReport = CAM_fn_p_stGetReport(hSO);
    if (p_stReport == NULL)
        return 0;
    xSpeed = p_stReport->m_stAbsoluteCurrSpeed.m_xAngle;
    if (!(xSpeed > CAM_g_stCameraConstants.xTurningSpeedThreshold))
        return 0;
    if (p_xSpeed != NULL)
        *p_xSpeed = xSpeed;
    return 1;
}

/* Place la translation d'une matrice (une matrice identité devient une simple translation) */
static void CAM_fn_vSetMatrixPosition(MAT_tdstTransformation *p_stMatrix, MTH3D_tdstVector *p_stPos)
{
    if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
        p_stMatrix->eType = MAT_C_ucTranslation;
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xX, &p_stPos->xX);
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xY, &p_stPos->xY);
    R3_CopyWord(&p_stMatrix->stTransformMatrix.stCol_3.xZ, &p_stPos->xZ);
    p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
}

/* 0x8c4d0 : place la caméra (matrices globale et locale), annule sa vitesse ; hors transition, met à jour
 * son secteur */
void CAM_fn_vForceCameraPos(HIE_tdstSuperObject *hCamera, MTH3D_tdstVector *p_stPos)
{
    DNM_tdstReport *p_stReport = fn_pstGetDNMReport(hCamera);

    CAM_fn_vSetMatrixPosition((MAT_tdstTransformation *)hCamera->hGlobalMatrix, p_stPos);
    CAM_fn_vSetMatrixPosition((MAT_tdstTransformation *)hCamera->hLocalMatrix, p_stPos);
    p_stReport->m_stAbsolutePrevSpeed.m_stLinear.xX = 0.0f;
    p_stReport->m_stAbsolutePrevSpeed.m_stLinear.xY = 0.0f;
    p_stReport->m_stAbsolutePrevSpeed.m_stLinear.xZ = 0.0f;
    if (!fn_bIsTransitionInProgress())
        fn_vSectInfoInitForSingleCharacter(hCamera, p_stPos);
}

/* 0x8c360 : oriente la caméra vers la cible (axes recalculés, matrices locale et globale) */
void CAM_fn_vForceCameraTgt(HIE_tdstSuperObject *hCamera, MTH3D_tdstVector *p_stTarget, MTH3D_tdstVector *p_stRefAxisZ)
{
    tdstDynam *p_stDynam = M_hEngineObject(hCamera)->h_Dynam;
    DNM_tdstReport *p_stReport = fn_pstGetDNMReport(hCamera);
    DNM_tdstParsingDatas *p_stParsing = fn_p_stDynamGetParsingDatas(p_stDynam);
    MAT_tdstTransformation *p_stGlobal = (MAT_tdstTransformation *)hCamera->hGlobalMatrix;
    MTH3D_tdstVector stX, stY, stZ, stPos;

    R3_CopyWord(&stPos.xX, &p_stGlobal->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&stPos.xY, &p_stGlobal->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&stPos.xZ, &p_stGlobal->stTransformMatrix.stCol_3.xZ);
    CAM_fn_vCopyVectorBits(&stZ, p_stRefAxisZ);
    CAM_fn_vComputeCameraSystemAxis(fn_p_stDynamGetDynamics(p_stDynam), hCamera, &stPos, p_stTarget, &stX, &stY, &stZ);
    MAT_fn_vSetRotationVectors((MAT_tdstTransformation *)hCamera->hLocalMatrix, &stX, &stY, &stZ);
    MAT_fn_vSetRotationVectors((MAT_tdstTransformation *)hCamera->hGlobalMatrix, &stX, &stY, &stZ);
    CAM_fn_vCopyVectorBits(&p_stParsing->stVector, p_stTarget);
    p_stReport->m_stAbsolutePrevPosition.m_stLinear.xX = 0.0f;
    p_stReport->m_stAbsolutePrevPosition.m_stLinear.xY = 0.0f;
    p_stReport->m_stAbsolutePrevPosition.m_stLinear.xZ = 0.0f;
}

/* ======== Initialisation et libération ======== */

/* Codes d'erreur du module CAM (Erm) */
#define CAM_C_uwErmModule 48
#define CAM_C_uwErrNoEngineObject 14
#define CAM_C_uwErrNoCineinfo 15

static void CAM_fn_vReportError(ubiU16 uwError)
{
    Erm_fn_ClearLastError(0);
    Erm_fn_v_UpdateLastError(CAM_C_uwErmModule, GAM_g_ucModuleId, 0, uwError, -1, 255, 255, NULL);
}

/* 0x17fcb0 : désinitialisation : ne fait que signaler un objet ou des informations de caméra absents */
void CAM_fn_vCineinfoDesinit(tdstEngineObject *p_stObject, ubiS32 eInit)
{
    (void)eInit;
    if (p_stObject == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoEngineObject);
    if (p_stObject->h_Cineinfo == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoCineinfo);
}

/* ======== Paramètres de la caméra ======== */

/* 0x81520 : active ou désactive la caméra. lMode 1 : seulement les paramètres de travail (recopiés d'abord
 * des paramètres courants) ; sinon les paramètres courants, de visibilité et de travail. Une caméra
 * désactivée perd son viewport. */
void CAM_fn_vActivateCamera(tdstCineinfo *p_stCineinfo, ubiS32 lMode, ubiU8 bActive)
{
    tdstInternalStructurCineinfo *p_stTarget, *p_stTested;

    if (lMode == 1) {
        CAM_fn_vSetCineinfoWorkFromCurrent(p_stCineinfo);
        p_stTarget = p_stTested = p_stCineinfo->hWork;
    } else {
        p_stTarget = p_stCineinfo->hCurrent;
        p_stTested = (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_Work) ? p_stCineinfo->hWork : p_stTarget;
    }
    if (p_stTested->bIsActive == bActive)
        return;
    p_stTarget->bIsActive = bActive;
    if (!bActive)
        p_stTarget->eTypeOfViewport = CAM_C_lTypeOfViewportInvalid;
    if (lMode == 1)
        return;
    if (!bActive) {
        p_stCineinfo->hVisibility->eTypeOfViewport = CAM_C_lTypeOfViewportInvalid;
        p_stCineinfo->hWork->eTypeOfViewport = CAM_C_lTypeOfViewportInvalid;
    }
    p_stCineinfo->hVisibility->bIsActive = bActive;
    p_stCineinfo->hWork->bIsActive = bActive;
}

/* 0x8c610 : pose (lSet) ou retire des bits dans des drapeaux de la caméra. lMode 1 : seulement dans
 * p_uwWork (après recopie des paramètres courants dans les paramètres de travail) ; sinon dans les trois. */
void CAM_fn_vSetResetInternalFlag(tdstCineinfo *p_stCineinfo, ubiU16 *p_uwCurrent, ubiU16 *p_uwVisibility,
                                  ubiU16 *p_uwWork, ubiS32 lMode, ubiS32 lSet, ubiU16 uwFlags)
{
    if (lMode == 1) {
        CAM_fn_vSetCineinfoWorkFromCurrent(p_stCineinfo);
        if (lSet)
            *p_uwWork |= uwFlags;
        else
            *p_uwWork &= (ubiU16)~uwFlags;
        return;
    }
    if (lSet) {
        *p_uwCurrent |= uwFlags;
        *p_uwVisibility |= uwFlags;
        *p_uwWork |= uwFlags;
    } else {
        *p_uwCurrent &= (ubiU16)~uwFlags;
        *p_uwVisibility &= (ubiU16)~uwFlags;
        *p_uwWork &= (ubiU16)~uwFlags;
    }
}

/* Changement d'un paramètre réel (lHow) */
#define CAM_C_lChangeRestoreInit (-1)        /* valeur initiale */
#define CAM_C_lChangeAdd 0                   /* valeur en vigueur + xValue */
#define CAM_C_lChangeSet 1                   /* xValue */

/* 0x81630 : change un paramètre réel de la caméra. lMode 1 : seulement le paramètre de travail ; sinon le
 * courant, celui de visibilité et celui de travail. Un lHow inconnu donne 0. */
void CAM_fn_vChangeARealParameter(tdstCineinfo *p_stCineinfo, MTH_tdxReal *p_xInit, MTH_tdxReal *p_xCurrent,
                                  MTH_tdxReal *p_xVisibility, MTH_tdxReal *p_xWork, ubiS32 lMode, ubiS32 lHow,
                                  MTH_tdxReal xValue)
{
    MTH_tdxReal *p_xTarget = p_xCurrent;
    MTH_tdxReal xNew = 0.0f;

    if (lMode == 1) {
        CAM_fn_vSetCineinfoWorkFromCurrent(p_stCineinfo);
        p_xTarget = p_xWork;
    }
    switch (lHow) {
    case CAM_C_lChangeRestoreInit:
        xNew = *p_xInit;
        break;
    case CAM_C_lChangeAdd:
        if (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_Work)
            xNew = *p_xWork + xValue;
        else
            xNew = *p_xTarget + xValue;
        break;
    case CAM_C_lChangeSet:
        xNew = xValue;
        break;
    }
    *p_xTarget = xNew;
    if (lMode != 1) {
        *p_xVisibility = xNew;
        *p_xWork = xNew;
    }
}

/* ======== Mise à jour d'une caméra (CAM_tdstUpdateCamera) ======== */

/* Options de la recherche d'une nouvelle position idéale (CAM_fn_cFindNewGoodIdealPos ; rôles inconnus) */
#define CAM_C_cFindPos_01 0x01
#define CAM_C_cFindPos_02 0x02
#define CAM_C_cFindPos_04 0x04
#define CAM_C_cFindPos_08 0x08

/* Inverse le signe des trois composantes (bit de signe, sans calcul flottant) */
static void CAM_fn_vNegateVectorBits(MTH3D_tdstVector *p_stVector)
{
    *(ubiU32 *)&p_stVector->xX ^= 0x80000000u;
    *(ubiU32 *)&p_stVector->xY ^= 0x80000000u;
    *(ubiU32 *)&p_stVector->xZ ^= 0x80000000u;
}

/* 0x8cdf0 : comme CAM_fn_vComputeCineinfoWorkForAPosition, mais sur les paramètres courants */
void CAM_fn_vComputeCineinfoCurrentForAPosition(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos)
{
    tdstInternalStructurCineinfo *hSavedWork = p_stUpdate->hWork;

    p_stUpdate->hWork = p_stUpdate->hCurrent;
    CAM_fn_vComputeCineinfoWorkForAPosition(p_stUpdate, p_stPos);
    p_stUpdate->hWork = hSavedWork;
}

/* 0x7bb30 : position de déplacement, recalculée si theta a dû changer (cible présente, changement permis) */
void CAM_fn_vComputeMovePosWithDynTheta(CAM_tdstUpdateCamera *p_stUpdate)
{
    CAM_fn_vComputeMovePos(p_stUpdate);
    if (p_stUpdate->p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02)
        return;
    if (p_stUpdate->hWork->hSuperObjectTargeted == NULL)
        return;
    if (CAM_g_bNoDynChangeTheta)
        return;
    if ((ubiS8)CAM_fn_cDynChangeTheta(p_stUpdate, &p_stUpdate->stMovePos))
        CAM_fn_vComputeMovePos(p_stUpdate);
}

/* 0x8e700 : la caméra ne voit-elle pas de p_stA à p_stB ? (faisceau de segments) */
ubiS8 CAM_fn_cCameraCantSee(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    if (CAM_g_bTestStaticWorld)
        CAM_fn_vResetArrayOfTransparentSuperObject(p_stUpdate->p_stCineinfo);
    return (ubiS8)CAM_fn_cSendMultiSegment(p_stUpdate, p_stA, p_stB, CAM_g_stCameraConstants.xSegmentParam1,
                                    CAM_g_stCameraConstants.xSegmentParam2, CAM_g_stCameraConstants.swNbSegments,
                                    p_stUpdate->p_stCineinfo);
}

/* 0x8d7f0 : cherche une nouvelle position idéale ; trouvée, la caméra passe en échec de visibilité et la
 * retient */
void CAM_fn_vForceFailureVisibility(CAM_tdstUpdateCamera *p_stUpdate)
{
    MTH3D_tdstVector stPos;
    ubiS8 cFlags = CAM_C_cFindPos_01 | CAM_C_cFindPos_04;

    if (CAM_g_stCameraConstants.swFlags & CAM_C_swConstFlag_0004)
        cFlags |= CAM_C_cFindPos_08;
    if (!(ubiS8)CAM_fn_cFindNewGoodIdealPos(p_stUpdate, &stPos, cFlags))
        return;
    p_stUpdate->p_stCineinfo->eState = CAM_C_lStateVisFailure;
    R3_CopyWord(&p_stUpdate->p_stCineinfo->stLastFailedWanted.xX, &stPos.xX);
    R3_CopyWord(&p_stUpdate->p_stCineinfo->stLastFailedWanted.xY, &stPos.xY);
    R3_CopyWord(&p_stUpdate->p_stCineinfo->stLastFailedWanted.xZ, &stPos.xZ);
}

/* 0x8d710 : en échec de visibilité, place la caméra à la position retenue et en fait la position idéale */
void CAM_fn_vComputeFailureVisibility(CAM_tdstUpdateCamera *p_stUpdate)
{
    tdstCineinfo *p_stCineinfo = p_stUpdate->p_stCineinfo;

    if (p_stCineinfo->eState != CAM_C_lStateVisFailure)
        return;
    CAM_fn_vForceCameraPos(p_stUpdate->hCamera, &p_stCineinfo->stLastFailedWanted);
    CAM_fn_vForceCameraTgt(p_stUpdate->hCamera, &p_stUpdate->stTarget, &p_stUpdate->stRefAxisZ);
    R3_CopyWord(&p_stUpdate->stCameraPos.xX, &p_stUpdate->p_stCineinfo->stLastFailedWanted.xX);
    R3_CopyWord(&p_stUpdate->stCameraPos.xY, &p_stUpdate->p_stCineinfo->stLastFailedWanted.xY);
    R3_CopyWord(&p_stUpdate->stCameraPos.xZ, &p_stUpdate->p_stCineinfo->stLastFailedWanted.xZ);
    CAM_fn_vMakeAsNewIdealPosition(p_stUpdate, &p_stUpdate->p_stCineinfo->stLastFailedWanted);
}

/* 0x8e460 : position = point de référence + direction, si elle est correcte */
ubiS8 CAM_fn_cFindCorrectPosWithDir(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stDir,
                                    MTH3D_tdstVector *p_stPos, ubiS8 cFlags)
{
    MTH3D_tdstVector stWanted;

    stWanted.xX = p_stDir->xX + p_stUpdate->stReferencePoint.xX;
    stWanted.xY = p_stDir->xY + p_stUpdate->stReferencePoint.xY;
    stWanted.xZ = p_stDir->xZ + p_stUpdate->stReferencePoint.xZ;
    if ((ubiS8)CAM_fn_cIsWantedPosIncorrect(p_stUpdate, &stWanted, cFlags))
        return 0;
    CAM_fn_vCopyVectorBits(p_stPos, &stWanted);
    return 1;
}

/* Calcul complet de la position voulue d'une caméra (structure de mise à jour initialisée sur les paramètres
 * de travail, recopiés des paramètres courants) */
static void CAM_fn_vComputeBestPosition(HIE_tdstSuperObject *hCamera, CAM_tdstUpdateCamera *p_stUpdate)
{
    ubiU16 uwIAFlags;

    CAM_fn_vSetCineinfoWorkFromCurrent(CAM_M_hCineinfo(hCamera));
    CAM_fn_vInitCameraStructure(hCamera, p_stUpdate);
    CAM_g_bForceAxis = (p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_ForceAxis) != 0;
    uwIAFlags = p_stUpdate->hWork->uwIAFlags;
    CAM_g_bTestStaticWorld = 1;
    CAM_g_bNoDynChangeTheta = (uwIAFlags & CAM_C_uwIAFlag_NoDynChangeTheta) != 0;
    CAM_fn_vComputeReferencePoint(p_stUpdate);
    CAM_fn_vComputeTarget(p_stUpdate);
    CAM_fn_vComputeRealWantedPos(p_stUpdate);
    CAM_fn_vComputeMovePosWithDynTheta(p_stUpdate);
}

/* 0x8a910 : place immédiatement la caméra à sa meilleure position */
void CAM_fn_vForceBestPosition(HIE_tdstSuperObject *hCamera)
{
    CAM_tdstUpdateCamera stUpdate;

    CAM_fn_vComputeBestPosition(hCamera, &stUpdate);
    if (stUpdate.hCurrent->hSuperObjectTargeted != NULL) {
        CAM_fn_vForceFailureVisibility(&stUpdate);
        CAM_fn_vComputeFailureVisibility(&stUpdate);
    }
}

/* 0x7ab70 : contraintes de déplacement (après échec de visibilité, ou coupure d'angle) */
void CAM_fn_vConstraintMove(CAM_tdstUpdateCamera *p_stUpdate)
{
    tdstCineinfo *p_stCineinfo;

    if (p_stUpdate->p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02)
        return;
    if (p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_ForcePosition)
        return;
    if (p_stUpdate->hWork->hSuperObjectTargeted == NULL)
        return;
    if ((ubiS8)CAM_fn_cCanResetConstraintMoveVisFailure(p_stUpdate, &p_stUpdate->stMovePos))
        p_stUpdate->p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_VisFailure;
    p_stCineinfo = p_stUpdate->p_stCineinfo;
    if (p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_VisFailure)
        CAM_fn_vConstraintMoveAfterVisFailure(p_stUpdate);
    else if (p_stUpdate->bAlphaBounded != 0 && !(p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_NoParseCutAngle))
        CAM_fn_vConstraintMoveCutAngles(p_stUpdate);
    else
        p_stCineinfo->cLastCutAngleSens = CAM_C_cCutAngleNone;
}

/* 0x8cff0 : la caméra est-elle prise entre deux obstacles opposés ? Si oui, cherche une autre position idéale */
void CAM_fn_vTestOppositeCollision(CAM_tdstUpdateCamera *p_stUpdate)
{
    tdstCineinfo *p_stCineinfo = p_stUpdate->p_stCineinfo;
    ubiU16 uwIAFlags;
    ubiS8 cBits, cFlags;
    MTH3D_tdstVector stPos;

    if (p_stCineinfo->eState != 0 && p_stCineinfo->eState != 1)
        return;
    uwIAFlags = p_stUpdate->hWork->uwIAFlags;
    if (uwIAFlags & CAM_C_uwIAFlag_ForceTarget)
        return;
    if (uwIAFlags & CAM_C_uwIAFlag_ForcePosition)
        return;
    if (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02)
        return;
    cBits = p_stUpdate->p_stReport->m_cBitField;
    if (!(cBits & 1) || !(cBits & 2))
        return;
    p_stCineinfo->xCounter1 = 0.0f;
    cFlags = CAM_C_cFindPos_01 | CAM_C_cFindPos_02;
    if (p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_NoVisibility)
        cFlags &= ~CAM_C_cFindPos_01;
    if ((ubiS8)CAM_fn_cFindNewGoodIdealPos(p_stUpdate, &stPos, cFlags))
        CAM_fn_vMakeAsNewIdealPosition(p_stUpdate, &stPos);
    else
        CAM_fn_vForceFailureVisibility(p_stUpdate);
}

#define CAM_C_ucNoChannel 255

/* Super-objet d'un canal d'animation de l'acteur (NULL s'il n'a pas de canaux) */
static HIE_tdstSuperObject *CAM_fn_hGetChannelSuperObject(HIE_tdstSuperObject *hPerso, ubiU8 ucChannel)
{
    tdstAChannel *d_stChannels = M_hEngineObject(hPerso)->h_3dData->hArrayOfChannels;

    return d_stChannels != NULL ? d_stChannels[ucChannel].hSuperObject : NULL;
}

/* 0x8b6c0 : axes de l'acteur visé (ou de son canal) : p_stSight = -(axe Y de sa matrice globale),
 * p_stUp (facultatif) = axe Z */
void CAM_fn_vGetPersoSightAxis(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stSight, MTH3D_tdstVector *p_stUp)
{
    HIE_tdstSuperObject *hTarget = p_stUpdate->hWork->hSuperObjectTargeted;
    MTH3D_tdstVector stFirst, stSecond, stX, stZ;
    ubiU8 ucChannel;

    fn_vGetPersoSightAxisSystem(p_stUpdate->p_stCineinfo, p_stSight, &stFirst, &stSecond);
    ucChannel = (ubiU8)p_stUpdate->hWork->cChannel;
    if (ucChannel != CAM_C_ucNoChannel)
        hTarget = CAM_fn_hGetChannelSuperObject(hTarget, ucChannel);
    MAT_fn_vGetRotationVectors((MAT_tdstTransformation *)hTarget->hGlobalMatrix, &stX, p_stSight, &stZ);
    if (p_stUp != NULL)
        CAM_fn_vCopyVectorBits(p_stUp, &stZ);
    CAM_fn_vNegateVectorBits(p_stSight);
}

/* 0x8f1e0 : le segment de p_stA à p_stB touche-t-il un acteur du secteur qui fait obstacle à la caméra
 * (même priorité de collision que la caméra, ou marqué comme obstacle) ? */
ubiS8 CAM_fn_cSendSegmentInDynamicWorld(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, HIE_tdstSuperObject *hSector,
                                        HIE_tdstSuperObject *hCamera, tdstCineinfo *p_stCineinfo)
{
    ubiU8 ucPriority = CS_fn_ucGetCharacterPriority(M_hEngineObject(hCamera)->h_CollSet);
    MTH3D_tdstVector stVector;
    SECT_tdstListOfSOCharacters *p_stNode;

    (void)p_stCineinfo;
    stVector.xX = p_stB->xX - p_stA->xX;
    stVector.xY = p_stB->xY - p_stA->xY;
    stVector.xZ = p_stB->xZ - p_stA->xZ;
    for (p_stNode = SECT_M_Sector(hSector)->stListOfCharacters.hFirstElement; p_stNode != NULL;
         p_stNode = p_stNode->hNextBrother) {
        HIE_tdstSuperObject *hCharacter = p_stNode->hPointerOfCharacter;
        tdstEngineObject *p_stObject = M_hEngineObject(hCharacter);
        tdstCollSet *p_stCollSet = p_stObject->h_CollSet;
        tdstStandardGame *p_stStdGame = p_stObject->h_StandardGame;
        ACP_tdxBool bObstacle = 0;

        if (p_stCollSet != NULL && CS_fn_ucGetCharacterPriority(p_stCollSet) == ucPriority)
            bObstacle = 1;
        else if (p_stStdGame != NULL && (p_stStdGame->ulCustomBits & CAM_C_ulCustomBitCameraObstacle))
            bObstacle = 1;
        if (bObstacle && hCharacter->lNumberOfElements != 0
            && HIE_bDetectIntersectSegmentWithSuperObject(p_stA, &stVector, hCharacter))
            return 1;
    }
    return 0;
}

/* ======== Fonctions de l'IA (suite) ======== */

/* 0x7d540 : coordonnées dans le viewport de la caméra d'un point du monde */
tdstNodeInterpret *CAM_fn_p_GetViewportCoordinates(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                   tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetFunctionPerso(hSO, p_stNode));
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    MTH3D_tdstVector stPoint, stResult;

    stPoint = stParam.uParam.stVector;
    fn_vGetViewportCoordinates(&stResult, &stPoint,
                               &GAM_g_stEngineStructure.a_stViewportAttributes[p_stCineinfo->hCurrent->eTypeOfViewport]);
    CAM_fn_vCopyVectorBits(&p_stParam->uParam.stVector, &stResult);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNext;
}

/* Jeu de paramètres désigné par lWhich : 1 = en vigueur (travail ou courant), -1 = initial, autre = visibilité
 * (si elle est en vigueur) ou courant */
static tdstInternalStructurCineinfo *CAM_fn_p_stSelectInternal(tdstCineinfo *p_stCineinfo, ubiS32 lWhich)
{
    if (lWhich == 1)
        return (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_Work) ? p_stCineinfo->hWork : p_stCineinfo->hCurrent;
    if (lWhich == -1)
        return p_stCineinfo->hInit;
    return (p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility) ? p_stCineinfo->hVisibility
                                                                       : p_stCineinfo->hCurrent;
}

/* 0x7e1f0 : viewport de la caméra (paramètre : jeu de paramètres, voir CAM_fn_p_stSelectInternal) */
tdstNodeInterpret *CAM_fn_p_stGetTypeOfViewport(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam)
{
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetFunctionPerso(hSO, p_stNode));
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    tdstInternalStructurCineinfo *p_stInternal = CAM_fn_p_stSelectInternal(p_stCineinfo, p_stParam->uParam.lValue);

    CAM_fn_vSetIntegerResult(p_stParam, p_stInternal->eTypeOfViewport);
    return p_stNext;
}

/* Objet moteur d'un super-objet acteur (NULL sinon) */
static tdstEngineObject *CAM_fn_p_stGetActorObject(HIE_tdstSuperObject *hSO)
{
    if (hSO == NULL || hSO->ulTypeOfLinkedObject != HIE_C_ulActor)
        return NULL;
    return M_hEngineObject(hSO);
}

/* 0x7e350 : acteur visé par la caméra (paramètre : jeu de paramètres) */
tdstNodeInterpret *CAM_fn_p_stGetTargetedSuperObject(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                     tdstGetSetParam *p_stParam)
{
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetFunctionPerso(hSO, p_stNode));
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    tdstInternalStructurCineinfo *p_stInternal = CAM_fn_p_stSelectInternal(p_stCineinfo, p_stParam->uParam.lValue);

    p_stParam->uParam.lValue = (ubiS32)CAM_fn_p_stGetActorObject(p_stInternal->hSuperObjectTargeted);
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNext;
}

/* 0x808e0 : change le canal visé (paramètres : mode, comment, canal). Comment : 0 = aucun canal (-1),
 * -1 = canal initial, > 0 = canal donné. Mode 1 : paramètres de travail seulement. */
tdstNodeInterpret *CAM_fn_p_stChangeChannel(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    tdstInternalStructurCineinfo *p_stTarget;
    ubiS32 lMode, lHow;
    char cChannel;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lHow = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    cChannel = (char)(ubiS8)stParam.uParam.lValue;
    if (lMode == 1) {
        CAM_fn_vSetCineinfoWorkFromCurrent(p_stCineinfo);
        p_stTarget = p_stCineinfo->hWork;
    } else {
        p_stTarget = p_stCineinfo->hCurrent;
    }
    if (lHow == 0)
        cChannel = (char)-1;
    else if (lHow == -1)
        cChannel = p_stCineinfo->hInit->cChannel;
    p_stTarget->cChannel = cChannel;
    if (lMode != 1) {
        p_stCineinfo->hVisibility->cChannel = cChannel;
        p_stCineinfo->hWork->cChannel = cChannel;
    }
    return p_stNode;
}

/* 0x7ddf0 : cible que calculerait la caméra pour son acteur visé (calcul sur une copie des paramètres de
 * travail, cible dynamique interdite le temps du calcul). Sans acteur visé, l'original lit le vecteur à
 * l'adresse 0 : reproduit. */
tdstNodeInterpret *CAM_fn_p_stComputeTargetWithTgtPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                        tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetFunctionPerso(hSO, p_stNode);
    CAM_tdstUpdateCamera stUpdate;
    ubiU16 uwSavedFlags;

    CAM_fn_vSetCineinfoWorkFromCurrent(CAM_M_hCineinfo(hCamera));
    CAM_fn_vInitCameraStructure(hCamera, &stUpdate);
    if (stUpdate.hCurrent->hSuperObjectTargeted == NULL) {
        CAM_fn_vCopyVectorBits(&p_stParam->uParam.stVector, (MTH3D_tdstVector *)stUpdate.hCurrent->hSuperObjectTargeted);
        p_stParam->eType = AI_C_eGetSetTypeVector;
        return p_stNode;
    }
    uwSavedFlags = stUpdate.hWork->uwIAFlags;
    stUpdate.hWork->uwIAFlags = uwSavedFlags | CAM_C_uwIAFlag_NoDynamicTarget;
    stUpdate.hWork->uwIAFlags &= ~CAM_C_uwIAFlag_ForceTarget;
    CAM_fn_vComputeReferencePoint(&stUpdate);
    CAM_fn_vComputeTarget(&stUpdate);
    stUpdate.hWork->uwIAFlags = uwSavedFlags;
    CAM_fn_vCopyVectorBits(&p_stParam->uParam.stVector, &stUpdate.stTarget);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* Identifiants de CAM_fn_p_stGetCameraOfViewport */
#define CAM_C_eFuncGetCameraOfViewport 404    /* viewport en paramètre */
#define CAM_C_eFuncGetMainCamera 405          /* viewport 0 */
#define CAM_C_uwAIErrUnknownFunction 39

/* Acteur caméra d'un viewport (NULL si pas de caméra, ou si ce n'est pas un acteur) */
static tdstEngineObject *CAM_fn_p_stGetViewportCameraObject(ubiS32 lViewport)
{
    if (CAM_fn_hGetActiveCamera(lViewport) == NULL)
        return NULL;
    if (CAM_fn_hGetActiveCamera(lViewport)->ulTypeOfLinkedObject != HIE_C_ulActor)
        return NULL;
    return M_hEngineObject(CAM_fn_hGetActiveCamera(lViewport));
}

/* 0x7df70 : caméra d'un viewport (404 : viewport en paramètre ; 405 : viewport 0) */
tdstNodeInterpret *CAM_fn_p_stGetCameraOfViewport(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                  tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;

    if (eFuncId == CAM_C_eFuncGetMainCamera) {
        p_stParam->uParam.lValue = (ubiS32)CAM_fn_p_stGetViewportCameraObject(0);
    } else if (eFuncId == CAM_C_eFuncGetCameraOfViewport) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        p_stParam->uParam.lValue = (ubiS32)CAM_fn_p_stGetViewportCameraObject(p_stParam->uParam.lValue);
    } else {
        fn_vOnAIErm_M_UpdateLastError(CAM_C_uwAIErrUnknownFunction, NULL);
        return p_stNode;
    }
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNode;
}

/* Identifiants de CAM_fn_p_stChangeVectorParameter */
#define CAM_C_eProcChangeShiftTarget 570
#define CAM_C_eProcChangeShiftPos 571

/* 0x81190 : change le décalage de cible (570) ou de position (571) ; paramètres : mode, comment, vecteur */
tdstNodeInterpret *CAM_fn_p_stChangeVectorParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    ubiS32 lMode, lHow;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lHow = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (eProcId == CAM_C_eProcChangeShiftTarget)
        CAM_fn_vChangeAVectorParameter(p_stCineinfo, &p_stCineinfo->hInit->stShiftTarget,
                                       &p_stCineinfo->hCurrent->stShiftTarget, &p_stCineinfo->hVisibility->stShiftTarget,
                                       &p_stCineinfo->hWork->stShiftTarget, lMode, lHow, &stParam.uParam.stVector);
    else if (eProcId == CAM_C_eProcChangeShiftPos)
        CAM_fn_vChangeAVectorParameter(p_stCineinfo, &p_stCineinfo->hInit->stShiftPos,
                                       &p_stCineinfo->hCurrent->stShiftPos, &p_stCineinfo->hVisibility->stShiftPos,
                                       &p_stCineinfo->hWork->stShiftPos, lMode, lHow, &stParam.uParam.stVector);
    return p_stNode;
}

/* 0x80c00 : change l'acteur visé (paramètres : mode, comment, acteur). Comment : 0 = aucun, -1 = acteur
 * initial, > 0 = acteur donné. Mode 1 : paramètres de travail seulement. */
tdstNodeInterpret *CAM_fn_p_stChangeTgtPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    tdstInternalStructurCineinfo *p_stTarget;
    HIE_tdstSuperObject *hTargeted;
    ubiS32 lMode, lHow;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lHow = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hTargeted = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.lValue)->h_StandardGame);
    if (lMode == 1) {
        CAM_fn_vSetCineinfoWorkFromCurrent(p_stCineinfo);
        p_stTarget = p_stCineinfo->hWork;
    } else {
        p_stTarget = p_stCineinfo->hCurrent;
    }
    if (lHow == 0)
        hTargeted = NULL;
    else if (lHow == -1)
        hTargeted = p_stCineinfo->hInit->hSuperObjectTargeted;
    p_stTarget->hSuperObjectTargeted = hTargeted;
    if (lMode != 1) {
        p_stCineinfo->hVisibility->hSuperObjectTargeted = hTargeted;
        p_stCineinfo->hWork->hSuperObjectTargeted = hTargeted;
    }
    CAM_fn_vUpdateTargetPosition(p_stCineinfo);
    return p_stNode;
}

/* ======== Liste des caméras, gestion par trame ======== */

/* 0x17f740 : ajoute la caméra en fin de la liste des caméras du moteur. (L'original isole d'abord le maillon,
 * qu'il vient de remettre à zéro : sans effet, omis.) */
void CAM_fn_vSetCameraInList(HIE_tdstSuperObject *hCamera)
{
    tdstNodeCameraList *p_stList = &GAM_g_stEngineStructure.stCameraList;
    tdstNodeCamera *p_stNode = HMU_fn_p_vMalloc(sizeof(tdstNodeCamera), 0);

    p_stNode->hCamera = hCamera;
    p_stNode->hNextBrother = NULL;
    p_stNode->hPrevBrother = NULL;
    p_stNode->hFather = NULL;
    p_stNode->hPrevBrother = p_stList->hLastElement;
    p_stNode->hFather = p_stList;
    if (p_stList->hFirstElement == NULL)
        p_stList->hFirstElement = p_stNode;
    else
        p_stList->hLastElement->hNextBrother = p_stNode;
    p_stList->hLastElement = p_stNode;
    p_stList->lNumberOfElements++;
}

#define CAM_C_uwEngineModeNoCameras 2

/* 0x1ba4e0 : traite la hiérarchie de chaque caméra active (ou dotée d'un viewport), puis met à jour les
 * viewports valides 3 … 0 */
void CAM_fn_vCameraManagement(void)
{
    tdstNodeCamera *p_stNode;
    ubiS32 lViewport;

    if (CAM_g_uwEngineMode != CAM_C_uwEngineModeNoCameras) {
        for (p_stNode = GAM_g_stEngineStructure.stCameraList.hFirstElement; p_stNode != NULL;
             p_stNode = p_stNode->hNextBrother) {
            HIE_tdstSuperObject *hCamera = p_stNode->hCamera;
            tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(hCamera);
            tdstInternalStructurCineinfo *p_stInternal =
                (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_Work) ? p_stCineinfo->hWork : p_stCineinfo->hCurrent;

            if (!p_stInternal->bIsActive && p_stInternal->eTypeOfViewport == CAM_C_lTypeOfViewportInvalid)
                continue;
            fn_vTreatCameraHierarchy(hCamera, p_stInternal->eTypeOfViewport != CAM_C_lTypeOfViewportInvalid);
        }
    }
    for (lViewport = 3; lViewport >= 0; lViewport--) {
        if (CAM_fn_p_stGetViewport(lViewport)->bValid)
            CAM_fn_vActualizeAViewport(lViewport);
    }
}

/* ======== Transparence des objets masquants ======== */

#define CAM_C_xOpaqueLevel 255.0f
#define CAM_C_lDrawMaskTransparencyBit 0x8   /* bit de lDrawModeMask retiré pour rendre l'objet transparent */

/* 0x17ecb0 : fait évoluer la transparence des objets masquants (vers fTransparency s'ils masquent encore,
 * vers l'opacité sinon) et l'applique. Un objet redevenu opaque est retiré, et le traitement s'arrête là. */
void CAM_fn_vApplyTransparencyOnSuperObject(tdstCineinfo *p_stCineinfo)
{
    tdstTransparentSuperObjectForCamera *p_stItem = p_stCineinfo->a10_stTransparentSuperObjectForCamera;
    tdstTransparentSuperObjectForCamera *p_stEnd = p_stItem + p_stCineinfo->xNumberOfTransparentSuperObjectForCamera;
    MTH_tdxReal xStep = (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime * p_stCineinfo->fTransparencySpeed;

    for (; p_stItem < p_stEnd; p_stItem++) {
        HIE_tdstSuperObject *hSO;
        MTH_tdxReal xLevel;

        if (p_stItem->hSuperObject == NULL)
            continue;
        if (p_stItem->bIncrease) {
            MTH_tdxReal xTarget = p_stCineinfo->fTransparency;

            xLevel = p_stItem->fCurrentTransparencyLevel - xStep;
            p_stItem->fCurrentTransparencyLevel = (xTarget - xLevel >= 0.0f) ? xTarget : xLevel;   /* fsel */
        } else {
            xLevel = p_stItem->fCurrentTransparencyLevel + xStep;
            if (!(xLevel < CAM_C_xOpaqueLevel))
                xLevel = CAM_C_xOpaqueLevel;
            p_stItem->fCurrentTransparencyLevel = xLevel;
            if (!(xLevel < CAM_C_xOpaqueLevel)) {
                p_stItem->hSuperObject = NULL;
                return;
            }
        }
        hSO = p_stItem->hSuperObject;
        p_stItem->lInitialDrawMask = hSO->lDrawModeMask;
        p_stItem->fInitialTransparenceLevel = p_stItem->hSuperObject->fTransparenceLevel;
        p_stItem->hSuperObject->lDrawModeMask &= ~CAM_C_lDrawMaskTransparencyBit;
        p_stItem->hSuperObject->fTransparenceLevel = p_stItem->fCurrentTransparencyLevel;
    }
}

/* ======== Mise à jour d'une caméra (suite) ======== */

/* 0x8cc70 : fait de p_stPos la nouvelle position idéale : angles et distances courants recalculés pour elle
 * et recopiés dans les paramètres de travail, position de déplacement recalculée, échec mémorisé */
void CAM_fn_vMakeAsNewIdealPosition(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos)
{
    p_stUpdate->p_stCineinfo->cLastCutAngleSens = CAM_C_cCutAngleNone;
    CAM_fn_vSetCineinfoVisibilityFromCurrent(p_stUpdate->p_stCineinfo);
    CAM_fn_vComputeCineinfoCurrentForAPosition(p_stUpdate, p_stPos);
    p_stUpdate->p_stCineinfo->eState = CAM_C_lStateNewIdealPos;
    p_stUpdate->p_stCineinfo->ucPerIAFlags |= CAM_C_ucPerIAFlag_NewIdealPos;
    p_stUpdate->hWork->xAngleAlpha = p_stUpdate->hCurrent->xAngleAlpha;
    p_stUpdate->hWork->xAngleTheta = p_stUpdate->hCurrent->xAngleTheta;
    p_stUpdate->hWork->xDistMin = p_stUpdate->hCurrent->xDistMin;
    p_stUpdate->hWork->xDistMax = p_stUpdate->hCurrent->xDistMax;
    CAM_fn_vComputeMovePos(p_stUpdate);
    R3_CopyWord(&p_stUpdate->p_stCineinfo->stLastFailedOrigin.xX, &p_stUpdate->stCameraPos.xX);
    R3_CopyWord(&p_stUpdate->p_stCineinfo->stLastFailedOrigin.xY, &p_stUpdate->stCameraPos.xY);
    R3_CopyWord(&p_stUpdate->p_stCineinfo->stLastFailedOrigin.xZ, &p_stUpdate->stCameraPos.xZ);
    R3_CopyWord(&p_stUpdate->p_stCineinfo->stLastFailedWanted.xX, &p_stPos->xX);
    R3_CopyWord(&p_stUpdate->p_stCineinfo->stLastFailedWanted.xY, &p_stPos->xY);
    R3_CopyWord(&p_stUpdate->p_stCineinfo->stLastFailedWanted.xZ, &p_stPos->xZ);
}

/* 0x7c530 : angles alpha et theta de la caméra entre deux vecteurs, bornés autour des angles voulus (avec les
 * décalages d'angle s'ils s'appliquent) ; bAlphaBounded indique si alpha a été borné */
void CAM_fn_vComputeCameraAxisAngles(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                     MTH_tdxReal *p_xAlpha, MTH_tdxReal *p_xTheta)
{
    MTH_tdxReal xShiftAlpha, xShiftTheta, xWantedTheta, xUnused;

    CAM_fn_vComputeAnglesBetweenTwoVectors(p_stUpdate->hWork, p_stA, p_stB, p_xAlpha, p_xTheta, &p_stUpdate->stRefAxisZ);
    if ((p_stUpdate->p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_NewIdealPos)
        || (p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_NoShiftUntilPosReached)) {
        xShiftAlpha = xShiftTheta = 0.0f;
    } else {
        xShiftAlpha = p_stUpdate->hWork->xAngleShiftAlpha;
        xShiftTheta = p_stUpdate->hWork->xAngleShiftTheta;
    }
    p_stUpdate->bAlphaBounded = 0;
    CAM_fn_vBoundAngleWithTolerance(p_stUpdate, p_xAlpha, &p_stUpdate->xBoundedAlpha, &p_stUpdate->xAlphaGap,
                                    p_stUpdate->hWork->xAngleAlpha, xShiftAlpha);
    if (!(*p_xAlpha == p_stUpdate->xBoundedAlpha))
        p_stUpdate->bAlphaBounded = 1;
    if (p_stUpdate->p_stCineinfo->eState == CAM_C_lStateNewIdealPos)
        xWantedTheta = p_stUpdate->hCurrent->xAngleTheta;
    else
        xWantedTheta = p_stUpdate->hWork->xAngleTheta;
    CAM_fn_vBoundAngleWithTolerance(p_stUpdate, p_xTheta, &xUnused, &xUnused, xWantedTheta, xShiftTheta);
}

/* ======== Angles et moyennes ======== */

#define CAM_C_xPiOver2 1.5707963705062866f     /* 0x3fc90fdb */

/* 0x8b910 : angles horizontal (alpha) et vertical (theta) de B vu de A, ramenés dans [0, 2π[ ; un theta au-delà
 * de ±π/2 est replié (π - theta ou -π - theta) */
void CAM_fn_vComputeAnglesBetweenTwoVectors(tdstInternalStructurCineinfo *p_stInternal, MTH3D_tdstVector *p_stA,
                                            MTH3D_tdstVector *p_stB, MTH_tdxReal *p_xAlpha, MTH_tdxReal *p_xTheta,
                                            MTH3D_tdstVector *p_stRefAxisZ)
{
    MTH_tdxReal xTheta;

    (void)p_stInternal;
    *p_xAlpha = (MTH_tdxReal)CAM_fn_xComputeHorizontalAngle(p_stA, p_stB, p_stRefAxisZ);
    xTheta = (MTH_tdxReal)CAM_fn_xComputeVerticalAngle(p_stA, p_stB, p_stRefAxisZ);
    *p_xTheta = xTheta;
    if (R3_BitsFloat(R3_FloatBits(xTheta) & 0x7FFFFFFFu) > CAM_C_xPiOver2) {
        if (xTheta > CAM_C_xZero)
            *p_xTheta = CAM_C_xPi - xTheta;
        else
            *p_xTheta = R3_BitsFloat(R3_FloatBits(CAM_C_xPi) ^ 0x80000000u) - xTheta;
    }
    *p_xAlpha = CAM_fn_xSetAngleInInterval02Pi(*p_xAlpha);
    *p_xTheta = CAM_fn_xSetAngleInInterval02Pi(*p_xTheta);
}

/* 0x7ca80 : point de référence = position de l'acteur visé ; avec un second acteur visé, points
 * interpolés entre les deux selon xApexRatio */
void CAM_fn_vComputeReferencePoint(CAM_tdstUpdateCamera *p_stUpdate)
{
    HIE_tdstSuperObject *hSecond;
    MTH3D_tdstVector stA, stB;

    if (p_stUpdate->hWork->hSecondSuperObjectTargeted != NULL)
        p_stUpdate->hWork->uwIAFlags |= CAM_C_uwIAFlag_NoAverageMoveTgtPerso;
    CAM_fn_vComputeTargetedPersoPos(p_stUpdate, p_stUpdate->hWork->hSuperObjectTargeted, &p_stUpdate->stReferencePoint,
                                    &p_stUpdate->stReferenceRealPoint);
    hSecond = p_stUpdate->hWork->hSecondSuperObjectTargeted;
    if (hSecond == NULL)
        return;
    CAM_fn_vComputeTargetedPersoPos(p_stUpdate, hSecond, &p_stUpdate->stSecondPoint, &p_stUpdate->stSecondRealPoint);
    stA = p_stUpdate->stReferencePoint;
    stB = p_stUpdate->stSecondPoint;
    p_stUpdate->stReferencePoint.xX = R3_FMA(p_stUpdate->p_stCineinfo->xApexRatio, stB.xX - stA.xX, stA.xX);
    p_stUpdate->stReferencePoint.xY = R3_FMA(p_stUpdate->p_stCineinfo->xApexRatio, stB.xY - stA.xY, stA.xY);
    p_stUpdate->stReferencePoint.xZ = R3_FMA(p_stUpdate->p_stCineinfo->xApexRatio, stB.xZ - stA.xZ, stA.xZ);
    stA = p_stUpdate->stReferenceRealPoint;
    stB = p_stUpdate->stSecondRealPoint;
    p_stUpdate->stReferenceRealPoint.xX = R3_FMA(p_stUpdate->p_stCineinfo->xApexRatio, stB.xX - stA.xX, stA.xX);
    p_stUpdate->stReferenceRealPoint.xY = R3_FMA(p_stUpdate->p_stCineinfo->xApexRatio, stB.xY - stA.xY, stA.xY);
    p_stUpdate->stReferenceRealPoint.xZ = R3_FMA(p_stUpdate->p_stCineinfo->xApexRatio, stB.xZ - stA.xZ, stA.xZ);
}

/* Moyenne des vecteurs mémorisés, pondérée par leur durée, sur les plus récents jusqu'à une durée totale
 * xMaxTime (les vecteurs nuls et les durées nulles sont ignorés) */
static void CAM_fn_vAverageVectors(tdstCineinfo *p_stCineinfo, MTH3D_tdstVector *a_stVectors, MTH_tdxReal xMaxTime,
                                   MTH3D_tdstVector *p_stResult)
{
    MTH_tdxReal xTotal = 0.0f;
    MTH3D_tdstVector stVector, stSum;
    ubiS32 i;

    fn_vInitAveragePositionDatasIfNecessary(p_stCineinfo);
    p_stResult->xX = 0.0f;
    p_stResult->xY = 0.0f;
    p_stResult->xZ = 0.0f;
    for (i = 0; i < CAM_C_lNbAveragePositions; i++) {
        MTH_tdxReal xTime = p_stCineinfo->AveragePosition.a_CheckedTime[i];
        MTH3D_tdstVector *p_stVector = &a_stVectors[i];

        if (xTime == 0.0f)
            continue;
        if ((R3_FloatBits(p_stVector->xX) & 0x7FFFFFFFu) == 0 && (R3_FloatBits(p_stVector->xY) & 0x7FFFFFFFu) == 0
            && (R3_FloatBits(p_stVector->xZ) & 0x7FFFFFFFu) == 0)
            continue;
        xTotal = xTotal + xTime;
        /* tout est lu avant d'écrire (le résultat peut recouvrir les vecteurs mémorisés) */
        stVector = *p_stVector;
        stSum = *p_stResult;
        stSum.xX = R3_FMA(xTime, stVector.xX, stSum.xX);
        stSum.xY = R3_FMA(xTime, stVector.xY, stSum.xY);
        stSum.xZ = R3_FMA(xTime, stVector.xZ, stSum.xZ);
        *p_stResult = stSum;
        if (!(xTotal < xMaxTime))
            break;
    }
    if (xTotal == 0.0f)
        return;
    stSum = *p_stResult;
    stSum.xX = stSum.xX / xTotal;
    stSum.xY = stSum.xY / xTotal;
    stSum.xZ = stSum.xZ / xTotal;
    *p_stResult = stSum;
}

/* 0x17efa0 : position moyenne récente de l'acteur visé */
void CAM_fn_vAveragePosition(tdstCineinfo *p_stCineinfo, MTH_tdxReal xMaxTime, MTH3D_tdstVector *p_stResult)
{
    CAM_fn_vAverageVectors(p_stCineinfo, p_stCineinfo->AveragePosition.a_CheckedPos, xMaxTime, p_stResult);
}

/* 0x17f130 : vitesse moyenne récente de l'acteur visé */
void CAM_fn_vAverageSpeed(tdstCineinfo *p_stCineinfo, MTH_tdxReal xMaxTime, MTH3D_tdstVector *p_stResult)
{
    CAM_fn_vAverageVectors(p_stCineinfo, p_stCineinfo->AveragePosition.a_CheckedSpeed, xMaxTime, p_stResult);
}

/* 0x81300 : change un paramètre vectoriel de la caméra (comme CAM_fn_vChangeARealParameter) */
void CAM_fn_vChangeAVectorParameter(tdstCineinfo *p_stCineinfo, MTH3D_tdstVector *p_stInit, MTH3D_tdstVector *p_stCurrent,
                                    MTH3D_tdstVector *p_stVisibility, MTH3D_tdstVector *p_stWork, ubiS32 lMode,
                                    ubiS32 lHow, MTH3D_tdstVector *p_stValue)
{
    MTH3D_tdstVector *p_stTarget = p_stCurrent;
    MTH3D_tdstVector stNew;

    stNew.xX = 0.0f;
    stNew.xY = 0.0f;
    stNew.xZ = 0.0f;
    if (lMode == 1) {
        CAM_fn_vSetCineinfoWorkFromCurrent(p_stCineinfo);
        p_stTarget = p_stWork;
    }
    switch (lHow) {
    case CAM_C_lChangeRestoreInit:
        CAM_fn_vCopyVectorBits(&stNew, p_stInit);
        break;
    case CAM_C_lChangeAdd: {
        MTH3D_tdstVector *p_stBase = (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_Work) ? p_stWork : p_stTarget;

        stNew.xX = p_stBase->xX + p_stValue->xX;
        stNew.xY = p_stBase->xY + p_stValue->xY;
        stNew.xZ = p_stBase->xZ + p_stValue->xZ;
        break;
    }
    case CAM_C_lChangeSet:
        CAM_fn_vCopyVectorBits(&stNew, p_stValue);
        break;
    }
    CAM_fn_vCopyVectorBits(p_stTarget, &stNew);
    if (lMode != 1) {
        CAM_fn_vCopyVectorBits(p_stVisibility, &stNew);
        CAM_fn_vCopyVectorBits(p_stWork, &stNew);
    }
}

/* ======== Initialisation (suite) ======== */

#define CAM_C_uwErrNoCameraSuperObject 16
#define CAM_C_eObjectTreeInitFirstLoad 1       /* (supposé) */
#define CAM_C_eObjectTreeInitLast 5

/* 0x17fdb0 : initialisation des informations de caméra d'un acteur. Premier chargement : la caméra entre dans
 * la liste des caméras. Puis, pour les modes 1 … 5, elle vise le personnage principal et est réinitialisée. */
void CAM_fn_vCineinfoInit(tdstEngineObject *p_stObject, ubiS32 eInit)
{
    tdstCineinfo *p_stCineinfo;

    if (p_stObject == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoEngineObject);
    p_stCineinfo = p_stObject->h_Cineinfo;
    if (p_stCineinfo == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoCineinfo);
    if (eInit == CAM_C_eObjectTreeInitFirstLoad) {
        HIE_tdstSuperObject *hCamera = fn_h_StandardGameGetSuperObject(p_stObject->h_StandardGame);

        if (hCamera == NULL)
            CAM_fn_vReportError(CAM_C_uwErrNoCameraSuperObject);
        CAM_fn_vSetCameraInList(hCamera);
    } else if (eInit < CAM_C_eObjectTreeInitFirstLoad || eInit > CAM_C_eObjectTreeInitLast) {
        return;
    }
    p_stCineinfo->hInit->hSuperObjectTargeted = MC_fn_hGetCharacterInMainCharacterNode(MC_fn_hGetFirstMainCharNode());
    CAM_fn_vInitCompleteCineinfo(p_stCineinfo);
}

/* ======== Fonctions de l'IA (suite) ======== */

/* 0x80a40 : change le second acteur visé (paramètres : mode, comment, acteur, rapport d'apex). Défaut de
 * l'original conservé : « -1 » reprend le premier acteur visé initial, pas le second. */
tdstNodeInterpret *CAM_fn_p_stChangeSecondTgtPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    tdstInternalStructurCineinfo *p_stTarget;
    HIE_tdstSuperObject *hTargeted;
    ubiS32 lMode, lHow;
    ubiU32 ulApexRatio;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lHow = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hTargeted = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.lValue)->h_StandardGame);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    R3_CopyWord(&ulApexRatio, &stParam.uParam.xValue);
    if (p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility) {
        CAM_fn_vSetCineinfoCurrentFromVisibility(p_stCineinfo);
        if (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_Work)
            CAM_fn_vSetCineinfoWorkFromVisibility(p_stCineinfo);
    }
    if (lMode == 1) {
        CAM_fn_vSetCineinfoWorkFromCurrent(p_stCineinfo);
        p_stTarget = p_stCineinfo->hWork;
    } else {
        p_stTarget = p_stCineinfo->hCurrent;
    }
    if (lHow == 0)
        hTargeted = NULL;
    else if (lHow == -1)
        hTargeted = p_stCineinfo->hInit->hSuperObjectTargeted;   /* sic */
    p_stTarget->hSecondSuperObjectTargeted = hTargeted;
    if (lMode != 1) {
        p_stCineinfo->hVisibility->hSecondSuperObjectTargeted = hTargeted;
        p_stCineinfo->hWork->hSecondSuperObjectTargeted = hTargeted;
    }
    R3_CopyWord(&p_stCineinfo->xApexRatio, &ulApexRatio);
    return p_stNode;
}

/* 0x80600 : associe une caméra à un viewport (paramètres : viewport 0 … 2, mode, acteur caméra). La nouvelle
 * caméra est activée sur ce viewport ; l'ancienne (sauf la caméra protégée) perd son viewport et, en mode 1,
 * est désactivée. */
tdstNodeInterpret *CAM_fn_p_stAssociateViewport(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    HIE_tdstSuperObject *hNewCamera, *hOldCamera;
    tdstCineinfo *p_stNewCineinfo = NULL, *p_stOldCineinfo = NULL;
    ubiS32 lViewport, lMode;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lViewport = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hNewCamera = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.lValue)->h_StandardGame);
    hOldCamera = CAM_fn_hGetActiveCamera(lViewport);
    if (hNewCamera == hOldCamera)
        return p_stNode;
    if (lViewport > 2 || lViewport == -1)
        return p_stNode;
    if (hNewCamera != NULL)
        p_stNewCineinfo = CAM_M_hCineinfo(hNewCamera);
    if (hOldCamera != NULL)
        p_stOldCineinfo = CAM_M_hCineinfo(hOldCamera);
    if (hNewCamera != NULL) {
        CAM_fn_vActivateCamera(p_stNewCineinfo, 0, 1);
        p_stNewCineinfo->hWork->eTypeOfViewport = lViewport;
        CAM_fn_vAssignCameraToAViewport(lViewport, hNewCamera);
        p_stNewCineinfo->hCurrent->eTypeOfViewport = lViewport;
        p_stNewCineinfo->hVisibility->eTypeOfViewport = lViewport;
        GAM_fn_vChangeCharacterForMicro(hNewCamera);
    }
    if (hOldCamera != NULL && GAM_g_stEngineStructure.hDebugCamera != hOldCamera) {
        if (lMode == 1)
            CAM_fn_vActivateCamera(p_stOldCineinfo, 0, 0);
        p_stOldCineinfo->hCurrent->eTypeOfViewport = CAM_C_lTypeOfViewportInvalid;
        p_stOldCineinfo->hVisibility->eTypeOfViewport = CAM_C_lTypeOfViewportInvalid;
        p_stOldCineinfo->hWork->eTypeOfViewport = CAM_C_lTypeOfViewportInvalid;
    }
    return p_stNode;
}

/* ======== Mise à jour d'une caméra (suite) ======== */

#define CAM_C_cFindPosBetter (CAM_C_cFindPos_01 | CAM_C_cFindPos_02 | CAM_C_cFindPos_08)
#define CAM_C_cFoundVisibilityPos 1            /* résultat : la position de visibilité convient (supposé) */

/* 0x8c8f0 : passé un délai, cherche une meilleure position idéale */
void CAM_fn_vCheckForABetterPos(CAM_tdstUpdateCamera *p_stUpdate)
{
    MTH3D_tdstVector stPos;
    MTH_tdxReal xDelay;
    ubiS8 cFound;

    p_stUpdate->p_stCineinfo->xCounter1 =
        p_stUpdate->p_stCineinfo->xCounter1 + (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime;
    xDelay = 1000.0f * (MTH_tdxReal)CAM_g_stCameraConstants.swBetterPosDelay * GAM_g_stEngineStructure.xFrameLength;
    if (p_stUpdate->p_stCineinfo->xCounter1 < xDelay)
        return;
    if (CAM_g_stCameraConstants.swFlags & CAM_C_swConstFlag_NoBetterPos)
        return;
    if (!p_stUpdate->p_stCineinfo->bCanDoBestPos)
        return;
    p_stUpdate->p_stCineinfo->xCounter1 = 0.0f;
    cFound = (ubiS8)CAM_fn_cFindNewGoodIdealPos(p_stUpdate, &stPos, CAM_C_cFindPosBetter);
    if (cFound == 0)
        return;
    if (cFound == CAM_C_cFoundVisibilityPos) {
        p_stUpdate->p_stCineinfo->eState = CAM_C_lStateNormal;
        CAM_fn_vSetCineinfoCurrentFromVisibility(p_stUpdate->p_stCineinfo);
        CAM_fn_vSetCineinfoWorkFromVisibility(p_stUpdate->p_stCineinfo);
        p_stUpdate->p_stCineinfo->ucPerIAFlags |= CAM_C_ucPerIAFlag_NewIdealPos;
        p_stUpdate->p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_VisFailure;
        CAM_fn_vComputeMovePosWithDynTheta(p_stUpdate);
    } else {
        CAM_fn_vMakeAsNewIdealPosition(p_stUpdate, &stPos);
        CAM_g_bVisFailureBeforeBetterPos = (p_stUpdate->p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_VisFailure) != 0;
        p_stUpdate->p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_VisFailure;
    }
    p_stUpdate->p_stCineinfo->bCanDoBestPos = 0;
}

/* 0x7c8c0 : cible de la caméra : cible imposée, rien (pas d'acteur visé), point de référence (deux acteurs
 * visés) ou point de référence + décalage de cible tourné selon l'acteur visé (ou son canal) */
void CAM_fn_vComputeTarget(CAM_tdstUpdateCamera *p_stUpdate)
{
    tdstInternalStructurCineinfo *p_stWork = p_stUpdate->hWork;
    HIE_tdstSuperObject *hTarget;
    MTH3D_tdstVector stShift;
    ubiU8 ucChannel;

    if (p_stWork->uwIAFlags & CAM_C_uwIAFlag_ForceTarget) {
        R3_CopyWord(&p_stUpdate->stTarget.xX, &p_stUpdate->p_stCineinfo->stForceTarget.xX);
        R3_CopyWord(&p_stUpdate->stTarget.xY, &p_stUpdate->p_stCineinfo->stForceTarget.xY);
        R3_CopyWord(&p_stUpdate->stTarget.xZ, &p_stUpdate->p_stCineinfo->stForceTarget.xZ);
        return;
    }
    hTarget = p_stWork->hSuperObjectTargeted;
    if (hTarget == NULL) {
        p_stUpdate->stTarget.xX = 0.0f;
        p_stUpdate->stTarget.xY = 0.0f;
        p_stUpdate->stTarget.xZ = 0.0f;
        return;
    }
    if (p_stWork->hSecondSuperObjectTargeted != NULL) {
        CAM_fn_vCopyVectorBits(&p_stUpdate->stTarget, &p_stUpdate->stReferencePoint);
        return;
    }
    ucChannel = (ubiU8)CAM_fn_cCineInfoGetChannel(p_stWork);
    if (ucChannel != CAM_C_ucNoChannel)
        hTarget = CAM_fn_hGetChannelSuperObject(hTarget, ucChannel);
    CAM_fn_vCopyVectorBits(&stShift, &p_stUpdate->hWork->stShiftTarget);
    MAT_fn_vRotateVector(&stShift, (MAT_tdstTransformation *)hTarget->hGlobalMatrix, &stShift);
    /* l'original fait ce calcul deux fois de suite, au même résultat */
    p_stUpdate->stTarget.xX = p_stUpdate->stReferencePoint.xX + stShift.xX;
    p_stUpdate->stTarget.xY = p_stUpdate->stReferencePoint.xY + stShift.xY;
    p_stUpdate->stTarget.xZ = p_stUpdate->stReferencePoint.xZ + stShift.xZ;
}

#define CAM_C_uwDNMFlagsBestPos 0x0005u         /* uwDNMFlags posés après une meilleure position (rôle inconnu) */

/* 0x7f830 : meilleure position. Si la caméra ne peut pas encore la chercher, la position courante devient la
 * position imposée (sans inertie de cible) ; sinon elle est calculée et appliquée immédiatement. */
tdstNodeInterpret *CAM_fn_p_stForceBestPos(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetProcedurePerso(hSO, p_stNode);
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(hCamera);
    CAM_tdstUpdateCamera stUpdate;

    if (!p_stCineinfo->bCanDoBestPos) {
        R3_CopyWord(&p_stCineinfo->stForcePosition.xX,
                    &((MAT_tdstTransformation *)hCamera->hGlobalMatrix)->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&p_stCineinfo->stForcePosition.xY,
                    &((MAT_tdstTransformation *)hCamera->hGlobalMatrix)->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&p_stCineinfo->stForcePosition.xZ,
                    &((MAT_tdstTransformation *)hCamera->hGlobalMatrix)->stTransformMatrix.stCol_3.xZ);
        CAM_fn_vSetResetInternalFlag(p_stCineinfo, &p_stCineinfo->hCurrent->uwIAFlags,
                                     &p_stCineinfo->hVisibility->uwIAFlags, &p_stCineinfo->hWork->uwIAFlags, 1, 1,
                                     CAM_C_uwIAFlag_ForcePosition);
        return p_stNode;
    }
    CAM_fn_vComputeBestPosition(hCamera, &stUpdate);
    if (stUpdate.hCurrent->hSuperObjectTargeted == NULL)
        return p_stNode;
    CAM_fn_vForceFailureVisibility(&stUpdate);
    CAM_fn_vComputeFailureVisibility(&stUpdate);
    stUpdate.hWork->uwDNMFlags |= CAM_C_uwDNMFlagsBestPos;
    if (!fn_bIsTransitionInProgress())
        p_stCineinfo->bCanDoBestPos = 0;
    return p_stNode;
}

/* 0x1bab50 : vide les viewports, puis y replace les caméras actives d'après leurs paramètres initiaux */
void CAM_fn_vReInitCameras(void)
{
    tdstNodeCamera *p_stNode, *p_stNext;
    ubiS32 lViewport;

    for (lViewport = 0; lViewport <= CAM_C_lMaxViewport; lViewport++) {
        tdstViewportManagement *p_stViewport = CAM_fn_p_stGetViewport(lViewport);

        p_stViewport->hTempCamera = NULL;
        p_stViewport->bValid = 0;
    }
    /* le maillon suivant est lu avant de traiter le maillon courant */
    p_stNode = GAM_g_stEngineStructure.stCameraList.hFirstElement;
    p_stNext = p_stNode != NULL ? p_stNode->hNextBrother : NULL;
    while (p_stNode != NULL) {
        HIE_tdstSuperObject *hCamera = p_stNode->hCamera;
        tdstInternalStructurCineinfo *p_stInit = CAM_M_hCineinfo(hCamera)->hInit;

        if (p_stInit->bIsActive && p_stInit->eTypeOfViewport != CAM_C_lTypeOfViewportInvalid) {
            tdstViewportManagement *p_stViewport = CAM_fn_p_stGetViewport(p_stInit->eTypeOfViewport);

            p_stViewport->hCamera = hCamera;
            p_stViewport->bValid = 1;
        }
        p_stNode = p_stNext;
        p_stNext = p_stNext != NULL ? p_stNext->hNextBrother : NULL;
    }
}

/* 0x180340 : libération : ne fait que signaler un objet, des informations de caméra ou des jeux de paramètres
 * absents */
void CAM_fn_vCineinfoFree(tdstEngineObject *p_stObject)
{
    if (p_stObject == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoEngineObject);
    if (p_stObject->h_Cineinfo == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoCineinfo);
    if (p_stObject->h_Cineinfo->hInit == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoCineinfo);
    if (p_stObject->h_Cineinfo->hCurrent == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoCineinfo);
    if (p_stObject->h_Cineinfo->hVisibility == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoCineinfo);
    if (p_stObject->h_Cineinfo->hWork == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoCineinfo);
}

#define CAM_C_xAngleToleranceEpsilon 9.99999974738e-05f   /* 0x38d1b717 */

/* 0x7c6c0 : borne l'angle *p_xAngle dans [xWanted - xTolerance, xWanted + xTolerance] (modulo 2π ; une
 * tolérance d'au moins π laisse l'angle libre). *p_xGap reçoit l'écart signé de l'angle borné à l'angle
 * d'origine ; *p_xBounded l'angle borné, ou l'angle d'origine rapproché de xMaxAngleGap si l'écart est grand.
 * *p_xAngle devient l'angle borné. */
void CAM_fn_vBoundAngleWithTolerance(CAM_tdstUpdateCamera *p_stUpdate, MTH_tdxReal *p_xAngle, MTH_tdxReal *p_xBounded,
                                     MTH_tdxReal *p_xGap, MTH_tdxReal xWanted, MTH_tdxReal xTolerance)
{
    MTH_tdxReal xBound = xWanted, xMin, xMax, xAngle, xGap, xStep;
    ACP_tdxBool bInside;

    (void)p_stUpdate;
    if (!(xTolerance < CAM_C_xPi)) {
        *p_xBounded = *p_xAngle;
        return;
    }
    if (xTolerance > CAM_C_xZero) {
        xTolerance = xTolerance + CAM_C_xAngleToleranceEpsilon;
        xMin = xWanted - xTolerance;
        if (xMin < CAM_C_xZero)
            xMin = xMin + CAM_C_x2Pi;
        xMax = xWanted + xTolerance;
        if (xMax > CAM_C_x2Pi)
            xMax = xMax - CAM_C_x2Pi;
        xAngle = *p_xAngle;
        if (xMax > xMin)
            bInside = !(xAngle < xMin) && !(xAngle > xMax);
        else    /* intervalle à cheval sur 0 */
            bInside = !(xAngle > xMax && xAngle < xMin);
        if (bInside)
            xBound = xAngle;
        else if (CAM_fn_xSetAngleInIntervalPiPi(xAngle - xWanted) > CAM_C_xZero)
            xBound = xMax;
        else
            xBound = xMin;
    }
    xGap = CAM_fn_xSetAngleInIntervalPiPi(xBound - *p_xAngle);
    *p_xGap = xGap;
    xStep = CAM_g_stCameraConstants.xMaxAngleGap;
    if (R3_BitsFloat(R3_FloatBits(xGap) & 0x7FFFFFFFu) < xStep) {
        *p_xBounded = xBound;
    } else {
        if (xGap > CAM_C_xZero)
            *p_xBounded = *p_xAngle + xStep;
        else
            *p_xBounded = *p_xAngle - xStep;
        *p_xBounded = CAM_fn_xSetAngleInInterval02Pi(*p_xBounded);
    }
    *p_xAngle = xBound;
}

/* 0x81750 : mise à jour complète de la caméra pour la trame (mémorisation des mouvements de l'acteur visé,
 * calcul général, envoi à la mécanique) */
tdstNodeInterpret *CAM_fn_p_stUpdatePosition(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetProcedurePerso(hSO, p_stNode);
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(hCamera);
    CAM_tdstUpdateCamera stUpdate;
    DNM_stDynamics *p_stDynamics;
    DNM_tdstReport *p_stReport;
    MTH3D_tdstVector *p_stPos;

    CAM_fn_vSetLightComputation(p_stCineinfo, 0);
    CAM_fn_vSetCineinfoWorkFromCurrent(p_stCineinfo);
    CAM_fn_vInitCameraStructure(hCamera, &stUpdate);
    CAM_fn_vUpdateTargetPosition(p_stCineinfo);
    p_stDynamics = CAM_fn_p_stGetDynamics(stUpdate.hWork->hSuperObjectTargeted);
    if (p_stDynamics == NULL)
        return p_stNode;
    if (!(p_stDynamics->ulEndFlags & DNM_C_ulEndFlagMechanicsLocked))
        MEC_fn_vUpdateSpeed(stUpdate.hWork->hSuperObjectTargeted);
    if (!p_stCineinfo->bCanDoBestPos && (p_stDynamics->ulEndFlags & CAM_C_ulEndFlagCanDoBestPos))
        p_stCineinfo->bCanDoBestPos = 1;
    p_stReport = p_stDynamics->m_pstReport;
    p_stPos = &p_stReport->m_stAbsoluteCurrPosition.m_stLinear;
    if ((R3_FloatBits(p_stPos->xX) & 0x7FFFFFFFu) != 0 || (R3_FloatBits(p_stPos->xY) & 0x7FFFFFFFu) != 0
        || (R3_FloatBits(p_stPos->xZ) & 0x7FFFFFFFu) != 0) {
        CAM_fn_vRemindSpeed(p_stCineinfo, &(p_stDynamics->m_pstReport)->m_stAbsoluteCurrSpeed);
        CAM_fn_vRemindPos(stUpdate.p_stCineinfo, &(p_stDynamics->m_pstReport)->m_stAbsoluteCurrPosition);
        CAM_fn_vRemindTime(stUpdate.p_stCineinfo, (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime / 1000.0f);
    }
    CAM_fn_vUpdateGeneralCamera(&stUpdate);
    CAM_fn_vSendParametersToParsing(&stUpdate);
    p_stCineinfo->ucVolIAFlags = 0;
    return p_stNode;
}

/* Identifiants de CAM_fn_p_stSetForce */
#define CAM_C_eProcSetForceTarget 620
#define CAM_C_eProcSetForcePosition 621
#define CAM_C_eProcSetForceAxis 622

/* 0x7fab0 : impose (ou libère) la cible, la position ou les axes de la caméra. Paramètres : mode, imposer (1),
 * vecteur (et second vecteur pour les axes). Le drapeau correspondant est posé ou retiré. */
tdstNodeInterpret *CAM_fn_p_stSetForce(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    MTH3D_tdstVector stVector;
    ubiS32 lMode, lSet;
    ubiU16 uwFlag = 0;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lSet = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    CAM_fn_vCopyVectorBits(&stVector, &stParam.uParam.stVector);
    switch (eProcId) {
    case CAM_C_eProcSetForceTarget:
        if (lSet == 1)
            CAM_fn_vCopyVectorBits(&p_stCineinfo->stForceTarget, &stParam.uParam.stVector);
        uwFlag = CAM_C_uwIAFlag_ForceTarget;
        break;
    case CAM_C_eProcSetForcePosition:
        if (lSet == 1)
            CAM_fn_vCopyVectorBits(&p_stCineinfo->stForcePosition, &stParam.uParam.stVector);
        uwFlag = CAM_C_uwIAFlag_ForcePosition;
        break;
    case CAM_C_eProcSetForceAxis:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        if (lSet == 1) {
            CAM_fn_vCopyVectorBits(&p_stCineinfo->stForceRefAxisY, &stVector);
            CAM_fn_vCopyVectorBits(&p_stCineinfo->stForceRefAxisZ, &stParam.uParam.stVector);
        }
        uwFlag = CAM_C_uwIAFlag_ForceAxis;
        break;
    }
    CAM_fn_vSetResetInternalFlag(p_stCineinfo, &p_stCineinfo->hCurrent->uwIAFlags, &p_stCineinfo->hVisibility->uwIAFlags,
                                 &p_stCineinfo->hWork->uwIAFlags, lMode, lSet, uwFlag);
    return p_stNode;
}

/* 0x7cbf0 : position de l'acteur visé (ou de son canal) décalée de stShiftPos tourné selon lui : exacte dans
 * p_stRealPos, moyennée sur les dernières trames dans p_stPos quand la moyenne s'applique. Sans acteur : 0. */
void CAM_fn_vComputeTargetedPersoPos(CAM_tdstUpdateCamera *p_stUpdate, HIE_tdstSuperObject *hPerso,
                                     MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stRealPos)
{
    MAT_tdstTransformation *p_stMatrix;
    MTH3D_tdstVector stShift;
    ubiU8 ucChannel;

    if (hPerso == NULL) {
        p_stPos->xX = p_stPos->xY = p_stPos->xZ = 0.0f;
        p_stRealPos->xX = p_stRealPos->xY = p_stRealPos->xZ = 0.0f;
        return;
    }
    ucChannel = (ubiU8)CAM_fn_cCineInfoGetChannel(p_stUpdate->hWork);
    if (ucChannel != CAM_C_ucNoChannel)
        hPerso = CAM_fn_hGetChannelSuperObject(hPerso, ucChannel);
    p_stMatrix = (MAT_tdstTransformation *)hPerso->hGlobalMatrix;
    R3_CopyWord(&p_stRealPos->xX, &p_stMatrix->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&p_stRealPos->xY, &p_stMatrix->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&p_stRealPos->xZ, &p_stMatrix->stTransformMatrix.stCol_3.xZ);
    if (!(p_stUpdate->p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02)
        && !(p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_NoAverageMoveTgtPerso)
        && ucChannel == CAM_C_ucNoChannel && M_hEngineObject(hPerso)->h_Dynam != NULL)
        CAM_fn_vAveragePosition(p_stUpdate->p_stCineinfo, CAM_g_stCameraConstants.xAveragePosTime, p_stPos);
    else
        CAM_fn_vCopyVectorBits(p_stPos, p_stRealPos);
    CAM_fn_vCopyVectorBits(&stShift, &p_stUpdate->hWork->stShiftPos);
    MAT_fn_vRotateVector(&stShift, (MAT_tdstTransformation *)hPerso->hGlobalMatrix, &stShift);
    p_stPos->xX = p_stPos->xX + stShift.xX;
    p_stPos->xY = p_stPos->xY + stShift.xY;
    p_stPos->xZ = p_stPos->xZ + stShift.xZ;
    p_stRealPos->xX = p_stRealPos->xX + stShift.xX;
    p_stRealPos->xY = p_stRealPos->xY + stShift.xY;
    p_stRealPos->xZ = p_stRealPos->xZ + stShift.xZ;
}

/* 0x7dab0 : meilleure position de la caméra : position actuelle si elle ne peut pas encore la chercher ; sinon
 * la position retenue après échec de visibilité (0 sinon). Sans acteur visé, rien n'est rendu. */
tdstNodeInterpret *CAM_fn_p_stGetBestPos(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                         tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetFunctionPerso(hSO, p_stNode);
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(hCamera);
    CAM_tdstUpdateCamera stUpdate;
    MTH3D_tdstVector stPos;

    if (!p_stCineinfo->bCanDoBestPos) {
        R3_CopyWord(&p_stParam->uParam.stVector.xX,
                    &((MAT_tdstTransformation *)hCamera->hGlobalMatrix)->stTransformMatrix.stCol_3.xX);
        R3_CopyWord(&p_stParam->uParam.stVector.xY,
                    &((MAT_tdstTransformation *)hCamera->hGlobalMatrix)->stTransformMatrix.stCol_3.xY);
        R3_CopyWord(&p_stParam->uParam.stVector.xZ,
                    &((MAT_tdstTransformation *)hCamera->hGlobalMatrix)->stTransformMatrix.stCol_3.xZ);
        p_stParam->eType = AI_C_eGetSetTypeVector;
        return p_stNode;
    }
    CAM_fn_vComputeBestPosition(hCamera, &stUpdate);
    if (stUpdate.hCurrent->hSuperObjectTargeted == NULL)
        return p_stNode;
    CAM_fn_vForceFailureVisibility(&stUpdate);
    if (stUpdate.p_stCineinfo->eState == CAM_C_lStateVisFailure) {
        CAM_fn_vCopyVectorBits(&stPos, &stUpdate.p_stCineinfo->stLastFailedWanted);
        p_stCineinfo->bCanDoBestPos = 0;
    } else {
        stPos.xX = stPos.xY = stPos.xZ = 0.0f;
    }
    stUpdate.p_stCineinfo->eState = CAM_C_lStateNormal;
    CAM_fn_vCopyVectorBits(&p_stParam->uParam.stVector, &stPos);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNode;
}

/* Index de CAM_fn_p_stChangeConstants */
#define CAM_C_lConstSetFlags 39                 /* bit 0x2 de la valeur : retirer les bits ; sinon les poser */
#define CAM_C_lConstClearFlags 40
#define CAM_C_lConstCanDoBestPos 44             /* agit sur la caméra : peut chercher sa meilleure position */

/* 0x7fd80 : change une constante des caméras (paramètres : index, valeur réelle) */
tdstNodeInterpret *CAM_fn_p_stChangeConstants(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetProcedurePerso(hSO, p_stNode);
    MTH_tdxReal *a_xConst = (MTH_tdxReal *)&CAM_g_stCameraConstants;
    ubiS16 *a_swConst = (ubiS16 *)&CAM_g_stCameraConstants;
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas */
    ubiS32 lIndex, lValue;
    MTH_tdxReal xValue;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lIndex = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    xValue = stParam.uParam.xValue;
    if (lIndex == CAM_C_lConstSetFlags) {
        lValue = R3_FloatToS32(xValue);
        if (lValue & 0x2) {
            CAM_M_hCineinfo(hCamera)->ucVolIAFlags &= (ubiU8)~CAM_C_ucVolIAFlag_Work;
            CAM_g_stCameraConstants.swFlags = (ubiS16)(CAM_g_stCameraConstants.swFlags & ~lValue);
        } else {
            CAM_g_stCameraConstants.swFlags = (ubiS16)(CAM_g_stCameraConstants.swFlags | lValue);
        }
    } else if (lIndex < 17) {
        a_xConst[lIndex - 1] = xValue;                   /* réels 1 … 16 : +0x00 */
    } else if (lIndex < 23) {
        a_swConst[lIndex + 15] = (ubiS16)R3_FloatToS32(xValue);   /* courts 17 … 22 : +0x40 */
    } else if (lIndex < 30) {
        /* sans effet */
    } else if (lIndex < 39) {
        a_xConst[lIndex - 11] = xValue;                  /* réels 30 … 38 : +0x4c */
    } else if (lIndex == CAM_C_lConstClearFlags) {
        CAM_g_stCameraConstants.swFlags = (ubiS16)(CAM_g_stCameraConstants.swFlags & ~R3_FloatToS32(xValue));
    } else if (lIndex < 44) {
        a_xConst[lIndex - 13] = xValue;                  /* réels 41 … 43 : +0x70 */
    } else if (lIndex == CAM_C_lConstCanDoBestPos) {
        CAM_M_hCineinfo(hCamera)->bCanDoBestPos = !(xValue == 0.0f);
    }
    return p_stNode;
}

/* 0x7e920 : paramètre vectoriel de la caméra : décalage de cible (380) ou de position (381) du jeu de
 * paramètres désigné (voir CAM_fn_p_stSelectInternal). L'identifiant inconnu fait lire l'adresse 0 : reproduit. */
#define CAM_C_eFuncGetShiftTarget 380
#define CAM_C_eFuncGetShiftPos 381

static MTH3D_tdstVector *CAM_fn_p_stGetVectorOf(tdstInternalStructurCineinfo *p_stInternal, ubiS32 eFuncId)
{
    if (eFuncId == CAM_C_eFuncGetShiftTarget)
        return &p_stInternal->stShiftTarget;
    if (eFuncId == CAM_C_eFuncGetShiftPos)
        return &p_stInternal->stShiftPos;
    return NULL;
}

tdstNodeInterpret *CAM_fn_p_stGetVectorParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                 tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetFunctionPerso(hSO, p_stNode));
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    ubiS32 lWhich = p_stParam->uParam.lValue;

    /* le jeu de paramètres est redésigné pour chaque composante (l'écriture du résultat peut changer les
     * drapeaux) */
    R3_CopyWord(&p_stParam->uParam.stVector.xX,
                &CAM_fn_p_stGetVectorOf(CAM_fn_p_stSelectInternal(p_stCineinfo, lWhich), eFuncId)->xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY,
                &CAM_fn_p_stGetVectorOf(CAM_fn_p_stSelectInternal(p_stCineinfo, lWhich), eFuncId)->xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ,
                &CAM_fn_p_stGetVectorOf(CAM_fn_p_stSelectInternal(p_stCineinfo, lWhich), eFuncId)->xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNext;
}

/* Angle ramené dans [0, π] par symétrie (2π - a au-delà de π) */
static MTH_tdxReal CAM_fn_xFoldAngle(MTH_tdxReal xAngle)
{
    return xAngle > CAM_C_xPi ? CAM_C_x2Pi - xAngle : xAngle;
}

/* Écart quantifié : (int)(2 × 100 |x|) - (int)(100 |x|), en réel */
static MTH_tdxReal CAM_fn_xPoundGap(MTH_tdxReal xGap)
{
    MTH_tdxReal xScaled = 100.0f * R3_BitsFloat(R3_FloatBits(xGap) & 0x7FFFFFFFu);

    return (MTH_tdxReal)(ubiS32)((ubiU32)R3_FloatToS32(2.0f * xScaled) - (ubiU32)R3_FloatToS32(xScaled));
}

/* 0x8e1b0 : poids d'une position candidate (point de référence + p_stDir) : écarts quantifiés de ses angles et
 * de sa distance avec les paramètres voulus. Défaut de l'original conservé : le theta candidat au-delà de π
 * devient theta - 2π (et non 2π - theta). */
MTH_tdxReal CAM_fnx_ComputePosPound(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stDir)
{
    tdstInternalStructurCineinfo *hSavedWork = p_stUpdate->hWork;
    tdstInternalStructurCineinfo stCandidate;
    MTH3D_tdstVector stPos;
    MTH_tdxReal xAlphaGap, xThetaGap, xDistGap, xCandidateTheta;
    ubiU32 *p_ulWord;

    stPos.xX = p_stUpdate->stReferencePoint.xX + p_stDir->xX;
    stPos.xY = p_stUpdate->stReferencePoint.xY + p_stDir->xY;
    stPos.xZ = p_stUpdate->stReferencePoint.xZ + p_stDir->xZ;
    /* la structure locale n'est pas initialisée par l'original (pile à zéro au banc) */
    for (p_ulWord = (ubiU32 *)&stCandidate; p_ulWord < (ubiU32 *)(&stCandidate + 1); p_ulWord++)
        *(volatile ubiU32 *)p_ulWord = 0;
    stCandidate.hSuperObjectTargeted = hSavedWork->hSuperObjectTargeted;
    stCandidate.hSecondSuperObjectTargeted = hSavedWork->hSecondSuperObjectTargeted;
    stCandidate.cChannel = hSavedWork->cChannel;
    p_stUpdate->hWork = &stCandidate;
    CAM_fn_vComputeCineinfoWorkForAPosition(p_stUpdate, &stPos);
    p_stUpdate->hWork = hSavedWork;

    xAlphaGap = CAM_fn_xFoldAngle(CAM_g_stWantedInternal.xAngleAlpha) - CAM_fn_xFoldAngle(stCandidate.xAngleAlpha);
    xCandidateTheta = stCandidate.xAngleTheta;
    if (xCandidateTheta > CAM_C_xPi)
        xCandidateTheta = xCandidateTheta - CAM_C_x2Pi;   /* sic */
    xThetaGap = CAM_fn_xFoldAngle(CAM_g_stWantedInternal.xAngleTheta) - xCandidateTheta;
    xDistGap = CAM_g_stWantedInternal.xDistMin - stCandidate.xDistMin;
    return R3_FMA(0.1f, CAM_fn_xPoundGap(xDistGap) * 0.01f,
                  CAM_fn_xPoundGap(xAlphaGap) * 0.01f + CAM_fn_xPoundGap(xThetaGap) * 0.1f);
}

/* Angle alpha borné décalé de ±2 xMaxAngleGap (signe : bits), ramené dans [0, 2π[ */
static MTH_tdxReal CAM_fn_xCutAngle(CAM_tdstUpdateCamera *p_stUpdate, ACP_tdxBool bPositive)
{
    MTH_tdxReal xShift = 2.0f * CAM_g_stCameraConstants.xMaxAngleGap;

    if (!bPositive)
        xShift = R3_BitsFloat(R3_FloatBits(xShift) ^ 0x80000000u);
    return CAM_fn_xSetAngleInInterval02Pi(xShift + p_stUpdate->xBoundedAlpha);
}

/* 0x7ac80 : coupure d'angle : quand l'acteur visé tourne trop loin de l'angle voulu, la caméra « coupe » de
 * l'autre côté si la position y est possible. cLastCutAngleSens : 0 aucun, ±1 sens de la coupure, -2 désactivée. */
void CAM_fn_vConstraintMoveCutAngles(CAM_tdstUpdateCamera *p_stUpdate)
{
    tdstCineinfo *p_stCineinfo = p_stUpdate->p_stCineinfo;
    MTH_tdxReal xGap, xAngle, xLimit;

    if (p_stCineinfo->cLastCutAngleSens == CAM_C_cCutAngleDisabled)
        return;
    if ((p_stUpdate->p_stReport->m_cBitField & 1) && !(CAM_g_stCameraConstants.swFlags & CAM_C_swConstFlag_CutAngleOnGround)) {
        p_stCineinfo->cLastCutAngleSens = CAM_C_cCutAngleDisabled;
        return;
    }
    xGap = p_stUpdate->xAlphaGap;
    if (p_stCineinfo->xLastDeltaCut * xGap < CAM_C_xZero) {
        xLimit = CAM_C_xPi - CAM_g_stCameraConstants.xMaxAngleGap;
        if (R3_BitsFloat(R3_FloatBits(xGap) & 0x7FFFFFFFu) < xLimit)
            p_stUpdate->p_stCineinfo->cLastCutAngleSens = CAM_C_cCutAngleNone;
    }
    /* pas de coupure en cours : on retient l'écart courant (son signe sert au test ci-dessus à l'image suivante) */
    if (p_stUpdate->p_stCineinfo->cLastCutAngleSens == CAM_C_cCutAngleNone)
        p_stUpdate->p_stCineinfo->xLastDeltaCut = p_stUpdate->xAlphaGap;
    xAngle = p_stUpdate->xBoundedAlpha;
    if (p_stUpdate->p_stCineinfo->cLastCutAngleSens == CAM_C_cCutAngleMinus && p_stUpdate->xAlphaGap > CAM_C_xZero)
        xAngle = CAM_fn_xCutAngle(p_stUpdate, 1);
    if (p_stUpdate->p_stCineinfo->cLastCutAngleSens == CAM_C_cCutAnglePlus && p_stUpdate->xAlphaGap < CAM_C_xZero)
        xAngle = CAM_fn_xCutAngle(p_stUpdate, 0);
    if ((ubiS8)CAM_fn_cConstraintMoveCutTestAngle(p_stUpdate, xAngle)) {
        p_stCineinfo = p_stUpdate->p_stCineinfo;
        if (p_stCineinfo->cLastCutAngleSens != CAM_C_cCutAngleNone)
            return;
        p_stCineinfo->cLastCutAngleSens = p_stUpdate->xAlphaGap > CAM_C_xZero ? CAM_C_cCutAnglePlus : CAM_C_cCutAngleMinus;
        return;
    }
    if (p_stUpdate->p_stCineinfo->cLastCutAngleSens == CAM_C_cCutAngleNone) {
        xGap = p_stUpdate->xAlphaGap;
        xLimit = CAM_C_xPi - CAM_g_stCameraConstants.xMaxAngleGap;
        if (!(R3_BitsFloat(R3_FloatBits(xGap) & 0x7FFFFFFFu) < xLimit)) {
            xAngle = CAM_fn_xCutAngle(p_stUpdate, xGap > CAM_C_xZero);
            if ((ubiS8)CAM_fn_cConstraintMoveCutTestAngle(p_stUpdate, xAngle)) {
                p_stUpdate->p_stCineinfo->cLastCutAngleSens =
                    p_stUpdate->xAlphaGap > CAM_C_xZero ? CAM_C_cCutAngleMinus : CAM_C_cCutAnglePlus;
                return;
            }
        }
    }
    p_stUpdate->p_stCineinfo->cLastCutAngleSens = CAM_C_cCutAngleDisabled;
}

#define CAM_C_xMinSpeedChange 0.00100000005f    /* 0x3a83126f : remplace une accélération nulle */

/* 0x8aa10 : transmet à la mécanique de la caméra les paramètres calculés (cible, vitesses, point de référence,
 * drapeaux). Défauts de l'original conservés : une accélération angulaire nulle corrige l'accélération
 * linéaire, puis l'accélération de cible. */
void CAM_fn_vSendParametersToParsing(CAM_tdstUpdateCamera *p_stUpdate)
{
    DNM_stDynamics *p_stDynamics = CAM_fn_p_stGetDynamics(p_stUpdate->hCamera);
    CAM_tdstCameraMechanics_ *p_stMec;
    tdstInternalStructurCineinfo *p_stWork;
    HIE_tdstSuperObject *hTargeted;

    if (p_stDynamics == NULL)
        return;
    p_stMec = (CAM_tdstCameraMechanics_ *)p_stDynamics->m_stExternalDatas;
    p_stMec->xUnknown64 = CAM_g_stCameraConstants.xMechanicsUnknown64;
    p_stMec->xUnknown74 = CAM_g_stCameraConstants.xMechanicsUnknown74;
    p_stMec->xAngleTheta = p_stUpdate->hWork->xAngleTheta;
    CAM_fn_vCopyVectorBits(&p_stMec->stTarget, &p_stUpdate->stTarget);
    CAM_fn_vCopyVectorBits(&p_stMec->stUnknown10, &p_stUpdate->stUnknownAc);
    p_stMec->xLinearSpeed = p_stUpdate->xLinearSpeed;
    if (p_stUpdate->hWork->xLinearIncreaseSpeed == 0.0f)
        p_stUpdate->hWork->xLinearIncreaseSpeed = CAM_C_xMinSpeedChange;
    p_stMec->xLinearIncreaseSpeed = p_stUpdate->hWork->xLinearIncreaseSpeed;
    p_stMec->xLinearDecreaseSpeed = p_stUpdate->hWork->xLinearDecreaseSpeed;
    p_stMec->xAngularSpeed = p_stUpdate->xAngularSpeed;
    if (p_stUpdate->hWork->xAngularIncreaseSpeed == 0.0f)
        p_stUpdate->hWork->xLinearIncreaseSpeed = CAM_C_xMinSpeedChange;     /* sic */
    p_stMec->xAngularIncreaseSpeed = p_stUpdate->hWork->xAngularIncreaseSpeed;
    p_stMec->xAngularDecreaseSpeed = p_stUpdate->hWork->xAngularDecreaseSpeed;
    p_stMec->xTargetSpeed = p_stUpdate->xTargetSpeed;
    if (p_stUpdate->hWork->xAngularIncreaseSpeed == 0.0f)
        p_stUpdate->hWork->xTargetIncreaseSpeed = CAM_C_xMinSpeedChange;     /* sic */
    p_stMec->xTargetIncreaseSpeed = p_stUpdate->hWork->xTargetIncreaseSpeed;
    p_stMec->xTargetDecreaseSpeed = p_stUpdate->hWork->xTargetDecreaseSpeed;
    CAM_fn_vCopyVectorBits(&p_stMec->stReferencePoint, &p_stUpdate->stReferencePoint);
    CAM_fn_vCopyVectorBits(&p_stMec->stRefAxisZ, &p_stUpdate->stRefAxisZ);
    if (p_stUpdate->p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02) {
        p_stUpdate->hWork->uwDNMFlags |= CAM_C_uwDNMFlag_01;
        p_stUpdate->hWork->uwDNMFlags |= CAM_C_uwDNMFlag_04;
        p_stUpdate->hWork->uwDNMFlags |= CAM_C_uwDNMFlag_10;
    }
    if (p_stUpdate->hWork->hSuperObjectTargeted == NULL)
        p_stMec->stReferencePoint.xX = p_stMec->stReferencePoint.xY = p_stMec->stReferencePoint.xZ = 0.0f;
    p_stWork = p_stUpdate->hWork;
    if (p_stWork->uwIAFlags & CAM_C_uwIAFlag_ForcePosition) {
        p_stWork->uwDNMFlags |= CAM_C_uwDNMFlag_04;
        p_stMec->stReferencePoint.xX = p_stMec->stReferencePoint.xY = p_stMec->stReferencePoint.xZ = 0.0f;
    }
    p_stWork = p_stUpdate->hWork;
    if (p_stWork->uwDNMFlags & CAM_C_uwDNMFlag_80)
        p_stWork->uwDNMFlags |= CAM_C_uwDNMFlag_10;
    p_stWork = p_stUpdate->hWork;
    if (p_stWork->uwDNMFlags & CAM_C_uwDNMFlag_01) {
        p_stWork->uwDNMFlags |= CAM_C_uwDNMFlag_02;
        p_stMec->xUnknown64 = 1.0f;
    }
    p_stWork = p_stUpdate->hWork;
    if (p_stWork->uwDNMFlags & CAM_C_uwDNMFlag_04) {
        p_stWork->uwDNMFlags |= CAM_C_uwDNMFlag_08;
        p_stMec->xUnknown64 = 1.0f;
    }
    p_stWork = p_stUpdate->hWork;
    if (p_stWork->uwDNMFlags & CAM_C_uwDNMFlag_10) {
        p_stWork->uwDNMFlags |= CAM_C_uwDNMFlag_20;
        p_stMec->xUnknown74 = 1.0f;
    }
    p_stMec->uwDNMFlags = p_stUpdate->hWork->uwDNMFlags;
    p_stWork = p_stUpdate->hWork;
    hTargeted = p_stWork->hSuperObjectTargeted;
    if (hTargeted != NULL && (p_stWork->uwDNMFlags & CAM_C_uwDNMFlag_TargetSector)) {
        tdstEngineObject *p_stCameraObject = M_hEngineObject(p_stUpdate->hCamera);
        HIE_tdstSuperObject *hSector = fn_h_SectInfoGetCurrentSector(M_hEngineObject(hTargeted)->h_SectInfo);

        fn_vSectInfoSetCurrentSector(p_stCameraObject->h_SectInfo, hSector);
    }
    if (!p_stUpdate->bKeepInertia) {
        p_stMec->xUnknown74 = 1.0f;
        p_stMec->xUnknown64 = 1.0f;
    }
}

/* ======== Collision de la caméra ======== */

#define CAM_C_xMaxObstacleNormalDot (-0.00499999989f)   /* 0xbba3d70a */
#define CAM_C_uwCollideIdCameraIgnored 0xC000u          /* bits d'identifiant de matériau que la caméra traverse (supposé) */

/* Copie d'un obstacle mot à mot (l'original copie champ par champ) */
static void CAM_fn_vCopyObstacle(DNM_stMecObstacle *p_stDst, DNM_stMecObstacle *p_stSrc)
{
    volatile ubiU32 *p_ulDst = (volatile ubiU32 *)p_stDst;
    ubiU32 *p_ulSrc = (ubiU32 *)p_stSrc;
    ubiU32 i;

    for (i = 0; i < sizeof(DNM_stMecObstacle) / 4; i++)
        p_ulDst[i] = p_ulSrc[i];
}

/* La caméra traverse-t-elle ce matériau ? Vrai seulement pour un matériau valide, avec matériau de collision, dont
 * l'identifiant porte un des bits CAM_C_uwCollideIdCameraIgnored ; sans matériau, l'obstacle compte. */
static ACP_tdxBool CAM_fn_bIsMaterialIgnoredByCamera(GMT_tdstGameMaterial *hMaterial)
{
    GMT_tdstCollideMaterial *hCollide;

    if (!GMT_fn_b_ulIsValid(hMaterial))
        return 0;
    hCollide = GMT_fn_hGetCollideMaterial(hMaterial);
    if (hCollide == (GMT_tdstCollideMaterial *)-1)
        return 0;
    return (GMT_fn_hGetCollideMaterialIdentifier(hCollide) & CAM_C_uwCollideIdCameraIgnored) != 0;
}

/* 0x148d50 : collision de la caméra : parmi les obstacles trouvés par COL_lHaveITakeSThgIntoTheMug, le premier
 * que la caméra ne traverse pas, est devant elle (point de contact du côté de la normale) et rencontré à un instant
 * positif, à condition que sa normale s'oppose assez au déplacement ; à défaut, le dernier rencontré à un
 * instant négatif. Il est copié dans p_stObstacle (1), sinon 0. */
ubiS32 CAM_lHaveITakeSThgIntoTheMug(DNM_stMecObstacle *p_stObstacle, HIE_tdstSuperObject *hCamera,
                                    MAT_tdstTransformation *p_stT1, MAT_tdstTransformation *p_stT0)
{
    DNM_stMecObstacle *p_stLate = NULL;
    ACP_tdxBool bLate = 0;
    MTH3D_tdstVector stPos;
    ubiS32 lNb, i;

    R3_CopyWord(&stPos.xX, &p_stT1->stTransformMatrix.stCol_3.xX);
    R3_CopyWord(&stPos.xY, &p_stT1->stTransformMatrix.stCol_3.xY);
    R3_CopyWord(&stPos.xZ, &p_stT1->stTransformMatrix.stCol_3.xZ);
    lNb = COL_lHaveITakeSThgIntoTheMug(CAM_g_d_stCollisionObstacles, hCamera, p_stT1, p_stT0);
    for (i = 0; i < lNb; i++) {
        DNM_stMecObstacle *p_stItem = &CAM_g_d_stCollisionObstacles[i];
        MTH3D_tdstVector stToContact, *p_stMove;
        MTH_tdxReal xDot;

        if (CAM_fn_bIsMaterialIgnoredByCamera(p_stItem->m_hCollidedMaterial))
            continue;
        stToContact.xX = p_stItem->m_stContact.xX - stPos.xX;
        stToContact.xY = p_stItem->m_stContact.xY - stPos.xY;
        stToContact.xZ = p_stItem->m_stContact.xZ - stPos.xZ;
        xDot = R3_FMA(stToContact.xZ, p_stItem->m_stNorm.xZ,
                      R3_FMA(stToContact.xX, p_stItem->m_stNorm.xX, stToContact.xY * p_stItem->m_stNorm.xY));
        if (xDot > 0.0f)
            continue;
        if (p_stItem->m_xRate < 0.0f) {
            bLate = 1;
            p_stLate = p_stItem;
            continue;
        }
        p_stMove = (MTH3D_tdstVector *)p_stItem->aOtherFields;   /* +0x3c : déplacement (supposé) */
        xDot = R3_FMA(p_stMove->xZ, p_stItem->m_stNorm.xZ,
                      R3_FMA(p_stMove->xX, p_stItem->m_stNorm.xX, p_stMove->xY * p_stItem->m_stNorm.xY));
        if (xDot > CAM_C_xMaxObstacleNormalDot)
            continue;
        CAM_fn_vCopyObstacle(p_stObstacle, p_stItem);
        return 1;
    }
    if (!bLate)
        return 0;
    CAM_fn_vCopyObstacle(p_stObstacle, p_stLate);
    return 1;
}

/* ======== Allocation ======== */

#define CAM_C_uwErrCineinfoAlreadyAllocated 13
#define CAM_C_xDefaultDist 6.0f
#define CAM_C_xDefaultBoundDistMin 2.0f
#define CAM_C_xDefaultBoundDistMax 10.0f
#define CAM_C_xDefaultLinearSpeed 200.0f
#define CAM_C_xDefaultAngularSpeed 3.1400001f
#define CAM_C_xDefaultFocal 1.5f
#define CAM_C_xDefaultZMin (-3.40282205e+38f)   /* 0xff7ffff8 */
#define CAM_C_xDefaultZMax 3.40282205e+38f      /* 0x7f7ffff8 */
#define CAM_C_xDefaultTransparency 128.0f

/* 0x180510 : alloue les informations de caméra de l'acteur et ses quatre jeux de paramètres ; le jeu initial
 * reçoit les valeurs par défaut (chaque écriture repasse par l'objet, comme l'original) */
void CAM_fn_vCineinfoAlloc(tdstEngineObject *p_stObject)
{
#define CAM_M_Init (p_stObject->h_Cineinfo->hInit)
    tdstCineinfo *p_stCineinfo;
    ubiS32 i;

    if (p_stObject == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoEngineObject);
    if (p_stObject->h_Cineinfo != NULL)
        CAM_fn_vReportError(CAM_C_uwErrCineinfoAlreadyAllocated);
    p_stObject->h_Cineinfo = HMU_fn_p_vMalloc(sizeof(tdstCineinfo), 0);
    p_stObject->h_Cineinfo->hInit = HMU_fn_p_vMalloc(sizeof(tdstInternalStructurCineinfo), 0);
    p_stObject->h_Cineinfo->hCurrent = HMU_fn_p_vMalloc(sizeof(tdstInternalStructurCineinfo), 0);
    p_stObject->h_Cineinfo->hVisibility = HMU_fn_p_vMalloc(sizeof(tdstInternalStructurCineinfo), 0);
    p_stObject->h_Cineinfo->hWork = HMU_fn_p_vMalloc(sizeof(tdstInternalStructurCineinfo), 0);
    CAM_M_Init->stShiftTarget.xX = 0.0f;
    CAM_M_Init->stShiftTarget.xY = 0.0f;
    CAM_M_Init->stShiftTarget.xZ = 0.0f;
    CAM_M_Init->stShiftPos.xX = 0.0f;
    CAM_M_Init->stShiftPos.xY = 0.0f;
    CAM_M_Init->stShiftPos.xZ = 0.0f;
    CAM_M_Init->xDistMin = CAM_C_xDefaultDist;
    CAM_M_Init->xDistMax = CAM_C_xDefaultDist;
    CAM_M_Init->xBoundDistMin = CAM_C_xDefaultBoundDistMin;
    CAM_M_Init->xBoundDistMax = CAM_C_xDefaultBoundDistMax;
    CAM_M_Init->xAngleAlpha = 0.0f;
    CAM_M_Init->xAngleShiftAlpha = 0.0f;
    CAM_M_Init->xAngleTheta = 0.0f;
    CAM_M_Init->xAngleShiftTheta = 0.0f;
    CAM_M_Init->xLinearSpeed = CAM_C_xDefaultLinearSpeed;
    CAM_M_Init->xLinearIncreaseSpeed = 1.0f;
    CAM_M_Init->xLinearDecreaseSpeed = 0.0f;
    CAM_M_Init->xAngularSpeed = CAM_C_xDefaultAngularSpeed;
    CAM_M_Init->xAngularIncreaseSpeed = 1.0f;
    CAM_M_Init->xAngularDecreaseSpeed = 0.0f;
    CAM_M_Init->xTargetSpeed = CAM_C_xDefaultLinearSpeed;
    CAM_M_Init->xTargetIncreaseSpeed = 1.0f;
    CAM_M_Init->xTargetDecreaseSpeed = 0.0f;
    CAM_M_Init->xFocal = CAM_C_xDefaultFocal;
    CAM_M_Init->xZMin = CAM_C_xDefaultZMin;
    CAM_M_Init->xZMax = CAM_C_xDefaultZMax;
    CAM_M_Init->hSuperObjectTargeted = NULL;
    CAM_M_Init->hSecondSuperObjectTargeted = NULL;
    CAM_M_Init->uwDNMFlags = 0;
    CAM_M_Init->uwIAFlags = 0;
    CAM_M_Init->eTypeOfViewport = CAM_C_lTypeOfViewportInvalid;
    CAM_M_Init->cChannel = (char)CAM_C_ucNoChannel;
    CAM_M_Init->bIsActive = 0;
#undef CAM_M_Init
    p_stCineinfo = p_stObject->h_Cineinfo;
    for (i = 0; i < CAM_C_xMaxTransparentSuperObject; i++) {
        tdstTransparentSuperObjectForCamera *p_stItem = &p_stCineinfo->a10_stTransparentSuperObjectForCamera[i];

        p_stItem->hSuperObject = NULL;
        p_stItem->lInitialDrawMask = 0;
        p_stItem->fInitialTransparenceLevel = 0.0f;
        p_stItem->fCurrentTransparencyLevel = CAM_C_xOpaqueLevel;
        p_stItem->bIncrease = 0;
    }
    p_stCineinfo->xNumberOfTransparentSuperObjectForCamera = 0;
    p_stObject->h_Cineinfo->fTransparency = CAM_C_xDefaultTransparency;
    p_stObject->h_Cineinfo->fTransparencySpeed = 1.0f;
    p_stObject->h_Cineinfo->bLightComputation = 0;
}

/* Maillon d'une liste de secteurs en interaction (SECT_tdstSector.stListOfSectorsIn…Interaction) — à déplacer
 * dans src/sect */
typedef struct CAM_tdstSectorNode_ CAM_tdstSectorNode_;
struct CAM_tdstSectorNode_ {
    HIE_tdstSuperObject *hSector;         /* +0x00 */
    CAM_tdstSectorNode_ *hNext;           /* +0x04 */
};
typedef struct CAM_tdstSectorList_ {
    CAM_tdstSectorNode_ *hFirstElement;   /* +0x00 */
    CAM_tdstSectorNode_ *hLastElement;    /* +0x04 */
    ubiS32 lNumberOfElements;             /* +0x08 */
} CAM_tdstSectorList_;

static CAM_tdstSectorList_ *CAM_fn_p_stCollisionInteractionList(HIE_tdstSuperObject *hSector)
{
    return (CAM_tdstSectorList_ *)SECT_M_Sector(hSector)->stListOfSectorsInCollisionInteraction;
}

/* Le secteur est-il dans la liste de collision de hSector ? */
static ACP_tdxBool CAM_fn_bIsInCollisionInteraction(HIE_tdstSuperObject *hSector, HIE_tdstSuperObject *hOther)
{
    CAM_tdstSectorList_ *p_stList = CAM_fn_p_stCollisionInteractionList(hSector);
    CAM_tdstSectorNode_ *p_stNode = p_stList->hFirstElement;
    ubiS32 lNb;

    for (lNb = p_stList->lNumberOfElements; lNb > 0; lNb--) {
        if (p_stNode->hSector == hOther)
            return 1;
        p_stNode = p_stNode->hNext;
    }
    return 0;
}

/* Coordonnée arrondie au millième (vers zéro) */
static MTH_tdxReal CAM_fn_xQuantize(MTH_tdxReal x)
{
    return (MTH_tdxReal)R3_FloatToS32(1000.0f * x) / 1000.0f;
}

/* Le segment touche-t-il le décor (si demandé) ou un acteur faisant obstacle dans ce secteur ? */
static ACP_tdxBool CAM_fn_bSegmentHitsSector(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stAB,
                                             HIE_tdstSuperObject *hSector, ACP_tdxBool bDynamic,
                                             HIE_tdstSuperObject *hCamera, tdstCineinfo *p_stCineinfo)
{
    if (CAM_g_bTestStaticWorld && HIE_bDetectIntersectSegmentWithSuperObject(p_stA, p_stAB, hSector))
        return 1;
    if (bDynamic && CAM_fn_cSendSegmentInDynamicWorld(p_stA, p_stB, hSector, hCamera, p_stCineinfo))
        return 1;
    return 0;
}

/* 0x8ed00 : le segment de A à B (arrondis au millième) est-il coupé ? Secteurs testés : celui de l'acteur visé,
 * celui de la caméra, les secteurs en interaction de collision avec le premier, puis ceux du second qui ne
 * sont pas dans la liste du premier. */
ubiS8 CAM_fn_cSendSegment(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                          tdstCineinfo *p_stCineinfo)
{
    MTH3D_tdstVector stA, stB, stAB;
    HIE_tdstSuperObject *hCamera, *hCameraSector, *hSector, *hTargeted;
    CAM_tdstSectorList_ *p_stList;
    CAM_tdstSectorNode_ *p_stNode;
    ACP_tdxBool bDynamic;
    ubiS32 lNb;

    if (p_stA->xX == p_stB->xX && p_stA->xY == p_stB->xY && p_stA->xZ == p_stB->xZ)
        return 0;
    bDynamic = !(p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_NoVisibilityWithDynHie);
    stA.xX = CAM_fn_xQuantize(p_stA->xX);
    stA.xY = CAM_fn_xQuantize(p_stA->xY);
    stA.xZ = CAM_fn_xQuantize(p_stA->xZ);
    stB.xX = CAM_fn_xQuantize(p_stB->xX);
    stB.xY = CAM_fn_xQuantize(p_stB->xY);
    stB.xZ = CAM_fn_xQuantize(p_stB->xZ);
    hCamera = p_stUpdate->hCamera;
    hCameraSector = fn_h_SectInfoGetCurrentSector(M_hEngineObject(hCamera)->h_SectInfo);
    hSector = hCameraSector;
    hTargeted = p_stUpdate->hWork->hSuperObjectTargeted;
    if (hTargeted != NULL)
        hSector = fn_h_SectInfoGetCurrentSector(M_hEngineObject(hTargeted)->h_SectInfo);
    stAB.xX = stB.xX - stA.xX;
    stAB.xY = stB.xY - stA.xY;
    stAB.xZ = stB.xZ - stA.xZ;
    if (CAM_fn_bSegmentHitsSector(&stA, &stB, &stAB, hSector, bDynamic, hCamera, p_stCineinfo))
        return 1;
    if (hSector != hCameraSector
        && CAM_fn_bSegmentHitsSector(&stA, &stB, &stAB, hCameraSector, bDynamic, hCamera, p_stCineinfo))
        return 1;
    p_stList = CAM_fn_p_stCollisionInteractionList(hSector);
    p_stNode = p_stList->hFirstElement;
    for (lNb = p_stList->lNumberOfElements; lNb > 0; lNb--) {
        if (p_stNode->hSector != hCameraSector
            && CAM_fn_bSegmentHitsSector(&stA, &stB, &stAB, p_stNode->hSector, bDynamic, hCamera, p_stCineinfo))
            return 1;
        p_stNode = p_stNode->hNext;
    }
    if (hSector == hCameraSector)
        return 0;
    p_stList = CAM_fn_p_stCollisionInteractionList(hCameraSector);
    p_stNode = p_stList->hFirstElement;
    for (lNb = p_stList->lNumberOfElements; lNb > 0; lNb--) {
        HIE_tdstSuperObject *hOther = p_stNode->hSector;

        if (!CAM_fn_bIsInCollisionInteraction(hSector, hOther) && hOther != hSector
            && CAM_fn_bSegmentHitsSector(&stA, &stB, &stAB, hOther, bDynamic, hCamera, p_stCineinfo))
            return 1;
        p_stNode = p_stNode->hNext;
    }
    return 0;
}

/* ---- Informations de caméra : mémoire des dernières positions, copies des jeux de paramètres (vague 4) ---- */

extern ubiU8 COL_g_bNoCollisionForCameras;

#define CAM_C_xTransparencyOpaque 255.0f   /* niveau de transparence initial d'un objet masquant (opaque) */
#define CAM_C_xMinusOne (-1.0f)

/* 0x17f2c0 : mémorise un instant : les 8 derniers temps décalés d'un cran, xTime dans le dernier */
void CAM_fn_vRemindTime(tdstCineinfo *p_stCineinfo, MTH_tdxReal xTime)
{
    tdstAveragePosition *p_stAverage = &p_stCineinfo->AveragePosition;

    R3_MemMove(&p_stAverage->a_CheckedTime[0], &p_stAverage->a_CheckedTime[1],
               (CAM_C_lNbAveragePositions - 1) * sizeof(MTH_tdxReal));
    p_stAverage->a_CheckedTime[CAM_C_lNbAveragePositions - 1] = xTime;
}

/* 0x17f350 : mémorise une position (partie linéaire du mouvement), comme CAM_fn_vRemindTime */
void CAM_fn_vRemindPos(tdstCineinfo *p_stCineinfo, DNM_tdstMove *p_stMove)
{
    tdstAveragePosition *p_stAverage = &p_stCineinfo->AveragePosition;
    MTH3D_tdstVector *p_stLast = &p_stAverage->a_CheckedPos[CAM_C_lNbAveragePositions - 1];

    R3_MemMove(&p_stAverage->a_CheckedPos[0], &p_stAverage->a_CheckedPos[1],
               (CAM_C_lNbAveragePositions - 1) * sizeof(MTH3D_tdstVector));
    R3_CopyWord(&p_stLast->xX, &p_stMove->m_stLinear.xX);
    R3_CopyWord(&p_stLast->xY, &p_stMove->m_stLinear.xY);
    R3_CopyWord(&p_stLast->xZ, &p_stMove->m_stLinear.xZ);
}

/* 0x17f400 : mémorise une vitesse (partie linéaire du mouvement), comme CAM_fn_vRemindTime */
void CAM_fn_vRemindSpeed(tdstCineinfo *p_stCineinfo, DNM_tdstMove *p_stMove)
{
    tdstAveragePosition *p_stAverage = &p_stCineinfo->AveragePosition;
    MTH3D_tdstVector *p_stLast = &p_stAverage->a_CheckedSpeed[CAM_C_lNbAveragePositions - 1];

    R3_MemMove(&p_stAverage->a_CheckedSpeed[0], &p_stAverage->a_CheckedSpeed[1],
               (CAM_C_lNbAveragePositions - 1) * sizeof(MTH3D_tdstVector));
    R3_CopyWord(&p_stLast->xX, &p_stMove->m_stLinear.xX);
    R3_CopyWord(&p_stLast->xY, &p_stMove->m_stLinear.xY);
    R3_CopyWord(&p_stLast->xZ, &p_stMove->m_stLinear.xZ);
}

/* 0x17f890 : paramètres de travail := paramètres de visibilité */
void CAM_fn_vSetCineinfoWorkFromVisibility(tdstCineinfo *p_stCineinfo)
{
    R3_MemMove(p_stCineinfo->hWork, p_stCineinfo->hVisibility, sizeof(tdstInternalStructurCineinfo));
}

/* 0x17f910 : paramètres courants := paramètres de visibilité, qui ne sont plus en vigueur */
void CAM_fn_vSetCineinfoCurrentFromVisibility(tdstCineinfo *p_stCineinfo)
{
    R3_MemMove(p_stCineinfo->hCurrent, p_stCineinfo->hVisibility, sizeof(tdstInternalStructurCineinfo));
    p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_Visibility;
}

/* 0x17f9b0 : si les paramètres de visibilité ne sont pas en vigueur, les prend des paramètres courants */
void CAM_fn_vSetCineinfoVisibilityFromCurrent(tdstCineinfo *p_stCineinfo)
{
    if (!(p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility)) {
        R3_MemMove(p_stCineinfo->hVisibility, p_stCineinfo->hCurrent, sizeof(tdstInternalStructurCineinfo));
        p_stCineinfo->ucPerIAFlags |= CAM_C_ucPerIAFlag_Visibility;
    }
}

/* 0x17fa60 : une fois par trame (drapeau volatil), paramètres de travail := paramètres courants */
void CAM_fn_vSetCineinfoWorkFromCurrent(tdstCineinfo *p_stCineinfo)
{
    ubiU8 ucFlags = p_stCineinfo->ucVolIAFlags;

    if (!(ucFlags & CAM_C_ucVolIAFlag_Work)) {
        p_stCineinfo->ucVolIAFlags = ucFlags | CAM_C_ucVolIAFlag_Work;
        R3_MemMove(p_stCineinfo->hWork, p_stCineinfo->hCurrent, sizeof(tdstInternalStructurCineinfo));
    }
}

/* 0x17fc20 : copie les paramètres initiaux de caméra d'un objet (clone) */
void CAM_fn_vCineinfoCopyClone(tdstEngineObject *p_stDst, tdstEngineObject *p_stSrc)
{
    R3_MemMove(p_stDst->h_Cineinfo->hInit, p_stSrc->h_Cineinfo->hInit, sizeof(tdstInternalStructurCineinfo));
}

/* 0x17ff50 : nouvelle cible : oublie les positions mémorisées et remet le repère de visée par défaut */
void CAM_fn_vUpdateTargetPosition(tdstCineinfo *p_stCineinfo)
{
    tdstSightAxisSystem *p_stAxis = &p_stCineinfo->stSightAxisSystem;

    if (p_stCineinfo->hWork->hSuperObjectTargeted == NULL)
        return;
    memset(p_stCineinfo->AveragePosition.a_CheckedSpeed, 0, sizeof(p_stCineinfo->AveragePosition.a_CheckedSpeed));
    memset(p_stCineinfo->AveragePosition.a_CheckedPos, 0, sizeof(p_stCineinfo->AveragePosition.a_CheckedPos));
    memset(p_stCineinfo->AveragePosition.a_CheckedTime, 0, sizeof(p_stCineinfo->AveragePosition.a_CheckedTime));
    p_stAxis->SightAxis = (MTH3D_tdstVector){ CAM_C_xZero, CAM_C_xMinusOne, CAM_C_xZero };
    p_stAxis->FirstComplementaryAxis = (MTH3D_tdstVector){ CAM_C_xMinusOne, CAM_C_xZero, CAM_C_xZero };
    p_stAxis->SecondComplementaryAxis = (MTH3D_tdstVector){ CAM_C_xZero, CAM_C_xZero, CAM_C_xMinusOne };
}

/* 0x180080 : réinitialise les données de travail de la caméra et ses paramètres courants (copie des
 * paramètres initiaux). Rien si COL_g_bNoCollisionForCameras est posé ; les relectures de ce drapeau
 * (garder la cible courante) sont celles de l'original. */
void CAM_fn_vInitCompleteCineinfo(tdstCineinfo *p_stCineinfo)
{
    HIE_tdstSuperObject *hSavedTarget;
    ubiS32 i;

    if (COL_g_bNoCollisionForCameras != 0)
        return;
    p_stCineinfo->stLastFailedOrigin = (MTH3D_tdstVector){ CAM_C_xZero, CAM_C_xZero, CAM_C_xZero };
    p_stCineinfo->stLastFailedWanted = (MTH3D_tdstVector){ CAM_C_xZero, CAM_C_xZero, CAM_C_xZero };
    p_stCineinfo->stForceTarget = (MTH3D_tdstVector){ CAM_C_xZero, CAM_C_xZero, CAM_C_xZero };
    p_stCineinfo->stForcePosition = (MTH3D_tdstVector){ CAM_C_xZero, CAM_C_xZero, CAM_C_xZero };
    p_stCineinfo->stForceRefAxisY = (MTH3D_tdstVector){ CAM_C_xZero, CAM_C_xZero, CAM_C_xZero };
    p_stCineinfo->stForceRefAxisZ = (MTH3D_tdstVector){ CAM_C_xZero, CAM_C_xZero, CAM_C_xZero };
    p_stCineinfo->xApexRatio = CAM_C_xZero;
    p_stCineinfo->xLastDeltaCut = CAM_C_xZero;
    p_stCineinfo->eState = CAM_C_lStateNormal;
    p_stCineinfo->xCounter1 = CAM_C_xZero;
    p_stCineinfo->xCounter2 = CAM_C_xZero;
    p_stCineinfo->xCounter3 = CAM_C_xZero;
    p_stCineinfo->xCounter4 = CAM_C_xZero;
    p_stCineinfo->ucVolIAFlags = 0;
    p_stCineinfo->ucPerIAFlags = 0;
    p_stCineinfo->cLastCutAngleSens = CAM_C_cCutAngleNone;
    p_stCineinfo->bCanDoBestPos = 1;
    CAM_fn_vUpdateTargetPosition(p_stCineinfo);
    for (i = 0; i < CAM_C_xMaxTransparentSuperObject; i++) {
        tdstTransparentSuperObjectForCamera *p_stTransp = &p_stCineinfo->a10_stTransparentSuperObjectForCamera[i];

        p_stTransp->hSuperObject = NULL;
        p_stTransp->lInitialDrawMask = 0;
        p_stTransp->fInitialTransparenceLevel = CAM_C_xZero;
        p_stTransp->fCurrentTransparencyLevel = CAM_C_xTransparencyOpaque;
        p_stTransp->bIncrease = 0;
    }
    p_stCineinfo->xNumberOfTransparentSuperObjectForCamera = 0;
    hSavedTarget = NULL;
    if (COL_g_bNoCollisionForCameras != 0)
        hSavedTarget = p_stCineinfo->hCurrent->hSuperObjectTargeted;
    R3_MemMove(p_stCineinfo->hCurrent, p_stCineinfo->hInit, sizeof(tdstInternalStructurCineinfo));
    p_stCineinfo->ucVolIAFlags |= CAM_C_ucVolIAFlag_02;
    if (COL_g_bNoCollisionForCameras != 0)
        p_stCineinfo->hCurrent->hSuperObjectTargeted = hSavedTarget;
}

/* ---- Mise à jour des caméras (vague 4) ---- */

extern CAM_tdstCameraConstants CAM_g_stCameraConstants;
extern tdstInternalStructurCineinfo CAM_g_stWantedInternal;
extern ubiS8 CAM_g_bNoDynChangeTheta;

/* 0x8c230 : l'acteur visé bouge-t-il (vitesse moyenne au-delà du seuil) ? *p_stSpeed (s'il est donné) reçoit
 * la vitesse moyenne, ou zéro */
ACP_tdxBool CAM_fn_bPersoIsMoving(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stSpeed)
{
    MTH3D_tdstVector stSpeed;
    MTH_tdxReal xSpeed;

    CAM_fn_vAverageSpeed(p_stUpdate->p_stCineinfo, CAM_g_stCameraConstants.xAverageSpeedTime, &stSpeed);
    xSpeed = (MTH_tdxReal)sqrt((double)(stSpeed.xZ * stSpeed.xZ + (stSpeed.xX * stSpeed.xX + stSpeed.xY * stSpeed.xY)));
    if (xSpeed > CAM_g_stCameraConstants.xMovingSpeedThreshold) {
        if (p_stSpeed != NULL) {
            R3_CopyWord(&p_stSpeed->xX, &stSpeed.xX);
            R3_CopyWord(&p_stSpeed->xY, &stSpeed.xY);
            R3_CopyWord(&p_stSpeed->xZ, &stSpeed.xZ);
        }
        return 1;
    }
    if (p_stSpeed != NULL)
        *p_stSpeed = (MTH3D_tdstVector){ CAM_C_xZero, CAM_C_xZero, CAM_C_xZero };
    return 0;
}

/* 0x8cea0 : paramètres de travail (distances, angles) qui placeraient la caméra en *p_stPosition */
void CAM_fn_vComputeCineinfoWorkForAPosition(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPosition)
{
    MTH3D_tdstVector stRefAxis, stDir;
    MTH_tdxReal xDist, xAlpha, xTheta;

    CAM_fn_vComputeRefAxis(p_stUpdate, &stRefAxis);
    stDir.xY = p_stPosition->xY - p_stUpdate->stReferencePoint.xY;
    stDir.xX = p_stPosition->xX - p_stUpdate->stReferencePoint.xX;
    stDir.xZ = p_stPosition->xZ - p_stUpdate->stReferencePoint.xZ;
    xDist = (MTH_tdxReal)sqrt((double)(stDir.xZ * stDir.xZ + (stDir.xX * stDir.xX + stDir.xY * stDir.xY)));
    CAM_fn_vComputeAnglesBetweenTwoVectors(p_stUpdate->hWork, &stRefAxis, &stDir, &xAlpha, &xTheta,
                                           &p_stUpdate->stRefAxisZ);
    p_stUpdate->hWork->xDistMin = xDist;
    p_stUpdate->hWork->xDistMax = xDist;
    p_stUpdate->hWork->xAngleAlpha = xAlpha;
    p_stUpdate->hWork->xAngleTheta = xTheta;
}

/* 0x7c3c0 : tourne le vecteur *p_stV de xAlpha autour de *p_stAxis, puis de xTheta autour de l'axe
 * v ∧ axe (normé) */
void CAM_fn_vRotateCameraAxis(MTH3D_tdstVector *p_stV, MTH_tdxReal xAlpha, MTH_tdxReal xTheta,
                              MTH3D_tdstVector *p_stAxis)
{
    MTH_stRotation stRotation;
    MTH_tdxReal xCX, xCY, xCZ, xInv;

    stRotation.xAngle = xAlpha;
    R3_CopyWord(&stRotation.stAxis.xX, &p_stAxis->xX);
    R3_CopyWord(&stRotation.stAxis.xY, &p_stAxis->xY);
    R3_CopyWord(&stRotation.stAxis.xZ, &p_stAxis->xZ);
    MTH_p_stRotationMulVector(&stRotation, p_stV, p_stV);
    xCY = R3_FMS(p_stV->xZ, p_stAxis->xX, p_stV->xX * p_stAxis->xZ);
    xCX = R3_FMS(p_stV->xY, p_stAxis->xZ, p_stV->xZ * p_stAxis->xY);
    xCZ = R3_FMS(p_stV->xX, p_stAxis->xY, p_stV->xY * p_stAxis->xX);
    xInv = 1.0f / (MTH_tdxReal)sqrt((double)(xCZ * xCZ + (xCX * xCX + xCY * xCY)));
    stRotation.xAngle = xTheta;
    stRotation.stAxis.xX = xInv * xCX;
    stRotation.stAxis.xY = xInv * xCY;
    stRotation.stAxis.xZ = xInv * xCZ;
    MTH_p_stRotationMulVector(&stRotation, p_stV, p_stV);
}

/* 0x7c260 : position voulue « réelle » : calculée sur une copie de la mise à jour dont les paramètres de
 * travail sont ceux de la visibilité (distances de travail gardées) s'ils sont en vigueur, sinon ceux de
 * travail ; sans décalage tant que la position n'est pas atteinte ; puis changement dynamique de theta si
 * permis. Résultat dans stRealWantedPos. */
void CAM_fn_vComputeRealWantedPos(CAM_tdstUpdateCamera *p_stUpdate)
{
    CAM_tdstUpdateCamera stCopy;
    tdstInternalStructurCineinfo *p_stWanted = &CAM_g_stWantedInternal;

    R3_MemMove(&stCopy, p_stUpdate, sizeof(CAM_tdstUpdateCamera));
    if (p_stUpdate->p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility) {
        R3_MemMove(p_stWanted, p_stUpdate->hVisibility, sizeof(tdstInternalStructurCineinfo));
        p_stWanted->xDistMin = p_stUpdate->hWork->xDistMin;
        p_stWanted->xDistMax = p_stUpdate->hWork->xDistMax;
    } else {
        R3_MemMove(p_stWanted, p_stUpdate->hWork, sizeof(tdstInternalStructurCineinfo));
    }
    p_stWanted->uwIAFlags |= CAM_C_uwIAFlag_NoShiftUntilPosReached;
    stCopy.hWork = p_stWanted;
    CAM_fn_vComputeMovePos(&stCopy);
    if (!(stCopy.p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02) && stCopy.hWork->hSuperObjectTargeted != NULL
        && CAM_g_bNoDynChangeTheta == 0) {
        if ((char)CAM_fn_cDynChangeTheta(&stCopy, &stCopy.stMovePos) != 0)
            CAM_fn_vComputeMovePos(&stCopy);
    }
    R3_CopyWord(&p_stUpdate->stRealWantedPos.xX, &stCopy.stMovePos.xX);
    R3_CopyWord(&p_stUpdate->stRealWantedPos.xY, &stCopy.stMovePos.xY);
    R3_CopyWord(&p_stUpdate->stRealWantedPos.xZ, &stCopy.stMovePos.xZ);
}

/* Bits de cFlags de CAM_fn_cIsWantedPosIncorrect (noms supposés) */
#define CAM_C_cWantedTestVisibility 0x01   /* tester la visibilité depuis le point de référence */
#define CAM_C_cWantedTestCanGo 0x02        /* tester le trajet depuis la position de la caméra */
#define CAM_C_cWantedVisibilityByGo 0x04   /* visibilité testée par CAM_fn_cCameraCantGoFailure */

#define CAM_C_xCantGoExtension 0.3499999940395355f /* allongement du segment testé (supposé) */

/* 0x8e570 : la position voulue *p_stPos est-elle incorrecte ? Trop près du point de référence, invisible
 * depuis lui (selon cFlags), ou inaccessible depuis la caméra (faisceau de segments). */
ubiS32 CAM_fn_cIsWantedPosIncorrect(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos, ubiS8 cFlags)
{
    MTH3D_tdstVector *p_stRef = &p_stUpdate->stReferenceRealPoint;
    ubiS8 (*p_fnTest)(CAM_tdstUpdateCamera *, MTH3D_tdstVector *, MTH3D_tdstVector *);
    MTH_tdxReal xDX = p_stPos->xX - p_stRef->xX;
    MTH_tdxReal xDY = p_stPos->xY - p_stRef->xY;
    MTH_tdxReal xDZ = p_stPos->xZ - p_stRef->xZ;
    MTH_tdxReal xDist = (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));

    if (xDist < p_stUpdate->hWork->xBoundDistMin + CAM_g_stCameraConstants.xMinDistMargin)
        return 1;
    if (cFlags & CAM_C_cWantedTestVisibility) {
        p_fnTest = (cFlags & CAM_C_cWantedVisibilityByGo) ? CAM_fn_cCameraCantGoFailure : CAM_fn_cCameraCantSee;
        if ((char)p_fnTest(p_stUpdate, p_stRef, p_stPos) != 0)
            return 1;
    }
    if (cFlags & CAM_C_cWantedTestCanGo) {
        if ((char)CAM_fn_cSendMultiSegment(p_stUpdate, &p_stUpdate->stCameraPos, p_stPos,
                                           CAM_g_stCameraConstants.xSegmentParamA,
                                           CAM_g_stCameraConstants.xSegmentParamB,
                                           CAM_g_stCameraConstants.swNbSegmentsA, NULL) != 0)
            return 1;
    }
    return 0;
}

/* 0x8e7f0 : la caméra ne peut-elle pas aller de *p_stA vers *p_stB ? Faisceau de segments de A jusqu'un
 * peu au-delà de B (allongé de CAM_C_xCantGoExtension) */
ubiS8 CAM_fn_cCameraCantGoFailure(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH3D_tdstVector stEnd;
    MTH_tdxReal xLength, xInv, xX, xY, xZ;

    stEnd.xY = p_stB->xY - p_stA->xY;
    stEnd.xX = p_stB->xX - p_stA->xX;
    stEnd.xZ = p_stB->xZ - p_stA->xZ;
    xLength = (MTH_tdxReal)sqrt((double)(stEnd.xZ * stEnd.xZ + (stEnd.xX * stEnd.xX + stEnd.xY * stEnd.xY)));
    xLength = xLength + CAM_C_xCantGoExtension;
    xInv = 1.0f / (MTH_tdxReal)sqrt((double)(stEnd.xZ * stEnd.xZ + (stEnd.xX * stEnd.xX + stEnd.xY * stEnd.xY)));
    xX = (stEnd.xX * xInv) * xLength;
    xY = xLength * (xInv * stEnd.xY);
    xZ = xLength * (xInv * stEnd.xZ);
    stEnd.xX = xX;
    stEnd.xY = xY;
    stEnd.xZ = xZ;
    stEnd.xY = xY + p_stA->xY;
    stEnd.xX = xX + p_stA->xX;
    stEnd.xZ = xZ + p_stA->xZ;
    return (ubiS8)CAM_fn_cSendMultiSegment(p_stUpdate, p_stA, &stEnd, CAM_g_stCameraConstants.xSegmentParamA,
                                           CAM_g_stCameraConstants.xSegmentParamB,
                                           CAM_g_stCameraConstants.swNbSegmentsA, NULL);
}

#define CAM_C_xDelayUnit 1000.0f              /* unité de swVisFailureDelay (supposé) */
#define CAM_C_xResetMargin 0.5f               /* marge de remise à zéro de la contrainte (supposé) */
#define CAM_C_xMinAngleRange 0.05000000074505806f /* écart d'angle minimal (supposé) */

/* 0x8caa0 : la contrainte de déplacement après échec de visibilité peut-elle cesser pour la position
 * *p_stPos ? Oui si la caméra est en état normal, si la contrainte dure depuis assez longtemps, si elle
 * n'est pas en vigueur, ou si la position est plus loin de l'origine de l'échec que la position voulue alors
 * (plus une marge). */
ubiS32 CAM_fn_cCanResetConstraintMoveVisFailure(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos)
{
    tdstCineinfo *p_stCineinfo = p_stUpdate->p_stCineinfo;
    MTH3D_tdstVector *p_stOrigin;
    MTH_tdxReal xDelay, xDX, xDY, xDZ, xDist, xFailedDist;

    if (p_stCineinfo->eState == CAM_C_lStateNormal)
        return 1;
    xDelay = (CAM_C_xDelayUnit * (MTH_tdxReal)CAM_g_stCameraConstants.swVisFailureDelay)
             * GAM_g_stEngineStructure.xFrameLength;
    if (!(p_stCineinfo->xCounter4 < xDelay))
        return 1;
    if (!(p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_VisFailure))
        return 1;
    p_stOrigin = &p_stCineinfo->stLastFailedOrigin;
    xDX = p_stPos->xX - p_stOrigin->xX;
    xDY = p_stPos->xY - p_stOrigin->xY;
    xDZ = p_stPos->xZ - p_stOrigin->xZ;
    xDist = (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
    p_stCineinfo = p_stUpdate->p_stCineinfo;
    xDX = p_stCineinfo->stLastFailedWanted.xX - p_stCineinfo->stLastFailedOrigin.xX;
    xDY = p_stCineinfo->stLastFailedWanted.xY - p_stCineinfo->stLastFailedOrigin.xY;
    xDZ = p_stCineinfo->stLastFailedWanted.xZ - p_stCineinfo->stLastFailedOrigin.xZ;
    xFailedDist = (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
    return xDist > CAM_C_xResetMargin + xFailedDist;
}

/* Bits de cFlags de CAM_fnc_IsDirectionCorrect (noms supposés) */
#define CAM_C_cDirNoMovePosTest 0x04          /* ne pas comparer à la position calculée (sauf contrainte : seule
                                                 la position de la caméra est alors comparée) */
#define CAM_C_cDirTestConstraint 0x08         /* tenir compte de la contrainte après échec de visibilité */

/* 0x8dff0 : la direction *p_stDir (depuis le point de référence) donne-t-elle une position acceptable ?
 * Selon cFlags : intervalle d'angle [xAngle, xLimit] assez large et contrainte levée ; puis distance
 * suffisante, position différente de la position calculée et (ou) de la position de la caméra. */
ubiS32 CAM_fnc_IsDirectionCorrect(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stDir, MTH_tdxReal xAngle,
                                  MTH_tdxReal xLimit, ubiS8 cFlags)
{
    ubiS32 lConstraint = cFlags & CAM_C_cDirTestConstraint;
    ubiS32 lNoMovePosTest;
    MTH3D_tdstVector stPos;
    MTH_tdxReal xLength;

    stPos.xY = p_stDir->xY + p_stUpdate->stReferenceRealPoint.xY;
    stPos.xZ = p_stDir->xZ + p_stUpdate->stReferenceRealPoint.xZ;
    stPos.xX = p_stDir->xX + p_stUpdate->stReferenceRealPoint.xX;
    if (lConstraint != 0) {
        if (!(xAngle < xLimit))
            return 0;
        if (xLimit - xAngle < CAM_C_xMinAngleRange)
            return 0;
        if ((char)CAM_fn_cCanResetConstraintMoveVisFailure(p_stUpdate, &stPos) == 0)
            return 0;
    }
    xLength = (MTH_tdxReal)sqrt((double)(p_stDir->xZ * p_stDir->xZ
                                         + (p_stDir->xX * p_stDir->xX + p_stDir->xY * p_stDir->xY)));
    if (xLength < p_stUpdate->hWork->xBoundDistMin + CAM_g_stCameraConstants.xMinDistMargin)
        return 0;
    lNoMovePosTest = cFlags & CAM_C_cDirNoMovePosTest;
    if (lNoMovePosTest == 0
        && CAM_fn_bEqualVectorWithEpsilon(&stPos, &p_stUpdate->stMovePos, CAM_g_stCameraConstants.xEqualPosEpsilon))
        return 0;
    if ((lNoMovePosTest == 0 || lConstraint != 0)
        && CAM_fn_bEqualVectorWithEpsilon(&stPos, &p_stUpdate->stCameraPos, CAM_g_stCameraConstants.xEqualPosEpsilon))
        return 0;
    return 1;
}

/* Bit de DNM_tdstReport.m_cBitField : (rôle supposé) contact */
#define CAM_C_cReportBitContact 0x01
#define CAM_C_ucVolIAFlag_04 0x04
#define CAM_C_cIdealPosTestAll 3              /* tests de CAM_fn_cIsWantedPosIncorrect : visibilité et trajet */
#define CAM_C_cIdealPosTestVisibility 0x01

/* 0x8d560 : caméra trop près du point de référence (sans position ni cible imposées) : si la position
 * voulue est incorrecte, cherche une nouvelle position idéale, sinon force l'échec de visibilité */
void CAM_fn_vTestBadDistance(CAM_tdstUpdateCamera *p_stUpdate)
{
    tdstCineinfo *p_stCineinfo = p_stUpdate->p_stCineinfo;
    ubiU16 uwIAFlags;
    MTH3D_tdstVector stIdealPos;
    MTH_tdxReal xDX, xDY, xDZ;
    ubiS8 cTests;

    if (p_stCineinfo->eState != CAM_C_lStateNormal && p_stCineinfo->eState != CAM_C_lStateNewIdealPos)
        return;
    uwIAFlags = p_stUpdate->hWork->uwIAFlags;
    if ((uwIAFlags & CAM_C_uwIAFlag_ForceTarget) || (uwIAFlags & CAM_C_uwIAFlag_ForcePosition)
        || (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02))
        return;
    xDX = p_stUpdate->stCameraPos.xX - p_stUpdate->stReferenceRealPoint.xX;
    xDY = p_stUpdate->stCameraPos.xY - p_stUpdate->stReferenceRealPoint.xY;
    xDZ = p_stUpdate->stCameraPos.xZ - p_stUpdate->stReferenceRealPoint.xZ;
    if ((MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY))) > p_stUpdate->hWork->xBoundDistMin)
        return;
    if (!(p_stUpdate->p_stReport->m_cBitField & CAM_C_cReportBitContact)
        && !(p_stUpdate->p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_04))
        return;
    if ((char)CAM_fn_cIsWantedPosIncorrect(p_stUpdate, &p_stUpdate->stMovePos, CAM_C_cIdealPosTestAll) == 0)
        return;
    p_stUpdate->p_stCineinfo->xCounter3 = CAM_C_xZero;
    cTests = CAM_C_cIdealPosTestAll;
    if (p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_NoVisibility)
        cTests = (ubiS8)(cTests & ~CAM_C_cIdealPosTestVisibility);
    if ((char)CAM_fn_cFindNewGoodIdealPos(p_stUpdate, &stIdealPos, cTests) != 0) {
        CAM_fn_vMakeAsNewIdealPosition(p_stUpdate, &stIdealPos);
        p_stUpdate->p_stCineinfo->ucPerIAFlags |= CAM_C_ucPerIAFlag_VisFailure;
    } else {
        CAM_fn_vForceFailureVisibility(p_stUpdate);
    }
}

#define CAM_C_xCullingZFar 10000.0f            /* plan lointain du découpage (supposé) */

/* 0x1ba6f0 : met à jour la caméra GLI de la fenêtre lViewport d'après sa caméra : matrice (repère caméra :
 * axes I, K, -J, inversé), mode miroir, focale (celle de travail, sinon la courante) ; si la focale a changé,
 * caméra réajustée à la fenêtre, sinon paramètres de découpage recalculés. Indice hors de [0, 4] : faute. */
void CAM_fn_vActualizeAViewport(ubiS32 lViewport)
{
    tdstEngineStructure *p_stEngine = &GAM_g_stEngineStructure;
    tdstViewportManagement *p_stVM;
    HIE_tdstSuperObject *hCamera;
    MAT_tdstTransformation *p_stGlobal;
    MAT_tdstTransformation stCameraMatrix;
    MTH3D_tdstVector stI, stJ, stK;
    GLI_tdstCamera *p_stGliCamera;
    tdstCineinfo *p_stCineinfo;
    MTH_tdxReal xAspect, xRatio, xFocal;

    p_stVM = (lViewport > 4 || lViewport < 0) ? NULL : &p_stEngine->d_stViewportManagement[lViewport];
    hCamera = p_stVM->hCamera;
    if (hCamera == NULL)
        return;
    p_stGlobal = (MAT_tdstTransformation *)hCamera->hGlobalMatrix;
    MAT_fn_vGetRotationVectors(p_stGlobal, &stI, &stJ, &stK);
    R3_MemMove(&stCameraMatrix, p_stGlobal, sizeof(MAT_tdstTransformation));
    stJ.xX = -stJ.xX;
    stJ.xY = -stJ.xY;
    stJ.xZ = -stJ.xZ;
    MAT_fn_vSetRotationVectors(&stCameraMatrix, &stI, &stK, &stJ);
    MAT_fn_vInvertRotation(&stCameraMatrix, &stCameraMatrix);
    p_stGliCamera = (GLI_tdstCamera *)p_stVM->p_stCamera;
    GLI_xSetCameraMatrix(p_stGliCamera, &stCameraMatrix);
    GLI_xGetCameraAspectAndRatio(p_stGliCamera, &xAspect, &xRatio);
    GLI_fn_vSetCameraMirrorMode(p_stGliCamera, CAM_fn_bGetMirrorFlag(M_hEngineObject(hCamera)->h_Cineinfo));
    p_stCineinfo = M_hEngineObject(hCamera)->h_Cineinfo;
    xFocal = p_stCineinfo->hWork->xFocal;
    if (xFocal == CAM_C_xZero)
        xFocal = p_stCineinfo->hCurrent->xFocal;
    if (xFocal == xAspect) {
        GLI_xSetViewportCamera(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[lViewport], p_stGliCamera);
        GEO_fn_vComputeCameraParametersForCulling(&p_stEngine->a_stViewportAttributes[lViewport], CAM_C_xCullingZFar);
    } else {
        GLI_xSetCameraAspectAndRatio(p_stGliCamera, xFocal, xRatio);
        GLI_xSetViewportCamera(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[lViewport], p_stGliCamera);
        GLI_xAdjustCameraToViewport(p_stEngine->swDisplayDevice, p_stEngine->a_swViewport[lViewport], p_stGliCamera);
    }
}

extern CAM_tdstCameraConstants CAM_g_stSavedCameraConstants;

/* 0x1809d0 : constantes des caméras par défaut, et leur copie de sauvegarde */
void CAM_fn_vLoadCameraConstants(void)
{
    CAM_tdstCameraConstants *p_stConst = &CAM_g_stCameraConstants;

    p_stConst->xSegmentParamA = 0.3499999940395355f;
    p_stConst->xSegmentParamB = 0.3499999940395355f;
    p_stConst->xSegmentParam1 = 0.10000000149011612f;
    p_stConst->xSegmentParam2 = 0.10000000149011612f;
    p_stConst->xConst5 = 0.7853981852531433f;     /* π/4 */
    p_stConst->xConst6 = 0.7853981852531433f;
    p_stConst->xMaxAngleGap = 0.39269909262657166f; /* π/8 */
    p_stConst->xAveragePosTime = 0.4000000059604645f;
    p_stConst->xAverageSpeedTime = 0.4000000059604645f;
    p_stConst->xConst9 = 0.004999999888241291f;
    p_stConst->xMovingSpeedThreshold = 0.009999999776482582f;
    p_stConst->xTurningSpeedThreshold = 0.009999999776482582f;
    p_stConst->xConst12 = 0.7853981852531433f;
    p_stConst->xConst13 = 0.19634954631328583f;   /* π/16 */
    p_stConst->xEqualPosEpsilon = 0.5f;
    p_stConst->xMinDistMargin = 0.05000000074505806f;
    p_stConst->xConst16 = 5.0f;
    p_stConst->swNbSegmentsA = 3;
    p_stConst->swNbSegments = 1;
    p_stConst->swConst19 = 4;
    p_stConst->swBetterPosDelay = 20;
    p_stConst->swVisFailureDelay = 60;
    p_stConst->swConst22 = 60;
    p_stConst->a9_xConst30[0] = 3.0f;
    p_stConst->a9_xConst30[1] = 10.0f;
    p_stConst->a9_xConst30[2] = 1.5f;
    p_stConst->a9_xConst30[3] = 3.0f;
    p_stConst->a9_xConst30[4] = 3.0f;
    p_stConst->a9_xConst30[5] = 0.0f;
    p_stConst->a9_xConst30[6] = 4.0f;
    p_stConst->a9_xConst30[7] = 10.0f;
    p_stConst->a9_xConst30[8] = 1.0f;
    p_stConst->xMechanicsUnknown64 = 1.0f;
    p_stConst->xMechanicsUnknown74 = 1.0f;
    p_stConst->swFlags = 0;
    R3_MemMove(&CAM_g_stSavedCameraConstants, p_stConst, sizeof(CAM_tdstCameraConstants));
}

#define CAM_C_xAxisEpsilon 9.999999747378752e-05f

/* *p_stDst := vecteur normé (1 / norme × v) */
static void CAM_fn_vNormalizeInto(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    MTH_tdxReal xInv = 1.0f / (MTH_tdxReal)sqrt((double)(p_stSrc->xZ * p_stSrc->xZ
                                                          + (p_stSrc->xX * p_stSrc->xX + p_stSrc->xY * p_stSrc->xY)));
    MTH_tdxReal xX = xInv * p_stSrc->xX, xY = xInv * p_stSrc->xY, xZ = xInv * p_stSrc->xZ;

    p_stDst->xX = xX;
    p_stDst->xY = xY;
    p_stDst->xZ = xZ;
}

/* 0x7ce40 : axe de référence de la caméra (*p_stAxis) et axe vertical de référence (stRefAxisZ). Axes
 * imposés : ceux des informations de caméra, normés (nuls : remplacés par -Y et Z) ; second acteur visé :
 * direction du point de référence vers le second point, Z ; sinon opposé de l'axe de visée de l'acteur. */
void CAM_fn_vComputeRefAxis(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stAxis)
{
    MTH3D_tdstVector stZero;

    if (CAM_g_bForceAxis != 0) {
        stZero = (MTH3D_tdstVector){ CAM_C_xZero, CAM_C_xZero, CAM_C_xZero };
        if (CAM_fn_bEqualVectorWithEpsilon(&p_stUpdate->p_stCineinfo->stForceRefAxisY, &stZero, CAM_C_xAxisEpsilon)) {
            p_stUpdate->p_stCineinfo->stForceRefAxisY.xX = CAM_C_xZero;
            p_stUpdate->p_stCineinfo->stForceRefAxisY.xY = CAM_C_xMinusOne;
            p_stUpdate->p_stCineinfo->stForceRefAxisY.xZ = CAM_C_xZero;
            R3_CopyWord(&p_stAxis->xX, &p_stUpdate->p_stCineinfo->stForceRefAxisY.xX);
            R3_CopyWord(&p_stAxis->xY, &p_stUpdate->p_stCineinfo->stForceRefAxisY.xY);
            R3_CopyWord(&p_stAxis->xZ, &p_stUpdate->p_stCineinfo->stForceRefAxisY.xZ);
        } else {
            CAM_fn_vNormalizeInto(p_stAxis, &p_stUpdate->p_stCineinfo->stForceRefAxisY);
        }
        if (CAM_fn_bEqualVectorWithEpsilon(&p_stUpdate->p_stCineinfo->stForceRefAxisZ, &stZero, CAM_C_xAxisEpsilon)) {
            p_stUpdate->p_stCineinfo->stForceRefAxisZ.xX = CAM_C_xZero;
            p_stUpdate->p_stCineinfo->stForceRefAxisZ.xY = CAM_C_xZero;
            p_stUpdate->p_stCineinfo->stForceRefAxisZ.xZ = 1.0f;
        } else {
            CAM_fn_vNormalizeInto(&p_stUpdate->stRefAxisZ, &p_stUpdate->p_stCineinfo->stForceRefAxisZ);
        }
        return;
    }
    if (p_stUpdate->hWork->hSecondSuperObjectTargeted != NULL) {
        p_stAxis->xX = p_stUpdate->stSecondPoint.xX - p_stUpdate->stReferencePoint.xX;
        p_stAxis->xY = p_stUpdate->stSecondPoint.xY - p_stUpdate->stReferencePoint.xY;
        p_stAxis->xZ = p_stUpdate->stSecondPoint.xZ - p_stUpdate->stReferencePoint.xZ;
        CAM_fn_vNormalizeInto(p_stAxis, p_stAxis);
        p_stUpdate->stRefAxisZ = (MTH3D_tdstVector){ CAM_C_xZero, CAM_C_xZero, 1.0f };
        return;
    }
    CAM_fn_vGetPersoSightAxis(p_stUpdate, p_stAxis, &p_stUpdate->stRefAxisZ);
    p_stUpdate->stRefAxisZ = (MTH3D_tdstVector){ CAM_C_xZero, CAM_C_xZero, 1.0f };
    p_stAxis->xX = -p_stAxis->xX;
    p_stAxis->xY = -p_stAxis->xY;
    p_stAxis->xZ = -p_stAxis->xZ;
}
