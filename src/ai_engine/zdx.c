/*
 * zdx.c — tests sur les zones de collision des personnages (ZDD : détection, ZDE : contact entre personnages),
 * pour l'IA : un personnage est-il dans la zone d'un autre, quels personnages touchent une zone…
 *
 * Zones « actives » d'un type : une zone privilégiée activée l'est toujours ; une zone non privilégiée l'est si
 * elle figure dans l'ensemble de zones courant (liste triée par indice) ; une zone privilégiée désactivée ne l'est
 * jamais. Les zones des modules (canaux d'animation) s'y ajoutent.
 *
 * EN: zdx.c — tests on the collision zones of characters (ZDD: detection, ZDE: contact between characters),
 * for the AI: is a character in another's zone, which characters touch a zone…
 *
 * "Active" zones of a type: an activated privileged zone always is; a non-privileged zone is if
 * it appears in the current zone set (list sorted by index); a deactivated privileged zone never
 * is. The zones of the modules (animation channels) are added to them.
 */
#include "ai_engine.h"

#define C_eZoneNotPrivileged 0
#define C_eZonePrivilegedActivated 1
#define C_eZonePrivilegeNoCollSet 3           /* valeur prise sans ensemble de collision
                                               * EN: value taken without a collision set */
#define C_uwNoZoneIndex 0xFFFFu
#define C_ulCustomBit_Projectile 0x00000008u  /* ulCustomBits : le personnage est un projectile (supposé)
                                               * EN: ulCustomBits: the character is a projectile (assumed) */
#define C_ulPhysicalObjectTypes HIE_C_ulPhysicalObjectTypes

void MAT_fn_vApplyOnVertex(MTH3D_tdstVector *p_stDst, MAT_tdstTransformation *p_stT, MTH3D_tdstVector *p_stSrc);

extern COL_tdstCollideObject *GAM_g_hStaticZdxObject;
extern COL_tdstCollideObject *GAM_g_hZdxObject;

/* ---- Listes de zones ---- | EN: ---- Zone lists ---- */

#define M_hGetZdxList(ucType, hCharacter) ((tdstZdxList *)CS_fn_hGetZdxList((ucType), (hCharacter)))

/* Zone d'indice uwIndex dans la liste des zones du type (maillon cherché depuis le début, sans contrôle)
 * EN: Zone of index uwIndex in the zone list of the type (link searched from the start, without check) */
static COL_tdstCollideObject *fn_hGetZdxGeoObjAtIndex(ubiU8 ucType, HIE_tdstSuperObject *hCharacter, ubiU16 uwIndex)
{
    tdstZdxListNode *hNode = M_hGetZdxList(ucType, hCharacter)->hFirstElement;
    ubiU16 uwI;

    for (uwI = 0; uwI < uwIndex; uwI++)
        hNode = hNode->hNextBrother;
    return hNode->hGeoObj;
}

/* 0x1bb310 */
ubiS32 fn_lGetZdxListNumberOfElements(ubiU8 ucType, HIE_tdstSuperObject *hCharacter)
{
    tdstZdxList *hList = M_hGetZdxList(ucType, hCharacter);

    if (hList == NULL)
        return 0;
    return hList->lNumberOfElements;
}

/* 0x1bd390 */
COL_tdstCollideObject *fn_hGetCollideZdxOfTypeAtIndex(ubiU8 ucType, ubiU16 uwIndex, HIE_tdstSuperObject *hCharacter)
{
    return fn_hGetZdxGeoObjAtIndex(ucType, hCharacter, uwIndex);
}

/* 0x1bdb30 — zone d'indice ucIndex si elle est active (nul sinon)
 * EN: zone of index ucIndex if it is active (null otherwise) */
COL_tdstCollideObject *fn_hIsThisZoneActive(HIE_tdstSuperObject *hCharacter, ubiU8 ucType, ubiU8 ucIndex)
{
    tdstCollSet *p_stCollSet = M_hEngineObject(hCharacter)->h_CollSet;
    ubiU8 ePrivilege;
    tdstZoneSet *hZoneSet;
    tdstZoneSetNode *hNode;
    ubiS32 lI;

    ePrivilege = p_stCollSet != NULL ? (ubiU8)CS_fn_eGetPrivilegedActivationZone(ucType, p_stCollSet, ucIndex)
                                     : C_eZonePrivilegeNoCollSet;
    if (ePrivilege == C_eZonePrivilegedActivated) {
        tdstZdxListNode *hZdx = M_hGetZdxList(ucType, hCharacter)->hFirstElement;
        ubiS16 wI;

        for (wI = 0; wI < ucIndex; wI++)
            hZdx = hZdx->hNextBrother;
        return hZdx->hGeoObj;
    }
    if (ePrivilege != C_eZoneNotPrivileged)
        return NULL;

    p_stCollSet = M_hEngineObject(hCharacter)->h_CollSet;
    hZoneSet = p_stCollSet != NULL ? fn_hGetCurrentZoneSetOfType(ucType, p_stCollSet) : NULL;
    if (hZoneSet == NULL)
        return NULL;
    hNode = hZoneSet->hFirstElement;
    for (lI = 0; lI < hZoneSet->lNumberOfElements && ucIndex > hNode->uwZdxIndex; lI++)
        hNode = hNode->hNextBrother;
    if (lI >= hZoneSet->lNumberOfElements || ucIndex != hNode->uwZdxIndex)
        return NULL;
    {
        tdstZdxListNode *hZdx = M_hGetZdxList(ucType, hCharacter)->hFirstElement;
        ubiS16 wI;

        for (wI = 0; wI < ucIndex; wI++)
            hZdx = hZdx->hNextBrother;
        return hZdx->hGeoObj;
    }
}

/* ---- Parcours des zones actives d'un type ---- | EN: ---- Traversal of the active zones of a type ---- */

/* Parcours des zones actives quand l'ensemble de collision a des zones privilégiées : toutes les zones de la
 * liste sont passées en revue, la zone suivante de l'ensemble courant étant suivie en parallèle.
 * EN: Traversal of the active zones when the collision set has privileged zones: all the zones of the
 * list are reviewed, the next zone of the current set being followed in parallel. */
