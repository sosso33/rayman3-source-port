/*
 * erm.c — module Erm : mise à jour, effacement et lecture de la dernière erreur d'un canal ; boîte de message.
 * Globales : src/erm/globals.tsv et src/ai_interp/globals.tsv (Erm_g_a_stLastError, Erm_g_p_fnCallBackForExit).
 * EN: erm.c — Erm module: update, clearing and reading of the last error of a channel; message box.
 * Globals: src/erm/globals.tsv and src/ai_interp/globals.tsv (Erm_g_a_stLastError, Erm_g_p_fnCallBackForExit).
 */
#include "erm.h"

#define Erm_C_ulMB_SETFOREGROUND 0x10000     /* MB_SETFOREGROUND de Win32 | EN: Win32 MB_SETFOREGROUND */
#define Erm_C_ulMB_OKCANCEL_YESNOCANCEL 5    /* styles avec un bouton « annuler » (MB_OKCANCEL | MB_YESNOCANCEL)
                                              * EN: styles with a "cancel" button (MB_OKCANCEL | MB_YESNOCANCEL) */
#define Erm_C_lIDOK 1
#define Erm_C_lVK_ESCAPE 27
#define Erm_C_lBlinkStep 5                   /* variation de la transparence du texte clignotant par image
                                              * EN: per-frame variation of the blinking text's transparency */
#define Erm_C_lBlinkMax 244
#define Erm_C_lBlinkMin 164

extern Erm_tdstLastError Erm_g_a_stLastError[Erm_C_ucNbOfErrorChannel];
extern void (*Erm_g_p_fnCallBackForExit)(void);
extern void *WinMain_g_hMainWindow;
extern char Erm_g_szMessageBoxLine2[];
extern char Erm_g_szMessageBoxLine3[];
extern ubiS32 Erm_g_lBlinkAlpha;
extern ubiS32 Erm_g_bBlinkIncreasing;

/* 0xa0020 — vide dans cette version | EN: empty in this version */
void Erm_fn_v_PrintErrMsgWithPersonalMsg(char *szHeader, char *szMessage, char *szPersonalMsg)
{
}

/* 0xa0070 — vide dans cette version | EN: empty in this version */
void Erm_fn_v_PrintErrMsg(char *szHeader, char *szMessage)
{
}

/* 0xa00b0 — vide dans cette version | EN: empty in this version */
void Erm_fn_v_Printsz(char *szString)
{
}

/* Entrée du canal ulChannel, ou première entrée libre (Erm_C_ucNbOfErrorChannel si aucune)
 * EN: Entry of channel ulChannel, or first free entry (Erm_C_ucNbOfErrorChannel if none) */
static ubiU8 Erm_fn_ucFindChannel(ubiU32 ulChannel)
{
    ubiU8 i;

    for (i = 0; i < Erm_C_ucNbOfErrorChannel && Erm_g_a_stLastError[i].uwErrorNumber != 0
                && ulChannel != Erm_g_a_stLastError[i].ulChannel;
         i++)
        ;
    return i;
}

/* 0xa0330 — note l'erreur uwErrorNumber du module ucModuleId pour le canal ulChannel. Une erreur de numéro
 * inférieur à uwFatalErrorLast est fatale : la fonction de sortie (Erm_g_p_fnCallBackForExit) est appelée. Plus
 * de canal libre : message, puis fonction de sortie
 * EN: records error uwErrorNumber of module ucModuleId for channel ulChannel. An error with a number below
 * uwFatalErrorLast is fatal: the exit function (Erm_g_p_fnCallBackForExit) is called. No more free
 * channel: message, then exit function */
