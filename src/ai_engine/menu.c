/*
 * menu.c — menu du jeu (Menu 2D de Rayman 3) : sons, réglages des volumes, redéfinition des touches, album,
 * confirmation ; et quelques accesseurs d'effets (herbe, matériaux, formats de texture).
 * EN: menu.c — game menu (Rayman 3 2D menu): sounds, volume settings, key redefinition, album,
 * confirmation; and a few accessors of effects (grass, materials, texture formats).
 */
#include "ai_engine.h"

#define C_ulNbMenuSounds 11
#define C_lNbKeyRedef 13
#define C_ucMaxGrad 10                        /* graduations d'un réglage de volume
                                               * EN: graduations of a volume setting */
#define C_lMenuPageAudio 8                    /* page des options audio (supposé) | EN: audio options page (assumed) */

/* Événements sonores du menu (indices de M2D_g_a_hMenuSoundEvents)
 * EN: Menu sound events (indices of M2D_g_a_hMenuSoundEvents) */
#define C_ulMenuSoundAmbiance 6
#define C_ulMenuSoundVoice 7
#define C_ulMenuSoundEffect 5

/* Redéfinition d'une commande (204 octets) | EN: Redefinition of a command (204 bytes) */
typedef struct tdstKeyRedef {
    ubiU8 aUnknown00[50];
    char szKeyAction[50];                     /* +0x32 action du clavier | EN: +0x32 keyboard action */
    char szPadAction[100];                    /* +0x64 action de la manette | EN: +0x64 gamepad action */
    ubiS32 eType;                             /* +0xc8 1 : clavier seul, 2 : manette seule (supposé)
                                               * EN: +0xc8 1: keyboard only, 2: gamepad only (assumed) */
} tdstKeyRedef;
R3_CHECK_OFFSET(tdstKeyRedef, szPadAction, 0x64);
_Static_assert(sizeof(tdstKeyRedef) == 204, "tdstKeyRedef");

#define C_eKeyRedefKeyOnly 1
#define C_eKeyRedefPadOnly 2

/* Page du menu (tdstMenuPage) : ai_engine.h | EN: Menu page (tdstMenuPage): ai_engine.h */

typedef struct IPT_tdstEntryElement IPT_tdstEntryElement;
typedef struct GLI_tdstMaterial GLI_tdstMaterial;

extern void *M2D_g_a_hMenuSoundEvents[C_ulNbMenuSounds];
extern ubiS32 SND_g_lObjectTypeSound;
extern ubiS32 SND_g_lObjectTypeAmbiance;
extern ubiS32 SND_g_lObjectTypeVoice;
extern ubiS32 SND_g_lObjectTypeMenu;
extern ubiU32 M2D_g_ulCurrentGrad;
extern ubiU8 M2D_g_a_ucGrads[];
extern ubiS32 M2D_g_lCurrentPage;
extern tdstKeyRedef M2D_g_a_stKeyRedef[C_lNbKeyRedef];
extern GLI_tdstMaterial *M2D_g_a_hAlbumSnapShots[2];
extern ubiS32 M2D_g_iAreYouSure;
extern MTH_tdxReal M2D_g_xSpriteScale;

/* Herbe (GrassFX) | EN: Grass (GrassFX) */
typedef struct tdstGrassFx {
    void *hElement;                           /* +0x00 GEO_tdstElementIndexedTriangles* */
} tdstGrassFx;

typedef struct tdstGrassFxNode {
    tdstGrassFx *hGrass;                      /* +0x00 */
    struct tdstGrassFxNode *hNext;            /* +0x04 */
} tdstGrassFxNode;

extern ubiS32 GrassFx_g_bEnabled;
extern tdstGrassFxNode *GrassFx_g_hList;
extern tdstGrassFx *GrassFx_g_hCurrentGrass;
extern ubiU32 GrassFx_g_bInProgress;
extern void **GLI_g_d_hVisualMaterials;

ubiS32 SND_fn_s32SendRequestSound(R3_intptr_t lObject, R3_intptr_t lVoice, ubiS32 lType, void *hEvent, ubiS32 lPriority,
                                  void (*p_fnCallback)(ubiS32));
void SND_fn_vResumeSound(void);
void fn_vUpdateVolumeLineGameMenu2D(ubiU32 ulLine, ubiU32 ulValue, ubiU32 ulMax);
IPT_tdstEntryElement *IPT_fn_hGetEntryActionHandleForOptions(char *p_szAction);
void IPT_fn_vResetIPTValueToDefault(IPT_tdstEntryElement *hEntry);
void IPT_fn_vSetRedefKeyValue(IPT_tdstEntryElement *hEntry, ubiS16 swKey);
ubiS16 IPT_fn_swGetRedefKeyValue(IPT_tdstEntryElement *hEntry);
void GLI_vDeleteSnapShotTexture(GLI_tdstMaterial *hMaterial);
void fn_vInitMenuPages(void);
void fn_vInitKeyRedef(void);

