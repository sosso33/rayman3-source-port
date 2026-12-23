/*
 * gam_links.c — module GAM (lot jeu) : objets liés à une plate-forme (tdstSuperObjectLinks) : ajout, retrait,
 * agrandissement des tableaux.
 * EN: gam_links.c — GAM module (game batch): objects linked to a platform (tdstSuperObjectLinks): addition,
 * removal, enlargement of the arrays.
 */
#include "gam.h"
#include "../platform/r3_port.h"

/* Persistance d'un objet lié (tdeSOL_ObjPersistence, noms supposés)
 * EN: Persistence of a linked object (tdeSOL_ObjPersistence, assumed names) */
#define GAM_C_eSOLPersistenceTemporary 1      /* tableaux agrandis d'une place | EN: arrays enlarged by one slot */
#define GAM_C_eSOLPersistencePreallocated 2   /* place déjà réservée (refusé si les tableaux sont pleins)
                                               * EN: slot already reserved (refused if the arrays are full) */

void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 bTemp);
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);
void GAM_fn_vDeleteObjetFromSOLinks(tdstSuperObjectLinks *p_stLinks, ubiU32 ulIndex);
void GAM_fn_vReAllocSOL(tdstSuperObjectLinks *p_stLinks, ubiU32 ulNbMore);
void GAM_fn_vAddObjetToSOLinks(tdstSuperObjectLinks *p_stLinks, void *hObject, ubiS32 eType,
                               MAT_tdstTransformation *p_stMatrix, ubiS32 ePersistence);

#define M_a_lPersistence(p_stLinks) ((ubiS32 *)(p_stLinks)->d_ePersistenceOfLinkedObj)

/* 0x1b7520 — retire l'objet de rang ulIndex (compté à partir de 1 ; 0 : rien) en décalant les suivants
 * EN: removes the object of rank ulIndex (counted from 1; 0: nothing) by shifting the following ones */
void GAM_fn_vDeleteObjetFromSOLinks(tdstSuperObjectLinks *p_stLinks, ubiU32 ulIndex)
{
    ubiU32 i;

    if (ulIndex == 0)
        return;
    for (i = ulIndex; i < p_stLinks->ulNbLinkedObjects; i++) {
        p_stLinks->d_hLinkedObj[i - 1] = p_stLinks->d_hLinkedObj[i];
        p_stLinks->d_eTypeOfLinkedObj[i - 1] = p_stLinks->d_eTypeOfLinkedObj[i];
        M_a_lPersistence(p_stLinks)[i - 1] = M_a_lPersistence(p_stLinks)[i];
        R3_MemMove(&p_stLinks->d_stPOS_InitOfLinkedObj[i - 1], &p_stLinks->d_stPOS_InitOfLinkedObj[i],
                   sizeof(MAT_tdstTransformation));
    }
    p_stLinks->ulNbLinkedObjects--;
}

/* 0x1b7640 — ajoute un objet (s'il n'y est pas déjà) avec son type, sa matrice initiale et sa persistance
 * EN: adds an object (if not already there) with its type, initial matrix and persistence */
void GAM_fn_vAddObjetToSOLinks(tdstSuperObjectLinks *p_stLinks, void *hObject, ubiS32 eType,
                               MAT_tdstTransformation *p_stMatrix, ubiS32 ePersistence)
{
    ubiU32 ulNb = p_stLinks->ulNbLinkedObjects;
    ubiU32 i;

    for (i = 0; i < ulNb; i++)
        if (p_stLinks->d_hLinkedObj[i] == hObject)
            return;
    if (ePersistence == GAM_C_eSOLPersistencePreallocated) {
        if (ulNb >= p_stLinks->ulNbLinksAllocated)
            return;
        p_stLinks->ulNbLinkedObjects++;
    } else if (ePersistence == GAM_C_eSOLPersistenceTemporary) {
        GAM_fn_vReAllocSOL(p_stLinks, 1);
    } else {
        return;
    }
    p_stLinks->d_hLinkedObj[p_stLinks->ulNbLinkedObjects - 1] = hObject;
    p_stLinks->d_eTypeOfLinkedObj[p_stLinks->ulNbLinkedObjects - 1] = eType;
    M_a_lPersistence(p_stLinks)[p_stLinks->ulNbLinkedObjects - 1] = ePersistence;
    R3_MemMove(&p_stLinks->d_stPOS_InitOfLinkedObj[p_stLinks->ulNbLinkedObjects - 1], p_stMatrix,
               sizeof(MAT_tdstTransformation));
}

/* 0x1b78a0 — agrandit les quatre tableaux de ulNbMore places (copie, libération des anciens) ; le nombre
 * d'objets augmente d'autant
 * EN: enlarges the four arrays by ulNbMore slots (copy, freeing of the old ones); the number of objects
 * increases accordingly */
void GAM_fn_vReAllocSOL(tdstSuperObjectLinks *p_stLinks, ubiU32 ulNbMore)
{
    void **d_hObj;
    ubiS32 *d_eType;
    ubiS32 *d_ePersistence;
    MAT_tdstTransformation *d_stMatrix;
    ubiU32 i;

    d_hObj = HMU_fn_p_vMalloc((p_stLinks->ulNbLinksAllocated + ulNbMore) * sizeof(void *), 0);
    d_eType = HMU_fn_p_vMalloc((p_stLinks->ulNbLinksAllocated + ulNbMore) * sizeof(ubiS32), 0);
    d_ePersistence = HMU_fn_p_vMalloc((p_stLinks->ulNbLinksAllocated + ulNbMore) * sizeof(ubiS32), 0);
    d_stMatrix = HMU_fn_p_vMalloc((p_stLinks->ulNbLinksAllocated + ulNbMore) * sizeof(MAT_tdstTransformation), 0);
    for (i = 0; i < p_stLinks->ulNbLinkedObjects; i++) {
        d_hObj[i] = p_stLinks->d_hLinkedObj[i];
        d_eType[i] = p_stLinks->d_eTypeOfLinkedObj[i];
        d_ePersistence[i] = M_a_lPersistence(p_stLinks)[i];
        R3_MemMove(&d_stMatrix[i], &p_stLinks->d_stPOS_InitOfLinkedObj[i], sizeof(MAT_tdstTransformation));
    }
    HMU_fn_vFree((void **)&p_stLinks->d_hLinkedObj, 0);
    HMU_fn_vFree((void **)&p_stLinks->d_eTypeOfLinkedObj, 0);
    HMU_fn_vFree(&p_stLinks->d_ePersistenceOfLinkedObj, 0);
    HMU_fn_vFree((void **)&p_stLinks->d_stPOS_InitOfLinkedObj, 0);
    p_stLinks->d_hLinkedObj = d_hObj;
    p_stLinks->d_eTypeOfLinkedObj = d_eType;
    p_stLinks->d_ePersistenceOfLinkedObj = d_ePersistence;
    p_stLinks->d_stPOS_InitOfLinkedObj = d_stMatrix;
    p_stLinks->ulNbLinkedObjects += ulNbMore;
    p_stLinks->ulNbLinksAllocated += ulNbMore;
}
