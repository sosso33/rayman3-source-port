/*
 * port/host/sdl3/r3_host_sdl3.c — dorsal SDL3 de la fenêtre et des entrées (port/host/r3_host.h).
 * EN: port/host/sdl3/r3_host_sdl3.c — SDL3 backend for the window and inputs (port/host/r3_host.h).
 */
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <string.h>

#include "../r3_host.h"

static SDL_Window *r3h_p_stWindow;
static int r3h_bQuit, r3h_bFocus = 1;
static int r3h_iLogW = 1024, r3h_iLogH = 768;       /* taille logique (résolution du jeu)
                                                     * EN: logical size (game resolution) */
static int r3h_bFullScreenToggled;
static SDL_Scancode r3h_eSwallowed = SDL_SCANCODE_UNKNOWN;   /* touche d'un raccourci de l'hôte, cachée au jeu
                                                               jusqu'à son relâchement
                                                               EN: key of a host shortcut, hidden from the game
                                                               until it is released */
static float r3h_fMouseDx, r3h_fMouseDy, r3h_fWheel;

/* ---- Codes de balayage : SDL (USB HID) → DirectInput (DIK) ----
 * EN: ---- Scan codes: SDL (USB HID) → DirectInput (DIK) ---- */
static uint8_t r3h_a_ucDikOfSdl[SDL_SCANCODE_COUNT];
static SDL_Scancode r3h_a_eSdlOfDik[256];

static void r3h_vMap(SDL_Scancode eSdl, uint8_t ucDik)
{
    r3h_a_ucDikOfSdl[eSdl] = ucDik;
    if (r3h_a_eSdlOfDik[ucDik] == SDL_SCANCODE_UNKNOWN)
        r3h_a_eSdlOfDik[ucDik] = eSdl;
}

static void r3h_vInitKeyMap(void)
{
    static const SDL_Scancode a_eLetters[26] = {
        SDL_SCANCODE_A, SDL_SCANCODE_B, SDL_SCANCODE_C, SDL_SCANCODE_D, SDL_SCANCODE_E, SDL_SCANCODE_F,
        SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_I, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L,
        SDL_SCANCODE_M, SDL_SCANCODE_N, SDL_SCANCODE_O, SDL_SCANCODE_P, SDL_SCANCODE_Q, SDL_SCANCODE_R,
        SDL_SCANCODE_S, SDL_SCANCODE_T, SDL_SCANCODE_U, SDL_SCANCODE_V, SDL_SCANCODE_W, SDL_SCANCODE_X,
        SDL_SCANCODE_Y, SDL_SCANCODE_Z};
    /* DIK des lettres A à Z (disposition QWERTY des codes de balayage)
     * EN: DIK of the letters A to Z (QWERTY layout of the scan codes) */
    static const uint8_t a_ucDikLetters[26] = {0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25,
                                               0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F,
                                               0x11, 0x2D, 0x15, 0x2C};
    for (int i = 0; i < 26; i++)
        r3h_vMap(a_eLetters[i], a_ucDikLetters[i]);
    for (int i = 0; i < 9; i++)                        /* 1 à 9 : 0x02 à 0x0A ; 0 : 0x0B */
        r3h_vMap((SDL_Scancode)(SDL_SCANCODE_1 + i), (uint8_t)(0x02 + i));
    r3h_vMap(SDL_SCANCODE_0, 0x0B);
    for (int i = 0; i < 10; i++)                       /* F1 à F10 : 0x3B à 0x44 */
        r3h_vMap((SDL_Scancode)(SDL_SCANCODE_F1 + i), (uint8_t)(0x3B + i));
    r3h_vMap(SDL_SCANCODE_F11, 0x57);
    r3h_vMap(SDL_SCANCODE_F12, 0x58);
    r3h_vMap(SDL_SCANCODE_ESCAPE, 0x01);
    r3h_vMap(SDL_SCANCODE_MINUS, 0x0C);
    r3h_vMap(SDL_SCANCODE_EQUALS, 0x0D);
    r3h_vMap(SDL_SCANCODE_BACKSPACE, 0x0E);
    r3h_vMap(SDL_SCANCODE_TAB, 0x0F);
    r3h_vMap(SDL_SCANCODE_LEFTBRACKET, 0x1A);
    r3h_vMap(SDL_SCANCODE_RIGHTBRACKET, 0x1B);
    r3h_vMap(SDL_SCANCODE_RETURN, 0x1C);
    r3h_vMap(SDL_SCANCODE_LCTRL, 0x1D);
    r3h_vMap(SDL_SCANCODE_SEMICOLON, 0x27);
    r3h_vMap(SDL_SCANCODE_APOSTROPHE, 0x28);
    r3h_vMap(SDL_SCANCODE_GRAVE, 0x29);
    r3h_vMap(SDL_SCANCODE_LSHIFT, 0x2A);
    r3h_vMap(SDL_SCANCODE_BACKSLASH, 0x2B);
    r3h_vMap(SDL_SCANCODE_COMMA, 0x33);
    r3h_vMap(SDL_SCANCODE_PERIOD, 0x34);
    r3h_vMap(SDL_SCANCODE_SLASH, 0x35);
    r3h_vMap(SDL_SCANCODE_RSHIFT, 0x36);
    r3h_vMap(SDL_SCANCODE_KP_MULTIPLY, 0x37);
    r3h_vMap(SDL_SCANCODE_LALT, 0x38);
    r3h_vMap(SDL_SCANCODE_SPACE, 0x39);
    r3h_vMap(SDL_SCANCODE_CAPSLOCK, 0x3A);
    r3h_vMap(SDL_SCANCODE_NUMLOCKCLEAR, 0x45);
    r3h_vMap(SDL_SCANCODE_SCROLLLOCK, 0x46);
    r3h_vMap(SDL_SCANCODE_KP_7, 0x47);
    r3h_vMap(SDL_SCANCODE_KP_8, 0x48);
    r3h_vMap(SDL_SCANCODE_KP_9, 0x49);
    r3h_vMap(SDL_SCANCODE_KP_MINUS, 0x4A);
    r3h_vMap(SDL_SCANCODE_KP_4, 0x4B);
    r3h_vMap(SDL_SCANCODE_KP_5, 0x4C);
    r3h_vMap(SDL_SCANCODE_KP_6, 0x4D);
    r3h_vMap(SDL_SCANCODE_KP_PLUS, 0x4E);
    r3h_vMap(SDL_SCANCODE_KP_1, 0x4F);
    r3h_vMap(SDL_SCANCODE_KP_2, 0x50);
    r3h_vMap(SDL_SCANCODE_KP_3, 0x51);
    r3h_vMap(SDL_SCANCODE_KP_0, 0x52);
    r3h_vMap(SDL_SCANCODE_KP_PERIOD, 0x53);
    r3h_vMap(SDL_SCANCODE_NONUSBACKSLASH, 0x56);
    r3h_vMap(SDL_SCANCODE_KP_ENTER, 0x9C);
    r3h_vMap(SDL_SCANCODE_RCTRL, 0x9D);
    r3h_vMap(SDL_SCANCODE_KP_DIVIDE, 0xB5);
    r3h_vMap(SDL_SCANCODE_PRINTSCREEN, 0xB7);
    r3h_vMap(SDL_SCANCODE_RALT, 0xB8);
    r3h_vMap(SDL_SCANCODE_PAUSE, 0xC5);
    r3h_vMap(SDL_SCANCODE_HOME, 0xC7);
    r3h_vMap(SDL_SCANCODE_UP, 0xC8);
    r3h_vMap(SDL_SCANCODE_PAGEUP, 0xC9);
    r3h_vMap(SDL_SCANCODE_LEFT, 0xCB);
    r3h_vMap(SDL_SCANCODE_RIGHT, 0xCD);
    r3h_vMap(SDL_SCANCODE_END, 0xCF);
    r3h_vMap(SDL_SCANCODE_DOWN, 0xD0);
    r3h_vMap(SDL_SCANCODE_PAGEDOWN, 0xD1);
    r3h_vMap(SDL_SCANCODE_INSERT, 0xD2);
    r3h_vMap(SDL_SCANCODE_DELETE, 0xD3);
    r3h_vMap(SDL_SCANCODE_LGUI, 0xDB);
    r3h_vMap(SDL_SCANCODE_RGUI, 0xDC);
    r3h_vMap(SDL_SCANCODE_APPLICATION, 0xDD);
}

