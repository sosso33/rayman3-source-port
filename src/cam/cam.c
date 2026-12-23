/*
 * cam.c — module CAM : accesseurs des informations de caméra, angles, projection, objets transparents
 * fonctions de l'IA, viewports, mise à jour des caméras.
 * Tout le module tient dans ce fichier : le banc relie à l'original tout appel qui sort d'un fichier.
 * Globales : src/cam/globals.tsv.
 *
 * EN: cam.c — CAM module: accessors of the camera information, angles, projection, transparent objects
 * AI functions, viewports, camera updates.
 * The whole module is in this file: the test bench links to the original any call that leaves a file.
 * Globals: src/cam/globals.tsv.
 */
#include "cam.h"
#include "../platform/r3_port.h"

/* Fonctions et globales d'autres modules (déclarées ici et non dans l'en-tête partagé)
 * EN: Functions and globals of other modules (declared here and not in the shared header) */
ubiU8 fn_ucGetConditionUltraOperator(ubiS32 eCondId);
#include "../wp/wp_types.h"
ubiS32 MSWay_fn_lGetCurrentIndexInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lGetNumberWayPointInPath(tdstMSWay *p_stMSWay);
ubiS32 MSWay_fn_lIncrementCurrentIndexInPath(tdstMSWay *p_stMSWay, int iIncrement);
WP_tdstWayPoint *MSWay_fn_hGetWayPointOfPath(tdstMSWay *p_stMSWay, int iIndex);
void WP_fnv_WayPoint_GetVertex(WP_tdstWayPoint *hWP, MTH3D_tdstVector *p_stVertex);
MTH_tdxReal WP_fnx_WayPoint_GetRadius(WP_tdstWayPoint *hWP);
void CAM_fn_vFillVectorArray(CAM_tdstUpdateCamera *p_stUpdate, ubiS8 cFlags);

#define CAM_C_xZero 0.0f
#define CAM_C_xPi 3.1415927410125732f      /* 0x40490fdb */
#define CAM_C_x2Pi 6.2831854820251465f     /* 0x40c90fdb */

/* 0x17faf0 */
ACP_tdxBool CAM_fn_bCineInfoGetIsDebugCamera(tdstInternalStructurCineinfo *p_stInternal)
{
    return p_stInternal->bDebugCamera;
}

/* 0x8bad0 : les deux points sont-ils à une distance au plus égale à xEpsilon ? (comparaison des carrés ;
 * vrai aussi si la distance est NaN)
 * EN: are the two points at a distance of at most xEpsilon? (comparison of the squares; also true if the
 * distance is NaN) */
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

/* 0x1ba9b0 : un super-objet est une caméra si c'est un acteur doté d'informations de caméra
 * EN: a superobject is a camera if it is an actor with camera information */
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
 * Si V.N vaut ±0, V est recopié tel quel (bits, composante par composante).
 * EN: projection of the vector onto the plane of (unit) normal p_stNormal: V - (V.N) N.
 * If V.N is ±0, V is copied as is (bits, component by component). */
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

/* 0x17ee10 : remet à zéro l'indicateur « transparence croissante » de chaque objet transparent
 * EN: resets the "increasing transparency" indicator of each transparent object */
void CAM_fn_vResetArrayOfTransparentSuperObject(tdstCineinfo *p_stCineInfo)
{
    tdstTransparentSuperObjectForCamera *p_stItem = p_stCineInfo->a10_stTransparentSuperObjectForCamera;
    tdstTransparentSuperObjectForCamera *p_stEnd = p_stItem + p_stCineInfo->xNumberOfTransparentSuperObjectForCamera;

    for (; p_stItem < p_stEnd; p_stItem++)
        p_stItem->bIncrease = 0;
}

/* 0x17ec00 : rend aux objets rendus transparents leur masque d'affichage et leur transparence d'origine.
 * Le super-objet est relu après la première écriture (elle pourrait le recouvrir).
 * EN: gives the objects made transparent their original display mask and transparency back.
 * The superobject is re-read after the first write (it could overlap it). */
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

/* 0x8b820 : ramène un angle dans [0, 2π[ (une seule correction de 2π)
 * EN: brings an angle into [0, 2π[ (a single 2π correction) */
MTH_tdxReal CAM_fn_xSetAngleInInterval02Pi(MTH_tdxReal xAngle)
{
    if (xAngle < CAM_C_xZero)
        return CAM_C_x2Pi + xAngle;
    if (xAngle < CAM_C_x2Pi)
        return xAngle;
    return xAngle - CAM_C_x2Pi;
}

/* 0x8b890 : ramène un angle dans ]-π, π] (une seule correction de 2π)
 * EN: brings an angle into ]-π, π] (a single 2π correction) */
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
 * L'original laisse dans r3 le pointeur de destination à la fin de la copie : on le renvoie.
 * EN: copy by 32-bit words, then the 0 to 3 remaining bytes. Defect of the original preserved:
 * the remaining bytes are taken 4 apart (source and destination advance by 4 per copied byte).
 * A negative size is not expected (it copies "(ubiU32)lSize" bytes 4 apart).
 * The original leaves in r3 the destination pointer at the end of the copy: we return it. */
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
 * paramètres (fn_p_stEvalTree) et rend le nœud suivant. La caméra visée est « l'ultra-opérateur » du nœud.
 * EN: ======== AI functions and procedures ========
 * An AI function receives the superobject that executes it and the node that follows its own; it evaluates
 * its parameters (fn_p_stEvalTree) and returns the next node. The targeted camera is the node's
 * "ultra-operator". */
/* Identifiants des fonctions et procédures traitées ici (valeur du nœud précédent)
 * EN: Identifiers of the functions and procedures handled here (value of the preceding node) */
#define CAM_C_eFuncSetMirrorFlag 411          /* écriture du drapeau de miroir | EN: write of the mirror flag */
#define CAM_C_eFuncGetMirrorFlag 412          /* lecture du drapeau de miroir | EN: read of the mirror flag */
#define CAM_C_eProcSaveConstants 617          /* constantes courantes -> sauvegarde | EN: current constants -> save */
#define CAM_C_eProcRestoreConstants 618       /* sauvegarde -> constantes courantes | EN: save -> current constants */

#define CAM_C_lConstantsSize ((ubiS32)sizeof(CAM_tdstCameraConstants))

/* Super-objet désigné par l'ultra-opérateur d'une fonction de l'IA
 * EN: Superobject designated by the ultra-operator of an AI function */
static HIE_tdstSuperObject *CAM_fn_hGetFunctionPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hPerso;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetFunctionUltraOperator(p_stNode[-1].lParam), hSO, &hPerso);
    return hPerso;
}

/* Même chose pour une procédure | EN: Same thing for a procedure */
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

/* Copie d'un vecteur mot à mot | EN: Word-by-word copy of a vector */
static void CAM_fn_vCopyVectorBits(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* 0x7f0b0 : mode de caméra du moteur = valeur du paramètre | EN: camera mode of the engine = value of the parameter */
tdstNodeInterpret *CAM_fn_p_stCameraMode(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);

    GAM_g_stEngineStructure.ucCameraMode = (ubiU8)stParam.uParam.lValue;
    return p_stNext;
}

/* 0x7fa00 : réinitialise complètement les informations de la caméra
 * EN: completely reinitializes the camera information */
tdstNodeInterpret *CAM_fn_p_stReset(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetProcedurePerso(hSO, p_stNode);

    CAM_fn_vInitCompleteCineinfo(CAM_M_hCineinfo(hCamera));
    return p_stNode;
}

/* 0x7fcb0 : sauvegarde (617) ou restaure (618) les constantes des caméras
 * EN: saves (617) or restores (618) the camera constants */
tdstNodeInterpret *CAM_fn_p_stConstants(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;

    if (eProcId == CAM_C_eProcRestoreConstants)
        CAM_memcpy(&CAM_g_stCameraConstants, &CAM_g_stSavedCameraConstants, CAM_C_lConstantsSize);
    else if (eProcId == CAM_C_eProcSaveConstants)
        CAM_memcpy(&CAM_g_stSavedCameraConstants, &CAM_g_stCameraConstants, CAM_C_lConstantsSize);
    return p_stNode;
}

/* 0x7d9c0 : rend le drapeau de transparence de la caméra | EN: returns the camera's transparency flag */
tdstNodeInterpret *CAM_fn_p_stGetSetTransparencyFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                     tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetFunctionPerso(hSO, p_stNode);

    CAM_fn_vSetIntegerResult(p_stParam, CAM_fn_ucGetTransparencyFlag(CAM_M_hCineinfo(hCamera)));
    return p_stNode;
}

/* 0x7e100 : rend le type de caméra du secteur où se trouve l'acteur
 * EN: returns the camera type of the sector where the actor is */
tdstNodeInterpret *CAM_fn_p_stGetSectorCameraType(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                  tdstGetSetParam *p_stParam)
{
    HIE_tdstSuperObject *hPerso = CAM_fn_hGetFunctionPerso(hSO, p_stNode);
    HIE_tdstSuperObject *hSector = fn_h_SectInfoGetCurrentSector(M_hEngineObject(hPerso)->h_SectInfo);

    CAM_fn_vSetIntegerResult(p_stParam, (ubiS8)fn_cGetSectorCameraType(hSector));
    return p_stNode;
}

/* 0x7efc0 : drapeau de transparence = paramètre | EN: transparency flag = parameter */
tdstNodeInterpret *CAM_fn_p_stCameraSetTransparencyFlag(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);

    CAM_fn_vSetTransparencyFlag(p_stCineinfo, (ubiU8)stParam.uParam.lValue);
    return p_stNext;
}

/* 0x7f750 : revient à l'état normal (en reprenant les paramètres de visibilité s'ils étaient en vigueur)
 * EN: returns to the normal state (restoring the visibility parameters if they were in force) */
tdstNodeInterpret *CAM_fn_p_stForceNormalState(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));

    if (p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility)
        CAM_fn_vSetCineinfoCurrentFromVisibility(p_stCineinfo);
    p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_VisFailure;
    p_stCineinfo->eState = CAM_C_lStateNormal;
    return p_stNode;
}

/* 0x7ffa0 : affichage des informations de la caméra (1 : oui, 0 : non, autre : inchangé)
 * EN: display of the camera information (1: yes, 0: no, other: unchanged) */
tdstNodeInterpret *CAM_fn_p_stShowInfo(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, &stParam);

    if (stParam.uParam.lValue == 1)
        p_stCineinfo->ucPerIAFlags |= CAM_C_ucPerIAFlag_ShowInfo;
    else if (stParam.uParam.lValue == 0)
        p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_ShowInfo;
    return p_stNext;
}

/* 0x7dcd0 : cible courante de la caméra (celle de ses données de pilotage), si elle a une mécanique
 * EN: current target of the camera (that of its piloting data), if it has mechanics */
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

/* 0x807d0 : active ou désactive la caméra (paramètres : mode, activation)
 * EN: activates or deactivates the camera (parameters: mode, activation) */
tdstNodeInterpret *CAM_fn_p_stActivate(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    ubiS32 lMode;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    CAM_fn_vActivateCamera(p_stCineinfo, lMode, stParam.uParam.lValue != 0);
    return p_stNode;
}

/* 0x7d880 : lit (412) ou écrit (411) le drapeau de miroir de la caméra ; l'écriture le rend aussi
 * EN: reads (412) or writes (411) the camera's mirror flag; the write also returns it */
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

#define CAM_C_lGLICameraMode 103             /* mode des caméras GLI créées pour les viewports
                                              * EN: mode of the GLI cameras created for the viewports */
#define CAM_C_xViewportAspect 1.5f
#define CAM_C_xViewportRatio 0.75f

/* Gestion d'un viewport ; NULL hors de 0 … CAM_C_lMaxViewport (l'original la déréférence quand même)
 * EN: Management of a viewport; NULL outside 0 … CAM_C_lMaxViewport (the original dereferences it anyway) */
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

/* 0x1ba8d0 : invalide les viewports 3 … 0 dont la caméra n'est pas dans la partie fixe
 * EN: invalidates viewports 3 … 0 whose camera is not in the fixed part */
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

/* 0x1baa30 : crée les caméras GLI des viewports et charge les constantes des caméras
 * EN: creates the GLI cameras of the viewports and loads the camera constants */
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

/* ======== Accès à la mécanique des acteurs ======== | EN: ======== Access to the actors' mechanics ======== */

/* Mécanique d'un acteur (NULL s'il n'en a pas) | EN: Mechanics of an actor (NULL if it has none) */
static DNM_stDynamics *CAM_fn_p_stGetDynamics(HIE_tdstSuperObject *hSO)
{
    tdstDynam *p_stDynam = M_hEngineObject(hSO)->h_Dynam;

    if (p_stDynam == NULL)
        return NULL;
    return fn_p_stDynamGetDynamics(p_stDynam);
}

/* Compte rendu de la mécanique d'un acteur (NULL s'il n'en a pas)
 * EN: Report of an actor's mechanics (NULL if it has none) */
static DNM_tdstReport *CAM_fn_p_stGetReport(HIE_tdstSuperObject *hSO)
{
    DNM_stDynamics *p_stDynamics = CAM_fn_p_stGetDynamics(hSO);

    if (p_stDynamics == NULL)
        return NULL;
    return p_stDynamics->m_pstReport;
}

/* 0x8bfa0 : plate-forme qui porte l'acteur, s'il est sur une plate-forme
 * EN: platform that carries the actor, if it is on a platform */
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

/* 0x8c050 : l'acteur est-il au sol ? Si oui, rend la normale du sol
 * EN: is the actor on the ground? If so, returns the ground normal */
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

/* 0x8c140 : l'acteur tourne-t-il (vitesse angulaire au-delà du seuil) ? Rend la vitesse si oui, 0 sinon
 * EN: is the actor turning (angular speed above the threshold)? Returns the speed if so, 0 otherwise */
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

/* Place la translation d'une matrice (une matrice identité devient une simple translation)
 * EN: Sets the translation of a matrix (an identity matrix becomes a simple translation) */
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
 * son secteur
 * EN: places the camera (global and local matrices), cancels its speed; outside a transition, updates its
 * sector */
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

/* 0x8c360 : oriente la caméra vers la cible (axes recalculés, matrices locale et globale)
 * EN: orients the camera toward the target (axes recomputed, local and global matrices) */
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

/* ======== Initialisation et libération ======== | EN: ======== Initialization and freeing ======== */

/* Codes d'erreur du module CAM (Erm) | EN: Error codes of the CAM module (Erm) */
#define CAM_C_uwErmModule 48
#define CAM_C_uwErrNoEngineObject 14
#define CAM_C_uwErrNoCineinfo 15

static void CAM_fn_vReportError(ubiU16 uwError)
{
    Erm_fn_ClearLastError(0);
    Erm_fn_v_UpdateLastError(CAM_C_uwErmModule, GAM_g_ucModuleId, 0, uwError, -1, 255, 255, NULL);
}

/* 0x17fcb0 : désinitialisation : ne fait que signaler un objet ou des informations de caméra absents
 * EN: deinitialization: only reports a missing object or camera information */
void CAM_fn_vCineinfoDesinit(tdstEngineObject *p_stObject, ubiS32 eInit)
{
    (void)eInit;
    if (p_stObject == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoEngineObject);
    if (p_stObject->h_Cineinfo == NULL)
        CAM_fn_vReportError(CAM_C_uwErrNoCineinfo);
}

/* ======== Paramètres de la caméra ======== | EN: ======== Camera parameters ======== */

/* 0x81520 : active ou désactive la caméra. lMode 1 : seulement les paramètres de travail (recopiés d'abord
 * des paramètres courants) ; sinon les paramètres courants, de visibilité et de travail. Une caméra
 * désactivée perd son viewport.
 * EN: activates or deactivates the camera. lMode 1: only the working parameters (copied first from the current
 * parameters); otherwise the current, visibility and working parameters. A deactivated camera loses its
 * viewport. */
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
 * p_uwWork (après recopie des paramètres courants dans les paramètres de travail) ; sinon dans les trois.
 * EN: sets (lSet) or removes bits in flags of the camera. lMode 1: only in p_uwWork (after copying the current
 * parameters into the working parameters); otherwise in all three. */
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

/* Changement d'un paramètre réel (lHow) | EN: Change of a float parameter (lHow) */
#define CAM_C_lChangeRestoreInit (-1)        /* valeur initiale | EN: initial value */
#define CAM_C_lChangeAdd 0                   /* valeur en vigueur + xValue | EN: value in force + xValue */
#define CAM_C_lChangeSet 1                   /* xValue */

/* 0x81630 : change un paramètre réel de la caméra. lMode 1 : seulement le paramètre de travail ; sinon le
 * courant, celui de visibilité et celui de travail. Un lHow inconnu donne 0.
 * EN: changes a float parameter of the camera. lMode 1: only the working parameter; otherwise the current one,
 * the visibility one and the working one. An unknown lHow gives 0. */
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

/* ======== Mise à jour d'une caméra (CAM_tdstUpdateCamera) ========
 * EN: ======== Updating a camera (CAM_tdstUpdateCamera) ======== */

/* Options de la recherche d'une nouvelle position idéale (CAM_fn_cFindNewGoodIdealPos ; rôles inconnus)
 * EN: Options of the search for a new ideal position (CAM_fn_cFindNewGoodIdealPos; unknown roles) */
#define CAM_C_cFindPos_01 0x01
#define CAM_C_cFindPos_02 0x02
#define CAM_C_cFindPos_04 0x04
#define CAM_C_cFindPos_08 0x08

/* Inverse le signe des trois composantes (bit de signe, sans calcul flottant)
 * EN: Inverts the sign of the three components (sign bit, without floating-point computation) */
static void CAM_fn_vNegateVectorBits(MTH3D_tdstVector *p_stVector)
{
    *(ubiU32 *)&p_stVector->xX ^= 0x80000000u;
    *(ubiU32 *)&p_stVector->xY ^= 0x80000000u;
    *(ubiU32 *)&p_stVector->xZ ^= 0x80000000u;
}

/* 0x8cdf0 : comme CAM_fn_vComputeCineinfoWorkForAPosition, mais sur les paramètres courants
 * EN: like CAM_fn_vComputeCineinfoWorkForAPosition, but on the current parameters */
void CAM_fn_vComputeCineinfoCurrentForAPosition(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos)
{
    tdstInternalStructurCineinfo *hSavedWork = p_stUpdate->hWork;

    p_stUpdate->hWork = p_stUpdate->hCurrent;
    CAM_fn_vComputeCineinfoWorkForAPosition(p_stUpdate, p_stPos);
    p_stUpdate->hWork = hSavedWork;
}

/* 0x7bb30 : position de déplacement, recalculée si theta a dû changer (cible présente, changement permis)
 * EN: movement position, recomputed if theta had to change (target present, change allowed) */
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

/* 0x8e700 : la caméra ne voit-elle pas de p_stA à p_stB ? (faisceau de segments)
 * EN: does the camera fail to see from p_stA to p_stB? (bundle of segments) */
ubiS8 CAM_fn_cCameraCantSee(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    if (CAM_g_bTestStaticWorld)
        CAM_fn_vResetArrayOfTransparentSuperObject(p_stUpdate->p_stCineinfo);
    return (ubiS8)CAM_fn_cSendMultiSegment(p_stUpdate, p_stA, p_stB, CAM_g_stCameraConstants.xSegmentParam1,
                                    CAM_g_stCameraConstants.xSegmentParam2, CAM_g_stCameraConstants.swNbSegments,
                                    p_stUpdate->p_stCineinfo);
}

/* 0x8d7f0 : cherche une nouvelle position idéale ; trouvée, la caméra passe en échec de visibilité et la
 * retient
 * EN: looks for a new ideal position; if found, the camera switches to visibility failure and retains it */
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

/* 0x8d710 : en échec de visibilité, place la caméra à la position retenue et en fait la position idéale
 * EN: in visibility failure, places the camera at the retained position and makes it the ideal position */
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

/* 0x8e460 : position = point de référence + direction, si elle est correcte
 * EN: position = reference point + direction, if it is correct */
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
 * de travail, recopiés des paramètres courants)
 * EN: Complete computation of the wanted position of a camera (update structure initialized on the working
 * parameters, copied from the current parameters) */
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

/* 0x8a910 : place immédiatement la caméra à sa meilleure position
 * EN: immediately places the camera at its best position */
void CAM_fn_vForceBestPosition(HIE_tdstSuperObject *hCamera)
{
    CAM_tdstUpdateCamera stUpdate;

    CAM_fn_vComputeBestPosition(hCamera, &stUpdate);
    if (stUpdate.hCurrent->hSuperObjectTargeted != NULL) {
        CAM_fn_vForceFailureVisibility(&stUpdate);
        CAM_fn_vComputeFailureVisibility(&stUpdate);
    }
}

/* 0x7ab70 : contraintes de déplacement (après échec de visibilité, ou coupure d'angle)
 * EN: movement constraints (after visibility failure, or angle cut) */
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

/* 0x8cff0 : la caméra est-elle prise entre deux obstacles opposés ? Si oui, cherche une autre position idéale
 * EN: is the camera caught between two opposite obstacles? If so, looks for another ideal position */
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

/* Super-objet d'un canal d'animation de l'acteur (NULL s'il n'a pas de canaux)
 * EN: Superobject of an animation channel of the actor (NULL if it has no channels) */
static HIE_tdstSuperObject *CAM_fn_hGetChannelSuperObject(HIE_tdstSuperObject *hPerso, ubiU8 ucChannel)
{
    tdstAChannel *d_stChannels = M_hEngineObject(hPerso)->h_3dData->hArrayOfChannels;

    return d_stChannels != NULL ? d_stChannels[ucChannel].hSuperObject : NULL;
}

/* 0x8b6c0 : axes de l'acteur visé (ou de son canal) : p_stSight = -(axe Y de sa matrice globale),
 * p_stUp (facultatif) = axe Z
 * EN: axes of the aimed actor (or of its channel): p_stSight = -(Y axis of its global matrix),
 * p_stUp (optional) = Z axis */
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
 * (même priorité de collision que la caméra, ou marqué comme obstacle) ?
 * EN: does the segment from p_stA to p_stB touch an actor of the sector that is an obstacle to the camera
 * (same collision priority as the camera, or marked as an obstacle)? */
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

/* ======== Fonctions de l'IA (suite) ======== | EN: ======== AI functions (continued) ======== */

/* 0x7d540 : coordonnées dans le viewport de la caméra d'un point du monde
 * EN: coordinates in the camera's viewport of a world point */
tdstNodeInterpret *CAM_fn_p_GetViewportCoordinates(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                   tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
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
 * (si elle est en vigueur) ou courant
 * EN: Parameter set designated by lWhich: 1 = in force (working or current), -1 = initial, other = visibility
 * (if it is in force) or current */
static tdstInternalStructurCineinfo *CAM_fn_p_stSelectInternal(tdstCineinfo *p_stCineinfo, ubiS32 lWhich)
{
    if (lWhich == 1)
        return (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_Work) ? p_stCineinfo->hWork : p_stCineinfo->hCurrent;
    if (lWhich == -1)
        return p_stCineinfo->hInit;
    return (p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility) ? p_stCineinfo->hVisibility
                                                                       : p_stCineinfo->hCurrent;
}

/* 0x7e1f0 : viewport de la caméra (paramètre : jeu de paramètres, voir CAM_fn_p_stSelectInternal)
 * EN: viewport of the camera (parameter: parameter set, see CAM_fn_p_stSelectInternal) */
tdstNodeInterpret *CAM_fn_p_stGetTypeOfViewport(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                tdstGetSetParam *p_stParam)
{
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetFunctionPerso(hSO, p_stNode));
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    tdstInternalStructurCineinfo *p_stInternal = CAM_fn_p_stSelectInternal(p_stCineinfo, p_stParam->uParam.lValue);

    CAM_fn_vSetIntegerResult(p_stParam, p_stInternal->eTypeOfViewport);
    return p_stNext;
}

/* Objet moteur d'un super-objet acteur (NULL sinon) | EN: Engine object of an actor superobject (NULL otherwise) */
static tdstEngineObject *CAM_fn_p_stGetActorObject(HIE_tdstSuperObject *hSO)
{
    if (hSO == NULL || hSO->ulTypeOfLinkedObject != HIE_C_ulActor)
        return NULL;
    return M_hEngineObject(hSO);
}

