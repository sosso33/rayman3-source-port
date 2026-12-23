/*
 * ai_interp.h — moteur de l'interprète de l'IA (arbres, mots-clés, listes de persos, table d'actions, erreurs
 * Erm, caméras de l'IA) et aides du moteur (animations secondaires, variables de conception, données 3D).
 * Globales : src/ai_interp/globals.tsv.
 *
 * Types partagés de l'IA (nœuds, esprit, intelligence, variables de conception…) : src/ai/ai.h ; objet moteur :
 * src/gam/gam_object.h ; structure moteur : src/gam/gam_engine_struct.h.
 *
 * EN: ai_interp.h — AI interpreter engine (trees, keywords, character lists, action table, Erm errors, AI
 * cameras) and engine helpers (secondary animations, design variables, 3D data).
 * Globals: src/ai_interp/globals.tsv.
 *
 * Shared AI types (nodes, mind, intelligence, design variables…): src/ai/ai.h; engine object:
 * src/gam/gam_object.h; engine structure: src/gam/gam_engine_struct.h.
 */
#ifndef R3_AI_INTERP_H
#define R3_AI_INTERP_H

#include "../platform/r3_base.h"
#include "../mth/mth.h"
#include "../hie/hie.h"
#include "../mat/mat.h"
#include "../ai/ai.h"
#include "../geo/geo.h"
#include "../gam/gam_object.h"
#include "../dnm/dnm_types.h"
#include "../gam/gam_engine_struct.h"

/* Force le calcul (la lecture) d'une valeur à cet endroit même si elle ne sert que plus tard ou pas du tout :
 * l'original fait la lecture, et une faute de lecture doit se produire au même moment.
 * EN: Forces the computation (the read) of a value at this point even if it is only used later or not at all:
 * the original does the read, and a read fault must occur at the same moment. */
#define AI_M_Materialize(x) __asm__ volatile("" : "+r"(x))

/* 1 << n comme l'instruction slw : décalage pris sur 6 bits, résultat nul de 32 à 63
 * EN: 1 << n like the slw instruction: shift amount taken on 6 bits, result zero from 32 to 63 */
static inline ubiU32 AI_M_ulBit(ubiU32 ulShift)
{
    return (ulShift & 0x20) ? 0 : 1u << (ulShift & 0x1f);
}

/* Bits du résultat d'une procédure ou d'une méta-action (AI_g_ucProcedureResult, uParam.lValue du résultat de
 * l'évaluation d'une règle ; noms supposés)
 * EN: Bits of the result of a procedure or a meta-action (AI_g_ucProcedureResult, uParam.lValue of the result
 * of a rule's evaluation; assumed names) */
#define AI_C_ucResultBreakRule 0x01          /* arrête les règles de numéro supérieur
                                              * EN: stops the rules with a higher number */
#define AI_C_ucResultStop 0x02               /* arrête l'évaluation de l'arbre | EN: stops the evaluation of the tree */
#define AI_C_ucResultUnuseAction 0x04        /* libère l'entrée courante de la table d'actions
                                              * EN: frees the current entry of the action table */
#define AI_C_ucResultEndAction 0x08          /* fin de l'action en cours | EN: end of the current action */
#define AI_C_ucResultChangeComport 0x10      /* changement de comportement (fin de l'arbre)
                                              * EN: behavior change (end of the tree) */
#define AI_C_ucResultFromTable 0x20          /* drapeaux repris de l'entrée de la table d'actions
                                              * EN: flags taken from the action table entry */
#define AI_C_ucResultTableMask 0x1c          /* bits gardés quand on y ajoute ceux de la table
                                              * EN: bits kept when those of the table are added to it */


#define AI_M_p_stMind(hSO) (M_hEngineObject(hSO)->h_Brain->p_stMind)

#define AI_C_ucLastPositionInList 255        /* position « dernier élément » | EN: "last element" position */



/* Copie d'une valeur de lTaille octets, telle que CodeWarrior la développe : 1, 2, 4 ou 8 octets d'un coup
 * (8 : lfd/stfd, bits conservés), sinon BlockMoveData
 * EN: Copy of a value of lTaille bytes, as CodeWarrior expands it: 1, 2, 4 or 8 bytes in one go (8: lfd/stfd,
 * bits preserved), otherwise BlockMoveData */
static inline void AI_M_vCopyBySize(void *p_vDst, const void *p_vSrc, ubiS32 lSize)
{
    switch (lSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(const ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(const ubiU16 *)p_vSrc;
        break;
    case 4:
        *(ubiU32 *)p_vDst = *(const ubiU32 *)p_vSrc;
        break;
    case 8:
        *(unsigned long long *)p_vDst = *(const unsigned long long *)p_vSrc;
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, (unsigned long)lSize);
        break;
    }
}

#include "msl_locale.h"

/* ---- Erreurs (Erm) ---- | EN: ---- Errors (Erm) ---- */
#define AI_C_uwErmModuleAI 67                /* identifiant d'appelant passé à Erm_fn_v_UpdateLastError (supposé)
                                              * EN: caller identifier passed to Erm_fn_v_UpdateLastError (assumed) */
#define AI_C_uwErmListFull 14                /* liste de persos pleine | EN: character list full */
#define AI_C_uwErmBadListPosition 16         /* position hors de la liste | EN: position outside the list */

void Erm_fn_v_UpdateLastError(ubiU16 uwCaller, ubiU8 ucModuleId, ubiU32 ulErrorFlag, ubiU16 uwErrorNumber,
                              ubiS32 lDebugValue, ubiU8 ucOpenInfoWindow, ubiU8 ucStopForDebug, char *szMessage);
void fn_vOnAIErm_M_UpdateLastError(ubiU16 uwErrorNumber, char *szMessage);

/* ---- Fonctions d'autres modules ---- | EN: ---- Functions from other modules ---- */
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
void HMU_fn_vFree(void **p_p_vBlock, ubiU8 ucChannel);

/* ---- Fonctions du module ---- | EN: ---- Module functions ---- */
HIE_tdstSuperObject *fn_p_stGetPersoInList(tdstList *p_stList, ubiU8 ucPosition);

#endif