/* ---- Entrées scriptées (tests) : R3_INPUT_SCRIPT=fichier ----
 * Une commande par ligne, « # » commence un commentaire :
 *     TEMPS down TOUCHE        enfonce la touche (nom SDL : Return, Escape, Space, Left, A, F1… ; ou 0xNN = DIK)
 *     TEMPS up TOUCHE          la relâche
 *     TEMPS press TOUCHE [D]   enfonce puis relâche D secondes plus tard (0,1 par défaut)
 *     TEMPS text CHAÎNE        tape la chaîne (lettres, chiffres, espace ; Maj pour les majuscules), une touche
 *                              par 0,15 s (enfoncée 0,08 s)
 *     TEMPS quit               demande la fermeture (comme la fermeture de la fenêtre)
 * TEMPS : secondes depuis R3HOST_Init (« 3.5 »), images (« 120f » : appels de R3HOST_PumpEvents, un par tour de la
 * boucle du jeu), ou relatif à la commande précédente (« +0.5 », « +10f »). Les touches scriptées s'ajoutent à
 * l'état du clavier de l'hôte (R3HOST_KeyIsDown, R3HOST_KeyboardState, donc DirectInput, GetAsyncKeyState et
 * ToAsciiEx) : le jeu ne les distingue pas des vraies. Chaque événement appliqué est écrit sur stderr.
 *
 * EN: ---- Scripted inputs (tests): R3_INPUT_SCRIPT=file ----
 * One command per line, "#" starts a comment:
 *     TIME down KEY            presses the key (SDL name: Return, Escape, Space, Left, A, F1…; or 0xNN = DIK)
 *     TIME up KEY              releases it
 *     TIME press KEY [D]       presses then releases D seconds later (0.1 by default)
 *     TIME text STRING         types the string (letters, digits, space; Shift for capitals), one key
 *                              every 0.15 s (held 0.08 s)
 *     TIME quit                requests closing (like closing the window)
 * TIME: seconds since R3HOST_Init ("3.5"), frames ("120f": calls of R3HOST_PumpEvents, one per turn of the game
 * loop), or relative to the previous command ("+0.5", "+10f"). Scripted keys are added to the state of the host
 * keyboard (R3HOST_KeyIsDown, R3HOST_KeyboardState, thus DirectInput, GetAsyncKeyState and ToAsciiEx): the game
 * does not distinguish them from real ones. Each applied event is written to stderr. */
typedef struct r3h_tdstScriptEvent {
    double dTime;                               /* secondes, ou images si bFrames | EN: seconds, or frames if bFrames */
    int bFrames;
    int eKind;                                  /* 0 relâche, 1 enfonce, 2 fermeture
                                                 * EN: 0 release, 1 press, 2 close */
    uint8_t ucDik;
} r3h_tdstScriptEvent;
static r3h_tdstScriptEvent *r3h_a_stScript;
static int r3h_lScriptCount, r3h_lScriptMax, r3h_lScriptNext;
static uint8_t r3h_a256_ucScriptKeys[256];
static uint64_t r3h_ullStartNs, r3h_ullFrames;