/* 0x7e350 : acteur visé par la caméra (paramètre : jeu de paramètres)
 * EN: actor aimed at by the camera (parameter: parameter set) */
tdstNodeInterpret *CAM_fn_p_stGetTargetedSuperObject(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                     tdstGetSetParam *p_stParam)
{
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetFunctionPerso(hSO, p_stNode));
    tdstNodeInterpret *p_stNext = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    tdstInternalStructurCineinfo *p_stInternal = CAM_fn_p_stSelectInternal(p_stCineinfo, p_stParam->uParam.lValue);

    p_stParam->uParam.pValue = CAM_fn_p_stGetActorObject(p_stInternal->hSuperObjectTargeted);
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNext;
}

/* 0x808e0 : change le canal visé (paramètres : mode, comment, canal). Comment : 0 = aucun canal (-1),
 * -1 = canal initial, > 0 = canal donné. Mode 1 : paramètres de travail seulement.
 * EN: changes the aimed channel (parameters: mode, how, channel). How: 0 = no channel (-1), -1 = initial
 * channel, > 0 = given channel. Mode 1: working parameters only. */
tdstNodeInterpret *CAM_fn_p_stChangeChannel(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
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
 * l'adresse 0 : reproduit.
 * EN: target that the camera would compute for its aimed actor (computed on a copy of the working parameters,
 * dynamic target forbidden during the computation). Without an aimed actor, the original reads the vector at
 * address 0: reproduced. */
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

/* Identifiants de CAM_fn_p_stGetCameraOfViewport | EN: Identifiers of CAM_fn_p_stGetCameraOfViewport */
#define CAM_C_eFuncGetCameraOfViewport 404    /* viewport en paramètre | EN: viewport as parameter */
#define CAM_C_eFuncGetMainCamera 405          /* viewport 0 */
#define CAM_C_uwAIErrUnknownFunction 39

/* Acteur caméra d'un viewport (NULL si pas de caméra, ou si ce n'est pas un acteur)
 * EN: Camera actor of a viewport (NULL if no camera, or if it is not an actor) */
static tdstEngineObject *CAM_fn_p_stGetViewportCameraObject(ubiS32 lViewport)
{
    if (CAM_fn_hGetActiveCamera(lViewport) == NULL)
        return NULL;
    if (CAM_fn_hGetActiveCamera(lViewport)->ulTypeOfLinkedObject != HIE_C_ulActor)
        return NULL;
    return M_hEngineObject(CAM_fn_hGetActiveCamera(lViewport));
}

/* 0x7df70 : caméra d'un viewport (404 : viewport en paramètre ; 405 : viewport 0)
 * EN: camera of a viewport (404: viewport as parameter; 405: viewport 0) */
tdstNodeInterpret *CAM_fn_p_stGetCameraOfViewport(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                  tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;

    if (eFuncId == CAM_C_eFuncGetMainCamera) {
        p_stParam->uParam.pValue = CAM_fn_p_stGetViewportCameraObject(0);
    } else if (eFuncId == CAM_C_eFuncGetCameraOfViewport) {
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
        p_stParam->uParam.pValue = CAM_fn_p_stGetViewportCameraObject(p_stParam->uParam.lValue);
    } else {
        fn_vOnAIErm_M_UpdateLastError(CAM_C_uwAIErrUnknownFunction, NULL);
        return p_stNode;
    }
    p_stParam->eType = AI_C_eGetSetTypePerso;
    return p_stNode;
}

/* Identifiants de CAM_fn_p_stChangeVectorParameter | EN: Identifiers of CAM_fn_p_stChangeVectorParameter */
#define CAM_C_eProcChangeShiftTarget 570
#define CAM_C_eProcChangeShiftPos 571

/* 0x81190 : change le décalage de cible (570) ou de position (571) ; paramètres : mode, comment, vecteur
 * EN: changes the target offset (570) or position offset (571); parameters: mode, how, vector */
tdstNodeInterpret *CAM_fn_p_stChangeVectorParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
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
 * initial, > 0 = acteur donné. Mode 1 : paramètres de travail seulement.
 * EN: changes the aimed actor (parameters: mode, how, actor). How: 0 = none, -1 = initial actor, > 0 = given
 * actor. Mode 1: working parameters only. */
tdstNodeInterpret *CAM_fn_p_stChangeTgtPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    tdstInternalStructurCineinfo *p_stTarget;
    HIE_tdstSuperObject *hTargeted;
    ubiS32 lMode, lHow;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lHow = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hTargeted = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame);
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

/* ======== Liste des caméras, gestion par trame ======== | EN: ======== Camera list, per-frame management ======== */

/* 0x17f740 : ajoute la caméra en fin de la liste des caméras du moteur. (L'original isole d'abord le maillon,
 * qu'il vient de remettre à zéro : sans effet, omis.)
 * EN: adds the camera at the end of the engine's camera list. (The original first isolates the link, which it
 * has just reset to zero: no effect, omitted.) */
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
 * viewports valides 3 … 0
 * EN: processes the hierarchy of each active camera (or one with a viewport), then updates the valid viewports
 * 3 … 0 */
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

/* ======== Transparence des objets masquants ======== | EN: ======== Transparency of occluding objects ======== */

#define CAM_C_xOpaqueLevel 255.0f
#define CAM_C_lDrawMaskTransparencyBit 0x8   /* bit de lDrawModeMask retiré pour rendre l'objet transparent
                                              * EN: bit of lDrawModeMask removed to make the object transparent */

/* 0x17ecb0 : fait évoluer la transparence des objets masquants (vers fTransparency s'ils masquent encore,
 * vers l'opacité sinon) et l'applique. Un objet redevenu opaque est retiré, et le traitement s'arrête là.
 * EN: evolves the transparency of the occluding objects (toward fTransparency if they still occlude, toward
 * opacity otherwise) and applies it. An object that has become opaque again is removed, and processing stops
 * there. */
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

/* ======== Mise à jour d'une caméra (suite) ======== | EN: ======== Updating a camera (continued) ======== */

/* 0x8cc70 : fait de p_stPos la nouvelle position idéale : angles et distances courants recalculés pour elle
 * et recopiés dans les paramètres de travail, position de déplacement recalculée, échec mémorisé
 * EN: makes p_stPos the new ideal position: current angles and distances recomputed for it and copied into the
 * working parameters, movement position recomputed, failure stored */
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
 * décalages d'angle s'ils s'appliquent) ; bAlphaBounded indique si alpha a été borné
 * EN: alpha and theta angles of the camera between two vectors, bounded around the wanted angles (with the
 * angle offsets if they apply); bAlphaBounded tells whether alpha was bounded */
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

/* ======== Angles et moyennes ======== | EN: ======== Angles and averages ======== */

#define CAM_C_xPiOver2 1.5707963705062866f     /* 0x3fc90fdb */

/* 0x8b910 : angles horizontal (alpha) et vertical (theta) de B vu de A, ramenés dans [0, 2π[ ; un theta au-delà
 * de ±π/2 est replié (π - theta ou -π - theta)
 * EN: horizontal (alpha) and vertical (theta) angles of B seen from A, brought into [0, 2π[; a theta beyond
 * ±π/2 is folded (π - theta or -π - theta) */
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
 * interpolés entre les deux selon xApexRatio
 * EN: reference point = position of the aimed actor; with a second aimed actor, points interpolated between
 * the two according to xApexRatio */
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
 * xMaxTime (les vecteurs nuls et les durées nulles sont ignorés)
 * EN: Average of the stored vectors, weighted by their duration, over the most recent ones up to a total
 * duration xMaxTime (null vectors and zero durations are ignored) */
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
        /* tout est lu avant d'écrire (le résultat peut recouvrir les vecteurs mémorisés)
         * EN: everything is read before writing (the result may overlap the stored vectors) */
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

/* 0x17efa0 : position moyenne récente de l'acteur visé | EN: recent average position of the aimed actor */
void CAM_fn_vAveragePosition(tdstCineinfo *p_stCineinfo, MTH_tdxReal xMaxTime, MTH3D_tdstVector *p_stResult)
{
    CAM_fn_vAverageVectors(p_stCineinfo, p_stCineinfo->AveragePosition.a_CheckedPos, xMaxTime, p_stResult);
}

/* 0x17f130 : vitesse moyenne récente de l'acteur visé | EN: recent average speed of the aimed actor */
void CAM_fn_vAverageSpeed(tdstCineinfo *p_stCineinfo, MTH_tdxReal xMaxTime, MTH3D_tdstVector *p_stResult)
{
    CAM_fn_vAverageVectors(p_stCineinfo, p_stCineinfo->AveragePosition.a_CheckedSpeed, xMaxTime, p_stResult);
}

/* 0x81300 : change un paramètre vectoriel de la caméra (comme CAM_fn_vChangeARealParameter)
 * EN: changes a vector parameter of the camera (like CAM_fn_vChangeARealParameter) */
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

/* ======== Initialisation (suite) ======== | EN: ======== Initialization (continued) ======== */

#define CAM_C_uwErrNoCameraSuperObject 16
#define CAM_C_eObjectTreeInitFirstLoad 1       /* (supposé) */
#define CAM_C_eObjectTreeInitLast 5

/* 0x17fdb0 : initialisation des informations de caméra d'un acteur. Premier chargement : la caméra entre dans
 * la liste des caméras. Puis, pour les modes 1 … 5, elle vise le personnage principal et est réinitialisée.
 * EN: initialization of an actor's camera information. First load: the camera enters the camera list. Then, for
 * modes 1 … 5, it aims at the main character and is reinitialized. */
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

/* ======== Fonctions de l'IA (suite) ======== | EN: ======== AI functions (continued) ======== */

/* 0x80a40 : change le second acteur visé (paramètres : mode, comment, acteur, rapport d'apex). Défaut de
 * l'original conservé : « -1 » reprend le premier acteur visé initial, pas le second.
 * EN: changes the second aimed actor (parameters: mode, how, actor, apex ratio). Defect of the original
 * preserved: "-1" takes the first initial aimed actor, not the second. */
tdstNodeInterpret *CAM_fn_p_stChangeSecondTgtPerso(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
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
    hTargeted = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame);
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
 * est désactivée.
 * EN: associates a camera with a viewport (parameters: viewport 0 … 2, mode, camera actor). The new camera is
 * activated on this viewport; the old one (except the protected camera) loses its viewport and, in mode 1,
 * is deactivated. */
tdstNodeInterpret *CAM_fn_p_stAssociateViewport(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
    HIE_tdstSuperObject *hNewCamera, *hOldCamera;
    tdstCineinfo *p_stNewCineinfo = NULL, *p_stOldCineinfo = NULL;
    ubiS32 lViewport, lMode;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lViewport = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    hNewCamera = fn_h_StandardGameGetSuperObject(((tdstEngineObject *)stParam.uParam.pValue)->h_StandardGame);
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

/* ======== Mise à jour d'une caméra (suite) ======== | EN: ======== Updating a camera (continued) ======== */

#define CAM_C_cFindPosBetter (CAM_C_cFindPos_01 | CAM_C_cFindPos_02 | CAM_C_cFindPos_08)
#define CAM_C_cFoundVisibilityPos 1            /* résultat : la position de visibilité convient (supposé)
                                                * EN: result: the visibility position is suitable (assumed) */

/* 0x8c8f0 : passé un délai, cherche une meilleure position idéale
 * EN: after a delay, looks for a better ideal position */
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
 * visés) ou point de référence + décalage de cible tourné selon l'acteur visé (ou son canal)
 * EN: target of the camera: forced target, nothing (no aimed actor), reference point (two aimed actors) or
 * reference point + target offset rotated according to the aimed actor (or its channel) */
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
    /* l'original fait ce calcul deux fois de suite, au même résultat
     * EN: the original does this computation twice in a row, with the same result */
    p_stUpdate->stTarget.xX = p_stUpdate->stReferencePoint.xX + stShift.xX;
    p_stUpdate->stTarget.xY = p_stUpdate->stReferencePoint.xY + stShift.xY;
    p_stUpdate->stTarget.xZ = p_stUpdate->stReferencePoint.xZ + stShift.xZ;
}

#define CAM_C_uwDNMFlagsBestPos 0x0005u         /* uwDNMFlags posés après une meilleure position (rôle inconnu)
                                                 * EN: uwDNMFlags set after a better position (unknown role) */

/* 0x7f830 : meilleure position. Si la caméra ne peut pas encore la chercher, la position courante devient la
 * position imposée (sans inertie de cible) ; sinon elle est calculée et appliquée immédiatement.
 * EN: better position. If the camera cannot look for it yet, the current position becomes the forced position
 * (without target inertia); otherwise it is computed and applied immediately. */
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

/* 0x1bab50 : vide les viewports, puis y replace les caméras actives d'après leurs paramètres initiaux
 * EN: empties the viewports, then puts the active cameras back into them according to their initial parameters */
void CAM_fn_vReInitCameras(void)
{
    tdstNodeCamera *p_stNode, *p_stNext;
    ubiS32 lViewport;

    for (lViewport = 0; lViewport <= CAM_C_lMaxViewport; lViewport++) {
        tdstViewportManagement *p_stViewport = CAM_fn_p_stGetViewport(lViewport);

        p_stViewport->hTempCamera = NULL;
        p_stViewport->bValid = 0;
    }
    /* le maillon suivant est lu avant de traiter le maillon courant
     * EN: the next link is read before processing the current link */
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
 * absents
 * EN: freeing: only reports a missing object, camera information or parameter sets */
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
 * *p_xAngle devient l'angle borné.
 * EN: bounds angle *p_xAngle in [xWanted - xTolerance, xWanted + xTolerance] (modulo 2π; a tolerance of at
 * least π leaves the angle free). *p_xGap receives the signed difference between the bounded angle and the
 * original angle; *p_xBounded the bounded angle, or the original angle brought closer by xMaxAngleGap if
 * the difference is large. *p_xAngle becomes the bounded angle. */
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
        else    /* intervalle à cheval sur 0 | EN: interval straddling 0 */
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
 * calcul général, envoi à la mécanique)
 * EN: complete update of the camera for the frame (storing the movements of the aimed actor, general
 * computation, sending to the mechanics) */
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

/* Identifiants de CAM_fn_p_stSetForce | EN: Identifiers of CAM_fn_p_stSetForce */
#define CAM_C_eProcSetForceTarget 620
#define CAM_C_eProcSetForcePosition 621
#define CAM_C_eProcSetForceAxis 622

/* 0x7fab0 : impose (ou libère) la cible, la position ou les axes de la caméra. Paramètres : mode, imposer (1),
 * vecteur (et second vecteur pour les axes). Le drapeau correspondant est posé ou retiré.
 * EN: forces (or releases) the target, position or axes of the camera. Parameters: mode, force (1), vector
 * (and second vector for the axes). The corresponding flag is set or removed. */
tdstNodeInterpret *CAM_fn_p_stSetForce(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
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
 * p_stRealPos, moyennée sur les dernières trames dans p_stPos quand la moyenne s'applique. Sans acteur : 0.
 * EN: position of the aimed actor (or of its channel) offset by stShiftPos rotated according to it: exact in
 * p_stRealPos, averaged over the last frames in p_stPos when averaging applies. Without an actor: 0. */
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
 * la position retenue après échec de visibilité (0 sinon). Sans acteur visé, rien n'est rendu.
 * EN: better position of the camera: current position if it cannot look for it yet; otherwise the position
 * retained after a visibility failure (0 otherwise). Without an aimed actor, nothing is returned. */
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

/* Index de CAM_fn_p_stChangeConstants | EN: Index of CAM_fn_p_stChangeConstants */
#define CAM_C_lConstSetFlags 39                 /* bit 0x2 de la valeur : retirer les bits ; sinon les poser
                                                 * EN: bit 0x2 of the value: remove the bits; otherwise set them */
#define CAM_C_lConstClearFlags 40
#define CAM_C_lConstCanDoBestPos 44             /* agit sur la caméra : peut chercher sa meilleure position
                                                 * EN: acts on the camera: may look for its better position */

/* 0x7fd80 : change une constante des caméras (paramètres : index, valeur réelle)
 * EN: changes a camera constant (parameters: index, float value) */
tdstNodeInterpret *CAM_fn_p_stChangeConstants(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetProcedurePerso(hSO, p_stNode);
    MTH_tdxReal *a_xConst = (MTH_tdxReal *)&CAM_g_stCameraConstants;
    ubiS16 *a_swConst = (ubiS16 *)&CAM_g_stCameraConstants;
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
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
        a_xConst[lIndex - 1] = xValue;                   /* réels 1 … 16 : +0x00 | EN: floats 1 … 16: +0x00 */
    } else if (lIndex < 23) {
        a_swConst[lIndex + 15] = (ubiS16)R3_FloatToS32(xValue);   /* courts 17 … 22 : +0x40
                                                                   * EN: shorts 17 … 22: +0x40 */
    } else if (lIndex < 30) {
        /* sans effet | EN: no effect */
    } else if (lIndex < 39) {
        a_xConst[lIndex - 11] = xValue;                  /* réels 30 … 38 : +0x4c | EN: floats 30 … 38: +0x4c */
    } else if (lIndex == CAM_C_lConstClearFlags) {
        CAM_g_stCameraConstants.swFlags = (ubiS16)(CAM_g_stCameraConstants.swFlags & ~R3_FloatToS32(xValue));
    } else if (lIndex < 44) {
        a_xConst[lIndex - 13] = xValue;                  /* réels 41 … 43 : +0x70 | EN: floats 41 … 43: +0x70 */
    } else if (lIndex == CAM_C_lConstCanDoBestPos) {
        CAM_M_hCineinfo(hCamera)->bCanDoBestPos = !(xValue == 0.0f);
    }
    return p_stNode;
}

/* 0x7e920 : paramètre vectoriel de la caméra : décalage de cible (380) ou de position (381) du jeu de
 * paramètres désigné (voir CAM_fn_p_stSelectInternal). L'identifiant inconnu fait lire l'adresse 0 : reproduit.
 * EN: vector parameter of the camera: target offset (380) or position offset (381) of the designated parameter
 * set (see CAM_fn_p_stSelectInternal). An unknown identifier causes address 0 to be read: reproduced. */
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
     * drapeaux)
     * EN: the parameter set is designated again for each component (writing the result may change the flags) */
    R3_CopyWord(&p_stParam->uParam.stVector.xX,
                &CAM_fn_p_stGetVectorOf(CAM_fn_p_stSelectInternal(p_stCineinfo, lWhich), eFuncId)->xX);
    R3_CopyWord(&p_stParam->uParam.stVector.xY,
                &CAM_fn_p_stGetVectorOf(CAM_fn_p_stSelectInternal(p_stCineinfo, lWhich), eFuncId)->xY);
    R3_CopyWord(&p_stParam->uParam.stVector.xZ,
                &CAM_fn_p_stGetVectorOf(CAM_fn_p_stSelectInternal(p_stCineinfo, lWhich), eFuncId)->xZ);
    p_stParam->eType = AI_C_eGetSetTypeVector;
    return p_stNext;
}

/* Angle ramené dans [0, π] par symétrie (2π - a au-delà de π)
 * EN: Angle brought into [0, π] by symmetry (2π - a beyond π) */
static MTH_tdxReal CAM_fn_xFoldAngle(MTH_tdxReal xAngle)
{
    return xAngle > CAM_C_xPi ? CAM_C_x2Pi - xAngle : xAngle;
}

/* Écart quantifié : (int)(2 × 100 |x|) - (int)(100 |x|), en réel
 * EN: Quantized difference: (int)(2 × 100 |x|) - (int)(100 |x|), as a float */
static MTH_tdxReal CAM_fn_xPoundGap(MTH_tdxReal xGap)
{
    MTH_tdxReal xScaled = 100.0f * R3_BitsFloat(R3_FloatBits(xGap) & 0x7FFFFFFFu);

    return (MTH_tdxReal)(ubiS32)((ubiU32)R3_FloatToS32(2.0f * xScaled) - (ubiU32)R3_FloatToS32(xScaled));
}

/* 0x8e1b0 : poids d'une position candidate (point de référence + p_stDir) : écarts quantifiés de ses angles et
 * de sa distance avec les paramètres voulus. Défaut de l'original conservé : le theta candidat au-delà de π
 * devient theta - 2π (et non 2π - theta).
 * EN: weight of a candidate position (reference point + p_stDir): quantized differences of its angles and
 * distance from the wanted parameters. Defect of the original preserved: the candidate theta beyond π
 * becomes theta - 2π (and not 2π - theta). */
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
    /* la structure locale n'est pas initialisée par l'original (pile à zéro au banc)
     * EN: the local structure is not initialized by the original (zeroed stack on the test bench) */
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

/* Angle alpha borné décalé de ±2 xMaxAngleGap (signe : bits), ramené dans [0, 2π[
 * EN: Bounded alpha angle offset by ±2 xMaxAngleGap (sign: bits), brought into [0, 2π[ */
static MTH_tdxReal CAM_fn_xCutAngle(CAM_tdstUpdateCamera *p_stUpdate, ACP_tdxBool bPositive)
{
    MTH_tdxReal xShift = 2.0f * CAM_g_stCameraConstants.xMaxAngleGap;

    if (!bPositive)
        xShift = R3_BitsFloat(R3_FloatBits(xShift) ^ 0x80000000u);
    return CAM_fn_xSetAngleInInterval02Pi(xShift + p_stUpdate->xBoundedAlpha);
}

/* 0x7ac80 : coupure d'angle : quand l'acteur visé tourne trop loin de l'angle voulu, la caméra « coupe » de
 * l'autre côté si la position y est possible. cLastCutAngleSens : 0 aucun, ±1 sens de la coupure, -2 désactivée.
 * EN: angle cut: when the aimed actor turns too far from the wanted angle, the camera "cuts" to the other side
 * if the position is possible there. cLastCutAngleSens: 0 none, ±1 direction of the cut, -2 disabled. */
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
    /* pas de coupure en cours : on retient l'écart courant (son signe sert au test ci-dessus à l'image suivante)
     * EN: no cut in progress: the current difference is retained (its sign is used in the test above on the next
     * frame) */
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

#define CAM_C_xMinSpeedChange 0.00100000005f    /* 0x3a83126f : remplace une accélération nulle
                                                 * EN: replaces a zero acceleration */

/* 0x8aa10 : transmet à la mécanique de la caméra les paramètres calculés (cible, vitesses, point de référence,
 * drapeaux). Défauts de l'original conservés : une accélération angulaire nulle corrige l'accélération
 * linéaire, puis l'accélération de cible.
 * EN: passes the computed parameters to the camera's mechanics (target, speeds, reference point, flags).
 * Defects of the original preserved: a zero angular acceleration corrects the linear acceleration, then the
 * target acceleration. */
void CAM_fn_vSendParametersToParsing(CAM_tdstUpdateCamera *p_stUpdate)
{
    DNM_stDynamics *p_stDynamics = CAM_fn_p_stGetDynamics(p_stUpdate->hCamera);
    CAM_tdstCameraMechanics_ *p_stMec;
    tdstInternalStructurCineinfo *p_stWork;
    HIE_tdstSuperObject *hTargeted;

    if (p_stDynamics == NULL)
        return;
    p_stMec = (CAM_tdstCameraMechanics_ *)p_stDynamics->m_stExternalDatas;
    p_stMec->xPositionTurnDivisor = CAM_g_stCameraConstants.xPositionTurnDivisor;
    p_stMec->xTargetTurnDivisor = CAM_g_stCameraConstants.xTargetTurnDivisor;
    p_stMec->xAngleTheta = p_stUpdate->hWork->xAngleTheta;
    CAM_fn_vCopyVectorBits(&p_stMec->stTarget, &p_stUpdate->stTarget);
    CAM_fn_vCopyVectorBits(&p_stMec->stMove, &p_stUpdate->stMove);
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
        p_stMec->xPositionTurnDivisor = 1.0f;
    }
    p_stWork = p_stUpdate->hWork;
    if (p_stWork->uwDNMFlags & CAM_C_uwDNMFlag_04) {
        p_stWork->uwDNMFlags |= CAM_C_uwDNMFlag_08;
        p_stMec->xPositionTurnDivisor = 1.0f;
    }
    p_stWork = p_stUpdate->hWork;
    if (p_stWork->uwDNMFlags & CAM_C_uwDNMFlag_10) {
        p_stWork->uwDNMFlags |= CAM_C_uwDNMFlag_20;
        p_stMec->xTargetTurnDivisor = 1.0f;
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
        p_stMec->xTargetTurnDivisor = 1.0f;
        p_stMec->xPositionTurnDivisor = 1.0f;
    }
}

