/*
 * pla_anim.c — module PLA : mise en place d'une nouvelle animation sur un acteur (canaux, super-objets des
 * modules pris dans le tas, hiérarchie des canaux) et calcul d'une image.
 * Globales : src/pla/globals.tsv.
 *
 * EN: pla_anim.c — PLA module: setting up a new animation on an actor (channels, module superobjects taken
 * from the heap, channel hierarchy) and computing a frame.
 * Globals: src/pla/globals.tsv.
 */
/* pla.h n'est pas inclus : ses prototypes d'autres modules (fn_bIsInFix…) diffèrent de ceux de ai_engine.h,
 * dont il faut ici tdstFrame3d et fn_vUpdateFrame. Déclarations de PLA reprises ci-dessous.
 * EN: pla.h is not included: its prototypes of other modules (fn_bIsInFix…) differ from those of
 * ai_engine.h, from which tdstFrame3d and fn_vUpdateFrame are needed here. PLA declarations repeated below. */
#include "../ai_engine/ai_engine.h"
#include "../cine/cine.h"
#include "../platform/r3_port.h"

#define PLA_C_ulNbSupObjInHeap 1024
extern HIE_tdstSuperObject *PLA_g_a_stSupObjHeap;
extern ubiU32 PLA_g_ulNbSupObjUsed;
extern ubiU16 PLA_g_a_uwSupObjUsed[PLA_C_ulNbSupObjInHeap];
HIE_tdstSuperObject *PLA_fn_hFindNextFreeSupObj(void);
void GAM_fn_vSetEngineInFixMode(void);
void GAM_fn_vSetEngineInLevelMode(void);
void PLA_fn_vRefreshGlobalMatrixOfAnimsHierarchy(HIE_tdstSuperObject *hSO);
HIE_tdstSuperObject *CAM_fn_hGetActiveCamera(ubiS32 lViewport);
ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
void fn_vPlayNewLipsSynchro(tdstAChannel *p_stChannel, tdstFamilyList *hFamily);
/* src/mor/mor.h ne s'inclut pas avec ai_engine.h (prototypes de listes de morphing différents)
 * EN: src/mor/mor.h cannot be included along with ai_engine.h (different morph list prototypes) */
#define MOR_C_ucMorphType2 5            /* morphing par MOR_fn_vMorphTo2 (déplacements de points)
                                         * EN: morphing by MOR_fn_vMorphTo2 (point displacements) */
#define PLA_C_ucMorphTypeGeometric 4    /* morphing d'objets géométriques (supposé)
                                         * EN: morphing of geometric objects (assumed) */
void *MOR_fn_hGetMorphedObject(ubiS16 xTask);
ubiS32 MOR_fn_xStopMorph(HIE_tdstSuperObject *hCharacter, ubiS16 xChannel);
ubiS32 MOR_fn_xMorphing(HIE_tdstSuperObject *hCharacter, ubiS16 xStartObject, ubiS16 *d_xEndObjects,
                        ubiU8 ucNbSteps, MTH_tdxReal *d_xValues, ubiS16 xChannel, ubiU8 ucMorphType);
ubiS32 MOR_fn_xMorphing2(HIE_tdstSuperObject *hCharacter, ubiS16 xStartObject, ubiS16 *d_xEndObjects,
                         ubiU8 ucNbSteps, MTH_tdxReal *d_xValues, ubiS16 xChannel, ubiU8 ucMorphType);

/* Objet physique et jeu visuel : vues partielles de PO_tdstPhysicalObject (src/po/po.h) et de
 * GEO_tdstVisualSet (src/gli/gli.h), en-têtes qui ne s'incluent pas avec ai_engine.h
 * EN: Physical object and visual set: partial views of PO_tdstPhysicalObject (src/po/po.h) and
 * GEO_tdstVisualSet (src/gli/gli.h), headers that cannot be included along with ai_engine.h */
typedef struct PLA_tdstVisualSetView_ {
    ubiU8 aUnknown00[6];
    ubiS16 xType;                             /* +0x06 GEO_C_xVisualSetLOD (0) : niveaux de détail
                                               * EN: +0x06 GEO_C_xVisualSetLOD (0): levels of detail */
} PLA_tdstVisualSetView_;
typedef struct PLA_tdstPhysicalObjectView_ {
    PLA_tdstVisualSetView_ *hVisualSet;       /* +0x00 */
} PLA_tdstPhysicalObjectView_;
#define GEO_C_xVisualSetLOD 0

/* Canal absent dans un élément 3D | EN: Absent channel in a 3D element */
#define PLA_C_ucNoChannel 255

/* Canal de l'élément 3D courant, nul en fin de tableau ou si l'élément n'a pas de canal
 * EN: Channel of the current 3D element, null at the end of the array or if the element has no channel */
static tdstAChannel *PLA_fn_hChannelOfElement(tdstElement3d *p_stElt, tdstElement3d *p_stEnd,
                                              tdstAChannel *hChannels)
{
    if (p_stElt == p_stEnd)
        return NULL;
    if (p_stElt->ucMorphChannel == PLA_C_ucNoChannel)
        return NULL;
    return &hChannels[p_stElt->ucMorphChannel];
}

/* Accroche le super-objet en dernier fils de hFather (après l'avoir détaché et vidé)
 * EN: Attaches the superobject as last child of hFather (after detaching and emptying it) */
static void PLA_fn_vMoveAsLastChild(HIE_tdstSuperObject *hChild, HIE_tdstSuperObject *hFather)
{
    if (hChild->hNextBrother != NULL)
        hChild->hNextBrother->hPrevBrother = hChild->hPrevBrother;
    if (hChild->hPrevBrother != NULL)
        hChild->hPrevBrother->hNextBrother = hChild->hNextBrother;
    if (hChild->hFather != NULL) {
        hChild->hFather->lNumberOfElements--;
        if (hChild->hFather->hFirstElement == hChild)
            hChild->hFather->hFirstElement = hChild->hNextBrother;
        if (hChild->hFather->hLastElement == hChild)
            hChild->hFather->hLastElement = hChild->hPrevBrother;
    }
    hChild->hPrevBrother = NULL;
    hChild->hFather = NULL;
    hChild->hNextBrother = NULL;
    hChild->hPrevBrother = hFather->hLastElement;
    hChild->hFather = hFather;
    if (hFather->hFirstElement == NULL)
        hFather->hFirstElement = hChild;
    else
        hFather->hLastElement->hNextBrother = hChild;
    hFather->hLastElement = hChild;
    hFather->lNumberOfElements++;
}

