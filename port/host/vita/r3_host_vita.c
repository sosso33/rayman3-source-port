/*
 * port/host/vita/r3_host_vita.c — dorsal PS Vita de l'hôte (port/host/r3_host.h) : écran, commandes, journal.
 *
 * Écran : 960 × 544, toujours « plein écran » ; l'affichage lui-même est fait par le dorsal de rendu GXM
 * (port/render/gxm/), qui n'a pas besoin de fenêtre (R3HOST_WindowNative rend un simple jeton).
 *
 * Commandes, présentées au jeu comme une manette DirectInput dans l'ordre de ses réglages par défaut (relevés avec
 * R3_DUMP_CONTROLS=1 : Pad_Camera_Look bouton 0, Pad_Affiche_Jauge 1, Pad_Sauter 2, Pad_Tirer 3, Pad_Baisser 4,
 * Pad_Strafe 5, Pad_Help 8, Pad_Start 11) :
 *   △ 0 vue libre      ○ 1 grimace      ✕ 2 saut      □ 3 tir      L 4 roulade      R 5 pas de côté
 *   SELECT 8 aide      START 11 menu ; stick gauche axes X, Y ; stick droit axes Z, Rz (caméra : Action_Pad0_AxeZ,
 *   Action_Pad0_AxeV du jeu) ; croix : chapeau (POV).
 * Les menus du jeu se pilotent aussi au clavier : la croix donne en plus les flèches, ✕ la touche Entrée.
 *
 * Journal : la sortie standard et la sortie d'erreur vont dans R3SYS_UserDir()/r3.log.
 * Mémoire : tas de newlib de 192 Mo (budget mesuré : 124 Mo au plus haut, docs/portage_natif.md), pile du fil
 * principal de 4 Mo (le jeu garde 426 Ko sur la pile dans GLI_vSendEITToSpriteGenerator).
 */
#include "../r3_host.h"
#include "../../sys/r3_sys.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <reent.h>

#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/power.h>

/* tas : pointe mesurée à 113-124 Mo en 64 bits pendant les chargements (docs/portage_natif.md) ; la mémoire étendue
 * (ATTRIBUTE2=12 dans param.sfo, build_vita.sh) laisse la place au tampon de paramètres de GXM et aux réserves du
 * rendu. Sans elle, 192 Mo de tas faisaient échouer sceGxmInitialize sur la console (Vita3K ne borne pas la mémoire). */
int _newlib_heap_size_user = 192 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 4 * 1024 * 1024;

#define R3HV_C_lWidth 960
#define R3HV_C_lHeight 544

static SceCtrlData r3hv_stPad;
static uint8_t r3hv_a256_ucKeys[256];

/* Bouton DirectInput n → bouton de la Vita */
static const unsigned r3hv_a12_ulButton[12] = {
    SCE_CTRL_TRIANGLE, SCE_CTRL_CIRCLE, SCE_CTRL_CROSS, SCE_CTRL_SQUARE, SCE_CTRL_LTRIGGER, SCE_CTRL_RTRIGGER,
    0, 0, SCE_CTRL_SELECT, 0, 0, SCE_CTRL_START};

/* Journal. Avec la bibliothèque C de vitasdk, printf écrit sur le stdout du contexte du fil appelant (__getreent),
 * et ces flux standard ne mènent nulle part (stdout sur le descripteur 0, stderr fermé). Fil principal : ses flux
 * deviennent le fichier du journal, sans tampon (complet même si le jeu s'arrête net). Autres fils : leurs écritures
 * sur les descripteurs 0 à 2 sont interceptées (_write_r, éditeur de liens : --wrap=_write_r,
 * tools/native/build_vita.sh) et vont au même fichier. */
struct _reent *__getreent(void);
static FILE *r3hv_p_stLog;
_ssize_t __real__write_r(struct _reent *p_stReent, int iFd, const void *p_vBuf, size_t ulSize);
_ssize_t __wrap__write_r(struct _reent *p_stReent, int iFd, const void *p_vBuf, size_t ulSize)
{
    if (iFd >= 0 && iFd <= 2 && r3hv_p_stLog != NULL)
        return __real__write_r(p_stReent, fileno(r3hv_p_stLog), p_vBuf, ulSize);
    return __real__write_r(p_stReent, iFd, p_vBuf, ulSize);
}