typedef struct tdstActiveZdxWalk {
    HIE_tdstSuperObject *hCharacter;
    ubiU8 ucType;
    ubiU8 bStarted;
    ubiS16 wIndex;                            /* indice de la zone examinée | EN: index of the zone examined */
    tdstZoneSetNode *hNode;                   /* prochaine zone de l'ensemble courant
                                               * EN: next zone of the current set */
    ubiU16 uwNodeIndex;                       /* son indice (0xFFFF s'il n'y en a plus)
                                               * EN: its index (0xFFFF if there are no more) */
} tdstActiveZdxWalk;

static void fn_vActiveZdxWalkStart(tdstActiveZdxWalk *p_stWalk, ubiU8 ucType, HIE_tdstSuperObject *hCharacter,
                                   tdstZoneSet *hZoneSet)
{
    p_stWalk->hCharacter = hCharacter;
    p_stWalk->ucType = ucType;
    p_stWalk->bStarted = 0;
    p_stWalk->wIndex = 0;
    p_stWalk->hNode = hZoneSet != NULL ? hZoneSet->hFirstElement : NULL;
    p_stWalk->uwNodeIndex = p_stWalk->hNode != NULL ? p_stWalk->hNode->uwZdxIndex : C_uwNoZoneIndex;
}

/* Zone active suivante (non nulle), nul à la fin. L'avance sur la zone précédente n'est faite qu'à l'appel
 * suivant, comme dans l'original (qui teste la zone avant de lire le maillon suivant).
 * EN: Next active zone (non-null), null at the end. The advance past the previous zone is made only on the next
 * call, as in the original (which tests the zone before reading the next link). */
static COL_tdstCollideObject *fn_hActiveZdxWalkNext(tdstActiveZdxWalk *p_stWalk)
{
    for (;;) {
        tdstZdxList *hList;
        tdstCollSet *p_stCollSet;
        ubiU8 ePrivilege;

        if (p_stWalk->bStarted) {
            p_stWalk->wIndex++;
            if (p_stWalk->hNode != NULL && p_stWalk->uwNodeIndex < p_stWalk->wIndex) {
                p_stWalk->hNode = p_stWalk->hNode->hNextBrother;
                p_stWalk->uwNodeIndex = p_stWalk->hNode != NULL ? p_stWalk->hNode->uwZdxIndex : C_uwNoZoneIndex;
            }
        }
        p_stWalk->bStarted = 1;

        hList = M_hGetZdxList(p_stWalk->ucType, p_stWalk->hCharacter);
        if (!(p_stWalk->wIndex < (hList != NULL ? hList->lNumberOfElements : 0)))
            return NULL;
        p_stCollSet = M_hEngineObject(p_stWalk->hCharacter)->h_CollSet;
        ePrivilege = p_stCollSet != NULL ? (ubiU8)CS_fn_eGetPrivilegedActivationZone(p_stWalk->ucType, p_stCollSet,
                                                                                      p_stWalk->wIndex)
                                         : C_eZonePrivilegeNoCollSet;
        if (ePrivilege == C_eZonePrivilegedActivated ||
            (ePrivilege == C_eZoneNotPrivileged && p_stWalk->uwNodeIndex == p_stWalk->wIndex)) {
            COL_tdstCollideObject *hGeoObj =
                fn_hGetZdxGeoObjAtIndex(p_stWalk->ucType, p_stWalk->hCharacter, (ubiU16)p_stWalk->wIndex);

            if (hGeoObj != NULL)
                return hGeoObj;
        }
    }
}

/* Ensemble de zones courant du type, et vrai si l'ensemble de collision n'a aucune zone privilégiée de ce type
 * (ou s'il n'y a pas d'ensemble de collision)
 * EN: Current zone set of the type, and true if the collision set has no privileged zone of this type
 * (or if there is no collision set) */
static tdstZoneSet *fn_hGetZoneSetAndNoPrivilege(ubiU8 ucType, HIE_tdstSuperObject *hCharacter, ubiU8 *p_bNoPrivilege)
{
    tdstCollSet *p_stCollSet = M_hEngineObject(hCharacter)->h_CollSet;
    tdstZoneSet *hZoneSet = p_stCollSet != NULL ? fn_hGetCurrentZoneSetOfType(ucType, p_stCollSet) : NULL;

    p_stCollSet = M_hEngineObject(hCharacter)->h_CollSet;
    *p_bNoPrivilege =
        p_stCollSet != NULL ? CS_fn_ulGetPrivilegedActivationZoneInCollSet(ucType, p_stCollSet) == 0 : 1;
    return hZoneSet;
}

/* Objet physique d'un canal d'animation : l'objet courant s'il y en a un, sinon l'objet initial
 * EN: Physical object of an animation channel: the current object if there is one, otherwise the initial object */
static HIE_tdstSuperObject *fn_hChannelObject(tdstAChannel *hChannel)
{
    return hChannel->hZoomSuperObject != NULL ? hChannel->hZoomSuperObject : hChannel->hSuperObject;
}

/* Variante : l'objet initial est pris pour le premier canal, et chaque fois que le canal précédent n'avait pas
 * d'objet (hPrevious nul)
 * EN: Variant: the initial object is taken for the first channel, and whenever the previous channel had no
 * object (hPrevious null) */
static HIE_tdstSuperObject *fn_hChannelObjectAfter(tdstAChannel *hChannel, HIE_tdstSuperObject *hPrevious)
{
    if (hPrevious != NULL && hChannel->hZoomSuperObject != NULL)
        return hChannel->hZoomSuperObject;
    return hChannel->hSuperObject;
}

/* ---- Zones ZDE ---- | EN: ---- ZDE zones ---- */

/* 0x1bd970 — matériau d'un élément de la zone qui porte l'identifiant de collision uwType (nul si aucun)
 * EN: material of an element of the zone that has collision identifier uwType (null if none) */