static void r3h_vScriptAdd(double dTime, int bFrames, int eKind, uint8_t ucDik)
{
    if (r3h_lScriptCount == r3h_lScriptMax) {
        r3h_lScriptMax = r3h_lScriptMax ? 2 * r3h_lScriptMax : 64;
        r3h_a_stScript = SDL_realloc(r3h_a_stScript, (size_t)r3h_lScriptMax * sizeof *r3h_a_stScript);
    }
    r3h_a_stScript[r3h_lScriptCount].dTime = dTime;
    r3h_a_stScript[r3h_lScriptCount].bFrames = bFrames;
    r3h_a_stScript[r3h_lScriptCount].eKind = eKind;
    r3h_a_stScript[r3h_lScriptCount].ucDik = ucDik;
    r3h_lScriptCount++;
}

static uint8_t r3h_ucScriptKey(const char *szName)
{
    SDL_Scancode e;
    if (szName[0] == '0' && (szName[1] == 'x' || szName[1] == 'X'))
        return (uint8_t)SDL_strtoul(szName, NULL, 16);
    e = SDL_GetScancodeFromName(szName);
    if (e == SDL_SCANCODE_UNKNOWN && szName[0] && !szName[1]) {        /* un caractère : touche qui le produit
                                                                        * EN: one character: key that produces it */
        e = SDL_GetScancodeFromKey((SDL_Keycode)SDL_tolower((unsigned char)szName[0]), NULL);
    }
    return (e > SDL_SCANCODE_UNKNOWN && e < SDL_SCANCODE_COUNT) ? r3h_a_ucDikOfSdl[e] : 0;
}

static void r3h_vScriptLoad(void)
{
    const char *szPath = SDL_getenv("R3_INPUT_SCRIPT");
    char *szText, *szLine, *szSave = NULL;
    double dLast = 0;
    int bLastFrames = 0, lLine = 0;

    if (szPath == NULL || szPath[0] == 0)
        return;
    szText = SDL_LoadFile(szPath, NULL);
    if (szText == NULL) {
        SDL_Log("[script] cannot read %s", szPath);
        return;
    }
    for (szLine = SDL_strtok_r(szText, "\n", &szSave); szLine; szLine = SDL_strtok_r(NULL, "\n", &szSave)) {
        char szTime[32] = "", szCmd[16] = "", szArg[128] = "";
        double dTime, dHold = 0.1;
        int bFrames, n;
        char *p, *e;
        lLine++;
        if ((p = SDL_strchr(szLine, '#')) != NULL)
            *p = 0;
        n = SDL_sscanf(szLine, "%31s %15s %127[^\r\n]", szTime, szCmd, szArg);
        if (n < 2)
            continue;
        p = szTime;
        dTime = SDL_strtod(p[0] == '+' ? p + 1 : p, &e);
        bFrames = (*e == 'f');
        if (p[0] == '+')
            dTime += (bFrames == bLastFrames) ? dLast : 0;
        dLast = dTime;
        bLastFrames = bFrames;
        /* la fin de l'argument (espaces de fin) n'en fait pas partie
         * EN: the end of the argument (trailing spaces) is not part of it */
        for (n = (int)SDL_strlen(szArg); n > 0 && (szArg[n - 1] == ' ' || szArg[n - 1] == '\t'); n--)
            szArg[n - 1] = 0;
        if (SDL_strcasecmp(szCmd, "quit") == 0) {
            r3h_vScriptAdd(dTime, bFrames, 2, 0);
        } else if (SDL_strcasecmp(szCmd, "focus") == 0) {   /* « focus out » / « focus in » : comme Cmd-Tab
                                                             * EN: "focus out" / "focus in": like Cmd-Tab */
            r3h_vScriptAdd(dTime, bFrames, SDL_strcasecmp(szArg, "out") == 0 ? 3 : 4, 0);
        } else if (SDL_strcasecmp(szCmd, "text") == 0) {
            double dStep = bFrames ? 4 : 0.15, dDown = bFrames ? 2 : 0.08, t = dTime;
            uint8_t ucShift = r3h_a_ucDikOfSdl[SDL_SCANCODE_LSHIFT];
            for (p = szArg; *p; p++, t += dStep) {
                char sz[2] = {(char)SDL_tolower((unsigned char)*p), 0};
                uint8_t ucDik = (*p == ' ') ? r3h_a_ucDikOfSdl[SDL_SCANCODE_SPACE] : r3h_ucScriptKey(sz);
                int bUpper = SDL_isupper((unsigned char)*p);
                if (ucDik == 0) {
                    SDL_Log("[script] line %d: character \"%c\" has no key", lLine, *p);
                    continue;
                }
                if (bUpper)
                    r3h_vScriptAdd(t, bFrames, 1, ucShift);
                r3h_vScriptAdd(t + dDown / 4, bFrames, 1, ucDik);
                r3h_vScriptAdd(t + dDown, bFrames, 0, ucDik);
                if (bUpper)
                    r3h_vScriptAdd(t + dDown + dDown / 4, bFrames, 0, ucShift);
            }
            dLast = t;
        } else {
            char szKey[64] = "";
            uint8_t ucDik;
            SDL_sscanf(szArg, "%63s %lf", szKey, &dHold);
            ucDik = r3h_ucScriptKey(szKey);
            if (ucDik == 0) {
                SDL_Log("[script] line %d: unknown key \"%s\"", lLine, szKey);
                continue;
            }
            if (SDL_strcasecmp(szCmd, "down") == 0)
                r3h_vScriptAdd(dTime, bFrames, 1, ucDik);
            else if (SDL_strcasecmp(szCmd, "up") == 0)
                r3h_vScriptAdd(dTime, bFrames, 0, ucDik);
            else if (SDL_strcasecmp(szCmd, "press") == 0) {
                if (bFrames && dHold == 0.1)
                    dHold = 3;
                r3h_vScriptAdd(dTime, bFrames, 1, ucDik);
                r3h_vScriptAdd(dTime + dHold, bFrames, 0, ucDik);
            } else
                SDL_Log("[script] line %d: unknown command \"%s\"", lLine, szCmd);
        }
    }
    SDL_free(szText);
    /* tri stable par instant, si toutes les commandes ont la même unité (sinon, l'ordre du fichier)
     * EN: stable sort by time, if all commands have the same unit (otherwise, file order) */
    for (int i = 1; i < r3h_lScriptCount; i++) {
        if (r3h_a_stScript[i].bFrames != r3h_a_stScript[0].bFrames)
            goto l_NoSort;
    }
    for (int i = 1; i < r3h_lScriptCount; i++)
        for (int j = i; j > 0 && r3h_a_stScript[j - 1].dTime > r3h_a_stScript[j].dTime; j--) {
            r3h_tdstScriptEvent t = r3h_a_stScript[j - 1];
            r3h_a_stScript[j - 1] = r3h_a_stScript[j];
            r3h_a_stScript[j] = t;
        }
l_NoSort:
    SDL_Log("[script] %s: %d events", szPath, r3h_lScriptCount);
}