int R3HOST_Init(void)
{
    char szLog[600];
    FILE *f;
    snprintf(szLog, sizeof szLog, "%s%cr3.log", R3SYS_UserDir(), R3SYS_PathSeparator());
    f = fopen(szLog, "w");
    if (f != NULL) {
        setvbuf(f, NULL, _IONBF, 0);
        __getreent()->_stdout = __getreent()->_stderr = f;
        r3hv_p_stLog = f;
    }
    {
        SceKernelFreeMemorySizeInfo stFree;

        stFree.size = sizeof stFree;
        if (sceKernelGetFreeMemorySize(&stFree) >= 0)
            fprintf(stderr, "[vita] mémoire libre au départ : principale %d Ko, cdram %d Ko, phycont %d Ko (tas %d Mo)\n",
                    stFree.size_user >> 10, stFree.size_cdram >> 10, stFree.size_phycont >> 10,
                    _newlib_heap_size_user >> 20);
    }
    /* variables d'environnement de mise au point (pas d'environnement sur la console) : lignes « CLÉ=VALEUR » de
     * R3SYS_UserDir()/env.txt (« # » : commentaire) */
    {
        char szEnv[600], szLine[512];
        FILE *e;
        snprintf(szEnv, sizeof szEnv, "%s%cenv.txt", R3SYS_UserDir(), R3SYS_PathSeparator());
        e = fopen(szEnv, "r");
        while (e != NULL && fgets(szLine, sizeof szLine, e) != NULL) {
            char *p = strchr(szLine, '='), *q = szLine + strlen(szLine);
            while (q > szLine && (q[-1] == '\n' || q[-1] == '\r' || q[-1] == ' '))
                *--q = '\0';
            if (szLine[0] == '#' || p == NULL)
                continue;
            *p = '\0';
            setenv(szLine, p + 1, 1);
            printf("[vita] env.txt : %s=%s\n", szLine, p + 1);
        }
        if (e != NULL)
            fclose(e);
    }
    /* processeur à 444 MHz, GPU à 222 MHz (les valeurs hautes permises aux applications) */
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    printf("[vita] hôte prêt : journal %s\n", szLog);
    return 1;
}

void R3HOST_Quit(void) { fflush(stdout); }

/* ---- Écran ---- */
int R3HOST_WindowCreate(const char *szTitle, int iWidth, int iHeight, int bFullScreen)
{
    (void)szTitle;
    (void)bFullScreen;
    if (iWidth != R3HV_C_lWidth || iHeight != R3HV_C_lHeight)
        printf("[vita] résolution demandée %dx%d : l'écran est de 960x544 (réglages Width, Height)\n", iWidth, iHeight);
    return 1;
}
void R3HOST_WindowSetTitle(const char *szTitle) { (void)szTitle; }
void R3HOST_WindowSetTitleSuffix(const char *szSuffix) { (void)szSuffix; }
void R3HOST_WindowGetSize(int *p_iWidth, int *p_iHeight)
{
    *p_iWidth = R3HV_C_lWidth;
    *p_iHeight = R3HV_C_lHeight;
}
int R3HOST_WindowIsFullScreen(void) { return 1; }
void R3HOST_WindowSetFullScreen(int bFullScreen) { (void)bFullScreen; }
int R3HOST_WindowTakeFullScreenToggle(void) { return 0; }
/* Jeton non nul : la fenêtre Win32 émulée (port/win32_window.c) en fait sa poignée, et une poignée nulle est un échec
 * pour le jeu. Le rendu GXM ne s'en sert pas. */
static char r3hv_cWindow;
void *R3HOST_WindowNative(void) { return &r3hv_cWindow; }
void R3HOST_WindowRaise(void) {}
void R3HOST_WindowPixelSize(int *p_iWidth, int *p_iHeight) { R3HOST_WindowGetSize(p_iWidth, p_iHeight); }
void R3HOST_ShowError(const char *szTitle, const char *szText)
{
    printf("[erreur] %s : %s\n", szTitle ? szTitle : "", szText ? szText : "");
    fflush(stdout);
}

const char *const *R3HOST_VulkanInstanceExtensions(uint32_t *p_ulCount)
{
    *p_ulCount = 0;
    return NULL;
}
int R3HOST_VulkanCreateSurface(void *p_vInstance, uint64_t *p_ullSurface)
{
    (void)p_vInstance;
    (void)p_ullSurface;
    return 0;
}

int R3HOST_DisplayModeCount(void) { return 1; }
int R3HOST_DisplayMode(int iIndex, int *p_iWidth, int *p_iHeight, int *p_iRefreshHz)
{
    if (iIndex != 0)
        return 0;
    *p_iWidth = R3HV_C_lWidth;
    *p_iHeight = R3HV_C_lHeight;
    *p_iRefreshHz = 60;
    return 1;
}
int R3HOST_DesktopMode(int *p_iWidth, int *p_iHeight, int *p_iRefreshHz) { return R3HOST_DisplayMode(0, p_iWidth, p_iHeight, p_iRefreshHz); }