/* ---- Sons ---- | EN: ---- Sounds ---- */

/* 0x1cd950 — joue le son de menu numéro ulSound sur la ligne de volume correspondante
 * EN: plays menu sound number ulSound on the corresponding volume line */
void fn_vPlaySoundInGameMenu2D(ubiU32 ulSound)
{
    void *hEvent;
    ubiS32 lType;

    if (ulSound >= C_ulNbMenuSounds)
        return;
    hEvent = M2D_g_a_hMenuSoundEvents[ulSound];
    if (hEvent == NULL)
        return;
    switch (ulSound) {
    case C_ulMenuSoundEffect:
        lType = SND_g_lObjectTypeSound;
        break;
    case C_ulMenuSoundAmbiance:
        lType = SND_g_lObjectTypeAmbiance;
        break;
    case C_ulMenuSoundVoice:
        lType = SND_g_lObjectTypeVoice;
        break;
    default:
        lType = SND_g_lObjectTypeMenu;
        break;
    }
    SND_fn_s32SendRequestSound(-1, -1, lType, hEvent, 0, NULL);
}

/* 0x1cda30 — joue les sons de fermeture du menu (1 et 9) ; reprend les sons du jeu si bResume vaut 1
 * EN: plays the menu closing sounds (1 and 9); resumes the game sounds if bResume is 1 */
void fn_vDeinitSoundInGameMenu2D(ubiU32 bResume)
{
    if (M2D_g_a_hMenuSoundEvents[1] != NULL)
        SND_fn_s32SendRequestSound(-1, -1, SND_g_lObjectTypeMenu, M2D_g_a_hMenuSoundEvents[1], 0, NULL);
    if (M2D_g_a_hMenuSoundEvents[9] != NULL)
        SND_fn_s32SendRequestSound(-1, -1, SND_g_lObjectTypeMenu, M2D_g_a_hMenuSoundEvents[9], 0, NULL);
    if (bResume == 1)
        SND_fn_vResumeSound();
}

/* 0x1c86a0 — baisse d'une graduation le réglage courant (mise à jour de la ligne de volume sur la page audio)
 * EN: lowers the current setting by one graduation (update of the volume line on the audio page) */
void fn_vDecreaseGrad(void)
{
    ubiU32 ulGrad = M2D_g_ulCurrentGrad;

    if (M2D_g_a_ucGrads[ulGrad] == 0)
        return;
    M2D_g_a_ucGrads[ulGrad]--;
    if (M2D_g_a_stPages[M2D_g_lCurrentPage].lPageType == C_lMenuPageAudio)
        fn_vUpdateVolumeLineGameMenu2D(ulGrad, M2D_g_a_ucGrads[ulGrad], C_ucMaxGrad);
}

/* 0x1c8730 — monte d'une graduation le réglage courant | EN: raises the current setting by one graduation */
void fn_vIncreaseGrad(void)
{
    ubiU32 ulGrad = M2D_g_ulCurrentGrad;

    if (M2D_g_a_ucGrads[ulGrad] < C_ucMaxGrad)
        M2D_g_a_ucGrads[ulGrad]++;
    if (M2D_g_a_stPages[M2D_g_lCurrentPage].lPageType == C_lMenuPageAudio)
        fn_vUpdateVolumeLineGameMenu2D(M2D_g_ulCurrentGrad, M2D_g_a_ucGrads[ulGrad], C_ucMaxGrad);
}

/* ---- Redéfinition des touches ---- | EN: ---- Key redefinition ---- */

/* 0x1c9590 — remet toutes les commandes à leurs valeurs par défaut | EN: resets all commands to their default values */
void fn_vResetAllKeyRedef(void)
{
    tdstKeyRedef *p_stRedef = M2D_g_a_stKeyRedef;
    ubiS32 lI;

    for (lI = 0; lI < C_lNbKeyRedef; lI++, p_stRedef++) {
        if (p_stRedef->eType != C_eKeyRedefPadOnly)
            IPT_fn_vResetIPTValueToDefault(IPT_fn_hGetEntryActionHandleForOptions(p_stRedef->szKeyAction));
        if (p_stRedef->eType != C_eKeyRedefKeyOnly)
            IPT_fn_vResetIPTValueToDefault(IPT_fn_hGetEntryActionHandleForOptions(p_stRedef->szPadAction));
    }
}

