/*
 * credits.c — fonction de l'IA qui gère le générique (Credits.txt) : lecture de l'en-tête et allocation des
 * lignes (377), chargement d'un chapitre (378), recherche d'une ligne ou d'un titre de page (379).
 *
 * Fichier (texte) : un en-tête « \1N … \2N … \3N … \4N » (valeurs rangées dans AI_g_stCreditsInfo), des
 * chapitres « \cN », dans un chapitre des pages « \pN », des titres « \tN:… » et des sous-titres « \sN:… ».
 *
 * EN: credits.c — AI function that handles the credits (Credits.txt): reading the header and allocating the
 * lines (377), loading a chapter (378), looking up a line or a page title (379).
 *
 * File (text): a header "\1N … \2N … \3N … \4N" (values stored in AI_g_stCreditsInfo), chapters
 * "\cN", within a chapter pages "\pN", titles "\tN:…" and subtitles "\sN:…".
 */
#include "ai_fn1.h"
#include "../platform/r3_port.h"

char *fn_szGetGameDataPath(void);

typedef struct AI_tdstCreditsInfo {
    ubiU32 ulNbChapters;                      /* +0x00 nombre de « \c » du fichier
                                               * EN: +0x00 number of "\c" in the file */
    ubiU32 a_ulHeader[4];                     /* +0x04 valeurs de \1 à \4 ; \3 : longueur d'une ligne
                                               * EN: +0x04 values of \1 to \4; \3: length of a line */
} AI_tdstCreditsInfo;

extern char AI_g_szCreditsPath[256];
extern ubiU32 AI_g_ulCreditsNbLines;
extern AI_tdstCreditsInfo AI_g_stCreditsInfo;
extern char **AI_g_d_szCreditsLines;

#define AI_C_eFuncCreditsInit 377
#define AI_C_eFuncCreditsLoadChapter 378
#define AI_C_eFuncCreditsFind 379
#define AI_C_szCreditsFile "\\Credits.txt"
#define AI_C_lCreditsBufferSize 100           /* lecture par blocs de 100 octets | EN: reading in blocks of 100 bytes */
#define AI_C_lCreditsOverlap 10               /* l'en-tête est lu par blocs qui se recouvrent de 10 octets
                                               * EN: the header is read in blocks that overlap by 10 bytes */
#define AI_C_cCreditsCommand '\\'
#define AI_C_ulCreditsLineLength (AI_g_stCreditsInfo.a_ulHeader[2])
#define AI_C_ucHMUChannelAI 1
/* Type du résultat (7, comme l'original) | EN: Result type (7, like the original) */
#define AI_C_eGetSetTypeCredits AI_C_eGetSetTypeTime

/* Argument entier (un réel est tronqué) | EN: Integer argument (a float is truncated) */
static ubiS32 fn_lParamToLong(tdstGetSetParam *p_stParam)
{
    if (p_stParam->eType == AI_C_eGetSetTypeReal)
        return R3_FloatToS32(p_stParam->uParam.xValue);
    return p_stParam->uParam.lValue;
}

static void fn_vSetResult(tdstGetSetParam *p_stParam, ubiU32 ulValue)
{
    p_stParam->uParam.lValue = (ubiS32)ulValue;
    p_stParam->eType = AI_C_eGetSetTypeCredits;
}

/* Copie d'une valeur de lSize octets, comme CodeWarrior la développe (1, 2, 4, 8 octets ; sinon BlockMoveData)
 * EN: Copy of a value of lSize bytes, as CodeWarrior expands it (1, 2, 4, 8 bytes; otherwise BlockMoveData) */
static void fn_vCopyBySize(void *p_vDst, const void *p_vSrc, ubiS32 lSize)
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

static ubiU8 fn_bIsCommand(const char *szText, char cCommand)
{
    return szText[0] == AI_C_cCreditsCommand && szText[1] == cCommand;
}

/* Ligne (relue dans la table à chaque accès, comme l'original)
 * EN: Line (reread from the table at each access, like the original) */
static char *fn_szLine(ubiU32 ulLine)
{
    return (*(char **volatile *)&AI_g_d_szCreditsLines)[ulLine];
}

