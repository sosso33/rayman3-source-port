/*
 * int_pick_v7.c — intersection d'un segment avec une hiérarchie de super-objets (« picking » avec repositionnement
 * dans le repère de chaque objet), code+0x1d1390. Variables de travail statiques de l'original : globales.
 * EN: int_pick_v7.c — intersection of a segment with a hierarchy of superobjects ("picking" with repositioning
 * into each object's frame), code+0x1d1390. Static work variables of the original: globals.
 */
#include "../platform/r3_port.h"
#include "../mat/mat.h"
#include "../hie/hie.h"
#include "../pic/pic.h" /* (int.h et col.h ne s'incluent pas avec pic.h : prototypes différents)
                         * EN: (int.h and col.h are not included with pic.h: different prototypes) */

typedef struct COL_tdstParallelBox COL_tdstParallelBox;
typedef struct COL_tdstBoundingSphere COL_tdstBoundingSphere;

/* Résultat de la prise (HIE_tdstPickInfo de l'original). Vue complète de la partie lue ici ; src/hie/hie_int.h en
 * donne une vue partielle (mêmes décalages : hSuperObject, hCollideObject, stPicked.a_stData[0] = stContact,
 * xElement, xFace) qui devrait être complétée avec celle-ci.
 * EN: Pick result (HIE_tdstPickInfo of the original). Full view of the part read here; src/hie/hie_int.h gives
 * a partial view of it (same offsets: hSuperObject, hCollideObject, stPicked.a_stData[0] = stContact,
 * xElement, xFace) which should be completed with this one. */
typedef struct INT_tdstPickInfo {
    HIE_tdstSuperObject *hSuperObject;           /* +0x00 objet touché | EN: +0x00 touched object */
    ubiU32 ulUnknown04;                          /* +0x04 mis à 0 | EN: +0x04 set to 0 */
    struct COL_tdstCollideObject *hCollideObject; /* +0x08 son objet de collision | EN: +0x08 its collision object */
    PIC_tdstPickedObject stPicked;               /* +0x0c points touchés (repère monde)
                                                  * EN: +0x0c touched points (world frame) */
} INT_tdstPickInfo;
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
_Static_assert(sizeof(INT_tdstPickInfo) == 0x5c, "INT_tdstPickInfo");
#endif

/* Statiques de l'original | EN: Statics of the original */
extern ubiU8 HIE_g_ucPickNotPickable;                 /* non nul : objets « non sélectionnables » testés aussi
                                                       * EN: non-zero: "non-selectable" objects tested too */
extern ubiU32 HIE_g_ulPickIgnoredFlags;
extern ubiU32 HIE_g_ulPickType;
extern ubiU8 HIE_g_bPickVolumeHit;
extern ubiU8 HIE_g_ucPickIsBox;
extern struct COL_tdstCollideObject *HIE_g_hPickCollideObject;
extern COL_tdstParallelBox *HIE_g_p_stPickBox;
extern COL_tdstBoundingSphere *HIE_g_p_stPickSphere;
extern PIC_tdstPickedObject HIE_g_stPickPicked;
extern MAT_tdstTransformation HIE_g_stPickInvMatrix;
extern MTH3D_tdstVector HIE_g_stPickLocalDirection;
extern MTH3D_tdstVector HIE_g_stPickLocalPoint;
extern MTH3D_tdstVector HIE_g_stPickBoxMax;
extern MTH3D_tdstVector HIE_g_stPickBoxMin;

ubiU32 fn_ulStandardGameGetCustomBitsSO(HIE_tdstSuperObject *hSO);
MTH3D_tdstVector *COL_fn_pGetMinPointOfParallelBox(COL_tdstParallelBox *p_stBox);
MTH3D_tdstVector *COL_fn_pGetMaxPointOfParallelBox(COL_tdstParallelBox *p_stBox);
MTH3D_tdstVector *COL_fn_pGetCenterPointOfBoundingSphere(COL_tdstBoundingSphere *p_stSphere);
MTH_tdxReal COL_fn_xGetRadiusOfBoundingSphere(COL_tdstBoundingSphere *p_stSphere);
ubiU8 INT_fn_bDetectIntersectSegmentWithSphere(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                               MTH3D_tdstVector *p_stCenter, MTH_tdxReal xRadius);
ubiU8 INT_fn_bDetectIntersectSegmentWithBox(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                           MTH3D_tdstVector *p_stMin, MTH3D_tdstVector *p_stMax, MTH_tdxReal *p_xT);
void *PO_fn_hGetCollideSet(void *hPO);
void *IPO_fn_hGetPhysicalObject(void *hIPO);
struct COL_tdstCollideObject *PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(void *hCollSet);
struct COL_tdstCollideObject *fn_hMakeOneObjectFromManyZdx(ubiU8 ucType, HIE_tdstSuperObject *hCharacter);

