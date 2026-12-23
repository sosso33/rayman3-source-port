/*
 * port/video/common/r3_movie.c — lecteur de films du portage (R3MOV_Play, port/video/r3_video.h) : sert
 * CQuickTimeUtilities::PlayMovie (port/cpp_files.c). C standard ; parle seulement aux couches du portage :
 * décodage (r3_video.h), affichage (r3_render.h, par l'émulation de Direct3D pour la cible), son (r3_sound.h),
 * fenêtre et entrées (r3_host.h), temps et fichiers (r3_sys.h).
 *
 * Fichiers :
 *   - .smil des vidéos Mac (« <nom>_<langue + 1>.smil ») : petit document SMIL à deux éléments, <audio src> (mp3 de
 *     la langue) et <video src> (.mov sans son), chemins relatifs au .smil ;
 *   - .mov et .mp4 Mac (MPEG-4 ou Sorenson, 320×240, son AAC ou PCM) ;
 *   - .bik PC (Bink, 320×400 : image 4:3 de 320×300 au centre ; une piste de son par langue, dans l'ordre des
 *     .smil). Meilleure image que le Mac : jouée à la place du film Mac quand un .bik de même nom (casse ignorée)
 *     se trouve dans le dossier des vidéos PC (réglage PCVideosDir de Rayman3Port.ini, ou variable R3_VIDEO_PC_DIR)
 *     ou à côté du film demandé ; VideoSource=mac (ou R3_VIDEO_SOURCE=mac) garde les films Mac ;
 *   - films de la version HD ou convertis (prioritaires sur le PC) : dossier FilmsDir de Rayman3Port.ini, ou
 *     R3_VIDEO_FILMS_DIR, ou dossier « films » des données. Y sont cherchés « <nom>.mp4 » (image ; son à part :
 *     « <nom>_<langue + 1>.ogg », sinon « <nom>.ogg », sinon celui du .mp4), puis « <nom>.bik » (.bik HD 1280×720,
 *     une piste par langue, dans l'ordre du PC), puis « <nom>.xmv » (Xbox 2003, WMV2 640×480, son PCM, une piste
 *     par langue). tools/pack/r3pack.py remplit ce dossier. tools/video/convert_films.sh les produit pour la Vita (H.264 lu par
 *     le décodeur matériel, son en Ogg Vorbis).
 * L'image occupe au centre de la fenêtre un rectangle à la forme du film (bandes noires autour) : 4:3 pour les films
 * Mac 320×240 et PC 320×400 (eux-mêmes avec leurs bandes), 16:9 pour feral.mov (1024×576). L'horloge est celle du son joué (images en retard sautées) ; sans son, celle du système.
 *
 * EN: port/video/common/r3_movie.c — movie player of the port (R3MOV_Play, port/video/r3_video.h): serves
 * CQuickTimeUtilities::PlayMovie (port/cpp_files.c). Standard C; talks only to the port's layers:
 * decoding (r3_video.h), display (r3_render.h, through the Direct3D emulation for the target), sound (r3_sound.h),
 * window and input (r3_host.h), time and files (r3_sys.h).
 *
 * Files:
 *   - .smil of the Mac videos ("<name>_<language + 1>.smil"): small SMIL document with two elements, <audio src>
 *     (the language's mp3) and <video src> (.mov without sound), paths relative to the .smil;
 *   - Mac .mov and .mp4 (MPEG-4 or Sorenson, 320×240, AAC or PCM sound);
 *   - PC .bik (Bink, 320×400: 320×300 4:3 image in the center; one sound track per language, in the order of the
 *     .smil files). Better picture than the Mac: played instead of the Mac movie when a .bik of the same name
 *     (case ignored) is in the PC video folder (PCVideosDir setting of Rayman3Port.ini, or R3_VIDEO_PC_DIR
 *     variable) or next to the requested movie; VideoSource=mac (or R3_VIDEO_SOURCE=mac) keeps the Mac movies;
 *   - movies from the HD version or converted ones (priority over PC): FilmsDir folder of Rayman3Port.ini, or
 *     R3_VIDEO_FILMS_DIR, or "films" folder of the data. Looked for there: "<name>.mp4" (picture; separate sound:
 *     "<name>_<language + 1>.ogg", else "<name>.ogg", else that of the .mp4), then "<name>.bik" (HD .bik 1280×720,
 *     one track per language, in the PC order), then "<name>.xmv" (Xbox 2003, WMV2 640×480, PCM sound, one track
 *     per language). tools/pack/r3pack.py fills this folder. tools/video/convert_films.sh produces them for the
 *     Vita (H.264 read by the hardware decoder, Ogg Vorbis sound).
 * The picture occupies in the center of the window a rectangle with the movie's shape (black bars around): 4:3 for
 * the Mac 320×240 and PC 320×400 movies (themselves with their bars), 16:9 for feral.mov (1024×576). The clock is
 * that of the sound played (late frames skipped); without sound, the system's.
 */
