/*
 * tfmt.c — module TFMT : emplacements des textes affichés, lettres des acteurs « texte », largeur d'une ligne.
 * Globales : src/tfmt/globals.tsv.
 * EN: tfmt.c — TFMT module: slots of displayed texts, letters of "text" actors, width of a line.
 * Globals: src/tfmt/globals.tsv.
 */
#include "tfmt.h"
#include <stdint.h>

/* Types de l'objet lié à un super-objet « lettre » (supposés)
 * EN: Types of the object linked to a "letter" superobject (assumed) */
#define TFMT_C_ulTypeEmpty 1                  /* pas d'objet physique | EN: no physical object */
#define TFMT_C_ulTypePhysicalObject 8

#define TFMT_C_xUnlimitedLineWidth 1000.0f

extern ubiS32 TFMT_g_a_bTextSlotFree[TFMT_C_ucNbTextSlots];         /* supposé : non nul = libre
                                                                     * EN: assumed: non-null = free */
extern HIE_tdstSuperObject *TFMT_g_a_hTextSuperObject[TFMT_C_ucNbTextSlots];
extern ubiS32 TFMT_g_lFirstLetterIndex;       /* index de la première lettre dans la table d'objets
                                               * EN: index of the first letter in the object table */
extern TFMT_tdstDefaultCharacter TFMT_g_stDefaultCharacter;
extern MTH_tdxReal TFMT_g_a_xCharacterWidth[TFMT_C_ulNbCharacters]; /* supposé | EN: assumed */

/* 0x1b85e0 : prend le premier emplacement libre et renvoie son numéro (30 s'il n'y en a pas)
 * EN: takes the first free slot and returns its number (30 if there is none) */
ubiU8 TFMT_ucSetNumber4CurrentTextAffiche(void)
{
    ubiU8 ucSlot;

    for (ucSlot = 0; ucSlot < TFMT_C_ucNbTextSlots; ucSlot++) {
        if (TFMT_g_a_bTextSlotFree[ucSlot] != 0) {
            TFMT_g_a_bTextSlotFree[ucSlot] = 0;
            return ucSlot;
        }
    }
    return ucSlot;
}

/* 0x1b8660 : emplacement du texte affiché par hSO (30 s'il n'y en a pas)
 * EN: slot of the text displayed by hSO (30 if there is none) */
ubiU8 TFMT_ucNumberOfCurrentTextAffiche(HIE_tdstSuperObject *hSO)
{
    ubiU8 ucSlot;

    for (ucSlot = 0; ucSlot < TFMT_C_ucNbTextSlots; ucSlot++) {
        if (hSO == TFMT_g_a_hTextSuperObject[ucSlot])
            return ucSlot;
    }
    return ucSlot;
}

/* Rang d'un caractère dans la table des lettres : minuscules et majuscules confondues, les caractères
 * étendus (>= 160) rapprochés des lettres, -1 pour un caractère de contrôle.
 * EN: Rank of a character in the letter table: lowercase and uppercase merged, extended characters (>= 160)
 * brought close to the letters, -1 for a control character. */
static ubiS16 TFMT_fn_wLetterIndex(ubiU8 ucLetter)
{
    ubiU8 ucRank;

    if (ucLetter < ' ')
        return -1;
    if (ucLetter >= 'a' && ucLetter <= 'z')
        ucRank = ucLetter - 64;               /* 'a' -> 33, comme 'A' | EN: 'a' -> 33, like 'A' */
    else if (ucLetter >= 'A' && ucLetter <= 'Z')
        ucRank = ucLetter - 32;
    else if (ucLetter >= 160)
        ucRank = ucLetter - 64;
    else
        ucRank = ucLetter - 32;
    return (ubiS16)(ucRank + TFMT_g_lFirstLetterIndex);
}

/* 0x1b87a0 : la lettre numéro ucCharIndex de l'acteur texte hSO devient l'objet de la lettre ucLetter
 * EN: letter number ucCharIndex of text actor hSO becomes the object of letter ucLetter */
void TFMT_vChangeLetter(HIE_tdstSuperObject *hSO, ubiU8 ucCharIndex, ubiU8 ucLetter)
{
    tdst3dData *p_st3dData = M_hEngineObject(hSO)->h_3dData;
    tdstObjectsTablesList *p_stTable = p_st3dData->h_CurrentObjectsTable;
    tdstAChannel *d_stChannels = p_st3dData->hArrayOfChannels;
    tdstObjectsTableElement *d_stElements;
    ubiS16 wNbElements, wIndex;
    HIE_tdstSuperObject *hLetterSO;
    void *hFamily = p_st3dData->h_Family;

    d_stElements = p_stTable->d_stObjectsTable;
    wNbElements = (ubiS16)fn_uwGetObjectTableNumberOfelements(fn_hGetObjectsTableOfFamilyByIndex(hFamily, 0));
    wIndex = TFMT_fn_wLetterIndex(ucLetter);
    if (wIndex < 0 || wIndex >= wNbElements)
        return;
    hLetterSO = d_stChannels[ucCharIndex].hSuperObject;
    hLetterSO->ulTypeOfLinkedObject =
        d_stElements[wIndex].h_Target != NULL ? TFMT_C_ulTypePhysicalObject : TFMT_C_ulTypeEmpty;
    d_stChannels[ucCharIndex].hSuperObject->hLinkedObject = d_stElements[wIndex].h_Target;
}

/* Copie champ par champ d'un état de lecture (sans memcpy, absent du banc)
 * EN: Field-by-field copy of a reading state (without memcpy, absent from the test bench) */
