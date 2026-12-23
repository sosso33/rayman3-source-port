/*
 * txt_v14.c — module TXT, vague 14 (lot derniers) : textures de police teintées par couleur (contournement
 * « TextWorkaround » du portage Mac, voir TXT_vAfficheSimpleWithColor dans txt_v12.c).
 *
 * L'original range les textures dans un std::map<unsigned long, IDirect3DTexture8*> statique de la fonction (arbre
 * rouge-noir de la bibliothèque standard de CodeWarrior, code lié au jeu : constructeur 0x16ee20, find_or_insert
 * 0x16dd40, insert_node_at 0x16f060… ; objet à données+0x1f8b18, construit au premier appel, garde à données+0x44fa,
 * destructeur inscrit par __register_global_object). Seule l'opérateur [] (find_or_insert : entrée trouvée, ou
 * créée avec une texture nulle) est utilisé : il est remplacé ici par une table associative en C de même
 * comportement observable (une texture créée au premier usage d'une couleur, rendue ensuite pour cette couleur).
 * La disposition en mémoire diffère : la fonction n'est pas comparable au banc (voir le rapport de la vague 14).
 *
 * EN: txt_v14.c — TXT module, wave 14 (batch derniers): font textures tinted per color (the Mac port's
 * "TextWorkaround" workaround, see TXT_vAfficheSimpleWithColor in txt_v12.c).
 *
 * The original stores the textures in a function-static std::map<unsigned long, IDirect3DTexture8*>
 * (red-black tree of CodeWarrior's standard library, code linked to the game: constructor 0x16ee20,
 * find_or_insert 0x16dd40, insert_node_at 0x16f060…; object at data+0x1f8b18, built on the first call,
 * guard at data+0x44fa, destructor registered by __register_global_object). Only operator []
 * (find_or_insert: entry found, or created with a null texture) is used: it is replaced here by an
 * associative table in C with the same observable behavior (a texture created on the first use of a color,
 * returned afterwards for that color). The memory layout differs: the function is not comparable on the
 * test bench (see the report of wave 14).
 */
#include "txt.h"
#include "../tex/tex.h"
#include "../gli/gli_dx8.h"
#include "../platform/r3_port.h"

extern GLI_tdstTexture *TXT_g_p_stCurrentTexture;
extern IDirect3DDevice8 *GLI_DX8_g_p_stDevice;

IDirect3DTexture8 *GetDXTextureForFontColour(ubiU32 ulColour);
#define TXT_C_lTintedFontRows 256
#define TXT_C_ulKeepAlpha32 0xFF000000u          /* A8R8G8B8 : on garde l'alpha | EN: A8R8G8B8: the alpha is kept */
#define TXT_C_ulKeepAlpha16 0xF000F000u          /* A4R4G4B4, deux points par mot : on garde les alphas
                                                  * EN: A4R4G4B4, two points per word: the alphas are kept */

/* 0x16ce60 — teint la texture de police (256 lignes) dans la couleur ulColour (0x00RRGGBB) : chaque point garde son
 * alpha et prend la couleur. bAlpha : format A8R8G8B8 (256 mots par ligne) ; sinon A4R4G4B4 (128 mots de deux
 * points, couleur réduite à 4 bits par composante). Le verrouillage n'est pas vérifié. Rend le résultat de
 * UnlockRect.
 * EN: tints the font texture (256 lines) in color ulColour (0x00RRGGBB): each point keeps its alpha and takes
 * the color. bAlpha: A8R8G8B8 format (256 words per line); otherwise A4R4G4B4 (128 words of two points,
 * color reduced to 4 bits per component). The lock is not checked. Returns the result of UnlockRect. */
ubiS32 ColourFontDXTexture(IDirect3DTexture8 *p_stTexture, ubiU32 ulColour, ubiU8 bAlpha)
{
    DX8_tdstLockedRect stLocked;
    ubiU32 ulKeep = bAlpha ? TXT_C_ulKeepAlpha32 : TXT_C_ulKeepAlpha16;
    ubiU32 ulWords = bAlpha ? 256u : 128u;
    ubiU32 ulColourBits = ulColour & 0x00FFFFFFu;
    ubiU8 *p_ucRow;
    ubiS32 lRow;
    ubiU32 i;

    if (!bAlpha) {
        ubiU32 ul444 = ((ulColour >> 4) & 0xFu) | ((ulColour >> 8) & 0xF0u) | ((ulColour >> 12) & 0xF00u);
        ulColourBits = ul444 | ((ul444 << 16) & 0x0FFF0000u);
    }
    IDirect3DTexture8_LockRect(p_stTexture, 0, &stLocked, NULL, 0);
    p_ucRow = stLocked.p_vBits;
    for (lRow = 0; lRow < TXT_C_lTintedFontRows; lRow++) {
        ubiU32 *p_ulWord = (ubiU32 *)p_ucRow;
        for (i = 0; i < ulWords; i++)
            p_ulWord[i] = (p_ulWord[i] & ulKeep) | ulColourBits;
        p_ucRow += stLocked.lPitch;
    }
    return IDirect3DTexture8_UnlockRect(p_stTexture, 0);
}