/* ======== Collision de la caméra ======== | EN: ======== Camera collision ======== */

#define CAM_C_xMaxObstacleNormalDot (-0.00499999989f)   /* 0xbba3d70a */
#define CAM_C_uwCollideIdCameraIgnored 0xC000u          /* bits d'identifiant de matériau que la caméra traverse (supposé)
                                                         * EN: material identifier bits that the camera goes through
                                                         * (assumed) */

/* Copie d'un obstacle mot à mot (l'original copie champ par champ)
 * EN: Word-by-word copy of an obstacle (the original copies field by field) */
static void CAM_fn_vCopyObstacle(DNM_stMecObstacle *p_stDst, DNM_stMecObstacle *p_stSrc)
{
    volatile ubiU32 *p_ulDst = (volatile ubiU32 *)p_stDst;
    ubiU32 *p_ulSrc = (ubiU32 *)p_stSrc;
    ubiU32 i;

    for (i = 0; i < sizeof(DNM_stMecObstacle) / 4; i++)
        p_ulDst[i] = p_ulSrc[i];
}

/* La caméra traverse-t-elle ce matériau ? Vrai seulement pour un matériau valide, avec matériau de collision, dont
 * l'identifiant porte un des bits CAM_C_uwCollideIdCameraIgnored ; sans matériau, l'obstacle compte.
 * EN: Does the camera go through this material? True only for a valid material, with a collision material, whose
 * identifier carries one of the CAM_C_uwCollideIdCameraIgnored bits; without a material, the obstacle
 * counts. */
static ACP_tdxBool CAM_fn_bIsMaterialIgnoredByCamera(GMT_tdstGameMaterial *hMaterial)
{
    GMT_tdstCollideMaterial *hCollide;

    if (!GMT_fn_b_ulIsValid(hMaterial))
        return 0;
    hCollide = GMT_fn_hGetCollideMaterial(hMaterial);
    if (hCollide == GMT_C_InvalidCollideMaterial)   /* 0xFFFFFFFF : -1 étendu en 64 bits ne lui est pas égal
                                                     * EN: -1 extended to 64 bits is not equal to it */
        return 0;
    return (GMT_fn_hGetCollideMaterialIdentifier(hCollide) & CAM_C_uwCollideIdCameraIgnored) != 0;
}

/* 0x148d50 : collision de la caméra : parmi les obstacles trouvés par COL_lHaveITakeSThgIntoTheMug, le premier
 * que la caméra ne traverse pas, est devant elle (point de contact du côté de la normale) et rencontré à un instant
 * positif, à condition que sa normale s'oppose assez au déplacement ; à défaut, le dernier rencontré à un
 * instant négatif. Il est copié dans p_stObstacle (1), sinon 0.
 * EN: camera collision: among the obstacles found by COL_lHaveITakeSThgIntoTheMug, the first one that the
 * camera does not go through, is in front of it (contact point on the normal's side) and is met at a
 * positive time, provided its normal opposes the movement enough; failing that, the last one met at a
 * negative time. It is copied into p_stObstacle (1), otherwise 0. */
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
        p_stMove = &p_stItem->m_stZoneMove;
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
 * reçoit les valeurs par défaut (chaque écriture repasse par l'objet, comme l'original)
 * EN: allocates the actor's camera information and its four parameter sets; the initial set receives the
 * default values (each write goes through the object again, like the original) */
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
 * dans src/sect
 * EN: Link of a list of interacting sectors (SECT_tdstSector.stListOfSectorsIn…Interaction) — to be moved into
 * src/sect */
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

/* Le secteur est-il dans la liste de collision de hSector ? | EN: Is the sector in hSector's collision list? */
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

/* Coordonnée arrondie au millième (vers zéro) | EN: Coordinate rounded to the thousandth (toward zero) */
static MTH_tdxReal CAM_fn_xQuantize(MTH_tdxReal x)
{
    return (MTH_tdxReal)R3_FloatToS32(1000.0f * x) / 1000.0f;
}

/* Le segment touche-t-il le décor (si demandé) ou un acteur faisant obstacle dans ce secteur ?
 * EN: Does the segment touch the scenery (if requested) or an obstructing actor in this sector? */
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
 * sont pas dans la liste du premier.
 * EN: is the segment from A to B (rounded to the thousandth) cut? Sectors tested: that of the aimed actor, that
 * of the camera, the sectors in collision interaction with the first, then those of the second that are not
 * in the first's list. */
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

/* ---- Informations de caméra : mémoire des dernières positions, copies des jeux de paramètres (vague 4) ----
 * EN: ---- Camera information: memory of the last positions, copies of the parameter sets (wave 4) ---- */

extern ubiU8 COL_g_bNoCollisionForCameras;

#define CAM_C_xTransparencyOpaque 255.0f   /* niveau de transparence initial d'un objet masquant (opaque)
                                            * EN: initial transparency level of an occluding object (opaque) */
#define CAM_C_xMinusOne (-1.0f)

/* 0x17f2c0 : mémorise un instant : les 8 derniers temps décalés d'un cran, xTime dans le dernier
 * EN: stores a time: the last 8 times shifted by one notch, xTime in the last */
void CAM_fn_vRemindTime(tdstCineinfo *p_stCineinfo, MTH_tdxReal xTime)
{
    tdstAveragePosition *p_stAverage = &p_stCineinfo->AveragePosition;

    R3_MemMove(&p_stAverage->a_CheckedTime[0], &p_stAverage->a_CheckedTime[1],
               (CAM_C_lNbAveragePositions - 1) * sizeof(MTH_tdxReal));
    p_stAverage->a_CheckedTime[CAM_C_lNbAveragePositions - 1] = xTime;
}

/* 0x17f350 : mémorise une position (partie linéaire du mouvement), comme CAM_fn_vRemindTime
 * EN: stores a position (linear part of the movement), like CAM_fn_vRemindTime */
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

/* 0x17f400 : mémorise une vitesse (partie linéaire du mouvement), comme CAM_fn_vRemindTime
 * EN: stores a speed (linear part of the movement), like CAM_fn_vRemindTime */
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

/* 0x17f890 : paramètres de travail := paramètres de visibilité | EN: working parameters := visibility parameters */
void CAM_fn_vSetCineinfoWorkFromVisibility(tdstCineinfo *p_stCineinfo)
{
    R3_MemMove(p_stCineinfo->hWork, p_stCineinfo->hVisibility, sizeof(tdstInternalStructurCineinfo));
}

/* 0x17f910 : paramètres courants := paramètres de visibilité, qui ne sont plus en vigueur
 * EN: current parameters := visibility parameters, which are no longer in force */
void CAM_fn_vSetCineinfoCurrentFromVisibility(tdstCineinfo *p_stCineinfo)
{
    R3_MemMove(p_stCineinfo->hCurrent, p_stCineinfo->hVisibility, sizeof(tdstInternalStructurCineinfo));
    p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_Visibility;
}

/* 0x17f9b0 : si les paramètres de visibilité ne sont pas en vigueur, les prend des paramètres courants
 * EN: if the visibility parameters are not in force, takes them from the current parameters */
void CAM_fn_vSetCineinfoVisibilityFromCurrent(tdstCineinfo *p_stCineinfo)
{
    if (!(p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility)) {
        R3_MemMove(p_stCineinfo->hVisibility, p_stCineinfo->hCurrent, sizeof(tdstInternalStructurCineinfo));
        p_stCineinfo->ucPerIAFlags |= CAM_C_ucPerIAFlag_Visibility;
    }
}

/* 0x17fa60 : une fois par trame (drapeau volatil), paramètres de travail := paramètres courants
 * EN: once per frame (volatile flag), working parameters := current parameters */
void CAM_fn_vSetCineinfoWorkFromCurrent(tdstCineinfo *p_stCineinfo)
{
    ubiU8 ucFlags = p_stCineinfo->ucVolIAFlags;

    if (!(ucFlags & CAM_C_ucVolIAFlag_Work)) {
        p_stCineinfo->ucVolIAFlags = ucFlags | CAM_C_ucVolIAFlag_Work;
        R3_MemMove(p_stCineinfo->hWork, p_stCineinfo->hCurrent, sizeof(tdstInternalStructurCineinfo));
    }
}

/* 0x17fc20 : copie les paramètres initiaux de caméra d'un objet (clone)
 * EN: copies the initial camera parameters of an object (clone) */
void CAM_fn_vCineinfoCopyClone(tdstEngineObject *p_stDst, tdstEngineObject *p_stSrc)
{
    R3_MemMove(p_stDst->h_Cineinfo->hInit, p_stSrc->h_Cineinfo->hInit, sizeof(tdstInternalStructurCineinfo));
}

/* 0x17ff50 : nouvelle cible : oublie les positions mémorisées et remet le repère de visée par défaut
 * EN: new target: forgets the stored positions and restores the default aiming frame */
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
 * (garder la cible courante) sont celles de l'original.
 * EN: reinitializes the camera's working data and current parameters (copy of the initial parameters). Nothing
 * if COL_g_bNoCollisionForCameras is set; the re-reads of this flag (keep the current target) are the
 * original's. */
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

/* ---- Mise à jour des caméras (vague 4) ---- | EN: ---- Camera updates (wave 4) ---- */

extern CAM_tdstCameraConstants CAM_g_stCameraConstants;
extern tdstInternalStructurCineinfo CAM_g_stWantedInternal;
extern ubiS8 CAM_g_bNoDynChangeTheta;

/* 0x8c230 : l'acteur visé bouge-t-il (vitesse moyenne au-delà du seuil) ? *p_stSpeed (s'il est donné) reçoit
 * la vitesse moyenne, ou zéro
 * EN: is the aimed actor moving (average speed above the threshold)? *p_stSpeed (if given) receives the average
 * speed, or zero */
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

/* 0x8cea0 : paramètres de travail (distances, angles) qui placeraient la caméra en *p_stPosition
 * EN: working parameters (distances, angles) that would place the camera at *p_stPosition */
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
 * v ∧ axe (normé)
 * EN: rotates vector *p_stV by xAlpha around *p_stAxis, then by xTheta around the axis v ∧ axis (normalized) */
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
 * permis. Résultat dans stRealWantedPos.
 * EN: "real" wanted position: computed on a copy of the update whose working parameters are the visibility
 * ones (working distances kept) if they are in force, otherwise the working ones; without offset until the
 * position is reached; then dynamic change of theta if allowed. Result in stRealWantedPos. */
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

/* Bits de cFlags de CAM_fn_cIsWantedPosIncorrect (noms supposés)
 * EN: Bits of cFlags of CAM_fn_cIsWantedPosIncorrect (assumed names) */
#define CAM_C_cWantedTestVisibility 0x01   /* tester la visibilité depuis le point de référence
                                            * EN: test visibility from the reference point */
#define CAM_C_cWantedTestCanGo 0x02        /* tester le trajet depuis la position de la caméra
                                            * EN: test the path from the camera position */
#define CAM_C_cWantedVisibilityByGo 0x04   /* visibilité testée par CAM_fn_cCameraCantGoFailure
                                            * EN: visibility tested by CAM_fn_cCameraCantGoFailure */

#define CAM_C_xCantGoExtension 0.3499999940395355f /* allongement du segment testé (supposé)
                                                    * EN: extension of the tested segment (assumed) */

/* 0x8e570 : la position voulue *p_stPos est-elle incorrecte ? Trop près du point de référence, invisible
 * depuis lui (selon cFlags), ou inaccessible depuis la caméra (faisceau de segments).
 * EN: is the wanted position *p_stPos incorrect? Too close to the reference point, invisible from it (according
 * to cFlags), or unreachable from the camera (bundle of segments). */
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
 * peu au-delà de B (allongé de CAM_C_xCantGoExtension)
 * EN: can the camera not go from *p_stA to *p_stB? Bundle of segments from A to slightly beyond B (extended by
 * CAM_C_xCantGoExtension) */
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

#define CAM_C_xDelayUnit 1000.0f              /* unité de swVisFailureDelay (supposé)
                                               * EN: unit of swVisFailureDelay (assumed) */
#define CAM_C_xResetMargin 0.5f               /* marge de remise à zéro de la contrainte (supposé)
                                               * EN: margin for resetting the constraint (assumed) */
#define CAM_C_xMinAngleRange 0.05000000074505806f /* écart d'angle minimal (supposé)
                                                   * EN: minimum angle difference (assumed) */

/* 0x8caa0 : la contrainte de déplacement après échec de visibilité peut-elle cesser pour la position
 * *p_stPos ? Oui si la caméra est en état normal, si la contrainte dure depuis assez longtemps, si elle
 * n'est pas en vigueur, ou si la position est plus loin de l'origine de l'échec que la position voulue alors
 * (plus une marge).
 * EN: can the movement constraint after a visibility failure stop for position *p_stPos? Yes if the camera is
 * in the normal state, if the constraint has lasted long enough, if it is not in force, or if the position
 * is farther from the origin of the failure than the position wanted then (plus a margin). */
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

/* Bits de cFlags de CAM_fnc_IsDirectionCorrect (noms supposés)
 * EN: Bits of cFlags of CAM_fnc_IsDirectionCorrect (assumed names) */
#define CAM_C_cDirNoMovePosTest 0x04          /* ne pas comparer à la position calculée (sauf contrainte : seule
                                                 la position de la caméra est alors comparée)
                                                 EN: do not compare with the computed position (except under
                                                 constraint: only
                                                 the camera position is then compared) */
#define CAM_C_cDirTestConstraint 0x08         /* tenir compte de la contrainte après échec de visibilité
                                               * EN: take into account the constraint after visibility failure */

/* 0x8dff0 : la direction *p_stDir (depuis le point de référence) donne-t-elle une position acceptable ?
 * Selon cFlags : intervalle d'angle [xAngle, xLimit] assez large et contrainte levée ; puis distance
 * suffisante, position différente de la position calculée et (ou) de la position de la caméra.
 * EN: does direction *p_stDir (from the reference point) give an acceptable position? According to cFlags:
 * angle interval [xAngle, xLimit] wide enough and constraint lifted; then sufficient distance, position
 * different from the computed position and (or) from the camera position. */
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

/* Bit de DNM_tdstReport.m_cBitField : (rôle supposé) contact
 * EN: Bit of DNM_tdstReport.m_cBitField: (assumed role) contact */
#define CAM_C_cReportBitContact 0x01
#define CAM_C_ucVolIAFlag_04 0x04
#define CAM_C_cIdealPosTestAll 3              /* tests de CAM_fn_cIsWantedPosIncorrect : visibilité et trajet
                                               * EN: tests of CAM_fn_cIsWantedPosIncorrect: visibility and path */
#define CAM_C_cIdealPosTestVisibility 0x01

/* 0x8d560 : caméra trop près du point de référence (sans position ni cible imposées) : si la position
 * voulue est incorrecte, cherche une nouvelle position idéale, sinon force l'échec de visibilité
 * EN: camera too close to the reference point (without forced position or target): if the wanted position is
 * incorrect, looks for a new ideal position, otherwise forces the visibility failure */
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

#define CAM_C_xCullingZFar 10000.0f            /* plan lointain du découpage (supposé)
                                                * EN: far clipping plane (assumed) */

/* 0x1ba6f0 : met à jour la caméra GLI de la fenêtre lViewport d'après sa caméra : matrice (repère caméra :
 * axes I, K, -J, inversé), mode miroir, focale (celle de travail, sinon la courante) ; si la focale a changé,
 * caméra réajustée à la fenêtre, sinon paramètres de découpage recalculés. Indice hors de [0, 4] : faute.
 * EN: updates the GLI camera of window lViewport according to its camera: matrix (camera frame: axes I, K, -J,
 * inverted), mirror mode, focal length (the working one, else the current one); if the focal length
 * changed, camera refitted to the window, otherwise clipping parameters recomputed. Index outside [0, 4]:
 * fault. */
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

/* 0x1809d0 : constantes des caméras par défaut, et leur copie de sauvegarde
 * EN: default camera constants, and their backup copy */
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
    p_stConst->xPositionTurnDivisor = 1.0f;
    p_stConst->xTargetTurnDivisor = 1.0f;
    p_stConst->swFlags = 0;
    R3_MemMove(&CAM_g_stSavedCameraConstants, p_stConst, sizeof(CAM_tdstCameraConstants));
}

#define CAM_C_xAxisEpsilon 9.999999747378752e-05f

/* *p_stDst := vecteur normé (1 / norme × v) | EN: *p_stDst := normalized vector (1 / norm × v) */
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
 * direction du point de référence vers le second point, Z ; sinon opposé de l'axe de visée de l'acteur.
 * EN: reference axis of the camera (*p_stAxis) and vertical reference axis (stRefAxisZ). Forced axes: those of
 * the camera information, normalized (null: replaced by -Y and Z); second aimed actor: direction from the
 * reference point to the second point, Z; otherwise the opposite of the actor's sight axis. */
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

/* ======== Vague 5 ======== | EN: ======== Wave 5 ======== */

/* 0x180990 : taille des données de travail d'une caméra (tdstCineinfo)
 * EN: size of a camera's working data (tdstCineinfo) */
ubiU32 CAM_fn_ulCineinfoSizeOf(void)
{
    return 600;
}

/* 0x8df80 : comparaison de deux directions candidates par leur poids, pour qsort (ordre croissant ; un poids
 * NaN compte comme plus grand)
 * EN: comparison of two candidate directions by their weight, for qsort (ascending order; a NaN weight counts
 * as greater) */
int CAM_fni_ComparePositions(const void *p_vA, const void *p_vB)
{
    const CAM_tdstPositionCandidate *p_stA = (const CAM_tdstPositionCandidate *)p_vA;
    const CAM_tdstPositionCandidate *p_stB = (const CAM_tdstPositionCandidate *)p_vB;

    if (p_stB->xPound > p_stA->xPound)
        return -1;
    return p_stB->xPound != p_stA->xPound;
}

/* 0x8d8d0 : cherche une nouvelle position idéale parmi les directions candidates (remplies par
 * CAM_fn_vFillVectorArray, triées par poids). Avec CAM_C_cFindPos_08, le poids de la position actuelle (de la
 * caméra si CAM_C_cFindPos_04, sinon calculée) sert de limite. Rend 1 si la première direction convient, 2 si
 * c'est une autre, 0 sinon (*p_stPos reste nul).
 * EN: looks for a new ideal position among the candidate directions (filled by CAM_fn_vFillVectorArray, sorted
 * by weight). With CAM_C_cFindPos_08, the weight of the current position (of the camera if
 * CAM_C_cFindPos_04, otherwise computed) is used as a limit. Returns 1 if the first direction is suitable,
 * 2 if it is another, 0 otherwise (*p_stPos stays null). */
ubiS32 CAM_fn_cFindNewGoodIdealPos(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos, ubiS8 cFlags)
{
    CAM_tdstPositionCandidate *p_stCandidate = CAM_g_a_stPositionCandidates;
    MTH3D_tdstVector stDir;
    MTH_tdxReal xPound = CAM_C_xZero;
    ubiU32 i;

    p_stPos->xX = CAM_C_xZero;
    p_stPos->xY = CAM_C_xZero;
    p_stPos->xZ = CAM_C_xZero;
    if (cFlags & CAM_C_cFindPos_08) {
        if (cFlags & CAM_C_cFindPos_04) {
            stDir.xY = p_stUpdate->stCameraPos.xY - p_stUpdate->stReferencePoint.xY;
            stDir.xZ = p_stUpdate->stCameraPos.xZ - p_stUpdate->stReferencePoint.xZ;
            stDir.xX = p_stUpdate->stCameraPos.xX - p_stUpdate->stReferencePoint.xX;
        } else {
            stDir.xY = p_stUpdate->stMovePos.xY - p_stUpdate->stReferencePoint.xY;
            stDir.xZ = p_stUpdate->stMovePos.xZ - p_stUpdate->stReferencePoint.xZ;
            stDir.xX = p_stUpdate->stMovePos.xX - p_stUpdate->stReferencePoint.xX;
        }
        xPound = CAM_fnx_ComputePosPound(p_stUpdate, &stDir);
    }
    CAM_fn_vFillVectorArray(p_stUpdate, cFlags);
    qsort(CAM_g_a_stPositionCandidates, CAM_g_uwNbPositionCandidates, sizeof(CAM_tdstPositionCandidate),
          CAM_fni_ComparePositions);
    for (i = 0; i < CAM_g_uwNbPositionCandidates; i++, p_stCandidate++) {
        if ((ubiS8)CAM_fnc_IsDirectionCorrect(p_stUpdate, &p_stCandidate->stDir, p_stCandidate->xPound, xPound, cFlags)
            && CAM_fn_cFindCorrectPosWithDir(p_stUpdate, &p_stCandidate->stDir, p_stPos, cFlags))
            return i == 0 ? 1 : 2;
    }
    return 0;
}

#define CAM_C_xNoRail 3.4028220466166163e+38f   /* « +infini » : rail de longueur nulle
                                                 * EN: "+infinity": zero-length rail */

/* 0x8b4c0 : distance de p_stPos au rail [A, B] : à la projection sur la droite (A, B) si elle tombe du côté
 * de B (paramètre >= 0, sans borne au-delà de B), sinon à l'extrémité la plus proche
 * EN: distance from p_stPos to rail [A, B]: to the projection on line (A, B) if it falls on B's side
 * (parameter >= 0, unbounded beyond B), otherwise to the nearest end */