static void TFMT_fn_vCopyStatus(stTfmtStatus *p_stDst, const stTfmtStatus *p_stSrc)
{

    p_stDst->xMaxLineWidth = p_stSrc->xMaxLineWidth;
    p_stDst->xX = p_stSrc->xX;
    p_stDst->xY = p_stSrc->xY;
    p_stDst->xAdvance = p_stSrc->xAdvance;
    p_stDst->xRandom = p_stSrc->xRandom;
    p_stDst->xCharacterWidth = p_stSrc->xCharacterWidth;
    p_stDst->xLineHeight = p_stSrc->xLineHeight;
    p_stDst->xSize = p_stSrc->xSize;
    p_stDst->xScale = p_stSrc->xScale;
    p_stDst->xScaledAdvance = p_stSrc->xScaledAdvance;
    p_stDst->hLetterTable = p_stSrc->hLetterTable;
    p_stDst->ucAlignment = p_stSrc->ucAlignment;
}

/* 0x1b9dd0 : nombre de caractères de szText qui tiennent sur une ligne, et leur largeur (*p_xWidth) ;
 * l'état de lecture est rendu inchangé.
 * EN: number of characters of szText that fit on a line, and their width (*p_xWidth); the reading state is
 * returned unchanged. */
ubiU16 TFMT_uwGetNbCharsFillingALine(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, char *szText,
                                     MTH_tdxReal *p_xWidth)
{
    stTfmtStatus stSaved;
    MTH_tdxReal xMaxWidth = p_stStatus->xMaxLineWidth;
    MTH_tdxReal xWidth = 0.0f;
    ubiU32 ulNbChars = 0;
    ubiU8 ucChar = 0, bEndOfLine = 0;

    TFMT_fn_vCopyStatus(&stSaved, p_stStatus);
    if (xMaxWidth < 0.0f)
        xMaxWidth = TFMT_C_xUnlimitedLineWidth;
    do {
        szText = TFMT_pszReadNextChar(p_stStatus, hSO, szText, &ucChar, &bEndOfLine);
        if (bEndOfLine == 0) {
            MTH_tdxReal xNewWidth = xWidth + p_stStatus->xCharacterWidth;

            if (xNewWidth < xMaxWidth) {
                xWidth = xNewWidth;
                ulNbChars++;
            } else {
                bEndOfLine = 1;
            }
        }
    } while (bEndOfLine == 0);
    TFMT_fn_vCopyStatus(p_stStatus, &stSaved);
    *p_xWidth = xWidth;
    return (ubiU16)ulNbChars;
}

/* 0x1ba330 : valeurs par défaut des caractères (tailles négatives ignorées) et largeur commune xWidth
 * EN: default values of characters (negative sizes ignored) and common width xWidth */
void TFMT_vSetDefaultValuesCharacter(MTH_tdxReal xWidth, MTH_tdxReal xLineHeight, MTH_tdxReal xSize)
{
    ubiS32 i;

    TFMT_g_stDefaultCharacter.xCharacterWidth = 0.0f;
    if (!(xLineHeight < 0.0f))
        TFMT_g_stDefaultCharacter.xLineHeight = xLineHeight;
    if (!(xSize < 0.0f))
        TFMT_g_stDefaultCharacter.xSize = xSize;
    for (i = TFMT_C_ulNbCharacters - 1; i >= 0; i--)
        TFMT_g_a_xCharacterWidth[i] = xWidth;
}

/* ===================================================================================================== *
 * Tables d'échelle et d'espacement, emplacements des textes affichés (lot jeu)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Scale and spacing tables, slots of displayed texts (batch jeu)
 * ===================================================================================================== */

extern MTH_tdxReal TFMT_g_a_xScale[TFMT_C_ulNbCharacters];
extern ubiS32 TFMT_g_lNbScales;
extern TFMT_tdstTextAffiche TFMT_g_a_stTextAffiche[TFMT_C_ucNbTextSlots];

#define TFMT_C_xThousand 1000.0f

/* Lit « v0:v1:… » (millièmes) dans a_xTable ; le séparateur est remis après chaque valeur sauf la première.
 * Rend le nombre de valeurs lues.
 * EN: Reads "v0:v1:…" (thousandths) into a_xTable; the separator is put back after each value except the first.
 * Returns the number of values read. */
static ubiS32 TFMT_fn_lReadTable(char *szValues, MTH_tdxReal *a_xTable)
{
    char *szToken;
    ubiS32 lCount;

    szToken = strtok(szValues, ":");
    a_xTable[0] = (MTH_tdxReal)atol(szToken) / TFMT_C_xThousand;
    lCount = 1;
    while (szToken != NULL && lCount < (ubiS32)TFMT_C_ulNbCharacters) {
        szToken = strtok(NULL, ":");
        if (szToken == NULL)
            break;
        a_xTable[lCount] = (MTH_tdxReal)atol(szToken) / TFMT_C_xThousand;
        lCount++;
        szToken[-1] = ':';
    }
    return lCount;
}

/* 0x1b82a0 — échelles par caractère (millièmes séparés par « : »)
 * EN: per-character scales (thousandths separated by ":") */
void TFMT_vUpdateScaleTable(char *szValues)
{
    TFMT_g_lNbScales = TFMT_fn_lReadTable(szValues, TFMT_g_a_xScale);
}

/* 0x1b83d0 — largeurs des caractères (millièmes séparés par « : »)
 * EN: character widths (thousandths separated by ":") */
void TFMT_vUpdateSpacingTable(char *szValues)
{
    TFMT_fn_lReadTable(szValues, TFMT_g_a_xCharacterWidth);
}

/* 0x1b84f0 — libère l'emplacement du texte affiché par hSuperObject. r3 en sortie (rien d'utile) : le résultat de
 * memset (l'adresse de l'emplacement libéré), ou hSuperObject s'il n'y en a pas ; l'octet de poids faible est rendu tel quel.
 * EN: frees the slot of the text displayed by hSuperObject. r3 on output (nothing useful): the result of memset
 * (the address of the freed slot), or hSuperObject if there is none; the low byte is returned as is. */
