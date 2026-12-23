/*
 * vid_play_v14.c — VIDSPE_fn_vPlayVideoNow, vague 14 (lot derniers) : choix du fichier d'une vidéo (portage Mac) et
 * lecture par CQuickTimeUtilities::PlayMovie (service du portage, src/platform/r3_port.h).
 *
 * NATIF SEULEMENT : la fonction manipule des std::wstring par le code de la bibliothèque standard de CodeWarrior lié
 * au jeu (constructeurs, operator+, assign), dont les noms de gabarits ne sont pas des identifiants C : le banc ne
 * peut pas les raccorder (R3_WString_*, fournis en natif par port/cpp_classes.c). Le reste passe par des imports
 * (CFile, CMacFilePath, CString, CQuickTimeUtilities) déclarés dans r3_port.h.
 *
 * Chemins essayés, dans cet ordre (le premier fichier existant est joué) :
 *   1. <dossier de « Videos/<nom> »>/<nom sans extension>_<langue + 1>.smil (chemin relatif au jeu) ;
 *   2. la même chose sous le dossier des vidéos de l'application (CMacGame, type « cdpt ») ;
 *   3. « Videos/<nom> » avec l'extension .mov, puis 4. sous le dossier des vidéos, .mov ;
 *   5. et 6. idem avec .mp4.
 * Aucun : message de débogage (sans effet dans la version livrée).
 *
 * EN: vid_play_v14.c — VIDSPE_fn_vPlayVideoNow, wave 14 (batch derniers): choosing the file of a movie (Mac
 * port) and playback by CQuickTimeUtilities::PlayMovie (port service, src/platform/r3_port.h).
 *
 * NATIVE ONLY: the function manipulates std::wstring through the code of CodeWarrior's standard library
 * linked to the game (constructors, operator+, assign), whose template names are not C identifiers: the
 * test bench cannot hook them up (R3_WString_*, provided in native by port/cpp_classes.c). The rest goes
 * through imports (CFile, CMacFilePath, CString, CQuickTimeUtilities) declared in r3_port.h.
 *
 * Paths tried, in this order (the first existing file is played):
 *   1. <folder of "Videos/<name>">/<name without extension>_<language + 1>.smil (path relative to the
 *   game);
 *   2. the same thing under the application's video folder (CMacGame, type "cdpt");
 *   3. "Videos/<name>" with the .mov extension, then 4. under the video folder, .mov;
 *   5. and 6. likewise with .mp4.
 * None: debug message (no effect in the shipped version).
 */
#include "vid.h"
#include "../main/cstring_v11.h"

extern VID_tdstVideoList VID_g_stVideoList;

ubiU32 fn_dwGetCurrentLanguage(void);
void SAM_fn_vUDebug(const char *szFormat, ...);

#define VIDSPE_C_ulVideoFolderType 0x63647074u  /* 'cdpt' : dossier des vidéos de l'application (supposé)
                                                 * EN: 'cdpt': the application's video folder (assumed) */
#define VIDSPE_C_eConvertPath 1                 /* CMacFilePath::ConvertPathMode : chemin à la Windows -> Mac
                                                 * EN: CMacFilePath::ConvertPathMode: Windows-style path -> Mac */
#define VIDSPE_C_eHFSPathStyle 1                /* CFURLPathStyle : kCFURLHFSPathStyle
                                                 * EN: CFURLPathStyle: kCFURLHFSPathStyle */
#define VIDSPE_C_ulNoPos 0xFFFFFFFFu            /* std::wstring::npos */
#define VIDSPE_C_wDtorKeep (-1)                 /* drapeau des destructeurs : ne pas libérer l'objet
                                                 * EN: destructor flag: do not free the object */

#ifdef R3_NATIVE

static const ubiU16 VIDSPE_a_wVideoDir[] = {'V', 'i', 'd', 'e', 'o', 's', '/', 0};
static const ubiU16 VIDSPE_a_wSlash[] = {'/', 0};

/* CString temporaire bâtie en ligne sur une std::wstring (table de méthodes de CString, champs suivants nuls)
 * EN: temporary CString built inline on a std::wstring (CString method table, following fields null) */
