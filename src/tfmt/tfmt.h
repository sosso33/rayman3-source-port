/*
 * tfmt.h — module TFMT (mise en forme des textes affichés par des acteurs « lettres »).
 * Disposition d'après les accès du code.
 * EN: tfmt.h — TFMT module (formatting of texts displayed by "letter" actors).
 * Layout based on the code's accesses.
 */
#ifndef R3_TFMT_H
#define R3_TFMT_H

#include "../platform/r3_base.h"
#include "../platform/r3_port.h"
#include "../hie/hie.h"
#include "../pla/pla.h"
#include "../gam/gam_object.h"

/* Nombre d'emplacements de textes affichés | EN: Number of slots of displayed texts */
#define TFMT_C_ucNbTextSlots 30
/* Nombre de caractères de la table des largeurs | EN: Number of characters of the width table */
#define TFMT_C_ulNbCharacters 256

/* État de lecture d'un texte (pas de template : 0x30 octets d'après le code)
 * EN: Reading state of a text (no template: 0x30 bytes according to the code) */
typedef struct stTfmtStatus {
    MTH_tdxReal xMaxLineWidth;                /* +0x00 largeur maximale d'une ligne (< 0 : sans limite, 1000) — supposé
                                               * EN: +0x00 maximum width of a line (< 0: no limit, 1000) — assumed */
    MTH_tdxReal xX;                           /* +0x04 abscisse du caractère courant (0 en début de ligne)
                                               * EN: +0x04 abscissa of the current character (0 at the start of a
                                               * line) */
    MTH_tdxReal xY;                           /* +0x08 ordonnée de la ligne (diminuée de xLineHeight à chaque ligne)
                                               * EN: +0x08 ordinate of the line (decreased by xLineHeight at each
                                               * line) */
    MTH_tdxReal xAdvance;                     /* +0x0c largeur du caractère lu (avance de xX au suivant)
                                               * EN: +0x0c width of the character read (advance of xX to the next) */
    MTH_tdxReal xRandom;                      /* +0x10 paramètre « R » (millièmes)
                                               * EN: +0x10 "R" parameter (thousandths) */
    MTH_tdxReal xCharacterWidth;              /* +0x14 largeur imposée « W » (0 : largeur de la table × échelle)
                                               * EN: +0x14 imposed width "W" (0: width of the table × scale) */
    MTH_tdxReal xLineHeight;                  /* +0x18 hauteur de ligne « H » | EN: +0x18 line height "H" */
    MTH_tdxReal xSize;                        /* +0x1c taille « Z » (multiplie W et H dans la deuxième version)
                                               * EN: +0x1c size "Z" (multiplies W and H in the second version) */
    MTH_tdxReal xScale;                       /* +0x20 échelle du caractère courant (taille, sinon table)
                                               * EN: +0x20 scale of the current character (size, otherwise table) */
    MTH_tdxReal xScaledAdvance;               /* +0x24 échelle × largeur du dernier caractère
                                               * EN: +0x24 scale × width of the last character */
    tdstObjectsTablesList *hLetterTable;      /* +0x28 table d'objets des lettres (commande « C »)
                                               * EN: +0x28 object table of the letters ("C" command) */
    ubiU8 ucAlignment;                        /* +0x2c alignement : « l », « c » (commande « C »), « r » ;
                                               * « J » impose le caractère
                                               * EN: +0x2c alignment: "l", "c" ("C" command), "r";
                                               * "J" sets the character */
} stTfmtStatus;
R3_CHECK_OFFSET(stTfmtStatus, xCharacterWidth, 0x14);
#if defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4
R3_CHECK_OFFSET(stTfmtStatus, ucAlignment, 0x2c);
#endif

/* Valeurs par défaut d'un caractère (TFMT_g_stDefaultCharacter)
 * EN: Default values of a character (TFMT_g_stDefaultCharacter) */
typedef struct TFMT_tdstDefaultCharacter {
    MTH_tdxReal xCharacterWidth;              /* +0x00 largeur imposée (remise à 0 par TFMT_vSetDefaultValuesCharacter)
                                               * EN: +0x00 imposed width (reset to 0 by
                                               * TFMT_vSetDefaultValuesCharacter) */
    MTH_tdxReal xLineHeight;                  /* +0x04 hauteur de ligne | EN: +0x04 line height */
    MTH_tdxReal xSize;                        /* +0x08 taille | EN: +0x08 size */
} TFMT_tdstDefaultCharacter;