ubiU8 TFMT_ucClearNumberOfCurrentTextAffiche(HIE_tdstSuperObject *hSuperObject)
{
    TFMT_tdstTextAffiche *p_stText;
    void *p_vResult;
    ubiU8 ucSlot;

    for (ucSlot = 0; ucSlot < TFMT_C_ucNbTextSlots; ucSlot++) {
        if (TFMT_g_a_hTextSuperObject[ucSlot] == hSuperObject) {
            TFMT_g_a_hTextSuperObject[ucSlot] = NULL;
            TFMT_g_a_bTextSlotFree[ucSlot] = 1;
            p_stText = &TFMT_g_a_stTextAffiche[ucSlot];
            p_vResult = memset(p_stText, 0, sizeof(TFMT_tdstTextAffiche));
            p_stText->bFree = 1;
            return (ubiU8)(R3_uintptr_t)p_vResult;
        }
    }
    return (ubiU8)(R3_uintptr_t)hSuperObject;
}

/* 0x1b86f0 — tous les emplacements libres | EN: all slots free */
void TFMT_vInitTextAfficheStructure(void)
{
    ubiS32 i;

    for (i = 0; i < TFMT_C_ucNbTextSlots; i++) {
        memset(&TFMT_g_a_stTextAffiche[i], 0, sizeof(TFMT_tdstTextAffiche));
        TFMT_g_a_stTextAffiche[i].bFree = 1;
        TFMT_g_a_bTextSlotFree[i] = 1;
        TFMT_g_a_hTextSuperObject[i] = NULL;
    }
}

/* ======================================================================================================
 * Lot affsys : lecture des commandes de mise en forme (« /X…: ») et des caractères
 * ======================================================================================================
 * EN: ======================================================================================================
 * Batch affsys: reading formatting commands ("/X…:") and characters
 * ====================================================================================================== */
#include "../gam/gam_object.h"

extern MTH_tdxReal TFMT_g_a_xScale[TFMT_C_ulNbCharacters];
extern ubiS32 TFMT_g_lNbScales;
extern ubiU32 TFMT_g_ulRandomChannel;

void RDN_fn_vSetRandomSeed(ubiU32 ulChannel, ubiS32 lSeed);

#define TFMT_C_xThousandth 1000.0f
#define TFMT_C_xDefaultScale 1.0f
#define TFMT_C_ucAlignCentered 'c'

/* Millièmes lus en décimal | EN: Thousandths read in decimal */
static MTH_tdxReal TFMT_fn_xReadThousandths(char *szValue)
{
    return (MTH_tdxReal)atoi(szValue) / TFMT_C_xThousandth;
}

/* Retour à la ligne : abscisse et avance à 0, ordonnée diminuée de la hauteur de ligne
 * EN: New line: abscissa and advance at 0, ordinate decreased by the line height */
static void TFMT_fn_vNewLine(stTfmtStatus *p_stStatus)
{
    p_stStatus->xAdvance = 0.0f;
    p_stStatus->xX = 0.0f;
    p_stStatus->xY = p_stStatus->xY - p_stStatus->xLineHeight;
}

/* 0x1b96e0 : traite la commande de mise en forme qui suit « / » (lettre puis valeur jusqu'au « : ») : C casse,
 * H hauteur de ligne, L nouvelle ligne, O première lettre, W largeur, Z taille (millièmes). Rend le nombre de
 * caractères lus, « : » compris
 * EN: processes the formatting command following "/" (letter then value up to ":"): C case, H line height, L
 * new line, O first letter, W width, Z size (thousandths). Returns the number of characters read, ":"
 * included */
ubiS32 TFMT_lProcessFormater(stTfmtStatus *p_stStatus, char *szCommand, ubiU8 *p_bNewLine, ubiU8 *p_bEndOfLine)
{
    char *p_cValue = szCommand + 1;
    ubiS32 lLength = 1;

    switch (szCommand[0]) {
    case 'C':
    case 'c':
        p_stStatus->ucAlignment = TFMT_C_ucAlignCentered;
        break;
    case 'H':
    case 'h':
        p_stStatus->xLineHeight = TFMT_fn_xReadThousandths(p_cValue);
        break;
    case 'L':
    case 'l':
        *p_bNewLine = 1;
        *p_bEndOfLine = 1;
        TFMT_fn_vNewLine(p_stStatus);
        break;
    case 'O':
    case 'o':
        TFMT_g_lFirstLetterIndex = atoi(p_cValue);
        break;
    case 'W':
    case 'w':
        p_stStatus->xCharacterWidth = TFMT_fn_xReadThousandths(p_cValue);
        break;
    case 'Z':
    case 'z':
        p_stStatus->xSize = TFMT_fn_xReadThousandths(p_cValue);
        break;
    default:
        break;
    }
    while (*p_cValue != ':') {
        p_cValue++;
        lLength++;
    }
    return lLength + 1;
}

/* Rang du caractère dans la table des largeurs : 0 sous l'espace, minuscules ramenées sur les majuscules
 * (−64), accentués (à partir de 160) −64, autres −32
 * EN: Rank of the character in the width table: 0 below space, lowercase mapped to uppercase (−64), accented
 * (from 160) −64, others −32 */
static ubiU8 TFMT_fn_ucWidthIndex(ubiU8 ucChar)
{
    ubiS32 lChar = ucChar;

    if (lChar < ' ')
        return 0;
    if (lChar >= 'a' && lChar <= 'z')
        return (ubiU8)(lChar - 64);
    if (lChar >= 'A' && lChar <= 'Z')
        return (ubiU8)(lChar - 32);
    if (lChar >= 160)
        return (ubiU8)(lChar - 64);
    return (ubiU8)(lChar - 32);
}

/* 0x1b9f40 : lit le caractère suivant de szText après les commandes « /X…: » (L nouvelle ligne, Z taille, W et H
 * largeur et hauteur multipliées par la taille, C table d'objets de la famille, O première lettre, J caractère
 * imposé, R paramètre et graine du hasard) ; espaces sautés en début de ligne ; avance l'abscisse de la largeur
 * du caractère précédent et calcule celle du caractère lu. Rend la suite du texte, NULL à la fin (fin de ligne)
 * EN: reads the next character of szText after the "/X…:" commands (L new line, Z size, W and H width and
 * height multiplied by the size, C object table of the family, O first letter, J imposed character, R
 * random parameter and seed); spaces skipped at the start of a line; advances the abscissa by the width of
 * the previous character and computes that of the character read. Returns the rest of the text, NULL at the
 * end (end of line) */
