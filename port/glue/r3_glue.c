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
#include "../../src/gam/gam_engine_struct.h"
#include "../../src/vid/vid.h"
#include "../host/r3_host.h"
#include "../sys/r3_sys.h"

void *R3_hCreateSemaphore(ubiS32 lInitial, ubiS32 lMax);
int R3_bQuitPosted(void);
void fn_v_EngMain_GlobalInitBeforeCreateFrame(void);
ACP_tdxBool fn_b_WinMain_CreateEngineView(void);
void fn_v_EngMain_MainLoop(void);

#define R3GLUE_C_lDefaultWidth 1024
#define R3GLUE_C_lDefaultHeight 768

/* Mise au point (R3_LEVEL=<niveau>) : chargement direct d'un niveau. La ligne de commande « -level: » est sans effet
 * en natif (le portage Mac ne la remplit pas) ; ici, une fois le premier niveau (menumap) lancé depuis 200 trames,
 * le changement de niveau est demandé comme le ferait un script (GAM_fn_vAskToChangeLevel), une seule fois.
 * Appelé avant chaque trame (pompage des messages, fn_v_EngMain_MainLoop) : hors de la trame du moteur. */
#define R3GLUE_C_ucEngineModePlaying 9
#define R3GLUE_C_ulLevelTrame 200
char *getenv(const char *szName);
void GAM_fn_vAskToChangeLevel(char *szLevelName, ubiU8 bSaveGame);
static void r3glue_vDebugLevel(void)
{
    static ubiU8 bDone;
    static char szLevel[C_lLevelNameLength];
    const char *szEnv;

    if (bDone)
        return;
    szEnv = getenv("R3_LEVEL");
    if (szEnv == NULL || szEnv[0] == 0 || strlen(szEnv) >= sizeof szLevel) {
        bDone = 1;
        return;
    }
    if (GAM_g_stEngineStructure.eEngineMode != R3GLUE_C_ucEngineModePlaying ||
        GAM_g_stEngineStructure.ulTrameNumber < R3GLUE_C_ulLevelTrame)
        return;
    bDone = 1;
    if (stricmp(GAM_g_stEngineStructure.szLevelName, szEnv) == 0)
        return;
    strcpy(szLevel, szEnv);
    printf("[R3_LEVEL] %s -> %s (trame %u)\n", GAM_g_stEngineStructure.szLevelName, szLevel,
           (unsigned)GAM_g_stEngineStructure.ulTrameNumber);
    GAM_fn_vAskToChangeLevel(szLevel, 0);
}

/* Mise au point (R3_VIDEO_NOW=<film>, R3_VIDEO_NOW_TRAME=<n>, 600 par défaut) : en partie, à la trame n, fait ce
 * que fait la procédure d'IA « VideoNextAfterLevel » (ai_fn2/proc_divers2.c) puis demande de recharger le niveau en
 * cours : le film passe à la sortie du niveau (VID_fn_vPlayVideoIfAskedAfterLevel), seul chemin des films en jeu
 * (« VideoPlayNow » est vide dans cette version). Vérifie la lecture pendant que le son du jeu tourne. Une fois. */