#include "../r3_video.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../host/r3_host.h"
#include "../../render/r3_render.h"
#include "../../sound/r3_sound.h"
#include "../../sys/r3_sys.h"

uint32_t GetPrivateProfileStringA(const char *, const char *, const char *, char *, uint32_t, const char *);

#define R3MOV_C_lPath 1024
#define R3MOV_C_szPrefsFile "\\Preferences\\Rayman3Port.ini"
#define R3MOV_C_dAudioAhead 0.25        /* secondes de son poussées d'avance | EN: seconds of sound pushed ahead */
#define R3MOV_C_ulAudioChunk 2048       /* images de son lues à la fois | EN: sound frames read at once */

static int r3mov_bTrace(void) { return getenv("R3_TRACE_VIDEO") != NULL; }

/* Réglage : variable d'environnement, sinon clé de [Rayman3] dans Rayman3Port.ini
 * EN: Setting: environment variable, else key of [Rayman3] in Rayman3Port.ini */
static void r3mov_vSetting(const char *szEnv, const char *szKey, char *szOut, uint32_t ulSize)
{
    const char *s = getenv(szEnv);
    szOut[0] = '\0';
    if (s != NULL)
        snprintf(szOut, ulSize, "%s", s);
    else
        GetPrivateProfileStringA("Rayman3", szKey, "", szOut, ulSize, R3MOV_C_szPrefsFile);
}

/* Dossier (avec « / » final) et nom sans extension d'un chemin
 * EN: Folder (with trailing "/") and name without extension of a path */
static void r3mov_vSplit(const char *szPath, char *szDir, char *szBase)
{
    const char *p_cSlash = strrchr(szPath, '/'), *p_cName = p_cSlash ? p_cSlash + 1 : szPath, *p_cDot;
    size_t n = (size_t)(p_cName - szPath);
    memcpy(szDir, szPath, n);
    szDir[n] = '\0';
    snprintf(szBase, R3MOV_C_lPath, "%s", p_cName);
    p_cDot = strrchr(szBase, '.');
    if (p_cDot != NULL)
        szBase[p_cDot - szBase] = '\0';
}

static int r3mov_bEndsWithNoCase(const char *s, const char *szEnd)
{
    size_t n = strlen(s), k = strlen(szEnd);
    if (k > n)
        return 0;
    for (size_t i = 0; i < k; i++)
        if (tolower((unsigned char)s[n - k + i]) != tolower((unsigned char)szEnd[i]))
            return 0;
    return 1;
}

/* Cherche szName (casse ignorée) dans szDir ; 1 et le chemin dans szOut si trouvé
 * EN: Looks for szName (case ignored) in szDir; 1 and the path in szOut if found */
static int r3mov_bFindNoCase(const char *szDir, const char *szName, char *szOut)
{
    R3SYS_Dir *p_stDir;
    const char *szEntry;
    int bIsDir, bFound = 0;
    if (szDir[0] == '\0')
        return 0;
    p_stDir = R3SYS_DirOpen(szDir);
    if (p_stDir == NULL)
        return 0;
    while (!bFound && (szEntry = R3SYS_DirNext(p_stDir, &bIsDir)) != NULL)
        if (!bIsDir && strlen(szEntry) == strlen(szName) && r3mov_bEndsWithNoCase(szEntry, szName)) {
            size_t n = strlen(szDir);
            snprintf(szOut, R3MOV_C_lPath, "%s%s%s", szDir, n && szDir[n - 1] == '/' ? "" : "/", szEntry);
            bFound = 1;
        }
    R3SYS_DirClose(p_stDir);
    return bFound;
}