char *TFMT_pszReadNextChar(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, char *szText, ubiU8 *p_ucChar,
                           ubiU8 *p_bEndOfLine)
{
    char *p_cNext;
    ubiU8 ucChar;
    ubiS32 lValue;

    *p_bEndOfLine = 0;
    if (szText == NULL || (ubiU8)szText[0] == 0) {
        *p_bEndOfLine = 1;
        *p_ucChar = 0;
        return NULL;
    }
    ucChar = (ubiU8)szText[0];
    p_cNext = szText + 1;
    while (ucChar == '/') {
        switch (*p_cNext) {
        case 'L':
        case 'l':
            *p_bEndOfLine = 1;
            TFMT_fn_vNewLine(p_stStatus);
            break;
        case 'Z':
        case 'z':
            p_cNext++;
            p_stStatus->xSize = TFMT_fn_xReadThousandths(p_cNext);
            break;
        case 'W':
        case 'w':
            p_cNext++;
            p_stStatus->xCharacterWidth = p_stStatus->xSize * TFMT_fn_xReadThousandths(p_cNext);
            break;
        case 'H':
        case 'h':
            p_cNext++;
            p_stStatus->xLineHeight = p_stStatus->xSize * TFMT_fn_xReadThousandths(p_cNext);
            break;
        case 'C':
        case 'c': {
            tdstFamilyList *hFamily = M_hEngineObject(hSO)->h_3dData->h_Family;

            p_cNext++;
            p_stStatus->hLetterTable = fn_hGetObjectsTableOfFamilyByIndex(hFamily, (ubiS16)atoi(p_cNext));
            break;
        }
        case 'O':
        case 'o':
            p_cNext++;
            TFMT_g_lFirstLetterIndex = atoi(p_cNext);
            break;
        case 'J':
        case 'j':
            p_cNext++;
            p_stStatus->ucAlignment = (ubiU8)*p_cNext;
            break;
        case 'R':
        case 'r':
            p_cNext++;
            lValue = atoi(p_cNext);
            p_stStatus->xRandom = (MTH_tdxReal)lValue / TFMT_C_xThousandth;
            RDN_fn_vSetRandomSeed(TFMT_g_ulRandomChannel, lValue);
            break;
        case '/':
        case ':':
            p_cNext++;
            break;
        default:
            break;
        }
        /* jusqu'au « : » (cherché à partir du caractère suivant), puis le caractère qui le suit. Sans fin de
         * ligne (lbz ; cmplwi 0 ; bf eq : l'incrément est sauté quand la fin de ligne est posée), le pointeur
         * passe ce caractère : une commande qui suit est lue normalement. Après « /L », il reste sur ce
         * caractère (rendu de nouveau à l'appel suivant) ; sic : si c'est le « / » d'une autre commande, elle
         * est lue avec « / » pour lettre et sa valeur est sautée sans être traitée
         *
         * EN: up to ":" (searched from the next character), then the character following it. Without end of line
         * (lbz ;
         * cmplwi 0 ; bf eq: the increment is skipped when the end of line is set), the pointer passes this
         * character: a following command is read normally. After "/L", it stays on this character (returned again
         * on the next call); sic: if it is the "/" of another command, that one is read with "/" as letter and its
         * value is skipped without being processed */
        do
            p_cNext++;
        while (*p_cNext != ':');
        p_cNext++;
        ucChar = (ubiU8)*p_cNext;
        if (*p_bEndOfLine == 0)
            p_cNext++;
    }
    if (0.0f == p_stStatus->xX && ucChar == ' ') {
        do {
            ucChar = (ubiU8)*p_cNext;
            p_cNext++;
        } while (ucChar == ' ');
    }
    p_stStatus->xX = p_stStatus->xX + p_stStatus->xAdvance;
    if (*p_bEndOfLine == 0) {
        if (p_stStatus->xCharacterWidth != 0.0f) {
            p_stStatus->xAdvance = p_stStatus->xCharacterWidth;
        } else {
            MTH_tdxReal xScale = p_stStatus->xSize;

            if ((R3_FloatBits(xScale) & 0x7FFFFFFFu) == 0)
                xScale = TFMT_g_lNbScales != 0 ? TFMT_g_a_xScale[0] : TFMT_C_xDefaultScale;
            p_stStatus->xAdvance = xScale * TFMT_g_a_xCharacterWidth[TFMT_fn_ucWidthIndex(ucChar)];
        }
    }
    *p_ucChar = ucChar;
    return p_cNext;
}

/* ======================================================================================================
 * Lot menus : longueur d'un texte, mise en place des lettres d'un acteur texte (lignes, défilement)
 * ======================================================================================================
 * EN: ======================================================================================================
 * Batch menus: length of a text, placing the letters of a text actor (lines, scrolling)
 * ====================================================================================================== */

#define TFMT_C_cAlignRight 'r'
#define TFMT_C_cAlignCenter 'c'
#define TFMT_C_ucAlignDefault 'l'
#define TFMT_C_xScaleTolerance 0.0001f
#define TFMT_C_ulNoRandomChannel 0xFFFFFFFFu

/* p_cText + lOffset calculé sur des entiers : la fin du texte (début + longueur) est comparée aux adresses sans
 * signe comme dans l'original, même pour une longueur ou un début négatifs (sur des pointeurs, le compilateur
 * réduirait la comparaison à celle des décalages)
 * EN: p_cText + lOffset computed on integers: the end of the text (start + length) is compared with addresses
 * unsigned as in the original, even for a negative length or start (on pointers, the compiler would reduce
 * the comparison to that of the offsets) */
static char *TFMT_fn_pcOffset(char *p_cText, ubiS32 lOffset)
{
    return (char *)((uintptr_t)p_cText + (uintptr_t)(intptr_t)lOffset);
}