/* 0x1c9640 */
void fn_vSetRedefPadValue(int iRedef, ubiS16 swValue)
{
    tdstKeyRedef *p_stRedef = &M2D_g_a_stKeyRedef[iRedef];

    if (p_stRedef->eType == C_eKeyRedefKeyOnly)
        return;
    IPT_fn_vSetRedefKeyValue(IPT_fn_hGetEntryActionHandleForOptions(p_stRedef->szPadAction), swValue);
}

/* 0x1c96c0 */
ubiS16 fn_swGetRedefPadValue(int iRedef)
{
    tdstKeyRedef *p_stRedef = &M2D_g_a_stKeyRedef[iRedef];

    if (p_stRedef->eType == C_eKeyRedefKeyOnly)
        return 0;
    return IPT_fn_swGetRedefKeyValue(IPT_fn_hGetEntryActionHandleForOptions(p_stRedef->szPadAction));
}

/* 0x1c9740 */
void fn_vSetRedefKeyValue(int iRedef, ubiS16 swValue)
{
    tdstKeyRedef *p_stRedef = &M2D_g_a_stKeyRedef[iRedef];

    if (p_stRedef->eType == C_eKeyRedefPadOnly)
        return;
    IPT_fn_vSetRedefKeyValue(IPT_fn_hGetEntryActionHandleForOptions(p_stRedef->szKeyAction), swValue);
}

/* 0x1c97c0 */
ubiS16 fn_swGetRedefKeyValue(int iRedef)
{
    tdstKeyRedef *p_stRedef = &M2D_g_a_stKeyRedef[iRedef];

    if (p_stRedef->eType == C_eKeyRedefPadOnly)
        return 0;
    return IPT_fn_swGetRedefKeyValue(IPT_fn_hGetEntryActionHandleForOptions(p_stRedef->szKeyAction));
}

/* ---- Divers ---- | EN: ---- Miscellaneous ---- */

/* 0x1c14f0 */
void fn_vInitInGameMenu2D(void)
{
    fn_vInitMenuPages();
    fn_vInitKeyRedef();
}

/* 0x1c6270 — libère les deux textures de photo de l'album | EN: frees the two photo textures of the album */
void fn_vDesInitAlbumPage(void)
{
    if (M2D_g_a_hAlbumSnapShots[0] != NULL) {
        GLI_vDeleteSnapShotTexture(M2D_g_a_hAlbumSnapShots[0]);
        M2D_g_a_hAlbumSnapShots[0] = NULL;
    }
    if (M2D_g_a_hAlbumSnapShots[1] != NULL) {
        GLI_vDeleteSnapShotTexture(M2D_g_a_hAlbumSnapShots[1]);
        M2D_g_a_hAlbumSnapShots[1] = NULL;
    }
}

/* 0x1cb6e0 — bascule la réponse de la boîte « êtes-vous sûr ? » | EN: toggles the answer of the "are you sure?" box */
void fn_vChangeAreYouSureValue(void)
{
    M2D_g_iAreYouSure = 1 - M2D_g_iAreYouSure;
}

/* 0x1cb730 */
int fn_GetAreYouSureValue(void)
{
    return M2D_g_iAreYouSure;
}

/* 0x1cb770 */
void SetAreYouSureValue(int iValue)
{
    M2D_g_iAreYouSure = iValue;
}

/* 0x1cc3c0 */
void fn_vReinitSpriteScale(void)
{
    M2D_g_xSpriteScale = 1.0f;
}

/* 0x1cd1e0 — chiffre (ou déchiffre) le tampon en place par « ou exclusif » avec une clé évolutive ; parcours
 * vers l'avant (iStep positif) ou depuis la fin (iStep négatif)
 * EN: encrypts (or decrypts) the buffer in place by "exclusive or" with a rolling key; traversal
 * forward (iStep positive) or from the end (iStep negative) */
void fn_vXorEncrypt(ubiU8 *p_ucBuffer, int iLength, int iStep)
{
    ubiU8 *p_ucByte;
    int iIndex;
    int iEnd;
    ubiU32 ulKey = 0;
    ubiU32 ulPrevKey = 0;

    if (iStep < 0) {
        iIndex = iLength - 1;
        iEnd = -1;
        p_ucByte = p_ucBuffer + (iLength - 1);
    } else {
        p_ucByte = p_ucBuffer;
        iIndex = 0;
        iEnd = iLength;
    }
    while (iIndex != iEnd) {
        ubiU8 ucByte = *p_ucByte;
        ubiU32 ulMask = ulKey ^ ulPrevKey;

        ulPrevKey = ulKey;
        iIndex += iStep;
        *p_ucByte = (ubiU8)(ucByte ^ ulMask);
        p_ucByte += iStep;
        ulKey = (ucByte + ulKey + 2 - iStep) & 31;
    }
}