/* Rend au tas le super-objet rangé dans *p_hSO (le lien est relu après chaque écriture, comme l'original)
 * EN: Returns the superobject stored in *p_hSO to the heap (the link is reread after each write, like the
 * original) */
static void PLA_fn_vReleaseChannelSupObj(HIE_tdstSuperObject **p_hSO)
{
    if ((*p_hSO)->hNextBrother != NULL)
        (*p_hSO)->hNextBrother->hPrevBrother = (*p_hSO)->hPrevBrother;
    if ((*p_hSO)->hPrevBrother != NULL)
        (*p_hSO)->hPrevBrother->hNextBrother = (*p_hSO)->hNextBrother;
    if ((*p_hSO)->hFather != NULL) {
        (*p_hSO)->hFather->lNumberOfElements--;
        if ((*p_hSO)->hFather->hFirstElement == *p_hSO)
            (*p_hSO)->hFather->hFirstElement = (*p_hSO)->hNextBrother;
        if ((*p_hSO)->hFather->hLastElement == *p_hSO)
            (*p_hSO)->hFather->hLastElement = (*p_hSO)->hPrevBrother;
    }
    (*p_hSO)->hNextBrother = NULL;
    (*p_hSO)->hPrevBrother = NULL;
    (*p_hSO)->hFather = NULL;
    if (*p_hSO != &PLA_g_a_stSupObjHeap[PLA_C_ulNbSupObjInHeap])
        PLA_g_a_uwSupObjUsed[(ubiS32)((ubiU8 *)*p_hSO - (ubiU8 *)PLA_g_a_stSupObjHeap) / (ubiS32)sizeof(HIE_tdstSuperObject)] = 0;
    PLA_g_ulNbSupObjUsed--;
    *p_hSO = NULL;
}

/* Accroche le super-objet du canal sous celui de son canal père (pris dans le tas au besoin), ou sous le
 * super-objet de l'acteur s'il n'a pas de père
 * EN: Attaches the channel's superobject under that of its parent channel (taken from the heap if needed), or
 * under the actor's superobject if it has no parent */
static void PLA_fn_vAttachChannelToFather(tdstAChannel *hChannel, HIE_tdstSuperObject *hSO)
{
    if (hChannel->hFatherChannel != NULL) {
        if (hChannel->hFatherChannel->hSuperObject == NULL)
            hChannel->hFatherChannel->hSuperObject = PLA_fn_hFindNextFreeSupObj();
        PLA_fn_vMoveAsLastChild(hChannel->hSuperObject, hChannel->hFatherChannel->hSuperObject);
    } else {
        PLA_fn_vMoveAsLastChild(hChannel->hSuperObject, hSO);
    }
}

/* 0x1914c0 : prépare les canaux de l'acteur pour l'image uwFrame de la nouvelle animation : calcule l'image,
 * crée les canaux au besoin, refait la hiérarchie des canaux si elle a changé, puis fusionne la liste des
 * canaux actifs (triée par adresse) avec les canaux de l'image : un canal nouveau reçoit un super-objet du tas
 * accroché sous son père, un canal qui disparaît rend les siens
 * EN: prepares the actor's channels for frame uwFrame of the new animation: computes the frame, creates the
 * channels if needed, rebuilds the channel hierarchy if it changed, then merges the list of active channels
 * (sorted by address) with the channels of the frame: a new channel receives a heap superobject attached
 * under its parent, a channel that disappears returns its own */