GMT_tdstGameMaterial *fn_hIsTypeExistsInGeoObj(COL_tdstCollideObject *p_stGeoObj, ubiU16 uwType)
{
    ubiS16 wNbElements = COL_xGetCollideObjectNumberOfElementsMax(p_stGeoObj);
    ubiS16 wElement;

    for (wElement = 0; wElement < wNbElements; wElement++) {
        GMT_tdstGameMaterial *hMaterial;
        ubiS16 wNb;
        ubiS16 wI;

        switch (COL_xGetElementType(p_stGeoObj, wElement)) {
        case COL_C_xElementIndexedTriangles:
            COL_vGetGameMaterialOfIndexedTriangles(p_stGeoObj, wElement, &hMaterial);
            if (GMT_fn_xMultipleTestCollideIdentifierFromGameMaterial(hMaterial, uwType))
                return hMaterial;
            break;
        case COL_C_xElementSpheres:
            wNb = (ubiS16)COL_lGetIndexedSphereNbSpheres(p_stGeoObj, wElement);
            for (wI = 0; wI < wNb; wI++) {
                hMaterial = COL_hGetGameMaterialOfIndexedSphere(p_stGeoObj, wElement, wI);
                if (GMT_fn_xMultipleTestCollideIdentifierFromGameMaterial(hMaterial, uwType))
                    return hMaterial;
            }
            break;
        case COL_C_xElementAlignedBoxes:
            wNb = (ubiS16)COL_lGetAlignedBoxNbBoxes(p_stGeoObj, wElement);
            for (wI = 0; wI < wNb; wI++) {
                hMaterial = COL_hGetGameMaterialOfIndexedAlignedBox(p_stGeoObj, wElement, wI);
                if (GMT_fn_xMultipleTestCollideIdentifierFromGameMaterial(hMaterial, uwType))
                    return hMaterial;
            }
            break;
        }
    }
    return NULL;
}

/* Contact de la zone p_stZde (matrice p_stMatrix) avec la zone hGeoObj (matrice p_stGeoMatrix), restreint à
 * l'identifiant de collision uwType s'il est non nul
 * EN: Contact of zone p_stZde (matrix p_stMatrix) with zone hGeoObj (matrix p_stGeoMatrix), restricted to
 * collision identifier uwType if nonzero */
static ubiU8 fn_bZdeClash(COL_tdstCollideObject *p_stZde, MAT_tdstTransformation *p_stMatrix,
                          COL_tdstCollideObject *hGeoObj, MAT_tdstTransformation *p_stGeoMatrix, ubiU16 uwType,
                          GMT_tdstGameMaterial **p_hMaterial1, GMT_tdstGameMaterial **p_hMaterial2)
{
    if (uwType != 0 && fn_hIsTypeExistsInGeoObj(hGeoObj, uwType) == NULL)
        return 0;
    if (!INT_fn_bDetectIntersectGeomObjWithGeomObj(p_stZde, p_stMatrix, hGeoObj, p_stGeoMatrix, p_hMaterial1,
                                                   p_hMaterial2))
        return 0;
    return uwType == 0 || GMT_fn_xMultipleTestCollideIdentifierFromGameMaterial(*p_hMaterial2, uwType);
}

/* 0x1bc9c0 — la zone touche-t-elle une zone ZDE active du personnage (ou des objets de ses canaux) ?
 * EN: does the zone touch an active ZDE zone of the character (or of the objects of its channels)? */
ubiU8 fn_bIsThisZdeInClashWithCharacterZdeOfTypes(COL_tdstCollideObject *p_stZde, MAT_tdstTransformation *p_stMatrix,
                                                  HIE_tdstSuperObject *hCharacter, ubiU16 uwType)
{
    GMT_tdstGameMaterial *hMaterial1 = NULL;
    GMT_tdstGameMaterial *hMaterial2 = NULL;
    MAT_tdstTransformation *p_stCharMatrix;
    tdstZoneSet *hZoneSet;
    tdstObjectsTablesList *hTable;
    tdstAChannel *hChannel;
    ubiU8 bNoPrivilege;

    if (!(M_hStdGame(hCharacter)->ucMiscFlags & C_ucMiscFlag_ZdeInClashTest))
        return 0;

    hZoneSet = fn_hGetZoneSetAndNoPrivilege(C_ucType_Zde, hCharacter, &bNoPrivilege);
    if (bNoPrivilege) {
        tdstZoneSetNode *hNode;

        if (hZoneSet != NULL) {
            for (hNode = hZoneSet->hFirstElement; hNode != NULL; hNode = hNode->hNextBrother) {
                COL_tdstCollideObject *hGeoObj =
                    fn_hGetZdxGeoObjAtIndex(C_ucType_Zde, hCharacter, hNode->uwZdxIndex);

                if (hGeoObj == NULL)
                    continue;
                p_stCharMatrix = (MAT_tdstTransformation *)hCharacter->hGlobalMatrix;
                if (fn_bZdeClash(p_stZde, p_stMatrix, hGeoObj, p_stCharMatrix, uwType, &hMaterial1, &hMaterial2))
                    return 1;
            }
        }
    } else {
        tdstActiveZdxWalk stWalk;
        COL_tdstCollideObject *hGeoObj;

        fn_vActiveZdxWalkStart(&stWalk, C_ucType_Zde, hCharacter, hZoneSet);
        while ((hGeoObj = fn_hActiveZdxWalkNext(&stWalk)) != NULL) {
            p_stCharMatrix = (MAT_tdstTransformation *)hCharacter->hGlobalMatrix;
            if (fn_bZdeClash(p_stZde, p_stMatrix, hGeoObj, p_stCharMatrix, uwType, &hMaterial1, &hMaterial2))
                return 1;
        }
    }

    hTable = M_hEngineObject(hCharacter)->h_3dData->h_CurrentObjectsTable;
    if (hTable == NULL || !fn_bObjectTableHasZde(hTable))
        return 0;
    for (hChannel = M_hEngineObject(hCharacter)->h_3dData->hFirstActiveChannel; hChannel != NULL;
         hChannel = hChannel->hNextActiveChannel) {
        HIE_tdstSuperObject *hObject = fn_hChannelObject(hChannel);
        void *hCollSet;
        COL_tdstCollideObject *hGeoObj;

        if (!(hObject->ulTypeOfLinkedObject & C_ulPhysicalObjectTypes))
            continue;
        hCollSet = PO_fn_hGetCollideSet(hObject->hLinkedObject);
        if (hCollSet == NULL)
            continue;
        hGeoObj = PCS_fn_hGetZdeGeoObjOfPhysicalCollSet(hCollSet);
        if (hGeoObj == NULL)
            continue;
        if (fn_bZdeClash(p_stZde, p_stMatrix, hGeoObj, (MAT_tdstTransformation *)hObject->hGlobalMatrix, uwType,
                         &hMaterial1, &hMaterial2))
            return 1;
    }
    return 0;
}

