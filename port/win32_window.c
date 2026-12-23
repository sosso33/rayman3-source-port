/*
 * port/win32_window.c — fenêtre, messages, clavier, curseur et GDI Win32 vus par le jeu, servis par l'interface
 * de l'hôte (port/host/r3_host.h ; dorsal SDL3). Déclarations côté jeu : src/platform/r3_port.h.
 *
 * Messages : la fenêtre et sa procédure appartenaient à la couche C++ du portage Mac (CMacGame). Ici, PeekMessageA
 * pompe les événements de l'hôte et laisse la colle du jeu (port/glue/) reporter focus et fermeture dans la
 * structure du jeu (EngMain_g_stMainInfo) ; aucun message n'est rendu au jeu.
 *
 * GDI : le jeu ne s'en sert que pour l'image « restauration des données » à la reprise du focus en plein écran
 * (fn_vDisplayRestoringDataBitmap) ; sans effet ici (le rendu passera par la couche de rendu).
 *
 * EN: port/win32_window.c — Win32 window, messages, keyboard, cursor and GDI seen by the game, served by the host
 * interface (port/host/r3_host.h; SDL3 backend). Game-side declarations: src/platform/r3_port.h.
 *
 * Messages: the window and its procedure belonged to the C++ layer of the Mac port (CMacGame). Here, PeekMessageA
 * pumps the host events and lets the game glue (port/glue/) report focus and closing into the game's
 * structure (EngMain_g_stMainInfo); no message is returned to the game.
 *
 * GDI: the game only uses it for the "restoring data" image when focus returns in full screen
 * (fn_vDisplayRestoringDataBitmap); no effect here (rendering will go through the render layer).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host/r3_host.h"
#include "r3_lang.h"
#include "r3_path.h"

void R3GLUE_vSyncHostState(void);     /* port/glue/r3_glue.c (côté jeu) | EN: port/glue/r3_glue.c (game side) */

/* ---- Messages ---- */
typedef struct R3_MSG {               /* = src/platform/r3_port.h */
    void *hWnd;
    uint32_t uiMessage, wParam;
    int32_t lParam;
    uint32_t ulTime;
    int32_t a2_lPoint[2];
} R3_MSG;

static int r3_bQuitPosted, r3_bCloseSent;

/* Procédure de la fenêtre enregistrée par le jeu (RegisterClassA : fn_l_WinMain_WndProc)
 * EN: Window procedure registered by the game (RegisterClassA: fn_l_WinMain_WndProc) */
typedef int32_t (*r3_tdfnWndProc)(void *hWnd, uint32_t uiMessage, uint32_t wParam, int32_t lParam);
static r3_tdfnWndProc r3_p_fnWndProc;
static void *r3_hMainWnd;

#define R3_WM_CLOSE 0x0010
#define R3_C_szPortPrefs "\\Preferences\\Rayman3Port.ini"
uint32_t GetPrivateProfileIntA(const char *, const char *, int32_t, const char *);
int32_t WritePrivateProfileStringA(const char *, const char *, const char *, const char *);

/* Pompe les événements de l'hôte. Le focus est reporté par la colle (comme le faisait CMacGame) ; la fermeture de
 * la fenêtre devient un WM_CLOSE rendu au jeu, que DispatchMessageA passe à sa procédure (fin propre).
 * EN: Pumps the host events. Focus is reported by the glue (as CMacGame did); closing
 * the window becomes a WM_CLOSE returned to the game, which DispatchMessageA passes to its procedure (clean exit). */
int32_t PeekMessageA(R3_MSG *p_stMsg, void *hWnd, uint32_t uiFilterMin, uint32_t uiFilterMax, uint32_t uiRemove)
{
    (void)hWnd; (void)uiFilterMin; (void)uiFilterMax; (void)uiRemove;
    R3HOST_PumpEvents();
    if (R3HOST_WindowTakeFullScreenToggle())         /* bascule de l'utilisateur : gardée pour le prochain lancement
                                                      * EN: user toggle: kept for the next launch */
        WritePrivateProfileStringA("Rayman3", "FullScreen", R3HOST_WindowIsFullScreen() ? "1" : "0", R3_C_szPortPrefs);
    R3GLUE_vSyncHostState();
    if (R3HOST_IsQuitRequested() && !r3_bCloseSent) {
        r3_bCloseSent = 1;
        memset(p_stMsg, 0, sizeof *p_stMsg);
        p_stMsg->hWnd = r3_hMainWnd;
        p_stMsg->uiMessage = R3_WM_CLOSE;
        return 1;
    }
    return 0;
}

