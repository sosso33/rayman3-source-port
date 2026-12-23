/*
 * toby.c — « Toby » : rubans de segments 3D tracés par les scripts (5 rubans, un matériau commun).
 * EN: toby.c — "Toby": ribbons of 3D segments drawn by the scripts (5 ribbons, one common material).
 */
#include "ai_fn1.h"

#define AI_C_ucTobyMemoryChannel 1

extern AI_tdstToby *AI_g_a_stToby;        /* tableau de AI_C_ulNbToby rubans, alloué au premier usage
                                           * EN: array of AI_C_ulNbToby ribbons, allocated on first use */
extern void *AI_g_hTobyMaterial;
extern ubiU8 AI_g_bTobyAllocated;

/* Remet un ruban à vide (sans libérer ses segments) | EN: Resets a ribbon to empty (without freeing its segments) */
static void fn_vResetToby(ubiU32 ulToby, MTH_tdxReal xTransparency)
{
    AI_g_a_stToby[ulToby].ulNbAllocated = 0;
    AI_g_a_stToby[ulToby].ulNbUsed = 0;
    AI_g_a_stToby[ulToby].xTransparency = xTransparency;
    AI_g_a_stToby[ulToby].d_stSegments = NULL;
}

/* 0x318f0 — ajoute le segment [A, B] au ruban s'il reste de la place
 * EN: adds segment [A, B] to the ribbon if there is room left */
void Toby_AddSegment(ubiU32 ulToby, MTH3D_tdstVector *p_stA, MTH3D_tdstVector *p_stB)
{
    AI_tdstToby *p_stToby = &AI_g_a_stToby[ulToby];
    AI_tdstTobySegment *p_stSegment;
    ubiU32 ulUsed = p_stToby->ulNbUsed;

    if (!(ulUsed < p_stToby->ulNbAllocated))
        return;
    p_stSegment = &p_stToby->d_stSegments[ulUsed];
    p_stToby->ulNbUsed = ulUsed + 1;
    p_stSegment->stA.xX = p_stA->xX;
    p_stSegment->stA.xY = p_stA->xY;
    p_stSegment->stA.xZ = p_stA->xZ;
    p_stSegment->stA.xW = 1.0f;
    p_stSegment->stB.xX = p_stB->xX;
    p_stSegment->stB.xY = p_stB->xY;
    p_stSegment->stB.xZ = p_stB->xZ;
    p_stSegment->stB.xW = 1.0f;
}

/* 0x319c0 — (ré)alloue ulNbSegments segments au ruban ; crée le tableau des rubans au premier appel
 * EN: (re)allocates ulNbSegments segments to the ribbon; creates the ribbon array on the first call */
void Toby_Allocate(ubiU32 ulToby, ubiU32 ulNbSegments)
{
    ubiU32 i;

    if (AI_g_bTobyAllocated == 0) {
        AI_g_a_stToby = (AI_tdstToby *)HMU_fn_p_vMalloc(AI_C_ulNbToby * sizeof(AI_tdstToby),
                                                       AI_C_ucTobyMemoryChannel);
        for (i = 0; i < AI_C_ulNbToby; i++)
            fn_vResetToby(i, 0.0f);
        AI_g_bTobyAllocated = 1;
    }
    if (AI_g_a_stToby[ulToby].d_stSegments != NULL) {
        HMU_fn_vFree((void **)&AI_g_a_stToby[ulToby].d_stSegments, AI_C_ucTobyMemoryChannel);
        fn_vResetToby(ulToby, 0.0f);
    }
    AI_g_a_stToby[ulToby].d_stSegments =
        (AI_tdstTobySegment *)HMU_fn_p_vMalloc(ulNbSegments * sizeof(AI_tdstTobySegment), AI_C_ucTobyMemoryChannel);
    AI_g_a_stToby[ulToby].ulNbAllocated = ulNbSegments;
    AI_g_a_stToby[ulToby].ulNbUsed = 0;
    AI_g_a_stToby[ulToby].xTransparency = 1.0f;
}

/* 0x31b90 — transparence du ruban, ramenée dans [0, 1] (un NaN est gardé)
 * EN: transparency of the ribbon, brought into [0, 1] (a NaN is kept) */
void Toby_SetTransparency(ubiU32 ulToby, MTH_tdxReal xTransparency)
{
    if (xTransparency < 0.0f)
        xTransparency = 0.0f;
    if (xTransparency > 1.0f)
        xTransparency = 1.0f;
    AI_g_a_stToby[ulToby].xTransparency = xTransparency;
}

/* 0x31c00 — matériau commun à tous les rubans (ulToby ignoré) | EN: material common to all ribbons (ulToby ignored) */
void Toby_SetMaterial(ubiU32 ulToby, void *hMaterial)
{
    (void)ulToby;
    AI_g_hTobyMaterial = hMaterial;
}

/* 0x31c50 — libère les segments du ruban | EN: frees the segments of the ribbon */
void Toby_Destroy(ubiU32 ulToby)
{
    if (AI_g_a_stToby[ulToby].d_stSegments == NULL)
        return;
    HMU_fn_vFree((void **)&AI_g_a_stToby[ulToby].d_stSegments, AI_C_ucTobyMemoryChannel);
    fn_vResetToby(ulToby, 0.0f);
}

/* 0x31d10 — libère tous les rubans et leur tableau | EN: frees all ribbons and their array */
void Toby_DestroyAll(void)
{
    ubiU32 i;

    if (AI_g_a_stToby != NULL) {
        for (i = 0; i < AI_C_ulNbToby; i++) {
            if (AI_g_a_stToby[i].d_stSegments != NULL) {
                HMU_fn_vFree((void **)&AI_g_a_stToby[i].d_stSegments, AI_C_ucTobyMemoryChannel);
                fn_vResetToby(i, 0.0f);
            }
        }
        HMU_fn_vFree((void **)&AI_g_a_stToby, AI_C_ucTobyMemoryChannel);
    }
    AI_g_a_stToby = NULL;
    AI_g_hTobyMaterial = NULL;
    AI_g_bTobyAllocated = 0;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
AI_tdstToby *AI_g_a_stToby;   /* données+0x16b5b8 */
ubiU8 AI_g_bTobyAllocated;   /* données+0x16b5b4 */
void *AI_g_hTobyMaterial;   /* données+0x16b5b0 */
#endif /* R3_NATIVE */