/* 0x1bc080 — une zone ZDE du premier personnage portant l'identifiant uwType1 touche-t-elle une zone ZDE du
 * second portant uwType2 ?
 * EN: does a ZDE zone of the first character with identifier uwType1 touch a ZDE zone of the
 * second with uwType2? */
ubiU8 fn_bThisTypeFromOneVsThisTypeFromTwo(HIE_tdstSuperObject *hCharacter1, ubiU16 uwType1,
                                           HIE_tdstSuperObject *hCharacter2, ubiU16 uwType2)
{
    tdstZoneSet *hZoneSet;
    tdstAChannel *hChannel;
    HIE_tdstSuperObject *hObject = NULL;
    ubiU8 bNoPrivilege;

    hZoneSet = fn_hGetZoneSetAndNoPrivilege(C_ucType_Zde, hCharacter1, &bNoPrivilege);
    if (bNoPrivilege) {
        tdstZoneSetNode *hNode;

        if (hZoneSet != NULL) {
            for (hNode = hZoneSet->hFirstElement; hNode != NULL; hNode = hNode->hNextBrother) {
                COL_tdstCollideObject *hGeoObj =
                    fn_hGetZdxGeoObjAtIndex(C_ucType_Zde, hCharacter1, hNode->uwZdxIndex);

                if (hGeoObj != NULL && fn_hIsTypeExistsInGeoObj(hGeoObj, uwType1) != NULL &&
                    fn_bIsThisZdeInClashWithCharacterZdeOfTypes(
                        hGeoObj, (MAT_tdstTransformation *)hCharacter1->hGlobalMatrix, hCharacter2, uwType2))
                    return 1;
            }
        }
    } else {
        tdstActiveZdxWalk stWalk;
        COL_tdstCollideObject *hGeoObj;

        fn_vActiveZdxWalkStart(&stWalk, C_ucType_Zde, hCharacter1, hZoneSet);
        while ((hGeoObj = fn_hActiveZdxWalkNext(&stWalk)) != NULL)
            if (fn_hIsTypeExistsInGeoObj(hGeoObj, uwType1) != NULL &&
                fn_bIsThisZdeInClashWithCharacterZdeOfTypes(
                    hGeoObj, (MAT_tdstTransformation *)hCharacter1->hGlobalMatrix, hCharacter2, uwType2))
                return 1;
    }

    for (hChannel = M_hEngineObject(hCharacter1)->h_3dData->hFirstActiveChannel; hChannel != NULL;
         hChannel = hChannel->hNextActiveChannel) {
        void *hCollSet;
        COL_tdstCollideObject *hGeoObj;

        hObject = fn_hChannelObjectAfter(hChannel, hObject);
        if (!(hObject->ulTypeOfLinkedObject & C_ulPhysicalObjectTypes))
            continue;
        hCollSet = PO_fn_hGetCollideSet(hObject->hLinkedObject);
        if (hCollSet == NULL)
            continue;
        hGeoObj = PCS_fn_hGetZdeGeoObjOfPhysicalCollSet(hCollSet);
        if (hGeoObj == NULL)
            continue;
        if (fn_hIsTypeExistsInGeoObj(hGeoObj, uwType1) != NULL &&
            fn_bIsThisZdeInClashWithCharacterZdeOfTypes(hGeoObj, (MAT_tdstTransformation *)hObject->hGlobalMatrix,
                                                        hCharacter2, uwType2))
            return 1;
    }
    return 0;
}

/* 0x1bc600 — contact entre une zone ZDE précise de chacun des deux personnages
 * EN: contact between a specific ZDE zone of each of the two characters */
ubiU8 fn_bThisZdeFromOneVsThisZdeFromTwo(HIE_tdstSuperObject *hCharacter1, ubiU8 ucZdx1, ubiU8 ucParam1,
                                         HIE_tdstSuperObject *hCharacter2, ubiU8 ucZdx2, ubiU8 ucParam2)
{
    MAT_tdstTransformation *p_stMatrix1;
    MAT_tdstTransformation *p_stMatrix2;
    GMT_tdstGameMaterial *hMaterial1;
    GMT_tdstGameMaterial *hMaterial2;
    COL_tdstCollideObject *hGeoObj1 =
        ZDX_fn_hGetGeoObjOfTypeAndMatrixFromZdxInfos(hCharacter1, C_ucType_Zde, ucZdx1, ucParam1, &p_stMatrix1);
    COL_tdstCollideObject *hGeoObj2 =
        ZDX_fn_hGetGeoObjOfTypeAndMatrixFromZdxInfos(hCharacter2, C_ucType_Zde, ucZdx2, ucParam2, &p_stMatrix2);

    if (hGeoObj1 == NULL || hGeoObj2 == NULL)
        return 0;
    return INT_fn_bDetectIntersectGeomObjWithGeomObj(hGeoObj1, p_stMatrix1, hGeoObj2, p_stMatrix2, &hMaterial1,
                                                     &hMaterial2) != 0;
}

/* 0x1bc730 — contact entre une zone ZDE précise du premier personnage et les zones ZDE du second
 * EN: contact between a specific ZDE zone of the first character and the ZDE zones of the second */