void PLA_fn_vInitAllChildInHeapNewAnim(HIE_tdstSuperObject *hSO, tdstAnim3d *p_stAnim, ubiU16 uwFrame)
{
    tdst3dData *h3dData;
    tdstFrame3d *p_stFrame;
    tdstAChannel *hChannels;
    tdstA3dHierarchy *p_stOldCouples, *p_stNewCouples;
    tdstElement3d *p_stElt, *p_stEnd;
    tdstAChannel *hChannel, *hActive, *hPrevActive;
    ACP_tdxBool bHierarchyChanged;
    ubiU32 ulNb, i;

    if (p_stAnim->uwNumberOfFrames == 0)
        return;
    h3dData = M_hEngineObject(hSO)->h_3dData;
    hChannels = h3dData->hArrayOfChannels;
    p_stFrame = (tdstFrame3d *)&h3dData->p_stArrayOfElts3d;
    p_stOldCouples = (tdstA3dHierarchy *)h3dData->p_stCurrentHieCouples;
    fn_vUpdateFrame(hSO, p_stFrame, p_stAnim, uwFrame);
    p_stElt = p_stFrame->p_stArrayOfElts3d;
    p_stNewCouples = p_stFrame->p_stHierarchies;

    /* Premiers canaux de l'acteur : alloués dans la mémoire du fixe si l'acteur en fait partie
     * EN: First channels of the actor: allocated in the fix memory if the actor is part of it */
    if (hChannels == NULL) {
        if (fn_bIsInFix(hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hSO) : NULL))
            GAM_fn_vSetEngineInFixMode();
        fn_vInitCSOList(&hChannels, h3dData->ulNumberOfChannels);
        if (fn_bIsInFix(hSO->ulTypeOfLinkedObject == HIE_C_ulActor ? M_hEngineObject(hSO) : NULL))
            GAM_fn_vSetEngineInLevelMode();
        h3dData->hArrayOfChannels = hChannels;
        h3dData->hFirstActiveChannel = NULL;
    }

    /* Hiérarchie des canaux : défaite d'après les anciens couples, refaite d'après ceux de l'image
     * EN: Channel hierarchy: torn down from the old pairs, rebuilt from those of the frame */
    if (p_stOldCouples == p_stNewCouples) {
        bHierarchyChanged = 0;
    } else {
        bHierarchyChanged = 1;
        if (p_stOldCouples != NULL) {
            ulNb = h3dData->wCurrentHieNbCouples;
            for (i = 0; i < ulNb; i++)
                hChannels[p_stOldCouples[i].uwChild].hFatherChannel = NULL;
        }
        ulNb = p_stFrame->ulNbHierarchies;
        h3dData->p_stCurrentHieCouples = p_stNewCouples;
        h3dData->wCurrentHieNbCouples = (ubiU16)ulNb;
        for (i = 0; i < ulNb; i++)
            hChannels[p_stNewCouples[i].uwChild].hFatherChannel = &hChannels[p_stNewCouples[i].uwFather];
    }

    /* Fusion des canaux de l'image (dans l'ordre des éléments) et des canaux actifs (par adresse croissante)
     * EN: Merge of the frame's channels (in element order) and the active channels (by increasing address) */
    p_stEnd = p_stElt + p_stAnim->ucNumberOfChannels;
    hChannel = PLA_fn_hChannelOfElement(p_stElt, p_stEnd, hChannels);
    hActive = h3dData->hFirstActiveChannel;
    hPrevActive = NULL;
    while (hChannel != NULL || hActive != NULL) {
        if (hChannel == hActive) {
            /* Canal déjà actif : raccroché seulement si la hiérarchie a changé
             * EN: Channel already active: reattached only if the hierarchy changed */
            if (bHierarchyChanged)
                PLA_fn_vAttachChannelToFather(hActive, hSO);
            p_stElt++;
            hPrevActive = hActive;
            hActive = hActive->hNextActiveChannel;
            hChannel = PLA_fn_hChannelOfElement(p_stElt, p_stEnd, hChannels);
        } else if (hActive == NULL || (hChannel != NULL && hActive > hChannel)) {
            /* Canal nouveau : super-objet pris dans le tas, inséré dans la liste des actifs
             * EN: New channel: superobject taken from the heap, inserted in the active list */
            if (hChannel->hSuperObject == NULL)
                hChannel->hSuperObject = PLA_fn_hFindNextFreeSupObj();
            PLA_fn_vAttachChannelToFather(hChannel, hSO);
            if (hPrevActive != NULL) {
                hChannel->hNextActiveChannel = hPrevActive->hNextActiveChannel;
                hPrevActive->hNextActiveChannel = hChannel;
            } else {
                hChannel->hNextActiveChannel = h3dData->hFirstActiveChannel;
                h3dData->hFirstActiveChannel = hChannel;
            }
            p_stElt++;
            hPrevActive = hChannel;
            hChannel = PLA_fn_hChannelOfElement(p_stElt, p_stEnd, hChannels);
        } else if (hChannel == NULL || hActive < hChannel) {
            /* Canal qui n'est plus dans l'image : ses super-objets rendus au tas, retiré des actifs
             * EN: Channel no longer in the frame: its superobjects returned to the heap, removed from the active
             * ones */
            if (hActive->hZoomSuperObject != NULL)
                PLA_fn_vReleaseChannelSupObj(&hActive->hZoomSuperObject);
            PLA_fn_vReleaseChannelSupObj(&hActive->hSuperObject);
            if (hPrevActive != NULL)
                hPrevActive->hNextActiveChannel = hActive->hNextActiveChannel;
            else
                h3dData->hFirstActiveChannel = hActive->hNextActiveChannel;
            hActive = hActive->hNextActiveChannel;
        }
    }

    for (p_stElt = p_stFrame->p_stArrayOfElts3d, p_stEnd = p_stElt + p_stAnim->ucNumberOfChannels;
         p_stElt != p_stEnd; p_stElt++)
        p_stElt->ucSubAnimParam = 0;
}

/* ======================================================================================================
 * Calcul d'une image (PLA_fn_vDoFrame)
 * ======================================================================================================
 * EN: ======================================================================================================
 * Computing a frame (PLA_fn_vDoFrame)
 * ====================================================================================================== */

/* Trame courante calculée des données 3D (tdst3dData.stFrame3d)
 * EN: Computed current frame of the 3D data (tdst3dData.stFrame3d) */
#define PLA_M_p_stFrame3d(h3dData) ((tdstFrame3d *)&(h3dData)->p_stArrayOfElts3d)

/* Types d'objet d'un élément 3D (tdstElement3d.ucObjectType)
 * EN: Object types of a 3D element (tdstElement3d.ucObjectType) */
#define PLA_C_ucEltObjectNormal 0      /* objet de la table d'objets (bit 0 de uwObjectAndFlag : à jour)
                                        * EN: object of the object table (bit 0 of uwObjectAndFlag: up to date) */
#define PLA_C_ucEltObjectNone2 2       /* rien à afficher (supposé) | EN: nothing to display (assumed) */
#define PLA_C_ucEltObjectNone3 3       /* rien à afficher (supposé) | EN: nothing to display (assumed) */
#define PLA_C_ucEltObjectNone5 5       /* rien à afficher (supposé) | EN: nothing to display (assumed) */
#define PLA_C_ucEltObjectCineChannel 6 /* canal dont la matrice est donnée à la liste des cinématiques
                                        * EN: channel whose matrix is given to the cinematics list */
/* tdstElement3d.ucObjectByte4 : transparence de l'élément, 255 = celle de l'acteur
 * EN: tdstElement3d.ucObjectByte4: transparency of the element, 255 = that of the actor */
#define PLA_C_ucEltTransparencyOfActor 255

/* tdstObjectsTableElement.wTypeOfTarget */
#define PLA_C_uwTargetNone 0xFFFF      /* aucun objet | EN: no object */
#define PLA_C_uwTargetPhysicalObject 0 /* objet physique (peut être morphé) | EN: physical object (may be morphed) */
#define PLA_C_uwTargetPOMirror 4       /* objet physique miroir (supposé) | EN: mirror physical object (assumed) */

