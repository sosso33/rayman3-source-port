/*
 * pld_fix.c — module PLD : chargement du fixe (tables générales, textures du fixe, entrées, langue, sons,
 * polices, vidéos, menu). Vague 11. Globales : src/pld/globals.tsv (et celles des autres modules, ci-dessous).
 * EN: pld_fix.c — PLD module: loading the fix (general tables, fix textures, inputs, language, sounds, fonts,
 * movies, menu). Wave 11. Globals: src/pld/globals.tsv (and those of the other modules, below).
 */
#include "pld.h"
#include "../ai_engine/ai_engine.h"
#include "../rnd/rnd.h"
#include "../txt/txt.h"
#include "../main/cstring_v11.h"
#include <stdint.h>
#ifdef R3_NATIVE /* tailles natives des structures copiées au curseur
                  * EN: native sizes of the structures copied at the cursor */
#include "../fon/fon.h"
#include "../ipt/ipt.h"
#include "../vid/vid.h"
#endif

struct GLI_tdstTexture_;
struct GLI_tdstMaterial_;
extern struct GLI_tdstTexture_ *GLI_g_a_p_stTextures[];
extern ubiU32 GLI_g_a_ulTextureChannel[];
extern void *PLD_g_p_vFixMemory;
extern PLD_tdstLevelObjectList PLD_g_stLevelObjectList;
extern ubiU32 PLD_g_ulEngineDataClass;
void *HMU_fn_p_vMalloc(ubiU32 ulSize, ubiU8 ucChannel);
ubiU8 SND_fn_bInitDataLoadSnd(const char *szName);
ubiU8 SND_fn_bLoadBank(const char *szBank);
void SND_fn_vFinishLoad(const char *szBank);
void *SND_fn_pstGetBlockEventFromId(ubiU32 ulId);

/* ===================================================================================================== *
 * Chargement du fixe
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Loading the fix
 * ===================================================================================================== */

extern struct FON_tdstGeneral FON_g_stGeneral;
extern struct IPT_tdstInput IPT_g_stInput;
extern struct IPT_tdstKeyName *IPT_g_d_stKeyNames;
extern struct IPT_tdstEntryElement *GAM_g_a_hDebugInputEntries[];
extern RND_tdstRandomStructure RND_g_stRandomStructure;
extern TXT_tdstFont TXT_g_a_stFonts[];
extern ubiU8 TXT_g_ucFontState;
extern ubiU8 TXT_g_ucFontLoaded;
extern struct GLI_tdstTexture_ *TXT_g_a_p_stFontTextures[];
extern struct VID_tdstVideoList VID_g_stVideoList;
extern ubiS32 M2D_g_a_lTextHandles[];
extern struct GLI_tdstMaterial_ *M2D_g_p_stBackgroundMaterial;
extern struct GLI_tdstMaterial_ *M2D_g_p_stSelectionMaterial;
extern struct GLI_tdstMaterial_ *M2D_g_p_stCineThumbsMaterial;
extern struct GLI_tdstMaterial_ *M2D_g_p_stLockedThumbMaterial;
extern tdstMenuPage M2D_g_a_stPages[];
extern ubiU32 *PLD_g_d_ulFixSoundEventOffsets;
extern ubiU32 PLD_g_ulNbFixSoundEvents;
extern char *PLD_g_p_cFixDate;
extern ubiU32 PLD_g_ulFixUnknown44;
extern PLD_tdstFixReload PLD_g_stFixReload;

void HMU_fn_vSetMemoriesInFixMode(void);
void fnv_GetFirstLevelIniFile(void);
ubiS32 SND_fn_iSetNbMusicMarkerSlots(ubiS32 iNb);
void *SND_fn_p_stSetMusicMarkerSlots(void *p_stSlots);
void SHW_fn_vInitShadow(ubiS16 swDisplayDevice, ubiS32 lUnknown);

#define PLD_C_lDemoNameLength 12              /* GAM_C_lDemoNameLength */
#define PLD_C_lLevelNameLength 30             /* C_lLevelNameLength */
#define PLD_C_lNbMenuTextHandles 131
#define PLD_C_lNbMenuPages 35                 /* pages du menu dont l'icône du titre est lue
                                               * EN: menu pages whose title icon is read */
#define PLD_C_lMusicMarkerSlotSize 40
#define PLD_C_lLanguageNameLength 64
#define PLD_C_ucHMUFixChannel 1               /* canal de HMU_fn_p_vMalloc pour PLD_g_p_vFixMemory
                                               * EN: HMU_fn_p_vMalloc channel for PLD_g_p_vFixMemory */

