/*
 * m2d_init.c — module M2D (menu 2D) : liste des sauvegardes de la page de chargement, table des commandes
 * redéfinissables.
 * Types et globales partagés avec src/ai_engine (menu2d.c, menu.c) ; vue des commandes : m2d_pages.h.
 *
 * EN: m2d_init.c — M2D module (2D menu): list of saves of the loading page, table of redefinable
 * commands.
 * Types and globals shared with src/ai_engine (menu2d.c, menu.c); view of the commands: m2d_pages.h.
 */
#include "../ai_engine/ai_engine.h"
#include "../sav2/sav2.h"
#include "../platform/r3_port.h"
#include "m2d_pages.h"

/* ---- Page de chargement --------------------------------------------------------------------------------
 * EN: ---- Loading page -------------------------------------------------------------------------------------- */

#define M2D_C_lMaxSaves 100                   /* taille de GAM_g_a_stSnapShotNames
                                               * EN: size of GAM_g_a_stSnapShotNames */
#define M2D_C_ulLoadPageLines 3               /* lignes affichées de la page de chargement
                                               * EN: displayed lines of the loading page */

/* État du fichier rendu par fstat (struct stat de la MSL, 56 octets au plus ; vue partielle)
 * EN: File status returned by fstat (MSL struct stat, 56 bytes at most; partial view) */
typedef struct M2D_tdstFileStat {
    ubiU8 aUnknown00[0x24];
    ubiS32 lTime;                             /* +0x24 date du fichier (supposé : st_mtime)
                                               * EN: +0x24 date of the file (assumed: st_mtime) */
    ubiU8 aUnknown28[0x10];
} M2D_tdstFileStat;

extern ubiS32 M2D_g_lPageLoad;
int fn_iCompareFileEntry(const void *p_vA, const void *p_vB);
ACP_tdxBool SAV2_fn_bReadHeaderFromDisk(char *p_szName, SAV2_tdstHeader *p_stHeader, void *p_vStat);

/* 0x1c3c60 — liste des sauvegardes (100 au plus) dans GAM_g_a_stSnapShotNames : nom, date, score et cages ; triée
 * de la plus récente à la plus ancienne (âge compté depuis la date de la première) ; la page de chargement en
 * affiche 3 au plus, à partir de la première
 * EN: list of saves (100 at most) in GAM_g_a_stSnapShotNames: name, date, score and cages; sorted
 * from the most recent to the oldest (age counted from the date of the first); the loading page
 * displays 3 at most, starting from the first */
void fn_vInitLoadPage(void)
{
    /* non initialisés dans l'original : une sauvegarde illisible reprend les valeurs de la précédente (ou le
     * contenu de la pile pour la première) ; mis à zéro ici
     * EN: not initialized in the original: an unreadable save takes over the values of the previous one (or the
     * stack content for the first); zeroed here */
    SAV2_tdstHeader stHeader = { 0 };
    M2D_tdstFileStat stStat = { 0 };
    ubiS32 lFirstTime = 0;
    ubiS32 lNbSaves, i;
    tdstSnapShotName *p_stSave;
    tdstMenuPage *p_stPage;

    SAV2_fn_bActualizeExistingSave();
    lNbSaves = SAV2_fn_ucGetNumberOfExistingSave();
    if (lNbSaves > M2D_C_lMaxSaves)
        lNbSaves = M2D_C_lMaxSaves;
    p_stSave = GAM_g_a_stSnapShotNames;
    for (i = 0; i < lNbSaves; i++, p_stSave++) {
        SAV2_fn_bReadHeaderFromDisk(SAV2_fn_p_szGetSaveNameOfSaveNumber((ubiU8)i), &stHeader, &stStat);
        if (i == 0)
            lFirstTime = stStat.lTime;
        strcpy(p_stSave->szFileName, ctime(&stStat.lTime));
        strcpy(p_stSave->szShortName, SAV2_fn_p_szGetSaveNameOfSaveNumber((ubiU8)i));
        p_stSave->lAge = R3_FloatToS32(difftime(stStat.lTime, lFirstTime));
        p_stSave->ulScore = stHeader.a20_ulEnvScore[1];      /* environnement 0 (total) : score
                                                              * EN: environment 0 (total): score */
        p_stSave->ulNbCages = stHeader.a20_ulEnvScore[0];    /* et cages | EN: and cages */
    }
    qsort(GAM_g_a_stSnapShotNames, (R3_size_t)lNbSaves, sizeof(tdstSnapShotName), fn_iCompareFileEntry);
    p_stPage = &M2D_g_a_stPages[M2D_g_lPageLoad];
    p_stPage->ulNbLines = lNbSaves < (ubiS32)M2D_C_ulLoadPageLines ? (ubiU32)lNbSaves : M2D_C_ulLoadPageLines;
    p_stPage->ulNbEntries = (ubiU32)lNbSaves;
    p_stPage->ulFirstEntry = 0;
}