/* Sous-dossier szName de szDir (casse ignorée) ; 1 et le chemin dans szOut si trouvé
 * EN: Subfolder szName of szDir (case ignored); 1 and the path in szOut if found */
static int r3mov_bFindDirNoCase(const char *szDir, const char *szName, char *szOut)
{
    R3SYS_Dir *p_stDir = szDir[0] ? R3SYS_DirOpen(szDir) : NULL;
    const char *szEntry;
    int bIsDir, bFound = 0;
    if (p_stDir == NULL)
        return 0;
    while (!bFound && (szEntry = R3SYS_DirNext(p_stDir, &bIsDir)) != NULL)
        if (bIsDir && strlen(szEntry) == strlen(szName) && r3mov_bEndsWithNoCase(szEntry, szName)) {
            snprintf(szOut, R3MOV_C_lPath, "%s/%s", szDir, szEntry);
            bFound = 1;
        }
    R3SYS_DirClose(p_stDir);
    return bFound;
}

/* Film PC « szBase.bik » (casse ignorée) : dans le dossier des vidéos PC (PCVideosDir, R3_VIDEO_PC_DIR), à côté du
 * film demandé (szDir), ou dans le dossier « videos » d'une installation PC (à côté de Gamedatabin, dans le dossier
 * des données). Sans effet avec VideoSource=mac. 1 et le chemin dans szOut si trouvé.
 * EN: PC movie "szBase.bik" (case ignored): in the PC video folder (PCVideosDir, R3_VIDEO_PC_DIR), next to the
 * requested movie (szDir), or in the "videos" folder of a PC installation (next to Gamedatabin, in the data
 * folder). No effect with VideoSource=mac. 1 and the path in szOut if found. */
static int r3mov_bFindBik(const char *szDir, const char *szBase, char *szOut)
{
    char szSource[16], szPcDir[R3MOV_C_lPath], szBik[R3MOV_C_lPath + 8], szData[R3MOV_C_lPath];
    r3mov_vSetting("R3_VIDEO_SOURCE", "VideoSource", szSource, sizeof szSource);
    if (strcmp(szSource, "mac") == 0)
        return 0;
    snprintf(szBik, sizeof szBik, "%s.bik", szBase);
    r3mov_vSetting("R3_VIDEO_PC_DIR", "PCVideosDir", szPcDir, sizeof szPcDir);
    if (r3mov_bFindNoCase(szPcDir, szBik, szOut) || r3mov_bFindNoCase(szDir, szBik, szOut))
        return 1;
    return r3mov_bFindDirNoCase(R3SYS_DataDir(), "videos", szData) && r3mov_bFindNoCase(szData, szBik, szOut);
}

/* « menu10_3 » : langue 3 (piste 2 d'un .bik), film « menu10 » ; szBase raccourci, piste rendue (0 sinon)
 * EN: "menu10_3": language 3 (track 2 of a .bik), movie "menu10"; szBase shortened, track returned (0 otherwise) */
static int32_t r3mov_lLanguageTrack(char *szBase)
{
    size_t n = strlen(szBase);
    if (n > 2 && szBase[n - 2] == '_' && isdigit((unsigned char)szBase[n - 1])) {
        int32_t lTrack = szBase[n - 1] - '1';
        szBase[n - 2] = '\0';
        return lTrack;
    }
    return 0;
}

/* Film HD ou converti « szBase » de langue lTrack + 1 dans le dossier des films (FilmsDir, R3_VIDEO_FILMS_DIR, ou
 * « films » des données) : image dans szVideo, son à part dans szAudio (vide : celui de l'image) ; 1 si trouvé. Sans
 * effet avec VideoSource=mac.
 * EN: HD or converted movie "szBase" of language lTrack + 1 in the movies folder (FilmsDir, R3_VIDEO_FILMS_DIR, or
 * "films" of the data): picture in szVideo, separate sound in szAudio (empty: that of the picture); 1 if found.
 * No effect with VideoSource=mac. */