/* Langue du jeu d'après le code de langue du portage Mac (« 00 » et « 99 » : anglais ; code inconnu : anglais)
 * EN: Game language from the Mac port's language code ("00" and "99": English; unknown code: English) */
static const char *const PLD_a2_szLanguageCodes[][2] = {
    { "00", "English" }, { "99", "English" }, { "02", "German" },
    { "01", "French" },  { "03", "Italian" }, { "06", "Spanish" },
};

/* Le code de langue p_stCode vaut-il szCode ? (comparaison de std::wstring en ligne dans l'original : tailles,
 * puis CFUlUlPCwUl(this, 0, n1, s, n2) du fragment)
 * EN: Is the language code p_stCode equal to szCode? (inline std::wstring comparison in the original: sizes,
 * then the fragment's CFUlUlPCwUl(this, 0, n1, s, n2)) */
static ubiU8 PLD_fn_bIsLanguageCode(R3_CString *p_stCode, const char *szCode)
{
    R3_CString stLiteral;
    ubiU8 bEqual = 0;
    ubiU32 ulSize;

    MAIN_fn_vConstructCString(&stLiteral, szCode);
    ulSize = p_stCode->p_stRep->ulSize;
    if (ulSize == stLiteral.p_stRep->ulSize &&
        R3_WString_Compare(p_stCode, 0, ulSize, stLiteral.p_stRep->p_wData, stLiteral.p_stRep->ulSize) == 0)
        bEqual = 1;
    MAIN_fn_vDestroyCString(&stLiteral);
    return bEqual;
}

/* Langue courante : celle du portage Mac, cherchée par son nom anglais parmi les langues du jeu (0 si absente)
 * EN: Current language: that of the Mac port, looked up by its English name among the game's languages (0 if
 * absent) */
static void PLD_fn_vSelectLanguage(void)
{
    char szLanguage[PLD_C_lLanguageNameLength];
    R3_CString stCode;
    ubiU32 i;
    ubiS32 l;

    szLanguage[0] = 0;
    R3_GetLanguageCode(&stCode, R3_GetMacGame());
    for (i = 0; i < sizeof(PLD_a2_szLanguageCodes) / sizeof(PLD_a2_szLanguageCodes[0]); i++) {
        if (PLD_fn_bIsLanguageCode(&stCode, PLD_a2_szLanguageCodes[i][0]))
            break;
    }
    strcpy(szLanguage, i < sizeof(PLD_a2_szLanguageCodes) / sizeof(PLD_a2_szLanguageCodes[0])
                           ? PLD_a2_szLanguageCodes[i][1] : "English");
    GAM_g_stEngineStructure.ucCurrentLanguage = 0;
    for (l = 0; l < (ubiS32)GAM_g_stEngineStructure.ucNbLanguages; l++) {
        if (stricmp(szLanguage, GAM_g_stEngineStructure.d_stLanguages[l].szLanguage) == 0) {
            GAM_g_stEngineStructure.ucCurrentLanguage = (ubiU8)l;
            break;
        }
    }
    MAIN_fn_vDestroyCString(&stCode);
}

/* 0x1629a0 — charge le fixe (zone « fixe ») : en-tête, tables générales (textes, démos, noms de niveaux,
 * langues), textures du fixe, entrées, liens de hiérarchie des objets du niveau mis de côté, table aléatoire,
 * langue, sons, polices, vidéos, menu, banque d'animations 0 et ombres
 * EN: loads the fix ("fix" area): header, general tables (texts, demos, level names, languages), fix textures,
 * inputs, hierarchy links of level objects set aside, random table, language, sounds, fonts, movies, menu,
 * animation bank 0 and shadows */