/* Texte affiché par un emplacement (20 octets, vue partielle)
 * EN: Text displayed by a slot (20 bytes, partial view) */
typedef struct TFMT_tdstTextAffiche {
    ubiU32 bFree;                             /* +0x00 mis à 1 à la libération (supposé)
                                               * EN: +0x00 set to 1 on release (assumed) */
    ubiU8 aUnknown04[16];
} TFMT_tdstTextAffiche;
_Static_assert(sizeof(TFMT_tdstTextAffiche) == 20, "TFMT_tdstTextAffiche");

void TFMT_vUpdateScaleTable(char *szValues);
void TFMT_vUpdateSpacingTable(char *szValues);
ubiU8 TFMT_ucClearNumberOfCurrentTextAffiche(HIE_tdstSuperObject *hSuperObject);
void TFMT_vInitTextAfficheStructure(void);

/* Position d'une ligne mise en forme (16 octets) | EN: Position of a formatted line (16 bytes) */
typedef struct stTfmtLineResults {
    ubiS16 wStart;                            /* +0x00 début de la ligne (décalage dans le texte)
                                               * EN: +0x00 start of the line (offset in the text) */
    ubiS16 wEnd;                              /* +0x02 fin de la ligne | EN: +0x02 end of the line */
    MTH_tdxReal xOffsetX;                     /* +0x04 décalage d'alignement | EN: +0x04 alignment offset */
    MTH_tdxReal xOffsetY;                     /* +0x08 (toujours 0) | EN: +0x08 (always 0) */
    MTH_tdxReal xY;                           /* +0x0c ordonnée de la ligne | EN: +0x0c ordinate of the line */
} stTfmtLineResults;
_Static_assert(sizeof(stTfmtLineResults) == 16, "stTfmtLineResults");

ubiS16 TFMT_wPositionModulesAccordingToText(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, char *szText,
                                            ubiS32 lStart, ubiS32 lLength, MTH_tdxReal xMaxLineWidth,
                                            stTfmtLineResults *d_stLines, ubiS16 wNbLines);
ubiS32 TFMT_wPositionModulesAccordingToText2(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, char *szText,
                                             ubiS32 lStart, ubiS32 lLength, ubiU8 *p_bInitChannels,
                                             ubiS16 *p_wIndex, ubiU32 *p_ulValue);
char *TFMT_pszReadNextChar2(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, char *szText, ubiU8 *p_ucChar,
                            ubiU8 *p_bEndOfLine, int bStepByStep, ubiS16 *p_wIndex, ubiU32 *p_ulState,
                            ubiU32 **pp_ulValue, ubiS16 *p_wCount, ubiU16 *p_uwCharCount);
void TEXT_vComputeLengthOgString(char *szText, stTfmtStatus *p_stStatus);
ubiU16 TFMT_uwGetNbCharsFillingALine(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, char *szText,
                                     MTH_tdxReal *p_xWidth);
ubiS32 TFMT_lProcessFormater(stTfmtStatus *p_stStatus, char *szCommand, ubiU8 *p_bNewLine, ubiU8 *p_bEndOfLine);

/* --- fonctions d'autres modules pas encore recompilées ---
 * EN: --- functions of other modules not yet rewritten --- */
tdstObjectsTablesList *fn_hGetObjectsTableOfFamilyByIndex(void *hFamily, ubiS16 wIndex);
ubiU16 fn_uwGetObjectTableNumberOfelements(void *hObjectsTable);
void fn_vCopyObjectFromObjectTabletoAnother(tdstObjectsTablesList *p_stDst, tdstObjectsTablesList *p_stSrc,
                                            ubiU16 uwDstIndex, ubiU16 uwSrcIndex);
void fn_vInitCSOList(tdstAChannel **p_hList, ubiU32 ulNb);
void fn_vImplementChannelUpdate(HIE_tdstSuperObject *hSO, ubiS16 wChannel, ubiS16 wLetter, MTH_tdxReal xX,
                                MTH_tdxReal xY, MTH_tdxReal xScaledAdvance, MTH_tdxReal xRandom, MTH_tdxReal xScale);
ubiS32 RND_fn_hReserveANewHandleIndex(void);
MTH_tdxReal RND_fn_xGetRealRandomValue(ubiU32 ulChannel, MTH_tdxReal xMin, MTH_tdxReal xMax);
char *TFMT_pszReadNextChar(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, char *szText, ubiU8 *p_ucChar,
                           ubiU8 *p_bEndOfLine);

#endif