/* 0x1b7410 — l'objet figure-t-il parmi les iNb premiers du tableau ?
 * EN: is the object among the first iNb of the array? */
ubiS32 fn_b_ObjectAlreadyTreatedWithSPO(int iNb, void **a_pvObjects, void *p_vObject)
{
    ubiS32 bFound = 0;
    int iI;

    for (iI = 0; bFound == 0 && iI < iNb; iI++)
        if (p_vObject == a_pvObjects[iI])
            bFound = 1;
    return bFound;
}

/* 0xeef90 — bits par pixel d'un format de texture Direct3D (16 ou 32 pour les formats connus, 0 sinon)
 * EN: bits per pixel of a Direct3D texture format (16 or 32 for the known formats, 0 otherwise) */
ubiU32 fn_uiReturnBppFromD3DFORMAT(ubiS32 eFormat)
{
    switch (eFormat) {
    case 23: /* D3DFMT_R5G6B5 */
    case 24: /* D3DFMT_X1R5G5B5 */
        return 16;
    case 21: /* D3DFMT_A8R8G8B8 */
    case 22: /* D3DFMT_X8R8G8B8 */
        return 32;
    default:
        return 0;
    }
}

/* 0x126650 */
void *fn_hGetVisualMaterialFromIndex(ubiU16 uwIndex)
{
    return GLI_g_d_hVisualMaterials[uwIndex];
}

/* ---- Herbe ---- | EN: ---- Grass ---- */

/* 0xfc940 */
ubiU32 GrassFX_bInProgress(void)
{
    return GrassFx_g_bInProgress;
}

/* 0xfcc70 — l'herbe associée à l'élément devient l'herbe courante (si l'effet est actif et qu'elle existe)
 * EN: the grass associated with the element becomes the current grass (if the effect is active and it exists) */
void GrassFx_vSetCurrentGrass(void *hElement)
{
    tdstGrassFxNode *hNode;
    tdstGrassFx *hGrass;

    if (GrassFx_g_bEnabled == 0)
        return;
    for (hNode = GrassFx_g_hList; hNode != NULL && hNode->hGrass->hElement != hElement; hNode = hNode->hNext)
        ;
    hGrass = hNode != NULL && hNode->hGrass->hElement == hElement ? hNode->hGrass : NULL;
    if (hGrass == NULL)
        return;
    GrassFx_g_hCurrentGrass = hGrass;
}

/* ===================================================================================================== *
 * Sons du menu, lignes de volume, attente d'une touche à redéfinir (lot jeu, vague 5)
 * =====================================================================================================
 * EN: ===================================================================================================== *
 * Menu sounds, volume lines, waiting for a key to redefine (game batch, wave 5)
 * ===================================================================================================== */

#define C_ulMenuSoundOpenA 3                  /* sons joués à l'ouverture du menu (supposé)
                                               * EN: sounds played when the menu opens (assumed) */
#define C_ulMenuSoundOpenB 8
#define C_lNoObject (-1)
#define C_lVolumeMax 127

/* Lignes de volume (fn_vUpdateVolumeLineGameMenu2D) | EN: Volume lines (fn_vUpdateVolumeLineGameMenu2D) */
#define C_ulVolumeLineMusic 0
#define C_ulVolumeLineSound 1                 /* règle aussi l'ambiance et le menu
                                               * EN: also sets the ambience and the menu */
#define C_ulVolumeLineVoice 2

/* Type de redéfinition (tdstKeyRedef.eType) | EN: Redefinition type (tdstKeyRedef.eType) */
#define C_eKeyRedefBoth 3

extern ubiU32 M2D_g_bMenuSoundEventsLoaded;
extern ubiU32 M2D_g_a_ulMenuSoundEventIds[C_ulNbMenuSounds];
extern ubiU32 M2D_g_bWaitForKeyToRedef;
extern IPT_tdstEntryElement *M2D_g_hRedefKeyEntry;
extern IPT_tdstEntryElement *M2D_g_hRedefPadEntry;
extern ubiS32 GAM_g_lSoundLineSound;
extern ubiS32 GAM_g_lSoundLineMusic;
extern ubiS32 GAM_g_lSoundLineVoice;
extern ubiS32 GAM_g_lSoundLineAmbiance;
extern ubiS32 GAM_g_lSoundLineMenu;

void *SND_fn_pstGetBlockEventFromId(ubiU32 ulId);
void SND_fn_vPauseSound(void);
void SND_fn_vSetVolumeLineSound(ubiS32 lLine, ubiS32 lVolume);
void IPT_fn_vReadInput(ubiU32 ulTime);