void Erm_fn_v_UpdateLastError(ubiU16 uwFatalErrorLast, ubiU8 ucModuleId, ubiU32 ulChannel, ubiU16 uwErrorNumber,
                              ubiS32 lDebugLevel, ubiU8 ucOpenInfoWindow, ubiU8 ucStopForDebug,
                              char *szPersonalMsg)
{
    ubiU8 i = Erm_fn_ucFindChannel(ulChannel);
    Erm_tdstLastError *p_stError = i < Erm_C_ucNbOfErrorChannel ? &Erm_g_a_stLastError[i] : NULL;

    if (p_stError == NULL) {
        Erm_fn_v_PrintErrMsg("Error in the Erm:",
                             "There is no more Channel error to raise the new error.\n"
                             "Perhaps the constant C_ucErmNbOfErrorChannel is too low.");
        if (Erm_g_p_fnCallBackForExit != NULL)
            Erm_g_p_fnCallBackForExit();
        return;
    }
    if (p_stError->uwErrorNumber != 0)
        Erm_fn_v_PrintErrMsg("Strange!\nThe last error was never treated", "");
#ifdef R3_NATIVE /* messages vides dans cette version : erreur rendue visible dans le journal
                  * EN: messages empty in this version: error made visible in the log */
    printf("[erm] error %u module %u channel %u%s%s%s\n", (unsigned)uwErrorNumber, (unsigned)ucModuleId,
           (unsigned)ulChannel, uwErrorNumber < uwFatalErrorLast ? " : fatale (fin du jeu)" : " : avertissement",
           szPersonalMsg ? " : " : "", szPersonalMsg ? szPersonalMsg : "");
#endif
    p_stError->uwErrorNumber = uwErrorNumber;
    p_stError->ucModuleId = ucModuleId;
    p_stError->ulChannel = ulChannel;
    if (uwErrorNumber < uwFatalErrorLast) {
        if (szPersonalMsg == NULL)
            Erm_fn_v_PrintErrMsg("Fatale error: ", "");
        else
            Erm_fn_v_PrintErrMsgWithPersonalMsg("\nFatale error: ", "", szPersonalMsg);
        if (Erm_g_p_fnCallBackForExit != NULL)
            Erm_g_p_fnCallBackForExit();
    } else {
        if (szPersonalMsg == NULL)
            Erm_fn_v_PrintErrMsg("Warning error: ", "");
        else
            Erm_fn_v_PrintErrMsgWithPersonalMsg("Warning error: ", "", szPersonalMsg);
    }
}

/* 0xa04d0 — efface l'erreur du canal ulChannel et tasse les entrées suivantes
 * EN: clears the error of channel ulChannel and compacts the following entries */
void Erm_fn_ClearLastError(ubiU32 ulChannel)
{
    ubiU8 i = Erm_fn_ucFindChannel(ulChannel);
    ubiU8 j;
    Erm_tdstLastError *p_stError;

    if (!(i < Erm_C_ucNbOfErrorChannel) || Erm_g_a_stLastError[i].uwErrorNumber == 0) {
        Erm_fn_v_PrintErrMsg("Explicit request for clear of the last error.\n But there is no error !", "");
        return;
    }
    p_stError = &Erm_g_a_stLastError[i];
    p_stError->uwErrorNumber = 0;
    p_stError->ulChannel = 0;
    Erm_fn_v_PrintErrMsg("Explicit request for clear of the last error", "");
    for (j = (ubiU8)(i + 1); j < Erm_C_ucNbOfErrorChannel && Erm_g_a_stLastError[j].uwErrorNumber != 0; j++) {
        p_stError = &Erm_g_a_stLastError[j];
        Erm_g_a_stLastError[j - 1].uwErrorNumber = p_stError->uwErrorNumber;
        Erm_g_a_stLastError[j - 1].ucModuleId = p_stError->ucModuleId;
        Erm_g_a_stLastError[j - 1].ulChannel = p_stError->ulChannel;
        p_stError->uwErrorNumber = 0;
        p_stError->ulChannel = 0;
    }
}

/* 0xa0630 — numéro de la dernière erreur du canal ulChannel (0 : aucune)
 * EN: number of the last error of channel ulChannel (0: none) */