/* Bit de lDrawModeMask | EN: Bit of lDrawModeMask */
#define PLA_C_lDrawMask_Transparent 0x00000008
#define PLA_C_lDrawMask_NoBackfaceInversion 0x00080000 /* effacé quand le zoom retourne l'objet (supposé)
                                                        * EN: cleared when the zoom flips the object (assumed) */
/* Bit de ulFlags : la transparence de l'acteur n'est pas propagée à ce module
 * EN: Bit of ulFlags: the actor's transparency is not propagated to this module */
#define PLA_C_ulFlag_NotAffectedByActorTransparency 0x00010000u
/* Bit des bits personnalisés de l'acteur : rafraîchir les matrices des modules (supposé)
 * EN: Bit of the actor's custom bits: refresh the module matrices (assumed) */
#define PLA_C_ulCustomBitRefreshModules 0x2

#define PLA_C_lMaxMorphTargets 10
#define PLA_C_xPercent 100.0f
#define PLA_C_xLastFrameMargin 1e-5f   /* image ramenée juste avant la fin de l'animation
                                        * EN: frame brought back just before the end of the animation */

/* Tâche de morphing d'une animation (38 octets, table tdstAnim3d.p_stMorphData triée par canal puis trame).
 * Vue complète de tdstInterAnimMorph (src/ai_engine/ai_engine.h, vue partielle : ucActive = nombre de cibles,
 * uwObjectIndex = première cible, ucPercent = premier pourcentage) ; à réunir.
 * EN: Morph task of an animation (38 bytes, table tdstAnim3d.p_stMorphData sorted by channel then frame).
 * Full view of tdstInterAnimMorph (src/ai_engine/ai_engine.h, partial view: ucActive = number of targets,
 * uwObjectIndex = first target, ucPercent = first percentage); to be merged. */
typedef struct PLA_tdstMorphTask {
    ubiU16 uwChannel;                         /* +0x00 */
    ubiU16 uwFrame;                           /* +0x02 */
    ubiU8 ucNbTargets;                        /* +0x04 */
    ubiU8 aPad05[3];
    ubiS16 a_wTargets[PLA_C_lMaxMorphTargets]; /* +0x08 objets cibles (table d'objets)
                                                * EN: +0x08 target objects (object table) */
    ubiU8 a_ucPercent[PLA_C_lMaxMorphTargets]; /* +0x1c avancement vers chaque cible, en pour cent
                                                * EN: +0x1c progress toward each target, in percent */
} PLA_tdstMorphTask;
_Static_assert(sizeof(PLA_tdstMorphTask) == sizeof(tdstInterAnimMorph), "PLA_tdstMorphTask");

int fn_iCompareMorphData(const void *p_vA, const void *p_vB); /* src/ai_engine/divers.c */

/* Tâche de morphing du canal à la trame donnée : recherche dichotomique (animation normale) ou linéaire
 * (animation intermédiaire, table des transitions) ; nulle si aucune
 * EN: Morph task of the channel at the given frame: binary search (normal animation) or linear search
 * (intermediate animation, transition table); null if none */
static PLA_tdstMorphTask *PLA_fn_p_stFindMorphTask(tdstAnim3d *p_stAnim, ubiU16 uwChannel, ubiU16 uwFrame)
{
    PLA_tdstMorphTask stKey;
    ubiU32 ulNb, i;

    if (p_stAnim->bIsInterAnim == 0) {
        stKey.uwFrame = uwFrame;
        stKey.uwChannel = uwChannel;
        return (PLA_tdstMorphTask *)bsearch(&stKey, p_stAnim->p_stMorphData,
                                            fn_p_GetA3dGENERAL(p_stAnim->uwA3dIndex, uwFrame)->uwNbMorphData,
                                            sizeof(PLA_tdstMorphTask), fn_iCompareMorphData);
    }
    ulNb = fn_p_GetA3dGENERALForTransitions(p_stAnim->uwA3dIndex)->uwNbMorphTasks;
    for (i = 0; i < ulNb; i++) {
        PLA_tdstMorphTask *p_stTask = &((PLA_tdstMorphTask *)p_stAnim->p_stMorphData)[i];

        if (uwChannel == p_stTask->uwChannel && uwFrame == p_stTask->uwFrame)
            return p_stTask;
    }
    return NULL;
}

/* Poids de chaque cible : pourcentages de la trame et de la suivante (même cible) interpolés selon la partie
 * fractionnaire de l'image
 * EN: Weight of each target: percentages of this frame and the next (same target) interpolated according to
 * the fractional part of the frame */
static void PLA_fn_vComputeMorphValues(MTH_tdxReal *a_xValues, PLA_tdstMorphTask *p_stTask,
                                       PLA_tdstMorphTask *p_stNextTask, MTH_tdxReal xFrame, ubiU16 uwFrame)
{
    MTH_tdxReal xFrac = xFrame - (MTH_tdxReal)uwFrame;
    MTH_tdxReal xOneMinusFrac = 1.0f - xFrac;
    ACP_tdxBool bNoNext = p_stNextTask == NULL;
    ACP_tdxBool bFound;
    ubiU8 ucI, ucJ, ucPercent, ucNextPercent;

    for (ucI = 0; ucI < p_stTask->ucNbTargets; ucI++) {
        bFound = 0;
        for (ucJ = 0; !bNoNext && ucJ < p_stNextTask->ucNbTargets; ucJ++) {
            if (p_stTask->a_wTargets[ucI] == p_stNextTask->a_wTargets[ucJ]) {
                bFound = 1;
                break;
            }
        }
        ucPercent = p_stTask != NULL ? p_stTask->a_ucPercent[ucI] : 0;
        ucNextPercent = bFound && p_stNextTask != NULL ? p_stNextTask->a_ucPercent[ucJ] : 0;
        a_xValues[ucI] = R3_FMA((MTH_tdxReal)ucNextPercent / PLA_C_xPercent, xFrac,
                                (MTH_tdxReal)ucPercent / PLA_C_xPercent * xOneMinusFrac);
    }
}