static void VIDSPE_fn_vFinishCString(R3_CString *p_stThis)
{
    p_stThis->p_vVTable = R3_g_stCStringVTable;
    memset(p_stThis->aUnknown08, 0, sizeof(p_stThis->aUnknown08));
}

/* CString::operator=(const CString &) en ligne : ReleaseBuffer, puis assign(source, 0, npos)
 * EN: CString::operator=(const CString &) inline: ReleaseBuffer, then assign(source, 0, npos) */
static void VIDSPE_fn_vAssignCString(R3_CString *p_stThis, const R3_CString *p_stSource)
{
    R3_CString_ReleaseBuffer(p_stThis);
    R3_WString_Assign(p_stThis, p_stSource, 0, VIDSPE_C_ulNoPos);
}

/* p_stThis = p_stThis + p_stRight (std::wstring temporaire, puis CString temporaire)
 * EN: p_stThis = p_stThis + p_stRight (temporary std::wstring, then temporary CString) */
static void VIDSPE_fn_vAppendCString(R3_CString *p_stThis, const R3_CString *p_stRight)
{
    R3_CString stSum, stTemp;

    R3_WString_Concat(&stSum, p_stThis, p_stRight);
    R3_WString_ConstructCopy(&stTemp, &stSum);
    VIDSPE_fn_vFinishCString(&stTemp);
    VIDSPE_fn_vAssignCString(p_stThis, &stTemp);
    MAIN_fn_vDestroyCString(&stTemp);
    MAIN_fn_vDestroyWString(&stSum);
}

/* p_stThis = p_stLeft + CString(szRight) */
static void VIDSPE_fn_vSetConcatenation(R3_CString *p_stThis, const R3_CString *p_stLeft, const char *szRight)
{
    R3_CString stRight, stSum, stTemp;

    MAIN_fn_vConstructCString(&stRight, szRight);
    R3_WString_Concat(&stSum, p_stLeft, &stRight);
    R3_WString_ConstructCopy(&stTemp, &stSum);
    VIDSPE_fn_vFinishCString(&stTemp);
    VIDSPE_fn_vAssignCString(p_stThis, &stTemp);
    MAIN_fn_vDestroyCString(&stTemp);
    MAIN_fn_vDestroyWString(&stSum);
    MAIN_fn_vDestroyCString(&stRight);
}

/* Fichier du chemin (à la Windows) p_stPath : conversion en chemin Mac gardée dans p_stMacPath
 * EN: File of path (Windows-style) p_stPath: conversion to Mac path kept in p_stMacPath */
static void VIDSPE_fn_vConstructFile(R3_CFile *p_stFile, R3_CMacFilePath *p_stMacPath, const R3_CString *p_stPath)
{
    R3_CString stMacPath;

    R3_CMacFilePath_Construct(p_stMacPath, R3_CString_GetNarrow(p_stPath, *R3_g_p_ulCStringDefaultTextEncoding),
                              VIDSPE_C_eConvertPath);
    MAIN_fn_vConstructCString(&stMacPath, R3_CMacFilePath_GetMacPath(p_stMacPath));
    R3_CFile_ConstructFromPath(p_stFile, &stMacPath);
    MAIN_fn_vDestroyCString(&stMacPath);
}

/* p_stSmil = fichier « <dossier de p_stFile>/<nom de p_stFile>_<langue + 1>.smil » (p_stFile perd son extension) ;
 * p_stFullPath reçoit le chemin
 * EN: p_stSmil = file "<folder of p_stFile>/<name of p_stFile>_<language + 1>.smil" (p_stFile loses its
 * extension); p_stFullPath receives the path */