/* 0x1cdb00 — événements sonores du menu (cherchés une fois), pause des autres sons si ulPause vaut 1, sons
 * d'ouverture
 * EN: menu sound events (looked up once), pause of the other sounds if ulPause is 1, opening
 * sounds */
void fn_vInitSoundInGameMenu2D(ubiU32 ulPause)
{
    ubiS32 i;

    if (M2D_g_bMenuSoundEventsLoaded != 1) {
        for (i = 0; i < C_ulNbMenuSounds; i++)
            M2D_g_a_hMenuSoundEvents[i] = SND_fn_pstGetBlockEventFromId(M2D_g_a_ulMenuSoundEventIds[i]);
        M2D_g_bMenuSoundEventsLoaded = 1;
    }
    if (ulPause == 1)
        SND_fn_vPauseSound();
    if (M2D_g_a_hMenuSoundEvents[C_ulMenuSoundOpenA] != NULL)
        SND_fn_s32SendRequestSound(C_lNoObject, C_lNoObject, SND_g_lObjectTypeMenu,
                                   M2D_g_a_hMenuSoundEvents[C_ulMenuSoundOpenA], 0, NULL);
    if (M2D_g_a_hMenuSoundEvents[C_ulMenuSoundOpenB] != NULL)
        SND_fn_s32SendRequestSound(C_lNoObject, C_lNoObject, SND_g_lObjectTypeMenu,
                                   M2D_g_a_hMenuSoundEvents[C_ulMenuSoundOpenB], 0, NULL);
}

/* 0x1cd7c0 — volume d'une ligne (ulValue sur ulMax, ramené à 0..127) et son de contrôle
 * EN: volume of a line (ulValue out of ulMax, scaled to 0..127) and check sound */
void fn_vUpdateVolumeLineGameMenu2D(ubiU32 ulLine, ubiU32 ulValue, ubiU32 ulMax)
{
    ubiS32 lSoundLine;
    ubiU32 ulSound;
    ubiS32 lVolume;
    ubiS32 lType;
    void *hEvent;

    switch ((ubiS32)ulLine) {
    case C_ulVolumeLineMusic:
        lSoundLine = GAM_g_lSoundLineMusic;
        ulSound = C_ulMenuSoundAmbiance;
        break;
    case C_ulVolumeLineVoice:
        lSoundLine = GAM_g_lSoundLineVoice;
        ulSound = C_ulMenuSoundEffect;
        break;
    default:
        lSoundLine = GAM_g_lSoundLineSound;
        ulSound = C_ulMenuSoundVoice;
        break;
    }
    if (ulValue == ulMax)
        lVolume = C_lVolumeMax;
    else
        lVolume = (ubiS32)(ulValue * C_lVolumeMax / ulMax);
    SND_fn_vSetVolumeLineSound(lSoundLine, lVolume);
    if (ulLine == C_ulVolumeLineSound) {
        SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineAmbiance, lVolume);
        SND_fn_vSetVolumeLineSound(GAM_g_lSoundLineMenu, lVolume);
    }
    if (ulSound >= C_ulNbMenuSounds)
        return;
    hEvent = M2D_g_a_hMenuSoundEvents[ulSound];
    if (hEvent == NULL)
        return;
    switch ((ubiS32)ulSound) {
    case C_ulMenuSoundEffect:
        lType = SND_g_lObjectTypeSound;
        break;
    case C_ulMenuSoundAmbiance:
        lType = SND_g_lObjectTypeAmbiance;
        break;
    case C_ulMenuSoundVoice:
        lType = SND_g_lObjectTypeVoice;
        break;
    default:
        lType = SND_g_lObjectTypeMenu;
        break;
    }
    SND_fn_s32SendRequestSound(C_lNoObject, C_lNoObject, lType, hEvent, 0, NULL);
}

/* 0x1c9430 — bascule l'attente d'une touche à redéfinir : entrées clavier et manette de la commande choisie, ou
 * fin d'attente (deux lectures des entrées pour vider l'état des touches)
 * EN: toggles the wait for a key to redefine: keyboard and gamepad entries of the chosen command, or
 * end of wait (two reads of the inputs to clear the key state) */
