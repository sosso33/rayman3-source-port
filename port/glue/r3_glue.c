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
 *
 * EN: port/glue/r3_glue.c — game-side glue: compiled with the game headers (src/, R3_NATIVE), it does what the C++
 * layer of the Mac port (CMacGame) did around the engine: startup, window, EngMain_g_stMainInfo structure,
 * focus and closing. It only calls the host through its interface (port/host/r3_host.h).
 *
 * Startup (order of the game's entry points, src/main/main.c):
 *   1. host window, drawing semaphore, fields of EngMain_g_stMainInfo;
 *   2. fn_v_EngMain_GlobalInitBeforeCreateFrame: modules, current directory, engine;
 *   3. fn_b_WinMain_CreateEngineView: display device and render window;
 *   4. fn_v_EngMain_MainLoop, until exit.
 * TODO: compare this order with the C++ code of the Mac port (CMacGame::Run), not decompiled.
 */
#include "../../src/main/main.h"
#include "../../src/gam/gam_engine_struct.h"
#include "../../src/vid/vid.h"
#include "../../src/mmg/mmg.h"
#include "../host/r3_host.h"
#include "../r3_lang.h"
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
 * Appelé avant chaque trame (pompage des messages, fn_v_EngMain_MainLoop) : hors de la trame du moteur.
 * EN: Debugging (R3_LEVEL=<level>): direct loading of a level. The "-level:" command line has no effect in native
 * (the Mac port does not fill it in); here, once the first level (menumap) has been running for 200 frames, the
 * level change is requested as a script would (GAM_fn_vAskToChangeLevel), only once. Called before each frame
 * (message pumping, fn_v_EngMain_MainLoop): outside the engine frame. */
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
    printf("[R3_LEVEL] %s -> %s (frame %u)\n", GAM_g_stEngineStructure.szLevelName, szLevel,
           (unsigned)GAM_g_stEngineStructure.ulTrameNumber);
    GAM_fn_vAskToChangeLevel(szLevel, 0);
}

/* Mise au point (R3_VIDEO_NOW=<film>, R3_VIDEO_NOW_TRAME=<n>, 600 par défaut) : en partie, à la trame n, fait ce
 * que fait la procédure d'IA « VideoNextAfterLevel » (ai_fn2/proc_divers2.c) puis demande de recharger le niveau en
 * cours : le film passe à la sortie du niveau (VID_fn_vPlayVideoIfAskedAfterLevel), seul chemin des films en jeu
 * (« VideoPlayNow » est vide dans cette version). Vérifie la lecture pendant que le son du jeu tourne. Une fois.
 * EN: Debugging (R3_VIDEO_NOW=<movie>, R3_VIDEO_NOW_TRAME=<n>, 600 by default): in game, at frame n, does what the
 * AI procedure "VideoNextAfterLevel" (ai_fn2/proc_divers2.c) does, then asks to reload the current level: the
 * movie plays when leaving the level (VID_fn_vPlayVideoIfAskedAfterLevel), the only path of in-game movies
 * ("VideoPlayNow" is empty in this version). Checks playback while the game sound is running. Once. */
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
    if (i == VID_g_stVideoList.ulNbVideos) {   /* nom inconnu : VID_fn_vNextVideoToPlay garderait l'ancien choix
                                                * EN: unknown name: VID_fn_vNextVideoToPlay would keep the previous
                                                * choice */
        printf("[R3_VIDEO_NOW] unknown movie %s; movies in the list:", szEnv);
        for (i = 0; i < VID_g_stVideoList.ulNbVideos; i++)
            printf(" %s", VID_g_stVideoList.d_stVideos[i].szName);
        printf("\n");
        return;
    }
    printf("[R3_VIDEO_NOW] %s in %s (frame %u)\n", szEnv, GAM_g_stEngineStructure.szLevelName,
           (unsigned)GAM_g_stEngineStructure.ulTrameNumber);
    VID_fn_vNextVideoToPlay((char *)szEnv, 1, 0);
    VID_fn_vPlayVideoAfterLevel();
    GAM_fn_vAskToChangeLevel(GAM_g_stEngineStructure.szLevelName, 0);
}

