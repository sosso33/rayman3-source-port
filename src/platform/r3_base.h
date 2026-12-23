/*
 * r3_base.h — types de base du moteur et primitives communes de la recompilation.
 *
 * Règles de la recompilation (voir docs/decompilation.md) :
 *  - compilé avec -ffp-contract=off : aucune fusion implicite ; les fusions que CodeWarrior a faites
 *    (fmadds/fmsubs) sont écrites explicitement avec R3_FMA, qui donne le même résultat au bit près sur
 *    PowerPC, ARM64 et x86-64 avec FMA ;
 *  - les flottants restent en simple précision (pas de promotion en double), comme les fmuls/fadds d'origine.
 *
 * EN: r3_base.h — base types of the engine and common primitives of the rewrite.
 *
 * Rules of the rewrite (see docs/decompilation.md):
 *  - compiled with -ffp-contract=off: no implicit fusion; the fusions CodeWarrior made (fmadds/fmsubs)
 *    are written explicitly with R3_FMA, which gives the same bit-exact result on PowerPC, ARM64 and
 *    x86-64 with FMA;
 *  - floats stay in single precision (no promotion to double), like the original fmuls/fadds.
 */
#ifndef R3_BASE_H
#define R3_BASE_H

typedef unsigned char ubiU8;
typedef signed char ubiS8;
typedef unsigned short ubiU16;
typedef short ubiS16;
typedef unsigned int ubiU32;
typedef int ubiS32;

typedef unsigned char ACP_tdxBool;
typedef float MTH_tdxReal;

/* Entiers de la taille d'un pointeur : pour l'arithmétique d'adresses (alignement, différences, pointeur rangé
 * dans un entier). Sur la cible 32 bits du banc, même code que ubiU32 / ubiS32 ; en natif 64 bits, aucune
 * troncature (portage, docs/portage_natif.md).
 * EN: Pointer-sized integers: for address arithmetic (alignment, differences, pointer stored in an integer).
 * On the test bench's 32-bit target, same code as ubiU32 / ubiS32; in 64-bit native, no truncation
 * (source port, docs/portage_natif.md). */
typedef __UINTPTR_TYPE__ R3_uintptr_t;
typedef __INTPTR_TYPE__ R3_intptr_t;

#if defined(R3_NATIVE) && defined(__arm__) && !defined(__ARM_FEATURE_FMA)
/* Portage ARM 32 bits sans FMA matériel (Vita : Cortex-A9, VFPv3) : __builtin_fmaf y devient un appel au fmaf de
 * newlib, qui calcule en double (produit exact, somme arrondie en double puis en float). Même calcul, en ligne :
 * résultats identiques à l'appel, sans son coût (docs/portage_natif.md).
 * EN: 32-bit ARM port without hardware FMA (Vita: Cortex-A9, VFPv3): there __builtin_fmaf becomes a call to
 * newlib's fmaf, which computes in double (exact product, sum rounded to double then to float). Same
 * computation, inline: results identical to the call, without its cost (docs/portage_natif.md). */
static inline float R3_fmaf_double(float a, float b, float c)
{
    return (float)((double)a * (double)b + (double)c);
}
#define R3_FMA(a, b, c) R3_fmaf_double((a), (b), (c))
#define R3_FMS(a, b, c) R3_fmaf_double((a), (b), -(c))
#else
/* a * b + c, un seul arrondi (fmadds) | EN: a * b + c, a single rounding (fmadds) */
#define R3_FMA(a, b, c) __builtin_fmaf((a), (b), (c))
/* a * b - c, un seul arrondi (fmsubs) | EN: a * b - c, a single rounding (fmsubs) */
#define R3_FMS(a, b, c) __builtin_fmaf((a), (b), -(c))
#endif

#ifndef NULL
#define NULL ((void *)0)
#endif

/* Vérification des décalages de champs : seulement pour une cible à pointeurs de 32 bits (disposition des
 * fichiers .lvl, qui sont des images mémoire).
 * EN: Checking of field offsets: only for a target with 32-bit pointers (layout of the .lvl files, which are
 * memory images). */
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
#define R3_CHECK_OFFSET(T, f, o) _Static_assert(__builtin_offsetof(T, f) == (o), #T "." #f)
#else
#define R3_CHECK_OFFSET(T, f, o)
#endif

/* Accès aux bits d'un flottant (le code d'origine passe par la mémoire : stfs puis lwz).
 * EN: Access to the bits of a float (the original code goes through memory: stfs then lwz). */
static inline ubiU32 R3_FloatBits(float x)
{
    union { float f; ubiU32 u; } v;
    v.f = x;
    return v.u;
}

static inline float R3_BitsFloat(ubiU32 u)
{
    union { float f; ubiU32 u; } v;
    v.u = u;
    return v.f;
}

/* Conversion flottant -> entier 32 bits par troncature, comme fctiwz du PowerPC : saturation à
 * 0x7FFFFFFF / 0x80000000 hors de l'intervalle, 0x80000000 pour un NaN. (En C, la conversion hors intervalle
 * est indéfinie : ARM64 sature, x86 renvoie 0x80000000.)
 * EN: Float -> 32-bit integer conversion by truncation, like the PowerPC's fctiwz: saturation to 0x7FFFFFFF /
 * 0x80000000 out of range, 0x80000000 for a NaN. (In C, out-of-range conversion is undefined: ARM64
 * saturates, x86 returns 0x80000000.) */
static inline ubiS32 R3_FloatToS32(double x)
{
    if (x != x)
        return (ubiS32)0x80000000u;
    if (x >= 2147483648.0)
        return 0x7FFFFFFF;
    if (x <= -2147483649.0)
        return (ubiS32)0x80000000u;
    return (ubiS32)x;
}

/* Copie d'un flottant sans le charger comme flottant (l'original copie souvent les bits par lwz/stw).
 * EN: Copy of a float without loading it as a float (the original often copies the bits with lwz/stw). */
static inline void R3_CopyWord(void *p_vDst, const void *p_vSrc)
{
    *(ubiU32 *)p_vDst = *(const ubiU32 *)p_vSrc;
}

/* Copie mémoire avec recouvrement (BlockMoveData de la version Mac).
 * EN: Memory copy with overlap (BlockMoveData of the Mac version). */
void *R3_MemMove(void *dst, const void *src, unsigned long n);

#endif