extern VID_tdstVideoList VID_g_stVideoList;
int atoi(const char *sz);
static void r3glue_vDebugVideoNow(void)
{
    static ubiU8 bDone;
    static ubiU32 ulTrame;
    const char *szEnv;
    ubiU32 i;

    if (bDone)
        return;
    szEnv = getenv("R3_VIDEO_NOW");
    if (szEnv == NULL || szEnv[0] == 0) {
        bDone = 1;
        return;
    }
    if (ulTrame == 0) {
        const char *szTrame = getenv("R3_VIDEO_NOW_TRAME");
        ulTrame = szTrame ? (ubiU32)atoi(szTrame) : 600;
    }
    if (GAM_g_stEngineStructure.eEngineMode != R3GLUE_C_ucEngineModePlaying ||
        GAM_g_stEngineStructure.ulTrameNumber < ulTrame)
        return;
    bDone = 1;
    for (i = 0; i < VID_g_stVideoList.ulNbVideos && stricmp(VID_g_stVideoList.d_stVideos[i].szName, szEnv); i++)
        ;
    if (i == VID_g_stVideoList.ulNbVideos) {   /* nom inconnu : VID_fn_vNextVideoToPlay garderait l'ancien choix */
        printf("[R3_VIDEO_NOW] %s inconnu ; films de la liste :", szEnv);
        for (i = 0; i < VID_g_stVideoList.ulNbVideos; i++)
            printf(" %s", VID_g_stVideoList.d_stVideos[i].szName);
        printf("\n");
        return;
    }
    printf("[R3_VIDEO_NOW] %s dans %s (trame %u)\n", szEnv, GAM_g_stEngineStructure.szLevelName,
           (unsigned)GAM_g_stEngineStructure.ulTrameNumber);
    VID_fn_vNextVideoToPlay((char *)szEnv, 1, 0);
    VID_fn_vPlayVideoAfterLevel();
    GAM_fn_vAskToChangeLevel(GAM_g_stEngineStructure.szLevelName, 0);
}

/* Appelée par PeekMessageA après chaque pompage des événements de l'hôte */
void R3GLUE_vTraceCamera(void);
void R3GLUE_vTracePos(void);
void R3GLUE_vDebugHud(void);
void R3GLUE_vSyncHostState(void)
{
    EngMain_g_stMainInfo.bAppliActive = R3HOST_HasFocus() ? 1 : 0;
    r3glue_vDebugLevel();
    r3glue_vDebugVideoNow();
    R3GLUE_vTraceCamera();
    R3GLUE_vTracePos();
    R3GLUE_vDebugHud();
}

ubiS32 WinMain(void *hInstance, void *hPrevInstance, char *szCmdLine, ubiS32 lCmdShow);

/* Point d'entrée natif : ce que faisait CMacGame avant d'appeler WinMain (le vrai démarrage du jeu, src/main/
 * main_v16.c : fenêtre, sémaphore de dessin, initialisations, Direct3D, boucle principale, libérations). La ligne
 * de commande reprend les arguments (ex. « -level:<niveau> »). */
static ubiU8 r3glue_ucInstance;

int main(int argc, char **argv)
{
    static char szCmdLine[0x100];         /* EngMain_tdstMainInfo.szCommandLine */
    ubiS32 lResult;
    R3_size_t n = 0;
    int i;

    /* sortie par ligne : le journal reste lisible même si le processus est arrêté de force (tools/native/run.sh) */
    setvbuf(stdout, NULL, _IOLBF, 0);
    R3SYS_InstallExitTrace();
    for (i = 1; i < argc && n + 2 < sizeof szCmdLine; i++) {
        R3_size_t k = strlen(argv[i]);
        if (n + k + 2 >= sizeof szCmdLine)
            break;
        if (n)
            szCmdLine[n++] = ' ';
        strcpy(szCmdLine + n, argv[i]);
        n += k;
    }
    if (!R3HOST_Init())
        return 1;
    lResult = WinMain(&r3glue_ucInstance, NULL, szCmdLine, 1);   /* HINSTANCE : poignée quelconque non nulle */
    R3HOST_Quit();
    return (int)lResult;
}

/* 0x1997a0 — DEMO_fn_vReadAndTreatAllExtendedFlag : lecture des drapeaux étendus d'une démo enregistrée. Code mort
 * dans la version Mac (aucun dossier Demos, docs/couverture_captures.md) ; non décompilé (assembleur nettoyé :
 * bloc-notes de la vague 12). En natif, rien. */
void DEMO_fn_vReadAndTreatAllExtendedFlag(ubiU16 uwFlags)
{
    (void)uwFlags;
}