/* Appelée par PeekMessageA après chaque pompage des événements de l'hôte
 * EN: Called by PeekMessageA after each pumping of the host events */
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
int R3_bIniOverride(const char *szSpec);      /* port/win32_config.c */
void R3_vIniCreateDefaults(void);

/* --help (ou -h) : aide du portage, écrite avant toute initialisation ; le jeu ne démarre pas
 * EN: --help (or -h): port help, written before any initialization; the game does not start */
static const char r3glue_c_szHelpFr[] =
    "Rayman 3 - source port (décompilation fonctionnelle de la version Mac 1.0.2)\n"
    "\n"
    "Usage : r3 [--help] [--set Clé=Valeur]...\n"
    "  --set Clé=Valeur      remplace un réglage de Rayman3Port.ini pour ce lancement seulement (le\n"
    "                        fichier n'est pas modifié), ex. r3 --set Width=1920 --set Height=1080\n"
    "                        --set FullScreen=1 ; répétable\n"
    "  Les autres arguments sont passés au jeu comme sa ligne de commande (sans effet connu : le\n"
    "  portage Mac ne la lisait pas ; « -level:NOM » ne fait rien, voir R3_LEVEL).\n"
    "\n"
    "Dossiers\n"
    "  R3_DATA_DIR=DIR       données du jeu : dossier « Data » d'une installation Mac, ou dossier d'une\n"
    "                        installation PC (celui qui contient Gamedatabin et videos) ;\n"
    "                        par défaut le dossier de l'exécutable\n"
    "  R3_USER_DIR=DIR       réglages et sauvegardes ; par défaut ~/Library/Application Support/Rayman3\n"
    "                        (Windows : %APPDATA%\\Rayman3)\n"
    "\n"
    "Réglages : <R3_USER_DIR>/Preferences/Rayman3Port.ini, section [Rayman3] ; créé avec les valeurs\n"
    "  par défaut au premier lancement, jamais modifié ensuite par le portage (le jeu y écrit ses options)\n"
    "  Width, Height, BitDepth   résolution (aussi réglable dans le menu du jeu)\n"
    "  FullScreen=0|1            plein écran (aussi Option+Entrée ou Cmd+Ctrl+F en jeu)\n"
    "  MaxFPS=N                  limite du portage, images par seconde (60 ; 0 : aucune ; le jeu garde\n"
    "                            la sienne, FrameRateLimit, et la synchronisation verticale reste active)\n"
    "  ShowFPS=0|1               compteur d'images par seconde dans le titre de la fenêtre\n"
    "  AdaptiveSync=0|1          synchronisation adaptative d'origine (1 : bride à 36 i/s après une image lente)\n"
    "  Stretch2D=0|1             2D étirée sur écran large comme à l'origine (1) ; 0 : en 4:3 au centre\n"
    "  FrameRateLimit=N          limiteur de cadence du jeu lui-même (60 ; 0 : aucun). Sans limite du tout :\n"
    "                            --set MaxFPS=0 --set FrameRateLimit=0 et R3_VK_NOVSYNC=1 (mesures seulement :\n"
    "                            la logique du jeu n'est pas faite pour ces cadences)\n"
    "  LanguageCode=NN           langue des textes (00 anglais, 01 français...)\n"
    "  PCVideosDir=DIR           films .bik de la version PC, préférés à ceux du Mac\n"
    "  FilmsDir=DIR              films HD ou convertis (.mp4, .bik, .xmv), préférés à ceux du PC et du Mac\n"
    "                            (vide : dossier films/ des données)\n"
    "  VideoSource=mac           garder les films du Mac même si les .bik sont là\n"
    "  XboxGrading=0|1           « restauré » : éclairage précalculé retouché comme sur Xbox (saturation,\n"
    "                            contraste) ; avec les .spc, teinte propre à chaque niveau en plus\n"
    "  XboxGlow=0|1              « restauré » : halo des objets lumineux de la Xbox (lums, flammes) ;\n"
    "                            demande les .spc (liste des textures) : sans eux, aucun effet\n"
    "  XboxScreenFx=0|1          « restauré » : effets d'écran lancés par les scripts de la Xbox (contours\n"
    "                            et désaturation à la libération des cages)\n"
    "  XboxLensDrops=0|1         « restauré » : gouttes sur l'objectif sous la pluie, coupées de la version Xbox\n"
    "  XboxMirrorBlur=0|1        « restauré » : reflets des miroirs et de l'eau légèrement flous, comme sur Xbox\n"
    "  XboxDataDir=DIR           extraction de la version Xbox (dossier qui contient gamedatabin), pour\n"
    "                            ses .spc ; vide : ceux rangés dans les données du jeu par un pack\n"
    "  TexturesAlpha32=0|1       en 16 bits, textures à dégradé de transparence lues en 32 bits (Vita : 1)\n"
    "  TexturePack=0|1           textures remplaçantes du pack (dossier remplacements/ des données ; 1)\n"
    "\n"
    "Variables d'environnement utiles\n"
    "  R3_LANG=fr|en           langue de cette aide et des messages pour le joueur (défaut : celle du système)\n"
    "  R3_LEVEL=NOM            charger ce niveau directement (ex. Wood_10), après le menu\n"
    "  R3_NO_VIDEO=1           sauter les films\n"
    "  R3_VIDEO_PC_DIR=DIR     comme PCVideosDir ; R3_VIDEO_SOURCE=mac comme VideoSource\n"
    "  R3_SOUND_LANG=xx        langue des voix (en, fr, de, es, it ; en par défaut)\n"
    "  R3_SOUND_3D=0           sons sans spatialisation\n"
    "  R3_MAX_FPS=N            comme MaxFPS\n"
    "  R3_VK_NOVSYNC=1         sans synchronisation verticale\n"
    "  R3_BUSY_WAIT=1          attente active entre les images (passive par défaut)\n"
    "  R3_NO_FRAME_PACING=1    sans réveil précis du fil du jeu (macOS : politique temps réel)\n"
    "\n"
    "Mise au point (liste complète et sorties : docs/portage_natif.md)\n"
    "  R3_RENDER_STATS=1       images/s, temps du processeur et du GPU, pipelines\n"
    "  R3_SOUND_STATS=1        thèmes musicaux et voix\n"
    "  R3_TRACE_VIDEO=1        films : fichiers, format, fin\n"
    "  R3_TRACE_EXIT=1         cause de la sortie du jeu\n"
    "  R3_PROF=FICHIER.csv     profileur : temps par zone et par image, mémoire ; bilan dans FICHIER.csv.txt\n"
    "  R3_FRAME_SPIKES=MS      images plus longues que MS millisecondes, avec leur répartition\n"
    "  R3_INPUT_SCRIPT=FICHIER entrées scriptées (« 3 press Space », « +1 press Escape »...)\n"
    "  R3_RENDER_CAPTURE=N,... et R3_RENDER_CAPTURE_DIR=DIR : images N en PNG\n"
    "  R3_VIDEO_NOW=VideoN     jouer un film à la sortie du niveau (R3_VIDEO_NOW_TRAME=N)\n"
    "  R3_VK_NOSPEC=1, R3_VK_NOLOADCLEAR=1 : rendu comme avant les optimisations (comparaison)\n"
    "  R3_VK_VALIDATION=1      couches de validation Vulkan\n"
    "\n"
    "Pilotes SDL : SDL_VIDEO_DRIVER=dummy (sans fenêtre), SDL_AUDIO_DRIVER=dummy (sans son).\n";