/* ---- Événements ---- */
void R3HOST_PumpEvents(void)
{
    unsigned b;
    sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);   /* pas de mise en veille pendant le jeu */
    if (sceCtrlPeekBufferPositive(0, &r3hv_stPad, 1) < 0)
        memset(&r3hv_stPad, 0, sizeof r3hv_stPad);
    b = r3hv_stPad.buttons;
    memset(r3hv_a256_ucKeys, 0, sizeof r3hv_a256_ucKeys);
    r3hv_a256_ucKeys[0xc8] = (b & SCE_CTRL_UP) ? 0x80 : 0;      /* DIK_UP */
    r3hv_a256_ucKeys[0xd0] = (b & SCE_CTRL_DOWN) ? 0x80 : 0;    /* DIK_DOWN */
    r3hv_a256_ucKeys[0xcb] = (b & SCE_CTRL_LEFT) ? 0x80 : 0;    /* DIK_LEFT */
    r3hv_a256_ucKeys[0xcd] = (b & SCE_CTRL_RIGHT) ? 0x80 : 0;   /* DIK_RIGHT */
    r3hv_a256_ucKeys[0x1c] = (b & SCE_CTRL_CROSS) ? 0x80 : 0;   /* DIK_RETURN */
}
int R3HOST_IsQuitRequested(void) { return 0; }   /* on quitte par le bouton PS de la console */
int R3HOST_HasFocus(void) { return 1; }

/* ---- Clavier ---- */
int R3HOST_KeyIsDown(uint8_t ucDik) { return r3hv_a256_ucKeys[ucDik] != 0; }
void R3HOST_KeyboardState(uint8_t a256_ucKeys[256]) { memcpy(a256_ucKeys, r3hv_a256_ucKeys, 256); }
int R3HOST_KeyToChar(uint8_t ucDik, int bShift, char *p_cChar)
{
    (void)ucDik;
    (void)bShift;
    (void)p_cChar;
    return 0;
}
void R3HOST_LockState(int *p_bCapsLock, int *p_bNumLock) { *p_bCapsLock = *p_bNumLock = 0; }

/* ---- Souris : aucune ---- */
void R3HOST_MouseRelative(int32_t *p_lDx, int32_t *p_lDy, int32_t *p_lWheel) { *p_lDx = *p_lDy = *p_lWheel = 0; }
uint32_t R3HOST_MouseButtons(void) { return 0; }
void R3HOST_MousePosition(int32_t *p_lX, int32_t *p_lY) { *p_lX = *p_lY = 0; }
void R3HOST_MouseWarp(int32_t lX, int32_t lY)
{
    (void)lX;
    (void)lY;
}
void R3HOST_MouseSetCaptured(int bCaptured) { (void)bCaptured; }

/* ---- Manette : les commandes de la console ---- */
int R3HOST_PadCount(void) { return 1; }
const char *R3HOST_PadName(int iPad) { return iPad == 0 ? "PS Vita" : ""; }
void R3HOST_PadGuid(int iPad, uint8_t a16_ucGuid[16])
{
    memset(a16_ucGuid, 0, 16);
    memcpy(a16_ucGuid, "PSVITA-R3", 9);
    a16_ucGuid[15] = (uint8_t)iPad;
}
int R3HOST_PadNbButtons(int iPad) { return iPad == 0 ? 12 : 0; }
int R3HOST_PadNbAxes(int iPad) { return iPad == 0 ? 6 : 0; }
int R3HOST_PadHasForceFeedback(int iPad)
{
    (void)iPad;
    return 0;
}

static int32_t r3hv_lAxis(unsigned char uc) { return ((int32_t)uc - 128) * 256 + (uc >= 128 ? (uc - 128) * 255 / 127 : 0); }

void R3HOST_PadGetState(int iPad, R3HOST_PadState *p_stState)
{
    unsigned b = r3hv_stPad.buttons;
    int bUp = (b & SCE_CTRL_UP) != 0, bDown = (b & SCE_CTRL_DOWN) != 0;
    int bLeft = (b & SCE_CTRL_LEFT) != 0, bRight = (b & SCE_CTRL_RIGHT) != 0;
    memset(p_stState, 0, sizeof *p_stState);
    p_stState->lPov = -1;
    if (iPad != 0)
        return;
    p_stState->a6_lAxes[0] = r3hv_lAxis(r3hv_stPad.lx);
    p_stState->a6_lAxes[1] = r3hv_lAxis(r3hv_stPad.ly);
    p_stState->a6_lAxes[2] = r3hv_lAxis(r3hv_stPad.rx);
    p_stState->a6_lAxes[5] = r3hv_lAxis(r3hv_stPad.ry);
    for (int i = 0; i < 12; i++)
        if (r3hv_a12_ulButton[i] && (b & r3hv_a12_ulButton[i]))
            p_stState->ulButtons |= 1u << i;
    /* croix : centièmes de degré, 0 en haut, sens horaire */
    if (bUp || bDown || bLeft || bRight) {
        int x = bRight - bLeft, y = bDown - bUp;
        static const int32_t a3_3_lPov[3][3] = {{31500, 27000, 22500}, {0, -1, 18000}, {4500, 9000, 13500}};
        p_stState->lPov = a3_3_lPov[x + 1][y + 1];
    }
}
void R3HOST_PadRumble(int iPad, int32_t lMagnitude, uint32_t ulDurationMs)
{
    (void)iPad;
    (void)lMagnitude;
    (void)ulDurationMs;
}
void R3HOST_PadRumbleStop(int iPad) { (void)iPad; }
