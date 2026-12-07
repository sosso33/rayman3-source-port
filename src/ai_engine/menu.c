/*
 * menu.c — menu du jeu (Menu 2D de Rayman 3) : sons, réglages des volumes, redéfinition des touches, album,
 * confirmation ; et quelques accesseurs d'effets (herbe, matériaux, formats de texture).
 */
#include "ai_engine.h"

#define C_ulNbMenuSounds 11
#define C_lNbKeyRedef 13
#define C_ucMaxGrad 10                        /* graduations d'un réglage de volume */
#define C_lMenuPageAudio 8                    /* page des options audio (supposé) */

/* Événements sonores du menu (indices de M2D_g_a_hMenuSoundEvents) */
#define C_ulMenuSoundAmbiance 6
#define C_ulMenuSoundVoice 7
#define C_ulMenuSoundEffect 5

/* Redéfinition d'une commande (204 octets) */
typedef struct tdstKeyRedef {
    ubiU8 aUnknown00[50];
    char szKeyAction[50];                     /* +0x32 action du clavier */
    char szPadAction[100];                    /* +0x64 action de la manette */
    ubiS32 eType;                             /* +0xc8 1 : clavier seul, 2 : manette seule (supposé) */
} tdstKeyRedef;
R3_CHECK_OFFSET(tdstKeyRedef, szPadAction, 0x64);
_Static_assert(sizeof(tdstKeyRedef) == 204, "tdstKeyRedef");

#define C_eKeyRedefKeyOnly 1
#define C_eKeyRedefPadOnly 2

/* Page du menu (2672 octets ; vue partielle) */
typedef struct tdstMenuPage {
    ubiU8 aUnknown000[4];
    ubiS32 lPageType;                         /* +0x04 */
    ubiU8 aUnknown008[2672 - 8];
} tdstMenuPage;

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
extern tdstMenuPage M2D_g_a_stPages[];
extern tdstKeyRedef M2D_g_a_stKeyRedef[C_lNbKeyRedef];
extern GLI_tdstMaterial *M2D_g_a_hAlbumSnapShots[2];
extern ubiS32 M2D_g_iAreYouSure;
extern MTH_tdxReal M2D_g_xSpriteScale;

/* Herbe (GrassFX) */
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

ubiS32 SND_fn_s32SendRequestSound(ubiS32 lObject, ubiS32 lVoice, ubiS32 lType, void *hEvent, ubiS32 lPriority,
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

/* ---- Sons ---- */

/* 0x1cd950 — joue le son de menu numéro ulSound sur la ligne de volume correspondante */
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

/* 0x1cda30 — joue les sons de fermeture du menu (1 et 9) ; reprend les sons du jeu si bResume vaut 1 */
void fn_vDeinitSoundInGameMenu2D(ubiU32 bResume)
{
    if (M2D_g_a_hMenuSoundEvents[1] != NULL)
        SND_fn_s32SendRequestSound(-1, -1, SND_g_lObjectTypeMenu, M2D_g_a_hMenuSoundEvents[1], 0, NULL);
    if (M2D_g_a_hMenuSoundEvents[9] != NULL)
        SND_fn_s32SendRequestSound(-1, -1, SND_g_lObjectTypeMenu, M2D_g_a_hMenuSoundEvents[9], 0, NULL);
    if (bResume == 1)
        SND_fn_vResumeSound();
}

/* 0x1c86a0 — baisse d'une graduation le réglage courant (mise à jour de la ligne de volume sur la page audio) */
void fn_vDecreaseGrad(void)
{
    ubiU32 ulGrad = M2D_g_ulCurrentGrad;

    if (M2D_g_a_ucGrads[ulGrad] == 0)
        return;
    M2D_g_a_ucGrads[ulGrad]--;
    if (M2D_g_a_stPages[M2D_g_lCurrentPage].lPageType == C_lMenuPageAudio)
        fn_vUpdateVolumeLineGameMenu2D(ulGrad, M2D_g_a_ucGrads[ulGrad], C_ucMaxGrad);
}

/* 0x1c8730 — monte d'une graduation le réglage courant */
void fn_vIncreaseGrad(void)
{
    ubiU32 ulGrad = M2D_g_ulCurrentGrad;

    if (M2D_g_a_ucGrads[ulGrad] < C_ucMaxGrad)
        M2D_g_a_ucGrads[ulGrad]++;
    if (M2D_g_a_stPages[M2D_g_lCurrentPage].lPageType == C_lMenuPageAudio)
        fn_vUpdateVolumeLineGameMenu2D(M2D_g_ulCurrentGrad, M2D_g_a_ucGrads[ulGrad], C_ucMaxGrad);
}

/* ---- Redéfinition des touches ---- */

/* 0x1c9590 — remet toutes les commandes à leurs valeurs par défaut */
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

/* ---- Divers ---- */

/* 0x1c14f0 */
void fn_vInitInGameMenu2D(void)
{
    fn_vInitMenuPages();
    fn_vInitKeyRedef();
}

/* 0x1c6270 — libère les deux textures de photo de l'album */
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

/* 0x1cb6e0 — bascule la réponse de la boîte « êtes-vous sûr ? » */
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
 * vers l'avant (iStep positif) ou depuis la fin (iStep négatif) */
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

/* 0x1b7410 — l'objet figure-t-il parmi les iNb premiers du tableau ? */
ubiS32 fn_b_ObjectAlreadyTreatedWithSPO(int iNb, void **a_pvObjects, void *p_vObject)
{
    ubiS32 bFound = 0;
    int iI;

    for (iI = 0; bFound == 0 && iI < iNb; iI++)
        if (p_vObject == a_pvObjects[iI])
            bFound = 1;
    return bFound;
}

/* 0xeef90 — bits par pixel d'un format de texture Direct3D (16 ou 32 pour les formats connus, 0 sinon) */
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

/* ---- Herbe ---- */

/* 0xfc940 */
ubiU32 GrassFX_bInProgress(void)
{
    return GrassFx_g_bInProgress;
}

/* 0xfcc70 — l'herbe associée à l'élément devient l'herbe courante (si l'effet est actif et qu'elle existe) */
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
