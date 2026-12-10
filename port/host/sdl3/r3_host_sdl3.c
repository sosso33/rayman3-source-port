/*
 * port/host/sdl3/r3_host_sdl3.c — dorsal SDL3 de la fenêtre et des entrées (port/host/r3_host.h).
 */
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <string.h>

#include "../r3_host.h"

static SDL_Window *r3h_p_stWindow;
static int r3h_bQuit, r3h_bFocus = 1;
static float r3h_fMouseDx, r3h_fMouseDy, r3h_fWheel;

/* ---- Codes de balayage : SDL (USB HID) → DirectInput (DIK) ---- */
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
    /* DIK des lettres A à Z (disposition QWERTY des codes de balayage) */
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

/* ---- Manettes ---- */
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

int R3HOST_WindowCreate(const char *szTitle, int iWidth, int iHeight, int bFullScreen)
{
    SDL_WindowFlags ulFlags = SDL_WINDOW_HIGH_PIXEL_DENSITY | (bFullScreen ? SDL_WINDOW_FULLSCREEN : 0);
    r3h_p_stWindow = SDL_CreateWindow(szTitle, iWidth, iHeight, ulFlags);
    return r3h_p_stWindow != NULL;
}

void R3HOST_WindowSetTitle(const char *szTitle)
{
    if (r3h_p_stWindow)
        SDL_SetWindowTitle(r3h_p_stWindow, szTitle);
}

void R3HOST_WindowGetSize(int *p_iWidth, int *p_iHeight)
{
    int w = 0, h = 0;
    if (r3h_p_stWindow)
        SDL_GetWindowSize(r3h_p_stWindow, &w, &h);
    *p_iWidth = w;
    *p_iHeight = h;
}

void *R3HOST_WindowNative(void) { return r3h_p_stWindow; }

/* ---- Modes de l'écran principal (lus une fois, après R3HOST_Init) ---- */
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
    for (i = 1; i < r3h_iNbModes; i++)          /* tri croissant (largeur, puis hauteur) */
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
 * à l'identique avec ce drapeau ; en cas d'échec, l'ancienne forme est rétablie. */
int R3HOST_VulkanCreateSurface(void *p_vInstance, uint64_t *p_ullSurface)
{
    VkSurfaceKHR stSurface = 0;
    if (r3h_p_stWindow == NULL || !r3h_bLoadVulkan())
        return 0;
    if (!(SDL_GetWindowFlags(r3h_p_stWindow) & SDL_WINDOW_VULKAN)) {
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
    while (SDL_PollEvent(&e)) {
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
        case SDL_EVENT_MOUSE_MOTION:
            r3h_fMouseDx += e.motion.xrel;
            r3h_fMouseDy += e.motion.yrel;
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            r3h_fWheel += e.wheel.y * 120.0f;            /* WHEEL_DELTA par cran */
            break;
        case SDL_EVENT_JOYSTICK_ADDED:
        case SDL_EVENT_JOYSTICK_REMOVED:
            r3h_vRefreshPads();
            break;
        default:
            break;
        }
    }
}

int R3HOST_IsQuitRequested(void) { return r3h_bQuit; }
int R3HOST_HasFocus(void) { return r3h_bFocus; }

int R3HOST_KeyIsDown(uint8_t ucDik)
{
    int n = 0;
    const bool *a_bKeys = SDL_GetKeyboardState(&n);
    SDL_Scancode e = r3h_a_eSdlOfDik[ucDik];
    if (e == SDL_SCANCODE_UNKNOWN || (int)e >= n)
        return 0;
    /* une touche DIK peut venir de deux touches SDL (ex. aucune ici) : la table inverse garde la première */
    return a_bKeys[e];
}

void R3HOST_KeyboardState(uint8_t a256_ucKeys[256])
{
    int n = 0;
    const bool *a_bKeys = SDL_GetKeyboardState(&n);
    memset(a256_ucKeys, 0, 256);
    for (int i = 0; i < n && i < SDL_SCANCODE_COUNT; i++)
        if (a_bKeys[i] && r3h_a_ucDikOfSdl[i])
            a256_ucKeys[r3h_a_ucDikOfSdl[i]] = 0x80;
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
    r3h_fMouseDx -= (float)*p_lDx;                     /* le reste fractionnaire est gardé */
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
    float x = 0, y = 0;
    SDL_GetMouseState(&x, &y);
    *p_lX = (int32_t)x;
    *p_lY = (int32_t)y;
}

void R3HOST_MouseWarp(int32_t lX, int32_t lY)
{
    if (r3h_p_stWindow)
        SDL_WarpMouseInWindow(r3h_p_stWindow, (float)lX, (float)lY);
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
    a16_ucGuid[15] ^= (uint8_t)iPad;                   /* deux manettes identiques : identifiants distincts */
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