#define TXT_C_ulTintedFontSize 256              /* côté des textures teintées (texels)
                                                 * EN: side of the tinted textures (texels) */
#define TXT_C_ulTintedFontLevels 1
#define TXT_C_eTintedFontPool 0                 /* D3DPOOL_DEFAULT */

/* Entrée de la table couleur -> texture | EN: Entry of the color -> texture table */
typedef struct TXT_tdstFontColourEntry {
    ubiU32 ulColour;
    IDirect3DTexture8 *p_stTexture;
    struct TXT_tdstFontColourEntry *p_stNext;
} TXT_tdstFontColourEntry;

static TXT_tdstFontColourEntry *TXT_g_p_stFontColourMap;   /* équivalent du std::map statique de l'original
                                                            * EN: equivalent of the original's static std::map */

/* std::map::operator[] : texture rangée pour ulColour (entrée créée, texture nulle, si la couleur est nouvelle)
 * EN: std::map::operator[]: texture stored for ulColour (entry created, null texture, if the color is new) */
static IDirect3DTexture8 **TXT_fn_p_p_stFindOrInsertFontColour(ubiU32 ulColour)
{
    TXT_tdstFontColourEntry *p_stEntry;

    for (p_stEntry = TXT_g_p_stFontColourMap; p_stEntry != NULL; p_stEntry = p_stEntry->p_stNext)
        if (p_stEntry->ulColour == ulColour)
            return &p_stEntry->p_stTexture;
    p_stEntry = (TXT_tdstFontColourEntry *)R3_New(sizeof(TXT_tdstFontColourEntry));
    p_stEntry->ulColour = ulColour;
    p_stEntry->p_stTexture = NULL;
    p_stEntry->p_stNext = TXT_g_p_stFontColourMap;
    TXT_g_p_stFontColourMap = p_stEntry;
    return &p_stEntry->p_stTexture;
}

/* 0x16cb70 — texture de pilote de la police teintée dans la couleur ulColour : au premier usage de la couleur,
 * copie de la texture de police courante (256 × 256, même format, une réduction) teinte par ColourFontDXTexture,
 * puis gardée dans la table. NULL si la création échoue (essayée de nouveau à l'appel suivant).
 * EN: driver texture of the font tinted in color ulColour: on the first use of the color, copy of the current
 * font texture (256 × 256, same format, one level) tinted by ColourFontDXTexture, then kept in the table.
 * NULL if creation fails (tried again on the next call). */
IDirect3DTexture8 *GetDXTextureForFontColour(ubiU32 ulColour)
{
    IDirect3DTexture8 *p_stTexture;
    IDirect3DTexture8 *p_stFontTexture;
    IDirect3DSurface8 *p_stDstSurface;
    IDirect3DSurface8 *p_stSrcSurface;
    DX8_tdstSurfaceDesc stDesc;

    p_stTexture = *TXT_fn_p_p_stFindOrInsertFontColour(ulColour);
    if (p_stTexture != NULL)
        return p_stTexture;
    p_stDstSurface = NULL;
    p_stSrcSurface = NULL;
    p_stFontTexture = (IDirect3DTexture8 *)TXT_g_p_stCurrentTexture->p_stSpecParam;
    IDirect3DTexture8_GetLevelDesc(p_stFontTexture, 0, &stDesc);
    D3DXCreateTexture(GLI_DX8_g_p_stDevice, TXT_C_ulTintedFontSize, TXT_C_ulTintedFontSize, TXT_C_ulTintedFontLevels,
                      0, stDesc.eFormat, TXT_C_eTintedFontPool, &p_stTexture);
    IDirect3DTexture8_GetSurfaceLevel(p_stFontTexture, 0, &p_stSrcSurface);
    IDirect3DTexture8_GetSurfaceLevel(p_stTexture, 0, &p_stDstSurface);
    GLI_DX8_g_p_stDevice->lpVtbl->CopyRects(GLI_DX8_g_p_stDevice, p_stSrcSurface, NULL, 0, p_stDstSurface, NULL);
    ColourFontDXTexture(p_stTexture, ulColour, stDesc.eFormat == D3DFMT_A8R8G8B8);
    IDirect3DSurface8_Release(p_stSrcSurface);
    IDirect3DSurface8_Release(p_stDstSurface);
    *TXT_fn_p_p_stFindOrInsertFontColour(ulColour) = p_stTexture;
    return p_stTexture;
}