MTH_tdxReal Cam_fn_xComputeProjectionRail(MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH_tdxReal xABx = p_stB->xX - p_stA->xX;
    MTH_tdxReal xABy = p_stB->xY - p_stA->xY;
    MTH_tdxReal xABz = p_stB->xZ - p_stA->xZ;
    MTH_tdxReal xAPx = p_stPos->xX - p_stA->xX;
    MTH_tdxReal xAPy = p_stPos->xY - p_stA->xY;
    MTH_tdxReal xAPz = p_stPos->xZ - p_stA->xZ;
    MTH_tdxReal xSqLen = xABz * xABz + (xABx * xABx + xABy * xABy);
    MTH_tdxReal xT, xDX, xDY, xDZ, xDistA, xDistB;

    if ((R3_FloatBits(xSqLen) & 0x7FFFFFFFu) == 0)
        return CAM_C_xNoRail;
    xT = R3_FMA(xABz, xAPz, R3_FMA(xABx, xAPx, xABy * xAPy)) / xSqLen;
    if (xT < CAM_C_xZero) {
        xDX = p_stA->xX - p_stPos->xX;
        xDY = p_stA->xY - p_stPos->xY;
        xDZ = p_stA->xZ - p_stPos->xZ;
        xDistA = (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
        xDX = p_stB->xX - p_stPos->xX;
        xDY = p_stB->xY - p_stPos->xY;
        xDZ = p_stB->xZ - p_stPos->xZ;
        xDistB = (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
        return (xDistB - xDistA >= CAM_C_xZero) ? xDistA : xDistB;
    }
    xDX = xT * xABx + p_stA->xX - p_stPos->xX;
    xDY = xT * xABy + p_stA->xY - p_stPos->xY;
    xDZ = xT * xABz + p_stA->xZ - p_stPos->xZ;
    return (MTH_tdxReal)sqrt((double)(xDZ * xDZ + (xDX * xDX + xDY * xDY)));
}

#define CAM_C_xOne 1.0f

/* Norme d'un vecteur (somme des carrés dans l'ordre de l'original : z² + (x² + y²))
 * EN: Magnitude of a vector (sum of squares in the original's order: z² + (x² + y²)) */
static inline MTH_tdxReal CAM_fn_xNormV5(MTH3D_tdstVector *p_stV)
{
    return (MTH_tdxReal)sqrt((double)(p_stV->xZ * p_stV->xZ + (p_stV->xX * p_stV->xX + p_stV->xY * p_stV->xY)));
}

/* Copie mot à mot d'un vecteur | EN: Word-by-word copy of a vector */
static inline void CAM_fn_vCopyWordsV5(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stSrc)
{
    R3_CopyWord(&p_stDst->xX, &p_stSrc->xX);
    R3_CopyWord(&p_stDst->xY, &p_stSrc->xY);
    R3_CopyWord(&p_stDst->xZ, &p_stSrc->xZ);
}

/* x vaut-il ±0 ? (test sur les bits) | EN: is x ±0? (test on the bits) */
static inline ACP_tdxBool CAM_fn_bIsZeroV5(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* p_stUpdate->stMove := position calculée - position de la caméra
 * EN: p_stUpdate->stMove := computed position - camera position */
static void CAM_fn_vSetMoveFromCameraV5(CAM_tdstUpdateCamera *p_stUpdate)
{
    MTH3D_tdstVector stMove;

    stMove.xX = p_stUpdate->stMovePos.xX - p_stUpdate->stCameraPos.xX;
    stMove.xY = p_stUpdate->stMovePos.xY - p_stUpdate->stCameraPos.xY;
    stMove.xZ = p_stUpdate->stMovePos.xZ - p_stUpdate->stCameraPos.xZ;
    p_stUpdate->stMove = stMove;
}

/* Axe vertical de référence : axe Z imposé (normé) si CAM_g_bForceAxis, sinon (0, 0, 1)
 * EN: Vertical reference axis: forced Z axis (normalized) if CAM_g_bForceAxis, otherwise (0, 0, 1) */
static void CAM_fn_vSetRefAxisZV5(CAM_tdstUpdateCamera *p_stUpdate)
{
    MTH3D_tdstVector *p_stAxis;
    MTH_tdxReal xInv;

    if (CAM_g_bForceAxis) {
        xInv = CAM_C_xOne / CAM_fn_xNormV5(&p_stUpdate->p_stCineinfo->stForceRefAxisZ);
        p_stAxis = &p_stUpdate->p_stCineinfo->stForceRefAxisZ;
        p_stUpdate->stRefAxisZ.xX = xInv * p_stAxis->xX;
        p_stUpdate->stRefAxisZ.xY = xInv * p_stAxis->xY;
        p_stUpdate->stRefAxisZ.xZ = xInv * p_stAxis->xZ;
    } else {
        p_stUpdate->stRefAxisZ.xX = CAM_C_xZero;
        p_stUpdate->stRefAxisZ.xY = CAM_C_xZero;
        p_stUpdate->stRefAxisZ.xZ = CAM_C_xOne;
    }
}

#define CAM_C_xShiftSameAxis 0.5f              /* décalage en X quand l'écart est aligné sur l'axe (supposé)
                                                * EN: offset in X when the difference is aligned with the axis
                                                * (assumed) */
#define CAM_C_xMinMoveDist 0.009999999776482582f /* distance minimale au point de référence
                                                  * EN: minimum distance to the reference point */

/* 0x7bc00 : position calculée de la caméra : position imposée (CAM_C_uwIAFlag_ForcePosition), position
 * actuelle sans acteur visé, sinon point de référence + axe de la caméra (angles voulus) × distance actuelle
 * bornée par [xDistMin, xDistMax], hauteur bornée par [xZMin, xZMax]
 * EN: computed position of the camera: forced position (CAM_C_uwIAFlag_ForcePosition), current position without
 * an aimed actor, otherwise reference point + camera axis (wanted angles) × current distance bounded by
 * [xDistMin, xDistMax], height bounded by [xZMin, xZMax] */
void CAM_fn_vComputeMovePos(CAM_tdstUpdateCamera *p_stUpdate)
{
    MTH3D_tdstVector stAxis, stDir;
    MTH_tdxReal xAlpha, xTheta, xSqDist, xDist, xZ, xLimit;

    if (p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_ForcePosition) {
        CAM_fn_vSetRefAxisZV5(p_stUpdate);
        CAM_g_bNoDynChangeTheta = 1;
        R3_CopyWord(&p_stUpdate->stMovePos.xX, &p_stUpdate->p_stCineinfo->stForcePosition.xX);
        R3_CopyWord(&p_stUpdate->stMovePos.xY, &p_stUpdate->p_stCineinfo->stForcePosition.xY);
        R3_CopyWord(&p_stUpdate->stMovePos.xZ, &p_stUpdate->p_stCineinfo->stForcePosition.xZ);
        CAM_fn_vSetMoveFromCameraV5(p_stUpdate);
        return;
    }
    if (p_stUpdate->hWork->hSuperObjectTargeted == NULL) {
        CAM_fn_vSetRefAxisZV5(p_stUpdate);
        CAM_fn_vComputeRefAxis(p_stUpdate, &stAxis);
        CAM_fn_vCopyWordsV5(&p_stUpdate->stMovePos, &p_stUpdate->stCameraPos);
        p_stUpdate->stMove.xX = CAM_C_xZero;
        p_stUpdate->stMove.xY = CAM_C_xZero;
        p_stUpdate->stMove.xZ = CAM_C_xZero;
        return;
    }
    stDir.xY = p_stUpdate->stCameraPos.xY - p_stUpdate->stReferencePoint.xY;
    stDir.xZ = p_stUpdate->stCameraPos.xZ - p_stUpdate->stReferencePoint.xZ;
    stDir.xX = p_stUpdate->stCameraPos.xX - p_stUpdate->stReferencePoint.xX;
    if (stDir.xX == p_stUpdate->stRefAxisZ.xX && stDir.xY == p_stUpdate->stRefAxisZ.xY)
        stDir.xX = stDir.xX + CAM_C_xShiftSameAxis;
    CAM_fn_vComputeRefAxis(p_stUpdate, &stAxis);
    CAM_fn_vComputeCameraAxisAngles(p_stUpdate, &stAxis, &stDir, &xAlpha, &xTheta);
    CAM_fn_vRotateCameraAxis(&stAxis, xAlpha, xTheta, &p_stUpdate->stRefAxisZ);
    xSqDist = stDir.xZ * stDir.xZ + (stDir.xX * stDir.xX + stDir.xY * stDir.xY);
    if (xSqDist < p_stUpdate->hWork->xDistMin * p_stUpdate->hWork->xDistMin)
        xDist = p_stUpdate->hWork->xDistMin;
    else if (xSqDist > p_stUpdate->hWork->xDistMax * p_stUpdate->hWork->xDistMax)
        xDist = p_stUpdate->hWork->xDistMax;
    else
        xDist = (MTH_tdxReal)sqrt((double)xSqDist);
    if (!(xDist > CAM_C_xMinMoveDist))
        xDist = CAM_C_xMinMoveDist;
    stAxis.xY = xDist * stAxis.xY;
    stAxis.xX = stAxis.xX * xDist;
    stAxis.xZ = xDist * stAxis.xZ;
    p_stUpdate->stMovePos.xX = p_stUpdate->stReferencePoint.xX + stAxis.xX;
    p_stUpdate->stMovePos.xY = p_stUpdate->stReferencePoint.xY + stAxis.xY;
    xZ = p_stUpdate->stReferencePoint.xZ + stAxis.xZ;
    p_stUpdate->stMovePos.xZ = xZ;
    /* hauteur bornée : les deux tests portent sur la hauteur calculée
     * EN: bounded height: both tests apply to the computed height */
    xLimit = p_stUpdate->p_stCineinfo->hWork->xZMax;
    if (xZ > xLimit)
        p_stUpdate->stMovePos.xZ = xLimit;
    xLimit = p_stUpdate->p_stCineinfo->hWork->xZMin;
    if (xZ < xLimit)
        p_stUpdate->stMovePos.xZ = xLimit;
    CAM_fn_vSetMoveFromCameraV5(p_stUpdate);
}

MTH_tdxReal CAM_fn_xComputeRotation(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stAxis);

/* 0x7bfe0 : changement dynamique de theta quand l'acteur visé est face à une paroi (normale p_stNormal) :
 * écart d'angle entre la normale projetée et la verticale, pondéré par l'alignement de la direction
 * position -> point de référence. Rend 1 si theta a été modifié.
 * EN: dynamic change of theta when the aimed actor faces a wall (normal p_stNormal): angle difference between
 * the projected normal and the vertical, weighted by the alignment of the direction position -> reference
 * point. Returns 1 if theta was modified. */
ubiS32 CAM_fn_cDynChangeTheta(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stPos)
{
    MTH3D_tdstVector stNormal, stAxis, stProj, stVertical, stDir;
    MTH_tdxReal xInv, xDelta, xDot, xTheta;

    if (!CAM_fn_bPersoOnFace(p_stUpdate->hWork->hSuperObjectTargeted, &stNormal))
        return 0;
    CAM_fn_vComputeRefAxis(p_stUpdate, &stAxis);
    CAM_fn_vComputeProjection(&stProj, &stAxis, &stNormal);
    xInv = CAM_C_xOne / CAM_fn_xNormV5(&stProj);
    stVertical.xX = CAM_C_xZero;
    stVertical.xY = CAM_C_xZero;
    stVertical.xZ = CAM_C_xOne;
    stProj.xX = stProj.xX * xInv;
    stProj.xY = xInv * stProj.xY;
    stProj.xZ = xInv * stProj.xZ;
    xDelta = CAM_fn_xComputeRotation(&stVertical, &stProj, NULL) - CAM_C_xPiOver2;
    stDir.xY = p_stUpdate->stReferencePoint.xY - p_stPos->xY;
    stDir.xX = p_stUpdate->stReferencePoint.xX - p_stPos->xX;
    stDir.xZ = p_stUpdate->stReferencePoint.xZ - p_stPos->xZ;
    xInv = CAM_C_xOne / CAM_fn_xNormV5(&stDir);
    stDir.xY = xInv * stDir.xY;
    stDir.xX = stDir.xX * xInv;
    stDir.xZ = xInv * stDir.xZ;
    xDot = R3_FMA(stDir.xZ, stProj.xZ, R3_FMA(stDir.xX, stProj.xX, stDir.xY * stProj.xY));
    xDelta = xDelta * xDot;
    if (p_stUpdate->p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility)
        xTheta = p_stUpdate->hVisibility->xAngleTheta;
    else
        xTheta = p_stUpdate->hWork->xAngleTheta;
    if (!(xTheta * xDelta < CAM_C_xZero)) {
        /* même sens : seulement si l'écart dépasse theta, et de la différence
         * EN: same direction: only if the difference exceeds theta, and by the difference */
        if (R3_BitsFloat(R3_FloatBits(xTheta) & 0x7FFFFFFFu) > R3_BitsFloat(R3_FloatBits(xDelta) & 0x7FFFFFFFu))
            return 0;
        xDelta = xDelta - xTheta;
    }
    p_stUpdate->hWork->xAngleTheta = xTheta + xDelta;
    return 1;
}

#define CAM_C_ucVolIAFlag_NoDynTheta CAM_C_ucVolIAFlag_02   /* (supposé) */

/* 0x7af60 : la position obtenue en coupant l'angle (alpha = xAngle) est-elle acceptable ? Calcul complet sur
 * une copie des paramètres de travail ; si oui (rend 1), position calculée et déplacement sont repris dans
 * p_stUpdate. Après un échec de visibilité, la nouvelle position ne doit pas être plus loin du dernier point
 * d'échec que la caméra.
 * EN: is the position obtained by cutting the angle (alpha = xAngle) acceptable? Complete computation on a copy
 * of the working parameters; if so (returns 1), computed position and movement are taken into p_stUpdate.
 * After a visibility failure, the new position must not be farther from the last failure point than the
 * camera. */
ubiS32 CAM_fn_cConstraintMoveCutTestAngle(CAM_tdstUpdateCamera *p_stUpdate, MTH_tdxReal xAngle)
{
    tdstInternalStructurCineinfo stWork;
    CAM_tdstUpdateCamera stUpdate;
    tdstCineinfo *p_stCineinfo;
    MTH3D_tdstVector stD1, stD2;
    MTH_tdxReal xDist1;
    ubiS8 cFlags;

    R3_MemMove(&stWork, p_stUpdate->hWork, sizeof(tdstInternalStructurCineinfo));
    stWork.xAngleAlpha = xAngle;
    CAM_fn_vInitCameraStructure(p_stUpdate->hCamera, &stUpdate);
    stUpdate.hWork = &stWork;
    CAM_fn_vComputeReferencePoint(&stUpdate);
    CAM_fn_vComputeMovePos(&stUpdate);
    if (!(stUpdate.p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_NoDynTheta)
        && stUpdate.hWork->hSuperObjectTargeted != NULL && !CAM_g_bNoDynChangeTheta
        && (ubiS8)CAM_fn_cDynChangeTheta(&stUpdate, &stUpdate.stMovePos))
        CAM_fn_vComputeMovePos(&stUpdate);
    if (CAM_g_bVisFailureBeforeBetterPos) {
        p_stCineinfo = p_stUpdate->p_stCineinfo;
        stD1.xX = p_stCineinfo->stLastFailedOrigin.xX - stUpdate.stMovePos.xX;
        stD1.xY = p_stCineinfo->stLastFailedOrigin.xY - stUpdate.stMovePos.xY;
        stD1.xZ = p_stCineinfo->stLastFailedOrigin.xZ - stUpdate.stMovePos.xZ;
        stD2.xX = p_stCineinfo->stLastFailedOrigin.xX - p_stUpdate->stCameraPos.xX;
        stD2.xY = p_stCineinfo->stLastFailedOrigin.xY - p_stUpdate->stCameraPos.xY;
        stD2.xZ = p_stCineinfo->stLastFailedOrigin.xZ - p_stUpdate->stCameraPos.xZ;
        xDist1 = CAM_fn_xNormV5(&stD1);
        if (CAM_fn_xNormV5(&stD2) > xDist1)
            return 0;
    }
    p_stCineinfo = p_stUpdate->p_stCineinfo;
    cFlags = 0;
    if ((p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_NewIdealPos) && p_stCineinfo->eState == CAM_C_lStateNewIdealPos) {
        cFlags = 3;
        if (p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_NoVisibility)
            cFlags = (ubiS8)(cFlags & ~1);
    }
    if ((ubiS8)CAM_fn_cIsWantedPosIncorrect(&stUpdate, &stUpdate.stMovePos, cFlags))
        return 0;
    CAM_fn_vCopyWordsV5(&p_stUpdate->stMovePos, &stUpdate.stMovePos);
    CAM_fn_vCopyWordsV5(&p_stUpdate->stMove, &stUpdate.stMove);
    return 1;
}

#define CAM_C_swConstFlag_NoVisFailureProjection 0x0008  /* (supposé) */

/* 0x7b1b0 : contrainte de déplacement après un échec de visibilité : la position voulue est le dernier point
 * d'échec, déplacé de la projection de (position calculée - point d'échec) sur la direction (point de
 * référence - point d'échec) ; elle devient la position calculée et le nouveau point d'échec
 * EN: movement constraint after a visibility failure: the wanted position is the last failure point, moved by
 * the projection of (computed position - failure point) onto the direction (reference point - failure
 * point); it becomes the computed position and the new failure point */
void CAM_fn_vConstraintMoveAfterVisFailure(CAM_tdstUpdateCamera *p_stUpdate)
{
    MTH3D_tdstVector stNew, stDir, *p_stFailed;
    MTH_tdxReal xInv;

    if (p_stUpdate->bTargetMoving && !(CAM_g_stCameraConstants.swFlags & CAM_C_swConstFlag_NoVisFailureProjection)) {
        p_stFailed = &p_stUpdate->p_stCineinfo->stLastFailedWanted;
        stNew.xY = p_stUpdate->stMovePos.xY - p_stFailed->xY;
        stNew.xX = p_stUpdate->stMovePos.xX - p_stFailed->xX;
        stNew.xZ = p_stUpdate->stMovePos.xZ - p_stFailed->xZ;
        stDir.xX = p_stUpdate->stReferencePoint.xX - p_stFailed->xX;
        stDir.xY = p_stUpdate->stReferencePoint.xY - p_stFailed->xY;
        stDir.xZ = p_stUpdate->stReferencePoint.xZ - p_stFailed->xZ;
        if ((CAM_fn_bIsZeroV5(stNew.xX) && CAM_fn_bIsZeroV5(stNew.xY) && CAM_fn_bIsZeroV5(stNew.xZ))
            || (CAM_fn_bIsZeroV5(stDir.xX) && CAM_fn_bIsZeroV5(stDir.xY) && CAM_fn_bIsZeroV5(stDir.xZ))) {
            CAM_fn_vCopyWordsV5(&stNew, &p_stUpdate->p_stCineinfo->stLastFailedWanted);
        } else {
            xInv = CAM_C_xOne / CAM_fn_xNormV5(&stDir);
            stDir.xY = stDir.xY * xInv;
            stDir.xX = stDir.xX * xInv;
            stDir.xZ = stDir.xZ * xInv;
            /* projection écrite composante par composante, chacune relue après sa mise à jour
             * EN: projection written component by component, each one re-read after its update */
            stNew.xX = stDir.xX * R3_FMA(stNew.xZ, stDir.xZ, R3_FMA(stNew.xX, stDir.xX, stNew.xY * stDir.xY));
            stNew.xY = stDir.xY * R3_FMA(stNew.xZ, stDir.xZ, R3_FMA(stNew.xX, stDir.xX, stNew.xY * stDir.xY));
            stNew.xZ = stDir.xZ * R3_FMA(stNew.xZ, stDir.xZ, R3_FMA(stNew.xX, stDir.xX, stNew.xY * stDir.xY));
            p_stFailed = &p_stUpdate->p_stCineinfo->stLastFailedWanted;
            stNew.xY = stNew.xY + p_stFailed->xY;
            stNew.xZ = stNew.xZ + p_stFailed->xZ;
            stNew.xX = stNew.xX + p_stFailed->xX;
        }
    } else {
        CAM_fn_vCopyWordsV5(&stNew, &p_stUpdate->p_stCineinfo->stLastFailedWanted);
    }
    p_stUpdate->stMove.xX = stNew.xX - p_stUpdate->stCameraPos.xX;
    p_stUpdate->stMove.xY = stNew.xY - p_stUpdate->stCameraPos.xY;
    p_stUpdate->stMove.xZ = stNew.xZ - p_stUpdate->stCameraPos.xZ;
    CAM_fn_vCopyWordsV5(&p_stUpdate->stMovePos, &stNew);
    CAM_fn_vComputeCineinfoCurrentForAPosition(p_stUpdate, &stNew);
    R3_CopyWord(&p_stUpdate->p_stCineinfo->stLastFailedWanted.xX, &p_stUpdate->stMovePos.xX);
    R3_CopyWord(&p_stUpdate->p_stCineinfo->stLastFailedWanted.xY, &p_stUpdate->stMovePos.xY);
    R3_CopyWord(&p_stUpdate->p_stCineinfo->stLastFailedWanted.xZ, &p_stUpdate->stMovePos.xZ);
}

/* Dynamique (bloc DNM) de l'acteur visé, si elle existe et que l'acteur est posé sur une plate-forme :
 * rend la plate-forme, sinon NULL
 * EN: Dynamics (DNM block) of the aimed actor, if it exists and the actor rests on a platform: returns the
 * platform, otherwise NULL */
static HIE_tdstSuperObject *CAM_fn_hGetTargetPlatformV5(HIE_tdstSuperObject *hTarget)
{
    DNM_stDynamics *p_stDyn;

    if (hTarget == NULL || M_hEngineObject(hTarget)->h_Dynam == NULL)
        return NULL;
    p_stDyn = fn_p_stDynamGetDynamics(M_hEngineObject(hTarget)->h_Dynam);
    if (p_stDyn == NULL || !(p_stDyn->ulEndFlags & DNM_C_ulEndFlagOnPlatform))
        return NULL;
    return p_stDyn->m_hPlatform;
}

/* 0x8ad60 : remplit la structure de mise à jour de la caméra hCamera (remise à zéro, dynamique, paramètres,
 * position) ; avec un acteur visé, vitesse moyenne de l'acteur (gardée si elle dépasse le seuil) et, s'il est
 * sur une plate-forme, déplacement de celle-ci (gardé s'il dépasse le seuil)
 * EN: fills the update structure of camera hCamera (reset to zero, dynamics, parameters, position); with an
 * aimed actor, average speed of the actor (kept if it exceeds the threshold) and, if it is on a platform,
 * movement of the latter (kept if it exceeds the threshold) */
void CAM_fn_vInitCameraStructure(HIE_tdstSuperObject *hCamera, CAM_tdstUpdateCamera *p_stUpdate)
{
    MTH3D_tdstVector stSpeed, stPlatformPos;
    MAT_tdstTransformation *p_stGlobal;
    DNM_stDynamics *p_stDyn;
    ubiS8 bMoving;

    memset(p_stUpdate, 0, sizeof(CAM_tdstUpdateCamera));
    p_stUpdate->p_stDynamics = fn_p_stDynamGetDynamics(M_hEngineObject(hCamera)->h_Dynam);
    p_stUpdate->p_stReport = p_stUpdate->p_stDynamics->m_pstReport;
    p_stUpdate->p_stCineinfo = M_hEngineObject(hCamera)->h_Cineinfo;
    p_stUpdate->hWork = M_hEngineObject(hCamera)->h_Cineinfo->hWork;
    p_stUpdate->hCurrent = M_hEngineObject(hCamera)->h_Cineinfo->hCurrent;
    p_stUpdate->hInit = M_hEngineObject(hCamera)->h_Cineinfo->hInit;
    p_stUpdate->hVisibility = M_hEngineObject(hCamera)->h_Cineinfo->hVisibility;
    p_stUpdate->hCamera = hCamera;
    p_stGlobal = (MAT_tdstTransformation *)hCamera->hGlobalMatrix;
    CAM_fn_vCopyWordsV5(&p_stUpdate->stCameraPos, (MTH3D_tdstVector *)&p_stGlobal->stTransformMatrix.stCol_3);
    if (p_stUpdate->hWork->hSuperObjectTargeted == NULL)
        return;
    CAM_fn_vAverageSpeed(p_stUpdate->p_stCineinfo, CAM_g_stCameraConstants.xAverageSpeedTime, &stSpeed);
    if (CAM_fn_xNormV5(&stSpeed) > CAM_g_stCameraConstants.xMovingSpeedThreshold) {
        CAM_fn_vCopyWordsV5(&p_stUpdate->stTargetAverageSpeed, &stSpeed);
        bMoving = 1;
    } else {
        p_stUpdate->stTargetAverageSpeed.xX = CAM_C_xZero;
        p_stUpdate->stTargetAverageSpeed.xY = CAM_C_xZero;
        p_stUpdate->stTargetAverageSpeed.xZ = CAM_C_xZero;
        bMoving = 0;
    }
    p_stUpdate->bKeepInertia = bMoving;
    if (CAM_fn_hGetTargetPlatformV5(p_stUpdate->hWork->hSuperObjectTargeted) == NULL) {
        p_stUpdate->bTargetMoving = p_stUpdate->bKeepInertia;
        CAM_fn_vCopyWordsV5(&p_stUpdate->stTargetMove, &p_stUpdate->stTargetAverageSpeed);
        return;
    }
    /* déplacement de l'acteur porté : translation de la seconde matrice complexe - translation précédente
     * EN: movement of the carried actor: translation of the second complex matrix - previous translation */
    p_stDyn = fn_p_stDynamGetDynamics(M_hEngineObject(p_stUpdate->hWork->hSuperObjectTargeted)->h_Dynam);
    CAM_fn_vCopyWordsV5(&stPlatformPos, (MTH3D_tdstVector *)&p_stDyn->m_stComplexMatrix2.stTransformMatrix.stCol_3);
    CAM_fn_vCopyWordsV5(&p_stUpdate->stTargetMove,
                        (MTH3D_tdstVector *)&p_stDyn->m_stPreviousMatrix.stTransformMatrix.stCol_3);
    stSpeed.xY = stPlatformPos.xY - p_stUpdate->stTargetMove.xY;
    stSpeed.xX = stPlatformPos.xX - p_stUpdate->stTargetMove.xX;
    stSpeed.xZ = stPlatformPos.xZ - p_stUpdate->stTargetMove.xZ;
    p_stUpdate->stTargetMove = stSpeed;
    p_stUpdate->bTargetMoving = CAM_fn_xNormV5(&stSpeed) > CAM_g_stCameraConstants.xMovingSpeedThreshold ? 1 : 0;
}

#define CAM_C_xFullTurn 6.2831854820251465f   /* 2π */

/* 0x8e9c0 : lance lNb segments de visibilité de A vers B, répartis en couronne : départs à x1 et arrivées à
 * x2 de l'axe (A, B), selon une direction perpendiculaire qui tourne de 2π / lNb à chaque segment. Rend 1 dès
 * qu'un segment touche (lNb = 1 : un seul segment, A -> B).
 * EN: casts lNb visibility segments from A to B, spread in a ring: starts at x1 and ends at x2 from axis
 * (A, B), along a perpendicular direction that turns by 2π / lNb for each segment. Returns 1 as soon as a
 * segment hits (lNb = 1: a single segment, A -> B). */
ubiS32 CAM_fn_cSendMultiSegment(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB,
                                MTH_tdxReal x1, MTH_tdxReal x2, ubiS32 lNb, tdstCineinfo *p_stCineinfo)
{
    MTH3D_tdstVector stDir, stPerp, stStart, stEnd;
    MTH_stRotation stRotation;
    MTH_tdxReal xInv, xDyZ, xDzZ, xDyO, xDxZ;
    ubiS32 i;

    if (lNb == 1)
        return CAM_fn_cSendSegment(p_stUpdate, p_stA, p_stB, p_stCineinfo);
    stDir.xY = p_stB->xY - p_stA->xY;
    stDir.xX = p_stB->xX - p_stA->xX;
    stDir.xZ = p_stB->xZ - p_stA->xZ;
    xInv = CAM_C_xOne / CAM_fn_xNormV5(&stDir);
    stDir.xY = xInv * stDir.xY;
    stDir.xZ = xInv * stDir.xZ;
    stDir.xX = stDir.xX * xInv;
    /* perpendiculaire : axe × Z, ou axe × X si l'axe est vertical (produits écrits avec les zéros)
     * EN: perpendicular: axis × Z, or axis × X if the axis is vertical (products written with the zeros) */
    xDyO = stDir.xY * CAM_C_xOne;
    xDzZ = stDir.xZ * CAM_C_xZero;
    xDyZ = stDir.xY * CAM_C_xZero;
    xDxZ = stDir.xX * CAM_C_xZero;
    stPerp.xX = xDyO - xDzZ;
    stPerp.xY = -R3_FMS(stDir.xX, CAM_C_xOne, xDzZ);
    stPerp.xZ = xDxZ - xDyZ;
    if (CAM_fn_bIsZeroV5(stPerp.xX) && CAM_fn_bIsZeroV5(stPerp.xY) && CAM_fn_bIsZeroV5(stPerp.xZ)) {
        stPerp.xX = xDyZ - xDzZ;
        stPerp.xY = R3_FMS(stDir.xZ, CAM_C_xOne, xDxZ);
        stPerp.xZ = xDxZ - xDyO;
    }
    xInv = CAM_C_xOne / CAM_fn_xNormV5(&stPerp);
    stRotation.xAngle = CAM_C_xFullTurn / (MTH_tdxReal)lNb;
    CAM_fn_vCopyWordsV5(&stRotation.stAxis, &stDir);
    stPerp.xX = stPerp.xX * xInv * x1;
    stPerp.xY = x1 * (xInv * stPerp.xY);
    stPerp.xZ = x1 * (xInv * stPerp.xZ);
    for (i = 0; i < lNb; i++) {
        stStart.xX = x1 * stPerp.xX + p_stA->xX;
        stStart.xY = x1 * stPerp.xY + p_stA->xY;
        stStart.xZ = x1 * stPerp.xZ + p_stA->xZ;
        stEnd.xX = x2 * stPerp.xX + p_stB->xX;
        stEnd.xY = x2 * stPerp.xY + p_stB->xY;
        stEnd.xZ = x2 * stPerp.xZ + p_stB->xZ;
        if (CAM_fn_cSendSegment(p_stUpdate, &stStart, &stEnd, p_stCineinfo))
            return 1;
        MTH_p_stRotationMulVector(&stRotation, &stPerp, &stPerp);
    }
    return 0;
}

#define CAM_C_xAxisNullEpsilon 0.0010000000474974513f
#define CAM_C_xMinProjectedLength 0.20000000298023224f

/* Les trois composantes sont-elles inférieures à 0,001 en valeur absolue ?
 * EN: Are all three components below 0.001 in absolute value? */
static ACP_tdxBool CAM_fn_bIsNearlyNullV5(MTH3D_tdstVector *p_stV)
{
    return R3_BitsFloat(R3_FloatBits(p_stV->xX) & 0x7FFFFFFFu) < CAM_C_xAxisNullEpsilon
           && R3_BitsFloat(R3_FloatBits(p_stV->xY) & 0x7FFFFFFFu) < CAM_C_xAxisNullEpsilon
           && R3_BitsFloat(R3_FloatBits(p_stV->xZ) & 0x7FFFFFFFu) < CAM_C_xAxisNullEpsilon;
}

/* Normalise *p_stV sur place (composantes relues après la racine)
 * EN: Normalizes *p_stV in place (components re-read after the square root) */
static void CAM_fn_vNormalizeInPlaceV5(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xInv = CAM_C_xOne / CAM_fn_xNormV5(p_stV);
    MTH3D_tdstVector stR;

    stR.xX = xInv * p_stV->xX;
    stR.xY = xInv * p_stV->xY;
    stR.xZ = xInv * p_stV->xZ;
    *p_stV = stR;
}

/* *p_stDst = *p_stA × *p_stB, les six composantes lues avant d'écrire
 * EN: *p_stDst = *p_stA × *p_stB, all six components read before writing */
static void CAM_fn_vCrossV5(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    MTH3D_tdstVector stR;

    stR.xX = R3_FMS(p_stA->xY, p_stB->xZ, p_stA->xZ * p_stB->xY);
    stR.xY = R3_FMS(p_stA->xZ, p_stB->xX, p_stA->xX * p_stB->xZ);
    stR.xZ = R3_FMS(p_stA->xX, p_stB->xY, p_stA->xY * p_stB->xX);
    *p_stDst = stR;
}

/* 0x147770 : repère de la caméra : Y = position - cible (normé s'il n'est pas nul) ; si Y projeté sur le plan
 * de l'axe *p_stZ est trop court (< 0,2), l'axe Z devient l'axe K de la caméra ; X = Y × Z normé (axe K
 * aussi si X est nul) ; Z = X × Y normé
 * EN: camera frame: Y = position - target (normalized if not null); if Y projected onto the plane of axis
 * *p_stZ is too short (< 0.2), axis Z becomes the camera's K axis; X = Y × Z normalized (K axis too if X is
 * null); Z = X × Y normalized */
void CAM_fn_vComputeCameraSystemAxis(DNM_stDynamics *p_stDynamics, HIE_tdstSuperObject *hCamera,
                                     MTH3D_tdstVector *p_stPos, MTH3D_tdstVector *p_stTarget,
                                     MTH3D_tdstVector *p_stX, MTH3D_tdstVector *p_stY, MTH3D_tdstVector *p_stZ)
{
    MTH3D_tdstVector stProj, stY;
    MTH_tdxReal xXx, xXy, xXz, xInv;

    (void)p_stDynamics;
    stY.xX = p_stPos->xX - p_stTarget->xX;
    stY.xY = p_stPos->xY - p_stTarget->xY;
    stY.xZ = p_stPos->xZ - p_stTarget->xZ;
    *p_stY = stY;
    CAM_fn_vCopyWordsV5(&stProj, p_stY);
    if (!CAM_fn_bIsNearlyNullV5(p_stY))
        CAM_fn_vNormalizeInPlaceV5(p_stY);
    MTH_fn_vVectorPlaneProjection(&stProj, &stProj, p_stZ, p_stZ);
    if (CAM_fn_xNormV5(&stProj) < CAM_C_xMinProjectedLength)
        MAT_fn_vGetRotationVectorBaseK((MAT_tdstTransformation *)hCamera->hGlobalMatrix, p_stZ);
    CAM_fn_vCrossV5(p_stX, p_stY, p_stZ);
    if (CAM_fn_bIsZeroV5(p_stX->xX) && CAM_fn_bIsZeroV5(p_stX->xY) && CAM_fn_bIsZeroV5(p_stX->xZ)) {
        MAT_fn_vGetRotationVectorBaseK((MAT_tdstTransformation *)hCamera->hGlobalMatrix, p_stZ);
        CAM_fn_vCrossV5(p_stX, p_stY, p_stZ);
    }
    xInv = CAM_C_xOne / CAM_fn_xNormV5(p_stX);
    xXx = xInv * p_stX->xX;
    xXy = xInv * p_stX->xY;
    xXz = xInv * p_stX->xZ;
    p_stX->xX = xXx;
    p_stX->xY = xXy;
    p_stX->xZ = xXz;
    /* Z = X × Y : X pris dans les registres, Y relu | EN: Z = X × Y: X taken from the registers, Y re-read */
    stY = *p_stY;
    p_stZ->xX = R3_FMS(xXy, stY.xZ, xXz * stY.xY);
    p_stZ->xY = R3_FMS(xXz, stY.xX, xXx * stY.xZ);
    p_stZ->xZ = R3_FMS(xXx, stY.xY, xXy * stY.xX);
    CAM_fn_vNormalizeInPlaceV5(p_stZ);
}

#define CAM_C_xRightAngle 1.5707963705062866f

/* Normalise *p_stV si l'une de ses composantes dépasse 0,001 ; rend 0 sinon (vecteur quasi nul)
 * EN: Normalizes *p_stV if one of its components exceeds 0.001; returns 0 otherwise (nearly null vector) */
static ACP_tdxBool CAM_fn_bNormalizeIfNotNullV5(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xInv;
    MTH3D_tdstVector stR;

    if (CAM_fn_bIsNearlyNullV5(p_stV))
        return 0;
    xInv = CAM_C_xOne / CAM_fn_xNormV5(p_stV);
    stR.xX = p_stV->xX * xInv;
    stR.xY = xInv * p_stV->xY;
    stR.xZ = xInv * p_stV->xZ;
    *p_stV = stR;
    return 1;
}

/* 0x14a240 : angle horizontal (autour de l'axe *p_stRef) de *p_stA à *p_stB, signé selon le sens de
 * rotation ; 0 si l'un des vecteurs projetés est quasi nul
 * EN: horizontal angle (around axis *p_stRef) from *p_stA to *p_stB, signed according to the direction of
 * rotation; 0 if one of the projected vectors is nearly null */
MTH_tdxReal CAM_fn_xComputeHorizontalAngle(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stRef)
{
    MTH3D_tdstVector stA, stB, stRef;
    MTH_stRotation stRotation;

    CAM_fn_vCopyWordsV5(&stA, p_stA);
    CAM_fn_vCopyWordsV5(&stB, p_stB);
    CAM_fn_vCopyWordsV5(&stRef, p_stRef);
    MTH_fn_vVectorPlaneProjection(&stA, &stA, &stRef, &stRef);
    if (!CAM_fn_bNormalizeIfNotNullV5(&stA))
        return CAM_C_xZero;
    MTH_fn_vVectorPlaneProjection(&stB, &stB, &stRef, &stRef);
    if (!CAM_fn_bNormalizeIfNotNullV5(&stB))
        return CAM_C_xZero;
    MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, &stA, &stB);
    if (R3_FMA(stRotation.stAxis.xZ, stRef.xZ, R3_FMA(stRotation.stAxis.xX, stRef.xX, stRotation.stAxis.xY * stRef.xY))
        < CAM_C_xZero)
        return R3_BitsFloat(R3_FloatBits(stRotation.xAngle) + 0x80000000u);
    return stRotation.xAngle;
}

/* Élévation de *p_stV au-dessus du plan de normale *p_stRef (négative au-delà de l'angle droit avec l'axe) ;
 * 0 si le vecteur est orthogonal à l'axe (produit scalaire < 0,001 en valeur absolue avec bQuasi, nul sinon :
 * l'original ne fait pas le même test pour A et pour B) ou si sa projection est quasi nulle
 * EN: Elevation of *p_stV above the plane of normal *p_stRef (negative beyond a right angle with the axis); 0
 * if the vector is orthogonal to the axis (dot product < 0.001 in absolute value with bQuasi, zero
 * otherwise: the original does not do the same test for A and for B) or if its projection is nearly null */
static MTH_tdxReal CAM_fn_xElevationV5(MTH3D_tdstVector *p_stV, MTH3D_tdstVector *p_stRef, ACP_tdxBool bQuasi)
{
    MTH3D_tdstVector stV, stProj;
    MTH_stRotation stRotation;
    MTH_tdxReal xAngle, xInv, xAbsDot;

    CAM_fn_vCopyWordsV5(&stV, p_stV);
    xAbsDot = R3_BitsFloat(R3_FloatBits(R3_FMA(stV.xZ, p_stRef->xZ, R3_FMA(stV.xX, p_stRef->xX, stV.xY * p_stRef->xY)))
                           & 0x7FFFFFFFu);
    if (bQuasi ? xAbsDot < CAM_C_xAxisNullEpsilon : CAM_fn_bIsZeroV5(xAbsDot))
        return CAM_C_xZero;
    MTH_fn_vVectorPlaneProjection(&stProj, &stV, p_stRef, p_stRef);
    if (CAM_fn_bIsNearlyNullV5(&stProj))
        return CAM_C_xZero;
    xInv = CAM_C_xOne / CAM_fn_xNormV5(&stV);
    stV.xX = stV.xX * xInv;
    stV.xY = xInv * stV.xY;
    stV.xZ = xInv * stV.xZ;
    xInv = CAM_C_xOne / CAM_fn_xNormV5(&stProj);
    stProj.xX = stProj.xX * xInv;
    stProj.xY = xInv * stProj.xY;
    stProj.xZ = xInv * stProj.xZ;
    MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, &stV, &stProj);
    xAngle = stRotation.xAngle;
    MTH_p_stRotationComputeRotationWith2Vectors(&stRotation, &stV, p_stRef);
    if (stRotation.xAngle > CAM_C_xRightAngle)
        xAngle = R3_BitsFloat(R3_FloatBits(xAngle) + 0x80000000u);
    return xAngle;
}

/* 0x149d80 : angle vertical de *p_stA à *p_stB (différence de leurs élévations par rapport au plan de
 * normale *p_stRef)
 * EN: vertical angle from *p_stA to *p_stB (difference of their elevations relative to the plane of normal
 * *p_stRef) */
MTH_tdxReal CAM_fn_xComputeVerticalAngle(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stRef)
{
    MTH3D_tdstVector stRef;
    MTH_tdxReal xA;

    CAM_fn_vCopyWordsV5(&stRef, p_stRef);
    xA = CAM_fn_xElevationV5(p_stA, &stRef, 1);
    return CAM_fn_xElevationV5(p_stB, &stRef, 0) - xA;
}

/* ======== Vague 5 : conditions et procédures de drapeaux ========
 * EN: ======== Wave 5: flag conditions and procedures ======== */

/* Identifiants de CAM_fn_p_stIs | EN: Identifiers of CAM_fn_p_stIs */
#define CAM_C_eCondIsActive 153
#define CAM_C_eCondIsViewportOfType 154
#define CAM_C_eCondIAFlagFirst 155      /* 155 … 162 : bits 0x01 … 0x80 de uwIAFlags
                                         * EN: 155 … 162: bits 0x01 … 0x80 of uwIAFlags */
#define CAM_C_eCondDNMFlagFirst 163     /* 163 … 170 : bits 0x01 … 0x80 de uwDNMFlags
                                         * EN: 163 … 170: bits 0x01 … 0x80 of uwDNMFlags */
#define CAM_C_eCondForcePosition 171
#define CAM_C_eCondForceTarget 172
#define CAM_C_eCondForceAxis 173
#define CAM_C_uwAIErrUnknownCondition 43

/* 0x7d1c0 : conditions sur les paramètres d'une caméra. Premier paramètre : mode (1 : paramètres de travail
 * s'ils priment, sinon courants ; -1 : initiaux ; autre : de visibilité s'ils s'appliquent, sinon courants).
 * Le résultat est le bit lui-même (non ramené à 1).
 * EN: conditions on a camera's parameters. First parameter: mode (1: working parameters if they take
 * precedence, otherwise current ones; -1: initial; other: visibility ones if they apply, otherwise current
 * ones). The result is the bit itself (not reduced to 1). */
tdstNodeInterpret *CAM_fn_p_stIs(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 *p_lResult)
{
    ubiS32 eCondId = p_stNode[-1].lParam;
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
    HIE_tdstSuperObject *hPerso;
    tdstCineinfo *p_stCineinfo;
    tdstInternalStructurCineinfo *p_stInternal;

    fn_vGetUltraOperatorPerso((ubiU8)fn_ucGetConditionUltraOperator(eCondId), hSO, &hPerso);
    p_stCineinfo = CAM_M_hCineinfo(hPerso);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    if (stParam.uParam.lValue == 1)
        p_stInternal = (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_Work) ? p_stCineinfo->hWork : p_stCineinfo->hCurrent;
    else if (stParam.uParam.lValue == -1)
        p_stInternal = p_stCineinfo->hInit;
    else
        p_stInternal = (p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility) ? p_stCineinfo->hVisibility
                                                                                     : p_stCineinfo->hCurrent;
    switch (eCondId) {
    case CAM_C_eCondIsActive:
        *p_lResult = p_stInternal->bIsActive;
        break;
    case CAM_C_eCondIsViewportOfType:
        p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
        *p_lResult = p_stInternal->eTypeOfViewport == stParam.uParam.lValue;
        break;
    case CAM_C_eCondIAFlagFirst: case CAM_C_eCondIAFlagFirst + 1: case CAM_C_eCondIAFlagFirst + 2:
    case CAM_C_eCondIAFlagFirst + 3: case CAM_C_eCondIAFlagFirst + 4: case CAM_C_eCondIAFlagFirst + 5:
    case CAM_C_eCondIAFlagFirst + 6: case CAM_C_eCondIAFlagFirst + 7:
        *p_lResult = p_stInternal->uwIAFlags & (1u << (eCondId - CAM_C_eCondIAFlagFirst));
        break;
    case CAM_C_eCondDNMFlagFirst: case CAM_C_eCondDNMFlagFirst + 1: case CAM_C_eCondDNMFlagFirst + 2:
    case CAM_C_eCondDNMFlagFirst + 3: case CAM_C_eCondDNMFlagFirst + 4: case CAM_C_eCondDNMFlagFirst + 5:
    case CAM_C_eCondDNMFlagFirst + 6: case CAM_C_eCondDNMFlagFirst + 7:
        *p_lResult = p_stInternal->uwDNMFlags & (1u << (eCondId - CAM_C_eCondDNMFlagFirst));
        break;
    case CAM_C_eCondForcePosition:
        *p_lResult = p_stInternal->uwIAFlags & CAM_C_uwIAFlag_ForcePosition;
        break;
    case CAM_C_eCondForceTarget:
        *p_lResult = p_stInternal->uwIAFlags & CAM_C_uwIAFlag_ForceTarget;
        break;
    case CAM_C_eCondForceAxis:
        *p_lResult = p_stInternal->uwIAFlags & CAM_C_uwIAFlag_ForceAxis;
        break;
    default:
        fn_vOnAIErm_M_UpdateLastError(CAM_C_uwAIErrUnknownCondition, NULL);
        break;
    }
    return p_stNode;
}

/* Pose ou retire (paramètres : mode, valeur ; valeur -1 : celle des paramètres initiaux) un drapeau de
 * caméra choisi par l'identifiant de procédure : premier identifiant = tous les drapeaux initiaux, puis un
 * bit par identifiant (a_uwBits). p_uwInit… sont des décalages de champ (uwIAFlags ou uwDNMFlags).
 * EN: Sets or removes (parameters: mode, value; value -1: that of the initial parameters) a camera flag chosen
 * by the procedure identifier: first identifier = all the initial flags, then one bit per identifier
 * (a_uwBits). p_uwInit… are field offsets (uwIAFlags or uwDNMFlags). */
static tdstNodeInterpret *CAM_fn_p_stSetFlagsV5(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode, ubiS32 eFirst,
                                               const ubiU16 *a_uwBits, ubiS32 lNbBits, ubiU32 ulFieldOffset)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    ubiS32 lMode, lSet;
    ubiU16 uwFlag = 0, uwInit;

#define CAM_M_p_uwFlags(p_stInternal) ((ubiU16 *)((ubiU8 *)(p_stInternal) + ulFieldOffset))
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lSet = stParam.uParam.lValue;
    if (eProcId == eFirst) {
        uwFlag = *CAM_M_p_uwFlags(p_stCineinfo->hInit);
    } else if ((ubiU32)(eProcId - eFirst - 1) < (ubiU32)lNbBits) {
        uwFlag = a_uwBits[eProcId - eFirst - 1];
        if (lSet == -1) {
            uwInit = *CAM_M_p_uwFlags(p_stCineinfo->hInit);
            lSet = (uwInit & uwFlag) ? 1 : 0;
        }
    }
    CAM_fn_vSetResetInternalFlag(p_stCineinfo, CAM_M_p_uwFlags(p_stCineinfo->hCurrent),
                                 CAM_M_p_uwFlags(p_stCineinfo->hVisibility), CAM_M_p_uwFlags(p_stCineinfo->hWork), lMode,
                                 lSet, uwFlag);
#undef CAM_M_p_uwFlags
    return p_stNode;
}