/* Échelle du caractère numéro ulRank : la taille si elle est non nulle (±0 compris comme nul), sinon la table
 * des échelles parcourue en boucle (1 si elle est vide)
 * EN: Scale of character number ulRank: the size if it is nonzero (±0 both counted as zero), otherwise the
 * scale table traversed cyclically (1 if it is empty) */
static MTH_tdxReal TFMT_fn_xCharScale(const stTfmtStatus *p_stStatus, ubiU32 ulRank)
{
    if ((R3_FloatBits(p_stStatus->xSize) & 0x7FFFFFFFu) != 0)
        return p_stStatus->xSize;
    if (TFMT_g_lNbScales != 0)
        return TFMT_g_a_xScale[ulRank % (ubiU32)TFMT_g_lNbScales];
    return TFMT_C_xDefaultScale;
}

/* Largeur d'un caractère : largeur imposée, sinon celle de la table
 * EN: Width of a character: imposed width, otherwise that of the table */
static MTH_tdxReal TFMT_fn_xCharWidth(const stTfmtStatus *p_stStatus, ubiU8 ucIndex)
{
    if (p_stStatus->xCharacterWidth != 0.0f)
        return p_stStatus->xCharacterWidth;
    return TFMT_g_a_xCharacterWidth[ucIndex];
}

/* 0x1b94f0 — largeur du texte (la plus longue ligne), rangée dans p_stStatus->xMaxLineWidth, qui sert aussi
 * d'accumulateur ; commandes « /X…: » appliquées
 * EN: width of the text (the longest line), stored in p_stStatus->xMaxLineWidth, which also serves as
 * accumulator; "/X…:" commands applied */
void TEXT_vComputeLengthOgString(char *szText, stTfmtStatus *p_stStatus)
{
    MTH_tdxReal xMaxWidth = 0.0f;
    ubiU32 ulRank = 0;
    ubiU8 bNewLine = 0, bEndOfLine = 0;

    while (*szText != 0) {
        if (*szText == '/') {
            szText++;
            szText += TFMT_lProcessFormater(p_stStatus, szText, &bNewLine, &bEndOfLine);
            if (bNewLine) {
                MTH_tdxReal xLine = p_stStatus->xMaxLineWidth;

                p_stStatus->xMaxLineWidth = 0.0f;
                bNewLine = 0;
                xMaxWidth = (xLine - xMaxWidth >= 0.0f) ? xLine : xMaxWidth;     /* fsel */
            }
        } else {
            MTH_tdxReal xScale = TFMT_fn_xCharScale(p_stStatus, ulRank);
            /* caractère signé ici : les caractères >= 128 sont pris pour des caractères de contrôle (rang 0)
             * EN: signed character here: characters >= 128 are taken for control characters (rank 0) */
            ubiU8 ucIndex = ((signed char)*szText < ' ') ? 0 : TFMT_fn_ucWidthIndex((ubiU8)*szText);

            ulRank++;
            p_stStatus->xMaxLineWidth = R3_FMA(xScale, TFMT_fn_xCharWidth(p_stStatus, ucIndex),
                                               p_stStatus->xMaxLineWidth);
            szText++;
        }
    }
    p_stStatus->xMaxLineWidth = (xMaxWidth - p_stStatus->xMaxLineWidth >= 0.0f) ? xMaxWidth
                                                                              : p_stStatus->xMaxLineWidth;
}

/* Passe jusqu'au « : » qui termine un paramètre (index post-incrémenté, sur 16 bits)
 * EN: Skips up to the ":" that ends a parameter (post-incremented index, on 16 bits) */
static void TFMT_fn_vSkipParameter(char *szText, ubiS16 *p_wIndex)
{
    ubiS16 wChar;

    do {
        wChar = *p_wIndex;
        *p_wIndex = (ubiS16)(wChar + 1);
    } while (szText[wChar] != ':');
}

/* 0x1b8f30 — lecture pour l'affichage progressif d'un texte.
 * bFirstCall non nul : lit le caractère suivant de szText après ses commandes (comme TFMT_pszReadNextChar),
 *   *p_uwCharCount caractères déjà lus.
 * bFirstCall nul : texte entier ; si *p_ulCommandValue est non nul (commande « /E…: » lue à l'appel précédent),
 *   il est remis à 0 et rien n'est lu ; sinon, à la position *p_wIndex, commandes « /E…: » (valeur rangée dans
 *   *p_ulCommandValue), « /D…: » et « /P…: » (délai **pp_ulDelay, négatif pour P), autres commandes sautées ;
 *   puis état (abscisse, avance, échelle) recalculé depuis le début jusqu'à *p_wIndex et *p_wCount caractères.
 *   Après E, D ou P, ou quand rien n'est lu, rend la fin du texte et le caractère 0.
 *
 * EN: reading for the progressive display of a text.
 * bFirstCall non-null: reads the next character of szText after its commands (like TFMT_pszReadNextChar),
 *   *p_uwCharCount characters already read.
 * bFirstCall null: whole text; if *p_ulCommandValue is nonzero ("/E…:" command read on the previous call),
 *   it is reset to 0 and nothing is read; otherwise, at position *p_wIndex, "/E…:" commands (value stored
 *   in
 *   *p_ulCommandValue), "/D…:" and "/P…:" (delay **pp_ulDelay, negative for P), other commands skipped;
 *   then state (abscissa, advance, scale) recomputed from the beginning up to *p_wIndex and *p_wCount
 *   characters. After E, D or P, or when nothing is read, returns the end of the text and character 0. */