/* Applique dans l'ordre les événements échus ; une touche ne change qu'une fois par appel (le jeu voit chaque
 * appui même si les images sont lentes) : au deuxième changement d'une même touche, le reste attend l'appel
 * suivant.
 * EN: Applies the due events in order; a key only changes once per call (the game sees each press even if frames are
 * slow): at the second change of a same key, the rest waits for the next call. */
static void r3h_vScriptStep(void)
{
    double dNow;
    uint8_t a256_ucTouched[256];
    if (r3h_lScriptNext >= r3h_lScriptCount)
        return;
    dNow = (double)(SDL_GetTicksNS() - r3h_ullStartNs) / 1e9;
    r3h_ullFrames++;
    memset(a256_ucTouched, 0, sizeof a256_ucTouched);
    while (r3h_lScriptNext < r3h_lScriptCount) {
        r3h_tdstScriptEvent *p = &r3h_a_stScript[r3h_lScriptNext];
        if (p->dTime > (p->bFrames ? (double)r3h_ullFrames : dNow))
            break;
        if (p->eKind == 2)
            r3h_bQuit = 1;
        else if (p->eKind == 3 || p->eKind == 4)
            r3h_bFocus = (p->eKind == 4);
        else {
            if (a256_ucTouched[p->ucDik])
                break;
            a256_ucTouched[p->ucDik] = 1;
            r3h_a256_ucScriptKeys[p->ucDik] = p->eKind ? 0x80 : 0;
        }
        SDL_Log("[script] %.2f s, frame %llu: %s 0x%02X", dNow, (unsigned long long)r3h_ullFrames,
                p->eKind == 2 ? "quit" : p->eKind == 3 ? "focus out" : p->eKind == 4 ? "focus in"
                : p->eKind ? "down" : "up", p->ucDik);
        r3h_lScriptNext++;
    }
}

/* ---- Manettes ---- | EN: ---- Gamepads ---- */
typedef struct r3h_tdstPad {
    SDL_JoystickID ulId;
    SDL_Joystick *p_stJoystick;
} r3h_tdstPad;
static r3h_tdstPad r3h_a_stPads[R3HOST_C_lMaxPads];
static int r3h_lNbPads;

static void r3h_vRefreshPads(void)
{
    int n = 0;
    SDL_JoystickID *a_ulIds = SDL_GetJoysticks(&n);
    for (int i = 0; i < r3h_lNbPads; i++)
        if (r3h_a_stPads[i].p_stJoystick)
            SDL_CloseJoystick(r3h_a_stPads[i].p_stJoystick);
    r3h_lNbPads = 0;
    for (int i = 0; a_ulIds && i < n && r3h_lNbPads < R3HOST_C_lMaxPads; i++) {
        SDL_Joystick *j = SDL_OpenJoystick(a_ulIds[i]);
        if (j) {
            r3h_a_stPads[r3h_lNbPads].ulId = a_ulIds[i];
            r3h_a_stPads[r3h_lNbPads].p_stJoystick = j;
            r3h_lNbPads++;
        }
    }
    SDL_free(a_ulIds);
}

int R3HOST_Init(void)
{
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD | SDL_INIT_HAPTIC))
        return 0;
    r3h_vInitKeyMap();
    r3h_vRefreshPads();
    r3h_ullStartNs = SDL_GetTicksNS();
    r3h_vScriptLoad();
    return 1;
}

void R3HOST_Quit(void)
{
    for (int i = 0; i < r3h_lNbPads; i++)
        SDL_CloseJoystick(r3h_a_stPads[i].p_stJoystick);
    r3h_lNbPads = 0;
    if (r3h_p_stWindow)
        SDL_DestroyWindow(r3h_p_stWindow);
    r3h_p_stWindow = NULL;
    SDL_Quit();
}

/* Titre : celui du jeu, suivi d'un suffixe du portage (compteur d'images, R3HOST_WindowSetTitleSuffix)
 * EN: Title: the game's, followed by a port suffix (frame counter, R3HOST_WindowSetTitleSuffix) */
static char r3h_szTitle[256], r3h_szTitleSuffix[64];

static int r3h_bLoadVulkan(void);