ubiU16 Erm_fn_uwCheckError(ubiU8 ucModuleId, ubiU32 ulChannel)
{
    char szMessage[512];                     /* jamais rempli : le message n'est plus composé dans cette version
                                              * EN: never filled: the message is no longer composed in this version */
    ubiU8 i = Erm_fn_ucFindChannel(ulChannel);
    Erm_tdstLastError *p_stError;

    if (!(i < Erm_C_ucNbOfErrorChannel))
        return 0;
    p_stError = &Erm_g_a_stLastError[i];
    if (ulChannel == p_stError->ulChannel && Erm_g_a_stLastError[i].uwErrorNumber != 0
        && ucModuleId != p_stError->ucModuleId)
        Erm_fn_v_PrintErrMsg(szMessage, "");
    return Erm_g_a_stLastError[i].uwErrorNumber;
}

/* 0xa0130 — boîte de message. Si le texte peut s'afficher à l'écran (TXT_vAfficheSimple2), il y est dessiné
 * avec, pour les styles à bouton « annuler », deux lignes de plus (la seconde clignote) ; la réponse est alors
 * « annuler » (2) si Échap est enfoncé, « OK » (1) sinon. Sinon : MessageBoxA du système
 * EN: message box. If the text can be shown on screen (TXT_vAfficheSimple2), it is drawn there with, for styles
 * with a "cancel" button, two more lines (the second blinks); the answer is then "cancel" (2) if Escape is
 * pressed, "OK" (1) otherwise. Otherwise: the system's MessageBoxA */
ubiS32 Erm_fn_iMessageBox(char *szText, char *szTitle, ubiU32 ulStyle)
{
    char szLine[136];
    ubiS32 lAlpha;

    GLI_DRV_vClearDevice(1, 1, 0);
    if (!TXT_vAfficheSimple2(szText, 100.0f, 200.0f, 0.0f, 0xffffffff))
        return MessageBoxA(WinMain_g_hMainWindow, szText, szTitle, ulStyle | Erm_C_ulMB_SETFOREGROUND);
    if ((ulStyle & Erm_C_ulMB_OKCANCEL_YESNOCANCEL) == 0)
        return Erm_C_lIDOK;
    TXT_vAfficheSimple2(Erm_g_szMessageBoxLine2, 100.0f, 280.0f, 0.0f, 0xffffffff);
    if (Erm_g_bBlinkIncreasing != 0) {
        lAlpha = Erm_g_lBlinkAlpha + Erm_C_lBlinkStep;
        Erm_g_lBlinkAlpha = lAlpha;
        if (lAlpha > Erm_C_lBlinkMax)
            Erm_g_bBlinkIncreasing = 0;
    } else {
        lAlpha = Erm_g_lBlinkAlpha - Erm_C_lBlinkStep;
        Erm_g_lBlinkAlpha = lAlpha;
        if (lAlpha < Erm_C_lBlinkMin)
            Erm_g_bBlinkIncreasing = 1;
    }
    sprintf(szLine, "\\jc\\z%d:%s", lAlpha, Erm_g_szMessageBoxLine3);
    TXT_vAfficheSimple2(szLine, 180.0f, 360.0f, 0.0f, 0xffffffff);
    GLI_DRV_vFlipDeviceWithSyncro();
    IPT_fn_vReadInput(0);
    return (((ubiU32)(ubiS32)GetAsyncKeyState(Erm_C_lVK_ESCAPE) >> 15) & 1) + Erm_C_lIDOK;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
ubiS32 Erm_g_bBlinkIncreasing = 1;   /* données+0xf93c */
ubiS32 Erm_g_lBlinkAlpha = 204;   /* données+0xf938 */
char Erm_g_szMessageBoxLine2[64];   /* données+0x189a30 */
char Erm_g_szMessageBoxLine3[64];   /* données+0x1899f0 */
void *WinMain_g_hMainWindow;   /* données+0x20a8b4 */
#endif /* R3_NATIVE */