int32_t TranslateMessage(const R3_MSG *p_stMsg) { (void)p_stMsg; return 0; }
int32_t DispatchMessageA(const R3_MSG *p_stMsg)
{
    if (r3_p_fnWndProc)
        return r3_p_fnWndProc(p_stMsg->hWnd, p_stMsg->uiMessage, p_stMsg->wParam, p_stMsg->lParam);
    return 0;
}

/* ---- Classe et création de la fenêtre (WinMain, fn_b_WinMain_CreateMainWindow) ----
 * EN: ---- Window class and creation (WinMain, fn_b_WinMain_CreateMainWindow) ---- */
typedef struct R3_WNDCLASSA {         /* = src/platform/r3_port.h */
    uint32_t ulStyle;
    r3_tdfnWndProc p_fnWndProc;
    int32_t lClassExtra, lWindowExtra;
    void *hInstance, *hIcon, *hCursor, *hBackground;
    const char *szMenuName, *szClassName;
} R3_WNDCLASSA;

uint16_t RegisterClassA(const R3_WNDCLASSA *p_stClass)
{
    r3_p_fnWndProc = p_stClass->p_fnWndProc;
    return 1;
}

void *LoadIconA(void *hInstance, uint32_t ulIconName)
{
    (void)hInstance;
    return (void *)(uintptr_t)(ulIconName ? ulIconName : 1);
}

#define R3_CW_USEDEFAULT ((int32_t)0x80000000)
void *CreateWindowExA(uint32_t ulExStyle, const char *szClassName, const char *szWindowName, uint32_t ulStyle,
                      int32_t lX, int32_t lY, int32_t lWidth, int32_t lHeight, void *hParent, void *hMenu,
                      void *hInstance, void *p_vParam)
{
    (void)ulExStyle; (void)szClassName; (void)ulStyle; (void)lX; (void)lY; (void)hParent; (void)hMenu;
    (void)hInstance; (void)p_vParam;
    if (lWidth <= 0 || lWidth == R3_CW_USEDEFAULT)
        lWidth = 1024;
    if (lHeight <= 0 || lHeight == R3_CW_USEDEFAULT)
        lHeight = 768;
    /* plein écran : réglage « FullScreen » des préférences du portage (lu aussi par le jeu, CMacGame::GetFullScreen)
     * EN: full screen: "FullScreen" setting of the port preferences (also read by the game, CMacGame::GetFullScreen) */
    if (!R3HOST_WindowCreate(szWindowName ? szWindowName : "Rayman 3", lWidth, lHeight,
                             GetPrivateProfileIntA("Rayman3", "FullScreen", 0, R3_C_szPortPrefs) != 0))
        return NULL;
    r3_hMainWnd = R3HOST_WindowNative();
    return r3_hMainWnd;
}
int32_t DefWindowProcA(void *hWnd, uint32_t uiMessage, uint32_t wParam, int32_t lParam)
{
    (void)hWnd; (void)uiMessage; (void)wParam; (void)lParam;
    return 0;
}
void PostQuitMessage(int32_t lExitCode) { (void)lExitCode; r3_bQuitPosted = 1; }
int R3_bQuitPosted(void) { return r3_bQuitPosted || R3HOST_IsQuitRequested(); }

/* Fichier de données introuvable (appelé par le jeu en natif : niveaux, src/mnc/mnc.c ; vignettes, src/vig/vig.c ;
 * textures, src/gli/gli_dx8.c ; démos, src/demo/demo.c). Sur PC, le jeu attend le CD en boucle ; le portage Mac fait demander le CD par une fenêtre. Ici les données
 * sont installées : il n'y a pas de CD à attendre ; message (sortie d'erreur et boîte) puis fin du programme.
 * EN: Data file not found (called by the game natively: levels, src/mnc/mnc.c; loading pictures, src/vig/vig.c;
 * textures, src/gli/gli_dx8.c; demos, src/demo/demo.c). On PC, the game waits for the CD in a loop; the Mac port has a window ask for the CD. Here the data
 * are installed: there is no CD to wait for; message (standard error and box) then program exit. */