#define INT_C_ulSOFlagNotPickable 0x00000001u      /* HIE_C_Flag_NotPickable */
#define INT_C_ulSOFlagTranslationOnly 0x00000004u  /* matrice globale réduite à une translation (supposé)
                                                    * EN: global matrix reduced to a translation (assumed) */
#define INT_C_ulSOFlagBoxVolume 0x00000010u        /* volume de collision : boîte (sinon sphère)
                                                    * EN: collision volume: box (else sphere) */
#define INT_C_ulSOFlagExploreIfMissed 0x00000200u  /* fils testés même si le volume est manqué (supposé)
                                                    * EN: children tested even if the volume is missed (assumed) */
#define INT_C_ulCustomBit200 0x00000200u
#define INT_C_ulTypesNoCollision 0x600             /* miroir, objet géométrique | EN: mirror, geometric object */
#define INT_C_ulTypesPhysicalObject 0x18
#define INT_C_ulTypesIPO 0x60
#define INT_C_ucZdrType 3                          /* type de zone demandé à fn_hMakeOneObjectFromManyZdx (supposé)
                                                    * EN: zone type requested from fn_hMakeOneObjectFromManyZdx
                                                    * (assumed) */

/* Copie le résultat de PIC dans la prise (mots bruts ; les deux octets de remplissage ne sont pas copiés) et
 * raccourcit le segment jusqu'au point touché
 * EN: Copies the PIC result into the pick (raw words; the two padding bytes are not copied) and
 * shortens the segment to the touched point */
static void INT_fn_vTakePick(INT_tdstPickInfo *p_stPickInfo, HIE_tdstSuperObject *hSO, MTH3D_tdstVector *p_stStart,
                             MTH3D_tdstVector *p_stVector, ubiS16 *p_xNb, ACP_tdxBool bFirst)
{
    ubiS32 i;
    MTH_tdxReal xX, xY, xZ;

    R3_CopyWord(&p_stPickInfo->stPicked.p_vObject, &HIE_g_stPickPicked.p_vObject);
    p_stPickInfo->stPicked.xNbData = HIE_g_stPickPicked.xNbData;
    for (i = 0; i < PIC_C_lMaxPickedData * (ubiS32)sizeof(PIC_tdstDataOfElement) / 4; i++)
        R3_CopyWord((ubiU32 *)p_stPickInfo->stPicked.a_stData + i, (ubiU32 *)HIE_g_stPickPicked.a_stData + i);
    p_stPickInfo->hSuperObject = hSO;
    p_stPickInfo->ulUnknown04 = 0;
    p_stPickInfo->hCollideObject = HIE_g_hPickCollideObject;
    if (bFirst)
        *p_xNb = 1;
    xX = HIE_g_stPickPicked.a_stData[0].stHit.xX - p_stStart->xX;
    xY = HIE_g_stPickPicked.a_stData[0].stHit.xY - p_stStart->xY;
    xZ = HIE_g_stPickPicked.a_stData[0].stHit.xZ - p_stStart->xZ;
    p_stVector->xX = xX;
    p_stVector->xY = xY;
    p_stVector->xZ = xZ;
}

/* 0x1d1390 : segment (p_stStart, p_stVector) contre la hiérarchie hSO : volume de collision (boîte ou sphère) de
 * chaque objet, puis sa géométrie de collision dans son repère ; garde le point le plus proche dans p_stPickInfo
 * (le segment est raccourci jusqu'à lui). Fils explorés si le volume est touché (ou drapeau 0x200). Rend *p_xNb
 * (1 dès qu'un objet est touché). La pile de matrices est empilée pour chaque objet exploré.
 * EN: segment (p_stStart, p_stVector) against the hierarchy hSO: collision volume (box or sphere) of
 * each object, then its collision geometry in its frame; keeps the closest point in p_stPickInfo
 * (the segment is shortened to it). Children explored if the volume is touched (or flag 0x200). Returns
 * *p_xNb
 * (1 as soon as an object is touched). The matrix stack is pushed for each object explored. */