int R3HOST_WindowCreate(const char *szTitle, int iWidth, int iHeight, int bFullScreen)
{
    SDL_WindowFlags ulFlags = SDL_WINDOW_HIGH_PIXEL_DENSITY | (bFullScreen ? SDL_WINDOW_FULLSCREEN : 0);
    SDL_Rect stUsable;
    int w = iWidth, h = iHeight;
    r3h_iLogW = iWidth > 0 ? iWidth : 1024;
    r3h_iLogH = iHeight > 0 ? iHeight : 768;
    /* fenêtre : la taille logique en points, réduite (proportions gardées) si elle dépasse l'écran utilisable
     * (résolution en pixels d'un écran Retina, par exemple)
     * EN: window: the logical size in points, reduced (keeping proportions) if it exceeds the usable screen (pixel
     * resolution of a Retina screen, for example) */
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &stUsable) && stUsable.w > 0 && stUsable.h > 0) {
        int iMaxH = stUsable.h - 32;                   /* barre de titre | EN: title bar */
        if (w > stUsable.w || h > iMaxH) {
            double dScale = SDL_min((double)stUsable.w / w, (double)iMaxH / h);
            w = (int)(w * dScale);
            h = (int)(h * dScale);
        }
    }
    SDL_strlcpy(r3h_szTitle, szTitle ? szTitle : "", sizeof r3h_szTitle);
    /* Vulkan d'emblée si le chargeur est là : la recréer pour Vulkan ensuite (R3HOST_VulkanCreateSurface) laissait, en
     * plein écran, l'espace plein écran de macOS à la première fenêtre (écran gris) et le jeu dans la seconde
     * EN: Vulkan from the outset if the loader is there: recreating it for Vulkan afterwards
     * (R3HOST_VulkanCreateSurface) left, in full screen, the macOS full-screen space to the first window (gray
     * screen) and the game in the second */
    if (r3h_bLoadVulkan())
        r3h_p_stWindow = SDL_CreateWindow(szTitle, w, h, ulFlags | SDL_WINDOW_VULKAN);
    if (r3h_p_stWindow == NULL)               /* pilote vidéo sans Vulkan (dummy…)
                                               * EN: video driver without Vulkan (dummy…) */
        r3h_p_stWindow = SDL_CreateWindow(szTitle, w, h, ulFlags);
    return r3h_p_stWindow != NULL;
}

int R3HOST_WindowIsFullScreen(void)
{
    return r3h_p_stWindow != NULL && (SDL_GetWindowFlags(r3h_p_stWindow) & SDL_WINDOW_FULLSCREEN) != 0;
}

void R3HOST_WindowSetFullScreen(int bFullScreen)
{
    if (r3h_p_stWindow == NULL)
        return;
    SDL_SetWindowFullscreenMode(r3h_p_stWindow, NULL);   /* plein écran du bureau | EN: desktop full screen */
    SDL_SetWindowFullscreen(r3h_p_stWindow, bFullScreen != 0);
    SDL_SyncWindow(r3h_p_stWindow);
}

int R3HOST_WindowTakeFullScreenToggle(void)
{
    int b = r3h_bFullScreenToggled;
    r3h_bFullScreenToggled = 0;
    return b;
}

/* Rectangle de l'image logique dans la fenêtre (points) : échelle et décalage, proportions gardées
 * EN: Rectangle of the logical image in the window (points): scale and offset, proportions kept */
static void r3h_vLogicalRect(float *p_fScale, float *p_fX, float *p_fY)
{
    int w = r3h_iLogW, h = r3h_iLogH;
    float fScale;
    if (r3h_p_stWindow)
        SDL_GetWindowSize(r3h_p_stWindow, &w, &h);
    fScale = SDL_min((float)w / (float)r3h_iLogW, (float)h / (float)r3h_iLogH);
    if (fScale <= 0.0f)
        fScale = 1.0f;
    *p_fScale = fScale;
    *p_fX = ((float)w - (float)r3h_iLogW * fScale) * 0.5f;
    *p_fY = ((float)h - (float)r3h_iLogH * fScale) * 0.5f;
}


static void r3h_vApplyTitle(void)
{
    char sz[sizeof r3h_szTitle + sizeof r3h_szTitleSuffix];
    if (r3h_p_stWindow == NULL)
        return;
    SDL_snprintf(sz, sizeof sz, "%s%s", r3h_szTitle, r3h_szTitleSuffix);
    SDL_SetWindowTitle(r3h_p_stWindow, sz);
}

void R3HOST_WindowSetTitle(const char *szTitle)
{
    SDL_strlcpy(r3h_szTitle, szTitle ? szTitle : "", sizeof r3h_szTitle);
    r3h_vApplyTitle();
}

void R3HOST_WindowSetTitleSuffix(const char *szSuffix)
{
    SDL_strlcpy(r3h_szTitleSuffix, szSuffix ? szSuffix : "", sizeof r3h_szTitleSuffix);
    r3h_vApplyTitle();
}

void R3HOST_WindowGetSize(int *p_iWidth, int *p_iHeight)
{
    *p_iWidth = r3h_p_stWindow ? r3h_iLogW : 0;
    *p_iHeight = r3h_p_stWindow ? r3h_iLogH : 0;
}

void *R3HOST_WindowNative(void) { return r3h_p_stWindow; }

/* ---- Modes de l'écran principal (lus une fois, après R3HOST_Init) ----
 * EN: ---- Modes of the main screen (read once, after R3HOST_Init) ---- */
#define R3H_C_iMaxModes 64
static int r3h_iNbModes = -1;
static int r3h_a_iModes[R3H_C_iMaxModes][3];