ubiU8 fn_bThisZdeFromOneVsAllZdeFromTwo(HIE_tdstSuperObject *hCharacter1, ubiU8 ucZdx1, ubiU8 ucParam1,
                                        HIE_tdstSuperObject *hCharacter2, ubiU16 uwType)
{
    MAT_tdstTransformation *p_stMatrix;
    COL_tdstCollideObject *hGeoObj =
        ZDX_fn_hGetGeoObjOfTypeAndMatrixFromZdxInfos(hCharacter1, C_ucType_Zde, ucZdx1, ucParam1, &p_stMatrix);

    if (hGeoObj == NULL)
        return 0;
    return fn_bIsThisZdeInClashWithCharacterZdeOfTypes(hGeoObj, p_stMatrix, hCharacter2, uwType);
}

/* Personnage candidat aux contacts ZDE de hCharacter : zones testables ; un projectile ne touche pas un
 * personnage qui ignore les projectiles, et réciproquement
 * EN: Candidate character for the ZDE contacts of hCharacter: testable zones; a projectile does not touch a
 * character that ignores projectiles, and vice versa */
static ubiU8 fn_bZdeCandidate(HIE_tdstSuperObject *hOther, ubiU32 ulProjectile, ubiU8 bNoZdeWithProjectile)
{
    tdstEngineObject *p_stOther = M_hEngineObject(hOther);

    if (!(p_stOther->h_StandardGame->ucMiscFlags & C_ucMiscFlag_ZdeInClashTest))
        return 0;
    if (ulProjectile != 0 && p_stOther->h_CollSet != NULL &&
        fn_bCollSetGetCharacterNoCollisionZdeWithProjectile(p_stOther->h_CollSet))
        return 0;
    if (bNoZdeWithProjectile && (M_hStdGame(hOther)->ulCustomBits & C_ulCustomBit_Projectile))
        return 0;
    return 1;
}

/* 0x1bcfa0 — range dans a_hList (jusqu'à lMax) les personnages du secteur courant et des secteurs en
 * interaction de collision dont une zone ZDE touche la zone donnée
 * EN: stores in a_hList (up to lMax) the characters of the current sector and of the sectors in
 * collision interaction of which a ZDE zone touches the given zone */
void fn_vGetAllCharacterInContactWithThisGeoObj(HIE_tdstSuperObject *hCharacter, COL_tdstCollideObject *p_stGeoObj,
                                                MAT_tdstTransformation *p_stMatrix, HIE_tdstSuperObject **a_hList,
                                                ubiU16 uwType, ubiS32 lMax, ubiS32 *p_lCount)
{
    tdstEngineObject *p_stObject = M_hEngineObject(hCharacter);
    ubiU32 ulProjectile = p_stObject->h_StandardGame->ulCustomBits & C_ulCustomBit_Projectile;
    ubiU8 bNoZdeWithProjectile = fn_bCollSetGetCharacterNoCollisionZdeWithProjectile(p_stObject->h_CollSet);
    SECT_tdstListOfSOCharacters *hNode;
    SECT_tdstSector *p_stSector;
    struct tdstSectorInteraction { HIE_tdstSuperObject *hSector; struct tdstSectorInteraction *hNext; } *hInter;
    ubiU32 ulNbSectors;

    p_stSector = SECT_M_Sector(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hCharacter)->h_SectInfo));
    for (hNode = p_stSector->stListOfCharacters.hFirstElement; hNode != NULL; hNode = hNode->hNextBrother) {
        HIE_tdstSuperObject *hOther;

        if (*p_lCount >= lMax)
            return;
        hOther = hNode->hPointerOfCharacter;
        if (hOther == hCharacter || !fn_bZdeCandidate(hOther, ulProjectile, bNoZdeWithProjectile))
            continue;
        if (fn_bIsThisZdeInClashWithCharacterZdeOfTypes(p_stGeoObj, p_stMatrix, hOther, uwType))
            a_hList[(*p_lCount)++] = hOther;
    }
    if (*p_lCount >= lMax)
        return;

    p_stSector = SECT_M_Sector(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hCharacter)->h_SectInfo));
    ulNbSectors = (ubiU32)p_stSector->stCollisionInteractions.lNumberOfElements;
    p_stSector = SECT_M_Sector(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hCharacter)->h_SectInfo));
    hInter = (struct tdstSectorInteraction *)p_stSector->stCollisionInteractions.hFirstElement;
    for (; ulNbSectors != 0; hInter = hInter->hNext, ulNbSectors--) {
        for (hNode = SECT_M_Sector(hInter->hSector)->stListOfCharacters.hFirstElement; hNode != NULL;
             hNode = hNode->hNextBrother) {
            HIE_tdstSuperObject *hOther;

            if (*p_lCount >= lMax)
                return;
            hOther = hNode->hPointerOfCharacter;
            if (!fn_bZdeCandidate(hOther, ulProjectile, bNoZdeWithProjectile))
                continue;
            if (fn_bIsThisZdeInClashWithCharacterZdeOfTypes(p_stGeoObj, p_stMatrix, hOther, uwType))
                a_hList[(*p_lCount)++] = hOther;
        }
    }
}

/* Objet physique du canal ucChannel s'il s'agit d'un objet physique (l'objet initial d'abord, sinon l'objet
 * courant)
 * EN: Physical object of channel ucChannel if it is a physical object (the initial object first, otherwise the
 * current object) */
static HIE_tdstSuperObject *fn_hGetChannelPhysicalObject(HIE_tdstSuperObject *hCharacter, ubiU8 ucChannel)
{
    tdstAChannel *a_stChannels = M_hEngineObject(hCharacter)->h_3dData->hArrayOfChannels;
    HIE_tdstSuperObject *hObject;

    hObject = a_stChannels != NULL ? a_stChannels[ucChannel].hSuperObject : NULL;
    if (hObject != NULL && hObject->ulTypeOfLinkedObject == HIE_C_ulPhysicalObject)
        return hObject;
    hObject = a_stChannels != NULL ? a_stChannels[ucChannel].hZoomSuperObject : NULL;
    if (hObject != NULL && hObject->ulTypeOfLinkedObject == HIE_C_ulPhysicalObject)
        return hObject;
    return NULL;
}