ubiS16 fn_xIntersectSegmentWithRepositioningSuperObject(MTH3D_tdstVector *p_stStart, MTH3D_tdstVector *p_stVector,
                                                        HIE_tdstSuperObject *hSO, INT_tdstPickInfo *p_stPickInfo,
                                                        ubiS16 *p_xNb)
{
    ubiU32 ulFlags = hSO->ulFlags;
    MAT_tdstTransformation *p_stGlobal;
    MTH3D_tdstVector *p_stMin, *p_stMax, stCenter;
    MTH_tdxReal xScale, xX, xY, xZ;
    COL_tdstBoundingSphere *p_stSphere;
    void *hCollSet;
    HIE_tdstSuperObject *hChild;
    ubiU32 ulType;

    if (HIE_g_ucPickNotPickable == 0 && (ulFlags & INT_C_ulSOFlagNotPickable))
        return *p_xNb;
    HIE_g_ulPickType = hSO->ulTypeOfLinkedObject;
    if (HIE_g_ulPickType == HIE_C_ulActor) {
        /* sic : « !bits & 0x200 » (priorité des opérateurs), toujours faux ; voulu sans doute
         * « !(bits & 0x200) » : l'acteur n'est jamais écarté ici
         * EN: sic: "!bits & 0x200" (operator precedence), always false; probably meant
         * "!(bits & 0x200)": the actor is never excluded here */
        if ((!fn_ulStandardGameGetCustomBitsSO(hSO)) & INT_C_ulCustomBit200)
            return *p_xNb;
    } else if (ulFlags & HIE_g_ulPickIgnoredFlags) {
        return *p_xNb;
    }

    HIE_g_p_stPickSphere = NULL;
    HIE_g_p_stPickBox = NULL;
    HIE_g_hPickCollideObject = NULL;
    HIE_fn_vPushMatrix(hSO);
    HIE_g_ucPickIsBox = (ubiU8)(ulFlags & INT_C_ulSOFlagBoxVolume);
    if (ulFlags & INT_C_ulSOFlagBoxVolume) {
        HIE_g_p_stPickBox = (COL_tdstParallelBox *)hSO->hCollideBoundingVolume;
        if (HIE_g_p_stPickBox != NULL) {
            /* boîte dans le repère du monde (translation seule) | EN: box in the world frame (translation only) */
            p_stMin = COL_fn_pGetMinPointOfParallelBox(HIE_g_p_stPickBox);
            p_stMax = COL_fn_pGetMaxPointOfParallelBox(HIE_g_p_stPickBox);
            p_stGlobal = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
            xY = p_stMin->xY + p_stGlobal->stTransformMatrix.stCol_3.xY;
            xZ = p_stMin->xZ + p_stGlobal->stTransformMatrix.stCol_3.xZ;
            xX = p_stMin->xX + p_stGlobal->stTransformMatrix.stCol_3.xX;
            HIE_g_stPickBoxMin.xY = xY;
            HIE_g_stPickBoxMin.xX = xX;
            HIE_g_stPickBoxMin.xZ = xZ;
            xY = p_stMax->xY + p_stGlobal->stTransformMatrix.stCol_3.xY;
            xZ = p_stMax->xZ + p_stGlobal->stTransformMatrix.stCol_3.xZ;
            xX = p_stMax->xX + p_stGlobal->stTransformMatrix.stCol_3.xX;
            HIE_g_stPickBoxMax.xY = xY;
            HIE_g_stPickBoxMax.xX = xX;
            HIE_g_stPickBoxMax.xZ = xZ;
        }
    } else {
        HIE_g_p_stPickSphere = (COL_tdstBoundingSphere *)hSO->hCollideBoundingVolume;
    }

    /* volume touché (sans volume : touché d'office) | EN: volume touched (without volume: touched automatically) */
    if (HIE_g_p_stPickSphere == NULL && HIE_g_p_stPickBox == NULL) {
        HIE_g_bPickVolumeHit = 1;
    } else if (HIE_g_ucPickIsBox == 0) {
        p_stSphere = HIE_g_p_stPickSphere;
        p_stGlobal = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
        MAT_fn_vApplyOnVertex(&stCenter, p_stGlobal, COL_fn_pGetCenterPointOfBoundingSphere(p_stSphere));
        xScale = MAT_fn_xGetMaxScale(p_stGlobal);
        HIE_g_bPickVolumeHit = INT_fn_bDetectIntersectSegmentWithSphere(
            p_stStart, p_stVector, &stCenter, COL_fn_xGetRadiusOfBoundingSphere(p_stSphere) * xScale);
    } else {
        HIE_g_bPickVolumeHit = INT_fn_bDetectIntersectSegmentWithBox(p_stStart, p_stVector, &HIE_g_stPickBoxMin,
                                                                      &HIE_g_stPickBoxMax, NULL);
    }

    if (HIE_g_bPickVolumeHit) {
        /* géométrie de collision de l'objet | EN: collision geometry of the object */
        ulType = HIE_g_ulPickType;
        if (ulType & INT_C_ulTypesNoCollision) {
            HIE_g_hPickCollideObject = NULL;
        } else if (ulType & INT_C_ulTypesPhysicalObject) {
            hCollSet = PO_fn_hGetCollideSet(hSO->hLinkedObject);
            HIE_g_hPickCollideObject = hCollSet != NULL ? PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(hCollSet) : NULL;
        } else if (ulType & INT_C_ulTypesIPO) {
            hCollSet = PO_fn_hGetCollideSet(IPO_fn_hGetPhysicalObject(hSO->hLinkedObject));
            HIE_g_hPickCollideObject = hCollSet != NULL ? PCS_fn_hGetZdrGeoObjOfPhysicalCollSet(hCollSet) : NULL;
        } else if (ulType == HIE_C_ulActor) {
            HIE_g_hPickCollideObject = fn_hMakeOneObjectFromManyZdx(INT_C_ucZdrType, hSO);
        }

        if (HIE_g_hPickCollideObject != NULL) {
            /* segment dans le repère de l'objet | EN: segment in the object's frame */
            if (ulFlags & INT_C_ulSOFlagTranslationOnly) {
                p_stGlobal = (MAT_tdstTransformation *)hSO->hGlobalMatrix;
                xY = p_stStart->xY - p_stGlobal->stTransformMatrix.stCol_3.xY;
                xZ = p_stStart->xZ - p_stGlobal->stTransformMatrix.stCol_3.xZ;
                xX = p_stStart->xX - p_stGlobal->stTransformMatrix.stCol_3.xX;
                HIE_g_stPickLocalPoint.xY = xY;
                HIE_g_stPickLocalPoint.xX = xX;
                HIE_g_stPickLocalPoint.xZ = xZ;
                R3_CopyWord(&HIE_g_stPickLocalDirection.xX, &p_stVector->xX);
                R3_CopyWord(&HIE_g_stPickLocalDirection.xY, &p_stVector->xY);
                R3_CopyWord(&HIE_g_stPickLocalDirection.xZ, &p_stVector->xZ);
            } else {
                MAT_fn_vInvert(&HIE_g_stPickInvMatrix, (MAT_tdstTransformation *)hSO->hGlobalMatrix);
                MAT_fn_vApplyOnVertex(&HIE_g_stPickLocalPoint, &HIE_g_stPickInvMatrix, p_stStart);
                MAT_fn_vApplyOnVector(&HIE_g_stPickLocalDirection, &HIE_g_stPickInvMatrix, p_stVector);
            }
            if (PIC_bIntersectSegmentWithCollideObject(&HIE_g_stPickLocalPoint, &HIE_g_stPickLocalDirection,
                                                       HIE_g_hPickCollideObject, &HIE_g_stPickPicked)) {
                if (*p_xNb == 0)
                    INT_fn_vTakePick(p_stPickInfo, hSO, p_stStart, p_stVector, p_xNb, 1);
                else if (HIE_g_stPickPicked.a_stData[0].xDistance < p_stPickInfo->stPicked.a_stData[0].xDistance)
                    INT_fn_vTakePick(p_stPickInfo, hSO, p_stStart, p_stVector, p_xNb, 0);
            }
        }
    }

    if (HIE_g_bPickVolumeHit || (hSO->ulFlags & INT_C_ulSOFlagExploreIfMissed)) {
        for (hChild = hSO->hFirstElement; hChild != NULL; hChild = hChild->hNextBrother)
            fn_xIntersectSegmentWithRepositioningSuperObject(p_stStart, p_stVector, hChild, p_stPickInfo, p_xNb);
    }
    HIE_fn_bPopMatrix();
    return *p_xNb;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiU8 HIE_g_bPickVolumeHit;   /* données+0x45b8 */
struct COL_tdstCollideObject *HIE_g_hPickCollideObject;   /* données+0x45bc */
COL_tdstParallelBox *HIE_g_p_stPickBox;   /* données+0x45c0 */
COL_tdstBoundingSphere *HIE_g_p_stPickSphere;   /* données+0x45c4 */
MTH3D_tdstVector HIE_g_stPickBoxMax;   /* données+0x271d9c */
MTH3D_tdstVector HIE_g_stPickBoxMin;   /* données+0x271da8 */
MAT_tdstTransformation HIE_g_stPickInvMatrix;   /* données+0x271d30 */
MTH3D_tdstVector HIE_g_stPickLocalDirection;   /* données+0x271d84 */
MTH3D_tdstVector HIE_g_stPickLocalPoint;   /* données+0x271d90 */
PIC_tdstPickedObject HIE_g_stPickPicked;   /* données+0x271ce0 */
ubiU8 HIE_g_ucPickIsBox;   /* données+0x45b9 */
ubiU8 HIE_g_ucPickNotPickable;   /* données+0x1f8a7a */
ubiU32 HIE_g_ulPickIgnoredFlags;   /* données+0x271db4 */
ubiU32 HIE_g_ulPickType;   /* données+0x45b4 */
#endif /* R3_NATIVE */