static const char r3glue_c_szHelpEn[] =
    "Rayman 3 - source port (functional decompilation of the Mac version 1.0.2)\n"
    "\n"
    "Usage: r3 [--help] [--set Key=Value]...\n"
    "  --set Key=Value       overrides a setting of Rayman3Port.ini for this launch only (the file is not\n"
    "                        changed), e.g. r3 --set Width=1920 --set Height=1080 --set FullScreen=1;\n"
    "                        can be repeated\n"
    "  Other arguments are passed to the game as its command line (no known effect: the Mac version did not\n"
    "  read it; \"-level:NAME\" does nothing, see R3_LEVEL).\n"
    "\n"
    "Folders\n"
    "  R3_DATA_DIR=DIR       game data: \"Data\" folder of a Mac installation, or folder of a PC installation\n"
    "                        (the one that contains Gamedatabin and videos); default: the folder of the\n"
    "                        executable\n"
    "  R3_USER_DIR=DIR       settings and saves; default ~/Library/Application Support/Rayman3\n"
    "                        (Windows: %APPDATA%\\Rayman3)\n"
    "\n"
    "Settings: <R3_USER_DIR>/Preferences/Rayman3Port.ini, section [Rayman3]; created with the default values on\n"
    "  first launch, never changed afterwards by the port (the game writes its options there)\n"
    "  Width, Height, BitDepth   resolution (also set in the game menu)\n"
    "  FullScreen=0|1            full screen (also Option+Enter or Cmd+Ctrl+F in game)\n"
    "  MaxFPS=N                  limit of the port, frames per second (60; 0: none; the game keeps its own,\n"
    "                            FrameRateLimit, and vertical sync stays on)\n"
    "  ShowFPS=0|1               frame rate counter in the window title\n"
    "  AdaptiveSync=0|1          original adaptive sync (1: holds 36 fps after a slow frame)\n"
    "  Stretch2D=0|1             2D stretched on wide screens as in the original (1); 0: centered in 4:3\n"
    "  FrameRateLimit=N          frame limiter of the game itself (60; 0: none). With no limit at all:\n"
    "                            --set MaxFPS=0 --set FrameRateLimit=0 and R3_VK_NOVSYNC=1 (for measurements\n"
    "                            only: the game logic is not made for such rates)\n"
    "  LanguageCode=NN           language of the game texts (00 English, 01 French...)\n"
    "  PCVideosDir=DIR           .bik movies of the PC version, preferred to those of the Mac\n"
    "  FilmsDir=DIR              HD or converted movies (.mp4, .bik, .xmv), preferred to those of the PC and Mac\n"
    "                            (empty: films/ folder of the data)\n"
    "  VideoSource=mac           keep the Mac movies even if the .bik files are there\n"
    "  XboxGrading=0|1           \"restored\": precomputed lighting adjusted as on Xbox (saturation, contrast);\n"
    "                            with the .spc files, also a tint for each level\n"
    "  XboxGlow=0|1              \"restored\": Xbox halo of bright objects (lums, flames); needs the\n"
    "                            .spc files (list of the textures): no effect without them\n"
    "  XboxScreenFx=0|1          \"restored\": screen effects started by the Xbox scripts (outlines and\n"
    "                            desaturation when cages are freed)\n"
    "  XboxLensDrops=0|1         \"restored\": drops on the lens in the rain, cut from the Xbox version\n"
    "  XboxMirrorBlur=0|1        \"restored\": slightly blurred reflections in mirrors and water, as on Xbox\n"
    "  XboxDataDir=DIR           extracted Xbox version (folder that contains gamedatabin), for\n"
    "                            its .spc files; empty: those placed in the game data by a pack\n"
    "  TexturesAlpha32=0|1       in 16-bit color, textures with a transparency gradient read in 32 bits (Vita: 1)\n"
    "  TexturePack=0|1           replacement textures of the pack (remplacements/ folder of the data; 1)\n"
    "\n"
    "Useful environment variables\n"
    "  R3_LANG=fr|en           language of this help and of the messages for the player (default: the system's)\n"
    "  R3_LEVEL=NAME           load this level directly (e.g. Wood_10), after the menu\n"
    "  R3_NO_VIDEO=1           skip the movies\n"
    "  R3_VIDEO_PC_DIR=DIR     same as PCVideosDir; R3_VIDEO_SOURCE=mac same as VideoSource\n"
    "  R3_SOUND_LANG=xx        language of the voices (en, fr, de, es, it; default en)\n"
    "  R3_SOUND_3D=0           sounds without spatialization\n"
    "  R3_MAX_FPS=N            same as MaxFPS\n"
    "  R3_VK_NOVSYNC=1         no vertical sync\n"
    "  R3_BUSY_WAIT=1          active wait between frames (passive by default)\n"
    "  R3_NO_FRAME_PACING=1    no precise wake-up of the game thread (macOS: real-time policy)\n"
    "\n"
    "Debugging (full list and outputs: docs/portage_natif.md, in French)\n"
    "  R3_RENDER_STATS=1       frames/s, CPU and GPU time, pipelines\n"
    "  R3_SOUND_STATS=1        music themes and voices\n"
    "  R3_TRACE_VIDEO=1        movies: files, format, end\n"
    "  R3_TRACE_EXIT=1         why the game exits\n"
    "  R3_PROF=FILE.csv        profiler: time per zone and per frame, memory; summary in FILE.csv.txt\n"
    "  R3_FRAME_SPIKES=MS      frames longer than MS milliseconds, with their breakdown\n"
    "  R3_INPUT_SCRIPT=FILE    scripted inputs (\"3 press Space\", \"+1 press Escape\"...)\n"
    "  R3_RENDER_CAPTURE=N,... and R3_RENDER_CAPTURE_DIR=DIR: frames N as PNG\n"
    "  R3_VIDEO_NOW=VideoN     play a movie when leaving the level (R3_VIDEO_NOW_TRAME=N)\n"
    "  R3_VK_NOSPEC=1, R3_VK_NOLOADCLEAR=1: rendering as before the optimizations (comparison)\n"
    "  R3_VK_VALIDATION=1      Vulkan validation layers\n"
    "\n"
    "SDL drivers: SDL_VIDEO_DRIVER=dummy (no window), SDL_AUDIO_DRIVER=dummy (no sound).\n";