void R3_vFatalMissingDataFile(const char *szGameFile)
{
    char szHost[R3_C_ulMaxPath], szText[2 * R3_C_ulMaxPath + 256];
    if (!R3_bHostPath(szGameFile, szHost, sizeof szHost))
        snprintf(szHost, sizeof szHost, "?");
    snprintf(szText, sizeof szText,
             R3_TR("Fichier de données introuvable :\n%s\n(%s)\n\nLe jeu ne peut pas continuer. Vérifiez le dossier "
                   "des données (R3_DATA_DIR).%s",
                   "Data file not found:\n%s\n(%s)\n\nThe game cannot continue. Check the data folder "
                   "(R3_DATA_DIR).%s"),
             szGameFile, szHost,
             strstr(szGameFile, ".lvl") == NULL ? "" :
             R3_TR(" Un nom de niveau vide vient en général d'une sauvegarde absente ou illisible.",
                   " An empty level name usually comes from a missing or unreadable save."));
    fprintf(stderr, "[Rayman 3] %s\n", szText);
    R3HOST_ShowError("Rayman 3", szText);
    exit(1);
}

int32_t MessageBoxA(void *hWnd, const char *szText, const char *szCaption, uint32_t ulType)
{
    (void)hWnd; (void)ulType;
    fprintf(stderr, "[%s] %s\n", szCaption ? szCaption : "Rayman 3", szText ? szText : "");
    return 1;                                     /* IDOK */
}

/* ---- Fenêtre ---- | EN: ---- Window ---- */
typedef struct R3_RECT {
    int32_t lLeft, lTop, lRight, lBottom;
} R3_RECT;

int32_t SetWindowTextA(void *hWnd, const char *szText) { (void)hWnd; R3HOST_WindowSetTitle(szText); return 1; }
int32_t UpdateWindow(void *hWnd) { (void)hWnd; return 1; }
int32_t SetForegroundWindow(void *hWnd) { (void)hWnd; R3HOST_WindowRaise(); return 1; }

int32_t GetClientRect(void *hWnd, R3_RECT *p_stRect)
{
    int w, h;
    (void)hWnd;
    R3HOST_WindowGetSize(&w, &h);
    p_stRect->lLeft = p_stRect->lTop = 0;
    p_stRect->lRight = w;
    p_stRect->lBottom = h;
    return 1;
}

int32_t GetWindowRect(void *hWnd, int32_t *a4_lRect)
{
    int w, h;
    (void)hWnd;
    R3HOST_WindowGetSize(&w, &h);
    a4_lRect[0] = a4_lRect[1] = 0;
    a4_lRect[2] = w;
    a4_lRect[3] = h;
    return 1;
}

void *GetModuleHandleA(const char *szModule) { (void)szModule; return (void *)(intptr_t)0x400000; }

/* ---- Curseur ---- | EN: ---- Cursor ---- */
int32_t GetCursorPos(int32_t *a2_lPoint)
{
    R3HOST_MousePosition(&a2_lPoint[0], &a2_lPoint[1]);
    return 1;
}
int32_t SetCursorPos(int32_t lX, int32_t lY) { R3HOST_MouseWarp(lX, lY); return 1; }

/* ---- Clavier : touches virtuelles (VK) ↔ codes DIK ---- | EN: ---- Keyboard: virtual keys (VK) ↔ DIK codes ---- */
#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_PAUSE 0x13
#define VK_CAPITAL 0x14
#define VK_ESCAPE 0x1B
#define VK_SPACE 0x20
#define VK_NUMLOCK 0x90
#define VK_SCROLL 0x91

/* VK d'un code DIK (MapVirtualKeyEx, type 1 : code de balayage → touche virtuelle, sans distinguer gauche et
 * droite), disposition QWERTY des codes de balayage
 * EN: VK of a DIK code (MapVirtualKeyEx, type 1: scan code → virtual key, without telling left and
 * right apart), QWERTY layout of the scan codes */
static uint8_t r3_a256_ucVkOfDik[256];