void ChangeWaitForPressAKeyToRedef(void)
{
    tdstKeyRedef *p_stRedef;

    M2D_g_bWaitForKeyToRedef = 1 - M2D_g_bWaitForKeyToRedef;
    if (M2D_g_bWaitForKeyToRedef != 0) {
        p_stRedef = &M2D_g_a_stKeyRedef[M2D_g_ulCurrentGrad + M2D_g_a_stPages[M2D_g_lCurrentPage].ulFirstEntry];
        if (p_stRedef->eType == C_eKeyRedefKeyOnly) {
            M2D_g_hRedefKeyEntry = IPT_fn_hGetEntryActionHandleForOptions(p_stRedef->szKeyAction);
            M2D_g_hRedefPadEntry = NULL;
        } else if (p_stRedef->eType == C_eKeyRedefPadOnly) {
            M2D_g_hRedefKeyEntry = NULL;
            M2D_g_hRedefPadEntry = IPT_fn_hGetEntryActionHandleForOptions(p_stRedef->szPadAction);
        } else if (p_stRedef->eType == C_eKeyRedefBoth) {
            M2D_g_hRedefKeyEntry = IPT_fn_hGetEntryActionHandleForOptions(p_stRedef->szKeyAction);
            M2D_g_hRedefPadEntry = IPT_fn_hGetEntryActionHandleForOptions(p_stRedef->szPadAction);
        }
        return;
    }
    M2D_g_hRedefKeyEntry = NULL;
    M2D_g_hRedefPadEntry = NULL;
    GAM_g_stEngineStructure.ulCurrentTimerCount++;
    IPT_fn_vReadInput(GAM_g_stEngineStructure.ulCurrentTimerCount);
    GAM_g_stEngineStructure.ulCurrentTimerCount++;
    IPT_fn_vReadInput(GAM_g_stEngineStructure.ulCurrentTimerCount);
}

/* ---- Code de fin de partie (page récapitulative) ---- | EN: ---- End of game code (summary page) ---- */

#define C_ulKeyMaxCages 60                    /* bornes des valeurs codées | EN: bounds of the encoded values */
#define C_ulKeyMaxScore 3500000
#define C_ulKeyScoreFactor 61
#define C_ulKeyMultiplier 0x1234567u          /* brouillage de la clé (20 bits) | EN: scrambling of the key (20 bits) */
#define C_ulKeyMask25 0x1ffffffu
#define C_ulMixPair 0xabcdu                   /* multiplicateurs des passes de fn_vEncrypt
                                               * EN: multipliers of the fn_vEncrypt passes */
#define C_ulMixQuad 0x1b3c5d7u
#define C_iKeyBufferSize 256                  /* tampon des valeurs sur 5 bits | EN: buffer of the 5-bit values */
#define C_iAppendSaveSize 288                 /* copie locale de fn_iAppendKey | EN: local copy of fn_iAppendKey */

/* memcpy de CodeWarrior : tailles 1, 2, 4 et 8 copiées directement, les autres par BlockMoveData
 * EN: CodeWarrior memcpy: sizes 1, 2, 4 and 8 copied directly, the others through BlockMoveData */
static void fn_vKeyCopy(void *p_vDst, const void *p_vSrc, int iSize)
{
    switch (iSize) {
    case 1:
        *(ubiU8 *)p_vDst = *(const ubiU8 *)p_vSrc;
        break;
    case 2:
        *(ubiU16 *)p_vDst = *(const ubiU16 *)p_vSrc;
        break;
    case 4:
        *(ubiU32 *)p_vDst = *(const ubiU32 *)p_vSrc;
        break;
    case 8:
        *(unsigned long long *)p_vDst = *(const unsigned long long *)p_vSrc;
        break;
    default:
        R3_MemMove(p_vDst, p_vSrc, (ubiU32)iSize);
        break;
    }
}

/* Écrit les ulNb valeurs de 5 bits de poids faible de *p_lBits (consommées) à partir de *p_p_ucDst
 * EN: Writes the ulNb low 5-bit values of *p_lBits (consumed) starting at *p_p_ucDst */
static void fn_vEmitQuintets(ubiU8 **p_p_ucDst, ubiS32 *p_lBits, ubiU32 ulNb)
{
    while (ulNb-- != 0) {
        *(*p_p_ucDst)++ = (ubiU8)(*p_lBits & 31);
        *p_lBits >>= 5;
    }
}

/* 0x1cd280 — ajoute en tête du tampon (les iLength octets déjà présents sont décalés derrière) les iBits bits de
 * p_ucKey découpés en valeurs de 5 bits ; rend la nouvelle longueur. Octets lus : un par tour tant qu'il reste
 * plus de 8 bits (cmpwi 8 ; bt gt), puis le dernier sans condition, soit (iBits + 7) / 8 octets pour iBits >= 1.
 * EN: adds at the head of the buffer (the iLength bytes already present are shifted behind) the iBits bits of
 * p_ucKey cut into 5-bit values; returns the new length. Bytes read: one per turn while more than
 * 8 bits remain (cmpwi 8; bt gt), then the last one unconditionally, i.e. (iBits + 7) / 8 bytes for iBits >= 1. */
