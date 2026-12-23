/*
 * port/sound/common/r3snd_theme.c — machine virtuelle minimale des thèmes (voir r3snd_theme.h).
 *
 * Programme (CProgramResData, version 9), petit-boutiste :
 *   - en-tête de 26 mots (le premier est la version) : [9] taille des globales, [10] taille du byte-code,
 *     [11] taille des chaînes, [12] longueur de la section d'initialisation (au début du byte-code),
 *     [18] décalage de la table des gestionnaires (après le byte-code et les chaînes), [19] sa taille ;
 *   - 8 octets, puis le byte-code, les chaînes (noms des gestionnaires), la table des gestionnaires (16 octets par
 *     entrée : début, longueur, cadre, décalage du nom dans les chaînes), puis les liens.
 * Instruction : u16 opcode, puis ses opérandes ; opérande = u16 genre + charge (1 entier, 2 flottant, 4 booléen
 * sur un octet, 7/8 globale écrite/lue, 0x0d/0x0e locale écrite/lue à SP − décalage, 0x0f/0x10 paramètre écrit/lu).
 * Opcodes (numéros du listing de drivers/themeprog.hxb, plus ceux lus dans les thèmes) :
 *   3 Jmp, 4 JmpTrue, 5 JmpFalse (sauts relatifs au début de l'instruction), 16 AssignInt, 18 AssignFloat,
 *   33 EqInt, 43 LtInt, 53 GtInt (résultat booléen), 69 empile un uuid de ressource (8 octets bruts),
 *   95 AssignObj, 98 AssignBool, 100 AssignNULLObj, 118 appel intégré (4 : objet son de la ressource empilée),
 *   125 SubInt (a −= b), 129 AddSPImm, 130 SubSPImm, 131 StoreBPImm (BP = SP − n), 135 RetHdlr.
 * Objets : le mot bas de la ressource (0 : NULL).
 *
 * EN: port/sound/common/r3snd_theme.c — minimal theme virtual machine (see r3snd_theme.h).
 *
 * Program (CProgramResData, version 9), little-endian:
 *   - 26-word header (the first is the version): [9] size of the globals, [10] byte-code size,
 *     [11] strings size, [12] length of the initialization section (at the start of the byte-code),
 *     [18] offset of the handler table (after the byte-code and strings), [19] its size;
 *   - 8 bytes, then the byte-code, the strings (handler names), the handler table (16 bytes per
 *     entry: start, length, frame, name offset in the strings), then the links.
 * Instruction: u16 opcode, then its operands; operand = u16 kind + payload (1 integer, 2 float, 4 boolean
 * on one byte, 7/8 global written/read, 0x0d/0x0e local written/read at SP − offset, 0x0f/0x10 parameter
 * written/read).
 * Opcodes (numbers from the drivers/themeprog.hxb listing, plus those read in the themes):
 *   3 Jmp, 4 JmpTrue, 5 JmpFalse (jumps relative to the start of the instruction), 16 AssignInt, 18 AssignFloat,
 *   33 EqInt, 43 LtInt, 53 GtInt (boolean result), 69 pushes a resource uuid (8 raw bytes),
 *   95 AssignObj, 98 AssignBool, 100 AssignNULLObj, 118 built-in call (4: sound object of the pushed resource),
 *   125 SubInt (a −= b), 129 AddSPImm, 130 SubSPImm, 131 StoreBPImm (BP = SP − n), 135 RetHdlr.
 * Objects: the low word of the resource (0: NULL).
 */
#include <string.h>

#include "r3snd_theme.h"

#define R3ST_C_lStack 1024
#define R3ST_C_lFormals 32
#define R3ST_C_lMaxSteps 200000

typedef struct r3st_tdstCtx {
    R3ST_Theme *t;
    uint8_t a_ucStack[R3ST_C_lStack];
    uint8_t a_ucFormals[R3ST_C_lFormals];
    int32_t lSP, lBP;
    uint32_t ulPc, ulEnd;
    int bError;
} r3st_tdstCtx;

static uint32_t r3st_ulU32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint16_t r3st_uwU16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static void r3st_vPut32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

/* octets du code à partir de pc ; erreur si hors du gestionnaire
 * EN: code bytes starting at pc; error if outside the handler */