char *TFMT_pszReadNextChar2(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, char *szText, ubiU8 *p_ucChar,
                            ubiU8 *p_bEndOfLine, int bFirstCall, ubiS16 *p_wIndex, ubiU32 *p_ulCommandValue,
                            ubiU32 **pp_ulDelay, ubiS16 *p_wCount, ubiU16 *p_uwCharCount)
{
    MTH_tdxReal xScale = 0.0f, xWidth = 0.0f, xPrevScale = 0.0f, xPrevWidth = 0.0f;
    ubiU32 ulRank = 0;
    ubiU16 uwLength;
    ubiU8 ucChar, bNoAdvance;

    *p_bEndOfLine = 0;
    if (bFirstCall == 0) {
        ubiS32 i;

        bNoAdvance = 1;
        uwLength = (ubiU16)strlen(szText);
        ucChar = (ubiU8)szText[*p_wIndex];
        if (*p_ulCommandValue != 0) {
            /* valeur d'une commande « /E…: » lue à l'appel précédent : effacée, rien n'est lu cette fois
             * EN: value of an "/E…:" command read on the previous call: cleared, nothing is read this time */
            /* sic : teste le caractère suivant le « / » par ucChar + 1 au lieu de szText[*p_wIndex + 1] ; comme
             * ucChar vaut '/', la commande E n'est jamais reconnue ici
             * EN: sic: tests the character following "/" through ucChar + 1 instead of szText[*p_wIndex + 1]; since
             * ucChar
             * is '/', command E is never recognized here */
            if (ucChar == '/' && ((ubiU8)(ucChar + 1) == 'E' || (ubiU8)(ucChar + 1) == 'e')) {
                *p_wIndex = (ubiS16)(*p_wIndex + 2);
                *p_ulCommandValue = (ubiU32)atoi(szText + *p_wIndex);
                TFMT_fn_vSkipParameter(szText, p_wIndex);
            } else {
                *p_ulCommandValue = 0;
            }
            *p_ucChar = 0;
            return szText + uwLength;
        }
        while (ucChar == '/') {
            *p_wIndex = (ubiS16)(*p_wIndex + 1);
            ucChar = (ubiU8)szText[*p_wIndex];
            if (ucChar == 'E' || ucChar == 'e') {
                *p_wIndex = (ubiS16)(*p_wIndex + 1);
                *p_ulCommandValue = (ubiU32)atoi(szText + *p_wIndex);
                TFMT_fn_vSkipParameter(szText, p_wIndex);
                *p_ucChar = 0;
                return szText + uwLength;
            }
            if (ucChar == 'D' || ucChar == 'd' || ucChar == 'P' || ucChar == 'p') {
                *p_wIndex = (ubiS16)(*p_wIndex + 1);
                **pp_ulDelay = (ubiU32)atoi(szText + *p_wIndex);
                if (ucChar == 'P' || ucChar == 'p')
                    **pp_ulDelay = (ubiU32)-(ubiS32)**pp_ulDelay;
                TFMT_fn_vSkipParameter(szText, p_wIndex);
                *p_ucChar = 0;
                return szText + uwLength;
            }
            TFMT_fn_vSkipParameter(szText, p_wIndex);
            ucChar = (ubiU8)szText[*p_wIndex];
        }

        /* état recalculé depuis le début du texte | EN: state recomputed from the beginning of the text */
        *p_wCount = -1;
        for (i = 0; i <= *p_wIndex; i++) {
            ucChar = (ubiU8)szText[i];
            if (ucChar == '/') {
                i += TFMT_lProcessFormater(p_stStatus, szText + i + 1, p_bEndOfLine, &bNoAdvance);
            } else {
                xScale = TFMT_fn_xCharScale(p_stStatus, ulRank);
                p_stStatus->xScale = xScale;
                xWidth = (p_stStatus->xCharacterWidth != 0.0f) ? p_stStatus->xCharacterWidth
                                                               : TFMT_g_a_xCharacterWidth[TFMT_fn_ucWidthIndex(ucChar)];
                *p_wCount = (ubiS16)(*p_wCount + 1);
                if (bNoAdvance)
                    bNoAdvance = 0;
                else
                    p_stStatus->xAdvance = R3_FMA(xPrevScale, xPrevWidth, p_stStatus->xAdvance);
                xPrevScale = xScale;
                ulRank++;
                xPrevWidth = xWidth;
            }
        }
        p_stStatus->xScaledAdvance = xScale * xWidth;
        p_stStatus->xX = p_stStatus->xX + p_stStatus->xAdvance;
        szText += uwLength;
    } else {
        bNoAdvance = 0;
        uwLength = (ubiU16)strlen(szText);
        ulRank = *p_uwCharCount;
        while ((ucChar = (ubiU8)*szText++) == '/')
            szText += TFMT_lProcessFormater(p_stStatus, szText, p_bEndOfLine, &bNoAdvance);
        xScale = TFMT_fn_xCharScale(p_stStatus, ulRank);
        p_stStatus->xScale = xScale;
        if (bNoAdvance)
            bNoAdvance = 0;
        else
            p_stStatus->xX = p_stStatus->xX + p_stStatus->xAdvance;
        p_stStatus->xAdvance = xScale * TFMT_fn_xCharWidth(p_stStatus, TFMT_fn_ucWidthIndex(ucChar));
        ulRank++;
        p_stStatus->xScaledAdvance = p_stStatus->xAdvance;
    }
    *p_ucChar = ucChar;
    *p_uwCharCount = (ubiU16)ulRank;
    return szText;
}

/* État de lecture remis aux valeurs par défaut (largeur maximale xMaxLineWidth) ; table des lettres : la
 * première de la famille de l'acteur ; canal de hasard réservé au premier usage
 * EN: Reading state reset to default values (maximum width xMaxLineWidth); letter table: the first of the
 * actor's family; random channel reserved on first use */
static void TFMT_fn_vInitStatus(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, MTH_tdxReal xMaxLineWidth)
{
    if (TFMT_g_ulRandomChannel == TFMT_C_ulNoRandomChannel)
        TFMT_g_ulRandomChannel = (ubiU32)RND_fn_hReserveANewHandleIndex();
    p_stStatus->xMaxLineWidth = xMaxLineWidth;
    p_stStatus->xY = 0.0f;
    p_stStatus->xX = 0.0f;
    p_stStatus->xAdvance = 0.0f;
    p_stStatus->xCharacterWidth = TFMT_g_stDefaultCharacter.xCharacterWidth;
    p_stStatus->xLineHeight = TFMT_g_stDefaultCharacter.xLineHeight;
    p_stStatus->xSize = TFMT_g_stDefaultCharacter.xSize;
    p_stStatus->xScale = 0.0f;
    p_stStatus->ucAlignment = TFMT_C_ucAlignDefault;
    p_stStatus->hLetterTable = fn_hGetObjectsTableOfFamilyByIndex(M_hEngineObject(hSO)->h_3dData->h_Family, 0);
    p_stStatus->xRandom = 0.0f;
}