/* 377 : lit l'en-tête du fichier (valeurs \1, \2… dans l'ordre) et compte les chapitres, puis alloue les
 * lignes ; rend le nombre de chapitres
 * EN: 377: reads the file header (values \1, \2… in order) and counts the chapters, then allocates the
 * lines; returns the number of chapters */
static void fn_vCreditsInit(tdstGetSetParam *p_stParam)
{
    char a_cBuffer[AI_C_lCreditsBufferSize];
    R3_FILE *p_stFile;
    ubiU32 *p_ulHeader;                       /* sic : pas de borne, une 5e valeur écraserait AI_g_d_szCreditsLines
                                               * EN: sic: no bound, a 5th value would overwrite AI_g_d_szCreditsLines */
    ubiU32 ulNext = 1, ulRead, ulPos;
    char *p_cChar;
    ubiU32 ulLine;

    strcpy(AI_g_szCreditsPath, fn_szGetGameDataPath());
    strcat(AI_g_szCreditsPath, AI_C_szCreditsFile);
    p_stFile = fopen(AI_g_szCreditsPath, "r");
    AI_g_stCreditsInfo.ulNbChapters = 0;
    ulRead = (ubiU32)fread(a_cBuffer, 1, AI_C_lCreditsBufferSize, p_stFile);
    p_ulHeader = AI_g_stCreditsInfo.a_ulHeader;
    while (ulRead > AI_C_lCreditsOverlap) {
        p_cChar = a_cBuffer;
        for (ulPos = 0; ulPos < ulRead - AI_C_lCreditsOverlap; ulPos++, p_cChar++) {
            if (*p_cChar == AI_C_cCreditsCommand && ulNext == (ubiU32)atoi(p_cChar + 1)) {
                *p_ulHeader++ = (ubiU32)atoi(p_cChar + 3);
                ulNext++;
            }
            if (fn_bIsCommand(p_cChar, 'c'))
                AI_g_stCreditsInfo.ulNbChapters++;
        }
        fseek(p_stFile, -AI_C_lCreditsOverlap, 1);
        ulRead = (ubiU32)fread(a_cBuffer, 1, AI_C_lCreditsBufferSize, p_stFile);
    }
    fclose(p_stFile);
    AI_g_ulCreditsNbLines = AI_g_stCreditsInfo.a_ulHeader[3]
                            + AI_g_stCreditsInfo.a_ulHeader[0]
                                  * (AI_g_stCreditsInfo.a_ulHeader[3] + AI_g_stCreditsInfo.a_ulHeader[1] + 1);
    AI_g_d_szCreditsLines = HMU_fn_p_vMalloc(AI_g_ulCreditsNbLines * sizeof(char *), AI_C_ucHMUChannelAI);
    for (ulLine = 0; ulLine < AI_g_ulCreditsNbLines; ulLine++) {
        char *szLine = HMU_fn_p_vMalloc(AI_C_ulCreditsLineLength + 1, AI_C_ucHMUChannelAI);

        AI_g_d_szCreditsLines[ulLine] = szLine;
    }
    fn_vSetResult(p_stParam, AI_g_stCreditsInfo.ulNbChapters);
}

/* États de la lecture d'un chapitre | EN: States of the reading of a chapter */
#define AI_C_ucCreditsSearch 0                /* recherche du « \c » du chapitre
                                               * EN: looking for the "\c" of the chapter */
#define AI_C_ucCreditsRewind 1                /* « \c » trouvé : relu depuis son début (numéro complet)
                                               * EN: "\c" found: reread from its start (complete number) */
#define AI_C_ucCreditsCopy 2                  /* dans le chapitre : lignes recopiées jusqu'au « \c » suivant
                                               * EN: in the chapter: lines copied up to the next "\c" */

/* Lecture du chapitre ulChapter dans les lignes (vidées d'abord)
 * EN: Reading of chapter ulChapter into the lines (emptied first) */