/* Point d'entrée natif : ce que faisait CMacGame avant d'appeler WinMain (le vrai démarrage du jeu, src/main/
 * main_v16.c : fenêtre, sémaphore de dessin, initialisations, Direct3D, boucle principale, libérations). La ligne
 * de commande reprend les arguments (ex. « -level:<niveau> »).
 * EN: Native entry point: what CMacGame did before calling WinMain (the game's real startup, src/main/
 * main_v16.c: window, drawing semaphore, initializations, Direct3D, main loop, releases). The command line
 * carries over the arguments (e.g. "-level:<level>"). */
static ubiU8 r3glue_ucInstance;

int main(int argc, char **argv)
{
    static char szCmdLine[0x100];         /* EngMain_tdstMainInfo.szCommandLine */
    ubiS32 lResult;
    R3_size_t n = 0;
    int i;

    /* sortie par ligne : le journal reste lisible même si le processus est arrêté de force (tools/native/run.sh)
     * EN: line-buffered output: the log stays readable even if the process is killed (tools/native/run.sh) */
    for (i = 1; i < argc; i++)
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("%s", R3_TR(r3glue_c_szHelpFr, r3glue_c_szHelpEn));
            return 0;
        }
    setvbuf(stdout, NULL, _IOLBF, 0);
    R3SYS_InstallExitTrace();
    for (i = 1; i < argc && n + 2 < sizeof szCmdLine; i++) {
        R3_size_t k;
        /* --set Clé=Valeur ou --set=Clé=Valeur : réglage du portage remplacé pour ce lancement
         * EN: --set Key=Value or --set=Key=Value: port setting overridden for this launch */
        if (strcmp(argv[i], "--set") == 0 || strncmp(argv[i], "--set=", 6) == 0) {
            const char *szSpec = argv[i][5] == '=' ? argv[i] + 6 : (i + 1 < argc ? argv[++i] : "");
            if (!R3_bIniOverride(szSpec)) {
                printf(R3_TR("r3 : « --set %s » attend Clé=Valeur (r3 --help)\n",
                             "r3: \"--set %s\" expects Key=Value (r3 --help)\n"), szSpec);
                return 2;
            }
            continue;
        }
        k = strlen(argv[i]);
        if (n + k + 2 >= sizeof szCmdLine)
            break;
        if (n)
            szCmdLine[n++] = ' ';
        strcpy(szCmdLine + n, argv[i]);
        n += k;
    }
    R3_vIniCreateDefaults();                   /* après la ligne de commande : une erreur ne crée rien
                                                * EN: after the command line: an error creates nothing */
    /* réveils à l'heure pour le fil du jeu (limiteurs FrameRateLimit et MaxFPS) ; R3_NO_FRAME_PACING=1 : sans
     * EN: on-time wakeups for the game thread (FrameRateLimit and MaxFPS limiters); R3_NO_FRAME_PACING=1: without */
    if (getenv("R3_NO_FRAME_PACING") == NULL && !R3SYS_ThreadSetFramePacing(1000000u / 60u))
        printf("[pacing] precise wake-up policy not applied\n");
    if (!R3HOST_Init())
        return 1;
    lResult = WinMain(&r3glue_ucInstance, NULL, szCmdLine, 1);   /* HINSTANCE : poignée quelconque non nulle
                                                                  * EN: HINSTANCE: any non-null handle */
    R3HOST_Quit();
    return (int)lResult;
}