/* Objet donné au super-objet d'un canal (type ulType, ou « inconnu » si l'objet est nul)
 * EN: Object given to a channel's superobject (type ulType, or "unknown" if the object is null) */
static void PLA_fn_vSetChannelObject(HIE_tdstSuperObject *hChannelSO, void *hObject, ubiU32 ulType)
{
    hChannelSO->ulTypeOfLinkedObject = hObject != NULL ? ulType : HIE_C_ulTypeUnknown;
    hChannelSO->hLinkedObject = hObject;
}

/* Distance de l'acteur à la caméra active la plus proche (presque FLT_MAX sans joueur)
 * EN: Distance from the actor to the nearest active camera (almost FLT_MAX with no player) */
static MTH_tdxReal PLA_fn_xDistanceToNearestCamera(HIE_tdstSuperObject *hSO)
{
    MTH_tdxReal xMin = 0x1.fffffp+127f, xDist;   /* 0x7f7ffff8 : un peu moins que FLT_MAX
                                                  * EN: a bit less than FLT_MAX */
    MTH3D_tdstVector stDiff;
    MAT_tdstTransformation *p_stActor, *p_stCamera;
    ubiU8 ucPlayer;

    for (ucPlayer = 0; ucPlayer < GAM_g_stEngineStructure.ucNumberOfPlayers; ucPlayer++) {
        HIE_tdstSuperObject *hCamera = CAM_fn_hGetActiveCamera(ucPlayer);

        p_stActor = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
        p_stCamera = (MAT_tdstTransformation *)hCamera->hGlobalMatrix;
        stDiff.xX = p_stActor->stTransformMatrix.stCol_3.xX - p_stCamera->stTransformMatrix.stCol_3.xX;
        stDiff.xY = p_stActor->stTransformMatrix.stCol_3.xY - p_stCamera->stTransformMatrix.stCol_3.xY;
        stDiff.xZ = p_stActor->stTransformMatrix.stCol_3.xZ - p_stCamera->stTransformMatrix.stCol_3.xZ;
        xDist = (MTH_tdxReal)sqrt(stDiff.xX * stDiff.xX + stDiff.xY * stDiff.xY + stDiff.xZ * stDiff.xZ);
        if (!(xDist - xMin >= 0.0f))   /* fsel */
            xMin = xDist;
    }
    return xMin;
}

/* Élément d'objet physique avec morphing : cherche la tâche de morphing du canal à la trame (et à la suivante)
 * et lance le morphing si l'acteur est assez près d'une caméra, sinon montre la cible
 * EN: Physical object element with morphing: finds the channel's morph task at the frame (and at the next one)
 * and starts the morphing if the actor is close enough to a camera, otherwise shows the target */
static void PLA_fn_vMorphElement(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hChannelSO, tdstElement3d *p_stElt,
                                 tdstObjectsTableElement *p_stObjTable, tdstObjectsTableElement *p_stTableElt,
                                 ubiS16 wObject, tdstAnim3d *p_stAnim, MTH_tdxReal xFrame, ubiU16 uwFrame)
{
    PLA_tdstMorphTask *p_stTask, *p_stNextTask;
    MTH_tdxReal a_xValues[PLA_C_lMaxMorphTargets], xDistance;
    PLA_tdstPhysicalObjectView_ *hTarget;
    tdst3dData *h3dData;
    ubiS32 lNextFrame, lTask;

    p_stTask = PLA_fn_p_stFindMorphTask(p_stAnim, p_stElt->ucMorphChannel, uwFrame);
    lNextFrame = uwFrame + 1;
    if (lNextFrame < p_stAnim->uwNumberOfFrames)
        p_stNextTask = PLA_fn_p_stFindMorphTask(p_stAnim, p_stElt->ucMorphChannel, (ubiU16)lNextFrame);
    else
        p_stNextTask = PLA_fn_p_stFindMorphTask(p_stAnim, p_stElt->ucMorphChannel, uwFrame);

    if (p_stTask != NULL) {
        h3dData = M_hEngineObject(hSO)->h_3dData;
        xDistance = PLA_fn_xDistanceToNearestCamera(hSO);
        if (xDistance < h3dData->xDistNoMorphing) {
            hTarget = (PLA_tdstPhysicalObjectView_ *)p_stObjTable[p_stTask->a_wTargets[0]].h_Target;
            if (hTarget->hVisualSet->xType != GEO_C_xVisualSetLOD) {
                /* Cible qui n'est pas une liste de niveaux de détail : morphing par déplacements de points
                 * EN: Target that is not a list of levels of detail: morphing by point displacements */
                PLA_fn_vComputeMorphValues(a_xValues, p_stTask, p_stNextTask, xFrame, uwFrame);
                MOR_fn_xMorphing2(hSO, wObject, p_stTask->a_wTargets, p_stTask->ucNbTargets, a_xValues,
                                  p_stElt->ucMorphChannel, MOR_C_ucMorphType2);
                PLA_fn_vSetChannelObject(hChannelSO, p_stTableElt->h_Target, HIE_C_ulPhysicalObject);
            } else if ((p_stTask != NULL && p_stTask->a_ucPercent[0] < 100) ||
                       (p_stNextTask != NULL && p_stNextTask->a_ucPercent[0] < 100) || p_stTask->ucNbTargets > 1) {
                PLA_fn_vComputeMorphValues(a_xValues, p_stTask, p_stNextTask, xFrame, uwFrame);
                lTask = MOR_fn_xMorphing(hSO, wObject, p_stTask->a_wTargets, p_stTask->ucNbTargets, a_xValues,
                                         p_stElt->ucMorphChannel, PLA_C_ucMorphTypeGeometric);
                if ((ubiS16)lTask != -1)
                    PLA_fn_vSetChannelObject(hChannelSO, MOR_fn_hGetMorphedObject((ubiS16)lTask),
                                             HIE_C_ulPhysicalObject);
                else
                    PLA_fn_vSetChannelObject(hChannelSO, p_stTableElt->h_Target, HIE_C_ulPhysicalObject);
            } else {
                /* Cible atteinte (100 %) : plus de morphing, la cible est montrée telle quelle
                 * EN: Target reached (100%): no more morphing, the target is shown as is */
                MOR_fn_xStopMorph(hSO, p_stElt->ucMorphChannel);
                PLA_fn_vSetChannelObject(hChannelSO, p_stObjTable[p_stTask->a_wTargets[0]].h_Target,
                                         HIE_C_ulPhysicalObject);
            }
            return;
        }
    }
    MOR_fn_xStopMorph(hSO, p_stElt->ucMorphChannel);
    PLA_fn_vSetChannelObject(hChannelSO, p_stTableElt->h_Target, HIE_C_ulPhysicalObject);
}