#define CAM_C_eProcSetIAFlagsFirst 597    /* 597 : drapeaux initiaux ; 598 … 605 : bits 0x01 … 0x80
                                           * EN: 597: initial flags; 598 … 605: bits 0x01 … 0x80 */
#define CAM_C_eProcSetDNMFlagsFirst 606   /* 606 : drapeaux initiaux ; 607 … 615 : bits ci-dessous
                                           * EN: 606: initial flags; 607 … 615: bits below */

/* 0x80360 : pose ou retire un drapeau d'IA de la caméra | EN: sets or removes an AI flag of the camera */
tdstNodeInterpret *CAM_fn_p_stSetIAFlags(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    static const ubiU16 a_uwBits[8] = { 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80 };

    return CAM_fn_p_stSetFlagsV5(hSO, p_stNode, CAM_C_eProcSetIAFlagsFirst, a_uwBits, 8,
                                 __builtin_offsetof(tdstInternalStructurCineinfo, uwIAFlags));
}

/* 0x800a0 : pose ou retire un drapeau de mécanique de la caméra (0x80 avant 0x40 dans l'ordre des
 * identifiants)
 * EN: sets or removes a mechanics flag of the camera (0x80 before 0x40 in the order of the identifiers) */
tdstNodeInterpret *CAM_fn_p_stSetDNMFlags(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    static const ubiU16 a_uwBits[9] = { 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x80, 0x40, 0x100 };

    return CAM_fn_p_stSetFlagsV5(hSO, p_stNode, CAM_C_eProcSetDNMFlagsFirst, a_uwBits, 9,
                                 __builtin_offsetof(tdstInternalStructurCineinfo, uwDNMFlags));
}

/* ======== Vague 5 : paramètres réels ======== | EN: ======== Wave 5: float parameters ======== */

/* Les paramètres réels de la caméra, de xDistMin (+0x18) à xZMax (+0x64), sont désignés par leur rang
 * EN: The float parameters of the camera, from xDistMin (+0x18) to xZMax (+0x64), are designated by their rank */
#define CAM_C_ulFirstRealParameter __builtin_offsetof(tdstInternalStructurCineinfo, xDistMin)
#define CAM_C_lNbRealParameters 20
#define CAM_M_p_xRealParameter(p_stInternal, lRank) \
    ((MTH_tdxReal *)((ubiU8 *)(p_stInternal) + CAM_C_ulFirstRealParameter + 4 * (lRank)))

#define CAM_C_eFuncGetFirstRealParameter 382    /* 382 … 401 */
#define CAM_C_eProcChangeFirstRealParameter 572 /* 572 … 591 */

/* 0x7e4e0 : valeur d'un paramètre réel de la caméra (premier paramètre : mode, comme CAM_fn_p_stIs).
 * Identifiant inconnu : lecture à l'adresse nulle, comme l'original.
 * EN: value of a float parameter of the camera (first parameter: mode, like CAM_fn_p_stIs).
 * Unknown identifier: read at the null address, like the original. */