/* 0x1997a0 — DEMO_fn_vReadAndTreatAllExtendedFlag : lecture des drapeaux étendus d'une démo enregistrée. Code mort
 * dans la version Mac (aucun dossier Demos, docs/couverture_captures.md) ; non décompilé (assembleur nettoyé :
 * bloc-notes de la vague 12). En natif, rien.
 * EN: DEMO_fn_vReadAndTreatAllExtendedFlag: reading the extended flags of a recorded demo. Dead code in the Mac
 * version (no Demos directory, docs/couverture_captures.md); not decompiled (cleaned assembly: scratchpad of
 * wave 12). In native, nothing. */
void DEMO_fn_vReadAndTreatAllExtendedFlag(ubiU16 uwFlags)
{
    (void)uwFlags;
}

/* Profileur (port/r3_prof.c) : blocs du gestionnaire de mémoire du jeu (Mmg), taille réservée et plus haut utilisé
 * (p_cMaxMem, tenu par l'allocateur du jeu) ; module HMU : fixe, niveau, transitions, binaire
 * EN: Profiler (port/r3_prof.c): blocks of the game's memory manager (Mmg), reserved size and high-water mark
 * (p_cMaxMem, kept by the game's allocator); HMU module: fix, level, transitions, binary */
extern tdstBlockInfoPriv *MMG_g_a_p_stBlockInfoPriv[];
extern ubiU8 Mmg_g_a_ucNbBlocksOfModule[];
extern ubiU8 HMU_g_ucModuleId;
void R3GLUE_vMmgReport(FILE *f)
{
    static const char *const a_szHmu[9] = {"fix", "fix temporary", "level", "level temporary", "transition 1",
                                           "transition 1 temp.", "transition 2", "transition 2 temp.", "binary"};
    double dMo = 1.0 / (1024.0 * 1024.0), dTotal = 0.0, dUsed = 0.0;
    fprintf(f, "\nBlocks of the game's memory manager (MB: reserved, highest used)\n");
    for (int m = 0; m < 255; m++) {
        tdstBlockInfoPriv *a_stBlocks = MMG_g_a_p_stBlockInfoPriv[m];
        if (a_stBlocks == NULL)
            continue;
        for (int b = 0; b < Mmg_g_a_ucNbBlocksOfModule[m]; b++) {
            tdstBlockInfoPriv *p = &a_stBlocks[b];
            double dSize, dMax;
            if (p->p_cBeginBlock == Mmg_C_p_cNoBlock || p->p_cBeginBlock == NULL)
                continue;
            dSize = (double)(p->p_cEndBlock - p->p_cBeginBlock + 1) * dMo;
            dMax = (double)(p->p_cMaxMem - p->p_cBeginBlock + 1) * dMo;
            dTotal += dSize;
            dUsed += dMax;
            fprintf(f, "  module %3d block %d %-20s %8.2f %8.2f  (%3.0f %%)\n", m, b,
                    m == HMU_g_ucModuleId && b < 9 ? a_szHmu[b] : "", dSize, dMax, 100.0 * dMax / dSize);
        }
    }
    fprintf(f, "  %-36s %8.2f %8.2f\n", "total", dTotal, dUsed);
}