static void r3h_vReadModes(void)
{
    SDL_DisplayID ulDisplay;
    SDL_DisplayMode **a_p_stModes;
    int i, j, n = 0;

    r3h_iNbModes = 0;
    ulDisplay = SDL_GetPrimaryDisplay();
    if (ulDisplay == 0)
        return;
    a_p_stModes = SDL_GetFullscreenDisplayModes(ulDisplay, &n);
    for (i = 0; a_p_stModes && i < n; i++) {
        int w = a_p_stModes[i]->w, h = a_p_stModes[i]->h, hz = (int)(a_p_stModes[i]->refresh_rate + 0.5f);
        if (w < 640 || h < 480)
            continue;
        for (j = 0; j < r3h_iNbModes; j++)
            if (r3h_a_iModes[j][0] == w && r3h_a_iModes[j][1] == h)
                break;
        if (j < r3h_iNbModes) {
            if (hz > r3h_a_iModes[j][2])
                r3h_a_iModes[j][2] = hz;
            continue;
        }
        if (r3h_iNbModes == R3H_C_iMaxModes)
            continue;
        r3h_a_iModes[r3h_iNbModes][0] = w;
        r3h_a_iModes[r3h_iNbModes][1] = h;
        r3h_a_iModes[r3h_iNbModes][2] = hz;
        r3h_iNbModes++;
    }
    SDL_free(a_p_stModes);
    for (i = 1; i < r3h_iNbModes; i++)          /* tri croissant (largeur, puis hauteur)
                                                 * EN: ascending sort (width, then height) */
        for (j = i; j > 0; j--) {
            int *a = r3h_a_iModes[j - 1], *b = r3h_a_iModes[j], t[3];
            if (a[0] < b[0] || (a[0] == b[0] && a[1] <= b[1]))
                break;
            memcpy(t, a, sizeof t);
            memcpy(a, b, sizeof t);
            memcpy(b, t, sizeof t);
        }
}

int R3HOST_DisplayModeCount(void)
{
    if (r3h_iNbModes < 0)
        r3h_vReadModes();
    return r3h_iNbModes;
}

int R3HOST_DisplayMode(int iIndex, int *p_iWidth, int *p_iHeight, int *p_iRefreshHz)
{
    if (iIndex < 0 || iIndex >= R3HOST_DisplayModeCount())
        return 0;
    *p_iWidth = r3h_a_iModes[iIndex][0];
    *p_iHeight = r3h_a_iModes[iIndex][1];
    *p_iRefreshHz = r3h_a_iModes[iIndex][2];
    return 1;
}

int R3HOST_DesktopMode(int *p_iWidth, int *p_iHeight, int *p_iRefreshHz)
{
    const SDL_DisplayMode *p_stMode;
    SDL_DisplayID ulDisplay = SDL_GetPrimaryDisplay();

    if (ulDisplay == 0 || (p_stMode = SDL_GetDesktopDisplayMode(ulDisplay)) == NULL)
        return 0;
    *p_iWidth = p_stMode->w;
    *p_iHeight = p_stMode->h;
    *p_iRefreshHz = (int)(p_stMode->refresh_rate + 0.5f);
    return 1;
}

void R3HOST_WindowRaise(void)
{
    if (r3h_p_stWindow)
        SDL_RaiseWindow(r3h_p_stWindow);
}

void R3HOST_SystemLanguage(char *szOut, unsigned uSize)
{
    int n = 0;
    SDL_Locale **p_p_stLocales = SDL_GetPreferredLocales(&n);
    SDL_strlcpy(szOut, p_p_stLocales != NULL && n > 0 ? p_p_stLocales[0]->language : "", uSize);
    SDL_free(p_p_stLocales);
}

void R3HOST_ShowError(const char *szTitle, const char *szText)
{
    const char *szDriver = SDL_GetCurrentVideoDriver();
    if (szDriver == NULL || strcmp(szDriver, "dummy") == 0 || strcmp(szDriver, "offscreen") == 0)
        return;
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, szTitle, szText, r3h_p_stWindow);
}

void R3HOST_WindowPixelSize(int *p_iWidth, int *p_iHeight)
{
    int w = 0, h = 0;
    if (r3h_p_stWindow)
        SDL_GetWindowSizeInPixels(r3h_p_stWindow, &w, &h);
    *p_iWidth = w;
    *p_iHeight = h;
}

/* ---- Vulkan ---- */
static int r3h_bVulkanLoaded = -1;

static int r3h_bLoadVulkan(void)
{
    if (r3h_bVulkanLoaded < 0)
        r3h_bVulkanLoaded = SDL_Vulkan_LoadLibrary(NULL) ? 1 : 0;
    return r3h_bVulkanLoaded;
}

const char *const *R3HOST_VulkanInstanceExtensions(uint32_t *p_ulCount)
{
    Uint32 n = 0;
    const char *const *a_szExt = NULL;
    if (r3h_bLoadVulkan())
        a_szExt = SDL_Vulkan_GetInstanceExtensions(&n);
    *p_ulCount = a_szExt ? n : 0;
    return a_szExt;
}

/* La fenêtre doit porter SDL_WINDOW_VULKAN : créée sans (le rendu n'est pas connu à sa création), elle est recréée
 * à l'identique avec ce drapeau ; en cas d'échec, l'ancienne forme est rétablie.
 * EN: The window must carry SDL_WINDOW_VULKAN: created without it (the renderer is not known at its creation), it is
 * recreated identically with this flag; on failure, the old form is restored. */
int R3HOST_VulkanCreateSurface(void *p_vInstance, uint64_t *p_ullSurface)
{
    VkSurfaceKHR stSurface = 0;
    if (r3h_p_stWindow == NULL || !r3h_bLoadVulkan())
        return 0;
    if (!(SDL_GetWindowFlags(r3h_p_stWindow) & SDL_WINDOW_VULKAN)) {   /* repli : fenêtre créée sans Vulkan
                                                                        * EN: fallback: window created without Vulkan */
        SDL_WindowFlags ulFlags = SDL_GetWindowFlags(r3h_p_stWindow) &
                                  (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_RESIZABLE);
        char szTitle[256];
        int w, h;
        SDL_Window *p_stNew;
        SDL_strlcpy(szTitle, SDL_GetWindowTitle(r3h_p_stWindow), sizeof szTitle);
        SDL_GetWindowSize(r3h_p_stWindow, &w, &h);
        p_stNew = SDL_CreateWindow(szTitle, w, h, ulFlags | SDL_WINDOW_VULKAN);
        if (p_stNew == NULL)
            return 0;
        SDL_DestroyWindow(r3h_p_stWindow);
        r3h_p_stWindow = p_stNew;
    }
    if (!SDL_Vulkan_CreateSurface(r3h_p_stWindow, (VkInstance)p_vInstance, NULL, &stSurface))
        return 0;
    *p_ullSurface = (uint64_t)stSurface;
    return 1;
}