/* Élément « objet de la table » : zoom éventuel (super-objet intermédiaire portant l'échelle), puis objet
 * physique (morphé ou non) ou miroir donné au super-objet du canal ; rend le super-objet qui porte l'objet
 * EN: "Table object" element: possible zoom (intermediate superobject carrying the scale), then physical
 * object (morphed or not) or mirror given to the channel's superobject; returns the superobject that
 * carries the object */
static HIE_tdstSuperObject *PLA_fn_hSetElementObject(HIE_tdstSuperObject *hSO, tdstAChannel *hChannel,
                                                     HIE_tdstSuperObject *hChannelSO, tdstElement3d *p_stElt,
                                                     tdstObjectsTableElement *p_stObjTable, tdst3dData *h3dData,
                                                     tdstAnim3d *p_stAnim, MTH_tdxReal xFrame, ubiU16 uwFrame)
{
    ubiS16 wObject = (ubiS16)(p_stElt->uwObjectAndFlag >> 1);
    tdstObjectsTableElement *p_stTableElt = &p_stObjTable[wObject];
    HIE_tdstSuperObject *hZoom;
    MTH3D_tdstVector *p_stZoom;
    void *hObject;

    if (p_stTableElt->wTypeOfTarget == PLA_C_uwTargetNone) {
        hChannelSO->ulTypeOfLinkedObject = HIE_C_ulTypeUnknown;
        hChannelSO->hLinkedObject = NULL;
        return hChannelSO;
    }

    if (p_stTableElt->p_stCustomZoom != NULL) {
        if (hChannel->hZoomSuperObject == NULL) {
            hChannelSO->ulTypeOfLinkedObject = HIE_C_ulTypeUnknown;
            hChannelSO->hLinkedObject = NULL;
            hZoom = PLA_fn_hFindNextFreeSupObj();
            PLA_fn_vMoveAsLastChild(hZoom, hChannelSO);
            hChannel->hZoomSuperObject = hZoom;
        } else {
            hZoom = hChannel->hZoomSuperObject;
        }
        MAT_fn_vSetIdentity((MAT_tdstTransformation *)hZoom->hLocalMatrix);
        MAT_fn_vSetScale((MAT_tdstTransformation *)hZoom->hLocalMatrix, p_stTableElt->p_stCustomZoom);
        p_stZoom = p_stTableElt->p_stCustomZoom;
        if (p_stZoom->xX * (p_stZoom->xY * p_stZoom->xZ) < 0.0f)
            hZoom->lDrawModeMask &= ~PLA_C_lDrawMask_NoBackfaceInversion;
        hChannelSO = hZoom;
    } else if (hChannel->hZoomSuperObject != NULL) {
        PLA_fn_vReleaseChannelSupObj(&hChannel->hZoomSuperObject);
    }

    if (p_stAnim->p_stMorphData == NULL) {
        if (p_stElt->ucSubAnimParam != 0)
            MOR_fn_xStopMorph(hSO, p_stElt->ucMorphChannel);
        if (p_stTableElt->wTypeOfTarget == PLA_C_uwTargetPhysicalObject) {
            hObject = fn_hGetMorphedObjectInChannel(h3dData->hMorphChannelList, p_stElt->ucMorphChannel);
            if (hObject == NULL)
                hObject = p_stTableElt->h_Target;
            PLA_fn_vSetChannelObject(hChannelSO, hObject, HIE_C_ulPhysicalObject);
        } else if (p_stTableElt->wTypeOfTarget == PLA_C_uwTargetPOMirror) {
            hChannelSO->ulTypeOfLinkedObject = p_stTableElt->h_Target != NULL ? HIE_C_ulPOMirror : HIE_C_ulTypeUnknown;
            hChannelSO->hLinkedObject = p_stTableElt->h_Target;
        }
    } else {
        if (p_stTableElt->wTypeOfTarget == PLA_C_uwTargetPhysicalObject) {
            PLA_fn_vMorphElement(hSO, hChannelSO, p_stElt, p_stObjTable, p_stTableElt, wObject, p_stAnim, xFrame,
                                 uwFrame);
        } else if (p_stTableElt->wTypeOfTarget == PLA_C_uwTargetPOMirror) {
            hChannelSO->ulTypeOfLinkedObject = p_stTableElt->h_Target != NULL ? HIE_C_ulPOMirror : HIE_C_ulTypeUnknown;
            hChannelSO->hLinkedObject = p_stTableElt->h_Target;
        }
    }
    hChannelSO->hVisualBoundingVolume = NULL;
    hChannelSO->hCollideBoundingVolume = NULL;
    return hChannelSO;
}

/* Transparence du module : celle de l'élément, ou celle de l'acteur s'il est transparent
 * EN: Transparency of the module: that of the element, or that of the actor if it is transparent */