static int r3mov_bFindFilm(const char *szBase, int32_t lTrack, char *szVideo, char *szAudio)
{
    char szSource[16], szDir[R3MOV_C_lPath], szName[R3MOV_C_lPath + 16];
    r3mov_vSetting("R3_VIDEO_SOURCE", "VideoSource", szSource, sizeof szSource);
    if (strcmp(szSource, "mac") == 0)
        return 0;
    r3mov_vSetting("R3_VIDEO_FILMS_DIR", "FilmsDir", szDir, sizeof szDir);
    if (szDir[0] == '\0' && !r3mov_bFindDirNoCase(R3SYS_DataDir(), "films", szDir))
        return 0;
    szAudio[0] = '\0';
    snprintf(szName, sizeof szName, "%s.mp4", szBase);
    if (r3mov_bFindNoCase(szDir, szName, szVideo)) {
        snprintf(szName, sizeof szName, "%s_%d.ogg", szBase, (int)lTrack + 1);
        if (!r3mov_bFindNoCase(szDir, szName, szAudio)) {
            snprintf(szName, sizeof szName, "%s.ogg", szBase);
            if (!r3mov_bFindNoCase(szDir, szName, szAudio))
                szAudio[0] = '\0';
        }
        return 1;
    }
    snprintf(szName, sizeof szName, "%s.bik", szBase);
    if (r3mov_bFindNoCase(szDir, szName, szVideo))
        return 1;
    snprintf(szName, sizeof szName, "%s.xmv", szBase);     /* Xbox 2003 : WMV2 640×480, une piste par langue
                                                            * EN: Xbox 2003: WMV2 640×480, one track per language */
    return r3mov_bFindNoCase(szDir, szName, szVideo);
}

int R3MOV_bPcStandIn(const char *szHostPath)
{
    char szDir[R3MOV_C_lPath], szBase[R3MOV_C_lPath], szBik[R3MOV_C_lPath];
    if (!r3mov_bEndsWithNoCase(szHostPath, ".mov") && !r3mov_bEndsWithNoCase(szHostPath, ".mp4") &&
        !r3mov_bEndsWithNoCase(szHostPath, ".smil"))
        return 0;
    r3mov_vSplit(szHostPath, szDir, szBase);
    if (r3mov_bEndsWithNoCase(szHostPath, ".smil"))
        r3mov_lLanguageTrack(szBase);
    if (r3mov_bFindBik(szDir, szBase, szBik))
        return 1;
    {
        char szAudio[R3MOV_C_lPath];
        return r3mov_bFindFilm(szBase, 0, szBik, szAudio);
    }
}

/* Valeur de l'attribut src du premier élément <szTag …> du texte ; 1 si trouvé
 * EN: Value of the src attribute of the first <szTag …> element of the text; 1 if found */
static int r3mov_bSmilSource(const char *szText, const char *szTag, char *szOut)
{
    char szOpen[32];
    const char *p, *q;
    snprintf(szOpen, sizeof szOpen, "<%s", szTag);
    p = strstr(szText, szOpen);
    if (p == NULL || (p = strstr(p, "src")) == NULL || (p = strchr(p, '"')) == NULL || (q = strchr(p + 1, '"')) == NULL)
        return 0;
    snprintf(szOut, R3MOV_C_lPath, "%.*s", (int)(q - p - 1), p + 1);
    return 1;
}

/* Fichiers à jouer pour szHostPath : image, son séparé (ou vide), piste de son ; 1 si résolu
 * EN: Files to play for szHostPath: picture, separate sound (or empty), sound track; 1 if resolved */