tdstNodeInterpret *CAM_fn_p_stGetRealParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                               tdstGetSetParam *p_stParam)
{
    ubiS32 eFuncId = p_stNode[-1].lParam;
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetFunctionPerso(hSO, p_stNode));
    MTH_tdxReal *p_xInit = NULL, *p_xCurrent = NULL, *p_xWork = NULL, *p_xVisibility = NULL;
    ubiS32 lMode, lRank;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, p_stParam);
    lMode = p_stParam->uParam.lValue;
    lRank = eFuncId - CAM_C_eFuncGetFirstRealParameter;
    if ((ubiU32)lRank < CAM_C_lNbRealParameters) {
        p_xInit = CAM_M_p_xRealParameter(p_stCineinfo->hInit, lRank);
        p_xCurrent = CAM_M_p_xRealParameter(p_stCineinfo->hCurrent, lRank);
        p_xWork = CAM_M_p_xRealParameter(p_stCineinfo->hWork, lRank);
        p_xVisibility = CAM_M_p_xRealParameter(p_stCineinfo->hVisibility, lRank);
    }
    if (lMode == 1)
        p_stParam->uParam.xValue = (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_Work) ? *p_xWork : *p_xCurrent;
    else if (lMode == -1)
        p_stParam->uParam.xValue = *p_xInit;
    else
        p_stParam->uParam.xValue =
            (p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility) ? *p_xVisibility : *p_xCurrent;
    p_stParam->eType = AI_C_eGetSetTypeReal;
    return p_stNode;
}

/* 0x80d70 : change un paramètre réel de la caméra (paramètres : mode, comment, valeur) ; identifiant
 * inconnu : pointeurs nuls transmis
 * EN: changes a float parameter of the camera (parameters: mode, how, value); unknown identifier: null pointers
 * passed on */
tdstNodeInterpret *CAM_fn_p_stChangeRealParameter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    ubiS32 eProcId = p_stNode[-1].lParam;
    tdstGetSetParam stParam = {{0}, 0};   /* pile à zéro au banc : valeur lue si l'évaluation ne l'écrit pas
                                           * EN: zeroed stack on the test bench: value read if the evaluation does
                                           * not write it */
    tdstCineinfo *p_stCineinfo = CAM_M_hCineinfo(CAM_fn_hGetProcedurePerso(hSO, p_stNode));
    MTH_tdxReal *p_xInit = NULL, *p_xCurrent = NULL, *p_xVisibility = NULL, *p_xWork = NULL;
    ubiS32 lMode, lHow, lRank;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lMode = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lHow = stParam.uParam.lValue;
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    lRank = eProcId - CAM_C_eProcChangeFirstRealParameter;
    if ((ubiU32)lRank < CAM_C_lNbRealParameters) {
        p_xInit = CAM_M_p_xRealParameter(p_stCineinfo->hInit, lRank);
        p_xCurrent = CAM_M_p_xRealParameter(p_stCineinfo->hCurrent, lRank);
        p_xVisibility = CAM_M_p_xRealParameter(p_stCineinfo->hVisibility, lRank);
        p_xWork = CAM_M_p_xRealParameter(p_stCineinfo->hWork, lRank);
    }
    CAM_fn_vChangeARealParameter(p_stCineinfo, p_xInit, p_xCurrent, p_xVisibility, p_xWork, lMode, lHow,
                                 stParam.uParam.xValue);
    return p_stNode;
}

#define CAM_C_xRailMinParam 9.999999747378752e-05f

/* 0x8b080 : déplacement de la caméra sur le rail [A, B] (position actuelle C sur le rail, supposé) :
 * paramètre t de la projection du point de référence sur le rail depuis C (vers A, ou vers B — sens
 * inverse — si C est en A). La caméra avance vers une extrémité jusqu'au point où le point de référence est à
 * xDist, sans dépasser l'extrémité. *p_stOut reçoit la nouvelle position (inchangée si t est quasi nul).
 * EN: movement of the camera on rail [A, B] (current position C on the rail, assumed): parameter t of the
 * projection of the reference point onto the rail from C (toward A, or toward B — reverse direction — if C
 * is at A). The camera moves toward an end up to the point where the reference point is at xDist, without
 * going past the end. *p_stOut receives the new position (unchanged if t is nearly zero). */
void Cam_fn_vComputeMovingOnRail(CAM_tdstUpdateCamera *p_stUpdate, MTH3D_tdstVector *p_stOut, MTH3D_tdstVector *p_stA,
                                 MTH3D_tdstVector *p_stB, MTH_tdxReal xDist)
{
    MTH3D_tdstVector *p_stC = &p_stUpdate->stCameraPos;
    MTH3D_tdstVector stEnd;
    MTH_tdxReal xUx, xUy, xUz, xRx, xRy, xRz, xSqLen, xT, xDx, xDy, xDz, xPx, xPy, xPz, xEx, xEy, xEz;
    MTH_tdxReal xSqDist, xSqE, xLenPC, xMove, xHalf, xSqW, xInv;
    ubiS8 bReversed = 0;

    CAM_fn_vComputeReferencePoint(p_stUpdate);
    xUx = p_stA->xX - p_stC->xX;
    xUy = p_stA->xY - p_stC->xY;
    xUz = p_stA->xZ - p_stC->xZ;
    xRx = p_stUpdate->stReferencePoint.xX - p_stC->xX;
    xRy = p_stUpdate->stReferencePoint.xY - p_stC->xY;
    xRz = p_stUpdate->stReferencePoint.xZ - p_stC->xZ;
    CAM_fn_vCopyWordsV5(&stEnd, p_stA);
    xSqLen = xUz * xUz + (xUx * xUx + xUy * xUy);
    if (CAM_fn_bIsZeroV5(xSqLen)) {
        xUx = p_stC->xX - p_stB->xX;
        xUy = p_stC->xY - p_stB->xY;
        xUz = p_stC->xZ - p_stB->xZ;
        CAM_fn_vCopyWordsV5(&stEnd, p_stB);
        xSqLen = xUz * xUz + (xUx * xUx + xUy * xUy);
        if (CAM_fn_bIsZeroV5(xSqLen)) {
            CAM_fn_vCopyWordsV5(p_stOut, p_stC);
            return;
        }
        bReversed = 1;
    }
    xT = R3_FMA(xUz, xRz, R3_FMA(xUx, xRx, xUy * xRy)) / xSqLen;
    if (R3_BitsFloat(R3_FloatBits(xT) & 0x7FFFFFFFu) < CAM_C_xRailMinParam)
        return;
    if (bReversed) {
        xDx = p_stC->xX - stEnd.xX;
        xDy = p_stC->xY - stEnd.xY;
        xDz = p_stC->xZ - stEnd.xZ;
    } else {
        xDx = stEnd.xX - p_stC->xX;
        xDy = stEnd.xY - p_stC->xY;
        xDz = stEnd.xZ - p_stC->xZ;
    }
    xDx = xT * xDx;
    xDy = xT * xDy;
    xDz = xT * xDz;
    xSqDist = xDist * xDist;
    /* projection P = C + t × d ; écart du point de référence à P
     * EN: projection P = C + t × d; difference from the reference point to P */
    xEx = xRx - xDx;
    xEy = xRy - xDy;
    xEz = xRz - xDz;
    xPx = (p_stC->xX + xDx) - p_stC->xX;
    xPy = (p_stC->xY + xDy) - p_stC->xY;
    xPz = (p_stC->xZ + xDz) - p_stC->xZ;
    xSqE = xEz * xEz + (xEx * xEx + xEy * xEy);
    xLenPC = (MTH_tdxReal)sqrt((double)(xPz * xPz + (xPx * xPx + xPy * xPy)));
    if (!(xSqE > xSqDist)) {
        xHalf = (MTH_tdxReal)sqrt((double)(xSqDist - xSqE));
        if (xHalf > xLenPC) {
            xMove = xHalf - xLenPC;
            if (xT > CAM_C_xZero)
                CAM_fn_vCopyWordsV5(&stEnd, p_stB);
            else if (bReversed)
                return;
        } else {
            xMove = xLenPC - xHalf;
            if (xT < CAM_C_xZero)
                CAM_fn_vCopyWordsV5(&stEnd, p_stB);
            else if (bReversed)
                return;
        }
    } else {
        if (xT < CAM_C_xZero)
            CAM_fn_vCopyWordsV5(&stEnd, p_stB);
        else if (bReversed)
            return;
        xMove = xLenPC;
    }
    xDx = stEnd.xX - p_stC->xX;
    xDy = stEnd.xY - p_stC->xY;
    xDz = stEnd.xZ - p_stC->xZ;
    xSqW = xDz * xDz + (xDx * xDx + xDy * xDy);
    if (xMove > (MTH_tdxReal)sqrt((double)xSqW)) {
        CAM_fn_vCopyWordsV5(p_stOut, &stEnd);
        return;
    }
    xInv = CAM_C_xOne / (MTH_tdxReal)sqrt((double)xSqW);
    xDx = xDx * xInv;
    xDy = xDy * xInv;
    xDz = xDz * xInv;
    xPx = p_stC->xX + xMove * xDx;
    xPy = p_stC->xY + xMove * xDy;
    xPz = p_stC->xZ + xMove * xDz;
    p_stOut->xX = xPx;
    p_stOut->xY = xPy;
    p_stOut->xZ = xPz;
}

#define CAM_C_xRailDistTolerance 0.10000000149011612f

/* Point de passage lIndex du chemin, ou *p_stDefault s'il n'existe pas ; rend le point de passage
 * EN: Waypoint lIndex of the path, or *p_stDefault if it does not exist; returns the waypoint */
static WP_tdstWayPoint *CAM_fn_hGetRailVertexV5(tdstMSWay *p_stMSWay, ubiS32 lIndex, MTH3D_tdstVector *p_stVertex,
                                               MTH3D_tdstVector *p_stDefault)
{
    WP_tdstWayPoint *hWP = MSWay_fn_hGetWayPointOfPath(p_stMSWay, lIndex);

    if (hWP != NULL)
        WP_fnv_WayPoint_GetVertex(hWP, p_stVertex);
    else
        CAM_fn_vCopyWordsV5(p_stVertex, p_stDefault);
    return hWP;
}

/* 0x7f140 : fait avancer la caméra sur le chemin (rail) de son objet moteur, à la distance voulue de
 * l'acteur visé (xDistMin = xDistMax : cette distance, à 0,1 près ; sinon bornée par [xDistMin, xDistMax]),
 * et impose le résultat comme position (CAM_C_uwIAFlag_ForcePosition). Sans chemin : rien. Si la distance
 * convient déjà, la caméra reste sur place.
 * EN: moves the camera along the path (rail) of its engine object, to the wanted distance from the aimed actor
 * (xDistMin = xDistMax: that distance, within 0.1; otherwise bounded by [xDistMin, xDistMax]), and forces
 * the result as position (CAM_C_uwIAFlag_ForcePosition). Without a path: nothing. If the distance is
 * already suitable, the camera stays in place. */
tdstNodeInterpret *CAM_fn_p_stForceMovingOnRail(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    HIE_tdstSuperObject *hCamera = CAM_fn_hGetProcedurePerso(hSO, p_stNode);
    tdstMSWay *p_stMSWay = M_hEngineObject(hCamera)->h_MSWay;
    tdstCineinfo *p_stCineinfo = M_hEngineObject(hCamera)->h_Cineinfo;
    CAM_tdstUpdateCamera stUpdate;
    MTH3D_tdstVector *p_stCameraPos = &stUpdate.stCameraPos;
    MTH3D_tdstVector stTarget, stCur, stNext, stPrev, stOther, stOut;
    MAT_tdstTransformation *p_stTargetMatrix;
    WP_tdstWayPoint *hWP, *hBack;
    MTH_tdxReal xDistMin, xDistMax, xDist, xWanted = CAM_C_xZero, xDBack, xDBack2, xDFront;
    ubiS32 lIndex;
    ACP_tdxBool bFixedDist = 0, bStay = 0;

    if (p_stMSWay == NULL)
        return p_stNode;
    CAM_fn_vSetCineinfoWorkFromCurrent(p_stCineinfo);
    CAM_fn_vInitCameraStructure(hCamera, &stUpdate);
    xDistMin = p_stCineinfo->hWork->xDistMin;
    xDistMax = p_stCineinfo->hWork->xDistMax;
    if (xDistMin == xDistMax)
        bFixedDist = 1;
    p_stTargetMatrix = (MAT_tdstTransformation *)p_stCineinfo->hWork->hSuperObjectTargeted->hLocalMatrix;
    CAM_fn_vCopyWordsV5(&stTarget, (MTH3D_tdstVector *)&p_stTargetMatrix->stTransformMatrix.stCol_3);
    stCur.xX = p_stCameraPos->xX - stTarget.xX;
    stCur.xY = p_stCameraPos->xY - stTarget.xY;
    stCur.xZ = p_stCameraPos->xZ - stTarget.xZ;
    xDist = CAM_fn_xNormV5(&stCur);
    if (bFixedDist) {
        if (R3_BitsFloat(R3_FloatBits(xDistMin - xDist) & 0x7FFFFFFFu) < CAM_C_xRailDistTolerance) {
            bStay = 1;
            CAM_fn_vCopyWordsV5(&stOut, p_stCameraPos);
        } else {
            xWanted = xDistMin;
        }
    } else if (xDist < xDistMin) {
        xWanted = xDistMin;
    } else if (xDist > xDistMax) {
        xWanted = xDistMax;
    } else {
        xWanted = xDistMax;
        bStay = 1;
        CAM_fn_vCopyWordsV5(&stOut, p_stCameraPos);
    }
    CAM_fn_vCopyWordsV5(&stOut, p_stCameraPos);
    if (!bStay) {
        CAM_fn_vComputeReferencePoint(&stUpdate);
        lIndex = MSWay_fn_lGetCurrentIndexInPath(p_stMSWay);
        hWP = MSWay_fn_hGetWayPointOfPath(p_stMSWay, lIndex);
        MSWay_fn_lGetNumberWayPointInPath(p_stMSWay);
        WP_fnv_WayPoint_GetVertex(hWP, &stCur);
        if (CAM_fn_bEqualVectorWithEpsilon(&stCur, p_stCameraPos, WP_fnx_WayPoint_GetRadius(hWP))) {
            /* la caméra est sur le point de passage courant : part vers le plus proche des deux segments
             * EN: the camera is on the current waypoint: leaves toward the nearer of the two segments */
            CAM_fn_hGetRailVertexV5(p_stMSWay, lIndex - 1, &stPrev, &stCur);
            hBack = MSWay_fn_hGetWayPointOfPath(p_stMSWay, lIndex + 1);
            CAM_fn_vCopyWordsV5(&stNext, &stCur);
            if (hBack != NULL)
                WP_fnv_WayPoint_GetVertex(hBack, &stCur);
            /* stNext : point courant ; stCur : point suivant | EN: stNext: current point; stCur: next point */
            xDBack = Cam_fn_xComputeProjectionRail(&stUpdate.stReferencePoint, &stNext, &stPrev);
            if (xDBack > Cam_fn_xComputeProjectionRail(&stUpdate.stReferencePoint, &stNext, &stCur)) {
                CAM_g_lRailDirection = 1;
                MSWay_fn_lIncrementCurrentIndexInPath(p_stMSWay, 1);
                Cam_fn_vComputeMovingOnRail(&stUpdate, &stOut, &stCur, &stNext, xWanted);
            } else {
                CAM_g_lRailDirection = -1;
                MSWay_fn_lIncrementCurrentIndexInPath(p_stMSWay, -1);
                Cam_fn_vComputeMovingOnRail(&stUpdate, &stOut, &stNext, &stPrev, xWanted);
            }
        } else {
            /* entre deux points : stCur = point courant, stNext = point précédent dans le sens de parcours
             * EN: between two points: stCur = current point, stNext = previous point in the direction of travel */
            hBack = CAM_fn_hGetRailVertexV5(p_stMSWay, lIndex - CAM_g_lRailDirection, &stNext, &stCur);
            if (hBack == NULL)
                hBack = hWP;
            xDBack = Cam_fn_xComputeProjectionRail(&stUpdate.stReferencePoint, &stNext, &stCur);
            CAM_fn_hGetRailVertexV5(p_stMSWay, lIndex - 2 * CAM_g_lRailDirection, &stPrev, &stNext);
            xDBack2 = Cam_fn_xComputeProjectionRail(&stUpdate.stReferencePoint, &stNext, &stPrev);
            CAM_fn_hGetRailVertexV5(p_stMSWay, lIndex + CAM_g_lRailDirection, &stOther, &stCur);
            xDFront = Cam_fn_xComputeProjectionRail(&stUpdate.stReferencePoint, &stOther, &stCur);
            if (xDFront > xDBack) {
                if (xDBack > xDBack2) {
                    if (CAM_fn_bEqualVectorWithEpsilon(&stNext, p_stCameraPos, WP_fnx_WayPoint_GetRadius(hBack))) {
                        CAM_g_lRailDirection = -CAM_g_lRailDirection;
                        MSWay_fn_lIncrementCurrentIndexInPath(p_stMSWay, CAM_g_lRailDirection);
                        Cam_fn_vComputeMovingOnRail(&stUpdate, &stOut, &stNext, &stPrev, xWanted);
                    } else {
                        CAM_fn_vCopyWordsV5(&stOut, &stNext);
                    }
                } else {
                    Cam_fn_vComputeMovingOnRail(&stUpdate, &stOut, &stCur, &stNext, xWanted);
                }
            } else if (xDFront > xDBack2) {
                if (xDBack > xDBack2) {
                    if (CAM_fn_bEqualVectorWithEpsilon(&stNext, p_stCameraPos, WP_fnx_WayPoint_GetRadius(hBack))) {
                        Cam_fn_vComputeMovingOnRail(&stUpdate, &stOut, &stNext, &stPrev, xWanted);
                        CAM_g_lRailDirection = -CAM_g_lRailDirection;
                        MSWay_fn_lIncrementCurrentIndexInPath(p_stMSWay, CAM_g_lRailDirection);
                    } else {
                        CAM_fn_vCopyWordsV5(&stOut, &stNext);
                    }
                } else {
                    Cam_fn_vComputeMovingOnRail(&stUpdate, &stOut, &stCur, &stNext, xWanted);
                }
            } else {
                CAM_fn_vCopyWordsV5(&stOut, &stCur);
            }
        }
    }
    CAM_fn_vCopyWordsV5(&p_stCineinfo->stForcePosition, &stOut);
    CAM_fn_vSetResetInternalFlag(p_stCineinfo, &p_stCineinfo->hCurrent->uwIAFlags,
                                 &p_stCineinfo->hVisibility->uwIAFlags, &p_stCineinfo->hWork->uwIAFlags, 1, 1,
                                 CAM_C_uwIAFlag_ForcePosition);
    return p_stNode;
}

#define CAM_C_xDegToRad 0.01745329238474369f

/* 0x7ebf0 : place la caméra hSO à sa position imposée, regardant sa cible imposée (axe vertical imposé, à
 * défaut Z), tournée de xAngleShiftAlpha (en degrés) des paramètres courants autour de -Y ; met à jour la
 * matrice globale, la mécanique (bit 0x80 des drapeaux de fin) et le secteur
 * EN: places camera hSO at its forced position, looking at its forced target (forced vertical axis, else Z),
 * rotated by xAngleShiftAlpha (in degrees) of the current parameters around -Y; updates the global matrix,
 * the mechanics (bit 0x80 of the end flags) and the sector */
tdstNodeInterpret *CAM_fn_p_stUpdatePosition2(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode)
{
    tdstCineinfo *p_stCineinfo = M_hEngineObject(hSO)->h_Cineinfo;
    MAT_tdstTransformation *p_stLocal = (MAT_tdstTransformation *)hSO->hLocalMatrix;
    MAT_tdstTransformation *p_stGlobal = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
    MTH3D_tdstVector stUp, stSight, stSide, stNegSight, stAxis;
    MTH_tdxReal xInv, xBx, xBy, xBz, xCx, xCy, xCz;
    tdstDynam *p_stDynam;
    ubiU32 ulEndFlags;

    CAM_fn_vSetLightComputation(p_stCineinfo, 1);
    CAM_fn_vSetCineinfoWorkFromCurrent(p_stCineinfo);
    if (p_stLocal->eType == MAT_C_ucIdentityMatrix)
        p_stLocal->eType = MAT_C_ucTranslation;
    CAM_fn_vCopyWordsV5((MTH3D_tdstVector *)&p_stLocal->stTransformMatrix.stCol_3, &p_stCineinfo->stForcePosition);
    p_stLocal->stTransformMatrix.stCol_3.xW = CAM_C_xOne;
    if (p_stGlobal->eType == MAT_C_ucIdentityMatrix)
        p_stGlobal->eType = MAT_C_ucTranslation;
    CAM_fn_vCopyWordsV5((MTH3D_tdstVector *)&p_stGlobal->stTransformMatrix.stCol_3, &p_stCineinfo->stForcePosition);
    p_stGlobal->stTransformMatrix.stCol_3.xW = CAM_C_xOne;
    CAM_fn_vCopyWordsV5(&stUp, &p_stCineinfo->stForceRefAxisZ);
    if (CAM_fn_bIsZeroV5(stUp.xX) && CAM_fn_bIsZeroV5(stUp.xY) && CAM_fn_bIsZeroV5(stUp.xZ)) {
        stUp.xZ = CAM_C_xOne;
        stUp.xY = CAM_C_xZero;
        stUp.xX = CAM_C_xZero;
    }
    stSight.xX = p_stCineinfo->stForceTarget.xX - p_stCineinfo->stForcePosition.xX;
    stSight.xY = p_stCineinfo->stForceTarget.xY - p_stCineinfo->stForcePosition.xY;
    stSight.xZ = p_stCineinfo->stForceTarget.xZ - p_stCineinfo->stForcePosition.xZ;
    if (CAM_fn_bIsZeroV5(stSight.xX) && CAM_fn_bIsZeroV5(stSight.xY) && CAM_fn_bIsZeroV5(stSight.xZ)) {
        stSight.xZ = CAM_C_xZero;
        stSight.xX = CAM_C_xOne;
        stSight.xY = CAM_C_xZero;
    } else {
        xInv = CAM_C_xOne / CAM_fn_xNormV5(&stSight);
        stSight.xX = stSight.xX * xInv;
        stSight.xY = xInv * stSight.xY;
        stSight.xZ = xInv * stSight.xZ;
    }
    xBx = stSight.xX;
    xBy = stSight.xY;
    xBz = stSight.xZ;
    /* côté = haut × visée, normé ; haut = visée × côté | EN: side = up × sight, normalized; up = sight × side */
    stSide.xX = R3_FMS(stUp.xY, xBz, stUp.xZ * xBy);
    stSide.xY = R3_FMS(stUp.xZ, xBx, stUp.xX * xBz);
    stSide.xZ = R3_FMS(stUp.xX, xBy, stUp.xY * xBx);
    xInv = CAM_C_xOne / CAM_fn_xNormV5(&stSide);
    stNegSight.xX = R3_BitsFloat(R3_FloatBits(xBx) ^ 0x80000000u);
    stNegSight.xY = R3_BitsFloat(R3_FloatBits(xBy) ^ 0x80000000u);
    stNegSight.xZ = R3_BitsFloat(R3_FloatBits(xBz) ^ 0x80000000u);
    xCx = stSide.xX * xInv;
    xCy = xInv * stSide.xY;
    xCz = xInv * stSide.xZ;
    stSide.xX = xCx;
    stSide.xY = xCy;
    stSide.xZ = xCz;
    stUp.xZ = R3_FMS(xBx, xCy, xBy * xCx);
    stUp.xX = R3_FMS(xBy, xCz, xBz * xCy);
    stUp.xY = R3_FMS(xBz, xCx, xBx * xCz);
    MAT_fn_vSetRotationVectors(p_stLocal, &stSide, &stNegSight, &stUp);
    stAxis.xX = CAM_C_xZero;
    stAxis.xY = -1.0f;
    stAxis.xZ = CAM_C_xZero;
    MAT_fn_vRotateAroundAxisNoTranslation(p_stLocal, &stAxis, CAM_C_xDegToRad * p_stCineinfo->hCurrent->xAngleShiftAlpha);
    R3_MemMove(p_stGlobal, p_stLocal, sizeof(MAT_tdstTransformation));
    p_stDynam = M_hEngineObject(hSO)->h_Dynam;
    if (p_stDynam != NULL && fn_p_stDynamGetDynamics(p_stDynam) != NULL) {
        ulEndFlags = fn_p_stDynamGetDynamics(p_stDynam)->ulEndFlags | DNM_C_ulEndFlagMechanicsLocked;
        fn_p_stDynamGetDynamics(p_stDynam)->ulEndFlags = ulEndFlags;
        fn_p_stDynamGetDynamics(p_stDynam)->ulEndFlags = ulEndFlags;
    }
    fn_vSectInfoInitForSingleCharacter(hSO, (MTH3D_tdstVector *)&p_stGlobal->stTransformMatrix.stCol_3);
    return p_stNode;
}