void PLD_fn_vLoadFix(void)
{
    char szMessage[256];
    char a_cUnusedName[32];                   /* nom lu puis ignoré (30 caractères)
                                               * EN: name read then ignored (30 characters) */
    char *p_cFix;
    char *p_cCursor;
    char *p_cAnimBanks;
    PLD_tdstFixHeader *p_stHeader;
    tdstStandardGame *p_stStdGame;
    HIE_tdstSuperObject *hSO;
    PLD_tduSoundEventSlot *p_uSlot;
    ubiU32 ulSavedIndex0;
    ubiU32 ulNb;
    ubiS32 lCharSize;
    ubiS32 lNbMarkers;
    ubiU8 ucNbFonts;
    ubiU32 i;

    p_cFix = PLD_fn_pcLoadAreaOf(PLD_C_ulFixArea, NULL);
    HMU_fn_vSetMemoriesInFixMode();
    p_stHeader = (PLD_tdstFixHeader *)p_cFix;
    if (p_stHeader->ulDataClass != PLD_g_ulEngineDataClass) {
        sprintf(szMessage, "fix data class (%08x) does not match engine class (%08x)", p_stHeader->ulDataClass,
                PLD_g_ulEngineDataClass);
        MessageBoxA(NULL, szMessage, "error", 0);
    }
    PLD_g_p_cFixDate = p_stHeader->a_cDate;
    p_cCursor = p_cFix + sizeof(PLD_tdstFixHeader);
    PLD_g_ulFixUnknown44 = p_stHeader->ulUnknown44;

    /* textes, démos, niveaux | EN: texts, demos, levels */
    PLD_M_vReadStruct(p_cCursor, &FON_g_stGeneral, uwFonGeneralSize);
    GAM_g_stEngineStructure.ucNbLevelNames = (ubiU8)PLD_fn_ulReadLong(&p_cCursor);
    GAM_g_stEngineStructure.ucNumberOfDemos = (ubiU8)PLD_fn_ulReadLong(&p_cCursor);
    for (i = 0; i < GAM_g_stEngineStructure.ucNumberOfDemos; i++) {
        lCharSize = (ubiS32)PLD_g_stBinaryInfo.uwCharSize * PLD_C_lDemoNameLength;
        PLD_fn_vCopyBlock(GAM_g_stEngineStructure.a_szDemoName[i], p_cCursor, lCharSize);
        p_cCursor += (ubiS32)PLD_g_stBinaryInfo.uwCharSize * PLD_C_lDemoNameLength;
    }
    for (i = 0; i < GAM_g_stEngineStructure.ucNumberOfDemos; i++) {
        lCharSize = (ubiS32)PLD_g_stBinaryInfo.uwCharSize * PLD_C_lDemoNameLength;
        PLD_fn_vCopyBlock(GAM_g_stEngineStructure.a_szDemoLevelName[i], p_cCursor, lCharSize);
        p_cCursor += (ubiS32)PLD_g_stBinaryInfo.uwCharSize * PLD_C_lDemoNameLength;
    }
    for (i = 0; i < GAM_g_stEngineStructure.ucNbLevelNames; i++) {
        lCharSize = (ubiS32)PLD_g_stBinaryInfo.uwCharSize * PLD_C_lLevelNameLength;
        PLD_fn_vCopyBlock(GAM_g_stEngineStructure.a_szLevelName[i], p_cCursor, lCharSize);
        p_cCursor += (ubiS32)PLD_g_stBinaryInfo.uwCharSize * PLD_C_lLevelNameLength;
    }
    lCharSize = (ubiS32)PLD_g_stBinaryInfo.uwCharSize * PLD_C_lLevelNameLength;
    PLD_fn_vCopyBlock(a_cUnusedName, p_cCursor, lCharSize);
    lCharSize = (ubiS32)PLD_g_stBinaryInfo.uwCharSize * PLD_C_lLevelNameLength;
    p_cCursor += lCharSize;
    PLD_fn_vCopyBlock(GAM_g_stEngineStructure.szNextLevelName, p_cCursor, lCharSize);
    lCharSize = (ubiS32)PLD_g_stBinaryInfo.uwCharSize * PLD_C_lLevelNameLength;
    p_cCursor += lCharSize;
    PLD_fn_vCopyBlock(GAM_g_stEngineStructure.szFirstLevelName, p_cCursor, lCharSize);
    p_cCursor += (ubiS32)PLD_g_stBinaryInfo.uwCharSize * PLD_C_lLevelNameLength;
    fnv_GetFirstLevelIniFile();

    /* langues, textures du fixe (le curseur avance toujours jusqu'au mot suivant, même aligné)
     * EN: languages, fix textures (the cursor always advances to the next word, even if aligned) */
    p_cCursor += 4 - ((uintptr_t)p_cCursor & 3);
    GAM_g_stEngineStructure.ucNbLanguages = (ubiU8)PLD_fn_ulReadLong(&p_cCursor);
    GAM_g_stEngineStructure.d_stLanguages = PLD_fn_pvReadPointer(&p_cCursor);
    ulNb = PLD_fn_ulReadLong(&p_cCursor);
    for (i = 0; i < ulNb; i++)
        GLI_g_a_p_stTextures[i] = PLD_fn_pvReadPointer(&p_cCursor);
    for (i = 0; i < ulNb; i++)
        GLI_g_a_ulTextureChannel[i] = PLD_fn_ulReadLong(&p_cCursor);

    /* entrées | EN: inputs */
    PLD_M_vReadStruct(p_cCursor, &IPT_g_stInput, uwInputSize);
    IPT_g_d_stKeyNames = PLD_fn_pvReadPointer(&p_cCursor);
#ifndef R3_NATIVE
    PLD_M_vReadStruct(p_cCursor, GAM_g_a_hDebugInputEntries, uwDebugInputEntriesSize);
#else
    {   /* tableau de pointeurs : un mot du fichier par entrée | EN: array of pointers: one file word per entry */
        char *p_cEntries = p_cCursor;
        for (i = 0; i < (ubiU32)PLD_g_stBinaryInfo.uwDebugInputEntriesSize / 4; i++)
            GAM_g_a_hDebugInputEntries[i] = PLD_fn_pvReadPointer(&p_cEntries);
        p_cCursor += PLD_g_stBinaryInfo.uwDebugInputEntriesSize;
    }
#endif

    /* objets du niveau : leurs liens de hiérarchie sont mis de côté dans PLD_g_p_vFixMemory
     * EN: level objects: their hierarchy links are set aside in PLD_g_p_vFixMemory */
    PLD_g_stLevelObjectList.ulNumber = PLD_fn_ulReadLong(&p_cCursor);
    if (PLD_g_stLevelObjectList.ulNumber != 0) {
        PLD_g_p_vFixMemory = HMU_fn_p_vMalloc(PLD_g_stLevelObjectList.ulNumber * PLD_C_ulSavedLinksSize,
                                              PLD_C_ucHMUFixChannel);
        memset(PLD_g_p_vFixMemory, 0, PLD_g_stLevelObjectList.ulNumber * PLD_C_ulSavedLinksSize);
    } else {
        PLD_g_p_vFixMemory = NULL;
    }
    for (i = 0; i < PLD_g_stLevelObjectList.ulNumber; i++) {
        PLD_g_stLevelObjectList.a_hObject[i] = PLD_fn_pvReadPointer(&p_cCursor);
        p_stStdGame = PLD_g_stLevelObjectList.a_hObject[i]->h_StandardGame;
        hSO = p_stStdGame->h_SuperObject;
        if (hSO != NULL)
            R3_MemMove((char *)PLD_g_p_vFixMemory + i * PLD_C_ulSavedLinksSize, &hSO->hFirstElement,
                       PLD_C_ulSavedLinksSize);
    }

    /* table aléatoire (la position du canal 0 est gardée) | EN: random table (the position of channel 0 is kept) */
    ulSavedIndex0 = RND_g_stRandomStructure.a_ulIndex[0];
    PLD_M_vReadStruct(p_cCursor, &RND_g_stRandomStructure, uwRandomStructureSize);
    RND_g_stRandomStructure.a_ulIndex[0] = ulSavedIndex0;

    /* langue, sons du fixe | EN: language, fix sounds */
    PLD_fn_vSelectLanguage();
    SND_fn_bInitDataLoadSnd("Rayman3");
    SND_fn_bLoadBank("fixe");
    SND_fn_vFinishLoad("fixe");
    PLD_g_ulNbFixSoundEvents = PLD_fn_ulReadLong(&p_cCursor);
    PLD_g_d_ulFixSoundEventOffsets = PLD_fn_pvReadPointer(&p_cCursor);
#ifndef R3_NATIVE
    for (i = 0; i < PLD_g_ulNbFixSoundEvents; i++) {
        p_uSlot = (PLD_tduSoundEventSlot *)((uintptr_t)p_cFix + PLD_g_d_ulFixSoundEventOffsets[i]);
        p_uSlot->p_stBlockEvent = SND_fn_pstGetBlockEventFromId(p_uSlot->ulId);
    }
#else
    (void)p_uSlot;
    R3N_fn_vResolveSoundEvents(PLD_C_ulFixArea);   /* champs traduits par le chargeur (r3l_sound_events)
                                                    * EN: fields translated by the loader (r3l_sound_events) */
#endif

    /* polices (le curseur est ensuite réaligné sur un mot) | EN: fonts (the cursor is then realigned on a word) */
    TXT_g_ucFontState = (ubiU8)*p_cCursor++;
    ucNbFonts = (ubiU8)*p_cCursor++;
    TXT_g_ucFontLoaded = ucNbFonts;
#ifndef R3_NATIVE
    PLD_fn_vCopyBlock(TXT_g_a_stFonts, p_cCursor, (ubiS32)PLD_g_stBinaryInfo.uwFontSize * ucNbFonts);
#else
    for (i = 0; i < ucNbFonts; i++)
        R3_MemMove(&TXT_g_a_stFonts[i], R3N_fn_pvAddrAt(p_cCursor + (ubiS32)PLD_g_stBinaryInfo.uwFontSize * i),
                   sizeof(TXT_tdstFont));
#endif
    p_cCursor += (ubiS32)PLD_g_stBinaryInfo.uwFontSize * ucNbFonts;
    if (((uintptr_t)p_cCursor & 3) != 0)
        p_cCursor += 4 - ((uintptr_t)p_cCursor & 3);
    ulNb = TXT_g_ucFontState;
    for (i = 0; i < ulNb; i++)
        TXT_g_a_p_stFontTextures[i] = PLD_fn_pvReadPointer(&p_cCursor);

    /* vidéos, marqueurs de musique | EN: movies, music markers */
    PLD_M_vReadStruct(p_cCursor, &VID_g_stVideoList, uwVideoListSize);
    lNbMarkers = (ubiS32)PLD_fn_ulReadLong(&p_cCursor);
    SND_fn_iSetNbMusicMarkerSlots(lNbMarkers);
    if (lNbMarkers != 0) {
        SND_fn_p_stSetMusicMarkerSlots(PLD_M_pvAtCursor(p_cCursor));
        p_cCursor += lNbMarkers * PLD_C_lMusicMarkerSlotSize;
    }

    /* menu : textes, matériaux, icônes des titres des pages | EN: menu: texts, materials, page title icons */
    PLD_fn_vCopyBlock(M2D_g_a_lTextHandles, p_cCursor,
                      (ubiS32)PLD_g_stBinaryInfo.uwTextHandleSize * PLD_C_lNbMenuTextHandles);
    p_cCursor += (ubiS32)PLD_g_stBinaryInfo.uwTextHandleSize * PLD_C_lNbMenuTextHandles;
    M2D_g_p_stBackgroundMaterial = PLD_fn_pvReadPointer(&p_cCursor);
    M2D_g_p_stSelectionMaterial = PLD_fn_pvReadPointer(&p_cCursor);
    M2D_g_p_stCineThumbsMaterial = PLD_fn_pvReadPointer(&p_cCursor);
    M2D_g_p_stLockedThumbMaterial = PLD_fn_pvReadPointer(&p_cCursor);
    for (i = 0; i < PLD_C_lNbMenuPages; i++)
        M2D_g_a_stPages[i].p_stTitleIcon = PLD_fn_pvReadPointer(&p_cCursor);

    /* banque d'animations 0, ombres | EN: animation bank 0, shadows */
    p_cAnimBanks = PLD_fn_pvReadPointer(&p_cCursor);
    PLD_fn_vReadAnimationsBanks(&p_cAnimBanks, 0, 1);
    SHW_fn_vInitShadow(GAM_g_stEngineStructure.swDisplayDevice, 1);
    if (PLD_g_stFixReload.ulUnknown04 == 0)
        PLD_g_stFixReload.p_fnLoadFix();
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
extern char r3n_PLD_fn_vLoadFix[] __asm__(R3_ASM_NAME("PLD_fn_vLoadFix"));
struct IPT_tdstKeyName *IPT_g_d_stKeyNames;   /* données+0x278b8c */
tdstMenuPage M2D_g_a_stPages[35];   /* données+0x258c18 */
ubiU32 *PLD_g_d_ulFixSoundEventOffsets;   /* données+0x1f66b4 */
char *PLD_g_p_cFixDate;   /* données+0x1f66c8 */
PLD_tdstFixReload PLD_g_stFixReload = {0xd4f70933u, 0x4u, 0x84u, (void *)r3n_PLD_fn_vLoadFix};   /* données+0x1173c */
ubiU32 PLD_g_ulEngineDataClass = 0x2u;   /* données+0x11730 */
ubiU32 PLD_g_ulFixUnknown44;   /* données+0x1fd78 */
ubiU32 PLD_g_ulNbFixSoundEvents;   /* données+0x1f66b8 */
#endif /* R3_NATIVE */
