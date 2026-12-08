/*
 * tfmt.c — module TFMT : emplacements des textes affichés, lettres des acteurs « texte », largeur d'une ligne.
 * Globales : src/tfmt/globals.tsv.
 */
#include "tfmt.h"

/* Types de l'objet lié à un super-objet « lettre » (supposés) */
#define TFMT_C_ulTypeEmpty 1                  /* pas d'objet physique */
#define TFMT_C_ulTypePhysicalObject 8

#define TFMT_C_xUnlimitedLineWidth 1000.0f

extern ubiS32 TFMT_g_a_bTextSlotFree[TFMT_C_ucNbTextSlots];         /* supposé : non nul = libre */
extern HIE_tdstSuperObject *TFMT_g_a_hTextSuperObject[TFMT_C_ucNbTextSlots];
extern ubiS32 TFMT_g_lFirstLetterIndex;       /* index de la première lettre dans la table d'objets */
extern TFMT_tdstDefaultCharacter TFMT_g_stDefaultCharacter;
extern MTH_tdxReal TFMT_g_a_xCharacterWidth[TFMT_C_ulNbCharacters]; /* supposé */

/* 0x1b85e0 : prend le premier emplacement libre et renvoie son numéro (30 s'il n'y en a pas) */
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

/* 0x1b8660 : emplacement du texte affiché par hSO (30 s'il n'y en a pas) */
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
 * étendus (>= 160) rapprochés des lettres, -1 pour un caractère de contrôle. */
static ubiS16 TFMT_fn_wLetterIndex(ubiU8 ucLetter)
{
    ubiU8 ucRank;

    if (ucLetter < ' ')
        return -1;
    if (ucLetter >= 'a' && ucLetter <= 'z')
        ucRank = ucLetter - 64;               /* 'a' -> 33, comme 'A' */
    else if (ucLetter >= 'A' && ucLetter <= 'Z')
        ucRank = ucLetter - 32;
    else if (ucLetter >= 160)
        ucRank = ucLetter - 64;
    else
        ucRank = ucLetter - 32;
    return (ubiS16)(ucRank + TFMT_g_lFirstLetterIndex);
}

/* 0x1b87a0 : la lettre numéro ucCharIndex de l'acteur texte hSO devient l'objet de la lettre ucLetter */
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

/* Copie champ par champ d'un état de lecture (sans memcpy, absent du banc) */
static void TFMT_fn_vCopyStatus(stTfmtStatus *p_stDst, const stTfmtStatus *p_stSrc)
{
    ubiS32 i;

    p_stDst->xMaxLineWidth = p_stSrc->xMaxLineWidth;
    for (i = 0; i < 4; i++)
        p_stDst->a_xUnknown04[i] = p_stSrc->a_xUnknown04[i];
    p_stDst->xCharacterWidth = p_stSrc->xCharacterWidth;
    for (i = 0; i < 4; i++)
        p_stDst->a_xUnknown18[i] = p_stSrc->a_xUnknown18[i];
    p_stDst->ulUnknown28 = p_stSrc->ulUnknown28;
    p_stDst->ucUnknown2c = p_stSrc->ucUnknown2c;
}

/* 0x1b9dd0 : nombre de caractères de szText qui tiennent sur une ligne, et leur largeur (*p_xWidth) ;
 * l'état de lecture est rendu inchangé. */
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

/* 0x1ba330 : valeurs par défaut des caractères (tailles négatives ignorées) et largeur commune xWidth */
void TFMT_vSetDefaultValuesCharacter(MTH_tdxReal xWidth, MTH_tdxReal xSizeX, MTH_tdxReal xSizeY)
{
    ubiS32 i;

    TFMT_g_stDefaultCharacter.xUnknown00 = 0.0f;
    if (!(xSizeX < 0.0f))
        TFMT_g_stDefaultCharacter.xSizeX = xSizeX;
    if (!(xSizeY < 0.0f))
        TFMT_g_stDefaultCharacter.xSizeY = xSizeY;
    for (i = TFMT_C_ulNbCharacters - 1; i >= 0; i--)
        TFMT_g_a_xCharacterWidth[i] = xWidth;
}

/* ===================================================================================================== *
 * Tables d'échelle et d'espacement, emplacements des textes affichés (lot jeu)
 * ===================================================================================================== */

extern MTH_tdxReal TFMT_g_a_xScale[TFMT_C_ulNbCharacters];
extern ubiS32 TFMT_g_lNbScales;
extern TFMT_tdstTextAffiche TFMT_g_a_stTextAffiche[TFMT_C_ucNbTextSlots];
extern char TFMT_g_szValueSeparator[];       /* ":" (section de code) */

#define TFMT_C_xThousand 1000.0f

/* Lit « v0:v1:… » (millièmes) dans a_xTable ; le séparateur est remis après chaque valeur sauf la première.
 * Rend le nombre de valeurs lues. */
static ubiS32 TFMT_fn_lReadTable(char *szValues, MTH_tdxReal *a_xTable)
{
    char *szToken;
    ubiS32 lCount;

    szToken = strtok(szValues, TFMT_g_szValueSeparator);
    a_xTable[0] = (MTH_tdxReal)atol(szToken) / TFMT_C_xThousand;
    lCount = 1;
    while (szToken != NULL && lCount < (ubiS32)TFMT_C_ulNbCharacters) {
        szToken = strtok(NULL, TFMT_g_szValueSeparator);
        if (szToken == NULL)
            break;
        a_xTable[lCount] = (MTH_tdxReal)atol(szToken) / TFMT_C_xThousand;
        lCount++;
        szToken[-1] = ':';
    }
    return lCount;
}

/* 0x1b82a0 — échelles par caractère (millièmes séparés par « : ») */
void TFMT_vUpdateScaleTable(char *szValues)
{
    TFMT_g_lNbScales = TFMT_fn_lReadTable(szValues, TFMT_g_a_xScale);
}

/* 0x1b83d0 — largeurs des caractères (millièmes séparés par « : ») */
void TFMT_vUpdateSpacingTable(char *szValues)
{
    TFMT_fn_lReadTable(szValues, TFMT_g_a_xCharacterWidth);
}

/* 0x1b84f0 — libère l'emplacement du texte affiché par hSuperObject. r3 en sortie (rien d'utile) : le résultat de
 * memset (l'adresse de l'emplacement libéré), ou hSuperObject s'il n'y en a pas ; l'octet de poids faible est rendu tel quel. */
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
            return (ubiU8)(ubiU32)p_vResult;
        }
    }
    return (ubiU8)(ubiU32)hSuperObject;
}

/* 0x1b86f0 — tous les emplacements libres */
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