void R3HOST_PumpEvents(void)
{
    SDL_Event e;
    static int iTrace = -1;
    if (iTrace < 0)
        iTrace = SDL_getenv("R3_TRACE_EVENTS") != NULL;
    while (SDL_PollEvent(&e)) {
        if (iTrace && (e.type == SDL_EVENT_QUIT || (e.type >= SDL_EVENT_WINDOW_FIRST && e.type <= SDL_EVENT_WINDOW_LAST)
                       || e.type == SDL_EVENT_DID_ENTER_BACKGROUND || e.type == SDL_EVENT_WILL_ENTER_FOREGROUND))
            SDL_Log("[event] 0x%x", (unsigned)e.type);
        switch (e.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            r3h_bQuit = 1;
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            r3h_bFocus = 1;
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            r3h_bFocus = 0;
            break;
        case SDL_EVENT_KEY_DOWN:
            /* plein écran ↔ fenêtre : ⌘⌃F (Mac), ⌥↩︎ (Alt+Entrée, PC)
             * EN: full screen ↔ window: ⌘⌃F (Mac), ⌥↩︎ (Alt+Enter, PC) */
            if (!e.key.repeat && ((e.key.key == SDLK_F && (e.key.mod & SDL_KMOD_GUI) && (e.key.mod & SDL_KMOD_CTRL)) ||
                                  ((e.key.key == SDLK_RETURN || e.key.key == SDLK_KP_ENTER) && (e.key.mod & SDL_KMOD_ALT)))) {
                R3HOST_WindowSetFullScreen(!R3HOST_WindowIsFullScreen());
                r3h_bFullScreenToggled = 1;
                r3h_eSwallowed = e.key.scancode;
            }
            break;
        case SDL_EVENT_KEY_UP:
            if (e.key.scancode == r3h_eSwallowed)
                r3h_eSwallowed = SDL_SCANCODE_UNKNOWN;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            r3h_fMouseDx += e.motion.xrel;
            r3h_fMouseDy += e.motion.yrel;
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            r3h_fWheel += e.wheel.y * 120.0f;            /* WHEEL_DELTA par cran | EN: WHEEL_DELTA per notch */
            break;
        case SDL_EVENT_JOYSTICK_ADDED:
        case SDL_EVENT_JOYSTICK_REMOVED:
            r3h_vRefreshPads();
            break;
        default:
            break;
        }
    }
    r3h_vScriptStep();
}

int R3HOST_IsQuitRequested(void) { return r3h_bQuit; }
int R3HOST_HasFocus(void) { return r3h_bFocus; }

int R3HOST_KeyIsDown(uint8_t ucDik)
{
    int n = 0;
    const bool *a_bKeys = SDL_GetKeyboardState(&n);
    SDL_Scancode e = r3h_a_eSdlOfDik[ucDik];
    if (r3h_a256_ucScriptKeys[ucDik])
        return 1;
    if (e == SDL_SCANCODE_UNKNOWN || (int)e >= n || e == r3h_eSwallowed)
        return 0;
    /* une touche DIK peut venir de deux touches SDL (ex. aucune ici) : la table inverse garde la première
     * EN: a DIK key may come from two SDL keys (e.g. none here): the reverse table keeps the first */
    return a_bKeys[e];
}

void R3HOST_KeyboardState(uint8_t a256_ucKeys[256])
{
    int n = 0;
    const bool *a_bKeys = SDL_GetKeyboardState(&n);
    memset(a256_ucKeys, 0, 256);
    for (int i = 0; i < n && i < SDL_SCANCODE_COUNT; i++)
        if (a_bKeys[i] && r3h_a_ucDikOfSdl[i] && i != (int)r3h_eSwallowed)
            a256_ucKeys[r3h_a_ucDikOfSdl[i]] = 0x80;
    for (int i = 0; i < 256; i++)
        a256_ucKeys[i] |= r3h_a256_ucScriptKeys[i];
}

int R3HOST_KeyToChar(uint8_t ucDik, int bShift, char *p_cChar)
{
    SDL_Scancode e = r3h_a_eSdlOfDik[ucDik];
    SDL_Keycode k;
    if (e == SDL_SCANCODE_UNKNOWN)
        return 0;
    k = SDL_GetKeyFromScancode(e, bShift ? SDL_KMOD_SHIFT : SDL_KMOD_NONE, false);
    if (k == 0 || k >= 256 || k < 32) {
        if (k == SDLK_RETURN || k == SDLK_BACKSPACE || k == SDLK_TAB || k == SDLK_ESCAPE) {
            *p_cChar = (char)k;
            return 1;
        }
        return 0;
    }
    *p_cChar = (char)k;
    return 1;
}

void R3HOST_LockState(int *p_bCapsLock, int *p_bNumLock)
{
    SDL_Keymod m = SDL_GetModState();
    *p_bCapsLock = (m & SDL_KMOD_CAPS) != 0;
    *p_bNumLock = (m & SDL_KMOD_NUM) != 0;
}