/* 0x1bce30 — personnages touchés par la zone ZDE de l'objet du canal ucChannel
 * EN: characters touched by the ZDE zone of the object of channel ucChannel */
void fn_vGetAllCharactersInContactWithThisModuleZde(HIE_tdstSuperObject *hCharacter, ubiU8 ucChannel,
                                                    HIE_tdstSuperObject **a_hList, ubiU16 uwType, ubiS32 lMax,
                                                    ubiS32 *p_lCount)
{
    HIE_tdstSuperObject *hObject = fn_hGetChannelPhysicalObject(hCharacter, ucChannel);
    void *hCollSet;
    COL_tdstCollideObject *hGeoObj;

    if (hObject == NULL)
        return;
    hCollSet = PO_fn_hGetCollideSet(hObject->hLinkedObject);
    if (hCollSet == NULL)
        return;
    hGeoObj = PCS_fn_hGetZdeGeoObjOfPhysicalCollSet(hCollSet);
    if (hGeoObj == NULL)
        return;
    fn_vGetAllCharacterInContactWithThisGeoObj(hCharacter, hGeoObj, (MAT_tdstTransformation *)hObject->hGlobalMatrix,
                                               a_hList, uwType, lMax, p_lCount);
}

/* 0x1bd270 — personnages touchés par une zone ZDE du personnage (bModule : zone de l'objet du canal ucZde,
 * sinon zone ZDE numéro ucZde, à partir de 1) ; *p_uwNb : capacité de la liste en entrée, nombre trouvé en
 * sortie
 * EN: characters touched by a ZDE zone of the character (bModule: zone of the object of channel ucZde,
 * otherwise ZDE zone number ucZde, starting at 1); *p_uwNb: capacity of the list on input, number found on
 * output */
void fn_vGetAllCharactersInContactWithThisZde(HIE_tdstSuperObject *hCharacter, ubiU8 bModule, ubiU8 ucZde,
                                              HIE_tdstSuperObject **a_hList, ubiU16 *p_uwNb, ubiU16 uwType)
{
    ubiS32 lMax = *p_uwNb;
    ubiS32 lCount = 0;

    if (bModule) {
        fn_vGetAllCharactersInContactWithThisModuleZde(hCharacter, ucZde, a_hList, uwType, lMax, &lCount);
    } else {
        COL_tdstCollideObject *hGeoObj = fn_hIsThisZoneActive(hCharacter, C_ucType_Zde, (ubiU8)(ucZde - 1));

        if (hGeoObj != NULL)
            fn_vGetAllCharacterInContactWithThisGeoObj(hCharacter, hGeoObj,
                                                       (MAT_tdstTransformation *)hCharacter->hGlobalMatrix, a_hList,
                                                       uwType, lMax, &lCount);
    }
    *p_uwNb = (ubiU16)lCount;
}

/* 0x1bc410 — personnages (secteur courant et secteurs en interaction de collision) dont une zone ZDE de type
 * uwType2 touche une zone ZDE de type uwType1 du personnage ; *p_uwNb : capacité en entrée, nombre en sortie
 * EN: characters (current sector and sectors in collision interaction) of which a ZDE zone of type
 * uwType2 touches a ZDE zone of type uwType1 of the character; *p_uwNb: capacity on input, number on output */
void fn_vThisTypeVsThisType(HIE_tdstSuperObject *hCharacter, ubiU16 uwType1, ubiU16 uwType2,
                            HIE_tdstSuperObject **a_hList, ubiU16 *p_uwNb)
{
    ubiU16 uwMax = *p_uwNb;
    ubiU16 uwCount = 0;
    SECT_tdstListOfSOCharacters *hNode;
    SECT_tdstSector *p_stSector;
    struct tdstSectorInteraction { HIE_tdstSuperObject *hSector; struct tdstSectorInteraction *hNext; } *hInter;
    ubiU32 ulNbSectors;

    p_stSector = SECT_M_Sector(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hCharacter)->h_SectInfo));
    for (hNode = p_stSector->stListOfCharacters.hFirstElement; hNode != NULL; hNode = hNode->hNextBrother) {
        HIE_tdstSuperObject *hOther = hNode->hPointerOfCharacter;

        if (hOther == hCharacter || !(M_hStdGame(hOther)->ucMiscFlags & C_ucMiscFlag_ZdeInClashTest))
            continue;
        if (uwCount >= uwMax) {
            *p_uwNb = uwMax;
            return;
        }
        if (fn_bThisTypeFromOneVsThisTypeFromTwo(hCharacter, uwType1, hOther, uwType2))
            a_hList[uwCount++] = hOther;
    }

    p_stSector = SECT_M_Sector(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hCharacter)->h_SectInfo));
    ulNbSectors = (ubiU32)p_stSector->stCollisionInteractions.lNumberOfElements;
    p_stSector = SECT_M_Sector(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hCharacter)->h_SectInfo));
    hInter = (struct tdstSectorInteraction *)p_stSector->stCollisionInteractions.hFirstElement;
    for (; ulNbSectors != 0; hInter = hInter->hNext, ulNbSectors--) {
        for (hNode = SECT_M_Sector(hInter->hSector)->stListOfCharacters.hFirstElement; hNode != NULL;
             hNode = hNode->hNextBrother) {
            HIE_tdstSuperObject *hOther;

            if (uwCount >= uwMax) {
                *p_uwNb = uwMax;
                return;
            }
            hOther = hNode->hPointerOfCharacter;
            if (!(M_hStdGame(hOther)->ucMiscFlags & C_ucMiscFlag_ZdeInClashTest))
                continue;
            if (fn_bThisTypeFromOneVsThisTypeFromTwo(hCharacter, uwType1, hOther, uwType2))
                a_hList[uwCount++] = hOther;
        }
    }
    *p_uwNb = uwCount;
}