/* ======================================================================================================
 * Vague 6 : test de visibilité, vitesse, mise à jour générale
 * ======================================================================================================
 * EN: ======================================================================================================
 * Wave 6: visibility test, speed, general update
 * ====================================================================================================== */

#define CAM_C_xEqualSpeedEpsilon 9.999999747378752e-05f /* tolérance « vecteur nul » (supposé)
                                                         * EN: "null vector" tolerance (assumed) */
#define CAM_C_xStaticWorldDotLimit 0.8999999761581421f  /* au-delà, déplacement aligné sur la visée (supposé)
                                                         * EN: beyond it, movement aligned with the sight (assumed) */
#define CAM_C_xStaticWorldDelayUnit 10000.0f

/* 0x8d120 : la caméra voit-elle encore le point de référence ? Passé un délai, lance un faisceau de segments
 * (avec le décor statique, sauf si la cible bouge longtemps dans l'axe de la visée) ; masquée trop longtemps,
 * force l'échec de visibilité, ou cherche une nouvelle position idéale si la position voulue est incorrecte
 * EN: does the camera still see the reference point? After a delay, casts a bundle of segments (with the static
 * scenery, unless the target moves for a long time along the sight axis); hidden for too long, forces the
 * visibility failure, or looks for a new ideal position if the wanted position is incorrect */