/* 0x1b8920 — affichage progressif : place les lettres du texte (à partir de lStart, lLength caractères, tout le
 * texte si lLength < 0) sur les canaux de l'acteur hSO, un caractère de plus à chaque appel (*p_wIndex : -1 au
 * premier appel) ; *p_bInitChannels à 1 : liste des canaux à créer. Rend la valeur de la commande « /E…: » lue
 * (0 sinon) ; l'original range le mot entier, d'où un résultat sur 32 bits.
 * EN: progressive display: places the letters of the text (from lStart, lLength characters, the whole text if
 * lLength < 0) on the channels of actor hSO, one more character on each call (*p_wIndex: -1 on the first
 * call); *p_bInitChannels at 1: list of channels to create. Returns the value of the "/E…:" command read (0
 * otherwise); the original stores the whole word, hence a 32-bit result. */
ubiS32 TFMT_wPositionModulesAccordingToText2(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, char *szText,
                                             ubiS32 lStart, ubiS32 lLength, ubiU8 *p_bInitChannels,
                                             ubiS16 *p_wIndex, ubiU32 *p_ulDelay)
{
    tdst3dData *p_st3dData;
    char *p_cEnd;
    ubiU16 uwNbChannels = 0;
    int bFirstCall = 0;
    ubiS16 wIndex, wChannel = 0;
    ubiU16 uwCharCount;
    ubiU32 ulCommandValue = 0;
    ubiU8 ucChar, bEndOfLine;

    if (lLength < 0)
        lLength = (ubiS32)strlen(szText);
    p_cEnd = TFMT_fn_pcOffset(szText, lLength);
    if (*p_bInitChannels == 1)
        uwNbChannels = (ubiU16)strlen(szText);
    wIndex = *p_wIndex;
    if (*p_wIndex == -1) {
        wIndex = 0;
        bFirstCall = 1;
    }
    TFMT_g_lFirstLetterIndex = 0;
    szText = TFMT_fn_pcOffset(szText, lStart);
    uwCharCount = (ubiU16)lStart;
    TFMT_fn_vInitStatus(p_stStatus, hSO, 0.0f);
    p_st3dData = M_hEngineObject(hSO)->h_3dData;

    while (szText < p_cEnd && *szText != 0) {
        ubiS16 wLetter, wNbLetters;

        szText = TFMT_pszReadNextChar2(p_stStatus, hSO, szText, &ucChar, &bEndOfLine, bFirstCall, &wIndex,
                                       &ulCommandValue, &p_ulDelay, &wChannel, &uwCharCount);
        wNbLetters = (ubiS16)fn_uwGetObjectTableNumberOfelements(p_stStatus->hLetterTable);
        wLetter = TFMT_fn_wLetterIndex(ucChar);
        if (wLetter < 0 || wLetter >= wNbLetters) {
            *p_wIndex = wIndex;
            return (ubiS32)ulCommandValue;
        }
        if (*p_bInitChannels == 1) {
            tdstAChannel *hChannels;

            p_st3dData->ulNumberOfChannels = uwNbChannels;
            fn_vInitCSOList(&hChannels, uwNbChannels);
            p_st3dData->hArrayOfChannels = hChannels;
            p_st3dData->hFirstActiveChannel = hChannels;
            *p_bInitChannels = 0;
        }
        fn_vImplementChannelUpdate(hSO, wChannel, wLetter, p_stStatus->xX, p_stStatus->xY,
                                   p_stStatus->xScaledAdvance, p_stStatus->xRandom, p_stStatus->xScale);
        wChannel++;
        wIndex++;
        *p_wIndex = wIndex;
    }
    return (ubiS32)ulCommandValue;
}

/* 0x1b98c0 — place les lettres du texte (à partir de lStart, lLength caractères, tout le texte si lLength < 0)
 * sur les canaux de l'acteur hSO, ligne par ligne (largeur xMaxLineWidth, alignement « /C » à gauche, à droite
 * ou au centre, hasard « /R »). Avec d_stLines, les lettres ne sont pas placées : la position de chaque ligne y
 * est rangée (wNbLines lignes au plus). Les canaux restants reçoivent l'objet 0. Rend le nombre de lignes.
 * EN: places the letters of the text (from lStart, lLength characters, the whole text if lLength < 0) on the
 * channels of actor hSO, line by line (width xMaxLineWidth, "/C" alignment left, right or centered, "/R"
 * randomness). With d_stLines, the letters are not placed: the position of each line is stored there
 * (wNbLines lines at most). The remaining channels receive object 0. Returns the number of lines. */