int fn_iAppendKey(ubiU8 *p_ucBuffer, int iLength, const ubiU8 *p_ucKey, int iBits)
{
    ubiU8 a_ucSave[C_iAppendSaveSize];
    int iResult;
    ubiS32 lAcc = 0;
    ubiS32 lNbBits = 0;
    ubiU32 ulNb;

    fn_vKeyCopy(a_ucSave, p_ucBuffer, iLength);
    iResult = iLength + (iBits + 4) / 5;
    while (iBits > 8) {
        lAcc |= (ubiS32)*p_ucKey << lNbBits;
        iBits -= 8;
        p_ucKey++;
        lNbBits += 8;
        ulNb = (ubiU32)lNbBits / 5;
        if (lNbBits >= 5) {
            fn_vEmitQuintets(&p_ucBuffer, &lAcc, ulNb);
            lNbBits -= (ubiS32)ulNb * 5;
        }
    }
    lAcc |= (ubiS32)*p_ucKey << lNbBits;
    lNbBits = iBits + lNbBits + 4;
    ulNb = (ubiU32)lNbBits / 5;
    if (lNbBits >= 5)
        fn_vEmitQuintets(&p_ucBuffer, &lAcc, ulNb);
    fn_vKeyCopy(p_ucBuffer, a_ucSave, iLength);
    return iResult;
}

/* 0x1ccbe0 — brouille le tampon de valeurs sur 5 bits : chiffrements « ou exclusif » alternés avec des mélanges
 * par paires, triplets et quadruplets (produit par une constante, réparti sur les 5 bits de chaque valeur)
 * EN: scrambles the buffer of 5-bit values: "exclusive or" encryptions alternated with shuffles
 * by pairs, triplets and quadruplets (product by a constant, spread over the 5 bits of each value) */
void fn_vEncrypt(ubiU8 *p_ucBuffer, int iLength)
{
    ubiU8 *p_ucByte;
    int iI;

    fn_vXorEncrypt(p_ucBuffer, iLength, -1);
    for (iI = 0, p_ucByte = p_ucBuffer; iI < iLength - 1; iI += 2, p_ucByte += 2) {
        ubiU32 ulMix = ((ubiU32)p_ucByte[1] + ((ubiU32)p_ucByte[0] << 5)) * C_ulMixPair;

        p_ucByte[1] = (ubiU8)((ulMix >> 5) & 31);
        p_ucByte[0] = (ubiU8)(ulMix & 31);
    }
    fn_vXorEncrypt(p_ucBuffer, iLength, 1);
    for (iI = 0, p_ucByte = p_ucBuffer; iI < iLength - 2; iI += 3, p_ucByte += 3) {
        ubiU32 ulMix = ((ubiU32)p_ucByte[2] << 10) + ((ubiU32)p_ucByte[0] + ((ubiU32)p_ucByte[1] << 5));

        ulMix *= C_ulMixPair;
        p_ucByte[1] = (ubiU8)((ulMix >> 10) & 31);
        p_ucByte[0] = (ubiU8)((ulMix >> 5) & 31);
        p_ucByte[2] = (ubiU8)(ulMix & 31);
    }
    fn_vXorEncrypt(p_ucBuffer, iLength, -1);
    if (iLength - 3 > 0) {
        ubiU32 ulNbQuads = (ubiU32)iLength >> 2;

        for (p_ucByte = p_ucBuffer; ulNbQuads != 0; ulNbQuads--, p_ucByte += 4) {
            ubiU32 ulMix = ((ubiU32)p_ucByte[3] << 15) +
                           (((ubiU32)p_ucByte[2] << 10) + ((ubiU32)p_ucByte[0] + ((ubiU32)p_ucByte[1] << 5)));

            ulMix *= C_ulMixQuad;
            p_ucByte[1] = (ubiU8)((ulMix >> 15) & 31);
            p_ucByte[3] = (ubiU8)((ulMix >> 10) & 31);
            p_ucByte[0] = (ubiU8)((ulMix >> 5) & 31);
            p_ucByte[2] = (ubiU8)(ulMix & 31);
        }
    }
    fn_vXorEncrypt(p_ucBuffer, iLength, 1);
}

/* 0x1cc990 — code de fin de partie : nombre de cages (60 au plus), score (3 500 000 au plus) et clé (20 bits)
 * codés sur 5 bits, brouillés, suivis d'une somme de contrôle, écrits avec l'alphabet du code par groupes de 3
 * séparés d'une espace
 * EN: end of game code: number of cages (60 at most), score (3,500,000 at most) and key (20 bits)
 * encoded on 5 bits, scrambled, followed by a checksum, written with the code alphabet in groups of 3
 * separated by a space */