/* Mise au point (R3_DUMP_CONTROLS=1) : commandes redéfinissables du jeu (nom, action du clavier et de la manette,
 * valeurs courantes : codes DIK et numéros de bouton), écrites une fois à l'image 200, menu chargé. Sert à choisir
 * les touches et boutons que donne un hôte sans clavier (PS Vita).
 * EN: Debugging (R3_DUMP_CONTROLS=1): the game's remappable controls (name, keyboard and gamepad action, current
 * values: DIK codes and button numbers), written once at frame 200, menu loaded. Used to choose the keys and
 * buttons given by a host without a keyboard (PS Vita). */
#include "../../src/m2d/m2d_pages.h"
#include "../../src/ipt/ipt.h"

/* Mise au point (R3_DUMP_IPT=1, image 200) : actions d'entrée du jeu et suite brute de leurs mots-clés (code, puis
 * paramètres). Codes de IPT_g_a_fnKeyWordValid : 16 JoystickAxeValue, 17 JoystickAngularValue, 18 TrueNorm,
 * 19 CorrectedNorm, 28 MouseAxeValue, 29 MouseAxePosition ; axes de manette : 4 + numéro d'axe.
 * EN: Debugging (R3_DUMP_IPT=1, frame 200): the game's input actions and the raw sequence of their keywords (code,
 * then parameters). Codes of IPT_g_a_fnKeyWordValid: 16 JoystickAxeValue, 17 JoystickAngularValue, 18 TrueNorm,
 * 19 CorrectedNorm, 28 MouseAxeValue, 29 MouseAxePosition; gamepad axes: 4 + axis number. */
