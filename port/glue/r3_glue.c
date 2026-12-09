/*
 * port/glue/r3_glue.c — colle côté jeu : compilé avec les en-têtes du jeu (src/, R3_NATIVE), il fait ce que faisait
 * la couche C++ du portage Mac (CMacGame) autour du moteur : démarrage, fenêtre, structure EngMain_g_stMainInfo,
 * focus et fermeture. Il n'appelle l'hôte que par son interface (port/host/r3_host.h).
 *
 * Démarrage (ordre des points d'entrée du jeu, src/main/main.c) :
 *   1. fenêtre de l'hôte, sémaphore de dessin, champs de EngMain_g_stMainInfo ;
 *   2. fn_v_EngMain_GlobalInitBeforeCreateFrame : modules, dossier courant, moteur ;
 *   3. fn_b_WinMain_CreateEngineView : périphérique d'affichage et fenêtre de rendu ;
 *   4. fn_v_EngMain_MainLoop, jusqu'à la sortie.
 * À FAIRE : comparer cet ordre avec le code C++ du portage Mac (CMacGame::Run), non décompilé.
 */
#include "../../src/main/main.h"
#include "../host/r3_host.h"

void *R3_hCreateSemaphore(ubiS32 lInitial, ubiS32 lMax);
int R3_bQuitPosted(void);
void fn_v_EngMain_GlobalInitBeforeCreateFrame(void);
ACP_tdxBool fn_b_WinMain_CreateEngineView(void);
void fn_v_EngMain_MainLoop(void);

#define R3GLUE_C_lDefaultWidth 1024
#define R3GLUE_C_lDefaultHeight 768

/* Appelée par PeekMessageA après chaque pompage des événements de l'hôte */
void R3GLUE_vSyncHostState(void)
{
    EngMain_g_stMainInfo.bAppliActive = R3HOST_HasFocus() ? 1 : 0;
    if (R3_bQuitPosted())
        EngMain_g_stMainInfo.bExitRequested = 1;
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    if (!R3HOST_Init())
        return 1;
    if (!R3HOST_WindowCreate("Rayman 3", R3GLUE_C_lDefaultWidth, R3GLUE_C_lDefaultHeight, 0)) {
        R3HOST_Quit();
        return 1;
    }
    strcpy(EngMain_g_stMainInfo.szWindowTitle, "Rayman 3");
    strcpy(EngMain_g_stMainInfo.szWindowTitlePaused, "Rayman 3 (pause)");
    strcpy(EngMain_g_stMainInfo.szWindowTitleRestoring, "Rayman 3");
    EngMain_g_stMainInfo.hApplicationWindow = R3HOST_WindowNative();
    EngMain_g_stMainInfo.hApplicationInstance = R3HOST_WindowNative();
    EngMain_g_stMainInfo.hDrawSemaphore = R3_hCreateSemaphore(1, 1);
    EngMain_g_stMainInfo.ulDeviceWidth = R3GLUE_C_lDefaultWidth;
    EngMain_g_stMainInfo.ulDeviceHeight = R3GLUE_C_lDefaultHeight;
    EngMain_g_stMainInfo.bAppliActive = 1;
    EngMain_g_stMainInfo.szCommandLine[0] = 0;

    fn_v_EngMain_GlobalInitBeforeCreateFrame();
    if (fn_b_WinMain_CreateEngineView())
        fn_v_EngMain_MainLoop();
    R3HOST_Quit();
    return 0;
}

/* 0x1997a0 — DEMO_fn_vReadAndTreatAllExtendedFlag : lecture des drapeaux étendus d'une démo enregistrée. Code mort
 * dans la version Mac (aucun dossier Demos, docs/couverture_captures.md) ; non décompilé (assembleur nettoyé :
 * bloc-notes de la vague 12). En natif, rien. */
void DEMO_fn_vReadAndTreatAllExtendedFlag(ubiU16 uwFlags)
{
    (void)uwFlags;
}
