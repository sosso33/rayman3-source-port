/*
 * port/host/r3_host.h — fenêtre et entrées de l'hôte : interface du portage, un dorsal par plate-forme.
 *
 * Dorsal actuel : SDL3 (port/host/sdl3/, décision du 2026-12-09). Ni l'émulation Win32 (port/win32_window.c), ni
 * DirectInput (port/dinput8.c), ni le reste du portage n'appellent SDL : seulement cette interface. Choix à la
 * construction : variable R3_HOST de tools/native/build.sh.
 *
 * Conventions :
 *   - touches : codes de balayage de DirectInput (DIK_…, 0 à 255), ceux que le jeu attend de son clavier ; le dorsal
 *     traduit les siens ;
 *   - souris : déplacement relatif cumulé depuis la dernière lecture, boutons 0 (gauche), 1 (droit), 2 (milieu) ;
 *   - manettes : axes de -32768 à 32767 (X, Y, Z, Rx, Ry, Rz), boutons 0 à 31, croix en centièmes de degré (-1 au
 *     repos), comme DIJOYSTATE ;
 *   - R3HOST_PumpEvents met à jour l'état ; le portage le lit ensuite (pas de rappels).
 *
 * EN: port/host/r3_host.h — host window and inputs: port interface, one backend per platform.
 *
 * Current backend: SDL3 (port/host/sdl3/, decision of 2026-12-09). Neither the Win32 emulation
 * (port/win32_window.c), nor DirectInput (port/dinput8.c), nor the rest of the port call SDL: only this
 * interface. Build-time choice: variable R3_HOST of tools/native/build.sh.
 *
 * Conventions:
 *   - keys: DirectInput scan codes (DIK_…, 0 to 255), those the game expects from its keyboard; the backend
 *     translates its own;
 *   - mouse: relative movement accumulated since the last read, buttons 0 (left), 1 (right), 2 (middle);
 *   - gamepads: axes from -32768 to 32767 (X, Y, Z, Rx, Ry, Rz), buttons 0 to 31, hat in hundredths of a degree
 *     (-1 at rest), like DIJOYSTATE;
 *   - R3HOST_PumpEvents updates the state; the port then reads it (no callbacks).
 */
#ifndef R3_HOST_H
#define R3_HOST_H

#include <stdint.h>

int R3HOST_Init(void);                          /* 1 si réussi | EN: 1 on success */
void R3HOST_Quit(void);

/* ---- Fenêtre (une seule) ---- | EN: ---- Window (only one) ---- */
/* iWidth × iHeight : taille logique, celle que voit le jeu (sa résolution) ; la fenêtre réelle peut différer (plein
 * écran du bureau, fenêtre réduite pour tenir dans l'écran) : l'image y est mise à l'échelle, proportions gardées,
 * et la souris rendue en coordonnées logiques. Plein écran : celui du bureau, sans changement de mode de l'écran.
 * EN: iWidth × iHeight: logical size, the one the game sees (its resolution); the actual window may differ (desktop
 * full screen, window shrunk to fit on the screen): the image is scaled to it, keeping proportions, and the
 * mouse returned in logical coordinates. Full screen: that of the desktop, without changing the screen mode. */
int R3HOST_WindowCreate(const char *szTitle, int iWidth, int iHeight, int bFullScreen);
void R3HOST_WindowSetTitle(const char *szTitle);
void R3HOST_WindowSetTitleSuffix(const char *szSuffix);   /* ajouté au titre (ex. compteur d'images) ; "" : aucun
                                                           * EN: appended to the title (e.g. frame counter); "": none */
void R3HOST_WindowGetSize(int *p_iWidth, int *p_iHeight);   /* taille logique | EN: logical size */
int R3HOST_WindowIsFullScreen(void);
void R3HOST_WindowSetFullScreen(int bFullScreen);
/* Bascule demandée par l'utilisateur (⌘⌃F, ⌥↩︎, appliquée par l'hôte) : 1 une fois après chaque bascule, pour
 * l'enregistrer
 * EN: Toggle requested by the user (⌘⌃F, ⌥↩︎, applied by the host): 1 once after each toggle, to record it */
int R3HOST_WindowTakeFullScreenToggle(void);
void *R3HOST_WindowNative(void);                /* objet de fenêtre du dorsal (pour le rendu)
                                                 * EN: window object of the backend (for rendering) */
void R3HOST_WindowRaise(void);
void R3HOST_WindowPixelSize(int *p_iWidth, int *p_iHeight);   /* taille en points de l'écran (haute densité)
                                                               * EN: size in screen points (high density) */
/* Langue du système, code à deux lettres (« fr », « en »…), vide si inconnue. Utilisable avant R3HOST_Init.
 * EN: System language, two-letter code ("fr", "en"…), empty if unknown. Usable before R3HOST_Init. */
void R3HOST_SystemLanguage(char *szOut, unsigned uSize);
/* Boîte d'erreur bloquante (bouton OK), au-dessus de la fenêtre s'il y en a une ; rien sans affichage (pilote vidéo
 * « dummy » des essais).
 * EN: Blocking error box (OK button), above the window if there is one; nothing without a display ("dummy" video
 * driver of the tests). */
void R3HOST_ShowError(const char *szTitle, const char *szText);