static void r3g_vDumpIpt(void)
{
    for (ubiU32 i = 0; i < IPT_g_stInput.ulNumberOfEntryElement; i++) {
        IPT_tdstEntryElement *e = &IPT_g_stInput.d_stEntryElementArray[i];
        printf("[ipt] %3u %-28s %-28s :", (unsigned)i, e->p_szActionName ? e->p_szActionName : "-",
               e->p_szEntryName ? e->p_szEntryName : "-");
        for (ubiU32 k = 0; k < e->ulNumberOfKeyWordElement && k < 40; k++)
            printf(" %d", (int)e->d_stKeyWordElementArray[k].uParam.swValue);
        printf("\n");
    }
    fflush(stdout);
}
ubiS16 fn_swGetRedefKeyValue(int iRedef);
ubiS16 fn_swGetRedefPadValue(int iRedef);
void R3GLUE_vDumpControls(ubiU32 ulFrame)
{
    static int iOn = -1;
    void R3N_fn_vDumpTables(ubiU32 ulArea);   /* port/glue/r3_zones.c */
    {
        void R3PROF_vBenchFrame(unsigned long ulFrame);   /* port/r3_prof.c : banc d'essai (R3_BENCH)
                                                           * EN: port/r3_prof.c: benchmark (R3_BENCH) */
        R3PROF_vBenchFrame(ulFrame);
    }
    if (ulFrame == 200 && getenv("R3_DUMP_TABLES") != NULL)
        R3N_fn_vDumpTables(0), R3N_fn_vDumpTables(1);
    if (ulFrame == 200 && getenv("R3_DUMP_IPT") != NULL)
        r3g_vDumpIpt();
    if (iOn < 0)
        iOn = getenv("R3_DUMP_CONTROLS") != NULL;
    if (!iOn || ulFrame != 200)
        return;
    printf("[controls] name | keyboard action = code | gamepad action = code | type\n");
    for (int i = 0; i < M2D_C_lNbKeyRedef; i++) {
        const M2D_tdstKeyRedef *p = &M2D_g_a_stKeyRedef[i];
        printf("[controls] %2d %-24s | %-24s = 0x%02x | %-40s = %d | %d\n", i, p->szName, p->szKeyAction,
               (unsigned)(ubiU16)fn_swGetRedefKeyValue(i), p->szPadAction, (int)fn_swGetRedefPadValue(i), (int)p->eType);
    }
}