void fn_vEncodeKey(ubiU8 *p_szCode, ubiU32 ulScore, ubiU32 ulNbCages, ubiU32 ulKey)
{
    static const char a_cAlphabet[] = "134M568Q9BC+=DFNG7H-JKPW2RSTLVXZ";
    ubiU8 a_ucBuffer[C_iKeyBufferSize];
    ubiU8 a4_ucKey[5];
    ubiU32 ulScrambled, ulKey25, ulValue;
    int iLength1, iLength2, iI;
    ubiU32 ulSum = 0;
    int iOut = 0;

    if (ulNbCages > C_ulKeyMaxCages)
        ulNbCages = C_ulKeyMaxCages;
    if (ulScore > C_ulKeyMaxScore)
        ulScore = C_ulKeyMaxScore;
    a4_ucKey[4] = 0;
    ulScrambled = (ulKey & 0xfffff) * C_ulKeyMultiplier;
    ulKey25 = ulScrambled & C_ulKeyMask25;
    ulValue = ((ulNbCages + ulScore * C_ulKeyScoreFactor) * 5 + 1) ^ ulKey25;
    a4_ucKey[1] = (ubiU8)ulValue;
    a4_ucKey[0] = (ubiU8)(ulValue >> 8);
    a4_ucKey[2] = (ubiU8)(ulValue >> 16);
    a4_ucKey[3] = (ubiU8)(ulValue >> 24);
    iLength1 = fn_iAppendKey(a_ucBuffer, 0, a4_ucKey, 30);
    fn_vEncrypt(a_ucBuffer, iLength1);
    a4_ucKey[0] = (ubiU8)ulScrambled;
    a4_ucKey[1] = (ubiU8)(ulKey25 >> 8);
    a4_ucKey[2] = (ubiU8)(ulKey25 >> 16);
    a4_ucKey[3] = (ubiU8)(ulKey25 >> 24);
    iLength2 = fn_iAppendKey(a_ucBuffer, iLength1, a4_ucKey, 25);
    fn_vEncrypt(a_ucBuffer, iLength2);
    for (iI = 0; iI < iLength2; iI++)
        ulSum += a_ucBuffer[iI];
    a_ucBuffer[iLength2] = (ubiU8)(ulSum & 31);
    for (iI = 0; iI < iLength2 + 1; iI++) {
        if ((iOut & 3) == 3)
            p_szCode[iOut++] = ' ';
        p_szCode[iOut++] = (ubiU8)a_cAlphabet[a_ucBuffer[iI]];
    }
    p_szCode[iOut] = 0;
}

#ifdef R3_NATIVE /* globales générées (tools/native/gen_globals.py) */
#ifndef R3_ASM_NAME
#ifdef __APPLE__
#define R3_ASM_NAME(s) "_" s
#else
#define R3_ASM_NAME(s) s
#endif
#endif
void **GLI_g_d_hVisualMaterials = 0 /* données+0x19b268 : cible sans nom */;   /* données+0x10364 */
ubiS32 GrassFx_g_bEnabled = 1;   /* données+0x10120 */
ubiU32 GrassFx_g_bInProgress;   /* données+0x18ae7c */
tdstGrassFx *GrassFx_g_hCurrentGrass;   /* données+0x18ae80 */
tdstGrassFxNode *GrassFx_g_hList;   /* données+0x18ae94 */
void *M2D_g_a_hMenuSoundEvents[C_ulNbMenuSounds];   /* données+0x2708f4 */
tdstKeyRedef M2D_g_a_stKeyRedef[C_lNbKeyRedef];   /* données+0x26fe1c */
ubiU8 M2D_g_a_ucGrads[8] = {2, 5, 3, 0, 49, 51, 52, 0};   /* données+0x12664 */
ubiU32 M2D_g_a_ulMenuSoundEventIds[C_ulNbMenuSounds] = {0x64000fu, 0x64000eu, 0x640010u, 0x64000du, 0x640011u, 0x550000u, 0x550000u, 0x550000u, 0xffffffffu, 0xffffffffu, 0x64000au};   /* données+0x12734 */
ubiU32 M2D_g_bMenuSoundEventsLoaded;   /* données+0x270920 */
ubiU32 M2D_g_bWaitForKeyToRedef;   /* données+0x26fe18 */
IPT_tdstEntryElement *M2D_g_hRedefKeyEntry;   /* données+0x26fe14 */
IPT_tdstEntryElement *M2D_g_hRedefPadEntry;   /* données+0x26fe10 */
ubiS32 M2D_g_iAreYouSure = 1;   /* données+0x12638 */
ubiS32 M2D_g_lCurrentPage;   /* données+0x2572cc */
ubiU32 M2D_g_ulCurrentGrad;   /* données+0x2572bc */
MTH_tdxReal M2D_g_xSpriteScale = 0x1.0000000000000p+0f;   /* données+0x125f8 */
#endif /* R3_NATIVE */