void CAM_fn_vTestBadVisibility(CAM_tdstUpdateCamera *p_stUpdate)
{
    tdstCineinfo *p_stCineinfo = p_stUpdate->p_stCineinfo;
    MTH3D_tdstVector stSpeed, stSight, stZero, stIdealPos;
    MTH_tdxReal xInv, xDot;
    ubiU16 uwIAFlags;
    ubiS8 cTests;

    if (p_stCineinfo->eState != CAM_C_lStateNormal && p_stCineinfo->eState != CAM_C_lStateNewIdealPos)
        return;
    if (p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_NoVisibility)
        return;
    if (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02)
        return;

    /* pas plus d'un test tous les swConst19 milliers de trames
     * EN: no more than one test every swConst19 thousands of frames */
    p_stCineinfo->xCounter2 = p_stCineinfo->xCounter2 + (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime;
    if (p_stUpdate->p_stCineinfo->xCounter2
        < 1000.0f * (MTH_tdxReal)CAM_g_stCameraConstants.swConst19 * GAM_g_stEngineStructure.xFrameLength)
        return;
    p_stUpdate->p_stCineinfo->xCounter2 = CAM_C_xZero;

    /* caméra non masquée : décor statique ignoré si l'acteur visé est immobile depuis longtemps (xCounter4), ou
     * s'il se déplace dans l'axe caméra → point de référence
     * EN: camera not hidden: static scenery ignored if the aimed actor has been still for a long time (xCounter4),
     * or if it moves along the camera → reference point axis */
    p_stCineinfo = p_stUpdate->p_stCineinfo;
    if (CAM_fn_bIsZeroV5(p_stCineinfo->xCounter3)) {
        if (p_stCineinfo->xCounter4 > CAM_C_xStaticWorldDelayUnit * GAM_g_stEngineStructure.xFrameLength) {
            CAM_g_bTestStaticWorld = 0;
        } else {
            stZero.xX = CAM_C_xZero;
            stZero.xY = CAM_C_xZero;
            stZero.xZ = CAM_C_xZero;
            CAM_fn_vCopyWordsV5(&stSpeed, &p_stUpdate->p_stReport->m_stAbsolutePrevSpeed.m_stLinear);
            stSight.xX = p_stUpdate->stReferenceRealPoint.xX - p_stUpdate->stCameraPos.xX;
            stSight.xY = p_stUpdate->stReferenceRealPoint.xY - p_stUpdate->stCameraPos.xY;
            stSight.xZ = p_stUpdate->stReferenceRealPoint.xZ - p_stUpdate->stCameraPos.xZ;
            if (!CAM_fn_bEqualVectorWithEpsilon(&stSpeed, &stZero, CAM_C_xEqualSpeedEpsilon)
                && !CAM_fn_bEqualVectorWithEpsilon(&stSight, &stZero, CAM_C_xEqualSpeedEpsilon)) {
                xInv = CAM_C_xOne / CAM_fn_xNormV5(&stSpeed);
                stSpeed.xX = stSpeed.xX * xInv;
                stSpeed.xY = xInv * stSpeed.xY;
                stSpeed.xZ = xInv * stSpeed.xZ;
                xInv = CAM_C_xOne / CAM_fn_xNormV5(&stSight);
                stSight.xY = xInv * stSight.xY;
                stSight.xX = stSight.xX * xInv;
                stSight.xZ = xInv * stSight.xZ;
                xDot = R3_FMA(stSight.xZ, stSpeed.xZ, R3_FMA(stSight.xX, stSpeed.xX, stSight.xY * stSpeed.xY));
                if (R3_BitsFloat(R3_FloatBits(xDot) & 0x7FFFFFFFu) > CAM_C_xStaticWorldDotLimit)
                    CAM_g_bTestStaticWorld = 0;
            }
        }
    }
    if (CAM_g_bTestStaticWorld)
        CAM_fn_vResetArrayOfTransparentSuperObject(p_stUpdate->p_stCineinfo);
    if ((ubiS8)CAM_fn_cSendMultiSegment(p_stUpdate, &p_stUpdate->stReferenceRealPoint, &p_stUpdate->stCameraPos,
                                        CAM_g_stCameraConstants.xSegmentParam1,
                                        CAM_g_stCameraConstants.xSegmentParam2,
                                        CAM_g_stCameraConstants.swNbSegments, p_stUpdate->p_stCineinfo)
        == 0) {
        p_stUpdate->p_stCineinfo->xCounter3 = CAM_C_xZero;  /* rien ne masque le point de référence
                                                             * EN: nothing hides the reference point */
        return;
    }

    /* masquée : au-delà de swConst22 milliers de trames, échec de visibilité
     * EN: hidden: beyond swConst22 thousands of frames, visibility failure */
    p_stCineinfo = p_stUpdate->p_stCineinfo;
    p_stCineinfo->xCounter3 = p_stCineinfo->xCounter3 + (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime;
    p_stCineinfo = p_stUpdate->p_stCineinfo;
    if (p_stCineinfo->xCounter3
        > 1000.0f * (MTH_tdxReal)CAM_g_stCameraConstants.swConst22 * GAM_g_stEngineStructure.xFrameLength) {
        p_stCineinfo->xCounter3 = CAM_C_xZero;
        CAM_fn_vForceFailureVisibility(p_stUpdate);
        return;
    }
    uwIAFlags = p_stUpdate->hWork->uwIAFlags;
    if ((uwIAFlags & CAM_C_uwIAFlag_NoVisibility) || (uwIAFlags & CAM_C_uwIAFlag_ForcePosition)
        || (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02))
        return;
    if ((ubiS8)CAM_fn_cIsWantedPosIncorrect(p_stUpdate, &p_stUpdate->stMovePos, CAM_C_cIdealPosTestAll) == 0)
        return;
    p_stUpdate->p_stCineinfo->xCounter1 = CAM_C_xZero;
    p_stUpdate->p_stCineinfo->xCounter3 = CAM_C_xZero;
    cTests = CAM_C_cIdealPosTestAll;
    if ((ubiS8)CAM_fn_cFindNewGoodIdealPos(p_stUpdate, &stIdealPos, cTests) != 0) {
        CAM_fn_vMakeAsNewIdealPosition(p_stUpdate, &stIdealPos);
        p_stUpdate->p_stCineinfo->ucPerIAFlags |= CAM_C_ucPerIAFlag_VisFailure;
    } else {
        CAM_fn_vForceFailureVisibility(p_stUpdate);
    }
}

/* min(x, xMax) comme l'instruction fsel de l'original : x si xMax - x >= 0, sinon xMax (NaN : xMax)
 * EN: min(x, xMax) like the original's fsel instruction: x if xMax - x >= 0, otherwise xMax (NaN: xMax) */
static inline MTH_tdxReal CAM_fn_xSelMin(MTH_tdxReal x, MTH_tdxReal xMax)
{
    return (xMax - x >= CAM_C_xZero) ? x : xMax;
}

/* p_stDst := p_stA - p_stB */
static inline void CAM_fn_vSubV6(MTH3D_tdstVector *p_stDst, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    p_stDst->xX = p_stA->xX - p_stB->xX;
    p_stDst->xY = p_stA->xY - p_stB->xY;
    p_stDst->xZ = p_stA->xZ - p_stB->xZ;
}

/* Le vecteur est-il nul (test des bits) ? | EN: Is the vector null (bit test)? */
static inline ACP_tdxBool CAM_fn_bIsNullV6(MTH3D_tdstVector *p_stV)
{
    return CAM_fn_bIsZeroV5(p_stV->xX) && CAM_fn_bIsZeroV5(p_stV->xY) && CAM_fn_bIsZeroV5(p_stV->xZ);
}

/* Normalise le vecteur s'il n'est pas nul (MTH3D_M_vNormalizeVector)
 * EN: Normalizes the vector if it is not null (MTH3D_M_vNormalizeVector) */
static void CAM_fn_vNormalizeIfNotNullV6(MTH3D_tdstVector *p_stV)
{
    MTH_tdxReal xInv;

    if (CAM_fn_bIsNullV6(p_stV))
        return;
    xInv = CAM_C_xOne / CAM_fn_xNormV5(p_stV);
    p_stV->xX = p_stV->xX * xInv;
    p_stV->xY = xInv * p_stV->xY;
    p_stV->xZ = xInv * p_stV->xZ;
}

#define CAM_C_xTargetBackDot (-0.8999999761581421f) /* cible qui repart en sens inverse (supposé)
                                                     * EN: target heading back in the opposite direction (assumed) */
#define CAM_C_xTargetBackAccel 40.0f
#define CAM_C_ucPerIAFlag_1000 0x1000          /* bit hors d'un octet : jamais posé (voir CAM_fn_vComputeSpeed)
                                                * EN: bit outside a byte: never set (see CAM_fn_vComputeSpeed) */

/* 0x7b470 : vitesses de la caméra (linéaire, angulaire, de cible) transmises à la mécanique : celles des
 * paramètres de travail, ou calculées d'après les distances à parcourir et les mouvements de l'acteur visé
 * (constantes 30 à 38 : facteurs et bornes)
 * EN: speeds of the camera (linear, angular, target) passed to the mechanics: those of the working parameters,
 * or computed from the distances to cover and the movements of the aimed actor (constants 30 to 38: factors
 * and bounds) */
void CAM_fn_vComputeSpeed(CAM_tdstUpdateCamera *p_stUpdate)
{
    tdstInternalStructurCineinfo *p_stWork = p_stUpdate->hWork;
    ubiU16 uwIAFlags = p_stWork->uwIAFlags;
    MTH3D_tdstVector stA, stB, stTargetMove;
    DNM_tdstReport *p_stReport;
    tdstDynam *p_stCamDynam;
    MTH_tdxReal xSpeed, xTurn, xFloor, xGap;
    ubiU8 ucPerIAFlags;

    if (uwIAFlags & CAM_C_uwIAFlag_NoDynSpeed) {
        p_stUpdate->xLinearSpeed = p_stWork->xLinearSpeed;
        p_stUpdate->xAngularSpeed = p_stUpdate->hWork->xAngularSpeed;
        p_stUpdate->xTargetSpeed = p_stUpdate->hWork->xTargetSpeed;
        return;
    }

    /* vitesses linéaire et angulaire | EN: linear and angular speeds */
    if ((uwIAFlags & CAM_C_uwIAFlag_ForcePosition) || p_stWork->hSuperObjectTargeted == NULL) {
        p_stUpdate->xLinearSpeed = p_stWork->xLinearSpeed;
        p_stUpdate->xAngularSpeed = p_stUpdate->hWork->xAngularSpeed;
    } else {
        /* linéaire : distance à parcourir × facteur, bornée, au moins la vitesse de l'acteur × facteur
         * EN: linear: distance to cover × factor, bounded, at least the actor's speed × factor */
        xSpeed = CAM_C_xZero;
        if (!(p_stWork->uwDNMFlags & CAM_C_uwDNMFlag_01)) {
            CAM_fn_vSubV6(&stA, &p_stUpdate->stMovePos, &p_stUpdate->stCameraPos);
            xSpeed = CAM_fn_xNormV5(&stA) * CAM_g_stCameraConstants.a9_xConst30[0];
            xSpeed = CAM_fn_xSelMin(xSpeed, CAM_g_stCameraConstants.a9_xConst30[1]);
            CAM_fn_bPersoIsMoving(p_stUpdate, &stA);
            xFloor = CAM_fn_xNormV5(&stA) * CAM_g_stCameraConstants.a9_xConst30[2];
            if (xSpeed < xFloor)
                xSpeed = xFloor;
        }
        p_stUpdate->xLinearSpeed = xSpeed;

        /* angulaire : angle entre caméra → référence et position voulue → référence, × facteur, borné ;
         * pas moins que la vitesse de rotation de l'acteur ; corrigée par l'écart à la distance minimale.
         * sic : avec le drapeau DNM 0x04, la vitesse linéaire calculée ci-dessus sert de vitesse angulaire
         * (la remise à zéro n'est faite que dans l'autre branche ; une vitesse nulle était sans doute voulue)
         * EN: angular: angle between camera → reference and wanted position → reference, × factor, bounded; no less
         * than the actor's rotation speed; corrected by the difference from the minimum distance.
         * sic: with DNM flag 0x04, the linear speed computed above is used as the angular speed (the reset to zero
         * is only done in the other branch; a zero speed was probably intended) */
        if (!(p_stUpdate->hWork->uwDNMFlags & CAM_C_uwDNMFlag_04)) {
            CAM_fn_vSubV6(&stA, &p_stUpdate->stReferencePoint, &p_stUpdate->stCameraPos);
            xSpeed = CAM_C_xZero;
            if (!CAM_fn_bIsNullV6(&stA)) {
                CAM_fn_vNormalizeIfNotNullV6(&stA);
                CAM_fn_vSubV6(&stB, &p_stUpdate->stReferencePoint, &p_stUpdate->stMovePos);
                CAM_fn_vNormalizeIfNotNullV6(&stB);
                xSpeed = CAM_fn_xComputeRotation(&stA, &stB, NULL);
            }
            xSpeed = xSpeed * CAM_g_stCameraConstants.a9_xConst30[3];
            xSpeed = CAM_fn_xSelMin(xSpeed, CAM_g_stCameraConstants.a9_xConst30[4]);
            CAM_fn_bPersoIsTurning(p_stUpdate->hWork->hSuperObjectTargeted, &xTurn);
            if (!(xSpeed - xTurn * CAM_g_stCameraConstants.a9_xConst30[5] >= CAM_C_xZero))
                xSpeed = xTurn;
            CAM_fn_vSubV6(&stA, &p_stUpdate->stReferencePoint, &p_stUpdate->stCameraPos);
            xGap = p_stUpdate->hWork->xDistMin - CAM_fn_xNormV5(&stA);
            if (xGap > CAM_C_xOne) {
                xSpeed = xSpeed / xGap;
            } else if (xGap < -CAM_C_xOne) {
                /* (multiplié par |écart| quand la caméra est trop loin ; division attendue ? non tranché)
                 * EN: (multiplied by |difference| when the camera is too far; division expected? undecided) */
                xSpeed = xSpeed * R3_BitsFloat(R3_FloatBits(xGap) & 0x7FFFFFFFu);
            }
        }
        p_stUpdate->xAngularSpeed = xSpeed;
    }

    /* vitesse de cible. sic : le test porte sur le bit 0x1000 d'un octet (ucPerIAFlags), toujours nul
     * EN: target speed. sic: the test is on bit 0x1000 of a byte (ucPerIAFlags), always zero */
    ucPerIAFlags = *(volatile ubiU8 *)&p_stUpdate->p_stCineinfo->ucPerIAFlags; /* lu comme dans l'original
                                                                                * EN: read as in the original */
    p_stWork = p_stUpdate->hWork;
    if ((ucPerIAFlags & CAM_C_ucPerIAFlag_1000) || p_stWork->hSuperObjectTargeted == NULL) {
        p_stUpdate->xTargetSpeed = p_stUpdate->hWork->xTargetSpeed;
        return;
    }
    xSpeed = CAM_C_xZero;
    stTargetMove.xX = CAM_C_xZero;
    stTargetMove.xY = CAM_C_xZero;
    stTargetMove.xZ = CAM_C_xZero;
    if (!(p_stWork->uwDNMFlags & CAM_C_uwDNMFlag_10)) {
        /* chemin de la cible actuelle de la mécanique à la cible voulue
         * EN: path from the mechanics' current target to the wanted target */
        p_stCamDynam = M_hEngineObject(p_stUpdate->hCamera)->h_Dynam;
        R3_CopyWord(&stA.xX, &fn_p_stDynamGetParsingDatas(p_stCamDynam)->stVector.xX);
        p_stCamDynam = M_hEngineObject(p_stUpdate->hCamera)->h_Dynam;
        R3_CopyWord(&stA.xY, &fn_p_stDynamGetParsingDatas(p_stCamDynam)->stVector.xY);
        p_stCamDynam = M_hEngineObject(p_stUpdate->hCamera)->h_Dynam;
        R3_CopyWord(&stA.xZ, &fn_p_stDynamGetParsingDatas(p_stCamDynam)->stVector.xZ);
        CAM_fn_vSubV6(&stA, &p_stUpdate->stTarget, &stA);
        xSpeed = CAM_fn_xNormV5(&stA);
        CAM_fn_vCopyWordsV5(&stTargetMove, &stA);
    }
    xSpeed = xSpeed * CAM_g_stCameraConstants.a9_xConst30[6];
    xSpeed = CAM_fn_xSelMin(xSpeed, CAM_g_stCameraConstants.a9_xConst30[7]);
    CAM_fn_bPersoIsMoving(p_stUpdate, &stA);
    if (xSpeed < CAM_g_stCameraConstants.a9_xConst30[8] * CAM_fn_xNormV5(&stA))
        xSpeed = CAM_g_stCameraConstants.a9_xConst30[8] * CAM_fn_xNormV5(&stA);
    p_stUpdate->xTargetSpeed = xSpeed;

    /* cible qui repart en sens inverse du dernier déplacement : accélérations de cible relevées
     * EN: target heading back opposite to the last movement: target accelerations raised */
    if (CAM_fn_bIsNullV6(&stTargetMove))
        return;
    p_stReport = p_stUpdate->p_stReport;
    if (CAM_fn_bIsNullV6(&p_stReport->m_stAbsolutePrevPosition.m_stLinear))
        return;
    p_stReport = p_stUpdate->p_stReport;
    if (R3_FMA(stTargetMove.xZ, p_stReport->m_stAbsolutePrevPosition.m_stLinear.xZ,
               R3_FMA(stTargetMove.xX, p_stReport->m_stAbsolutePrevPosition.m_stLinear.xX,
                      stTargetMove.xY * p_stReport->m_stAbsolutePrevPosition.m_stLinear.xY))
        < CAM_C_xTargetBackDot) {
        p_stUpdate->hWork->xTargetDecreaseSpeed = CAM_C_xTargetBackAccel;
        p_stUpdate->hWork->xTargetIncreaseSpeed = CAM_C_xTargetBackAccel;
    }
}

extern ubiU8 COL_g_bNoCollisionForCameras;

#define CAM_C_lState3 3                        /* (rôle inconnu : rien à faire) | EN: (unknown role: nothing to do) */
#define CAM_C_lStateNoCollision 4              /* caméras sans collision (COL_g_bNoCollisionForCameras ; supposé)
                                                * EN: cameras without collision (COL_g_bNoCollisionForCameras;
                                                * assumed) */
#define CAM_C_lStateTwoTargets 5               /* deux acteurs visés (supposé) ; ramené à l'état normal
                                                * EN: two aimed actors (assumed); brought back to the normal state */
#define CAM_C_xNoCollisionDist 2.0f            /* distances min et max imposées sans collision
                                                * EN: min and max distances forced without collision */
#define CAM_C_uwNoCollisionDNMFlags 85         /* 0x01 | 0x04 | 0x10 | 0x40 */
#define CAM_C_uwNoCollisionIAFlags 10          /* NoAverageMoveTgtPerso | NoVisibility */
#define CAM_C_swConstFlag_0010 0x0010          /* état « nouvelle position idéale » abandonné une fois atteinte
                                                * EN: "new ideal position" state abandoned once reached */
#define CAM_C_ucVolIAFlag_Work_Mask 0x01

/* 0x7a520 : mise à jour générale d'une caméra : compteurs d'immobilité de l'acteur visé, mode sans collision,
 * point de référence, cible, position voulue réelle (calculée sur une copie avec les paramètres voulus),
 * position calculée, tests de visibilité et de distance, traitement selon l'état, vitesses
 * EN: general update of a camera: stillness counters of the aimed actor, mode without collision, reference
 * point, target, real wanted position (computed on a copy with the wanted parameters), computed position,
 * visibility and distance tests, processing according to the state, speeds */
void CAM_fn_vUpdateGeneralCamera(CAM_tdstUpdateCamera *p_stUpdate)
{
    CAM_tdstUpdateCamera stWanted;
    MTH3D_tdstVector stSpeed;
    tdstCineinfo *p_stCineinfo;
    tdstInternalStructurCineinfo *p_stWork;
    MTH_tdxReal xCounter;
    ubiU16 uwIAFlags;

    for (;;) {
        CAM_g_bTestStaticWorld = 1;
        CAM_fn_hGetFather(p_stUpdate->hWork->hSuperObjectTargeted);

        /* acteur visé presque immobile : compteur xCounter4 (borné par swVisFailureDelay milliers de trames)
         * EN: aimed actor almost still: counter xCounter4 (bounded by swVisFailureDelay thousands of frames) */
        CAM_fn_vCopyWordsV5(&stSpeed, &p_stUpdate->p_stReport->m_stAbsolutePrevSpeed.m_stLinear);
        if (CAM_fn_xNormV5(&stSpeed) < CAM_g_stCameraConstants.xConst9) {
            p_stUpdate->p_stCineinfo->ucVolIAFlags |= CAM_C_ucVolIAFlag_04;
            p_stCineinfo = p_stUpdate->p_stCineinfo;
            xCounter = p_stCineinfo->xCounter4;
            if (xCounter < 1000.0f * (MTH_tdxReal)CAM_g_stCameraConstants.swVisFailureDelay
                               * GAM_g_stEngineStructure.xFrameLength)
                p_stCineinfo->xCounter4 = xCounter + (MTH_tdxReal)GAM_g_stEngineStructure.ulUsefulDeltaTime;
        } else {
            p_stUpdate->p_stCineinfo->xCounter4 = CAM_C_xZero;
        }

        /* caméras sans collision : paramètres courants, distance fixe, pas d'angles
         * EN: cameras without collision: current parameters, fixed distance, no angles */
        if (COL_g_bNoCollisionForCameras != 0) {
            CAM_fn_vInitCompleteCineinfo(p_stUpdate->p_stCineinfo);
            R3_MemMove(p_stUpdate->p_stCineinfo->hWork, p_stUpdate->p_stCineinfo->hCurrent,
                       sizeof(tdstInternalStructurCineinfo));
            p_stUpdate->hWork->xDistMin = CAM_C_xNoCollisionDist;
            p_stUpdate->hWork->xDistMax = CAM_C_xNoCollisionDist;
            p_stUpdate->hWork->xAngleAlpha = CAM_C_xZero;
            p_stUpdate->hWork->xAngleShiftAlpha = CAM_C_xZero;
            p_stUpdate->hWork->xAngleTheta = CAM_C_xZero;
            p_stUpdate->hWork->xAngleShiftTheta = CAM_C_xZero;
            p_stUpdate->hWork->uwDNMFlags = CAM_C_uwNoCollisionDNMFlags;
            p_stUpdate->hWork->uwIAFlags = CAM_C_uwNoCollisionIAFlags;
            p_stUpdate->p_stCineinfo->ucPerIAFlags = 0;
            p_stUpdate->p_stCineinfo->ucVolIAFlags = 0;
            p_stUpdate->p_stCineinfo->eState = CAM_C_lStateNoCollision;
        }

        /* deux acteurs visés : pas de visibilité | EN: two aimed actors: no visibility */
        p_stWork = p_stUpdate->hWork;
        if (p_stWork->hSuperObjectTargeted != NULL && p_stWork->hSecondSuperObjectTargeted != NULL) {
            p_stUpdate->p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_VisFailure;
            p_stUpdate->hWork->uwIAFlags |= CAM_C_uwIAFlag_NoVisibility;
            p_stUpdate->p_stCineinfo->eState = CAM_C_lStateTwoTargets;
        }
        CAM_g_bForceAxis = (p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_ForceAxis) != 0;
        CAM_g_bNoDynChangeTheta = (p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_NoDynChangeTheta) != 0;
        CAM_fn_vComputeReferencePoint(p_stUpdate);
        CAM_fn_vComputeTarget(p_stUpdate);

        /* position voulue réelle : sur une copie, avec les paramètres voulus (de visibilité s'ils sont en
         * vigueur, distances de travail) et sans décalage jusqu'à la position atteinte
         * EN: real wanted position: on a copy, with the wanted parameters (visibility ones if they are in force,
         * working distances) and without offset until the position is reached */
        R3_MemMove(&stWanted, p_stUpdate, sizeof(CAM_tdstUpdateCamera));
        if (p_stUpdate->p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility) {
            R3_MemMove(&CAM_g_stWantedInternal, p_stUpdate->hVisibility, sizeof(tdstInternalStructurCineinfo));
            p_stWork = p_stUpdate->hWork;
            CAM_g_stWantedInternal.xDistMin = p_stWork->xDistMin;
            CAM_g_stWantedInternal.xDistMax = p_stWork->xDistMax;
        } else {
            R3_MemMove(&CAM_g_stWantedInternal, p_stUpdate->hWork, sizeof(tdstInternalStructurCineinfo));
        }
        uwIAFlags = CAM_g_stWantedInternal.uwIAFlags;
        stWanted.hWork = &CAM_g_stWantedInternal;
        CAM_g_stWantedInternal.uwIAFlags = uwIAFlags | CAM_C_uwIAFlag_NoShiftUntilPosReached;
        CAM_fn_vComputeMovePos(&stWanted);
        if (!(stWanted.p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02)
            && stWanted.hWork->hSuperObjectTargeted != NULL && !CAM_g_bNoDynChangeTheta
            && (ubiS8)CAM_fn_cDynChangeTheta(&stWanted, &stWanted.stMovePos) != 0)
            CAM_fn_vComputeMovePos(&stWanted);
        CAM_fn_vCopyWordsV5(&p_stUpdate->stRealWantedPos, &stWanted.stMovePos);

        /* position calculée | EN: computed position */
        CAM_fn_vComputeMovePos(p_stUpdate);
        p_stCineinfo = p_stUpdate->p_stCineinfo;
        if (!(p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02)
            && p_stUpdate->hWork->hSuperObjectTargeted != NULL && !CAM_g_bNoDynChangeTheta
            && !(p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_VisFailure)
            && !(p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_ForcePosition)
            && (ubiS8)CAM_fn_cDynChangeTheta(p_stUpdate, &p_stUpdate->stMovePos) != 0)
            CAM_fn_vComputeMovePos(p_stUpdate);

        /* fin du décalage différé : position imposée, ou position atteinte
         * EN: end of the deferred offset: forced position, or position reached */
        p_stCineinfo = p_stUpdate->p_stCineinfo;
        if ((p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_NewIdealPos)
            || (p_stUpdate->hWork->uwIAFlags & CAM_C_uwIAFlag_NoShiftUntilPosReached)) {
            uwIAFlags = p_stUpdate->hWork->uwIAFlags;
            if ((uwIAFlags & CAM_C_uwIAFlag_ForceTarget) || (uwIAFlags & CAM_C_uwIAFlag_ForcePosition)
                || (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02)
                || CAM_fn_bEqualVectorWithEpsilon(&p_stUpdate->stCameraPos, &p_stUpdate->stMovePos,
                                                  CAM_g_stCameraConstants.xEqualPosEpsilon)) {
                p_stUpdate->hCurrent->uwIAFlags &= (ubiU16)~CAM_C_uwIAFlag_NoShiftUntilPosReached;
                p_stUpdate->hWork->uwIAFlags &= (ubiU16)~CAM_C_uwIAFlag_NoShiftUntilPosReached;
                p_stUpdate->p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_NewIdealPos;
                p_stUpdate->p_stCineinfo->cLastCutAngleSens = CAM_C_cCutAngleNone;
            }
        }

        /* nouvelle position idéale atteinte : retour à l'état normal, et tout recommence
         * EN: new ideal position reached: return to the normal state, and everything starts over */
        if (!(CAM_g_stCameraConstants.swFlags & CAM_C_swConstFlag_0010))
            break;
        if (p_stUpdate->p_stCineinfo->eState != CAM_C_lStateNewIdealPos)
            break;
        if (p_stUpdate->bTargetMoving == 0)
            break;
        if (!CAM_fn_bEqualVectorWithEpsilon(&p_stUpdate->stCameraPos, &p_stUpdate->stMovePos,
                                            CAM_g_stCameraConstants.xEqualPosEpsilon))
            break;
        p_stCineinfo = p_stUpdate->p_stCineinfo;
        if (p_stCineinfo->ucPerIAFlags & CAM_C_ucPerIAFlag_Visibility)
            CAM_fn_vSetCineinfoCurrentFromVisibility(p_stCineinfo);
        p_stUpdate->p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_VisFailure;
        p_stUpdate->p_stCineinfo->ucVolIAFlags &= (ubiU8)~CAM_C_ucVolIAFlag_Work_Mask;
        p_stUpdate->p_stCineinfo->eState = CAM_C_lStateNormal;
    }

    if (p_stUpdate->p_stCineinfo->eState >= CAM_C_lStateNormal && p_stUpdate->p_stCineinfo->eState < 2) {
        CAM_fn_vTestBadVisibility(p_stUpdate);
        CAM_fn_vTestBadDistance(p_stUpdate);
        CAM_fn_vTestOppositeCollision(p_stUpdate);
    }
    p_stCineinfo = p_stUpdate->p_stCineinfo;
    switch (p_stCineinfo->eState) {
    case CAM_C_lStateNormal:
        CAM_fn_vConstraintMove(p_stUpdate);
        break;
    case CAM_C_lStateNewIdealPos:
        CAM_fn_vCheckForABetterPos(p_stUpdate);
        CAM_fn_vConstraintMove(p_stUpdate);
        break;
    case CAM_C_lStateVisFailure:
        CAM_fn_vComputeFailureVisibility(p_stUpdate);
        break;
    case CAM_C_lState3:
    case CAM_C_lStateNoCollision:
        break;
    default:
        if (p_stCineinfo->eState >= CAM_C_lStateTwoTargets)
            p_stCineinfo->eState = CAM_C_lStateNormal;
        break;
    }
    CAM_fn_vComputeSpeed(p_stUpdate);

    /* hors contrainte d'échec (ou position / cible imposée) : souvenirs de l'échec effacés
     * EN: outside the failure constraint (or forced position / target): memories of the failure erased */
    uwIAFlags = p_stUpdate->hWork->uwIAFlags;
    p_stCineinfo = p_stUpdate->p_stCineinfo;
    if ((uwIAFlags & CAM_C_uwIAFlag_ForceTarget) || (uwIAFlags & CAM_C_uwIAFlag_ForcePosition)
        || (p_stCineinfo->ucVolIAFlags & CAM_C_ucVolIAFlag_02) || p_stCineinfo->eState == CAM_C_lStateNormal) {
        p_stUpdate->p_stCineinfo->stLastFailedOrigin.xX = CAM_C_xZero;
        p_stUpdate->p_stCineinfo->stLastFailedOrigin.xY = CAM_C_xZero;
        p_stUpdate->p_stCineinfo->stLastFailedOrigin.xZ = CAM_C_xZero;
        p_stUpdate->p_stCineinfo->stLastFailedWanted.xX = CAM_C_xZero;
        p_stUpdate->p_stCineinfo->stLastFailedWanted.xY = CAM_C_xZero;
        p_stUpdate->p_stCineinfo->stLastFailedWanted.xZ = CAM_C_xZero;
        p_stUpdate->p_stCineinfo->xCounter1 = CAM_C_xZero;
        p_stUpdate->p_stCineinfo->xCounter3 = CAM_C_xZero;
        p_stUpdate->p_stCineinfo->ucPerIAFlags &= (ubiU8)~CAM_C_ucPerIAFlag_VisFailure;
    }
    CAM_g_bVisFailureBeforeBetterPos = 0;
}

/* ======================================================================================================
 * Vague 11 : angle entre deux vecteurs, directions candidates d'une nouvelle position idéale
 * ======================================================================================================
 * EN: ======================================================================================================
 * Wave 11: angle between two vectors, candidate directions of a new ideal position
 * ====================================================================================================== */

#define CAM_C_xNearScale 0.5f                  /* longueur des candidates proches : 0,5 × distance voulue
                                                * EN: length of the near candidates: 0.5 × wanted distance */
#define CAM_C_xFarScale 0.33000001311302185f   /* 0x3ea8f5c3 : longueur des candidates lointaines
                                                * EN: length of the far candidates */
#define CAM_C_xThetaUp 0.7853981852531433f     /* π/4 */
#define CAM_C_xThetaDown -0.7853981852531433f  /* -π/4 */
#define CAM_C_swConstFlag_NoScaledCandidates 0x0040 /* pas de candidates proches ni lointaines (supposé)
                                                     * EN: neither near nor far candidates (assumed) */

/* x vaut-il ±0 ? (test sur les bits) | EN: is x ±0? (test on the bits) */
static inline ACP_tdxBool CAM_fn_bIsZeroBits(MTH_tdxReal x)
{
    return (R3_FloatBits(x) & 0x7FFFFFFFu) == 0;
}

/* 0x8bb90 : angle (acos du cosinus borné à [-1, 1]) entre A et B ; 0 si l'un est nul. Si p_stAxis n'est pas
 * nul, il reçoit l'axe de rotation B × A, normalisé s'il n'est pas nul.
 * EN: angle (acos of the cosine clamped to [-1, 1]) between A and B; 0 if either is null. If p_stAxis is not
 * null, it receives the rotation axis B × A, normalized if it is not null. */
MTH_tdxReal CAM_fn_xComputeRotation(MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB, MTH3D_tdstVector *p_stAxis)
{
    MTH_tdxReal xCos, xX, xY, xZ, xInvNorm;

    if (CAM_fn_bIsZeroBits(p_stB->xX) && CAM_fn_bIsZeroBits(p_stB->xY) && CAM_fn_bIsZeroBits(p_stB->xZ))
        return CAM_C_xZero;
    if (CAM_fn_bIsZeroBits(p_stA->xX) && CAM_fn_bIsZeroBits(p_stA->xY) && CAM_fn_bIsZeroBits(p_stA->xZ))
        return CAM_C_xZero;
    xCos = R3_FMA(p_stB->xZ, p_stA->xZ, R3_FMA(p_stB->xX, p_stA->xX, p_stB->xY * p_stA->xY))
         / (MTH_tdxReal)sqrt((p_stB->xZ * p_stB->xZ + (p_stB->xX * p_stB->xX + p_stB->xY * p_stB->xY))
                             * (p_stA->xZ * p_stA->xZ + (p_stA->xX * p_stA->xX + p_stA->xY * p_stA->xY)));
    if (p_stAxis != NULL) {
        /* B × A (calculé avant d'écrire : l'axe peut être A ou B)
         * EN: B × A (computed before writing: the axis may be A or B) */
        xX = R3_FMS(p_stB->xY, p_stA->xZ, p_stB->xZ * p_stA->xY);
        xY = R3_FMS(p_stB->xZ, p_stA->xX, p_stB->xX * p_stA->xZ);
        xZ = R3_FMS(p_stB->xX, p_stA->xY, p_stB->xY * p_stA->xX);
        p_stAxis->xX = xX;
        p_stAxis->xY = xY;
        p_stAxis->xZ = xZ;
        if (!(CAM_fn_bIsZeroBits(p_stAxis->xX) && CAM_fn_bIsZeroBits(p_stAxis->xY)
              && CAM_fn_bIsZeroBits(p_stAxis->xZ))) {
            xInvNorm = CAM_C_xOne / (MTH_tdxReal)sqrt(p_stAxis->xX * p_stAxis->xX + p_stAxis->xY * p_stAxis->xY
                                                      + p_stAxis->xZ * p_stAxis->xZ);
            p_stAxis->xX = xInvNorm * p_stAxis->xX;
            p_stAxis->xY = xInvNorm * p_stAxis->xY;
            p_stAxis->xZ = xInvNorm * p_stAxis->xZ;
        }
    }
    if (xCos < CAM_C_xMinusOne)
        xCos = CAM_C_xMinusOne;
    else if (xCos > CAM_C_xOne)
        xCos = CAM_C_xOne;
    return (MTH_tdxReal)acos(xCos);
}

/* Conversion flottant -> entier non signé de la bibliothèque CodeWarrior (__cvt_fp2unsigned, sub_28FD20) :
 * négatif -> 0, >= 2^32 ou NaN -> 0xFFFFFFFF, sinon troncature (même code que AGO_fn_ulFloatToU32, src/ago)
 * EN: Float -> unsigned integer conversion of the CodeWarrior library (__cvt_fp2unsigned, sub_28FD20):
 * negative -> 0, >= 2^32 or NaN -> 0xFFFFFFFF, otherwise truncation (same code as AGO_fn_ulFloatToU32, src/ago) */
static ubiU32 CAM_fn_ulFloatToU32(double dValue)
{
    if (dValue < 0.0)
        return 0;
    if (!(dValue < 4294967296.0))
        return 0xFFFFFFFFu;
    if (dValue < 2147483648.0)
        return (ubiU32)R3_FloatToS32(dValue);
    return (ubiU32)R3_FloatToS32(dValue - 2147483648.0) + 0x80000000u;
}

/* Candidate : direction de la position calculée (stMovePos) depuis le point de référence, et son poids
 * EN: Candidate: direction of the computed position (stMovePos) from the reference point, and its weight */
static void CAM_fn_vAddCandidate(CAM_tdstUpdateCamera *p_stUpdate, CAM_tdstUpdateCamera *p_stLocal,
                                 CAM_tdstPositionCandidate *p_stCandidate)
{
    p_stCandidate->stDir.xX = p_stLocal->stMovePos.xX - p_stLocal->stReferencePoint.xX;
    p_stCandidate->stDir.xY = p_stLocal->stMovePos.xY - p_stLocal->stReferencePoint.xY;
    p_stCandidate->stDir.xZ = p_stLocal->stMovePos.xZ - p_stLocal->stReferencePoint.xZ;
    p_stCandidate->xPound = CAM_fnx_ComputePosPound(p_stUpdate, &p_stCandidate->stDir);
}

/* Même direction, ramenée à la longueur xLength | EN: Same direction, brought to length xLength */
static void CAM_fn_vAddScaledCandidate(CAM_tdstUpdateCamera *p_stUpdate, CAM_tdstUpdateCamera *p_stLocal,
                                       CAM_tdstPositionCandidate *p_stCandidate, MTH_tdxReal xLength)
{
    MTH_tdxReal xX = p_stLocal->stMovePos.xX - p_stLocal->stReferencePoint.xX;
    MTH_tdxReal xY = p_stLocal->stMovePos.xY - p_stLocal->stReferencePoint.xY;
    MTH_tdxReal xZ = p_stLocal->stMovePos.xZ - p_stLocal->stReferencePoint.xZ;
    MTH_tdxReal xInvNorm;

    p_stCandidate->stDir.xX = xX;
    p_stCandidate->stDir.xY = xY;
    p_stCandidate->stDir.xZ = xZ;
    xInvNorm = CAM_C_xOne / (MTH_tdxReal)sqrt(xX * xX + xY * xY + xZ * xZ);
    p_stCandidate->stDir.xX = xLength * (xInvNorm * p_stCandidate->stDir.xX);
    p_stCandidate->stDir.xY = xLength * (xInvNorm * p_stCandidate->stDir.xY);
    p_stCandidate->stDir.xZ = xLength * (xInvNorm * p_stCandidate->stDir.xZ);
    p_stCandidate->xPound = CAM_fnx_ComputePosPound(p_stUpdate, &p_stCandidate->stDir);
}

/* Position calculée pour l'angle theta (alpha déjà posé dans les paramètres de travail locaux)
 * EN: Computed position for angle theta (alpha already set in the local working parameters) */
static void CAM_fn_vComputeMovePosForTheta(CAM_tdstUpdateCamera *p_stLocal, tdstInternalStructurCineinfo *p_stInternal,
                                           MTH_tdxReal xTheta)
{
    p_stInternal->xAngleTheta = xTheta;
    p_stLocal->hWork->uwIAFlags |= CAM_C_uwIAFlag_NoShiftUntilPosReached;
    CAM_fn_vComputeMovePosWithDynTheta(p_stLocal);
}

/* 0x8dab0 : remplit CAM_g_a_stPositionCandidates : pour chaque pas d'alpha (pas : constante 6 avec
 * CAM_C_cFindPos_04, sinon constante 5, sur un tour), la direction de la position calculée avec le theta voulu
 * (plus, sans le drapeau 0x40 des constantes et avec CAM_C_cFindPos_04, la même direction à 0,5 × la distance voulue,
 * et à 0,33 × avec CAM_C_cFindPos_08), puis avec theta = 0, π/4 et -π/4. Calcul sur une copie des paramètres
 * voulus (CAM_g_stWantedInternal), état de la caméra remis à l'état normal le temps du calcul.
 *
 * EN: fills CAM_g_a_stPositionCandidates: for each alpha step (step: constant 6 with CAM_C_cFindPos_04,
 * otherwise constant 5, over one turn), the direction of the computed position with the wanted theta (plus,
 * without flag 0x40 of the constants and with CAM_C_cFindPos_04, the same direction at 0.5 × the wanted
 * distance, and at 0.33 × with CAM_C_cFindPos_08), then with theta = 0, π/4 and -π/4. Computed on a copy of
 * the wanted parameters (CAM_g_stWantedInternal), camera state put back to the normal state during the
 * computation. */
void CAM_fn_vFillVectorArray(CAM_tdstUpdateCamera *p_stUpdate, ubiS8 cFlags)
{
    CAM_tdstUpdateCamera stLocal;
    tdstInternalStructurCineinfo stInternal;
    MTH3D_tdstVector stNormal;
    MTH_tdxReal xDX, xDY, xDZ, xDist, xStep, xAlpha, xTheta, xNearLength, xFarLength;
    ubiU32 ulNbSteps, ulStep, ulNb = 0;
    ubiS32 eSavedState;

    CAM_fn_vInitCameraStructure(p_stUpdate->hCamera, &stLocal);
    stLocal.hWork = &stInternal;
    R3_MemMove(&stInternal, &CAM_g_stWantedInternal, sizeof(tdstInternalStructurCineinfo));
    CAM_fn_vComputeReferencePoint(&stLocal);
    xDX = p_stUpdate->stRealWantedPos.xX - p_stUpdate->stReferencePoint.xX;
    xDY = p_stUpdate->stRealWantedPos.xY - p_stUpdate->stReferencePoint.xY;
    xDZ = p_stUpdate->stRealWantedPos.xZ - p_stUpdate->stReferencePoint.xZ;
    xDist = (MTH_tdxReal)sqrt(xDX * xDX + xDY * xDY + xDZ * xDZ);
    if (!CAM_fn_bPersoOnFace(p_stUpdate->hWork->hSuperObjectTargeted, &stNormal)) {
        /* pas de face : normale verticale ; inutilisée ensuite (comme dans l'original)
         * EN: no face: vertical normal; unused afterwards (as in the original) */
        stNormal.xX = CAM_C_xZero;
        stNormal.xY = CAM_C_xZero;
        stNormal.xZ = CAM_C_xOne;
    }
    (void)stNormal;
    xStep = (cFlags & CAM_C_cFindPos_04) ? CAM_g_stCameraConstants.xConst6 : CAM_g_stCameraConstants.xConst5;
    ulNbSteps = CAM_fn_ulFloatToU32(CAM_C_x2Pi / xStep);
    eSavedState = stLocal.p_stCineinfo->eState;
    stLocal.p_stCineinfo->eState = CAM_C_lStateNormal;
    xNearLength = CAM_C_xNearScale * xDist;
    xFarLength = CAM_C_xFarScale * xDist;
    xAlpha = stInternal.xAngleAlpha;
    xTheta = stInternal.xAngleTheta;
    for (ulStep = 0; ulStep < ulNbSteps; ulStep++) {
        stInternal.xAngleAlpha = CAM_fn_xSetAngleInInterval02Pi(xAlpha);
        CAM_fn_vComputeMovePosForTheta(&stLocal, &stInternal, xTheta);
        CAM_fn_vAddCandidate(p_stUpdate, &stLocal, &CAM_g_a_stPositionCandidates[ulNb]);
        ulNb++;
        if (!(CAM_g_stCameraConstants.swFlags & CAM_C_swConstFlag_NoScaledCandidates) && (cFlags & CAM_C_cFindPos_04)) {
            CAM_fn_vAddScaledCandidate(p_stUpdate, &stLocal, &CAM_g_a_stPositionCandidates[ulNb], xNearLength);
            ulNb++;
            if (cFlags & CAM_C_cFindPos_08) {
                CAM_fn_vAddScaledCandidate(p_stUpdate, &stLocal, &CAM_g_a_stPositionCandidates[ulNb], xFarLength);
                ulNb++;
            }
        }
        CAM_fn_vComputeMovePosForTheta(&stLocal, &stInternal, CAM_C_xZero);
        CAM_fn_vAddCandidate(p_stUpdate, &stLocal, &CAM_g_a_stPositionCandidates[ulNb]);
        CAM_fn_vComputeMovePosForTheta(&stLocal, &stInternal, CAM_C_xThetaUp);
        CAM_fn_vAddCandidate(p_stUpdate, &stLocal, &CAM_g_a_stPositionCandidates[ulNb + 1]);
        CAM_fn_vComputeMovePosForTheta(&stLocal, &stInternal, CAM_C_xThetaDown);
        CAM_fn_vAddCandidate(p_stUpdate, &stLocal, &CAM_g_a_stPositionCandidates[ulNb + 2]);
        xAlpha = xAlpha + xStep;
        ulNb += 3;
    }
    CAM_g_uwNbPositionCandidates = (ubiU16)ulNb;
    stLocal.p_stCineinfo->eState = eSavedState;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
CAM_tdstPositionCandidate CAM_g_a_stPositionCandidates[CAM_C_lMaxPositionCandidates];   /* données+0x170db0 */
ubiS8 CAM_g_bForceAxis;   /* données+0x170152 */
ubiS8 CAM_g_bNoDynChangeTheta;   /* données+0x170151 */
ubiS8 CAM_g_bTestStaticWorld = 1;   /* données+0xf894 */
ubiU8 CAM_g_bVisFailureBeforeBetterPos;   /* données+0x170150 */
ubiS32 CAM_g_lRailDirection = 1;   /* données+0x4458 */
CAM_tdstCameraConstants CAM_g_stCameraConstants;   /* données+0x20afc0 */
CAM_tdstCameraConstants CAM_g_stSavedCameraConstants;   /* données+0x20af40 */
tdstInternalStructurCineinfo CAM_g_stWantedInternal;   /* données+0x170d30 */
ubiU16 CAM_g_uwNbPositionCandidates;   /* données+0x171db0 */
#endif /* R3_NATIVE */