static const uint8_t *r3st_p_ucTake(r3st_tdstCtx *c, uint32_t n)
{
    const uint8_t *p;

    if (c->bError || c->ulPc + n > c->ulEnd || c->ulPc + n > c->t->ulCodeSize) {
        c->bError = 1;
        return NULL;
    }
    p = c->t->p_ucCode + c->ulPc;
    c->ulPc += n;
    return p;
}

typedef struct r3st_tdstOpnd {
    uint16_t uwKind;
    uint32_t ulPayload;                  /* littéral ou décalage | EN: literal or offset */
    uint8_t *p_ucMem;                    /* mémoire désignée (variables) | EN: designated memory (variables) */
} r3st_tdstOpnd;

/* opérande : genre et charge ; pour une variable, adresse vérifiée pour ulBytes octets
 * EN: operand: kind and payload; for a variable, address checked for ulBytes bytes */
static int r3st_bOpnd(r3st_tdstCtx *c, r3st_tdstOpnd *o, uint32_t ulBytes)
{
    const uint8_t *p = r3st_p_ucTake(c, 2);
    int32_t lAddr;

    if (p == NULL)
        return 0;
    o->uwKind = r3st_uwU16(p);
    o->p_ucMem = NULL;
    if (o->uwKind == 4) {
        p = r3st_p_ucTake(c, 1);
        if (p == NULL)
            return 0;
        o->ulPayload = p[0];
        return 1;
    }
    p = r3st_p_ucTake(c, 4);
    if (p == NULL)
        return 0;
    o->ulPayload = r3st_ulU32(p);
    switch (o->uwKind) {
    case 1: case 2:
        return 1;
    case 7: case 8:
        if (o->ulPayload + ulBytes > c->t->ulGlobals)
            break;
        o->p_ucMem = c->t->a_ucGlobals + o->ulPayload;
        return 1;
    case 0x0d: case 0x0e:
        lAddr = c->lSP - (int32_t)o->ulPayload;
        if (lAddr < 0 || lAddr + (int32_t)ulBytes > R3ST_C_lStack)
            break;
        o->p_ucMem = c->a_ucStack + lAddr;
        return 1;
    case 0x0f: case 0x10:
        if (o->ulPayload + ulBytes > R3ST_C_lFormals)
            break;
        o->p_ucMem = c->a_ucFormals + o->ulPayload;
        return 1;
    default:
        break;
    }
    c->bError = 1;
    return 0;
}

/* valeur de 32 bits (littéral ou variable) | EN: 32-bit value (literal or variable) */
static uint32_t r3st_ulRead(r3st_tdstCtx *c, uint32_t ulBytes)
{
    r3st_tdstOpnd o;

    if (!r3st_bOpnd(c, &o, ulBytes))
        return 0;
    if (o.p_ucMem == NULL)
        return o.ulPayload;
    return ulBytes == 1 ? o.p_ucMem[0] : r3st_ulU32(o.p_ucMem);
}

/* destination (variable seulement) | EN: destination (variable only) */
static uint8_t *r3st_p_ucDst(r3st_tdstCtx *c, uint32_t ulBytes)
{
    r3st_tdstOpnd o;

    if (!r3st_bOpnd(c, &o, ulBytes))
        return NULL;
    if (o.p_ucMem == NULL)
        c->bError = 1;
    return o.p_ucMem;
}

/* exécute [ulOff, ulOff + ulLen) du byte-code ; 0 en cas d'erreur
 * EN: executes [ulOff, ulOff + ulLen) of the byte-code; 0 on error */