/* ---- Commandes redéfinissables -------------------------------------------------------------------------
 * EN: ---- Redefinable commands ------------------------------------------------------------------------------ */

/* Textes des commandes (indices dans M2D_g_a_lTextHandles) | EN: Command texts (indices into M2D_g_a_lTextHandles) */
#define M2D_C_lTextJump 109
#define M2D_C_lTextCrouch 110
#define M2D_C_lTextStrafe 111
#define M2D_C_lTextShoot 112
#define M2D_C_lTextCameraLook 113
#define M2D_C_lTextShowGauge 114
#define M2D_C_lTextHelp 84
#define M2D_C_lTextWalk 127
#define M2D_C_lTextKeyUp 115
#define M2D_C_lTextKeyDown 116
#define M2D_C_lTextKeyRight 117
#define M2D_C_lTextKeyLeft 118

typedef struct M2D_tdstKeyRedefInit {
    const char *szKeyAction;                  /* NULL : pas d'action du clavier | EN: NULL: no keyboard action */
    const char *szPadAction;                  /* NULL : pas d'action de la manette | EN: NULL: no gamepad action */
    ubiS32 eType;
    ubiS32 lText;
} M2D_tdstKeyRedefInit;

/* Commandes 1 à 12 (la commande 0, le menu, est à part : son nom n'est pas un texte localisé)
 * EN: Commands 1 to 12 (command 0, the menu, is separate: its name is not a localized text) */
static const M2D_tdstKeyRedefInit M2D_a_stKeyRedefInit[M2D_C_lNbKeyRedef - 1] = {
    { "Key_Sauter", "Pad_Sauter", M2D_C_eKeyRedefBoth, M2D_C_lTextJump },
    { "Key_Baisser", "Pad_Baisser", M2D_C_eKeyRedefBoth, M2D_C_lTextCrouch },
    { "Key_Strafe", "Pad_Strafe", M2D_C_eKeyRedefBoth, M2D_C_lTextStrafe },
    { "Key_Tirer", "Pad_Tirer", M2D_C_eKeyRedefBoth, M2D_C_lTextShoot },
    { "Key_Camera_Look", "Pad_Camera_Look", M2D_C_eKeyRedefBoth, M2D_C_lTextCameraLook },
    { "Key_Affiche_Jauge", "Pad_Affiche_Jauge", M2D_C_eKeyRedefBoth, M2D_C_lTextShowGauge },
    { "Key_Help", "Pad_Help", M2D_C_eKeyRedefBoth, M2D_C_lTextHelp },
    { "Key_Walk", NULL, M2D_C_eKeyRedefKeyOnly, M2D_C_lTextWalk },
    { "Action_Clavier_Haut", NULL, M2D_C_eKeyRedefKeyOnly, M2D_C_lTextKeyUp },
    { "Action_Clavier_Bas", NULL, M2D_C_eKeyRedefKeyOnly, M2D_C_lTextKeyDown },
    { "Action_Clavier_Droite", NULL, M2D_C_eKeyRedefKeyOnly, M2D_C_lTextKeyRight },
    { "Action_Clavier_Gauche", NULL, M2D_C_eKeyRedefKeyOnly, M2D_C_lTextKeyLeft },
};

/* 0x1c9840 — table des commandes redéfinissables : actions du clavier et de la manette, type, nom affiché
 * EN: table of redefinable commands: keyboard and gamepad actions, type, displayed name */
void fn_vInitKeyRedef(void)
{
    ubiS32 i;

    strcpy(M2D_g_a_stKeyRedef[0].szPadAction, "Pad_Start");
    M2D_g_a_stKeyRedef[0].eType = M2D_C_eKeyRedefPadOnly;
    strcpy(M2D_g_a_stKeyRedef[0].szName, "Menu");
    for (i = 1; i < M2D_C_lNbKeyRedef; i++) {
        const M2D_tdstKeyRedefInit *p_stInit = &M2D_a_stKeyRedefInit[i - 1];
        M2D_tdstKeyRedef *p_stKey = &M2D_g_a_stKeyRedef[i];

        strcpy(p_stKey->szKeyAction, p_stInit->szKeyAction);
        if (p_stInit->szPadAction != NULL)
            strcpy(p_stKey->szPadAction, p_stInit->szPadAction);
        p_stKey->eType = p_stInit->eType;
        strcpy(p_stKey->szName, FON_fn_szGetTextPointerForHandle(M2D_g_a_lTextHandles[p_stInit->lText]));
    }
}
