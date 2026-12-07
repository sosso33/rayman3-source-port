/*
 * tfmt.h — module TFMT (mise en forme des textes affichés par des acteurs « lettres »).
 * Disposition d'après les accès du code.
 */
#ifndef R3_TFMT_H
#define R3_TFMT_H

#include "../platform/r3_base.h"
#include "../hie/hie.h"
#include "../pla/pla.h"

/* Nombre d'emplacements de textes affichés */
#define TFMT_C_ucNbTextSlots 30
/* Nombre de caractères de la table des largeurs */
#define TFMT_C_ulNbCharacters 256

/* État de lecture d'un texte (pas de template : 0x30 octets d'après le code) */
typedef struct stTfmtStatus {
    MTH_tdxReal xMaxLineWidth;                /* +0x00 largeur maximale d'une ligne (< 0 : sans limite, 1000) — supposé */
    MTH_tdxReal a_xUnknown04[4];              /* +0x04 */
    MTH_tdxReal xCharacterWidth;              /* +0x14 largeur du caractère courant (mise à jour par la lecture) */
    MTH_tdxReal a_xUnknown18[4];              /* +0x18 */
    ubiU32 ulUnknown28;                       /* +0x28 */
    ubiU8 ucUnknown2c;                        /* +0x2c */
} stTfmtStatus;
R3_CHECK_OFFSET(stTfmtStatus, xCharacterWidth, 0x14);
R3_CHECK_OFFSET(stTfmtStatus, ucUnknown2c, 0x2c);

/* Valeurs par défaut d'un caractère (TFMT_g_stDefaultCharacter) */
typedef struct TFMT_tdstDefaultCharacter {
    MTH_tdxReal xUnknown00;                   /* +0x00 remis à 0 par TFMT_vSetDefaultValuesCharacter */
    MTH_tdxReal xSizeX;                       /* +0x04 supposé */
    MTH_tdxReal xSizeY;                       /* +0x08 supposé */
} TFMT_tdstDefaultCharacter;

/* Élément d'une table d'objets (20 octets ; seul l'objet est utilisé ici) — à déplacer dans src/gam */
typedef struct TFMT_tdstObjectsTableElement_ {
    ubiU32 ulUnknown00;                       /* +0x00 */
    void *hPhysicalObject;                    /* +0x04 objet physique (peut être nul) */
    ubiU8 aUnknown08[12];                     /* +0x08 */
} TFMT_tdstObjectsTableElement_;

/* Table d'objets d'un acteur, vue du code (le template tdstObjectsTablesList place la table en +0x0c ;
 * le code la lit en +0x04) — à déplacer dans src/gam */
typedef struct TFMT_tdstObjectsTable_ {
    void *hUnknown00;                         /* +0x00 */
    TFMT_tdstObjectsTableElement_ *d_stElements; /* +0x04 */
} TFMT_tdstObjectsTable_;

/* Canal d'animation (template tdstAChannel, 0x8c octets) — à déplacer avec les canaux (CHN) */
typedef struct TFMT_tdstChannel_ {
    HIE_tdstSuperObject *hSupObject;          /* +0x00 */
    ubiU8 aUnknown04[0x88];                   /* +0x04 */
} TFMT_tdstChannel_;

/* --- fonctions d'autres modules pas encore recompilées --- */
void *fn_hGetObjectsTableOfFamilyByIndex(void *hFamily, ubiS16 wIndex);
ubiU16 fn_uwGetObjectTableNumberOfelements(void *hObjectsTable);
char *TFMT_pszReadNextChar(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, char *szText, ubiU8 *p_ucChar,
                           ubiU8 *p_bEndOfLine);

#endif