static int r3st_bRun(r3st_tdstCtx *c, uint32_t ulOff, uint32_t ulLen)
{
    long lSteps = 0;

    c->ulPc = ulOff;
    c->ulEnd = ulOff + ulLen;
    while (!c->bError && c->ulPc < c->ulEnd) {
        uint32_t ulStart = c->ulPc, a, b;
        const uint8_t *p = r3st_p_ucTake(c, 2);
        uint8_t *d;
        uint16_t uwOp;

        if (p == NULL || ++lSteps > R3ST_C_lMaxSteps)
            return 0;
        uwOp = r3st_uwU16(p);
        switch (uwOp) {
        case 3:                              /* Jmp */
            a = r3st_ulRead(c, 4);
            c->ulPc = ulStart + a;
            break;
        case 4: case 5:                      /* JmpTrue, JmpFalse */
            a = r3st_ulRead(c, 4);
            b = r3st_ulRead(c, 1);
            if ((b != 0) == (uwOp == 4))
                c->ulPc = ulStart + a;
            break;
        case 16: case 18: case 95:           /* AssignInt, AssignFloat, AssignObj */
            d = r3st_p_ucDst(c, 4);
            a = r3st_ulRead(c, 4);
            if (d != NULL)
                r3st_vPut32(d, a);
            break;
        case 98:                             /* AssignBool */
            d = r3st_p_ucDst(c, 1);
            a = r3st_ulRead(c, 1);
            if (d != NULL)
                d[0] = (uint8_t)(a != 0);
            break;
        case 100:                            /* AssignNULLObj */
            d = r3st_p_ucDst(c, 4);
            if (d != NULL)
                r3st_vPut32(d, 0);
            break;
        case 33: case 43: case 53:           /* EqInt, LtInt, GtInt */
            d = r3st_p_ucDst(c, 1);
            a = r3st_ulRead(c, 4);
            b = r3st_ulRead(c, 4);
            if (d != NULL)
                d[0] = (uint8_t)(uwOp == 33 ? a == b : uwOp == 43 ? (int32_t)a < (int32_t)b : (int32_t)a > (int32_t)b);
            break;
        case 125:                            /* SubInt */
            d = r3st_p_ucDst(c, 4);
            a = r3st_ulRead(c, 4);
            if (d != NULL)
                r3st_vPut32(d, r3st_ulU32(d) - a);
            break;
        case 69:                             /* uuid de ressource empilé | EN: pushed resource uuid */
            p = r3st_p_ucTake(c, 8);
            if (p == NULL || c->lSP + 8 > R3ST_C_lStack)
                return 0;
            memcpy(c->a_ucStack + c->lSP, p, 8);
            c->lSP += 8;
            break;
        case 118:                            /* appel intégré | EN: built-in call */
            a = r3st_ulRead(c, 4);
            d = r3st_p_ucDst(c, 4);
            if (a != 4 || c->lBP < 0 || c->lBP + 8 > R3ST_C_lStack)
                return 0;
            if (d != NULL)
                r3st_vPut32(d, r3st_ulU32(c->a_ucStack + c->lBP + 4));
            break;
        case 129: case 130: case 131:        /* AddSPImm, SubSPImm, StoreBPImm */
            p = r3st_p_ucTake(c, 4);
            if (p == NULL)
                return 0;
            a = r3st_ulU32(p);
            if (uwOp == 129)
                c->lSP += (int32_t)a;
            else if (uwOp == 130)
                c->lSP -= (int32_t)a;
            else
                c->lBP = c->lSP - (int32_t)a;
            if (c->lSP < 0 || c->lSP > R3ST_C_lStack)
                return 0;
            break;
        case 135:                            /* RetHdlr */
            return 1;
        default:
            return 0;
        }
    }
    return !c->bError;
}