static void fn_vCreditsReadChapter(ubiU32 ulChapter)
{
    char a_cBuffer[AI_C_lCreditsBufferSize];
    R3_FILE *p_stFile;
    ubiU8 ucState = AI_C_ucCreditsSearch, bEnd = 0;
    ubiU32 ulLineOffset = 0, ulNbLines = 0, ulColumn = 0, ulLine, ulChar;
    ubiS32 lRead, lFilePos, lPos;
    char *p_cChar, cChar;

    for (ulLine = 0; (ubiS32)ulLine < (ubiS32)AI_g_ulCreditsNbLines; ulLine++)
        for (ulChar = 0; ulChar <= AI_C_ulCreditsLineLength; ulChar++)
            fn_szLine(ulLine)[ulChar] = 0;
    p_stFile = fopen(AI_g_szCreditsPath, "r");
    lRead = (ubiS32)fread(a_cBuffer, 1, AI_C_lCreditsBufferSize, p_stFile);
    lFilePos = lRead;                         /* position du fichier après le bloc
                                               * EN: file position after the block */
    while (lRead != 0 && !bEnd) {
        p_cChar = a_cBuffer;
        /* tout le bloc sauf le dernier octet (relu au bloc suivant), sauf pour le dernier bloc
         * EN: the whole block except the last byte (reread in the next block), except for the last block */
        for (lPos = 0; lPos < lRead - 1 || (lRead < AI_C_lCreditsBufferSize && lPos < lRead); lPos++, p_cChar++) {
            if (ucState == AI_C_ucCreditsCopy) {
                if (lRead > 1 && fn_bIsCommand(p_cChar, 'c')) {
                    bEnd = 1;
                    break;
                }
                cChar = *p_cChar;
                if (cChar == '\n') {
                    if (ulColumn != 0 || ulNbLines == 0) {   /* lignes vides consécutives ignorées
                                                              * EN: consecutive empty lines ignored */
                        ulColumn = 0;
                        ulLineOffset += sizeof(char *);
                        ulNbLines++;
                    }
                } else if (ulNbLines != 0 && ulNbLines <= AI_g_ulCreditsNbLines
                           && ulColumn < AI_C_ulCreditsLineLength) {
                    fn_szLine(ulLineOffset / sizeof(char *) - 1)[ulColumn] = cChar;
                    ulColumn++;
                }
            } else if (fn_bIsCommand(p_cChar, 'c')) {
                if (ucState == AI_C_ucCreditsSearch) {
                    /* relit depuis le « \c » pour avoir le numéro en entier
                     * EN: rereads from the "\c" to get the whole number */
                    lFilePos = lFilePos + (lPos - lRead) - 2;
                    fseek(p_stFile, lFilePos, 0);
                    ucState = AI_C_ucCreditsRewind;
                    break;
                }
                ucState = ulChapter == (ubiU32)atoi(p_cChar + 2) ? AI_C_ucCreditsCopy : AI_C_ucCreditsSearch;
            }
        }
        if (lRead != AI_C_lCreditsBufferSize && ucState != AI_C_ucCreditsRewind)
            break;
        fseek(p_stFile, -1, 1);
        lFilePos--;
        lRead = (ubiS32)fread(a_cBuffer, 1, AI_C_lCreditsBufferSize, p_stFile);
        lFilePos += lRead;
    }
    fclose(p_stFile);
}

/* 378 : charge le chapitre (argument 1) puis copie dans le texte (argument 3) ce qui suit le « : » du titre
 * « \t » de numéro donné (argument 2) ; rend le nombre de pages « \p » numérotées dans l'ordre
 * EN: 378: loads the chapter (argument 1) then copies into the text (argument 3) what follows the ":" of the title
 * "\t" of given number (argument 2); returns the number of "\p" pages numbered in order */