static void PLA_fn_vSetElementTransparency(HIE_tdstSuperObject *hSO, HIE_tdstSuperObject *hChannelSO,
                                           tdstElement3d *p_stElt, MTH_tdxReal xActorTransparency)
{
    if ((hChannelSO->ulFlags & PLA_C_ulFlag_NotAffectedByActorTransparency) ==
        PLA_C_ulFlag_NotAffectedByActorTransparency)
        return;
    if ((hSO->lDrawModeMask & PLA_C_lDrawMask_Transparent) == PLA_C_lDrawMask_Transparent) {
        if (p_stElt->ucObjectByte4 == PLA_C_ucEltTransparencyOfActor) {
            hChannelSO->fTransparenceLevel = xActorTransparency;
            hChannelSO->lDrawModeMask |= PLA_C_lDrawMask_Transparent;
        } else {
            hChannelSO->fTransparenceLevel = (MTH_tdxReal)p_stElt->ucObjectByte4;
            hChannelSO->lDrawModeMask &= ~PLA_C_lDrawMask_Transparent;
        }
    } else {
        hChannelSO->fTransparenceLevel = xActorTransparency;
    }
}

/* Raccroche les fils du super-objet et rafraîchit leurs matrices globales
 * EN: Reattaches the superobject's children and refreshes their global matrices */
static void PLA_fn_vRefreshChildren(HIE_tdstSuperObject *hSO)
{
    HIE_tdstSuperObject *hChild;

    for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother) {
        hChild->hFather = hSO;
        PLA_fn_vRefreshGlobalMatrixOfAnimsHierarchy(hChild);
    }
}

/* 0x193620 : calcule l'image xFrame de l'animation de l'acteur (et de ses animations secondaires) : objet de
 * chaque canal (zoom, morphing, miroir), transparence, matrices des canaux, objets attachés par la
 * cinématique en cours, synchronisation labiale, puis matrices globales des modules
 * EN: computes frame xFrame of the actor's animation (and of its secondary animations): object of each channel
 * (zoom, morphing, mirror), transparency, channel matrices, objects attached by the running cinematic, lip
 * sync, then global matrices of the modules */