int R3ST_bOpen(R3ST_Theme *t, const R3SB_Object *p_stProgram)
{
    const uint8_t *p;
    uint32_t ulSize, ulStrings, ulStrSize, ulTable, ulTableSize, i;
    static r3st_tdstCtx stCtx;               /* fil du jeu seulement | EN: game thread only */

    memset(t, 0, sizeof *t);
    if (p_stProgram == NULL || p_stProgram->lClass != R3SB_CLS_PROGRAM)
        return 0;
    p = p_stProgram->u.stProgram.p_ucCode;
    ulSize = p_stProgram->u.stProgram.ulSize;
    if (p == NULL || ulSize < 112 || r3st_ulU32(p) != 9)
        return 0;
    t->p_ucCode = p + 112;
    t->ulCodeSize = r3st_ulU32(p + 4 * 10);
    ulStrSize = r3st_ulU32(p + 4 * 11);
    t->ulGlobals = r3st_ulU32(p + 4 * 9);
    ulTable = r3st_ulU32(p + 4 * 18);
    ulTableSize = r3st_ulU32(p + 4 * 19);
    ulStrings = t->ulCodeSize;
    if (t->ulGlobals > R3ST_C_lGlobals || (uint64_t)ulTable + ulTableSize > ulSize - 112
        || (uint64_t)ulStrings + ulStrSize > ulTable)
        return 0;
    for (i = 0; i + 16 <= ulTableSize; i += 16) {
        const uint8_t *e = t->p_ucCode + ulTable + i;
        uint32_t ulName = r3st_ulU32(e + 12);

        const char *szName = (const char *)t->p_ucCode + ulStrings + ulName;
        uint32_t ulOff = r3st_ulU32(e), ulLen = r3st_ulU32(e + 4);

        if ((uint64_t)ulOff + ulLen > t->ulCodeSize)
            continue;
        if (ulName + sizeof "GetNextPart" <= ulStrSize && memcmp(szName, "GetNextPart", sizeof "GetNextPart") == 0) {
            t->ulNextOff = ulOff;
            t->ulNextLen = ulLen;
        } else if (ulName + sizeof "GetFadeLength" <= ulStrSize
                   && memcmp(szName, "GetFadeLength", sizeof "GetFadeLength") == 0) {
            t->ulFadeOff = ulOff;
            t->ulFadeLen = ulLen;
        } else if (ulName + sizeof "GetOutroPart" <= ulStrSize
                   && memcmp(szName, "GetOutroPart", sizeof "GetOutroPart") == 0) {
            t->ulOutroOff = ulOff;
            t->ulOutroLen = ulLen;
        } else if (ulName + sizeof "GetThemeVolume" <= ulStrSize
                   && memcmp(szName, "GetThemeVolume", sizeof "GetThemeVolume") == 0) {
            t->ulVolOff = ulOff;
            t->ulVolLen = ulLen;
        }
    }
    if (t->ulNextLen == 0 || (uint64_t)t->ulNextOff + t->ulNextLen > t->ulCodeSize)
        return 0;
    memset(&stCtx, 0, sizeof stCtx);
    stCtx.t = t;
    if (!r3st_bRun(&stCtx, 0, r3st_ulU32(p + 4 * 12)))
        return 0;
    t->bOk = 1;
    return 1;
}

int R3ST_bNextPart(R3ST_Theme *t, uint32_t *p_ulResId, int32_t *p_lTransition)
{
    static r3st_tdstCtx stCtx;               /* fil du jeu seulement | EN: game thread only */

    *p_ulResId = 0;
    *p_lTransition = 0;
    if (!t->bOk)
        return 0;
    memset(&stCtx, 0, sizeof stCtx);
    stCtx.t = t;
    if (!r3st_bRun(&stCtx, t->ulNextOff, t->ulNextLen)) {
        t->bOk = 0;
        return 0;
    }
    *p_ulResId = r3st_ulU32(stCtx.a_ucFormals);
    *p_lTransition = (int32_t)r3st_ulU32(stCtx.a_ucFormals + 8);
    t->ulParts++;
    return 1;
}

/* Gestionnaire sans argument d'entrée qui écrit son paramètre de sortie 0 (4 octets) ; 0 si absent ou en échec
 * EN: Handler with no input argument that writes its output parameter 0 (4 bytes); 0 if absent or on failure */
static int r3st_bRunOut(R3ST_Theme *t, uint32_t ulOff, uint32_t ulLen, uint32_t *p_ulOut)
{
    static r3st_tdstCtx stCtx;               /* fil du jeu seulement | EN: game thread only */

    if (!t->bOk || ulLen == 0)
        return 0;
    memset(&stCtx, 0, sizeof stCtx);
    stCtx.t = t;
    if (!r3st_bRun(&stCtx, ulOff, ulLen))
        return 0;
    *p_ulOut = r3st_ulU32(stCtx.a_ucFormals);
    return 1;
}

int32_t R3ST_lFadeLength(R3ST_Theme *t)
{
    uint32_t ul;

    if (!r3st_bRunOut(t, t->ulFadeOff, t->ulFadeLen, &ul) || (int32_t)ul <= 0 || (int32_t)ul > 600)
        return 10;
    return (int32_t)ul;
}

float R3ST_xThemeVolume(R3ST_Theme *t)
{
    uint32_t ul;
    float x;

    if (!r3st_bRunOut(t, t->ulVolOff, t->ulVolLen, &ul))
        return 0.0f;
    memcpy(&x, &ul, sizeof x);
    return (x == x && x > -100.0f && x < 24.0f) ? x : 0.0f;
}

int R3ST_bOutroPart(R3ST_Theme *t, uint32_t *p_ulResId)
{
    *p_ulResId = 0;
    return r3st_bRunOut(t, t->ulOutroOff, t->ulOutroLen, p_ulResId);
}