void R3HOST_MouseRelative(int32_t *p_lDx, int32_t *p_lDy, int32_t *p_lWheel)
{
    *p_lDx = (int32_t)r3h_fMouseDx;
    *p_lDy = (int32_t)r3h_fMouseDy;
    *p_lWheel = (int32_t)r3h_fWheel;
    r3h_fMouseDx -= (float)*p_lDx;                     /* le reste fractionnaire est gardé
                                                        * EN: the fractional remainder is kept */
    r3h_fMouseDy -= (float)*p_lDy;
    r3h_fWheel -= (float)*p_lWheel;
}

uint32_t R3HOST_MouseButtons(void)
{
    SDL_MouseButtonFlags ulButtons = SDL_GetMouseState(NULL, NULL);
    return ((ulButtons & SDL_BUTTON_LMASK) ? 1u : 0u) | ((ulButtons & SDL_BUTTON_RMASK) ? 2u : 0u) |
           ((ulButtons & SDL_BUTTON_MMASK) ? 4u : 0u);
}

void R3HOST_MousePosition(int32_t *p_lX, int32_t *p_lY)
{
    float x = 0, y = 0, fScale, fX, fY;
    SDL_GetMouseState(&x, &y);
    r3h_vLogicalRect(&fScale, &fX, &fY);
    *p_lX = (int32_t)((x - fX) / fScale);
    *p_lY = (int32_t)((y - fY) / fScale);
}

void R3HOST_MouseWarp(int32_t lX, int32_t lY)
{
    float fScale, fX, fY;
    if (r3h_p_stWindow == NULL)
        return;
    r3h_vLogicalRect(&fScale, &fX, &fY);
    SDL_WarpMouseInWindow(r3h_p_stWindow, fX + (float)lX * fScale, fY + (float)lY * fScale);
}

void R3HOST_MouseSetCaptured(int bCaptured)
{
    if (r3h_p_stWindow)
        SDL_SetWindowRelativeMouseMode(r3h_p_stWindow, bCaptured != 0);
}

int R3HOST_PadCount(void) { return r3h_lNbPads; }

const char *R3HOST_PadName(int iPad)
{
    const char *s = (iPad >= 0 && iPad < r3h_lNbPads) ? SDL_GetJoystickName(r3h_a_stPads[iPad].p_stJoystick) : NULL;
    return s ? s : "";
}

void R3HOST_PadGuid(int iPad, uint8_t a16_ucGuid[16])
{
    SDL_GUID stGuid;
    memset(a16_ucGuid, 0, 16);
    if (iPad < 0 || iPad >= r3h_lNbPads)
        return;
    stGuid = SDL_GetJoystickGUID(r3h_a_stPads[iPad].p_stJoystick);
    memcpy(a16_ucGuid, stGuid.data, 16);
    a16_ucGuid[15] ^= (uint8_t)iPad;                   /* deux manettes identiques : identifiants distincts
                                                        * EN: two identical gamepads: distinct identifiers */
}

int R3HOST_PadNbButtons(int iPad)
{
    return (iPad >= 0 && iPad < r3h_lNbPads) ? SDL_GetNumJoystickButtons(r3h_a_stPads[iPad].p_stJoystick) : 0;
}

int R3HOST_PadNbAxes(int iPad)
{
    return (iPad >= 0 && iPad < r3h_lNbPads) ? SDL_GetNumJoystickAxes(r3h_a_stPads[iPad].p_stJoystick) : 0;
}

int R3HOST_PadHasForceFeedback(int iPad)
{
    if (iPad < 0 || iPad >= r3h_lNbPads)
        return 0;
    return SDL_GetBooleanProperty(SDL_GetJoystickProperties(r3h_a_stPads[iPad].p_stJoystick),
                                  SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, false);
}

void R3HOST_PadGetState(int iPad, R3HOST_PadState *p_stState)
{
    SDL_Joystick *j;
    int nAxes, nButtons;
    memset(p_stState, 0, sizeof *p_stState);
    p_stState->lPov = -1;
    if (iPad < 0 || iPad >= r3h_lNbPads)
        return;
    j = r3h_a_stPads[iPad].p_stJoystick;
    nAxes = SDL_GetNumJoystickAxes(j);
    for (int a = 0; a < 6 && a < nAxes; a++)
        p_stState->a6_lAxes[a] = SDL_GetJoystickAxis(j, a);
    nButtons = SDL_GetNumJoystickButtons(j);
    for (int b = 0; b < 32 && b < nButtons; b++)
        if (SDL_GetJoystickButton(j, b))
            p_stState->ulButtons |= 1u << b;
    if (SDL_GetNumJoystickHats(j) > 0) {
        static const int32_t a_lPov[16] = {-1, 0, 9000, 4500, 18000, -1, 13500, -1, 27000, 31500, -1, -1,
                                           22500, -1, -1, -1};
        p_stState->lPov = a_lPov[SDL_GetJoystickHat(j, 0) & 15];
    }
}

void R3HOST_PadRumble(int iPad, int32_t lMagnitude, uint32_t ulDurationMs)
{
    uint32_t ulStrength;
    if (iPad < 0 || iPad >= r3h_lNbPads)
        return;
    if (lMagnitude < 0)
        lMagnitude = -lMagnitude;
    if (lMagnitude > 10000)
        lMagnitude = 10000;
    ulStrength = (uint32_t)lMagnitude * 0xFFFFu / 10000u;
    SDL_RumbleJoystick(r3h_a_stPads[iPad].p_stJoystick, (Uint16)ulStrength, (Uint16)ulStrength,
                       ulDurationMs ? ulDurationMs : 0xFFFFFFFFu);
}

void R3HOST_PadRumbleStop(int iPad)
{
    if (iPad >= 0 && iPad < r3h_lNbPads)
        SDL_RumbleJoystick(r3h_a_stPads[iPad].p_stJoystick, 0, 0, 0);
}