/* ---- Zones ZDD (détection) ---- | EN: ---- ZDD zones (detection) ---- */

/* Le point d'origine de hOther est-il dans la zone (de matrice p_stMatrix) ? (faux si hOther n'est pas
 * détectable)
 * EN: Is the origin point of hOther in the zone (of matrix p_stMatrix)? (false if hOther is not
 * detectable) */
static ubiU8 fn_bIsCharacterInZone(HIE_tdstSuperObject *hOther, COL_tdstCollideObject *p_stGeoObj,
                                   MAT_tdstTransformation *p_stMatrix)
{
    MAT_tdstTransformation stInverse;
    MTH3D_tdstVector stPoint;
    MAT_tdstTransformation *p_stOtherMatrix;

    if (!(M_hStdGame(hOther)->ucMiscFlags & C_ucMiscFlag_ZdeInClashTest))
        return 0;
    MAT_fn_vInvert(&stInverse, p_stMatrix);
    p_stOtherMatrix = (MAT_tdstTransformation *)hOther->hGlobalMatrix;
    MAT_fn_vApplyOnVertex(&stPoint, &stInverse, (MTH3D_tdstVector *)&p_stOtherMatrix->stTransformMatrix.stCol_3);
    return INT_fn_bGetInclusionPointInCollideObject(&stPoint, p_stGeoObj);
}

/* 0x1bbf60 — le second personnage est-il dans la zone ZDD donnée du premier ?
 * EN: is the second character in the given ZDD zone of the first? */
ubiU8 fn_bIsCharacterTWODetectedByThisZddOfCharacterOne(HIE_tdstSuperObject *hCharacter1, ubiU8 ucZdx, ubiU8 ucParam,
                                                         HIE_tdstSuperObject *hCharacter2)
{
    MAT_tdstTransformation *p_stMatrix;
    COL_tdstCollideObject *hGeoObj =
        ZDX_fn_hGetGeoObjOfTypeAndMatrixFromZdxInfos(hCharacter1, C_ucType_Zdd, ucZdx, ucParam, &p_stMatrix);

    if (hGeoObj == NULL)
        return 0;
    return fn_bIsCharacterInZone(hCharacter2, hGeoObj, p_stMatrix);
}

/* 0x1bbc60 — le second personnage est-il dans une zone ZDD active du premier (ou de ses canaux) ?
 * EN: is the second character in an active ZDD zone of the first (or of its channels)? */
ubiU8 fn_bIsCharacterTWODetectedByCharacterOne(HIE_tdstSuperObject *hCharacter1, HIE_tdstSuperObject *hCharacter2)
{
    tdstCollSet *p_stCollSet = M_hEngineObject(hCharacter1)->h_CollSet;
    tdstZoneSet *hZoneSet = p_stCollSet != NULL ? fn_hGetCurrentZoneSetOfType(C_ucType_Zdd, p_stCollSet) : NULL;
    tdstActiveZdxWalk stWalk;
    COL_tdstCollideObject *hGeoObj;
    tdstAChannel *hChannel;
    HIE_tdstSuperObject *hObject = NULL;

    fn_vActiveZdxWalkStart(&stWalk, C_ucType_Zdd, hCharacter1, hZoneSet);
    while ((hGeoObj = fn_hActiveZdxWalkNext(&stWalk)) != NULL)
        if (fn_bIsCharacterInZone(hCharacter2, hGeoObj, (MAT_tdstTransformation *)hCharacter1->hGlobalMatrix))
            return 1;

    for (hChannel = M_hEngineObject(hCharacter1)->h_3dData->hFirstActiveChannel; hChannel != NULL;
         hChannel = hChannel->hNextActiveChannel) {
        void *hCollSet;

        hObject = fn_hChannelObjectAfter(hChannel, hObject);
        if (!(hObject->ulTypeOfLinkedObject & C_ulPhysicalObjectTypes))
            continue;
        hCollSet = PO_fn_hGetCollideSet(hObject->hLinkedObject);
        if (hCollSet == NULL)
            continue;
        hGeoObj = PCS_fn_hGetZddGeoObjOfPhysicalCollSet(hCollSet);
        if (hGeoObj == NULL)
            continue;
        if (fn_bIsCharacterInZone(hCharacter2, hGeoObj, (MAT_tdstTransformation *)hObject->hGlobalMatrix))
            return 1;
    }
    return 0;
}

/* 0x1bb9d0 — range dans a_hList (jusqu'à lMax) les personnages du secteur courant et des secteurs en
 * interaction d'activité dont l'origine est dans la zone
 * EN: stores in a_hList (up to lMax) the characters of the current sector and of the sectors in
 * activity interaction whose origin is in the zone */
void fn_vDetectAllObjectsInThisModule(HIE_tdstSuperObject *hCharacter, COL_tdstCollideObject *p_stGeoObj,
                                      MAT_tdstTransformation *p_stMatrix, HIE_tdstSuperObject **a_hList, ubiS32 lMax,
                                      ubiS32 *p_lCount)
{
    SECT_tdstListOfSOCharacters *hNode;
    SECT_tdstSector *p_stSector;
    struct tdstSectorInteraction { HIE_tdstSuperObject *hSector; struct tdstSectorInteraction *hNext; } *hInter;
    ubiS32 lNbSectors;

    p_stSector = SECT_M_Sector(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hCharacter)->h_SectInfo));
    for (hNode = p_stSector->stListOfCharacters.hFirstElement; hNode != NULL; hNode = hNode->hNextBrother) {
        HIE_tdstSuperObject *hOther = hNode->hPointerOfCharacter;

        if (hOther == hCharacter || !(M_hStdGame(hOther)->ucMiscFlags & C_ucMiscFlag_ZdeInClashTest))
            continue;
        if (!fn_bIsCharacterInZone(hOther, p_stGeoObj, p_stMatrix))
            continue;
        if (*p_lCount >= lMax)
            return;
        a_hList[(*p_lCount)++] = hOther;
    }
    if (*p_lCount >= lMax)
        return;

    p_stSector = SECT_M_Sector(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hCharacter)->h_SectInfo));
    lNbSectors = p_stSector->stActivityInteractions.lNumberOfElements;
    p_stSector = SECT_M_Sector(fn_h_SectInfoGetCurrentSector(M_hEngineObject(hCharacter)->h_SectInfo));
    hInter = (struct tdstSectorInteraction *)p_stSector->stActivityInteractions.hFirstElement;
    for (; lNbSectors > 0; hInter = hInter->hNext, lNbSectors--) {
        if (*p_lCount >= lMax)
            return;
        for (hNode = SECT_M_Sector(hInter->hSector)->stListOfCharacters.hFirstElement; hNode != NULL;
             hNode = hNode->hNextBrother) {
            HIE_tdstSuperObject *hOther = hNode->hPointerOfCharacter;

            if (!(M_hStdGame(hOther)->ucMiscFlags & C_ucMiscFlag_ZdeInClashTest))
                continue;
            if (!fn_bIsCharacterInZone(hOther, p_stGeoObj, p_stMatrix))
                continue;
            if (*p_lCount >= lMax)
                break;
            a_hList[(*p_lCount)++] = hOther;
        }
    }
}