static int r3mov_bResolve(const char *szHostPath, char *szVideo, char *szAudio, int32_t *p_lTrack)
{
    char szDir[R3MOV_C_lPath], szBase[R3MOV_C_lPath];
    szAudio[0] = '\0';
    *p_lTrack = 0;
    snprintf(szVideo, R3MOV_C_lPath, "%s", szHostPath);
    r3mov_vSplit(szHostPath, szDir, szBase);
    if (r3mov_bEndsWithNoCase(szHostPath, ".smil")) {
        char szText[4096], szSrc[R3MOV_C_lPath];
        R3SYS_File *p_stFile = R3SYS_FileOpen(szHostPath, "rb");
        size_t ulRead;
        if (p_stFile == NULL) {                /* données PC : pas de .smil, le film qui le remplace (R3MOV_bPcStandIn)
                                                * EN: PC data: no .smil, the movie that replaces it
                                                * (R3MOV_bPcStandIn) */
            *p_lTrack = r3mov_lLanguageTrack(szBase);
            return r3mov_bFindFilm(szBase, *p_lTrack, szVideo, szAudio) || r3mov_bFindBik(szDir, szBase, szVideo);
        }
        ulRead = R3SYS_FileRead(p_stFile, szText, sizeof szText - 1);
        R3SYS_FileClose(p_stFile);
        szText[ulRead] = '\0';
        if (!r3mov_bSmilSource(szText, "video", szSrc))
            return 0;
        snprintf(szVideo, R3MOV_C_lPath, "%s%s", szDir, szSrc);
        if (r3mov_bSmilSource(szText, "audio", szSrc))
            snprintf(szAudio, R3MOV_C_lPath, "%s%s", szDir, szSrc);
        *p_lTrack = r3mov_lLanguageTrack(szBase);
    }
    /* film HD ou converti, puis film PC de même nom | EN: HD or converted movie, then PC movie of the same name */
    {
        char szFilmVideo[R3MOV_C_lPath], szFilmAudio[R3MOV_C_lPath];
        if (r3mov_bFindFilm(szBase, *p_lTrack, szFilmVideo, szFilmAudio)) {
            snprintf(szVideo, R3MOV_C_lPath, "%s", szFilmVideo);
            snprintf(szAudio, R3MOV_C_lPath, "%s", szFilmAudio);
            if (szAudio[0] != '\0')
                *p_lTrack = 0;
            return 1;
        }
    }
    if (r3mov_bFindBik(szDir, szBase, szVideo))
        szAudio[0] = '\0';
    return 1;
}

/* Sommet déjà transformé (XYZRHW) avec une coordonnée de texture
 * EN: Already transformed vertex (XYZRHW) with a texture coordinate */
typedef struct r3mov_tdstVertex {
    float x, y, z, rhw, u, v;
} r3mov_tdstVertex;