static void r3_vInitVkTable(void)
{
    static const char szRow1[] = "1234567890", szRowQ[] = "QWERTYUIOP", szRowA[] = "ASDFGHJKL", szRowZ[] = "ZXCVBNM";
    uint8_t *t = r3_a256_ucVkOfDik;
    if (t[0x01])
        return;
    for (int i = 0; i < 10; i++)
        t[0x02 + i] = (uint8_t)szRow1[i];
    for (int i = 0; i < 10; i++)
        t[0x10 + i] = (uint8_t)szRowQ[i];
    for (int i = 0; i < 9; i++)
        t[0x1E + i] = (uint8_t)szRowA[i];
    for (int i = 0; i < 7; i++)
        t[0x2C + i] = (uint8_t)szRowZ[i];
    for (int i = 0; i < 10; i++)
        t[0x3B + i] = (uint8_t)(0x70 + i);        /* F1 à F10 */
    t[0x57] = 0x7A;                               /* F11 */
    t[0x58] = 0x7B;                               /* F12 */
    t[0x01] = VK_ESCAPE;
    t[0x0C] = 0xBD;                               /* VK_OEM_MINUS */
    t[0x0D] = 0xBB;                               /* VK_OEM_PLUS */
    t[0x0E] = VK_BACK;
    t[0x0F] = VK_TAB;
    t[0x1A] = 0xDB;                               /* VK_OEM_4 [ */
    t[0x1B] = 0xDD;                               /* VK_OEM_6 ] */
    t[0x1C] = VK_RETURN;
    t[0x1D] = VK_CONTROL;
    t[0x27] = 0xBA;                               /* VK_OEM_1 ; */
    t[0x28] = 0xDE;                               /* VK_OEM_7 ' */
    t[0x29] = 0xC0;                               /* VK_OEM_3 ` */
    t[0x2A] = VK_SHIFT;
    t[0x2B] = 0xDC;                               /* VK_OEM_5 \ */
    t[0x33] = 0xBC;                               /* VK_OEM_COMMA */
    t[0x34] = 0xBE;                               /* VK_OEM_PERIOD */
    t[0x35] = 0xBF;                               /* VK_OEM_2 / */
    t[0x36] = VK_SHIFT;
    t[0x37] = 0x6A;                               /* VK_MULTIPLY */
    t[0x38] = VK_MENU;
    t[0x39] = VK_SPACE;
    t[0x3A] = VK_CAPITAL;
    t[0x45] = VK_NUMLOCK;
    t[0x46] = VK_SCROLL;
    t[0x47] = 0x24; t[0x48] = 0x26; t[0x49] = 0x21;   /* pavé sans verrouillage : début, haut, page haut
                                                       * EN: keypad with Num Lock off: home, up, page up */
    t[0x4A] = 0x6D;                               /* VK_SUBTRACT */
    t[0x4B] = 0x25; t[0x4C] = 0x0C; t[0x4D] = 0x27;   /* gauche, VK_CLEAR, droite | EN: left, VK_CLEAR, right */
    t[0x4E] = 0x6B;                               /* VK_ADD */
    t[0x4F] = 0x23; t[0x50] = 0x28; t[0x51] = 0x22;   /* fin, bas, page bas | EN: end, down, page down */
    t[0x52] = 0x2D; t[0x53] = 0x2E;                   /* insertion, suppression | EN: insert, delete */
    t[0x56] = 0xE2;                               /* VK_OEM_102 */
    t[0x9C] = VK_RETURN;
    t[0x9D] = VK_CONTROL;
    t[0xB5] = 0x6F;                               /* VK_DIVIDE */
    t[0xB7] = 0x2C;                               /* VK_SNAPSHOT */
    t[0xB8] = VK_MENU;
    t[0xC5] = VK_PAUSE;
    t[0xC7] = 0x24; t[0xC8] = 0x26; t[0xC9] = 0x21; t[0xCB] = 0x25; t[0xCD] = 0x27;
    t[0xCF] = 0x23; t[0xD0] = 0x28; t[0xD1] = 0x22; t[0xD2] = 0x2D; t[0xD3] = 0x2E;
    t[0xDB] = 0x5B; t[0xDC] = 0x5C; t[0xDD] = 0x5D;   /* VK_LWIN, VK_RWIN, VK_APPS */
}

uint32_t MapVirtualKeyExA(uint32_t ulCode, uint32_t ulMapType, void *hKeyboardLayout)
{
    (void)hKeyboardLayout;
    r3_vInitVkTable();
    if (ulMapType == 1 && ulCode < 256)           /* MAPVK_VSC_TO_VK */
        return r3_a256_ucVkOfDik[ulCode];
    if (ulMapType == 0)                           /* MAPVK_VK_TO_VSC */
        for (int i = 1; i < 256; i++)
            if (r3_a256_ucVkOfDik[i] == ulCode)
                return (uint32_t)i;
    return 0;
}

/* Une touche virtuelle est enfoncée si l'une des touches DIK qui la produisent l'est.
 * EN: A virtual key is down if one of the DIK keys that produce it is. */
static int r3_bVkDown(int32_t lVk)
{
    r3_vInitVkTable();
    for (int i = 1; i < 256; i++)
        if (r3_a256_ucVkOfDik[i] == (uint8_t)lVk && R3HOST_KeyIsDown((uint8_t)i))
            return 1;
    return 0;
}

int16_t GetAsyncKeyState(int32_t lVirtualKey) { return r3_bVkDown(lVirtualKey) ? (int16_t)0x8000 : 0; }