/* ---- Vulkan (pour un dorsal de rendu Vulkan ; types de Vulkan passés en void * et uint64_t pour ne pas imposer
 * <vulkan/vulkan.h> au reste du portage) ----
 * EN: ---- Vulkan (for a Vulkan render backend; Vulkan types passed as void * and uint64_t so as not to impose
 * <vulkan/vulkan.h> on the rest of the port) ---- */
/* Extensions d'instance nécessaires à une surface de fenêtre ; NULL (et 0) si l'hôte ne peut pas en fournir
 * (ex. sans affichage) : le rendu se fait alors hors écran.
 * EN: Instance extensions needed for a window surface; NULL (and 0) if the host cannot provide them (e.g. without a
 * display): rendering is then offscreen. */
const char *const *R3HOST_VulkanInstanceExtensions(uint32_t *p_ulCount);
/* Crée la surface de la fenêtre pour l'instance p_vInstance (VkInstance) : *p_ullSurface reçoit la VkSurfaceKHR.
 * Rend 1 si réussi.
 * EN: Creates the window surface for instance p_vInstance (VkInstance): *p_ullSurface receives the VkSurfaceKHR.
 * Returns 1 on success. */
int R3HOST_VulkanCreateSurface(void *p_vInstance, uint64_t *p_ullSurface);

/* ---- Écran principal : modes plein écran (largeur × hauteur distinctes, croissantes, au moins 640 × 480 ;
 * fréquence la plus haute de chaque taille) et mode du bureau. 0 mode si le dorsal n'a pas d'écran (ex. sans
 * affichage) : l'appelant garde alors sa liste par défaut.
 * EN: ---- Main screen: full-screen modes (distinct width × height, increasing, at least 640 × 480; highest refresh
 * rate of each size) and desktop mode. 0 modes if the backend has no screen (e.g. without a display): the caller
 * then keeps its default list. */
int R3HOST_DisplayModeCount(void);
int R3HOST_DisplayMode(int iIndex, int *p_iWidth, int *p_iHeight, int *p_iRefreshHz);   /* 1 si l'indice existe
                                                                                         * EN: 1 if the index exists */
int R3HOST_DesktopMode(int *p_iWidth, int *p_iHeight, int *p_iRefreshHz);               /* 1 si connu
                                                                                         * EN: 1 if known */

/* ---- Événements ---- | EN: ---- Events ---- */
void R3HOST_PumpEvents(void);
int R3HOST_IsQuitRequested(void);               /* fermeture de la fenêtre demandée | EN: window close requested */
int R3HOST_HasFocus(void);

/* ---- Clavier (codes DIK) ---- | EN: ---- Keyboard (DIK codes) ---- */
int R3HOST_KeyIsDown(uint8_t ucDik);
void R3HOST_KeyboardState(uint8_t a256_ucKeys[256]);   /* 0x80 si enfoncée, 0 sinon (comme DirectInput)
                                                        * EN: if pressed, 0 otherwise (like DirectInput) */
int R3HOST_KeyToChar(uint8_t ucDik, int bShift, char *p_cChar);   /* caractère produit (disposition de l'hôte)
                                                                   * EN: character produced (host layout) */
void R3HOST_LockState(int *p_bCapsLock, int *p_bNumLock);         /* verrouillages actifs | EN: active lock keys */

/* ---- Souris ---- | EN: ---- Mouse ---- */
void R3HOST_MouseRelative(int32_t *p_lDx, int32_t *p_lDy, int32_t *p_lWheel);   /* puis remis à zéro
                                                                                 * EN: then reset to zero */
uint32_t R3HOST_MouseButtons(void);             /* bit 0 gauche, 1 droit, 2 milieu
                                                 * EN: bit 0 left, 1 right, 2 middle */
void R3HOST_MousePosition(int32_t *p_lX, int32_t *p_lY);   /* dans la fenêtre | EN: in the window */
void R3HOST_MouseWarp(int32_t lX, int32_t lY);
void R3HOST_MouseSetCaptured(int bCaptured);    /* curseur retenu dans la fenêtre et masqué
                                                 * EN: cursor confined to the window and hidden */

/* ---- Manettes ---- | EN: ---- Gamepads ---- */
#define R3HOST_C_lMaxPads 4
typedef struct R3HOST_PadState {
    int32_t a6_lAxes[6];                        /* X, Y, Z, Rx, Ry, Rz */
    int32_t lPov;                               /* croix : centièmes de degré, -1 au repos
                                                 * EN: hat: hundredths of a degree, -1 at rest */
    uint32_t ulButtons;                         /* bit n : bouton n | EN: bit n: button n */
} R3HOST_PadState;
int R3HOST_PadCount(void);
const char *R3HOST_PadName(int iPad);
void R3HOST_PadGuid(int iPad, uint8_t a16_ucGuid[16]);  /* identifiant stable de l'appareil
                                                         * EN: stable device identifier */
int R3HOST_PadNbButtons(int iPad);
int R3HOST_PadNbAxes(int iPad);
int R3HOST_PadHasForceFeedback(int iPad);
void R3HOST_PadGetState(int iPad, R3HOST_PadState *p_stState);
/* Retour de force : force constante de -10000 à 10000 (DirectInput), durée en millisecondes (0 : jusqu'à l'arrêt)
 * EN: Force feedback: constant force from -10000 to 10000 (DirectInput), duration in milliseconds (0: until stopped) */
void R3HOST_PadRumble(int iPad, int32_t lMagnitude, uint32_t ulDurationMs);
void R3HOST_PadRumbleStop(int iPad);

#endif