static void r3mov_vDraw(R3REN_Texture hTex, uint32_t ulW, uint32_t ulH, double dAspect)
{
    R3REN_State st;
    R3REN_VertexLayout stLayout;
    R3REN_Draw stDraw;
    r3mov_tdstVertex a4_stQuad[4];
    float x0, y0, x1, y1;
    uint32_t ulDw = ulW, ulDh = ulH;
    if (dAspect < 1.0)                    /* Bink PC 320×400 : 4:3 | EN: PC Bink 320×400: 4:3 */
        dAspect = 4.0 / 3.0;
    if ((double)ulW > (double)ulH * dAspect)   /* à sa forme, au centre | EN: in its own shape, centered */
        ulDw = (uint32_t)((double)ulH * dAspect + 0.5);
    else
        ulDh = (uint32_t)((double)ulW / dAspect + 0.5);
    x0 = (float)((ulW - ulDw) / 2) - 0.5f;
    y0 = (float)((ulH - ulDh) / 2) - 0.5f;
    x1 = x0 + (float)ulDw;
    y1 = y0 + (float)ulDh;
    a4_stQuad[0] = (r3mov_tdstVertex){x0, y0, 0.0f, 1.0f, 0.0f, 0.0f};
    a4_stQuad[1] = (r3mov_tdstVertex){x1, y0, 0.0f, 1.0f, 1.0f, 0.0f};
    a4_stQuad[2] = (r3mov_tdstVertex){x0, y1, 0.0f, 1.0f, 0.0f, 1.0f};
    a4_stQuad[3] = (r3mov_tdstVertex){x1, y1, 0.0f, 1.0f, 1.0f, 1.0f};

    memset(&st, 0, sizeof st);
    st.ucColorWriteMask = 0xF;
    st.eZFunc = 8;                       /* D3DCMP_ALWAYS */
    st.eCullMode = 1;                    /* D3DCULL_NONE */
    st.eFillMode = 3;                    /* D3DFILL_SOLID */
    st.eSrcBlend = 2;                    /* D3DBLEND_ONE */
    st.eDestBlend = 1;                   /* D3DBLEND_ZERO */
    st.eBlendOp = 1;                     /* D3DBLENDOP_ADD */
    st.eAlphaFunc = 8;
    st.ulStencilMask = st.ulStencilWriteMask = 0xFFFFFFFFu;
    st.eStencilFunc = 8;
    st.eStencilFail = st.eStencilZFail = st.eStencilPass = 1;   /* D3DSTENCILOP_KEEP */
    st.eDiffuseSource = 1;               /* D3DMCS_COLOR1 */
    st.eSpecularSource = 2;
    st.a_stStage[0].eColorOp = st.a_stStage[0].eAlphaOp = 2;    /* D3DTOP_SELECTARG1 */
    st.a_stStage[0].eColorArg1 = st.a_stStage[0].eAlphaArg1 = 2;   /* D3DTA_TEXTURE */
    st.a_stStage[0].eColorArg2 = st.a_stStage[0].eAlphaArg2 = 0;   /* D3DTA_DIFFUSE */
    st.a_stStage[0].eAddressU = st.a_stStage[0].eAddressV = 3;     /* D3DTADDRESS_CLAMP */
    st.a_stStage[0].eMagFilter = st.a_stStage[0].eMinFilter = 2;   /* D3DTEXF_LINEAR */
    st.a_stStage[0].hTexture = hTex;
    for (int i = 1; i < R3REN_C_lMaxStages; i++) {
        st.a_stStage[i].eColorOp = st.a_stStage[i].eAlphaOp = 1;   /* D3DTOP_DISABLE */
        st.a_stStage[i].ucTexCoordIndex = (uint8_t)i;
    }
    R3REN_SetState(&st);

    memset(&stLayout, 0, sizeof stLayout);
    stLayout.a_stAttrib[R3REN_ATTR_POSITION].eType = R3REN_TYPE_FLOAT4;
    stLayout.a_stAttrib[R3REN_ATTR_TEXCOORD0].eType = R3REN_TYPE_FLOAT2;
    stLayout.a_stAttrib[R3REN_ATTR_TEXCOORD0].uwOffset = 16;
    stLayout.bPreTransformed = 1;
    stLayout.ucNbStreams = 1;
    stLayout.a2_uwStride[0] = sizeof(r3mov_tdstVertex);
    memset(&stDraw, 0, sizeof stDraw);
    stDraw.ePrimitive = 5;               /* D3DPT_TRIANGLESTRIP */
    stDraw.ulPrimitiveCount = 2;
    stDraw.p_stLayout = &stLayout;
    stDraw.a2_pvStream[0] = a4_stQuad;
    stDraw.ulVertexCount = 4;
    R3REN_Submit(&stDraw);
}