ubiS16 TFMT_wPositionModulesAccordingToText(stTfmtStatus *p_stStatus, HIE_tdstSuperObject *hSO, char *szText,
                                            ubiS32 lStart, ubiS32 lLength, MTH_tdxReal xMaxLineWidth,
                                            stTfmtLineResults *d_stLines, ubiS16 wNbLines)
{
    tdstObjectsTablesList *hDstTable = M_hEngineObject(hSO)->h_3dData->h_CurrentObjectsTable;
    ubiS16 wNbObjects = (ubiS16)fn_uwGetObjectTableNumberOfelements(hDstTable);
    char *szStart = szText;
    char *p_cEnd;
    stTfmtLineResults *p_stLine = d_stLines;
    ubiU16 uwObject = 0;
    ubiS32 lNbLines = 0;

    p_cEnd = TFMT_fn_pcOffset(szText, lLength >= 0 ? lLength : (ubiS32)strlen(szText));
    TFMT_g_lFirstLetterIndex = 0;
    szText = TFMT_fn_pcOffset(szText, lStart);
    TFMT_fn_vInitStatus(p_stStatus, hSO, xMaxLineWidth);

    while (szText < p_cEnd && *szText != 0) {
        MTH_tdxReal xOffset;
        ubiS16 wNbChars = (ubiS16)TFMT_uwGetNbCharsFillingALine(p_stStatus, hSO, szText, &xOffset);

        switch ((signed char)p_stStatus->ucAlignment) {
        case TFMT_C_cAlignRight:
            xOffset = p_stStatus->xMaxLineWidth - xOffset;
            break;
        case TFMT_C_cAlignCenter:
            xOffset = (p_stStatus->xMaxLineWidth - xOffset) * 0.5f;
            break;
        default:
            xOffset = 0.0f;
            break;
        }
        if (d_stLines != NULL && wNbLines >= 0)
            p_stLine->wStart = (ubiS16)(szText - szStart);

        while (wNbChars-- != 0 && szText < p_cEnd) {
            ubiU8 ucChar, bEndOfLine;

            szText = TFMT_pszReadNextChar(p_stStatus, hSO, szText, &ucChar, &bEndOfLine);
            if (d_stLines == NULL) {
                ubiS16 wLetter = TFMT_fn_wLetterIndex(ucChar);
                ubiS16 wNbLetters = (ubiS16)fn_uwGetObjectTableNumberOfelements(p_stStatus->hLetterTable);
                tdstAChannel *d_stChannels;
                HIE_tdstSuperObject *hLetterSO;

                if (wLetter >= 0 && wLetter < wNbLetters) {
                    fn_vCopyObjectFromObjectTabletoAnother(hDstTable, p_stStatus->hLetterTable, uwObject,
                                                           (ubiU16)wLetter);
                    d_stChannels = M_hEngineObject(hSO)->h_3dData->hArrayOfChannels;
                    hLetterSO = (d_stChannels != NULL) ? d_stChannels[uwObject].hSuperObject : NULL;
                    if (hLetterSO != NULL) {
                        MAT_tdstTransformation *p_stMatrix = (MAT_tdstTransformation *)hLetterSO->hLocalMatrix;
                        MTH3D_tdstVector stPosition;
                        MTH_tdxReal xRandom;

                        xRandom = RND_fn_xGetRealRandomValue(TFMT_g_ulRandomChannel, -p_stStatus->xRandom,
                                                             p_stStatus->xRandom);
                        stPosition.xY = 0.0f;
                        stPosition.xX = xOffset + (p_stStatus->xX + xRandom);
                        xRandom = RND_fn_xGetRealRandomValue(TFMT_g_ulRandomChannel, -p_stStatus->xRandom,
                                                             p_stStatus->xRandom);
                        stPosition.xZ = p_stStatus->xY + xRandom;
                        if (p_stMatrix->eType == MAT_C_ucIdentityMatrix)
                            p_stMatrix->eType = MAT_C_ucTranslation;
                        p_stMatrix->stTransformMatrix.stCol_3.xX = stPosition.xX;
                        p_stMatrix->stTransformMatrix.stCol_3.xY = stPosition.xY;
                        p_stMatrix->stTransformMatrix.stCol_3.xZ = stPosition.xZ;
                        p_stMatrix->stTransformMatrix.stCol_3.xW = 1.0f;
                        if (R3_BitsFloat(R3_FloatBits(p_stStatus->xSize - 1.0f) & 0x7FFFFFFFu)
                            > TFMT_C_xScaleTolerance) {
                            MTH3D_tdstVector stScale;

                            stScale.xX = p_stStatus->xSize;
                            stScale.xY = p_stStatus->xSize;
                            stScale.xZ = p_stStatus->xSize;
                            MAT_fn_vSetScale(p_stMatrix, &stScale);
                        }
                    }
                }
            }
            uwObject++;
        }

        if (d_stLines != NULL && wNbLines >= 0) {
            p_stLine->wEnd = (ubiS16)(szText - szStart);
            p_stLine->xOffsetX = xOffset;
            p_stLine->xOffsetY = 0.0f;
            p_stLine->xY = p_stStatus->xY;
        }
        if (szText < p_cEnd) {
            if (*szText == '/') {
                ubiU8 ucChar, bEndOfLine;

                do
                    szText = TFMT_pszReadNextChar(p_stStatus, hSO, szText, &ucChar, &bEndOfLine);
                while (bEndOfLine == 0);
            } else {
                p_stStatus->xY = p_stStatus->xY - p_stStatus->xLineHeight;
                p_stStatus->xAdvance = 0.0f;
                p_stStatus->xX = 0.0f;
            }
        }
        wNbLines--;
        p_stLine++;
        lNbLines++;
    }
    for (; (ubiS16)uwObject < wNbObjects; uwObject++)
        fn_vCopyObjectFromObjectTabletoAnother(hDstTable, p_stStatus->hLetterTable, uwObject, 0);
    return (ubiS16)lNbLines;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 TFMT_g_a_bTextSlotFree[TFMT_C_ucNbTextSlots];   /* données+0x256c80 */
HIE_tdstSuperObject *TFMT_g_a_hTextSuperObject[TFMT_C_ucNbTextSlots];   /* données+0x256cf8 */
TFMT_tdstTextAffiche TFMT_g_a_stTextAffiche[TFMT_C_ucNbTextSlots];   /* données+0x256d70 */
MTH_tdxReal TFMT_g_a_xCharacterWidth[TFMT_C_ulNbCharacters];   /* données+0x256878 */
MTH_tdxReal TFMT_g_a_xScale[TFMT_C_ulNbCharacters];   /* données+0x2567b0 */
ubiS32 TFMT_g_lFirstLetterIndex;   /* données+0x256c78 */
ubiS32 TFMT_g_lNbScales;   /* données+0x2567a8 */
TFMT_tdstDefaultCharacter TFMT_g_stDefaultCharacter = {0, 0x1.0000000000000p+1f};   /* données+0x12248 */
ubiU32 TFMT_g_ulRandomChannel = 0xffffffffu;   /* données+0x4588 */
#endif /* R3_NATIVE */