static void VIDSPE_fn_vMakeSmilFile(R3_CFile *p_stSmil, R3_CFile *p_stFile, R3_CString *p_stFullPath, ubiU8 bFirst)
{
    R3_CString stPath, stName;
    ubiU32 ulEncoding, ulLanguage;
    const char *szName;

    R3_CFile_StripExtension(p_stFile);
    R3_CFile_ConstructCopy(p_stSmil, p_stFile);
    R3_CFile_SpecifyAsParent(p_stSmil);
    if (bFirst) {
        R3_CFile_GetFullPath(p_stFullPath, p_stSmil, VIDSPE_C_eHFSPathStyle);
    } else {
        R3_CFile_GetFullPath(&stPath, p_stSmil, VIDSPE_C_eHFSPathStyle);
        VIDSPE_fn_vAssignCString(p_stFullPath, &stPath);
        MAIN_fn_vDestroyCString(&stPath);
    }
    R3_CFile_GetFilename(&stName, p_stFile, 0);
    ulEncoding = *R3_g_p_ulCStringDefaultTextEncoding;
    ulLanguage = fn_dwGetCurrentLanguage();
    szName = R3_CString_GetNarrow(&stName, ulEncoding);
    R3_CString_Format(p_stFullPath, "%s%s_%d.smil", R3_CString_GetNarrow(p_stFullPath, ulEncoding), szName,
                      ulLanguage + 1);
    MAIN_fn_vDestroyCString(&stName);
    R3_CFile_SetFullPath(p_stSmil, p_stFullPath);
}

/* Si la vidéo n'est pas encore trouvée : p_stFile avec l'extension szExtension, retenu s'il existe
 * EN: If the movie is not found yet: p_stFile with extension szExtension, retained if it exists */
static void VIDSPE_fn_vTryExtension(R3_CFile *p_stMovie, R3_CFile *p_stFile, const char *szExtension)
{
    R3_CString stExtension;

    if (R3_CFile_FileExists(p_stMovie))
        return;
    R3_CFile_StripExtension(p_stFile);
    MAIN_fn_vConstructCString(&stExtension, szExtension);
    R3_CFile_SetExtension(p_stFile, &stExtension);
    MAIN_fn_vDestroyCString(&stExtension);
    if (R3_CFile_FileExists(p_stFile))
        R3_CFile_Assign(p_stMovie, p_stFile);
}

/* 0x16f800 — joue la vidéo szName (chemin sous « Videos/ » ; NULL : la vidéo demandée de la liste) dans la fenêtre
 * du jeu, sur toute la fenêtre ; PlayMovie reçoit (iParam == 0) et l'arrêt par la souris ou le clavier (rôle du
 * booléen inconnu : PlayMovie est dans ZonicLib ; pas « interruptible » : Ubi et feral, à faux, se passent dans
 * l'original). ucParam et lParam ne sont pas lus sur Mac.
 * EN: plays movie szName (path under "Videos/"; NULL: the requested movie of the list) in the game window, over
 * the whole window; PlayMovie receives (iParam == 0) and the stop by mouse or keyboard (role of the boolean
 * unknown: PlayMovie is in ZonicLib; not "interruptible": Ubi and feral, with false, can be skipped in the
 * original). ucParam and lParam are not read on Mac. */
/* (prototype entre le commentaire et la définition : la fonction, native seulement, n'est pas découverte par le
 * banc ; ses appelants y sont raccordés à l'original)
 * EN: (prototype between the comment and the definition: the function, native only, is not discovered by the
 * test bench; its callers there are hooked up to the original) */