void PLA_fn_vDoFrame(tdstAnim3d *p_stAnim, MTH_tdxReal xFrame, HIE_tdstSuperObject *hSO)
{
    ubiS32 lCineChannel = -1;
    tdstAChannel *hLipsChannel = NULL;
    tdst3dData *h3dData;
    tdstFrame3d *p_stFrame;
    tdstObjectsTableElement *p_stObjTable;
    tdstSubAnimInUse *p_stSub;
    tdstElement3d *p_stElt, *p_stEnd;
    tdstAnim3d *p_stEltAnim;
    tdstAChannel *hChannel;
    HIE_tdstSuperObject *hChannelSO;
    CINE_tdstChannelLink_ *p_stLink;
    CINE_tdstCineList_ *p_stCineList;
    MTH_tdxReal xActorTransparency, xEltFrame = xFrame;
    ubiS32 lFrame, lSubAnim;
    ubiU16 uwEltFrame;
    ubiU8 ucParam, ucIndex, ucType;

    if (p_stAnim->uwNumberOfFrames == 0)
        return;
    lFrame = R3_FloatToS32(xFrame);
    xActorTransparency = hSO->fTransparenceLevel;
    h3dData = M_hEngineObject(hSO)->h_3dData;
    p_stFrame = PLA_M_p_stFrame3d(h3dData);
    p_stObjTable = h3dData->h_CurrentObjectsTable->d_stObjectsTable;
    fn_vUpdateFrame(hSO, p_stFrame, p_stAnim, (ubiU16)lFrame);
    for (p_stSub = h3dData->stSubAnimInUse.hFirstElement, ucIndex = 0; p_stSub != NULL;
         p_stSub = p_stSub->hNextBrother, ucIndex++)
        fn_vUpdateFrameForSubAnim(hSO, p_stFrame, p_stSub->hSubAnim->p_stAnim,
                                  (ubiU16)R3_FloatToS32(p_stSub->xCurrentFrame), (ubiU8)(ucIndex + 1));

    /* Objet de chaque canal | EN: Object of each channel */
    p_stElt = p_stFrame->p_stArrayOfElts3d;
    p_stEnd = p_stElt + p_stAnim->ucNumberOfChannels;
    for (; p_stElt != p_stEnd; p_stElt++) {
        if (p_stElt->ucMorphChannel == PLA_C_ucNoChannel)
            continue;
        /* Animation de l'élément : animation secondaire n° ucSubAnimParam (1 : la première), sinon la principale
         * EN: Animation of the element: secondary animation no. ucSubAnimParam (1: the first), otherwise the main
         * one */
        ucParam = p_stElt->ucSubAnimParam;
        if (ucParam != 0) {
            p_stSub = h3dData->stSubAnimInUse.hFirstElement;
            for (lSubAnim = ucParam - 1; lSubAnim > 0; lSubAnim--)
                p_stSub = p_stSub->hNextBrother;
            if (p_stSub == NULL) {
                p_stElt->ucSubAnimParam = 0;
                p_stEltAnim = p_stAnim;
                uwEltFrame = (ubiU16)lFrame;
            } else {
                xEltFrame = p_stSub->xCurrentFrame;   /* gardée pour les éléments suivants (comme l'original)
                                                       * EN: kept for the following elements (like the original) */
                uwEltFrame = (ubiU16)R3_FloatToS32(xEltFrame);
                p_stEltAnim = p_stSub->hSubAnim->p_stAnim;
            }
        } else {
            p_stEltAnim = p_stAnim;
            uwEltFrame = (ubiU16)lFrame;
        }

        hChannel = &h3dData->hArrayOfChannels[p_stElt->ucMorphChannel];
        if (hChannel->bLipControlled)
            hLipsChannel = hChannel;
        hChannelSO = hChannel->hSuperObject;
        if (p_stElt->ucObjectType == PLA_C_ucEltObjectNormal) {
            if (p_stElt->uwObjectAndFlag & 1)
                hChannelSO = PLA_fn_hSetElementObject(hSO, hChannel, hChannelSO, p_stElt, p_stObjTable, h3dData,
                                                      p_stEltAnim, xEltFrame, uwEltFrame);
        } else if (p_stElt->ucObjectType == PLA_C_ucEltObjectCineChannel) {
            hChannelSO->ulTypeOfLinkedObject = HIE_C_ulTypeUnknown;
            hChannelSO->hLinkedObject = NULL;
            lCineChannel = p_stElt->ucMorphChannel;
        }

        ucType = p_stElt->ucObjectType;
        if (ucType == PLA_C_ucEltObjectNone2 || ucType == PLA_C_ucEltObjectNone3 || ucType == PLA_C_ucEltObjectNone5 ||
            !(p_stElt->uwObjectAndFlag & 1)) {
            if (hChannel->hZoomSuperObject != NULL)
                PLA_fn_vReleaseChannelSupObj(&hChannel->hZoomSuperObject);
            hChannelSO->ulTypeOfLinkedObject = HIE_C_ulTypeUnknown;
            hChannelSO->hLinkedObject = NULL;
        } else {
            PLA_fn_vSetElementTransparency(hSO, hChannelSO, p_stElt, xActorTransparency);
        }
        fn_vUpdateSPOFlagsOfChannelForActivation(hChannel->hZoomSuperObject != NULL ? hChannel->hZoomSuperObject
                                                                                     : hChannel->hSuperObject,
                                                 hChannel->bActive);
    }

    /* Matrices des canaux | EN: Channel matrices */
    if (!(xFrame < (MTH_tdxReal)p_stAnim->uwNumberOfFrames))
        xFrame = (MTH_tdxReal)p_stAnim->uwNumberOfFrames - PLA_C_xLastFrameMargin;
    fn_vUpdateFrameMatrix(hSO, p_stFrame, p_stAnim, xFrame, h3dData->bAnimMatrixChanged, h3dData->hArrayOfChannels);
    for (p_stSub = h3dData->stSubAnimInUse.hFirstElement, ucIndex = 0; p_stSub != NULL;
         p_stSub = p_stSub->hNextBrother, ucIndex++)
        fn_vUpdateFrameMatrixForSubAnim(hSO, p_stFrame, p_stSub->hSubAnim->p_stAnim, p_stSub->xCurrentFrame,
                                        h3dData->hArrayOfChannels, (ubiU8)(ucIndex + 1), p_stSub->ucPriority);
    fn_vComputeFinalFrameMatrix(hSO, p_stAnim, xFrame);
    h3dData->bAnimMatrixChanged = 0;

    /* Objets attachés aux canaux par la cinématique en cours : placés sur la matrice globale du canal
     * EN: Objects attached to channels by the running cinematic: placed on the channel's global matrix */
    if (h3dData->h_CurrentCineActor != NULL) {
        p_stElt = p_stFrame->p_stArrayOfElts3d;
        p_stEnd = p_stElt + p_stAnim->ucNumberOfChannels;
        for (; p_stElt != p_stEnd; p_stElt++) {
            for (p_stLink = h3dData->h_CurrentCineActor->p_stFirstChannelLink; p_stLink != NULL;
                 p_stLink = p_stLink->p_stNext) {
                HIE_tdstSuperObject *hLinked, *hCanal;

                if (p_stLink->lChannel != p_stElt->ucMorphChannel)
                    continue;
                hLinked = p_stLink->hSuperObject;
                if (hLinked == NULL)
                    continue;
                hCanal = h3dData->hArrayOfChannels[p_stElt->ucMorphChannel].hSuperObject;
                HIE_fn_vUpdateGlobalMatrix(hLinked);
                HIE_fn_vUpdateGlobalMatrix(hCanal);
                R3_MemMove(p_stLink->hSuperObject->hGlobalMatrix, hCanal->hGlobalMatrix,
                           sizeof(MAT_tdstTransformation));
                HIE_fn_vComputeNewRelativeMatrix(p_stLink->hSuperObject);
            }
        }
    }

    if (hLipsChannel != NULL)
        fn_vPlayNewLipsSynchro(hLipsChannel, h3dData->h_Family);

    if (lCineChannel >= 0) {
        /* Canal de la cinématique : sa matrice globale est donnée à la liste des cinématiques
         * EN: Cinematic channel: its global matrix is given to the cinematics list */
        PLA_fn_vRefreshChildren(hSO);
        p_stCineList = GAM_g_stEngineStructure.p_stCineList;
        R3_MemMove(&p_stCineList->stChannelMatrix,
                   h3dData->hArrayOfChannels[(ubiU16)lCineChannel].hSuperObject->hGlobalMatrix,
                   sizeof(MAT_tdstTransformation));
        GAM_g_stEngineStructure.p_stCineList->stChannelMatrix.stTransformMatrix.stCol_0.xX /=
            GAM_g_stEngineStructure.p_stCineList->stChannelMatrix.stScaleVector.xX;
        GAM_g_stEngineStructure.p_stCineList->stChannelMatrix.stTransformMatrix.stCol_0.xY /=
            GAM_g_stEngineStructure.p_stCineList->stChannelMatrix.stScaleVector.xX;
        GAM_g_stEngineStructure.p_stCineList->stChannelMatrix.stTransformMatrix.stCol_0.xZ /=
            GAM_g_stEngineStructure.p_stCineList->stChannelMatrix.stScaleVector.xX;
        GAM_g_stEngineStructure.p_stCineList->stChannelMatrix.eType = 5;
        GAM_g_stEngineStructure.p_stCineList->hCameraActor = hSO;
    } else if ((fn_ulStandardGameGetCustomBitsSO(hSO) & PLA_C_ulCustomBitRefreshModules) ||
               (hSO->ulTypeOfLinkedObject == HIE_C_ulActor &&
                PLA_M_p_stFrame3d(M_hEngineObject(hSO)->h_3dData)->ulNbDeformations != 0)) {
        PLA_fn_vRefreshChildren(hSO);
    }
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
HIE_tdstSuperObject *PLA_g_a_stSupObjHeap;   /* données+0x455c */
ubiU16 PLA_g_a_uwSupObjUsed[PLA_C_ulNbSupObjInHeap];   /* données+0x24a5a8 */
ubiU32 PLA_g_ulNbSupObjUsed;   /* données+0x4554 */
#endif /* R3_NATIVE */