static tdstNodeInterpret *fn_p_stCreditsLoadChapter(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                    tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiU32 ulChapter, ulTitle, ulNbPages = 0, ulLine;
    char *szDst, *szLine;
    ubiS32 lChar;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulChapter = (ubiU32)fn_lParamToLong(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulTitle = (ubiU32)fn_lParamToLong(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    szDst = FON_fn_szGetTextPointerForHandle(stParam.uParam.lValue);
    fn_vCreditsReadChapter(ulChapter);
    for (ulLine = 0; ulLine < AI_g_ulCreditsNbLines; ulLine++) {
        szLine = fn_szLine(ulLine);
        if (fn_bIsCommand(szLine, 'p') && ulNbPages + 1 == (ubiU32)atoi(szLine + 2))
            ulNbPages++;
        szLine = fn_szLine(ulLine);
        if (fn_bIsCommand(szLine, 't') && ulTitle == (ubiU32)atoi(szLine + 2)) {
            for (lChar = 2; lChar < (ubiS32)AI_C_ulCreditsLineLength; lChar++) {
                szLine = fn_szLine(ulLine);
                if (szLine[lChar] == ':')
                    fn_vCopyBySize(szDst, szLine + lChar + 1, (ubiS32)AI_C_ulCreditsLineLength);
            }
        }
    }
    fn_vSetResult(p_stParam, ulNbPages);
    return p_stNode;
}

/* 379 : dans la page « \p » de numéro donné (argument 1), copie dans le texte (argument 4) la n-ième ligne
 * ordinaire (n : argument 3), ou, si n est nul, ce qui suit le « : » du sous-titre « \s » de numéro donné
 * (argument 2) ; rend le nombre de lignes ordinaires parcourues jusqu'à la page suivante
 * EN: 379: in the "\p" page of given number (argument 1), copies into the text (argument 4) the n-th ordinary
 * line (n: argument 3), or, if n is zero, what follows the ":" of the "\s" subtitle of given number
 * (argument 2); returns the number of ordinary lines traversed up to the next page */
static tdstNodeInterpret *fn_p_stCreditsFind(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                             tdstGetSetParam *p_stParam)
{
    tdstGetSetParam stParam = {{0}, 0};
    ubiU32 ulPage, ulSubTitle, ulWantedLine, ulNbLines = 0, ulLine, ulChar;
    ubiU8 bInPage = 0;
    char *szDst, *szLine;

    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulPage = (ubiU32)fn_lParamToLong(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulSubTitle = (ubiU32)fn_lParamToLong(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    ulWantedLine = (ubiU32)fn_lParamToLong(&stParam);
    p_stNode = fn_p_stEvalTree(hSO, p_stNode, &stParam);
    szDst = FON_fn_szGetTextPointerForHandle(stParam.uParam.lValue);
    for (ulLine = 0; ulLine < AI_g_ulCreditsNbLines; ulLine++) {
        szLine = fn_szLine(ulLine);
        if (!bInPage) {
            if (fn_bIsCommand(szLine, 'p') && ulPage == (ubiU32)atoi(szLine + 2))
                bInPage = 1;
        } else if (szLine[0] == AI_C_cCreditsCommand) {
            if (szLine[1] == 'p')
                break;
            if (ulWantedLine == 0 && szLine[1] == 's' && ulSubTitle == (ubiU32)atoi(szLine + 2)) {
                for (ulChar = 2; ulChar < AI_C_ulCreditsLineLength; ulChar++) {
                    szLine = fn_szLine(ulLine);
                    if (szLine[ulChar] == ':')
                        fn_vCopyBySize(szDst, szLine + ulChar + 1, (ubiS32)AI_C_ulCreditsLineLength);
                }
            }
        } else {
            ulNbLines++;
            if (ulNbLines == ulWantedLine)
                fn_vCopyBySize(szDst, szLine, (ubiS32)AI_C_ulCreditsLineLength);
        }
    }
    fn_vSetResult(p_stParam, ulNbLines);
    return p_stNode;
}

/* 0x3eef0 — générique (377 à 379, voir plus haut) ; autre identifiant : rien
 * EN: credits (377 to 379, see above); other identifier: nothing */
tdstNodeInterpret *fn_p_stCreditsManagementFunctions(HIE_tdstSuperObject *hSO, tdstNodeInterpret *p_stNode,
                                                     tdstGetSetParam *p_stParam)
{
    switch (p_stNode[-1].lParam) {
    case AI_C_eFuncCreditsInit:
        fn_vCreditsInit(p_stParam);
        break;
    case AI_C_eFuncCreditsLoadChapter:
        p_stNode = fn_p_stCreditsLoadChapter(hSO, p_stNode, p_stParam);
        break;
    case AI_C_eFuncCreditsFind:
        p_stNode = fn_p_stCreditsFind(hSO, p_stNode, p_stParam);
        break;
    }
    return p_stNode;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
char **AI_g_d_szCreditsLines;   /* données+0x16ba60 */
AI_tdstCreditsInfo AI_g_stCreditsInfo;   /* données+0x16ba4c */
char AI_g_szCreditsPath[256];   /* données+0x16b948 */
ubiU32 AI_g_ulCreditsNbLines;   /* données+0x16ba48 */
#endif /* R3_NATIVE */