int16_t GetKeyState(int32_t lVirtualKey)
{
    int bCaps, bNum;
    int16_t w = r3_bVkDown(lVirtualKey) ? (int16_t)0x8000 : 0;
    R3HOST_LockState(&bCaps, &bNum);
    if ((lVirtualKey == VK_CAPITAL && bCaps) || (lVirtualKey == VK_NUMLOCK && bNum))
        w |= 1;                                   /* bit de basculement | EN: toggle bit */
    return w;
}

/* ToAsciiEx : caractère de la touche (code DIK ulScanCode) d'après la disposition de l'hôte ; Maj (et le
 * verrouillage des majuscules pour les lettres) d'après l'état de touches passé par le jeu.
 * EN: ToAsciiEx: character of the key (DIK code ulScanCode) according to the host layout; Shift (and
 * Caps Lock for letters) according to the key state passed by the game. */
int32_t ToAsciiEx(uint32_t ulVirtualKey, uint32_t ulScanCode, const uint8_t *p_ucKeyState, uint16_t *p_uwChar,
                  uint32_t ulFlags, void *hKeyboardLayout)
{
    char c;
    int bShift = (p_ucKeyState[VK_SHIFT] & 0x80) != 0;
    (void)ulFlags; (void)hKeyboardLayout;
    if (ulVirtualKey >= 'A' && ulVirtualKey <= 'Z' && (p_ucKeyState[VK_CAPITAL] & 1))
        bShift = !bShift;
    if (p_ucKeyState[VK_CONTROL] & 0x80)
        return 0;
    if (!R3HOST_KeyToChar((uint8_t)ulScanCode, bShift, &c))
        return 0;
    *p_uwChar = (uint8_t)c;
    return 1;
}

int32_t GetKeyboardLayoutNameA(char *szLayoutName) { strcpy(szLayoutName, "00000409"); return 1; }
void *LoadKeyboardLayoutA(const char *szLayoutName, uint32_t ulFlags)
{
    (void)szLayoutName; (void)ulFlags;
    return (void *)(intptr_t)0x04090409;
}

/* ---- GDI (image de restauration : sans effet) ---- | EN: ---- GDI (restore image: no effect) ---- */
typedef struct R3_PAINTSTRUCT {
    void *hDC;
    int32_t bErase;
    R3_RECT stPaint;
    int32_t bRestore, bIncUpdate;
    uint8_t a32_ucReserved[32];
} R3_PAINTSTRUCT;

static int r3_lFakeDC;
void *BeginPaint(void *hWnd, R3_PAINTSTRUCT *p_stPaint)
{
    (void)hWnd;
    memset(p_stPaint, 0, sizeof *p_stPaint);
    p_stPaint->hDC = &r3_lFakeDC;
    return &r3_lFakeDC;
}
int32_t EndPaint(void *hWnd, const R3_PAINTSTRUCT *p_stPaint) { (void)hWnd; (void)p_stPaint; return 1; }
void *GetDC(void *hWnd) { (void)hWnd; return &r3_lFakeDC; }
int32_t ReleaseDC(void *hWnd, void *hDC) { (void)hWnd; (void)hDC; return 1; }
void *CreateCompatibleDC(void *hDC) { (void)hDC; return &r3_lFakeDC; }
int32_t DeleteDC(void *hDC) { (void)hDC; return 1; }
void *SelectObject(void *hDC, void *hObject) { (void)hDC; (void)hObject; return NULL; }
int32_t BitBlt(void *hDstDC, int32_t lX, int32_t lY, int32_t lWidth, int32_t lHeight, void *hSrcDC, int32_t lSrcX,
               int32_t lSrcY, uint32_t ulRop)
{
    (void)hDstDC; (void)lX; (void)lY; (void)lWidth; (void)lHeight; (void)hSrcDC; (void)lSrcX; (void)lSrcY; (void)ulRop;
    return 1;
}
int32_t DrawTextA(void *hDC, const char *szText, int32_t lCount, R3_RECT *p_stRect, uint32_t ulFormat)
{
    (void)hDC; (void)szText; (void)lCount; (void)p_stRect; (void)ulFormat;
    return 0;
}
uint32_t SetTextColor(void *hDC, uint32_t ulColor) { (void)hDC; (void)ulColor; return 0; }
int32_t GetObjectA(void *hObject, int32_t lSize, void *p_vObject)
{
    (void)hObject;
    if (p_vObject && lSize > 0)
        memset(p_vObject, 0, (size_t)lSize);     /* BITMAP vide : l'appelant ne dessine rien
                                                  * EN: empty BITMAP: the caller draws nothing */
    return 0;
}