/* 0x1bb850 — personnages détectés par une zone ZDD du personnage (bModule : zone de l'objet du canal ucZdd,
 * sinon zone ZDD numéro ucZdd, à partir de 1) ; *p_uwNb : capacité en entrée, nombre en sortie
 * EN: characters detected by a ZDD zone of the character (bModule: zone of the object of channel ucZdd,
 * otherwise ZDD zone number ucZdd, starting at 1); *p_uwNb: capacity on input, number on output */
void fn_vGetAllObjectsInZdd(HIE_tdstSuperObject *hCharacter, ubiU8 bModule, ubiU8 ucZdd,
                            HIE_tdstSuperObject **a_hList, ubiU16 *p_uwNb)
{
    ubiS32 lMax = *p_uwNb;
    ubiS32 lCount = 0;

    if (bModule) {
        tdstAChannel *a_stChannels = M_hEngineObject(hCharacter)->h_3dData->hArrayOfChannels;
        HIE_tdstSuperObject *hModule = a_stChannels != NULL ? a_stChannels[ucZdd].hSuperObject : NULL;
        HIE_tdstSuperObject *hObject = hModule;
        COL_tdstCollideObject *hGeoObj;

        if (hModule == NULL)
            goto end;
        if (hModule->ulTypeOfLinkedObject != HIE_C_ulPhysicalObject) {
            /* indice 16 bits (ucZdd + 0x8000) tel que l'original le calcule
             * EN: 16-bit index (ucZdd + 0x8000) as the original computes it */
            hObject = a_stChannels != NULL ? a_stChannels[(ubiU16)(ucZdd + 0x8000)].hSuperObject : NULL;
            if (hObject == NULL)
                goto end;
        }
        hGeoObj = PCS_fn_hGetZddGeoObjOfPhysicalCollSet(PO_fn_hGetCollideSet(hObject->hLinkedObject));
        if (hGeoObj != NULL)
            fn_vDetectAllObjectsInThisModule(hCharacter, hGeoObj, (MAT_tdstTransformation *)hModule->hGlobalMatrix,
                                             a_hList, lMax, &lCount);
    } else {
        COL_tdstCollideObject *hGeoObj = fn_hIsThisZoneActive(hCharacter, C_ucType_Zdd, (ubiU8)(ucZdd - 1));

        if (hGeoObj != NULL)
            fn_vDetectAllObjectsInThisModule(hCharacter, hGeoObj, (MAT_tdstTransformation *)hCharacter->hGlobalMatrix,
                                             a_hList, lMax, &lCount);
    }
end:
    *p_uwNb = (ubiU16)lCount;
}

/* ---- Objets réunissant plusieurs zones ---- | EN: ---- Objects gathering several zones ---- */

/* 0x1bb750 — réunit les zones du type dans l'objet statique de travail
 * EN: gathers the zones of the type into the static work object */
COL_tdstCollideObject *fn_hStaticMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hCharacter)
{
    return fn_hMakeOneObjectFromManyOthers(ucType, hCharacter, GAM_g_hStaticZdxObject);
}

/* 0x1bb7d0 — réunit les zones du type dans l'objet de travail
 * EN: gathers the zones of the type into the work object */
COL_tdstCollideObject *fn_hMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hCharacter)
{
    return fn_hMakeOneObjectFromManyOthers(ucType, hCharacter, GAM_g_hZdxObject);
}

#define C_xZdxObjectNbPoints 30
#define C_xZdxObjectNbElements 4
#define C_xZdxObjectNbSpheres 10
#define C_xZdxObjectNbBoxes 10

/* Crée un objet de collision de travail : 30 points, un élément de 10 sphères et un de 10 boîtes
 * EN: Creates a collision work object: 30 points, one element of 10 spheres and one of 10 boxes */
static void fn_vCreateZdxWorkObject(COL_tdstCollideObject **p_hObject)
{
    ubiS16 xElement;

    COL_vCreateCollideObject(p_hObject, C_xZdxObjectNbPoints, C_xZdxObjectNbElements);
    COL_vCreateElementSpheres(*p_hObject, &xElement, C_xZdxObjectNbSpheres);
    COL_vCreateElementAlignedBoxes(*p_hObject, &xElement, C_xZdxObjectNbBoxes);
    COL_vEndModifyObject(*p_hObject);
}

/* 0x1bb3a0 — crée les deux objets de travail qui réunissent des zones
 * EN: creates the two work objects that gather zones */
void fn_vFirstTimeInitCollisionGeometricObject(void)
{
    fn_vCreateZdxWorkObject(&GAM_g_hZdxObject);
    fn_vCreateZdxWorkObject(&GAM_g_hStaticZdxObject);
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
COL_tdstCollideObject *GAM_g_hStaticZdxObject;   /* données+0x278be0 */
COL_tdstCollideObject *GAM_g_hZdxObject;   /* données+0x278be4 */
#endif /* R3_NATIVE */