int R3MOV_Play(const char *szHostPath, int bSkippable, uint8_t (*p_fnStop)(void))
{
    char szVideo[R3MOV_C_lPath], szAudio[R3MOV_C_lPath];
    int32_t lTrack;
    R3VID_Movie *p_stMovie;
    R3VID_Info stInfo;
    R3REN_Texture hTex;
    R3SND_Stream hStream = 0;
    uint32_t ulW, ulH, ulCh;
    int16_t *a_wAudio = NULL;
    uint64_t ullPushed = 0, ullStartUs, ullAudioEndUs = 0;
    const uint8_t *p_ucPending = NULL;
    uint32_t ulPendingPitch = 0;
    double dPendingTime = 0.0, dAudioEndTime = 0.0;
    int bVideoEnd = 0, bAudioEnd = 0, bArmed = 0, bStopped = 0, bNative;
    uint64_t ullShown = 0, ullLastCapture = 0;

    if (!r3mov_bResolve(szHostPath, szVideo, szAudio, &lTrack))
        return 0;
    p_stMovie = R3VID_Open(szVideo, szAudio[0] ? szAudio : NULL, lTrack);
    if (p_stMovie == NULL) {
        if (r3mov_bTrace())
            fprintf(stderr, "[vidéo] %s : ouverture impossible\n", szVideo);
        return 0;
    }
    R3VID_GetInfo(p_stMovie, &stInfo);
    if (r3mov_bTrace())
        fprintf(stderr, "[vidéo] %s%s%s : %ux%u, %.2f i/s, %.1f s, son %u Hz × %u (piste %d sur %u)\n", szVideo,
                szAudio[0] ? " + " : "", szAudio, stInfo.ulWidth, stInfo.ulHeight, stInfo.dFrameRate, stInfo.dDuration,
                stInfo.ulSampleRate, stInfo.ulChannels, (int)lTrack + 1, stInfo.ulNbAudioTracks);
    ulCh = stInfo.ulChannels ? stInfo.ulChannels : 1;
    if (stInfo.ulSampleRate != 0) {
        hStream = R3SND_StreamOpen(stInfo.ulSampleRate, ulCh);
        a_wAudio = malloc((size_t)R3MOV_C_ulAudioChunk * ulCh * sizeof(int16_t));
    }
    if (hStream != 0) {
        uint32_t ulRaw;
        float xDb = R3GLUE_xVideoVolumeDb(&ulRaw);
        if (r3mov_bTrace())
            fprintf(stderr, "[vidéo] volume du jeu %u (%u/127) : %.1f dB\n", ulRaw, ulRaw / 206u, xDb);
        R3SND_StreamSetVolume(hStream, xDb);
    }
    if (stInfo.ulSampleRate != 0 && hStream == 0)
        fprintf(stderr, "[vidéo] %s : son non joué (aucune sortie de son)\n", szVideo);
    if (hStream == 0 || a_wAudio == NULL)
        bAudioEnd = 1;                   /* sans sortie de son : horloge du système, son non décodé
                                          * EN: without sound output: system clock, sound not decoded */
    R3D_vBeginExternalDisplay(&ulW, &ulH);
    /* images natives (NV12 lu par le GPU sur la mémoire du décodeur, Vita) si le décodeur et le rendu le permettent ;
     * sinon B8G8R8A8 recopiées
     * EN: native frames (NV12 read by the GPU from the decoder's memory, Vita) if the decoder and renderer allow it;
     * otherwise copied B8G8R8A8 */
    bNative = stInfo.bNativeNV12 && R3REN_TextureFormatSupported(R3REN_FMT_NV12);
    hTex = R3REN_TextureCreate(stInfo.ulWidth, stInfo.ulHeight, 1,
                               bNative ? (uint32_t)R3REN_FMT_NV12 << R3REN_TEX_FMT_SHIFT : 0u);
    if (r3mov_bTrace())
        fprintf(stderr, "[vidéo] images %s\n", bNative ? "NV12 lues par le GPU" : "converties en B8G8R8A8");
    ullStartUs = R3SYS_TimeMonotonicUs();

    for (;;) {
        double dClock;
        R3HOST_PumpEvents();
        if (R3HOST_IsQuitRequested())
            break;
        if (!R3HOST_HasFocus()) {               /* fenêtre en arrière-plan : film en pause, son compris
                                                 * EN: window in the background: movie paused, sound included */
            uint64_t ullPauseUs = R3SYS_TimeMonotonicUs(), ullPaused;
            R3SND_StreamPause(hStream, 1);
            while (!R3HOST_HasFocus() && !R3HOST_IsQuitRequested()) {
                R3SYS_SleepMs(10);
                R3HOST_PumpEvents();
            }
            R3SND_StreamPause(hStream, 0);
            ullPaused = R3SYS_TimeMonotonicUs() - ullPauseUs;
            ullStartUs += ullPaused;            /* horloges du système décalées d'autant
                                                 * EN: system clocks shifted by as much */
            if (ullAudioEndUs != 0)
                ullAudioEndUs += ullPaused;
            bArmed = 0;                         /* le clic qui rend le focus ne passe pas le film
                                                 * EN: the click that gives back focus does not skip the movie */
            continue;
        }
        if (bSkippable && p_fnStop != NULL) {   /* touches relâchées d'abord : l'appui qui a lancé le film ne compte pas
                                                 * EN: keys released first: the press that started the movie does not
                                                 * count */
            int bStop = p_fnStop() != 0;
            if (!bArmed)
                bArmed = !bStop;
            else if (bStop) {
                bStopped = 1;
                break;
            }
        }
        /* son poussé d'avance | EN: sound pushed ahead */
        while (!bAudioEnd && (double)R3SND_StreamQueued(hStream) < R3MOV_C_dAudioAhead * stInfo.ulSampleRate) {
            uint32_t n = R3VID_ReadAudio(p_stMovie, a_wAudio, R3MOV_C_ulAudioChunk);
            if (n == 0) {
                bAudioEnd = 1;
                break;
            }
            R3SND_StreamPush(hStream, a_wAudio, n);
            ullPushed += n;
        }
        /* horloge : son joué, puis le système après la fin du son
         * EN: clock: sound played, then the system after the sound ends */
        if (hStream != 0 && a_wAudio != NULL) {
            uint32_t ulQueued = R3SND_StreamQueued(hStream);
            dClock = (double)(ullPushed - ulQueued) / stInfo.ulSampleRate;
            if (bAudioEnd && ulQueued == 0) {
                if (ullAudioEndUs == 0) {
                    ullAudioEndUs = R3SYS_TimeMonotonicUs();
                    dAudioEndTime = dClock;
                }
                dClock = dAudioEndTime + (double)(R3SYS_TimeMonotonicUs() - ullAudioEndUs) / 1e6;
            }
        } else
            dClock = (double)(R3SYS_TimeMonotonicUs() - ullStartUs) / 1e6;
        /* image : la dernière qui est due (les autres sont sautées)
         * EN: picture: the last one that is due (the others are skipped) */
        for (;;) {
            if (p_ucPending == NULL && !bVideoEnd &&
                !(bNative ? R3VID_NextFrameNative(p_stMovie, (const void **)&p_ucPending, &dPendingTime)
                          : R3VID_NextFrame(p_stMovie, &p_ucPending, &ulPendingPitch, &dPendingTime))) {
                bVideoEnd = 1;
                p_ucPending = NULL;
            }
            if (p_ucPending == NULL || dPendingTime > dClock)
                break;
            ullShown++;
            if (bNative)
                R3REN_TextureSetExternal(hTex, p_ucPending);
            else
                R3REN_TextureUpdate(hTex, 0, 0, 0, stInfo.ulWidth, stInfo.ulHeight, p_ucPending, ulPendingPitch);
            p_ucPending = NULL;
        }
        if (bVideoEnd && (bAudioEnd && (hStream == 0 || R3SND_StreamQueued(hStream) == 0)))
            break;
        R3REN_BeginFrame();
        R3REN_Clear(1, 0xFF000000u, 1.0f, 0, 0, NULL);
        r3mov_vDraw(hTex, ulW, ulH, stInfo.dAspect);
        R3REN_Present();
        {   /* mise au point : R3_VIDEO_CAPTURE=<dossier>, une image du tampon arrière toutes les 5 s du film
             * EN: debugging: R3_VIDEO_CAPTURE=<folder>, a back buffer capture every 5 s of the movie */
            const char *szCap = getenv("R3_VIDEO_CAPTURE");
            if (szCap != NULL && ullShown > 0 && ullShown != ullLastCapture &&
                (ullShown == 1 || ullShown >= ullLastCapture + 125)) {
                uint8_t *p_ucShot = malloc((size_t)ulW * ulH * 4);
                char szShot[R3MOV_C_lPath];
                ullLastCapture = ullShown;
                if (p_ucShot != NULL && R3REN_ReadBackbuffer(p_ucShot, ulW * 4, ulW, ulH)) {
                    static unsigned ulMovie;
                    if (ullShown == 1)
                        ulMovie++;
                    snprintf(szShot, sizeof szShot, "%s/video%02u_%06llu.png", szCap, ulMovie, (unsigned long long)ullShown);
                    R3REN_WritePNG(szShot, p_ucShot, ulW, ulH, ulW * 4);
                }
                free(p_ucShot);
            }
        }
        R3SYS_SleepMs(1);
    }
    if (r3mov_bTrace())
        fprintf(stderr, "[vidéo] fin%s : %llu images montrées, %.1f s\n", bStopped ? " (interrompue)" : "",
                (unsigned long long)ullShown, (double)(R3SYS_TimeMonotonicUs() - ullStartUs) / 1e6);
    R3SND_StreamClose(hStream);
    free(a_wAudio);
    R3REN_TextureDestroy(hTex);
    R3D_vEndExternalDisplay();
    R3REN_Finish();                      /* fil de rendu : plus aucun dessin ne lit les images du décodeur
                                          * EN: render thread: no draw reads the decoder's frames anymore */
    R3VID_Close(p_stMovie);
    return 1;
}