void VIDSPE_fn_vPlayVideoNow(char *szName, ubiU8 ucParam, ubiS32 lParam, ubiS32 iParam);
void VIDSPE_fn_vPlayVideoNow(char *szName, ubiU8 ucParam, ubiS32 lParam, ubiS32 iParam)
{
    R3_CString stPath, stFolder, stFullPath;
    R3_CFile stMovie, stFile, stFolderFile, stSmil, stFolderSmil;
    R3_CMacFilePath stMacPath, stFolderMacPath;
    R3_CMacGame *p_stGame;
    ubiS16 a4_wBounds[4];                     /* Rect Mac : haut, gauche, bas, droite
                                               * EN: Mac Rect: top, left, bottom, right */
    void *p_stWindow;

    (void)ucParam;
    (void)lParam;
    R3_WString_Construct(&stPath, VIDSPE_a_wVideoDir);
    VIDSPE_fn_vFinishCString(&stPath);
    R3_CFile_Construct(&stMovie);
    R3_CFile_Reset(&stMovie);
    if (szName == NULL)
        szName = VID_g_stVideoList.d_stVideos[VID_g_stVideoList.ucNextVideo].szFileName;
    VIDSPE_fn_vSetConcatenation(&stPath, &stPath, szName);
    VIDSPE_fn_vConstructFile(&stFile, &stMacPath, &stPath);

    /* même chemin sous le dossier des vidéos de l'application | EN: same path under the application's video folder */
    R3_WString_ConstructEmpty(&stFolder);
    VIDSPE_fn_vFinishCString(&stFolder);
    p_stGame = R3_GetMacGame();
    if (p_stGame != NULL) {
        R3_CString stFolderPath, stSlash;

        MAIN_fn_vConstructCString(&stFolderPath,
                                  p_stGame->p_stVTable->p_fnGetFolderPath(p_stGame, VIDSPE_C_ulVideoFolderType));
        VIDSPE_fn_vAssignCString(&stFolder, &stFolderPath);
        MAIN_fn_vDestroyCString(&stFolderPath);
        R3_WString_Construct(&stSlash, VIDSPE_a_wSlash);
        VIDSPE_fn_vFinishCString(&stSlash);
        VIDSPE_fn_vAppendCString(&stFolder, &stSlash);
        MAIN_fn_vDestroyCString(&stSlash);
        VIDSPE_fn_vAppendCString(&stFolder, &stPath);
    }
    VIDSPE_fn_vConstructFile(&stFolderFile, &stFolderMacPath, &stFolder);

    VIDSPE_fn_vMakeSmilFile(&stSmil, &stFile, &stFullPath, 1);
    VIDSPE_fn_vMakeSmilFile(&stFolderSmil, &stFolderFile, &stFullPath, 0);

    if (R3_CFile_FileExists(&stSmil))
        R3_CFile_Assign(&stMovie, &stSmil);
    if (!R3_CFile_FileExists(&stMovie) && R3_CFile_FileExists(&stFolderSmil))
        R3_CFile_Assign(&stMovie, &stFolderSmil);
    VIDSPE_fn_vTryExtension(&stMovie, &stFile, "mov");
    VIDSPE_fn_vTryExtension(&stMovie, &stFolderFile, "mov");
    VIDSPE_fn_vTryExtension(&stMovie, &stFile, "mp4");
    VIDSPE_fn_vTryExtension(&stMovie, &stFolderFile, "mp4");

    if (R3_CFile_FileExists(&stMovie)) {
        p_stWindow = R3_CMacGame_GetGameWindow();
        if (p_stWindow != NULL) {
            GetPortBounds(GetWindowPort(p_stWindow), a4_wBounds);
            R3_CQuickTimeUtilities_PlayMovie(&stMovie, p_stWindow, a4_wBounds, iParam == 0,
                                             R3_CQuickTimeUtilities_StopMovieOnMouseOrKeyboard);
        }
    } else {
        SAM_fn_vUDebug("Could not load movie %s", R3_CMacFilePath_GetMacPath(&stMacPath));
    }

    R3_CFile_Destroy(&stFolderSmil, VIDSPE_C_wDtorKeep);
    MAIN_fn_vDestroyCString(&stFullPath);
    R3_CFile_Destroy(&stSmil, VIDSPE_C_wDtorKeep);
    R3_CFile_Destroy(&stFolderFile, VIDSPE_C_wDtorKeep);
    R3_CMacFilePath_Destroy(&stFolderMacPath, VIDSPE_C_wDtorKeep);
    MAIN_fn_vDestroyCString(&stFolder);
    R3_CFile_Destroy(&stFile, VIDSPE_C_wDtorKeep);
    R3_CMacFilePath_Destroy(&stMacPath, VIDSPE_C_wDtorKeep);
    R3_CFile_Destroy(&stMovie, VIDSPE_C_wDtorKeep);
    MAIN_fn_vDestroyCString(&stPath);
}

#endif /* R3_NATIVE */
